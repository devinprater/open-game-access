/*
 * dbztt_adapter_test.cpp — host test for the DBZ: Tenkaichi Tag Team (PSP) adapter,
 * against SYNTHETIC memory built from the measured layout.
 *
 * The mock maps ABSOLUTE PSP RAM addresses (0x08800000..0x0A000000, 24 MiB as on the
 * real console) into a buffer, so the adapter reads the same addresses it reads live.
 *
 * What this suite locks down:
 *   1. registry entry, game code, attach/build-fingerprint refusal;
 *   2. the measured battle phase: context state + a scanned four-fighter array
 *      (the array moves, so it is located by layout, never by fixed address);
 *   3. both teams from the lock-on target, HP percent, active/partner roles,
 *      partner-down wording, and the neutral fallback when the target is invalid;
 *   4. combat cues: match start, lock-on changes, damage bands with hysteresis,
 *      partner down, ki bands, timer milestones and Time up;
 *   5. the result screen: WIN/LOSE and the printed stats from the result record;
 *   6. the 1P pause menu line and the resume line;
 *   7. refusals: no battle, stale slots without a battle context, empty slots,
 *      invalid result record, menu commands;
 *   8. the field and legacy menu/inactive phases still work;
 *   9. DumpState goes to the log channel only;
 *  10. speech reaches the announcement queue when the host provides one.
 */
#include "adapter.h"
#include "announce.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>

static uint8_t RAM[0x01800000];              // 24 MiB main RAM as on the PSP
static const uint32_t RAMBASE = 0x08800000u;
static inline size_t OFF(uint32_t a) { size_t o = (size_t)(a - RAMBASE); return o < sizeof(RAM) ? o : 0; }

static char SPOKEN[160][640]; static int NSPOKEN = 0;
static char LOGGED[160][256]; static int NLOGGED = 0;

static void put8 (uint32_t a, uint8_t v)  { RAM[OFF(a)] = v; }
static void put16(uint32_t a, uint16_t v) { memcpy(&RAM[OFF(a)], &v, 2); }
static void put32(uint32_t a, uint32_t v) { memcpy(&RAM[OFF(a)], &v, 4); }
static void putf (uint32_t a, float v)    { uint32_t u; memcpy(&u, &v, 4); put32(a, u); }
static void putstr(uint32_t a, const char* s) { while (*s) put8(a++, (uint8_t)*s++); put8(a, 0); }
static void pututf16(uint32_t a, const char* s) {
    while (*s) { put16(a, (uint16_t)(uint8_t)*s++); a += 2; }
    put16(a, 0);
}

static uint8_t  r8 (void*, uint32_t a) { return RAM[OFF(a)]; }
static uint16_t r16(void*, uint32_t a) { uint16_t v; memcpy(&v, &RAM[OFF(a)], 2); return v; }
static uint32_t r32(void*, uint32_t a) { uint32_t v; memcpy(&v, &RAM[OFF(a)], 4); return v; }
static void spk(void*, const char* s, bool) { if (NSPOKEN < 160) snprintf(SPOKEN[NSPOKEN++], 640, "%s", s); }
static void lg (void*, const char* s) { if (NLOGGED < 160) snprintf(LOGGED[NLOGGED++], 256, "%s", s); }

namespace oga {
extern const Adapter kDbztt;
inline bool AT(const Host* h)     { return kDbztt.attach(h); }
inline bool RD(void)              { return kDbztt.ready(); }
inline void CM(Command c)         { kDbztt.command(c); }
inline void FR(void)              { kDbztt.on_frame(); }
inline void DT(void)              { kDbztt.detach(); }
}

// Focused-test stubs: the registry TU references every sibling adapter, and this
// binary tests ONLY dbztt, so the siblings are null shells that are never attached.
namespace oga {
static bool NoAttach(const Host*) { return false; }
static void NoFrame(void) {}
static void NoCommand(Command) {}
static bool NoReady(void) { return false; }
static void NoDetach(void) {}
extern const Adapter kFireEmblemShadowDragon, kGameBoyAdvance, kDragonBallZSaiyans,
    kDissidiaFinalFantasy, kDissidia012, kDragonBallZAnotherRoad, kDragonQuestIX,
    kMortalKombatUnchained, kKingdomHeartsBirthBySleep, kZeldaLinkToThePast,
    kChronoTrigger, kNintendoEntertainmentSystem, kNintendo64, kPokemonStadium,
    kSegaGenesis, kSonyPlayStation, kMortalKombatTrilogy, kChronoCross,
    kSonyPlayStation2;
const Adapter kFireEmblemShadowDragon = { "fe11", "stub", "B2FE", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kGameBoyAdvance = { "gba", "stub", "AGB", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kDragonBallZSaiyans = { "dbz", "stub", "BRPE", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kDissidiaFinalFantasy = { "dissidia", "stub", "ULUS10437", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kDissidia012 = { "dissidia012", "stub", "ULUS10566", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kDragonBallZAnotherRoad = { "dbzar", "stub", "ULUS10234", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kDragonQuestIX = { "dq9", "stub", "YDQE", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kMortalKombatUnchained = { "mku", "stub", "ULUS10102", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kKingdomHeartsBirthBySleep = { "khbbs", "stub", "ULUS10505", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kZeldaLinkToThePast = { "alttp", "stub", "crc:777aac2f", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kChronoTrigger = { "ct", "stub", "crc:2d206bf7", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kNintendoEntertainmentSystem = { "nes", "stub", "", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kNintendo64 = { "n64", "stub", "", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kPokemonStadium = { "pokestadium", "stub", "n64:NPOE:2", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kSegaGenesis = { "genesis", "stub", "", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kSonyPlayStation = { "ps1", "stub", "", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kMortalKombatTrilogy = { "mkt", "stub", "SLUS00330", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kChronoCross = { "cc", "stub", "SLUS01041", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kSonyPlayStation2 = { "ps2", "stub", "", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
}

static int fails = 0, n = 0;
#define CHECK(c, m) do { n++; if (!(c)) { fails++; printf("FAIL: %s | said: [%s]\n", m, NSPOKEN ? SPOKEN[0] : "(nothing)"); } } while (0)

// The measured addresses (live-verified in PPSSPP; docs/design/dbztt-memory.md).
static const uint32_t FBASE = 0x0973CEE0u, FSTRIDE = 0x1A90u;   // LEGACY fixed array
static const uint32_t FP_UI_NAME = 0x08A73AD0u, FP_ROSTER = 0x08C85C82u;
static const uint32_t STATS = 0x08B49000u, FIELD_POS = 0x08B6A08Cu, FIELD_ALT = 0x08B69E0Cu;  // legacy triples, logged only
static const uint32_t FIELD_LAYER_PTR = 0x08B63CD8u, FIELD_LAYER = 0x08F004C0u, FIELD_VTABLE = 0x08AEC540u;
static const uint32_t CTX_PTR = 0x08A7B854u, UI_PTR = 0x08A7B850u;
static const uint32_t CTX = 0x09CD4C00u;        // measured session address; read via CTX_PTR
static const uint32_t UI  = 0x09747480u;        // measured UI root; result record at +0x8E0
static const uint32_t BTL_BASE = 0x0973CF20u;   // measured fighter array (moves between battles)
static const uint32_t BTL_ALT  = 0x0973D260u;   // a second measured address (moved array)
static const uint32_t REC = UI + 0x8E0u;

static void clearRam(void) { memset(RAM, 0, sizeof RAM); NSPOKEN = NLOGGED = 0; }
static void setFingerprints(void) {
    putstr(FP_UI_NAME, "40_stage_select_cursor_%02d");
    pututf16(FP_ROSTER, "Goku");
}
// The Dragon Walker field screen layer: the live field layer (0x08F004C0) carries
// vtable 0x08AEC540 at +0x40 (measured live; docs/design/dbztt-memory.md).
// Objective marker + player entity chain (live layout: shared UI manager 0x08A7F708 stores
// the marker at +0xA8E0 and its active byte at +0xA8F0; static 0x08AEF73C -> world manager
// whose +0x78 is the player entity, vtable 0x08AEA6C0, position at +0x14/+0x18/+0x1C).
// The player entity is the adapter's field position and heading source.
static const uint32_t F_OBJ_MGR = 0x09750000u, F_WORLD_MGR_PTR = 0x08AEF73Cu;
static const uint32_t F_WORLD_MGR = 0x09760000u, F_PLAYER = 0x09761000u;
static void setFieldLayer(void) {
    put32(FIELD_LAYER_PTR, FIELD_LAYER);
    put32(FIELD_LAYER + 0x40u, FIELD_VTABLE);
}
// The old 0x08B6A08C / 0x08B69E0C triples are diagnostic-only fixtures now: setFieldPos
// plants the validated player entity chain (world manager -> +0x78 -> vtable -> +0x14).
static void setFieldPos(float x, float y, float z) {
    put32(F_WORLD_MGR_PTR, F_WORLD_MGR);
    put32(F_WORLD_MGR + 0x78u, F_PLAYER);
    put32(F_PLAYER + 0x08u, 0x08AEA6C0u);
    putf(F_PLAYER + 0x14u, x); putf(F_PLAYER + 0x18u, y); putf(F_PLAYER + 0x1Cu, z);
}
// Dragon Walker field HUD chain (live layout: static 0x08AEF748 -> outer vtable 0x08AED3E8,
// manager at +0x104 vtable 0x08AED7F8, child panel vtable 0x08AED5D0, gauges at +0xB0/
// +0xB4/+0xB8). All heap addresses are synthetic fixtures inside the 24 MiB RAM map.
static const uint32_t F_HUD_PTR = 0x08AEF748u, F_HUD_OUTER = 0x0979D040u;
static const uint32_t F_HUD_MGR = F_HUD_OUTER + 0x104u;
static void setFieldHud(int hp, int hpMax, int ki, int kiMax, int senzu, int uni, int flags) {
    uint32_t arr = F_HUD_OUTER + 0x200u, ch = F_HUD_OUTER + 0x240u;
    uint32_t act = F_HUD_OUTER + 0x340u;
    uint32_t gs = F_HUD_OUTER + 0x380u, gk = F_HUD_OUTER + 0x3C0u, gu = F_HUD_OUTER + 0x400u;
    put32(F_HUD_PTR, F_HUD_OUTER);
    put32(F_HUD_OUTER + 0x40u, 0x08AED3E8u);
    put32(F_HUD_MGR + 0x40u, 0x08AED7F8u);
    put32(F_HUD_MGR + 0xA8u, arr);
    put32(arr, ch); put32(arr + 4u, 0);
    put32(ch + 0x40u, 0x08AED5D0u);
    put32(ch + 0x84u, F_HUD_MGR);
    put32(ch + 0xECu, 0);
    put32(ch + 0x70u, (uint32_t) hp);
    put32(ch + 0x74u, (uint32_t) hpMax);
    put32(F_HUD_MGR + 0xACu, act);
    put32(act, (uint32_t) flags);
    put32(F_HUD_MGR + 0xB0u, gs);
    put32(F_HUD_MGR + 0xB4u, gk);
    put32(F_HUD_MGR + 0xB8u, gu);
    put32(gs + 0x08u, (uint32_t) senzu); put32(gs + 0x0Cu, 9);
    put32(gk + 0x08u, (uint32_t) ki);    put32(gk + 0x0Cu, (uint32_t) kiMax);
    put32(gu + 0x08u, (uint32_t) uni);   put32(gu + 0x0Cu, 500000);
}
// Objective marker on the shared UI manager (the player entity chain constants are above,
// beside setFieldPos so the field-position fixture uses the same chain the adapter reads).
static void setObjective(int flag, float ox, float oz, float px, float pz) {
    put32(0x08A7F708u, F_OBJ_MGR);
    putf(F_OBJ_MGR + 0xA8E0u, ox); putf(F_OBJ_MGR + 0xA8E4u, 0.0f);
    putf(F_OBJ_MGR + 0xA8E8u, oz); putf(F_OBJ_MGR + 0xA8ECu, 1.0f);
    put32(F_OBJ_MGR + 0xA8F0u, (uint32_t) flag);
    put32(F_WORLD_MGR_PTR, F_WORLD_MGR);
    put32(F_WORLD_MGR + 0x78u, F_PLAYER);
    put32(F_PLAYER + 0x08u, 0x08AEA6C0u);
    putf(F_PLAYER + 0x14u, px); putf(F_PLAYER + 0x18u, 0.0f); putf(F_PLAYER + 0x1Cu, pz);
}
// Legacy fixed array (menu sentinel / inactive only).
static void setLegacySlot(int i, uint32_t cur, uint32_t max, uint32_t gc, uint32_t gm) {
    uint32_t b = FBASE + (uint32_t) i * FSTRIDE;
    put32(b + 0x14, cur); put32(b + 0x18, max);
    put32(b + 0x20, gc);  put32(b + 0x24, gm);
}
// A live four-fighter array in the measured layout.
static void setFighterAt(uint32_t base, int i, uint32_t cur, uint32_t max, uint32_t ki, uint32_t kiMax) {
    uint32_t b = base + (uint32_t) i * FSTRIDE;
    put32(b + 0x08, 0x09000000u + (uint32_t) i * 0x1000u);        // asset pointer into RAM
    put32(b + 0x14, cur); put32(b + 0x18, max);
    put32(b + 0x20, ki);  put32(b + 0x24, kiMax);
    put32(b + 0x70, (uint32_t) (i + 1));
    putf(b + 0xB0, 100.0f * (float) (i + 1)); putf(b + 0xB4, 0.0f); putf(b + 0xB8, -100.0f);
    put32(b + 0x610, 0);
}
static void setManager(uint32_t base, uint32_t target) {
    put32(base - FSTRIDE + 0x80, target);
    put32(base - FSTRIDE + 0x84, target);
}
static void setCtx(uint32_t state, uint32_t timer) {
    put32(CTX_PTR, CTX);
    put32(CTX + 0x80, state);
    put32(CTX + 0x194, timer);
}
static void setResult(bool win, uint32_t health, uint32_t maxHit, uint32_t maxDmg,
                      uint32_t totalScore, uint32_t points, uint32_t totalPts) {
    put32(UI_PTR, UI);
    put32(REC + 0x168, win ? 0x12u : 0x11u);
    put32(REC + 0x1A4, win ? 0x12u : 0x11u);
    put32(REC + 0x0C, health);
    put32(REC + 0x84, maxHit);
    put32(REC + 0xFC, maxDmg);
    put32(REC + 0x1EC, totalScore);
    put32(REC + 0x174, points);
    put32(REC + 0x1B0, totalPts);
}
// A full, running Free Battle-shaped battle: team A = 0/1 (player), team B = 2/3,
// target 2 (first enemy). timer 60.
static void buildBattle(uint32_t base = BTL_BASE) {
    clearRam();
    setFingerprints();
    put32(CTX_PTR, CTX);
    setCtx(4, 60);
    setFighterAt(base, 0, 29060, 30000, 40040, 100000);
    setFighterAt(base, 1, 15000, 30000, 1000, 100000);
    setFighterAt(base, 2, 28690, 30000, 86060, 100000);
    setFighterAt(base, 3, 12840, 30000, 79920, 100000);
    setManager(base, 2);
}
static void resetSaid(void) { NSPOKEN = 0; }

// ---- fighter identity synthetic tables (the live chain, docs/research/dbztt-identity.md) ----
static const uint32_t DEF_TABLE   = 0x08B61178u;  // static -> 8 battle-character defs
static const uint32_t DEF_MARKER  = 0x04u, DEF_CHARID = 0x08u, DEF_SLOT = 0x0Cu;
static const uint32_t CHID_VARIANT = 0x08A69720u; // 161-byte table: char id -> variant (255 none)
static const uint32_t VAR_MSG     = 0x08A72100u;  // 69-entry variant -> message-id table
static const uint32_t MSG_TABLES  = 0x08A78EF8u, MSG_LANG = 0x08A78F38u, MTABLE = 0x08C73540u;
static const uint32_t MT_STR      = MTABLE + 0x3000u;   // strings after the offset table
static const uint32_t MT_MAXID    = 2000u;
static const uint32_t DEFS_AT     = 0x09A00000u;        // synthetic def structs, 0x40 apart
static uint32_t mtCursor = 0;

// Start an empty identity chain: no defs, a message table with no strings yet.
static void beginNameTables(void) {
    for (uint32_t i = 0; i < 161; i++) put8(CHID_VARIANT + i, 255);
    put32(MSG_TABLES, MTABLE);
    put32(MSG_LANG, 1);
    put16(MTABLE + 2, 0);
    put16(MTABLE + 4, (uint16_t) MT_MAXID);
    put16(MTABLE + 8 + 4, 0);        // language 1: base index 0
    mtCursor = 0;
}
static void addMsg(uint32_t id, const char* text) {
    put32(MTABLE + 0x48 + id * 4, 0x3000u + mtCursor);
    pututf16(MT_STR + mtCursor, text);
    mtCursor += (uint32_t) (strlen(text) + 1) * 2;
}
// The Option screen loads a second message table (ids 21000..21043; live-verified).
static const uint32_t OPT_TABLE = 0x08D00000u;
static const uint32_t OPT_STR   = OPT_TABLE + 0x1000u;
static uint32_t optCursor = 0;
static void beginOptTable(void) {
    put32(MSG_TABLES + 4u, OPT_TABLE);
    put8(OPT_TABLE, 100);
    put16(OPT_TABLE + 2u, 21000);
    put16(OPT_TABLE + 4u, 21043);
    put16(OPT_TABLE + 8u + 4u, 0);
    optCursor = 0;
}
static void addOptMsg(uint32_t id, const char* text) {
    put32(OPT_TABLE + 0x48u + (id - 21000u) * 4u, 0x1000u + optCursor);
    pututf16(OPT_STR + optCursor, text);
    optCursor += (uint32_t) (strlen(text) + 1) * 2;
}
// One live battle-character def: table entry i -> def struct -> {0x101, charId, slot}.
static void setNameDef(int i, uint32_t charId, uint8_t variant, uint32_t slot, uint32_t msgId, const char* name) {
    uint32_t d = DEFS_AT + (uint32_t) i * 0x40u;
    put32(DEF_TABLE + (uint32_t) i * 4u, d);
    put32(d + DEF_MARKER, 0x101u);
    put32(d + DEF_CHARID, charId);
    put32(d + DEF_SLOT, slot);
    put8(CHID_VARIANT + charId, variant);
    put32(VAR_MSG + (uint32_t) variant * 4u, msgId);
    addMsg(msgId, name);
}
// The measured live Free Battle / Training lineup shape: Goku, Dr. Gero, Android #19, Saibaman.
static void buildNamedBattle(uint32_t base = BTL_BASE) {
    buildBattle(base);
    beginNameTables();
    setNameDef(0, 3, 0, 0, 1109, "Goku");
    setNameDef(1, 104, 57, 1, 1147, "Dr. Gero");
    setNameDef(2, 103, 56, 2, 1146, "Android #19");
    setNameDef(3, 79, 37, 3, 1132, "Saibamen");
}

int main(void) {
    oga::Host h{};
    h.read8 = r8; h.read16 = r16; h.read32 = r32; h.speak = spk; h.log = lg;
    const oga::Adapter* a = &oga::kDbztt;

    // ---- 1. registry and metadata ----
    CHECK(strcmp(a->id, "dbztt") == 0, "id is dbztt");
    CHECK(strcmp(a->game_code, "ULUS10537") == 0, "game code ULUS10537");
    CHECK(a->display_name && strstr(a->display_name, "Tenkaichi Tag Team") != nullptr, "display name");
    CHECK(oga::find_by_game_code("ULUS10537") == a, "registry finds dbztt by game code");
    CHECK(oga::find_by_game_code("ULUS10537extra") == nullptr, "full-string match, no prefix");
    CHECK(oga::find_by_game_code("ULUS10234") != a, "other PSP game is not dbztt");
    CHECK(a->coverage && *a->coverage, "coverage present");
    CHECK(a->notes && *a->notes, "notes present");
    CHECK(a->cue_snapshot != nullptr, "cue snapshot present");
    CHECK(strstr(a->coverage, "Battle teams") != nullptr, "coverage names the battle reader");

    // ---- 2. attach refuses until the live build is proven ----
    clearRam();
    CHECK(!oga::RD(), "not ready before attach");
    CHECK(!oga::AT(&h), "empty RAM refused");
    CHECK(!oga::RD(), "not ready after refused attach");
    CHECK(NLOGGED > 0 && strstr(LOGGED[NLOGGED - 1], "fingerprint mismatch"), "logs fingerprint refusal");
    CHECK(!oga::AT(nullptr), "null host refused");

    setFingerprints();
    CHECK(oga::AT(&h), "matching build attaches");
    CHECK(oga::RD(), "ready after attach");
    CHECK(NLOGGED > 0 && strstr(LOGGED[NLOGGED - 1], "attached"), "logs attach");
    oga::DT();
    CHECK(!oga::RD(), "detach clears ready");

    clearRam(); setFingerprints(); put8(FP_UI_NAME + 5, 'X');
    CHECK(!oga::AT(&h), "corrupt UI name refused");
    clearRam(); setFingerprints(); put8(FP_UI_NAME, 0);
    CHECK(!oga::AT(&h), "truncated UI name refused");
    clearRam(); setFingerprints(); put16(FP_ROSTER + 2, 'X');
    CHECK(!oga::AT(&h), "corrupt roster text refused");
    clearRam(); setFingerprints(); put16(FP_ROSTER + 8, 1);
    CHECK(!oga::AT(&h), "roster terminator must be zero");

    // ---- 3. inactive phase and stale-data refusal ----
    clearRam(); setFingerprints();
    CHECK(oga::AT(&h), "attached for phase tests");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Not in a battle.") == 0, "first frame announces phase");
    oga::FR(); oga::FR();
    CHECK(NSPOKEN == 1, "same phase does not repeat");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Not in a battle.") == 0, "inactive WhereAmI");
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Not in a battle.") == 0, "inactive Status");

    // Stale HUD: a perfectly shaped fighter array with NO battle context is not a
    // battle (the last fight's values survive onto other screens).
    clearRam(); setFingerprints();
    setFighterAt(BTL_BASE, 0, 28690, 30000, 86060, 100000);
    setFighterAt(BTL_BASE, 1, 12840, 30000, 79920, 100000);
    setManager(BTL_BASE, 2);
    CHECK(oga::AT(&h), "attach for stale test");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Battle.") != 0 && strcmp(SPOKEN[0], "Not in a battle.") == 0,
          "stale array without a battle context is not a battle");

    // Context says fight, but no array exists: refuse, not a guessed battle.
    clearRam(); setFingerprints(); setCtx(4, 60);
    CHECK(oga::AT(&h), "attach for empty-slots test");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Battle.") != 0, "ctx fight with empty slots is refused");
    CHECK(strcmp(SPOKEN[0], "Not in a battle.") == 0, "empty slots read as not in a battle");

    // ---- 4. battle phase: teams, HP, roles, target, timer ----
    buildBattle();
    CHECK(oga::AT(&h), "attach for battle test");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 &&
          strcmp(SPOKEN[0],
                 "Battle. Your team: Fighter 1 and Fighter 2. Enemy team: Fighter 3 and Fighter 4. 60 seconds left.") == 0,
          "match start announces both teams and the timer");
    oga::FR();
    CHECK(NSPOKEN == 1, "battle start does not repeat");
    setCtx(4, 42);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(NSPOKEN == 1 &&
          strcmp(SPOKEN[0],
                 "Battle. Your team: Fighter 1, 96 percent, active. Fighter 2, 50 percent, partner. "
                 "Enemy team: Fighter 3, 95 percent. Fighter 4, 42 percent. "
                 "Locked on Fighter 3. Distance 200. 42 seconds left.") == 0,
          "WhereAmI: teams, percents, active/partner, lock target, distance, timer");
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(NSPOKEN == 1 &&
          strcmp(SPOKEN[0],
                 "Battle. Fighter 1, active: 29060 of 30000 health, 40040 of 100000 ki. "
                 "Fighter 2, partner: 15000 of 30000 health, 1000 of 100000 ki. "
                 "Fighter 3, enemy: 28690 of 30000 health, 86060 of 100000 ki. "
                 "Fighter 4, enemy: 12840 of 30000 health, 79920 of 100000 ki. "
                 "Locked on Fighter 3. Distance 200. 42 seconds left.") == 0,
          "Status: every fighter's exact health, ki and lock distance");
    // timer in WhereAmI is the live value, not the start value
    buildBattle();
    setCtx(4, 42);
    CHECK(oga::AT(&h), "re-attach for timer 42");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strstr(SPOKEN[0], "42 seconds left.") != nullptr, "live timer spoken");

    // ---- 4b. in-fight distance from the measured fighter positions (+0xB0) ----
    // Live-verified in PPSSPP Free Battle: slot 0 read 100,0,-100 and slot 2 read 300,0,-100
    // here, so |slot2 - slot0| = 200 units.
    buildBattle();
    setCtx(4, 42);
    CHECK(oga::AT(&h), "attach for distance tests");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strstr(SPOKEN[0], "Locked on Fighter 3. Distance 200.") != nullptr,
          "WhereAmI reads the lock-target distance from the fighter positions");
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Locked on Fighter 3. Distance 200.") != nullptr,
          "Status reads the lock-target distance");
    putf(BTL_BASE + 2 * FSTRIDE + 0xB0, 400.0f);          // target moves 300 -> 400
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Distance 300.") != nullptr, "distance follows the moved target");
    putf(BTL_BASE + 0xB0, 0.0f); putf(BTL_BASE + 0xB4, 0.0f); putf(BTL_BASE + 0xB8, 0.0f);
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Distance unreadable.") != nullptr,
          "zeroed active-fighter position refuses the distance");
    CHECK(strstr(SPOKEN[0], "Distance 300.") == nullptr && strstr(SPOKEN[0], "Distance 200.") == nullptr,
          "no stale numeric distance after a refusal");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strstr(SPOKEN[0], "Distance") == nullptr, "WhereAmI omits an unreadable distance");
    putf(BTL_BASE + 0xB0, NAN);
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Distance unreadable.") != nullptr, "NaN position refuses the distance");
    putf(BTL_BASE + 0xB0, 50000.0f); putf(BTL_BASE + 0xB4, 0.0f); putf(BTL_BASE + 0xB8, -100.0f);
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Distance unreadable.") != nullptr,
          "out-of-arena position refuses the distance");

    // ---- 4c. story-battle team-membership guard ----
    // Arrangement read live in a story battle: slots 0/1 at 0 HP with no position and
    // slots 2/3 alive. The target-derived rule would call the dead pair the player's
    // team; the guard must fail closed instead.
    buildBattle();
    setCtx(4, 42);
    setManager(BTL_BASE, 2);
    setFighterAt(BTL_BASE, 0, 0, 30000, 0, 100000);
    setFighterAt(BTL_BASE, 1, 0, 30000, 0, 100000);
    putf(BTL_BASE + 0xB0, 0.0f); putf(BTL_BASE + 0xB4, 0.0f); putf(BTL_BASE + 0xB8, 0.0f);
    putf(BTL_BASE + FSTRIDE + 0xB0, 0.0f); putf(BTL_BASE + FSTRIDE + 0xB4, 0.0f);
    putf(BTL_BASE + FSTRIDE + 0xB8, 0.0f);
    CHECK(oga::AT(&h), "attach for story-arrangement guard");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strstr(SPOKEN[0], "Teams not identified.") != nullptr,
          "story arrangement fails closed on the team sides");
    CHECK(strstr(SPOKEN[0], "Your team") == nullptr, "empty pair not named as the player team");
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "active") == nullptr && strstr(SPOKEN[0], "enemy") == nullptr,
          "Status withholds roles when the sides are unknown");
    // A wiped player pair that still holds measured positions (the Free Battle lose case)
    // keeps its sides: the guard is about the empty-slot arrangement, not a knockout.
    buildBattle();
    setCtx(4, 30);
    setFighterAt(BTL_BASE, 0, 0, 30000, 0, 100000);
    setFighterAt(BTL_BASE, 1, 0, 30000, 0, 100000);
    CHECK(oga::AT(&h), "attach for wiped pair with positions");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strstr(SPOKEN[0], "Your team: Fighter 1, 0 percent, active.") != nullptr,
          "positions keep the sides known after a player knockout");

    // ---- 4d. story-battle SPARSE array (live-captured 2026-12-25, Dragon Walker) ----
    // Story battle "Defeat Krillin!" (1v1): slots 0 and 2 populated, slots 1/3 empty
    // at 0/0 HP. Live: slot 0 Goku 20600/30000 ki 40000/100000, slot 2 CPU Krillin
    // 20000/20000 ki 56950/100000, manager target 2, timer 65535 (no limit), base
    // 0x08FAFF20. The old "two ADJACENT plausible slots" rule missed this array and
    // the reader said "Not in a battle".
    buildBattle();
    setCtx(4, 65535);
    setFighterAt(BTL_BASE, 0, 20600, 30000, 40000, 100000);
    put32(BTL_BASE + 0x70, 1);
    put32(BTL_BASE + FSTRIDE + 0x08, 0);
    put32(BTL_BASE + FSTRIDE + 0x14, 0); put32(BTL_BASE + FSTRIDE + 0x18, 0);
    put32(BTL_BASE + FSTRIDE + 0x20, 0); put32(BTL_BASE + FSTRIDE + 0x24, 0);
    setFighterAt(BTL_BASE, 2, 20000, 20000, 56950, 100000);
    put32(BTL_BASE + 2 * FSTRIDE + 0x70, 3);
    put32(BTL_BASE + 3 * FSTRIDE + 0x08, 0);
    put32(BTL_BASE + 3 * FSTRIDE + 0x14, 0); put32(BTL_BASE + 3 * FSTRIDE + 0x18, 0);
    put32(BTL_BASE + 3 * FSTRIDE + 0x20, 0); put32(BTL_BASE + 3 * FSTRIDE + 0x24, 0);
    setManager(BTL_BASE, 2);
    CHECK(oga::AT(&h), "attach for sparse story battle");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 &&
          strcmp(SPOKEN[0], "Battle. Your team: Fighter 1. Enemy team: Fighter 3. No time limit.") == 0,
          "sparse story array found: target-derived sides (player 0/1, enemy 2/3), no limit");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strstr(SPOKEN[0], "Your team: Fighter 1, 68 percent, active.") != nullptr &&
          strstr(SPOKEN[0], "Enemy team: Fighter 3, 100 percent.") != nullptr,
          "sparse story WhereAmI names the lone active fighter on each side");
    CHECK(strstr(SPOKEN[0], "Teams not identified.") == nullptr,
          "sparse story battle does not fail closed");
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Fighter 1, active: 20600 of 30000 health, 40000 of 100000 ki.") != nullptr &&
          strstr(SPOKEN[0], "Fighter 3, enemy: 20000 of 20000 health, 56950 of 100000 ki.") != nullptr,
          "sparse story Status reads both live slots");
    // A sparse array whose target is an EMPTY slot is not trusted as the battle array.
    setManager(BTL_BASE, 1);
    put32(BTL_BASE + 0x14, 0); put32(BTL_BASE + 0x18, 0);
    put32(BTL_BASE + 2 * FSTRIDE + 0x14, 0); put32(BTL_BASE + 2 * FSTRIDE + 0x18, 0);
    CHECK(oga::AT(&h), "attach for sparse array with empty target");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Not in a battle.") == 0,
          "sparse array with no live HP is refused");

    // The array MOVES between battles: the same reader finds it at another address.
    buildBattle(BTL_ALT);
    CHECK(oga::AT(&h), "attach for moved array");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strstr(SPOKEN[0], "Battle. Your team: Fighter 1, 96 percent") == SPOKEN[0],
          "array found at its moved address");
    // Same shape at a non-aligned offset in RAM still resolves to the chain start.
    buildBattle(0x0973D268u);
    CHECK(oga::AT(&h), "attach for misaligned-looking base");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strncmp(SPOKEN[0], "Battle. Your team: Fighter 1", 28) == 0,
          "scanner accepts a measured-shaped array at another address");

    // Teams derived from the lock target: target 0 means the player is pair 2/3.
    buildBattle();
    setFighterAt(BTL_BASE, 0, 20000, 30000, 50000, 100000);
    setFighterAt(BTL_BASE, 1, 10000, 30000, 50000, 100000);
    setFighterAt(BTL_BASE, 2, 30000, 30000, 50000, 100000);
    setFighterAt(BTL_BASE, 3, 29000, 30000, 50000, 100000);
    setManager(BTL_BASE, 0);
    CHECK(oga::AT(&h), "attach for target 0");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strstr(SPOKEN[0], "Your team: Fighter 3, 100 percent, active. Fighter 4, 96 percent, partner.") != nullptr,
          "target 0 flips the player pair to 2/3");
    CHECK(strstr(SPOKEN[0], "Enemy team: Fighter 1, 66 percent. Fighter 2, 33 percent.") != nullptr,
          "target 0 enemy pair is 0/1");
    CHECK(strstr(SPOKEN[0], "Locked on Fighter 1.") != nullptr, "locked on Fighter 1");

