/*
 * stadium_adapter_test.cpp — host test for the Pokémon Stadium (N64, USA Rev 2) reader in
 * Core/n64_adapter.cpp, against SYNTHETIC RDRAM laid out the way the owner's cartridge was
 * measured to behave (docs/design/pokemon-stadium-adapter.md).
 *
 * TWO LAYOUTS, ON PURPOSE. The Host the adapter sees returns the N64 CPU's big-endian view,
 * as n64_read does. The bench evidence (docs/reverse-engineering/pokemon-stadium.md) was
 * measured raw: host-order words, values little-endian. So the battle records are written
 * THE DOC'S WAY (rawW8 / rawW16 at the doc's offsets, landing at R ^ 3 in the CPU view) and
 * the adapter must still read the doc's values. Everything measured LIVE through this app's
 * core (team counts, nicknames, message lines, the lineup fragment) is written in the CPU
 * view, the way it was measured.
 *
 * THE LIVE BEHAVIOURS THE FIXTURE REPRODUCES (2026-11-26, three turns on the cartridge):
 *   - a hit sets the HUD word to its target at once; the record's HP then DRAINS to it over
 *     a second or two (the bar the player sees);
 *   - the store is full on the ladder, VS and lineup screens with both HUD words 0;
 *   - in battle the team count byte is 3 and the store is in pick order;
 *   - the game writes an action's message lines at once, and clears a line by zeroing it.
 */
#include "adapter.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace oga { extern const Adapter kPokemonStadium; extern const Adapter kNintendo64; }

// The registry (adapters.cpp) lists the FE and GBA readers too; this focused test links
// neither, so it supplies inert stand-ins, as the other adapter tests do.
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

// ---- 8 MiB of RDRAM in the CPU's (big-endian) view ----
static uint8_t RAM[0x800000];
static inline size_t OFF(uint32_t a) { return (size_t) (a & 0x7FFFFF); }

static uint8_t  r8 (void*, uint32_t a) { return RAM[OFF(a)]; }
static uint16_t r16(void*, uint32_t a) { return (uint16_t) ((RAM[OFF(a)] << 8) | RAM[OFF(a + 1)]); }
static uint32_t r32(void*, uint32_t a)
{
    return ((uint32_t) RAM[OFF(a)] << 24) | ((uint32_t) RAM[OFF(a + 1)] << 16) |
           ((uint32_t) RAM[OFF(a + 2)] << 8) | RAM[OFF(a + 3)];
}

static char SPOKEN[256][512]; static int NSPOKEN = 0;
static bool INTERRUPT[256];
static char LOGGED[64][256];  static int NLOGGED = 0;
static void spk(void*, const char* s, bool interrupt)
{
    if (NSPOKEN < 256) { INTERRUPT[NSPOKEN] = interrupt; snprintf(SPOKEN[NSPOKEN++], 512, "%s", s); }
}
static void lg(void*, const char* s) { if (NLOGGED < 64) snprintf(LOGGED[NLOGGED++], 256, "%s", s); }

// CPU-view writers (what a big-endian program stores).
static void w8 (uint32_t a, uint8_t v)  { RAM[OFF(a)] = v; }
static void w16(uint32_t a, uint16_t v) { w8(a, (uint8_t) (v >> 8)); w8(a + 1, (uint8_t) v); }
static void w32(uint32_t a, uint32_t v) { w16(a, (uint16_t) (v >> 16)); w16(a + 2, (uint16_t) v); }
static void wstr(uint32_t a, const char* s) { size_t n = strlen(s); memcpy(&RAM[OFF(a)], s, n); RAM[OFF(a + (uint32_t) n)] = 0; }

// RAW writers: the bench's view. A raw byte at R is the CPU byte at R ^ 3; a raw u16 is
// little-endian across raw R, R+1.
static void rawW8 (uint32_t r, uint8_t v)  { w8(r ^ 3u, v); }
static void rawW16(uint32_t r, uint16_t v) { rawW8(r, (uint8_t) v); rawW8(r + 1, (uint8_t) (v >> 8)); }

static int g_fail = 0, g_pass = 0;
static void check(bool c, const char* what)
{
    if (c) { g_pass++; return; }
    g_fail++;
    printf("FAIL: %s\n", what);
    for (int i = 0; i < NSPOKEN; i++) printf("   spoken[%d]: %s\n", i, SPOKEN[i]);
    for (int i = 0; i < NLOGGED; i++) printf("   logged[%d]: %s\n", i, LOGGED[i]);
}

