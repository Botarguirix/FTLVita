#include "core/owner.h"

#ifdef __vita__
#include <fcntl.h>
#include <unistd.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/sha256.h"
#include "platform/platform.h"

namespace core {

bool parseOwnerMeta(const char* text, size_t n, OwnerMeta& out) {
    bool magic = false, haveName = false, haveHash = false;
    size_t i = 0;
    while (i < n) {
        size_t e = i;
        while (e < n && text[e] != '\n') ++e;
        size_t len = e - i;
        if (len && text[i + len - 1] == '\r') --len;
        char line[128];
        if (len < sizeof line) {
            memcpy(line, text + i, len);
            line[len] = 0;
            if (strcmp(line, "ftlpsp-owner 1") == 0) magic = true;
            else if (strncmp(line, "name=", 5) == 0) {
                const char* nm = line + 5;
                size_t l = strlen(nm);
                // A bare file name only: no path tricks.
                if (l > 0 && l < sizeof out.name && !strchr(nm, '/') && !strchr(nm, '\\') && !strchr(nm, ':') &&
                    strcmp(nm, "..") != 0) {
                    memcpy(out.name, nm, l + 1);
                    haveName = true;
                }
            } else if (strncmp(line, "sha256=", 7) == 0) {
                haveHash = fromHex(line + 7, out.hash, 32);
            }
        }
        i = e + 1;
    }
    return magic && haveName && haveHash;
}

bool readOwnerMeta(const Pak& pak, OwnerMeta& out) {
    const PakEntry* e = pak.find("meta/owner.txt");
    if (!e || e->rawSize == 0 || e->rawSize > 1024) return false;
    char buf[1024];
    if (!pak.read(*e, buf)) return false;
    return parseOwnerMeta(buf, e->rawSize, out);
}

#ifdef __vita__
namespace {
// Exactly one SHA-256 stream. The reader fills the other buffer while
// the worker processes this one. count is 0 when idle, -1 to stop.
struct DigestWorker {
    Sha256 sha;
    int count = 0;
    const uint8_t* data = nullptr;

    void submit(const uint8_t* block, int size) {
        while (__atomic_load_n(&count, __ATOMIC_ACQUIRE) != 0) plat::sleepMs(1);
        data = block;
        __atomic_store_n(&count, size, __ATOMIC_RELEASE);
    }
    static void run(void* context) {
        DigestWorker& w = *static_cast<DigestWorker*>(context);
        for (;;) {
            const int n = __atomic_load_n(&w.count, __ATOMIC_ACQUIRE);
            if (n < 0) return;
            if (n == 0) {
                plat::sleepMs(1);
                continue;
            }
            w.sha.update(w.data, size_t(n));
            __atomic_store_n(&w.count, 0, __ATOMIC_RELEASE);
        }
    }
};
}  // namespace
#endif

bool hashFile(const char* path, uint8_t out[32], OwnerProgress progress, void* user) {
#ifdef __vita__
    // As in Pak::readAt, bypass newlib's small stdio refills. Keep a single
    // SHA-256 stream and consume every byte even if read() returns short.
    const int fd = ::open(path, O_RDONLY);
    if (fd < 0) return false;
    const off_t size = ::lseek(fd, 0, SEEK_END);
    if (size < 0 || ::lseek(fd, 0, SEEK_SET) != 0) {
        ::close(fd);
        return false;
    }
    constexpr size_t blockSize = 256 * 1024;
    alignas(64) static uint8_t fallback[64 * 1024];
    const uint64_t total = uint64_t(size);
    DigestWorker worker;
    auto* buffers = total > blockSize ? static_cast<uint8_t*>(malloc(2 * blockSize)) : nullptr;
    const uintptr_t thread = buffers ? plat::threadStart(DigestWorker::run, &worker, 64, "ftl_digest") : 0;
    uint64_t done = 0, lastReport = 0, readUs = 0, waitUs = 0;
    unsigned slot = 0;
    bool ok = false;
    for (;;) {
        uint8_t* chunk = buffers ? buffers + slot * blockSize : fallback;
        const uint64_t t0 = plat::timeUs();
        const ssize_t n = ::read(fd, chunk, buffers ? blockSize : sizeof fallback);
        const uint64_t t1 = plat::timeUs();
        readUs += t1 - t0;
        if (n <= 0) {
            ok = n == 0 && done == total;
            break;
        }
        if (uint64_t(n) > total - done) break;
        if (thread) {
            worker.submit(chunk, int(n));
            slot ^= 1;
        } else {
            worker.sha.update(chunk, size_t(n));
        }
        waitUs += plat::timeUs() - t1;
        done += uint64_t(n);
        if (progress && (done - lastReport >= 1024 * 1024 || done == total)) {
            lastReport = done;
            progress(done, total, user);
        }
    }
    if (thread) {
        worker.submit(nullptr, -1);  // waits for the last block, even on a read error
        plat::threadJoin(thread);
    }
    free(buffers);
    if (::close(fd) != 0 || !ok) return false;
    worker.sha.final(out);
    plat::log("owner IO v2: bytes %llu, worker %d, read %u ms, wait or hash %u ms",
              (unsigned long long)done, thread != 0, unsigned(readUs / 1000), unsigned(waitUs / 1000));
    return true;
#else
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    uint64_t total = 0;
    if (fseek(f, 0, SEEK_END) == 0) {
        long sz = ftell(f);
        total = sz > 0 ? uint64_t(sz) : 0;
        fseek(f, 0, SEEK_SET);
    }
    static uint8_t chunk[64 * 1024];
    Sha256 h;
    uint64_t done = 0, lastReport = 0;
    for (;;) {
        size_t n = fread(chunk, 1, sizeof chunk, f);
        if (n) h.update(chunk, n);
        done += n;
        if (progress && done - lastReport >= 512 * 1024) {
            lastReport = done;
            progress(done, total, user);
        }
        if (n < sizeof chunk) break;
    }
    const bool ok = !ferror(f);
    fclose(f);
    if (ok) h.final(out);
    return ok;
#endif
}

OwnerResult verifyOwner(const OwnerMeta& meta, const char* dir, OwnerProgress progress, void* user) {
    char path[320];
    snprintf(path, sizeof path, "%s%s", dir, meta.name);
    uint8_t got[32];
    if (!hashFile(path, got, progress, user)) return OwnerResult::Missing;
    return memcmp(got, meta.hash, 32) == 0 ? OwnerResult::Ok : OwnerResult::Mismatch;
}

OwnerResult checkOwner(const Pak& pak, const char* dir, OwnerMeta& meta, OwnerProgress progress, void* user) {
    if (!readOwnerMeta(pak, meta)) return OwnerResult::NoMeta;
    return verifyOwner(meta, dir, progress, user);
}

}  // namespace core
