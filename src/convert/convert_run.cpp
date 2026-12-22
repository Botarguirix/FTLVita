#include "convert/convert_run.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <memory>
#include <atomic>
#include "convert/convert_mutex.h"
#include <pthread.h>
#include <time.h>

#include "convert/convert_dat.h"
#include "convert/convert_img.h"

extern "C" int fa_convert(const uint8_t* in, int len, int isWav, int outRate, int mode, uint8_t** out);
extern "C" void fa_free(void* p);

namespace conv {

bool globMatch(const char* p, const char* s) {
    if (!*p) return !*s;
    if (*p == '*') {
        for (;; ++s) {
            if (globMatch(p + 1, s)) return true;
            if (!*s) return false;
        }
    }
    if (!*s) return false;
    if (*p == '?' || *p == *s) return globMatch(p + 1, s + 1);
    return false;
}

namespace {

constexpr double kBaseScale = 0.375;
constexpr double kUiScale = 0.5;
const char* kExclude[] = {"img/loc-*", "img/ipad/*", "data/text-*.xml", "fonts/ja/*", "fonts/zh-Hans/*"};
const char* kUiDirs[] = {"img/icons/*", "img/buttons/*", "img/systemUI/*", "img/statusUI/*", "img/combatUI/*",
                         "img/upgradeUI/*", "img/customizeUI/*", "img/storeUI/*", "img/optionsUI/*", "img/scoreUI/*",
                         "img/achievements/*", "img/warnings/*", "img/numbers/*", "img/mouse/*", "img/ui_icons/*",
                         "img/wireUI/*", "img/tutorial/*", "img/map/*", "img/people/*", "img/effects/*", "img/weapons/*",
                         "img/misc/crosshairs*"};
const char* kUiFullPrefix = "img/people_ui/";
const char* kHdPrefix = "hd/";

bool excluded(const std::string& n) {
    for (const char* p : kExclude)
        if (globMatch(p, n.c_str())) return true;
    return false;
}

double scaleFor(const std::string& n) {
    if (globMatch("img/main_menus/Loading_*", n.c_str())) return 1.0;
    for (const char* p : kUiDirs)
        if (globMatch(p, n.c_str())) return kUiScale;
    return kBaseScale;
}

bool startsWith(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }
bool endsWith(const std::string& s, const char* p) {
    const size_t n = strlen(p);
    return s.size() >= n && s.compare(s.size() - n, n, p) == 0;
}

struct Grid { bool has = false; int w = 0, h = 0; };

// <animSheet ... fw="N" fh="N" ...>path</animSheet>
int attrInt(const std::string& attrs, const char* key) {
    const std::string k = std::string(key) + "=\"";
    size_t p = 0;
    while ((p = attrs.find(k, p)) != std::string::npos) {
        if (p == 0 || !(isalnum((unsigned char)attrs[p - 1]) || attrs[p - 1] == '_')) {
            size_t q = p + k.size();
            int v = 0, digits = 0;
            while (q < attrs.size() && isdigit((unsigned char)attrs[q])) { v = v * 10 + (attrs[q] - '0'); ++q; ++digits; }
            if (digits && q < attrs.size() && attrs[q] == '"') return v;
            return -1;
        }
        p += k.size();
    }
    return -1;
}

void loadGrids(const FtlDat& dat, std::map<std::string, Grid>& grids) {
    for (const char* xml : {"data/animations.xml", "data/dlcAnimations.xml"}) {
        std::vector<uint8_t> raw;
        if (!dat.read(xml, raw)) continue;
        const std::string t(raw.begin(), raw.end());
        size_t p = 0;
        while ((p = t.find("<animSheet", p)) != std::string::npos) {
            const size_t ae = t.find('>', p);
            if (ae == std::string::npos) break;
            const char c = t[p + 10];
            if (c != ' ' && c != '\t' && c != '\r' && c != '\n' && c != '>') { p = ae; continue; }
            const std::string attrs = t.substr(p + 10, ae - (p + 10));
            const size_t te = t.find('<', ae + 1);
            if (te == std::string::npos) break;
            if (t.compare(te, 12, "</animSheet>") == 0) {
                std::string path = t.substr(ae + 1, te - ae - 1);
                while (!path.empty() && isspace((unsigned char)path.back())) path.pop_back();
                size_t s = 0;
                while (s < path.size() && isspace((unsigned char)path[s])) ++s;
                path = path.substr(s);
                const int fw = attrInt(attrs, "fw"), fh = attrInt(attrs, "fh");
                if (fw >= 0 && fh >= 0 && !path.empty()) grids["img/" + path] = Grid{true, fw, fh};
            }
            p = te;
        }
    }
    grids.emplace("img/effects/door_sheet.png", Grid{true, 35, 35});
}

// ------------------------------------------------------------------------------------------ SHA-256

struct Sha256 {
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    uint8_t buf[64];
    size_t n = 0;
    uint64_t total = 0;
    static uint32_t ror(uint32_t x, int r) { return (x >> r) | (x << (32 - r)); }
    void block(const uint8_t* p) {
        static const uint32_t K[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
            0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
            0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
            0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
            0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
            0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) w[i] = uint32_t(p[i * 4]) << 24 | uint32_t(p[i * 4 + 1]) << 16 | uint32_t(p[i * 4 + 2]) << 8 | p[i * 4 + 3];
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t t1 = hh + (ror(e, 6) ^ ror(e, 11) ^ ror(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
            const uint32_t t2 = (ror(a, 2) ^ ror(a, 13) ^ ror(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    void update(const uint8_t* p, size_t len) {
        total += len;
        while (len) {
            const size_t k = std::min(len, 64 - n);
            memcpy(buf + n, p, k);
            n += k; p += k; len -= k;
            if (n == 64) { block(buf); n = 0; }
        }
    }
    std::string hex() {
        const uint64_t bits = total * 8;
        const uint8_t one = 0x80, zero = 0;
        update(&one, 1);
        while (n != 56) update(&zero, 1);
        uint8_t l[8];
        for (int i = 0; i < 8; ++i) l[i] = uint8_t(bits >> (56 - 8 * i));
        update(l, 8);
        char out[65];
        for (int i = 0; i < 8; ++i) snprintf(out + i * 8, 9, "%08x", h[i]);
        return out;
    }
};

bool ownerMeta(const std::string& exe, std::vector<uint8_t>& out) {
    FILE* f = fopen(exe.c_str(), "rb");
    if (!f) return false;
    Sha256 s;
    std::vector<uint8_t> b(1 << 16);
    size_t n;
    while ((n = fread(b.data(), 1, b.size(), f)) > 0) s.update(b.data(), n);
    fclose(f);
    size_t sl = exe.find_last_of("/\\:");
    std::string name = sl == std::string::npos ? exe : exe.substr(sl + 1);
    const std::string t = "ftlpsp-owner 1\nname=" + name + "\nsha256=" + s.hex() + "\n";
    out.assign(t.begin(), t.end());
    return true;
}

// ------------------------------------------------------------------------------------------ menu art

const char* kStates[] = {"on", "select2", "off"};
struct Letter { char ch; const char* word; int idx; };
const Letter kLetters[] = {{'L', "tutorial", 7}, {'O', "options", 0}, {'A', "stats", 2}, {'D', "credits", 3}};
const char* kLoadWord = "LOAD";
constexpr int kGlow = 6;

bool loadMenu(const FtlDat& dat, const char* word, const char* state, Image& im) {
    std::vector<uint8_t> raw;
    return dat.read(std::string("img/main_menus/") + word + "_" + state + ".png", raw) && decodePng(raw.data(), raw.size(), im);
}

std::vector<std::pair<int, int>> letterCores(const Image& im) {
    std::vector<bool> bright;
    for (int x = 0; x < im.w; ++x) {
        int m = 0;
        for (int y = 0; y < im.h; ++y) {
            const uint8_t* p = im.px(x, y);
            m = std::max(m, p[3] * std::max({p[0], p[1], p[2]}) / 255);
        }
        bright.push_back(m > 200);
    }
    bright.push_back(false);
    std::vector<std::pair<int, int>> runs;
    int start = -1;
    for (int x = 0; x < int(bright.size()); ++x) {
        if (bright[size_t(x)] && start < 0) start = x;
        else if (!bright[size_t(x)] && start >= 0) { runs.push_back({start, x}); start = -1; }
    }
    return runs;
}

bool composeLoad(const FtlDat& dat, const std::string& name, Image& out) {  // img/main_menus/load_<state>.png
    const size_t us = name.rfind('_');
    const std::string state = name.substr(us + 1, name.size() - us - 5);
    std::vector<Image> pieces;
    const std::string text = kLoadWord;
    for (size_t i = 0; i < text.size(); ++i) {
        const Letter* L = nullptr;
        for (const Letter& l : kLetters)
            if (l.ch == text[i]) L = &l;
        Image on, st;
        if (!L || !loadMenu(dat, L->word, "on", on) || !loadMenu(dat, L->word, state.c_str(), st)) return false;
        const auto cores = letterCores(on);
        if (cores.size() != strlen(L->word) || L->idx >= int(cores.size())) return false;
        int a = cores[size_t(L->idx)].first, b = cores[size_t(L->idx)].second;
        if (i > 0) a -= 1;
        if (i + 1 < text.size()) b += 1;
        pieces.push_back(crop(st, a, 0, b, st.h));
    }
    const int h = pieces[0].h;
    Image lo, cr;
    if (!loadMenu(dat, "options", state.c_str(), lo) || !loadMenu(dat, "credits", state.c_str(), cr)) return false;
    Image left = crop(lo, 0, 0, kGlow, h), right = crop(cr, cr.w - kGlow, 0, cr.w, h);
    int total = 2 * kGlow;
    for (const Image& p : pieces) total += p.w;
    out.alloc(total, h);
    int x = 0;
    paste(out, left, x, 0); x += left.w;
    for (const Image& p : pieces) { paste(out, p, x, 0); x += p.w; }
    paste(out, right, x, 0);
    return true;
}

std::vector<std::string> syntheticNames() {
    std::vector<std::string> v;
    for (const char* s : kStates) v.push_back(std::string("img/main_menus/load_") + s + ".png");
    return v;
}

// ------------------------------------------------------------------------------------------ fonts

uint32_t rbe32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
uint32_t rbe16(const uint8_t* p) { return uint32_t(p[0]) << 8 | p[1]; }

struct Glyph { uint32_t cp; int x, y, w, h, by, lpad, rpad; };

bool convertFont(const std::vector<uint8_t>& d, std::vector<uint8_t>& fnt, std::vector<std::vector<uint8_t>>& texs) {
    if (d.size() < 16 || memcmp(d.data(), "FONT", 4)) return false;
    const int lineH = d[5], baseline = d[6];
    const uint32_t hdrSize = rbe32(&d[8]);
    const uint32_t count = rbe16(&d[12]), recSize = rbe16(&d[14]);
    if (recSize < 15) return false;
    std::vector<Glyph> gl;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t* r = &d[hdrSize + size_t(i) * recSize];
        if (size_t(r - d.data()) + 15 > d.size()) return false;
        Glyph g;
        g.cp = rbe32(r);
        g.x = int(rbe16(r + 4)); g.y = int(rbe16(r + 6));
        g.w = r[8]; g.h = r[9];
        g.by = int8_t(r[10]);
        g.lpad = int8_t(r[12]);
        g.rpad = int8_t(r[14]);
        gl.push_back(g);
    }
    struct Page { int w, h; size_t off; };
    std::vector<Page> pages;
    auto findTex = [&](size_t from) -> size_t {
        for (size_t i = from; i + 4 <= d.size(); ++i)
            if (!memcmp(&d[i], "TEX\n", 4)) return i;
        return std::string::npos;
    };
    size_t off = findTex(hdrSize + size_t(count) * recSize);
    while (off != std::string::npos) {
        const int w = int(rbe16(&d[off + 8])), h = int(rbe16(&d[off + 10]));
        const size_t px = off + 32;
        if (px + size_t(w) * h > d.size()) return false;
        pages.push_back({w, h, px});
        off = findTex(px + size_t(w) * h);
    }
    std::stable_sort(gl.begin(), gl.end(), [](const Glyph& a, const Glyph& b) { return a.cp < b.cp; });
    auto p16 = [&](int v) { fnt.push_back(uint8_t(v)); fnt.push_back(uint8_t(v >> 8)); };
    auto p32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) fnt.push_back(uint8_t(v >> (8 * i))); };
    fnt.assign({'F', 'N', uint8_t(lineH), uint8_t(baseline)});
    p16(int(gl.size())); p16(int(pages.size()));
    fnt.insert(fnt.end(), 8, 0);
    for (const Glyph& g : gl) {
        const int adv = std::max(0, std::min(127, g.lpad + g.w + g.rpad));
        p32(g.cp); p16(g.x); p16(g.y);
        fnt.push_back(uint8_t(g.w)); fnt.push_back(uint8_t(g.h)); fnt.push_back(uint8_t(int8_t(g.by)));
        fnt.push_back(uint8_t(int8_t(g.lpad))); fnt.push_back(uint8_t(int8_t(adv))); fnt.push_back(0); fnt.push_back(0); fnt.push_back(0);
    }
    int usedH = 1;
    for (const Glyph& g : gl) usedH = std::max(usedH, g.y + g.h);
    for (const Page& pg : pages) {
        const int h = std::min(pg.h, usedH + 1);
        Image im;
        im.alloc(pg.w, h);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < pg.w; ++x) {
                const uint8_t a = d[pg.off + size_t(y) * pg.w + x];
                uint8_t* p = im.px(x, y);
                p[0] = p[1] = p[2] = p[3] = a;
            }
        std::vector<uint8_t> payload;
        if (!encodeTexture(im, pg.w, h, -1, kMaxTex, payload)) return false;
        texs.push_back(std::move(payload));
    }
    return true;
}

// ------------------------------------------------------------------------------------------ images

// Big images (a 1280x720 background needs ~60 MB of working copies, HD ones more) are converted one at a time:
// three of them together exhaust the Vita's 96 MiB heap, the small ones run beside them.
Mutex g_bigMu;
struct BigGuard {
    bool on;
    explicit BigGuard(bool b) : on(b) { if (on) g_bigMu.lock(); }
    ~BigGuard() { if (on) g_bigMu.unlock(); }
};
uint32_t pngPixels(const std::vector<uint8_t>& raw) {  // IHDR width * height, 0 if not a PNG
    if (raw.size() < 24 || memcmp(raw.data(), "\x89PNG", 4)) return 0;
    auto be = [&](size_t o) { return uint32_t(raw[o]) << 24 | uint32_t(raw[o + 1]) << 16 | uint32_t(raw[o + 2]) << 8 | raw[o + 3]; };
    return be(16) * be(20);
}

struct ImgJob { std::string name; double scale; Grid grid; };

bool convertImage(const FtlDat& dat, const ImgJob& j, const std::set<std::string>& synth, std::vector<uint8_t>& payload, std::string& err) {
    std::string name = j.name;
    const bool hd = startsWith(name, kHdPrefix);
    if (hd) name = name.substr(strlen(kHdPrefix));
    Image im;
    std::unique_ptr<BigGuard> bigGuard;  // held until the function returns
    if (synth.count(name)) {
        if (!composeLoad(dat, name, im)) { err = "cannot compose"; return false; }
    } else {
        std::string src = name;
        if (startsWith(name, kUiFullPrefix)) src = "img/people/" + name.substr(strlen(kUiFullPrefix));
        std::vector<uint8_t> raw;
        if (!dat.read(src, raw)) { err = "read failed"; return false; }
        bigGuard = std::unique_ptr<BigGuard>(new BigGuard(pngPixels(raw) > 300000));
        if (!decodePng(raw.data(), raw.size(), im)) { err = std::string("png decode failed: ") + (pngFailureReason() ? pngFailureReason() : "?") + " (" + std::to_string(raw.size()) + " bytes)"; return false; }
    }
    const int ow = im.w, oh = im.h;
    Image px;
    if (hd) {
        if (ow == 1280 && oh == 720 && !j.grid.has && j.scale == kBaseScale) px = scaleTo(im, 960, 544);
        else px = scaleImage(im, std::min(1.0, j.scale * kHdFactor), j.grid.has, j.grid.w, j.grid.h);
        if (px.w > kHdMaxTex || px.h > kHdMaxTex)
            px = scaleImage(im, std::min(double(kHdMaxTex) / ow, double(kHdMaxTex) / oh) * 0.999, j.grid.has, j.grid.w, j.grid.h);
        if (!encodeHd(px, ow, oh, payload)) { err = "hd encode failed"; return false; }
        return true;
    }
    if (ow == 1280 && oh == 720 && !j.grid.has && j.scale == kBaseScale) px = scaleTo(im, 480, 272);
    else px = scaleImage(im, j.scale, j.grid.has, j.grid.w, j.grid.h);
    if (px.w > kMaxTex || px.h > kMaxTex)
        px = scaleImage(im, std::min(double(kMaxTex) / ow, double(kMaxTex) / oh) * 0.999, j.grid.has, j.grid.w, j.grid.h);
    if (!encodeTexture(px, ow, oh, -1, kMaxTex, payload)) { err = "encode failed"; return false; }
    return true;
}

// Runs fn(0..n-1) on `threads` workers; the calling thread (the one that owns the screen) only reports progress.
// Debug: the job each worker is on (read by the progress callback to find what a crash was converting).
const char* volatile g_cur[8];
std::atomic<int> g_slot(0);

struct ParJob {
    std::function<void(int)>* fn;
    std::atomic<int>* next;
    std::atomic<int>* done;
    std::atomic<bool>* stop;
    int n;
};

void* parWorker(void* p) {
    ParJob* j = static_cast<ParJob*>(p);
    for (;;) {
        const int i = j->next->fetch_add(1);
        if (i >= j->n || j->stop->load()) break;
        (*j->fn)(i);
        j->done->fetch_add(1);
    }
    return nullptr;
}

bool parallelFor(int n, int threads, const char* stage, const std::function<bool(const char*, int, int)>& progress,
                 std::function<void(int)> fn) {
    std::atomic<int> next(0), done(0);
    std::atomic<bool> stop(false);
    ParJob job{&fn, &next, &done, &stop, n};
    std::vector<pthread_t> th;
    for (int t = 0; t < threads; ++t) {
        pthread_attr_t at;
        pthread_attr_init(&at);
        pthread_attr_setstacksize(&at, 1024 * 1024);
        pthread_t id;
        if (pthread_create(&id, &at, parWorker, &job) == 0) th.push_back(id);
        pthread_attr_destroy(&at);
    }
    if (th.empty()) {  // no threads: do it here
        parWorker(&job);
    } else {
        while (done.load() < n && !stop.load()) {
            if (progress && !progress(stage, done.load(), n)) stop = true;
            struct timespec ts = {0, 100 * 1000 * 1000};
            nanosleep(&ts, nullptr);
        }
    }
    for (pthread_t id : th) pthread_join(id, nullptr);
    if (progress) progress(stage, done.load(), n);
    return !stop.load();
}

}  // namespace

std::string currentJobs() {
    std::string s;
    for (int i = 0; i < 8; ++i)
        if (g_cur[i]) s += std::string(g_cur[i]) + " ";
    return s;
}

Result run(const Options& o) {
    Result r;
    auto prog = [&](const char* st, int d, int t) { return !o.progress || o.progress(st, d, t); };
    FtlDat dat;
    if (!dat.open(o.datPath.c_str())) { r.errors.push_back("cannot open ftl.dat"); return r; }
    std::vector<uint8_t> owner;
    if (!ownerMeta(o.exePath, owner)) { r.errors.push_back("cannot read the game executable"); return r; }
    std::map<std::string, Grid> grids;
    loadGrids(dat, grids);
    PakBuilder pak;
    if (!pak.begin(o.outPath.c_str())) { r.errors.push_back("cannot create the temporary file"); return r; }
    pak.add("meta/owner.txt", TYPE_DATA, owner, false);

    std::vector<ImgJob> imgs;
    struct AudioJob { std::string name; int mode; };
    std::vector<AudioJob> auds;
    std::vector<std::string> dataFiles, fonts;
    for (const DatEntry& e : dat.entries()) {
        const std::string& n = e.name;
        if (excluded(n)) continue;
        if (!o.only.empty() && !globMatch(o.only.c_str(), n.c_str())) continue;
        if (startsWith(n, "img/") && endsWith(n, ".png")) {
            const auto g = grids.find(n);
            const Grid gr = g == grids.end() ? Grid{} : g->second;
            imgs.push_back({n, scaleFor(n), gr});
            if (startsWith(n, "img/people/") && endsWith(n, "_base.png")) imgs.push_back({kUiFullPrefix + n.substr(11), 1.0, gr});
        } else if (startsWith(n, "data/") && (endsWith(n, ".xml") || endsWith(n, ".txt"))) dataFiles.push_back(n);
        else if (startsWith(n, "fonts/") && endsWith(n, ".font")) fonts.push_back(n);
        else if (startsWith(n, "audio/waves/") && (endsWith(n, ".ogg") || endsWith(n, ".wav"))) auds.push_back({n, 0});
        else if (startsWith(n, "audio/music/") && endsWith(n, ".ogg") && !o.noMusic) auds.push_back({n, 1});
    }
    std::set<std::string> synth;
    for (const std::string& n : syntheticNames())
        if (o.only.empty() || globMatch(o.only.c_str(), n.c_str())) { synth.insert(n); imgs.push_back({n, scaleFor(n), Grid{}}); }
    if (o.hd) {
        const size_t n0 = imgs.size();
        for (size_t i = 0; i < n0; ++i)
            if (imgs[i].scale < 1.0) imgs.push_back({kHdPrefix + imgs[i].name, imgs[i].scale, imgs[i].grid});
    }

    std::vector<uint8_t> buf;
    int step = 0, total = int(dataFiles.size() + fonts.size());
    for (const std::string& n : dataFiles) {
        if (!prog("data", step++, total)) return r;
        if (!dat.read(n, buf) || !pak.add(n, TYPE_DATA, buf, true)) r.errors.push_back(n + ": data failed");
    }
    for (const std::string& n : fonts) {
        if (!prog("data", step++, total)) return r;
        std::vector<uint8_t> fnt;
        std::vector<std::vector<uint8_t>> texs;
        if (!dat.read(n, buf) || !convertFont(buf, fnt, texs)) { r.errors.push_back(n + ": font failed"); continue; }
        pak.add(n, TYPE_FONT, fnt, true);
        for (size_t i = 0; i < texs.size(); ++i) pak.add(n + "#" + std::to_string(i), TYPE_TEX, texs[i], true);
    }
    // Audio first: the music decoders want big blocks, and the heap is still unfragmented.
    std::stable_sort(auds.begin(), auds.end(), [](const AudioJob& a, const AudioJob& b) { return a.mode > b.mode; });
    Mutex errMu;
    auto fail = [&](const std::string& m) {
        Lock g(errMu);
        r.errors.push_back(m);
    };
    const int nt = o.threads < 1 ? 1 : o.threads;
    // Music holds ~25 MB per file (ogg + ADPCM + decoder): one at a time on the Vita's 96 MiB heap.
    if (!parallelFor(int(auds.size()), 1, "audio", o.progress, [&](int i) {
            uint8_t* out = nullptr;
            std::vector<uint8_t> in, data;
            int n = -1;
            if (dat.read(auds[size_t(i)].name, in))
                n = fa_convert(in.data(), int(in.size()), endsWith(auds[size_t(i)].name, ".wav"), o.audioRate, auds[size_t(i)].mode, &out);
            if (n <= 0) { fail(auds[size_t(i)].name + ": audio failed (" + std::to_string(n) + ")"); return; }
            data.assign(out, out + n);
            fa_free(out);
            in.clear();
            in.shrink_to_fit();
            pak.add(auds[size_t(i)].name, auds[size_t(i)].mode ? TYPE_MUSIC : TYPE_SOUND, data, auds[size_t(i)].mode == 0);
        }))
        return r;
    if (!parallelFor(int(imgs.size()), nt, "images", o.progress, [&](int i) {
            g_cur[i & 7] = imgs[size_t(i)].name.c_str();
            std::string err;
            std::vector<uint8_t> data;
            if (!convertImage(dat, imgs[size_t(i)], synth, data, err)) { fail(imgs[size_t(i)].name + ": " + err); return; }
            pak.add(imgs[size_t(i)].name, TYPE_TEX, data, true);
        }))
        return r;
    prog("write", 0, 1);
    r.entries = pak.count();
    r.ok = pak.finish(&r.bytes) && r.errors.empty();
    if (!r.ok && r.errors.empty()) r.errors.push_back("Cannot write the PAK: the disk is probably full (about 700 MB free are needed).");
    return r;
}

}  // namespace conv
