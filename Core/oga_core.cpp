/*
 * oga_core.cpp — the Game Boy and PSP op tables, and the backend resolver.
 *
 * See oga_core.h for why the interface exists. This file is deliberately the
 * ONLY place that names a backend's own functions, so the "which emulator runs
 * what" decision and the "how do I drive it" decision both live in one screen
 * of code instead of being re-derived at ~100 call sites in pokecore.cpp.
 *
 * The DS backend's ops live in pokecore.cpp, because they need PokeCore's
 * private type (the melonDS NDS, the Lua state, the adapter registry).
 */
#include "oga_core.h"

#include "gba_core.h"
#include "psp_core.h"
#include "mesen_core.h"
#include "snes_core.h"
#include "genesis_core.h"
#include "n64_core.h"
#include "ps1_core.h"
#include "ps2_core.h"

// For POKE_BTN_* — the app's shared pad numbering, which the PSP's button
// translation table below is indexed by. This header is stdlib-only and is on
// every include path that compiles this file (OGA_GLUE runs on all three
// targets), so it costs nothing to depend on.
#include "pokecore.h"

#include <string.h>
#include <ctype.h>

/* The PlayStation disc sniff lives with the system registry (Core/systems.cpp),
 * so the picker and this resolver read a disc the same way. Declared here, not
 * included: systems.h and pokecore.h spell the registry's C ABI with different
 * pointer types and cannot share a translation unit. */
extern "C" bool oga_file_is_ps1_disc(const char* path);
extern "C" bool oga_file_is_ps2_disc(const char* path);

/* ------------------------------------------------------------------- Game Boy
 *
 * mGBA's GBA/GB/GBC backend. Everything here is a straight forward to
 * gba_core.h — the shapes already matched, which is the whole point.
 */

static bool GbaStart(void* s)        { return gba_start((GbaCore*) s); }
static void GbaStop(void* s)         { gba_stop((GbaCore*) s); }
static bool GbaFrame(void* s)        { return gba_frame((GbaCore*) s); }

static bool GbaRead(void* s, uint32_t addr, int width, uint32_t* out)
{
    GbaCore* gba = (GbaCore*) s;
    if (!gba || (width != 1 && width != 2 && width != 4)) return false;
    *out = gba_debug_read(gba, addr, width);
    return true;
}

static bool GbaFramebuffer(void* s, int screen, int* w, int* h, const uint8_t** pixels)
{
    (void) screen;   /* one 240x160 panel; top/bottom is an NDS idea */
    GbaCore* gba = (GbaCore*) s;
    if (!gba || !gba_framebuffer(gba, w, h)) return false;
    *pixels = gba_framebuffer_ptr(gba);
    return *pixels != NULL;
}

static int GbaReadAudio(void* s, int16_t* out, int max_frames)
{
    /* ⛔ THIS SLOT WAS NULL, SO EVERY GAME BOY / GBC / GBA GAME WAS SILENT. mGBA's GB and GBA
     * cores fill their own audio ring whether or not anyone drains it; with no member here
     * poke_read_audio returned 0 forever and the game's music and effects were discarded. */
    return gba_read_audio((GbaCore*) s, out, max_frames);
}

static void GbaSetButton(void* s, int pad_button, bool down)
{
    /* Pad indices 0-9 match mGBA's own key order (A,B,Select,Start,Right,Left,
     * Up,Down,R,L). X/Y (10/11) do not exist on a Game Boy and are dropped:
     * silently ignoring is right here, because the UI never offers them (the
     * registry lists two face buttons for this console). */
    if (pad_button < 0 || pad_button >= GBA_BTN_COUNT) return;
    gba_set_button((GbaCore*) s, pad_button, down);
}

static void GbaSetHotkey(void* s, const char* key, bool down)
{
    if (key && *key) gba_set_hotkey((GbaCore*) s, key, down);
}

static void GbaSetScriptDir(void* s, const char* dir)
{
    if (dir && *dir) gba_set_script_dir((GbaCore*) s, dir);
}

static bool GbaSaveState(void* s, const char* path) { return gba_save_state((GbaCore*) s, path); }
static bool GbaLoadState(void* s, const char* path) { return gba_load_state((GbaCore*) s, path); }
static unsigned long long GbaFrames(void* s) { return gba_frames_completed((GbaCore*) s); }
static const char* GbaLastError(void* s)     { return gba_last_error((GbaCore*) s); }

static const OgaCoreOps kGbaOps = {
    "gba",
    GbaStart, GbaStop, GbaFrame,
    NULL,                       /* tick: nothing per-frame */
    GbaRead,
    NULL, NULL,                 /* attach/on_frame: no adapter layer on this path */
    GbaFramebuffer,
    GbaSetButton, NULL, NULL,   /* no analog, no touch, hotkeys yes */
    GbaSetHotkey,
    GbaSetScriptDir,
    NULL,                       /* reader_set: the Game Boy reader set is chosen in Swift, not by
                                 * ROM identity, so this backend names no bundled set */
    GbaReadAudio,               /* the console's own audio (see gba_read_audio) */
    GbaSaveState, GbaLoadState,
    GbaFrames, GbaLastError,
    NULL,                       /* set_direction: no direction layer on this console (auto walk is SNES-only) */
    NULL,                       /* write: no write path on the Game Boy */
    NULL,                       /* set_analog_right: no right stick on this console */
    NULL,                       /* frame_rate: none reported (the host keeps its own pace) */
    NULL,                       /* read_save_card: no save medium on this console */
    NULL,                       /* list_saves: no save folders on this console */
    NULL,                       /* utility_dialog: no firmware-drawn dialog on this console */
};

OgaCore oga_gba_core(GbaCore* gba)
{
    OgaCore c = { &kGbaOps, gba };
    return c;
}

/* ------------------------------------------------------------------------ NES
 *
 * MesenCE. Same story as GBA: the shapes came from mesen_core.h, which was written from the
 * backend contract rather than from Mesen's own API, so this table is thin on purpose.
 *
 * ⛔ WHAT IS NULL HERE, AND WHY. No attach/on_frame (the NES core has no adapter layer of its own --
 * Core/nes_adapter.cpp reads through the Host this core feeds, same as every other adapter). No
 * tick (nothing to flush per frame; battery save happens on stop). No analog, no touch (a NES pad
 * has neither). No audio: nes_read_audio returns 0 and says so, and a NULL here would say the same
 * thing less clearly, so it is wired to the real function.
 */

