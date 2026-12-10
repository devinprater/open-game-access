/*
 * dissidia_adapter.cpp — Dissidia Final Fantasy (PSP, ULUS10437) adapter skeleton.
 *
 * STATUS: LIVE. The pause-menu cursor is found, named, and tracked (s101);
 *   the pre-game title menu speaks its three rows via fingerprints (s1xx),
 *   Data Setup > Play Plan speaks Casual/Average/Hardcore (sN3-N6),
 *   Data Setup > Bonus Day speaks Mon..Sun (sS1-S3).
 *   All of those menus auto-speak on cursor change through the
 *   frame-polled identity watch in OnFrame (no tap needed); the board
 *   cursor announces marker arrivals ("Stigma of Chaos here.").
 *   Battles stay silent except QTE prompts; every line uses the fewest
 *   syllables that still make sense.
 *
 * VERIFIED MAP (all confirmed against live RAM + decompile):
 *   TEXT_POOL   0x09D16A68  UTF-16LE menu/UI strings, one flag byte per entry
 *                             (0x00 normal; 0xFF conditional lines). 179 strings,
 *                             contiguous 0x09D16A68..0x09D1943C.
 *   MGR_SLOT    0x08B9B770  holds heap pointer -> manager object (e.g. 0x08C08EB0).
 *   Manager +0x18           render block COUNT (derived row count; responds to
 *                             delivered up/down but is NOT the index).
 *   PAUSE WIDGET  W = [[0x08B98940]] + 0x234  (battle_ui_root holder + 0x234;
 *                             Codex ANSWER3; TRACKED LIVE incl. wrap both ways).
 *   Index at W+0x3C, signed, -1 = none/invalid (pause closed reads -1 / 0).
 *   Count at W+0x240, 1..7 (pause menu: 4).
 *   Element = W+0x64+idx*0x44 (stride 0x44, hard cap 7); tag at element+0x18.
 *     Pause tags observed live: 0x0C Return to Game, 0x2E Quicksave,
 *     0x30 Quit Level Progression, 0x39 Help Manual.
 *   Reader: FUN_00250538(obj) validates 0 <= idx < count else returns -1.
 *
 * DP LOGIC (s104, write-watchpoint proven):
 *   Spend/adjust: FUN_001b6084(obj, delta) does s16[[obj+0x38]+6] += delta with
 *     clamps (floor -10, cap 0x14) then calls FUN_001ca124 to refresh the cache.
 *     Called from the battle-UI dispatcher FUN_001b97c8 (3 sites) + FUN_001bffa8.
 *   Cache refresh: FUN_001d5438 (HUD draw tick) rewrites [U+0xD78] on every input
 *     tick -- presentation only, never game logic.
 *
 * INPUT CHAIN (code-verified end to end, sections 79-88):
 *   sceCtrl -> pad object +0x00 (live button word) -> FUN_000f7138 reads raw
 *   -> FUN_000f70c4 maps raw bits to LOGICAL action bits
 *   -> FUN_000f6694 writes EVENT STATE into pad+0xC0
 *        (+0x00 current, +0x08 just-pressed one-frame, +0x10 just-released,
 *         +0x30 repeat timer)
 *   -> FUN_000f67c0 bit-test predicate -> FUN_000f71c8 guarded query wrapper
 *        (zero callers; published in the API vtable at RAM 0x08BA46BC..)
 *   -> menu consumer FUN_00267cb8 calls the API through a function pointer
 *        loaded as *(code **)(*(int *)(obj + 0x34) + 0x14), then asks
 *        FUN_00250538(&DAT...+param_1) "what is selected".
 */

#include "adapter.h"
#include "osk_echo.h"
#include <math.h>
#include <stdio.h>
#include <string>
#include <string.h>
#include <stdint.h>

