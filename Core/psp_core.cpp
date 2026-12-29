/* psp_core.cpp — PlayStation Portable core for iOS (PPSSPP embedding).
 *
 * Runs a PSP game with the IR interpreter (no JIT: sideloaded iOS has no
 * executable-memory pages) and the software GPU with no GL context, exactly
 * the shape PPSSPP's own headless target proves upstream. Video comes back
 * on the CPU through the GPU debug interface; game input goes in through
 * __CtrlUpdateButtons; adapters read PSP memory through psp_debug_read.
 *
 * No Lua reader exists for PSP: the native game adapters (Dissidia, ...)
 * poll through the Host in pokecore.cpp. Speech callbacks exist on this
 * core's ABI for symmetry with gba_core, but nothing calls them yet.
 */

#include "psp_core.h"

#ifdef __ANDROID__
#include <android/api-level.h>
#endif

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include "Common/Common.h"
#include "Common/CPUDetect.h"
#include "Common/GPU/GraphicsContext.h"
#include "Common/Log/LogManager.h"
#include "Common/Thread/ThreadManager.h"
#include "Common/File/DirListing.h"
#include "Common/File/FileUtil.h"
#include "Common/File/Path.h"
#include "Common/File/VFS/VFS.h"
#include "Common/File/VFS/DirectoryReader.h"
#include "Common/System/NativeApp.h"
#include "Common/System/Request.h"
#include "Common/System/System.h"
#include "Core/Config.h"
#include "Core/ConfigValues.h"
#include "Core/Core.h"
#include "Core/CoreParameter.h"
#include "Core/CoreTiming.h"
#include "Core/ELF/ParamSFO.h"
#include "Core/MemMap.h"
#include "Core/HLE/sceCtrl.h"
#include "Core/HLE/sceUtility.h"
#include "Core/HLE/sceKernel.h"
#include "Core/SaveState.h"
#include "Core/System.h"
#include "Core/FileSystems/DirectoryFileSystem.h"
#include "GPU/GPU.h"
#include "GPU/GPUCommon.h"
#include "GPU/Common/GPUDebugInterface.h"
#include "GPU/Software/SoftGpu.h"
#include "Core/Screenshot.h"
#include "Core/Debugger/Breakpoints.h"

// PPSSPP's utility layer keeps one exported flag for "a firmware dialog is on
// screen" (sceUtility.cpp). The dialog type beside it is file-static upstream,
// so this is the only host-visible signal; the adapter combines it with the
// game's savedata request to identify the screen.
extern bool currentDialogActive;

// ---- software-only GPU factory (replaces GPU/GPU.cpp) -----------------------
// GPU.cpp's factory references every hardware backend (GLES/Vulkan/D3D11) by
// construction, so compiling it would drag the GL context code this embedding
// exists to avoid. The subset therefore excludes GPU/GPU.cpp and this file
// provides the five symbols the kept code actually uses: the globals, the
// lifecycle pair System.cpp drives during PSP_Init/PSP_Shutdown, and the
// channel-name helper the framebuffer manager logs through. SOFTWARE is the
// only backend this embedding can construct; anything else fails loudly.
GPUStatistics gpuStats{};
GPUCommon *gpu = nullptr;

bool GPU_Init(GPUCore gpuCore, GraphicsContext *ctx, Draw::DrawContext *draw)
{
    if (gpuCore != GPUCORE_SOFTWARE || gpu) return false;
    gpu = new SoftGPU(ctx, draw);
    return gpu != nullptr;
}

void GPU_Shutdown()
{
    delete gpu;
    gpu = nullptr;
}

// ---- debugger-protocol shims (replaces Core/Debugger/WebSocket/*) -------------
// The WebSocket debugger serves the desktop UI over HTTP; this embedding has
// its own reads (psp_debug_read) and no HTTP server. Upstream blesses exactly
// this shape for builds without it (see the __LIBRETRO__ branch of
// Core/Debugger/WebSocket.h): the tick/notify calls in the run loop resolve
// to harmless no-ops instead of dragging the whole subscriber tree in.
#include "Core/MIPS/MIPS.h"
#include "Core/Debugger/WebSocket.h"
void WebSocketDebuggerTick() {}
bool WebSocketDebuggerHasClients() { return false; }

// Host-trace exec-breakpoint snapshots (scripts only, never on device): a
// pausing exec breakpoint's notify lands here on the CPU thread before
// Core_Break parks it, so currentMIPS still holds the pre-instruction
// register file. psp_break_poll (near the watch APIs below) drains the ring.
struct PspBreakSnap { uint32_t pc; uint32_t r[32]; };
static PspBreakSnap s_breakSnaps[512];
static uint32_t s_breakHits = 0;
struct PspMemSnap { uint32_t pc; uint32_t addr; int size; int write; uint32_t r[32]; };
static PspMemSnap s_memSnaps[512];
static uint32_t s_memHits = 0;
void WebSocketNotifyBreakpointHit(const BreakpointHit &hit) {
    if (hit.kind == BreakpointKind::Memory && currentMIPS) {
        PspMemSnap &s = s_memSnaps[s_memHits % 512];
        s.pc = hit.pc;
        s.addr = hit.address;
        s.size = hit.size;
        s.write = hit.write ? 1 : 0;
        for (int i = 0; i < 32; i++) s.r[i] = currentMIPS->r[i];
        ++s_memHits;
    }
    if (hit.kind == BreakpointKind::Exec && currentMIPS) {
        PspBreakSnap &s = s_breakSnaps[s_breakHits % 512];
        s.pc = hit.pc;
        for (int i = 0; i < 32; i++) s.r[i] = currentMIPS->r[i];
        ++s_breakHits;
    }
}

const char *RasterChannelToString(RasterChannel channel)
{
    return channel == RASTER_COLOR ? "COLOR" : "DEPTH";
}

// The software GPU never touches GL, but a few shared CPU-side helpers
// (vertex decoding) read the global GL-capability struct. There is no GL
// here, so it stays zero-initialized: no extensions, no version.
#include "Common/GPU/OpenGL/GLFeatures.h"
GLExtensions gl_extensions{};
std::string g_all_gl_extensions;
std::string g_all_egl_extensions;