static bool said(const char* needle)
{
    for (int i = 0; i < NSPOKEN; i++) if (strstr(SPOKEN[i], needle)) return true;
    return false;
}
static int saidCount(const char* needle)
{
    int n = 0;
    for (int i = 0; i < NSPOKEN; i++) if (strstr(SPOKEN[i], needle)) n++;
    return n;
}
static bool saidExact(const char* line)
{
    for (int i = 0; i < NSPOKEN; i++) if (strcmp(SPOKEN[i], line) == 0) return true;
    return false;
}
static int loggedCount(const char* needle)
{
    int n = 0;
    for (int i = 0; i < NLOGGED; i++) if (strstr(LOGGED[i], needle)) n++;
    return n;
}
static void clear(void) { NSPOKEN = 0; NLOGGED = 0; oga::AdapterSpeechReset(); }

static const oga::Adapter* A = &oga::kPokemonStadium;
static void frames(int n) { for (int i = 0; i < n; i++) A->on_frame(); }

// ---- addresses: the doc's raw figures, and the live CPU-view ones ----
static const uint32_t kPlayer = 0x800AE690, kFoe = 0x800AE8AC, kStride = 0x54;
static const uint32_t kHudMe = 0x800FCC58, kHudFoe = 0x800FCC5C;   // u32: same in both views
static const uint32_t kPhase = 0x80285294;
static const uint32_t kStageRaw = 0x80285318;   // raw index 0 Special, 2 Defense, 3 Attack
static const uint32_t kState = 0x800757A8;
static const uint32_t kFrag = 0x800A58F0;       // gFragments[]
static const uint32_t kLineupBase = 0x80114D20; // where fragment 94 sat live
static const uint32_t kMsg = 0x802860F9;        // message lines, 0x40 apart

struct Rec { int species, level, status, hp, maxhp; int d, r, u, l; int ppL, ppD, ppR, ppU; };

/// Writes one record THE DOC'S WAY: raw offsets, moves D/R/U/L at +08/+09/+0A/+0F,
/// PP at +20..+23 in L, D, R, U order.
static void rawRecord(uint32_t store, int i, const Rec& m)
{
    uint32_t b = store + (uint32_t) i * kStride;
    rawW16(b + 0x00, (uint16_t) m.hp);
    rawW8 (b + 0x03, (uint8_t) m.species);
    rawW8 (b + 0x06, (uint8_t) m.status);
    rawW8 (b + 0x07, (uint8_t) m.level);
    rawW8 (b + 0x08, (uint8_t) m.d);
    rawW8 (b + 0x09, (uint8_t) m.r);
    rawW8 (b + 0x0A, (uint8_t) m.u);
    rawW8 (b + 0x0F, (uint8_t) m.l);
    rawW8 (b + 0x20, (uint8_t) m.ppL);
    rawW8 (b + 0x21, (uint8_t) m.ppD);
    rawW8 (b + 0x22, (uint8_t) m.ppR);
    rawW8 (b + 0x23, (uint8_t) m.ppU);
    rawW16(b + 0x24, (uint16_t) m.maxhp);
}
static void nick(uint32_t store, int i, const char* s) { wstr(store + (uint32_t) i * kStride + 0x30, s); }
static void count(uint32_t store, int n) { w8(store - 0x1A, (uint8_t) n); }
static void rawHp(uint32_t store, int i, int hp)     { rawW16(store + (uint32_t) i * kStride, (uint16_t) hp); }
static int  recHp(uint32_t store, int i)             { uint32_t b = store + (uint32_t) i * kStride; return RAM[OFF(b + 2)] << 8 | RAM[OFF(b + 3)]; }
static void rawStatus(uint32_t store, int i, int s)  { rawW8(store + (uint32_t) i * kStride + 0x06, (uint8_t) s); }
static void rawPpU(uint32_t store, int i, int pp)    { rawW8(store + (uint32_t) i * kStride + 0x23, (uint8_t) pp); }
static void stage(int rawIndex, int v)               { rawW8(kStageRaw + (uint32_t) rawIndex, (uint8_t) v); }
static void allStages(int v) { for (int i = 0; i < 8; i++) stage(i, v); }
static void msg(int slot, const char* s) { wstr(kMsg + 0x40u * (uint32_t) slot, s); }
static void clearMsg(int slot) { w8(kMsg + 0x40u * (uint32_t) slot, 0); }
static void lineup(bool on) { w32(kFrag + 94 * 8, on ? kLineupBase : 0); }
static void picks(int n) { w8(kLineupBase + 0x37AA, (uint8_t) n); w8(kLineupBase + 0x37BB, (uint8_t) n); }

/// A hit as measured: the HUD word jumps to the target, the record holds its old value
/// while the attack animates (LIVE: 142 for over 300 frames after the word read 52), then
/// drains to it a few HP a frame. pauseAt (optional) stalls the drain for a few frames at
/// that value, which must not be taken for the bar settling.
static void hit(uint32_t store, uint32_t hud, int idx, int to, int perFrame, int pauseAt = -1)
{
    w32(hud, (uint32_t) to);
    frames(120);
    int hp = recHp(store, idx);
    while (hp != to) {
        hp = hp > to ? (hp - perFrame < to ? to : hp - perFrame) : (hp + perFrame > to ? to : hp + perFrame);
        rawHp(store, idx, hp);
        frames(hp == pauseAt ? 6 : 1);
    }
}

