// PS Vita backend for ftl-psp (third_party/ftl-psp): vitaGL fixed function, sceCtrl, sceAudioOut.
// The game keeps its 480x272 logical screen; the projection maps it 2:1 onto the 960x544 display.
// Data lives in ux0:data/FTLPSP/ (FTLPSP.PAK + the game executable it was converted from, log.txt,
// env.txt with FTLPSP_* test variables, SAVEDATA/ with the saves as plain files).
#include "platform/platform.h"

#include <psp2/apputil.h>
#include <psp2/audioout.h>
#include <psp2/ctrl.h>
#include <psp2/ime_dialog.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>
#include <psp2/touch.h>
#include <vitaGL.h>

#include <malloc.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#include <strings.h>
#include <unistd.h>

#include <algorithm>
#include <string>
#include <vector>

// newlib heap for the game; vitaGL takes its pools from what is left. The PSP build lives in ~48 MB.
extern "C" {
unsigned int _newlib_heap_size_user = 96u * 1024u * 1024u;
unsigned int sceUserMainThreadStackSize = 2u * 1024u * 1024u;
}

extern "C" int setenv(const char*, const char*, int);  // newlib; hidden by -std=c++17

namespace plat {
namespace {

constexpr const char* kDir = "ux0:data/FTLPSP/";
constexpr int kDisplayW = 960, kDisplayH = 544;

FILE* g_log = nullptr;
bool g_hd = false;  // Vita view (settings: Display)
uint32_t g_prevHeld = 0;
long g_frameLimit = 0, g_frames = 0;

void loadEnvFile() {
    char path[128];
    snprintf(path, sizeof path, "%senv.txt", kDir);
    FILE* f = fopen(path, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char* eq = strchr(line, '=');
        if (line[0] == '#' || !eq) continue;
        *eq = 0;
        setenv(line, eq + 1, 1);
        log("env: %s=%s", line, eq + 1);
    }
    fclose(f);
}

int8_t axis(unsigned char v) {
    int c = int(v) - 128;
    if (c > -24 && c < 24) return 0;
    if (c > 127) c = 127;
    if (c < -127) c = -127;
    return int8_t(c);
}

uint32_t expand(uint32_t v, int bits) {
    const uint32_t m = (1u << bits) - 1;
    return (v * 255 + m / 2) / m;
}

// PSP texture block (optionally swizzled, T8 with an 8888 CLUT, or 16/32-bit) -> RGBA8 rows of the
// content area, premultiplied as the converter wrote them.
void decodeTexture(const TexDesc& d, std::vector<uint8_t>& out) {
    const int bpp = d.psm == PSM_T8 ? 1 : d.psm == PSM_8888 ? 4 : 2;
    const int wb = d.bufW * bpp;
    const uint8_t* src = static_cast<const uint8_t*>(d.pixels);
    static std::vector<uint8_t> lin;
    const uint8_t* rows = src;
    if (d.swizzled) {
        lin.resize(size_t(wb) * d.bufH);
        const int blocksPerRow = wb / 16;
        for (int y = 0; y < d.bufH; ++y) {
            const uint8_t* blockRow = src + size_t(y / 8) * blocksPerRow * 128 + (y % 8) * 16;
            uint8_t* o = &lin[size_t(y) * wb];
            for (int xb = 0; xb < blocksPerRow; ++xb) memcpy(o + xb * 16, blockRow + xb * 128, 16);
        }
        rows = lin.data();
    }
    out.resize(size_t(d.w) * d.h * 4);
    const uint32_t* clut = static_cast<const uint32_t*>(d.clut);
    uint32_t* o = reinterpret_cast<uint32_t*>(out.data());
    for (int y = 0; y < d.h; ++y) {
        const uint8_t* p = rows + size_t(y) * wb;
        if (d.psm == PSM_T8) {
            for (int x = 0; x < d.w; ++x) *o++ = clut[p[x]];
        } else if (d.psm == PSM_8888) {
            memcpy(o, p, size_t(d.w) * 4);
            o += d.w;
        } else {
            for (int x = 0; x < d.w; ++x) {
                const uint32_t v = p[x * 2] | (p[x * 2 + 1] << 8);
                uint32_t r, g, b, a;
                if (d.psm == PSM_5650) {
                    r = expand(v & 31, 5); g = expand((v >> 5) & 63, 6); b = expand((v >> 11) & 31, 5); a = 255;
                } else if (d.psm == PSM_5551) {
                    r = expand(v & 31, 5); g = expand((v >> 5) & 31, 5); b = expand((v >> 10) & 31, 5);
                    a = (v >> 15) ? 255 : 0;
                } else {
                    r = expand(v & 15, 4); g = expand((v >> 4) & 15, 4); b = expand((v >> 8) & 15, 4);
                    a = expand((v >> 12) & 15, 4);
                }
                *o++ = r | (g << 8) | (b << 16) | (a << 24);
            }
        }
    }
}

struct Tex {
    GLuint id = 0;
    uint16_t w = 0, h = 0;
};
constexpr int kMaxTex = 2048;
Tex g_tex[kMaxTex];

// Vertex streams for one draw call (client arrays, vitaGL copies them at draw time).
struct V {
    float x, y;
    float u, v;
    uint32_t c;
};
std::vector<V> g_v;
bool g_texturing = false;

void setTexturing(bool on) {
    if (on == g_texturing) return;
    g_texturing = on;
    if (on) {
        glEnable(GL_TEXTURE_2D);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    } else {
        glDisable(GL_TEXTURE_2D);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    }
}

void flushTriangles() {
    if (g_v.empty()) return;
    glVertexPointer(2, GL_FLOAT, sizeof(V), &g_v[0].x);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(V), &g_v[0].c);
    if (g_texturing) glTexCoordPointer(2, GL_FLOAT, sizeof(V), &g_v[0].u);
    glDrawArrays(GL_TRIANGLES, 0, GLsizei(g_v.size()));
    g_v.clear();
}

}  // namespace

