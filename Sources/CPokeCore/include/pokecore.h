/*
 * pokecore.h — C ABI between the SwiftUI app and the emulator core.
 *
 * The core itself is melonDS (with the Lua accessibility layer) compiled as a
 * static library; nothing else in the app includes C++ headers. Every entry
 * point here is called from Swift.
 */
#ifndef POKECORE_H
#define POKECORE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* DS button ids — order matches melonDS's own key order. Macros rather than an
 * enum: Swift imports these as plain Int32 constants with no prefix stripping,
 * which is exactly what the button table wants. */
#define POKE_BTN_A      0
#define POKE_BTN_B      1
#define POKE_BTN_SELECT 2
#define POKE_BTN_START  3
#define POKE_BTN_RIGHT  4
#define POKE_BTN_LEFT   5
#define POKE_BTN_UP     6
#define POKE_BTN_DOWN   7
#define POKE_BTN_R      8
#define POKE_BTN_L      9
#define POKE_BTN_X      10
#define POKE_BTN_Y      11
#define POKE_BTN_COUNT  12
/* Extended slots past the shared twelve, for the pads that have them (today
 * the PlayStation's L2, R2 and stick clicks). poke_set_button and
 * poke_tap_button pass them to the backend unchanged; a backend whose pad has
 * no such button ignores them, as every set_button already does for an id past
 * its own table. They are NOT counted in POKE_BTN_COUNT, which sizes the
 * player-held bitmask the shared twelve feed. */
#define POKE_BTN_L2     12
#define POKE_BTN_R2     13
#define POKE_BTN_L3     14
#define POKE_BTN_R3     15
#define POKE_BTN_EXT_COUNT 16
/* The first two slots again, on the Nintendo 64, whose pad has fourteen
 * inputs: C-up (no shared slot before — Pokémon Stadium picks moves with the C
 * buttons) and the N64's own L shoulder. Core/oga_core.cpp's kN64Button maps them. */
#define POKE_BTN_N64_C_UP 12
#define POKE_BTN_N64_L    13

#define POKE_SCREEN_TOP    0
#define POKE_SCREEN_BOTTOM 1

/* The accessibility script speaks through this. `interrupt` false = queue. */
typedef void (*PokeSpeechCallback)(const char *utf8_text, bool interrupt, void *userdata);
/* Same contract, plus the announcement-queue utterance id to hand back to
 * poke_announce_done (0 = the line is not from the queue; report nothing). */
typedef void (*PokeSpeechIdCallback)(const char *utf8_text, bool interrupt,
                                     uint32_t utterance_id, void *userdata);
typedef void (*PokeLogCallback)(const char *utf8_text, void *userdata);
/* Positional sound cue from the reader's own sounds/ tree.
 *
 * The reader calls audio.play(path, flags, pan, volume) 42 times to convey
 * DIRECTION with sound (pan -100..100, negative = left; volume 0..100). A host
 * that cannot play these is losing real information, not decoration.
 *
 * `path` is the reader's own relative path -- it joins `scriptpath` itself, so it
 * arrives as e.g. "sounds\gba\s_grass.wav" with the reader's separators intact.
 * The host resolves it against the reader directory it already knows, and is free
 * to ignore cues entirely by leaving this callback unset.
 */
typedef void (*PokeSoundCallback)(const char *path, int pan, int volume, void *userdata);

typedef struct PokeCore PokeCore;

PokeCore *poke_create(void);
void poke_destroy(PokeCore *core);

void poke_set_speech_callback(PokeCore *core, PokeSpeechCallback cb, void *userdata);
/* When set, every line goes here instead of the plain speech callback. */
void poke_set_speech_id_callback(PokeCore *core, PokeSpeechIdCallback cb, void *userdata);
void poke_set_log_callback(PokeCore *core, PokeLogCallback cb, void *userdata);
/* Sound cues from the reader's audio.play. Optional: with no callback the cues are
 * recorded by the Lua stub and never heard -- the previous behaviour, not an error. */
void poke_set_sound_callback(PokeCore *core, PokeSoundCallback cb, void *userdata);

/* `script` is the compat shim and main.lua concatenated, in that order. */
bool poke_load_rom(PokeCore *core, const char *rom_path, const char *save_path);

/* Optional real BIOS + firmware dumps. Any may be NULL, in which case melonDS's
 * built-in FreeBIOS / generated firmware is used for that piece — but note the
 * generated firmware is NOT bootable, which forces direct boot and skips the
 * firmware/menu handshake a game's boot code may wait on. Call before
 * poke_load_rom. Sizes must be bios9 4096, bios7 16384, firmware >= 131072. */
