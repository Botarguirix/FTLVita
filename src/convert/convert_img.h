// Image half of the on-device converter: a C++ port of tools/img.py (Pillow + numpy) that produces the same
// PAK texture payloads (docs/formats/pak.md "TEX entry"). Everything is premultiplied RGBA8 until encoding.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace conv {

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> p;  // w*h*4, RGBA
    uint8_t* px(int x, int y) { return &p[(size_t(y) * w + x) * 4]; }
    const uint8_t* px(int x, int y) const { return &p[(size_t(y) * w + x) * 4]; }
    void alloc(int W, int H) { w = W; h = H; p.assign(size_t(W) * H * 4, 0); }
};

constexpr int kMaxTex = 512;
constexpr int kHdMaxTex = 2048;
constexpr double kHdFactor = 2.0;

const char* pngFailureReason();  // of the last decodePng failure on this thread (stb_image)
bool decodePng(const uint8_t* data, size_t len, Image& out);         // straight RGBA (PIL convert("RGBA"))
Image crop(const Image& im, int x0, int y0, int x1, int y1);         // outside the image = transparent black
void paste(Image& dst, const Image& src, int x, int y);

Image scaleTo(const Image& im, int w, int h);                        // img.scale_to  -> premultiplied
Image scaleImage(const Image& im, double scale, bool hasGrid, int gw, int gh);  // img.scale_image -> premultiplied

// img.encode_texture / img.encode_hd. psm: -1 = automatic. Returns false when the size exceeds maxTex.
bool encodeTexture(const Image& premul, int origW, int origH, int forcePsm, int maxTex, std::vector<uint8_t>& payload);
bool encodeHd(const Image& premul, int origW, int origH, std::vector<uint8_t>& payload);

}  // namespace conv