struct PspCore {
    bool created = false;
    bool booted = false;
    bool running = false;
    char error[512] = {0};
    char code[16] = {0};
    // The session core-mode report, composed at boot from the backend
    // object the run loop will dispatch through (see psp_load_rom) and
    // served to the app by psp_core_mode().
    char coreMode[128] = {0};
    std::string romPath;
    std::string saveRoot;
    std::string assetDir;
    uint32_t buttonsDown = 0;   // PSP_CTRL_* bits currently held
    float analogX = 0.0f, analogY = 0.0f;
    uint64_t frames = 0;
    std::vector<uint8_t> rgba;  // 480x272x4 staging, served to the app
    // Mixer output staging: interleaved stereo s16 at 44100 Hz. The app pulls
    // 32768 Hz (see psp_read_audio); the ring absorbs production/consumption
    // jitter. Single-game-at-a-time embedding: the System_* callbacks below
    // serve whichever core created last (g_audioCore).
    std::vector<int16_t> audio;
    // ⛔ THE MIXER AND THE AUDIO THREAD BOTH TOUCH THIS VECTOR. System_AudioPushSamples
    // runs on the emulation thread; psp_read_audio runs in AVAudioEngine's render
    // block. push_back can reallocate the buffer while the reader is inside data(),
    // which is an audible tear, not a theoretical race.
    mutable std::mutex audioMutex;
    size_t audioRead = 0;   // consumed frames (compacts when fully drained)
    double audioFrac = 0.0;  // resampler phase carried across reads
    void *gfxCtx = nullptr;     // owned NullGraphicsContext (lives till stop)
    PspSpeechCallback sayCb = nullptr;
    void *sayUser = nullptr;
    PspLogCallback logCb = nullptr;
    void *logUser = nullptr;
    // Host-trace only (never set on device): run the classic MIPS interpreter
    // instead of the IR interpreter so debugger MemChecks fire (the IR
    // interpreter's memory ops bypass them). Used by scripts/psp-memtrace.
    bool traceClassicCpu = false;
};

// Session core-mode witness: the class name of the JIT backend the
// MIPSComp factory most recently built (see CreateNativeJit below), or
// nullptr when it built none. Declared ahead of psp_load_rom because the
// boot reads it to compose PspCore::coreMode: the report states what
// object MIPSState::Init created, not what the boot merely requested.
static const char *g_createdJitBackend = nullptr;

// What the CPU backend PPSSPP created for a requested core actually is,
// in plain terms. Defined beside the JIT factory below -- the one place
// this file is guaranteed to see MIPSComp's declarations (JitCommon.h
// is included down there, not at the top; the boot code above must not
// name MIPSComp itself, and in the Android glue build's include chain
// nothing earlier declares it). Called at the end of a successful boot
// to compose PspCore::coreMode.
static const char *DescribeCreatedCore(CPUCore requested);

static void SetError(PspCore *core, const char *fmt, ...)
{
    if (!core) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(core->error, sizeof(core->error), fmt, ap);
    va_end(ap);
}

// ---------------------------------------------------------------------------
// PPSSPP platform hooks. The core calls into Native* and System_* helpers
// that each frontend normally provides; this embedding answers them with
// the smallest true thing (no window, no audio, no dialogs).
// ---------------------------------------------------------------------------

void NativeFrame(GraphicsContext *) {}
void NativeResized() {}
bool NativeSaveSecret(std::string_view, std::string_view) { return false; }
std::string NativeLoadSecret(std::string_view) { return std::string(); }

void System_Toast(std::string_view) {}
void System_Notify(SystemNotification) {}
void System_AudioGetDebugStats(char *, size_t) {}
namespace {
PspCore *g_audioCore = nullptr;
// ~93 ms at 44100 Hz: the ring absorbs production/consumption jitter,
// and the app's own lead bound sits on top of it. It was 16384 (~371 ms);
// with the track's ~98 ms lead that made a press's sound about half a
// second late on the phone speakers (measured 2026-12-25). The surplus from
// frames running slightly faster than real time still drops its oldest
// samples at capacity, just with a much shorter queue ahead of the player.
constexpr size_t kAudioCapFrames = 4096;
constexpr int kPspMixRate = 44100;
constexpr int kAppRate = 32768;  // must match GameSession.audioSampleRate

int16_t Clamp16(int32_t v) {
    if (v < -32767) return -32767;
    if (v > 32767) return 32767;
    return (int16_t)v;
}
}  // namespace

void System_AudioClear() {
    if (g_audioCore) {
        std::lock_guard<std::mutex> lock(g_audioCore->audioMutex);
        g_audioCore->audio.clear();
        g_audioCore->audioRead = 0;
        g_audioCore->audioFrac = 0.0;
    }
}
// Mixer output (s32 stereo, s16-range, mix rate) -> the per-core ring.
// Volume is the mixer's (mute / fast-forward ducking); the app has its own
// volume downstream, like libretro which ignores this one. We apply it:
// silence in means silence out, which is what mute/fast-forward need.
void System_AudioPushSamples(const int32_t *audio, int numSamples, float volume) {
    PspCore *core = g_audioCore;
    if (!core || !audio || numSamples <= 0) return;
    std::lock_guard<std::mutex> lock(core->audioMutex);
    size_t have = (core->audio.size() / 2 > core->audioRead)
        ? core->audio.size() / 2 - core->audioRead : 0;
    // Room first: drop oldest whole pushes when full (never grow unbounded
    // when frames run faster than the audio thread drains).
    while (have + (size_t)numSamples > kAudioCapFrames && have > 0) {
        size_t drop = have > (size_t)numSamples ? (size_t)numSamples : have;
        core->audioRead += drop;
        have -= drop;
    }
    if (core->audioRead > 0 && core->audioRead * 2 <= core->audio.size()) {
        core->audio.erase(core->audio.begin(),
                          core->audio.begin() + (ptrdiff_t)(core->audioRead * 2));
        core->audioRead = 0;
    }
    core->audio.reserve(core->audio.size() + (size_t)numSamples * 2);
    for (int i = 0; i < numSamples; i++) {
        core->audio.push_back(Clamp16((int32_t)(audio[i * 2] * volume)));
        core->audio.push_back(Clamp16((int32_t)(audio[i * 2 + 1] * volume)));
    }
}