static bool NesStart(void* s) { return nes_start((NesCore*) s); }
static void NesStop(void* s)  { nes_stop((NesCore*) s); }
static bool NesFrame(void* s) { return nes_frame((NesCore*) s); }

static bool NesRead(void* s, uint32_t addr, int width, uint32_t* out)
{
    return nes_read((NesCore*) s, addr, width, out);
}

static bool NesFramebuffer(void* s, int screen, int* w, int* h, const uint8_t** pixels)
{
    (void) screen;   /* one 256x240 panel; top/bottom is an NDS idea */
    NesCore* nes = (NesCore*) s;
    if (!nes || !nes_framebuffer(nes, w, h)) return false;
    *pixels = nes_framebuffer_ptr(nes);
    return *pixels != NULL;
}

static void NesSetButton(void* s, int pad_button, bool down)
{
    /* The app's shared pad indices for a two-face-button console: 0=A, 1=B, 2=Select, 3=Start
     * (the POKE_BTN_* order mesen_core.h documents), and 4..7 for the d-pad. nes_core maps those
     * to the controller's own bit order; anything above the console's count is dropped, because
     * the UI never offers it (the registry lists no X/Y for this console). */
    if (pad_button < 0 || pad_button >= NES_BTN_COUNT) return;
    nes_set_button((NesCore*) s, pad_button, down);
}

/* ⛔ THE READER NEEDS A SCRIPT DIRECTORY. nes_set_script_dir exists and loads the mod; a NULL slot
 * here is the difference between "the console runs" and "the reader talks". */
static void NesSetScriptDir(void* s, const char* dir) {
    if (dir && *dir) nes_set_script_dir((NesCore*) s, dir);
}

/* The reader set for the loaded ROM, by CRC. See Core/mesen_core.cpp's kReaderSets. */
static const char* NesReaderSet(void* s) {
    NesCore* nes = (NesCore*) s;
    return nes ? nes_reader_set(nes) : "";
}

static bool NesSaveState(void* s, const char* path) { return nes_save_state((NesCore*) s, path); }
static bool NesLoadState(void* s, const char* path) { return nes_load_state((NesCore*) s, path); }
static unsigned long long NesFrames(void* s) { return nes_frames_completed((NesCore*) s); }
static const char* NesLastError(void* s)     { return nes_last_error((NesCore*) s); }

static const OgaCoreOps kNesOps = {
    "nes",                      /* id */
    NesStart, NesStop, NesFrame,
    NULL,                       /* tick: nothing to flush per frame (battery save happens on stop) */
    NesRead,
    NULL, NULL,                 /* attach, on_frame: no adapter layer on this path */
    NesFramebuffer,
    NesSetButton,               /* set_button */
    NULL,                       /* set_analog: a NES pad has no stick */
    NULL,                       /* set_touch:  no touchscreen */
    NULL,                       /* set_hotkey: none defined for this console yet */
    NesSetScriptDir,            /* set_script_dir: loads the NES reader mod */
    NesReaderSet,               /* reader_set: which bundled reader this ROM needs */
    NULL,                       /* read_audio: nes_read_audio exists but returns 0 by design; a NULL
                                 * slot says the same thing, so wire it when there is real audio */
    NesSaveState, NesLoadState, /* both refuse out loud today -- see mesen_core.cpp */
    NesFrames, NesLastError,
    NULL,                       /* set_direction: no direction layer on this console (auto walk is SNES-only) */
    NULL,                       /* write: the NES is read-only by contract (mesen_core.h) */
    NULL,                       /* set_analog_right: no right stick on this console */
    NULL,                       /* frame_rate: none reported (the host keeps its own pace) */
    NULL,                       /* read_save_card: no save medium on this console */
    NULL,                       /* list_saves: no save folders on this console */
    NULL,                       /* utility_dialog: no firmware-drawn dialog on this console */
};

OgaCore oga_nes_core(NesCore* nes)
{
    OgaCore c = { &kNesOps, nes };
    return c;
}

/* ------------------------------------------------------------------------ PSP
 *
 * PPSSPP. Same story: the shapes came from psp_core.h.
 */

static bool PspStart(void* s) { return psp_start((PspCore*) s); }
static void PspStop(void* s)  { psp_stop((PspCore*) s); }
static bool PspFrame(void* s) { return psp_frame((PspCore*) s); }

static bool PspRead(void* s, uint32_t addr, int width, uint32_t* out)
{
    PspCore* psp = (PspCore*) s;
    if (!psp || (width != 1 && width != 2 && width != 4)) return false;
    *out = psp_debug_read(psp, addr, width);
    return true;
}

static bool PspFramebuffer(void* s, int screen, int* w, int* h, const uint8_t** pixels)
{
    (void) screen;   /* one 480x272 panel */
    PspCore* psp = (PspCore*) s;
    if (!psp || !psp_framebuffer(psp, w, h)) return false;
    *pixels = psp_framebuffer_ptr(psp);
    return *pixels != NULL;
}

/* The app's shared pad indices, translated to PPSSPP's own button order.
 * Kept as a table rather than arithmetic because the two orderings genuinely
 * differ (PSP starts at Select, not A) and a wrong index is a wrong button. */
static const int kPadToPsp[POKE_BTN_COUNT] = {
    PSP_BTN_CROSS,    /* A */
    PSP_BTN_CIRCLE,   /* B */
    PSP_BTN_SELECT,   /* Select */
    PSP_BTN_START,    /* Start */
    PSP_BTN_RIGHT,    /* Right */
    PSP_BTN_LEFT,     /* Left */
    PSP_BTN_UP,       /* Up */
    PSP_BTN_DOWN,     /* Down */
    PSP_BTN_R,        /* R */
    PSP_BTN_L,        /* L */
    PSP_BTN_TRIANGLE, /* X */
    PSP_BTN_SQUARE,   /* Y */
};

