// Desktop driver for the on-device converter (src/convert): ftl.dat + exe -> PAK. Used to validate it against tools/convert.py.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "convert/convert_run.h"
int main(int argc, char** argv) {
    if (argc < 4) { fprintf(stderr, "usage: convert_cli ftl.dat game.exe out.PAK [--only GLOB] [--no-hd] [--rate N] [--no-music]\n"); return 2; }
    conv::Options o;
    o.datPath = argv[1]; o.exePath = argv[2]; o.outPath = argv[3];
    for (int i = 4; i < argc; ++i) {
        if (!strcmp(argv[i], "--only") && i + 1 < argc) o.only = argv[++i];
        else if (!strcmp(argv[i], "--no-hd")) o.hd = false;
        else if (!strcmp(argv[i], "--no-music")) o.noMusic = true;
        else if (!strcmp(argv[i], "--threads") && i + 1 < argc) o.threads = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--rate") && i + 1 < argc) o.audioRate = atoi(argv[++i]);
    }
    int last = -1; std::string lastStage;
    o.progress = [&](const char* st, int d, int t) {
        if (lastStage != st || d / 200 != last / 200) { fprintf(stderr, "  %s %d/%d\n", st, d, t); last = d; lastStage = st; }
        return true;
    };
    conv::Result r = conv::run(o);
    for (auto& e : r.errors) fprintf(stderr, "ERROR %s\n", e.c_str());
    printf("%s: %zu entries, %llu bytes\n", r.ok ? "ok" : "FAILED", r.entries, (unsigned long long)r.bytes);
    return r.ok ? 0 : 1;
}