namespace oga {
namespace dissidia {

// ---- validated addresses ----------------------------------------------------
constexpr uint32_t TEXT_POOL  = 0x09D16A68u;
constexpr uint32_t MGR_SLOT   = 0x08B9B770u;
constexpr uint32_t MGR_OFF_RENDER = 0x18u;   // derived row count (NOT the index)
constexpr uint32_t IDX_OFF    = 0x3Cu;       // index at W+0x3C (= P+0x1300)
constexpr uint32_t CNT_OFF    = 0x240u;      // count at W+0x240 (= P+0x1504)
constexpr uint32_t ELT_BASE   = 0x60u;       // elements at W+0x60+4+idx*0x44
constexpr uint32_t ELT_STRIDE = 0x44u;
constexpr uint32_t ELT_CAP    = 7u;
constexpr uint32_t ELT_VAL    = 0x18u;       // selected value at element+0x18
constexpr int32_t  NO_SELECTION = -1;
constexpr uint32_t RAM_LO = 0x08800000u;
constexpr uint32_t RAM_HI = 0x0A000000u;

// ---- Title menu (host-RE s1xx; VALIDATED LIVE on PPSSPP f293b10 + USA CSO) ----
// The pre-game title (NEW GAME / LOAD GAME / DATA INSTALL) never builds the
// battle/board structures, so the pause/board paths stay silent there. Its
// cursor is a plain 0..2 index (wraps) in a title-menu struct; entry names are
// fixed game data (verified against the rendered screen), NOT read from RAM:
// the menu text is not stored as plain strings anywhere in user RAM (full-RAM
// scan, UTF-16LE + ASCII, 0 hits), and the old TEXT_POOL slot holds an
// unrelated pointer on this build.
//   TITLE_CURSOR 0x09A3F0CC  u32 cursor 0..2, tag u32 at -4 == 1.
//   TITLE_TABLE  0x09DA8D80  menu content: count 4 at +0xC, entries
//     (id 1..3, string ids 18,25/26/27) at +0x20/+0x30/+0x40.
//   TITLE_LINK   0x09D8E900  [0] -> title widget W; W+0 -> TITLE_WDESC,
//     count 4 at W+0xC; WDESC+4 -> W (back-link, proves the pair is live).
// Heap layout is deterministic on the proven build (identical across 10+ boots
// here), but every use revalidates the fingerprints below: a mismatch falls
// through to the existing paths rather than speaking a stale name. The title
// only speaks when no board is live (dispatcher walk fails); battle mode is
// routed away before CmdWhereAmI ever runs.
// Chain: LINK[0] -> widget W; W[0] -> WDESC; WDESC[1] -> W (back-link);
// WDESC[0] -> render struct -> TABLE (menu content: count 4 at +0xC,
// entries id 1..3 with string ids 18,25/26/27 at +0x20/+0x30/+0x40).
constexpr uint32_t TITLE_CURSOR = 0x09A3F0CCu;
constexpr uint32_t TITLE_CURSOR_TAG = 0x09A3F0C8u;
constexpr uint32_t TITLE_TABLE = 0x09DA8D80u;
constexpr uint32_t TITLE_WDESC = 0x09D90728u;
constexpr uint32_t TITLE_LINK = 0x09D8E900u;
constexpr uint32_t TITLE_DESC_CNT = 0x0Cu;
constexpr uint32_t TITLE_DESC_E0 = 0x20u;
constexpr uint32_t TITLE_W_CNT = 0x0Cu;
static const char* kTitleEntries[3] = { "New Game", "Load Game", "Data Install" };

// ---- Data Setup > Play Plan (host-RE sN3-N6; same build as title) ----
// After NEW GAME the setup flow asks "What sort of gamer are you?":
// Casual / Average / Hardcore. Its cursor is a u32 index in a setup-menu
// struct; entry names are fixed game data verified against the screen.
//   PLAY_CURSOR 0x09B3FA30  u32 0..2 (wraps both ways), max u32 at +0x38 == 2.
// Live test: valid cursor+max and no board live. (The battle holder is NOT
// a gate: it reads 0 or stale-nonzero on the same screen across runs.)
constexpr uint32_t PLAY_CURSOR = 0x09B3FA30u;
constexpr uint32_t PLAY_MAX = 0x09B3FA38u;
static const char* kPlayEntries[3] = { "Casual", "Average", "Hardcore" };

// ---- Codex ANSWER3 objects (doc s101; VALIDATED LIVE on the board pause menu) ----
// battle_ui_root holder (vaddr 0x00394940): pause widget W = [holder] + 0x234.
// index [W+0x3C], count [W+0x240]; pause closed reads idx -1 / count 0.
constexpr uint32_t BATTLE_ROOT_HOLDER = 0x08B98940u;
constexpr uint32_t PAUSE_WIDGET_OFF   = 0x234u;

// ---- Board chains (ANSWER5, s105; VALIDATED LIVE: cursor tracks, DP spends/refunds) ----
// M = [0x08B98940]; P = [M+0x118]; B = [P+0x04]; T = [B+0x0C]; D = [B+0x10].
// highlight (x,y) = u8[D+0x194], u8[D+0x195]; origin = u8[[D+0x38]+0x02], +0x03.
// Progress: G = [0x08B99338]; chapter = u8[M+0x120]; C = G+0x1AE80+chapter*0xF74;
//   slot = u8[C+2]; R = C+slot*0x314+8; DP = s16[R+6].
constexpr uint32_t PROGRESS_HOLDER = 0x08B99338u;
constexpr uint32_t OFF_P = 0x118u, OFF_B = 0x04u, OFF_T = 0x0Cu, OFF_D = 0x10u;
constexpr uint32_t OFF_HX = 0x194u, OFF_HY = 0x195u, OFF_DORG = 0x38u;
constexpr uint32_t OFF_CH = 0x120u, CH_BASE = 0x1AE80u, CH_STRIDE = 0xF74u;
constexpr uint32_t SLOT_STRIDE = 0x314u, OFF_DP = 0x06u;

// ---- Battle participants (ANSWER8/8B, s112; VALIDATED LIVE incl. defeat state) ----
// BM = [0x08B955A0] (heap manager); P0 = [BM+0x14]; P1 = [P0+0x2F0] (paired);
// next = [P+0x4EA8]; S = [P+0x51C]; HPmax = u16[S+8]; dmg = u16[S+2];
// HPcur = max(0, max - dmg); BRV = s16[S+0x0E]; base = s16[S+0x10];
// EX = float[S+0x14] (full at 10000); pos = floats[P+0x80/+0x84/+0x88].
// Lock-on state + EX-core objects NOT YET FOUND (next RE task).
constexpr uint32_t BATTLE_MGR_HOLDER = 0x08B955A0u;
constexpr uint32_t OFF_FIGHTERS = 0x14u, OFF_PAIR = 0x2F0u, OFF_NEXT = 0x4EA8u;
constexpr uint32_t OFF_STAT = 0x51Cu;
constexpr uint32_t OFF_HPMAX = 0x08u, OFF_HPDMG = 0x02u;
constexpr uint32_t OFF_BRV = 0x0Eu, OFF_BRVBASE = 0x10u, OFF_EX = 0x14u;
constexpr float EX_FULL = 10000.0f;
constexpr uint32_t OFF_PX = 0x80u, OFF_PY = 0x84u, OFF_PZ = 0x88u;

// ---- Dense grid (ANSWER7, s108; VALIDATED LIVE: 8x5 map, west byte 0x00) ----
// G = [B+8]; A = [G+0]; cells = [G+4]; w = u8[A], h = u8[A+1];
// cell(x,y) = u8[cells + y*w + x]; legal = (f&2) || (f && !(f&0x2C)).
// Marker array: N = [T+4], 32 slots stride 0x10, key u8[+0], x/y s8[+2/+3].
constexpr uint32_t OFF_G = 0x08u;
constexpr uint32_t MARK_SLOTS = 32u, MARK_STRIDE = 0x10u;

static const Host* g_host = nullptr;
// EX-gauge jump detector for the cue's core pulse. The gauge is the player's own EX value;
// its only writer is battle event 0x3C (decomp, section 117), so a jump between frames is
// an absorption (an EX Force orb or an EX Core). -1 = no previous sample (first frame, or
// left battle), which re-arms cleanly so a stale delta can never fire across a gap.
static float g_prevEx = -1.0f;
//
// THRESHOLD IS MEASURED, NOT GUESSED. 5,079 frame-to-frame gauge deltas recorded from a
// live battle gave: min -888.000 (the EX Mode spend/Burst, a DROP), p50/p90/p99 0.000,
// p99.9 48.000, max +192.000; frames at >=250: zero, >=100: two, >=50: four. So 250 clears
// every ordinary gain seen with margin, which is what keeps the pulse off EX Force noise.
// ⚠ WHAT IS NOT MEASURED: the size of a real EX Core pickup. The game's own design says a
// core fills a large part of the gauge where an orb is "a tiny amount", so a core should
// exceed this -- but until a core collection is observed live, that is an inference, and if
// the pulse turns out never to fire in play THIS is the number to lower first.
static constexpr float EX_GAIN_THRESHOLD = 250.0f;
// W = the CURRENT menu's list widget (index at W+0x3C, count at W+0x240).
// 0 = not tracked yet. Heap addresses shift per boot, so this is re-discovered
// from static holders on every use -- never a constant, never cached across menus.
static uint32_t g_widgetRoot = 0;
// True when the harness explicitly pinned the widget (it owns the validity claim);
// false when the adapter discovered it (may go stale when the menu closes).
static bool g_widgetPinned = false;
// OSK echo live flag (state owned by the OSK block below; declared up here
// because CmdMenuState needs it).
static bool g_oskLive = false;

static uint8_t u8(uint32_t a) { return g_host ? g_host->read8(g_host->ctx, a) : 0; }
static uint16_t u16(uint32_t a) { return g_host ? g_host->read16(g_host->ctx, a) : 0; }
static uint32_t u32(uint32_t a) { return g_host ? g_host->read32(g_host->ctx, a) : 0; }

// Speech routed through the announcement queue with a per-site group and
// priority. AdapterNoteSpoken stays the first gate for automatic lines
// (exact-repeat suppression; High passes); the queue adds replacement,
// pacing, and interruption. When
// the host predates the queue (announce_q null), fall back to the direct
// wire, barging only for High.
static void Say(const char* s, const char* group, oga::Priority pri)
{
    // High = the player asked, so it always speaks (announcement-queue.md:
    // "High items bypass dedup"). It is still noted, so an automatic
    // repeat of the same line right after stays quiet.
    if (!oga::AdapterNoteSpoken(s) && pri != oga::Priority::High) return;
    if (g_host && g_host->announce_q)
        oga::announce(g_host->announce_q,
                      oga::Announcement{s, pri, group, nullptr, 0, 0, -1},
                      g_host->now_ms);
    else if (g_host && g_host->speak)
        g_host->speak(g_host->ctx, s, pri == oga::Priority::High);
}

// QTE prompts are timed and sequential: every prompt speaks, even two
// identical prompts in a row ("Up! ... Up!" are separate steps). Normal
// priority, "qte" group, no dedup key — so the queue never merges them.
static void SayRaw(const char* s)
{
    if (g_host && g_host->announce_q)
        oga::announce(g_host->announce_q,
                      oga::Announcement{s, oga::Priority::Normal, "qte", nullptr, 0, 0, -1},
                      g_host->now_ms);
    else if (g_host && g_host->speak)
        g_host->speak(g_host->ctx, s, false);
}

static bool InRam(uint32_t a) { return a >= RAM_LO && a < RAM_HI; }

/// The harness may pin a known-live widget directly. Prefer discovery: heap
/// addresses shift per boot, so a pinned widget is only valid for its own menu.
void SetWidgetRoot(uint32_t w) { g_widgetRoot = w; g_widgetPinned = (w != 0); }
uint32_t WidgetRoot(void) { return g_widgetRoot; }

/// Discover the pause-menu widget from its static holder (Codex ANSWER3, s101).
/// Returns 0 unless the widget looks live (count 1..7, index in range): a closed
/// pause menu reads count 0, and we refuse that rather than track a dead object.
uint32_t DiscoverPauseWidget(void)
{
    if (!g_host) return 0;
    uint32_t root = u32(BATTLE_ROOT_HOLDER);
    if (!InRam(root) || (root & 3)) return 0;
    uint32_t w = root + PAUSE_WIDGET_OFF;
    uint32_t cnt = u32(w + CNT_OFF);
    if (cnt == 0 || cnt > ELT_CAP) return 0;
    int32_t idx = (int32_t) u32(w + IDX_OFF);
    if (idx < 0 || (uint32_t) idx >= cnt) return 0;
    return w;
}

static uint32_t BoardDispatcher(void);  // defined with the board chain below

/// Title-menu fingerprints: content checks on the menu table, the
/// LINK -> widget -> descriptor chain including the descriptor back-link,
/// and the cursor struct tag. All cheap reads; any mismatch means "not the
/// proven layout" (fall through, stay silent).
static bool TitleFingerprintsOk(void)
{
    if (!g_host) return false;
    if (u32(TITLE_TABLE + TITLE_DESC_CNT) != 4) return false;
    if (u32(TITLE_TABLE + TITLE_DESC_E0) != 1) return false;
    if (u32(TITLE_TABLE + TITLE_DESC_E0 + 4) != 0x00190012u) return false;
    if (u32(TITLE_CURSOR_TAG) != 1) return false;
    uint32_t w = u32(TITLE_LINK);
    if (!InRam(w) || (w & 3)) return false;
    if (u32(w) != TITLE_WDESC) return false;
    if (u32(w + TITLE_W_CNT) != 4) return false;
    if (u32(TITLE_WDESC + 4) != w) return false;  // back-link: pair is live
    return true;
}

/// Title cursor 0..2, or -1 when the title menu is not live here. The title
/// speaks only when no board is live (dispatcher 0), so stale pins can never
/// talk over gameplay. NOTE: the battle holder is nonzero even on the title
/// screen, so it must NOT be used as the veto -- only the dispatcher walk.
static int TitleIndex(void)
{
    if (!TitleFingerprintsOk()) return -1;
    uint32_t bd = BoardDispatcher();
    if (bd != 0) return -1;
    uint32_t idx = u32(TITLE_CURSOR);
    if (idx > 2) return -1;
    return (int) idx;
}

// ---- Data Setup > Bonus Day (host-RE sS1-S3; same build) ----
// "Which day of the week do you play the most?": Mon..Sun. Same setup-menu
// struct as Play Plan (cursor 09B3FA30), new content: max 6. The item-array
// heap (08bfxxxx) shifts run to run past the OSK flow, so NO item address
// is pinned: screen ID is cursor-valid + max==6 + no board live. A future
// 7-item menu will need its own discriminator (shots catch mis-speech).
// Entry names are fixed game data verified against the screen.
static const char* kBonusEntries[7] =
    { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };

/// Bonus Day cursor 0..6, or -1 when that screen is not live.
static int BonusIndex(void)
{
    if (u32(PLAY_CURSOR) > 6) return -1;
    if (u32(PLAY_MAX) != 6) return -1;
    if (BoardDispatcher() != 0) return -1;
    return (int) u32(PLAY_CURSOR);
}

/// Play Plan cursor 0..2, or -1 when that screen is not live. The setup
/// struct does not exist on the title screen (garbage there), so a valid
/// cursor+max is sufficient with the dispatcher gate. Play takes precedence
/// over title: the title's structs linger intact into the setup flow, so
/// title must defer when play validates (checked by call order).
static int PlayIndex(void)
{
    if (u32(PLAY_CURSOR) > 2) return -1;
    if (u32(PLAY_MAX) != 2) return -1;
    if (BoardDispatcher() != 0) return -1;
    return (int) u32(PLAY_CURSOR);
}

/// Data Setup > "Proceed with these settings?" YES/NO confirm: the setup
/// struct's third content mode (LIVE-VERIFIED 2026-10-24, bench probes
/// 7-9): same cursor, max == 1, cursor 0 = YES / 1 = NO (LEFT/RIGHT move
/// it; a full-region RAM diff between the two selections changed exactly
/// this one word). Neither dialog system wakes for it (DLG slot reads 0;
/// the story pair reads (3,5)), and the title structs linger fingerprint-
/// valid underneath, so without this gate the watch announces "New Game.
/// Row 1 of 3." over the prompt. Checked before the title everywhere the
/// setup screens are, like Play/Bonus. An overwrite-data confirm in the
/// same flow would share the widget and read identically -- benign.
static int SetupConfirmIndex(void)
{
    if (u32(PLAY_CURSOR) > 1) return -1;
    if (u32(PLAY_MAX) != 1) return -1;
    if (BoardDispatcher() != 0) return -1;
    return (int) u32(PLAY_CURSOR);
}

static bool ManagerOk(void)
{
    uint32_t m = u32(MGR_SLOT);
    return InRam(m) && (m & 3) == 0;
}

/// Read the selection index with the same validation FUN_00250538 applies:
/// 0 <= idx < count else -1. Returns -2 when no widget root is tracked.
static int SelectionIndex(uint32_t* countOut)
{
    if (countOut) *countOut = 0;
    if (!g_widgetRoot || !InRam(g_widgetRoot)) return -2;
    uint32_t w = g_widgetRoot;   // g_widgetRoot IS the widget (index W+0x3C)
    int32_t idx = (int32_t) u32(w + IDX_OFF);
    uint32_t cnt = u32(w + CNT_OFF);
    if (countOut) *countOut = cnt;
    if (cnt == 0 || cnt > ELT_CAP) return NO_SELECTION;
    if (idx < 0 || (uint32_t) idx >= cnt) return NO_SELECTION;
    return (int) idx;
}

/// Walk the board chain M -> P -> B -> D. Returns D (dispatcher) or 0.
/// Every hop is validated (in RAM, aligned); 0 means "board not available".
static uint32_t BoardDispatcher(void)
{
    if (!g_host) return 0;
    uint32_t m = u32(BATTLE_ROOT_HOLDER);
    if (!InRam(m) || (m & 3)) return 0;
    uint32_t p = u32(m + OFF_P);
    if (!InRam(p) || (p & 3)) return 0;
    uint32_t b = u32(p + OFF_B);
    if (!InRam(b) || (b & 3)) return 0;
    uint32_t d = u32(b + OFF_D);
    if (!InRam(d) || (d & 3)) return 0;
    return d;
}

/// Walk M -> P -> B, returning B (board bundle) or 0. Shared by grid + markers.
static uint32_t BoardBundle(void)
{
    if (!g_host) return 0;
    uint32_t m = u32(BATTLE_ROOT_HOLDER);
    if (!InRam(m) || (m & 3)) return 0;
    uint32_t p = u32(m + OFF_P);
    if (!InRam(p) || (p & 3)) return 0;
    uint32_t b = u32(p + OFF_B);
    if (!InRam(b) || (b & 3)) return 0;
    return b;
}

struct Grid {
    uint32_t cells;
    uint32_t w, h;
    bool ok;
};

/// Read the dense grid header. Validates dimensions (boards are small).
static Grid BoardGrid(uint32_t b)
{
    Grid g = {0, 0, 0, false};
    if (!b) return g;
    uint32_t gg = u32(b + OFF_G);
    if (!InRam(gg) || (gg & 3)) return g;
    uint32_t a = u32(gg + 0);
    uint32_t cells = u32(gg + 4);
    if (!InRam(a) || !InRam(cells)) return g;
    uint32_t w = u8(a), h = u8(a + 1);
    if (w == 0 || w > 60 || h == 0 || h > 60) return g;
    if (!InRam(cells + w * h - 1)) return g;
    g.cells = cells; g.w = w; g.h = h; g.ok = true;
    return g;
}

/// The game's own rule (FUN_001b72e4): in-bounds plus flag test.
static bool GridLegal(const Grid& g, int x, int y)
{
    if (!g.ok) return false;
    if (x < 0 || y < 0 || (uint32_t) x >= g.w || (uint32_t) y >= g.h) return false;
    uint32_t f = u8(g.cells + (uint32_t) y * g.w + (uint32_t) x);
    return (f & 0x02) != 0 || (f != 0 && (f & 0x2Cu) == 0);
}

/// Marker catalog type names, semantically verified via the game's own tile text
/// Enemy species names, verified live one board at a time (no guessing):
///   Trunks board: 0x30 = False Hero (tooltip OCR + battle + Opponent Info).
///   Cecil board (EPYON 100% save, Destiny Odyssey IV): 0x137 = Delusory
///   Knight (Opponent Info OCR: Lv 1, HP 338), 0x138 = Transient Lion,
///   0x139 = Imaginary Soldier, 0x13A = Capricious Thief (tooltip OCR).
/// The species key is s16[O+10] (O = [C+8] + [K + key*4], C = [T+0]); keys are
/// globally unique per enemy (Trunks base 0x30, Cecil base 0x137). Unknown
/// keys keep enemy and are logged so the next board run can extend the map.
///   Terra board (EPYON 100% save, Destiny Odyssey VI, ch.5 Lunar
///   Subterrane): 0x177 = Phantasmal Girl (tooltip OCR Lv 1, HP 338),
///   0x178 = Delusory Knight (tooltip OCR Lv 2); 0x179-0x17D pending.
/// NOTE: field +4 of the species record is NOT the pool index (falsified:
/// 0x37 renders pool entry 13, not 10), and pool indices are not spoken --
/// only the table below, every entry live-verified, is ever announced.
struct EnemySpecies { uint32_t key; const char* name; };
static const EnemySpecies kEnemySpecies[] = {
    { 0x30u, "False Hero" },
    // Prologue board 2 (fresh-game lineage, live 2026-10-25): the same
    // species under a different per-board key -- the game's piece info
    // box reads "False Hero", battle at the Sanctuary.
    { 0x97u, "False Hero" },
    { 0x137u, "Delusory Knight" },
    { 0x138u, "Transient Lion" },
    { 0x139u, "Imaginary Soldier" },
    { 0x13Au, "Capricious Thief" },
    { 0x177u, "Phantasmal Girl" },
    { 0x178u, "Delusory Knight" },
};
static const char* EnemySpeciesName(uint32_t o)
{
    if (!InRam(o + 11)) return nullptr;
    int16_t key = (int16_t) (uint16_t) (u8(o + 10) | ((uint32_t) u8(o + 11) << 8));
    for (size_t i = 0; i < sizeof(kEnemySpecies) / sizeof(kEnemySpecies[0]); i++)
        if ((int16_t) kEnemySpecies[i].key == key) return kEnemySpecies[i].name;
    if (g_host && g_host->log && key != 0) {
        // Log each unknown key once (with its value, so a board run can
        // extend the table): this runs per frame while the cursor rests
        // on an unmapped enemy, and an unadorned line per frame buries
        // the log it was meant to inform.
        static int16_t s_lastUnknownKey = 0;
        if (key != s_lastUnknownKey) {
            s_lastUnknownKey = key;
            char lg[64];
            snprintf(lg, sizeof(lg), "board unknown enemy key 0x%X.",
                     (unsigned) (uint16_t) key);
            g_host->log(g_host->ctx, lg);
        }
    }
    return nullptr;
}
///
/// (s110): type 0 = enemy ("False... Lv 1 BATTLE..."), type 4 = potion ("Potion /
/// Restores HP and EX Gauge to 100%."), type 5 = Stigma ("Stigma of Chaos /
/// Engaging this piece finishes the level."). Catalog walk: K = [C+4], O = [C+8] +
/// [K + key*4]; type = s16[O+4], where C = [T+0]. Unlisted types speak as
/// "unknown object" -- never guessed.
static const char* MarkerTypeName(uint32_t cobj, uint32_t key, uint32_t* typeOut)
{
    if (typeOut) *typeOut = 0xFFFFFFFFu;
    if (!InRam(cobj) || (cobj & 3)) return nullptr;
    uint32_t ktab = u32(cobj + 4);
    uint32_t base = u32(cobj + 8);
    if (!InRam(ktab) || !InRam(base)) return nullptr;
    uint32_t off = u32(ktab + key * 4);
    if (off > 0x10000u) return nullptr;
    uint32_t o = base + off;
    if (!InRam(o + 6)) return nullptr;
    uint32_t ty = (uint32_t) (uint16_t) (u8(o + 4) | ((uint32_t) u8(o + 5) << 8));
    if (typeOut) *typeOut = ty;
    switch (ty) {
        case 0: {
            const char* sp = EnemySpeciesName(o);
            return sp ? sp : "enemy";
        }
        case 4: return "potion";
        case 5: return "Stigma of Chaos";
        default: return nullptr;
    }
}

static void CmdDirections(void)
{
    if (!ManagerOk()) { Say("Not ready.", "dir", oga::Priority::High); return; }
    uint32_t d = BoardDispatcher();
    if (!d) { Say("No board.", "dir", oga::Priority::High); return; }
    Grid g = BoardGrid(BoardBundle());
    if (!g.ok) { Say("Board unreadable.", "dir", oga::Priority::High); return; }
    int hx = u8(d + OFF_HX), hy = u8(d + OFF_HY);
    if (hx > 60 || hy > 60) { Say("Cursor unreadable.", "dir", oga::Priority::High); return; }
    static const char* names[4] = {"west", "east", "north", "south"};
    static const int dx[4] = {-1, 1, 0, 0};
    static const int dy[4] = {0, 0, -1, 1};
    char open[64] = {0}, shut[64] = {0};
    for (int i = 0; i < 4; i++) {
        bool ok = GridLegal(g, hx + dx[i], hy + dy[i]);
        snprintf(open + strlen(open), sizeof(open) - strlen(open), "%s%s",
                 (ok && open[0]) ? ", " : "", ok ? names[i] : "");
        snprintf(shut + strlen(shut), sizeof(shut) - strlen(shut), "%s%s",
                 (!ok && shut[0]) ? ", " : "", !ok ? names[i] : "");
    }
    char line[160];
    if (!open[0]) {
        snprintf(line, sizeof(line), "Blocked: %s.", shut);
    } else if (!shut[0]) {
        snprintf(line, sizeof(line), "Open: %s.", open);
    } else {
        snprintf(line, sizeof(line), "Open: %s. Blocked: %s.", open, shut);
    }
    Say(line, "dir", oga::Priority::High);
    // Caveat (s108): the grid recipe approves cells the marker/story stage may
    // still gate (observed once at (6,2)). Grid-legal is necessary, not sufficient.
}

static void CmdMarkers(void)
{
    if (!ManagerOk()) { Say("Not ready.", "markers", oga::Priority::High); return; }
    uint32_t b = BoardBundle();
    if (!b) { Say("No board.", "markers", oga::Priority::High); return; }
    uint32_t t = u32(b + OFF_T);
    if (!InRam(t) || (t & 3)) { Say("No board.", "markers", oga::Priority::High); return; }
    uint32_t n = u32(t + 4);
    if (!InRam(n) || (n & 3)) { Say("No board.", "markers", oga::Priority::High); return; }
    uint32_t d = BoardDispatcher();
    int hx = -1, hy = -1;
    if (d) { hx = u8(d + OFF_HX); hy = u8(d + OFF_HY); }
    char line[192];
    int found = 0;
    for (uint32_t i = 0; i < MARK_SLOTS; i++) {
        uint32_t e = n + i * MARK_STRIDE;
        if (!InRam(e + MARK_STRIDE - 1)) break;
        int mx = (int) (int8_t) u8(e + 2), my = (int) (int8_t) u8(e + 3);
        uint32_t fl = u8(e + 0x0C), key = u8(e + 0);
        bool active = !(mx == 0 && my == 0 && fl == 0 && key == 0);
        if (!active) continue;
        found++;
        uint32_t ty = 0xFFFFFFFFu;
        const char* name = MarkerTypeName(u32(t), key, &ty);
        char what[48];
        if (name) {
            snprintf(what, sizeof(what), "%s", name);
        } else if (ty != 0xFFFFFFFFu) {
            snprintf(what, sizeof(what), "unknown %u", ty);
        } else {
            snprintf(what, sizeof(what), "tile");
        }
        if (found == 1) {
            if (hx >= 0 && mx == hx && my == hy) {
                snprintf(line, sizeof(line),
                         "%s here at %d, %d.", what, mx, my);
            } else if (hx >= 0) {
                int dx = mx - hx, dy = my - hy;
                char dir[32];
                snprintf(dir, sizeof(dir), "%s%s",
                         dy < 0 ? "north" : (dy > 0 ? "south" : ""),
                         dx < 0 ? "west" : (dx > 0 ? "east" : ""));
                int dist = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
                snprintf(line, sizeof(line),
                         "%s %s %d away at %d, %d.",
                         what, dir[0] ? dir : "here", dist, mx, my);
            } else {
                snprintf(line, sizeof(line),
                         "%s at %d, %d.", what, mx, my);
            }
            Say(line, "markers", oga::Priority::High);
        }
    }
    if (!found) {
        Say("No tiles.", "markers", oga::Priority::High);
        return;
    }
    if (found > 1) {
        snprintf(line, sizeof(line), "%d tiles. First spoken.", found);
        Say(line, "markers", oga::Priority::High);
    }
    // NOTE: unlisted catalog types speak as "unknown object type N"; an unreadable
    // catalog speaks as "tile". Names are never guessed (s110).
}

/// Authoritative DP (s16 progress record). Returns -1000 when unreadable.
static int BoardDP(void)
{
    if (!g_host) return -1000;
    uint32_t m = u32(BATTLE_ROOT_HOLDER);
    uint32_t g = u32(PROGRESS_HOLDER);
    if (!InRam(m) || !InRam(g)) return -1000;
    uint32_t ch = u8(m + OFF_CH);
    if (ch > 40) return -1000;
    uint32_t c = g + CH_BASE + ch * CH_STRIDE;
    if (!InRam(c)) return -1000;
    uint32_t slot = u8(c + 2);
    if (slot > 4) return -1000;
    uint32_t r = c + slot * SLOT_STRIDE + 8;
    if (!InRam(r + OFF_DP + 1)) return -1000;
    return (int) (int16_t) ((u8(r + OFF_DP + 1) << 8) | u8(r + OFF_DP));
}

/// Title/setup row speech (Bonus Day, Play Plan, pre-game title). Returns true
/// when one of those screens is live and spoke. Deliberately OUTSIDE the
/// manager gate: on-device the manager slot is not live on the pre-game title,
/// so gating these screens on ManagerOk() (here and in Ready() below) left the
/// New/Load title silent behind "Game state is not ready yet." The fingerprints
/// plus cursor re-read are the validity claim, not the manager.
/// Screen precedence, newest-flow-first: setup screens allocate after the
/// title, and the title's structs linger, so Bonus Day, then Play Plan,
/// then title.
static bool SpeakTitleSetup(void)
{
    int ci = SetupConfirmIndex();
    if (ci >= 0) {
        char line[96];
        snprintf(line, sizeof(line), "%s. Row %d of 2.", ci == 0 ? "YES" : "NO", ci + 1);
        Say(line, "dialog", oga::Priority::High);
        return true;
    }
    int bi = BonusIndex();
    if (bi >= 0) {
        char line[96];
        snprintf(line, sizeof(line), "Bonus Day. %s. Row %d of 7.", kBonusEntries[bi], bi + 1);
        Say(line, "title", oga::Priority::High);
        return true;
    }
    int pi = PlayIndex();
    if (pi >= 0) {
        char line[96];
        snprintf(line, sizeof(line), "Play Plan. %s. Row %d of 3.", kPlayEntries[pi], pi + 1);
        Say(line, "title", oga::Priority::High);
        return true;
    }
    int ti = TitleIndex();
    if (ti >= 0) {
        char line[96];
        snprintf(line, sizeof(line), "%s. Row %d of 3.", kTitleEntries[ti], ti + 1);
        Say(line, "title", oga::Priority::High);
        return true;
    }
    return false;
}

static void CmdWhereAmI(void)
{
    if (SpeakTitleSetup()) return;
    if (!ManagerOk()) { Say("Not ready.", "whereami", oga::Priority::High); return; }
    // Board first when no menu widget is live: pause widget validates itself
    // (count 1..7), so a live pause menu still wins via the pinned root below.
    if (!g_widgetRoot) {
        g_widgetRoot = DiscoverPauseWidget();
        g_widgetPinned = false;
    }
    if (g_widgetRoot) {
        uint32_t cnt = 0;
        int idx = SelectionIndex(&cnt);
        if (idx >= 0) {
            char line[96];
            snprintf(line, sizeof(line), "Row %d of %u.", idx + 1, cnt);
            Say(line, "whereami", oga::Priority::High);
            return;
        }
        // Explicitly pinned widgets speak for their menu even when empty.
        if (g_widgetPinned) { Say("No selection.", "whereami", oga::Priority::High); return; }
        // Auto-discovered widgets go stale when the menu closes: clear and
        // fall through to the board instead of announcing a dead menu.
        g_widgetRoot = 0;
    }
    uint32_t d = BoardDispatcher();
    if (!d) { Say("Not tracked yet.", "whereami", oga::Priority::High); return; }
    int dp = BoardDP();
    uint32_t hx = u8(d + OFF_HX), hy = u8(d + OFF_HY);
    uint32_t org = u32(d + OFF_DORG);
    uint32_t ox = 999, oy = 999;
    if (InRam(org)) { ox = u8(org + 2); oy = u8(org + 3); }
    char line[128];
    if (hx > 60 || hy > 60 || ox > 60 || oy > 60) {
        Say("Board unreadable.", "whereami", oga::Priority::High);
        return;
    }
    if (dp == -1000) {
        snprintf(line, sizeof(line), "%u, %u. Origin %u, %u.", hx, hy, ox, oy);
    } else if (hx == ox && hy == oy) {
        snprintf(line, sizeof(line), "DP %d. Home %u, %u.", dp, hx, hy);
    } else {
        snprintf(line, sizeof(line), "DP %d. %u, %u. Origin %u, %u.",
                 dp, hx, hy, ox, oy);
    }
    Say(line, "whereami", oga::Priority::High);
    // TODO: item names (tag->string mapping open), available directions (tile-table
    // owner open), nearby objects. Position only until proven -- never a guess.
}

static float f32(uint32_t a)
{
    if (!g_host) return 0.0f;
    uint32_t v = g_host->read32(g_host->ctx, a);
    float f;
    memcpy(&f, &v, 4);
    return f;
}

struct Fighter {
    uint32_t p;
    uint32_t s;
    uint32_t hpMax, hpDmg;
    int brv, brvBase;
    float ex;
    float x, y, z;
    bool ok;
};

static Fighter ReadFighter(uint32_t p)
{
    Fighter f = {0, 0, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, false};
    if (!InRam(p) || (p & 3)) return f;
    uint32_t s = u32(p + OFF_STAT);
    if (!InRam(s) || (s & 1)) return f;
    f.p = p; f.s = s;
    f.hpMax = u16(s + OFF_HPMAX);
    f.hpDmg = u16(s + OFF_HPDMG);
    f.brv = (int) (int16_t) u16(s + OFF_BRV);
    f.brvBase = (int) (int16_t) u16(s + OFF_BRVBASE);
    f.ex = f32(s + OFF_EX);
    if (f.hpMax == 0 || f.hpMax > 99999) return f;
    if (f.hpDmg > f.hpMax + 5000) return f;   // overkill margin (defeat lingers)
    if (f.ex < 0.0f || f.ex > EX_FULL) return f;
    f.x = f32(p + OFF_PX); f.y = f32(p + OFF_PY); f.z = f32(p + OFF_PZ);
    if (f.x != f.x || f.y != f.y || f.z != f.z) return f;  // NaN guard
    if (f.x > 1e6f || f.x < -1e6f || f.y > 1e6f || f.y < -1e6f ||
        f.z > 1e6f || f.z < -1e6f) return f;
    f.ok = true;
    return f;
}

struct Battle {
    Fighter self;
    Fighter foe;
    bool ok;
};

/// Battle mode iff the fighter chain resolves with sane stats. P0 = self.
/// NOTE: stale defeat structs linger (HP 0) -- still battle mode ("down").
static Battle BattleFighters(void)
{
    Battle b = {Fighter(), Fighter(), false};
    if (!g_host) return b;
    uint32_t m = u32(BATTLE_MGR_HOLDER);
    if (!InRam(m) || (m & 3)) return b;
    uint32_t p0 = u32(m + OFF_FIGHTERS);
    Fighter self = ReadFighter(p0);
    if (!self.ok) return b;
    b.self = self;
    Fighter foe = ReadFighter(u32(p0 + OFF_PAIR));
    if (foe.ok) b.foe = foe;
    b.ok = true;
    return b;
}

// ---- Main menu (top-level: Story .. Options; host-RE s-main) ----
// The setup struct at 09B3FA00 survives onto the main menu with cursor+max
// zeroed, but the selection pointers stay live: [09B3FA04] (cursor sprite)
// and [09B3FA10] (selected row's banner group), where record0 -> descriptor
// -> texture pixels at desc+8. The banners play a nonstop attract reel, so
// no heap value identifies the SELECTED row (verified over ~20 runs:
// spotlight cycles, textures re-render, titles are not ASCII). The adapter
// therefore tracks the cursor itself: entry is always row 1 (verified on
// screenshots), D-pad wraps both ways (Up from row 1 -> row 8, verified),
// and the host forwards D-pad taps as MenuNext/MenuPrev alongside set_button.
// MainLive gates everything: TITLE_CURSOR==8 (left title/setup), no board,
// no battle, no setup screen (PLAY_MAX==0 -- the setup struct's max is the
// inactive signal; its CURSOR word holds garbage while inactive, exactly
// as on the title screen, and in the fresh-game lineage it still held
// garbage at the main menu, which silently killed this gate and with it
// every main-menu announcement), and the A10 chain resolves (menu UI live).
constexpr uint32_t MAIN_SELGROUP = 0x09B3FA10u;
static const char* kMainEntries[8] = { "Story Mode", "Arcade Mode",
    "Quick Battle", "Communications Mode", "PP Catalog", "Museum",
    "Player Settings", "Options" };
static bool g_menuMain = false;
static int g_menuRow = 0;
static bool MainLive(void)
{
    if (u32(TITLE_CURSOR) != 8) return false;
    if (u32(PLAY_MAX) != 0) return false;
    if (BoardDispatcher() != 0) return false;
    if (BattleFighters().ok) return false;
    uint32_t grp = u32(MAIN_SELGROUP);
    if (!InRam(grp) || (grp & 3)) return false;
    uint32_t desc = u32(grp);
    if (!InRam(desc) || (desc & 3)) return false;
    uint32_t tex = u32(desc + 8);
    if (!InRam(tex) || (tex & 3)) return false;
    return true;
}
/// Re-enter resets to row 1 (the game always opens the menu on Story Mode).
static void MenuSync(void)
{
    bool live = MainLive();
    if (live && !g_menuMain) { g_menuMain = true; g_menuRow = 0; }
    if (!live && g_menuMain) { g_menuMain = false; }
}
static void MenuSpeakRow(oga::Priority pri)
{
    char line[96];
    snprintf(line, sizeof(line), "%s. Row %d of 8.",
             kMainEntries[g_menuRow], g_menuRow + 1);
    Say(line, "menu", pri);
}
static bool g_optLive = false;  // owned by the options block below
static bool g_custLive = false;  // customize tracker state (rows owned below)
static int g_custRow = 0;
static bool g_charLive = false;  // character-select tracker (rows owned below)
static int g_charRow = 0;
static bool g_quickLive = false;  // Quickmove marker currently announced
static bool g_exReady = false;     // EX gauge full, announced
static void OptSync(void);      // defined with the options menu below
static bool DialogLive(void);   // defined with the YES/NO dialog block below
static bool StoryDlgLive(void); // defined with the story-dialog block below
static void CmdMenuState(void)
{
    MenuSync(); OptSync();
    const char* st = "MENU none";
    if (g_menuMain) st = "MENU main";
    else if (TitleIndex() >= 0) st = "MENU title";
    else if (SetupConfirmIndex() >= 0 || BonusIndex() >= 0 || PlayIndex() >= 0) st = "MENU setup";
    else if (BattleFighters().ok) st = "MENU battle";
    else if (DialogLive() || StoryDlgLive()) st = "MENU dialog";
    else if (g_custLive) st = "MENU customize";
    else if (g_oskLive) st = "MENU osk";
    else if (g_charLive) st = "MENU charselect";
    else if (BoardDispatcher() != 0) st = "MENU board";
    else if (g_optLive) st = "MENU options";
    if (g_host && g_host->log) g_host->log(g_host->ctx, st);
}

// ---- Options menu (from main row 8; host-RE s-options) ----
// Third UI system: the setup struct is freed and no pause widget exists.
// Its UI-state trio reads (6, 8, 4) iff the options list is open — main
// settles at (1,-1), board and battle-pause at (0,0). No RAM cursor was
// found (fca4 saturates at 6; 8d74 is attract junk), so the adapter tracks
// the cursor from host input exactly like the main menu: entry = row 1,
// 1:1 moves, wraps both ways, 23 rows. Values echo from verified literals
// (all On/Off rows default On; Camera Normal; Control Analog; Info Beginner);
// rows whose value sets are unverified speak name-only, never a guess.
static const uint32_t OPT_FCA4 = 0x09B3FCA4u, OPT_FCAC = 0x09B3FCACu,
                      OPT_VISN = 0x09B43468u;  // visible-count-1 while open
static const char* kOnOff[] = { "On", "Off" };
static const char* kNormInv[] = { "Normal", "Inverse" };
static const char* kCtrl[] = { "Analog Stick", "Directional Buttons" };
static const char* kBInfo[] = { "Beginner", "Normal", "Off" };
struct OptRow { const char* name; const char* const* vals; int nvals; };
static const OptRow kOptRows[23] = {
    { "Battle Tutorials", nullptr, 0 },
    { "Battle Mode", nullptr, 0 },
    { "Character Control", kCtrl, 2 },
    { "Camera: Vertical Control", kNormInv, 2 },
    { "Camera: Horizontal Control", kNormInv, 2 },
    { "Camera Auto-Follow", kOnOff, 2 },
    { "Camera Sensitivity", nullptr, 0 },
    { "Quickmove Indicator", kOnOff, 2 },
    { "Lock-on Cursor Display", kOnOff, 2 },
    { "Target Indicator", kOnOff, 2 },
    { "Lock-on at Battle Start", kOnOff, 2 },
    { "Battle Information", kBInfo, 3 },
    { "Movie at Battle Start", nullptr, 0 },
    { "Battle Voice Subtitles", kOnOff, 2 },
    { "Subtitles", kOnOff, 2 },
    { "Skip All Cutscenes", nullptr, 0 },
    { "BGM Volume", kOnOff, 2 },
    { "SFX Volume", kOnOff, 2 },
    { "Voice Volume", kOnOff, 2 },
    { "Play Plan Notification", kOnOff, 2 },
    { "Data Install", nullptr, 0 },
    { "Save Battle Replays", nullptr, 0 },
    { "Data Management", nullptr, 0 },
};
static int g_optRow = 0;
static int g_optVal[23] = { 0 };
static bool OptionsLive(void)
{
    if (u32(OPT_FCA4) != 6 || u32(OPT_FCAC) != 8 || u32(OPT_VISN) != 4)
        return false;
    if (MainLive() || TitleIndex() >= 0 || BonusIndex() >= 0 || PlayIndex() >= 0)
        return false;
    if (BattleFighters().ok) return false;
    return true;
}
static void OptSync(void)
{
    bool live = OptionsLive();
    if (live && !g_optLive) {
        g_optLive = true; g_optRow = 0;
        for (int i = 0; i < 23; i++) g_optVal[i] = 0;
    } else if (!live && g_optLive) {
        g_optLive = false;
    }
}
static void OptSpeakRow(oga::Priority pri)
{
    const OptRow& r = kOptRows[g_optRow];
    char line[128];
    if (r.vals)
        snprintf(line, sizeof(line), "%s: %s. Row %d of 23.",
                 r.name, r.vals[g_optVal[g_optRow]], g_optRow + 1);
    else
        snprintf(line, sizeof(line), "%s. Row %d of 23.", r.name, g_optRow + 1);
    Say(line, "options", pri);
}

// ---- Customize menu (story-map Triangle; host-RE mx-map1..mx-map4) ----
// Fourth UI system: Triangle on the board opens Customize (via a first-visit
// Help Manual pop-up, which the YES/NO dialog block below already detects, so
// dialog priority covers it). The 9 category rows are glyph-rendered (no ASCII
// in RAM) and a setup-family + 3x4KB wide scan came back identical map-vs-
// Customize and cursor-moved, so there is no RAM gate or cursor: the adapter
// tracks from player input exactly like the main menu. Entry = row 1
// (Abilities, glove-verified live); 1:1 moves both directions, wraps both
// ways (Up from Abilities lands Options, Down from Equipment returns -- all
// three transitions screenshot-verified). Rows 6-8 (Battlegen, Accomplishments, Shop)
// are focusable but entry-locked at story start (Cross does nothing: the game
// shows "You cannot select this yet.", mx-shop7); they unlock with story progress.
// The cursor order stays 1:1 throughout, so tracking is unaffected. Stats panel values (HP/CP/BRV/ATK)
// are display-only and unverified: rows speak name + position only, never a
// guess. CustToggle is player-in-the-loop: tap on entry, tap on exit.
// Leaving Customize for a fight always passes through battle, which clears
// the flag, so a stale flag can never speak menu rows mid-fight.
static const char* kCustRows[9] = {
    "Abilities", "Equipment", "Accessories", "Summons", "EX Mode",
    "Battlegen", "Accomplishments", "Shop", "Options",
};
static void CustSpeakRow(oga::Priority pri)
{
    char line[96];
    snprintf(line, sizeof(line), "%s. Row %d of 9.",
             kCustRows[g_custRow], g_custRow + 1);
    Say(line, "custom", pri);
}

// ---- Character select (main-menu Triangle; host-RE mx-charsel1-4) ----
// Cosmos heroes I-X as a vertical game-logo carousel, 1:1 Up/Down, wraps
// 10->1 (mx-charsel2: Tidus then Warrior of Light). No RAM gate (glyphs),
// so CharToggle is player-in-the-loop: tap on Triangle-entry, tap on exit.
// Entry always resets to Warrior of Light row 1 (mx-charsel4 re-entry probe).
// R/L do nothing here (mx-charsel3); villains are picked in a later flow
// step, not this carousel. Levels change with progression, so rows speak
// name + position only, never a level guess. Battle clears the flag.
static const char* kCharRows[10] = {
    "Warrior of Light", "Firion", "Onion Knight", "Cecil", "Bartz",
    "Terra", "Cloud", "Squall", "Zidane", "Tidus",
};
static void CharSpeakRow(oga::Priority pri)
{
    char line[96];
    snprintf(line, sizeof(line), "%s. Row %d of 10.",
             kCharRows[g_charRow], g_charRow + 1);
    Say(line, "char", pri);
}

// ---- YES/NO dialogs (suspend/quit/fight confirms; host-RE s-dialogs) ----
// A modal YES/NO prompt allocates a fixed dialog-widget slot at 08c0cc18
// (heap is boot-stable, no ASLR). Slot presence + selection both verified:
//   [08c0cc3c] == 0           : no dialog (board, pause, main, battle)
//   [08c0cc3c] != 0           : dialog live (YES/NO over pause etc.)
//   [08c0ccb0] float ~119.0   : glove/ribbon on YES (left, row 1)
//   [08c0ccb0] float ~266.0   : glove/ribbon on NO (right, row 2)
// ([08c0cc24] low-u16 mirrors 0/1 but the X float is the physical cursor, so
// it is primary.) The question text is glyph-rendered (no ASCII in RAM), so
// v1 speaks the selection only, never the question. No input tracking: every
// nav command re-reads RAM, so a dropped D-pad can never desync speech.
// NOTE: early "Right does nothing" findings were a rig bug (button 6 is
// TRIANGLE, Right is 3); with real D-pad both directions verify.
static const uint32_t DLG_SLOT = 0x08C0CC3Cu, DLG_X = 0x08C0CCB0u;
static bool DialogLive(void)
{
    if (u32(DLG_SLOT) == 0) return false;
    // The slot alone is not proof of a dialog: on the story board an
    // unrelated board object occupies it while DLG_X reads 0.00 (live
    // 2026-10-25) -- that used to announce a phantom "YES. Row 1 of 2."
    // over the board and hijack every board announcement. A real
    // dialog's hand cursor rests over its buttons (observed at rest:
    // 88..272 across the dialog families); require a plausible X.
    float x = f32(DLG_X);
    return x >= 40.0f && x <= 440.0f;
}
static int DialogSel(void)  // 0 = YES (row 1), 1 = NO (row 2)
{
    float x = f32(DLG_X);
    return (x < 200.0f) ? 0 : 1;
}
// ---- Story-mode YES/NO dialogs: second dialog system (host-RE s-dialogs) ----
// The story UI (chapter detail "Continue this story?") does NOT use the
// battle slot above: [08c0cc3c] stays 0. Its own record pair lives nearby:
//   ([08c0b508],[08c0b65c]) == (5,1) : YES selected (left, row 1)
//   ([08c0b508],[08c0b65c]) == (4,2) : NO selected (right, row 2)
//   (8,13) on the chapter detail underneath (no dialog).
// Both directions verified with real D-pad in-harness.
static const uint32_t SDLG_A = 0x08C0B508u, SDLG_B = 0x08C0B65Cu;
static bool StoryDlgLive(void)
{
    // Low u16 only: upper half is a per-record tag (ffff), not state.
    uint32_t a = u32(SDLG_A) & 0xffffu, b = u32(SDLG_B) & 0xffffu;
    return (a == 5 && b == 1) || (a == 4 && b == 2);
}
static int StoryDlgSel(void) { return (u32(SDLG_A) & 0xffffu) == 5 ? 0 : 1; }
// ---- Chapter-entry YES/NO ("Start the tutorial?"): a third dialog instance ----
// LIVE-VERIFIED 2026-10-25 (bench story3-6): this dialog DOES raise the
// battle slot ([08c0cc3c] != 0), so DialogLive() fires and the arrival YES
// announces -- but its selection is NOT the DLG_X float, which sits frozen
// at 88.0 in both states while the highlight visibly moves (the player
// hears "YES" forever, and NO never announces). Its own record pair, the
// same record family as the story pair above, sits at 08c0f154/08c0f198:
//   low16 (1,5) : YES selected     low16 (2,4) : NO selected
// A full-region YES-vs-NO RAM diff found exactly three reverting words:
// this pair, and the hand-cursor X float at 08c0eeb0 (120.0 YES / 265.0
// NO). The pair is the gate (discrete states, fail-closed, mirrors SDLG);
// where it is live it wins over DialogSel() everywhere dialogs are read.
// Liveness needs the battle slot too: unlike the story pair, this family
// never writes a clearing state, so after the dialog closes the pair sits
// STATIC at its last selection (observed (2,4) at the main menu, where it
// false-announced "NO" over the menu) -- but the slot reads 0 there, and
// it is raised for the whole life of the real dialog.
static const uint32_t CDLG_A = 0x08C0F154u, CDLG_B = 0x08C0F198u;
static bool ChapterDlgLive(void)
{
    if (!DialogLive()) return false;
    uint32_t a = u32(CDLG_A) & 0xffffu, b = u32(CDLG_B) & 0xffffu;
    return (a == 1 && b == 5) || (a == 2 && b == 4);
}
static int ChapterDlgSel(void) { return (u32(CDLG_A) & 0xffffu) == 1 ? 0 : 1; }
static bool AnyDialogLive(void) { return DialogLive() || StoryDlgLive() || ChapterDlgLive(); }
static int AnyDialogSel(void)
{
    if (ChapterDlgLive()) return ChapterDlgSel();
    return DialogLive() ? DialogSel() : StoryDlgSel();
}
static void DlgSpeak(oga::Priority pri)
{
    int s = AnyDialogSel();
    char b[64];
    snprintf(b, sizeof b, "%s. Row %d of 2.", s == 0 ? "YES" : "NO", s + 1);
    Say(b, "dialog", pri);
}

static uint32_t FighterHP(const Fighter& f)
{
    uint32_t cur = f.hpMax > f.hpDmg ? f.hpMax - f.hpDmg : 0;
    return cur;
}

static void CmdBattleSelf(void)
{
    Battle b = BattleFighters();
    if (!b.ok) { Say("No battle.", "self", oga::Priority::High); return; }
    char line[128];
    if (FighterHP(b.self) == 0) {
        Say("Down. Retry or flee.", "self", oga::Priority::High);
        return;
    }
    snprintf(line, sizeof(line), "HP %u of %u. Bravery %d. EX %d.",
             FighterHP(b.self), b.self.hpMax, b.self.brv,
             (int) (b.self.ex / 100.0f));
    Say(line, "self", oga::Priority::High);
}

static float VecDist(float x0, float y0, float z0, float x1, float y1, float z1)
{
    float dx = x1 - x0, dy = y1 - y0, dz = z1 - z0;
    float dist = dx * dx + dy * dy + dz * dz;
    // sqrt without libm dependency.
    float lo = 0.0f, hi = dist > 1.0f ? dist : 1.0f;
    for (int i = 0; i < 24; i++) {
        float mid = (lo + hi) * 0.5f;
        if (mid * mid < dist) lo = mid; else hi = mid;
    }
    return lo;
}

static void CmdBattleFoe(void)
{
    Battle b = BattleFighters();
    if (!b.ok || !b.foe.ok) { Say("No opponent.", "foe", oga::Priority::High); return; }
    float d = VecDist(b.self.x, b.self.y, b.self.z, b.foe.x, b.foe.y, b.foe.z);
    float dy = b.foe.y - b.self.y;
    char vert[16];
    if (dy > 5.0f) snprintf(vert, sizeof(vert), ", above you");
    else if (dy < -5.0f) snprintf(vert, sizeof(vert), ", below you");
    else vert[0] = 0;
    char line[192];
    snprintf(line, sizeof(line), "Enemy HP %u of %u. Bravery %d. %d away%s.",
             FighterHP(b.foe), b.foe.hpMax, b.foe.brv, (int) d, vert);
    Say(line, "foe", oga::Priority::High);
}

/// Lock target (ANSWER9, s114; VALIDATED LIVE: enemy-lock state + 8-entry list).
/// P+0x2EC: null = off; == P+0x2F0 (enemy) = enemy; else alternate object, which
/// under the player-confirmed L1 ring (enemy -> ex-core -> off) is the EX core.
/// An alternate target is only exposed while present in the M+0x0C/+0x490 list
/// (lifecycle rule: disappearance = consumed/retired).
static void CmdLock(void)
{
    Battle b = BattleFighters();
    if (!b.ok) { Say("No battle.", "lock", oga::Priority::High); return; }
    uint32_t m = u32(BATTLE_MGR_HOLDER);
    uint32_t enemy = u32(b.self.p + OFF_PAIR);
    uint32_t tgt = u32(b.self.p + 0x2ECu);
    char line[192];
    if (tgt == 0) {
        Say("Lock off.", "lock", oga::Priority::High);
        return;
    }
    if (tgt == enemy) {
        if (!b.foe.ok) { Say("No opponent.", "lock", oga::Priority::High); return; }
        float d = VecDist(b.self.x, b.self.y, b.self.z, b.foe.x, b.foe.y, b.foe.z);
        snprintf(line, sizeof(line), "Locked. %d away.", (int) d);
        Say(line, "lock", oga::Priority::High);
        return;
    }
    // Alternate: verify list membership before exposing. (Self is also listed but
    // can never be a lock target; refuse it rather than mislabel it a core.)
    bool listed = false;
    if (InRam(m) && !(m & 3)) {
        uint32_t o = u32(m + 0x0Cu);
        for (int i = 0; i < 64 && InRam(o) && !(o & 3) && o != 0; i++) {
            if (o == tgt) { listed = true; break; }
            o = u32(o + 0x490u);
        }
    }
    if (!listed) {
        Say("Lock lost.", "lock", oga::Priority::High);
        return;
    }
    if (tgt == b.self.p) {
        Say("Lock lost.", "lock", oga::Priority::High);
        return;
    }
    if (!InRam(tgt + 0x88u)) {
        Say("Lock lost.", "lock", oga::Priority::High);
        return;
    }
    float tx = f32(tgt + OFF_PX), ty = f32(tgt + OFF_PY), tz = f32(tgt + OFF_PZ);
    if (tx != tx || ty != ty || tz != tz) {
        Say("Lock lost.", "lock", oga::Priority::High);
        return;
    }
    float d = VecDist(b.self.x, b.self.y, b.self.z, tx, ty, tz);
    snprintf(line, sizeof(line), "EX core. %d away.", (int) d);
    Say(line, "lock", oga::Priority::High);
    // BEACON CONTRACT (app audio layer, not this adapter): while locked, the target
    // stays centered; the app beeps low with rate rising as this distance closes.
    // This command is the on-demand equivalent; per-frame beeping needs a query API
    // the current Adapter interface does not provide yet.
}

/// Silent per-frame battle snapshot for the host cue synth (adapter.h CueSnapshot).
///
/// READ-ONLY AND SPEECH-FREE, deliberately: this runs every frame, and anything that
/// spoke here would flood the announcement queue that paces the player's answers. It
/// reuses the exact reads CmdLock/CmdBattleFoe already perform, so the cue can never
/// describe a battle the on-demand commands disagree about.
///
/// Reports the locked target's identity and distance only — the cue stays CENTERED
/// (the player's own request) and identity rides on timbre, distance on rate.
// ---- Sound-first battle health cues (2026-10-25, the owner's rule) --------
// Never speak what the game already cues with a sound. This adapter
// was already cue-first for POSITION (the lock-on beacon above) and
// its doctrine doc (docs/proposals/dissidia-battle-audio.md) always
// planned sound for health too — but the plan there (a CONTINUOUS
// tone tracking own HP, enemy HP as on-demand speech only) is
// superseded by the owner's settled cross-game design, proven first
// in the Birth by Sleep pass:
//
//   * a hit that drops a health bar raises a one-shot beep whose
//     PITCH carries the new fraction — foe 1200→300 Hz RIGHT
//     (+0.8), player 800→200 Hz LEFT (−0.8), logarithmic, the same
//     family and numbers as BBS and MK Unchained, so one health
//     language serves every game;
//   * speech keeps only the milestone crossings — 75 / 50 / 25 /
//     nearly gone at 10 (Mortal Kombat 1's official accessibility
//     set) — latched per fighter, healing back to a milestone + 5
//     re-arms it;
//   * exact numbers stay on the existing queries (foe readout,
//     status), unchanged.
//
// KEEP / CHANGE against the proposal doc, decided for the RE doc:
// KEEP the beacon (navigation, not health), the EX absorption pulse
// (core_gain), bravery on demand only, the timer tick still blocked
// (no timer address), QTE prompts untouched. CHANGE: the continuous
// own-HP tone (spec only — OnFrame's old comment records battles
// were silent but for QTE; it was never built) gives way to the
// per-hit beeps + milestones, and "enemy HP: on-demand speech only"
// gains the milestone callouts + per-hit beeps. The tracked foe
// needs no rule here: Dissidia is 1-on-1, so the pair foe IS the
// lock-on target and the foe just hit — all three readings of the
// rule coincide (BBS's never-locked census limit does not exist:
// both fighters resolve from one chain, every frame).
//
// There is no gauge-full spoken line in this game to split (EX
// full is a silent host-side edge; the proposal's EX blip is
// synth-side), so there is NO HudGaugeCues-style seam: the beeps
// ride the app's battle-cues gating through the snapshot exactly
// like the other adapters'. Events stash during OnFrame's battle
// branch; CueSnapshotFill copies them out on its battle-true
// returns only and clears them there, so a refused poll consumes
// nothing; a battle that ends with an event unpolled drops it with
// the watch reset rather than leaking it into the next fight.
// A killing blow raises nothing from this watch (HP 0 is the
// game's own moment, and defeat structs linger at 0 — the tracks
// reset there instead of re-priming on a corpse).

bool  g_sfPendFoeBeep = false, g_sfPendOwnBeep = false;
float g_sfPendFoeHz = 0.0f, g_sfPendOwnHz = 0.0f;
struct DisHealthTrack {
    uint32_t who = 0;       // fighter stat block; 0 = none
    int prev = -1;          // last frame's current HP; -1 = unprimed
    bool m75 = false, m50 = false, m25 = false, m10 = false;
};
DisHealthTrack g_sfOwnTrack, g_sfFoeTrack;
constexpr int   kSfMilestoneRearm = 5;   // percent points above a milestone
constexpr float kSfFoeHiHz = 1200.0f, kSfFoeLoHz = 300.0f;
constexpr float kSfOwnHiHz = 800.0f,  kSfOwnLoHz = 200.0f;
constexpr float kSfFoePan = 0.8f, kSfOwnPan = -0.8f;

// Pitch from a health fraction, log-mapped (the BBS HealthPitch shape).
float SfPitch(float lo, float hi, int cur, int max)
{
    float frac = max > 0 ? (float) cur / (float) max : 0.0f;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    return lo * powf(hi / lo, frac);
}

void SfTrackSide(DisHealthTrack& t, const Fighter& f, bool foeSide)
{
    if (!f.ok || f.hpMax == 0) return;
    int max = (int) f.hpMax;
    int cur = f.hpDmg >= f.hpMax ? 0 : (int) (f.hpMax - f.hpDmg);
    uint32_t who = f.s;
    if (!who) return;
    if (t.who != who) {
        // A new fighter (or the first sight): prime silently —
        // milestones at or below the current percent are already
        // passed and must not speak for a fight joined late.
        t.who = who; t.prev = cur;
        int pct = max > 0 ? (cur * 100) / max : 0;
        t.m75 = pct <= 75; t.m50 = pct <= 50;
        t.m25 = pct <= 25; t.m10 = pct <= 10;
        return;
    }
    int pct = max > 0 ? (cur * 100) / max : 0;
    if (cur < t.prev) {
        if (cur > 0) {   // a hit landed (death is the game's own moment)
            if (foeSide) {
                g_sfPendFoeBeep = true;
                g_sfPendFoeHz = SfPitch(kSfFoeLoHz, kSfFoeHiHz, cur, max);
            } else {
                g_sfPendOwnBeep = true;
                g_sfPendOwnHz = SfPitch(kSfOwnLoHz, kSfOwnHiHz, cur, max);
            }
            int crossed = 0;   // latch every crossing; speak only the lowest
            if (pct <= 75) { if (!t.m75) crossed = 75; t.m75 = true; }
            if (pct <= 50) { if (!t.m50) crossed = 50; t.m50 = true; }
            if (pct <= 25) { if (!t.m25) crossed = 25; t.m25 = true; }
            if (pct <= 10) { if (!t.m10) crossed = 10; t.m10 = true; }
            if (crossed) {
                char line[64];
                if (crossed == 10)
                    snprintf(line, sizeof(line),
                             foeSide ? "Foe nearly gone."
                                     : "Your health nearly gone.");
                else
                    snprintf(line, sizeof(line),
                             foeSide ? "Foe health %d percent."
                                     : "Your health %d percent.", crossed);
                Say(line, "health",
                    foeSide ? oga::Priority::Low : oga::Priority::Normal);
            }
        }
    } else if (cur > t.prev) {
        // Healing re-arms each milestone once the percent is back
        // above it by the margin (milestone + 5).
        if (pct >= 75 + kSfMilestoneRearm) t.m75 = false;
        if (pct >= 50 + kSfMilestoneRearm) t.m50 = false;
        if (pct >= 25 + kSfMilestoneRearm) t.m25 = false;
        if (pct >= 10 + kSfMilestoneRearm) t.m10 = false;
    }
    t.prev = cur;
}

void ResetBattleHealthWatch(void)
{
    g_sfPendFoeBeep = g_sfPendOwnBeep = false;
    g_sfPendFoeHz = g_sfPendOwnHz = 0.0f;
    g_sfOwnTrack = DisHealthTrack{};
    g_sfFoeTrack = DisHealthTrack{};
}

void WatchBattleHealth(const Battle& b)
{
    SfTrackSide(g_sfOwnTrack, b.self, false);
    if (b.foe.ok) SfTrackSide(g_sfFoeTrack, b.foe, true);
    else g_sfFoeTrack = DisHealthTrack{};   // no readable foe: no foe track
    // Death resets the side's track (defeat structs linger at HP 0;
    // the next fight re-primes instead of comparing against a corpse).
    if (b.self.ok && b.self.hpDmg >= b.self.hpMax && b.self.hpMax > 0)
        g_sfOwnTrack = DisHealthTrack{};
    if (b.foe.ok && b.foe.hpDmg >= b.foe.hpMax && b.foe.hpMax > 0)
        g_sfFoeTrack = DisHealthTrack{};
}

bool CueSnapshotFill(CueSnapshot* out)
{
    if (!out) return false;
    out->battle = false;
    out->locked = false;
    out->is_core = false;
    out->dist = 0.0f;
    out->core_gain = false;
    out->foe_beep = false; out->foe_beep_hz = 0.0f; out->foe_beep_pan = 0.0f;
    out->own_beep = false; out->own_beep_hz = 0.0f; out->own_beep_pan = 0.0f;
    out->focus_cue = false; out->dlink_cue = false;

    Battle b = BattleFighters();
    if (!b.ok) { g_prevEx = -1.0f; return false; }   // not a battle: no cue at all
    out->battle = true;

    // Sound-first health events (see the watch above): they belong
    // to the battle, not the lock, so the first battle poll carries
    // them out whichever lock branch follows — copy and clear here,
    // exactly once per hit. A refused poll (above) consumed nothing.
    out->foe_beep = g_sfPendFoeBeep;
    out->foe_beep_hz = g_sfPendFoeHz;
    out->foe_beep_pan = g_sfPendFoeBeep ? kSfFoePan : 0.0f;
    out->own_beep = g_sfPendOwnBeep;
    out->own_beep_hz = g_sfPendOwnHz;
    out->own_beep_pan = g_sfPendOwnBeep ? kSfOwnPan : 0.0f;
    g_sfPendFoeBeep = g_sfPendOwnBeep = false;
    g_sfPendFoeHz = g_sfPendOwnHz = 0.0f;

    // The reachable "core" signal: a JUMP in the player's EX gauge. Its only writer is
    // battle event 0x3C, so the jump is an absorption. The threshold sits well above
    // frame-to-frame drift (EX Mode drain) and far below a pickup's contribution, so the
    // pulse fires on a real pickup and never on noise. Fail-closed: no gauge, no pulse.
    if (b.self.ok) {
        float ex = b.self.ex;
        if (g_prevEx >= 0.0f && ex - g_prevEx >= EX_GAIN_THRESHOLD) out->core_gain = true;
        g_prevEx = ex;
    } else {
        g_prevEx = -1.0f;
    }

    uint32_t tgt = u32(b.self.p + 0x2ECu);
    if (tgt == 0) return true;       // lock off: a battle, but nothing to track

    uint32_t enemy = u32(b.self.p + OFF_PAIR);
    if (tgt == enemy) {
        if (!b.foe.ok) return true;  // enemy target with no readable foe: stay silent
        out->locked = true;
        out->is_core = false;
        out->dist = VecDist(b.self.x, b.self.y, b.self.z, b.foe.x, b.foe.y, b.foe.z);
        return true;
    }

    // ALTERNATE TARGET = THE EX CORE. Restored deliberately: an earlier pass claimed the
    // lock field could only hold 0 or the enemy, so no core lock was possible. That claim
    // rested on a partial search (the decompiled reports, not the binary) and on
    // mis-reporting a savestate sweep, and it contradicted the project's own live-observed
    // note that the ring reaches an EX core. The game's own design has you LOCK a core and
    // dash to it, so the branch belongs here. Membership in the object list is still the
    // verification, so a freed pointer cannot be labelled a core (fail-closed).
    uint32_t m = u32(BATTLE_MGR_HOLDER);
    bool listed = false;
    if (InRam(m) && !(m & 3)) {
        uint32_t o = u32(m + 0x0Cu);
        for (int i = 0; i < 64 && InRam(o) && !(o & 3) && o != 0; i++) {
            if (o == tgt) { listed = true; break; }
            o = u32(o + 0x490u);
        }
    }
    if (!listed || tgt == b.self.p) return true;   // not a live target: silent
    if (!InRam(tgt + 0x88u)) return true;

    float tx = f32(tgt + OFF_PX), ty = f32(tgt + OFF_PY), tz = f32(tgt + OFF_PZ);
    if (tx != tx || ty != ty || tz != tz) return true;   // NaN guard

    out->locked = true;
    out->is_core = true;
    out->dist = VecDist(b.self.x, b.self.y, b.self.z, tx, ty, tz);
    return true;
}

static void CmdDump(void)
{
    char line[160];
    uint32_t m = u32(MGR_SLOT);
    snprintf(line, sizeof(line), "manager 0x%08X render %u widget 0x%08X.",
             m, InRam(m) ? u32(m + MGR_OFF_RENDER) : 0u, g_widgetRoot);
    // Log, don't speak: the dump is developer data.
    if (g_host && g_host->log) g_host->log(g_host->ctx, line);
    if (g_widgetRoot) {
        uint32_t cnt = 0;
        int idx = SelectionIndex(&cnt);
        snprintf(line, sizeof(line), "index %d count %u.", idx, cnt);
        if (g_host && g_host->log) g_host->log(g_host->ctx, line);
    }
    uint32_t d = BoardDispatcher();
    if (d) {
        int dp = BoardDP();
        snprintf(line, sizeof(line), "board D=0x%08X cursor %u,%u dp %d.", d,
                 u8(d + OFF_HX), u8(d + OFF_HY), dp);
        if (g_host && g_host->log) g_host->log(g_host->ctx, line);
    }
}

/// Silent twin of SpeakTitleSetup() for Ready(): same validity claim, no speech.
static bool SpeakTitleSetupProbe(void)
{
    return SetupConfirmIndex() >= 0 || BonusIndex() >= 0 || PlayIndex() >= 0 || TitleIndex() >= 0;
}

// ---- Universal OSK name entry (docs/research/dissidia-name-entry.md) ----
// The Player Name Entry screen is the PSP system OSK (sceUtilityOsk), HLEd by
// PPSSPP: cursor + typed text live host-side, so the adapter tracks them with
// the shared input-echo engine (Core/osk_echo.h) and grounds the text against
// the game's guest outtext buffer after every edit. Verified live:
//   OSK_PARAMS 0x09B3FAE4  SceUtilityOskParams AT this address (game heap;
//     deterministic across 7 boots/sessions here, revalidated on every use):
//     size u32+0 == 64, fieldCount u32+48 == 1, fields u32+52 -> OskData.
//   OskData @fields: intext u32+32, outtextlen u32+36, outtext u32+40.
//     Observed: intext == outtext == 0x09B3FC00 (UTF-16LE, NUL-terminated,
//     tracks typing live, receives the Finish write), outtextlen == 13.
// Entry/exit is player-tapped (OskToggle, like CustToggle): the setup-struct
// cursor pins are heap garbage while the OSK is open, so no RAM signature can
// gate entry — but the OskParams chain above IS a live-struct fingerprint and
// gates Ready() plus every grounding read.
constexpr uint32_t OSK_PARAMS = 0x09B3FAE4u;
constexpr uint32_t OSK_P_FC = 48u;
constexpr uint32_t OSK_P_FIELDS = 52u;
constexpr uint32_t OSK_D_INTEXT = 32u;
constexpr uint32_t OSK_D_OUTLEN = 36u;
constexpr uint32_t OSK_D_OUTTEXT = 40u;
static OskEcho g_osk;

/// OskParams chain live? Validates the struct on every use; heap pins are
/// never trusted blind. Returns the outtext buffer + char cap when asked.
static bool OskStructLive(uint32_t* outText, int* outMax)
{
    if (!g_host) return false;
    if (u32(OSK_PARAMS) != 64) return false;
    if (u32(OSK_PARAMS + OSK_P_FC) != 1) return false;
    uint32_t f = u32(OSK_PARAMS + OSK_P_FIELDS);
    if (!InRam(f) || (f & 1)) return false;
    uint32_t it = u32(f + OSK_D_INTEXT), ot = u32(f + OSK_D_OUTTEXT);
    uint32_t ol = u32(f + OSK_D_OUTLEN);
    if (!InRam(it) || !InRam(ot)) return false;
    if (ol < 2 || ol > 65) return false;
    if (ot + ol * 2u > RAM_HI) return false;
    if (outText) *outText = ot;
    if (outMax) *outMax = (int) ol - 1;
    return true;
}

/// Guest UTF-16LE buffer (units incl. NUL) -> UTF-8. BMP only; surrogates
/// become U+FFFD rather than garbage.
static std::string OskReadText(uint32_t addr, int units)
{
    std::string out;
    for (int i = 0; i < units; i++) {
        uint16_t w = u16(addr + (uint32_t) i * 2u);
        if (w == 0) break;
        if (w < 0x80) out += (char) w;
        else if (w < 0x800) {
            out += (char) (0xC0 | (w >> 6));
            out += (char) (0x80 | (w & 0x3F));
        } else if (w >= 0xD800 && w <= 0xDFFF) {
            out += "\xEF\xBF\xBD";
        } else {
            out += (char) (0xE0 | (w >> 12));
            out += (char) (0x80 | ((w >> 6) & 0x3F));
            out += (char) (0x80 | (w & 0x3F));
        }
    }
    return out;
}

static void OskSayName(const std::string& t)
{
    if (t.empty()) { Say("Name empty.", "osk", oga::Priority::High); return; }
    char line[192];
    snprintf(line, sizeof(line), "Name %s.", OskEcho::spell(t).c_str());
    Say(line, "osk", oga::Priority::High);
}

/// Post-edit grounding: the guest buffer tracks typing live, so after every
/// Cross/Circle/Square the mirror must equal it. On mismatch the RAM text
/// wins (announced) and the echo resyncs — never the reverse.
static void OskEdit(std::string (OskEcho::*op)())
{
    std::string line = (g_osk.*op)();
    uint32_t t = 0;
    int m = 0;
    if (OskStructLive(&t, &m)) {
        std::string ram = OskReadText(t, m + 1);
        if (ram != g_osk.text) {
            g_osk.resync(ram);
            OskSayName(ram);
            return;
        }
    }
    Say(line.c_str(), "osk", oga::Priority::High);
}

static void OskToggle(void)
{
    if (g_oskLive) {
        uint32_t t = 0;
        int m = 0;
        std::string fin = g_osk.text;
        if (OskStructLive(&t, &m)) fin = OskReadText(t, m + 1);
        g_oskLive = false;
        g_osk.reset();
        OskSayName(fin);
        return;
    }
    uint32_t t = 0;
    int m = 0;
    if (!OskStructLive(&t, &m)) {
        if (g_host && g_host->log)
            g_host->log(g_host->ctx, "OSK toggle refused: params chain invalid");
        Say("Not open.", "osk", oga::Priority::High);
        return;
    }
    std::string seed = OskReadText(t, m + 1);
    Say(g_osk.enter().c_str(), "osk", oga::Priority::High);
    g_osk.seed(seed);
    g_osk.maxChars = m;
    g_oskLive = true;
}

static void OskFinish(void)
{
    uint32_t t = 0;
    int m = 0;
    std::string fin = g_osk.text;
    if (OskStructLive(&t, &m)) fin = OskReadText(t, m + 1);
    g_osk.resync(fin);
    g_oskLive = false;
    g_osk.reset();
    OskSayName(fin);
}

/// OSK-mode command routing. Returns true when the command was consumed.
/// Backstop first: Play Plan validating means Start finished the name and a
/// Finish edge was missed — announce the final name once and exit.
static bool OskCommand(Command cmd)
{
    if (PlayIndex() >= 0) {
        uint32_t t = 0;
        int m = 0;
        std::string fin = g_osk.text;
        if (OskStructLive(&t, &m)) fin = OskReadText(t, m + 1);
        g_oskLive = false;
        g_osk.reset();
        OskSayName(fin);
        return true;
    }
    switch (cmd) {
        case Command::WhereAmI: Say(g_osk.where().c_str(), "osk", oga::Priority::High); return true;
        case Command::MenuNext: Say(g_osk.moveDown().c_str(), "osk", oga::Priority::High); return true;
        case Command::MenuPrev: Say(g_osk.moveUp().c_str(), "osk", oga::Priority::High); return true;
        case Command::MenuLeft: Say(g_osk.moveLeft().c_str(), "osk", oga::Priority::High); return true;
        case Command::MenuRight: Say(g_osk.moveRight().c_str(), "osk", oga::Priority::High); return true;
        case Command::OskType: OskEdit(&OskEcho::type); return true;
        case Command::OskDelete: OskEdit(&OskEcho::erase); return true;
        case Command::OskSpace: OskEdit(&OskEcho::space); return true;
        case Command::OskShift: Say(g_osk.shift().c_str(), "osk", oga::Priority::High); return true;
        case Command::OskPrevLang: Say((g_osk.prevLanguage() + " " + g_osk.keySpeech()).c_str(), "osk", oga::Priority::High); return true;
        case Command::OskNextLang: Say((g_osk.nextLanguage() + " " + g_osk.keySpeech()).c_str(), "osk", oga::Priority::High); return true;
        case Command::OskFinish: OskFinish(); return true;
        default: break;
    }
    return false;
}

static bool Ready(void)
{
    // The pre-game title and setup screens are usable readers without the
    // manager: without this the host refuses every command there as "not
    // ready" and the title stays silent. Fingerprinted screens are ready.
    if (SpeakTitleSetupProbe()) return true;
    if (OskStructLive(nullptr, nullptr)) return true;  // OSK params live
    return ManagerOk();
}

// ---- Automatic menu speech: the frame-polled identity watch ----
// Reader controls are player-tapped, and no Menu command arrives between taps,
// so menus stayed silent while the player moved (title tap-to-read diagnosis).
// poke_frame already drives on_frame every emulated frame, so the watch lives
// here: re-validate the cheap menu gates each frame and speak when the
// (screen, index) identity changes. Screen-text rules: compare identities, not
// texts; confirm on two consecutive frames (flicker guard, one frame = 16 ms);
// reset on screen change; treat first sighting as a change.
// Player speech rules: battles stay silent except QTE prompts ("Square!",
// "Mash Circle!", directions); every other line uses the fewest syllables
// that still make sense. Say() dedups identical repeats, so a watch line plus
// a later identical command line never double-speaks.
enum WatchScreen { WS_NONE = -1, WS_DIALOG, WS_BONUS, WS_PLAY, WS_TITLE, WS_MAIN, WS_OPTIONS, WS_BOARD, WS_BOARDMODAL, WS_SETUPCONFIRM };
static int g_wsScreen = WS_NONE;
static int g_wsIndex = -1;
static int g_wsStable = 0;
static int g_wsMoviePause = -1;  // last movie-pause selection spoken
static bool g_moviePauseSeenIdle = false;  // pause word seen at its -1 idle
/// Story scenes: speaker runs + two-line anchors per scene, from the
/// GameFAQs script. The per-line table and the dialogue reader that uses
/// it live below (after the scene matcher). The portrait byte at
/// 0x08BB376A is deliberately NOT used anywhere: live it read 0x00 through
/// board dialogue boxes and unrelated per-line presentation values in the
/// visual-novel scenes (0x44/0x18 on the Warrior of Light's lines), so it
/// can neither gate nor attribute a line. The anchored text match in the
/// dialogue reader is the validation instead.
#include "story/dissidia_story_scenes.inc"
static const StoryScene* StorySceneById(const char* id)
{
    for (const auto& sc : kStoryScenes)
        if (strcmp(sc.id, id) == 0) return &sc;
    return nullptr;
}
const char* DissidiaStoryRunFor(const char* id)
{
    const StoryScene* sc = StorySceneById(id);
    return sc ? sc->run : nullptr;
}
const char* DissidiaStoryTitleFor(const char* id)
{
    const StoryScene* sc = StorySceneById(id);
    return sc ? sc->title : nullptr;
}

/// One-time story-scene matcher: finds the live dialogue buffer by content
/// (heap, per-boot: never hardcoded) and identifies the scene from the
/// static tables. Runs once per dialogue entry, not per frame.
constexpr uint32_t STORY_SCAN_LO = 0x09900000u;
constexpr uint32_t STORY_SCAN_HI = 0x09F00000u;
constexpr uint32_t STORY_SCAN_WIN = 65536u;
constexpr uint32_t STORY_SCAN_OVL = 128u;
static uint8_t g_storyWin[STORY_SCAN_WIN];
static size_t EncodeUtf16LE(const char* utf8, uint16_t* out, size_t cap)
{
    size_t n = 0;
    for (size_t k = 0; utf8[k] && n < cap;) {
        unsigned c = (unsigned char)utf8[k];
        uint32_t cp;
        if (c < 0x80) { cp = c; k += 1; }
        else if ((c & 0xE0) == 0xC0) { cp = ((c & 0x1F) << 6) | ((unsigned char)utf8[k+1] & 0x3F); k += 2; }
        else { cp = ((c & 0x0F) << 12) | (((unsigned char)utf8[k+1] & 0x3F) << 6) | ((unsigned char)utf8[k+2] & 0x3F); k += 3; }
        if (cp >= 0x10000) cp = 0xFFFD;
        out[n++] = (uint16_t)cp;
    }
    return n;
}
static bool WinHasPrefix(uint32_t base, const uint16_t* needle, size_t nlen, uint32_t* hit)
{
    if (nlen == 0 || nlen * 2 > STORY_SCAN_WIN) return false;
    for (uint32_t o = 0; o < STORY_SCAN_WIN; o += 4) {
        uint32_t w = u32(base + o);
        g_storyWin[o] = (uint8_t)w; g_storyWin[o+1] = (uint8_t)(w >> 8);
        g_storyWin[o+2] = (uint8_t)(w >> 16); g_storyWin[o+3] = (uint8_t)(w >> 24);
    }
    size_t hlen = STORY_SCAN_WIN / 2;
    for (size_t i = 0; i + nlen <= hlen; i++) {
        size_t j = 0;
        while (j < nlen) {
            uint16_t h = (uint16_t)(g_storyWin[(i+j)*2] | (g_storyWin[(i+j)*2+1] << 8));
            if (h != needle[j]) break;
            j++;
        }
        if (j == nlen) { if (hit) *hit = base + (uint32_t)(i * 2); return true; }
    }
    return false;
}
static bool StoryPrefixNear(uint32_t center, const char* prefix)
{
    uint16_t needle[32];
    size_t nlen = EncodeUtf16LE(prefix, needle, 32);
    if (!nlen) return true;
    uint32_t lo = center > 65536u ? center - 65536u : STORY_SCAN_LO;
    uint32_t hi = center + 65536u;
    if (lo < STORY_SCAN_LO) lo = STORY_SCAN_LO;
    if (hi > STORY_SCAN_HI) hi = STORY_SCAN_HI;
    for (uint32_t base = lo; base < hi; base += STORY_SCAN_WIN - STORY_SCAN_OVL)
        if (WinHasPrefix(base, needle, nlen, nullptr)) return true;
    return false;
}
static const StoryScene* MatchStoryScene(void)
{
    for (const auto& sc : kStoryScenes) {
        if (!sc.raw1 || !sc.raw1[0]) continue;
        uint16_t needle[32];
        size_t nlen = EncodeUtf16LE(sc.raw1, needle, 32);
        if (!nlen) continue;
        for (uint32_t base = STORY_SCAN_LO; base < STORY_SCAN_HI; base += STORY_SCAN_WIN - STORY_SCAN_OVL) {
            uint32_t hit = 0;
            if (!WinHasPrefix(base, needle, nlen, &hit)) continue;
            if (!sc.raw2 || !sc.raw2[0] || StoryPrefixNear(hit, sc.raw2)) return &sc;
            break;
        }
    }
    return nullptr;
}
const char* DissidiaMatchStoryScene(void)
{
    const StoryScene* sc = MatchStoryScene();
    return sc ? sc->id : nullptr;
}
static const StoryScene* g_storyScene = nullptr;
static bool g_storyScanned = false;
static void StoryStateClear(void) { g_storyScene = nullptr; g_storyScanned = false; }
// ---- Story dialogue reader (board boxes + visual-novel scenes) ----
// LIVE-MAPPED 2026-10-25 (bench dlg2/dlg14): while a dialogue box is up,
// two widget slots in the UI heap hold the SAME pointer to the box's
// current page string (UTF-16LE, NUL-terminated, the game's own line
// wraps as '\n'). The pointed string is the exact on-screen text
// (screenshot-verified page for page on the Destiny Odyssey I boxes), so
// the reader speaks RAM text verbatim -- never table text. The generated
// per-line table is used ONLY to anchor the line (fail closed: a page
// that matches no script block speaks nothing) and to attribute the
// speaker (the box shows a portrait but no name tag). A box's pages,
// whitespace-normalized and joined with single spaces, equal the matching
// block's normalized text exactly (byte-verified against the dumps).
// Speaker attribution: candidates are blocks consistent with the
// accumulated text (equal to it, or extending it at a space boundary); a
// scene locked by a completed unique match narrows them; the name is
// spoken only when the surviving candidates agree on one speaker -- an
// ambiguous line ("Cosmos!" is shouted by three casts) speaks its text
// with no name rather than risk a wrong one.
#include "story/dissidia_story_lines.inc"
constexpr uint32_t DLG_TXT_A = 0x09FFEBF4u, DLG_TXT_B = 0x09FFEC08u;
static char g_dlgAcc[1200];        // normalized text of the open box so far
static uint32_t g_dlgPagePtr = 0;  // current page pointer (0 = no box)
static int g_dlgPageStable = 0;    // frames the current pointer has held
static bool g_dlgPageSpoken = false;
static int g_dlgSceneLock = -1;    // kStoryLines scene index, -1 = none
static int g_dlgSceneTitled = -1;  // scene whose title already announced
static bool g_dlgScanTried = false;
static void DialogueBoxReset(void)
{
    g_dlgAcc[0] = 0;
    g_dlgPagePtr = 0; g_dlgPageStable = 0; g_dlgPageSpoken = false;
}
static void DialogueReset(void)
{
    DialogueBoxReset();
    g_dlgSceneLock = -1; g_dlgSceneTitled = -1; g_dlgScanTried = false;
}
static int StoryLineSceneIndex(const char* id)
{
    for (size_t i = 0; i < sizeof(kStorySceneIds) / sizeof(kStorySceneIds[0]); i++)
        if (strcmp(kStorySceneIds[i], id) == 0) return (int) i;
    return -1;
}
// Join acc + page with the shared normalization: whitespace runs collapse
// to one space, ends trimmed. False on overflow.
static bool DlgJoin(const char* acc, const char* page, char* out, size_t cap)
{
    size_t n = 0;
    const char* parts[2] = { acc, page };
    for (int pi = 0; pi < 2; pi++) {
        bool pending = n > 0;
        for (const char* s = parts[pi]; *s; s++) {
            char c = *s;
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { pending = true; continue; }
            if (pending && n > 0) { if (n + 1 >= cap) return false; out[n++] = ' '; }
            pending = false;
            if (n + 1 >= cap) return false;
            out[n++] = c;
        }
    }
    out[n] = 0;
    return true;
}
struct DlgCand { int speakers[40]; int nSpeakers; bool anyComplete; int completeScene; bool completeMultiScene; int nCand; };
// Candidates consistent with acc: block == acc (complete) or block
// extends acc at a space boundary (box still open). restrictScene >= 0
// limits the search to one scene; completeOnly drops prefix candidates.
static void DlgCollect(const char* acc, int restrictScene, bool completeOnly, DlgCand* out)
{
    memset(out, 0, sizeof(*out));
    out->completeScene = -1;
    size_t alen = strlen(acc);
    for (size_t i = 0; i < sizeof(kStoryLines) / sizeof(kStoryLines[0]); i++) {
        const StoryLineRec& r = kStoryLines[i];
        if (restrictScene >= 0 && r.scene != restrictScene) continue;
        bool complete = strcmp(r.text, acc) == 0;
        bool prefix = !complete && !completeOnly && strncmp(r.text, acc, alen) == 0 && r.text[alen] == ' ';
        if (!complete && !prefix) continue;
        out->nCand++;
        if (complete) {
            out->anyComplete = true;
            if (out->completeScene < 0) out->completeScene = r.scene;
            else if (out->completeScene != r.scene) out->completeMultiScene = true;
        }
        bool seen = false;
        for (int j = 0; j < out->nSpeakers; j++)
            if (out->speakers[j] == r.speaker) { seen = true; break; }
        if (!seen && out->nSpeakers < 40) out->speakers[out->nSpeakers++] = r.speaker;
    }
}
// Resolve the accumulated text to a candidate set. Preference order:
// the locked scene; completed blocks inside the content-matched scene;
// completed blocks anywhere; the matched scene; every candidate. A
// completed match in exactly one scene locks that scene.
static bool DlgResolve(const char* acc, DlgCand* out)
{
    if (g_dlgSceneLock >= 0) {
        DlgCollect(acc, g_dlgSceneLock, false, out);
        if (out->nCand > 0) return true;
    }
    int soft = g_storyScene ? StoryLineSceneIndex(g_storyScene->id) : -1;
    if (soft >= 0) {
        DlgCollect(acc, soft, true, out);
        if (out->nCand > 0) { g_dlgSceneLock = soft; return true; }
    }
    DlgCand all;
    DlgCollect(acc, -1, true, &all);
    if (all.nCand > 0) {
        *out = all;
        if (!all.completeMultiScene && all.completeScene >= 0)
            g_dlgSceneLock = all.completeScene;
        return true;
    }
    if (soft >= 0) {
        DlgCollect(acc, soft, false, out);
        if (out->nCand > 0) return true;
    }
    DlgCollect(acc, -1, false, out);
    return out->nCand > 0;
}
static void DialogueSpeakPage(const char* pageNorm)
{
    char joined[1200];
    DlgCand c;
    bool anchored = false;
    if (DlgJoin(g_dlgAcc, pageNorm, joined, sizeof(joined)) && DlgResolve(joined, &c)) {
        snprintf(g_dlgAcc, sizeof(g_dlgAcc), "%s", joined);
        anchored = true;
    } else if (DlgResolve(pageNorm, &c)) {
        // The accumulated text matched nothing but this page starts a
        // block on its own: the previous box never closed in the slots
        // (pointer chained straight to the next box). Restart the box.
        snprintf(g_dlgAcc, sizeof(g_dlgAcc), "%s", pageNorm);
        anchored = true;
    } else {
        // Unanchored box: stay silent for the rest of it (fail closed).
        if (DlgJoin(g_dlgAcc, pageNorm, joined, sizeof(joined)))
            snprintf(g_dlgAcc, sizeof(g_dlgAcc), "%s", joined);
        return;
    }
    if (!anchored) return;
    // Scene title, once per scene, ahead of the line that proved it.
    if (g_dlgSceneLock >= 0 && g_dlgSceneTitled != g_dlgSceneLock) {
        g_dlgSceneTitled = g_dlgSceneLock;
        const StoryScene* sc = StorySceneById(kStorySceneIds[g_dlgSceneLock]);
        if (sc && sc->title) {
            char t[96];
            snprintf(t, sizeof(t), "%s.", sc->title);
            Say(t, "storytitle", oga::Priority::Normal);
        }
    }
    char line[512];
    if (c.nSpeakers == 1)
        snprintf(line, sizeof(line), "%s: %s", kStorySpeakers[c.speakers[0]], pageNorm);
    else
        snprintf(line, sizeof(line), "%s", pageNorm);
    Say(line, "story", oga::Priority::Normal);
}
// Read the page string at p (UTF-16LE) as normalized UTF-8. False when
// the content is not plausible dialogue text (widget garbage must never
// reach the anchor test, let alone speech).
static bool DialogueReadPage(uint32_t p, char* out, size_t cap)
{
    size_t n = 0;
    bool pending = false, anyLetter = false, terminated = false;
    for (int i = 0; i < 220; i++) {
        uint16_t c = u16(p + 2u * (uint32_t) i);
        if (c == 0) { terminated = true; break; }
        if (c == '\n' || c == '\t' || c == '\r') c = ' ';
        if (c < 0x20 || c > 0x7E) return false;
        if (c == ' ') { pending = true; continue; }
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) anyLetter = true;
        if (pending && n > 0) { if (n + 1 >= cap) return false; out[n++] = ' '; }
        pending = false;
        if (n + 1 >= cap) return false;
        out[n++] = (char) c;
    }
    out[n] = 0;
    return terminated && n >= 2 && anyLetter;
}
// Per-frame dialogue watch. Returns true while a box is up; each page is
// spoken once, after its pointer holds for two frames (flicker guard,
// same rule as the other watches).
static bool DialoguePoll(void)
{
    uint32_t a = u32(DLG_TXT_A), b = u32(DLG_TXT_B);
    uint32_t p = (a == b && InRam(a) && !(a & 1)) ? a : 0;
    if (p == 0) {
        if (g_dlgPagePtr != 0) DialogueBoxReset();
        return false;
    }
    if (p != g_dlgPagePtr) {
        if (g_dlgPagePtr == 0 && g_dlgSceneLock < 0 && !g_dlgScanTried) {
            g_dlgScanTried = true;
            if (!g_storyScene) g_storyScene = MatchStoryScene();
        }
        g_dlgPagePtr = p; g_dlgPageStable = 1; g_dlgPageSpoken = false;
        return true;
    }
    if (g_dlgPageStable < 2) g_dlgPageStable++;
    if (g_dlgPageStable >= 2 && !g_dlgPageSpoken) {
        g_dlgPageSpoken = true;
        char page[384];
        if (DialogueReadPage(p, page, sizeof(page))) DialogueSpeakPage(page);
    }
    return true;
}
static int g_wsLoggedId = -1;  // board-arrival debug log fires on change only
static void WatchReset(void) { g_wsScreen = WS_NONE; g_wsIndex = -1; g_wsStable = 0; g_wsLoggedId = -1; }
static void WatchResetStory(void) { WatchReset(); StoryStateClear(); DialogueReset(); }
/// Marker key on a board cell, or -1 when no marker sits there. The name comes
/// from the verified catalog (MarkerTypeName); the type number rides along for
/// the debug log. A key of 0 is a real marker (nonzero cell), never "absent".
static int MarkerKeyAt(int hx, int hy, const char** nameOut, uint32_t* typeOut)
{
    if (nameOut) *nameOut = nullptr;
    if (typeOut) *typeOut = 0xFFFFFFFFu;
    uint32_t b = BoardBundle();
    if (!b) return -1;
    uint32_t t = u32(b + OFF_T);
    if (!InRam(t) || (t & 3)) return -1;
    uint32_t n = u32(t + 4);
    if (!InRam(n) || (n & 3)) return -1;
    uint32_t cobj = u32(t);
    for (uint32_t i = 0; i < MARK_SLOTS; i++) {
        uint32_t e = n + i * MARK_STRIDE;
        if (!InRam(e + MARK_STRIDE - 1)) break;
        int mx = (int) (int8_t) u8(e + 2), my = (int) (int8_t) u8(e + 3);
        uint32_t fl = u8(e + 0x0C), key = u8(e + 0);
        if (mx == 0 && my == 0 && fl == 0 && key == 0) continue;
        if (mx == hx && my == hy) {
            const char* nm = MarkerTypeName(cobj, key, typeOut);
            if (nameOut) *nameOut = nm;
            return (int) key;
        }
    }
    return -1;
}
/// Fixed pop-up text per marker type, read verbatim from the game's own tile
/// strings (never guessed, never paraphrased):
///   type 4 potion: "Potion / Restores HP and EX Gauge to 100%."
///   type 5 stigma: "Stigma of Chaos / Engaging this piece finishes the level."
/// Verified twice: prologue-1 tooltip OCR (s109/s110) and a live prologue-3 RAM
/// dump (UTF-16LE tile table: potion 0x9C10C3C, stigma 0x9C10D02 -- heap, moves
/// every boot, so the TEXT is pinned, not the address). Enemy names vary per
/// marker, so enemies speak their species name when the O+10 key is in the
/// live-verified table (kEnemySpecies) and keep the bare "enemy here." when
/// it is not; unverified types stay on
/// their number ("Unknown N here.") until their text is verified the same way.
/// Record format for a future RAM reader: u16 len, u16 0x0010?, 01 01 81 FF
/// magic, name, 1B 0A separators, wrapped desc lines (TODO: index scheme + base
/// pointer -- the block carries no absolute pointers, offsets are computed).
struct TileText { uint32_t type; const char* name; const char* desc; };
static const TileText kTileText[] = {
    { 2, "Treasure Chest", "Contains items helpful to battle progress." },
    { 4, "Potion", "Restores HP and EX Gauge to 100%." },
    { 5, "Stigma of Chaos", "Engaging this piece finishes the level." },
};
static const TileText* TileTextFor(uint32_t ty)
{
    for (size_t i = 0; i < sizeof(kTileText) / sizeof(kTileText[0]); i++)
        if (kTileText[i].type == ty) return &kTileText[i];
    return nullptr;
}
/// Board arrival speech: the cursor reached a new (cell, marker) identity.
/// Empty cells stay silent (position stays on demand); a present marker reads
/// the text that pops up. Logs the type number for the debug trail.
static bool g_dpEmptySpoken = false;
static void BoardArriveSpeak(int id)
{
    int cell = id / 256;
    int hx = cell % 64, hy = cell / 64;
    const char* name = nullptr;
    uint32_t ty = 0xFFFFFFFFu;
    if (MarkerKeyAt(hx, hy, &name, &ty) < 0) return;  // vanished: silence
    const TileText* tt = (ty != 0xFFFFFFFFu) ? TileTextFor(ty) : nullptr;
    char line[128];
    if (tt) snprintf(line, sizeof(line), "%s. %s", tt->name, tt->desc);
    else if (name) snprintf(line, sizeof(line), "%s here.", name);
    else if (ty != 0xFFFFFFFFu) snprintf(line, sizeof(line), "Unknown %u here.", ty);
    else snprintf(line, sizeof(line), "Unknown here.");
    Say(line, "board", oga::Priority::Normal);
    // Contextual board hints, verbatim from the game's own prompt pool
    // (static UTF-16LE 0x9B40A3E/0x9B40A7C, live-verified Terra board):
    // every enemy arrival can be engaged, and DP hitting 0 ends movement.
    if (ty == 0) Say("Press X to engage.", "boardhint", oga::Priority::Normal);
    int dp = BoardDP();
    if (dp == 0 && !g_dpEmptySpoken) {
        g_dpEmptySpoken = true;
        Say("You're out of Destiny Points!", "boardalert", oga::Priority::Normal);
    } else if (dp > 0) g_dpEmptySpoken = false;
    if (id != g_wsLoggedId) {
        g_wsLoggedId = id;
        if (g_host && g_host->log) {
            char lg[96];
            snprintf(lg, sizeof(lg), "board arrival type %u at %d,%d.", ty, hx, hy);
            g_host->log(g_host->ctx, lg);
        }
    }
}
static void WatchSpeak(int s, int i)
{
    char line[96];
    switch (s) {
        case WS_DIALOG: DlgSpeak(oga::Priority::Normal); return;
        case WS_SETUPCONFIRM:
            snprintf(line, sizeof(line), "%s. Row %d of 2.", i == 0 ? "YES" : "NO", i + 1);
            Say(line, "dialog", oga::Priority::Normal); return;
        case WS_BONUS:
            snprintf(line, sizeof(line), "Bonus Day. %s. Row %d of 7.",
                     kBonusEntries[i], i + 1);
            Say(line, "bonus", oga::Priority::Normal); return;
        case WS_PLAY:
            snprintf(line, sizeof(line), "Play Plan. %s. Row %d of 3.",
                     kPlayEntries[i], i + 1);
            Say(line, "playplan", oga::Priority::Normal); return;
        case WS_TITLE:
            snprintf(line, sizeof(line), "%s. Row %d of 3.",
                     kTitleEntries[i], i + 1);
            Say(line, "title", oga::Priority::Normal); return;
        case WS_MAIN: MenuSpeakRow(oga::Priority::Normal); return;
        case WS_OPTIONS: OptSpeakRow(oga::Priority::Normal); return;
        case WS_BOARDMODAL:
            snprintf(line, sizeof(line), "%s. Row %d of 2.", i == 0 ? "YES" : "NO", i + 1);
            Say(line, "dialog", oga::Priority::Normal); return;
        case WS_BOARD: BoardArriveSpeak(i); return;
        default: return;
    }
}
// ---- Board modal confirms (home area / potion / stigma / fight) ----
// LIVE-MAPPED 2026-10-25 (bench dlg4/dlg7/dlg8/dlg9/dlg10/dlg11): the
// four board YES/NO modals share one signature the battle-slot dialogs
// never produce: six widget-registry slots at 0x09B3F518..0x09B3F52C are
// ALL populated while a modal is up and ALL zero on the plain board,
// during board dialogue boxes, and after the modal closes. The
// selection word at 0x09B3FE60 reads a clean 0 (YES) / 1 (NO) inside
// modals; on the plain board it holds garbage, and it KEEPS its last
// value after the modal closes -- the registry gate is what makes the
// stale value unreachable. The board dispatcher +0x19C low byte
// corroborates the selection; disagreement fails closed. This
// deliberately does NOT touch DialogLive(): the DLG_X hand-cursor gate
// that killed the phantom board YES stays exactly as it is, and these
// modals never raise that dialog family.
constexpr uint32_t MODAL_WIDGETS = 0x09B3F518u;
constexpr uint32_t MODAL_SEL = 0x09B3FE60u;
constexpr uint32_t OFF_MODAL_SEL = 0x19Cu;
static bool BoardModalLive(uint32_t bd)
{
    for (int i = 0; i < 6; i++)
        if (u32(MODAL_WIDGETS + 4u * (uint32_t) i) == 0) return false;
    uint32_t sel = u32(MODAL_SEL);
    if (sel > 1) return false;
    return u8(bd + OFF_MODAL_SEL) == sel;
}
static int BoardModalSel(void) { return (int) u32(MODAL_SEL); }

/// Confirm an identity: two consecutive frames before speaking; anything else
/// resets. First sighting counts as a change (announces entries, not just moves).
static void WatchOk(int s, int i)
{
    if (s < 0) { WatchResetStory(); return; }
    if (s == g_wsScreen && i == g_wsIndex) {
        // Speak exactly once, on the frame the identity confirms. Firing
        // every frame while stable was masked by the announce dedup for
        // single-line screens, but a two-line announcement defeats it --
        // the lines alternate, so neither repeats its predecessor -- and
        // flooded: standing next to a board enemy repeated "enemy here.
        // Press X to engage." every frame (live 2026-10-25).
        if (g_wsStable < 2) {
            g_wsStable++;
            if (g_wsStable >= 2) WatchSpeak(s, i);
        }
        return;
    }
    g_wsScreen = s; g_wsIndex = i; g_wsStable = 1;
}
static void OnFrame(void)
{
    // In battle the only per-frame watch is the sound-first health
    // watch (hit beeps + milestone callouts, delivered silently
    // through the cue snapshot); menus stay with the watches below.
    // QTE prompts arrive as host commands, not from here.
    Battle bf = BattleFighters();
    if (bf.ok) { WatchResetStory(); WatchBattleHealth(bf); return; }
    ResetBattleHealthWatch();
    if (g_custLive || g_charLive || g_oskLive) { WatchResetStory(); return; }
    // Movie/cutscene pause menu (PAUSED / Resume / Skip Cutscene): its
    // selection word is -1 in every other measured state (board, board
    // modals, dialogs, cutscene playback) and 0/1 only while the pause
    // menu is up -- one word is both the liveness gate and the cursor
    // (diffed live, dlg58: Resume vs Skip dumps; -1 cross-checked in
    // dlg2/5/52/53 dumps). While it is up it owns the frame.
    {
        int mps = (int)u32(0x09F02890u);
        if (mps == -1) {
            // Idle value observed: the word is live and trustworthy,
            // and any pause that was up has closed.
            g_moviePauseSeenIdle = true;
            g_wsMoviePause = -1;
        } else if ((mps == 0 || mps == 1) && g_moviePauseSeenIdle) {
            if (mps != g_wsMoviePause) {
                g_wsMoviePause = mps;
                Say(mps == 0 ? "Resume. Row 1 of 2."
                             : "Skip Cutscene. Row 2 of 2.",
                    "moviepause", oga::Priority::Normal);
            }
            return;
        }
        // A cold 0/1 with no idle sighting yet (zeroed RAM at boot, an
        // unsampled mode) is NOT trusted: fall through silently rather
        // than letting one word mute every other screen.
    }
    // Modal YES/NO wins over whatever sits underneath (pause, board, options).
    if (AnyDialogLive()) {
        WatchOk(WS_DIALOG, AnyDialogSel());
        return;
    }
    // Story dialogue boxes (board boxes and visual-novel scenes) speak
    // their own pages; while one is up it owns the frame.
    if (DialoguePoll()) return;
    uint32_t bd = BoardDispatcher();
    if (bd == 0) {
        MenuSync(); OptSync();
        int s = WS_NONE, i = -1;
        int ci = SetupConfirmIndex();
        if (ci >= 0) { s = WS_SETUPCONFIRM; i = ci; }
        else {
            int bi = BonusIndex();
            if (bi >= 0) { s = WS_BONUS; i = bi; }
            else {
                int pi = PlayIndex();
                if (pi >= 0) { s = WS_PLAY; i = pi; }
                else {
                    int ti = TitleIndex();
                    if (ti >= 0) { s = WS_TITLE; i = ti; }
                    else if (g_menuMain) { s = WS_MAIN; i = g_menuRow; }
                    else if (g_optLive) { s = WS_OPTIONS; i = g_optRow; }
                    StoryStateClear();
                }
            }
        }
        WatchOk(s, i);
        return;
    }
    // Board modal confirms pre-empt the arrival watch (the board is
    // frozen underneath them). Not manager-gated: the modal signature
    // (registry slots + corroborated selection) is its own proof.
    if (BoardModalLive(bd)) { WatchOk(WS_BOARDMODAL, BoardModalSel()); return; }
    // Board arrival watch: identity is (cell, marker key-or-absent), so moves
    // across empty cells and standing still both stay silent while arriving on
    // a marker speaks it. Manager-gated like the on-demand marker list.
    if (!ManagerOk()) { WatchResetStory(); return; }
    int hx = u8(bd + OFF_HX), hy = u8(bd + OFF_HY);
    if (hx > 60 || hy > 60) { WatchReset(); return; }
    StoryStateClear();
    int key = MarkerKeyAt(hx, hy, nullptr, nullptr);
    WatchOk(WS_BOARD, (hy * 64 + hx) * 256 + (key + 1));
}

static void Command(Command cmd)
{
    // Mode priority: BATTLE first (fighters resolve even when board leftovers
    // linger), then pause menu, then board. Verified live: board M stays set
    // during battle, so board-first would speak stale cursor garbage mid-fight.
    bool battle = BattleFighters().ok;
    if (cmd == Command::CustToggle) {
        if (battle) { g_custLive = false; Say("Not open.", "custom", oga::Priority::High); return; }
        g_custLive = !g_custLive;
        if (g_custLive) { g_custRow = 0; CustSpeakRow(oga::Priority::Normal); }
        else Say("Closed.", "custom", oga::Priority::High);
        return;
    }
    // Battles stay silent except QTE prompts (player rule): the edge/latch
    // commands below update state only. Kept (not deleted) so a future
    // detector keeps its ABI and gating.
    if (cmd == Command::QuickOn) {
        if (battle && !g_quickLive) { g_quickLive = true; }
        return;
    }
    if (cmd == Command::QuickOff) { g_quickLive = false; return; }
    if (cmd == Command::ExReady) {
        if (battle && !g_exReady) { g_exReady = true; }  // silent edge
        return;
    }
    if (cmd == Command::ExSpent) { g_exReady = false; return; }
    if (cmd == Command::ExActive) {
        return;  // silent: battles speak QTE prompts only
    }
    if (cmd == Command::ExEnded) {
        if (battle) { g_exReady = false; }  // silent edge
        return;
    }
    if (cmd == Command::ExBurstGo) {
        if (battle) Say("Square!", "qte", oga::Priority::Normal);
        return;
    }
    if (cmd == Command::ExQteUp) {
        if (battle) SayRaw("Up!");
        return;
    }
    if (cmd == Command::ExQteDown) {
        if (battle) SayRaw("Down!");
        return;
    }
    if (cmd == Command::ExQteLeft) {
        if (battle) SayRaw("Left!");
        return;
    }
    if (cmd == Command::ExQteRight) {
        if (battle) SayRaw("Right!");
        return;
    }
    if (cmd == Command::ExQteCircle) {
        if (battle) SayRaw("Circle!");
        return;
    }
    if (cmd == Command::ExQteSquare) {
        if (battle) SayRaw("Square!");
        return;
    }
    if (cmd == Command::ExQteTriangle) {
        if (battle) SayRaw("Triangle!");
        return;
    }
    if (cmd == Command::ExQteCross) {
        if (battle) SayRaw("Cross!");
        return;
    }
    if (cmd == Command::ExBurstGoMash) {
        if (battle) Say("Mash Circle!", "qte", oga::Priority::Normal);
        return;
    }
    if (cmd == Command::ExBurstLevel) {
        if (battle) SayRaw("Power up!");
        return;
    }
    if (cmd == Command::CharToggle) {
        if (battle) { g_charLive = false; Say("Not open.", "char", oga::Priority::High); return; }
        g_charLive = !g_charLive;
        if (g_charLive) { g_charRow = 0; CharSpeakRow(oga::Priority::Normal); }
        else Say("Closed.", "char", oga::Priority::High);
        return;
    }
    if (battle) { g_custLive = false; g_charLive = false; g_quickLive = false; g_exReady = false; g_oskLive = false; }
    // Universal OSK reader: toggle works in both directions; live mode routes
    // D-pad + WhereAmI + Osk* to the echo tracker (cursor pins are garbage on
    // this screen, so the normal title/setup paths must not see these).
    if (!battle && cmd == Command::OskToggle) { OskToggle(); return; }
    if (g_oskLive && !battle && OskCommand(cmd)) return;
    // Tracked-menu navigation: the host forwards D-pad taps as MenuNext/Prev
    // alongside set_button. The adapter moves its own cursor and speaks the
    // row (input-echo): no heap value identifies the selected row (attract
    // reel), so announcements follow the input the game also received.
    MenuSync();
    if (g_menuMain && !battle) {
        switch (cmd) {
            case Command::WhereAmI: MenuSpeakRow(oga::Priority::High); return;
            case Command::MenuNext:
                g_menuRow = (g_menuRow + 1) % 8; MenuSpeakRow(oga::Priority::High); return;
            case Command::MenuPrev:
                g_menuRow = (g_menuRow + 7) % 8; MenuSpeakRow(oga::Priority::High); return;
            default: break;
        }
    }
    if (cmd == Command::MenuState) { CmdMenuState(); return; }
    MenuSync(); OptSync();
    if (AnyDialogLive() && !battle) {
        // Modal YES/NO sits over pause/board/options: RAM re-read, no tracking.
        if (cmd == Command::WhereAmI || cmd == Command::MenuState) { DlgSpeak(oga::Priority::High); return; }
        if (cmd == Command::MenuNext || cmd == Command::MenuPrev ||
            cmd == Command::MenuLeft || cmd == Command::MenuRight) { DlgSpeak(oga::Priority::High); return; }
    }
    // Title/setup D-pad echo: no tracking to desync (cursor re-read from RAM,
    // like the dialog block); silent when those screens are not live.
    if (!battle &&
        (cmd == Command::MenuNext || cmd == Command::MenuPrev ||
         cmd == Command::MenuLeft || cmd == Command::MenuRight ||
         cmd == Command::WhereAmI)) {
        if (SpeakTitleSetup()) return;
    }
    if (g_optLive && !battle) {
        const OptRow* orow = &kOptRows[g_optRow];
        switch (cmd) {
            case Command::WhereAmI: OptSpeakRow(oga::Priority::High); return;
            case Command::MenuNext: g_optRow = (g_optRow + 1) % 23; OptSpeakRow(oga::Priority::High); return;
            case Command::MenuPrev: g_optRow = (g_optRow + 22) % 23; OptSpeakRow(oga::Priority::High); return;
            case Command::MenuLeft:
                if (orow->nvals > 0)
                    g_optVal[g_optRow] = (g_optVal[g_optRow] + orow->nvals - 1) % orow->nvals;
                OptSpeakRow(oga::Priority::High); return;
            case Command::MenuRight:
                if (orow->nvals > 0)
                    g_optVal[g_optRow] = (g_optVal[g_optRow] + 1) % orow->nvals;
                OptSpeakRow(oga::Priority::High); return;
            default: break;
        }
    }
    if (g_custLive && !battle) {
        switch (cmd) {
            case Command::WhereAmI: CustSpeakRow(oga::Priority::High); return;
            case Command::MenuNext: g_custRow = (g_custRow + 1) % 9; CustSpeakRow(oga::Priority::High); return;
            case Command::MenuPrev: g_custRow = (g_custRow + 8) % 9; CustSpeakRow(oga::Priority::High); return;
            default: break;
        }
    }
    if (g_charLive && !battle) {
        switch (cmd) {
            case Command::WhereAmI: CharSpeakRow(oga::Priority::High); return;
            case Command::MenuNext: g_charRow = (g_charRow + 1) % 10; CharSpeakRow(oga::Priority::High); return;
            case Command::MenuPrev: g_charRow = (g_charRow + 9) % 10; CharSpeakRow(oga::Priority::High); return;
            default: break;
        }
    }
    if (cmd == Command::MenuLeft || cmd == Command::MenuRight) return;  // silent off-menu
    switch (cmd) {
        case Command::WhereAmI:
            if (battle) { CmdBattleSelf(); break; }
            CmdWhereAmI(); break;
        // Mappings depend on mode (documented, game-specific):
        //   board: NextAlly -> directions, NextEnemy -> markers.
        //   battle: NextAlly -> opponent state + distance (on demand; opponents
        //     are audible anyway), NextEnemy -> lock-on state (pending RE).
        // Other unit-cycling commands fall back to position.
        case Command::NextAlly:
            if (battle) { CmdBattleFoe(); break; }
            CmdDirections(); break;
        case Command::NextEnemy:
            if (battle) { CmdLock(); break; }
            CmdMarkers(); break;
        case Command::PrevAlly:
        case Command::PrevEnemy:
        case Command::NextUnactedAlly:
            if (battle) { CmdBattleSelf(); break; }
            CmdWhereAmI(); break;
        case Command::DumpState: CmdDump(); break;
    }
}

static bool Attach(const Host* host)
{
    g_host = host;
    g_widgetRoot = 0;   // never inherit a root across attach
    g_menuMain = false; g_menuRow = 0;  // menu cursor never inherits either
    g_optLive = false; g_optRow = 0;  // options cursor neither
    g_custLive = false; g_custRow = 0;  // customize tracker neither
    g_charLive = false; g_charRow = 0;  // character-select tracker neither
    g_quickLive = false;  // Quickmove edge neither
    WatchReset();  // auto-speech watch neither
    g_wsMoviePause = -1; g_moviePauseSeenIdle = false;  // pause trust neither
    g_exReady = false;  // EX ready latch neither
    g_oskLive = false; g_osk.reset();  // OSK echo tracker neither
    for (int i = 0; i < 23; i++) g_optVal[i] = 0;
    g_widgetPinned = false;
    return true;        // the game code check already happened in the registry
}

static void Detach(void) { g_host = nullptr; g_widgetRoot = 0; g_widgetPinned = false; g_oskLive = false; ResetBattleHealthWatch(); }

// Test/diagnostic accessor: lets a host probe read battle fields through the same
// Host the adapter uses, since the C ABI exposes no raw memory read.
const Host* HostForProbe(void) { return g_host; }

} // namespace dissidia