bool init() {
    mkdir("ux0:data", 0777);
    mkdir("ux0:data/FTLPSP", 0777);
    char path[128];
    snprintf(path, sizeof path, "%slog.txt", kDir);
    g_log = fopen(path, "w");
    loadEnvFile();
    if (const char* fl = getenv("FTLPSP_FRAMES")) g_frameLimit = atol(fl);

    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    log("clock: cpu %d / bus %d / gpu %d MHz", scePowerGetArmClockFrequency(), scePowerGetBusClockFrequency(),
        scePowerGetGpuClockFrequency());

    SceAppUtilInitParam ip{};
    SceAppUtilBootParam bp{};
    sceAppUtilInit(&ip, &bp);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);

    vglInitExtended(0, kDisplayW, kDisplayH, 8 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    vglWaitVblankStart(GL_TRUE);
    glViewport(0, 0, kDisplayW, kDisplayH);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, kScreenW, kScreenH, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);  // premultiplied alpha everywhere
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    g_v.reserve(6 * 4096);

    struct mallinfo mi = mallinfo();
    log("FTLPSP Vita init ok: newlib heap %u MiB (in use %u KB), GL %s", _newlib_heap_size_user >> 20,
        unsigned(mi.uordblks / 1024), (const char*)glGetString(GL_VERSION));
    return true;
}

void shutdown() {
    log("FTLPSP shutdown");
    if (g_log) fclose(g_log);
    g_log = nullptr;
    sceKernelExitProcess(0);
}

bool shouldQuit() { return g_frameLimit > 0 && g_frames >= g_frameLimit; }

