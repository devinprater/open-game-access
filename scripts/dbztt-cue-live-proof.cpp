/*
 * dbztt-cue-live-proof.cpp — run the real dbztt adapter's CueSnapshot over LIVE RAM DUMPS
 * from PPSSPP running Dragon Ball Z: Tenkaichi Tag Team (ULUS10537).
 *
 * Each dump is one frame: the adapter's on_frame() runs, then cue_snapshot() is polled (the
 * order the app's frame loop uses: step the frame, then poll cues). Dumps are fed in argument
 * order, with the host clock advancing 100 ms per dump, so a sequence of field dumps walks
 * the heading tracker exactly as live flight does.
 *
 * Usage:
 *   g++ -std=c++17 -O1 -I Core -o ~/dbztt-cue-live-proof scripts/dbztt-cue-live-proof.cpp \
 *       Core/dbztt_adapter.cpp Core/adapters.cpp Core/announce.cpp
 *   ./dbztt-cue-live-proof <dump1.bin> [dump2.bin ...]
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
static void spk(void*, const char* s, bool) { printf("    LIVE-SAY: %s\n", s); }
static void lg (void*, const char* s) { (void) s; }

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

static bool loadDump(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); return false; }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    g_ram.resize((size_t) sz);
    bool ok = fread(g_ram.data(), 1, (size_t) sz, f) == (size_t) sz;
    fclose(f);
    return ok && sz == 0x01800000;
}

int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s <dump.bin> [...]\n", argv[0]); return 2; }
    oga::Host h{};
    h.read8 = r8; h.read16 = r16; h.read32 = r32; h.speak = spk; h.log = lg;
    h.now_ms = 1000;
    const oga::Adapter* a = oga::find_by_game_code("ULUS10537");
    if (!a || !a->cue_snapshot) { fprintf(stderr, "no dbztt cue snapshot\n"); return 1; }
    for (int i = 1; i < argc; i++) {
        if (!loadDump(argv[i])) { fprintf(stderr, "bad dump %s\n", argv[i]); return 1; }
        if (i == 1) {
            if (!a->attach(&h)) { fprintf(stderr, "attach failed\n"); return 1; }
        }
        h.now_ms += 100;
        a->on_frame();
        oga::CueSnapshot cs{};
        bool ok = a->cue_snapshot(&cs);
        printf("[%s] t=%llu ms  rc=%d\n", argv[i], (unsigned long long) h.now_ms, ok ? 1 : 0);
        if (ok) {
            printf("    CS battle=%d locked=%d field=%d kind=%d dist=%.2f bearing=%.1f "
                   "headingLive=%d elev=%d  foeBeep=%d(hz=%.1f pan=%+.2f) ownBeep=%d(hz=%.1f pan=%+.2f) focus=%d\n",
                   cs.battle ? 1 : 0, cs.locked ? 1 : 0, cs.field ? 1 : 0, cs.kind,
                   cs.dist, cs.bearing_deg, cs.heading_live ? 1 : 0, cs.elevation,
                   cs.foe_beep ? 1 : 0, cs.foe_beep_hz, cs.foe_beep_pan,
                   cs.own_beep ? 1 : 0, cs.own_beep_hz, cs.own_beep_pan,
                   cs.focus_cue ? 1 : 0);
        }
    }
    a->detach();
    return 0;
}