void poke_set_firmware(PokeCore *core, const char *bios9_path,
                       const char *bios7_path, const char *firmware_path);

/* True when a real, bootable firmware image was installed. */
bool poke_has_firmware(PokeCore *core);
void poke_set_script(PokeCore *core, const char *script);
/* Directory holding the Game Boy Lua reader set (oga_bootstrap.lua + tree).
 * Game Boy ROMs only: call after poke_load_rom, before poke_start. NDS ROMs
 * use poke_set_script instead. */
void poke_set_script_dir(PokeCore *core, const char *dir);

/* WHICH BUNDLED READER SET the loaded ROM needs, as a name the caller resolves to a
 * directory under the app's staged readers (e.g. "Zelda1Access"), or "" when no
 * bundled reader covers this game.
 *
 * ⛔ "" IS A REAL ANSWER, NOT A FAILURE. An unknown dump, a translation patch or a
 * game nobody has written a reader for all give "". The caller must then start the
 * console with NO reader rather than attaching someone else's: a reader narrating
 * the wrong cartridge is the one outcome this project treats as worse than silence.
 *
 * Call AFTER poke_load_rom (the identity is a property of the cartridge) and BEFORE
 * poke_start, which is what loads the reader. */
const char *poke_reader_set(PokeCore *core);
// PSP runtime assets inside the app bundle; set before loading a PSP ROM.
void poke_set_psp_asset_dir(PokeCore *core, const char *asset_dir);
/* One-line description of the PSP CPU backend ("ir-jit", "ir-interpreter",
 * "interpreter", or "not booted") from psp_core_mode. */
const char *poke_psp_core_mode(PokeCore *core);

/* The PlayStation 2's core-library folder and BIOS staging folder, read at
 * load time (see Core/pokecore.cpp). */
void poke_set_ps2_core_dir(PokeCore *core, const char *dir);
void poke_set_ps2_system_dir(PokeCore *core, const char *dir);
/* The host process's JavaVM for the PlayStation 2 wrapper (see
 * Core/ps2_core.h): the app's JNI layer sets it before a load; hosts
 * without a JVM never call it. An opaque pointer — no JNI types here. */
void poke_set_ps2_java_vm(PokeCore *core, void *java_vm);
bool poke_start(PokeCore *core);
void poke_stop(PokeCore *core);
/* Write the battery save to its file NOW. The core flushes on its own
 * once a second while running; a host shutting the core down must call
 * this first, or a save made in the final second is lost — neither
 * poke_stop nor poke_destroy flushes. */
void poke_flush_save(PokeCore *core);
bool poke_running(PokeCore *core);
/* Non-zero once the emulated console stopped itself; see Platform::StopReason. */
int poke_stop_reason(PokeCore *core);

/* One emulated frame. Returns false once the core has stopped. Main thread. */
bool poke_frame(PokeCore *core);
bool poke_framebuffer(PokeCore *core, int screen, int *width, int *height);
/* Pointer to the current frame's RGBA8888 pixels, valid until the next frame. */
const uint8_t *poke_framebuffer_ptr(PokeCore *core, int screen);

/* Input. Buttons/touch are read by the core at the start of each frame. */
void poke_set_button(PokeCore *core, int ds_button, bool down);

/* Press a button for a number of EMULATED FRAMES, then release it.
 *
 * ⛔ A PRESS MUST SPAN EMULATED FRAMES, NOT WALL-CLOCK TIME. The VoiceOver tap path used to
 * schedule its release 0.12 s later, and frames come from a CADisplayLink that iOS throttles when
 * the phone is warm or in Low Power Mode. On a slow frame the press AND the release both landed
 * between two frames, the console sampled the pad with the button already up, and the press never
 * existed -- reported as "START does nothing" in Pokemon Crystal, and not reproducible on a host
 * that runs frames back to back.
 *
 * `frames` must be at least 2: the console samples input once per emulated frame, so a hold that
 * spans fewer than two frames can be missed. The release happens inside poke_frame, so it is
 * counted in frames whatever the frame rate is doing. Re-tapping the same button extends the hold
 * rather than latching a second release. */
void poke_tap_button(PokeCore *core, int ds_button, int frames);
/* The (left) analog stick, each axis -1..1, +x right, +y down. No-op on a
 * core with no stick. */
void poke_set_analog(PokeCore *core, float x, float y);
/* The right analog stick, same convention. No-op on a core with one stick or
 * none (today only the PlayStation's DualShock has a second). */
