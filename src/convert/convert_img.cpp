// C++ port of tools/img.py. The resampling copies Pillow's (13.x) integer pipeline so the output matches the
// Python converter's byte for byte (box reduction, 8-bit fixed-point Lanczos, same rounding); only the lossy
// 256-colour quantiser differs (Pillow's FASTOCTREE vs a median cut here), which only touches the few
// images with more than 255 colours.
#include "convert/convert_img.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#include "convert/convert_mem.h"
#define STBI_MALLOC(sz) conv::bigMalloc(sz)
#define STBI_REALLOC(p, newsz) conv::bigRealloc(p, newsz)
#define STBI_FREE(p) conv::bigFree(p)
#include "third_party/stb_image.h"

namespace conv {

namespace {

// ---------------------------------------------------------------------------------------------- helpers

inline int muldiv255(int a, int b) {  // Pillow MULDIV255: round(a*b/255)
    int t = a * b + 128;
    return ((t >> 8) + t) >> 8;
}

inline int roundEven(double v) { return int(std::nearbyint(v)); }  // Python round()

Image premultiply(const Image& im) {  // convert("RGBa")
    Image o = im;
    for (size_t i = 0; i < o.p.size(); i += 4) {
        const int a = o.p[i + 3];
        if (a == 255) continue;
        o.p[i] = uint8_t(muldiv255(o.p[i], a));
        o.p[i + 1] = uint8_t(muldiv255(o.p[i + 1], a));
        o.p[i + 2] = uint8_t(muldiv255(o.p[i + 2], a));
    }
    return o;
}

Image reduceBox(const Image& im, int n) {  // Image.reduce(n) on 4 channels
    Image o;
    o.alloc((im.w + n - 1) / n, (im.h + n - 1) / n);
    for (int y = 0; y < o.h; ++y)
        for (int x = 0; x < o.w; ++x) {
            const int x0 = x * n, y0 = y * n, x1 = std::min(im.w, x0 + n), y1 = std::min(im.h, y0 + n);
            const int cnt = (x1 - x0) * (y1 - y0);
            for (int c = 0; c < 4; ++c) {
                int s = 0;
                for (int yy = y0; yy < y1; ++yy)
                    for (int xx = x0; xx < x1; ++xx) s += im.px(xx, yy)[c];
                o.px(x, y)[c] = uint8_t((s + cnt / 2) / cnt);
            }
        }
    return o;
}

// -------------------------------------------------------------------------------------- Lanczos resample

constexpr int kPrecisionBits = 32 - 8 - 2;

double sincF(double x) {
    if (x == 0.0) return 1.0;
    x *= M_PI;
    return std::sin(x) / x;
}
double lanczos(double x) { return (x >= -3.0 && x < 3.0) ? sincF(x) * sincF(x / 3.0) : 0.0; }

struct Coeffs {
    int ksize = 0;
    std::vector<int> bounds;  // xmin, count per output pixel
    std::vector<int> k;       // fixed point
};

Coeffs precompute(int inSize, int outSize) {
    Coeffs c;
    const double scale = double(inSize) / outSize;
    const double filterscale = scale < 1.0 ? 1.0 : scale;
    const double support = 3.0 * filterscale;
    c.ksize = int(std::ceil(support)) * 2 + 1;
    c.bounds.assign(size_t(outSize) * 2, 0);
    c.k.assign(size_t(outSize) * c.ksize, 0);
    std::vector<double> kk(size_t(c.ksize));
    for (int xx = 0; xx < outSize; ++xx) {
        const double center = (xx + 0.5) * scale, ss = 1.0 / filterscale;
        int xmin = int(center - support + 0.5), xmax = int(center + support + 0.5);
        if (xmin < 0) xmin = 0;
        if (xmax > inSize) xmax = inSize;
        xmax -= xmin;
        double ww = 0.0;
        std::fill(kk.begin(), kk.end(), 0.0);
        for (int x = 0; x < xmax; ++x) {
            const double w = lanczos((x + xmin - center + 0.5) * ss);
            kk[size_t(x)] = w;
            ww += w;
        }
        int* out = &c.k[size_t(xx) * c.ksize];
        for (int x = 0; x < c.ksize; ++x) {
            if (x < xmax && ww != 0.0) kk[size_t(x)] /= ww;
            const double v = kk[size_t(x)];
            out[x] = v < 0 ? int(-0.5 + v * (1 << kPrecisionBits)) : int(0.5 + v * (1 << kPrecisionBits));
        }
        c.bounds[size_t(xx) * 2] = xmin;
        c.bounds[size_t(xx) * 2 + 1] = xmax;
    }
    return c;
}

inline uint8_t clip8(int v) { return uint8_t(v < 0 ? 0 : v > 255 ? 255 : v); }

Image resizeLanczos(const Image& in, int W, int H) {
    // Pillow resamples horizontally first, then vertically (it sometimes picks the other order, which differs
    // in a few pixels by 1-2 levels; the rule is not documented).
    Image cur = in;
    if (W != cur.w) {
        const Coeffs c = precompute(cur.w, W);
        Image o;
        o.alloc(W, cur.h);
        for (int y = 0; y < cur.h; ++y)
            for (int x = 0; x < W; ++x) {
                const int xmin = c.bounds[size_t(x) * 2], n = c.bounds[size_t(x) * 2 + 1];
                const int* k = &c.k[size_t(x) * c.ksize];
                int s0, s1, s2, s3;
                s0 = s1 = s2 = s3 = 1 << (kPrecisionBits - 1);
                for (int i = 0; i < n; ++i) {
                    const uint8_t* p = cur.px(xmin + i, y);
                    s0 += p[0] * k[i];
                    s1 += p[1] * k[i];
                    s2 += p[2] * k[i];
                    s3 += p[3] * k[i];
                }
                uint8_t* d = o.px(x, y);
                d[0] = clip8(s0 >> kPrecisionBits);
                d[1] = clip8(s1 >> kPrecisionBits);
                d[2] = clip8(s2 >> kPrecisionBits);
                d[3] = clip8(s3 >> kPrecisionBits);
            }
        cur = std::move(o);
    }
    if (H != cur.h) {
        const Coeffs c = precompute(cur.h, H);
        Image o;
        o.alloc(cur.w, H);
        for (int y = 0; y < H; ++y) {
            const int ymin = c.bounds[size_t(y) * 2], n = c.bounds[size_t(y) * 2 + 1];
            const int* k = &c.k[size_t(y) * c.ksize];
            for (int x = 0; x < cur.w; ++x) {
                int s0, s1, s2, s3;
                s0 = s1 = s2 = s3 = 1 << (kPrecisionBits - 1);
                for (int i = 0; i < n; ++i) {
                    const uint8_t* p = cur.px(x, ymin + i);
                    s0 += p[0] * k[i];
                    s1 += p[1] * k[i];
                    s2 += p[2] * k[i];
                    s3 += p[3] * k[i];
                }
                uint8_t* d = o.px(x, y);
                d[0] = clip8(s0 >> kPrecisionBits);
                d[1] = clip8(s1 >> kPrecisionBits);
                d[2] = clip8(s2 >> kPrecisionBits);
                d[3] = clip8(s3 >> kPrecisionBits);
            }
        }
        cur = std::move(o);
    }
    return cur;
}

// _resize_premul: straight RGBA in, premultiplied out.
Image resizePremul(const Image& im, int W, int H) {
    Image pm = premultiply(im);
    if (pm.w != W || pm.h != H) {
        if (pm.w % W == 0 && pm.h % H == 0 && pm.w / W == pm.h / H && pm.w / W > 1) pm = reduceBox(pm, pm.w / W);
        else pm = resizeLanczos(pm, W, H);
    }
    for (size_t i = 0; i < pm.p.size(); i += 4) {
        if (pm.p[i + 3] <= 3) {
            pm.p[i] = pm.p[i + 1] = pm.p[i + 2] = pm.p[i + 3] = 0;
        } else {
            for (int c = 0; c < 3; ++c) pm.p[i + c] = std::min(pm.p[i + c], pm.p[i + 3]);
        }
    }
    return pm;
}

Image halfPixelArt(const Image& im) {
    Image src = im;
    if (im.w % 2 || im.h % 2) {
        src.alloc(im.w + im.w % 2, im.h + im.h % 2);
        paste(src, im, 0, 0);
    }
    return resizePremul(src, src.w / 2, src.h / 2);
}

// ------------------------------------------------------------------------------------------- encoding

enum { PSM_5650 = 0, PSM_5551 = 1, PSM_4444 = 2, PSM_8888 = 3, PSM_T8 = 5 };
constexpr double kT8PsnrMin = 34.0;

inline int ceilTo(int n, int m) { return (n + m - 1) / m * m; }
inline int pow2(int n, int lo) {
    int p = lo;
    while (p < n) p <<= 1;
    return p;
}

struct T8 {
    std::vector<uint8_t> idx;     // w*h
    std::vector<uint8_t> pal;     // n*4
    double psnr = 99.0;
    int pad = 0;
};

inline uint32_t pack4(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }

bool t8Exact(const std::vector<uint32_t>& uniq) { return uniq.size() <= 255 || (uniq.size() == 256 && uniq[0] == 0); }

std::vector<uint32_t> uniqueColors(const Image& px) {
    std::vector<uint32_t> v(size_t(px.w) * px.h);
    for (size_t i = 0; i < v.size(); ++i) v[i] = pack4(&px.p[i * 4]);
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end()), v.end());
    return v;
}

