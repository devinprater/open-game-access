/*
 * dbztt_adapter.cpp — Dragon Ball Z: Tenkaichi Tag Team (PSP, ULUS10537).
 *
 * BATTLE READER (this card) on top of the foundation. READ-ONLY: it only inspects
 * memory; it never writes RAM. Speech goes through the core's announcement queue
 * (Host::announce_q), with the direct Host::speak fallback for old test hosts.
 *
 * MEASURED MAP (docs/design/dbztt-memory.md is the record; re-verify there before
 * changing a constant):
 *
 *   The four-fighter array is HEAP-ALLOCATED AND MOVES between battle entries and
 *   sessions (measured: 0x0973E660, 0x0973D260, 0x0973CF20 in three different
 *   entries). Never hard-code it: LocateBase() scans main RAM for the measured
 *   layout each time a battle context appears.
 *     stride 0x1A90
 *     +0x08  u32 pointer into main RAM (model/asset pointers)
 *     +0x14  u32 HP current      +0x18  u32 HP max (~30000 in every battle measured)
 *     +0x20  u32 ki current      +0x24  u32 ki max (100000)
 *     +0x70  u32 player number (1, 2, 3; slot 3 holds float 1.0 in measured battles)
 *     +0xB0  3 floats world position (finite, bounded)
 *     +0x610 u32 8 while the 1P pause menu is open, 0 in battle (measured)
 *   The allocation has one manager-sized block before slot 0 at base - 0x1A90:
 *     +0x80/+0x84 u32 lock-on target slot index (0-based, equal pair; 2/3 measured)
 *
 *   Battle context: static pointer 0x08A7B854 -> ctx (moves per session; e.g.
 *   0x09CD4C00). Read through the pointer, never the address.
 *     ctx + 0x80  u32 battle state: 4 = fight running, 7 = result screen,
 *                 2/5 = fade / time-up transition (measured: 4 active in Training
 *                 and Free Battle, 7 on LOSE and WIN result screens, 2 on fade)
 *     ctx + 0x194 u32 seconds left (0 on result, 65535 = no time limit, Training)
 *
 *   Result record: static pointer 0x08A7B850 -> ui root (0x09747480 in-session),
 *   record at +0x8E0. Verified against the printed LOSE and WIN screens:
 *     +0x0C  health percent      +0x84  Max Hits          +0xFC  Max Damage
 *     +0x168 outcome code (0x11 = LOSE, 0x12 = WIN; duplicate at +0x1A4)
 *     +0x174 acquired points     +0x1B0 total points     +0x1EC total score
 *   ⚠️ The old "stats block" 0x08B49044/0x54 did NOT match the printed Max Damage /
 *   Max Hits in the Free Battle result (read 7740/0 vs printed 5450/2), so the
 *   result screen speaks from the result record, which matched both screens. The
 *   block is logged only.
 *
 *   Field phase: the field screen layer (0x08B63CD8 -> +0x40 vtable 0x08AEC540) plus the
 *   validated world-manager player entity position (R32(R32(0x08AEF73C)+0x78), vtable
 *   0x08AEA6C0, position +0x14/+0x18/+0x1C). The old 0x08B6A08C triple is logged only:
 *   it is intermittent while flying and is NOT the player position.
 *   FIELD HUD AND OBJECTIVE (live-verified 2026-12-25; docs/research/dbztt-field.md):
 *   static 0x08AEF748 -> field HUD outer layer (vtable 0x08AED3E8, manager at +0x104
 *   vtable 0x08AED7F8). The manager's gauges give senzu (+0xB0 current/+0xC max), ki
 *   (+0xB4) and union stock (+0xB8); the 1P child panel (R32(mgr+0xA8), vtable
 *   0x08AED5D0, back-link +0x84, slot +0xEC=0) gives HP current/max at +0x70/+0x74;
 *   the active-slot bytes are at R32(mgr+0xAC). Live field read: HP 30000/30000, ki
 *   200/200, senzu 2, union stock 0. The objective marker is at the shared UI manager
 *   R32(0x08A7F708)+0xA8E0 with active byte +0xA8F0 (copied for the See-a-Map ring by
 *   FUN_08a82a2c); the player entity is R32(R32(0x08AEF73C)+0x78), vtable 0x08AEA6C0,
 *   position at +0x14/+0x18/+0x1C. Both chains validate every link and fail closed;
 *   the bearing is announced as "Objective N units <compass>."
 *   Legacy menu/inactive sentinel: the old fixed array at 0x0973CEE0 (float 1.0
 *   at character select; all-zero at boot) is still used for the Menu/Inactive
 *   phases, but it is NOT the live battle array and never classifies a battle.
 *
 * FIGHTER IDENTITY (live-verified in Free Battle, Training and the result screen;
 * docs/research/dbztt-identity.md): the battle-character definitions at the static
 * table 0x08B61178 carry, per fighter, a character id (+8) and the 0-based slot
 * (+0xC), with 0x101 at +4 as the live marker. The id indexes the 161-byte table
 * 0x08A69720 to a 0..68 variant (255 = none), the variant indexes the 69-entry
 * message-id table 0x08A72100, and the message id resolves through the loaded
 * message table (static pointer 0x08A78EF8[0], language 0x08A78F38) to the UTF-16
 * name the game itself shows on the HUD name plate. Every link fails closed:
 * an unresolved slot is spoken as "Fighter N", never a guessed character.
 *
 * ⛔ WHAT THIS ADAPTER DOES NOT DO YET (honest):
 *   - story-mode team membership: sides are derived from the game's own lock-on
 *     target (the target is an enemy; the other pair is the player's). Verified
 *     live in Free Battle and Training; the story battle itself was not reached
 *     this session (recorded as a scoped negative in docs/design/dbztt-memory.md);
 *   - mission title / objective list IS read: the shared UI manager list at +0x4230
 *     (static 0x08A7F708 -> manager) holds up to four message ids (byte + 0x41) that
 *     the pause banner renders; live-verified as id 66 "Find Gohan!!" on the field
 *     and cleared during cutscenes. The story-battle mission id field itself was not
 *     needed; the list is the live objective. See docs/design/dbztt-memory.md;
 *   - tutorial overlay text IS read (see below): the "About Mission" help pages;
 *   - Menu rows/cursors were mapped by the menu card; fighter names now come from
 *     the battle-character definitions in battle and on the result screen, while
 *     the Character Select roster speaks the names read off its name plates and
 *     the LOBBY summary still names rows only (its per-slot names were not mapped).
 *
 * FIGHT EVENTS (battle-completeness card, 2026-12-25):
 *   - INTRO CALLS: ctx state 3 is the pre-fight intro (measured live in Training: state 3
 *     for ~1.3 s with the fighter array already readable, then state 4). The adapter reads
 *     the array/target in state 3 and speaks "Ready.", then "Fight!" and the battle summary
 *     when state 4 begins. Entering at state 4 directly (a save loaded mid-fight) has no
 *     intro call. Scoped negative for anything beyond the state machine: the battle UI
 *     asset set (read live from RAM at 0x08A72218..0x08A731E4) has HP/ki/senzu/hits/radar/
 *     defeat/resttime elements only; the alert sprites B30_BTL_ALERT_A_%02d /
 *     30_BTL_ALERT_B_%02d are radar quadrant markers drawn from FUN_089da0ac (angle via
 *     FUN_089d9be4 -> 45/135/225/315 degree quadrant groups), and btl_hits_moji/
 *     btl_hits01/02 are the combo hit counter renderer (FUN_089ea778). No guard-break,
 *     counter or ring-out text/flag write was found in the decompiled HUD writers or the
 *     two live message tables ("Counter"/"Guard" in the UI table are move-list labels,
 *     ids 599/692, and mission objectives 454..482 are mission-condition data).
 *   - IN-FIGHT DISTANCE: slot +0xB0 holds a live world position (LIVE: slot 0 read
 *     -221.5,-2.2,58.3 -> -157.2,-66.5,189.5 -> -85.9,-102.5,335.0 -> -2.5,-3.9,567.8
 *     while the fight ran; slot 2 read -4.0,0,502.0 -> 6.6,0,504.4 -> 16.3,0,513.8 when
 *     the stick moved; the absent slot 3 read 0,0,0 or NaN). Status/WhereAmI add
 *     "Distance N." between the active fighter and the lock target; a non-finite, zeroed
 *     or out-of-arena position refuses with "Distance unreadable." in Status and is
 *     omitted in WhereAmI. Never a stale number.
 *   - RING-OUT BOUNDS: scoped negative. No ring-out HUD element, message string or battle
 *     state was found; the two live battles ended by timer/time-up or knockout only.
 *
 * STORY READER (live-verified in PPSSPP; docs/research/dbztt-story.md): the
 * cutscene dialogue box (vtable 0x08AED040) carries the speaker name id at +0x90
 * and the line id at +0x94 (the line id is the liveness signal; the old "+0x18 bit
 * 0x10000" active-flag idea was retracted, it read 0 on a re-entry session); the
 * narration box (vtable 0x08AEE2F8/0x08AEF150) carries the active segment count at
 * +0x98 and up to 8 segment message ids at +0x74..+0x90 (the ctor's +0x94 capacity
 * is 8; the renderer FUN_08ae5e00 loops count). Narration pages carry no speaker id
 * at all (decompiled: the renderer reads only the ids; the dialogue class alone has
 * a name id). Both boxes are children of the field screen layer (0x08B63CD8 ->
 * +0x40 vtable 0x08AEC540). Lines resolve through the second loaded message table
 * (MSG_TABLES[1]; ids 10000..11208). The reader speaks each new line as the player
 * advances, "Story scene." on entry, says "Story scene, line N of M." (N/M from the
 * loads of validated VM push-message records `00 0C 01 00 <id>` in the loaded
 * chapter script; every run containing the id must agree, a single push gives no
 * number, and the cache re-checks its anchors), and previews adjacent lines with the
 * menu keys. It fails closed outside a scene and on an unreadable box.
 *
 * OTHER "About ..." POPUPS: the page-list popup class (vtable 0x08A75AD8, e.g. the
 * Dragon Walker chapter select's "About Trial Adventure" pages) is also reachable
 * through DIALOG_PTR and is read as Tutorial title/body + "Page N of M" from its
 * page records (+0x8B0 stride 0x1C: +0x00 title id, +0x04 body id, index +0x89C,
 * count +0x8AC). See docs/research/dbztt-story.md.
 */
#include "adapter.h"