void poke_set_analog_right(PokeCore *core, float x, float y);
/* The loaded game's own frame rate in frames per second (59.94 for an NTSC
 * PlayStation disc, about 50 for a PAL one), or 0 when the backend does not
 * report one and the caller should keep its own console default. */
double poke_frame_rate(PokeCore *core);
void poke_touch(PokeCore *core, int x, int y, bool down);
/* Hotkeys are the letters main.lua listens for: J K L I O P C E N B R U. */
void poke_set_hotkey(PokeCore *core, const char *key, bool down);

/* Audio: interleaved stereo s16. Returns frames written. */
int poke_read_audio(PokeCore *core, int16_t *out, int max_frames);
void poke_set_audio_enabled(PokeCore *core, bool enabled);
/* Counts render blocks that could not be filled by the core (starvation).
 * Safe to call from the audio thread; read from the main thread for a report. */
void poke_note_audio_underrun(int empty);
uint64_t poke_audio_underrun_count(void);
uint64_t poke_audio_empty_count(void);
/* PSP drawing skip: 0 = every frame, 1 = every other frame. The emulated CPU
 * still runs every frame; only drawing is thinned. Returns false for backends
 * that do not draw through PPSSPP's frame skipper. */
bool poke_set_frame_skip(PokeCore *core, int skip);

/* Savestates (whole-core, as melonDS does). */
bool poke_save_state(PokeCore *core, const char *path);
bool poke_load_state(PokeCore *core, const char *path);

/* Last error text, for the UI to speak instead of failing silently. */
const char *poke_last_error(PokeCore *core);

/* Native game adapters (Fire Emblem: Shadow Dragon today).
 *
 * Two layers exist and they are independent: the bundled Lua script is the
 * Pokémon reader, and an adapter is a native reader for a game the script does
 * not know. A ROM gets whichever applies — the code's game code decides.
 *
 * ⛔ A ROM WITH NO ADAPTER IS THE NORMAL CASE, NOT A FAILURE. poke_adapter_id
 * returns NULL for every game nobody has written a reader for, and the caller
 * must treat that as "use the script" rather than as an error. */

/* The adapter selected for the loaded ROM, or NULL. Its own id string, e.g.
 * "fe11". Stable for the lifetime of the loaded ROM. */
const char *poke_adapter_id(PokeCore *core);

/* WHICH BACKEND IS RUNNING THE ROM ("nds", "gba", "psp", "nes", "snes"), or ""
 * before a load. This is the console, not the reader: poke_adapter_id answers
 * the reader and is null when a game has none, which is the normal case. */
const char *poke_backend_id(PokeCore *core);

/* THE IN-GAME DEBUG CHANNEL (docs/design/debug-channel.md, Core/debug_channel.h).
 *
 * A file-driven workbench for reverse engineering a game while it runs: drop a
 * cmd.txt into the folder below (peek, poke, watch, pad, wait, count, trace…)
 * and the replies land in replies.log in the same folder, and in the log
 * callback with a "DBG " prefix. The file is read and deleted about four times
 * a second. A core with no folder set reads no file, and an empty folder costs
 * one failed open per poll.
 *
 * The folder may be set before or after a load and survives a reload. Pass
 * NULL or "" to turn the file off. */
void poke_debug_set_dir(PokeCore *core, const char *dir);
/* The same commands without the file, e.g. from a typed console. Runs on the
 * next frame; replies come back the same way. Thread-safe. */
void poke_debug_command(PokeCore *core, const char *text);

/* Human-readable name of the selected adapter, for the UI to speak. NULL when
 * there is none. */
const char *poke_adapter_name(PokeCore *core);

/* THE GAME LIBRARY: the adapters a player can choose from before loading a
 * ROM, in registry order. Console-only placeholder rows (NES, N64) are
 * excluded: their notes say there is no game reader yet, so listing them as
 * games would be a promise the app cannot keep.
 *
 * Every string is static storage owned by the adapter and stays valid for the
 * life of the process. An out-of-range index returns NULL (or 0 for the count);
 * callers must not cache these pointers across a rebuild. */
int poke_adapter_library_count(void);
const char *poke_adapter_library_id(int index);
const char *poke_adapter_library_name(int index);
const char *poke_adapter_library_code(int index);
const char *poke_adapter_library_coverage(int index);
const char *poke_adapter_library_notes(int index);
/* "nds", "gb", "psp", "snes", "nes", "n64", or "" — the console that picks the
 * file types the game page's picker offers. */
