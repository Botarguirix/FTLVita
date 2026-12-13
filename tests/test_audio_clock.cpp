// Audio main-thread clock (src/audio/audio_clock.h): the integer nanosecond clock must make the
// same late-start / forget / eviction decisions as the double-seconds clock it replaced.
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "audio/audio_clock.h"
#include "core/rng.h"

extern int g_fail, g_pass;
#define ACHECK(cond)                                                                                  \
    do {                                                                                              \
        if (cond) ++g_pass;                                                                           \
        else { ++g_fail; fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond); } \
    } while (0)

namespace {

// The rules as audio.cpp wrote them with `double now_` (seconds) before the integer clock.
struct OldClock {
    double now = 0;
    void advance(float dt) { now += double(dt); }
    bool lateStillStarts(double at) const { return now - at < 0.35; }
    bool lateExpired(double at) const { return now - at > 2.0; }
    bool mayBeInVoice(double lastUse, int frames, int rate) const {
        const float seconds = rate > 0 ? float(frames) / float(rate) : 0.0f;
        return now - lastUse < double(seconds) + 1.0;
    }
};

// Decisions may only differ when the old clock was within `eps` seconds of a threshold (float dt
// rounding vs whole nanoseconds).
bool near(double v, double threshold, double eps = 2e-5) { return fabs(v - threshold) < eps; }

void testFixedCases() {
    using namespace audio;
    ACHECK(secondsToNs(0.35f) == 349999994);  // the float nearest 0.35
    ACHECK(secondsToNs(1.0f / 60.0f) == 16666668);
    ACHECK(secondsToNs(0) == 0 && secondsToNs(-1.0f) == 0 && secondsToNs(NAN) == 0);
    ACHECK(framesToNs(22050, 22050) == 1000000000);
    ACHECK(framesToNs(1, 22050) == 45352);  // rounded up
    ACHECK(framesToNs(100, 0) == 0);

    Clock c;
    const Nanos asked = c.now;
    for (int i = 0; i < 20; ++i) c.advance(1.0f / 60.0f);  // 0.333 s
    ACHECK(lateStillStarts(c, asked) && !lateExpired(c, asked));
    c.advance(1.0f / 60.0f);  // 21 frames = 0.35 s: no longer "within" 0.35 s, as before
    ACHECK(!lateStillStarts(c, asked) && !lateExpired(c, asked));
    while (c.now - asked <= 2000000000) {
        ACHECK(!lateExpired(c, asked));
        c.advance(1.0f / 60.0f);
    }
    ACHECK(lateExpired(c, asked));

    // A 2 s sound used at t: kept until 3 s after, evictable from then on.
    Clock e;
    const Nanos len = framesToNs(44100, 22050);
    e.advance(5.0f);
    const Nanos used = e.now;
    e.advance(2.999f);
    ACHECK(mayBeInVoice(e, used, len));
    e.advance(0.001f);
    ACHECK(!mayBeInVoice(e, used, len));

    // An event stamped later than now (same frame) is never "in the past".
    ACHECK(c.since(c.now + 5) == 0);
}

// Random frame times (60 fps, 30 fps drops, load hitches) and random events: every decision
// matches the old clock, except right at a threshold. Also runs long enough (~10 h) to show no drift.
void testMatchesOldClock() {
    using namespace audio;
    core::Rng rng(0xA0D10C1Cu);
    OldClock o;
    Clock n;
    struct Ev {
        double atOld;
        Nanos atNew;
        int frames, rate;
    };
    Ev ev[16] = {};
    int mismatches = 0, checks = 0;
    for (int frame = 0; frame < 2200000; ++frame) {
        const int r = rng.range(0, 99);
        const float dt = r < 85 ? 1.0f / 60.0f : r < 97 ? 1.0f / 30.0f : float(rng.range(1, 900)) / 1000.0f;
        o.advance(dt);
        n.advance(dt);
        Ev& e = ev[frame & 15];
        if (rng.range(0, 7) == 0) {  // a new play() / use
            e.atOld = o.now;
            e.atNew = n.now;
            e.frames = rng.range(0, 22050 * 8);
            e.rate = rng.range(0, 9) == 0 ? 44100 : 22050;
        }
        const double age = o.now - e.atOld;
        const double len = double(float(e.frames) / float(e.rate));
        ++checks;
        if (o.lateStillStarts(e.atOld) != lateStillStarts(n, e.atNew) && !near(age, 0.35)) ++mismatches;
        if (o.lateExpired(e.atOld) != lateExpired(n, e.atNew) && !near(age, 2.0)) ++mismatches;
        if (o.mayBeInVoice(e.atOld, e.frames, e.rate) != mayBeInVoice(n, e.atNew, framesToNs(uint32_t(e.frames), uint32_t(e.rate))) &&
            !near(age, len + 1.0))
            ++mismatches;
    }
    ACHECK(checks == 2200000);
    ACHECK(mismatches == 0);
    if (mismatches) fprintf(stderr, "audio clock: %d of %d decisions differ\n", mismatches, checks);
    // Same elapsed time within 1 ms after hours of frames.
    const double drift = fabs(o.now - double(n.now) / 1e9);
    ACHECK(o.now > 36000.0 && drift < 0.001);
    if (drift >= 0.001) fprintf(stderr, "audio clock: drift %.6f s after %.0f s\n", drift, o.now);
}

}  // namespace

void testAudioClock() {
    testFixedCases();
    testMatchesOldClock();
}
