/*
 * dbzar_adapter_test.cpp — host test for the Another Road (DBZ Shin Budokai 2) adapter,
 * against SYNTHETIC memory built from the live-verified field-mode layout.
 *
 * WHY SYNTHETIC (same rule as dbz_adapter_test.cpp and dissidia_adapter_test.cpp): the
 * adapter's job is to turn bytes into speech, and the bytes that matter are already known
 * exactly (decompile + a live read of the relocated bases). Feeding it a fake RAM image
 * tests the LOGIC without booting a PSP title, and it runs in milliseconds.
 *
 * ⛔ THE MOCK MUST MAP ABSOLUTE ADDRESSES. The adapter reads ABSOLUTE PSP RAM addresses
 * (0x08xxxxxx); the mock translates them to a buffer offset. Subtract the base, then mask.
 *
 * The test asserts the CONTRACT, not the implementation:
 *   1. outside Another Road nothing speaks (the mode gate holds);
 *   2. WhereAmI names the LOWEST city first and counts the damage bands using the GAME's
 *      own 80/50/30 thresholds;
 *   3. a city crossing a band speaks once per fall; the band re-arms only after the
 *      city recovers five points past it, so a repaired city falling again speaks,
 *      but hovering at the edge does not;
 *   4. repair (health rising) is not an event;
 *   5. empty slots (id 0) and unused entities (team -1) are never spoken about;
 *   6. Ready() is false with the mode flag clear.
 */
#include "adapter.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>

static uint8_t RAM[0x200000];
static const uint32_t RAMBASE = 0x08800000;
static inline size_t OFF(uint32_t a) { return (size_t)((a - RAMBASE) & 0x1FFFFF); }

static char SPOKEN[96][224]; static int NSPOKEN = 0;
static char LOGGED[96][256]; static int NLOGGED = 0;

static uint8_t  r8 (void*, uint32_t a) { return RAM[OFF(a)]; }
static uint16_t r16(void*, uint32_t a) { uint16_t v; memcpy(&v, &RAM[OFF(a)], 2); return v; }
static uint32_t r32(void*, uint32_t a) { uint32_t v; memcpy(&v, &RAM[OFF(a)], 4); return v; }
static void spk(void*, const char* s, bool) { if (NSPOKEN < 96) snprintf(SPOKEN[NSPOKEN++], 224, "%s", s); }
static void lg (void*, const char* s) { if (NLOGGED < 96) snprintf(LOGGED[NLOGGED++], 256, "%s", s); }
static void btn(void*, int, bool) {}