const char *poke_adapter_library_console(int index);

/* The loaded ROM's four-letter game code from header offset 0x0C, e.g. "IRBO"
 * or "YFEE". Empty string when no ROM is loaded. This is what decides BOTH the
 * adapter AND whether the bundled Lua script knows the game, so the UI reads
 * it to hide the script's buttons for games the script cannot narrate. */
const char *poke_game_code(PokeCore *core);

/* True when the selected adapter has usable game state RIGHT NOW.
 *
 * This is the gate the UI asks before offering adapter commands: a map may not
 * have loaded yet, in which case the adapter has nothing truthful to say and must
 * stay silent rather than narrate uninitialised memory. False when no adapter. */
bool poke_adapter_ready(PokeCore *core);

/* Run one accessibility command on the selected adapter. It speaks through the
 * core's speech callback. Returns false when there is no adapter or it is not
 * ready, so the UI can say so instead of appearing broken.
 *
 * `cmd` values match oga::Command in Core/adapter.h:
 *   0 WhereAmI, 1 NextAlly, 2 PrevAlly, 3 NextEnemy, 4 PrevEnemy,
 *   5 NextUnactedAlly, 6 DumpState ...
 *
 * ⛔ APPEND-ONLY: Status (40), Guide (41) and Objective (42) were added after the
 * spoken-history commands. Guide cycles the adapter's named landmarks and speaks
 * a compass bearing and rough screen distance; Objective names the current story
 * goal from the game's own progress bytes. Neither is a walking route.
 *
 * Two of them are CORE-INTERNAL and need no adapter: StopSpeech (37) and the spoken-
 * history walk RepeatNewest (38) / RepeatOlder (39). They work on any game, including the
 * Lua script and a game with no adapter, because the history lives in the announcement
 * queue rather than in a game reader. */
bool poke_command(PokeCore *core, int cmd);

/* The DS button id for an adapter command, so the UI can label a button with the
same control the game itself uses. -1 when the command has no game button. */
int poke_command_button(PokeCore *core, int cmd);

/* Per-frame battle snapshot for the host cue synth (docs/design/cue-synth.md).
 *
 * 0 = nothing to cue (no adapter, no cue data, not attached yet, or no battle)
 * 1 = in battle, no lock
 * 2 = in battle, locked on the ENEMY
 * 3 = in battle, locked on the EX CORE
 *
 * `*dist` receives the distance to the locked target, or 0 when not locked.
 *
 * ⛔ 0 IS THE FAIL-CLOSED VALUE: a host that gets it stays silent rather than beeping at
 * nothing. This never attaches the adapter and never speaks — it is safe to call at frame
 * rate, and the cue begins once the first command has attached the reader. */
int poke_cue_snapshot(PokeCore *core, float *dist);

/* The FIELD-MODE cue: the same snapshot, plus the two things a free-flight mode needs and a
 * lock-on mode does not -- what the cue points AT, and WHICH WAY to turn to reach it.
 *
 * WHY A SECOND ENTRY POINT RATHER THAN MORE OUT-PARAMS ON THE FIRST: poke_cue_snapshot's
 * signature is the shared ABI for every adapter and every host. Adding out-params to it
 * changes the contract for callers that have nothing to do with field mode; a new call
 * leaves the existing one exactly as it was, and a host that never asks for a bearing never
 * pays for one.
 *
 * Returns 0 = nothing to cue (stay silent), the same fail-closed value as poke_cue_snapshot.
 * Otherwise:
 *   *kind         what the cue points at: 1 = enemy, 2 = city, 3 = ally
 *   *bearing_deg  0..360, CLOCKWISE FROM THE DIRECTION THE PLAYER IS MOVING.
 *                 0 = straight ahead, 90 = to the right, 180 = behind.
 *   *heading_live false when that direction came from the last time the player moved and
 *                 may no longer be where they are facing. The host must not steer by a
 *                 stale heading; it should soften the cue or say so.
 *   *dist         distance to the target, world units.
 *   *elevation    target altitude relative to the player: -1 = below, 0 = level,
 *                 +1 = above. Trailing out-param so the field signature stays one
 *                 function; callers that do not care may pass NULL.
 */
int poke_cue_snapshot_field(PokeCore *core, int *kind, float *bearing_deg, float *dist,
                            int *heading_live, int *elevation);

