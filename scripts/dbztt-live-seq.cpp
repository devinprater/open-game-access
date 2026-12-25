/*
 * dbztt-live-seq.cpp — feed a SEQUENCE of live RAM dumps from PPSSPP into the real
 * dbztt adapter and print what it says on each frame, so the combat cues, the pause
 * line and the result transitions are checked against REAL captured game states
 * rather than only synthetic RAM.
 *
 * Usage:
 *   g++ -std=c++17 -O1 -I Core -o /tmp/dbztt-live-seq scripts/dbztt-live-seq.cpp \
 *       Core/dbztt_adapter.cpp Core/adapters.cpp Core/announce.cpp
 *   ./dbztt-live-seq battle1.bin battle2.bin lose.bin win.bin
 *
 * Each dump is main RAM 0x08800000..0x0A000000 taken from the PPSSPP debugger.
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
static void spk(void*, const char* s, bool) { printf("  LIVE-SAY: %s\n", s); }
static void lg (void*, const char* s) { printf("  LIVE-LOG: %s\n", s); }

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

static bool Load(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); return false; }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    g_ram.resize((size_t) sz);
    bool ok = fread(g_ram.data(), 1, (size_t) sz, f) == (size_t) sz;
    fclose(f);
    return ok;
}

int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s <dump1.bin> [dump2.bin ...]\n", argv[0]); return 2; }
    oga::Host h{};
    h.read8 = r8; h.read16 = r16; h.read32 = r32; h.speak = spk; h.log = lg; h.now_ms = 1000;
    const oga::Adapter* a = oga::find_by_game_code("ULUS10537");
    if (!a) { fprintf(stderr, "dbztt not registered\n"); return 1; }
    if (!Load(argv[1])) return 2;
    printf("LIVE-SEQ: attach %s\n", a->attach(&h) ? "true" : "false");
    for (int i = 1; i < argc; i++) {
        if (i > 1) {
            if (!Load(argv[i])) return 2;
            // a dump is a later instant of the same run; the adapter stays attached
        }
        printf("== frame dump %s\n", argv[i]);
        h.now_ms += 16;
        a->on_frame();
    }
    a->detach();
    return 0;
}
