/*
 * dbzar_adapter.cpp — Dragon Ball Z: Shin Budokai — Another Road (PSP, ULUS10234).
 *
 * WHAT THIS IS FOR: Another Road's STORY MODE ("Another Road") is a FIELD MODE, not a
 * menu: the player flies a wide landscape and has to protect the cities on it. Each city
 * has a health gauge that an enemy lowers simply by loitering near it, and the player
 * repairs a city by staying over it. There is also a mission layer ("Don't let any city's
 * health fall below 40%!"), enemy fighters the player flies into to start a battle, and
 * Senzu Beans that decide how many times an enemy can be beaten. None of that is visible
 * to a blind player and none of it is speech-shaped on its own — it is continuous state.
 *
 * So this adapter answers the few questions a blind player actually has in field mode, and
 * announces the one live event worth hearing: a city crossing a damage band.
 *
 * VERIFIED MAP (decompile + LIVE read; the live read is what made this possible):
 *   ⛔ EBOOT.dec is RELOCATABLE. The static bytes of an `addiu r, r, 0x1780` are NOT the
 *      runtime address — .rel.text patches the lui/addiu pair on load. Every address below
 *      was therefore read from LIVE memory (`scripts/dbzar-live-addresses.mjs`), not from the
 *      file. The two field-mode arrays sit ~2 MiB above their static values: the static
 *      0x08805780 is really 0x08A852D0.
 *
 *   ENTITY(i)  = 0x08A852D0 + i * 0xF0        i = 0..0x24 (37 slots)
 *       +0x00 float x, +0x04 float y, +0x08 float z
 *       +0x30 i32  team:  0/1 = player side, 2/3 = enemy side, -1 = slot unused
 *                  (the 0/1-vs-2/3 split is the project's earlier finding taken from the
 *                   decompile's two index ranges, not re-derived here)
 *       +0xD1 byte "visible this frame", set by the city module from a 50.0 check
 *   CITY(i)    = 0x08A876B0 + i * 0x70        i = 0..4 (5 cities; the module walks exactly 5)
 *       +0x00 u16  city id; 0 = EMPTY SLOT
 *       +0x10 float x, +0x18 float z (the module's proximity test uses 0x10 and 0x18)
 *       +0x20 i32  current health
 *       +0x24 i32  max health          <- percent = +0x20 / +0x24, the game's own arithmetic
 *       +0x28 float radius (its square is the proximity test's bound)
 *       +0x34 i32  a render/task handle array (3 entries), -1 when none
 *   AR MODE FLAG   = 0x089B51D4  (EBOOT .data; NOT relocated — verified live, reads 1
 *                  exactly when Another Road is up)
 *   CHAPTER INDEX  = 0x089B51D5
 *   CITY COUNT the game walks: 5. Entity slots walked: 0x25 = 37.
 *
 * ⛔ THE DAMAGE THRESHOLD IS NOT INVENTED. FUN_0001a90c computes
 *      ratio = [+0x20] / [+0x24]
 *   and swaps up to three task handles when that ratio crosses 0.8 / 0.5 / 0.3 — i.e. the
 *   GAME'S OWN damage bands are 80% / 50% / 30%. The cue below announces exactly those
 *   crossings, so every number a player hears is one the game itself acts on.
 *
 * FIELD-MODE REMAINDER (2026-12-23): city names (city +0x04 -> loaded MSG_AR_CITY text),
 *   player-side field health (entity +0x5C/+0x60, written by FUN_0001964c), the mission
 *   countdown (AR state +0x00 tick, limit = **(int**)(AR+0x6F4), the same arithmetic the
 *   HUD timer uses), the Clear Condition / Mission strings from the loaded MSG_AR_CLEAR and
 *   MSG_AR_MISSION containers (selected by the field slot through the game's own 38-byte
 *   slot->mission-id table, 0x089B1ACF), and both sides' Senzu Bean counters (the HUD plate
 *   at 0x08A8ADE0 -> entity +0x68).
 *
 * ⛔ WHAT THIS DOES NOT DO, stated so nobody hunts for it: it does not track WHICH enemy is
 *   attacking a city (the city module knows which entity is in range but does not store
 *   which one; entity +0x80 bit 0 is only a transient in-range bit), it does not count
 *   the per-city attacker (not stored by the game), and it does not read
 *   the mission completion state. Those are open, not done.
 *
 * STORY CUTSCENE DIALOGUE (2026-12-24): while Another Road plays a story scene, the active
 *   scene's #MSG container is reachable through 0x08AB7C0C and the game's own line counter
 *   through the static pointer word at 0x08B4B6AC. The adapter follows that counter and
 *   speaks each new line as the player advances the cutscene, announcing "Story scene." on
 *   a new scene; re-read repeats the current line and WhereAmI/Status give the line position
 *   and text. Next/Previous item preview adjacent lines. If the counter is unreadable the
 *   reader falls back to its own line position stepped by the reader keys. See the story
 *   reader section below and docs/research/dbzar-story-status.md.
 *
 * MENUS, CHARACTER SELECT, STAGE SELECT (added 2026-12-22; see the reader sections below
 * and docs/research/dbzar-menus-adapter.md): the game's menu screens share one heap state
 * struct located at runtime by its unique (descriptor-table row, menuId) word pair; its
 * count, selected index and the loaded #MSG item text are read from RAM. Character select
 * is read from its own "PLAYER\0\0COM\0" anchor with the phase word (0 player, 1 partner,
 * 2 Team Edit, 3 Game Settings refused). Another Road's Stage Select map is read from the
 * node index 0x089B51D6 and the chapter record behind 0x089B4B18, gated on the map
 * module's own pointers. Pause menus (battle/training and Another Road's field pause)
 * are mapped in their own section below, and so is the 1v1 battle's HUD (BattleRead below:
 * both fighters' health and ki, the timer, knockouts). The shop/Booster screens and the
 * post-battle RESULT screen's rank/stars are NOT mapped — see the notes in the registry
 * entry and the doc.
 *
 * READ-ONLY. This adapter reads memory and speaks. It never writes RAM and never moves the
 * player; the proximity and team checks it uses are the game's own.
 */
#include "adapter.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdint.h>

