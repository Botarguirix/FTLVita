#include "convert/convert_dat.h"

#include <algorithm>
#include <cstring>

#include <zlib.h>

namespace conv {

static uint32_t be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
static uint16_t be16(const uint8_t* p) { return uint16_t(p[0] << 8 | p[1]); }

FtlDat::~FtlDat() {
    if (f_) fclose(f_);
}

bool FtlDat::open(const char* path) {
    f_ = fopen(path, "rb");
    if (!f_) return false;
    uint8_t h[16];
    if (fread(h, 1, 16, f_) != 16 || memcmp(h, "PKG\n", 4)) return false;
    const uint16_t hdrSize = be16(h + 4), entSize = be16(h + 6);
    const uint32_t count = be32(h + 8), namesSize = be32(h + 12);
    if (hdrSize != 16 || entSize < 20) return false;
    std::vector<uint8_t> raw(size_t(count) * entSize), names(namesSize);
    if (fread(raw.data(), 1, raw.size(), f_) != raw.size() || fread(names.data(), 1, names.size(), f_) != names.size()) return false;
    entries_.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t* r = &raw[size_t(i) * entSize];
        DatEntry e;
        const uint32_t fn = be32(r + 4), no = fn & 0xFFFFFF;
        if (no >= namesSize) return false;
        e.name = reinterpret_cast<const char*>(&names[no]);
        e.deflated = (fn >> 24) & 1;
        e.offset = be32(r + 8);
        e.size = be32(r + 12);
        e.unpacked = be32(r + 16);
        entries_.push_back(std::move(e));
    }
    return true;
}

const DatEntry* FtlDat::find(const std::string& name) const {
    for (const DatEntry& e : entries_)
        if (e.name == name) return &e;
    return nullptr;
}

bool FtlDat::read(const DatEntry& e, std::vector<uint8_t>& out) const {
    std::vector<uint8_t> raw(e.size);
    {
        Lock g(m_);
        if (fseek(f_, long(e.offset), SEEK_SET) != 0 || fread(raw.data(), 1, raw.size(), f_) != raw.size()) return false;
    }
    if (!e.deflated) {
        out = std::move(raw);
        return out.size() == e.unpacked;
    }
    out.resize(e.unpacked);
    uLongf n = e.unpacked;
    return uncompress(out.data(), &n, raw.data(), uLong(raw.size())) == Z_OK && n == e.unpacked;
}

bool FtlDat::read(const std::string& name, std::vector<uint8_t>& out) const {
    const DatEntry* e = find(name);
    return e && read(*e, out);
}

// ------------------------------------------------------------------------------------------------ PAK

uint32_t fnv1a32(const std::string& s) {
    uint32_t h = 0x811C9DC5u;
    for (unsigned char c : s) {
        h ^= c;
        h *= 0x01000193u;
    }
    return h;
}

PakBuilder::~PakBuilder() {
    if (out_) fclose(out_);
}

bool PakBuilder::begin(const char* outPath) {
    out_ = fopen(outPath, "w+b");
    if (!out_) return false;
    static const uint8_t zeros[64] = {0};
    pos_ = 64;
    return fwrite(zeros, 1, 64, out_) == 64;
}

bool PakBuilder::add(const std::string& name, int type, const std::vector<uint8_t>& data, bool compress) {
    Item it{name, 0, 0, uint32_t(data.size()), uint16_t(type), 0};
    const std::vector<uint8_t>* src = &data;
    std::vector<uint8_t> z;
    if (compress && !data.empty()) {
        uLongf n = compressBound(uLong(data.size()));
        z.resize(n);
        if (compress2(z.data(), &n, data.data(), uLong(data.size()), 9) == Z_OK && n < data.size()) {
            z.resize(n);
            src = &z;
            it.flags = 1;
        }
    }
    Lock g(m_);  // compression above runs unlocked
    it.off = uint32_t(pos_);
    it.size = uint32_t(src->size());
    if (!src->empty() && fwrite(src->data(), 1, src->size(), out_) != src->size()) return bad_ = true, false;
    const size_t pad = ((src->size() + 63) & ~size_t(63)) - src->size();
    static const uint8_t zeros[64] = {0};
    if (pad && fwrite(zeros, 1, pad, out_) != pad) return bad_ = true, false;
    pos_ += src->size() + pad;
    items_.push_back(std::move(it));
    return true;
}

static void le32(std::vector<uint8_t>& v, uint32_t x) {
    for (int i = 0; i < 4; ++i) v.push_back(uint8_t(x >> (8 * i)));
}
static void le16(std::vector<uint8_t>& v, uint32_t x) {
    v.push_back(uint8_t(x));
    v.push_back(uint8_t(x >> 8));
}

bool PakBuilder::finish(uint64_t* bytes) {
    std::vector<size_t> order(items_.size());
    std::vector<uint32_t> hashes(items_.size());
    for (size_t i = 0; i < items_.size(); ++i) {
        order[i] = i;
        hashes[i] = fnv1a32(items_[i].name);
    }
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        return hashes[a] != hashes[b] ? hashes[a] < hashes[b] : items_[a].name < items_[b].name;
    });
    std::vector<uint8_t> names;
    std::vector<uint32_t> nameOff(items_.size());
    for (size_t i : order) {
        nameOff[i] = uint32_t(names.size());
        names.insert(names.end(), items_[i].name.begin(), items_[i].name.end());
        names.push_back(0);
    }
    const uint32_t tocOff = uint32_t(pos_), namesOff = tocOff + 24 * uint32_t(items_.size());
    std::vector<uint8_t> tail;
    for (size_t i : order) {
        const Item& it = items_[i];
        le32(tail, hashes[i]);
        le32(tail, nameOff[i]);
        le32(tail, it.off);
        le32(tail, it.size);
        le32(tail, it.raw);
        le16(tail, it.type);
        le16(tail, it.flags);
    }
    tail.insert(tail.end(), names.begin(), names.end());
    std::vector<uint8_t> head;
    head.insert(head.end(), {'F', 'P', 'A', 'K'});
    for (uint32_t v : {1u, uint32_t(items_.size()), tocOff, namesOff, uint32_t(names.size()), 0u, 0u}) le32(head, v);
    bool ok = fwrite(tail.data(), 1, tail.size(), out_) == tail.size() && fseek(out_, 0, SEEK_SET) == 0 &&
              fwrite(head.data(), 1, head.size(), out_) == head.size() && fflush(out_) == 0 && !bad_;
    if (bytes) *bytes = pos_ + tail.size();
    fclose(out_);
    out_ = nullptr;
    return ok;
}

}  // namespace conv
