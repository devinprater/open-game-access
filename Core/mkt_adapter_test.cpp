/*
 * mkt_adapter_test.cpp — host test for the Mortal Kombat Trilogy (PlayStation) adapter, against
 * SYNTHETIC memory laid out the way the measured map says the real game's RAM is.
 *
 * No disc and no emulator: a 2 MiB fake of PlayStation main RAM (KSEG0 0x80000000), the
 * shipped map's own addresses, and a short script per case. That proves the adapter's logic
 * (screen detection, the menus, the round and the health language, the closeness cue, the
 * pause) and that every address it reads is the one in the map. It cannot prove the map
 * matches a real disc: the measuring is written up in
 * docs/reverse-engineering/mortal-kombat-trilogy.md, and the phone run is on the owner's list.
 */
#include "adapter.h"
#include "mkt_adapter.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace oga { extern const Adapter kMortalKombatTrilogy; }

// The registry (adapters.cpp) lists the Nintendo readers too; this focused test links neither,
// so it supplies inert stand-ins, as the other adapter tests do.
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

static uint8_t RAM[0x200000];
static inline size_t OFF(uint32_t a) { return (size_t) (a & 0x1FFFFF); }

static char SPOKEN[128][400]; static int NSPOKEN = 0;
static char LOGGED[64][256];  static int NLOGGED = 0;

static uint8_t  r8 (void*, uint32_t a) { return RAM[OFF(a)]; }
static uint16_t r16(void*, uint32_t a) { uint16_t v; memcpy(&v, &RAM[OFF(a)], 2); return v; }
static uint32_t r32(void*, uint32_t a) { uint32_t v; memcpy(&v, &RAM[OFF(a)], 4); return v; }
static void spk(void*, const char* s, bool) { if (NSPOKEN < 128) snprintf(SPOKEN[NSPOKEN++], 400, "%s", s); }
static void lg (void*, const char* s) { if (NLOGGED < 64) snprintf(LOGGED[NLOGGED++], 256, "%s", s); }

static void w8 (uint32_t a, uint8_t v)  { RAM[OFF(a)] = v; }
static void w16(uint32_t a, uint16_t v) { memcpy(&RAM[OFF(a)], &v, 2); }
static void w32(uint32_t a, uint32_t v) { memcpy(&RAM[OFF(a)], &v, 4); }