static void PspSetButton(void* s, int pad_button, bool down)
{
    /* The PSP has four face buttons where the DS has four, so X/Y map onto
     * Triangle/Square rather than being dropped. */
    if (pad_button < 0 || pad_button >= POKE_BTN_COUNT) return;
    psp_set_button((PspCore*) s, kPadToPsp[pad_button], down);
}

static void PspSetAnalog(void* s, float x, float y) { psp_set_analog((PspCore*) s, x, y); }

static int PspReadAudio(void* s, int16_t* out, int max_frames)
{
    return psp_read_audio((PspCore*) s, out, max_frames);
}

/* The debug channel's poke (Core/debug_channel.h). psp_debug_write keeps
 * the read's guards and is silent on a bad address, so the channel reads the
 * value back and reports what actually landed. */
static bool PspWrite(void* s, uint32_t addr, int width, uint32_t value)
{
    PspCore* psp = (PspCore*) s;
    if (!psp || (width != 1 && width != 2 && width != 4)) return false;
    psp_debug_write(psp, addr, value, width);
    return true;
}

static bool PspSaveState(void* s, const char* path) { return psp_save_state((PspCore*) s, path); }
static bool PspLoadState(void* s, const char* path) { return psp_load_state((PspCore*) s, path); }
static unsigned long long PspFrames(void* s) { return psp_frames_completed((PspCore*) s); }
static const char* PspLastError(void* s)     { return psp_last_error((PspCore*) s); }
static uint32_t PspListSaves(void* s, char* buf, uint32_t cap) { return psp_list_saves((PspCore*) s, buf, cap); }
static bool PspUtilityDialog(void* s) { return psp_utility_dialog_active((PspCore*) s); }

static const OgaCoreOps kPspOps = {
    "psp",
    PspStart, PspStop, PspFrame,
    NULL,
    PspRead,
    NULL, NULL,
    PspFramebuffer,
    PspSetButton, PspSetAnalog, NULL,   /* no touch screen */
    NULL,                               /* no hotkey layer on PSP */
    NULL,                               /* no external script set on PSP */
    NULL,                               /* reader_set: no bundled PSP reader set */
    PspReadAudio,
    PspSaveState, PspLoadState,
    PspFrames, PspLastError,
    NULL,                       /* set_direction: no direction layer on this console (auto walk is SNES-only) */
    PspWrite,                   /* write: psp_debug_write, the debug channel's poke */
    NULL,                       /* set_analog_right: no right stick on this console */
    NULL,                       /* frame_rate: none reported (the host keeps its own pace) */
    NULL,                       /* read_save_card: no memory card image on this console */
    PspListSaves,               /* list_saves: the memory stick's PSP/SAVEDATA folders */
    PspUtilityDialog,           /* utility_dialog: PPSSPP's own dialog active flag */
};

OgaCore oga_psp_core(PspCore* psp)
{
    OgaCore c = { &kPspOps, psp };
    return c;
}

/* ------------------------------------------------------------------------ SNES
 *
 * MesenCE's SNES console. The table is the NES table's shape with the SNES facts:
 * twelve pad buttons (ABXY + L/R + Select/Start + d-pad), no analog, no touch,
 * no script directory, no bundled reader set yet, and no audio (the core returns
 * 0 by design until Mesen's audio device is wired).
 */

static bool SnesStart(void* s) { return snes_start((SnesCore*) s); }
static void SnesStop(void* s)  { snes_stop((SnesCore*) s); }
static bool SnesFrame(void* s) { return snes_frame((SnesCore*) s); }

static bool SnesRead(void* s, uint32_t addr, int width, uint32_t* out)
{
    return snes_read((SnesCore*) s, addr, width, out);
}

static bool SnesFramebuffer(void* s, int screen, int* w, int* h, const uint8_t** pixels)
{
    (void) screen;   /* one panel; top/bottom is an NDS idea */
    SnesCore* snes = (SnesCore*) s;
    if (!snes || !snes_framebuffer(snes, w, h)) return false;
    *pixels = snes_framebuffer_ptr(snes);
    return *pixels != NULL;
}

static void SnesSetButton(void* s, int pad_button, bool down)
{
    /* The app's shared pad indices, in POKE_BTN_* order, translated to this core's
     * own order. Kept as a table because the two orders genuinely differ
     * (POKE puts Select before Start and Right before Left) and a wrong index is
     * a wrong button. */
    static const int kPadToSnes[POKE_BTN_COUNT] = {
        SNES_BTN_A,      /* A */
        SNES_BTN_B,      /* B */
        SNES_BTN_SELECT, /* Select */
        SNES_BTN_START,  /* Start */
        SNES_BTN_RIGHT,  /* Right */
        SNES_BTN_LEFT,   /* Left */
        SNES_BTN_UP,     /* Up */
        SNES_BTN_DOWN,   /* Down */
        SNES_BTN_R,      /* R */
        SNES_BTN_L,      /* L */
        SNES_BTN_X,      /* X */
        SNES_BTN_Y,      /* Y */
    };
    if (pad_button < 0 || pad_button >= POKE_BTN_COUNT) return;
    snes_set_button((SnesCore*) s, kPadToSnes[pad_button], down);
}

static void SnesSetDirection(void* s, int dir, bool down)
{
    /* snes_set_direction takes the shared direction numbering itself
     * (0 up, 1 down, 2 left, 3 right) and owns the SNES_BTN_*
     * translation, the lease and arbitration — this is a pass-through,
     * like SnesSetButton's table one level up. */
    snes_set_direction((SnesCore*) s, dir, down);
}

/* The debug channel's poke. snes_write refuses exactly as snes_read does. */
static bool SnesWrite(void* s, uint32_t addr, int width, uint32_t value)
{
    return snes_write((SnesCore*) s, addr, width, value);
}

static bool SnesSaveState(void* s, const char* path) { return snes_save_state((SnesCore*) s, path); }
static bool SnesLoadState(void* s, const char* path) { return snes_load_state((SnesCore*) s, path); }
static unsigned long long SnesFrames(void* s) { return snes_frames_completed((SnesCore*) s); }
static const char* SnesLastError(void* s)     { return snes_last_error((SnesCore*) s); }

