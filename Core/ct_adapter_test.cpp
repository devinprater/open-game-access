/*
 * ct_adapter_test.cpp — host test for the Chrono Trigger (SNES, USA) reader, against
 * synthetic memory laid out from LIVE reads of the owner's cartridge on this app's own SNES
 * core (2026-11-28; the replay in docs/design/chrono-trigger-adapter.md):
 *   - Crono's Room (002): the lead at offset 02, (0x18A4, 0x08FF) = tile (24, 8); one exit,
 *     record 17 0D 81 01 16 0C 06 (column 23, rows 13-14, to 001);
 *   - Crono's Kitchen (001): the lead at offset 04, (0x0C80, 0x079F) = tile (12, 7); two
 *     exits, 0A 0D 01 F0 03 37 23 (the front door, columns 10-11 row 13, to 1F0) and
 *     09 03 81 02 14 14 0C (the stairs, column 9 rows 3-4, back to 002);
 *   - the party 00 80 80, Crono 70/70 HP, 8/8 MP, level 1; gold 400.
 * Work RAM is 0x7E0000-0x7FFFFF; the ROM's exit table is bank $E5 through the core's ROM window.
 */
#include "adapter.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>

namespace oga { extern const Adapter kChronoTrigger; }

// The registry lists the FE and GBA readers too; this focused test links neither.
namespace oga {
extern const Adapter kFireEmblemShadowDragon;
extern const Adapter kGameBoyAdvance;
static void s_frm() {}
static bool s_att(const Host*) { return false; }
static void s_cmd(Command) {}
static bool s_rdy() { return false; }
static void s_det() {}
const Adapter kFireEmblemShadowDragon = {"fe11", "FE", "YFEE", s_att, s_frm, s_cmd, s_rdy, s_det};
const Adapter kGameBoyAdvance         = {"gba", "GBA", "", s_att, s_frm, s_cmd, s_rdy, s_det};
}

static uint8_t WRAM[0x20000];    // 0x7E0000-0x7FFFFF
static uint8_t ROM[0x400000];    // the SNES core's ROM window, 0xC00000 + file offset
static uint8_t* BANKE5 = ROM + 0x250000;

static bool mapped(uint32_t a, uint8_t** p)
{
    if (a >= 0x7E0000 && a < 0x800000) { *p = &WRAM[a - 0x7E0000]; return true; }
    if (a >= 0xC00000 && a < 0x1000000) { *p = &ROM[a - 0xC00000]; return true; }
    return false;
}
static uint8_t  r8 (void*, uint32_t a) { uint8_t* p; return mapped(a, &p) ? *p : 0; }
static uint16_t r16(void* c, uint32_t a) { return (uint16_t) (r8(c, a) | (r8(c, a + 1) << 8)); }
static uint32_t r32(void* c, uint32_t a) { return r16(c, a) | ((uint32_t) r16(c, a + 2) << 16); }

static char SPOKEN[128][400]; static int NSPOKEN = 0;
static bool INTERRUPT[128];
static char LOGGED[64][256];  static int NLOGGED = 0;
static void spk(void*, const char* s, bool i) { if (NSPOKEN < 128) { INTERRUPT[NSPOKEN] = i; snprintf(SPOKEN[NSPOKEN++], 400, "%s", s); } }
static void lg(void*, const char* s) { if (NLOGGED < 64) snprintf(LOGGED[NLOGGED++], 256, "%s", s); }

static void w8 (uint32_t a, uint8_t v)  { uint8_t* p; if (mapped(a, &p)) *p = v; }
static void w16(uint32_t a, uint16_t v) { w8(a, (uint8_t) v); w8(a + 1, (uint8_t) (v >> 8)); }

static int g_fail = 0, g_pass = 0;
static void check(bool c, const char* what)
{
    if (c) { g_pass++; return; }
    g_fail++;
    printf("FAIL: %s\n", what);
    for (int i = 0; i < NSPOKEN; i++) printf("   spoken[%d]: %s\n", i, SPOKEN[i]);
    for (int i = 0; i < NLOGGED; i++) printf("   logged[%d]: %s\n", i, LOGGED[i]);
}
static bool saidExact(const char* line) { for (int i = 0; i < NSPOKEN; i++) if (!strcmp(SPOKEN[i], line)) return true; return false; }
static bool said(const char* s) { for (int i = 0; i < NSPOKEN; i++) if (strstr(SPOKEN[i], s)) return true; return false; }
static int loggedCount(const char* s) { int n = 0; for (int i = 0; i < NLOGGED; i++) if (strstr(LOGGED[i], s)) n++; return n; }
static void clear(void) { NSPOKEN = 0; NLOGGED = 0; oga::AdapterSpeechReset(); }

static const oga::Adapter* A = &oga::kChronoTrigger;
static void frames(int n) { for (int i = 0; i < n; i++) A->on_frame(); }

static const uint32_t R = 0x7E0000;
static void loc(unsigned l) { w16(R + 0x100, (uint16_t) l); }
static void lead(uint8_t off, uint16_t x, uint16_t y)
{
    w8(R + 0x197, off); w16(R + 0x1800 + off, x); w16(R + 0x1880 + off, y);
    w8(R + 0x1D1E, 0x3F); w8(R + 0x1D1F, 0x3F);   // both rooms are 64 x 64 (measured)
}

/// The exit table as the ROM holds it: u16 pointers (into bank $E5) per location, then records.
static void exitTable(void)
{
    // locations 0..3: 000 none, 001 two records, 002 one record, 003 none.
    w16(0xE50000 + 0 * 2, 0x0400);
    w16(0xE50000 + 1 * 2, 0x0400);
    w16(0xE50000 + 2 * 2, 0x040E);
    w16(0xE50000 + 3 * 2, 0x0415);
    w16(0xE50000 + 4 * 2, 0x0415);
    const uint8_t kitchen[14] = { 0x0A, 0x0D, 0x01, 0xF0, 0x03, 0x37, 0x23,
                                  0x09, 0x03, 0x81, 0x02, 0x14, 0x14, 0x0C };
    const uint8_t bedroom[7] = { 0x17, 0x0D, 0x81, 0x01, 0x16, 0x0C, 0x06 };
    memcpy(&BANKE5[0x0400], kitchen, sizeof kitchen);
    memcpy(&BANKE5[0x040E], bedroom, sizeof bedroom);
}

/// The house's collision planes, a layout of our own around the measured exits (the real map
/// is not copied): at (y << 8) | x, the shape byte $7E30C0 (shape = b0 >> 2), the height byte
/// $7E7040, the treasure plane $7E70C0 (bit 7 clear = a chest). Everything is wall (shape 1,
/// height 0x81: the solid tail's plane 0) except:
///   bedroom: floor cols 19-24 rows 5-9 and cols 19-21 rows 10-12; then stairs, slope tiles
///            (shape 0x17) as the live ones are: a diagonal of FULLY open ones (height 0x89,
///            both tails plane 1) at (22,13) and (23,14), beside HALF open ones (0x88: the walk
///            tail plane 0, solid) at (21,13) and (23,13). The exit is column 23 rows 13-14;
///   kitchen: floor cols 11-13 rows 3-12, the stairs cols 9-10 rows 3-4, the front door
///            (10,13), (11,13).
static void setTile(int x, int y, uint8_t shape, uint8_t height)
{
    uint32_t i = ((uint32_t) y << 8) | (uint32_t) x;
    w8(R + 0x30C0 + i, (uint8_t) (shape << 2)); w8(R + 0x7040 + i, height); w8(R + 0x70C0 + i, 0x80);
}
static void house(void)
{
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) setTile(x, y, 1, 0x81);
    for (int y = 5; y <= 9; y++) for (int x = 19; x <= 24; x++) setTile(x, y, 0, 0x01);
    for (int y = 10; y <= 12; y++) for (int x = 19; x <= 21; x++) setTile(x, y, 0, 0x01);
    setTile(22, 13, 0x17, 0x89); setTile(23, 14, 0x17, 0x89);
    setTile(21, 13, 0x17, 0x88); setTile(23, 13, 0x17, 0x88);
    for (int y = 3; y <= 12; y++) for (int x = 11; x <= 13; x++) setTile(x, y, 0, 0x01);
    for (int y = 3; y <= 4; y++) for (int x = 9; x <= 10; x++) setTile(x, y, 0, 0x01);
    setTile(10, 13, 0, 0x01); setTile(11, 13, 0, 0x01);
    w8(R + 0x155, 1);   // the player's plane
}

static void party(void)
{
    w8(R + 0x2980, 0x00); w8(R + 0x2981, 0x80); w8(R + 0x2982, 0x80);
    uint32_t c = R + 0x2600;
    w16(c + 3, 70); w16(c + 5, 70); w16(c + 7, 8); w16(c + 9, 8); w8(c + 0x12, 1);
    uint32_t m = R + 0x2600 + 0x50;   // Marle's block (HP 65 measured live at $2653)
    w16(m + 3, 65); w16(m + 5, 65); w16(m + 7, 12); w16(m + 9, 12); w8(m + 0x12, 1);
    w16(R + 0x2C53, 400); w8(R + 0x2C55, 0);
}

static void bedroom(void) { loc(0x002); lead(0x02, 0x18A4, 0x08FF); w8(R + 0x11F, 1); w8(R + 0x117, 0); }

