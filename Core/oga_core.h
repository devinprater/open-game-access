/*
 * oga_core.h — the one backend interface every emulator core implements.
 *
 * WHY THIS EXISTS
 *
 * The app grew three emulator backends the way apps do: one at a time, each
 * bolted onto the entry points it needed. That produced Core/pokecore.cpp with
 * ~100 dispatch sites — `if (core->isGba) ... if (core->isPsp) ...` repeated in
 * poke_frame, poke_set_button, poke_framebuffer, poke_touch, poke_read_audio,
 * poke_save_state, poke_load_state, and a dozen more — plus two booleans
 * (isGba, isPsp) that every one of them had to agree about.
 *
 * The tell that this was already an interface trying to be born: Core/gba_core.h
 * and Core/psp_core.h independently converged on the SAME twenty-odd function
 * shapes — load, start, stop, frame, framebuffer, button, save/load state,
 * speech callback, last error. Nobody designed that; it is what a backend
 * obviously needs. This file writes it down once.
 *
 * ⛔ WHAT THIS IS NOT. It is not an emulator abstraction and it does not try to
 * be one. Every member below exists because TWO OR THREE REAL BACKENDS needed
 * it. There is no `vblank()`, no `set_region()`, no `get_cpu_state()` — add a
 * member only when a second backend actually implements it. A vtable with
 * speculative members is how a shell becomes a framework, and this project has
 * exactly the consoles it can boot.
 *
 * The DS backend additionally owns the adapter + Lua-script subsystem, which
 * the Game Boy and PSP backends do not have. That asymmetry is real and is
 * expressed honestly: the NDS ops populate `attach`, `on_frame`, `read` and
 * `tick`; the others leave those NULL and the core checks. Making a console
 * pretend to have an adapter layer it lacks would be worse than a null check.
 */
#ifndef OGA_CORE_H
#define OGA_CORE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Forward declarations: a backend is opaque to everything but its own file. */
typedef struct GbaCore GbaCore;
typedef struct PspCore PspCore;

struct OgaCore;

/*
 * One backend's implementation.
 *
 * `state` is whatever the backend needs — the core object itself, in practice.
 * Every function takes it because an ops table is a static const: there is one
 * of each per backend, shared by every live core, so it cannot carry per-core
 * data itself.
 *
 * A NULL member means "this console does not have that idea". The core treats
 * NULL as a refusal, never as a silent success: a caller that got `false` or 0
 * can tell the difference between "no" and "quietly did nothing".
 */