static const OgaCoreOps kSnesOps = {
    "snes",
    SnesStart, SnesStop, SnesFrame,
    NULL,                       /* tick */
    SnesRead,
    NULL, NULL,                 /* attach, on_frame: the adapter layer is the app's */
    SnesFramebuffer,
    SnesSetButton,              /* set_button */
    NULL,                       /* set_analog: a SNES pad has no stick */
    NULL,                       /* set_touch: no touchscreen */
    NULL,                       /* set_hotkey: no hotkey layer on SNES */
    NULL,                       /* set_script_dir: no external reader set */
    NULL,                       /* reader_set: no bundled SNES reader set yet */
    NULL,                       /* read_audio: snes_read_audio returns 0 by design */
    SnesSaveState, SnesLoadState,
    SnesFrames, SnesLastError,
    SnesSetDirection,           /* set_direction */
    SnesWrite,                  /* write: snes_write, the debug channel's poke */
    NULL,                       /* set_analog_right: no right stick on this console */
    NULL,                       /* frame_rate: none reported (the host keeps its own pace) */
    NULL,                       /* read_save_card: no save medium on this console */
    NULL,                       /* list_saves: no save folders on this console */
    NULL,                       /* utility_dialog: no firmware-drawn dialog on this console */
};

OgaCore oga_snes_core(SnesCore* snes)
{
    OgaCore c = { &kSnesOps, snes };
    return c;
}

/* --------------------------------------------------------------------- Genesis
 *
 * Genesis Plus GX. The shapes came from genesis_core.h, written from the
 * backend contract like mesen_core.h before it, so this table is thin on
 * purpose.
 *
 * ⛔ WHAT IS NULL HERE, AND WHY. No attach/on_frame (the Genesis has no
 * adapter layer of its own — Core/genesis_adapter.cpp is a console row that
 * refuses, and the Host path the adapters share is fed by pokecore, as on the
 * NES). No tick, no analog, no touch. No reader_set and no set_script_dir:
 * NO bundled Genesis reader exists, and inventing a set name would have the
 * app go looking for files that are not in the bundle.
 *
 * THE PAD, SHARED INDEX → GENESIS. The registry row (Core/systems.cpp) lists
 * six face buttons on the shared slots: A on BTN_A, B on BTN_B, C on BTN_X,
 * then the 6-button row on the remaining slots — X on BTN_L, Y on BTN_Y, Z on
 * BTN_R — which is the mapping the registry's own comment prescribes. This
 * function is where those slots become the core's INPUT_* bits, with Mode on
 * the shared Select slot (Mode is the pad's system key, as Select is on the
 * Nintendo pads) and Start on Start.
 */

static bool GenesisStart(void* s) { return genesis_start((GenesisCore*) s); }
static void GenesisStop(void* s)  { genesis_stop((GenesisCore*) s); }
static bool GenesisFrame(void* s) { return genesis_frame((GenesisCore*) s); }

static bool GenesisRead(void* s, uint32_t addr, int width, uint32_t* out)
{
    return genesis_read((GenesisCore*) s, addr, width, out);
}

static bool GenesisFramebuffer(void* s, int screen, int* w, int* h, const uint8_t** pixels)
{
    (void) screen;   /* one panel; top/bottom is an NDS idea */
    GenesisCore* genesis = (GenesisCore*) s;
    if (!genesis || !genesis_framebuffer(genesis, w, h)) return false;
    *pixels = genesis_framebuffer_ptr(genesis);
    return *pixels != NULL;
}

static void GenesisSetButton(void* s, int pad_button, bool down)
{
    /* The shared pad indices are positional: A=0 B=1 Select=2 Start=3
     * Right=4 Left=5 Up=6 Down=7 R=8 L=9 X=10 Y=11. In the Genesis row's
     * slots: X(10) is the pad's C, L(9) its X, Y(11) its Y, R(8) its Z. */
    static const int kGenButton[12] = {
        GEN_BTN_A,     /* 0: A      -> A */
        GEN_BTN_B,     /* 1: B      -> B */
        GEN_BTN_MODE,  /* 2: Select -> Mode */
        GEN_BTN_START, /* 3: Start  -> Start */
        GEN_BTN_RIGHT, /* 4 */
        GEN_BTN_LEFT,  /* 5 */
        GEN_BTN_UP,    /* 6 */
        GEN_BTN_DOWN,  /* 7 */
        GEN_BTN_Z,     /* 8: R      -> Z */
        GEN_BTN_X,     /* 9: L      -> X */
        GEN_BTN_C,     /* 10: X     -> C */
        GEN_BTN_Y,     /* 11: Y     -> Y */
    };
    if (pad_button < 0 || pad_button >= 12) return;
    genesis_set_button((GenesisCore*) s, kGenButton[pad_button], down);
}

static int GenesisReadAudio(void* s, int16_t* out, int max_frames)
{
    return genesis_read_audio((GenesisCore*) s, out, max_frames);
}

static bool GenesisSaveState(void* s, const char* path)
{
    return genesis_save_state((GenesisCore*) s, path);
}
static bool GenesisLoadState(void* s, const char* path)
{
    return genesis_load_state((GenesisCore*) s, path);
}
static unsigned long long GenesisFrames(void* s)
{
    return genesis_frames_completed((GenesisCore*) s);
}
static const char* GenesisLastError(void* s)
{
    GenesisCore* genesis = (GenesisCore*) s;
    return genesis ? genesis_last_error(genesis) : "no core";
}