namespace oga {
namespace dbzar {

// ---- the verified field-mode layout ----------------------------------------
constexpr uint32_t ENT_BASE   = 0x08A852D0u;   // live; static 0x08805780 + relocation
constexpr uint32_t ENT_STRIDE = 0xF0u;
constexpr int      ENT_COUNT  = 0x25;         // 37

constexpr uint32_t CITY_BASE   = 0x08A876B0u; // live; static 0x08803B60 + relocation
constexpr uint32_t CITY_STRIDE = 0x70u;
constexpr int      CITY_COUNT  = 5;          // the module walks exactly 5

constexpr uint32_t ENT_TEAM   = 0x30u;        // i32; -1 = unused slot
constexpr uint32_t ENT_ACTIVE = 0xD1u;        // byte

constexpr uint32_t CITY_ID     = 0x00u;       // u16
constexpr uint32_t CITY_X      = 0x10u;       // float
constexpr uint32_t CITY_Y      = 0x14u;       // float altitude (cities ~45, flight ~497)
constexpr uint32_t CITY_Z      = 0x18u;       // float
constexpr uint32_t CITY_CUR    = 0x20u;       // i32 current health
constexpr uint32_t CITY_MAX    = 0x24u;       // i32 max health
constexpr uint32_t CITY_RADIUS = 0x28u;       // float
/// city +0x04 is the city's NAME id into the loaded MSG_AR_CITY #MSG container. Live-checked
/// against the HUD: in a real stage city[0] (+0x04 = 1) printed "South Village", city[1]
/// (+0x04 = 0) "City A", city[2] (+0x04 = 2) "City B". The city HUD draw (FUN_0001bf08)
/// passes psVar2[2] (byte +0x04) to its name lookup, which is what pins the offset.
constexpr uint32_t CITY_NAME_ID = 0x04u;      // i32

/// Entity field health (the field reader's player/ally/enemy HP). FUN_0001964c adds the
/// game's repair/damage amount to [ent + 0x5C] as an INT and clamps it to [ent + 0x60]; both
/// read 2500/2500 on live entities. The game's damage/repair loops split the SIDES by slot
/// index, not by the team word: slots 0..2 are the player side, 3..0x24 the enemy side.
constexpr uint32_t ENT_HP       = 0x5Cu;      // i32 current health
constexpr uint32_t ENT_HP_MAX   = 0x60u;      // i32 max health
constexpr uint32_t ENT_CHAR     = 0x44u;      // i32 character id (roster name id)
constexpr int FIELD_SIDE_PLAYER_SLOTS = 3;

/// The AR runtime state struct. FUN_000213c4 returns it: the LIVE instruction reads
/// lui v0,0x08a9 / addiu v0,v0,0xa6e0 -> 0x08A8A6E0 (the static decompile's 0x6b90 is the
/// relocation addend). +0x00 is the mission clock in frames (+1 per update, FUN_000253e0),
/// and +0x6F4 is a pointer to a pointer to the time limit IN SECONDS: the HUD timer and the
/// results read `limit * 0x3c - tick` (FUN_00022df4 / FUN_0002e900).
constexpr uint32_t AR_STATE     = 0x08A8A6E0u;
constexpr uint32_t AR_TICK      = 0x00u;      // i32 elapsed mission frames
constexpr uint32_t AR_TIME_PTR  = 0x6F4u;     // -> ptr -> i32 limit seconds

/// The loaded AR #MSG containers, via the game's own AR message-table pointers (static .bss
/// words, live-read across three field dumps and a live debugger read). Each word points at
/// a '!MSG' container (count at +0x12, name-pointer array at +0x14, UTF-16 text-pointer
/// array at +0x18) when that message set is resident, 0 otherwise.
constexpr uint32_t AR_MSG_CITY_PTR    = 0x08A8B408u;
constexpr uint32_t AR_MSG_MISSION_PTR = 0x08A8B4F4u;
constexpr uint32_t AR_MSG_CLEAR_PTR   = 0x08A8B4FCu;

/// The ACTIVE story-scene message container pointer (static 0x33FBC + relocation 0x08A83B50).
/// LIVE-CHECKED (PPSSPP, ULUS10234, 2026-12-24): reads the container base (measured 0x08BA2340,
/// 27 entries MSG_AR_001_04_000..026) while a story cutscene's dialogue box is on screen, and
/// reads 0 in field play, battles, menus, and after the scene unloads. See the story-reader
/// section below for what it does and does not tell us.
constexpr uint32_t STORY_CONT_PTR = 0x08AB7C0Cu;
/// Static pointer word to the story scene's line counter (static 0x0C7B5C + relocation
/// 0x08A83B50). LIVE-CHECKED (PPSSPP, ULUS10234, 2026-12-24): while chapter 1 scene 001_04
/// was on screen its value was 0x09AF0080, and that word read 0 at scene start / re-entry,
/// 1, 21, 22, 23 ... matching the dialogue box on screen, stepped with each advance, read 27
/// (= container count) after the last line, and reset to 0 on re-entry. Read with a pointer
/// and range check; the reader falls back to its own position if it is not readable.
constexpr uint32_t STORY_LINE_PTR = 0x08B4B6ACu;

constexpr uint32_t AR_MODE    = 0x089B51D4u;  // EBOOT .data, static
/// ⛔ A SECOND, STRONGER GATE. AR_MODE stays 1 for the whole of Another Road -- through battles,
/// pause menus and mission-result screens -- so it is not a liveness test. This word is a POINTER
/// (measured 0x09AF1760) while the field's own task objects are resident, and it reads 0 once a
/// battle has torn the field down. Measured across one session: 0x09AF1760 in the live field AND
/// on the mission's own Time Up frame, and 0 everywhere else (battles, pause menu, main menu,
/// fresh boot). So it refuses those, which is the failure that was actually measured.
/// LIMIT, stated because it matters: it answers "is the field module alive", NOT "is the mission
/// still running" -- it does not refuse on the Time Up screen.
constexpr uint32_t FIELD_LIVE  = 0x089B03E4u;  // a pointer while the field tasks are resident
constexpr uint32_t AR_CHAPTER = 0x089B51D5u;

/// ---- Senzu Bean counters (live + decompile, 2026-12-24) --------------------------------
/// The field HUD's two bottom-corner Senzu boxes are drawn by FUN_0001cc50 -> FUN_0001c928:
/// the box's row is the Senzu count of the entity named by the side's HUD plate
/// (FUN_000219c8(side) = 0x08A8ADE0 + side*0xC; word 0 is the entity slot), and the count is
/// entity +0x68. FUN_00025f10 loads +0x68 from the stage record's +0x1D8 at field start,
/// FUN_0000dd6c / FUN_0000d198 decrement it when that side loses a battle (removing the
/// entity at -1), and FUN_000250f8's "Give <name> a Senzu Bean?" transfer moves one bean
/// from the player entity to a fallen ally. LIVE (Time Up field, chapter 1): both plates
/// read slot 0 and slot 3, both entities read +0x68 = 0 and the HUD boxes read "Left / 0".
constexpr uint32_t AR_SIDE_PLATE   = 0x08A8ADE0u;  // two 0xC-byte per-side HUD plate structs
constexpr uint32_t AR_PLATE_STRIDE = 0x0Cu;
constexpr uint32_t AR_PLATE_SLOT   = 0x00u;        // i32 entity slot whose box is on screen
constexpr uint32_t ENT_SENZU       = 0x68u;        // i32 Senzu Beans left (lives)

/// ---- Clear Condition / Mission text selection (decompile + live, 2026-12-24) ------------
/// The game does NOT select mission text by chapter index. FUN_00015f40 / FUN_00015efc and
/// the [AR MSN] state's Zeni display (FUN_00016000) read the current field/mission slot at
/// 0x08A85160 (iRam00001610), look it up in a 38-byte slot->mission-id table at 0x089B1ACF
/// (live-computed by the game's own relocated instruction: lui 0x089b / addiu 0x1ad0, lbu -1
/// (base+slot); the same 38 values appear at 0x089B3BD3 in the loaded image), and index
/// MSG_AR_MISSION by missionId*3 + step (step at 0x08A85164). The 24-entry MSG_AR_CLEAR
/// container is 1:1 with mission ids (0..23). Table values 255 and 24 are the game's own
/// "no mission" sentinels (FUN_00015230 rejects >= 0x18). LIVE: chapter-1 field slot 1 ->
/// table[1] = 0 -> CLEAR_00 "Defeat Dabura in a limited time!" / MISSION_01_00 (70% rule),
/// which is the pair the adapter already spoke for chapter 1.
constexpr uint32_t AR_MISSION_SLOT = 0x08A85160u;  // i32 field/mission slot (0..37)
constexpr uint32_t AR_MISSION_STEP = 0x08A85164u;  // i32 mission chain step (0..2; -1 idle)
constexpr uint32_t AR_SLOT_TABLE   = 0x089B1ACFu;  // 38-byte slot -> mission id
constexpr int AR_SLOT_TABLE_LEN    = 38;
constexpr int AR_MISSION_ID_MAX    = 23;

constexpr uint32_t RAM_LO = 0x08800000u;      // PSP user RAM
constexpr uint32_t RAM_HI = 0x0A000000u;

/// The game's OWN damage bands, from FUN_0001a90c's three ratio comparisons.
constexpr float kBandHealthy  = 0.80f;
constexpr float kBandHurt     = 0.50f;
constexpr float kBandCritical = 0.30f;

static bool CueSnapshotFill(CueSnapshot* out);   // defined below; registered at the bottom

static const Host* g_host = nullptr;
static float g_lastRatio[CITY_COUNT] = {0};
static bool  g_haveRatio[CITY_COUNT] = {false};
/// Per-city band latches for the frame watch below: index 0/1/2 is the game's
/// 80/50/30 line. A latched band has been announced for this fall and stays
/// quiet until the city recovers past the band plus kBandRearm — the same
/// latch + re-arm shape as the PSP health watches (SfTrackSide) and the KHBBS
/// low-HP warning, so a city hovering at an edge cannot chatter, while a
/// repaired city that falls again is a new event and speaks.
static bool  g_bandLatch[CITY_COUNT][3] = {};
constexpr float kBandRearm = 0.05f;   // five points: the family's margin, and BucketPct's grain
/// Elevation deadband in world units. A live chapter-1 field read the player and enemy at
/// y=497 and the cities at y=45-46, so a 450-unit gap is well outside it while same-altitude
/// entities read equal; 20 units keeps tiny vertical jitter from flipping the cue.
constexpr float kAltDeadband = 20.0f;
/// Player-side field health bands (entity +0x5C/+0x60), same latch + re-arm shape as cities.
/// The game's own city bands 80/50/30 are used: the mission texts speak of health falling
/// below a percentage, and 80/50/30 is the ladder the game's HUD code acts on.
static float g_entRatio[ENT_COUNT] = {0};
static bool  g_entHaveRatio[ENT_COUNT] = {false};
static bool  g_entLatch[ENT_COUNT][3] = {};
/// Countdown threshold latches for the mission timer: bits 30s / 10s / 5s / 0s. The timer
/// only falls, so a latch is re-armed only when the field is left or the clock resets.
static int  g_timerLatch = 0;
static bool g_timerPrimed = false;

// ---- THE TARGET RING ------------------------------------------------------------------
// The player's own decision (2026-10-08): ONE ring over all three target kinds --
// enemies first (what you kill), then cities (what you save), then allies (who you can
// hand a Senzu to). Which kind is selected is remembered ACROSS frame polls, because the
// cue reads this state every frame while the player's prev/next presses change it.
enum TargetKind { KindNone = 0, KindEnemy = 1, KindCity = 2, KindAlly = 3 };
static int g_ringKind = KindEnemy;    // the ring starts on enemies: killing them is the win
static int g_ringIndex = 0;           // index WITHIN the selected kind

// ---- THE BEACON FOCUS (2026-12-24) ------------------------------------------------------
// The Budokai 3 Access convention Devin asked for: R3 (the Guide command) SELECTS what
// the beacon points at, stepping through the field's targets one press at a time. A
// selection is pinned by IDENTITY (kind + slot), never by ring index: the ring re-sorts
// on every poll (enemies nearest-first), so an index can silently change which thing it
// names as the player flies, and a target the player chose must not drift to a nearer
// one. KindNone is the state before the first selection, and there the ring and the
// nearest-enemy fallback behave exactly as they always have. The focus dies with the
// field (CueSnapshotFill clears it when the field is not live), so a new stage starts
// on the automatic ring again.
static int g_focusKind = KindNone;   // KindNone = no selection: the automatic ring
static int g_focusSlot = -1;         // entity slot, or city slot, within the focus kind
static int g_focusOrd  = 0;          // the selection's place in the flattened cycle, so
                                     // a vanished target advances to its successor
static int g_focusIndex = 0;         // the selection's index WITHIN its kind, which is
                                     // where its same-kind successor sits when it goes

// The bearing is measured, not read: the game stores no facing (see the doc). We remember
// the last two positions and treat the direction of travel as "forward".
static bool  g_havePrevPos = false;
static float g_prevX = 0, g_prevZ = 0;
static float g_headingDeg = 0;        // degrees clockwise from map north
static bool  g_headingLive = false;   // true only while the player is actually moving
static uint64_t g_headingStampMs = 0; // when the heading was last measured

/// How far the player must move between polls before the movement counts as a heading.
/// WHY NOT ZERO: at rest the position jitters by fractions of a unit, and a heading taken
/// from jitter is a random direction presented with confidence. 1.5 world units is above
/// the jitter and below any real steering input.
constexpr float kHeadingMinMove = 1.5f;
/// A heading older than this reads as stale, and the cue says so (heading_live = false)
/// rather than pointing the player confidently down a direction they have since left.
constexpr uint32_t kHeadingStaleMs = 2500;

// ---------------------------------------------------------------------------
// reads
// ---------------------------------------------------------------------------
static uint8_t  R8 (uint32_t a) { return g_host && g_host->read8  ? g_host->read8 (g_host->ctx, a) : 0; }
static uint16_t R16(uint32_t a) { return g_host && g_host->read16 ? g_host->read16(g_host->ctx, a) : 0; }
static uint32_t R32(uint32_t a) { return g_host && g_host->read32 ? g_host->read32(g_host->ctx, a) : 0; }
static int32_t  RI32(uint32_t a) { return (int32_t) R32(a); }
static float    RF32(uint32_t a) {
    uint32_t w = R32(a);
    float f;
    memcpy(&f, &w, 4);
    return f;
}
static bool InRam(uint32_t a, uint32_t n) { return a >= RAM_LO && a < RAM_HI && n <= RAM_HI - a; }

/// The mode flag is what tells us Another Road is up at all. Everything else here is
/// meaningless outside it, so this is the gate every command and the frame hook use.
static bool InAnotherRoad(void) { return R8(AR_MODE) == 1; }

/// Is a FIELD actually running? Both the mode flag and the field module's own live pointer must
/// agree. Every spoken field answer goes through this, because AR_MODE alone stays true on the
/// battle and menu screens and would let a dead mission's city health be read out mid-battle.
static bool FieldIsLive(void) { return InAnotherRoad() && R32(FIELD_LIVE) != 0; }

/// The chapter the game is in. NOT a browse cursor: the decompile and a live test both
/// showed this value does not move while the Chapter Select map is browsed.
static int ChapterIndex(void) { return (int) R8(AR_CHAPTER); }

// ---------------------------------------------------------------------------
// speech helpers
// ---------------------------------------------------------------------------
static void SayRaw(const char* text, Priority prio, const char* group, const char* key)
{
    if (!text || !*text) return;
    if (g_host->announce_q) {
        Announcement a;
        a.text = text;
        a.priority = prio;
        a.group = group;
        a.dedup_key = key;
        a.expiry_ms = kAnnounceDefault;
        a.min_interval_ms = kAnnounceDefault;
        a.player = -1;
        announce(g_host->announce_q, a, g_host->now_ms);
    } else if (g_host->speak) {
        // Host-test stubs (and hosts that predate the queue) speak synchronously.
        g_host->speak(g_host->ctx, text, prio == Priority::High);
    }
}

/// Percentages are rounded down to the nearest 5. WHY: the gauge moves continuously while
/// an enemy is on a city, and "37 percent" becoming "36 percent" is noise a player cannot
/// act on. The game's own bands are 80/50/30, so 5 points is already finer than anything it
/// distinguishes.
static int BucketPct(int pct) { return (pct / 5) * 5; }


// ---------------------------------------------------------------------------
// THE MENU READER (the engine's menu state struct + character select)
// ---------------------------------------------------------------------------
// HOW THIS WAS FOUND (live PPSSPP, ULUS10234, 2026-12-22): the decompiled menu
// module keeps its whole state in one heap struct S. The engine's active-menu
// holder H is a field INSIDE S at +0x198: its first two words are
//   +0x00 = &menu descriptor table[menuId]   +0x04 = menuId
// and that (tableRow, menuId) pair is UNIQUE in RAM while a menu is on screen
// (one hit, checked against a full 24 MiB dump). That is what makes S
// locatable at runtime every boot: find the pair, S = H - 0x198.
//
// FIELDS OF S (offset from the decompile's accessors FUN_000e312c /
// FUN_000e316c, then checked against a live menu and driven with the D-pad):
//   +0x070  menuId  (1 main menu, 6 Options, 14 Assign Buttons, 15 Sound,
//            16 Save/Load, 18 Screen Display, 20 Connection Style; verified
//            live by entering each screen)
//   +0x994  item COUNT of the current screen
//   +0x998  SELECTED INDEX (down moves it +1, up -1; this is the per-list
//            cursor the old reader scripts hunted for and never found. The
//            old scripts read +0x74 of the HOLDER, which is not a cursor.)
//   +0x214  item descriptors, stride 0x78. Item i:
//             +0x2a, +0x2c  short layout ids
//             +0x2e         short index into the loaded #MSG container = the
//                           item's TEXT (the game's own words)
//   +0xA80  the loaded #MSG container: '!MSG', u16 count at +0x12, names
//           pointer array at +0x14 (ASCII "MSG_MN_..."), UTF-16 text pointer
//           array at +0x18. So descriptions come from the game's RAM.
//
// ⛔ THE BIG MENU LABELS ARE NOT STRINGS IN RAM. The main-menu labels are
// drawn from pre-rendered sprite blocks; a full-RAM scan in both encodings
// finds no "Another Road" / "Arcade" / "Options" text. So the spoken NAMES
// for the main menu and Options are the verified on-screen labels (keyed by
// menuId + index), while every other screen speaks the game's own #MSG
// description read live. Item ids NOT covered by a text fall back to
// "Item N" — never a guess.
//
// ⛔ CHARACTER SELECT DOES NOT USE S. S is freed there (reads garbage). Its
// cursor is the word at "PLAYER\0\0COM\0" + 0x10 = a roster name-table id;
// the id JUMPS (0,1,2,18,3,4,23,5,...) because it indexes the name table
// while the list runs in the game's display order. 24 (and -1) are Random.
// ⛔ THE ANCHOR LINGERS after leaving the screen: on Game Settings and the
// training pause menu the same anchor still reads a stale id with zeroed tail
// words. The screen's own phase word sits at cursor-0x20: 0/1 on character
// select, 3 on Game Settings — that is what the live gate uses.
//
// WHAT IS NOT MAPPED (honest negatives, see docs/research/dbzar-menus-adapter.md):
//   - Pause menus do NOT use S: checked live on the Training pause menu, the menu
//     holder is absent. They have their own static state structs and are read by the
//     pause section below (0x08B44D20 battle/training, 0x08A8A6C4 Another Road field).
//   - Chapter Select is a graph with no list cursor (see
//     dbzar-chapter-select-map.md); not reached in this pass.
//   - Customise / Booster Shop / results screens were not reached; they will
//     read through S automatically if they are engine menus, and refuse if not.

constexpr uint32_t MENU_TABLE   = 0x089EBBA0u;  // descriptor table (RAM), row stride 0x14
constexpr uint32_t MENU_STRIDE  = 0x14u;
constexpr int      MENU_ROWS    = 24;
/// The holder H is a field of the state struct S at this offset (decompile:
/// piRam00034660; the runtime holder was found inside S at H = S + 0x198).
constexpr uint32_t MENU_HOLDER_IN_STATE = 0x198u;

constexpr uint32_t MS_MENUID    = 0x070u;
constexpr uint32_t MS_COUNT     = 0x994u;
constexpr uint32_t MS_SEL       = 0x998u;
constexpr uint32_t MS_ITEM0     = 0x214u;
constexpr uint32_t MS_ITEM_STRIDE = 0x78u;
constexpr uint32_t MS_ITEM_TEXTID = 0x2Eu;
/// Toggle-row widgets (LIVE 2026-12-24): item i +0x24 is the widget type (1 = two-value
/// toggle, 4/5 = sound sliders, 7 = disabled/plain row), +0x38 the current value index,
/// and +0x3c the value count (2 for every toggle row: Voice Select, Gauge Display,
/// Display Priority, Accept Battle). The value words are sprite text; their labels were
/// read off the live screens (see docs/research/dbzar-budokai3-inspired.md).
constexpr uint32_t MS_ITEM_TYPE   = 0x24u;
constexpr uint32_t MS_ITEM_VALUE  = 0x38u;
constexpr uint32_t MS_ITEM_VCOUNT = 0x3Cu;
constexpr uint32_t MS_MSG       = 0xA80u;
constexpr uint32_t MSG_MAGIC    = 0x47534D21u;  // "!MSG" bytes '!','M','S','G' little-endian

/// Character select: "PLAYER\0\0COM\0" starts 0x10 before the cursor word.
constexpr uint32_t CS_STR_FROM_CURSOR = 0x10u;
constexpr uint32_t CS_PLAYER_W0 = 0x59414C50u;  // "PLAY"
constexpr uint32_t CS_PLAYER_W1 = 0x00005245u;  // "ER\0\0"
constexpr uint32_t CS_COM_W     = 0x004D4F43u;  // "COM\0"
/// Phase word 0x20 BEFORE the cursor: 0 Select Characters (player), 1 Select Characters
/// (partner), 2 Team Edit, 3 Game Settings (anchor lingers with a stale id -> refused).
constexpr uint32_t CS_PHASE_FROM_CURSOR = 0x20u;
constexpr int      CS_PHASE_MAX = 2;
/// Roster name table (24 UTF-16 pointers). Build-static: ELF 0x1E03F0 + 0x08804000.
constexpr uint32_t ROSTER_TABLE = 0x08A243F0u;
constexpr int      ROSTER_COUNT = 24;
/// The game's own display order of the 16 selectable characters, as name-table ids
/// (live-verified by cycling the cursor: 0,1,2,18,3,4,23,5,...; 24 = Random).
static const int kCharDisplay[] = { 0, 1, 2, 18, 3, 4, 23, 5, 6, 7, 8, 9, 19, 10, 11, 12 };
constexpr int kCharDisplayCount = 16;
constexpr int kCharRandomId = 24;      // measured here; -1 also treated as Random

/// menuId -> screen label. ONLY screens whose label was confirmed on screen are
/// named (live entry by hand); an unverified id is spoken as "Menu N", never guessed.
struct MenuScreenName { int id; const char* name; };
static const MenuScreenName kMenuScreenNames[] = {
    { 1,  "Main menu" },
    { 2,  "Arcade" },
    { 3,  "Z Trial" },
    { 4,  "Network Battle" },
    { 5,  "Profile Card" },
    { 6,  "Options" },
    { 14, "Assign Buttons" },
    { 15, "Sound" },
    { 16, "Save/Load" },
    { 18, "Screen Display" },
    { 20, "Connection Style" },
    // Profile Card's five children (menuId 9..13, live-verified in that order from rows
    // 0..4). Their own titles are sprite blocks and the #MSG container is stale on them,
    // so the label is the game's OWN description of the row that opens them, read live
    // from the Profile Card container (MSG names 36..40).
    { 9,  "Buy materials for creating Profile Cards" },
    { 10, "Edit your profile card for network battles" },
    { 11, "View your battle records" },
    { 12, "View the results of your network battles" },
    { 13, "View the profile cards of your friends and rivals" },
};
/// Verified on-screen labels for the two screens whose labels are sprite blocks
/// (no string in RAM). Order = display order, confirmed live against the #MSG
/// descriptions the game shows for each row.
static const char* const kMainMenuLabels[7] = {
    "Another Road", "Arcade", "Z Trial", "Network Battle", "Training", "Profile Card", "Options"
};
static const char* const kOptionsLabels[6] = {
    "Assign Buttons", "Sound", "Save/Load", "Connection Style", "Screen Display", "Voice Select"
};

static uint32_t g_menuS = 0;             // cached menu state struct address (0 = unknown)
static uint32_t g_scanNext = 0;          // incremental scan cursor
static uint64_t g_scanWaitUntil = 0;     // throttle after a full pass finds nothing
static uint32_t g_anchorCur = 0;         // cached char-select cursor address (0 = unknown)
static int      g_annMenuId = -1;        // last announced (menuId, count, sel)
static int      g_annCount = -1;
static int      g_annSel = -1;
static int      g_annChar = -2;          // last announced char id (-2 = none)
static int      g_annCharPhase = -1;     // last announced anchor phase (-1 = none)
static int      g_annCharPlayer = -2;    // last announced partner-select player id
static bool     g_annCharLive = false;
static bool     g_annStageLive = false;  // last announced Stage Select state
static int      g_annStageCh = -1;
static int      g_annStageNode = -1;

constexpr uint32_t kMenuScanPerFrame = 0x80000u;   // 512 KiB of words per frame while scanning
constexpr uint32_t kMenuScanRetryMs  = 600u;       // after a full pass with no menu, wait this long

static void MenuToggleReset(void);   // defined with the toggle-row value helpers below

/// Forget every menu / character-select cache and announcement latch (attach/detach).
static void MenuReset(void)
{
    g_menuS = 0; g_scanNext = 0; g_scanWaitUntil = 0;
    g_anchorCur = 0;
    g_annMenuId = -1; g_annCount = -1; g_annSel = -1;
    g_annChar = -2; g_annCharPhase = -1; g_annCharPlayer = -2; g_annCharLive = false;
    g_annStageLive = false; g_annStageCh = -1; g_annStageNode = -1;
    MenuToggleReset();
}

/// Decode a NUL-terminated UTF-16LE string from RAM to ASCII speech. Newlines and
/// line breaks fold to a space; a non-ASCII unit becomes '?'; trailing spaces trimmed.
static void DecodeUtf16Text(uint32_t addr, char* out, int cap)
{
    int n = 0;
    if (!out || cap <= 0) return;
    out[0] = 0;
    for (int k = 0; k < 200 && n < cap - 1; k++) {
        uint16_t ch = R16(addr + (uint32_t) k * 2);
        if (ch == 0) break;
        if (ch == '\n' || ch == '\r' || ch == '\t' || ch == ' ') {
            if (n > 0 && out[n - 1] != ' ') out[n++] = ' ';
            continue;
        }
        if (ch >= 0x21 && ch < 0x7F) out[n++] = (char) ch;
        else if (ch == 0xAE) continue;             // the registered-mark glyph after a name ("Goku ®")
        else if (ch >= 0xA0) { if (n > 0 && out[n - 1] != ' ') out[n++] = ' '; }
    }
    while (n > 0 && (out[n - 1] == ' ')) n--;
    out[n] = 0;
}

/// Read the text of message `idx` from the #MSG container at S + 0xA80.
static bool MenuMsgText(uint32_t S, int idx, char* out, int cap)
{
    out[0] = 0;
    if (idx < 0) return false;
    uint32_t c = S + MS_MSG;
    if (!InRam(c, 0x1C)) return false;
    if (R32(c) != MSG_MAGIC) return false;
    int cnt = (int) R16(c + 0x12);
    if (cnt <= 0 || cnt > 2048 || idx >= cnt) return false;
    uint32_t texts = R32(c + 0x18);
    if (!InRam(texts, (uint32_t)(idx * 4 + 4))) return false;
    uint32_t tp = R32(texts + (uint32_t) idx * 4);
    if (!InRam(tp, 2)) return false;
    DecodeUtf16Text(tp, out, cap);
    return out[0] != 0;
}

/// Is S a live engine menu state? Checks the holder pair, the menuId copy and a plausible
/// count. Every field must agree, so a freed/garbage struct fails closed.
static bool MenuValidate(uint32_t S, int* outId)
{
    if (!InRam(S, MS_MSG + 0x40)) return false;
    uint32_t row = R32(S + MENU_HOLDER_IN_STATE);
    if (row < MENU_TABLE || row >= MENU_TABLE + (uint32_t) MENU_ROWS * MENU_STRIDE) return false;
    uint32_t off = row - MENU_TABLE;
    if (off % MENU_STRIDE) return false;
    int id = (int)(off / MENU_STRIDE);
    if (id < 1 || id >= MENU_ROWS) return false;
    if ((int) R32(S + MENU_HOLDER_IN_STATE + 4) != id) return false;
    if ((int) R32(S + MS_MENUID) != id) return false;
    // The engine's item array holds 16 slots (FUN_000e316c clears exactly 0x10); anything
    // past 32 is a garbage word, not a menu list.
    if (R32(S + MS_COUNT) > 32u) return false;
    if (outId) *outId = id;
    return true;
}

static bool CharSelCandidateAt(uint32_t cur);   // defined below

/// Scan [lo, hi) for the unique (tableRow, menuId) word pair. The same pass also picks up
/// the character-select anchor when one exists (the anchor's first word shares the read),
/// so a screen without S can still be found by the one scan.
static bool MenuFindRange(uint32_t lo, uint32_t hi, uint32_t* outS)
{
    if (lo < RAM_LO) lo = RAM_LO;
    if (hi > RAM_HI) hi = RAM_HI;
    for (uint32_t a = lo; a + 8 <= hi; a += 4) {
        uint32_t v = R32(a);
        if (v == CS_PLAYER_W0 && !g_anchorCur) {
            uint32_t cur = a + CS_STR_FROM_CURSOR;
            if (CharSelCandidateAt(cur)) g_anchorCur = cur;
            continue;
        }
        if (v < MENU_TABLE || v >= MENU_TABLE + (uint32_t) MENU_ROWS * MENU_STRIDE) continue;
        uint32_t off = v - MENU_TABLE;
        if (off % MENU_STRIDE) continue;
        uint32_t id = off / MENU_STRIDE;
        if (R32(a + 4) != id) continue;
        if (a < RAM_LO + MENU_HOLDER_IN_STATE) continue;
        uint32_t S = a - MENU_HOLDER_IN_STATE;
        int got = 0;
        if (!MenuValidate(S, &got)) continue;
        if (R32(S + MENU_HOLDER_IN_STATE) != v) continue;
        if (outS) *outS = S;
        return true;
    }
    return false;
}

/// Is the cached menu state still live? Clears the cache on mismatch.
static bool MenuLive(int* outId)
{
    if (g_menuS && MenuValidate(g_menuS, outId)) return true;
    if (g_menuS) g_menuS = 0;
    return false;
}

/// Full synchronous locate. Used by commands (an answer should not wait for the frame scan).
static bool MenuLocateFull(int* outId)
{
    if (MenuLive(outId)) return true;
    uint32_t S = 0;
    if (MenuFindRange(RAM_LO, RAM_HI, &S) && MenuValidate(S, outId)) {
        g_menuS = S;
        return true;
    }
    return false;
}

/// One incremental slice of the locate scan, bounded per frame so the frame hook stays cheap.
/// After a full pass with no hit the scan idles briefly instead of rescanning every frame.
static bool MenuScanStep(uint64_t now)
{
    if (g_menuS) return true;
    if (now < g_scanWaitUntil) return false;
    uint32_t lo = g_scanNext ? g_scanNext : RAM_LO;
    uint32_t hi = lo + kMenuScanPerFrame;
    bool last = false;
    if (hi + 8 > RAM_HI) { hi = RAM_HI; last = true; }
    uint32_t S = 0;
    uint32_t scanHi = hi + 8;                        // overlap so a hit on the boundary is not missed
    if (scanHi > RAM_HI) scanHi = RAM_HI;
    if (MenuFindRange(lo, scanHi, &S) && MenuValidate(S, nullptr)) {
        g_menuS = S;
        g_scanNext = 0;
        return true;
    }
    if (last) { g_scanNext = 0; g_scanWaitUntil = now + kMenuScanRetryMs; }
    else      { g_scanNext = hi; }
    return false;
}

static const char* MenuScreenName(int id)
{
    for (size_t i = 0; i < sizeof(kMenuScreenNames) / sizeof(kMenuScreenNames[0]); i++)
        if (kMenuScreenNames[i].id == id) return kMenuScreenNames[i].name;
    return nullptr;
}

static void MenuScreenLabel(int id, char* out, int cap)
{
    const char* n = MenuScreenName(id);
    if (n) snprintf(out, cap, "%s", n);
    else   snprintf(out, cap, "Menu %d", id);
}

/// Verified fixed label for (menuId, index), or null when this screen has none.
static const char* MenuFixedLabel(int menuId, int idx)
{
    if (menuId == 1 && idx >= 0 && idx < 7) return kMainMenuLabels[idx];
    if (menuId == 6 && idx >= 0 && idx < 6) return kOptionsLabels[idx];
    return nullptr;
}

struct MenuSnap {
    int id;
    int count;
    int sel;
};

static bool MenuRead(MenuSnap* out)
{
    int id = 0;
    if (!MenuLive(&id)) return false;
    out->id = id;
    out->count = (int) R32(g_menuS + MS_COUNT);
    out->sel = (int) R32(g_menuS + MS_SEL);
    return true;
}

static int MenuItemTextId(const MenuSnap& m, int idx)
{
    if (idx < 0 || idx >= m.count || idx >= 32) return -1;
    uint32_t p = g_menuS + MS_ITEM0 + (uint32_t) idx * MS_ITEM_STRIDE + MS_ITEM_TEXTID;
    if (!InRam(p, 2)) return -1;
    return (int)(int16_t) R16(p);
}

/// Label for item `idx`: verified table label when one exists, else the game's own
/// #MSG description for that item, else "Item N". Returns true when the label came
/// from the fixed table (so callers do not repeat the same words as a description).
static bool MenuItemLabel(const MenuSnap& m, int idx, char* out, int cap)
{
    const char* fixed = MenuFixedLabel(m.id, idx);
    if (fixed) { snprintf(out, cap, "%s", fixed); return true; }
    char desc[200];
    int tid = MenuItemTextId(m, idx);
    if (tid >= 0 && MenuMsgText(g_menuS, tid, desc, sizeof desc)) {
        snprintf(out, cap, "%s", desc);
        return false;
    }
    snprintf(out, cap, "Item %d", idx + 1);
    return false;
}

static bool MenuItemDesc(const MenuSnap& m, int idx, char* out, int cap)
{
    int tid = MenuItemTextId(m, idx);
    if (tid < 0) return false;
    return MenuMsgText(g_menuS, tid, out, cap);
}

// ---- toggle-row values (Budokai Access's "COM Level: Weak" pattern, 2026-12-24) --------
// Every value below was verified on screen in PPSSPP (vision transcription, then checked
// against the descriptor's value index while pressing left/right):
//   Options (6) row 5 Voice Select    : 0 Japanese, 1 English   (default 1 English)
//   Screen Display (18) row 0 Gauge   : 0 OFF,      1 ON        (default ON)
//   Screen Display (18) row 1 Priority: 0 Front,    1 Behind    (default Front)
//   Connection Style (20) row 0 Accept: 0 ON,       1 OFF       (default OFF)
// If the row's widget is not type 1/count 2 or the index is out of range we stay silent
// about the value rather than guess; an unknown screen with a toggle row falls back to
// the existing row-only speech.
struct MenuToggleRow { int menuId, row; const char* label; const char* v[2]; };
static const MenuToggleRow kMenuToggleRows[] = {
    { 6,  5, "Voice Select",     { "Japanese", "English" } },
    { 18, 0, "Gauge Display",    { "Off", "On" } },
    { 18, 1, "Display Priority", { "Front", "Behind" } },
    { 20, 0, "Accept Battle",    { "On", "Off" } },
};
static const MenuToggleRow* MenuToggleRowFor(int menuId, int row)
{
    for (size_t i = 0; i < sizeof(kMenuToggleRows) / sizeof(kMenuToggleRows[0]); i++) {
        if (kMenuToggleRows[i].menuId == menuId && kMenuToggleRows[i].row == row)
            return &kMenuToggleRows[i];
    }
    return nullptr;
}
/// Read the value index of a two-value toggle row. False unless the descriptor says
/// type 1 + count 2 and the index is 0 or 1 (a changed widget shape is a refusal).
static bool MenuToggleRead(const MenuSnap& m, int* outIdx, const MenuToggleRow** outRow)
{
    if (m.sel < 0 || m.sel >= m.count || m.count > 32) return false;
    const MenuToggleRow* row = MenuToggleRowFor(m.id, m.sel);
    if (!row) return false;
    uint32_t b = g_menuS + MS_ITEM0 + (uint32_t) m.sel * MS_ITEM_STRIDE;
    if (!InRam(b, MS_ITEM_STRIDE)) return false;
    int type = (int) R32(b + MS_ITEM_TYPE);
    int cnt  = (int) R32(b + MS_ITEM_VCOUNT);
    int idx  = (int) R32(b + MS_ITEM_VALUE);
    if (type != 1 || cnt != 2) return false;
    if (idx < 0 || idx > 1) return false;
    if (outIdx) *outIdx = idx;
    if (outRow) *outRow = row;
    return true;
}

// The last toggle value announced for the current menu row. Primed silently when a row
// gains focus; a value change (from the game's own left/right handling) then speaks once.
static int  g_togMenu = -1, g_togRow = -1, g_togVal = -1;
static void MenuToggleReset(void) { g_togMenu = -1; g_togRow = -1; g_togVal = -1; }
static void MenuTogglePrime(const MenuSnap& m)
{
    int idx = 0; const MenuToggleRow* row = nullptr;
    if (MenuToggleRead(m, &idx, &row)) {
        g_togMenu = m.id; g_togRow = m.sel; g_togVal = idx;
    } else {
        g_togMenu = -1; g_togRow = -1; g_togVal = -1;
    }
}
/// Speak "<row>: <value>." only when the value index differs from the latched one.
/// `forceKey` lets the caller pass a dedup key; null builds one including the value.
static bool MenuToggleSpeakChange(const MenuSnap& m, Priority prio, const char* key)
{
    int idx = 0; const MenuToggleRow* row = nullptr;
    if (!MenuToggleRead(m, &idx, &row)) return false;
    bool sameRow = (g_togMenu == m.id && g_togRow == m.sel && g_togVal >= 0);
    if (!sameRow) {
        // First sighting of this row (or a fresh menu): prime silently, never chatter.
        g_togMenu = m.id; g_togRow = m.sel; g_togVal = idx;
        return true;
    }
    if (idx == g_togVal) return true;
    g_togVal = idx;
    char line[160], kbuf[40];
    snprintf(line, sizeof line, "%s: %s.", row->label, row->v[idx]);
    if (!key) { snprintf(kbuf, sizeof kbuf, "m%d:tv%d:%d", m.id, m.sel, idx); key = kbuf; }
    SayRaw(line, prio, "dbzar-menu", key);
    return true;
}

/// Speak the currently selected item. `screenName` prefixes the screen name; `withDesc`
/// appends the game's description for rows whose label came from the fixed table.
static void MenuSpeak(const MenuSnap& m, bool screenName, bool withDesc, Priority prio, const char* key)
{
    char scr[80], item[200], line[400];
    MenuScreenLabel(m.id, scr, sizeof scr);
    if (m.count <= 0) {
        snprintf(line, sizeof line, "%s.", scr);
        SayRaw(line, prio, "dbzar-menu", key);
        return;
    }
    if (m.sel < 0 || m.sel >= m.count) {
        snprintf(line, sizeof line, "%s, nothing selected.", scr);
        SayRaw(line, prio, "dbzar-menu", key);
        return;
    }
    bool fixed = MenuItemLabel(m, m.sel, item, sizeof item);
    if (screenName) snprintf(line, sizeof line, "%s, item %d of %d: %s", scr, m.sel + 1, m.count, item);
    else            snprintf(line, sizeof line, "Item %d of %d: %s", m.sel + 1, m.count, item);
    size_t l = strlen(line);
    if (l > 0 && line[l - 1] != '.' && l + 1 < sizeof line) { line[l] = '.'; line[l + 1] = 0; l++; }
    if (withDesc && fixed) {
        char desc[200];
        if (MenuItemDesc(m, m.sel, desc, sizeof desc) && l < sizeof line - 2) {
            snprintf(line + l, sizeof line - l, " %s", desc);
        }
    }
    SayRaw(line, prio, "dbzar-menu", key);
}

/// Every item of the current screen, one line each.
static void MenuSpeakList(const MenuSnap& m)
{
    char scr[80], item[200], line[320];
    MenuScreenLabel(m.id, scr, sizeof scr);
    snprintf(line, sizeof line, "%s, %d items.", scr, m.count);
    SayRaw(line, Priority::High, "dbzar-menu", nullptr);
    for (int i = 0; i < m.count && i < 32; i++) {
        MenuItemLabel(m, i, item, sizeof item);
        snprintf(line, sizeof line, "%d. %s", i + 1, item);
        SayRaw(line, Priority::High, "dbzar-menu", nullptr);
    }
}

// ---- character select ------------------------------------------------------

/// Is `v` a plausible roster id in the anchor's id word? (-1 is Random's sentinel.)
static bool CharIdPlausible(int v) { return (v >= 0 && v <= 0x30) || v == -1; }

/// Phase word 0x20 BEFORE the cursor, measured live on this build:
///   0 = Select Characters, choosing the PLAYER  (id word = player id)
///   1 = Select Characters, choosing the PARTNER (id word = partner<<16 | player)
///   2 = Team Edit                                (id word = the character id)
///   3 = Game Settings (the anchor LINGERS here with a stale id: refused)
/// and on the training path the pause screen keeps phase 3 too.
struct CharSnap {
    int phase;    // 0 player, 1 partner, 2 team edit
    int id;       // phase 0/2: the character; phase 1: the partner
    int player;   // phase 1: the player id (low half of the word)
};

static bool CharSelRead(uint32_t cur, CharSnap* out)
{
    if (cur < RAM_LO + CS_PHASE_FROM_CURSOR || !InRam(cur, 0x10)) return false;
    uint32_t a = cur - CS_STR_FROM_CURSOR;
    if (R32(a) != CS_PLAYER_W0) return false;
    if (R32(a + 4) != CS_PLAYER_W1) return false;
    if (R32(a + 8) != CS_COM_W) return false;
    if (R32(cur + 4) != 0 || R32(cur + 8) != 0) return false;
    int phase = (int) R32(cur - CS_PHASE_FROM_CURSOR);
    if (phase < 0 || phase > CS_PHASE_MAX) return false;
    // ⛔ The anchor LINGERS with phase 2 on every screen visited after Team Edit (measured
    // on Stage Select, the main menu and Profile Card), so phase 2 requires the Team Edit
    // module's own bytes: live flag 1, Customize grid flag 0, Booster Album flag 0.
    if (phase == 2) {
        if (R8(0x08AB9E00u) != 1) return false;
        if (R8(0x08AB9E01u) != 0) return false;
        if (R8(0x08AB9439u) != 0) return false;
    }
    uint32_t w = R32(cur);
    if (phase == 1) {
        int player = (int)(w & 0xFFFFu);
        int partner = (int)(w >> 16);
        if (!CharIdPlausible(player) || !CharIdPlausible(partner)) return false;
        out->phase = 1; out->id = partner; out->player = player;
        return true;
    }
    if (phase == 2 && (w >> 16) != 0) return false;   // Team Edit keeps a plain id word
    int v = (int) w;
    if (!CharIdPlausible(v)) return false;
    out->phase = phase; out->id = v; out->player = v;
    return true;
}

/// A lingering anchor (any phase) with plausible words and zeroed tail.
static bool CharSelCandidateAt(uint32_t cur)
{
    if (cur < RAM_LO + CS_PHASE_FROM_CURSOR || !InRam(cur, 0x10)) return false;
    uint32_t a = cur - CS_STR_FROM_CURSOR;
    if (R32(a) != CS_PLAYER_W0) return false;
    if (R32(a + 4) != CS_PLAYER_W1) return false;
    if (R32(a + 8) != CS_COM_W) return false;
    if (R32(cur + 4) != 0 || R32(cur + 8) != 0) return false;
    uint32_t w = R32(cur);
    return CharIdPlausible((int)(w & 0xFFFFu)) || CharIdPlausible((int) w);
}

static bool CharSelLive(CharSnap* out)
{
    if (g_anchorCur && CharSelRead(g_anchorCur, out)) return true;
    if (g_anchorCur && !CharSelCandidateAt(g_anchorCur)) g_anchorCur = 0;
    return false;
}

static bool RosterName(int id, char* out, int cap)
{
    out[0] = 0;
    if (id < 0 || id >= ROSTER_COUNT) return false;
    uint32_t p = R32(ROSTER_TABLE + (uint32_t) id * 4);
    if (!InRam(p, 2)) return false;
    DecodeUtf16Text(p, out, cap);
    return out[0] != 0;
}

static int CharDisplayPos(int id)
{
    for (int i = 0; i < kCharDisplayCount; i++) if (kCharDisplay[i] == id) return i;
    return -1;
}

/// One character's spoken name, or "Random" / "unknown character" for ids that have no name.
static void CharNameWord(int id, char* out, int cap)
{
    if (id == kCharRandomId || id == -1) { snprintf(out, cap, "Random"); return; }
    if (RosterName(id, out, cap)) return;
    snprintf(out, cap, "unknown character");
}

/// Speak the character-select / partner-select / Team Edit state.
static void CharSpeak(const CharSnap& c, bool screenName, Priority prio, const char* key)
{
    char name[48], line[220];
    if (c.phase == 2) {
        CharNameWord(c.id, name, sizeof name);
        if (c.id == kCharRandomId || c.id == -1)
            snprintf(line, sizeof line, "Team Edit. Random.");
        else
            snprintf(line, sizeof line, "%s%s.", screenName ? "Team Edit. " : "", name);
        SayRaw(line, prio, "dbzar-menu", key);
        return;
    }
    if (c.phase == 1) {
        char pname[48], partner[48];
        CharNameWord(c.id, partner, sizeof partner);
        CharNameWord(c.player, pname, sizeof pname);
        if (screenName)
            snprintf(line, sizeof line, "Select Characters, partner: %s. Player: %s.", partner, pname);
        else
            snprintf(line, sizeof line, "Partner: %s.", partner);
        SayRaw(line, prio, "dbzar-menu", key);
        return;
    }
    // phase 0: the player's own character, with the game's display position.
    if (c.id == kCharRandomId || c.id == -1) {
        snprintf(line, sizeof line, "%sRandom.", screenName ? "Select Characters: " : "");
        SayRaw(line, prio, "dbzar-menu", key);
        return;
    }
    int pos = CharDisplayPos(c.id);
    if (!RosterName(c.id, name, sizeof name)) {
        snprintf(line, sizeof line, "%sUnknown character.", screenName ? "Select Characters: " : "");
        SayRaw(line, prio, "dbzar-menu", key);
        return;
    }
    if (pos >= 0) {
        if (screenName)
            snprintf(line, sizeof line, "Select Characters, item %d of %d: %s.", pos + 1, kCharDisplayCount, name);
        else
            snprintf(line, sizeof line, "Item %d of %d: %s.", pos + 1, kCharDisplayCount, name);
    } else {
        snprintf(line, sizeof line, "%s%s.", screenName ? "Select Characters: " : "", name);
    }
    SayRaw(line, prio, "dbzar-menu", key);
}

// ---- Stage Select (Another Road's chapter map) -----------------------------
//
// DECOMPILE + LIVE (see docs/research/dbzar-menus-adapter.md): the chapter map keeps
// AR_MODE/AR_CHAPTER at 0x089B51D4/5, and the SELECTED NODE INDEX at 0x089B51D6
// (DAT_001b11d6, passed to the map renderer as param_4 and to FUN_00007cc0 to centre the
// camera). The node table pointer lives at 0x089B4B18, one 0x140-byte record per chapter,
// each record 32 entries of 10 bytes: [0]=x<<4|y, [1]=flags, [2]=terminator (0xFF after the
// last node), [3]=kind/id, [4..6]=left/up/down links, [7..9]=right links (0xFF = none).
// Liveness: two map-module pointers at 0x089B02A8 / 0x089B02B4 are NONZERO on Stage
// Select and ZERO in the opening cutscene, on character select and on Team Edit (diffed
// across two boots; cutscene and both screens). Field mode is refused by FieldIsLive().
constexpr uint32_t AR_MAP_NODE        = 0x089B51D6u;
constexpr uint32_t AR_RECORD_PTR      = 0x089B4B18u;   // *this = chapter 0 record
constexpr uint32_t AR_MAP_PTR_A       = 0x089B02A8u;
constexpr uint32_t AR_MAP_PTR_B       = 0x089B02B4u;
constexpr uint32_t AR_RECORD_STRIDE   = 0x140u;
constexpr int      AR_CHAPTERS        = 7;
constexpr int      AR_MAP_NODES_MAX       = 32;
constexpr int      AR_MAP_NODE_STRIDE     = 10;
// Per-chapter progress table (decompile FUN_000325e8 / FUN_000314a8 / FUN_000089d4,
// relocated data segment at 0x08A83B50; static 0x99dae -> runtime 0x08B1D8FE).
// Record = 0x4A bytes: [0] = saved node index, [1..9] other chapter state,
// +10 + node*2 = 16-bit node state: bit0 AVAILABLE (icon lit/unlocked; targets must
// have it to be moved onto), bit1 CLEARED (clear marker; a node needs it to move
// right/up/down off it), byte+1 low nibble = clear-marker variant.
// The byte two before the table (static 0x99dac -> 0x08B1D8FC) is the UNLOCKED CHAPTER
// COUNT (1 on a fresh save; FUN_000325e8 clamps the chapter index to it).
// Verified across a restart (same address; entering node 0 set bit0 live).
constexpr uint32_t AR_PROGRESS_TABLE  = 0x08B1D8FEu;
constexpr uint32_t AR_PROGRESS_STRIDE = 0x4Au;
constexpr uint32_t AR_PROGRESS_NODE0  = 10u;
constexpr uint32_t AR_PROGRESS_NODE_STRIDE = 2u;
constexpr uint32_t AR_CHAPTER_COUNT   = 0x08B1D8FCu;   // static 0x99dac

struct StageSnap {
    int chapter;   // 0-based chapter index (spoken as chapter + 1)
    int node;      // 0-based selected node
    int count;     // nodes in this chapter's record
    uint32_t rec;  // this chapter's record address
    uint8_t state; // progress byte: bit0 available, bit1 cleared (0 if !stateKnown)
    bool stateKnown;
};

static bool StageMapLive(StageSnap* out)
{
    if (!InAnotherRoad() || FieldIsLive()) return false;
    if (R32(AR_MAP_PTR_A) == 0 || R32(AR_MAP_PTR_B) == 0) return false;
    int ch = (int) R8(0x089B51D5u);
    int node = (int) R8(AR_MAP_NODE);
    if (ch < 0 || ch >= AR_CHAPTERS || node >= AR_MAP_NODES_MAX) return false;
    uint32_t base = R32(AR_RECORD_PTR);
    if (!InRam(base, AR_RECORD_STRIDE * (uint32_t) AR_CHAPTERS)) return false;
    uint32_t rec = base + (uint32_t) ch * AR_RECORD_STRIDE;
    int k = 0;
    while (k < AR_MAP_NODES_MAX && R8(rec + (uint32_t) k * AR_MAP_NODE_STRIDE + 2) != 0xFF) k++;
    if (k <= 0 || node >= k) return false;
    // The first node's position nibbles must be a grid cell (both nibbles <= 15 is trivially
    // true of any byte, so check the record terminator really follows the node count and
    // the selected node's links are in range).
    uint32_t np = rec + (uint32_t) node * AR_MAP_NODE_STRIDE;
    for (int i = 4; i < 10; i++) {
        uint8_t b = R8(np + (uint32_t) i);
        if (b != 0xFF && (int) b >= k) return false;
    }
    // The progress table is a second module's data, so sanity-check its chapter-count byte
    // (1..AR_CHAPTERS) before trusting a read: an unrecognised value means state unknown.
    int chapCount = (int) R8(AR_CHAPTER_COUNT);
    bool ok = (chapCount >= 1 && chapCount <= AR_CHAPTERS)
              && InRam(AR_PROGRESS_TABLE + AR_PROGRESS_STRIDE * (uint32_t)(AR_CHAPTERS - 1),
                       AR_PROGRESS_STRIDE);
    uint8_t state = 0;
    if (ok) {
        uint32_t ap = AR_PROGRESS_TABLE + (uint32_t) ch * AR_PROGRESS_STRIDE
                      + AR_PROGRESS_NODE0 + (uint32_t) node * AR_PROGRESS_NODE_STRIDE;
        state = R8(ap);
    }
    out->chapter = ch; out->node = node; out->count = k; out->rec = rec;
    out->state = state; out->stateKnown = ok;
    return true;
}

/// The linked nodes of `node` as 1-based numbers, comma separated ("2, 3"), or "none".
static void StageLinksWord(uint32_t rec, int node, int count, char* out, int cap)
{
    out[0] = 0;
    int n = 0;
    uint32_t np = rec + (uint32_t) node * AR_MAP_NODE_STRIDE;
    bool seen[AR_MAP_NODES_MAX];
    for (int i = 0; i < AR_MAP_NODES_MAX; i++) seen[i] = false;
    for (int i = 4; i < 10; i++) {
        uint8_t b = R8(np + (uint32_t) i);
        if (b == 0xFF || (int) b >= count || (int) b == node || seen[b]) continue;
        seen[b] = true;
        // collect then sort
    }
    for (int i = 0; i < count; i++) {
        if (!seen[i]) continue;
        if (n > 0 && n < cap - 2) { out[n++] = ','; out[n++] = ' '; }
        int w = snprintf(out + n, (size_t)(cap - n), "%d", i + 1);
        if (w > 0) n += w;
        if (n >= cap - 1) break;
    }
    if (n == 0) snprintf(out, cap, "none");
    else { out[n] = 0; }
}

/// A node's spoken identity. Record node[1] bit2 marks a SPECIAL node: its kind is a
/// marker label, and the three live-read labels are 0 START, 1 NEXT CHAPTER, 2 END (read
/// off the Stage Select screen). A normal node's kind 0..23 is the roster character id
/// whose portrait the map draws (live chapter 1 node 2: kind 21 = Dabura portrait,
/// roster name "Dabura"); while the node is not AVAILABLE the game draws the word "BOSS"
/// instead (live fresh chapter 1), so a locked battle node is spoken as "Boss" rather than
/// naming the hidden opponent. kind 24 (0x18) has its own sprite (0x9502168) and no
/// roster name, so it falls back to "Boss".
static bool StageNodeName(uint32_t rec, int node, bool known, uint8_t state, char* out, int cap)
{
    out[0] = 0;
    uint32_t np = rec + (uint32_t) node * AR_MAP_NODE_STRIDE;
    uint8_t flags = R8(np + 1), kind = R8(np + 3);
    if (flags & 4) {
        if (kind == 0) { snprintf(out, cap, "Start"); return true; }
        if (kind == 1) { snprintf(out, cap, "Next chapter"); return true; }
        if (kind == 2) { snprintf(out, cap, "End"); return true; }
        return false;
    }
    if (known && (state & 1) && kind < ROSTER_COUNT && RosterName(kind, out, cap)) return true;
    snprintf(out, cap, "Boss");
    return true;
}

static const char* StageStateWord(uint32_t rec, int node, bool known, uint8_t state)
{
    if (!known) return "";
    if (state & 2) return "Cleared";
    if (state & 1) return "Available";
    uint32_t np = rec + (uint32_t) node * AR_MAP_NODE_STRIDE;
    uint8_t flags = R8(np + 1), kind = R8(np + 3);
    if ((flags & 4) && kind == 0) return "";   // START is enterable on a fresh save
    return "Locked";
}

static void StageSpeak(const StageSnap& s, bool screenName, Priority prio, const char* key)
{
    char links[64], name[48], line[240];
    StageLinksWord(s.rec, s.node, s.count, links, sizeof links);
    bool hasName = StageNodeName(s.rec, s.node, s.stateKnown, s.state, name, sizeof name);
    const char* st = StageStateWord(s.rec, s.node, s.stateKnown, s.state);
    if (screenName)
        snprintf(line, sizeof line, "Stage Select, chapter %d, node %d of %d",
                 s.chapter + 1, s.node + 1, s.count);
    else
        snprintf(line, sizeof line, "Node %d of %d", s.node + 1, s.count);
    size_t l = strlen(line);
    if (hasName && l + 4 < sizeof line)
        snprintf(line + l, sizeof line - l, ": %s", name);
    l = strlen(line);
    if (st[0] && l + 4 < sizeof line)
        snprintf(line + l, sizeof line - l, ". %s", st);
    l = strlen(line);
    if (l + 14 < sizeof line)
        snprintf(line + l, sizeof line - l, ". Links: %s.", links);
    SayRaw(line, prio, "dbzar-menu", key);
}

static void StageSpeakList(const StageSnap& s)
{
    char line[200], links[64], name[48];
    snprintf(line, sizeof line, "Chapter %d, %d nodes.", s.chapter + 1, s.count);
    SayRaw(line, Priority::High, "dbzar-menu", nullptr);
    for (int i = 0; i < s.count; i++) {
        uint8_t st = 0;
        if (s.stateKnown)
            st = R8(AR_PROGRESS_TABLE + (uint32_t) s.chapter * AR_PROGRESS_STRIDE
                    + AR_PROGRESS_NODE0 + (uint32_t) i * AR_PROGRESS_NODE_STRIDE);
        StageLinksWord(s.rec, i, s.count, links, sizeof links);
        if (StageNodeName(s.rec, i, s.stateKnown, st, name, sizeof name)) {
            const char* sw = StageStateWord(s.rec, i, s.stateKnown, st);
            if (sw[0])
                snprintf(line, sizeof line, "Node %d: %s. %s. Links to %s.", i + 1, name, sw, links);
            else
                snprintf(line, sizeof line, "Node %d: %s. Links to %s.", i + 1, name, links);
        } else {
            snprintf(line, sizeof line, "Node %d. Links to %s.", i + 1, links);
        }
        SayRaw(line, Priority::High, "dbzar-menu", nullptr);
    }
}

// ---------------------------------------------------------------------------
// Team Edit / Customize / Booster Album (Another Road) and Profile Card's
// children (menuIds 9, 11, 12, 13)
// ---------------------------------------------------------------------------
// DECOMPILE + LIVE (2026-12-22, ULUS10234 v1.00; docs/research/dbzar-menus-adapter.md,
// "Fourth pass"). Every address is the runtime value read live in PPSSPP and tied to a
// decompiled accessor. The relocated data base is 0x08A83B50; rodata/data addresses add
// to 0x08804000.
//
// Team Edit, Customize and Booster Album are ONE module whose state is static:
//   0x08AB9E00 byte  1 while Team Edit or Customize is up, 0 after leaving (cross)
//   0x08AB9E01 byte  1 while the Customize booster grid is open
//   0x08AB9E03 byte  Team Edit row selector: 1 = row 0 (the character), 0 = row 1 (OK)
//   0x08AB9F68/6C    Customize grid cursor: i32 column, row (0..2)
//   0x08AB9B2C       Customize grid slots: 9 x 0x4c, index col*3+row; +0 i32 booster id
//                    (-1 = no booster); +4..+0x11 the decoded info the game stores there
//   0x08ABA2F8 u32   lock mask: bit (row*3+col) set = slot LOCKED (the padlock icon);
//                    verified live: 0x27 -> top row x3 + middle-right, matching the screen
//   0x08AB9B24 ptr   booster definition table: u16 count at +2, u32 entries at +4:
//                    bits 0..10 points, 11..13 stat (0..7), 14..15 category (0 Normal,
//                    1 Power Up, 2 Ultimate), 16..19 rank 1..9, 20..23 target, 24..31 flags
//   0x08B22B10       SAVED per-character boosters: 24 chars x 0x12 bytes (9 u16);
//                    0x8000 = empty, else id = low 9 bits; index row*3+col
//   0x08AB9439 byte  1 while the Booster Album is up
//   0x08AB943A s16   album category 0..3 (Normal, Power Up, Ultimate, Booster Shop;
//                    all four labels confirmed on screen, Seventh pass)
//   0x08AB943C       per-category blocks stride 0x206: u16 ids[256] at +0, count u16 at
//                    +0x200, cursor u16 at +0x202, top u16 at +0x204
//
// ⛔ The character-select anchor LINGERS with phase 2 on every screen visited after Team
// Edit (measured on Stage Select, the main menu and Profile Card), so phase 2 is gated in
// CharSelRead on the Team Edit module's own byte above. Without it the reader spoke
// "Team Edit" over the main menu.
//
// Profile Card's children run on the engine menu S with count = 0, so they have their own
// state:
//   menuId 9  Shop. *0x089ED8E0 -> 0x5064-byte state: tab at +0x503C (0..4), money at
//             +0x5048; per-tab block stride 0x100C: cursor at +0, count at +0x1008, items
//             at +8 stride 16 = { u32 item_id, u32 price, u32 ?, f32 alpha }.
//   menuId 11 Battle Data. Tab at 0x08AB7D44 (0..3). Tab 0 Game Info: play-time seconds
//             at 0x08B1D8F8, power level 0x08B1DFF8, max power 0x08B1DFFC, success ratio
//             FUN_0011e45c (read from its live counters/tables), current title id at
//             0x08B1DFE4 -> menu container string table. Tab 1 Another Road: u16 battles,
//             victories, consecutive wins, max consecutive at 0x08B1E000..0x08B1E006.
//             Tab 2 Network Battle: u16 battles/victories at 0x08B1DB5A/5C. Tab 3
//             Challenge: cleared count 0x08AB7D48, time (frames) 0x08B22FA0, hits
//             0x08B22FA4, damage 0x08B22FA6 (FUN_000dbd68).
//   menuId 12 Battle Log. *0x08AB7D4C -> { i32 selected, i32 top }; 20 records at
//             0x08B1E010 stride 0x1E0: ASCII name at +0x10 ("NO DATA" when empty), power
//             level u32 at +0x1C8, wins u16 at +0x1D8, losses u16 at +0x1DA (offsets from
//             FUN_000dc9e4). Live-verified in the emulator with a RAM-planted record: a
//             record whose first four u32 are all zero draws the name with dashes for
//             every stat; any nonzero word makes the stats draw.
//   menuId 13 Friend List. *0x08AB8024 -> { i32 selected, i32 top }; 20 records at
//             0x08B20590 stride 0x1E0, name at +0x10, power level u32 at +0x1C8 drawn in
//             the detail panel (live-verified with a RAM-planted card).
//   menuId 10 Profile Card editor. Module pointer at 0x08B44ED8, stage at +0x04; stage 1
//             is the icon-tab menu (tab 0x089BD8C8, option 0x089BD8CC) whose labels were
//             read on screen; stage 2 is Arrange Stamp (list block pointer 0x08AB7670);
//             stage 3 Erase Stamp (selected record 0x08AB75A8); stage 4 Edit Stamp
//             (mode 0x08AB75B0, placed record 0x08AB75B4); stage 5 Change Sheet (list
//             pointer 0x08AB75A4); stage 6 Background Color (0x08AB7594); stage 7 Edit
//             Comments (PSP on-screen keyboard, widget 0x08ABCBBC). Stage 8 is Arrange Title
//             ("Select Title" screen; the row stage ids live at 0x08AB7214 + tab*0xC0 +
//             opt*0x24: tab0 2/3/4, tab1 5/6/-1, tab2 7/8/-1, tabs 3-4 all -1 — the stage
//             word never exceeds 8; Save/Load/Initialize and Delete Title run confirm
//             dialogs over stage 1). Stages above 8 are refused; they never occur.
//   menuId 9  Shop's Booster Shop is separate: album category 3 + [BOOSTER SHOP] state at
//             0x08AB8C64 (3 blocks stride 0x208, tab +0x61C, money +0x620), live-verified Seventh pass
//             from album category 3; decomp FUN_000fbcd4/000fc050/000fd120.

constexpr uint32_t TE_MODULE_LIVE    = 0x08AB9E00u;
constexpr uint32_t TE_CUSTOMIZE_ON   = 0x08AB9E01u;
constexpr uint32_t TE_ROW_FLAG       = 0x08AB9E03u;
constexpr uint32_t TE_UNLOCK_MASK    = 0x08ABA2F8u;
constexpr uint32_t TE_SAVED_SLOTS    = 0x08B22B10u;
constexpr uint32_t TE_SAVED_CHAR_LEN = 0x12u;
constexpr uint32_t ALBUM_ACTIVE      = 0x08AB9439u;
constexpr uint32_t ALBUM_CATEGORY    = 0x08AB943Au;
constexpr uint32_t ALBUM_BLOCKS      = 0x08AB943Cu;
constexpr uint32_t ALBUM_STRIDE      = 0x206u;
constexpr uint32_t CUST_CURSOR_COL   = 0x08AB9F68u;
constexpr uint32_t CUST_CURSOR_ROW   = 0x08AB9F6Cu;
constexpr uint32_t CUST_SLOTS        = 0x08AB9B2Cu;
constexpr uint32_t CUST_SLOT_STRIDE  = 0x4Cu;
constexpr uint32_t BOOSTER_DEFS_PTR  = 0x08AB9B24u;

constexpr uint32_t PC_SHOP_PTR          = 0x089ED8E0u;
constexpr uint32_t PC_SHOP_TAB          = 0x503Cu;
constexpr uint32_t PC_SHOP_MONEY        = 0x5048u;
constexpr uint32_t PC_SHOP_BLOCK_STRIDE = 0x100Cu;
constexpr uint32_t PC_SHOP_COUNT        = 0x1008u;
constexpr uint32_t PC_BD_TAB            = 0x08AB7D44u;
constexpr uint32_t PC_PLAY_TIME         = 0x08B1D8F8u;
constexpr uint32_t PC_POWER_LEVEL       = 0x08B1DFF8u;
constexpr uint32_t PC_MAX_POWER         = 0x08B1DFFCu;
constexpr uint32_t PC_AR_STATS          = 0x08B1E000u;
constexpr uint32_t PC_LOG_PTR           = 0x08AB7D4Cu;
constexpr uint32_t PC_LOG_RECORDS       = 0x08B1E010u;
constexpr uint32_t PC_FRIEND_PTR        = 0x08AB8024u;
constexpr uint32_t PC_FRIEND_RECORDS    = 0x08B20590u;
constexpr uint32_t PC_REC_STRIDE        = 0x1E0u;
constexpr int      PC_RECORD_ROWS       = 20;
// Battle Data fields (decompile FUN_000db368 / FUN_000daec4 / FUN_000dbd68 / FUN_0011e45c;
// all read live in PPSSPP, see docs/research/dbzar-menus-adapter.md "Sixth pass").
constexpr uint32_t PC_BD_RATIO_A        = 0x08B1DBB4u;  // FUN_0011e45c counters
constexpr uint32_t PC_BD_RATIO_B        = 0x08B1DBB8u;
constexpr uint32_t PC_BD_NET_STATS      = 0x08B1DB5Au;  // u16 battles, +2 victories
constexpr uint32_t PC_BD_RATIO_MODE_PTR = 0x08B44F18u;  // -> 5 mode tables (base+0x10 entries)
constexpr uint32_t PC_BD_RATIO_BITS     = 0x08B1DBE4u;  // 4 modes x 0x40, 2 bits per game
constexpr uint32_t PC_BD_RATIO_WEIGHTS  = 0x08A12B08u;  // 7 s8 weights (2,4,6,5,10,6,5 live)
constexpr uint32_t PC_BD_TITLE_ID       = 0x08B1DFE4u;  // current title id (0 = none)
constexpr uint32_t PC_MENU_CONTAINER    = 0x08B44EDCu;  // -> menu container (text tables)
constexpr uint32_t PC_BD_CH_COUNT       = 0x08AB7D48u;  // challenges cleared
constexpr uint32_t PC_BD_CH_TIME        = 0x08B22FA0u;  // frames at 60 fps
constexpr uint32_t PC_BD_CH_HITS        = 0x08B22FA4u;
constexpr uint32_t PC_BD_CH_DMG         = 0x08B22FA6u;

// Profile Card editor (menuId 10), module state at the pointer in 0x08B44ED8:
//   module+0x04 = stage (1 = tab menu, 5 = Change Sheet, 6 = Background Color, ...)
//   0x089BD8C8 = selected icon tab 0..4, 0x089BD8CC = selected option in that tab
//   0x08AB71D0 + tab*0xC0: option count at +0xBC (3,2,3,3,0 live)
//   0x08AB75A4 -> Change Sheet list {i32 selected, ..., entries at +8 stride 8, count +0x808}
//   0x08AB7594: i32 channel 0..2, then R,G,B as i32 at +4/+8/+12
constexpr uint32_t EDIT_MODULE_PTR      = 0x08B44ED8u;
constexpr uint32_t EDIT_STAGE_OFF       = 0x04u;
constexpr uint32_t EDIT_TAB             = 0x089BD8C8u;
constexpr uint32_t EDIT_OPT             = 0x089BD8CCu;
constexpr uint32_t EDIT_TAB_TABLE       = 0x08AB71D0u;
constexpr uint32_t EDIT_TAB_STRIDE      = 0xC0u;
constexpr uint32_t EDIT_TAB_COUNT_OFF   = 0xBCu;
constexpr uint32_t EDIT_SHEET_PTR       = 0x08AB75A4u;
constexpr uint32_t EDIT_SHEET_COUNT     = 0x808u;
constexpr uint32_t EDIT_COLOR_STATE     = 0x08AB7594u;
// Profile Card editor sub-screens live-verified in the EIGHTH pass (see
// docs/research/dbzar-menus-adapter.md, "Eighth pass"). Relocated statics are static + 0x08A83B50.
//   Stage 2 Arrange Stamp: block pointer at 0x08AB7670 (static 0x33b20), 0x1834 bytes:
//     +0x1824 i32 category cursor 0..2 (S, M, L); +0x1828/+0x182c counters; +0x1830 preview.
//     per category at cat*0x80c: +0 i32 selected, +4 i32 top, +8 entries stride 8
//     { u32 stamp number, f32 alpha }, +0x808 i32 count.
//     Max stamps per category (rodata 0x089BD820, static 0x1b9820 + 0x08804000): 8, 5, 3
//     (the screen's own "Remaining N Stamps" = max - placed, FUN_000c6804/FUN_000c6818).
//   Placed stamps: the table pointer is the module field at +0x500; cat 0 has 8 slots at
//     +0x08, cat 1 has 5 at +0x68, cat 2 has 3 at +0xa4, stride 0xC; record
//     { i32 state (nonzero = occupied), ptr stamp_obj, ptr slot_info }. Placing from
//     stage 2 fills the LAST free slot (FUN_000c6894).
//   Stage 3 Erase Stamp: selected placed RECORD pointer at 0x08AB75A8 (static 0x33a58);
//     slot_info (record + 8): +0xc category, +0xd stamp number.
//   Stage 4 Edit Stamp: 0x08AB75AC (static 0x33a5c) 1 = placing a new stamp / 0 = editing
//     an existing one; 0x08AB75B0 (static 0x33a60) edit MODE 0..5 (left/right on the mode
//     select screen; the screen's own banner texts read live: 0 Move, 1 Rotate, 2 Scale,
//     3 Label order, 4 Transparency, 5 Invert); 0x08AB75B4 (static 0x33a64) placed record.
//     slot_info: +0 s16 x, +2 s16 y, +4 u32 (transparency = byte +7), +8 s16 rotation
//     0..359, +0xb s8 scale, +0xe byte invert flags (bit 0 horizontal, bit 4 vertical).
//   Stage 7 Edit Comments: the PSP on-screen keyboard, opened over "Edit Card Comments.";
//     widget pointer 0x08ABCBBC (static 0x3906c), state words 0x08ABCBC0.., text UTF-16 at
//     widget + 0x74.
constexpr uint32_t EDIT_STAMP_BLOCK_VAR = 0x08AB7670u;
constexpr uint32_t EDIT_STAMP_BLOCK_LEN = 0x1834u;
constexpr uint32_t EDIT_STAMP_CAT_OFF   = 0x1824u;
constexpr uint32_t EDIT_STAMP_CAT_STRIDE= 0x80Cu;
constexpr uint32_t EDIT_STAMP_SEL       = 0x00u;
constexpr uint32_t EDIT_STAMP_TOP       = 0x04u;
constexpr uint32_t EDIT_STAMP_ENTRIES   = 0x08u;
constexpr uint32_t EDIT_STAMP_ENTRY_LEN = 8u;
constexpr uint32_t EDIT_STAMP_COUNT     = 0x808u;
constexpr uint32_t EDIT_ERASE_SEL_VAR   = 0x08AB75A8u;
constexpr uint32_t EDIT_PLACE_FLAG      = 0x08AB75ACu;
constexpr uint32_t EDIT_MODE_VAR        = 0x08AB75B0u;
constexpr uint32_t EDIT_RECORD_VAR      = 0x08AB75B4u;
constexpr uint32_t EDIT_COMMENT_VAR     = 0x08ABCBBCu;
constexpr uint32_t EDIT_COMMENT_STATE   = 0x08ABCBC0u;   // words: mode, arg, active, result
constexpr uint32_t EDIT_COMMENT_TEXT    = 0x74u;
constexpr uint32_t EDIT_COMMENT_MAXTEXT = 128u;
static const int kEditStampPlacedOff[3]   = { 0x08, 0x68, 0xA4 };
static const int kEditStampPlacedCount[3] = { 8, 5, 3 };
static const int kEditStampMaxStamps[3]   = { 8, 5, 3 };
static const char* const kEditStampCatShort[3] = { "S", "M", "L" };
static const char* const kEditStampModeName[6] = {
    "Move", "Rotate", "Scale", "Label order", "Transparency", "Invert"
};

// [BOOSTER SHOP] (FUN_000fbcd4): 0x35114 + relocated base 0x08A83B50 = 0x08AB8C64.
//   0x08AB8C64 byte  exit flag (1 = leaving back to the album)
//   +0x04           3 blocks stride 0x208: u16 ids[256] at +0 (999 = Unlock slot row),
//                   i32 count at +0x200, s16 cursor at +0x204, s16 top at +0x206
//   +0x61C i32 tab 0..2, +0x620 i32 money (zenie), +0x630 has-any-booster flag
constexpr uint32_t BSHOP_BASE           = 0x08AB8C64u;
constexpr uint32_t BSHOP_LIST0          = 0x04u;
constexpr uint32_t BSHOP_TAB_STRIDE     = 0x208u;
constexpr uint32_t BSHOP_COUNT          = 0x200u;
constexpr uint32_t BSHOP_CURSOR         = 0x204u;
constexpr uint32_t BSHOP_TOP            = 0x206u;
constexpr uint32_t BSHOP_TAB            = 0x61Cu;
constexpr uint32_t BSHOP_MONEY          = 0x620u;
// The appended 999 row is not a blank sentinel: the screen shows it as "Unlock slot",
// fixed at 5000 zenie (live-verified Seventh pass). Every other row is a booster whose
// price is points * 100.
constexpr int      BSHOP_UNLOCK_ID    = 999;
constexpr int      BSHOP_UNLOCK_PRICE = 5000;

static const char* const kBoosterStats[8] = {
    "Health", "Ki", "Defense", "Rush", "Smash", "Energy Blast", "Chasing ATK", "Special ATK"
};
static const char* const kAlbumCategories[4] = {
    "Normal Booster", "Power Up Booster", "Ultimate Booster", "Booster Shop"
};
static const char* const kShopTabs[5] = {
    "Stamp: S Size", "Stamp: L Size", "Title", "Stamp: M Size", "Sheet"
};
static const char* const kBattleDataTabs[4] = {
    "Game Info", "Another Road", "Network Battle", "Challenge"
};

static bool TeamEditModuleLive(void) { return R8(TE_MODULE_LIVE) == 1; }
static bool AlbumLive(void) { return R8(ALBUM_ACTIVE) != 0; }
static bool CustomizeLive(void) { return TeamEditModuleLive() && R8(TE_CUSTOMIZE_ON) != 0 && !AlbumLive(); }
static bool TeamEditLive(void) { return TeamEditModuleLive() && R8(TE_CUSTOMIZE_ON) == 0 && !AlbumLive(); }

/// Decode booster `id` from the live definition table into the game's own wording.
/// Returns false when the table pointer or id cannot be read, so callers fall back to the
/// album's own "NO.N" label (id + 1).
static bool BoosterDesc(int id, char* out, int cap)
{
    if (out) out[0] = 0;
    if (id < 0) return false;
    uint32_t p = R32(BOOSTER_DEFS_PTR);
    if (!InRam(p, 4)) return false;
    int cnt = (int) R16(p + 2);
    if (cnt <= 0 || cnt > 300 || id >= cnt) return false;
    uint32_t ea = p + 4u + (uint32_t) id * 4u;
    if (!InRam(ea, 4)) return false;
    uint32_t v = R32(ea);
    int cat = (int)((v >> 14) & 3u);
    int stat = (int)((v >> 11) & 7u);
    int val = (int)(v & 0x7FFu);
    const char* pts = (val == 1) ? "point" : "points";
    if (cat == 0) {
        if (stat < 0 || stat > 7) return false;
        if (out) snprintf(out, cap, "%s up, %d %s", kBoosterStats[stat], val, pts);
        return true;
    }
    if (cat == 1) { if (out) snprintf(out, cap, "Power Up Booster, %d %s", val, pts); return true; }
    if (cat == 2) { if (out) snprintf(out, cap, "Ultimate Booster, %d %s", val, pts); return true; }
    return false;
}

static void BoosterLabel(int id, char* out, int cap)
{
    if (!BoosterDesc(id, out, cap)) snprintf(out, cap, "Booster %d", id + 1);
}

static void SlotWords(bool locked, bool lockKnown, int id, char* out, int cap)
{
    if (lockKnown && locked) { snprintf(out, cap, "locked"); return; }
    if (id < 0) { snprintf(out, cap, lockKnown ? "empty" : "unknown"); return; }
    BoosterLabel(id, out, cap);
}

// ---- Team Edit (char-select anchor, phase 2, module live) ------------------
struct TeamSnap { int row; int charId; };
static bool TeamEditRead(TeamSnap* o)
{
    if (!TeamEditLive()) return false;
    if (!g_anchorCur) { int dummy = 0; MenuLocateFull(&dummy); }
    CharSnap c;
    if (!g_anchorCur || !CharSelRead(g_anchorCur, &c) || c.phase != 2) return false;
    o->row = (R8(TE_ROW_FLAG) != 0) ? 0 : 1;
    o->charId = c.id;
    return true;
}

static bool TeamSlotInfo(int charId, int s, bool* locked, bool* lockKnown, int* id)
{
    *locked = false; *lockKnown = false; *id = -1;
    if (charId < 0 || charId >= 24 || s < 0 || s > 8) return false;
    uint32_t mask = R32(TE_UNLOCK_MASK);
    *lockKnown = (mask & ~0x1FFu) == 0;
    *locked = *lockKnown ? (((mask >> (uint32_t) s) & 1u) != 0) : false;
    uint32_t a = TE_SAVED_SLOTS + (uint32_t) charId * TE_SAVED_CHAR_LEN + (uint32_t) s * 2u;
    if (!InRam(a, 2)) return false;
    uint16_t v = R16(a);
    *id = (v & 0x8000u) ? -1 : (int)(v & 0x1FFu);
    return true;
}

static void TeamEditSpeak(const TeamSnap& t, bool screenName, Priority prio, const char* key)
{
    char name[48], label[64], line[240];
    CharNameWord(t.charId, name, sizeof name);
    if (t.row == 0) snprintf(label, sizeof label, "%s", name);
    else snprintf(label, sizeof label, "OK");
    if (screenName)
        snprintf(line, sizeof line, "Team Edit. %s. Row %d of 2: %s.", name, t.row + 1, label);
    else
        snprintf(line, sizeof line, "Row %d of 2: %s.", t.row + 1, label);
    SayRaw(line, prio, "dbzar-menu", key);
}

static void TeamEditList(const TeamSnap& t)
{
    char line[240], w[100];
    int unlocked = 0, known = 0, present = 0;
    for (int s = 0; s < 9; s++) {
        bool lk = false, lkKnown = false; int id = -1;
        if (!TeamSlotInfo(t.charId, s, &lk, &lkKnown, &id)) continue;
        if (lkKnown) { known++; if (!lk) unlocked++; }
        if (id >= 0) present++;
    }
    SayRaw("Team Edit boosters.", Priority::High, "dbzar-menu", nullptr);
    const char* bs = (present == 1) ? "booster" : "boosters";
    if (known > 0) snprintf(line, sizeof line, "%d of 9 slots unlocked, %d %s set.", unlocked, present, bs);
    else           snprintf(line, sizeof line, "Lock state unknown, %d %s set.", present, bs);
    SayRaw(line, Priority::High, "dbzar-menu", nullptr);
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            bool lk = false, lkKnown = false; int id = -1;
            TeamSlotInfo(t.charId, row * 3 + col, &lk, &lkKnown, &id);
            SlotWords(lk, lkKnown, id, w, sizeof w);
            snprintf(line, sizeof line, "Row %d column %d: %s.", row + 1, col + 1, w);
            SayRaw(line, Priority::High, "dbzar-menu", nullptr);
        }
    }
}