typedef struct OgaCoreOps {
    /* Short id for logs and diagnostics ("nds", "gba", "psp"). */
    const char* id;

    /* ---- lifecycle ---- */

    /* Boot the loaded ROM. The Game Boy backend starts the reader here; the DS
     * backend starts the console and the Lua script. */
    bool (*start)(void* state);
    void (*stop)(void* state);
    /* Run exactly one emulated frame. Returns false when the console stopped
     * itself. Does NOT increment the core's frame counter or run the
     * per-frame adapter hook — the core does both, once, for every backend. */
    bool (*frame)(void* state);
    /* Per-frame bookkeeping after the frame counter has advanced. The DS uses
     * it to flush its save once a second; leave NULL when there is nothing to
     * do. `frame_index` is the count AFTER the frame that just ran. */
    void (*tick)(void* state, uint64_t frame_index);

    /* ---- memory reads (the adapter Host path) ----
     *
     * Reads a scalar out of the console's address space. Returns false when the
     * address is not readable — an adapter must be able to tell "0" from
     * "outside the map", or it will narrate garbage. */
    bool (*read)(void* state, uint32_t addr, int width, uint32_t* out);

    /* ---- game adapters ----
     *
     * Only the DS backend implements these. `attach` is called once, lazily,
     * the first time an adapter is asked for anything: an adapter's reads are
     * only meaningful after the game has allocated its own structures, which
     * happens some way into boot. */
    void (*attach)(void* state);
    void (*on_frame)(void* state);

    /* ---- video ----
     *
     * Fills the core's staging buffer and reports its size. `screen` selects
     * the DS's top or bottom panel and is ignored by one-screen consoles.
     * `pixels` points INTO THE BACKEND's own framebuffer; the core copies it,
     * because the backend's pointer is only valid until the next frame. */
    bool (*framebuffer)(void* state, int screen, int* width, int* height,
                        const uint8_t** pixels);

    /* ---- input ----
     *
     * Pad indices are the app's shared numbering (POKE_BTN_*), NOT the
     * backend's: the backend translates. That is what lets the UI send the same
     * numbers for every console and only change the labels. */
    void (*set_button)(void* state, int pad_button, bool down);
    void (*set_analog)(void* state, float x, float y);
    /* Touch. NULL = this console has no touch screen. */
    void (*set_touch)(void* state, int x, int y, bool down);
    /* Script hotkey letters. NULL = no hotkey layer (the native adapters are
     * the only reader there, so a dead key would be worse than none). */
    void (*set_hotkey)(void* state, const char* key, bool down);

    /* Point the backend at the Lua reader set that loads its own files. The
     * Game Boy backend has one (its reader is ~174 files loaded with loadfile)
     * and so does the NES; the DS reader is a single concatenated script
     * string, so it takes its script some other way.
     * NULL = this backend has no external reader set. */
    void (*set_script_dir)(void* state, const char* dir);

    /* WHICH bundled reader set the LOADED ROM needs, as a name the caller
     * resolves to a directory ("Zelda1Access"), or "" when this build has none
     * for this game. NULL = this backend has no bundled sets at all.
     *
     * ⛔ "" IS THE ANSWER FOR AN UNKNOWN GAME, AND IT MUST STAY THAT WAY. A
     * reader attached to the wrong cartridge narrates confident nonsense to a
     * blind player, which this project treats as worse than silence. The
     * backend decides by the ROM's own content, not by its filename. */
    const char* (*reader_set)(void* state);

    /* ---- audio ----
     *
     * Interleaved stereo s16 at the app's sample rate. Returns frames written.
     * NULL = no audio path from this console yet. */
    int (*read_audio)(void* state, int16_t* out, int max_frames);

    /* ---- savestates ---- */
    bool (*save_state)(void* state, const char* path);
    bool (*load_state)(void* state, const char* path);

    /* ---- diagnostics ---- */
    unsigned long long (*frames_completed)(void* state);
    const char* (*last_error)(void* state);

    /* ---- adapter directions (auto walk, docs/design/auto-walk.md) ----
     *
     * TRAILING member: every backend's table value-initializes it to
     * NULL, and NULL is the refusal the design wants — a console with
     * no direction layer cannot be walked, and pokecore wires the
     * adapter Host's set_direction only when this member exists.
     * `dir` is the shared direction numbering (0 up, 1 down, 2 left,
     * 3 right), NOT the backend's pad numbering: the backend
     * translates, exactly as set_button does. The backend owns the
     * lease (frame-counted expiry) and player arbitration; see
     * snes_core.h for the reference implementation. */
    void (*set_direction)(void* state, int dir, bool down);

    /* ---- memory writes (the in-game debug channel's `poke`) ----
     *
     * TRAILING member, NULL by default, and NULL is the honest answer for
     * most consoles: the NES is read-only by contract (mesen_core.h) and
     * the Game Boy and Genesis have no write path here. It exists because
     * three backends already had one (the DS's flat RAM domains, PPSSPP's
     * psp_debug_write, MesenCE's snes_write) and the debug channel
     * (Core/debug_channel.h) is their one caller.
     *
     * ⛔ NOT AN ADAPTER VERB. Adapters read the game and press its real
     * buttons; they never write RAM. pokecore wires this only into the
     * debug channel's host, never into oga::Host. */
    bool (*write)(void* state, uint32_t addr, int width, uint32_t value);

    /* ---- the second stick and the game's own frame rate ----
     *
     * TRAILING members, NULL by default. set_analog_right is the right stick
     * (set_analog's convention: -1..1, +y down); only a pad with two sticks
     * answers it. frame_rate is the LOADED game's rate in frames per second,
     * for consoles whose rate depends on the disc (a PAL PlayStation game
     * runs at 50); NULL, or a return of 0, leaves the app's console default. */
    void (*set_analog_right)(void* state, float x, float y);
    double (*frame_rate)(void* state);

    /* ---- the save medium, for adapters that narrate save slots ----
     *
     * TRAILING member, NULL by default. Copies up to `cap` bytes of the
     * console's persistent save medium into `buf` (the PlayStation's slot-1
     * memory card, a raw 128 KiB image) and returns the byte count, or 0 when
     * the console has no card. Read-only: an adapter must never mutate a
     * player's card, so there is deliberately no write verb here. */
    uint32_t (*read_save_card)(void* state, uint8_t* buf, uint32_t cap);

    /* ---- the save folders, for adapters that narrate save screens ----
     *
     * TRAILING member, NULL by default. Writes the names of the console's
     * save folders (the PSP's PSP/SAVEDATA folders), each ending in '\n',
     * then a NUL, and returns the bytes before the NUL; 0 when there are
     * none. Read-only, like read_save_card. */
    uint32_t (*list_saves)(void* state, char* buf, uint32_t cap);

    /* ---- the emulator's own utility dialog, for adapters that narrate
     * firmware-drawn screens ----
     *
     * TRAILING member, NULL by default. True while the backend's utility layer
     * reports one of its own dialogs on screen (the PSP's savedata lists, a
     * system message box, the system keyboard). Read-only; NULL = this console
     * has no such notion. The Dissidia 012 Save list raised after an autosave
     * has no guest-RAM witness, so its adapter gates the reader on this. */
    bool (*utility_dialog)(void* state);
} OgaCoreOps;