namespace oga {
extern const Adapter kDragonBallZAnotherRoad;
// The adapter's entry points are static inside its own TU (as every adapter here keeps
// them), so the test drives the REGISTERED struct -- which is the real contract anyway.
inline bool AT(const Host* h)                 { return kDragonBallZAnotherRoad.attach(h); }
inline bool RD(void)                          { return kDragonBallZAnotherRoad.ready(); }
inline void CM(Command c)                     { kDragonBallZAnotherRoad.command(c); }
inline void FR(void)                          { kDragonBallZAnotherRoad.on_frame(); }
inline void DT(void)                          { kDragonBallZAnotherRoad.detach(); }
inline bool CUE(oga::CueSnapshot* s)         { return kDragonBallZAnotherRoad.cue_snapshot
                                                  ? kDragonBallZAnotherRoad.cue_snapshot(s) : false; }
}
// Focused-test stubs: the registry TU references sibling adapters, but this binary tests
// ONLY the Another Road adapter, so the siblings are null shells never attached/commanded.
// They live INSIDE namespace oga, exactly as the real registry defines them.
namespace oga {
static bool NoAttach(const Host*) { return false; }
static void NoFrame(void) {}
static void NoCommand(Command) {}
static bool NoReady(void) { return false; }
static void NoDetach(void) {}
extern const Adapter kFireEmblemShadowDragon;
extern const Adapter kGameBoyAdvance;
extern const Adapter kDragonBallZSaiyans;
extern const Adapter kDissidiaFinalFantasy;
extern const Adapter kDissidia012;
extern const Adapter kDragonQuestIX;
extern const Adapter kNintendoEntertainmentSystem;
extern const Adapter kNintendo64;
extern const Adapter kPokemonStadium;   // defined beside kNintendo64 in n64_adapter.cpp
const Adapter kFireEmblemShadowDragon = { "fe11", "stub", "B2FE", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kGameBoyAdvance = { "gba", "stub", "AGB", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kDragonBallZSaiyans = { "dbz", "stub", "BRPE", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kDissidiaFinalFantasy = { "dissidia", "stub", "ULUS10437", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kDissidia012 = { "dissidia012", "stub", "ULUS10566", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kDragonQuestIX = { "dq9", "stub", "YDQE", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kNintendoEntertainmentSystem = { "nes", "stub", "", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kNintendo64 = { "n64", "stub", "", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kPokemonStadium = { "pokestadium", "stub", "n64:NPOE:2", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
}

// ---- the live-verified constants, repeated here on purpose -------------------------
// The test must fail if the ADAPTER's constants drift, so it writes through its own copy.
static const uint32_t ENT_BASE = 0x08A852D0u, ENT_STRIDE = 0xF0u;
static const uint32_t CITY_BASE = 0x08A876B0u, CITY_STRIDE = 0x70u;
static const uint32_t AR_MODE = 0x089B51D4u, AR_CHAPTER = 0x089B51D5u;
/// The field module's live pointer. Measured on the real game: 0x09AF1760 while the field
/// is resident, 0 after a battle tears it down. The reader gates on it, because AR_MODE
/// alone stays 1 through battles and menus.
static const uint32_t FIELD_LIVE = 0x089B03E4u;

static void w8 (uint32_t a, uint8_t v)  { RAM[OFF(a)] = v; }
static void w16(uint32_t a, uint16_t v) { memcpy(&RAM[OFF(a)], &v, 2); }
static void w32(uint32_t a, uint32_t v) { memcpy(&RAM[OFF(a)], &v, 4); }
static void wf (uint32_t a, float v)    { memcpy(&RAM[OFF(a)], &v, 4); }

static void CitySet(int slot, uint16_t id, int cur, int max, float x, float z)
{
    uint32_t b = CITY_BASE + slot * CITY_STRIDE;
    w16(b + 0x00, id);
    w32(b + 0x10, 0); wf(b + 0x10, x);
    wf(b + 0x18, z);
    w32(b + 0x20, (uint32_t) cur);
    w32(b + 0x24, (uint32_t) max);
    wf(b + 0x28, 10.0f);
}
static void EntitySet(int slot, int team, float x, float z)
{
    uint32_t b = ENT_BASE + slot * ENT_STRIDE;
    wf(b + 0x00, x);
    wf(b + 0x04, 0.0f);
    wf(b + 0x08, z);
    w32(b + 0x30, (uint32_t) team);
}

// ---- menu / character-select fixtures (the live-verified layout) -----------
static const uint32_t T_MENU_TABLE = 0x089EBBA0u, T_MENU_STRIDE = 0x14u;
static const uint32_t T_S = 0x08900000u;          // menu state struct S (holder H = S + 0x198)
static const uint32_t T_MSG_NAMES = 0x08902000u;  // #MSG names pointer array
static const uint32_t T_MSG_TEXTS = 0x08902400u;  // #MSG UTF-16 text pointer array
static const uint32_t T_MSG_NAME0 = 0x08903000u;  // ASCII message names
static const uint32_t T_MSG_TEXT0 = 0x08904000u;  // UTF-16 message texts
static const uint32_t T_CS = 0x08910000u;         // "PLAYER\0\0COM\0" start (cursor at +0x10)
static const uint32_t T_ROSTER_TABLE = 0x08A243F0u;
static const uint32_t T_ROSTER_STR0 = 0x08920000u;

static void menuPutUtf16(uint32_t at, const char* s)
{
    for (; *s; s++, at += 2) { w8(at, (uint8_t)*s); w8(at + 1, 0); }
    w16(at, 0);
}
static void menuPutAscii(uint32_t at, const char* s)
{
    for (; *s; s++) w8(at++, (uint8_t)*s);
    w8(at, 0);
}
static void menuMsg(int idx, const char* name, const char* text)
{
    uint32_t na = T_MSG_NAME0 + (uint32_t) idx * 0x20;
    uint32_t ta = T_MSG_TEXT0 + (uint32_t) idx * 0xC0;
    menuPutAscii(na, name);
    menuPutUtf16(ta, text);
    w32(T_MSG_NAMES + (uint32_t) idx * 4, na);
    w32(T_MSG_TEXTS + (uint32_t) idx * 4, ta);
}
static void menuMsgContainer(int count)
{
    uint32_t c = T_S + 0xA80;
    w8(c, '!'); w8(c + 1, 'M'); w8(c + 2, 'S'); w8(c + 3, 'G');
    w16(c + 0x12, (uint16_t) count);
    w32(c + 0x14, T_MSG_NAMES);
    w32(c + 0x18, T_MSG_TEXTS);
}
static void menuSet(int menuId, int count, int sel)
{
    w32(T_S + 0x198, T_MENU_TABLE + (uint32_t) menuId * T_MENU_STRIDE);
    w32(T_S + 0x19C, (uint32_t) menuId);
    w32(T_S + 0x070, (uint32_t) menuId);
    w32(T_S + 0x994, (uint32_t) count);
    w32(T_S + 0x998, (uint32_t) sel);
}
static void menuItemText(int idx, int textId)
{
    uint32_t b = T_S + 0x214 + (uint32_t) idx * 0x78;
    w16(b + 0x2a, (uint16_t) idx);
    w16(b + 0x2e, (uint16_t)(int16_t) textId);
}
/// Toggle-row descriptor fields (live 2026-12-24): +0x24 widget type (1 toggle),
/// +0x38 current value index, +0x3c value count.
static void menuToggleItem(int row, int type, int idx, int count)
{
    uint32_t b = T_S + 0x214 + (uint32_t) row * 0x78;
    w32(b + 0x24, (uint32_t) type);
    w32(b + 0x38, (uint32_t) idx);
    w32(b + 0x3c, (uint32_t) count);
}
static void menuClearState(void)
{
    for (uint32_t a = T_S; a < T_S + 0xAA0; a += 4) w32(a, 0);
}
// ---- AR field-message + state fixtures (live-verified 2026-12-23) ------------------
// AR state base 0x08A8A6E0 = FUN_000213c4's live return (lui 0x08a9 / addiu 0xa6e0); +0x00
// is the mission clock in frames and +0x6F4 a pointer to a pointer to the limit in SECONDS.
// The three message-table words point at the loaded AR #MSG containers.
static const uint32_t T_AR_STATE = 0x08A8A6E0u;
static const uint32_t T_AR_TICK_ADDR = T_AR_STATE + 0x00u;
static const uint32_t T_AR_TIME_PTR_ADDR = T_AR_STATE + 0x6F4u;
static const uint32_t T_AR_LIMIT_ADDR = 0x089A6000u;
static const uint32_t T_AR_CITY_PTR = 0x08A8B408u;
static const uint32_t T_AR_MISSION_PTR = 0x08A8B4F4u;
static const uint32_t T_AR_CLEAR_PTR = 0x08A8B4FCu;
static const uint32_t T_AR_CITY = 0x089A0000u, T_AR_MISSION = 0x089A2000u, T_AR_CLEAR = 0x089A4000u;
/// Senzu plates (two 0xC-byte structs at 0x08A8ADE0) and the mission-slot selector
/// (slot 0x08A85160, step 0x08A85164, 38-byte slot->mission-id table 0x089B1ACF).
static const uint32_t T_AR_SIDE_PLATE = 0x08A8ADE0u;
static const uint32_t T_AR_MISSION_SLOT = 0x08A85160u;
static const uint32_t T_AR_MISSION_STEP = 0x08A85164u;
static const uint32_t T_AR_SLOT_TABLE = 0x089B1ACFu;
static const uint32_t ENT_SENZU = 0x68u;

static void arMsgContainer(uint32_t c, uint32_t ptrAddr,
                           const char* const* names, const char* const* texts, int n)
{
    w8(c, '!'); w8(c + 1, 'M'); w8(c + 2, 'S'); w8(c + 3, 'G');
    w16(c + 0x12, (uint16_t) n);
    uint32_t namesArr = c + 0x40, textsArr = c + 0x140;
    uint32_t nameStr = c + 0x400, textStr = c + 0x800;
    w32(c + 0x14, namesArr);
    w32(c + 0x18, textsArr);
    for (int i = 0; i < n; i++) {
        uint32_t na = nameStr + (uint32_t) i * 0x20;
        uint32_t ta = textStr + (uint32_t) i * 0x80;
        menuPutAscii(na, names[i]);
        menuPutUtf16(ta, texts[i]);
        w32(namesArr + (uint32_t) i * 4, na);
        w32(textsArr + (uint32_t) i * 4, ta);
    }
    w32(ptrAddr, c);
}
static void arCityFixture(void)
{
    static const char* names[3] = { "MSG_AR_CITY_00", "MSG_AR_CITY_01", "MSG_AR_CITY_02" };
    static const char* texts[3] = { "City A", "South Village", "City B" };
    arMsgContainer(T_AR_CITY, T_AR_CITY_PTR, names, texts, 3);
}
static void arMissionFixture(void)
{
    static const char* names[6] = {
        "MSG_AR_MISSION_01_00", "MSG_AR_MISSION_01_01", "MSG_AR_MISSION_01_02",
        "MSG_AR_MISSION_02_00", "MSG_AR_MISSION_02_01", "MSG_AR_MISSION_02_02" };
    // The real container strings are printf templates: quoted, with a newline and "%%".
    static const char* texts[6] = {
        "\"Don't let any city's\nhealth fall below 70%%!\"", "Mission 01", "Mission 02",
        "\"Second mission\nrule.\"", "\"Variant one\nrule.\"", "Mission 04" };
    arMsgContainer(T_AR_MISSION, T_AR_MISSION_PTR, names, texts, 6);
}
static void arClearFixture(void)
{
    static const char* names[2] = { "MSG_AR_CLEAR_00", "MSG_AR_CLEAR_01" };
    static const char* texts[2] = { "\"Defeat Dabura in a\nlimited time!\"", "\"Defeat the second boss!\"" };
    arMsgContainer(T_AR_CLEAR, T_AR_CLEAR_PTR, names, texts, 2);
}
/// Field slot -> slot table entry -> mission id/step selector (the game's own inputs).
static void arSlotFixture(int slot, int step, int missionId)
{
    w32(T_AR_MISSION_SLOT, (uint32_t) slot);
    w32(T_AR_MISSION_STEP, (uint32_t) step);
    if (slot >= 0 && slot < 38) w8(T_AR_SLOT_TABLE + (uint32_t) slot, (uint8_t) missionId);
}
/// One side's HUD plate names the entity slot whose Senzu box is on screen; the count is
/// entity +0x68.
static void SenzuSet(int side, int entitySlot, int beans)
{
    w32(T_AR_SIDE_PLATE + (uint32_t) side * 0xCu, (uint32_t) entitySlot);
    if (entitySlot >= 0 && entitySlot < 0x25)
        w32(ENT_BASE + (uint32_t) entitySlot * ENT_STRIDE + ENT_SENZU, (uint32_t) beans);
}
static void arTimerFixture(int tickFrames, int limitSec)
{
    w32(T_AR_TICK_ADDR, (uint32_t) tickFrames);
    w32(T_AR_TIME_PTR_ADDR, T_AR_LIMIT_ADDR);
    w32(T_AR_LIMIT_ADDR, (uint32_t) limitSec);
}
static void EntityHealthSet(int slot, int cur, int max, int charId)
{
    uint32_t b = ENT_BASE + (uint32_t) slot * ENT_STRIDE;
    w32(b + 0x5C, (uint32_t) cur);
    w32(b + 0x60, (uint32_t) max);
    w32(b + 0x44, (uint32_t) charId);
}
static void CityNameSet(int slot, int nameId)
{
    w32(CITY_BASE + (uint32_t) slot * CITY_STRIDE + 0x04u, (uint32_t) nameId);
}

static bool logged(const char* needle) {
    for (int i = 0; i < NLOGGED; i++) if (strstr(LOGGED[i], needle)) return true;
    return false;
}

static void charSelSet(int id, uint32_t phase)
{
    w32(T_CS, 0x59414C50u); w32(T_CS + 4, 0x00005245u); w32(T_CS + 8, 0x004D4F43u);
    w32(T_CS + 0x10, (uint32_t) id);
    w32(T_CS + 0x14, 0);
    w32(T_CS + 0x18, 0);
    w32(T_CS + 0x10 - 0x20, phase);
    // Team Edit (phase 2) is gated on its module's own liveness bytes; the stale anchor
    // keeps phase 2 on every screen visited afterwards, so the fixture mirrors the module.
    w8(0x08AB9E00u, phase == 2 ? 1 : 0);   // Team Edit / Customize module live
    w8(0x08AB9E01u, 0);                    // Customize grid flag off
    w8(0x08AB9E03u, phase == 2 ? 1 : 0);   // row selector: 1 = row 0 (the character)
    w8(0x08AB9439u, 0);                    // Booster Album flag off
}

// ---- Team Edit / Customize / Booster Album + Profile Card child fixtures -----------
static const uint32_t T_TE_LIVE = 0x08AB9E00u, T_TE_CUST = 0x08AB9E01u, T_TE_ROW = 0x08AB9E03u;
static const uint32_t T_TE_MASK = 0x08ABA2F8u, T_TE_SAVED = 0x08B22B10u;
static const uint32_t T_CUST_CC = 0x08AB9F68u, T_CUST_CR = 0x08AB9F6Cu, T_CUST_SLOTS = 0x08AB9B2Cu;
static const uint32_t T_DEFS_PTR = 0x08AB9B24u, T_DEFS = 0x08982000u;
static const uint32_t T_ALBUM_LIVE = 0x08AB9439u, T_ALBUM_CAT = 0x08AB943Au, T_ALBUM_BLOCKS = 0x08AB943Cu;
static const uint32_t T_SHOP_VAR = 0x089ED8E0u, T_SHOP = 0x08980000u;
static const uint32_t T_BD_TAB = 0x08AB7D44u, T_PLAY = 0x08B1D8F8u, T_POWER = 0x08B1DFF8u, T_MAXPOWER = 0x08B1DFFCu, T_ARSTATS = 0x08B1E000u;
static const uint32_t T_LOG_VAR = 0x08AB7D4Cu, T_LOG_REC = 0x08B1E010u;
static const uint32_t T_FRIEND_VAR = 0x08AB8024u, T_FRIEND_REC = 0x08B20590u;
static const uint32_t T_SCRATCH = 0x08986000u;
// Battle Data fields (sixth pass): success-ratio inputs, net stats, challenge stats,
// title id + menu container string table.
static const uint32_t T_BD_RATIO_A = 0x08B1DBB4u, T_BD_RATIO_B = 0x08B1DBB8u;
static const uint32_t T_BD_RATIO_MODES = 0x08B44F18u, T_BD_RATIO_BITS = 0x08B1DBE4u;
static const uint32_t T_BD_RATIO_WEIGHTS = 0x08A12B08u;
static const uint32_t T_BD_NET = 0x08B1DB5Au;
static const uint32_t T_BD_CH_COUNT = 0x08AB7D48u, T_BD_CH_TIME = 0x08B22FA0u;
static const uint32_t T_BD_CH_HITS = 0x08B22FA4u, T_BD_CH_DMG = 0x08B22FA6u;
static const uint32_t T_BD_TITLE_ID = 0x08B1DFE4u, T_MENU_CONTAINER_VAR = 0x08B44EDCu;
// Profile Card editor (menuId 10) fixtures.
static const uint32_t T_EDIT_VAR = 0x08B44ED8u, T_EDIT_MODULE = 0x089E8000u;
static const uint32_t T_EDIT_TAB = 0x089BD8C8u, T_EDIT_OPT = 0x089BD8CCu;
static const uint32_t T_EDIT_SHEET_PTR = 0x08AB75A4u, T_EDIT_SHEET = 0x089EC000u;
static const uint32_t T_EDIT_COLOR = 0x08AB7594u;
// Editor sub-screen fixtures (eighth pass; addresses are the live relocated statics).
static const uint32_t T_EDIT_STAMP_BLOCK = 0x08AB7670u, T_EDIT_STAMP = 0x089F0000u;
static const uint32_t T_EDIT_LIST = 0x089F2000u, T_EDIT_SLOT = 0x089F3000u, T_EDIT_SLOT2 = 0x089F3400u;
static const uint32_t T_EDIT_ERASE_SEL = 0x08AB75A8u, T_EDIT_PLACE = 0x08AB75ACu;
static const uint32_t T_EDIT_MODE = 0x08AB75B0u, T_EDIT_REC = 0x08AB75B4u, T_EDIT_EDITREC = 0x089F3300u;
static const uint32_t T_EDIT_COMMENT_VAR = 0x08ABCBBCu, T_EDIT_COMMENT = 0x089F5000u;
static const uint32_t T_EDIT_COMMENT_STATE = 0x08ABCBC0u;
// Booster Shop (album category 3) fixtures.
static const uint32_t T_BSHOP = 0x08AB8C64u;
static const uint32_t T_BD_MODE = 0x089E0000u;
static const uint32_t T_BD_MODE0 = 0x089E0100u, T_BD_EMPTY = 0x089E0200u;
static const uint32_t T_CONTAINER = 0x089E1000u, T_CONT_A8 = 0x089E2000u;
static const uint32_t T_TITLE_TABLE = 0x089E3000u, T_TITLE_STR = 0x089E4000u;

/// The live booster table shape: u16 count at +2, u32 entries at +4.
///   id 0 Normal Health rank1 1pt (0x00010001), id 1 Normal Rush rank1 1pt (0x00011801),
///   id 2 Power Up 25pts (cat1, 0x00004019), id 3 Ultimate 60pts (cat2, 0x0000803c).
static void boosterDefsFixture(void)
{
    w32(T_DEFS_PTR, T_DEFS);
    w16(T_DEFS + 2, 4);
    w32(T_DEFS + 4 + 0 * 4, 0x00010001u);
    w32(T_DEFS + 4 + 1 * 4, 0x00011801u);
    w32(T_DEFS + 4 + 2 * 4, 0x00004019u);
    w32(T_DEFS + 4 + 3 * 4, 0x0000803Cu);
}
/// A live-shaped success-ratio fixture: weights 2,4,6,5,10,6,5; mode 0 has 51 games, all
/// wins (value 2 bits), other modes 0; counters 1+1; chapters clear -> 50.0%.
static void battleRatioFixture(void)
{
    static const uint8_t weights[7] = { 2, 4, 6, 5, 10, 6, 5 };
    for (int i = 0; i < 7; i++) w8(T_BD_RATIO_WEIGHTS + (uint32_t) i, weights[i]);
    w32(T_BD_RATIO_A, 1);
    w32(T_BD_RATIO_B, 1);
    for (uint32_t i = 0; i < 7u * 0x4Au; i++) w8(0x08B1D8FEu + 1u + i, 0);
    w32(T_BD_RATIO_MODES, T_BD_MODE);
    w32(T_BD_MODE + 0x10, T_BD_MODE0);
    for (uint32_t i = 1; i < 4; i++) w32(T_BD_MODE + 0x10 + i * 4, T_BD_EMPTY);
    w16(T_BD_EMPTY + 2, 0);
    w16(T_BD_MODE0 + 2, 51);
    w32(T_BD_RATIO_BITS + 0x00, 0xAAAAAAAAu);
    w32(T_BD_RATIO_BITS + 0x04, 0xAAAAAAAAu);
    w32(T_BD_RATIO_BITS + 0x08, 0xAAAAAAAAu);
    w32(T_BD_RATIO_BITS + 0x0C, 0x2Au);
}
static void battleTitleFixture(int id, const char* text)
{
    w32(T_BD_TITLE_ID, (uint32_t) id);
    w32(T_MENU_CONTAINER_VAR, T_CONTAINER);
    w32(T_CONTAINER + 0xA8, T_CONT_A8);
    w32(T_CONT_A8 + 0x18, T_TITLE_TABLE);
    if (id > 0) {
        menuPutUtf16(T_TITLE_STR, text);
        w32(T_TITLE_TABLE + (uint32_t) id * 4, T_TITLE_STR);
    }
}
static void rosterSet(void)
{
    static const char* names[24] = {
        "Goku","Teen Gohan","Gohan","Vegeta","Trunks","Krillin","Piccolo","Frieza",
        "Android #18","Cell","Kid Buu","Cooler","Broly","Gotenks","Gogeta","Vegito",
        "Pikkon","Janemba","Future Gohan","Majin Buu","Super Buu","Dabura","Bardock","Future Trunks"
    };
    for (int i = 0; i < 24; i++) {
        uint32_t a = T_ROSTER_STR0 + (uint32_t) i * 0x20;
        for (const char* s = names[i]; *s; s++, a += 2) { w8(a, (uint8_t)*s); w8(a + 1, 0); }
        w16(a, 0);
        w32(T_ROSTER_TABLE + (uint32_t) i * 4, T_ROSTER_STR0 + (uint32_t) i * 0x20);
    }
}
/// A main-menu fixture as the real game leaves it: 7 items + the loaded #MSG container.
static void setupMainMenu(int sel)
{
    menuClearState();
    menuMsgContainer(8);
    menuMsg(0, "MSG_MN_TOP_0", "An original story that takes place after\n\"Trunks Another Story.\"");
    menuMsg(1, "MSG_MN_TOP_1", "In this mode, you fight CPU opponents one after the other at the World Tournament.");
    menuMsg(2, "MSG_MN_TOP_2", "Participate in battles with various conditions and test your limits.");
    menuMsg(3, "MSG_MN_TOP_3", "Battle other players in ad hoc mode. (Maximum 2 players).");
    menuMsg(4, "MSG_MN_TOP_4", "Select an opponent and practice.");
    menuMsg(5, "MSG_MN_TOP_5", "Manage profile cards or view battle data.");
    menuMsg(6, "MSG_MN_TOP_6", "Edit various settings and Save/Load.");
    menuSet(1, 7, sel);
    for (int i = 0; i < 7; i++) menuItemText(i, i);
}

// ---- Stage Select (chapter map) fixture: live-measured record shape --------
static const uint32_t T_RECORDS = 0x08950000u;
static const uint32_t T_AR_MAP_PTR_A = 0x089B02A8u;
static const uint32_t T_AR_MAP_PTR_B = 0x089B02B4u;
static const uint32_t T_AR_RECORD_PTR = 0x089B4B18u;
static const uint32_t T_AR_CHAPTER = 0x089B51D5u;
static const uint32_t T_AR_NODE = 0x089B51D6u;
/// Relocated progress table (static 0x99dae + module data base 0x08A83B50) and the
/// unlocked-chapter count byte two before it (static 0x99dac). Real addresses from the
/// live boot; the node state is at table + chapter*0x4A + 10 + node*2 (bit0 available,
/// bit1 cleared) and the count byte was 1 on a fresh save.
static const uint32_t T_AR_PROGRESS = 0x08B1D8FEu;
static const uint32_t T_AR_PROGRESS_STRIDE = 0x4Au;
static const uint32_t T_AR_PROGRESS_NODE0 = 10u;
static const uint32_t T_AR_CHAPTER_COUNT = 0x08B1D8FCu;
static void charSelPartner(int player, int partner)
{
    charSelSet(player, 1);
    w32(T_CS + 0x10, ((uint32_t) (partner & 0xFFFF) << 16) | (uint32_t) (player & 0xFFFF));
}
/// A live-measured chapter 0 record: 5 nodes, links as the real chapter 1 has them.
static void stageFixture(void)
{
    static const uint8_t nodes[5][10] = {
        { 0x02, 0x04, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0x01, 0xFF, 0xFF },
        { 0x12, 0x00, 0x01, 0x15, 0x00, 0xFF, 0xFF, 0x02, 0x03, 0xFF },
        { 0x22, 0x04, 0x01, 0x01, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
        { 0x23, 0x03, 0x02, 0x17, 0x01, 0xFF, 0xFF, 0x04, 0xFF, 0xFF },
        { 0x33, 0x04, 0x02, 0x02, 0x03, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
    };
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 10; j++) w8(T_RECORDS + (uint32_t) i * 10 + j, nodes[i][j]);
    for (int k = 5; k < 32; k++) w8(T_RECORDS + (uint32_t) k * 10 + 2, 0xFF);
    w32(T_AR_RECORD_PTR, T_RECORDS);
    w32(T_AR_MAP_PTR_A, 0x08C00BC0u);
    w32(T_AR_MAP_PTR_B, 0x0893E2E0u);
    w8(0x089B51D4u, 1);              // AR_MODE
    w8(T_AR_CHAPTER, 0);
    w8(T_AR_NODE, 0);
    w32(0x089B03E4u, 0);             // FIELD_LIVE
    // Fresh-save progress: the count byte is 1 and every node state byte is 0.
    for (uint32_t i = 0; i < 2u + T_AR_PROGRESS_STRIDE * 7u; i++) w8(T_AR_CHAPTER_COUNT + i, 0);
    w8(T_AR_CHAPTER_COUNT, 1);
}
/// Progress node `node` of chapter 0 in the Stage Select fixture.
static void stageSetNodeState(int node, uint8_t state)
{
    w8(T_AR_PROGRESS + T_AR_PROGRESS_NODE0 + (uint32_t) node * 2u, state);
}

// ---- pause fixtures (live-verified layouts) --------------------------------
static const uint32_t T_PAUSE = 0x08B44D20u;
static const uint32_t T_PAUSE_ACTIVE = 0x08B248F4u;
static const uint32_t T_PAUSE_MODE = 0x08B44E24u;
static const uint32_t T_PAUSE_DISPLAY = 0x08B24A80u;
static const uint32_t T_PAUSE_TASK_MAIN = 0x08960000u;
static const uint32_t T_PAUSE_TASK_DRAW = 0x08960020u;
static const uint32_t T_PAUSE_PAGE = 0x08970000u;
static const uint32_t T_PAUSE_ROWS = 0x08971000u;
static const uint32_t T_FPAUSE = 0x08A8A6C4u;

static void pauseClear(void)
{
    for (uint32_t i = 0; i < 0x40; i += 4) w32(T_PAUSE + i, 0);
    for (uint32_t i = 0; i < 0x20; i += 4) w32(T_PAUSE_PAGE + i, 0);
    for (uint32_t i = 0; i < 16u * 12u; i += 4) w32(T_PAUSE_ROWS + i, 0);
    for (uint32_t i = 0; i < 0x20; i += 4) w32(T_FPAUSE + i, 0);
    w32(T_PAUSE_ACTIVE, 0); w32(T_PAUSE_MODE, 0); w32(T_PAUSE_DISPLAY, 0);
    w8(T_PAUSE_TASK_MAIN, 0); w8(T_PAUSE_TASK_DRAW, 0);
}
static void pauseFixture(bool battle, int sel)
{
    pauseClear();
    menuPutAscii(T_PAUSE_TASK_MAIN, "[PAUSE] MAIN");
    menuPutAscii(T_PAUSE_TASK_DRAW, "[PAUSE] DRAW");
    w32(T_PAUSE + 0x00, T_PAUSE_TASK_MAIN);
    w32(T_PAUSE + 0x04, T_PAUSE_TASK_DRAW);
    w32(T_PAUSE + 0x08, T_PAUSE_PAGE);
    w16(T_PAUSE + 0x0E, 1);
    w16(T_PAUSE + 0x10, (uint16_t) sel);
    w32(T_PAUSE_ACTIVE, 1);
    w32(T_PAUSE_MODE, battle ? 1u : 3u);
    static const int train[13] = {1,6,7,8,9,10,11,21,20,5,12,4,3};
    static const int bt[5] = {0,21,20,4,3};
    int n = battle ? 5 : 13;
    const int* ids = battle ? bt : train;
    w32(T_PAUSE_PAGE + 0, T_PAUSE_ROWS);
    w32(T_PAUSE_PAGE + 4, 0);
    w32(T_PAUSE_PAGE + 8, (uint32_t) n);
    for (int i = 0; i < n; i++) {
        w32(T_PAUSE_ROWS + (uint32_t) i * 12 + 0, (uint32_t) ids[i]);
        w32(T_PAUSE_ROWS + (uint32_t) i * 12 + 4, 0xFFFFFFFFu);
        w32(T_PAUSE_ROWS + (uint32_t) i * 12 + 8, 0);
    }
}
static void fieldPauseFixture(int sel, uint32_t state)
{
    pauseClear();
    w32(T_FPAUSE + 0x00, (uint32_t) sel);
    w32(T_FPAUSE + 0x04, 0);
    w32(T_FPAUSE + 0x08, 0x88u);
    w32(T_FPAUSE + 0x0C, 0x48u);
    w32(T_FPAUSE + 0x18, state);
    w8(AR_MODE, 1);
    w32(FIELD_LIVE, 0x09AF1760u);
}

/// An Options fixture (menuId 6): 6 rows, the live-verified text ids and descriptions.
static void setupOptions(int sel)
{
    menuClearState();
    menuMsgContainer(72);
    menuMsg(42, "MSG_MN_OPT_0", "Change controls in a\nbattle as desired.");
    menuMsg(43, "MSG_MN_OPT_1", "Adjust the volume of\nmusic and sound.");
    menuMsg(44, "MSG_MN_OPT_2", "Save/Load game data.");
    menuMsg(45, "MSG_MN_OPT_3", "Select whether games can be\ninterrupted by challengers.");
    menuMsg(48, "MSG_MN_OPT_6", "Set the display for \nthe Health and Ki Gauges.");
    menuMsg(69, "MSG_MN_LOC_01", "Voice Select");
    menuSet(6, 6, sel);
    menuItemText(0, 42); menuItemText(1, 43); menuItemText(2, 44);
    menuItemText(3, 45); menuItemText(4, 48); menuItemText(5, 69);
}

/// Did the most recently spoken line contain this text?
static bool SPOKEN_LAST_HAS(const char* n) {
    return NSPOKEN > 0 && strstr(SPOKEN[NSPOKEN - 1], n) != nullptr;
}

/// Walk the target ring onto the CITY kind, so a read is about a city rather than an enemy.
static void g_select_city(void)
{
    oga::CM(oga::Command::MenuNext);
    for (int i = 0; i < 6; i++) {
        if (SPOKEN_LAST_HAS("City")) return;
        oga::CM(oga::Command::MenuNext);
    }
}

static int NCHECK = 0, NFAIL = 0;
static void ok(const char* what, bool cond) {
    NCHECK++;
    if (!cond) { NFAIL++; printf("  FAIL %s\n", what); } else { printf("  ok   %s\n", what); }
}
static bool said(const char* needle) {
    for (int i = 0; i < NSPOKEN; i++) if (strstr(SPOKEN[i], needle)) return true;
    return false;
}
/// ORDER MATTERS for the city list ("worst first"), and `said()` cannot express that:
/// it asks only whether a line was spoken anywhere, so a list sorted best-first passed.
/// This returns the index of the first line containing the needle, or -1.
static int saidAt(const char* needle) {
    for (int i = 0; i < NSPOKEN; i++) if (strstr(SPOKEN[i], needle)) return i;
    return -1;
}
static void clear() { NSPOKEN = 0; NLOGGED = 0; }

static oga::Host H;
static void setup(void)
{
    memset(RAM, 0, sizeof RAM);
    // every entity slot starts unused: team -1
    for (int i = 0; i < 0x25; i++) w32(ENT_BASE + i * ENT_STRIDE + 0x30, (uint32_t) -1);
    memset(&H, 0, sizeof H);
    H.read8 = r8; H.read16 = r16; H.read32 = r32;
    H.speak = spk; H.log = lg; H.set_button = btn; H.ctx = nullptr;
    H.announce_q = nullptr;   // direct-wire path, so assertions are synchronous
    H.now_ms = 1000;
    oga::AdapterSpeechReset();
    clear();
}

// ---- 1v1 battle HUD fixtures (live-verified 2026-12-23) ---------------------
// The two 0x178-byte HUD records at 0x08B24600, the hide/timer/mode words beside
// them, and the battle context pointer that is the liveness gate.
static const uint32_t T_BTL_HUD = 0x08B24600u, T_BTL_HUD_STRIDE = 0x178u;
static const uint32_t T_BTL_HIDE = 0x08B24A68u, T_BTL_STATE = 0x08B24A6Cu;
static const uint32_t T_BTL_TIMER = 0x08B24A70u, T_BTL_MODE = 0x08B24A7Cu;
static const uint32_t T_BTL_CTX = 0x08B2310Cu;
static void battleSet(int i, int id, int hp, int maxhp, int ki)
{
    uint32_t b = T_BTL_HUD + (uint32_t) i * T_BTL_HUD_STRIDE;
    w16(b + 0x00, (uint16_t) id);
    w32(b + 0x04, (uint32_t) maxhp);
    w32(b + 0x08, (uint32_t) hp);
    w32(b + 0x0C, (uint32_t) hp);
    w32(b + 0x10, 7000u);
    w32(b + 0x18, (uint32_t) ki);
}
/// A live Another Road battle: your fighter (id 19 Majin Buu) vs the opponent (23 Future Trunks).
static void battleFixture(int id0, int hp0, int max0, int ki0,
                          int id1, int hp1, int max1, int ki1, int timer)
{
    battleSet(0, id0, hp0, max0, ki0);
    battleSet(1, id1, hp1, max1, ki1);
    w32(T_BTL_HIDE, 0);
    w32(T_BTL_STATE, 2);
    w32(T_BTL_TIMER, (uint32_t) timer);
    w32(T_BTL_MODE, 8);
    w32(T_BTL_CTX, 0x08AB3320u);
}

// ---- post-battle RESULT screen fixtures (live-verified 2026-12-23, tenth pass) -----
// The result record sits at 0x08AB48C0: +0x04 state 0x22, +0x08 Total, +0x0C rank 1..5,
// +0x24 stars (Health, TIME, TECH), +0x28 total before, +0x2C this battle's award.
static const uint32_t T_RES = 0x08AB48C0u;
static void resultSet(int rank, int health, int time, int tech, int prev, int award)
{
    w32(T_RES + 0x04, 0x22u);
    w32(T_RES + 0x08, (uint32_t)(prev + award));
    w32(T_RES + 0x0C, (uint32_t) rank);
    w8(T_RES + 0x24, (uint8_t) health);
    w8(T_RES + 0x25, (uint8_t) time);
    w8(T_RES + 0x26, (uint8_t) tech);
    w8(T_RES + 0x27, 0);
    w32(T_RES + 0x28, (uint32_t) prev);
    w32(T_RES + 0x2C, (uint32_t) award);
    w32(T_RES + 0x3C, 12837u);
    w32(T_RES + 0x40, 14514u);
    w32(T_RES + 0x18, 27351u);
}
/// The live RESULT screen after a won battle: rank S (5), TIME 7 / TECH 1 / Health 7,
/// Total 1280 (0 before + 1280 this battle). The frozen battle HUD records and the HUD
/// module state 2 are still in place, as measured on the real screen.
static void resultFixture(int rank, int health, int time, int tech, int prev, int award)
{
    battleFixture(19, 4400, 4500, 3907, 23, -500, 3000, 689, -1);
    w32(T_BTL_HIDE, 1);        // bit 0 set: the HUD is suppressed during the result screens
    resultSet(rank, health, time, tech, prev, award);
}


// ---- story cutscene container fixtures (live layout, 2026-12-24) --------------------------
// Live-verified: 0x08AB7C0C holds the active story #MSG container while a scene plays; the
// container is '!MSG' with count +0x12, name-pointer array +0x14, UTF-16LE text-pointer
// array +0x18, and every entry name is MSG_AR_<chapter>_<scene>_<line>.
static const uint32_t T_STORY_PTR = 0x08AB7C0Cu;
static const uint32_t ST_CONT      = 0x08900000u;
static const uint32_t ST_NAME_BLOB = ST_CONT + 0x0100u;
static const uint32_t ST_NAME_ARR  = ST_CONT + 0x0800u;
static const uint32_t ST_TEXT_ARR  = ST_CONT + 0x0C00u;
static const uint32_t ST_TEXT_BLOB = ST_CONT + 0x1000u;
static void storyLineAscii(int i, const char* name, const char* text)
{
    uint32_t na = ST_NAME_BLOB + (uint32_t) i * 0x40u;
    size_t nl = strlen(name);
    w8(na + nl, 0);
    for (size_t k = 0; k < nl; k++) w8(na + k, (uint8_t) name[k]);
    w32(ST_NAME_ARR + (uint32_t) i * 4u, na);
    uint32_t ta = ST_TEXT_BLOB + (uint32_t) i * 0x80u;
    int n = 0;
    for (; text[n]; n++) w16(ta + (uint32_t) n * 2u, (uint16_t)(uint8_t) text[n]);
    w16(ta + (uint32_t) n * 2u, 0);
    w32(ST_TEXT_ARR + (uint32_t) i * 4u, ta);
}
static void storyLineUnits(int i, const char* name, const uint16_t* units, int n)
{
    uint32_t na = ST_NAME_BLOB + (uint32_t) i * 0x40u;
    size_t nl = strlen(name);
    w8(na + nl, 0);
    for (size_t k = 0; k < nl; k++) w8(na + k, (uint8_t) name[k]);
    w32(ST_NAME_ARR + (uint32_t) i * 4u, na);
    uint32_t ta = ST_TEXT_BLOB + (uint32_t) i * 0x80u;
    for (int k = 0; k < n; k++) w16(ta + (uint32_t) k * 2u, units[k]);
    w16(ta + (uint32_t) n * 2u, 0);
    w32(ST_TEXT_ARR + (uint32_t) i * 4u, ta);
}
static void storyContainer(int count)
{
    w32(ST_CONT, 0x47534D21u);              // '!MSG'
    w16(ST_CONT + 0x12, (uint16_t) count);
    w32(ST_CONT + 0x14, ST_NAME_ARR);
    w32(ST_CONT + 0x18, ST_TEXT_ARR);
    w32(T_STORY_PTR, ST_CONT);
    w8(AR_MODE, 1);
    w32(FIELD_LIVE, 0);
    w32(T_BTL_STATE, 0);
}

int main(void)
{
    printf("Another Road (DBZ Shin Budokai 2) adapter tests\n");

    // ---------------------------------------------------------------- 1. the mode gate
    setup();
    ok("attach succeeds (game id already matched in the registry)", oga::AT(&H));
    ok("Ready() is false while the mode flag is clear", !oga::RD());
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("outside Another Road, WhereAmI speaks a plain refusal", NSPOKEN == 1 && said("Not in story mode"));

    // ---------------------------------------------------------------- 2. in story mode
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u); w8(AR_CHAPTER, 0);
    ok("Ready() is true once the mode flag is set and the city array is mapped", oga::RD());

    // No cities yet must be said, not silently skipped.
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("with no city ids set, WhereAmI says there are no cities yet",
       NSPOKEN == 1 && said("No cities yet"));

    // Three cities, deliberately out of order: slot 2 worst, slot 0 best.
    CitySet(0, 0x0001, 900, 1000, 0.f,   0.f);     // 90%  -> healthy
    CitySet(1, 0x0002, 400, 1000, 100.f, 0.f);     // 40%  -> hurt (<50)
    CitySet(2, 0x0003, 250, 1000, 200.f, 0.f);     // 25%  -> critical (<30)
    EntitySet(0, 0, 0.f, 0.f);                     // player side
    EntitySet(5, 2, 300.f, 0.f);                   // enemy side
    EntitySet(6, 2, 300.f, 0.f);                   // enemy side

    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("WhereAmI leads with the LOWEST city health, not slot 0",
       NSPOKEN >= 1 && said("lowest 25 percent"));
    ok("WhereAmI counts the game's own critical band (under 30%)",
       said("1 critical"));
    ok("WhereAmI counts live enemies from the entity array", said("2 enemies"));

    // The city list walks every city, worst first, one line each. It lives on NextEnemy;
    // MenuNext/MenuPrev are the target ring, which is a different question.
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("city list announces the count", said("3 cities"));
    {
        int crit = saidAt("City 3, 25 percent");
        int hurt = saidAt("City 2, 40 percent");
        int fine = saidAt("City 1, 90 percent");
        ok("city list names the critical city FIRST (order, not just presence)",
           crit >= 0 && hurt >= 0 && fine >= 0 && crit < hurt && hurt < fine);
    }

    // Empty slots must never be spoken about: slot 3 and 4 are id 0.
    ok("empty city slots (id 0) are never listed",
       !said("City 4,") && !said("City 5,"));

    // ---------------------------------------------------------------- 3. the band cue
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    CitySet(0, 0x0001, 900, 1000, 0.f, 0.f);
    oga::FR();                       // seeds the ratio at 90%
    clear();
    CitySet(0, 0x0001, 780, 1000, 0.f, 0.f);     // 90% -> 78%: crosses 80
    oga::FR();
    ok("a city falling through 80% speaks once", NSPOKEN == 1 && said("City 1 below 80 percent"));

    clear();
    CitySet(0, 0x0001, 770, 1000, 0.f, 0.f);     // still under 80: no new band
    oga::FR();
    ok("staying inside the same band does not repeat", NSPOKEN == 0);

    clear();
    CitySet(0, 0x0001, 480, 1000, 0.f, 0.f);     // -> 48%: crosses 50
    oga::FR();
    ok("crossing 50% speaks 'below half'", NSPOKEN == 1 && said("below half"));

    clear();
    CitySet(0, 0x0001, 280, 1000, 0.f, 0.f);     // -> 28%: crosses 30
    oga::FR();
    ok("crossing 30% speaks 'critical'", NSPOKEN == 1 && said("critical"));

    // ⛔ THE BOUNDARY IS THE THING UNDER TEST. Mutation testing showed that asserting only
    // the WORDS let a wrong threshold (90/60/40) pass the suite: the message was still
    // "below 80 percent", it just fired at 90. So probe each band's edge from BOTH sides.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    CitySet(0, 0x0001, 850, 1000, 0.f, 0.f);
    oga::FR();                                   // seed at 85%
    clear();
    CitySet(0, 0x0001, 810, 1000, 0.f, 0.f);      // 81%: still ABOVE the 80 band
    oga::FR();
    ok("81 percent does NOT trip the 80 band (the edge is exactly 0.8)", NSPOKEN == 0);
    clear();
    CitySet(0, 0x0001, 795, 1000, 0.f, 0.f);      // 79.5%: just BELOW it
    oga::FR();
    ok("79.5 percent DOES trip it, so the threshold is 0.8 and not 0.9",
       NSPOKEN == 1 && said("below 80 percent"));

    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    CitySet(0, 0x0001, 550, 1000, 0.f, 0.f);
    oga::FR();                                   // seed at 55%
    clear();
    CitySet(0, 0x0001, 510, 1000, 0.f, 0.f);      // 51%: above the 50 band
    oga::FR();
    ok("51 percent does NOT trip the 50 band", NSPOKEN == 0);
    clear();
    CitySet(0, 0x0001, 495, 1000, 0.f, 0.f);      // 49.5%: below it
    oga::FR();
    ok("49.5 percent DOES trip it, so that threshold is 0.5 and not 0.6",
       NSPOKEN == 1 && said("below half"));

    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    CitySet(0, 0x0001, 350, 1000, 0.f, 0.f);
    oga::FR();                                   // seed at 35%
    clear();
    CitySet(0, 0x0001, 310, 1000, 0.f, 0.f);      // 31%: above the 30 band
    oga::FR();
    ok("31 percent does NOT trip the critical band", NSPOKEN == 0);
    clear();
    CitySet(0, 0x0001, 295, 1000, 0.f, 0.f);      // 29.5%: below it
    oga::FR();
    ok("29.5 percent DOES trip it, so that threshold is 0.3 and not 0.4",
       NSPOKEN == 1 && said("critical"));

    // 4. repair is not an event
    clear();
    CitySet(0, 0x0001, 700, 1000, 0.f, 0.f);     // health RISING: the player is repairing
    oga::FR();
    ok("repair (health rising) never speaks", NSPOKEN == 0);

    // ---------------------------------------------------------------- 3b. the re-arm
    // The latch owns once-per-crossing now, not the announcement queue's dedup:
    // recovery INSIDE the five-point margin leaves the band latched (edge-hover
    // stays quiet); recovery PAST it re-arms, and the next fall is a new event.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    CitySet(0, 0x0001, 900, 1000, 0.f, 0.f);
    oga::FR();                                   // seed at 90%
    clear();
    CitySet(0, 0x0001, 780, 1000, 0.f, 0.f);     // crosses 80
    oga::FR();
    ok("first fall through 80 speaks (re-arm setup)", NSPOKEN == 1 && said("below 80 percent"));
    clear();
    CitySet(0, 0x0001, 820, 1000, 0.f, 0.f);     // repair to 82%: above the band, inside the margin
    oga::FR();
    CitySet(0, 0x0001, 790, 1000, 0.f, 0.f);     // falls through 80 again
    oga::FR();
    ok("repair inside the margin does NOT re-arm: the second fall is quiet", NSPOKEN == 0);
    clear();
    CitySet(0, 0x0001, 860, 1000, 0.f, 0.f);     // repair to 86%: past band + 5 points
    oga::FR();
    CitySet(0, 0x0001, 790, 1000, 0.f, 0.f);     // falls through 80 a third time
    oga::FR();
    ok("repair past the margin re-arms: the third fall speaks again",
       NSPOKEN == 1 && said("below 80 percent"));

    // ---------------------------------------------------------------- 3c. the plunge
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    CitySet(0, 0x0001, 900, 1000, 0.f, 0.f);
    oga::FR();                                   // seed at 90%
    clear();
    CitySet(0, 0x0001, 280, 1000, 0.f, 0.f);     // 90% -> 28% in one step: crosses all three bands
    oga::FR();
    ok("a plunge across all three bands speaks once, and says 'critical'",
       NSPOKEN == 1 && said("critical") && !said("below 80 percent"));

    // ---------------------------------------------------------------- 3d. first sight ON a band
    // Regression (Copilot follow-up): the first-sight prime must use the same strict
    // inequality as the crossing rule below it. A city first seen exactly ON a band has
    // not crossed it yet; if the prime latches that band anyway (<=), the fall through
    // it can never announce.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    CitySet(0, 0x0001, 800, 1000, 0.f, 0.f);
    oga::FR();                                   // first sight at exactly 80%
    clear();
    CitySet(0, 0x0001, 790, 1000, 0.f, 0.f);     // first fall below it
    oga::FR();
    ok("a city first seen at exactly 80% still announces its fall below 80",
       NSPOKEN == 1 && said("below 80 percent"));

    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    CitySet(0, 0x0001, 500, 1000, 0.f, 0.f);
    oga::FR();                                   // first sight at exactly 50%
    clear();
    CitySet(0, 0x0001, 490, 1000, 0.f, 0.f);     // first fall below it
    oga::FR();
    ok("a city first seen at exactly 50% still announces its fall below half",
       NSPOKEN == 1 && said("below half"));

    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    CitySet(0, 0x0001, 300, 1000, 0.f, 0.f);
    oga::FR();                                   // first sight at exactly 30%
    clear();
    CitySet(0, 0x0001, 290, 1000, 0.f, 0.f);     // first fall below it
    oga::FR();
    ok("a city first seen at exactly 30% still announces its fall to critical",
       NSPOKEN == 1 && said("critical"));

    // 5. unused entities are not counted as enemies
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    CitySet(0, 0x0001, 1000, 1000, 0.f, 0.f);
    // every slot is team -1 from setup(): a full array of unused slots
    for (int i = 0; i < 0x25; i++) EntitySet(i, -1, 0.f, 0.f);
    clear();
    oga::CM(oga::Command::PrevEnemy);          // status; NextEnemy is now the city list
    ok("37 unused entity slots report 0 enemies, not 37", said("0 enemies"));
    clear();
    oga::CM(oga::Command::Status);             // the same summary on its own command
    ok("Status speaks the field summary (cities average, enemy count)",
       NSPOKEN >= 1 && said("average 100 percent") && said("0 enemies"));
    ok("Status with no containers and no timer says so instead of staying silent",
       said("No time limit.") && said("Mission text unavailable."));

    // 6. readiness follows the LIVE gate, not the mode flag and not the array alone
    // ⛔ TWO CASES, because one of them cannot distinguish the gate forms. Clearing AR_MODE is
    // answered identically by the mode byte and by the full gate, so on its own it let a
    // mutation that dropped the FIELD_LIVE condition pass. The second case -- mode STILL set,
    // field pointer cleared -- is the one that pins the gate.
    w8(AR_MODE, 0);
    ok("Ready() goes false when story mode is left", !oga::RD());
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0);
    ok("Ready() ALSO goes false with story mode still set but the field torn down (the real "
       "mid-battle case: AR_MODE stays 1)", !oga::RD());
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("and commands refuse again rather than reading a stale field",
       NSPOKEN == 1 && said("Not in story mode"));

    // 7. the distance bands, through the ring's read. Same maths, same bands.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);
    // Walk the ring to a CITY so the reading is about a city.
    CitySet(0, 0x0001, 1000, 1000, 500.f, 500.f);
    g_select_city();
    clear();
    // (500,500) is 707 units away: the 600..1500 band, which is "far".
    oga::CM(oga::Command::NextUnactedAlly);
    ok("a 707-unit city reads as 'far'", said("City 1") && said("far"));

    CitySet(0, 0x0001, 400, 1000, 300.f, 0.f);
    clear();
    oga::CM(oga::Command::NextUnactedAlly);
    ok("a 300-unit city reads as 'close', so the bands are distinct",
       said("City 1") && said("close") && said("40 percent"));

    // ------------------------------------------- 7a. the LIVENESS gate, as measured on the real game
    // ⛔ MEASURED DEFECT THIS PINS: AR_MODE stays 1 for the whole of Another Road. With cities
    // left in RAM after a mission ends, the reader kept reporting 52%/100%/100% straight through
    // a boss battle, a pause menu, a "CONTINUE?" prompt and a Time Up screen. Gating on the mode
    // byte alone therefore speaks a DEAD mission's health during a battle, which is worse than
    // refusing. The field's live pointer is the second condition.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1);                                  // still "in Another Road"...
    w32(FIELD_LIVE, 0);                              // ...but the field module is gone
    w32(CITY_BASE + 0 * CITY_STRIDE + 0x20, 780);    // a stale damaged city, as the game really leaves it
    w32(CITY_BASE + 0 * CITY_STRIDE + 0x24, 1500);
    wf (CITY_BASE + 0 * CITY_STRIDE + 0x28, 500.0f);
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("mode set but the field torn down REFUSES, so a dead mission cannot be read mid-battle",
       said("Not in story mode") && !said("52 percent") && !said("City 1"));

    // ------------------------------------------------- 7b. the city SHAPE, as measured live
    // ⛔ THE ID IS NOT A TRUTHINESS TEST. Measured in a real stage: every city in play carried
    // id 0x0000, and the two empty slots carried 0xFFFF with cur 0, max 0, radius 0. An adapter
    // testing `id != 0` therefore reads every real city as ABSENT and every empty slot as
    // present -- inverted, silently, for the first city on every map, and it reports zero
    // cities while three are being destroyed.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    w16(CITY_BASE + 0 * CITY_STRIDE + 0x00, 0x0000);     // a real city, id 0
    w32(CITY_BASE + 0 * CITY_STRIDE + 0x20, 1500);
    w32(CITY_BASE + 0 * CITY_STRIDE + 0x24, 1500);
    wf (CITY_BASE + 0 * CITY_STRIDE + 0x28, 500.0f);
    w16(CITY_BASE + 1 * CITY_STRIDE + 0x00, 0xFFFF);     // an empty slot
    w32(CITY_BASE + 1 * CITY_STRIDE + 0x20, 0);
    w32(CITY_BASE + 1 * CITY_STRIDE + 0x24, 0);
    wf (CITY_BASE + 1 * CITY_STRIDE + 0x28, 0.0f);
    clear();
    oga::CM(oga::Command::NextEnemy);                    // the city list
    ok("a city whose id is 0 counts as PRESENT (it is what the game actually writes)",
       said("1 cities") && said("City 1") && said("100 percent"));
    ok("and the 0xFFFF empty slot is NOT listed", !said("City 2"));

    // ---------------------------------------------------------------- 8. the target ring
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    // two enemies, two cities, one ally
    EntitySet(0, 0, 0.f, 0.f);          // the player
    EntitySet(3, 1, 400.f, 0.f);        // enemy A, east (slots 3.. are the enemy side)
    EntitySet(4, 1, 0.f, 400.f);        // enemy B, south
    EntitySet(1, 0, 300.f, 300.f);      // one ally on the player side
    CitySet(0, 0x0001, 900, 1000, 100.f, 0.f);
    CitySet(1, 0x0002, 500, 1000, 200.f, 0.f);

    clear();
    oga::CM(oga::Command::NextUnactedAlly);        // read the ring's starting target
    ok("the ring starts on an enemy (killing them ends the stage)",
       NSPOKEN >= 1 && said("Enemy"));

    clear();
    oga::CM(oga::Command::MenuNext);
    ok("next steps to the second enemy", said("Enemy 2"));

    clear();
    oga::CM(oga::Command::MenuNext);
    ok("stepping past the last enemy enters the CITY kind, worst health first",
       said("City 2, 50 percent"));

    clear();
    oga::CM(oga::Command::MenuNext);
    ok("the next step is the healthier city", said("City 1, 90 percent"));

    clear();
    oga::CM(oga::Command::MenuNext);
    ok("then the ally kind", said("Ally"));

    clear();
    oga::CM(oga::Command::MenuNext);
    ok("and the ring WRAPS back to the first enemy rather than stopping", said("Enemy 1"));

    clear();
    oga::CM(oga::Command::MenuPrev);
    ok("stepping back from the first enemy wraps to the ally", said("Ally"));

    clear();
    oga::CM(oga::Command::MenuPrev);
    ok("stepping back again lands on the last city", said("City 1, 90 percent"));

    // ------------------------------------------------- 8c. R3: the beacon focus (Guide)
    // The Budokai 3 Access convention (2026-12-24): R3 SELECTS the beacon's target.
    // The fixture is section 8's field: two enemies (A east, B south, both 400 away),
    // two cities (slot 0 at 90%, slot 1 at 50%), one ally. The flattened cycle is
    // therefore: Enemy 1, Enemy 2, City 2 (50%), City 1 (90%), Ally.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);          // the player
    EntitySet(3, 1, 400.f, 0.f);        // enemy A, east
    EntitySet(4, 1, 0.f, 400.f);        // enemy B, south
    EntitySet(1, 0, 300.f, 300.f);      // one ally
    CitySet(0, 0x0001, 900, 1000, 100.f, 0.f);
    CitySet(1, 0x0002, 500, 1000, 200.f, 0.f);

    clear();
    oga::CM(oga::Command::Guide);
    ok("R3's first press selects the nearest enemy and speaks it", said("Enemy 1"));
    {
        oga::CueSnapshot cg{};
        ok("and the beacon points at it (east, 400 away)",
           oga::CUE(&cg) && cg.field && cg.kind == 1 && cg.dist > 399.f && cg.dist < 401.f
           && cg.bearing_deg > 89.f && cg.bearing_deg < 91.f);
    }

    clear();
    oga::CM(oga::Command::Guide);
    ok("the next press steps to the second enemy", said("Enemy 2"));
    {
        oga::CueSnapshot cg{};
        ok("and the beacon follows (south, 400 away)",
           oga::CUE(&cg) && cg.kind == 1 && cg.dist > 399.f && cg.dist < 401.f
           && cg.bearing_deg > 179.f && cg.bearing_deg < 181.f);
    }

    clear();
    oga::CM(oga::Command::Guide);
    ok("past the last enemy, R3 enters the cities, worst health first",
       said("City 2, 50 percent"));
    {
        oga::CueSnapshot cg{};
        ok("and the beacon points at the city", oga::CUE(&cg) && cg.kind == 2
           && cg.dist > 199.f && cg.dist < 201.f);
    }

    clear();
    oga::CM(oga::Command::Guide);
    ok("then the healthier city", said("City 1, 90 percent"));

    clear();
    oga::CM(oga::Command::Guide);
    ok("then the ally", said("Ally"));

    clear();
    oga::CM(oga::Command::Guide);
    ok("and R3 WRAPS back to the first enemy", said("Enemy 1"));

    // PINNING: a selection is an identity, not a ring index. Focus enemy B (south),
    // then move enemy A so the nearest-first order flips around it: an index-based
    // selection would silently land on A; the pinned focus must stay on B.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);
    EntitySet(3, 1, 400.f, 0.f);        // enemy A, east, 400
    EntitySet(4, 1, 0.f, 400.f);        // enemy B, south, 400
    CitySet(0, 0x0001, 900, 1000, 100.f, 0.f);
    oga::CM(oga::Command::Guide);       // focus A
    oga::CM(oga::Command::Guide);       // focus B
    EntitySet(3, 1, 900.f, 0.f);        // A retreats east to 900: order is now B, A
    {
        oga::CueSnapshot cg{};
        ok("a pinned focus does NOT drift when the nearest-first order flips around it",
           oga::CUE(&cg) && cg.kind == 1 && cg.dist > 399.f && cg.dist < 401.f
           && cg.bearing_deg > 179.f && cg.bearing_deg < 181.f);
    }

    // VANISH-ADVANCE: B is beaten (slot emptied). The beacon advances within the kind
    // to the enemy now at B's place -- A -- without a press, and the next R3 press
    // continues the cycle from there (A is the last enemy, so: the worst city).
    EntitySet(4, -1, 0.f, 0.f);
    {
        oga::CueSnapshot cg{};
        ok("when the focused enemy is beaten, the beacon advances to the next enemy",
           oga::CUE(&cg) && cg.kind == 1 && cg.dist > 899.f && cg.dist < 901.f
           && cg.bearing_deg > 89.f && cg.bearing_deg < 91.f);
    }
    clear();
    oga::CM(oga::Command::Guide);
    ok("and the next R3 press continues the cycle from the advanced focus",
       said("City 1, 90 percent"));

    // RING-STEP PINNING: stepping the ring by hand is a selection too. Step once to
    // enemy B, then flip the order as above; the beacon must stay on B.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);
    EntitySet(3, 1, 400.f, 0.f);
    EntitySet(4, 1, 0.f, 400.f);
    clear();
    oga::CM(oga::Command::MenuNext);    // ring: enemy B
    ok("the ring step still reads the second enemy", said("Enemy 2"));
    EntitySet(3, 1, 900.f, 0.f);        // order flips: B first, A second
    {
        oga::CueSnapshot cg{};
        ok("and the beacon keeps the stepped-to enemy instead of drifting with the re-sort",
           oga::CUE(&cg) && cg.kind == 1 && cg.dist > 399.f && cg.dist < 401.f
           && cg.bearing_deg > 179.f && cg.bearing_deg < 181.f);
    }

    // EMPTY FIELD: nothing to select, and the refusal names the real state.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);          // the player, and nothing else on the field
    clear();
    oga::CM(oga::Command::Guide);
    ok("R3 on an empty field says there is nothing to point at",
       said("Nothing on the field to point at."));
    {
        oga::CueSnapshot cg{};
        ok("and the cue stays silent on an empty field", !oga::CUE(&cg));
    }

    // OUTSIDE THE FIELD: the same refusal as every other field command.
    setup();
    oga::AT(&H);
    clear();
    oga::CM(oga::Command::Guide);
    ok("R3 outside story mode refuses like the other field commands",
       said("Not in story mode"));

    // ---------------------------------------------------------------- 9. bearing + heading
    // Standing still with a fresh attach: there is no heading yet, so the answer must say
    // WHERE it is but refuse to name a clock direction.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);
    EntitySet(3, 1, 400.f, 0.f);
    clear();
    oga::CM(oga::Command::NextUnactedAlly);
    ok("with no heading yet, the target is named but NO clock direction is given",
       said("Enemy 1") && !said("o'clock") && said("Move to get a direction"));

    // The map's axes: x is EAST, and z DECREASES to the north. The player flies from (0,0) to
    // (0,-200), which is due north, so the heading is 0 degrees.
    EntitySet(0, 0, 0.f, 0.f);
    clear();
    oga::CM(oga::Command::NextUnactedAlly);        // poll 1 seeds the previous position
    EntitySet(0, 0, 0.f, -200.f);                  // poll 2 sees 200 units of northward travel
    clear();
    oga::CM(oga::Command::NextUnactedAlly);

    // ⛔ THE TARGET IS PLACED RELATIVE TO WHERE THE PLAYER NOW IS (0,-200), NOT THE ORIGIN.
    // A target left at (400,0) would be SOUTH-EAST of them, and a test asserting "due east"
    // would then be testing the wrong thing while passing for the wrong reason.
    EntitySet(3, 1, 0.f, -600.f);                  // due NORTH of the player
    clear();
    oga::CM(oga::Command::NextUnactedAlly);
    ok("after flying north, a target due north reads straight ahead",
       said("straight ahead") && said("Enemy 1"));

    EntitySet(3, 1, 400.f, -200.f);                // due EAST of the player
    clear();
    oga::CM(oga::Command::NextUnactedAlly);
    ok("a target due east while flying north reads 3 o'clock", said("3 o'clock"));

    EntitySet(3, 1, -400.f, -200.f);               // due WEST of the player
    clear();
    oga::CM(oga::Command::NextUnactedAlly);
    ok("a target due west reads 9 o'clock", said("9 o'clock"));

    // ---------------------------------------------------------------- 10. the cue snapshot
    oga::CueSnapshot cs{};
    ok("the cue reports a field with a bearing while the field is live",
       oga::CUE(&cs) && cs.field && cs.kind == 1 && cs.heading_live);

    // ⛔ THE STALE-HEADING RULE NEEDS A CLOCK. heading_live only means anything ACROSS TIME: it
    // goes false when the player stops moving and enough time passes. A check that never moves
    // the fake clock cannot see that difference, which is exactly how a mutation pinning
    // heading_live to true survived the first mutation pass.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);
    EntitySet(3, 1, 400.f, 0.f);
    H.now_ms = 10000;
    oga::CM(oga::Command::NextUnactedAlly);           // seed the previous position
    EntitySet(0, 0, 0.f, -200.f);                     // move north: a heading now exists
    H.now_ms = 10500;
    oga::CueSnapshot csFresh{};
    ok("a heading just after moving is live", oga::CUE(&csFresh) && csFresh.heading_live);
    H.now_ms = 10500 + 3000;                         // past kHeadingStaleMs (2500)
    oga::CueSnapshot csStale{};
    ok("after standing still past the window the heading is NOT live",
       oga::CUE(&csStale) && !csStale.heading_live);

    // ---- altitude cue (trailing CueSnapshot.elevation, 2026-12-24) ----
    // Above / below / level / deadband edge / city altitude. The deadband is checked from
    // both sides so a mutation changing 20 to any small number is caught.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);
    EntitySet(3, 1, 400.f, 0.f);
    wf(ENT_BASE + 0 * ENT_STRIDE + 0x04, 100.0f);   // player altitude
    wf(ENT_BASE + 3 * ENT_STRIDE + 0x04, 400.0f);   // target above by 300
    {
        oga::CueSnapshot ce{};
        ok("cue: a target 300 units above reads elevation +1",
           oga::CUE(&ce) && ce.field && ce.elevation == 1);
    }
    wf(ENT_BASE + 3 * ENT_STRIDE + 0x04, 100.0f + 21.0f);   // just outside the 20-unit deadband
    {
        oga::CueSnapshot ce{};
        ok("cue: 21 units above is still above (deadband edge, both sides)",
           oga::CUE(&ce) && ce.elevation == 1);
    }
    wf(ENT_BASE + 3 * ENT_STRIDE + 0x04, 100.0f + 19.0f);   // just inside the deadband
    {
        oga::CueSnapshot ce{};
        ok("cue: 19 units above reads level",
           oga::CUE(&ce) && ce.elevation == 0);
    }
    wf(ENT_BASE + 3 * ENT_STRIDE + 0x04, 100.0f - 21.0f);   // just below
    {
        oga::CueSnapshot ce{};
        ok("cue: 21 units below reads elevation -1",
           oga::CUE(&ce) && ce.elevation == -1);
    }
    wf(ENT_BASE + 3 * ENT_STRIDE + 0x04, 100.0f);
    {
        oga::CueSnapshot ce{};
        ok("cue: equal altitude reads level (0)",
           oga::CUE(&ce) && ce.elevation == 0);
    }
    // City altitude comes from city +0x14 (live: cities 45-46, flight 497).
    CitySet(0, 0x0001, 900, 1000, 500.f, 0.f);
    wf(CITY_BASE + 0 * CITY_STRIDE + 0x14, 45.0f);
    wf(ENT_BASE + 0 * ENT_STRIDE + 0x04, 497.0f);
    {
        // Select the city kind so the ring points at the city, not the enemy.
        bool onCity = false;
        for (int step = 0; step < 4 && !onCity; step++) {
            clear();
            oga::CM(oga::Command::MenuNext);
            onCity = said("City");
        }
        oga::CueSnapshot ce{};
        ok("cue: the ring reaches the city for the altitude check", onCity);
        ok("cue: a city at y=45 under a player at y=497 reads elevation -1",
           oga::CUE(&ce) && ce.kind == 2 && ce.elevation == -1);
    }
    // Refusal: a value left in the struct is cleared on refusal (value-init + early return).
    {
        oga::CueSnapshot ce{};
        ce.elevation = 1;
        EntitySet(0, -1, 0.f, 0.f);   // no player row
        ok("cue: with no player row the elevation is cleared to level on refusal",
           !oga::CUE(&ce) && ce.elevation == 0);
    }

    // ⛔ With no player row the cue must REFUSE rather than invent a direction.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(3, 1, 400.f, 0.f);                   // an enemy, but no player-side entity
    oga::CueSnapshot cs2{};
    ok("with no player row the cue refuses instead of pointing", !oga::CUE(&cs2));

    // Outside Another Road it must also refuse.
    w8(AR_MODE, 0);
    ok("outside story mode the cue refuses", !oga::CUE(&cs2));

    // With no target selected, the cue falls back to the NEAREST ENEMY (the player's call).
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);
    EntitySet(3, 2, 2000.f, 0.f);                  // far enemy
    EntitySet(4, 2, 300.f, 0.f);                   // near enemy
    oga::CueSnapshot cs3{};
    ok("with nothing selected the cue falls back to the nearest enemy",
       oga::CUE(&cs3) && cs3.kind == 1 && cs3.dist > 299.f && cs3.dist < 301.f);

    // ⛔ AND THE FALLBACK NEEDS TWO ENEMIES AT DIFFERENT DISTANCES. With one target, "nearest"
    // and "farthest" are the same answer, so a mutation reversing the comparison survived.
    // The ring's first entry must also be that same enemy, or the default reading and the
    // fallback would point at two different fighters.
    {
        // A fresh attach leaves the ring on enemy index 0, and the kinds are ordered NEAREST
        // FIRST -- so the ring's default read and the no-selection fallback must agree. The
        // check reads the ring WITHOUT stepping it; stepping first would test the step, not
        // the default.
        clear();
        oga::CM(oga::Command::NextUnactedAlly);
        oga::CueSnapshot cs4{};
        bool have = oga::CUE(&cs4);
        ok("the ring's first enemy is the one the fallback points at",
           have && cs4.dist > 299.f && cs4.dist < 301.f);
    }

    // ⛔ THE FALLBACK'S REAL CASE: the ring is sitting on the CITY kind when every city is
    // destroyed and enemies are still on the map. CurrentTarget() then has nothing, and the
    // cue must fall back to the NEAREST ENEMY rather than going silent -- silence would read
    // as "nothing left to do" at exactly the moment the stage is still live.
    // This is the only path that reaches the fallback, and without it a mutation reversing the
    // fallback's distance comparison survived the whole suite.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);
    EntitySet(3, 2, 2000.f, 0.f);                    // far enemy
    EntitySet(4, 2, 300.f, 0.f);                     // near enemy
    CitySet(0, 0x0001, 900, 1000, 100.f, 0.f);
    CitySet(1, 0x0002, 400, 1000, 200.f, 0.f);
    clear();
    oga::CM(oga::Command::NextUnactedAlly);          // start on the nearest enemy
    // Step until the ring actually reaches the city kind. TWO enemies sit ahead of it, so a
    // single step lands on enemy 2 -- the walk has to be driven, not assumed.
    bool onCity = false;
    for (int step = 0; step < 5 && !onCity; step++) {
        clear();
        oga::CM(oga::Command::MenuNext);
        onCity = said("City");
    }
    ok("the ring reaches the city kind within the two enemies that precede it", onCity);

    // Every city is destroyed: the ids go to 0.
    CitySet(0, 0x0000, 0, 0, 0.f, 0.f);
    CitySet(1, 0x0000, 0, 0, 0.f, 0.f);
    {
        oga::CueSnapshot cs6{};
        bool have = oga::CUE(&cs6);
        ok("with the selected kind EMPTY but enemies alive, the cue falls back to the NEAREST enemy",
           have && cs6.kind == 1 && cs6.dist > 299.f && cs6.dist < 301.f);
    }
    clear();
    oga::CM(oga::Command::NextUnactedAlly);
    ok("and the spoken answer refuses the empty kind instead of guessing a city",
       said("No cities"));

    // An EMPTY KIND must be skipped, not stopped on: with one enemy, one ally and NO cities,
    // six ring steps must never land on the city kind, and every step must name a target.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);                       // the player
    EntitySet(1, 0, 250.f, 0.f);                     // one ally on the player side
    EntitySet(3, 1, 500.f, 0.f);                     // one enemy on the enemy side
    {
        bool sawEmptyCity = false, everyStepNamed = true;
        for (int step = 0; step < 6; step++) {
            clear();
            oga::CM(oga::Command::MenuNext);
            if (said("No cities")) sawEmptyCity = true;
            if (!(said("Enemy") || said("Ally") || said("City"))) everyStepNamed = false;
        }
        ok("an empty kind is SKIPPED: six ring steps never land on the empty city kind",
           !sawEmptyCity);
        ok("and every one of those steps names a real target", everyStepNamed);
    }

    // A kind with no members must say so rather than going silent in a way that reads as
    // "nothing here at all".
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);
    clear();
    oga::CM(oga::Command::NextUnactedAlly);
    ok("with no enemies at all, the ring says so", said("No enemies"));

    // ================================================================ 11. MENUS (engine menu struct S)
    // Layout: S is located at runtime by the unique (table row, menuId) word pair; +0x994 is
    // the item count, +0x998 the selected index, and item+0x2e indexes the loaded #MSG texts.
    setup();
    oga::AT(&H);
    setupMainMenu(2);
    for (int i = 0; i < 6; i++) oga::FR();          // the incremental scan finds the menu (~3 frames)
    ok("Ready() is true while a menu is on screen (no story mode needed)", oga::RD());
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("WhereAmI on the main menu names the screen, item and position",
       NSPOKEN == 1 && said("Main menu, item 3 of 7: Z Trial."));
    ok("and appends the game's own description for the row",
       said("Participate in battles with various conditions and test your limits."));

    // The navigation echo names the row the game actually moved to (the game moves the
    // cursor; the adapter reads it, it never steps anything itself).
    w32(T_S + 0x998, 3);
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("the navigation echo names the new row", NSPOKEN == 1 && said("Item 4 of 7: Network Battle."));

    clear();
    oga::CM(oga::Command::Status);
    ok("Status reads the same screen + item + description",
       NSPOKEN == 1 && said("Main menu, item 4 of 7: Network Battle.") && said("ad hoc mode"));

    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Next Enemy lists every item of the menu",
       said("Main menu, 7 items.") && said("1. Another Road") && said("7. Options"));

    // The frame watch announces on change only: first sighting, cursor moves, no repeats.
    setup();
    oga::AT(&H);
    setupMainMenu(0);
    clear();
    for (int i = 0; i < 6; i++) oga::FR();          // the incremental scan finds the menu in ~3 frames
    ok("the frame watch announces the menu on first sighting",
       NSPOKEN == 1 && said("Main menu, item 1 of 7: Another Road."));
    clear();
    for (int i = 0; i < 6; i++) oga::FR();
    ok("the same state does not speak again", NSPOKEN == 0);
    w32(T_S + 0x998, 1);
    clear();
    oga::FR();
    ok("a D-pad move speaks the new selection", NSPOKEN == 1 && said("Item 2 of 7: Arcade."));
    clear();
    oga::FR();
    ok("and it is once per change, not per frame", NSPOKEN == 0);

    // Leaving a menu resets the watch so the next entry announces again.
    w32(T_S + 0x198, 0);
    clear();
    for (int i = 0; i < 4; i++) oga::FR();
    ok("with the menu state gone the frame watch is silent", NSPOKEN == 0);
    setupMainMenu(4);
    clear();
    for (int i = 0; i < 6; i++) oga::FR();
    ok("re-entering a menu announces it again",
       NSPOKEN == 1 && said("Main menu, item 5 of 7: Training."));

    // Options: fixed labels in the live-verified display order, #MSG descriptions from RAM.
    setup();
    oga::AT(&H);
    setupOptions(4);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Options names Screen Display at 5 of 6 with the game's description",
       NSPOKEN == 1 && said("Options, item 5 of 6: Screen Display.") &&
       said("Set the display for the Health and Ki Gauges."));
    w32(T_S + 0x998, 5);
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("Options' sixth row is the Voice Select toggle", said("Item 6 of 6: Voice Select."));

    // ---- toggle-row values (Budokai Access pattern, live-verified 2026-12-24) ----
    // Options row 5 Voice Select: 0 Japanese / 1 English. The value speaks only on a
    // CHANGE, so a clamped left/right press at the end of the range stays quiet.
    setup();
    oga::AT(&H);
    setupOptions(5);
    menuToggleItem(5, 1, 1, 2);                      // default English
    clear();
    for (int i = 0; i < 6; i++) oga::FR();           // scan locates the menu and primes the latch
    ok("a toggle row with a known value stays quiet on first sighting",
       NSPOKEN == 1 && said("Options, item 6 of 6: Voice Select.") && !said("English"));
    clear();
    oga::FR();
    ok("a steady toggle value does not speak again", NSPOKEN == 0);
    w32(T_S + 0x214 + 5 * 0x78 + 0x38, 0);           // the game processed left: Japanese
    clear();
    oga::CM(oga::Command::MenuLeft);
    ok("changing Voice Select to Japanese speaks row: value",
       NSPOKEN == 1 && said("Voice Select: Japanese."));
    clear();
    oga::CM(oga::Command::MenuLeft);                 // clamped: still 0
    ok("a clamped left/right press does not repeat the same value", NSPOKEN == 0);
    w32(T_S + 0x214 + 5 * 0x78 + 0x38, 1);
    clear();
    oga::CM(oga::Command::MenuRight);
    ok("changing Voice Select back to English speaks row: value",
       NSPOKEN == 1 && said("Voice Select: English."));

    // Command-before-frame ordering: the command sees the OLD value (same as latched),
    // then the frame watch sees the game's new value and speaks it exactly once.
    clear();
    oga::CM(oga::Command::MenuLeft);                 // memory still 1: no speech
    ok("a left press read before the game updates stays silent", NSPOKEN == 0);
    w32(T_S + 0x214 + 5 * 0x78 + 0x38, 0);
    clear();
    oga::FR();
    ok("the frame watch speaks the changed toggle value once",
       NSPOKEN == 1 && said("Voice Select: Japanese."));
    clear();
    oga::FR();
    ok("and the frame watch does not repeat it", NSPOKEN == 0);

    // Screen Display menuId 18: row 0 Gauge Display 0 OFF / 1 ON; row 1 Display
    // Priority 0 Front / 1 Behind. Row 2 Camera Angle is a plain row (no value).
    setup();
    oga::AT(&H);
    menuClearState();
    menuMsgContainer(3);
    menuMsg(0, "MSG_MN_OPT_SL_6", "Enable/disable the gauge display during battle.");
    menuMsg(1, "MSG_MN_OPT_SL_7", "Set whether the gauge is in front or behind");
    menuMsg(2, "MSG_MN_OPT_SL_5", "You can change the camera view.");
    menuSet(18, 3, 0);
    menuItemText(0, 0); menuItemText(1, 1); menuItemText(2, 2);
    menuToggleItem(0, 1, 1, 2);                      // ON
    menuToggleItem(1, 1, 0, 2);                      // Front
    clear();
    for (int i = 0; i < 6; i++) oga::FR();
    clear();
    w32(T_S + 0x214 + 0 * 0x78 + 0x38, 0);
    oga::CM(oga::Command::MenuLeft);
    ok("Gauge Display: Off speaks when its value changes",
       NSPOKEN == 1 && said("Gauge Display: Off."));
    w32(T_S + 0x998, 1);                             // move to Display Priority
    clear();
    oga::FR();
    ok("moving to Display Priority speaks the row, not the value",
       NSPOKEN == 1 && said("Item 2 of 3: Set whether the gauge is in front or behind."));
    w32(T_S + 0x214 + 1 * 0x78 + 0x38, 1);
    clear();
    oga::CM(oga::Command::MenuRight);
    ok("Display Priority: Behind speaks when its value changes",
       NSPOKEN == 1 && said("Display Priority: Behind."));
    w32(T_S + 0x214 + 1 * 0x78 + 0x38, 0);
    clear();
    oga::FR();
    ok("Display Priority back to Front speaks",
       NSPOKEN == 1 && said("Display Priority: Front."));

    // Connection Style menuId 20 row 0 Accept Battle: 0 ON / 1 OFF.
    setup();
    oga::AT(&H);
    menuClearState();
    menuMsgContainer(1);
    menuMsg(0, "MSG_MN_OPT_SL_9", "Select whether games can be interrupted by challengers.");
    menuSet(20, 6, 0);
    menuItemText(0, 0);
    menuToggleItem(0, 1, 0, 2);                      // ON
    clear();
    for (int i = 0; i < 6; i++) oga::FR();
    clear();
    w32(T_S + 0x214 + 0 * 0x78 + 0x38, 1);
    oga::CM(oga::Command::MenuRight);
    ok("Accept Battle: Off speaks when its value changes",
       NSPOKEN == 1 && said("Accept Battle: Off."));
    w32(T_S + 0x214 + 0 * 0x78 + 0x38, 0);
    clear();
    oga::FR();
    ok("Accept Battle back to On speaks",
       NSPOKEN == 1 && said("Accept Battle: On."));

    // Refusals: a malformed widget (count 3, index 2) or an unknown toggle row falls back
    // to the row-only line and never invents a value.
    setup();
    oga::AT(&H);
    setupOptions(5);
    menuToggleItem(5, 1, 1, 3);                      // count 3 is not a known toggle shape
    clear();
    oga::CM(oga::Command::MenuLeft);
    ok("a toggle row with an unexpected value count speaks only the row",
       NSPOKEN == 1 && said("Item 6 of 6: Voice Select.") && !said("English"));
    menuToggleItem(5, 1, 2, 2);                      // index out of range
    clear();
    oga::CM(oga::Command::MenuLeft);
    ok("an out-of-range toggle index speaks only the row",
       NSPOKEN == 1 && said("Item 6 of 6: Voice Select.") && !said("Japanese"));
    setup();
    oga::AT(&H);
    menuClearState();
    menuMsgContainer(1);
    menuMsg(0, "MSG_X_ROW", "Some other toggle.");
    menuSet(18, 3, 2);                               // row 2 has no toggle table entry
    menuItemText(2, 0);
    menuToggleItem(2, 1, 0, 2);
    clear();
    oga::CM(oga::Command::MenuLeft);
    ok("an unmapped toggle row speaks the row without guessing a value",
       NSPOKEN == 1 && said("Item 3 of 3: Some other toggle.") && !said("Off"));

    // A screen the reader has NOT verified: no invented screen name, the game's own text
    // for the item, and a positional fallback when the id has no text.
    setup();
    oga::AT(&H);
    menuClearState();
    menuMsgContainer(2);
    menuMsg(0, "MSG_X_0", "Buy materials for creating Profile Cards.");
    menuSet(17, 2, 0);
    menuItemText(0, 0);
    menuItemText(1, 1);                              // id 1 has no message in this container
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("an unverified menuId speaks as Menu N, never a guessed name",
       NSPOKEN == 1 && said("Menu 17, item 1 of 2: Buy materials for creating Profile Cards.") &&
       said("1 of 2"));
    w32(T_S + 0x998, 1);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("an item whose text id has no message falls back to Item N",
       NSPOKEN == 1 && said("Menu 17, item 2 of 2: Item 2."));

    // Zero-item screens: named once, no items, no invention.
    setup();
    oga::AT(&H);
    menuClearState();
    menuSet(4, 0, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a zero-item screen (Network Battle) speaks its name only",
       NSPOKEN == 1 && said("Network Battle."));

    // Profile Card's child screens (menuId 9..13): custom screens with count 0. The
    // reader names them with the game's own Profile Card description of the opening row.
    setup();
    oga::AT(&H);
    menuClearState();
    menuSet(9, 0, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Profile Card's shop screen (menuId 9) is named with the game's own text",
       NSPOKEN == 1 && said("Buy materials for creating Profile Cards."));
    setup();
    oga::AT(&H);
    menuClearState();
    menuSet(11, 0, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("the battle-records screen (menuId 11) speaks its Battle Data readout",
       NSPOKEN == 1 && said("Battle Data. Game Info. Play time 0:00:00. Success ratio unavailable. Power level 0. Max power level 0. No current title."));

    // Refusals: a state struct that fails validation is NOT a menu.
    setup();
    oga::AT(&H);
    setupMainMenu(2);
    w32(T_S + 0x198, 0);                             // holder pair missing
    ok("a struct without the holder pair is not a menu", !oga::RD());
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("and the command refuses instead of reading it",
       NSPOKEN == 1 && said("Not in story mode."));

    setup();
    oga::AT(&H);
    setupMainMenu(2);
    w32(T_S + 0x994, 33);                            // past the 16-slot item array's safe bound
    clear();
    oga::CM(oga::Command::WhereAmI);                 // full scan finds the struct, the gate rejects it
    ok("an implausible item count fails the gate",
       NSPOKEN == 1 && said("Not in story mode."));
    setup();
    oga::AT(&H);
    setupMainMenu(2);
    w32(T_S + 0x994, 16);
    for (int i = 0; i < 6; i++) oga::FR();
    ok("the 16-slot engine maximum is still accepted", oga::RD());

    setup();
    oga::AT(&H);
    setupMainMenu(2);
    w32(T_S + 0x070, 3);                             // menuId copy disagrees with the holder
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a menuId copy that disagrees with the holder fails the gate",
       NSPOKEN == 1 && said("Not in story mode."));

    setup();
    oga::AT(&H);
    menuSet(24, 1, 0);                               // row 24 is past the 23 real rows
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a holder pointing at a nonexistent table row fails the gate",
       NSPOKEN == 1 && said("Not in story mode."));

    // A live field WINS over any menu state left in memory.
    setup();
    oga::AT(&H);
    setupMainMenu(2);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    CitySet(0, 0x0001, 900, 1000, 0.f, 0.f);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("with a live field the field answers, not the menu reader",
       said("One city left, 90 percent.") && !said("Main menu"));

    // =========================================================== 12. CHARACTER SELECT
    setup();
    oga::AT(&H);
    rosterSet();
    charSelSet(5, 0);                                // Krillin, display position 8
    for (int i = 0; i < 6; i++) oga::FR();          // the anchor is found by the same scan pass
    ok("Ready() is true on character select", oga::RD());
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("character select names the character and its display position",
       NSPOKEN == 1 && said("Select Characters, item 8 of 16: Krillin."));
    charSelSet(24, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("the Random slot (id 24) is spoken as Random",
       NSPOKEN == 1 && said("Select Characters: Random."));
    charSelSet(-1, 0);
    clear();
    oga::CM(oga::Command::Status);
    ok("and the -1 sentinel is Random too", said("Select Characters: Random."));

    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("character select can list the 16 selectable characters",
       said("16 characters.") && said("Goku.") && said("Future Trunks.") && said("Broly."));

    // ⛔ THE STALE ANCHOR GATE. On Game Settings (and the training pause menu) the same anchor
    // is still in RAM with a stale id; the phase word at cursor-0x20 is 3 there, 0/1 on the
    // real screen. Without the phase gate the reader would name a character over a different
    // screen, which is exactly the plausible lie this reader must not tell.
    charSelSet(5, 3);
    ok("a lingering anchor on another screen (phase 3) is NOT character select", !oga::RD());
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("and the command refuses rather than naming a stale character",
       NSPOKEN == 1 && said("Not in story mode."));
    clear();
    for (int i = 0; i < 6; i++) oga::FR();
    ok("the frame watch is silent on that stale anchor", NSPOKEN == 0);

    // A text copy of the anchor (garbage tail words) must never be taken for the cursor.
    setup();
    oga::AT(&H);
    rosterSet();
    w32(0x08930000u, 0x59414C50u); w32(0x08930004u, 0x00005245u); w32(0x08930008u, 0x004D4F43u);
    w32(0x08930010u, 5); w32(0x08930014u, 12345u); w32(0x08930018u, 999u);
    ok("a text copy of the anchor with a garbage tail is ignored", !oga::RD());

    // Frame watch on the real screen: first sighting, cursor moves, no repeats.
    setup();
    oga::AT(&H);
    rosterSet();
    charSelSet(0, 0);
    clear();
    for (int i = 0; i < 6; i++) oga::FR();
    ok("the frame watch announces the character on first sighting",
       NSPOKEN == 1 && said("Select Characters, item 1 of 16: Goku."));
    clear();
    oga::FR();
    ok("and does not repeat it", NSPOKEN == 0);
    charSelSet(1, 0);
    clear();
    oga::FR();
    ok("a cursor move speaks the new character",
       NSPOKEN == 1 && said("Item 2 of 16: Teen Gohan."));

    // =========================================== 13. PARTNER SELECT / TEAM EDIT PHASES
    // Phase 0 = player, 1 = partner (word = partner<<16 | player), 2 = Team Edit,
    // 3 = Game Settings (refused). ⛔ On Team Edit the anchor is VALID with phase 2; before
    // the phase split this screen was called "Select Characters" (a plausible lie).
    setup();
    oga::AT(&H);
    rosterSet();
    charSelPartner(2, 1);                            // player Gohan, partner Teen Gohan
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("partner select names the partner and the player",
       NSPOKEN == 1 && said("Select Characters, partner: Teen Gohan. Player: Gohan."));
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("partner echo names the partner", NSPOKEN == 1 && said("Partner: Teen Gohan."));
    charSelPartner(2, 8);                            // partner id 8 = Android #18 in the fixture
    clear();
    oga::FR();
    ok("a partner cursor move speaks the new partner",
       NSPOKEN == 1 && said("Partner: Android #18."));

    setup();
    oga::AT(&H);
    rosterSet();
    charSelSet(23, 2);                               // Team Edit: Future Trunks
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Team Edit (phase 2) is spoken as Team Edit with the character name",
       NSPOKEN == 1 && said("Team Edit. Future Trunks.") && !said("Select Characters"));
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("Team Edit echo names the character", NSPOKEN == 1 && said("Future Trunks."));

    setup();
    oga::AT(&H);
    rosterSet();
    charSelSet(5, 2);
    for (int i = 0; i < 6; i++) oga::FR();
    ok("the frame watch announces Team Edit too",
       NSPOKEN == 1 && said("Team Edit. Krillin."));

    // A phase-1 word with an implausible half (player 0xFFFF) is refused.
    setup();
    oga::AT(&H);
    rosterSet();
    charSelSet(0, 1);
    w32(T_CS + 0x10, 0x0002FFFFu);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a partner word with an implausible player half is refused",
       NSPOKEN == 1 && said("Not in story mode."));

    // ===================================================== 14. STAGE SELECT (chapter map)
    setup();
    oga::AT(&H);
    stageFixture();
    ok("Ready() is true on Stage Select", oga::RD());
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Stage Select speaks chapter, node, START label and links",
       NSPOKEN == 1 && said("Stage Select, chapter 1, node 1 of 5: Start. Links: 2."));
    w8(T_AR_NODE, 1);
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("a locked battle node reads Boss (the word the map draws) and Locked",
       NSPOKEN == 1 && said("Node 2 of 5: Boss. Locked. Links: 1, 3, 4."));

    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Next Enemy lists every node with its name, state and links",
       said("Chapter 1, 5 nodes.") && said("Node 1: Start. Links to 2.")
       && said("Node 2: Boss. Locked. Links to 1, 3, 4."));