// ---- Customize booster grid ------------------------------------------------
struct CustSnap { int col, row, id; bool locked, lockKnown; char words[100]; };
static bool CustRead(CustSnap* o)
{
    if (!CustomizeLive()) return false;
    int col = RI32(CUST_CURSOR_COL);
    int row = RI32(CUST_CURSOR_ROW);
    if (col < 0 || col > 2 || row < 0 || row > 2) return false;
    uint32_t sa = CUST_SLOTS + (uint32_t)(col * 3 + row) * CUST_SLOT_STRIDE;
    if (!InRam(sa, 4)) return false;
    int id = RI32(sa);
    uint32_t mask = R32(TE_UNLOCK_MASK);
    bool known = (mask & ~0x1FFu) == 0;
    o->col = col; o->row = row; o->id = id;
    o->lockKnown = known;
    o->locked = known ? (((mask >> (uint32_t)(row * 3 + col)) & 1u) != 0) : false;
    SlotWords(o->locked, known, id, o->words, sizeof o->words);
    return true;
}

static void CustSpeak(const CustSnap& c, bool screenName, Priority prio, const char* key)
{
    char line[220];
    if (screenName) snprintf(line, sizeof line, "Customize. Row %d, column %d: %s.", c.row + 1, c.col + 1, c.words);
    else            snprintf(line, sizeof line, "Row %d, column %d: %s.", c.row + 1, c.col + 1, c.words);
    SayRaw(line, prio, "dbzar-menu", key);
}

static void CustList(void)
{
    char line[220], w[100];
    SayRaw("Customize, 9 slots.", Priority::High, "dbzar-menu", nullptr);
    uint32_t mask = R32(TE_UNLOCK_MASK);
    bool known = (mask & ~0x1FFu) == 0;
    for (int col = 0; col < 3; col++) {
        for (int row = 0; row < 3; row++) {
            uint32_t sa = CUST_SLOTS + (uint32_t)(col * 3 + row) * CUST_SLOT_STRIDE;
            int id = InRam(sa, 4) ? RI32(sa) : -1;
            bool locked = known && (((mask >> (uint32_t)(row * 3 + col)) & 1u) != 0);
            SlotWords(locked, known, id, w, sizeof w);
            snprintf(line, sizeof line, "Row %d, column %d: %s.", row + 1, col + 1, w);
            SayRaw(line, Priority::High, "dbzar-menu", nullptr);
        }
    }
}

// ---- Booster Shop (the album's category-3 shop, FUN_000fbcd4) ---------------
/// Price is points * 100 zenie (FUN_000fd120's affordability test compares points*100
/// with the money word); the booster definition table supplies the points.
static bool BoosterPrice(int id, int* out)
{
    if (id < 0) return false;
    if (id == BSHOP_UNLOCK_ID) { *out = BSHOP_UNLOCK_PRICE; return true; }
    uint32_t p = R32(BOOSTER_DEFS_PTR);
    if (!InRam(p, 4)) return false;
    int cnt = (int) R16(p + 2);
    if (cnt <= 0 || cnt > 300 || id >= cnt) return false;
    uint32_t ea = p + 4u + (uint32_t) id * 4u;
    if (!InRam(ea, 4)) return false;
    int pts = (int)(R32(ea) & 0x7FFu);
    if (pts <= 0) return false;
    *out = pts * 100;
    return true;
}

struct BShopSnap { int tab, cursor, count, id, price, money; bool hasItem, priceKnown; char words[100]; };
static bool BShopRead(BShopSnap* o)
{
    if (!AlbumLive() || (int)(int16_t) R16(ALBUM_CATEGORY) != 3) return false;
    uint32_t b = BSHOP_BASE;
    if (!InRam(b, 0x634)) return false;
    if (R8(b) != 0) return false;                  // exit flag set: back on the album
    int tab = RI32(b + BSHOP_TAB);
    if (tab < 0 || tab > 2) return false;
    uint32_t blk = b + BSHOP_LIST0 + (uint32_t) tab * BSHOP_TAB_STRIDE;
    if (!InRam(blk, 0x208)) return false;
    int cnt = RI32(blk + BSHOP_COUNT);
    if (cnt < 1 || cnt > 257) return false;        // FUN_000fc050 always adds a 999 row
    int cur = (int)(int16_t) R16(blk + BSHOP_CURSOR);
    if (cur < 0 || cur >= cnt) return false;
    int id = (int)(int16_t) R16(blk + (uint32_t) cur * 2u);
    o->tab = tab; o->cursor = cur; o->count = cnt; o->id = id; o->money = RI32(b + BSHOP_MONEY);
    o->hasItem = (id >= 0);                        // 999 is the buyable "Unlock slot" row
    o->price = 0; o->priceKnown = false; o->words[0] = 0;
    if (o->hasItem) {
        if (id == BSHOP_UNLOCK_ID) snprintf(o->words, sizeof o->words, "Unlock slot");
        else BoosterLabel(id, o->words, sizeof o->words);
        o->priceKnown = BoosterPrice(id, &o->price);
    }
    return true;
}

// ---- Booster Album ---------------------------------------------------------
struct AlbumSnap { int cat, count, cursor, id; bool hasList; bool shop; BShopSnap bs; char words[100]; };
static bool AlbumRead(AlbumSnap* o)
{
    if (!AlbumLive()) return false;
    int cat = (int)(int16_t) R16(ALBUM_CATEGORY);
    if (cat < 0 || cat > 3) return false;
    o->cat = cat; o->count = 0; o->cursor = 0; o->id = -1; o->hasList = false;
    o->shop = false; o->words[0] = 0;
    if (cat == 3) {
        BShopSnap s;
        if (BShopRead(&s)) {
            o->shop = true; o->bs = s;
            o->count = s.count; o->cursor = s.cursor; o->id = s.id; o->hasList = true;
        }
        return true;                             // album tab 3 with the shop not open
    }
    uint32_t b = ALBUM_BLOCKS + (uint32_t) cat * ALBUM_STRIDE;
    if (!InRam(b, 0x206)) return false;
    int cnt = (int)(int16_t) R16(b + 0x200);
    int cur = (int)(int16_t) R16(b + 0x202);
    if (cnt < 0 || cnt > 256) return false;
    o->count = cnt;
    if (cnt == 0) return true;
    if (cur < 0 || cur >= cnt) return false;
    o->cursor = cur;
    o->id = (int)(int16_t) R16(b + (uint32_t) cur * 2u);
    BoosterLabel(o->id, o->words, sizeof o->words);
    o->hasList = true;
    return true;
}

static void AlbumSpeak(const AlbumSnap& a, bool screenName, Priority prio, const char* key)
{
    char line[300];
    const char* pre = screenName ? "Booster Album. " : "";
    if (a.shop) {
        const BShopSnap& s = a.bs;
        if (!s.hasItem) {
            snprintf(line, sizeof line, "%sBooster Shop. Category %d of 3, row %d of %d: empty.",
                     pre, s.tab + 1, s.cursor + 1, s.count);
        } else {
            char item[140];
            if (s.id == BSHOP_UNLOCK_ID) snprintf(item, sizeof item, "%s", s.words);
            else                          snprintf(item, sizeof item, "NO.%d, %s", s.id + 1, s.words);
            if (screenName) {
                if (s.priceKnown)
                    snprintf(line, sizeof line, "Booster Album. Booster Shop. Category %d of 3, item %d of %d: %s, %d zenie. You have %d zenie.",
                             s.tab + 1, s.cursor + 1, s.count, item, s.price, s.money);
                else
                    snprintf(line, sizeof line, "Booster Album. Booster Shop. Category %d of 3, item %d of %d: %s. You have %d zenie.",
                             s.tab + 1, s.cursor + 1, s.count, item, s.money);
            } else {
                if (s.priceKnown)
                    snprintf(line, sizeof line, "Booster Shop. Category %d of 3, item %d of %d: %s, %d zenie.",
                             s.tab + 1, s.cursor + 1, s.count, item, s.price);
                else
                    snprintf(line, sizeof line, "Booster Shop. Category %d of 3, item %d of %d: %s.",
                             s.tab + 1, s.cursor + 1, s.count, item);
            }
        }
        SayRaw(line, prio, "dbzar-menu", key);
        return;
    }
    if (a.cat == 3) {
        snprintf(line, sizeof line, "%sBooster Shop. Not tracked yet.", pre);
        SayRaw(line, prio, "dbzar-menu", key);
        return;
    }
    if (!a.hasList) {
        snprintf(line, sizeof line, "%s%s. No boosters.", pre, kAlbumCategories[a.cat]);
        SayRaw(line, prio, "dbzar-menu", key);
        return;
    }
    if (screenName)
        snprintf(line, sizeof line, "Booster Album. %s, item %d of %d: NO.%d, %s.",
                 kAlbumCategories[a.cat], a.cursor + 1, a.count, a.id + 1, a.words);
    else
        snprintf(line, sizeof line, "Item %d of %d: NO.%d, %s.",
                 a.cursor + 1, a.count, a.id + 1, a.words);
    SayRaw(line, prio, "dbzar-menu", key);
}

static void AlbumList(const AlbumSnap& a)
{
    char line[300], w[100];
    if (a.shop) {
        const BShopSnap& s = a.bs;
        snprintf(line, sizeof line, "Booster Shop, category %d of 3, %d rows. You have %d zenie.",
                 s.tab + 1, s.count, s.money);
        SayRaw(line, Priority::High, "dbzar-menu", nullptr);
        uint32_t blk = BSHOP_BASE + BSHOP_LIST0 + (uint32_t) s.tab * BSHOP_TAB_STRIDE;
        for (int i = 0; i < s.count && i < 257; i++) {
            int id = (int)(int16_t) R16(blk + (uint32_t) i * 2u);
            if (id < 0) continue;
            if (id == BSHOP_UNLOCK_ID) {
                snprintf(line, sizeof line, "Unlock slot: %d zenie.", BSHOP_UNLOCK_PRICE);
                SayRaw(line, Priority::High, "dbzar-menu", nullptr);
                continue;
            }
            BoosterLabel(id, w, sizeof w);
            int price = 0;
            if (BoosterPrice(id, &price))
                snprintf(line, sizeof line, "NO.%d: %s, %d zenie.", id + 1, w, price);
            else
                snprintf(line, sizeof line, "NO.%d: %s.", id + 1, w);
            SayRaw(line, Priority::High, "dbzar-menu", nullptr);
        }
        return;
    }
    if (a.cat == 3) { SayRaw("Booster Shop. Not tracked yet.", Priority::High, "dbzar-menu", nullptr); return; }
    uint32_t b = ALBUM_BLOCKS + (uint32_t) a.cat * ALBUM_STRIDE;
    if (a.count <= 0) {
        snprintf(line, sizeof line, "%s. No boosters.", kAlbumCategories[a.cat]);
        SayRaw(line, Priority::High, "dbzar-menu", nullptr);
        return;
    }
    snprintf(line, sizeof line, "%s, %d booster%s.", kAlbumCategories[a.cat], a.count, a.count == 1 ? "" : "s");
    SayRaw(line, Priority::High, "dbzar-menu", nullptr);
    for (int i = 0; i < a.count && i < 256; i++) {
        int id = (int)(int16_t) R16(b + (uint32_t) i * 2u);
        BoosterLabel(id, w, sizeof w);
        snprintf(line, sizeof line, "NO.%d: %s.", id + 1, w);
        SayRaw(line, Priority::High, "dbzar-menu", nullptr);
    }
}

// ---- Profile Card editor (menuId 10) ---------------------------------------
// The editor's icon tabs and their options are sprite/icon text confirmed on screen;
// the cursor is the editor's own tab/option pair. Sub-screens: Change Sheet list and
// Background Color picker are read directly; the stamp and text sub-screens keep the
// scoped refusal.
static const char* const kEditTabNames[5] = {
    "Stamps", "Card Layout", "Comments", "Save/Load", "Exit"
};
static const char* const kEditStamps[3] = { "Arrange Stamp", "Erase Stamp", "Edit Stamp" };
static const char* const kEditLayout[2] = { "Change Sheet", "Background Color" };
static const char* const kEditComments[3] = { "Edit Comments", "Arrange Title", "Delete Title" };
static const char* const kEditSaveLoad[3] = { "Save", "Load", "Initialize" };
static const int kEditOptionCounts[5] = { 3, 2, 3, 3, 0 };
static const char* const* EditOptionList(int tab)
{
    switch (tab) {
        case 0: return kEditStamps;
        case 1: return kEditLayout;
        case 2: return kEditComments;
        case 3: return kEditSaveLoad;
        default: return nullptr;
    }
}
static const char* EditStageName(int stage)
{
    switch (stage) {
        case 2: return "Arrange Stamp";
        case 3: return "Erase Stamp";
        case 4: return "Edit Stamp";
        case 7: return "Edit Comments";
        case 8: return "Arrange Title";
        default: return nullptr;
    }
}