// A fake SPU voice block: 24 voices, 8 halfwords each, starting at 0x1F801C00.
// Key-ons queued here are handed to the adapter on its next frame, the way the
// real core's SPU observer does.
static uint16_t SPU[24 * 8];
static OgaSpuKeyOn KEYONS[8];
static int NKEYONS = 0;
static bool  spuRead(void*, uint32_t reg, uint16_t* out)
{
    if (reg < 0x1F801C00u || reg >= 0x1F801C00u + sizeof(SPU) || (reg & 1u)) return false;
    *out = SPU[(reg - 0x1F801C00u) / 2u];
    return true;
}
static bool spuWrite(void*, uint32_t reg, uint16_t value)
{
    if (reg < 0x1F801C00u || reg >= 0x1F801C00u + sizeof(SPU) || (reg & 1u)) return false;
    SPU[(reg - 0x1F801C00u) / 2u] = value;
    return true;
}
static int spuKeyOns(void*, OgaSpuKeyOn* out, int max)
{
    int n = NKEYONS < max ? NKEYONS : max;
    for (int i = 0; i < n; i++) out[i] = KEYONS[i];
    NKEYONS = 0;
    return n;
}
static void keyOn(int voice, uint16_t start, uint32_t owner)
{
    if (NKEYONS >= 8) return;
    OgaSpuKeyOn& e = KEYONS[NKEYONS++];
    memset(&e, 0, sizeof(e));
    e.voice = (uint16_t) voice; e.start = start;
    e.left = e.right = 0x1F6A;                 // the game's own centred level
    e.stack[27] = owner;                       // the measured stack slot
    SPU[voice * 8 + 0] = e.left; SPU[voice * 8 + 1] = e.right;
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
static void clear(void) { NSPOKEN = 0; oga::AdapterSpeechReset(); }

static const oga::Adapter* A = &oga::kMortalKombatTrilogy;
static const oga::MktMap* M = nullptr;

static void frames(int n) { for (int i = 0; i < n; i++) A->on_frame(); }

static void setScreen(int s)
{
    w8(M->screen_a_addr, oga::kMktScreenIds[s].a);
    w8(M->screen_b_addr, oga::kMktScreenIds[s].b);
}

// Fighter objects live in two slots that swap between fights; x is a signed halfword at +0x12.
static const uint32_t kObjA = 0x800293E8, kObjB = 0x8002939C;
static void setX(uint32_t obj, int16_t x) { w16(obj + M->x_offset, (uint16_t) x); }

static void startFight(int p1id, int p2id, bool swapSlots)
{
    w8(M->fight_addr, M->fight_value);
    setScreen(oga::kMktScreenFight);
    w8(M->p1_id_addr, (uint8_t) p1id);
    w8(M->p2_id_addr, (uint8_t) p2id);
    w16(M->p1_health_addr, M->health_full);
    w16(M->p2_health_addr, M->health_full);
    w16(M->timer_tens_addr, 9);
    w16(M->timer_ones_addr, 9);
    w32(M->p1_wins_addr, 0);
    w32(M->p2_wins_addr, 0);
    w32(M->p1_obj_ptr_addr, swapSlots ? kObjB : kObjA);
    w32(M->p2_obj_ptr_addr, swapSlots ? kObjA : kObjB);
}

// The two press records: a word (the end pointer) then (halfword frame, halfword code) entries.
static const uint32_t kBtnQ = 0x800321AC, kDirQ = 0x80032200;
struct P { uint16_t t, code; };
static void setQueues(const P* btn, int nb, const P* dir, int nd)
{
    for (int i = 0; i < nb; i++) { w16(kBtnQ + 4 + 4u * i, btn[i].t); w16(kBtnQ + 6 + 4u * i, btn[i].code); }
    for (int i = 0; i < nd; i++) { w16(kDirQ + 4 + 4u * i, dir[i].t); w16(kDirQ + 6 + 4u * i, dir[i].code); }
    w32(kBtnQ, kBtnQ + 4 + 4u * nb);
    w32(kDirQ, kDirQ + 4 + 4u * nd);
}
enum { HP = 0, LP, BL, HK, LK, RN, UP, DN, LEFT, RIGHT };

int main()
{
    oga::Host H = {};
    H.read8 = r8; H.read16 = r16; H.read32 = r32; H.speak = spk; H.log = lg;
    H.spu_read = spuRead; H.spu_write = spuWrite; H.spu_key_ons = spuKeyOns;
    M = oga::MktCurrentMap();

    int pass = 0, fail = 0;
    #define CHECK(c, m) do { if (c) { pass++; } else { fail++; printf("  FAIL: %s\n", m); } } while (0)

    // ---- identity ---------------------------------------------------------------------
    CHECK(strcmp(A->game_code, "SLUS00330") == 0, "game code SLUS00330");
    CHECK(strcmp(A->id, "mkt") == 0, "id is mkt");
    CHECK(oga::find_by_game_code("SLUS00330") == A, "the registry resolves the disc serial");
    CHECK(oga::find_by_game_code("SLUS0033") == nullptr, "a truncated serial matches nothing");
    CHECK(A->attach(&H), "attach accepts the host");
    CHECK(A->ready(), "ready from the first frame");

    // ---- the shipped map: every address measured, none left empty -------------------------
    CHECK(M->screen_a_addr && M->screen_b_addr && M->main_cursor_addr && M->options_cursor_addr &&
          M->konfigure_cursor_addr && M->select_cursor_addr && M->select_table_addr &&
          M->fight_addr && M->p1_health_addr && M->p2_health_addr && M->p1_wins_addr &&
          M->p2_wins_addr && M->p1_obj_ptr_addr && M->p2_obj_ptr_addr && M->pause_addr &&
          M->ladder_cursor_addr && M->continue_count_addr,
          "the shipped map has every measured address");
    CHECK(M->health_full == 166, "a full bar reads 166 (0xA6)");
    CHECK(M->gap_far > M->gap_near, "the arena gap runs near to far");

    // ---- an all-zero RAM says nothing ---------------------------------------------------------
    clear();
    frames(60);
    CHECK(NSPOKEN == 0, "all-zero RAM (boot) is silent");
    clear();
    A->command(oga::Command::WhereAmI);
    CHECK(said("Not in a fight or a menu I know"), "Where Am I on an unknown screen says so");

    // ---- the main menu ----------------------------------------------------------------------
    clear();
    setScreen(oga::kMktScreenMain); w8(M->main_cursor_addr, 0);
    frames(5);
    CHECK(NSPOKEN == 0, "a screen must hold before it speaks (a flicker is silent)");
    frames(20);
    CHECK(said("Main menu. Mortal Kombat."), "the main menu announces itself and the highlighted box");
    clear();
    w8(M->main_cursor_addr, 1); frames(1);
    CHECK(said("2 on 2 Kombat"), "cursor to box 2");
    clear();
    w8(M->main_cursor_addr, 2); frames(1);
    CHECK(said("8 Player Kombat"), "cursor to box 3");
    clear();
    w8(M->main_cursor_addr, 3); frames(1);
    CHECK(said("Options"), "cursor to box 4");
    clear();
    frames(10);
    CHECK(NSPOKEN == 0, "a cursor that did not move says nothing");
    clear();
    A->command(oga::Command::WhereAmI);
    CHECK(said("Main menu. Options."), "Where Am I on the main menu says the box");

    // ---- the options hub -----------------------------------------------------------------------
    clear();
    setScreen(oga::kMktScreenOptions); w8(M->options_cursor_addr, 0);
    frames(20);
    CHECK(said("Options. Game Konfigure."), "options hub announces itself");
    clear();
    w8(M->options_cursor_addr, 1); frames(1);
    CHECK(said("Kontrol Konfigure"), "hub icon 2");
    clear();
    w8(M->options_cursor_addr, 3); frames(1);
    CHECK(said("Sound and Music"), "hub icon 4 (the question-mark icon is skipped by the game)");
    clear();
    w8(M->options_cursor_addr, 4); frames(1);
    CHECK(said("Exit Kombat"), "hub icon 5");

    // ---- Game Konfigure ------------------------------------------------------------------------
    clear();
    w8(M->options_cursor_addr, 0); frames(1);
    clear();
    w8(M->konfigure_cursor_addr, 0); w8(M->difficulty_addr, 2);
    setScreen(oga::kMktScreenKonfigure);
    frames(20);
    CHECK(said("Game Konfigure. Difficulty, Medium."), "Game Konfigure from the hub reads the first row with its value");
    clear();
    w8(M->difficulty_addr, 3); frames(1);
    CHECK(said("Difficulty, Hard"), "changing the difficulty says the new value");
    clear();
    w8(M->konfigure_cursor_addr, 6); frames(1);
    CHECK(said("Shang Tsung's morphs"), "row 7");
    clear();
    w8(M->konfigure_cursor_addr, 11); frames(1);
    CHECK(said("Exit"), "the last row is Exit");

    // ---- choose your destiny: the Konfigure id pair, reached from character select ----------------
    clear();
    setScreen(oga::kMktScreenOther); frames(20);
    setScreen(oga::kMktScreenSelect); frames(20);
    clear();
    w8(M->p2_id_addr, 26);                              // a stale foe id, as measured before the climb
    w32(M->ladder_cursor_addr, 0);
    setScreen(oga::kMktScreenKonfigure); w8(M->konfigure_cursor_addr, 1);
    frames(30);
    CHECK(said("Choose your destiny. Novice."), "the ladder after character select says its title and the tower");
    CHECK(saidCount("Novice") == 1, "the first tower is said once, not again on the next frame");
    CHECK(!said("Game Konfigure") && !said("Blood"), "and does not read Konfigure rows");
    clear();
    w8(M->konfigure_cursor_addr, 2); frames(5);
    CHECK(NSPOKEN == 0, "the Konfigure row byte means nothing on the ladder");
    w32(M->ladder_cursor_addr, 1); frames(1);
    CHECK(said("Warrior."), "tower 2 is Warrior");
    clear();
    w32(M->ladder_cursor_addr, 2); frames(1);
    CHECK(said("Master."), "tower 3 is Master");
    clear();
    w32(M->ladder_cursor_addr, 3); frames(1);
    CHECK(said("Champion."), "tower 4 is Champion");
    clear();
    A->command(oga::Command::WhereAmI);
    CHECK(said("Choose your destiny. Champion."), "Where Am I on the ladder says the tower");
    clear();
    w32(M->ladder_cursor_addr, 16); frames(5);          // a tower is picked: the climb's own values
    CHECK(NSPOKEN == 0, "the climb's values are not towers");
    w32(M->ladder_cursor_addr, 2); frames(2);
    CHECK(NSPOKEN == 0, "once climbing, the word is not read as a tower again");
    w8(M->p2_id_addr, 20); frames(1);
    CHECK(said("Next opponent: Ermac."), "the foe's id changing during the climb names the first opponent");
    clear();
    frames(5);
    CHECK(NSPOKEN == 0, "the opponent is said once");
    w32(M->ladder_cursor_addr, 0);

    // ---- character select -------------------------------------------------------------------------
    // The slot -> fighter table lives in RAM; plant the first four entries measured on the disc.
    static const uint16_t kTable[4] = { 23, 29, 8, 1 };
    for (int i = 0; i < 4; i++) w16(M->select_table_addr + 2u * (uint32_t) i, kTable[i]);
    setScreen(oga::kMktScreenOther); frames(20);
    clear();
    w8(M->select_cursor_addr, 0);
    setScreen(oga::kMktScreenSelect);
    frames(20);
    CHECK(said("Choose your fighter. Noob Saibot."), "character select announces the highlighted fighter by name");
    clear();
    w8(M->select_cursor_addr, 1); frames(1);
    CHECK(said("Baraka"), "slot 1 is Baraka");
    CHECK(!said("Tarkatan"), "moving the cursor says only the name");
    clear();
    A->command(oga::Command::WhereAmI);
    CHECK(said("Choose your fighter. Baraka. A Tarkatan with a mouth full of sharp teeth"),
          "Where Am I on select adds what the highlighted fighter looks like");
    clear();
    w8(M->select_cursor_addr, 2); frames(1);
    CHECK(said("Cyrax"), "slot 2 is Cyrax");
    clear();
    w8(M->select_cursor_addr, 3); frames(1);
    CHECK(said("Sonya"), "slot 3 is Sonya");
    clear();
    w16(M->select_table_addr + 2u * 3, 33); frames(0);
    w8(M->select_cursor_addr, 0); frames(1);
    w8(M->select_cursor_addr, 3); frames(1);
    CHECK(said("Fighter 33"), "an id that is not known is spoken as a number, not guessed");
    clear();
    w16(M->select_table_addr + 2u * 3, 22); w8(M->select_cursor_addr, 0); frames(1);
    w8(M->select_cursor_addr, 3); frames(1);
    CHECK(said("Smoke") && !said("Fighter 22"), "22 is the human Smoke");
    clear();
    w16(M->select_table_addr + 2u * 3, 36); w8(M->select_cursor_addr, 0); frames(1);
    w8(M->select_cursor_addr, 3); frames(1);
    CHECK(said("Kano"), "id 36 (a ladder fighter, seen on the health bar) is Kano");
    clear();
    w16(M->select_table_addr + 2u * 3, 33); w8(M->select_cursor_addr, 0); frames(1);
    w8(M->select_cursor_addr, 3); frames(1);
    CHECK(said("Fighter 33"), "an unseen ladder id is a number");
    w16(M->select_table_addr + 2u * 3, 1);
    clear();
    w8(M->select_cursor_addr, 200); frames(2);
    CHECK(NSPOKEN == 0, "a slot out of range says nothing");

    // ---- a fight: the round, who, health ------------------------------------------------------
    setScreen(oga::kMktScreenOther); w8(M->fight_addr, 0); frames(20);
    clear();
    startFight(4, 16, false);                         // Sub-Zero against Jade, slots as in the first fight
    setX(kObjA, 460); setX(kObjB, 521);
    frames(10);
    CHECK(NSPOKEN == 0, "nothing is said before the fight flag has held");
    frames(15);
    CHECK(said("Round 1. Sub-Zero versus Jade."), "the round starts with who is fighting");
    clear();
    frames(30);
    CHECK(NSPOKEN == 0, "the round line is said once");

    // the round timer: two digits, said at 30, 10 and 5 seconds
    auto setTime = [&](int t) { w16(M->timer_tens_addr, (uint16_t) (t / 10)); w16(M->timer_ones_addr, (uint16_t) (t % 10)); };
    setTime(45); frames(1);
    CHECK(NSPOKEN == 0, "an ordinary tick says nothing");
    setTime(31); frames(1);
    CHECK(NSPOKEN == 0, "31 seconds says nothing");
    setTime(30); frames(1);
    CHECK(said("30 seconds."), "30 seconds is said");
    clear();
    setTime(29); frames(1);
    CHECK(NSPOKEN == 0, "a latched mark is not repeated");
    setTime(10); frames(1);
    CHECK(said("10 seconds."), "10 seconds is said");
    clear();
    setTime(5); frames(1);
    CHECK(said("5 seconds."), "5 seconds is said");
    clear();
    w16(M->timer_ones_addr, 12); frames(1);
    CHECK(NSPOKEN == 0, "a digit above 9 is not a timer");
    A->command(oga::Command::WhereAmI);
    CHECK(!said("seconds left"), "and Where Am I does not report it");
    clear();
    setTime(99); frames(1);
    setTime(98); frames(1);
    setTime(30); frames(1);
    CHECK(said("30 seconds."), "a new round re-arms the marks");
    clear();
    A->command(oga::Command::WhereAmI);
    CHECK(said("30 seconds left."), "Where Am I in a fight reports the time");
    clear();
    setTime(99);

    // health: hits, milestones, beeps
    oga::CueSnapshot cs;
    CHECK(A->cue_snapshot && A->cue_snapshot(&cs) && cs.battle && cs.locked, "the cue snapshot is a battle with a lock");
    clear();
    w16(M->p2_health_addr, 140); frames(1);
    CHECK(A->cue_snapshot(&cs) && cs.foe_beep && cs.foe_beep_pan > 0.0f, "a hit on the foe beeps on the right");
    CHECK(!A->cue_snapshot(&cs) || !cs.foe_beep, "a beep fires once per hit");
    CHECK(NSPOKEN == 0, "an ordinary hit beeps without speaking");
    w16(M->p2_health_addr, 120); frames(1);   // 72 percent
    CHECK(said("Foe health 75 percent"), "the foe's 75 percent milestone is spoken");
    clear();
    w16(M->p1_health_addr, 80); frames(1);    // 48 percent
    CHECK(A->cue_snapshot(&cs) && cs.own_beep && cs.own_beep_pan < 0.0f, "a hit on you beeps on the left");
    CHECK(said("Your health 50 percent"), "your 50 percent milestone is spoken");
    clear();
    w16(M->p1_health_addr, 10); frames(1);    // 6 percent
    CHECK(said("Your health nearly gone"), "nearly gone is spoken");
    clear();
    w16(M->p1_health_addr, 9); frames(1);
    CHECK(NSPOKEN == 0, "a latched milestone is not repeated");
    A->cue_snapshot(&cs);                      // drain the pending beeps
    clear();
    w16(M->p1_health_addr, 0xFFFF); frames(1);
    CHECK(NSPOKEN == 0 && (!A->cue_snapshot(&cs) || !cs.own_beep), "a garbage health read neither beeps nor speaks");
    w16(M->p1_health_addr, 9);

    // closeness and side, read through the slot pointers
    clear();
    w32(M->p1_health_addr - 0, 0); w16(M->p1_health_addr, 100);
    setX(kObjA, 460); setX(kObjB, 470);        // touching
    frames(1);
    CHECK(A->cue_snapshot(&cs) && cs.locked && cs.dist < 6.0f, "touching fighters give the fastest beacon");
    setX(kObjA, 100); setX(kObjB, 400);        // across the arena
    frames(1);
    CHECK(A->cue_snapshot(&cs) && cs.locked && cs.dist > 40.0f, "far apart gives the slowest beacon");
    // the foe jumps over: P2's x goes left of P1's
    clear();
    setX(kObjA, 300); setX(kObjB, 200);
    frames(3);
    CHECK(NSPOKEN == 0, "a side change must hold before it is said");
    frames(10);
    CHECK(said("Foe on your left."), "the foe crossing over is said");
    clear();
    A->command(oga::Command::WhereAmI);
    CHECK(said("Round 1.") && said("Your health") && said("on your left"), "Where Am I in a fight: round, health, side");

    // ---- the game's own voices in the stereo field -------------------------------------------
    // A foe voice keyed on from the foe's object goes to the foe's side; your own voice
    // stays near the centre, slightly toward the foe; the announcer stays centred.
    clear();
    memset(SPU, 0, sizeof(SPU)); NKEYONS = 0;
    setX(kObjA, 300); setX(kObjB, 500);         // P1 left, P2 right, 200 apart of a 250 arena
    keyOn(5, 0x6466, kObjB);                    // foe voice
    keyOn(6, 0x392E, kObjA);                    // your voice
    keyOn(7, 0x95DE, 0);                        // announcer: no fighter on the stack
    frames(1);
    uint16_t foeL = SPU[5 * 8], foeR = SPU[5 * 8 + 1];
    uint16_t ownL = SPU[6 * 8], ownR = SPU[6 * 8 + 1];
    uint16_t annL = SPU[7 * 8], annR = SPU[7 * 8 + 1];
    CHECK(foeL < foeR && foeR >= 0x1800, "a foe voice is panned to the foe's side and keeps its level");
    CHECK(ownL < ownR && (ownR - ownL) < (ownR / 5), "your own voice stays near centre, a little toward the foe");
    CHECK(annL == 0x1F6A && annR == 0x1F6A, "a voice with no fighter on its stack stays centred");
    setX(kObjA, 300); setX(kObjB, 100);         // the foe jumps over to your left
    frames(3);
    CHECK(SPU[5 * 8] > SPU[5 * 8 + 1], "a tracked foe voice follows the foe across to the other side");
    NKEYONS = 0;

    // ---- round results ----------------------------------------------------------------------------
    clear();
    w16(M->p1_health_addr, 0);  frames(1);            // you are KO'd
    w32(M->p2_wins_addr, 1);    frames(1);
    CHECK(said("Foe wins the round. 0 to 1."), "the foe taking a round is said");
    clear();
    w16(M->p1_health_addr, M->health_full); w16(M->p2_health_addr, M->health_full); frames(1);
    CHECK(said("Round 2. Sub-Zero versus Jade."), "the refill after a KO announces the next round");
    clear();
    w32(M->p1_wins_addr, 1); frames(1);
    CHECK(said("You win the round. 1 to 1."), "you taking a round is said");
    clear();
    w16(M->p2_health_addr, 0); frames(1);
    w16(M->p1_health_addr, 0); w32(M->p2_wins_addr, 2); frames(1);
    CHECK(said("Jade wins the match."), "the foe's second round is the match, said with the foe's name");
    clear();
    w16(M->p1_health_addr, M->health_full); w16(M->p2_health_addr, M->health_full); frames(2);
    CHECK(saidCount("Round") == 0, "no next round is announced after the match is over");

    // ---- the pause ---------------------------------------------------------------------------------
    clear();
    w32(M->p1_wins_addr, 0); w32(M->p2_wins_addr, 0);
    w8(M->pause_addr, M->pause_value); frames(1);
    CHECK(said("Paused."), "pausing is said");
    clear();
    w16(M->p2_health_addr, 30); frames(3);
    CHECK(NSPOKEN == 0, "nothing under a pause speaks");
    CHECK(A->cue_snapshot(&cs) && !cs.locked, "the beacon is silent while paused");
    clear();
    A->command(oga::Command::MenuState);
    CHECK(said("Paused."), "the menu key says Paused");
    clear();
    w8(M->pause_addr, 0); frames(1);
    CHECK(said("Resumed."), "resuming is said");
    clear();
    w8(M->pause_addr, M->pause_value); frames(1);
    CHECK(said("Paused."), "pausing twice is two pauses, not a repeat");
    // the pause menu: Select opens Continue/Quit, Quit opens a Yes/No confirm (stack-slot highlights)
    clear();
    w32(M->pause_menu_addr, 0x801); frames(1);
    CHECK(said("Pause menu. Continue."), "the pause menu opening says its first row");
    clear();
    w32(M->pause_menu_addr, 0x800); frames(1);
    CHECK(said("Quit.") && !said("Pause menu"), "moving to Quit says the row only");
    clear();
    w32(M->pause_confirm_addr, 0x801); frames(1);
    CHECK(said("Quit game? No."), "the confirm opens on No");
    clear();
    w32(M->pause_confirm_addr, 0x800); frames(1);
    CHECK(said("Quit game? Yes."), "and moves to Yes");
    clear();
    A->command(oga::Command::MenuState);
    CHECK(said("Paused. Quit game? Yes."), "the menu key reads the confirm row");
    clear();
    w32(M->pause_confirm_addr, 0); w32(M->pause_menu_addr, 0x801); frames(1);
    CHECK(said("Continue."), "backing out of the confirm says the menu row again");
    clear();
    w32(M->pause_menu_addr, 0x1234); frames(2);
    CHECK(NSPOKEN == 0, "a stack value that is not a highlight says nothing");
    w32(M->pause_menu_addr, 0);
    w8(M->pause_addr, 0); frames(1);

    // ---- slots swap between fights -------------------------------------------------------------------
    setScreen(oga::kMktScreenOther); w8(M->fight_addr, 0); frames(20);
    clear();
    startFight(31, 7, true);                          // Johnny Cage against Sektor, objects in the other slots
    setX(kObjB, 432); setX(kObjA, 559);               // you (slot B) are on the left
    frames(25);
    CHECK(said("Round 1. Johnny Cage versus Sektor."), "the next fight names its own fighters");
    clear();
    A->command(oga::Command::WhereAmI);
    CHECK(said("on your right"), "with the objects in the other slots the foe is still on the right");
    CHECK(A->cue_snapshot(&cs) && cs.locked, "and the beacon still reads the pair through the pointers");

    // an empty slot (no object between fights) is not a position
    w32(M->p1_obj_ptr_addr, 0);
    clear();
    frames(3);
    CHECK(A->cue_snapshot(&cs) && !cs.locked, "a null object pointer is not a position");
    w32(M->p1_obj_ptr_addr, kObjB);

    // In a fight the id pair can read as a menu's (the second fight of a climb showed 2/2, the
    // main menu's pair); the fight flag wins and no menu speaks.
    clear();
    w8(M->screen_a_addr, 2); w8(M->screen_b_addr, 2); w8(M->main_cursor_addr, 0);
    frames(40);
    CHECK(!said("Main menu"), "the main menu's id pair in a fight does not speak the menu");

    // ---- between fights: the ladder, with the fight flag still up -----------------------------------
    clear();
    w32(M->p1_wins_addr, 2); frames(1);                 // you take the match
    CHECK(said("You win the match."), "winning the second round wins the match");
    w16(M->p2_health_addr, 0); frames(1);
    w32(M->p1_wins_addr, 0); w32(M->p2_wins_addr, 0); frames(1);   // the game clears the wins
    clear();
    w8(M->p2_id_addr, 17); frames(1);                   // the ladder shows the next foe
    CHECK(said("Next opponent: Mileena."), "the ladder between fights names the next opponent");
    clear();
    frames(10);
    CHECK(NSPOKEN == 0, "once");
    A->command(oga::Command::WhereAmI);
    CHECK(said("Next opponent: Mileena.") && !said("health"), "Where Am I on the ladder names the next foe, not the old bars");
    clear();
    w16(M->p1_health_addr, M->health_full); w16(M->p2_health_addr, M->health_full); frames(1);
    CHECK(said("Round 1. Johnny Cage versus Mileena."), "the next fight starts with round 1 and both names");
    CHECK(!said("Next opponent"), "and the round line does not repeat the ladder line");

    // A round won on time leaves both bars up; the next round is still announced, and after a
    // match won on time the next fight is too, so Where Am I leaves the ladder line behind.
    clear();
    w16(M->p2_health_addr, 40); frames(1);
    w32(M->p1_wins_addr, 1); frames(1);
    CHECK(said("You win the round. 1 to 0."), "a round won on time is said");
    clear();
    w16(M->p2_health_addr, M->health_full); frames(1);
    CHECK(said("Round 2. Johnny Cage versus Mileena."), "the refill after a round won on time announces the next round");
    clear();
    w16(M->p2_health_addr, 50); frames(1);
    w32(M->p1_wins_addr, 2); frames(1);
    CHECK(said("You win the match."), "a match won on time is said");
    w32(M->p1_wins_addr, 0); w32(M->p2_wins_addr, 0); frames(1);
    clear();
    w8(M->p2_id_addr, 1); frames(1);
    CHECK(said("Next opponent: Sonya."), "the next foe after a match won on time is said");
    clear();
    w16(M->p2_health_addr, M->health_full); frames(1);
    CHECK(said("Round 1. Johnny Cage versus Sonya."), "and the next fight still starts with its round line");
    clear();
    A->command(oga::Command::WhereAmI);
    CHECK(said("health") && !said("Next opponent"), "Where Am I in that fight reads the fight, not the ladder");

    // ---- continue screen ------------------------------------------------------------------------------
    // The fight's own id pair varies by arena (7/3 measured), so the fight flag, not the pair,
    // says a fight came first.
    clear();
    w8(M->screen_a_addr, 7); w8(M->screen_b_addr, 3); w8(M->fight_addr, M->fight_value); frames(20);
    clear();
    w8(M->fight_addr, 0);
    w32(M->continue_count_addr, 9);
    setScreen(oga::kMktScreenContinue); frames(20);
    CHECK(said("Continue? Press start. 9."), "the continue screen after a fight is said, with the countdown");
    clear();
    frames(10);
    CHECK(NSPOKEN == 0, "a countdown that did not move says nothing");
    w32(M->continue_count_addr, 8); frames(1);
    CHECK(said("8."), "the countdown is said as it drops");
    clear();
    w32(M->continue_count_addr, 42); frames(2);
    CHECK(NSPOKEN == 0, "a value above 9 is not a countdown");
    w32(M->continue_count_addr, 7); frames(1);
    clear();
    A->command(oga::Command::WhereAmI);
    CHECK(said("Continue? Press start. 7 seconds."), "Where Am I on the continue screen says the time left");
    clear();
    setScreen(oga::kMktScreenOther); frames(20);
    setScreen(oga::kMktScreenContinue); frames(20);
    CHECK(NSPOKEN == 0, "all-zero frames that do not follow a fight are not a continue screen");
    w32(M->continue_count_addr, 3); frames(1);
    CHECK(NSPOKEN == 0, "and their word is not read as a countdown");

    // The screen can settle before the game writes the first digit (measured: about 140 frames).
    w8(M->screen_a_addr, 7); w8(M->screen_b_addr, 3); w8(M->fight_addr, M->fight_value); frames(20);
    w8(M->fight_addr, 0);
    w32(M->continue_count_addr, 42);
    clear();
    setScreen(oga::kMktScreenContinue); frames(20);
    CHECK(said("Continue? Press start.") && !said("42"), "a continue screen with no digit yet says only its line");
    clear();
    w32(M->continue_count_addr, 9); frames(1);
    CHECK(said("9."), "and the first digit is said when it appears");

    // ---- finishing moves ------------------------------------------------------------------------------
    CHECK(M->finish_kind_addr == 0x8003253C && M->p1_button_queue_addr == kBtnQ && M->p1_dir_queue_addr == kDirQ,
          "the shipped map has the finisher byte and both press records");
    setScreen(oga::kMktScreenOther); w8(M->fight_addr, 0); frames(30);
    w8(M->finish_kind_addr, 0);
    startFight(18, 1, false);                          // Scorpion against Sonya
    setX(kObjA, 100); setX(kObjB, 200);                // Sonya on the right
    frames(40);
    w16(M->p2_health_addr, 0); frames(5);              // Finish him
    {
        const P b[] = {{10, BL}, {40, HK}}, d[] = {{15, DN}, {20, DN}, {30, UP}};
        setQueues(b, 2, d, 3);
    }
    clear();
    w8(M->finish_kind_addr, 1); frames(1);
    CHECK(said("Fatality: Toasty! Scorpion pulls off his mask") && said("burning Sonya down to a skeleton"),
          "a fatality is named from the presses, with what happens and the loser's name");
    clear(); frames(30);
    CHECK(NSPOKEN == 0, "the byte staying up says nothing more");

    w8(M->finish_kind_addr, 0); frames(1);
    {   // Hell Hand: F F B LP with the foe on the right (right, right, left)
        const P b[] = {{16, LP}}, d[] = {{10, RIGHT}, {12, RIGHT}, {14, LEFT}};
        setQueues(b, 1, d, 3);
    }
    clear();
    w8(M->finish_kind_addr, 1); frames(1);
    CHECK(said("Fatality: Hell Hand. A giant flaming hand"), "the second fatality is told from the first");

    w8(M->finish_kind_addr, 0); frames(1);
    setX(kObjA, 200); setX(kObjB, 100);                // Sonya now on the left: F is left
    {
        const P b[] = {{16, LP}}, d[] = {{10, LEFT}, {12, LEFT}, {14, RIGHT}};
        setQueues(b, 1, d, 3);
    }
    clear();
    w8(M->finish_kind_addr, 1); frames(1);
    CHECK(said("Fatality: Hell Hand."), "toward and away follow which side the foe is on");

    w8(M->finish_kind_addr, 0); frames(1);
    setX(kObjA, 100); setX(kObjB, 200);                // Sonya back on the right
    {   // Toasty! across the frame counter's wrap: 65530, 65534, then 2, 6, 10
        const P b[] = {{65530, BL}, {10, HK}}, d[] = {{65534, DN}, {2, DN}, {6, UP}};
        setQueues(b, 2, d, 3);
    }
    clear();
    w8(M->finish_kind_addr, 1); frames(1);
    CHECK(said("Fatality: Toasty!"), "presses on both sides of the frame counter's wrap stay in order");

    w8(M->finish_kind_addr, 0); frames(1);
    {   // Toasty!'s first presses long ago, then only the last one now: not a Toasty!
        const P b[] = {{100, BL}, {5000, HK}}, d[] = {{110, DN}, {120, DN}, {130, UP}};
        setQueues(b, 2, d, 3);
    }
    clear();
    w8(M->finish_kind_addr, 1); frames(1);
    CHECK(said("Fatality.") && !said("Toasty"), "presses from long ago are not read as part of the move");

    w8(M->finish_kind_addr, 0); frames(1);
    {   // only the last press in common: not enough to pick
        const P b[] = {{16, HK}}, d[] = {{10, DN}};
        setQueues(b, 1, d, 1);
    }
    clear();
    w8(M->finish_kind_addr, 1); frames(1);
    CHECK(said("Fatality.") && !said("Toasty") && !said("Hell Hand"), "unclear presses name no move");

    w8(M->finish_kind_addr, 0); frames(1);
    w32(kBtnQ, 0x80100000);                            // an end pointer outside the record
    clear();
    w8(M->finish_kind_addr, 1); frames(1);
    CHECK(said("Fatality.") && !said("Toasty") && !said("Hell Hand"), "a broken record is refused, not read");

    w8(M->finish_kind_addr, 0); frames(1); clear();
    w8(M->finish_kind_addr, 4); frames(1);
    CHECK(said("Friendship: Skull in the Box. Scorpion holds out a box"), "a friendship is named and described");
    w8(M->finish_kind_addr, 0); frames(1); clear();
    w8(M->finish_kind_addr, 5); frames(1);
    CHECK(said("Babality: Sonya turns into a baby."), "a babality names the loser");
    w8(M->finish_kind_addr, 0); frames(1); clear();
    w8(M->finish_kind_addr, 2); frames(1);
    CHECK(said("Finishing move."), "a kind not seen on the disc is still said");

    // the foe won: player 2's presses are not read, so the fatality is not named
    w8(M->finish_kind_addr, 0); w16(M->p2_health_addr, 80); w16(M->p1_health_addr, 0); frames(1);
    {
        const P b[] = {{10, BL}, {40, HK}}, d[] = {{15, DN}, {20, DN}, {30, UP}};
        setQueues(b, 2, d, 3);
    }
    clear();
    w8(M->finish_kind_addr, 1); frames(1);
    CHECK(said("Fatality.") && !said("Toasty"), "a fatality by player 2 is not matched to player 1's presses");
    w8(M->finish_kind_addr, 0); frames(1); clear();
    w8(M->finish_kind_addr, 4); frames(1);
    CHECK(said("Friendship: Flowers."), "player 2's friendship is named, with no description when none was seen");

    // a fight joined with the byte already up (a state loaded mid-finish) stays quiet
    w8(M->fight_addr, 0); frames(2);
    w8(M->finish_kind_addr, 1);
    clear();
    startFight(18, 1, false); frames(40);
    CHECK(!said("Fatality"), "a finisher already under way when the fight is joined is not said");
    w8(M->finish_kind_addr, 0);
    w8(M->fight_addr, 0); setScreen(oga::kMktScreenOther); frames(30);
    memset(&RAM[OFF(kBtnQ)], 0, 0xA8);

    // ---- the commands that have nothing to cycle -------------------------------------------------------
    clear();
    A->command(oga::Command::NextEnemy);
    CHECK(said("Not mapped yet"), "NextEnemy refuses honestly (one foe, nothing to cycle)");
    clear();
    A->command(oga::Command::MenuNext);
    CHECK(NSPOKEN == 0, "menu echoes are ignored silently");

    // ---- the dump ---------------------------------------------------------------------------------------
    memcpy(&RAM[OFF(0x800F846A)], "MORTAL", 7);
    NLOGGED = 0; clear();
    A->command(oga::Command::DumpState);
    bool hitLogged = false, mapLogged = false;
    for (int i = 0; i < NLOGGED; i++) {
        if (strstr(LOGGED[i], "\"KOMBAT\"") == nullptr && strstr(LOGGED[i], "map:")) mapLogged = true;
        if (strstr(LOGGED[i], "scan done")) hitLogged = true;
    }
    CHECK(mapLogged && hitLogged, "the dump logs the map state and the scan");
    CHECK(said("Memory scan written"), "the dump says where it wrote");

    // ---- a map with nothing set switches everything off ------------------------------------------------
    static const oga::MktMap kEmpty = {};
    oga::MktSetMap(&kEmpty);
    M = oga::MktCurrentMap();
    clear();
    setScreen(oga::kMktScreenMain);                    // addresses are 0, so these wrote nothing useful
    w8(0x800283BC, 2); w8(0x80028408, 2);
    frames(40);
    CHECK(NSPOKEN == 0, "an unset map speaks nothing");
    A->command(oga::Command::WhereAmI);
    CHECK(said("Not mapped yet"), "an unset map says it is not mapped");
    CHECK(A->cue_snapshot && !A->cue_snapshot(&cs), "an unset map gives no cue");
    oga::MktSetMap(nullptr);
    M = oga::MktCurrentMap();
    CHECK(M->fight_addr == 0x80032478, "passing nullptr restores the shipped map");

    A->detach();
    printf("mkt-adapter: %s (%d checks)\n", fail ? "FAIL" : "PASS", pass + fail);
    return fail ? 1 : 0;
}