/* One-shot health-cue events for the sound-first beep family
 * (docs/design/cue-synth.md, "One-shot event fields"): the per-frame
 * counterpart to poke_cue_snapshot's continuous beacon. SEPARATE from
 * poke_cue_snapshot for the same reason the field call is: the beacon
 * signature is the shared ABI for every adapter and host, and adapters
 * without hit events have nothing to add to it.
 *
 * Returns a bitmask of one-shot events raised since the last frame —
 * the adapter clears them as the frame's snapshot is taken, so each
 * event sounds exactly once; call once per frame after the frame step.
 * All three poke_cue_* calls share that one snapshot (see CueSnap in
 * pokecore.cpp), so this call neither consumes nor is starved by the
 * beacon and field polls of the same frame, in any order:
 *   1  foe beep: a hit dropped the tracked foe's HP.
 *      *foe_hz / *foe_pan receive the pitch (from the foe's new
 *      health fraction) and pan (+0.8: the foe's side is RIGHT).
 *   2  own beep: a hit dropped the player's HP.
 *      *own_hz / *own_pan receive pitch and pan (−0.8: LEFT).
 *   4  Focus gauge reached full (gauge-full earcon).
 *   8  D-Link gauge reached full (gauge-full earcon).
 *  16  an auto walk stopped (A Link to the Past's walk-stop earcon,
 *      docs/design/auto-walk.md). Unlike bits 1-8 it is not a battle
 *      cue: it only exists once the player has turned auto walk on, so
 *      the hosts voice it outside the battle-cues switch.
 *  32  a footstep: the player's own walking covered one more tile, the
 *      unit the spoken routes count in (Chrono Trigger).
 *  64  a wall bump: the player is pushing a direction and not moving,
 *      once when the push starts, then every half second (Chrono
 *      Trigger). Bits 32 and 64 are navigation, not battle cues: the
 *      hosts voice them outside the battle-cues switch, gated only by
 *      audio being on.
 * 0 = nothing happened (stay silent — the fail-closed value, as with
 * poke_cue_snapshot). Any out-pointer may be NULL. This never attaches
 * the adapter and never speaks; it is safe to call at frame rate. */
int poke_cue_health(PokeCore *core, float *foe_hz, float *foe_pan,
                    float *own_hz, float *own_pan);

/* The Active Guard cue (Attack of the Saiyans): a CONTINUOUS window,
 * the counterpart to poke_cue_health's one-shots. SEPARATE from the
 * other cue calls for the same reason they are separate from each
 * other: the beacon/field/health signatures are shared ABI, and only
 * adapters with a timed-guard mechanic have a window to report.
 *
 * Returns 1 while an enemy attack's guard window is open — *frac
 * receives how far the window has run toward the guard moment
 * (0 = just opened, 1 = press now), so the synth can sweep a tone
 * whose peak is the moment itself; *beat receives 1 on the single
 * frame the window (re)opens, for the soft restart beat, and 0 on
 * every other frame (the beat rides the frame's one shared snapshot,
 * like the health events, so it is delivered exactly once). Returns
 * 0 when no window is open — the fail-closed value, as with every
 * poke_cue_* call. Any out-pointer may be NULL. This never attaches
 * the adapter and never speaks; it is safe to call at frame rate. */
int poke_cue_guard(PokeCore *core, float *frac, int *beat);

/* Push the player's HUD gauge-cue choice into the Birth by Sleep
 * adapter (oga::KhbbsHudGaugeCues, adapter.h): true = gauge-full
 * moments sound as earcons, false = the adapter speaks its lines
 * instead. The app resolves the effective value (the game's Per Game
 * Settings override, else the global default in Settings) and calls
 * this once when a session starts — settings apply at start
 * (docs/design/per-game-settings.md). Only the khbbs adapter reads the
 * flag, so calling it for another game would be harmless, but the app
 * gates on the adapter id anyway: an unmeant call should not exist. */
void poke_set_hud_gauge_cues(PokeCore *core, bool use_sound);

/* Push the player's auto-walk choice into the A Link to the Past
 * adapter (oga::AlttpAutoWalk, adapter.h): true = Command::WalkToggle
 * walks the current Guide route, false = it answers with the
 * explanation instead. The same contract as poke_set_hud_gauge_cues
 * above: the app resolves the effective value (the game's Per Game
 * Settings override, else the global default in Settings) and calls
 * this once when a session starts. Only the alttp adapter reads the
 * flag. */
void poke_set_alttp_auto_walk(PokeCore *core, bool enabled);