// Drain up to max_frames at the app's 32768 Hz (linear resample from the
// mixer's 44100 Hz). Returns frames written; 0 when the ring is dry (the
// app fades the tail instead of clicking).
int psp_read_audio(PspCore *core, int16_t *out, int max_frames) {
    if (!core || !out || max_frames <= 0) return 0;
    std::lock_guard<std::mutex> lock(core->audioMutex);
    size_t avail = (core->audio.size() / 2 > core->audioRead)
        ? core->audio.size() / 2 - core->audioRead : 0;
    if (avail == 0) return 0;
    const double step = (double)kPspMixRate / kAppRate;
    double pos = core->audioFrac;
    int wrote = 0;
    const int16_t *base = core->audio.data() + core->audioRead * 2;
    while (wrote < max_frames) {
        size_t idx = (size_t)pos;
        double frac = pos - (double)idx;
        if (idx + 1 >= avail) break;
        for (int ch = 0; ch < 2; ch++) {
            double a = base[idx * 2 + ch];
            double b = base[idx * 2 + 2 + ch];
            out[wrote * 2 + ch] = (int16_t)(a + (b - a) * frac);
        }
        wrote++;
        pos += step;
    }
    core->audioRead += (size_t)pos;
    core->audioFrac = pos - (double)(size_t)pos;
    if (core->audioRead * 2 >= core->audio.size()) {
        core->audio.clear();
        core->audioRead = 0;
    }
    return wrote;
}
void System_PostUIMessage(UIMessage, std::string_view) {}
void System_RunCallbackInWndProc(void (*)()) {}
bool System_MakeRequest(SystemRequestType, RequesterToken, std::string_view, std::string_view, std::string_view, int64_t, bool) { return false; }
bool System_MakeRequest(SystemRequestType, int, const std::string &, const std::string &, int64_t, int64_t) { return false; }
std::vector<std::string> System_GetCameraDeviceList() { return {}; }
int64_t System_GetPropertyInt(SystemProperty prop)
{
#ifdef __ANDROID__
    // MemArenaAndroid branches on this BEFORE allocating PSP memory:
    // API >= 26 takes the ASharedMemory_create path, below it PPSSPP
    // opens /dev/ashmem directly -- which SELinux denies to apps
    // (avc: denied { open } for path="/dev/ashmem", tclass=chr_file,
    // measured on the test34 AVD: "Memory init failed" at load). The
    // blanket 0 below was written for iOS, where the arena is the Posix
    // one and never asks. Report Android's real API level; other
    // platforms compile this branch away entirely.
    if (prop == SYSPROP_SYSTEMVERSION) return android_get_device_api_level();
#endif
    // A 60Hz progressive display; the software GPU renders 480x272.
    if (prop == SYSPROP_DISPLAY_REFRESH_RATE) return 60000;
    if (prop == SYSPROP_DISPLAY_XRES) return 480;
    if (prop == SYSPROP_DISPLAY_YRES) return 272;
    return 0;
}
float System_GetPropertyFloat(SystemProperty) { return 0.0f; }
bool System_GetPropertyBool(SystemProperty prop)
{
    // No back button, no keyboard: report the plain truth.
    if (prop == SYSPROP_HAS_BACK_BUTTON) return false;
    if (prop == SYSPROP_HAS_KEYBOARD) return false;
    // JIT: the platform answer differs, and it matters beyond honesty --
    // PPSSPP's Config::Load clamps a requested JIT/JIT_IR core back to
    // the IR interpreter whenever this says no ("Forcing JIT off due to
    // unavailablility", Core/Config.cpp) and DefaultCpuCore() consults
    // it too. The boot below dispatches on its CoreParameter, never on
    // g_Config, so the clamp never gated the shipped Android JIT -- but
    // the false answer was a live landmine for any config-driven path,
    // and it flatly contradicted the JIT_IR the boot requests. Android
    // grants executable pages, so its answer is yes; iOS keeps the
    // honest no (a free-account sideload gets no executable pages).
    if (prop == SYSPROP_CAN_JIT) {
#if defined(__ANDROID__)
        return true;
#else
        return false;
#endif
    }
    return false;
}
std::string System_GetProperty(SystemProperty) { return std::string(); }
std::vector<std::string> System_GetPropertyStringVec(SystemProperty) { return {}; }
void System_SendMessage(std::string_view, std::string_view) {}
void System_AskForPermission(SystemPermission) {}
PermissionStatus System_GetPermissionStatus(SystemPermission) { return PERMISSION_STATUS_GRANTED; }
bool System_AudioRecordingIsAvailable() { return false; }
bool System_AudioRecordingState() { return false; }

// ---------------------------------------------------------------------------
// lifecycle
// ---------------------------------------------------------------------------

PspCore *psp_create(void)
{
    PspCore *core = new PspCore();
    g_audioCore = core;
    core->created = true;
    core->rgba.resize((size_t)PSP_FB_W * PSP_FB_H * 4, 0);
    return core;
}

void psp_destroy(PspCore *core)
{
    if (g_audioCore == core) g_audioCore = nullptr;
    if (!core) return;
    if (core->booted) PSP_Shutdown(true);
    delete (GraphicsContext *)core->gfxCtx;
    delete core;
}

void psp_set_speech_callback(PspCore *core, PspSpeechCallback cb, void *userdata)
{
    if (!core) return;
    core->sayCb = cb;
    core->sayUser = userdata;
}

void psp_set_log_callback(PspCore *core, PspLogCallback cb, void *userdata)
{
    if (!core) return;
    core->logCb = cb;
    core->logUser = userdata;
}

static std::string BaseName(const std::string &p)
{
    size_t i = p.find_last_of("/\\");
    return (i == std::string::npos) ? p : p.substr(i + 1);
}

void psp_set_asset_dir(PspCore *core, const char *asset_dir)
{
    if (!core) return;
    core->assetDir = (asset_dir && *asset_dir) ? asset_dir : "";
}

