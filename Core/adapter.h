/*
 * adapter.h — the game-adapter seam for Open Game Access.
 *
 * WHY THIS EXISTS: today the app hard-codes one reader (Ola's Pokémon main.lua).
 * Adding Fire Emblem without a boundary would mean game checks sprinkled through
 * pokecore.cpp, and every future game would make that worse. This is the smallest
 * honest version of the boundary: a registry keyed on the ROM's game code, plus a
 * per-frame hook. It is deliberately thin — the interfaces below are the ones
 * Fire Emblem actually needed, not a speculative framework.
 *
 * The finding that makes this safe (see docs/current-architecture.md §7): nothing
 * in the adapter path is entangled with Pokémon. A fresh NDS is built per ROM, the
 * script is per-core, and the frame/speech/log callbacks are per-core pointers. So
 * adapters can be selected at ROM-load time with no change to the Pokémon path.
 *
 * ⛔ DO NOT over-generalise this. Six native adapters (registered in
 * adapters.cpp) plus the Lua script path use it; every member below exists
 * because one of them needed it. Add a member only when a real game proves it.
 */
#ifndef OGA_ADAPTER_H
#define OGA_ADAPTER_H

#include <stdint.h>
#include <stdbool.h>

#include "announce.h"
#include "spu_key_on.h"

