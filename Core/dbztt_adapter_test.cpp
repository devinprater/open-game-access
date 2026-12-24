/*
 * dbztt_adapter_test.cpp — host test for the DBZ: Tenkaichi Tag Team (PSP) adapter,
 * against SYNTHETIC memory built from the measured layout.
 *
 * The mock maps ABSOLUTE PSP RAM addresses (0x08800000..0x09800000) into a 16 MiB
 * buffer, so the adapter reads the same addresses it reads live.
 *
 * What this suite locks down:
 *   1. the registry entry, the game code, and a REAL attach that refuses on a build
 *      whose resident strings do not match;
 *   2. the four measured screen phases (battle, field, menu sentinel, 0/0 inactive)
 *      and that garbage is never mistaken for any of them;
 *   3. the entry announcement and change-only dedupe on the frame watch;
 *   4. the exact words WhereAmI and Status speak, including all four fighter slots
 *      and the battle stats and field position;
 *   5. the honest refusals on the four menu commands;
 *   6. DumpState going to the log channel only, never to speech;
 *   7. the speech reaching the announcement queue when the host provides one.
 */
#include "adapter.h"
#include "announce.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>

static uint8_t RAM[0x01000000];
static const uint32_t RAMBASE = 0x08800000u;
static inline size_t OFF(uint32_t a) { size_t o = (size_t)(a - RAMBASE); return o < sizeof(RAM) ? o : 0; }

static char SPOKEN[128][512]; static int NSPOKEN = 0;
static char LOGGED[128][256]; static int NLOGGED = 0;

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
static void spk(void*, const char* s, bool) { if (NSPOKEN < 128) snprintf(SPOKEN[NSPOKEN++], 512, "%s", s); }
static void lg (void*, const char* s) { if (NLOGGED < 128) snprintf(LOGGED[NLOGGED++], 256, "%s", s); }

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
#define CHECK(c, m) do { n++; if (!(c)) { fails++; printf("FAIL: %s\n", m); } } while (0)

// The measured addresses.
static const uint32_t FBASE = 0x0973CEE0u, FSTRIDE = 0x1A90u;
static const uint32_t FP_UI_NAME = 0x08A73AD0u, FP_ROSTER = 0x08C85C82u;
static const uint32_t STATS = 0x08B49000u, FIELD_POS = 0x08B6A08Cu, FIELD_ALT = 0x08B69E0Cu;

static void clearRam(void) { memset(RAM, 0, sizeof RAM); NSPOKEN = NLOGGED = 0; }
static void setFingerprints(void) {
    putstr(FP_UI_NAME, "40_stage_select_cursor_%02d");
    pututf16(FP_ROSTER, "Goku");
}
static void setSlot(int i, uint32_t cur, uint32_t max, uint32_t gc, uint32_t gm) {
    uint32_t b = FBASE + (uint32_t) i * FSTRIDE;
    put32(b + 0x14, cur); put32(b + 0x18, max);
    put32(b + 0x20, gc);  put32(b + 0x24, gm);
}
static void resetSaid(void) { NSPOKEN = 0; }