struct EditSnap {
    int stage;
    bool menuReady; int tab, opt, optCount;
    bool sheetReady; int sheetSel, sheetCount;
    bool colorReady; int colorCh, colorR, colorG, colorB;
    // Stage 2 Arrange Stamp
    bool stampReady; int stampCat, stampSel, stampTop, stampCount, stampId, stampRemaining;
    // Stage 3 Erase Stamp
    bool eraseReady; int eraseIndex, eraseTotal, eraseCat, eraseStamp;
    // Stage 4 Edit Stamp
    bool modeReady; int editMode, placeNew, editCat, editStamp;
    int editX, editY, editRot, editScale, editAlpha, editFlags;
    // Stage 7 Edit Comments
    bool commentReady; int commentState; bool commentHasText; char comment[96];
};
static bool EditRead(EditSnap* o)
{
    o->stage = 0; o->menuReady = false; o->tab = -1; o->opt = -1; o->optCount = 0;
    o->sheetReady = false; o->sheetSel = 0; o->sheetCount = 0;
    o->colorReady = false; o->colorCh = o->colorR = o->colorG = o->colorB = 0;
    o->stampReady = false; o->stampCat = 0; o->stampSel = o->stampTop = o->stampCount = 0; o->stampId = -1; o->stampRemaining = 0;
    o->eraseReady = false; o->eraseIndex = o->eraseTotal = 0; o->eraseCat = -1; o->eraseStamp = -1;
    o->modeReady = false; o->editMode = 0; o->placeNew = 0; o->editCat = -1; o->editStamp = -1;
    o->editX = o->editY = o->editRot = o->editScale = o->editAlpha = o->editFlags = 0;
    o->commentReady = false; o->commentState = 0; o->commentHasText = false; o->comment[0] = 0;
    uint32_t m = R32(EDIT_MODULE_PTR);
    if (!InRam(m, 8)) return false;
    int stage = RI32(m + EDIT_STAGE_OFF);
    // The stage table at 0x089BD830 has only 9 records (indices 0..8) and the menu's own
    // per-row stage ids (0x08AB7214 + tab*0xC0 + opt*0x24) hold 2..8 or -1; the tab-3
    // Save/Load/Initialize rows and Delete Title run confirm dialogs at stage 1, so 1..8 is
    // the whole stage range. Live: 8 is the Arrange Title / Select Title screen.
    if (stage < 1 || stage > 8) return false;
    o->stage = stage;
    if (stage == 1) {
        int tab = (int) R8(EDIT_TAB);
        int opt = (int) R8(EDIT_OPT);
        if (tab < 0 || tab > 4) return false;
        int cnt = kEditOptionCounts[tab];
        if (cnt > 0 && (opt < 0 || opt >= cnt)) return false;
        if (cnt == 0) opt = 0;
        o->tab = tab; o->opt = opt; o->optCount = cnt; o->menuReady = true;
        return true;
    }
    if (stage == 2) {
        uint32_t blk = R32(EDIT_STAMP_BLOCK_VAR);
        if (!InRam(blk, EDIT_STAMP_BLOCK_LEN)) return false;
        int cat = RI32(blk + EDIT_STAMP_CAT_OFF);
        if (cat < 0 || cat > 2) return false;
        uint32_t cb = blk + (uint32_t) cat * EDIT_STAMP_CAT_STRIDE;
        int sel = RI32(cb + EDIT_STAMP_SEL), top = RI32(cb + EDIT_STAMP_TOP);
        int cnt = RI32(cb + EDIT_STAMP_COUNT);
        if (cnt < 0 || cnt > 256) return false;
        if (cnt > 0 && (sel < 0 || sel >= cnt)) return false;
        if (cnt == 0) sel = 0;
        if (top < 0 || top > cnt) top = 0;
        int id = cnt > 0 ? (int) R32(cb + EDIT_STAMP_ENTRIES + (uint32_t) sel * EDIT_STAMP_ENTRY_LEN) : -1;
        if (id < 0 || id > 0xFFFF) id = -1;
        // "Remaining" = the category's max (8/5/3) minus its occupied placed slots.
        int used = 0;
        uint32_t lists = R32(m + 0x500);
        if (InRam(lists, 0xE0)) {
            for (int i = 0; i < kEditStampPlacedCount[cat]; i++)
                if (R32(lists + (uint32_t)(kEditStampPlacedOff[cat] + i * 0xC)) != 0) used++;
        }
        int rem = kEditStampMaxStamps[cat] - used;
        if (rem < 0) rem = 0;
        o->stampReady = true; o->stampCat = cat; o->stampSel = sel; o->stampTop = top;
        o->stampCount = cnt; o->stampId = id; o->stampRemaining = rem;
        return true;
    }
    if (stage == 3) {
        uint32_t lists = R32(m + 0x500);
        uint32_t selRec = R32(EDIT_ERASE_SEL_VAR);
        int idx = -1, total = 0;
        if (InRam(lists, 0xE0)) {
            for (int c = 0; c < 3; c++) {
                for (int i = 0; i < kEditStampPlacedCount[c]; i++) {
                    uint32_t rec = lists + (uint32_t)(kEditStampPlacedOff[c] + i * 0xC);
                    if (R32(rec) == 0) continue;
                    if (rec == selRec) idx = total;
                    total++;
                }
            }
        }
        o->eraseReady = true; o->eraseTotal = total;
        if (idx < 0 || total <= 0) { o->eraseIndex = 0; o->eraseCat = -1; o->eraseStamp = -1; return true; }
        uint32_t info = R32(selRec + 8);
        if (!InRam(info, 0x10)) return false;
        int scat = (int)(int8_t) R8(info + 0xC);
        int sidx = (int) R8(info + 0xD);
        if (scat < 0 || scat > 2) return false;
        o->eraseIndex = idx; o->eraseCat = scat; o->eraseStamp = sidx;
        return true;
    }
    if (stage == 4) {
        int mode = RI32(EDIT_MODE_VAR);
        if (mode < 0 || mode > 5) return false;
        int placeNew = RI32(EDIT_PLACE_FLAG) ? 1 : 0;
        uint32_t rec = R32(EDIT_RECORD_VAR);
        if (!InRam(rec, 0x10)) return false;
        uint32_t info = R32(rec + 8);
        if (!InRam(info, 0x10)) return false;
        int cat = (int)(int8_t) R8(info + 0xC);
        int sidx = (int) R8(info + 0xD);
        if (cat < 0 || cat > 2) return false;
        int x = (int16_t) R16(info + 0), y = (int16_t) R16(info + 2);
        int alpha = (int) R8(info + 7);
        int rot = (int16_t) R16(info + 8);
        int scale = (int)(int8_t) R8(info + 0xB);
        int flags = (int) R8(info + 0xE);
        if (x < -0x400 || x > 0x400 || y < -0x400 || y > 0x400) return false;
        if (rot < -360 || rot > 360) return false;
        o->modeReady = true; o->editMode = mode; o->placeNew = placeNew;
        o->editCat = cat; o->editStamp = sidx;
        o->editX = x; o->editY = y; o->editRot = rot; o->editScale = scale;
        o->editAlpha = alpha; o->editFlags = flags;
        return true;
    }
    if (stage == 5) {
        uint32_t p = R32(EDIT_SHEET_PTR);
        if (!InRam(p, EDIT_SHEET_COUNT + 4u)) return false;
        int sel = RI32(p), cnt = RI32(p + EDIT_SHEET_COUNT);
        if (cnt < 0 || cnt > 256) return false;
        if (cnt > 0 && (sel < 0 || sel >= cnt)) return false;
        if (cnt == 0) sel = 0;
        o->sheetReady = true; o->sheetSel = sel; o->sheetCount = cnt;
        return true;
    }
    if (stage == 6) {
        if (!InRam(EDIT_COLOR_STATE, 16)) return false;
        int ch = RI32(EDIT_COLOR_STATE);
        int r = RI32(EDIT_COLOR_STATE + 4), g = RI32(EDIT_COLOR_STATE + 8), b = RI32(EDIT_COLOR_STATE + 12);
        if (ch < 0 || ch > 2 || r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255) return false;
        o->colorReady = true; o->colorCh = ch; o->colorR = r; o->colorG = g; o->colorB = b;
        return true;
    }
    if (stage == 7) {
        uint32_t w = R32(EDIT_COMMENT_VAR);
        if (!InRam(w, 0x474)) return false;
        int state = RI32(EDIT_COMMENT_STATE + 8);
        if (state < 0 || state > 3) return false;
        int out = 0;
        for (uint32_t k = 0; k < EDIT_COMMENT_MAXTEXT && out < (int) sizeof(o->comment) - 1; k++) {
            uint16_t ch = R16(w + EDIT_COMMENT_TEXT + k * 2u);
            if (ch == 0) break;
            if (ch < 0x20 || ch > 0x7E) ch = ' ';
            o->comment[out++] = (char) ch;
        }
        while (out > 0 && o->comment[out - 1] == ' ') out--;
        o->comment[out] = 0;
        o->commentReady = true; o->commentState = state; o->commentHasText = (out > 0);
        return true;
    }
    return true;
}

static const char* EditChannelName(int ch)
{
    return ch == 0 ? "red" : (ch == 1 ? "green" : "blue");
}
static const char* EditInvertWords(int flags)
{
    bool h = (flags & 0x01) != 0, v = (flags & 0x10) != 0;
    if (h && v) return "horizontal and vertical";
    if (h) return "horizontal";
    if (v) return "vertical";
    return "none";
}

static void EditSpeak(const EditSnap& e, bool screenName, Priority prio, const char* key)
{
    char line[300];
    if (e.stage == 1 && e.menuReady) {
        const char* tab = kEditTabNames[e.tab];
        if (e.optCount <= 0) {
            if (screenName) snprintf(line, sizeof line, "Profile Card editor. %s, tab %d of 5.", tab, e.tab + 1);
            else            snprintf(line, sizeof line, "Tab %d of 5: %s.", e.tab + 1, tab);
        } else {
            const char* opt = EditOptionList(e.tab)[e.opt];
            if (screenName) snprintf(line, sizeof line, "Profile Card editor. %s, row %d of %d: %s.", tab, e.opt + 1, e.optCount, opt);
            else            snprintf(line, sizeof line, "Row %d of %d: %s.", e.opt + 1, e.optCount, opt);
        }
    } else if (e.stage == 2 && e.stampReady) {
        const char* cat = kEditStampCatShort[e.stampCat];
        if (e.stampCount <= 0 || e.stampId < 0) {
            if (screenName) snprintf(line, sizeof line, "Profile Card editor. Arrange Stamp. Category %s, no stamps. Remaining %d stamps.", cat, e.stampRemaining);
            else            snprintf(line, sizeof line, "Category %s, no stamps. Remaining %d stamps.", cat, e.stampRemaining);
        } else if (screenName) {
            snprintf(line, sizeof line, "Profile Card editor. Arrange Stamp. Category %s, stamp %d of %d: NO.%d. Remaining %d stamps.",
                     cat, e.stampSel + 1, e.stampCount, e.stampId + 1, e.stampRemaining);
        } else {
            snprintf(line, sizeof line, "Category %s, stamp %d of %d: NO.%d. Remaining %d stamps.",
                     cat, e.stampSel + 1, e.stampCount, e.stampId + 1, e.stampRemaining);
        }
    } else if (e.stage == 3 && e.eraseReady) {
        if (e.eraseTotal <= 0) {
            snprintf(line, sizeof line, "%sErase Stamp. No stamps to erase.", screenName ? "Profile Card editor. " : "");
        } else if (e.eraseCat < 0) {
            snprintf(line, sizeof line, "%sErase Stamp. No stamp selected.", screenName ? "Profile Card editor. " : "");
        } else if (screenName) {
            snprintf(line, sizeof line, "Profile Card editor. Erase Stamp. Stamp %d of %d: category %s, stamp %d.",
                     e.eraseIndex + 1, e.eraseTotal, kEditStampCatShort[e.eraseCat], e.eraseStamp + 1);
        } else {
            snprintf(line, sizeof line, "Stamp %d of %d: category %s, stamp %d.",
                     e.eraseIndex + 1, e.eraseTotal, kEditStampCatShort[e.eraseCat], e.eraseStamp + 1);
        }
    } else if (e.stage == 4 && e.modeReady) {
        if (screenName)
            snprintf(line, sizeof line, "Profile Card editor. Edit Stamp%s. Mode: %s. Category %s, stamp %d. x %d, y %d, rotation %d, scale %d, transparency %d, invert %s.",
                     e.placeNew ? " (new stamp)" : "", kEditStampModeName[e.editMode],
                     kEditStampCatShort[e.editCat], e.editStamp + 1,
                     e.editX, e.editY, e.editRot, e.editScale, e.editAlpha, EditInvertWords(e.editFlags));
        else
            snprintf(line, sizeof line, "Mode: %s. x %d, y %d, rotation %d, scale %d, transparency %d, invert %s.",
                     kEditStampModeName[e.editMode], e.editX, e.editY, e.editRot, e.editScale, e.editAlpha, EditInvertWords(e.editFlags));
    } else if (e.stage == 5 && e.sheetReady) {
        if (e.sheetCount <= 0) {
            snprintf(line, sizeof line, "%sChange Sheet. No sheets.", screenName ? "Profile Card editor. " : "");
        } else if (screenName) {
            snprintf(line, sizeof line, "Profile Card editor. Change Sheet. Sheet %d of %d.", e.sheetSel + 1, e.sheetCount);
        } else {
            snprintf(line, sizeof line, "Change Sheet. Sheet %d of %d.", e.sheetSel + 1, e.sheetCount);
        }
    } else if (e.stage == 6 && e.colorReady) {
        if (screenName)
            snprintf(line, sizeof line, "Profile Card editor. Background Color. Red %d, green %d, blue %d. Editing %s.",
                     e.colorR, e.colorG, e.colorB, EditChannelName(e.colorCh));
        else
            snprintf(line, sizeof line, "Red %d, green %d, blue %d. Editing %s.",
                     e.colorR, e.colorG, e.colorB, EditChannelName(e.colorCh));
    } else if (e.stage == 7 && e.commentReady) {
        if (e.commentHasText)
            snprintf(line, sizeof line, "%sEdit Comments. On-screen keyboard. Text: %s",
                     screenName ? "Profile Card editor. " : "", e.comment);
        else
            snprintf(line, sizeof line, "%sEdit Comments. On-screen keyboard, empty.",
                     screenName ? "Profile Card editor. " : "");
    } else if (e.stage == 8) {
        if (screenName) snprintf(line, sizeof line, "Profile Card editor. Arrange Title. Select Title.");
        else            snprintf(line, sizeof line, "Arrange Title. Select Title.");
    } else {
        const char* st = EditStageName(e.stage);
        if (st && screenName) snprintf(line, sizeof line, "Profile Card editor. %s. Not tracked yet.", st);
        else if (st)          snprintf(line, sizeof line, "%s. Not tracked yet.", st);
        else                  snprintf(line, sizeof line, "Profile Card editor. Not tracked yet.");
    }
    SayRaw(line, prio, "dbzar-menu", key);
}

static void EditList(const EditSnap& e)
{
    char line[300];
    if (e.stage == 1 && e.menuReady) {
        SayRaw("Profile Card editor, 5 tabs.", Priority::High, "dbzar-menu", nullptr);
        for (int t = 0; t < 5; t++) {
            snprintf(line, sizeof line, "Tab %d of 5: %s.", t + 1, kEditTabNames[t]);
            SayRaw(line, Priority::High, "dbzar-menu", nullptr);
            int cnt = kEditOptionCounts[t];
            const char* const* opts = EditOptionList(t);
            for (int o = 0; o < cnt && opts; o++) {
                snprintf(line, sizeof line, "Row %d of %d: %s.", o + 1, cnt, opts[o]);
                SayRaw(line, Priority::High, "dbzar-menu", nullptr);
            }
        }
    } else if (e.stage == 2 && e.stampReady) {
        SayRaw("Arrange Stamp, 3 categories.", Priority::High, "dbzar-menu", nullptr);
        uint32_t blk = R32(EDIT_STAMP_BLOCK_VAR);
        for (int c = 0; c < 3; c++) {
            uint32_t cb = blk + (uint32_t) c * EDIT_STAMP_CAT_STRIDE;
            int cnt = InRam(cb, EDIT_STAMP_CAT_STRIDE) ? RI32(cb + EDIT_STAMP_COUNT) : 0;
            int sel = (c == e.stampCat && e.stampReady) ? e.stampSel : 0;
            int rem = kEditStampMaxStamps[c];
            uint32_t lists = R32(R32(EDIT_MODULE_PTR) + 0x500);
            if (InRam(lists, 0xE0)) {
                int used = 0;
                for (int i = 0; i < kEditStampPlacedCount[c]; i++)
                    if (R32(lists + (uint32_t)(kEditStampPlacedOff[c] + i * 0xC)) != 0) used++;
                rem = kEditStampMaxStamps[c] - used;
                if (rem < 0) rem = 0;
            }
            if (cnt <= 0)
                snprintf(line, sizeof line, "Category %s: no stamps, remaining %d.", kEditStampCatShort[c], rem);
            else
                snprintf(line, sizeof line, "Category %s: %d stamps, remaining %d, selected %d%s.",
                         kEditStampCatShort[c], cnt, rem, sel + 1, c == e.stampCat ? " of this category" : "");
            SayRaw(line, Priority::High, "dbzar-menu", nullptr);
        }
    } else if (e.stage == 3 && e.eraseReady) {
        if (e.eraseTotal <= 0)
            SayRaw("Erase Stamp. No stamps to erase.", Priority::High, "dbzar-menu", nullptr);
        else {
            snprintf(line, sizeof line, "Erase Stamp, %d stamp%s.", e.eraseTotal, e.eraseTotal == 1 ? "" : "s");
            SayRaw(line, Priority::High, "dbzar-menu", nullptr);
            uint32_t lists = R32(R32(EDIT_MODULE_PTR) + 0x500);
            if (InRam(lists, 0xE0)) {
                int n = 0;
                for (int c = 0; c < 3; c++) {
                    for (int i = 0; i < kEditStampPlacedCount[c]; i++) {
                        uint32_t rec = lists + (uint32_t)(kEditStampPlacedOff[c] + i * 0xC);
                        if (R32(rec) == 0) continue;
                        uint32_t info = R32(rec + 8);
                        int scat = InRam(info, 0x10) ? (int)(int8_t) R8(info + 0xC) : -1;
                        int sidx = InRam(info, 0x10) ? (int) R8(info + 0xD) : 0;
                        if (scat < 0 || scat > 2) scat = 0;
                        snprintf(line, sizeof line, "Stamp %d%s: category %s, stamp %d.",
                                 n + 1, n == e.eraseIndex ? ", selected" : "", kEditStampCatShort[scat], sidx + 1);
                        SayRaw(line, Priority::High, "dbzar-menu", nullptr);
                        n++;
                    }
                }
            }
        }
    } else if (e.stage == 4 && e.modeReady) {
        SayRaw("Edit Stamp, 6 modes.", Priority::High, "dbzar-menu", nullptr);
        for (int md = 0; md < 6; md++) {
            snprintf(line, sizeof line, "Mode %d%s: %s.", md + 1, md == e.editMode ? ", selected" : "", kEditStampModeName[md]);
            SayRaw(line, Priority::High, "dbzar-menu", nullptr);
        }
        EditSpeak(e, true, Priority::High, nullptr);
    } else if (e.stage == 5 && e.sheetReady) {
        snprintf(line, sizeof line, "Change Sheet, %d sheet%s.", e.sheetCount, e.sheetCount == 1 ? "" : "s");
        SayRaw(line, Priority::High, "dbzar-menu", nullptr);
        for (int i = 0; i < e.sheetCount && i < 32; i++) {
            snprintf(line, sizeof line, "Sheet %d%s.", i + 1, i == e.sheetSel ? ", selected" : "");
            SayRaw(line, Priority::High, "dbzar-menu", nullptr);
        }
    } else if (e.stage == 6 && e.colorReady) {
        snprintf(line, sizeof line, "Background Color. Red %d, green %d, blue %d. Editing %s.",
                 e.colorR, e.colorG, e.colorB, EditChannelName(e.colorCh));
        SayRaw(line, Priority::High, "dbzar-menu", nullptr);
    } else {
        EditSpeak(e, true, Priority::High, nullptr);
    }
}

// ---- Profile Card children state (declared here: the Team Edit frame watch clears it) --
static int g_annChildId = -1;
static int g_annChildA = -1, g_annChildB = -1, g_annChildC = -1, g_annChildD = -1;

// ---- Team Edit / Customize / Album frame watch + commands -----------------
static int g_annTbScreen = 0;   // 0 none, 1 Team Edit, 2 Customize, 3 Booster Album
static int g_annTbA = -1, g_annTbB = -1, g_annTbC = -1, g_annTbD = -1;

static void TeamBoostResetWatch(void)
{
    g_annTbScreen = 0; g_annTbA = g_annTbB = g_annTbC = g_annTbD = -1;
}

static int TeamBoostScreen(void)
{
    if (AlbumLive()) return 3;
    if (CustomizeLive()) return 2;
    if (TeamEditLive()) return 1;
    return 0;
}

static bool TeamBoostFrameWatch(void)
{
    int screen = TeamBoostScreen();
    if (screen == 0) { TeamBoostResetWatch(); return false; }
    g_annMenuId = -1; g_annCount = -1; g_annSel = -1;
    g_annChildId = -1;
    g_annCharLive = false; g_annChar = -2; g_annCharPhase = -1; g_annCharPlayer = -2;
    g_annStageLive = false;
    TeamSnap t; CustSnap c; AlbumSnap a;
    int A = -1, B = -1, C = -1, D = -1;
    bool ok = false;
    if (screen == 1) {
        if (TeamEditRead(&t)) { ok = true; A = t.row; B = t.charId; }
    } else if (screen == 2) {
        if (CustRead(&c)) { ok = true; A = c.row; B = c.col; C = c.id; D = (int)(R32(TE_UNLOCK_MASK) & 0x1FFu); }
    } else {
        if (AlbumRead(&a)) { ok = true; A = a.cat; B = a.cursor; C = a.count; D = a.id; }
    }
    if (!ok) { TeamBoostResetWatch(); return false; }
    if (g_annTbScreen != screen || A != g_annTbA || B != g_annTbB || C != g_annTbC || D != g_annTbD) {
        bool screenChanged = (g_annTbScreen != screen);
        // On Team Edit a different character is a whole new character's screen; on the
        // Booster Album a different category tab is a new list. Speak the screen name then.
        if (screen == 1 && g_annTbScreen == 1 && g_annTbB != B) screenChanged = true;
        if (screen == 3 && g_annTbScreen == 3 && g_annTbA != A) screenChanged = true;
        g_annTbScreen = screen; g_annTbA = A; g_annTbB = B; g_annTbC = C; g_annTbD = D;
        char key[48];
        snprintf(key, sizeof key, "tb%d:%d:%d:%d:%d", screen, A, B, C, D);
        if (screen == 1) TeamEditSpeak(t, screenChanged, Priority::Normal, screenChanged ? nullptr : key);
        else if (screen == 2) CustSpeak(c, screenChanged, Priority::Normal, screenChanged ? nullptr : key);
        else AlbumSpeak(a, screenChanged, Priority::Normal, screenChanged ? nullptr : key);
    }
    return true;
}

static bool TeamBoostCmd(Command cmd)
{
    if (FieldIsLive()) return false;
    int screen = TeamBoostScreen();
    if (screen == 0) return false;
    TeamSnap t; CustSnap c; AlbumSnap a;
    bool ok = false;
    if (screen == 1) ok = TeamEditRead(&t);
    else if (screen == 2) ok = CustRead(&c);
    else ok = AlbumRead(&a);
    g_annMenuId = -1; g_annCount = -1; g_annSel = -1;
    g_annChildId = -1;
    g_annCharLive = false; g_annChar = -2; g_annCharPhase = -1; g_annCharPlayer = -2;
    g_annStageLive = false;
    if (!ok) {
        switch (cmd) {
            case Command::WhereAmI: case Command::Status: case Command::PrevEnemy:
            case Command::NextUnactedAlly: case Command::MenuNext: case Command::MenuPrev:
            case Command::MenuLeft: case Command::MenuRight: case Command::NextEnemy: {
                char line[96];
                const char* scr = screen == 1 ? "Team Edit" : (screen == 2 ? "Customize" : "Booster Album");
                snprintf(line, sizeof line, "%s. Not tracked yet.", scr);
                SayRaw(line, Priority::High, "dbzar-menu", "tb-refuse");
                TeamBoostResetWatch();
                return true;
            }
            default: return false;
        }
    }
    int A = -1, B = -1, C = -1, D = -1;
    if (screen == 1) { A = t.row; B = t.charId; }
    else if (screen == 2) { A = c.row; B = c.col; C = c.id; D = (int)(R32(TE_UNLOCK_MASK) & 0x1FFu); }
    else { A = a.cat; B = a.cursor; C = a.count; D = a.id; }
    g_annTbScreen = screen; g_annTbA = A; g_annTbB = B; g_annTbC = C; g_annTbD = D;
    char key[48];
    snprintf(key, sizeof key, "tb%d:%d:%d:%d:%d", screen, A, B, C, D);
    switch (cmd) {
        case Command::WhereAmI: case Command::Status: case Command::PrevEnemy:
        case Command::NextUnactedAlly:
            if (screen == 1) TeamEditSpeak(t, true, Priority::High, key);
            else if (screen == 2) CustSpeak(c, true, Priority::High, key);
            else AlbumSpeak(a, true, Priority::High, key);
            return true;
        case Command::MenuNext: case Command::MenuPrev: case Command::MenuLeft: case Command::MenuRight:
            if (screen == 1) TeamEditSpeak(t, false, Priority::Normal, key);
            else if (screen == 2) CustSpeak(c, false, Priority::Normal, key);
            else AlbumSpeak(a, false, Priority::Normal, key);
            return true;
        case Command::NextEnemy:
            if (screen == 1) TeamEditList(t);
            else if (screen == 2) CustList();
            else AlbumList(a);
            return true;
        default:
            return false;
    }
}

// ---- Profile Card children (menuIds 9, 11, 12, 13) -------------------------
static bool MenuChildApplies(int id) { return id == 9 || id == 10 || id == 11 || id == 12 || id == 13; }
static void MenuChildResetWatch(void)
{
    g_annChildId = -1; g_annChildA = g_annChildB = g_annChildC = g_annChildD = -1;
}

struct ShopSnap { int tab, cursor, count, itemId, price, money; };
static bool ShopRead(ShopSnap* o)
{
    uint32_t p = R32(PC_SHOP_PTR);
    if (!InRam(p, 0x5064)) return false;
    int tab = RI32(p + PC_SHOP_TAB);
    if (tab < 0 || tab >= 5) return false;
    uint32_t b = p + (uint32_t) tab * PC_SHOP_BLOCK_STRIDE;
    if (!InRam(b, PC_SHOP_BLOCK_STRIDE)) return false;
    int count = RI32(b + PC_SHOP_COUNT);
    int cursor = RI32(b);
    if (count < 0 || count > 40) return false;
    o->tab = tab; o->count = count; o->cursor = 0; o->itemId = -1; o->price = 0;
    o->money = RI32(p + PC_SHOP_MONEY);
    if (count == 0) return true;
    if (cursor < 0 || cursor >= count) return false;
    uint32_t e = b + 8u + (uint32_t) cursor * 16u;
    if (!InRam(e, 16)) return false;
    o->cursor = cursor;
    o->itemId = RI32(e);
    o->price = RI32(e + 4);
    return true;
}

static void ShopSpeak(const ShopSnap& s, bool screenName, Priority prio, const char* key)
{
    char line[260];
    const char* tab = kShopTabs[s.tab];
    if (s.count <= 0) {
        snprintf(line, sizeof line, "%s%s. No items. You have %d zenie.",
                 screenName ? "Shop. " : "", tab, s.money);
    } else if (screenName) {
        snprintf(line, sizeof line, "Shop. %s. Item %d of %d: NO.%d, %d zenie. You have %d zenie.",
                 tab, s.cursor + 1, s.count, s.itemId + 1, s.price, s.money);
    } else {
        snprintf(line, sizeof line, "Item %d of %d: NO.%d, %d zenie.",
                 s.cursor + 1, s.count, s.itemId + 1, s.price);
    }
    SayRaw(line, prio, "dbzar-menu", key);
}

static void ShopList(const ShopSnap& s)
{
    uint32_t p = R32(PC_SHOP_PTR);
    if (!InRam(p, 0x5064)) return;
    uint32_t b = p + (uint32_t) s.tab * PC_SHOP_BLOCK_STRIDE;
    char line[240];
    if (s.count <= 0) {
        snprintf(line, sizeof line, "%s, no items. You have %d zenie.", kShopTabs[s.tab], s.money);
        SayRaw(line, Priority::High, "dbzar-menu", nullptr);
        return;
    }
    snprintf(line, sizeof line, "%s, %d item%s. You have %d zenie.", kShopTabs[s.tab], s.count, s.count == 1 ? "" : "s", s.money);
    SayRaw(line, Priority::High, "dbzar-menu", nullptr);
    for (int i = 0; i < s.count && i < 40; i++) {
        uint32_t e = b + 8u + (uint32_t) i * 16u;
        if (!InRam(e, 16)) break;
        int id = RI32(e), price = RI32(e + 4);
        snprintf(line, sizeof line, "NO.%d: %d zenie.", id + 1, price);
        SayRaw(line, Priority::High, "dbzar-menu", nullptr);
    }
}

struct BattleDataSnap {
    int tab;
    uint32_t playTime, power, maxPower;
    bool ratioKnown; float successRatio;
    bool titleKnown; char title[48];
    int battles, victories, consec, maxConsec;
    int netBattles, netVictories;
    int chCleared, chHits, chDamage; uint32_t chTime;
};
/// FUN_0011e45c: (wins - 3) / (games - 3) * 100, summed over the 4 mode tables and the
/// 7 chapter progress bytes. Every term is read from the game's live tables; a bad
/// pointer or range fails closed (the reader then says the ratio is unavailable).
static bool BattleDataRatio(float* out)
{
    uint32_t mp = R32(PC_BD_RATIO_MODE_PTR);
    if (!InRam(mp, 0x20)) return false;
    if (!InRam(PC_BD_RATIO_WEIGHTS, 7)) return false;
    int v3 = (int) R32(PC_BD_RATIO_A) + (int) R32(PC_BD_RATIO_B);
    int v4 = 14;
    for (int i = 0; i < 7; i++) {
        if (!InRam(AR_PROGRESS_TABLE + 1u + (uint32_t) i * AR_PROGRESS_STRIDE, 1)) return false;
        v4 += (int)(int8_t) R8(PC_BD_RATIO_WEIGHTS + (uint32_t) i);
        v3 += (int)(int8_t) R8(AR_PROGRESS_TABLE + 1u + (uint32_t) i * AR_PROGRESS_STRIDE);
    }
    for (int i = 0; i < 4; i++) {
        uint32_t p = R32(mp + (uint32_t) i * 4u + 0x10u);
        if (!InRam(p, 4)) return false;
        int cnt = (int) R16(p + 2);
        if (cnt < 0 || cnt > 512) return false;
        v4 += cnt;
        for (int k = 0; k < cnt; k++) {
            uint32_t a = PC_BD_RATIO_BITS + (uint32_t) i * 0x40u + ((uint32_t) k >> 4) * 4u;
            if (!InRam(a, 4)) return false;
            uint32_t b = R32(a);
            if (((b >> ((k & 0xf) * 2)) & 3u) == 2u) v3++;
        }
    }
    int den = v4 - 3, num = v3 - 3;
    *out = den > 0 ? (float)((double) num * 100.0 / (double) den) : 0.0f;
    return true;
}
/// Current Title (FUN_000e1ed0): title id 0 means none; otherwise the name is the string
/// at menu container +0xA8 -> +0x18 string table [id].
static bool BattleDataTitle(char* out, int cap)
{
    if (out && cap > 0) out[0] = 0;
    uint32_t id = R32(PC_BD_TITLE_ID);
    if (id == 0 || id > 200) return false;
    uint32_t c = R32(PC_MENU_CONTAINER);
    if (!InRam(c, 0xB0)) return false;
    uint32_t cont = R32(c + 0xA8);
    if (!InRam(cont, 0x20)) return false;
    uint32_t tbl = R32(cont + 0x18);
    if (!InRam(tbl, 4)) return false;
    uint32_t tp = R32(tbl + id * 4u);
    if (!InRam(tp, 2)) return false;
    DecodeUtf16Text(tp, out, cap);
    return out && out[0] != 0;
}

static bool BattleDataRead(BattleDataSnap* o)
{
    int tab = RI32(PC_BD_TAB);
    if (tab < 0 || tab > 3) return false;
    o->tab = tab;
    o->playTime = 0; o->power = 0; o->maxPower = 0;
    o->ratioKnown = false; o->successRatio = 0.0f;
    o->titleKnown = false; o->title[0] = 0;
    o->battles = o->victories = o->consec = o->maxConsec = 0;
    o->netBattles = o->netVictories = 0;
    o->chCleared = o->chHits = o->chDamage = 0; o->chTime = 0;
    if (tab == 0) {
        o->playTime = R32(PC_PLAY_TIME);
        o->power = R32(PC_POWER_LEVEL);
        o->maxPower = R32(PC_MAX_POWER);
        o->ratioKnown = BattleDataRatio(&o->successRatio);
        o->titleKnown = BattleDataTitle(o->title, sizeof o->title);
    } else if (tab == 1) {
        o->battles = (int) R16(PC_AR_STATS);
        o->victories = (int) R16(PC_AR_STATS + 2);
        o->consec = (int) R16(PC_AR_STATS + 4);
        o->maxConsec = (int) R16(PC_AR_STATS + 6);
    } else if (tab == 2) {
        o->netBattles = (int) R16(PC_BD_NET_STATS);
        o->netVictories = (int) R16(PC_BD_NET_STATS + 2);
    } else {
        o->chCleared = (int) R32(PC_BD_CH_COUNT);
        o->chTime = R32(PC_BD_CH_TIME);
        o->chHits = (int) R16(PC_BD_CH_HITS);
        o->chDamage = (int) R16(PC_BD_CH_DMG);
    }
    return true;
}

static void BattleDataSpeak(const BattleDataSnap& d, bool screenName, Priority prio, const char* key)
{
    char line[320];
    const char* tab = kBattleDataTabs[d.tab];
    const char* pre = screenName ? "Battle Data. " : "";
    if (d.tab == 0) {
        uint32_t t = d.playTime;
        const uint32_t cap = 999u * 3600u + 59u * 60u + 59u;
        if (t > cap) t = cap;
        uint32_t h = t / 3600u, m = (t / 60u) % 60u, s = t % 60u;
        char ratio[64], title[72];
        if (d.ratioKnown) snprintf(ratio, sizeof ratio, "Success ratio %.1f%%.", d.successRatio);
        else snprintf(ratio, sizeof ratio, "Success ratio unavailable.");
        if (R32(PC_BD_TITLE_ID) == 0) snprintf(title, sizeof title, "No current title.");
        else if (d.titleKnown) snprintf(title, sizeof title, "Current title %s.", d.title);
        else snprintf(title, sizeof title, "Current title unavailable.");
        snprintf(line, sizeof line, "%s%s. Play time %u:%02u:%02u. %s Power level %u. Max power level %u. %s",
                 pre, tab, (unsigned) h, (unsigned) m, (unsigned) s, ratio,
                 (unsigned) d.power, (unsigned) d.maxPower, title);
    } else if (d.tab == 1) {
        double ratio = d.battles > 0 ? 100.0 * (double) d.victories / (double) d.battles : 0.0;
        snprintf(line, sizeof line,
                 "%s%s. Battles %d. Victories %d. Victory ratio %.2f%%. Consecutive wins %d. Max consecutive %d.",
                 pre, tab, d.battles, d.victories, ratio, d.consec, d.maxConsec);
    } else if (d.tab == 2) {
        double ratio = d.netBattles > 0 ? 100.0 * (double) d.netVictories / (double) d.netBattles : 0.0;
        snprintf(line, sizeof line, "%s%s. Battles %d. Victories %d. Victory ratio %.2f%%.",
                 pre, tab, d.netBattles, d.netVictories, ratio);
    } else {
        // FUN_000dbd68: time is in frames at 60 fps, drawn h:m:s.
        uint32_t t = d.chTime;
        uint32_t h = (t / 3600u) / 60u, m = (t / 3600u) % 60u, s = (t / 60u) % 60u;
        if (h >= 1000u) { h = 99u; m = 59u; }
        snprintf(line, sizeof line, "%s%s. Cleared %d. Time %02u:%02u:%02u. Hits %d. Damage %d.",
                 pre, tab, d.chCleared, (unsigned) h, (unsigned) m, (unsigned) s, d.chHits, d.chDamage);
    }
    SayRaw(line, prio, "dbzar-menu", key);
}

