/* psp_core.h — C ABI for the PlayStation Portable core (PPSSPP) on iOS.
 *
 * Mirrors gba_core.h / pokecore.h's shape deliberately: the Swift side already
 * knows how to drive a core with this contract (create/load/start/frame/
 * speech/buttons), so the PSP core speaks the same language and GameSession
 * only branches on ROM kind. There is no Lua reader for PSP — the native
 * game adapters (Dissidia, ...) read through the Host in pokecore.cpp, which
 * routes PSP addresses to psp_debug_read here.
 *
 * Runtime configuration (fixed, not negotiable without re-proving):
 *   CPU = IR interpreter on iOS (no JIT: iOS has no MAP_JIT under a free
 *     sideload, same reason the DS core runs its interpreter). Android
 *     arm64 runs PPSSPP's IR JIT instead -- see psp_core.cpp.
 *   GPU = software rasterizer, read back on CPU (no GL context on iOS here).
 */
#ifndef PSP_CORE_H
#define PSP_CORE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* PSP button ids: indices into this core's own table below. pokecore.cpp's
 * PSP branch translates the app's pad indices to these (X/Y have no PSP
 * equivalent and are ignored, like on GBA). */
#define PSP_BTN_SELECT   0
#define PSP_BTN_START    1
#define PSP_BTN_UP       2
#define PSP_BTN_RIGHT    3
#define PSP_BTN_DOWN     4
#define PSP_BTN_LEFT     5
#define PSP_BTN_TRIANGLE 6
#define PSP_BTN_CIRCLE   7
#define PSP_BTN_CROSS    8
#define PSP_BTN_SQUARE   9
#define PSP_BTN_L        10
#define PSP_BTN_R        11
#define PSP_BTN_COUNT    12

/* PSP screen dimensions. */
#define PSP_FB_W 480
#define PSP_FB_H 272

typedef void (*PspSpeechCallback)(const char *utf8_text, bool interrupt, void *userdata);
typedef void (*PspLogCallback)(const char *utf8_text, void *userdata);

typedef struct PspCore PspCore;

PspCore *psp_create(void);
void psp_destroy(PspCore *core);

void psp_set_speech_callback(PspCore *core, PspSpeechCallback cb, void *userdata);
void psp_set_log_callback(PspCore *core, PspLogCallback cb, void *userdata);

/* Load a .iso/.cso/.pbp/.elf PSP game. On success writes the NUL-terminated
 * game ID (e.g. ULUS10437, from PARAM.SFO) into code_out. save_path is the
 * memstick root this core gets (savedata lives under PSP/SAVEDATA below it).
 */
/* Asset root override. The app calls this with its bundled ppsspp-assets
 * directory (see scripts/ppsspp-stage-assets.sh) before loading; without it
 * the core falls back to $PPSSPP_ASSETS, then ./ppsspp-assets. Must outlive
 * the core or until replaced.
 */
void psp_set_asset_dir(PspCore *core, const char *asset_dir);

bool psp_load_rom(PspCore *core, const char *rom_path, const char *save_path,
                  char code_out[16]);

/* Drain mixer output at the app's 32768 Hz (interleaved stereo s16).
 * Returns frames written; 0 when dry. Mirrors poke_read_audio's contract. */
int psp_read_audio(PspCore *core, int16_t *out, int max_frames);

bool psp_start(PspCore *core);
void psp_stop(PspCore *core);
bool psp_running(PspCore *core);

/* One emulated frame: latch buttons, run to the next vblank, pump callbacks. */
bool psp_frame(PspCore *core);

/* Video. Pixels are RGBA8888, valid until the next frame. */
bool psp_framebuffer(PspCore *core, int *width, int *height);
const uint8_t *psp_framebuffer_ptr(PspCore *core);

void psp_set_button(PspCore *core, int psp_button, bool down);
void psp_set_analog(PspCore *core, float x, float y);

/* Whole-core states (PPSSPP savestates), same contract as poke_save_state. */
bool psp_save_state(PspCore *core, const char *path);
bool psp_load_state(PspCore *core, const char *path);

/* The memory stick's save folders: the names of the folders under
 * PSP/SAVEDATA (one "ULUS10566GameData00" per game save), each ending in
 * '\n', the whole ending in a NUL. Returns the bytes written before the
 * NUL, 0 when there are none. Read-only; for adapters that narrate the
 * firmware's save screens, whose contents never reach guest memory. */
uint32_t psp_list_saves(PspCore *core, char *buf, uint32_t cap);