namespace oga {

/// What an adapter may ask the host to do. Kept as function pointers rather than
/// a base class so an adapter stays testable on the host with a stub host.
struct Host {
    /// Emulator reads. Both are bounds-checked by the host; an adapter may assume
    /// any address outside Main RAM returns 0 rather than faulting.
    uint8_t  (*read8 )(void* ctx, uint32_t addr);
    uint16_t (*read16)(void* ctx, uint32_t addr);
    uint32_t (*read32)(void* ctx, uint32_t addr);
    /// Speak. `interrupt=false` queues behind whatever is speaking.
    void (*speak)(void* ctx, const char* utf8, bool interrupt);
    /// Monotonic clock, ms. The core stamps it before every adapter call
    /// (command, on_frame); host tests stamp it by hand. Queue-routed
    /// speech reads it as "now".
    uint64_t now_ms;
    /// The core's announcement queue, or nullptr in hosts that predate it.
    AnnounceQueue* announce_q;
    /// Migrated adapters route speech through oga::announce() and read the
    /// queue from here; Host::speak stays the direct wire for adapters not
    /// yet migrated (and for the Lua script path, which never shares a ROM
    /// with a migrated adapter).
    /// Silent developer line, for the app's reading log.
    void (*log)(void* ctx, const char* utf8);
    /// Press/release an emulated console button (adapter drives the REAL game,
    /// it does not teleport units or mutate gameplay state).
    void (*set_button)(void* ctx, int ds_button, bool down);
    void* ctx;
    // ---- TRAILING ADDITIONS (auto walk, docs/design/auto-walk.md) ----
    // Appended after ctx, never in the middle: hosts and adapters are
    // compiled separately, and a member inserted mid-struct would move
    // every later offset silently. A host that predates auto walk
    // value-initializes both to nullptr, and an adapter that walks
    // treats either nullptr as a refusal (below).
    /// Hold or release ONE cardinal direction: 0 = up, 1 = down,
    /// 2 = left, 3 = right. This is the ONLY input verb the auto walker
    /// uses, and its signature is the structural guarantee behind the
    /// design: Confirm, items and menus are inexpressible through it,
    /// so walk code cannot press an action button even by bug. The
    /// core owns the lease: a held direction expires after 3 frames
    /// unless the adapter refreshes it, so adapter silence — crash,
    /// detach, a release condition the adapter missed — means stop.
    /// nullptr on a backend with no direction layer; a walker must
    /// refuse to start without it, never fall back to set_button.
    void (*set_direction)(void* ctx, int dir, bool down);
    /// The player's own pad, in the shared POKE_BTN_* numbering (the
    /// same numbering set_button takes): *held = buttons down right
    /// now, *pressed = buttons whose down-edge arrived since the last
    /// read (latched by the core; reading clears the latch). The
    /// walker polls this every frame: any pressed bit is the player
    /// taking over, and the walk cancels silently. nullptr where the
    /// core provides no feed; a walker must refuse to start without
    /// it, because a walk it cannot be interrupted from is not safe.
    void (*player_pad)(void* ctx, uint32_t* held, uint32_t* pressed);
    /// Copy the console's save medium (slot-1 memory card for PS1) into buf.
    /// Returns bytes written, 0 when the host has no card or none is present.
    /// Optional: nullptr means the adapter must not promise save details.
    uint32_t (*read_save_card)(void* ctx, uint8_t* buf, uint32_t cap);
    /// The console's save folders (the PSP's PSP/SAVEDATA folder names), each
    /// ending in '\n', then a NUL; returns the bytes before the NUL, 0 when
    /// there are none. Optional: nullptr means the adapter must not say
    /// whether a save exists.
    uint32_t (*list_saves)(void* ctx, char* buf, uint32_t cap);
    /// The console's sound-chip voice registers (PlayStation SPU), for a
    /// reader that places the game's own voices in the stereo field. read
    /// and write take a hardware register address in 0x1F801C00..0x1F801DFF;
    /// key_ons drains the voice key-ons seen since the last call (see
    /// spu_key_on.h). All three are optional: nullptr means this console has
    /// no such path, and a reader must leave the game's audio untouched.
    bool (*spu_read)(void* ctx, uint32_t reg, uint16_t* out);
    bool (*spu_write)(void* ctx, uint32_t reg, uint16_t value);
    int  (*spu_key_ons)(void* ctx, OgaSpuKeyOn* out, int max);
    /// Write one 32-bit word of guest memory. Optional: nullptr means this
    /// backend exposes no write path, and an adapter must not promise to
    /// change the game's audio. Used by the PSP reader to place the voices of
    /// SCREAM sound handles after the game has started them.
    bool (*write32)(void* ctx, uint32_t addr, uint32_t value);
    /// Whether the emulator itself is displaying one of its own utility
    /// dialogs (the PSP savedata lists, a system message box, the system
    /// keyboard). The firmware draws these host-side, so their only witness
    /// is the emulator's own state. PPSSPP exposes one active flag for every
    /// dialog type; an adapter pairs it with its own request witnesses to
    /// tell which screen is up. Optional: nullptr means this host cannot
    /// tell, and an adapter must not use it as a witness.
    bool (*utility_dialog)(void* ctx);
};

/// One accessibility query, mapped to whatever the player's input device sends.
enum class Command {
    WhereAmI,
    NextAlly,
    PrevAlly,
    NextEnemy,
    PrevEnemy,
    NextUnactedAlly,
    DumpState,      // the attachable debug dump
    // Menu navigation (append-only: raw values are the C ABI shared with Swift).
    // Sent by the host alongside D-pad taps; adapters that are not on a tracked
    // menu ignore them silently. MenuState logs "MENU <name>" via Host::log.
    MenuState,
    MenuNext,
    MenuPrev,
    MenuLeft,   // D-pad left on a tracked menu: previous value + speak
    MenuRight,  // D-pad right on a tracked menu: next value + speak
    // Player-in-the-loop tracked menus (append-only: raw values are the C ABI
    // shared with Swift; never reorder). The game opens these with a single
    // button whose screen has no RAM signature, so the player taps the button
    // on entry and on exit and the adapter tracks the cursor from MenuNext/Prev.
    CustToggle, // Dissidia story-map Customize: toggle tracking + speak row 1
    CharToggle, // Dissidia main-menu Triangle character select: toggle + row 1
    QuickOn,  // Dissidia battle: Quickmove marker appeared (rising edge)
    QuickOff, // Dissidia battle: Quickmove marker gone (re-arms QuickOn)
    ExReady,    // Dissidia battle: EX gauge full (rising edge, detector)
    ExSpent,    // Dissidia battle: EX gauge no longer full (re-arms ExReady)
    ExActive,   // Dissidia battle: player entered EX Mode (app input-echo)
    ExEnded,    // Dissidia battle: EX Mode over (gauge drained or Burst done)
    ExBurstGo,  // Dissidia EX Mode: HP attack landed, Square prompt is live
    ExQteUp,    // Dissidia EX Burst QTE: speak direction (no dedup)
    ExQteDown,  // Dissidia EX Burst QTE: speak direction (no dedup)
    ExQteLeft,  // Dissidia EX Burst QTE: speak direction (no dedup)
    ExQteRight, // Dissidia EX Burst QTE: speak direction (no dedup)
    ExQteCircle,   // Dissidia EX Burst QTE: face-button prompt (no dedup)
    ExQteSquare,   // Dissidia EX Burst QTE: face-button prompt (no dedup)
    ExQteTriangle, // Dissidia EX Burst QTE: face-button prompt (no dedup)
    ExQteCross,    // Dissidia EX Burst QTE: face-button prompt (no dedup)
    ExBurstGoMash, // Dissidia EX Burst (mash type, e.g. Garland Soul of Chaos): mash prompt
    ExBurstLevel,  // Dissidia EX Burst (mash type): power level up (no dedup)
    // Universal PPSSPP OSK reader (append-only: raw values are the C ABI
    // shared with Swift; never reorder). Every PSP game that needs text entry
    // calls the same system OSK (sceUtilityOsk), so one echo engine
    // (Core/osk_echo.h) serves all of them; each game wires its own
    // entry/exit gates. OskToggle is a player button (tap on entry and exit,
    // like CustToggle); the rest are auto-forwarded by the host on game-pad
    // down-edges and ignored by every adapter that is not tracking an OSK.
    OskToggle, // OSK open: start echo tracking + speak entry (player-tapped)
    OskType,   // Cross on the OSK: type the highlighted key + speak
    OskDelete, // Circle on the OSK: delete last char + speak
    OskSpace,  // Square on the OSK: type a space + speak
    OskShift,  // Select on the OSK: toggle case table + speak
    OskFinish, // Start on the OSK: finish entry, speak the final name
    StopSpeech, // Player stop key: clear the announcement queue + stop the
                // platform voice (append-only; raw values are the C ABI).
    // Spoken-history walk. Like StopSpeech these are CORE-INTERNAL: pokecore.cpp
    // intercepts them before dispatch, so no adapter implements them and none needs to
    // know they exist. They are here rather than in a Swift-only path because the
    // history lives in the announcement queue (the only thing that knows what actually
    // reached the platform), so the ring is testable by announce-test.sh.
    RepeatNewest, // Player repeat key: speak the most recent spoken line again
    RepeatOlder,  // Player repeat-prev key: step one line further back
    // Player status query: health, magic, money. Appended after RepeatOlder;
    // raw values are the C ABI shared with Swift and must never be reordered.
    Status,
    // Player guidance query: cycles the named landmarks and speaks the compass
    // direction and rough screen distance to the one selected. Appended after
    // Status; raw values are the C ABI shared with Swift and must never be
    // reordered. It never claims a walkable route, only a bearing.
    Guide,
    // Player objective query: names the current story goal from the game's own
    // progress bytes and adds the bearing to the place that goal happens at.
    // Appended after Guide; raw values are the C ABI shared with Swift and must
    // never be reordered.
    Objective,
    // Player enemy-roster query: how many foes are in the fight, and for
    // each its name (when the adapter can prove one), distance and bearing.
    // Appended after Objective; raw values are the C ABI shared with Swift
    // and must never be reordered.
    Enemies,
    // Auto walk toggle (docs/design/auto-walk.md): with a current Guide
    // route, start walking it; pressed again, stop. Gated by the game's
    // own per-game auto-walk setting (off by default). Appended after
    // Enemies; raw value 44 is the C ABI shared with Swift and must
    // never be renumbered.
    WalkToggle,
    // L and R on the PPSSPP OSK: the previous and next keyboard language
    // (English, Japanese, Korean, Russian, English Full-width). Echoed by the
    // host on the pad's down-edge like OskShift; adapters with no live OSK
    // ignore them. Appended after WalkToggle: raw values 45 and 46 are the
    // C ABI shared with Swift and Kotlin and must never be renumbered.
    OskPrevLang,
    OskNextLang,
};

/// Per-frame battle snapshot for host-side audio cues (item 5 spike).
///
/// PLAIN DATA, NO STRINGS, NO SPEECH. The adapter fills this from the same reads its
/// on-demand commands use; the app's synth turns it into sound. The adapter never beeps
/// itself, never writes RAM, never speaks here — feedback only, never aim/damage/movement.
///
/// WHY A STRUCT AND NOT A COMMAND: poke_command() speaks answers through the queue, which
/// paces one line at a time. A 10 Hz beacon cannot go through speech at all — it needs a
/// silent poll the synth reads every tick. NULL member = "this adapter has no cue data".
struct CueSnapshot {
    bool  battle;    // fighters resolve: we are in a battle
    bool  locked;    // the enemy is locked
    bool  is_core;   // reserved; a core lock is IMPOSSIBLE in Dissidia (see note below)
    float dist;      // world units, self to enemy; valid only when locked
    bool  core_gain; // one frame: the player's EX gauge JUMPED (absorbed EX Force/Core)
    // ---- TRAILING ADDITIONS (value-initialize to false/0, so existing 5-field
    // initializers keep compiling; see the trailing-member rule below). ----
    /// A FREE-FLIGHT field with no lock mechanic (Another Road's story mode). The game
    /// does not aim the player, so unlike `locked` this cue must carry DIRECTION.
    bool  field;
    /// Bearing to the target in DEGREES, clockwise from the direction the player is
    /// ALREADY MOVING. 0 = straight ahead, 90 = to the right. This is a measured quantity:
    /// the adapter derives the player's heading from its own recent positions, because the
    /// game stores no facing anywhere (see dbzar-field-mode.md). Valid only when `field`
    /// and `kind != 0`. STALE-BUT-LAST: when the player is stationary the last known
    /// heading is kept, and the cue says so by leaving `heading_live` false.
    float bearing_deg;
    /// What the bearing points at. 0 = nothing, 1 = enemy, 2 = city, 3 = ally.
    /// IDENTITY IS A SEPARATE FIELD BECAUSE IT MUST NOT BE CARRIED BY THE BEARING.
    int   kind;
    /// False when bearing_deg was computed from a stale heading (the player has not moved
    /// recently), so the host can soften or omit the cue rather than point confidently.
    bool  heading_live;