/* Push the player's battle speech mode into the Pokémon Stadium reader
 * (oga::PokemonStadiumBriefSpeech, adapter.h): true = brief (HP only at half
 * and a quarter, moves without PP, no reader lines the game's own battle text
 * already carries), false = full. The same contract as the two above: the app
 * resolves the effective value and calls this once when a session starts.
 * Only the pokestadium adapter reads the flag. */
void poke_set_stadium_brief_speech(PokeCore *core, bool brief);

/* Announcement-queue completion hooks (additive: estimate pacing works without
 * them). The queue releases one line at a time; a platform that can report
 * "finished" calls poke_announce_done with the utterance id it got from the
 * id speech callback, so the next line releases immediately instead of
 * waiting out its estimate. Thread-safe: may be called from any thread; the
 * frame thread applies it. */
void poke_announce_done(PokeCore *core, uint32_t utterance_id, int success);
/* Legacy, for hosts on the plain speech callback: newest utterance id whose
 * text equals utf8_text exactly, or 0. Ambiguous for repeated lines; prefer
 * poke_set_speech_id_callback. Frame thread only. */
uint32_t poke_announce_id_for_text(PokeCore *core, const char *utf8_text);

const char *poke_version(void);

/* ---------------------------------------------------------------- systems
 *
 * The console registry (Core/systems.h) re-exported here, because CPokeCore is
 * the ONLY thing Swift is allowed to see of the core: a Swift file cannot
 * include Core/systems.h without dragging the whole core into the module map.
 *
 * The point of exposing it is that the UI should not keep its own copy of "which
 * consoles exist and what each is like". It had one (GameSystem.swift, a switch
 * over four systems with its own extension table), and that copy is how a .gba
 * came to be handled by a UI path that knew nothing about the Game Boy.
 *
 * ⛔ ABI NOTE: these three are the registry's read-only surface. The ids cross
 * this boundary as plain ints (matching OgaSystemId), so the enum is APPEND-ONLY
 * — see the warning in systems.h.
 */

/* Which console a ROM path belongs to, by extension; NULL when unknown.
 * ⛔ NULL means "cannot run this", never "assume the DS". */
const void* oga_system_for_path(const char* path);

/* The same lookup by extension alone ("iso", ".iso" or "ISO"): the form the app
 * has once a file is picked. oga_system_for_path needs a name with a dot and
 * returns NULL for a bare extension, which is why this exists. */
const void* oga_system_for_extension(const char* ext);

/* The system for a file that exists: as oga_system_for_path, except that a
 * .iso, .pbp or .bin whose header is a PlayStation disc is the PlayStation
 * (by name alone those are the PSP's and the Genesis's). The app calls this
 * once the picked file is copied in, so the pad matches the disc. */
const void* oga_system_for_file(const char* path);

/* True when this build has a backend that can actually load that console. */
bool oga_system_is_runnable(const void* sys);

/* What the player should hear for a file this build cannot run: names the
 * extension, or the console when the file was understood. Never NULL. */
const char* oga_unsupported_reason(const char* path);

/* Console id (OgaSystemId) for a resolved system, or 0 for unknown. */
int oga_system_id(const void* sys);

/* A system by its id (OgaSystemId), or NULL for one this build does not list.
 * This is how the UI names a console it has no file for — the pre-load default
 * pad is the DS, and there is no extension to look it up by. */
const void* oga_system_by_id(int id);

/* Display name ("Game Boy Advance"), or "" for NULL. Stable pointer. */
const char* oga_system_name(const void* sys);

/* One face button: writes up to `max` (title, sf_symbol, hint, raw pad index).
 * Returns how many were written. The button list is what the pad renders, so a
 * console with two buttons must not report four. */
int oga_system_face_buttons(const void* sys,
                            const char** titles, const char** symbols,
                            const char** hints, int* raws, int max);

/* Screens the console draws (2 only on the DS family). */
int oga_system_screen_count(const void* sys);

/* Shoulder buttons on the pad? */
bool oga_system_has_shoulders(const void* sys);

/* Analog stick count: 0 means d-pad only. */
int oga_system_analog_sticks(const void* sys);

/* Every known console, as opaque handles. Returns the count; the array is
 * owned by the registry and must not be freed.
 *
 * ⛔ NOT named oga_all_systems: Core/systems.h already exports that name with a
 * `const OgaSystem* const*` return type, and two signatures for one C symbol is
 * an ODR violation. This is the opaque-handle mirror of it. */
const void* const* oga_all_system_handles(int* out_count);

#ifdef __cplusplus
}
#endif

#endif /* POKECORE_H */