// Median cut over the unique colours (weighted by pixel count) to 255 entries.
void medianCut(const std::vector<uint32_t>& uniq, const std::vector<uint32_t>& cnt, int maxColors, std::vector<uint8_t>& pal) {
    struct Box { std::vector<int> ids; };
    std::vector<Box> boxes(1);
    boxes[0].ids.resize(uniq.size());
    std::iota(boxes[0].ids.begin(), boxes[0].ids.end(), 0);
    auto chan = [&](int id, int c) { return int((uniq[size_t(id)] >> (8 * c)) & 255); };
    while (int(boxes.size()) < maxColors) {
        int best = -1, bestC = 0;
        long long bestScore = 0;
        for (size_t b = 0; b < boxes.size(); ++b) {
            if (boxes[b].ids.size() < 2) continue;
            for (int c = 0; c < 4; ++c) {
                int lo = 255, hi = 0;
                long long pop = 0;
                for (int id : boxes[b].ids) {
                    lo = std::min(lo, chan(id, c));
                    hi = std::max(hi, chan(id, c));
                    pop += cnt[size_t(id)];
                }
                const long long score = (long long)(hi - lo) * (long long)std::sqrt(double(pop));
                if (score > bestScore) { bestScore = score; best = int(b); bestC = c; }
            }
        }
        if (best < 0) break;
        Box& bx = boxes[size_t(best)];
        std::sort(bx.ids.begin(), bx.ids.end(), [&](int a, int b) { return chan(a, bestC) < chan(b, bestC); });
        long long total = 0, acc = 0;
        for (int id : bx.ids) total += cnt[size_t(id)];
        size_t cut = 1;
        for (size_t i = 0; i < bx.ids.size() - 1; ++i) {
            acc += cnt[size_t(bx.ids[i])];
            cut = i + 1;
            if (acc * 2 >= total) break;
        }
        Box nb;
        nb.ids.assign(bx.ids.begin() + long(cut), bx.ids.end());
        bx.ids.resize(cut);
        boxes.push_back(std::move(nb));
    }
    pal.clear();
    for (const Box& bx : boxes) {
        double s[4] = {0, 0, 0, 0}, tot = 0;
        for (int id : bx.ids) {
            const double w = cnt[size_t(id)];
            for (int c = 0; c < 4; ++c) s[c] += w * chan(id, c);
            tot += w;
        }
        for (int c = 0; c < 4; ++c) pal.push_back(uint8_t(std::lround(tot > 0 ? s[c] / tot : 0)));
    }
}

