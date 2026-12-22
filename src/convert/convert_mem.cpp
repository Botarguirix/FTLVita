#include "convert/convert_mem.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef __vita__
#include <psp2/kernel/sysmem.h>

#include "convert/convert_mutex.h"
#endif

namespace conv {
namespace {
#ifdef __vita__
constexpr size_t kBigMin = 128 * 1024;  // smaller requests stay on the heap
constexpr size_t kOff = 64;             // blocks are handed out at base + 64: (p & 4095) == 64 marks a candidate
constexpr int kSlots = 1024;
struct Slot {
    void* p = nullptr;
    SceUID uid = -1;
    size_t size = 0;
};
Slot gSlots[kSlots];
volatile int gLive = 0;
Mutex gMu;  // global: a function-local static would need the thread-safe-statics guard, a no-op on VitaSDK
Mutex& mu() { return gMu; }
// Finds the slot of a big block (caller holds the lock).
Slot* find(void* p) {
    for (int i = 0; i < kSlots; ++i)
        if (gSlots[i].p == p) return &gSlots[i];
    return nullptr;
}
bool isCandidate(void* p) { return gLive > 0 && (reinterpret_cast<uintptr_t>(p) & 4095) == kOff; }
#endif
}  // namespace

void* bigMalloc(size_t n) {
#ifdef __vita__
    if (n >= kBigMin) {
        const size_t total = (n + kOff + 4095) & ~size_t(4095);
        SceUID uid = sceKernelAllocMemBlock("conv", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, int(total), nullptr);
        if (uid >= 0) {
            void* base = nullptr;
            if (sceKernelGetMemBlockBase(uid, &base) >= 0 && base) {
                void* p = static_cast<char*>(base) + kOff;
                Lock lk(mu());
                if (Slot* s = find(nullptr)) {
                    s->p = p;
                    s->uid = uid;
                    s->size = total - kOff;
                    ++gLive;
                    return p;
                }
            }
            sceKernelFreeMemBlock(uid);
        }
        // fall through to the heap if the system refuses the block or the table is full
    }
#endif
    return malloc(n ? n : 1);
}

void bigFree(void* p) {
    if (!p) return;
#ifdef __vita__
    if (isCandidate(p)) {
        SceUID uid = -1;
        {
            Lock lk(mu());
            if (Slot* s = find(p)) {
                uid = s->uid;
                s->p = nullptr;
                --gLive;
            }
        }
        if (uid >= 0) {
            sceKernelFreeMemBlock(uid);
            return;
        }
    }
#endif
    free(p);
}

void* bigRealloc(void* p, size_t n) {
    if (!p) return bigMalloc(n);
#ifdef __vita__
    if (isCandidate(p)) {
        size_t old = 0;
        {
            Lock lk(mu());
            if (Slot* s = find(p)) old = s->size;
        }
        if (old) {
            if (n <= old) return p;
            void* q = bigMalloc(n);
            if (q) {
                memcpy(q, p, old);
                bigFree(p);
            }
            return q;
        }
    }
#endif
    return realloc(p, n);
}
}  // namespace conv