void pollInput(InputState& in) {
    SceCtrlData pad{};
    if (!textInputActive()) sceCtrlPeekBufferPositive(0, &pad, 1);  // the system keyboard owns the pad
    uint32_t b = 0;
    auto map = [&](unsigned vita, uint32_t mine) { if (pad.buttons & vita) b |= mine; };
    map(SCE_CTRL_UP, BTN_UP);
    map(SCE_CTRL_DOWN, BTN_DOWN);
    map(SCE_CTRL_LEFT, BTN_LEFT);
    map(SCE_CTRL_RIGHT, BTN_RIGHT);
    map(SCE_CTRL_CROSS, BTN_CROSS);
    map(SCE_CTRL_CIRCLE, BTN_CIRCLE);
    map(SCE_CTRL_SQUARE, BTN_SQUARE);
    map(SCE_CTRL_TRIANGLE, BTN_TRIANGLE);
    map(SCE_CTRL_LTRIGGER, BTN_L);
    map(SCE_CTRL_RTRIGGER, BTN_R);
    map(SCE_CTRL_START, BTN_START);
    map(SCE_CTRL_SELECT, BTN_SELECT);
    // Test runs: FTLPSP_PRESS="frame:mask,..." as on the desktop build.
    static const char* script = getenv("FTLPSP_PRESS");
    for (const char* p = script; p && *p;) {
        char* end;
        const long f = strtol(p, &end, 10);
        if (*end != ':') break;
        const unsigned long m = strtoul(end + 1, &end, 0);
        if (f == g_frames) b |= uint32_t(m);
        if (*end != ',') break;
        p = end + 1;
    }
    in.held = b;
    in.pressed = b & ~g_prevHeld;
    in.released = ~b & g_prevHeld;
    g_prevHeld = b;
    in.ax = axis(pad.lx);
    in.ay = axis(pad.ly);
    // Front panel: 1920x1088 units over the 960x544 screen, 4 units per logical pixel. Test runs:
    // FTLPSP_TOUCH="frame:x:y,..." taps (pressed that frame, released the next).
    SceTouchData td{};
    bool down = sceTouchPeek(SCE_TOUCH_PORT_FRONT, &td, 1) > 0 && td.reportNum > 0;
    int x = down ? td.report[0].x / 4 : in.tx, y = down ? td.report[0].y / 4 : in.ty;
    static const char* tscript = getenv("FTLPSP_TOUCH");
    for (const char* p = tscript; p && *p;) {
        char* end;
        const long f = strtol(p, &end, 10);
        if (*end != ':') break;
        const long px = strtol(end + 1, &end, 10);
        if (*end != ':') break;
        const long py = strtol(end + 1, &end, 10);
        if (f == g_frames) {
            down = true;
            x = int(px);
            y = int(py);
        }
        if (*end != ',') break;
        p = end + 1;
    }
    in.touchPressed = down && !in.touchHeld;
    in.touchReleased = !down && in.touchHeld;
    in.touchHeld = down;
    in.tx = int16_t(x < 0 ? 0 : x >= kScreenW ? kScreenW - 1 : x);
    in.ty = int16_t(y < 0 ? 0 : y >= kScreenH ? kScreenH - 1 : y);
}

uint64_t timeUs() { return sceKernelGetProcessTimeWide(); }

void log(const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (g_log) {
        fprintf(g_log, "[%8.3f] %s\n", sceKernelGetProcessTimeWide() / 1e6, buf);
        fflush(g_log);
    }
}

