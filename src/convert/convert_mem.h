// Allocator for the converter's large buffers (decoded PNGs, resample and texture buffers).
// On the Vita they come from separate system memory blocks instead of the 96 MiB newlib heap: with three
// worker threads the heap fragmented until a 2.7 MB request failed with 80 MB free (docs/mechanics/AUDIT.md
// is unrelated; see README "convert on the Vita"). Everywhere else this is plain malloc / free.
#pragma once
#include <stddef.h>

namespace conv {
void* bigMalloc(size_t n);
void* bigRealloc(void* p, size_t n);
void bigFree(void* p);
}  // namespace conv
