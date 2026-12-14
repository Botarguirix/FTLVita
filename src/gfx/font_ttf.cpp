// TrueType fonts in place of the game's bitmap fonts (MODS > Font, PS Vita).
//
// The original font still gives every metric: line height, baseline, the set of characters and each
// advance, so text keeps its exact width and every layout stays put. Only the glyph images change:
// each one is rasterised from the TTF at twice the screen density (the Vita view) into one atlas page,
// and a half-size copy is made for the PSP view. The TTF is scaled so its capital H matches the
// original's height, or less when its 'n' would be wider than the original's (wide fonts overflowed).
#include "gfx/font.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "platform/platform.h"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "third_party/stb_truetype.h"

namespace gfx {

bool Font::loadTtf(const core::Pak& pak, const char* name, const uint8_t* ttf, int size) {
    if (!ttf || size <= 0 || !loadTable(pak, name)) return false;
    stbtt_fontinfo fi;
    if (!stbtt_InitFont(&fi, ttf, stbtt_GetFontOffsetForIndex(ttf, 0))) {
        plat::log("font: %s: not a TrueType font", name);
        unload();
        return false;
    }
    // Scale: HD pixels (twice the logical screen) per font unit.
    const Glyph* gH = glyph('H');
    const Glyph* gn = glyph('n');
    const int capH = gH && gH->h ? gH->h : lineH_ * 2 / 3;
    int bx0, by0, bx1, by1;
    float s = stbtt_ScaleForPixelHeight(&fi, 2.0f * lineH_ * 0.8f);
    if (stbtt_GetCodepointBox(&fi, 'H', &bx0, &by0, &bx1, &by1) && by1 > 0) s = 2.0f * capH / float(by1);
    if (gn && gn->advance > 0) {
        int adv = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&fi, 'n', &adv, &lsb);
        if (adv > 0) {
            const float sn = 2.0f * gn->advance * 1.1f / float(adv);
            if (sn < s) s = sn;
        }
    }

    // Shelf-pack the HD bitmaps; every origin and size is even so the half-size copy lines up exactly.
    constexpr int kW = 512, kPad = 2;
    struct Box { int hx, hy, ox, oy, bw, bh, x0, y0, x1, y1; bool ok; };
    Box* box = static_cast<Box*>(calloc(size_t(count_), sizeof(Box)));
    if (!box) {
        unload();
        return false;
    }
    int penX = 0, penY = 0, rowH = 0, missing = 0;
    for (int i = 0; i < count_; ++i) {
        Glyph& g = glyphs_[i];
        Box& b = box[i];
        if (!stbtt_FindGlyphIndex(&fi, int(g.cp))) {  // not in this font: the original glyph (its pages follow ours)
            g.page = uint8_t(g.page + 1);
            if (g.cp > ' ') ++missing;
            continue;
        }
        stbtt_GetCodepointBitmapBox(&fi, int(g.cp), s, s, &b.x0, &b.y0, &b.x1, &b.y1);
        if (b.x1 <= b.x0 || b.y1 <= b.y0) {  // space and friends
            g.w = g.h = 0;
            continue;
        }
        const int ex0 = b.x0 & ~1, ey0 = b.y0 & ~1;  // floor to even (negative too)
        b.ox = b.x0 - ex0;
        b.oy = b.y0 - ey0;
        b.bw = (b.x1 - ex0 + 1) & ~1;
        b.bh = (b.y1 - ey0 + 1) & ~1;
        if (b.bw > 2 * 255 || b.bh > 2 * 255) {  // too big for a glyph record: the original
            g.page = uint8_t(g.page + 1);
            ++missing;
            continue;
        }
        if (penX + b.bw > kW) {
            penX = 0;
            penY += rowH + kPad;
            rowH = 0;
        }
        b.hx = penX;
        b.hy = penY;
        penX += b.bw + kPad;
        if (b.bh > rowH) rowH = b.bh;
        b.ok = true;
        g.x = uint16_t(b.hx / 2);
        g.y = uint16_t(b.hy / 2);
        g.w = uint8_t(b.bw / 2);
        g.h = uint8_t(b.bh / 2);
        g.bearingX = int8_t(ex0 / 2);
        g.bearingY = int8_t(-ey0 / 2);  // top above the baseline
        g.page = 0;
    }
    const int kH = (penY + rowH + 1) & ~1;
    uint8_t* alpha = static_cast<uint8_t*>(calloc(size_t(kW) * (kH > 0 ? kH : 2), 1));
    uint8_t* hd = static_cast<uint8_t*>(malloc(size_t(kW) * (kH > 0 ? kH : 2) * 4));
    uint8_t* base = static_cast<uint8_t*>(malloc(size_t(kW / 2) * (kH > 0 ? kH / 2 : 1) * 4));
    if (!alpha || !hd || !base || kH <= 0) {
        free(alpha); free(hd); free(base); free(box);
        unload();
        return false;
    }
    for (int i = 0; i < count_; ++i) {
        const Box& b = box[i];
        if (!b.ok) continue;
        stbtt_MakeCodepointBitmap(&fi, alpha + size_t(b.hy + b.oy) * kW + b.hx + b.ox, b.x1 - b.x0, b.y1 - b.y0, kW, s, s,
                                  int(glyphs_[i].cp));
    }
    free(box);
    // Premultiplied white: every channel = alpha. Half-size copy: 2x2 average.
    for (size_t p = 0; p < size_t(kW) * kH; ++p) memset(hd + p * 4, alpha[p], 4);
    for (int y = 0; y < kH / 2; ++y)
        for (int x = 0; x < kW / 2; ++x) {
            const uint8_t* a = alpha + size_t(y * 2) * kW + x * 2;
            memset(base + (size_t(y) * (kW / 2) + x) * 4, (a[0] + a[1] + a[kW] + a[kW + 1] + 2) / 4, 4);
        }
    free(alpha);
    const int origPages = pageCount_;
    pageCount_ = 1;
    const bool ok = textureFromRgba(pages_[0], kW / 2, kH / 2, base, kW, kH, hd);  // takes `base`
    free(hd);
    if (ok && missing)
        for (int i = 0; i < origPages && pageCount_ < kMaxPages; ++i) {
            char tn[128];
            snprintf(tn, sizeof tn, "%s#%d", name, i);
            loadTexture(pak, tn, pages_[pageCount_++]);
        }
    if (!ok) {
        unload();
        return false;
    }
    plat::log("font: %s from TTF, scale %.4f, atlas %dx%d, %d characters missing", name, double(s), kW, kH, missing);
    return true;
}

}  // namespace gfx