    // ---- TRAILING ADDITIONS (sound-first health cues, 2026-10-24) ----
    /// One-frame hit events for the adapter's health-beep family (the
    /// sound-first pass: hits are already sounded by the game itself, so
    /// these beeps exist to carry the one thing the game's impact sounds
    /// do not — HOW MUCH health is left, as pitch). The host polls the
    /// core AFTER each frame's on_frame; a set flag is a one-shot: the
    /// adapter clears it as the snapshot is taken, so each hit sounds
    /// exactly once. When no hit landed since the last poll the flags
    /// stay false and the hz/pan fields are 0.
    ///
    /// foe_beep: a hit dropped the TRACKED foe's HP (the lock-on target,
    /// or the last locked foe while unlocked). foe_beep_hz: pitch mapped
    /// from the foe's NEW health fraction, logarithmically — full health
    /// high, near-death low. foe_beep_pan: +0.8 — the foe's side of the
    /// stereo field is the RIGHT (owner's rule, 2026-10-24).
    ///
    /// own_beep: the same for a hit on the PLAYER — a lower, duller
    /// register and own_beep_pan −0.8: the player's side is the LEFT.
    /// The two families differ in register AND pan, so the sides stay
    /// distinguishable even through a mono speaker.
    ///
    /// focus_cue / dlink_cue: a gauge reached FULL. Gauge-full moments
    /// used to be spoken lines; the sound-first split gives them earcons
    /// instead (fixed recipes owned by the synth: bright, centred,
    /// ~60 ms — the beacon family's carrier register, so "something is
    /// ready" sounds related to the lock-on beacon). Only raised in
    /// sound mode; the adapter's HUD setting (KhbbsHudGaugeCues)
    /// restores the spoken lines instead when the player prefers speech.
    bool  foe_beep;
    float foe_beep_hz;
    float foe_beep_pan;
    bool  own_beep;
    float own_beep_hz;
    float own_beep_pan;
    bool  focus_cue;
    bool  dlink_cue;