    // Availability / cleared state: node 0 cleared (0x03), node 1 available (0x01).
    setup();
    oga::AT(&H);
    stageFixture();
    rosterSet();
    stageSetNodeState(0, 0x03);
    stageSetNodeState(1, 0x01);
    w8(T_AR_NODE, 1);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("an available battle node names its portrait character (Dabura) and says Available",
       NSPOKEN == 1 && said("Stage Select, chapter 1, node 2 of 5: Dabura. Available. Links: 1, 3, 4."));
    w8(T_AR_NODE, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a cleared START node says Cleared",
       NSPOKEN == 1 && said("Stage Select, chapter 1, node 1 of 5: Start. Cleared. Links: 2."));
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("the node list carries the per-node state too",
       said("Node 1: Start. Cleared. Links to 2.")
       && said("Node 2: Dabura. Available. Links to 1, 3, 4."));
    // A locked node must NOT leak the hidden character name even when the roster is loaded.
    w8(T_AR_NODE, 1);
    stageSetNodeState(1, 0x00);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a locked battle node never names the hidden opponent",
       NSPOKEN == 1 && said("Stage Select, chapter 1, node 2 of 5: Boss. Locked. Links: 1, 3, 4.") && !said("Dabura"));
    // Special marker labels: node 2 = NEXT CHAPTER, node 4 = END (record flags bit2).
    w8(T_AR_NODE, 2);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("the NEXT CHAPTER marker node is named",
       NSPOKEN == 1 && said("Stage Select, chapter 1, node 3 of 5: Next chapter. Locked. Links: 2."));
    w8(T_AR_NODE, 4);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("the END marker node is named",
       NSPOKEN == 1 && said("Stage Select, chapter 1, node 5 of 5: End. Locked. Links: 4."));
    // An unrecognised chapter-count byte means the progress table is not trusted: no
    // Available/Cleared/Marker claim is made, and a normal node falls back to Boss.
    setup();
    oga::AT(&H);
    stageFixture();
    rosterSet();
    stageSetNodeState(1, 0x01);
    w8(T_AR_CHAPTER_COUNT, 0);
    w8(T_AR_NODE, 1);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("an invalid chapter-count byte degrades to node+links without state claims",
       NSPOKEN == 1 && said("Stage Select, chapter 1, node 2 of 5: Boss. Links: 1, 3, 4.")
       && !said("Available"));

    // Frame watch: first sighting, cursor move, no repeats.
    setup();
    oga::AT(&H);
    stageFixture();
    clear();
    oga::FR();
    ok("the frame watch announces Stage Select on first sighting",
       NSPOKEN == 1 && said("Stage Select, chapter 1, node 1 of 5: Start. Links: 2."));
    clear();
    oga::FR();
    ok("and does not repeat it", NSPOKEN == 0);
    w8(T_AR_NODE, 1);
    clear();
    oga::FR();
    ok("a node move speaks the new node",
       NSPOKEN == 1 && said("Node 2 of 5: Boss. Locked. Links: 1, 3, 4."));

    // Refusals: map-module pointers zero (cutscene / other screens), node out of range,
    // record pointer garbage, story mode off, field live.
    setup();
    oga::AT(&H);
    stageFixture();
    w32(T_AR_MAP_PTR_A, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("map pointer A being zero refuses Stage Select (cutscene / other screens)",
       NSPOKEN == 1 && said("Not in story mode."));
    ok("and Ready() is false then", !oga::RD());

    setup();
    oga::AT(&H);
    stageFixture();
    w32(T_AR_MAP_PTR_B, 0);
    ok("map pointer B is the second independent gate", !oga::RD());

    setup();
    oga::AT(&H);
    stageFixture();
    w8(T_AR_NODE, 5);                                // node index == count
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a node index past the chapter's node count is refused",
       NSPOKEN == 1 && said("Not in story mode."));

    setup();
    oga::AT(&H);
    stageFixture();
    w32(T_AR_RECORD_PTR, 0xFFFFFFFFu);               // not a RAM pointer
    ok("a record pointer outside RAM is refused", !oga::RD());

    setup();
    oga::AT(&H);
    stageFixture();
    w8(0x089B51D4u, 0);                              // AR_MODE off
    ok("Stage Select needs story mode", !oga::RD());

    setup();
    oga::AT(&H);
    stageFixture();
    w32(0x089B03E4u, 0x09AF1760u);                   // field live wins
    CitySet(0, 0x0001, 900, 1000, 0.f, 0.f);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("with a live field the field answers, not Stage Select",
       said("One city left, 90 percent.") && !said("Stage Select"));


    // ===================================================== 15. PAUSE MENUS
    // Training pause: live static struct, task-name signature, row page and values.
    setup();
    oga::AT(&H);
    pauseFixture(false, 0);
    ok("Ready() is true on the training pause menu", oga::RD());
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("training pause names row 1 of 13 (Continue)",
       NSPOKEN == 1 && said("Pause, row 1 of 13: Continue."));
    w16(T_PAUSE + 0x10, 1);
    w16(T_PAUSE + 0x20, 4);                          // COM Action = Match
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("COM Action speaks its live value (Match)",
       NSPOKEN == 1 && said("Pause, row 2 of 13: COM Action. Match."));
    w16(T_PAUSE + 0x10, 2);
    w16(T_PAUSE + 0x22, 1);                          // COM Level = Weak
    clear();
    oga::CM(oga::Command::Status);
    ok("COM Level speaks Weak from its own value slot",
       NSPOKEN == 1 && said("Pause, row 3 of 13: COM Level. Weak."));
    w16(T_PAUSE + 0x10, 3);
    w16(T_PAUSE + 0x24, 2);                          // Def. Ki Blast Wv = Deflect-Back
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Def. Ki Blast Wv speaks Deflect-Back",
       NSPOKEN == 1 && said("Pause, row 4 of 13: Def. Ki Blast Wv. Deflect-Back."));
    w16(T_PAUSE + 0x10, 4);
    w16(T_PAUSE + 0x26, 1);                          // Counterattack = On
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Counterattack speaks On",
       NSPOKEN == 1 && said("Pause, row 5 of 13: Counterattack. On."));
    w16(T_PAUSE + 0x10, 5);
    w16(T_PAUSE + 0x28, 1);                          // Break-fall = On
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Break-fall reads its own slot (On)",
       NSPOKEN == 1 && said("Pause, row 6 of 13: Break-fall. On."));
    w16(T_PAUSE + 0x10, 6);
    w32(T_PAUSE_DISPLAY, 3);                         // Display = No Display
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Display reads its separate index word (No Display)",
       NSPOKEN == 1 && said("Pause, row 7 of 13: Display. No Display."));
    w16(T_PAUSE + 0x10, 12);                         // Main Menu, no value row
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Main Menu is row 13 of 13 with no value appended",
       NSPOKEN == 1 && said("Pause, row 13 of 13: Main Menu."));

    // Battle pause: same widget, different row page (5 rows, no values).
    setup();
    oga::AT(&H);
    pauseFixture(true, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("battle pause names row 1 of 5 (Continue Battle)",
       NSPOKEN == 1 && said("Pause, row 1 of 5: Continue Battle."));
    w16(T_PAUSE + 0x10, 4);
    w16(T_PAUSE + 0x20, 4);                          // must NOT be spoken in mode 1
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("battle pause names Main Menu and speaks no training value",
       NSPOKEN == 1 && said("Pause, row 5 of 5: Main Menu.") && !said("Match") && !said("Guard"));

    // A row label id that is not in the verified map: honest positional fallback.
    setup();
    oga::AT(&H);
    pauseFixture(false, 0);
    w16(T_PAUSE + 0x10, 1);                          // COM Action row (has a value)
    w32(T_PAUSE_ROWS + 12, 99);                      // its label id is unmapped
    w16(T_PAUSE + 0x20, 2);                          // Guard 2 is still readable
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("unknown row label speaks row N of M and still speaks a readable value",
       NSPOKEN == 1 && said("Pause, row 2 of 13. Guard 2."));

    // Frame watch: first sighting, cursor move, no repeat.
    setup();
    oga::AT(&H);
    pauseFixture(false, 0);
    clear();
    oga::FR();
    ok("the frame watch announces the pause menu on first sighting",
       NSPOKEN == 1 && said("Pause, row 1 of 13: Continue."));
    clear();
    oga::FR();
    ok("the same pause state does not repeat", NSPOKEN == 0);
    w16(T_PAUSE + 0x10, 1);
    clear();
    oga::FR();
    ok("a cursor move speaks the new pause row and value",
       NSPOKEN == 1 && said("Row 2 of 13: COM Action. Do Nothing."));
    clear();
    oga::FR();
    ok("and it is once per change, not per frame", NSPOKEN == 0);

    // Field pause: separate AR field struct, gate on state 4 + dimensions.
    setup();
    oga::AT(&H);
    fieldPauseFixture(0, 4);
    ok("Ready() is true on Another Road's field pause", oga::RD());
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("field pause names row 1 of 3 (Resume Game)",
       NSPOKEN == 1 && said("Field pause, row 1 of 3: Resume Game."));
    w32(T_FPAUSE + 0x00, 2);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("field pause names Return to Stage Select at row 3",
       NSPOKEN == 1 && said("Field pause, row 3 of 3: Return to Stage Select."));
    // Frame watch while the FIELD IS LIVE (the pause watch runs before the field logic).
    setup();
    oga::AT(&H);
    fieldPauseFixture(1, 4);
    clear();
    oga::FR();
    ok("the frame watch announces the field pause while field mode is live",
       NSPOKEN == 1 && said("Field pause, row 2 of 3: Set Boosters."));
    clear();
    oga::FR();
    ok("the same field pause state does not repeat", NSPOKEN == 0);
    w32(T_FPAUSE + 0x00, 2);
    clear();
    oga::FR();
    ok("a field pause cursor move speaks the new row",
       NSPOKEN == 1 && said("Row 3 of 3: Return to Stage Select."));

    // State 7 is the 2-row confirmation prompt; labels not verified on screen -> positional.
    setup();
    oga::AT(&H);
    fieldPauseFixture(0, 7);
    w32(T_FPAUSE + 0x04, 1);                         // confirm cursor on row 2
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("the field pause confirm prompt speaks Confirm row 2 of 2 without inventing labels",
       NSPOKEN == 1 && said("Confirm, row 2 of 2."));

    // Refusals: every gate must fail closed.
    setup();
    oga::AT(&H);
    pauseFixture(false, 0);
    w32(T_PAUSE_ACTIVE, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("pause active flag clear -> refused (Not in story mode)",
       NSPOKEN == 1 && said("Not in story mode.") && !said("Pause"));
    ok("and Ready() is false with the active flag clear", !oga::RD());

    setup();
    oga::AT(&H);
    pauseFixture(false, 0);
    w8(T_PAUSE_TASK_MAIN, 'X');
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a task-name signature mismatch refuses the pause struct",
       NSPOKEN == 1 && said("Not in story mode.") && !said("Pause"));

    setup();
    oga::AT(&H);
    pauseFixture(false, 0);
    w16(T_PAUSE + 0x0E, 2);                          // transition phase, not fully open
    ok("a pause transition phase is refused", !oga::RD());

    setup();
    oga::AT(&H);
    pauseFixture(false, 0);
    w32(T_PAUSE_PAGE + 8, 33);                       // impossible row count
    ok("an implausible pause row count is refused", !oga::RD());

    setup();
    oga::AT(&H);
    pauseFixture(false, 0);
    w16(T_PAUSE + 0x10, 13);                         // cursor == count
    ok("a pause cursor past the row count is refused", !oga::RD());

    setup();
    oga::AT(&H);
    fieldPauseFixture(0, 5);                         // opening transition of field pause
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("field pause in a transition state is refused and the field answers instead",
       !said("Field pause") && said("No cities yet"));

    setup();
    oga::AT(&H);
    fieldPauseFixture(0, 4);
    w32(T_FPAUSE + 0x08, 0);                         // dimensions incomplete
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("field pause needs its fully-open panel dimensions (falls back to the field)",
       !said("Field pause") && said("No cities yet"));

    setup();
    oga::AT(&H);
    fieldPauseFixture(0, 7);
    w32(T_FPAUSE + 0x04, 2);                         // confirm cursor out of range
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("field pause confirm cursor out of range is refused",
       !said("Confirm") && said("No cities yet"));


    // ---------------------------------------------------------------- Team Edit boosters
    setup();
    oga::AT(&H);
    rosterSet();
    charSelSet(23, 2);                         // Team Edit, Future Trunks, row 0
    boosterDefsFixture();
    w32(T_TE_MASK, 0x27);                      // locked bits 0,1,2,5 (screen's 4 padlocks)
    for (int s = 0; s < 9; s++) w16(T_TE_SAVED + 23 * 0x12 + s * 2, 0x8000);
    w16(T_TE_SAVED + 23 * 0x12 + 4 * 2, 0);    // slot 4 (row1 col1) = Health +1
    w16(T_TE_SAVED + 23 * 0x12 + 3 * 2, 1);    // slot 3 (row1 col0) = Rush +1
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Team Edit speaks the character and the highlighted row",
       NSPOKEN == 1 && said("Team Edit. Future Trunks. Row 1 of 2: Future Trunks."));
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("Team Edit echo names the highlighted row", NSPOKEN == 1 && said("Row 1 of 2: Future Trunks."));
    w8(T_TE_ROW, 0);                           // row 1 = OK
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Team Edit row 2 is OK", NSPOKEN == 1 && said("Team Edit. Future Trunks. Row 2 of 2: OK."));
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Team Edit lists the nine slots with their booster words",
       said("5 of 9 slots unlocked, 2 boosters set.") &&
       said("Row 1 column 1: locked.") &&
       said("Row 1 column 2: locked.") &&
       said("Row 2 column 1: Rush up, 1 point.") &&
       said("Row 2 column 2: Health up, 1 point.") &&
       said("Row 3 column 3: empty."));
    // mask unreadable: no locked/empty claim, boosters still read
    w32(T_TE_MASK, 0xFFFF);
    w8(T_TE_ROW, 1);
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("an invalid lock mask says Lock state unknown and still names a set booster",
       said("Lock state unknown, 2 boosters set.") && said("Row 2 column 2: Health up, 1 point.")
       && !said("locked") && !said("empty"));
    // ⛔ the stale anchor: phase 2 with the Team Edit module gone must be refused.
    w8(T_TE_LIVE, 0);
    w32(T_TE_MASK, 0x27);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("stale phase-2 anchor with the Team Edit module gone is refused",
       NSPOKEN == 1 && said("Not in story mode.") && !said("Team Edit"));
    ok("and Ready() is false for the stale phase-2 anchor", !oga::RD());
    // Album flag set while the anchor still says phase 2: also not Team Edit
    charSelSet(23, 2);
    w8(T_ALBUM_LIVE, 1);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("phase 2 with the Booster Album flag set is not Team Edit",
       !said("Team Edit. Future Trunks.") && said("Booster"));

    // ---------------------------------------------------------------- Customize grid
    setup();
    oga::AT(&H);
    rosterSet();
    charSelSet(23, 2);
    w8(T_TE_CUST, 1);
    boosterDefsFixture();
    w32(T_TE_MASK, 0x27);
    for (int i = 0; i < 9; i++) w32(T_CUST_SLOTS + i * 0x4c, 0xFFFFFFFFu);  // empty = -1
    w32(T_CUST_CC, 1); w32(T_CUST_CR, 1);      // center: mem index col*3+row = 4
    w32(T_CUST_SLOTS + 4 * 0x4c, 0);           // id 0 = Health up 1 point
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Customize names the cursor slot and its booster",
       NSPOKEN == 1 && said("Customize. Row 2, column 2: Health up, 1 point."));
    w32(T_CUST_CC, 0); w32(T_CUST_CR, 0);      // top-left: lock mask bit 0 set
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Customize says locked for a padlocked slot",
       NSPOKEN == 1 && said("Customize. Row 1, column 1: locked."));
    w32(T_CUST_CC, 0); w32(T_CUST_CR, 2);      // bottom-left: open, no booster
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Customize says empty for an open slot with no booster",
       NSPOKEN == 1 && said("Customize. Row 3, column 1: empty."));
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Customize lists all nine slots row by row",
       said("Customize, 9 slots.") && said("Row 1, column 1: locked.")
       && said("Row 2, column 2: Health up, 1 point.") && said("Row 3, column 1: empty."));
    // frame watch on a cursor move
    w32(T_CUST_CC, 1); w32(T_CUST_CR, 2);      // row 3 col 2: mem 1*3+2 = 5 (no booster)
    clear();
    oga::FR();
    ok("Customize frame watch announces the first sighting",
       NSPOKEN == 1 && (said("Customize. Row 3, column 2: empty.") || said("Row 3, column 2: empty.")));
    w32(T_CUST_CC, 1); w32(T_CUST_CR, 1);
    clear();
    oga::FR();
    ok("Customize frame watch speaks a cursor move", NSPOKEN == 1 && said("Row 2, column 2: Health up, 1 point."));
    clear();
    oga::FR();
    ok("and the same cursor does not repeat", NSPOKEN == 0);
    // out-of-range cursor refuses
    w32(T_CUST_CC, 5);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a Customize cursor out of range refuses", NSPOKEN == 1 && said("Customize. Not tracked yet."));

    // ---------------------------------------------------------------- Booster Album
    setup();
    oga::AT(&H);
    rosterSet();
    charSelSet(23, 2);
    w8(T_TE_CUST, 1);
    w8(T_ALBUM_LIVE, 1);
    boosterDefsFixture();
    w16(T_ALBUM_CAT, 0);
    w16(T_ALBUM_BLOCKS + 0x200, 3);            // count
    w16(T_ALBUM_BLOCKS + 0x202, 1);            // cursor -> id 1 = NO.2 Rush
    w16(T_ALBUM_BLOCKS + 0 * 2, 0);
    w16(T_ALBUM_BLOCKS + 1 * 2, 1);
    w16(T_ALBUM_BLOCKS + 2 * 2, 2);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Booster Album speaks category, position, number and effect",
       NSPOKEN == 1 && said("Booster Album. Normal Booster, item 2 of 3: NO.2, Rush up, 1 point."));
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("Booster Album echo is item + number + effect",
       NSPOKEN == 1 && said("Item 2 of 3: NO.2, Rush up, 1 point."));
    w16(T_ALBUM_BLOCKS + 0x202, 2);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Booster Album names a Power Up booster from the table",
       NSPOKEN == 1 && said("NO.3, Power Up Booster, 25 points."));
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Booster Album lists its owned boosters",
       said("Normal Booster, 3 boosters.") && said("NO.1: Health up, 1 point.")
       && said("NO.2: Rush up, 1 point.") && said("NO.3: Power Up Booster, 25 points."));
    // definition table unreadable -> the album's own NO.N label, never a guessed effect
    w32(T_DEFS_PTR, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Booster Album falls back to the NO.N label when the table is unreadable",
       NSPOKEN == 1 && said("NO.3, Booster 3.") && !said("Ultimate") && !said("Power Up"));
    boosterDefsFixture();
    // Booster Shop tab is an explicit scoped refusal
    w16(T_ALBUM_CAT, 3);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("the Booster Shop tab is a scoped refusal",
       NSPOKEN == 1 && said("Booster Album. Booster Shop. Not tracked yet."));
    // The album's category-3 shop state (live-verified): 2 rows, first is NO.1 (100 zenie),
    // second is the 999 Unlock slot row (fixed 5000 zenie).
    w8(T_BSHOP + 0, 0);
    w32(T_BSHOP + 0x61C, 0);
    w32(T_BSHOP + 0x620, 500);
    w32(T_BSHOP + 4 + 0x200, 2);
    w16(T_BSHOP + 4 + 0x204, 0);
    w16(T_BSHOP + 4 + 0, 0);
    w16(T_BSHOP + 4 + 2, 999);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Booster Shop speaks item, price and money",
       NSPOKEN == 1 && said("Booster Album. Booster Shop. Category 1 of 3, item 1 of 2: NO.1, Health up, 1 point, 100 zenie. You have 500 zenie."));
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("Booster Shop echo is the item and price",
       NSPOKEN == 1 && said("Booster Shop. Category 1 of 3, item 1 of 2: NO.1, Health up, 1 point, 100 zenie."));
    w16(T_BSHOP + 4 + 0x204, 1);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Booster Shop unlock row is spoken with its fixed price",
       NSPOKEN == 1 && said("Booster Album. Booster Shop. Category 1 of 3, item 2 of 2: Unlock slot, 5000 zenie. You have 500 zenie."));
    w32(T_BSHOP + 0x61C, 1);
    w32(T_BSHOP + 4 + 0x208 + 0x200, 1);
    w16(T_BSHOP + 4 + 0x208 + 0x204, 0);
    w16(T_BSHOP + 4 + 0x208, 999);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Booster Shop reads its tab and the unlock row of an empty category",
       NSPOKEN == 1 && said("Booster Album. Booster Shop. Category 2 of 3, item 1 of 1: Unlock slot, 5000 zenie. You have 500 zenie."));
    w32(T_BSHOP + 0x61C, 0);
    w16(T_BSHOP + 4 + 0x204, 0);
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Booster Shop lists items with prices and the unlock row",
       said("Booster Shop, category 1 of 3, 2 rows. You have 500 zenie.") && said("NO.1: Health up, 1 point, 100 zenie.")
       && said("Unlock slot: 5000 zenie."));
    // frame watch on first sighting + cursor move: leave the album first, as the game
    // does, so the latch resets and the entry is a fresh sighting.
    w8(T_ALBUM_LIVE, 0);
    clear();
    oga::FR();
    w8(T_ALBUM_LIVE, 1);
    w16(T_ALBUM_CAT, 0);
    w16(T_ALBUM_BLOCKS + 0x202, 0);
    clear();
    oga::FR();
    ok("Booster Album frame watch announces the album on first sighting",
       NSPOKEN == 1 && said("Booster Album. Normal Booster, item 1 of 3: NO.1, Health up, 1 point."));
    w16(T_ALBUM_BLOCKS + 0x202, 1);
    clear();
    oga::FR();
    ok("and a cursor move speaks the new booster",
       NSPOKEN == 1 && said("Item 2 of 3: NO.2, Rush up, 1 point."));
    clear();
    oga::FR();
    ok("and the same album cursor does not repeat", NSPOKEN == 0);

    // ---------------------------------------------------------------- Profile Card editor (menuId 10)
    setup();
    oga::AT(&H);
    menuClearState();
    menuSet(10, 0, 0);
    w32(T_EDIT_VAR, T_EDIT_MODULE);
    w32(T_EDIT_MODULE + 4, 1);
    w8(T_EDIT_TAB, 0); w8(T_EDIT_OPT, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Profile Card editor speaks the selected icon tab and option",
       NSPOKEN == 1 && said("Profile Card editor. Stamps, row 1 of 3: Arrange Stamp."));
    w8(T_EDIT_TAB, 1); w8(T_EDIT_OPT, 1);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Profile Card editor reads a second tab's option",
       NSPOKEN == 1 && said("Profile Card editor. Card Layout, row 2 of 2: Background Color."));
    w8(T_EDIT_TAB, 4);
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("Profile Card editor Exit tab speaks its position",
       NSPOKEN == 1 && said("Tab 5 of 5: Exit."));
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Profile Card editor lists every tab and option",
       said("Profile Card editor, 5 tabs.") && said("Tab 1 of 5: Stamps.")
       && said("Row 3 of 3: Edit Stamp.") && said("Tab 3 of 5: Comments.")
       && said("Row 2 of 3: Arrange Title.") && said("Tab 4 of 5: Save/Load.")
       && said("Row 3 of 3: Initialize."));
    // Change Sheet sub-screen (stage 5)
    w32(T_EDIT_MODULE + 4, 5);
    w32(T_EDIT_SHEET_PTR, T_EDIT_SHEET);
    w32(T_EDIT_SHEET + 0, 1);
    w32(T_EDIT_SHEET + 0x808, 3);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Profile Card editor Change Sheet speaks the selected sheet",
       NSPOKEN == 1 && said("Profile Card editor. Change Sheet. Sheet 2 of 3."));
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("Change Sheet echo names the sheet",
       NSPOKEN == 1 && said("Change Sheet. Sheet 2 of 3."));
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Change Sheet lists its sheets and marks the selected one",
       said("Change Sheet, 3 sheets.") && said("Sheet 2, selected."));
    // Background Color sub-screen (stage 6)
    w32(T_EDIT_MODULE + 4, 6);
    w32(T_EDIT_COLOR + 0, 1);
    w32(T_EDIT_COLOR + 4, 128);
    w32(T_EDIT_COLOR + 8, 64);
    w32(T_EDIT_COLOR + 12, 255);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Profile Card editor Background Color speaks RGB and the edited channel",
       NSPOKEN == 1 && said("Profile Card editor. Background Color. Red 128, green 64, blue 255. Editing green."));
    // ---- editor sub-screens (eighth pass, live-verified shapes) ----
    // Stage 2 Arrange Stamp: list block pointer at 0x08AB7670 (static 0x33b20);
    // +0x1824 category, per category at cat*0x80c: sel/top/entries{id,alpha}/count at +0x808.
    w32(T_EDIT_MODULE + 4, 2);
    w32(T_EDIT_STAMP_BLOCK, T_EDIT_STAMP);
    w32(T_EDIT_MODULE + 0x500, T_EDIT_LIST);
    w32(T_EDIT_STAMP + 0x1824, 0);                 // category S
    w32(T_EDIT_STAMP + 0 * 0x80c + 0, 1);          // selected
    w32(T_EDIT_STAMP + 0 * 0x80c + 4, 0);          // top
    w32(T_EDIT_STAMP + 0 * 0x80c + 0x808, 3);      // three owned stamps
    w32(T_EDIT_STAMP + 0 * 0x80c + 8 + 0 * 8, 5);
    w32(T_EDIT_STAMP + 0 * 0x80c + 8 + 1 * 8, 9);
    w32(T_EDIT_STAMP + 0 * 0x80c + 8 + 2 * 8, 18);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Arrange Stamp speaks category, stamp position and remaining count",
       NSPOKEN == 1 && said("Profile Card editor. Arrange Stamp. Category S, stamp 2 of 3: NO.10. Remaining 8 stamps."));
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("Arrange Stamp echo names category and stamp",
       NSPOKEN == 1 && said("Category S, stamp 2 of 3: NO.10. Remaining 8 stamps."));
    // a placed stamp lowers the remaining count (the live screen's "Remaining N Stamps")
    w32(T_EDIT_LIST + 0x08 + 7 * 0xC, 2);          // cat 0 slot 7 occupied (last free slot, FUN_000c6894)
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Arrange Stamp remaining drops with a placed stamp",
       NSPOKEN == 1 && said("Profile Card editor. Arrange Stamp. Category S, stamp 2 of 3: NO.10. Remaining 7 stamps."));
    // category M (1) has its own list and max 5; L (2) has max 3
    w32(T_EDIT_STAMP + 0x1824, 1);
    w32(T_EDIT_STAMP + 1 * 0x80c + 0, 0);
    w32(T_EDIT_STAMP + 1 * 0x80c + 0x808, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Arrange Stamp reads another category with its own max",
       NSPOKEN == 1 && said("Profile Card editor. Arrange Stamp. Category M, no stamps. Remaining 5 stamps."));
    w32(T_EDIT_STAMP + 0x1824, 2);
    w32(T_EDIT_STAMP + 2 * 0x80c + 0, 0);
    w32(T_EDIT_STAMP + 2 * 0x80c + 0x808, 0);
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("Arrange Stamp category L echo",
       NSPOKEN == 1 && said("Category L, no stamps. Remaining 3 stamps."));
    w32(T_EDIT_STAMP + 0x1824, 0);
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Arrange Stamp lists all three categories",
       said("Arrange Stamp, 3 categories.")
       && said("Category S: 3 stamps, remaining 7, selected 2 of this category.")
       && said("Category M: no stamps, remaining 5.")
       && said("Category L: no stamps, remaining 3."));
    // Stage 3 Erase Stamp: selected placed record at 0x08AB75A8, slot info +0xc cat, +0xd index.
    w32(T_EDIT_MODULE + 4, 3);
    w32(T_EDIT_LIST + 0x68 + 0 * 0xC, 2);          // cat 1 slot 0 occupied
    w32(T_EDIT_LIST + 0x68 + 8, T_EDIT_SLOT2);
    w8(T_EDIT_SLOT2 + 0xC, 1); w8(T_EDIT_SLOT2 + 0xD, 3);   // category M, stamp 4
    w32(T_EDIT_LIST + 0x08 + 7 * 0xC + 8, T_EDIT_SLOT);
    w8(T_EDIT_SLOT + 0xC, 0); w8(T_EDIT_SLOT + 0xD, 5);     // category S, stamp 6
    w32(T_EDIT_ERASE_SEL, T_EDIT_LIST + 0x08 + 7 * 0xC);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Erase Stamp names the selected placed stamp",
       NSPOKEN == 1 && said("Profile Card editor. Erase Stamp. Stamp 1 of 2: category S, stamp 6."));
    w32(T_EDIT_ERASE_SEL, T_EDIT_LIST + 0x68);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Erase Stamp follows the cursor to the second placed stamp",
       NSPOKEN == 1 && said("Profile Card editor. Erase Stamp. Stamp 2 of 2: category M, stamp 4."));
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Erase Stamp lists the placed stamps and marks the selected one",
       said("Erase Stamp, 2 stamps.") && said("Stamp 1: category S, stamp 6.")
       && said("Stamp 2, selected: category M, stamp 4."));
    w32(T_EDIT_ERASE_SEL, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Erase Stamp with no selection names no stamp",
       NSPOKEN == 1 && said("Profile Card editor. Erase Stamp. No stamp selected."));
    // Stage 4 Edit Stamp: mode 0x08AB75B0, placing flag 0x08AB75AC, record 0x08AB75B4.
    w32(T_EDIT_MODULE + 4, 4);
    w32(T_EDIT_PLACE, 1);
    w32(T_EDIT_MODE, 2);                           // Scale
    w32(T_EDIT_REC, T_EDIT_EDITREC);
    w32(T_EDIT_EDITREC + 0, 2);
    w32(T_EDIT_EDITREC + 8, T_EDIT_SLOT);
    w16(T_EDIT_SLOT + 0, 4);                       // x
    w16(T_EDIT_SLOT + 2, 0xFFFC);                  // y = -4
    w8(T_EDIT_SLOT + 7, 254);                      // transparency
    w16(T_EDIT_SLOT + 8, 2);                       // rotation 2
    w8(T_EDIT_SLOT + 0xB, 4);                      // scale 4
    w8(T_EDIT_SLOT + 0xE, 0x01);                   // horizontal invert
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Edit Stamp speaks the mode and the stamp's properties",
       NSPOKEN == 1 && said("Profile Card editor. Edit Stamp (new stamp). Mode: Scale. Category S, stamp 6. x 4, y -4, rotation 2, scale 4, transparency 254, invert horizontal."));
    // mode change alone is a frame-watch event (left/right on the mode select screen)
    w32(T_EDIT_MODE, 5);                           // Invert
    w8(T_EDIT_SLOT + 0xE, 0x11);                   // horizontal and vertical
    clear();
    oga::FR();
    ok("Edit Stamp frame watch speaks a mode change",
       NSPOKEN == 1 && said("Mode: Invert. x 4, y -4, rotation 2, scale 4, transparency 254, invert horizontal and vertical."));
    clear();
    oga::FR();
    ok("and the same edit mode does not repeat", NSPOKEN == 0);
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Edit Stamp lists the six modes and marks the current one",
       said("Edit Stamp, 6 modes.") && said("Mode 1: Move.") && said("Mode 4: Label order.")
       && said("Mode 6, selected: Invert."));
    w32(T_EDIT_MODE, 2); w8(T_EDIT_SLOT + 0xE, 0x00);
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("Edit Stamp echo reads the stamp properties",
       NSPOKEN == 1 && said("Mode: Scale. x 4, y -4, rotation 2, scale 4, transparency 254, invert none."));
    // Stage 7 Edit Comments: PSP on-screen keyboard, widget at 0x08ABCBBC, text at +0x74.
    w32(T_EDIT_MODULE + 4, 7);
    w32(T_EDIT_COMMENT_VAR, T_EDIT_COMMENT);
    w32(T_EDIT_COMMENT_STATE + 8, 2);
    w32(T_EDIT_COMMENT + 0x74, 0);
    w32(T_EDIT_COMMENT + 0x78, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Edit Comments reports the empty on-screen keyboard",
       NSPOKEN == 1 && said("Profile Card editor. Edit Comments. On-screen keyboard, empty."));
    {
        const char* t = "Hello!";
        uint32_t a = T_EDIT_COMMENT + 0x74;
        for (; *t; t++, a += 2) { w8(a, (uint8_t) *t); w8(a + 1, 0); }
        w8(a, 0); w8(a + 1, 0);
    }
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("Edit Comments reads the comment text from the keyboard widget",
       NSPOKEN == 1 && said("Edit Comments. On-screen keyboard. Text: Hello!"));
    // Arrange Title (stage 8): the live "Select Title" screen. It is the LAST stage — the
    // per-row stage id table at 0x08AB7214 + tab*0xC0 + opt*0x24 holds 2..8 or -1 (tab0
    // 2/3/4, tab1 5/6/-1, tab2 7/8/-1, tabs 3-4 all -1); Delete Title and Save/Load/Initialize
    // keep stage 1 and draw Yes/No confirm dialogs over the tab menu.
    w32(T_EDIT_MODULE + 4, 8);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Arrange Title (stage 8) speaks the Select Title screen",
       NSPOKEN == 1 && said("Profile Card editor. Arrange Title. Select Title."));
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("Arrange Title echo names the screen",
       NSPOKEN == 1 && said("Arrange Title. Select Title."));
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Arrange Title list speaks the screen",
       NSPOKEN == 1 && said("Profile Card editor. Arrange Title. Select Title."));
    // a stage word above 8 never occurs live; it must not be read as Arrange Title
    w32(T_EDIT_MODULE + 4, 9);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a profile card editor stage above 8 is refused", NSPOKEN >= 1 && !said("Arrange Title"));
    // Frame watch: first sighting, option move, no repeat
    menuSet(5, 0, 0);
    clear();
    oga::FR();
    menuSet(10, 0, 0);
    w32(T_EDIT_VAR, T_EDIT_MODULE);
    w32(T_EDIT_MODULE + 4, 1);
    w8(T_EDIT_TAB, 0); w8(T_EDIT_OPT, 0);
    clear();
    oga::FR();
    ok("Profile Card editor frame watch announces first sighting",
       NSPOKEN == 1 && said("Profile Card editor. Stamps, row 1 of 3: Arrange Stamp."));
    w8(T_EDIT_OPT, 1);
    clear();
    oga::FR();
    ok("Profile Card editor frame watch speaks an option move",
       NSPOKEN == 1 && said("Row 2 of 3: Erase Stamp."));
    clear();
    oga::FR();
    ok("and the same editor option does not repeat", NSPOKEN == 0);

    // ---------------------------------------------------------------- Shop (menuId 9)
    setup();
    oga::AT(&H);
    menuClearState();
    menuSet(9, 0, 0);
    w32(T_SHOP_VAR, T_SHOP);
    w32(T_SHOP + 0x503C, 0);                   // tab 0 = Stamp: S Size
    w32(T_SHOP + 0x5048, 1234);                // money
    w32(T_SHOP + 0, 1);                        // cursor on item 2
    w32(T_SHOP + 0x1008, 2);                   // count
    w32(T_SHOP + 8 + 0 * 16, 0);     w32(T_SHOP + 8 + 0 * 16 + 4, 1200);
    w32(T_SHOP + 8 + 1 * 16, 16);    w32(T_SHOP + 8 + 1 * 16 + 4, 1500);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Shop speaks tab, item number, price and money",
       NSPOKEN == 1 && said("Shop. Stamp: S Size. Item 2 of 2: NO.17, 1500 zenie. You have 1234 zenie."));
    clear();
    oga::CM(oga::Command::MenuPrev);
    ok("Shop echo is the item and price", NSPOKEN == 1 && said("Item 2 of 2: NO.17, 1500 zenie."));
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Shop lists its items and money",
       said("Stamp: S Size, 2 items. You have 1234 zenie.") && said("NO.1: 1200 zenie.")
       && said("NO.17: 1500 zenie."));
    w32(T_SHOP + 0x503C, 4);                   // tab 4 = Sheet, empty
    w32(T_SHOP + 4 * 0x100C + 0x1008, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Shop empty tab speaks its name, no items and money",
       NSPOKEN == 1 && said("Shop. Sheet. No items. You have 1234 zenie."));
    // unreadable shop state falls back to the generic screen name
    w32(T_SHOP_VAR, 0x1234);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Shop with an unreadable state falls back to the screen name",
       NSPOKEN == 1 && said("Buy materials for creating Profile Cards."));

    // ---------------------------------------------------------------- Battle Data (menuId 11)
    setup();
    oga::AT(&H);
    menuClearState();
    menuSet(11, 0, 0);
    w32(T_BD_TAB, 0);
    w32(T_PLAY, 3661);                         // 1:01:01
    w32(T_POWER, 10000);
    w32(T_MAXPOWER, 10000);
    battleRatioFixture();
    battleTitleFixture(1, "Elite Warrior");
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Battle Data Game Info speaks play time, success ratio, power and current title",
       NSPOKEN == 1 && said("Battle Data. Game Info. Play time 1:01:01. Success ratio 50.0%. Power level 10000. Max power level 10000. Current title Elite Warrior."));
    battleTitleFixture(0, "");
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("Battle Data Game Info says there is no current title when the title id is 0",
       NSPOKEN == 1 && said("Game Info. Play time 1:01:01. Success ratio 50.0%. Power level 10000. Max power level 10000. No current title."));
    w32(T_BD_TAB, 1);
    w16(T_ARSTATS, 10); w16(T_ARSTATS + 2, 7); w16(T_ARSTATS + 4, 3); w16(T_ARSTATS + 6, 5);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Battle Data Another Road speaks battles, victories, ratio and streaks",
       NSPOKEN == 1 && said("Battle Data. Another Road. Battles 10. Victories 7. Victory ratio 70.00%. Consecutive wins 3. Max consecutive 5."));
    w32(T_BD_TAB, 2);
    w16(T_BD_NET, 10); w16(T_BD_NET + 2, 4);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Battle Data Network Battle speaks battles, victories and ratio",
       NSPOKEN == 1 && said("Battle Data. Network Battle. Battles 10. Victories 4. Victory ratio 40.00%."));
    w32(T_BD_TAB, 3);
    w32(T_BD_CH_COUNT, 2); w32(T_BD_CH_TIME, 3723); w16(T_BD_CH_HITS, 12); w16(T_BD_CH_DMG, 4567);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Battle Data Challenge speaks cleared count, time, hits and damage",
       NSPOKEN == 1 && said("Battle Data. Challenge. Cleared 2. Time 00:01:02. Hits 12. Damage 4567."));
    // frame watch on tab change: leave to the Profile Card menu, then re-enter
    menuSet(5, 0, 0);
    clear();
    oga::FR();
    menuSet(11, 0, 0);
    w32(T_BD_TAB, 0);
    clear();
    oga::FR();
    ok("Battle Data frame watch announces the screen on first sighting",
       NSPOKEN == 1 && said("Battle Data. Game Info. Play time 1:01:01. Success ratio 50.0%."));
    w32(T_BD_TAB, 3);
    clear();
    oga::FR();
    ok("Battle Data frame watch speaks a tab change",
       NSPOKEN == 1 && said("Battle Data. Challenge. Cleared 2. Time 00:01:02. Hits 12. Damage 4567."));
    // unreadable ratio/title inputs fail closed (ratio unavailable; id nonzero but no table)
    w32(T_BD_TAB, 0);
    w32(T_BD_RATIO_MODES, 0x1234);
    w32(T_BD_TITLE_ID, 2);
    menuSet(5, 0, 0); clear(); oga::FR();
    menuSet(11, 0, 0); clear(); oga::FR();
    ok("Battle Data with unreadable ratio and title says both are unavailable",
       NSPOKEN == 1 && said("Success ratio unavailable.") && said("Current title unavailable."));

    // ---------------------------------------------------------------- Battle Log (menuId 12)
    setup();
    oga::AT(&H);
    menuClearState();
    menuSet(12, 0, 0);
    w32(T_LOG_VAR, T_SCRATCH);
    w32(T_SCRATCH, 2);                         // selected row 3
    w32(T_SCRATCH + 4, 0);
    for (int i = 0; i < 20; i++) menuPutAscii(T_LOG_REC + i * 0x1E0 + 0x10, "NO DATA");
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Battle Log speaks an empty row", NSPOKEN == 1 && said("Battle Log. Row 3 of 20: no data."));
    menuPutAscii(T_LOG_REC + 2 * 0x1E0 + 0x10, "VEGETA");
    w32(T_LOG_REC + 2 * 0x1E0, 1);
    w32(T_LOG_REC + 2 * 0x1E0 + 0x1C8, 4200);
    w16(T_LOG_REC + 2 * 0x1E0 + 0x1D8, 4);
    w16(T_LOG_REC + 2 * 0x1E0 + 0x1DA, 1);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Battle Log reads a populated record",
       NSPOKEN == 1 && said("Battle Log. Row 3 of 20: VEGETA. Power level 4200. 4 wins, 1 loss."));
    // the screen draws a name without the record-presence words but dashes for every stat
    w32(T_LOG_REC + 2 * 0x1E0, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Battle Log row without the presence word is no data",
       NSPOKEN == 1 && said("Battle Log. Row 3 of 20: no data."));
    w32(T_LOG_REC + 2 * 0x1E0, 1);
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Battle Log lists only rows with data", said("Battle Log, 20 rows.") && said("Row 3: VEGETA.") && !said("NO DATA"));
    // empty list
    menuPutAscii(T_LOG_REC + 2 * 0x1E0 + 0x10, "NO DATA");
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Battle Log with no records says so", said("No battle records."));
    // frame watch on a cursor move: leave to the Profile Card menu, then re-enter
    menuSet(5, 0, 0);
    clear();
    oga::FR();
    menuSet(12, 0, 0);
    w32(T_SCRATCH, 0);
    clear();
    oga::FR();
    ok("Battle Log frame watch announces the log on first sighting",
       NSPOKEN == 1 && said("Battle Log. Row 1 of 20: no data."));
    w32(T_SCRATCH, 1);
    clear();
    oga::FR();
    ok("Battle Log frame watch speaks a cursor move", NSPOKEN == 1 && said("Row 2 of 20: no data."));
    clear();
    oga::FR();
    ok("and the same log cursor does not repeat", NSPOKEN == 0);

    // ---------------------------------------------------------------- Friend List (menuId 13)
    setup();
    oga::AT(&H);
    menuClearState();
    menuSet(13, 0, 0);
    w32(T_FRIEND_VAR, T_SCRATCH);
    w32(T_SCRATCH, 5);                         // selected row 6
    w32(T_SCRATCH + 4, 0);
    for (int i = 0; i < 20; i++) menuPutAscii(T_FRIEND_REC + i * 0x1E0 + 0x10, "NO DATA");
    menuPutAscii(T_FRIEND_REC + 5 * 0x1E0 + 0x10, "GOKU");
    w32(T_FRIEND_REC + 5 * 0x1E0, 1);
    w32(T_FRIEND_REC + 5 * 0x1E0 + 0x1C8, 98765);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Friend List reads a saved card's name and power level",
       NSPOKEN == 1 && said("Friend List. Row 6 of 20: GOKU. Power level 98765."));
    w32(T_FRIEND_REC + 5 * 0x1E0, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Friend List row without the presence word is no data",
       NSPOKEN == 1 && said("Friend List. Row 6 of 20: no data."));
    w32(T_FRIEND_REC + 5 * 0x1E0, 1);
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Friend List lists only cards that exist",
       said("Friend List, 20 rows.") && said("Row 6: GOKU.") && !said("No friend cards."));
    menuPutAscii(T_FRIEND_REC + 5 * 0x1E0 + 0x10, "NO DATA");
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("Friend List with no cards says so", said("No friend cards."));
    menuSet(5, 0, 0);
    clear();
    oga::FR();
    menuSet(13, 0, 0);
    w32(T_SCRATCH, 0);
    clear();
    oga::FR();
    ok("Friend List frame watch announces the list on first sighting",
       NSPOKEN == 1 && said("Friend List. Row 1 of 20: no data."));
    // unreadable state falls back to the engine screen name
    w32(T_FRIEND_VAR, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("Friend List with an unreadable state falls back to the screen name",
       NSPOKEN == 1 && said("View the profile cards of your friends and rivals."));

    // ---------------------------------------------------------------- 1v1 battle HUD
    // Live map: two 0x178-byte HUD records at 0x08B24600 (entry 0 = your fighter,
    // entry 1 = opponent), timer at 0x08B24A70 (-1 = no limit), mode 8, and the battle
    // context pointer at 0x08B2310C as the liveness gate.
    setup();
    rosterSet();
    oga::AT(&H);
    battleFixture(19, 2800, 4500, 3012, 23, 2700, 3000, 0, -1);
    ok("Ready() is true during a battle", oga::RD());
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("battle WhereAmI speaks both fighters by name with health and ki",
       NSPOKEN == 4 && said("Battle.") &&
       said("You: Majin Buu, 62 percent health, ki 3.") &&
       said("Opponent: Future Trunks, 90 percent health, ki 0."));
    ok("battle WhereAmI says there is no time limit when the timer is -1",
       SPOKEN_LAST_HAS("No time limit."));
    ok("the battle lines come in order: header, you, opponent, timer",
       saidAt("Battle.") == 0 && saidAt("You: Majin Buu") == 1 &&
       saidAt("Opponent: Future Trunks") == 2 && saidAt("No time limit.") == 3);

    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("battle NextEnemy reads the opponent only",
       NSPOKEN == 1 && said("Opponent: Future Trunks, 90 percent health, ki 0."));
    clear();
    oga::CM(oga::Command::PrevEnemy);
    ok("battle PrevEnemy reads your fighter only",
       NSPOKEN == 1 && said("You: Majin Buu, 62 percent health, ki 3."));
    clear();
    oga::CM(oga::Command::Status);
    ok("battle Status gives the whole summary",
       NSPOKEN == 4 && said("You: Majin Buu") && said("Opponent: Future Trunks"));

    // the timer: 60ths of a second counting down; the seconds part is v / 60 like the HUD
    battleFixture(19, 2800, 4500, 3012, 23, 2700, 3000, 0, 3600);
    clear();
    oga::CM(oga::Command::Status);
    ok("a timed battle speaks the seconds left", NSPOKEN == 4 && SPOKEN_LAST_HAS("60 seconds left."));
    battleFixture(19, 2800, 4500, 3012, 23, 2700, 3000, 0, 3500);
    clear();
    oga::CM(oga::Command::Status);
    ok("a partial second truncates like the HUD (3500 -> 58 seconds)", SPOKEN_LAST_HAS("58 seconds left."));

    // ⛔ THE LIVENESS GATE: the HUD records keep a finished battle's HP and the mode word
    // keeps 8 (measured on Stage Select after a won battle), so only the HUD module's own
    // state word may say whether a battle is live.
    battleFixture(19, 4400, 4500, 3907, 23, -500, 3000, 689, -1);
    w32(T_BTL_STATE, 0);                           // measured on Stage Select after the win
    ok("stale battle HUD records with the module gone are not ready", !oga::RD());
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a stale battle record speaks nothing about the battle",
       NSPOKEN == 1 && said("Not in story mode.") && !said("percent"));
    w32(T_BTL_STATE, 1);                           // a transition state is not a battle
    ok("a HUD module state other than 2 is refused", !oga::RD());
    w32(T_BTL_STATE, 2);
    // the arcade demo battle: HUD records live, no story context, mode 6
    battleFixture(8, 1853, 3000, 1559, 5, 2375, 3000, 274, -1);
    w32(T_BTL_CTX, 0);
    w32(T_BTL_MODE, 6);
    ok("a battle without the story context is still read (arcade)", oga::RD());
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("the arcade opponent is read by name",
       NSPOKEN == 1 && said("Opponent: Krillin, 79 percent health, ki 0."));
    w32(T_BTL_STATE, 0);
    ok("the arcade demo's own state (module 0) is refused", !oga::RD());
    battleFixture(19, 2800, 4500, 3012, 23, 2700, 3000, 0, -1);
    battleSet(0, 19, 6000, 5000, 0);               // HP above max is not a fighter record
    ok("HP above the max is refused", !oga::RD());
    battleSet(0, 19, 2800, 4500, 3012);
    battleSet(1, 24, 2700, 3000, 0);               // 24 is the roster's Random, not a HUD name
    ok("a name id outside the roster is refused", !oga::RD());
    battleSet(1, 23, 2700, 3000, 8000);            // ki above its max
    ok("ki above its max is refused", !oga::RD());
    battleSet(1, 23, 2700, 3000, 0);

    // ---- frame watch: matchup, bands, knockout --------------------------------
    // A fresh attach resets the watch latches, as leaving the battle does.
    setup();
    rosterSet();
    oga::AT(&H);
    battleFixture(19, 2700, 4500, 0, 23, 3000, 3000, 0, -1);   // you at 60%
    clear();
    oga::FR();
    ok("frame watch announces the matchup on first sighting",
       NSPOKEN == 1 && said("Battle. Majin Buu against Future Trunks."));
    clear();
    oga::FR();
    ok("the same battle state does not repeat", NSPOKEN == 0);
    w32(T_BTL_HUD + 0x08, 2025u);                 // 45% — below half
    clear();
    oga::FR();
    ok("crossing below half speaks once", NSPOKEN == 1 && said("You are below half."));
    clear();
    oga::FR();
    ok("hovering below half does not repeat", NSPOKEN == 0);
    w32(T_BTL_HUD + 0x08, 900u);                  // 20% — critical
    clear();
    oga::FR();
    ok("crossing critical speaks", NSPOKEN == 1 && said("You are critical."));
    w32(T_BTL_HUD + 0x08, 2550u);                 // 56.7% — past 50% + 5 re-arms the band
    clear();
    oga::FR();
    ok("recovering is not an event", NSPOKEN == 0);
    w32(T_BTL_HUD + 0x08, 2300u);                 // 51.1% — still above the re-arm margin
    clear();
    oga::FR();
    w32(T_BTL_HUD + 0x08, 2200u);                 // 48.9% — below half again
    clear();
    oga::FR();
    ok("a re-crossing after recovery speaks again", NSPOKEN == 1 && said("You are below half."));
    w32(T_BTL_HUD + 0x178 + 0x08, 1400u);         // opponent 46.7%
    clear();
    oga::FR();
    ok("the opponent's band is spoken as the opponent's",
       NSPOKEN == 1 && said("Opponent is below half."));
    // knockout: hp <= 0 speaks the down line, not a band
    w32(T_BTL_HUD + 0x178 + 0x08, (uint32_t) -500);
    clear();
    oga::FR();
    ok("an opponent knockout speaks one down line and no band",
       NSPOKEN == 1 && said("Opponent is down.") && !said("critical"));
    clear();
    oga::FR();
    ok("the knockout does not repeat", NSPOKEN == 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("after a knockout WhereAmI reports the knockout",
       NSPOKEN == 1 && said("Opponent is down."));
    // the other side
    w32(T_BTL_HUD + 0x08, (uint32_t) -23);
    w32(T_BTL_HUD + 0x178 + 0x08, 2700u);
    clear();
    oga::FR();
    ok("a knockout on your side speaks 'You are down.'",
       NSPOKEN == 1 && said("You are down."));
    // leaving the battle: silent, and the latches reset for the next fight
    w32(T_BTL_STATE, 0);
    clear();
    oga::FR();
    ok("no frame-watch speech once the HUD module is gone", NSPOKEN == 0);
    battleFixture(19, 2700, 4500, 0, 23, 3000, 3000, 0, -1);
    clear();
    oga::FR();
    ok("the next battle announces its matchup again",
       NSPOKEN == 1 && said("Battle. Majin Buu against Future Trunks."));

    // ---- battle clock: Time up on the positive-to-zero crossing (2026-12-24) ----
    setup();
    rosterSet();
    oga::AT(&H);
    battleFixture(19, 2700, 4500, 0, 23, 3000, 3000, 0, 3600);
    clear();
    oga::FR();
    ok("a battle with time left announces only the matchup",
       NSPOKEN == 1 && said("Battle. Majin Buu against Future Trunks.") && !said("Time up"));
    w32(T_BTL_TIMER, 0);
    clear();
    oga::FR();
    ok("the battle clock reaching zero speaks Time up once",
       NSPOKEN == 1 && said("Time up."));
    clear();
    oga::FR();
    ok("Time up does not repeat on the next frames", NSPOKEN == 0);
    w32(T_BTL_TIMER, 1800);                        // time restored: re-arm the crossing
    clear();
    oga::FR();
    ok("restoring time is not an event", NSPOKEN == 0);
    w32(T_BTL_TIMER, 0);
    clear();
    oga::FR();
    ok("a second crossing speaks Time up again", NSPOKEN == 1 && said("Time up."));
    // No-time-limit (-1) is not a zero crossing: -1 -> 0 must stay silent.
    setup();
    rosterSet();
    oga::AT(&H);
    battleFixture(19, 2700, 4500, 0, 23, 3000, 3000, 0, -1);
    clear();
    oga::FR();
    w32(T_BTL_TIMER, 0);
    clear();
    oga::FR();
    ok("no-time-limit (-1) never counts as Time up on a 0 read",
       !said("Time up."));
    // Ending the battle resets the clock latch for the next fight.
    w32(T_BTL_STATE, 0);
    clear();
    oga::FR();
    battleFixture(19, 2700, 4500, 0, 23, 3000, 3000, 0, 0);
    clear();
    oga::FR();
    ok("a fresh battle already at zero does not speak Time up",
       !said("Time up."));

    // ---------------------------------------------------------------- post-battle RESULT screen
    // Live map (tenth pass): record at 0x08AB48C0 — state 0x22, Total at +0x08, rank index at
    // +0x0C (1..5 = D..S), stars Health/TIME/TECH at +0x24/+0x25/+0x26, previous total at
    // +0x28 and the battle's award at +0x2C (Total = prev + award).
    setup();
    rosterSet();
    oga::AT(&H);
    resultFixture(5, 7, 7, 1, 0, 1280);
    ok("Ready() is true on the RESULT screen", oga::RD());
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("WhereAmI speaks the RESULT panel: rank, stars, total and award",
       NSPOKEN == 1 && said("Result. Rank S. Time 7 stars, Tech 1 star, Health 7 stars. Zenie total 1280, plus 1280 this battle."));
    clear();
    oga::CM(oga::Command::Status);
    ok("Status repeats the RESULT panel", NSPOKEN == 1 && said("Result. Rank S."));
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("NextEnemy on the RESULT screen speaks the panel without the screen name",
       NSPOKEN == 1 && said("Rank S. Time 7 stars, Tech 1 star, Health 7 stars. Zenie total 1280, plus 1280 this battle."));
    ok("the frozen battle records do not speak over the RESULT screen",
       !said("Battle.") && !said("percent") && !said("Majin Buu"));
    // rank A result: TIME 4, TECH 1, Health 7, Total 2190 (1280 before + 910 this battle)
    resultFixture(4, 7, 4, 1, 1280, 910);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a rank A result reads its own stars and total",
       NSPOKEN == 1 && said("Result. Rank A. Time 4 stars, Tech 1 star, Health 7 stars. Zenie total 2190, plus 910 this battle."));
    // the sloppy win: Health 0, TIME 6, TECH 1, rank index 2
    resultFixture(2, 0, 6, 1, 2190, 350);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a low result with zero health stars and rank C is read",
       NSPOKEN == 1 && said("Result. Rank C. Time 6 stars, Tech 1 star, Health 0 stars. Zenie total 2540, plus 350 this battle."));
    // rank B and singular star words
    resultFixture(3, 1, 1, 0, 0, 1);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("rank B and singular star words read correctly",
       NSPOKEN == 1 && said("Result. Rank B. Time 1 star, Tech 0 stars, Health 1 star. Zenie total 1, plus 1 this battle."));
    resultFixture(1, 0, 0, 0, 0, 0);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("rank D reads", NSPOKEN == 1 && said("Result. Rank D."));
    // refusals: rank range, star range, uncommitted total (the YOU WIN!! splash)
    resultFixture(5, 7, 7, 1, 0, 1280);
    w32(T_RES + 0x0C, 6);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a rank index outside 1..5 is refused", NSPOKEN == 1 && said("Victory screen."));
    w32(T_RES + 0x0C, 5);
    w8(T_RES + 0x24, 8);
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a star count above 7 is refused", NSPOKEN == 1 && said("Victory screen."));
    resultFixture(5, 7, 7, 1, 0, 1280);
    w32(T_RES + 0x08, 0);                          // Total not committed yet (still the previous total)
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("the YOU WIN!! splash (state 0x22, total not committed) is not the RESULT panel",
       NSPOKEN == 1 && said("Victory screen.") && !said("Rank"));
    resultFixture(5, 7, 7, 1, 0, 1280);
    w32(T_RES + 0x04, 2);                          // panel dismissed
    w32(T_BTL_STATE, 0);                           // and back on Stage Select (HUD module gone)
    clear();
    oga::CM(oga::Command::WhereAmI);
    ok("a dismissed result record is not read", NSPOKEN == 1 && said("Not in story mode.") && !said("Rank"));
    // frame watch: one announcement per RESULT panel, no repeat, next panel speaks again
    setup();
    rosterSet();
    oga::AT(&H);
    resultFixture(5, 7, 7, 1, 0, 1280);
    clear();
    oga::FR();
    ok("RESULT frame watch announces the panel on first sighting",
       NSPOKEN == 1 && said("Result. Rank S. Time 7 stars, Tech 1 star, Health 7 stars. Zenie total 1280, plus 1280 this battle."));
    clear();
    oga::FR();
    ok("the same RESULT state does not repeat", NSPOKEN == 0);
    w32(T_RES + 0x04, 2);
    clear();
    oga::FR();
    resultFixture(4, 7, 4, 1, 1280, 910);
    clear();
    oga::FR();
    ok("the next RESULT panel announces again",
       NSPOKEN == 1 && said("Result. Rank A."));

    // ================================================================ 20. FIELD-MODE REMAINDER
    // City names from the loaded MSG_AR_CITY container. city +0x04 is the name id; live-
    // checked on a real stage: 1 -> "South Village", 0 -> "City A", 2 -> "City B".
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    arCityFixture();
    CitySet(0, 0x0000, 840, 1500, -663.f, -809.f); CityNameSet(0, 1);    // South Village 56%
    CitySet(1, 0x0000, 1500, 1500, -512.f, -2840.f); CityNameSet(1, 0); // City A 100%
    CitySet(2, 0x0000, 1500, 1500, 1700.f, -600.f); CityNameSet(2, 2);  // City B 100%
    EntitySet(0, 0, 0.f, 0.f);
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("city list speaks the game's own city name instead of 'City N'",
       said("South Village, 55 percent") && said("City A, 100 percent") && said("City B, 100 percent"));
    ok("the name comes from the loaded container, not the slot number",
       !said("City 1,") && !said("City 2,") && !said("City 3,"));
    clear();
    oga::CM(oga::Command::MenuNext);        // ring starts on enemies: none -> walks into cities
    ok("the ring target label also carries the city's own name",
       said("South Village") || said("City A") || said("City B"));

    // Without the container the reader keeps its positional fallback and invents no name.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    CitySet(0, 0x0000, 840, 1500, 0.f, 0.f); CityNameSet(0, 1);
    clear();
    oga::CM(oga::Command::NextEnemy);
    ok("with no loaded city container, the positional fallback is used", said("City 1, 55 percent"));

    // ---- player-side field health (entity +0x5C/+0x60) and the slot-range sides
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);          EntityHealthSet(0, 2500, 2500, 0);
    EntitySet(1, 0, 50.f, 0.f);         EntityHealthSet(1, 1750, 2500, 0);   // ally at 70%
    EntitySet(3, 1, 900.f, 0.f);        EntityHealthSet(3, 500, 2500, 0);    // enemy at 20%
    clear();
    oga::CM(oga::Command::Status);
    ok("Status speaks your field health", said("You, 100 percent"));
    ok("Status speaks the ally's field health", said("Ally 1, 70 percent"));
    ok("side counting follows the game's slot ranges (slot 3 team 1 is an ENEMY)",
       said("1 enemies"));
    clear();
    oga::CM(oga::Command::NextUnactedAlly);      // ring starts on enemies
    ok("the ring enemy label carries its health", said("Enemy 1, 20 percent"));

    // Health bands: the game's own 80/50/30 ladder, once per fall, recovery silent.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f); EntityHealthSet(0, 2500, 2500, 0);
    clear(); oga::FR();                               // primes at 100%
    EntityHealthSet(0, 1950, 2500, 0); clear(); oga::FR();   // 78%
    ok("your health falling through 80% speaks once", NSPOKEN == 1 && said("You below 80 percent"));
    clear(); EntityHealthSet(0, 1900, 2500, 0); oga::FR();   // 76%: same band
    ok("hovering under the band does not repeat", NSPOKEN == 0);
    clear(); EntityHealthSet(0, 1200, 2500, 0); oga::FR();   // 48%
    ok("falling through half speaks", NSPOKEN == 1 && said("You below half"));
    clear(); EntityHealthSet(0, 1700, 2500, 0); oga::FR();   // 68%: recovery, inside margin
    ok("recovery (a city repair) is not an event", NSPOKEN == 0);
    EntityHealthSet(0, 2200, 2500, 0); clear(); oga::FR();   // 88%: past 80+5, re-arms
    EntityHealthSet(0, 1950, 2500, 0); clear(); oga::FR();   // falls through 80 again
    ok("after recovering past the band margin, a second fall through 80 speaks again",
       NSPOKEN == 1 && said("below 80 percent"));

    // ---- mission countdown: limit = **(int**)(AR+0x6F4), tick = *(int*)(AR+0x00)
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    arTimerFixture(1442, 60);        // live reading: 1442 frames of a 60 s mission
    clear();
    oga::CM(oga::Command::Status);
    ok("Status reads the countdown from the game's own limit and clock", said("35 seconds left"));
    clear();
    oga::CM(oga::Command::PrevEnemy);
    ok("the status command reads the same countdown", said("35 seconds left"));

    // Thresholds: 30 s, 10 s, 5 s and time up, once each; start and drift are silent.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    arTimerFixture(60, 60);          // 59 s left
    clear(); oga::FR();
    ok("timer thresholds do not speak at mission start", NSPOKEN == 0);
    w32(T_AR_TICK_ADDR, 1799); clear(); oga::FR();
    ok("crossing 30 seconds left speaks once", NSPOKEN == 1 && said("30 seconds left"));
    clear(); oga::FR();
    ok("the same threshold does not repeat", NSPOKEN == 0);
    w32(T_AR_TICK_ADDR, 3000); clear(); oga::FR();    // 10 s left
    ok("crossing 10 seconds left speaks", NSPOKEN == 1 && said("10 seconds left"));
    w32(T_AR_TICK_ADDR, 3300); clear(); oga::FR();    // 5 s left
    ok("crossing 5 seconds left speaks", NSPOKEN == 1 && said("5 seconds left"));
    w32(T_AR_TICK_ADDR, 3600); clear(); oga::FR();    // 0 s
    ok("time up speaks once", NSPOKEN == 1 && said("Time is up"));
    clear(); oga::FR();
    ok("time up does not repeat on the next frames", NSPOKEN == 0);

    // ---- Clear Condition and Mission text from the loaded #MSG containers
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u); w8(AR_CHAPTER, 0);
    arMissionFixture(); arClearFixture(); arSlotFixture(1, 0, 0);   // live chapter-1 slot
    clear();
    oga::CM(oga::Command::Status);
    ok("Status speaks the Clear Condition from the game's container (quotes and %% cleaned)",
       said("Clear condition: Defeat Dabura in a limited time!"));
    ok("Status speaks the active Mission text from the game's container",
       said("Mission: Don't let any city's health fall below 70%!"));

    // A different field slot whose table entry is another mission id (3 -> id 1): CLEAR is
    // indexed by the mission id and MISSION by id*3 + step.
    arSlotFixture(3, 0, 1);
    clear();
    oga::CM(oga::Command::Status);
    ok("a nonzero mission id selects its own Clear Condition (id 1 -> CLEAR_01)",
       said("Clear condition: Defeat the second boss!"));
    ok("a nonzero mission id selects its own Mission text (id 1 -> MISSION_02_00)",
       said("Mission: Second mission rule."));
    arSlotFixture(3, 1, 1);
    clear();
    oga::CM(oga::Command::Status);
    ok("the mission chain step selects the variant (step 1 -> MISSION_02_01)",
       said("Mission: Variant one rule."));
    ok("the chain step does not change the Clear Condition",
       said("Clear condition: Defeat the second boss!"));

    // The table's own sentinels (255, and 24) mean "no mission": refuse, name nothing.
    arSlotFixture(2, 0, 255);
    clear();
    oga::CM(oga::Command::Status);
    ok("a table sentinel (255) refuses the mission text instead of naming a wrong string",
       said("Mission text not mapped for this stage.") && !said("Clear condition") && !said("Mission:"));
    arSlotFixture(2, 0, 24);
    clear();
    oga::CM(oga::Command::Status);
    ok("the table's 24 sentinel (FUN_00015230 rejects >= 0x18) also refuses",
       said("Mission text not mapped for this stage.") && !said("Clear condition"));
    arSlotFixture(99, 0, 0);
    clear();
    oga::CM(oga::Command::Status);
    ok("an out-of-range field slot refuses the mission text",
       said("Mission text not mapped for this stage.") && !said("Clear condition"));

    // Mapped slot but the containers are not resident: a different refusal.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    arSlotFixture(1, 0, 0);
    clear();
    oga::CM(oga::Command::Status);
    ok("a mapped mission with no loaded containers says the text is unavailable",
       said("Mission text unavailable.") && !said("not mapped") && !said("Clear condition"));

    // ---- Senzu Bean counters: the HUD plate names the entity slot, entity +0x68 is the count
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);
    EntitySet(1, 0, 100.f, 0.f);
    SenzuSet(0, 0, 3);
    clear();
    oga::CM(oga::Command::MenuNext);     // no enemies, no cities -> Ally 1
    ok("reading an ally speaks your own Senzu count (plate slot 0 -> entity +0x68 = 3)",
       said("Ally 1") && said("3 Senzu beans left.") && !said("not tracked"));
    ok("the Senzu line is separate from the ally's distance line", said("right here"));
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);
    EntitySet(1, 0, 100.f, 0.f);
    SenzuSet(0, 0, 1);
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("a single bean reads singular (1 Senzu bean left.)",
       said("1 Senzu bean left."));
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);
    EntitySet(1, 0, 100.f, 0.f);
    SenzuSet(0, 0, 0);
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("zero beans says no beans are left", said("No Senzu beans left."));
    // Enemy read (the ring starts on enemies): its plate is side 1, entity slot 3.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);
    EntitySet(3, 1, 300.f, 0.f);
    SenzuSet(1, 3, 2);
    clear();
    oga::CM(oga::Command::NextUnactedAlly);   // re-reads the ring's starting target (an enemy)
    ok("reading an enemy speaks that enemy's Senzu count (plate side 1 -> entity 3 = 2)",
       said("Enemy 1") && said("2 Senzu beans left."));
    // Refusal: a plate that names no live entity must not name a number.
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u);
    EntitySet(0, 0, 0.f, 0.f);
    EntitySet(1, 0, 100.f, 0.f);
    SenzuSet(0, -1, 0);                  // plate slot -1
    clear();
    oga::CM(oga::Command::MenuNext);
    ok("an invalid HUD plate refuses the Senzu count instead of guessing",
       said("Ally 1") && said("Senzu count not tracked yet.") && !said("Senzu beans left"));

    // ---- DumpState logs the new field state (diagnostics, never speech)
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u); w8(AR_CHAPTER, 0);
    arMissionFixture(); arClearFixture(); arTimerFixture(1442, 60); arSlotFixture(1, 0, 0);
    EntitySet(0, 0, 0.f, 0.f); EntityHealthSet(0, 2500, 2500, 0);
    EntitySet(3, 1, 300.f, 0.f);
    SenzuSet(0, 0, 4); SenzuSet(1, 3, 1);
    clear();
    oga::CM(oga::Command::DumpState);
    ok("DumpState logs the timer, entity health, mission text and both Senzu counts",
       logged("DBZAR timer tick=1442 limit_sec=60 left_sec=35") &&
       logged("DBZAR enthp[0]") && logged("DBZAR clear:") && logged("DBZAR mission:") &&
       logged("DBZAR missionid slot=1 id=0 step=0") &&
       logged("DBZAR senzu side=0 count=4") && logged("DBZAR senzu side=1 count=1"));

    // ---- the liveness gate covers every new field read: AR_MODE alone must not speak a timer
    setup();
    oga::AT(&H);
    w8(AR_MODE, 1); w32(FIELD_LIVE, 0);
    arTimerFixture(1442, 60);
    clear();
    oga::CM(oga::Command::Status);
    ok("mode set but the field torn down: Status refuses and names no timer or mission text",
       said("Not in story mode") && !said("seconds left") && !said("Clear condition"));

    // ---- STORY CUTSCENE DIALOGUE (the story reader) ----------------------------------------
    {
        setup(); oga::AT(&H);
        storyContainer(3);
        storyLineAscii(0, "MSG_AR_001_04_000", "In another future...");
        storyLineAscii(1, "MSG_AR_001_04_001", "Goku suffered and died of a heart condition,\nand Earth fell.");
        storyLineAscii(2, "MSG_AR_001_04_002", "Third line.");
        clear(); oga::FR();
        ok("a loaded story scene is Ready()", oga::RD());
        ok("entering a story scene speaks the scene header first", saidAt("Story scene.") == 0);
        ok("the scene header is followed by the first line",
           said("In another future...") && saidAt("In another future...") == 1);
        oga::FR();
        ok("the same scene is announced once, not every frame", NSPOKEN == 2);

        clear(); oga::CM(oga::Command::MenuNext);
        ok("Next item reads the next line, folding line breaks to spaces",
           NSPOKEN == 1 && said("Goku suffered and died of a heart condition, and Earth fell."));
        clear(); oga::CM(oga::Command::MenuNext);
        ok("Next item advances again", NSPOKEN == 1 && said("Third line."));
        clear(); oga::CM(oga::Command::MenuNext);
        ok("past the last line is an honest refusal, not a repeat",
           NSPOKEN == 1 && said("End of story scene.") && !said("Third line."));
        clear(); oga::CM(oga::Command::MenuNext);
        ok("past the end stays at the end (no wrap)", NSPOKEN == 1 && said("End of story scene."));

        clear(); oga::CM(oga::Command::MenuPrev);
        ok("Previous item steps back a line", NSPOKEN == 1 && said("Goku suffered and died"));
        clear(); oga::CM(oga::Command::MenuPrev);
        ok("Previous item steps back to the first line", NSPOKEN == 1 && said("In another future..."));
        clear(); oga::CM(oga::Command::MenuPrev);
        ok("before the first line is an honest refusal",
           NSPOKEN == 1 && said("Start of story scene.") && !said("In another future..."));

        clear();
        oga::CM(oga::Command::NextUnactedAlly);
        oga::CM(oga::Command::NextUnactedAlly);
        ok("the re-read key repeats the current line on every ask",
           NSPOKEN == 2 && strcmp(SPOKEN[0], SPOKEN[1]) == 0 && said("In another future..."));

        clear(); oga::CM(oga::Command::WhereAmI);
        int posAt = saidAt("Story scene, line 1 of 3.");
        int lineAt = saidAt("In another future...");
        ok("WhereAmI speaks the line position before the line", posAt >= 0 && lineAt > posAt);
        clear(); oga::CM(oga::Command::Status);
        ok("Status speaks the line position and current line",
           said("Story scene, line 1 of 3.") && said("In another future..."));

        clear(); oga::CM(oga::Command::DumpState);
        ok("DumpState logs the story container and reader position",
           logged("DBZAR story base=0x08900000 count=3 index=0 readable=1"));
    }
    {
        // a "……" line (the game's ellipsis glyphs) folds to empty and is skipped; a non-English
        // UTF-16 line is encoded as UTF-8 so it stays intelligible.
        setup(); oga::AT(&H);
        storyContainer(3);
        static const uint16_t dots[] = { 0x2026, 0x2026 };
        storyLineUnits(0, "MSG_AR_001_05_000", dots, 2);
        static const uint16_t mixed[] = { 'C', 'a', 'f', 0x00E9, ' ', 0x4E2D };
        storyLineUnits(1, "MSG_AR_001_05_001", mixed, 6);
        storyLineAscii(2, "MSG_AR_001_05_002", "Last line.");
        clear(); oga::FR();
        ok("a line that is only ellipsis glyphs is skipped, and non-English text is UTF-8",
           NSPOKEN == 2 && said("Story scene.") && said("Caf\xC3\xA9 \xE4\xB8\xAD"));
        clear(); oga::CM(oga::Command::MenuNext);
        ok("stepping forward skips the control-only entry", NSPOKEN == 1 && said("Last line."));
        clear(); oga::CM(oga::Command::MenuPrev);
        ok("stepping back skips the control-only entry", NSPOKEN == 1 && said("Caf\xC3\xA9"));
    }
    {
        // no story container loaded: nothing story-shaped is announced, and a query refuses.
        setup(); oga::AT(&H);
        w8(AR_MODE, 1); w32(FIELD_LIVE, 0); w32(T_BTL_STATE, 0); w32(T_STORY_PTR, 0);
        clear(); oga::FR();
        ok("with no story container loaded nothing is announced", NSPOKEN == 0);
        ok("Ready() is false with no story scene and no field", !oga::RD());
        clear(); oga::CM(oga::Command::Status);
        ok("a query with no scene loaded refuses honestly, never a story line",
           NSPOKEN == 1 && said("Not in story mode.") && !said("Story scene"));
    }
    {
        // pointer present but count zero: fail closed with the readable refusal.
        setup(); oga::AT(&H);
        storyContainer(0);
        clear(); oga::FR();
        ok("a zero-count story container is not announced", NSPOKEN == 0);
        ok("Ready() is false for a zero-count story container", !oga::RD());
        clear(); oga::CM(oga::Command::WhereAmI);
        ok("a zero-count story container is refused as unreadable",
           NSPOKEN == 1 && said("Story text not readable."));
    }
    {
        // a #MSG container whose names are not scene lines (MSG_AR_CITY_*) is refused.
        setup(); oga::AT(&H);
        storyContainer(2);
        storyLineAscii(0, "MSG_AR_CITY_00", "South Village");
        storyLineAscii(1, "MSG_AR_CITY_01", "East Village");
        clear(); oga::FR();
        ok("a non-scene MSG_AR container is not treated as a story scene", NSPOKEN == 0);
        clear(); oga::CM(oga::Command::MenuNext);
        ok("a non-scene container refuses instead of speaking a wrong line",
           NSPOKEN == 1 && said("Story text not readable.") && !said("South Village"));
    }
    {
        // story container present but the field is live: the field reader owns the screen.
        setup(); oga::AT(&H);
        storyContainer(2);
        storyLineAscii(0, "MSG_AR_001_04_000", "In another future...");
        storyLineAscii(1, "MSG_AR_001_04_001", "Second.");
        w8(AR_MODE, 1); w32(FIELD_LIVE, 0x09AF1760u); w8(AR_CHAPTER, 0);
        CitySet(0, 1, 100, 100, 0.f, 0.f);
        clear(); oga::FR();
        ok("no story speech while a field is live", NSPOKEN == 0 && !said("Story scene."));
        clear(); oga::CM(oga::Command::Status);
        ok("field commands stay with the field reader, not the story reader",
           !said("Story scene.") && !said("In another future..."));
    }
    {
        // story container present but a battle HUD is live: the battle reader owns it.
        setup(); oga::AT(&H);
        storyContainer(1);
        storyLineAscii(0, "MSG_AR_001_04_000", "In another future...");
        w8(AR_MODE, 1); w32(FIELD_LIVE, 0); w32(T_BTL_STATE, 2);
        clear(); oga::FR();
        ok("no story speech while a battle is live",
           !said("Story scene.") && !said("In another future..."));
    }
    {
        // leaving and re-entering the same scene announces it again.
        setup(); oga::AT(&H);
        storyContainer(1);
        storyLineAscii(0, "MSG_AR_001_04_000", "In another future...");
        clear(); oga::FR();
        ok("first entry announces the scene", NSPOKEN == 2);
        w32(T_STORY_PTR, 0); clear(); oga::FR();
        ok("leaving the scene is silent", NSPOKEN == 0);
        w32(T_STORY_PTR, ST_CONT); clear(); oga::FR();
        ok("re-entering a scene announces it again",
           NSPOKEN == 2 && said("Story scene.") && said("In another future..."));
    }


    // ---- STORY LIVE LINE TRACKING (the game's own line counter) --------------------------
    // The static pointer word 0x08B4B6AC points at the current scene's line index word
    // (live: 0x09AF0080). These fixtures put the counter at a scratch word and move it to
    // simulate the game advancing.
    {
        const uint32_t T_LINE_PTR = 0x08B4B6ACu;
        const uint32_t T_LINE_VAR = 0x08907F00u;
        setup(); oga::AT(&H);
        storyContainer(4);
        storyLineAscii(0, "MSG_AR_001_06_000", "Line zero.");
        storyLineAscii(1, "MSG_AR_001_06_001", "Line one.");
        storyLineAscii(2, "MSG_AR_001_06_002", "Line two.");
        storyLineAscii(3, "MSG_AR_001_06_003", "Line three.");
        w32(T_LINE_PTR, T_LINE_VAR);
        w32(T_LINE_VAR, 2);
        clear(); oga::FR();
        ok("a live line counter makes the scene announce the CURRENT line",
           NSPOKEN == 2 && said("Story scene.") && said("Line two.") && !said("Line zero."));
        oga::FR();
        ok("the same live line is not re-announced every frame", NSPOKEN == 2);
        w32(T_LINE_VAR, 3); clear(); oga::FR();
        ok("advancing the game's line counter speaks the next line automatically",
           NSPOKEN == 1 && said("Line three.") && !said("Story scene."));
        w32(T_LINE_VAR, 1); clear(); oga::FR();
        ok("a changed live line speaks automatically without a header repeat",
           NSPOKEN == 1 && said("Line one."));
        clear(); oga::CM(oga::Command::NextUnactedAlly);
        ok("re-read repeats the tracked line", NSPOKEN == 1 && said("Line one."));
        clear(); oga::CM(oga::Command::WhereAmI);
        ok("WhereAmI reports the tracked position and line",
           saidAt("Story scene, line 2 of 4.") >= 0 && said("Line one."));
        clear(); oga::CM(oga::Command::MenuNext);
        ok("Next item previews the next line without moving the live counter",
           NSPOKEN == 1 && said("Line two.") && r32(nullptr, T_LINE_VAR) == 1);
        clear(); oga::CM(oga::Command::MenuPrev);
        ok("Previous item previews the previous line", NSPOKEN == 1 && said("Line one."));
        clear(); oga::CM(oga::Command::DumpState);
        ok("DumpState logs the tracked line and auto flag",
           logged("DBZAR story base=0x08900000 count=4 index=1 readable=1 auto=1 live=1"));

        w32(T_LINE_VAR, 99); clear(); oga::FR();
        ok("a counter that goes out of range mid-scene speaks nothing", NSPOKEN == 0);
        clear(); oga::CM(oga::Command::MenuNext);
        ok("after losing the counter the reader still steps its own position",
           NSPOKEN == 1 && said("Line two."));
    }
    {
        const uint32_t T_LINE_PTR = 0x08B4B6ACu;
        const uint32_t T_LINE_VAR = 0x08907F00u;
        setup(); oga::AT(&H);
        storyContainer(3);
        static const uint16_t dots[] = { 0x2026, 0x2026 };
        storyLineUnits(0, "MSG_AR_001_07_000", dots, 2);
        storyLineAscii(1, "MSG_AR_001_07_001", "Spoken after dots.");
        storyLineAscii(2, "MSG_AR_001_07_002", "Last tracked line.");
        w32(T_LINE_PTR, T_LINE_VAR);
        w32(T_LINE_VAR, 0);
        clear(); oga::FR();
        ok("a tracked empty/control line is skipped (header only)",
           NSPOKEN == 1 && said("Story scene."));
        w32(T_LINE_VAR, 1); clear(); oga::FR();
        ok("the next tracked line speaks after the skipped one",
           NSPOKEN == 1 && said("Spoken after dots."));
        w32(T_LINE_VAR, 3); clear(); oga::FR();   // == count: past the last line
        ok("a past-the-end counter speaks nothing", NSPOKEN == 0);
        clear(); oga::CM(oga::Command::Status);
        ok("a past-the-end counter refuses instead of reading a stale line",
           NSPOKEN == 1 && said("End of story scene.") && !said("Last tracked line."));
    }
    {
        const uint32_t T_LINE_PTR = 0x08B4B6ACu;
        const uint32_t T_LINE_VAR = 0x08907F00u;
        setup(); oga::AT(&H);
        storyContainer(3);
        storyLineAscii(0, "MSG_AR_001_08_000", "First fallback.");
        storyLineAscii(1, "MSG_AR_001_08_001", "Second fallback.");
        storyLineAscii(2, "MSG_AR_001_08_002", "Third fallback.");
        w32(T_LINE_PTR, T_LINE_VAR);
        w32(T_LINE_VAR, 99);
        clear(); oga::FR();
        ok("an out-of-range counter at scene start falls back to the first line",
           NSPOKEN == 2 && said("Story scene.") && said("First fallback."));
        clear(); oga::CM(oga::Command::MenuNext);
        ok("the fallback reader steps forward normally", NSPOKEN == 1 && said("Second fallback."));
    }
    {
        // re-entering the scene with the counter reset to 0 announces line 0 again
        const uint32_t T_LINE_PTR = 0x08B4B6ACu;
        const uint32_t T_LINE_VAR = 0x08907F00u;
        setup(); oga::AT(&H);
        storyContainer(2);
        storyLineAscii(0, "MSG_AR_001_09_000", "Zero after reset.");
        storyLineAscii(1, "MSG_AR_001_09_001", "One after reset.");
        w32(T_LINE_PTR, T_LINE_VAR);
        w32(T_LINE_VAR, 1);
        clear(); oga::FR();
        ok("first run announces the counter's line", NSPOKEN == 2 && said("One after reset."));
        w32(T_STORY_PTR, 0); clear(); oga::FR();
        w32(T_STORY_PTR, ST_CONT); w32(T_LINE_VAR, 0); clear(); oga::FR();
        ok("re-entry with the counter reset to 0 announces line 0",
           NSPOKEN == 2 && said("Story scene.") && said("Zero after reset."));
    }


    oga::DT();

    printf("\n%d checks, %d failed\n", NCHECK, NFAIL);
    return NFAIL == 0 ? 0 : 1;
}