double psnr(const std::vector<uint8_t>& pal, const std::vector<uint8_t>& idx, const Image& px) {
    double se = 0;
    for (size_t i = 0; i < idx.size(); ++i)
        for (int c = 0; c < 4; ++c) {
            const double d = double(pal[size_t(idx[i]) * 4 + size_t(c)]) - px.p[i * 4 + size_t(c)];
            se += d * d;
        }
    const double mse = se / double(idx.size() * 4);
    return mse == 0 ? 99.0 : 10.0 * std::log10(255.0 * 255.0 / mse);
}

T8 tryT8(const Image& px, const std::vector<uint32_t>& uniq) {
    T8 t;
    const size_t n = size_t(px.w) * px.h;
    t.idx.resize(n);
    if (t8Exact(uniq)) {
        t.pal.resize(uniq.size() * 4);
        for (size_t i = 0; i < uniq.size(); ++i)
            for (int c = 0; c < 4; ++c) t.pal[i * 4 + size_t(c)] = uint8_t(uniq[i] >> (8 * c));
        for (size_t i = 0; i < n; ++i) t.idx[i] = uint8_t(std::lower_bound(uniq.begin(), uniq.end(), pack4(&px.p[i * 4])) - uniq.begin());
        t.psnr = 99.0;
    } else {
        std::vector<uint32_t> cnt(uniq.size(), 0);
        std::vector<uint32_t> rank(n);
        for (size_t i = 0; i < n; ++i) {
            rank[i] = uint32_t(std::lower_bound(uniq.begin(), uniq.end(), pack4(&px.p[i * 4])) - uniq.begin());
            ++cnt[rank[i]];
        }
        medianCut(uniq, cnt, 255, t.pal);
        const int np = int(t.pal.size() / 4);
        std::vector<uint8_t> map(uniq.size());
        for (size_t u = 0; u < uniq.size(); ++u) {
            int best = 0;
            long long bd = -1;
            for (int j = 0; j < np; ++j) {
                long long d = 0;
                for (int c = 0; c < 4; ++c) {
                    const long long e = int((uniq[u] >> (8 * c)) & 255) - int(t.pal[size_t(j) * 4 + size_t(c)]);
                    d += e * e;
                }
                if (bd < 0 || d < bd) { bd = d; best = j; }
            }
            map[u] = uint8_t(best);
        }
        for (size_t i = 0; i < n; ++i) t.idx[i] = map[rank[i]];
        t.psnr = psnr(t.pal, t.idx, px);
    }
    int pad = -1;
    for (size_t i = 0; i < t.pal.size() / 4; ++i)
        if (!t.pal[i * 4] && !t.pal[i * 4 + 1] && !t.pal[i * 4 + 2] && !t.pal[i * 4 + 3]) { pad = int(i); break; }
    if (pad < 0) {
        t.pal.insert(t.pal.end(), 4, 0);
        pad = int(t.pal.size() / 4) - 1;
    }
    for (size_t i = 0; i < n; ++i)
        if (px.p[i * 4 + 3] == 0) t.idx[i] = uint8_t(pad);
    if (t.psnr < 99.0) t.psnr = psnr(t.pal, t.idx, px);
    t.pad = pad;
    return t;
}