    // ---- TRAILING ADDITIONS (Active Guard cue, Saiyans, 2026-10-26) ----
    /// An incoming enemy attack's guard window, as a CONTINUOUS cue:
    /// guard_active while the window is open, guard_frac running
    /// 0 → 1 across it (1 = the guard moment), so the synth can sweep
    /// a tone whose peak IS the moment to press. guard_beat is a
    /// one-frame pulse on the frame the window (re)opens — the soft
    /// restart beat; like the beeps above, the adapter clears it as
    /// the snapshot is taken, so it sounds exactly once per opening.
    bool  guard_active;
    float guard_frac;
    bool  guard_beat;

    // ---- TRAILING ADDITION (auto-walk stop earcon, A Link to the Past, 2026-11-24) ----
    /// One frame: an auto walk just stopped — for any reason (arrival, the
    /// player's own press, a menu or dialogue, harm, a block, WalkToggle,
    /// the stop before a costly leg). The consult's earcon
    /// (docs/design/auto-walk.md, consult addendum): the player hears
    /// their feet stop even when no line is spoken. A one-shot like the
    /// beeps above — the adapter clears it as the snapshot is taken.
    /// The synth owns the fixed recipe; nothing about it varies.
    bool  walk_stop;

    // ---- TRAILING ADDITIONS (footsteps and wall bumps, Chrono Trigger, 2026-11-28) ----
    /// One frame each, one-shots like walk_stop (the adapter clears them as the
    /// snapshot is taken). footstep: the player's own walking covered one more
    /// unit of distance — one tile, the unit the adapter's spoken routes count
    /// in, so a leg of "4 tiles" is four steps. wall_bump: the player is pushing
    /// a direction and not moving (the game's move intent with no displacement),
    /// raised once when the push starts and again every half second while it
    /// lasts. Never for scripted movement. The synth owns both fixed recipes.
    bool  footstep;
    bool  wall_bump;