    // Invalid target: no sides claimed, neutral list still read.
    buildBattle();
    setManager(BTL_BASE, 9);
    CHECK(oga::AT(&h), "attach for invalid target");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strncmp(SPOKEN[0], "Battle. Fighter 1, 96 percent. Fighter 2, 50 percent.", 53) == 0,
          "invalid target speaks a neutral fighter list");
    CHECK(strstr(SPOKEN[0], "Teams not identified.") != nullptr, "invalid target says teams not identified");
    CHECK(strstr(SPOKEN[0], "Your team") == nullptr, "invalid target does not invent sides");
    CHECK(strstr(SPOKEN[0], "Locked on") == nullptr, "invalid target has no lock line");

    // Partner down wording in WhereAmI.
    buildBattle();
    setFighterAt(BTL_BASE, 1, 0, 30000, 0, 100000);
    CHECK(oga::AT(&h), "attach for partner down");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strstr(SPOKEN[0], "Fighter 2, partner down.") != nullptr, "partner down is stated");

    // --no time limit-- (Training's 65535)
    buildBattle();
    setCtx(4, 65535);
    CHECK(oga::AT(&h), "attach for unlimited timer");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strstr(SPOKEN[0], "No time limit.") != nullptr, "unlimited timer says no time limit");
    resetSaid(); oga::FR();
    CHECK(strstr(SPOKEN[0], "No time limit.") != nullptr, "match start says no time limit");
    setCtx(4, 0);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 0, "unlimited timer never says Time up on a 0 word");

    // ---- 5. combat cues ----
    buildBattle();
    CHECK(oga::AT(&h), "attach for cue tests");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1, "start line only on first battle frame");
    // Lock-on change.
    setManager(BTL_BASE, 3);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Locked on Fighter 4.") == 0, "lock-on change announced");
    // Damage bands, both sides.
    setFighterAt(BTL_BASE, 0, 14000, 30000, 40040, 100000);   // 46.7%
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Fighter 1 below half.") == 0, "below half band");
    setFighterAt(BTL_BASE, 0, 5000, 30000, 40040, 100000);    // 16.7%
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Fighter 1 critical.") == 0, "critical band");
    setFighterAt(BTL_BASE, 0, 0, 30000, 40040, 100000);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Fighter 1 knocked out.") == 0, "knockout band");
    setFighterAt(BTL_BASE, 1, 0, 30000, 0, 100000);           // partner
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Partner down.") == 0, "partner down cue");
    // Enemy KO.
    setFighterAt(BTL_BASE, 2, 0, 30000, 0, 100000);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Fighter 3 knocked out.") == 0, "enemy knockout");
    // Hysteresis: recovering above the band re-arms, but a value inside the
    // hysteresis zone does not re-announce.
    setFighterAt(BTL_BASE, 0, 20000, 30000, 40040, 100000);   // 66.7%, re-arms
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 0, "recovery does not speak");
    setFighterAt(BTL_BASE, 0, 15500, 30000, 40040, 100000);   // 51.7%
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 0, "above half stays silent");
    setFighterAt(BTL_BASE, 0, 14500, 30000, 40040, 100000);   // 48.3%
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Fighter 1 below half.") == 0, "band re-fires after recovery");

    // Ki bands for the active fighter.
    buildBattle();
    setFighterAt(BTL_BASE, 0, 30000, 30000, 100000, 100000);
    CHECK(oga::AT(&h), "attach for ki tests");
    resetSaid(); oga::FR();
    setFighterAt(BTL_BASE, 0, 30000, 30000, 15000, 100000);   // 15%
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Ki low.") == 0, "ki low");
    setFighterAt(BTL_BASE, 0, 30000, 30000, 0, 100000);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Ki empty.") == 0, "ki empty");
    setFighterAt(BTL_BASE, 0, 30000, 30000, 100000, 100000);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Ki full.") == 0, "ki full");
    // An enemy's ki change is not the active fighter's cue.
    setFighterAt(BTL_BASE, 2, 28690, 30000, 0, 100000);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 0, "enemy ki does not cue");

    // Timer milestones and Time up.
    buildBattle();
    CHECK(oga::AT(&h), "attach for timer test");
    resetSaid(); oga::FR();
    setCtx(4, 29);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "30 seconds left.") == 0, "30 second cue");
    setCtx(4, 9);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "10 seconds left.") == 0, "10 second cue");
    setCtx(4, 0);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Time up.") == 0, "time up cue");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 0, "timer cues do not repeat");

    // ---- 5b. pre-fight intro calls (ctx state 3 -> 4) ----
    buildBattle();
    setCtx(3, 60);
    CHECK(oga::AT(&h), "attach for intro");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Ready.") == 0, "state 3 speaks Ready");
    oga::FR();
    CHECK(NSPOKEN == 1, "Ready does not repeat");
    // No combat bands or timer speech during the intro, even with critical HP and a low timer.
    setFighterAt(BTL_BASE, 0, 1000, 30000, 0, 100000);
    setCtx(3, 4);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 0, "intro stays quiet on HP, ki and timer");
    // Fight begins: Fight! then the battle summary.
    setCtx(4, 60);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 2 && strcmp(SPOKEN[0], "Fight!") == 0 &&
          strcmp(SPOKEN[1],
                 "Battle. Your team: Fighter 1 and Fighter 2. Enemy team: Fighter 3 and Fighter 4. 60 seconds left.") == 0,
          "state 4 after intro speaks Fight! then the battle summary");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 0, "Fight! and the start line do not repeat");
    // Entering directly at state 4 (a save loaded mid-fight) has no intro calls.
    buildBattle();
    setCtx(4, 42);
    CHECK(oga::AT(&h), "attach for direct fight");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strncmp(SPOKEN[0], "Battle. Your team:", 18) == 0,
          "direct state 4 skips Ready and Fight");
    // Pause/resume never replays the intro.
    put32(BTL_BASE + 0x610, 8);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strncmp(SPOKEN[0], "Battle paused.", 14) == 0, "paused line");
    put32(BTL_BASE + 0x610, 0);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle resumed.") == 0, "resume has no Fight!");

    // ---- 6. pause menu and resume ----
    buildBattle();
    CHECK(oga::AT(&h), "attach for pause test");
    resetSaid(); oga::FR();
    put32(BTL_BASE + 0x610, 8);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0],
          "Battle paused. Continue Battle, View Skill Data, CPU, Reset standing location, "
          "Re-select Character, Return to Main Menu.") == 0,
          "pause entry names the pause menu (no ui root: no cursor row)");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strncmp(SPOKEN[0], "Battle paused.", 13) == 0, "WhereAmI while paused");
    put32(BTL_BASE + 0x610, 0);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle resumed.") == 0, "resume is announced once");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 0, "resume does not repeat");

    // ---- 7. result screen: WIN and LOSE with the printed stats ----
    buildBattle();
    // LOSE record (live values from the Free Battle result screen).
    setCtx(7, 0);
    setResult(false, 39, 7, 9050, 11209, 112, 3079);
    CHECK(oga::AT(&h), "attach for lose result");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 &&
          strcmp(SPOKEN[0],
                 "Result. You lose. Health 39 percent. Max damage 9050. Max hits 7. "
                 "Total score 11209. Points 112, total 3079.") == 0,
          "LOSE result line with printed stats");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 0, "result does not repeat");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strncmp(SPOKEN[0], "Result. You lose.", 17) == 0, "WhereAmI on result");
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Total score 11209") != nullptr, "Status on result");

    // WIN record.
    setResult(true, 94, 5, 3250, 12925, 129, 3208);
    CHECK(oga::AT(&h), "attach for win result");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 &&
          strcmp(SPOKEN[0],
                 "Result. You win. Health 94 percent. Max damage 3250. Max hits 5. "
                 "Total score 12925. Points 129, total 3208.") == 0,
          "WIN result line with printed stats");
    // Invalid outcome code refuses the result and does not guess WIN/LOSE.
    put32(REC + 0x168, 0x10); put32(REC + 0x1A4, 0x10);
    CHECK(oga::AT(&h), "attach for bad outcome");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strstr(SPOKEN[0], "You win") == nullptr && strstr(SPOKEN[0], "You lose") == nullptr,
          "bad outcome code never guesses a winner");
    // Result state with an unreadable record.
    clearRam(); setFingerprints(); setCtx(7, 0);
    CHECK(oga::AT(&h), "attach for unreadable result");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Result. You lose.") != 0 && strcmp(SPOKEN[0], "Result data unreadable.") == 0,
          "result state with no record refuses");

    // ---- 8. Dragon Walker field phase ----
    // The predicate is the field screen layer (liveness) AND the validated player entity
    // position (world manager -> +0x78 -> vtable 0x08AEA6C0 -> +0x14, bounded). Without
    // the layer the entity alone is NOT field; without the entity the field layer refuses.
    clearRam(); setFingerprints(); setFieldPos(1565.0f, -13.0f, 1153.0f);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Not in a battle.") == 0,
          "a valid player entity without the field screen layer is not field");
    clearRam(); setFingerprints(); setFieldLayer(); setFieldPos(1565.0f, -13.0f, 1153.0f);
    h.now_ms = 1000;
    CHECK(oga::AT(&h), "attach for field");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Dragon Walker.") == 0, "field entry announced");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(NSPOKEN == 1 &&
          strcmp(SPOKEN[0], "Dragon Walker. Position X 1565, Y minus 13, Z 1153. Not moving.") == 0,
          "field WhereAmI names the player entity position and that the player is not moving");
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(NSPOKEN == 1 &&
          strcmp(SPOKEN[0], "Dragon Walker. Position X 1565, Y minus 13, Z 1153. Not moving. "
                 "Field HUD not readable.") == 0,
          "field Status speaks the player entity position and the HUD refusal");
    // Field HUD numbers and objective bearing (live layout): WhereAmI and Status speak them.
    // setObjective repositions the player entity, so re-attach to reset the heading anchor.
    setFieldHud(30000, 30000, 200, 200, 2, 0, 1);
    setObjective(1, 1200.0f, 800.0f, 1000.0f, 1000.0f);
    CHECK(oga::AT(&h), "re-attach at the objective fixture player position");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(NSPOKEN == 1 &&
          strcmp(SPOKEN[0], "Dragon Walker. Position X 1000, Y 0, Z 1000. Not moving. "
                 "Health 30000 of 30000. Ki 200 of 200. Senzu 2. Union stock 0. "
                 "Objective 283 units northeast.") == 0,
          "field WhereAmI speaks the player entity position, live HUD numbers and the objective bearing");
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(NSPOKEN == 1 && strstr(SPOKEN[0], "Health 30000 of 30000. Ki 200 of 200. Senzu 2. "
                 "Union stock 0. Objective 283 units northeast.") != nullptr,
          "field Status speaks the same HUD numbers and objective");
    // The compass word follows the bearing: due east and south-east.
    setObjective(1, 1200.0f, 1000.0f, 1000.0f, 1000.0f);
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Objective 200 units east.") != nullptr, "objective bearing east");
    setObjective(1, 1200.0f, 1200.0f, 1000.0f, 1000.0f);
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Objective 283 units southeast.") != nullptr, "objective bearing southeast");
    // Objective marker inactive -> no objective line (and no refusal on Status).
    setObjective(0, 1200.0f, 800.0f, 1000.0f, 1000.0f);
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Objective") == nullptr, "inactive objective marker is silent");
    // Marker active but the player entity chain is broken -> honest refusal on Status:
    // position and objective cannot be proven, so the proven HUD numbers stay alone.
    setObjective(1, 1200.0f, 800.0f, 1000.0f, 1000.0f);
    put32(F_PLAYER + 0x08u, 0x0BADBAD0u);
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Position unreadable.") != nullptr &&
          strstr(SPOKEN[0], "Health 30000") != nullptr &&
          strstr(SPOKEN[0], "Objective") == nullptr,
          "broken player entity refuses position and withholds the objective but keeps HUD numbers");
    // Marker position out of bounds -> refusal too.
    setObjective(1, 99999.0f, 800.0f, 1000.0f, 1000.0f);
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Objective unreadable.") != nullptr, "implausible marker refuses");
    // HUD chain failures: active flag cleared, or a gauge current above its maximum.
    setObjective(1, 1200.0f, 800.0f, 1000.0f, 1000.0f);
    setFieldHud(30000, 30000, 200, 200, 2, 0, 0);
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Field HUD not readable.") != nullptr &&
          strstr(SPOKEN[0], "Health") == nullptr, "inactive 1P panel refuses the HUD numbers");
    setFieldHud(30000, 30000, 200, 200, 2, 0, 1);
    put32(F_HUD_OUTER + 0x3C0u + 0x08u, 300);   // ki current > max (200)
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Field HUD not readable.") != nullptr, "ki above max refuses the HUD");
    setFieldHud(30000, 30000, 200, 200, 2, 0, 1);
    put32(F_HUD_MGR + 0x40u, 0x0BADBAD0u);       // manager vtable wrong
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Field HUD not readable.") != nullptr, "wrong manager vtable refuses");
    // Field pause / See-a-Map overlay (live d5_pause / d6_map): the old 0x08B6A08C triple
    // is garbage there, but the player entity and HUD/objective stay valid, so the honest
    // answer is the true player position plus the proven HUD/objective numbers.
    clearRam(); setFingerprints(); setFieldLayer();
    putf(FIELD_POS, 0.0f); putf(FIELD_POS + 4u, 0.0f); putf(FIELD_POS + 8u, -2305844658481135616.0f);
    setFieldHud(30000, 30000, 200, 200, 2, 0, 1);
    setObjective(1, 1200.0f, 800.0f, 1000.0f, 1000.0f);
    CHECK(oga::AT(&h), "attach for field pause with HUD");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0],
          "Dragon Walker. Position X 1000, Y 0, Z 1000. Not moving. "
          "Health 30000 of 30000. Ki 200 of 200. Senzu 2. Union stock 0. "
          "Objective 283 units northeast.") == 0,
          "field pause reports the valid player entity position and proven HUD/objective");
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(NSPOKEN == 1 && strstr(SPOKEN[0], "Position X 1000, Y 0, Z 1000.") != nullptr &&
          strstr(SPOKEN[0], "Health 30000 of 30000") != nullptr, "field pause Status too");
    // Restore the original live-triple fixture for the following heading tests.
    clearRam(); setFingerprints(); setFieldLayer(); setFieldPos(1565.0f, -13.0f, 1153.0f);
    CHECK(oga::AT(&h), "re-attach field for heading tests");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Dragon Walker.") == 0, "field re-entry announced");
    // Heading: 15+ units of displacement commits a heading; map axes x east, z south.
    resetSaid(); setFieldPos(1585.0f, -13.0f, 1153.0f); h.now_ms += 100; oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Moving east.") == 0, "east displacement speaks Moving east.");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(NSPOKEN == 1 && strstr(SPOKEN[0], "Moving east.") != nullptr, "WhereAmI repeats the live heading");
    // A heading change 100 ms later stays silent (the hysteresis: no chattering while turning).
    resetSaid(); setFieldPos(1585.0f, -13.0f, 1125.0f); h.now_ms += 100; oga::FR();
    CHECK(NSPOKEN == 0, "a direction change inside the 1.5 s guard stays silent");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(NSPOKEN == 1 && strstr(SPOKEN[0], "Moving north.") != nullptr,
          "WhereAmI already reports the new live heading");
    // Still inside the 1.5 s window: heading stays live, no speech.
    resetSaid(); h.now_ms += 800; oga::FR();
    CHECK(NSPOKEN == 0, "fresh heading stays quiet while flying");
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Moving north.") != nullptr, "heading still live within the window");
    // After the guard: a fresh >=60 degree turn announces once.
    resetSaid(); h.now_ms += 700; setFieldPos(1585.0f, -13.0f, 1155.0f); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Moving south.") == 0,
          "a real turn after the guard speaks the new direction once");
    // Past the window with too little movement: stale, spoken as stale, then Stopped.
    resetSaid(); h.now_ms += 1600; oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Stopped.") == 0, "heading going stale speaks Stopped.");
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(strstr(SPOKEN[0], "Direction stale. Move to refresh.") != nullptr,
          "stale heading is named stale, not repeated with confidence");
    // Field screen with the player entity chain broken (transition / leaving the field):
    // position is refused honestly; the layer vtable alone never classifies the field.
    clearRam(); setFingerprints(); setFieldLayer();
    CHECK(oga::AT(&h), "attach for field without a player entity");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Dragon Walker. Position unreadable.") == 0,
          "field layer with no player entity refuses position");
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Dragon Walker. Position unreadable.") == 0,
          "field entity refusal on Status too");
    // Each link of the entity chain fails closed: world manager pointer, player pointer,
    // class vtable, and the bounded position check.
    clearRam(); setFingerprints(); setFieldLayer(); setFieldPos(1565.0f, -13.0f, 1153.0f);
    put32(F_WORLD_MGR_PTR, 0);
    CHECK(oga::AT(&h), "attach for missing world manager");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Dragon Walker. Position unreadable.") == 0,
          "missing world manager pointer refuses position");
    clearRam(); setFingerprints(); setFieldLayer(); setFieldPos(1565.0f, -13.0f, 1153.0f);
    put32(F_WORLD_MGR + 0x78u, 0);
    CHECK(oga::AT(&h), "attach for missing player entity");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Dragon Walker. Position unreadable.") == 0,
          "missing player entity pointer refuses position");
    clearRam(); setFingerprints(); setFieldLayer(); setFieldPos(1565.0f, -13.0f, 1153.0f);
    put32(F_PLAYER + 0x08u, 0x0BADBAD0u);
    CHECK(oga::AT(&h), "attach for wrong entity vtable");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Dragon Walker. Position unreadable.") == 0,
          "wrong player entity vtable refuses position");
    // The old 0x08B6A08C triple is diagnostic only: a plausible legacy triple with no
    // player entity is refused, and a garbage legacy triple never hides a valid entity
    // (live d5_pause / live_c2 / live_c3 had exactly that combination).
    clearRam(); setFingerprints(); setFieldLayer();
    putf(FIELD_POS, 1568.0f); putf(FIELD_POS + 4u, -6.0f); putf(FIELD_POS + 8u, 1148.0f);
    CHECK(oga::AT(&h), "attach for plausible legacy triple only");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Dragon Walker. Position unreadable.") == 0,
          "a plausible legacy 0x08B6A08C triple with no player entity is refused");
    clearRam(); setFingerprints(); setFieldLayer(); setFieldPos(1231.5f, 0.0f, 950.0f);
    putf(FIELD_POS, 1.5e-36f); putf(FIELD_POS + 4u, 1592.0f); putf(FIELD_POS + 8u, 50944.0f);
    CHECK(oga::AT(&h), "attach for garbage legacy triple with valid entity");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Dragon Walker. Position X 1232, Y 0, Z 950. Not moving.") == 0,
          "garbage legacy triple does not hide the validated player entity position");
    // Off-field invalid entity (no field layer) is not field.
    clearRam(); setFingerprints();
    setFieldPos(0.0f, -2199023255552.0f, -9087579324416.0f);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Not in a battle.") == 0, "exponent garbage entity is not field");
    clearRam(); setFingerprints(); setFieldLayer();
    setFieldPos(NAN, 1.0f, 1153.0f);
    CHECK(oga::AT(&h), "attach for NaN field");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Dragon Walker. Position unreadable.") == 0, "NaN player position refuses on the field screen");
    // The camera-basis constant (-512, -32, -128) is never a world position.
    clearRam(); setFingerprints(); setFieldLayer(); setFieldPos(-512.0f, -32.0f, -128.0f);
    CHECK(oga::AT(&h), "attach for camera constant");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Dragon Walker. Position unreadable.") == 0,
          "camera-basis constant is rejected");
    // A field TRANSITION was captured live reading (0, 1592, 50944): garbage that the old
    // bounds accepted. Both horizontal axes must be non-tiny and y bounded.
    clearRam(); setFingerprints(); setFieldLayer(); setFieldPos(1.5e-36f, 1592.0f, 50944.0f);
    CHECK(oga::AT(&h), "attach for transition garbage");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Dragon Walker. Position unreadable.") == 0,
          "transition garbage (0, 1592, 50944) is refused");
    clearRam(); setFingerprints(); setFieldLayer(); setFieldPos(1565.0f, 5000.0f, 1153.0f);
    CHECK(oga::AT(&h), "attach for high-y garbage");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Dragon Walker. Position unreadable.") == 0,
          "y outside the altitude bound is refused");
    // Main menu state seen live: layer is the main menu, player entity reads garbage.
    clearRam(); setFingerprints();
    put32(FIELD_LAYER_PTR, FIELD_LAYER); put32(FIELD_LAYER + 0x40u, 0x08A84748u);
    setFieldPos(0.0f, 0.0f, -2.5554538e38f);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Not in a battle.") == 0, "main menu with garbage player entity is not field");

    // ---- 9. legacy menu sentinel and precedence ----
    clearRam(); setFingerprints();
    setLegacySlot(0, 1065353216u, 1065353216u, 0, 0);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Menu.") == 0, "float 1.0 legacy array is the menu sentinel");
    clearRam(); setFingerprints();
    setLegacySlot(0, 40000, 30000, 0, 0);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Screen not recognized.") == 0, "cur > max is not a battle");
    clearRam(); setFingerprints(); setLegacySlot(0, 7, 9, 1, 0);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Screen not recognized.") == 0, "tiny non-zero slots are not a battle");
    // A real battle context takes precedence over the legacy sentinel.
    buildBattle();
    setLegacySlot(0, 1065353216u, 1065353216u, 0, 0);
    CHECK(oga::AT(&h), "attach for precedence test");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strncmp(SPOKEN[0], "Battle.", 7) == 0, "battle context beats the legacy sentinel");

    // ---- 10. menu refusals ----
    {
        const oga::Command menus[4] = { oga::Command::MenuNext, oga::Command::MenuPrev,
                                        oga::Command::MenuLeft, oga::Command::MenuRight };
        for (int i = 0; i < 4; i++) {
            resetSaid(); oga::CM(menus[i]);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
                  "menu command refuses in words");
        }
    }

    // ---- 11. DumpState goes to the log only ----
    buildBattle();
    putf(FIELD_POS, -2199023255552.0f);
    putf(FIELD_ALT, 1565.0f); putf(FIELD_ALT + 4, -13.0f); putf(FIELD_ALT + 8, 1153.0f);
    CHECK(oga::AT(&h), "attach for dump");
    resetSaid(); NLOGGED = 0;
    oga::CM(oga::Command::DumpState);
    CHECK(NSPOKEN == 0, "DumpState silent");
    CHECK(NLOGGED == 10, "DumpState writes phase, four slots, stats, field, HUD and story lines");
    CHECK(NLOGGED > 8 && strstr(LOGGED[8], "DBZTT fieldhud valid=0") &&
          strstr(LOGGED[8], "objState=0"), "dump field HUD/objective line");
    CHECK(NLOGGED > 9 && strstr(LOGGED[9], "DBZTT story state=0"), "dump story line");
    CHECK(NLOGGED > 0 && strstr(LOGGED[0], "phase=battle") && strstr(LOGGED[0], "fingerprint=1") &&
          strstr(LOGGED[0], "base=0x0973CF20") && strstr(LOGGED[0], "target=2") && strstr(LOGGED[0], "sides=1"),
          "dump phase/base/target line");
    CHECK(NLOGGED > 1 && strstr(LOGGED[1], "slot[0] cur=29060 max=30000 ki=40040 kiMax=100000 populated=1"),
          "dump slot line");
    CHECK(NLOGGED > 4 && strstr(LOGGED[2], "slot[1]") && strstr(LOGGED[3], "slot[2]") && strstr(LOGGED[4], "slot[3]"),
          "dump slot numbering");
    CHECK(NLOGGED > 6 && strstr(LOGGED[6], "player=0.00 0.00 0.00 entityOk=0") &&
          strstr(LOGGED[6], "legacy 0x08B6A08C=-2199023255552.00 0.00 0.00") &&
          strstr(LOGGED[6], "alt 0x08B69E0C=1565.00 -13.00 1153.00"),
          "dump field player-entity and legacy diagnostic lines");
    CHECK(NLOGGED > 7 && strstr(LOGGED[7], "fieldgate screen=0 live=0"), "dump field gate line");

    // ---- 12. detach and re-attach ----
    resetSaid(); oga::DT();
    CHECK(!oga::RD(), "detached not ready");
    oga::CM(oga::Command::WhereAmI);
    CHECK(NSPOKEN == 0, "detached command is silent");
    CHECK(oga::AT(&h), "re-attach");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strncmp(SPOKEN[0], "Battle.", 7) == 0, "entry announcement fires again after re-attach");

    // ---- 13. the command speaks through the announcement queue when present ----
    {
        static char QSPOKEN[16][128]; static int NQ = 0;
        struct QCtx { int dummy; } qctx{};
        auto qspeak = [](void*, const char* s, bool, uint32_t) { if (NQ < 16) snprintf(QSPOKEN[NQ++], 128, "%s", s); };
        oga::AnnounceSink sink{};
        sink.speak = qspeak;
        sink.log = nullptr;
        sink.ctx = &qctx;
        oga::AnnounceConfig cfg{};
        cfg.host_reports_done = false;
        cfg.est_base_ms = 1;
        cfg.est_ms_per_byte = 0;
        oga::AnnounceQueue* q = oga::announce_create(sink, cfg);
        CHECK(q != nullptr, "queue created");
        if (q) {
            oga::Host hq = h;
            hq.announce_q = q;
            hq.now_ms = 1000;
            buildBattle();
            CHECK(oga::AT(&hq), "attach with queue host");
            oga::CM(oga::Command::WhereAmI);
            for (int t = 0; t < 400 && NQ == 0; t++) {
                hq.now_ms += 5;
                oga::announce_tick(q, hq.now_ms);
            }
            CHECK(NQ >= 1 && strstr(QSPOKEN[0], "Battle. Your team: Fighter 1, 96 percent") == QSPOKEN[0],
                  "WhereAmI reaches the queue sink");
            oga::DT();
            oga::announce_destroy(q);
        }
    }

    // ---- 14. menu readers (measured live in PPSSPP; docs/research/dbztt-menus.md) ----
    {
        // Main Menu: layer -> ctx -> row (+0x70) and the 5-slot scroll window (+0x74).
        // Fixture helper: put a Main Menu state in synthetic RAM.
        auto buildMainMenu = [](int row, int selIndex) {
            uint32_t layer = 0x08E33A00u, ctx = 0x08FE7100u;
            put32(0x08B63CD8u, layer);
            put32(layer + 0x40, 0x08A84748u);
            put32(layer + 0x14, ctx);
            int top = selIndex - row;
            if (top < 0) top = 0;
            put32(ctx + 0x70, (uint32_t) row);
            for (int i = 0; i < 5; i++) put32(ctx + 0x74 + i * 4, (uint32_t) (top + i));
        };
        clearRam(); setFingerprints(); buildMainMenu(0, 0);
        CHECK(oga::AT(&h), "attach for main menu");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Main Menu. Dragon Walker, 1 of 7.") == 0,
              "main menu entry names the row");
        buildMainMenu(1, 1); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle Selection.") == 0,
              "main menu row change speaks the row only");
        buildMainMenu(3, 3); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Multiplayer.") == 0, "main menu row 4");
        buildMainMenu(3, 4); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Customize.") == 0,
              "main menu scrolled window resolves the item index");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Main Menu. Customize, 5 of 7.") == 0,
              "menu key re-reads the main menu row");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Main Menu. Customize, 5 of 7.") == 0,
              "WhereAmI on the main menu");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "main menu does not repeat");
        // A non-consecutive window is not a main menu (refuses).
        clearRam(); setFingerprints();
        put32(0x08B63CD8u, 0x08E33A00u);
        put32(0x08E33A00u + 0x40, 0x08A84748u);
        put32(0x08E33A00u + 0x14, 0x08FE7100u);
        put32(0x08FE7100u + 0x70, 0);
        put32(0x08FE7100u + 0x74, 0); put32(0x08FE7100u + 0x78, 1); put32(0x08FE7100u + 0x7C, 2);
        put32(0x08FE7100u + 0x80, 9); put32(0x08FE7100u + 0x84, 4);
        CHECK(oga::AT(&h), "attach for bad window");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strcmp(SPOKEN[0], "Not in a battle.") == 0, "non-consecutive scroll window is not a main menu");

        // 1P pause menu: ui root + 0x7C0 cursor (6 rows), battle still live (state 4).
        buildBattle();
        put32(UI_PTR, UI);
        put32(UI + 0x7C0, 0);
        put32(BTL_BASE + 0x610, 8);
        CHECK(oga::AT(&h), "attach for pause cursor");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle paused. Continue Battle, 1 of 6.") == 0,
              "pause entry names the cursor row");
        put32(UI + 0x7C0, 5); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Return to Main Menu.") == 0,
              "pause cursor row change");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle paused. Return to Main Menu, 6 of 6.") == 0,
              "pause WhereAmI names the row");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle paused. Return to Main Menu, 6 of 6.") == 0,
              "pause menu key re-reads the row");
        put32(UI + 0x7C0, 9); resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
              "an out-of-range pause cursor refuses instead of guessing");
        // The pause list length is live at ui+0x7C8: Free Battle pause has 4 rows (Continue,
        // View Skill Data, Re-select Character, Return to Main Menu), a story battle pause 3
        // (no Re-select), Training 6. 0 or out of range keeps the legacy six-row list.
        buildBattle();
        put32(UI_PTR, UI);
        put32(UI + 0x7C8, 4);
        put32(UI + 0x7C0, 0);
        put32(BTL_BASE + 0x610, 8);
        CHECK(oga::AT(&h), "attach for free battle pause rows");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle paused. Continue Battle, 1 of 4.") == 0,
              "free battle pause entry names its 4-row list");
        put32(UI + 0x7C0, 2); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Re-select Character.") == 0,
              "free battle pause row 3 is Re-select Character");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle paused. Re-select Character, 3 of 4.") == 0,
              "free battle pause WhereAmI maps the row index");
        put32(UI + 0x7C0, 3); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Return to Main Menu.") == 0,
              "free battle pause row 4 is Return to Main Menu");
        put32(UI + 0x7C8, 3); put32(UI + 0x7C0, 2);
        CHECK(oga::AT(&h), "attach for story battle pause rows");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle paused. Return to Main Menu, 3 of 3.") == 0,
              "story battle pause has 3 rows (no Re-select Character)");
        put32(UI + 0x7C8, 0); put32(UI + 0x7C0, 2);
        CHECK(oga::AT(&h), "attach for legacy pause rows");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle paused. CPU, 3 of 6.") == 0,
              "missing row count keeps the legacy six-row pause list");
        // Paused with no UI root: the phase line still names the rows, and the menu keys refuse.
        clearRam(); setFingerprints();
        put32(CTX_PTR, CTX); setCtx(4, 60);
        setFighterAt(BTL_BASE, 0, 29060, 30000, 40040, 100000);
        setFighterAt(BTL_BASE, 1, 15000, 30000, 1000, 100000);
        setFighterAt(BTL_BASE, 2, 28690, 30000, 86060, 100000);
        setFighterAt(BTL_BASE, 3, 12840, 30000, 79920, 100000);
        setManager(BTL_BASE, 2);
        put32(BTL_BASE + 0x610, 8);
        CHECK(oga::AT(&h), "attach for pause without ui root");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0],
              "Battle paused. Continue Battle, View Skill Data, CPU, Reset standing location, "
              "Re-select Character, Return to Main Menu.") == 0,
              "pause without a readable cursor still names the rows");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
              "pause without a readable cursor refuses the menu key");

        // Post-battle menu: state 7, result record, ui+0x810 -> menu ctx, cursor at +0x6C.
        clearRam(); setFingerprints();
        put32(CTX_PTR, CTX); setCtx(7, 0);
        put32(UI_PTR, UI);
        setResult(false, 39, 7, 9050, 11209, 112, 3079);
        put32(UI + 0x810, 0x09A4F880u);
        put32(0x09A4F880u + 0x6C, 2);
        CHECK(oga::AT(&h), "attach for post-battle menu");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 2 && strncmp(SPOKEN[0], "Result. You lose.", 17) == 0 &&
              strcmp(SPOKEN[1], "Post-battle menu. Rearrange Team, 3 of 4.") == 0,
              "post-battle menu entry follows the result line");
        put32(0x09A4F880u + 0x6C, 3); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Return to Main Menu.") == 0,
              "post-battle cursor row change");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strncmp(SPOKEN[0], "Result. You lose.", 17) == 0 &&
              strstr(SPOKEN[0], "Post-battle menu. Return to Main Menu, 4 of 4.") != nullptr,
              "WhereAmI keeps the result and names the post-battle row");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Post-battle menu. Return to Main Menu, 4 of 4.") == 0,
              "post-battle menu key re-reads the row");
        put32(0x09A4F880u + 0x6C, 7); resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
              "out-of-range post-battle cursor refuses");

        // Character Select, Customize flow: static 0x08E33C9C -> ctx (moves),
        // mode +0x78, selection +0x90, custom-panel cursor +0x9C, player name +0x68.
        auto buildCustSelect = [](int mode, int sel, int customCur, const char* pname) {
            uint32_t layer = 0x08E33A00u, cs = 0x095A0500u;
            clearRam(); setFingerprints();
            put32(0x08B63CD8u, layer);
            put32(layer + 0x40, 0x08A8E1E8u);
            put32(layer + 0x14, 0x0959BB80u);
            put32(layer + 0x29Cu, cs);
            put32(cs + 0x78, (uint32_t) mode);
            put32(cs + 0x90, (uint32_t) sel);
            put32(cs + 0x9C, (uint32_t) customCur);
            put32(cs + 0x68, 0x08E33A74u);
            if (pname) pututf16(0x08E33A74u + 4u, pname); else put32(cs + 0x68, 0u);
            put32(layer + 0x2C0u, 0x0959BD00u);
            put32(0x0959BD00u + 0x90, 1);
        };
        buildCustSelect(1, 0, 0, "1111111111");
        CHECK(oga::AT(&h), "attach for customize roster");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0],
              "Character Select. Goku, 1 of 48, player 1111111111.") == 0,
              "roster entry names the character and the player name");
        buildCustSelect(1, 23, 0, "1111111111"); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Nappa.") == 0,
              "roster cursor change speaks the character name");
        buildCustSelect(1, 3, 0, "1111111111"); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Locked.") == 0,
              "a slot with no measured name speaks as locked");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Character Select. Locked, 4 of 48, player 1111111111.") == 0,
              "roster menu key re-reads the character");
        buildCustSelect(1, 26, 0, "1111111111"); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Zarbon.") == 0,
              "roster Zarbon");
        buildCustSelect(1, 47, 0, "1111111111"); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Locked.") == 0,
              "roster slot 48 (past the name table) speaks as locked");
        buildCustSelect(1, 0, 0, nullptr); resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strcmp(SPOKEN[0], "Not in a battle.") == 0, "roster without a readable player name refuses");
        // Custom panel (mode 4): 4 rows, cursor at +0x9C.
        buildCustSelect(4, 0, 2, "1111111111");
        CHECK(oga::AT(&h), "attach for custom panel");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Character Select, Custom. Customize 2, 3 of 4.") == 0,
              "custom panel entry names the row");
        buildCustSelect(4, 0, 3, "1111111111"); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Customize 3.") == 0, "custom panel row change");
        // Customize submenu: ctx 0x08E33CC0, active flag +0x90 == 4, cursor +0x8C (2 rows).
        buildCustSelect(0xFFFFFFFF, 0, 0, "1111111111");
        put32(0x0959BD00u + 0x90, 4); put32(0x0959BD00u + 0x8C, 1);
        CHECK(oga::AT(&h), "attach for customize submenu");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Customize. Item Shop, 2 of 2.") == 0,
              "customize submenu entry names the row");
        put32(0x0959BD00u + 0x8C, 0); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Customize Character.") == 0,
              "customize submenu row change");
        // Select Form / Select Color sub-panels: untracked, refuse in words.
        buildCustSelect(2, 0, 0, "1111111111");
        CHECK(oga::AT(&h), "attach for select form");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
              "select form announces itself as untracked");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
              "select form menu key refuses in words");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "untracked menu does not repeat");

        // Character Select, Training / Free Battle flow: layer vtable 0x08A8FEB8,
        // layer ctx +0xD0 -> state, state +0x14 -> grid ctx (mode +0x78, panel +0x8C,
        // selection +0x90, player name +0x68).
        auto buildLobbyFlow = [](int mode, int panel, int sel, const char* pname) {
            uint32_t layer = 0x08E33A80u, ctx0 = 0x08E33B00u, st = 0x097CDF40u, gc = 0x097CFA80u;
            clearRam(); setFingerprints();
            put32(0x08B63CD8u, layer);
            put32(layer + 0x40, 0x08A8FEB8u);
            put32(layer + 0x14, ctx0);
            put32(ctx0 + 0xD0, st);
            put32(st + 0x14, gc);
            put32(gc + 0x78, (uint32_t) mode);
            put32(gc + 0x8C, (uint32_t) panel);
            put32(gc + 0x90, (uint32_t) sel);
            put32(gc + 0x68, 0x097CFE80u);
            if (pname) pututf16(0x097CFE80u + 4u, pname); else put32(gc + 0x68, 0u);
        };
        buildLobbyFlow(0, 0, 0, "1111111111");
        CHECK(oga::AT(&h), "attach for team setup");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0],
              "Team Setup. 1P, panel 1 of 4, player 1111111111.") == 0,
              "team setup entry names the focused panel");
        buildLobbyFlow(0, 2, 0, "1111111111"); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "3P CPU.") == 0,
              "team setup panel change speaks the panel row");
        buildLobbyFlow(1, 1, 1, "1111111111");
        CHECK(oga::AT(&h), "attach for training roster");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0],
              "Character Select. Vegeta, 2 of 48, player 1111111111.") == 0,
              "training-flow roster grid reads the same name table");
        buildLobbyFlow(1, 1, 17, "1111111111"); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Videl.") == 0, "training-flow roster row change");
        buildLobbyFlow(2, 1, 0, "1111111111");
        put32(0x097CFA80u + 0x94u, 1);
        CHECK(oga::AT(&h), "attach for select form in lobby flow");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Select Form. Form 2.") == 0,
              "lobby-flow select form names the form cursor");
        put32(0x097CFA80u + 0x94u, 2); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Form 3.") == 0,
              "lobby-flow select form cursor change");
        put32(0x097CFA80u + 0x78u, 3); put32(0x097CFA80u + 0x98u, 1);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Select Color. Color 2.") == 0,
              "lobby-flow select color names the color");
        put32(0x097CFA80u + 0x98u, 4); resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
              "out-of-range color cursor refuses");
        // Select Form / Select Color sub-panels in the Customize flow are not reached
        // live: the screen still refuses honestly.
        buildCustSelect(2, 0, 0, "1111111111");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
              "customize-flow mode 2 is refused (not reached live)");
        buildCustSelect(3, 0, 0, "1111111111");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
              "customize-flow mode 3 is refused (not reached live)");
        // An unknown layer vtable is not a menu.
        clearRam(); setFingerprints();
        put32(0x08B63CD8u, 0x08E33A00u);
        put32(0x08E33A00u + 0x40, 0x08A00000u);
        CHECK(oga::AT(&h), "attach for unknown vtable");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
              "unknown screen keeps the general menu refusal");
    }

    // ---- 15. more menus: Option row, Battle Selection, Training menu, confirm dialog, Free Battle flow ----
    {
        uint32_t layer = 0x08E21000u, ctx = 0x08FE7140u;
        // Main Menu with 7 items: Option (6) is selectable, the window wraps.
        clearRam(); setFingerprints();
        put32(0x08B63CD8u, layer);
        put32(layer + 0x40, 0x08A84748u);
        put32(layer + 0x14, ctx);
        put32(ctx + 0x70, 1);
        put32(ctx + 0x74, 5); put32(ctx + 0x78, 6); put32(ctx + 0x7C, 0);
        put32(ctx + 0x80, 1); put32(ctx + 0x84, 2);
        CHECK(oga::AT(&h), "attach for option row");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Main Menu. Option, 7 of 7.") == 0,
              "main menu option row is the seventh item");

        // Out-of-range item index (7) refuses rather than wrapping on its own.
        put32(ctx + 0x70, 1);
        put32(ctx + 0x74, 6); put32(ctx + 0x78, 7); put32(ctx + 0x7C, 0);
        put32(ctx + 0x80, 1); put32(ctx + 0x84, 2);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "item index past the table refuses");

        // Battle Selection: vtable 0x08AA7298, cursor at layer+0x6C (3 rows).
        clearRam(); setFingerprints();
        put32(0x08B63CD8u, 0x08E21200u);
        put32(0x08E21200u + 0x40, 0x08AA7298u);
        put32(0x08E21200u + 0x6C, 1);
        CHECK(oga::AT(&h), "attach for battle selection");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle Selection. Survival, 2 of 3.") == 0,
              "battle selection entry names the row");
        put32(0x08E21200u + 0x6C, 2); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Score Ranking.") == 0, "battle selection row change");
        put32(0x08E21200u + 0x6C, 3); resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
              "out-of-range battle selection cursor refuses");

        // Training mode menu: the static context 0x08E33C00 inside the Training flow layer.
        clearRam(); setFingerprints();
        put32(0x08B63CD8u, 0x08E33A80u);
        put32(0x08E33A80u + 0x40, 0x08A8FEB8u);
        put32(0x08E33A80u + 0x14, 0x08E33B00u);
        put32(0x08E33B00u + 0xD0, 0x097CDF40u);
        put32(0x097CDF40u + 0x4C, 0xFFFFFFFFu);      // flow state marks the menu hidden on other screens
        put32(0x08E33C00u, 0x08A90748u);
        put32(0x08E33C00u + 0x64, 0x08E33B00u);
        put32(0x08E33C00u + 0x54, 0);
        CHECK(oga::AT(&h), "attach for training menu");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Training. Battle Guide, 1 of 2.") == 0,
              "training menu entry names the row");
        put32(0x08E33C00u + 0x54, 1); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Free Training.") == 0, "training menu row change");
        // Wrong back-link (stale context from another layer) refuses.
        put32(0x08E33C00u + 0x64, 0x08E33F00u); resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
              "stale training menu back-link refuses");
        put32(0x08E33C00u + 0x64, 0x08E33B00u);
        put32(0x097CDF40u + 0x4C, 0);                 // menu hidden: the roster chain owns the screen
        put32(0x097CDF40u + 0x14, 0x097CFA80u);
        put32(0x097CFA80u + 0x78, 1);
        put32(0x097CFA80u + 0x90, 2);
        put32(0x097CFA80u + 0x68, 0x097CFE80u);
        pututf16(0x097CFE80u + 4u, "1111111111");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Character Select. Vegeta (Scouter), 3 of 48, player 1111111111.") == 0,
              "dormant training menu does not mask the roster (flow-state marker)");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Character Select. Vegeta (Scouter), 3 of 48, player 1111111111.") == 0,
              "menu key reads the roster once the training menu is dormant");

        // Yes/No confirm dialog over a live battle: static 0x08B63D14 -> P, vtable P+0x40,
        // cursor P+0x7C (0 = Yes, 1 = No). The dialog wins over the pause flag.
        buildBattle();
        put32(0x08B63D14u, 0);
        CHECK(oga::AT(&h), "attach for confirm dialog");
        resetSaid(); oga::FR();            // the battle is already running: prime the battle watch
        put32(UI_PTR, UI); put32(BTL_BASE + 0x610, 8);
        put32(0x08B63D14u, 0x09C891C0u);
        put32(0x09C891C0u + 0x40, 0x08A763E8u);
        put32(0x09C891C0u + 0x7C, 1);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Confirm. Yes or No. No is selected.") == 0,
              "confirm dialog entry names the selected option");
        put32(0x09C891C0u + 0x7C, 0); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Yes.") == 0, "confirm dialog cursor change");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Confirm. Yes or No. Yes is selected.") == 0,
              "confirm dialog menu key re-reads the option");
        // Not the confirm vtable at P+0x40: the dialog is not claimed.
        put32(0x09C891C0u + 0x40, 0x08A74D00u); resetSaid(); oga::FR();
        CHECK(strncmp(SPOKEN[0], "Confirm.", 8) != 0, "other modal context is not the confirm dialog");
        // System message dialog (vtable 0x08A75898): live WLAN-off error at DIALOG_PTR with
        // title id +0x80 = 434 and body id +0x84 = 431 (mp_enter.bin, ULUS10537).
        {
            clearRam(); setFingerprints(); beginNameTables(); put8(MTABLE, 100);
            addMsg(434, "Communication error occurred.");
            addMsg(431, "The WLAN switch is turned off.  Please turn\nthe WLAN switch on to connect.");
            put32(0x08B63D14u, 0x09C891D0u);
            put32(0x09C891D0u + 0x40, 0x08A75898u);
            put32(0x09C891D0u + 0x80, 434);
            put32(0x09C891D0u + 0x84, 431);
            CHECK(oga::AT(&h), "attach for system message dialog");
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0],
                  "Message. Communication error occurred. The WLAN switch is turned off. Please turn the WLAN switch on to connect.") == 0,
                  "system message dialog reads title and body");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strncmp(SPOKEN[0], "Message. Communication error occurred.", 38) == 0,
                  "system message dialog re-reads on a menu key");
            put32(0x09C891D0u + 0x84, 9999);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Message. Communication error occurred.") == 0,
                  "system message dialog speaks the title alone when the body is unreadable");
            put32(0x09C891D0u + 0x80, 9998);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "system message dialog with no readable text refuses");
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "unreadable system message dialog refuses on entry too");
            put32(0x09C891D0u + 0x80, 434);
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strncmp(SPOKEN[0], "Message. Communication error occurred.", 38) == 0,
                  "system message dialog recovers when its title resolves again");
            put32(0x08B63D14u, 0);
        }

        // Free Battle flow: vtable 0x08A83C50, ctx = R32(layer+0x70), mode at +0x78.
        auto buildFreeFlow = [](int mode, int panel, int sel, int okcur) {
            clearRam(); setFingerprints();
            put32(0x08B63CD8u, 0x08E33B80u);
            put32(0x08E33B80u + 0x40, 0x08A83C50u);
            put32(0x08E33B80u + 0x70, 0x09624040u);
            put32(0x09624040u + 0x78, (uint32_t) mode);
            put32(0x09624040u + 0x8C, (uint32_t) panel);
            put32(0x09624040u + 0x90, (uint32_t) sel);
            put32(0x09624040u + 0xA0, (uint32_t) okcur);
        };
        buildFreeFlow(0, 0, 0, 0);
        CHECK(oga::AT(&h), "attach for free battle lobby");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Team Setup. 1P, panel 1 of 4.") == 0,
              "free battle lobby entry names the panel");
        buildFreeFlow(0, 2, 0, 0); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "3P CPU.") == 0, "free battle lobby panel change");
        buildFreeFlow(1, 2, 7, 0);
        CHECK(oga::AT(&h), "attach for free battle roster");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Character Select. Locked, 8 of 48.") == 0,
              "free battle roster names the cell (no player name in this flow)");
        buildFreeFlow(1, 2, 4, 0); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Kid Gohan.") == 0, "free battle roster row change");
        buildFreeFlow(5, 0, 4, 4);
        CHECK(oga::AT(&h), "attach for lobby ok screen");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Lobby. OK?, 5 of 5.") == 0,
              "lobby summary entry names OK?");
        buildFreeFlow(5, 0, 4, 0); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "1P.") == 0, "lobby summary row change");
        // LOBBY summary per-slot values (live: probe_lobby*.bin, ULUS10537): slot i at
        // layer+0xBC+i*0x6C (+0x00 raw UTF-16 player name, +0x40 team 0=A/1=B, +0x4C is-CPU,
        // +0x50 CPU level 0..4 -> message 506+level); variant i at layer+0x26C+i*0x18+4 ->
        // VAR_MSG message id (70 = random). Each row fails closed on its own.
        {
            auto setSlot = [](int i, uint32_t team, uint32_t cpu, uint32_t lvl, const char* name) {
                uint32_t s = 0x08E33B80u + 0xBCu + (uint32_t) i * 0x6Cu;
                put32(s + 0x40, team);
                put32(s + 0x4C, cpu);
                put32(s + 0x50, lvl);
                if (name) pututf16(s, name);
            };
            auto setVariant = [](int i, uint32_t v) {
                put32(0x08E33B80u + 0x26Cu + (uint32_t) i * 0x18u + 4u, v);
            };
            buildFreeFlow(5, 0, 4, 0);
            beginNameTables();
            addMsg(1109, "Goku");
            addMsg(1131, "Raditz");
            addMsg(506, "Very Weak"); addMsg(507, "Weak"); addMsg(508, "Normal");
            addMsg(509, "Strong"); addMsg(510, "Very Strong");
            put32(VAR_MSG + 0u * 4u, 1109);
            put32(VAR_MSG + 36u * 4u, 1131);
            setSlot(0, 0, 0, 2, "1111111111"); setVariant(0, 0);
            setSlot(1, 0, 1, 2, nullptr);      setVariant(1, 36);
            setSlot(2, 1, 1, 4, nullptr);      setVariant(2, 70);
            setSlot(3, 1, 1, 3, nullptr);      setVariant(3, 70);
            CHECK(oga::AT(&h), "attach for lobby summary values");
            put32(0x09624040u + 0xA0u, 0); resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Lobby. 1P. Goku, team A, player 1111111111, 1 of 5.") == 0,
                  "lobby summary names the human slot's fighter, team and full player name");
            put32(0x09624040u + 0xA0u, 1); resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "2P CPU. Raditz, team A, CPU Normal.") == 0,
                  "lobby summary names a CPU slot's fighter, team and level");
            put32(0x09624040u + 0xA0u, 2); resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "3P CPU. Random, team B, CPU Very Strong.") == 0,
                  "lobby summary reads a random CPU slot as Random");
            put32(0x09624040u + 0xA0u, 3); resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "4P CPU. Random, team B, CPU Strong.") == 0,
                  "lobby summary reads the fourth slot");
            put32(0x09624040u + 0xA0u, 4); resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "OK?.") == 0,
                  "lobby summary OK row carries no slot values");
            // Per-row refusals: each bad field drops only that row's values.
            put32(0x09624040u + 0xA0u, 1);
            setSlot(1, 2, 1, 2, nullptr);           // team out of range
            resetSaid(); oga::CM(oga::Command::WhereAmI);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Lobby. 2P CPU, 2 of 5.") == 0,
                  "lobby summary refuses a row whose team is out of range");
            setSlot(1, 0, 1, 7, nullptr);           // CPU level out of range
            resetSaid(); oga::CM(oga::Command::WhereAmI);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Lobby. 2P CPU, 2 of 5.") == 0,
                  "lobby summary refuses a row whose level is out of range");
            setSlot(1, 0, 1, 2, nullptr); setVariant(1, 61);   // variant with no message
            resetSaid(); oga::CM(oga::Command::WhereAmI);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Lobby. 2P CPU, 2 of 5.") == 0,
                  "lobby summary refuses a row whose variant has no name message");
            setVariant(1, 36); setSlot(1, 1, 1, 2, nullptr);
            setSlot(1, 0, 0, 2, nullptr);           // human row with no player name
            resetSaid(); oga::CM(oga::Command::WhereAmI);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Lobby. 2P CPU, 2 of 5.") == 0,
                  "lobby summary refuses a human row with no player name");
            setSlot(1, 0, 1, 2, nullptr);           // restored
            resetSaid(); oga::CM(oga::Command::WhereAmI);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Lobby. 2P CPU. Raditz, team A, CPU Normal, 2 of 5.") == 0,
                  "lobby summary recovers after restoring the row");
        }
        // Select Form / Select Color in the Free Battle flow: modes 2 and 3, cursors at
        // fc+0x94 (form) and fc+0x98 (color); measured live (dumps fm0..fm2, f_col).
        buildFreeFlow(2, 0, 0, 0);
        put32(0x09624040u + 0x94u, 0);
        CHECK(oga::AT(&h), "attach for free battle select form");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Select Form. Form 1.") == 0,
              "free battle select form entry names the form cursor");
        put32(0x09624040u + 0x94u, 2); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Form 3.") == 0,
              "free battle select form cursor change");
        put32(0x09624040u + 0x78u, 3); put32(0x09624040u + 0x98u, 1);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Select Color. Color 2.") == 0,
              "free battle select color names the color");
        put32(0x09624040u + 0x98u, 3); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Color 4.") == 0,
              "free battle select color cursor change");
        put32(0x09624040u + 0x94u, 6); put32(0x09624040u + 0x78u, 2);
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
              "out-of-range form cursor refuses");
        // MAP SELECT stage carousel: mode 7, static cursor 0x08E33E4C, 11 slots.
        buildFreeFlow(7, 0, 4, 0);
        put32(0x08E33E4Cu, 2);
        CHECK(oga::AT(&h), "attach for map select");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Map Select. Island, 3 of 11.") == 0,
              "map select entry names the stage");
        put32(0x08E33E4Cu, 5); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Planet Namek (Village).") == 0,
              "map select stage change");
        put32(0x08E33E4Cu, 7); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Locked stage.") == 0,
              "a stage slot with no measured name speaks as locked");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Map Select. Locked, 8 of 11.") == 0,
              "map select menu key re-reads the stage");
        put32(0x08E33E4Cu, 10); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Random.") == 0, "map select random stage");
        put32(0x08E33E4Cu, 11); resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
              "out-of-range stage cursor refuses");
        // MAP SELECT right-hand settings rows: mode 8 Time Limit, 10 Senzu Team A,
        // 11 Senzu Team B, 9 Music (measured by stepping up/down, dumps w0..w3, x0..x3, y0).
        buildFreeFlow(8, 0, 0, 0);
        CHECK(oga::AT(&h), "attach for map select settings");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Map Select settings. Time Limit: 60. Row 1 of 4.") == 0,
              "map select settings entry names Time Limit and its value");
        // Value changes while the row stays focused (live: fc+0xAC 0..4 -> 60..No time limit).
        put32(0x09624040u + 0xACu, 4); resetSaid(); oga::CM(oga::Command::MenuRight);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Map Select settings. Time Limit: No time limit. Row 1 of 4.") == 0,
              "time limit value re-read from RAM");
        put32(0x09624040u + 0xACu, 9); resetSaid(); oga::CM(oga::Command::MenuRight);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Map Select settings. Time Limit. Value not readable. Row 1 of 4.") == 0,
              "out-of-range time limit value refuses");
        buildFreeFlow(10, 0, 0, 0); put32(0x09624040u + 0xB4u, 2); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Senzu Beans, Team A: 2.") == 0,
              "settings row change to Senzu Team A with its value");
        buildFreeFlow(11, 0, 0, 0); put32(0x09624040u + 0xB8u, 4); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Senzu Beans, Team B: 4.") == 0,
              "settings row change to Senzu Team B with its value");
        buildFreeFlow(9, 0, 0, 0); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Music. Value not readable.") == 0,
              "music row without a resolvable track title refuses its value");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Map Select settings. Music. Value not readable. Row 4 of 4.") == 0,
              "settings menu key re-reads the row");
        // Music with the track-title messages loaded (live: m4.bin index 3 = "4. Enigmatic Soul").
        {
            buildFreeFlow(9, 0, 0, 0);
            beginNameTables();
            put8(MTABLE, 100);
            addMsg(540, "Dragon Claw");
            addMsg(543, "Enigmatic Soul");
            put32(0x09624040u + 0xB0u, 0);
            CHECK(oga::AT(&h), "attach for music track titles");
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Map Select settings. Music: 1. Dragon Claw. Row 4 of 4.") == 0,
                  "music setting resolves the track title");
            put32(0x09624040u + 0xB0u, 3); resetSaid(); oga::CM(oga::Command::MenuRight);
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Map Select settings. Music: 4. Enigmatic Soul. Row 4 of 4.") == 0,
                  "music track index change re-reads the title");
            put32(0x09624040u + 0xB0u, 9); resetSaid(); oga::CM(oga::Command::MenuRight);
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Map Select settings. Music. Value not readable. Row 4 of 4.") == 0,
                  "music index past the 9-track table refuses its value");
            put32(0x09624040u + 0xB0u, 1); resetSaid(); oga::CM(oga::Command::MenuRight);
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Map Select settings. Music. Value not readable. Row 4 of 4.") == 0,
                  "music track with no message refuses its title");
        }
        // Dragon Walker chapter select: layer vtable 0x08AEE090 with the chapter ctx
        // (vtable 0x08AEDEA8) -> chapter number + resolved title; wrong/dead ctx refuses.
        {
            clearRam(); setFingerprints(); beginNameTables();
            put8(MTABLE, 100);
            addMsg(100, "Unknown Warrior from\nAnother Planet");
            put32(0x08B63CD8u, 0x08E33B80u);
            put32(0x08E33B80u + 0x40, 0x08AEE090u);
            put32(0x08E33B80u + 0x14, 0x09624040u);
            put32(0x09624040u + 0x40, 0x08AEDEA8u);
            put32(0x09624040u + 0xC0, 1);
            put32(0x09624040u + 0xCC, 100);
            CHECK(oga::AT(&h), "attach for dragon walker chapter");
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Dragon Walker chapter select. Chapter 1. Unknown Warrior from Another Planet.") == 0,
                  "dragon walker chapter names number and title");
            put32(0x09624040u + 0xC0, 5); put32(0x09624040u + 0xCC, 7777);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "dragon walker chapter with unresolvable title refuses");
            put32(0x09624040u + 0x40, 0x08AEDEA0u); resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "dragon walker screen with wrong ctx vtable refuses");
            put32(0x09624040u + 0x40, 0x08AEDEA8u);
            put32(0x09624040u + 0xC0, 0); put32(0x09624040u + 0xCC, 100);
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "dragon walker chapter number 0 refuses");
            put32(0x09624040u + 0xC0, 32);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "dragon walker chapter number past 31 refuses");
        }
        // Player name entry: layer vtable 0x08A90EF8, layer+0x10 ctx vtable 0x08A911A0,
        // typed name buffer +0xEC / length +0xF4 / capacity +0xE8. The grid cursor is
        // tracked from the host's pad echo (entry resets to top-left '1', axes wrap).
        {
            clearRam(); setFingerprints();
            put32(0x08B63CD8u, 0x08E33B80u);
            put32(0x08E33B80u + 0x40, 0x08A90EF8u);
            put32(0x08E33B80u + 0x10, 0x095A0500u);
            put32(0x095A0500u + 0x40, 0x08A911A0u);
            put32(0x095A0500u + 0x128, 32);
            put32(0x095A0500u + 0x12C, 0x095A1000u);
            put32(0x095A0500u + 0x134, 3);
            put16(0x095A1000u, 'A'); put16(0x095A1002u, 'B'); put16(0x095A1004u, 'C');
            CHECK(oga::AT(&h), "attach for player name entry");
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Player name entry. Name ABC. Key 1.") == 0,
                  "name entry announces the typed name and top-left key");
            resetSaid(); oga::CM(oga::Command::MenuRight);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "2.") == 0, "name entry right key echo");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "w.") == 0, "name entry down key echo (column kept)");
            resetSaid(); oga::CM(oga::Command::OskShift);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "W. Shift on.") == 0, "name entry shift key echo");
            resetSaid(); oga::CM(oga::Command::MenuLeft);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Q.") == 0, "name entry left key echo in shift table");
            // Typed buffer changed by the game -> the live name is re-spoken.
            put32(0x095A0500u + 0x134, 4); put16(0x095A1006u, 'D');
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Name ABCD.") == 0,
                  "name entry speaks the live buffer change");
            // Live shape (PPSSPP OSK): +0x134 stays the field's max length (10) while the
            // NUL-terminated text is shorter after a delete (live: 10 chars -> 8 on Circle).
            put32(0x095A0500u + 0x134, 10);
            pututf16(0x095A1000u, "11111111");
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Name 11111111.") == 0,
                  "name entry scans the buffer to its NUL instead of trusting the max length");
            resetSaid(); oga::CM(oga::Command::WhereAmI);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Player name entry. Name 11111111. Key Q.") == 0,
                  "name entry WhereAmI reads the shortened name and the echoed key");
            // More characters than the field's max length is not a valid name.
            pututf16(0x095A1000u, "11111111111");
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "name entry refuses a buffer longer than the field max length");
            pututf16(0x095A1000u, "ABCD"); put32(0x095A0500u + 0x134, 4);
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Player name entry. Name ABCD. Key 1.") == 0,
                  "name entry recovers after the buffer is valid again");
            resetSaid(); oga::CM(oga::Command::OskFinish);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Finished. Name ABCD.") == 0,
                  "name entry finish speaks the final name");
            // OskToggle (game toggle 3 / the Name entry button) re-reads the current
            // key and must NOT reset the echo cursor: the game's cursor is tracked
            // from the pad, and entry already reset it.
            resetSaid(); oga::CM(oga::Command::MenuRight);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "w.") == 0, "name entry moved to w");
            resetSaid(); oga::CM(oga::Command::OskToggle);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Player name entry. Name ABCD. Key w.") == 0,
                  "name entry toggle re-reads the tracked key");
            resetSaid(); oga::CM(oga::Command::MenuLeft);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "q.") == 0,
                  "name entry toggle leaves the cursor where the pad put it");
            // Wrong ctx vtable is not the name keyboard: Osk keys stay silent.
            put32(0x095A0500u + 0x40, 0x08A74858u); resetSaid(); oga::CM(oga::Command::OskFinish);
            CHECK(NSPOKEN == 0, "name entry echo ignores a non-name-entry screen");
            // A control code in the name buffer is not a name: the screen refuses.
            put32(0x095A0500u + 0x40, 0x08A911A0u);
            put16(0x095A1000u, 0x0007);
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "name entry refuses a non-printable name buffer");
            resetSaid(); oga::CM(oga::Command::MenuRight);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "name entry refuses to echo keys on the refused screen");
        }
        buildFreeFlow(12, 0, 0, 0);
        CHECK(oga::AT(&h), "attach for unknown map select mode");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
              "unknown map select mode refuses");
        buildFreeFlow(13, 0, 0, 0);
        CHECK(oga::AT(&h), "attach for unknown free battle mode");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
              "unknown free battle mode refuses");

        // Customize 1..3 / Distribute D-Points screens (mode 0xFFFFFFFF, custom-panel
        // cursor +0x9C = 0 Distribute, 1..3 Customize N). The stat gauges come from the
        // layer-relative stat panel (+0x2D0): widget +0x74 attack, +0x78 defense,
        // +0x7C technic; each widget maps its raw value through its pair table. The
        // D-points panel is layer +0x2C8 (+0x2C4 pool, +0x2C8 now, +0x2CA ability limit).
        auto buildCustomStat = [](int cc) {
            clearRam(); setFingerprints();
            uint32_t layer = 0x08E33A00u, cs = 0x095A0500u;
            put32(0x08B63CD8u, layer);
            put32(layer + 0x40, 0x08A8E1E8u);
            put32(layer + 0x14, 0x0959BB80u);
            put32(layer + 0x29Cu, cs);
            put32(cs + 0x78, 0xFFFFFFFFu);
            put32(cs + 0x9C, (uint32_t) cc);
            uint32_t dp = 0x0959C000u, sp = 0x0959C4C0u;
            put32(layer + 0x2C8u, dp);
            put32(layer + 0x2D0u, sp);
            put32(dp + 0x2B4u, 0);
            put32(dp + 0x2C4u, 4555);
            put16(dp + 0x2C8u, 0);
            put8(dp + 0x2CAu, 2);
            put32(0x08A7F708u, 0x08A80000u);
            put8(0x08A80000u + 0x4D0Du, 0);
            put16(0x08A764A0u, 10000);
            uint32_t wtab = 0x09630000u;
            uint32_t seg[4] = { 0x09631000u, 0x09631100u, 0x09631200u, 0x09631300u };
            uint32_t widgets[4] = { 0x09650000u, 0x09650020u, 0x09650040u, 0x09650060u };
            for (int i = 0; i < 4; i++) {
                put32(wtab + (uint32_t) i * 8u, (uint32_t) i);
                put32(wtab + (uint32_t) i * 8u + 4u, seg[i]);
                put32(widgets[i], seg[0]);
                put32(widgets[i] + 4u, wtab);
                put32(widgets[i] + 8u, 0x09641000u + (uint32_t) i * 0x100u);
                put32(widgets[i] + 0xCu, 4);
                put32(sp + 0x70u + (uint32_t) i * 4u, widgets[i]);
            }
        };
        buildCustomStat(3);
        put32(0x09650020u, 0x09631200u);   // attack = key 2
        put32(0x09650040u, 0x09631000u);   // defense = key 0
        put32(0x09650060u, 0x09631100u);   // technic = key 1
        CHECK(oga::AT(&h), "attach for customize stat screen");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0],
              "Customize 3. Attack 2, defense 0, technique 1. Ability limit 2. "
              "Character D-points 0 of 10000.") == 0,
              "customize stat screen speaks the gauge values, ability limit and D-points");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0],
              "Customize 3. Attack 2, defense 0, technique 1. Ability limit 2. "
              "Character D-points 0 of 10000.") == 0,
              "WhereAmI on the customize stat screen re-reads the values");
        buildCustomStat(0);
        CHECK(oga::AT(&h), "attach for distribute D-points screen");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0],
              "Distribute D-Points. D-points 4555. Ability limit 2. Character D-points 0 of 10000.") == 0,
              "distribute D-points screen speaks the pool, ability limit and D-points");
        // A gauge whose current value matches no pair refuses its value in words.
        buildCustomStat(2);
        put32(0x09650020u, 0);
        CHECK(oga::AT(&h), "attach for unreadable stat gauge");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strcmp(SPOKEN[0], "Customize 2. Stat values not readable.") == 0,
              "unreadable stat gauge refuses the values in words");
        // The old static CS/CU pointers are NOT consulted: a layer-relative context is
        // required, so a fixture that only fills the old static fails closed.
        buildCustomStat(3);
        put32(0x08E33C9C, 0x095A0500u);
        put32(0x08E33A00u + 0x29Cu, 0u);
        CHECK(oga::AT(&h), "attach for layer-relative refusal");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
              "a missing layer-relative cs ctx refuses (old static ignored)");
    }

    // ---- 16. fighter identity: names from the game's own character -> name chain ----
    {
        buildNamedBattle();
        CHECK(oga::AT(&h), "attach for named battle");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 &&
              strcmp(SPOKEN[0],
                     "Battle. Your team: Goku and Dr. Gero. Enemy team: Android #19 and Saibamen. 60 seconds left.") == 0,
              "match start names both teams from the game's defs");
        setCtx(4, 42);
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 1 &&
              strcmp(SPOKEN[0],
                     "Battle. Your team: Goku, 96 percent, active. Dr. Gero, 50 percent, partner. "
                     "Enemy team: Android #19, 95 percent. Saibamen, 42 percent. "
                     "Locked on Android #19. Distance 200. 42 seconds left.") == 0,
              "WhereAmI names every fighter and the lock target");
        resetSaid(); oga::CM(oga::Command::Status);
        CHECK(NSPOKEN == 1 &&
              strcmp(SPOKEN[0],
                     "Battle. Goku, active: 29060 of 30000 health, 40040 of 100000 ki. "
                     "Dr. Gero, partner: 15000 of 30000 health, 1000 of 100000 ki. "
                     "Android #19, enemy: 28690 of 30000 health, 86060 of 100000 ki. "
                     "Saibamen, enemy: 12840 of 30000 health, 79920 of 100000 ki. "
                     "Locked on Android #19. Distance 200. 42 seconds left.") == 0,
              "Status names every fighter with exact health and ki");

        // Cues carry the real names: lock target, bands, knockout, partner down.
        buildNamedBattle();
        CHECK(oga::AT(&h), "attach for named cues");
        resetSaid(); oga::FR();
        setManager(BTL_BASE, 3);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Locked on Saibamen.") == 0, "named lock-on change");
        setFighterAt(BTL_BASE, 0, 14000, 30000, 40040, 100000);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Goku below half.") == 0, "named below half");
        setFighterAt(BTL_BASE, 0, 5000, 30000, 40040, 100000);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Goku critical.") == 0, "named critical");
        setFighterAt(BTL_BASE, 0, 0, 30000, 40040, 100000);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Goku knocked out.") == 0, "named knockout");
        setFighterAt(BTL_BASE, 1, 0, 30000, 0, 100000);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Dr. Gero, partner down.") == 0, "named partner down cue");
        setFighterAt(BTL_BASE, 2, 0, 30000, 0, 100000);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Android #19 knocked out.") == 0, "named enemy knockout");

        // Result screen names both teams (the defs survive at state 7, measured live).
        buildNamedBattle();
        setCtx(7, 0);
        setResult(true, 94, 5, 3250, 12925, 129, 3208);
        CHECK(oga::AT(&h), "attach for named result");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 &&
              strcmp(SPOKEN[0],
                     "Result. You win. Your team: Goku and Dr. Gero. Enemy team: Android #19 and Saibamen. "
                     "Health 94 percent. Max damage 3250. Max hits 5. Total score 12925. Points 129, total 3208.") == 0,
              "result line names both teams");

        // DumpState logs the resolved names on the slot lines (diagnostics only).
        buildNamedBattle();
        CHECK(oga::AT(&h), "attach for named dump");
        resetSaid(); NLOGGED = 0;
        oga::CM(oga::Command::DumpState);
        CHECK(NSPOKEN == 0, "named dump stays silent");
        CHECK(NLOGGED == 10, "named dump keeps ten log lines");
        CHECK(NLOGGED > 1 && strstr(LOGGED[1], "name=Goku") && strstr(LOGGED[2], "name=Dr. Gero") &&
              strstr(LOGGED[3], "name=Android #19") && strstr(LOGGED[4], "name=Saibamen"),
              "dump slot lines carry the resolved names");

        // --- refusals: every link fails closed to Fighter N, never a guessed name ---
        // Unknown character id (past the 161-byte table).
        buildNamedBattle();
        put32(DEFS_AT + 2u * 0x40u + DEF_CHARID, 200);
        CHECK(oga::AT(&h), "attach for unknown char id");
        setCtx(4, 42);
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strstr(SPOKEN[0], "Enemy team: Fighter 3, 95 percent. Saibamen, 42 percent.") != nullptr,
              "unknown character id falls back to Fighter 3 only");
        CHECK(strstr(SPOKEN[0], "Locked on Fighter 3.") != nullptr, "lock target falls back too");

        // Variant 255 (no character).
        buildNamedBattle();
        put8(CHID_VARIANT + 103, 255);
        CHECK(oga::AT(&h), "attach for variant 255");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strstr(SPOKEN[0], "Enemy team: Fighter 3, 95 percent. Saibamen") != nullptr && strstr(SPOKEN[0], "Android #19") == nullptr,
              "variant 255 refuses the slot");

        // Empty slot: the definition is simply absent.
        buildNamedBattle();
        put32(DEF_TABLE + 3u * 4u, 0);
        CHECK(oga::AT(&h), "attach for empty def slot");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strstr(SPOKEN[0], "Saibamen") == nullptr && strstr(SPOKEN[0], "Fighter 4, 42 percent.") != nullptr,
              "empty slot speaks as Fighter 4");

        // Stale table: definitions without the 0x101 live marker are ignored.
        buildNamedBattle();
        put32(DEFS_AT + 0u * 0x40u + DEF_MARKER, 0);
        CHECK(oga::AT(&h), "attach for stale marker");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strstr(SPOKEN[0], "Goku") == nullptr && strstr(SPOKEN[0], "Fighter 1, 96 percent, active.") != nullptr,
              "stale def marker refuses that slot");
        for (int i = 0; i < 8; i++) put32(DEFS_AT + (uint32_t) i * 0x40u + DEF_MARKER, 0);
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strstr(SPOKEN[0], "Your team: Fighter 1, 96 percent, active. Fighter 2, 50 percent, partner.") != nullptr,
              "all-stale table speaks slot numbers");

        // Duplicate slot: two defs claiming one slot makes that slot ambiguous.
        buildNamedBattle();
        put32(DEFS_AT + 3u * 0x40u + DEF_SLOT, 0);
        CHECK(oga::AT(&h), "attach for duplicate slot");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strstr(SPOKEN[0], "Goku") == nullptr && strstr(SPOKEN[0], "Fighter 1, 96 percent, active.") != nullptr,
              "duplicate slot refuses the ambiguous slot");
        CHECK(strstr(SPOKEN[0], "Fighter 4") != nullptr, "the displaced slot is not invented");

        // Message id out of the table's declared range.
        buildNamedBattle();
        put32(VAR_MSG + 37u * 4u, 5000);
        CHECK(oga::AT(&h), "attach for bad message id");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strstr(SPOKEN[0], "Saibamen") == nullptr && strstr(SPOKEN[0], "Fighter 4, 42 percent.") != nullptr,
              "out-of-range message id refuses the slot");

        // Corrupt message table pointer / language index.
        buildNamedBattle();
        put32(MSG_TABLES, 0);
        CHECK(oga::AT(&h), "attach for missing message table");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strstr(SPOKEN[0], "Goku") == nullptr && strstr(SPOKEN[0], "Your team: Fighter 1, 96 percent") != nullptr,
              "missing message table refuses every name");
        buildNamedBattle();
        put32(MSG_LANG, 20);
        CHECK(oga::AT(&h), "attach for bad language index");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strstr(SPOKEN[0], "Goku") == nullptr, "bad language index refuses every name");

        // Def pointer outside RAM.
        buildNamedBattle();
        put32(DEF_TABLE, 0x00000010u);
        CHECK(oga::AT(&h), "attach for wild def pointer");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strstr(SPOKEN[0], "Goku") == nullptr && strstr(SPOKEN[0], "Fighter 1") != nullptr,
              "wild def pointer is ignored");

        // Names are never read outside battle/result: a stale named table with no
        // battle context says nothing (it does not leak old names into menus).
        buildNamedBattle();
        put32(CTX_PTR, 0);
        CHECK(oga::AT(&h), "attach for stale named table");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strcmp(SPOKEN[0], "Not in a battle.") == 0, "stale named table with no battle context refuses");
    }

    // ---- 17. story scene reader (live-verified layout; docs/research/dbztt-story.md) ----
    // Synthetic cutscene UI: layer -> dialogue node -> link node -> narration object, with
    // the story message table as MSG_TABLES[1] and a planted story-script id run in RAM.
    {
        const uint32_t ST_LAYER = 0x08E22000u, ST_NODE = 0x08F10000u;
        const uint32_t ST_LINK = 0x08F11000u, ST_NARR = 0x08F12000u;
        const uint32_t ST_TABLE = 0x08C90000u, ST_STR = 0x08C94000u;
        const uint32_t ST_MIN = 10000u, ST_MAX = 10050u;
        const uint32_t ST_RUN = 0x08F20000u;   // planted script id run
        uint32_t stCursor = 0;
        auto beginStoryTables = [&]() {
            beginNameTables();
            put8(MTABLE, 100);            // live table header byte ('d'), checked by the story resolver
            addMsg(1109, "Goku");
            addMsg(1131, "Raditz");
            put32(MSG_TABLES + 4u, ST_TABLE);
            put8(ST_TABLE, 100);
            put16(ST_TABLE + 2, (uint16_t) ST_MIN);
            put16(ST_TABLE + 4, (uint16_t) ST_MAX);
            put16(ST_TABLE + 8 + 4, 0);
            stCursor = 0;
        };
        auto addStory = [&](uint32_t id, const char* text) {
            put32(ST_TABLE + 0x48 + (id - ST_MIN) * 4u, 0x4000u + stCursor);
            pututf16(ST_STR + stCursor, text);
            stCursor += (uint32_t) (strlen(text) + 1) * 2u;
        };
        auto setStoryFrame = [&]() {
            put32(0x08B63CD8u, ST_LAYER);
            put32(ST_LAYER + 0x40u, 0x08AEC540u);
            put32(ST_LAYER + 0x90u, ST_NODE);
            put32(ST_NODE + 0x40u, 0x08AED040u);
            put32(ST_NODE + 0x0Cu, ST_LINK);
            put32(ST_LINK, ST_NARR);
            put32(ST_NARR + 0x40u, 0x08AEE2F8u);
            put32(ST_NARR + 0x44u, 0x08AEF150u);
        };
        auto setDialogue = [&](uint32_t nameId, uint32_t lineId) {
            put32(ST_NODE + 0x18u, 0);   // live re-entry read 0 here while the box was showing
            put32(ST_NODE + 0x90u, nameId);
            put32(ST_NODE + 0x94u, lineId);
            put32(ST_NARR + 0x98u, 0);
        };
        auto setNarration = [&](int count, uint32_t a, uint32_t b, uint32_t c) {
            // Live narration pages clear the dialogue node's line/name ids (measured: the
            // page dumps read node+0x90/0x94 = 0 while the narration box was showing).
            put32(ST_NODE + 0x18u, 0);
            put32(ST_NODE + 0x90u, 0);
            put32(ST_NODE + 0x94u, 0);
            put32(ST_NARR + 0x98u, (uint32_t) count);
            put32(ST_NARR + 0x74u, a);
            put32(ST_NARR + 0x78u, b);
            put32(ST_NARR + 0x7Cu, c);
        };
        // Full 8-slot page (the class ctor's +0x94 capacity is 8; renderer loops count).
        auto setNarration8 = [&](int count, const uint32_t* ids) {
            put32(ST_NODE + 0x18u, 0);
            put32(ST_NODE + 0x90u, 0);
            put32(ST_NODE + 0x94u, 0);
            put32(ST_NARR + 0x98u, (uint32_t) count);
            for (uint32_t k = 0; k < 8; k++)
                put32(ST_NARR + 0x74u + k * 4u, k < (uint32_t) count ? ids[k] : 0u);
        };
        // The loaded chapter script stores each line as the VM push-message record
        // `00 0C 01 00 <id>` (op 0, flags 0x0C, argc 1); the reader only counts words that
        // carry that header. Plant 16 consecutive records.
        auto plantRecord = [&](uint32_t addr, uint32_t id) {
            put32(addr, 0x00010C00u);   // bytes 00 0C 01 00
            put32(addr + 4u, id);
        };
        auto plantRun = [&]() {
            for (uint32_t k = 0; k < 16; k++) plantRecord(ST_RUN + k * 8u, 10010u + k);
        };
        auto buildStory = [&]() {
            clearRam(); setFingerprints(); beginStoryTables();
            addStory(10010, "Hello there.");
            addStory(10011, "Next line.");
            addStory(10012, "Third line.");
            addStory(10020, "A long time ago...");
            addStory(10021, "Goku set out on a journey.");
            addStory(10022, "He met many people.");
            { uint32_t start = stCursor; addStory(10023, "Where's he?"); put16(ST_STR + start + 5u * 2u, 0x2019u); }
            addStory(10024, "Uh-oh, this is\nnot good...");
            addStory(10025, "Last line.");
            addStory(10026, "One more.");
            addStory(10027, "Two more.");
            addStory(10040, "......");
            addStory(10041, "\n \t\n");
            plantRun();
            setStoryFrame();
        };

        // No story box (field pause / map): the field layer is up but neither box is active.
        buildStory();
        setNarration(0, 0, 0, 0);
        CHECK(oga::AT(&h), "attach for story no-box");
        resetSaid(); oga::FR();
        CHECK(strstr(SPOKEN[0], "Story") == nullptr, "no story box speaks no story line");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(strcmp(SPOKEN[0], "Dragon Walker. Position unreadable.") == 0,
              "field layer without a story box keeps the field pause refusal");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
              "outside a story scene the menu key is not a story command");
        resetSaid(); oga::CM(oga::Command::NextUnactedAlly);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Dragon Walker. Position unreadable.") == 0,
              "re-read key outside a story scene repeats the current screen");

        // Dialogue: entry says Story scene. then the line with the game's speaker name.
        buildStory();
        setDialogue(1109, 10010);
        CHECK(oga::AT(&h), "attach for story dialogue");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 2 && strcmp(SPOKEN[0], "Story scene.") == 0 &&
              strcmp(SPOKEN[1], "Goku: Hello there.") == 0,
              "story entry announces Story scene and the first named line");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "same story line stays quiet on later frames");

        // Advancing to a new line speaks it once, with the new speaker.
        setDialogue(1131, 10011);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Raditz: Next line.") == 0,
              "new story line speaks with its own speaker");

        // WhereAmI: line N of M from the planted run (10011 = line 2 of 16), then the line.
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 2 && strcmp(SPOKEN[0], "Story scene, line 2 of 16.") == 0 &&
              strcmp(SPOKEN[1], "Raditz: Next line.") == 0,
              "WhereAmI reports line N of M and the current line");
        resetSaid(); oga::CM(oga::Command::Status);
        CHECK(NSPOKEN == 2 && strcmp(SPOKEN[0], "Story scene, line 2 of 16.") == 0,
              "Status reports the story position too");

        // Re-read key repeats the current line, High (no dedup).
        resetSaid(); oga::CM(oga::Command::NextUnactedAlly);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Raditz: Next line.") == 0,
              "re-read repeats the current story line");

        // Menu keys preview adjacent script lines without changing what the game shows.
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Third line.") == 0,
              "next previews the following line");
        resetSaid(); oga::CM(oga::Command::MenuPrev);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Hello there.") == 0,
              "previous previews the preceding line");
        resetSaid(); oga::CM(oga::Command::MenuRight);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Third line.") == 0,
              "right also previews the following line");
        resetSaid(); oga::CM(oga::Command::MenuLeft);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Hello there.") == 0,
              "left also previews the preceding line");
        resetSaid(); setDialogue(1131, 10010); oga::FR();
        resetSaid(); oga::CM(oga::Command::MenuPrev);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Start of story scene.") == 0,
              "previous at the start refuses");
        setDialogue(1131, 10025); oga::FR();
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "End of story scene.") == 0,
              "next at the end refuses");

        // Narration page: three active segments (the prologue page), joined in order.
        setNarration(3, 10020, 10021, 10022);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 &&
              strcmp(SPOKEN[0], "A long time ago... Goku set out on a journey. He met many people.") == 0,
              "narration page joins its three active segments without a speaker");
        // The trailing slots keep stale ids; only the count decides what is active.
        setNarration(1, 10012, 10021, 10022);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Third line.") == 0,
              "narration count 1 ignores the stale trailing slots");

        // Newlines fold, the curly apostrophe stays UTF-8, control-only lines are skipped.
        setNarration(1, 10024, 0, 0);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Uh-oh, this is not good...") == 0,
              "newlines fold to spaces");
        setNarration(1, 10023, 0, 0);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strstr(SPOKEN[0], "Where") && strstr(SPOKEN[0], "s he?") &&
              strstr(SPOKEN[0], "\xE2\x80\x99") != nullptr,
              "curly apostrophe encodes as UTF-8");
        setDialogue(0, 10040);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "punctuation-only line is skipped, not spoken");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Story text not readable.") == 0,
              "active box with an unreadable line refuses");
        setDialogue(0, 10041);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "control-only line is skipped");
        // Nameless dialogue (name id 0 / unresolvable) omits the speaker; bad narration slot refuses.
        setDialogue(0, 10010);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 2 && strcmp(SPOKEN[1], "Hello there.") == 0,
              "unnamed dialogue box speaks the line with no speaker prefix");
        setNarration(2, 10020, 7777, 0);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "narration page with an out-of-table id refuses silently");
        resetSaid(); oga::CM(oga::Command::Status);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Story text not readable.") == 0,
              "bad narration slot refuses on Status");
        setNarration(9, 10020, 10021, 10022);
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Story text not readable.") == 0,
              "narration count above the 8-slot capacity refuses");
        // An 8-segment page (the object's full capacity at +0x74..+0x90) joins in order.
        {
            const uint32_t eight[8] = { 10020, 10021, 10022, 10023, 10024, 10025, 10026, 10027 };
            setNarration8(8, eight);
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 2 && strcmp(SPOKEN[0], "Story scene.") == 0 &&
                  strcmp(SPOKEN[1], "A long time ago... Goku set out on a journey. He met many people. "
                                    "Where\xE2\x80\x99s he? Uh-oh, this is not good... Last line. "
                                    "One more. Two more.") == 0,
                  "narration page joins all eight slot ids");
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 0, "an unchanged eight-segment page stays quiet");
        }

        // Wrong vtables / layer: nothing is a story scene.
        buildStory();
        setDialogue(1109, 10010);
        put32(ST_LAYER + 0x40u, 0x08A84748u);   // main menu layer, not the story layer
        CHECK(oga::AT(&h), "attach for wrong story layer");
        resetSaid(); oga::FR();
        CHECK(strstr(SPOKEN[0], "Story") == nullptr, "wrong layer vtable is not a story scene");
        buildStory();
        setDialogue(1109, 10010);
        put32(ST_NODE + 0x40u, 0x12345678u);
        CHECK(oga::AT(&h), "attach for wrong story node");
        resetSaid(); oga::FR();
        CHECK(strstr(SPOKEN[0], "Story") == nullptr, "wrong node vtable is not a story scene");

        // No planted script run: the line still speaks, position falls back honestly.
        buildStory();
        for (uint32_t k = 0; k < 32; k++) put32(ST_RUN + k * 4u, 0);
        setDialogue(1109, 10010);
        CHECK(oga::AT(&h), "attach for story without script run");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 2 && strcmp(SPOKEN[0], "Story scene.") == 0 &&
              strcmp(SPOKEN[1], "Goku: Hello there.") == 0,
              "without a script run the position falls back to Story scene.");

        // Bare consecutive id words WITHOUT the VM push-record header are not script lines
        // (the old scanner counted any in-range word; the node's own +0x94 and heap words
        // could land in the range). Same 16 ids, no headers -> still no number.
        buildStory();
        for (uint32_t k = 0; k < 16; k++) put32(ST_RUN + k * 4u, 10010u + k);
        setDialogue(1109, 10011);
        CHECK(oga::AT(&h), "attach for headerless story words");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 2 && strcmp(SPOKEN[0], "Story scene.") == 0 &&
              strcmp(SPOKEN[1], "Goku: Next line.") == 0,
              "in-range words without the push-record header are not a script run");

        // A single validated push (a one-line block / interleaved talk line) is not a
        // sequence: no guessed "line 1 of 1".
        buildStory();
        for (uint32_t k = 0; k < 32; k++) put32(ST_RUN + k * 4u, 0);
        plantRecord(ST_RUN, 10011u);
        setDialogue(1109, 10011);
        CHECK(oga::AT(&h), "attach for single story push");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 2 && strcmp(SPOKEN[0], "Story scene.") == 0,
              "a single validated push reports no line number");

        // Two script copies of the SAME run agree -> number kept; two runs containing the
        // id with DIFFERENT totals -> ambiguity refused, never the longest picked.
        {
            const uint32_t RUN2 = 0x08F22000u;
            buildStory();
            for (uint32_t k = 0; k < 16; k++) plantRecord(RUN2 + k * 8u, 10010u + k);
            setDialogue(1109, 10011);
            CHECK(oga::AT(&h), "attach for duplicate script copy");
            resetSaid(); oga::CM(oga::Command::WhereAmI);
            CHECK(NSPOKEN == 2 && strcmp(SPOKEN[0], "Story scene, line 2 of 16.") == 0,
                  "two identical script copies agree on line N of M");
            // A second, shorter run that also contains 10011 (10011..10013, n=1 m=3).
            buildStory();
            for (uint32_t k = 0; k < 3; k++) plantRecord(RUN2 + k * 8u, 10011u + k);
            setDialogue(1109, 10011);
            CHECK(oga::AT(&h), "attach for ambiguous script runs");
            resetSaid(); oga::CM(oga::Command::WhereAmI);
            CHECK(NSPOKEN == 2 && strcmp(SPOKEN[0], "Story scene.") == 0 &&
                  strcmp(SPOKEN[1], "Goku: Next line.") == 0,
                  "conflicting runs refuse the line number instead of picking the longest");
        }

        // Cache revalidation: the chapter script is rewritten in place (first record id
        // changes) while the same box stays up. The cached anchors no longer match, so the
        // reader rescans and reports the new position instead of a stale one.
        buildStory();
        setDialogue(1109, 10011);
        CHECK(oga::AT(&h), "attach for cache revalidation");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 2 && strcmp(SPOKEN[0], "Story scene, line 2 of 16.") == 0,
              "cached run answers before the rewrite");
        put32(ST_RUN + 4u, 10009u);   // first record now 10009: the 10011..10025 run is 15 ids, 10011 is line 1
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 2 && strcmp(SPOKEN[0], "Story scene, line 1 of 15.") == 0,
              "a rewritten script invalidates the cache and renumbers");

        // Re-entering a scene speaks its lines again (dedup key carries the scene serial).
        buildStory();
        setDialogue(1109, 10010);
        CHECK(oga::AT(&h), "attach for story re-entry");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 2 && strcmp(SPOKEN[0], "Story scene.") == 0, "first entry speaks");
        setNarration(0, 0, 0, 0);   // leave the scene
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "leaving the scene is silent");
        setDialogue(1109, 10010);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 2 && strcmp(SPOKEN[0], "Story scene.") == 0 &&
              strcmp(SPOKEN[1], "Goku: Hello there.") == 0,
              "re-entering the same scene speaks the line again");

        // Story text goes to the log channel in DumpState too.
        resetSaid(); NLOGGED = 0;
        oga::CM(oga::Command::DumpState);
        CHECK(NSPOKEN == 0 && NLOGGED > 0, "story DumpState is silent and logs");
        bool storyLog = false;
        for (int i = 0; i < NLOGGED; i++) if (strstr(LOGGED[i], "DBZTT story state=2")) storyLog = true;
        CHECK(storyLog, "story dump line carries the live state");
    }

    // ---- 18. tutorial / help popup ("About Mission") ----
    {
        const uint32_t TUT_PTR_ = 0x08AEF84Cu;
        const uint32_t TUT_OBJ = 0x08E24000u;
        auto buildTutorial = [&]() {
            clearRam(); setFingerprints(); beginNameTables();
            put8(MTABLE, 100);
            addMsg(13, "About Mission");
            addMsg(23, "When a number of missions are accomplished,\nstage is cleared.");
            addMsg(24, "Press the START button at any time to confirm the current Mission.");
            put32(TUT_PTR_, TUT_OBJ);
            put32(TUT_OBJ + 0x40u, 0x08A762A8u);
            put32(TUT_OBJ + 0x388u, 0xFFFFFFFFu);
            put32(TUT_OBJ + 0x38Cu, 0xFFFFFFFFu);
        };
        auto setTutorial = [&](uint32_t titleId, uint32_t bodyId) {
            put32(TUT_OBJ + 0x38Cu, titleId);
            put32(TUT_OBJ + 0x388u, bodyId);
        };

        // Inactive page: ids -1/-1 -> no tutorial speech.
        buildTutorial();
        CHECK(oga::AT(&h), "attach for tutorial inactive");
        oga::FR();   // absorb the initial phase line
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "inactive tutorial page is silent");

        // Page 1 appears: title + body in one announcement, once.
        setTutorial(13, 23);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 &&
              strcmp(SPOKEN[0], "Tutorial: About Mission. When a number of missions are accomplished, stage is cleared.") == 0,
              "tutorial page announces title and body");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "same tutorial page stays quiet");
        // Page 2: body changes, title same -> new announcement.
        setTutorial(13, 24);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 &&
              strcmp(SPOKEN[0], "Tutorial: About Mission. Press the START button at any time to confirm the current Mission.") == 0,
              "next tutorial page announces its new body");
        // WhereAmI / Status / re-read all give the current page; field cues stay quiet.
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 1 &&
              strcmp(SPOKEN[0], "Tutorial: About Mission. Press the START button at any time to confirm the current Mission.") == 0,
              "WhereAmI reads the current tutorial page");
        resetSaid(); oga::CM(oga::Command::Status);
        CHECK(NSPOKEN == 1 && strstr(SPOKEN[0], "Tutorial: About Mission.") != nullptr,
              "Status reads the current tutorial page");
        resetSaid(); oga::CM(oga::Command::NextUnactedAlly);
        CHECK(NSPOKEN == 1 && strstr(SPOKEN[0], "Tutorial: About Mission.") != nullptr,
              "re-read repeats the tutorial page");
        // Field position present but tutorial popup owns the screen: no movement chatter.
        put32(0x08B63CD8u, 0x08E22000u);
        put32(0x08E22000u + 0x40u, 0x08AEC540u);
        putf(0x08B6A08Cu, 1568.0f); putf(0x08B6A090u, -6.0f); putf(0x08B6A094u, 1148.0f);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "field movement chatter is suppressed while a tutorial shows");

        // Body-only page (title -1): speaks the body with no title prefix.
        setTutorial(0xFFFFFFFFu, 23);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 &&
              strcmp(SPOKEN[0], "Tutorial: When a number of missions are accomplished, stage is cleared.") == 0,
              "tutorial page without a title speaks the body only");

        // Unreadable body id -> refusal, silent until asked.
        setTutorial(13, 7777);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "tutorial page with an unresolvable body is silent");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Tutorial text not readable.") == 0,
              "unreadable tutorial page refuses when asked");

        // Battle tutorial popup: same page object class at DIALOG_PTR (TUT_PTR is 0 while
        // it shows), title +0x38C, body +0x388, page index +0x390, count +0x384 (live: 8).
        {
            const uint32_t BTOBJ = 0x08E25000u;
            buildTutorial();
            addMsg(21, "About Battle");
            addMsg(51, "Reduce your enemy's Health to 0 in battle.");
            setTutorial(0xFFFFFFFFu, 0xFFFFFFFFu);
            put32(0x08AEF84Cu, 0);                 // TUT_PTR empty during the battle popup
            put32(0x08B63D14u, BTOBJ);             // DIALOG_PTR -> tutorial page object
            put32(BTOBJ + 0x40u, 0x08A762A8u);
            put32(BTOBJ + 0x38Cu, 21);
            put32(BTOBJ + 0x388u, 51);
            put32(BTOBJ + 0x384u, 8);
            put32(BTOBJ + 0x390u, 1);
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Tutorial: About Battle. Reduce your enemy's Health to 0 in battle. Page 2 of 8.") == 0,
                  "battle tutorial popup at DIALOG_PTR reads title, body and page");
            // A normal confirm dialog at DIALOG_PTR is NOT a tutorial page.
            put32(BTOBJ + 0x40u, 0x08A763E8u);
            put32(BTOBJ + 0x7Cu, 0);
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Confirm. Yes or No. Yes is selected.") == 0,
                  "confirm dialog at DIALOG_PTR is read as a confirm, not a tutorial");
            put32(0x08B63D14u, 0);
        }

        // Page-list popup at DIALOG_PTR (vtable 0x08A75AD8): the "About Trial Adventure"
        // pages on the Dragon Walker chapter select (live: title 142, bodies 143..145,
        // page index +0x89C, count +0x8AC, page records +0x8B0 stride 0x1C).
        {
            const uint32_t POPUP = 0x08E26000u;
            auto setPopup = [&](uint32_t page, uint32_t count) {
                put32(POPUP + 0x89Cu, page);
                put32(POPUP + 0x8ACu, count);
            };
            auto setPopupPage = [&](uint32_t i, uint32_t titleId, uint32_t bodyId) {
                uint32_t rec = POPUP + 0x8B0u + i * 0x1Cu;
                put32(rec + 0x00u, titleId);
                put32(rec + 0x04u, bodyId);
            };
            buildTutorial();
            addMsg(142, "About Trial Adventure");
            addMsg(143, "Many Trial Adventures await you on the stage.");
            addMsg(144, "Completing Trial Adventures are not required to clear a stage.");
            addMsg(145, "But something good might come out of completing them...!");
            setTutorial(0xFFFFFFFFu, 0xFFFFFFFFu);
            put32(TUT_PTR_, 0);
            put32(0x08B63D14u, POPUP);
            put32(POPUP + 0x40u, 0x08A75AD8u);
            for (uint32_t i = 0; i < 8; i++) setPopupPage(i, 0xFFFFFFFFu, 0xFFFFFFFFu);
            setPopupPage(0, 142, 143);
            setPopupPage(1, 142, 144);
            setPopupPage(2, 142, 145);
            setPopup(0, 3);
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Tutorial: About Trial Adventure. Many Trial Adventures await you on the stage. Page 1 of 3.") == 0,
                  "page-list popup at DIALOG_PTR reads title, body and page");
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 0, "unchanged popup page stays quiet");
            setPopup(1, 3);
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Tutorial: About Trial Adventure. Completing Trial Adventures are not required to clear a stage. Page 2 of 3.") == 0,
                  "next popup page announces its body");
            setPopup(2, 3);
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Tutorial: About Trial Adventure. But something good might come out of completing them...! Page 3 of 3.") == 0,
                  "third popup page announces its body");
            resetSaid(); oga::CM(oga::Command::WhereAmI);
            CHECK(NSPOKEN >= 1 && strstr(SPOKEN[0], "Tutorial: About Trial Adventure.") != nullptr,
                  "WhereAmI reads the current popup page");
            // Page out of range / count out of range: not an active popup, silent.
            setPopup(3, 3);
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 0, "popup page past the count is silent");
            setPopup(0, 9);
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 0, "popup count above 8 is silent");
            // An unresolvable body id refuses on request.
            setPopup(0, 3);
            setPopupPage(0, 142, 7777);
            oga::FR();   // let the previous page state settle
            resetSaid(); oga::CM(oga::Command::WhereAmI);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Tutorial text not readable.") == 0,
                  "popup page with an unresolvable body refuses when asked");
            put32(0x08B63D14u, 0);
        }

        // Wrong vtable: not a tutorial page.
        buildTutorial();
        setTutorial(13, 23);
        put32(TUT_OBJ + 0x40u, 0x08AEC540u);
        CHECK(oga::AT(&h), "attach for tutorial wrong vtable");
        oga::FR();   // absorb the initial phase line
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "wrong tutorial vtable is silent");

        // Leaving the page is silent and returns to the field reader.
        buildTutorial();
        setTutorial(13, 23);
        CHECK(oga::AT(&h), "attach for tutorial leave");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strstr(SPOKEN[0], "Tutorial:") != nullptr, "tutorial speaks on entry");
        setTutorial(0xFFFFFFFFu, 0xFFFFFFFFu);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "leaving the tutorial page is silent");
    }

    // ---- 19. mission title / objective list ----
    {
        const uint32_t MGR = 0x08E0D700u;
        auto buildMission = [&]() {
            clearRam(); setFingerprints(); beginNameTables();
            put8(MTABLE, 100);
            addMsg(66, "Find Gohan!!");
            addMsg(67, "Head for Kame House!");
            put32(0x08A7F708u, MGR);
            put32(MGR + 0x4230u, 0);
            // Live field screen: layer vtable plus the validated player entity chain.
            put32(0x08B63CD8u, 0x08E22000u);
            put32(0x08E22000u + 0x40u, 0x08AEC540u);
            setFieldPos(1568.0f, -6.0f, 1148.0f);
        };
        auto setMission = [&](uint32_t pack) { put32(MGR + 0x4230u, pack); };

        // Mission starts on the field: screen line then mission line.
        buildMission();
        setMission(0x01u);   // byte 0 = 1 -> id 66
        CHECK(oga::AT(&h), "attach for mission live");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 2 && strcmp(SPOKEN[0], "Dragon Walker.") == 0 &&
              strcmp(SPOKEN[1], "Mission: Find Gohan!!") == 0,
              "mission announced on the field after the screen line");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "unchanged mission stays quiet");

        // Ordered list change: two objectives joined in order.
        setMission(0x0201u);   // ids 66, 67
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 &&
              strcmp(SPOKEN[0], "Mission: Find Gohan!! then Head for Kame House!") == 0,
              "mission list change announces the ordered objectives");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN >= 2 && strcmp(SPOKEN[0], "Mission: Find Gohan!! then Head for Kame House!") == 0,
              "WhereAmI includes the mission line first");
        resetSaid(); oga::CM(oga::Command::Status);
        CHECK(NSPOKEN >= 2 && strcmp(SPOKEN[0], "Mission: Find Gohan!! then Head for Kame House!") == 0,
              "Status includes the mission line first");

        // Empty list: no mission line, cleared silently.
        setMission(0u);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "cleared mission list is silent");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN >= 1 && strcmp(SPOKEN[0], "Dragon Walker. Position X 1568, Y minus 6, Z 1148. Not moving.") == 0,
              "with no mission WhereAmI is the field line alone");

        // A gap in the packed list (non-zero byte after an empty one) is a mid-update or
        // stale image: refuse instead of silently truncating the objectives.
        setMission(0x0100u);   // byte 0 empty, byte 1 = 1 -> id 66
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN >= 1 && strcmp(SPOKEN[0], "Mission text not readable.") == 0,
              "gapped mission list refuses when asked");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "gapped mission list is not announced");

        // Unreadable id: fail closed.
        setMission(0x99u);   // id 0xDA = 218, no text planted
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN >= 1 && strcmp(SPOKEN[0], "Mission text not readable.") == 0,
              "unreadable mission id refuses when asked");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "unreadable mission id is not announced");
    }

    // ---- 20. host cue snapshot (CueSnapshot / Adapter::cue_snapshot) ----
    {
        oga::CueSnapshot cs{};
        auto snap = [&]() {
            cs = oga::CueSnapshot{};
            cs.dist = 999.0f; cs.locked = true; cs.battle = true;   // junk to prove clearing
            return a->cue_snapshot(&cs);
        };

        // Outside a battle and outside the field: fail closed, every field cleared.
        clearRam(); setFingerprints();
        CHECK(oga::AT(&h), "attach for cue refusal");
        CHECK(!snap(), "cue refuses outside battle and field");
        CHECK(!cs.battle && !cs.locked && !cs.field && cs.dist == 0.0f,
              "a refused cue snapshot clears every field");

        // ---- battle: lock beacon on the scaled synth band, no beep from a primed bar ----
        buildBattle();
        CHECK(oga::AT(&h), "attach for battle cues");
        resetSaid(); oga::FR();
        CHECK(snap(), "battle cue snapshot accepted");
        CHECK(cs.battle && cs.locked && !cs.field, "battle lock beacon live");
        // slot 0 (100,0,-100) to target slot 2 (300,0,-100): 200 units -> t=0.3103 ->
        // 4 + 0.3103 * 41 = 16.72 on the synth band.
        CHECK(cs.dist > 16.6f && cs.dist < 16.8f, "battle distance mapped onto the synth band");
        CHECK(!cs.own_beep && !cs.foe_beep && !cs.focus_cue, "a primed battle raises no beeps");
        CHECK(cs.foe_beep_hz == 0.0f && cs.own_beep_hz == 0.0f && cs.foe_beep_pan == 0.0f,
              "silent one-shot fields carry zero hz and pan");
        CHECK(snap() && !cs.foe_beep && !cs.own_beep, "one-shot events are consumed once");

        // Enemy hit: target slot 2 28690 -> 15000 (fraction 0.5) => 300*4^0.5 = 600 Hz right.
        setFighterAt(BTL_BASE, 2, 15000, 30000, 86060, 100000);
        resetSaid(); oga::FR();
        CHECK(snap() && cs.foe_beep && !cs.own_beep, "enemy HP drop raises a foe beep");
        CHECK(cs.foe_beep_pan > 0.79f && cs.foe_beep_pan < 0.81f, "foe beep panned right");
        CHECK(cs.foe_beep_hz > 599.0f && cs.foe_beep_hz < 601.0f,
              "foe beep pitch is the new health fraction");
        CHECK(snap() && !cs.foe_beep, "foe beep sounds once");

        // Player hit: active slot 0 29060 -> 7500 (fraction 0.25) => 200*4^0.25 = 282.8 Hz left.
        setFighterAt(BTL_BASE, 0, 7500, 30000, 40040, 100000);
        resetSaid(); oga::FR();
        CHECK(snap() && cs.own_beep && !cs.foe_beep, "own HP drop raises an own beep");
        CHECK(cs.own_beep_pan < -0.79f && cs.own_beep_pan > -0.81f, "own beep panned left");
        CHECK(cs.own_beep_hz > 282.5f && cs.own_beep_hz < 283.2f,
              "own beep pitch is the new health fraction");

        // Knockout is the floor of the foe range; partner down the floor of the own range.
        setFighterAt(BTL_BASE, 2, 0, 30000, 86060, 100000);
        resetSaid(); oga::FR();
        CHECK(snap() && cs.foe_beep && cs.foe_beep_hz > 299.0f && cs.foe_beep_hz < 301.0f,
              "enemy knockout sounds at the foe range floor");
        setFighterAt(BTL_BASE, 1, 0, 30000, 1000, 100000);
        resetSaid(); oga::FR();
        CHECK(snap() && cs.own_beep && cs.own_beep_hz > 199.0f && cs.own_beep_hz < 201.0f,
              "partner down sounds at the own range floor");

        // Two drops on one frame: the lock target wins the foe beep, the active fighter the own.
        buildBattle();
        CHECK(oga::AT(&h), "attach for simultaneous drops");
        oga::FR();                                              // prime the bars
        setFighterAt(BTL_BASE, 2, 15000, 30000, 86060, 100000); // target, 0.5 -> 600 Hz
        setFighterAt(BTL_BASE, 3, 6000, 30000, 79920, 100000);  // other enemy, 0.2 -> 395.8 Hz
        oga::FR();
        CHECK(snap() && cs.foe_beep && cs.foe_beep_hz > 599.0f && cs.foe_beep_hz < 601.0f,
              "the lock target's drop wins the frame's foe beep");
        setFighterAt(BTL_BASE, 0, 15000, 30000, 40040, 100000); // active, 0.5 -> 400 Hz
        setFighterAt(BTL_BASE, 1, 7500, 30000, 1000, 100000);   // partner, 0.25 -> 282.8 Hz
        oga::FR();
        CHECK(snap() && cs.own_beep && cs.own_beep_hz > 399.0f && cs.own_beep_hz < 401.0f,
              "the active fighter's drop wins the frame's own beep");

        // Ki full raises the gauge-full earcon (focus_cue) once, on the transition only.
        buildBattle();
        setFighterAt(BTL_BASE, 0, 30000, 30000, 100000, 100000);
        CHECK(oga::AT(&h), "attach for ki-full cue");
        resetSaid(); oga::FR();
        CHECK(snap() && !cs.focus_cue, "ki full at priming is silent");
        setFighterAt(BTL_BASE, 0, 30000, 30000, 50000, 100000);
        resetSaid(); oga::FR();
        CHECK(snap() && !cs.focus_cue, "ki drop is not an earcon");
        setFighterAt(BTL_BASE, 0, 30000, 30000, 100000, 100000);
        resetSaid(); oga::FR();
        CHECK(snap() && cs.focus_cue, "ki full raises the earcon");
        CHECK(snap() && !cs.focus_cue, "the ki-full earcon sounds once");

        // Unreadable target position: battle stays true, beacon silent (no lock).
        buildBattle();
        setFighterAt(BTL_BASE, 2, 28690, 30000, 86060, 100000);
        putf(BTL_BASE + 2u * FSTRIDE + 0xB0u, 0.0f);
        putf(BTL_BASE + 2u * FSTRIDE + 0xB4u, 0.0f);
        putf(BTL_BASE + 2u * FSTRIDE + 0xB8u, 0.0f);
        CHECK(oga::AT(&h), "attach for unreadable target position");
        oga::FR();
        CHECK(snap() && cs.battle && !cs.locked && cs.dist == 0.0f,
              "an unreadable target position silences the lock beacon");

        // Pause: no snapshot, and a pending beep is dropped rather than sounded late.
        buildBattle();
        CHECK(oga::AT(&h), "attach for pause silence");
        oga::FR();                                              // prime
        setFighterAt(BTL_BASE, 2, 15000, 30000, 86060, 100000);
        oga::FR();                                              // pending foe beep
        put32(BTL_BASE + 0x610u, 8);
        resetSaid(); oga::FR();                                 // pause: battle watch reset
        CHECK(!snap() && !cs.battle, "a paused battle has no cue snapshot");
        put32(BTL_BASE + 0x610u, 0);
        resetSaid(); oga::FR();                                 // resume
        CHECK(snap() && cs.battle && !cs.foe_beep,
              "a hit that landed before the pause does not sound after it");

        // Result screen: no snapshot.
        buildBattle();
        setResult(true, 94, 5, 3250, 12925, 129, 3208);
        setCtx(7, 0);
        CHECK(oga::AT(&h), "attach for result cue refusal");
        oga::FR();
        CHECK(!snap() && !cs.battle, "the result screen has no cue snapshot");

        // Sides not identified (the dead-pair guard): no panned beeps.
        buildBattle();
        setFighterAt(BTL_BASE, 0, 0, 30000, 0, 100000);
        setFighterAt(BTL_BASE, 1, 0, 30000, 0, 100000);
        for (int i = 0; i < 2; i++) {
            putf(BTL_BASE + (uint32_t) i * FSTRIDE + 0xB0u, 0.0f);
            putf(BTL_BASE + (uint32_t) i * FSTRIDE + 0xB4u, 0.0f);
            putf(BTL_BASE + (uint32_t) i * FSTRIDE + 0xB8u, 0.0f);
        }
        CHECK(oga::AT(&h), "attach for unidentified sides");
        oga::FR();
        setFighterAt(BTL_BASE, 2, 15000, 30000, 86060, 100000);
        resetSaid(); oga::FR();
        CHECK(snap() && cs.battle && !cs.foe_beep && !cs.own_beep,
              "unidentified sides raise no panned beeps");

        // ---- field: the objective marker as a positional beacon ----
        clearRam(); setFingerprints(); setFieldLayer(); setFieldPos(1565.0f, -13.0f, 1153.0f);
        setFieldHud(30000, 30000, 200, 200, 2, 0, 1);
        setObjective(1, 1200.0f, 800.0f, 1000.0f, 1000.0f);
        h.now_ms = 2000;
        CHECK(oga::AT(&h), "attach for field cue");
        oga::FR();
        CHECK(snap() && cs.field && cs.battle, "field cue snapshot accepted");
        CHECK(cs.kind == 2, "field cue uses the destination timbre");
        // marker (1200,800) from (1000,1000): dx=200, dz=-200 -> 283 units, 45 deg.
        CHECK(cs.dist > 282.0f && cs.dist < 284.0f, "field cue distance is the real objective distance");
        CHECK(!cs.heading_live && !cs.bearing_live, "no heading yet: heading_live is false");
        CHECK(cs.elevation == 0, "a level objective has no elevation");
        // Move east 20 units: heading 90 deg commits. From (1020,1000) to the marker
        // (1200,800): dx=180, dz=-200 -> 42.0 deg, 269 units; relative bearing = 42 - 90
        // -> 312.0 deg (ahead-right quadrant, pan right).
        setObjective(1, 1200.0f, 800.0f, 1020.0f, 1000.0f);
        h.now_ms += 100;
        oga::FR();
        CHECK(snap() && cs.heading_live && cs.bearing_live, "moving commits a heading");
        CHECK(cs.bearing_deg > 311.0f && cs.bearing_deg < 313.0f,
              "bearing is relative to the measured heading");
        CHECK(cs.dist > 268.0f && cs.dist < 270.0f, "distance follows the player entity");
        // Stale: no movement for past the stale window.
        h.now_ms += 2000;
        oga::FR();
        CHECK(snap() && cs.field && !cs.heading_live && !cs.bearing_live,
              "a stale heading is reported stale");
        // Elevation: above/below the deadband and inside it.
        h.now_ms += 100;
        putf(F_OBJ_MGR + 0xA8E4u, 50.0f);
        oga::FR();
        CHECK(snap() && cs.elevation == 1, "objective above raises the up chirp");
        putf(F_OBJ_MGR + 0xA8E4u, -50.0f);
        oga::FR();
        CHECK(snap() && cs.elevation == -1, "objective below raises the down chirp");
        putf(F_OBJ_MGR + 0xA8E4u, 6.0f);
        oga::FR();
        CHECK(snap() && cs.elevation == 0, "inside the deadband is level");
        // Marker gone -> silence; broken player entity -> silence.
        setObjective(0, 1200.0f, 800.0f, 1000.0f, 1000.0f);
        oga::FR();
        CHECK(!snap() && !cs.field, "an inactive objective silences the field cue");
        setObjective(1, 1200.0f, 800.0f, 1000.0f, 1000.0f);
        put32(F_PLAYER + 0x08u, 0x0BADBAD0u);
        oga::FR();
        CHECK(!snap() && !cs.field, "a broken player entity silences the field cue");
        // Tutorial popup and story box own the screen: silence while live.
        setObjective(1, 1200.0f, 800.0f, 1000.0f, 1000.0f);
        {
            const uint32_t TO = 0x08E24000u;
            put32(0x08AEF84Cu, TO);
            put32(TO + 0x40u, 0x08A762A8u);
            put32(TO + 0x388u, 0xFFFFFFFFu);
            put32(TO + 0x38Cu, 0xFFFFFFFFu);
        }
        oga::FR();
        CHECK(snap() && cs.field, "an inactive tutorial page leaves the field cue live");
        put32(0x08E24000u + 0x38Cu, 13);
        oga::FR();
        CHECK(!snap() && !cs.field, "a live tutorial popup silences the field cue");
        put32(0x08E24000u + 0x38Cu, 0xFFFFFFFFu);
        {
            const uint32_t SL = 0x08E25000u, SN = 0x08E25100u, SLK = 0x08E25200u, SNR = 0x08E25300u;
            put32(FIELD_LAYER_PTR, SL);
            put32(SL + 0x40u, FIELD_VTABLE);
            put32(SL + 0x90u, SN);
            put32(SN + 0x40u, 0x08AED040u);
            put32(SN + 0x0Cu, SLK);
            put32(SLK, SNR);
            put32(SNR + 0x40u, 0x08AEE2F8u);
            put32(SNR + 0x44u, 0x08AEF150u);
            put32(SN + 0x94u, 0);
            put32(SNR + 0x98u, 0);
        }
        oga::FR();
        CHECK(snap() && cs.field, "a closed story box leaves the field cue live");
        put32(0x08E25100u + 0x94u, 11000);   // a dialogue line id -> box on screen
        oga::FR();
        CHECK(!snap() && !cs.field, "a live story box silences the field cue");
    }


        // ---- Multiplayer room screens (live-verified 2026-12-26: mp_d1, mp_s_row*, mp_c*,
        // mp_r1, mp_room, mp_close) and Option menu rows (opt_row0..7) ----
        {
            const uint32_t ML = 0x08E24040u, MC = 0x08E36F00u;
            const uint32_t MR = 0x08E20F80u, MRS = MR + 0x1FF8u;
            auto buildMp = [&](uint32_t state, uint32_t sel1) {
                clearRam(); setFingerprints(); beginNameTables(); put8(MTABLE, 100);
                addMsg(406, "Create your own room, and wait for another player to Join.");
                addMsg(407, "Join Room created by other player.");
                addMsg(410, "Free Battle"); addMsg(411, "Battle Selection");
                addMsg(413, "Yes"); addMsg(414, "No");
                addMsg(421, "Closing Room. Are you sure?");
                addMsg(433, "Waiting for players to join.");
                addMsg(418, "Waiting for players to join. Press to confirm members.");
                put32(0x08B63CD8u, ML);
                put32(ML + 0x40u, 0x08ABC760u);
                put32(ML + 0x14u, MC);
                put32(ML + 0x48u, state); put32(ML + 0x4Cu, sel1); put32(ML + 0x50u, state);
                put32(ML + 0x70u + 0x40u, 0x08ABCA20u);
                put32(ML + 0x254u + 0x40u, 0x08ABCBC8u);
                put32(ML + 0x304u + 0x40u, 0x08ABC828u);
            };
            // Select Room: node2+0xC0 row flag 1 Create New Room, 0 room-list entry with
            // the inline UTF-16 name at node2+0xC2.
            buildMp(1, 0xFFFFFFFFu);
            put16(ML + 0x70u + 0xC0u, 1);
            CHECK(oga::AT(&h), "attach for Select Room");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Select Room. Create New Room.") == 0,
                  "Select Room names Create New Room");
            put16(ML + 0x70u + 0xC0u, 0);
            pututf16(ML + 0x70u + 0xC2u, "amle");
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Select Room. Room amle.") == 0,
                  "Select Room cursor change speaks the room-list entry");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Select Room. Room amle.") == 0,
                  "Select Room menu key names the room-list entry from its inline name");
            put16(ML + 0x70u + 0xC0u, 9);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "Select Room unknown row flag refuses");
            put16(ML + 0x70u + 0xC0u, 0);
            put16(ML + 0x70u + 0xC2u, 0);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "Select Room room entry with no name refuses");
            // Broken node vtable: fail closed on every screen of the shared layer.
            buildMp(1, 0xFFFFFFFFu);
            put16(ML + 0x70u + 0xC0u, 1);
            put32(ML + 0x254u + 0x40u, 0x0BADBAD0u);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "broken multiplayer flow node vtable refuses");
            CHECK(strstr(SPOKEN[0], "Select Room") == nullptr, "broken node never claims a screen");

            // Create New Room: focused row node3+0xA0, settings bits node3+0xA4.
            buildMp(3, 2);
            put32(ML + 0x254u + 0xA0u, 0);
            put32(ML + 0x254u + 0xA4u, 0x00010000u);
            CHECK(oga::AT(&h), "attach for Create New Room");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Create New Room. Mode: Free Battle. Use Custom Character: No.") == 0,
                  "Create New Room speaks both row values");
            put32(ML + 0x254u + 0xA0u, 1);
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Create New Room. Mode: Free Battle. Use Custom Character: No.") == 0,
                  "Create New Room cursor change speaks the updated screen line");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Create New Room. Mode: Free Battle. Use Custom Character: No.") == 0,
                  "Create New Room menu key re-reads the screen");
            put32(ML + 0x254u + 0xA4u, 0x00010101u);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Create New Room. Mode: Battle Selection. Use Custom Character: Yes.") == 0,
                  "Create New Room reads Battle Selection and Yes");
            put32(ML + 0x254u + 0xA4u, 0x00010201u);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "Create New Room invalid settings bits refuse");
            put32(ML + 0x254u + 0xA0u, 2);
            put32(ML + 0x254u + 0xA4u, 0x00010000u);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "Create New Room invalid row refuses");

            // Room waiting screen: network room state at R32(0x08A78A28) + 0x1FF8.
            buildMp(5, 4);
            put32(0x08A78A28u, MR);
            put8(MRS + 0x1D1u, 1); put8(MRS + 0x1D2u, 4); put8(MRS + 0x1D3u, 0);
            pututf16(MRS, "1111111111");
            CHECK(oga::AT(&h), "attach for Room waiting screen");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Room. 1P 1111111111, OK!. 2P empty. 3P empty. 4P empty. Host 1111111111. Mode Free Battle. Custom No. Waiting for players to join.") == 0,
                  "Room waiting screen speaks slots, host, mode, custom and waiting message");
            put8(MRS + 0x1D1u, 2); put8(MRS + 0x1D2u, 0); put8(MRS + 0x1D3u, 1);
            pututf16(MRS + 0x74u, "Goku");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Room. 1P 1111111111, OK!. 2P Goku, OK!. 3P empty. 4P empty. Host 1111111111. Mode Battle Selection. Custom Yes. Waiting for players to join. Press to confirm members.") == 0,
                  "Room waiting screen speaks a second joined slot and mode/custom changes");
            // Per-row fail-closed: a garbled second name refuses only that slot.
            pututf16(MRS + 0x74u + 2u, "\x01");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strstr(SPOKEN[0], "2P name not readable.") != nullptr &&
                  strstr(SPOKEN[0], "1P 1111111111, OK!.") != nullptr,
                  "Room slot name failure refuses only that row");
            pututf16(MRS, "\x01");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strstr(SPOKEN[0], "1P name not readable.") != nullptr &&
                  strstr(SPOKEN[0], "Host name not readable.") != nullptr,
                  "Room host name failure refuses the host and 1P row");
            pututf16(MRS, "1111111111"); pututf16(MRS + 0x74u, "Goku");
            put8(MRS + 0x1D1u, 0);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "Room invalid joined count refuses");
            put8(MRS + 0x1D1u, 1); put32(0x08A78A28u, 0);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "Room missing network state root refuses");

            // Closing-room confirm dialog (vtable 0x08ABC618): message 421, cursor +0x90.
            buildMp(5, 4);
            put32(0x08B63D14u, 0x09C891E0u);
            put32(0x09C891E0u + 0x40u, 0x08ABC618u);
            put32(0x09C891E0u + 0x88u, 0);
            put32(0x09C891E0u + 0x8Cu, 0);
            put32(0x09C891E0u + 0x90u, 1);
            CHECK(oga::AT(&h), "attach for closing-room confirm");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Confirm. Closing Room. Are you sure? No is selected.") == 0,
                  "closing-room confirm speaks question and selected No");
            put32(0x09C891E0u + 0x90u, 0);
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Confirm. Closing Room. Are you sure? Yes is selected.") == 0,
                  "closing-room confirm cursor change");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 &&
                  strcmp(SPOKEN[0], "Confirm. Closing Room. Are you sure? Yes is selected.") == 0,
                  "closing-room confirm menu key re-reads");
            put32(0x09C891E0u + 0x88u, 1);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "closing-room confirm unknown dialog state refuses");
            put32(0x08B63D14u, 0);

            // Option menu list: layer vtable 0x08A90EF8, layer+0x10 ctx (not name entry),
            // layer+0x14 ctx vtable 0x08A91058 cursor +0x70, 5-slot window +0x74 mod 7.
            const uint32_t OL = 0x08E21000u, OC10 = 0x091A2680u, OC14 = 0x091248C0u;
            const uint32_t OMGR = 0x08E0D700u, OCFG = OMGR + 0x52C0u;
            auto buildOpt = [&](uint32_t cur, uint32_t w0) {
                clearRam(); setFingerprints(); beginNameTables(); put8(MTABLE, 100);
                beginOptTable();
                addOptMsg(21035, "ON"); addOptMsg(21036, "OFF");
                put32(0x08B63CD8u, OL);
                put32(OL + 0x40u, 0x08A90EF8u);
                put32(OL + 0x10u, OC10); put32(OC10 + 0x40u, 0x08A74858u);
                put32(OL + 0x14u, OC14); put32(OC14 + 0x40u, 0x08A91058u);
                put32(OC14 + 0x70u, cur);
                for (uint32_t i = 0; i < 5u; i++) put32(OC14 + 0x74u + i * 4u, (w0 + i) % 7u);
                put32(0x08A7F708u, OMGR);
                put32(OCFG, 0x09090000u); put32(OCFG + 4u, 0x00030009u);
                put8(OCFG + 7u, 0); put8(OCFG + 8u, 1);
            };
            buildOpt(0, 0);
            CHECK(oga::AT(&h), "attach for Option menu list");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Option. Volume Settings, 1 of 7.") == 0,
                  "Option entry names Volume Settings");
            put32(OC14 + 0x70u, 1); resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Option. Controller, 2 of 7.") == 0,
                  "Option row change to Controller");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Option. Controller, 2 of 7.") == 0,
                  "Option menu key re-reads the row");
            put32(OC14 + 0x70u, 3); resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Install Data: OFF.") == 0,
                  "Option Install Data row change speaks OFF");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Option. Install Data: OFF, 4 of 7.") == 0,
                  "Option Install Data speaks OFF from the settings block");
            put8(OCFG + 7u, 1); resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Option. Install Data: ON, 4 of 7.") == 0,
                  "Option Install Data speaks ON when the flag flips");
            // Scrolled window: row 5 Auto Save sits at cursor 3 with window start 2.
            put32(OC14 + 0x70u, 3); for (uint32_t i = 0; i < 5u; i++) put32(OC14 + 0x74u + i * 4u, (2u + i) % 7u);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Option. Auto Save: ON, 6 of 7.") == 0,
                  "Option scrolled row names Auto Save with ON");
            put8(OCFG + 8u, 0);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Option. Auto Save: OFF, 6 of 7.") == 0,
                  "Option Auto Save speaks OFF when the flag flips");
            // Row 6 Save and the wrap to row 0 (window start 4).
            put32(OC14 + 0x70u, 3); for (uint32_t i = 0; i < 5u; i++) put32(OC14 + 0x74u + i * 4u, (3u + i) % 7u);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Option. Save, 7 of 7.") == 0,
                  "Option last row Save");
            put32(OC14 + 0x70u, 3); for (uint32_t i = 0; i < 5u; i++) put32(OC14 + 0x74u + i * 4u, (4u + i) % 7u);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Option. Volume Settings, 1 of 7.") == 0,
                  "Option wraps from row 7 to row 1 with the scrolling window");
            // Bad window (not consecutive mod 7) and bad settings magic refuse.
            put32(OC14 + 0x74u + 4u, 3);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "Option non-consecutive window refuses");
            buildOpt(3, 0);
            put32(OCFG, 0x12345678u);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Option. Install Data, 4 of 7.") == 0,
                  "Option Install Data refuses its value on a bad settings magic");
            // Name-entry branch stays first: layer+0x10 ctx vtable 0x08A911A0 still takes over.
            put32(OC10 + 0x40u, 0x08A911A0u);
            put32(OC10 + 0x128u, 32);
            put32(OC10 + 0x12Cu, 0x09C89000u);
            put32(OC10 + 0x134u, 10);
            pututf16(0x09C89000u, "AB");
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strstr(SPOKEN[0], "Player name entry. Name AB. Key") != nullptr,
                  "Option name-entry branch still takes precedence");
        }
    // ---- 20. title screen, first-run path and layer-hosted dialogs (live 2026-12-26) ----
    {
        const uint32_t TL = 0x08E33B40u;
        auto setTitle = [&](uint32_t a, uint32_t b, uint32_t c, uint32_t row) {
            clearRam(); setFingerprints();
            put32(0x08B63CD8u, TL);
            put32(TL + 0x40u, 0x08A8E850u);
            put32(TL + 0x48u, a);
            put32(TL + 0x4Cu, b);
            put32(TL + 0x50u, c);
            put32(TL + 0x94u, row);
        };
        // Press-START splash (live: 2,1,2 / 3,2,3): the title layer is up, no menu row.
        setTitle(2, 1, 2, 0);
        CHECK(oga::AT(&h), "attach for title splash");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Title screen. Press Start to open the menu.") == 0,
              "title splash announces Press Start instead of not in a battle");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Title screen. Press Start to open the menu.") == 0,
              "menu key at the title splash hints at Start, not not tracked");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Title screen. Press Start to open the menu.") == 0,
              "WhereAmI at the title splash");
        // Menu rows animating in (live: 4,2,4): not a menu yet, no false row.
        put32(TL + 0x48u, 4); put32(TL + 0x4Cu, 2); put32(TL + 0x50u, 4);
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 0, "title menu opening transition is silent while rows animate");
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
              "transition frame speaks neither the splash hint nor a menu row");
        // Settled title menu (live: 5,4,5), fresh save: cursor 0 = New Game.
        setTitle(5, 4, 5, 0);
        CHECK(oga::AT(&h), "attach for title menu");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Title menu. New Game, 1 of 3.") == 0,
              "title menu entry names New Game");
        put32(TL + 0x94u, 1); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Load Game.") == 0,
              "title menu row change to Load Game");
        put32(TL + 0x94u, 2); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Install Data.") == 0,
              "title menu row change to Install Data");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Title menu. Install Data, 3 of 3.") == 0,
              "WhereAmI on the title menu");
        resetSaid(); oga::CM(oga::Command::Status);
        CHECK(NSPOKEN >= 1 && strcmp(SPOKEN[0], "Title menu. Install Data, 3 of 3.") == 0,
              "Status on the title menu");
        put32(TL + 0x94u, 3); resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
              "title menu cursor out of range refuses");
        put32(TL + 0x94u, 0); put32(TL + 0x40u, 0x08A84748u);
        resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
              "title vtable mismatch is not a title menu");

        // Layer-hosted Yes/No dialogs (DIALOG_PTR 0): name confirm and save confirm.
        auto setLayerDialog = [&](uint32_t vt, uint32_t cur) {
            clearRam(); setFingerprints();
            put32(0x08B63CD8u, 0x08E42F40u);
            put32(0x08E42F40u + 0x40u, vt);
            put32(0x08E42F40u + 0x7Cu, cur);
            put32(0x08B63D14u, 0);
        };
        setLayerDialog(0x08A8ECE0u, 0);   // "Is this Player Name ok?"
        CHECK(oga::AT(&h), "attach for name confirm dialog");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Confirm. Yes or No. Yes is selected.") == 0,
              "layer-hosted name confirm reads Yes");
        put32(0x08E42F40u + 0x7Cu, 1); resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "No.") == 0, "layer-hosted name confirm cursor change");
        resetSaid(); oga::CM(oga::Command::WhereAmI);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Confirm. Yes or No. No is selected.") == 0,
              "WhereAmI on a layer-hosted confirm");
        setLayerDialog(0x08A763E8u, 0);   // "Save the Save Data to storage media?" default Yes
        CHECK(oga::AT(&h), "attach for save confirm dialog");
        resetSaid(); oga::FR();
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Confirm. Yes or No. Yes is selected.") == 0,
              "layer-hosted save confirm reads Yes");
        put32(0x08E42F40u + 0x7Cu, 2); resetSaid(); oga::CM(oga::Command::MenuNext);
        CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
              "layer-hosted confirm cursor out of range refuses");

        // Layer-hosted message popup (vtable 0x08A75AD8): the boot autosave notice and the
        // first-run "Enter Player Name." notice; page/body come from the popup record.
        {
            const uint32_t POP = 0x08E33BC0u;
            clearRam(); setFingerprints(); beginNameTables(); put8(MTABLE, 100);
            addMsg(878, "This game supports autosave.\nWhen your storage media access indicator is flashing, please do not remove the storage media.");
            put32(0x08B63CD8u, POP);
            put32(POP + 0x40u, 0x08A75AD8u);
            put32(POP + 0x89Cu, 0);
            put32(POP + 0x8ACu, 1);
            for (uint32_t i = 0; i < 8; i++) {
                put32(POP + 0x8B0u + i * 0x1Cu, 0xFFFFFFFFu);
                put32(POP + 0x8B4u + i * 0x1Cu, 0xFFFFFFFFu);
            }
            put32(POP + 0x8B0u, 0xFFFFFFFFu);
            put32(POP + 0x8B4u, 878);
            put32(0x08B63D14u, 0);
            CHECK(oga::AT(&h), "attach for layer message popup");
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strncmp(SPOKEN[0], "Message. This game supports autosave. When your storage media access indicator is flashing", 90) == 0,
                  "boot autosave popup at the layer reads its body");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strstr(SPOKEN[0], "This game supports autosave.") != nullptr,
                  "popup re-reads on a menu key");
            put32(POP + 0x8B4u, 7777);
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "This menu is not tracked yet.") == 0,
                  "popup with an unresolvable body refuses");
            put32(0x08B63D14u, 0);
        }

        // First-run (New Game) player-name entry: LAYER_PTR 0, context at 0x08A8F424.
        {
            const uint32_t NC = 0x08E31100u, NB = 0x08E311BCu;
            auto setNgName = [&](const char* name) {
                clearRam(); setFingerprints();
                put32(0x08B63CD8u, 0);
                put32(0x08A8F424u, NC);
                put32(NC + 0x04u, 0x08A8ED68u);
                put32(NC + 0xB0u, NB);
                put32(NC + 0xB4u, 2);
                put32(NC + 0xB8u, 10);
                pututf16(NB, name);
            };
            setNgName("AB");
            CHECK(oga::AT(&h), "attach for first-run name entry");
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strstr(SPOKEN[0], "Player name entry. Name AB. Key") != nullptr,
                  "first-run name entry reads the live name buffer");
            setNgName("");
            CHECK(oga::AT(&h), "attach for empty first-run name");
            resetSaid(); oga::FR();
            CHECK(NSPOKEN == 1 && strstr(SPOKEN[0], "Player name entry. Name (empty). Key") != nullptr,
                  "empty first-run name entry speaks (empty)");
            // The "Enter Player Name." popup just before it has the ctx but no field yet.
            clearRam(); setFingerprints();
            put32(0x08B63CD8u, 0);
            put32(0x08A8F424u, NC);
            put32(NC + 0x04u, 0x08A8ED68u);
            CHECK(oga::AT(&h), "attach for name-entry context without a field");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
                  "name-entry context without a field is not claimed");
            setNgName("AB");
            put32(NC + 0x04u, 0x08A84748u);
            CHECK(oga::AT(&h), "attach for bad name-entry class");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
                  "wrong class marker refuses the first-run name entry");
            setNgName("A\x01""B");
            CHECK(oga::AT(&h), "attach for nonprintable name");
            resetSaid(); oga::CM(oga::Command::MenuNext);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
                  "nonprintable name entry text refuses");
        }
    }
    // ---- 21. the pad echo and the frame watch announce one row, once ----
    {
        static char QSAID[16][128]; static int NQ = 0;
        struct QCtx { int dummy; } qctx{};
        auto qspeak = [](void*, const char* s, bool, uint32_t) {
            if (NQ < 16) snprintf(QSAID[NQ++], 128, "%s", s);
        };
        oga::AnnounceSink sink{}; sink.speak = qspeak; sink.ctx = &qctx;
        oga::AnnounceConfig cfg{}; cfg.host_reports_done = false;
        cfg.est_base_ms = 1; cfg.est_ms_per_byte = 1;   // ~1 ms/byte, so tick() releases
        oga::AnnounceQueue* q = oga::announce_create(sink, cfg);
        CHECK(q != nullptr, "menu dedupe queue created");
        if (q) {
            const uint32_t TL = 0x08E33B40u;
            auto setTitle = [&](uint32_t row) {
                clearRam(); setFingerprints();
                put32(0x08B63CD8u, TL);
                put32(TL + 0x40u, 0x08A8E850u);
                put32(TL + 0x48u, 5); put32(TL + 0x4Cu, 4); put32(TL + 0x50u, 5);
                put32(TL + 0x94u, row);
            };
            oga::Host hq = h;
            hq.announce_q = q;
            auto tick = [&](int ms) {
                for (int t = 0; t < ms; t++) { hq.now_ms += 1; oga::announce_tick(q, hq.now_ms); }
            };
            setTitle(0);
            hq.now_ms = 5000;
            CHECK(oga::AT(&hq), "attach for menu dedupe");
            NQ = 0;
            oga::FR();
            tick(50);
            CHECK(NQ == 1 && strcmp(QSAID[0], "Title menu. New Game, 1 of 3.") == 0,
                  "title menu entry reaches the queue once");
            // The host defers the D-pad echo past the frame that consumed the press,
            // so the echo reads the row the cursor moved TO. The frame watch then sees
            // the same settled state: same value-bearing key, so no second line.
            NQ = 0;
            put32(TL + 0x94u, 1);
            oga::CM(oga::Command::MenuNext);
            oga::FR();
            tick(50);
            CHECK(NQ == 1 && strcmp(QSAID[0], "Title menu. Load Game, 2 of 3.") == 0,
                  "echo of the moved-to row speaks once; frame watch repeat is deduped");
            // A row the echo did NOT speak is never swallowed: the key carries the row.
            NQ = 0;
            oga::CM(oga::Command::MenuNext);   // echo still reads Load Game
            put32(TL + 0x94u, 2);
            oga::FR();                         // frame watch sees Install Data
            tick(50);
            CHECK(NQ == 2 && strcmp(QSAID[0], "Title menu. Load Game, 2 of 3.") == 0 &&
                  strcmp(QSAID[1], "Install Data.") == 0,
                  "frame watch announces a different row even after an echo in the same group");
            NQ = 0;
            oga::DT();
            oga::announce_destroy(q);
        }
    }
    printf("%d checks, %d failed\n", n, fails);
    return fails ? 1 : 0;
}