bool psp_load_rom(PspCore *core, const char *rom_path, const char *save_path, char code_out[16])
{
    if (!core || !rom_path || !*rom_path || !code_out)
    {
        if (core) SetError(core, "No game file was given.");
        return false;
    }
    if (core->booted) PSP_Shutdown(true);
    core->booted = false;
    core->running = false;
    core->frames = 0;
    core->buttonsDown = 0;
    core->romPath = rom_path;
    core->saveRoot = (save_path && *save_path) ? save_path : ".";
    core->code[0] = 0;

    // The hardware has no BIOS: every boot file (fonts, syscalls tables the
    // HLE kernel consults) comes from PPSSPP's assets tree, bundled with the
    // app on iOS and pointed at the repo checkout for host proofs.
    if (core->assetDir.empty())
    {
        const char *env = getenv("PPSSPP_ASSETS");
        core->assetDir = (env && *env) ? env : "ppsspp-assets";
    }
    g_VFS.Clear();
    g_VFS.Register("", new DirectoryReader(Path(core->assetDir)));

    // Loud boot check: the audited asset subset (scripts/ppsspp-stage-assets.sh
    // manifest) must be present. A missing dir or file means packaging dropped
    // the assets; fail here naming it instead of limping into a game with no
    // compat tables. flash0 is deliberately NOT checked: it is
    // Sony IP that PPSSPP auto-installs from the game disc on first boot.
    // (The vfpu/*.dat LUTs the old pin required are gone at v2.0: upstream
    // computes them in code now and nothing loads the files.)
    static const char *kAssets[] = {
        "compat.ini", "langregion.ini", "ppge_atlas.meta", "ppge_atlas.zim",
    };
    for (const char *name : kAssets) {
        if (!File::Exists(Path(core->assetDir) / name)) {
            SetError(core, "PPSSPP assets missing: %s not found under %s (run scripts/ppsspp-stage-assets.sh)", name, core->assetDir.c_str());
            return false;
        }
    }

    // Config FIRST: Load() resets everything to defaults (including the
    // logging toggle the log manager holds a pointer to), so logging init
    // must come after or it gets silently switched back off.
    static bool configInit = false;
    if (!configInit)
    {
        g_Config.Load("");
        configInit = true;
    }

    // PPSSPP's loader/kernel log to stderr (host proofs and Xcode console).
    // Initialized once; the app never shows this to the player.
    //
    // ⛔ WARNING LEVEL BY DEFAULT. Debug level formats a line for nearly every
    // HLE call and kernel context switch — thousands per game-second, on the
    // same main-thread frame loop as the interpreter, for output nobody reads
    // on a phone. PPSSPP_LOG_DEBUG=1 restores it for host investigations.
    static bool logInit = false;
    if (!logInit)
    {
        const char *dbg = getenv("PPSSPP_LOG_DEBUG");
        const LogLevel level = (dbg && *dbg && *dbg != '0') ? LogLevel::LDEBUG : LogLevel::LWARNING;
        g_Config.bEnableLogging = true;
        g_logManager.Init(&g_Config.bEnableLogging, false);
        for (int i = 0; i < (int)Log::NUMBER_OF_LOGS; i++)
        {
            Log type = (Log)i;
            g_logManager.SetEnabled(type, true);
            g_logManager.SetLogLevel(type, level);
        }
        g_logManager.EnableOutput(LogOutput::Printf);
        logInit = true;
    }

    // Stock defaults (sound mixing on: see below), software rendering,
    // memstick under the app's save dir.
    // Sound MIXING stays on even though the app has no audible output path yet:
    // games routinely gate menu input on sound-effect completion, and with
    // mixing off that ack never comes (title cursor froze after one move).
    g_Config.bEnableSound = true;
    g_Config.bSoftwareRendering = true;
    g_Config.memStickDirectory = Path(core->saveRoot) / "ppsspp-memstick";
    File::CreateDir(g_Config.memStickDirectory, true);
    CreateSysDirectories();
    g_Config.nandRootDirectory = GetSysDirectory(DIRECTORY_NAND);
    // Video playback in a build with no firmware dump: Dissidia 012's video player
    // (FFSTJP, a module inside the disc) imports sceMpeg and the disc ships no
    // mpeg.prx, yet the fork defaults sceMpeg to "real module" and its availability
    // check does not run on this headless boot path -- all 25 imports stayed
    // unresolved stubs and the chapter-ending movie hung the game on a black screen
    // (measured 2026-12-29: Chapter 6's ending, 16,000 frames in one state, no change).
    // Force the HLE for the video libraries so the endings actually play.
    g_Config.iForceEnableHLE |= (int) DisableHLEFlags::sceMpeg | (int) DisableHLEFlags::scePsmf |
                               (int) DisableHLEFlags::scePsmfPlayer;

    // Worker threads for the software rasterizer's binning. Without Init the
    // looper count is 0 and the rasterizer divides by it (SIGFPE on first
    // overlapping draw) — exactly what upstream's headless runner inits.
    // Once: the manager is a process-global singleton.
    static bool threadsInit = false;
    if (!threadsInit)
    {
        g_threadManager.Init(cpu_info.num_cores, cpu_info.logical_cpu_count);
        threadsInit = true;
    }

    CoreParameter param;
#if defined(__ANDROID__) && defined(__aarch64__)
    // Android arm64 carries PPSSPP's IR JIT (the backend TUs are in
    // PPSPP_ANDROID_ARM64_CPP and the factory below returns the real
    // Arm64IRJit there): executable pages are ordinary mmap on Android,
    // so the iOS reason for the interpreter does not apply. The IR
    // interpreter's frame cost was audible as choppy sound on device
    // (first on-phone MK Unchained session, 2026-11-11).
    param.cpuCore = CPUCore::JIT_IR;
#else
    param.cpuCore = CPUCore::IR_INTERPRETER;   // no JIT pages on iOS
#endif
    // Host trace override (scripts/psp-memtrace): the classic interpreter's
    // memory ops fire debugger MemChecks; the IR interpreter's do not.
    if (core->traceClassicCpu) param.cpuCore = CPUCore::INTERPRETER;
    param.gpuCore = GPUCORE_SOFTWARE;          // no GL context
    // The core (soft GPU) may touch this until shutdown, so it lives on the
    // core struct — deleting it after boot is a use-after-free.
    delete (GraphicsContext *)core->gfxCtx;
    core->gfxCtx = new NullGraphicsContext();
    param.graphicsContext = (GraphicsContext *)core->gfxCtx;
    param.enableSound = false;
    param.fileToStart = Path(core->romPath);
    param.startBreak = false;
    param.headLess = true;
    param.loadGameConfigs = false;
    param.renderScaleFactor = 1;
    param.renderWidth = PSP_FB_W;
    param.renderHeight = PSP_FB_H;
    param.pixelWidth = PSP_FB_W;
    param.pixelHeight = PSP_FB_H;
    param.fastForward = false;

    if (!PSP_InitStart(param))
    {
        SetError(core, "The PSP core refused to start this file.");
        delete param.graphicsContext;
        return false;
    }
    std::string err;
    while (PSP_InitUpdate(&err) == BootState::Booting)
    {
    }
    if (!PSP_IsInited())
    {
        SetError(core, "%s", err.empty() ? "The game could not be booted." : err.c_str());
        PSP_Shutdown(true);
        return false;
    }

    // Game ID from PARAM.SFO (ULUS10437 for Dissidia): the registry match
    // in pokecore.cpp depends on exactly this string.
    std::string id = g_paramSFO.GetValueString("DISC_ID");
    if (id.empty())
    {
        // Homebrew / unpacked executables carry no disc ID; fall back to
        // the file name so the load still identifies itself in logs.
        id = BaseName(core->romPath);
    }
    strncpy(core->code, id.c_str(), sizeof(core->code) - 1);
    strncpy(code_out, core->code, 16);

    // The session core-mode report. MIPSState::Init has run by now and
    // created the CPU backend from param.cpuCore (PPSSPP dispatches
    // RunLoopUntil on that same CoreParameter value), so state what the
    // backend OBJECT is: a requested JIT with no backend behind it is a
    // build defect, and the report says BROKEN rather than letting the
    // session quietly run an interpreter nobody chose.
    {
        const char *mode = DescribeCreatedCore(param.cpuCore);
        std::snprintf(core->coreMode, sizeof(core->coreMode), "%s", mode);
    }

    core->booted = true;
    return true;
}

bool psp_start(PspCore *core)
{
    if (!core || !core->booted)
    {
        if (core) SetError(core, "Load a game first.");
        return false;
    }
    core->running = true;
    // The frontend owns the run state: a fresh boot leaves it down, and only
    // the first start lifts it (exactly like upstream's headless runner).
    coreState = CORE_RUNNING_CPU;
    if (gpu) gpu->BeginHostFrame(g_Config.GetDisplayLayoutConfig(DeviceOrientation::Landscape));
    return true;
}

void psp_stop(PspCore *core)
{
    if (!core) return;
    core->running = false;
    if (core->booted)
    {
        if (gpu) gpu->EndHostFrame();
        PSP_Shutdown(true);
        core->booted = false;
    }
}

bool psp_running(PspCore *core)
{
    return core && core->running && core->booted;
}

// One emulated frame: latch the pad, run to the next vblank, pump savestate
// completions. Mirrors the headless runner's stepping (CORE_NEXTFRAME flip),
// so a frame is a frame even with no display vsync anywhere.
bool psp_frame(PspCore *core)
{
    if (!core || !core->running || !core->booted) return false;

    __CtrlUpdateButtons(core->buttonsDown, ~core->buttonsDown);

    const int kChunk = (int)usToCycles(1000000 / 60);
    for (int i = 0; i < 40; i++)
    {
        PSP_RunLoopFor(kChunk);
        if (coreState == CORE_NEXTFRAME)
        {
            coreState = CORE_RUNNING_CPU;
            if (gpu)
            {
                gpu->EndHostFrame();
                gpu->BeginHostFrame(g_Config.GetDisplayLayoutConfig(DeviceOrientation::Landscape));
            }
            break;
        }
        if (coreState != CORE_RUNNING_CPU && coreState != CORE_NEXTFRAME)
            break;   // error / stepping / quit — report below
    }
    SaveState::Process();

    if (coreState == CORE_RUNTIME_ERROR || coreState == CORE_POWERDOWN)
    {
        SetError(core, "The game stopped unexpectedly (core state %d).", (int)coreState);
        core->running = false;
        return false;
    }
    core->frames++;
    return true;
}