void beginFrame(uint32_t clearAbgr) {
    glClearColor((clearAbgr & 0xFF) / 255.0f, ((clearAbgr >> 8) & 0xFF) / 255.0f, ((clearAbgr >> 16) & 0xFF) / 255.0f,
                 (clearAbgr >> 24) / 255.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

void drawQuads(const Quad* q, int n) {
    if (n <= 0) return;
    setTexturing(false);
    for (int i = 0; i < n; ++i) {
        const float x0 = q[i].x, y0 = q[i].y, x1 = x0 + q[i].w, y1 = y0 + q[i].h;
        const uint32_t c = q[i].abgr;
        g_v.push_back({x0, y0, 0, 0, c});
        g_v.push_back({x1, y0, 0, 0, c});
        g_v.push_back({x1, y1, 0, 0, c});
        g_v.push_back({x0, y0, 0, 0, c});
        g_v.push_back({x1, y1, 0, 0, c});
        g_v.push_back({x0, y1, 0, 0, c});
    }
    flushTriangles();
}

bool imeShowing();
void imeTick();

void endFrame() {
    static uint64_t t0 = 0, sumCpu = 0, maxCpu = 0;
    static int n = 0, slow = 0;
    const uint64_t t1 = timeUs();
    vglSwapBuffers(imeShowing() ? GL_TRUE : GL_FALSE);
    imeTick();
    const uint64_t t2 = timeUs();
    if (t0) {
        const uint64_t cpu = t1 - t0;
        sumCpu += cpu;
        if (cpu > maxCpu) maxCpu = cpu;
        if (t2 - t0 > 17000) ++slow;
        if (++n == 600) {
            log("frame: cpu avg %.2f ms max %.2f, over 16.7 ms %d/600", double(sumCpu) / n / 1000.0,
                double(maxCpu) / 1000.0, slow);
            sumCpu = maxCpu = 0;
            n = slow = 0;
        }
    }
    t0 = timeUs();
    ++g_frames;
}

TexHandle createTexture(const TexDesc& d) {
    for (int i = 1; i < kMaxTex; ++i) {
        if (g_tex[i].id) continue;
        // Vita view: upload the HD copy; u/v keep the base size (g_tex w/h), so drawing is unchanged.
        const TexDesc& src = (g_hd && d.hd) ? *d.hd : d;
        static std::vector<uint8_t> rgba;
        decodeTexture(src, rgba);
        GLuint id = 0;
        glGenTextures(1, &id);
        if (!id) {
            log("createTexture: glGenTextures failed");
            return 0;
        }
        glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, src.w, src.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        g_tex[i] = {id, d.w, d.h};
        return TexHandle(i);
    }
    log("createTexture: out of handles");
    return 0;
}

void destroyTexture(TexHandle t) {
    if (t > 0 && t < kMaxTex && g_tex[t].id) {
        glDeleteTextures(1, &g_tex[t].id);
        g_tex[t] = Tex{};
    }
}

void drawSprites(TexHandle t, const Sprite* s, int n, bool linear) {
    if (n <= 0 || t == 0 || t >= kMaxTex || !g_tex[t].id) return;
    const Tex& tx = g_tex[t];
    setTexturing(true);
    glBindTexture(GL_TEXTURE_2D, tx.id);
    const GLint f = linear ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
    const float su = 1.0f / tx.w, sv = 1.0f / tx.h;
    for (int i = 0; i < n; ++i) {
        const Sprite& sp = s[i];
        // texture corners TL, TR, BR, BL (same mapping as the PSP backend)
        float tu[4] = {sp.u0, sp.u1, sp.u1, sp.u0}, tv[4] = {sp.v0, sp.v0, sp.v1, sp.v1};
        if (sp.flipX) {
            float a = tu[0]; tu[0] = tu[1]; tu[1] = a;
            a = tu[2]; tu[2] = tu[3]; tu[3] = a;
        }
        float sx[4] = {sp.x, sp.x + sp.w, sp.x + sp.w, sp.x}, sy[4] = {sp.y, sp.y, sp.y + sp.h, sp.y + sp.h};
        if (sp.angle != 0.0f) {
            const float cx = sp.x + sp.w * 0.5f, cy = sp.y + sp.h * 0.5f;
            const float cs = cosf(sp.angle), sn = sinf(sp.angle);
            for (int j = 0; j < 4; ++j) {
                const float dx = sx[j] - cx, dy = sy[j] - cy;
                sx[j] = cx + dx * cs - dy * sn;
                sy[j] = cy + dx * sn + dy * cs;
            }
        }
        V c[4];
        for (int j = 0; j < 4; ++j) {
            const int k = (j - sp.rot + 8) & 3;
            c[j] = {sx[j], sy[j], tu[k] * su, tv[k] * sv, sp.abgr};
        }
        g_v.push_back(c[0]); g_v.push_back(c[1]); g_v.push_back(c[2]);
        g_v.push_back(c[0]); g_v.push_back(c[2]); g_v.push_back(c[3]);
    }
    flushTriangles();
}

// ---- Audio: one BGM port fed by a thread on core 1. ----
namespace {
constexpr int kAudioFrames = 1024;
AudioMixFn g_mix = nullptr;
void* g_mixUser = nullptr;
volatile bool g_audioRun = false;
SceUID g_audioThread = -1;
int g_audioPort = -1;
alignas(64) int16_t g_abuf[2][kAudioFrames * 2];

int audioThread(SceSize, void*) {
    int cur = 0;
    while (g_audioRun) {
        g_mix(g_abuf[cur], kAudioFrames, g_mixUser);
        sceAudioOutOutput(g_audioPort, g_abuf[cur]);
        cur ^= 1;
    }
    sceAudioOutOutput(g_audioPort, nullptr);
    return 0;
}
}  // namespace

bool audioStart(AudioMixFn mix, void* user) {
    if (g_audioRun || !mix) return false;
    if (const char* e = getenv("FTLPSP_AUDIO"))
        if (atoi(e) == 0) return false;
    g_audioPort = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, kAudioFrames, kAudioRate, SCE_AUDIO_OUT_MODE_STEREO);
    if (g_audioPort < 0) {
        log("audio: no port (%08x)", unsigned(g_audioPort));
        return false;
    }
    int vol[2] = {SCE_AUDIO_VOLUME_0DB, SCE_AUDIO_VOLUME_0DB};
    sceAudioOutSetVolume(g_audioPort, SceAudioOutChannelFlag(SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH), vol);
    g_mix = mix;
    g_mixUser = user;
    g_audioRun = true;
    g_audioThread = sceKernelCreateThread("audio", audioThread, 0x10000100 - 32, 128 * 1024, 0, SCE_KERNEL_CPU_MASK_USER_1, nullptr);
    if (g_audioThread < 0 || sceKernelStartThread(g_audioThread, 0, nullptr) < 0) {
        log("audio: thread failed (%08x)", unsigned(g_audioThread));
        g_audioRun = false;
        sceAudioOutReleasePort(g_audioPort);
        g_audioPort = -1;
        return false;
    }
    return true;
}

void audioStop() {
    if (!g_audioRun) return;
    g_audioRun = false;
    sceKernelWaitThreadEnd(g_audioThread, nullptr, nullptr);
    sceKernelDeleteThread(g_audioThread);
    sceAudioOutReleasePort(g_audioPort);
    g_audioThread = -1;
    g_audioPort = -1;
}

namespace {
struct ThreadArgs {
    ThreadFn fn;
    void* user;
};
int threadTrampoline(SceSize, void* argp) {
    ThreadArgs a = *static_cast<ThreadArgs*>(argp);
    a.fn(a.user);
    return 0;
}
}  // namespace

uintptr_t threadStart(ThreadFn fn, void* user, int stackKB, const char* name) {
    // Below the main thread, on core 2: the loader never steals time from the game loop.
    SceUID t = sceKernelCreateThread(name, threadTrampoline, 0x10000100 + 16, stackKB * 1024 < 0x4000 ? 0x4000 : stackKB * 1024,
                                     0, SCE_KERNEL_CPU_MASK_USER_2, nullptr);
    if (t < 0) {
        log("thread %s: create failed (%08x)", name, unsigned(t));
        return 0;
    }
    ThreadArgs a{fn, user};
    if (sceKernelStartThread(t, sizeof a, &a) < 0) {
        sceKernelDeleteThread(t);
        return 0;
    }
    return uintptr_t(t);
}

void threadJoin(uintptr_t t) {
    if (!t) return;
    sceKernelWaitThreadEnd(SceUID(t), nullptr, nullptr);
    sceKernelDeleteThread(SceUID(t));
}

void sleepMs(int ms) { sceKernelDelayThread(SceUInt(ms) * 1000u); }

bool makeDir(const char* path) {
    struct stat st;
    if (stat(path, &st) == 0) return true;
    return mkdir(path, 0777) == 0;
}

// ---- Save data: plain files in ux0:data/FTLPSP/SAVEDATA/<kSaveGame><slot>/ (as the desktop build).
// List dialogs pick by themselves: the newest save (load) or the first free slot (save).
namespace {
constexpr int kMaxSlots = 16;
struct FileSave {
    bool pending = false;
    SaveOp op = SaveOp::Read;
    std::string slot;
    std::vector<std::string> slots;
    std::string data, title, detail;
    SaveStatus status = SaveStatus::Idle;
    std::string out, outSlot;
} g_save;

std::string saveDir(const std::string& slot) { return std::string(kDir) + "SAVEDATA/" + kSaveGame + slot + "/"; }

bool readAll(const std::string& path, std::string& out) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    char buf[4096];
    size_t n;
    out.clear();
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, n);
    fclose(f);
    return true;
}