static const OgaCoreOps kGenesisOps = {
    "genesis",                  /* id */
    GenesisStart,
    GenesisStop,
    GenesisFrame,
    NULL,                       /* tick: battery save flushes on stop */
    GenesisRead,
    NULL,                       /* attach: no adapter layer in the core */
    NULL,                       /* on_frame */
    GenesisFramebuffer,
    GenesisSetButton,
    NULL,                       /* set_analog: a Genesis pad has no stick */
    NULL,                       /* set_touch: no touch screen */
    NULL,                       /* set_hotkey: the native adapters are the only reader */
    NULL,                       /* set_script_dir: no bundled Genesis reader set */
    NULL,                       /* reader_set: no bundled Genesis reader set */
    GenesisReadAudio,
    GenesisSaveState,
    GenesisLoadState,
    GenesisFrames,
    GenesisLastError,
    NULL,                       /* set_direction: no direction layer on this console (auto walk is SNES-only) */
    NULL,                       /* write: no write path on the Genesis */
    NULL,                       /* set_analog_right: no right stick on this console */
    NULL,                       /* frame_rate: none reported (the host keeps its own pace) */
    NULL,                       /* read_save_card: no save medium on this console */
    NULL,                       /* list_saves: no save folders on this console */
    NULL,                       /* utility_dialog: no firmware-drawn dialog on this console */
};

OgaCore oga_genesis_core(GenesisCore* genesis)
{
    OgaCore c;
    c.ops = &kGenesisOps;
    c.state = genesis;
    return c;
}

/* ------------------------------------------------------------ Nintendo 64
 *
 * Mupen64Plus-Next on its software path (angrylion RDP, cxd4 RSP, cached
 * interpreter), wrapped by Core/n64_core.cpp. The table is thin on purpose.
 *
 * ⛔ WHAT IS NULL HERE, AND WHY. No attach/on_frame (Core/n64_adapter.cpp is a
 * console row, and the Host path the adapters share is fed by pokecore, as on
 * the NES). No tick (the battery save flushes on stop and before a state is
 * saved). No touch, no hotkeys, no reader set: NO bundled N64 reader exists
 * yet, and inventing a set name would have the app look for files that are
 * not in the bundle.
 *
 * THE PAD, SHARED INDEX -> N64. The app's pad has twelve slots; the N64 has
 * fourteen inputs. The registry row (Core/systems.cpp) names what each slot
 * does on this console, and this table is where the slots become the core's
 * buttons:
 *   A, B, Start and the d-pad are themselves;
 *   L is the Z trigger (the N64's most-used shoulder: it sits under the
 *     player's finger and most games use it where others use L);
 *   R is R;
 *   X is C-left, Y is C-right, Select is C-down.
 * C-UP AND THE N64's OWN L RIDE THE EXTENDED SLOTS (POKE_BTN_N64_C_UP = 12,
 * POKE_BTN_N64_L = 13, pokecore.h) — the wider pad, not a hidden chord. They
 * had no slot until Pokémon Stadium proved C-up is not a look key everywhere:
 * its Fight menu picks moves with the four C buttons, so the Up-slot move was
 * unreachable. The registry row (Core/systems.cpp) lists both, so the pads
 * show them. The stick goes through set_analog.
 */

static bool N64Start(void* s) { return n64_start((N64Core*) s); }
static void N64Stop(void* s)  { n64_stop((N64Core*) s); }
static bool N64Frame(void* s) { return n64_frame((N64Core*) s); }

static bool N64Read(void* s, uint32_t addr, int width, uint32_t* out)
{
    /* RDRAM in the CPU's big-endian view, through KSEG0/KSEG1 or physical. */
    return n64_read((N64Core*) s, addr, width, out);
}

static bool N64Framebuffer(void* s, int screen, int* w, int* h, const uint8_t** pixels)
{
    (void) screen;   /* one panel */
    N64Core* n64 = (N64Core*) s;
    if (!n64 || !n64_framebuffer(n64, w, h)) return false;
    *pixels = n64_framebuffer_ptr(n64);
    return *pixels != NULL;
}

static void N64SetButton(void* s, int pad_button, bool down)
{
    /* Shared indices: A=0 B=1 Select=2 Start=3 Right=4 Left=5 Up=6 Down=7
     * R=8 L=9 X=10 Y=11, then the extended POKE_BTN_N64_C_UP=12 and
     * POKE_BTN_N64_L=13. */
    static const int kN64Button[14] = {
        N64_BTN_A,       /* 0: A      -> A */
        N64_BTN_B,       /* 1: B      -> B */
        N64_BTN_C_DOWN,  /* 2: Select -> C-down */
        N64_BTN_START,   /* 3: Start  -> Start */
        N64_BTN_RIGHT,   /* 4 */
        N64_BTN_LEFT,    /* 5 */
        N64_BTN_UP,      /* 6 */
        N64_BTN_DOWN,    /* 7 */
        N64_BTN_R,       /* 8: R      -> R */
        N64_BTN_Z,       /* 9: L      -> Z */
        N64_BTN_C_LEFT,  /* 10: X     -> C-left */
        N64_BTN_C_RIGHT, /* 11: Y     -> C-right */
        N64_BTN_C_UP,    /* 12: extended -> C-up */
        N64_BTN_L,       /* 13: extended -> the N64's own L */
    };
    if (pad_button < 0 || pad_button >= 14) return;
    n64_set_button((N64Core*) s, kN64Button[pad_button], down);
}

static void N64SetAnalog(void* s, float x, float y) { n64_set_analog((N64Core*) s, x, y); }

static int N64ReadAudio(void* s, int16_t* out, int max_frames)
{
    return n64_read_audio((N64Core*) s, out, max_frames);
}

static bool N64SaveState(void* s, const char* path) { return n64_save_state((N64Core*) s, path); }
static bool N64LoadState(void* s, const char* path) { return n64_load_state((N64Core*) s, path); }
static unsigned long long N64Frames(void* s) { return n64_frames_completed((N64Core*) s); }
static const char* N64LastError(void* s)
{
    N64Core* n64 = (N64Core*) s;
    return n64 ? n64_last_error(n64) : "no core";
}