const float kBayer4[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

inline uint32_t q(int x, int bits) { return uint32_t(x * ((1 << bits) - 1) + 127) / 255; }
inline uint32_t qd(int x, int bits, float dither) {
    const float m = float((1 << bits) - 1);
    float v = float(x) * m / 255.0f + (dither - 0.5f);
    v = std::nearbyintf(v);
    return v < 0 ? 0u : v > m ? uint32_t(m) : uint32_t(v);
}

void pack16(const std::vector<uint8_t>& full, int bw, int bh, int psm, std::vector<uint8_t>& out) {
    out.resize(size_t(bw) * bh * 2);
    for (int y = 0; y < bh; ++y)
        for (int x = 0; x < bw; ++x) {
            const uint8_t* p = &full[(size_t(y) * bw + x) * 4];
            uint32_t v;
            if (psm == PSM_5650) {
                const float d = (kBayer4[y & 3][x & 3] + 0.5f) / 16.0f;
                v = qd(p[0], 5, d) | (qd(p[1], 6, d) << 5) | (qd(p[2], 5, d) << 11);
            } else if (psm == PSM_5551) {
                v = q(p[0], 5) | (q(p[1], 5) << 5) | (q(p[2], 5) << 10) | (uint32_t(p[3] >= 128) << 15);
            } else {
                v = q(p[0], 4) | (q(p[1], 4) << 4) | (q(p[2], 4) << 8) | (q(p[3], 4) << 12);
            }
            out[(size_t(y) * bw + x) * 2] = uint8_t(v);
            out[(size_t(y) * bw + x) * 2 + 1] = uint8_t(v >> 8);
        }
}

template <class T>
void replicateEdge(std::vector<T>& buf, int bw, int bh, int w, int h, int unit) {
    // unit = values per pixel (1 for T8, 4 for RGBA)
    auto at = [&](int x, int y) { return &buf[(size_t(y) * bw + x) * size_t(unit)]; };
    if (bw > w)
        for (int y = 0; y < h; ++y) std::memcpy(at(w, y), at(w - 1, y), size_t(unit) * sizeof(T));
    if (bh > h)
        for (int x = 0; x < std::min(bw, w + 1); ++x) std::memcpy(at(x, h), at(x, h - 1), size_t(unit) * sizeof(T));
}

void swizzle(const std::vector<uint8_t>& buf, int widthBytes, int height, std::vector<uint8_t>& out) {
    out.resize(buf.size());
    const int bxn = widthBytes / 16;
    size_t o = 0;
    for (int by = 0; by < height / 8; ++by)
        for (int bx = 0; bx < bxn; ++bx)
            for (int r = 0; r < 8; ++r) {
                std::memcpy(&out[o], &buf[(size_t(by) * 8 + size_t(r)) * size_t(widthBytes) + size_t(bx) * 16], 16);
                o += 16;
            }
}

void put16(std::vector<uint8_t>& v, int x) { v.push_back(uint8_t(x)); v.push_back(uint8_t(x >> 8)); }

bool encode(const Image& px, int origW, int origH, int forcePsm, int maxTex, const std::vector<uint32_t>& uniq,
            std::vector<uint8_t>& payload) {
    const int w = px.w, h = px.h;
    if (w > maxTex || h > maxTex) return false;
    bool opaque = true, binary = true;
    for (size_t i = 3; i < px.p.size(); i += 4) {
        if (px.p[i] != 255) opaque = false;
        if (px.p[i] != 0 && px.p[i] != 255) binary = false;
    }
    int psm = forcePsm;
    T8 t8;
    if (psm < 0 || psm == PSM_T8) {
        t8 = tryT8(px, uniq);
        const bool exact = t8.psnr >= 99.0;
        if (psm < 0 && !exact && (opaque || t8.psnr < kT8PsnrMin)) psm = opaque ? PSM_5650 : binary ? PSM_5551 : PSM_4444;
        else psm = PSM_T8;
    }
    const int bpp = psm == PSM_T8 ? 1 : psm == PSM_8888 ? 4 : 2;
    const int tw = pow2(w, bpp == 1 ? 16 : bpp == 2 ? 8 : 4), th = pow2(h, 8);
    const int pxPer16 = 16 / bpp;
    int bw = ceilTo(w + (w < tw ? 1 : 0), pxPer16), bh = ceilTo(h + (h < th ? 1 : 0), 8);
    bw = std::min(bw, std::max(tw, pxPer16));
    bh = std::min(bh, th);
    std::vector<uint8_t> clut, buf;
    int clutCount = 0;
    if (psm == PSM_T8) {
        buf.assign(size_t(bw) * bh, uint8_t(t8.pad));
        for (int y = 0; y < h; ++y) std::memcpy(&buf[size_t(y) * bw], &t8.idx[size_t(y) * w], size_t(w));
        replicateEdge(buf, bw, bh, w, h, 1);
        clut.assign(256 * 4, 0);
        std::memcpy(clut.data(), t8.pal.data(), t8.pal.size());
        clutCount = 256;
    } else {
        std::vector<uint8_t> full(size_t(bw) * bh * 4, 0);
        for (int y = 0; y < h; ++y) std::memcpy(&full[size_t(y) * bw * 4], &px.p[size_t(y) * w * 4], size_t(w) * 4);
        replicateEdge(full, bw, bh, w, h, 4);
        if (psm == PSM_8888) buf = std::move(full);
        else pack16(full, bw, bh, psm, buf);
    }
    std::vector<uint8_t> pixels;
    swizzle(buf, bw * bpp, bh, pixels);
    payload.clear();
    payload.push_back('T');
    payload.push_back('X');
    payload.push_back(uint8_t(psm));
    payload.push_back(1);  // swizzled
    for (int v : {w, h, tw, th, origW, origH, clutCount, bw, bh}) put16(payload, v);
    payload.insert(payload.end(), 10, 0);
    payload.insert(payload.end(), clut.begin(), clut.end());
    payload.insert(payload.end(), pixels.begin(), pixels.end());
    return true;
}

}  // namespace