bool writeAll(const std::string& path, const std::string& data) {
    const std::string tmp = path + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    const bool ok = fwrite(data.data(), 1, data.size(), f) == data.size();
    if (fclose(f) != 0 || !ok) return false;
    remove(path.c_str());  // sceIoRename does not replace an existing file
    return rename(tmp.c_str(), path.c_str()) == 0;
}

long long mtimeOf(const std::string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0 ? (long long)st.st_mtime : -1;
}

SaveStatus doRead(const std::string& slot) {
    if (!readAll(saveDir(slot) + "DATA.BIN", g_save.out)) return SaveStatus::NoData;
    g_save.outSlot = slot;
    return SaveStatus::Done;
}

SaveStatus doWrite(const std::string& slot) {
    makeDir((std::string(kDir) + "SAVEDATA").c_str());
    const std::string dir = saveDir(slot);
    makeDir(dir.c_str());
    if (!writeAll(dir + "DATA.BIN", g_save.data) || !writeAll(dir + "PARAM.TXT", g_save.title + "\n" + g_save.detail + "\n"))
        return SaveStatus::Failed;
    g_save.outSlot = slot;
    return SaveStatus::Done;
}
}  // namespace

static void savePump() {
    if (!g_save.pending) return;
    g_save.pending = false;
    FileSave& s = g_save;
    SaveStatus st = SaveStatus::Failed;
    switch (s.op) {
        case SaveOp::Read: st = doRead(s.slot); break;
        case SaveOp::Write: st = doWrite(s.slot); break;
        case SaveOp::Delete: {
            const std::string dir = saveDir(s.slot);
            const bool had = remove((dir + "DATA.BIN").c_str()) == 0;
            remove((dir + "PARAM.TXT").c_str());
            rmdir(dir.c_str());
            st = had ? SaveStatus::Done : SaveStatus::NoData;
            break;
        }
        case SaveOp::ListLoad: {
            std::string best;
            long long bestT = -1;
            for (const std::string& n : s.slots) {
                const long long t = mtimeOf(saveDir(n) + "DATA.BIN");
                if (t > bestT) best = n, bestT = t;
            }
            st = best.empty() ? SaveStatus::NoData : doRead(best);
            break;
        }
        case SaveOp::ListSave: {
            std::string to;
            for (const std::string& n : s.slots)
                if (to.empty() && mtimeOf(saveDir(n) + "DATA.BIN") < 0) to = n;
            st = doWrite(to.empty() ? s.slots[0] : to);
            break;
        }
    }
    log("savedata: op %d slot %s: %d", int(s.op), s.outSlot.empty() ? s.slot.c_str() : s.outSlot.c_str(), int(st));
    s.status = st;
}