static void clearQueue(void) { clearRam(); }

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
    CHECK(a->cue_snapshot == nullptr, "no cue snapshot in the foundation");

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

    // Each half of the fingerprint is load-bearing.
    clearRam(); setFingerprints(); put8(FP_UI_NAME + 5, 'X');
    CHECK(!oga::AT(&h), "corrupt UI name refused");
    clearRam(); setFingerprints(); put8(FP_UI_NAME, 0);
    CHECK(!oga::AT(&h), "truncated UI name refused");
    clearRam(); setFingerprints(); put16(FP_ROSTER + 2, 'X');
    CHECK(!oga::AT(&h), "corrupt roster text refused");
    clearRam(); setFingerprints(); put16(FP_ROSTER + 8, 1);
    CHECK(!oga::AT(&h), "roster terminator must be zero");

    // ---- 3. inactive phase (0/0 slots): boot / title / cutscene ----
    clearRam(); setFingerprints();
    CHECK(oga::AT(&h), "attached for phase tests");
    resetSaid();
    oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Not in a battle.") == 0, "first frame announces phase");
    oga::FR(); oga::FR();
    CHECK(NSPOKEN == 1, "same phase does not repeat");
    resetSaid();
    oga::CM(oga::Command::WhereAmI);
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Not in a battle.") == 0, "inactive WhereAmI");
    resetSaid();
    oga::CM(oga::Command::Status);
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Not in a battle.") == 0, "inactive Status");

    // ---- 4. battle phase: four slots read, numbered, only populated ones spoken ----
    // Measured shape: story battle read slots 2/3 populated and 0/1 empty.
    setSlot(2, 28690, 30000, 86060, 100000);
    setSlot(3, 12840, 30000, 79920, 100000);
    put32(STATS + 0x44, 7460); put32(STATS + 0x54, 20);
    resetSaid();
    oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle.") == 0, "battle entry announced once");
    oga::FR();
    CHECK(NSPOKEN == 1, "battle no repeat while unchanged");
    resetSaid();
    oga::CM(oga::Command::WhereAmI);
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle. Fighter 3, 95 percent. Fighter 4, 42 percent.") == 0,
          "battle WhereAmI names slots 3 and 4 only");
    resetSaid();
    oga::CM(oga::Command::Status);
    CHECK(NSPOKEN == 1 &&
          strcmp(SPOKEN[0],
                 "Fighter 3: 28690 of 30000 health, 86060 of 100000 gauge. "
                 "Fighter 4: 12840 of 30000 health, 79920 of 100000 gauge. "
                 "Max damage 7460, 20 hits.") == 0,
          "battle Status exact line");

    // Training shape: the active pair is slots 0/1 instead — the same reader finds them.
    clearRam(); setFingerprints(); setSlot(0, 30000, 30000, 40040, 100000);
    setSlot(1, 15000, 30000, 1000, 100000);
    resetSaid();
    oga::CM(oga::Command::WhereAmI);
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle. Fighter 1, 100 percent. Fighter 2, 50 percent.") == 0,
          "training pair (slots 1/2) read without hardcoding the story pair");
    // Boundary values: cur == max is populated; cur 0 of a real max is a LOSE slot.
    clearRam(); setFingerprints(); setSlot(1, 0, 30000, 0, 0);
    resetSaid();
    oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Battle. Fighter 2, 0 percent.") == 0, "zero HP of a real max still battle");
    clearRam(); setFingerprints(); setSlot(2, 30000, 30000, 0, 0);
    resetSaid();
    oga::CM(oga::Command::Status);
    CHECK(strcmp(SPOKEN[0], "Fighter 3: 30000 of 30000 health.") == 0,
          "gauge phrase omitted when the gauge max is zero");
    // Garbage must not read as a battle.
    clearRam(); setFingerprints(); setSlot(0, 1065353216u, 1065353216u, 0, 0);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Menu.") == 0, "float 1.0 slots are the menu sentinel, not a battle");
    clearRam(); setFingerprints(); setSlot(0, 40000, 30000, 0, 0);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Screen not recognized.") == 0, "cur > max is not a battle");
    clearRam(); setFingerprints(); setSlot(0, 7, 9, 1, 0);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Screen not recognized.") == 0, "tiny non-zero slots are not a battle");
    clearRam(); setFingerprints(); setSlot(0, 30000, 1065353216u, 0, 0);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Menu.") == 0, "sentinel max with real cur still menu");
    // A battle beats the sentinel when both appear.
    clearRam(); setFingerprints(); setSlot(0, 1065353216u, 1065353216u, 0, 0);
    setSlot(2, 100, 30000, 0, 0);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strncmp(SPOKEN[0], "Battle.", 7) == 0, "battle takes precedence over menu sentinel");

    // ---- 5. field phase: the position triple is the gate ----
    clearRam(); setFingerprints();
    putf(FIELD_POS, 1565.0f); putf(FIELD_POS + 4, -13.0f); putf(FIELD_POS + 8, 1153.0f);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Field.") == 0, "field entry announced");
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Field.") == 0, "field WhereAmI");
    resetSaid(); oga::CM(oga::Command::Status);
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Field. Position X 1565, Y minus 13, Z 1153.") == 0,
          "field Status names the triple");
    // Off-field reads are exponent garbage, zeros, NaN or denormals — none is field.
    clearRam(); setFingerprints();
    putf(FIELD_POS, 0.0f); putf(FIELD_POS + 4, -2199023255552.0f); putf(FIELD_POS + 8, -9087579324416.0f);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Not in a battle.") == 0, "exponent garbage is not field");
    clearRam(); setFingerprints();
    putf(FIELD_POS, 0.0f); putf(FIELD_POS + 4, 0.0f); putf(FIELD_POS + 8, 0.0f);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Not in a battle.") == 0, "zero triple is not field");
    clearRam(); setFingerprints();
    putf(FIELD_POS, 1.0e-36f); putf(FIELD_POS + 4, -7.0e-15f); putf(FIELD_POS + 8, -3.0e-19f);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Not in a battle.") == 0, "denormal noise is not field");
    clearRam(); setFingerprints();
    putf(FIELD_POS, NAN); putf(FIELD_POS + 4, 1.0f); putf(FIELD_POS + 8, 1153.0f);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Not in a battle.") == 0, "NaN is not field");
    clearRam(); setFingerprints();
    putf(FIELD_POS, 1565.0f); putf(FIELD_POS + 4, 0.0f); putf(FIELD_POS + 8, 0.0f);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Field.") == 0, "one horizontal axis is enough for field");
    // The alternate copy is logged, not the gate.
    clearRam(); setFingerprints();
    putf(FIELD_ALT, 1565.0f); putf(FIELD_ALT + 4, -13.0f); putf(FIELD_ALT + 8, 1153.0f);
    resetSaid(); oga::CM(oga::Command::WhereAmI);
    CHECK(strcmp(SPOKEN[0], "Not in a battle.") == 0, "alt position copy alone is not the field gate");

    // ---- 6. phase changes announce once each ----
    clearRam(); setFingerprints();
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Not in a battle.") == 0, "inactive entry");
    setSlot(2, 20000, 30000, 0, 0);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle.") == 0, "inactive to battle announces");
    clearRam(); setFingerprints();
    putf(FIELD_POS, 1600.0f); putf(FIELD_POS + 4, -10.0f); putf(FIELD_POS + 8, 1150.0f);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Field.") == 0, "battle to field announces");
    clearRam(); setFingerprints(); setSlot(0, 1065353216u, 1065353216u, 0, 0);
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu.") == 0, "field to menu announces");
    clearRam(); setFingerprints();
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Not in a battle.") == 0, "menu to inactive announces");

    // ---- 7. menu refusals ----
    {
        const oga::Command menus[4] = { oga::Command::MenuNext, oga::Command::MenuPrev,
                                        oga::Command::MenuLeft, oga::Command::MenuRight };
        for (int i = 0; i < 4; i++) {
            resetSaid();
            oga::CM(menus[i]);
            CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Menu rows are not tracked yet.") == 0,
                  "menu command refuses in words");
        }
    }

    // ---- 8. DumpState goes to the log only ----
    clearRam(); setFingerprints();
    setSlot(2, 28690, 30000, 86060, 100000); setSlot(3, 12840, 30000, 79920, 100000);
    put32(STATS + 0x44, 7460); put32(STATS + 0x54, 20);
    putf(FIELD_POS, -2199023255552.0f); putf(FIELD_POS + 4, 0.0f); putf(FIELD_POS + 8, 0.0f);
    putf(FIELD_ALT, 1565.0f); putf(FIELD_ALT + 4, -13.0f); putf(FIELD_ALT + 8, 1153.0f);
    resetSaid(); NLOGGED = 0;
    oga::CM(oga::Command::DumpState);
    CHECK(NSPOKEN == 0, "DumpState silent");
    CHECK(NLOGGED == 7, "DumpState writes the phase, four slots, stats and field lines");
    CHECK(NLOGGED > 0 && strstr(LOGGED[0], "DBZTT phase=battle") && strstr(LOGGED[0], "fingerprint=1"),
          "dump phase line");
    CHECK(NLOGGED > 3 && strstr(LOGGED[3], "slot[2] cur=28690 max=30000 gauge=86060 gaugeMax=100000 populated=1"),
          "dump slot line");
    CHECK(NLOGGED > 4 && strstr(LOGGED[4], "slot[3] cur=12840") && strstr(LOGGED[4], "populated=1"),
          "dump second populated slot");
    CHECK(NLOGGED > 1 && strstr(LOGGED[1], "slot[0] cur=0 max=0") && strstr(LOGGED[1], "populated=0"),
          "dump empty slot");
    CHECK(NLOGGED > 5 && strstr(LOGGED[5], "maxDamage=7460 maxHit=20"), "dump stats line");
    CHECK(NLOGGED > 6 && strstr(LOGGED[6], "plausible=0") && strstr(LOGGED[6], "alt 0x08B69E0C=1565.00 -13.00 1153.00"),
          "dump field lines");

    // ---- 9. detach and re-attach ----
    resetSaid(); oga::DT();
    CHECK(!oga::RD(), "detached not ready");
    oga::CM(oga::Command::WhereAmI);
    CHECK(NSPOKEN == 0, "detached command is silent");
    CHECK(oga::AT(&h), "re-attach");
    resetSaid(); oga::FR();
    CHECK(NSPOKEN == 1 && strcmp(SPOKEN[0], "Battle.") == 0, "entry announcement fires again after re-attach");

    // ---- 10. the command speaks through the announcement queue when present ----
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
            clearRam(); setFingerprints(); setSlot(2, 28690, 30000, 0, 0);
            CHECK(oga::AT(&hq), "attach with queue host");
            oga::CM(oga::Command::WhereAmI);
            for (int t = 0; t < 400 && NQ == 0; t++) {
                hq.now_ms += 5;
                oga::announce_tick(q, hq.now_ms);
            }
            CHECK(NQ >= 1 && strcmp(QSPOKEN[0], "Battle. Fighter 3, 95 percent.") == 0,
                  "WhereAmI reaches the queue sink");
            oga::DT();
            oga::announce_destroy(q);
        }
    }

    printf("%d checks, %d failed\n", n, fails);
    return fails ? 1 : 0;
}