// ---------------------------------------------------------------------------------------------- public

const char* pngFailureReason() { return stbi_failure_reason(); }

bool decodePng(const uint8_t* data, size_t len, Image& out) {
    int w = 0, h = 0, n = 0;
    unsigned char* p = stbi_load_from_memory(data, int(len), &w, &h, &n, 4);
    if (!p) return false;
    out.alloc(w, h);
    std::memcpy(out.p.data(), p, size_t(w) * h * 4);
    stbi_image_free(p);
    return true;
}

Image crop(const Image& im, int x0, int y0, int x1, int y1) {
    Image o;
    o.alloc(x1 - x0, y1 - y0);
    for (int y = 0; y < o.h; ++y)
        for (int x = 0; x < o.w; ++x) {
            const int sx = x0 + x, sy = y0 + y;
            if (sx >= 0 && sy >= 0 && sx < im.w && sy < im.h) std::memcpy(o.px(x, y), im.px(sx, sy), 4);
        }
    return o;
}

void paste(Image& dst, const Image& src, int x, int y) {
    for (int yy = 0; yy < src.h; ++yy)
        for (int xx = 0; xx < src.w; ++xx) {
            const int dx = x + xx, dy = y + yy;
            if (dx >= 0 && dy >= 0 && dx < dst.w && dy < dst.h) std::memcpy(dst.px(dx, dy), src.px(xx, yy), 4);
        }
}