// Gen 1 move ids used below.
enum { FLAMETHROWER = 53, SLASH = 163, DIG = 91, FIRE_SPIN = 83, KARATE_CHOP = 2, LOW_KICK = 67,
       HI_JUMP_KICK = 136, METRONOME = 118, SWORDS_DANCE = 14, LEECH_SEED = 73, TOXIC = 92,
       BODY_SLAM = 34, RAZOR_LEAF = 75, THUNDERBOLT = 85, TACKLE = 33 };

/// The rosters as they stood on the lineup screen (roster order, count 6).
static void setupRoster(void)
{
    memset(RAM, 0, sizeof RAM);
    rawRecord(kPlayer, 0, {1, 50, 0, 132, 132, BODY_SLAM, TOXIC, LEECH_SEED, RAZOR_LEAF, 25, 15, 10, 10});
    rawRecord(kPlayer, 1, {2, 50, 0, 141, 141, 0, 0, SWORDS_DANCE, 0, 0, 0, 0, 30});
    rawRecord(kPlayer, 2, {3, 50, 0, 156, 156, 0, 0, LEECH_SEED, 0, 0, 0, 0, 10});
    rawRecord(kPlayer, 3, {4, 50, 0, 126, 126, DIG, SLASH, FLAMETHROWER, FIRE_SPIN, 15, 10, 20, 15});
    rawRecord(kPlayer, 4, {5, 50, 0, 141, 141, 0, 0, SLASH, 0, 0, 0, 0, 20});
    rawRecord(kPlayer, 5, {6, 50, 0, 154, 154, 0, 0, FLAMETHROWER, 0, 0, 0, 0, 15});
    const int foeSpecies[6] = {29, 32, 23, 106, 66, 56};
    const int foeHp[6] = {127, 118, 107, 122, 142, 112};
    for (int i = 0; i < 6; i++) rawRecord(kFoe, i, {foeSpecies[i], 50, 0, foeHp[i], foeHp[i], 0, 0, TACKLE, 0, 0, 0, 0, 35});
    count(kPlayer, 6); count(kFoe, 6);
    w32(kPhase, 0x118D08C7);   // the live value outside battle
    w32(kState, 0x20);
}

/// The battle as measured: three a side in pick order (A Charmander, B Bulbasaur, C-left
/// Ivysaur against Machop, Hitmonlee, Nidoran female), the other three still in the store.
static void setupBattle(void)
{
    memset(RAM, 0, sizeof RAM);
    rawRecord(kPlayer, 0, {4, 50, 0, 126, 126, DIG, SLASH, FLAMETHROWER, FIRE_SPIN, 15, 10, 20, 15});
    rawRecord(kPlayer, 1, {1, 50, 0, 132, 132, BODY_SLAM, TOXIC, LEECH_SEED, RAZOR_LEAF, 25, 15, 10, 10});
    rawRecord(kPlayer, 2, {2, 50, 0, 141, 141, 0, 0, SWORDS_DANCE, 0, 0, 0, 0, 30});
    rawRecord(kPlayer, 3, {3, 50, 0, 156, 156, 0, 0, LEECH_SEED, 0, 0, 0, 0, 10});   // not picked
    rawRecord(kPlayer, 4, {5, 50, 0, 141, 141, 0, 0, SLASH, 0, 0, 0, 0, 20});        // not picked
    rawRecord(kPlayer, 5, {6, 50, 0, 154, 154, 0, 0, FLAMETHROWER, 0, 0, 0, 0, 15}); // not picked
    rawRecord(kFoe, 0, {66, 50, 0, 142, 142, LOW_KICK, 0, KARATE_CHOP, 0, 0, 20, 0, 25});
    rawRecord(kFoe, 1, {106, 50, 0, 122, 122, 0, 0, HI_JUMP_KICK, 0, 0, 0, 0, 20});
    rawRecord(kFoe, 2, {29, 50, 0, 127, 127, 0, 0, TACKLE, 0, 0, 0, 0, 35});
    rawRecord(kFoe, 3, {32, 50, 0, 118, 118, 0, 0, TACKLE, 0, 0, 0, 0, 35});
    rawRecord(kFoe, 4, {23, 50, 0, 107, 107, 0, 0, TACKLE, 0, 0, 0, 0, 35});
    rawRecord(kFoe, 5, {56, 50, 0, 112, 112, 0, 0, TACKLE, 0, 0, 0, 0, 35});
    nick(kPlayer, 0, "CHARMANDER"); nick(kPlayer, 1, "BULBASAUR"); nick(kPlayer, 2, "IVYSAUR");
    nick(kFoe, 0, "CHOP-MA"); nick(kFoe, 1, "MONLEE-HIT");
    { char rn[12] = "RAN-NIDO"; rn[8] = (char) 0xF5; rn[9] = 0; nick(kFoe, 2, rn); }   // the ♀ glyph byte
    count(kPlayer, 3); count(kFoe, 3);
    w32(kHudMe, 126);
    w32(kHudFoe, 142);
    allStages(7);
    w32(kPhase, 0);
    w32(kState, 0x20);
}