struct RecordSnap { int sel, top; char name[16]; bool present; bool hasRecord; uint32_t power; int wins, losses; };
static bool RecordRead(uint32_t ptrVar, uint32_t records, RecordSnap* o)
{
    uint32_t p = R32(ptrVar);
    if (!InRam(p, 8)) return false;
    int sel = RI32(p), top = RI32(p + 4);
    if (sel < 0 || sel >= PC_RECORD_ROWS) return false;
    if (top < 0 || top >= PC_RECORD_ROWS) top = 0;
    uint32_t rec = records + (uint32_t) sel * PC_REC_STRIDE;
    if (!InRam(rec, PC_REC_STRIDE)) return false;
    int n = 0;
    for (; n < 15; n++) {
        uint8_t ch = R8(rec + 0x10u + (uint32_t) n);
        if (ch == 0) break;
        if (ch < 32 || ch > 126) { n = 0; break; }
        o->name[n] = (char) ch;
    }
    o->name[n] = 0;
    while (n > 0 && o->name[n - 1] == ' ') o->name[--n] = 0;
    o->sel = sel; o->top = top;
    // FUN_0011fea0: any of the record's first four u32 nonzero = a saved record; without
    // it the row draws the name but dashes for every stat (live-verified Seventh pass).
    o->present = R32(rec) != 0 || R32(rec + 4u) != 0 || R32(rec + 8u) != 0 || R32(rec + 0xCu) != 0;
    o->hasRecord = n > 0 && strcmp(o->name, "NO DATA") != 0 && o->present;
    o->power = R32(rec + 0x1C8u);
    o->wins = (int) R16(rec + 0x1D8u);
    o->losses = (int) R16(rec + 0x1DAu);
    return true;
}

static void RecordSpeak(bool battleLog, const RecordSnap& r, bool screenName, Priority prio, const char* key)
{
    char line[240];
    const char* scr = battleLog ? "Battle Log" : "Friend List";
    if (!r.hasRecord) {
        if (screenName) snprintf(line, sizeof line, "%s. Row %d of %d: no data.", scr, r.sel + 1, PC_RECORD_ROWS);
        else            snprintf(line, sizeof line, "Row %d of %d: no data.", r.sel + 1, PC_RECORD_ROWS);
    } else if (battleLog) {
        const char* ww = (r.wins == 1) ? "win" : "wins";
        const char* wl = (r.losses == 1) ? "loss" : "losses";
        if (screenName)
            snprintf(line, sizeof line, "%s. Row %d of %d: %s. Power level %u. %d %s, %d %s.",
                     scr, r.sel + 1, PC_RECORD_ROWS, r.name, (unsigned) r.power, r.wins, ww, r.losses, wl);
        else
            snprintf(line, sizeof line, "Row %d of %d: %s. Power level %u. %d %s, %d %s.",
                     r.sel + 1, PC_RECORD_ROWS, r.name, (unsigned) r.power, r.wins, ww, r.losses, wl);
    } else {
        if (screenName) snprintf(line, sizeof line, "%s. Row %d of %d: %s. Power level %u.", scr, r.sel + 1, PC_RECORD_ROWS, r.name, (unsigned) r.power);
        else            snprintf(line, sizeof line, "Row %d of %d: %s. Power level %u.", r.sel + 1, PC_RECORD_ROWS, r.name, (unsigned) r.power);
    }
    SayRaw(line, prio, "dbzar-menu", key);
}

static void RecordListSpeak(bool battleLog, uint32_t records)
{
    char line[240];
    const char* scr = battleLog ? "Battle Log" : "Friend List";
    int shown = 0;
    snprintf(line, sizeof line, "%s, %d rows.", scr, PC_RECORD_ROWS);
    SayRaw(line, Priority::High, "dbzar-menu", nullptr);
    for (int i = 0; i < PC_RECORD_ROWS; i++) {
        uint32_t rec = records + (uint32_t) i * PC_REC_STRIDE;
        if (!InRam(rec, 0x20)) break;
        char nm[16]; int n = 0;
        for (; n < 15; n++) {
            uint8_t ch = R8(rec + 0x10u + (uint32_t) n);
            if (ch == 0) break;
            if (ch < 32 || ch > 126) { n = 0; break; }
            nm[n] = (char) ch;
        }
        nm[n] = 0;
        if (n == 0 || strcmp(nm, "NO DATA") == 0) continue;
        if (R32(rec) == 0 && R32(rec + 4u) == 0 && R32(rec + 8u) == 0 && R32(rec + 0xCu) == 0) continue;
        snprintf(line, sizeof line, "Row %d: %s.", i + 1, nm);
        SayRaw(line, Priority::High, "dbzar-menu", nullptr);
        shown++;
    }
    if (shown == 0) SayRaw(battleLog ? "No battle records." : "No friend cards.", Priority::High, "dbzar-menu", nullptr);
}

static bool MenuChildRead(int id, int* A, int* B, int* C, int* D)
{
    *A = *B = *C = *D = 0;
    if (id == 9) {
        ShopSnap s;
        if (!ShopRead(&s)) return false;
        *A = s.tab; *B = s.cursor; *C = s.count; *D = s.itemId;
        return true;
    }
    if (id == 11) {
        BattleDataSnap d;
        if (!BattleDataRead(&d)) return false;
        *A = d.tab;
        if (d.tab == 2) { *B = d.netBattles; *C = d.netVictories; }
        else if (d.tab == 3) { *B = d.chCleared; *C = (int) d.chTime; *D = d.chHits * 65536 + d.chDamage; }
        return true;
    }
    if (id == 10) {
        EditSnap e;
        if (!EditRead(&e)) return false;
        *A = e.stage;
        *B = e.menuReady ? e.tab : 0;
        *C = e.menuReady ? e.opt : 0;
        if (e.stage == 2 && e.stampReady) {
            *B = e.stampCat; *C = e.stampSel; *D = e.stampCount * 1000 + e.stampTop;
        } else if (e.stage == 3 && e.eraseReady) {
            *B = e.eraseIndex; *C = e.eraseTotal;
            *D = e.eraseCat >= 0 ? e.eraseCat * 512 + e.eraseStamp + 1 : 0;
        } else if (e.stage == 4 && e.modeReady) {
            *B = e.editMode; *C = e.editCat * 512 + e.editStamp + 1;
            *D = (e.editX + 0x400) * 2048 + (e.editY + 0x400);
        } else if (e.stage == 5) *D = e.sheetSel * 300 + e.sheetCount + 1;
        else if (e.stage == 6) *D = e.colorCh * 1000000 + e.colorR * 10000 + e.colorG * 100 + e.colorB + 1;
        else if (e.stage == 7 && e.commentReady) { *B = e.commentState; *C = e.commentHasText ? 1 : 0; }
        return true;
    }
    RecordSnap r;
    if (id == 12) {
        if (!RecordRead(PC_LOG_PTR, PC_LOG_RECORDS, &r)) return false;
        *A = r.sel; *B = r.top; *C = r.hasRecord ? 1 : 0;
        return true;
    }
    if (id == 13) {
        if (!RecordRead(PC_FRIEND_PTR, PC_FRIEND_RECORDS, &r)) return false;
        *A = r.sel; *B = r.top; *C = r.hasRecord ? 1 : 0;
        return true;
    }
    return false;
}

static void MenuChildSpeak(int id, bool screenName, Priority prio, const char* key)
{
    if (id == 9) { ShopSnap s; if (ShopRead(&s)) ShopSpeak(s, screenName, prio, key); return; }
    if (id == 10) { EditSnap e; if (EditRead(&e)) EditSpeak(e, screenName, prio, key); return; }
    if (id == 11) { BattleDataSnap d; if (BattleDataRead(&d)) BattleDataSpeak(d, screenName, prio, key); return; }
    RecordSnap r;
    if (id == 12 && RecordRead(PC_LOG_PTR, PC_LOG_RECORDS, &r)) { RecordSpeak(true, r, screenName, prio, key); return; }
    if (id == 13 && RecordRead(PC_FRIEND_PTR, PC_FRIEND_RECORDS, &r)) { RecordSpeak(false, r, screenName, prio, key); return; }
}

static void MenuChildList(int id)
{
    if (id == 9) { ShopSnap s; if (ShopRead(&s)) ShopList(s); return; }
    if (id == 10) { EditSnap e; if (EditRead(&e)) EditList(e); return; }
    if (id == 11) { BattleDataSnap d; if (BattleDataRead(&d)) BattleDataSpeak(d, true, Priority::High, nullptr); return; }
    if (id == 12) { RecordListSpeak(true, PC_LOG_RECORDS); return; }
    if (id == 13) { RecordListSpeak(false, PC_FRIEND_RECORDS); return; }
}

static bool MenuChildFrameWatch(int id)
{
    int A = 0, B = 0, C = 0, D = 0;
    if (!MenuChildRead(id, &A, &B, &C, &D)) { MenuChildResetWatch(); return false; }
    if (g_annChildId != id || A != g_annChildA || B != g_annChildB || C != g_annChildC || D != g_annChildD) {
        bool screenChanged = (g_annChildId != id);
        // A tab change on the Shop or Battle Data is a new page: speak the screen name.
        if ((id == 9 || id == 11) && g_annChildId == id && A != g_annChildA) screenChanged = true;
        g_annChildId = id; g_annChildA = A; g_annChildB = B; g_annChildC = C; g_annChildD = D;
        char key[48];
        snprintf(key, sizeof key, "pc%d:%d:%d:%d:%d", id, A, B, C, D);
        MenuChildSpeak(id, screenChanged, Priority::Normal, screenChanged ? nullptr : key);
    }
    return true;
}

static bool MenuChildCmd(int id, Command cmd)
{
    int A = 0, B = 0, C = 0, D = 0;
    bool ok = MenuChildRead(id, &A, &B, &C, &D);
    // An unreadable child state falls back to the generic engine-menu reader, which still
    // names the screen from the Profile Card row that opened it. No guess, no dead silence.
    if (!ok) { MenuChildResetWatch(); return false; }
    g_annChildId = id; g_annChildA = A; g_annChildB = B; g_annChildC = C; g_annChildD = D;
    char key[48];
    snprintf(key, sizeof key, "pc%d:%d:%d:%d:%d", id, A, B, C, D);
    switch (cmd) {
        case Command::WhereAmI: case Command::Status: case Command::PrevEnemy:
        case Command::NextUnactedAlly:
            MenuChildSpeak(id, true, Priority::High, key);
            return true;
        case Command::MenuNext: case Command::MenuPrev: case Command::MenuLeft: case Command::MenuRight:
            MenuChildSpeak(id, false, Priority::Normal, key);
            return true;
        case Command::NextEnemy:
            MenuChildList(id);
            return true;
        default:
            return false;
    }
}

/// Per-frame menu/character-select/stage-map watch. Called from OnFrame when no field is
/// live. Speaks on CHANGE only, first sighting included, so the player hears where they
/// landed without a timer.
static void MenuOnFrame(void)
{
    bool field = FieldIsLive();
    if (!field) {
        if (!g_menuS && g_host && g_host->now_ms >= g_scanWaitUntil) MenuScanStep(g_host->now_ms);
        int id = 0;
        if (g_menuS && MenuValidate(g_menuS, &id)) {
            g_annCharLive = false; g_annChar = -2;
            g_annStageLive = false;
            if (MenuChildApplies(id)) {
                if (MenuChildFrameWatch(id)) {
                    g_annMenuId = id; g_annCount = -1; g_annSel = -1;
                    return;
                }
            }
            if (g_annChildId != -1) MenuChildResetWatch();
            MenuSnap m;
            m.id = id;
            m.count = (int) R32(g_menuS + MS_COUNT);
            m.sel = (int) R32(g_menuS + MS_SEL);
            if (m.id != g_annMenuId || m.count != g_annCount || m.sel != g_annSel) {
                bool screenChanged = (m.id != g_annMenuId);
                g_annMenuId = m.id; g_annCount = m.count; g_annSel = m.sel;
                MenuTogglePrime(m);
                char key[32];
                snprintf(key, sizeof key, "m%d:%d:%d", m.id, m.count, m.sel);
                MenuSpeak(m, screenChanged, false, Priority::Normal,
                          screenChanged ? nullptr : key);
            } else {
                // Same cursor, same screen: a toggle value may have changed under left/right.
                MenuToggleSpeakChange(m, Priority::Normal, nullptr);
            }
            return;
        }
    }
    if (g_annMenuId != -1) { g_annMenuId = -1; g_annCount = -1; g_annSel = -1; }
    MenuToggleReset();
    if (g_annChildId != -1) MenuChildResetWatch();

    CharSnap c;
    if (!field && CharSelLive(&c)) {
        g_annStageLive = false;
        char key[24];
        snprintf(key, sizeof key, "c%d:%d:%d", c.phase, c.id, c.player);
        if (!g_annCharLive || c.phase != g_annCharPhase || c.id != g_annChar ||
            c.player != g_annCharPlayer) {
            bool first = !g_annCharLive;
            g_annCharLive = true; g_annCharPhase = c.phase; g_annChar = c.id; g_annCharPlayer = c.player;
            CharSpeak(c, first, Priority::Normal, key);
        }
        return;
    }
    g_annCharLive = false; g_annChar = -2; g_annCharPhase = -1; g_annCharPlayer = -2;

    StageSnap s;
    if (!field && StageMapLive(&s)) {
        char key[24];
        snprintf(key, sizeof key, "s%d:%d", s.chapter, s.node);
        if (!g_annStageLive || s.chapter != g_annStageCh || s.node != g_annStageNode) {
            bool first = !g_annStageLive;
            g_annStageLive = true; g_annStageCh = s.chapter; g_annStageNode = s.node;
            StageSpeak(s, first, Priority::Normal, key);
        }
        return;
    }
    g_annStageLive = false;
}

/// Menu commands. Returns true when the command was answered by the menu reader.
static bool MenuCmd(Command cmd)
{
    if (FieldIsLive()) return false;
    int id = 0;
    if (!MenuLocateFull(&id)) return false;
    if (MenuChildApplies(id) && MenuChildCmd(id, cmd)) {
        g_annMenuId = id; g_annCount = -1; g_annSel = -1;
        g_annCharLive = false; g_annChar = -2;
        g_annStageLive = false;
        return true;
    }
    if (g_annChildId != -1) MenuChildResetWatch();
    MenuSnap m;
    m.id = id;
    m.count = (int) R32(g_menuS + MS_COUNT);
    m.sel = (int) R32(g_menuS + MS_SEL);
    // The command path owns the announcement state from here, so the frame watch does not
    // repeat the same line a moment later.
    g_annMenuId = m.id; g_annCount = m.count; g_annSel = m.sel;
    g_annCharLive = false; g_annChar = -2;
    g_annStageLive = false;

    char key[32];
    snprintf(key, sizeof key, "m%d:%d:%d", m.id, m.count, m.sel);
    switch (cmd) {
        case Command::WhereAmI:
        case Command::Status:
        case Command::PrevEnemy:
        case Command::NextUnactedAlly:        // the re-read key: screen + item + description
            MenuTogglePrime(m);
            MenuSpeak(m, true, true, Priority::High, key);
            return true;
        case Command::MenuLeft:
        case Command::MenuRight:
            // A toggle row speaks row:value (only when the value actually changed);
            // the frame watch is primed here too, so command-before-frame ordering
            // still yields exactly one value line.
            if (MenuToggleSpeakChange(m, Priority::Normal, nullptr)) return true;
            MenuSpeak(m, false, false, Priority::Normal, key);
            return true;
        case Command::MenuNext:
        case Command::MenuPrev:
            MenuTogglePrime(m);
            MenuSpeak(m, false, false, Priority::Normal, key);
            return true;
        case Command::NextEnemy:              // the item list
            MenuSpeakList(m);
            return true;
        default:
            return false;
    }
}

/// Character-select / Team Edit commands. Returns true when answered here.
static bool CharSelCmd(Command cmd)
{
    if (FieldIsLive()) return false;
    CharSnap c;
    if (!g_anchorCur || !CharSelRead(g_anchorCur, &c)) {
        int dummy = 0;
        MenuLocateFull(&dummy);        // full pass also picks up the anchor when one exists
        if (!g_anchorCur || !CharSelRead(g_anchorCur, &c)) return false;
    }
    g_annMenuId = -1; g_annCount = -1; g_annSel = -1;
    g_annStageLive = false;
    g_annCharLive = true; g_annCharPhase = c.phase; g_annChar = c.id; g_annCharPlayer = c.player;
    char key[24];
    snprintf(key, sizeof key, "c%d:%d:%d", c.phase, c.id, c.player);
    switch (cmd) {
        case Command::WhereAmI:
        case Command::Status:
        case Command::PrevEnemy:
        case Command::NextUnactedAlly:
            CharSpeak(c, true, Priority::High, key);
            return true;
        case Command::MenuNext:
        case Command::MenuPrev:
        case Command::MenuLeft:
        case Command::MenuRight:
            CharSpeak(c, false, Priority::Normal, key);
            return true;
        case Command::NextEnemy: {
            if (c.phase != 0) { CharSpeak(c, true, Priority::High, key); return true; }
            char line[96], name[48];
            snprintf(line, sizeof line, "%d characters.", kCharDisplayCount);
            SayRaw(line, Priority::High, "dbzar-menu", nullptr);
            for (int i = 0; i < kCharDisplayCount; i++) {
                if (!RosterName(kCharDisplay[i], name, sizeof name)) continue;
                snprintf(line, sizeof line, "%s.", name);
                SayRaw(line, Priority::High, "dbzar-menu", nullptr);
            }
            return true;
        }
        default:
            return false;
    }
}

/// Stage Select commands. Returns true when answered here.
static bool StageCmd(Command cmd)
{
    StageSnap s;
    if (!StageMapLive(&s)) return false;
    g_annMenuId = -1; g_annCount = -1; g_annSel = -1;
    g_annCharLive = false; g_annChar = -2;
    g_annStageLive = true; g_annStageCh = s.chapter; g_annStageNode = s.node;
    char key[24];
    snprintf(key, sizeof key, "s%d:%d", s.chapter, s.node);
    switch (cmd) {
        case Command::WhereAmI:
        case Command::Status:
        case Command::PrevEnemy:
        case Command::NextUnactedAlly:
            StageSpeak(s, true, Priority::High, key);
            return true;
        case Command::MenuNext:
        case Command::MenuPrev:
        case Command::MenuLeft:
        case Command::MenuRight:
            StageSpeak(s, false, Priority::Normal, key);
            return true;
        case Command::NextEnemy:
            StageSpeakList(s);
            return true;
        default:
            return false;
    }
}

// ---------------------------------------------------------------------------
// Pause menus (battle/training row page and Another Road's field pause)
// ---------------------------------------------------------------------------
// DECOMPILE + LIVE (2026-12-22, ULUS10234; docs/research/dbzar-menus-adapter.md):
//
// 1) BATTLE / TRAINING PAUSE. The game's pause module keeps a static state struct at
//    0x08B44D20 (ELF static 0x0c11d0 + relocated data delta 0x27FB50; the same delta as
//    AR_PROGRESS_TABLE). Fields used here, all read live:
//      +0x00 task ptr "[PAUSE] MAIN", +0x04 task ptr "[PAUSE] DRAW"  (liveness signature)
//      +0x08 pointer to the current ROW PAGE descriptor
//      +0x0E u16 phase: 1 = menu fully open (0/2/3/4/5 are transitions -> refused)
//      +0x10 u16 ROW cursor
//      +0x20 5 shorts = value index for rows 1..5 in training value pages (modes 3 and 7)
//    The row page descriptor: +0x00 pointer to 12-byte row entries,
//      each entry = { u32 label_id, u32 action, u32 arg }; +0x08 u32 row COUNT.
//    Label ids index a PRE-RENDERED SPRITE atlas (FUN_0009f394: DAT_001b84d8 + id*6),
//    so the words are not in RAM; the map below is the on-screen text verified live
//    for the training pause (13 rows: Continue .. Main Menu) and the battle pause
//    (5 rows: Continue Battle .. Main Menu). An id not in the map speaks "row N of M".
//    The training page's rows 1..5 and row 6 (Display) carry values; the value words
//    are verified on-screen sprite text; the value index comes from the struct (rows
//    1..5) or the Display index word at 0x08B24A80 (static 0x0a0f30). Only modes 3
//    and 7 use the value page (FUN_000a2bd0 / FUN_0009f394); the battle pause (mode 1)
//    is a plain 5-row menu with no values.
//    Gate: active flag 0x08B248F4 (static 0x0a0da4) == 1, both task-name strings
//    match, phase == 1, page/row pointers in RAM, count 1..32, cursor < count.
//
// 2) FIELD PAUSE (Another Road overworld). A DIFFERENT module, not the 0x08B44D20
//    widget: the AR field code (FUN_000204cc / FUN_0001ffe4) keeps its pause state at
//    0x08A8A6C4 (static 0x0006b74):
//      +0x00 i32 row cursor (0..2)
//      +0x04 i32 confirm-row cursor (used only in state 7)
//      +0x08 i32 panel width (0x88 when fully open), +0x0C height (0x48)
//      +0x18 i32 state: 4 = 3-row pause menu active; 5/6 = transitions;
//              7 = 2-row confirm prompt; 0 = closed
//    Rows (on-screen text): Resume Game / Set Boosters / Return to Stage Select.
//    State 7 is the 2-row confirmation prompt; its two sprite labels were not
//    verified on screen, so it speaks "Confirm, row N of 2" (no invented words).
//    Gate: FieldIsLive(), state == 4 with width 0x88 + height 0x48 and cursor 0..2,
//    OR state == 7 with confirm cursor 0..1.
//
// READ-ONLY: reads memory and speaks; never writes RAM or moves the cursor.
constexpr uint32_t PAUSE_STATE      = 0x08B44D20u;  // static 0x0c11d0 + relocation
constexpr uint32_t PAUSE_ACTIVE     = 0x08B248F4u;  // static 0x0a0da4
constexpr uint32_t PAUSE_MODE       = 0x08B44E24u;  // static 0x0c12d4: 3/7 training value page, 1 battle
constexpr uint32_t PAUSE_DISPLAY_VAL= 0x08B24A80u;  // static 0x0a0f30 (row 6 Display index)
constexpr uint32_t PAUSE_PHASE      = 0x0Eu;
constexpr uint32_t PAUSE_CURSOR     = 0x10u;
constexpr uint32_t PAUSE_PAGE       = 0x08u;
constexpr uint32_t PAUSE_VALUES     = 0x20u;
constexpr int      PAUSE_COUNT_MAX  = 32;

constexpr uint32_t FPAUSE_STATE     = 0x08A8A6C4u;  // static 0x0006b74
constexpr uint32_t FPAUSE_CURSOR    = 0x00u;
constexpr uint32_t FPAUSE_CONFIRM_CURSOR = 0x04u;
constexpr uint32_t FPAUSE_WIDTH     = 0x08u;
constexpr uint32_t FPAUSE_HEIGHT    = 0x0Cu;
constexpr uint32_t FPAUSE_PHASE     = 0x18u;
constexpr int      FPAUSE_ROWS      = 3;

enum PauseKind { PauseKindNone = 0, PauseKindRows = 1, PauseKindField = 2, PauseKindFieldConfirm = 3 };

struct PauseSnap {
    int kind;
    int row;
    int count;
    bool hasLabel;
    char label[48];
    bool hasValue;
    int valueIndex;
    int valueCount;
    char value[32];
};

static const char* PauseLabelForId(int id)
{
    switch (id) {
        case 0:  return "Continue Battle";
        case 1:  return "Continue";
        case 3:  return "Main Menu";
        case 4:  return "Check Command List";
        case 5:  return "Change Character";
        case 6:  return "COM Action";
        case 7:  return "COM Level";
        case 8:  return "Def. Ki Blast Wv";
        case 9:  return "Counterattack";
        case 10: return "Break-fall";
        case 11: return "Display";
        case 12: return "Reset Position";
        case 20: return "Camera Angle";
        case 21: return "Assign buttons";
        default: return nullptr;
    }
}

static const char* const kFieldPauseLabels[FPAUSE_ROWS] = {
    "Resume Game", "Set Boosters", "Return to Stage Select"
};

static const char* const kPauseValsComAction[5]  = { "Do Nothing", "Guard 1", "Guard 2", "Practice", "Match" };
static const char* const kPauseValsComLevel[6]   = { "Very Weak", "Weak", "Average", "Strong", "Very Strong", "Z" };
static const char* const kPauseValsDefKi[3]      = { "Do Nothing", "Deflect", "Deflect-Back" };
static const char* const kPauseValsOffOn[2]      = { "Off", "On" };
static const char* const kPauseValsDisplay[4]    = { "Status & Command", "Status", "Command", "No Display" };

static int PauseValueCount(int row)
{
    switch (row) {
        case 1: return 5;
        case 2: return 6;
        case 3: return 3;
        case 4: return 2;
        case 5: return 2;
        case 6: return 4;
        default: return 0;
    }
}

static const char* PauseValueText(int row, int idx)
{
    if (idx < 0) return nullptr;
    switch (row) {
        case 1: return idx < 5 ? kPauseValsComAction[idx] : nullptr;
        case 2: return idx < 6 ? kPauseValsComLevel[idx]  : nullptr;
        case 3: return idx < 3 ? kPauseValsDefKi[idx]     : nullptr;
        case 4: return idx < 2 ? kPauseValsOffOn[idx]     : nullptr;
        case 5: return idx < 2 ? kPauseValsOffOn[idx]     : nullptr;
        case 6: return idx < 4 ? kPauseValsDisplay[idx]   : nullptr;
        default: return nullptr;
    }
}

static bool PauseNameAt(uint32_t p, const char* want)
{
    if (!want || !InRam(p, 16)) return false;
    size_t n = strlen(want);
    if (n + 1 > 16) return false;
    for (size_t i = 0; i < n; i++)
        if (R8(p + (uint32_t) i) != (uint8_t) want[i]) return false;
    return R8(p + (uint32_t) n) == 0;
}

static void PauseFillLabel(PauseSnap* out, int labelId)
{
    const char* lab = PauseLabelForId(labelId);
    if (lab) { out->hasLabel = true; snprintf(out->label, sizeof out->label, "%s", lab); }
    else     { out->hasLabel = false; out->label[0] = 0; }
}

static void PauseFillValues(uint32_t W, int row, PauseSnap* out)
{
    out->hasValue = false; out->valueIndex = -1; out->valueCount = 0; out->value[0] = 0;
    int mode = (int) R32(PAUSE_MODE);
    if (mode != 3 && mode != 7) return;      // only the training value pages have values
    int vc = PauseValueCount(row);
    if (vc <= 0) return;
    int vi;
    if (row >= 1 && row <= 5)
        vi = (int) R16(W + PAUSE_VALUES + (uint32_t)(row - 1) * 2u);
    else if (row == 6)
        vi = (int) R32(PAUSE_DISPLAY_VAL);
    else
        return;
    if (vi < 0 || vi >= vc) return;          // unknown value index: do not say a wrong one
    const char* vt = PauseValueText(row, vi);
    out->hasValue = true;
    out->valueIndex = vi;
    out->valueCount = vc;
    if (vt) snprintf(out->value, sizeof out->value, "%s", vt);
    else    snprintf(out->value, sizeof out->value, "value %d of %d", vi + 1, vc);
}

static bool PauseRowsRead(PauseSnap* out)
{
    if (R32(PAUSE_ACTIVE) != 1u) return false;
    uint32_t W = PAUSE_STATE;
    if (!InRam(W, 0x40)) return false;
    if (!PauseNameAt(R32(W + 0x00), "[PAUSE] MAIN")) return false;
    if (!PauseNameAt(R32(W + 0x04), "[PAUSE] DRAW")) return false;
    if (R16(W + PAUSE_PHASE) != 1) return false;
    uint32_t P = R32(W + PAUSE_PAGE);
    if (!InRam(P, 0x20)) return false;
    uint32_t rows = R32(P);
    int count = (int) R32(P + 8);
    if (count < 1 || count > PAUSE_COUNT_MAX) return false;
    if (!InRam(rows, (uint32_t) count * 12u)) return false;
    int sel = (int) R16(W + PAUSE_CURSOR);
    if (sel < 0 || sel >= count) return false;
    PauseSnap s{};
    s.kind = PauseKindRows; s.row = sel; s.count = count;
    PauseFillLabel(&s, (int) R32(rows + (uint32_t) sel * 12u));
    PauseFillValues(W, sel, &s);
    *out = s;
    return true;
}

static bool FieldPauseRead(PauseSnap* out)
{
    if (!FieldIsLive()) return false;
    uint32_t A = FPAUSE_STATE;
    if (!InRam(A, 0x20)) return false;
    int state = (int) R32(A + FPAUSE_PHASE);
    if (state == 4) {
        if (R32(A + FPAUSE_WIDTH) != 0x88u || R32(A + FPAUSE_HEIGHT) != 0x48u) return false;
        int sel = (int) R32(A + FPAUSE_CURSOR);
        if (sel < 0 || sel >= FPAUSE_ROWS) return false;
        PauseSnap s{};
        s.kind = PauseKindField; s.row = sel; s.count = FPAUSE_ROWS;
        s.hasLabel = true; snprintf(s.label, sizeof s.label, "%s", kFieldPauseLabels[sel]);
        *out = s;
        return true;
    }
    if (state == 7) {
        int sel = (int) R32(A + FPAUSE_CONFIRM_CURSOR);
        if (sel < 0 || sel >= 2) return false;
        PauseSnap s{};
        s.kind = PauseKindFieldConfirm; s.row = sel; s.count = 2;
        s.hasLabel = false; s.label[0] = 0;
        *out = s;
        return true;
    }
    return false;
}

static bool PauseLive(PauseSnap* out)
{
    PauseSnap s{};
    if (FieldPauseRead(&s)) { *out = s; return true; }
    if (PauseRowsRead(&s))  { *out = s; return true; }
    return false;
}

static void PauseSpeak(const PauseSnap& p, bool screenName, Priority prio, const char* key)
{
    char base[160], line[224];
    const char* scr = (p.kind == PauseKindField) ? "Field pause"
                    : (p.kind == PauseKindFieldConfirm) ? "Confirm"
                    : "Pause";
    if (p.hasLabel) {
        if (screenName) snprintf(base, sizeof base, "%s, row %d of %d: %s", scr, p.row + 1, p.count, p.label);
        else            snprintf(base, sizeof base, "Row %d of %d: %s", p.row + 1, p.count, p.label);
    } else {
        if (screenName) snprintf(base, sizeof base, "%s, row %d of %d", scr, p.row + 1, p.count);
        else            snprintf(base, sizeof base, "Row %d of %d", p.row + 1, p.count);
    }
    if (p.hasValue) snprintf(line, sizeof line, "%s. %s.", base, p.value);
    else            snprintf(line, sizeof line, "%s.", base);
    SayRaw(line, prio, "dbzar-menu", key);
}

static void PauseSpeakList(const PauseSnap& cur)
{
    char line[224], base[160];
    if (cur.kind == PauseKindField) {
        snprintf(line, sizeof line, "Field pause, %d rows.", cur.count);
        SayRaw(line, Priority::High, "dbzar-menu", nullptr);
        for (int i = 0; i < FPAUSE_ROWS; i++) {
            snprintf(line, sizeof line, "Row %d: %s.", i + 1, kFieldPauseLabels[i]);
            SayRaw(line, Priority::High, "dbzar-menu", nullptr);
        }
        return;
    }
    if (cur.kind == PauseKindFieldConfirm) { PauseSpeak(cur, true, Priority::High, nullptr); return; }
    uint32_t W = PAUSE_STATE;
    uint32_t P = R32(W + PAUSE_PAGE);
    uint32_t rows = R32(P);
    int count = cur.count;
    if (count < 1 || count > PAUSE_COUNT_MAX || !InRam(rows, (uint32_t) count * 12u)) {
        PauseSpeak(cur, true, Priority::High, nullptr);
        return;
    }
    snprintf(line, sizeof line, "Pause, %d rows.", count);
    SayRaw(line, Priority::High, "dbzar-menu", nullptr);
    for (int i = 0; i < count; i++) {
        PauseSnap s{};
        s.kind = PauseKindRows; s.row = i; s.count = count;
        PauseFillLabel(&s, (int) R32(rows + (uint32_t) i * 12u));
        PauseFillValues(W, i, &s);
        if (s.hasLabel) snprintf(base, sizeof base, "Row %d of %d: %s", i + 1, count, s.label);
        else            snprintf(base, sizeof base, "Row %d of %d", i + 1, count);
        if (s.hasValue) snprintf(line, sizeof line, "%s. %s.", base, s.value);
        else            snprintf(line, sizeof line, "%s.", base);
        SayRaw(line, Priority::High, "dbzar-menu", nullptr);
    }
}

static bool  g_annPauseLive = false;
static int   g_annPauseKind = -1;
static int   g_annPauseRow = -1;
static int   g_annPauseCount = -1;
static int   g_annPauseVal = -1;

static void PauseResetWatch(void)
{
    g_annPauseLive = false; g_annPauseKind = -1; g_annPauseRow = -1;
    g_annPauseCount = -1; g_annPauseVal = -1;
}

static bool PauseFrameWatch(void)
{
    PauseSnap p{};
    if (PauseLive(&p)) {
        g_annMenuId = -1; g_annCount = -1; g_annSel = -1;
        g_annCharLive = false; g_annChar = -2; g_annCharPhase = -1; g_annCharPlayer = -2;
        g_annStageLive = false;
        int val = p.hasValue ? p.valueIndex : -1;
        if (!g_annPauseLive || p.kind != g_annPauseKind || p.row != g_annPauseRow ||
            p.count != g_annPauseCount || val != g_annPauseVal) {
            bool first = !g_annPauseLive;
            g_annPauseLive = true; g_annPauseKind = p.kind; g_annPauseRow = p.row;
            g_annPauseCount = p.count; g_annPauseVal = val;
            char key[40];
            snprintf(key, sizeof key, "p%d:%d:%d:%d", p.kind, p.row, p.count, val);
            PauseSpeak(p, first, Priority::Normal, key);
        }
        return true;
    }
    PauseResetWatch();
    return false;
}

static bool PauseCmd(Command cmd)
{
    PauseSnap p{};
    if (!PauseLive(&p)) return false;
    g_annPauseLive = true; g_annPauseKind = p.kind; g_annPauseRow = p.row;
    g_annPauseCount = p.count; g_annPauseVal = p.hasValue ? p.valueIndex : -1;
    g_annMenuId = -1; g_annCount = -1; g_annSel = -1;
    g_annCharLive = false; g_annChar = -2;
    g_annStageLive = false;
    char key[40];
    snprintf(key, sizeof key, "p%d:%d:%d:%d", p.kind, p.row, p.count, g_annPauseVal);
    switch (cmd) {
        case Command::WhereAmI:
        case Command::Status:
        case Command::PrevEnemy:
        case Command::NextUnactedAlly:
            PauseSpeak(p, true, Priority::High, key);
            return true;
        case Command::MenuNext:
        case Command::MenuPrev:
        case Command::MenuLeft:
        case Command::MenuRight:
            PauseSpeak(p, false, Priority::Normal, key);
            return true;
        case Command::NextEnemy:
            PauseSpeakList(p);
            return true;
        default:
            return false;
    }
}

