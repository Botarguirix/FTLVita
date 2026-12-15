// Minimal platform stubs so core code links into unit tests.
#include <stdarg.h>
#include <stdio.h>

#include <chrono>

#include "platform/platform.h"

namespace plat {
void log(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}
uint64_t timeUs() {
    using namespace std::chrono;
    return uint64_t(duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count());
}
}  // namespace plat
