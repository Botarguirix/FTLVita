// Touch zones (PS Vita front panel) for the menus and dialogs: while drawing, a list registers the
// rect of each row with the selection it sets; a tap on one in the next frame selects that row and
// presses its button (X by default), so every screen keeps its own D-pad logic. The combat field
// handles its taps itself (ShipViewer::touchCombat) when no zone takes them.
#pragma once
#include <stdint.h>

#include "platform/platform.h"

namespace ui::touch {

void clear();  // before drawing a frame
// `sel` (may be null) is set to `idx` on a tap; `button` is then pressed for the frame.
void add(int x, int y, int w, int h, int* sel, int idx, uint32_t button = plat::BTN_CROSS);
template <class T>
void add(int x, int y, int w, int h, const T* sel, int idx, uint32_t button = plat::BTN_CROSS) {
    add(x, y, w, h, const_cast<int*>(reinterpret_cast<const int*>(sel)), idx, button);
}
// Before updating: a tap on a zone of the last frame selects and presses (and is used up: true).
bool apply(plat::InputState& in);

}  // namespace ui::touch
