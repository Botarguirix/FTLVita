// ftl.dat (PKG archive) reader and FTLPSP.PAK writer for the on-device converter.
#pragma once
#include <cstdint>
#include <cstdio>
#include "convert/convert_mutex.h"
#include <string>
#include <vector>

namespace conv {

struct DatEntry {
    std::string name;
    uint32_t offset = 0, size = 0, unpacked = 0;
    bool deflated = false;
};

class FtlDat {
public:
    ~FtlDat();
    bool open(const char* path);
    const std::vector<DatEntry>& entries() const { return entries_; }
    const DatEntry* find(const std::string& name) const;
    bool read(const DatEntry& e, std::vector<uint8_t>& out) const;
    bool read(const std::string& name, std::vector<uint8_t>& out) const;

private:
    FILE* f_ = nullptr;
    mutable Mutex m_;  // one FILE*: seek + read are one step
    std::vector<DatEntry> entries_;
};

enum PakType { TYPE_RAW = 0, TYPE_TEX = 1, TYPE_DATA = 2, TYPE_FONT = 3, TYPE_SOUND = 4, TYPE_MUSIC = 5 };

// Entries are written to the output file as they are produced (one image in memory at a time): header slot (64
// bytes, filled in last), 64-byte aligned data, then the TOC sorted by (fnv1a32, name) and the names. The reader
// only follows the offsets in the header, so the sections may come in any order.
class PakBuilder {
public:
    ~PakBuilder();
    bool begin(const char* outPath);
    bool add(const std::string& name, int type, const std::vector<uint8_t>& data, bool compress);
    bool finish(uint64_t* bytes = nullptr);
    size_t count() const { return items_.size(); }

private:
    struct Item { std::string name; uint32_t off, size, raw; uint16_t type, flags; };
    Mutex m_;  // add() may be called from several threads
    FILE* out_ = nullptr;
    uint64_t pos_ = 0;
    bool bad_ = false;  // a write failed (disk full?): finish() then fails
    std::vector<Item> items_;
};

uint32_t fnv1a32(const std::string& s);

}  // namespace conv
