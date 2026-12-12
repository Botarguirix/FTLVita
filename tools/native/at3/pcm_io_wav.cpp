// PCM input/output for atracdenc without libsndfile: 16-bit PCM RIFF/WAVE only, which is all the
// converter feeds it (tools/pbp_art.py writes the clip). Implements atracdenc's IPCMProviderImpl
// (src/wav.h). MIT, part of FTL-PSP; atracdenc itself is LGPL-2.1.
#include "wav.h"
#include "utf8_file.h"

#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace {

uint32_t Rd32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
uint16_t Rd16(const uint8_t* p) { return p[0] | p[1] << 8; }

class TWavIn : public IPCMProviderImpl {
public:
    explicit TWavIn(const std::string& path) {
        FILE* f = NAtracDEnc::FOpenUtf8(path, "rb");  // UTF-8 path (wide API on Windows)
        if (!f) throw std::runtime_error("unable to open input file '" + path + "'");
        std::vector<uint8_t> d;
        uint8_t buf[65536];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) d.insert(d.end(), buf, buf + n);
        std::fclose(f);
        if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) || std::memcmp(d.data() + 8, "WAVE", 4))
            throw std::runtime_error("input is not a RIFF/WAVE file");
        size_t o = 12;
        bool fmt = false;
        while (o + 8 <= d.size()) {
            const uint32_t sz = Rd32(&d[o + 4]);
            const size_t body = o + 8;
            if (body + sz > d.size()) break;
            if (!std::memcmp(&d[o], "fmt ", 4) && sz >= 16) {
                if (Rd16(&d[body]) != 1 || Rd16(&d[body + 14]) != 16)
                    throw std::runtime_error("input WAV must be 16-bit PCM");
                Channels = Rd16(&d[body + 2]);
                Rate = Rd32(&d[body + 4]);
                fmt = true;
            } else if (!std::memcmp(&d[o], "data", 4) && fmt && Channels) {
                Samples.resize(sz / 2);
                for (size_t i = 0; i < Samples.size(); i++)
                    Samples[i] = (int16_t)Rd16(&d[body + 2 * i]) / 32768.0f;
                Frames = Samples.size() / Channels;
            }
            o = body + sz + (sz & 1);
        }
        if (!fmt || !Channels || !Frames) throw std::runtime_error("input WAV has no fmt/data");
    }
    size_t GetChannelsNum() const override { return Channels; }
    size_t GetSampleRate() const override { return Rate; }
    size_t GetTotalSamples() const override { return Frames; }
    size_t Read(TPCMBuffer& buf, size_t sz) override {
        const size_t n = std::min(sz, Frames - Pos);
        std::memcpy(buf[0], &Samples[Pos * Channels], n * Channels * sizeof(float));
        Pos += n;
        return n;
    }
    size_t Write(const TPCMBuffer&, size_t) override { throw std::runtime_error("read-only"); }

private:
    std::vector<float> Samples;
    size_t Channels = 0, Rate = 0, Frames = 0, Pos = 0;
};

}  // namespace

IPCMProviderImpl* CreatePCMIOReadImpl(const std::string& path) { return new TWavIn(path); }

IPCMProviderImpl* CreatePCMIOWriteImpl(const std::string&, int, int) {
    throw std::runtime_error("decoding to WAV is not built in");
}