// NOTE: the instance lives at oga scope (like kDragonBallZSaiyans), NOT inside
// namespace dissidia -- otherwise the registry's `oga::kDissidiaFinalFantasy`
// declaration will not link (dbz_adapter_test.cpp documents the same trap).
extern const Adapter kDissidiaFinalFantasy;
const Adapter kDissidiaFinalFantasy = {
    "dissidia",
    "Dissidia Final Fantasy",
    "ULUS10437",          // PSP game code for Dissidia Final Fantasy (USA)
    dissidia::Attach,
    dissidia::OnFrame,
    dissidia::Command,
    dissidia::Ready,
    dissidia::Detach,
    dissidia::CueSnapshotFill,
    "Menu and story speech, battle position and foe queries, battle audio cues (lock-on beacon and health hit beeps)",
    "Menus are spoken as you move through them. In Story Mode, the "
    "boards speak your position, the pieces you reach, and the "
    "yes-or-no questions the board asks; story dialogue boxes speak "
    "their lines with the speaker's name, and the pause menu in "
    "cutscenes speaks its rows. In battle, speech "
    "covers on-demand queries: where you are, and the direction, "
    "distance and state of your foe or the EX core.\n"
    "Continuous battle information is carried by audio cues, not "
    "speech: with a lock-on, the beacon's pulse quickens as your "
    "target closes, and its tone differs for an enemy and for an EX "
    "core. Health is carried by hit beeps: a beep on every hit that "
    "drops a health bar, the foe on the right and you on the left, "
    "the pitch falling as that health falls; the percent itself is "
    "spoken only at 75, 50, 25 and nearly gone, and exact numbers "
    "stay on the battle queries.\n"
    "Supported version: Dissidia Final Fantasy, USA (ULUS10437).",
};

} // namespace oga