// ---------------------------------------------------------------------------
// the 1v1 battle HUD (verified live 2026-12-23)
// ---------------------------------------------------------------------------
// The battle runs inside EBOOT itself (the overlay modules are not resident), and the
// HUD's fighter records are two 0x178-byte entries the game refills every frame from the
// fighter objects (FUN_0006b7a4 -> the FIX HUD records). Every address below was read
// live during a real Another Road battle (chapter 1, node 2): HP dropped as damage
// landed, and the ki counter matched floor(+0x18 / 1000) against the on-screen digits.
//
//   HUD(i) = 0x08B24600 + i * 0x178      i = 0 = YOUR fighter, 1 = the opponent
//     +0x00 u16 name id (roster index; the HUD's own name sprite table uses the roster order)
//     +0x04 i32 max HP
//     +0x08 i32 HP — live; goes NEGATIVE on a KO (the KO test is hp <= 0)
//     +0x0C i32 lagging display HP (the bar's drain animation)
//     +0x10 i32 ki max (7000 = seven stocks)
//     +0x18 i32 ki in thousandths; the drawn counter is ki / 1000 (3 shown at 3012)
//   0x08B24A68 u32  bit 0 = the HUD is suppressed (battle pause, KO prompt, results)
//   0x08B24A6C i32  the FIX HUD module's state word: 2 while it is resident, 0 after
//   0x08B24A70 i32  battle timer in 60ths of a second, counting DOWN (measured: -105
//                   in 1.75 s of an Arcade fight; the HUD's seconds part is v/60);
//                   -1 = no time limit (draws the infinity sprite)
//   0x08B24A7C i32  battle mode — 8 in Another Road's 1v1 battle, 6 in the arcade demo
//   0x08B2310C ptr  Another Road's battle context; 0 outside a story battle
//
// ⛔ THE LIVENESS GATE IS THE MODULE STATE WORD, NOT THE HP, THE MODE AND NOT THE
// CONTEXT POINTER. Measured after a won battle: back on Stage Select the mode word still
// read 8 and the two HUD records still held the last battle's HP and ki (4400 and -500),
// so a reader gated on those would speak a dead battle over the chapter map — and the
// state word was 0 there. The context pointer is story-only: in the arcade demo battle
// the HUD records updated live (Android #18 vs Krillin) with the pointer 0 and the mode
// word 6, so gating on it would refuse every non-story fight. 0x08B24A6C is the game's
// own "is the HUD module up" flag (FUN_00099d20 registers the [FIX] tasks only when it
// reads 2), it was 2 during the story battle and 0 on Stage Select, on the results
// screens and in the arcade demo. The records' own sanity (name id < 24, 0 < max HP <=
// 30000, HP <= max HP, 0 <= ki <= ki max) is the second gate, the way FIELD_LIVE was
// for the field.
constexpr uint32_t BTL_HUD_BASE     = 0x08B24600u;
constexpr uint32_t BTL_HUD_STRIDE   = 0x178u;
constexpr uint32_t BTL_NAMEID       = 0x00u;
constexpr uint32_t BTL_MAXHP        = 0x04u;
constexpr uint32_t BTL_HP           = 0x08u;
constexpr uint32_t BTL_KIMAX        = 0x10u;
constexpr uint32_t BTL_KI           = 0x18u;
constexpr uint32_t BTL_HIDE_HUD     = 0x08B24A68u;
constexpr uint32_t BTL_HUD_STATE    = 0x08B24A6Cu;
constexpr int      BTL_HUD_READY    = 2;      // the FIX HUD module is resident
constexpr uint32_t BTL_TIMER        = 0x08B24A70u;
constexpr uint32_t BTL_MODE         = 0x08B24A7Cu;
constexpr uint32_t BTL_CTX          = 0x08B2310Cu;
constexpr int      BTL_MODE_AR      = 8;

// ---------------------------------------------------------------------------
// the post-battle RESULT screen (verified live 2026-12-23, tenth pass)
// ---------------------------------------------------------------------------
// After a won battle the RESULT screen's record sits at 0x08AB48C0 (static BSS; the star/rank
// calculator is FUN_000738cc, the totals are committed by FUN_000730c0 and FUN_000731d4):
//   +0x04 i32  screen state: 0x22 while the RESULT record is up (it goes 0x22 already during
//              the YOU WIN!! splash, ~4 s before the panel is drawn)
//   +0x08 u32  the "Total" number on the panel (patched live: the drawn Total changed)
//   +0x0C u8   RANK index 1..5, ascending D, C, B, A, S (live panels: 5 = S, 4 = A)
//   +0x24 u8   Health stars, +0x25 TIME stars, +0x26 TECH stars (0..7; patched live and the
//              drawn rows changed to the patched counts)
//   +0x18 u32  total score = +0x3C before + +0x40 this battle
//   +0x28 u32  zenie total before this battle, +0x2C u32 the battle's award,
//              Total (+0x08) = +0x28 + +0x2C (all three results measured: 1280 = 0 + 1280,
//              2190 = 1280 + 910, 2540 = 2190 + 350)
// The screen's "+Zenie" row read +0 in all three live results; patching every candidate field
// left it unchanged, so that row's own field was not located and nothing is spoken for it.
constexpr uint32_t RESULT_BASE            = 0x08AB48C0u;
constexpr uint32_t RESULT_STATE_OFF       = 0x04u;
constexpr uint32_t RESULT_TOTAL_OFF       = 0x08u;
constexpr uint32_t RESULT_RANK_OFF        = 0x0Cu;
constexpr uint32_t RESULT_SCORE_OFF       = 0x18u;
constexpr uint32_t RESULT_STARS_OFF       = 0x24u;
constexpr uint32_t RESULT_PREV_TOTAL_OFF  = 0x28u;
constexpr uint32_t RESULT_AWARD_OFF       = 0x2Cu;
constexpr uint32_t RESULT_PREV_SCORE_OFF  = 0x3Cu;
constexpr uint32_t RESULT_BATTLE_SCORE_OFF= 0x40u;
constexpr int      RESULT_STATE_SHOWN     = 0x22;

struct BattleSnap {
    bool live;
    bool hudVisible;
    int  id[2];
    int  hp[2], maxHp[2], ki[2];
    int  timer;                 // -1 = no time limit
    bool playerDown, oppDown;
    char name[2][32];
};

static int BattlePct(const BattleSnap& b, int i)
{
    if (b.maxHp[i] <= 0) return 0;
    long p = ((long) b.hp[i] * 100 + b.maxHp[i] / 2) / b.maxHp[i];
    if (p < 0) p = 0;
    if (p > 100) p = 100;
    return (int) p;
}
static int BattleKiStocks(const BattleSnap& b, int i)
{
    int s = b.ki[i] / 1000;
    if (s < 0) s = 0;
    if (s > 9) s = 9;
    return s;
}

static bool ResultScreenUp(void);   // defined with the RESULT screen reader below

static bool BattleRead(BattleSnap* o)
{
    memset(o, 0, sizeof *o);
    o->timer = -1;
    if (RI32(BTL_HUD_STATE) != BTL_HUD_READY) return false;
    // The FIX HUD module stays resident (state 2) through the post-battle screens, so the
    // result record is the signal that the battle is over — otherwise the frozen HUD
    // records would be spoken over the RESULT panel.
    if (ResultScreenUp()) return false;
    for (int i = 0; i < 2; i++) {
        uint32_t b = BTL_HUD_BASE + (uint32_t) i * BTL_HUD_STRIDE;
        int id    = (int) R16(b + BTL_NAMEID);
        int maxHp = RI32(b + BTL_MAXHP);
        int hp    = RI32(b + BTL_HP);
        int kimax = RI32(b + BTL_KIMAX);
        int ki    = RI32(b + BTL_KI);
        if (id < 0 || id >= ROSTER_COUNT) return false;
        if (maxHp <= 0 || maxHp > 30000) return false;
        if (hp > maxHp) return false;                 // <= 0 is a KO; above max is not a fighter
        if (kimax <= 0 || kimax > 100000) return false;
        if (ki < 0 || ki > kimax) return false;
        o->id[i] = id; o->maxHp[i] = maxHp; o->hp[i] = hp; o->ki[i] = ki;
        if (!RosterName(id, o->name[i], (int) sizeof o->name[i]))
            snprintf(o->name[i], sizeof o->name[i], "Fighter %d", i + 1);
    }
    o->timer = RI32(BTL_TIMER);
    o->hudVisible = (R32(BTL_HIDE_HUD) & 1u) == 0;
    o->playerDown = o->hp[0] <= 0;
    o->oppDown    = o->hp[1] <= 0;
    o->live = true;
    return true;
}

static void BattleSideLine(const BattleSnap& b, int i, const char* who, char* out, int cap)
{
    snprintf(out, cap, "%s: %s, %d percent health, ki %d.",
             who, b.name[i], BattlePct(b, i), BattleKiStocks(b, i));
}

/// which: 0 = your fighter only, 1 = the opponent only, -1 = the whole battle.
static void BattleSpeak(const BattleSnap& b, int which, Priority prio, const char* key)
{
    char line[224];
    if (b.playerDown && b.oppDown) { SayRaw("Battle over.", prio, "dbzar-battle", key); return; }
    if (b.playerDown)              { SayRaw("You are down.", prio, "dbzar-battle", key); return; }
    if (b.oppDown)                 { SayRaw("Opponent is down.", prio, "dbzar-battle", key); return; }
    if (which == 0 || which == 1) {
        BattleSideLine(b, which, which == 0 ? "You" : "Opponent", line, sizeof line);
        SayRaw(line, prio, "dbzar-battle", key);
        return;
    }
    SayRaw("Battle.", prio, "dbzar-battle", key);
    BattleSideLine(b, 0, "You", line, sizeof line);
    SayRaw(line, prio, "dbzar-battle", nullptr);
    BattleSideLine(b, 1, "Opponent", line, sizeof line);
    SayRaw(line, prio, "dbzar-battle", nullptr);
    if (b.timer < 0) {
        SayRaw("No time limit.", prio, "dbzar-battle", nullptr);
    } else {
        int secs = b.timer / 60;              // the HUD's own seconds part (5034 -> 83)
        snprintf(line, sizeof line, "%d seconds left.", secs);
        SayRaw(line, prio, "dbzar-battle", nullptr);
    }
}

// ---- battle frame watch ----------------------------------------------------
// The bands are THIS reader's choice, not the game's: a fight has no health bands of its
// own, so the two lines a player needs to hear are "half" and "critical" for each side.
// They latch like the field's city bands (re-arm only five points above the band), and
// every latch resets when the battle ends so the next fight announces from its own state.
static bool  g_btlAnnounced = false;
static float g_btlLastRatio[2] = {0, 0};
static bool  g_btlHaveRatio[2] = {false, false};
static bool  g_btlBandLatch[2][2] = {{false, false}, {false, false}};
static bool  g_btlDownSaid[2] = {false, false};
// Battle clock crossing zero. The HUD timer at 0x08B24A70 counts DOWN in 60ths of a
// second (pause_battle.bin read 3646 = 60.7 s left; measured -1 = no time limit). A
// "Time up" line is honest ONLY on the positive-to-zero crossing; -1 stays silent.
static bool  g_btlTimerPrimed = false;
static bool  g_btlTimeUpSaid = false;
static int   g_btlTimerPrev = 0;

static void BattleResetWatch(void)
{
    g_btlAnnounced = false;
    g_btlTimerPrimed = false;
    g_btlTimeUpSaid = false;
    g_btlTimerPrev = 0;
    for (int i = 0; i < 2; i++) {
        g_btlHaveRatio[i] = false;
        g_btlBandLatch[i][0] = g_btlBandLatch[i][1] = false;
        g_btlDownSaid[i] = false;
    }
}

static bool BattleFrameWatch(void)
{
    BattleSnap b;
    if (!BattleRead(&b)) { BattleResetWatch(); return false; }
    char line[192];
    if (!g_btlAnnounced) {
        g_btlAnnounced = true;
        snprintf(line, sizeof line, "Battle. %s against %s.", b.name[0], b.name[1]);
        SayRaw(line, Priority::Normal, "dbzar-battle", nullptr);
    }
    // Battle clock: speak "Time up." once on a positive -> zero crossing. A fresh battle
    // primes the previous value silently, and no-time-limit (-1) never counts as zero.
    if (!g_btlTimerPrimed) {
        g_btlTimerPrimed = true;
        g_btlTimerPrev = b.timer;
        if (b.timer != -1 && b.timer <= 0) g_btlTimeUpSaid = true;
    } else {
        if (b.timer != -1 && b.timer > 0) g_btlTimeUpSaid = false;   // re-arm if restored
        if (!g_btlTimeUpSaid && g_btlTimerPrev > 0 &&
            b.timer != -1 && b.timer <= 0) {
            g_btlTimeUpSaid = true;
            SayRaw("Time up.", Priority::Normal, "dbzar-battle", nullptr);
        }
        g_btlTimerPrev = b.timer;
    }
    static const float kBands[2] = { 0.5f, 0.25f };
    static const char* kWords[2] = { "below half", "critical" };
    for (int i = 0; i < 2; i++) {
        if (b.maxHp[i] <= 0) continue;
        float r = (float) b.hp[i] / (float) b.maxHp[i];
        if (b.hp[i] <= 0) {
            // A KO is not a band crossing: latch the bands and let the down line speak.
            g_btlBandLatch[i][0] = g_btlBandLatch[i][1] = true;
            g_btlLastRatio[i] = 0.0f; g_btlHaveRatio[i] = true;
            if (!g_btlDownSaid[i]) {
                g_btlDownSaid[i] = true;
                SayRaw(i == 0 ? "You are down." : "Opponent is down.", Priority::Normal, "dbzar-battle", nullptr);
            }
            continue;
        }
        if (!g_btlHaveRatio[i]) {
            g_btlLastRatio[i] = r; g_btlHaveRatio[i] = true;
            for (int k = 0; k < 2; k++) g_btlBandLatch[i][k] = (r < kBands[k]);
            continue;
        }
        float was = g_btlLastRatio[i];
        g_btlLastRatio[i] = r;
        if (r > was) {
            for (int k = 0; k < 2; k++) if (r >= kBands[k] + 0.05f) g_btlBandLatch[i][k] = false;
            continue;
        }
        if (r == was) continue;
        int crossed = -1;
        for (int k = 0; k < 2; k++) {
            if (r < kBands[k]) {
                if (!g_btlBandLatch[i][k]) crossed = k;
                g_btlBandLatch[i][k] = true;
            }
        }
        if (crossed < 0) continue;
        snprintf(line, sizeof line, "%s %s.", i == 0 ? "You are" : "Opponent is", kWords[crossed]);
        SayRaw(line, Priority::Normal, "dbzar-battle", nullptr);
    }
    return true;
}

static bool BattleCmd(Command cmd)
{
    BattleSnap b;
    if (!BattleRead(&b)) return false;
    switch (cmd) {
        case Command::WhereAmI:
        case Command::Status:
        case Command::NextUnactedAlly:
            BattleSpeak(b, -1, Priority::High, nullptr);
            return true;
        case Command::NextEnemy:
            BattleSpeak(b, 1, Priority::High, nullptr);
            return true;
        case Command::PrevEnemy:
            BattleSpeak(b, 0, Priority::High, nullptr);
            return true;
        default:
            return false;
    }
}

// ---------------------------------------------------------------------------
// the post-battle RESULT screen reader
// ---------------------------------------------------------------------------
struct ResultSnap {
    int rank;                 // 1..5 = D, C, B, A, S
    int health, time, tech;   // stars 0..7
    int total;                // "Total" on the panel
    int prevTotal, award;     // totals before this battle and this battle's award
    int score, prevScore, battleScore;
};

static const char* ResultRankLetter(int rank)
{
    switch (rank) {
        case 5: return "S";
        case 4: return "A";
        case 3: return "B";
        case 2: return "C";
        case 1: return "D";
        default: return "?";
    }
}

/// True from the moment the result record is computed (the YOU WIN!! splash) until the
/// panel is dismissed (state goes back to 2 and the stars are cleared).
static bool ResultScreenUp(void)
{
    if (!InRam(RESULT_BASE, RESULT_BATTLE_SCORE_OFF + 4u)) return false;
    return RI32(RESULT_BASE + RESULT_STATE_OFF) == RESULT_STATE_SHOWN;
}

/// The RESULT panel itself. The total is only committed when the panel initializes: during
/// the YOU WIN!! splash the state is already 0x22 and the rank/stars are set, but Total still
/// equals the previous total, so the strict read waits for Total == prev + award.
static bool ResultRead(ResultSnap* o)
{
    memset(o, 0, sizeof *o);
    if (!ResultScreenUp()) return false;
    int rank = (int) R8(RESULT_BASE + RESULT_RANK_OFF);
    if (rank < 1 || rank > 5) return false;
    int h = (int) R8(RESULT_BASE + RESULT_STARS_OFF + 0u);
    int t = (int) R8(RESULT_BASE + RESULT_STARS_OFF + 1u);
    int c = (int) R8(RESULT_BASE + RESULT_STARS_OFF + 2u);
    if (h > 7 || t > 7 || c > 7) return false;
    int total = RI32(RESULT_BASE + RESULT_TOTAL_OFF);
    int prev  = RI32(RESULT_BASE + RESULT_PREV_TOTAL_OFF);
    int award = RI32(RESULT_BASE + RESULT_AWARD_OFF);
    if (total < 0 || total > 99999999) return false;
    if (prev < 0 || award < 0 || prev > 99999999 || award > 99999999) return false;
    if ((long long) prev + (long long) award != (long long) total) return false;
    o->rank = rank; o->health = h; o->time = t; o->tech = c;
    o->total = total; o->prevTotal = prev; o->award = award;
    o->score = RI32(RESULT_BASE + RESULT_SCORE_OFF);
    o->prevScore = RI32(RESULT_BASE + RESULT_PREV_SCORE_OFF);
    o->battleScore = RI32(RESULT_BASE + RESULT_BATTLE_SCORE_OFF);
    return true;
}

static void ResultStarsWord(int n, char* out, int cap)
{
    snprintf(out, cap, "%d %s", n, n == 1 ? "star" : "stars");
}

static void ResultSpeak(const ResultSnap& r, bool screenName, Priority prio, const char* key)
{
    char line[256], hs[16], ts[16], cs[16];
    ResultStarsWord(r.health, hs, sizeof hs);
    ResultStarsWord(r.time, ts, sizeof ts);
    ResultStarsWord(r.tech, cs, sizeof cs);
    if (screenName) {
        snprintf(line, sizeof line,
                 "Result. Rank %s. Time %s, Tech %s, Health %s. Zenie total %d, plus %d this battle.",
                 ResultRankLetter(r.rank), ts, cs, hs, r.total, r.award);
    } else {
        snprintf(line, sizeof line,
                 "Rank %s. Time %s, Tech %s, Health %s. Zenie total %d, plus %d this battle.",
                 ResultRankLetter(r.rank), ts, cs, hs, r.total, r.award);
    }
    SayRaw(line, prio, "dbzar-result", key);
}

static bool g_resultAnnounced = false;

static bool ResultFrameWatch(void)
{
    ResultSnap r;
    if (!ResultRead(&r)) { g_resultAnnounced = false; return false; }
    if (!g_resultAnnounced) {
        g_resultAnnounced = true;
        ResultSpeak(r, true, Priority::Normal, nullptr);
    }
    return true;
}

static bool ResultCmd(Command cmd)
{
    ResultSnap r;
    if (ResultRead(&r)) {
        switch (cmd) {
            case Command::WhereAmI:
            case Command::Status:
                ResultSpeak(r, true, Priority::High, nullptr);
                return true;
            case Command::NextEnemy:
            case Command::PrevEnemy:
                ResultSpeak(r, false, Priority::High, nullptr);
                return true;
            default:
                return false;
        }
    }
    if (!ResultScreenUp()) return false;
    // The YOU WIN!! splash: the record is computed but the panel is not up yet.
    switch (cmd) {
        case Command::WhereAmI:
        case Command::Status:
            SayRaw("Victory screen.", Priority::High, "dbzar-result", nullptr);
            return true;
        default:
            return false;
    }
}

// ---------------------------------------------------------------------------
// field text, health and timer reads (the field-mode remainder)
// ---------------------------------------------------------------------------
/// Is `ptrAddr` a loaded '!MSG' container? Checks the magic, the count and both pointer
/// arrays. A container that has not been loaded yet reads 0 and fails closed.
static bool MsgContainer(uint32_t ptrAddr, uint32_t* out)
{
    uint32_t c = R32(ptrAddr);
    if (!InRam(c, 0x1C) || R32(c) != MSG_MAGIC) return false;
    int cnt = (int) R16(c + 0x12);
    if (cnt <= 0 || cnt > 4096) return false;
    uint32_t p14 = R32(c + 0x14), p18 = R32(c + 0x18);
    if (!InRam(p14, (uint32_t) cnt * 4u) || !InRam(p18, (uint32_t) cnt * 4u)) return false;
    if (out) *out = c;
    return true;
}
static int MsgCount(uint32_t c) { return (int) R16(c + 0x12); }

static bool MsgName(uint32_t c, int idx, char* out, int cap)
{
    out[0] = 0;
    if (idx < 0 || idx >= MsgCount(c)) return false;
    uint32_t p14 = R32(c + 0x14);
    uint32_t np = R32(p14 + (uint32_t) idx * 4u);
    if (!InRam(np, 4)) return false;
    int n = 0;
    for (int k = 0; k < 80 && n < cap - 1; k++) {
        uint8_t ch = R8(np + (uint32_t) k);
        if (!ch) break;
        out[n++] = (char) ch;
    }
    out[n] = 0;
    return n > 0;
}

/// The container strings are the game's printf templates: the mission/clear conditions arrive
/// wrapped in double quotes and use "%%" for a literal percent. Strip and fold those so the
/// spoken words are the game's words, not printf syntax.
static void CleanMsgText(char* s)
{
    int len = (int) strlen(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '"')) s[--len] = 0;
    int start = 0;
    while (s[start] == ' ' || s[start] == '"') start++;
    if (start > 0) memmove(s, s + start, (size_t)(len - start + 1));
    char* w = s;
    for (const char* r = s; *r; r++) {
        if (r[0] == '%' && r[1] == '%') { *w++ = '%'; r++; }
        else *w++ = *r;
    }
    *w = 0;
}

/// Entry `idx`'s UTF-16 text from a loaded container.
static bool MsgText(uint32_t c, int idx, char* out, int cap)
{
    out[0] = 0;
    if (idx < 0 || idx >= MsgCount(c)) return false;
    uint32_t p18 = R32(c + 0x18);
    uint32_t tp = R32(p18 + (uint32_t) idx * 4u);
    if (!InRam(tp, 2)) return false;
    DecodeUtf16Text(tp, out, cap);
    CleanMsgText(out);
    return out[0] != 0;
}

static bool CityNameText(int nameId, char* out, int cap)
{
    out[0] = 0;
    uint32_t c;
    if (nameId < 0) return false;
    if (!MsgContainer(AR_MSG_CITY_PTR, &c)) return false;
    return MsgText(c, nameId, out, cap);
}

/// The spoken name of a city: the game's own name when the loaded container answers, else
/// the old positional fallback ("City N"). Never a guess.
static void CityLabel(int slot, int nameId, char* out, int cap)
{
    char nm[72];
    if (CityNameText(nameId, nm, sizeof nm) && nm[0]) snprintf(out, cap, "%s", nm);
    else                                              snprintf(out, cap, "City %d", slot + 1);
}

/// The current field's mission id (0..23) and chain step (0..2), from the game's own
/// selector inputs: the field slot at 0x08A85160 and its 38-byte slot->mission-id table at
/// 0x089B1ACF. Refuses on an out-of-range slot or a sentinel id (255 / 24).
static bool MissionIdForSlot(int* outId, int* outStep)
{
    if (!InRam(AR_SLOT_TABLE, AR_SLOT_TABLE_LEN)) return false;
    int slot = RI32(AR_MISSION_SLOT);
    if (slot < 0 || slot >= AR_SLOT_TABLE_LEN) return false;
    int id = (int) R8(AR_SLOT_TABLE + (uint32_t) slot);
    if (id < 0 || id > AR_MISSION_ID_MAX) return false;
    int step = RI32(AR_MISSION_STEP);
    if (step < 0 || step > 2) step = 0;
    if (outId) *outId = id;
    if (outStep) *outStep = step;
    return true;
}

/// MSG_AR_MISSION_<chapter>_<variant> from the loaded mission container. `chapter` is the
/// 1-based chapter number (chapter 1 = index 0).
static bool MissionText(int chapterNo, int variant, char* out, int cap)
{
    out[0] = 0;
    uint32_t c;
    if (!MsgContainer(AR_MSG_MISSION_PTR, &c)) return false;
    char want[40];
    snprintf(want, sizeof want, "MSG_AR_MISSION_%02d_%02d", chapterNo, variant);
    int n = MsgCount(c);
    for (int k = 0; k < n; k++) {
        char nm[64];
        if (!MsgName(c, k, nm, sizeof nm)) continue;
        if (strcmp(nm, want) == 0) return MsgText(c, k, out, cap);
    }
    return false;
}

/// MSG_AR_CLEAR_<nn> by container index (not by name: entry 07's name carries a fullwidth
/// digit, so the index is the reliable key).
static bool ClearText(int id, char* out, int cap)
{
    out[0] = 0;
    uint32_t c;
    if (id < 0) return false;
    if (!MsgContainer(AR_MSG_CLEAR_PTR, &c)) return false;
    if (id >= MsgCount(c)) return false;
    return MsgText(c, id, out, cap);
}

// ---------------------------------------------------------------------------
// story cutscene dialogue (Another Road story scenes)
// ---------------------------------------------------------------------------
// WHAT IS VERIFIED LIVE (PPSSPP, ULUS10234, 2026-12-24):
//   STORY_CONT_PTR (0x08AB7C0C) holds the base of the ACTIVE story #MSG container while a
//   story scene plays (measured: 0x08BA2340, 27 entries MSG_AR_001_04_000..026 while the
//   scene's dialogue boxes were on screen; the 4 earlier screen-verified lines belong to the
//   same container family), and 0 in field play, a battle, a menu or after the scene unloads.
//   The container is the same '!MSG' layout the rest of the game uses: count at +0x12,
//   name-pointer array at +0x14, UTF-16LE text-pointer array at +0x18. Every entry name is
//   MSG_AR_<chapter>_<scene>_<line>, and the entries are the scene's lines in play order.
//
// WHICH LINE THE GAME IS SHOWING — SOLVED via the story line counter (2026-12-24):
//   STORY_LINE_PTR (0x08B4B6AC = static 0x0C7B5C + relocation 0x08A83B50) is a static
//   pointer word whose value points at the current scene's line index word (measured
//   0x09AF0080 while chapter 1 scene 001_04 was loaded). LIVE: that word read 0 at scene
//   start and on re-entry, 1, 21, 22, 23 ... matching the dialogue box on screen, stepped
//   one per advance, read 27 (= container count) after the last line, and reset to 0 when
//   the scene was re-entered from Stage Select. The adapter reads it every frame (pointer
//   and range checked against the container count) and speaks each new line as the game
//   advances; the reader cursor follows it. Next/Previous item preview adjacent lines, the
//   re-read key repeats the current line, WhereAmI/Status give position + line. If the
//   counter is unreadable or out of range the reader falls back to its OWN position
//   ("Story scene." plus line 1, stepped by the reader keys).
//   History: a READ data breakpoint on the container's text-pointer array fires at the
//   engine lookup (FUN_000d9c54(name, NULL) <- FUN_000cf870 <- VM dispatch) with the index
//   in s1 at the halt, and the name = [VM+0x20] + *([VM+0x2c]); the VM context is transient,
//   which is why the persistent line counter above is the tracking source.
// Speaker names are NOT mapped, so lines are spoken plain ("line"), not "Speaker: line" —
// the container carries no speaker field and no portrait map is pinned.
//
// READ-ONLY: only reads. Never writes RAM.
constexpr int STORY_MAX_LINES = 256;
static uint32_t g_storyBase = 0;
static int      g_storyCount = 0;
static int      g_storyIndex = -1;    // reader cursor (synced to the live line when tracked)
static bool     g_storyLive = false;
static bool     g_storyAnnounced = false;
static bool     g_storyAuto = false;  // live line counter readable and in range
static int      g_storyAutoIdx = -1;  // last live index seen/spoken (-1 none, == count past end)

/// MSG_AR_<digits>_<digits>_<digits> — a story cutscene line (excludes MSG_AR_CLEAR_*, CITY_*,
/// FIELDPLAY_*, MISSION_*, AFBT_*, CHPTSEL_*, which share the MSG_AR_ prefix).
static bool StoryNameIsLine(const char* nm)
{
    if (!nm || strncmp(nm, "MSG_AR_", 7) != 0) return false;
    const char* p = nm + 7;
    int d = 0;
    while (*p >= '0' && *p <= '9') { p++; d++; }
    if (d == 0 || *p != '_') return false;
    p++; d = 0;
    while (*p >= '0' && *p <= '9') { p++; d++; }
    if (d == 0 || *p != '_') return false;
    p++; d = 0;
    while (*p >= '0' && *p <= '9') { p++; d++; }
    return d > 0 && *p == 0;
}

/// Validate a candidate story container: magic, count, both pointer arrays and every entry
/// name as a scene line, and every text pointer inside RAM. Fails closed on anything else.
static bool StoryContainerValid(uint32_t base, int* outCount)
{
    if (!InRam(base, 0x1C)) return false;
    if (R32(base) != MSG_MAGIC) return false;
    int cnt = (int) R16(base + 0x12);
    if (cnt <= 0 || cnt > STORY_MAX_LINES) return false;
    uint32_t p14 = R32(base + 0x14), p18 = R32(base + 0x18);
    if (!InRam(p14, (uint32_t) cnt * 4u) || !InRam(p18, (uint32_t) cnt * 4u)) return false;
    for (int k = 0; k < cnt; k++) {
        char nm[48];
        if (!MsgName(base, k, nm, sizeof nm)) return false;
        if (!StoryNameIsLine(nm)) return false;
        if (!InRam(R32(p18 + (uint32_t) k * 4u), 2)) return false;
    }
    if (outCount) *outCount = cnt;
    return true;
}

/// Decode a story line's UTF-16LE text to UTF-8 speech. The game's own line breaks fold to a
/// single space; control units are dropped; the ellipsis glyph (U+2026) and the registered
/// mark the game appends to names are dropped so a "……" line reads as empty and is SKIPPED
/// rather than spoken; any other non-ASCII unit is UTF-8 encoded (non-English lines stay
/// intelligible rather than turning into question marks).
static void StoryDecodeText(uint32_t addr, char* out, int cap)
{
    int n = 0;
    if (!out || cap <= 0) return;
    out[0] = 0;
    for (int k = 0; k < 300 && n < cap - 1; k++) {
        uint16_t ch = R16(addr + (uint32_t) k * 2u);
        if (ch == 0) break;
        if (ch == '\n' || ch == '\r' || ch == '\t' || ch == ' ') {
            if (n > 0 && out[n - 1] != ' ') out[n++] = ' ';
            continue;
        }
        if (ch == 0x2026 || ch == 0xAE) {          // ellipsis / registered mark
            if (n > 0 && out[n - 1] != ' ') out[n++] = ' ';
            continue;
        }
        if (ch < 0x20 || (ch >= 0xD800 && ch <= 0xDFFF)) continue;  // controls / surrogates
        if (ch < 0x7F) { out[n++] = (char) ch; continue; }
        if (n + 3 >= cap) break;
        if (ch < 0x800) {
            out[n++] = (char)(0xC0 | (ch >> 6));
            out[n++] = (char)(0x80 | (ch & 0x3F));
        } else {
            out[n++] = (char)(0xE0 | (ch >> 12));
            out[n++] = (char)(0x80 | ((ch >> 6) & 0x3F));
            out[n++] = (char)(0x80 | (ch & 0x3F));
        }
    }
    while (n > 0 && out[n - 1] == ' ') n--;
    out[n] = 0;
}

/// Entry `idx`'s spoken text from the story container at `base`. Empty/control strings return
/// false (the caller skips them) — a "……" line is not spoken as nothing or as punctuation.
static bool StoryLineText(uint32_t base, int idx, char* out, int cap)
{
    out[0] = 0;
    if (idx < 0 || !InRam(base, 0x1Cu)) return false;
    int cnt = (int) R16(base + 0x12);
    if (idx >= cnt) return false;
    uint32_t p18 = R32(base + 0x18);
    uint32_t tp = R32(p18 + (uint32_t) idx * 4u);
    if (!InRam(tp, 2)) return false;
    StoryDecodeText(tp, out, cap);
    return out[0] != 0;
}

static int StoryNextNonEmpty(uint32_t base, int count, int from)
{
    char t[400];
    for (int i = from; i < count; i++)
        if (StoryLineText(base, i, t, sizeof t)) return i;
    return -1;
}

static int StoryPrevNonEmpty(uint32_t base, int count, int from)
{
    char t[400];
    for (int i = from; i >= 0; i--)
        if (StoryLineText(base, i, t, sizeof t)) return i;
    return -1;
}

/// Speak the line at `idx` from the live scene. `dedup` keys the line to its scene+index so
/// the automatic scene announcement can never re-speak; player-stepped lines are High and
/// keyless (the player asked, so they hear it even if it repeats the previous text, as
/// lines 8 and 10 "KIBITO!" do).
static void StorySpeakIndex(int idx, Priority prio, bool dedup)
{
    if (!g_storyLive || !g_storyBase || idx < 0 || idx >= g_storyCount) return;
    char text[400];
    if (!StoryLineText(g_storyBase, idx, text, sizeof text)) return;
    char key[64];
    const char* k = nullptr;
    if (dedup) {
        snprintf(key, sizeof key, "dbzar-story:%08X:%d", (unsigned) g_storyBase, idx);
        k = key;
    }
    SayRaw(text, prio, "dbzar-story", k);
}