    // ---- TRAILING ADDITIONS (altitude cue, Another Road, 2026-12-24) ----
    /// Target elevation relative to the player: -1 = the target is BELOW, 0 = level
    /// (or not filled), +1 = the target is ABOVE. Valid only when field is set and
    /// kind != 0; value-initialises to 0, so an adapter that does not fill it
    /// reports "level" and the host stays silent about altitude. Budokai 3 Access's
    /// distance hum carries the same distinction as a soft chirp sliding up (above)
    /// or down (below); the host synth owns that recipe.
    int   elevation;

    /// True when bearing_deg was measured from a heading that is still FRESH,
    /// false when the player has stood still past the heading window. The same
    /// value as heading_live; a trailing alias so the ahead/behind pitch rule can
    /// be read separately from the pan rule without touching older fields.
    bool  bearing_live;
};

/// Birth by Sleep's HUD gauge-cue mode — the per-game setting the apps'
/// Per Game Settings panels drive (docs/design/per-game-settings.md).
/// true (the default): a gauge reaching full raises the focus_cue /
/// dlink_cue earcons above. false: the adapter speaks its "Focus full."
/// / "D-Link ready." lines instead and raises no earcons. Defined in
/// khbbs_adapter.cpp; the flag is adapter state, deliberately NOT reset
/// by attach/detach — a setting is not session state. The apps resolve
/// the player's effective value (per-game override, else the global
/// default) and push it in when a session starts: iOS through
/// poke_set_hud_gauge_cues, Android through the adapter host.
void KhbbsHudGaugeCues(bool use_sound);

/// A Link to the Past's auto-walk setting — the per-game setting the
/// apps' Per Game Settings panels drive, the same seam as
/// KhbbsHudGaugeCues above (docs/design/per-game-settings.md,
/// docs/design/auto-walk.md). false (the default): Command::WalkToggle
/// answers with the one-time explanation instead of walking. Defined
/// in alttp_adapter.cpp; the flag is adapter state, deliberately NOT
/// reset by attach/detach — a setting is not session state. The apps
/// resolve the player's effective value and push it in when a session
/// starts: iOS through poke_set_alttp_auto_walk.
void AlttpAutoWalk(bool enabled);

/// Pokémon Stadium's battle speech mode — the per-game setting "Brief
/// battle speech", the same seam as the two above. false (the default,
/// full): every settled HP change, status, switch and stage line, and
/// moves with PP. true (brief): HP only when it falls below half or a
/// quarter, moves without PP, and no reader lines for what the game's own
/// battle text already says; faints, the prompts and the game's text are
/// spoken either way. Defined in n64_adapter.cpp; adapter state, NOT reset
/// by attach/detach. Pushed at session start: iOS and Android through
/// poke_set_stadium_brief_speech.
void PokemonStadiumBriefSpeech(bool brief);

// TWO CORE SIGNALS, because the evidence supports both (2026-10-05), with an honest
// correction attached:
//   is_core  -- the lock ring reaches an EX Core and the adapter labels it (list-verified).
//               The project's own section-114 note recorded this being observed live, and the
//               game's design is to lock a core and dash to it. An intermediate pass claimed
//               this was unreachable; that pass searched only the decompiled reports and
//               mis-reported a savestate sweep, so the claim was withdrawn. The branch is the
//               ORIGINAL behaviour, restored.
//   core_gain -- a jump in the EX gauge between frames. The gauge [[fighter+0x51C]+0x14]
//               (full 10000.0) is written by battle event 0x3C, a pickup-gain event, so a
//               jump is an absorption (EX Force or EX Core). Independent of targeting, so it
//               fires even when the player never locks. Measured ordinary gains top out at
//               +192 (see EX_GAIN_THRESHOLD), so the threshold keeps it off noise.

struct Adapter {
    const char* id;              // "fe11"
    const char* display_name;    // "Fire Emblem: Shadow Dragon"
    /// ROM game code from the header (0x0C..0x0F), NUL-terminated, e.g. "YFEE".
    /// Empty means "this adapter is selected some other way" (the Lua adapter).
    const char* game_code;