static const OgaCoreOps kN64Ops = {
    "n64",                      /* id */
    N64Start,
    N64Stop,
    N64Frame,
    NULL,                       /* tick: battery save flushes on stop */
    N64Read,
    NULL,                       /* attach: no adapter layer in the core */
    NULL,                       /* on_frame */
    N64Framebuffer,
    N64SetButton,
    N64SetAnalog,
    NULL,                       /* set_touch: no touch screen */
    NULL,                       /* set_hotkey: the native adapters are the only reader */
    NULL,                       /* set_script_dir: no bundled N64 reader set */
    NULL,                       /* reader_set: no bundled N64 reader set */
    N64ReadAudio,
    N64SaveState,
    N64LoadState,
    N64Frames,
    N64LastError,
    NULL,                       /* set_direction: no direction layer on this console */
    NULL,                       /* write: no write path into N64 RDRAM yet */
    NULL,                       /* set_analog_right: no right stick on this console */
    NULL,                       /* frame_rate: none reported (the host keeps its own pace) */
    NULL,                       /* read_save_card: no save medium on this console */
    NULL,                       /* list_saves: no save folders on this console */
    NULL,                       /* utility_dialog: no firmware-drawn dialog on this console */
};

OgaCore oga_n64_core(N64Core* n64)
{
    OgaCore c;
    c.ops = &kN64Ops;
    c.state = n64;
    return c;
}

/* ------------------------------------------------------------------ PlayStation
 *
 * PCSX ReARMed, driven through its libretro frontend (Core/ps1_core.cpp). Thin
 * like the Genesis table, and NULL in the same places for the same reasons:
 * no adapter layer in the core (Core/ps1_adapter.cpp is a console row that
 * refuses until a game has a reader), no bundled Lua reader set, no touch, no
 * hotkeys, no direction layer.
 *
 * THE PAD, SHARED INDEX → PLAYSTATION. The registry row lists Cross, Circle,
 * Triangle and Square on BTN_A, BTN_B, BTN_X and BTN_Y; the shared L and R
 * slots are L1 and R1. L2, R2, L3 and R3 ride the extended slots past the
 * shared twelve (POKE_BTN_L2..POKE_BTN_R3 in pokecore.h).
 *
 * THE STICKS. The wrapper reports a DualShock, which starts in digital mode,
 * so every digital game sees the pad it expects; set_analog is the left
 * stick and set_analog_right the right. frame_rate reports the disc's own
 * rate, so a PAL game runs at 50 frames a second, not 60.
 */

static bool Ps1Start(void* s) { return ps1_start((Ps1Core*) s); }
static void Ps1Stop(void* s)  { ps1_stop((Ps1Core*) s); }
static bool Ps1Frame(void* s) { return ps1_frame((Ps1Core*) s); }

static bool Ps1Read(void* s, uint32_t addr, int width, uint32_t* out)
{
    return ps1_read((Ps1Core*) s, addr, width, out);
}

static bool Ps1Framebuffer(void* s, int screen, int* w, int* h, const uint8_t** pixels)
{
    (void) screen;   /* one panel */
    Ps1Core* ps1 = (Ps1Core*) s;
    if (!ps1 || !ps1_framebuffer(ps1, w, h)) return false;
    *pixels = ps1_framebuffer_ptr(ps1);
    return *pixels != NULL;
}

static void Ps1SetButton(void* s, int pad_button, bool down)
{
    /* Shared pad indices: A=0 B=1 Select=2 Start=3 Right=4 Left=5 Up=6
     * Down=7 R=8 L=9 X=10 Y=11. */
    static const int kPs1Button[POKE_BTN_EXT_COUNT] = {
        PS1_BTN_CROSS,    /* 0: A      -> Cross */
        PS1_BTN_CIRCLE,   /* 1: B      -> Circle */
        PS1_BTN_SELECT,   /* 2 */
        PS1_BTN_START,    /* 3 */
        PS1_BTN_RIGHT,    /* 4 */
        PS1_BTN_LEFT,     /* 5 */
        PS1_BTN_UP,       /* 6 */
        PS1_BTN_DOWN,     /* 7 */
        PS1_BTN_R1,       /* 8: R      -> R1 */
        PS1_BTN_L1,       /* 9: L      -> L1 */
        PS1_BTN_TRIANGLE, /* 10: X     -> Triangle */
        PS1_BTN_SQUARE,   /* 11: Y     -> Square */
        PS1_BTN_L2,       /* 12: the extended L2 slot */
        PS1_BTN_R2,       /* 13: R2 */
        PS1_BTN_L3,       /* 14: L3, the left stick's click */
        PS1_BTN_R3,       /* 15: R3 */
    };
    if (pad_button < 0 || pad_button >= POKE_BTN_EXT_COUNT) return;
    ps1_set_button((Ps1Core*) s, kPs1Button[pad_button], down);
}

static void Ps1SetAnalog(void* s, float x, float y)
{
    ps1_set_analog((Ps1Core*) s, PS1_STICK_LEFT, x, y);
}
static void Ps1SetAnalogRight(void* s, float x, float y)
{
    ps1_set_analog((Ps1Core*) s, PS1_STICK_RIGHT, x, y);
}
static double Ps1FrameRate(void* s) { return ps1_frame_rate((Ps1Core*) s); }

static int Ps1ReadAudio(void* s, int16_t* out, int max_frames)
{
    return ps1_read_audio((Ps1Core*) s, out, max_frames);
}
static bool Ps1SaveState(void* s, const char* path) { return ps1_save_state((Ps1Core*) s, path); }
static bool Ps1LoadState(void* s, const char* path) { return ps1_load_state((Ps1Core*) s, path); }
static uint32_t Ps1ReadSaveCard(void* s, uint8_t* buf, uint32_t cap) {
    return ps1_memory_card((Ps1Core*) s, buf, cap);
}
static unsigned long long Ps1Frames(void* s) { return ps1_frames_completed((Ps1Core*) s); }
static const char* Ps1LastError(void* s)
{
    Ps1Core* ps1 = (Ps1Core*) s;
    return ps1 ? ps1_last_error(ps1) : "no core";
}