/// The game's current line index from its own story line counter, or false when the counter
/// is unreadable or out of range. `count` itself is accepted (the game sets it past the last
/// line when the scene finishes); the caller decides whether to speak.
static bool StoryLiveIndex(int count, int* outIdx)
{
    uint32_t p = R32(STORY_LINE_PTR);
    if (!InRam(p, 4)) return false;
    int idx = RI32(p);
    if (idx < 0 || idx > count) return false;
    if (outIdx) *outIdx = idx;
    return true;
}

static void StoryResetState(void)
{
    g_storyBase = 0; g_storyCount = 0; g_storyIndex = -1;
    g_storyLive = false; g_storyAnnounced = false;
    g_storyAuto = false; g_storyAutoIdx = -1;
}

static void StoryAnnounceScene(void)
{
    char key[64];
    snprintf(key, sizeof key, "dbzar-story-head:%08X", (unsigned) g_storyBase);
    SayRaw("Story scene.", Priority::Normal, "dbzar-story-head", key);
    if (g_storyAuto) {
        // Tracked: the game's own counter names the line showing right now (0 at scene start;
        // == count means the scene is past its last line, so nothing is spoken here).
        if (g_storyIndex >= 0 && g_storyIndex < g_storyCount)
            StorySpeakIndex(g_storyIndex, Priority::Normal, true);
    } else {
        // Untracked fallback: read from line 1 and let the reader keys step.
        int idx = StoryNextNonEmpty(g_storyBase, g_storyCount, 0);
        if (idx >= 0) {
            g_storyIndex = idx;
            StorySpeakIndex(idx, Priority::Normal, true);
        }
    }
    g_storyAnnounced = true;
}

/// Sync reader state with the live story container. Returns 0 = no story container on screen
/// (not ours; other readers/menus proceed), 1 = a story container pointer is present but the
/// container does not validate (refuse honestly), 2 = a live scene. `frame` is true only from
/// OnFrame: it announces "Story scene." once per scene and speaks a new line whenever the
/// game's line counter moves. Command/diagnostic callers pass false so they never cause
/// speech of their own.
static int StorySync(bool frame)
{
    uint32_t raw = R32(STORY_CONT_PTR);
    bool storyGate = InAnotherRoad() && !FieldIsLive() && RI32(BTL_HUD_STATE) != BTL_HUD_READY;
    uint32_t c = storyGate ? raw : 0;
    int cnt = 0;
    bool ok = c != 0 && StoryContainerValid(c, &cnt);
    if (!ok) {
        bool hadPtr = storyGate && raw != 0;
        g_storyLive = false; g_storyBase = 0; g_storyCount = 0;
        g_storyIndex = -1; g_storyAnnounced = false;
        g_storyAuto = false; g_storyAutoIdx = -1;
        return hadPtr ? 1 : 0;
    }
    if (!g_storyLive || g_storyBase != c) {
        g_storyBase = c; g_storyCount = cnt; g_storyIndex = -1;
        g_storyLive = true; g_storyAnnounced = false;
        g_storyAuto = false; g_storyAutoIdx = -1;
        int live = -1;
        if (StoryLiveIndex(cnt, &live)) {
            g_storyAuto = true;
            g_storyAutoIdx = live;
            if (live < cnt) g_storyIndex = live;
        }
        if (frame) StoryAnnounceScene();
        return 2;
    }
    if (frame) {
        int live = -1;
        if (StoryLiveIndex(cnt, &live)) {
            g_storyAuto = true;
            if (live != g_storyAutoIdx) {
                g_storyAutoIdx = live;
                if (live < cnt) {
                    g_storyIndex = live;
                    StorySpeakIndex(live, Priority::Normal, true);
                }
            }
        } else {
            g_storyAuto = false;       // lost trust: fall back to the reader position
        }
        if (!g_storyAnnounced) StoryAnnounceScene();
    }
    return 2;
}

/// Cheap peek for Ready(): container present and valid (uses the cached scene when it is the
/// same base, so a UI polling Ready does not re-validate the name table every poll).
static bool StoryPeekLive(void)
{
    if (!InAnotherRoad() || FieldIsLive() || RI32(BTL_HUD_STATE) == BTL_HUD_READY) return false;
    uint32_t c = R32(STORY_CONT_PTR);
    if (!c) return false;
    if (g_storyLive && g_storyBase == c) return true;
    int cnt = 0;
    return StoryContainerValid(c, &cnt);
}

/// Per-frame story watch. Returns true when a story scene (or an unreadable story container)
/// owns the screen so the menu watch does not run.
static bool StoryFrameWatch(void)
{
    return StorySync(true) != 0;
}

/// Story-scene commands. WhereAmI/Status speak the position and the current line; the re-read
/// key repeats the current line; Next/Previous item step through the scene's lines without
/// wrapping (past the end / before the start is an honest refusal, never a repeat).
static bool StoryCmd(Command cmd)
{
    if (!g_host) return false;
    int st = StorySync(false);
    if (st == 0) return false;
    if (st == 1) {
        switch (cmd) {
            case Command::WhereAmI: case Command::Status:
            case Command::NextUnactedAlly: case Command::MenuNext: case Command::MenuPrev:
                SayRaw("Story text not readable.", Priority::High, "dbzar-story", nullptr);
                g_storyAnnounced = true;
                return true;
            default:
                return false;
        }
    }
    // Tracked and the game reports past the last line: refuse rather than read a stale line.
    if (g_storyAuto && g_storyAutoIdx >= g_storyCount) {
        switch (cmd) {
            case Command::WhereAmI: case Command::Status:
            case Command::NextUnactedAlly: case Command::MenuNext:
                SayRaw("End of story scene.", Priority::High, "dbzar-story", nullptr);
                g_storyAnnounced = true;
                return true;
            default:
                break;
        }
    }
    switch (cmd) {
        case Command::WhereAmI:
        case Command::Status: {
            if (g_storyIndex < 0) {
                int idx = StoryNextNonEmpty(g_storyBase, g_storyCount, 0);
                if (idx >= 0) g_storyIndex = idx;
            }
            char pos[64];
            if (g_storyIndex >= 0)
                snprintf(pos, sizeof pos, "Story scene, line %d of %d.", g_storyIndex + 1, g_storyCount);
            else
                snprintf(pos, sizeof pos, "Story scene, %d lines.", g_storyCount);
            SayRaw(pos, Priority::High, "dbzar-story-pos", nullptr);
            if (g_storyIndex >= 0) StorySpeakIndex(g_storyIndex, Priority::High, false);
            g_storyAnnounced = true;
            return true;
        }
        case Command::NextUnactedAlly: {
            if (g_storyIndex < 0) {
                int idx = StoryNextNonEmpty(g_storyBase, g_storyCount, 0);
                if (idx >= 0) { g_storyIndex = idx; StorySpeakIndex(idx, Priority::High, false); }
                else SayRaw("Story scene has no readable lines.", Priority::High, "dbzar-story", nullptr);
            } else {
                StorySpeakIndex(g_storyIndex, Priority::High, false);
            }
            g_storyAnnounced = true;
            return true;
        }
        case Command::MenuNext: {
            int from = g_storyIndex < 0 ? 0 : g_storyIndex + 1;
            int idx = StoryNextNonEmpty(g_storyBase, g_storyCount, from);
            if (idx < 0) {
                SayRaw("End of story scene.", Priority::High, "dbzar-story", nullptr);
            } else {
                g_storyIndex = idx;
                StorySpeakIndex(idx, Priority::High, false);
            }
            g_storyAnnounced = true;
            return true;
        }
        case Command::MenuPrev: {
            int from = g_storyIndex < 0 ? g_storyCount - 1 : g_storyIndex - 1;
            int idx = StoryPrevNonEmpty(g_storyBase, g_storyCount, from);
            if (idx < 0) {
                SayRaw("Start of story scene.", Priority::High, "dbzar-story", nullptr);
            } else {
                g_storyIndex = idx;
                StorySpeakIndex(idx, Priority::High, false);
            }
            g_storyAnnounced = true;
            return true;
        }
        default:
            return false;
    }
}

static bool FieldTick(int* out)
{
    if (!FieldIsLive()) return false;
    int t = RI32(AR_STATE + AR_TICK);
    if (t < 0 || t > 3600000) return false;
    if (out) *out = t;
    return true;
}

/// The mission's countdown limit in seconds, or false when the mission is untimed. The HUD
/// timer (FUN_00022df4) and the result screen (FUN_0002e900) both read `**(int**)(AR+0x6F4)`.
static bool FieldTimeLimitSec(int* out)
{
    if (!FieldIsLive()) return false;
    uint32_t p = R32(AR_STATE + AR_TIME_PTR);
    if (!InRam(p, 4)) return false;
    int lim = RI32(p);
    if (lim <= 0 || lim > 3600) return false;
    if (out) *out = lim;
    return true;
}

/// Seconds left on the mission clock, or -1 when there is no timer (or the field is not
/// live). Remaining frames = limit*60 - tick, clamped at 0, exactly as the game computes it.
static int FieldSecondsLeft(void)
{
    int tick = 0, lim = 0;
    if (!FieldTick(&tick) || !FieldTimeLimitSec(&lim)) return -1;
    int rem = lim * 60 - tick;
    if (rem < 0) rem = 0;
    return rem / 60;
}

/// "45 seconds left." / "1 minute 5 seconds left." / "Time is up."
static void FormatSecondsLeft(int secs, char* out, int cap)
{
    if (secs <= 0) { snprintf(out, cap, "Time is up."); return; }
    if (secs >= 60) {
        int m = secs / 60, sec = secs % 60;
        if (sec) snprintf(out, cap, "%d %s %d seconds left.", m, m == 1 ? "minute" : "minutes", sec);
        else     snprintf(out, cap, "%d %s left.", m, m == 1 ? "minute" : "minutes");
    } else {
        snprintf(out, cap, "%d seconds left.", secs);
    }
}

/// Entity field health: current/max from +0x5C/+0x60 (ints, written by FUN_0001964c), and
/// the character id from +0x44 for the spoken name. Fails closed on an unused slot or a
/// nonsense max (0, negative, absurd).
static bool ReadEntHealth(int slot, int* cur, int* max, int* charId)
{
    if (slot < 0 || slot >= ENT_COUNT) return false;
    uint32_t b = ENT_BASE + (uint32_t) slot * ENT_STRIDE;
    if (!InRam(b, ENT_STRIDE)) return false;
    if (RI32(b + ENT_TEAM) == -1) return false;
    int mx = RI32(b + ENT_HP_MAX);
    int cu = RI32(b + ENT_HP);
    if (mx <= 0 || mx > 1000000) return false;
    if (cu < 0) cu = 0;
    if (cu > mx) cu = mx;
    if (cur) *cur = cu;
    if (max) *max = mx;
    if (charId) *charId = RI32(b + ENT_CHAR);
    return true;
}
static int EntPct(int cur, int max) { return max > 0 ? (int)((float) cur / (float) max * 100.0f + 0.5f) : -1; }

static bool EntityAt(int i, float* x, float* y, float* z, int* team);

/// Senzu Beans left for one side: the entity slot comes from that side's HUD plate
/// (0x08A8ADE0 + side*0xC, side 0 = player / 1 = enemy) and the count from entity +0x68.
/// Fails closed: an out-of-range plate slot, an unused entity, or a nonsense count says so
/// instead of naming a number.
static bool ReadSenzu(int side, int* out)
{
    if (side < 0 || side > 1) return false;
    uint32_t plate = AR_SIDE_PLATE + (uint32_t) side * AR_PLATE_STRIDE;
    if (!InRam(plate, AR_PLATE_STRIDE)) return false;
    int slot = RI32(plate + AR_PLATE_SLOT);
    if (slot < 0 || slot >= ENT_COUNT) return false;
    if (!EntityAt(slot, nullptr, nullptr, nullptr, nullptr)) return false;
    uint32_t b = ENT_BASE + (uint32_t) slot * ENT_STRIDE;
    int n = RI32(b + ENT_SENZU);
    if (n < 0 || n > 99) return false;
    if (out) *out = n;
    return true;
}

static void FormatSenzu(int n, char* out, int cap)
{
    if (n <= 0)      snprintf(out, cap, "No Senzu beans left.");
    else if (n == 1) snprintf(out, cap, "1 Senzu bean left.");
    else             snprintf(out, cap, "%d Senzu beans left.", n);
}

/// Spoken name for a field entity: the roster name for the character id when the roster
/// table answers (live: id 23 = "Future Trunks", id 21 = "Dabura"), else a positional
/// fallback. `enemyOrdinal` / `allyOrdinal` are 1-based within the ring ordering when known.
static void EntLabel(int slot, int charId, int enemyOrdinal, int allyOrdinal, char* out, int cap)
{
    out[0] = 0;
    if (charId > 0) {
        char nm[48];
        if (RosterName(charId, nm, sizeof nm) && nm[0]) { snprintf(out, cap, "%s", nm); return; }
    }
    if (slot >= FIELD_SIDE_PLAYER_SLOTS)
        snprintf(out, cap, "Enemy %d", enemyOrdinal > 0 ? enemyOrdinal : (slot - FIELD_SIDE_PLAYER_SLOTS + 1));
    else if (allyOrdinal > 0)
        snprintf(out, cap, "Ally %d", allyOrdinal);
    else
        snprintf(out, cap, "You");
}

// ---------------------------------------------------------------------------
// city reads
// ---------------------------------------------------------------------------
struct CityInfo {
    int   slot;        // 0..4
    bool  present;     // id != 0
    float x, y, z;
    int   cur, max, pct;
    int   nameId;      // city +0x04, index into MSG_AR_CITY
};

static bool ReadCity(int i, CityInfo* out)
{
    if (i < 0 || i >= CITY_COUNT) return false;
    uint32_t b = CITY_BASE + (uint32_t) i * CITY_STRIDE;
    if (!InRam(b, CITY_STRIDE)) return false;
    out->slot = i;
    // ⛔ "PRESENT" IS NOT `id != 0`. MEASURED LIVE in a real stage: cities in play carry id
    // 0x0000, 0x0000, 0x0000 (all of them), and the EMPTY slots carry 0xFFFF with cur 0,
    // max 0 and radius 0. So the id is a validity PAIR, not a truthiness test: 0xFFFF means
    // empty. The capacity is what proves a city exists, and that is also what the percentage
    // is computed from -- so read it once and use it for both.
    uint16_t id = R16(b + CITY_ID);
    out->present = (id != 0xFFFF) && (RI32(b + CITY_MAX) > 0);
    out->x = RF32(b + CITY_X);
    out->y = RF32(b + CITY_Y);
    out->z = RF32(b + CITY_Z);
    out->cur = RI32(b + CITY_CUR);
    out->max = RI32(b + CITY_MAX);
    out->nameId = RI32(b + CITY_NAME_ID);
    out->pct = (out->max > 0) ? (int) ((((float) out->cur) / (float) out->max) * 100.0f + 0.5f) : -1;
    return true;
}

// ---------------------------------------------------------------------------
// entity reads (the player's own row included)
// ---------------------------------------------------------------------------
static bool EntityAt(int i, float* x, float* y, float* z, int* team)
{
    if (i < 0 || i >= ENT_COUNT) return false;
    uint32_t b = ENT_BASE + (uint32_t) i * ENT_STRIDE;
    if (!InRam(b, ENT_STRIDE)) return false;
    int t = RI32(b + ENT_TEAM);
    if (team) *team = t;
    if (t == -1) return false;
    if (x) *x = RF32(b + 0x00);
    if (y) *y = RF32(b + 0x04);
    if (z) *z = RF32(b + 0x08);
    return true;
}

/// The game's own side split: slots 0..2 are the player side, 3..0x24 the enemy side
/// (FUN_0001946c / FUN_0001964c walk exactly those two ranges). The team word is NOT the
/// split: on a live field the player (slot 0) reads team 0 and Dabura (slot 3) team 1.
static int PlayerSlot(void)
{
    for (int i = 0; i < FIELD_SIDE_PLAYER_SLOTS; i++) {
        int t = 0;
        if (EntityAt(i, nullptr, nullptr, nullptr, &t)) return i;
    }
    return -1;
}

/// The player is the first live entity in the player-side slots (0..2). The sides are the
/// game's own slot ranges (FUN_0001946c / FUN_0001964c); the team word is not the split.
static bool PlayerPos(float* x, float* z)
{
    int s = PlayerSlot();
    if (s < 0) return false;
    return EntityAt(s, x, nullptr, z, nullptr);
}

/// Same as PlayerPos, plus the player's ALTITUDE (entity +0x04). The cue needs all
/// three components: Another Road is 3D flight, and without y a city 450 units below
/// reads exactly like one at eye level.
static bool PlayerPos3(float* x, float* y, float* z)
{
    int s = PlayerSlot();
    if (s < 0) return false;
    return EntityAt(s, x, y, z, nullptr);
}

/// Count live entities on each side. -1 slots are skipped, so an empty map reads 0/0
/// rather than 37. Sides by slot range: 0..2 player side, 3..0x24 enemy side.
static void CountSides(int* players, int* enemies)
{
    int p = 0, e = 0;
    for (int i = 0; i < ENT_COUNT; i++) {
        int t = 0;
        if (!EntityAt(i, nullptr, nullptr, nullptr, &t)) continue;
        if (i >= FIELD_SIDE_PLAYER_SLOTS) e++; else p++;
    }
    if (players) *players = p;
    if (enemies) *enemies = e;
}

/// Cities that exist, collected in slot order.
static int CollectCities(CityInfo* out)
{
    int n = 0;
    for (int i = 0; i < CITY_COUNT; i++) if (ReadCity(i, &out[n])) n++;
    return n;
}

// ---------------------------------------------------------------------------
// the target ring
// ---------------------------------------------------------------------------

/// One selectable target: what it is, where it is, and the one line that names it.
struct Target {
    int   kind;
    int   slot;
    float x, y, z;
    char  label[64];
};

/// THE RING'S ORDER, per kind. This is not cosmetic -- it decides what the player hears
/// first, so each kind is ordered by the reason you would walk it:
///   * enemies -- NEAREST FIRST. The radar's whole job is to point at the closest threat,
///     and the player asked for exactly that ("it keeps beeping toward the nearest enemy").
///     Nearest-first also makes the ring's default selection and the cue's no-selection
///     fallback the SAME answer, instead of two behaviours that can disagree.
///   * cities  -- WORST HEALTH FIRST. You walk the city list to find what is about to fall.
///   * allies  -- NEAREST FIRST. You walk allies to hand one a Senzu, so the closest is the
///     one you can actually reach.
/// `out` may be null with cap 0, which asks only for the count -- that is how the ring finds
/// its own boundaries, and it must therefore still count.
static int CollectTargets(int kind, Target* out, int cap)
{
    if (!FieldIsLive()) return 0;
    float px = 0, pz = 0;
    bool havePlayer = PlayerPos(&px, &pz);

    // Gather slot, distance, and the two label halves, then order.
    struct Raw { int slot; float x, y, z, d; int pct; int nameId; int charId; };
    Raw raw[ENT_COUNT];
    int n = 0;
    int pslot = (kind == KindAlly) ? PlayerSlot() : -1;

    if (kind == KindEnemy || kind == KindAlly) {
        for (int i = 0; i < ENT_COUNT; i++) {
            int t = 0;
            float x, y, z;
            if (!EntityAt(i, &x, &y, &z, &t)) continue;
            bool enemySide = (i >= FIELD_SIDE_PLAYER_SLOTS);
            if (kind == KindEnemy && !enemySide) continue;
            if (kind == KindAlly && (enemySide || i == pslot)) continue;
            raw[n].slot = i; raw[n].x = x; raw[n].y = y; raw[n].z = z;
            raw[n].nameId = -1;
            {
                int cur = 0, mx = 0, cid = 0;
                raw[n].pct = ReadEntHealth(i, &cur, &mx, &cid) ? EntPct(cur, mx) : -1;
                raw[n].charId = cid;
            }
            raw[n].d = havePlayer ? sqrtf((x - px) * (x - px) + (z - pz) * (z - pz)) : (float) n;
            n++;
        }
    } else if (kind == KindCity) {
        CityInfo cities[CITY_COUNT];
        int nc = CollectCities(cities);
        for (int i = 0; i < nc; i++) {
            if (!cities[i].present) continue;
            raw[n].slot = cities[i].slot; raw[n].x = cities[i].x; raw[n].y = cities[i].y; raw[n].z = cities[i].z;
            raw[n].pct = cities[i].pct; raw[n].nameId = cities[i].nameId; raw[n].charId = 0;
            raw[n].d = havePlayer
                     ? sqrtf((cities[i].x - px) * (cities[i].x - px) + (cities[i].z - pz) * (cities[i].z - pz))
                     : (float) n;
            n++;
        }
    } else {
        return 0;
    }

    // Insertion sort. Cities by health ascending; enemies and allies by distance ascending.
    for (int i = 1; i < n; i++) {
        Raw v = raw[i]; int j = i - 1;
        if (kind == KindCity) {
            while (j >= 0 && raw[j].pct > v.pct) { raw[j + 1] = raw[j]; j--; }
        } else {
            while (j >= 0 && raw[j].d > v.d) { raw[j + 1] = raw[j]; j--; }
        }
        raw[j + 1] = v;
    }

    for (int i = 0; i < n && i < cap; i++) {
        out[i].kind = kind; out[i].slot = raw[i].slot; out[i].x = raw[i].x; out[i].y = raw[i].y; out[i].z = raw[i].z;
        char base[48];
        if (kind == KindCity) {
            CityLabel(raw[i].slot, raw[i].nameId, base, sizeof base);
            snprintf(out[i].label, sizeof out[i].label, "%s, %d percent", base, BucketPct(raw[i].pct));
        } else {
            EntLabel(raw[i].slot, raw[i].charId, kind == KindEnemy ? i + 1 : 0,
                     kind == KindAlly ? i + 1 : 0, base, sizeof base);
            if (raw[i].pct >= 0)
                snprintf(out[i].label, sizeof out[i].label, "%s, %d percent", base, BucketPct(raw[i].pct));
            else
                snprintf(out[i].label, sizeof out[i].label, "%s", base);
        }
    }
    return n;
}

/// The currently selected target, or false when the ring has nothing (which is a real
/// state: an empty map, or a kind with no members right now).
static bool CurrentTarget(Target* out)
{
    Target list[ENT_COUNT];
    int n = CollectTargets(g_ringKind, list, ENT_COUNT);
    if (n == 0) return false;
    if (g_ringIndex >= n) g_ringIndex = n - 1;
    if (g_ringIndex < 0) g_ringIndex = 0;
    *out = list[g_ringIndex];
    return true;
}

/// Step the ring by `dir` (+1 / -1). Moving past the end of one KIND walks into the next
/// kind, which is what makes this ONE ring rather than three lists: enemies -> cities ->
/// allies -> enemies. A kind with no members is skipped rather than stopping the walk.
static void RingStep(int dir)
{
    for (int hops = 0; hops < 8; hops++) {
        if (dir > 0) g_ringIndex++;
        else         g_ringIndex--;
        int count = CollectTargets(g_ringKind, nullptr, 0);
        if (count > 0 && g_ringIndex >= 0 && g_ringIndex < count) return;   // still inside this kind
        // Walked off this kind: move to the next one that HAS members, skipping empty kinds
        // rather than stopping the walk (an empty kind must not be a dead end).
        if (dir > 0) {
            g_ringKind = (g_ringKind % 3) + 1;
            g_ringIndex = 0;
        } else {
            g_ringKind = (g_ringKind == KindEnemy) ? KindAlly : (g_ringKind - 1);
            g_ringIndex = CollectTargets(g_ringKind, nullptr, 0) - 1;
        }
        int c2 = CollectTargets(g_ringKind, nullptr, 0);
        if (c2 > 0) {
            if (g_ringIndex < 0) g_ringIndex = 0;
            if (g_ringIndex >= c2) g_ringIndex = c2 - 1;
            return;
        }
    }
}

/// The flattened R3 cycle: every beacon target on the field in ONE order -- the ring's
/// own kind order (enemies, then cities, then allies), each kind in its own ring order
/// (enemies and allies nearest-first, cities worst-health-first). This is the order R3
/// walks, and the order a vanished focus advances through.
constexpr int CYCLE_CAP = ENT_COUNT + CITY_COUNT;
static int CollectCycle(Target* out, int cap)
{
    static const int kKinds[3] = { KindEnemy, KindCity, KindAlly };
    int n = 0;
    for (int k = 0; k < 3; k++) {
        Target tmp[ENT_COUNT];
        int m = CollectTargets(kKinds[k], tmp, ENT_COUNT);
        for (int i = 0; i < m && n < cap; i++) out[n++] = tmp[i];
    }
    return n;
}

/// Pin the beacon focus to a target. An EXPLICIT selection (an R3 press, a ring
/// step) also moves the ring onto it, so the spoken ring reads and the beacon name
/// the same thing. The silent per-frame advance passes syncRing = false: the ring
/// is the player's spoken instrument and keeps its own contract (it still refuses
/// an empty selected kind, exactly as before), while the beacon alone follows the
/// focus to the successor.
static void FocusSet(const Target& t, int ord, bool syncRing)
{
    g_focusKind = t.kind; g_focusSlot = t.slot; g_focusOrd = ord;
    Target list[ENT_COUNT];
    int n = CollectTargets(t.kind, list, ENT_COUNT);
    g_focusIndex = 0;
    for (int i = 0; i < n; i++) {
        if (list[i].slot == t.slot) { g_focusIndex = i; break; }
    }
    if (!syncRing) return;
    if (g_focusIndex < n && n > 0 && list[g_focusIndex].slot == t.slot) {
        g_ringKind = t.kind; g_ringIndex = g_focusIndex;
    } else {
        g_ringKind = t.kind; g_ringIndex = 0;   // gone between collect and set: head of kind
    }
}

/// The focused target has left the field (enemy beaten, city fallen, ally gone).
/// Advance to its successor instead of dropping the beacon -- the player chose to
/// be guided, so keep guiding: the next target OF THE SAME KIND (the entry now
/// sitting at the vanished one's place in its kind's order), else the head of the
/// next kind that has members, else wrap to the head of the cycle. A beaten enemy
/// therefore hands the beacon to the next enemy, and the last city falling hands
/// it to the nearest enemy -- the same answer the no-selection fallback gives.
/// Silent, and the ring is NOT moved (see FocusSet). An empty field clears the
/// focus outright and the caller falls back to the ring as before.
static bool FocusAdvance(Target* out)
{
    static const int kKinds[3] = { KindEnemy, KindCity, KindAlly };
    int base = 0;
    bool pastFocus = false;
    for (int k = 0; k < 3; k++) {
        Target list[ENT_COUNT];
        int n = CollectTargets(kKinds[k], list, ENT_COUNT);
        if (kKinds[k] == g_focusKind) {
            pastFocus = true;
            if (n > 0) {
                int idx = g_focusIndex;
                if (idx >= n) idx = n - 1;
                if (idx < 0) idx = 0;
                FocusSet(list[idx], base + idx, false);
                *out = list[idx];
                return true;
            }
        } else if (pastFocus && n > 0) {
            FocusSet(list[0], base, false);
            *out = list[0];
            return true;
        }
        base += n;
    }
    base = 0;
    for (int k = 0; k < 3; k++) {           // wrap: the head of the cycle
        Target list[ENT_COUNT];
        int n = CollectTargets(kKinds[k], list, ENT_COUNT);
        if (n > 0) { FocusSet(list[0], base, false); *out = list[0]; return true; }
        base += n;
    }
    g_focusKind = KindNone; g_focusSlot = -1; g_focusOrd = 0; g_focusIndex = 0;
    return false;
}

/// The focused target, resolved fresh from RAM, or false when there is no focus.
/// A focus whose target is gone advances (FocusAdvance) rather than failing.
static bool FocusTarget(Target* out)
{
    if (g_focusKind == KindNone) return false;
    Target list[ENT_COUNT];
    int n = CollectTargets(g_focusKind, list, ENT_COUNT);
    for (int i = 0; i < n; i++) {
        if (list[i].slot == g_focusSlot) { *out = list[i]; return true; }
    }
    return FocusAdvance(out);
}

/// Stepping the ring by hand is a selection too: pin where it landed, so the beacon
/// keeps pointing at the thing the player just stepped to instead of drifting with
/// the next re-sort.
static void FocusPinRing(void)
{
    Target t;
    if (!CurrentTarget(&t)) return;
    Target cycle[CYCLE_CAP];
    int n = CollectCycle(cycle, CYCLE_CAP);
    for (int i = 0; i < n; i++) {
        if (cycle[i].kind == t.kind && cycle[i].slot == t.slot) { FocusSet(t, i, true); return; }
    }
    FocusSet(t, 0, true);
}

/// Compass bearing from the player to a point, in degrees clockwise from map NORTH.
static float BearingTo(float px, float pz, float tx, float tz)
{
    // The map's own axes: x east, z south (a right-handed pair with y up). atan2 is taken
    // as (east, north) so 0 = north and the angle grows clockwise, matching a compass.
    float east = tx - px, north = pz - tz;
    float deg = atan2f(east, north) * 57.29578f;
    if (deg < 0) deg += 360.0f;
    return deg;
}

/// The angle the player is MOVING, in the same convention. Returns false when there is no
/// usable heading (no previous position, or the player has not moved).
static bool UpdateHeading(float px, float pz, uint64_t nowMs)
{
    if (!g_havePrevPos) {
        g_prevX = px; g_prevZ = pz; g_havePrevPos = true;
        return g_headingLive = false;
    }
    float dx = px - g_prevX, dz = pz - g_prevZ;
    float moved = sqrtf(dx * dx + dz * dz);
    g_prevX = px; g_prevZ = pz;
    if (moved >= kHeadingMinMove) {
        // same convention as BearingTo: east = dx, north = -dz
        float deg = atan2f(dx, -dz) * 57.29578f;
        if (deg < 0) deg += 360.0f;
        g_headingDeg = deg;
        g_headingStampMs = nowMs;
        g_headingLive = true;
        return true;
    }
    g_headingLive = (nowMs - g_headingStampMs) < kHeadingStaleMs;
    return g_headingLive;
}

// ---------------------------------------------------------------------------
// commands
// ---------------------------------------------------------------------------
static void CmdWhereAmI(void)
{
    if (!FieldIsLive()) { SayRaw("Not in story mode.", Priority::High, "dbzar", nullptr); return; }

    CityInfo cities[CITY_COUNT];
    int n = CollectCities(cities);

    // Cities that still exist, worst health first — the order a player needs them in.
    int order[CITY_COUNT]; int m = 0;
    for (int i = 0; i < n; i++) if (cities[i].present) order[m++] = i;
    for (int i = 1; i < m; i++) {
        int k = order[i], j = i - 1;
        while (j >= 0 && cities[order[j]].pct > cities[k].pct) { order[j + 1] = order[j]; j--; }
        order[j + 1] = k;
    }

    char line[256];
    if (m == 0) {
        // No cities is a real state (the field has not loaded), and saying so beats silence.
        SayRaw("Story mode. No cities yet.", Priority::High, "dbzar", nullptr);
        return;
    }
    const CityInfo* worst = &cities[order[0]];
    if (m == 1) snprintf(line, sizeof line, "One city left, %d percent.", BucketPct(worst->pct));
    else        snprintf(line, sizeof line, "%d cities, lowest %d percent.", m, BucketPct(worst->pct));
    SayRaw(line, Priority::High, "dbzar", nullptr);

    int hurt = 0, critical = 0;
    for (int i = 0; i < m; i++) {
        int mx = cities[order[i]].max ? cities[order[i]].max : 1;
        float r = (float) cities[order[i]].cur / (float) mx;
        if (r < kBandCritical) critical++;
        else if (r < kBandHurt) hurt++;
    }
    if (critical > 0)  snprintf(line, sizeof line, "%d critical.", critical);
    else if (hurt > 0) snprintf(line, sizeof line, "%d below half.", hurt);
    else               snprintf(line, sizeof line, "All above half.");
    SayRaw(line, Priority::High, "dbzar", nullptr);

    int players = 0, enemies = 0;
    CountSides(&players, &enemies);
    snprintf(line, sizeof line, "%d enemies.", enemies);
    SayRaw(line, Priority::High, "dbzar", nullptr);

    // Your own field health (slot 0) and the mission clock, when the game exposes them.
    {
        int cur = 0, mx = 0, cid = 0;
        if (ReadEntHealth(0, &cur, &mx, &cid)) {
            char nm[48]; EntLabel(0, cid, 0, 0, nm, sizeof nm);
            snprintf(line, sizeof line, "%s, %d percent.", nm, BucketPct(EntPct(cur, mx)));
            SayRaw(line, Priority::High, "dbzar", nullptr);
        }
    }
    {
        int secs = FieldSecondsLeft();
        if (secs >= 0) {
            FormatSecondsLeft(secs, line, sizeof line);
            SayRaw(line, Priority::High, "dbzar", nullptr);
        }
    }
}

/// Every city with its health, worst first. This is the plan, where WhereAmI is the
/// in-play one-liner.
static void CmdCityList(void)
{
    if (!FieldIsLive()) { SayRaw("Not in story mode.", Priority::High, "dbzar", nullptr); return; }
    CityInfo cities[CITY_COUNT];
    int n = CollectCities(cities);
    int m = 0;
    for (int i = 0; i < n; i++) if (cities[i].present) m++;
    if (m == 0) { SayRaw("No cities yet.", Priority::High, "dbzar", nullptr); return; }

    // Insertion sort, worst health first, so the player hears the emergencies first.
    int order[CITY_COUNT]; int k = 0;
    for (int i = 0; i < n; i++) if (cities[i].present) order[k++] = i;
    for (int i = 1; i < k; i++) {
        int v = order[i], j = i - 1;
        while (j >= 0 && cities[order[j]].pct > cities[v].pct) { order[j + 1] = order[j]; j--; }
        order[j + 1] = v;
    }
    char line[224];
    snprintf(line, sizeof line, "%d cities.", m);
    SayRaw(line, Priority::High, "dbzar", nullptr);
    for (int i = 0; i < k; i++) {
        const CityInfo* c = &cities[order[i]];
        char nm[72];
        CityLabel(c->slot, c->nameId, nm, sizeof nm);
        snprintf(line, sizeof line, "%s, %d percent.", nm, BucketPct(c->pct));
        SayRaw(line, Priority::High, "dbzar", nullptr);
    }
}