// ---------------------------------------------------------------------------
// video: software GPU -> debug interface -> RGBA8888 staging
// ---------------------------------------------------------------------------

bool psp_framebuffer(PspCore *core, int *width, int *height)
{
    if (width) *width = PSP_FB_W;
    if (height) *height = PSP_FB_H;
    if (!core || !core->booted || !gpu) return false;

    GPUDebugBuffer buf;
    if (!gpu->GetOutputFramebuffer(buf)) { fprintf(stderr, "PSPDBG: GetOutputFramebuffer false\n"); return false; }
    // w/h are in/out: preset from the buffer or the convert yields an empty shot.
    u32 w = buf.GetStride(), h = buf.GetHeight();
    u8 *tmp = nullptr;
    const u8 *rgb = ConvertBufferToScreenshot(buf, false, tmp, w, h);
    if (!rgb || w == 0 || h == 0)
    {
        delete[] tmp;
        return false;
    }
    // ConvertBufferToScreenshot yields packed RGB24; expand to RGBA8888.
    // (w,h) follow the emulated display, expected 480x272; if a game ever
    // changes mode mid-frame the staging buffer simply follows it.
    size_t n = (size_t)w * h;
    if (core->rgba.size() != n * 4) core->rgba.resize(n * 4);
    uint8_t *dst = core->rgba.data();
    for (size_t i = 0; i < n; i++)
    {
        dst[i * 4 + 0] = rgb[i * 3 + 0];
        dst[i * 4 + 1] = rgb[i * 3 + 1];
        dst[i * 4 + 2] = rgb[i * 3 + 2];
        dst[i * 4 + 3] = 0xFF;
    }
    delete[] tmp;
    *width = (int)w;
    *height = (int)h;
    return true;
}

const uint8_t *psp_framebuffer_ptr(PspCore *core)
{
    if (!core || !core->booted) return nullptr;
    return core->rgba.data();
}

// ---------------------------------------------------------------------------
// input: app pad indices -> PSP_CTRL_* bits, latched on the next frame
// ---------------------------------------------------------------------------

static const uint32_t kPspButtonBits[PSP_BTN_COUNT] = {
    CTRL_SELECT,    // 0
    CTRL_START,     // 1
    CTRL_UP,        // 2
    CTRL_RIGHT,     // 3
    CTRL_DOWN,      // 4
    CTRL_LEFT,      // 5
    CTRL_TRIANGLE,  // 6
    CTRL_CIRCLE,    // 7
    CTRL_CROSS,     // 8
    CTRL_SQUARE,    // 9
    CTRL_LTRIGGER,  // 10
    CTRL_RTRIGGER,  // 11
};

void psp_set_button(PspCore *core, int psp_button, bool down)
{
    if (!core || psp_button < 0 || psp_button >= PSP_BTN_COUNT) return;
    if (down) core->buttonsDown |= kPspButtonBits[psp_button];
    else core->buttonsDown &= ~kPspButtonBits[psp_button];
}

void psp_set_analog(PspCore *core, float x, float y)
{
    if (!core) return;
    if (x < -1.0f) x = -1.0f; else if (x > 1.0f) x = 1.0f;
    if (y < -1.0f) y = -1.0f; else if (y > 1.0f) y = 1.0f;
    core->analogX = x;
    core->analogY = y;
    __CtrlSetAnalogXY(0, x, y);
}

// ---------------------------------------------------------------------------
// states + reads
// ---------------------------------------------------------------------------