    /// Called once after the ROM is loaded and the console has booted far enough
    /// to have allocated its structures. Return false if this is not the game the
    /// adapter expected — the registry then falls through to the next adapter.
    bool (*attach)(const Host* host);

    /// Optional per-frame work (e.g. resuming a Lua coroutine).
    void (*on_frame)(void);

    /// Handle one accessibility command.
    void (*command)(Command cmd);

    /// True when the adapter currently has usable game state. The UI uses this to
    /// decide whether its controls are meaningful — and it is the reason a blind
    /// player is never read a stream of garbage before a map finishes loading.
    bool (*ready)(void);

    void (*detach)(void);

    /// Optional silent battle snapshot for the host-side cue synth (may be NULL;
    /// trailing member so existing 8-field initializers keep compiling — the rest
    /// value-initializes to nullptr). Return false when there is no snapshot to give
    /// (no battle, or the state is not readable right now); the synth stays silent.
    /// Must be read-only and speech-free: the same BattleFighters()/lock reads the
    /// on-demand commands already use, repackaged without Say().
    bool (*cue_snapshot)(CueSnapshot* out);

    /// Player-facing coverage summary for the app's game library (see
    /// docs/proposals/adapter-game-library.md): one line naming what this
    /// adapter speaks or cues, shown next to the game's name in the
    /// library list. May be nullptr (the library then shows no summary).
    /// Trailing member, same reasoning as cue_snapshot: existing
    /// initializers value-initialize it to nullptr.
    const char* coverage;

    /// Player-facing notes for this game's library page: what is spoken,
    /// the game-specific controls a generic manual cannot know, and what
    /// is NOT mapped yet, stated plainly. Written for the player, not the
    /// RE record — the deep record stays in docs/reverse-engineering/.
    /// May be nullptr. Trailing member, as above.
    const char* notes;
};

/// Look up an adapter by ROM game code. Returns nullptr when none matches, which
/// is the normal case for a game nobody has written an adapter for yet.
const Adapter* find_by_game_code(const char* code);

/// The registered adapters. Order matters only for adapters that share a code.
const Adapter* const* all_adapters(int* count);

/// Consecutive-duplicate speech suppression; see adapters.cpp.
bool AdapterNoteSpoken(const char* s);
void AdapterSpeechReset(void);

} // namespace oga

#endif // OGA_ADAPTER_H
