// On-device converter: ftl.dat + the game executable -> FTLPSP.PAK (C++ port of tools/convert.py).
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace conv {

struct Options {
    std::string datPath;       // ftl.dat
    std::string exePath;       // FTLGame.exe (hashed into meta/owner.txt)
    std::string outPath;       // written directly (name it .part and rename when ok)
    bool hd = true;            // hd/<name> copies for the Vita
    bool noMusic = false;
    int audioRate = 44100;
    int threads = 3;           // image workers (3 = 13.5 min on the Vita; buffers over 128 KB live outside the heap, convert_mem.h)
    std::string only;          // glob, debug
    // stage is a short label; done/total count the items of that stage. Return false to cancel.
    std::function<bool(const char* stage, int done, int total)> progress;
};

struct Result {
    bool ok = false;
    uint64_t bytes = 0;
    size_t entries = 0;
    std::vector<std::string> errors;
};

Result run(const Options& o);
std::string currentJobs();  // debug: names of the image jobs most recently started

bool globMatch(const char* pat, const char* s);  // fnmatch: '*' crosses '/', '?' one char

}  // namespace conv
