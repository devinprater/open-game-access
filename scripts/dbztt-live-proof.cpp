/*
 * dbztt-live-proof.cpp — run the real dbztt adapter against a LIVE RAM DUMP from
 * PPSSPP running Dragon Ball Z: Tenkaichi Tag Team (ULUS10537).
 *
 * The host test (Core/dbztt_adapter_test.cpp) feeds the adapter synthetic RAM built
 * from the measured layout; this feeds it the REAL bytes of the running game, so
 * the attach fingerprint and the spoken answers are checked against the live image,
 * not against a fixture.
 *
 * Usage:
 *   g++ -std=c++17 -O1 -I Core -o /tmp/dbztt-live-proof scripts/dbztt-live-proof.cpp \
 *       Core/dbztt_adapter.cpp Core/adapters.cpp Core/announce.cpp
 *   ./dbztt-live-proof <dump-0x08800000-24MiB.bin>
 *
 * The dump is main RAM 0x08800000..0x0A000000 taken from the PPSSPP debugger's
 * memory.read (see docs/design/dbztt-memory.md for the recipe).
 */
#include "adapter.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <vector>

static std::vector<uint8_t> g_ram;
static const uint32_t RAMBASE = 0x08800000u;

static inline size_t OFF(uint32_t a) {
    size_t o = (size_t)(a - RAMBASE);
    return o < g_ram.size() ? o : 0;
}
static uint8_t  r8 (void*, uint32_t a) { return g_ram[OFF(a)]; }
static uint16_t r16(void*, uint32_t a) { uint16_t v; memcpy(&v, &g_ram[OFF(a)], 2); return v; }
static uint32_t r32(void*, uint32_t a) { uint32_t v; memcpy(&v, &g_ram[OFF(a)], 4); return v; }
static void spk(void*, const char* s, bool) { printf("LIVE-SAY: %s\n", s); }
static void lg (void*, const char* s) { printf("LIVE-LOG: %s\n", s); }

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
    kSonyPlayStation2, kDbztt;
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

int main(int argc, char** argv) {
    if (argc != 2) { fprintf(stderr, "usage: %s <ram-dump.bin>\n", argv[0]); return 2; }
    FILE* f = fopen(argv[1], "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", argv[1]); return 2; }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    g_ram.resize((size_t) sz);
    if (fread(g_ram.data(), 1, (size_t) sz, f) != (size_t) sz) { fclose(f); return 2; }
    fclose(f);
    printf("LIVE: dump %ld bytes (expected %u for main RAM)\n", sz, 0x01800000u);

    oga::Host h{};
    h.read8 = r8; h.read16 = r16; h.read32 = r32; h.speak = spk; h.log = lg; h.now_ms = 1000;

    const oga::Adapter* a = oga::find_by_game_code("ULUS10537");
    printf("LIVE: registry lookup ULUS10537 -> %s\n", a ? a->id : "(none)");
    if (!a) return 1;
    printf("LIVE: attach -> %s\n", a->attach(&h) ? "true" : "false");
    printf("LIVE: ready -> %s\n", a->ready() ? "true" : "false");
    a->on_frame();
    a->command(oga::Command::WhereAmI);
    a->command(oga::Command::Status);
    a->command(oga::Command::DumpState);
    a->command(oga::Command::MenuNext);
    a->detach();
    return 0;
}