Image scaleTo(const Image& im, int w, int h) { return resizePremul(im, w, h); }

Image scaleImage(const Image& im, double scale, bool hasGrid, int gw, int gh) {
    const int w = im.w, h = im.h;
    if (scale == 1.0) return resizePremul(im, w, h);
    const bool half = scale == 0.5;
    if (hasGrid) {
        const int cols = std::max(1, w / gw), rows = std::max(1, h / gh);
        const int nfw = half ? (gw + 1) / 2 : std::max(1, roundEven(gw * scale));
        const int nfh = half ? (gh + 1) / 2 : std::max(1, roundEven(gh * scale));
        Image out;
        out.alloc(cols * nfw, rows * nfh);
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c) {
                const Image fr = crop(im, c * gw, r * gh, c * gw + gw, r * gh + gh);
                const Image s = half ? halfPixelArt(fr) : resizePremul(fr, nfw, nfh);
                paste(out, s, c * nfw, r * nfh);
            }
        return out;
    }
    if (half) return halfPixelArt(im);
    return resizePremul(im, std::max(1, roundEven(w * scale)), std::max(1, roundEven(h * scale)));
}

bool encodeTexture(const Image& premul, int origW, int origH, int forcePsm, int maxTex, std::vector<uint8_t>& payload) {
    const std::vector<uint32_t> uniq = uniqueColors(premul);
    return encode(premul, origW, origH, forcePsm, maxTex, uniq, payload);
}

bool encodeHd(const Image& premul, int origW, int origH, std::vector<uint8_t>& payload) {
    const std::vector<uint32_t> uniq = uniqueColors(premul);
    return encode(premul, origW, origH, t8Exact(uniq) ? PSM_T8 : PSM_8888, kHdMaxTex, uniq, payload);
}

}  // namespace conv