static void CmdStatus(void)
{
    if (!FieldIsLive()) { SayRaw("Not in story mode.", Priority::High, "dbzar", nullptr); return; }
    CityInfo cities[CITY_COUNT];
    int n = CollectCities(cities);
    int present = 0, total = 0;
    for (int i = 0; i < n; i++) if (cities[i].present) { present++; total += cities[i].pct; }
    int players = 0, enemies = 0;
    CountSides(&players, &enemies);
    char line[320];
    if (present)
        snprintf(line, sizeof line, "Chapter %d. %d cities, average %d percent. %d enemies.",
                 ChapterIndex() + 1, present, present ? total / present : 0, enemies);
    else
        snprintf(line, sizeof line, "Chapter %d. No cities yet. %d enemies.", ChapterIndex() + 1, enemies);
    SayRaw(line, Priority::High, "dbzar", nullptr);

    // Player-side health (slots 0..2). Entity +0x5C/+0x60 is the game's own field health:
    // it carries between fights and refills while the entity is near a city (FUN_0001964c).
    for (int i = 0; i < FIELD_SIDE_PLAYER_SLOTS; i++) {
        int cur = 0, mx = 0, cid = 0;
        if (!ReadEntHealth(i, &cur, &mx, &cid)) continue;
        char nm[48]; EntLabel(i, cid, 0, i == 0 ? 0 : i, nm, sizeof nm);
        snprintf(line, sizeof line, "%s, %d percent.", nm, BucketPct(EntPct(cur, mx)));
        SayRaw(line, Priority::High, "dbzar", nullptr);
    }

    // Mission countdown: the game's own limit and clock (AR+0x6F4 double pointer, AR+0x00).
    {
        int secs = FieldSecondsLeft();
        if (secs >= 0) FormatSecondsLeft(secs, line, sizeof line);
        else            snprintf(line, sizeof line, "No time limit.");
        SayRaw(line, Priority::High, "dbzar", nullptr);
    }

    // Clear Condition and Mission text from the loaded #MSG containers, selected the way the
    // game selects them: field slot -> 38-byte slot table -> mission id; CLEAR is indexed by
    // that id and MISSION by id*3 + step (see AR_SLOT_TABLE). LIVE at chapter-1 slot 1:
    // id 0 -> CLEAR_00 / MISSION_01_00. Refuses when the slot or table gives no mission.
    {
        bool spoke = false;
        int mid = -1, mstep = 0;
        if (MissionIdForSlot(&mid, &mstep)) {
            char txt[200];
            if (ClearText(mid, txt, sizeof txt)) {
                snprintf(line, sizeof line, "Clear condition: %s", txt);
                SayRaw(line, Priority::High, "dbzar", nullptr);
                spoke = true;
            }
            if (MissionText(mid + 1, mstep, txt, sizeof txt)) {
                snprintf(line, sizeof line, "Mission: %s", txt);
                SayRaw(line, Priority::High, "dbzar", nullptr);
                spoke = true;
            }
        }
        if (!spoke) {
            // Distinct refusals: a mapped mission whose containers are not loaded is
            // "unavailable", while an unmapped slot/table entry is "not mapped".
            int tmpId = -1, tmpStep = 0;
            SayRaw(MissionIdForSlot(&tmpId, &tmpStep) ? "Mission text unavailable."
                                                      : "Mission text not mapped for this stage.",
                   Priority::Normal, "dbzar", nullptr);
        }
    }
}

/// Announce the ring's current target: what it is, then WHERE IT IS as a clock direction.
///
/// ⛔ CLOCK, NOT LEFT/RIGHT. The player chose the clock form, and it is the only honest
/// option here: turn-left/turn-right would need the game to know which way the character
/// faces, and it does not store that anywhere (see dbzar-field-mode.md). A clock direction
/// is relative to the direction of TRAVEL, so it stays true under the map's own camera.
static void CmdRingHere(void)
{
    Target t;
    if (!FieldIsLive()) { SayRaw("Not in story mode.", Priority::High, "dbzar", nullptr); return; }
    if (!CurrentTarget(&t)) {
        const char* what = g_ringKind == KindEnemy ? "No enemies on the field."
                         : g_ringKind == KindCity  ? "No cities yet."
                                                   : "No allies on the field.";
        SayRaw(what, Priority::High, "dbzar", nullptr);
        return;
    }
    // Senzu Bean counts: the ally read reports YOUR beans (you are the one who hands them
    // out), the enemy read reports how many revives that enemy has left. Both come from the
    // side's HUD plate -> entity +0x68; if the plate or entity does not validate, refuse
    // rather than omit the number silently.
    {
        int side = g_ringKind == KindAlly ? 0 : (g_ringKind == KindEnemy ? 1 : -1);
        if (side >= 0) {
            int beans = 0;
            if (ReadSenzu(side, &beans)) {
                char sb[64];
                FormatSenzu(beans, sb, sizeof sb);
                SayRaw(sb, Priority::Normal, "dbzar", nullptr);
            } else {
                SayRaw("Senzu count not tracked yet.", Priority::Normal, "dbzar", nullptr);
            }
        }
    }
    char line[192];
    float px = 0, pz = 0;
    if (!PlayerPos(&px, &pz)) {
        // We can name the target but not where it is from us. Say the half we know.
        snprintf(line, sizeof line, "%s.", t.label);
        SayRaw(line, Priority::High, "dbzar", nullptr);
        return;
    }
    float dist = sqrtf((t.x - px) * (t.x - px) + (t.z - pz) * (t.z - pz));
    const char* band = dist < 150.f ? "right here" : dist < 600.f ? "close"
                     : dist < 1500.f ? "far" : "across the map";
    bool haveHeading = UpdateHeading(px, pz, g_host->now_ms);
    if (haveHeading) {
        float rel = BearingTo(px, pz, t.x, t.z) - g_headingDeg;
        while (rel < 0) rel += 360.0f;
        while (rel >= 360.0f) rel -= 360.0f;
        int clock = (int) floorf(rel / 30.0f + 0.5f);      // 12 x 30 degrees
        if (clock == 0) clock = 12;
        if (clock == 12) snprintf(line, sizeof line, "%s. %s, straight ahead.", t.label, band);
        else             snprintf(line, sizeof line, "%s. %s, %d o'clock.", t.label, band, clock);
        SayRaw(line, Priority::High, "dbzar", nullptr);
        if (!g_headingLive) {
            // The clock figure came from the last direction of travel, which the player may
            // have left. Say so rather than letting them steer by a stale heading.
            SayRaw("Move to refresh direction.", Priority::Normal, "dbzar", nullptr);
        }
    } else {
        snprintf(line, sizeof line, "%s. %s.", t.label, band);
        SayRaw(line, Priority::High, "dbzar", nullptr);
        SayRaw("Move to get a direction.", Priority::Normal, "dbzar", nullptr);
    }
}

/// R3: SELECT what the beacon points at (the Budokai 3 Access convention, asked for
/// 2026-12-24). Each press steps the focus to the next target in the flattened cycle
/// -- enemies nearest-first, then cities worst-first, then allies nearest-first --
/// wrapping at the end, and speaks the new selection the way the ring read does
/// (name, distance band, clock direction). FocusSet has already moved the ring onto
/// it, so the beacon retargets on the same frame and the re-read key agrees. If the
/// focused target vanished since the last press, the press lands on its successor --
/// the same advance the beacon made silently. With no press at all, nothing changes:
/// no focus, the automatic ring.
static void CmdGuide(void)
{
    if (!FieldIsLive()) { SayRaw("Not in story mode.", Priority::High, "dbzar", nullptr); return; }
    Target cycle[CYCLE_CAP];
    int n = CollectCycle(cycle, CYCLE_CAP);
    if (n == 0) { SayRaw("Nothing on the field to point at.", Priority::High, "dbzar", nullptr); return; }
    int next = 0;
    if (g_focusKind != KindNone) {
        int cur = -1;
        for (int i = 0; i < n; i++) {
            if (cycle[i].kind == g_focusKind && cycle[i].slot == g_focusSlot) { cur = i; break; }
        }
        next = (cur >= 0) ? (cur + 1) % n : (g_focusOrd < n ? g_focusOrd : 0);
    }
    FocusSet(cycle[next], next, true);
    CmdRingHere();
}

static void CmdDump(void)
{
    // Diagnostics go to the LOG channel, never to speech: this is for a bug report, and a
    // blind player should not have to hear it.
    if (!g_host || !g_host->log) return;
    char line[256];
    snprintf(line, sizeof line, "DBZAR mode=%d fieldlive=0x%08X live=%d chapter=%d",
                 (int) R8(AR_MODE), (unsigned) R32(FIELD_LIVE), FieldIsLive() ? 1 : 0,
                 ChapterIndex());
    g_host->log(g_host->ctx, line);
    for (int i = 0; i < CITY_COUNT; i++) {
        CityInfo c;
        if (!ReadCity(i, &c)) continue;
        snprintf(line, sizeof line, "DBZAR city[%d] id=0x%04X cur=%d max=%d pct=%d present=%d",
                 i, (unsigned) R16(CITY_BASE + i * CITY_STRIDE), c.cur, c.max, c.pct,
                 c.present ? 1 : 0);
        g_host->log(g_host->ctx, line);
    }
    for (int i = 0; i < ENT_COUNT; i++) {
        float x, y, z; int t;
        if (!EntityAt(i, &x, &y, &z, &t)) continue;
        snprintf(line, sizeof line, "DBZAR ent[%d] team=%d x=%.1f y=%.1f z=%.1f", i, t, x, y, z);
        g_host->log(g_host->ctx, line);
    }
    if (FieldIsLive()) {
        int tick = 0, lim = 0, cur = 0, mx = 0, cid = 0;
        int t = FieldTick(&tick) ? tick : -1;
        int l = FieldTimeLimitSec(&lim) ? lim : -1;
        snprintf(line, sizeof line, "DBZAR timer tick=%d limit_sec=%d left_sec=%d", t, l, FieldSecondsLeft());
        g_host->log(g_host->ctx, line);
        for (int i = 0; i < ENT_COUNT; i++) {
            if (!ReadEntHealth(i, &cur, &mx, &cid)) continue;
            snprintf(line, sizeof line, "DBZAR enthp[%d] char=%d cur=%d max=%d", i, cid, cur, mx);
            g_host->log(g_host->ctx, line);
        }
        char txt[200];
        int mid = -1, mstep = 0;
        if (MissionIdForSlot(&mid, &mstep)) {
            if (ClearText(mid, txt, sizeof txt)) {
                snprintf(line, sizeof line, "DBZAR clear: %.180s", txt);
                g_host->log(g_host->ctx, line);
            }
            if (MissionText(mid + 1, mstep, txt, sizeof txt)) {
                snprintf(line, sizeof line, "DBZAR mission: %.176s", txt);
                g_host->log(g_host->ctx, line);
            }
            snprintf(line, sizeof line, "DBZAR missionid slot=%d id=%d step=%d",
                     (int) RI32(AR_MISSION_SLOT), mid, mstep);
            g_host->log(g_host->ctx, line);
        }
        for (int side = 0; side < 2; side++) {
            int beans = 0;
            if (ReadSenzu(side, &beans)) {
                snprintf(line, sizeof line, "DBZAR senzu side=%d count=%d", side, beans);
                g_host->log(g_host->ctx, line);
            } else {
                snprintf(line, sizeof line, "DBZAR senzu side=%d unread", side);
                g_host->log(g_host->ctx, line);
            }
        }
    }
    // Story cutscene state: active scene container, reader line position, readability.
    {
        int st = StorySync(false);
        if (st) {
            snprintf(line, sizeof line,
                     "DBZAR story base=0x%08X count=%d index=%d readable=%d auto=%d live=%d",
                     (unsigned) g_storyBase, g_storyCount, g_storyIndex, st == 2 ? 1 : 0,
                     g_storyAuto ? 1 : 0, g_storyAutoIdx);
            g_host->log(g_host->ctx, line);
        }
    }
    // Menu / character-select state, so a bug report shows which screen the reader saw.
    {
        int mid = 0;
        if (MenuLive(&mid)) {
            snprintf(line, sizeof line, "DBZAR menu S=0x%08X id=%d count=%d sel=%d",
                     (unsigned) g_menuS, mid,
                     (int) R32(g_menuS + MS_COUNT), (int) R32(g_menuS + MS_SEL));
            g_host->log(g_host->ctx, line);
        } else {
            CharSnap cs;
            StageSnap st;
            if (CharSelLive(&cs))
                snprintf(line, sizeof line, "DBZAR charsel cursor@0x%08X phase=%d id=%d player=%d",
                         (unsigned) g_anchorCur, cs.phase, cs.id, cs.player);
            else if (StageMapLive(&st))
                snprintf(line, sizeof line, "DBZAR stage select chapter=%d node=%d/%d rec=0x%08X",
                         st.chapter + 1, st.node + 1, st.count, (unsigned) st.rec);
            else
                snprintf(line, sizeof line, "DBZAR no menu state (scan@0x%08X anchor=0x%08X)",
                         (unsigned) g_scanNext, (unsigned) g_anchorCur);
            g_host->log(g_host->ctx, line);
        }
    }
}

// ---------------------------------------------------------------------------
// the frame hook: the ONE event worth hearing
// ---------------------------------------------------------------------------
/// A city crossing a damage band. The bands are the game's own (80/50/30). Each band
/// announces once per fall and latches; it re-arms only when the city recovers past
/// the band plus the five-point margin, so hovering at an edge cannot repeat itself
/// and a repaired city falling again is spoken as the new event it is. This is the
/// field-mode equivalent of "the enemy is at the door".
static void OnFrame(void)
{
    if (!g_host) return;
    if (PauseFrameWatch()) return;
    if (ResultFrameWatch()) return;
    if (BattleFrameWatch()) return;
    if (!FieldIsLive()) {
        // Leaving a live field clears the per-city memory so the next entry announces from
        // the real state instead of comparing against a stale one.
        for (int i = 0; i < CITY_COUNT; i++) {
            g_haveRatio[i] = false;
            g_bandLatch[i][0] = g_bandLatch[i][1] = g_bandLatch[i][2] = false;
        }
        for (int i = 0; i < ENT_COUNT; i++) {
            g_entHaveRatio[i] = false;
            g_entLatch[i][0] = g_entLatch[i][1] = g_entLatch[i][2] = false;
        }
        g_timerLatch = 0; g_timerPrimed = false;
        // Story cutscene dialogue: a loaded scene container owns the screen while the field
        // is not live. With no scene loaded this returns false and menus proceed as before.
        if (StoryFrameWatch()) return;
        // No field: the frame watch belongs to Team Edit/Customize/Booster Album, then the
        // menus and character select.
        if (TeamBoostFrameWatch()) return;
        MenuOnFrame();
        return;
    }
    static const float kBands[3] = { kBandHealthy, kBandHurt, kBandCritical };
    static const char* kWords[3] = { "below 80 percent", "below half", "critical" };
    char line[192];
    for (int i = 0; i < CITY_COUNT; i++) {
        CityInfo c;
        if (!ReadCity(i, &c) || !c.present || c.max <= 0) {
            g_haveRatio[i] = false;
            g_bandLatch[i][0] = g_bandLatch[i][1] = g_bandLatch[i][2] = false;
            continue;
        }
        float r = (float) c.cur / (float) c.max;
        if (!g_haveRatio[i]) {
            // First sight: prime silently, with the bands already below the ratio
            // latched — a city first seen at 40% has already passed the 80 and 50
            // lines and must not announce them as fresh crossings.
            g_lastRatio[i] = r; g_haveRatio[i] = true;
            for (int b = 0; b < 3; b++) g_bandLatch[i][b] = (r < kBands[b]);
            continue;
        }
        float was = g_lastRatio[i];
        g_lastRatio[i] = r;
        if (r > was) {
            // Repair is the player's own doing, not an event — but recovering past
            // a band plus the margin re-arms that band's announcement.
            for (int b = 0; b < 3; b++)
                if (r >= kBands[b] + kBandRearm) g_bandLatch[i][b] = false;
            continue;
        }
        if (r == was) continue;
        // Falling: latch every band now below the ratio, and speak only the
        // LOWEST band newly crossed — the health watches' "speak the worst"
        // rule, so a plunge says "critical", not "below 80 percent".
        int crossed = -1;
        for (int b = 0; b < 3; b++) {
            if (r < kBands[b]) {
                if (!g_bandLatch[i][b]) crossed = b;
                g_bandLatch[i][b] = true;
            }
        }
        if (crossed < 0) continue;
        {
            char nm[72];
            CityLabel(c.slot, c.nameId, nm, sizeof nm);
            snprintf(line, sizeof line, "%s %s.", nm, kWords[crossed]);
        }
        // Normal, not Low: it is a discrete state change, but it must not interrupt a
        // decision the way a requested query does. NO dedup key: the latch above is
        // the once-per-crossing guard, and the queue's last-line-in-group dedup
        // would eat a genuine re-crossing whenever no other city line had spoken
        // in between (the hazard KHBBS's low-HP note documents).
        SayRaw(line, Priority::Normal, "dbzar-city", nullptr);
    }

    // ---- player-side field health bands (entity +0x5C/+0x60) -----------------------------
    // Same latch/re-arm shape and the same 80/50/30 ladder as cities: a crossing speaks once
    // per fall, recovery (near a city) re-arms silently, hovering at an edge is quiet.
    for (int i = 0; i < FIELD_SIDE_PLAYER_SLOTS; i++) {
        int cur = 0, mx = 0, cid = 0;
        if (!ReadEntHealth(i, &cur, &mx, &cid)) {
            g_entHaveRatio[i] = false;
            g_entLatch[i][0] = g_entLatch[i][1] = g_entLatch[i][2] = false;
            continue;
        }
        float r = (float) cur / (float) mx;
        if (!g_entHaveRatio[i]) {
            g_entRatio[i] = r; g_entHaveRatio[i] = true;
            for (int b = 0; b < 3; b++) g_entLatch[i][b] = (r < kBands[b]);
            continue;
        }
        float was = g_entRatio[i];
        g_entRatio[i] = r;
        if (r > was) {
            for (int b = 0; b < 3; b++)
                if (r >= kBands[b] + kBandRearm) g_entLatch[i][b] = false;
            continue;
        }
        if (r == was) continue;
        int crossed = -1;
        for (int b = 0; b < 3; b++) {
            if (r < kBands[b]) {
                if (!g_entLatch[i][b]) crossed = b;
                g_entLatch[i][b] = true;
            }
        }
        if (crossed < 0) continue;
        char nm[48];
        EntLabel(i, cid, 0, i == 0 ? 0 : i, nm, sizeof nm);
        snprintf(line, sizeof line, "%s %s.", nm, kWords[crossed]);
        SayRaw(line, Priority::Normal, "dbzar-health", nullptr);
    }

    // ---- mission countdown thresholds: 30s, 10s, 5s and time up, once each -------------
    // A continuous state: never per second. First sighting primes silently, so entering a
    // timed mission already below a threshold does not announce a crossing that never
    // happened.
    {
        int secs = FieldSecondsLeft();
        if (secs < 0) {
            g_timerLatch = 0; g_timerPrimed = false;
        } else {
            static const int   kThr[4]   = { 30, 10, 5, 0 };
            static const int   kThrBit[4] = { 1, 2, 4, 8 };
            static const char* kThrLine[4] = { "30 seconds left.", "10 seconds left.",
                                              "5 seconds left.", "Time is up." };
            if (!g_timerPrimed) {
                for (int k = 0; k < 4; k++) if (secs <= kThr[k]) g_timerLatch |= kThrBit[k];
                g_timerPrimed = true;
            } else {
                for (int k = 0; k < 4; k++) {
                    if (secs <= kThr[k]) {
                        if (!(g_timerLatch & kThrBit[k])) {
                            g_timerLatch |= kThrBit[k];
                            SayRaw(kThrLine[k], Priority::Normal, "dbzar-timer", nullptr);
                        }
                    } else if (secs >= kThr[k] + 3) {
                        g_timerLatch &= ~kThrBit[k];   // clock reset / new mission re-arms
                    }
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// the field-mode cue snapshot
// ---------------------------------------------------------------------------
/// Silent per-frame snapshot for the host's cue synth, the same contract Dissidia uses: no
/// strings, no speech, read-only. Returns false when there is nothing to point at, and the
/// host then stays SILENT (silence is the fail-closed value).
///
/// WHAT THIS SOLVES. In Dissidia the game aims you at your lock, so a centred pulse is
/// enough. Field mode aims nothing: the player must steer. The game stores no facing
/// (see dbzar-field-mode.md), so the adapter MEASURES a heading from its own recent
/// positions and reports the target's bearing RELATIVE TO THAT HEADING. `heading_live`
/// goes false when the player has not moved recently, and the host must not steer by a
/// stale heading.
///
/// The player's decisions (2026-10-08): one ring over enemies then cities then allies; the
/// last selection is kept; with no selection the cue falls back to the nearest ENEMY, so
/// it keeps pointing at the thing that wins the stage. (2026-12-24: an R3/Guide
/// selection outranks the ring -- the cue points at the player's pinned focus first,
/// and only a field with no selection reads the ring at all.)
static bool CueSnapshotFill(CueSnapshot* out)
{
    if (!out) return false;
    *out = CueSnapshot{};
    if (!g_host || !FieldIsLive()) {
        // The selection dies with the field: a battle, a menu, a new stage all start
        // back on the automatic ring rather than pointing at a slot whose meaning
        // belonged to a field that is gone.
        g_focusKind = KindNone; g_focusSlot = -1; g_focusOrd = 0; g_focusIndex = 0;
        return false;
    }

    float px = 0, py = 0, pz = 0;
    if (!PlayerPos3(&px, &py, &pz)) return false;    // no player row: nothing honest to cue

    // The tracked position is also what keeps the heading fresh, so the cue and the spoken
    // answers share one derivation instead of drifting apart.
    UpdateHeading(px, pz, g_host->now_ms);

    Target t;
    if (!FocusTarget(&t) && !CurrentTarget(&t)) {
        // The ring's kinds are ordered NEAREST FIRST, so "the ring is empty" here means the
        // selected kind has no members -- and the fallback below is the same nearest-enemy
        // answer the ring would have given. Kept as an explicit second path so a kind with no
        // members can never silence the radar.
        // No selection: fall back to the NEAREST ENEMY. That is the player's instruction --
        // the radar should keep pointing at the thing that ends the stage when they have
        // not picked anything themselves.
        float best = 0; int bestSlot = -1; float bx = 0, by = 0, bz = 0;
        for (int i = 0; i < ENT_COUNT; i++) {
            int team = 0;
            float x, y, z;
            if (!EntityAt(i, &x, &y, &z, &team)) continue;
            if (i < FIELD_SIDE_PLAYER_SLOTS) continue;      // sides are slot ranges
            float d2 = (x - px) * (x - px) + (z - pz) * (z - pz);
            if (bestSlot < 0 || d2 < best) { best = d2; bestSlot = i; bx = x; by = y; bz = z; }
        }
        if (bestSlot < 0) return false;              // nothing to point at: stay silent
        t.kind = KindEnemy; t.slot = bestSlot; t.x = bx; t.y = by; t.z = bz;
    }

    float dist = sqrtf((t.x - px) * (t.x - px) + (t.z - pz) * (t.z - pz));
    out->battle = true;                              // reuse the existing "there is state to cue"
    out->locked = true;                              // the ring always has a target when we get here
    out->field  = true;
    out->dist   = dist;
    out->kind   = t.kind;
    out->heading_live = g_headingLive;
    // Elevation: another axis the bearing does not carry. Deadband so level flight reads
    // as level; outside it the sign is the whole message (Budokai's up/down chirp).
    {
        float dy = t.y - py;
        out->elevation = (dy > kAltDeadband) ? 1 : (dy < -kAltDeadband ? -1 : 0);
    }

    float rel = BearingTo(px, pz, t.x, t.z) - g_headingDeg;
    while (rel < 0) rel += 360.0f;
    while (rel >= 360.0f) rel -= 360.0f;
    out->bearing_deg = rel;                         // 0 = straight ahead, +90 = right
    return true;
}

// ---------------------------------------------------------------------------
// adapter plumbing
// ---------------------------------------------------------------------------
static bool Attach(const Host* host)
{
    g_host = host;
    for (int i = 0; i < CITY_COUNT; i++) g_haveRatio[i] = false;
    for (int i = 0; i < ENT_COUNT; i++) {
        g_entHaveRatio[i] = false;
        g_entLatch[i][0] = g_entLatch[i][1] = g_entLatch[i][2] = false;
    }
    g_timerLatch = 0; g_timerPrimed = false;
    g_ringKind = KindEnemy; g_ringIndex = 0;
    g_focusKind = KindNone; g_focusSlot = -1; g_focusOrd = 0; g_focusIndex = 0;
    g_havePrevPos = false; g_headingLive = false;
    MenuReset();
    BattleResetWatch();
    PauseResetWatch();
    StoryResetState();
    return true;   // the game-id check already happened in the registry
}

static void Detach(void)
{
    g_host = nullptr;
    for (int i = 0; i < CITY_COUNT; i++) g_haveRatio[i] = false;
    for (int i = 0; i < ENT_COUNT; i++) {
        g_entHaveRatio[i] = false;
        g_entLatch[i][0] = g_entLatch[i][1] = g_entLatch[i][2] = false;
    }
    g_timerLatch = 0; g_timerPrimed = false;
    g_havePrevPos = false; g_headingLive = false;
    MenuReset();
    BattleResetWatch();
    PauseResetWatch();
    StoryResetState();
}

/// "Ready" means story mode is up AND the city array is readable. Nothing here speaks a
/// guess, so when this is false the UI shows no reader rather than a stream of zeroes.
static bool Ready(void)
{
    if (!g_host) return false;
    if (StoryPeekLive()) return true;   // a story cutscene scene is on screen
    {
        PauseSnap p{};
        if (PauseLive(&p)) return true;
    }
    {
        BattleSnap b{};
        if (BattleRead(&b)) return true;
    }
    {
        ResultSnap r{};
        if (ResultRead(&r)) return true;
    }
    if (FieldIsLive()) { CityInfo c; return ReadCity(0, &c); }
    // Let a UI that polls Ready before on_frame still make scan progress (one bounded slice).
    if (!g_menuS && g_host->now_ms >= g_scanWaitUntil) MenuScanStep(g_host->now_ms);
    int id = 0;
    if (MenuLive(&id)) return true;      // a menu (or its submenu) is on screen
    if (TeamBoostScreen() != 0) return true;   // Team Edit / Customize / Booster Album
    CharSnap cs;
    if (CharSelLive(&cs)) return true;   // character select / partner select / Team Edit
    StageSnap st;
    if (StageMapLive(&st)) return true;  // Another Road's chapter map (Stage Select)
    return false;
}

static void Command(Command cmd)
{
    // Story cutscene dialogue first: a live scene container exists only during a cutscene
    // (the gate refuses in field play and battles), and it must win over stale anchors.
    if (StoryCmd(cmd)) return;
    if (PauseCmd(cmd)) return;
    if (ResultCmd(cmd)) return;
    if (BattleCmd(cmd)) return;
    // MENUS AND CHARACTER SELECT COME FIRST: the main menu is where a player starts, and it
    // exists outside story mode. With a live field nothing here fires, so the field answers
    // below keep their exact old behaviour.
    if (MenuCmd(cmd)) return;
    if (TeamBoostCmd(cmd)) return;
    if (CharSelCmd(cmd)) return;
    if (StageCmd(cmd)) return;
    switch (cmd) {
        case Command::WhereAmI:        CmdWhereAmI();    break;
        case Command::DumpState:       CmdDump();        break;
        // The project's command set is menu/battle shaped; field mode needs its own
        // questions, and this adapter answers them through the same dispatcher rather than
        // inventing commands for one game:
        //   MenuNext / MenuPrev  -> step the TARGET RING and read the new target
        //   NextUnactedAlly      -> read the current target again (the re-read key)
        //   NextEnemy / PrevEnemy-> the city list, worst first (a standing summary)
        //   Status               -> the same field summary on its own command
        //                           (2026-11-22; PrevEnemy keeps its mapping --
        //                           it is the documented gamepad control)
        case Command::MenuNext:        RingStep(+1); FocusPinRing(); CmdRingHere(); break;
        case Command::MenuPrev:        RingStep(-1); FocusPinRing(); CmdRingHere(); break;
        case Command::Guide:           CmdGuide();               break;
        case Command::NextUnactedAlly: CmdRingHere();            break;
        case Command::NextEnemy:       CmdCityList();            break;
        case Command::PrevEnemy:       CmdStatus();              break;
        case Command::Status:          CmdStatus();              break;
        default: break;   // every other command is silently not ours
    }
}

} // namespace dbzar

// NOTE: the instance lives at oga scope (like kDragonBallZSaiyans and
// kDissidiaFinalFantasy) — otherwise the registry's `oga::kDragonBallZAnotherRoad`
// declaration will not link.
extern const Adapter kDragonBallZAnotherRoad;
const Adapter kDragonBallZAnotherRoad = {
    "dbzar",
    "Dragon Ball Z: Shin Budokai - Another Road",
    "ULUS10234",            // PSP game id for Another Road (USA), from PARAM.SFO
    dbzar::Attach,
    dbzar::OnFrame,
    dbzar::Command,
    dbzar::Ready,
    dbzar::Detach,
    dbzar::CueSnapshotFill,   // the field-mode radar: bearing + distance + what it points at
    "Field radar with R3 target selection, altitude and ahead/behind cue, city and field health, mission text, Senzu Beans and timer; menus, character select, pause, team and booster screens, cutscene dialogue, 1v1 battle and results",
    "Spoken: Where Am I reads your chapter, the number of cities, their "
    "average health and the enemy count. The city list reads each city's "
    "health, worst first, and the status query says how many cities are "
    "critical or below half. The target ring names the city, enemy or ally "
    "at the top of the ring and gives its distance and clock direction "
    "relative to your direction of travel. The Guide key (R3 on a pad) selects which "
    "target the beacon points at, stepping through every enemy, city and ally in "
    "turn; the beacon keeps the selected target until it leaves the field, then "
    "moves to the next one. The beacon also brightens and raises its pitch when the "
    "target is ahead and lowers it behind, and a soft chirp slides up for a target above and down "
    "for one below.\n"
    "Controls: Next and Previous item step the target ring, preview story lines, "
    "or move a tracked menu row; Guide (R3) steps the beacon's focus to the next "
    "field target and speaks it; Previous and Next value change an options toggle. "
    "Next Enemy reads the city list, menu item list or battle opponent; Previous "
    "Enemy reads your status or your fighter; Next Waiting Ally re-reads the current "
    "target or story line.\n"
    "Field health: your side's field health (which carries between fights and refills near "
    "a city) is spoken on request and announced when it falls through 80, 50 or 30 percent; "
    "the enemy target also carries its health. The mission countdown timer is spoken on "
    "request and at 30, 10 and 5 seconds and time up. City names come from the game's own "
    "message container (South Village, City A, ...). The clear condition and mission rule "
    "are read from the game's loaded message tables, selected by the field slot through the "
    "game's own slot-to-mission table. Senzu Bean counts for your side and the enemy side are "
    "read from the field HUD's own counters; "
    "the enemy-attacking-city pair is not stored by the game.\n"
    "Menu toggle values: on the Options, Screen Display and Connection Style screens, pressing "
    "left or right on a toggle row speaks the row and its new value (Voice Select: English; "
    "Gauge Display: On; Display Priority: Front; Accept Battle: Off). Sound volume sliders are "
    "not spoken yet.\n"
    "Menus: the reader follows the game's menu screens (main menu, Arcade, "
    "Z Trial, Profile Card, Options and its submenus, and any other screen the "
    "engine's menu struct drives). On a menu it speaks the screen, the highlighted "
    "item and its position, and the game's own description of the item. Next "
    "Enemy reads the menu's whole item list. Character select speaks the "
    "highlighted character.\n"
    "Another Road's chapter map (Stage Select) speaks the chapter, the selected node "
    "and its links. Character select also speaks the partner and Team Edit.\n"
    "Pause menus (battle/training and Another Road's field pause) speak the highlighted "
    "row and its value where the game exposes one. "
    "Team Edit speaks its two rows and its nine booster slots, the Customize booster "
    "grid speaks the cursor slot and its booster, and the Booster Album speaks the "
    "selected booster's category, number and effect (read from the game's booster "
    "table). Profile Card's Shop, Battle Data, Battle Log and Friend List speak their "
    "own cursors and readouts; Battle Data also speaks the success ratio, current title, "
    "Network Battle and Challenge stats. The Profile Card editor speaks its icon tabs "
    "and options, Change Sheet list and Background Color picker; its stamp and text "
    "sub-screens: Arrange Stamp speaks the size category, the selected stamp and the "
    "remaining count; Erase Stamp speaks the selected placed stamp; Edit Stamp speaks "
    "the edit mode and the stamp's position, rotation, scale, transparency and invert "
    "flags; Edit Comments reports the on-screen keyboard and any comment text. "
    "When the Booster Shop is open from the album it speaks "
    "its booster list, prices, money and Unlock slot row (live-verified). "
    "Battle Log and Friend List read a saved record's name, power level and (Battle Log) "
    "win/loss counts, and treat a record with no presence word as no data. "
    "Story cutscene dialogue: when a story scene is loaded, the reader follows the game's own "
    "line counter, announces the scene as \"Story scene.\" and speaks each new line as the "
    "player advances the cutscene, reading the text from the game's message container. Next and "
    "Previous item preview adjacent lines; Next Waiting Ally re-reads the current line; Where AmI "
    "or Status gives the line position and current line. If the line counter is unreadable the "
    "reader falls back to its own line position stepped by the reader keys. Speakers are not "
    "named yet.\n"
    "Battle (1v1): Where AmI or Status reads the fight — your fighter and the opponent "
    "by name with health percent and ki stocks, and the timer (or no time limit); Next "
    "Enemy reads the opponent, Previous Enemy reads your fighter. The frame watch announces "
    "the matchup when a battle starts, each side crossing below half and critical, and a "
    "knockout (you are down / opponent is down), and Time up when the battle clock reaches zero "
    "(a no-time-limit clock stays silent). After a fight the result panel speaks its rank letter, "
    "the Time, Tech and Health stars, and the zenie total with this battle's award; the victory "
    "splash says \"Victory screen.\"\n"
    "Still open: Ready/Fight intro calls, guard breaks, counters, ring-out bounds and in-fight "
    "distance in battle (fighter positions are not mapped); Chapter Select node names and "
    "availability flags; the Booster pick screen; and the sound volume slider values.\n"
    "Supported version: Dragon Ball Z: Shin Budokai - Another Road, USA "
    "(ULUS10234).",
};

} // namespace oga