bool saveStart(const SaveRequest& r) {
    if (g_save.pending) return false;
    const bool list = r.op == SaveOp::ListLoad || r.op == SaveOp::ListSave;
    const bool writes = r.op == SaveOp::Write || r.op == SaveOp::ListSave;
    if ((list ? !r.slots || !r.slots[0] : !r.slot) || (writes && (!r.data || r.size > kSaveMaxBytes))) return false;
    FileSave& s = g_save;
    s.op = r.op;
    s.slot = r.slot ? r.slot : "";
    s.slots.clear();
    for (int i = 0; list && i < kMaxSlots && r.slots[i]; ++i) s.slots.push_back(r.slots[i]);
    s.data.assign(writes ? static_cast<const char*>(r.data) : "", writes ? r.size : 0);
    s.title = r.title ? r.title : "";
    s.detail = r.detail ? r.detail : "";
    s.out.clear();
    s.outSlot.clear();
    s.status = SaveStatus::Busy;
    s.pending = true;
    savePump();  // file I/O is quick here; finish at once
    return true;
}

SaveStatus saveStatus() { return g_save.status; }

const uint8_t* saveData(uint32_t* size) {
    const bool has = g_save.status == SaveStatus::Done && !g_save.out.empty();
    if (size) *size = has ? uint32_t(g_save.out.size()) : 0;
    return has ? reinterpret_cast<const uint8_t*>(g_save.out.data()) : nullptr;
}

const char* saveSlot() { return g_save.outSlot.c_str(); }
bool saveDialogActive() { return false; }