static const OgaCoreOps kPs1Ops = {
    "ps1",                      /* id */
    Ps1Start,
    Ps1Stop,
    Ps1Frame,
    NULL,                       /* tick: the memory card flushes on stop and before a state save */
    Ps1Read,
    NULL,                       /* attach: no adapter layer in the core */
    NULL,                       /* on_frame */
    Ps1Framebuffer,
    Ps1SetButton,
    Ps1SetAnalog,               /* the DualShock's left stick */
    NULL,                       /* set_touch: no touch screen */
    NULL,                       /* set_hotkey: the native adapters are the only reader */
    NULL,                       /* set_script_dir: no bundled PlayStation reader set */
    NULL,                       /* reader_set: no bundled PlayStation reader set */
    Ps1ReadAudio,
    Ps1SaveState,
    Ps1LoadState,
    Ps1Frames,
    Ps1LastError,
    NULL,                       /* set_direction: no direction layer on this console */
    NULL,                       /* write: no write path into the PlayStation's RAM yet */
    Ps1SetAnalogRight,          /* the DualShock's right stick */
    Ps1FrameRate,               /* 50 for a PAL disc, about 59.94 for NTSC */
    Ps1ReadSaveCard,            /* slot-1 memory card copy for save-slot narration */
    NULL,                       /* list_saves: no save folders on this console */
    NULL,                       /* utility_dialog: no firmware-drawn dialog on this console */
};

OgaCore oga_ps1_core(Ps1Core* ps1)
{
    OgaCore c;
    c.ops = &kPs1Ops;
    c.state = ps1;
    return c;
}

/* ---------------------------------------------------------------- PlayStation 2
 *
 * The same shape as the PlayStation above, over Core/ps2_core.cpp: a
 * dlopen()ed libretro core (Play!, or ARMSX2 when a BIOS is present)
 * behind the same pad layout — the DualShock 2 kept the DualShock's
 * numbering, so the button table is the PS1 table with PS2 names. The
 * wrapper owns the core file, the GL context and the memory cards; this
 * layer only forwards. frame_rate reports the disc's own rate, so a PAL
 * game runs at 50 frames a second, not 60. */

static bool Ps2Start(void* s) { return ps2_start((Ps2Core*) s); }
static void Ps2Stop(void* s)  { ps2_stop((Ps2Core*) s); }
static bool Ps2Frame(void* s) { return ps2_frame((Ps2Core*) s); }

static bool Ps2Read(void* s, uint32_t addr, int width, uint32_t* out)
{
    return ps2_read((Ps2Core*) s, addr, width, out);
}

static bool Ps2Framebuffer(void* s, int screen, int* w, int* h, const uint8_t** pixels)
{
    (void) screen;   /* one panel */
    Ps2Core* ps2 = (Ps2Core*) s;
    if (!ps2 || !ps2_framebuffer(ps2, w, h)) return false;
    *pixels = ps2_framebuffer_ptr(ps2);
    return *pixels != NULL;
}

static void Ps2SetButton(void* s, int pad_button, bool down)
{
    static const int kPs2Button[POKE_BTN_EXT_COUNT] = {
        PS2_BTN_CROSS,    /* 0: A      -> Cross */
        PS2_BTN_CIRCLE,   /* 1: B      -> Circle */
        PS2_BTN_SELECT,   /* 2 */
        PS2_BTN_START,    /* 3 */
        PS2_BTN_RIGHT,    /* 4 */
        PS2_BTN_LEFT,     /* 5 */
        PS2_BTN_UP,       /* 6 */
        PS2_BTN_DOWN,     /* 7 */
        PS2_BTN_R1,       /* 8: R      -> R1 */
        PS2_BTN_L1,       /* 9: L      -> L1 */
        PS2_BTN_TRIANGLE, /* 10: X     -> Triangle */
        PS2_BTN_SQUARE,   /* 11: Y     -> Square */
        PS2_BTN_L2,       /* 12: the extended L2 slot */
        PS2_BTN_R2,       /* 13: R2 */
        PS2_BTN_L3,       /* 14: L3, the left stick's click */
        PS2_BTN_R3,       /* 15: R3 */
    };
    if (pad_button < 0 || pad_button >= POKE_BTN_EXT_COUNT) return;
    ps2_set_button((Ps2Core*) s, kPs2Button[pad_button], down);
}

static void Ps2SetAnalog(void* s, float x, float y)
{
    ps2_set_analog((Ps2Core*) s, PS2_STICK_LEFT, x, y);
}
static void Ps2SetAnalogRight(void* s, float x, float y)
{
    ps2_set_analog((Ps2Core*) s, PS2_STICK_RIGHT, x, y);
}
static double Ps2FrameRate(void* s) { return ps2_frame_rate((Ps2Core*) s); }

static int Ps2ReadAudio(void* s, int16_t* out, int max_frames)
{
    return ps2_read_audio((Ps2Core*) s, out, max_frames);
}
static bool Ps2SaveState(void* s, const char* path) { return ps2_save_state((Ps2Core*) s, path); }
static bool Ps2LoadState(void* s, const char* path) { return ps2_load_state((Ps2Core*) s, path); }
static unsigned long long Ps2Frames(void* s) { return ps2_frames_completed((Ps2Core*) s); }
static const char* Ps2LastError(void* s)
{
    Ps2Core* ps2 = (Ps2Core*) s;
    return ps2 ? ps2_last_error(ps2) : "no core";
}

static const OgaCoreOps kPs2Ops = {
    "ps2",                      /* id */
    Ps2Start,
    Ps2Stop,
    Ps2Frame,
    NULL,                       /* tick: the memory cards are the core's own files */
    Ps2Read,
    NULL,                       /* attach: no adapter layer in the core */
    NULL,                       /* on_frame */
    Ps2Framebuffer,
    Ps2SetButton,
    Ps2SetAnalog,               /* the DualShock 2's left stick */
    NULL,                       /* set_touch: no touch screen */
    NULL,                       /* set_hotkey: the native adapters are the only reader */
    NULL,                       /* set_script_dir: no bundled PlayStation 2 reader set */
    NULL,                       /* reader_set: no bundled PlayStation 2 reader set */
    Ps2ReadAudio,
    Ps2SaveState,
    Ps2LoadState,
    Ps2Frames,
    Ps2LastError,
    NULL,                       /* set_direction: no direction layer on this console */
    NULL,                       /* write: no write path into the PlayStation 2's RAM yet */
    Ps2SetAnalogRight,          /* the DualShock 2's right stick */
    Ps2FrameRate,               /* 50 for a PAL disc, about 59.94 for NTSC */
    NULL,                       /* read_save_card: no save medium on this console */
    NULL,                       /* list_saves: no save folders on this console */
    NULL,                       /* utility_dialog: no firmware-drawn dialog on this console */
};