bool psp_save_state(PspCore *core, const char *path)
{
    if (!core || !core->booted || !path || !*path) return false;
    bool done = false;
    bool ok = false;
    SaveState::Save(Path(path), -1, [&](SaveState::Status status, std::string_view, std::string_view) {
        ok = (status == SaveState::Status::SUCCESS);
        done = true;
    });
    // The file write runs on PPSSPP's save-state worker, and its completion only lands
    // after a Process() call; a tight loop can finish before the worker does, leaving the
    // state half-written. Wait up to ~20 s for the callback before giving up.
    for (int i = 0; i < 20000 && !done; i++) {
        SaveState::Process();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if (!done) SetError(core, "Could not save the game state.");
    return done && ok;
}

uint32_t psp_list_saves(PspCore *core, char *buf, uint32_t cap)
{
    if (!buf || cap == 0) return 0;
    buf[0] = 0;
    if (!core) return 0;
    std::vector<File::FileInfo> dirs;
    File::GetFilesInDir(g_Config.memStickDirectory / "PSP/SAVEDATA", &dirs);
    uint32_t n = 0;
    for (const File::FileInfo &d : dirs) {
        if (!d.isDirectory || d.name.empty()) continue;
        if (n + d.name.size() + 2 > cap) break;   // whole names only
        memcpy(buf + n, d.name.data(), d.name.size());
        n += (uint32_t) d.name.size();
        buf[n++] = '\n';
    }
    buf[n] = 0;
    return n;
}

bool psp_load_state(PspCore *core, const char *path)
{
    if (!core || !core->booted || !path || !*path) return false;
    // On a device the load runs in PPSSPP's state worker and its completion lands in a
    // Process() call. The 600 tight Process() calls this used to make finish in under a
    // millisecond, so the wait gave up long before a 12 MB state had been read and applied
    // (the session then reported a failure even though the load queued and landed a frame
    // later). Wait like psp_save_state: up to ~20 s, yielding between calls.
    bool done = false;
    bool ok = false;
    bool queued = SaveState::Load(Path(path), -1, [&](SaveState::Status status, std::string_view, std::string_view) {
        ok = (status == SaveState::Status::SUCCESS);
        done = true;
    });
    if (!queued) { SetError(core, "The saved state could not be loaded."); return false; }
    for (int i = 0; i < 20000 && !done; i++) {
        SaveState::Process();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if (!done) SetError(core, "The saved state could not be loaded.");
    return done && ok;
}

bool psp_utility_dialog_active(PspCore *core)
{
    if (!core || !core->booted) return false;
    return currentDialogActive;
}

unsigned long long psp_frames_completed(PspCore *core)
{
    return core ? core->frames : 0;
}

const char *psp_core_mode(PspCore *core)
{
    if (!core || !core->coreMode[0]) return "not booted";
    return core->coreMode;
}

const char *psp_last_error(PspCore *core)
{
    return (core && core->error[0]) ? core->error : "";
}

// Raw PSP memory for the adapter Host path. Validity is checked: unmapped
// reads yield 0 rather than crashing (the adapters range-guard themselves,
// e.g. Dissidia's InRam, and treat 0 as "not there yet").
uint32_t psp_debug_read(PspCore *core, uint32_t addr, int width)
{
    if (!core || !core->booted) return 0;
    if (width != 1 && width != 2 && width != 4) return 0;
    if (!Memory::IsValidAddress(addr)) return 0;
    const uint8_t *p = Memory::GetPointerOrNull(addr);
    if (!p) return 0;
    if (width == 1) return p[0];
    if (!Memory::IsValidAddress(addr + (uint32_t)width - 1)) return 0;
    if (width == 2) return (uint32_t)p[0] | ((uint32_t)p[1] << 8);
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void psp_debug_write(PspCore *core, uint32_t addr, uint32_t value, int width)
{
    if (!core || !core->booted) return;
    if (width != 1 && width != 2 && width != 4) return;
    if (!Memory::IsValidAddress(addr)) return;
    if (!Memory::IsValidAddress(addr + (uint32_t)width - 1)) return;
    try {
        uint8_t *p = Memory::GetPointerWriteRangeOrException(addr, (uint32_t)width);
        p[0] = (uint8_t)value;
        if (width >= 2) p[1] = (uint8_t)(value >> 8);
        if (width == 4) { p[2] = (uint8_t)(value >> 16); p[3] = (uint8_t)(value >> 24); }
    } catch (...) { /* treat as no-op, like a failed read yielding 0 */ }
}

void psp_set_classic_interpreter(PspCore *core)
{
    if (!core) return;
    core->traceClassicCpu = true;
}

void psp_set_frame_skip(PspCore *core, int skip)
{
    (void) core;
    if (skip < 0) skip = 0;
    if (skip > 2) skip = 2;
    // PPSSPP reads this every frame (sceDisplay and SoftGpu), so a setting change
    // takes effect without reinitialising the game.
    g_Config.iFrameSkip = skip;
}

void psp_watch_read(PspCore *core, uint32_t start, uint32_t end)
{
    if (!core || end <= start) return;
    g_breakpoints.AddMemCheck(start, end, MEMCHECK_READ, BREAK_ACTION_NONE);
}

void psp_watch_read_log(PspCore *core, uint32_t start, uint32_t end)
{
    if (!core || end <= start) return;
    g_breakpoints.AddMemCheck(start, end, MEMCHECK_READ, BREAK_ACTION_LOG);
}

void psp_watch_write(PspCore *core, uint32_t start, uint32_t end)
{
    if (!core || end <= start) return;
    g_breakpoints.AddMemCheck(start, end, MEMCHECK_WRITE, BREAK_ACTION_NONE);
}

void psp_watch_write_onchange(PspCore *core, uint32_t start, uint32_t end)
{
    if (!core || end <= start) return;
    g_breakpoints.AddMemCheck(start, end,
        (MemCheckCondition)(MEMCHECK_WRITE | MEMCHECK_WRITE_ONCHANGE),
        BREAK_ACTION_NONE);
}

void psp_watch_write_log(PspCore *core, uint32_t start, uint32_t end)
{
    if (!core || end <= start) return;
    g_breakpoints.AddMemCheck(start, end, MEMCHECK_WRITE, BREAK_ACTION_LOG);
}

void psp_watch_write_onchange_log(PspCore *core, uint32_t start, uint32_t end)
{
    if (!core || end <= start) return;
    g_breakpoints.AddMemCheck(start, end,
        (MemCheckCondition)(MEMCHECK_WRITE | MEMCHECK_WRITE_ONCHANGE),
        BREAK_ACTION_LOG);
}

void psp_watch_write_pause(PspCore *core, uint32_t start, uint32_t end)
{
    if (!core || end <= start) return;
    g_breakpoints.AddMemCheck(start, end, MEMCHECK_WRITE, BREAK_ACTION_PAUSE);
}

void psp_watch_write_onchange_pause(PspCore *core, uint32_t start, uint32_t end)
{
    if (!core || end <= start) return;
    g_breakpoints.AddMemCheck(start, end,
        (MemCheckCondition)(MEMCHECK_WRITE | MEMCHECK_WRITE_ONCHANGE),
        BREAK_ACTION_PAUSE);
}

int psp_memwatch_poll(PspCore *core, uint32_t index, uint32_t *pc_out,
                      uint32_t *addr_out, int *size_out, int *write_out,
                      uint32_t regs_out[32], uint32_t *hits_out)
{
    if (!core) return 0;
    if (hits_out) *hits_out = s_memHits;
    if (index >= s_memHits) return 0;
    if (s_memHits - index > 512) return 0;
    const PspMemSnap &s = s_memSnaps[index % 512];
    if (pc_out) *pc_out = s.pc;
    if (addr_out) *addr_out = s.addr;
    if (size_out) *size_out = s.size;
    if (write_out) *write_out = s.write;
    if (regs_out) for (int i = 0; i < 32; i++) regs_out[i] = s.r[i];
    return 1;
}

int psp_watch_poll(PspCore *core, uint32_t start, uint32_t end,
                   uint32_t *hits_out, uint32_t *pc_out,
                   uint32_t *addr_out, int *size_out)
{
    if (!core || !core->booted) return 0;
    MemCheck mc;
    if (!g_breakpoints.GetMemCheck(start, end, &mc)) return 0;
    if (hits_out) *hits_out = mc.numHits;
    if (pc_out) *pc_out = mc.lastPC;
    if (addr_out) *addr_out = mc.lastAddr;
    if (size_out) *size_out = mc.lastSize;
    return 1;
}

void psp_break_set(PspCore *core, uint32_t addr)
{
    if (!core) return;
    g_breakpoints.AddBreakPoint(addr);
    g_breakpoints.ChangeBreakPoint(addr, BREAK_ACTION_PAUSE);
}

int psp_break_poll(PspCore *core, uint32_t index, uint32_t *pc_out,
                   uint32_t regs_out[32], uint32_t *hits_out)
{
    if (!core) return 0;
    if (hits_out) *hits_out = s_breakHits;
    if (index >= s_breakHits) return 0;
    if (s_breakHits - index > 512) return 0;  // fell out of the ring
    const PspBreakSnap &s = s_breakSnaps[index % 512];
    if (pc_out) *pc_out = s.pc;
    if (regs_out) for (int i = 0; i < 32; i++) regs_out[i] = s.r[i];
    return 1;
}

void psp_break_resume(PspCore *core)
{
    if (!core) return;
    if (Core_IsStepping()) Core_Resume();
}

// ---- embedding-disabled service shims -------------------------------------
// The subset below excludes PPSSPP's desktop/service layers (telemetry,
// achievements, AVI capture, UPnP, VR, hardware-GPU probes, Lua console,
// native JIT selection). The kept code still references a few of their
// entry points, so this file provides them with embedding-honest behavior:
// features the frontend cannot use fail closed (false/empty/no-op), while
// anything affecting emulation state or save layout keeps upstream semantics.
// Each group notes why the real implementation is absent.

#include "Core/Reporting.h"
#include "Core/RetroAchievements.h"
#include "Core/AVIDump.h"
#include "Core/MIPS/JitCommon/JitCommon.h"
#include "Core/MIPS/MIPSTables.h"
#include "Core/MIPS/MIPSCodeUtils.h"
#include "Common/Render/DrawBuffer.h"
#include "Common/UI/Notice.h"
#include "Common/UI/Context.h"
#include "naett.h"
#include "Common/Serialize/Serializer.h"
#include "Common/Serialize/SerializeFuncs.h"
#include "Common/GPU/ShaderTranslation.h"

// Crash-report server: the embedding has no network and never opts in.
namespace Reporting {
void Init() {}
void Shutdown() {}
void DoState(PointerWrap &) {}
void NotifyDebugger() {}
void NotifyExecModule(const char *, int, uint32_t) {}
void ReportMessage(const char *, ...) {}
void ReportMessageFormatted(const char *, const char *) {}
bool ShouldLogNTimes(const char *, int) { return false; }
}

// RetroAchievements: the frontend has no login UI, so achievements can never
// activate; hardcore mode (which would disable savestates) stays off.
namespace Achievements {
void ChangeUMD(const Path &, FileLoader *) {}
void DoState(PointerWrap &) {}
bool HardcoreModeActive() { return false; }
bool WarnUserIfHardcoreModeActive(bool, std::string_view) { return false; }
}

// Upstream declares class AVIDump only when MOBILE_DEVICE is off
// (Core/AVIDump.h) — the shims follow the same guard.
#ifndef MOBILE_DEVICE
// AVI capture: SaveState only calls these when bDumpFrames is set, which the
// embedding never sets (there is no recorder UI).
bool AVIDump::Start(int, int) { return false; }
void AVIDump::Stop() {}
#endif
// UPnP port mapping: the embedding never maps ports, so adhoc stays
// local-only even though miniupnpc itself is compiled in.
void UPnP_Add(const char *, unsigned short, unsigned short) {}
void UPnP_Remove(const char *, unsigned short) {}
void UPnP_Notify() {}

// VR: never present in this embedding.
bool IsVREnabled() { return false; }
bool IsGameVRScene() { return false; }
bool IsFlatVRGame() { return false; }
bool IsImmersiveVRMode() { return false; }
bool IsBigScreenVRMode() { return false; }

// Hardware-GPU probes: the software-only factory above is the sole backend,
// so no hardware backend is ever available and shaders never need
// translation (the software renderer consumes them directly).
bool VulkanMayBeAvailable() { return false; }
bool TranslateShader(std::string *, ShaderLanguage, const ShaderLanguageDesc &,
                     TranslatedShaderMetadata *, std::string, ShaderLanguage,
                     ShaderStage, std::string *) { return false; }

// Single-threaded embedding: callers expect this queued on the UI thread,
// but the emulator and frontend share one thread, so run it inline.
void System_RunOnMainThread(std::function<void()> f) { f(); }

// Debugger web server port policy: there is no web server in the embedding
// (CmdLine parses the flag, nothing listens).
void WebServerSetRequireExactPort(bool) {}

// Native JIT selection: everywhere except Android arm64 this embedding
// only ever runs CPUCore::IR_INTERPRETER, so MIPS.cpp's JIT branches are
// never taken. The null jit pointer is exactly what MemFault's guards
// expect, and DoDummyJitState keeps the verbatim upstream section layout
// so savestates stay well-formed (saves are embedding-local: same writer,
// same reader).
//
// Android arm64 is the exception: psp_boot selects CPUCore::JIT_IR there,
// so the factory returns the real backend. Upstream's factory
// (Core/MIPS/JitCommon/JitCommon.cpp) is not compiled in -- it also
// houses the disassemblers this subset excludes (the Disassemble* stubs
// below) -- so the factory is re-homed here, and JitAt with it: the
// backend's fixed code (Arm64IRAsm) takes JitAt's address. At v2.0 the
// factory lost its useIR parameter (upstream's factory now returns the
// architecture's IR JIT for any native request) and JitAt takes the
// MIPSState instead of reading the globals this embedding used to
// provide. This embedding only ever requests the IR JIT; the classic
// JIT is not carried, so a classic request gets the same null every
// other platform gets.
#if defined(__ANDROID__) && defined(__aarch64__)
#include "Core/MIPS/ARM64/Arm64IRJit.h"
#endif

static const char *DescribeCreatedCore(CPUCore requested)
{
    switch (requested) {
    case CPUCore::JIT_IR:
        if (!currentMIPS->jit) return "BROKEN: JIT_IR requested but no JIT backend was created";
        return g_createdJitBackend ? "JIT (Arm64 IR)" : "JIT (IR native backend)";
    case CPUCore::JIT:
        return currentMIPS->jit ? "JIT (classic)"
            : "BROKEN: classic JIT requested but this build carries no classic JIT backend";
    case CPUCore::IR_INTERPRETER:
        return "IR interpreter (JIT not engaged)";
    case CPUCore::INTERPRETER:
        return "classic interpreter (JIT not engaged)";
    }
    return "interpreter (JIT not engaged)";
}

namespace MIPSComp {
// Verbatim upstream body from JitCommon.cpp (the file excluded above):
// the JIT's fixed code calls here when it reaches an uncompiled block.
// v2.0's version validates the pc against the address space first (the
// dispatcher's block-shadow lookup can fold a bad pc into a call here)
// and compiles through the state's own jit pointer -- the MIPSComp::jit
// global this embedding used to define is gone.
void JitAt(MIPSState *mips) {
    if (!mips->space->IsValid4AlignedAddress(mips->pc)) {
        Core_ExecException(mips->pc, mips->pc, ExecExceptionType::JUMP);
        return;
    }
    mips->jit->Compile(mips->pc);
}
#if defined(__ANDROID__) && defined(__aarch64__)
JitInterface *CreateNativeJit(MIPSState *mipsState) {
    g_createdJitBackend = "Arm64IRJit";
    return new Arm64IRJit(mipsState);
}
#else
JitInterface *CreateNativeJit(MIPSState *) { return nullptr; }
#endif
// Verbatim upstream body from JitCommon.cpp: MIPS.cpp asks this before
// giving the Media Engine state a native JIT. The answer is a property
// of the architecture's backend, which on the one platform this
// embedding has one (Android arm64) is upstream's own.
bool NativeJitRunsMediaEngine() {
#if PPSSPP_ARCH(ARM64) || PPSSPP_ARCH(AMD64)
    return true;
#else
    return false;
#endif
}
// Verbatim upstream body from JitCommon.cpp, v2.0 signature and all:
// the first dummy now round-trips the state's real default-prefix flag
// (upstream's note: writing false made a JIT loading the state assume
// an uneaten prefix for the rest of the session).
void DoDummyJitState(PointerWrap &p, const MIPSState *mips) {
    auto sec = p.Section("Jit", 1, 2);
    if (!sec)
        return;
    bool dummy = mips->HasDefaultPrefix();
    Do(p, dummy);
    if (sec >= 2) {
        dummy = true;
        Do(p, dummy);
    }
}
}

// x86 disassembler: only MemFault's crash-dump path and the debugger's JIT
// listing call this. libudis86 is excluded from the subset, so crash logs
// note the absence instead of printing disassembly.

// IR branch analysis (verbatim upstream body from JitCommon.cpp, which is
// excluded only because it also houses the native-JIT factory). At v2.0
// the constructor is all that remains here: upstream deleted the
// delaySlotInfo computation (callers maintain delaySlotIsNice instead)
// and ResolveNotTakenTarget, which nothing calls anymore.
namespace MIPSComp {
BranchInfo::BranchInfo(u32 pc, MIPSOpcode o, MIPSOpcode delayO, bool al, bool l)
		: compilerPC(pc), op(o), delaySlotOp(delayO), likely(l), andLink(al) {
	}
}

std::vector<std::string> DisassembleX86(const u8 *, int, std::vector<int> *) { return {}; }

// ---- PPSSPP v2.0 additions -------------------------------------------------
// MIPSComp::g_jitCompileTimes is defined in the excluded JitCommon.cpp
// upstream; kept headers reference it, so the definition lives here.
#include "Core/MIPS/JitCommon/JitCommon.h"
MIPSComp::JitCompileTimes MIPSComp::g_jitCompileTimes;

// Reporting stays excluded (no network reporting in this embedding); v2.0's
// Config.cpp calls UpdateConfig, a no-op here like the other Reporting shims.
namespace Reporting {
void UpdateConfig() {}
}  // namespace Reporting

// Vulkan is not part of this embedding; Config.cpp's Adreno driver-var hook
// has nothing to apply without a Vulkan loader.
#include "Common/GPU/Vulkan/VulkanDriverVars.h"
void VulkanApplyCustomDriverEnvVars(AdrenoEnvVar) {}

// VR is not part of this embedding. EmuThread.cpp queries these entry points;
// fail closed (no VR rendering, flat scene) like the other excluded
// subsystems. Signatures mirror Common/VR/PPSSPPVR.h.
#include "Common/VR/PPSSPPVR.h"
bool StartVRRender() { return false; }
void UpdateVRInput(bool, float, float) {}
void UpdateVRParams(float *) {}
void UpdateVRProjection(float *, float *) {}
void UpdateVRView(float *, float *) {}
void SetVRCompat(VRCompatFlag, long) {}
bool IsFlatVRScene() { return true; }
bool Is2DVRObject(float *, bool) { return false; }

// PSPHtmlViewerDialog (new in the subset at v2.0) launches URLs through the
// platform System_LaunchUrl; this embedding has no browser, so it fails
// closed as a no-op. Signature mirrors Common/System/System.h.
#include "Common/System/System.h"
void System_LaunchUrl(LaunchUrlType, std::string_view) {}

// NoticeView's constructor moved upstream from Common/UI/Notice.cpp into the
// app UI tree (UI/OnScreenDisplay.cpp) at v2.0; the kept PopupScreens.cpp
// still constructs notices, so the constructor is mirrored here verbatim.
#include "Common/UI/Notice.h"
NoticeView::NoticeView(NoticeLevel level, std::string_view text, std::string_view detailsText, UI::LayoutParams *layoutParams)
	: InertView(layoutParams), level_(level), text_(text), detailsText_(detailsText) {
	if (!layoutParams) {
		layoutParams_->width = UI::FILL_PARENT;
		layoutParams_->height = UI::WRAP_CONTENT;
	}
	// A notice has its own background color, so it's rounded even where the parent layout never
	// sets corners. A layout that does (like a ChoiceGroup) still overrides this.
	roundCorners_ = RoundCorners::All;
}
// Same story on ARM64: JIT-block debug disassembly, never called by the
// interpreter (only the crash handler and the stubbed debugger reference it).
std::vector<std::string> DisassembleArm64(const u8 *, int) { return {}; }

#include "Core/Util/DarwinFileSystemServices.h"
#if PPSSPP_PLATFORM(IOS) || PPSSPP_PLATFORM(MAC)
// Darwin sandbox-bookmark helpers, stubbed for an embedding with no document
// picker (see the PPSPP_MM note in scripts/core-sources.sh):
//   - Bookmarks are only ever created by the picker UI, which is not compiled
//     in, so reauthorize always finds nothing — exactly what the real method
//     returns when no bookmark exists. Both callers treat empty as "keep the
//     original path", so behavior is unchanged.
//   - Scoped-access tokens only ever enter the table via the picker UI, so
//     the table is always empty here and stop is a no-op, exactly like the
//     real method with no matching token.
Path DarwinFileSystemServices::reauthorizeBookmarkByPath(const Path &) { return Path(); }
void DarwinFileSystemServices::stopAccessingPath(const Path &) {}
#endif

// Version string: upstream generates this from git; pin the validated tree.

// CHD (MAME compressed disk) images: at the old pin this block carried
// fail-closed chd_* shims because the subset's libchdr lacked the CHD unit.
// At v2.0 the subset carries the full libchdr (the new PS1EbootFileLoader
// needs chd_get_metadata), including its vendored LZMA decoder and miniz,
// so the real implementations link and the shims are gone.


// On-screen notice widget: its measure/draw bodies live in UI/OnScreenDisplay.cpp
// (dropped with the desktop UI), so provide the verbatim wrappers over the
// kept MeasureNotice/RenderNotice helpers. Nothing in the embedding shows
// notices, but PopupScreens constructs one.
void NoticeView::GetContentDimensionsBySpec(const UIContext &dc, UI::MeasureSpec horiz, UI::MeasureSpec vert, float &w, float &h) const {
    float layoutWidth = layoutParams_->width;
    if (layoutWidth < 0) {
        layoutWidth = horiz.size;
    }
    ApplyBoundBySpec(layoutWidth, horiz);
    const int align = wrapText_ ? FLAG_WRAP_TEXT : 0;
    MeasureNotice(dc, level_, text_, detailsText_, iconName_, align, layoutWidth, &w, &h, &height1_);
}

void NoticeView::Draw(UIContext &dc) {
    dc.PushScissor(bounds_);
    const int align = wrapText_ ? FLAG_WRAP_TEXT : 0;
    RenderNotice(dc, bounds_, height1_, level_, text_, detailsText_, iconName_, align, 1.0f, OSDMessageFlags::None, 0.0f);
    dc.PopScissor();
}

// HTTP client (naett): needs libcurl, which has no place in an offline
// embedding, so every entry point fails closed. The frontend only opens
// local files; remote URLs and resolve requests never succeed.
void naettInit(naettInitData) {}
naettOption *naettMethod(const char *) { return nullptr; }
naettOption *naettHeader(const char *, const char *) { return nullptr; }
naettOption *naettBody(const char *, int) { return nullptr; }
naettOption *naettBodyWriter(naettWriteFunc, void *) { return nullptr; }
naettOption *naettTimeout(int) { return nullptr; }
naettOption *naettUserAgent(const char *) { return nullptr; }
naettReq *naettRequestWithOptions(const char *, int, const naettOption **) { return nullptr; }
naettRes *naettMake(naettReq *) { return nullptr; }
void naettFree(naettReq *) {}
int naettComplete(const naettRes *) { return 0; }
int naettGetStatus(const naettRes *) { return 0; }
int naettGetTotalBytesRead(naettRes *, int *) { return 0; }
void naettClose(naettRes *) {}
extern "C" int naettCurlLoad(void) { return 0; }

const char *PPSSPP_GIT_VERSION = "30ac244-oga";
