#include "ui/touch.h"

namespace ui::touch {

namespace {
struct Zone {
    int16_t x, y, w, h;
    int* sel;
    int idx;
    uint32_t button;
};
constexpr int kMax = 64;
Zone g_zones[kMax];
int g_count = 0;
}  // namespace

void clear() { g_count = 0; }

void add(int x, int y, int w, int h, int* sel, int idx, uint32_t button) {
    if (g_count < kMax && w > 0 && h > 0) g_zones[g_count++] = Zone{int16_t(x), int16_t(y), int16_t(w), int16_t(h), sel, idx, button};
}

bool apply(plat::InputState& in) {
    if (!in.touchPressed) return false;
    for (int i = g_count - 1; i >= 0; --i) {  // drawn last = on top
        const Zone& z = g_zones[i];
        if (in.tx < z.x || in.ty < z.y || in.tx >= z.x + z.w || in.ty >= z.y + z.h) continue;
        if (z.sel) *z.sel = z.idx;
        in.pressed |= z.button;
        in.held |= z.button;
        in.touchPressed = false;
        plat::log("touch: zone %d at %d,%d (sel %d, button %03x)", i, in.tx, in.ty, z.idx, unsigned(z.button));
        return true;
    }
    return false;
}

}  // namespace ui::touch