OgaCore oga_ps2_core(Ps2Core* ps2)
{
    OgaCore c;
    c.ops = &kPs2Ops;
    c.state = ps2;
    return c;
}

/* ------------------------------------------------------------------ resolver */

/* Lower-cased extension INCLUDING the dot, or empty. Mirrors systems.cpp's
 * NormalizeExt, but is deliberately independent: the registry answers "which
 * console is this", this answers "can we boot it", and folding them together
 * would mean a console with no core could not be named by the UI. */
static void ExtOf(const char* path, char* out, int out_size)
{
    out[0] = '\0';
    if (!path || out_size < 2) return;
    const char* dot = strrchr(path, '.');
    if (!dot || dot[1] == '\0') return;
    int n = 0;
    for (const char* p = dot; *p && *p != '/' && *p != '\\' && n < out_size - 1; p++, n++)
        out[n] = (char) tolower((unsigned char) *p);
    out[n] = '\0';
}

static bool ExtIs(const char* ext, const char* const* list)
{
    for (int i = 0; list[i]; i++) if (strcmp(ext, list[i]) == 0) return true;
    return false;
}

const OgaResolvedBackend* oga_resolve_backend(const char* rom_path)
{
    static const OgaResolvedBackend kNds = { "nds", false, false };
    static const OgaResolvedBackend kGba = { "gba", true,  false };
    static const OgaResolvedBackend kPsp = { "psp", false, true  };
    static const OgaResolvedBackend kNes = { "nes", false, false, true, false };
    static const OgaResolvedBackend kSnes = { "snes", false, false, false, true };
    static const OgaResolvedBackend kGenesis = { "genesis", false, false, false, false, true };
    static const OgaResolvedBackend kN64 = { "n64", false, false, false, false, false, true };
    static const OgaResolvedBackend kPs1 = { "ps1", false, false, false, false, false, false, true };
    static const OgaResolvedBackend kPs2 = { "ps2", false, false, false, false, false, false, false, true };

    static const char* const kGb[]  = { ".gba", ".gb", ".gbc", NULL };
    static const char* const kPspE[] = { ".iso", ".cso", ".pbp", ".elf", ".prx", ".ppdmp", NULL };
    /* A bare .nds/.dsi/.srl is ours; anything else is NOT the DS. This is the
     * rule that stops a .gba booting melonDS because "default to DS" was the
     * convenient choice. */
    static const char* const kNdsE[] = { ".nds", ".dsi", ".srl", NULL };
    /* Mesen's NES core. ⛔ .unf (UNIF) and .fds (Famicom Disk System) are NES-family formats the
     * core handles; they belong to this row and to no other. */
    static const char* const kNesE[] = { ".nes", ".fds", ".unf", NULL };
    /* Mesen's SNES core reads all four of these. ⛔ .gb/.gbc are ALSO in
     * SnesConsole::GetSupportedExtensions (the SGB/SGB2 cartridges), and they
     * belong to the Game Boy backend here: the kGb check runs first, which is
     * the ordering that keeps a .gb from being handed to the SNES. */
    static const char* const kSnesE[] = { ".sfc", ".smc", ".fig", ".swc", NULL };
    /* Genesis Plus GX. ⛔ .bin is claimed here ON PURPOSE: it is the raw-dump
     * extension half the Genesis library uses, the system registry claims it
     * for the Genesis ahead of the PlayStation for the same reason (see
     * systems.cpp), and the Genesis is the only .bin claimant with a backend.
     * A .bin that is not a Genesis ROM is refused in words by
     * genesis_load_rom's content check — never played on the wrong console. */
    static const char* const kGenesisE[] = { ".md", ".gen", ".smd", ".bin", NULL };
    /* Mupen64Plus-Next. The three byte orders a dump comes in; the core
     * identifies the order from the header, and n64_load_rom refuses a file
     * whose header is none of them. */
    static const char* const kN64E[] = { ".z64", ".n64", ".v64", NULL };
    /* PCSX ReARMed. By name, the extensions NO other row here claims: a cue
     * sheet (with its .bin tracks beside it), a CHD, a multi-disc .m3u list and
     * a CloneCD .ccd. A single-file .iso/.pbp/.bin is decided by its header
     * before any name check (see kSniffE below). */
    static const char* const kPs1E[] = { ".cue", ".chd", ".m3u", ".ccd", NULL };

    char ext[8];
    ExtOf(rom_path, ext, (int) sizeof(ext));
    if (ext[0] == '\0') return NULL;

    /* ⛔ CONTENT BEFORE NAME for the three shared names. A PlayStation disc
     * saved as .iso/.pbp (the PSP's by name) or .bin (the Genesis's) is read
     * for its header first; anything else with those names falls through to
     * the name rules below, exactly as before. */
    static const char* const kSniffE[] = { ".iso", ".pbp", ".bin", NULL };
#ifndef SABOTAGE_NO_PS1_SNIFF
    if (ExtIs(ext, kSniffE) && oga_file_is_ps1_disc(rom_path)) return &kPs1;
#endif
    /* The PS2 twin of the same rule, disjoint by the descriptor's size
     * line (a CD or a DVD, never both). A PS2 .iso therefore reaches the
     * PlayStation 2 instead of the PSP its name would suggest; one whose
     * header cannot be read keeps the name rule and is refused in words
     * by the PSP core, as before. */
    if (ExtIs(ext, kSniffE) && oga_file_is_ps2_disc(rom_path)) return &kPs2;

    if (ExtIs(ext, kGb))   return &kGba;
    if (ExtIs(ext, kPspE)) return &kPsp;
    if (ExtIs(ext, kNdsE)) return &kNds;
    if (ExtIs(ext, kNesE)) return &kNes;
    if (ExtIs(ext, kSnesE)) return &kSnes;
    if (ExtIs(ext, kGenesisE)) return &kGenesis;
    if (ExtIs(ext, kN64E)) return &kN64;
    if (ExtIs(ext, kPs1E)) return &kPs1;
    return NULL;
}