int main(void)
{
    oga::Host host{};
    host.read8 = r8; host.read16 = r16; host.read32 = r32; host.speak = spk; host.log = lg;

    check(oga::find_by_game_code("crc:2d206bf7") == A, "the USA cartridge's CRC selects the reader");
    check(oga::find_by_game_code("crc:777aac2f") != A, "...and A Link to the Past's does not");
    check(A->notes && strstr(A->notes, "Chrono Trigger, USA"), "the library notes name the supported version");

    memset(WRAM, 0, sizeof WRAM);
    exitTable();
    house();
    party();
    // The dictionary at file 0x1EFA00: 128 u16 pointers, each - 0xFA00 -> [len][tokens].
    // Entry 0 (token 0x21) = "the", at offset 0x100.
    w16(0xDEFA00, 0xFA00 + 0x100);
    ROM[0x1EFA00 + 0x100] = 3; ROM[0x1EFA00 + 0x101] = 0xCD; ROM[0x1EFA00 + 0x102] = 0xC1; ROM[0x1EFA00 + 0x103] = 0xBE;
    for (int i = 1; i < 128; i++) w16(0xDEFA00 + (uint32_t) i * 2, 0xFA00 + 0x100);
    check(A->attach(&host), "attach");
    check(A->ready(), "ready once attached");

    // ---- the title's attract demo: scenes from all over the game, none of them the player's ----
    clear();
    w8(R + 0x10057, 0x04);
    loc(0x1B6); frames(40);   // the demo's courtroom
    loc(0x0A4); frames(40);
    check(NSPOKEN == 0, "the attract demo's scenes are not announced");
    A->command(oga::Command::WhereAmI);
    check(saidExact("The title demo is playing."), "Where Am I during the demo says so");
    clear();
    A->command(oga::Command::Guide);
    check(saidExact("The title demo is playing."), "Guide during the demo says so too, not the demo room's exits");
    w8(R + 0x10057, 0x00);

    // ---- the load screen and the title are not announced as places ----
    clear();
    loc(0x000); frames(40);
    loc(0x1B1); w8(R + 0x197, 0x80); frames(40);
    check(NSPOKEN == 0, "the load screen and the title are not announced");
    A->command(oga::Command::WhereAmI);
    check(saidExact("Title screen."), "Where Am I on the title says so");
    // LIVE: at the title the party bytes hold the attract demo's party, not the player's.
    clear();
    A->command(oga::Command::Status);
    A->command(oga::Command::NextAlly);
    check(NSPOKEN == 2 && saidExact("No game in progress.") && !said("Crono"),
          "Status and the party walk at the title do not read the demo's party");

    // ---- arriving in Crono's Room: announced once the location settles ----
    clear();
    bedroom();
    w8(R + 0x117, 0x80);   // the transfer still pending
    frames(40);
    check(NSPOKEN == 0, "no announcement while a transfer is pending");
    w8(R + 0x117, 0x00);
    frames(1);
    check(saidExact("Crono's Room."), "arrival is announced by the room's name");
    frames(60);
    check(NSPOKEN == 1, "...once");

    clear();
    A->command(oga::Command::WhereAmI);
    check(saidExact("Crono's Room. 1 exit."), "Where Am I: the room and its exit count");
    check(INTERRUPT[0], "...as a High answer");
    w8(R + 0x11F, 0);
    clear();
    A->command(oga::Command::WhereAmI);
    check(saidExact("Crono's Room. 1 exit. The game has control."), "Where Am I says when the game has control");
    w8(R + 0x11F, 1);

    clear();
    A->command(oga::Command::Guide);
    check(saidExact("To Crono's Kitchen: 3 tiles left, 4 down, then 2 down-right. 1 of 1."),
          "Guide: the stairs' destination from the ROM record, and a walking route from (24,8): round the block, then "
          "diagonally down the fully open stair tiles (fewest turns among the shortest)");
    // A chest in the way ($70C0 bit 7 clear) is solid: the route goes round it.
    w8(R + 0x70C0 + (11 << 8) + 21, 0x00);
    clear();
    A->command(oga::Command::Guide);
    check(saidExact("To Crono's Kitchen: 4 tiles left, 4 down, 1 right, then 2 down-right. 1 of 1."),
          "a chest on the route is walked round");
    w8(R + 0x70C0 + (11 << 8) + 21, 0x80);
    // ---- people (C0/9923): slots $7F2000 x 2 down to 2; on screen ($0F00), active ($1100
    // bit 7 clear), not the party ($0197/$0199/$019B), solid ($1B01 bit 0) ----
    auto person = [](uint8_t slot, uint16_t x, uint16_t y, uint8_t solid, uint8_t flags) {
        w8(R + 0x0F00 + slot, 0x80); w8(R + 0x1100 + slot, flags); w8(R + 0x1B01 + slot, solid);
        w16(R + 0x1800 + slot, x); w16(R + 0x1880 + slot, y);
    };
    w8(0x7F2000, 8);                              // slots 0x10 down to 2
    person(0x10, 0x1580, 0x0A80, 0x01, 0x04);    // standing at (21,10), on the route's column
    clear();
    A->command(oga::Command::Guide);
    check(saidExact("To Crono's Kitchen: 4 tiles left, 4 down, 1 right, then 2 down-right. 1 of 1."),
          "a solid person standing on the route is walked round");
    w8(R + 0x1B01 + 0x10, 0x00);
    clear();
    A->command(oga::Command::Guide);
    check(saidExact("To Crono's Kitchen: 3 tiles left, 4 down, then 2 down-right. 1 of 1."), "...one who is not solid is not");
    w8(R + 0x1B01 + 0x10, 0x01); w8(R + 0x1100 + 0x10, 0x84);
    clear();
    A->command(oga::Command::Guide);
    check(saidExact("To Crono's Kitchen: 3 tiles left, 4 down, then 2 down-right. 1 of 1."), "...nor one who is inactive");
    w8(R + 0x1100 + 0x10, 0x04); w8(R + 0x0199, 0x10);
    clear();
    A->command(oga::Command::Guide);
    check(saidExact("To Crono's Kitchen: 3 tiles left, 4 down, then 2 down-right. 1 of 1."), "...nor a party member");
    w8(R + 0x0199, 0x80);
    w8(R + 0x0F00 + 0x10, 0x00);
    clear();
    A->command(oga::Command::Guide);
    check(saidExact("To Crono's Kitchen: 3 tiles left, 4 down, then 2 down-right. 1 of 1."), "...nor one off screen");
    // Someone in the only way through: the route through them, saying so (people move).
    person(0x10, 0x1580, 0x0C80, 0x01, 0x04);    // at (21,12), the stairs' only entry
    clear();
    A->command(oga::Command::Guide);
    check(saidExact("To Crono's Kitchen: 3 tiles left, 4 down, then 2 down-right, but someone is in the way. 1 of 1."),
          "when only people block the way, the route is given and says someone is in the way");
    // Off the tile's centre, one person blocks the next tile too (within 0xE0 of its centre).
    person(0x10, 0x1510, 0x0980, 0x01, 0x04);    // x 0x1510: within 0xE0 of the centres of tiles 20 and 21
    w8(R + 0x0F00 + 0x10, 0x80);
    clear();
    A->command(oga::Command::Guide);
    check(saidExact("To Crono's Kitchen: 5 tiles left, 4 down, 2 right, then 2 down-right. 1 of 1."),
          "a person off a tile's centre blocks the neighbouring tile too: columns 20 and 21 of row 9 here");
    w8(R + 0x0F00 + 0x10, 0x00);
    w8(0x7F2000, 0);

    // A half wall (shape 0x19: its top half is the SOLID part) with height 0x88 like the bedroom's
    // railing (LIVE): the walk part's plane is 0, so its lower half is closed and it cannot be
    // crossed up-down; the walker's probes sweep through it (C0/9AD3, the probes of C0/8A6D).
    setTile(21, 10, 0x19, 0x88);
    clear();
    A->command(oga::Command::Guide);
    check(saidExact("To Crono's Kitchen: 4 tiles left, 4 down, 1 right, then 2 down-right. 1 of 1."),
          "a half wall (0x19) is not crossed up or down");
    setTile(21, 10, 0, 0x01);
    // More than four legs: the first three, then how many more.
    setTile(20, 9, 1, 0x81); setTile(21, 11, 1, 0x81);
    for (int y = 10; y <= 12; y++) setTile(19, y, 1, 0x81);
    clear();
    A->command(oga::Command::Guide);
    check(said("To Crono's Kitchen: ") && said(", then 3 more legs. 1 of 1."),
          "a long route says its first three legs and how many more");
    for (int y = 10; y <= 12; y++) setTile(19, y, 0, 0x01);
    setTile(20, 9, 0, 0x01); setTile(21, 11, 0, 0x01);
    // On another height plane the floor is solid (the height gate, C0/9C37): no route is
    // invented; the straight offset is said as that, and the failure is logged.
    w8(R + 0x155, 2);
    clear();
    A->command(oga::Command::Guide);
    check(saidExact("To Crono's Kitchen: 1 tile left, 5 down, no walkable route found. 1 of 1."),
          "with no walkable route, Guide gives the offset and says there is no route");
    check(loggedCount("no route at loc=002 from (24,8)") == 1, "...and logs it");
    // Plane 3 (between planes) walks onto either: the route is back.
    w8(R + 0x155, 3);
    clear();
    A->command(oga::Command::Guide);
    check(saidExact("To Crono's Kitchen: 3 tiles left, 4 down, then 2 down-right. 1 of 1."), "from plane 3 the floor is open again");
    w8(R + 0x155, 1);

    // ---- following the route: each turn says what is left (legs end at (21,8), (21,12), (23,14)) ----
    {
        auto at = [](int tx, int ty) { lead(0x02, (uint16_t) (tx * 256 + 0x80), (uint16_t) (ty * 256 + 0x80)); frames(1); };
        A->command(oga::Command::Guide);
        clear();
        at(23, 8); at(22, 8);
        check(NSPOKEN == 0, "walking a leg says nothing until its turn");
        at(21, 8);
        check(saidExact("4 tiles down, then 2 down-right."), "reaching a turn says the rest of the route from there");
        at(21, 9); at(21, 10); at(21, 11);
        check(NSPOKEN == 1, "...once");
        at(21, 12);
        check(NSPOKEN == 2 && saidExact("2 tiles down-right."), "the next turn says the last leg");
        at(22, 13); at(23, 14);
        check(NSPOKEN == 2, "arriving says nothing more: the exit says the rest");
        at(24, 8);
        check(NSPOKEN == 2, "...and the route is over");
        // Cutting a corner: reaching a later leg's end moves on to it.
        A->command(oga::Command::Guide);
        clear();
        at(21, 12);
        check(saidExact("2 tiles down-right."), "reaching a later leg's end skips ahead to it");
        // Straying: more than a tile from the leg being walked.
        lead(0x02, 0x18A4, 0x08FF); frames(1);
        A->command(oga::Command::Guide);
        clear();
        at(24, 7);
        check(NSPOKEN == 0, "a tile off the leg is still on the route (the stairs slide the walker)");
        at(24, 6);
        check(saidExact("Off the route."), "two tiles off it is off the route, and says so");
        at(21, 8);
        check(NSPOKEN == 1, "...and the route is no longer followed");
        // A text box at a turn: wait for it to close.
        lead(0x02, 0x18A4, 0x08FF); frames(1);
        A->command(oga::Command::Guide);
        clear();
        w8(R + 0x129, 7);
        at(21, 8);
        check(NSPOKEN == 0, "no route speech while a text box is up");
        w8(R + 0x129, 0); frames(1);
        check(saidExact("4 tiles down, then 2 down-right."), "...the turn is said once it closes");
        // Another room ends the route.
        loc(0x001); frames(1); loc(0x002); frames(1);
        clear();
        at(21, 12);
        check(NSPOKEN == 0, "a room change ends the route");
        lead(0x02, 0x18A4, 0x08FF); frames(1);
    }

    // ---- footsteps and wall bumps: the cue snapshot's one-shots ----
    {
        int steps = 0, bumps = 0;
        auto poll = [&]() {
            oga::CueSnapshot c{};
            if (A->cue_snapshot && A->cue_snapshot(&c)) { steps += c.footstep; bumps += c.wall_bump; }
        };
        auto walk = [&](int dx, int dy, int n) {   // move the lead dx, dy per frame for n frames
            for (int i = 0; i < n; i++) {
                w16(R + 0x1800 + 2, (uint16_t) (r16(nullptr, R + 0x1800 + 2) + dx));
                w16(R + 0x1880 + 2, (uint16_t) (r16(nullptr, R + 0x1880 + 2) + dy));
                frames(1); poll();
            }
        };
        bedroom(); frames(2); poll();
        steps = bumps = 0;
        oga::CueSnapshot none{};
        check(!A->cue_snapshot(&none), "the cue snapshot is empty when nothing happened (fail-closed)");
        walk(-0x10, 0, 16);
        check(steps == 1 && bumps == 0, "a tile walked (16 frames at 0x10, the live walking speed) is one footstep");
        walk(-0x10, 0, 8); walk(0, 0, 20); walk(-0x10, 0, 8);
        check(steps == 2, "half a tile, a pause, half a tile: the fraction survives the pause");
        walk(0x10, 0x10, 16);
        check(steps == 3, "a diagonal stair tile is one step (the larger axis), not two");
        walk(0, 0x10, 8); walk(0, 0x300, 1); walk(0, 0x10, 15);
        check(steps == 3, "a jump of more than a tile in a frame is not walking, and discards the fraction");
        walk(0, 0x10, 1);
        check(steps == 4, "...the count restarts after it");
        w8(R + 0x11F, 0);
        walk(0x10, 0, 32);
        check(steps == 4, "no footsteps while the game has control (a scripted walk)");
        w8(R + 0x11F, 1);
        walk(0, 0, 1);
        w8(R + 0x129, 7);
        walk(0x10, 0, 32);
        check(steps == 4, "no footsteps while a text box is up");
        w8(R + 0x129, 0);
        walk(0, 0, 2);
        // Pushing a direction without moving: the game's intent bytes $1D2C/$1D2D.
        w8(R + 0x1D2C, 0xF0);
        walk(0, 0, 1);
        check(bumps == 0, "one frame of pushing is not yet a bump");
        walk(0, 0, 1);
        check(bumps == 1, "pushing into a wall bumps once the push holds");
        walk(0, 0, 29);
        check(bumps == 1, "...not every frame");
        walk(0, 0, 1);
        check(bumps == 2, "...and again each half second while it lasts");
        walk(-0x10, 0, 4);
        w8(R + 0x1D2C, 0x00);
        walk(0, 0, 40);
        check(bumps == 2, "standing still without pushing is no bump");
        w8(R + 0x1D2D, 0x10);
        walk(0, 0, 2);
        check(bumps == 3, "the Y intent bumps too");
        // A hitch: still for a few frames with the game's applied velocity set ($1D32/$1D33):
        // LIVE at a walk's start and mid-walk. Not a wall.
        w8(R + 0x1D2D, 0x00); walk(0, 0, 1);
        w8(R + 0x1D2D, 0x10); w8(R + 0x1D33, 0x10);
        walk(0, 0, 8);
        check(bumps == 3, "a hitch (intent, still, the game's velocity still set) is not a bump");
        w8(R + 0x1D33, 0x00);
        walk(0, 0, 3);
        check(bumps == 4, "pushing again after the hitch bumps");
        w8(R + 0x1D2D, 0x00); walk(0, 0, 1);    // let go for a frame, then push again
        w8(R + 0x1D2D, 0x10); walk(0, 0, 2);
        check(bumps == 5, "letting go and pushing again is a new push: it bumps at once");
        w8(R + 0x1D2D, 0x00);
        walk(0, 0, 2);
        // A new room starts the count afresh: no step from the old room's fraction.
        walk(0x10, 0, 8);                 // with the 4 frames above: three quarters of a tile
        loc(0x001); walk(0x10, 0, 6);     // without the reset, this would complete the step
        check(steps == 4, "a new room starts the step count afresh");
        bedroom(); frames(2); poll();
    }

    // ---- down the stairs into the kitchen ----
    clear();
    loc(0x001); lead(0x04, 0x0C80, 0x079F);
    frames(30);
    check(saidExact("Crono's Kitchen."), "the kitchen is announced");
    clear();
    A->command(oga::Command::WhereAmI);
    check(saidExact("Crono's Kitchen. 2 exits."), "the kitchen has two exits");
    clear();
    A->command(oga::Command::Guide);
    A->command(oga::Command::Guide);
    A->command(oga::Command::Guide);
    check(strcmp(SPOKEN[0], "To the Present world map: 1 tile left, then 6 down. 1 of 2.") == 0,
          "Guide: the front door leads to the Present world map (dest 1F0 from b3 F0 + b4 bit 0)");
    check(strcmp(SPOKEN[1], "To Crono's Room: 3 tiles up, then 3 left. 2 of 2.") == 0,
          "...the stairs back up, to the near end of the span (row 4)");
    check(strcmp(SPOKEN[2], SPOKEN[0]) == 0, "...and Guide wraps");
    clear();
    lead(0x04, 0x0A80, 0x0D10);   // standing on the door (Guide is on the stairs next, then the door)
    A->command(oga::Command::Guide);
    A->command(oga::Command::Guide);
    check(saidExact("To the Present world map: right here. 1 of 2."), "standing on an exit says right here");
    lead(0x04, 0x0C80, 0x079F);

    // ---- the naming screen ----
    clear();
    w8(R + 0xD13, 0x1D); w8(R + 0x117, 0x40);
    frames(1);
    check(saidExact("Naming screen. A types a letter; Start keeps the name shown."), "the naming screen is announced, with how to leave it");
    clear();
    A->command(oga::Command::WhereAmI);
    check(said("Naming screen."), "Where Am I on the naming screen says so");
    clear();
    lead(0x04, 0x7280, 0x6B10);   // LIVE: the naming screen leaves the position at (114, 107)
    A->command(oga::Command::Guide);
    check(saidExact("Naming screen. Start keeps the name shown.") && !said("tiles"),
          "Guide on the naming screen gives no directions from a garbage position");
    lead(0x04, 0x0C80, 0x079F);
    w8(R + 0xD13, 0x01); w8(R + 0x117, 0x00);
    frames(1);
    clear();
    w8(R + 0xD13, 0x1D);   // 1D without the $0117 bit-6 flag is not the naming screen
    frames(2);
    check(NSPOKEN == 0, "context 1D alone does not announce the naming screen");
    w8(R + 0xD13, 0x01);

    // A position outside the room's own map is not turned into directions.
    clear();
    lead(0x04, 0x7280, 0x0700);   // column 114 in a 64-wide room
    A->command(oga::Command::Guide);
    check(said("position unknown") && !said("tiles"), "a tile outside the room's map is reported as unknown");
    lead(0x04, 0x0C80, 0x079F);

    // ---- out the front door: the world map ----
    clear();
    // LIVE: the world map keeps $0117 bit 7 set the whole time it is up, so it is no transfer there.
    loc(0x1F0); w8(R + 0xD13, 0x1D); w8(R + 0x117, 0xC0);   // the world map reuses $0D13: never naming there
    frames(30);
    check(saidExact("World map: Present, 1000 A.D."), "the world map is announced with its era");
    check(!said("Naming"), "the world map is never taken for the naming screen");
    // A world of our own, laid out as the decomp reads the overworld (ow_camera.md, M3-C/D):
    // the lead at pixels $0D84/$0D88; walkability from the BG2 block grid $7E5800 (96 a row)
    // and the block props $7E7000 (2 bytes a block, a nibble per 8-pixel cell; bits 0-1 solid,
    // bit 2 the entrance bit); the entrance records at $7E7E00 (count $1B38); the place names at
    // $06:F400. (These share RAM with the room's planes: house() puts the room back after.)
    {
        memset(&WRAM[0x5800], 0, 0x1800);
        memset(&WRAM[0x7000], 0, 0x200);
        memset(&WRAM[0x7E00], 0, 0x400);
        w8(R + 0x7000 + 1 * 2, 0x33); w8(R + 0x7000 + 1 * 2 + 1, 0x33);   // block 1: solid
        w8(R + 0x7000 + 2 * 2, 0x44); w8(R + 0x7000 + 2 * 2 + 1, 0x44);   // block 2: an entrance, walkable
        // The wall's gap is two blocks whose cells are half solid, so the nibble order matters:
        // block 3 solid in its EVEN cells (high nibble), block 4 in its ODD ones (low). The two
        // free cells side by side are 59 and 60, so the walker passes only at x = 60.
        w8(R + 0x7000 + 3 * 2, 0x30); w8(R + 0x7000 + 3 * 2 + 1, 0x30);
        w8(R + 0x7000 + 4 * 2, 0x03); w8(R + 0x7000 + 4 * 2 + 1, 0x03);
        for (int c = 0; c < 96; c++) w8(R + 0x5800 + 10 * 96 + c, 1);   // a wall, metatile row 10...
        w8(R + 0x5800 + 10 * 96 + 29, 3); w8(R + 0x5800 + 10 * 96 + 30, 4);   // ...with its gap at 29-30
        for (int c = 0; c < 96; c++) w8(R + 0x5800 + 40 * 96 + c, 1);   // and one with none at row 40: the map wraps top to bottom
        w8(R + 0x5800 + 8 * 96 + 30, 2);    // the Hut's door: metatile (30, 8)
        w8(R + 0x5800 + 15 * 96 + 40, 2);   // the Inn's: (40, 15)
        w8(R + 0x5800 + 15 * 96 + 30, 1);   // a rock below the start, so the Inn has one best route
        auto rec = [](int i, uint8_t col, uint8_t row, uint8_t nameId, uint16_t dest) {
            uint32_t r = R + 0x7E00 + (uint32_t) i * 7;
            w8(r, col); w8(r + 1, row); w8(r + 2, nameId); w16(r + 3, dest); w8(r + 5, 1); w8(r + 6, 1);
        };
        rec(0, 0x80 | 30, 8, 3, 0x020);     // the Hut
        rec(1, 0x80 | 31, 9, 3, 0x020);     // the Hut's second cell: the same place, farther
        rec(2, 0x00 | 31, 14, 4, 0x030);    // inactive: not listed
        rec(3, 0x80 | 40, 15, 4, 0x00C);    // the Inn
        w8(R + 0x1B38, 4);
        w16(R + 0x1B32, 0xFFFF);
        // The names, encoded as the game's list holds them: u16 pointers into bank 06.
        w16(0xC6F400 + 3 * 2, 0xF600); w16(0xC6F400 + 4 * 2, 0xF610);
        auto put = [](uint32_t cpu, std::initializer_list<uint8_t> b) { uint32_t o = cpu - 0xC00000; for (uint8_t v : b) ROM[o++] = v; };
        put(0xC6F600, { 0xA7, 0xCE, 0xCD, 0x00 });        // "Hut"
        put(0xC6F610, { 0xA8, 0xC7, 0xC7, 0x00 });        // "Inn"
        w8(R + 0x027C, 1);
        w16(R + 0x0283, 480); w16(R + 0x0285, 240);       // cell (60, 30)
        frames(1);
        clear();
        A->command(oga::Command::WhereAmI);
        check(saidExact("World map: Present, 1000 A.D. Nearest: Hut."), "Where Am I on the world map names the nearest place, from the ROM's list");
        clear();
        A->command(oga::Command::Guide);
        A->command(oga::Command::Guide);
        A->command(oga::Command::Guide);
        check(NSPOKEN == 3 && !strcmp(SPOKEN[0], "To Hut: 13 steps up, then 1 right. 1 of 2."),
              "Guide on the world map: the nearest place first, its route in 8-pixel steps through the wall's one gap");
        check(NSPOKEN == 3 && !strcmp(SPOKEN[1], "To Inn: 21 steps right, then 1 down. 2 of 2."),
              "...then the next, onto the cell where the game takes A (the entrance bit); one place per destination, none inactive");
        check(NSPOKEN == 3 && !strcmp(SPOKEN[2], SPOKEN[0]), "...and it wraps to the nearest again");
        // One cell to the left (x = 59): the walker needs BOTH cells above it free, and cell 58 is
        // solid, so it cannot go up here; it steps right first.
        w16(R + 0x0283, 472);
        clear();
        A->command(oga::Command::Guide);
        A->command(oga::Command::Guide);
        check(NSPOKEN == 2 && !strcmp(SPOKEN[1], "To Hut: 1 step right, 13 up, then 1 right. 1 of 2."),
              "a position is walkable only when both cells above it are (C2/39C3)");
        // Following it, in the world map's steps (the cell is (x + 4) >> 3).
        clear();
        w16(R + 0x0283, 480); frames(1);
        check(saidExact("13 steps up, then 1 right."), "on the world map each turn says the rest too, in steps");
        w16(R + 0x0285, 136); frames(1);
        check(saidExact("1 step right."), "...and the last leg");
        w16(R + 0x0283, 488); frames(1);
        check(NSPOKEN == 2, "...then nothing: the entrance says the rest");
        w16(R + 0x0283, 480); w16(R + 0x0285, 240); frames(1);
        // Close the gap: no route on the map. The straight offset, said as that.
        w8(R + 0x5800 + 10 * 96 + 29, 1); w8(R + 0x5800 + 10 * 96 + 30, 1);
        clear();
        A->command(oga::Command::Guide);
        check(saidExact("To Inn: 21 steps right, then 1 down. 2 of 2."), "the Inn is still reachable");
        clear();
        A->command(oga::Command::Guide);
        check(saidExact("To Hut: 1 step right, 13 steps up, no walking route on the map; the way may go through another place. 1 of 2."),
              "an unreachable place: the straight offset and why there may be no route");
        check(loggedCount("no world route at loc=1F0 from (480,240)") == 1, "...logged");
        w8(R + 0x5800 + 10 * 96 + 29, 3); w8(R + 0x5800 + 10 * 96 + 30, 4);
        // Standing on an entrance: the game's latch $1B32, a byte offset into the records.
        clear();
        w16(R + 0x1B32, 0x0000); frames(1);
        check(saidExact("Hut. A enters."), "stepping onto an entrance says its name and that A enters");
        w16(R + 0x1B32, 0x0007); frames(2);
        check(NSPOKEN == 1, "...once: the door's next cell is the same place");
        A->command(oga::Command::WhereAmI);
        check(saidExact("World map: Present, 1000 A.D. At Hut; A enters."), "Where Am I says the entrance you stand on");
        frames(3);
        check(NSPOKEN == 2, "...and standing there says the place no more");
        w16(R + 0x1B32, 0xFFFF); frames(1);
        w16(R + 0x1B32, 0x0015); frames(1);
        check(saidExact("Inn. A enters."), "another entrance is said when reached");
        w16(R + 0x1B32, 0x0005); frames(1);
        check(NSPOKEN == 3, "a latch that is not a record's offset is not read");
        w16(R + 0x1B32, 0xFFFF); frames(1);
        // Across the map's seam: a place to the far right is nearer by going left (the torus).
        {
            uint32_t r = R + 0x7E00 + 4 * 7;
            w8(r, 0x80 | 95); w8(r + 1, 15); w8(r + 2, 5); w16(r + 3, 0x040);
            w8(R + 0x5800 + 15 * 96 + 95, 2);
            w16(0xC6F400 + 5 * 2, 0xF620);
            put(0xC6F620, { 0xA5, 0xBA, 0xCB, 0x00 });   // "Far"
            w8(R + 0x1B38, 5);
            clear();
            for (int i = 0; i < 4; i++) A->command(oga::Command::Guide);
            check(said("To Far: 61 steps left, then 1 down."), "a route may cross the map's seam (the world map is a torus)");
            // A door of two records (LIVE: Keeper's Dome): the first record's cell walled, the
            // second open -- the route goes to the second.
            uint32_t r5 = R + 0x7E00 + 5 * 7;
            w8(r5, 0x80 | 41); w8(r5 + 1, 15); w8(r5 + 2, 4); w16(r5 + 3, 0x00C);
            w8(R + 0x5800 + 15 * 96 + 40, 1); w8(R + 0x5800 + 15 * 96 + 41, 2);
            w8(R + 0x1B38, 6);
            clear();
            for (int i = 0; i < 4; i++) A->command(oga::Command::Guide);
            check(said("To Inn: 23 steps right, then 1 down."), "a door of several records: the route goes to the one that can be stood on");
            w8(R + 0x5800 + 15 * 96 + 40, 2); w8(R + 0x5800 + 15 * 96 + 41, 0);
            w8(R + 0x1B38, 4);
        }
        // Footsteps on the world map: one per 8-pixel step.
        int steps = 0, bumps = 0;
        auto wpoll = [&]() { oga::CueSnapshot c{}; if (A->cue_snapshot(&c)) { steps += c.footstep; bumps += c.wall_bump; } };
        auto wwalk = [&](int dx, int dy, int n) {
            for (int i = 0; i < n; i++) {
                w16(R + 0x0283, (uint16_t) (r16(nullptr, R + 0x0283) + dx));
                w16(R + 0x0285, (uint16_t) (r16(nullptr, R + 0x0285) + dy));
                frames(1); wpoll();
            }
        };
        wwalk(0, 0, 1); steps = bumps = 0;
        wwalk(1, 0, 16);
        check(steps == 2 && bumps == 0, "on the world map a footstep is each 8-pixel step (1 pixel a frame, measured live)");
        w16(R + 0x00F8, 0x0100);
        wwalk(0, 0, 3);
        check(bumps == 0, "the walker's start-up (a few still frames) is not a bump");
        wwalk(0, 0, 1);
        check(bumps == 1, "pushing the d-pad ($00F8) without moving bumps on the world map");
        w16(R + 0x00F8, 0);
        w8(R + 0x027C, 3);
        wwalk(1, 0, 16);
        check(steps == 2, "no footsteps while the game has the walker ($027C not 1: entering a place)");
        clear();
        A->command(oga::Command::Guide);
        check(saidExact("The game has control."), "Guide while the game has the walker says so");
        w8(R + 0x027C, 1);
        w16(R + 0x0283, 1532); frames(1); wpoll();   // a new baseline at the map's right edge
        w16(R + 0x0283, 1532); frames(1); wpoll();
        w16(R + 0x0283, 4);    frames(1); wpoll();   // 8 pixels on, across the seam (X wraps at 1536)
        check(steps == 3, "walking across the map's seam is one step, not a jump");
        // The ferry: a crossing sailed by script, the ticket's bit copied to $1BA7 at the load.
        w8(R + 0x1BA7, 0x04); w8(R + 0x027C, 0);
        clear();
        A->command(oga::Command::WhereAmI);
        A->command(oga::Command::Guide);
        check(NSPOKEN == 2 && !strcmp(SPOKEN[0], "The ferry to Porre.") && !strcmp(SPOKEN[1], "The ferry to Porre."),
              "on the ferry, Where Am I and Guide say the crossing ($1BA7 bit 2: Truce to Porre)");
        w8(R + 0x1BA7, 0x08);
        clear();
        A->command(oga::Command::WhereAmI);
        check(saidExact("The ferry to Truce."), "...bit 3: Porre to Truce");
        w8(R + 0x117, 0x00); loc(0x038); frames(25); w8(R + 0x117, 0xC0); loc(0x1F0);   // Porre's office, then the crossing
        clear();
        frames(25);
        check(saidExact("The ferry to Truce."), "arriving on the crossing announces the ferry, not the world map");
        clear();
        wpoll(); w16(R + 0x0283, 600); frames(1); wpoll(); w16(R + 0x0283, 640); frames(1); wpoll();
        check(steps == 3, "no footsteps on the crossing (the walker is not the player's)");
        w8(R + 0x1BA7, 0); w8(R + 0x027C, 1);
        // The time gauge ($027C = 8): the era under the cursor, $1BB7, through the gauge's own
        // map list in the ROM (C2:6C97; C2:6CA5 once the story copy $1BA6 reaches CC).
        {
            const uint16_t early[7] = { 0x1D9, 0x1F2, 0x1F7, 0x1F0, 0x1F1, 0x1F4, 0x1F3 };
            const uint16_t late[7]  = { 0x1D9, 0x1F2, 0x1F7, 0x1F0, 0x1F1, 0x1F6, 0x1F3 };
            for (int k = 0; k < 7; k++) { w16(0xC26C97 + k * 2, early[k]); w16(0xC26CA5 + k * 2, late[k]); }
        }
        w8(R + 0x1BA6, 0xAE); w8(R + 0x1BB7, 0x00); w8(R + 0x027C, 0x08);   // 00: left by the last confirm
        clear();
        frames(30);
        check(NSPOKEN == 0, "the gauge's opening waits while $1BB7 still holds a stale era");
        w8(R + 0x1BB7, 0x03);
        frames(1);
        check(saidExact("Time gauge. Present, 1000 A.D., where you are."),
              "opening the time gauge says so, with the era under the cursor (the map you are on)");
        clear();
        w8(R + 0x1BB7, 0x02); frames(1);
        w8(R + 0x1BB7, 0x00); frames(1);
        w8(R + 0x1BB7, 0x05); frames(1);
        check(NSPOKEN == 3 && !strcmp(SPOKEN[0], "Apocalypse, 1999 A.D.") && !strcmp(SPOKEN[1], "The End of Time.")
              && !strcmp(SPOKEN[2], "Dark Ages, 12,000 B.C."),
              "each era the cursor lands on is said, from the ROM list");
        w8(R + 0x1BA6, 0xCC); w8(R + 0x1BB7, 0x04); frames(1); w8(R + 0x1BB7, 0x05);
        clear();
        frames(1);
        check(saidExact("Last Village, 12,000 B.C."), "from story CC the gauge's 12,000 B.C. is the Last Village (C2:6CA5)");
        clear();
        A->command(oga::Command::WhereAmI);
        A->command(oga::Command::Guide);
        check(NSPOKEN == 2 && !strcmp(SPOKEN[0], "World map: Present, 1000 A.D. Time gauge: Last Village, 12,000 B.C.")
              && !strcmp(SPOKEN[1], "Time gauge. Left and Right choose an era; A warps there; B leaves."),
              "in the gauge, Where Am I gives the era under the cursor and Guide the controls");
        clear();
        w8(R + 0x1BA6, 0xAE); w8(R + 0x1BB7, 0x07); frames(2);   // 7 would read the next list's first entry
        check(NSPOKEN == 0, "an index past the list says nothing");
        w8(R + 0x027C, 0x01); w8(R + 0x1BB7, 0x03);
        clear();
        frames(1);
        A->command(oga::Command::WhereAmI);
        check(NSPOKEN == 1 && !strstr(SPOKEN[0], "Time gauge") && strstr(SPOKEN[0], "Nearest:"),
              "with the gauge closed ($027C = 1), the world map's own Where Am I is back");
        w8(R + 0x1BB7, 0x00); w8(R + 0x027C, 0x08);   // never the era you are in: said after 90 frames
        clear();
        frames(89);
        check(NSPOKEN == 0, "...for up to 90 frames");
        frames(2);
        check(saidExact("Time gauge. The End of Time."), "...then the era under the cursor anyway");
        w8(R + 0x027C, 0x01); frames(1);
        w8(R + 0x1BA6, 0x00); w8(R + 0x1BB7, 0x00);
        memset(&WRAM[0x5800], 0, 0x1800);
        memset(&WRAM[0x7000], 0, 0x200);
        memset(&WRAM[0x7E00], 0, 0x400);
        w8(R + 0x1B38, 0);
        house();
    }
    w8(R + 0xD13, 0x01); w8(R + 0x117, 0x00);

    // ---- a battle (op D8: $0117 bit 0 for its length), laid out as the Gato fight read live ----
    {
        auto put = [](uint32_t cpu, std::initializer_list<uint8_t> b) { uint32_t o = cpu - 0xC00000; for (uint8_t v : b) ROM[o++] = v; };
        put(0xCC6500 + 1 * 11, { 0xA8, 0xC6, 0xC9, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF });      // "Imp"
        put(0xCC15C4 + 2 * 11, { 0xA2, 0xCE, 0xCD, 0xFF, 0x74, 0x73, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF });      // "Cut 10"
        put(0xCC15C4 + 4 * 11, { 0x2F, 0xA0, 0xCE, 0xCB, 0xBA, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF });      // "Aura", icon
        put(0xCC6500 + 0x92 * 11, { 0xA6, 0xBA, 0xCD, 0xC8, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF });   // "Gato"
        put(0xCC0B5E + 0xBD * 11, { 0x2A, 0xB3, 0xC8, 0xC7, 0xC2, 0xBC, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF });   // "Tonic"
        put(0xCC0B5E + 0xC6 * 11, { 0x2A, 0xA7, 0xBE, 0xBA, 0xC5, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF });   // "Heal"
        bedroom(); frames(25);
        w8(R + 0xAEFF, 0x00); w8(R + 0xAF00, 0x01); w8(R + 0xAF01, 0xFF);   // seats: Crono, Marle
        w16(R + 0x5E2D + 3, 70); w16(R + 0x5E2D + 5, 70); w16(R + 0x5E2D + 7, 8); w16(R + 0x5E2D + 9, 8);
        w16(R + 0x5EAD + 3, 65); w16(R + 0x5EAD + 5, 65); w16(R + 0x5EAD + 7, 12); w16(R + 0x5EAD + 9, 12);
        for (int k = 0; k < 8; k++) w8(R + 0xAF02 + (uint32_t) k, 0xFF);
        w8(R + 0xAF02 + 0, 0x01); w8(R + 0xAF02 + 1, 0x01); w8(R + 0xAF02 + 3, 0x92);   // 2 Imp, Gato
        w16(R + 0x5FAD + 0 * 0x80 + 3, 9);  w16(R + 0x5FAD + 0 * 0x80 + 5, 9);
        w16(R + 0x5FAD + 1 * 0x80 + 3, 9);  w16(R + 0x5FAD + 1 * 0x80 + 5, 9);
        w16(R + 0x5FAD + 3 * 0x80 + 3, 76); w16(R + 0x5FAD + 3 * 0x80 + 5, 76);
        w8(R + 0x95D5, 0x00); w8(R + 0x95DB, 0x00); w8(R + 0x95DC, 0x00); w8(R + 0x9609, 0);
        clear();
        w8(R + 0x117, 0x01); frames(3);
        check(NSPOKEN == 0, "while the battle boots (its menu seat not yet FF) nothing is said");
        w8(R + 0x95D5, 0xFF); frames(1);
        check(saidExact("Battle: 2 Imp, Gato."), "the battle's start names its enemies, grouped (LIVE: Battle: Gato.)");
        A->command(oga::Command::WhereAmI);
        check(saidExact("In battle. Imp, HP 9 of 9. Imp, HP 9 of 9. Gato, HP 76 of 76."), "Where Am I in a battle lists the foes and their HP");
        A->command(oga::Command::Guide);
        check(saidExact("In battle."), "Guide in a battle says so");
        clear();
        loc(0x001); frames(25);
        check(NSPOKEN == 0, "no place is announced while a battle runs (LIVE: a state loaded mid-fight said the room)");
        loc(0x002); frames(1);
        clear();
        w8(R + 0x95D5, 0x00); frames(1);
        check(saidExact("Crono's turn. Attack."), "a member's command menu opening says whose turn and the row");
        w8(R + 0x95DC, 1); frames(1);
        check(saidExact("Tech.") && INTERRUPT[NSPOKEN - 1], "moving the cursor says the row at once");
        w8(R + 0x9EE3, 0x00);
        w8(R + 0x95DB, 1); frames(1);
        check(saidExact("Tech list.") && !said("a technique"), "opening the tech list says so (id 0: not resolved yet, nothing more)");
        w8(R + 0x9EE3, 0x04); frames(1);
        check(saidExact("Aura."), "the tech list says the resolved tech's name ($9EE3; the icon skipped)");
        w8(R + 0x9EE3, 0x02); frames(1);
        check(saidExact("Cut 10.") && INTERRUPT[NSPOKEN - 1], "...each move at once");
        w8(R + 0x9EE3, 0xFF); frames(1);
        check(saidExact("Empty."), "...an empty entry");
        w8(R + 0x95DB, 0); w8(R + 0x95DC, 2); frames(1);
        check(saidExact("Item."), "...back on the ring, Item");
        // The item list: the battle's own copy at $1580, the shared cursor $95E6 + $95E5.
        w8(R + 0x1580, 0xBD); w8(R + 0x1583, 2); w8(R + 0x1585, 0xC6); w8(R + 0x1588, 1);   // Tonic 2, Heal 1
        w8(R + 0x95E5, 0); w8(R + 0x95E6, 0);
        clear();
        w8(R + 0x95DB, 2); frames(1);
        check(NSPOKEN == 2 && !strcmp(SPOKEN[0], "Item list.") && !strcmp(SPOKEN[1], "Tonic, 2."), "the item list says its highlighted item and count");
        w8(R + 0x95E5, 1); frames(1);
        check(saidExact("Heal, 1.") && INTERRUPT[NSPOKEN - 1], "moving in the list says the new entry at once (5-byte records)");
        w8(R + 0x95E5, 0); w8(R + 0x95E6, 1); frames(1);
        check(NSPOKEN == 3, "the index is scroll + row: the same entry is not said again");
        w8(R + 0x95E6, 0); w8(R + 0x95DB, 0); w8(R + 0x95DC, 0); frames(1);
        // Choosing a target: the highlight table's first entry $A62D.
        clear();
        w8(R + 0x9609, 1); w8(R + 0xA62D, 6); frames(1);
        check(saidExact("Gato, HP 76 of 76."), "choosing a target says the one under the hand, with its HP");
        w8(R + 0xA62D, 1); frames(1);
        check(saidExact("Marle, HP 65 of 65."), "...a member too");
        w8(R + 0x9609, 0); w8(R + 0x95D5, 0xFF); frames(1);
        // Hits and their ends.
        clear();
        w16(R + 0x5FAD + 3 * 0x80 + 3, 50); frames(1);
        check(saidExact("Gato, HP 50 of 76."), "a foe's HP change is said");
        frames(5);
        check(NSPOKEN == 1, "...once");
        w16(R + 0x5E2D + 3, 61); frames(1);
        check(saidExact("Crono, HP 61 of 70."), "a member's HP change is said");
        A->command(oga::Command::Status);
        check(said("Crono, level 1, HP 61 of 70"), "Status in a battle reads the battle's HP, not the sheet's");
        w16(R + 0x5E2D + 3, 0); frames(1);
        check(saidExact("Crono is down."), "a member at 0 HP is down");
        w8(R + 0xAF02 + 0, 0xFF); frames(1);
        check(saidExact("Imp defeated."), "a foe gone from the alive list is defeated, by its name");
        // The last foe gone: the rewards, from the fight's totals.
        w16(R + 0xB28C, 9); w16(R + 0xB2DB, 3); w16(R + 0xB2A5, 48); w8(R + 0xB2A7, 0xBD); w8(R + 0xB2A8, 0x00);
        clear();
        w8(R + 0xAF02 + 1, 0xFF); frames(1);
        check(NSPOKEN == 1 && saidExact("Imp defeated."), "...one foe left: no rewards yet");
        w8(R + 0xAF02 + 3, 0xFF); frames(1);
        check(saidExact("Victory: 9 experience, 3 tech points, 48 gold. Found Tonic."), "the last foe gone: the experience, tech points, gold and drops");
        frames(3);
        check(NSPOKEN == 3, "...once");
        w16(R + 0xB2A5, 0); w8(R + 0xB2A7, 0x00);
        clear();
        w8(R + 0x117, 0x00); frames(1);
        check(saidExact("Battle over."), "the battle's end is said");
        frames(3);
        check(NSPOKEN == 1, "...once");
        w16(R + 0x5E2D + 3, 70);
    }

    // ---- the main menu (X): $0A00 0x0601 while open, $0067 the screen, $0411 the ribbon ----
    {
        auto put = [](uint32_t cpu, std::initializer_list<uint8_t> b) { uint32_t o = cpu - 0xC00000; for (uint8_t v : b) ROM[o++] = v; };
        w8(R + 0x2400, 0xBD); w8(R + 0x2500, 3); w8(R + 0x2401, 0); w8(R + 0x2501, 0); w8(R + 0x2402, 0xC6); w8(R + 0x2502, 1);
        put(0xCC2EB1 + 0xBD * 2, { 0x00, 0x40 });   // Tonic description pointer -> $CC:4000
        put(0xCC4000, { 0xB1, 0xBE, 0xCC, 0xCD, 0xC8, 0xCB, 0xBE, 0xCC, 0xEF, 0xD9, 0xD4, 0xEF, 0xA7, 0xAF, 0x00 });   // "Restores 50 HP"
        w8(R + 0x0067, 0); w8(R + 0x0411, 0); w8(R + 0x0416, 0); w8(R + 0x0054, 0); w8(R + 0x0DBB, 0x0C);
        clear();
        w16(R + 0x0A00, 0x0601); frames(1);
        check(saidExact("Menu. Equip."), "opening the menu says it and the ribbon's option");
        w8(R + 0x0411, 1); frames(1);
        check(saidExact("Items.") && INTERRUPT[NSPOKEN - 1], "moving on the ribbon says the option at once");
        clear();
        w8(R + 0x0054, 1); w8(R + 0x0067, 2); frames(1);   // the screen opens with the ribbon's option still in $0054...
        check(NSPOKEN == 1 && !strcmp(SPOKEN[0], "Items."), "the Items screen says its name first");
        w8(R + 0x0054, 0); frames(1);                       // ...and sets its cursor the frame after (LIVE)
        check(NSPOKEN == 2 && !strcmp(SPOKEN[1], "Tonic, 3. Restores 50 HP."), "...then the highlighted item and its description, once the screen has set its cursor");
        w8(R + 0x0054, 1); frames(1);
        check(saidExact("Empty."), "an empty slot");
        w8(R + 0x0416, 1); w8(R + 0x0054, 0); frames(1);
        check(NSPOKEN == 3, "the slot is the list's top + the row: the same slot is not said again");
        w8(R + 0x0054, 1); frames(1);
        check(saidExact("Heal, 1."), "...and the row below it is slot top + 1, with no description when the table has none");
        w8(R + 0x0054, 0x0A); frames(1);
        check(saidExact("Use or move."), "the label row");
        w8(R + 0x0054, 0x0B); frames(1);
        check(saidExact("Organize."), "...and Organize");
        w8(R + 0x0054, 0x0C); frames(1);
        check(saidExact("Crono, HP 70 of 70, MP 8 of 8."), "using an item: the member it would go to (cursor - $0DBB)");
        w8(R + 0x0067, 0); frames(1);
        check(saidExact("Menu. Items."), "back to the ribbon");
        // The Tech screen: the character panel ($0054 0x0B+, the row $0419), then the list ($0F4C).
        put(0xCC253B + 4, { 2 });                       // Aura: 2 MP
        w8(R + 0x7700 + 4, 0x00);
        clear();
        w8(R + 0x0054, 0x0B); w8(R + 0x0419, 0); w8(R + 0x0F4C, 0x08); w8(R + 0x0067, 3); frames(1);
        check(saidExact("Techs."), "the Tech screen says its name");
        frames(1);
        check(saidExact("Crono."), "...then the panel's member");
        w8(R + 0x0F4C, 0x10); frames(1);
        check(NSPOKEN == 2, "on the panel the hovered tech changing is no move (LIVE: it follows a frame later)");
        w8(R + 0x0054, 0); w8(R + 0x0F4C, 4); frames(1);
        check(saidExact("Aura, 2 MP."), "in the list: the tech and its MP ($CC:253B + id)");
        w8(R + 0x7700 + 4, 0x40); w8(R + 0x0054, 1); frames(1);
        check(saidExact("Aura, 2 MP, not learned."), "...and when it is not learned ($7700 + id bit 6)");
        w8(R + 0x0F4C, 0xFF); frames(1);
        check(saidExact("Empty."), "...an empty row");
        w8(R + 0x7700 + 4, 0x00);
        w8(R + 0x0067, 0); w8(R + 0x0054, 1); frames(1);
        clear();
        w16(R + 0x0A00, 0x0000); frames(1);
        check(saidExact("Menu closed."), "closing the menu says so");
        frames(3);
        check(NSPOKEN == 1, "...once");
        w8(R + 0x2400, 0); w8(R + 0x2500, 0); w8(R + 0x2402, 0); w8(R + 0x2502, 0);
    }

    // ---- the Settings screen (4): the 21-cell cursor, the $0D86 block, the button rows ----
    {
        w8(R + 0x0D86, 0); w8(R + 0x0D87, 0); w8(R + 0x0D88, 0); w8(R + 0x0D89, 0);
        w8(R + 0x0D8A, 1); w8(R + 0x0D8B, 1); w8(R + 0x0D8C, 2); w8(R + 0x0D8D, 0);
        w8(R + 0x0D8E, 1); w8(R + 0x0D8F, 1); w8(R + 0x0D90, 7);
        auto button = [](int i, uint8_t v) { w8(R + 0x0F00 + (uint32_t) i, v); };
        button(0, 0x80); button(1, 0x08); button(2, 0x40); button(3, 0x08);
        button(4, 0x02); button(5, 0x04);
        w8(R + 0x0067, 4); w8(R + 0x0054, 0); w8(R + 0x0411, 3);
        clear();
        w16(R + 0x0A00, 0x0601); frames(1);
        check(saidExact("Settings."), "the Settings screen says its name");
        frames(1);
        check(saidExact("Stereo, On."), "then the highlighted setting and its value");
        w8(R + 0x0D86, 1); frames(1);
        check(saidExact("Stereo, Off."), "toggling a setting says the new value without a move");
        w8(R + 0x0054, 1); frames(1);
        check(saidExact("Battle Mode, Wait."), "cell 1: Battle Mode, Wait");
        w8(R + 0x0D89, 1); frames(1);
        check(saidExact("Battle Mode, Active."), "...and Active");
        w8(R + 0x0054, 2); frames(1);
        check(saidExact("Save Menu Cursor, No."), "cell 2: Save Menu Cursor, No");
        w8(R + 0x0054, 3); frames(1);
        check(saidExact("Save Battle Cursor, No."), "cell 3: Save Battle Cursor, No");
        w8(R + 0x0054, 4); frames(1);
        check(saidExact("Save Skill or Item Cursor, Yes."), "cell 4: Save Skill or Item Cursor, Yes");
        w8(R + 0x0054, 5); frames(1);
        check(saidExact("Battle Speed."), "cell 5 is the group header, with no value");
        w8(R + 0x0054, 6); frames(1);
        check(saidExact("Window Color, 3."), "cell 6: Window Color, 1-8 ($0D8C + 1)");
        w8(R + 0x0054, 7); frames(1);
        check(saidExact("Battle Gauge, 1."), "cell 7: Battle Gauge, Off/1/2");
        w8(R + 0x0054, 8); frames(1);
        check(saidExact("Control Pad, Standard."), "cell 8: Control Pad, Standard");
        w8(R + 0x0054, 9); frames(1);
        check(saidExact("Skill or Item Info, On."), "cell 9: Skill or Item Info, On");
        w8(R + 0x0054, 10); frames(1);
        check(saidExact("Battle Gauge Speed, 2."), "cell 10: Battle Gauge Speed, 1-8");
        w8(R + 0x0054, 11); frames(1);
        check(saidExact("Battle Message Speed, 8."), "cell 11: Battle Message Speed, 1-8");
        w8(R + 0x0054, 12); frames(1);
        check(saidExact("Battle Gauge, Off."), "cell 12: the gauge row's Off");
        w8(R + 0x0054, 13); frames(1);
        check(saidExact("Battle Gauge, 1."), "...and its 1");
        w8(R + 0x0054, 14); frames(1);
        check(saidExact("Battle Gauge, 2."), "...and its 2");
        w8(R + 0x0054, 15); frames(1);
        check(saidExact("Confirm, A."), "cell 15: the button rows, from the working map $0F00");
        w8(R + 0x0054, 16); frames(1);
        check(saidExact("Cancel, B."), "cell 16: Cancel, B");
        button(1, 0x40); frames(1);
        check(saidExact("Cancel, X."), "re-assigning a row says its new button ($0F00 changed)");
        w8(R + 0x0054, 17); frames(1);
        check(saidExact("Menu, X."), "cell 17: Menu, X");
        w8(R + 0x0054, 18); frames(1);
        check(saidExact("Dash, B."), "cell 18: Dash, B");
        w8(R + 0x0054, 19); frames(1);
        check(saidExact("Map, Select."), "cell 19: Map, Select");
        w8(R + 0x0054, 20); frames(1);
        check(saidExact("Warp, Y."), "cell 20: Warp, Y");
        w8(R + 0x0054, 15); button(0, 0x00); frames(1);
        check(saidExact("Confirm, unassigned."), "a zero mask says unassigned");
        int before = NSPOKEN;
        w8(R + 0x0054, 30); frames(1);
        check(NSPOKEN == before, "a cell outside the 21 says nothing");
        w8(R + 0x0067, 0); w8(R + 0x0054, 3); frames(1);
        check(saidExact("Menu. Settings."), "back on the ribbon");
        clear();
        w16(R + 0x0A00, 0x0000); frames(1);
        check(saidExact("Menu closed."), "closing from the Settings screen says so");
    }

    // ---- the Formation screen (5): panels $0F02, picks $0F00/$0F01, the $2980 swap ----
    {
        for (unsigned id = 0; id < 3; id++) {
            w16(R + 0x2600 + id * 0x50 + 3, (uint16_t) (70 - id * 5));
            w16(R + 0x2600 + id * 0x50 + 5, (uint16_t) (70 - id * 5));
            w16(R + 0x2600 + id * 0x50 + 7, (uint16_t) (8 + id * 4));
            w16(R + 0x2600 + id * 0x50 + 9, (uint16_t) (8 + id * 4));
        }
        w8(R + 0x2980, 0); w8(R + 0x2981, 1); w8(R + 0x2982, 2); w8(R + 0x2983, 0x80);
        w8(R + 0x0F02, 0x40); w8(R + 0x0F03, 1); w8(R + 0x0F04, 2);   // Crono locked
        w8(R + 0x0F0B, 2); w8(R + 0x0F0C, 0);
        w8(R + 0x0F00, 0xFF); w8(R + 0x0F01, 0xFF);
        w8(R + 0x0067, 5); w8(R + 0x0054, 1); w8(R + 0x0411, 4);
        clear();
        w16(R + 0x0A00, 0x0601); frames(1);
        check(saidExact("Formation."), "the Formation screen says its name");
        frames(1);
        check(saidExact("Marle, HP 65 of 65, MP 12 of 12."), "then the highlighted member's HP and MP");
        w8(R + 0x0054, 2); frames(1);
        check(saidExact("Lucca, HP 60 of 60, MP 16 of 16."), "...and the next member's");
        w8(R + 0x0F00, 2); frames(1);
        check(saidExact("Lucca picked. Choose who to exchange with."), "A announces the first pick");
        w8(R + 0x2981, 2); w8(R + 0x2982, 1);   // the swap C2/C70C
        w8(R + 0x0F03, 2); w8(R + 0x0F04, 1);   // C2/CD2B rebuilds the panels
        w8(R + 0x0F00, 0xFF); w8(R + 0x0F01, 0xFF); w8(R + 0x0054, 1); frames(1);
        check(saidExact("Marle and Lucca exchanged."), "the swap says the two names");
        w8(R + 0x0054, 2); frames(1);
        check(saidExact("Marle, HP 65 of 65, MP 12 of 12."), "the panel now in that slot shows its new member");
        w8(R + 0x0054, 0); frames(1);
        check(saidExact("Crono, HP 70 of 70, MP 8 of 8, locked."), "a locked panel says locked");
        w8(R + 0x0054, 1); frames(1);
        check(saidExact("Lucca, HP 60 of 60, MP 16 of 16."), "moving back says the member there");
        w8(R + 0x0F00, 1); frames(1);
        check(saidExact("Lucca picked. Choose who to exchange with."), "picking again");
        w8(R + 0x0F00, 0xFF); frames(1);
        check(saidExact("Pick cancelled."), "B on the second pick cancels it");
        w8(R + 0x0067, 0); w8(R + 0x0054, 4); frames(1);
        check(saidExact("Menu. Formation."), "back on the ribbon");
        clear();
        w16(R + 0x0A00, 0x0000); frames(1);
        check(saidExact("Menu closed."), "closing from Formation says so");
        w8(R + 0x2980, 0x00); w8(R + 0x2981, 0x80); w8(R + 0x2982, 0x80);   // restore for the tests after
    }

    // ---- the Shop screen (mode 2, screen $0C): Buy/Sell lists, prices, quantity, member ----
    {
        w16(R + 0x0A00, 0x0002); w8(R + 0x0067, 0x0C);
        w8(R + 0x00BE, 1); w8(R + 0x0054, 8);
        clear();
        frames(1);
        check(saidExact("Buy."), "the Shop's top select says Buy on cell 8");
        w8(R + 0x0054, 9); frames(1);
        check(saidExact("Sell."), "...and Sell on cell 9");
        // Buy list: ids at $1000, owned at $1020, prices at $6E00, count $104A.
        w8(R + 0x1000, 0xBD); w8(R + 0x1001, 0xC6); w8(R + 0x1002, 0); w8(R + 0x104A, 2);
        w16(R + 0x6E00 + 0xBD * 2, 100); w16(R + 0x6E00 + 0xC6 * 2, 400);
        w8(R + 0x1020, 2); w8(R + 0x1021, 0);
        w16(R + 0x7800 + 0xBD * 2, 100); w16(R + 0x7800 + 0xC6 * 2, 400);
        w8(R + 0x00BE, 2); w8(R + 0x0054, 0); w8(R + 0x1040, 0); w8(R + 0x1041, 0); frames(1);
        check(saidExact("Tonic, 100 gold, owned 2. Restores 50 HP."), "a Buy row says the item, price, owned and description");
        w8(R + 0x0054, 1); frames(1);
        check(saidExact("Heal, 400 gold, owned 0."), "the row below: Heal, with no description when the table has none");
        w8(R + 0x1041, 1); w8(R + 0x0054, 0); frames(1);
        check(saidExact("Heal, 400 gold, owned 0."), "the slot is row + scroll");
        // Sell list: ids at $5600, counts at $5700, sell price ceil(base/2).
        w8(R + 0x5600, 0xBD); w8(R + 0x5601, 0); w8(R + 0x5700, 5); w8(R + 0x1049, 1);
        w8(R + 0x00BE, 3); w8(R + 0x0054, 0); w8(R + 0x1042, 0); w8(R + 0x1043, 0); frames(1);
        check(saidExact("Tonic, 50 gold, have 5. Restores 50 HP."), "a Sell row says the item, half price, count and description");
        // Quantity picker: $04C9 id, $04CB qty, $1047 unit, $1044..46 total.
        w8(R + 0x04C9, 0xBD); w8(R + 0x04CB, 1); w16(R + 0x1047, 100);
        w16(R + 0x1044, 100); w8(R + 0x1046, 0);
        w8(R + 0x00BE, 5); frames(1);
        check(saidExact("Tonic, quantity 1, total 100 gold."), "the quantity picker says the item, quantity and total");
        w8(R + 0x04CB, 2); w16(R + 0x1044, 200); frames(1);
        check(saidExact("Tonic, quantity 2, total 200 gold."), "...and the new total after a change");
        w16(R + 0x1044, 0xD0); w8(R + 0x1046, 0x01); w8(R + 0x04CB, 3); w8(R + 0x00BE, 4); frames(1);
        check(saidExact("Tonic, quantity 3, total 65744 gold."), "a sell quantity's 24-bit total");
        // Member select: cells $0C.. over the roster $104D[] (FF-terminated).
        w8(R + 0x104D, 0); w8(R + 0x104E, 1); w8(R + 0x104F, 2); w8(R + 0x1050, 0xFF); w8(R + 0x1055, 3);
        w8(R + 0x00BE, 6); w8(R + 0x0054, 0x0C); frames(1);
        check(saidExact("Crono."), "member select cell $0C says the first member");
        w8(R + 0x0054, 0x0D); frames(1);
        check(saidExact("Marle."), "...and cell $0D the second");
        // Gear rows: member $71 in $104D, row $0077, sheet offset $0D26, the equipped id in
        // the member's own sheet.
        {
            const uint8_t kg[11] = { 0x2A, 0xAA, 0xBA, 0xCB, 0xBA, 0xCD, 0xBE, 0xFF, 0xA6, 0xC2, 0xEF };   // icon + "Karate Gi"
            memcpy(&ROM[0x0C0B5E + 0x5C * 11], kg, sizeof kg);
        }
        w8(R + 0x0071, 1); w8(R + 0x0077, 2); w8(R + 0x0D26, 0x28);
        w8(R + 0x2600 + 1 * 0x50 + 0x28, 0x5C);
        w8(R + 0x00BE, 7); frames(1);
        check(saidExact("Marle, Armor: Karate Gi."), "a gear row says the member, the slot and the equipped item");
        w8(R + 0x0077, 0); w8(R + 0x0D26, 0x29); frames(1);
        check(saidExact("Marle, Weapon: none."), "an empty slot says none");
        // Candidate list: $0F00[$0FC8 + $0054 - 4], count $0FC6.
        w8(R + 0x0F00, 0x5C); w8(R + 0x0F01, 0xBD); w16(R + 0x0FC6, 2); w8(R + 0x0FC8, 0);
        w8(R + 0x00BE, 8); w8(R + 0x0054, 4); frames(1);
        check(saidExact("Karate Gi."), "the candidate list says the hovered item");
        w8(R + 0x0054, 5); frames(1);
        check(saidExact("Tonic. Restores 50 HP."), "...and the next candidate, with its description");
        w8(R + 0x0FC8, 1); w8(R + 0x0054, 4); frames(1);
        check(NSPOKEN > 0 && saidExact("Tonic. Restores 50 HP."), "the index is scroll ($0FC8) + row ($0054 - 4)");
        w8(R + 0x2600 + 1 * 0x50 + 0x28, 0);
        w8(R + 0x2980, 0); w8(R + 0x2981, 0x80); w8(R + 0x2982, 0x80);
        w16(R + 0x0A00, 0); w8(R + 0x0067, 0); w8(R + 0x0054, 0); frames(1);
    }

    // ---- Where Am I: the unopened chests in the room, from the $F5 table and $7F:0001 ----
    {
        auto put = [](uint32_t cpu, std::initializer_list<uint8_t> b) { uint32_t o = cpu - 0xC00000; for (uint8_t v : b) ROM[o++] = v; };
        put(0xF5F000 + 0x026 * 2, { 0x1A, 0xF4 }); put(0xF5F000 + 0x027 * 2, { 0x26, 0xF4 });   // loc 26: 3 records at $F41A
        // loc 26 records: (30,37) idx 6, (26,39) idx 7, (27,39) idx 8, all item payloads.
        put(0xF5F41A, { 0x1E, 0x25, 0xCA, 0x00, 0x1A, 0x27, 0xC4, 0x00, 0x1B, 0x27, 0xC3, 0x00 });
        w8(R + 0x10001, 0xC0); w8(R + 0x10002, 0x00);   // idx 6 and 7 open, idx 8 unopened
        w8(R + 0x0197, 0); w16(R + 0x1800, 24 << 8); w16(R + 0x1880, 37 << 8);
        w8(R + 0x1D1E, 63); w8(R + 0x1D1F, 63);
        loc(0x026); frames(2);
        clear();
        A->command(oga::Command::WhereAmI);
        check(said("1 unopened chest: 3 tiles right, 2 tiles down."), "Where Am I names the unopened chests with their tile offsets");
        w8(R + 0x10002, 0x01); frames(1);   // idx 8 open
        clear();
        A->command(oga::Command::WhereAmI);
        check(said("All chests here are open."), "...and says when every chest in the room is open");
        // An alias record (tile 0) borrows another location's records: loc 109 -> 302.
        put(0xF5F000 + 109 * 2, { 0x40, 0xF4 }); put(0xF5F000 + 110 * 2, { 0x44, 0xF4 });
        put(0xF5F440, { 0x00, 0x00, 0x2E, 0x01 });   // tile 0, payload 302
        put(0xF5F000 + 302 * 2, { 0x52, 0xF4 }); put(0xF5F000 + 303 * 2, { 0x56, 0xF4 });
        put(0xF5F452, { 0x0A, 0x0B, 0x99, 0x00 });   // tile (10,11), idx 20
        w8(R + 0x10003, 0x00);   // idx 20 unopened ($7F:0001 + 2, bit 4)
        loc(109); frames(2);
        w16(R + 0x1800, 12 << 8); w16(R + 0x1880, 11 << 8); frames(1);
        clear();
        A->command(oga::Command::WhereAmI);
        check(said("1 unopened chest: 2 tiles left."), "an alias record borrows its target location's chests");
        w8(R + 0x10003, 0x10);   // idx 20 open
        clear();
        A->command(oga::Command::WhereAmI);
        check(said("All chests here are open."), "...with the target location's opened flag");
        // Give the walker block its own location back.
        loc(0x002); frames(1);
    }

    // ---- the walker's probes (C0/8A6D): a room of our own in location 003, cols 43-47 rows 42-50 ----
    {
        w16(0xE50000 + 3 * 2, 0x0415); w16(0xE50000 + 4 * 2, 0x041C);
        const uint8_t rec[7] = { 45, 42, 0x00, 0x02, 0x00, 0x10, 0x10 };   // one tile at (45,42), to Crono's Room
        memcpy(&BANKE5[0x0415], rec, sizeof rec);
        for (int y = 41; y <= 51; y++) for (int x = 42; x <= 48; x++) setTile(x, y, 1, 0x81);
        for (int y = 42; y <= 50; y++) for (int x = 43; x <= 45; x++) setTile(x, y, 0, 0x01);
        // A tile solid in its LEFT half (shape 0x18; its solid part's plane 0) on column 45: the walker,
        // 0x70 either side of its centre, cannot pass; a probe at the centre alone would.
        setTile(45, 46, 0x18, 0x81);
        loc(0x003); lead(0x02, 45 * 256 + 0x80, 50 * 256 + 0xFF); frames(25);
        clear();
        A->command(oga::Command::Guide);
        check(saidExact("To Crono's Room: 1 tile left, 8 up, then 1 right. 1 of 1."),
              "the walker's width: a tile solid in its left half is walked round, not through");
        setTile(45, 46, 0, 0x01);
        // A diagonal must LAND on a stair tile: from a stair tile onto the floor it is not taken
        // (LIVE in Algetty: off a corner slope onto the floor, the walker did not move).
        for (int y = 43; y <= 50; y++) setTile(44, y, 1, 0x81);
        setTile(46, 43, 0x0C, 0x09); setTile(46, 42, 1, 0x81); setTile(45, 43, 0, 0x01);
        setTile(46, 44, 0, 0x01); setTile(46, 45, 0, 0x01);
        lead(0x02, 46 * 256 + 0x80, 43 * 256 + 0xFF); frames(1);
        clear();
        A->command(oga::Command::Guide);
        check(saidExact("To Crono's Room: 1 tile left, then 1 up. 1 of 1."),
              "no diagonal off a stair tile onto the floor: the route turns the corner instead");
        // A doorway between two tiles (LIVE: Algetty's doors): two half walls (0x18) whose open
        // halves meet at the tiles' edge -- the left tile open in its right half (walk part plane 1),
        // the right tile open in its left half (its solid part plane 1). Centred on either, the
        // walker's probes hit a closed half; on the edge it passes, and the route says which side.
        for (int y = 42; y <= 50; y++) for (int x = 43; x <= 46; x++) setTile(x, y, 1, 0x81);
        for (int y = 42; y <= 50; y++) { setTile(44, y, 0, 0x01); setTile(45, y, 0, 0x01); }
        setTile(44, 46, 0x18, 0x01); setTile(45, 46, 0x18, 0x08);
        lead(0x02, 44 * 256 + 0x80, 50 * 256 + 0xFF); w8(R + 0x155, 1); frames(1);
        clear();
        A->command(oga::Command::Guide);
        check(saidExact("To Crono's Room: 1 tile right, 3 up, 2 up keeping left, then 3 up. 1 of 1."),
              "a doorway between tiles: the route goes through it, and the steps there say to keep to the opening's side");

        // The arrival point (0x80, 0xBF) picks the part a step lands in, and so the plane: a tile
        // whose walk part is plane 3 (between) and solid part plane 1 is the only way onto the
        // plane-2 floor above it, and only if the step lands in its walk part -- for a half wall
        // (0x18: the right half), a top wall (0x19: the bottom half) and a slope alike.
        for (int y = 42; y <= 50; y++) for (int x = 43; x <= 46; x++) setTile(x, y, 1, 0x81);
        for (int y = 48; y <= 50; y++) setTile(45, y, 0, 0x01);
        for (int y = 42; y <= 46; y++) setTile(45, y, 0, 0x02);
        const uint8_t shapes[3] = { 0x18, 0x19, 0x05 };
        // Heights: the half wall's open (walk) half and the slope's walk part on plane 3 (0x0B);
        // the top wall's TOP half is its solid part, and the walker leaves through it, so there the
        // solid part is plane 3 and the walk part plane 1 (0x19) -- the plane follows the walker.
        const uint8_t heights[3] = { 0x0B, 0x19, 0x0B };
        const char* const what[3] = { "a half wall's open half", "a top wall's open half", "a slope's open part" };
        for (int k = 0; k < 3; k++) {
            setTile(45, 47, shapes[k], heights[k]);
            lead(0x02, 45 * 256 + 0x80, 50 * 256 + 0xFF); w8(R + 0x155, 1); frames(1);
            clear();
            A->command(oga::Command::Guide);
            char why[120];
            snprintf(why, sizeof why, "arriving in %s takes its plane (3), the way onto the plane-2 floor beyond", what[k]);
            check(saidExact("To Crono's Room: 8 tiles up. 1 of 1."), why);
        }
        w16(0xE50000 + 3 * 2, 0x0415); w16(0xE50000 + 4 * 2, 0x0415);
        house();
        bedroom(); frames(25);
    }

    // ---- the party and gold ----
    clear();
    A->command(oga::Command::Status);
    check(saidExact("Crono, level 1, HP 70 of 70, MP 8 of 8. Gold 400."), "Status: the party and gold");
    w8(R + 0x2981, 0x01);   // Marle joins
    clear();
    A->command(oga::Command::Status);
    check(saidExact("Crono, level 1, HP 70 of 70, MP 8 of 8. Marle, level 1, HP 65 of 65, MP 12 of 12. Gold 400."),
          "Status after Marle joins reads her block at $2650");
    clear();
    A->command(oga::Command::NextAlly);
    A->command(oga::Command::NextAlly);
    A->command(oga::Command::PrevAlly);
    check(strcmp(SPOKEN[0], "Crono, level 1, HP 70 of 70, MP 8 of 8. 1 of 2.") == 0, "Next Ally starts with the leader");
    check(strcmp(SPOKEN[1], "Marle, level 1, HP 65 of 65, MP 12 of 12. 2 of 2.") == 0, "...then the next member");
    check(strcmp(SPOKEN[2], SPOKEN[0]) == 0, "Previous Ally walks back");
    w16(R + 0x2C53, 0x86A0); w8(R + 0x2C55, 0x01);   // 100000 gold: the third byte counts
    clear();
    A->command(oga::Command::Status);
    check(said("Gold 100000."), "gold is three bytes");

    // ---- unreadables ----
    clear();
    loc(0x1F9);   // "empty" in the scene table
    frames(30);
    check(NSPOKEN == 0, "an unnamed location is not announced");
    check(loggedCount("UNREAD ct: location 0x1F9 has no name") == 1, "...and is logged as unreadable once");
    A->command(oga::Command::WhereAmI);
    check(said("This place has no name yet."), "Where Am I there says so plainly");
    clear();
    loc(0x003);   // pointer table end < beg for 003 in this fixture? make it so:
    w16(0xE50000 + 3 * 2, 0x0500); w16(0xE50000 + 4 * 2, 0x0400);
    frames(30);
    clear();
    A->command(oga::Command::Guide);
    check(saidExact("No exits found here."), "an exit table that does not read as exits is not spoken");
    check(loggedCount("exit table does not read as exits") == 1, "...and is logged");

    // ---- text boxes: our own strings, encoded the way the game encodes its dialogue ----
    // Character codes: A-Z A0-B9, a-z BA-D3, 0-9 D4-DD; ! DE, . E8, space EF, ... F1.
    // The dictionary at file 0x1EFA00: 128 u16 pointers, each - 0xFA00 -> [len][tokens].
    // Entry 0 (token 0x21) = "the", at offset 0x100.
    // (the dictionary is laid out at the start: the reader loads it once, on first use)
    // The scene's string table at CPU $F7:0000 (the opening's table, measured live).
    const uint32_t T = 0xF70000;
    auto put = [](uint32_t cpu, std::initializer_list<uint8_t> b) { uint32_t o = cpu - 0xC00000; for (uint8_t v : b) ROM[o++] = v; };
    w16(T + 5 * 2, 0x0100);   // string 5: "{Crono}..." [page] "{Crono}!"
    put(T + 0x0100, { 0x13, 0xF1, 0x0B, 0x13, 0xDE, 0x00 });
    w16(T + 6 * 2, 0x0200);   // string 6: "Ask " the(dict) " " {Marle} " for " {num} "." -- one page, then an auto page "Ok."
    put(T + 0x0200, { 0xA0, 0xCC, 0xC4, 0xEF, 0x21, 0xEF, 0x14, 0xEF, 0xBF, 0xC8, 0xCB, 0xEF, 0x0D, 0xE8, 0x09, 0xAE, 0xC4, 0xE8, 0x00 });
    auto open = [&](uint8_t idx) {
        w16(R + 0x12B, (uint16_t) T); w8(R + 0x12D, (uint8_t) (T >> 16)); w8(R + 0x12A, idx);
        w8(R + 0x129, 1); frames(1); w8(R + 0x129, 6); frames(1); w8(R + 0x129, 7); frames(1);
    };
    auto turn = [&]() { w8(R + 0x129, 8); frames(1); w8(R + 0x129, 6); frames(1); w8(R + 0x129, 7); frames(1); };
    auto close = [&]() { w8(R + 0x129, 0x0D); frames(1); w8(R + 0x129, 0); frames(1); };

    exitTable();
    bedroom();
    frames(30);
    clear();
    open(5);
    check(saidExact("Crono..."), "a box speaks its first page as it opens, with the character's name from RAM");
    check(NSPOKEN == 1, "...only the first page");
    turn();
    check(saidExact("Crono!"), "the next page is spoken when the box turns the page (state 8)");
    close();
    check(NSPOKEN == 2, "closing the box says nothing more");

    // Two {num} codes print consecutive values at $0200 (the number cursor advances).
    w16(T + 7 * 2, 0x0300);
    put(T + 0x0300, { 0x0D, 0xEF, 0x0D, 0x00 });
    w8(R + 0x200, 7); w8(R + 0x201, 9);
    clear();
    open(7);
    check(saidExact("7 9"), "a second {num} reads the next value, not the first again");
    close();

    // A table pointer into work RAM is not a string table: never read RAM bytes as dialogue.
    w8(R + 0x0400, 0x00); w8(R + 0x0401, 0x05);   // pointer 0 -> $7E:0500
    w8(R + 0x0500, 0xA0); w8(R + 0x0501, 0xBB); w8(R + 0x0502, 0xBC); w8(R + 0x0503, 0x00);
    clear();
    w16(R + 0x12B, 0x0400); w8(R + 0x12D, 0x7E); w8(R + 0x12A, 0);
    w8(R + 0x129, 1); frames(2);
    check(NSPOKEN == 0, "a table that points into work RAM is not read as text");
    close();

    clear();
    w8(R + 0x200, 7);
    open(6);
    check(saidExact("Ask the Marle for 7."), "dictionary words, a second name and a {num} from $0200 decode in place");
    turn();
    check(saidExact("Ok."), "an auto page (0x09) is a page of its own");
    close();

    // ---- a treasure chest's box: $DE:FF00 strings, result in $012A, flag $0154 bit5 ----
    put(0xDE1000, { 0xA6, 0xC8, 0xCD, 0xEF, 0xD5, 0xEF, 0x1F, 0xDE, 0x00 });   // "Got 1 {item}!"
    put(0xDE1100, { 0xA5, 0xC8, 0xCE, 0xC7, 0xBD, 0xEF, 0x0E, 0xA6, 0xDE, 0x00 });   // "Found {num}G!"
    put(0xDE1200, { 0xA4, 0xC6, 0xC9, 0xCD, 0xD2, 0xDE, 0x00 });   // "Empty!"
    put(0xDEFF00, { 0x00, 0x10, 0x00, 0x11, 0x00, 0x12, 0x00, 0x12, 0x00, 0x12 });
    auto chestOpen = [&](uint8_t res) {
        w8(R + 0x154, 0x20); w8(R + 0x12A, res);
        w8(R + 0x129, 1); frames(1); w8(R + 0x129, 6); frames(1); w8(R + 0x129, 7); frames(1);
    };
    w8(R + 0x10200, 0xBD);   // the item id for {item}
    clear();
    chestOpen(0);
    check(saidExact("Got 1 Tonic!"), "a treasure box reads its item message from $DE:FF00");
    close();
    clear();
    w8(R + 0x200, 100); w8(R + 0x201, 0);
    chestOpen(1);
    check(saidExact("Found 100G!"), "a gold chest reads {num} from $0200");
    close();
    clear();
    chestOpen(2);
    check(saidExact("Empty!"), "an already-open chest says Empty!");
    close();
    w8(R + 0x154, 0); w8(R + 0x10200, 0); w8(R + 0x200, 0); w8(R + 0x201, 0);

    // ---- a choice: "Go?" then two option lines, indented the way the game lays them out ----
    // (0x06 = line break + indent). The decision machine: $0162 1 requested, 2 live, 3 confirmed;
    // $0163 the highlighted LINE, $0164/$0165 the first/last option lines.
    w16(T + 8 * 2, 0x0400);
    put(T + 0x0400, { 0xA6, 0xC8, 0xDF, 0x06, 0xB8, 0xBE, 0xCC, 0xE8, 0x06, 0xAD, 0xC8, 0xE8, 0x00 });
    clear();
    open(8);
    check(saidExact("Go? Yes. No."), "the question is read with its options, as one page");
    w8(R + 0x162, 1); w8(R + 0x163, 4); w8(R + 0x164, 1); w8(R + 0x165, 2);
    frames(2);
    check(NSPOKEN == 1, "a requested choice whose cursor is not armed says nothing yet");
    w8(R + 0x162, 2); w8(R + 0x163, 1);
    frames(1);
    check(NSPOKEN == 2 && saidExact("Yes. 1 of 2.") && !INTERRUPT[1],
          "when the cursor goes live, the highlighted option is queued behind the question");
    frames(10);
    check(NSPOKEN == 2, "...once");
    w8(R + 0x163, 2); frames(1);
    check(NSPOKEN == 3 && !strcmp(SPOKEN[2], "No. 2 of 2.") && INTERRUPT[2], "moving the cursor says the new option at once");
    w8(R + 0x163, 1); frames(1);
    check(NSPOKEN == 4 && !strcmp(SPOKEN[3], "Yes. 1 of 2.") && INTERRUPT[3], "moving back says the first again");
    w8(R + 0x162, 3); frames(1);
    w8(R + 0x163, 4); frames(1);   // C0/1AFE retires the cursor line to 4
    check(NSPOKEN == 4, "confirming says nothing (the game's next line follows)");
    w8(R + 0x162, 0); close();
    // A second choice arms afresh.
    clear();
    open(8);
    w8(R + 0x162, 2); w8(R + 0x163, 2); frames(1);
    check(saidExact("No. 2 of 2."), "a new choice speaks its highlighted option again, even the same line as before");
    w8(R + 0x162, 0); close();
    // LIVE (Marle's pendant, string 0x29): a page, a page break, then the question and its
    // options. String 9 here: "Hi." [page] "Go?" / "Yes." / "No.".
    w16(T + 9 * 2, 0x0500);
    put(T + 0x0500, { 0xA7, 0xC2, 0xE8, 0x0C, 0xA6, 0xC8, 0xDF, 0x06, 0xB8, 0xBE, 0xCC, 0xE8, 0x06, 0xAD, 0xC8, 0xE8, 0x00 });
    // (a) A host that skips a frame sees the page turn from state 9: still a page turn.
    clear();
    open(9);
    w8(R + 0x129, 9); frames(1); w8(R + 0x129, 6); frames(1); w8(R + 0x129, 7); frames(1);
    check(NSPOKEN == 2 && !strcmp(SPOKEN[1], "Go? Yes. No."), "a page turn first seen at state 9 still turns the page");
    w8(R + 0x162, 2); w8(R + 0x164, 1); w8(R + 0x165, 2); w8(R + 0x163, 1); frames(1);
    check(NSPOKEN == 3 && !strcmp(SPOKEN[2], "Yes. 1 of 2."), "...and the cursor reads from the last page");
    w8(R + 0x162, 0); close();
    // (b) The page turn missed entirely: when the cursor arms, the reader catches up to the last
    // page (the only page the ROM arms a cursor on), reads it, then the option.
    clear();
    open(9);
    w8(R + 0x162, 2); w8(R + 0x164, 1); w8(R + 0x165, 2); w8(R + 0x163, 1); frames(1);
    check(NSPOKEN == 3 && !strcmp(SPOKEN[0], "Hi.") && !strcmp(SPOKEN[1], "Go? Yes. No.") && !strcmp(SPOKEN[2], "Yes. 1 of 2."),
          "a missed page turn is caught up when the cursor arms: the question, then the option (not a line of the earlier page)");
    w8(R + 0x162, 0); close();

    // A cursor on a line the page does not have is not invented, and is logged.
    clear();
    open(8);
    w8(R + 0x162, 2); w8(R + 0x164, 3); w8(R + 0x165, 3); w8(R + 0x163, 3); frames(1);
    check(NSPOKEN == 1, "a cursor on a line the page lacks says nothing");
    check(loggedCount("choice cursor on line 3") == 1, "...and is logged");
    w8(R + 0x162, 0); close();

    // A renamed hero: the name buffer at $2C23 is what the game prints.
    clear();
    w8(R + 0x2C23, 0xAA); w8(R + 0x2C24, 0xBA); w8(R + 0x2C25, 0xC2); w8(R + 0x2C26, 0x00);   // "Kai"
    open(5);
    check(saidExact("Kai..."), "a renamed character is spoken by the chosen name");
    close();
    clear();
    w8(R + 0x2981, 0x80);
    A->command(oga::Command::Status);
    check(said("Kai, level 1, HP 70 of 70"), "Status uses the chosen name too");
    w8(R + 0x2C23, 0xA2); w8(R + 0x2C24, 0xCB); w8(R + 0x2C25, 0xC8); w8(R + 0x2C26, 0xC7); w8(R + 0x2C27, 0xC8); w8(R + 0x2C28, 0x00);

    // ---- names the text codes print, from the ROM's own name tables (our own names here) ----
    // Items: $CC:0B5E, 11-byte records: an icon byte, then the name in the menu font (0xFF a
    // space, 0xEF the pad). Record 3 = icon 0x20, "Iron Blade" (the full ten letters).
    put(0xCC0B5E + 3 * 11, { 0x20, 0xA8, 0xCB, 0xC8, 0xC7, 0xFF, 0xA1, 0xC5, 0xBA, 0xBD, 0xBE });
    // Techniques: $CC:15C4. Record 2 = "Cut 10", no icon (menu digits 0x73-0x7C);
    // record 4 = icon 0x2F, "Aura".
    put(0xCC15C4 + 2 * 11, { 0xA2, 0xCE, 0xCD, 0xFF, 0x74, 0x73, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF });
    put(0xCC15C4 + 4 * 11, { 0x2F, 0xA0, 0xCE, 0xCB, 0xBA, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF });
    // Enemies: $CC:6500, record 1 = "Imp", no icon, padded.
    put(0xCC6500 + 1 * 11, { 0xA8, 0xC6, 0xC9, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF, 0xEF });
    w16(T + 10 * 2, 0x0600);   // string 10: "Got " {item} "!"
    put(T + 0x0600, { 0xA6, 0xC8, 0xCD, 0xEF, 0x1F, 0xDE, 0x00 });
    w16(T + 11 * 2, 0x0680);   // string 11: {num} " " {tech} " " {num} "." -- the tech's id is the NEXT byte at $0200
    put(T + 0x0680, { 0x0D, 0xEF, 0x12, 0x00, 0xEF, 0x0D, 0xE8, 0x00 });
    w16(T + 12 * 2, 0x0700);   // string 12: {enemy} "." then "A" {12 08: no name we read} "."
    put(T + 0x0700, { 0x12, 0x01, 0xE8, 0xEF, 0xA0, 0x12, 0x08, 0xE8, 0x00 });
    clear();
    w8(0x7F0200, 3); w8(0x7F0201, 0x01);   // local 0 = 0x0103: the ROM keeps the low byte (AND #00FF)
    open(10);
    check(saidExact("Got Iron Blade!"), "{item} names the item in script local 0 ($7F0200), from the ROM's item table");
    close();
    clear();
    w8(0x7F0200, 0); w8(0x7F0201, 0);
    open(10);
    check(saidExact("Got an item!"), "an item with an empty name record is not left as a gap");
    close();
    clear();
    w8(R + 0x200, 5); w8(R + 0x201, 2); w8(R + 0x202, 9);
    open(11);
    check(saidExact("5 Cut 10 9."), "a technique takes its id from the number cursor after {num}, and the next {num} reads past it");
    close();
    clear();
    w8(R + 0x201, 4);
    open(11);
    check(saidExact("5 Aura 9."), "a technique record's icon (2F) is skipped");
    close();
    clear();
    w8(R + 0x200, 1);
    open(12);
    check(saidExact("Imp. A."), "operand 1 names an enemy, its pad not spoken; an operand we cannot read prints nothing");
    close();

    // A box with no table (bank 0) is not read, and is logged.
    clear();
    w16(R + 0x12B, 0x1234); w8(R + 0x12D, 0x00); w8(R + 0x12A, 1);
    w8(R + 0x129, 1); frames(2);
    check(NSPOKEN == 0, "a box whose table is not in the ROM is not spoken");
    check(loggedCount("does not read as text") == 1, "...and is logged as unreadable");
    close();

    // The attract demo's boxes are the demo's, not the player's.
    clear();
    w8(R + 0x10057, 0x04);
    open(5);
    check(NSPOKEN == 0, "boxes during the attract demo are not read");
    close();
    w8(R + 0x10057, 0x00);

    // ---- the Keeper's Dome Hanger: the touch spots that bring out the Epoch (scene 243) ----
    // A layout of our own: floor cols 3-12 rows 3-24 round a solid block, cols 6-10 rows 6-13.
    {
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) setTile(x, y, 1, 0x81);
        for (int y = 3; y <= 24; y++) for (int x = 3; x <= 12; x++)
            if (!(x >= 6 && x <= 10 && y >= 6 && y <= 13)) setTile(x, y, 0, 0x01);
        w8(R + 0x117, 0); loc(0x0F3); lead(0x02, 0x0480, 0x11FF); w8(R + 0x11F, 1);   // (4, 17)
        w8(R + 0x100EE, 0x09); w8(R + 0x100EC, 0xEB);   // both read live before either spot fired
        frames(30);
        clear();
        A->command(oga::Command::Guide);
        check(NSPOKEN == 1 && strstr(SPOKEN[0], "To the spot that starts the next scene: ") == SPOKEN[0]
              && strstr(SPOKEN[0], "up") && strstr(SPOKEN[0], ". 1 of 1.") && !strstr(SPOKEN[0], "no walkable"),
              "Guide in the hangar walks to the top spot first ($7F00EE bit 1 clear)");
        w8(R + 0x100EE, 0x0B);
        clear();
        A->command(oga::Command::Guide);
        check(NSPOKEN == 1 && strstr(SPOKEN[0], "To the spot that starts the next scene: ") == SPOKEN[0]
              && strstr(SPOKEN[0], "down") && !strstr(SPOKEN[0], "no walkable"),
              "...then the doorway spot (bit 1 set, bit 7 clear)");
        w8(R + 0x100EE, 0x8B); lead(0x02, 0x0A80, 0x12FF);   // (10, 18), where the scene left Crono
        clear();
        A->command(oga::Command::Guide);
        check(saidExact("To the Epoch: 1 tile up, then 1 left, then face left and press A. 1 of 1."),
              "...then the Epoch, with how to board it (bit 7 set)");
        w8(R + 0x100EC, 0xEF);
        clear();
        A->command(oga::Command::Guide);
        check(saidExact("No exits found here."), "once boarded ($7F00EC bit 2), no spot is offered");
        w8(R + 0x100EE, 0); w8(R + 0x100EC, 0);
        loc(0x002);
        house();
    }

    // ---- dump and menu state go to the log ----
    exitTable();   // restore the table the case above broke
    clear();
    bedroom();
    frames(30);
    clear();
    A->command(oga::Command::DumpState);
    check(NSPOKEN == 0 && NLOGGED == 2, "the dump logs the state and the one exit");
    check(strstr(LOGGED[0], "loc=002") && strstr(LOGGED[0], "tile=24,8"), "...with the location and the lead's tile");
    check(strstr(LOGGED[1], "(23,13) len 2 vertical -> 001") != nullptr, "...and the exit record decoded");
    clear();
    A->command(oga::Command::MenuState);
    check(NLOGGED == 1 && !strcmp(LOGGED[0], "MENU field"), "MenuState logs the mode");

    A->detach();
    check(!A->ready(), "detach clears ready");

    printf("%s: %d passed, %d failed\n", g_fail ? "FAIL" : "PASS", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
