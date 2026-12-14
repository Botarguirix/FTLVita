#include "core/pak.h"

#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "platform/platform.h"

namespace core {

namespace {
struct Header {
    char magic[4];
    uint32_t version, count, tocOff, namesOff, namesSize, flags, reserved;
};
static_assert(sizeof(Header) == 32, "header layout");
constexpr uint32_t kVersion = 1;
constexpr uint16_t kFlagZlib = 1;
}  // namespace

uint32_t fnv1a32(const char* s) {
    uint32_t h = 0x811C9DC5u;
    for (; *s; ++s) {
        h ^= uint8_t(*s);
        h *= 0x01000193u;
    }
    return h;
}

bool Pak::open(const char* path) {
    close();
    f_ = fopen(path, "rb");
    if (!f_) {
        plat::log("pak: cannot open %s", path);
        return false;
    }
    Header h;
    if (fread(&h, sizeof h, 1, f_) != 1 || memcmp(h.magic, "FPAK", 4) != 0 || h.version != kVersion) {
        plat::log("pak: bad header in %s", path);
        close();
        return false;
    }
    count_ = h.count;
    toc_ = static_cast<PakEntry*>(malloc(sizeof(PakEntry) * count_));
    names_ = static_cast<char*>(malloc(h.namesSize));
    bool ok = toc_ && names_ && fseek(f_, long(h.tocOff), SEEK_SET) == 0 &&
              fread(toc_, sizeof(PakEntry), count_, f_) == count_ && fseek(f_, long(h.namesOff), SEEK_SET) == 0 &&
              fread(names_, 1, h.namesSize, f_) == h.namesSize;
    if (!ok) {
        plat::log("pak: truncated %s", path);
        close();
        return false;
    }
    plat::log("pak: %s, %u entries", path, unsigned(count_));
    return true;
}

void Pak::close() {
    if (f_) fclose(f_);
    free(toc_);
    free(names_);
    f_ = nullptr;
    toc_ = nullptr;
    names_ = nullptr;
    count_ = 0;
}

const PakEntry* Pak::find(const char* name) const {
    uint32_t h = fnv1a32(name);
    // lower_bound on hash
    uint32_t lo = 0, hi = count_;
    while (lo < hi) {
        uint32_t mid = (lo + hi) / 2;
        if (toc_[mid].hash < h) lo = mid + 1;
        else hi = mid;
    }
    for (uint32_t i = lo; i < count_ && toc_[i].hash == h; ++i)
        if (strcmp(names_ + toc_[i].nameOff, name) == 0) return &toc_[i];
    return nullptr;
}

#ifdef __vita__
// Vita: newlib's stdio refills its small buffer with one sceIoRead per kilobyte (~8 ms for an 11 KB texture
// from the memory card); read() takes the whole request in one call.
#include <unistd.h>
extern "C" int fileno(FILE*);  // not declared under -std=c++17
static bool rawRead(FILE* f, uint32_t off, void* dst, uint32_t n) {
    const int fd = fileno(f);
    if (fd < 0 || lseek(fd, off_t(off), SEEK_SET) != off_t(off)) return false;
    uint8_t* p = static_cast<uint8_t*>(dst);
    while (n) {
        const ssize_t r = ::read(fd, p, n);
        if (r <= 0) return false;
        p += r;
        n -= uint32_t(r);
    }
    return true;
}
#else
static bool rawRead(FILE* f, uint32_t off, void* dst, uint32_t n) {
    return fseek(f, long(off), SEEK_SET) == 0 && fread(dst, 1, n, f) == n;
}
#endif

bool Pak::readAt(uint32_t off, void* dst, uint32_t n) const { return rawRead(f_, off, dst, n); }

PakStats g_pakStats;
const PakStats& pakStats() { return g_pakStats; }

bool Pak::read(const PakEntry& e, void* dst) const {
    const uint64_t t0 = plat::timeUs();
    if (!f_) return false;
    if (!(e.flags & kFlagZlib)) {
        const bool r = readAt(e.offset, dst, e.size);
        g_pakStats.reads++;
        g_pakStats.bytes += e.size;
        g_pakStats.ioUs += uint32_t(plat::timeUs() - t0);
        return r;
    }
    void* tmp = malloc(e.size);
    if (!tmp) return false;
    bool ok = readAt(e.offset, tmp, e.size);
    const uint64_t t1 = plat::timeUs();
    if (ok) {
        uLongf out = e.rawSize;
        ok = uncompress(static_cast<Bytef*>(dst), &out, static_cast<const Bytef*>(tmp), e.size) == Z_OK && out == e.rawSize;
    }
    g_pakStats.reads++;
    g_pakStats.bytes += e.size;
    g_pakStats.ioUs += uint32_t(t1 - t0);
    g_pakStats.inflateUs += uint32_t(plat::timeUs() - t1);
    free(tmp);
    if (!ok) plat::log("pak: read failed for %s", name(e));
    return ok;
}

}  // namespace core