/* A live backend: which ops, and the state they act on. */
typedef struct OgaCore {
    const OgaCoreOps* ops;
    void* state;
} OgaCore;

/* ------------------------------------------------------------------ backends
 *
 * These build an OgaCore around an already-created backend. They live in
 * Core/oga_core.cpp. The DS backend cannot be built here — its ops need the
 * private PokeCore type, so Core/pokecore.cpp owns them.
 */

OgaCore oga_gba_core(GbaCore* gba);
/* NesCore is opaque here on purpose: oga_core.h must not pull in Mesen. */
typedef struct NesCore NesCore;
OgaCore oga_nes_core(NesCore* nes);
/* The SNES is the same story: opaque here, Mesen inside snes_core.cpp. */
typedef struct SnesCore SnesCore;
OgaCore oga_snes_core(SnesCore* snes);
/* The Genesis is the same story again: opaque here, Genesis Plus GX inside
 * genesis_core.cpp. */
typedef struct GenesisCore GenesisCore;
OgaCore oga_genesis_core(GenesisCore* genesis);
/* The Nintendo 64: opaque here, Mupen64Plus-Next inside n64_core.cpp. */
typedef struct N64Core N64Core;
OgaCore oga_n64_core(N64Core* n64);
/* The PlayStation: opaque here, PCSX ReARMed inside ps1_core.cpp. */
typedef struct Ps1Core Ps1Core;
OgaCore oga_ps1_core(Ps1Core* ps1);
/* The PlayStation 2: opaque here, a dlopen()ed libretro core (Play! or
 * ARMSX2) inside ps2_core.cpp. */
typedef struct Ps2Core Ps2Core;
OgaCore oga_ps2_core(Ps2Core* ps2);
OgaCore oga_psp_core(PspCore* psp);

/* Which backend runs a file, by extension — or NULL when this build has none.
 *
 * ⛔ THIS IS THE ONE PLACE THAT DECIDES "which emulator runs this ROM". It used
 * to be decided twice: once by the extension checks in pokecore.cpp and once by
 * the UI's own switch, which is how a .gba came to be offered to melonDS.
 * Adding a console is now a case here plus an ops table. */
typedef struct OgaResolvedBackend {
    const char* id;              /* "nds", "gba", "psp" */
    bool gba_hint;               /* the file should reach the Game Boy backend */
    bool psp_hint;
    bool nes_hint;               /* the file should reach the Mesen NES backend */
    /* Trailing on purpose: the three initializers above keep compiling, and the
     * resolver stays the one place that decides "which emulator runs this ROM". */
    bool snes_hint;              /* the file should reach the Mesen SNES backend */
    /* Trailing again, for the same reason: existing initializers keep
     * compiling, and the resolver stays the one decision point. */
    bool genesis_hint;           /* the file should reach the Genesis Plus GX backend */
    /* Trailing, as above. */
    bool n64_hint;               /* the file should reach the Mupen64Plus-Next backend */
    /* Trailing again: the earlier initializers keep compiling. */
    bool ps1_hint;               /* the file should reach the PCSX ReARMed backend */
    /* Trailing again: the earlier initializers keep compiling. */
    bool ps2_hint;               /* the file should reach the PlayStation 2 backend */
} OgaResolvedBackend;

/* Resolves a ROM path to a backend id, or NULL when unsupported.
 * `.iso`/`.pbp`/`.bin` are ambiguous by nature (PSP, PlayStation and Genesis
 * share them), so for those three the file's header is read first: a
 * PlayStation disc goes to the PlayStation (oga_file_is_ps1_disc, in
 * systems.cpp), and a DVD-sized one to the PlayStation 2
 * (oga_file_is_ps2_disc). Anything else keeps its name rule: .iso/.pbp the
 * PSP, .bin the Genesis, each confirmed by that core's own check. The
 * PlayStation also gets the extensions only it uses (.cue, .chd, .m3u,
 * .ccd); a .chd whose header marks it a PS2 disc goes to the PlayStation 2
 * instead (a CHD carries no readable header here, so .chd keeps its PS1
 * name rule and the PS2 session routes its own CHDs). */
const OgaResolvedBackend* oga_resolve_backend(const char* rom_path);

#ifdef __cplusplus
}
#endif

#endif /* OGA_CORE_H */