static oga::Host makeHost(void)
{
    oga::Host h{};
    h.read8 = r8; h.read16 = r16; h.read32 = r32;
    h.speak = spk; h.log = lg;
    h.announce_q = nullptr;   // direct wire, so every line is observable in order
    return h;
}

int main(void)
{
    oga::Host host = makeHost();
    oga::PokemonStadiumBriefSpeech(false);

    // ---- registry: the key is cartridge ID + revision, and only Rev 2 matches ----
    check(oga::find_by_game_code("n64:NPOE:2") == A, "n64:NPOE:2 selects Pokémon Stadium");
    check(oga::find_by_game_code("n64:NPOE:0") == nullptr, "Rev 1.0 (n64:NPOE:0) selects no reader");
    check(oga::find_by_game_code("n64:NPOE:1") == nullptr, "Rev 1.1 (n64:NPOE:1) selects no reader");
    check(oga::find_by_game_code("n64:NPOE") == nullptr, "the bare cartridge code is not a key");
    check(A->coverage && A->notes && strstr(A->notes, "Rev 2"), "the library notes name the supported version");
    check(strstr(A->notes, "C up, C left, C right and C down") != nullptr && strstr(A->notes, "has no button") == nullptr,
          "the notes say where the four C buttons are, and no longer claim C-up is missing");
    check(oga::kNintendo64.attach(&host) == false, "the console row still refuses");

    // ---- attach and out-of-battle silence ----
    memset(RAM, 0, sizeof RAM);
    check(A->attach(&host), "attach succeeds");
    check(A->ready(), "ready once attached");
    clear();
    w32(kPhase, 0xDEADBEEF);
    w32(kHudMe, 0x80123456);
    frames(60);
    check(NSPOKEN == 0, "garbage outside battle speaks nothing");
    w32(kPhase, 0); w32(kHudMe, 0);
    frames(60);
    check(NSPOKEN == 0, "a valid-looking phase with an empty store speaks nothing");

    // ---- the ladder / VS screens: stores full, HUD 0/0, no lineup fragment ----
    setupRoster();
    clear();
    frames(60);
    w32(kPhase, 0);   // the phase word can read 0 there too
    frames(60);
    check(NSPOKEN == 0, "full stores with HUD 0/0 (ladder, VS, lineup) are not a battle");
    w32(kHudMe, 77);  // a HUD value no record shows
    frames(10);
    check(NSPOKEN == 0, "a HUD value no record shows is not a battle either");
    w32(kHudMe, 0);

    // ---- the lineup screen ----
    clear();
    picks(0);
    lineup(true);
    frames(1);
    check(saidExact("Choose your team. B, Bulbasaur. C-left, Ivysaur. C-up, Venusaur. A, Charmander. "
                    "C-down, Charmeleon. C-right, Charizard."),
          "the lineup opens with your six and the button that picks each, in the screen's order");
    frames(30);
    check(NSPOKEN == 1, "...once");
    clear();
    picks(1); frames(1);
    check(saidExact("Picked 1."), "a pick is counted");
    w8(kLineupBase + 0x37AA, 2); frames(5);
    check(NSPOKEN == 1, "the count is not spoken while its two copies disagree");
    w8(kLineupBase + 0x37BB, 2); frames(1);
    check(saidExact("Picked 2."), "...and is once they agree");
    clear();
    A->command(oga::Command::WhereAmI);
    check(said("Lineup, 2 picked. B, Bulbasaur."), "Where Am I on the lineup says the picks and your six");
    clear();
    A->command(oga::Command::NextAlly);
    check(saidExact("B, Bulbasaur, level 50. 1 of 6."), "Next Ally on the lineup names the button first");
    A->command(oga::Command::PrevAlly);
    check(saidExact("C-right, Charizard, level 50. 6 of 6."), "...and walks back around");
    clear();
    A->command(oga::Command::NextEnemy);
    check(saidExact("Nidoran female, level 50. 1 of 6."), "Next Enemy on the lineup names the enemy's six (shown on screen)");
    clear();
    A->command(oga::Command::MenuState);
    check(NLOGGED == 1 && strcmp(LOGGED[0], "MENU lineup") == 0, "MenuState says lineup");
    clear();
    lineup(false);
    frames(10);
    check(NSPOKEN == 0, "leaving the lineup is silent");
    clear();
    A->command(oga::Command::WhereAmI);
    check(said("Pokémon Stadium. Only battles and the lineup are read so far."), "off the lineup, Where Am I names the screen");
    w32(kState, 0x02);
    clear();
    A->command(oga::Command::WhereAmI);
    check(said("Title screen.") && NSPOKEN == 1 && INTERRUPT[0], "a query answers once, as High");

    // ---- unreadables: an unnamed state is logged once ----
    clear();
    w32(kState, 0x27);
    frames(3);
    w32(kState, 0x02); frames(1);
    w32(kState, 0x27); frames(1);
    check(loggedCount("UNREAD stadium: game state 0x27 has no name") == 1, "an unnamed game state is logged once");
    check(NSPOKEN == 0, "...and never spoken");
    clear();
    A->command(oga::Command::WhereAmI);
    check(said("Not in a battle.") && !said("Castle"), "an unseen state value is not named");

    // ---- a battle, as it ran live ----
    setupBattle();
    A->detach();
    check(A->attach(&host), "re-attach for the battle");
    clear();
    frames(1);
    check(saidExact("Your Charmander, 126 of 126. Enemy Machop, 142 of 142."),
          "battle entry speaks both battlers (the live line, word for word)");
    clear();
    msg(0, "Go! CHOP-MA!");
    frames(1);
    check(saidExact("Go! Enemy Machop!"), "the game's own text is read, the enemy's nickname as its species");
    frames(20);
    check(saidCount("Go! Enemy Machop!") == 1, "...once");

    // The Fight menu: moves by C button with PP, the PP order quirk translated.
    clear();
    w32(kPhase, 1);
    frames(1);
    check(saidExact("C-up, Flamethrower, 15 PP. C-right, Slash, 20 PP. C-down, Dig, 10 PP. C-left, Fire Spin, 15 PP."),
          "the Fight menu names each move with the C button that picks it and its PP");

    // Turn 1: the player's Flamethrower. The game writes both lines at once.
    clear();
    w32(kPhase, 3);
    clearMsg(0);
    msg(1, "CHARMANDER used FLAMETHROWER!");
    msg(6, "It was burned!");
    frames(1);
    check(saidExact("Charmander used Flamethrower! It was burned!"),
          "an action's message lines are read together, in line order, in ordinary case");
    clear();
    oga::CueSnapshot cs{};
    check(A->cue_snapshot(&cs) && cs.battle && !cs.locked, "in battle the snapshot is a battle with no lock");
    // The HUD word jumps to 52; the bar drains 142 -> 52 three HP a frame; the burn lands.
    rawStatus(kFoe, 0, 0x10);
    hit(kFoe, kHudFoe, 0, 52, 3, 100);
    check(!said("took"), "no HP line while the bar drains, nor at a short stall mid-drain");
    check(!said("Enemy Machop, 142") && saidCount("Enemy Machop is burned.") == 1,
          "the battle holds through the gap between the HUD word and the bar (no re-entry, no reset)");
    check(saidExact("Enemy Machop is burned."), "the status landing is spoken (full mode)");
    frames(12);
    check(saidExact("Enemy Machop took 90. 52 of 142."), "the hit is spoken once the bar settles");
    check(saidCount("took") == 1, "...once, not once per step");
    check(A->cue_snapshot(&cs) && cs.foe_beep && cs.foe_beep_pan > 0.5f && cs.foe_beep_hz > 0, "the hit raises the foe's beep, on the right");
    check(!cs.own_beep, "...and not the player's");
    check(A->cue_snapshot(&cs) && !cs.foe_beep, "the beep is a one-shot");

    // The foe's Karate Chop, and the burn's own line.
    clear();
    msg(1, "CHOP-MA used KARATE CHOP!");
    clearMsg(6);
    msg(7, "It's hurt by the burn!");
    frames(1);
    check(saidExact("Enemy Machop used Karate Chop! It's hurt by the burn!"),
          "the next action's lines replace the line it reuses and add the new one");
    clear();
    hit(kPlayer, kHudMe, 0, 75, 2);
    frames(12);
    check(saidExact("Your Charmander took 51. 75 of 126."), "damage to the player is spoken as the bar settles");
    check(A->cue_snapshot(&cs) && cs.own_beep && cs.own_beep_pan < -0.5f, "the player's beep is on the left");
    clear();
    hit(kFoe, kHudFoe, 0, 44, 2);
    frames(12);
    check(saidExact("Enemy Machop took 8. 44 of 142."), "burn damage is a hit like any other");

    // Back at the command menu, then the switch screen: only the three in the battle.
    clear();
    w32(kPhase, 0);
    frames(1);
    check(saidExact("Your Charmander, 75 of 126. Enemy Machop, burned, 44 of 142."), "the next command menu has both battlers");
    clear();
    w32(kPhase, 2);
    frames(1);
    check(saidExact("Switch. Bulbasaur, level 50, 132 of 132. Ivysaur, level 50, 141 of 141."),
          "the switch screen lists only the team's own records (count 3), not the three left behind");

    // Queries mid-battle.
    w32(kPhase, 3); frames(1);
    clear();
    A->command(oga::Command::NextAlly);
    A->command(oga::Command::NextAlly);
    A->command(oga::Command::NextAlly);
    A->command(oga::Command::NextAlly);
    check(NSPOKEN == 4, "each team step answers once");
    check(strcmp(SPOKEN[0], "On the field: Charmander, level 50, 75 of 126. 1 of 3.") == 0, "Next Ally: the battler first, with its place");
    check(strcmp(SPOKEN[1], "Bulbasaur, level 50, 132 of 132. 2 of 3.") == 0, "...then the rest of the three");
    check(strcmp(SPOKEN[3], "On the field: Charmander, level 50, 75 of 126. 1 of 3.") == 0, "...and wraps inside the three");
    check(!said("Venusaur"), "the three left out of the battle are not in the walk");
    clear();
    A->command(oga::Command::NextEnemy);
    check(saidExact("On the field: Machop, level 50, 44 of 142, burned. 1 of 1 seen, more not yet seen."),
          "Next Enemy names only the enemy Pokémon that have been on the field (parity)");
    check(!said("Hitmonlee") && !said("Nidoran"), "...not the enemy's unrevealed picks");
    clear();
    A->command(oga::Command::WhereAmI);
    check(saidExact("Your Charmander, 75 of 126. Enemy Machop, burned, 44 of 142."), "Where Am I in battle reads both battlers");
    clear();
    stage(3, 9);   // Attack +2 (raw index 3)
    frames(1);
    clear();
    A->command(oga::Command::Status);
    check(saidExact("Charmander, 75 of 126. C-up, Flamethrower, 15 PP. C-right, Slash, 20 PP. C-down, Dig, 10 PP. "
                    "C-left, Fire Spin, 15 PP. Attack +2."),
          "Status is the long form: every move with PP and any stage that has moved");

    // ---- status: landing, a sleep counter ticking, waking (full mode) ----
    clear();
    rawStatus(kPlayer, 0, 0x08); frames(1);
    check(saidExact("Your Charmander is poisoned."), "poison landing is spoken");
    clear();
    rawStatus(kPlayer, 0, 0x00); frames(1);
    check(saidExact("Your Charmander is cured."), "a cleared status is spoken");
    clear();
    rawStatus(kPlayer, 0, 0x03); frames(1);
    check(saidExact("Your Charmander is asleep."), "sleep (low bits) is spoken");
    clear();
    rawStatus(kPlayer, 0, 0x02); frames(2);
    rawStatus(kPlayer, 0, 0x01); frames(2);
    check(NSPOKEN == 0, "the sleep counter ticking down is not a change");
    rawStatus(kPlayer, 0, 0x00); frames(1);
    check(saidExact("Your Charmander woke up."), "waking is spoken");
    clear();
    rawStatus(kPlayer, 0, 0x20); frames(1);
    rawStatus(kPlayer, 0, 0x00); frames(1);
    check(NSPOKEN == 0, "freeze (never seen live) stays unspoken, and so does its clearing");

    // ---- stat stages: Attack/Defense/Special only (Attack already moved to +2 above) ----
    clear();
    stage(2, 6); frames(1);
    check(saidExact("Your Defense fell."), "Defense -1 (raw index 2) is spoken");
    stage(0, 8); frames(1);
    check(saidExact("Your Special rose."), "Special +1 (raw index 0) is spoken");
    stage(3, 11); frames(1);
    check(saidExact("Your Attack rose sharply."), "Attack +2 (raw index 3) is spoken");
    clear();
    stage(1, 9); stage(4, 5); stage(5, 9); stage(6, 3); stage(7, 11); frames(1);
    check(NSPOKEN == 0, "the uncrowned indices (1, 4-7) stay unspoken");
    stage(3, 0xA5); frames(1);
    stage(3, 11); frames(1);
    check(NSPOKEN == 0, "stage garbage and the way back from it are silent");

    // ---- the foe faints, its trainer sends the next, the text names it ----
    clear();
    w32(kHudFoe, 0);
    frames(120);
    for (int hp = 44; hp > 0; hp -= 4) { rawHp(kFoe, 0, hp - 4 < 0 ? 0 : hp - 4); frames(1); }
    rawStatus(kFoe, 0, 0x00);   // the burn goes with the faint
    frames(12);
    check(saidExact("Enemy Machop fainted."), "a faint is spoken as the bar empties");
    check(!said("cured"), "...and the status it loses is not read as a cure");
    // LIVE: the status byte can stay set on a fainted Pokémon, and the command menu can come
    // up before the next one is sent in.
    clear();
    rawStatus(kFoe, 0, 0x10);
    w32(kPhase, 0); frames(1);
    check(saidExact("Your Charmander, 75 of 126. Enemy Machop, fainted."), "a fainted battler is read as fainted, not by its old status");
    check(!said("burned"), "...and its status byte, still set, is neither read nor announced");
    w32(kPhase, 3); frames(1);
    clear();
    msg(5, "Enough! Come back!");
    frames(1);
    check(saidExact("Enough! Come back!"), "the trainer's own line is read");
    clear();
    w32(kHudFoe, 122);
    frames(1);
    check(saidExact("Enemy sent out Hitmonlee."), "the foe's next Pokémon is announced (full mode)");
    msg(0, "Go! MONLEE-HIT!");
    frames(14);
    check(saidExact("Go! Enemy Hitmonlee!"), "...and the game's own line names it by species");
    check(!said("recovered"), "a send-in is not read as healing");
    clear();
    A->command(oga::Command::NextEnemy);
    A->command(oga::Command::NextEnemy);
    check(saidExact("Machop, level 50, fainted. 1 of 2 seen, more not yet seen."), "the enemy walk now has two seen");
    check(saidExact("On the field: Hitmonlee, level 50, 122 of 122. 2 of 2 seen, more not yet seen."), "...the new one on the field");

    // A nickname carrying the ♀ glyph byte is still matched; a stray glyph is logged.
    clear();
    { char line[24] = "Go! RAN-NIDO"; size_t n = strlen(line); line[n] = (char) 0xF5; line[n + 1] = '!'; line[n + 2] = 0; msg(0, line); }
    frames(1);
    check(saidExact("Go! Enemy Nidoran female!"), "a nickname with the ♀ byte is replaced whole");
    check(loggedCount("UNREAD") == 0, "...with nothing left over to log");
    clear();
    { char line[24] = "Odd "; line[4] = (char) 0xC3; strcpy(line + 5, " TEXT here"); msg(4, line); }
    frames(1);
    check(saidExact("Odd  Text here"), "a stray non-text byte is dropped from speech");
    check(loggedCount("UNREAD stadium: message line 4 had bytes that are not text") == 1, "...and logged as unreadable");

    // ---- the player faints with a fainted teammate: no false switch ----
    rawHp(kPlayer, 1, 0);     // Bulbasaur fainted earlier
    clear();
    hit(kPlayer, kHudMe, 0, 0, 5);
    frames(12);
    check(saidExact("Your Charmander fainted."), "the player's faint is spoken");
    check(!said("Go, Bulbasaur"), "a teammate already at 0 HP is not taken for a send-in");
    clear();
    stage(3, 7); stage(2, 7); stage(0, 7);   // the game resets stages as the new battler comes in
    w32(kHudMe, 141);
    frames(1);
    check(saidExact("Go, Ivysaur."), "the player's switch is announced");
    check(!said("Attack") && !said("Defense") && !said("Special"), "stages reset by a switch are not read as falls");
    frames(14);
    check(!said("took") && !said("recovered"), "...and the switch is not read as an HP change");

    // Metronome's PP byte, as the bench saw it: 208 = three PP Ups, 16 PP.
    rawRecord(kPlayer, 2, {2, 50, 0, 141, 141, 0, 0, METRONOME, 0, 0, 0, 0, 208});
    clear();
    w32(kPhase, 1); frames(1);
    check(saidExact("C-up, Metronome, 16 PP."), "a PP byte with PP Ups (208) reads as 16 PP");
    rawPpU(kPlayer, 2, 207);
    w32(kPhase, 3); frames(1); w32(kPhase, 1); frames(1);
    check(said("C-up, Metronome, 15 PP."), "...and counts down as the move is used");

    // ---- leaving battle: silence, a logged phase word, then a fresh battle re-baselines ----
    clear();
    w32(kPhase, 0xFFFFFFFF);
    frames(40);
    w32(kHudMe, 0);
    frames(5);
    check(NSPOKEN == 0, "leaving battle is silent");
    check(loggedCount("UNREAD stadium: battle phase word 0xFFFFFFFF") == 1, "the phase word that ended it is logged once");
    clear();
    A->command(oga::Command::NextAlly);
    check(saidExact("Not in a battle."), "team queries outside battle and lineup say so");
    check(!A->cue_snapshot(&cs), "no cue snapshot outside battle");
    clear();
    A->command(oga::Command::DumpState);
    check(NSPOKEN == 0 && NLOGGED == 13, "the dump writes 13 log lines and speaks nothing");
    check(strstr(LOGGED[0], "phase=FFFFFFFF") != nullptr && strstr(LOGGED[0], "count=3/3") != nullptr,
          "...starting with the state words and the team counts");
    clear();
    A->command(oga::Command::MenuState);
    check(NLOGGED == 1 && strcmp(LOGGED[0], "MENU none") == 0, "MenuState logs MENU none outside battle");

    // ---- brief mode ----
    oga::PokemonStadiumBriefSpeech(true);
    setupBattle();
    A->detach();
    check(A->attach(&host), "re-attach for brief mode");
    clear();
    frames(1);
    check(saidExact("Your Charmander, 126 of 126. Enemy Machop, 142 of 142."), "brief mode still speaks the command-menu line");
    clear();
    w32(kPhase, 1); frames(1);
    check(saidExact("C-up, Flamethrower. C-right, Slash. C-down, Dig. C-left, Fire Spin."), "brief mode drops PP from the Fight menu");
    w32(kPhase, 3); frames(1);
    clear();
    rawStatus(kFoe, 0, 0x10);
    hit(kFoe, kHudFoe, 0, 100, 4); frames(12);
    check(NSPOKEN == 0, "brief mode: a hit above half is silent, and so is the status the game's text carries");
    hit(kFoe, kHudFoe, 0, 70, 4); frames(12);
    check(saidExact("Enemy Machop, below half. 70 of 142."), "brief mode: falling below half is spoken");
    clear();
    hit(kFoe, kHudFoe, 0, 30, 4); frames(12);
    check(saidExact("Enemy Machop, below a quarter. 30 of 142."), "brief mode: falling below a quarter is spoken");
    clear();
    hit(kFoe, kHudFoe, 0, 20, 4); frames(12);
    check(NSPOKEN == 0, "brief mode: further hits below a quarter are silent");
    check(A->cue_snapshot(&cs) && cs.foe_beep, "...but still beep");
    clear();
    hit(kFoe, kHudFoe, 0, 40, 4); frames(12);
    check(NSPOKEN == 0, "brief mode: healing is silent");
    clear();
    stage(3, 9); frames(1);
    check(NSPOKEN == 0, "brief mode: stage changes are left to the game's text");
    clear();
    hit(kFoe, kHudFoe, 0, 0, 5); frames(12);
    check(saidExact("Enemy Machop fainted."), "brief mode: a faint is still spoken");
    clear();
    w32(kHudFoe, 122); frames(14);
    check(NSPOKEN == 0, "brief mode: the send-in is left to the game's own Go! line");
    msg(0, "Go! MONLEE-HIT!"); frames(1);
    check(saidExact("Go! Enemy Hitmonlee!"), "brief mode: the game's text is read");
    oga::PokemonStadiumBriefSpeech(false);

    // ---- ambiguity: two different species on one HP, nothing known yet ----
    setupBattle();
    A->detach();
    check(A->attach(&host), "re-attach");
    rawRecord(kPlayer, 1, {1, 50, 0, 126, 132, BODY_SLAM, TOXIC, LEECH_SEED, RAZOR_LEAF, 25, 15, 10, 10});   // also 126
    clear();
    frames(1);
    check(said("Your Pokémon, 126 HP."), "a tie between two species names neither");
    check(said("Enemy Machop, 142 of 142."), "...while the side that resolves is still read");

    // ---- a record laid in CPU offsets reads the same as the raw ones ----
    memset(RAM, 0, sizeof RAM);
    A->detach();
    check(A->attach(&host), "re-attach for the CPU-layout case");
    {
        uint32_t b = kPlayer;
        w8(b + 0x00, 25);            // Pikachu
        w16(b + 0x02, 70);           // HP
        w8(b + 0x04, 50);            // level
        w8(b + 0x05, 0x10);          // burned
        w8(b + 0x09, THUNDERBOLT);   // C-up
        w8(b + 0x20, 15);
        w16(b + 0x26, 110);          // max HP
    }
    rawRecord(kFoe, 0, {7, 50, 0, 120, 120, 0, 0, TACKLE, 0, 0, 0, 0, 35});
    count(kPlayer, 3); count(kFoe, 3);
    w32(kHudMe, 70); w32(kHudFoe, 120); allStages(7);
    w32(kPhase, 0);
    clear();
    frames(1);
    check(saidExact("Your Pikachu, burned, 70 of 110. Enemy Squirtle, 120 of 120."),
          "a record written at the CPU offsets reads the same as the raw-laid ones");
    w32(kPhase, 1); frames(1);
    check(saidExact("C-up, Thunderbolt, 15 PP."), "...moves and PP included");

    A->detach();
    check(!A->ready(), "detach clears ready");

    printf("%s: %d passed, %d failed\n", g_fail ? "FAIL" : "PASS", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
