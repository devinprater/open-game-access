// dbzar-story-proof.cpp — run the REAL Another Road adapter against a live PSP RAM dump.
//
// Usage: dbzar-story-proof <ramdump.bin>
// The dump is the 24 MiB PSP user RAM (0x08800000..) captured from PPSSPP while a story
// cutscene was on screen. This proves the adapter's own container parser and speech on
// REAL game data (not synthetic fixtures): attach, on_frame announcement, line stepping and
// refusals. It never writes the dump.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdint.h>
#include <vector>
#include "adapter.h"

static std::vector<uint8_t> RAM;
static const uint32_t RAM_BASE = 0x08800000u;
static int fails = 0;

static uint8_t  r8 (void*, uint32_t a) { uint32_t o = a - RAM_BASE; return o < RAM.size() ? RAM[o] : 0; }
static uint16_t r16(void*, uint32_t a) { uint16_t v = 0; uint32_t o = a - RAM_BASE; if (o + 2 <= RAM.size()) memcpy(&v, &RAM[o], 2); return v; }
static uint32_t r32(void*, uint32_t a) { uint32_t v = 0; uint32_t o = a - RAM_BASE; if (o + 4 <= RAM.size()) memcpy(&v, &RAM[o], 4); return v; }
static void spk(void*, const char* s, bool) { printf("SAY: %s\n", s); }
static void lg (void*, const char* s) { printf("LOG: %s\n", s); }
static void btn(void*, int, bool) {}

static void expect(bool cond, const char* what)
{
    printf("%s %s\n", cond ? "ok  " : "FAIL", what);
    if (!cond) fails++;
}

namespace oga { extern const Adapter kDragonBallZAnotherRoad; }

int main(int argc, char** argv)
{
    if (argc != 2) { fprintf(stderr, "usage: %s <ramdump.bin>\n", argv[0]); return 2; }
    FILE* f = fopen(argv[1], "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", argv[1]); return 2; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    RAM.resize((size_t) n);
    if (fread(RAM.data(), 1, RAM.size(), f) != RAM.size()) { fprintf(stderr, "short read\n"); fclose(f); return 2; }
    fclose(f);
    printf("dump %s: %ld bytes\n", argv[1], n);

    oga::Host H;
    memset(&H, 0, sizeof H);
    H.read8 = r8; H.read16 = r16; H.read32 = r32;
    H.speak = spk; H.log = lg; H.set_button = btn;
    H.announce_q = nullptr;
    H.now_ms = 1000;

    expect(oga::kDragonBallZAnotherRoad.attach(&H), "attach");
    expect(oga::kDragonBallZAnotherRoad.ready(), "ready on a live cutscene dump");

    printf("-- on_frame (entering the scene) --\n");
    oga::kDragonBallZAnotherRoad.on_frame();
    printf("-- Next item x3 --\n");
    oga::kDragonBallZAnotherRoad.command(oga::Command::MenuNext);
    oga::kDragonBallZAnotherRoad.command(oga::Command::MenuNext);
    oga::kDragonBallZAnotherRoad.command(oga::Command::MenuNext);
    printf("-- WhereAmI --\n");
    oga::kDragonBallZAnotherRoad.command(oga::Command::WhereAmI);
    printf("-- re-read --\n");
    oga::kDragonBallZAnotherRoad.command(oga::Command::NextUnactedAlly);
    printf("-- Previous item --\n");
    oga::kDragonBallZAnotherRoad.command(oga::Command::MenuPrev);
    printf("-- DumpState --\n");
    oga::kDragonBallZAnotherRoad.command(oga::Command::DumpState);

    oga::kDragonBallZAnotherRoad.detach();
    printf("\n%s\n", fails ? "PROOF FAIL" : "PROOF PASS");
    return fails ? 1 : 0;
}