/* True while PPSSPP's utility layer reports one of its own dialogs active
 * (the savedata Save/Load/Delete lists, a system message box, the system
 * keyboard). The dialog's type is PPSSPP's own file-static state; this is its
 * exported currentDialogActive flag, so an adapter pairs it with the game's
 * request block to tell which screen is up. False before boot. */
bool psp_utility_dialog_active(PspCore *core);

unsigned long long psp_frames_completed(PspCore *core);
const char *psp_last_error(PspCore *core);

/* The session's CPU core mode in plain terms ("JIT (Arm64 IR)",
 * "IR interpreter (JIT not engaged)", ...), composed at boot from the
 * backend object PPSSPP created -- see psp_load_rom. The app logs it at
 * every session start so a session's speed is never a matter of faith.
 * "not booted" before a successful psp_load_rom. */
const char *psp_core_mode(PspCore *core);

/* Raw PSP memory read (user RAM 0x08000000..0x0A000000 and friends) for the
 * adapter Host path and binding verification. */
uint32_t psp_debug_read(PspCore *core, uint32_t addr, int width);

/* Raw PSP memory write for test cheats (e.g. zeroing foe HP to skip a
 * fight the bot cannot win). Same guards as the read; no-op on bad input. */
void psp_debug_write(PspCore *core, uint32_t addr, uint32_t value, int width);

/* Host-trace MemChecks (scripts/psp-memtrace only, never on device).
 * psp_watch_read plants a read watch on [start, end); psp_watch_poll copies
 * out its cumulative hit count plus the most recent (pc, addr, size). Poll
 * once per frame and diff: a new pc is an instruction that read the watched
 * bytes that frame. Requires the classic interpreter (see above). */
void psp_set_classic_interpreter(PspCore *core);
/* Drop every (skip)th frame's drawing. 0 = draw all; 1 = every other frame.
 * The emulated CPU still runs every frame, so game time and input are unchanged;
 * only the picture is thinned. For a screen-reader player that is free speed. */
void psp_set_frame_skip(PspCore *core, int skip);
void psp_watch_read(PspCore *core, uint32_t start, uint32_t end);
/* Write-side companions: MEMCHECK_WRITE, optionally ONCHANGE so only
 * value-changing stores fire. Poll with psp_watch_poll on the same range. */
void psp_watch_write(PspCore *core, uint32_t start, uint32_t end);
void psp_watch_write_onchange(PspCore *core, uint32_t start, uint32_t end);
/* LOG variants: every hit prints a CHK line (addr + PC) to the core log,
 * because MemCheck::Apply never fills lastPC/lastAddr for poll. */
void psp_watch_write_log(PspCore *core, uint32_t start, uint32_t end);
void psp_watch_write_onchange_log(PspCore *core, uint32_t start, uint32_t end);
void psp_watch_write_pause(PspCore *core, uint32_t start, uint32_t end);
void psp_watch_write_onchange_pause(PspCore *core, uint32_t start, uint32_t end);
/* Drain the memory-hit snapshot ring filled by the breakpoint-hit shim. */
int psp_memwatch_poll(PspCore *core, uint32_t index, uint32_t *pc_out,
                      uint32_t *addr_out, int *size_out, int *write_out,
                      uint32_t regs_out[32], uint32_t *hits_out);
/* Same, but each hit also emits a log line with (pc, addr, size) through the
 * core log callback path. Use sparingly on hot ranges: every watched read
 * prints. */
void psp_watch_read_log(PspCore *core, uint32_t start, uint32_t end);
int psp_watch_poll(PspCore *core, uint32_t start, uint32_t end,
                   uint32_t *hits_out, uint32_t *pc_out,
                   uint32_t *addr_out, int *size_out);

/* Host-trace exec breakpoints (scripts only, never on device).
 * psp_break_set plants a pausing exec breakpoint at addr; each hit snapshots
 * the GPR file in the glue (see the WebSocketNotifyBreakpointHit shim in
 * psp_core.cpp). psp_break_poll copies out the snapshot for absolute hit
 * index (0-based) and the total hit count; it returns 0 when that hit has
 * not happened yet or has already fallen out of the snapshot ring. The CPU
 * stays paused after a hit until psp_break_resume. */
void psp_break_set(PspCore *core, uint32_t addr);
int psp_break_poll(PspCore *core, uint32_t index, uint32_t *pc_out,
                   uint32_t regs_out[32], uint32_t *hits_out);
void psp_break_resume(PspCore *core);

#ifdef __cplusplus
}
#endif

#endif /* PSP_CORE_H */