#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace oga {
namespace dbztt {

static const Host* g_host = nullptr;

// ---- the measured map ------------------------------------------------------
constexpr uint32_t FIGHTER_BASE   = 0x0973CEE0u;  // LEGACY fixed array (menu sentinel only)
constexpr uint32_t FIGHTER_STRIDE = 0x1A90u;
constexpr int      FIGHTER_SLOTS  = 4;
constexpr uint32_t OFF_HP_CUR     = 0x14u;
constexpr uint32_t OFF_HP_MAX     = 0x18u;
constexpr uint32_t OFF_KI_CUR     = 0x20u;
constexpr uint32_t OFF_KI_MAX     = 0x24u;
constexpr uint32_t OFF_ASSET_PTR  = 0x08u;
constexpr uint32_t OFF_PLAYER_NO  = 0x70u;
constexpr uint32_t OFF_POS        = 0xB0u;
constexpr uint32_t OFF_PAUSE_FLAG = 0x610u;
constexpr uint32_t OFF_TARGET     = 0x80u;   // manager (+0x84 duplicate)
constexpr uint32_t OFF_TARGET_DUP = 0x84u;

constexpr uint32_t CTX_PTR        = 0x08A7B854u;  // static -> battle context
constexpr uint32_t UI_PTR         = 0x08A7B850u;  // static -> UI root (result record)
constexpr uint32_t CTX_STATE      = 0x80u;
constexpr uint32_t CTX_TIMER      = 0x194u;
constexpr uint32_t RESULT_OFF     = 0x8E0u;       // record from UI root
constexpr uint32_t R_HEALTH       = 0x0Cu;
constexpr uint32_t R_OUTCOME      = 0x168u;
constexpr uint32_t R_OUTCOME_DUP  = 0x1A4u;
constexpr uint32_t R_MAX_HIT      = 0x84u;
constexpr uint32_t R_ACQUIRED     = 0x174u;
constexpr uint32_t R_TOTAL_PTS    = 0x1B0u;
constexpr uint32_t R_TOTAL_SCORE  = 0x1ECu;
constexpr uint32_t R_MAX_DMG      = 0xFCu;
constexpr uint32_t OUTCOME_LOSE   = 0x11u;
constexpr uint32_t OUTCOME_WIN    = 0x12u;
constexpr uint32_t STATE_INTRO    = 3u;  // pre-fight intro (measured live in Training: state 3
                                         // for ~1.7 s, then 4; the intro call before the fight)
constexpr uint32_t STATE_FIGHT    = 4u;
constexpr uint32_t STATE_RESULT   = 7u;
constexpr uint32_t TIMER_INFINITE = 65535u;

constexpr uint32_t BATTLE_STATS   = 0x08B49000u;  // logged only (did not match printed values)
constexpr uint32_t OFF_MAX_DAMAGE = 0x44u;
constexpr uint32_t OFF_MAX_HIT    = 0x54u;

constexpr uint32_t FIELD_POS      = 0x08B6A08Cu;  // LEGACY diagnostic triple (NOT the player position)
constexpr uint32_t FIELD_POS_ALT  = 0x08B69E0Cu;  // second copy, logged only (does not track the player)
// The Dragon Walker field screen is a UI layer whose vtable is build-constant. Measured live
// on the flying field (0x08F004C0 -> +0x40 = 0x08AEC540) and stable across pause/map overlays;
// it is the LIVENESS half of the field predicate (the screen object exists only while the field
// state is resident). The validated player entity position (ReadPlayerPos) is the DATA half;
// the old 0x08B6A08C triple is no longer read for position.
constexpr uint32_t FIELD_LAYER_PTR = 0x08B63CD8u;  // static -> active UI layer object
constexpr uint32_t FIELD_VTABLE    = 0x08AEC540u;  // field screen layer vtable (build-constant)
// ---- Dragon Walker field HUD (live-verified 2026-12-25) --------------------------
// Static 0x08AEF748 -> field HUD outer layer (vtable 0x08AED3E8); the HUD layer sits at
// +0x60 (vtable 0x08AECDC0) and the HUD manager at +0x104 (vtable 0x08AED7F8). The
// manager holds the two per-slot child panels at R32(+0xA8), the active-slot flag bytes
// at R32(+0xAC), and three gauge objects at +0xB0 (senzu count, DW_SENZU_1P/DW_SENZU),
// +0xB4 (ki gauge, DW_KIRYOKU) and +0xB8 (union stock, DW_UNIONSTOCK/BTL_UNION_1P).
// A gauge stores its displayed current at +0x08 and its clamp maximum at +0x0C; the 1P
// child panel (vtable 0x08AED5D0, back-link R32(child+0x84)==mgr, slot at +0xEC) stores
// HP current at +0x70 and HP max at +0x74. Everything is heap-resident and re-read every
// tick; every link fails closed. Live field read: HP 30000/30000, ki 200/200, senzu 2,
// union stock 0, active [1,0].
constexpr uint32_t F_HUD_PTR          = 0x08AEF748u;  // static -> field HUD outer layer
constexpr uint32_t F_HUD_VT_OUTER     = 0x08AED3E8u;
constexpr uint32_t F_HUD_VT_MGR       = 0x08AED7F8u;
constexpr uint32_t F_HUD_VT_CHILD     = 0x08AED5D0u;
constexpr uint32_t F_HUD_MGR_OFF      = 0x104u;
constexpr uint32_t F_HUD_CHILD_ARR    = 0xA8u;
constexpr uint32_t F_HUD_ACTIVE       = 0xACu;
constexpr uint32_t F_HUD_GAUGE_SENZU  = 0xB0u;
constexpr uint32_t F_HUD_GAUGE_KI     = 0xB4u;
constexpr uint32_t F_HUD_GAUGE_UNION  = 0xB8u;
constexpr uint32_t F_HUD_CHILD_MGR    = 0x84u;
constexpr uint32_t F_HUD_CHILD_SLOT   = 0xECu;
constexpr uint32_t F_HUD_HP_CUR       = 0x70u;
constexpr uint32_t F_HUD_HP_MAX       = 0x74u;
constexpr uint32_t F_GAUGE_CUR        = 0x08u;
constexpr uint32_t F_GAUGE_MAX        = 0x0Cu;
// ---- Dragon Walker field objective marker and player entity (live-verified 2026-12-25) ----
// Static 0x08AEF73C -> world manager. The player entity lives at R32(wm+0x78) and carries
// its class vtable at +0x08 (0x08AEA6C0) and its world position floats at +0x14/+0x18/
// +0x1C. The mission marker position is copied from the shared UI manager
// R32(0x08A7F708)+0xA8E0 (four floats; x,y,z,w) by FUN_08a82a2c, which the See-a-Map
// overlay calls for its blue objective ring; byte +0xA8F0 is 1 while the marker is active.
// The old 0x08B6A08C triple is intermittent while flying and garbage on pause/map overlays
// (it is NOT the player position and is no longer read for position). The map's own
// coordinate source is the player entity (live: player 930,0,950; objective 1610,0,1175 ->
// 716 units east-southeast); the field position line now uses the same entity chain.
constexpr uint32_t F_WORLD_MGR_PTR    = 0x08AEF73Cu;  // static -> world manager
constexpr uint32_t F_WM_PLAYER        = 0x78u;
constexpr uint32_t F_ENT_VTABLE       = 0x08u;
constexpr uint32_t F_ENT_PLAYER_VT    = 0x08AEA6C0u;
constexpr uint32_t F_ENT_POS          = 0x14u;
constexpr uint32_t OBJ_POS_OFF        = 0xA8E0u;
constexpr uint32_t OBJ_ACTIVE_OFF     = 0xA8F0u;
// Heading is MEASURED from the player recent positions (the game stores no facing). The
// field moves the player ~45-50 world units a second; 15 units of displacement is a heading,
// and 1.5 s without that much movement makes the heading stale. Live-measured: stick legs of
// 2.2 s displaced 63-105 units (scripts live proof, field dump field1).
constexpr float    FIELD_HEADING_MIN_MOVE = 15.0f;
constexpr uint64_t FIELD_HEADING_STALE_MS = 1500;  // plain ms arithmetic
// ---- host cue snapshot (the CueSnapshot contract; docs/design/cue-synth.md) -----------
// The hosts' cue synths (Sources/OpenGameAccess/CueSynth.swift on iOS, PspCueSynth.kt on
// Android) render a silent per-frame oga::CueSnapshot from Adapter::cue_snapshot
// (Core/adapter.h). dbztt fills ONLY fields that already exist, so both synths render it
// unchanged:
//   Battle: the lock-on beacon (battle + locked + dist) is CENTRED and its pulse RATE
//   carries the distance to the locked enemy -- the lock premise holds, because the game
//   turns the active fighter toward the lock. Health is a one-shot hit-beep family: an HP
//   drop in any fighter raises a beep whose PITCH is that fighter's new health fraction
//   (log-mapped; foe 300..1200 Hz panned +0.8 right, your team 200..800 Hz panned -0.8
//   left), so a knockout sounds at the bottom of the range and partner down as a left
//   floor thud. Ki reaching full raises focus_cue (the gauge-full earcon).
//   Field: the mission objective becomes the field beacon -- kind 2 (the destination
//   timbre), pan = bearing RELATIVE TO YOUR HEADING, pulse rate = distance, elevation
//   chirp from the marker's y. Heading is measured from the validated player entity's
//   recent movement (the same entity the objective bearing uses; the game stores no
//   facing). A stale heading sets heading_live false and the host centres the pan rather
//   than pointing confidently the wrong way.
// The synth's lock beacon band is Dissidia's 4..45 units; measured live battle distances
// to the lock target are 68, 80, 160, 500 and 611, which would saturate at 45. Map the
// measured distance linearly from [20, 600] onto [4, 45] here instead (MKU precedent).
constexpr float    CUE_BATTLE_NEAR_UNITS = 20.0f;
constexpr float    CUE_BATTLE_FAR_UNITS  = 600.0f;
constexpr float    CUE_SYNTH_NEAR_UNITS  = 4.0f;
constexpr float    CUE_SYNTH_FAR_UNITS   = 45.0f;
constexpr float    CUE_FOE_BEEP_LO_HZ    = 300.0f;
constexpr float    CUE_FOE_BEEP_HI_HZ    = 1200.0f;
constexpr float    CUE_OWN_BEEP_LO_HZ    = 200.0f;
constexpr float    CUE_OWN_BEEP_HI_HZ    = 800.0f;
constexpr float    CUE_FOE_PAN           = 0.8f;    // the foe's side is the right
constexpr float    CUE_OWN_PAN           = -0.8f;   // the player's side is the left
constexpr float    CUE_ALT_DEADBAND      = 10.0f;   // world units; outside it a chirp
constexpr int      CUE_FIELD_KIND        = 2;       // destination timbre (host: 2 = city)

// Main RAM window the array scan covers. Live main RAM is 0x08800000..0x0A000000;
// every fighter array observed in live dumps sat at 0x0973xxxx, and the host test
// maps 0x08800000..0x09800000, so the scan deliberately covers that 16 MiB.
constexpr uint32_t RAM_LO         = 0x08800000u;
constexpr uint32_t RAM_HI         = 0x09800000u;
constexpr uint32_t RAM_FULL_HI    = 0x0A000000u;

// ---- fighter identity: the game's own character -> name chain -------------------
// Researched live in PPSSPP (docs/research/dbztt-identity.md). The battle module
// keeps one battle-character definition per fighter in a static pointer table:
// the engine looks a fighter's character up with (&DAT_08b61178)[entity+0x2c]
// (FUN_089e6604), and the definition carries the character id at +0x08 and the
// 0-based fighter slot at +0x0C. Verified live in Free Battle (two battles), the
// WIN/LOSE result screen and Training; menus leave other objects in the same pool
// (no 0x101 marker), so the marker is the liveness gate. Read only in battle and
// result phases; every step fails closed to "Fighter N".
constexpr uint32_t DEF_TABLE      = 0x08B61178u;  // static -> 8 battle-character defs
constexpr int      DEF_TABLE_MAX  = 8;
constexpr uint32_t DEF_MARKER     = 0x04u;        // 0x101 on live battle character defs
constexpr uint32_t DEF_MARKER_VAL = 0x101u;
constexpr uint32_t DEF_CHARID     = 0x08u;        // char id -> CHID_VARIANT byte table
constexpr uint32_t DEF_SLOT       = 0x0Cu;        // 0-based fighter slot (0..3)
constexpr uint32_t CHID_VARIANT   = 0x08A69720u;  // 161-byte table: char id -> variant (255 none)
constexpr uint32_t CHID_TABLE_LEN = 161u;
constexpr uint32_t VAR_MSG        = 0x08A72100u;  // 69-entry variant -> message-id table
constexpr uint32_t VAR_COUNT      = 69u;
constexpr uint32_t MSG_TABLES     = 0x08A78EF8u;  // static array of 16 message-table ptrs
constexpr uint32_t MSG_LANG       = 0x08A78F38u;  // language index
constexpr uint32_t MSG_HDR        = 0x48u;        // offset table after the message header
constexpr size_t   MSG_MAX_LEN    = 32u;          // name buffer (longest name is 22 chars)

// The build fingerprints: resident strings from this EBOOT. A different build (or a
// different disc image) fails closed, exactly like the Dissidia 012 instruction-word
// fingerprint, and the registry falls through without speaking a word.
constexpr uint32_t FP_UI_NAME     = 0x08A73AD0u;
constexpr uint32_t FP_ROSTER      = 0x08C85C82u;
static const char kFpUiName[]     = "40_stage_select_cursor_%02d";

constexpr uint32_t MENU_SENTINEL  = 0x3F800000u;  // float 1.0 in the legacy fixed array

// ---- story scene / cutscene dialogue (live-verified in PPSSPP) -------------------
// Researched live (docs/research/dbztt-story.md). The story text is a message table loaded
// beside the UI table (MSG_TABLES[1] in the measured session: ids 10000..11208, UTF-16LE,
// sequential per scene block). The game's own cutscene UI exposes which line is showing:
//   active layer (0x08B63CD8) +0x40 vtable 0x08AEC540 (field/cutscene screen layer)
//   layer+0x90 -> dialogue node (vtable +0x40 = 0x08AED040)
//     node+0x90  speaker name message id (e.g. 1131 -> "Raditz"; 0 when unnamed)
//     node+0x94  line message id (story table; 0 when no dialogue box is showing)
//     node+0x0C -> link node whose +0x00 is the narration object
//   narration object (+0x40 vtable 0x08AEE2F8, +0x44 vtable 0x08AEF150)
//     +0x98      segment count 0..3 (0 = no narration box, 1..3 = message ids active)
//     +0x74/+0x78/+0x7C  the page's message ids (only the first count are active; the
//                        trailing slots keep stale ids from earlier pages, so read the count)
// ⛔ The node's +0x18 word is NOT the active flag: it read 0x00010000 in one session's
// Raditz line and 0 in a re-entry session's identical line. The line id itself is the
// liveness signal: it is cleared to 0 when the box closes (field, narration pages,
// pause) and holds the story message id while a dialogue box is on screen.
constexpr uint32_t STORY_LAYER_VTABLE = 0x08AEC540u;  // same layer as the field screen
constexpr uint32_t STORY_NODE_OFF     = 0x90u;        // layer -> dialogue node
constexpr uint32_t STORY_NODE_VTABLE  = 0x08AED040u;  // node +0x40
constexpr uint32_t STORY_NODE_NAME    = 0x90u;        // speaker name message id
constexpr uint32_t STORY_NODE_LINE    = 0x94u;        // line message id (0 = no dialogue)
constexpr uint32_t STORY_NODE_LINK    = 0x0Cu;        // -> link node
constexpr uint32_t STORY_NARR_VT1     = 0x08AEE2F8u;  // narration object +0x40
constexpr uint32_t STORY_NARR_VT2     = 0x08AEF150u;  // narration object +0x44
// The class ctor sets +0x94 = 8 (capacity) and the renderer FUN_08ae5e00 loops
// k = 0..count-1 reading +0x74 + k*4, so the page can hold up to 8 segment ids at
// +0x74..+0x90. Live pages measured 1..3; refusing count > 3 dropped a longer page.
constexpr uint32_t STORY_NARR_COUNT   = 0x98u;        // active segment count (capacity 8)
constexpr uint32_t STORY_NARR_CAP     = 8u;           // +0x94 capacity
constexpr uint32_t STORY_NARR_IDS[8]  = { 0x74u, 0x78u, 0x7Cu, 0x80u, 0x84u, 0x88u, 0x8Cu, 0x90u };
constexpr size_t   STORY_TEXT_CAP     = 1000u;
constexpr size_t   STORY_SPEAKER_CAP  = 40u;
// Story message ids measured live: table[1] min 10000, max 11208. The table header is the
// authority; these bounds are only the fallback that classifies a line id as "story-shaped"
// when the table cannot be read, so the reader refuses instead of guessing.
constexpr uint32_t STORY_ID_LO        = 10000u;
constexpr uint32_t STORY_ID_HI        = 11208u;

static uint8_t  R8(uint32_t a)  { return g_host ? g_host->read8(g_host->ctx, a) : 0; }
static uint16_t R16(uint32_t a) { return g_host ? g_host->read16(g_host->ctx, a) : 0; }
static uint32_t R32(uint32_t a) { return g_host ? g_host->read32(g_host->ctx, a) : 0; }
static float    Rf(uint32_t a)  { uint32_t u = R32(a); float f; memcpy(&f, &u, sizeof f); return f; }

static bool InRam(uint32_t a) { return a >= RAM_LO && a < RAM_FULL_HI; }

/// True when the live RAM carries this build's resident strings.
static bool BuildOk(void)
{
    if (!g_host) return false;
    for (size_t i = 0; i < sizeof(kFpUiName); i++) {        // includes the NUL
        if (R8(FP_UI_NAME + (uint32_t) i) != (uint8_t) kFpUiName[i]) return false;
    }
    static const uint16_t kRoster[] = { 'G', 'o', 'k', 'u', 0 };
    for (size_t i = 0; i < sizeof(kRoster) / sizeof(kRoster[0]); i++) {
        if (R16(FP_ROSTER + (uint32_t) (i * 2)) != kRoster[i]) return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// screen phase: the measured signatures only
// ---------------------------------------------------------------------------
enum Phase {
    kPhaseNone = 0,   // nothing measured matches
    kPhaseBattle,     // ctx state 4 + a live four-fighter array
    kPhasePaused,     // ctx state 4 + the 1P pause flag in the live array
    kPhaseResult,     // ctx state 7 + a readable result record
    kPhaseField,      // the field screen layer plus a validated player entity position
    kPhaseMenu,       // the float-1.0 menu/character-select sentinel (legacy array)
    kPhaseInactive,   // every legacy slot reads 0/0 (boot, title, attract, cutscene)
};

struct Fighter {
    uint32_t cur, max, ki, kiMax;
    uint32_t pauseFlag;   // slot +0x610 (checked on slot 0)
    bool populated;
    // World position at slot +0xB0 (float x, y, z), verified LIVE in PPSSPP Free Battle:
    // slots 0..2 moved continuously during play (slot 0 -221,-2,58 -> -157,-66,189 ->
    // -85,-102,335 -> -2,-3,567; slot 2 -4,0,502 -> 6,6,504 while driving the stick)
    // and slot 3 held 0,0,0 (absent in that battle). posOk is false unless the triple is
    // finite, bounded and not all-zero.
    float px, py, pz;
    bool posOk;
};

struct Result {
    bool valid;
    bool win;
    uint32_t health, maxHit, maxDamage, totalScore, points, totalPoints;
};

enum StoryKind {
    kStoryNone = 0,     // no story box on screen
    kStoryDialogue,     // a dialogue box with a line id (+ optional speaker name id)
    kStoryNarration,    // a narration page with 1..3 message ids and no speaker
};

struct StorySnap {
    int state;          // 0 = no story scene, 1 = story box present but unreadable, 2 = live
    StoryKind kind;
    uint32_t lineId;    // primary message id (dialogue line, or narration slot 0)
    uint32_t ids[8];    // active message ids (dialogue: ids[0] = line id)
    int idCount;
    uint32_t nameId;    // speaker name message id (0 = unnamed)
    char speaker[STORY_SPEAKER_CAP];
    char text[STORY_TEXT_CAP];      // decoded line/page (no speaker)
    char spoken[STORY_TEXT_CAP + STORY_SPEAKER_CAP + 8];  // speaker prefix + text
};

// Tutorial / help popup page (the "About Mission" banner over the field map). Live-verified:
// static 0x08AEF84C holds the page object (moves each session: 0x09A71280, 0x09A712C0);
// object+0x40 vtable 0x08A762A8; +0x38C title message id (13 = "About Mission"); +0x388
// body message id (23 = "When a number of missions...", 24 = "Press the START button...").
// An inactive page holds 0 or 0xFFFFFFFF in both fields. Both ids resolve through the UI
// message table (table[0]) with the same folding decoder as story lines.
constexpr uint32_t TUT_PTR       = 0x08AEF84Cu;
constexpr uint32_t TUT_VTABLE    = 0x08A762A8u;
constexpr uint32_t TUT_TITLE_OFF = 0x38Cu;
constexpr uint32_t TUT_BODY_OFF  = 0x388u;
// The same tutorial page object class (vtable 0x08A762A8) is also reached through the
// modal dialog pointer for the IN-BATTLE tutorial (state 3 "About Battle", live-verified):
// title +0x38C = 21, bodies +0x388 = 51..58, page list at +0x84 (0x18 stride), page index
// +0x390, page count +0x384 (8). While it is up TUT_PTR reads 0 and DIALOG_PTR holds it.
constexpr uint32_t TUT_DIALOG_PTR = 0x08B63D14u;
constexpr uint32_t TUT_TOTAL_OFF  = 0x384u;
constexpr uint32_t TUT_PAGE_OFF   = 0x390u;
// The other "About ..." popup class (vtable 0x08A75AD8, e.g. Dragon Walker chapter select's
// "About Trial Adventure") is ALSO reached through DIALOG_PTR (0x08B63D14). Decompiled
// (FUN_08a2ebfc ctor, FUN_08a2f7cc page list, FUN_08a2f264 inline body copy, FUN_08a2fc3c
// draw): page index +0x89C, page count +0x8AC, 8 page records at +0x8B0 stride 0x1C whose
// +0x00 is the title message id (resolved into the title node by the draw) and +0x04 the
// body message id (resolved and copied into the inline UTF-16 buffer at +0x9C). Live:
// title 142 "About Trial Adventure", bodies 143/144/145, count 3, page 0.
constexpr uint32_t POPUP_VTABLE      = 0x08A75AD8u;
constexpr uint32_t POPUP_PAGE_OFF    = 0x89Cu;
constexpr uint32_t POPUP_COUNT_OFF   = 0x8ACu;
constexpr uint32_t POPUP_PAGES_OFF   = 0x8B0u;
constexpr uint32_t POPUP_PAGE_STRIDE = 0x1Cu;
constexpr uint32_t POPUP_PAGES_MAX   = 8u;
constexpr uint32_t POPUP_TITLE_REL   = 0x00u;
constexpr uint32_t POPUP_BODY_REL    = 0x04u;

struct TutorialSnap {
    int state;          // 0 = no tutorial page, 1 = page present but unreadable, 2 = live
    uint32_t titleId;
    uint32_t bodyId;
    int page, pages;    // 0-based page and total pages when the object carries a page list
    char title[128];
    char body[STORY_TEXT_CAP];
};

// Mission objective list (title banner / field objective). Live-verified: the shared UI
// manager object reached from static 0x08A7F708 holds a packed 4-byte list at +0x4230
// (each byte 0 = empty, else message id = 0x41 + byte; count is fixed at 4 via the
// accessor 0x08A82534). The story script adds/removes entries through 0x08A8253C/0x08A825F4
// (decompiled callers FUN_08849e4c "add objective" / FUN_08849cb8 "remove objective"),
// and the field pause banner renders the same list (0x08AD92D4 loop calls 0x08A824C8).
// Measured live: [0x01] -> id 66 "Find Gohan!!" throughout the field, tutorial popup and
// field pause; cleared to 0 during the story cutscenes.
constexpr uint32_t MISSION_MGR_PTR  = 0x08A7F708u;
constexpr uint32_t MISSION_LIST_OFF = 0x4230u;
constexpr uint32_t MISSION_SLOTS    = 4u;
constexpr uint32_t MISSION_ID_BASE  = 0x41u;

struct MissionSnap {
    int state;          // 0 = no mission list, 1 = list present but unreadable, 2 = live
    int count;
    uint32_t ids[MISSION_SLOTS];
    char text[STORY_TEXT_CAP];   // objectives joined " then ", without the "Mission: " prefix
};

// Field HUD numbers (see the F_HUD_* constants). valid is true only when the whole static ->
// manager -> child -> gauge chain validates and every value sits inside its measured bounds.
struct FieldHudSnap {
    bool valid;
    int hp, hpMax;
    int ki, kiMax;
    int senzu;       // senzu gauge current (DW_SENZU_1P / DW_SENZU badges)
    int unionStock;  // union stock gauge current (DW_UNIONSTOCK / BTL_UNION_1P)
    bool active1P, active2P;
};

// Objective marker / bearing (see the OBJ_* and F_WORLD_MGR_* constants).
struct ObjSnap {
    int state;         // 0 = no active marker, 1 = marker active but unreadable, 2 = live
    int dist;          // whole world units from the player entity to the marker
    float bearingDeg;  // degrees clockwise from map north (0 N, 90 E)
    char dir[24];      // 16-point compass word
    // The two validated positions behind the bearing, kept so the cue snapshot does not
    // have to re-read the chain (playerOk/px/py/pz; markerOk/ox/oy/oz).
    bool playerOk;
    float px, py, pz;
    bool markerOk;
    float ox, oy, oz;
};

struct Snapshot {
    Phase phase;
    bool ctxOk;
    uint32_t ctxState, timer;
    uint32_t base;            // scanned fighter array base, 0 when absent
    Fighter f[FIGHTER_SLOTS];
    int populatedCount;
    bool targetValid;
    int target;               // 0-based lock-on target slot
    bool sidesKnown;          // target derived the enemy pair
    int playerPair;           // 0 or 1: slots [pair*2], [pair*2+1] are the player's team
    bool intro;               // ctx state 3: pre-fight intro ("Ready" phase before state 4)
    Result result;
    // Fighter identity: the name the game itself resolved for each occupied slot.
    // nameOk[i] is false whenever any link in the chain was refused, so speech falls
    // back to "Fighter N" and never invents a character.
    char name[FIGHTER_SLOTS][MSG_MAX_LEN];
    bool nameOk[FIGHTER_SLOTS];
    bool posOk;
    float px, py, pz;
    bool fieldScreen;          // the active UI layer is the Dragon Walker field screen
    bool fieldLive;            // fieldScreen && posOk: field live and player position readable
    bool fieldHeadingLive;     // heading measured from the player entity, still fresh
    bool fieldHeadingSeen;     // a heading has been measured at least once this field visit
    float fieldHeadingDeg;     // degrees clockwise from map north (0 N, 90 E)
    uint32_t maxDamageLog, maxHitLog;
    FieldHudSnap fhud;         // Dragon Walker field HUD numbers (see ReadFieldHud)
    ObjSnap obj;               // objective marker bearing (see ReadObjective)
    StorySnap story;           // cutscene / dialogue box state (see ReadStory)
    TutorialSnap tutorial;     // help/tutorial popup page (see ReadTutorial)
    MissionSnap mission;       // mission title/objective list (see ReadMission)
};

static const char* PhaseName(Phase p)
{
    switch (p) {
        case kPhaseBattle:   return "battle";
        case kPhasePaused:   return "paused";
        case kPhaseResult:   return "result";
        case kPhaseField:    return "field";
        case kPhaseMenu:     return "menu";
        case kPhaseInactive: return "inactive";
        default:             return "none";
    }
}

/// A plausible world position triple. Off-field reads zeros, denormals, NaN or
/// exponent garbage (e.g. -2.2e12), so finite, bounded, and not both horizontal
/// axes tiny.
static bool WorldTriple(uint32_t addr, float* x, float* y, float* z)
{
    float a = Rf(addr), b = Rf(addr + 4u), c = Rf(addr + 8u);
    // Measured Dragon Walker world: x/z in the hundreds to low thousands, y between
    // about -25 and a few hundred (altitude). Off-field and transitional states read
    // zeroed axes or scaled values (0, 1592, 50944 was observed live at a field
    // transition), so require BOTH horizontal axes non-tiny and all three bounded:
    // |x|,|z| <= 20000, |y| <= 1000, finite.
    if (!isfinite(a) || !isfinite(b) || !isfinite(c)) return false;
    if (fabsf(a) > 20000.0f || fabsf(c) > 20000.0f || fabsf(b) > 1000.0f) return false;
    if (fabsf(a) < 1.0f || fabsf(c) < 1.0f) return false;
    // The Q7 camera-basis constant (-512, -32, -128) repeats across the same BSS band;
    // reject it so a stray read can never classify as a world position (live-measured: the
    // only fixed triple left in the band on a clean field run, see docs/research/dbztt-field.md).
    if (fabsf(a + 512.0f) < 0.5f && fabsf(b + 32.0f) < 0.5f && fabsf(c + 128.0f) < 0.5f)
        return false;
    *x = a; *y = b; *z = c;
    return true;
}

/// Fighter world position at +0xB0. Live-verified in Free Battle (the triple moved while
/// the player drove and while the CPU fought); rejects non-finite, out-of-arena values and
/// the all-zero triple an absent slot reads.
static bool FighterPos(uint32_t addr, float* x, float* y, float* z)
{
    float a = Rf(addr + OFF_POS), b = Rf(addr + OFF_POS + 4u), c = Rf(addr + OFF_POS + 8u);
    if (!isfinite(a) || !isfinite(b) || !isfinite(c)) return false;
    if (fabsf(a) > 20000.0f || fabsf(c) > 20000.0f || fabsf(b) > 2000.0f) return false;
    if (a == 0.0f && b == 0.0f && c == 0.0f) return false;
    *x = a; *y = b; *z = c;
    return true;
}

/// World distance between two fighters' measured positions (+0xB0), in whole units.
/// False when either fighter is unpopulated or its position is unreadable.
static bool FighterDistance(const Snapshot& s, int a, int b, int* out)
{
    if (a < 0 || a >= FIGHTER_SLOTS || b < 0 || b >= FIGHTER_SLOTS) return false;
    if (!s.f[a].populated || !s.f[b].populated) return false;
    if (!s.f[a].posOk || !s.f[b].posOk) return false;
    float dx = s.f[a].px - s.f[b].px, dy = s.f[a].py - s.f[b].py, dz = s.f[a].pz - s.f[b].pz;
    float d = sqrtf(dx * dx + dy * dy + dz * dz);
    if (!isfinite(d)) return false;
    *out = (int) lroundf(d);
    return true;
}

/// One fighter slot's measured layout. Used by both the scanner and the reader.
static bool SlotPlausible(uint32_t addr, Fighter* out)
{
    if (!InRam(addr) || addr + 0x2C >= RAM_FULL_HI) return false;
    uint32_t cur = R32(addr + OFF_HP_CUR), max = R32(addr + OFF_HP_MAX);
    if (max < 1000u || max > 200000u || cur > max) return false;   // includes 0/0 empty
    uint32_t ki = R32(addr + OFF_KI_CUR), kiMax = R32(addr + OFF_KI_MAX);
    if (kiMax < 50000u || kiMax > 200000u || ki > kiMax) return false;  // measured 100000
    uint32_t asset = R32(addr + OFF_ASSET_PTR);
    if (asset < RAM_LO || asset >= RAM_FULL_HI) return false;       // structural back-link
    // ⚠️ Do NOT require a finite position triple on every slot: the 4P slot's +0xB0
    // holds other data (measured: 0xFFFFFFFF / small ints, not floats) while its
    // HP/ki/asset pointer are valid. Dropping the check still yields exactly ONE
    // chain in every live dump checked (27 dumps), so it costs no false positives
    // and recovers the fourth fighter.
    if (out) { out->cur = cur; out->max = max; out->ki = ki; out->kiMax = kiMax; out->populated = true; }
    return true;
}

static bool ChainOk(uint32_t base)
{
    if (base < RAM_LO + FIGHTER_STRIDE || base + 4u * FIGHTER_STRIDE > RAM_FULL_HI) return false;
    // Manager block directly before slot 0: equal lock target in 0..3, not a fighter slot.
    uint32_t mgr = base - FIGHTER_STRIDE;
    uint32_t t1 = R32(mgr + OFF_TARGET), t2 = R32(mgr + OFF_TARGET_DUP);
    if (t1 != t2 || t1 >= 0x100u) return false;
    if (SlotPlausible(mgr, nullptr)) return false;
    Fighter f[FIGHTER_SLOTS];
    int count = 0; bool anyCur = false;
    for (int k = 0; k < FIGHTER_SLOTS; k++) {
        f[k].populated = SlotPlausible(base + (uint32_t) k * FIGHTER_STRIDE, &f[k]);
        if (f[k].populated) { count++; if (f[k].cur > 0) anyCur = true; }
    }
    if (count < 2 || !anyCur) return false;
    // Each pair holds at least one fighter and the lock target is a populated slot.
    // (Live story battle: slots 0 and 2 populated, slots 1/3 empty, target 2.)
    if (!f[0].populated && !f[1].populated) return false;
    if (!f[2].populated && !f[3].populated) return false;
    if (t1 < (uint32_t) FIGHTER_SLOTS && !f[t1].populated) return false;
    return true;
}

/// Scan main RAM for the live four-fighter array. The array is heap-allocated and
/// moves between battles/sessions (docs/design/dbztt-memory.md: 0x0973E660,
/// 0x0973D260, 0x0973CF20 in three entries), so it is located by its measured
/// layout, not by address. A chain start has no plausible predecessor (the manager
/// block at base - 0x1A90 has 0 HP max) and at least two consecutive slots.
static uint32_t LocateBase(void)
{
    uint32_t best = 0;
    int bestCount = 0;
    for (uint32_t a = RAM_LO + FIGHTER_STRIDE; a + 4u * FIGHTER_STRIDE <= RAM_HI; a += 4u) {
        // The measured manager signature: the lock target pair directly before slot 0,
        // equal and in 0..3, and that block is not itself a fighter slot. This rejects
        // stale arrays and shifted candidates.
        uint32_t mgr = a - FIGHTER_STRIDE;
        uint32_t t1 = R32(mgr + OFF_TARGET), t2 = R32(mgr + OFF_TARGET_DUP);
        if (t1 != t2 || t1 >= 0x100u) continue;
        if (SlotPlausible(mgr, nullptr)) continue;
        // Count populated slots without requiring adjacent ones: the live story battle
        // (1v1, slots 0 and 2 populated, 1/3 at 0 HP) has no adjacent pair, so the old
        // chain-start rule missed it entirely.
        Fighter f[FIGHTER_SLOTS];
        int count = 0; bool anyCur = false;
        for (int k = 0; k < FIGHTER_SLOTS; k++) {
            f[k].populated = SlotPlausible(a + (uint32_t) k * FIGHTER_STRIDE, &f[k]);
            if (f[k].populated) { count++; if (f[k].cur > 0) anyCur = true; }
        }
        if (count < 2 || !anyCur) continue;
        if (!f[0].populated && !f[1].populated) continue;
        if (!f[2].populated && !f[3].populated) continue;
        if (t1 < (uint32_t) FIGHTER_SLOTS && !f[t1].populated) continue;
        if (count > bestCount) { bestCount = count; best = a; if (count == FIGHTER_SLOTS) break; }
    }
    return best;
}

static uint32_t g_baseCache = 0;

static uint32_t CachedBase(void)
{
    if (g_baseCache && ChainOk(g_baseCache)) return g_baseCache;
    g_baseCache = 0;
    uint32_t b = LocateBase();
    if (b) g_baseCache = b;
    return b;
}

static uint32_t ReadCtx(uint32_t* state, uint32_t* timer)
{
    uint32_t ctx = R32(CTX_PTR);
    *state = 0; *timer = 0;
    if (!InRam(ctx)) return 0;
    *state = R32(ctx + CTX_STATE);
    *timer = R32(ctx + CTX_TIMER);
    return ctx;
}

static Result ReadResult(void)
{
    Result r{};
    uint32_t ui = R32(UI_PTR);
    if (!InRam(ui)) return r;
    uint32_t rec = ui + RESULT_OFF;
    if (!InRam(rec) || rec + R_TOTAL_SCORE + 4u >= RAM_FULL_HI) return r;
    uint32_t outcome = R32(rec + R_OUTCOME);
    uint32_t outcomeDup = R32(rec + R_OUTCOME_DUP);
    if (outcome != outcomeDup) return r;
    if (outcome != OUTCOME_LOSE && outcome != OUTCOME_WIN) return r;
    uint32_t health = R32(rec + R_HEALTH);
    uint32_t maxHit = R32(rec + R_MAX_HIT);
    uint32_t maxDmg = R32(rec + R_MAX_DMG);
    uint32_t totalScore = R32(rec + R_TOTAL_SCORE);
    uint32_t points = R32(rec + R_ACQUIRED);
    uint32_t totalPoints = R32(rec + R_TOTAL_PTS);
    if (health > 100u) return r;
    if (maxHit > 100000u || maxDmg > 1000000u || totalScore > 100000000u ||
        points > 1000000u || totalPoints > 100000000u) return r;
    r.valid = true;
    r.win = outcome == OUTCOME_WIN;
    r.health = health; r.maxHit = maxHit; r.maxDamage = maxDmg;
    r.totalScore = totalScore; r.points = points; r.totalPoints = totalPoints;
    return r;
}

/// Resolve one message id through the game's resident message table (the engine's
/// FUN_0883ee74): static 0x08A78EF8[0] points at the loaded table, whose header
/// holds the id range (+2 min, +4 max), per-language base indices (+8, u16 each)
/// and an offset table at +0x48. Returns false (and clears out) on any malformed
/// header, out-of-range id, non-printable byte or empty string.
static bool ResolveMsg(uint32_t id, char* out, size_t cap)
{
    if (out && cap) out[0] = 0;
    if (!g_host || !out || !cap) return false;
    uint32_t t = R32(MSG_TABLES);
    if (!InRam(t) || t + MSG_HDR >= RAM_FULL_HI) return false;
    uint32_t lang = R32(MSG_LANG);
    if (lang > 15u) return false;
    uint32_t lo = R16(t + 2u), hi = R16(t + 4u);
    if (hi < lo || id < lo || id > hi) return false;
    uint32_t base = R16(t + 8u + lang * 4u);
    uint32_t idx = base + (id - lo);
    if (idx > (uint32_t) (hi - lo) + base) return false;
    uint32_t offAddr = t + MSG_HDR + idx * 4u;
    if (!InRam(offAddr) || offAddr + 4u >= RAM_FULL_HI) return false;
    uint32_t s = t + R32(offAddr);
    if (!InRam(s)) return false;
    size_t i = 0;
    for (; i + 1 < cap && i < MSG_MAX_LEN; i++) {
        uint16_t c = R16(s + (uint32_t) (i * 2));
        if (!c) break;
        if (c < 0x20u || c > 0x7Eu) { out[0] = 0; return false; }
        out[i] = (char) c;
    }
    out[i] = 0;
    return i > 0;
}

// ---- story text resolution (the story table is a second message table) ----------
// The engine resolver FUN_0883ee74 scans the same 16-entry pointer array (0x08A78EF8) for a
// table whose id range holds the id; the UI names live in table[0] (0..6209) and the story
// script lines in table[1] (10000..11208, measured live). All links fail closed.
static bool MsgTableValid(uint32_t t, uint32_t* lo, uint32_t* hi)
{
    if (!InRam(t) || t + MSG_HDR + 16u >= RAM_FULL_HI) return false;
    if (R8(t) != 100u) return false;                     // FUN_0883ee18 stores only '*hdr == 100'
    uint32_t l = R16(t + 2u), h = R16(t + 4u);
    if (h < l || (h - l) > 0x4000u) return false;
    uint32_t lang = R32(MSG_LANG);
    if (lang > 15u) return false;
    uint32_t base = R16(t + 8u + lang * 4u);
    uint32_t offAddr = t + MSG_HDR + (base + (h - l)) * 4u;
    if (!InRam(offAddr) || offAddr + 4u >= RAM_FULL_HI) return false;
    if (lo) *lo = l;
    if (hi) *hi = h;
    return true;
}

/// The loaded STORY message table (the one whose ids start in the story range). Found from
/// the header every call: the table pointer moves between boots and the test maps its own.
static bool FindStoryTable(uint32_t* lo, uint32_t* hi)
{
    for (int i = 0; i < 16; i++) {
        uint32_t t = R32(MSG_TABLES + (uint32_t) i * 4u);
        uint32_t l, h;
        if (!MsgTableValid(t, &l, &h)) continue;
        if (l >= STORY_ID_LO && l <= STORY_ID_HI) { if (lo) *lo = l; if (hi) *hi = h; return true; }
    }
    return false;
}

/// Decode a message string as the game stores it: UTF-16LE, NUL-terminated. Line breaks and
/// runs of spaces fold to one space; control units and the ellipsis/registered glyphs the
/// game appends are dropped as spaces; any other non-ASCII unit is UTF-8 encoded so the
/// curly apostrophes in the script stay intelligible. Returns false when the result has no
/// letter or digit (a "……" or punctuation-only line is skipped, never spoken).
static bool DecodeStoryText(uint32_t s, char* out, size_t cap)
{
    if (!out || cap < 2) return false;
    size_t n = 0;
    int alnum = 0;
    for (uint32_t k = 0; k < 400u && n + 5 < cap; k++) {
        uint16_t ch = R16(s + k * 2u);
        if (!ch) break;
        if (ch == '\n' || ch == '\r' || ch == '\t' || ch == ' ' || ch == 0x2026u || ch == 0xAEu) {
            if (n > 0 && out[n - 1] != ' ') out[n++] = ' ';
            continue;
        }
        if (ch < 0x20u || (ch >= 0x7Fu && ch <= 0x9Fu) || (ch >= 0xD800u && ch <= 0xDFFFu)) continue;
        if (ch < 0x7Fu) {
            if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) alnum++;
            out[n++] = (char) ch;
        } else {
            if (ch >= 0xC0u) alnum++;                     // non-ASCII letter/punctuation is text
            if (ch < 0x800u) {
                out[n++] = (char) (0xC0 | (ch >> 6));
                out[n++] = (char) (0x80 | (ch & 0x3F));
            } else {
                out[n++] = (char) (0xE0 | (ch >> 12));
                out[n++] = (char) (0x80 | ((ch >> 6) & 0x3F));
                out[n++] = (char) (0x80 | (ch & 0x3F));
            }
        }
    }
    while (n > 0 && out[n - 1] == ' ') n--;
    out[n] = 0;
    return n > 0 && alnum > 0;
}

/// Resolve an id in the story table only. `out` cleared on refusal.
static bool ResolveStoryLine(uint32_t id, char* out, size_t cap)
{
    if (out && cap) out[0] = 0;
    uint32_t lo, hi;
    if (!FindStoryTable(&lo, &hi) || id < lo || id > hi) return false;
    for (int i = 0; i < 16; i++) {
        uint32_t t = R32(MSG_TABLES + (uint32_t) i * 4u);
        uint32_t l, h;
        if (!MsgTableValid(t, &l, &h)) continue;
        if (id < l || id > h) continue;
        uint32_t lang = R32(MSG_LANG);
        uint32_t base = R16(t + 8u + lang * 4u);
        uint32_t off = R32(t + MSG_HDR + (base + (id - l)) * 4u);
        if (off < MSG_HDR) return false;   // 0 / header-relative offset is not a string
        uint32_t s = t + off;
        if (!InRam(s)) return false;
        return DecodeStoryText(s, out, cap);
    }
    return false;
}

/// Resolve a speaker name id through any loaded message table, strictly: printable ASCII,
/// one line, short. The dialogue node carries a real message id for the nameplate (live:
/// 1131 -> "Raditz", 1109 -> "Goku"); 0 or an unresolvable id means the box is unnamed and
/// we omit the speaker rather than guess.
static bool ResolveSpeakerName(uint32_t id, char* out, size_t cap)
{
    if (out && cap) out[0] = 0;
    if (!id || cap < 2) return false;
    for (int i = 0; i < 16; i++) {
        uint32_t t = R32(MSG_TABLES + (uint32_t) i * 4u);
        uint32_t l, h;
        if (!MsgTableValid(t, &l, &h)) continue;
        if (id < l || id > h) continue;
        uint32_t lang = R32(MSG_LANG);
        uint32_t base = R16(t + 8u + lang * 4u);
        uint32_t off = R32(t + MSG_HDR + (base + (id - l)) * 4u);
        if (off < MSG_HDR) return false;   // 0 / header-relative offset is not a string
        uint32_t s = t + off;
        if (!InRam(s)) return false;
        size_t n = 0;
        for (uint32_t k = 0; k < 40u && n + 1 < cap; k++) {
            uint16_t ch = R16(s + k * 2u);
            if (!ch) break;
            if (ch < 0x20u || ch > 0x7Eu) { out[0] = 0; return false; }  // no newline/non-ASCII in a name
            out[n++] = (char) ch;
        }
        out[n] = 0;
        while (n > 0 && out[n - 1] == ' ') out[--n] = 0;
        return n > 0 && n < 30u;
    }
    return false;
}

/// True when the word is a message id inside the story table (or, if the table is missing,
/// inside the measured id bounds so a live box is reported unreadable).
static bool IsStoryId(uint32_t id)
{
    uint32_t lo, hi;
    if (FindStoryTable(&lo, &hi)) return id >= lo && id <= hi;
    return id >= STORY_ID_LO && id <= STORY_ID_HI;
}

/// Read the live cutscene / dialogue box state (see the constants block above for the
/// measured layout). Fails closed: an active box with an unresolvable or empty line is
/// state 1 ("not readable"), never a guessed line; no box is state 0.
static void ReadStory(StorySnap* st)
{
    memset(st, 0, sizeof *st);
    uint32_t layer = R32(FIELD_LAYER_PTR);
    if (!InRam(layer) || layer + 0x44u >= RAM_FULL_HI) return;
    if (R32(layer + 0x40u) != STORY_LAYER_VTABLE) return;
    uint32_t node = R32(layer + STORY_NODE_OFF);
    if (!InRam(node) || node + 0xA0u >= RAM_FULL_HI) return;
    if (R32(node + 0x40u) != STORY_NODE_VTABLE) return;
    uint32_t link = R32(node + STORY_NODE_LINK);
    if (!InRam(link) || link + 4u >= RAM_FULL_HI) return;
    uint32_t narr = R32(link);
    if (!InRam(narr) || narr + 0xA0u >= RAM_FULL_HI) return;
    if (R32(narr + 0x40u) != STORY_NARR_VT1 || R32(narr + 0x44u) != STORY_NARR_VT2) return;

    uint32_t lineId = R32(node + STORY_NODE_LINE);
    if (lineId != 0) {
        uint32_t nameId = R32(node + STORY_NODE_NAME);
        st->state = 1;                                  // present, assumed unreadable until decoded
        st->kind = kStoryDialogue;
        st->lineId = lineId;
        st->ids[0] = lineId;
        st->idCount = 1;
        st->nameId = nameId;
        if (!ResolveStoryLine(lineId, st->text, sizeof st->text)) return;  // state stays 1
        if (nameId && ResolveSpeakerName(nameId, st->speaker, sizeof st->speaker))
            snprintf(st->spoken, sizeof st->spoken, "%s: %s", st->speaker, st->text);
        else
            snprintf(st->spoken, sizeof st->spoken, "%s", st->text);
        st->state = 2;
        return;
    }

    uint32_t count = R32(narr + STORY_NARR_COUNT);
    if (!count) return;                                  // no narration box: state 0
    st->state = 1;
    st->kind = kStoryNarration;
    if (count > STORY_NARR_CAP) return;                  // the object holds 8 id slots; refuse more
    st->idCount = (int) count;
    size_t n = 0;
    st->text[0] = 0;
    for (uint32_t k = 0; k < count; k++) {
        uint32_t id = R32(narr + STORY_NARR_IDS[k]);
        st->ids[k] = id;
        if (k == 0) st->lineId = id;
        char seg[STORY_TEXT_CAP];
        if (!ResolveStoryLine(id, seg, sizeof seg)) return;  // any bad slot: refuse the page
        if (n) {
            if (n + 1 >= sizeof st->text) return;
            st->text[n++] = ' ';
            st->text[n] = 0;
        }
        int w = snprintf(st->text + n, sizeof st->text - n, "%s", seg);
        if (w < 0 || (size_t) w >= sizeof st->text - n) return;
        n += (size_t) w;
    }
    if (!n) return;
    snprintf(st->spoken, sizeof st->spoken, "%s", st->text);
    st->state = 2;
}

/// Resolve an id through whichever loaded message table holds it (the engine resolver's
/// own rule: first table whose range contains the id), with the flexible story decoder.
static bool ResolveUiLine(uint32_t id, char* out, size_t cap)
{
    if (out && cap) out[0] = 0;
    if (!id || id == 0xFFFFFFFFu) return false;
    for (int i = 0; i < 16; i++) {
        uint32_t t = R32(MSG_TABLES + (uint32_t) i * 4u);
        uint32_t l, h;
        if (!MsgTableValid(t, &l, &h)) continue;
        if (id < l || id > h) continue;
        uint32_t lang = R32(MSG_LANG);
        uint32_t base = R16(t + 8u + lang * 4u);
        uint32_t off = R32(t + MSG_HDR + (base + (id - l)) * 4u);
        if (off < MSG_HDR) return false;   // 0 / header-relative offset is not a string
        uint32_t s = t + off;
        if (!InRam(s)) return false;
        return DecodeStoryText(s, out, cap);
    }
    return false;
}

/// Read the live tutorial/help popup page. Fails closed: no page is state 0; a page whose
/// title or body id cannot be decoded is state 1 (spoken as "Tutorial text not readable.").
static void ReadTutObject(uint32_t obj, TutorialSnap* st)
{
    if (!InRam(obj) || obj + TUT_PAGE_OFF + 4u >= RAM_FULL_HI) return;
    if (R32(obj + 0x40u) != TUT_VTABLE) return;
    uint32_t titleId = R32(obj + TUT_TITLE_OFF);
    uint32_t bodyId = R32(obj + TUT_BODY_OFF);
    if (titleId == 0xFFFFFFFFu) titleId = 0;
    if (bodyId == 0xFFFFFFFFu) bodyId = 0;
    if (!titleId && !bodyId) return;
    st->state = 1;
    st->titleId = titleId;
    st->bodyId = bodyId;
    if (titleId) {
        if (!ResolveUiLine(titleId, st->title, sizeof st->title)) return;
        // keep only the first line of a title (the banner is one line)
        char* nl = strpbrk(st->title, "\r\n");
        if (nl) *nl = 0;
    }
    if (bodyId) {
        if (!ResolveUiLine(bodyId, st->body, sizeof st->body)) return;
    }
    if (!st->title[0] && !st->body[0]) return;
    uint32_t total = R32(obj + TUT_TOTAL_OFF);
    uint32_t page = R32(obj + TUT_PAGE_OFF);
    if (total >= 2u && total <= 16u && page < total) {
        st->pages = (int) total;
        st->page = (int) page;
    }
    st->state = 2;
}

/// Read the page-list popup (vtable 0x08A75AD8) reached through DIALOG_PTR, e.g. the
/// "About Trial Adventure" pages on the Dragon Walker chapter select. Fails closed: no such
/// object is state 0; an object whose page/ids cannot be read is state 1.
static void ReadPopupPages(uint32_t obj, TutorialSnap* st)
{
    if (!InRam(obj) || obj + POPUP_PAGES_OFF + POPUP_PAGES_MAX * POPUP_PAGE_STRIDE >= RAM_FULL_HI) return;
    if (R32(obj + 0x40u) != POPUP_VTABLE) return;
    uint32_t count = R32(obj + POPUP_COUNT_OFF);
    uint32_t page = R32(obj + POPUP_PAGE_OFF);
    if (count < 1u || count > POPUP_PAGES_MAX || page >= count) return;   // not an active popup
    uint32_t rec = obj + POPUP_PAGES_OFF + page * POPUP_PAGE_STRIDE;
    uint32_t titleId = R32(rec + POPUP_TITLE_REL);
    uint32_t bodyId = R32(rec + POPUP_BODY_REL);
    if (titleId == 0xFFFFFFFFu) titleId = 0;
    if (bodyId == 0xFFFFFFFFu) bodyId = 0;
    if (!titleId && !bodyId) return;
    st->state = 1;
    st->titleId = titleId;
    st->bodyId = bodyId;
    if (titleId) {
        if (!ResolveUiLine(titleId, st->title, sizeof st->title)) return;
        char* nl = strpbrk(st->title, "\r\n");
        if (nl) *nl = 0;
    }
    if (bodyId) {
        if (!ResolveUiLine(bodyId, st->body, sizeof st->body)) return;
    }
    if (!st->title[0] && !st->body[0]) return;
    st->pages = (int) count;
    st->page = (int) page;
    st->state = 2;
}

static void ReadTutorial(TutorialSnap* st)
{
    memset(st, 0, sizeof *st);
    ReadTutObject(R32(TUT_PTR), st);
    if (st->state == 0) ReadTutObject(R32(TUT_DIALOG_PTR), st);   // in-battle tutorial popup
    if (st->state == 0) ReadPopupPages(R32(TUT_DIALOG_PTR), st);  // About Trial Adventure popup
}

/// Read the live mission objective list (see constants above). Fails closed: an empty list
/// is state 0; a non-empty list whose entries cannot be decoded is state 1.
static void ReadMission(MissionSnap* st)
{
    memset(st, 0, sizeof *st);
    uint32_t mgr = R32(MISSION_MGR_PTR);
    if (!InRam(mgr) || mgr + MISSION_LIST_OFF + 4u >= RAM_FULL_HI) return;
    uint32_t pack = R32(mgr + MISSION_LIST_OFF);
    for (uint32_t k = 0; k < MISSION_SLOTS; k++) {
        uint32_t b = (pack >> (k * 8u)) & 0xFFu;
        // The game's add (FUN_08a825f4) fills the first empty byte and its remove
        // (FUN_08a8253c) compacts the list, so a live list is packed from byte 0.
        // A non-zero byte after an empty one is a mid-update or stale image: refuse.
        if (!b) {
            for (uint32_t j = k + 1u; j < MISSION_SLOTS; j++)
                if (((pack >> (j * 8u)) & 0xFFu) != 0u) { st->state = 1; return; }
            break;
        }
        st->ids[st->count++] = MISSION_ID_BASE + b;
    }
    if (!st->count) return;
    st->state = 1;
    size_t n = 0;
    for (int k = 0; k < st->count; k++) {
        char seg[STORY_TEXT_CAP];
        if (!ResolveUiLine(st->ids[k], seg, sizeof seg)) return;
        if (n) {
            int w = snprintf(st->text + n, sizeof st->text - n, " then ");
            if (w < 0 || (size_t) w >= sizeof st->text - n) return;
            n += (size_t) w;
        }
        int w = snprintf(st->text + n, sizeof st->text - n, "%s", seg);
        if (w < 0 || (size_t) w >= sizeof st->text - n) return;
        n += (size_t) w;
    }
    st->state = n ? 2 : 1;
}

static const char* CompassWord16(float deg);

/// Read the Dragon Walker field HUD numbers (see the F_HUD_* constants). Fails closed: any
/// broken link (vtable, back-link, slot index, gauge or HP bounds) leaves valid false, and
/// speech then refuses rather than reusing a stale number.
static void ReadFieldHud(FieldHudSnap* st)
{
    memset(st, 0, sizeof *st);
    uint32_t outer = R32(F_HUD_PTR);
    if (!InRam(outer) || outer + F_HUD_MGR_OFF + 0x50u >= RAM_FULL_HI) return;
    if (R32(outer + 0x40u) != F_HUD_VT_OUTER) return;
    uint32_t mgr = outer + F_HUD_MGR_OFF;
    if (R32(mgr + 0x40u) != F_HUD_VT_MGR) return;
    uint32_t arr = R32(mgr + F_HUD_CHILD_ARR);
    if (!InRam(arr) || arr + 8u >= RAM_FULL_HI) return;
    uint32_t active = R32(mgr + F_HUD_ACTIVE);
    if (!InRam(active) || active + 2u >= RAM_FULL_HI) return;
    st->active1P = R8(active) != 0;
    st->active2P = R8(active + 1u) != 0;
    if (!st->active1P) return;                  // no live 1P panel: refuse the numbers
    uint32_t ch = R32(arr);
    if (!InRam(ch) || ch + F_HUD_CHILD_SLOT + 4u >= RAM_FULL_HI) return;
    if (R32(ch + 0x40u) != F_HUD_VT_CHILD) return;
    if (R32(ch + F_HUD_CHILD_MGR) != mgr) return;
    if (R32(ch + F_HUD_CHILD_SLOT) != 0u) return;
    uint32_t hp = R32(ch + F_HUD_HP_CUR), hpMax = R32(ch + F_HUD_HP_MAX);
    if (hpMax < 1u || hpMax > 1000000u || hp > hpMax) return;
    uint32_t gS = R32(mgr + F_HUD_GAUGE_SENZU);
    uint32_t gK = R32(mgr + F_HUD_GAUGE_KI);
    uint32_t gU = R32(mgr + F_HUD_GAUGE_UNION);
    if (!InRam(gS) || !InRam(gK) || !InRam(gU)) return;
    if (gS + F_GAUGE_CUR + 8u >= RAM_FULL_HI) return;
    if (gK + F_GAUGE_CUR + 8u >= RAM_FULL_HI) return;
    if (gU + F_GAUGE_CUR + 8u >= RAM_FULL_HI) return;
    uint32_t senzu = R32(gS + F_GAUGE_CUR), senzuMax = R32(gS + F_GAUGE_MAX);
    uint32_t ki = R32(gK + F_GAUGE_CUR), kiMax = R32(gK + F_GAUGE_MAX);
    uint32_t uni = R32(gU + F_GAUGE_CUR), uniMax = R32(gU + F_GAUGE_MAX);
    if (senzuMax < 1u || senzuMax > 99u || senzu > senzuMax) return;
    if (kiMax < 1u || kiMax > 100000u || ki > kiMax) return;
    if (uniMax < 1u || uniMax > 10000000u || uni > uniMax) return;
    st->hp = (int) hp; st->hpMax = (int) hpMax;
    st->ki = (int) ki; st->kiMax = (int) kiMax;
    st->senzu = (int) senzu;
    st->unionStock = (int) uni;
    st->valid = true;
}

/// The player entity through the world manager: class vtable check plus a bounded position
/// triple at +0x14/+0x18/+0x1C. Source of the field position and measured heading (spoken
/// and cue snapshot) and of the objective bearing's player coordinate.
static bool ReadPlayerPos(float* x, float* y, float* z)
{
    uint32_t wm = R32(F_WORLD_MGR_PTR);
    if (!InRam(wm) || wm + F_WM_PLAYER + 4u >= RAM_FULL_HI) return false;
    uint32_t pe = R32(wm + F_WM_PLAYER);
    if (!InRam(pe) || pe + F_ENT_POS + 12u >= RAM_FULL_HI) return false;
    if (R32(pe + F_ENT_VTABLE) != F_ENT_PLAYER_VT) return false;
    return WorldTriple(pe + F_ENT_POS, x, y, z);
}

/// Read the field objective marker and the player entity position, then derive the bearing
/// and distance. The marker position is live only while the shared UI manager byte at
/// +0xA8F0 is 1 and all four floats are plausible; the player position comes from the
/// player entity reached through the world manager (validated by its class vtable). Any
/// gap leaves state 1 (active but unreadable) or 0 (no marker) so speech never guesses.
/// The player entity is read first and kept even when no marker is active (playerOk), so
/// the cue snapshot can track the player's heading on every field frame.
static void ReadObjective(ObjSnap* st)
{
    memset(st, 0, sizeof *st);
    float px = 0, py = 0, pz = 0;
    if (ReadPlayerPos(&px, &py, &pz)) {
        st->playerOk = true; st->px = px; st->py = py; st->pz = pz;
    }
    uint32_t mgr = R32(MISSION_MGR_PTR);
    if (!InRam(mgr) || mgr + OBJ_ACTIVE_OFF + 1u >= RAM_FULL_HI) return;
    if (R8(mgr + OBJ_ACTIVE_OFF) != 1u) return;       // no active marker: state 0
    st->state = 1;                                     // active until both positions prove
    float ox, oy, oz;
    if (!WorldTriple(mgr + OBJ_POS_OFF, &ox, &oy, &oz)) return;
    st->markerOk = true; st->ox = ox; st->oy = oy; st->oz = oz;
    if (!st->playerOk) return;
    float dx = ox - px, dz = oz - pz;
    float d = sqrtf(dx * dx + dz * dz);
    if (!isfinite(d)) return;
    float deg = atan2f(dx, -dz) * 57.29578f;
    if (deg < 0.0f) deg += 360.0f;
    st->dist = (int) lroundf(d);
    st->bearingDeg = deg;
    snprintf(st->dir, sizeof st->dir, "%s", CompassWord16(deg));
    st->state = 2;
}

static int g_storyBlockGen = 0;   // bumped on attach / scene entry to drop the run cache

/// Locate the contiguous story-script run that CONTAINS `id` and report the line's 1-based
/// position and the run length ("line N of M"). The story message ids are stored in order in
/// the loaded chapter script (measured live: a copy at 0x08ffa03c..0x08fff6b0 holds
/// 10907..11062, and a second copy at 0x08f9ecfc holds the same run). We scan main RAM for
/// aligned u32 words in the story table's id range and split them into runs of consecutive
/// ascending ids; the longest run containing the current id wins. Cached until the id leaves
/// the run or the table range changes.
/// True when the 4 bytes directly before `addr` are the event-script VM's push-message
/// record header (op 0, flags 0x0C, argc 1). The loaded chapter script stores every story
/// line as `00 0C 01 00 <id>`; requiring the header keeps coincidental in-range words (the
/// dialogue node's own +0x94 line id, heap values landing in the table range) from being
/// counted as script lines, and a single validated push is a real script line rather than
/// a stray word.
static bool StoryIdRecord(uint32_t addr)
{
    if (addr < RAM_LO + 4u) return false;
    return R8(addr - 4u) == 0x00u && R8(addr - 3u) == 0x0Cu && R16(addr - 2u) == 1u;
}

/// Locate the chapter-script runs of validated push-message records that CONTAIN `id` and
/// report the line's 1-based position and the run length ("line N of M"). Runs are formed
/// only from record-validated message pushes (StoryIdRecord) with ascending consecutive
/// ids; non-record words between records are ignored. Every run containing `id` must agree
/// on (N, M): the loaded chapter is normally resident twice (two identical copies of the
/// script, which agree); if two different blocks reuse the same id with different numbers,
/// or more than 16 runs claim it, the number is refused rather than guessed. The cache is
/// re-validated at three stored anchors on every use, so a reloaded chapter or a moved
/// script copy rescans instead of answering from a stale block.
static bool StoryBlock(uint32_t id, uint32_t* outLo, uint32_t* outHi, int* outN, int* outM)
{
    uint32_t tlo, thi;
    if (!FindStoryTable(&tlo, &thi)) return false;
    if (id < tlo || id > thi) return false;
    static bool cacheOk = false;
    static int cGen = -1;
    static uint32_t cTlo = 0, cThi = 0;
    static uint32_t cLo = 0, cHi = 0;
    static uint32_t cFirst = 0, cLast = 0, cHit = 0;
    static int cN = 0, cM = 0;
    if (cacheOk && cGen == g_storyBlockGen && cTlo == tlo && cThi == thi) {
        if (StoryIdRecord(cHit) && R32(cHit) == id &&
            StoryIdRecord(cFirst) && R32(cFirst) == cLo &&
            StoryIdRecord(cLast) && R32(cLast) == cHi) {
            if (outLo) *outLo = cLo;
            if (outHi) *outHi = cHi;
            if (outN) *outN = cN;
            if (outM) *outM = cM;
            return cM >= 2;
        }
        cacheOk = false;
    }
    struct RunCand { uint32_t lo, hi, first, last, hit, prevAddr; int n, m; };
    constexpr int kMaxCand = 16;
    RunCand cand[kMaxCand];
    int ncand = 0;
    bool overflow = false;
    uint32_t runStart = 0, runFirst = 0, prevAddr = 0, prev = 0, hitAddr = 0;
    int runLen = 0, nAtHit = 0;
    bool inRun = false, runHasId = false;
    for (uint32_t a = RAM_LO + 4u; a + 4u <= RAM_HI; a += 4u) {
        uint32_t v = R32(a);
        if (v < tlo || v > thi) continue;   // other script words sit between the ids
        if (!StoryIdRecord(a)) continue;    // an in-range word that is not a message push
        if (inRun && v == prev + 1u) {
            runLen++;
        } else {
            if (inRun && runHasId) {
                if (ncand < kMaxCand) {
                    cand[ncand++] = { runStart, prev, runFirst, prevAddr, hitAddr, prevAddr, nAtHit, runLen };
                } else {
                    overflow = true;
                }
            }
            runStart = v; runFirst = a; runLen = 1; runHasId = false;
        }
        inRun = true; prev = v; prevAddr = a;
        if (v == id) { runHasId = true; hitAddr = a; nAtHit = runLen; }
    }
    if (inRun && runHasId) {
        if (ncand < kMaxCand) {
            cand[ncand++] = { runStart, prev, runFirst, prevAddr, hitAddr, prevAddr, nAtHit, runLen };
        } else {
            overflow = true;
        }
    }
    // A single push is not a sequence (the talk-event lines and one-line blocks would read
    // "line 1 of 1"), and disagreement or overflow means the block cannot be identified.
    if (overflow || ncand == 0) { cacheOk = false; return false; }
    for (int k = 1; k < ncand; k++) {
        if (cand[k].n != cand[0].n || cand[k].m != cand[0].m) { cacheOk = false; return false; }
    }
    if (cand[0].m < 2) { cacheOk = false; return false; }
    cGen = g_storyBlockGen;
    cTlo = tlo; cThi = thi;
    cLo = cand[0].lo; cHi = cand[0].hi;
    cFirst = cand[0].first; cLast = cand[0].last; cHit = cand[0].hit;
    cN = cand[0].n; cM = cand[0].m;
    cacheOk = true;
    if (outLo) *outLo = cLo;
    if (outHi) *outHi = cHi;
    if (outN) *outN = cN;
    if (outM) *outM = cM;
    return true;
}

/// Read the four fighter slots' character names from the game's battle-character
/// definitions. Only called for battle and result phases. A definition must carry
/// the live marker 0x101; the character id must map through the byte table to a
/// variant < 69 (255 = no character), and the variant through the static 69-entry
/// message-id table to a resolvable name. Any refusal, or two definitions claiming
/// the same slot, leaves that slot unnamed (spoken as "Fighter N").
static void ReadLineup(Snapshot* s)
{
    bool seen[FIGHTER_SLOTS] = { false, false, false, false };
    for (int i = 0; i < DEF_TABLE_MAX; i++) {
        uint32_t p = R32(DEF_TABLE + (uint32_t) i * 4u);
        if (!p) continue;
        if (!InRam(p) || p + DEF_SLOT + 4u >= RAM_FULL_HI) continue;
        if (R32(p + DEF_MARKER) != DEF_MARKER_VAL) continue;   // pool/UI object, not a def
        uint32_t slot = R32(p + DEF_SLOT);
        if (slot >= (uint32_t) FIGHTER_SLOTS) continue;
        uint32_t charId = R32(p + DEF_CHARID);
        if (charId >= CHID_TABLE_LEN) continue;
        uint8_t variant = R8(CHID_VARIANT + charId);
        if (variant >= VAR_COUNT) continue;                    // 255 = no character
        uint32_t msg = R32(VAR_MSG + (uint32_t) variant * 4u);
        char name[MSG_MAX_LEN];
        if (!ResolveMsg(msg, name, sizeof name)) continue;
        if (seen[slot]) {                                      // ambiguous: refuse the slot
            s->nameOk[slot] = false;
            s->name[slot][0] = 0;
            continue;
        }
        seen[slot] = true;
        snprintf(s->name[slot], sizeof s->name[slot], "%s", name);
        s->nameOk[slot] = true;
    }
}

// Field heading tracker: anchor-based so a per-frame poll (0.8 units/frame) still accumulates
// a real displacement before it commits to a heading. It rides the validated player entity
// (ReadPlayerPos: world manager -> +0x78 -> vtable 0x08AEA6C0 -> +0x14), the same source
// as the spoken position and the cue heading; the old 0x08B6A08C triple is never used.
// One tracker feeds both the spoken heading and the cue snapshot's relative bearing.
static bool     g_entHaveAnchor = false;
static float    g_entAnchorX = 0, g_entAnchorZ = 0;
static float    g_entHeadingDeg = 0;
static bool     g_entHeadingLive = false;
static uint64_t g_entHeadingStamp = 0;

static void ResetEntityHeading(void)
{
    g_entHaveAnchor = false;
    g_entAnchorX = g_entAnchorZ = 0;
    g_entHeadingDeg = 0;
    g_entHeadingLive = false;
    g_entHeadingStamp = 0;
}

/// Update the cue heading from a validated player entity position. Commits a heading after
/// FIELD_HEADING_MIN_MOVE of displacement (at rest the position jitters, and a heading
/// from jitter is a random direction delivered with confidence); the heading goes stale
/// FIELD_HEADING_STALE_MS after the last commit and a stale heading must be reported as
/// stale rather than pointing confidently.
static void UpdateEntityHeading(float px, float pz)
{
    uint64_t now = g_host ? g_host->now_ms : 0;
    if (!g_entHaveAnchor) {
        g_entAnchorX = px; g_entAnchorZ = pz;
        g_entHaveAnchor = true;
    }
    float dx = px - g_entAnchorX, dz = pz - g_entAnchorZ;
    if (sqrtf(dx * dx + dz * dz) >= FIELD_HEADING_MIN_MOVE) {
        float deg = atan2f(dx, -dz) * 57.29578f;        // map axes: x east, z south, north = -z
        if (deg < 0.0f) deg += 360.0f;
        g_entHeadingDeg = deg;
        g_entHeadingStamp = now;
        g_entHeadingLive = true;
        g_entAnchorX = px; g_entAnchorZ = pz;
    } else {
        g_entHeadingLive = g_entHeadingStamp != 0 &&
                           (now - g_entHeadingStamp) < FIELD_HEADING_STALE_MS;
    }
}

static void ResetFieldTracker(void)
{
    ResetEntityHeading();
}

/// Degrees clockwise from map north: the map axes are x east, z south (a right-handed pair
/// with y up), so north = -z.
static const char* CompassWord(float deg)
{
    static const char* const kNames[8] = {
        "north", "north-east", "east", "south-east",
        "south", "south-west", "west", "north-west"
    };
    int i = (int) floorf((deg + 22.5f) / 45.0f);
    i %= 8;
    if (i < 0) i += 8;
    return kNames[i];
}

/// The finer 16-point compass used for the objective bearing ("objective 120 units
/// northeast" stays readable while a bearing a few degrees off a 45-degree boundary does
/// not collapse onto the wrong side of the 8-point grid).
static const char* CompassWord16(float deg)
{
    static const char* const kNames[16] = {
        "north", "north-northeast", "northeast", "east-northeast",
        "east", "east-southeast", "southeast", "south-southeast",
        "south", "south-southwest", "southwest", "west-southwest",
        "west", "west-northwest", "northwest", "north-northwest"
    };
    int i = (int) floorf((deg + 11.25f) / 22.5f);
    i %= 16;
    if (i < 0) i += 16;
    return kNames[i];
}

static void ReadSnapshot(Snapshot* s)
{
    memset(s, 0, sizeof *s);
    uint32_t state = 0, timer = 0;
    uint32_t ctx = ReadCtx(&state, &timer);
    s->ctxOk = ctx != 0;
    s->ctxState = state;
    s->timer = timer;
    s->playerPair = 0;

    // Legacy fixed-array signals (menu sentinel / all-zero inactive). They are
    // never a battle classification any more: the live array moves.
    bool anySentinel = false, legacyAllZero = true;
    for (int i = 0; i < FIGHTER_SLOTS; i++) {
        uint32_t b = FIGHTER_BASE + (uint32_t) i * FIGHTER_STRIDE;
        uint32_t vals[4] = { R32(b + OFF_HP_CUR), R32(b + OFF_HP_MAX),
                             R32(b + OFF_KI_CUR), R32(b + OFF_KI_MAX) };
        for (int k = 0; k < 4; k++) {
            if (vals[k]) legacyAllZero = false;
            if (vals[k] == MENU_SENTINEL) anySentinel = true;
        }
    }

    // Battle / paused / result only from the game's own battle context. State 3 is the
    // pre-fight intro: the same battle state with the fighters placed, before state 4
    // starts the fight (measured live in Training: state 3 for ~1.7 s, then 4).
    if (s->ctxOk && (state == STATE_FIGHT || state == STATE_INTRO)) {
        s->intro = state == STATE_INTRO;
        uint32_t base = CachedBase();
        s->base = base;
        if (base) {
            for (int i = 0; i < FIGHTER_SLOTS; i++) {
                uint32_t b = base + (uint32_t) i * FIGHTER_STRIDE;
                Fighter f{};
                if (SlotPlausible(b, &f)) {
                    f.pauseFlag = R32(b + OFF_PAUSE_FLAG);
                    f.posOk = FighterPos(b, &f.px, &f.py, &f.pz);
                    s->f[i] = f;
                    s->populatedCount++;
                } else {
                    f.populated = false;
                    s->f[i] = f;
                }
            }
            s->f[0].pauseFlag = R32(base + OFF_PAUSE_FLAG);
            if (s->populatedCount >= 2) {
                // Lock-on target: the manager block before slot 0, equal 0..3 pair.
                uint32_t mgr = base - FIGHTER_STRIDE;
                uint32_t t1 = R32(mgr + OFF_TARGET), t2 = R32(mgr + OFF_TARGET_DUP);
                if (t1 == t2 && t1 < (uint32_t) FIGHTER_SLOTS && s->f[t1].populated) {
                    s->targetValid = true;
                    s->target = (int) t1;
                    // The game locks the player onto an ENEMY. Teams are the adjacent
                    // pairs (0,1) and (2,3); the other pair is the player's.
                    int enemyPair = s->target / 2;
                    s->playerPair = 1 - enemyPair;
                    s->sidesKnown = true;
                    // Story-battle arrangement guard: the live story-battle read put the
                    // fighting pair in slots 2/3 with 0/1 at 0 HP, so the target-derived
                    // pair can invert there. When the derived player pair is wiped while
                    // the other pair is alive, refuse to name the teams rather than call
                    // the dead pair "your team".
                    auto pairAlive = [&](int pair) {
                        int first = pair * 2;
                        return (s->f[first].populated && s->f[first].cur > 0) ||
                               (s->f[first + 1].populated && s->f[first + 1].cur > 0);
                    };
                    auto pairHasPos = [&](int pair) {
                        int first = pair * 2;
                        return (s->f[first].populated && s->f[first].posOk) ||
                               (s->f[first + 1].populated && s->f[first + 1].posOk);
                    };
                    if (!pairAlive(s->playerPair) && !pairHasPos(s->playerPair) &&
                        pairAlive(1 - s->playerPair))
                        s->sidesKnown = false;
                }
                s->phase = (s->f[0].pauseFlag == 8u) ? kPhasePaused : kPhaseBattle;
                if (s->phase == kPhaseBattle || s->phase == kPhasePaused) ReadLineup(s);
            }
        }
    } else if (s->ctxOk && state == STATE_RESULT) {
        s->result = ReadResult();
        if (s->result.valid) {
            s->phase = kPhaseResult;
            // The fighter array and its manager target survive onto the result screen
            // (measured live at state 7), so re-derive the sides the same way as in
            // battle and let the result line name both teams.
            uint32_t base = CachedBase();
            if (base) {
                s->base = base;
                for (int i = 0; i < FIGHTER_SLOTS; i++) {
                    Fighter f{};
                    if (SlotPlausible(base + (uint32_t) i * FIGHTER_STRIDE, &f)) {
                        f.posOk = FighterPos(base + (uint32_t) i * FIGHTER_STRIDE, &f.px, &f.py, &f.pz);
                        s->f[i] = f;
                        s->populatedCount++;
                    }
                }
                uint32_t mgr = base - FIGHTER_STRIDE;
                uint32_t t1 = R32(mgr + OFF_TARGET), t2 = R32(mgr + OFF_TARGET_DUP);
                if (t1 == t2 && t1 < (uint32_t) FIGHTER_SLOTS) {
                    s->targetValid = true;
                    s->target = (int) t1;
                    s->playerPair = 1 - (int) (t1 / 2);
                    s->sidesKnown = true;
                }
            }
            ReadLineup(s);
        }
    }

    s->maxDamageLog = R32(BATTLE_STATS + OFF_MAX_DAMAGE);
    s->maxHitLog    = R32(BATTLE_STATS + OFF_MAX_HIT);
    s->posOk = ReadPlayerPos(&s->px, &s->py, &s->pz);
    {
        uint32_t layer = R32(FIELD_LAYER_PTR);
        s->fieldScreen = InRam(layer) && layer + 0x44u < RAM_FULL_HI &&
                         R32(layer + 0x40u) == FIELD_VTABLE;
        s->fieldLive = s->fieldScreen && s->posOk;
        if (s->fieldScreen) {
            if (s->posOk) {
                // Position and spoken heading ride the validated player entity; the cue
                // snapshot's relative bearing uses the same tracker. Leaving the field
                // resets it so a later field visit cannot inherit an anchor.
                UpdateEntityHeading(s->px, s->pz);
                s->fieldHeadingLive = g_entHeadingLive;
                s->fieldHeadingSeen = g_entHeadingStamp != 0;
                s->fieldHeadingDeg = g_entHeadingDeg;
            }
            ReadFieldHud(&s->fhud);
            ReadObjective(&s->obj);
        } else {
            ResetEntityHeading();
        }
    }

    if (s->phase == kPhaseNone) {
        if (s->fieldLive)      s->phase = kPhaseField;
        else if (anySentinel)  s->phase = kPhaseMenu;
        else if (legacyAllZero) s->phase = kPhaseInactive;
        else                   s->phase = kPhaseNone;
    }
    // A result state with an unreadable record is a refusal, not "not in a battle".
    if (s->ctxOk && state == STATE_RESULT && !s->result.valid && s->phase == kPhaseInactive)
        s->phase = kPhaseNone;

    // The cutscene / dialogue box is a child of the field screen layer, so read it after the
    // field phase and let the story watch take precedence over generic screen chatter.
    ReadStory(&s->story);
    ReadTutorial(&s->tutorial);
    ReadMission(&s->mission);
}

// ---------------------------------------------------------------------------
// speech
// ---------------------------------------------------------------------------
static void SayKey(const char* text, const char* group, oga::Priority prio, const char* dedupKey);
static void Say(const char* text, const char* group, oga::Priority prio)
{
    SayKey(text, group, prio, nullptr);
}

/// Same as Say, with an explicit dedup key so repeated scene entries can speak the same
/// line id again (the key carries the scene serial) while identical frames stay collapsed.
static void SayKey(const char* text, const char* group, oga::Priority prio, const char* dedupKey)
{
    if (!text || !*text || !g_host) return;
    if (g_host->announce_q) {
        oga::Announcement a{};
        a.text = text;
        a.priority = prio;
        a.group = group;
        a.dedup_key = dedupKey;
        a.expiry_ms = oga::kAnnounceDefault;
        a.min_interval_ms = oga::kAnnounceDefault;
        a.player = -1;
        oga::announce(g_host->announce_q, a, g_host->now_ms);
    } else if (g_host->speak) {
        // Host-test stubs (and hosts that predate the queue) speak synchronously.
        g_host->speak(g_host->ctx, text, prio == oga::Priority::High);
    }
}

/// Log-mapped pitch from a health fraction (fraction 1 = hi, 0 = lo; the midpoint lands
/// on the geometric mean), the same mapping the Birth by Sleep health beeps use.
static float HealthPitch(float lo, float hi, uint32_t cur, uint32_t max)
{
    float frac = max ? (float) cur / (float) max : 0.0f;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    return lo * powf(hi / lo, frac);
}

static unsigned Percent(uint32_t cur, uint32_t max)
{
    if (!max) return 0;
    unsigned long long p = (unsigned long long) cur * 100ull / (unsigned long long) max;
    return p > 100 ? 100u : (unsigned)p;
}

/// Append text to a line buffer, never past the end. Returns the new length.
static size_t Append(char* buf, size_t cap, size_t n, const char* fmt, ...)
{
    if (n >= cap) return n;
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(buf + n, cap - n, fmt, ap);
    va_end(ap);
    if (w < 0) return n;
    n += (size_t) w;
    return n < cap ? n : cap - 1;
}

static void Coord(char* out, size_t cap, float v)
{
    long r = lroundf(v);
    if (r < 0) snprintf(out, cap, "minus %ld", -r);
    else snprintf(out, cap, "%ld", r);
}

/// The field HUD numbers and the objective bearing, appended to a field answer when they
/// are proven live; on Status (withRefusals) an unreadable HUD or marker is named instead
/// of being left as silence the player cannot interpret.
static void AppendFieldExtras(const Snapshot& s, char* out, size_t cap, size_t* n, bool withRefusals)
{
    if (s.fhud.valid) {
        *n = Append(out, cap, *n, " Health %d of %d.", s.fhud.hp, s.fhud.hpMax);
        *n = Append(out, cap, *n, " Ki %d of %d.", s.fhud.ki, s.fhud.kiMax);
        *n = Append(out, cap, *n, " Senzu %d.", s.fhud.senzu);
        *n = Append(out, cap, *n, " Union stock %d.", s.fhud.unionStock);
    } else if (withRefusals) {
        *n = Append(out, cap, *n, " Field HUD not readable.");
    }
    if (s.obj.state == 2)
        *n = Append(out, cap, *n, " Objective %d units %s.", s.obj.dist, s.obj.dir);
    else if (s.obj.state == 1 && withRefusals)
        *n = Append(out, cap, *n, " Objective unreadable.");
}

/// The Dragon Walker field answer: where the player is, then which way they are moving.
/// Direction is MEASURED from recent movement (the game stores no facing) and reported as
/// a compass word rather than raw degrees; a stale heading is named as stale instead of
/// being repeated with confidence. withRefusals adds the refusals for values the reader
/// cannot prove (HUD numbers, objective marker) so a player never wonders whether they
/// were read.
static void BuildFieldLine(const Snapshot& s, char* out, size_t cap, bool withRefusals)
{
    char x[24], y[24], z[24];
    Coord(x, sizeof x, s.px);
    Coord(y, sizeof y, s.py);
    Coord(z, sizeof z, s.pz);
    size_t n = (size_t) snprintf(out, cap, "Dragon Walker. Position X %s, Y %s, Z %s. ", x, y, z);
    if (s.fieldHeadingLive)
        n = Append(out, cap, n, "Moving %s.", CompassWord(s.fieldHeadingDeg));
    else if (s.fieldHeadingSeen)
        n = Append(out, cap, n, "Direction stale. Move to refresh.");
    else
        n = Append(out, cap, n, "Not moving.");
    AppendFieldExtras(s, out, cap, &n, withRefusals);
}

// ---------------------------------------------------------------------------
// battle phrasing
// ---------------------------------------------------------------------------
static bool IsPlayerPair(const Snapshot& s, int i)
{
    return s.sidesKnown && (i / 2) == s.playerPair;
}

/// Distance from the player's active fighter to the lock-on target, when both positions are
/// readable. Returns false (refusal) when either is not.
static bool ActiveToTargetDistance(const Snapshot& s, int* out)
{
    if (!s.sidesKnown || !s.targetValid) return false;
    return FighterDistance(s, s.playerPair * 2, s.target, out);
}

/// The spoken label for a fighter: the name the game resolved for its slot when the
/// whole chain held, else the honest slot number ("Fighter N"). Never invents a name.
static void FighterLabel(const Snapshot& s, int i, char* out, size_t cap)
{
    if (i >= 0 && i < FIGHTER_SLOTS && s.nameOk[i] && s.name[i][0])
        snprintf(out, cap, "%s", s.name[i]);
    else
        snprintf(out, cap, "Fighter %d", i + 1);
}

/// Role suffix for a fighter in a line ("active", "partner", "enemy"), empty when
/// the sides are not identified.
static const char* RoleWord(const Snapshot& s, int i)
{
    if (!s.sidesKnown) return "";
    int first = s.playerPair * 2;
    if (i == first) return "active";
    if (i == first + 1) return "partner";
    return "enemy";
}

static bool TeamLine(const Snapshot& s, bool percents, char* out, size_t cap, size_t* n)
{
    // "Your team: Vegeta, 98 percent, active. Dr. Gero, 57 percent, partner. "
    // "Enemy team: Android #19, 98 percent. Saibamen, 26 percent."
    // (Unresolved slots speak as "Fighter N".)
    const char* names[2] = { "Your team: ", "Enemy team: " };
    int enemyPair = 1 - s.playerPair;
    for (int team = 0; team < 2; team++) {
        int pair = team == 0 ? s.playerPair : enemyPair;
        *n = Append(out, cap, *n, "%s", names[team]);
        bool first = true;
        for (int k = 0; k < 2; k++) {
            int i = pair * 2 + k;
            if (!s.f[i].populated) continue;
            unsigned pct = Percent(s.f[i].cur, s.f[i].max);
            const char* role = (s.sidesKnown && (i / 2) == s.playerPair) ? RoleWord(s, i) : "";
            char label[MSG_MAX_LEN + 8];
            FighterLabel(s, i, label, sizeof label);
            if (!first) *n = Append(out, cap, *n, " ");
            first = false;
            if (percents) {
                if (s.sidesKnown && i == s.playerPair * 2 + 1 && s.f[i].cur == 0) {
                    *n = Append(out, cap, *n, "%s, partner down.", label);
                } else {
                    *n = Append(out, cap, *n, "%s, %u percent%s%s.", label, pct,
                                role[0] ? ", " : "", role);
                }
            } else {
                *n = Append(out, cap, *n, "%s%s%s.", label,
                            role[0] ? ", " : "", role);
            }
        }
        if (first) *n = Append(out, cap, *n, "none.");
        *n = Append(out, cap, *n, " ");
    }
    return true;
}

static void TimerWords(const Snapshot& s, char* out, size_t cap, size_t* n)
{
    if (s.timer == TIMER_INFINITE) *n = Append(out, cap, *n, "No time limit.");
    else *n = Append(out, cap, *n, "%u seconds left.", s.timer);
}

static void BuildWhereLine(const Snapshot& s, char* line, size_t cap)
{
    size_t n = 0;
    char lbl[MSG_MAX_LEN + 8];
    if (!s.sidesKnown) {
        n = Append(line, cap, n, "Battle.");
        for (int i = 0; i < FIGHTER_SLOTS; i++) {
            if (!s.f[i].populated) continue;
            FighterLabel(s, i, lbl, sizeof lbl);
            n = Append(line, cap, n, " %s, %u percent.", lbl,
                       Percent(s.f[i].cur, s.f[i].max));
        }
        n = Append(line, cap, n, " Teams not identified. ");
        TimerWords(s, line, cap, &n);
        return;
    }
    n = Append(line, cap, n, "Battle. ");
    TeamLine(s, true, line, cap, &n);
    if (s.targetValid) {
        FighterLabel(s, s.target, lbl, sizeof lbl);
        n = Append(line, cap, n, "Locked on %s. ", lbl);
        int d = 0;
        if (ActiveToTargetDistance(s, &d)) n = Append(line, cap, n, "Distance %d. ", d);
    }
    TimerWords(s, line, cap, &n);
}

static void BuildStatusLine(const Snapshot& s, char* line, size_t cap)
{
    size_t n = 0;
    char lbl[MSG_MAX_LEN + 8];
    n = Append(line, cap, n, "Battle. ");
    for (int i = 0; i < FIGHTER_SLOTS; i++) {
        if (!s.f[i].populated) continue;
        const char* role = RoleWord(s, i);
        FighterLabel(s, i, lbl, sizeof lbl);
        n = Append(line, cap, n, "%s%s%s: %u of %u health, %u of %u ki.",
                   lbl, role[0] ? ", " : "", role, s.f[i].cur, s.f[i].max,
                   s.f[i].ki, s.f[i].kiMax);
        n = Append(line, cap, n, " ");
    }
    if (s.targetValid) {
        FighterLabel(s, s.target, lbl, sizeof lbl);
        n = Append(line, cap, n, "Locked on %s. ", lbl);
        if (s.sidesKnown) {
            int d = 0;
            if (ActiveToTargetDistance(s, &d)) n = Append(line, cap, n, "Distance %d. ", d);
            else n = Append(line, cap, n, "Distance unreadable. ");
        }
    }
    TimerWords(s, line, cap, &n);
}

/// Join the populated slots of one pair with " and ". Returns false when the pair
/// has no populated fighter.
static bool PairNames(const Snapshot& s, int pair, char* out, size_t cap)
{
    out[0] = 0;
    size_t n = 0;
    bool first = true;
    for (int k = 0; k < 2; k++) {
        int i = pair * 2 + k;
        if (!s.f[i].populated) continue;
        char lbl[MSG_MAX_LEN + 8];
        FighterLabel(s, i, lbl, sizeof lbl);
        n = Append(out, cap, n, "%s%s", first ? "" : " and ", lbl);
        first = false;
    }
    return !first;
}

static void BuildStartLine(const Snapshot& s, char* line, size_t cap)
{
    size_t n = 0;
    n = Append(line, cap, n, "Battle.");
    if (s.sidesKnown) {
        char a[2 * (MSG_MAX_LEN + 8) + 8], b[2 * (MSG_MAX_LEN + 8) + 8];
        if (PairNames(s, s.playerPair, a, sizeof a) && PairNames(s, 1 - s.playerPair, b, sizeof b))
            n = Append(line, cap, n, " Your team: %s. Enemy team: %s.", a, b);
        else
            n = Append(line, cap, n, " Your team: %s. Enemy team: %s.",
                       PairNames(s, s.playerPair, a, sizeof a) ? a : "none",
                       PairNames(s, 1 - s.playerPair, b, sizeof b) ? b : "none");
    }
    n = Append(line, cap, n, " ");
    TimerWords(s, line, cap, &n);
}

static bool PairHasName(const Snapshot& s, int pair)
{
    return (s.nameOk[pair * 2] && s.name[pair * 2][0]) ||
           (s.nameOk[pair * 2 + 1] && s.name[pair * 2 + 1][0]);
}

static void BuildResultLine(const Snapshot& s, char* line, size_t cap, bool full)
{
    const Result& r = s.result;
    size_t n = 0;
    n = Append(line, cap, n, "Result. %s.", r.win ? "You win" : "You lose");
    if (s.sidesKnown) {
        char a[2 * (MSG_MAX_LEN + 8) + 8], b[2 * (MSG_MAX_LEN + 8) + 8];
        if (PairHasName(s, s.playerPair) && PairNames(s, s.playerPair, a, sizeof a))
            n = Append(line, cap, n, " Your team: %s.", a);
        if (PairHasName(s, 1 - s.playerPair) && PairNames(s, 1 - s.playerPair, b, sizeof b))
            n = Append(line, cap, n, " Enemy team: %s.", b);
    }
    n = Append(line, cap, n, " Health %u percent. Max damage %u. Max hits %u. Total score %u.",
               r.health, r.maxDamage, r.maxHit, r.totalScore);
    if (full) n = Append(line, cap, n, " Points %u, total %u.", r.points, r.totalPoints);
}

static const char* kPausedLine =
    "Battle paused. Continue Battle, View Skill Data, CPU, Reset standing location, "
    "Re-select Character, Return to Main Menu.";

// ---------------------------------------------------------------------------
// menu readers (measured live; docs/research/dbztt-menus.md)
//
// Every menu cursor below was located by stepping the real D-pad in PPSSPP,
// screenshotting the highlighted row at each step, and matching the RAM value
// to the photographed row. The addresses are reached through pointers because
// the contexts are heap-allocated and MOVE between screen entries.
// ---------------------------------------------------------------------------
constexpr uint32_t LAYER_PTR      = 0x08B63CD8u;  // static -> active UI layer (screen ctx)
constexpr uint32_t VT_MAINMENU    = 0x08A84748u;  // layer+0x40 vtable: Main Menu
// Title screen layer (live: every boot; same vtable for the attract "Press START Button"
// splash and the 3-row title menu that START raises). START is the only way past it, so
// this is the first menu a fresh player meets; without it the Main Menu is unreachable.
// Live 2026-12-26 (fresh save + measured save, PPSSPP and the Android build):
//   splash:  +0x48/+0x4C/+0x50 = (0,0xFFFFFFFF,0) -> (2,1,2) -> (3,2,3)
//   opening: (4,2,4) for ~0.5 s while the rows animate in (cursor still stale 0)
//   menu:    (5,4,5) steady while the 3-row menu is up; cursor at +0x94 0..2
//            0 New Game, 1 Load Game (default when save data exists), 2 Install Data
// The three state fields are the only difference between splash and menu: the splash
// leaves the cursor word 0 too, so the cursor alone cannot tell them apart.
constexpr uint32_t VT_TITLEMENU   = 0x08A8E850u;  // layer+0x40 vtable: Title screen (splash + title menu)
constexpr uint32_t TM_ROW         = 0x94u;        // title menu cursor 0..2
constexpr uint32_t TM_STATE_A     = 0x48u;        // settled title menu: +0x48 = 5
constexpr uint32_t TM_STATE_B     = 0x4Cu;        //                       +0x4C = 4
constexpr uint32_t TM_STATE_C     = 0x50u;        //                       +0x50 = 5
constexpr uint32_t VT_CHARSEL     = 0x08A8E1E8u;  // Customize-flow screen vtable
constexpr uint32_t VT_LOBBYFLOW   = 0x08A8FEB8u;  // Training / Free Battle flow vtable
// The Customize-flow contexts are reached through the ACTIVE LAYER's own child
// table, not fixed statics: the layer object itself moves between boots/screens
// (measured layer 0x08E33A00 in one boot and 0x08E33C00 in the next), so the old
// static addresses 0x08E33C9C / 0x08E33CC0 read zero in the second boot. Every
// offset below is layer-relative and matches both measurements.
constexpr uint32_t CS_CTX_REL     = 0x29Cu;       // layer -> character-select ctx (Customize flow)
constexpr uint32_t CU_CTX_REL     = 0x2C0u;       // layer -> Customize submenu ctx
constexpr uint32_t DP_PANEL_REL   = 0x2C8u;       // layer -> Customize D-points / ability-limit panel
constexpr uint32_t STAT_PANEL_REL = 0x2D0u;       // layer -> Customize stat-gauge panel
constexpr uint32_t FORM_CUR       = 0x94u;        // grid ctx -> Select Form cursor (0..forms-1)
constexpr uint32_t COLOR_CUR      = 0x98u;        // grid ctx -> Select Color cursor (0..3)
constexpr int      FORM_MAX       = 6;            // the game's per-character form lists hold <= 6 entries
constexpr int      COLOR_MAX      = 4;            // "Color 1".."Color 4" (message ids 496..499)
constexpr uint32_t STAT_MGR_PTR   = 0x08A7F708u;  // shared UI manager (point-limit index)
constexpr uint32_t ABILITY_TBL    = 0x08A764A0u;  // ushort[6] point-limit table (measured 10000,10000,10000,10000,15000,20000)
constexpr uint32_t M_CTX          = 0x14u;        // layer -> active screen context
constexpr uint32_t M_ROW          = 0x70u;        // main-menu cursor row (0..3 within the 4 visible rows)
constexpr uint32_t M_WIN          = 0x74u;        // 5-slot scroll window; win[0] = first visible item index
constexpr uint32_t M_MODE         = 0x78u;        // Customize flow: 1 roster grid, 4 Custom list; lobby flow: 0 lobby, 1 roster, 2 Select Form
constexpr uint32_t M_NAMEPTR      = 0x68u;        // UTF-16 player-name string pointer
constexpr uint32_t M_PANEL        = 0x8Cu;        // lobby focused panel 0..3 (Customize submenu ctx: its cursor)
constexpr uint32_t M_SEL          = 0x90u;        // roster selection index 0..47
constexpr uint32_t M_CUSTCUR      = 0x9Cu;        // Custom panel cursor 0..3
constexpr uint32_t M_STATE        = 0xD0u;        // layer ctx -> flow state object (lobby flow)
constexpr uint32_t M_STATE_GRID   = 0x14u;        // flow state -> grid ctx
constexpr uint32_t CU_ACTIVE      = 0x90u;        // 4 = Customize submenu is the active screen
constexpr uint32_t CU_CUR         = 0x8Cu;        // Customize submenu cursor 0..1
constexpr uint32_t PAUSE_CUR      = 0x7C0u;       // ui root + 0x7C0: 1P pause cursor 0..5
constexpr uint32_t MENU_CTX_UI    = 0x810u;       // ui root -> post-battle menu ctx
constexpr uint32_t POST_CUR       = 0x6Cu;        // post-battle menu ctx -> cursor 0..3
constexpr uint32_t DIALOG_PTR     = 0x08B63D14u;  // static -> active modal ctx (0 in menus)
constexpr uint32_t VT_CONFIRM     = 0x08A763E8u;  // P+0x40 vtable of the Yes/No confirm dialog
// System message dialog (live: entering Multiplayer with the WLAN switch off at Main Menu):
// P+0x40 vtable 0x08A75898, title message id at +0x80 (434 "Communication error occurred."),
// body message id at +0x84 (431 "The WLAN switch is turned off. ..."). Both resolve through
// the UI message table; the game copies the body inline at +0x9C too. One "Next" prompt.
constexpr uint32_t VT_MESSAGE     = 0x08A75898u;
constexpr uint32_t MSG_TITLE_ID   = 0x80u;
constexpr uint32_t MSG_BODY_ID    = 0x84u;
constexpr uint32_t DIALOG_CUR     = 0x7Cu;        // P+0x7C confirm cursor: 0 Yes, 1 No
// The same Yes/No confirm class is also hosted as the ACTIVE LAYER (not DIALOG_PTR):
//   Save confirm "Save the Save Data to storage media?" (vtable 0x08A763E8 == VT_CONFIRM,
//   cursor +0x7C, default Yes) after the first-run player name is accepted.
//   Name confirm "Is this Player Name ok?" (vtable 0x08A8ECE0, cursor +0x7C, default No).
// Both have DIALOG_PTR 0 and LAYER_PTR -> the dialog, so DIALOG_PTR alone missed them.
constexpr uint32_t VT_NAMEOK      = 0x08A8ECE0u;  // layer+0x40 vtable: "Is this Player Name ok?"
// First-run (New Game) player-name entry: while the PSP system keyboard is up the active
// layer pointer is 0 and the name-entry context is published at this static (live:
// 0x08E31100; 0 on every other screen, including the "Enter Player Name." popup just
// before it). The text-field widget is embedded at ctx+0xB0: +0xB0 UTF-16 buffer pointer,
// +0xB4 mode (2), +0xB8 max length (10). The buffer updates on every OSK key press.
constexpr uint32_t NAME_CTX_PTR   = 0x08A8F424u;  // static -> first-run name-entry context
constexpr uint32_t NG_NE_CLASS    = 0x08A8ED68u;  // ctx+0x04 class marker (live, same on both screens)
constexpr uint32_t NG_NE_BUF_OFF  = 0xB0u;        // ctx -> UTF-16 text buffer pointer
constexpr uint32_t NG_NE_MAXLEN_OFF = 0xB8u;      // ctx -> field max length (10 live)
constexpr uint32_t VT_BATTLESEL   = 0x08AA7298u;  // Battle Selection layer vtable
constexpr uint32_t BS_CUR         = 0x6Cu;        // Battle Selection layer +0x6C cursor 0..2
constexpr uint32_t TR_MENU_CTX    = 0x08E33C00u;  // Training mode menu context (static)
constexpr uint32_t VT_TRMENU      = 0x08A90748u;  // its vtable at +0
constexpr uint32_t TRM_CUR        = 0x54u;        // Training mode menu cursor 0..1
constexpr uint32_t TRM_PARENT     = 0x64u;        // its back-link == layer+0x14
constexpr uint32_t TRM_HIDDEN     = 0x4Cu;        // flow state +0x4C: 0xFFFFFFFF only while this menu is up
constexpr uint32_t VT_FREEBTL     = 0x08A83C50u;  // Free Battle flow layer vtable
constexpr uint32_t FB_CTX_OFF     = 0x70u;        // layer -> Free Battle flow context
constexpr uint32_t OK_CUR         = 0xA0u;        // LOBBY "OK?" cursor 0..4
constexpr uint32_t STAGE_CUR      = 0x08E33E4Cu;  // MAP SELECT stage carousel cursor (static)
constexpr int      STAGE_COUNT    = 11;           // stage slots 0..10 (7..9 locked on the measured save)
constexpr int      ROSTER_SLOTS   = 48;           // 4 columns x 12 rows of the roster grid
// ---- live-verified additions (docs/research/dbztt-menus.md) -----------------------------
// MAP SELECT settings values live in the Free Battle flow context fc = R32(layer+0x70):
//   fc+0xAC Time Limit index 0..4 (printed 60,120,180,240,inf; msg ids 512,514,515,513,516)
//   fc+0xB0 Music track index 0..8 (title msg id 540+idx; wraps 8->0)
//   fc+0xB4 Senzu Team A count 0..4, fc+0xB8 Senzu Team B count 0..4 (both wrap)
constexpr uint32_t STAGE_TL_OFF   = 0xACu;
constexpr uint32_t STAGE_MUSIC_OFF = 0xB0u;
constexpr uint32_t STAGE_SENZU_A  = 0xB4u;
constexpr uint32_t STAGE_SENZU_B  = 0xB8u;
constexpr int      STAGE_TL_COUNT = 5;
constexpr int      STAGE_MUSIC_TRACKS = 9;
constexpr uint32_t MUSIC_MSG_BASE = 540u;
// LOBBY summary per-slot records (Free Battle flow layer): slot i at layer+0xBC+i*0x6C:
//   +0x00 UTF-16 player name buffer (32 units, human row), +0x40 team 0=A/1=B,
//   +0x4C is-CPU, +0x50 CPU level index 0..4 (msg 506+level), +0x54 human flag.
// The slot's character variant is at layer+0x26C+i*0x18, +4; variant < 70 resolves through
// VAR_MSG[variant] -> message id; 70 = random ("?").
constexpr uint32_t LOBBY_SLOT_REL   = 0xBCu;
constexpr uint32_t LOBBY_SLOT_STRIDE = 0x6Cu;
constexpr uint32_t LOBBY_SLOT_NAME  = 0x00u;
constexpr uint32_t LOBBY_SLOT_TEAM  = 0x40u;
constexpr uint32_t LOBBY_SLOT_CPU   = 0x4Cu;
constexpr uint32_t LOBBY_SLOT_LEVEL = 0x50u;
constexpr uint32_t LOBBY_VAR_REL    = 0x26Cu;
constexpr uint32_t LOBBY_VAR_STRIDE = 0x18u;
constexpr uint32_t LOBBY_VAR_IDX    = 0x04u;
constexpr uint32_t VAR_NAME_MAX     = 70u;        // live table holds 0..69 (69 Frieza Soldier); 70 = random
constexpr uint32_t CPU_LEVEL_MSG_BASE = 506u;
// Dragon Walker chapter select: layer vtable 0x08AEE090, ctx=R32(layer+0x14) vtable
// 0x08AEDEA8; chapter entry copy at ctx+0xC0 = number 1..31, ctx+0xCC = title message id
// (story ids 22000..22030 live-verified). Only the current chapter is listed on this save.
constexpr uint32_t VT_DWCHAPTER   = 0x08AEE090u;
constexpr uint32_t VT_DWCTX       = 0x08AEDEA8u;
constexpr uint32_t DW_CH_NUM      = 0xC0u;
constexpr uint32_t DW_CH_TITLE    = 0xCCu;
constexpr int      DW_CH_COUNT    = 31;
// Player-name entry (Option flow): layer vtable 0x08A90EF8; R32(layer+0x10) is the name
// entry ctx (Option menu itself has a different ctx at layer+0x10, vtable 0x8A74858).
// ctx+0x40 == 0x08A911A0; the text-field widget is embedded at ctx+0x120: capacity +0x128 =
// 32, typed-name buffer pointer +0x12C (UTF-16, NUL-terminated), field max length +0x134
// (10; live-verified: typing past it does nothing and deleting keeps it at 10), so the
// current text length comes from scanning the buffer to its NUL, NOT from +0x134.
// The grid cursor is NOT a RAM integer; the host pad-echo (MenuNext/Prev/Left/Right +
// OskType/Delete/Space/Shift/Finish) tracks it.
constexpr uint32_t VT_OPTIONFLOW  = 0x08A90EF8u;
constexpr uint32_t VT_NAMEENTRY   = 0x08A911A0u;
constexpr uint32_t NE_CTX_REL     = 0x10u;
constexpr uint32_t NE_NAME_OFF    = 0x12Cu;  // text field widget embedded at ne_ctx+0x120
constexpr uint32_t NE_MAXLEN_OFF  = 0x134u;  // field max length (10 live), not the text length
constexpr uint32_t NE_CAP_OFF     = 0x128u;
constexpr uint32_t NE_NAME_MAX    = 32u;
// Pause menu row count: ui+0x7C8 (cursor ui+0x7C0). Free Battle pause has 4 rows, a story
// battle pause 3 (live-verified); Training has the full 6. 0/unknown keeps the legacy 6.
constexpr uint32_t PAUSE_ROWS_OFF = 0x7C8u;
// ---- Multiplayer room screens (live-verified 2026-12-26; docs/research/dbztt-menus.md) ----
// Layer vtable 0x08ABC760. Root node state word at layer+0x48 (1=Select Room, 3=Create New
// Room waiting, 5=Room waiting); +0x4C = state-1 (0xFFFFFFFF in Select Room), +0x50 =
// state. Embedded nodes (base = layer + rel, vtable at base+0x40): node2 at +0x70 (Select
// Room list, vtable 0x08ABCA20), node3 at +0x254 (create/wait flow, vtable 0x08ABCBC8),
// node4 at +0x304 (room panel, vtable 0x08ABC828).
//   node2+0xC0 (u16): Select Room row: 1 Create New Room, 0 a room-list entry whose inline
//   UTF-16 name starts at node2+0xC2.
//   node3+0xA0: Create New Room focused row 0 Mode / 1 Use Custom Character. node3+0xA4:
//   settings bits (byte0 mode 0 Free Battle/1 Battle Selection, byte1 custom 0 No/1 Yes,
//   byte2 == 1). Descriptions 415 (row 0) / 416 (row 1), Select Room 406 / 407.
// Room waiting screen data: state = R32(0x08A78A28) + 0x1FF8; player slot i name UTF-16
// at state+i*0x74; +0x1D1 joined count 1..4; +0x1D2 mode byte (<4 Battle Selection else
// Free Battle -> msg 411/410); +0x1D3 custom != 0 Yes (msg 413/414); status 433 (count 1)
// or 418 (count > 1, unverified without a peer). Host name is slot 0's name.
// Closing-room confirm: DIALOG_PTR vtable 0x08ABC618, +0x88 state 0, +0x8C 0, +0x90 cursor
// 0 Yes / 1 No; message id 421 "Closing Room. Are you sure?".
constexpr uint32_t VT_MPLAYER      = 0x08ABC760u;
constexpr uint32_t VT_MPSELECT     = 0x08ABCA20u;
constexpr uint32_t VT_MPCONFIRM    = 0x08ABC618u;
constexpr uint32_t VT_MPFLOW       = 0x08ABCBC8u;
constexpr uint32_t VT_MPROOMLIST   = 0x08ABC828u;
constexpr uint32_t MP_NODE2_REL    = 0x70u;
constexpr uint32_t MP_NODE3_REL    = 0x254u;
constexpr uint32_t MP_NODE4_REL    = 0x304u;
constexpr uint32_t MP_NODE_VT      = 0x40u;
constexpr uint32_t MP_STATE_OFF    = 0x48u;
constexpr uint32_t MP_SEL1_OFF     = 0x4Cu;
constexpr uint32_t MP_COUNT_OFF    = 0x50u;
constexpr uint32_t MP_NODE2_SEL    = 0xC0u;
constexpr uint32_t MP_NODE2_NAME   = 0xC2u;
constexpr uint32_t MP_ROW_OFF      = 0xA0u;
constexpr uint32_t MP_VALS_OFF     = 0xA4u;
constexpr uint32_t MP_ROOM_ROOT    = 0x08A78A28u;
constexpr uint32_t MP_ROOM_STATE   = 0x1FF8u;
constexpr uint32_t MP_ROOM_STRIDE  = 0x74u;
constexpr uint32_t MP_ROOM_COUNT   = 0x1D1u;
constexpr uint32_t MP_ROOM_MODE    = 0x1D2u;
constexpr uint32_t MP_ROOM_CUSTOM  = 0x1D3u;
constexpr uint32_t MP_DLG_STATE    = 0x88u;
constexpr uint32_t MP_DLG_WHICH    = 0x8Cu;
constexpr uint32_t MP_DLG_CUR      = 0x90u;
constexpr uint32_t MSG_MP_FREEBATTLE = 410u;
constexpr uint32_t MSG_MP_BATTLESEL  = 411u;
constexpr uint32_t MSG_MP_YES        = 413u;
constexpr uint32_t MSG_MP_NO         = 414u;
constexpr uint32_t MSG_MP_CLOSE      = 421u;
constexpr uint32_t MSG_MP_WAIT       = 433u;
constexpr uint32_t MSG_MP_WAIT2      = 418u;
// ---- Option menu rows (live-verified 2026-12-26) ------------------------------------------
// Layer vtable 0x08A90EF8; R32(layer+0x14) ctx vtable 0x08A91058 carries the list cursor at
// +0x70 (0..3 row within the 4 visible rows) and a 5-slot scroll window at +0x74 (+0,4,8,12,
// 16) whose entries are consecutive mod 7. layer+0xA4 is the focused row's description id
// (21000..21004, 21039, 21043 on the measured save, table 1). Inline values: the shared UI
// manager R32(0x08A7F708) + 0x52C0 holds a settings block (magic 0x09090000 / 0x00030009)
// whose byte +0x52C7 is Install Data and +0x52C8 Auto Save (1 ON, 0 OFF -> msg 21035/21036).
// The name-entry branch at R32(layer+0x10) vtable 0x08A911A0 stays first.
constexpr uint32_t VT_OPTMENU      = 0x08A91058u;
constexpr uint32_t OPT_CTX_REL     = 0x14u;
constexpr uint32_t OPT_ROW_OFF     = 0x70u;
constexpr uint32_t OPT_WIN_OFF     = 0x74u;
constexpr uint32_t OPT_ROW_MAX     = 4u;
constexpr uint32_t OPT_COUNT       = 7u;
constexpr uint32_t OPT_CFG_REL     = 0x52C0u;
constexpr uint32_t OPT_CFG_MAGIC   = 0x09090000u;
constexpr uint32_t OPT_CFG_MAGIC2  = 0x00030009u;
constexpr uint32_t OPT_CFG_INSTALL = 0x7u;
constexpr uint32_t OPT_CFG_AUTOSAVE = 0x8u;
constexpr uint32_t MSG_OPT_ON      = 21035u;
constexpr uint32_t MSG_OPT_OFF     = 21036u;

static const char* const kMainRows[7] = {
    "Dragon Walker", "Battle Selection", "Free Battle", "Multiplayer", "Customize", "Training",
    "Option" };
// Title menu rows (START at the title screen; live-verified labels in PPSSPP on both a
// fresh save and the measured save; default cursor 0 without save data, 1 with).
static const char* const kTitleRows[3] = { "New Game", "Load Game", "Install Data" };
static const char* const kPauseRows[6] = {
    "Continue Battle", "View Skill Data", "CPU", "Reset standing location",
    "Re-select Character", "Return to Main Menu" };
static const char* const kPostRows[4] = {
    "Rematch", "Change Character", "Rearrange Team", "Return to Main Menu" };
static const char* const kCustomRows[4] = {
    "Distribute D-Points", "Customize 1", "Customize 2", "Customize 3" };
static const char* const kCustMenuRows[2] = { "Customize Character", "Item Shop" };
static const char* const kLobbyPanels[4] = { "1P", "2P CPU", "3P CPU", "4P CPU" };
static const char* const kBattleSelRows[3] = { "Battle 100", "Survival", "Score Ranking" };
static const char* const kTrainingMenuRows[2] = { "Battle Guide", "Free Training" };
static const char* const kYesNoRows[2] = { "Yes", "No" };
static const char* const kLobbyOkRows[5] = { "1P", "2P CPU", "3P CPU", "4P CPU", "OK?" };
// MAP SELECT stage carousel slots, read off the name ribbon at each highlighted cell
// (the stage names are not resident as plain text in RAM). Indices 7..9 were skipped by
// the cursor on the measured save (unreleased/locked stages) and speak as Locked.
static const char* const kStageRows[11] = {
    "Wasteland", "Rocky Area", "Island", "City Ruins", "Planet Namek (Land)",
    "Planet Namek (Village)", "Planet Namek Destroyed", nullptr, nullptr, nullptr, "Random" };
// MAP SELECT right-hand settings rows: the flow context's mode word names the focused
// row (8 Time Limit, 10 Senzu Team A, 11 Senzu Team B, 9 Music), measured by stepping
// up/down and watching the highlight photograph (dumps w0..w3, x0..x3, y0).
static const char* const kStageSettingRows[4] = {
    "Time Limit", "Senzu Beans, Team A", "Senzu Beans, Team B", "Music" };
// Select Color rows: the game's own labels (message ids 496..499 are "Color 1".."Color 4").
static const char* const kColorRows[4] = { "Color 1", "Color 2", "Color 3", "Color 4" };
// Multiplayer Create New Room rows and Option menu rows (live-verified labels; the Option
// labels are UI assets, the ON/OFF values resolve through message ids 21035/21036).
static const char* const kMpCreateRows[2] = { "Mode", "Use Custom Character" };
static const char* const kOptionRows[7] = {
    "Volume Settings", "Controller", "Camera", "Install Data", "Change Player Name",
    "Auto Save", "Save" };

// Roster grid slots, display order, measured by walking all 48 cells in PPSSPP
// and reading each name plate photographed at the highlighted cell (the roster
// table in RAM is packed and not pointer-indexed, so the order was measured on
// screen). nullptr = that slot had no name plate on the measured save (locked).
static const char* const kRosterName[47] = {
    /* 0*/ "Goku",                    /* 1*/ "Vegeta",            /* 2*/ "Vegeta (Scouter)",
    /* 3*/ nullptr,                   /* 4*/ "Kid Gohan",         /* 5*/ "Teen Gohan",
    /* 6*/ "Gohan",                   /* 7*/ nullptr,             /* 8*/ nullptr,
    /* 9*/ "Trunks (Fighting Teen)",  /*10*/ "Kid Trunks",        /*11*/ "Goten",
    /*12*/ "Piccolo",                 /*13*/ "Krillin",           /*14*/ "Tien",
    /*15*/ "Chiaotzu",                /*16*/ "Yamcha",            /*17*/ "Videl",
    /*18*/ nullptr,                   /*19*/ nullptr,             /*20*/ nullptr,
    /*21*/ nullptr,                   /*22*/ "Raditz",            /*23*/ "Nappa",
    /*24*/ "Saibamen",                /*25*/ "Cui",               /*26*/ "Zarbon",
    /*27*/ "Dodoria",                 /*28*/ "Recoome",           /*29*/ nullptr,
    /*30*/ nullptr,                   /*31*/ "Guldo",             /*32*/ nullptr,
    /*33*/ "Frieza",                  /*34*/ nullptr,             /*35*/ "Dr. Gero",
    /*36*/ nullptr,                   /*37*/ nullptr,             /*38*/ nullptr,
    /*39*/ "Android #19",             /*40*/ "Cell",              /*41*/ nullptr,
    /*42*/ "Demon King Dabura",       /*43*/ "Majin Buu",         /*44*/ nullptr,
    /*45*/ nullptr,                   /*46*/ nullptr };

enum MenuKind {
    kMenuNone = 0,
    kMenuTitle,        // Title menu (START at the title screen): 3 rows
    kMenuMain,         // Main Menu: 6 rows, scrolling window of 4 visible
    kMenuPause,        // 1P pause menu in battle: 6 rows
    kMenuPostBattle,   // post-battle menu: 4 rows
    kMenuRoster,       // CHARACTER SELECT roster grid: 48 cells (names for 47)
    kMenuCharCustom,   // CHARACTER SELECT right panel "Custom": 4 rows
    kMenuCustomize,    // Customize submenu: 2 rows
    kMenuLobby,        // team setup (Training / Free Battle / Free Battle flow): 4 player panels
    kMenuBattleSel,    // Battle Selection: 3 rows (Battle 100, Survival, Score Ranking)
    kMenuTrainingMenu, // Training mode menu: 2 rows (Battle Guide, Free Training)
    kMenuConfirm,      // Yes/No confirm dialog ("Exit? Yes / No" measured)
    kMenuMessage,      // system message dialog (WLAN-off error etc.): title + body text
    kMenuLobbyOk,      // Free Battle LOBBY summary: 1P..4P, OK? (5 rows)
    kMenuStageSel,     // MAP SELECT stage carousel: 11 stage slots
    kMenuStageSettings,// MAP SELECT right-hand settings rows (4 rows, values not read)
    kMenuFormSel,      // CHARACTER SELECT right panel "Select Form": form tiles
    kMenuColorSel,     // CHARACTER SELECT right panel "Select Color": Color 1..4
    kMenuDistribute,   // Customize 1..3 flow: Distribute D-Points screen
    kMenuCustomStat,   // Customize 1..3 flow: stat screen (attack/defense/technic, D-points)
    kMenuDragonChapter,// Dragon Walker chapter select card (current chapter + title)
    kMenuNameEntry,    // Player-name entry screen (typed name + echoed keyboard grid)
    kMenuMpSelectRoom, // Multiplayer Select Room (Create New Room + room list)
    kMenuMpCreateRoom, // Multiplayer Create New Room (Mode / Use Custom Character)
    kMenuMpRoom,       // Multiplayer Room waiting screen (1P..4P, Host / Mode / Custom)
    kMenuMpConfirm,    // Multiplayer closing-room confirm dialog (Yes / No, message 421)
    kMenuOption,       // Option menu list (7 rows, scrolling window)
    kMenuUntracked,    // a menu is on screen but its rows are not mapped yet
};

struct MenuState {
    MenuKind kind;
    int cursor;        // 0-based row within the visible list
    int count;         // rows in that list
    int itemIndex;     // main menu: absolute item index (window[cursor]); else == cursor
    int panel;         // lobby: focused player panel 0..3
    char playerName[24];
    const char* row;   // resolved row text (may be nullptr for a locked roster slot)
    bool haveStats;    // Customize stat screen: the three gauge values resolved
    int  atk, def, tec;
    bool haveD;        // Customize D-points panel values resolved
    int  dPool;        // apportioned D-points (the "D <n>" readout)
    int  dNow;         // Character D-Points now
    int  dMax;         // Character D-Points limit (10000 on the measured save)
    int  abilityLimit; // Ability Limit cap (2 on the measured save)
    // MAP SELECT settings value (row is the setting; settingVal is the selected value text).
    bool haveSetting;
    char settingVal[64];
    // LOBBY summary / team setup per-slot values, preformatted for speech ("" = unreadable).
    char lobbyLine[4][160];
    bool lobbyOk[4];
    // Dragon Walker chapter select card.
    int  chapterNum;
    char chapterTitle[200];
    // Player-name entry screen: the live typed name.
    char typedName[NE_NAME_MAX + 4];
    // System message dialog text (title id +0x80, body id +0x84).
    char msgTitle[MSG_MAX_LEN + 8];
    char msgBody[512];
    // Multiplayer room screens and Option menu rows.
    char mpName[48];                 // Select Room entry / host name
    char mpRowVal[2][48];            // Create New Room row values (Mode, Use Custom)
    bool haveMpRowVal[2];
    char mpMode[48], mpCustom[48], mpStatus[160];
    bool haveMpMode, haveMpCustom, haveMpStatus;
    char mpValue[48];                // Option focused row inline value
    bool haveMpValue;
    int  mpJoined;                   // Room waiting screen joined player count 1..4
};

/// One gauge widget: [0] = current mapped value pointer, [1] = pair table, [2] = node,
/// [3] = pair count. The pair table maps the raw stat value (key) to the displayed gauge
/// segment (value pointer). FUN_08a3c458 sets [0] from the table lookup of
/// FUN_08a3c320(panel, stat) and the node at [2]; reading the pair that matches [0] gives
/// the SAME number the game draws, without measuring bar pixels.
static bool ReadGaugeVal(uint32_t widget, int* out)
{
    if (!InRam(widget) || widget + 0x10u >= RAM_FULL_HI) return false;
    uint32_t cur   = R32(widget);
    uint32_t table = R32(widget + 4u);
    uint32_t node  = R32(widget + 8u);
    uint32_t count = R32(widget + 0xCu);
    if (!InRam(table) || !InRam(node) || count == 0u || count > 16u || cur == 0u) return false;
    if (table + count * 8u >= RAM_FULL_HI) return false;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t key = R32(table + i * 8u);
        uint32_t val = R32(table + i * 8u + 4u);
        if (val == cur) {
            if (key > 99u) return false;
            *out = (int) key;
            return true;
        }
    }
    return false;
}

/// Read the shared Customize D-points panel: +0x2c4 = apportioned D-points, +0x2c8 (u16) =
/// Character D-Points now, +0x2ca (u8) = Ability Limit cap, and the limit table indexed by
/// the manager's point-limit byte for the selected character. Fails closed on any
/// implausible value (the fields are validated together, like the gauge pairs).
static bool ReadDPanel(uint32_t dp, MenuState* m)
{
    if (!InRam(dp) || dp + 0x2d0u >= RAM_FULL_HI) return false;
    uint32_t pool  = R32(dp + 0x2c4u);
    uint32_t now   = R16(dp + 0x2c8u);
    uint32_t limit = R8(dp + 0x2ca);
    if (pool > 9999999u || limit > 99u) return false;
    uint32_t max = 10000u;
    uint32_t mgr = R32(STAT_MGR_PTR);
    uint32_t sel = R32(dp + 0x2b4u) & 0xFFu;
    if (InRam(mgr) && mgr + 0x4d0du + 0x40u < RAM_FULL_HI) {
        uint32_t idx = R8(mgr + 0x4d0du + sel);
        if (idx < 6u) {
            uint32_t v = R16(ABILITY_TBL + idx * 2u);
            if (v >= 1000u && v <= 99999u) max = v;
        }
    }
    m->haveD = true;
    m->dPool = (int) pool;
    m->dNow = (int) now;
    m->dMax = (int) max;
    m->abilityLimit = (int) limit;
    return true;
}

static void ReadU16Ascii(uint32_t node, char* out, size_t cap)
{
    // The player-name field is a LUI text node: an id word at +0 (0xFFFFFFFF in the
    // Customize flow, 7 in the Training flow) and the UTF-16 text from +4.
    out[0] = 0;
    if (!InRam(node) || !cap) return;
    uint32_t addr = node + 4u;
    size_t i = 0;
    for (; i + 1 < cap && i < 20; i++) {
        uint16_t c = R16(addr + (uint32_t)(i * 2));
        if (!c) break;
        if (c < 0x20 || c > 0x7e) { out[0] = 0; return; }
        out[i] = (char) c;
    }
    out[i] = 0;
}

// Player-name keyboard: 4 rows x 12 columns, measured on screen (normal / Shift). The grid
// cursor is not a RAM integer; the host's pad echo (MenuNext/Prev/Left/Right + Osk*) tracks
// it. Entry resets the cursor to the top-left key (live-verified), both axes wrap.
static const char kKbKeys[2][4][13] = {
    { "1234567890-+", "qwertyuiop[]", "asdfghjkl;@~", "zxcvbnm,./?\\" },
    { "!@#$%^&*()_+", "QWERTYUIOP{}", "ASDFGHJKL:\"`", "ZXCVBNM<>?|" },
};
static int  g_neRow = 0, g_neCol = 0, g_neShift = 0;
static char g_neLastName[NE_NAME_MAX + 4] = { 0 };
static char KbKeyChar(int row, int col, int shift)
{
    if (row < 0) row = 0;
    if (row > 3) row = 3;
    if (col < 0) col = 0;
    if (col > 11) col = 11;
    return kKbKeys[shift ? 1 : 0][row][col];
}

/// Replace CR/LF runs with single spaces and trim trailing spaces (multi-line UI titles).
static void FoldLines(char* s)
{
    size_t r = 0, w = 0, n = strlen(s);
    bool pendingSpace = false;
    for (; r < n; r++) {
        char c = s[r];
        if (c == '\r' || c == '\n' || c == '\t') { pendingSpace = true; continue; }
        if (pendingSpace && w > 0) s[w++] = ' ';
        pendingSpace = false;
        s[w++] = c;
    }
    while (w > 0 && s[w - 1] == ' ') w--;
    s[w] = 0;
}

/// LOBBY summary / team setup per-slot values (live-verified): fighter (variant name), team
/// letter, CPU level or human player name. Each row fails closed independently.
static void ReadLobbySummary(uint32_t layer, MenuState* m)
{
    for (int i = 0; i < 4; i++) {
        m->lobbyOk[i] = false;
        m->lobbyLine[i][0] = 0;
        uint32_t slot = layer + LOBBY_SLOT_REL + (uint32_t) i * LOBBY_SLOT_STRIDE;
        uint32_t varRec = layer + LOBBY_VAR_REL + (uint32_t) i * LOBBY_VAR_STRIDE;
        if (slot + LOBBY_SLOT_LEVEL + 4u >= RAM_FULL_HI || varRec + LOBBY_VAR_IDX + 4u >= RAM_FULL_HI)
            continue;
        uint32_t team = R32(slot + LOBBY_SLOT_TEAM);
        uint32_t cpu = R32(slot + LOBBY_SLOT_CPU);
        uint32_t lvl = R32(slot + LOBBY_SLOT_LEVEL);
        uint32_t var = R32(varRec + LOBBY_VAR_IDX);
        if (team > 1u || cpu > 1u || lvl >= 5u) continue;
        char ch[MSG_MAX_LEN + 8] = { 0 };
        if (var < VAR_NAME_MAX) {
            uint32_t msg = R32(VAR_MSG + var * 4u);
            if (!ResolveMsg(msg, ch, sizeof ch) || !ch[0]) continue;
        } else if (var == VAR_NAME_MAX) {
            snprintf(ch, sizeof ch, "Random");
        } else {
            continue;
        }
        char pl[MSG_MAX_LEN + 8] = { 0 };
        char lv[24] = { 0 };
        if (cpu) {
            if (!ResolveMsg(CPU_LEVEL_MSG_BASE + lvl, lv, sizeof lv) || !lv[0]) continue;
            snprintf(m->lobbyLine[i], sizeof m->lobbyLine[i], "%s, team %c, CPU %s", ch,
                     team ? 'B' : 'A', lv);
        } else {
            // The slot's +0x00 is the raw UTF-16 text (no LUI id word, unlike
            // ReadU16Ascii's node+4), so decode straight from the slot record.
            size_t k = 0;
            for (; k + 1 < sizeof pl && k < 20u; k++) {
                uint16_t c = R16(slot + LOBBY_SLOT_NAME + (uint32_t)(k * 2u));
                if (!c) break;
                if (c < 0x20u || c > 0x7Eu) { k = 0; pl[0] = 0; break; }
                pl[k] = (char) c;
            }
            if (k == 0) continue;
            pl[k] = 0;
            if (!pl[0]) continue;
            snprintf(m->lobbyLine[i], sizeof m->lobbyLine[i], "%s, team %c, player %s", ch,
                     team ? 'B' : 'A', pl);
        }
        m->lobbyOk[i] = true;
    }
}

/// First-run (New Game) player-name entry: the PSP system keyboard's context, published
/// at NAME_CTX_PTR, carries the text-field widget at ctx+0xB0 (+0xB0 UTF-16 buffer
/// pointer, +0xB8 max length). Fails closed unless the buffer is in RAM, the max length
/// is sane, every unit is printable and the text fits within the field.
static bool ReadNewGameNameEntry(uint32_t ne, MenuState* m)
{
    if (!InRam(ne) || ne + NG_NE_MAXLEN_OFF + 4u >= RAM_FULL_HI) return false;
    if (R32(ne + 0x04u) != NG_NE_CLASS) return false;
    uint32_t buf = R32(ne + NG_NE_BUF_OFF);
    uint32_t maxLen = R32(ne + NG_NE_MAXLEN_OFF);
    if (maxLen < 1u || maxLen > 32u) return false;                          // live: 10
    if (buf < RAM_LO + 2u || buf + (maxLen + 1u) * 2u >= RAM_FULL_HI) return false;
    uint32_t len = 0;
    for (; len < maxLen && len < (uint32_t) (sizeof m->typedName - 1); len++) {
        uint16_t chh = R16(buf + len * 2u);
        if (!chh) break;
        if (chh < 0x20u || chh > 0x7Eu) return false;
        m->typedName[len] = (char) chh;
    }
    if (len == maxLen && R16(buf + len * 2u) != 0) return false;            // over-long / unterminated
    m->typedName[len] = 0;
    m->kind = kMenuNameEntry;
    m->cursor = g_neRow * 12 + g_neCol;
    m->count = 48;
    m->itemIndex = m->cursor;
    return true;
}

/// True while the title screen shows the attract "Press START Button" splash (the title
/// layer is up with its splash animation state, before START raises the menu or while the
/// menu rows are still animating in).
static bool TitleSplashActive(void)
{
    if (!g_host || !BuildOk()) return false;
    uint32_t layer = R32(LAYER_PTR);
    if (!InRam(layer) || layer + TM_STATE_C + 4u >= RAM_FULL_HI) return false;
    if (R32(layer + 0x40u) != VT_TITLEMENU) return false;
    uint32_t a = R32(layer + TM_STATE_A);
    return !(a == 5u && R32(layer + TM_STATE_B) == 4u && R32(layer + TM_STATE_C) == 5u) && a <= 3u;
}

static void ReadMenu(MenuState* m)
{
    memset(m, 0, sizeof *m);
    m->kind = kMenuNone;
    if (!g_host || !BuildOk()) return;

    // --- modal confirm dialog (drawn over the battle, the lobby or a menu) ---
    {
        uint32_t p = R32(DIALOG_PTR);
        if (InRam(p) && R32(p + 0x40) == VT_CONFIRM) {
            uint32_t c = R32(p + DIALOG_CUR);
            if (c < 2u) {
                m->kind = kMenuConfirm;
                m->cursor = (int) c;
                m->count = 2;
                m->itemIndex = (int) c;
                m->row = kYesNoRows[c];
                return;
            }
        }
        // System message dialog (live WLAN-off error when Multiplayer is chosen).
        if (InRam(p) && p + MSG_BODY_ID + 4u < RAM_FULL_HI && R32(p + 0x40) == VT_MESSAGE) {
            uint32_t tid = R32(p + MSG_TITLE_ID);
            uint32_t bid = R32(p + MSG_BODY_ID);
            bool ok = false;
            if (tid && tid != 0xFFFFFFFFu &&
                ResolveUiLine(tid, m->msgTitle, sizeof m->msgTitle) && m->msgTitle[0]) {
                FoldLines(m->msgTitle);
                ok = true;
            }
            if (bid && bid != 0xFFFFFFFFu &&
                ResolveUiLine(bid, m->msgBody, sizeof m->msgBody) && m->msgBody[0]) {
                FoldLines(m->msgBody);
                ok = true;
            }
            if (ok) {
                m->kind = kMenuMessage;
                m->count = 1;
                m->itemIndex = 0;
                return;
            }
            m->kind = kMenuUntracked;    // message dialog with no readable text
            return;
        }
        // Multiplayer closing-room confirm (vtable 0x08ABC618): state 0 / which 0 is the
        // "Closing Room. Are you sure?" prompt (message 421); cursor +0x90 0 Yes, 1 No.
        if (InRam(p) && p + MP_DLG_CUR + 4u < RAM_FULL_HI && R32(p + 0x40) == VT_MPCONFIRM) {
            uint32_t st = R32(p + MP_DLG_STATE);
            uint32_t which = R32(p + MP_DLG_WHICH);
            uint32_t cur = R32(p + MP_DLG_CUR);
            if (st == 0u && which == 0u && cur < 2u) {
                char txt[MSG_MAX_LEN + 8] = { 0 };
                if (ResolveUiLine(MSG_MP_CLOSE, txt, sizeof txt) && txt[0]) {
                    FoldLines(txt);
                    m->kind = kMenuMpConfirm;
                    m->cursor = (int) cur;
                    m->count = 2;
                    m->itemIndex = (int) cur;
                    m->row = kYesNoRows[cur];
                    snprintf(m->msgTitle, sizeof m->msgTitle, "%s", txt);
                    return;
                }
            }
            m->kind = kMenuUntracked;
            return;
        }
        // Yes/No dialogs hosted as the ACTIVE LAYER (DIALOG_PTR is 0 on both): the
        // first-run "Save the Save Data to storage media?" confirm (VT_CONFIRM) and
        // "Is this Player Name ok?" (VT_NAMEOK); cursor +0x7C 0 Yes, 1 No.
        uint32_t lay = R32(LAYER_PTR);
        if (InRam(lay) && lay + DIALOG_CUR + 4u < RAM_FULL_HI) {
            uint32_t lvt = R32(lay + 0x40u);
            if (lvt == VT_CONFIRM || lvt == VT_NAMEOK) {
                uint32_t c = R32(lay + DIALOG_CUR);
                if (c < 2u) {
                    m->kind = kMenuConfirm;
                    m->cursor = (int) c;
                    m->count = 2;
                    m->itemIndex = (int) c;
                    m->row = kYesNoRows[c];
                    return;
                }
            }
            // Generic message popup hosted as the active layer (vtable 0x08A75AD8): the
            // boot autosave notice, the first-run "Enter Player Name." notice and the
            // empty-name warning. Same class as the page-list popup, so ReadPopupPages()
            // decodes it (title id +0x00, body id +0x04 of the active page record).
            if (lvt == POPUP_VTABLE && lay + POPUP_PAGES_OFF + POPUP_PAGES_MAX * POPUP_PAGE_STRIDE < RAM_FULL_HI) {
                TutorialSnap ps;
                memset(&ps, 0, sizeof ps);
                ReadPopupPages(lay, &ps);
                if (ps.state == 2) {
                    m->kind = kMenuMessage;
                    m->count = 1;
                    m->itemIndex = 0;
                    snprintf(m->msgTitle, sizeof m->msgTitle, "%s", ps.title);
                    snprintf(m->msgBody, sizeof m->msgBody, "%s", ps.body);
                    return;
                }
                if (ps.state == 1) {
                    m->kind = kMenuUntracked;   // popup whose text did not resolve
                    return;
                }
            }
        }
    }
    // --- the battle UI root: pause cursor and post-battle menu ---
    uint32_t ui = R32(UI_PTR);
    if (InRam(ui)) {
        uint32_t state = 0, timer = 0;
        ReadCtx(&state, &timer);
        uint32_t base = CachedBase();
        bool paused = false;
        if (state == STATE_FIGHT && base) {
            bool any = false;
            for (int i = 0; i < FIGHTER_SLOTS; i++)
                if (SlotPlausible(base + (uint32_t) i * FIGHTER_STRIDE, nullptr)) any = true;
            if (any) paused = R32(base + OFF_PAUSE_FLAG) == 8u;
        }
        if (paused) {
            uint32_t c = R32(ui + PAUSE_CUR);
            uint32_t rows = R32(ui + PAUSE_ROWS_OFF);
            if (rows == 0u || rows > 6u) rows = 6u;   // fixture/unknown: legacy six-row list
            static const int kMap4[4] = { 0, 1, 4, 5 };   // Free Battle: no CPU / reset rows
            static const int kMap3[3] = { 0, 1, 5 };      // story battle: no Re-select Character
            int ri = -1;
            if (rows == 6u && c < 6u) ri = (int) c;
            else if (rows == 4u && c < 4u) ri = kMap4[c];
            else if (rows == 3u && c < 3u) ri = kMap3[c];
            else if (rows == 5u && c < 5u) ri = (int) c;
            if (ri >= 0) {
                m->kind = kMenuPause;
                m->cursor = (int) c;
                m->count = (int) rows;
                m->itemIndex = ri;
                m->row = kPauseRows[ri];
                return;
            }
        }
        if (state == STATE_RESULT) {
            uint32_t mc = R32(ui + MENU_CTX_UI);
            if (InRam(mc)) {
                uint32_t c = R32(mc + POST_CUR);
                if (c < 4u) {
                    m->kind = kMenuPostBattle;
                    m->cursor = (int) c;
                    m->count = 4;
                    m->itemIndex = (int) c;
                    m->row = kPostRows[c];
                    return;
                }
            }
        }
    }

    // --- the active UI layer decides the screen family ---
    uint32_t layer = R32(LAYER_PTR);
    if (!InRam(layer)) {
        // First-run (New Game) player-name entry: the PSP system keyboard is up and no
        // layer is published; the name-entry context static carries the live text field.
        ReadNewGameNameEntry(R32(NAME_CTX_PTR), m);
        return;
    }
    uint32_t vt = R32(layer + 0x40);
    if (vt == VT_TITLEMENU) {
        // The Press-START splash shares this layer/vtable; its three UI animation-state
        // fields are 0..3 and it leaves the cursor word at 0. Only the settled 3-row
        // title menu (5,4,5) is claimed, so the splash never speaks a menu row.
        if (R32(layer + TM_STATE_A) != 5u || R32(layer + TM_STATE_B) != 4u ||
            R32(layer + TM_STATE_C) != 5u) return;
        uint32_t row = R32(layer + TM_ROW);
        if (row >= 3u) return;
        m->kind = kMenuTitle;
        m->cursor = (int) row;
        m->count = 3;
        m->itemIndex = (int) row;
        m->row = kTitleRows[row];
        return;
    }
    if (vt == VT_MAINMENU) {
        uint32_t ctx = R32(layer + M_CTX);
        if (!InRam(ctx)) return;
        uint32_t row = R32(ctx + M_ROW);
        if (row >= 4u) return;
        uint32_t w0 = R32(ctx + M_WIN);
        if (w0 > 6u) return;
        for (uint32_t i = 1; i < 5; i++)
            if (R32(ctx + M_WIN + i * 4u) != (w0 + i) % 7u) return;   // window is consecutive mod 7
        uint32_t idx = (w0 + row) % 7u;   // the window wraps with the list (live: [6,0,1,2,3])
        m->kind = kMenuMain;
        m->cursor = (int) row;
        m->count = 7;
        m->itemIndex = (int) idx;
        m->row = kMainRows[idx];
        return;
    }
    if (vt == VT_CHARSEL) {
        uint32_t cs = R32(layer + CS_CTX_REL);
        if (!InRam(cs)) return;
        uint32_t mode = R32(cs + M_MODE);
        if (mode == 1u) {
            uint32_t sel = R32(cs + M_SEL);
            if (sel >= (uint32_t) ROSTER_SLOTS) return;
            uint32_t np = R32(cs + M_NAMEPTR);
            if (InRam(np)) ReadU16Ascii(np, m->playerName, sizeof m->playerName);
            if (m->playerName[0] == 0) return;               // no readable player name: refuse
            m->kind = kMenuRoster;
            m->cursor = (int) sel;
            m->count = ROSTER_SLOTS;
            m->itemIndex = (int) sel;
            m->row = (sel < (uint32_t) (sizeof kRosterName / sizeof kRosterName[0]))
                         ? kRosterName[sel] : nullptr;
            return;
        }
        if (mode == 4u) {
            uint32_t c = R32(cs + M_CUSTCUR);
            if (c >= 4u) return;
            uint32_t np = R32(cs + M_NAMEPTR);
            if (InRam(np)) ReadU16Ascii(np, m->playerName, sizeof m->playerName);
            if (m->playerName[0] == 0) return;
            m->kind = kMenuCharCustom;
            m->cursor = (int) c;
            m->count = 4;
            m->itemIndex = (int) c;
            m->row = kCustomRows[c];
            return;
        }
        // Customize submenu (Customize Character / Item Shop): the character-select
        // ctx is resident but neither list mode is active; its own ctx carries the cursor.
        uint32_t cu = R32(layer + CU_CTX_REL);
        if (InRam(cu) && R32(cu + CU_ACTIVE) == 4u) {
            uint32_t c = R32(cu + CU_CUR);
            if (c < 2u) {
                m->kind = kMenuCustomize;
                m->cursor = (int) c;
                m->count = 2;
                m->itemIndex = (int) c;
                m->row = kCustMenuRows[c];
                return;
            }
        }
        // Customize 1..3 / Distribute D-Points screens: mode 0xFFFFFFFF and the
        // custom-panel cursor +0x9C names the open row (0 Distribute, 1..3 Customize N).
        if (mode == 0xFFFFFFFFu) {
            uint32_t cc = R32(cs + M_CUSTCUR);
            if (cc < 4u) {
                if (cc == 0u) {
                    m->kind = kMenuDistribute;
                    m->cursor = 0;
                    m->count = 1;
                    m->itemIndex = 0;
                    m->row = kCustomRows[0];
                    if (!ReadDPanel(R32(layer + DP_PANEL_REL), m)) m->kind = kMenuUntracked;
                    return;
                }
                m->kind = kMenuCustomStat;
                m->cursor = (int) cc;
                m->count = 4;
                m->itemIndex = (int) cc;
                m->row = kCustomRows[cc];
                uint32_t sp = R32(layer + STAT_PANEL_REL);
                m->haveStats = false;
                if (InRam(sp)) {
                    int a, d, t;
                    if (ReadGaugeVal(R32(sp + 0x74u), &a) && ReadGaugeVal(R32(sp + 0x78u), &d) &&
                        ReadGaugeVal(R32(sp + 0x7Cu), &t)) {
                        m->haveStats = true;
                        m->atk = a; m->def = d; m->tec = t;
                    }
                }
                ReadDPanel(R32(layer + DP_PANEL_REL), m);    // optional values; haveD fails closed
                return;
            }
        }
        m->kind = kMenuUntracked;   // Select Form / Select Color in this flow: not reached live (scoped negative)
        return;
    }
    if (vt == VT_BATTLESEL) {
        uint32_t c = R32(layer + BS_CUR);
        if (c >= 3u) return;
        m->kind = kMenuBattleSel;
        m->cursor = (int) c;
        m->count = 3;
        m->itemIndex = (int) c;
        m->row = kBattleSelRows[c];
        return;
    }
    if (vt == VT_FREEBTL) {
        uint32_t fc = R32(layer + FB_CTX_OFF);
        if (!InRam(fc)) return;
        uint32_t mode = R32(fc + M_MODE);
        if (mode == 0u) {
            uint32_t p = R32(fc + M_PANEL);
            if (p >= 4u) return;
            m->kind = kMenuLobby;
            m->cursor = (int) p;
            m->count = 4;
            m->itemIndex = (int) p;
            m->panel = (int) p;
            m->row = kLobbyPanels[p];
            ReadLobbySummary(layer, m);
            return;
        }
        if (mode == 1u) {
            uint32_t sel = R32(fc + M_SEL);
            if (sel >= (uint32_t) ROSTER_SLOTS) return;
            m->kind = kMenuRoster;
            m->cursor = (int) sel;
            m->count = ROSTER_SLOTS;
            m->itemIndex = (int) sel;
            m->row = (sel < (uint32_t) (sizeof kRosterName / sizeof kRosterName[0]))
                         ? kRosterName[sel] : nullptr;
            return;
        }
        if (mode == 2u) {
            uint32_t c = R32(fc + FORM_CUR);
            if (c >= (uint32_t) FORM_MAX) return;
            m->kind = kMenuFormSel;
            m->cursor = (int) c;
            m->count = FORM_MAX;
            m->itemIndex = (int) c;
            m->row = nullptr;
            return;
        }
        if (mode == 3u) {
            uint32_t c = R32(fc + COLOR_CUR);
            if (c >= (uint32_t) COLOR_MAX) return;
            m->kind = kMenuColorSel;
            m->cursor = (int) c;
            m->count = COLOR_MAX;
            m->itemIndex = (int) c;
            m->row = kColorRows[c];
            return;
        }
        if (mode == 5u) {
            uint32_t c = R32(fc + OK_CUR);
            if (c >= 5u) return;
            m->kind = kMenuLobbyOk;
            m->cursor = (int) c;
            m->count = 5;
            m->itemIndex = (int) c;
            m->row = kLobbyOkRows[c];
            ReadLobbySummary(layer, m);
            return;
        }
        if (mode == 7u) {
            uint32_t c = R32(STAGE_CUR);
            if (c >= (uint32_t) STAGE_COUNT) return;
            m->kind = kMenuStageSel;
            m->cursor = (int) c;
            m->count = STAGE_COUNT;
            m->itemIndex = (int) c;
            m->row = kStageRows[c];
            return;
        }
        {
            int row = (mode == 8u) ? 0 : (mode == 10u) ? 1 : (mode == 11u) ? 2 : (mode == 9u) ? 3 : -1;
            if (row >= 0) {
                m->kind = kMenuStageSettings;
                m->cursor = row;
                m->count = 4;
                m->itemIndex = row;
                m->row = kStageSettingRows[row];
                m->haveSetting = false;
                if (mode == 8u) {
                    uint32_t v = R32(fc + STAGE_TL_OFF);
                    if (v < (uint32_t) STAGE_TL_COUNT) {
                        static const char* kTL[STAGE_TL_COUNT] = { "60", "120", "180", "240", "No time limit" };
                        snprintf(m->settingVal, sizeof m->settingVal, "%s", kTL[v]);
                        m->haveSetting = true;
                    }
                } else if (mode == 10u || mode == 11u) {
                    uint32_t v = R32(fc + (mode == 10u ? STAGE_SENZU_A : STAGE_SENZU_B));
                    if (v < 5u) {
                        snprintf(m->settingVal, sizeof m->settingVal, "%u", v);
                        m->haveSetting = true;
                    }
                } else if (mode == 9u) {
                    uint32_t v = R32(fc + STAGE_MUSIC_OFF);
                    if (v < (uint32_t) STAGE_MUSIC_TRACKS) {
                        char t[MSG_MAX_LEN + 8] = { 0 };
                        if (ResolveUiLine(MUSIC_MSG_BASE + v, t, sizeof t) && t[0]) {
                            FoldLines(t);
                            snprintf(m->settingVal, sizeof m->settingVal, "%u. %s", v + 1u, t);
                            m->haveSetting = true;
                        }
                    }
                }
                return;
            }
        }
        m->kind = kMenuUntracked;
        return;
    }
    if (vt == VT_DWCHAPTER) {
        uint32_t ctx = R32(layer + M_CTX);
        if (!InRam(ctx) || ctx + DW_CH_TITLE + 4u >= RAM_FULL_HI || R32(ctx + 0x40) != VT_DWCTX) {
            m->kind = kMenuUntracked;
            return;
        }
        uint32_t num = R32(ctx + DW_CH_NUM);
        uint32_t tid = R32(ctx + DW_CH_TITLE);
        if (num >= 1u && num <= (uint32_t) DW_CH_COUNT && tid != 0u && tid != 0xFFFFFFFFu) {
            char t[200] = { 0 };
            if (ResolveUiLine(tid, t, sizeof t) && t[0]) {
                FoldLines(t);
                m->kind = kMenuDragonChapter;
                m->chapterNum = (int) num;
                snprintf(m->chapterTitle, sizeof m->chapterTitle, "%s", t);
                m->cursor = (int) (num - 1u);
                m->count = DW_CH_COUNT;
                m->itemIndex = (int) (num - 1u);
                m->row = nullptr;
                return;
            }
        }
        m->kind = kMenuUntracked;
        return;
    }
    if (vt == VT_MPLAYER) {
        uint32_t state = R32(layer + MP_STATE_OFF);
        uint32_t cnt = R32(layer + MP_COUNT_OFF);
        if (layer + MP_NODE4_REL + MP_NODE_VT + 4u >= RAM_FULL_HI) return;
        bool nodesOk = R32(layer + MP_NODE2_REL + MP_NODE_VT) == VT_MPSELECT &&
                       R32(layer + MP_NODE3_REL + MP_NODE_VT) == VT_MPFLOW &&
                       R32(layer + MP_NODE4_REL + MP_NODE_VT) == VT_MPROOMLIST;
        if (!nodesOk || cnt != state) {
            m->kind = kMenuUntracked;
            return;
        }
        if (state == 1u) {
            // Select Room: node2+0xC0 u16 row flag 1 = Create New Room, 0 = a room-list entry
            // whose inline UTF-16 name is at node2+0xC2.
            uint32_t rowFlag = R16(layer + MP_NODE2_REL + MP_NODE2_SEL);
            if (rowFlag == 1u) {
                m->kind = kMenuMpSelectRoom;
                m->cursor = 0; m->count = 1; m->itemIndex = 0;
                m->row = "Create New Room";
                return;
            }
            if (rowFlag == 0u) {
                char nm[32] = { 0 };
                size_t k = 0; bool ok = true;
                for (; k + 1 < sizeof nm && k < 12u; k++) {
                    uint16_t chh = R16(layer + MP_NODE2_REL + MP_NODE2_NAME + (uint32_t) (k * 2u));
                    if (!chh) break;
                    if (chh < 0x20u || chh > 0x7Eu) { ok = false; break; }
                    nm[k] = (char) chh;
                }
                if (ok && k > 0) {
                    nm[k] = 0;
                    snprintf(m->mpName, sizeof m->mpName, "Room %s", nm);
                    m->kind = kMenuMpSelectRoom;
                    m->cursor = 1; m->count = 2; m->itemIndex = 1;
                    m->row = m->mpName;
                    return;
                }
            }
            m->kind = kMenuUntracked;
            return;
        }
        if (state == 3u) {
            // Create New Room: focused row at node3+0xA0 (0 Mode, 1 Use Custom Character),
            // settings bits at node3+0xA4 (byte0 Mode, byte1 Custom, byte2 == 1).
            uint32_t row = R32(layer + MP_NODE3_REL + MP_ROW_OFF);
            uint32_t vals = R32(layer + MP_NODE3_REL + MP_VALS_OFF);
            if (row < 2u && (vals & 0xFF000000u) == 0u && ((vals >> 16) & 0xFFu) == 1u &&
                (vals & 0xFFu) <= 1u && ((vals >> 8) & 0xFFu) <= 1u) {
                m->kind = kMenuMpCreateRoom;
                m->cursor = (int) row; m->count = 2; m->itemIndex = (int) row;
                m->row = kMpCreateRows[row];
                m->haveMpRowVal[0] = m->haveMpRowVal[1] = false;
                m->mpRowVal[0][0] = m->mpRowVal[1][0] = 0;
                char v[MSG_MAX_LEN + 8] = { 0 };
                uint32_t modeId = ((vals & 0xFFu) == 0u) ? MSG_MP_FREEBATTLE : MSG_MP_BATTLESEL;
                if (ResolveUiLine(modeId, v, sizeof v) && v[0]) {
                    snprintf(m->mpRowVal[0], sizeof m->mpRowVal[0], "%s", v);
                    m->haveMpRowVal[0] = true;
                }
                char v2[MSG_MAX_LEN + 8] = { 0 };
                uint32_t custId = (((vals >> 8) & 0xFFu) == 0u) ? MSG_MP_NO : MSG_MP_YES;
                if (ResolveUiLine(custId, v2, sizeof v2) && v2[0]) {
                    snprintf(m->mpRowVal[1], sizeof m->mpRowVal[1], "%s", v2);
                    m->haveMpRowVal[1] = true;
                }
                return;
            }
            m->kind = kMenuUntracked;
            return;
        }
        if (state == 5u) {
            // Room waiting screen: network room state root -> +0x1FF8. Slot i name is UTF-16
            // at state+i*0x74; +0x1D1 joined count, +0x1D2 mode, +0x1D3 custom. Every slot
            // and setting fails closed on its own; host is slot 0 (1P).
            uint32_t root = R32(MP_ROOM_ROOT);
            if (!InRam(root)) { m->kind = kMenuUntracked; return; }
            uint32_t rs = root + MP_ROOM_STATE;
            if (rs + MP_ROOM_CUSTOM + 1u >= RAM_FULL_HI) { m->kind = kMenuUntracked; return; }
            uint32_t count = R8(rs + MP_ROOM_COUNT);
            if (count < 1u || count > 4u) { m->kind = kMenuUntracked; return; }
            uint32_t mode = R8(rs + MP_ROOM_MODE);
            uint32_t custom = R8(rs + MP_ROOM_CUSTOM);
            for (int i = 0; i < 4; i++) {
                m->lobbyOk[i] = false;
                m->lobbyLine[i][0] = 0;
                if ((uint32_t) i >= count) continue;          // empty slot
                char nm[32] = { 0 };
                size_t k = 0; bool ok = true;
                for (; k + 1 < sizeof nm && k < 20u; k++) {
                    uint16_t chh = R16(rs + (uint32_t) i * MP_ROOM_STRIDE + (uint32_t) (k * 2u));
                    if (!chh) break;
                    if (chh < 0x20u || chh > 0x7Eu) { ok = false; break; }
                    nm[k] = (char) chh;
                }
                if (ok && k > 0 && k < sizeof nm) {
                    nm[k] = 0;
                    snprintf(m->lobbyLine[i], sizeof m->lobbyLine[i], "%s", nm);
                    m->lobbyOk[i] = true;
                }
            }
            m->kind = kMenuMpRoom;
            m->mpJoined = (int) count;
            m->cursor = 0; m->count = 4; m->itemIndex = 0;
            m->row = m->lobbyOk[0] ? m->lobbyLine[0] : nullptr;
            m->haveMpMode = false; m->mpMode[0] = 0;
            {
                char v[MSG_MAX_LEN + 8] = { 0 };
                uint32_t mid = (mode < 4u) ? MSG_MP_BATTLESEL : MSG_MP_FREEBATTLE;
                if (ResolveUiLine(mid, v, sizeof v) && v[0]) {
                    snprintf(m->mpMode, sizeof m->mpMode, "%s", v);
                    m->haveMpMode = true;
                }
            }
            m->haveMpCustom = false; m->mpCustom[0] = 0;
            {
                char v[MSG_MAX_LEN + 8] = { 0 };
                uint32_t mid = custom ? MSG_MP_YES : MSG_MP_NO;
                if (ResolveUiLine(mid, v, sizeof v) && v[0]) {
                    snprintf(m->mpCustom, sizeof m->mpCustom, "%s", v);
                    m->haveMpCustom = true;
                }
            }
            m->haveMpStatus = false; m->mpStatus[0] = 0;
            {
                char v[160] = { 0 };
                uint32_t mid = (count == 1u) ? MSG_MP_WAIT : MSG_MP_WAIT2;
                if (ResolveUiLine(mid, v, sizeof v) && v[0]) {
                    FoldLines(v);
                    snprintf(m->mpStatus, sizeof m->mpStatus, "%s", v);
                    m->haveMpStatus = true;
                }
            }
            return;
        }
        m->kind = kMenuUntracked;
        return;
    }
    if (vt == VT_OPTIONFLOW) {
        uint32_t ne = R32(layer + NE_CTX_REL);
        if (InRam(ne) && ne + NE_MAXLEN_OFF + 4u < RAM_FULL_HI && R32(ne + 0x40) == VT_NAMEENTRY) {
            uint32_t buf = R32(ne + NE_NAME_OFF);
            uint32_t maxLen = R32(ne + NE_MAXLEN_OFF);
            uint32_t cap = R32(ne + NE_CAP_OFF);
            if (cap >= 4u && cap <= 64u && maxLen >= 1u && maxLen <= cap &&
                InRam(buf) && buf + cap * 2u + 2u < RAM_FULL_HI) {
                // The PSP OSK (PPSSPP's HLE dialog) updates this buffer on every key
                // (live: delete took "1111111111" to 8 chars at once, typing added two),
                // while +0x134 stays the field's max length. Scan to the NUL.
                bool ok = true;
                uint32_t len = 0;
                for (; len < cap && len < (uint32_t) (sizeof m->typedName - 1); len++) {
                    uint16_t chh = R16(buf + len * 2u);
                    if (!chh) break;
                    if (chh < 0x20u || chh > 0x7Eu || len >= maxLen) { ok = false; break; }
                    m->typedName[len] = (char) chh;
                }
                if (ok) {
                    m->typedName[len] = 0;
                    m->kind = kMenuNameEntry;
                    m->cursor = g_neRow * 12 + g_neCol;
                    m->count = 48;
                    m->itemIndex = m->cursor;
                    return;
                }
            }
            m->kind = kMenuUntracked;
        }
        // Option menu list: R32(layer+0x14) ctx vtable 0x08A91058, cursor +0x70 (0..3
        // within the 4 visible rows) and 5-slot window +0x74 consecutive mod 7.
        uint32_t opt = R32(layer + OPT_CTX_REL);
        if (InRam(opt) && opt + OPT_WIN_OFF + 16u < RAM_FULL_HI && R32(opt + 0x40) == VT_OPTMENU) {
            uint32_t cur = R32(opt + OPT_ROW_OFF);
            uint32_t w0 = R32(opt + OPT_WIN_OFF);
            if (cur < OPT_ROW_MAX && w0 < OPT_COUNT) {
                bool winOk = true;
                for (uint32_t i = 1; i < 5u; i++)
                    if (R32(opt + OPT_WIN_OFF + i * 4u) != (w0 + i) % OPT_COUNT) { winOk = false; break; }
                if (winOk) {
                    uint32_t idx = (w0 + cur) % OPT_COUNT;
                    m->kind = kMenuOption;
                    m->cursor = (int) cur;
                    m->count = (int) OPT_COUNT;
                    m->itemIndex = (int) idx;
                    m->row = kOptionRows[idx];
                    m->haveMpValue = false;
                    m->mpValue[0] = 0;
                    if (idx == 3u || idx == 5u) {
                        uint32_t mgr = R32(STAT_MGR_PTR);
                        if (InRam(mgr) && mgr + OPT_CFG_REL + 0xCu < RAM_FULL_HI) {
                            uint32_t cfg = mgr + OPT_CFG_REL;
                            if (R32(cfg) == OPT_CFG_MAGIC &&
                                (R32(cfg + 4u) & 0x00FFFFFFu) == OPT_CFG_MAGIC2) {
                                uint32_t flag = R8(cfg + (idx == 3u ? OPT_CFG_INSTALL : OPT_CFG_AUTOSAVE));
                                if (flag <= 1u) {
                                    char v[MSG_MAX_LEN + 8] = { 0 };
                                    if (ResolveUiLine(flag ? MSG_OPT_ON : MSG_OPT_OFF, v, sizeof v) && v[0]) {
                                        snprintf(m->mpValue, sizeof m->mpValue, "%s", v);
                                        m->haveMpValue = true;
                                    }
                                }
                            }
                        }
                    }
                    return;
                }
            }
            m->kind = kMenuUntracked;
            return;
        }
        return;
    }
    if (vt == VT_LOBBYFLOW) {
        uint32_t ctx0 = R32(layer + M_CTX);
        if (!InRam(ctx0)) return;
        // The Training mode menu (Battle Guide / Free Training) is a statically
        // placed context in the same layer; its vtable and back-link identify it,
        // and the flow state marks it hidden (0xFFFFFFFF) on every other screen
        // of this flow (measured in 10 dumps: mode menu vs lobby / roster / form).
        uint32_t st = R32(ctx0 + M_STATE);
        if (R32(TR_MENU_CTX) == VT_TRMENU && R32(TR_MENU_CTX + TRM_PARENT) == ctx0 &&
            InRam(st) && R32(st + TRM_HIDDEN) == 0xFFFFFFFFu &&
            R32(TR_MENU_CTX + TRM_CUR) < 2u) {
            uint32_t c = R32(TR_MENU_CTX + TRM_CUR);
            m->kind = kMenuTrainingMenu;
            m->cursor = (int) c;
            m->count = 2;
            m->itemIndex = (int) c;
            m->row = kTrainingMenuRows[c];
            return;
        }
        if (!InRam(st)) return;
        uint32_t gc = R32(st + M_STATE_GRID);
        if (!InRam(gc)) return;
        uint32_t mode = R32(gc + M_MODE);
        if (mode == 0u) {
            uint32_t p = R32(gc + M_PANEL);
            if (p >= 4u) return;
            uint32_t np = R32(gc + M_NAMEPTR);
            if (InRam(np)) ReadU16Ascii(np, m->playerName, sizeof m->playerName);
            m->kind = kMenuLobby;
            m->cursor = (int) p;
            m->count = 4;
            m->itemIndex = (int) p;
            m->panel = (int) p;
            m->row = kLobbyPanels[p];
            return;
        }
        if (mode == 1u) {
            uint32_t sel = R32(gc + M_SEL);
            if (sel >= (uint32_t) ROSTER_SLOTS) return;
            uint32_t np = R32(gc + M_NAMEPTR);
            if (InRam(np)) ReadU16Ascii(np, m->playerName, sizeof m->playerName);
            if (m->playerName[0] == 0) return;
            m->kind = kMenuRoster;
            m->cursor = (int) sel;
            m->count = ROSTER_SLOTS;
            m->itemIndex = (int) sel;
            m->row = (sel < (uint32_t) (sizeof kRosterName / sizeof kRosterName[0]))
                         ? kRosterName[sel] : nullptr;
            return;
        }
        if (mode == 2u) {
            uint32_t c = R32(gc + FORM_CUR);
            if (c >= (uint32_t) FORM_MAX) return;
            m->kind = kMenuFormSel;
            m->cursor = (int) c;
            m->count = FORM_MAX;
            m->itemIndex = (int) c;
            m->row = nullptr;
            return;
        }
        if (mode == 3u) {
            uint32_t c = R32(gc + COLOR_CUR);
            if (c >= (uint32_t) COLOR_MAX) return;
            m->kind = kMenuColorSel;
            m->cursor = (int) c;
            m->count = COLOR_MAX;
            m->itemIndex = (int) c;
            m->row = kColorRows[c];
            return;
        }
        uint32_t pf = R32(gc + M_PANEL);
        m->kind = kMenuUntracked;   // other lobby-flow sub-panels
        m->panel = (int) (pf < 4u ? pf : 0u);
        return;
    }
}

/// One spoken line for a system message dialog: title and body when both resolve, whichever
/// one resolves otherwise, and an explicit refusal when neither does.
static void MessageLine(const MenuState& m, char* out, size_t cap)
{
    if (m.msgTitle[0] && m.msgBody[0]) snprintf(out, cap, "Message. %s %s", m.msgTitle, m.msgBody);
    else if (m.msgTitle[0]) snprintf(out, cap, "Message. %s", m.msgTitle);
    else if (m.msgBody[0]) snprintf(out, cap, "Message. %s", m.msgBody);
    else snprintf(out, cap, "Message. Text not readable.");
}

static const char* MenuScreenName(const MenuState& m)
{
    switch (m.kind) {
        case kMenuMpSelectRoom: return "Select Room";
        case kMenuMpCreateRoom: return "Create New Room";
        case kMenuMpRoom:       return "Room";
        case kMenuMpConfirm:    return "Confirm";
        case kMenuOption:     return "Option";
        case kMenuTitle:      return "Title menu";
        case kMenuMain:       return "Main Menu";
        case kMenuPause:      return "Battle paused";
        case kMenuPostBattle: return "Post-battle menu";
        case kMenuRoster:     return "Character Select";
        case kMenuCharCustom: return "Character Select, Custom";
        case kMenuCustomize:  return "Customize";
        case kMenuLobby:      return "Team Setup";
        case kMenuBattleSel:  return "Battle Selection";
        case kMenuTrainingMenu: return "Training";
        case kMenuConfirm:    return "Confirm";
        case kMenuMessage:    return "Message";
        case kMenuLobbyOk:    return "Lobby";
        case kMenuStageSel:   return "Map Select";
        case kMenuStageSettings: return "Map Select settings";
        case kMenuFormSel:    return "Select Form";
        case kMenuColorSel:   return "Select Color";
        case kMenuDistribute: return "Distribute D-Points";
        case kMenuCustomStat: return "Customize";
        case kMenuDragonChapter: return "Dragon Walker chapter";
        case kMenuNameEntry:  return "Player name entry";
        case kMenuUntracked:  return "Menu not tracked";
        default:              return "";
    }
}

/// Full spoken line for the Multiplayer Room waiting screen: joined slots with host name
/// and OK!, empty slots, Host / Mode / Custom and the status message, each failing closed
/// on its own.
static void MpRoomLine(const MenuState& m, char* out, size_t cap)
{
    char tmp[512];
    int p = snprintf(tmp, sizeof tmp, "Room.");
    static const char* const kSlot[4] = { "1P", "2P", "3P", "4P" };
    for (int i = 0; i < 4 && p > 0 && (size_t) p < sizeof tmp; i++) {
        if (i < m.mpJoined) {
            if (m.lobbyOk[i])
                p += snprintf(tmp + p, sizeof tmp - (size_t) p, " %s %s, OK!.", kSlot[i], m.lobbyLine[i]);
            else
                p += snprintf(tmp + p, sizeof tmp - (size_t) p, " %s name not readable.", kSlot[i]);
        } else {
            p += snprintf(tmp + p, sizeof tmp - (size_t) p, " %s empty.", kSlot[i]);
        }
    }
    if (p > 0 && (size_t) p < sizeof tmp) {
        if (m.lobbyOk[0])
            p += snprintf(tmp + p, sizeof tmp - (size_t) p, " Host %s.", m.lobbyLine[0]);
        else
            p += snprintf(tmp + p, sizeof tmp - (size_t) p, " Host name not readable.");
    }
    if (p > 0 && (size_t) p < sizeof tmp) {
        if (m.haveMpMode) p += snprintf(tmp + p, sizeof tmp - (size_t) p, " Mode %s.", m.mpMode);
        else p += snprintf(tmp + p, sizeof tmp - (size_t) p, " Mode not readable.");
    }
    if (p > 0 && (size_t) p < sizeof tmp) {
        if (m.haveMpCustom) p += snprintf(tmp + p, sizeof tmp - (size_t) p, " Custom %s.", m.mpCustom);
        else p += snprintf(tmp + p, sizeof tmp - (size_t) p, " Custom not readable.");
    }
    if (p > 0 && (size_t) p < sizeof tmp) {
        if (m.haveMpStatus) p += snprintf(tmp + p, sizeof tmp - (size_t) p, " %s", m.mpStatus);
        else p += snprintf(tmp + p, sizeof tmp - (size_t) p, " Status not readable.");
    }
    snprintf(out, cap, "%s", tmp);
}

/// The row line for the current selection, e.g. "Free Battle." or "Locked.".
static void MenuRowLine(const MenuState& m, char* out, size_t cap)
{
    if (m.kind == kMenuMpCreateRoom) {
        int r = (m.cursor >= 0 && m.cursor < 2) ? m.cursor : 0;
        if (m.haveMpRowVal[r]) snprintf(out, cap, "%s: %s.", kMpCreateRows[r], m.mpRowVal[r]);
        else snprintf(out, cap, "%s. Value not readable.", kMpCreateRows[r]);
        return;
    }
    if (m.kind == kMenuMpRoom) {
        MpRoomLine(m, out, cap);
        return;
    }
    if (m.kind == kMenuOption) {
        if (m.haveMpValue) snprintf(out, cap, "%s: %s.", m.row ? m.row : "Row", m.mpValue);
        else snprintf(out, cap, "%s.", m.row ? m.row : "Unknown row");
        return;
    }
    if (m.kind == kMenuRoster) {
        if (m.row) snprintf(out, cap, "%s.", m.row);
        else snprintf(out, cap, "Locked.");          // slot with no name plate on the measured save
        return;
    }
    if (m.kind == kMenuStageSel) {
        if (m.row) snprintf(out, cap, "%s.", m.row);
        else snprintf(out, cap, "Locked stage.");
        return;
    }
    if (m.kind == kMenuMain) {
        snprintf(out, cap, "%s.", m.row ? m.row : "Unknown row");
        return;
    }
    if (m.kind == kMenuUntracked) {
        if (m.cursor == 0 && m.row == nullptr) snprintf(out, cap, "This menu is not tracked yet.");
        else snprintf(out, cap, "Not tracked yet.");
        return;
    }
    if (m.kind == kMenuFormSel) {
        snprintf(out, cap, "Form %d.", m.cursor + 1);
        return;
    }
    if (m.kind == kMenuDistribute) {
        if (m.haveD) snprintf(out, cap, "D-points %d.", m.dPool);
        else snprintf(out, cap, "D-points not readable.");
        return;
    }
    if (m.kind == kMenuCustomStat) {
        if (m.haveStats) snprintf(out, cap, "Attack %d, defense %d, technique %d.", m.atk, m.def, m.tec);
        else snprintf(out, cap, "Stat values not readable.");
        return;
    }
    if (m.kind == kMenuMessage) {
        MessageLine(m, out, cap);
        return;
    }
    if (m.kind == kMenuDragonChapter) {
        snprintf(out, cap, "Chapter %d. %s.", m.chapterNum, m.chapterTitle[0] ? m.chapterTitle : "Title unreadable");
        return;
    }
    if (m.kind == kMenuStageSettings) {
        if (m.haveSetting) snprintf(out, cap, "%s: %s.", m.row ? m.row : "Setting", m.settingVal);
        else snprintf(out, cap, "%s. Value not readable.", m.row ? m.row : "Setting");
        return;
    }
    if (m.kind == kMenuLobbyOk) {
        if (m.cursor < 4 && m.lobbyOk[m.cursor])
            snprintf(out, cap, "%s. %s.", m.row ? m.row : "Row", m.lobbyLine[m.cursor]);
        else snprintf(out, cap, "%s.", m.row ? m.row : "Unknown row");
        return;
    }
    if (m.kind == kMenuNameEntry) {
        snprintf(out, cap, "Name %s. Key %c.", m.typedName[0] ? m.typedName : "(empty)",
                 KbKeyChar(g_neRow, g_neCol, g_neShift));
        return;
    }
    snprintf(out, cap, "%s.", m.row ? m.row : "Unknown row");
}

/// The full state line for WhereAmI / entry: screen name, row, player name where known.
static void MenuStateLine(const MenuState& m, char* out, size_t cap)
{
    switch (m.kind) {
        case kMenuMpSelectRoom:
            snprintf(out, cap, "Select Room. %s.", m.row ? m.row : "Unknown row");
            return;
        case kMenuMpCreateRoom:
            snprintf(out, cap, "Create New Room. Mode: %s. Use Custom Character: %s.",
                     m.haveMpRowVal[0] ? m.mpRowVal[0] : "not readable",
                     m.haveMpRowVal[1] ? m.mpRowVal[1] : "not readable");
            return;
        case kMenuMpRoom:
            MpRoomLine(m, out, cap);
            return;
        case kMenuMpConfirm:
            snprintf(out, cap, "Confirm. %s %s is selected.",
                     m.msgTitle[0] ? m.msgTitle : "", m.row ? m.row : "Unknown");
            return;
        case kMenuOption:
            if (m.haveMpValue)
                snprintf(out, cap, "Option. %s: %s, %d of %d.", m.row ? m.row : "Row",
                         m.mpValue, m.itemIndex + 1, m.count);
            else
                snprintf(out, cap, "Option. %s, %d of %d.", m.row ? m.row : "Row",
                         m.itemIndex + 1, m.count);
            return;
        case kMenuTitle:
            snprintf(out, cap, "Title menu. %s, %d of %d.", m.row ? m.row : "Unknown row",
                     m.itemIndex + 1, m.count);
            return;
        case kMenuMain:
            snprintf(out, cap, "Main Menu. %s, %d of %d.", m.row ? m.row : "Unknown row",
                     m.itemIndex + 1, m.count);
            return;
        case kMenuPause:
            snprintf(out, cap, "Battle paused. %s, %d of %d.", m.row ? m.row : "Unknown row",
                     m.cursor + 1, m.count);
            return;
        case kMenuPostBattle:
            snprintf(out, cap, "Post-battle menu. %s, %d of %d.", m.row ? m.row : "Unknown row",
                     m.cursor + 1, m.count);
            return;
        case kMenuRoster: {
            const char* n = m.row ? m.row : "Locked";
            snprintf(out, cap, "Character Select. %s, %d of %d%s%s%s.", n, m.cursor + 1,
                     m.count, m.playerName[0] ? ", player " : "", m.playerName[0] ? m.playerName : "",
                     "");
            return;
        }
        case kMenuCharCustom:
            snprintf(out, cap, "Character Select, Custom. %s, %d of %d.", m.row ? m.row : "Unknown row",
                     m.cursor + 1, m.count);
            return;
        case kMenuCustomize:
            snprintf(out, cap, "Customize. %s, %d of %d.", m.row ? m.row : "Unknown row",
                     m.cursor + 1, m.count);
            return;
        case kMenuLobby:
            snprintf(out, cap, "Team Setup. %s, panel %d of 4%s%s.", m.row ? m.row : "Unknown",
                     m.panel + 1, m.playerName[0] ? ", player " : "",
                     m.playerName[0] ? m.playerName : "");
            return;
        case kMenuBattleSel:
            snprintf(out, cap, "Battle Selection. %s, %d of 3.", m.row ? m.row : "Unknown row",
                     m.cursor + 1);
            return;
        case kMenuTrainingMenu:
            snprintf(out, cap, "Training. %s, %d of 2.", m.row ? m.row : "Unknown row",
                     m.cursor + 1);
            return;
        case kMenuConfirm:
            snprintf(out, cap, "Confirm. Yes or No. %s is selected.",
                     m.row ? m.row : "Unknown");
            return;
        case kMenuMessage:
            MessageLine(m, out, cap);
            return;
        case kMenuLobbyOk:
            if (m.cursor < 4 && m.lobbyOk[m.cursor])
                snprintf(out, cap, "Lobby. %s. %s, %d of 5.", m.row ? m.row : "Row",
                         m.lobbyLine[m.cursor], m.cursor + 1);
            else
                snprintf(out, cap, "Lobby. %s, %d of 5.", m.row ? m.row : "Unknown row",
                         m.cursor + 1);
            return;
        case kMenuDragonChapter:
            snprintf(out, cap, "Dragon Walker chapter select. Chapter %d. %s.", m.chapterNum,
                     m.chapterTitle[0] ? m.chapterTitle : "Title unreadable");
            return;
        case kMenuNameEntry:
            snprintf(out, cap, "Player name entry. Name %s. Key %c.",
                     m.typedName[0] ? m.typedName : "(empty)",
                     KbKeyChar(g_neRow, g_neCol, g_neShift));
            return;
        case kMenuStageSel:
            snprintf(out, cap, "Map Select. %s, %d of %d.", m.row ? m.row : "Locked",
                     m.cursor + 1, m.count);
            return;
        case kMenuStageSettings:
            if (m.haveSetting)
                snprintf(out, cap, "Map Select settings. %s: %s. Row %d of 4.",
                         m.row ? m.row : "Setting", m.settingVal, m.cursor + 1);
            else
                snprintf(out, cap, "Map Select settings. %s. Value not readable. Row %d of 4.",
                         m.row ? m.row : "Setting", m.cursor + 1);
            return;
        case kMenuFormSel:
            snprintf(out, cap, "Select Form. Form %d.", m.cursor + 1);
            return;
        case kMenuColorSel:
            snprintf(out, cap, "Select Color. %s.", m.row ? m.row : "Unknown row");
            return;
        case kMenuDistribute:
            if (!m.haveD) { snprintf(out, cap, "Distribute D-Points. Values not readable."); return; }
            snprintf(out, cap,
                     "Distribute D-Points. D-points %d. Ability limit %d. Character D-points %d of %d.",
                     m.dPool, m.abilityLimit, m.dNow, m.dMax);
            return;
        case kMenuCustomStat:
            if (!m.haveStats) {
                snprintf(out, cap, "%s. Stat values not readable.", m.row ? m.row : "Customize");
                return;
            }
            if (m.haveD)
                snprintf(out, cap,
                         "%s. Attack %d, defense %d, technique %d. Ability limit %d. "
                         "Character D-points %d of %d.",
                         m.row ? m.row : "Customize", m.atk, m.def, m.tec, m.abilityLimit,
                         m.dNow, m.dMax);
            else
                snprintf(out, cap, "%s. Attack %d, defense %d, technique %d.",
                         m.row ? m.row : "Customize", m.atk, m.def, m.tec);
            return;
        case kMenuUntracked:
            snprintf(out, cap, "This menu is not tracked yet.");
            return;
        default:
            snprintf(out, cap, "No menu.");
            return;
    }
}

static MenuKind g_menuKind = kMenuNone;
static int g_menuCursor = -1, g_menuItem = -1, g_menuPanel = -1;

/// Dedup key for ONE settled menu state: kind, cursor, item index, panel and a
/// hash of the visible row text (so long room lines still fit the key). The pad
/// echo and the frame watch share this key, per the announcement queue's rule
/// that the VALUE belongs in the key: the frame watch's re-announcement of the
/// row the echo already spoke is suppressed as a duplicate, while a moved cursor
/// or changed value produces a different key and is never swallowed.
static void MenuRowKey(const MenuState& m, char* out, size_t cap)
{
    char row[256];
    MenuRowLine(m, row, sizeof row);
    uint32_t h = 2166136261u;
    for (const unsigned char* p = (const unsigned char*) row; *p; p++) {
        h ^= (uint32_t) *p;
        h *= 16777619u;
    }
    snprintf(out, cap, "m:%d:%d:%d:%d:%08x", (int) m.kind, m.cursor, m.itemIndex,
             m.panel, (unsigned) h);
}

static void ResetMenuWatch(void)
{
    g_menuKind = kMenuNone;
    g_menuCursor = g_menuItem = g_menuPanel = -1;
    g_neRow = g_neCol = g_neShift = 0;
    g_neLastName[0] = 0;
}

/// One-time entry announcement on screen change, and the row line on cursor change.
static void MenuWatch(void)
{
    MenuState m;
    ReadMenu(&m);
    if (m.kind == kMenuNone) {
        g_menuKind = kMenuNone;
        g_menuCursor = g_menuItem = g_menuPanel = -1;
        return;
    }
    if (m.kind == kMenuNameEntry) {
        bool entered = g_menuKind != kMenuNameEntry;
        g_menuKind = m.kind;
        g_menuCursor = m.cursor;
        g_menuItem = m.itemIndex;
        g_menuPanel = m.panel;
        if (entered) {
            g_neRow = 0; g_neCol = 0; g_neShift = 0;   // game resets the grid cursor on entry
            char line[256];
            MenuStateLine(m, line, sizeof line);
            Say(line, "menu", oga::Priority::Normal);
            snprintf(g_neLastName, sizeof g_neLastName, "%s", m.typedName);
        } else if (strcmp(m.typedName, g_neLastName) != 0) {
            char line[128];
            if (m.typedName[0]) snprintf(line, sizeof line, "Name %s.", m.typedName);
            else snprintf(line, sizeof line, "Name empty.");
            Say(line, "menu", oga::Priority::Normal);
            snprintf(g_neLastName, sizeof g_neLastName, "%s", m.typedName);
        }
        return;
    }
    g_neLastName[0] = 0;
    bool entered = g_menuKind != m.kind;
    bool moved = entered || m.cursor != g_menuCursor || m.itemIndex != g_menuItem ||
                 m.panel != g_menuPanel;
    g_menuKind = m.kind;
    g_menuCursor = m.cursor;
    g_menuItem = m.itemIndex;
    g_menuPanel = m.panel;
    if (!moved) return;
    char line[256];
    if (entered) MenuStateLine(m, line, sizeof line);
    else MenuRowLine(m, line, sizeof line);
    char mk[64];
    MenuRowKey(m, mk, sizeof mk);
    SayKey(line, "menu", oga::Priority::Normal, mk);
}

// ---------------------------------------------------------------------------
// story watch: "Story scene." on entry, each new line as the player advances
// ---------------------------------------------------------------------------
static int      g_storySerial = 0;        // increments per story-scene entry
static bool     g_storyWasLive = false;
static int      g_storyLastKind = 0;
static int      g_storyLastCount = -1;
static uint32_t g_storyLastIds[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };

static void ResetStoryWatch(void)
{
    g_storySerial = 0;
    g_storyWasLive = false;
    g_storyLastKind = 0;
    g_storyLastCount = -1;
    for (int k = 0; k < (int) STORY_NARR_CAP; k++) g_storyLastIds[k] = 0;
    g_storyBlockGen++;
}

static bool StorySameLine(const StorySnap& st)
{
    if (st.kind != g_storyLastKind || st.idCount != g_storyLastCount) return false;
    for (int k = 0; k < st.idCount && k < (int) STORY_NARR_CAP; k++)
        if (g_storyLastIds[k] != st.ids[k]) return false;
    return true;
}

static void StoryRememberLine(const StorySnap& st)
{
    g_storyLastKind = (int) st.kind;
    g_storyLastCount = st.idCount;
    for (int k = 0; k < (int) STORY_NARR_CAP; k++) g_storyLastIds[k] = k < st.idCount ? st.ids[k] : 0;
}

/// Per-frame story watch. A new scene entry speaks "Story scene." once and then the line
/// showing now; each later line change speaks the new line. The dedup key carries the scene
/// serial so re-entering a cutscene speaks its lines again, while a repeated frame cannot.
static void StoryWatch(const Snapshot& s)
{
    const StorySnap& st = s.story;
    if (st.state != 2) {
        g_storyWasLive = false;
        return;
    }
    bool entered = !g_storyWasLive;
    if (entered) {
        g_storyWasLive = true;
        g_storySerial++;
        g_storyBlockGen++;
        char key[64];
        snprintf(key, sizeof key, "dbztt-story-head:%d", g_storySerial);
        SayKey("Story scene.", "story-head", oga::Priority::Normal, key);
        g_storyLastKind = 0;
        g_storyLastCount = -1;
    }
    if (!entered && StorySameLine(st)) return;
    char key[160];
    snprintf(key, sizeof key, "dbztt-story:%d:%d:%u:%u:%u:%u:%u:%u:%u:%u",
             g_storySerial, (int) st.kind, st.ids[0], st.ids[1], st.ids[2], st.ids[3],
             st.ids[4], st.ids[5], st.ids[6], st.ids[7]);
    SayKey(st.spoken, "story", oga::Priority::Normal, key);
    StoryRememberLine(st);
}

/// Story-scene commands. WhereAmI/Status speak the line position (line N of M within the
/// loaded chapter script run) and the line itself; NextUnactedAlly re-reads the current line;
/// MenuNext/MenuRight preview the following script line and MenuPrev/MenuLeft the preceding
/// one, without changing what the game shows. Outside a story scene returns false so the menu
/// readers keep their keys. A story box whose ids/text cannot be read refuses ("Story text not
/// readable.") instead of guessing.
static bool StoryCmd(Command cmd)
{
    Snapshot s;
    ReadSnapshot(&s);
    const StorySnap& st = s.story;
    if (st.state == 0) return false;
    bool isCmd = cmd == Command::WhereAmI || cmd == Command::Status ||
                 cmd == Command::NextUnactedAlly || cmd == Command::MenuNext ||
                 cmd == Command::MenuPrev || cmd == Command::MenuLeft ||
                 cmd == Command::MenuRight;
    if (!isCmd) return false;
    if (st.state == 1) {
        Say("Story text not readable.", "story", oga::Priority::High);
        return true;
    }
    switch (cmd) {
        case Command::WhereAmI:
        case Command::Status: {
            uint32_t blo = 0, bhi = 0;
            int bn = 0, bm = 0;
            char pos[96];
            if (StoryBlock(st.lineId, &blo, &bhi, &bn, &bm))
                snprintf(pos, sizeof pos, "Story scene, line %d of %d.", bn, bm);
            else
                snprintf(pos, sizeof pos, "Story scene.");
            Say(pos, "story-pos", oga::Priority::High);
            Say(st.spoken, "story", oga::Priority::High);
            return true;
        }
        case Command::NextUnactedAlly:
            Say(st.spoken, "story", oga::Priority::High);
            return true;
        case Command::MenuNext:
        case Command::MenuRight: {
            uint32_t blo = 0, bhi = 0;
            int bn = 0, bm = 0;
            bool haveBlock = StoryBlock(st.lineId, &blo, &bhi, &bn, &bm);
            uint32_t tlo = 0, thi = 0;
            if (!FindStoryTable(&tlo, &thi)) { Say("Story text not readable.", "story", oga::Priority::High); return true; }
            uint32_t end = haveBlock ? bhi : thi;
            uint32_t next = st.lineId + 1u;
            char text[STORY_TEXT_CAP];
            bool found = false;
            for (uint32_t id = next; id <= end && id >= next; id++) {
                if (ResolveStoryLine(id, text, sizeof text)) { found = true; break; }
            }
            if (found) Say(text, "story", oga::Priority::High);
            else Say("End of story scene.", "story", oga::Priority::High);
            return true;
        }
        case Command::MenuPrev:
        case Command::MenuLeft: {
            uint32_t blo = 0, bhi = 0;
            int bn = 0, bm = 0;
            bool haveBlock = StoryBlock(st.lineId, &blo, &bhi, &bn, &bm);
            uint32_t tlo = 0, thi = 0;
            if (!FindStoryTable(&tlo, &thi)) { Say("Story text not readable.", "story", oga::Priority::High); return true; }
            uint32_t start = haveBlock ? blo : tlo;
            char text[STORY_TEXT_CAP];
            bool found = false;
            if (st.lineId > start) {
                for (uint32_t id = st.lineId - 1u; id >= start; id--) {
                    if (ResolveStoryLine(id, text, sizeof text)) { found = true; break; }
                    if (id == start) break;
                }
            }
            if (found) Say(text, "story", oga::Priority::High);
            else Say("Start of story scene.", "story", oga::Priority::High);
            return true;
        }
        default:
            return false;
    }
}

// ---------------------------------------------------------------------------
// tutorial / help popup watch ("About Mission" pages over the field map)
// ---------------------------------------------------------------------------
static bool     g_tutWasLive = false;
static uint32_t g_tutLastTitle = 0, g_tutLastBody = 0;

static void ResetTutorialWatch(void)
{
    g_tutWasLive = false;
    g_tutLastTitle = 0;
    g_tutLastBody = 0;
}

static void TutorialSpeech(const TutorialSnap& st, char* out, size_t cap)
{
    int n;
    if (st.title[0] && st.body[0]) n = snprintf(out, cap, "Tutorial: %s. %s", st.title, st.body);
    else if (st.title[0]) n = snprintf(out, cap, "Tutorial: %s", st.title);
    else n = snprintf(out, cap, "Tutorial: %s", st.body);
    if (st.pages > 1 && n > 0 && (size_t) n < cap)
        snprintf(out + n, cap - (size_t) n, " Page %d of %d.", st.page + 1, st.pages);
}

/// Speak each tutorial page once when it appears or changes. The dedup key carries the two
/// page ids so the same page cannot be re-announced on later frames, while a new page does.
static void TutorialWatch(const Snapshot& s)
{
    const TutorialSnap& st = s.tutorial;
    if (st.state != 2) { g_tutWasLive = false; return; }
    bool changed = !g_tutWasLive || st.titleId != g_tutLastTitle || st.bodyId != g_tutLastBody;
    g_tutWasLive = true;
    if (!changed) return;
    char line[STORY_TEXT_CAP + 160];
    TutorialSpeech(st, line, sizeof line);
    char key[96];
    snprintf(key, sizeof key, "dbztt-tutorial:%u:%u:%d", st.titleId, st.bodyId, st.pages > 1 ? st.page : 0);
    SayKey(line, "tutorial", oga::Priority::Normal, key);
    g_tutLastTitle = st.titleId;
    g_tutLastBody = st.bodyId;
}

/// Tutorial popup commands: WhereAmI/Status/NextUnactedAlly speak the current page. Outside
/// a tutorial returns false so the field/menu readers keep their keys.
static bool TutorialCmd(Command cmd)
{
    Snapshot s;
    ReadSnapshot(&s);
    const TutorialSnap& st = s.tutorial;
    if (st.state == 0) return false;
    if (cmd != Command::WhereAmI && cmd != Command::Status && cmd != Command::NextUnactedAlly)
        return false;
    if (st.state == 1) {
        Say("Tutorial text not readable.", "tutorial", oga::Priority::High);
        return true;
    }
    char line[STORY_TEXT_CAP + 160];
    TutorialSpeech(st, line, sizeof line);
    Say(line, "tutorial", oga::Priority::High);
    return true;
}

// ---------------------------------------------------------------------------
// mission objective watch: speaks the mission title/list when it appears or changes
// ---------------------------------------------------------------------------
static int      g_missionLastCount = 0;
static uint32_t g_missionLastIds[MISSION_SLOTS] = { 0, 0, 0, 0 };

static void ResetMissionWatch(void)
{
    g_missionLastCount = 0;
    g_missionLastIds[0] = g_missionLastIds[1] = g_missionLastIds[2] = g_missionLastIds[3] = 0;
}

/// Per-frame mission watch. Announce on change only while the field screen owns the
/// moment (not during cutscenes, tutorials or battles). The 4-slot list is the live mission
/// objective list the pause banner renders; entry 0 is the mission title.
static void MissionWatch(const Snapshot& s)
{
    const MissionSnap& m = s.mission;
    if (s.phase != kPhaseField || s.story.state != 0 || s.tutorial.state != 0) return;
    if (m.state != 2) return;
    bool changed = m.count != g_missionLastCount;
    if (!changed) for (int k = 0; k < m.count; k++) if (m.ids[k] != g_missionLastIds[k]) changed = true;
    if (!changed) return;
    char line[STORY_TEXT_CAP + 32];
    snprintf(line, sizeof line, "Mission: %s", m.text);
    char key[128];
    snprintf(key, sizeof key, "dbztt-mission:%u:%u:%u:%u", m.ids[0], m.ids[1], m.ids[2], m.ids[3]);
    SayKey(line, "mission", oga::Priority::Normal, key);
    g_missionLastCount = m.count;
    for (int k = 0; k < MISSION_SLOTS; k++) g_missionLastIds[k] = k < m.count ? m.ids[k] : 0;
}

/// One-line mission statement for WhereAmI/Status, or a refusal. Returns false when there
/// is no mission line to speak (no mission, or not on the field screen).
static bool MissionSay(bool high)
{
    Snapshot s;
    ReadSnapshot(&s);
    if (s.tutorial.state != 0 || s.story.state != 0) return false;
    if (s.mission.state == 1) {
        Say("Mission text not readable.", "mission", high ? oga::Priority::High : oga::Priority::Normal);
        return true;
    }
    if (s.mission.state != 2) return false;
    char line[STORY_TEXT_CAP + 32];
    snprintf(line, sizeof line, "Mission: %s", s.mission.text);
    Say(line, "mission", high ? oga::Priority::High : oga::Priority::Normal);
    return true;
}

// ---------------------------------------------------------------------------
// commands
// ---------------------------------------------------------------------------
static void CmdWhereAmI(void)
{
    if (StoryCmd(Command::WhereAmI)) return;
    if (TutorialCmd(Command::WhereAmI)) return;
    Snapshot s;
    ReadSnapshot(&s);
    MissionSay(true);
    char line[512];
    {
        MenuState ms;
        ReadMenu(&ms);
        if (ms.kind != kMenuNone && ms.kind != kMenuPostBattle) {
            MenuStateLine(ms, line, sizeof line);
            Say(line, "whereami", oga::Priority::High);
            return;
        }
    }
    if (s.fieldScreen && !s.fieldLive) {
        size_t n = (size_t) snprintf(line, sizeof line, "Dragon Walker. Position unreadable.");
        AppendFieldExtras(s, line, sizeof line, &n, false);
        Say(line, "whereami", oga::Priority::High);
        return;
    }
    switch (s.phase) {
        case kPhaseBattle:
            BuildWhereLine(s, line, sizeof line);
            Say(line, "whereami", oga::Priority::High);
            return;
        case kPhasePaused:
            Say(kPausedLine, "whereami", oga::Priority::High);
            return;
        case kPhaseResult: {
            MenuState ms;
            ReadMenu(&ms);
            size_t n = 0;
            if (s.result.valid) {
                BuildResultLine(s, line, sizeof line - 96, true);
                n = strlen(line);
            } else {
                n = (size_t) snprintf(line, sizeof line, "Result. Result data unreadable.");
            }
            if (ms.kind == kMenuPostBattle) {
                char ml[128];
                MenuStateLine(ms, ml, sizeof ml);
                Append(line, sizeof line, n, " %s", ml);
            }
            Say(line, "whereami", oga::Priority::High);
            return;
        }
        case kPhaseField:
            BuildFieldLine(s, line, sizeof line, false);
            Say(line, "whereami", oga::Priority::High);
            return;
        case kPhaseMenu:
            Say("Menu.", "whereami", oga::Priority::High);
            return;
        case kPhaseInactive:
            if (TitleSplashActive()) Say("Title screen. Press Start to open the menu.", "whereami", oga::Priority::High);
            else Say("Not in a battle.", "whereami", oga::Priority::High);
            return;
        default:
            if (s.ctxOk && s.ctxState == STATE_RESULT) Say("Result data unreadable.", "whereami", oga::Priority::High);
            else if (s.fieldScreen) Say("Dragon Walker. Position unreadable.", "whereami", oga::Priority::High);
            else Say("Screen not recognized.", "whereami", oga::Priority::High);
            return;
    }
}

static void CmdStatus(void)
{
    if (StoryCmd(Command::Status)) return;
    if (TutorialCmd(Command::Status)) return;
    Snapshot s;
    ReadSnapshot(&s);
    MissionSay(true);
    char line[640];
    {
        MenuState ms;
        ReadMenu(&ms);
        if (ms.kind != kMenuNone && ms.kind != kMenuPostBattle) {
            MenuStateLine(ms, line, sizeof line);
            Say(line, "status", oga::Priority::High);
            return;
        }
    }
    if (s.fieldScreen && !s.fieldLive) {
        size_t n = (size_t) snprintf(line, sizeof line, "Dragon Walker. Position unreadable.");
        AppendFieldExtras(s, line, sizeof line, &n, false);
        Say(line, "status", oga::Priority::High);
        return;
    }
    switch (s.phase) {
        case kPhaseBattle:
            BuildStatusLine(s, line, sizeof line);
            Say(line, "status", oga::Priority::High);
            return;
        case kPhasePaused:
            Say(kPausedLine, "status", oga::Priority::High);
            return;
        case kPhaseResult:
            if (s.result.valid) BuildResultLine(s, line, sizeof line, true);
            else snprintf(line, sizeof line, "Result. Result data unreadable.");
            Say(line, "status", oga::Priority::High);
            return;
        case kPhaseField:
            BuildFieldLine(s, line, sizeof line, true);
            Say(line, "status", oga::Priority::High);
            return;
        case kPhaseMenu:
            Say("Menu.", "status", oga::Priority::High);
            return;
        case kPhaseInactive:
            if (TitleSplashActive()) Say("Title screen. Press Start to open the menu.", "status", oga::Priority::High);
            else Say("Not in a battle.", "status", oga::Priority::High);
            return;
        default:
            if (s.ctxOk && s.ctxState == STATE_RESULT) Say("Result data unreadable.", "status", oga::Priority::High);
            else if (s.fieldScreen) Say("Dragon Walker. Position unreadable.", "status", oga::Priority::High);
            else Say("Screen not recognized.", "status", oga::Priority::High);
            return;
    }
}

static void CmdDump(void)
{
    // Diagnostics go to the LOG channel, never to speech.
    if (!g_host || !g_host->log) return;
    Snapshot s;
    ReadSnapshot(&s);
    char line[256];
    snprintf(line, sizeof line,
             "DBZTT phase=%s fingerprint=%d ctxState=%u timer=%u base=0x%08X target=%d sides=%d",
             PhaseName(s.phase), BuildOk() ? 1 : 0, s.ctxState, s.timer,
             (unsigned) s.base, s.targetValid ? s.target : -1, s.sidesKnown ? 1 : 0);
    g_host->log(g_host->ctx, line);
    for (int i = 0; i < FIGHTER_SLOTS; i++) {
        snprintf(line, sizeof line,
                 "DBZTT slot[%d] cur=%u max=%u ki=%u kiMax=%u populated=%d pauseFlag=%u name=%s",
                 i, s.f[i].cur, s.f[i].max, s.f[i].ki, s.f[i].kiMax,
                 s.f[i].populated ? 1 : 0, i == 0 ? s.f[0].pauseFlag : 0u,
                 s.nameOk[i] && s.name[i][0] ? s.name[i] : "-");
        g_host->log(g_host->ctx, line);
    }
    snprintf(line, sizeof line,
             "DBZTT statsBlock maxDamage=%u maxHit=%u result=%d win=%d health=%u maxDamage=%u maxHit=%u totalScore=%u points=%u totalPoints=%u",
             s.maxDamageLog, s.maxHitLog, s.result.valid ? 1 : 0, s.result.win ? 1 : 0,
             s.result.health, s.result.maxDamage, s.result.maxHit, s.result.totalScore,
             s.result.points, s.result.totalPoints);
    g_host->log(g_host->ctx, line);
    {
        float ex = 0, ey = 0, ez = 0;
        bool eok = ReadPlayerPos(&ex, &ey, &ez);
        float ax = Rf(FIELD_POS), ay = Rf(FIELD_POS + 4u), az = Rf(FIELD_POS + 8u);
        float bx = Rf(FIELD_POS_ALT), by = Rf(FIELD_POS_ALT + 4u), bz = Rf(FIELD_POS_ALT + 8u);
        snprintf(line, sizeof line,
                 "DBZTT field player=%.2f %.2f %.2f entityOk=%d legacy 0x%08X=%.2f %.2f %.2f alt 0x%08X=%.2f %.2f %.2f",
                 ex, ey, ez, eok ? 1 : 0,
                 (unsigned) FIELD_POS, ax, ay, az,
                 (unsigned) FIELD_POS_ALT, bx, by, bz);
        g_host->log(g_host->ctx, line);
        snprintf(line, sizeof line,
                 "DBZTT fieldgate screen=%d live=%d headingSeen=%d headingLive=%d heading=%.1f",
                 s.fieldScreen ? 1 : 0, s.fieldLive ? 1 : 0, s.fieldHeadingSeen ? 1 : 0,
                 s.fieldHeadingLive ? 1 : 0, s.fieldHeadingDeg);
        g_host->log(g_host->ctx, line);
        snprintf(line, sizeof line,
                 "DBZTT fieldhud valid=%d hp=%d/%d ki=%d/%d senzu=%d union=%d active=%d%d objState=%d dist=%d dir=%s bearing=%.1f",
                 s.fhud.valid ? 1 : 0, s.fhud.hp, s.fhud.hpMax, s.fhud.ki, s.fhud.kiMax,
                 s.fhud.senzu, s.fhud.unionStock, s.fhud.active1P ? 1 : 0, s.fhud.active2P ? 1 : 0,
                 s.obj.state, s.obj.dist, s.obj.dir[0] ? s.obj.dir : "-", s.obj.bearingDeg);
        g_host->log(g_host->ctx, line);
    }
    {
        char sline[1600];
        snprintf(sline, sizeof sline,
                 "DBZTT story state=%d kind=%d lineId=%u nameId=%u ids=%u,%u,%u speaker=%s text=%s tut=%d tid=%u bid=%u mission=%d mids=%u,%u,%u,%u",
                 s.story.state, (int) s.story.kind, s.story.lineId, s.story.nameId,
                 s.story.ids[0], s.story.ids[1], s.story.ids[2],
                 s.story.speaker[0] ? s.story.speaker : "-",
                 s.story.text[0] ? s.story.text : "-",
                 s.tutorial.state, s.tutorial.titleId, s.tutorial.bodyId,
                 s.mission.state, s.mission.ids[0], s.mission.ids[1], s.mission.ids[2], s.mission.ids[3]);
        g_host->log(g_host->ctx, sline);
    }
}

// ---------------------------------------------------------------------------
// the frame watch: phase announcements, combat cues, timer, result
// ---------------------------------------------------------------------------
static bool  g_havePhase = false;
static Phase g_lastPhase = kPhaseNone;
static bool  g_resumedThisFrame = false;
static bool  g_fldWasHeadingLive = false;
static float g_fldSpokenHeadingDeg = -1.0f;
static uint64_t g_fldSpokeHeadingAt = 0;

// combat cues (all reset when the battle ends)
static bool g_announced = false;
static bool g_sawIntro = false;
static bool g_saidReady = false;
static bool g_saidFight = false;
static bool g_haveRatio[FIGHTER_SLOTS];
static bool g_bandHalf[FIGHTER_SLOTS], g_bandCrit[FIGHTER_SLOTS], g_bandDown[FIGHTER_SLOTS];
static bool g_haveKi = false;
static bool g_kiFull = false, g_kiLow = false, g_kiEmpty = false;
// Non-speech cue events for the host's CueSnapshot (see CueSnapshotFill): one-frame
// one-shots copied out and cleared by the first cue poll that accepts the battle.
static bool  g_pendOwnBeep = false, g_pendFoeBeep = false, g_pendFocusCue = false;
static float g_pendOwnHz = 0.0f, g_pendFoeHz = 0.0f;
static bool     g_havePrevHp[FIGHTER_SLOTS];
static uint32_t g_prevHp[FIGHTER_SLOTS];
static int  g_lastTarget = -1;
static bool g_timerPrimed = false;
static uint32_t g_timerPrev = 0;
static bool g_said30 = false, g_said10 = false, g_saidTimeUp = false;
static bool g_resultSaid = false;

static void ResetBattleWatch(void)
{
    g_announced = false;
    g_sawIntro = false;
    g_saidReady = false;
    g_saidFight = false;
    for (int i = 0; i < FIGHTER_SLOTS; i++) {
        g_haveRatio[i] = false;
        g_bandHalf[i] = g_bandCrit[i] = g_bandDown[i] = false;
    }
    g_haveKi = false;
    g_kiFull = g_kiLow = g_kiEmpty = false;
    g_pendOwnBeep = g_pendFoeBeep = g_pendFocusCue = false;
    g_pendOwnHz = g_pendFoeHz = 0.0f;
    for (int i = 0; i < FIGHTER_SLOTS; i++) {
        g_havePrevHp[i] = false;
        g_prevHp[i] = 0;
    }
    g_lastTarget = -1;
    g_timerPrimed = false;
    g_timerPrev = 0;
    g_said30 = g_said10 = g_saidTimeUp = false;
}

static void BattleCues(Snapshot* s)
{
    char line[256];
    char lbl[MSG_MAX_LEN + 8];
    // Pre-fight intro (ctx state 3): the game's own "Ready" call before the fight begins.
    // No timer, band or lock-target speech runs until state 4 (the fight itself).
    if (s->intro) {
        g_sawIntro = true;
        if (!g_saidReady) {
            g_saidReady = true;
            Say("Ready.", "battle", oga::Priority::Normal);
        }
        return;
    }
    if (g_sawIntro && !g_saidFight) {
        g_saidFight = true;
        Say("Fight!", "battle", oga::Priority::Normal);
    }
    if (!g_announced) {
        g_announced = true;
        if (!g_resumedThisFrame) {
            BuildStartLine(*s, line, sizeof line);
            Say(line, "battle", oga::Priority::Normal);
        }
        // Prime the lock target silently so a change is a real change.
        g_lastTarget = s->targetValid ? s->target : -1;
    }

    // Lock-on target changes.
    if (s->targetValid && s->target != g_lastTarget) {
        if (g_lastTarget >= 0) {
            FighterLabel(*s, s->target, lbl, sizeof lbl);
            snprintf(line, sizeof line, "Locked on %s.", lbl);
            Say(line, "battle", oga::Priority::Normal);
        }
        g_lastTarget = s->target;
    }

    // Timer: the game has one in Free Battle (60 s), none in Training (65535).
    uint32_t t = s->timer;
    if (t != TIMER_INFINITE) {
        if (!g_timerPrimed) {
            g_timerPrimed = true;
            g_timerPrev = t;
            g_said30 = t <= 30 && t > 0;
            g_said10 = t <= 10 && t > 0;
            if (t == 0) g_saidTimeUp = true;
        } else {
            if (t > g_timerPrev) { g_said30 = t <= 30; g_said10 = t <= 10; } // re-arm
            if (!g_said30 && g_timerPrev > 30 && t <= 30 && t > 0) {
                g_said30 = true;
                Say("30 seconds left.", "battle", oga::Priority::Normal);
            }
            if (!g_said10 && g_timerPrev > 10 && t <= 10 && t > 0) {
                g_said10 = true;
                Say("10 seconds left.", "battle", oga::Priority::Normal);
            }
            if (!g_saidTimeUp && g_timerPrev > 0 && t == 0) {
                g_saidTimeUp = true;
                Say("Time up.", "battle", oga::Priority::Normal);
            }
            g_timerPrev = t;
        }
    }

    // Damage bands (this reader's choice; the game has no health bands):
    // below half at < 50%, critical at < 20%, knocked out at 0.
    for (int i = 0; i < FIGHTER_SLOTS; i++) {
        const Fighter& f = s->f[i];
        if (!f.populated || f.max == 0) continue;
        float r = (float) f.cur / (float) f.max;
        if (f.cur == 0) {
            g_bandHalf[i] = g_bandCrit[i] = true;
            g_haveRatio[i] = true;
            if (!g_bandDown[i]) {
                g_bandDown[i] = true;
                if (IsPlayerPair(*s, i) && i == s->playerPair * 2 + 1) {
                    if (s->nameOk[i] && s->name[i][0]) {
                        snprintf(line, sizeof line, "%s, partner down.", s->name[i]);
                        Say(line, "battle", oga::Priority::Normal);
                    } else {
                        Say("Partner down.", "battle", oga::Priority::Normal);
                    }
                } else {
                    FighterLabel(*s, i, lbl, sizeof lbl);
                    snprintf(line, sizeof line, "%s knocked out.", lbl);
                    Say(line, "battle", oga::Priority::Normal);
                }
            }
            continue;
        }
        if (!g_haveRatio[i]) {
            g_haveRatio[i] = true;
            g_bandHalf[i] = r < 0.50f;
            g_bandCrit[i] = r < 0.20f;
            g_bandDown[i] = false;
            continue;
        }
        // Re-arm only after recovering past the band (5 point hysteresis).
        if (r > 0.55f) g_bandHalf[i] = false;
        if (r > 0.25f) g_bandCrit[i] = false;
        if (r < 0.50f && !g_bandHalf[i]) {
            g_bandHalf[i] = true;
            FighterLabel(*s, i, lbl, sizeof lbl);
            snprintf(line, sizeof line, "%s below half.", lbl);
            Say(line, "battle", oga::Priority::Normal);
        }
        if (r < 0.20f && !g_bandCrit[i]) {
            g_bandCrit[i] = true;
            FighterLabel(*s, i, lbl, sizeof lbl);
            snprintf(line, sizeof line, "%s critical.", lbl);
            Say(line, "battle", oga::Priority::Normal);
        }
    }

    // Non-speech health cues: a drop in any fighter's HP raises one hit beep on the side
    // it happened to, with the pitch mapped from that fighter's NEW health fraction. The
    // first sighting of a slot primes its previous HP silently (a battle entered with
    // damage already on the bar is not a hit). The active fighter outranks the partner
    // and the lock target outranks the other enemy when two drop on the same frame: one
    // beep per side per frame, the host's granularity. Sides unknown -> no panned beep.
    {
        bool ownSet = false, foeSet = false;
        float ownHz = 0.0f, foeHz = 0.0f;
        int activeSlot = s->playerPair * 2;
        for (int i = 0; i < FIGHTER_SLOTS; i++) {
            const Fighter& f = s->f[i];
            if (!f.populated || f.max == 0) { g_havePrevHp[i] = false; continue; }
            if (!g_havePrevHp[i]) {
                g_havePrevHp[i] = true;
                g_prevHp[i] = f.cur;
                continue;
            }
            if (f.cur < g_prevHp[i] && s->sidesKnown) {
                if (IsPlayerPair(*s, i)) {
                    if (!ownSet || i == activeSlot) {
                        ownSet = true;
                        ownHz = HealthPitch(CUE_OWN_BEEP_LO_HZ, CUE_OWN_BEEP_HI_HZ, f.cur, f.max);
                    }
                } else {
                    if (!foeSet || (s->targetValid && i == s->target)) {
                        foeSet = true;
                        foeHz = HealthPitch(CUE_FOE_BEEP_LO_HZ, CUE_FOE_BEEP_HI_HZ, f.cur, f.max);
                    }
                }
            }
            g_prevHp[i] = f.cur;
        }
        if (ownSet) { g_pendOwnBeep = true; g_pendOwnHz = ownHz; }
        if (foeSet) { g_pendFoeBeep = true; g_pendFoeHz = foeHz; }
    }

    // Ki bands for the active fighter (first slot of the player's pair).
    if (s->sidesKnown) {
        int ai = s->playerPair * 2;
        const Fighter& af = s->f[ai];
        if (af.populated && af.kiMax > 0) {
            float kr = (float) af.ki / (float) af.kiMax;
            bool full = kr >= 0.99f, empty = af.ki == 0, low = kr < 0.20f;
            if (!g_haveKi) {
                g_haveKi = true;
                g_kiFull = full; g_kiLow = low; g_kiEmpty = empty;
            } else {
                bool wasFull = g_kiFull, wasLow = g_kiLow, wasEmpty = g_kiEmpty;
                g_kiFull = full; g_kiLow = low; g_kiEmpty = empty;
                if (full && !wasFull) {
                    Say("Ki full.", "battle", oga::Priority::Normal);
                    g_pendFocusCue = true;     // the gauge-full earcon beside the line
                }
                else if (empty && !wasEmpty) Say("Ki empty.", "battle", oga::Priority::Normal);
                else if (low && !empty && (!wasLow || wasEmpty)) Say("Ki low.", "battle", oga::Priority::Normal);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// the host cue snapshot (CueSnapshot, Core/adapter.h; docs/design/cue-synth.md)
// ---------------------------------------------------------------------------
/// Chain-only presence checks for the overlays that must silence the field cue: a live
/// story box (dialogue line or narration page) and a tutorial/help popup. No text is
/// decoded; these are the same objects/links the story and tutorial readers validate.
static bool StoryBoxOnScreen(void)
{
    uint32_t layer = R32(FIELD_LAYER_PTR);
    if (!InRam(layer) || layer + 0x44u >= RAM_FULL_HI) return false;
    if (R32(layer + 0x40u) != STORY_LAYER_VTABLE) return false;
    uint32_t node = R32(layer + STORY_NODE_OFF);
    if (!InRam(node) || node + 0xA0u >= RAM_FULL_HI) return false;
    if (R32(node + 0x40u) != STORY_NODE_VTABLE) return false;
    if (R32(node + STORY_NODE_LINE) != 0u) return true;
    uint32_t link = R32(node + STORY_NODE_LINK);
    if (!InRam(link) || link + 4u >= RAM_FULL_HI) return false;
    uint32_t narr = R32(link);
    if (!InRam(narr) || narr + 0xA0u >= RAM_FULL_HI) return false;
    if (R32(narr + 0x40u) != STORY_NARR_VT1 || R32(narr + 0x44u) != STORY_NARR_VT2) return false;
    return R32(narr + STORY_NARR_COUNT) != 0u;
}

static bool TutObjectActive(uint32_t obj)
{
    if (!InRam(obj) || obj + TUT_TITLE_OFF + 4u >= RAM_FULL_HI) return false;
    if (R32(obj + 0x40u) != TUT_VTABLE) return false;
    uint32_t titleId = R32(obj + TUT_TITLE_OFF);
    uint32_t bodyId = R32(obj + TUT_BODY_OFF);
    if (titleId == 0xFFFFFFFFu) titleId = 0;
    if (bodyId == 0xFFFFFFFFu) bodyId = 0;
    return titleId != 0 || bodyId != 0;
}

static bool PopupPagesActive(uint32_t obj)
{
    if (!InRam(obj) || obj + POPUP_PAGES_OFF + POPUP_PAGES_MAX * POPUP_PAGE_STRIDE >= RAM_FULL_HI) return false;
    if (R32(obj + 0x40u) != POPUP_VTABLE) return false;
    uint32_t count = R32(obj + POPUP_COUNT_OFF);
    uint32_t page = R32(obj + POPUP_PAGE_OFF);
    if (count < 1u || count > POPUP_PAGES_MAX || page >= count) return false;
    uint32_t rec = obj + POPUP_PAGES_OFF + page * POPUP_PAGE_STRIDE;
    return R32(rec + POPUP_TITLE_REL) != 0u && R32(rec + POPUP_TITLE_REL) != 0xFFFFFFFFu;
}

static bool TutorialPopupOnScreen(void)
{
    return TutObjectActive(R32(TUT_PTR)) || TutObjectActive(R32(TUT_DIALOG_PTR)) ||
           PopupPagesActive(R32(TUT_DIALOG_PTR));
}

/// Silent per-frame snapshot for the hosts' cue synths: no strings, no speech, read-only,
/// and fail-closed — every field is cleared first and false means "stay silent". Cheap: it
/// never scans (the fighter array base is the one OnFrame's LocateBase cached) and reads
/// only chains the speech path already validates, so it can be polled at frame rate.
///
/// BATTLE (ctx state 4, not paused, a live array): battle=true, and when the active
/// fighter and the lock target both have readable positions, locked=true with `dist`
/// mapped onto the synth's lock-beacon band (CUE_BATTLE_* -> CUE_SYNTH_*). The one-shot
/// events BattleCues raised this frame (hit beeps, ki-full earcon) are copied out and
/// CLEARED here — only by a poll that accepts the battle snapshot; a refused poll (pause,
/// result, no battle) consumes nothing, and ResetBattleWatch clears them when a battle
/// ends so a stale beep can never sound in a later fight.
///
/// FIELD (the field screen layer, no story box or tutorial popup, objective chain live):
/// the objective marker as the field beacon — field=true, kind=CUE_FIELD_KIND (the
/// destination timbre), dist in real world units (the host's field band is 60..2500 and
/// live objectives read 440..716), bearing_deg RELATIVE to the heading measured from the
/// player entity's recent movement, heading_live/bearing_live false when that heading is
/// stale (the host then centres the pan rather than pointing confidently), elevation from
/// the marker's y against the player's. The field beacon keeps sounding on the field pause
/// and See-a-Map overlays because the marker and the player entity stay valid there; it is
/// silent when the marker is gone, either position fails validation, or a story box or
/// tutorial popup owns the screen.
static bool CueSnapshotFill(oga::CueSnapshot* out)
{
    if (!out) return false;
    *out = oga::CueSnapshot{};
    if (!g_host || !BuildOk()) return false;

    // ---- battle --------------------------------------------------------------------
    uint32_t state = 0, timer = 0;
    if (ReadCtx(&state, &timer) && state == STATE_FIGHT) {
        uint32_t base = g_baseCache;              // located by OnFrame; never scan here
        if (!base) return false;
        if (R32(base + OFF_PAUSE_FLAG) == 8u) return false;     // pause menu: silence
        Fighter f[FIGHTER_SLOTS];
        int populated = 0;
        for (int i = 0; i < FIGHTER_SLOTS; i++) {
            uint32_t b = base + (uint32_t) i * FIGHTER_STRIDE;
            Fighter ff{};
            if (SlotPlausible(b, &ff)) {
                ff.posOk = FighterPos(b, &ff.px, &ff.py, &ff.pz);
                f[i] = ff;
                populated++;
            } else {
                f[i] = ff;
            }
        }
        if (populated < 2) return false;
        out->battle = true;
        uint32_t mgr = base - FIGHTER_STRIDE;
        uint32_t t1 = R32(mgr + OFF_TARGET), t2 = R32(mgr + OFF_TARGET_DUP);
        if (t1 == t2 && t1 < (uint32_t) FIGHTER_SLOTS && f[t1].populated) {
            int target = (int) t1;
            int active = (1 - target / 2) * 2;     // the player pair's first slot
            if (f[active].populated && f[active].posOk &&
                f[target].posOk) {
                float dx = f[active].px - f[target].px;
                float dy = f[active].py - f[target].py;
                float dz = f[active].pz - f[target].pz;
                float d = sqrtf(dx * dx + dy * dy + dz * dz);
                if (isfinite(d)) {
                    float t = (d - CUE_BATTLE_NEAR_UNITS) /
                              (CUE_BATTLE_FAR_UNITS - CUE_BATTLE_NEAR_UNITS);
                    if (t < 0.0f) t = 0.0f;
                    if (t > 1.0f) t = 1.0f;
                    out->locked = true;
                    out->dist = CUE_SYNTH_NEAR_UNITS +
                                t * (CUE_SYNTH_FAR_UNITS - CUE_SYNTH_NEAR_UNITS);
                }
            }
        }
        out->foe_beep = g_pendFoeBeep;
        out->foe_beep_hz = g_pendFoeBeep ? g_pendFoeHz : 0.0f;
        out->foe_beep_pan = g_pendFoeBeep ? CUE_FOE_PAN : 0.0f;
        out->own_beep = g_pendOwnBeep;
        out->own_beep_hz = g_pendOwnBeep ? g_pendOwnHz : 0.0f;
        out->own_beep_pan = g_pendOwnBeep ? CUE_OWN_PAN : 0.0f;
        out->focus_cue = g_pendFocusCue;
        g_pendFoeBeep = g_pendOwnBeep = g_pendFocusCue = false;
        g_pendFoeHz = g_pendOwnHz = 0.0f;
        return true;
    }

    // ---- field ---------------------------------------------------------------------
    uint32_t layer = R32(FIELD_LAYER_PTR);
    if (!InRam(layer) || layer + 0x44u >= RAM_FULL_HI) return false;
    if (R32(layer + 0x40u) != FIELD_VTABLE) return false;       // not the field screen
    if (StoryBoxOnScreen() || TutorialPopupOnScreen()) return false;
    ObjSnap obj;
    ReadObjective(&obj);
    if (obj.playerOk) UpdateEntityHeading(obj.px, obj.pz);
    if (obj.state != 2 || !obj.markerOk || !obj.playerOk) return false;
    float rel = obj.bearingDeg - g_entHeadingDeg;
    while (rel < 0.0f) rel += 360.0f;
    while (rel >= 360.0f) rel -= 360.0f;
    float dy = obj.oy - obj.py;
    out->battle = true;
    out->field = true;
    out->kind = CUE_FIELD_KIND;
    out->dist = (float) obj.dist;
    out->bearing_deg = rel;
    out->heading_live = g_entHeadingLive;
    out->bearing_live = g_entHeadingLive;
    out->elevation = (dy > CUE_ALT_DEADBAND) ? 1 : (dy < -CUE_ALT_DEADBAND ? -1 : 0);
    return true;
}

static void OnFrame(void)
{
    if (!g_host || !BuildOk()) return;
    Snapshot s;
    ReadSnapshot(&s);

    // Story scene first: the cutscene box owns the screen when it is live, so the generic
    // field/screen announcements below stay quiet while it talks.
    StoryWatch(s);
    TutorialWatch(s);
    bool storyOwns = s.story.state == 2;
    bool tutorialOwns = s.tutorial.state == 2;
    bool popupOwns = storyOwns || tutorialOwns;

    // Result announcement on entering the result phase.
    if (!storyOwns && s.phase == kPhaseResult && !g_resultSaid) {
        g_resultSaid = true;
        char line[320];
        if (s.result.valid) BuildResultLine(s, line, sizeof line, true);
        else snprintf(line, sizeof line, "Result. Result data unreadable.");
        Say(line, "result", oga::Priority::Normal);
    }

    // Combat cues only while the fight is live (not paused, not result).
    bool resume = g_havePhase && g_lastPhase == kPhasePaused && s.phase == kPhaseBattle;
    g_resumedThisFrame = resume;
    if (s.phase == kPhaseBattle) BattleCues(&s);
    g_resumedThisFrame = false;
    if (s.phase != kPhaseBattle) ResetBattleWatch();
    if (s.phase != kPhaseResult) g_resultSaid = false;

    // Field movement cues: a discrete line when the player starts moving (heading becomes
    // live) and when movement stops (the heading goes stale). Continuous position stays
    // on-demand; nothing chatters while flying.
    if (s.phase == kPhaseField && !popupOwns) {
        uint64_t now = g_host->now_ms;
        if (s.fieldHeadingLive && !g_fldWasHeadingLive) {
            char fl[64];
            snprintf(fl, sizeof fl, "Moving %s.", CompassWord(s.fieldHeadingDeg));
            Say(fl, "field", oga::Priority::Normal);
            g_fldSpokenHeadingDeg = s.fieldHeadingDeg;
            g_fldSpokeHeadingAt = now;
        } else if (s.fieldHeadingLive && g_fldSpokenHeadingDeg >= 0.0f &&
                   (now - g_fldSpokeHeadingAt) >= 1500 &&
                   fabsf(s.fieldHeadingDeg - g_fldSpokenHeadingDeg) >= 60.0f &&
                   fabsf(s.fieldHeadingDeg - g_fldSpokenHeadingDeg) <= 300.0f) {
            // A real change of direction while flying: at least 60 degrees off the last
            // direction spoken and at least 1.5 s since it, so a sweeping turn reads as
            // one or two lines instead of a stream.
            char fl[64];
            snprintf(fl, sizeof fl, "Moving %s.", CompassWord(s.fieldHeadingDeg));
            Say(fl, "field", oga::Priority::Normal);
            g_fldSpokenHeadingDeg = s.fieldHeadingDeg;
            g_fldSpokeHeadingAt = now;
        } else if (!s.fieldHeadingLive && g_fldWasHeadingLive && s.fieldHeadingSeen) {
            Say("Stopped.", "field", oga::Priority::Normal);
            g_fldSpokenHeadingDeg = -1.0f;
        }
        g_fldWasHeadingLive = s.fieldHeadingLive;
    } else {
        g_fldWasHeadingLive = false;
        g_fldSpokenHeadingDeg = -1.0f;
    }

    if (!popupOwns) MenuWatch();

    if (!g_havePhase || s.phase != g_lastPhase) {
        Phase prev = g_lastPhase;
        bool had = g_havePhase;
        g_havePhase = true;
        g_lastPhase = s.phase;
        if (!popupOwns) switch (s.phase) {
            case kPhaseBattle:
                if (prev == kPhasePaused) Say("Battle resumed.", "screen", oga::Priority::Normal);
                // The start line is spoken by BattleCues on the same frame.
                break;
            case kPhasePaused:
                if (g_menuKind != kMenuPause && g_menuKind != kMenuConfirm)
                    Say(kPausedLine, "screen", oga::Priority::Normal);
                break;
            case kPhaseResult:
                break;   // spoken above as the result line
            case kPhaseField:
                if (g_menuKind == kMenuNone) Say("Dragon Walker.", "screen", oga::Priority::Normal);
                break;
            case kPhaseMenu:
                if (g_menuKind == kMenuNone) Say("Menu.", "screen", oga::Priority::Normal);
                break;
            case kPhaseInactive:
                // A tracked menu owns the announcement; the generic "not in a battle"
                // filler would otherwise talk over the Main Menu and the roster.
                if (g_menuKind == kMenuNone &&
                    !(had && (prev == kPhaseBattle || prev == kPhasePaused || prev == kPhaseResult))) {
                    if (TitleSplashActive())
                        Say("Title screen. Press Start to open the menu.", "screen", oga::Priority::Normal);
                    else
                        Say("Not in a battle.", "screen", oga::Priority::Normal);
                }
                break;
            default:
                if (s.fieldScreen) {
                    // Field transition or a broken player entity chain: the field layer is
                    // still the active screen but the player position is gone. The reader
                    // says so in one line and refuses position until it reads again.
                    if (had && prev == kPhaseField)
                        Say("Dragon Walker. Position unreadable.", "screen", oga::Priority::Normal);
                } else if (g_menuKind == kMenuNone &&
                    !(had && (prev == kPhaseBattle || prev == kPhasePaused || prev == kPhaseResult)))
                    Say("Screen not recognized.", "screen", oga::Priority::Normal);
                break;
        }
    }

    // Mission title / objective list: announce on change while the field owns the screen
    // (after the "Dragon Walker." entry line, so the screen comes first, then the mission).
    MissionWatch(s);
}

static void Command(Command cmd)
{
    if (!g_host || !BuildOk()) return;
    switch (cmd) {
        case Command::WhereAmI: CmdWhereAmI(); break;
        case Command::Status:   CmdStatus();   break;
        case Command::DumpState: CmdDump();    break;
        // Story-scene keys: re-read the current line, or preview the adjacent script line.
        // Outside a story scene they fall through to the menu readers below.
        case Command::NextUnactedAlly:
            // The re-read key: the current story line or tutorial page, else the current
            // screen's own WhereAmI summary, so the button is never silent.
            if (StoryCmd(cmd)) break;
            if (TutorialCmd(cmd)) break;
            CmdWhereAmI();
            break;
        // Menu keys re-read the tracked cursor (the D-pad moves it; the reader is read-only).
        case Command::MenuNext:
        case Command::MenuPrev:
        case Command::MenuLeft:
        case Command::MenuRight: {
            if (StoryCmd(cmd)) break;
            MenuState ms;
            ReadMenu(&ms);
            if (ms.kind == kMenuNameEntry) {
                if (cmd == Command::MenuRight) g_neCol = (g_neCol + 1) % 12;
                else if (cmd == Command::MenuLeft) g_neCol = (g_neCol + 11) % 12;
                else if (cmd == Command::MenuNext) g_neRow = (g_neRow + 1) % 4;
                else g_neRow = (g_neRow + 3) % 4;
                char key[8];
                snprintf(key, sizeof key, "%c.", KbKeyChar(g_neRow, g_neCol, g_neShift));
                Say(key, "menu", oga::Priority::High);
                break;
            }
            if (ms.kind == kMenuNone) {
                if (TitleSplashActive())
                    Say("Title screen. Press Start to open the menu.", "menu", oga::Priority::High);
                else
                    Say("Menu rows are not tracked yet.", "menu", oga::Priority::High);
            } else if (ms.kind == kMenuUntracked) {
                Say("This menu is not tracked yet.", "menu", oga::Priority::High);
            } else {
                char ml[256];
                MenuStateLine(ms, ml, sizeof ml);
                char mk[64];
                MenuRowKey(ms, mk, sizeof mk);
                SayKey(ml, "menu", oga::Priority::High, mk);
            }
            break;
        }
        // Player-name keyboard (in-game grid): the game has no RAM cursor, so the host's
        // echo drives the spoken key. The typed name itself is always the live buffer.
        case Command::OskToggle:
        case Command::OskShift:
        case Command::OskType:
        case Command::OskDelete:
        case Command::OskSpace:
        case Command::OskFinish: {
            MenuState ms;
            ReadMenu(&ms);
            if (ms.kind != kMenuNameEntry) break;
            if (cmd == Command::OskToggle) {
                // Re-read only. The echo cursor is reset on entry by MenuWatch and
                // tracked from the pad afterwards; resetting it here would name the
                // top-left key while the game's own cursor sits elsewhere.
                char line[256];
                MenuStateLine(ms, line, sizeof line);
                Say(line, "menu", oga::Priority::High);
            } else if (cmd == Command::OskShift) {
                g_neShift = !g_neShift;
                char line[64];
                snprintf(line, sizeof line, "%c. Shift %s.", KbKeyChar(g_neRow, g_neCol, g_neShift),
                         g_neShift ? "on" : "off");
                Say(line, "menu", oga::Priority::High);
            } else if (cmd == Command::OskFinish) {
                char line[128];
                if (ms.typedName[0]) snprintf(line, sizeof line, "Finished. Name %s.", ms.typedName);
                else snprintf(line, sizeof line, "Finished. Name empty.");
                Say(line, "menu", oga::Priority::High);
            }
            // Type / Delete / Space change the live buffer; MenuWatch speaks the new name
            // from RAM on the next frame (so a full buffer or a rejected key never lies).
            break;
        }
        default:
            break;   // every other command is silently not ours
    }
}

// ---------------------------------------------------------------------------
// adapter plumbing
// ---------------------------------------------------------------------------
static bool Attach(const Host* host)
{
    g_host = host;
    g_havePhase = false;
    g_lastPhase = kPhaseNone;
    g_baseCache = 0;
    g_resultSaid = false;
    ResetBattleWatch();
    ResetMenuWatch();
    ResetFieldTracker();
    ResetStoryWatch();
    ResetTutorialWatch();
    ResetMissionWatch();
    g_fldWasHeadingLive = false;
    g_fldSpokenHeadingDeg = -1.0f;
    if (!host || !BuildOk()) {
        if (host && host->log) host->log(host->ctx, "dbztt: build fingerprint mismatch");
        g_host = nullptr;
        return false;
    }
    if (host->log) host->log(host->ctx, "dbztt: attached (ULUS10537)");
    return true;
}

static void Detach(void)
{
    g_host = nullptr;
    g_havePhase = false;
    g_lastPhase = kPhaseNone;
    g_baseCache = 0;
    g_resultSaid = false;
    ResetBattleWatch();
    ResetMenuWatch();
    ResetFieldTracker();
    ResetStoryWatch();
    ResetTutorialWatch();
    ResetMissionWatch();
    g_fldWasHeadingLive = false;
    g_fldSpokenHeadingDeg = -1.0f;
}

static bool Ready(void)
{
    return g_host && BuildOk();
}

} // namespace dbztt

// NOTE: the instance lives at oga scope (like kDragonBallZSaiyans and kDissidiaFinalFantasy).
extern const Adapter kDbztt;   // extern first: namespace-scope const is otherwise internal
const Adapter kDbztt = {
    "dbztt",
    "Dragon Ball Z: Tenkaichi Tag Team",
    "ULUS10537",
    dbztt::Attach,
    dbztt::OnFrame,
    dbztt::Command,
    dbztt::Ready,
    dbztt::Detach,
    dbztt::CueSnapshotFill,   // battle lock beacon + hit-beep health + ki-full earcon; field objective beacon
    "Battle teams (health, ki, lock-on target, timer, distance to the lock target), Ready/Fight intro calls, fighter identity names, combat bands, win/loss and result stats, Dragon Walker field position and heading, field HUD numbers and objective bearing, story cutscene lines with speaker names, tutorial help pages, mission title and objective list, menus with live values (title menu, first-run name entry, Map Select settings, LOBBY summary slots, Select Form/Color, Customize stats, Dragon Walker chapter select), player name entry with echoed keyboard keys, system message dialogs, the boot autosave notice, screen changes, and cue sounds: a lock-on distance pulse, health-pitched hit beeps, a ki-full earcon and a field objective beacon",
    "Dragon Ball Z: Tenkaichi Tag Team, USA (ULUS10537). This version reads the live "
    "battle: your team and the enemy team with each fighter's health percent, which "
    "fighter is active and whether the partner is down, the current lock-on target, "
    "the health and ki of the active fighter, the countdown when the match has one, "
    "the distance in world units to the fighter you are locked on, the pre-fight "
    "Ready and Fight calls, damage bands (below half, critical, knocked out), the ki "
    "bands, and the win or lose result with health percent, max damage, max hits, "
    "total score and points. "
    "Each fighter is named from the game's own battle-character definition: the "
    "name the HUD name plate shows (Goku, Vegeta, Android #19, Dr. Gero ...), not a "
    "transcribed list, and an unresolved slot is spoken as Fighter N instead. "
    "Where Am I gives the battle summary; Status gives each fighter's exact health "
    "and ki. The fighter array is located at runtime because it moves between "
    "battles. Menus are read live: the Title menu (New Game, Load Game, "
    "Install Data) that START opens at the title screen, the Main Menu's seven rows, "
    "the pause menu with the "
    "game's own row count (six in Training, four in Free Battle, three in a story "
    "battle), the post-battle menu's four rows, the Battle Selection menu, the Training "
    "mode menu, the Yes or No confirm dialog (including the first-run name and save "
    "confirms), the system message dialog (the WLAN-off "
    "error is read from its title and body message ids), the boot autosave notice and "
    "the first-run name notices, the Customize menu, the "
    "Customize character panel with its stat gauges, the Character Select roster grid "
    "with each character's name and the player name, Select Form and Select Color, "
    "the team setup panel row, the Free Battle LOBBY summary with each slot's fighter, "
    "team letter, CPU level or player name, the Map Select stage carousel, the Map "
    "Select settings values (time limit, both Senzu counts, the music track title), "
    "and the Dragon Walker chapter select (chapter number and title). The selected row "
    "is spoken when it changes, and the menu keys re-read it. The title screen's Press "
    "Start splash says to press Start. On the player name entry "
    "screen (from the Option menu or the first run) the live text buffer is read as the "
    "name changes and the key under the OSK "
    "cursor is echoed from the pad, because the cursor lives in the emulator's OSK. "
    "In the Dragon Walker story field the reader speaks "
    "where you are (X, Y, Z) and which way you are moving; the direction is measured "
    "from your recent movement, because the game stores no facing, and it goes stale "
    "when you stop. In story scenes and cutscenes the reader speaks each new line as "
    "you advance, with the speaker the game's own nameplate names, announces Story "
    "scene on entry, reports the line position with Where Am I and Status, and "
    "previews adjacent lines with the menu keys. Tutorial and help popups such as "
    "About Mission and the in-battle About Battle pages are read from the live page "
    "object and announced with their title, body and page number as each page appears. "
    "On the field the live mission title and "
    "objective list is announced when it starts or changes, and Where Am I and Status "
    "include it. Sound cues, when Battle cue sounds is on: in battle a centred pulse "
    "whose rate carries the distance to the locked enemy, a hit beep pitched by the "
    "damaged fighter's new health (enemies on the right, your team on the left), and "
    "an earcon when ki fills; on the field an objective beacon that pans by the "
    "bearing to the marker relative to your heading, quickens as you close in, and "
    "chirps for height. The countdown callouts, the ki-low warning and the named "
    "health bands stay spoken; there is no timer tick and no earcon for low ki. "
    "In Multiplayer the room screens are read from their shared layer: Select Room "
    "names Create New Room or a room-list entry, Create New Room speaks its Mode and "
    "Use Custom Character values, the Room waiting screen speaks the 1P to 4P slots, "
    "host, mode, custom setting and waiting status, and the closing-room confirm "
    "speaks its question. Joining a room still needs a second PPSSPP on the ad hoc "
    "network, so peer joins and the join-request dialogs are not verified. The Option "
    "menu list speaks its seven rows and the Install Data and Auto Save values; the "
    "Option submenus (Volume Settings, Controller, Camera) are not tracked yet. "
    "Not read yet: a lock flag for roster cells (a cell with no name plate is spoken "
    "Locked; no availability field was found in the grid context or name tables). "
    "The sides are inferred from the lock-on target; that rule is verified in Free "
    "Battle, Training and a live story battle. When the derived "
    "player pair reads empty (no health and no position) while the other pair is "
    "alive, the reader refuses to name the teams instead of calling the empty pair "
    "your team."
};

} // namespace oga