// No system keyboard yet: the game falls back to its own.
// System keyboard (IME dialog). endFrame() draws it through vglSwapBuffers(GL_TRUE).
namespace {
constexpr int kImeMax = 64;
SceWChar16 g_imeTitle[48], g_imeInit[kImeMax + 1], g_imeOut[kImeMax + 1];
char g_imeResult[kImeMax + 1] = "";
SaveStatus g_imeStatus = SaveStatus::Idle;
bool g_imeActive = false;

void imePump() {
    if (!g_imeActive) return;
    const SceCommonDialogStatus st = sceImeDialogGetStatus();
    if (st == SCE_COMMON_DIALOG_STATUS_FINISHED) {
        SceImeDialogResult r{};
        sceImeDialogGetResult(&r);
        if (r.button == SCE_IME_DIALOG_BUTTON_ENTER) {
            int n = 0;
            for (; n < kImeMax && g_imeOut[n]; ++n) g_imeResult[n] = (g_imeOut[n] >= 32 && g_imeOut[n] < 127) ? char(g_imeOut[n]) : '?';
            g_imeResult[n] = 0;
            g_imeStatus = SaveStatus::Done;
        } else {
            g_imeStatus = SaveStatus::Cancelled;
        }
        sceImeDialogTerm();
        g_imeActive = false;
        log("ime: button %d", int(r.button));
    }
}
}  // namespace

bool imeShowing() { return g_imeActive; }
void imeTick() { imePump(); }

bool textInputStart(const char* title, const char* initial, int maxChars) {
    if (g_imeActive) return false;
    if (maxChars > kImeMax) maxChars = kImeMax;
    memset(g_imeTitle, 0, sizeof g_imeTitle);
    memset(g_imeInit, 0, sizeof g_imeInit);
    memset(g_imeOut, 0, sizeof g_imeOut);
    for (int i = 0; i < 47 && title && title[i]; ++i) g_imeTitle[i] = (unsigned char)title[i];
    for (int i = 0; i < kImeMax && initial && initial[i]; ++i) g_imeInit[i] = (unsigned char)initial[i];
    SceImeDialogParam p;
    sceImeDialogParamInit(&p);
    p.supportedLanguages = 0;
    p.languagesForced = SCE_FALSE;
    p.type = SCE_IME_TYPE_DEFAULT;
    p.option = 0;
    p.dialogMode = SCE_IME_DIALOG_DIALOG_MODE_WITH_CANCEL;
    p.textBoxMode = SCE_IME_DIALOG_TEXTBOX_MODE_DEFAULT;
    p.title = g_imeTitle;
    p.maxTextLength = (SceUInt32)maxChars;
    p.initialText = g_imeInit;
    p.inputTextBuffer = g_imeOut;
    const int rc = sceImeDialogInit(&p);
    if (rc < 0) {
        log("ime: init failed %08x", unsigned(rc));
        return false;
    }
    g_imeStatus = SaveStatus::Busy;
    g_imeActive = true;
    return true;
}
SaveStatus textInputStatus() { return g_imeStatus; }
const char* textInputResult() { return g_imeResult; }
bool textInputActive() { return g_imeActive; }

uint32_t heapUsedBytes() { return uint32_t(mallinfo().uordblks); }

uint32_t freeMemBytes() {
    const uint32_t used = uint32_t(mallinfo().uordblks);
    return used < _newlib_heap_size_user ? _newlib_heap_size_user - used : 0;
}

const char* dataDir() { return kDir; }

bool hdAvailable() { return true; }

int fontFiles(char (*paths)[kFontPathMax], int max) {
    static const char* kDirs[] = {"app0:fuentes/", "ux0:data/FTLPSP/fuentes/"};
    int n = 0;
    for (const char* dir : kDirs) {
        std::vector<std::string> names;
        if (DIR* d = opendir(dir)) {
            while (dirent* e = readdir(d)) {
                const size_t len = strlen(e->d_name);
                if (len > 4 && strcasecmp(e->d_name + len - 4, ".ttf") == 0) names.push_back(e->d_name);
            }
            closedir(d);
        }
        std::sort(names.begin(), names.end());
        for (const std::string& f : names)
            if (n < max) snprintf(paths[n++], kFontPathMax, "%s%s", dir, f.c_str());
    }
    return n;
}
bool hdTextures() { return g_hd; }
void setHdTextures(bool on) { g_hd = on; }

}  // namespace plat
