/*
 * dissidia012_adapter.cpp — Dissidia 012 Final Fantasy (PSP, ULUS10566) adapter, first cut.
 *
 * STATUS: the title/setup/main menus, the field position query, the gateway
 * board reader (session 11) and the battle HUD reader (addendum 58: health beeps and
 * milestones, BREAK, battle Where Am I), the battle message line (addendum 63) and
 * Lightning's Paradigm, yours and the foe's (addendum 64) and the pop-up banners (addendum 65)
 * speak, the lock-on beacon and the foe query give the foe's distance (addendum 66), and the
 * tutorial's picture pages are read from words transcribed off the disc (addendum 67), and a
 * fight's end says Victory or Defeat and reads the winner's voiced line (addendum 68), and the
 * voiced line before a fight is read from its subtitle (addendum 69), and the Next prompt after
 * a fight loads is spoken (addendum 70), and story subtitles, the opening movie's among them,
 * are read as they come up (addendum 71), and the foe query says which way the foe is
 * (addendum 72), and story narration and the pause menus are read (addendum 73), and the
 * dialogue on the story's walking areas is read like the moogle's (addendum 74), and the
 * Customization menu's list, its help lines and its introduction page are read (addendum 75),
 * and the first lists inside Abilities, Equipment, Accessories and Summons, Abilities' short
 * lists and the Yes or No boxes are read (addendum 76), and Abilities' slots, Lightning's
 * paradigms, the lists of abilities to enable and the List of all known abilities are read
 * (addendum 77), and Adjust Level and its Yes or No box are read (addendum 78), and the field's
 * pause menu, its Save and Quit box and the Start Menu after it are read (addendum 79), and the
 * Help Manual's topics and pages (addendum 80), and the start menu's help lines, its submenus
 * and its Save and Quit box (addendum 95).
 * Every address below is STATIC (decrypted EBOOT, Ghidra project oga-ghidra-dissidia012)
 * and is NOT runtime-confirmed. Do not carry an address from dissidia_adapter.cpp
 * (ULUS10437) into this file: 012 loads at 0x08804040, has three overlays linked at
 * 0x089dd4c0, and its board and battle code was rewritten. See
 * docs/research/dissidia-012-start.md for the carry-over survey.
 *
 * Plumbing that survived byte-for-byte (masked-opcode match), so the original's
 * menu-manager READ PATH should port once the live addresses are re-found:
 *   menu selection validator   0x088d75f0   (orig FUN_00250538)
 *   menu event dispatcher      0x088cf550   (orig FUN_0024932c)
 *   menu node lookup           0x088da828   (orig FUN_0025468c)
 *   menu input consumer        0x088ea070   (orig FUN_00267cb8)
 *   pad read / input sink      0x08871e24 / 0x08871bd0
 *   event poster / SFX poster  0x088a9de8 / 0x0882fa10
 * In OVL_BATTLE_APP (only valid while that overlay is resident):
 *   talk-event manager init    0x08abe9f0   EX pickup poster 0x08a3abc4
 */
#include "adapter.h"
#include "osk_echo.h"
#include <stdarg.h>
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace oga {
namespace dissidia012 {

static const Host* g_host = nullptr;

static uint32_t u32(uint32_t a) { return g_host ? g_host->read32(g_host->ctx, a) : 0; }

// Instruction words 1 and 2 of three resident EBOOT functions, read from the
// decrypted 012 EBOOT. All three must match: a different build, or a title that
// is not 012, fails closed and the registry falls through.
struct Fp { uint32_t addr, w1, w2; };
// Words 1 and 2, NOT word 0: PPSSPP overwrites a compiled function's first word with its
// own 0x68-prefixed marker, so word 0 changes at runtime (measured live on the pad read).
static const Fp kFingerprint[3] = {
    { 0x08871e24u, 1007028381u, 3301742380u },   // pad read
    { 0x088a9de8u, 2946826240u, 16797733u },   // event poster
    { 0x088d75f0u, 2947547136u, 2947612676u },   // menu selection validator
};

static bool BuildOk(void)
{
    for (const Fp& f : kFingerprint)
        if (u32(f.addr + 4) != f.w1 || u32(f.addr + 8) != f.w2) return false;
    return true;
}

static bool Attach(const Host* host)
{
    g_host = host;
    if (!BuildOk()) {
        if (host && host->log) host->log(host->ctx, "dissidia012: build fingerprint mismatch");
        g_host = nullptr;
        return false;
    }
    if (host && host->log) host->log(host->ctx, "dissidia012: attached (ULUS10566, static map only)");
    return true;
}

// ---- Title menu (RUNTIME-CONFIRMED headless, two boots, USA CSO) ----
// New Game / Load Game / Extras. Cursor u32 0..2 at 0x096AE20C: stepped Down x3 read
// 0,1,2,0 and Up read 2; Cross on 2 opened the Extras screen (screenshot). The neighbours
// below fingerprint the struct so a stale heap word is never spoken. Heap address, so a
// mismatch fails closed. Addendum 97: the words at -4 and +4 are not fixed (0x00010101 and
// 0x403F on a fresh boot, 0x711A0001 and 0xF8DED263 on the title the pause menu's Quicksave
// returns to), so the fingerprint is the low byte 1 at -4, -1 at +8, the 0 at -8, and the
// title's two files at +0xC and +0x14 with their sizes beside them, alike on both.
static const uint32_t TITLE_CURSOR = 0x096AE20Cu;
static const char* kTitleEntries[3] = { "New Game", "Load Game", "Extras" };

// The title's struct is also up behind its Load Game dialog, where word +8 is no longer
// 0xFFFFFFFF (it read 0x1E on the dialog, 2026-12-26), so the dialog's owner is checked by the
// two file pointers and sizes instead.
static bool TitleStructUp(void)
{
    if (!g_host) return false;
    if ((u32(TITLE_CURSOR - 4) & 0xFFu) != 1u || u32(TITLE_CURSOR - 8) != 0u) return false;
    return u32(TITLE_CURSOR + 0xC) == 0x096EDCC0u && u32(TITLE_CURSOR + 0x10) == 0xBE43u
        && u32(TITLE_CURSOR + 0x14) == 0x096F9B80u && u32(TITLE_CURSOR + 0x18) == 0x5482u;
}
static int TitleIndex(void)
{
    if (!g_host) return -1;
    if ((u32(TITLE_CURSOR - 4) & 0xFFu) != 1u || u32(TITLE_CURSOR - 8) != 0u) return -1;
    if (u32(TITLE_CURSOR + 8) != 0xFFFFFFFFu) return -1;
    if (u32(TITLE_CURSOR + 0xC) != 0x096EDCC0u || u32(TITLE_CURSOR + 0x10) != 0xBE43u) return -1;
    if (u32(TITLE_CURSOR + 0x14) != 0x096F9B80u || u32(TITLE_CURSOR + 0x18) != 0x5482u) return -1;
    uint32_t i = u32(TITLE_CURSOR);
    return i <= 2 ? (int) i : -1;
}

// ---- Data Config (New Game > first screen), RUNTIME-CONFIRMED headless on two boots ----
// "Create New Data" / "Transfer save data". Cursor u32 0..1 at 0x096AEA70; Down, Down, Up
// read 1, 0, 1. Fingerprint: word -4 == 8 and word +8 == 1 (the max index). Heap address,
// fails closed on mismatch. Names are the on-screen labels (screenshot-verified).
static const uint32_t CFG_CURSOR = 0x096AEA70u;
static const uint32_t SETUP_ID = 0x096AEC1Cu;
static const char* kCfgEntries[2] = { "Create New Data", "Transfer save data" };
// Screen ids measured on a fresh boot (2026-12-01): Data Config reads 2, the Player Name Entry
// keyboard reads 8. The Data Config cursor words (tag 8, cursor 0, max 1) stay set on the
// keyboard, so without the id check Where Am I there said "Create New Data".
static const uint32_t SETUP_ID_NAME = 8u;
// The nickname step is two screens under id 8 (both measured on the disc 2026-12-01):
// first a message box, "Enter a nickname. Other players can see your nickname during
// wireless play. Avoid entering any sensitive information.", then, after Cross, the
// Player Name Entry keyboard. Their state words differ: on the message box the title
// pointer at 0x096AEC00 and the substate at 0x096AEC18 both read 0; on the keyboard the
// title pointer is set (0x096AEECC), the substate reads 4 and 0x096AEC0C points at the
// name being typed, UTF-16 (the default name "PPSSPP" here; Cross appended a character,
// Circle deletes). The keyboard is the PSP system one, which PPSSPP draws itself: its key
// cursor lives in the emulator, not in game RAM, so the reader follows it from the D-pad
// presses the host echoes (the shared OskEcho engine) and checks it against each letter typed.
// Answering No on "Proceed with these settings?" comes back to the message box with the
// title pointer still set and the confirm screen's tag 9 left at cursor-4 (measured on the
// disc 2026-12-01), so the substate alone tells the two screens apart.
static const uint32_t NAME_TITLE = 0x096AEC00u, NAME_BUF = 0x096AEC0Cu, NAME_SUB = 0x096AEC18u;
// The same request's input type (SceUtilityOskData.inputtype, 0x10 into the field that
// 0x096AEC00 sits 0x1C into). PPSSPP reads it to decide which keyboards L and R reach; the
// disc's is 0, so all five are.
static const uint32_t NAME_INPUTTYPE = 0x096AEBF4u;
static const char* const kNickMsg = "Enter a nickname. Other players can see your nickname during "
                                    "wireless play. Avoid entering any sensitive information.";
enum { NAME_NONE = 0, NAME_MSG = 1, NAME_KBD = 2 };
// Party Settings' Change Name brings up the same keyboard for a party's name (addendum 111):
// its request's one field, 0 when that keyboard is not up.
static uint32_t PtyRenameOsk(void);
// Friend Card Settings' Edit message brings it up for the card's message (addendum 112).
static uint32_t FcMsgOsk(void);
// The request's field for whichever of the game's own keyboards is up, 0 for none (the
// nickname keyboard is read from the setup's own words).
// Original Rules' Change Name brings it up for a rule's name (addendum 113).
static uint32_t OrRenameOsk(void);
static uint32_t GameOsk(void)
{
    uint32_t d = PtyRenameOsk();
    if (!d) d = FcMsgOsk();
    return d ? d : OrRenameOsk();
}
static int NameStep(void)
{
    if (GameOsk()) return NAME_KBD;
    if (!g_host || TitleIndex() >= 0 || u32(SETUP_ID) != SETUP_ID_NAME) return NAME_NONE;
    uint32_t tag = u32(CFG_CURSOR - 4);
    if (tag != 8u && tag != 9u) return NAME_NONE;
    uint32_t sub = u32(NAME_SUB), title = u32(NAME_TITLE);
    if (sub == 0) return NAME_MSG;
    uint32_t buf = u32(NAME_BUF);
    if (sub == 4 && title != 0 && buf >= 0x08800000u && buf < 0x0A000000u) return NAME_KBD;
    return NAME_NONE;
}

// The typed name as UTF-8; "" if none. Full-width forms fold to ASCII (the game's English
// Full-width mode); everything else is kept as typed, so the keyboard's own Latin symbols
// (the bottom row has the euro, yen, section and pound signs) read back as themselves.
// Appends one BMP code point as UTF-8, keeping room for the terminator. False when full.
static bool PutUtf8(char* out, size_t* n, size_t cap, uint32_t ch)
{
    char enc[3];
    size_t len;
    if (ch < 0x80) { enc[0] = (char) ch; len = 1; }
    else if (ch < 0x800) { enc[0] = (char) (0xC0 | (ch >> 6)); enc[1] = (char) (0x80 | (ch & 0x3F)); len = 2; }
    else { enc[0] = (char) (0xE0 | (ch >> 12)); enc[1] = (char) (0x80 | ((ch >> 6) & 0x3F)); enc[2] = (char) (0x80 | (ch & 0x3F)); len = 3; }
    if (*n + len + 1 > cap) return false;
    memcpy(out + *n, enc, len);
    *n += len;
    return true;
}

// 80 UTF-16 units (a friend card's message takes 78), at most 3 UTF-8 bytes each.
static const uint32_t NAME_UNITS = 16u, KBD_UNITS_MAX = 80u;
static const size_t NAME_TEXT_MAX = KBD_UNITS_MAX * 3 + 1;
// False when the text runs past `units` UTF-16 units with no end (the text kept is the first
// `units`); names take 16.
static bool NameTextAt(uint32_t buf, char* out, size_t cap, uint32_t units = NAME_UNITS)
{
    size_t n = 0;
    out[0] = 0;
    for (uint32_t i = 0; i <= units; i++) {
        uint32_t ch = g_host->read16(g_host->ctx, buf + 2u * i);
        if (ch == 0) { out[n] = 0; return true; }
        if (i == units) break;
        if (ch >= 0xFF01 && ch <= 0xFF5E) ch = ch - 0xFF01 + 0x21;
        else if (ch == 0x3000) ch = ' ';
        else if (ch < 0x20 || ch == 0x7F || (ch >= 0xD800 && ch <= 0xDFFF)) ch = '?';  // control or lone surrogate
        if (!PutUtf8(out, &n, cap, ch)) break;
    }
    out[n] = 0;
    return false;
}
// The keyboard's text: the party's name under Change Name, the card's message under Edit
// message, otherwise the nickname. A request's text runs to its own length (+0x24), when it
// gives one up to 80 units.
static void NameText(char* out, size_t cap)
{
    uint32_t d = GameOsk();
    if (!d) { NameTextAt(u32(NAME_BUF), out, cap); return; }
    uint32_t len = u32(d + 0x24u);
    NameTextAt(u32(d + 0x28u), out, cap, len >= 1 && len <= KBD_UNITS_MAX ? len : NAME_UNITS);
}
static uint32_t KbdInputType(void) { uint32_t d = GameOsk(); return d ? u32(d + 0x10u) : u32(NAME_INPUTTYPE); }

static int ConfigIndex(void)
{
    if (!g_host || TitleIndex() >= 0) return -1;
    if (u32(CFG_CURSOR - 4) != 8u || u32(CFG_CURSOR + 8) != 1u) return -1;
    // Odd ids are hand-offs between screens (id 9 for two frames between the keyboard and
    // Play Plan, measured 2026-12-01; the lingering cursor words read "Create New Data" there).
    { uint32_t id = u32(SETUP_ID); if (id == SETUP_ID_NAME || (id & 1u) || (id >= 10 && id <= 18)) return -1; }
    uint32_t i = u32(CFG_CURSOR);
    return i <= 1 ? (int) i : -1;
}

static void SayGrouped(const char* s, const char* group, oga::Priority pri)
{
    if (g_host->announce_q)
        oga::announce(g_host->announce_q, oga::Announcement{s, pri, group, nullptr, 0, 0, -1}, g_host->now_ms);
    else if (g_host->speak)
        g_host->speak(g_host->ctx, s, pri == oga::Priority::High);
}

static void SayLine(const char* s, oga::Priority pri) { SayGrouped(s, "menu", pri); }
static void SayBoard(const char* s, oga::Priority pri) { SayGrouped(s, "board", pri); }

// A screen's question rides on its arrival line in the shared "menu" group. A cursor move
// before that line leaves the queue would replace it with the row alone and the question
// would never be heard, so until the queue is empty again row lines keep the question.
// (announce_pending_count counts only lines not yet handed to speech.)
static bool g_promptQueued = false;
static bool KeepPrompt(void)
{
    if (g_promptQueued && g_host->announce_q && oga::announce_pending_count(g_host->announce_q) > 0) return true;
    g_promptQueued = false;
    return false;
}

// ---- Setup screens after the nickname (RUNTIME-CONFIRMED headless, one boot, labels by screenshot) ----
// All share the cursor at 0x096AEA70 (max index at +8). Screen id u32 at 0x096AEC1C:
// 10 Play Plan (max 2), 12 Bonus Day (6), 14 Battle Mode (1), 16 Story Mode (2), 18 confirm (1).
// Cursor sequences measured: Plan 0,1,2,1,0; Bonus 0,1,2,1,0; Battle 0,1,0,1,0; Story 0,1,2,1,0.
// Confirm screen (id 18): same cursor, driven by Left/Right.
// The tag word at cursor-4 is 8 on screens 10..16 but 9 on the confirm screen (re-measured
// on the disc 2026-12-01: tag 9, cursor 1 then 0 then 1 across Left/Right, max 1, id 18,
// screenshot "Proceed with these settings?" YES / NO). Requiring 8 there kept it silent.
// prompt: the screen's question, spoken before the row on arrival and on Where Am I.
struct SetupScreen { uint32_t id, tag, maxIdx; int n; const char* rows[7]; const char* prompt; };
static const char* const kPlanRows[5] = { "Casual", "Average", "Hardcore", "Grind-lover", "Treasure Hunter" };
static const SetupScreen kSetup[6] = {
    // Questions read from the setup module's own string table (UTF-16, 2026-12-01).
    // Play Plan has five values on the Data Config save (max 4, measured live 2027-01-01:
    // cursor 3 read "Grind-lover" on the disc); the 3-row form stays for the shorter boot list.
    { 10, 8, 2, 3, { "Casual", "Average", "Hardcore" }, "What sort of gamer are you?" },
    { 10, 8, 4, 5, { "Casual", "Average", "Hardcore", "Grind-lover", "Treasure Hunter" }, "What sort of gamer are you?" },
    { 12, 8, 6, 7, { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" }, "Which day of the week do you play the most?" },
    { 14, 8, 1, 2, { "Action-style", "RPG Mode" }, "Which battle style will you use?" },
    { 16, 8, 2, 3, { "Standard", "Strong", "Moderate" }, "Select difficulty of opponents in Story Mode." },
    // Confirm "Proceed with these settings?": moves with Left/Right (Up/Down do nothing). 0 YES, 1 NO.
    { 18, 9, 1, 2, { "Yes", "No" }, "Proceed with these settings?" },
};

static const SetupScreen* SetupNow(int* idx)
{
    if (!g_host || TitleIndex() >= 0) return nullptr;
    uint32_t tag = u32(CFG_CURSOR - 4);
    uint32_t id = u32(SETUP_ID);
    for (const SetupScreen& sc : kSetup) {
        if (sc.id != id || sc.tag != tag || u32(CFG_CURSOR + 8) != sc.maxIdx) continue;
        uint32_t i = u32(CFG_CURSOR);
        if (i >= (uint32_t) sc.n) return nullptr;
        *idx = (int) i;
        return &sc;
    }
    return nullptr;
}

static void SaySetup(const SetupScreen* sc, int idx, bool withPrompt, oga::Priority pri)
{
    if (withPrompt && sc->prompt) {
        char line[96];
        snprintf(line, sizeof line, "%s %s", sc->prompt, sc->rows[idx]);
        SayLine(line, pri);
    } else {
        SayLine(sc->rows[idx], pri);
    }
}

// ---- After "Proceed with these settings? Yes" (measured on the disc 2026-12-01, two fresh boots) ----
// Screen id 25, Subtitle Language: one row whose value Left/Right step through, wrapping.
// The value is a byte at 0x0976564D in a settings block that opens with the code address
// 0x08ABF468 at 0x09765630 (same address on both boots, nickname lengths 6 and 7). Right from
// English read 1, 2, 3, 4, 0 (screenshots: French, German, Italian, Spanish, English); Left
// from English read 4. The intro movie's subtitles followed the pick (Spanish shown).
// Without the block's code word the value is not read; the heading still is.
static const uint32_t SETUP_ID_LANG = 25u, LANG_BLOCK = 0x09765630u, LANG_BYTE = 0x0976564Du;
static const char* kLangs[5] = { "English", "French", "German", "Italian", "Spanish" };
static int LangIndex(void)    // -2 not this screen, -1 value unknown, 0..4
{
    if (!g_host || TitleIndex() >= 0 || u32(SETUP_ID) != SETUP_ID_LANG) return -2;
    if (u32(LANG_BLOCK) != 0x08ABF468u) return -1;
    uint8_t v = g_host->read8(g_host->ctx, LANG_BYTE);
    return v <= 4 ? (int) v : -1;
}
static void SayLang(int li, oga::Priority pri)
{
    char line[96];
    if (li >= 0) snprintf(line, sizeof line, "Subtitle Language, %s. Set language for subtitles.", kLangs[li]);
    else snprintf(line, sizeof line, "Subtitle Language. Set language for subtitles.");
    SayLine(line, pri);
}

// Screen id 26, the Prologus transfer question (screenshot): its own cursor at 0x096AEA44,
// tag 9 at -4, max 1 at +8; 0 YES, 1 NO, opens on NO, Left/Right move it. No on it led to
// the system save dialog (id 28), which is not the game's own screen and is not read.
static const uint32_t SETUP_ID_XFER = 26u, XFER_CURSOR = 0x096AEA44u;
static const char* const kXferMsg = "DISSIDIA Duodecim Prologus FINAL FANTASY save data can also be "
                                    "transferred. Transfer this data as well?";
static int XferIndex(void)
{
    if (!g_host || TitleIndex() >= 0 || u32(SETUP_ID) != SETUP_ID_XFER) return -1;
    if (u32(XFER_CURSOR - 4) != 9u || u32(XFER_CURSOR + 8) != 1u) return -1;
    uint32_t i = u32(XFER_CURSOR);
    return i <= 1 ? (int) i : -1;
}
static void SayXfer(int xi, bool withPrompt, oga::Priority pri)
{
    const char* row = xi == 0 ? "Yes" : "No";
    if (!withPrompt) { SayLine(row, pri); return; }
    char line[160];
    snprintf(line, sizeof line, "%s %s", kXferMsg, row);
    SayLine(line, pri);
}

// ---- Data Config's editor (start menu > Data Config; addendum 110) ----
// The same setup object as the first boot's screens: screen id 6 at 0x096AEC1C, the cursor at
// 0x096AEA70 (tag 8 at -4, max 7 at +8), rows Player Name, Play Plan, Bonus Day, Battle Mode,
// Story Mode, Party, Friend Card, Original Rules (screenshots; Down read 0 to 6, Up back). The
// substate at 0x096AEC18 reads 0 on the list, 2 under the Yes/No box that Play Plan and Bonus
// Day put up before a change (0xA for 9 frames while it opens, 6 for 12 while it shuts), 0x80
// under its "changed." line, then 0x40, and 0x20 on the way back to the list.
// The values the list shows (measured on the disc 2026-12-12, each changed and read back): the
// name, UTF-16 at 0x096AECEA; Bonus Day at 0x096AEC34 (Sun 0 to Sat 6: Mon read 1, Tue 2); Play
// Plan at 0x096AEC3C (Casual 0, Average 1); Battle Mode at 0x096AEC40 (Action-style 0, RPG
// Mode 1); Story Mode at 0x096AEC44 (Standard 0, Strong 1, Moderate 2).
static const uint32_t DCFG_ID = 6u, DCFG_MAX = 7u;
static const uint32_t DCFG_BONUS = 0x096AEC34u, DCFG_PLAN = 0x096AEC3Cu, DCFG_STYLE = 0x096AEC40u, DCFG_STORY = 0x096AEC44u;
static const uint32_t DCFG_NAME = 0x096AECEAu;
static const uint32_t DCFG_SUB_BOX = 2u, DCFG_SUB_SHUT = 6u, DCFG_SUB_DONE = 0x80u;
static const char* const kDcfgRows[8] = { "Player Name", "Play Plan", "Bonus Day", "Battle Mode", "Story Mode",
                                          "Party", "Friend Card", "Original Rules" };
static const char* const kDcfgPrompt = "Data Config. Select a category to edit.";
// The list's row, or -1 off it. On the main menu these words are its submenu's (addendum 95),
// and the substate there holds 8, so the two never match together.
static int DcfgIndex(void)
{
    if (!g_host || TitleIndex() >= 0) return -1;
    if (u32(SETUP_ID) != DCFG_ID || u32(NAME_SUB) != 0u) return -1;
    if (u32(CFG_CURSOR - 4) != 8u || u32(CFG_CURSOR + 8) != DCFG_MAX) return -1;
    uint32_t i = u32(CFG_CURSOR);
    return i <= DCFG_MAX ? (int) i : -1;
}
static const char* DcfgPick(uint32_t ad, const char* const* names, uint32_t n)
{
    uint32_t v = u32(ad);
    return v < n ? names[v] : nullptr;
}
// "Play Plan: Casual"; the label alone when the value can't be read.
static void DcfgRow(int i, char* out, size_t cap)
{
    char name[NAME_TEXT_MAX];
    const char* v = nullptr;
    switch (i) {
    case 0: if (NameTextAt(DCFG_NAME, name, sizeof name) && name[0]) v = name; break;
    case 1: v = DcfgPick(DCFG_PLAN, kPlanRows, 5); break;
    case 2: { uint32_t d = u32(DCFG_BONUS); if (d < 7) v = kSetup[2].rows[(d + 6) % 7]; break; }   // rows run Mon to Sun
    case 3: v = DcfgPick(DCFG_STYLE, kSetup[3].rows, 2); break;
    case 4: v = DcfgPick(DCFG_STORY, kSetup[4].rows, 3); break;
    default: break;
    }
    if (v) snprintf(out, cap, "%s: %s", kDcfgRows[i], v);
    else snprintf(out, cap, "%s", kDcfgRows[i]);
}
static void SayDcfg(int i, bool withPrompt, bool count, oga::Priority pri)
{
    char row[NAME_TEXT_MAX + 32], line[NAME_TEXT_MAX + 112], of[24] = "";
    DcfgRow(i, row, sizeof row);
    if (count) snprintf(of, sizeof of, ", %d of 8", i + 1);
    snprintf(line, sizeof line, "%s%s%s%s.", withPrompt ? kDcfgPrompt : "", withPrompt ? " " : "", row, of);
    SayLine(line, pri);
}
// Play Plan's and Bonus Day's Yes/No box over their screen (ids 10 and 12): the box's own
// cursor at 0x096AEA44 (tag 9 at -4, max 1 at +8), 0 Yes, 1 No; it opens on No and Left and
// Right move it (measured on the disc). The text is the setup module's own (its table at
// 0x096AF0EE). -1 when no box is up.
static const uint32_t DCFG_BOX = 0x096AEA44u;
static int DcfgBox(void)
{
    if (!g_host || TitleIndex() >= 0 || u32(NAME_SUB) != DCFG_SUB_BOX) return -1;
    uint32_t id = u32(SETUP_ID);
    if (id != 10u && id != 12u) return -1;
    if (u32(DCFG_BOX - 4) != 9u || u32(DCFG_BOX + 8) != 1u) return -1;
    uint32_t c = u32(DCFG_BOX);
    return c <= 1 ? (int) c : -1;
}
static const char* DcfgBoxText(void)
{
    return u32(SETUP_ID) == 10u ? "This will change your play plan. Proceed?" : "This will change your Bonus Day. Proceed?";
}
// The line after Yes, up until Cross: "Play plan changed." / "Bonus Day changed."; null otherwise.
static const char* DcfgDone(void)
{
    if (!g_host || TitleIndex() >= 0 || u32(NAME_SUB) != DCFG_SUB_DONE) return nullptr;
    uint32_t id = u32(SETUP_ID);
    if (u32(CFG_CURSOR - 4) != 8u) return nullptr;
    if (id == 10u && u32(CFG_CURSOR + 8) == 2u) return "Play plan changed.";
    if (id == 12u && u32(CFG_CURSOR + 8) == 6u) return "Bonus Day changed.";
    return nullptr;
}
static bool SayDcfgBox(bool whole, oga::Priority pri)
{
    int b = DcfgBox();
    if (b >= 0) {
        char line[96];
        snprintf(line, sizeof line, "%s%s%s", whole ? DcfgBoxText() : "", whole ? " " : "", b == 0 ? "Yes" : "No");
        SayLine(line, pri);
        return true;
    }
    const char* d = DcfgDone();
    if (d) { SayLine(d, pri); return true; }
    return false;
}

// ---- Main menu (RUNTIME-CONFIRMED headless from a savestate, ONE boot; labels by screenshot) ----
// Cursor u32 0..6 at 0x096AEBEC, mirrored at 0x096AEC14; tag word 8 at 0x096AEBE8. Seven rows, PP Catalog
// (greyed out on screen) still takes a cursor step: Down x7 read 0..6 then 0, Up read 6.
// Silent unless the setup screen id is 0 and the mirror agrees.
// Talk events: the moogle's tutorial dialogue after setup (talkevent/UP_FIRST, measured on the
// disc 2026-12-02). The event runner sits at TALK_VM while a talk event plays and is zeroed
// when it ends. Its script holds up to 30 tracks; a track is a u16 command count and then
// 0x20-byte commands, and the runner keeps each track's command index. Command 0xCD shows
// message box N (word 2); 0x46 starts a menu row, 0x47 puts message N on it, 0x48 shows the
// menu. Messages are UTF-16 lines in the event's table: a u16 header, then one u16 word
// offset per line (0 = no line), each line a u16 byte length and then its text.
// The box has no text in RAM once drawn (it is rendered to a texture), so the line is read
// from the script: each new box swaps the runner's box handle, and the 0xCD just run is a
// few commands behind the track's index.
// Addendum 74: on the field (the story's walking areas) the same kind of runner plays the
// characters' dialogue, but it is a heap object that the field controller points to at +0x744
// (0x09B18E50 after Story Mode's first scene); TalkLive picks whichever runner is playing and
// the addresses below follow it.
static const uint32_t TALK_VM = 0x08B851A0u;                  // the menus' and story scenes' runner
static const uint32_t FIELD_TALK = 0x744u;                    // field controller + this -> field runner
static const uint32_t BOARD_OF_CTRL = 0x84u, BOARD_TALK = 0x70u; // controller -> board -> board runner
static uint32_t g_talkVm = TALK_VM;
// The runner's layout: +0x08 the script file, +0x14 the track states (+ i * 0x2C; +0x10 the s16
// command index), +0x5BC its context, whose first word points back at the runner; in the
// context, +0x390 -> { count, table } of messages, +0x5FC two box handles, +0x684 which handle
// is current, +0x6E8 menu row k's state at + k * 0x44: [parts, row, shown, highlighted].
static const uint32_t TALK_TRACKS = 0x408u;                   // script + this: 30 track pointers
static uint32_t TalkAt(uint32_t off) { return g_talkVm + off; }
static uint32_t TalkCtxAt(uint32_t off) { return g_talkVm + 0x5BCu + off; }
static const int TALK_TRACK_COUNT = 30, TALK_BACK = 8, TALK_MENU_ROWS = 4;
static const size_t TALK_TEXT_MAX = 512;

static bool RamPtr(uint32_t a) { return a >= 0x08800000u && a < 0x0A000000u; }

static bool TalkRunner(uint32_t vm)
{
    return RamPtr(vm) && !(vm & 3u) && u32(vm + 0x5BCu) == vm && RamPtr(u32(vm + 0x08u));
}
static const uint32_t TALK_FIELD_HOLDER = 0x089D83D8u;        // FIELD_CTRL_HOLDER, the field controller
static bool TalkLive(void)
{
    if (!g_host) return false;
    if (TalkRunner(TALK_VM)) { g_talkVm = TALK_VM; return true; }
    uint32_t ctrl = u32(TALK_FIELD_HOLDER);
    uint32_t vm = RamPtr(ctrl) ? u32(ctrl + FIELD_TALK) : 0;
    if (vm != TALK_VM && TalkRunner(vm)) { g_talkVm = vm; return true; }
    // On a gateway board the controller points at the board at +0x84 and the board at its
    // own runner at +0x70 (addendum 84); on the field that word is not a runner.
    uint32_t board = RamPtr(ctrl) ? u32(ctrl + BOARD_OF_CTRL) : 0;
    vm = RamPtr(board) && !(board & 3u) ? u32(board + BOARD_TALK) : 0;
    if (vm != TALK_VM && TalkRunner(vm)) { g_talkVm = vm; return true; }
    // A board entered from the chapter shell (state 21, the Epilogue's among them) has
    // ctrl+0x84 zero while the board object sits at the fixed words inside 0x095CD080 (the
    // board reader's own cells): its runner at +0x70 is live there. Measured 2026-12-26.
    if (RamPtr(ctrl) && u32(ctrl + 0x68u) == 21u) {
        vm = u32(0x095CD080u + BOARD_TALK);
        if (vm != TALK_VM && TalkRunner(vm)) { g_talkVm = vm; return true; }
    }
    return false;
}

static uint32_t TalkCommand(int track, int i)   // address of command i, 0 if none
{
    uint32_t t = u32(u32(TalkAt(0x08u)) + TALK_TRACKS + 4u * (uint32_t) track);
    if (!RamPtr(t) || i < 0 || i >= (int) g_host->read16(g_host->ctx, t)) return 0;
    return t + 4u + 0x20u * (uint32_t) i;
}

// The newest command with this opcode at most TALK_BACK behind any track's index; 0 if none.
static uint32_t TalkRecent(uint32_t op, int back)
{
    uint32_t best = 0;
    int bestDist = back + 1;
    for (int k = 0; k < TALK_TRACK_COUNT; k++) {
        int idx = (int16_t) g_host->read16(g_host->ctx, TalkAt(0x14u) + 0x2Cu * (uint32_t) k + 0x10u);
        for (int d = 1; d <= back && d < bestDist; d++) {
            uint32_t c = TalkCommand(k, idx - d);
            if (!c) break;
            if (u32(c) == op) { best = c; bestDist = d; break; }
        }
    }
    return best;
}

// Button icons inside a line: 0x1E then an icon code. Read from the action-style hint
// "Use [icon] to steal bravery, then use [icon] to deal damage": Circle is the Bravery
// attack and Square the HP attack on the default controls.
static const char* TalkIcon(uint32_t code)
{
    switch (code) {
    case 0x2F01u: return "Circle";
    case 0x3001u: return "Square";
    case 0x1201u: return "analog stick";          // addendum 74, the field's first tips
    case 0x2C01u: return "L";                     // addendum 77, the ability descriptions
    case 0x2D01u: return "R";
    case 0x2E01u: return "Triangle";
    case 0x3101u: return "Cross";
    case 0x8001u: return "Cross";                 // addendum 104, the confirm and cancel buttons
    case 0x8101u: return "Circle";                // ("Cross: One slot random")
    case 0x2401u: return "Select";                // SELECT is drawn in two halves,
    case 0x2501u: return "";                      // the second adds nothing
    case 0x2801u: return "Up";                    // addendum 107, the Options help lines: the
    case 0x2901u: return "Down";                  // directional pad with one arm lit (Camera:
    case 0x2A01u: return "Left";                  // Vertical Control's Normal shows Up then Down,
    case 0x2B01u: return "Right";                 // Inverse Down then Up)
    case 0x0D01u: return "star rank";             // addendum 126, the accessories' ranks: a plain
    case 0x0E01u: return "A rank";                // star (one at a time), then A, B and C (up to
    case 0x0F01u: return "B rank";                // two, three, any number)
    case 0x1001u: return "C rank";
    case 0x0101u: case 0x0301u: case 0x0401u:     // the booster accessories' kinds (LV, HP, BRV,
    case 0x0501u: case 0x0601u: case 0x0701u:     // EX, ...), each drawn beside its own words
    case 0x0801u: case 0x0901u: case 0x0A01u: case 0x0B01u: return "";
    case 0x0201u: return "face buttons";          // addendum 127: the four face buttons drawn as
                                                  // one diamond, unmarked ("Press Cross and ...")
    case 0x1601u: case 0x1701u: case 0x1801u:     // the item kinds' pictures (sword, hand, helmet,
    case 0x1901u:                                 // armour), each before "(weapon)" and the rest
    case 0x1F01u:                                 // a Summonstone, before the word "Summonstone"
    case 0x2201u: return "";                      // the combination mark before "Glorious Gold (1/3)"
    default: return "button";
    }
}

static bool TalkText(int msg, char* out, size_t cap)
{
    out[0] = 0;
    uint32_t h = u32(TalkCtxAt(0x390u));
    if (!RamPtr(h) || msg < 0) return false;
    uint32_t tbl = u32(h + 4u);
    if (!RamPtr(tbl) || msg + 1 >= (int) g_host->read16(g_host->ctx, tbl)) return false;
    uint32_t off = g_host->read16(g_host->ctx, tbl + 2u + 2u * (uint32_t) msg);
    if (!off) return false;
    uint32_t a = tbl + 2u * off;
    uint32_t units = g_host->read16(g_host->ctx, a) / 2u;
    size_t n = 0;
    for (uint32_t i = 0; i < units; i++) {
        uint32_t ch = g_host->read16(g_host->ctx, a + 2u + 2u * i);
        if (ch == 0) break;
        if (ch == 0x10) { i += 2; continue; }   // colour on: two units of colour follow (addendum 82)
        if (ch == 0x11) { i += 1; continue; }   // a style switch and its letter, as in MsgLine
        if (ch == 0x1E && i + 1 < units) {
            const char* name = TalkIcon(g_host->read16(g_host->ctx, a + 4u + 2u * i));
            i++;
            if (!*name) continue;
            if (n && out[n - 1] != ' ' && !PutUtf8(out, &n, cap, ' ')) break;
            for (const char* p = name; *p; p++) if (!PutUtf8(out, &n, cap, (uint8_t) *p)) break;
            continue;
        }
        if (ch == '\n') ch = ' ';
        else if (ch >= 0xFF01 && ch <= 0xFF5E) ch = ch - 0xFF01 + 0x21;
        else if (ch == 0x3000) ch = ' ';
        else if (ch < 0x20 || ch == 0x7F || (ch >= 0xD800 && ch <= 0xDFFF)) continue;
        if (ch == ' ' && (n == 0 || out[n - 1] == ' ')) continue;
        if (!PutUtf8(out, &n, cap, ch)) break;
    }
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
    return n > 0;
}

// The message box: a key that changes with each new box, 0 when there is none.
static uint32_t TalkBoxKey(void)
{
    uint32_t slot = u32(TalkCtxAt(0x684u));
    if (slot > 1) return 0;
    uint32_t box = u32(TalkCtxAt(0x5FCu) + 4u * slot);
    return box ? box ^ (slot << 31) : 0;
}

// The line in the box: the message number of the 0xCD just run, -1 if none is in reach.
// An 0xCD whose message is -1 shows a line the runner picked itself (talking to a companion
// on the field, addendum 82): its number is the s16 at the runner's +0x16C0 while that box
// is up, and -1 otherwise.
static const uint32_t TALK_PICKED = 0x16C0u;
static int TalkBoxMessage(void)
{
    uint32_t c = TalkRecent(0xCDu, TALK_BACK);
    if (!c) return -1;
    int m = (int32_t) u32(c + 8u);
    return m >= 0 ? m : (int16_t) g_host->read16(g_host->ctx, TalkAt(TALK_PICKED));
}

// The menu: its rows' message numbers (the first 0x46 group before the 0x48) and the
// highlighted row. Returns the row count, 0 when no menu is up.
static int TalkMenu(int* msgs, int cap, int* hi)
{
    uint32_t show = TalkRecent(0x48u, 2);
    if (!show) return 0;
    uint32_t c = show;
    int back = 0;
    while (back < 32 && (u32(c - 0x20u) == 0x46u || u32(c - 0x20u) == 0x47u)) { c -= 0x20u; back++; }
    if (u32(c) != 0x46u) return 0;
    int rows = 0;
    for (c += 0x20u; c < show && u32(c) == 0x47u && rows < cap; c += 0x20u) {
        int m = (int32_t) u32(c + 8u);
        if (m >= 0) msgs[rows++] = m;
    }
    *hi = -1;
    for (int k = 0; k < rows && k < TALK_MENU_ROWS; k++) {
        uint32_t st = u32(TalkCtxAt(0x6E8u) + 0x44u * (uint32_t) k);
        if ((st & 0xFFu) && ((st >> 8) & 0xFFu) == (uint32_t) k && (st >> 24) == 1u) { *hi = k; break; }
    }
    return *hi >= 0 ? rows : 0;
}

// Narration (addendum 73): a story chapter opens with full-screen narration over the scenery
// ("The divine conflict between harmony and discord..."). The same runner shows it with
// command 0xD6 (word 2: the message) and takes it down with 0xD7, with only a wait between, so
// on each track the newer of the two within TALK_BACK says whether a narration line is up.
// A chapter's captions over the world map ("While retreating after parting ways with
// Lightning, Vaan strays from his friends.") are 0xD9 and 0xDA the same way, with a wait for
// a press between (addendum 146).
// Returns the message, -1 if none; *cmd gets the 0xD6 command (the latch).
static int TalkNarration(uint32_t* cmd)
{
    *cmd = 0;
    int bestDist = TALK_BACK + 1, msg = -1;
    for (int k = 0; k < TALK_TRACK_COUNT; k++) {
        int idx = (int16_t) g_host->read16(g_host->ctx, TalkAt(0x14u) + 0x2Cu * (uint32_t) k + 0x10u);
        for (int d = 1; d <= TALK_BACK && d < bestDist; d++) {
            uint32_t c = TalkCommand(k, idx - d);
            if (!c) break;
            uint32_t op = u32(c);
            if (op == 0xD7u || op == 0xDAu) break;        // taken down on this track
            if (op == 0xD6u || op == 0xD9u) { bestDist = d; *cmd = c; msg = (int32_t) u32(c + 8u); break; }
        }
    }
    return msg;
}
static uint32_t g_lastNarration = 0;
static void SayTalk(const char* s, oga::Priority pri);
static bool SayNarration(oga::Priority pri)
{
    uint32_t c;
    int msg = TalkNarration(&c);
    char text[TALK_TEXT_MAX];
    if (msg < 0 || !TalkText(msg, text, sizeof text)) return false;
    SayTalk(text, pri);
    return true;
}

static uint32_t g_lastTalkBox = 0;
static int g_lastTalkRow = -1;
static uint32_t g_lastTalkMenu = 0;

// Dialogue lines share one "talk" group and never expire: a box or answer can wait behind a
// long line still speaking (a Normal line's default 1.5 s expiry dropped it, and the cached
// box or row then kept it from ever being retried). A newer box or answer replaces the one
// still waiting, so only what is on screen now gets read.
static void SayTalk(const char* s, oga::Priority pri)
{
    if (g_host->announce_q)
        oga::announce(g_host->announce_q, oga::Announcement{s, pri, "talk", nullptr, oga::kAnnounceOff, 0, -1}, g_host->now_ms);
    else if (g_host->speak)
        g_host->speak(g_host->ctx, s, pri == oga::Priority::High);
}

// The question box is still queued when its menu appears or the cursor moves: the answer line
// replaces it in the shared group, so it carries the question until the queue empties (the
// same rule as KeepPrompt for the setup screens).
static bool g_talkBoxQueued = false;
static char g_talkBoxText[TALK_TEXT_MAX];
static bool KeepTalkBox(void)
{
    if (g_talkBoxQueued && g_host->announce_q && oga::announce_pending_count(g_host->announce_q) > 0) return true;
    g_talkBoxQueued = false;
    return false;
}

static bool SayTalkMenuRow(oga::Priority pri)
{
    int msgs[TALK_MENU_ROWS], hi = -1;
    int rows = TalkMenu(msgs, TALK_MENU_ROWS, &hi);
    if (rows <= 0) return false;
    char text[TALK_TEXT_MAX];
    if (!TalkText(msgs[hi], text, sizeof text)) return false;
    if (KeepTalkBox()) {
        char both[TALK_TEXT_MAX * 2];
        snprintf(both, sizeof both, "%s %s", g_talkBoxText, text);
        SayTalk(both, pri);
    } else {
        SayTalk(text, pri);
    }
    return true;
}

static bool SayTalkBox(oga::Priority pri)
{
    if (!TalkBoxKey()) return false;
    char text[TALK_TEXT_MAX];
    if (!TalkText(TalkBoxMessage(), text, sizeof text)) return false;
    SayTalk(text, pri);
    if (pri == oga::Priority::Normal) { snprintf(g_talkBoxText, sizeof g_talkBoxText, "%s", text); g_talkBoxQueued = true; }
    return true;
}

// Runs every frame before the other readers; it owns no frames, so a fight or the board
// keeps its own speech while a talk event plays over it.
static bool TalkFrame(void)
{
    if (!TalkLive()) { g_lastTalkBox = 0; g_lastTalkRow = -1; g_lastTalkMenu = 0; g_talkBoxQueued = false; g_lastNarration = 0; return false; }
    uint32_t narr;
    TalkNarration(&narr);
    if (narr != g_lastNarration) {
        g_lastNarration = narr;
        if (narr) SayNarration(oga::Priority::Normal);
    }
    uint32_t key = TalkBoxKey();
    if (key != g_lastTalkBox) {
        g_lastTalkBox = key;
        if (key) SayTalkBox(oga::Priority::Normal);
    }
    int msgs[TALK_MENU_ROWS], hi = -1;
    int rows = TalkMenu(msgs, TALK_MENU_ROWS, &hi);
    uint32_t menu = rows > 0 ? TalkRecent(0x48u, 2) : 0;
    if (menu != g_lastTalkMenu || (rows > 0 && hi != g_lastTalkRow)) {
        g_lastTalkMenu = menu;
        g_lastTalkRow = rows > 0 ? hi : -1;
        if (rows > 0) SayTalkMenuRow(oga::Priority::Normal);
    }
    return true;
}

// The menu arena is the heap block *(0x08B84B28). Every menu object below was recorded as a
// fixed 0x096A..../0x096B.... address on headless runs whose arena base read 0x0968CA40; the
// live base is what the game actually uses, so resolve each address as base + offset when the
// arena word reads as a heap pointer. A session whose heap is laid out differently then still
// finds the start menu and Options (on device 2026-12-25 both were silent while the pointer-
// chained readers, story select and dialogue, spoke).
static const uint32_t MENU_ARENA_WORD = 0x08B84B28u, MENU_ARENA_FIXED = 0x0968CA40u;
static bool ArenaPtr(uint32_t a) { return a >= 0x08800000u && a < 0x0A000000u && !(a & 3u); }
// The menu is at the fixed addresses unless the arena word names a different base: but on
// some boots the arena word holds a heap pointer that is not the menu's (0x095CD080 on the
// loaded save, 2026-12-26, while the start menu sat at the fixed words), so the base is the
// one whose start-menu pak handle is a real "mess pak": fixed when that holds, else shifted.
static bool MenuPakOk(uint32_t base)
{
    uint32_t h = u32(base + (0x096AEA74u - MENU_ARENA_FIXED));
    if (!ArenaPtr(h)) return false;
    uint32_t p = u32(h);
    return ArenaPtr(p) && u32(p) == 0x7373656Du && u32(p + 4u) == 0x6B617020u;
}
static uint32_t MenuA(uint32_t a)
{
    uint32_t base = u32(MENU_ARENA_WORD);
    if (!ArenaPtr(base) || base == MENU_ARENA_FIXED) return a;
    uint32_t shifted = base + (a - MENU_ARENA_FIXED);
    bool f = MenuPakOk(MENU_ARENA_FIXED), sh = MenuPakOk(base);
    if (sh) return shifted;
    if (f) return a;
    return shifted;
}
static const uint32_t MAIN_CURSOR = 0x096AEBECu, MAIN_MIRROR = 0x096AEC14u;
// The start menu's submenus (addendum 95) keep their cursor in the setup id's word, 0x096AEC1C,
// with tag 8 at 0x096AEC18, the last row's index at 0x096AEC24 and a mirror at 0x096AEC44. The
// words stay set after Circle closes the submenu, so the main menu is still the main menu when
// the setup id holds that cursor (measured on the disc 2026-12-07: back from Communications Mode
// at its row 1 the main menu went silent before this).
static const uint32_t MSUB_TAG = 0x096AEC18u, MSUB_MAX = 0x096AEC24u, MSUB_MIRROR = 0x096AEC44u;
static const uint32_t MSUB_ROWS = 11u;
static bool SubWords(uint32_t cur)
{
    uint32_t mx = u32(MenuA(MSUB_MAX));
    return u32(MenuA(MSUB_TAG)) == 8u && u32(MenuA(MSUB_MIRROR)) == cur && mx < MSUB_ROWS && cur <= mx;
}
// A small nonzero setup id (6 Data Config, 8 name, 10/12/14/16/18 setup screens, 25 language,
// 26 Prologus, 28 system save) means a setup screen is up. Any other leftover word is not one.
static bool SetupIdUp(uint32_t id)
{
    switch (id) { case 6u: case 8u: case 10u: case 12u: case 14u: case 16u: case 18u: case 25u: case 26u: case 28u: return true; default: return false; }
}
static int MainIndex(void)
{
    if (!g_host || TitleIndex() >= 0) return -1;
    uint32_t sid = u32(MenuA(SETUP_ID));
    if (u32(MenuA(MAIN_CURSOR - 4)) != 8u || (sid != 0u && !SubWords(sid) && (SetupIdUp(sid) || u32(MenuA(MAIN_CURSOR + 8)) != 6u))) return -1;
    uint32_t i = u32(MenuA(MAIN_CURSOR));
    if (i > 6 || u32(MenuA(MAIN_MIRROR)) != i) return -1;
    return (int) i;
}
static int g_lastMain = -1, g_lastSub = -2, g_lastQuit = -1, g_mainWait = -1;
static const int MAIN_WAIT = 24;   // frames a main menu arrival waits for a submenu
static int g_lastLang = -2, g_lastXfer = -1;
static int g_langWait = -1;   // frames waited for the language value on arrival; -1 not waiting
static const int LANG_WAIT_FRAMES = 30;
// PP Catalog (row 3) is greyed out on a fresh save and the cursor still lands on it. The flag that
// enables it is not found; its slot's alpha tells (addendum 95, SayMain), and without the slot the
// row stays silent.
static bool MainShowing(int row) { return row != 3; }


// ---- Field (world map) reader: STATIC chain, runtime-verified on four snapshots ----
// 0x089D83D8 (fixed global) -> controller at a FIXED 0x08B83714 -> +0x6D0 = player character object.
// In cutscenes the controller still exists but +0x6D0 reads 0, so that is the refuse-to-speak test.
// Player position: floats at +0x30 (x), +0x34 (y), +0x38 (z). Current CELL: s32 at controller+0x38 / +0x40.
// FUN_08916fa0 in the game is exactly "return *(0x089d83d8 + 0x6d0)", which is why this is safe to trust.
static uint32_t g_frameNo = 0;
static const uint32_t FIELD_CTRL_HOLDER = 0x089D83D8u;
static const uint32_t CTRL_PLAYER = 0x6D0u, CTRL_CELL_X = 0x38u, CTRL_CELL_Y = 0x40u;
static const uint32_t PL_OFF_X = 0x30u, PL_OFF_Y = 0x34u, PL_OFF_Z = 0x38u;
// The player object carries the same (x, y, z, 1.0) row in several places. +0x30 is the
// render/animation copy, +0x80 the gameplay root the game's own gateway tester reads
// (FUN_08B43A3C, docs/research/dissidia-012-start.md), and +0x100 another joint copy.
// A session on the phone (2026-12-25) read +0x30 frozen at 58, 19 for 3.5 minutes while the
// character walked and the camera turned: the render copy had stopped updating. Read all
// three, prefer the one that changed most recently (+0x80 first on a tie), and when every
// copy stops moving while the stick is pushed in walk state, say the position is not
// updating instead of repeating a frozen number as fact.
static const uint32_t PL_ROWS[3] = { 0x80u, 0x30u, 0x100u };
static const uint32_t PL_ROW_W = 0xCu;
static const uint32_t POSE_STICK = 0x08C15BB0u, POSE_STICK_PUSH = 0x0Cu, POSE_WALK_STATE = 2u;
static const int POSE_STALL_FRAMES = 90;   // 1.5 s of pushing with no change
static float g_rowX[3], g_rowY[3], g_rowZ[3];
static uint32_t g_rowFrame[3];
static bool g_rowSeen[3];
struct FieldPoseState { uint32_t pl = 0; float x = 0, y = 0, z = 0, lastX = 0, lastZ = 0; int stall = 0, cx = 0, cy = 0; bool live = false, trusted = true; };
static FieldPoseState g_pose;
static uint32_t g_poseFrame = 0xFFFFFFFFu;

static uint32_t FieldPlayer(void)
{
    if (!g_host) return 0;
    uint32_t ctrl = u32(FIELD_CTRL_HOLDER);
    if (ctrl < 0x08800000u || ctrl >= 0x0A000000u) return 0;
    uint32_t pl = u32(ctrl + CTRL_PLAYER);
    if (pl < 0x08800000u || pl >= 0x0A000000u) return 0;
    return pl;
}

static float f32at(uint32_t a)
{
    uint32_t w = u32(a);
    float f;
    __builtin_memcpy(&f, &w, sizeof f);
    return f;
}

static bool FieldRow(uint32_t pl, uint32_t off, float* x, float* y, float* z, bool strict)
{
    float fx = f32at(pl + off), fy = f32at(pl + off + 4u), fz = f32at(pl + off + 8u);
    // Refuse garbage: NaN or absurd magnitudes mean we are not on the field.
    if (!(fx == fx && fy == fy && fz == fz)) return false;
    if (fx < -20000.0f || fx > 20000.0f || fz < -20000.0f || fz > 20000.0f) return false;
    if (strict) { float w = f32at(pl + off + PL_ROW_W); if (!(w > 0.5f && w < 1.5f)) return false; }
    *x = fx; *y = fy; *z = fz;
    return true;
}
static bool FieldPose(float* x, float* y, float* z, int* cx, int* cy)
{
    uint32_t pl = FieldPlayer();
    if (!pl) { g_pose.live = false; g_pose.pl = 0; g_pose.trusted = true; g_pose.stall = 0; return false; }
    bool ok[3]; float rx[3], ry[3], rz[3];
    for (int i = 0; i < 3; i++) ok[i] = FieldRow(pl, PL_ROWS[i], &rx[i], &ry[i], &rz[i], true);
    if (!ok[0] && !ok[1] && !ok[2]) ok[1] = FieldRow(pl, PL_ROWS[1], &rx[1], &ry[1], &rz[1], false);   // rows without the w word (older dumps)
    if (!ok[0] && !ok[1] && !ok[2]) { g_pose.live = false; return false; }
    if (g_pose.pl != pl) { g_pose = FieldPoseState{}; g_pose.pl = pl; for (int i = 0; i < 3; i++) g_rowSeen[i] = false; g_poseFrame = 0xFFFFFFFFu; }
    int pick = -1;
    for (int i = 0; i < 3; i++) {
        if (!ok[i]) continue;
        if (!g_rowSeen[i]) { g_rowSeen[i] = true; g_rowX[i] = rx[i]; g_rowY[i] = ry[i]; g_rowZ[i] = rz[i]; g_rowFrame[i] = g_frameNo; }
        else if (fabsf(rx[i] - g_rowX[i]) > 1e-3f || fabsf(ry[i] - g_rowY[i]) > 1e-3f || fabsf(rz[i] - g_rowZ[i]) > 1e-3f) {
            g_rowX[i] = rx[i]; g_rowY[i] = ry[i]; g_rowZ[i] = rz[i]; g_rowFrame[i] = g_frameNo;
        }
        if (pick < 0 || g_rowFrame[i] > g_rowFrame[pick]) pick = i;
    }
    float px = rx[pick], py = ry[pick], pz = rz[pick];
    if (g_poseFrame != g_frameNo) {
        g_poseFrame = g_frameNo;
        if (!g_pose.live) { g_pose.lastX = px; g_pose.lastZ = pz; g_pose.stall = 0; g_pose.trusted = true; }
        else if (fabsf(px - g_pose.lastX) > 1e-3f || fabsf(pz - g_pose.lastZ) > 1e-3f) { g_pose.lastX = px; g_pose.lastZ = pz; g_pose.stall = 0; g_pose.trusted = true; }
        else {
            float push = f32at(POSE_STICK + POSE_STICK_PUSH);
            uint32_t ctrl = u32(FIELD_CTRL_HOLDER);
            if (u32(ctrl + 0x68u) == POSE_WALK_STATE && push >= 0.1f && push <= 2.0f) { if (g_pose.stall < 1000000) g_pose.stall++; }
            else g_pose.stall = 0;
            if (g_pose.stall >= POSE_STALL_FRAMES) g_pose.trusted = false;
        }
    }
    g_pose.live = true;
    g_pose.x = px; g_pose.y = py; g_pose.z = pz;
    uint32_t ctrl = u32(FIELD_CTRL_HOLDER);
    g_pose.cx = (int) u32(ctrl + CTRL_CELL_X);
    g_pose.cy = (int) u32(ctrl + CTRL_CELL_Y);
    *x = px; *y = py; *z = pz;
    *cx = g_pose.cx; *cy = g_pose.cy;
    return true;
}

static int g_lastCellX = INT32_MIN, g_lastCellY = INT32_MIN;

// ---- Gateways on the field (addendum 81) ----
// The controller's +0x88 is the map's gate manager: a u32 count, then 0x14-byte entries
// { record A, record B, 0, state, timer }. A's s16 at +4 is 0 or more only for a gateway the
// game tests for entry (the others are scenery or other families); state 5 is a gateway just
// left, spent. B's s16 at +2 is the gate's point in the map's anchor table, which lives in the
// world manager at 0x09AEF8D8 (its +0x210 picks the world object: -1 the manager itself, 0
// the manager+0x108): *(+0x6C) the points, 0x3C apart, X at +0x24 and Z at +0x2C, and
// *(*(+0x58)) their count (sessions 8, 14, 15). The field camera's forward vector is at
// 0x08BAEA90 (three floats a, y, b). Pushing the stick up walks along (b, a) in the map's
// (X, Z), its two level parts swapped, and a heading counterclockwise of that (in
// atan2(z, x)) is to the walker's left (measured on the disc by stick pushes at six camera
// turns, addendum 81). So "ahead left" is the stick's up-left.
static const uint32_t CTRL_GATES = 0x88u, WORLD_MGR = 0x09AEF8D8u, FIELD_CAM = 0x08BAEA90u;
// The gate manager's count is bounded at 128: the Scenario 013 Prologue field's map (Forsaken
// Kingdom, addendum 152) holds 33 entries and the old bound of 32 dropped EVERY gateway on it,
// so Guide named only orbs and the gateway panel never spoke; and the manager APPENDS an entry
// each time a gateway is spent (live 2026-12-28: Main Scenario 013 Chapter 6's Legendary Lake
// field read n=64 on arrival and n=65 after the gateway was cleared, at which point a 64 bound
// dropped every gateway again and Where Am I listed orbs only).
static const uint32_t GATE_MAX = 128u, GATE_ENTRY = 0x14u, GATE_SPENT = 5u, POINT_SIZE = 0x3Cu, POINT_MAX = 256u;
struct FieldGate { float dist, ang, x, z; int key; };
static bool FieldPtr(uint32_t a) { return RamPtr(a) && !(a & 3u); }
// The world object the manager's +0x210 picks; 0 when it picks neither.
static uint32_t FieldWorld(void)
{
    uint32_t idx = u32(WORLD_MGR + 0x210u);
    return idx == 0xFFFFFFFFu ? WORLD_MGR : idx == 0u ? WORLD_MGR + 0x108u : 0u;
}
// The open gateways nearest (px, pz) first, at most cap; the count.
static int FieldGates(float px, float pz, FieldGate* out, int cap)
{
    uint32_t gm = u32(u32(FIELD_CTRL_HOLDER) + CTRL_GATES);
    if (!FieldPtr(gm)) return 0;
    uint32_t n = u32(gm);
    if (n > GATE_MAX) return 0;
    uint32_t wo = FieldWorld();
    if (!wo) return 0;
    uint32_t pts = u32(wo + 0x6Cu), cp = u32(wo + 0x58u);
    if (!FieldPtr(pts) || !FieldPtr(cp)) return 0;
    uint32_t count = u32(cp);
    if (count > POINT_MAX) return 0;
    int got = 0;
    for (uint32_t k = 0; k < n; k++) {
        uint32_t e = gm + 4u + GATE_ENTRY * k, a = u32(e), b = u32(e + 4u);
        if (!FieldPtr(a) || !FieldPtr(b) || u32(e + 0x0Cu) == GATE_SPENT) continue;
        int key = (int16_t) g_host->read16(g_host->ctx, a + 4u);
        // Addendum 174: a region gate -- the story's way from one field map to the next
        // (Main Scenario 013 Chapter 8's post-Garland pocket, live 2026-12-30: the gate at
        // (292.5,312) whose walk-in loads the next map) carries NO entry key (key -1) and so
        // was never listed: the blind player had nothing to walk to. The gate tester
        // (FUN_08B43ED4) enters it by its phase 3, not by the key: the A word at +8 has bit
        // 2, the A s16 at +0x10 is 0 or more, and the B s16 at +0x0E names a jump-tag volume;
        // stepping into that volume runs the handler's state-6 branch (live: ctrl state 6,
        // then the neighbouring map loads). Such a gate has no panel and no name text, so it
        // is listed and named "Gateway" (the fallback for a missing GateName).
        bool open = key >= 0;
        if (!open)
            open = (u32(a + 8u) & 4u) != 0u && (int16_t) g_host->read16(g_host->ctx, a + 0x10u) >= 0 &&
                   (int16_t) g_host->read16(g_host->ctx, b + 0x0Eu) >= 0;
        if (!open) continue;
        int pt = (int16_t) g_host->read16(g_host->ctx, b + 2u);
        if (pt < 0 || (uint32_t) pt >= count) continue;
        uint32_t q = pts + POINT_SIZE * (uint32_t) pt;
        float gx = f32at(q + 0x24u), gz = f32at(q + 0x2Cu);
        if (!(gx == gx && gz == gz) || fabsf(gx) > 20000.0f || fabsf(gz) > 20000.0f) continue;
        FieldGate g = { sqrtf((gx - px) * (gx - px) + (gz - pz) * (gz - pz)), atan2f(gz - pz, gx - px), gx, gz, key };
        if (got == cap && g.dist >= out[cap - 1].dist) continue;
        int i = got < cap ? got++ : cap - 1;
        out[i] = g;
        while (i > 0 && out[i].dist < out[i - 1].dist) { FieldGate t = out[i]; out[i] = out[i - 1]; out[i - 1] = t; i--; }
    }
    return got;
}
// The heading the stick's up walks on the field (radians, as atan2(z, x)); false when the
// camera vector doesn't read as a unit vector or looks too steeply up or down for its level
// part to give a heading. Walking, it stays within about 8 degrees of level, but backed
// against the wall beside the Gateway of Fools and Hope it pitched to (0.31, 0.49, -0.82),
// still a unit vector, and stick pushes still went along its level part (addendum 136).
static const float CAM_LEVEL_MIN = 0.25f;   // level part squared: up to 60 degrees of pitch
static bool FieldHeading(float* ang)
{
    float x = f32at(FIELD_CAM), y = f32at(FIELD_CAM + 4u), z = f32at(FIELD_CAM + 8u);
    float l = x * x + z * z, all = l + y * y;
    if (!(all > 0.8f && all < 1.2f) || !(l > CAM_LEVEL_MIN)) return false;
    *ang = atan2f(x, z);
    return true;
}
// A side word for a heading relative to the walking heading (-2 pi to 2 pi), in eighths;
// counterclockwise (positive) is left.
static const char* FieldSide(float rel)
{
    static const char* const kSides[8] = { "ahead", "ahead left", "left", "behind left", "behind", "behind right", "right", "ahead right" };
    const float pi = 3.14159265f;
    int s = (int) floorf(rel / (pi / 4.0f) + 0.5f);
    return kSides[(s + 8) & 7];
}

// ---- Routes on foot (addendum 128) ----
// The world object (as FieldGates picks it) keeps the field's collision mesh: +4 a header,
// +8 the points (16 bytes each: x, y, z, 1) and +0x14 the faces (24 bytes each). In the
// header, floats +0x10/+0x18 are the mesh's least x and z and +0x1C/+0x24 its greatest,
// u32 +0x34 the point count and +0x40 the face count. A face is u16 flags, u16, u16 shape
// (1 a triangle, 2 a four-sided face), u16 plane, then three or four point numbers from +8.
// The flags' high byte 0x2D marks ground she can walk on; mountains, cliffs and water are
// other faces (0x0C, 0x0D, 0x01) or no face at all. Measured on the disc after Crescent
// Lake: the straight line to Sage's Path Gateway runs into mountains, and the way the
// ground faces leave, round to the west, walked her there.
// The ground is drawn into a grid of one-unit cells; a search over the grid from her cell
// finds the way to each gateway, and the way is pulled straight between its corners.
// Each ground vertex's y (point +4) is kept too: each cell stores the heights of the ground
// faces over it, and a step goes only between heights within GROUND_STEP (0.6 units).
// Without that the grid routes over cliff tiers: on Chapter 7's snowfield the height-unaware
// route walked into a cliff wall, while the height-aware search found the valley path round
// it to Frozen Continent (addendum 150 A).
static const uint32_t COL_HEAD = 4u, COL_POINTS = 8u, COL_FACES = 0x14u, COL_MIN = 0x10u, COL_MAX = 0x1Cu;
static const uint32_t COL_NPOINTS = 0x34u, COL_NFACES = 0x40u, FACE_SIZE = 24u, COL_LIMIT = 20000u;
static const int WALK_MAX = 512, GROUND_KIND = 0x2D, SNAP_CELLS = 4;
static const int WALK_TIERS = 4;                  // distinct ground heights one cell can hold
static const float GROUND_STEP = 0.6f;            // the tallest step between ground faces she walks
static uint8_t g_walk[WALK_MAX * WALK_MAX];       // ground heights in the cell, 0 none
static float g_walkY[WALK_MAX * WALK_MAX * WALK_TIERS];   // each height, at cell * WALK_TIERS + tier
static uint8_t g_walkFrom[WALK_MAX * WALK_MAX * WALK_TIERS];   // the search: 0 unreached, 9 the start, else 1 + step + 16 * the parent's tier
static int32_t g_walkQ[WALK_MAX * WALK_MAX * WALK_TIERS];
static int g_walkW = 0, g_walkH = 0;
static float g_walkX0 = 0.0f, g_walkZ0 = 0.0f;
static uint32_t g_walkKey[5] = { 0, 0, 0, 0, 0 };
static int g_searchCell = -1;                     // the cell the cached search started from
static uint32_t g_searchKey[5] = { 0, 0, 0, 0, 0 };
static const int kStepX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, kStepZ[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
static bool WalkCell(int i, int k) { return i >= 0 && k >= 0 && i < g_walkW && k < g_walkH && g_walk[k * g_walkW + i]; }
// Walkable ground is the 0x2D face class only. Every other kind (0x0C mountains, 0x0D
// cliffs, 0x01 water, and every other) is an obstacle, and so is every cell no face
// covers: the search never leaves the ground the grid holds, map edges included.
static bool FaceIsGround(uint16_t flags) { return (flags >> 8) == GROUND_KIND; }
static void WalkTriangle(const float* x, const float* y, const float* z)
{
    float lo = fminf(x[0], fminf(x[1], x[2])), hi = fmaxf(x[0], fmaxf(x[1], x[2]));
    float zlo = fminf(z[0], fminf(z[1], z[2])), zhi = fmaxf(z[0], fmaxf(z[1], z[2]));
    int i0 = (int) floorf(lo - g_walkX0), i1 = (int) floorf(hi - g_walkX0);
    int k0 = (int) floorf(zlo - g_walkZ0), k1 = (int) floorf(zhi - g_walkZ0);
    if (i0 < 0) i0 = 0;
    if (k0 < 0) k0 = 0;
    if (i1 >= g_walkW) i1 = g_walkW - 1;
    if (k1 >= g_walkH) k1 = g_walkH - 1;
    float area = (x[1] - x[0]) * (z[2] - z[0]) - (z[1] - z[0]) * (x[2] - x[0]);
    if (area == 0.0f) return;
    for (int k = k0; k <= k1; k++)
        for (int i = i0; i <= i1; i++) {
            float px = g_walkX0 + (float) i + 0.5f, pz = g_walkZ0 + (float) k + 0.5f;
            bool in = true;
            for (int e = 0; e < 3 && in; e++) {
                int f = (e + 1) % 3;
                float c = (x[f] - x[e]) * (pz - z[e]) - (z[f] - z[e]) * (px - x[e]);
                in = area > 0.0f ? c >= 0.0f : c <= 0.0f;
            }
            if (in) {
                float det = (z[1] - z[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (z[0] - z[2]);
                if (fabsf(det) < 1e-9f) continue;
                float l1 = ((z[1] - z[2]) * (px - x[2]) + (x[2] - x[1]) * (pz - z[2])) / det;
                float l2 = ((z[2] - z[0]) * (px - x[2]) + (x[0] - x[2]) * (pz - z[2])) / det;
                float h = l1 * y[0] + l2 * y[1] + (1.0f - l1 - l2) * y[2];
                int c = k * g_walkW + i;
                uint8_t n = g_walk[c];
                bool have = false;
                for (uint8_t j = 0; j < n; j++)
                    if (fabsf(g_walkY[c * WALK_TIERS + j] - h) <= 1e-4f) { have = true; break; }
                if (!have && n < WALK_TIERS) { g_walkY[c * WALK_TIERS + n] = h; g_walk[c] = (uint8_t) (n + 1); }
            }
        }
}
// Draws the ground of the world object wo into the grid (kept while the mesh is the same);
// false when the mesh doesn't read.
static bool WalkGrid(uint32_t wo)
{
    uint32_t head = u32(wo + COL_HEAD), pts = u32(wo + COL_POINTS), faces = u32(wo + COL_FACES);
    if (!FieldPtr(head) || !FieldPtr(pts) || !FieldPtr(faces)) return false;
    uint32_t np = u32(head + COL_NPOINTS), nf = u32(head + COL_NFACES);
    if (!np || np > COL_LIMIT || nf > COL_LIMIT) return false;
    float x0 = f32at(head + COL_MIN), z0 = f32at(head + COL_MIN + 8u), x1 = f32at(head + COL_MAX), z1 = f32at(head + COL_MAX + 8u);
    if (!(x1 > x0 && z1 > z0) || !(x1 - x0 < (float) (WALK_MAX - 1)) || !(z1 - z0 < (float) (WALK_MAX - 1))) return false;
    uint32_t key[5] = { head, pts, faces, np, nf };
    if (g_walkW && !memcmp(key, g_walkKey, sizeof key)) return true;
    g_walkX0 = x0; g_walkZ0 = z0;
    g_walkW = (int) ceilf(x1 - x0) + 1; g_walkH = (int) ceilf(z1 - z0) + 1;
    memset(g_walk, 0, sizeof g_walk);
    for (uint32_t f = 0; f < nf; f++) {
        uint32_t a = faces + FACE_SIZE * f;
        if (!FaceIsGround(g_host->read16(g_host->ctx, a))) continue;
        uint32_t shape = g_host->read16(g_host->ctx, a + 4u), n = shape == 1u ? 3u : shape == 2u ? 4u : 0u;
        float x[4], y[4], z[4];
        bool ok = n > 0;
        for (uint32_t v = 0; v < n && ok; v++) {
            uint32_t p = g_host->read16(g_host->ctx, a + 8u + 2u * v);
            x[v] = f32at(pts + 16u * p); y[v] = f32at(pts + 16u * p + 4u); z[v] = f32at(pts + 16u * p + 8u);
            ok = p < np && fabsf(x[v]) < 20000.0f && fabsf(y[v]) < 20000.0f && fabsf(z[v]) < 20000.0f;   // also false for NaN
        }
        if (!ok) continue;
        WalkTriangle(x, y, z);
        if (n == 4) {
            float qx[3] = { x[0], x[2], x[3] }, qy[3] = { y[0], y[2], y[3] }, qz[3] = { z[0], z[2], z[3] };
            WalkTriangle(qx, qy, qz);
        }
    }
    memcpy(g_walkKey, key, sizeof key);
    g_searchCell = -1;
    return true;
}
// The ground cell nearest (x, z), at most SNAP_CELLS away; false when none.
static bool WalkSnap(float x, float z, int* ci, int* ck)
{
    int i = (int) floorf(x - g_walkX0), k = (int) floorf(z - g_walkZ0);
    int best = -1;
    for (int dk = -SNAP_CELLS; dk <= SNAP_CELLS; dk++)
        for (int di = -SNAP_CELLS; di <= SNAP_CELLS; di++) {
            int d = di * di + dk * dk;
            if (WalkCell(i + di, k + dk) && (best < 0 || d < best)) { best = d; *ci = i + di; *ck = k + dk; }
        }
    return best >= 0;
}
// Searches the ground from her cell; false when she isn't on it. The search walks states of
// (cell, tier): a step reaches a neighbouring ground height only when it is within GROUND_STEP.
static bool WalkSearch(float x, float z)
{
    int si, sk;
    if (!WalkSnap(x, z, &si, &sk)) return false;
    memset(g_walkFrom, 0, sizeof g_walkFrom);
    int head = 0, tail = 0;
    int sc = sk * g_walkW + si;
    for (uint8_t h = 0; h < g_walk[sc]; h++) {
        int st = sc * WALK_TIERS + h;
        g_walkFrom[st] = 9;
        g_walkQ[tail++] = st;
    }
    while (head < tail) {
        int st = g_walkQ[head++];
        int c = st / WALK_TIERS, i = c % g_walkW, k = c / g_walkW, sh = st % WALK_TIERS;
        float h = g_walkY[st];
        for (int d = 0; d < 8; d++) {
            int ni = i + kStepX[d], nk = k + kStepZ[d];
            if (!WalkCell(ni, nk)) continue;
            if (d >= 4 && (!WalkCell(ni, k) || !WalkCell(i, nk))) continue;   // no cutting a corner
            int nc = nk * g_walkW + ni;
            for (uint8_t h2 = 0; h2 < g_walk[nc]; h2++) {
                int ns = nc * WALK_TIERS + h2;
                if (g_walkFrom[ns] || fabsf(g_walkY[ns] - h) > GROUND_STEP) continue;
                g_walkFrom[ns] = (uint8_t) (1 + d + 16 * sh);
                g_walkQ[tail++] = ns;
            }
        }
    }
    return true;
}
// The search from her cell, kept while the mesh key and the start cell are unchanged: a
// route to several targets and the beacon every frame reuse the one BFS.
static bool WalkSearchCached(float x, float z)
{
    int si, sk;
    if (!WalkSnap(x, z, &si, &sk)) return false;
    int cell = sk * g_walkW + si;
    if (g_walkW && g_searchCell == cell && !memcmp(g_walkKey, g_searchKey, sizeof g_searchKey)) return true;
    if (!WalkSearch(x, z)) return false;
    g_searchCell = cell;
    memcpy(g_searchKey, g_walkKey, sizeof g_searchKey);
    return true;
}
// Whether the straight line between two points stays on the ground at the height the line
// takes between them (within GROUND_STEP of the ground under each sample).
static bool WalkClear(float ax, float az, float ah, float bx, float bz, float bh)
{
    float dx = bx - ax, dz = bz - az;
    int n = (int) (sqrtf(dx * dx + dz * dz) * 4.0f) + 1;
    for (int s = 0; s <= n; s++) {
        float t = (float) s / (float) n;
        int i = (int) floorf(ax + dx * t - g_walkX0), k = (int) floorf(az + dz * t - g_walkZ0);
        if (!WalkCell(i, k)) return false;
        int c = k * g_walkW + i;
        float h = ah + (bh - ah) * t;
        bool near = false;
        for (uint8_t j = 0; j < g_walk[c] && !near; j++)
            near = fabsf(g_walkY[c * WALK_TIERS + j] - h) <= GROUND_STEP;
        if (!near) return false;
    }
    return true;
}
struct FieldRoute { float len, leg, ang, turn; bool bend; };
// The way on foot from (x, z), where the last search started, to (gx, gz): its length, its
// first stretch (until it turns more than an eighth) and that stretch's first heading, and
// whether it bends after it (and which way, relative to that heading). False when the search never reached the gateway.
static bool WalkRoute(float x, float z, float gx, float gz, FieldRoute* r)
{
    int ti, tk;
    if (!WalkSnap(gx, gz, &ti, &tk)) return false;
    int tc = tk * g_walkW + ti, tstate = -1;
    for (uint8_t h = 0; h < g_walk[tc]; h++) {
        int s = tc * WALK_TIERS + h;
        if (g_walkFrom[s]) { tstate = s; break; }
    }
    if (tstate < 0) return false;   // the search never got there
    // The states from the gateway back to her, into the queue's room (its search is done).
    int n = 0, st = tstate;
    for (;;) {
        if (n >= WALK_MAX * WALK_MAX * WALK_TIERS) return false;
        g_walkQ[n++] = st;
        uint8_t from = g_walkFrom[st];
        if (from == 9) break;
        if (from < 1) return false;
        int v = from - 1, d = v & 15, ph = v >> 4;
        if (d > 7 || ph >= WALK_TIERS) return false;
        int c = st / WALK_TIERS;
        c -= kStepZ[d] * g_walkW + kStepX[d];
        st = c * WALK_TIERS + ph;
    }
    // Pull the way straight: from each corner, on to the farthest cell still in sight at the
    // line's height.
    float cx = x, cz = z, ch = g_walkY[g_walkQ[n - 1]], len = 0.0f;
    float gh = g_walkY[tstate];
    int at = n - 1, legs = 0;
    r->bend = false;
    while (true) {
        int j = at;
        float ex = gx, ez = gz, eh = gh;
        if (!WalkClear(cx, cz, ch, gx, gz, gh)) {
            while (j > 0) {
                int q = g_walkQ[j - 1], qc = q / WALK_TIERS;
                float qx = g_walkX0 + (float) (qc % g_walkW) + 0.5f, qz = g_walkZ0 + (float) (qc / g_walkW) + 0.5f;
                if (!WalkClear(cx, cz, ch, qx, qz, g_walkY[q])) break;
                j--;
            }
            if (j == at && j > 0) j--;   // a cell next to the last always counts as in sight
            int q = g_walkQ[j], qc = q / WALK_TIERS;
            ex = g_walkX0 + (float) (qc % g_walkW) + 0.5f; ez = g_walkZ0 + (float) (qc / g_walkW) + 0.5f;
            eh = g_walkY[q];
        } else j = 0;
        float dx = ex - cx, dz = ez - cz, d = sqrtf(dx * dx + dz * dz), ang = atan2f(dz, dx);
        if (d > 0.0f) {
            if (legs == 0) { r->leg = d; r->ang = ang; }
            else if (!r->bend) {
                // Corners the pull leaves within an eighth of the first heading (on the disc it
                // turned by 15 degrees at a time round the foothills) are the same stretch.
                float t = ang - r->ang;
                while (t > 3.14159265f) t -= 6.2831853f;
                while (t < -3.14159265f) t += 6.2831853f;
                if (fabsf(t) < 3.14159265f / 8.0f) r->leg += d;
                else { r->turn = t; r->bend = true; }
            }
            legs++; len += d;
        }
        cx = ex; cz = ez; ch = eh;
        if (j == 0) break;
        at = j;
    }
    if (!legs) { r->leg = 0.0f; r->ang = atan2f(gz - z, gx - x); }
    r->len = len;
    return true;
}
// A turn's word, from its side.
static const char* FieldTurn(float rel)
{
    static const char* const kTurns[8] = { "straight on", "bear left", "left", "sharp left", "back", "sharp right", "right", "bear right" };
    const float pi = 3.14159265f;
    int s = (int) floorf(rel / (pi / 4.0f) + 0.5f);
    return kTurns[(s + 8) & 7];
}

// ---- Interactables: light orbs (pint list 0, KIND 2) ----
// The world map's point lists hang behind 0x089D83B0: *holder -> a vector of 12-byte
// {list, list, count} entries, entry 0 the live map's point table. A record is 0x2C bytes:
// s16 id at +0, s16 set at +4, s16 kind at +6, floats at +0x10 (x) and +0x14 (z). KIND 2 is a
// Light Orb spawn point (docs/research/dissidia-012-start.md, session 36/55). The visible orb
// is a runtime entity, so a consumed orb's spawn point still reads here: named "Orb" only as
// a nearby point, never claimed as a live orb. Measured structure only; no live reader has
// read this table on the disc yet, so every field fails closed.
struct FieldOrb { float dist, ang, x, z; int id; };
static const uint32_t PINT_HOLDER = 0x089D83B0u, PINT_REC = 0x2Cu, PINT_KIND = 6u, PINT_X = 0x10u, PINT_Z = 0x14u;
static const int PINT_KIND_ORB = 2, PINT_MAX = 2048, ORB_SHOW = 3, ORB_CAP = 16;
static const float ORB_NEAR_MAX = 60.0f;
static int FieldOrbs(float px, float pz, FieldOrb* out, int cap)
{
    if (!g_host || cap <= 0) return 0;
    uint32_t vec = u32(PINT_HOLDER);
    if (!FieldPtr(vec)) return 0;
    uint32_t list = u32(vec);
    if (!FieldPtr(list)) return 0;
    uint32_t n = g_host->read16(g_host->ctx, list + 4u);
    if (!n || n > (uint32_t) PINT_MAX) return 0;
    int got = 0;
    for (uint32_t k = 0; k < n; k++) {
        uint32_t r = list + 8u + PINT_REC * k;
        if ((int16_t) g_host->read16(g_host->ctx, r + PINT_KIND) != PINT_KIND_ORB) continue;
        float ox = f32at(r + PINT_X), oz = f32at(r + PINT_Z);
        if (!(ox == ox && oz == oz) || fabsf(ox) > 20000.0f || fabsf(oz) > 20000.0f) continue;
        float d = sqrtf((ox - px) * (ox - px) + (oz - pz) * (oz - pz));
        if (d > ORB_NEAR_MAX) continue;
        bool dup = false;
        for (int i = 0; i < got; i++) if (fabsf(out[i].x - ox) < 0.5f && fabsf(out[i].z - oz) < 0.5f) { dup = true; break; }
        if (dup) continue;
        FieldOrb o = { d, atan2f(oz - pz, ox - px), ox, oz, (int16_t) g_host->read16(g_host->ctx, r) };
        if (got == cap && o.dist >= out[cap - 1].dist) continue;
        int i = got < cap ? got++ : cap - 1;
        out[i] = o;
        while (i > 0 && out[i].dist < out[i - 1].dist) { FieldOrb t = out[i]; out[i] = out[i - 1]; out[i - 1] = t; i--; }
    }
    return got;
}
// The beacon's stepped targets, in the R3 GUIDE CYCLE ORDER: gateways first (the
// exit/objective kind, nearest first, the nearest three as Where Am I lists them), then
// orbs nearest first, then field NPCs. Each kind is grouped and nearest-first; the first R3
// press selects the nearest gateway and each further press steps through the cycle and
// wraps (the Budokai 3 Access convention, Core/dbzar_adapter.cpp).
// A field NPC is exposed only through the game's own talk prompt (the Cross icon's target
// object, TALK_TARGET); its position is read from the object's own transform row. There is
// no readable field chest, assist or Stigma list on the world map: those are board pieces
// and are not invented here.
static uint32_t TalkTarget(void);
static bool TalkName(uint32_t obj, char* out, size_t cap);
enum GuideKind { kGuideGateway = 0, kGuideOrb = 1, kGuideNpc = 2 };
static const int GUIDE_KINDS = 3;
struct GuideTarget { float dist, ang; bool orb; int key; int kind; uint32_t obj; float x, z; };
static const int GUIDE_TARGETS = 48;   // up to 31 gateways + ORB_CAP orbs + 1 talk-prompt NPC
// Guide must cover EVERY open gateway, not only the nearest three: the Scenario 013
// Epilogue field (Shade Impulse map) holds ten open gateways at once (keys 112..122, live
// 2026-12-29), and a three-gateway cap hid seven of them from R3 entirely. Where Am I still
// speaks only the nearest three (SayField's own cap); Guide cycles all of them.
static bool FieldNpcTarget(uint32_t* objOut, float* xOut, float* zOut)
{
    uint32_t t = TalkTarget();
    if (!t) return false;
    float x = 0, y = 0, z = 0;
    bool ok = false;
    for (int i = 0; i < 3 && !ok; i++) ok = FieldRow(t, PL_ROWS[i], &x, &y, &z, true);
    if (!ok) ok = FieldRow(t, PL_ROWS[1], &x, &y, &z, false);
    if (!ok) return false;
    *objOut = t; *xOut = x; *zOut = z;
    return true;
}
// The cycle's targets, grouped by kind in kind order (gateways, orbs, NPC) and each kind
// nearest-first; kindCount gets each kind's count (0 when a kind has no members).
static int FieldTargets(float px, float pz, GuideTarget* out, int cap, int* kindCount)
{
    for (int k = 0; k < GUIDE_KINDS; k++) kindCount[k] = 0;
    FieldGate g[GATE_MAX];
    int n = FieldGates(px, pz, g, (int) GATE_MAX);
    int gateRoom = cap - ORB_CAP - 1;   // leave room for the orbs and the talk-prompt NPC
    if (n > gateRoom) n = gateRoom;
    int got = 0;
    for (int i = 0; i < n && got < cap; i++)
        out[got++] = GuideTarget{ g[i].dist, g[i].ang, false, g[i].key, kGuideGateway, 0, g[i].x, g[i].z };
    kindCount[kGuideGateway] = got;
    FieldOrb o[ORB_CAP];
    int m = FieldOrbs(px, pz, o, ORB_CAP);
    int orbStart = got;
    for (int i = 0; i < m && got < cap; i++)
        out[got++] = GuideTarget{ o[i].dist, o[i].ang, true, o[i].id, kGuideOrb, 0, o[i].x, o[i].z };
    kindCount[kGuideOrb] = got - orbStart;
    uint32_t obj = 0; float nx = 0, nz = 0;
    if (FieldNpcTarget(&obj, &nx, &nz)) {
        bool dup = false;
        for (int i = 0; i < got && !dup; i++) dup = fabsf(out[i].x - nx) < 0.5f && fabsf(out[i].z - nz) < 0.5f;
        if (!dup && got < cap) {
            float d = sqrtf((nx - px) * (nx - px) + (nz - pz) * (nz - pz));
            out[got++] = GuideTarget{ d, atan2f(nz - pz, nx - px), false, 0, kGuideNpc, obj, nx, nz };
            kindCount[kGuideNpc] = 1;
        }
    }
    return got;
}
static const char* GuideKindWord(int kind)
{
    return kind == kGuideGateway ? "Gateway" : kind == kGuideOrb ? "Orb" : "Person";
}
static bool GateName(int key, char* out, size_t cap);
static void GuideTargetName(const GuideTarget& t, char* out, size_t cap)
{
    out[0] = 0;
    if (t.kind == kGuideGateway) {
        if (!GateName(t.key, out, cap) || !out[0]) snprintf(out, cap, "Gateway");
    } else if (t.kind == kGuideOrb) {
        snprintf(out, cap, "Orb");
    } else {
        char n[64];
        if (TalkName(t.obj, n, sizeof n) && n[0]) snprintf(out, cap, "%s", n);
        else snprintf(out, cap, "Someone");
    }
}
// The route to a guide target, kept while the mesh, her cell and the target are unchanged;
// the beacon asks every frame and only searches again when one of those moves. False when
// the mesh can't be read or the target can't be reached (the caller tells them apart).
struct GuideRouteCache { bool valid; uint32_t key[5]; int cell, kind, keyId; float tx, tz; FieldRoute rt; };
static GuideRouteCache g_guideRoute = {};
static bool FieldGuideRoute(uint32_t wo, float x, float z, const GuideTarget& t, FieldRoute* out)
{
    if (!wo || !WalkGrid(wo) || !WalkSearchCached(x, z)) { g_guideRoute.valid = false; return false; }
    int cell = g_searchCell;
    if (g_guideRoute.valid && g_guideRoute.cell == cell && g_guideRoute.kind == t.kind &&
        g_guideRoute.keyId == t.key && g_guideRoute.tx == t.x && g_guideRoute.tz == t.z &&
        !memcmp(g_guideRoute.key, g_walkKey, sizeof g_walkKey)) { *out = g_guideRoute.rt; return true; }
    FieldRoute r;
    bool ok = WalkRoute(x, z, t.x, t.z, &r);
    if (ok) {
        g_guideRoute.valid = true;
        memcpy(g_guideRoute.key, g_walkKey, sizeof g_walkKey);
        g_guideRoute.cell = cell; g_guideRoute.kind = t.kind; g_guideRoute.keyId = t.key;
        g_guideRoute.tx = t.x; g_guideRoute.tz = t.z; g_guideRoute.rt = r;
        *out = r;
    } else g_guideRoute.valid = false;
    return ok;
}
// Where the last R3 press selected, pinned by IDENTITY (kind plus the game's own target
// key: a gateway's entry key, an orb's record id, the talk-prompt NPC's object pointer),
// never by its index in the nearest-first list: the order re-sorts as she walks, and a
// target the player chose must not drift to a nearer one. dist is the distance last
// spoken for it (route length on foot when reachable, else straight line), so a vanished
// target can hand the selection to the next farther member of its kind, or to the head of
// the next non-empty kind. The selection dies when the field is left (fight, board, menu,
// map screen, talk box) or the map changes, so returning to walking starts on the gateway.
struct GuideCycle { GuideTarget t[GUIDE_TARGETS]; int n; int start[GUIDE_KINDS]; int count[GUIDE_KINDS]; };
struct GuideSelection { bool active; int kind, key; uint32_t obj; float x, z, dist; };
static GuideSelection g_guideSel = { false, 0, 0, 0, 0, 0, 0 };
static void GuideReset(void) { g_guideSel = GuideSelection{ false, 0, 0, 0, 0, 0, 0 }; }
static int BuildGuideCycle(float px, float pz, GuideCycle* c)
{
    c->n = FieldTargets(px, pz, c->t, GUIDE_TARGETS, c->count);
    int off = 0;
    for (int k = 0; k < GUIDE_KINDS; k++) { c->start[k] = off; off += c->count[k]; }
    return c->n;
}
// Whether the field's collision mesh reads at (px, pz); when it does, a target's distance
// on foot is the metric the kinds are ordered by (the route Where Am I speaks), else the
// straight line. Route lengths are computed on demand (a press, or a vanish) and cached
// for the beacon's single per-frame target, never for every target every frame.
static bool GuideMesh(float px, float pz, uint32_t* woOut)
{
    uint32_t wo = FieldWorld();
    if (woOut) *woOut = wo;
    return wo && WalkGrid(wo) && WalkSearchCached(px, pz);
}
static float GuideMetric(float px, float pz, uint32_t wo, bool mesh, const GuideTarget& t, FieldRoute* rtOut, bool* routedOut)
{
    FieldRoute rt;
    bool routed = mesh && FieldGuideRoute(wo, px, pz, t, &rt);
    if (rtOut) *rtOut = rt;
    if (routedOut) *routedOut = routed;
    return routed ? rt.len : t.dist;
}
// A kind's slice sorted by its metric (route length when reachable, else straight line),
// nearest first; ties keep the straight-line order.
static void GuideSortKind(float px, float pz, uint32_t wo, bool mesh, GuideCycle* c, int kind)
{
    int n = c->count[kind], s = c->start[kind];
    if (n <= 1) return;
    GuideTarget tmp[GUIDE_TARGETS];
    float met[GUIDE_TARGETS];
    for (int i = 0; i < n; i++) { tmp[i] = c->t[s + i]; met[i] = GuideMetric(px, pz, wo, mesh, tmp[i], nullptr, nullptr); }
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && met[j] < met[j - 1] - 0.001f; j--) {
            GuideTarget tt = tmp[j]; tmp[j] = tmp[j - 1]; tmp[j - 1] = tt;
            float tm = met[j]; met[j] = met[j - 1]; met[j - 1] = tm;
        }
    for (int i = 0; i < n; i++) c->t[s + i] = tmp[i];
}
// The selected target fresh from RAM, within its own kind; -1 when it is gone. Two targets
// with the same key (two orb records sharing an id, say) are told apart by the remembered
// position, nearest first.
static int GuideFind(const GuideCycle& c, int kind, int key, uint32_t obj, float x, float z)
{
    int best = -1;
    float bd = 0.0f;
    for (int i = c.start[kind]; i < c.start[kind] + c.count[kind]; i++) {
        const GuideTarget& t = c.t[i];
        if (t.kind != kind || t.key != key || t.obj != obj) continue;
        float dx = t.x - x, dz = t.z - z, d = dx * dx + dz * dz;
        if (best < 0 || d < bd) { best = i; bd = d; }
    }
    return best;
}
// The next target after the one at flat in a metric-ordered cycle: the next of its kind,
// else the head of the next non-empty kind, else wrap to the head of the cycle (a sole
// target repeats).
static int GuideNextFrom(const GuideCycle& c, int flat)
{
    const GuideTarget& cur = c.t[flat];
    int j = flat - c.start[cur.kind];
    if (j + 1 < c.count[cur.kind]) return flat + 1;
    for (int d = 1; d <= GUIDE_KINDS; d++) {
        int k = (cur.kind + d) % GUIDE_KINDS;
        if (c.count[k] > 0) return c.start[k];
    }
    return flat;
}
// The successor of a vanished target: the first farther member of its kind (the entry
// now sitting in its place in the kind's order), else the nearest of the next non-empty
// kind, else -1 when nothing is left. The kind slices are re-ordered by the metric here,
// on the rare frame a target goes; no kind is routed every frame.
static int GuideSuccessor(float px, float pz, uint32_t wo, bool mesh, GuideCycle* c, int kind, float lastDist)
{
    if (c->count[kind] > 0) {
        GuideSortKind(px, pz, wo, mesh, c, kind);
        int s = c->start[kind], n = c->count[kind];
        for (int i = 0; i < n; i++) {
            float d = GuideMetric(px, pz, wo, mesh, c->t[s + i], nullptr, nullptr);
            if (d > lastDist + 0.01f) return s + i;
        }
    }
    for (int d = 1; d <= GUIDE_KINDS; d++) {
        int k = (kind + d) % GUIDE_KINDS;
        if (c->count[k] > 0) { GuideSortKind(px, pz, wo, mesh, c, k); return c->start[k]; }
    }
    return -1;
}
static void GuideSelectFlat(GuideCycle& c, int flat, float dist)
{
    const GuideTarget& t = c.t[flat];
    g_guideSel.active = true;
    g_guideSel.kind = t.kind; g_guideSel.key = t.key; g_guideSel.obj = t.obj;
    g_guideSel.x = t.x; g_guideSel.z = t.z; g_guideSel.dist = dist;
}
// A new map or a non-walking state ends the selection. The map's own identity is the same
// one Where Am I's cached grid uses: the gate manager, the world object, the mesh pointers
// and counts; the walking state is the controller's own (state 2 on the field).
static uint32_t g_guideMap[8] = { 0 };
static bool g_pauseUp = false;   // set by PauseFrame each frame: the PSP pause menu is up
static void GuideMapWatch(void)
{
    uint32_t ctrl = u32(FIELD_CTRL_HOLDER);
    if (g_pauseUp || ctrl < 0x08800000u || ctrl >= 0x0A000000u || u32(ctrl + 0x68u) != POSE_WALK_STATE) { GuideReset(); return; }
    uint32_t gm = u32(ctrl + CTRL_GATES), wo = FieldWorld();
    uint32_t head = wo ? u32(wo + COL_HEAD) : 0;
    uint32_t sig[8] = { gm, wo, FieldPtr(gm) ? u32(gm) : 0, head,
                        wo ? u32(wo + COL_POINTS) : 0, wo ? u32(wo + COL_FACES) : 0,
                        FieldPtr(head) ? u32(head + COL_NPOINTS) : 0, FieldPtr(head) ? u32(head + COL_NFACES) : 0 };
    if (memcmp(sig, g_guideMap, sizeof sig)) { memcpy(g_guideMap, sig, sizeof sig); GuideReset(); }
}
// Guide (R3): step through the nearby interactables in the fixed cycle, the Budokai 3
// Access convention. The first press selects the nearest gateway, each further press moves
// to the next target (gateways nearest first, then orbs nearest first, then a talk-prompt
// NPC) and wraps; nearest is by distance on foot when the field's collision mesh reads
// (the same route Where Am I speaks), else by straight line. The selection is held by
// identity across frames. The field beacon follows the selected one, pan by bearing and
// pulse by distance. A target the mesh can't reach keeps its straight line and adds "no
// way on foot". With no readable mesh the line is the straight compass reading as before.
static void GuideOnField(void)
{
    float x, y, z; int cx, cy;
    if (!FieldPose(&x, &y, &z, &cx, &cy) || !g_pose.trusted) { SayLine("No position for the beacon.", oga::Priority::High); return; }
    GuideCycle c;
    if (!BuildGuideCycle(x, z, &c) || c.n <= 0) { GuideReset(); SayLine("No interactables nearby.", oga::Priority::High); return; }
    uint32_t wo = 0;
    bool mesh = GuideMesh(x, z, &wo);
    for (int k = 0; k < GUIDE_KINDS; k++) GuideSortKind(x, z, wo, mesh, &c, k);
    int flat = 0;
    if (g_guideSel.active) {
        int cur = GuideFind(c, g_guideSel.kind, g_guideSel.key, g_guideSel.obj, g_guideSel.x, g_guideSel.z);
        flat = cur >= 0 ? GuideNextFrom(c, cur) : GuideSuccessor(x, z, wo, mesh, &c, g_guideSel.kind, g_guideSel.dist);
        if (flat < 0) flat = 0;
    }
    const GuideTarget& tg = c.t[flat];
    FieldRoute rt;
    bool routed = false;
    float selDist = GuideMetric(x, z, wo, mesh, tg, &rt, &routed);
    GuideSelectFlat(c, flat, selDist);
    char name[96], lead[160], line[400];
    GuideTargetName(tg, name, sizeof name);
    int j = flat - c.start[tg.kind], cnt = c.count[tg.kind];
    if (cnt > 1) {
        if (strcmp(name, GuideKindWord(tg.kind)))
            snprintf(lead, sizeof lead, "%s %d of %d, %s", GuideKindWord(tg.kind), j + 1, cnt, name);
        else
            snprintf(lead, sizeof lead, "%s %d of %d", GuideKindWord(tg.kind), j + 1, cnt);
    } else snprintf(lead, sizeof lead, "%s", name);
    float cam = 0.0f;
    bool dir = FieldHeading(&cam);
    if (routed && rt.bend) {
        snprintf(line, sizeof line, "%s, %d units on foot: %s%s%d units, then %s.", lead,
                 (int) (rt.len + 0.5f), dir ? FieldSide(rt.ang - cam) : "", dir ? " " : "",
                 (int) (rt.leg + 0.5f), FieldTurn(rt.turn));
    } else if (routed) {
        snprintf(line, sizeof line, "%s, %d units%s%s.", lead, (int) (rt.len + 0.5f),
                 dir ? " " : "", dir ? FieldSide(rt.ang - cam) : "");
    } else {
        snprintf(line, sizeof line, "%s, %d units%s%s%s.", lead, (int) (tg.dist + 0.5f),
                 dir ? " " : "", dir ? FieldSide(tg.ang - cam) : "", mesh ? ", no way on foot" : "");
    }
    SayLine(line, oga::Priority::High);
}
static void FillFieldBeacon(oga::CueSnapshot* out)
{
    if (!g_host || !FieldPlayer() || g_pauseUp) return;
    uint32_t ctrl = u32(FIELD_CTRL_HOLDER);
    if (ctrl < 0x08800000u || ctrl >= 0x0A000000u || u32(ctrl + 0x68u) != POSE_WALK_STATE) return;
    float x, y, z; int cx, cy;
    if (!FieldPose(&x, &y, &z, &cx, &cy) || !g_pose.trusted) return;
    GuideCycle c;
    if (!g_guideSel.active || BuildGuideCycle(x, z, &c) <= 0) return;
    uint32_t wo = 0;
    bool mesh = GuideMesh(x, z, &wo);
    int flat = GuideFind(c, g_guideSel.kind, g_guideSel.key, g_guideSel.obj, g_guideSel.x, g_guideSel.z);
    bool advanced = false;
    if (flat < 0) {
        // The selected target vanished: the beacon advances silently to its successor
        // rather than dropping or pointing at a stale value.
        flat = GuideSuccessor(x, z, wo, mesh, &c, g_guideSel.kind, g_guideSel.dist);
        if (flat < 0) { GuideReset(); return; }
        advanced = true;
    }
    const GuideTarget& tg = c.t[flat];
    float cam = 0.0f;
    bool dir = FieldHeading(&cam);
    FieldRoute rt;
    bool routed = mesh && FieldGuideRoute(wo, x, z, tg, &rt);
    float ang = routed ? rt.ang : tg.ang;
    float dist = routed ? rt.len : tg.dist;
    if (advanced) GuideSelectFlat(c, flat, dist);
    else { g_guideSel.x = tg.x; g_guideSel.z = tg.z; g_guideSel.dist = dist; }   // keep the vanish metric fresh
    float rel = ang - cam;
    float deg = -rel * 180.0f / 3.14159265f;   // clockwise positive: 90 is to the right
    while (deg > 180.0f) deg -= 360.0f;
    while (deg < -180.0f) deg += 360.0f;
    out->field = true;
    out->kind = tg.kind == kGuideGateway ? 2 : 4;    // 2 a destination (gateway), 4 an interactable
    out->dist = dist;
    out->bearing_deg = deg;
    out->heading_live = dir;
    out->elevation = 0;
}

// ---- The gateway panel (addendum 83) ----
// Near an open gateway the game shows a panel: its name, KP Chance, Rules and Skills. The
// gate's record A s16 at +4 (the entry flag above) is the key of its gateway record, found
// by the panel's builder (0x08932C74) through 0x0891F9C8: *(0x08B82520) is 1 on the field,
// and its +0x0C is a table { u32 count, ..., records from +0x90, 0x14 bytes each, s16 key at
// +0 }. In a record: s16 +6 is a KP key, s16 +8 the name's line in the field pak's table 4,
// s16 +0x0A two bits (1 Skills off, 2 Rules off). The KP key is looked up (0x088BB708) in
// the table at *(0x089D7384), count at *(*(0x089D7380) + 8), 0x14-byte records with the key
// at +0 and the KP line (field pak table 0) at +6; no record shows line 35, "None". The
// field pak's handle is at 0x08B834F4 (the panel's text came from it, read on the disc).
static bool MsgLine(uint32_t tbl, int msg, char* out, size_t cap, size_t* shown);
static uint32_t PakTable(uint32_t handle, uint32_t t);
static const uint32_t GW_CTX = 0x08B82520u, GW_REC = 0x14u, GW_FIRST = 0x90u, GW_MAX = 1024u;
static const uint32_t KPC_HOLDER = 0x089D7380u, KPC_TABLE = 0x089D7384u, FIELD_PAK = 0x08B834F4u;
static const int KPC_NONE = 35, PAK_KP = 0, PAK_WORDS = 2, PAK_GATES = 4, WORD_ON = 21, WORD_OFF = 22;
static uint32_t KeyedRecord(uint32_t first, uint32_t n, int key)
{
    if (n > GW_MAX) return 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t r = first + GW_REC * i;
        if ((int16_t) g_host->read16(g_host->ctx, r) == key) return r;
    }
    return 0;
}
static uint32_t GateRecord(int key)
{
    if (u32(GW_CTX) != 1u) return 0;   // FieldGates passes open gates only (key >= 0)
    uint32_t t = u32(GW_CTX + 0x0Cu);
    return FieldPtr(t) ? KeyedRecord(t + GW_FIRST, u32(t), key) : 0;
}
static bool GateName(int key, char* out, size_t cap)
{
    size_t shown;
    out[0] = 0;
    if (key < 0) return false;   // a region gate (addendum 174) has no name record
    uint32_t r = GateRecord(key);
    return r && MsgLine(PakTable(u32(FIELD_PAK), PAK_GATES), (int16_t) g_host->read16(g_host->ctx, r + 8u), out, cap, &shown);
}
// The panel as a line: "Gateway to Departure. KP Chance: Win battle. Rules: Disabled.
// Skills: Enabled." False when the gate has no record or its name can't be read.
static bool GatePanel(int key, char* out, size_t cap)
{
    char name[96], kp[96], on[32], off[32];
    if (!GateName(key, name, sizeof name)) return false;
    uint32_t r = GateRecord(key), pak = u32(FIELD_PAK), c = u32(KPC_HOLDER), t = u32(KPC_TABLE);
    int line = KPC_NONE;
    if (FieldPtr(c) && FieldPtr(t)) {
        uint32_t k = KeyedRecord(t, u32(c + 8u), (int16_t) g_host->read16(g_host->ctx, r + 6u));
        if (k) line = (int16_t) g_host->read16(g_host->ctx, k + 6u);
    }
    size_t shown;
    uint32_t words = PakTable(pak, PAK_WORDS);
    if (!MsgLine(PakTable(pak, PAK_KP), line, kp, sizeof kp, &shown)) return false;
    if (!MsgLine(words, WORD_ON, on, sizeof on, &shown) || !MsgLine(words, WORD_OFF, off, sizeof off, &shown)) return false;
    uint32_t bits = g_host->read16(g_host->ctx, r + 0x0Au);
    snprintf(out, cap, "%s. KP Chance: %s. Rules: %s. Skills: %s.", name, kp, bits & 2u ? off : on, bits & 1u ? off : on);
    return true;
}
// The panel comes up within about 4 units of the gate and goes by 12 (measured on the disc,
// addendum 83); it is spoken once on coming within GW_NEAR of the nearest open gate, and
// again only after walking past GW_FAR or reaching another gate.
static const float GW_NEAR = 4.0f, GW_FAR = 6.0f;
static int g_gwSaid = -1;
// The gateway's title card ("Gateway to Departure" on black, addendum 86) is drawn from
// text the board pak had already laid out, and the field's gate records are gone by the
// time it shows (ctrl state 2 -> 5 -> 19 -> 20 on Cross at the gate). So the name of the
// gate the player stands at is kept while she is within GW_NEAR of it, and spoken when
// the board's state 20 comes up within GW_ENTRY_FRAMES of the last time she stood there.
static int BoardCtrlState(void);
static const uint32_t GW_ENTRY_FRAMES = 300u;
static uint32_t g_gwNearAt = 0;
static char g_gwNearName[96] = "";
static void GatePanelFrame(void)
{
    float x, y, z; int cx, cy;
    FieldGate g;
    if (!FieldPose(&x, &y, &z, &cx, &cy)) { g_gwSaid = -1; return; }
    if (FieldGates(x, z, &g, 1) < 1 || g.dist > GW_FAR) { g_gwSaid = -1; g_gwNearName[0] = 0; return; }
    if (g.dist <= GW_NEAR) {
        if (GateName(g.key, g_gwNearName, sizeof g_gwNearName)) g_gwNearAt = g_frameNo;   // a miss empties it
    }
    if (g.dist > GW_NEAR || g.key == g_gwSaid) return;
    char line[320];
    if (!GatePanel(g.key, line, sizeof line)) return;
    g_gwSaid = g.key;
    SayLine(line, oga::Priority::Normal);
}

static void TitleCardFrame(void)
{
    if (!g_gwNearName[0]) return;
    if (g_frameNo - g_gwNearAt > GW_ENTRY_FRAMES) { g_gwNearName[0] = 0; return; }
    if (FieldPlayer() || BoardCtrlState() != 20) return;
    char line[112];
    snprintf(line, sizeof line, "%s.", g_gwNearName);
    g_gwNearName[0] = 0;
    SayLine(line, oga::Priority::Normal);
}

// The map screen (Select on the field) is ctrl state 14 with the player still loaded; its
// only words are the field pak's table 7 line 1, "Back" and the Circle icon (the table's
// other lines are the destinations of a later teleport, not seen on this save).
static const int CTRL_MAP = 14, PAK_MAP = 7, MAP_BACK = 1;
static bool g_mapSaid = false;
static bool MapLine(char* out, size_t cap)
{
    char back[64];
    size_t shown;
    if (BoardCtrlState() != CTRL_MAP || !FieldPlayer()) return false;
    if (!MsgLine(PakTable(u32(FIELD_PAK), PAK_MAP), MAP_BACK, back, sizeof back, &shown) || !back[0]) return false;
    snprintf(out, cap, "Map. %s.", back);
    return true;
}
static void MapFrame(void)
{
    char line[96];
    if (!MapLine(line, sizeof line)) { g_mapSaid = false; return; }
    if (g_mapSaid) return;
    g_mapSaid = true;
    SayLine(line, oga::Priority::Normal);
}

// The talk prompt (addendum 88): while the Cross icon floats over someone she can talk to,
// the controller's 0x08B833A0 holds the icon's sprite and 0x08B833A4 the person's object;
// both read 0 at a gateway and while a talk box is up. The object's model name is the
// string at +0x4CC ("p_for110_w" is Kain), and the field pak's table 1 holds the names.
// Codes run by series (one = I .. ten = X, gst = guests, org = Chaos) with 100 and 200 the
// first game's hero and villain; the 012 newcomers are 110 and fiv210. Only codes whose
// name was read beside the model on the disc or follows the series pattern are named.
static const uint32_t TALK_ICON = 0x08B833A0u, TALK_TARGET = 0x08B833A4u, NPC_MODEL = 0x4CCu;
static const int PAK_NAMES = 1;
struct ModelName { const char code[7]; int line; };
static const ModelName kModelNames[] = {
    {"one100", 0}, {"one200", 1}, {"two100", 2}, {"two200", 3}, {"thr100", 4}, {"thr200", 5},
    {"for100", 6}, {"for200", 7}, {"fiv100", 8}, {"fiv200", 9}, {"six100", 10}, {"six200", 11},
    {"sev100", 12}, {"sev200", 13}, {"eht100", 14}, {"eht200", 15}, {"nin100", 16}, {"nin200", 17},
    {"ten100", 18}, {"ten200", 19}, {"org200", 20}, {"gst100", 21}, {"gst200", 22},
    {"for110", 45}, {"sev110", 46}, {"eht110", 47}, {"ten110", 48}, {"gst130", 50}, {"fiv210", 52},
};
static uint32_t TalkTarget(void)   // the object the Cross prompt is over, 0 if none
{
    if (!FieldPlayer() || !RamPtr(u32(TALK_ICON))) return 0;
    uint32_t t = u32(TALK_TARGET);
    return RamPtr(t) && !(t & 3u) ? t : 0;
}
static bool TalkName(uint32_t obj, char* out, size_t cap)
{
    char s[12];
    for (uint32_t i = 0; i < sizeof s; i++) s[i] = (char) g_host->read8(g_host->ctx, obj + NPC_MODEL + i);
    if (s[0] != 'p' || s[1] != '_' || (s[8] != 0 && s[8] != '_')) return false;
    for (const ModelName& m : kModelNames) {
        if (memcmp(s + 2, m.code, 6)) continue;
        size_t shown;
        return MsgLine(PakTable(u32(FIELD_PAK), PAK_NAMES), m.line, out, cap, &shown) && out[0];
    }
    return false;
}
static bool TalkPromptLine(char* out, size_t cap)
{
    uint32_t t = TalkTarget();
    if (!t) return false;
    char name[64];
    if (TalkName(t, name, sizeof name)) snprintf(out, cap, "Talk to %s: Cross.", name);
    else snprintf(out, cap, "Talk: Cross.");
    return true;
}
// Spoken when the prompt comes up over someone new. A talk box clears the prompt, so the
// person is kept while one is up and the prompt that comes back after it stays quiet. On the
// disc the prompt went 8 frames before the box opened and came back 2 frames after it shut,
// so only half a second with neither (she walked away) lets the next approach speak again.
static const uint32_t TALK_REARM = 30u;
static uint32_t g_talkSaid = 0, g_talkGone = 0;
static float g_talkX = 0, g_talkZ = 0;
static void TalkPromptFrame(void)
{
    uint32_t t = TalkTarget();
    if (!t) {
        if (TalkLive()) g_talkGone = 0;
        else if (++g_talkGone >= TALK_REARM) {
            // Re-arm only after she has walked away from where the prompt was spoken. A
            // follower assistant's prompt flickers off for a moment as it walks, and a bare
            // time re-arm made "Talk to Cloud: Cross." repeat every few seconds in place
            // (measured on Chapter 3's field with Cloud following).
            if (g_talkSaid) {
                uint32_t pl = FieldPlayer();
                if (!pl) { g_talkSaid = 0; }
                else {
                    float dx = f32at(pl + PL_OFF_X) - g_talkX, dz = f32at(pl + PL_OFF_Z) - g_talkZ;
                    if (dx < 0) dx = -dx;
                    if (dz < 0) dz = -dz;
                    if (dx > 2.0f || dz > 2.0f) g_talkSaid = 0;
                }
            }
        }
        return;
    }
    g_talkGone = 0;
    char line[96];
    if (t == g_talkSaid || !TalkPromptLine(line, sizeof line)) return;
    g_talkSaid = t;
    { uint32_t pl = FieldPlayer(); if (pl) { g_talkX = f32at(pl + PL_OFF_X); g_talkZ = f32at(pl + PL_OFF_Z); } }
    SayLine(line, oga::Priority::Normal);
}

// Wall bumps (addendum 89): the game's stick reading on the field is four floats at
// 0x08C15BB0 (x, y, then at +0xC how hard it is pushed, 0 when centred: 1.0 at full tilt,
// 0.564 at 0.9, nothing under that on the disc). She only walks in ctrl state 2: a talk box
// is 3 and the map 14, and both leave the reading set while she stands still. Her position
// moves every other frame, 0.28 units at full tilt; pushed into the water's edge it crept
// 0.0098. So a push that moves her less than 0.1 units over 4 frames is a wall, sounded
// (CueSnapshot::wall_bump) when it starts and each half second it lasts.
static const uint32_t FIELD_STICK = 0x08C15BB0u, STICK_PUSH = 0x0Cu;
static const int CTRL_WALK = 2, BUMP_WINDOW = 4, BUMP_REPEAT = 30;
static const float BUMP_MOVE = 0.1f, STICK_MIN = 0.1f;
static float g_bumpX[BUMP_WINDOW], g_bumpZ[BUMP_WINDOW];
static int g_bumpPush = 0, g_bumpStuck = 0;
static bool g_pendBump = false;
static void WallBumpFrame(void)
{
    uint32_t pl = FieldPlayer();
    float push = f32at(FIELD_STICK + STICK_PUSH);
    if (!pl || BoardCtrlState() != CTRL_WALK || TalkLive() || !(push >= STICK_MIN && push <= 2.0f)) {
        g_bumpPush = g_bumpStuck = 0;
        return;
    }
    float x, y, z; int cx, cy;
    if (!FieldPose(&x, &y, &z, &cx, &cy)) { g_bumpPush = g_bumpStuck = 0; return; }
    int slot = g_bumpPush % BUMP_WINDOW;
    bool full = g_bumpPush >= BUMP_WINDOW;   // the slot holds her position 4 frames ago
    float dx = x - g_bumpX[slot], dz = z - g_bumpZ[slot];
    g_bumpX[slot] = x; g_bumpZ[slot] = z;
    if (g_bumpPush < 1000000) g_bumpPush++;
    if (!full) return;
    if (dx * dx + dz * dz >= BUMP_MOVE * BUMP_MOVE) { g_bumpStuck = 0; return; }
    if (g_bumpStuck == 0) g_pendBump = true;
    if (++g_bumpStuck >= BUMP_REPEAT) g_bumpStuck = 0;
}

// Obstacles ahead on the walking line: a non-ground face (wall, mountain, cliff face or
// water) or a gap in the mesh within a few steps of where she is walking, said once per
// approach, separately from the wall-bump thud (which only sounds once she is already
// stuck). The walking direction is her own recent motion, so camera turns don't confuse it;
// a ground cell more than GROUND_STEP away in height is a cliff, and leaving the mesh's
// bounds is the map edge. Silent with no readable mesh.
static const float AHEAD_RANGE = 4.0f, AHEAD_STEP = 0.5f;
static float g_aheadX[BUMP_WINDOW], g_aheadZ[BUMP_WINDOW];
static int g_aheadPush = 0, g_aheadKind = 0;
static bool g_aheadSaid = false;
static void ObstacleAheadFrame(void)
{
    uint32_t pl = FieldPlayer();
    if (!pl || BoardCtrlState() != CTRL_WALK || TalkLive() || !g_pose.trusted) { g_aheadSaid = false; g_aheadKind = 0; return; }
    float x, y, z; int cx, cy;
    if (!FieldPose(&x, &y, &z, &cx, &cy) || !g_pose.trusted) { g_aheadSaid = false; g_aheadKind = 0; return; }
    int slot = g_aheadPush % BUMP_WINDOW;
    bool full = g_aheadPush >= BUMP_WINDOW;
    float dx = x - g_aheadX[slot], dz = z - g_aheadZ[slot];
    g_aheadX[slot] = x; g_aheadZ[slot] = z;
    if (g_aheadPush < 1000000) g_aheadPush++;
    if (!full) return;
    if (sqrtf(dx * dx + dz * dz) < 0.4f) { g_aheadSaid = false; g_aheadKind = 0; return; }
    float ang = atan2f(dz, dx);
    uint32_t wo = FieldWorld();
    if (!wo || !WalkGrid(wo)) { g_aheadSaid = false; g_aheadKind = 0; return; }
    int hitKind = 0;
    for (float d = 0.5f; d <= AHEAD_RANGE && !hitKind; d += AHEAD_STEP) {
        int i = (int) floorf(x + cosf(ang) * d - g_walkX0), k = (int) floorf(z + sinf(ang) * d - g_walkZ0);
        if (i < 0 || k < 0 || i >= g_walkW || k >= g_walkH) { hitKind = 3; break; }
        int c = k * g_walkW + i;
        if (!g_walk[c]) { hitKind = 1; break; }
        bool near = false;
        for (uint8_t j = 0; j < g_walk[c] && !near; j++) near = fabsf(g_walkY[c * WALK_TIERS + j] - y) <= GROUND_STEP;
        if (!near) hitKind = 2;
    }
    if (!hitKind) { g_aheadSaid = false; g_aheadKind = 0; return; }
    if (g_aheadSaid && g_aheadKind == hitKind) return;
    g_aheadSaid = true; g_aheadKind = hitKind;
    SayLine(hitKind == 1 ? "Wall ahead." : hitKind == 2 ? "Cliff ahead." : "Map edge ahead.", oga::Priority::Normal);
}

static void SayField(bool high)
{
    float x, y, z; int cx, cy;
    if (!FieldPose(&x, &y, &z, &cx, &cy)) {
        SayLine("Not on the field.", high ? oga::Priority::High : oga::Priority::Normal);
        return;
    }
    char line[512];
    if (!g_pose.trusted) {
        snprintf(line, sizeof line, "On the field. Position not updating; last known %d, %d.", (int) x, (int) z);
        SayLine(line, high ? oga::Priority::High : oga::Priority::Normal);
        return;
    }
    int len = snprintf(line, sizeof line, "On the field. Position %d, %d.", (int) x, (int) z);
    FieldGate g[GATE_MAX];
    int n = FieldGates(x, z, g, (int) GATE_MAX);
    // With the ground read (addendum 128), each gateway's way on foot, the nearest that way
    // first; those it can't reach after them, nearest first.
    FieldRoute rt[GATE_MAX];
    bool reach[GATE_MAX];
    uint32_t wo = FieldWorld();
    bool routes = n > 0 && wo && WalkGrid(wo) && WalkSearchCached(x, z);
    for (int i = 0; i < n; i++) reach[i] = routes && WalkRoute(x, z, g[i].x, g[i].z, &rt[i]);
    if (routes)
        for (int i = 1; i < n; i++)
            for (int j = i; j > 0; j--) {
                bool swap = reach[j] && (!reach[j - 1] || rt[j].len < rt[j - 1].len);
                if (!swap) break;
                FieldGate tg = g[j]; g[j] = g[j - 1]; g[j - 1] = tg;
                FieldRoute tr = rt[j]; rt[j] = rt[j - 1]; rt[j - 1] = tr;
                bool tb = reach[j]; reach[j] = reach[j - 1]; reach[j - 1] = tb;
            }
    if (n > 3) n = 3;
    float cam = 0.0f;
    bool dir = FieldHeading(&cam);
    char names[3][96];
    bool named = false;
    for (int i = 0; i < n; i++) named |= GateName(g[i].key, names[i], sizeof names[i]);
    for (int i = 0; i < n && len > 0 && (size_t) len < sizeof line; i++) {
        const char* lead = i ? (named || routes ? "; " : ", ") : n > 1 ? " Gateways: " : " Gateway: ";
        size_t room = sizeof line - (size_t) len;
        if (reach[i] && rt[i].bend)
            len += snprintf(line + len, room, "%s%s%s%d units on foot: %s%s%d units, then %s", lead, names[i], names[i][0] ? ", " : "",
                            (int) (rt[i].len + 0.5f), dir ? FieldSide(rt[i].ang - cam) : "", dir ? " " : "", (int) (rt[i].leg + 0.5f), FieldTurn(rt[i].turn));
        else
            len += snprintf(line + len, room, "%s%s%s%d units%s%s%s", lead, names[i], names[i][0] ? ", " : "",
                            (int) ((reach[i] ? rt[i].len : g[i].dist) + 0.5f), dir ? " " : "", dir ? FieldSide((reach[i] ? rt[i].ang : g[i].ang) - cam) : "",
                            routes && !reach[i] ? ", no way on foot" : "");
    }
    if (n && len > 0 && (size_t) len < sizeof line - 1) { line[len++] = '.'; line[len] = 0; }
    // Interactables: the nearest light-orb spawn points (pint list 0, KIND 2), the way the
    // gateways are covered. Consumed state is not in this table, so these are spawn points.
    FieldOrb orbs[ORB_CAP];
    int no = FieldOrbs(x, z, orbs, ORB_CAP);
    if (no > ORB_SHOW) no = ORB_SHOW;
    for (int i = 0; i < no && len > 0 && (size_t) len < sizeof line; i++) {
        size_t room = sizeof line - (size_t) len;
        len += snprintf(line + len, room, "%s%d units%s%s", i ? ", " : " Orbs: ", (int) (orbs[i].dist + 0.5f),
                        dir ? " " : "", dir ? FieldSide(orbs[i].ang - cam) : "");
    }
    if (no && len > 0 && (size_t) len < sizeof line - 1) { line[len++] = '.'; line[len] = 0; }
    char talk[96];
    if (len > 0 && (size_t) len < sizeof line && TalkPromptLine(talk, sizeof talk))
        snprintf(line + len, sizeof line - (size_t) len, " %s", talk);
    SayLine(line, high ? oga::Priority::High : oga::Priority::Normal);
    (void) cx; (void) cy;   // +0x38/+0x40 are NOT map cells (never changed over a wide roam) - not spoken
}


// ---- Gateway board reader (RUNTIME-CONFIRMED, sessions 8-14) ----
// Board mode is ctrl state 20 (controller chain as the field: *(0x089D83D8) -> ctrl,
// state u32 at ctrl+0x68) for boards entered from the field, and state 21 for boards
// entered from the chapter shell (session 13: Chapter 1's Crescent Lake board plays
// at 21). The chapter-select shell is ALSO state 21, so the state alone never turns
// the reader on: the board cells must agree with each other -- the board manager's
// current-record pointer (0x095D123C) must equal the record implied by the grid byte
// (0x08B82A24) -- during the entry transition the pointer is still 0 while the grid
// byte already holds its init value, and in the chapter shell the pointer is
// 0xFFFFFFFF (both measured). Anything else fails closed and silent.
//   current disc: grid id u32 at 0x08B82A24 (10*(row+2)+col on a virtual 10-wide grid)
//   disc records: 0x08B82A30 + 8*grid (exists flag + object pointer); the first
//     60 records were the session-10 characterisation, but sessions 25 and 35
//     measured live records at grids 60-64 (Encounters and Treason, Seasonless,
//     Chapter 3's first gateway, North Melmond, Southern Shrine), so every scan
//     below runs to grid 70.
//     the set of existing grids is the board's fingerprint (session 13: boards are
//     told apart by their disc-table fingerprint, not by an identity cell)
//   disc objects: 0x095CD570 + 0x40*grid, board X float at +0x00, Z at +0x08
//   Engage prompt target: focus pointer at 0x095CD410 -- the target disc's record while
//     a prompt is up, her own disc's record at rest. At rest it can lag one engagement
//     behind (session 10), so prompts are announced on the CHANGE to a prompt disc,
//     never level-triggered.
//   Scan Mode cursor: record pointer at 0x095CD41C, 0xFFFFFFFF when not scanning.
// A board whose fingerprint matches a known table (the gateways tabled
// below, Chapters 1-6) is announced from it. An unknown
// board is announced GENERICALLY from the live disc data -- current disc and
// coordinate-adjacent neighbours by grid id, no piece names, no prompts -- because
// piece presence is not in a cell and an unverified name would be an invention.
// Piece presence is not in a cell on known boards either: a consumed piece (chest
// looted, Kain recruited, a manikin defeated) is read from its piece record instead
// (BoardPieceUsed), so arrival and scan lines call its disc empty. Prompts never
// target it -- a consumed piece raises no prompt.
// KP and Gil ARE readable (sessions 13-14) and are announced on CHANGE only:
//   Gil: u32 at 0x08BBFA00, mirrored at 0x08BBFA28 (the pair must agree; verified
//     50 -> 64 -> 78 across Chapter 1 battles, and 50 on the prologue board).
//   KP (the gateway gauge, not the banked total): a static holder chain --
//     *(0x089D65A8) is the gauge struct's base in the game's pointer table (the
//     twin slot 0x089D85BC must agree), and the gauge is the u32 at base+0x260.
//     Verified across 124 RAM dumps in two lineages (0/1/held-1/2 through Chapter
//     1's battles, 0 on the prologue board) and live in the harness. Sanity caps
//     keep transition garbage (one measured dump reads 0xFFFFFF9E there) silent.
// Baselines are taken silently when a board is identified and kept across the
// gate breaks a battle causes, so a win's deltas announce on the return to the
// board; they reset when the visit ends or a different board is identified.
static const uint32_t BOARD_GRID_ID = 0x08B82A24u;
static const uint32_t BOARD_MGR_CUR = 0x095D123Cu;
static const uint32_t BOARD_RECORDS = 0x08B82A30u;
static const uint32_t BOARD_OBJECTS = 0x095CD570u;
static const uint32_t BOARD_FOCUS = 0x095CD410u;
static const uint32_t BOARD_SCAN_PTR = 0x095CD41Cu;
static const uint32_t CTRL_STATE_OFF = 0x68u;
static const uint32_t KP_HOLDER = 0x089D65A8u;
static const uint32_t KP_HOLDER2 = 0x089D85BCu;
static const uint32_t KP_OFF = 0x260u;
static const uint32_t GIL_A = 0x08BBFA00u;
static const uint32_t GIL_B = 0x08BBFA28u;

enum BoardPiece : int { kPieceNone = 0, kPieceChest, kPieceKain, kPieceManikin, kPieceStigma,
                        kPieceReaper, kPieceFlash, kPieceLaguna, kPieceDragoon,
                        kPieceDragoon2, kPieceFlash6, kPieceFlashLunar, kPieceSkyPirate,
                        kPieceTifa, kPieceUnknown,
                        kPieceFlash2Wod, kPiecePirate6Ocs, kPieceDragoon2Wod, kPieceGirl2Os, kPieceDragoon2Os, kPiecePirate2Wod,
                        kPieceHarlequin5Os, kPieceWraith1Os, kPieceFlash5Wod, kPieceVision1Os, kPieceGunner1Os, kPiecePhantom3Ocs,
                        kPieceDespot1Os, kPieceSummoner1Os, kPieceDragoon3Ocs, kPieceGirl15, kPiecePirate11, kPieceHarlequin15,
                        kPieceFlash15, kPiecePirate15, kPieceHero13, kPieceSummoner13, kPiecePhantom23, kPieceVision11Lunar,
                        kPiecePhantom11Lunar, kPieceHero11Lunar, kPieceDespot6Dreams, kPieceSummoner11Lunar, kPiecePhantom6Dreams, kPieceHero6Wod,
                        kPieceDragoon3, kPieceGunner3, kPieceDespot7, kPieceFlash7, kPieceGirl13Os, kPiecePirate13Wod,
                        kPieceDragoon6Crystal, kPieceGunner13Dreams, kPiecePirate5Lunar90, kPieceDragoon5Lunar90, kPieceReaper15Os90, kPieceHarlequin2Wod90,
                        kPieceFlash2Wod90, kPieceHarlequin7Lunar90, kPiecePirate11Ocs90, kPiecePirate7Wod90, kPieceFlash11Ocs90, kPieceWraith5_90,
                        kPieceDragoon4_90, kPieceGunner1_90, kPieceFlash5_90, kPieceFlash1_90, kPieceHero1Rift90, kPieceSummoner1Rift90,
                        kPieceDespot3Ocs90, kPieceFlash3Dreams90, kPiecePhantom3Dreams90, kPiecePhantom11Wod90, kPiecePirate11Lunar90, kPieceWraith11Lunar90,
                        kPieceFlash6Dreams90, kPieceDragoon8_90, kPieceFlash8_90, kPiecePirate13_90, kPieceHero13_90, kPieceDespot13_90,
                        kPieceTree7Wod90, kPieceFlash7Crystal90, kPieceDragoon7Crystal90, kPieceFlash3Ultimecia90, kPieceGunner6Crystal90, kPieceTree13Wod90,
                        kPieceFlash13Ultimecia90, kPieceTerra, kPieceVaan, kPieceJecht, kPieceZidane, kPieceFirion,
                        kPieceSummonstone, kPiecePotion, kPieceWarriorOfLight,
                        kPieceDragoon1Ultimecia90, kPieceWraith4Pandaemonium90, kPieceFlash4Pandaemonium90, kPieceVision4Ocs90, kPieceDespot1Ocs90,
                        kPieceBrawler13, kPiecePartyFlashStalwart, kPiecePartyDragoonStalwart,
                        kPieceArtWitch18, kPieceArtParty3, kPieceArtFlash24,
                        kPieceFor1Harlequin19, kPieceFor1Girl18, kPieceFor2Pirate19, kPieceFor2Wraith19,
                        kPieceInhBrawler13, kPieceInhHarlequin13, kPieceInhHarlequin19, kPieceInhParty3,
                        kPieceMeltingBrawler4, kPieceMeltingBrawler1, kPieceMeltingPirate1, kPieceMeltingSummoner4,
                        kPieceFrozenBrawler4Ocs, kPieceFrozenSummoner1Ocs, kPieceFrozenDragoon1Ult, kPieceFrozenFlash4Ocs,
                        kPieceFrozenTree16Ocs, kPieceFrozenBrawler4Rift,
                        kPieceSnow7Wraith7Kefka, kPieceSnow7Flash11Ocs, kPieceSnow7Summoner11Ocs, kPieceSnow7Despot11Rift, kPieceSnow7Gunner7Kefka,
                        kPieceRyu7Flash16Ocs, kPieceRyu7Dragoon11Ocs, kPieceRyu7Brawler11Panda,
                        kPieceRtSummoner24Dreams, kPieceRtGunner24Ult, kPieceRtGirl24Kefka, kPieceRtPirate24Bahamut, kPieceRtDragoon24Lunar,
                        kPieceLiHarlequin19Cradle, kPieceLiWitch24Crystal, kPieceLiStalwart24Rift, kPieceLiChampion35Rift,
                        kPiece13ProlFalseHero, kPiece13ProlFleetingFlash,
                        kPiece13C1CapThief5Ocs, kPiece13C1FleetingFlash8Pand, kPiece13C1FalseHero5Ocs, kPiece13C1CapThief8Pand,
                        kPiece13GgeDelusoryDragoon5Pand, kPiece13GgeImaginaryBrawler8Pand, kPiece13GgeEphemeralVision8Rift, kPiece13GgeImaginaryChampion5Pand,
                        kPiece13BtcDelusoryKnight9Ocs, kPiece13BtcEphemeralVision9Prima, kPiece13BtcImaginaryChampion15Prima, kPiece13BtcImaginarySoldier15Ocs,
                        kPiece13DrgDelusoryWarlock20Crystal, kPiece13DrgImaginarySoldier14Core, kPiece13DrgFallaciousWanderer14Crystal, kPiece13DrgPhantasmalHarlequin19Bahamut,
                        kPiece13GulgPirate14Ocs, kPiece13GulgReaper25Bahamut, kPiece13GulgGunner14Ocs, kPiece13GulgWraith19Bahamut, kPiece13GulgPotion,
                        kPiece13C2Knight9Ocs, kPiece13C2Summoner5Wod, kPiece13C2Wraith5Wod, kPiece13C2Youth9Ocs,
                        kPiece13C2FalseHero9Prima, kPiece13C2Harlequin5Prima, kPiece13C2Flash9Lunar, kPiece13C2Thief9Lunar,
                        kPiece13C2Champion18Lunar, kPiece13C2Gunner18Crystal, kPiece13C2Gunner13Lunar, kPiece13C2Soldier18Crystal,
                        kPiece13C2Thief13Dreams, kPiece13C2Stalwart13Dreams, kPiece13C2Harlequin24Prima, kPiece13C2Girl18Crystal,
                        kPiece13C2Wraith18Crystal, kPiece13C2Youth13Crystal, kPiece13C2Youth13CrystalB, kPiece13C2Stalwart18Crystal,
                        kPiece13C2Girl18CrystalW,
                        kPiece13C3Girl7Lunar, kPiece13C3Harlequin7SoS, kPiece13C3Youth4SoS, kPiece13C3Pirate4Lunar,
                        kPiece13C3Girl4Cradle, kPiece13C3Pirate4Wod, kPiece13C3Harlequin7Wod, kPiece13C3Dragoon7Cradle,
                        kPiece13C3SolLiegeman7Crystal, kPiece13C3SolKnight7Ocs, kPiece13C3SolChampion7Ocs,
                        kPiece13C3SolStalwart7Crystal, kPiece13C3SolWanderer7Crystal,
                        kPiece13C3MelWarlock9Ocs, kPiece13C3MelGirl14Empyreal, kPiece13C3MelHarlequin9Ocs,
                        kPiece13C3RyuBrawler14Pand, kPiece13C3RyuGunner14Empyreal, kPiece13C3RyuWraith22Rift,
                        kPiece13C3RyuPirate14Empyreal,
                        kPiece13C3TiGunner18Phantom, kPiece13C3TiHarlequin13Pand, kPiece13C3TiYouth18Phantom,
                        kPiece13C3TiReaper13Ocs,
                        kPiece13C3ClWitch18Ocs, kPiece13C3ClHarlequin13Phantom, kPiece13C3ClDragoon13Cradle,
                        kPiece13C3ClGirl18Phantom,
                        kPiece13C4FirstKnight3Empyreal, kPiece13C4FirstThief8Ocs,
                        kPiece13C4G1Knight8Ocs, kPiece13C4G1Soldier8Ocs, kPiece13C4G1Girl8Empyreal,
                        kPiece13C4FirstGunner3Core, kPiece13C4FirstFlash8Ocs,
                        kPiece13C4G1Youth8Empyreal,
                        kPiece13C4G2Phantom19Rift, kPiece13C4G2Harlequin14Pand,
                        kPiece13C4G2Champion14Pand, kPiece13C4G2Stalwart8Rift,
                        kPiece13C4G3Wraith21Kefka, kPiece13C4G3Knight8Kefka,
                        kPiece13C4G3Dragoon8Pand, kPiece13C4G3Summoner14Pand,
                        kPiece13C4G4Warlock11Lunar, kPiece13C4G4Dragoon18Dreams,
                        kPiece13C4G4Soldier11Dreams, kPiece13C4G4Champion18Lunar,
                        kPiece13C4G4Reaper23Dreams,
                        kPiece13C4G5Liegeman18Crystal, kPiece13C4G5Warlock18Train,
                        kPiece13C4G5Pirate11Train, kPiece13C4G5Knight11Os,
                        kPiece13C5F1Youth4Wod, kPiece13C5F1Phantom4Ocs,
                        kPiece13C5F1Vision4Wod, kPiece13C5F1Vision9Wod,
                        kPiece13C5G1Youth9Prima, kPiece13C5G1Vision4Prima,
                        kPiece13C5G1Soldier4Bahamut, kPiece13C5G1Vision9Bahamut,
                        kPiece13C5G2Phantom9Crystal, kPiece13C5G2Flash4Wod,
                        kPiece13C5G2Thief4Crystal, kPiece13C5G2Vision9Bahamut,
                        kPiece13C5G2Thief9Wod,
                        kPiece13C5G3Summoner16Crystal, kPiece13C5G3Dragoon16Crystal,
                        kPiece13C5G3Phantom16Prima, kPiece13C5G3Summoner10Crystal,
                        kPiece13C5G3Warlock10Prima,
                        kPiece13C5G4Brawler16Dreams, kPiece13C5G4Tree25Dreams,
                        kPiece13C5G4Knight16Core, kPiece13C5G4Wraith10Core,
                        kPiece13C5G5Phantom10Os, kPiece13C5G5Thief19Os,
                        kPiece13C5G5Summoner10Dreams, kPiece13C5G5Wraith26Dreams,
                        kPiece13C5G6Thief16Crystal, kPiece13C5G6Thief16Pand,
                        kPiece13C5G6Pirate16Pand, kPiece13C5G6Summoner10Crystal,
                        kPiece13C5G6Thief10Crystal,
                        kPiece13C5G7Stalwart19Kefka, kPiece13C5G7Brawler10Kefka,
                        kPiece13C5G7Stalwart10Crystal, kPiece13C5G7Liegeman10Crystal,
                        kPiece13C5G7Vision19Crystal,
                        kPiece13C6B1Liegeman12Pand, kPiece13C6B1Hero7PandTop,
                        kPiece13C6B1Liegeman7Pand, kPiece13C6B1Flash7PandTop,
                        kPiece13C6LakeWanderer12Crystal, kPiece13C6LakePhantom12Lunar,
                        kPiece13C6LakeSummoner12Lunar, kPiece13C6LakeSoldier7Crystal,
                        kPiece13C6LakeJecht14Lunar,
                        kPiece13C6HDPirate12Crystal, kPiece13C6HDWitch12Lunar,
                        kPiece13C6HDDespot12Kefka, kPiece13C6HDDragoon7Pand,
                        kPiece13C6HDChampion21Crystal,
                        kPiece13C6EncTree11Wod, kPiece13C6EncGirl18Crystal,
                        kPiece13C6EncGirl11Crystal, kPiece13C6EncDespot18Crystal,
                        kPiece13C6EncUltimecia20Wod,
                        kPiece13C7B1Thief12Crystal, kPiece13C7B1Witch6Crystal,
                        kPiece13C7B1Lion6Os,
                        kPiece13C6GWdragoon11Pt, kPiece13C6GWreaper18Pt,
                        kPiece13C6GWwanderer18Os, kPiece13C6GWyouth18Os,
                        kPiece13C6WailsWanderer18Oc, kPiece13C6WailsWarlock18Oc,
                        kPiece13C6WailsStalwart18Pt, kPiece13C6WailsWarlock11Pt,
                        kPiece13C6WailsEmperor22Pand,
                        kPiece13C7NMSummoner6Os, kPiece13C7NMLiegeman12Rift,
                        kPiece13C7NMTree6Prima, kPiece13C7NMGunner12Prima,
                        kPiece13C7EMLion12Old, kPiece13C7EMBrawler12Rift,
                        kPiece13C7EMBrawler6Old, kPiece13C7EMWanderer6Old,
                        kPiece13C7EMReaper6Rift, kPiece13C7EMKuja17Rift,
                        kPiece13C7FSStalwart12Os, kPiece13C7FSWitch12Os,
                        kPiece13C7FSWanderer6PandTop, kPiece13C7FSPirate6PandTop,
                        kPiece13C7FTFalseHero13Core, kPiece13C7FTLion19PandTop,
                        kPiece13C7FTFlash13Wod, kPiece13C7FTDespot24Wod,
                        kPiece13C7NLHarlequin13Uc, kPiece13C7NLWanderer13Uc,
                        kPiece13C7NLWitch19Prima, kPiece13C7NLHero19Prima,
                        kPiece13C7SLGunner19Prima, kPiece13C7SLWitch13Prima,
                        kPiece13C7SLWanderer13Uc, kPiece13C7SLHarlequin13Uc,
                        kPiece13C7SLLiegeman19Prima,
                        // Scenario 013 Epilogue "Conclusion of the Cycle" (live 2026-12-29):
                        // To a Foreign World, Gateway of Artificial Life, Inherited Memories and
                        // Confinement and Flight. The first three share a disc fingerprint with
                        // the 012 Epilogue's boards (the 012 table's piece prompts were spoken on
                        // them: e.g. "Fleeting Flash" on the 013 Artificial Life board's chest
                        // disc 35), so these defs are identified by piece model too and listed
                        // before the 012 ones.
                        kPieceEpi13B1Tree18, kPieceEpi13B1Wraith23,
                        kPieceEpi13B2Reaper24, kPieceEpi13B2Witch28,
                        kPieceEpi13B3Pt1, kPieceEpi13B3Summoner28, kPieceEpi13B3Wraith38,
                        kPieceEpi13B4Wraith31, kPieceEpi13B4Girl37, kPieceEpi13B4Wanderer37,
                        kPieceEpi13B4Warlock41,
                        // Main Scenario 013 Chapter 8 "Trust" (live 2026-12-29): Gateway to a
                        // Micro Desert, Gateway of Trials, and the Chapter 8 Southern Lufenia
                        // Gateway.
                        kPiece13C8B1Wanderer12Lunar, kPiece13C8B1Pirate6Pand, kPiece13C8B1Thief6Pand,
                        kPiece13C8GTThief6PandTop, kPiece13C8GTWanderer12PandTop,
                        kPiece13C8GTReaper12Os, kPiece13C8GTKnight6Os, kPiece13C8GTWanderer6Os,
                        kPiece13C8SLThief9Uc, kPiece13C8SLDespot9Pand,
                        kPiece13C8SLReaper14PandTop, kPiece13C8SLLion14PandTop,
                        kPiece13C8SLWanderer14Old,
                        // Main Scenario 013 Chapter 8 "Trust": Ryukahn Gateway (live 2026-12-30;
                        // the optional blue gateway on the map the post-Garland pocket's region
                        // gate leads to). The board's prompt panel read "Ryukahn Gateway. KP
                        // Chance: BRV Break within 60 sec. Rules: Enabled. Skills: Enabled."
                        kPiece13C8RyuFlash14Pand, kPiece13C8RyuKnight9Kefka, kPiece13C8RyuThief9Uc,
                        kPiece13C8RyuYouth14Old, kPiece13C8RyuSquall,
                        // Scenario 013 Epilogue, the final four gateways (live 2026-12-30):
                        // Gateway of Infernos (island 8), Pervasive Sorrow (island 6),
                        // Solitary Salvation (island 5) and Edge of Discord (island 3).
                        kPieceEpi13InfPhantom37, kPieceEpi13InfReaper31, kPieceEpi13InfTree42,
                        kPieceEpi13InfYouth37, kPieceEpi13InfKnight37, kPieceEpi13InfGolbez39,
                        kPieceEpi13PsWitch31, kPieceEpi13PsLiegeman37, kPieceEpi13PsHarlequin44,
                        kPieceEpi13PsHero37, kPieceEpi13PsEmperor45,
                        kPieceEpi13SsDespot37, kPieceEpi13SsPhantom46, kPieceEpi13SsChampion46,
                        kPieceEpi13SsReaper46, kPieceEpi13SsGarland48,
                        // Edge of Discord (island 3), three floors: floor 1 and 2 end on a
                        // Stigma of Chaos that moves to the next floor; floor 3 is Chaos.
                        kPieceEpi13Ed1Hero41, kPieceEpi13Ed1Summoner40, kPieceEpi13Ed1Liegeman41,
                        kPieceEpi13Ed1Flash39, kPieceEpi13StigmaNext,
                        kPieceEpi13Ed2Lion43, kPieceEpi13Ed2Thief43, kPieceEpi13Ed2Liegeman41,
                        kPieceEpi13Ed2Soldier43, kPieceEpi13Ed2Knight42, kPieceEpi13Ed2Dragoon39,
                        // Main Scenario 013 Chapter 8 "Trust" after the post-Garland Land of
                        // Discord field (live 2026-12-30): Gateway of the Great Will (18 discs,
                        // entry 40, Stigma 4) and Inherited Memories (20 discs, entry 43,
                        // Stigma 0, Kuja Lv 22 boss on the Stigma).
                        kPiece13C8GWTree9Dreams, kPiece13C8GWGunner14Empyreal,
                        kPiece13C8GWReaper14Wod, kPiece13C8GWBrawler14Empyreal,
                        kPiece13C8GWWitch24Wod,
                        kPiece13C8IMWraith18Empyreal, kPiece13C8IMReaper14Empyreal,
                        kPiece13C8IMTree18Empyreal, kPiece13C8IMKnight14Crystal,
                        kPiece13C8IMFlash18Crystal,
                        // Main Scenario 013 Chapter 9 "A Treasure Hunt" first board (live
                        // 2026-12-30, from the chapter opening).
                        kPiece13C9B1Summoner13Kefka, kPiece13C9B1Flash7Orphan,
                        kPiece13C9B1Wanderer7Kefka,
                        // Main Scenario 013 Chapter 9 "A Treasure Hunt": Confinement and Flight
                        // (live 2026-12-30).
                        kPiece13C9ConfChampion13Crystal, kPiece13C9ConfBrawler7Kefka,
                        kPiece13C9ConfTree7Dreams, kPiece13C9ConfKnight13Orphan,
                        // Main Scenario 013 Chapter 9 "A Treasure Hunt": Gateway of Sullen Eyes
                        // (live 2026-12-30).
                        kPiece13C9SlTree7Planet, kPiece13C9SlGirl13Crystal,
                        kPiece13C9SlWarlock7Pand, kPiece13C9SlSoldier13Pand,
                        // Main Scenario 013 Chapter 9 "A Treasure Hunt": Inherited Memories
                        // (live 2026-12-30).
                        kPiece13C9IMReaper12Lunar, kPiece13C9IMThief12PandTop,
                        kPiece13C9IMWanderer17PandTop, kPiece13C9IMLiegeman17Bahamut,
                        // Main Scenario 013 Chapter 9 "A Treasure Hunt": Gateway of the Great
                        // Will (live 2026-12-31, from the warp after Inherited Memories).
                        kPiece13C9GWTree17Rift, kPiece13C9GWThief12Orphan,
                        kPiece13C9GWGirl12PandTop,
                        // Main Scenario 013 Chapter 9 "A Treasure Hunt": Ryukahn Gateway (live
                        // 2026-12-31, reached on foot across the mainland after the
                        // post-Great-Will crossing).
                        kPiece13C9RyuGirl12Rift, kPiece13C9RyuChampion17Bahamut,
                        kPiece13C9RyuWraith17Crystal, kPiece13C9RyuTree17Bahamut,
                        kPiece13C9RyuWarlock12Uc,
                        // Main Scenario 013 Chapter 9 "A Treasure Hunt": Gateway of Artificial
                        // Life (live 2026-12-31, the chapter's Exdeath finale).
                        kPiece13C9ArtChampion16Rift, kPiece13C9ArtWarlock16Orphan,
                        kPiece13C9ArtStalwart28Crystal, kPiece13C9ArtWarlock22Orphan,
                        kPiece13C9ArtStalwart22PandTop, kPiece13C9ArtExdeath25Rift,
                        // Main Scenario 013 Chapter 10 "Champions of Her Will" (live 2026-12-30):
                        // chapter-opening board.
                        kPiece13Ch10B1Stalwart13Ocs, kPiece13Ch10B1Stalwart7Ocs,
                        kPiece13Ch10B1Hero7Ocs, kPiece13Ch10B1Warlock7Ocs,
                        kPiece13Ch10B1Garland17Ocs,
                        // Gateway of the Damned.
                        kPiece13Ch10G2Reaper13PandTop, kPiece13Ch10G2Witch7Ocs,
                        kPiece13Ch10G2Stalwart7PandTop, kPiece13Ch10G2Lion13Ocs,
                        kPiece13Ch10G2Sephiroth17Planet,
                        // Southern Lufenia Gateway.
                        kPiece13Ch10SlPhantom7Ulti, kPiece13Ch10SlWitch7Dreams,
                        kPiece13Ch10SlDragoon13Dreams, kPiece13Ch10SlBrawler13Ocs,
                        kPiece13Ch10SlUltimecia19Ulti,
                        // Conquered Trials Gateway.
                        kPiece13Ch10CtHarlequin12Lunar, kPiece13Ch10CtDespot20Ulti,
                        kPiece13Ch10CtStalwart12Ulti, kPiece13Ch10CtWarlock27Lunar,
                        kPiece13Ch10CtWraith20Lunar,
                        // Conflicting Virtues.
                        kPiece13Ch10CvChampion20Orphan, kPiece13Ch10CvReaper12Orphan,
                        kPiece13Ch10CvStalwart14Train, kPiece13Ch10CvGirl20Orphan,
                        kPiece13Ch10CvDespot12Train, kPiece13Ch10CvEmperor24Pand,
                        // Pervasive Sorrow.
                        kPiece13Ch10PsStalwart20Ocs, kPiece13Ch10PsTree20Train,
                        kPiece13Ch10PsGunner20Orphan, kPiece13Ch10PsWraith20Orphan,
                        kPiece13Ch10PsGarland26Ocs,
                        // Scenario 000 (Confessions of the Creator), Gateway to Departure (live 2026-12-31).
                        kPieceS000Flash39Ocs, kPieceS000Pirate39Bahamut, kPieceS000Party3Rift51,
                        // Scenario 000, Gateway of Good and Evil (live 2026-12-31).
                        kPieceS000GgeTree51Rift, kPieceS000GgeWanderer42Rift, kPieceS000GgeYouth41Crystal,
                        kPieceS000GgeWraith50Wod, kPieceS000GgePhantom52Dreams, kPieceS000GgeDespot50Top,
                        kPieceS000GgeWitch52Ulti,
                        // Scenario 000, Beyond the Continent (live 2026-12-31).
                        kPieceS000BtcHarlequin51Kefka, kPieceS000BtcChampion51Core, kPieceS000BtcPhantom52Dreams,
                        kPieceS000BtcSoldier43Core, kPieceS000BtcThief43Prima, kPieceS000BtcReaper52Crystal,
                        // Scenario 000, Frozen Continent (live 2026-12-31).
                        kPieceS000FcHarlequin51Kefka, kPieceS000FcBrawler60Core, kPieceS000FcSummoner60Dreams,
                        kPieceS000FcDespot50Top,
                        // Scenario 000, Gateway of Melting Snows (live 2027-01-01).
                        kPieceS000MelWarlock50Tree51, kPieceS000MelWitch52Ulti,
                        kPieceS000MelYouth61Crystal,
                        // Scenario 000, Land of Discord's Gateway of Artificial Life (live 2027-01-01).
                        kPieceS000ArtHarlequin127Kefka, kPieceS000ArtThief124Prima,
                        kPieceS000ArtChampion127Core, kPieceS000ArtWitch127Ulti,
                        kPieceS000ArtTournament };
struct BoardPieceInfo { const char* name; const char* clause; const char* desc; const char* promptDesc; bool prompt; };
static const BoardPieceInfo kBoardPieces[487] = {
    { "", "", "", nullptr, false },
    { "Treasure Chest", "chest", "Contains helpful items", nullptr, true },
    { "Kain", "Kain", "Assist Character", nullptr, true },
    { "Enemy manikin", "enemy manikin", "", nullptr, false },
    { "Stigma of Chaos", "Stigma of Chaos", "Engaging this piece finishes the level", nullptr, true },
    // Chapter 1 battle pieces (session 13): the prompt adds the KP chance line the
    // board shows at its top-left; Scan Mode shows name, Lv and stage only.
    { "Capricious Reaper", "Capricious Reaper", "Lv 2. Battle stage: Old Chaos Shrine",
      "Lv 2. Battle stage: Old Chaos Shrine. KP chance: Win battle", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 2. Battle stage: Old Chaos Shrine",
      "Lv 2. Battle stage: Old Chaos Shrine. KP chance: Win battle", true },
    { "Laguna", "Laguna", "Assist Character", nullptr, true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 6. Battle stage: Order's Sanctuary",
      "Lv 6. Battle stage: Order's Sanctuary. KP chance: Win battle", true },
    // Sage's Path pieces (session 15's verified Scan pass; the battle prompts'
    // KP chance line is the one every measured battle prompt has shown).
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 2. Battle stage: Lunar Subterrane",
      "Lv 2. Battle stage: Lunar Subterrane. KP chance: Win battle", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 6. Battle stage: Order's Sanctuary",
      "Lv 6. Battle stage: Order's Sanctuary. KP chance: Win battle", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 2. Battle stage: Lunar Subterrane",
      "Lv 2. Battle stage: Lunar Subterrane. KP chance: Win battle", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 6. Battle stage: Order's Sanctuary",
      "Lv 6. Battle stage: Order's Sanctuary. KP chance: Win battle", true },
    { "Tifa", "Tifa", "Assist Character", nullptr, true },
    { "???", "???", "Engage this piece to find its true form", nullptr, true },
    // Boards of Chapters 1-6 (sessions 21-64, consolidated): every entry is a
    // piece as the game presented it -- prompt or Scan text. The KP chance is
    // per-board, so a foe identical in name, level and stage still needs its
    // own entry when its board's chance differs (the 90-suffixed entries are
    // the "Win within 90 seconds" boards). A description with no stage line
    // means the record never stated that piece's stage; none was invented.
    { "Fleeting Flash", "Fleeting Flash", "Lv 2. Battle stage: World of Darkness",
      "Lv 2. Battle stage: World of Darkness. KP chance: Win battle", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 6. Battle stage: Old Chaos Shrine",
      "Lv 6. Battle stage: Old Chaos Shrine. KP chance: Win battle", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 2. Battle stage: World of Darkness",
      "Lv 2. Battle stage: World of Darkness. KP chance: Win battle", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 2. Battle stage: Order's Sanctuary",
      "Lv 2. Battle stage: Order's Sanctuary. KP chance: Win battle", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 2. Battle stage: Order's Sanctuary",
      "Lv 2. Battle stage: Order's Sanctuary. KP chance: Win battle", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 2. Battle stage: World of Darkness",
      "Lv 2. Battle stage: World of Darkness. KP chance: Win battle", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 5. Battle stage: Order's Sanctuary",
      "Lv 5. Battle stage: Order's Sanctuary. KP chance: Win battle", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 1. Battle stage: Order's Sanctuary",
      "Lv 1. Battle stage: Order's Sanctuary. KP chance: Win battle", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 5. Battle stage: World of Darkness",
      "Lv 5. Battle stage: World of Darkness. KP chance: Win battle", true },
    { "Ephemeral Vision", "Ephemeral Vision", "Lv 1. Battle stage: Order's Sanctuary",
      "Lv 1. Battle stage: Order's Sanctuary. KP chance: Win battle", true },
    { "Transient Gunner", "Transient Gunner", "Lv 1. Battle stage: Order's Sanctuary",
      "Lv 1. Battle stage: Order's Sanctuary. KP chance: Win battle", true },
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 3. Battle stage: Old Chaos Shrine",
      "Lv 3. Battle stage: Old Chaos Shrine. KP chance: Win battle", true },
    { "Imitation Despot", "Imitation Despot", "Lv 1. Battle stage: Order's Sanctuary",
      "Lv 1. Battle stage: Order's Sanctuary. KP chance: Win battle", true },
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 1. Battle stage: Order's Sanctuary",
      "Lv 1. Battle stage: Order's Sanctuary. KP chance: Win battle", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 3. Battle stage: Old Chaos Shrine",
      "Lv 3. Battle stage: Old Chaos Shrine. KP chance: Win battle", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 15",
      "Lv 15. KP chance: Win battle", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 11",
      "Lv 11. KP chance: Win battle", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 15",
      "Lv 15. KP chance: Win battle", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 15",
      "Lv 15. KP chance: Win battle", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 15",
      "Lv 15. KP chance: Win battle", true },
    { "False Hero", "False Hero", "Lv 13",
      "Lv 13. KP chance: Win battle", true },
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 13",
      "Lv 13. KP chance: Win battle", true },
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 23",
      "Lv 23. KP chance: Win battle", true },
    { "Ephemeral Vision", "Ephemeral Vision", "Lv 11. Battle stage: Lunar Subterrane",
      "Lv 11. Battle stage: Lunar Subterrane. KP chance: Win battle", true },
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 11. Battle stage: Lunar Subterrane",
      "Lv 11. Battle stage: Lunar Subterrane. KP chance: Win battle", true },
    { "False Hero", "False Hero", "Lv 11. Battle stage: Lunar Subterrane",
      "Lv 11. Battle stage: Lunar Subterrane. KP chance: Win battle", true },
    { "Imitation Despot", "Imitation Despot", "Lv 6. Battle stage: Dream's End",
      "Lv 6. Battle stage: Dream's End. KP chance: Win battle", true },
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 11. Battle stage: Lunar Subterrane",
      "Lv 11. Battle stage: Lunar Subterrane. KP chance: Win battle", true },
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 6. Battle stage: Dream's End",
      "Lv 6. Battle stage: Dream's End. KP chance: Win battle", true },
    { "False Hero", "False Hero", "Lv 6. Battle stage: World of Darkness",
      "Lv 6. Battle stage: World of Darkness. KP chance: Win battle", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 3",
      "Lv 3. KP chance: Win battle", true },
    { "Transient Gunner", "Transient Gunner", "Lv 3",
      "Lv 3. KP chance: Win battle", true },
    { "Imitation Despot", "Imitation Despot", "Lv 7",
      "Lv 7. KP chance: Win battle", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 7",
      "Lv 7. KP chance: Win battle", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 13. Battle stage: Order's Sanctuary",
      "Lv 13. Battle stage: Order's Sanctuary. KP chance: Win battle", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 13. Battle stage: World of Darkness",
      "Lv 13. Battle stage: World of Darkness. KP chance: Win battle", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 6. Battle stage: Crystal World",
      "Lv 6. Battle stage: Crystal World. KP chance: Win battle", true },
    { "Transient Gunner", "Transient Gunner", "Lv 13. Battle stage: Dream's End",
      "Lv 13. Battle stage: Dream's End. KP chance: Win battle", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 5. Battle stage: Lunar Subterrane",
      "Lv 5. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 5. Battle stage: Lunar Subterrane",
      "Lv 5. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 15. Battle stage: Order's Sanctuary",
      "Lv 15. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 2. Battle stage: World of Darkness",
      "Lv 2. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 2. Battle stage: World of Darkness",
      "Lv 2. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 7. Battle stage: Lunar Subterrane",
      "Lv 7. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 11. Battle stage: Old Chaos Shrine",
      "Lv 11. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 7. Battle stage: World of Darkness",
      "Lv 7. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 11. Battle stage: Old Chaos Shrine",
      "Lv 11. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 5",
      "Lv 5. KP chance: Win within 90 seconds", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 4",
      "Lv 4. KP chance: Win within 90 seconds", true },
    { "Transient Gunner", "Transient Gunner", "Lv 1",
      "Lv 1. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 5",
      "Lv 5. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 1",
      "Lv 1. KP chance: Win within 90 seconds", true },
    { "False Hero", "False Hero", "Lv 1. Battle stage: The Rift",
      "Lv 1. Battle stage: The Rift. KP chance: Win within 90 seconds", true },
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 1. Battle stage: The Rift",
      "Lv 1. Battle stage: The Rift. KP chance: Win within 90 seconds", true },
    { "Imitation Despot", "Imitation Despot", "Lv 3. Battle stage: Old Chaos Shrine",
      "Lv 3. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 3. Battle stage: Dream's End",
      "Lv 3. Battle stage: Dream's End. KP chance: Win within 90 seconds", true },
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 3. Battle stage: Dream's End",
      "Lv 3. Battle stage: Dream's End. KP chance: Win within 90 seconds", true },
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 11. Battle stage: World of Darkness",
      "Lv 11. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 11. Battle stage: Lunar Subterrane",
      "Lv 11. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 11. Battle stage: Lunar Subterrane",
      "Lv 11. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 6. Battle stage: Dream's End",
      "Lv 6. Battle stage: Dream's End. KP chance: Win within 90 seconds", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 8",
      "Lv 8. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 8",
      "Lv 8. KP chance: Win within 90 seconds", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 13",
      "Lv 13. KP chance: Win within 90 seconds", true },
    { "False Hero", "False Hero", "Lv 13",
      "Lv 13. KP chance: Win within 90 seconds", true },
    { "Imitation Despot", "Imitation Despot", "Lv 13",
      "Lv 13. KP chance: Win within 90 seconds", true },
    { "Fallacious Tree", "Fallacious Tree", "Lv 7. Battle stage: World of Darkness",
      "Lv 7. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 7. Battle stage: Crystal World",
      "Lv 7. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 7. Battle stage: Crystal World",
      "Lv 7. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 3. Battle stage: Ultimecia's Castle",
      "Lv 3. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds", true },
    { "Transient Gunner", "Transient Gunner", "Lv 6. Battle stage: Crystal World",
      "Lv 6. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Fallacious Tree", "Fallacious Tree", "Lv 13. Battle stage: World of Darkness",
      "Lv 13. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 13. Battle stage: Ultimecia's Castle",
      "Lv 13. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds", true },
    { "Terra", "Terra", "Assist Character", nullptr, true },
    { "Vaan", "Vaan", "Assist Character", nullptr, true },
    { "Jecht", "Jecht", "Assist Character", nullptr, true },
    { "Zidane", "Zidane", "Assist Character", nullptr, true },
    { "Firion", "Firion", "Assist Character", nullptr, true },
    { "Summonstone", "Summonstone", "An unknown summon is sealed within", nullptr, true },
    { "Potion", "Potion", "", nullptr, true },
    { "Warrior of Light", "Warrior of Light", "", nullptr, true },
    // Chapter 7's Solitude and Treachery (session 68, every card read
    // firsthand on the board's own prompts; a 90-second board).
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 1. Battle stage: Ultimecia's Castle",
      "Lv 1. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 4. Battle stage: Pandaemonium",
      "Lv 4. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 4. Battle stage: Pandaemonium",
      "Lv 4. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    { "Ephemeral Vision", "Ephemeral Vision", "Lv 4. Battle stage: Old Chaos Shrine",
      "Lv 4. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Imitation Despot", "Imitation Despot", "Lv 1. Battle stage: Old Chaos Shrine",
      "Lv 1. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    // Epilogue: Conflicting Virtues (2026-12-26 live: prompts read off the board and
    // VS screens; the two party pieces are round-robin pairs, so both foes are named).
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 13. Battle stage: Orphan's Cradle",
      "Lv 13. Battle stage: Orphan's Cradle. KP chance: Win battle", true },
    { "Fleeting Flash and False Stalwart", "Fleeting Flash and False Stalwart",
      "Lv 13 and Lv 19. Battle stages: Orphan's Cradle and Crystal World",
      "Lv 13 and Lv 19. Battle stages: Orphan's Cradle and Crystal World. KP chance: Win battle", true },
    { "Delusory Dragoon and False Stalwart", "Delusory Dragoon and False Stalwart",
      "Lv 13 and Lv 19. Battle stages: Orphan's Cradle and Lunar Subterrane",
      "Lv 13 and Lv 19. Battle stages: Orphan's Cradle and Lunar Subterrane. KP chance: Win battle", true },
    // Epilogue: Gateway of Artificial Life (2026-12-26 live on the board; the party piece's
    // stages came from the Round-Robin panel's Info toggle: R swaps names and levels for
    // stages. KP chance on the board is BRV Break within 60 sec).
    { "Transient Witch", "Transient Witch", "Lv 18. Battle stage: Kefka's Tower",
      "Lv 18. Battle stage: Kefka's Tower. KP chance: BRV Break within 60 seconds", true },
    { "Counterfeit Wraith and False Stalwart and Imitation Despot", "Counterfeit Wraith and False Stalwart and Imitation Despot",
      "Lv 18 and Lv 18 and Lv 24. Battle stages: Kefka's Tower, Kefka's Tower and Sky Fortress Bahamut",
      "Lv 18 and Lv 18 and Lv 24. Battle stages: Kefka's Tower, Kefka's Tower and Sky Fortress Bahamut. KP chance: BRV Break within 60 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 24. Battle stage: Sky Fortress Bahamut",
      "Lv 24. Battle stage: Sky Fortress Bahamut. KP chance: BRV Break within 60 seconds", true },
    // Epilogue: To a Foreign World, floors 1-3 (2026-12-26 live prompts and VS screens).
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 19. Battle stage: Sky Fortress Bahamut",
      "Lv 19. Battle stage: Sky Fortress Bahamut. KP chance: Win battle", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 18. Battle stage: Crystal World",
      "Lv 18. Battle stage: Crystal World. KP chance: Win battle", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 19. Battle stage: Dream's End",
      "Lv 19. Battle stage: Dream's End. KP chance: Win battle", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 19. Battle stage: Sky Fortress Bahamut",
      "Lv 19. Battle stage: Sky Fortress Bahamut. KP chance: Win battle", true },
    // Epilogue: Inherited Memories (2026-12-26 live prompts; the party piece's stages from
    // the Round-Robin Info toggle; KP chance Win within 90 seconds).
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 13. Battle stage: Pandaemonium",
      "Lv 13. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 13. Battle stage: Pandaemonium",
      "Lv 13. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 19. Battle stage: Dream's End",
      "Lv 19. Battle stage: Dream's End. KP chance: Win within 90 seconds", true },
    { "Idle Sky Pirate and Phantasmal Harlequin and Delusory Dragoon", "Idle Sky Pirate and Phantasmal Harlequin and Delusory Dragoon",
      "Lv 13 and Lv 19 and Lv 19. Battle stages: Pandaemonium, Dream's End and Dream's End",
      "Lv 13 and Lv 19 and Lv 19. Battle stages: Pandaemonium, Dream's End and Dream's End. KP chance: Win within 90 seconds", true },
    // Chapter 7's Gateway of Melting Snows (live 2026-12-26 on the 100% save's replay; the
    // piece on disc 23 ran two battles, the second Imaginary Brawler Lv 4 at Old Chaos
    // Shrine, consumed after both; KP chance Win battle).
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 4. Battle stage: Old Chaos Shrine",
      "Lv 4. Battle stage: Old Chaos Shrine. KP chance: Win battle", true },
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 1. Battle stage: Order's Sanctuary",
      "Lv 1. Battle stage: Order's Sanctuary. KP chance: Win battle", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 1. Battle stage: Order's Sanctuary",
      "Lv 1. Battle stage: Order's Sanctuary. KP chance: Win battle", true },
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 4. Battle stage: Old Chaos Shrine",
      "Lv 4. Battle stage: Old Chaos Shrine. KP chance: Win battle", true },
    // Chapter 7's Frozen Continent (live 2026-12-26 on the 100% save's replay: the board's
    // entry panel read "KP Chance: Win within 90 seconds"; every battle piece's VS screen and
    // Opponent Info screen was read live, and the prompt KP chance is that panel's).
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 4. Battle stage: Old Chaos Shrine",
      "Lv 4. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 1. Battle stage: Old Chaos Shrine",
      "Lv 1. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 1. Battle stage: Ultimecia's Castle",
      "Lv 1. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 4. Battle stage: Old Chaos Shrine",
      "Lv 4. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Fallacious Tree", "Fallacious Tree", "Lv 16. Battle stage: Old Chaos Shrine",
      "Lv 16. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 4. Battle stage: The Rift",
      "Lv 4. Battle stage: The Rift. KP chance: Win within 90 seconds", true },
    // Chapter 7's Snow of Sorrow (live 2026-12-26; the entry panel read "KP Chance: Win within
    // 90 seconds"). Same disc set as Chapter 2's Snow of Sorrow, so IdentifyBoard tells them
    // apart by piece model (kSnow7Sig). Disc 11's piece ran two battles: Fleeting Flash Lv 11
    // then Ephemeral Summoner Lv 11 (both Old Chaos Shrine), consumed after both; the table
    // names the first battle the prompt showed. Disc 20 held an enemy06 piece record that
    // never raised a prompt when crossed from disc 21, so it is tabled as a generic manikin
    // (its identity was never measured).
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 7. Battle stage: Kefka's Tower",
      "Lv 7. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 11. Battle stage: Old Chaos Shrine",
      "Lv 11. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 11. Battle stage: Old Chaos Shrine",
      "Lv 11. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Imitation Despot", "Imitation Despot", "Lv 11. Battle stage: The Rift",
      "Lv 11. Battle stage: The Rift. KP chance: Win within 90 seconds", true },
    { "Transient Gunner", "Transient Gunner", "Lv 7. Battle stage: Kefka's Tower",
      "Lv 7. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds", true },
    // Chapter 7's Ryukahn Gateway (live 2026-12-26; its field panel read "KP Chance: Win
    // battle"). Disc 10 holds an enemy04 record behind the Kain talk piece on disc 11; the
    // Kain piece never cleared and blocked disc 11 on every approach, so disc 10 was never
    // reached and is tabled as a generic manikin rather than guessed.
    { "Fleeting Flash", "Fleeting Flash", "Lv 16. Battle stage: Old Chaos Shrine",
      "Lv 16. Battle stage: Old Chaos Shrine. KP chance: Win battle", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 11. Battle stage: Old Chaos Shrine",
      "Lv 11. Battle stage: Old Chaos Shrine. KP chance: Win battle", true },
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 11. Battle stage: Pandaemonium",
      "Lv 11. Battle stage: Pandaemonium. KP chance: Win battle", true },
    // Epilogue's optional blue gateway Recurring Tragedy (live 2026-12-26; panel "KP Chance:
    // Win within 90 seconds"). Every battle's VS and Opponent Info was read; the Lv 24
    // Gambler's Spirit foes showed HP 1 at the Opponent Info screen (Idle Sky Pirate's battle
    // on disc 54 was read to its VS screen, then avoided through disc 60-50 on the clear run).
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 24. Battle stage: Dream's End",
      "Lv 24. Battle stage: Dream's End. KP chance: Win within 90 seconds", true },
    { "Transient Gunner", "Transient Gunner", "Lv 24. Battle stage: Ultimecia's Castle",
      "Lv 24. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 24. Battle stage: Kefka's Tower",
      "Lv 24. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 24. Battle stage: Sky Fortress Bahamut",
      "Lv 24. Battle stage: Sky Fortress Bahamut. KP chance: Win within 90 seconds", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 24. Battle stage: Lunar Subterrane",
      "Lv 24. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    // Epilogue's optional blue gateway Gateway of Lost Innocence (live 2026-12-26; panel "KP
    // Chance: BRV Break within 60 sec."). All four battle pieces and both chests were fought
    // and opened; the Stigma on disc 1 ends the level back to the field.
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 19. Battle stage: Orphan's Cradle",
      "Lv 19. Battle stage: Orphan's Cradle. KP chance: BRV Break within 60 seconds", true },
    { "Transient Witch", "Transient Witch", "Lv 24. Battle stage: Crystal World",
      "Lv 24. Battle stage: Crystal World. KP chance: BRV Break within 60 seconds", true },
    { "False Stalwart", "False Stalwart", "Lv 24. Battle stage: The Rift",
      "Lv 24. Battle stage: The Rift. KP chance: BRV Break within 60 seconds", true },
    { "Imaginary Champion", "Imaginary Champion", "Lv 35. Battle stage: The Rift",
      "Lv 35. Battle stage: The Rift. KP chance: BRV Break within 60 seconds", true },
    // Scenario 013 (addendum 152). Battle prompts read live at each piece on the 100% save's
    // Story Mode run of the Prologue through Chapter 1's Dried River Gateway; the KP chance in
    // each promptDesc is the board panel's own line (Prologue, Chapter 1's first board and
    // Dried River: Win within 90 seconds; Gateway of Good and Evil and Beyond the Continent:
    // BRV Break within 60 sec). VS and Opponent Info screens read every level and stage.
    { "False Hero", "False Hero", "Lv 8. Battle stage: Order's Sanctuary",
      "Lv 8. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 8. Battle stage: Order's Sanctuary",
      "Lv 8. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 5. Battle stage: Old Chaos Shrine",
      "Lv 5. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 8. Battle stage: Pandaemonium - Top Floor",
      "Lv 8. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds", true },
    { "False Hero", "False Hero", "Lv 5. Battle stage: Old Chaos Shrine",
      "Lv 5. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 8. Battle stage: Pandaemonium - Top Floor",
      "Lv 8. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 5. Battle stage: Pandaemonium",
      "Lv 5. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec", true },
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 8. Battle stage: Pandaemonium - Top Floor",
      "Lv 8. Battle stage: Pandaemonium - Top Floor. KP chance: BRV Break within 60 sec", true },
    { "Ephemeral Vision", "Ephemeral Vision", "Lv 8. Battle stage: The Rift",
      "Lv 8. Battle stage: The Rift. KP chance: BRV Break within 60 sec", true },
    { "Imaginary Champion", "Imaginary Champion", "Lv 5. Battle stage: Pandaemonium",
      "Lv 5. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec", true },
    { "Delusory Knight", "Delusory Knight", "Lv 9. Battle stage: Order's Sanctuary",
      "Lv 9. Battle stage: Order's Sanctuary. KP chance: BRV Break within 60 sec", true },
    { "Ephemeral Vision", "Ephemeral Vision", "Lv 9. Battle stage: M.S. Prima Vista",
      "Lv 9. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec", true },
    { "Imaginary Champion", "Imaginary Champion", "Lv 15. Battle stage: M.S. Prima Vista",
      "Lv 15. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec", true },
    { "Imaginary Soldier", "Imaginary Soldier", "Lv 15. Battle stage: Order's Sanctuary",
      "Lv 15. Battle stage: Order's Sanctuary. KP chance: BRV Break within 60 sec", true },
    { "Delusory Warlock", "Delusory Warlock", "Lv 20. Battle stage: Crystal World",
      "Lv 20. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Imaginary Soldier", "Imaginary Soldier", "Lv 14. Battle stage: Planet's Core",
      "Lv 14. Battle stage: Planet's Core. KP chance: Win within 90 seconds", true },
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 14. Battle stage: Crystal World",
      "Lv 14. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 19. Battle stage: Sky Fortress Bahamut",
      "Lv 19. Battle stage: Sky Fortress Bahamut. KP chance: Win within 90 seconds", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 14. Battle stage: Order's Sanctuary",
      "Lv 14. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 25. Battle stage: Sky Fortress Bahamut",
      "Lv 25. Battle stage: Sky Fortress Bahamut. KP chance: Win within 90 seconds", true },
    { "Transient Gunner", "Transient Gunner", "Lv 14. Battle stage: Order's Sanctuary",
      "Lv 14. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 19. Battle stage: Sky Fortress Bahamut",
      "Lv 19. Battle stage: Sky Fortress Bahamut. KP chance: Win within 90 seconds", true },
    // Gulg Gateway's Potion pickup, whose prompt the game gives a description (the 012
    // Potion pieces on other boards show no description line).
    { "Potion", "Potion", "Restores HP and EX Gauge to 100%", nullptr, true },
    { "Delusory Knight", "Delusory Knight", "Lv 9. Battle stage: Old Chaos Shrine",
      "Lv 9. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 5. Battle stage: World of Darkness",
      "Lv 5. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 5. Battle stage: World of Darkness",
      "Lv 5. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Counterfeit Youth", "Counterfeit Youth", "Lv 9. Battle stage: Old Chaos Shrine",
      "Lv 9. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "False Hero", "False Hero", "Lv 9. Battle stage: M.S. Prima Vista",
      "Lv 9. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 5. Battle stage: M.S. Prima Vista",
      "Lv 5. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 9. Battle stage: Lunar Subterrane",
      "Lv 9. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 9. Battle stage: Lunar Subterrane",
      "Lv 9. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    { "Imaginary Champion", "Imaginary Champion", "Lv 18. Battle stage: Lunar Subterrane",
      "Lv 18. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    { "Transient Gunner", "Transient Gunner", "Lv 18. Battle stage: Crystal Tower",
      "Lv 18. Battle stage: Crystal Tower. KP chance: Win within 90 seconds", true },
    { "Transient Gunner", "Transient Gunner", "Lv 13. Battle stage: Lunar Subterrane",
      "Lv 13. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    { "Imaginary Soldier", "Imaginary Soldier", "Lv 18. Battle stage: Crystal Tower",
      "Lv 18. Battle stage: Crystal Tower. KP chance: Win within 90 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 13. Battle stage: Dream's End",
      "Lv 13. Battle stage: Dream's End. KP chance: BRV Break within 60 sec", true },
    { "False Stalwart", "False Stalwart", "Lv 13. Battle stage: Dream's End",
      "Lv 13. Battle stage: Dream's End. KP chance: BRV Break within 60 sec", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 24. Battle stage: M.S. Prima Vista",
      "Lv 24. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 18. Battle stage: Crystal World",
      "Lv 18. Battle stage: Crystal World. KP chance: BRV Break within 60 sec", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 18. Battle stage: Crystal Tower",
      "Lv 18. Battle stage: Crystal Tower. KP chance: Win within 90 seconds", true },
    { "Counterfeit Youth", "Counterfeit Youth", "Lv 13. Battle stage: Crystal World",
      "Lv 13. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Counterfeit Youth", "Counterfeit Youth", "Lv 13. Battle stage: Crystal World",
      "Lv 13. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "False Stalwart", "False Stalwart", "Lv 18. Battle stage: Crystal Tower",
      "Lv 18. Battle stage: Crystal Tower. KP chance: Win within 90 seconds", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 18. Battle stage: Crystal World",
      "Lv 18. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 7. Battle stage: Lunar Subterrane",
      "Lv 7. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 7. Battle stage: Order's Sanctuary",
      "Lv 7. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Counterfeit Youth", "Counterfeit Youth", "Lv 4. Battle stage: Order's Sanctuary",
      "Lv 4. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 4. Battle stage: Lunar Subterrane",
      "Lv 4. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 4. Battle stage: Orphan's Cradle",
      "Lv 4. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 4. Battle stage: World of Darkness",
      "Lv 4. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 7. Battle stage: World of Darkness",
      "Lv 7. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 7. Battle stage: Orphan's Cradle",
      "Lv 7. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds", true },
    // Chapter 3's Solitude and Treachery (live 2026-12-27; the field gate key 81). Its disc
    // set, entry disc 21 and Stigma 20 match Scenario 012's Chapter 7 Solitude and Treachery
    // exactly, and that board's piece texts were spoken over it until the 013 def was
    // added, so the piece models are the signature and the 013 def sits before kSolitudeDef.
    // Every prompt line takes the board's own KP chance (BRV Break within 60 sec, read on
    // the prompt's top-left panel).
    { "Imitation Liegeman", "Imitation Liegeman", "Lv 7. Battle stage: Crystal Tower",
      "Lv 7. Battle stage: Crystal Tower. KP chance: BRV Break within 60 sec", true },
    { "Delusory Knight", "Delusory Knight", "Lv 7. Battle stage: Old Chaos Shrine",
      "Lv 7. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec", true },
    { "Imaginary Champion", "Imaginary Champion", "Lv 7. Battle stage: Old Chaos Shrine",
      "Lv 7. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec", true },
    { "False Stalwart", "False Stalwart", "Lv 7. Battle stage: Crystal Tower",
      "Lv 7. Battle stage: Crystal Tower. KP chance: BRV Break within 60 sec", true },
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 7. Battle stage: Crystal Tower",
      "Lv 7. Battle stage: Crystal Tower. KP chance: BRV Break within 60 sec", true },
    // Chapter 3's Gateway of Melting Snows (live 2026-12-27; the field gate key 78; the
    // board's prompt panel read "KP BRV Break within 60 sec"). Its battle pieces:
    // Delusory Warlock Lv 9 (Old Chaos Shrine) on 11; Phantasmal Girl Lv 14 (Empyreal
    // Paradox) on 12; Phantasmal Harlequin Lv 9 (Old Chaos Shrine) on 13. Winning disc 11
    // chained into disc 13 (Phantasmal Harlequin) and turned disc 24 on; winning that
    // turned disc 25 on, which opens the way to the ??? finish on disc 35.
    { "Delusory Warlock", "Delusory Warlock", "Lv 9. Battle stage: Old Chaos Shrine",
      "Lv 9. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 14. Battle stage: Empyreal Paradox",
      "Lv 14. Battle stage: Empyreal Paradox. KP chance: BRV Break within 60 sec", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 9. Battle stage: Old Chaos Shrine",
      "Lv 9. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec", true },
    // Chapter 3's Ryukahn Gateway (live 2026-12-27; field gate key 82 at (280.68,327.56),
    // the board opened after Gateway of Melting Snows; the gate panel read "Ryukahn Gateway.
    // KP Chance: Win within 90 seconds. Rules: Enabled. Skills: Enabled."). Imaginary
    // Brawler Lv 14 (Pandaemonium) on 14; Transient Gunner Lv 14 (Empyreal Paradox) on 21;
    // Counterfeit Wraith Lv 22 (The Rift) on 30; Idle Sky Pirate Lv 14 (Empyreal Paradox)
    // on 34.
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 14. Battle stage: Pandaemonium",
      "Lv 14. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    { "Transient Gunner", "Transient Gunner", "Lv 14. Battle stage: Empyreal Paradox",
      "Lv 14. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 22. Battle stage: The Rift",
      "Lv 22. Battle stage: The Rift. KP chance: Win within 90 seconds", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 14. Battle stage: Empyreal Paradox",
      "Lv 14. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds", true },
    // Chapter 3's Gateway of True Intent (live 2026-12-27; field gate key 79 at
    // (292.50,312.00), opened from the field after Ryukahn Gateway; the gate panel read
    // "Gateway of True Intent. KP Chance: BRV Break within 60 sec. Rules: Enabled. Skills:
    // Enabled."). Transient Gunner Lv 18 (Phantom Train) on 11; Phantasmal Harlequin Lv 13
    // (Pandaemonium) on 13; Counterfeit Youth Lv 18 (Phantom Train) on 24; Capricious Reaper
    // Lv 13 (Old Chaos Shrine) on 51; the Cloud assist on 44 and the Emblems on 22, 23 and
    // 33 are named from the board pak's own text.
    { "Transient Gunner", "Transient Gunner", "Lv 18. Battle stage: Phantom Train",
      "Lv 18. Battle stage: Phantom Train. KP chance: BRV Break within 60 sec", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 13. Battle stage: Pandaemonium",
      "Lv 13. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec", true },
    { "Counterfeit Youth", "Counterfeit Youth", "Lv 18. Battle stage: Phantom Train",
      "Lv 18. Battle stage: Phantom Train. KP chance: BRV Break within 60 sec", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 13. Battle stage: Old Chaos Shrine",
      "Lv 13. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec", true },
    // Chapter 3's Crescent Lake Gateway (live 2026-12-28; field gate key 80 at
    // (315.09,270.40), the only gate on the new field segment reached after Gateway of True
    // Intent; the gate panel read "Crescent Lake Gateway. KP Chance: Win within 90 seconds.
    // Rules: Enabled. Skills: Enabled."). Transient Witch Lv 18 (Old Chaos Shrine) on 12;
    // Phantasmal Harlequin Lv 13 (Phantom Train) on 23; Delusory Dragoon Lv 13 (Orphan's
    // Cradle) on 25; Phantasmal Girl Lv 18 (Phantom Train) on 45; Cloud assist on 36;
    // Emblems on 22 (Initial BRV 0 for both), 34 (Initial BRV Boost) and 35 (KP +1).
    { "Transient Witch", "Transient Witch", "Lv 18. Battle stage: Old Chaos Shrine",
      "Lv 18. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 13. Battle stage: Phantom Train",
      "Lv 13. Battle stage: Phantom Train. KP chance: Win within 90 seconds", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 13. Battle stage: Orphan's Cradle",
      "Lv 13. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 18. Battle stage: Phantom Train",
      "Lv 18. Battle stage: Phantom Train. KP chance: Win within 90 seconds", true },
    // Main Scenario 013 Chapter 4's first board (live 2026-12-28; the chapter opens
    // directly on it at ctrl state 21 after the card, the play box, the opening narration
    // "Cecil, Tidus, and Firion continue on their journey after Cloud's departure." and the
    // Golbez scene). Delusory Knight Lv 3 (Empyreal Paradox) on 15; Capricious Thief Lv 8
    // (Old Chaos Shrine) on 34; KP chance Win within 90 seconds (prompt panel).
    { "Delusory Knight", "Delusory Knight", "Lv 3. Battle stage: Empyreal Paradox",
      "Lv 3. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 8. Battle stage: Old Chaos Shrine",
      "Lv 8. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    // Order below MUST follow the piece enum: FirstKnight, FirstThief, G1Knight,
    // G1Soldier, G1Girl, FirstGunner, FirstFlash.
    // Chapter 4's Gateway to the Shore (live 2026-12-28; field gate key 64 at
    // (331.46,125.99); the gate panel read "Gateway to the Shore. KP Chance: BRV Break within
    // 60 sec. Rules: Enabled. Skills: Enabled."). Delusory Knight Lv 8 (Old Chaos Shrine) on
    // 20; Imaginary Soldier Lv 8 (Old Chaos Shrine) on 34; Phantasmal Girl Lv 8 (Empyreal
    // Paradox) on 41; the enemy03 on 11 is tabled kPieceNone until fought.
    { "Delusory Knight", "Delusory Knight", "Lv 8. Battle stage: Old Chaos Shrine",
      "Lv 8. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec", true },
    { "Imaginary Soldier", "Imaginary Soldier", "Lv 8. Battle stage: Old Chaos Shrine",
      "Lv 8. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 8. Battle stage: Empyreal Paradox",
      "Lv 8. Battle stage: Empyreal Paradox. KP chance: BRV Break within 60 sec", true },
    // Main Scenario 013 Chapter 4's first board (continued): the two pieces reached after
    // disc 34 opened the way.
    { "Transient Gunner", "Transient Gunner", "Lv 3. Battle stage: Planet's Core",
      "Lv 3. Battle stage: Planet's Core. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 8. Battle stage: Old Chaos Shrine",
      "Lv 8. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    // Chapter 4's Gateway to the Shore: Counterfeit Youth Lv 8 (Empyreal Paradox) on disc
    // 11, reached once disc 20 was beaten (VS 2026-12-28: HP 1424, CP 357, Bravery 244,
    // Attack 15, Defense 11, Luck 14, Cracked Shield 1 of 2).
    { "Counterfeit Youth", "Counterfeit Youth", "Lv 8. Battle stage: Empyreal Paradox",
      "Lv 8. Battle stage: Empyreal Paradox. KP chance: BRV Break within 60 sec", true },
    // Main Scenario 013 Chapter 4, End of Isolation Gateway (live 2026-12-28; field gate
    // key 68 at (366.03,151.94); gate panel "End of Isolation Gateway. KP Chance: BRV Break
    // within 60 sec. Rules: Enabled. Skills: Enabled."). Ephemeral Phantom Lv 19 (The Rift)
    // on 3; Phantasmal Harlequin Lv 14 (Pandaemonium) on 10; Imaginary Champion Lv 14
    // (Pandaemonium) on 30; False Stalwart Lv 8 (The Rift) on 42.
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 19. Battle stage: The Rift",
      "Lv 19. Battle stage: The Rift. KP chance: BRV Break within 60 sec", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 14. Battle stage: Pandaemonium",
      "Lv 14. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec", true },
    { "Imaginary Champion", "Imaginary Champion", "Lv 14. Battle stage: Pandaemonium",
      "Lv 14. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec", true },
    { "False Stalwart", "False Stalwart", "Lv 8. Battle stage: The Rift",
      "Lv 8. Battle stage: The Rift. KP chance: BRV Break within 60 sec", true },
    // Chapter 4, Gateway of Fools and Hope (live 2026-12-28; the field gate 2 of 3 on the
    // Chapter 4 field; gate panel "Gateway of Fools and Hope. KP Chance: Win within 90
    // seconds. Rules: Enabled. Skills: Enabled."). Counterfeit Wraith Lv 21 (Kefka's Tower)
    // on 2; Delusory Knight Lv 8 (Kefka's Tower) on 32; Delusory Dragoon Lv 8
    // (Pandaemonium) on 34; Ephemeral Summoner Lv 14 (Pandaemonium) on 43. The ??? piece
    // on 15 (type 4) is the finish: a Golbez/Exdeath scene, then a fixed battle with
    // Exdeath Lv 18 at Planet's Core (HP 3138, CP 367, Bravery 209, Attack 41, Defense 35,
    // Luck 19, Healing Rod 1 of 3), then the Golbez/Jecht closing scene and the field.
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 21. Battle stage: Kefka's Tower",
      "Lv 21. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds", true },
    { "Delusory Knight", "Delusory Knight", "Lv 8. Battle stage: Kefka's Tower",
      "Lv 8. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 8. Battle stage: Pandaemonium",
      "Lv 8. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 14. Battle stage: Pandaemonium",
      "Lv 14. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    // Chapter 4, Sunken Lake Gateway (live 2026-12-28; gate panel "Sunken Lake Gateway. KP
    // Chance: BRV Break within 60 sec. Rules: Enabled. Skills: Enabled."; the same disc
    // fingerprint as Scenario 012's Sunken Lake Gateway, so the 013 def carries piece
    // models and sits before it). Delusory Warlock Lv 11 (Lunar Subterrane) on 3; Delusory
    // Dragoon Lv 18 (Dream's End) on 23; Imaginary Soldier Lv 11 (Dream's End) on 24;
    // Imaginary Champion Lv 18 (Lunar Subterrane) on 32; Capricious Reaper Lv 23 (Dream's
    // End) on 34.
    { "Delusory Warlock", "Delusory Warlock", "Lv 11. Battle stage: Lunar Subterrane",
      "Lv 11. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 sec", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 18. Battle stage: Dream's End",
      "Lv 18. Battle stage: Dream's End. KP chance: BRV Break within 60 sec", true },
    { "Imaginary Soldier", "Imaginary Soldier", "Lv 11. Battle stage: Dream's End",
      "Lv 11. Battle stage: Dream's End. KP chance: BRV Break within 60 sec", true },
    { "Imaginary Champion", "Imaginary Champion", "Lv 18. Battle stage: Lunar Subterrane",
      "Lv 18. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 sec", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 23. Battle stage: Dream's End",
      "Lv 23. Battle stage: Dream's End. KP chance: BRV Break within 60 sec", true },
    // Chapter 4, Gulg Gateway (live 2026-12-28; gate panel "Gulg Gateway. KP Chance: Win
    // within 90 seconds. Rules: Enabled. Skills: Enabled."; the same disc fingerprint and
    // entry disc as Chapter 2's Gulg Gateway, so the 013 def carries piece models and sits
    // before it). Imitation Liegeman Lv 18 (Crystal World) on 31; Delusory Warlock Lv 18
    // (Phantom Train) on 20; Delusory Dragoon Lv 18 (Phantom Train) on 13; Idle Sky Pirate
    // Lv 18 (Old Chaos Shrine) on 33.
    { "Imitation Liegeman", "Imitation Liegeman", "Lv 18. Battle stage: Crystal World",
      "Lv 18. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Delusory Warlock", "Delusory Warlock", "Lv 18. Battle stage: Phantom Train",
      "Lv 18. Battle stage: Phantom Train. KP chance: Win within 90 seconds", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 11. Battle stage: Phantom Train",
      "Lv 11. Battle stage: Phantom Train. KP chance: Win within 90 seconds", true },
    { "Delusory Knight", "Delusory Knight", "Lv 11. Battle stage: Order's Sanctuary",
      "Lv 11. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    // Main Scenario 013 Chapter 5, first board (live 2026-12-28; same disc set, entry 4 and
    // Stigma 1 as Chapter 4's first board, so the 013 def carries piece models; KP chance
    // from the board's own top-left banner: "Win within 90 seconds"). Counterfeit Youth
    // Lv 4 (World of Darkness) on 10; Ephemeral Phantom Lv 4 (Old Chaos Shrine) on 11;
    // Ephemeral Vision Lv 4 (World of Darkness) on 15; Ephemeral Vision Lv 9 (World of
    // Darkness) on 44; chest on 45 (500 gil); Emblem on 14; Assist Firion on 42.
    { "Counterfeit Youth", "Counterfeit Youth", "Lv 4. Battle stage: World of Darkness",
      "Lv 4. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 4. Battle stage: Old Chaos Shrine",
      "Lv 4. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Ephemeral Vision", "Ephemeral Vision", "Lv 4. Battle stage: World of Darkness",
      "Lv 4. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Ephemeral Vision", "Ephemeral Vision", "Lv 9. Battle stage: World of Darkness",
      "Lv 9. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    // Chapter 5, Gateway to the Shore (live 2026-12-28; gate panel "Gateway to the Shore.
    // KP Chance: BRV Break within 60 sec. Rules: Enabled. Skills: Enabled."; the same disc
    // set, entry 22 and Stigma 1 as Chapter 4's Gateway to the Shore, so this def is
    // identified by piece models and listed before it). Counterfeit Youth Lv 9 (M.S. Prima
    // Vista) on 11; Ephemeral Vision Lv 4 (M.S. Prima Vista) on 20; Imaginary Soldier Lv 4
    // (Sky Fortress Bahamut) on 34; Ephemeral Vision Lv 9 (Sky Fortress Bahamut) on 41;
    // Emblem on 31 (gimick_02); switch piece on 11 (swicth00); Assist on 42.
    { "Counterfeit Youth", "Counterfeit Youth", "Lv 9. Battle stage: M.S. Prima Vista",
      "Lv 9. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec", true },
    { "Ephemeral Vision", "Ephemeral Vision", "Lv 4. Battle stage: M.S. Prima Vista",
      "Lv 4. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec", true },
    { "Imaginary Soldier", "Imaginary Soldier", "Lv 4. Battle stage: Sky Fortress Bahamut",
      "Lv 4. Battle stage: Sky Fortress Bahamut. KP chance: BRV Break within 60 sec", true },
    { "Ephemeral Vision", "Ephemeral Vision", "Lv 9. Battle stage: Sky Fortress Bahamut",
      "Lv 9. Battle stage: Sky Fortress Bahamut. KP chance: BRV Break within 60 sec", true },
    // Chapter 5, Sage's Path Gateway (live 2026-12-28; gate panel "Sage's Path Gateway. KP
    // Chance: Win within 90 seconds. Rules: Enabled. Skills: Enabled."; the same disc set
    // and entry 20 as 012's Sage's Path Gateway, so this def is identified by piece models
    // and listed before it). No Stigma: the ??? piece (type 4) on 7 at (10,-12) is the
    // finish -- a Jecht/Firion scene, then The Emperor Lv 18 at Pandaemonium (HP 2944,
    // CP 350, Bravery 550, Attack 37, Defense 30, Luck 19), then the Golbez/Jecht closing
    // scene. Ephemeral Phantom Lv 9 (Crystal Tower) on 3; Fleeting Flash Lv 4 (World of
    // Darkness) on 12; Capricious Thief Lv 4 (Crystal Tower) on 14; Ephemeral Vision Lv 9
    // (Sky Fortress Bahamut) on 25; Capricious Thief Lv 9 (World of Darkness) on 32;
    // chest on 42 (cleared at entry; contents dropped by the harness); Emblems on 13 and
    // 33; switch piece on 26 (swicth00); Assist Firion on 35.
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 9. Battle stage: Crystal Tower",
      "Lv 9. Battle stage: Crystal Tower. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 4. Battle stage: World of Darkness",
      "Lv 4. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 4. Battle stage: Crystal Tower",
      "Lv 4. Battle stage: Crystal Tower. KP chance: Win within 90 seconds", true },
    { "Ephemeral Vision", "Ephemeral Vision", "Lv 9. Battle stage: Sky Fortress Bahamut",
      "Lv 9. Battle stage: Sky Fortress Bahamut. KP chance: Win within 90 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 9. Battle stage: World of Darkness",
      "Lv 9. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    // Chapter 5, Legendary Lake Gateway (live 2026-12-28; gate panel "Legendary Lake
    // Gateway. KP Chance: BRV Break within 60 sec. Rules: Enabled. Skills: Enabled."; the
    // same disc set, entry 32 and Stigma 34 as 012's Legendary Lake Gateway, so this def is
    // identified by piece models and listed before it). Ephemeral Summoner Lv 16 (Crystal
    // World) on 2; Delusory Dragoon Lv 16 (Crystal World) on 4; chest on 5 (500 gil);
    // Ephemeral Phantom Lv 16 (M.S. Prima Vista) on 10; Ephemeral Summoner Lv 10 (Crystal
    // World) on 13 (fought first as the chain opponent from 24, then its grid was empty);
    // Delusory Warlock Lv 10 (M.S. Prima Vista) on 24; Emblems on 3 (gimick_03) and 22
    // (gimick_01).
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 16. Battle stage: Crystal World",
      "Lv 16. Battle stage: Crystal World. KP chance: BRV Break within 60 sec", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 16. Battle stage: Crystal World",
      "Lv 16. Battle stage: Crystal World. KP chance: BRV Break within 60 sec", true },
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 16. Battle stage: M.S. Prima Vista",
      "Lv 16. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec", true },
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 10. Battle stage: Crystal World",
      "Lv 10. Battle stage: Crystal World. KP chance: BRV Break within 60 sec", true },
    { "Delusory Warlock", "Delusory Warlock", "Lv 10. Battle stage: M.S. Prima Vista",
      "Lv 10. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec", true },
    // Chapter 5, Hidden Darkness Gateway (live 2026-12-28; gate panel "Hidden Darkness
    // Gateway. KP Chance: Win within 90 seconds. Rules: Enabled. Skills: Enabled."; entry
    // line "This isn't the gateway I need to use. --Might as well clean house!"; the same
    // 18-disc set, entry 23 and Stigma 14 as Chapter 2's and Chapter 6's Hidden Darkness,
    // which stay untabled, so this def is identified by piece models). Imaginary Brawler
    // Lv 16 (Dream's End) on 3; Fallacious Tree Lv 25 (Dream's End) on 10; Delusory Knight
    // Lv 16 (Planet's Core) on 21; Counterfeit Wraith Lv 10 (Planet's Core) on 35; chests
    // on 0 and 36 (50 gil each); Emblems on 13, 32 and 34; Assist Firion on 11.
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 16. Battle stage: Dream's End",
      "Lv 16. Battle stage: Dream's End. KP chance: Win within 90 seconds", true },
    { "Fallacious Tree", "Fallacious Tree", "Lv 25. Battle stage: Dream's End",
      "Lv 25. Battle stage: Dream's End. KP chance: Win within 90 seconds", true },
    { "Delusory Knight", "Delusory Knight", "Lv 16. Battle stage: Planet's Core",
      "Lv 16. Battle stage: Planet's Core. KP chance: Win within 90 seconds", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 10. Battle stage: Planet's Core",
      "Lv 10. Battle stage: Planet's Core. KP chance: Win within 90 seconds", true },
    // Chapter 5, Encounters and Treason (live 2026-12-28; gate panel "Encounters and Treason.
    // KP Chance: Win within 90 seconds. Rules: Enabled. Skills: Enabled."; entry line "Tidus,
    // do the Emperor's words still bother you?"; the same 24-disc set and entry 53 at (-6,8)
    // as Chapter 2's Encounters and Treason, but with a Stigma on 31 at (-14,0), so this def
    // is identified by piece models and listed before it). Ephemeral Phantom Lv 10 (Order's
    // Sanctuary) on 34; Capricious Thief Lv 19 (Order's Sanctuary; HP 1, Bravery 4179, Soul of
    // the Destroyer 1 of 2, Initial BRV +2000%) on 13; Ephemeral Summoner Lv 10 (Dream's End)
    // on 36; Counterfeit Wraith Lv 26 (Dream's End) on 51; chest on 50 (500 gil); Emblem on
    // 33 (gimick_04); Assist on 20 (Firion, blocks its disc).
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 10. Battle stage: Order's Sanctuary",
      "Lv 10. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 19. Battle stage: Order's Sanctuary",
      "Lv 19. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 10. Battle stage: Dream's End",
      "Lv 10. Battle stage: Dream's End. KP chance: Win within 90 seconds", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 26. Battle stage: Dream's End",
      "Lv 26. Battle stage: Dream's End. KP chance: Win within 90 seconds", true },
    // Chapter 5, Crescent Lake Gateway (live 2026-12-28; gate panel "Crescent Lake Gateway.
    // KP Chance: Win within 90 seconds. Rules: Enabled. Skills: Enabled."; entry line
    // "There're plenty of enemies here; now's my chance for some training."). 20 discs;
    // the same 19 discs, entry 20 and Stigma 55 as 012's Crescent Lake Gateway (kLakeDef)
    // plus disc 62, which the 012 fingerprint does not scan (0-59), so this 013 def is
    // identified by piece models and listed before kLakeDef. Capricious Thief Lv 16
    // (Crystal World) on 12; Capricious Thief Lv 16 (Pandaemonium - Top Floor) on 16; Idle
    // Sky Pirate Lv 16 (Pandaemonium - Top Floor) on 23; Ephemeral Summoner Lv 10 (Crystal
    // World) on 25; Capricious Thief Lv 10 (Crystal World) on 52; chest on 2 (50 gil);
    // Emblems on 22 (gimick_03), 26 (gimick_05) and 34 (gimick_02); Laguna assist on 36.
    { "Capricious Thief", "Capricious Thief", "Lv 16. Battle stage: Crystal World",
      "Lv 16. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 16. Battle stage: Pandaemonium - Top Floor",
      "Lv 16. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 16. Battle stage: Pandaemonium - Top Floor",
      "Lv 16. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds", true },
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 10. Battle stage: Crystal World",
      "Lv 10. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 10. Battle stage: Crystal World",
      "Lv 10. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    // Chapter 5, Gulg Gateway (live 2026-12-28; gate panel "Gulg Gateway. KP Chance: Win
    // within 90 seconds. Rules: Enabled. Skills: Enabled."; entry line "I know you're this
    // way, Dad."). 20 discs [0,2,3,4,11,12,13,20,21,23,25,30,31,32,33,34,35,41,43,51], entry
    // 11 at (-14,-8), no Stigma: the ??? piece (type 13) on 25 at (2,-4) is the finish, a
    // Tidus/Jecht scene then Jecht Lv 21 at Dream's End (HP 3489, CP 354, Bravery 256,
    // Attack 46, Defense 36, Luck 20, equipment line "Light..." cut by the capture), the
    // battle and the closing scene. The same disc set and entry as Chapter 4's Gulg Gateway,
    // so this 013 def is identified by piece models (the emblem on 33 and the ??? on 25)
    // and listed before it. False Stalwart Lv 19 (Kefka's Tower) on 3; Imaginary Brawler
    // Lv 10 (Kefka's Tower) on 13; False Stalwart Lv 10 (Crystal Tower) on 30; Imitation
    // Liegeman Lv 10 (Crystal Tower) on 34; Ephemeral Vision Lv 19 (Crystal Tower) on 35
    // (piece model "pt1"); chest on 4 (500 gil); Emblem on 33 (gimick_04).
    { "False Stalwart", "False Stalwart", "Lv 19. Battle stage: Kefka's Tower",
      "Lv 19. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds", true },
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 10. Battle stage: Kefka's Tower",
      "Lv 10. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds", true },
    { "False Stalwart", "False Stalwart", "Lv 10. Battle stage: Crystal Tower",
      "Lv 10. Battle stage: Crystal Tower. KP chance: Win within 90 seconds", true },
    { "Imitation Liegeman", "Imitation Liegeman", "Lv 10. Battle stage: Crystal Tower",
      "Lv 10. Battle stage: Crystal Tower. KP chance: Win within 90 seconds", true },
    { "Ephemeral Vision", "Ephemeral Vision", "Lv 19. Battle stage: Crystal Tower",
      "Lv 19. Battle stage: Crystal Tower. KP chance: Win within 90 seconds", true },
    // Main Scenario 013 Chapter 6 "Seeds of Hope" (Firion, live 2026-12-28). Four boards:
    // the chapter's first board (opens on the board after the card, play box and opening
    // scene), Legendary Lake Gateway, Hidden Darkness Gateway and Encounters and Treason.
    // Every level, stage, HP, CP, Bravery, Attack, Defense, Luck and equipment line is from
    // the live VS and Opponent Info screens; the KP chance is the board's own banner (first
    // board: "KP Win within 90 seconds") or the field gateway panel (Hidden Darkness: Win
    // within 90 seconds; Legendary Lake and Encounters and Treason: BRV Break within 60 sec).
    // Chapter 6 first board (kCh6First13Def). 18 discs at entry, entry 12 (-10,-8), Stigma
    // 53 at (-6,8); disc 42 (-10,4) gives way to disc 40 (-18,4) partway through the board
    // (both late). Imitation Liegeman Lv 12 (Pandaemonium) on 3; False Hero Lv 7
    // (Pandaemonium - Top Floor) on 23; Imitation Liegeman Lv 7 (Pandaemonium) on 30;
    // Fleeting Flash Lv 7 (Pandaemonium - Top Floor) on 43; chest on 4 (500 gil); chest on
    // 50 (never opened: no neighbour); Tidus assist on 33 (a talk piece that blocks its
    // disc); Emblem on 22 (gimick_03); Stigma of Chaos on 53 (the ending captions and the
    // field lines at (319,192)).
    { "Imitation Liegeman", "Imitation Liegeman", "Lv 12. Battle stage: Pandaemonium",
      "Lv 12. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    { "False Hero", "False Hero", "Lv 7. Battle stage: Pandaemonium - Top Floor",
      "Lv 7. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds", true },
    { "Imitation Liegeman", "Imitation Liegeman", "Lv 7. Battle stage: Pandaemonium",
      "Lv 7. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 7. Battle stage: Pandaemonium - Top Floor",
      "Lv 7. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds", true },
    // Chapter 6 Legendary Lake Gateway (kCh6Lake13Def): the same 17-disc set, entry 32 and
    // Stigma disc 34 as 012's kLegendaryDef, so this 013 def is identified by piece models
    // and listed before it. Entry line "Tidus handled the other gateway, but this is another
    // obstacle..." / "I must be cautious without reinforcements."; board banner "KP BRV Break
    // within 60 sec". Fallacious Wanderer Lv 12 (Crystal World) on 4; Ephemeral Phantom Lv 12
    // (Lunar Subterrane) on 13; Ephemeral Summoner Lv 12 (Lunar Subterrane) on 20; Imaginary
    // Soldier Lv 7 (Crystal World) on 24; the ??? piece on 34 is Jecht Lv 14 (Lunar
    // Subterrane), whose victory plays the Firion/Jecht/Tidus scene, "Exited the gateway."
    // and the field scene at (268,222); chest on 5 (500 gil); Emblems on 14 (gimick_05) and
    // 23 (gimick_04).
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 12. Battle stage: Crystal World",
      "Lv 12. Battle stage: Crystal World. KP chance: BRV Break within 60 sec", true },
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 12. Battle stage: Lunar Subterrane",
      "Lv 12. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 sec", true },
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 12. Battle stage: Lunar Subterrane",
      "Lv 12. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 sec", true },
    { "Imaginary Soldier", "Imaginary Soldier", "Lv 7. Battle stage: Crystal World",
      "Lv 7. Battle stage: Crystal World. KP chance: BRV Break within 60 sec", true },
    { "Jecht", "Jecht", "Lv 14. Battle stage: Lunar Subterrane",
      "Lv 14. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 sec", true },
    // Chapter 6 Hidden Darkness Gateway (kCh6Hidden13Def): the same 18-disc set, entry 23 and
    // Stigma disc 14 as Chapter 5's Hidden Darkness and 012's; identified by piece models and
    // listed before both. Entry lines "Another gateway in a place like this? I must purge it
    // of Chaos's power." / "You're so uptight! If there're enemies, we beat 'em! ...Or that
    // not good enough?" / "That is reason enough. This is a perfect opportunity to test my
    // skills."; panel "Hidden Darkness Gateway. KP Chance: Win within 90 seconds. Rules:
    // Enabled. Skills: Enabled." Idle Sky Pirate Lv 12 (Crystal World) on 3; Transient Witch
    // Lv 12 (Lunar Subterrane) on 12; Imitation Despot Lv 12 (Kefka's Tower) on 21; Delusory
    // Dragoon Lv 7 (Pandaemonium) on 32; Imaginary Champion Lv 21 (Crystal World) on 35;
    // chest on 36 (50 gil); assist on 11 (a talk piece that blocks its disc); Emblems on 13
    // (gimick_01), 22 (gimick_05) and 33 (gimick_02); Stigma on 14 read "Level finished."
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 12. Battle stage: Crystal World",
      "Lv 12. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Transient Witch", "Transient Witch", "Lv 12. Battle stage: Lunar Subterrane",
      "Lv 12. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    { "Imitation Despot", "Imitation Despot", "Lv 12. Battle stage: Kefka's Tower",
      "Lv 12. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 7. Battle stage: Pandaemonium",
      "Lv 7. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    { "Imaginary Champion", "Imaginary Champion", "Lv 21. Battle stage: Crystal World",
      "Lv 21. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    // Chapter 6 Encounters and Treason (kCh6Enc13Def): the same 24-disc set and entry 53 as
    // 012's kEncountersDef and Chapter 5's Encounters and Treason; identified by piece models
    // and listed before both. Panel "Encounters and Treason. KP Chance: BRV Break within 60
    // sec. Rules: Enabled. Skills: Enabled." Entry line "Say, Firion, you said that creep
    // worried you, right?" Fallacious Tree Lv 11 (World of Darkness) on 13; Phantasmal Girl
    // Lv 18 (Crystal Tower) on 15; Phantasmal Girl Lv 11 (Crystal Tower) on 34; Imitation
    // Despot Lv 18 (Crystal Tower) on 51 (its fight was lost by the scripted bot; VS and
    // Opponent Info read live); the ??? piece on 31 is Ultimecia Lv 20 (World of Darkness),
    // whose victory plays the Firion/Ultimecia scene, "Exited the gateway.", the ending
    // captions ("Through his battles, Firion finds a clue...") and lands on the land of
    // discord field at (268,329); disc 30's battle piece (model enemy04) was never reached
    // and is tabled as a generic manikin; chest on 50; assist on 20; Emblem on 33
    // (gimick_04); hidden switch pieces on 21 (gimick_05) and 40 (gimick_06).
    { "Fallacious Tree", "Fallacious Tree", "Lv 11. Battle stage: World of Darkness",
      "Lv 11. Battle stage: World of Darkness. KP chance: BRV Break within 60 sec", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 18. Battle stage: Crystal Tower",
      "Lv 18. Battle stage: Crystal Tower. KP chance: BRV Break within 60 sec", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 11. Battle stage: Crystal Tower",
      "Lv 11. Battle stage: Crystal Tower. KP chance: BRV Break within 60 sec", true },
    { "Imitation Despot", "Imitation Despot", "Lv 18. Battle stage: Crystal Tower",
      "Lv 18. Battle stage: Crystal Tower. KP chance: BRV Break within 60 sec", true },
    { "Ultimecia", "Ultimecia", "Lv 20. Battle stage: World of Darkness",
      "Lv 20. Battle stage: World of Darkness. KP chance: BRV Break within 60 sec", true },
    // Main Scenario 013 Chapter 7 "Resolve for Seclusion" (Squall Leonhart, live 2026-12-28).
    // The chapter's first board (kCh7First13Def) opens on the board after the card, play box
    // and opening scene; board banner "KP Win within 90 seconds" ("Physical Critical Rate Up").
    // Capricious Thief Lv 12 (Crystal World) on 22; Transient Witch Lv 6 (Crystal World) on
    // 24; Transient Lion Lv 6 (Order's Sanctuary) on 40; chest on 41 (500 gil); Emblem on 21
    // (gimick_02); Stigma of Chaos on 25 (the finish: "Level finished." then the field lines
    // "So the next gateway will be―" / "That's three down! And I'm taking all of them! You
    // can't stop me!" / "What? Hey, I found that one first! You're not taking that one from
    // me!" / "(...They're still around?)" at (122,-292)). The battle piece on 0 (model
    // enemy00) has no neighbour in the set and was never reached, so it is tabled as a
    // generic manikin.
    { "Capricious Thief", "Capricious Thief", "Lv 12. Battle stage: Crystal World",
      "Lv 12. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Transient Witch", "Transient Witch", "Lv 6. Battle stage: Crystal World",
      "Lv 6. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Transient Lion", "Transient Lion", "Lv 6. Battle stage: Order's Sanctuary",
      "Lv 6. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    // Main Scenario 013 Chapter 6's Gateway of the Great Will and The Gateway of Wails
    // (live 2026-12-29). Great Will (kCh6GW13Def): Delusory Dragoon Lv 11 (Phantom Train)
    // on 22; Fallacious Wanderer Lv 18 (Order's Sanctuary) on 24; Capricious Reaper Lv 18
    // (Phantom Train) on 42; Counterfeit Youth Lv 18 (Order's Sanctuary) on 44; Stigma of
    // Chaos on 4; chest on 45 (500 gil); Emblem on 32 (gimick_01). The Gateway of Wails
    // (kCh6Wails13Def): Fallacious Wanderer Lv 18 (Orphan's Cradle) on 14; Delusory Warlock
    // Lv 18 (Orphan's Cradle) on 12; False Stalwart Lv 18 (Phantom Train) on 30; Delusory
    // Warlock Lv 11 (Phantom Train) on 42; the ??? piece on 40 is The Emperor Lv 22
    // (Pandaemonium), whose victory plays the chapter ending; chests on 2 and 43 (500 gil
    // each); Emblem on 32 (gimick_01).
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 11. Battle stage: Phantom Train",
      "Lv 11. Battle stage: Phantom Train. KP chance: Win within 90 seconds", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 18. Battle stage: Phantom Train",
      "Lv 18. Battle stage: Phantom Train. KP chance: Win within 90 seconds", true },
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 18. Battle stage: Order's Sanctuary",
      "Lv 18. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Counterfeit Youth", "Counterfeit Youth", "Lv 18. Battle stage: Order's Sanctuary",
      "Lv 18. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 18. Battle stage: Orphan's Cradle",
      "Lv 18. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds", true },
    { "Delusory Warlock", "Delusory Warlock", "Lv 18. Battle stage: Orphan's Cradle",
      "Lv 18. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds", true },
    { "False Stalwart", "False Stalwart", "Lv 18. Battle stage: Phantom Train",
      "Lv 18. Battle stage: Phantom Train. KP chance: Win within 90 seconds", true },
    { "Delusory Warlock", "Delusory Warlock", "Lv 11. Battle stage: Phantom Train",
      "Lv 11. Battle stage: Phantom Train. KP chance: Win within 90 seconds", true },
    { "The Emperor", "The Emperor", "Lv 22. Battle stage: Pandaemonium",
      "Lv 22. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    // Main Scenario 013 Chapter 7's Northern Mirage Gateway, Eastern Mirage Gateway and
    // The Flowing Spring (live 2026-12-29). Northern Mirage (kCh7North13Def): Ephemeral
    // Summoner Lv 6 (Order's Sanctuary) on 5; Imitation Liegeman Lv 12 (The Rift) on 12;
    // Fallacious Tree Lv 6 (M.S. Prima Vista) on 32; Transient Gunner Lv 12 (M.S. Prima
    // Vista) on 53; Stigma of Chaos on 6; chest on 43; Emblems on 14 (gimick_01) and 52
    // (gimick_02); disc 25 (model enemy06) is isolated and tabled as a generic manikin.
    // Eastern Mirage (kCh7East13Def): Transient Lion Lv 12 (Old Chaos Shrine) on 13;
    // Imaginary Brawler Lv 12 (The Rift) on 15; Imaginary Brawler Lv 6 (Old Chaos
    // Shrine) on 33; Fallacious Wanderer Lv 6 (Old Chaos Shrine) on 35; Capricious
    // Reaper Lv 6 (The Rift) on 54; the ??? piece on 64 is Kuja Lv 17 (The Rift), whose
    // victory plays the Kuja/Ultimecia scene (with a movie the headless core cannot
    // finish) and the chapter-7 field; Emblems on 24 (gimick_01) and 25 (gimick_03).
    // The Flowing Spring (kCh7Flow13Def): False Stalwart Lv 12 (Order's Sanctuary) on
    // 13; Transient Witch Lv 12 (Order's Sanctuary) on 33; Fallacious Wanderer Lv 6
    // (Pandaemonium - Top Floor) on 31; Idle Sky Pirate Lv 6 (Pandaemonium - Top Floor)
    // on 51; Stigma of Chaos on 25; chest on 2 (50 gil); Emblem on 42 (gimick_01).
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 6. Battle stage: Order's Sanctuary",
      "Lv 6. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Imitation Liegeman", "Imitation Liegeman", "Lv 12. Battle stage: The Rift",
      "Lv 12. Battle stage: The Rift. KP chance: Win within 90 seconds", true },
    { "Fallacious Tree", "Fallacious Tree", "Lv 6. Battle stage: M.S. Prima Vista",
      "Lv 6. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds", true },
    { "Transient Gunner", "Transient Gunner", "Lv 12. Battle stage: M.S. Prima Vista",
      "Lv 12. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds", true },
    { "Transient Lion", "Transient Lion", "Lv 12. Battle stage: Old Chaos Shrine",
      "Lv 12. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 12. Battle stage: The Rift",
      "Lv 12. Battle stage: The Rift. KP chance: Win within 90 seconds", true },
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 6. Battle stage: Old Chaos Shrine",
      "Lv 6. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 6. Battle stage: Old Chaos Shrine",
      "Lv 6. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 6. Battle stage: The Rift",
      "Lv 6. Battle stage: The Rift. KP chance: Win within 90 seconds", true },
    { "Kuja", "Kuja", "Lv 17. Battle stage: The Rift",
      "Lv 17. Battle stage: The Rift. KP chance: Win within 90 seconds", true },
    { "False Stalwart", "False Stalwart", "Lv 12. Battle stage: Order's Sanctuary",
      "Lv 12. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Transient Witch", "Transient Witch", "Lv 12. Battle stage: Order's Sanctuary",
      "Lv 12. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 6. Battle stage: Pandaemonium - Top Floor",
      "Lv 6. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 6. Battle stage: Pandaemonium - Top Floor",
      "Lv 6. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds", true },
    // Main Scenario 013 Chapter 7: Forgotten Trail, Northern Lufenia Gateway and
    // Southern Lufenia Gateway (live 2026-12-29). Forgotten Trail (kCh7Ft13Def):
    // False Hero Lv 13 (Planet's Core) on 14; Transient Lion Lv 19 (Pandaemonium -
    // Top Floor) on 15; Fleeting Flash Lv 13 (World of Darkness) on 20; Imitation
    // Despot Lv 24 (World of Darkness) on 42; ??? on 16 is Warrior of Light Lv 20
    // (Crystal World); chest on 52; Emblem (gimick_03) shares disc 14 with the
    // battle piece, and Emblem (gimick_01) is on 32; disc 40 (enemy01) is isolated
    // and tabled as a generic manikin. Northern Lufenia Gateway (kCh7Nl13Def):
    // Phantasmal Harlequin Lv 13 (Ultimecia's Castle) on 2; Fallacious Wanderer
    // Lv 13 (Ultimecia's Castle) on 13; Transient Witch Lv 19 (M.S. Prima Vista)
    // on 42; False Hero Lv 19 (M.S. Prima Vista) on 61; Stigma of Chaos on 10;
    // chest on 60; Emblems on 12 (gimick_01) and 51 (gimick_02). Southern Lufenia
    // Gateway (kCh7Sl13Def): Transient Gunner Lv 19 (M.S. Prima Vista) on 0;
    // Transient Witch Lv 13 (M.S. Prima Vista) on 20; Fallacious Wanderer Lv 13
    // (Ultimecia's Castle) on 2; Phantasmal Harlequin Lv 13 (Ultimecia's Castle)
    // on 35; Imitation Liegeman Lv 19 (M.S. Prima Vista) on 13; ??? on 30 is
    // Ultimecia Lv 22 (Ultimecia's Castle); Emblems on 11 (gimick_03) and 12
    // (gimick_01).
    { "False Hero", "False Hero", "Lv 13. Battle stage: Planet's Core",
      "Lv 13. Battle stage: Planet's Core. KP chance: Win within 90 seconds", true },
    { "Transient Lion", "Transient Lion", "Lv 19. Battle stage: Pandaemonium - Top Floor",
      "Lv 19. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 13. Battle stage: World of Darkness",
      "Lv 13. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Imitation Despot", "Imitation Despot", "Lv 24. Battle stage: World of Darkness",
      "Lv 24. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 13. Battle stage: Ultimecia's Castle",
      "Lv 13. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds", true },
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 13. Battle stage: Ultimecia's Castle",
      "Lv 13. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds", true },
    { "Transient Witch", "Transient Witch", "Lv 19. Battle stage: M.S. Prima Vista",
      "Lv 19. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds", true },
    { "False Hero", "False Hero", "Lv 19. Battle stage: M.S. Prima Vista",
      "Lv 19. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds", true },
    { "Transient Gunner", "Transient Gunner", "Lv 19. Battle stage: M.S. Prima Vista",
      "Lv 19. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds", true },
    { "Transient Witch", "Transient Witch", "Lv 13. Battle stage: M.S. Prima Vista",
      "Lv 13. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds", true },
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 13. Battle stage: Ultimecia's Castle",
      "Lv 13. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 13. Battle stage: Ultimecia's Castle",
      "Lv 13. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds", true },
    { "Imitation Liegeman", "Imitation Liegeman", "Lv 19. Battle stage: M.S. Prima Vista",
      "Lv 19. Battle stage: M.S. Prima Vista. KP chance: Win within 90 seconds", true },
    // Scenario 013 Epilogue boards (live 2026-12-29): names, levels and stages are the live
    // "versus" lines; the KP chance is the gateway panel's ("BRV Break within 60 sec." on
    // Gateway of Artificial Life, "Win within 90 seconds" on Confinement and Flight).
    { "Fallacious Tree", "Fallacious Tree", "Lv 18. Battle stage: World of Darkness",
      "Lv 18. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 23. Battle stage: Empyreal Paradox",
      "Lv 23. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 24. Battle stage: World of Darkness",
      "Lv 24. Battle stage: World of Darkness. KP chance: BRV Break within 60 seconds", true },
    { "Transient Witch", "Transient Witch", "Lv 28. Battle stage: World of Darkness",
      "Lv 28. Battle stage: World of Darkness. KP chance: BRV Break within 60 seconds", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 24. Battle stage: Crystal World",
      "Lv 24. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 28. Battle stage: The Rift",
      "Lv 28. Battle stage: The Rift. KP chance: Win within 90 seconds", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 38. Battle stage: Ultimecia's Castle",
      "Lv 38. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 31. Battle stage: Planet's Core",
      "Lv 31. Battle stage: Planet's Core. KP chance: Win within 90 seconds", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 37. Battle stage: Kefka's Tower",
      "Lv 37. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds", true },
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 37. Battle stage: Old Chaos Shrine",
      "Lv 37. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Delusory Warlock", "Delusory Warlock", "Lv 41. Battle stage: Kefka's Tower",
      "Lv 41. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds", true },
    // Main Scenario 013 Chapter 8 "Trust" (live 2026-12-29). Levels and stages are the live
    // VS and Opponent Info screens; the KP chance is the board's own top-left banner
    // ("KP Win within 90 seconds" on Gateway to a Micro Desert and Gateway of Trials; "KP BRV
    // Break within 60 sec" on Chapter 8's Southern Lufenia Gateway, also its field panel).
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 12. Battle stage: Lunar Subterrane",
      "Lv 12. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 6. Battle stage: Pandaemonium",
      "Lv 6. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 6. Battle stage: Pandaemonium",
      "Lv 6. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 6. Battle stage: Pandaemonium - Top Floor",
      "Lv 6. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds", true },
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 12. Battle stage: Pandaemonium - Top Floor",
      "Lv 12. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 12. Battle stage: Order's Sanctuary",
      "Lv 12. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Delusory Knight", "Delusory Knight", "Lv 6. Battle stage: Order's Sanctuary",
      "Lv 6. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 6. Battle stage: Order's Sanctuary",
      "Lv 6. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 9. Battle stage: Ultimecia's Castle",
      "Lv 9. Battle stage: Ultimecia's Castle. KP chance: BRV Break within 60 sec", true },
    { "Imitation Despot", "Imitation Despot", "Lv 9. Battle stage: Pandaemonium",
      "Lv 9. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 14. Battle stage: Pandaemonium - Top Floor",
      "Lv 14. Battle stage: Pandaemonium - Top Floor. KP chance: BRV Break within 60 sec", true },
    { "Transient Lion", "Transient Lion", "Lv 14. Battle stage: Pandaemonium - Top Floor",
      "Lv 14. Battle stage: Pandaemonium - Top Floor. KP chance: BRV Break within 60 sec", true },
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 14. Battle stage: Old Chaos Shrine",
      "Lv 14. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec", true },
    // Main Scenario 013 Chapter 8's Ryukahn Gateway (live 2026-12-30): Fleeting Flash Lv 14
    // (Pandaemonium) on 14, Delusory Knight Lv 9 (Kefka's Tower) on 21, Counterfeit Youth
    // Lv 14 (Old Chaos Shrine) on 50, Capricious Thief Lv 9 (Ultimecia's Castle) on 34,
    // Squall assist on 36, chest (50 gil) on 16, Stigma on 2; every prompt takes the board
    // panel's KP chance, BRV Break within 60 sec.
    { "Fleeting Flash", "Fleeting Flash", "Lv 14. Battle stage: Pandaemonium",
      "Lv 14. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec", true },
    { "Delusory Knight", "Delusory Knight", "Lv 9. Battle stage: Kefka's Tower",
      "Lv 9. Battle stage: Kefka's Tower. KP chance: BRV Break within 60 sec", true },
    { "Capricious Thief", "Capricious Thief", "Lv 9. Battle stage: Ultimecia's Castle",
      "Lv 9. Battle stage: Ultimecia's Castle. KP chance: BRV Break within 60 sec", true },
    { "Counterfeit Youth", "Counterfeit Youth", "Lv 14. Battle stage: Old Chaos Shrine",
      "Lv 14. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec", true },
    { "Squall", "Squall", "Assist Character", nullptr, true },
    // Scenario 013 Epilogue final four (live 2026-12-30): the Gateway of Infernos board.
    // Field panel: "Gateway of Infernos. KP Chance: BRV Break within 60 sec. Rules:
    // Enabled. Skills: Enabled." All prompts take that KP chance.
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 37. Battle stage: Ultimecia's Castle",
      "Lv 37. Battle stage: Ultimecia's Castle. KP chance: BRV Break within 60 seconds", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 31. Battle stage: Lunar Subterrane",
      "Lv 31. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 seconds", true },
    { "Fallacious Tree", "Fallacious Tree", "Lv 42. Battle stage: Pandaemonium",
      "Lv 42. Battle stage: Pandaemonium. KP chance: BRV Break within 60 seconds", true },
    { "Counterfeit Youth", "Counterfeit Youth", "Lv 37. Battle stage: World of Darkness",
      "Lv 37. Battle stage: World of Darkness. KP chance: BRV Break within 60 seconds", true },
    { "Delusory Knight", "Delusory Knight", "Lv 37. Battle stage: Old Chaos Shrine",
      "Lv 37. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 seconds", true },
    { "Golbez", "Golbez", "Lv 39. Battle stage: Lunar Subterrane",
      "Lv 39. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 seconds", true },
    // The assist is randomly assigned on each entry of the Epilogue gateways (guide 2.11.0),
    // so the assist discs on these boards are kPieceNone and the game's own name is read live.
    // Pervasive Sorrow (island 6; field panel: "Pervasive Sorrow. KP Chance: Win within
    // 90 seconds. Rules: Enabled. Skills: Enabled.").
    { "Transient Witch", "Transient Witch", "Lv 31. Battle stage: Old Chaos Shrine",
      "Lv 31. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Imitation Liegeman", "Imitation Liegeman", "Lv 37. Battle stage: Crystal World",
      "Lv 37. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 44. Battle stage: Planet's Core",
      "Lv 44. Battle stage: Planet's Core. KP chance: Win within 90 seconds", true },
    { "False Hero", "False Hero", "Lv 37. Battle stage: Lunar Subterrane",
      "Lv 37. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    { "The Emperor", "The Emperor", "Lv 45. Battle stage: Pandaemonium",
      "Lv 45. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    // Solitary Salvation (island 5; field panel: "Solitary Salvation. KP Chance: Win within
    // 90 seconds. Rules: Enabled. Skills: Enabled.").
    { "Imitation Despot", "Imitation Despot", "Lv 37. Battle stage: Pandaemonium",
      "Lv 37. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 46. Battle stage: World of Darkness",
      "Lv 46. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Imaginary Champion", "Imaginary Champion", "Lv 46. Battle stage: Old Chaos Shrine",
      "Lv 46. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 46. Battle stage: The Rift",
      "Lv 46. Battle stage: The Rift. KP chance: Win within 90 seconds", true },
    { "Garland", "Garland", "Lv 48. Battle stage: Old Chaos Shrine",
      "Lv 48. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    // Edge of Discord (island 3; field panel: "Edge of Discord. KP Chance: Win battle. Rules:
    // Disabled. Skills: Disabled."). Floors 1 and 2 end on a Stigma of Chaos that moves to
    // the next floor ("Engaging this piece moves to the next floor").
    { "False Hero", "False Hero", "Lv 41. Battle stage: Old Chaos Shrine",
      "Lv 41. Battle stage: Old Chaos Shrine. KP chance: Win battle", true },
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 40. Battle stage: Dream's End",
      "Lv 40. Battle stage: Dream's End. KP chance: Win battle", true },
    { "Imitation Liegeman", "Imitation Liegeman", "Lv 41. Battle stage: Pandaemonium",
      "Lv 41. Battle stage: Pandaemonium. KP chance: Win battle", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 39. Battle stage: Orphan's Cradle",
      "Lv 39. Battle stage: Orphan's Cradle. KP chance: Win battle", true },
    { "Stigma of Chaos", "Stigma of Chaos", "Engaging this piece moves to the next floor",
      nullptr, true },
    { "Transient Lion", "Transient Lion", "Lv 43. Battle stage: Ultimecia's Castle",
      "Lv 43. Battle stage: Ultimecia's Castle. KP chance: Win battle", true },
    { "Capricious Thief", "Capricious Thief", "Lv 43. Battle stage: M.S. Prima Vista",
      "Lv 43. Battle stage: M.S. Prima Vista. KP chance: Win battle", true },
    { "Imitation Liegeman", "Imitation Liegeman", "Lv 41. Battle stage: Pandaemonium",
      "Lv 41. Battle stage: Pandaemonium. KP chance: Win battle", true },
    { "Imaginary Soldier", "Imaginary Soldier", "Lv 43. Battle stage: Planet's Core",
      "Lv 43. Battle stage: Planet's Core. KP chance: Win battle", true },
    { "Delusory Knight", "Delusory Knight", "Lv 42. Battle stage: Lunar Subterrane",
      "Lv 42. Battle stage: Lunar Subterrane. KP chance: Win battle", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 39. Battle stage: Lunar Subterrane",
      "Lv 39. Battle stage: Lunar Subterrane. KP chance: Win battle", true },
    // Main Scenario 013 Chapter 8 "Trust", the post-Garland Land of Discord maps (live
    // 2026-12-30). VS and Opponent Info screens read every level and stage; the prompt's KP
    // chance is the gateway panel's own "Win within 90 seconds" on both gateways
    // ("Gateway of the Great Will. KP Chance: Win within 90 seconds." / "Inherited Memories.
    // KP Chance: Win within 90 seconds.").
    // Gateway of the Great Will (18 discs, entry 40, Stigma 4): Fallacious Tree Lv 9
    // (Dream's End) on 13, Transient Gunner Lv 14 (Empyreal Paradox) on 20, Capricious Reaper
    // Lv 14 (World of Darkness) on 22, Imaginary Brawler Lv 14 (Empyreal Paradox) on 42,
    // Transient Witch Lv 24 (World of Darkness) on 44, chest on 45 (500 gil), Emblem on 34,
    // Squall assist on 33.
    { "Fallacious Tree", "Fallacious Tree", "Lv 9. Battle stage: Dream's End",
      "Lv 9. Battle stage: Dream's End. KP chance: Win within 90 seconds", true },
    { "Transient Gunner", "Transient Gunner", "Lv 14. Battle stage: Empyreal Paradox",
      "Lv 14. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 14. Battle stage: World of Darkness",
      "Lv 14. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 14. Battle stage: Empyreal Paradox",
      "Lv 14. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds", true },
    { "Transient Witch", "Transient Witch", "Lv 24. Battle stage: World of Darkness",
      "Lv 24. Battle stage: World of Darkness. KP chance: Win within 90 seconds", true },
    // Inherited Memories (20 discs, entry 43, Stigma 0 — the Stigma engages Kuja Lv 22,
    // Crystal World, HP 2882, CP 355, Bravery 374, Attack 42, Defense 39, Luck 21, Flamescepter
    // 1 of 4): Counterfeit Wraith Lv 18 (Empyreal Paradox) on 4, Capricious Reaper Lv 14
    // (Empyreal Paradox) on 12, Fallacious Tree Lv 18 (Empyreal Paradox) on 21, Delusory
    // Knight Lv 14 (Crystal World) on 23, Fleeting Flash Lv 18 (Crystal World) on 32,
    // Emblems on 22 and 33, Kain assist on 44.
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 18. Battle stage: Empyreal Paradox",
      "Lv 18. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 14. Battle stage: Empyreal Paradox",
      "Lv 14. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds", true },
    { "Fallacious Tree", "Fallacious Tree", "Lv 18. Battle stage: Empyreal Paradox",
      "Lv 18. Battle stage: Empyreal Paradox. KP chance: Win within 90 seconds", true },
    { "Delusory Knight", "Delusory Knight", "Lv 14. Battle stage: Crystal World",
      "Lv 14. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 18. Battle stage: Crystal World",
      "Lv 18. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    // Main Scenario 013 Chapter 9 "A Treasure Hunt" first board (live 2026-12-30): the board
    // entered from the chapter opening has no gateway panel; its top-left banner reads "KP Win
    // within 90 seconds" and on entry a Bonus Line banner ("Bonus Line applied: Initial KP is
    // now -98 KP!"). Ephemeral Summoner Lv 13 (Kefka's Tower) on 11, Fleeting Flash Lv 7
    // (Orphan's Cradle) on 13, Fallacious Wanderer Lv 7 (Kefka's Tower) on 15.
    { "Ephemeral Summoner", "Ephemeral Summoner", "Lv 13. Battle stage: Kefka's Tower",
      "Lv 13. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds", true },
    { "Fleeting Flash", "Fleeting Flash", "Lv 7. Battle stage: Orphan's Cradle",
      "Lv 7. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds", true },
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 7. Battle stage: Kefka's Tower",
      "Lv 7. Battle stage: Kefka's Tower. KP chance: Win within 90 seconds", true },
    // Main Scenario 013 Chapter 9 "A Treasure Hunt": Confinement and Flight (live 2026-12-30,
    // field panel "Confinement and Flight. KP Chance: BRV Break within 60 sec."). The piece on
    // 12 is a two-round party battle (pt1): Imaginary Champion Lv 13 (Crystal Tower), then
    // Fallacious Tree Lv 13 (Dream's End); the prompt names the first form, as the game does.
    { "Imaginary Champion", "Imaginary Champion", "Lv 13. Battle stage: Crystal Tower",
      "Lv 13. Battle stage: Crystal Tower. KP chance: BRV Break within 60 sec", true },
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 7. Battle stage: Kefka's Tower",
      "Lv 7. Battle stage: Kefka's Tower. KP chance: BRV Break within 60 sec", true },
    { "Fallacious Tree", "Fallacious Tree", "Lv 7. Battle stage: Dream's End",
      "Lv 7. Battle stage: Dream's End. KP chance: BRV Break within 60 sec", true },
    { "Delusory Knight", "Delusory Knight", "Lv 13. Battle stage: Orphan's Cradle",
      "Lv 13. Battle stage: Orphan's Cradle. KP chance: BRV Break within 60 sec", true },
    // Main Scenario 013 Chapter 9 "A Treasure Hunt": Gateway of Sullen Eyes (live 2026-12-30,
    // field panel "Gateway of Sullen Eyes. KP Chance: Win within 90 seconds."). The piece on 33
    // is a two-round party battle (pt1): Imaginary Soldier Lv 13 (Pandaemonium), then Imitation
    // Liegeman Lv 13 (Crystal Tower; HP 53, CP 344, Bravery 879, Attack 24, Defense 17, Luck 16,
    // Cracked Shield 1 of 3 — not won in the walk, scoped negative).
    { "Fallacious Tree", "Fallacious Tree", "Lv 7. Battle stage: Planet's Core",
      "Lv 7. Battle stage: Planet's Core. KP chance: Win within 90 seconds", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 13. Battle stage: Crystal Tower",
      "Lv 13. Battle stage: Crystal Tower. KP chance: Win within 90 seconds", true },
    { "Delusory Warlock", "Delusory Warlock", "Lv 7. Battle stage: Pandaemonium",
      "Lv 7. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    { "Imaginary Soldier", "Imaginary Soldier", "Lv 13. Battle stage: Pandaemonium",
      "Lv 13. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    // Main Scenario 013 Chapter 9 "A Treasure Hunt": Inherited Memories (live 2026-12-30, field
    // panel "Inherited Memories. KP Chance: Win within 90 seconds."). The piece on 1 is a
    // two-round party battle (pt1): Capricious Reaper Lv 12 (Lunar Subterrane), then Fallacious
    // Tree Lv 17 (Sky Fortress Bahamut).
    { "Capricious Reaper", "Capricious Reaper", "Lv 12. Battle stage: Lunar Subterrane",
      "Lv 12. Battle stage: Lunar Subterrane. KP chance: Win within 90 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 12. Battle stage: Pandaemonium - Top Floor",
      "Lv 12. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds", true },
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 17. Battle stage: Pandaemonium - Top Floor",
      "Lv 17. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds", true },
    { "Imitation Liegeman", "Imitation Liegeman", "Lv 17. Battle stage: Sky Fortress Bahamut",
      "Lv 17. Battle stage: Sky Fortress Bahamut. KP chance: Win within 90 seconds", true },
    // Main Scenario 013 Chapter 9 "A Treasure Hunt": Gateway of the Great Will (live
    // 2026-12-31, field gateway panel "Gateway of the Great Will"; board entered after the warp
    // to Shinryu's Isle). Fallacious Tree Lv 17 (The Rift) on 22; Capricious Thief Lv 12
    // (Orphan's Cradle) on 42; Phantasmal Girl Lv 12 (Pandaemonium - Top Floor) on 44, a
    // three-round piece: round two Imitation Liegeman Lv 17 (Orphan's Cradle), round three
    // Fallacious Wanderer Lv 17 (Pandaemonium - Top Floor); Emblem on 32 (gimick_01, named live);
    // Stigma on 4.
    { "Fallacious Tree", "Fallacious Tree", "Lv 17. Battle stage: The Rift",
      "Lv 17. Battle stage: The Rift. KP chance: Win within 90 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 12. Battle stage: Orphan's Cradle",
      "Lv 12. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 12. Battle stage: Pandaemonium - Top Floor",
      "Lv 12. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds", true },
    // Main Scenario 013 Chapter 9 "A Treasure Hunt": Ryukahn Gateway (live 2026-12-31; field
    // panel "Ryukahn Gateway. KP Chance: Win within 90 seconds. Rules: Enabled. Skills: Enabled.",
    // entered on foot across Shinryu's Isle's mainland). Three-round piece on 15 whose rounds
    // are Phantasmal Girl Lv 12 (The Rift), Imaginary Champion Lv 17 (Sky Fortress Bahamut)
    // and Counterfeit Wraith Lv 17 (Crystal World); Fallacious Tree Lv 17 (Sky Fortress
    // Bahamut) on 31; Delusory Warlock Lv 12 (Ultimecia's Castle) on 35. The Squall assist on
    // 36 reuses kPiece13C8RyuSquall.
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 12. Battle stage: The Rift",
      "Lv 12. Battle stage: The Rift. KP chance: Win within 90 seconds", true },
    { "Imaginary Champion", "Imaginary Champion", "Lv 17. Battle stage: Sky Fortress Bahamut",
      "Lv 17. Battle stage: Sky Fortress Bahamut. KP chance: Win within 90 seconds", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 17. Battle stage: Crystal World",
      "Lv 17. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Fallacious Tree", "Fallacious Tree", "Lv 17. Battle stage: Sky Fortress Bahamut",
      "Lv 17. Battle stage: Sky Fortress Bahamut. KP chance: Win within 90 seconds", true },
    { "Delusory Warlock", "Delusory Warlock", "Lv 12. Battle stage: Ultimecia's Castle",
      "Lv 12. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds", true },
    // Main Scenario 013 Chapter 9 "A Treasure Hunt": Gateway of Artificial Life (live
    // 2026-12-31; field panel "Gateway of Artificial Life.", the chapter's Exdeath finale).
    // Imaginary Champion Lv 16 (The Rift) on 32; Delusory Warlock Lv 16 (Orphan's Cradle) on
    // 35; False Stalwart Lv 28 (Crystal World) on 15; the two-round party piece on 43 is
    // Delusory Warlock Lv 22 (Orphan's Cradle) then False Stalwart Lv 22 (Pandaemonium - Top
    // Floor); the finish piece on 36 (a ??? step) is Exdeath Lv 25 (The Rift).
    { "Imaginary Champion", "Imaginary Champion", "Lv 16. Battle stage: The Rift",
      "Lv 16. Battle stage: The Rift. KP chance: Win within 90 seconds", true },
    { "Delusory Warlock", "Delusory Warlock", "Lv 16. Battle stage: Orphan's Cradle",
      "Lv 16. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds", true },
    { "False Stalwart", "False Stalwart", "Lv 28. Battle stage: Crystal World",
      "Lv 28. Battle stage: Crystal World. KP chance: Win within 90 seconds", true },
    { "Delusory Warlock", "Delusory Warlock", "Lv 22. Battle stage: Orphan's Cradle",
      "Lv 22. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds", true },
    { "False Stalwart", "False Stalwart", "Lv 22. Battle stage: Pandaemonium - Top Floor",
      "Lv 22. Battle stage: Pandaemonium - Top Floor. KP chance: Win within 90 seconds", true },
    { "Exdeath", "Exdeath", "Lv 25. Battle stage: The Rift",
      "Lv 25. Battle stage: The Rift. KP chance: Win within 90 seconds", true },
    // Main Scenario 013 Chapter 10 "Champions of Her Will" (live 2026-12-30):
    // chapter-opening board, Gateway of the Damned, Southern Lufenia Gateway,
    // Conquered Trials Gateway, Conflicting Virtues and Pervasive Sorrow.
    { "False Stalwart", "False Stalwart", "Lv 13. Battle stage: Order's Sanctuary",
      "Lv 13. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "False Stalwart", "False Stalwart", "Lv 7. Battle stage: Order's Sanctuary",
      "Lv 7. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "False Hero", "False Hero", "Lv 7. Battle stage: Order's Sanctuary",
      "Lv 7. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Delusory Warlock", "Delusory Warlock", "Lv 7. Battle stage: Order's Sanctuary",
      "Lv 7. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Garland", "Garland", "Lv 17. Battle stage: Order's Sanctuary",
      "Lv 17. Battle stage: Order's Sanctuary. KP chance: Win within 90 seconds", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 13. Battle stage: Pandaemonium - Top Floor",
      "Lv 13. Battle stage: Pandaemonium - Top Floor. KP chance: BRV Break within 60 sec", true },
    { "Transient Witch", "Transient Witch", "Lv 7. Battle stage: Old Chaos Shrine",
      "Lv 7. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec", true },
    { "False Stalwart", "False Stalwart", "Lv 7. Battle stage: Pandaemonium - Top Floor",
      "Lv 7. Battle stage: Pandaemonium - Top Floor. KP chance: BRV Break within 60 sec", true },
    { "Transient Lion", "Transient Lion", "Lv 13. Battle stage: Old Chaos Shrine",
      "Lv 13. Battle stage: Old Chaos Shrine. KP chance: BRV Break within 60 sec", true },
    { "Sephiroth", "Sephiroth", "Lv 17. Battle stage: Planet's Core",
      "Lv 17. Battle stage: Planet's Core. KP chance: BRV Break within 60 sec", true },
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 7. Battle stage: Ultimecia's Castle",
      "Lv 7. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds", true },
    { "Transient Witch", "Transient Witch", "Lv 7. Battle stage: Dream's End",
      "Lv 7. Battle stage: Dream's End. KP chance: Win within 90 seconds", true },
    { "Delusory Dragoon", "Delusory Dragoon", "Lv 13. Battle stage: Dream's End",
      "Lv 13. Battle stage: Dream's End. KP chance: Win within 90 seconds", true },
    { "Imaginary Brawler", "Imaginary Brawler", "Lv 13. Battle stage: Old Chaos Shrine",
      "Lv 13. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Ultimecia", "Ultimecia", "Lv 19. Battle stage: Ultimecia's Castle",
      "Lv 19. Battle stage: Ultimecia's Castle. KP chance: Win within 90 seconds", true },
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 12. Battle stage: Lunar Subterrane",
      "Lv 12. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 sec", true },
    { "Imitation Despot", "Imitation Despot", "Lv 20. Battle stage: Ultimecia's Castle",
      "Lv 20. Battle stage: Ultimecia's Castle. KP chance: BRV Break within 60 sec", true },
    { "False Stalwart", "False Stalwart", "Lv 12. Battle stage: Ultimecia's Castle",
      "Lv 12. Battle stage: Ultimecia's Castle. KP chance: BRV Break within 60 sec", true },
    { "Delusory Warlock", "Delusory Warlock", "Lv 27. Battle stage: Lunar Subterrane",
      "Lv 27. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 sec", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 20. Battle stage: Lunar Subterrane",
      "Lv 20. Battle stage: Lunar Subterrane. KP chance: BRV Break within 60 sec", true },
    { "Imaginary Champion", "Imaginary Champion", "Lv 20. Battle stage: Orphan's Cradle",
      "Lv 20. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 12. Battle stage: Orphan's Cradle",
      "Lv 12. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds", true },
    { "False Stalwart", "False Stalwart", "Lv 14. Battle stage: Phantom Train",
      "Lv 14. Battle stage: Phantom Train. KP chance: Win within 90 seconds", true },
    { "Phantasmal Girl", "Phantasmal Girl", "Lv 20. Battle stage: Orphan's Cradle",
      "Lv 20. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds", true },
    { "Imitation Despot", "Imitation Despot", "Lv 12. Battle stage: Phantom Train",
      "Lv 12. Battle stage: Phantom Train. KP chance: Win within 90 seconds", true },
    { "The Emperor", "The Emperor", "Lv 24. Battle stage: Pandaemonium",
      "Lv 24. Battle stage: Pandaemonium. KP chance: Win within 90 seconds", true },
    { "False Stalwart", "False Stalwart", "Lv 20. Battle stage: Old Chaos Shrine",
      "Lv 20. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    { "Fallacious Tree", "Fallacious Tree", "Lv 20. Battle stage: Phantom Train",
      "Lv 20. Battle stage: Phantom Train. KP chance: Win within 90 seconds", true },
    { "Transient Gunner", "Transient Gunner", "Lv 20. Battle stage: Orphan's Cradle",
      "Lv 20. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 20. Battle stage: Orphan's Cradle",
      "Lv 20. Battle stage: Orphan's Cradle. KP chance: Win within 90 seconds", true },
    { "Garland", "Garland", "Lv 26. Battle stage: Old Chaos Shrine",
      "Lv 26. Battle stage: Old Chaos Shrine. KP chance: Win within 90 seconds", true },
    // Scenario 000's Gateway to Departure (live 2026-12-31 on the 100% save): the gate panel
    // reads "KP Chance: BRV Break within 30 sec", so the prompts carry that chance. Names,
    // levels and stages are the VS screens' and Opponent Info pages' text; the party battle's
    // three rounds are listed in the order they were fought.
    { "Fleeting Flash", "Fleeting Flash", "Lv 39. Battle stage: Orphan's Cradle",
      "Lv 39. Battle stage: Orphan's Cradle. KP chance: BRV Break within 30 seconds", true },
    { "Idle Sky Pirate", "Idle Sky Pirate", "Lv 39. Battle stage: Sky Fortress Bahamut",
      "Lv 39. Battle stage: Sky Fortress Bahamut. KP chance: BRV Break within 30 seconds", true },
    { "Fallacious Tree and Phantasmal Harlequin and Imaginary Champion",
      "Fallacious Tree and Phantasmal Harlequin and Imaginary Champion",
      "Lv 51 and Lv 51 and Lv 51. Battle stages: The Rift, Kefka's Tower and Planet's Core",
      "Lv 51 and Lv 51 and Lv 51. Battle stages: The Rift, Kefka's Tower and Planet's Core. KP chance: BRV Break within 30 seconds", true },
    // Scenario 000's Gateway of Good and Evil (live 2026-12-31): its gate panel reads the
    // same KP chance, BRV Break within 30 sec. VS and Opponent Info text.
    { "Fallacious Tree", "Fallacious Tree", "Lv 51. Battle stage: The Rift",
      "Lv 51. Battle stage: The Rift. KP chance: BRV Break within 30 seconds", true },
    { "Fallacious Wanderer", "Fallacious Wanderer", "Lv 42. Battle stage: The Rift",
      "Lv 42. Battle stage: The Rift. KP chance: BRV Break within 30 seconds", true },
    { "Counterfeit Youth", "Counterfeit Youth", "Lv 41. Battle stage: Crystal Tower",
      "Lv 41. Battle stage: Crystal Tower. KP chance: BRV Break within 30 seconds", true },
    { "Counterfeit Wraith", "Counterfeit Wraith", "Lv 50. Battle stage: World of Darkness",
      "Lv 50. Battle stage: World of Darkness. KP chance: BRV Break within 30 seconds", true },
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 52. Battle stage: Dream's End",
      "Lv 52. Battle stage: Dream's End. KP chance: BRV Break within 30 seconds", true },
    { "Imitation Despot", "Imitation Despot", "Lv 50. Battle stage: Pandaemonium - Top Floor",
      "Lv 50. Battle stage: Pandaemonium - Top Floor. KP chance: BRV Break within 30 seconds", true },
    { "Transient Witch", "Transient Witch", "Lv 52. Battle stage: Ultimecia's Castle",
      "Lv 52. Battle stage: Ultimecia's Castle. KP chance: BRV Break within 30 seconds", true },
    // Scenario 000's Beyond the Continent (live 2026-12-31): its gate panel reads KP chance
    // Win within 30 seconds (the other two Scenario 000 gateways read BRV Break within 30
    // sec). VS and Opponent Info text.
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 51. Battle stage: Kefka's Tower",
      "Lv 51. Battle stage: Kefka's Tower. KP chance: Win within 30 seconds", true },
    { "Imaginary Champion", "Imaginary Champion", "Lv 51. Battle stage: Planet's Core",
      "Lv 51. Battle stage: Planet's Core. KP chance: Win within 30 seconds", true },
    { "Ephemeral Phantom", "Ephemeral Phantom", "Lv 52. Battle stage: Dream's End",
      "Lv 52. Battle stage: Dream's End. KP chance: Win within 30 seconds", true },
    { "Imaginary Soldier", "Imaginary Soldier", "Lv 43. Battle stage: Planet's Core",
      "Lv 43. Battle stage: Planet's Core. KP chance: Win within 30 seconds", true },
    { "Capricious Thief", "Capricious Thief", "Lv 43. Battle stage: M.S. Prima Vista",
      "Lv 43. Battle stage: M.S. Prima Vista. KP chance: Win within 30 seconds", true },
    { "Capricious Reaper", "Capricious Reaper", "Lv 52. Battle stage: Crystal World",
      "Lv 52. Battle stage: Crystal World. KP chance: Win within 30 seconds", true },
    // Scenario 000's Frozen Continent (live 2026-12-31): four two-round party battles, its
    // gate panel KP chance BRV Break within 30 sec. VS and Opponent Info text.
    { "Phantasmal Harlequin and Imaginary Champion", "Phantasmal Harlequin and Imaginary Champion",
      "Lv 51 and Lv 51. Battle stages: Kefka's Tower and Planet's Core",
      "Lv 51 and Lv 51. Battle stages: Kefka's Tower and Planet's Core. KP chance: BRV Break within 30 seconds", true },
    { "Imaginary Brawler and Transient Gunner", "Imaginary Brawler and Transient Gunner",
      "Lv 60 and Lv 60. Battle stages: Planet's Core and Ultimecia's Castle",
      "Lv 60 and Lv 60. Battle stages: Planet's Core and Ultimecia's Castle. KP chance: BRV Break within 30 seconds", true },
    { "Ephemeral Summoner and False Hero", "Ephemeral Summoner and False Hero",
      "Lv 60 and Lv 61. Battle stages: Dream's End and Old Chaos Shrine",
      "Lv 60 and Lv 61. Battle stages: Dream's End and Old Chaos Shrine. KP chance: BRV Break within 30 seconds", true },
    { "Imitation Despot and Counterfeit Wraith", "Imitation Despot and Counterfeit Wraith",
      "Lv 50 and Lv 50. Battle stages: Pandaemonium - Top Floor and World of Darkness",
      "Lv 50 and Lv 50. Battle stages: Pandaemonium - Top Floor and World of Darkness. KP chance: BRV Break within 30 seconds", true },
    // Scenario 000's Gateway of Melting Snows (live 2027-01-01): its gate panel reads KP
    // chance Win within 60 seconds. VS and Opponent Info text; the Warlock's piece ran two
    // rounds (Delusory Warlock, then Fallacious Tree). Disc 25's piece (enemy03) stands
    // behind disc 24's battle and was never reached; discs 4 (enemy07) and 44 (enemy06)
    // have no neighbour on the board and are tabled as generic manikins.
    { "Delusory Warlock and Fallacious Tree", "Delusory Warlock and Fallacious Tree",
      "Lv 50 and Lv 51. Battle stages: Lunar Subterrane and The Rift",
      "Lv 50 and Lv 51. Battle stages: Lunar Subterrane and The Rift. KP chance: Win within 60 seconds", true },
    { "Transient Witch", "Transient Witch", "Lv 52. Battle stage: Ultimecia's Castle",
      "Lv 52. Battle stage: Ultimecia's Castle. KP chance: Win within 60 seconds", true },
    { "Counterfeit Youth", "Counterfeit Youth", "Lv 61. Battle stage: Crystal Tower",
      "Lv 61. Battle stage: Crystal Tower. KP chance: Win within 60 seconds", true },
    // Scenario 000's Land of Discord, Gateway of Artificial Life (live 2027-01-01; field gate
    // key 230 panel "Gateway of Artificial Life. KP Chance: BRV Break within 60 sec." and the
    // board HUD's own "BRV Break within 60 sec"). The board's engagement panel names the
    // hidden ultimate foes (the VS card hides them as "?" at the same levels); the fifth is
    // the five-round "Tournament" party on disc 43, whose first round was the "?" Lv 122
    // Pandaemonium (Omega) fight and whose later rounds' stages were not measured.
    { "Phantasmal Harlequin", "Phantasmal Harlequin", "Lv 127. Battle stage: Kefka's Tower",
      "Lv 127. Battle stage: Kefka's Tower. KP chance: BRV Break within 60 sec", true },
    { "Capricious Thief", "Capricious Thief", "Lv 124. Battle stage: M.S. Prima Vista",
      "Lv 124. Battle stage: M.S. Prima Vista. KP chance: BRV Break within 60 sec", true },
    { "Imaginary Champion", "Imaginary Champion", "Lv 127. Battle stage: Planet's Core",
      "Lv 127. Battle stage: Planet's Core. KP chance: BRV Break within 60 sec", true },
    { "Transient Witch", "Transient Witch", "Lv 127. Battle stage: Ultimecia's Castle",
      "Lv 127. Battle stage: Ultimecia's Castle. KP chance: BRV Break within 60 sec", true },
    { "Imitation Liegeman and Counterfeit Youth and Delusory Knight and Counterfeit Wraith and Delusory Warlock",
      "Imitation Liegeman and Counterfeit Youth and Delusory Knight and Counterfeit Wraith and Delusory Warlock",
      "Lv 122 and Lv 122 and Lv 123 and Lv 126 and Lv 126. Battle stage: Pandaemonium",
      "Lv 122 and Lv 122 and Lv 123 and Lv 126 and Lv 126. Battle stage: Pandaemonium. KP chance: BRV Break within 60 sec", true },
};
struct BoardDisc { int grid; const char* name; int x, z; int piece; bool late; };
// late: a disc whose record turns on only partway through the board (addendum 137). The
// fingerprint matches the board with or without it, and until it exists the table treats
// it as absent: no neighbour, no name, no piece.
// x/z are the disc objects' board coordinates (session 10): 4.0 per step, +x east
// (Right), +z south (Down). Neighbours are the discs one step away -- coordinate
// adjacency reproduces the session-9 link list exactly, including I1-J and E-J.
// A null name means the disc is spoken by grid id ("disc 32"): the later boards
// have no letter names, and inventing some would add nothing.
static const BoardDisc kBoardDiscs[14] = {
    { 1,  "T2", -14, -12, kPieceNone },
    { 11, "T1", -14, -8,  kPieceNone },
    { 20, "A",  -18, -4,  kPieceNone },
    { 21, "B",  -14, -4,  kPieceNone },
    { 22, "C",  -10, -4,  kPieceNone },
    { 23, "D",  -6,  -4,  kPieceChest },
    { 24, "E",  -2,  -4,  kPieceManikin },
    { 25, "F",  2,   -4,  kPieceNone },
    { 26, "G",  6,   -4,  kPieceNone },
    { 27, "H",  10,  -4,  kPieceStigma },
    { 33, "I1", -6,  0,   kPieceNone },
    { 34, "J",  -2,  0,   kPieceKain },
    { 43, "I2", -6,  4,   kPieceNone },
    { 53, "I3", -6,  8,   kPieceNone },
};
// Chapter 1's Crescent Lake Gateway (session 13, coordinates verified against the
// live disc objects in session 14). Entry disc is 20. The Dragoon on 52 appears
// only after the chest scene on 42 fires; before that the disc holds the chest
// alone, which has no prompt of its own while the guard stands or before it
// arrives -- the table names the guard, the piece the prompt actually raises.
static const BoardDisc kLakeDiscs[19] = {
    { 2,  nullptr, -10, -12, kPieceNone },
    { 12, nullptr, -10, -8,  kPieceNone },
    { 16, nullptr, 6,   -8,  kPieceNone },
    { 20, nullptr, -18, -4,  kPieceNone },
    { 22, nullptr, -10, -4,  kPieceReaper },
    { 23, nullptr, -6,  -4,  kPieceNone },
    { 25, nullptr, 2,   -4,  kPieceNone },
    { 26, nullptr, 6,   -4,  kPieceNone },
    { 30, nullptr, -18, 0,   kPieceNone },
    { 31, nullptr, -14, 0,   kPieceFlash },
    { 32, nullptr, -10, 0,   kPieceNone },
    { 33, nullptr, -6,  0,   kPieceFlash },
    { 34, nullptr, -2,  0,   kPieceNone },
    { 35, nullptr, 2,   0,   kPieceNone },
    { 36, nullptr, 6,   0,   kPieceLaguna },
    { 42, nullptr, -10, 4,   kPieceNone },
    { 45, nullptr, 2,   4,   kPieceNone },
    { 52, nullptr, -10, 8,   kPieceDragoon },
    { 55, nullptr, 2,   8,   kPieceStigma },
};
// Chapter 1's Sage's Path Gateway (session 15, full Scan pass; coordinates are
// the live disc objects'). Entry disc is 20. There is NO Stigma of Chaos on this
// board as entered -- the ??? piece on disc 7 is the presumptive boss gate -- so
// the definition's stigmaGrid is -1 and identification rests on the disc set plus
// the entry disc's coordinates. Chests stand on 2, 16 and 42; discs 2 and 42 sit
// behind Lv 6 battle pieces (12/3 and 32) and cannot be reached without fighting
// them, while 16 is on the open path.
static const BoardDisc kSagesDiscs[22] = {
    { 2,  nullptr, -10, -12, kPieceChest },
    { 3,  nullptr, -6,  -12, kPieceDragoon },
    { 4,  nullptr, -2,  -12, kPieceNone },
    { 6,  nullptr, 6,   -12, kPieceNone },
    { 7,  nullptr, 10,  -12, kPieceUnknown },
    { 12, nullptr, -10, -8,  kPieceSkyPirate },
    { 13, nullptr, -6,  -8,  kPieceNone },
    { 14, nullptr, -2,  -8,  kPieceNone },
    { 16, nullptr, 6,   -8,  kPieceChest },
    { 20, nullptr, -18, -4,  kPieceNone },
    { 21, nullptr, -14, -4,  kPieceNone },
    { 22, nullptr, -10, -4,  kPieceNone },
    { 23, nullptr, -6,  -4,  kPieceNone },
    { 24, nullptr, -2,  -4,  kPieceNone },
    { 25, nullptr, 2,   -4,  kPieceDragoon2 },
    { 26, nullptr, 6,   -4,  kPieceFlashLunar },
    { 32, nullptr, -10, 0,   kPieceFlash6 },
    { 33, nullptr, -6,  0,   kPieceNone },
    { 34, nullptr, -2,  0,   kPieceNone },
    { 35, nullptr, 2,   0,   kPieceTifa },
    { 42, nullptr, -10, 4,   kPieceChest },
    { 44, nullptr, -2,  4,   kPieceNone },
};
// A piece-model signature breaks ties between two boards with the same disc fingerprint
// and geometry (Chapter 2's and Chapter 7's Snow of Sorrow share both): each grid must
// hold a live piece whose definition model name is the one listed.
struct BoardPieceSig { int grid; const char* model; };
struct BoardDef { const BoardDisc* discs; int nDiscs; int entryGrid; int stigmaGrid;
                  const BoardPieceSig* sig = nullptr; int nSig = 0; };
static bool PieceModelAt(int grid, const char* model);
// Main Scenario 000 "Confessions of the Creator": its opening area's first gateway, "Gateway to
// Departure" (live 2026-12-31 on the 100% save: Story Mode > An Untold Tale > Player Select >
// "Depart on a journey?" > field at (72,120) > Gateway to Departure). It shares the 14 disc
// coordinates of 012's prologue board but NOT its pieces: the entry disc is A (20) and not B,
// there is no chest on D (23), the piece on E (24) is an Emblem (gimick_04) rather than a
// manikin, the chest on I3 (53) is already used, and the fights are different men. The
// Emblems on B, E and I1 (21, 24, 33) and the assist on J (34) are named from the game's own
// piece text (table entries leave them empty so LivePiece reads them). The signature tells
// the two apart: no Emblem on 21 on the prologue board, a chest on 23, a manikin on 24.
static const BoardDisc kS000DepDiscs[14] = {
    { 1, "T2", -14, -12, kPieceChest },
    { 11, "T1", -14, -8, kPieceNone },
    { 20, "A", -18, -4, kPieceNone },
    { 21, "B", -14, -4, kPieceNone },
    { 22, "C", -10, -4, kPieceS000Flash39Ocs },
    { 23, "D", -6, -4, kPieceNone },
    { 24, "E", -2, -4, kPieceNone },
    { 25, "F", 2, -4, kPieceS000Pirate39Bahamut },
    { 26, "G", 6, -4, kPieceNone },
    { 27, "H", 10, -4, kPieceStigma },
    { 33, "I1", -6, 0, kPieceNone },
    { 34, "J", -2, 0, kPieceNone },
    { 43, "I2", -6, 4, kPieceS000Party3Rift51 },
    { 53, "I3", -6, 8, kPieceChest },
};
static const BoardPieceSig kS000DepSig[] = {
    { 21, "gimick_02" }, { 23, "-" }, { 24, "gimick_04" },
};
static const BoardDef kS000DepDef = { kS000DepDiscs, 14, 20, 27, kS000DepSig, 3 };
// Scenario 000's second gateway, the Gateway of Good and Evil (live 2026-12-31, reached on
// foot from the first field at (72,120)): 20 discs, entry 32 at (-10,0), Stigma on 15 at
// (2,-8). Its disc set matches no earlier table (it adds disc 40 to 013's 19-disc Gateway of
// Good and Evil), so it read generically until this table. Seven battles, all won live:
// Fallacious Tree Lv 51 (The Rift) on 12; Fallacious Wanderer Lv 42 (The Rift) on 23;
// Transient Witch Lv 52 (Ultimecia's Castle) on 2; Counterfeit Youth Lv 41 (Crystal Tower) on
// 14; Counterfeit Wraith Lv 50 (World of Darkness) on 41; Ephemeral Phantom Lv 52 (Dream's
// End) on 44; Imitation Despot Lv 50 (Pandaemonium - Top Floor) on 52. The chest on 45, the
// Emblems on 22, 33 and 42 and the Yuna assist on 24 are named from the game's own text (its
// engage is a match against Yuna Lv 100 which the scripted bot lost).
static const BoardDisc kS000GgeDiscs[20] = {
    { 2, nullptr, -10, -12, kPieceS000GgeWitch52Ulti },
    { 12, nullptr, -10, -8, kPieceS000GgeTree51Rift },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceS000GgeYouth41Crystal },
    { 15, nullptr, 2, -8, kPieceStigma },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceS000GgeWanderer42Rift },
    { 24, nullptr, -2, -4, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 41, nullptr, -14, 4, kPieceS000GgeWraith50Wod },
    { 42, nullptr, -10, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceS000GgePhantom52Dreams },
    { 45, nullptr, 2, 4, kPieceChest },
    { 52, nullptr, -10, 8, kPieceS000GgeDespot50Top },
    { 53, nullptr, -6, 8, kPieceNone },
};
static const BoardDef kS000GgeDef = { kS000GgeDiscs, 20, 32, 15 };
// Scenario 000's third gateway on the Land of Discord field, Beyond the Continent (live
// 2026-12-31 at (207,37.5); panel "KP Chance: Win within 30 seconds"): 19 discs, entry 30 at
// (-18,0), Stigma on 50 at (-18,8). 013's 18-disc Beyond the Continent lacks disc 1, so the
// two do not collide; before this table the board read generically ("disc N", "Piece."). Six
// battles, all won live: Phantasmal Harlequin Lv 51 (Kefka's Tower) on 11; Imaginary Champion
// Lv 51 (Planet's Core) on 22; Ephemeral Phantom Lv 52 (Dream's End) on 34; Imaginary
// Soldier Lv 43 (Planet's Core) on 52; Capricious Thief Lv 43 (M.S. Prima Vista) on 51;
// Capricious Reaper Lv 52 (Crystal World) on 54. The Potion item on 1, the Emblems on 21
// and 44 and the Kain assist on 33 (name line 45; its engage is a match against Kain Lv 100
// which the scripted bot lost) are named from the game's own text.
static const BoardDisc kS000BtcDiscs[19] = {
    { 1, nullptr, -14, -12, kPieceNone },
    { 11, nullptr, -14, -8, kPieceS000BtcHarlequin51Kefka },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceS000BtcChampion51Core },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceS000BtcPhantom52Dreams },
    { 35, nullptr, 2, 0, kPieceChest },
    { 42, nullptr, -10, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
    { 50, nullptr, -18, 8, kPieceStigma },
    { 51, nullptr, -14, 8, kPieceS000BtcThief43Prima },
    { 52, nullptr, -10, 8, kPieceS000BtcSoldier43Core },
    { 54, nullptr, -2, 8, kPieceS000BtcReaper52Crystal },
};
static const BoardDef kS000BtcDef = { kS000BtcDiscs, 19, 30, 50 };
// Scenario 000's Frozen Continent (live 2026-12-31, key gate 214 at (133.5,286.7) on the
// third field; panel "KP Chance: BRV Break within 30 sec"): 18 discs, entry 21 at (-14,-4),
// Stigma on 3 at (-6,-12). No earlier table matched it (it read generically, "disc N" /
// "Piece."). Four two-round party battles, all VS/Opponent Info screens read live:
// Phantasmal Harlequin Lv 51 (Kefka's Tower) and Imaginary Champion Lv 51 (Planet's Core) on
// 2; Imaginary Brawler Lv 60 (Planet's Core) and Transient Gunner Lv 60 (Ultimecia's
// Castle) on 10; Ephemeral Summoner Lv 60 (Dream's End) and False Hero Lv 61 (Old Chaos
// Shrine) on 24; Imitation Despot Lv 50 (Pandaemonium - Top Floor) and Counterfeit Wraith
// Lv 50 (World of Darkness) on 42. Yuna is the assist on 32 and the Emblem on 22 is the
// Booster Accessory one, both from the game's own text; chests on 0 and 25.
static const BoardDisc kS000FcDiscs[18] = {
    { 0, nullptr, -18, -12, kPieceChest },
    { 2, nullptr, -10, -12, kPieceS000FcHarlequin51Kefka },
    { 3, nullptr, -6, -12, kPieceStigma },
    { 10, nullptr, -18, -8, kPieceS000FcBrawler60Core },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceS000FcSummoner60Dreams },
    { 25, nullptr, 2, -4, kPieceChest },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceS000FcDespot50Top },
};
static const BoardPieceSig kS000FcSig[] = {
    { 2, "enemy02" }, { 10, "enemy00" }, { 24, "enemy04" }, { 42, "enemy03" },
};
static const BoardDef kS000FcDef = { kS000FcDiscs, 18, 21, 3, kS000FcSig, 4 };
// Scenario 000's Gateway of Melting Snows (live 2027-01-01, key gate 215 at (259,345) on the
// third field; panel "KP Chance: Win within 60 seconds"): 20 discs (the same fingerprint and
// entry 20 as Chapter 3's board kCh3Melting13Def, which is why the board was read with that
// table's names before this def), Stigma on 35 at (2,0). The piece models differ from the
// Chapter 3 board: a lock chest on 0 (locktbox), a chest on 2, the two-round party battle
// Delusory Warlock Lv 50 (Lunar Subterrane) then Fallacious Tree Lv 51 (The Rift) on 12,
// Transient Witch Lv 52 (Ultimecia's Castle) plus an Emblem on 24 (the disc holds both; the
// table names the battle piece), Counterfeit Youth Lv 61 (Crystal Tower) on 32, the Emblems
// on 11, 21, 22, 23 and 33 (live scan: 11 and 22 Booster Accessory x5, 21 breakable
// accessories no longer break, 23 physical crit, 33 initial bravery) and the Phoenix Down on
// 15 (Item01) and Potion on 42 (Item00) read from live text, and the assist piece on 13
// (Cecil — Assist Character). The Signature {12
// enemy01, 24 enemy02, 35 step} keeps the Chapter 3 board on its own table (no piece on 24
// at entry there; its 24 and 25 are late discs). Battle details: 12 Delusory Warlock Lv 50
// (Lunar Subterrane, Omega) HP 5633, CP 389, Bravery 475, Attack 104, Defense 91, Luck 35,
// Wind Spear; round two Fallacious Tree Lv 51 (The Rift, Omega) HP 5549, CP 400, Bravery
// 551-661, Attack 95-97, Defense 93-95, Luck 35, Rune Staff/Coral Sword/Crystal Sword. 24
// Transient Witch Lv 52 (Ultimecia's Castle, Omega) HP 5791, CP 391, Bravery 596, Attack 97,
// Defense 90, Luck 36, Air Knife. 32 Counterfeit Youth Lv 61 (Crystal Tower) HP 6448, CP
// 410, Bravery 655, Attack 112, Defense 101, Luck 40, Rising Sun. 25's piece (enemy03) is
// behind 24's battle and was not reached; 4 (enemy07) and 44 (enemy06) have no neighbour.
static const BoardDisc kS000MelDiscs[20] = {
    { 0, nullptr, -18, -12, kPieceChest },
    { 2, nullptr, -10, -12, kPieceChest },
    { 4, nullptr, -2, -12, kPieceManikin },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceS000MelWarlock50Tree51 },
    { 13, nullptr, -6, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceS000MelWitch52Ulti },
    { 25, nullptr, 2, -4, kPieceManikin },
    { 32, nullptr, -10, 0, kPieceS000MelYouth61Crystal },
    { 33, nullptr, -6, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceStigma },
    { 40, nullptr, -18, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceManikin },
};
static const BoardPieceSig kS000MelSig[] = {
    { 12, "enemy01" }, { 24, "enemy02" }, { 35, "step" },
};
static const BoardDef kS000MelDef = { kS000MelDiscs, 20, 20, 35, kS000MelSig, 3 };
// Scenario 000's Land of Discord, Gateway of Artificial Life (live 2027-01-01; field gate key
// 230 at the arch (-312,-259.5) on map 147 state 161 spot 127; panel "Gateway of Artificial
// Life. KP Chance: BRV Break within 60 sec."; the board HUD reads "BRV Break within 60 sec").
// 20 discs, entry 30 at (-18,0), Stigma 35-type step on 36 at (6,0) - the same fingerprint as
// 012's kArtLifeDef and 013's kEpi13ArtDef/kCh9Art13Def, so its own signature {12 enemy03, 35
// enemy04, 11 tbox04} and a place before those three tables. The engagement panels name the
// hidden ultimate foes (Lv 122-127), while the VS card and Opponent Info screen show them as
// "?": disc 12 Phantasmal Harlequin Lv 127, Kefka's Tower (Omega) - OI HP 10668 (8634 + 2034),
// CP 477, Bravery 3467, Attack 195, Defense 197, Luck 73, Staff of Light 1/5; disc 24 (piece
// enemy06 sharing the disc with the emblem gimick_02) Capricious Thief Lv 124, M.S. Prima
// Vista - OI HP 10487, CP 479, Bravery 3163, Attack 189, Defense 194, Luck 72, Staff of Light
// 1/5; disc 35 Imaginary Champion Lv 127, Planet's Core (Omega) - OI HP 10668, CP 482,
// Bravery 3433, Attack 197, Defense 197, Luck 73, Murasame 1/5; disc 43's Tournament of five
// (Imitation Liegeman Lv 122, Counterfeit Youth Lv 122, Delusory Knight Lv 123, Counterfeit
// Wraith Lv 126, Delusory Warlock Lv 126), round one "?" Lv 122, Pandaemonium (Omega) - OI
// HP 10365, CP 476, Bravery 2861, Attack 194, Defense 193, Luck 71, Holy Lance 1/5; disc 52
// (behind the 43 piece) Transient Witch Lv 127, Ultimecia's Castle (Omega) - OI HP 10668, CP
// 482, Bravery 3502, Attack 196, Defense 194, Luck 73, Arcturus 1/5. The chests hold items:
// disc 11 (tbox04) "Obtained Pebble from chest!", disc 53 (tbox01) "Obtained Diamond Ring from
// chest!". The emblems on 14 (gimick_03), 22 (gimick_05), 24 (gimick_02), 33 (gimick_04) and
// 34 (gimick_01) and the Jecht assist on 44 read live from the game's own text (scan: 14, 24
// and 34 "Bravery at start of battle is set to 0."; 22 and 33 "Equipped item effects are
// disabled during battle."), so they stay kPieceNone. The fight on 43 was fled; discs behind
// un-won pieces were read after a diagnostic used-piece poke of the 12 and 43 piece records,
// and the discs' own prompts were photographed (the 43 "Tournament" panel).
static const BoardDisc kS000ArtDiscs[20] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceS000ArtHarlequin127Kefka },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceS000ArtThief124Prima },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceS000ArtChampion127Core },
    { 36, nullptr, 6, 0, kPieceStigma },
    { 43, nullptr, -6, 4, kPieceS000ArtTournament },
    { 44, nullptr, -2, 4, kPieceNone },
    { 52, nullptr, -10, 8, kPieceS000ArtWitch127Ulti },
    { 53, nullptr, -6, 8, kPieceNone },
    { 61, nullptr, -14, 12, kPieceNone },
};
static const BoardPieceSig kS000ArtSig[] = {
    { 12, "enemy03" }, { 35, "enemy04" }, { 11, "tbox04" },
};
static const BoardDef kS000ArtDef = { kS000ArtDiscs, 20, 30, 36, kS000ArtSig, 3 };
static const BoardDef kPrologueDef = { kBoardDiscs, 14, 21, 27 };
static const BoardDef kLakeDef = { kLakeDiscs, 19, 20, 55 };
static const BoardDef kSagesDef = { kSagesDiscs, 22, 20, -1 };
// Chapter 2's Hidden Darkness Gateway is deliberately NOT tabled: its
// Chapter 6 instance shares the identical disc fingerprint (same set,
// entry and Stigma discs) with a different piece population and a
// different KP chance (session 46, addendum 29), so either table would
// misname the other chapter's pieces. It stays generic until a
// measurement distinguishes the two instances.
// Chapter 1's Gateway of Fools and Hope (sessions 21-22). The session-21 Scan
// pass showed nothing on discs 2, 33 and 34; the pieces there were named by
// their engage prompts in session 22, and the table follows the prompts.
// No Stigma on the board: the ??? piece on 15 is the finish. Disc 22 is the
// bridge past the toll fight: its record is 0 on entry and turns 1 once the
// Fleeting Flash on 21 is beaten (addendum 137), so it is a late disc.
static const BoardDisc kFoolsDiscs[14] = {
    { 1, nullptr, -14, -12, kPieceChest },
    { 2, nullptr, -10, -12, kPiecePirate6Ocs },
    { 4, nullptr, -2, -12, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPieceUnknown },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceFlash2Wod },
    { 22, nullptr, -10, -4, kPieceNone, true },
    { 24, nullptr, -2, -4, kPieceChest },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceDragoon2Wod },
    { 34, nullptr, -2, 0, kPiecePirate6Ocs },
    { 43, nullptr, -6, 4, kPieceNone },
};
static const BoardDef kFoolsDef = { kFoolsDiscs, 14, 20, -1 };
// Chapter 2's Encounters and Treason (session 25, full Scan census). No Stigma
// and no assist piece: the ??? piece on 31 (Terra) is the finish. Discs 63
// and 64 are registered discs past the old 60-record scan range.
static const BoardDisc kEncountersDiscs[24] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPiecePirate2Wod },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceHarlequin5Os },
    { 31, nullptr, -14, 0, kPieceUnknown },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceFlash2Wod },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceDragoon2Os },
    { 37, nullptr, 10, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 50, nullptr, -18, 8, kPieceChest },
    { 51, nullptr, -14, 8, kPieceGirl2Os },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
    { 63, nullptr, -6, 12, kPieceNone },
    { 64, nullptr, -2, 12, kPieceNone },
};
static const BoardDef kEncountersDef = { kEncountersDiscs, 24, 53, -1 };
// Scenario 000's Encounters and Treason (live 2026-12-31, key gate 235 at (222,193.5) on
// the field past the Land of Discord's region gate at (220.4,111)): 012's 24-disc board,
// entry 53, the ??? piece on 31 (engage -> "Exited the gateway." here, no fight), but
// WITHOUT the live pieces the 012 table puts on 30 (Phantasmal Harlequin Lv 5) and 34
// (Fleeting Flash Lv 2): the game's piece slots hold no record on either disc (verified on
// the post-unlock state), so the 012 table was naming two pieces that stand there on 012's
// board and not on this one. Signature keeps 012's board on kEncountersDef (it has a live
// piece on 30 and 34).
static const BoardDisc kS000EtDiscs[24] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPiecePirate2Wod },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceUnknown },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceDragoon2Os },
    { 37, nullptr, 10, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 50, nullptr, -18, 8, kPieceChest },
    { 51, nullptr, -14, 8, kPieceGirl2Os },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
    { 63, nullptr, -6, 12, kPieceNone },
    { 64, nullptr, -2, 12, kPieceNone },
};
static const BoardPieceSig kS000EtSig[] = {
    { 15, "enemy02" }, { 30, "-" }, { 31, "step" }, { 34, "-" }, { 51, "enemy01" },
};
static const BoardDef kS000EtDef = { kS000EtDiscs, 24, 53, -1, kS000EtSig, 5 };
// Chapter 2's Gulg Gateway (session 26). No Stigma and no assist piece: the
// ??? piece on 25 (Kefka) is the finish. The chest on 51 was never claimed
// in play (it stands behind the Reaper on 31); it is tabled as presented.
static const BoardDisc kGulgDiscs[19] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPiecePirate5Lunar90 },
    { 4, nullptr, -2, -12, kPieceSummonstone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceUnknown },
    { 30, nullptr, -18, 0, kPieceDragoon5Lunar90 },
    { 31, nullptr, -14, 0, kPieceReaper15Os90 },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceHarlequin2Wod90 },
    { 35, nullptr, 2, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceFlash2Wod90 },
    { 51, nullptr, -14, 8, kPieceChest },
};
static const BoardDef kGulgDef = { kGulgDiscs, 19, 11, -1 };
// Chapter 2's Snow of Sorrow (session 27, full Scan census).
static const BoardDisc kSnowDiscs[16] = {
    { 0, nullptr, -18, -12, kPieceChest },
    { 1, nullptr, -14, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceHarlequin7Lunar90 },
    { 3, nullptr, -6, -12, kPieceChest },
    { 11, nullptr, -14, -8, kPiecePirate11Ocs90 },
    { 20, nullptr, -18, -4, kPiecePirate7Wod90 },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 31, nullptr, -14, 0, kPieceFlash11Ocs90 },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 42, nullptr, -10, 4, kPieceStigma },
    { 43, nullptr, -6, 4, kPieceNone },
    { 53, nullptr, -6, 8, kPieceTerra },
};
static const BoardDef kSnowDef = { kSnowDiscs, 16, 22, 42 };
// Chapter 2's Seasonless Gateway (session 27, full Scan census). The census
// stated no battle stages on this board, so its pieces carry level only.
static const BoardDisc kSeasonlessDiscs[19] = {
    { 0, nullptr, -18, -12, kPieceChest },
    { 10, nullptr, -18, -8, kPieceGirl15 },
    { 20, nullptr, -18, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceTerra },
    { 25, nullptr, 2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPiecePirate11 },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceHarlequin15 },
    { 50, nullptr, -18, 8, kPieceFlash15 },
    { 53, nullptr, -6, 8, kPieceNone },
    { 54, nullptr, -2, 8, kPiecePirate15 },
    { 55, nullptr, 2, 8, kPieceStigma },
    { 60, nullptr, -18, 12, kPieceChest },
};
static const BoardDef kSeasonlessDef = { kSeasonlessDiscs, 19, 31, 55 };
// Chapter 3's first gateway (session 28, full Scan census). The record never
// captured this gateway's banner name, so no name is tabled for it.
static const BoardDisc kCh3FirstDiscs[17] = {
    { 4, nullptr, -2, -12, kPieceChest },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceFlash5Wod },
    { 21, nullptr, -14, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceWraith1Os },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceChest },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceGunner1Os },
    { 41, nullptr, -14, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceVision1Os },
    { 44, nullptr, -2, 4, kPieceStigma },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
    { 54, nullptr, -2, 8, kPieceFlash5Wod },
    { 62, nullptr, -10, 12, kPieceNone },
};
static const BoardDef kCh3FirstDef = { kCh3FirstDiscs, 17, 30, 44 };
// Chapter 3's Gateway To Decay (session 29). The board census stated no
// battle stages, so its pieces carry level only. The Dragoon on 24 is the
// gold variant (HP 1, a glass cannon) as measured in play.
static const BoardDisc kDecayDiscs[18] = {
    { 11, nullptr, -14, -8, kPieceVaan },
    { 14, nullptr, -2, -8, kPieceWraith5_90 },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceDragoon4_90 },
    { 25, nullptr, 2, -4, kPieceNone },
    { 26, nullptr, 6, -4, kPieceChest },
    { 32, nullptr, -10, 0, kPieceGunner1_90 },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceGunner1_90 },
    { 41, nullptr, -14, 4, kPieceFlash5_90 },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
    { 45, nullptr, 2, 4, kPieceFlash1_90 },
    { 46, nullptr, 6, 4, kPieceStigma },
    { 51, nullptr, -14, 8, kPiecePotion },
};
static const BoardDef kDecayDef = { kDecayDiscs, 18, 20, 46 };
// Chapter 4's West Melmond Gateway (session 35, full Scan census). Chapter 4
// opens directly on this board.
static const BoardDisc kWestMelmondDiscs[17] = {
    { 1, nullptr, -14, -12, kPiecePhantom3Ocs },
    { 2, nullptr, -10, -12, kPieceChest },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceJecht },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceDespot1Os },
    { 23, nullptr, -6, -4, kPieceChest },
    { 24, nullptr, -2, -4, kPieceSummoner1Os },
    { 25, nullptr, 2, -4, kPieceNone },
    { 26, nullptr, 6, -4, kPieceStigma },
    { 31, nullptr, -14, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPieceDragoon3Ocs },
    { 45, nullptr, 2, 4, kPieceNone },
    { 51, nullptr, -14, 8, kPieceChest },
};
static const BoardDef kWestMelmondDef = { kWestMelmondDiscs, 17, 20, 26 };
// Chapter 4's North Melmond Gateway (session 35, full Scan census). The entry
// disc is 63, past the old 60-record scan range.
static const BoardDisc kNorthMelmondDiscs[15] = {
    { 3, nullptr, -6, -12, kPieceStigma },
    { 13, nullptr, -6, -8, kPieceSummoner1Rift90 },
    { 22, nullptr, -10, -4, kPieceFlash3Dreams90 },
    { 23, nullptr, -6, -4, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceHero1Rift90 },
    { 34, nullptr, -2, 0, kPiecePhantom3Dreams90 },
    { 35, nullptr, 2, 0, kPieceSummonstone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 45, nullptr, 2, 4, kPieceZidane },
    { 51, nullptr, -14, 8, kPieceChest },
    { 52, nullptr, -10, 8, kPieceDespot3Ocs90 },
    { 53, nullptr, -6, 8, kPieceNone },
    { 54, nullptr, -2, 8, kPieceNone },
    { 63, nullptr, -6, 12, kPieceNone },
};
static const BoardDef kNorthMelmondDef = { kNorthMelmondDiscs, 15, 63, 3 };
// Chapter 4's Gateway to the Shrine (session 35's "Blue board", full Scan
// census). Two battle pieces stand behind Jump and were never fought; they
// are tabled as the census presented them.
static const BoardDisc kBlueShrineDiscs[17] = {
    { 1, nullptr, -14, -12, kPiecePhantom11Wod90 },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPiecePirate11Lunar90 },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceStigma },
    { 20, nullptr, -18, -4, kPieceWraith11Lunar90 },
    { 22, nullptr, -10, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPiecePirate11Ocs90 },
    { 26, nullptr, 6, -4, kPieceChest },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceFlash6Dreams90 },
    { 42, nullptr, -10, 4, kPieceNone },
};
static const BoardDef kBlueShrineDef = { kBlueShrineDiscs, 17, 13, 14 };
// Chapter 4's Southern Shrine Gateway (session 35, full Scan census). No
// Stigma disc: the ??? piece on 37 (The Emperor) is the clear condition.
static const BoardDisc kSouthShrineDiscs[26] = {
    { 0, nullptr, -18, -12, kPieceVision11Lunar },
    { 1, nullptr, -14, -12, kPieceChest },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPiecePhantom11Lunar },
    { 12, nullptr, -10, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceHero11Lunar },
    { 15, nullptr, 2, -8, kPieceChest },
    { 20, nullptr, -18, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceVision11Lunar },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceDespot6Dreams },
    { 34, nullptr, -2, 0, kPieceSummoner11Lunar },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceNone },
    { 37, nullptr, 10, 0, kPieceUnknown },
    { 40, nullptr, -18, 4, kPiecePotion },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPiecePhantom6Dreams },
    { 51, nullptr, -14, 8, kPieceNone },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
    { 54, nullptr, -2, 8, kPieceNone },
    { 60, nullptr, -18, 12, kPieceHero6Wod },
};
static const BoardDef kSouthShrineDef = { kSouthShrineDiscs, 26, 53, -1 };
// Chapter 5's North Sanctuary Gateway (session 37). The record stated no
// battle stages on this board, so its pieces carry level only.
static const BoardDisc kNorthSanctuaryDiscs[19] = {
    { 0, nullptr, -18, -12, kPieceChest },
    { 2, nullptr, -10, -12, kPieceStigma },
    { 4, nullptr, -2, -12, kPieceChest },
    { 10, nullptr, -18, -8, kPieceHero13_90 },
    { 12, nullptr, -10, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPiecePirate13_90 },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceDragoon8_90 },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceFlash8_90 },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceDespot13_90 },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceChest },
    { 42, nullptr, -10, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 52, nullptr, -10, 8, kPieceNone },
};
static const BoardDef kNorthSanctuaryDef = { kNorthSanctuaryDiscs, 19, 52, 2 };
// Chapter 5's Forsaken Kingdom (session 37). No Stigma: the Warrior of Light
// on 25 is the finish (his level was never read from his card in play; the
// guides say 18). GAPS: the guides name two further chests (Blazefire Saber,
// Mythril) behind the Phantom on 43, but their discs were never measured,
// so they are not tabled.
static const BoardDisc kForsakenDiscs[15] = {
    { 1, nullptr, -14, -12, kPieceSummonstone },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPieceHero13 },
    { 13, nullptr, -6, -8, kPiecePotion },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceChest },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceWarriorOfLight },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceSummoner13 },
    { 33, nullptr, -6, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPiecePhantom23 },
};
static const BoardDef kForsakenDef = { kForsakenDiscs, 15, 20, -1 };
// Chapter 6's Sunken Lake Gateway (session 39, measured census). Chapter 6
// opens directly on this board. The census stated no battle stages, so its
// pieces carry level only.
static const BoardDisc kSunkenDiscs[15] = {
    { 1, nullptr, -14, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceDragoon3 },
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceGunner3 },
    { 26, nullptr, 6, -4, kPieceStigma },
    { 32, nullptr, -10, 0, kPieceDespot7 },
    { 34, nullptr, -2, 0, kPieceFlash7 },
    { 42, nullptr, -10, 4, kPieceChest },
    { 44, nullptr, -2, 4, kPieceChest },
};
static const BoardDef kSunkenDef = { kSunkenDiscs, 15, 20, 26 };
// Chapter 6's Legendary Lake Gateway (sessions 46-47, direction-press probe
// map). GAPS: discs 1, 3, 4 and 5 were never reached (they sit behind the
// battle pieces), so their contents are unmeasured and they are tabled
// empty as presented; the guides' Imitation Despot Lv 17, Firion assist
// piece and Black Dragon Spear chest were never located on this board.
static const BoardDisc kLegendaryDiscs[17] = {
    { 1, nullptr, -14, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceTree7Wod90 },
    { 3, nullptr, -6, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceFlash7Crystal90 },
    { 14, nullptr, -2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceDragoon7Crystal90 },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceFlash3Ultimecia90 },
    { 30, nullptr, -18, 0, kPieceSummonstone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceStigma },
};
static const BoardDef kLegendaryDef = { kLegendaryDiscs, 17, 32, 34 };
// Chapter 6's Gateway of True Intent (sessions 56-60; node set from the
// session-60 record scan, pieces from firsthand prompt cards). GAPS: nodes
// 30 and 55 exist but no cardinal path reaches them and their contents were
// never read (one may hold the west chest, the Pebble); tabled empty as
// presented. Session 56's note puts Firion's piece at 54, but the record
// scan shows no node 54; the assist at 44 was confirmed by screenshot.
static const BoardDisc kTrueIntentDiscs[15] = {
    { 3, nullptr, -6, -12, kPieceStigma },
    { 13, nullptr, -6, -8, kPieceFlash13Ultimecia90 },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPiecePirate13_90 },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceTree13Wod90 },
    { 25, nullptr, 2, -4, kPieceChest },
    { 30, nullptr, -18, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceGunner6Crystal90 },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceFirion },
    { 51, nullptr, -14, 8, kPieceNone },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
    { 55, nullptr, 2, 8, kPieceNone },
};
static const BoardDef kTrueIntentDef = { kTrueIntentDiscs, 15, 53, 3 };
// Chapter 6's Ryukahn Gateway (sessions 63-64, walked map, all cards read
// firsthand). The Stigma disc (2) presents as a ??? piece -- it is Exdeath
// in disguise -- so the table names what the game presents; stigmaGrid
// still marks the disc so a board exit after its prompt speaks "Level
// finished.". GAPS: disc 13 holds the battle-tips signpost, whose prompt
// text was never quoted (tabled empty), and disc 10 is a spare node that
// was never accounted for. Firion on 11 is a talk piece here.
static const BoardDisc kRyukahnDiscs[16] = {
    { 2, nullptr, -10, -12, kPieceUnknown },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPieceFirion },
    { 12, nullptr, -10, -8, kPieceDragoon6Crystal },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceGunner13Dreams },
    { 21, nullptr, -14, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceGirl13Os },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPiecePirate13Wod },
    { 36, nullptr, 6, 0, kPieceChest },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
};
static const BoardDef kRyukahnDef = { kRyukahnDiscs, 16, 42, 2 };
// Chapter 7's Solitude and Treachery (session 68, walked in full: every
// disc stepped on or prompted, every card read firsthand). An optional
// Blue gateway off the Chapter 7 field; KP chance "Win within 90
// seconds". The chest on disc 6 held 1000 gil. No gaps.
static const BoardDisc kSolitudeDiscs[19] = {
    { 3, nullptr, -6, -12, kPieceVision4Ocs90 },
    { 4, nullptr, -2, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceFlash4Pandaemonium90 },
    { 6, nullptr, 6, -12, kPieceChest },
    { 12, nullptr, -10, -8, kPieceDespot1Ocs90 },
    { 13, nullptr, -6, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceStigma },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceNone },
    { 32, nullptr, -10, 0, kPieceDragoon1Ultimecia90 },
    { 33, nullptr, -6, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 43, nullptr, -6, 4, kPieceWraith4Pandaemonium90 },
    { 44, nullptr, -2, 4, kPieceNone },
    { 45, nullptr, 2, 4, kPieceNone },
    { 46, nullptr, 6, 4, kPieceNone },
};
static const BoardDef kSolitudeDef = { kSolitudeDiscs, 19, 21, 20 };
// Epilogue, "An Undocumented Battle": the Conflicting Virtues board (live 2026-12-26 from
// the 100% save's chapter card). 17 discs, entry disc 1 at (-14,-12), Stigma on 5 at
// (2,-12). Battle pieces: Imaginary Brawler Lv 13 on 10; the round-robin party of Fleeting
// Flash Lv 13 (Orphan's Cradle) and False Stalwart Lv 19 (Crystal World) on 14; the
// round-robin party of Delusory Dragoon Lv 13 (Orphan's Cradle) and False Stalwart Lv 19
// (Lunar Subterrane) on 41. Kain's assist piece is on 25, the chest (50 gil) on 42. Disc 21
// holds a hidden switch piece (type 12) that opens the party-battle tutorial; it raises no
// prompt and is spoken as empty.
static const BoardDisc kConflictingDiscs[17] = {
    { 1, nullptr, -14, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceStigma },
    { 10, nullptr, -18, -8, kPieceBrawler13 },
    { 11, nullptr, -14, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPiecePartyFlashStalwart },
    { 15, nullptr, 2, -8, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceKain },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPiecePartyDragoonStalwart },
    { 42, nullptr, -10, 4, kPieceChest },
};
static const BoardDef kConflictingDef = { kConflictingDiscs, 17, 1, 5 };
// Epilogue: Gateway of Artificial Life (live 2026-12-26). 20 discs, entry disc 30 at
// (-18,0), Stigma on 36 at (6,0). Battle pieces: Transient Witch Lv 18 (Kefka's Tower) on
// 12; Fleeting Flash Lv 24 (Sky Fortress Bahamut) on 43; a round-robin party of Counterfeit
// Wraith Lv 18, False Stalwart Lv 18 (both Kefka's Tower) and Imitation Despot Lv 24 (Sky
// Fortress Bahamut) on 35, the choke point before the Stigma. Kain's assist piece is on 44,
// the chest on 53; the switch on 31 opens the KP-chance tutorial.
static const BoardDisc kArtLifeDiscs[20] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceArtWitch18 },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceArtParty3 },
    { 36, nullptr, 6, 0, kPieceStigma },
    { 43, nullptr, -6, 4, kPieceArtFlash24 },
    { 44, nullptr, -2, 4, kPieceKain },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceChest },
    { 61, nullptr, -14, 12, kPieceNone },
};
static const BoardDef kArtLifeDef = { kArtLifeDiscs, 20, 30, 36 };
// Epilogue: To a Foreign World, floor 1 (live 2026-12-26). 11 discs, entry 30 at (-18,0),
// Stigma on 38 at (14,0). Phantasmal Harlequin Lv 19 (Sky Fortress Bahamut) on 34,
// Phantasmal Girl Lv 18 (Crystal World) on 37; the chest on 32 (1000 gil on a fresh visit;
// already opened on this 100% save, so its record reads consumed). Both battle pieces block
// the way to the exit on this layout.
static const BoardDisc kFor1Discs[11] = {
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceNone },
    { 26, nullptr, 6, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceChest },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceFor1Harlequin19 },
    { 36, nullptr, 6, 0, kPieceNone },
    { 37, nullptr, 10, 0, kPieceFor1Girl18 },
    { 38, nullptr, 14, 0, kPieceStigma },
};
static const BoardDef kFor1Def = { kFor1Discs, 11, 30, 38 };
// Floor 2. 18 discs, entry 37 at (10,0), Stigma on 10 at (-18,-8). Idle Sky Pirate Lv 19
// (Dream's End) on 34, Counterfeit Wraith Lv 19 (Sky Fortress Bahamut) on 22; both lie on
// the only way to the exit.
static const BoardDisc kFor2Discs[18] = {
    { 2, nullptr, -10, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPieceStigma },
    { 11, nullptr, -14, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 16, nullptr, 6, -8, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceFor2Wraith19 },
    { 28, nullptr, 14, -4, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceFor2Pirate19 },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceNone },
    { 37, nullptr, 10, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
    { 55, nullptr, 2, 8, kPieceNone },
};
static const BoardDef kFor2Def = { kFor2Discs, 18, 37, 10 };
// Floor 3: the last floor. 16 discs, entry 30 at (-18,0). No Stigma of Chaos: the exit is the
// ??? piece on 38 at (14,0) (type 13, "Engage this piece to find its true form"), which
// begins the five fixed battles and the ending, so stigmaGrid is -1. The two switch pieces
// (31, 34) open board tips and raise no prompt.
static const BoardDisc kFor3Discs[16] = {
    { 4, nullptr, -2, -12, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 26, nullptr, 6, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceNone },
    { 37, nullptr, 10, 0, kPieceNone },
    { 38, nullptr, 14, 0, kPieceUnknown },
    { 43, nullptr, -6, 4, kPieceNone },
    { 46, nullptr, 6, 4, kPieceNone },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
};
static const BoardDef kFor3Def = { kFor3Discs, 16, 30, -1 };
// Epilogue: Inherited Memories (live 2026-12-26). 20 discs, entry 43 at (-6,4), Stigma 0
// at (-18,-12). Imaginary Brawler Lv 13 (Pandaemonium) on 12; Phantasmal Harlequin Lv 13
// (Pandaemonium) on 13 -- the piece ran two battles, the second VS Phantasmal Harlequin
// Lv 19 (Dream's End), consumed after both; Phantasmal Harlequin Lv 19 (Dream's End) on 22;
// a round-robin party of Idle Sky Pirate Lv 13 (Pandaemonium), Phantasmal Harlequin Lv 19
// and Delusory Dragoon Lv 19 (both Dream's End) on 35; chest (Phoenix Down; already opened
// on this 100% save) on 25; Kain on 44. KP chance Win within 90 seconds.
static const BoardDisc kInheritedDiscs[20] = {
    { 0, nullptr, -18, -12, kPieceStigma },
    { 1, nullptr, -14, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceNone },
    { 12, nullptr, -10, -8, kPieceInhBrawler13 },
    { 13, nullptr, -6, -8, kPieceInhHarlequin13 },
    { 14, nullptr, -2, -8, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceInhHarlequin19 },
    { 23, nullptr, -6, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceChest },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceInhParty3 },
    { 36, nullptr, 6, 0, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceKain },
    { 55, nullptr, 2, 8, kPieceNone },
};
static const BoardDef kInheritedDef = { kInheritedDiscs, 20, 43, 0 };
// Scenario 013 Epilogue, "Conclusion of the Cycle" (live 2026-12-29, the 100% save's
// Epilogue card through the party-creation screen). The 013 boards reuse the 012 Epilogue's
// discs for Gateway of Artificial Life and Inherited Memories with a different piece
// population, so these four defs match on piece model as well and sit before the 012 ones.
// 1) To a Foreign World: 18 discs, entry 30 at (-18,0), Stigma 38 at (14,0). Fallacious Tree
// Lv 18 (World of Darkness) on 33; Counterfeit Wraith Lv23 (Empyreal Paradox) on 46; a third
// battle piece on 55 was not engaged (kPieceNone); chest on 24; Cloud assist on 26 (a talk
// piece that blocked its disc); Emblem on 32 (gimick_03); disc 34's piece goes live partway
// through the board (late). KP chance Win within 90 seconds (guide 2.11.1).
static const BoardPieceSig kEpi13ForSig[2] = { { 33, "enemy00" }, { 46, "enemy05" } };
static const BoardDisc kEpi13ForDiscs[18] = {
    { 4, nullptr, -2, -12, kPieceNone },
    { 24, nullptr, -2, -4, kPieceChest },
    { 26, nullptr, 6, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceEpi13B1Tree18 },
    { 34, nullptr, -2, 0, kPieceNone, true },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceNone },
    { 37, nullptr, 10, 0, kPieceNone },
    { 38, nullptr, 14, 0, kPieceStigma },
    { 43, nullptr, -6, 4, kPieceNone },
    { 46, nullptr, 6, 4, kPieceEpi13B1Wraith23 },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
    { 55, nullptr, 2, 8, kPieceNone },
    { 64, nullptr, -2, 12, kPieceNone },
};
static const BoardDef kEpi13ForDef = { kEpi13ForDiscs, 18, 30, 38, kEpi13ForSig, 2 };
// 2) Gateway of Artificial Life (field gateway panel read live: "Gateway of Artificial Life.
// KP Chance: BRV Break within 60 sec."): 20 discs, entry 30, Stigma 36. Capricious Reaper
// Lv24 (World of Darkness; round two Transient Witch Lv24) on 34; Transient Witch Lv28
// (World of Darkness; round two Phantasmal Harlequin Lv28) on 53; chest on 35 and 52 (500
// gil each); Emblem on 33 (gimick_04); Kain assist on 44.
static const BoardPieceSig kEpi13ArtSig[2] = { { 34, "enemy09" }, { 53, "enemy08" } };
static const BoardDisc kEpi13ArtDiscs[20] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceEpi13B2Reaper24 },
    { 35, nullptr, 2, 0, kPieceChest },
    { 36, nullptr, 6, 0, kPieceStigma },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceKain },
    { 52, nullptr, -10, 8, kPieceChest },
    { 53, nullptr, -6, 8, kPieceEpi13B2Witch28 },
    { 61, nullptr, -14, 12, kPieceNone },
};
static const BoardDef kEpi13ArtDef = { kEpi13ArtDiscs, 20, 30, 36, kEpi13ArtSig, 2 };
// 3) Inherited Memories: 20 discs, entry 43 at (-6,4), Stigma 0 at (-18,-12). Party battle
// (piece pt1) on 1: Phantasmal Harlequin Lv24 (Crystal World) then Imitation Despot Lv24
// (Pandaemonium); Ephemeral Summoner Lv28 (The Rift) on 13; Counterfeit Wraith Lv38
// (Ultimecia's Castle) on 35; chest 25 (500 gil); Phoenix Down item on 36 (Item02); Emblems
// on 2 (gimick_07) and 34 (gimick_01); Kain assist on 44. KP chance Win within 90 seconds.
static const BoardPieceSig kEpi13InhSig[2] = { { 35, "enemy07" }, { 34, "gimick_01" } };
static const BoardDisc kEpi13InhDiscs[20] = {
    { 0, nullptr, -18, -12, kPieceStigma },
    { 1, nullptr, -14, -12, kPieceEpi13B3Pt1 },
    { 2, nullptr, -10, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceEpi13B3Summoner28 },
    { 14, nullptr, -2, -8, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceChest },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceEpi13B3Wraith38 },
    { 36, nullptr, 6, 0, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceKain },
    { 55, nullptr, 2, 8, kPieceNone },
};
static const BoardDef kEpi13InhDef = { kEpi13InhDiscs, 20, 43, 0, kEpi13InhSig, 2 };
// 4) Confinement and Flight (field gateway panel read live: "Confinement and Flight. KP
// Chance: Win within 90 seconds."): 17 discs, entry 30 at (-18,0), Stigma 35 at (2,0).
// Counterfeit Wraith Lv31 (Planet's Core) on 12 (piece pt1; round two Transient Witch Lv37
// at Old Chaos Shrine was the lost attempt's opponent); Phantasmal Girl Lv37 (Kefka's Tower)
// on 32; Fallacious Wanderer Lv37 (Old Chaos Shrine) on 34; Delusory Warlock Lv41 (Kefka's
// Tower) on 52; chests 24 and 62 (500 gil each); revive item on 2 (Item00); Emblems on 22
// (gimick_01) and 42 (gimick_02); assist on 14.
static const BoardDisc kEpi13ConfDiscs[17] = {
    { 2, nullptr, -10, -12, kPieceNone },
    { 12, nullptr, -10, -8, kPieceEpi13B4Wraith31 },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceChest },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceEpi13B4Girl37 },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceEpi13B4Wanderer37 },
    { 35, nullptr, 2, 0, kPieceStigma },
    { 41, nullptr, -14, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 52, nullptr, -10, 8, kPieceEpi13B4Warlock41 },
    { 62, nullptr, -10, 12, kPieceChest },
};
static const BoardDef kEpi13ConfDef = { kEpi13ConfDiscs, 17, 30, 35 };
// 5) Gateway of Infernos (field panel read live: "Gateway of Infernos. KP Chance: BRV Break
// within 60 sec. Rules: Enabled. Skills: Enabled."): 18 discs, entry 4 at (-2,-12), finish
// (step, type 4) on 10 at (-18,-8). Ephemeral Phantom Lv37 (Ultimecia's Castle) on 11;
// Capricious Reaper Lv31 (Lunar Subterrane) on 13; Fallacious Tree Lv42 (Pandaemonium) on 15;
// Counterfeit Youth Lv37 (World of Darkness; HP 1, Bravery 6363, Initial BRV +2000%) on 32;
// Delusory Knight Lv37 (Old Chaos Shrine; HP 1, Bravery 1410, Paladin: Back to the Wall /
// Physical Shield) on 35; chest on 16 (500 gil); chest on 45 (behind 35); Emblems on 12
// (gimick_01), 23 (gimick_02) and 34 (gimick_03); Squall assist on 21; finish Golbez Lv39
// (Lunar Subterrane; HP 5791, Wizard's Rod 1 of 4). No twin shares this disc set.
static const BoardDisc kEpi13InfDiscs[18] = {
    { 3, nullptr, -6, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPieceEpi13InfGolbez39 },
    { 11, nullptr, -14, -8, kPieceEpi13InfPhantom37 },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceEpi13InfReaper31 },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPieceEpi13InfTree42 },
    { 16, nullptr, 6, -8, kPieceChest },
    { 21, nullptr, -14, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 32, nullptr, -10, 0, kPieceEpi13InfYouth37 },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceEpi13InfKnight37 },
    { 45, nullptr, 2, 4, kPieceChest },
};
static const BoardDef kEpi13InfDef = { kEpi13InfDiscs, 18, 4, 10 };
// 6) Pervasive Sorrow (island 6; panel read live 2026-12-30): 25 discs, entry 54 at
// (-2,8), finish (boss, type 4) on 0 at (-18,-12). Party battle (pt01) on 4: Transient
// Witch Lv31 (Old Chaos Shrine) then False Stalwart Lv37 (Empyreal Paradox) then Fallacious
// Tree Lv31 (World of Darkness), three rounds then "Victory set! Remainder of battles
// canceled."; Imitation Liegeman Lv37 (Crystal World; HP 125, Bravery 1410, Cracked Shield)
// on 23 (optional dead end); Phantasmal Harlequin Lv44 (Planet's Core) on 41; False Hero
// Lv37 (Lunar Subterrane; HP 1, Bravery 0, Cracked Shield) on 47; chests on 3, 42 and 57
// (500 gil each); Emblems on 14 (gimick_03) and 45 (gimick_02); Cloud assist on 20; finish
// The Emperor Lv45 (Pandaemonium; HP 6227, Crown Scepter 1 of 4).
static const BoardDisc kEpi13PsDiscs[25] = {
    { 0, nullptr, -18, -12, kPieceEpi13PsEmperor45 },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceChest },
    { 4, nullptr, -2, -12, kPieceEpi13PsWitch31 },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceEpi13PsLiegeman37 },
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceNone },
    { 26, nullptr, 6, -4, kPieceNone },
    { 27, nullptr, 10, -4, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 37, nullptr, 10, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPieceEpi13PsHarlequin44 },
    { 42, nullptr, -10, 4, kPieceChest },
    { 44, nullptr, -2, 4, kPieceNone },
    { 45, nullptr, 2, 4, kPieceNone },
    { 47, nullptr, 10, 4, kPieceEpi13PsHero37 },
    { 54, nullptr, -2, 8, kPieceNone },
    { 57, nullptr, 10, 8, kPieceChest },
};
static const BoardDef kEpi13PsDef = { kEpi13PsDiscs, 25, 54, 0 };
// 7) Solitary Salvation (island 5; panel read live 2026-12-30): 39 discs, entry 30 at
// (-18,0), finish (step, type 4) on 39 at (18,0). Party battle (pt01) on 34: Imitation
// Despot Lv37 (Pandaemonium) then Imaginary Champion Lv37 (The Rift) then Counterfeit
// Wraith Lv37 (Empyreal Paradox), three rounds then "Victory set! Remainder of battles
// canceled."; Ephemeral Phantom Lv46 (World of Darkness; HP 5513, Nail Bat 1 of 4) on 6;
// Imaginary Champion Lv46 (Old Chaos Shrine; HP 5246, Warblade 1 of 4) on 22;
// Capricious Reaper Lv46 (The Rift; HP 5172, Zephyr Pole 1 of 4) on 60; chests on 4, 12,
// 20, 31, 40 and 54 (500 gil each where opened live); revive item (Item02) on 65; Emblem on
// 33 (gimick_02); Zidane assist on 23; finish Garland Lv48 (Old Chaos Shrine; HP 5730,
// Coral Sword 1 of 4).
static const BoardDisc kEpi13SsDiscs[39] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 1, nullptr, -14, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceChest },
    { 5, nullptr, 2, -12, kPieceNone },
    { 6, nullptr, 6, -12, kPieceEpi13SsPhantom46 },
    { 8, nullptr, 14, -12, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceChest },
    { 16, nullptr, 6, -8, kPieceNone },
    { 17, nullptr, 10, -8, kPieceNone },
    { 18, nullptr, 14, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceChest },
    { 22, nullptr, -10, -4, kPieceEpi13SsChampion46 },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceNone },
    { 26, nullptr, 6, -4, kPieceNone },
    { 28, nullptr, 14, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceChest },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceEpi13SsDespot37 },
    { 38, nullptr, 14, 0, kPieceNone },
    { 39, nullptr, 18, 0, kPieceEpi13SsGarland48 },
    { 40, nullptr, -18, 4, kPieceChest },
    { 42, nullptr, -10, 4, kPieceNone },
    { 48, nullptr, 14, 4, kPieceNone },
    { 50, nullptr, -18, 8, kPieceNone },
    { 54, nullptr, -2, 8, kPieceChest },
    { 60, nullptr, -18, 12, kPieceEpi13SsReaper46 },
    { 61, nullptr, -14, 12, kPieceNone },
    { 62, nullptr, -10, 12, kPieceNone },
    { 63, nullptr, -6, 12, kPieceNone },
    { 64, nullptr, -2, 12, kPieceNone },
    { 65, nullptr, 2, 12, kPieceNone },
    { 67, nullptr, 10, 12, kPieceNone },
    { 68, nullptr, 14, 12, kPieceNone },
};
static const BoardDef kEpi13SsDef = { kEpi13SsDiscs, 39, 30, 39 };
// 8) Edge of Discord, floor 1 (island 3; panel read live 2026-12-30): 36 discs, entry 54 at
// (-2,8), Stigma (type 7, step) on 14 at (-2,-8) moving to the next floor. False Hero Lv41
// (Old Chaos Shrine; HP 4579, Triton's Dagger 1 of 4) on 13; Ephemeral Summoner Lv40
// (Dream's End; HP 4481, Battle Bamboo 1 of 4) on 15; chest on 24 (opened before this save);
// Imitation Liegeman Lv41 (Pandaemonium; HP 4348, Rapier 1 of 4) on 32; Fleeting Flash Lv39
// (Orphan's Cradle; HP 4530, Sirius 1 of 4) on 36; assist on 45 (random per entry).
static const BoardDisc kEpi13Ed1Discs[36] = {
    { 1, nullptr, -14, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceNone },
    { 7, nullptr, 10, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceEpi13Ed1Hero41 },
    { 14, nullptr, -2, -8, kPieceEpi13StigmaNext },
    { 15, nullptr, 2, -8, kPieceEpi13Ed1Summoner40 },
    { 16, nullptr, 6, -8, kPieceNone },
    { 19, nullptr, 18, -8, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceChest },
    { 25, nullptr, 2, -4, kPieceNone },
    { 27, nullptr, 10, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceEpi13Ed1Liegeman41 },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceEpi13Ed1Flash39 },
    { 37, nullptr, 10, 0, kPieceNone },
    { 38, nullptr, 14, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
    { 45, nullptr, 2, 4, kPieceNone },
    { 47, nullptr, 10, 4, kPieceNone },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
    { 54, nullptr, -2, 8, kPieceNone },
    { 55, nullptr, 2, 8, kPieceNone },
    { 56, nullptr, 6, 8, kPieceNone },
    { 58, nullptr, 14, 8, kPieceNone },
    { 64, nullptr, -2, 12, kPieceNone },
};
static const BoardDef kEpi13Ed1Def = { kEpi13Ed1Discs, 36, 54, 14 };
// 9) Edge of Discord, floor 2: 45 discs, entry 64 at (-2,12), Stigma on 14 at (-2,-8).
// Phoenix Down (Item01) on 7; Potion (Item00, "Restores HP and EX Gauge to 100%") on 11;
// Transient Lion Lv43 (Ultimecia's Castle; HP 4845, Sun Blade 1 of 4) on 25; Emblem on 26
// (gimick_02); Capricious Thief Lv43 (M.S. Prima Vista; HP 4808, Estoc 1 of 4) on 27;
// Imitation Liegeman Lv41 (Pandaemonium; HP 4579, Gold Sword 1 of 4) on 31; Emblem on 32
// (gimick_01); Imaginary Soldier Lv43 (Planet's Core; HP 4614, Sexy Cologne 1 of 4) on 33;
// Delusory Knight Lv42 (Lunar Subterrane; HP 4870, Claymore 1 of 4) on 45; Delusory Dragoon
// Lv39 (Lunar Subterrane; HP 4421, Scorpion 1 of 4) on 53; assist on 23.
static const BoardDisc kEpi13Ed2Discs[45] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 1, nullptr, -14, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceNone },
    { 6, nullptr, 6, -12, kPieceNone },
    { 7, nullptr, 10, -12, kPieceNone },
    { 8, nullptr, 14, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceEpi13StigmaNext },
    { 17, nullptr, 10, -8, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceEpi13Ed2Lion43 },
    { 26, nullptr, 6, -4, kPieceNone },
    { 27, nullptr, 10, -4, kPieceEpi13Ed2Thief43 },
    { 28, nullptr, 14, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceEpi13Ed2Liegeman41 },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceEpi13Ed2Soldier43 },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 37, nullptr, 10, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
    { 45, nullptr, 2, 4, kPieceEpi13Ed2Knight42 },
    { 48, nullptr, 14, 4, kPieceNone },
    { 50, nullptr, -18, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceEpi13Ed2Dragoon39 },
    { 54, nullptr, -2, 8, kPieceNone },
    { 55, nullptr, 2, 8, kPieceNone },
    { 57, nullptr, 10, 8, kPieceNone },
    { 58, nullptr, 14, 8, kPieceNone },
    { 60, nullptr, -18, 12, kPieceNone },
    { 61, nullptr, -14, 12, kPieceNone },
    { 62, nullptr, -10, 12, kPieceNone },
    { 64, nullptr, -2, 12, kPieceNone },
    { 66, nullptr, 6, 12, kPieceNone },
    { 67, nullptr, 10, 12, kPieceNone },
    { 68, nullptr, 14, 12, kPieceNone },
};
static const BoardDef kEpi13Ed2Def = { kEpi13Ed2Discs, 45, 64, 14 };
// 10) Edge of Discord, floor 3: 35 discs, entry 54 at (-2,8), the ??? piece (type 13, boss)
// on 24 at (-2,-4) is Chaos Lv44 (Edge of Madness; HP 5150, CP 382, Bravery 514, Attack 88,
// Defense 92, Luck 32, Chaosbringer 1 of 4), three consecutive battles then the Epilogue
// ending. Emblems on 23 (gimick_02), 25 (gimick_04) and 34 (gimick_01); Potion (Item00) on
// 52 ("HP recovered 100%!"); Phoenix Down (Item01) on 56; assist on 35.
static const BoardDisc kEpi13Ed3Discs[35] = {
    { 1, nullptr, -14, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceNone },
    { 7, nullptr, 10, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPieceNone },
    { 16, nullptr, 6, -8, kPieceNone },
    { 19, nullptr, 18, -8, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceUnknown },
    { 25, nullptr, 2, -4, kPieceNone },
    { 27, nullptr, 10, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceNone },
    { 37, nullptr, 10, 0, kPieceNone },
    { 38, nullptr, 14, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
    { 47, nullptr, 10, 4, kPieceNone },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
    { 54, nullptr, -2, 8, kPieceNone },
    { 55, nullptr, 2, 8, kPieceNone },
    { 56, nullptr, 6, 8, kPieceNone },
    { 58, nullptr, 14, 8, kPieceNone },
    { 64, nullptr, -2, 12, kPieceNone },
};
static const BoardDef kEpi13Ed3Def = { kEpi13Ed3Discs, 35, 54, 24 };
// Chapter 7's Gateway of Melting Snows (live 2026-12-26 from the 100% save's Chapter 7
// replay, which opens directly on this board). 19 discs, entry 20 at (-18,-4), Stigma 35 at
// (2,0). Imaginary Brawler Lv 4 (Old Chaos Shrine) on 12; Imaginary Brawler Lv 1 (Order's
// Sanctuary) on 23 -- the piece ran two battles, the second Imaginary Brawler Lv 4 (Old
// Chaos Shrine), consumed after both; Idle Sky Pirate Lv 1 (Order's Sanctuary) on 24;
// Ephemeral Summoner Lv 4 (Old Chaos Shrine) on 42; the Summonstone (Magic Pot, AUTO) chest
// on 2 and the chest on 22 are already opened on this save; the switch on 25 opens the KP
// tutorial.
static const BoardDisc kMeltingDiscs[19] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceSummonstone },
    { 4, nullptr, -2, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceMeltingBrawler4 },
    { 15, nullptr, 2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceChest },
    { 23, nullptr, -6, -4, kPieceMeltingBrawler1 },
    { 24, nullptr, -2, -4, kPieceMeltingPirate1 },
    { 25, nullptr, 2, -4, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceStigma },
    { 40, nullptr, -18, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceMeltingSummoner4 },
    { 44, nullptr, -2, 4, kPieceNone },
};
static const BoardDef kMeltingDef = { kMeltingDiscs, 19, 20, 35 };
// Chapter 7's Frozen Continent (live 2026-12-26 from the 100% save's Chapter 7 replay; the
// field's counted route led there once the ground was read with height). 18 discs, entry 21
// at (-14,-4), no Stigma: the finish is the ??? piece on disc 3 (type 4), which is Ultimecia
// Lv 12 at Ultimecia's Castle and leads into the chapter's closing scene. Imaginary Brawler
// Lv 4 (Old Chaos Shrine) on 2; Ephemeral Summoner Lv 1 (Old Chaos Shrine) on 10; Delusory
// Dragoon Lv 1 (Ultimecia's Castle) on 12; Fleeting Flash Lv 4 (Old Chaos Shrine) on 20;
// Fallacious Tree Lv16 (Old Chaos Shrine) on 24; Imaginary Brawler Lv 4 (The Rift) on 42;
// chest on 25 (20 gil); Potion pickup on 52.
static const BoardDisc kFrozenDiscs[18] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceFrozenBrawler4Ocs },
    { 3, nullptr, -6, -12, kPieceUnknown },
    { 10, nullptr, -18, -8, kPieceFrozenSummoner1Ocs },
    { 12, nullptr, -10, -8, kPieceFrozenDragoon1Ult },
    { 20, nullptr, -18, -4, kPieceFrozenFlash4Ocs },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceFrozenTree16Ocs },
    { 25, nullptr, 2, -4, kPieceChest },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceFrozenBrawler4Rift },
    { 52, nullptr, -10, 8, kPiecePotion },
};
static const BoardDef kFrozenDef = { kFrozenDiscs, 18, 21, -1 };
// Chapter 7's Snow of Sorrow (live 2026-12-26). Same 16-disc set, entry 22 and Stigma 42 as
// Chapter 2's Snow of Sorrow, but a different piece population, so the piece model is the
// tie-breaker: disc 24 holds enemy01 and disc 33 enemy02 here, where Chapter 2's board has
// nothing on either. Counterfeit Wraith Lv 7 (Kefka's Tower) on 2; Fleeting Flash Lv 11 then
// Ephemeral Summoner Lv 11 (both Old Chaos Shrine) on 11; Imitation Despot Lv 11 (The Rift)
// on 24; Transient Gunner Lv 7 (Kefka's Tower) on 33; chests on 0 and 3 (20 and 50 gil).
// The enemy06 record on disc 20 is tabled as a generic manikin (see kBoardPieces).
static const BoardDisc kSnow7Discs[16] = {
    { 0, nullptr, -18, -12, kPieceChest },
    { 1, nullptr, -14, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceSnow7Wraith7Kefka },
    { 3, nullptr, -6, -12, kPieceChest },
    { 11, nullptr, -14, -8, kPieceSnow7Flash11Ocs },
    { 20, nullptr, -18, -4, kPieceManikin },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceSnow7Despot11Rift },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceSnow7Gunner7Kefka },
    { 42, nullptr, -10, 4, kPieceStigma },
    { 43, nullptr, -6, 4, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
};
static const BoardPieceSig kSnow7Sig[2] = { { 24, "enemy01" }, { 33, "enemy02" } };
static const BoardDef kSnow7Def = { kSnow7Discs, 16, 22, 42, kSnow7Sig, 2 };
// Chapter 7's Ryukahn Gateway (live 2026-12-26; NOT Chapter 6's Ryukahn, which has a
// different disc set). 18 discs, entry 42 at (-10,4), Stigma on 2 at (-10,-12) -- it plays
// the chapter's closing Kain scene and reads "Level finished." with no battle. Kain assist
// piece on 11; Fleeting Flash Lv 16 (Old Chaos Shrine) on 30; Delusory Dragoon Lv 11 (Old
// Chaos Shrine) on 23; Imaginary Brawler Lv 11 (Pandaemonium) on 13; chest on 40 (20 gil).
// Disc 10's enemy04 piece sits behind the disc-11 Kain piece, which did not clear on any
// repeated talk and blocked the way to it; it is tabled as a generic manikin.
static const BoardDisc kRyukahn7Discs[18] = {
    { 2, nullptr, -10, -12, kPieceStigma },
    { 10, nullptr, -18, -8, kPieceManikin },
    { 11, nullptr, -14, -8, kPieceKain },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceRyu7Brawler11Panda },
    { 15, nullptr, 2, -8, kPieceNone },
    { 16, nullptr, 6, -8, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceRyu7Dragoon11Ocs },
    { 30, nullptr, -18, 0, kPieceRyu7Flash16Ocs },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceChest },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
};
static const BoardDef kRyukahn7Def = { kRyukahn7Discs, 18, 42, 2 };
// Epilogue's optional blue gateway Recurring Tragedy (live 2026-12-26; entered from the
// field's key-39 gate). 28 discs, entry 60 at (-18,12), Stigma on 40 at (-18,4). Ephemeral
// Summoner Lv 24 (Dream's End) on 1; Transient Gunner Lv 24 (Ultimecia's Castle) on 21;
// Phantasmal Girl Lv 24 (Kefka's Tower) on 34; Idle Sky Pirate Lv 24 (Sky Fortress Bahamut)
// on 54; Delusory Dragoon Lv 24 (Lunar Subterrane) on 65; chests on 0 (50 gil) and 20
// (20 gil). KP chance Win within 90 seconds.
static const BoardDisc kRecTragedyDiscs[28] = {
    { 0, nullptr, -18, -12, kPieceChest },
    { 1, nullptr, -14, -12, kPieceRtSummoner24Dreams },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceNone },
    { 15, nullptr, 2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceChest },
    { 21, nullptr, -14, -4, kPieceRtGunner24Ult },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceNone },
    { 34, nullptr, -2, 0, kPieceRtGirl24Kefka },
    { 35, nullptr, 2, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceStigma },
    { 42, nullptr, -10, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
    { 50, nullptr, -18, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
    { 54, nullptr, -2, 8, kPieceRtPirate24Bahamut },
    { 60, nullptr, -18, 12, kPieceNone },
    { 61, nullptr, -14, 12, kPieceNone },
    { 62, nullptr, -10, 12, kPieceNone },
    { 63, nullptr, -6, 12, kPieceNone },
    { 64, nullptr, -2, 12, kPieceNone },
    { 65, nullptr, 2, 12, kPieceRtDragoon24Lunar },
};
static const BoardDef kRecTragedyDef = { kRecTragedyDiscs, 28, 60, 40 };
// Epilogue's optional blue gateway Gateway of Lost Innocence (live 2026-12-26; entered from
// the field's key-38 gate). 18 discs, entry 11 at (-14,-8), Stigma on 1 at (-14,-12).
// Phantasmal Harlequin Lv 19 (Orphan's Cradle) on 2; Transient Witch Lv 24 (Crystal World)
// on 4; False Stalwart Lv 24 (The Rift) on 20; Imaginary Champion Lv 35 (The Rift) on 25;
// chests on 16 and 36 (50 gil each). KP chance BRV Break within 60 sec.
static const BoardDisc kLostInnocenceDiscs[18] = {
    { 1, nullptr, -14, -12, kPieceStigma },
    { 2, nullptr, -10, -12, kPieceLiHarlequin19Cradle },
    { 3, nullptr, -6, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceLiWitch24Crystal },
    { 11, nullptr, -14, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 16, nullptr, 6, -8, kPieceChest },
    { 20, nullptr, -18, -4, kPieceLiStalwart24Rift },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceLiChampion35Rift },
    { 26, nullptr, 6, -4, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceChest },
};
static const BoardDef kLostInnocenceDef = { kLostInnocenceDiscs, 18, 11, 1 };
// Scenario 013's Prologue board (live 2026-12-27 on the 100% save's Story Mode, addendum 152):
// the field gate "Forsaken Kingdom" (key 41). 18 discs, entry 20 at (-18,-4), Stigma on 25
// at (2,-4). False Hero Lv 8 (Order's Sanctuary) on 23; Fleeting Flash Lv 8 (Order's
// Sanctuary) on 24; chest on 52 (500 gil); the buff tiles on 22/23 (type 11 Emblem pieces)
// are named from the game's own text by LivePiece and are not tabled. The hidden switch on
// 21 (type 12) never showed a line and is not tabled.
static const BoardDisc kForsaken13Discs[18] = {
    { 1, nullptr, -14, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPiece13ProlFalseHero },
    { 24, nullptr, -2, -4, kPiece13ProlFleetingFlash },
    { 25, nullptr, 2, -4, kPieceStigma },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 52, nullptr, -10, 8, kPieceChest },
    { 53, nullptr, -6, 8, kPieceNone },
    { 54, nullptr, -2, 8, kPieceNone },
};
static const BoardDef kForsaken13Def = { kForsaken13Discs, 18, 20, 25 };
// Main Scenario 013 Chapter 1's first board (live 2026-12-27; the chapter opens directly on
// it after the card, its play box and the opening captions and scene). 21 discs, entry 52 at
// (-10,8), Stigma on 2 at (-10,-12). Fleeting Flash Lv 8 (Pandaemonium - Top Floor) on 10;
// False Hero Lv 5 (Old Chaos Shrine) on 12; Capricious Thief Lv 8 (Pandaemonium - Top
// Floor) on 14; Capricious Thief Lv 5 (Old Chaos Shrine) on 22; chests 500 gil each on 21,
// 23 and 35 (the 23 and 35 chests belong to later boards); here: chests on 0, 4 and 21 (500
// gil each); Tidus assist on 34; the Emblem buff tile on 32 and the chest on 23 belong to
// the next board's text (see kBoardPieces) -- this board holds the chests on 0, 4 and 21 and
// the Emblem on 32. Tidus assist on 34.
static const BoardDisc kCh1FirstDiscs[21] = {
    { 0, nullptr, -18, -12, kPieceChest },
    { 1, nullptr, -14, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceStigma },
    { 3, nullptr, -6, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceChest },
    { 10, nullptr, -18, -8, kPiece13C1FleetingFlash8Pand },
    { 12, nullptr, -10, -8, kPiece13C1FalseHero5Ocs },
    { 14, nullptr, -2, -8, kPiece13C1CapThief8Pand },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceChest },
    { 22, nullptr, -10, -4, kPiece13C1CapThief5Ocs },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 52, nullptr, -10, 8, kPieceNone },
};
static const BoardDef kCh1FirstDef = { kCh1FirstDiscs, 21, 52, 2 };
// Chapter 1's Gateway of Good and Evil (live 2026-12-27). 19 discs, entry 32 at (-10,0), no
// Stigma: the finish is the ??? piece (type 13) on 15, Firion Lv 14 at The Rift, and after
// the win a scene plays and the gateway is exited. Delusory Dragoon Lv 5 (Pandaemonium) on
// 52; Imaginary Brawler Lv 8 (Pandaemonium - Top Floor) on 44; Ephemeral Vision Lv 8 (The
// Rift) on 12; Imaginary Champion Lv 5 (Pandaemonium) on 23; Firion assist on 24 (a talk
// piece that stayed live and blocked its disc); chest on 45 (500 gil). Buff tiles (Emblem)
// on 22 and 42 are named from the game's own text.
static const BoardDisc kGgeDiscs[19] = {
    { 2, nullptr, -10, -12, kPieceNone },
    { 12, nullptr, -10, -8, kPiece13GgeEphemeralVision8Rift },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPieceUnknown },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPiece13GgeImaginaryChampion5Pand },
    { 24, nullptr, -2, -4, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPiece13GgeImaginaryBrawler8Pand },
    { 45, nullptr, 2, 4, kPieceChest },
    { 52, nullptr, -10, 8, kPiece13GgeDelusoryDragoon5Pand },
    { 53, nullptr, -6, 8, kPieceNone },
};
static const BoardDef kGgeDef = { kGgeDiscs, 19, 32, -1 };
// Chapter 1's Beyond the Continent (live 2026-12-27). 18 discs, entry 30 at (-18,0), Stigma
// on 50 at (-18,8). Delusory Knight Lv 9 (Order's Sanctuary) on 22 and 51; Ephemeral Vision
// Lv 9 (M.S. Prima Vista) on 52; Imaginary Champion Lv 15 (M.S. Prima Vista) on 34;
// Imaginary Soldier Lv 15 (Order's Sanctuary) on 54; chests 500 gil each on 23 and 35; Cecil
// assist on 33 (a talk piece that blocked its disc); Emblem tile on 44 named from live text.
static const BoardDisc kBtcDiscs[18] = {
    { 11, nullptr, -14, -8, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPiece13BtcDelusoryKnight9Ocs },
    { 23, nullptr, -6, -4, kPieceChest },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPiece13BtcImaginaryChampion15Prima },
    { 35, nullptr, 2, 0, kPieceChest },
    { 42, nullptr, -10, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
    { 50, nullptr, -18, 8, kPieceStigma },
    { 51, nullptr, -14, 8, kPiece13BtcDelusoryKnight9Ocs },
    { 52, nullptr, -10, 8, kPiece13BtcEphemeralVision9Prima },
    { 54, nullptr, -2, 8, kPiece13BtcImaginarySoldier15Ocs },
};
static const BoardDef kBtcDef = { kBtcDiscs, 18, 30, 50 };
// Chapter 1's Dried River Gateway (live 2026-12-27). 15 discs, entry 3 at (-6,-12), Stigma
// on 40 at (-18,4). Delusory Warlock Lv 20 (Crystal World) on 10; Imaginary Soldier Lv 14
// (Planet's Core) on 24; Fallacious Wanderer Lv 14 (Crystal World) on 43; Phantasmal
// Harlequin Lv 19 (Sky Fortress Bahamut) on 41; chest on 0 (already used on this save);
// Emblem tiles on 20 and 23 (initial bravery and booster accessory) named from live text.
static const BoardDisc kDrgDiscs[15] = {
    { 0, nullptr, -18, -12, kPieceChest },
    { 3, nullptr, -6, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPiece13DrgDelusoryWarlock20Crystal },
    { 13, nullptr, -6, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPiece13DrgImaginarySoldier14Core },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceStigma },
    { 41, nullptr, -14, 4, kPiece13DrgPhantasmalHarlequin19Bahamut },
    { 42, nullptr, -10, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPiece13DrgFallaciousWanderer14Crystal },
};
static const BoardDef kDrgDef = { kDrgDiscs, 15, 3, 40 };
// Chapter 1's Gulg Gateway (live 2026-12-27; the chapter's last board, its ??? on 25 is
// Sephiroth Lv 20 at Planet's Core and beating him plays the chapter's closing scene and
// "Exited the gateway." to the Story Mode chapter card). 20 discs, entry 11 at (-14,-8), no
// Stigma: the finish is the ??? piece (type 13) on 25 at (2,-4). Idle Sky Pirate Lv 14
// (Order's Sanctuary) on 3; Capricious Reaper Lv 25 (Sky Fortress Bahamut) on 31; Transient
// Gunner Lv 14 (Order's Sanctuary) on 32; Counterfeit Wraith Lv 19 (Sky Fortress Bahamut) on
// 34; Potion pickup on 41 ("Potion — Restores HP and EX Gauge to 100%.", "HP recovered
// 100%!"); chest on 51 (500 gil). The enemy03 piece on disc 0 sits on a disc with no
// neighbour in the set and was never reachable, so it is not tabled (kPieceNone). Emblem
// tiles on 12 and 30 are named from the game's own text.
static const BoardDisc kGulg13Discs[20] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPiece13GulgPirate14Ocs },
    { 4, nullptr, -2, -12, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceUnknown },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPiece13GulgReaper25Bahamut },
    { 32, nullptr, -10, 0, kPiece13GulgGunner14Ocs },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPiece13GulgWraith19Bahamut },
    { 35, nullptr, 2, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPiece13GulgPotion },
    { 43, nullptr, -6, 4, kPieceNone },
    { 51, nullptr, -14, 8, kPieceChest },
};
static const BoardDef kGulg13Def = { kGulg13Discs, 20, 11, -1 };
// Main Scenario 013 Chapter 2's first board (live 2026-12-27; the chapter opens directly on
// it after the card, the play box, the opening caption and scene). Its disc geometry, entry
// disc 20 and Stigma 26 match Chapter 4's West Melmond Gateway in Scenario 012 exactly, so
// the piece models are the tie-break (added after the first live read named West Melmond's
// pieces over this board): enemy03 on disc 1, enemy00 on 22 and enemy01 on 24 here. 17 discs,
// entry 20 at (-18,-4), Stigma on 26 at (6,-4). Delusory Knight Lv 9 (Old Chaos Shrine) on
// 1; Ephemeral Summoner Lv 5 (World of Darkness) on 22; Counterfeit Wraith Lv 5 (World of
// Darkness) on 24; Counterfeit Youth Lv 9 (Old Chaos Shrine) on 41; chests 500 gil each on
// 2 and 51; Terra assist on 12; Emblem tile on 21; KP chance Win within 90 seconds (the
// prompt's own top-left panel read "KP Win within 90 seconds").
static const BoardDisc kCh2FirstDiscs[17] = {
    { 1, nullptr, -14, -12, kPiece13C2Knight9Ocs },
    { 2, nullptr, -10, -12, kPieceChest },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPiece13C2Summoner5Wod },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPiece13C2Wraith5Wod },
    { 25, nullptr, 2, -4, kPieceNone },
    { 26, nullptr, 6, -4, kPieceStigma },
    { 31, nullptr, -14, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPiece13C2Youth9Ocs },
    { 45, nullptr, 2, 4, kPieceNone },
    { 51, nullptr, -14, 8, kPieceChest },
};
static const BoardPieceSig kCh2FirstSig[3] = { { 1, "enemy03" }, { 22, "enemy00" }, { 24, "enemy01" } };
static const BoardDef kCh2FirstDef = { kCh2FirstDiscs, 17, 20, 26, kCh2FirstSig, 3 };
// Chapter 2's North Melmond Gateway (live 2026-12-27; the field gate key 58). 17 discs,
// entry 63 at (-6,12), Stigma on 3 at (-6,-12). False Hero Lv 9 (M.S. Prima Vista; HP 1 and
// Bravery 729 on its Opponent Info, a Gambler's Spirit battle) on 13; Phantasmal Harlequin
// Lv 5 (M.S. Prima Vista) on 22; Fleeting Flash Lv 9 (Lunar Subterrane) on 34; Capricious
// Thief Lv 9 (Lunar Subterrane) on 52; chest on 35 (500 gil); Emblem tiles on 33, 43 and 54
// named from the game's own text; Terra assist on 45. KP chance Win within 90 seconds (the
// prompt's panel read "KP Win within 90 seconds").
static const BoardDisc kCh2NmDiscs[17] = {
    { 3, nullptr, -6, -12, kPieceStigma },
    { 13, nullptr, -6, -8, kPiece13C2FalseHero9Prima },
    { 22, nullptr, -10, -4, kPiece13C2Harlequin5Prima },
    { 23, nullptr, -6, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPiece13C2Flash9Lunar },
    { 35, nullptr, 2, 0, kPieceChest },
    { 41, nullptr, -14, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 45, nullptr, 2, 4, kPieceNone },
    { 51, nullptr, -14, 8, kPieceNone },
    { 52, nullptr, -10, 8, kPiece13C2Thief9Lunar },
    { 53, nullptr, -6, 8, kPieceNone },
    { 54, nullptr, -2, 8, kPieceNone },
    { 63, nullptr, -6, 12, kPieceNone },
};
static const BoardDef kCh2NmDef = { kCh2NmDiscs, 17, 63, 3 };
// Chapter 2's Gateway to Decay (live 2026-12-27; the field gate key 59; entering plays a
// moogle dialogue before the board). 17 discs, entry 20 at (-18,-4), no Stigma: the finish
// is the ??? piece (type 13) on 46 at (6,4), Terra Lv 14 at Old Chaos Shrine, and after her
// victory "Exited the gateway." returns to the field. Imaginary Champion Lv 18 (Lunar
// Subterrane) on 14; Transient Gunner Lv 18 (Crystal Tower) on 25; Transient Gunner Lv 13
// (Lunar Subterrane) on 44; Imaginary Soldier Lv 18 (Crystal Tower) on 45; a Summonstone
// chest on 26 (named from the game's own text; already used on this save); Emblem tiles on
// 24 and 33; Terra assist on 11. KP chance Win within 90 seconds (prompt panel read).
static const BoardDisc kCh2GdDiscs[17] = {
    { 11, nullptr, -14, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPiece13C2Champion18Lunar },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPiece13C2Gunner18Crystal },
    { 26, nullptr, 6, -4, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPiece13C2Gunner13Lunar },
    { 45, nullptr, 2, 4, kPiece13C2Soldier18Crystal },
    { 46, nullptr, 6, 4, kPieceUnknown },
    { 51, nullptr, -14, 8, kPieceNone },
};
static const BoardDef kCh2GdDef = { kCh2GdDiscs, 17, 20, -1 };
// Chapter 2's Omen of Destruction (live 2026-12-27; the field gate key 60, the second gate
// after Gateway to Decay). 18 discs, entry 30 at (-18,0), Stigma on 44 at (-2,4). Capricious
// Thief Lv 13 (Dream's End) on 33; False Stalwart Lv 13 (Dream's End) on 23; Phantasmal
// Harlequin Lv 24 (M.S. Prima Vista) on 14; Phantasmal Girl Lv 18 (Crystal World) on 43;
// chest on 4 (500 gil); Emblem tiles on 13 and 32 (magic critical rate up; stage bravery up
// at battle start) named from the game's own text. KP chance BRV Break within 60 sec (the
// prompt's panel read "KP BRV Break within 60 sec"). The Stigma's scene is Cosmos and the
// Onion Knight about Terra and the Cloud of Darkness, then "Level finished." to the field
// at (-87,241) with Seasonless Gateway and Gateway to the Shrine left open.
static const BoardDisc kCh2OmenDiscs[18] = {
    { 4, nullptr, -2, -12, kPieceChest },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPiece13C2Harlequin24Prima },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPiece13C2Stalwart13Dreams },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPiece13C2Thief13Dreams },
    { 41, nullptr, -14, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPiece13C2Girl18Crystal },
    { 44, nullptr, -2, 4, kPieceStigma },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
    { 54, nullptr, -2, 8, kPieceNone },
    { 62, nullptr, -10, 12, kPieceNone },
};
static const BoardDef kCh2OmenDef = { kCh2OmenDiscs, 18, 30, 44 };
// Chapter 2's Seasonless Gateway (live 2026-12-27; field gate key 61). 19 discs, entry 31 at
// (-14,0), no Stigma: the finish is the ??? piece (type 13) on 55 at (2,8), the Cloud of
// Darkness Lv 20 at World of Darkness, whose victory plays the chapter's ending scenes (the
// Onion Knight and Terra; "We have been defeated by a child!", the crystal, the Emperor) and
// returns to the story select, so this board IS Chapter 2's final one. Counterfeit Wraith
// Lv 18 (Crystal Tower) on 10; Counterfeit Youth Lv 13 (Crystal World) on 33 and 43; False
// Stalwart Lv 18 (Crystal Tower) on 23; Phantasmal Girl Lv 18 (Crystal World) on 50 (its
// own entry: this board's KP chance differs from the Omen board's); chest on 60 (500 gil); Emblem tiles on 30 and 32
// (magic critical rate up; Booster Accessory multiplier) named from the game's own text.
// The gate panel read "Seasonless Gateway. KP Chance: Win within 90 seconds. Rules:
// Enabled. Skills: Enabled." The next chapter's opening narration replays the Chapter 2
// board 1 map, which is why this board's clear sends the run back there.
static const BoardDisc kCh2SlDiscs[19] = {
    { 10, nullptr, -18, -8, kPiece13C2Wraith18Crystal },
    { 20, nullptr, -18, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPiece13C2Stalwart18Crystal },
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPiece13C2Youth13Crystal },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPiece13C2Youth13CrystalB },
    { 44, nullptr, -2, 4, kPieceNone },
    { 50, nullptr, -18, 8, kPiece13C2Girl18CrystalW },
    { 53, nullptr, -6, 8, kPieceNone },
    { 54, nullptr, -2, 8, kPieceNone },
    { 55, nullptr, 2, 8, kPieceUnknown },
    { 60, nullptr, -18, 12, kPieceChest },
};
static const BoardDef kCh2SlDef = { kCh2SlDiscs, 19, 31, -1 };
// Chapter 3's first board (live 2026-12-27; the chapter opens directly on it after the
// card, the play box, the opening narration "Terra arrives at a land to the south together
// with the Onion Knight." and the Onion Knight's scene). 15 discs, entry 22 at (-10,-4),
// Stigma on 42 at (-10,4); the Onion Knight is the assist on 53. Phantasmal Girl Lv 7
// (Lunar Subterrane) on 11; Phantasmal Harlequin Lv 7 (Order's Sanctuary) on 31; Counterfeit
// Youth Lv 4 (Order's Sanctuary) on 33; Idle Sky Pirate Lv 4 (Lunar Subterrane) on 43;
// chests on 0 and 3 (500 gil each); Emblem tile on 23 (Booster Accessory multiplier). KP
// chance Win within 90 seconds (the prompt's panel read "KP Win within 90 seconds"). The
// Stigma's scene is Terra thanking the Onion Knight; "Level finished." returns to the field
// at (47,262) with Frozen Continent, Solitude and Treachery and Gateway of Melting Snows
// open (the Chapter 7 map of Scenario 012; check for a fingerprint collision with 012's
// Chapter 7 boards when tabling them).
static const BoardDisc kCh3First13Discs[15] = {
    { 0, nullptr, -18, -12, kPieceChest },
    { 1, nullptr, -14, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceChest },
    { 11, nullptr, -14, -8, kPiece13C3Girl7Lunar },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 31, nullptr, -14, 0, kPiece13C3Harlequin7SoS },
    { 33, nullptr, -6, 0, kPiece13C3Youth4SoS },
    { 42, nullptr, -10, 4, kPieceStigma },
    { 43, nullptr, -6, 4, kPiece13C3Pirate4Lunar },
    { 53, nullptr, -6, 8, kPieceNone },
};
static const BoardDef kCh3First13Def = { kCh3First13Discs, 15, 22, 42 };
// Chapter 3's Frozen Continent (live 2026-12-27; the field gate key 77, the nearest of the
// three open gates). Its disc set and entry match Scenario 012's Chapter 7 Frozen Continent
// exactly, but that board has no Stigma and this one has one on disc 3, so 012's def would
// claim it and leave every battle piece silent (measured: prompt text [] on the live run);
// the 013 def names the Stigma and the piece models are its signature (enemy02 on 2,
// enemy01 on 12, enemy04 on 24). 18 discs, entry 21 at (-14,-4), Stigma on 3 at (-6,-12).
// Phantasmal Girl Lv 4 (Orphan's Cradle) on 2; Idle Sky Pirate Lv 4 (World of Darkness) on
// 12; Phantasmal Harlequin Lv 7 (World of Darkness) on 24; Delusory Dragoon Lv 7 (Orphan's
// Cradle) on 42; chests on 25 and 52 (500 gil each); Emblem on 22 (Booster Accessory
// multiplier); the Onion Knight as the assist on 32 (the pak names him on line 4). KP
// chance Win within 90 seconds (the gate panel read "Frozen Continent. KP Chance: Win
// within 90 seconds. Rules: Enabled. Skills: Enabled."). The Stigma's scene is Kefka
// taunting Terra, then the Onion Knight and Terra run.
static const BoardDisc kCh3FrozenDiscs[19] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPiece13C3Girl4Cradle },
    { 3, nullptr, -6, -12, kPieceStigma },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPiece13C3Pirate4Wod },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPiece13C3Harlequin7Wod },
    { 25, nullptr, 2, -4, kPieceChest },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPiece13C3Dragoon7Cradle },
    { 52, nullptr, -10, 8, kPieceChest },
};
static const BoardPieceSig kCh3FrozenSig[3] = { { 2, "enemy02" }, { 12, "enemy01" }, { 24, "enemy04" } };
static const BoardDef kCh3Frozen13Def = { kCh3FrozenDiscs, 19, 21, 3, kCh3FrozenSig, 3 };
// Chapter 3's Solitude and Treachery (live 2026-12-27; the field gate key 81, the gate
// reached after Frozen Continent). Its disc set, entry 21 and Stigma 20 are Scenario 012's
// Chapter 7 Solitude and Treachery exactly; the 013 board's own battles differ (measured:
// the VS and Opponent Info screens named Imitation Liegeman Lv 7 at Crystal Tower, not the
// prompt text of 012's board), and its KP chance is BRV Break within 60 sec where 012's is
// Win within 90 seconds. 19 discs, entry 21 at (-14,-4), Stigma on 20 at (-18,-4).
// Imitation Liegeman Lv 7 (Crystal Tower) on 3; its win chained into the adjacent Delusory
// Knight Lv 7 (Old Chaos Shrine) on 12 (the game's chain draws in a beaten piece's
// neighbours); Imaginary Champion Lv 7
// (Old Chaos Shrine) on 5; Delusory Knight Lv 7 (Old Chaos Shrine) on 12; False Stalwart
// Lv 7 (Crystal Tower) on 32; Fallacious Wanderer Lv 7 (Crystal Tower) on 43; chest on 6
// (50 gil); Emblem on 13 (Initial BRV 0 for both fighters) and on 33 (magic critical rate
// up), both named from the board pak's own text. The Stigma's scene ends with "Level
// finished." and returns to the field at (210,308) with Gateway of Melting Snows and
// Ryukahn Gateway open.
static const BoardDisc kCh3SolitudeDiscs[19] = {
    { 3, nullptr, -6, -12, kPiece13C3SolLiegeman7Crystal },
    { 4, nullptr, -2, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPiece13C3SolChampion7Ocs },
    { 6, nullptr, 6, -12, kPieceChest },
    { 12, nullptr, -10, -8, kPiece13C3SolKnight7Ocs },
    { 13, nullptr, -6, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceStigma },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceNone },
    { 32, nullptr, -10, 0, kPiece13C3SolStalwart7Crystal },
    { 33, nullptr, -6, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 43, nullptr, -6, 4, kPiece13C3SolWanderer7Crystal },
    { 44, nullptr, -2, 4, kPieceNone },
    { 45, nullptr, 2, 4, kPieceNone },
    { 46, nullptr, 6, 4, kPieceNone },
};
static const BoardPieceSig kCh3SolitudeSig[3] = { { 3, "enemy01" }, { 12, "enemy02" }, { 43, "enemy04" } };
static const BoardDef kCh3Solitude13Def = { kCh3SolitudeDiscs, 19, 21, 20, kCh3SolitudeSig, 3 };
// Chapter 3's Gateway of Melting Snows (live 2026-12-27; the field gate key 78 at
// (259.01,345.15)). 21 discs once the bridge is open; discs 24 and 25 are LATE: disc 24
// turned on after the win on disc 11 and disc 25 after the chained win on disc 13, and 25
// is the only way to disc 35. Entry 20 at (-18,-4), no Stigma: the finish is the ??? piece
// (type 13) on 35 at (2,0), engaged from 25 -- its victory plays the mirror fight
// (Phantasmal Harlequin Lv 14, Planet's Core) and then the story battle with Cloud Lv 8
// (Planet's Core), after which the field returns with Cloud as an assistant and the scene
// points to a gateway up north. Delusory Warlock Lv 9 (Old Chaos Shrine) on 11; Phantasmal
// Girl Lv 14 (Empyreal Paradox) on 12; Phantasmal Harlequin Lv 9 (Old Chaos Shrine) on 13;
// chest on 2 (500 gil); Emblem on 22 (Booster Accessory x5) and 32 (Initial BRV Boost);
// discs 40 and 44 hold enemy pieces that never became reachable (their discs have no
// neighbour in the set). KP chance BRV Break within 60 sec (prompt panel).
static const BoardDisc kCh3Melting13Discs[20] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceChest },
    { 4, nullptr, -2, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPiece13C3MelWarlock9Ocs },
    { 12, nullptr, -10, -8, kPiece13C3MelGirl14Empyreal },
    { 13, nullptr, -6, -8, kPiece13C3MelHarlequin9Ocs },
    { 15, nullptr, 2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone, true },
    { 25, nullptr, 2, -4, kPieceNone, true },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceUnknown },
    { 40, nullptr, -18, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
};
static const BoardDef kCh3Melting13Def = { kCh3Melting13Discs, 20, 20, -1, nullptr, 0 };
// Chapter 3's Ryukahn Gateway (live 2026-12-27; field gate key 82 at (280.68,327.56), opened
// from the field at (299,340) after Gateway of Melting Snows). 20 discs now, entry 42 at
// (-10,4), Stigma on 2 at (-10,-12). Imaginary Brawler Lv 14 (Pandaemonium) on 14;
// Transient Gunner Lv 14 (Empyreal Paradox) on 21; Counterfeit Wraith Lv 22 (The Rift) on
// 30; Idle Sky Pirate Lv 14 (Empyreal Paradox) on 34; the Potion pick-up on 16, the
// Emblem on 32 (Initial BRV Boost), the Cloud assist on 36 and the chest on 40 are named
// from the board pak's own text. Discs 11 and 20 are marked late: discs 10's only
// neighbours in the set are 11 and 20, so the enemy on 10 is unreachable until they turn
// on (as 24 and 25 did on Gateway of Melting Snows). Disc 10's enemy04 piece identity is
// not yet measured and it is tabled kPieceNone. KP chance Win within 90 seconds (gate
// panel).
// Main Scenario 013 Chapter 8 "Trust": Ryukahn Gateway (live 2026-12-30; field gate key 101
// at (280.7,327.6) on the map the post-Garland pocket's region gate leads to; the panel read
// "Ryukahn Gateway. KP Chance: BRV Break within 60 sec. Rules: Enabled. Skills: Enabled.").
// 21 discs, entry 42 at (-10,4), Stigma on 2 at (-10,-12). Its fingerprint matches Chapter
// 3's 22-disc Ryukahn board exactly except that disc 20 is absent and disc 30 is empty (the
// Chapter 3 board has a piece on 30), so the signature names the piece models measured live
// on this board (14 enemy07, 21 enemy06, 34 enemy08, 50 enemy09, 36 asist2) and leaves 30
// empty; without it Chapter 3's names were spoken over this board.
static const BoardDisc kCh8Ryu13Discs[21] = {
    { 2, nullptr, -10, -12, kPieceStigma },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPiece13C8RyuFlash14Pand },
    { 15, nullptr, 2, -8, kPieceNone },
    { 16, nullptr, 6, -8, kPieceChest },
    { 21, nullptr, -14, -4, kPiece13C8RyuKnight9Kefka },
    { 23, nullptr, -6, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPiece13C8RyuThief9Uc },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPiece13C8RyuSquall },
    { 40, nullptr, -18, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
    { 50, nullptr, -18, 8, kPiece13C8RyuYouth14Old },
};
static const BoardPieceSig kCh8Ryu13Sig[] = {
    { 14, "enemy07" }, { 21, "enemy06" }, { 34, "enemy08" }, { 50, "enemy09" }, { 36, "asist2" }, { 30, "-" },
};
static const BoardDef kCh8Ryu13Def = { kCh8Ryu13Discs, 21, 42, 2, kCh8Ryu13Sig, 6 };
static const BoardDisc kCh3Ryukahn13Discs[22] = {
    { 2, nullptr, -10, -12, kPieceStigma },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone, true },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPiece13C3RyuBrawler14Pand },
    { 15, nullptr, 2, -8, kPieceNone },
    { 16, nullptr, 6, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone, true },
    { 21, nullptr, -14, -4, kPiece13C3RyuGunner14Empyreal },
    { 23, nullptr, -6, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPiece13C3RyuWraith22Rift },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPiece13C3RyuPirate14Empyreal },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
    { 50, nullptr, -18, 8, kPieceNone },
};
static const BoardDef kCh3Ryukahn13Def = { kCh3Ryukahn13Discs, 22, 42, 2 };
// Chapter 3's Gateway of True Intent (live 2026-12-27; the field gate key 79). 16 discs,
// entry 53 at (-6,8), Stigma on 3 at (-6,-12) (reached through disc 13). Its disc set is
// Scenario 012's Chapter 6 Gateway of True Intent plus disc 11, so the fingerprint is its
// own. Transient Gunner Lv 18 (Phantom Train) on 11; Phantasmal Harlequin Lv 13
// (Pandaemonium) on 13; Counterfeit Youth Lv 18 (Phantom Train) on 24; Capricious Reaper Lv
// 13 (Old Chaos Shrine) on 51; Cloud assist on 44; Emblem on 22 (Magic Critical Rate Up),
// 23 (Stage BRV Boost) and 33 (Magic Damage 0, a red Emblem). KP chance BRV Break within 60
// sec (panel).
static const BoardDisc kCh3TrueIntent13Discs[16] = {
    { 3, nullptr, -6, -12, kPieceStigma },
    { 11, nullptr, -14, -8, kPiece13C3TiGunner18Phantom },
    { 13, nullptr, -6, -8, kPiece13C3TiHarlequin13Pand },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPiece13C3TiYouth18Phantom },
    { 25, nullptr, 2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
    { 51, nullptr, -14, 8, kPiece13C3TiReaper13Ocs },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
    { 55, nullptr, 2, 8, kPieceNone },
};
static const BoardDef kCh3TrueIntent13Def = { kCh3TrueIntent13Discs, 16, 53, 3 };
// Chapter 3's Crescent Lake Gateway (live 2026-12-28; the field gate key 80). 17 discs,
// entry 20 at (-18,-4), no Stigma: the finish is the ??? piece (type 13) on 55 at (2,8).
// Its disc set is Scenario 012's Chapter 1 Crescent Lake Gateway without discs 26 and 42,
// so the fingerprint is its own. Transient Witch Lv 18 (Old Chaos Shrine) on 12;
// Phantasmal Harlequin Lv 13 (Phantom Train) on 23; Delusory Dragoon Lv 13 (Orphan's
// Cradle) on 25; Phantasmal Girl Lv 18 (Phantom Train) on 45; chest on 2 (500 gil); the
// Cloud assist on 36 and the Emblems on 22, 34 and 35 are named from the board pak text.
// KP chance Win within 90 seconds (gate panel).
static const BoardDisc kCh3Crescent13Discs[17] = {
    { 2, nullptr, -10, -12, kPieceNone },
    { 12, nullptr, -10, -8, kPiece13C3ClWitch18Ocs },
    { 16, nullptr, 6, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPiece13C3ClHarlequin13Phantom },
    { 25, nullptr, 2, -4, kPiece13C3ClDragoon13Cradle },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceNone },
    { 45, nullptr, 2, 4, kPiece13C3ClGirl18Phantom },
    { 52, nullptr, -10, 8, kPieceNone },
    { 55, nullptr, 2, 8, kPieceUnknown },
};
static const BoardDef kCh3Crescent13Def = { kCh3Crescent13Discs, 17, 20, -1 };
// Main Scenario 013 Chapter 4's first board (live 2026-12-28; no field gate, the chapter
// opens on it). 18 discs, entry 4 at (-2,-12), Stigma on 1 at (-14,-12). Delusory Knight
// Lv 3 (Empyreal Paradox) on 15; Capricious Thief Lv 8 (Old Chaos Shrine) on 34; the
// Firion assist on 42; Emblem on 14 (Initial BRV Boost); chest on 45. The pieces on 11
// (enemy03) and 44 (enemy04) sit behind disc 34 and are tabled kPieceNone until fought.
static const BoardDisc kCh4First13Discs[18] = {
    { 1, nullptr, -14, -12, kPieceStigma },
    { 4, nullptr, -2, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPiece13C4FirstGunner3Core },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPiece13C4FirstKnight3Empyreal },
    { 16, nullptr, 6, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPiece13C4FirstThief8Ocs },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPiece13C4FirstFlash8Ocs },
    { 45, nullptr, 2, 4, kPieceNone },
};
static const BoardDef kCh4First13Def = { kCh4First13Discs, 18, 4, 1 };
// Chapter 4's Gateway to the Shore (live 2026-12-28; field gate key 64 at (331.46,125.99)).
// 17 discs, entry 22 at (-10,-4), Stigma on 1 at (-14,-12). Delusory Knight Lv 8 (Old Chaos
// Shrine) on 20; Imaginary Soldier Lv 8 (Old Chaos Shrine) on 34; Phantasmal Girl Lv 8
// (Empyreal Paradox) on 41; the Tidus assist on 42, the Emblems on 30 (Physical Critical
// Rate Up) and 32 and the enemy03 on 11 are named from the board pak once 11 is reached.
static const BoardDisc kCh4Shore13Discs[17] = {
    { 1, nullptr, -14, -12, kPieceStigma },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPiece13C4G1Youth8Empyreal },
    { 14, nullptr, -2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPiece13C4G1Knight8Ocs },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPiece13C4G1Soldier8Ocs },
    { 36, nullptr, 6, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPiece13C4G1Girl8Empyreal },
    { 42, nullptr, -10, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 51, nullptr, -14, 8, kPieceNone },
};
static const BoardDef kCh4Shore13Def = { kCh4Shore13Discs, 17, 22, 1 };
// Main Scenario 013 Chapter 4's End of Isolation Gateway (live 2026-12-28; field gate key
// 68 at (366.03,151.94)). 19 discs, entry 12 at (-10,-8), Stigma 53 at (-6,8). Entry scene
// "There's no one around. This is a perfect opportunity to train." Emblems on 2 and 22.
static const BoardDisc kCh4EndIso13Discs[19] = {
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPiece13C4G2Phantom19Rift },
    { 4, nullptr, -2, -12, kPieceChest },
    { 10, nullptr, -18, -8, kPiece13C4G2Harlequin14Pand },
    { 12, nullptr, -10, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPiece13C4G2Champion14Pand },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPiece13C4G2Stalwart8Rift },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
    { 50, nullptr, -18, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceStigma },
};
static const BoardDef kCh4EndIso13Def = { kCh4EndIso13Discs, 19, 12, 53 };
// Main Scenario 013 Chapter 4's Gateway of Fools and Hope (live 2026-12-28; gate panel
// "Gateway of Fools and Hope. KP Chance: Win within 90 seconds. Rules: Enabled. Skills:
// Enabled."; opening lines "My brother should be up ahead." / "I need to get some
// information on the crystals for everyone."). 15 discs, entry 20 at (-18,-4), no Stigma:
// the finish is the ??? piece (type 4) on 15 at (2,-8). Chest on 1 (contents dropped by the
// harness on the opening run; the record was cleared), Emblems on 12 and 22.
static const BoardDisc kCh4Fools13Discs[15] = {
    { 1, nullptr, -14, -12, kPieceChest },
    { 2, nullptr, -10, -12, kPiece13C4G3Wraith21Kefka },
    { 4, nullptr, -2, -12, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPieceUnknown },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPiece13C4G3Knight8Kefka },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPiece13C4G3Dragoon8Pand },
    { 43, nullptr, -6, 4, kPiece13C4G3Summoner14Pand },
};
static const BoardDef kCh4Fools13Def = { kCh4Fools13Discs, 15, 20, -1 };
// Main Scenario 013 Chapter 4's Sunken Lake Gateway (live 2026-12-28; gate panel "Sunken
// Lake Gateway. KP Chance: BRV Break within 60 sec. Rules: Enabled. Skills: Enabled.";
// opening Golbez/Cecil scene, the last line "Will I...find the answers if I continue
// fighting?"). The disc set, entry 20 at (-18,-4) and Stigma 26 at (6,-4) are Scenario
// 012's Sunken Lake Gateway exactly: before this def existed the reader spoke 012's table
// over the live board ("Delusory Dragoon - Lv 3. KP chance: Win battle." for the Lv 18
// Delusory Dragoon really standing there), so the 013 def is identified by piece models
// and listed before kSunkenDef. Emblem on 22; chest on 44 (500 gil).
static const BoardDisc kCh4Sunken13Discs[15] = {
    { 1, nullptr, -14, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPiece13C4G4Warlock11Lunar },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPiece13C4G4Dragoon18Dreams },
    { 24, nullptr, -2, -4, kPiece13C4G4Soldier11Dreams },
    { 25, nullptr, 2, -4, kPieceNone },
    { 26, nullptr, 6, -4, kPieceStigma },
    { 32, nullptr, -10, 0, kPiece13C4G4Champion18Lunar },
    { 34, nullptr, -2, 0, kPiece13C4G4Reaper23Dreams },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceChest },
};
static const BoardPieceSig kCh4Sunken13Sig[] = {
    { 3, "enemy03" }, { 23, "enemy00" }, { 24, "enemy05" }, { 32, "enemy04" }, { 34, "enemy01" },
};
static const BoardDef kCh4Sunken13Def = { kCh4Sunken13Discs, 15, 20, 26, kCh4Sunken13Sig, 5 };
// Main Scenario 013 Chapter 4's Gulg Gateway (live 2026-12-28; gate panel "Gulg Gateway.
// KP Chance: Win within 90 seconds. Rules: Enabled. Skills: Enabled."; entry line "Now I
// know that I must fight... no matter who my opponent might be."). The disc set (20 discs
// including 11) and entry disc 11 at (-14,-8) are Chapter 2's Gulg Gateway exactly, so the
// 013 def is identified by piece models and listed before kGulg13Def. No Stigma: the ???
// piece (type 13) on 25 at (2,-4) is the finish. Emblems on 12 and 30; chest on 51.
static const BoardDisc kCh4Gulg13Discs[20] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPiece13C4G5Pirate11Train },
    { 20, nullptr, -18, -4, kPiece13C4G5Warlock18Train },
    { 21, nullptr, -14, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceUnknown },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPiece13C4G5Liegeman18Crystal },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPiece13C4G5Knight11Os },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 51, nullptr, -14, 8, kPieceChest },
};
static const BoardPieceSig kCh4Gulg13Sig[] = {
    { 13, "enemy00" }, { 20, "enemy05" }, { 31, "enemy04" }, { 33, "enemy01" },
};
static const BoardDef kCh4Gulg13Def = { kCh4Gulg13Discs, 20, 11, -1, kCh4Gulg13Sig, 4 };
// Main Scenario 013 Chapter 5's first board (live 2026-12-28). 18 discs, entry 4 at
// (-2,-12), Stigma 1 at (-14,-12): the same fingerprint as Chapter 4's first board, so the
// 013 def is identified by piece models and listed before it.
static const BoardDisc kCh5First13Discs[18] = {
    { 1, nullptr, -14, -12, kPieceStigma },
    { 4, nullptr, -2, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPiece13C5F1Youth4Wod },
    { 11, nullptr, -14, -8, kPiece13C5F1Phantom4Ocs },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPiece13C5F1Vision4Wod },
    { 16, nullptr, 6, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPiece13C5F1Vision9Wod },
    { 45, nullptr, 2, 4, kPieceChest },
};
static const BoardPieceSig kCh5First13Sig[] = {
    { 10, "enemy05" }, { 42, "asist" }, { 45, "tbox01" },
};
static const BoardDef kCh5First13Def = { kCh5First13Discs, 18, 4, 1, kCh5First13Sig, 3 };
// Main Scenario 013 Chapter 5's Gateway to the Shore (live 2026-12-28). 17 discs, entry 22
// at (-10,-4), Stigma 1 at (-14,-12): the same fingerprint as Chapter 4's Gateway to the
// Shore, so the 013 def is identified by piece models (the emblem on 31 and the switch on
// 11) and listed before it.
static const BoardDisc kCh5Shore13Discs[17] = {
    { 1, nullptr, -14, -12, kPieceStigma },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPiece13C5G1Youth9Prima },
    { 14, nullptr, -2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPiece13C5G1Vision4Prima },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPiece13C5G1Soldier4Bahamut },
    { 36, nullptr, 6, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPiece13C5G1Vision9Bahamut },
    { 42, nullptr, -10, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 51, nullptr, -14, 8, kPieceNone },
};
static const BoardPieceSig kCh5Shore13Sig[] = {
    { 31, "gimick_02" }, { 11, "swicth00" },
};
static const BoardDef kCh5Shore13Def = { kCh5Shore13Discs, 17, 22, 1, kCh5Shore13Sig, 2 };
// Main Scenario 013 Chapter 5's Sage's Path Gateway (live 2026-12-28). 22 discs, entry 20 at
// (-18,-4), no Stigma: the ??? piece (type 4) on 7 at (10,-12) is the finish. The same disc
// set and entry as 012's Sage's Path Gateway, so the 013 def is identified by piece models
// and listed before it.
static const BoardDisc kCh5Sage13Discs[22] = {
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPiece13C5G2Phantom9Crystal },
    { 5, nullptr, 2, -12, kPieceNone },
    { 6, nullptr, 6, -12, kPieceNone },
    { 7, nullptr, 10, -12, kPieceUnknown },
    { 12, nullptr, -10, -8, kPiece13C5G2Flash4Wod },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPiece13C5G2Thief4Crystal },
    { 16, nullptr, 6, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPiece13C5G2Vision9Bahamut },
    { 26, nullptr, 6, -4, kPieceNone },
    { 32, nullptr, -10, 0, kPiece13C5G2Thief9Wod },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 42, nullptr, -10, 4, kPieceChest },
    { 44, nullptr, -2, 4, kPieceNone },
};
static const BoardPieceSig kCh5Sage13Sig[] = {
    { 3, "enemy02" }, { 12, "enemy01" }, { 14, "enemy03" }, { 25, "enemy04" }, { 26, "switch00" },
};
static const BoardDef kCh5Sage13Def = { kCh5Sage13Discs, 22, 20, -1, kCh5Sage13Sig, 5 };
// Main Scenario 013 Chapter 5's Legendary Lake Gateway (live 2026-12-28). 17 discs, entry 32
// at (-10,0), Stigma 34 at (-2,0): the same fingerprint as 012's Legendary Lake Gateway, so
// the 013 def is identified by piece models and listed before it.
static const BoardDisc kCh5Lake13Discs[17] = {
    { 1, nullptr, -14, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPiece13C5G3Summoner16Crystal },
    { 3, nullptr, -6, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPiece13C5G3Dragoon16Crystal },
    { 5, nullptr, 2, -12, kPieceChest },
    { 10, nullptr, -18, -8, kPiece13C5G3Phantom16Prima },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPiece13C5G3Summoner10Crystal },
    { 14, nullptr, -2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPiece13C5G3Warlock10Prima },
    { 30, nullptr, -18, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceStigma },
};
static const BoardPieceSig kCh5Lake13Sig[] = {
    { 2, "enemy03" }, { 4, "enemy02" }, { 10, "enemy04" }, { 13, "enemy01" }, { 24, "enemy00" },
};
static const BoardDef kCh5Lake13Def = { kCh5Lake13Discs, 17, 32, 34, kCh5Lake13Sig, 5 };
// Main Scenario 013 Chapter 5's Hidden Darkness Gateway (live 2026-12-28). 18 discs, entry 23
// at (-10,-4), Stigma 14 at (-2,-8). Chapter 2's and Chapter 6's Hidden Darkness boards share
// this fingerprint and stay untabled, so this 013 def is identified by piece models.
static const BoardDisc kCh5Hidden13Discs[18] = {
    { 0, nullptr, -18, -12, kPieceChest },
    { 3, nullptr, -6, -12, kPiece13C5G4Brawler16Dreams },
    { 4, nullptr, -2, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPiece13C5G4Tree25Dreams },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceStigma },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPiece13C5G4Knight16Core },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPiece13C5G4Wraith10Core },
    { 36, nullptr, 6, 0, kPieceChest },
};
static const BoardPieceSig kCh5Hidden13Sig[] = {
    { 0, "tbox02" }, { 3, "enemy03" }, { 10, "enemy01" }, { 21, "enemy00" }, { 35, "enemy05" },
};
static const BoardDef kCh5Hidden13Def = { kCh5Hidden13Discs, 18, 23, 14, kCh5Hidden13Sig, 5 };
// Main Scenario 013 Chapter 5's Encounters and Treason (live 2026-12-28). 24 discs, entry
// 53 at (-6,8), Stigma 31 at (-14,0). Chapter 2's Encounters and Treason shares the disc set
// and entry (without a Stigma), so this 013 def is identified by piece models and listed
// before it. Disc 0 is in the set but has no cardinal neighbour in it.
static const BoardDisc kCh5Enc13Discs[24] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPiece13C5G5Thief19Os },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceStigma },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPiece13C5G5Phantom10Os },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPiece13C5G5Summoner10Dreams },
    { 37, nullptr, 10, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 50, nullptr, -18, 8, kPieceChest },
    { 51, nullptr, -14, 8, kPiece13C5G5Wraith26Dreams },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
    { 63, nullptr, -6, 12, kPieceNone },
    { 64, nullptr, -2, 12, kPieceNone },
};
static const BoardPieceSig kCh5Enc13Sig[] = {
    { 13, "enemy07" }, { 34, "enemy00" }, { 36, "enemy03" }, { 51, "enemy01" },
};
static const BoardDef kCh5Enc13Def = { kCh5Enc13Discs, 24, 53, 31, kCh5Enc13Sig, 4 };
// Main Scenario 013 Chapter 5's Crescent Lake Gateway (live 2026-12-28). 20 discs (012's
// kLakeDef set of 19 plus disc 62 below 52, which the 012 fingerprint does not scan), entry
// 20 at (-18,-4), Stigma 55 at (2,8). Identified by piece models, listed before kLakeDef.
static const BoardDisc kCh5Cres13Discs[20] = {
    { 2, nullptr, -10, -12, kPieceChest },
    { 12, nullptr, -10, -8, kPiece13C5G6Thief16Crystal },
    { 16, nullptr, 6, -8, kPiece13C5G6Thief16Pand },
    { 20, nullptr, -18, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPiece13C5G6Pirate16Pand },
    { 25, nullptr, 2, -4, kPiece13C5G6Summoner10Crystal },
    { 26, nullptr, 6, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 45, nullptr, 2, 4, kPieceNone },
    { 52, nullptr, -10, 8, kPiece13C5G6Thief10Crystal },
    { 55, nullptr, 2, 8, kPieceStigma },
    { 62, nullptr, -10, 12, kPieceNone },
};
static const BoardPieceSig kCh5Cres13Sig[] = {
    { 12, "enemy01" }, { 16, "enemy05" }, { 23, "enemy10" }, { 25, "enemy02" }, { 52, "enemy07" },
};
static const BoardDef kCh5Cres13Def = { kCh5Cres13Discs, 20, 20, 55, kCh5Cres13Sig, 5 };
// Main Scenario 013 Chapter 5's Gulg Gateway (live 2026-12-28). 20 discs, entry 11 at
// (-14,-8), no Stigma: the ??? piece (type 13) on 25 at (2,-4) is the finish. The same disc
// set and entry as Chapter 4's Gulg Gateway (kCh4Gulg13Def), so this def is identified by
// the emblem on 33 (gimick_04; Chapter 4's 33 is the Delusory Knight enemy01) and the ???
// on 25, both of which stay live until the board ends, and is listed before it.
static const BoardDisc kCh5Gulg13Discs[20] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPiece13C5G7Stalwart19Kefka },
    { 4, nullptr, -2, -12, kPieceChest },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPiece13C5G7Brawler10Kefka },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceUnknown },
    { 30, nullptr, -18, 0, kPiece13C5G7Stalwart10Crystal },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPiece13C5G7Liegeman10Crystal },
    { 35, nullptr, 2, 0, kPiece13C5G7Vision19Crystal },
    { 41, nullptr, -14, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 51, nullptr, -14, 8, kPieceNone },
};
static const BoardPieceSig kCh5Gulg13Sig[] = {
    { 33, "gimick_04" }, { 25, "step" },
};
static const BoardDef kCh5Gulg13Def = { kCh5Gulg13Discs, 20, 11, -1, kCh5Gulg13Sig, 2 };
// Main Scenario 013 Chapter 6's first board (live 2026-12-28). 18 discs at entry, entry 12
// at (-10,-8), Stigma 53 at (-6,8); disc 42 (-10,4) is present on arrival and gone after the
// battles, when disc 40 (-18,4) appears, so both are late discs (at grid 43 the arrival then
// reads "Left: nothing").
static const BoardDisc kCh6First13Discs[19] = {
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPiece13C6B1Liegeman12Pand },
    { 4, nullptr, -2, -12, kPieceChest },
    { 10, nullptr, -18, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPiece13C6B1Hero7PandTop },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPiece13C6B1Liegeman7Pand },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone, true },
    { 42, nullptr, -10, 4, kPieceNone, true },
    { 43, nullptr, -6, 4, kPiece13C6B1Flash7PandTop },
    { 44, nullptr, -2, 4, kPieceNone },
    { 50, nullptr, -18, 8, kPieceChest },
    { 53, nullptr, -6, 8, kPieceStigma },
};
static const BoardPieceSig kCh6First13Sig[] = {
    { 3, "enemy03" }, { 23, "enemy01" }, { 30, "enemy00" }, { 43, "enemy04" }, { 53, "step" },
};
static const BoardDef kCh6First13Def = { kCh6First13Discs, 19, 12, 53, kCh6First13Sig, 5 };
// Main Scenario 013 Chapter 6's Legendary Lake Gateway (live 2026-12-28). 17 discs, entry 32
// at (-10,0), Stigma 34 at (-2,0); the same disc set, entry and Stigma as 012's kLegendaryDef,
// so this 013 def is identified by piece models and listed before it.
static const BoardDisc kCh6Lake13Discs[17] = {
    { 1, nullptr, -14, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPiece13C6LakeWanderer12Crystal },
    { 5, nullptr, 2, -12, kPieceChest },
    { 10, nullptr, -18, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPiece13C6LakePhantom12Lunar },
    { 14, nullptr, -2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPiece13C6LakeSummoner12Lunar },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPiece13C6LakeSoldier7Crystal },
    { 30, nullptr, -18, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceUnknown },
};
static const BoardPieceSig kCh6Lake13Sig[] = {
    { 4, "enemy02" }, { 13, "enemy01" }, { 20, "enemy06" }, { 24, "enemy00" }, { 34, "step" },
};
static const BoardDef kCh6Lake13Def = { kCh6Lake13Discs, 17, 32, 34, kCh6Lake13Sig, 5 };
// Main Scenario 013 Chapter 6's Hidden Darkness Gateway (live 2026-12-28). 18 discs, entry 23
// at (-6,-4), Stigma 14 at (-2,-8); the same disc set, entry and Stigma as Chapter 5's
// Hidden Darkness and 012's, so this 013 def is identified by piece models and listed first.
static const BoardDisc kCh6Hidden13Discs[18] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPiece13C6HDPirate12Crystal },
    { 4, nullptr, -2, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPiece13C6HDWitch12Lunar },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceStigma },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPiece13C6HDDespot12Kefka },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 32, nullptr, -10, 0, kPiece13C6HDDragoon7Pand },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPiece13C6HDChampion21Crystal },
    { 36, nullptr, 6, 0, kPieceChest },
};
static const BoardPieceSig kCh6Hidden13Sig[] = {
    { 3, "enemy03" }, { 12, "enemy02" }, { 21, "enemy00" }, { 32, "enemy04" }, { 35, "enemy05" },
};
static const BoardDef kCh6Hidden13Def = { kCh6Hidden13Discs, 18, 23, 14, kCh6Hidden13Sig, 5 };
// Main Scenario 013 Chapter 6's Encounters and Treason (live 2026-12-28). 24 discs, entry 53
// at (-6,8), no Stigma: the ??? piece (type 4) on 31 is the finish. The same disc set and
// entry as 012's kEncountersDef and Chapter 5's Encounters and Treason, so this 013 def is
// identified by piece models and listed before both. Disc 30's battle piece is tabled as a
// generic manikin (never reached).
static const BoardDisc kCh6Enc13Discs[24] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPiece13C6EncTree11Wod },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPiece13C6EncGirl18Crystal },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceManikin },
    { 31, nullptr, -14, 0, kPieceUnknown },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPiece13C6EncGirl11Crystal },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceNone },
    { 37, nullptr, 10, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 50, nullptr, -18, 8, kPieceChest },
    { 51, nullptr, -14, 8, kPiece13C6EncDespot18Crystal },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
    { 63, nullptr, -6, 12, kPieceNone },
    { 64, nullptr, -2, 12, kPieceNone },
};
static const BoardPieceSig kCh6Enc13Sig[] = {
    { 13, "enemy07" }, { 15, "enemy02" }, { 31, "step" }, { 34, "enemy00" }, { 51, "enemy01" },
};
static const BoardDef kCh6Enc13Def = { kCh6Enc13Discs, 24, 53, -1, kCh6Enc13Sig, 5 };
// Main Scenario 013 Chapter 7's first board (live 2026-12-28). 19 discs, entry 20 at
// (-18,-4), Stigma 25 at (2,-4). Disc 0's battle piece is tabled as a generic manikin
// (never reached: no neighbour in the set).
static const BoardDisc kCh7First13Discs[19] = {
    { 0, nullptr, -18, -12, kPieceManikin },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPiece13C7B1Thief12Crystal },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPiece13C7B1Witch6Crystal },
    { 25, nullptr, 2, -4, kPieceStigma },
    { 30, nullptr, -18, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPiece13C7B1Lion6Os },
    { 41, nullptr, -14, 4, kPieceChest },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
    { 52, nullptr, -10, 8, kPieceNone },
};
static const BoardPieceSig kCh7First13Sig[] = {
    { 22, "enemy01" }, { 24, "enemy03" }, { 40, "enemy02" }, { 41, "tbox01" }, { 25, "step" },
};
static const BoardDef kCh7First13Def = { kCh7First13Discs, 19, 20, 25, kCh7First13Sig, 5 };
// Main Scenario 013 Chapter 6's Gateway of the Great Will (live 2026-12-29). 17 discs, entry
// 40 at (-18,4), Stigma 4 at (-2,-12). Delusory Dragoon Lv 11 on 22; Fallacious Wanderer
// Lv 18 on 24; Capricious Reaper Lv 18 on 42; Counterfeit Youth Lv 18 on 44; chest on 45;
// Emblem on 32 (gimick_01). No twin shares this disc set.
static const BoardDisc kCh6GW13Discs[17] = {
    { 4, nullptr, -2, -12, kPieceStigma },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPiece13C6GWdragoon11Pt },
    { 24, nullptr, -2, -4, kPiece13C6GWwanderer18Os },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPiece13C6GWreaper18Pt },
    { 44, nullptr, -2, 4, kPiece13C6GWyouth18Os },
    { 45, nullptr, 2, 4, kPieceChest },
    { 50, nullptr, -18, 8, kPieceNone },
    { 51, nullptr, -14, 8, kPieceNone },
};
static const BoardPieceSig kCh6GWSig[] = {
    { 4, "step" }, { 22, "enemy02" }, { 24, "enemy04" }, { 42, "enemy01" }, { 44, "enemy05" }, { 45, "tbox01" },
};
static const BoardDef kCh6GW13Def = { kCh6GW13Discs, 17, 40, 4, kCh6GWSig, 6 };
// Main Scenario 013 Chapter 6's The Gateway of Wails (live 2026-12-29). 18 discs, entry 17
// at (10,-8), no Stigma: the ??? piece (type 4) on 40 at (-18,4) is The Emperor Lv 22 and
// the finish. Fallacious Wanderer Lv 18 (Orphan's Cradle) on 14; Delusory Warlock Lv 18
// (Orphan's Cradle) on 12; False Stalwart Lv 18 (Phantom Train) on 30; Delusory Warlock
// Lv 11 (Phantom Train) on 42; chests on 2 and 43 (500 gil each); Emblem on 32 (gimick_01).
// Disc 10's battle piece (model enemy03) is an isolated disc (no neighbour in the set, never
// reached) tabled as a generic manikin. No twin shares this disc set.
static const BoardDisc kCh6Wails13Discs[18] = {
    { 2, nullptr, -10, -12, kPieceChest },
    { 10, nullptr, -18, -8, kPieceManikin },
    { 12, nullptr, -10, -8, kPiece13C6WailsWarlock18Oc },
    { 14, nullptr, -2, -8, kPiece13C6WailsWanderer18Oc },
    { 15, nullptr, 2, -8, kPieceNone },
    { 16, nullptr, 6, -8, kPieceNone },
    { 17, nullptr, 10, -8, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 26, nullptr, 6, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPiece13C6WailsStalwart18Pt },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceUnknown },
    { 42, nullptr, -10, 4, kPiece13C6WailsWarlock11Pt },
    { 43, nullptr, -6, 4, kPieceChest },
};
static const BoardPieceSig kCh6WailsSig[] = {
    { 2, "tbox01" }, { 10, "enemy03" }, { 12, "enemy02" }, { 14, "enemy00" }, { 30, "enemy06" },
    { 40, "step" }, { 42, "enemy05" }, { 43, "tbox03" },
};
static const BoardDef kCh6Wails13Def = { kCh6Wails13Discs, 18, 17, -1, kCh6WailsSig, 8 };
// Main Scenario 013 Chapter 7's Northern Mirage Gateway (live 2026-12-29). 23 discs, entry
// 50 at (-18,8), Stigma 6 at (-14,-12). No twin shares this disc set.
static const BoardDisc kCh7North13Discs[23] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPiece13C7NMSummoner6Os },
    { 6, nullptr, 6, -12, kPieceStigma },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPiece13C7NMLiegeman12Rift },
    { 14, nullptr, -2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceManikin },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPiece13C7NMTree6Prima },
    { 34, nullptr, -2, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceChest },
    { 50, nullptr, -18, 8, kPieceNone },
    { 51, nullptr, -14, 8, kPieceNone },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPiece13C7NMGunner12Prima },
};
static const BoardPieceSig kCh7North13Sig[] = {
    { 5, "enemy00" }, { 6, "step" }, { 12, "enemy03" }, { 32, "enemy02" }, { 43, "tbox01" }, { 53, "enemy01" },
};
static const BoardDef kCh7North13Def = { kCh7North13Discs, 23, 50, 6, kCh7North13Sig, 6 };
// Main Scenario 013 Chapter 7's Eastern Mirage Gateway (live 2026-12-29). 21 discs, entry 30
// at (-18,0), no Stigma: the ??? piece (type 4) on 64 at (-2,12) is Kuja Lv 17 and the finish.
static const BoardDisc kCh7East13Discs[21] = {
    { 11, nullptr, -14, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPiece13C7EMLion12Old },
    { 15, nullptr, 2, -8, kPiece13C7EMBrawler12Rift },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceNone },
    { 26, nullptr, 6, -4, kPieceNone },
    { 27, nullptr, 10, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPiece13C7EMBrawler6Old },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPiece13C7EMWanderer6Old },
    { 36, nullptr, 6, 0, kPieceNone },
    { 45, nullptr, 2, 4, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
    { 54, nullptr, -2, 8, kPiece13C7EMReaper6Rift },
    { 55, nullptr, 2, 8, kPieceNone },
    { 64, nullptr, -2, 12, kPieceUnknown },
};
static const BoardPieceSig kCh7East13Sig[] = {
    { 13, "enemy01" }, { 15, "enemy02" }, { 33, "enemy00" }, { 35, "enemy03" }, { 54, "enemy05" }, { 64, "step" },
};
static const BoardDef kCh7East13Def = { kCh7East13Discs, 21, 30, -1, kCh7East13Sig, 6 };
// Main Scenario 013 Chapter 7's The Flowing Spring (live 2026-12-29). 20 discs, entry 20 at
// (-18,-4), Stigma 25 at (2,-4). No twin shares this disc set.
static const BoardDisc kCh7Flow13Discs[20] = {
    { 2, nullptr, -10, -12, kPieceChest },
    { 3, nullptr, -6, -12, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPiece13C7FSStalwart12Os },
    { 14, nullptr, -2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceStigma },
    { 31, nullptr, -14, 0, kPiece13C7FSWanderer6PandTop },
    { 33, nullptr, -6, 0, kPiece13C7FSWitch12Os },
    { 34, nullptr, -2, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 51, nullptr, -14, 8, kPiece13C7FSPirate6PandTop },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceNone },
};
static const BoardPieceSig kCh7Flow13Sig[] = {
    { 2, "tbox01" }, { 13, "enemy03" }, { 25, "step" }, { 31, "enemy00" }, { 33, "enemy05" }, { 51, "enemy04" },
};
static const BoardDef kCh7Flow13Def = { kCh7Flow13Discs, 20, 20, 25, kCh7Flow13Sig, 6 };
// Main Scenario 013 Chapter 7's Forgotten Trail (live 2026-12-29). 19 discs, entry 11 at
// (-14,-8), no Stigma: the ??? piece on 16 at (6,-8) is Warrior of Light Lv 20 (Crystal
// World) and the finish. False Hero Lv 13 (Planet's Core) on 14; Transient Lion Lv 19
// (Pandaemonium - Top Floor) on 15; Fleeting Flash Lv 13 (World of Darkness) on 20;
// Imitation Despot Lv 24 (World of Darkness) on 42; chest on 52 (500 gil); Emblems on 32
// (gimick_01) and on 14 (gimick_03, sharing the disc with the battle piece: the table names
// the battle the game's prompt shows, and LiveBattleOn lets the live reader name the Emblem
// once the battle is used up). Disc 40 (model enemy01) has no neighbour in the disc set and
// is tabled as a generic manikin.
static const BoardDisc kCh7FT13Discs[19] = {
    { 3, nullptr, -6, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPiece13C7FTFalseHero13Core },
    { 15, nullptr, 2, -8, kPiece13C7FTLion19PandTop },
    { 16, nullptr, 6, -8, kPieceUnknown },
    { 20, nullptr, -18, -4, kPiece13C7FTFlash13Wod },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceManikin },
    { 42, nullptr, -10, 4, kPiece13C7FTDespot24Wod },
    { 44, nullptr, -2, 4, kPieceNone },
    { 52, nullptr, -10, 8, kPieceChest },
};
static const BoardPieceSig kCh7FTSig[] = {
    { 14, "enemy05" }, { 15, "enemy03" }, { 16, "step" }, { 20, "enemy00" },
    { 40, "enemy01" }, { 42, "enemy06" }, { 52, "tbox01" },
};
static const BoardDef kCh7Ft13Def = { kCh7FT13Discs, 19, 11, -1, kCh7FTSig, 7 };
// Main Scenario 013 Chapter 7's Northern Lufenia Gateway (live 2026-12-29). 14 discs,
// entry 21 at (-14,-4), Stigma of Chaos 10 at (-18,-8). Phantasmal Harlequin Lv 13
// (Ultimecia's Castle) on 2; Fallacious Wanderer Lv 13 (Ultimecia's Castle) on 13;
// Transient Witch Lv 19 (M.S. Prima Vista) on 42; False Hero Lv 19 (M.S. Prima Vista)
// on 61; chest on 60 (50 gil); Emblems on 12 (gimick_01) and 51 (gimick_02).
static const BoardDisc kCh7NL13Discs[14] = {
    { 2, nullptr, -10, -12, kPiece13C7NLHarlequin13Uc },
    { 10, nullptr, -18, -8, kPieceStigma },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPiece13C7NLWanderer13Uc },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPiece13C7NLWitch19Prima },
    { 51, nullptr, -14, 8, kPieceNone },
    { 60, nullptr, -18, 12, kPieceChest },
    { 61, nullptr, -14, 12, kPiece13C7NLHero19Prima },
};
static const BoardPieceSig kCh7NLSig[] = {
    { 2, "enemy04" }, { 10, "step" }, { 12, "gimick_01" }, { 13, "enemy03" },
    { 42, "enemy01" }, { 51, "gimick_02" }, { 60, "tbox01" }, { 61, "enemy02" },
};
static const BoardDef kCh7Nl13Def = { kCh7NL13Discs, 14, 21, 10, kCh7NLSig, 8 };
// Main Scenario 013 Chapter 7's Southern Lufenia Gateway (live 2026-12-29). 19 discs,
// entry 42 at (-10,4), no Stigma: the ??? piece on 30 at (-18,0) is Ultimecia Lv 22
// (Ultimecia's Castle) and the finish. Transient Gunner Lv 19 (M.S. Prima Vista) on 0;
// Transient Witch Lv 13 (M.S. Prima Vista) on 20; Fallacious Wanderer Lv 13 (Ultimecia's
// Castle) on 2; Phantasmal Harlequin Lv 13 (Ultimecia's Castle) on 35; Imitation Liegeman
// Lv 19 (M.S. Prima Vista) on 13; Emblems on 11 (gimick_03) and 12 (gimick_01).
static const BoardDisc kCh7SL13Discs[19] = {
    { 0, nullptr, -18, -12, kPiece13C7SLGunner19Prima },
    { 1, nullptr, -14, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPiece13C7SLWanderer13Uc },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPiece13C7SLLiegeman19Prima },
    { 15, nullptr, 2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPiece13C7SLWitch13Prima },
    { 22, nullptr, -10, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceUnknown },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPiece13C7SLHarlequin13Uc },
    { 36, nullptr, 6, 0, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
};
static const BoardPieceSig kCh7SLSig[] = {
    { 0, "enemy07" }, { 2, "enemy01" }, { 11, "gimick_03" }, { 12, "gimick_01" },
    { 13, "enemy02" }, { 20, "enemy05" }, { 30, "step" }, { 35, "enemy04" },
};
static const BoardDef kCh7Sl13Def = { kCh7SL13Discs, 19, 42, -1, kCh7SLSig, 8 };
// Main Scenario 013 Chapter 8's first board, Gateway to a Micro Desert (live 2026-12-29).
// 20 discs, entry 20 at (-18,-4), Stigma 25 at (2,-4). Fallacious Wanderer Lv 12 (Lunar
// Subterrane) on 42; Idle Sky Pirate Lv 6 (Pandaemonium) on 23; Capricious Thief Lv 6
// (Pandaemonium) on 24; Bartz assist on 11; chests on 13 (tbox02) and 52 (tbox03), 500 gil
// each; Emblem on 22 (gimick_01); step 25 is Stigma of Chaos, finishing the level. Disc 0
// (enemy07) has no neighbour in the disc set and is tabled as a generic manikin. The
// top-left banner read "KP Win within 90 seconds". No twin shares this disc set, so no
// piece-model signature is needed (a signature would also drop the table as soon as a
// chest or battle piece is used up).
static const BoardDisc kCh8First13Discs[20] = {
    { 0, nullptr, -18, -12, kPieceManikin },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceChest },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPiece13C8B1Pirate6Pand },
    { 24, nullptr, -2, -4, kPiece13C8B1Thief6Pand },
    { 25, nullptr, 2, -4, kPieceStigma },
    { 30, nullptr, -18, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPiece13C8B1Wanderer12Lunar },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
    { 52, nullptr, -10, 8, kPieceChest },
};
static const BoardDef kCh8First13Def = { kCh8First13Discs, 20, 20, 25 };
// Main Scenario 013 Chapter 8's Gateway of Trials (live 2026-12-29). 22 discs, entry 35 at
// (2,0), no Stigma: the step piece (type 4) on 22 is the finish (Kefka Lv 12, Kefka's Tower).
// Capricious Thief Lv 6 (Pandaemonium - Top Floor) on 7; Fallacious Wanderer Lv 12
// (Pandaemonium - Top Floor) on 6; Capricious Reaper Lv 12 (Order's Sanctuary) on 1;
// Delusory Knight Lv 6 (Order's Sanctuary) on 14; Fallacious Wanderer Lv 6 (Order's
// Sanctuary) on 26; chest on 0 (tbox01, 500 gil); Bartz assist on 24; Emblems on 11
// (gimick_03), 17 (gimick_02) and 27 (gimick_01). The top-left banner read "KP Win within
// 90 seconds". The field panel was read live in full: "Gateway of Trials. KP Chance: Win
// within 90 seconds. Rules: Enabled. Skills: Enabled." No twin shares this disc set, so no
// piece-model signature is needed.
static const BoardDisc kCh8GT13Discs[22] = {
    { 0, nullptr, -18, -12, kPieceChest },
    { 1, nullptr, -14, -12, kPiece13C8GTReaper12Os },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceNone },
    { 6, nullptr, 6, -12, kPiece13C8GTWanderer12PandTop },
    { 7, nullptr, 10, -12, kPiece13C8GTThief6PandTop },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPiece13C8GTKnight6Os },
    { 17, nullptr, 10, -8, kPieceNone },
    { 22, nullptr, -10, -4, kPieceUnknown },
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceNone },
    { 26, nullptr, 6, -4, kPiece13C8GTWanderer6Os },
    { 27, nullptr, 10, -4, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceNone },
    { 37, nullptr, 10, 0, kPieceNone },
};
static const BoardDef kCh8GT13Def = { kCh8GT13Discs, 22, 35, -1 };
// Main Scenario 013 Chapter 8's Southern Lufenia Gateway (live 2026-12-29). Its 19-disc set,
// entry 42 at (-10,4) and no Stigma match Chapter 7's kCh7Sl13Def exactly, but the pieces are
// Chapter 8's: Capricious Thief Lv 9 (Ultimecia's Castle) on 44; Imitation Despot Lv 9
// (Pandaemonium) on 24; Capricious Reaper Lv 14 (Pandaemonium - Top Floor) on 35; Transient
// Lion Lv 14 (Pandaemonium - Top Floor) on 20; Fallacious Wanderer Lv 14 (Old Chaos Shrine)
// on 0; Emblem on 34 (gimick_05); step 30 is the finish (Garland Lv 17, Ultimecia's Castle).
// The field panel read "Southern Lufenia Gateway. KP Chance: BRV Break within 60 sec. Rules:
// Enabled. Skills: Enabled." Discs 2, 11 and 12 hold no piece in Chapter 8 (Chapter 7's
// board has enemy01 on 2 and Emblems on 11/12), so the signature names those empty grids
// ("-"): it distinguishes the two boards and stays matched after every piece is used up.
// Listed before kCh7Sl13Def.
static const BoardDisc kCh8SL13Discs[19] = {
    { 0, nullptr, -18, -12, kPiece13C8SLWanderer14Old },
    { 1, nullptr, -14, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPiece13C8SLLion14PandTop },
    { 22, nullptr, -10, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPiece13C8SLDespot9Pand },
    { 30, nullptr, -18, 0, kPieceUnknown },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPiece13C8SLReaper14PandTop },
    { 36, nullptr, 6, 0, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPiece13C8SLThief9Uc },
};
static const BoardPieceSig kCh8SLSig[] = {
    { 2, "-" }, { 11, "-" }, { 12, "-" },
};
static const BoardDef kCh8Sl13Def = { kCh8SL13Discs, 19, 42, -1, kCh8SLSig, 3 };
// Main Scenario 013 Chapter 8 "Trust": Gateway of the Great Will (live 2026-12-30, after the
// post-Garland pocket's region gate, the Ryukahn Gateway board and the kaname_01 quickmove
// line crossed by breaking the boulder from the south at (299.6,341)). Field panel
// "Gateway of the Great Will. KP Chance: Win within 90 seconds. Rules: Enabled. Skills:
// Enabled.". 18 discs, entry 40 at (-18,4), Stigma 4 at (-2,-12). Fallacious Tree Lv 9
// (Dream's End) on 13; Transient Gunner Lv 14 (Empyreal Paradox) on 20; Capricious Reaper
// Lv 14 (World of Darkness) on 22; Imaginary Brawler Lv 14 (Empyreal Paradox) on 42; Tran-
// sient Witch Lv 24 (World of Darkness) on 44; chest 45 (500 gil); Emblem on 34 (gimick_02,
// named live from the pak); Squall assist on 33. The disc set differs from Chapter 6's
// Gateway of the Great Will (17 discs, no 33) and from it in piece placement too, and the
// signature pins it: before it Chapter 6's table spoke Delusory Dragoon Lv 11 etc. on it.
static const BoardDisc kCh8GW13Discs[18] = {
    { 4, nullptr, -2, -12, kPieceStigma },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPiece13C8GWTree9Dreams },
    { 14, nullptr, -2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPiece13C8GWGunner14Empyreal },
    { 22, nullptr, -10, -4, kPiece13C8GWReaper14Wod },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPiece13C8RyuSquall },
    { 34, nullptr, -2, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPiece13C8GWBrawler14Empyreal },
    { 44, nullptr, -2, 4, kPiece13C8GWWitch24Wod },
    { 45, nullptr, 2, 4, kPieceChest },
    { 50, nullptr, -18, 8, kPieceNone },
    { 51, nullptr, -14, 8, kPieceNone },
};
static const BoardPieceSig kCh8GW13Sig[] = {
    { 13, "enemy03" }, { 20, "enemy00" }, { 22, "enemy02" }, { 33, "asist" },
    { 34, "gimick_02" }, { 42, "enemy01" }, { 44, "enemy05" }, { 45, "tbox01" },
};
static const BoardDef kCh8GW13Def = { kCh8GW13Discs, 18, 40, 4, kCh8GW13Sig, 8 };
// Main Scenario 013 Chapter 8 "Trust": Inherited Memories (live 2026-12-30, the last board of
// Chapter 8: field panel "Inherited Memories. KP Chance: Win within 90 seconds. Rules:
// Enabled. Skills: Enabled."; the Stigma of Chaos on 0 opens the Kuja scene and fight).
// 20 discs, entry 43 at (-6,4), Stigma 0 at (-18,-12). Its disc set and geometry are the same
// as the Epilogue's Inherited Memories (kEpi13InhDef) and the 012 board of the same name, so
// this def sits BEFORE them and its piece-model signature separates the three (Chapter 8's
// has enemies on 4, 12, 21, 23 and 32; the Epilogue's has a party battle on 1, a summoner on
// 13 and a wraith on 35). Counterfeit Wraith Lv 18 (Empyreal Paradox) on 4; Capricious Reaper
// Lv 14 (Empyreal Paradox) on 12; Fallacious Tree Lv 18 (Empyreal Paradox) on 21; Delusory
// Knight Lv 14 (Crystal World) on 23; Fleeting Flash Lv 18 (Crystal World) on 32; Emblems on
// 22 (gimick_04) and 33 (gimick_02), named live; Kain assist on 44. The Stigma is the boss:
// Kuja Lv 22, Crystal World, HP 2882, CP 355, Bravery 374, Attack 42, Defense 39, Luck 21,
// Flamescepter 1 of 4.
static const BoardDisc kCh8IM13Discs[20] = {
    { 0, nullptr, -18, -12, kPieceStigma },
    { 1, nullptr, -14, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPiece13C8IMWraith18Empyreal },
    { 12, nullptr, -10, -8, kPiece13C8IMReaper14Empyreal },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 21, nullptr, -14, -4, kPiece13C8IMTree18Empyreal },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPiece13C8IMKnight14Crystal },
    { 25, nullptr, 2, -4, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPiece13C8IMFlash18Crystal },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceKain },
    { 55, nullptr, 2, 8, kPieceNone },
};
static const BoardPieceSig kCh8IM13Sig[] = {
    { 4, "enemy04" }, { 12, "enemy05" }, { 21, "enemy09" }, { 22, "gimick_04" },
    { 23, "enemy10" }, { 32, "enemy06" }, { 33, "gimick_02" },
};
static const BoardDef kCh8IM13Def = { kCh8IM13Discs, 20, 43, 0, kCh8IM13Sig, 7 };
// Main Scenario 013 Chapter 9 "A Treasure Hunt" first board (live 2026-12-30, from the chapter
// opening): 17 discs, entry 4 at (-2,-12), Stigma 10 at (-18,-8). Ephemeral Summoner Lv 13
// (Kefka's Tower) on 11; Fleeting Flash Lv 7 (Orphan's Cradle) on 13; Fallacious Wanderer Lv 7
// (Kefka's Tower) on 15; Emblems on 12 (gimick_01) and 23 (gimick_02), named live; the Stigma
// on 10 plays the Chaos-side scene (Kefka, Sephiroth and Exdeath; Bartz hides) and drops Bartz
// on the Chaos Shrine field. No known table matched it before: arrival read "disc 3, empty"
// and the piece prompts were silent. The banner "KP Win within 90 seconds" is from the live
// board screenshot (the top-left panel shows KP count plus that line).
static const BoardDisc kCh9First13Discs[17] = {
    { 3, nullptr, -6, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPieceStigma },
    { 11, nullptr, -14, -8, kPiece13C9B1Summoner13Kefka },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPiece13C9B1Flash7Orphan },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPiece13C9B1Wanderer7Kefka },
    { 16, nullptr, 6, -8, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 45, nullptr, 2, 4, kPieceNone },
};
static const BoardPieceSig kCh9First13Sig[] = {
    { 11, "enemy02" }, { 12, "gimick_01" }, { 13, "enemy01" }, { 15, "enemy00" },
    { 23, "gimick_02" },
};
static const BoardDef kCh9First13Def = { kCh9First13Discs, 17, 4, 10, kCh9First13Sig, 5 };
// Main Scenario 013 Chapter 9 "A Treasure Hunt": Confinement and Flight (live 2026-12-30, the
// field gateway panel read "Confinement and Flight. KP Chance: BRV Break within 60 sec. Rules:
// Enabled. Skills: Enabled."). 16 discs, entry 30 at (-18,0), Stigma 35 at (2,0). The Epilogue's
// Confinement and Flight (kEpi13ConfDef) has 17 discs (it also carries 14), so this one is a
// distinct board by disc set and is listed before it. Imaginary Champion Lv 13 (Crystal Tower)
// on 12 (piece pt1, two rounds: round two Fallacious Tree Lv 13, Dream's End); Imaginary
// Brawler Lv 7 (Kefka's Tower) on 32; Fallacious Tree Lv 7 (Dream's End) on 34; Delusory Knight
// Lv 13 (Orphan's Cradle; HP 53, CP 344, Bravery 801, Attack 22, Defense 17, Luck 16, Cracked
// Shield 1 of 3; the status line switches between "Foe Dark Knight form" and "Foe Paladin
// form", and one attempt was lost before a win) on 52; chests 13 and 24 (500 gil each) and 62
// (ahead of the Stigma, not opened in the walk — scoped negative); Emblems on 22 (gimick_01)
// and 42 (gimick_02), named live. The Stigma on 35 plays Exdeath's scene ("Mwa-hahahaha! It
// seems the worm has finally slunk in." .. "One mouse tricked by a piece of acting not even
// worthy of an entracte...") and drops Bartz back on the field ("Yes! My crystal! I didn't
// think I could get it so fast." / "I'd better get a move on. Can't wait to show this off to
// Zidane!").
static const BoardDisc kCh9Conf13Discs[16] = {
    { 2, nullptr, -10, -12, kPieceNone },
    { 12, nullptr, -10, -8, kPiece13C9ConfChampion13Crystal },
    { 13, nullptr, -6, -8, kPieceChest },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceChest },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPiece13C9ConfBrawler7Kefka },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPiece13C9ConfTree7Dreams },
    { 35, nullptr, 2, 0, kPieceStigma },
    { 41, nullptr, -14, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 52, nullptr, -10, 8, kPiece13C9ConfKnight13Orphan },
    { 62, nullptr, -10, 12, kPieceChest },
};
static const BoardPieceSig kCh9Conf13Sig[] = {
    { 12, "pt1" }, { 13, "tbox02" }, { 22, "gimick_01" }, { 32, "enemy00" },
    { 34, "enemy01" }, { 42, "gimick_02" }, { 52, "enemy02" },
};
static const BoardDef kCh9Conf13Def = { kCh9Conf13Discs, 16, 30, 35, kCh9Conf13Sig, 7 };
// Main Scenario 013 Chapter 9 "A Treasure Hunt": Gateway of Sullen Eyes (live 2026-12-30, the
// field panel read "Gateway of Sullen Eyes. KP Chance: Win within 90 seconds. Rules: Enabled.
// Skills: Enabled."). 21 discs, entry 20 at (-18,-4), Stigma 1 at (-14,-12). Fallacious Tree
// Lv 7 (Planet's Core) on 13; Phantasmal Girl Lv 13 (Crystal Tower) on 25; Delusory Warlock Lv
// 7 (Pandaemonium) on 31; Imaginary Soldier Lv 13 (Pandaemonium) on 33 (piece pt1, two rounds:
// round two Imitation Liegeman Lv 13, Crystal Tower — lost in the walk, scoped negative);
// Emblems on 12 (gimick_01), 23 (gimick_03), 24 (gimick_04) and 32 (gimick_02), named live;
// chest 43 (behind the un-won disc 33, not opened — scoped negative); the Stigma on 1 finishes
// the level. This board was walked before the table existed, so its prompts were generic then;
// the table is live-verified from the board's records, not from replayed spoken prompts.
static const BoardDisc kCh9Sl13Discs[21] = {
    { 1, nullptr, -14, -12, kPieceStigma },
    { 3, nullptr, -6, -12, kPieceNone },
    { 6, nullptr, 6, -12, kPieceNone },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPiece13C9SlTree7Planet },
    { 15, nullptr, 2, -8, kPieceNone },
    { 16, nullptr, 6, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPiece13C9SlGirl13Crystal },
    { 31, nullptr, -14, 0, kPiece13C9SlWarlock7Pand },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPiece13C9SlSoldier13Pand },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceNone },
    { 43, nullptr, -6, 4, kPieceChest },
    { 46, nullptr, 6, 4, kPieceNone },
};
static const BoardPieceSig kCh9Sl13Sig[] = {
    { 1, "step" }, { 12, "gimick_01" }, { 13, "enemy03" }, { 23, "gimick_03" },
    { 24, "gimick_04" }, { 25, "enemy04" }, { 31, "enemy01" }, { 32, "gimick_02" },
    { 33, "enemy02" }, { 43, "tbox01" },
};
static const BoardDef kCh9Sl13Def = { kCh9Sl13Discs, 21, 20, 1, kCh9Sl13Sig, 10 };
// Main Scenario 013 Chapter 9 "A Treasure Hunt": Inherited Memories (live 2026-12-30, field
// panel "Inherited Memories. KP Chance: Win within 90 seconds. Rules: Enabled. Skills: Enabled.";
// the finish piece on 0 is the "???" party's boss, engaged as an unnamed finish). 20 discs,
// entry 43 at (-6,4), finish piece 0 (type 4, "step") at (-18,-12) — the same disc set and
// geometry as Chapter 8's Inherited Memories (kCh8IM13Def) and the Epilogue's (kEpi13InhDef),
// so this def sits before both and its signature separates the three: Chapter 9's has a party
// battle (pt1) on 1, enemies on 12, 21 and 32, and an item on 13, where Chapter 8's has its
// enemies on 4, 12, 21, 23 and 32. Capricious Reaper Lv 12 (Lunar Subterrane) on 1 (piece pt1;
// round two Fallacious Tree Lv 17, Sky Fortress Bahamut); Capricious Thief Lv 12 (Pandaemonium
// - Top Floor) on 12; Fallacious Wanderer Lv 17 (Pandaemonium - Top Floor) on 21; Imitation
// Liegeman Lv 17 (Sky Fortress Bahamut) on 32; item on 13 (picked up on stepping; its text was
// not spoken by the generic walk — scoped negative); Emblems on 22 (gimick_04) and 23
// (gimick_03), named live; Kain assist on 44.
static const BoardDisc kCh9IM13Discs[20] = {
    { 0, nullptr, -18, -12, kPieceUnknown },
    { 1, nullptr, -14, -12, kPiece13C9IMReaper12Lunar },
    { 2, nullptr, -10, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceNone },
    { 12, nullptr, -10, -8, kPiece13C9IMThief12PandTop },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 21, nullptr, -14, -4, kPiece13C9IMWanderer17PandTop },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPiece13C9IMLiegeman17Bahamut },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 36, nullptr, 6, 0, kPieceNone },
    { 43, nullptr, -6, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceKain },
    { 55, nullptr, 2, 8, kPieceNone },
};
static const BoardPieceSig kCh9IM13Sig[] = {
    { 1, "pt1" }, { 12, "enemy05" }, { 13, "Item01" }, { 21, "enemy09" },
    { 22, "gimick_04" }, { 23, "gimick_03" }, { 32, "enemy06" },
};
static const BoardDef kCh9IM13Def = { kCh9IM13Discs, 20, 43, 0, kCh9IM13Sig, 7 };
// Main Scenario 013 Chapter 9 "A Treasure Hunt": Gateway of the Great Will (live 2026-12-31
// on the completed save, reached through the Teleport Stone's Shinryu's Isle destination with
// the chapter's Great-Will gate key restored on spot 84 after the story step did not fire;
// field panel "Gateway of the Great Will"). 16 discs, entry 40 at (-18,4), Stigma 4 at
// (-2,-12). Distinct from Chapter 8's 18-disc Gateway of the Great Will (kCh8GW13Def, which
// also carries 33 and 45) and from Chapter 6's (17 discs): this board has no 33, 45 or 52.
// Fallacious Tree Lv 17 (The Rift) on 22; Capricious Thief Lv 12 (Orphan's Cradle) on 42;
// Phantasmal Girl Lv 12 (Pandaemonium - Top Floor) on 44, a three-round piece whose rounds two
// and three are Imitation Liegeman Lv 17 (Orphan's Cradle) and Fallacious Wanderer Lv 17
// (Pandaemonium - Top Floor); Emblem on 32 (gimick_01, named live); Stigma on 4 plays the
// Zidane/Squall scene ("Bartz! Where've you been?" ... "Level finished.") and returns to the
// field.
static const BoardDisc kCh9GW13Discs[16] = {
    { 4, nullptr, -2, -12, kPieceStigma },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPiece13C9GWTree17Rift },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPiece13C9GWThief12Orphan },
    { 44, nullptr, -2, 4, kPiece13C9GWGirl12PandTop },
    { 50, nullptr, -18, 8, kPieceNone },
    { 51, nullptr, -14, 8, kPieceNone },
};
static const BoardPieceSig kCh9GW13Sig[] = {
    { 4, "step" }, { 22, "enemy02" }, { 32, "gimick_01" }, { 42, "enemy01" },
    { 44, "enemy05" },
};
static const BoardDef kCh9GW13Def = { kCh9GW13Discs, 16, 40, 4, kCh9GW13Sig, 5 };
// Main Scenario 013 Chapter 9 "A Treasure Hunt": Ryukahn Gateway (live 2026-12-31, walked from
// spot 84's mainland on foot through field gate key 75 at (280.7,327.6) after the
// post-Great-Will crossing; field panel "Ryukahn Gateway. KP Chance: Win within 90 seconds.
// Rules: Enabled. Skills: Enabled."). 18 discs, entry 42 at (-10,4), Stigma on 2 at
// (-10,-12). Distinct from Chapter 8's 21-disc Ryukahn (which also carries 11, 30 and 50)
// and Chapter 3's 22-disc one: this board has no 11, 20, 30 or 50. Disc 15 is a three-round
// piece: Phantasmal Girl Lv 12 (The Rift), then Imaginary Champion Lv 17 (Sky Fortress
// Bahamut), then Counterfeit Wraith Lv 17 (Crystal World); Fallacious Tree Lv 17 (Sky
// Fortress Bahamut) on 31; Delusory Warlock Lv 12 (Ultimecia's Castle) on 35; Emblems on 14
// (gimick_03), 23 (gimick_04), 32 (gimick_01) and 34 (gimick_02); Squall assist on 36; chest
// on 16 (not opened); Stigma on 2 plays the entry line "I gotta get stronger to save Zidane.
// You'll help, right, Squall?" ... "Level finished." and returns to the field.
static const BoardDisc kCh9Ryu13Discs[18] = {
    { 2, nullptr, -10, -12, kPieceStigma },
    { 10, nullptr, -18, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPiece13C9RyuGirl12Rift },
    { 16, nullptr, 6, -8, kPieceChest },
    { 21, nullptr, -14, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 31, nullptr, -14, 0, kPiece13C9RyuTree17Bahamut },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPiece13C9RyuWarlock12Uc },
    { 36, nullptr, 6, 0, kPiece13C8RyuSquall },
    { 40, nullptr, -18, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
};
static const BoardPieceSig kCh9Ryu13Sig[] = {
    { 2, "step" }, { 14, "gimick_03" }, { 15, "enemy01" }, { 16, "tbox01" },
    { 23, "gimick_04" }, { 31, "enemy10" }, { 32, "gimick_01" }, { 34, "gimick_02" },
    { 35, "enemy11" }, { 36, "asist2" },
};
static const BoardDef kCh9Ryu13Def = { kCh9Ryu13Discs, 18, 42, 2, kCh9Ryu13Sig, 10 };
// Main Scenario 013 Chapter 9 "A Treasure Hunt": Gateway of Artificial Life (live
// 2026-12-31, the chapter's Exdeath finale, walked from map 147 spot 86 after the warp back
// from Shinryu's Isle; field panel "Gateway of Artificial Life."). 20 discs, entry 30 at
// (-18,0), finish piece on 36 at (6,0). The same 20-disc layout as Scenario 012's Gateway of
// Artificial Life (kArtLifeDef: a piece on 12, a party on 35, Kain on 44) and the Epilogue's
// (kEpi13ArtDef: pieces on 34 and 53): this board has disc 12 empty, Imaginary Champion Lv 16
// (The Rift) on 32, Delusory Warlock Lv 16 (Orphan's Cradle) on 35, False Stalwart Lv 28
// (Crystal World) on 15, the two-round party piece on 43 (Delusory Warlock Lv 22 Orphan's
// Cradle, then False Stalwart Lv 22 Pandaemonium - Top Floor), the Squall assist on 44, chests
// on 5 (tbox03) and 53 (tbox01, Potion), Emblems on 33 (gimick_04) and 34 (gimick_01), and
// Exdeath Lv 25 (The Rift) as the ??? finish piece on 36. Its victory plays the chapter ending
// ("The crystal shined on the heart that loves companionship and freedom." ... "ever
// wandering, much like the heart of a true explorer...") and the ending scene.
static const BoardDisc kCh9Art13Discs[20] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceChest },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPiece13C9ArtStalwart28Crystal },
    { 22, nullptr, -10, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPiece13C9ArtChampion16Rift },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPiece13C9ArtWarlock16Orphan },
    { 36, nullptr, 6, 0, kPiece13C9ArtExdeath25Rift },
    { 43, nullptr, -6, 4, kPiece13C9ArtWarlock22Orphan },
    { 44, nullptr, -2, 4, kPiece13C8RyuSquall },
    { 52, nullptr, -10, 8, kPieceNone },
    { 53, nullptr, -6, 8, kPieceChest },
    { 61, nullptr, -14, 12, kPieceNone },
};
static const BoardPieceSig kCh9Art13Sig[] = {
    { 12, "-" }, { 15, "enemy07" }, { 32, "enemy01" }, { 34, "gimick_01" },
    { 44, "asist" }, { 53, "tbox01" },
};
static const BoardDef kCh9Art13Def = { kCh9Art13Discs, 20, 30, 36, kCh9Art13Sig, 6 };
// Main Scenario 013 Chapter 10 "Champions of Her Will" chapter-opening board (live 2026-12-30):
// the same 18-disc layout as Scenario 013's Prologue Forsaken Kingdom (kForsaken13Def), told
// apart by the signature (enemies on 11/24/31/43 and chests on 1/52, where the Prologue has
// False Hero on 23 and Fleeting Flash on 24). Entry 20 at (-18,-4), Stigma 25 at (2,-4)
// (Garland Lv 17, Order's Sanctuary; after the field captions). Disc 24 is False Stalwart
// Lv 7 (Order's Sanctuary), NOT the Prologue's Fleeting Flash Lv 8 the old match named.
// False Stalwart Lv 13 on 11; False Hero Lv 7 on 31; Delusory Warlock Lv 7 on 43; Emblem on
// 21 (gimick_02); chests 1 (tbox03) and 52 (tbox01), 500 gil each. Banner KP Win within 90 s.
static const BoardDisc kCh10First13Discs[18] = {
    { 1, nullptr, -14, -12, kPieceChest },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPiece13Ch10B1Stalwart13Ocs },
    { 13, nullptr, -6, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPiece13Ch10B1Stalwart7Ocs },
    { 25, nullptr, 2, -4, kPieceStigma },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPiece13Ch10B1Hero7Ocs },
    { 33, nullptr, -6, 0, kPieceNone },
    { 40, nullptr, -18, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPiece13Ch10B1Warlock7Ocs },
    { 52, nullptr, -10, 8, kPieceChest },
    { 53, nullptr, -6, 8, kPieceNone },
    { 54, nullptr, -2, 8, kPieceNone },
};
static const BoardPieceSig kCh10First13Sig[] = {
    { 1, "tbox03" }, { 11, "enemy00" }, { 21, "gimick_02" },
    { 24, "enemy03" }, { 31, "enemy01" }, { 43, "enemy04" },
    { 52, "tbox01" },
};
static const BoardDef kCh10First13Def = { kCh10First13Discs, 18, 20, 25, kCh10First13Sig, 7 };
// Main Scenario 013 Chapter 10 "Champions of Her Will": Gateway of the Damned (live 2026-12-30,
// field panel "Gateway of the Damned. KP Chance: BRV Break within 60 sec."). 19 discs, entry 4
// at (-2,-12), Stigma 1 at (-14,-12) -> Sephiroth Lv 17, Planet's Core. Capricious Reaper Lv 13
// (Pandaemonium - Top Floor) on 13; Transient Witch Lv 7 (Old Chaos Shrine) on 20; False
// Stalwart Lv 7 (Pandaemonium - Top Floor) on 11; Transient Lion Lv 13 (Old Chaos Shrine, HP 1
// in the live Opponent Info) on 44; Emblems on 14 (gimick_02) and 33 (gimick_01); chest 45
// (tbox01) already spent before the walk reached it (no pick-up text; scoped negative). The
// def sits before the older board that matched this set and named disc 15 Delusory Knight.
static const BoardDisc kCh10G2Discs[18] = {
    { 1, nullptr, -14, -12, kPieceStigma },
    { 4, nullptr, -2, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPieceNone },
    { 11, nullptr, -14, -8, kPiece13Ch10G2Stalwart7PandTop },
    { 13, nullptr, -6, -8, kPiece13Ch10G2Reaper13PandTop },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPieceNone },
    { 16, nullptr, 6, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPiece13Ch10G2Witch7Ocs },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPiece13Ch10G2Lion13Ocs },
    { 45, nullptr, 2, 4, kPieceChest },
};
static const BoardPieceSig kCh10G2Sig[] = {
    { 11, "enemy03" }, { 13, "enemy01" }, { 14, "gimick_02" },
    { 20, "enemy02" }, { 33, "gimick_01" }, { 44, "enemy04" },
    { 45, "tbox01" },
};
static const BoardDef kCh10G2Def = { kCh10G2Discs, 18, 4, 1, kCh10G2Sig, 7 };
// Main Scenario 013 Chapter 10 "Champions of Her Will": Southern Lufenia Gateway (live 2026-12-30,
// field panel "Southern Lufenia Gateway. KP Chance: Win within 90 seconds."). 19 discs, entry 42
// at (-10,8), finish 30 at (-18,0) (type 4 step, live prompt "??? - Engage this piece to find
// its true form") -> Ultimecia Lv 19, Ultimecia's Castle. Ephemeral Phantom Lv 7 (Ultimecia's
// Castle) on 10; Transient Witch Lv 7 (Dream's End) on 13; Delusory Dragoon Lv 13 (Dream's
// End) on 20; Imaginary Brawler Lv 13 (Old Chaos Shrine) on 35; Emblems on 0 (gimick_02) and
// 24 (gimick_04); chest 36 (tbox01), 500 gil.
static const BoardDisc kCh10SlDiscs[19] = {
    { 0, nullptr, -18, -12, kPieceNone },
    { 1, nullptr, -14, -12, kPieceNone },
    { 2, nullptr, -10, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPiece13Ch10SlPhantom7Ulti },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPiece13Ch10SlWitch7Dreams },
    { 15, nullptr, 2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPiece13Ch10SlDragoon13Dreams },
    { 22, nullptr, -10, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPieceUnknown },
    { 32, nullptr, -10, 0, kPieceNone },
    { 33, nullptr, -6, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPiece13Ch10SlBrawler13Ocs },
    { 36, nullptr, 6, 0, kPieceChest },
    { 42, nullptr, -10, 4, kPieceNone },
    { 44, nullptr, -2, 4, kPieceNone },
};
static const BoardPieceSig kCh10SlSig[] = {
    { 0, "gimick_02" }, { 10, "enemy00" }, { 13, "enemy02" },
    { 20, "enemy05" }, { 24, "gimick_04" }, { 35, "enemy04" },
    { 36, "tbox01" },
};
static const BoardDef kCh10SlDef = { kCh10SlDiscs, 19, 42, 30, kCh10SlSig, 7 };
// Main Scenario 013 Chapter 10 "Champions of Her Will": Conquered Trials Gateway (live
// 2026-12-30, field panel "Conquered Trials Gateway. KP Chance: BRV Break within 60 sec.").
// 19 discs, entry 41 at (-14,4), Stigma 0 at (-18,-12): no boss, the Cosmos scene and back to the
// field. Phantasmal Harlequin Lv 12 (Lunar Subterrane) on 10; disc 22 holds BOTH an Emblem
// (gimick_04) and Imitation Despot Lv 20 (Ultimecia's Castle) - the live prompt named the
// Emblem and engaging it began the Despot fight; False Stalwart Lv 12 (Ultimecia's Castle) on
// 30; Delusory Warlock Lv 27 (Lunar Subterrane) on 34; Counterfeit Wraith Lv 20 (Lunar
// Subterrane) on 43; Emblem on 32 (gimick_02); chest 35 (tbox02), 500 gil.
static const BoardDisc kCh10CtDiscs[19] = {
    { 0, nullptr, -18, -12, kPieceStigma },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPiece13Ch10CtHarlequin12Lunar },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPiece13Ch10CtDespot20Ulti },
    { 23, nullptr, -6, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPiece13Ch10CtStalwart12Ulti },
    { 32, nullptr, -10, 0, kPieceNone },
    { 34, nullptr, -2, 0, kPiece13Ch10CtWarlock27Lunar },
    { 35, nullptr, 2, 0, kPieceChest },
    { 40, nullptr, -18, 4, kPieceNone },
    { 41, nullptr, -14, 4, kPieceNone },
    { 42, nullptr, -10, 4, kPieceNone },
    { 43, nullptr, -6, 4, kPiece13Ch10CtWraith20Lunar },
    { 44, nullptr, -2, 4, kPieceNone },
};
static const BoardPieceSig kCh10CtSig[] = {
    { 10, "enemy01" }, { 22, "enemy06" }, { 30, "enemy00" },
    { 32, "gimick_02" }, { 34, "enemy04" }, { 35, "tbox02" },
    { 43, "enemy02" },
};
static const BoardDef kCh10CtDef = { kCh10CtDiscs, 19, 41, 0, kCh10CtSig, 7 };
// Main Scenario 013 Chapter 10 "Champions of Her Will": Conflicting Virtues (live 2026-12-30,
// field panel "Conflicting Virtues. KP Chance: Win within 90 seconds."). 18 discs, entry 1 at
// (-14,-12), finish 5 at (2,-12) (type 4 step -> The Emperor Lv 24, Pandaemonium; the pre-fix
// table left its prompt as the stale On-disc line). Imaginary Champion Lv 20 (Orphan's Cradle)
// on 10; Capricious Reaper Lv 12 (Orphan's Cradle) on 13; False Stalwart Lv 14 (Phantom Train)
// on 15; Phantasmal Girl Lv 20 (Orphan's Cradle) on 31; Imitation Despot Lv 12 (Phantom
// Train) on 41; Potion on 30 ("HP recovered 100%!"); Emblems on 11 (gimick_03) and 22
// (gimick_01); chest 42 (tbox01), 500 gil.
static const BoardDisc kCh10CvDiscs[18] = {
    { 1, nullptr, -14, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceStigma },
    { 10, nullptr, -18, -8, kPiece13Ch10CvChampion20Orphan },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 13, nullptr, -6, -8, kPiece13Ch10CvReaper12Orphan },
    { 14, nullptr, -2, -8, kPieceNone },
    { 15, nullptr, 2, -8, kPiece13Ch10CvStalwart14Train },
    { 21, nullptr, -14, -4, kPieceNone },
    { 22, nullptr, -10, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 25, nullptr, 2, -4, kPieceNone },
    { 30, nullptr, -18, 0, kPiece13GulgPotion },
    { 31, nullptr, -14, 0, kPiece13Ch10CvGirl20Orphan },
    { 33, nullptr, -6, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPiece13Ch10CvDespot12Train },
    { 42, nullptr, -10, 4, kPieceChest },
};
static const BoardPieceSig kCh10CvSig[] = {
    { 10, "enemy00" }, { 11, "gimick_03" }, { 13, "enemy04" },
    { 15, "enemy06" }, { 22, "gimick_01" }, { 31, "enemy02" },
    { 41, "enemy05" }, { 42, "tbox01" },
};
static const BoardDef kCh10CvDef = { kCh10CvDiscs, 18, 1, 5, kCh10CvSig, 8 };
// Main Scenario 013 Chapter 10 "Champions of Her Will": Pervasive Sorrow (live 2026-12-30,
// field panel "Pervasive Sorrow. KP Chance: Win within 90 seconds."; reached by quickmove
// rails 3-5 from the Conflicting Virtues exit). 26 discs, entry 54 at (-2,8), boss 0 at
// (-18,-12) (type 13, "???" prompt) -> Garland Lv 26, Old Chaos Shrine, then the Chapter 10
// ending and clear. False Stalwart Lv 20 (Old Chaos Shrine) on 24; Fallacious Tree Lv 20
// (Phantom Train) on 10; Transient Gunner Lv 20 (Orphan's Cradle) on 41; Counterfeit Wraith
// Lv 20 (Orphan's Cradle) on 47; Emblems on 11 (gimick_04) and 44 (gimick_01); chests 42
// (tbox01) and 57 (tbox02), 500 gil each.
static const BoardDisc kCh10PsDiscs[26] = {
    { 0, nullptr, -18, -12, kPieceUnknown },
    { 2, nullptr, -10, -12, kPieceNone },
    { 3, nullptr, -6, -12, kPieceNone },
    { 4, nullptr, -2, -12, kPieceNone },
    { 5, nullptr, 2, -12, kPieceNone },
    { 10, nullptr, -18, -8, kPiece13Ch10PsTree20Train },
    { 11, nullptr, -14, -8, kPieceNone },
    { 12, nullptr, -10, -8, kPieceNone },
    { 14, nullptr, -2, -8, kPieceNone },
    { 20, nullptr, -18, -4, kPieceNone },
    { 21, nullptr, -14, -4, kPieceNone },
    { 23, nullptr, -6, -4, kPieceNone },
    { 24, nullptr, -2, -4, kPiece13Ch10PsStalwart20Ocs },
    { 25, nullptr, 2, -4, kPieceNone },
    { 26, nullptr, 6, -4, kPieceNone },
    { 27, nullptr, 10, -4, kPieceNone },
    { 31, nullptr, -14, 0, kPieceNone },
    { 35, nullptr, 2, 0, kPieceNone },
    { 37, nullptr, 10, 0, kPieceNone },
    { 41, nullptr, -14, 4, kPiece13Ch10PsGunner20Orphan },
    { 42, nullptr, -10, 4, kPieceChest },
    { 44, nullptr, -2, 4, kPieceNone },
    { 45, nullptr, 2, 4, kPieceNone },
    { 47, nullptr, 10, 4, kPiece13Ch10PsWraith20Orphan },
    { 54, nullptr, -2, 8, kPieceNone },
    { 57, nullptr, 10, 8, kPieceChest },
};
static const BoardPieceSig kCh10PsSig[] = {
    { 10, "enemy01" }, { 11, "gimick_04" }, { 24, "enemy00" },
    { 41, "enemy03" }, { 42, "tbox01" }, { 44, "gimick_01" },
    { 47, "enemy02" }, { 57, "tbox02" },
};
static const BoardDef kCh10PsDef = { kCh10PsDiscs, 26, 54, 0, kCh10PsSig, 8 };
static const BoardDef* const kKnownBoards[114] = {
    // Scenario 000's own Gateway of Artificial Life table sits first, ahead of 013's
    // kCh9Art13Def/kEpi13ArtDef and 012's kArtLifeDef that share its disc layout.
    &kS000ArtDef,
    &kCh10First13Def, &kCh10G2Def, &kCh10SlDef, &kCh10CtDef, &kCh10CvDef, &kCh10PsDef, &kCh9First13Def, &kCh9Conf13Def, &kCh9Sl13Def, &kCh9IM13Def, &kCh9GW13Def, &kCh9Ryu13Def, &kCh9Art13Def, &kCh8GW13Def, &kCh8IM13Def, &kEpi13ForDef, &kEpi13ArtDef, &kEpi13InhDef, &kEpi13ConfDef, &kEpi13InfDef, &kEpi13PsDef, &kEpi13SsDef, &kEpi13Ed1Def, &kEpi13Ed2Def, &kEpi13Ed3Def, &kCh8First13Def, &kCh8GT13Def, &kCh8Sl13Def, &kCh8Ryu13Def, &kCh7First13Def, &kCh7North13Def,
    &kCh7East13Def, &kCh7Flow13Def, &kCh7Ft13Def, &kCh7Nl13Def, &kCh7Sl13Def,
    &kCh6First13Def, &kCh6Lake13Def,
    &kCh6GW13Def, &kCh6Wails13Def,
    &kCh6Hidden13Def, &kCh6Enc13Def, &kCh5First13Def, &kCh5Shore13Def,
    &kCh5Sage13Def, &kCh5Lake13Def, &kCh5Hidden13Def, &kCh5Enc13Def, &kCh5Cres13Def,
    &kCh5Gulg13Def,
    &kCh2FirstDef, &kCh4First13Def, &kCh4Shore13Def,
    &kCh4EndIso13Def, &kCh4Fools13Def, &kCh4Sunken13Def, &kCh4Gulg13Def,
    &kCh3Frozen13Def, &kCh3Solitude13Def, &kS000DepDef, &kS000GgeDef, &kS000BtcDef, &kS000EtDef, &kS000FcDef, &kS000MelDef, &kPrologueDef, &kLakeDef, &kSagesDef,
    &kFoolsDef, &kEncountersDef, &kGulgDef, &kSnow7Def, &kSnowDef, &kSeasonlessDef, &kCh3FirstDef, &kDecayDef, &kWestMelmondDef, &kNorthMelmondDef, &kBlueShrineDef, &kSouthShrineDef, &kNorthSanctuaryDef, &kForsakenDef, &kSunkenDef, &kLegendaryDef, &kTrueIntentDef, &kRyukahnDef, &kSolitudeDef, &kConflictingDef, &kArtLifeDef, &kInheritedDef, &kFor1Def, &kFor2Def, &kFor3Def, &kMeltingDef, &kFrozenDef, &kRyukahn7Def, &kRecTragedyDef, &kLostInnocenceDef, &kForsaken13Def, &kCh1FirstDef, &kGgeDef, &kBtcDef, &kDrgDef, &kGulg13Def, &kCh2NmDef, &kCh2GdDef, &kCh2OmenDef, &kCh2SlDef, &kCh3First13Def, &kCh3Melting13Def, &kCh3Ryukahn13Def, &kCh3TrueIntent13Def, &kCh3Crescent13Def };
// Generic fallback for an unrecognised board: position from the live disc data,
// no table, no pieces.
static const BoardDef kGenericDef = { nullptr, 0, -1, -1 };

static bool DiscExists(int grid);
static bool PieceAbsentOn(int grid);
// A late disc counts only once its record is on.
static bool DiscHere(const BoardDisc& d) { return !d.late || DiscExists(d.grid); }
static const BoardDisc* DiscForGrid(const BoardDef* def, int grid)
{
    if (!def) return nullptr;
    for (int i = 0; i < def->nDiscs; i++) if (def->discs[i].grid == grid && DiscHere(def->discs[i])) return &def->discs[i];
    return nullptr;
}
static const BoardDisc* DiscAt(const BoardDef* def, int x, int z)
{
    if (!def) return nullptr;
    for (int i = 0; i < def->nDiscs; i++) if (def->discs[i].x == x && def->discs[i].z == z && DiscHere(def->discs[i])) return &def->discs[i];
    return nullptr;
}
static int GridForRecord(uint32_t rec)
{
    if (rec < BOARD_RECORDS || rec >= BOARD_RECORDS + 70u * 8u) return -1;
    uint32_t off = rec - BOARD_RECORDS;
    return (off % 8u) ? -1 : (int) (off / 8u);
}
static int BoardCtrlState(void)
{
    if (!g_host) return -1;
    uint32_t ctrl = u32(FIELD_CTRL_HOLDER);
    if (ctrl < 0x08800000u || ctrl >= 0x0A000000u) return -1;
    return (int) u32(ctrl + CTRL_STATE_OFF);
}
static bool DiscExists(int grid)
{
    return grid >= 0 && grid < 70 && u32(BOARD_RECORDS + 8u * (uint32_t) grid) == 1u;
}
static bool DiscCoords(int grid, int* x, int* z)
{
    if (grid < 0 || grid >= 70) return false;
    uint32_t obj = BOARD_OBJECTS + 0x40u * (uint32_t) grid;
    float fx = f32at(obj), fz = f32at(obj + 8);
    if (!(fx == fx && fz == fz)) return false;
    if (fx < -400.0f || fx > 400.0f || fz < -400.0f || fz > 400.0f) return false;
    *x = (int) (fx < 0 ? fx - 0.5f : fx + 0.5f);
    *z = (int) (fz < 0 ? fz - 0.5f : fz + 0.5f);
    return true;
}
// Identify the loaded board by its disc-table fingerprint: the set of existing
// grids must equal a known board's disc set exactly, and the entry disc's live
// coordinates must match the table -- and the Stigma disc's too, on boards that
// have one (a same-shaped later board with different geometry must not inherit
// this board's piece names).
static const BoardDef* IdentifyBoard(void)
{
    for (const BoardDef* def : kKnownBoards) {
        bool ok = true;
        for (int i = 0; i < def->nDiscs && ok; i++) if (!def->discs[i].late && !DiscExists(def->discs[i].grid)) ok = false;
        if (!ok) continue;
        // No disc outside the definition's set may exist either. The scan covers
        // the characterised 0..59 range; a definition's own discs past 59 were
        // checked just above. Records past 59 were only ever measured as the
        // loaded board's own discs (sessions 25/35), never as another board's,
        // so an unlisted record there cannot smuggle a wrong table in.
        for (int g = 0; g < 60 && ok; g++)
            if (DiscExists(g) && !DiscForGrid(def, g)) ok = false;
        if (!ok) continue;
        int x, z;
        const BoardDisc* e = DiscForGrid(def, def->entryGrid);
        if (!e) continue;
        if (!DiscCoords(e->grid, &x, &z) || x != e->x || z != e->z) continue;
        // A board whose Stigma is not on it yet (Sage's Path at entry) carries
        // stigmaGrid -1: no Stigma coordinate check applies to it.
        if (def->stigmaGrid >= 0) {
            const BoardDisc* s = DiscForGrid(def, def->stigmaGrid);
            if (!s) continue;
            if (!DiscCoords(s->grid, &x, &z) || x != s->x || z != s->z) continue;
        }
        if (def->sig && def->nSig) {
            bool sigOk = true;
            for (int i = 0; i < def->nSig && sigOk; i++) {
                const char* m = def->sig[i].model;
                bool one = (m && m[0] == '-' && m[1] == 0)
                               ? PieceAbsentOn(def->sig[i].grid)
                               : PieceModelAt(def->sig[i].grid, m);
                if (!one) sigOk = false;
            }
            if (!sigOk) continue;
        }
        return def;
    }
    return nullptr;
}
// True only when the board cells agree with each other. A known board is named
// by its fingerprint; an unknown one falls back to the generic definition, and
// only when the current grid is a real disc.
static bool BoardCells(int* gridOut, const BoardDef** defOut)
{
    uint32_t g = u32(BOARD_GRID_ID);
    if (g >= 70u) return false;
    if (u32(BOARD_MGR_CUR) != BOARD_RECORDS + 8u * g) return false;
    const BoardDef* def = IdentifyBoard();
    if (def) {
        if (!DiscForGrid(def, (int) g) && !DiscExists((int) g)) return false;
    } else {
        if (!DiscExists((int) g)) return false;
        def = &kGenericDef;
    }
    *gridOut = (int) g;
    *defOut = def;
    return true;
}

// The KP gauge through its holder chain; false when the chain or the value is
// not sane (a fresh boot's uninitialised table, or transition garbage).
static bool BoardKP(int* out)
{
    uint32_t base = u32(KP_HOLDER);
    if (base < 0x09000000u || base >= 0x0A000000u) return false;
    uint32_t twin = u32(KP_HOLDER2);
    if (twin != 0 && twin != base) return false;
    uint32_t v = u32(base + KP_OFF);
    if (v > 9999u) return false;
    *out = (int) v;
    return true;
}
static bool BoardGil(int* out)
{
    uint32_t a = u32(GIL_A), b = u32(GIL_B);
    if (a != b || a > 99999999u) return false;
    *out = (int) a;
    return true;
}

static void Appendf(char* buf, size_t n, size_t* off, const char* fmt, ...)
{
    if (*off >= n) return;
    va_list ap; va_start(ap, fmt);
    int w = vsnprintf(buf + *off, n - *off, fmt, ap);
    va_end(ap);
    if (w > 0) *off += (size_t) w;
}

// Session 9's arrival announceable: current disc identity + what each linked disc
// holds. E.g. "On C. Left: B, the entry disc. Right: chest on D. Up: nothing.
// Down: nothing." Hop sounds are the game's own cue and are NOT spoken.
// A disc's spoken name: the table name on the prologue board, "disc N" elsewhere.
static void DiscName(const BoardDef* def, int grid, char* buf, size_t n)
{
    const BoardDisc* d = DiscForGrid(def, grid);
    if (d && d->name) { snprintf(buf, n, "%s", d->name); return; }
    snprintf(buf, n, "disc %d", grid);
}

// ---- Board pieces from the game's own data (addendum 85) ----
// The board keeps its pieces in a list of 0x24-byte records right after the 70 disc
// records: u16 +2 is 1 while the piece is on the board and 3 once it is used up (a looted
// chest, measured on the prologue board), u16 +4 is 2 for a live piece, +0x20 points at
// the piece's definition. In a definition, s16 +0x12 is the piece type, s16 +0x18 the
// disc it stands on, s16 +0x3A its description line and s16 +0x3C its name line. The Scan
// panel's builder (0x08B408E0) names a type-9 piece (an assist character) from the board
// pak's table 2 and other types from 6 up from table 5, with the description from table
// 4, and draws nothing when either line is -1; battle pieces (types below 6) take another
// branch that was not read, so they are left unnamed here. The board pak is the one the
// builder uses: the board overlay's UI object (word at 0x08B41CC0) +0xC8 -> a block whose
// first word is the pak's handle; the board pak has 14 tables (the field pak 10).
static const uint32_t BOARD_PIECES = 0x08B82C60u, PIECE_REC = 0x24u, PIECE_SLOTS = 32u;
static const uint32_t BOARD_UI_HOLDER = 0x08B41CC0u, BOARD_UI_TEXT = 0xC8u;
static const int BOARD_PAK_TABLES = 14, PAK_PIECE_DESC = 4, PAK_PIECE_NAME = 5, PAK_ASSIST_NAME = 2;
static const int PIECE_ASSIST = 9, PIECE_FIRST_NAMED = 6, PIECE_FINISH = 7;
// Type 12 is a hidden event trigger (definition named "switch00" on Sage's Path, addendum 135):
// beating the Fleeting Flash on disc 26 leaves one live on that disc, nothing is drawn there,
// and landing on it plays a line from Lightning and uses it up.
static const int PIECE_SWITCH = 12;
static bool Aligned(uint32_t a) { return RamPtr(a) && !(a & 3u); }
static int16_t S16(uint32_t a) { return (int16_t) g_host->read16(g_host->ctx, a); }
static uint32_t BoardPak(void)
{
    uint32_t ui = u32(BOARD_UI_HOLDER);
    if (!Aligned(ui)) return 0;
    uint32_t blk = u32(ui + BOARD_UI_TEXT);
    if (!Aligned(blk)) return 0;
    uint32_t h = u32(blk), p = u32(h);   // PakTable refuses an unaligned handle itself
    if (!Aligned(p) || g_host->read16(g_host->ctx, p + 0x0Au) != BOARD_PAK_TABLES) return 0;
    return h;
}
// The definition of the piece record in slot i standing on `grid`, or 0.
static uint32_t PieceDef(uint32_t i, int grid, uint32_t* rec)
{
    *rec = BOARD_PIECES + PIECE_REC * i;
    uint32_t def = u32(*rec + 0x20u);
    return Aligned(def) && S16(def + 0x18u) == grid ? def : 0;
}
static bool PieceLive(uint32_t rec)
{
    return g_host->read16(g_host->ctx, rec + 2u) == 1u && g_host->read16(g_host->ctx, rec + 4u) == 2u;
}
// False while any piece on a board disc is still in its pre-activation state (record +2 == 1 and
// +4 == 1): Scenario 013's chapters load the board's disc records and piece definitions before
// the opening scene, and every piece reads 1/1 until the scene and tutorial tips end (measured
// 2026-12-27 on Chapter 2's entry, where the Emblem on disc 21 went live only afterwards and
// the reader had already said "disc 21, empty"). Empty slots (no definition, or definition
// without a disc) do not count. The caller bounds the wait.
static bool PiecesSettled(void)
{
    if (!g_host) return true;
    for (uint32_t i = 0; i < PIECE_SLOTS; i++) {
        uint32_t rec = BOARD_PIECES + PIECE_REC * i;
        uint32_t def = u32(rec + 0x20u);
        if (!Aligned(def)) continue;
        int grid = S16(def + 0x18u);
        if (grid < 0 || grid >= 70 || !DiscExists(grid)) continue;
        if (g_host->read16(g_host->ctx, rec + 2u) == 1u && g_host->read16(g_host->ctx, rec + 4u) == 1u) return false;
    }
    return true;
}
// True when a live piece stands on `grid` whose definition's model name (at def+0) is
// `model` (NUL-terminated). The piece definition's first bytes are the model string
// ("enemy01", "asist", "step": measured live and by parse_board); used only to tell two
// boards with the same disc fingerprint apart.
static bool PieceModelAt(int grid, const char* model)
{
    if (!g_host || !model) return false;
    for (uint32_t i = 0; i < PIECE_SLOTS; i++) {
        uint32_t rec, def = PieceDef(i, grid, &rec);
        if (!def) continue;
        // A piece the game marks used up (record +2 == 3) still belongs to the board its
        // definition names: its model record stays in the slot, so a signature that matched
        // before a fight must not drop the board's table afterwards (the 013 Epilogue boards
        // would otherwise fall through to the 012 tables that share their fingerprint).
        bool used = g_host->read16(g_host->ctx, rec + 2u) == 3u;
        if (!used && !PieceLive(rec)) continue;
        size_t k = 0;
        for (; model[k]; k++)
            if (g_host->read8(g_host->ctx, def + (uint32_t) k) != (uint8_t) model[k]) break;
        if (model[k]) continue;
        if (g_host->read8(g_host->ctx, def + (uint32_t) k) != 0) continue;
        return true;
    }
    return false;
}
// True when no piece record stands on `grid`: the grid is empty on this board (used by a
// signature entry whose model is "-", to tell two boards apart by a grid one of them leaves
// empty; Chapter 8's Southern Lufenia leaves 2, 11 and 12 empty where Chapter 7's has pieces).
static bool PieceAbsentOn(int grid)
{
    if (!g_host) return false;
    for (uint32_t i = 0; i < PIECE_SLOTS; i++) {
        uint32_t rec;
        if (PieceDef(i, grid, &rec)) return false;
    }
    return true;
}
// True when the game shows the piece on `grid` used up and nothing live there.
static bool BoardPieceUsed(int grid)
{
    if (!g_host || grid < 0) return false;
    bool used = false;
    for (uint32_t i = 0; i < PIECE_SLOTS; i++) {
        uint32_t rec, def = PieceDef(i, grid, &rec);
        if (!def) continue;
        if (PieceLive(rec)) {
            if (S16(def + 0x12u) == PIECE_SWITCH) continue;   // not drawn: doesn't keep the disc's piece
            return false;
        }
        if (g_host->read16(g_host->ctx, rec + 2u) == 3u) used = true;
    }
    return used;
}
// True when a live piece stands on `grid` that neither the table nor LivePiece can name (a
// battle piece on a board without its table entry): the disc is NOT empty, so the arrival
// and Scan lines must not call it empty. Live 2026-12-31 on Scenario 000's Gateway to
// Departure, before its table existed: the arrival called discs 22 and 25 "empty" while
// living Fleeting Flash and Idle Sky Pirate pieces stood on them.
static bool PieceUnnamedHere(int grid)
{
    if (!g_host || grid < 0) return false;
    for (uint32_t i = 0; i < PIECE_SLOTS; i++) {
        uint32_t rec, def = PieceDef(i, grid, &rec);
        if (!def || !PieceLive(rec)) continue;
        int type = S16(def + 0x12u);
        // Battle pieces (types 1..5) carry no name text in the game's own definition; the
        // gimmick, chest and assist pieces (6 up) always name themselves from the pak.
        if (type < 1 || type >= PIECE_FIRST_NAMED) continue;
        return true;
    }
    return false;
}
// What a disc holds, as spoken: the table's piece on a known board (unless the game shows
// it used up), else a live piece named from the game's own text.
struct DiscPiece { char name[128]; char clause[128]; char desc[160]; char promptDesc[200]; bool prompt; bool finish; };
static void CopyText(char* dst, size_t n, const char* src) { snprintf(dst, n, "%s", src ? src : ""); }
static bool LivePiece(int grid, DiscPiece* p)
{
    uint32_t pak = BoardPak();
    if (!pak) return false;
    for (uint32_t i = 0; i < PIECE_SLOTS; i++) {
        uint32_t rec, def = PieceDef(i, grid, &rec);
        if (!def || !PieceLive(rec)) continue;
        int type = S16(def + 0x12u), nl = S16(def + 0x3Cu), dl = S16(def + 0x3Au);
        if (type < PIECE_FIRST_NAMED || nl < 0 || dl < 0) continue;
        size_t shown;
        if (!MsgLine(PakTable(pak, (uint32_t) (type == PIECE_ASSIST ? PAK_ASSIST_NAME : PAK_PIECE_NAME)), nl, p->name, sizeof p->name, &shown) || !p->name[0])
            continue;
        if (!MsgLine(PakTable(pak, PAK_PIECE_DESC), dl, p->desc, sizeof p->desc, &shown)) p->desc[0] = 0;
        size_t e = strlen(p->desc);
        while (e && (p->desc[e - 1] == '.' || p->desc[e - 1] == ' ')) p->desc[--e] = 0;
        CopyText(p->clause, sizeof p->clause, p->name);
        CopyText(p->promptDesc, sizeof p->promptDesc, p->desc);
        p->prompt = true;
        p->finish = type == PIECE_FINISH;
        return true;
    }
    return false;
}
static bool PieceOnDisc(const BoardDef* def, int grid, DiscPiece* p)
{
    const BoardDisc* d = DiscForGrid(def, grid);
    if (d && d->piece != kPieceNone) {
        if (BoardPieceUsed(grid)) return false;
        const BoardPieceInfo& b = kBoardPieces[d->piece];
        CopyText(p->name, sizeof p->name, b.name);
        CopyText(p->clause, sizeof p->clause, b.clause);
        CopyText(p->desc, sizeof p->desc, b.desc);
        CopyText(p->promptDesc, sizeof p->promptDesc, b.promptDesc ? b.promptDesc : b.desc);
        p->prompt = b.prompt;
        p->finish = def && grid == def->stigmaGrid;
        return true;
    }
    return LivePiece(grid, p);
}

// Neighbour lookup: a known board answers from its table; the generic board
// answers from the live disc objects' coordinates, and so does a known board for
// a disc its table leaves out (Crescent Lake's chest disc 62 below 52, addendum
// 122: the fingerprint only covers discs 0 to 59).
static bool NeighbourDisc(const BoardDef* def, int grid, int dx, int dz, int* outGrid)
{
    bool tabled = def && def->discs;
    int cx, cz;
    const BoardDisc* cur = tabled ? DiscForGrid(def, grid) : nullptr;
    if (cur) {
        cx = cur->x;
        cz = cur->z;
    } else if (!DiscCoords(grid, &cx, &cz)) return false;
    if (tabled) {
        const BoardDisc* nd = DiscAt(def, cx + dx, cz + dz);
        if (nd) { *outGrid = nd->grid; return true; }
    }
    for (int g = 0; g < 70; g++) {
        if (g == grid || !DiscExists(g)) continue;
        if (tabled && DiscForGrid(def, g)) continue;
        int x, z;
        if (DiscCoords(g, &x, &z) && x == cx + dx && z == cz + dz) { *outGrid = g; return true; }
    }
    return false;
}

// The disc she stood on when this board went live. A table's entryGrid only
// fingerprints the board: the prologue lands her on A from the field (addendum 87)
// where session 9 saw B, so the disc spoken as "the entry disc" is the one seen.
// Only a board seen going live counts (addendum 129): attached with a board already
// up (a save state loaded mid-board), the disc she stands on is not where she came
// in, and none is called the entry disc until she enters a board again.
static int g_boardEntry = -1;
static bool g_boardSeenOff = false;   // a frame without a live board since attaching
// Attached in a fight inside a gateway (addendum 133): the board it returns to is not the
// entry, and it still shows the beaten foe's piece record live for 25 frames, so a board
// first seen after a fight, or first seen at all, speaks only once it has been up this long.
static const uint32_t BOARD_SETTLE_FRAMES = 40u;
// How long a fresh board's arrival waits for its piece records to leave the pre-activation
// 1/1 state (the 013 chapters' opening scene). A board that never settles still speaks.
static const uint32_t BOARD_PIECE_WAIT = 900u;
// The battle overlay's code stays loaded after a fight, on the field too, and the board
// states start a few frames before it is replaced (6 frames entering Sage's Path), so only
// the overlay held this long in the board states counts as a fight.
static const uint32_t BOARD_FIGHT_FRAMES = 30u;
static uint32_t g_boardFightFrames = 0;
static bool g_boardFight = false;     // a fight seen in the board states since the board was live
static bool g_boardSettle = false;
static uint32_t g_boardFreshAt = 0;

static void BoardArrival(const BoardDef* def, int grid, char* buf, size_t n)
{
    buf[0] = 0;
    char name[32];
    DiscName(def, grid, name, sizeof name);
    size_t off = 0;
    if (grid == g_boardEntry) Appendf(buf, n, &off, "On %s, the entry disc.", name);
    else Appendf(buf, n, &off, "On %s.", name);
    DiscPiece here;
    if (PieceOnDisc(def, grid, &here))
        Appendf(buf, n, &off, " %s here.", here.name);
    else if (PieceUnnamedHere(grid))
        Appendf(buf, n, &off, " Piece here.");
    static const struct { int dx, dz; const char* label; } kDirs[4] = {
        { -4, 0, "Left" }, { 4, 0, "Right" }, { 0, -4, "Up" }, { 0, 4, "Down" },
    };
    for (const auto& dir : kDirs) {
        int ng = -1;
        if (!NeighbourDisc(def, grid, dir.dx, dir.dz, &ng)) {
            Appendf(buf, n, &off, " %s: nothing.", dir.label);
            continue;
        }
        char nname[32];
        DiscName(def, ng, nname, sizeof nname);
        DiscPiece m;
        if (PieceOnDisc(def, ng, &m))
            Appendf(buf, n, &off, " %s: %s on %s.", dir.label, m.clause, nname);
        else if (PieceUnnamedHere(ng))
            Appendf(buf, n, &off, " %s: piece on %s.", dir.label, nname);
        else if (ng == g_boardEntry)
            Appendf(buf, n, &off, " %s: %s, the entry disc.", dir.label, nname);
        else
            Appendf(buf, n, &off, " %s: %s, empty.", dir.label, nname);
    }
}

// The Engage prompt's own text: name, description, Engage / Cancel (sessions 9/13/14).
// A piece whose description was never measured (the Potion, the Warrior of Light)
// speaks its name alone rather than an empty description. False when the disc holds
// nothing that prompts.
static bool BoardPromptLine(const BoardDef* def, int grid, char* buf, size_t n, bool* finish)
{
    buf[0] = 0;
    DiscPiece p;
    if (!PieceOnDisc(def, grid, &p) || !p.prompt) return false;
    if (p.promptDesc[0]) snprintf(buf, n, "%s — %s. Engage / Cancel", p.name, p.promptDesc);
    else snprintf(buf, n, "%s. Engage / Cancel", p.name);
    *finish = p.finish;
    return true;
}

static void BoardScanLine(const BoardDef* def, int grid, char* buf, size_t n)
{
    buf[0] = 0;
    char name[32];
    DiscName(def, grid, name, sizeof name);
    DiscPiece p;
    if (!PieceOnDisc(def, grid, &p))
        snprintf(buf, n, PieceUnnamedHere(grid) ? "Scan: %s. Piece." : "Scan: %s.", name);
    else if (p.desc[0]) snprintf(buf, n, "Scan: %s. %s — %s.", name, p.name, p.desc);
    else snprintf(buf, n, "Scan: %s. %s.", name, p.name);
}

static int g_boardGrid = -1;      // last announced current disc
static int g_boardPrompt = -1;    // disc whose Engage prompt is announced-open
static int g_boardScan = -2;      // disc under the scan cursor (-2 = not scanning)
static bool g_boardStigmaSeen = false;  // the Stigma prompt was the last prompt announced
static bool g_boardExitSaid = false;    // "Gateway cleared. Cross to exit." said once
// A battle piece's engage passes the board mode word through 0xa for a few frames on the
// Scenario 013 Epilogue boards (live 2026-12-29: 0x19 prompt -> 0x20 -> 0xc -> 0x8 -> 0xa
// (one frame) -> 0x2 battle start), so treating the first 0xa frame as the post-finish
// exit prompt announced "Gateway cleared. Cross to exit." every time a battle was entered.
// The real exit waits for Cross and holds 0xa: speak only after it has lasted this long.
static const uint32_t BOARD_EXIT_STABLE = 12u;
static uint32_t g_boardExitAt = 0;      // g_frameNo + 1 of the first 0xa frame; 0 none
static bool g_boardWasLive = false;
static int g_boardState = -1;           // ctrl state the board went live at (20 or 21)
static const BoardDef* g_boardDef = nullptr;  // board identified for this visit
static int g_boardKP = -1, g_boardGil = -1;   // KP/Gil baselines (-1 = not yet read)

// The board's own mode word (addendum 131): the board object (controller +0x84) holds it at
// +0x40. Measured on Sage's Path and the prologue board: 6 at rest and while hopping, 0x18 for
// three frames as an Engage prompt opens (the focus pointer is already on the target), 0x19
// while it is up, 0x21 in Scan Mode, 0x1C in Customization. The focus pointer keeps the
// target after Cancel, so a prompt reopened on the same disc is told only by this word.
static const uint32_t BOARD_MODE = 0x40u, BOARD_MODE_OPENING = 0x18u, BOARD_MODE_PROMPT = 0x19u;
// The board waiting on Cross to leave after its finish piece (addendum 165): the ???
// piece's victory leaves the board in mode 0xa at the disc the fight ended on until
// Cross is pressed, and "Exited the gateway." follows the press. Measured live after
// Jecht (Chapter 6's Legendary Lake Gateway, disc 34), Ultimecia (Encounters and
// Treason, disc 31) and the Emperor (The Gateway of Wails, disc 40).
static const uint32_t BOARD_MODE_EXIT = 0x0Au;
static const uint32_t BOARD_MODE_CUSTOM = 0x1Cu;
static bool g_boardPromptOpen = false;  // the prompt now up has been announced
// A board met fresh (a loaded state, or one entered right after a fight) can find the focus
// pointer still on the piece it last targeted, though no prompt is open (addendum 134). The
// first look after that only notes the target; a prompt reopened there is told by the mode word.
static bool g_boardPromptFresh = false;
// A board entered from the chapter shell (state 21, the Epilogue's among them) leaves
// ctrl+0x84 zero while the board object sits at the fixed words inside 0x095CD080 (the same
// area the board reader's cells use). Without this the mode word read -1, so prompts, Scan and
// Customization on a 21 board could not open (measured 2026-12-26 on the Epilogue board).
static uint32_t BoardObj(void)
{
    uint32_t ctrl = u32(FIELD_CTRL_HOLDER);
    uint32_t board = RamPtr(ctrl) ? u32(ctrl + BOARD_OF_CTRL) : 0;
    if ((!RamPtr(board) || (board & 3u)) && RamPtr(ctrl) && u32(ctrl + 0x68u) == 21u) board = 0x095CD080u;
    return RamPtr(board) && !(board & 3u) ? board : 0;
}
static int BoardMode(void)              // -1 when the board object can't be read
{
    uint32_t board = BoardObj();
    if (!board) return -1;
    return (int) u32(board + BOARD_MODE);
}
static bool BoardPromptUp(int mode) { return mode == (int) BOARD_MODE_OPENING || mode == (int) BOARD_MODE_PROMPT; }

static void BoardReset(void)
{
    g_boardGrid = -1; g_boardPrompt = -1; g_boardScan = -2; g_boardStigmaSeen = false;
    g_boardState = -1; g_boardDef = nullptr; g_boardKP = -1; g_boardGil = -1;
    g_boardEntry = -1; g_boardExitSaid = false; g_boardExitAt = 0;
}

// KP/Gil change announcements: change-triggered only, spoken at Normal priority.
// KP and Gil have no game sound cue, so speaking their changes follows the
// sound-first rule. Baselines are taken silently when a board is identified and
// kept across the breaks a battle causes, so a win's deltas announce when board
// play resumes; insane readings (transition garbage) never move a baseline.
static void BoardMoneyWatch(bool fresh)
{
    int kp = -1, gil = -1;
    bool haveKP = BoardKP(&kp), haveGil = BoardGil(&gil);
    if (fresh) {
        g_boardKP = haveKP ? kp : -1;
        g_boardGil = haveGil ? gil : -1;
        return;
    }
    if (haveKP) {
        if (g_boardKP >= 0 && kp != g_boardKP) {
            char line[64];
            snprintf(line, sizeof line, "KP: %d.", kp);
            SayBoard(line, oga::Priority::Normal);
        }
        g_boardKP = kp;
    }
    if (haveGil) {
        if (g_boardGil >= 0 && gil != g_boardGil) {
            char line[64];
            snprintf(line, sizeof line, "Gil: %d.", gil);
            SayBoard(line, oga::Priority::Normal);
        }
        g_boardGil = gil;
    }
}

static bool BattleOverlay(void);

// Returns true when the board owned this frame (the menu watches stay out of it).
static bool BoardFrame(void)
{
    if (!g_host) return false;
    int st = BoardCtrlState();
    // A board that went live at state 20 exits into the story shell at state 21
    // (session 9), whatever the cells do on the way out: a Stigma engagement
    // finishes the level; Pause -> Exit Gateway lands in the same shell without
    // finishing. The newly unlocked chapter's NAME is not in a known cell, so the
    // landing is announced generically rather than invented.
    if (g_boardWasLive && g_boardState == 20 && st == 21) {
        g_boardWasLive = false;
        SayBoard(g_boardStigmaSeen ? "Level finished. Story Mode chapter select."
                                   : "Exited the gateway. Story Mode chapter select.",
                 oga::Priority::Normal);
        BoardReset(); g_boardFight = false; g_boardFightFrames = 0;
        return false;
    }
    int grid = -1;
    const BoardDef* def = nullptr;
    if ((st == 20 || st == 21) && BoardCells(&grid, &def)) {
        // A board the fight did not re-identify (a generic or non-signature board: the
        // disc set and def survive the battle) is still a board returned to: announce the
        // disc she is back on, as a signature board does once its def is re-identified.
        bool returning = g_boardFight && !BattleOverlay();
        bool fresh = returning || !g_boardWasLive || def != g_boardDef;
        g_boardWasLive = true;
        if (fresh) {
            g_boardDef = def;
            g_boardState = st;
            g_boardGrid = -1; g_boardPrompt = -1; g_boardScan = -2; g_boardStigmaSeen = false;
            g_boardExitSaid = false;
            g_boardExitAt = 0;
            g_boardEntry = (g_boardSeenOff && !g_boardFight) ? grid : -1;
            g_boardSettle = !g_boardSeenOff || g_boardFight;
            g_boardFreshAt = g_frameNo;
            g_boardPromptFresh = true;
        }
        g_boardFight = false; g_boardFightFrames = 0;
        if (g_boardSettle && g_frameNo - g_boardFreshAt < BOARD_SETTLE_FRAMES) {
            BoardMoneyWatch(fresh && !returning);
            return true;
        }
        int mode = BoardMode();
        // Scenario 013's chapters open on a board that is already live (state 21) while the
        // opening captions, scene and tutorial tips play; the board object's mode word is not
        // a real mode until the board activates, and the piece records are not live either
        // (measured 2026-12-27 on Chapter 2's entry: mode 0x96CD100 and every piece 1/1 for
        // the whole scene, the Emblem on disc 21 live only afterwards). Announcing then said
        // "disc 21, empty" for a disc that holds an Emblem. Wait for a real mode word.
        if (mode > 0x100) {
            BoardMoneyWatch(fresh && !returning);
            return true;
        }
        if (mode == (int) BOARD_MODE_EXIT) {
            if (!g_boardExitAt) g_boardExitAt = g_frameNo + 1u;
            if (!g_boardExitSaid && g_frameNo + 1u - g_boardExitAt >= BOARD_EXIT_STABLE) {
                g_boardExitSaid = true;
                SayBoard("Gateway cleared. Cross to exit.", oga::Priority::Normal);
            }
            BoardMoneyWatch(fresh && !returning);
            return true;
        }
        g_boardExitAt = 0;
        if (!PiecesSettled() && g_frameNo - g_boardFreshAt < BOARD_PIECE_WAIT) {
            BoardMoneyWatch(fresh && !returning);
            return true;
        }
        bool up = BoardPromptUp(mode);
        // Customization covers the board: a disc not yet told waits until it closes (addendum 134).
        if (grid != g_boardGrid && mode != (int) BOARD_MODE_CUSTOM) {
            g_boardGrid = grid;
            g_boardStigmaSeen = false;   // she moved on; a stale Stigma prompt no longer counts
            char line[512];
            BoardArrival(def, grid, line, sizeof line);
            if (line[0]) SayBoard(line, oga::Priority::Normal);
        }
        int fg = GridForRecord(u32(BOARD_FOCUS));
        char pline[448];
        bool finish = false;
        if (mode >= 0 && !up) g_boardPromptOpen = false;
        bool primed = g_boardPromptFresh;
        g_boardPromptFresh = false;
        if (primed && mode >= 0 && !up) g_boardPrompt = fg;   // a target left over, no prompt open
        if (fg >= 0 && fg != grid && BoardPromptLine(def, fg, pline, sizeof pline, &finish)) {
            if (g_boardPrompt != fg || (up && !g_boardPromptOpen)) {
                g_boardPrompt = fg;
                g_boardStigmaSeen = finish;
                SayBoard(pline, oga::Priority::Normal);
            }
            if (up) g_boardPromptOpen = true;
        } else if (fg == grid) {
            g_boardPrompt = -1;
        }
        uint32_t sp = u32(BOARD_SCAN_PTR);
        int sg = (sp == 0xFFFFFFFFu) ? -2 : GridForRecord(sp);
        if (sg >= 0) {
            if (sg != g_boardScan) {
                g_boardScan = sg;
                char line[448];
                BoardScanLine(def, sg, line, sizeof line);
                if (line[0]) SayBoard(line, oga::Priority::Normal);
            }
        } else g_boardScan = -2;
        BoardMoneyWatch(fresh && !returning);
        return true;
    }
    if (g_boardWasLive && st != 20 && st != 21) {
        // Board play ended outside the board states: a state-21 board's Stigma
        // exit lands on the chapter's field segment (session 14 measured
        // 21 -> 0 -> 3). The landing's name is not in a cell, so only the finish
        // itself is announced. Pause -> Exit from a state-21 board keeps state 21
        // in the shell and is NOT detected here -- it stays silent (documented).
        g_boardWasLive = false;
        SayBoard(g_boardStigmaSeen ? "Level finished." : "Exited the gateway.",
                 oga::Priority::Normal);
        BoardReset();
        return false;
    }
    if (!g_boardWasLive) BoardReset();
    g_boardSeenOff = true;
    // A fight inside a gateway keeps the board states (addendum 133); leaving them forgets it.
    if (st != 20 && st != 21) { g_boardFight = false; g_boardFightFrames = 0; }
    else if (!BattleOverlay()) g_boardFightFrames = 0;
    else if (++g_boardFightFrames >= BOARD_FIGHT_FRAMES) g_boardFight = true;
    // Otherwise a board state whose cells disagree -- the entry transition, a
    // battle inside a state-21 board, or the shell after Pause -> Exit: the
    // reader stays silent and keeps its baselines for the return to the board.
    return false;
}

// ---- Battle HUD reader (addendum 58; RUNTIME-CONFIRMED on the disc, tutorial fights 1 and 2, 2026-12-01) ----
// The HUD's number widgets hold the values the player sees. One container object owns them; its
// type word 0x089DF4B8 (an address inside OVL_BATTLE_APP) occurs exactly ONCE in all of RAM
// during a fight, and the widget type word 0x089E05F0 exactly three times (the three widgets
// below). Offsets from the container's type word C (C = 0x0969D680 in the tutorial boots;
// sessions 17-68 saw the same block at 0x096D5A38, 0x096BBF98, 0x096D6938 and others, so C is
// a HEAP address and is found by a scan, never assumed):
//   C+0x08 own Bravery (target)   C+0x0C own Bravery (as drawn, counts toward the target)
//   C+0x10 foe HP
//   C+0x54 widget type            C+0x5C foe Bravery   C+0x64 own HP   C+0x9C widget index 1
//   C+0xA8 widget type            C+0xB0 stage Bravery pool          C+0xF0 widget index 2
// Measured: foe HP 338 -> 255 -> 122 -> 27 -> 0 across HP attacks, own/foe Bravery tracked every
// BRV exchange, and a BREAK on the foe read foe Bravery 0 + pool 133 -> 0 + own Bravery +133 in
// the same poll. Between fights (results, tutorial pop-ups) the widgets are re-initialised to
// HP 0 on both sides, so "both HPs above 0" is the live-fight test. Max HP has no widget: the
// milestones use the HP each side had when the fight went live (a foe always starts full).
static const uint32_t HUD_CLASS = 0x089DF4B8u;
static const uint32_t HUD_WIDGET_CLASS = 0x089E05F0u;
static const uint32_t HUD_SCAN_LO = 0x09000000u, HUD_SCAN_HI = 0x0A000000u;
static const uint32_t HUD_SCAN_START = 0x09600000u;     // every measured C sits in 0x0969..0x096D
static const uint32_t HUD_SCAN_WORDS_PER_FRAME = 0x8000u;
// OVL_BATTLE_APP resident: words 1 and 2 of the talk-event manager init (0x08ABE9F0), read live.
static const Fp kBattleOvlFp = { 0x08ABE9F0u, 0xAFB3002Cu, 0x00809825u };

struct BattleHud { int ownHP, ownBRV, foeHP, foeBRV, pool; };
static uint32_t g_hud = 0;                    // cached container type-word address (0 = none)
static uint32_t g_hudScan = HUD_SCAN_START;   // next scan address

static bool BattleOverlay(void)
{
    return u32(kBattleOvlFp.addr + 4) == kBattleOvlFp.w1 && u32(kBattleOvlFp.addr + 8) == kBattleOvlFp.w2;
}
static bool HudValid(uint32_t c)
{
    return c && u32(c) == HUD_CLASS && u32(c + 0x54) == HUD_WIDGET_CLASS && u32(c + 0xA8) == HUD_WIDGET_CLASS
        && u32(c + 0x9C) == 1u && u32(c + 0xF0) == 2u;
}
// Find the container: a bounded slice of the heap per frame, wrapping, so a full sweep costs no
// single frame more than HUD_SCAN_WORDS_PER_FRAME reads. Returns the cached address when valid.
static uint32_t HudFind(void)
{
    // Overlay first, cached or not: when OVL_BATTLE_APP unloads, the container's heap words can
    // outlive it, and a cache trusted without the overlay would keep a finished fight "live".
    if (!BattleOverlay()) { g_hud = 0; return 0; }
    if (HudValid(g_hud)) return g_hud;
    g_hud = 0;
    for (uint32_t i = 0; i < HUD_SCAN_WORDS_PER_FRAME; i++) {
        uint32_t a = g_hudScan;
        g_hudScan += 4;
        if (g_hudScan >= HUD_SCAN_HI) g_hudScan = HUD_SCAN_LO;
        if (u32(a) == HUD_CLASS && HudValid(a)) { g_hud = a; return a; }
    }
    return 0;
}
static bool HudRead(BattleHud* b)
{
    uint32_t c = HudFind();
    if (!c) return false;
    b->ownBRV = (int) u32(c + 0x08);
    b->foeHP = (int) u32(c + 0x10);
    b->foeBRV = (int) u32(c + 0x5C);
    b->ownHP = (int) u32(c + 0x64);
    b->pool = (int) u32(c + 0xB0);
    const int kMax = 999999;
    if (b->ownBRV < 0 || b->ownBRV > kMax || b->foeBRV < 0 || b->foeBRV > kMax) return false;
    if (b->ownHP < 0 || b->ownHP > kMax || b->foeHP < 0 || b->foeHP > kMax) return false;
    if (b->pool < 0 || b->pool > kMax) return false;
    return true;
}
// A fight is live while both sides have HP; results screens and pop-ups read 0 on both.
static bool BattleLive(BattleHud* b) { return HudRead(b) && b->ownHP > 0 && b->foeHP > 0; }

// One announcement group per KIND of battle event. The queue keeps one pending line per group,
// so a shared group would let a player-health line replace a pending BREAK (or the reverse),
// and the dropped event is never retried: its latch has already moved. Within a group a newer
// line replacing an older pending one is wanted (the newer milestone is the lower health).
static const char* const kGroupFoe = "battle-foe";
static const char* const kGroupOwn = "battle-own";
static const char* const kGroupBreak = "battle-break";
static const char* const kGroupStatus = "battle-status";
static void SayBattle(const char* s, const char* group, oga::Priority pri) { SayGrouped(s, group, pri); }

// Sound-first health, the same family as the original Dissidia, MK Unchained and BBS: a hit that
// lowers a side's HP raises a one-shot beep whose pitch carries the new fraction (foe RIGHT,
// player LEFT), and speech keeps only the 75 / 50 / 25 / nearly-gone crossings, latched per side
// and re-armed by healing 5 points above a milestone. A killing blow raises nothing: VICTORY and
// the defeat screen are the game's own moment.
struct D12HealthTrack {
    int max = 0, prev = -1;        // prev = last settled HP
    int seen = -1, still = 0;      // value read last frame, frames it has held
    bool m75 = false, m50 = false, m25 = false, m10 = false;
};
static D12HealthTrack g_ownTrack, g_foeTrack;
static bool g_pendFoeBeep = false, g_pendOwnBeep = false;
static float g_pendFoeHz = 0.0f, g_pendOwnHz = 0.0f;
static bool g_battleLive = false;
static int g_lastPool = -1;
// The HUD number can step down over a few frames inside one hit (measured: 338 -> 157 spoke
// both 75 and 50 four frames apart when read raw), so a change is acted on only once the value
// has held for this many frames: one beep and at most one milestone per hit.
static const int HEALTH_SETTLE_FRAMES = 8;

static float D12Pitch(float lo, float hi, int cur, int max)
{
    float frac = max > 0 ? (float) cur / (float) max : 0.0f;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    return lo * powf(hi / lo, frac);
}

static void HealthPrime(D12HealthTrack& t, int hp)
{
    t = D12HealthTrack{};
    t.max = hp; t.prev = hp; t.seen = hp;
}

static void HealthWatch(D12HealthTrack& t, int raw, bool foe)
{
    if (t.prev < 0) { HealthPrime(t, raw); return; }
    if (raw != t.seen) { t.seen = raw; t.still = 0; return; }
    if (t.still < HEALTH_SETTLE_FRAMES) { t.still++; if (t.still < HEALTH_SETTLE_FRAMES) return; }
    int cur = t.seen;
    if (cur == t.prev) return;
    if (cur > t.max) t.max = cur;
    int pct = t.max > 0 ? (cur * 100) / t.max : 0;
    if (cur < t.prev && cur > 0) {
        if (foe) { g_pendFoeBeep = true; g_pendFoeHz = D12Pitch(300.0f, 1200.0f, cur, t.max); }
        else     { g_pendOwnBeep = true; g_pendOwnHz = D12Pitch(200.0f, 800.0f, cur, t.max); }
        int crossed = 0;   // latch every crossing; speak only the lowest
        if (pct <= 75) { if (!t.m75) crossed = 75; t.m75 = true; }
        if (pct <= 50) { if (!t.m50) crossed = 50; t.m50 = true; }
        if (pct <= 25) { if (!t.m25) crossed = 25; t.m25 = true; }
        if (pct <= 10) { if (!t.m10) crossed = 10; t.m10 = true; }
        if (crossed) {
            char line[64];
            if (crossed == 10) snprintf(line, sizeof line, foe ? "Foe nearly gone." : "Your health nearly gone.");
            else snprintf(line, sizeof line, foe ? "Foe health %d percent." : "Your health %d percent.", crossed);
            SayBattle(line, foe ? kGroupFoe : kGroupOwn, foe ? oga::Priority::Low : oga::Priority::Normal);
        }
    } else if (cur > t.prev) {
        if (pct >= 80) t.m75 = false;
        if (pct >= 55) t.m50 = false;
        if (pct >= 30) t.m25 = false;
        if (pct >= 15) t.m10 = false;
    }
    t.prev = cur;
}

// ---- Lightning's Paradigm (addendum 64) ----
// L+R (R while holding L) steps Lightning through COM -> RAV -> MED, shown only as a small
// label under each portrait. A fighter keeps its stance at fighter+0xD5C { table pointer } and
// fighter+0xD60 (a signed byte, the current entry); the game's own change goes through
// 0x08B33DDC(fighter, index), which calls the stepper at 0x08ACF2A0 with fighter+0xD5C.
// The table starts { u8 ?, u8 ?, u8 count, ?, ?, ?, u8 mode, ? } and Lightning's reads count 3,
// mode 1; the foe in the tutorial fight (an imitation of her) points at the same table.
// The two fighters come from fixed main-program words, read live on the disc: the fighter list
// at *(0x089D6A10) + 0x38 (two words, as the game's own lookup at 0x089E95B0 reads them) and the
// player's fighter at *(0x089D4958) + 0x14 (the game's lookup at 0x08841F84).
static const uint32_t PDM_FIGHTERS = 0x089D6A10u, PDM_FIGHTERS_OFF = 0x38u;
static const uint32_t PDM_PLAYER = 0x089D4958u, PDM_PLAYER_OFF = 0x14u;
static const uint32_t PDM_TABLE = 0xD5Cu, PDM_INDEX = 0xD60u;
static const char* const kGroupParadigmOwn = "paradigm";
static const char* const kGroupParadigmFoe = "paradigm-foe";
static const char* const kParadigms[3] = { "Commando", "Ravager", "Medic" };
// A side's stance is spoken once it has held PDM_SETTLE_FRAMES: the foe's AI steps through
// two stances four frames apart to reach the one it wants (Medic -> Commando -> Ravager,
// measured), and only where it lands matters.
static const int PDM_SETTLE_FRAMES = 12;
struct PdmTrack { int said = -2, seen = -2, held = 0; };   // said -2 = not primed this fight
static PdmTrack g_pdmOwn, g_pdmFoe;

static void SayStance(const char* s, const char* group)
{
    if (g_host->announce_q)
        oga::announce(g_host->announce_q, oga::Announcement{s, oga::Priority::Normal, group, nullptr, oga::kAnnounceOff, 0, -1}, g_host->now_ms);
    else if (g_host->speak)
        g_host->speak(g_host->ctx, s, false);
}
static bool PdmHeap(uint32_t a) { return a >= 0x08800000u && a < 0x0A000000u && !(a & 3u); }
// The current Paradigm of one fighter (0 Commando, 1 Ravager, 2 Medic), or -1 when it has none.
static int PdmOf(uint32_t f)
{
    if (!PdmHeap(f)) return -1;
    uint32_t t = u32(f + PDM_TABLE);
    if (!PdmHeap(t) || g_host->read8(g_host->ctx, t + 2) != 3 || g_host->read8(g_host->ctx, t + 6) != 1) return -1;
    int i = (int8_t) g_host->read8(g_host->ctx, f + PDM_INDEX);
    return i >= 0 && i < 3 ? i : -1;
}
// The player's fighter and the other one, both 0 when the battle program is not resident.
static void PdmFighters(uint32_t* own, uint32_t* foe)
{
    *own = *foe = 0;
    if (!BattleOverlay()) return;
    uint32_t list = u32(PDM_FIGHTERS), pl = u32(PDM_PLAYER);
    if (!PdmHeap(list) || !PdmHeap(pl)) return;
    uint32_t me = u32(pl + PDM_PLAYER_OFF), a = u32(list + PDM_FIGHTERS_OFF), b = u32(list + PDM_FIGHTERS_OFF + 4);
    if (!PdmHeap(me) || (me != a && me != b)) return;
    *own = me;
    *foe = me == a ? b : a;
}
static void PdmReset(void) { g_pdmOwn = PdmTrack{}; g_pdmFoe = PdmTrack{}; }
// One side's frame: true when its settled stance changed and should be spoken.
static bool PdmStep(PdmTrack& t, int cur)
{
    if (cur < 0) { t.seen = cur; t.held = 0; return false; }   // no stance readable this frame
    if (t.said == -2) { t.said = t.seen = cur; t.held = 0; return false; }   // first sight: prime silently
    if (cur != t.seen) { t.seen = cur; t.held = 0; }
    else if (t.held < PDM_SETTLE_FRAMES) t.held++;
    if (t.held < PDM_SETTLE_FRAMES || cur == t.said) return false;
    t.said = cur;
    return true;
}
// Called on every live-fight frame: the first read primes silently, a settled change speaks
// the new stance ("Ravager", "Foe Medic"). Each side has its own group, so rapid L+R presses leave
// only the latest pending; no expiry, so a stance said behind a long line is still heard.
static void PdmFrame(void)
{
    uint32_t own, foe;
    PdmFighters(&own, &foe);
    int o = PdmOf(own), f = PdmOf(foe);
    if (PdmStep(g_pdmOwn, o)) SayStance(kParadigms[o], kGroupParadigmOwn);
    if (PdmStep(g_pdmFoe, f)) {
        char line[32];
        snprintf(line, sizeof line, "Foe %s", kParadigms[f]);
        SayStance(line, kGroupParadigmFoe);
    }
}
// "Paradigm Commando. Foe Paradigm Ravager." for Where Am I; empty when neither has one.
static void PdmShown(char* out, size_t cap)
{
    out[0] = 0;
    uint32_t own, foe;
    PdmFighters(&own, &foe);
    int o = PdmOf(own), f = PdmOf(foe);
    size_t n = 0;
    if (o >= 0) { int w = snprintf(out, cap, "Paradigm %s.", kParadigms[o]); if (w > 0 && (size_t) w < cap) n = (size_t) w; }
    if (f >= 0) snprintf(out + n, cap - n, "%sFoe Paradigm %s.", n ? " " : "", kParadigms[f]);
}

// ---- The EX gauge and EX Mode (addendum 99) ----
// Each fighter points at its live stats at fighter+0x52C (the player's at 0x09762250 and the
// foe's at 0x09763070 in a Quick Battle, read on the disc): u16 HP damage taken at +0x08, u16 max
// HP at +0x0C, u16 Bravery at +0x14 and the EX gauge, a float, at +0x18. The gauge is full at
// 10000: writing 10000 there brought up the game's own "R + Square: Enter EX Mode", and R+Square
// then entered EX Mode, with the gauge draining to 0 over about 20 seconds. While a fighter is in
// EX Mode its word at fighter+0x5B0 has bit 0x40000 set (both sides, player and CPU, measured on
// entry and after the gauge ran out). The stats are trusted only while max HP less damage is the
// HP the battle HUD draws for that side.
static const uint32_t EX_STATS = 0x52Cu, EX_DMG = 0x08u, EX_MAXHP = 0x0Cu, EX_GAUGE = 0x18u;
static const uint32_t EX_FLAGS = 0x5B0u, EX_MODE_BIT = 0x40000u;
static const float EX_FULL = 10000.0f;
static const char* const kGroupExOwn = "ex-own";
static const char* const kGroupExFoe = "ex-foe";
struct ExSide { float gauge; bool mode; };
struct ExTrack { bool primed = false, full = false, mode = false; };
static ExTrack g_exOwn, g_exFoe;
// One fighter's gauge and mode; false when its stats don't read or don't match the HUD's HP.
static bool ExRead(uint32_t f, int hudHP, ExSide* s)
{
    if (!PdmHeap(f)) return false;
    uint32_t t = u32(f + EX_STATS);
    if (!PdmHeap(t)) return false;
    int maxHP = g_host->read16(g_host->ctx, t + EX_MAXHP), dmg = g_host->read16(g_host->ctx, t + EX_DMG);
    if (maxHP - dmg != hudHP) return false;   // the HUD HP is above 0 in a live fight
    float g = f32at(t + EX_GAUGE);
    if (!(g >= 0.0f && g <= EX_FULL)) return false;   // also refuses NaN
    s->gauge = g;
    s->mode = (u32(f + EX_FLAGS) & EX_MODE_BIT) != 0;
    return true;
}
static void ExReset(void) { g_exOwn = ExTrack{}; g_exFoe = ExTrack{}; }
// One side's frame. The first read primes silently; then entering and leaving EX Mode speak, and
// so does either side's gauge filling (the game's own hint also appears, and is read too).
static void ExStep(ExTrack& t, const ExSide* s, bool foe)
{
    if (!s) return;   // unreadable this frame: keep the latch as it was
    bool full = s->gauge >= EX_FULL;
    if (!t.primed) { t.primed = true; t.full = full; t.mode = s->mode; return; }
    const char* group = foe ? kGroupExFoe : kGroupExOwn;
    if (s->mode != t.mode) {
        t.mode = s->mode;
        t.full = full;
        if (foe) SayBattle(s->mode ? "Foe EX Mode." : "Foe EX Mode over.", group, oga::Priority::Normal);
        else SayBattle(s->mode ? "EX Mode." : "EX Mode over.", group, oga::Priority::Normal);
        return;
    }
    if (full != t.full) {
        t.full = full;
        if (full && !s->mode) SayBattle(foe ? "Foe EX gauge full." : "EX gauge full.", group, oga::Priority::Normal);
    }
}
static void ExFrame(const BattleHud& b)
{
    uint32_t own, foe;
    PdmFighters(&own, &foe);
    ExSide o, f;
    bool oo = ExRead(own, b.ownHP, &o), fo = ExRead(foe, b.foeHP, &f);
    ExStep(g_exOwn, oo ? &o : nullptr, false);
    ExStep(g_exFoe, fo ? &f : nullptr, true);
}
// ", EX gauge 45 percent", ", EX gauge full" or ", EX Mode, 60 percent left"; empty when unread.
static void ExPart(uint32_t f, int hudHP, char* out, size_t cap)
{
    out[0] = 0;
    ExSide s;
    if (!ExRead(f, hudHP, &s)) return;
    int pc = (int) (s.gauge * 100.0f / EX_FULL);
    if (s.mode) snprintf(out, cap, ", EX Mode, %d percent left", pc);
    else if (s.gauge >= EX_FULL) snprintf(out, cap, ", EX gauge full");
    else snprintf(out, cap, ", EX gauge %d percent", pc);
}

// ---- The Assist gauge (addendum 100) ----
// The Assist gauge is a float at +0x1C of the same live stats as the EX gauge: one bar at 5000,
// two (full) at 10000, rising about 250 for each Bravery hit landed and draining slowly (read on
// the disc in a story fight, Lightning with an assist, and in a Quick Battle where the CPU foe
// had one). The fighter list keeps each fighter's assist beside it: the word at list+0x40 is the
// assist of the fighter at list+0x38, list+0x44 that of the one at list+0x3C, and 0 where that
// side brought none (the Quick Battle player read 0 there, and its gauge stayed 0). A side with
// no assist says nothing about the gauge.
static const uint32_t AS_GAUGE = 0x1Cu, AS_SLOTS = 0x40u;
static const float AS_BAR = 5000.0f, AS_FULL = 10000.0f;
// A bar already spoken is spoken again only after the gauge has fallen this far below it, so the
// slow drain around a bar's edge doesn't repeat the line; calling the assist spends a whole bar.
static const float AS_DROP = 1000.0f;
static const char* const kGroupAsOwn = "assist-own";
static const char* const kGroupAsFoe = "assist-foe";
struct AsTrack { bool primed = false; int bars = 0; };
static AsTrack g_asOwn, g_asFoe;
// The assist fighter that came with fighter f (one of the two listed fighters, as PdmFighters
// checked), or 0 when it has none.
static uint32_t AsSlot(uint32_t f)
{
    uint32_t list = u32(PDM_FIGHTERS);
    uint32_t a = u32(list + AS_SLOTS + (f == u32(list + PDM_FIGHTERS_OFF) ? 0u : 4u));
    return PdmHeap(a) ? a : 0;
}
// One fighter's Assist gauge; false when it has no assist or its stats don't match the HUD's HP.
static bool AsRead(uint32_t f, int hudHP, float* g)
{
    if (!AsSlot(f)) return false;
    uint32_t t = u32(f + EX_STATS);
    if (!PdmHeap(t)) return false;
    int maxHP = g_host->read16(g_host->ctx, t + EX_MAXHP), dmg = g_host->read16(g_host->ctx, t + EX_DMG);
    if (maxHP - dmg != hudHP) return false;
    float v = f32at(t + AS_GAUGE);
    if (!(v >= 0.0f && v <= AS_FULL)) return false;   // also refuses NaN
    *g = v;
    return true;
}
static int AsBars(float g) { return g >= AS_FULL ? 2 : g >= AS_BAR ? 1 : 0; }
// Which character an assist is (addendum 102): " Kuja," for Where Am I, or empty when the assist
// can't be named. Defined beside the results screen's names, which it reads.
static void AsWho(uint32_t a, char* out, size_t cap);
// ---- Assist Lock (addendum 116) ----
// Each fighter has an assist state machine. The word at 0x089D69F8 points at the battle's assist
// manager, whose words +0x28 and +0x2C each point at one fighter's machine (the same manager in
// three fights read on the disc). A machine names its fighter at -0x18, its class word at +4 is
// 0x08AEED18 (the battle program's), its state is at +8 and the time in that state, a float that
// rises by one each frame, at +0x10. State 2 is the lock: Assist Change level 1 set it, the gauge
// stayed frozen, and the game's own code ends it once the time reaches the limit (state 0), the
// float at +0x28 of the table that 0x08B4B038 points at (1200) times the halfword at 0x09AFDE90
// (100) over 100: 20 seconds, 1248 frames measured. "L + Circle: Use Assist" came 2 frames later.
// State 0 read as ready, 3 while the assist was out, 4 on a side with no assist.
static const uint32_t AL_MGR = 0x089D69F8u, AL_SLOTS = 0x28u;
static const uint32_t AL_OWNER_BACK = 0x18u, AL_CLASS_AT = 0x04u, AL_STATE = 0x08u, AL_TIME = 0x10u;
static const uint32_t AL_CLASS = 0x08AEED18u, AL_LOCKED = 2u;
static const uint32_t AL_LIMIT_TAB = 0x08B4B038u, AL_LIMIT_OFF = 0x28u, AL_PCT = 0x09AFDE90u;
struct AlTrack { bool locked = false; };
static AlTrack g_alOwn, g_alFoe;
// Fighter f's machine, or 0. f is a fighter whose assist AsRead has already read.
static uint32_t AlMachine(uint32_t f)
{
    uint32_t x = u32(AL_MGR);
    if (!PdmHeap(x)) return 0;
    for (uint32_t i = 0; i < 2u; i++) {
        uint32_t sm = u32(x + AL_SLOTS + 4u * i);
        if (PdmHeap(sm) && u32(sm - AL_OWNER_BACK) == f && u32(sm + AL_CLASS_AT) == AL_CLASS) return sm;
    }
    return 0;
}
// 1 while fighter f's assist is locked, 0 when it isn't, -1 when f has no assist or its machine
// can't be found. *secs gets the whole seconds of the lock left, or -1 when the limit or the time
// can't be read.
static int AlLocked(uint32_t f, int* secs)
{
    *secs = -1;
    uint32_t sm = AlMachine(f);
    if (!sm) return -1;
    if (u32(sm + AL_STATE) != AL_LOCKED) return 0;
    uint32_t tab = u32(AL_LIMIT_TAB);
    if (!PdmHeap(tab)) return 1;
    float lim = f32at(tab + AL_LIMIT_OFF), t = f32at(sm + AL_TIME);
    int pct = S16(AL_PCT);
    // A limit or percentage at or below zero, or a time past the limit, leaves no time to tell.
    if (!(lim <= 36000.0f) || pct > 1000 || !(t >= 0.0f)) return 1;
    float left = lim * (float) pct * 0.01f - t;
    *secs = left > 0.0f ? (int) ceilf(left / 60.0f) : 0;
    return 1;
}
static void AsReset(void) { g_asOwn = AsTrack{}; g_asFoe = AsTrack{}; g_alOwn = AlTrack{}; g_alFoe = AlTrack{}; }
// One side's frame: a lock ending speaks ("Assist Lock over.", "Foe Assist Lock over."); a fight
// joined during a lock says its end too. The lock starting is already said by the game's own line ("Assist
// Gauge has been locked!") or its banner ("Assist Lock!"), which the readers above speak.
static void AlStep(AlTrack& t, int locked, bool foe)
{
    if (locked < 0) return;   // unreadable this frame: keep the latch
    if (t.locked && locked == 0) SayBattle(foe ? "Foe Assist Lock over." : "Assist Lock over.", foe ? kGroupAsFoe : kGroupAsOwn, oga::Priority::Normal);
    t.locked = locked == 1;
}
// One side's frame: the first read primes silently; then a bar filled speaks. Both sides say
// their first bar and their full gauge ("Assist ready.", "Assist gauge full.", "Foe Assist
// ready.", "Foe Assist gauge full."). The player's first bar also brings up the game's own "L +
// Circle: Use Assist" on the same frame (measured twice), which the battle line reader speaks too.
static void AsStep(AsTrack& t, const float* g, bool foe)
{
    if (!g) return;   // unreadable this frame: keep the latch
    int bars = AsBars(*g);
    if (!t.primed) { t.primed = true; t.bars = bars; return; }
    if (bars > t.bars) {
        t.bars = bars;
        if (foe) SayBattle(bars == 2 ? "Foe Assist gauge full." : "Foe Assist ready.", kGroupAsFoe, oga::Priority::Normal);
        else SayBattle(bars == 2 ? "Assist gauge full." : "Assist ready.", kGroupAsOwn, oga::Priority::Normal);
    } else if (*g < (float) t.bars * AS_BAR - AS_DROP) t.bars = bars;   // fallen well below the bar said
}
static void AsFrame(const BattleHud& b)
{
    uint32_t own, foe;
    PdmFighters(&own, &foe);
    float o, f;
    bool oo = AsRead(own, b.ownHP, &o), fo = AsRead(foe, b.foeHP, &f);
    AsStep(g_asOwn, oo ? &o : nullptr, false);
    AsStep(g_asFoe, fo ? &f : nullptr, true);
    int secs;
    AlStep(g_alOwn, oo ? AlLocked(own, &secs) : -1, false);
    AlStep(g_alFoe, fo ? AlLocked(foe, &secs) : -1, true);
}
// ", Assist Kuja, gauge 46 percent", ", Assist Kuja, gauge 73 percent, 1 bar ready" or ", Assist
// Kuja, gauge full" (", Assist gauge ..." when the assist can't be named); while locked ", Assist
// Kuja, locked, 12 seconds left" (", Assist Kuja, locked" when the time can't be read); empty for
// a side with no assist.
static void AsPart(uint32_t f, int hudHP, char* out, size_t cap)
{
    out[0] = 0;
    float g;
    if (!AsRead(f, hudHP, &g)) return;
    int pc = (int) (g * 100.0f / AS_FULL);
    int bars = AsBars(g);
    char who[64];
    AsWho(AsSlot(f), who, sizeof who);
    int secs;
    if (AlLocked(f, &secs) == 1) {
        if (secs > 0) snprintf(out, cap, ", Assist%s locked, %d second%s left", who, secs, secs == 1 ? "" : "s");
        else snprintf(out, cap, ", Assist%s locked", who);
    } else if (bars == 2) snprintf(out, cap, ", Assist%s gauge full", who);
    else if (bars == 1) snprintf(out, cap, ", Assist%s gauge %d percent, 1 bar ready", who, pc);
    else snprintf(out, cap, ", Assist%s gauge %d percent", who, pc);
}

// ---- Vaan's weapons (addendum 101) ----
// Every fighter points at the action it is performing at fighter+0x101C (0 between actions),
// and that action's internal name, up to 15 letters, sits 0x10 bytes before the pointer (read
// on the disc for Vaan, Lightning and the Fleeting Flash: "BR_B_SWICH_KATA", "BR_L_SMASH2",
// "BR_A_BLIZZARA1"). Vaan's Bravery attacks each use one weapon, named in the action: his
// neutral attack read BR_B_SWICH_KATA ("switch" to the katana) the first time and BR_B_KATANA2
// once he held it; another ability read BR_B_SWICH_GREA, and the neutral one then switched
// back (BR_B_SWICH_KATA). The game's own hint: "Vaan changes the weapon he uses based on his
// attack ability ... Switch to swap weapons". So a switch action says which weapon he now
// holds; no other character's actions read "SWICH". A fighter is taken as a switcher once a
// switch is seen, and only then do its plain weapon attacks update the weapon held.
static const uint32_t WPN_ACTION = 0x101Cu, WPN_NAME_BACK = 0x10u;
// An action counts once it has run this many frames: the Greatsword switch opens with six
// frames of "BR_L_SWICH_AXE_" before its own action (read frame by frame), and its weapon is
// not the one held after.
static const int WPN_SETTLE_FRAMES = 10;
static const char* const kGroupWpnOwn = "weapon";
static const char* const kGroupWpnFoe = "weapon-foe";
static const char* const kWeapons[8][2] = {
    {"SWOR", "Sword"}, {"AXE", "Axe"}, {"GREA", "Greatsword"}, {"KATA", "Katana"},
    {"SPEA", "Spear"}, {"STAF", "Staff"}, {"CROS", "Crossbow"}, {"GUN", "Gun"},
};
struct WpnTrack { uint32_t act = 0; int frames = 0; bool switcher = false; int held = -1; };
static WpnTrack g_wpnOwn, g_wpnFoe;
// The weapon named by fighter f's current action (index into kWeapons), or -1; *sw says
// whether the action is a switch.
static int WpnOf(uint32_t f, uint32_t* act, bool* sw)
{
    *act = 0; *sw = false;
    if (!PdmHeap(f)) return -1;
    uint32_t p = u32(f + WPN_ACTION);
    if (!PdmHeap(p) || !PdmHeap(p - WPN_NAME_BACK)) return -1;
    *act = p;
    char n[16];   // only compared a bounded number of letters at a time, so no terminator is needed
    for (uint32_t i = 0; i < sizeof n; i++) n[i] = (char) g_host->read8(g_host->ctx, p - WPN_NAME_BACK + i);
    // "BR_" + L (ground) / A (air) / B + "_", then "SWICH_" for a switch.
    if (strncmp(n, "BR_", 3) != 0 || !strchr("LAB", n[3]) || n[3] == 0 || n[4] != '_') return -1;
    const char* w = n + 5;
    if (strncmp(w, "SWICH_", 6) == 0) { *sw = true; w += 6; }
    for (int i = 0; i < 8; i++)
        if (strncmp(w, kWeapons[i][0], strlen(kWeapons[i][0])) == 0) return i;
    return -1;
}
static void WpnReset(void) { g_wpnOwn = WpnTrack{}; g_wpnFoe = WpnTrack{}; }
// One side's frame: a switch action that has settled says the weapon now held ("Switched to
// Katana.", "Foe switched to Greatsword."); a switcher's plain weapon attack keeps the record true.
static void WpnStep(WpnTrack& t, uint32_t f, bool foe)
{
    uint32_t act;
    bool sw;
    int w = WpnOf(f, &act, &sw);
    if (act != t.act) { t.act = act; t.frames = 0; }
    if (w < 0 || ++t.frames != WPN_SETTLE_FRAMES) return;   // each action is weighed once, when it settles
    if (sw) t.switcher = true;
    if (!t.switcher || w == t.held) return;
    t.held = w;
    if (!sw) return;
    char line[48];
    snprintf(line, sizeof line, "%s %s.", foe ? "Foe switched to" : "Switched to", kWeapons[w][1]);
    SayBattle(line, foe ? kGroupWpnFoe : kGroupWpnOwn, oga::Priority::Normal);
}
static void WpnFrame(void)
{
    uint32_t own, foe;
    PdmFighters(&own, &foe);
    WpnStep(g_wpnOwn, own, false);
    WpnStep(g_wpnFoe, foe, true);
}
// " Holding Katana." / " Foe holding Spear." for Where Am I; empty until a switch is seen.
static void WpnShown(char* out, size_t cap)
{
    char own[24] = "", foe[28] = "";
    if (g_wpnOwn.held >= 0) snprintf(own, sizeof own, " Holding %s.", kWeapons[g_wpnOwn.held][1]);
    if (g_wpnFoe.held >= 0) snprintf(foe, sizeof foe, " Foe holding %s.", kWeapons[g_wpnFoe.held][1]);
    snprintf(out, cap, "%s%s", own, foe);
}

// ---- Cecil's form (addendum 103) ----
// Cecil fights as a Dark Knight or a Paladin, and some of his attacks change which; the only
// sign on screen is his portrait. He keeps the form in the same stance slots as Lightning's
// Paradigm: fighter+0xD5C points at a table that reads count 2, mode 0 (hers: 3 and 1), and the
// signed byte at fighter+0xD60 is 0 as a Dark Knight and 1 as a Paladin. Measured on the disc
// against the portrait over 156 reads, through four changes; the game's own accessories say
// "DEF+1 when Paladin" and "ATK+1 when Dark Knight". He is told apart by his model, "p_for10"
// and a digit at fighter+0x4CC (Kain's is "p_for110").
static const uint32_t CEC_MODEL = 0x4CCu;
static const char* const kForms[2] = { "Dark Knight", "Paladin" };
static const char* const kGroupFormOwn = "form";
static const char* const kGroupFormFoe = "form-foe";
static PdmTrack g_cecOwn, g_cecFoe;
// Cecil's form (0 Dark Knight, 1 Paladin), or -1 when the fighter is not Cecil.
static int CecOf(uint32_t f)
{
    if (!PdmHeap(f)) return -1;
    char m[9];
    for (uint32_t i = 0; i < sizeof m; i++) m[i] = (char) g_host->read8(g_host->ctx, f + CEC_MODEL + i);
    if (memcmp(m, "p_for10", 7) || m[7] < '0' || m[7] > '9' || m[8]) return -1;
    uint32_t t = u32(f + PDM_TABLE);
    if (!PdmHeap(t) || g_host->read8(g_host->ctx, t + 2) != 2 || g_host->read8(g_host->ctx, t + 6) != 0) return -1;
    int i = (int8_t) g_host->read8(g_host->ctx, f + PDM_INDEX);
    return i == 0 || i == 1 ? i : -1;
}
static void CecReset(void) { g_cecOwn = PdmTrack{}; g_cecFoe = PdmTrack{}; }
// Like the Paradigm: primed silently, then "Paladin." / "Foe Dark Knight." once a change holds.
static void CecFrame(void)
{
    uint32_t own, foe;
    PdmFighters(&own, &foe);
    int o = CecOf(own), f = CecOf(foe);
    if (PdmStep(g_cecOwn, o)) {
        char line[24];
        snprintf(line, sizeof line, "%s.", kForms[o]);
        SayStance(line, kGroupFormOwn);
    }
    if (PdmStep(g_cecFoe, f)) {
        char line[32];
        snprintf(line, sizeof line, "Foe %s.", kForms[f]);
        SayStance(line, kGroupFormFoe);
    }
}
// " Dark Knight form." / " Foe Paladin form." for Where Am I; empty when neither side is Cecil.
static void CecShown(char* out, size_t cap)
{
    uint32_t own, foe;
    PdmFighters(&own, &foe);
    int o = CecOf(own), f = CecOf(foe);
    char a[24] = "", b[28] = "";
    if (o >= 0) snprintf(a, sizeof a, " %s form.", kForms[o]);
    if (f >= 0) snprintf(b, sizeof b, " Foe %s form.", kForms[f]);
    snprintf(out, cap, "%s%s", a, b);
}

// Frames left in which a BREAK the banner already announced keeps the stage-pool line quiet
// (the banner is drawn about a second before the pool empties; addendum 65).
static int g_banBreakQuiet = 0;
static const int BAN_BREAK_QUIET_FRAMES = 180;

static void BattleReset(void)
{
    g_banBreakQuiet = 0;
    g_ownTrack = D12HealthTrack{}; g_foeTrack = D12HealthTrack{};
    g_pendFoeBeep = g_pendOwnBeep = false; g_pendFoeHz = g_pendOwnHz = 0.0f;
    g_battleLive = false; g_lastPool = -1;
    PdmReset();
    ExReset();
    AsReset();
    WpnReset();
    CecReset();
}

// Returns true while a fight is live (the menu and field watches stay out of it).
static bool BattleFrame(void)
{
    BattleHud b;
    if (!BattleLive(&b)) {
        if (g_battleLive) BattleReset();
        return false;
    }
    if (!g_battleLive) {
        // A new fight (or the first sight of one): prime silently, so a fight joined late
        // speaks no milestone it did not see crossed.
        BattleReset();
        g_battleLive = true;
        HealthPrime(g_ownTrack, b.ownHP);
        HealthPrime(g_foeTrack, b.foeHP);
        g_lastPool = b.pool;
        PdmFrame();
        CecFrame();
        ExFrame(b);
        AsFrame(b);
        return true;
    }
    PdmFrame();
    CecFrame();
    ExFrame(b);
    AsFrame(b);
    WpnFrame();
    HealthWatch(g_foeTrack, b.foeHP, true);
    HealthWatch(g_ownTrack, b.ownHP, false);
    // BREAK: the stage pool empties into the breaker's Bravery while the broken side reads 0.
    // The game's BREAK sound is the same both ways, so the speech says WHO was broken.
    if (g_lastPool > 0 && b.pool == 0 && g_banBreakQuiet > 0) g_banBreakQuiet = 0;   // said by the banner
    else if (g_lastPool > 0 && b.pool == 0) {
        if (b.foeBRV == 0 && b.ownBRV > 0) SayBattle("Foe broken.", kGroupBreak, oga::Priority::Normal);
        else if (b.ownBRV == 0 && b.foeBRV > 0) SayBattle("You're broken.", kGroupBreak, oga::Priority::Normal);
    }
    if (g_banBreakQuiet > 0) g_banBreakQuiet--;
    g_lastPool = b.pool;
    return true;
}

// ---- Battle messages (addendum 63) ----
// The line across the top of a fight ("Press R while holding L to Change Paradigms!",
// "Cross: Aerial Recovery", "Near death!", ability and status notices) comes from one
// 207-line table that the battle overlay keeps in the heap. Its strings are glyph numbers, not
// text: each starts 1C 00, a byte under 0x80 is one glyph, a byte at or above it carries seven
// bits and the next byte the rest. Measured on the disc: digits 0x56.., capitals 0x60..,
// lower case 0x7A.., and the punctuation listed in MsgGlyph. 1E 00 01 id is a button picture,
// 10 + 5 bytes starts a colour, 1B 00 ends it, 13 00 is a value the game fills in: the
// shown slot keeps it at +0x54 ("Received EXP 147!", 147 the damage an HP attack dealt;
// "EXP 1326 bonus!" at the win; addendum 91).
// The manager M holds { count, table } and sits right after two battle-overlay code words
// (M-0x14, M-0x0C), found the way the HUD container is: a slice of the heap per frame.
// Sixteen 0x78-byte slots follow at M+0x9C. A shown line's slot has +0x08 set, points back at
// M from +0x3C and holds its line number at +0x48; a freed slot reads +0x08 0, +0x48 -1.
static const uint32_t MSG_CODE_A = 0x089E2A48u;   // at M - 0x14
static const uint32_t MSG_CODE_B = 0x089E2210u;   // at M - 0x0C
static const uint32_t MSG_SLOTS = 0x9Cu, MSG_SLOT_SIZE = 0x78u, MSG_SLOT_VALUE = 0x54u;
static const int MSG_SLOT_COUNT = 16, MSG_COUNT_MAX = 4096;
static const uint32_t MSG_SCAN_WORDS_PER_FRAME = 0x4000u;
static const size_t MSG_TEXT_MAX = 256;
static const char* const kGroupMsg = "battle-msg";
static uint32_t g_msgMgr = 0, g_msgScan = HUD_SCAN_START;
static int g_msgSeen[MSG_SLOT_COUNT];   // line number + 1 shown in each slot, 0 = none
// A line the game only moves to another slot (addendum 132): when a line comes or goes, the
// lines still up are freed and put up again, the Paradigm hint 2 frames later in another slot.
// A line back within MSG_MOVE_FRAMES of leaving a slot, or still up in another, with the same
// filled-in value, is not new; two "Received EXP" lines 12 frames apart differ in value.
static const uint32_t MSG_MOVE_FRAMES = 8u;
static uint32_t g_msgVal[MSG_SLOT_COUNT];   // the value shown in each slot
static int g_msgLeft[MSG_SLOT_COUNT];       // line number + 1 that last left each slot, 0 = none
static uint32_t g_msgLeftVal[MSG_SLOT_COUNT], g_msgLeftAt[MSG_SLOT_COUNT];

static bool MsgValid(uint32_t m)
{
    if (!m || u32(m - 0x14u) != MSG_CODE_A || u32(m - 0x0Cu) != MSG_CODE_B) return false;
    uint32_t count = u32(m), tbl = u32(m + 4u);
    return count > 0 && count <= (uint32_t) MSG_COUNT_MAX && RamPtr(tbl) && g_host->read16(g_host->ctx, tbl) == count;
}
static uint32_t MsgFind(void)
{
    // Each fight's sweep starts where the manager has always sat (0x0969E038 on the disc).
    if (!BattleOverlay()) { g_msgMgr = 0; g_msgScan = HUD_SCAN_START; return 0; }
    if (MsgValid(g_msgMgr)) return g_msgMgr;
    g_msgMgr = 0;
    for (uint32_t i = 0; i < MSG_SCAN_WORDS_PER_FRAME; i++) {
        uint32_t a = g_msgScan;
        g_msgScan += 4;
        if (g_msgScan >= HUD_SCAN_HI) g_msgScan = HUD_SCAN_LO;
        if (u32(a) == MSG_CODE_B && MsgValid(a + 0x0Cu)) { g_msgMgr = a + 0x0Cu; return g_msgMgr; }
    }
    return 0;
}
// The line number a slot shows, -1 when the slot is empty.
static uint32_t MsgSlot(uint32_t m, int slot) { return m + MSG_SLOTS + MSG_SLOT_SIZE * (uint32_t) slot; }
static int MsgSlotLine(uint32_t m, int slot)
{
    uint32_t s = MsgSlot(m, slot);
    if (u32(s + 0x3Cu) != m || !u32(s + 0x08u)) return -1;
    int idx = (int32_t) u32(s + 0x48u);
    return (idx >= 0 && idx < (int) u32(m)) ? idx : -1;
}
static char MsgGlyph(uint32_t g)
{
    if (g >= 0x56 && g <= 0x5F) return (char) ('0' + (g - 0x56));
    if (g >= 0x60 && g <= 0x79) return (char) ('A' + (g - 0x60));
    if (g >= 0x7A && g <= 0x93) return (char) ('a' + (g - 0x7A));
    // Seen in the table: ! " % ' + , . / : and the dash in "Auto-chase". The run follows ASCII
    // order with # $ * left out, so & ( ) - fill the gaps between the seen ones.
    static const char kPunct[] = "!\"%&'()+,-./:";
    if (g >= 0x12D && g < 0x12D + sizeof kPunct - 1) return kPunct[g - 0x12D];
    if (g == 0x159) return '-';
    return 0;
}
// Button pictures by id, and the EXP badge; status and accessory pictures have no word.
static const char* MsgIcon(uint32_t id)
{
    switch (id) {
    case 0x21: return "EXP";
    case 0x0D: return "Star rank";   // addendum 126, "<rank> accessory created!", always first
    case 0x0E: return "A rank";
    case 0x0F: return "B rank";
    case 0x10: return "C rank";
    case 0x2C: return "L";
    case 0x2D: return "R";
    case 0x2E: return "Triangle";
    case 0x2F: return "Circle";
    case 0x30: return "Square";
    case 0x31: return "Cross";
    default: return nullptr;
    }
}
static void MsgPut(char* out, size_t* n, size_t cap, char c)
{
    if (c == ' ' && (*n == 0 || out[*n - 1] == ' ')) return;
    if (strchr("!,.:%)", c) && *n && out[*n - 1] == ' ') (*n)--;
    if (*n + 1 < cap) out[(*n)++] = c;
}
// value is the number the game fills in for 13 00, or nullptr where the line has none.
static bool MsgText(uint32_t m, int idx, char* out, size_t cap, const int32_t* value = nullptr)
{
    out[0] = 0;
    uint32_t tbl = u32(m + 4u);
    uint32_t a = tbl + 2u * g_host->read16(g_host->ctx, tbl + 2u + 2u * (uint32_t) idx);
    uint32_t len = g_host->read16(g_host->ctx, a);
    uint32_t p = a + 2u, end = p + len;
    if (!len || len > 512u || g_host->read8(g_host->ctx, p) != 0x1Cu) return false;
    p += 2u;
    size_t n = 0;
    while (p < end) {
        uint32_t b = g_host->read8(g_host->ctx, p++);
        if (b == 0) break;
        if (b == 0x1E) {
            const char* w = MsgIcon(g_host->read8(g_host->ctx, p + 2u));
            p += 3u;
            if (w) { MsgPut(out, &n, cap, ' '); for (; *w; w++) MsgPut(out, &n, cap, *w); MsgPut(out, &n, cap, ' '); }
            continue;
        }
        if (b == 0x10) { p += 5u; continue; }
        if (b == 0x13 && value) {
            char v[16];
            snprintf(v, sizeof v, "%d", (int) *value);
            for (const char* c = v; *c; c++) MsgPut(out, &n, cap, *c);
            p += 1u;
            continue;
        }
        if (b < 0x20) { p += 1u; continue; }
        if (b == 0x20) { MsgPut(out, &n, cap, ' '); continue; }
        uint32_t g = b;
        if (b >= 0x80) g = (b & 0x7Fu) | ((uint32_t) g_host->read8(g_host->ctx, p++) << 7);
        char c = MsgGlyph(g);
        if (c) MsgPut(out, &n, cap, c);
    }
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
    return n > 0;
}
static void MsgReset(void)
{
    g_msgMgr = 0;
    for (int i = 0; i < MSG_SLOT_COUNT; i++) { g_msgSeen[i] = 0; g_msgLeft[i] = 0; }
}
static bool MsgMoved(int idx, uint32_t v, const int* was, const uint32_t* wasVal)
{
    for (int j = 0; j < MSG_SLOT_COUNT; j++) {
        if (was[j] == idx + 1 && wasVal[j] == v) return true;
        if (g_msgLeft[j] == idx + 1 && g_msgLeftVal[j] == v && g_frameNo - g_msgLeftAt[j] <= MSG_MOVE_FRAMES) return true;
    }
    return false;
}
// Speaks each line the frame its slot first shows it (several at once go as one line, so
// none replaces another in the queue). A line already up when the fight is first seen is read
// too: the Paradigm hint stays on screen and is put up before the fight starts.
static void MsgFrame(void)
{
    uint32_t m = MsgFind();
    if (!m) { MsgReset(); return; }
    char line[MSG_TEXT_MAX * 2];
    size_t n = 0;
    line[0] = 0;
    int was[MSG_SLOT_COUNT];
    uint32_t wasVal[MSG_SLOT_COUNT];
    for (int i = 0; i < MSG_SLOT_COUNT; i++) {
        was[i] = g_msgSeen[i]; wasVal[i] = g_msgVal[i];
        int idx = MsgSlotLine(m, i);
        if (was[i] && was[i] != idx + 1) { g_msgLeft[i] = was[i]; g_msgLeftVal[i] = wasVal[i]; g_msgLeftAt[i] = g_frameNo; }
    }
    for (int i = 0; i < MSG_SLOT_COUNT; i++) {
        int idx = MsgSlotLine(m, i);
        uint32_t val = u32(MsgSlot(m, i) + MSG_SLOT_VALUE);
        if (idx >= 0 && idx + 1 != was[i] && !MsgMoved(idx, val, was, wasVal)) {
            char t[MSG_TEXT_MAX];
            int32_t v = (int32_t) val;
            if (MsgText(m, idx, t, sizeof t, &v)) {
                int w = snprintf(line + n, sizeof line - n, "%s%s", n ? " " : "", t);
                if (w > 0 && (size_t) w < sizeof line - n) n += (size_t) w;
            }
        }
        g_msgSeen[i] = idx + 1;
        g_msgVal[i] = val;
    }
    if (n) SayGrouped(line, kGroupMsg, oga::Priority::Normal);
}
// The lines on screen now, for Where Am I; empty when none.
static void MsgShown(char* out, size_t cap)
{
    out[0] = 0;
    uint32_t m = MsgFind();
    if (!m) return;
    size_t n = 0;
    for (int i = 0; i < MSG_SLOT_COUNT; i++) {
        int idx = MsgSlotLine(m, i);
        char t[MSG_TEXT_MAX];
        int32_t v = (int32_t) u32(MsgSlot(m, i) + MSG_SLOT_VALUE);
        if (idx < 0 || !MsgText(m, idx, t, sizeof t, &v)) continue;
        int w = snprintf(out + n, cap - n, "%s%s", n ? " " : "", t);
        if (w > 0 && (size_t) w < cap - n) n += (size_t) w;
    }
}

// ---- Battle banners (addendum 65) ----
// "Bravery Break!", "EX Break!", "Assist Break!", "EX Revenge!", "Assist Lock!", "Assist Fully
// Charged!", "Assist Appears!", "Assist Charged!" and "Assist Change!" pop up over the fighter
// who did it. Their nine lines sit in a second table in the same glyph format, behind the
// handle *(0x089D6A10) + 0x7A8 { count 9, table }. The game files each banner through
// 0x08856D70(list, fighter, handle, line) into a list at *(0x089D4DC8) + 0x69C0: up to six
// 0x20-byte entries from +0x74, the number in use at +0x134. An entry holds the fighter at +0x00,
// the drawn text at +0x04 (0 once it is gone), the handle at +0x18 and the line at +0x1C.
// The three breaks (lines 0 to 2) come about a second before the stage pool empties, so they
// say who was broken there ("You're broken." when the foe broke you, then "Foe EX Break!" for the
// two named kinds) and the pool's own BREAK line stays quiet for that break.
static const uint32_t BAN_LIST_PTR = 0x089D4DC8u, BAN_LIST_OFF = 0x69C0u;
static const uint32_t BAN_HANDLE_OFF = 0x7A8u;            // from *(PDM_FIGHTERS)
static const uint32_t BAN_ENTRIES = 0x74u, BAN_ENTRY_SIZE = 0x20u, BAN_USED = 0x134u;
static const int BAN_MAX = 6, BAN_COUNT = 9;
static const char* const kGroupBanner = "battle-banner";
static uint32_t g_banSeen[BAN_MAX];   // drawn-text word of each entry already spoken, 0 = none

static void BannerReset(void) { for (int i = 0; i < BAN_MAX; i++) g_banSeen[i] = 0; }
// The banner in entry i as "EX Revenge!" or "Foe EX Revenge!"; false when the entry is empty,
// not a banner line, or credits a fighter other than the two in the fight.
static bool BannerText(uint32_t list, uint32_t handle, int i, char* out, size_t cap)
{
    out[0] = 0;
    uint32_t e = list + BAN_ENTRIES + BAN_ENTRY_SIZE * (uint32_t) i;
    if (!u32(e + 4u) || u32(e + 0x18u) != handle) return false;
    uint32_t line = u32(e + 0x1Cu), who = u32(e);
    if (line >= (uint32_t) BAN_COUNT) return false;
    uint32_t own, foe;
    PdmFighters(&own, &foe);
    if (!own || (who != own && who != foe)) return false;
    const char* broke = line <= 2u ? (who == foe ? "You're broken." : "Foe broken.") : nullptr;
    if (line == 0u) { snprintf(out, cap, "%s", broke); return true; }
    char t[MSG_TEXT_MAX];
    if (!MsgText(handle, (int) line, t, sizeof t)) return false;
    snprintf(out, cap, "%s%s%s%s", broke ? broke : "", broke ? " " : "", who == foe ? "Foe " : "", t);
    return true;
}
static bool BannerFind(uint32_t* list, uint32_t* handle)
{
    *list = *handle = 0;
    if (!BattleOverlay()) return false;
    uint32_t l = u32(BAN_LIST_PTR), f = u32(PDM_FIGHTERS);
    if (!RamPtr(l) || !RamPtr(f)) return false;
    uint32_t h = f + BAN_HANDLE_OFF, tbl = u32(h + 4u);
    if (u32(h) != (uint32_t) BAN_COUNT || !RamPtr(tbl) || g_host->read16(g_host->ctx, tbl) != BAN_COUNT) return false;
    *list = l + BAN_LIST_OFF;
    *handle = h;
    return u32(*list + BAN_USED) <= (uint32_t) BAN_MAX;
}
// Each entry's banner is spoken the frame it is drawn; several at once go as one line, in the
// BREAK group when one of them is a break.
static void BannerFrame(void)
{
    uint32_t list, handle;
    if (!BannerFind(&list, &handle)) { BannerReset(); return; }
    int used = (int) u32(list + BAN_USED);
    char line[MSG_TEXT_MAX * 2];
    size_t n = 0;
    line[0] = 0;
    for (int i = 0; i < BAN_MAX; i++) {
        uint32_t e = list + BAN_ENTRIES + BAN_ENTRY_SIZE * (uint32_t) i;
        uint32_t drawn = i < used ? u32(e + 4u) : 0u;
        if (drawn && drawn != g_banSeen[i]) {
            char t[MSG_TEXT_MAX];
            if (BannerText(list, handle, i, t, sizeof t)) {
                if (u32(e + 0x1Cu) <= 2u) g_banBreakQuiet = BAN_BREAK_QUIET_FRAMES;
                int w = snprintf(line + n, sizeof line - n, "%s%s", n ? " " : "", t);
                if (w > 0 && (size_t) w < sizeof line - n) n += (size_t) w;
            }
        }
        g_banSeen[i] = drawn;
    }
    if (n) SayGrouped(line, g_banBreakQuiet == BAN_BREAK_QUIET_FRAMES ? kGroupBreak : kGroupBanner, oga::Priority::Normal);
}

// ---- Results banners (addendum 92) ----
// After a win the strip across the top reads "Flash's Desire ×1 created!", "Received 1 AP.",
// "Obtained 14 gil.", "Received 10 PP." one at a time. The game draws each into a picture, so
// its words are built here the way the game builds them. *(0x089D6854) is the results object
// R: R+0x14 is the handle { 39, table } of the 39 result lines ("Received <13><13> AP." and so
// on), R+0x68 the queue (0 until the first result is filed). The queue holds 128 records of
// 0x40 bytes from +0x24: +0 in use, +4 state (1 waiting, 2 showing), +0xC kind, +0x10 the
// value and +0x14 to +0x1C more, +0x28 the drawn text while it shows, +0x30 the line handle
// (R+0x14), +0x34 the fighter names' and +0x38 the jobs' handles. The overlay's 0x08B1B398
// turns a record into its line: kind 0 to 32 picks the line (kResLine) and its arguments.
// In a line 0x13 takes the next argument as text, 0x1A an item's name, 0x19 an ability's,
// 0x18 an equipment piece's and 0x1D a summon's, each by the number in the next argument.
static const uint32_t RES_ROOT = 0x089D6854u, RES_LINES = 0x14u, RES_QUEUE = 0x68u;
static const uint32_t RES_RECS = 0x24u, RES_REC_SIZE = 0x40u;
static const int RES_REC_COUNT = 128, RES_LINE_COUNT = 39, RES_KINDS = 33;
static const int RES_LINE_TIMES = 28, RES_LINE_BONUS = 29;   // "×" and "Bonus:"
static const char* const kGroupResult = "result";
// Each kind's line and what it is given: J a job (the value, then +0x14.. for more), I the
// value as a name number, N the value as a number, B "Bonus:" (when +0x14 is 1) and the value,
// X the item and "×" with the count at +0x14 (when above 0), C a fighter and the number at
// +0x14, F a fighter alone, - nothing.
struct ResKind { int8_t line; char args; int8_t jobs; };
static const ResKind kResKind[RES_KINDS] = {
    {32,'J',1},{33,'J',1},{34,'J',3},{38,'J',4},{35,'J',1},{36,'J',1},{37,'J',1},{5,'-',0},{6,'I',0},{7,'X',0},
    {21,'I',0},{16,'I',0},{22,'I',0},{17,'I',0},{23,'I',0},{18,'I',0},{24,'I',0},{19,'I',0},{25,'I',0},{20,'I',0},
    {8,'B',0},{9,'I',0},{10,'N',0},{3,'I',0},{11,'B',0},{12,'B',0},{13,'I',0},{14,'I',0},{15,'I',0},{26,'I',0},
    {27,'I',0},{30,'C',0},{31,'F',0},
};
// Name tables: the definitions (sorted by a 16-bit number at +0), their count, the size of
// one and where the name's line number sits, then the names' handle { count, table }.
struct ResNames { uint32_t defs, countAt, size, lineAt, handle; };
static const ResNames kResItem  = { 0x089D72BCu, 0x089D72B8u, 0x44u, 2u, 0x09B49118u };   // 0x1A
static const ResNames kResSkill = { 0x089D7294u, 0x089D7290u, 0x28u, 2u, 0x09B49108u };   // 0x19
static const ResNames kResGear  = { 0x089D740Cu, 0x089D7408u, 0x68u, 2u, 0x09B4E828u };   // 0x18
static const uint32_t RES_SUMMONS = 0x089D773Cu;     // 0x1D: S+0x14 { ?, count, 0x58-byte defs }, names at S+0x18, line at +4
static const uint32_t RES_FIGHTER_MAP = 0x089CC020u; // 35 words: a fighter number's line in the names table
static const int RES_FIGHTERS = 35;
static uint32_t g_resSaid = 0;    // record address of the result spoken, 0 = none
static uint32_t g_resDrawn = 0;   // its drawn-text word
// The growth lines that stay up in the corner beside the banners ("Level increased by 1! (1→2)",
// "Basic stats up!", accessory slots, learned abilities) are a second set: R+0x64 is a block C
// (+0 in use) with 9 objects of 0x44 bytes from C+0x1C. In an object: +0 in use (byte), +8 the
// line, 0 to 4 (-1 empty), +0xC and +0x10 its values, +0x28 the drawn text, +0x38 the line handle
// (R+0x14) and +0x3C C+0xC. Its show routine (0x08B19D2C) fills line 0 with the gain, the old
// and the new level ("%d" each), lines 2 and 4 with +0xC, line 3 with ability +0xC.
static const uint32_t RES_GROWTH = 0x64u, RES_GROWTH_OBJS = 0x1Cu, RES_GROWTH_SIZE = 0x44u;
static const int RES_GROWTH_COUNT = 9, RES_GROWTH_LINES = 5;
static const uint32_t RES_GROWTH_WAIT_MS = 10000u;   // how long a growth line may wait behind the others
static const char* const kGroupGrowth[RES_GROWTH_COUNT] = { "growth0", "growth1", "growth2", "growth3",
    "growth4", "growth5", "growth6", "growth7", "growth8" };
static uint32_t g_growDrawn[RES_GROWTH_COUNT];   // drawn word last spoken per object, 0 = none
static uint32_t g_growSeq[RES_GROWTH_COUNT];     // when it was spoken, for Where Am I's order
static uint32_t g_growNext = 1;

static void ResultReset(void) { g_resSaid = 0; g_resDrawn = 0; }
static void GrowthReset(void)
{
    for (int k = 0; k < RES_GROWTH_COUNT; k++) { g_growDrawn[k] = 0; g_growSeq[k] = 0; }
    g_growNext = 1;
}
static int16_t s16(uint32_t a) { return (int16_t) g_host->read16(g_host->ctx, a); }
// Line idx of a handle's table: the address of its first unit and how many units it has.
static bool TblLineAt(uint32_t tbl, int idx, uint32_t* at, uint32_t* units);
static bool ResLineAt(uint32_t handle, int idx, uint32_t* at, uint32_t* units)
{
    if (!RamPtr(handle) || idx < 0) return false;
    uint32_t tbl = u32(handle + 4u);
    if (!RamPtr(tbl) || (uint32_t) idx >= u32(handle)) return false;
    return TblLineAt(tbl, idx, at, units);
}
// Line idx of a message table itself (no handle in front of it).
static bool TblLineAt(uint32_t tbl, int idx, uint32_t* at, uint32_t* units)
{
    if (!RamPtr(tbl) || idx < 0) return false;
    uint32_t n = g_host->read16(g_host->ctx, tbl);
    if ((uint32_t) idx >= n) return false;
    uint32_t off = g_host->read16(g_host->ctx, tbl + 2u + 2u * (uint32_t) idx);
    if (off <= n) return false;
    uint32_t a = tbl + 2u * off, u = g_host->read16(g_host->ctx, a) / 2u;
    if (!u || u > 256u) return false;
    *at = a + 2u; *units = u;
    return true;
}
static bool ResPut(char* out, size_t* n, size_t cap, uint32_t ch)
{
    if (ch == 0xD7u) return ResPut(out, n, cap, ' ') && PutUtf8(out, n, cap, 'x');   // "×1": the count's times sign
    else if (ch == '\n' || ch == 0x3000u) ch = ' ';
    else if (ch >= 0xFF01u && ch <= 0xFF5Eu) ch = ch - 0xFF01u + 0x21u;
    else if (ch == 0x2192u) { const char* t = " to "; for (; *t; t++) if (!PutUtf8(out, n, cap, (uint8_t) *t)) return false; return true; }
    else if (ch < 0x20u || (ch >= 0xD800u && ch <= 0xDFFFu)) return true;
    if (ch == ' ' && (!*n || out[*n - 1] == ' ')) return true;
    if (ch == ':' && *n && out[*n - 1] == ' ') (*n)--;   // "for <icon>: X" with the icon left out
    return PutUtf8(out, n, cap, ch);
}
// A plain name line (no arguments) appended to out.
static bool ResPlainAt(uint32_t a, uint32_t units, char* out, size_t* n, size_t cap);
static bool ResPlain(uint32_t handle, int idx, char* out, size_t* n, size_t cap)
{
    uint32_t a, units;
    return ResLineAt(handle, idx, &a, &units) && ResPlainAt(a, units, out, n, cap);
}
static bool ResPlainAt(uint32_t a, uint32_t units, char* out, size_t* n, size_t cap)
{
    size_t before = *n;
    for (uint32_t k = 0; k < units; k++) {
        uint32_t ch = g_host->read16(g_host->ctx, a + 2u * k);
        if (!ch) break;
        if (ch == 0x10u) { k += 2; continue; }
        if (ch == 0x11u || ch == 0x1Eu) { k += 1; continue; }
        if (!ResPut(out, n, cap, ch)) return false;
    }
    return *n > before;
}
// ---- Which character an assist is (addendum 102) ----
// Every fighter object, the assists included, names its model at +0x4CC: "p_gst130" for
// Lightning and "p_nin200_a" for her assist Kuja. The battle overlay lists each fighter number's
// model code in 8-byte entries at 0x08AFB7F8 (1 "one100", the Warrior of Light, through 33), and
// the results object keeps the fighters' names, resident in a fight too: the handle at R+0x24
// (63 lines) and the 35-word map above giving each number's line.
static const uint32_t AS_MODEL = 0x4CCu, AS_CODES = 0x08AFB7F8u, RES_NAMES = 0x24u;
static const uint32_t AS_CODE_LEN = 6u;
static void AsWho(uint32_t a, char* out, size_t cap)
{
    out[0] = 0;
    uint32_t root = u32(RES_ROOT);
    if (!PdmHeap(root)) return;   // a is the assist AsSlot found
    char m[2 + AS_CODE_LEN + 1];   // "p_", the code, then the end or "_a"
    for (uint32_t i = 0; i < sizeof m; i++) m[i] = (char) g_host->read8(g_host->ctx, a + AS_MODEL + i);
    if (m[0] != 'p' || m[1] != '_' || (m[sizeof m - 1] != 0 && m[sizeof m - 1] != '_')) return;
    for (uint32_t i = 2; i < sizeof m - 1; i++) if (!m[i]) return;
    for (uint32_t f = 1; f < (uint32_t) RES_FIGHTERS; f++) {
        uint32_t e = AS_CODES + 8u * f, i = 0;
        while (i < AS_CODE_LEN && (char) g_host->read8(g_host->ctx, e + i) == m[2 + i]) i++;
        if (i < AS_CODE_LEN || g_host->read8(g_host->ctx, e + AS_CODE_LEN) != 0) continue;
        char name[48];
        size_t n = 0;
        if (ResPlain(root + RES_NAMES, (int32_t) u32(RES_FIGHTER_MAP + 4u * f), name, &n, sizeof name)) {
            name[n] = 0;
            snprintf(out, cap, " %s,", name);
        }
        return;
    }
}
// Definition number id in a sorted table: its address, 0 when not found.
static uint32_t ResDef(const ResNames& t, int32_t id)
{
    uint32_t defs = u32(t.defs), cnt = u32(u32(t.countAt) + 8u);
    if (!RamPtr(defs) || !RamPtr(u32(t.countAt)) || cnt > 4096u || id < 0 || id > 0x7FFF) return 0;
    uint32_t lo = 0, hi = cnt;
    while (lo < hi) {
        uint32_t mid = (lo + hi) / 2u, d = defs + t.size * mid;
        int32_t k = s16(d);
        if (k == id) return d;
        if (k < id) lo = mid + 1u; else hi = mid;
    }
    return 0;
}
// The name of definition number id in a sorted table.
static bool ResNamed(const ResNames& t, int32_t id, char* out, size_t* n, size_t cap)
{
    uint32_t d = ResDef(t, id);
    return d && ResPlain(t.handle, s16(d + t.lineAt), out, n, cap);
}
static bool ResSummon(int32_t id, char* out, size_t* n, size_t cap)
{
    uint32_t s = u32(RES_SUMMONS);
    if (!RamPtr(s)) return false;
    uint32_t t = u32(s + 0x14u), cnt = RamPtr(t) ? u32(t + 4u) : 0u;
    if (cnt > 1024u) return false;
    for (uint32_t i = 0; i < cnt; i++) {
        uint32_t d = t + 8u + 0x58u * i;
        if (s16(d) == id) return ResPlain(s + 0x18u, (int) g_host->read16(g_host->ctx, d + 4u), out, n, cap);
    }
    return false;
}
// One argument: text (a line of the results table, a name table or a number) or a name number.
struct ResArg { int kind; int32_t v; uint32_t handle; };   // kind 0 number as text, 1 name number, 2 line of handle, 3 empty, 4 line of a table (handle is the table)
static bool ResArgText(const ResArg& g, char* out, size_t* n, size_t cap)
{
    if (g.kind == 3) return true;
    if (g.kind == 4) {
        uint32_t at, units;
        return TblLineAt(g.handle, g.v, &at, &units) && ResPlainAt(at, units, out, n, cap);
    }
    if (g.kind == 2) {   // "Bonus:" runs straight into the number on screen
        if (!ResPlain(g.handle, g.v, out, n, cap)) return false;
        return out[*n - 1] != ':' || PutUtf8(out, n, cap, ' ');
    }
    char v[16];
    snprintf(v, sizeof v, "%d", (int) g.v);
    for (const char* c = v; *c; c++) if (!ResPut(out, n, cap, (uint8_t) *c)) return false;
    return true;
}
static bool ResRender(uint32_t lines, int line, const ResArg* a, int na, char* out, size_t cap);
// The words of the result in record r, as the game draws them; false when any part is missing.
static bool ResText(uint32_t r, char* out, size_t cap)
{
    out[0] = 0;
    uint32_t kind = u32(r + 0xCu), lines = u32(r + 0x30u);
    if (kind >= (uint32_t) RES_KINDS) return false;
    const ResKind& k = kResKind[kind];
    int32_t v = (int32_t) u32(r + 0x10u), x = (int32_t) u32(r + 0x14u);
    ResArg a[4];
    int na = 0;
    switch (k.args) {
    case 'J': for (int j = 0; j < k.jobs; j++) a[na++] = { 2, (int32_t) u32(r + 0x10u + 4u * (uint32_t) j), u32(r + 0x38u) }; break;
    case 'I': a[na++] = { 1, v, 0 }; break;
    case 'N': a[na++] = { 0, v, 0 }; break;
    case 'B': a[na++] = x == 1 ? ResArg{ 2, RES_LINE_BONUS, lines } : ResArg{ 3, 0, 0 }; a[na++] = { 0, v, 0 }; break;
    case 'X': a[na++] = { 1, v, 0 };
              if (x > 0) { a[na++] = { 2, RES_LINE_TIMES, lines }; a[na++] = { 0, x, 0 }; }
              else { a[na++] = { 3, 0, 0 }; a[na++] = { 3, 0, 0 }; }
              break;
    case 'C': case 'F': {
        int32_t f = v >= 0 && v < RES_FIGHTERS ? (int32_t) u32(RES_FIGHTER_MAP + 4u * (uint32_t) v) : (int32_t) u32(RES_FIGHTER_MAP);
        a[na++] = { 2, f, u32(r + 0x34u) };
        if (k.args == 'C') a[na++] = { 0, x, 0 };
        break;
    }
    default: break;
    }
    return ResRender(lines, k.line, a, na, out, cap);
}
// The game's line `line` of the results table with its arguments filled in.
static bool ResRenderAt(uint32_t at, uint32_t units, const ResArg* a, int na, char* out, size_t cap);
static bool ResRender(uint32_t lines, int line, const ResArg* a, int na, char* out, size_t cap)
{
    out[0] = 0;
    uint32_t at, units;
    return ResLineAt(lines, line, &at, &units) && ResRenderAt(at, units, a, na, out, cap);
}
// The same for line `line` of a message table (no handle in front of it).
static bool TblRender(uint32_t tbl, int line, const ResArg* a, int na, char* out, size_t cap)
{
    out[0] = 0;
    uint32_t at, units;
    return TblLineAt(tbl, line, &at, &units) && ResRenderAt(at, units, a, na, out, cap);
}
static bool ResRenderAt(uint32_t at, uint32_t units, const ResArg* a, int na, char* out, size_t cap)
{
    out[0] = 0;
    size_t n = 0;
    int next = 0;
    for (uint32_t i = 0; i < units; i++) {
        uint32_t ch = g_host->read16(g_host->ctx, at + 2u * i);
        if (!ch) break;
        if (ch == 0x10u) { i += 2; continue; }
        if (ch == 0x11u || ch == 0x1Eu) { i += 1; continue; }   // a style letter or an icon and its code
        if (ch == 0x13u || ch == 0x18u || ch == 0x19u || ch == 0x1Au || ch == 0x1Du) {
            if (next >= na) return false;
            const ResArg& g = a[next++];
            bool ok;
            if (ch == 0x13u) ok = g.kind != 1 && ResArgText(g, out, &n, cap);
            else if (g.kind != 1) ok = false;
            else if (ch == 0x1Au) ok = ResNamed(kResItem, g.v, out, &n, cap);
            else if (ch == 0x19u) ok = ResNamed(kResSkill, g.v, out, &n, cap);
            else if (ch == 0x18u) ok = ResNamed(kResGear, g.v, out, &n, cap);
            else ok = ResSummon(g.v, out, &n, cap);
            if (!ok) return false;
            continue;
        }
        if (!ResPut(out, &n, cap, ch)) return false;
    }
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
    return n > 0;
}
// The record now showing, or 0.
static uint32_t ResShowing(void)
{
    uint32_t root = u32(RES_ROOT);
    if (!RamPtr(root)) return 0;
    uint32_t lines = root + RES_LINES, q = u32(root + RES_QUEUE);
    if (!RamPtr(q) || u32(lines) != (uint32_t) RES_LINE_COUNT || !RamPtr(u32(lines + 4u))) return 0;
    for (int i = 0; i < RES_REC_COUNT; i++) {
        uint32_t r = q + RES_RECS + RES_REC_SIZE * (uint32_t) i;
        if ((u32(r) & 0xFFu) && u32(r + 4u) == 2u && u32(r + 0x28u) && u32(r + 0x30u) == lines) return r;
    }
    return 0;
}
// Each result is spoken once, when it starts to show.
static void ResultFrame(void)
{
    uint32_t r = ResShowing();
    if (!r) { ResultReset(); return; }
    uint32_t drawn = u32(r + 0x28u);
    if (r == g_resSaid && drawn == g_resDrawn) return;
    g_resSaid = r; g_resDrawn = drawn;
    char t[192];
    if (ResText(r, t, sizeof t)) SayGrouped(t, kGroupResult, oga::Priority::Normal);
}
// Growth object k when it is up and checks out, else 0; *lines gets the line handle.
static uint32_t GrowthObj(int k, uint32_t* lines)
{
    uint32_t root = u32(RES_ROOT);
    if (!RamPtr(root)) return 0;
    *lines = root + RES_LINES;
    uint32_t c = u32(root + RES_GROWTH);
    if (!RamPtr(c) || !(u32(c) & 0xFFu)) return 0;
    if (u32(*lines) != (uint32_t) RES_LINE_COUNT || !RamPtr(u32(*lines + 4u))) return 0;
    uint32_t o = c + RES_GROWTH_OBJS + RES_GROWTH_SIZE * (uint32_t) k;
    if (!(u32(o) & 0xFFu) || u32(o + 8u) >= (uint32_t) RES_GROWTH_LINES || !u32(o + 0x28u)) return 0;
    if (u32(o + 0x38u) != *lines || u32(o + 0x3Cu) != c + 0xCu) return 0;
    return o;
}
static bool GrowthText(uint32_t o, uint32_t lines, char* out, size_t cap)
{
    int line = (int) u32(o + 8u);
    int32_t v = (int32_t) u32(o + 0xCu), w = (int32_t) u32(o + 0x10u);
    ResArg a[3];
    int na = 0;
    switch (line) {
    case 0: a[na++] = { 0, w - v, 0 }; a[na++] = { 0, v, 0 }; a[na++] = { 0, w, 0 }; break;
    case 2: case 4: a[na++] = { 0, v, 0 }; break;
    case 3: a[na++] = { 1, v, 0 }; break;
    default: break;
    }
    return ResRender(lines, line, a, na, out, cap);
}
static void GrowthFrame(void)
{
    for (int k = 0; k < RES_GROWTH_COUNT; k++) {
        uint32_t lines, o = GrowthObj(k, &lines);
        if (!o) { g_growDrawn[k] = 0; g_growSeq[k] = 0; continue; }
        uint32_t drawn = u32(o + 0x28u);
        if (drawn == g_growDrawn[k]) continue;
        g_growDrawn[k] = drawn;
        g_growSeq[k] = g_growNext++;
        char t[160];
        if (!GrowthText(o, lines, t, sizeof t)) continue;
        // They come up a few frames apart and stay up, so each waits its turn behind the others.
        if (g_host->announce_q)
            oga::announce(g_host->announce_q, oga::Announcement{t, oga::Priority::Normal, kGroupGrowth[k], nullptr, RES_GROWTH_WAIT_MS, 0, -1}, g_host->now_ms);
        else SayGrouped(t, kGroupGrowth[k], oga::Priority::Normal);
    }
}
// Where Am I: the banner on show, then the growth lines in the order they came up.
static bool SayResult(oga::Priority pri)
{
    char all[640];
    size_t n = 0;
    all[0] = 0;
    uint32_t r = ResShowing();
    char t[192];
    if (r && ResText(r, t, sizeof t)) n += (size_t) snprintf(all + n, sizeof all - n, "%s", t);
    bool used[RES_GROWTH_COUNT] = {};
    for (;;) {
        int best = -1;
        for (int k = 0; k < RES_GROWTH_COUNT; k++)
            if (!used[k] && g_growSeq[k] && (best < 0 || g_growSeq[k] < g_growSeq[best])) best = k;
        if (best < 0) break;
        used[best] = true;
        uint32_t lines, o = GrowthObj(best, &lines);
        if (!o || !GrowthText(o, lines, t, sizeof t)) continue;
        if (n < sizeof all) n += (size_t) snprintf(all + n, sizeof all - n, "%s%s", n ? " " : "", t);
    }
    if (!all[0]) return false;
    SayGrouped(all, kGroupResult, pri);
    return true;
}

// ---- Tutorial pages (addendum 67) ----
// The picture pages between lessons ("Fill the EX Gauge and enter EX Mode!", Cross: Next) are
// pictures with their words drawn in: menu/EN/tutorial/tutorial_NN.gim, 63 of them, and no
// text for them exists in memory. The words below were read off those pictures.
// The page screen: *(0x08B86C64) is the screen (class 0x08AFB520, null outside the pages);
// screen+0x28 is the page set: +0x24 pictures loaded (1..3), +0x28 the page showing,
// +0x30.. the record keys and +0x3C how many, +0x44 a byte set once the pictures load.
// A record (16 bytes, sorted by key) in the table at *(0x089D77FC), count at
// *(*(0x089D77F8)+8), holds the key at +0 and up to three picture numbers at +8 (-1 unused):
// the loader walks the records in order and loads at most three pictures (0x08AF756C).
static const uint32_t TUT_ROOT = 0x08B86C64u, TUT_SCREEN_CLASS = 0x08AFB520u, TUT_SET = 0x28u;
static const uint32_t TUT_REC_TABLE = 0x089D77FCu, TUT_REC_COUNT = 0x089D77F8u;
static const int TUT_PAGES = 63;
static const char* const kTutPages[TUT_PAGES + 1] = {
    nullptr,
    "Bravery attacks: use Circle to steal bravery! Pressing Circle will steal your opponent's bravery (attack strength)! Beware! Circle attacks won't take away any HP!", // 01
    "HP attacks: use Square to deal damage! Deal HP damage equivalent to your bravery! Hit with Square!", // 02
    "Boost strength with a Bravery Break! Knock your opponent's bravery to 0 to give yours a boost! Grab bravery with Circle, then deal damage with Square!", // 03
    "Gain experience through HP damage! Deal damage to your opponent and gain experience! Meeting certain conditions gives EXP bonuses!", // 04
    "Fill the EX Gauge and enter EX Mode! Collect EX Cores and EX Force to fill your EX Gauge! When your EX Gauge reaches max, press R and Square to enter EX Mode!", // 05
    "The ultimate technique: EX Burst! Connect with a Square HP attack while in EX Mode, and this mark will appear. Pressing Square will launch a supermove: EX Burst! Not ready? Cancel by pressing Circle.", // 06
    "Special accessories help give you an advantage! Equip booster accessories in battle and, when conditions are met, the effectiveness of basic accessories is increased!", // 07
    "Whiz around with Quickmove! Press Triangle when you see a Quickmove indicator! This will send you speeding across the stage!", // 08
    "Don't be Banished! If you fall into a Banish Trap, it will sap your bravery! Press Cross to escape!", // 09
    "Switch up your attacks! Use the analog stick and Circle to perform different moves! Analog stick towards enemy plus Circle, or analog stick away from enemy plus Circle. This will only work while you are locked onto your opponent!", // 10
    "HP attacks leave you vulnerable to Break! Connect with a Square HP attack and bravery falls to 0, then automatically restores to base bravery! Watch out for Break while bravery is replenishing! The more HP damage is dealt, the slower bravery will replenish.", // 11
    "Aim for the Wall Rush! Slam opponents into walls to inflict major damage! However, you can't land a killing blow this way!", // 12
    "Get close with Air Dash! Press Triangle while Quickmoving to dash towards your foe! You move faster than when performing a Free Air Dash!", // 13
    "While in EX Mode, you get special bonuses! These effects differ by character, such as Job Change, Trance or Equip Ultima Weapon. For details, check the EX Mode tab in the Customization menu!", // 14
    "Chase after the opponent! Press Cross to chase after the opponent! Press Circle to knock an opponent away and chase after them again! Use Up or Down on the analog stick plus Circle to change direction. Press Square to inflict HP damage! Be warned, the input time is very short!", // 15
    "When chased, press Cross to dodge! Read your opponent's moves, then press Cross to dodge! If it's a Circle attack, quickly press Cross! If it's a Square attack, wait and press Cross! You can move left and right with the analog stick!", // 16
    "Evade enemy blows! Dodge hits with R and Cross! With the analog stick: up to jump over, left or right to roll, down to backstep. You can only decide how to dodge while on the ground!", // 17
    "Block enemy blows! Block hits with R! Successful blocks will cause opponents to stagger!", // 18
    "Use EX Revenge to your advantage! Press R and Square when your EX Gauge is full to activate EX Revenge when taking damage! Time slows down to give you a chance to attack! But this completely depletes your EX Gauge!", // 19
    "Destroy enemies' defenses with Defense Crush! Use an attack that inflicts Defense Crush on enemies that are blocking! Once their defenses are crushed, you can deal damage at will! Many close-range Square attacks will inflict Defense Crush!", // 20
    "Use critical hits to put foes in critical condition! Every so often, you'll perform a hit that deals several times the normal bravery damage: a critical hit. Various conditions set this off: EX Mode, a successful block, or recovering bravery. While recovering bravery, you will always score a critical hit. Don't hesitate, go for it!", // 21
    "Stage info: Final Fantasy 1, Old Chaos Shrine, Omega. Bravery is sapped, so maintain constant vigilance! Stage Bravery increases as player bravery is drained.", // 22
    "Stage info: Final Fantasy 2, Pandaemonium, Omega. Keep track of the safe areas! Blue bricks are normal, red bricks are dangerous, gray stones are safe. Stage Bravery increases when players are hit by spikes.", // 23
    "Stage info: Final Fantasy 3, World of Darkness, Omega. When darkness gathers, the world will change form depending on the distance from your foe! In near darkness, stage bravery rises the closer you are to the foe. In far darkness, stage bravery rises the farther you are from the foe.", // 24
    "Stage info: Final Fantasy 4, Lunar Subterrane, Omega. Try to destroy things in the stage! Stage Bravery rises when the environment is destroyed, with bonuses for chained destruction.", // 25
    "Stage info: Final Fantasy 5, The Rift, Omega. Change your strategy as the stage itself changes form! Stage Bravery increases when the stage changes form.", // 26
    "Stage info: Final Fantasy 6, Kefka's Tower, Omega. Knock foes into bursts of Magitek steam to send them flying! Stage Bravery increases when Magitek steam blows.", // 27
    "Stage info: Final Fantasy 7, Planet's Core, Omega. Don't lose your head when the stage undergoes radical changes! Stage Bravery continuously increases after stage changes.", // 28
    "Stage info: Final Fantasy 8, Ultimecia's Castle, Omega. Time Compression has begun. Let luck be your guide! Gears deal damage! Destroyed things reappear! Stage Bravery randomly changes during time compression.", // 29
    "Stage info: Final Fantasy 9, Crystal World, Omega. Build up stage bravery by letting more and more crystals appear! Crystals appear in set areas! They reappear once destroyed! Stage Bravery rises when crystals appear.", // 30
    "Stage info: Final Fantasy 10, Dream's End, Omega. There's no holding back. It's time for an all-out battle! Stage Bravery rises along with connecting attacks.", // 31
    "Stage info: Order's Sanctuary, Omega. Boons are granted based on your bravery! Test your might! Stage Bravery is equivalent to your bravery when you inflict Break.", // 32
    "Stage info: Edge of Madness, Omega. The world of chaos! Predict the right time to Break! Stage Bravery chaotically rises and falls.", // 33
    "Get close to opponents with Free Air Dash! Press R and Triangle to speed towards foes!", // 34
    "Defend against EX Bursts! When victim to a foe's EX Burst, repeatedly tap Circle to fill the gauge and boost your defense. But look out: fill the gauge too high and your defense will suffer!", // 35
    "Kick it old-school with command battles! Select a command to have your character act automatically! The commands are Move with Triangle, Fight with Circle, Finisher with Square and Defend with Cross. Press L and R to toggle between commands!", // 36
    "Fleeing is an important part of strategy! While attacking, hold L and R to Flee! Put some distance between you and the foe to rethink strategy!", // 37
    "Rule sets: Chaos Judgment. Invitation to Destruction: when opponents are slow to decide the battle, their critical hit rate and damage dealt is increased! Coward's Punishment: when a player refrains from attacking for too long, his movements are halted for a short time!", // 38
    "Rule sets: Cosmos Judgment. Merciful Touch: when near death with much less HP than one's opponent, the EX Gauge is completely filled! Divine Protection: activates when your foe enters EX Mode and your bravery is below your base bravery! Assist Gauge does not reset!", // 39
    "Take advantage of stage bravery! Each stage has its own bravery. It is obtained by inflicting Break. Omega stages have additional obstacles! These obstacles change along with stage bravery! Learn the features of each stage to gain maximum stage bravery!", // 40
    "Use L to switch Lock-On targets! Lock-On target changes with each tap: opponent, opponent's assist, EX Core, then free camera. Equip Assist Lock On and EX Core Lock On as Abilities!", // 41
    "Call forth an Assist Character! The Assist Gauge fills as you land bravery attacks! It still fills slightly even if you miss! Caution: the gauge gradually depletes over time!", // 42
    "Press L and Circle for a Bravery Assist Attack! Press L and Circle when you have one block to use a Bravery Assist Attack!", // 43
    "Press L and Square for an HP Assist Attack! Press L and Square when you have two blocks to use an HP Assist Attack!", // 44
    "Go for broke: Assist Charge! Take risks to fill your Assist Gauge at once! Counter a bravery attack when you're near Break: one block of the Assist Gauge filled! Counter an HP attack when you're near death: Assist Gauge is fully charged!", // 45
    "Watch out for an Assist Lock! The Assist Gauge becomes locked if an Assist Character is attacked! An Assist Lock renders the Assist Gauge useless for a set time!", // 46
    "Team Up! Wall Rush Combo. An opponent is normally invincible during wall rushes. But, attack to knock them into the wall, then attack with an Assist Character for combo damage! Combos in the reverse order can work too!", // 47
    "Team Up! Chase Combo. When an assist attack connects and a Cross appears, press Cross for a chase combo! Quickly get behind your opponent! Apply the pressure with quick attacks!", // 48
    "Escape a beating with Assist Change! Summon an Assist Character while receiving damage to trigger Assist Change! Although you can't attack, you'll get out of a combo! Get out of a bind!", // 49
    "Switch between the Assist Change types! There are 2 types of Assist Change! Assist Change level 1: press L and Circle to activate. 1 block consumed, and it always triggers Assist Lock. Assist Change level 2: press L and Square to activate. The gauge is completely consumed, and it guards against attacks.", // 50
    "Create an opening with Assist Break! Activate this by attacking an opponent's Assist Character while in EX mode! Your opponent will be in Assist Lock status and you'll receive stage bravery!", // 51
    "Stun an opponent with EX Break! Attack an opponent in EX Mode with an assist attack to activate EX Break! Your opponent's EX Mode will end, and you will receive stage bravery!", // 52
    "Stage info: Final Fantasy 11, Empyreal Paradox, Omega. Beware of the bravery-consuming mothercrystal! Stage Bravery: more bravery is drained with proximity to the mothercrystal.", // 53
    "Stage info: Final Fantasy 12, Sky Fortress Bahamut, Omega. Be careful of the wailing winds! Fight with both feet on the ground! Bravery depletes when you are blown into the air! Stage Bravery increases while both feet are on the ground.", // 54
    "Stage info: Final Fantasy 13, Orphan's Cradle, Omega. Use the moving platforms to your advantage! Stage Bravery increases when platforms are present.", // 55
    "Keep an eye out for battle information! Various information that will aid you in battle will be displayed as battle information in the upper left corner! Keep an eye on this while you're still getting the hang of things!", // 56
    "RPG Mode: Steal bravery by selecting Fight! Press Circle to select Fight and use a bravery attack! Attack your opponent to steal their bravery! The character will get in range for an attack! Pressing Circle will not inflict HP damage, so be careful!", // 57
    "RPG Mode: Deal massive damage with Finisher! Press Square to select Finisher and use an HP attack! Your bravery determines how much HP damage is inflicted! Press Square to deal damage! As with Fight, the character will automatically approach an enemy!", // 58
    "RPG Mode: Charge up the EX Gauge and enter EX mode! Select Move to grab an EX Core and charge your EX Gauge! When your EX Gauge reaches max, press R to scroll through commands and press Square to enter EX Mode!", // 59
    "RPG Mode: Select Move to see what your opponent is up to! Press Triangle to use Move and keep your distance! Take the initiative when an EX Core appears!", // 60
    "RPG Mode: Deflect an attack with Defend and go in for a counter! Press Cross to use Defend to block or dodge an attack! It is vital to Defend frequently in RPG Mode!", // 61
    "RPG Mode: Go for a bravery break to increase your power! Stealing all of your opponent's bravery will greatly increase your bravery! Use Fight to steal bravery and Finisher to deal damage!", // 62
    "Rule sets: Cosmos Judgment, part 2. Retribution's Path: activated at Break when near death at one blow! Summon is restored!", // 63
};
static const char* const kGroupTutorial = "tutorial";
static int g_tutSaid = -1;       // picture number last spoken, -1 none
static uint32_t g_tutSet = 0;    // the page set it belongs to
static int TutRecordPicture(uint32_t key, int slot)
{
    uint32_t tbl = u32(TUT_REC_TABLE), hdr = u32(TUT_REC_COUNT);
    if (!PdmHeap(tbl) || !PdmHeap(hdr)) return -1;
    uint32_t n = u32(hdr + 8u);
    if (n == 0 || n > 256) return -1;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t e = tbl + 16u * i;
        if (g_host->read16(g_host->ctx, e) != key) continue;
        int pic = (int16_t) g_host->read16(g_host->ctx, e + 8u + 2u * (uint32_t) slot);
        return pic;
    }
    return -2;   // no such record
}
// The picture number on show, 0 when no tutorial page is up. *set gets the page set.
static int TutPicture(uint32_t* set)
{
    *set = 0;
    if (!BattleOverlay()) return 0;
    uint32_t s = u32(TUT_ROOT);
    if (!PdmHeap(s) || u32(s) != TUT_SCREEN_CLASS) return 0;
    uint32_t t = u32(s + TUT_SET);
    if (!PdmHeap(t) || g_host->read8(g_host->ctx, t + 0x44u) != 1u) return 0;
    int loaded = (int) u32(t + 0x24u), page = (int) u32(t + 0x28u), recs = (int) u32(t + 0x3Cu);
    if (loaded < 1 || loaded > 3 || page < 0 || page >= loaded || recs < 1 || recs > 3) return 0;
    int k = 0;
    for (int r = 0; r < recs; r++) {
        uint32_t key = u32(t + 0x30u + 4u * (uint32_t) r);
        if (key > 0xFFFFu) return 0;
        for (int sl = 0; sl < 3 && k < 3; sl++) {
            int pic = TutRecordPicture(key, sl);
            if (pic == -2) return 0;
            if (pic < 0) continue;
            if (k == page) { *set = t; return (pic >= 1 && pic <= TUT_PAGES) ? pic : 0; }
            k++;
        }
    }
    return 0;
}
static bool SayTutorial(oga::Priority pri)
{
    uint32_t set;
    int pic = TutPicture(&set);
    if (pic <= 0) return false;
    char line[512];
    snprintf(line, sizeof line, "%s Cross for next.", kTutPages[pic]);
    SayGrouped(line, kGroupTutorial, pri);
    return true;
}
static void TutFrame(void)
{
    uint32_t set;
    int pic = TutPicture(&set);
    if (pic <= 0) { g_tutSaid = -1; g_tutSet = 0; return; }
    if (pic == g_tutSaid && set == g_tutSet) return;
    g_tutSaid = pic; g_tutSet = set;
    SayTutorial(oga::Priority::Normal);
}
static void TutReset(void) { g_tutSaid = -1; g_tutSet = 0; }

// ---- Fight end and the winner's line (addendum 68) ----
// When a fight is decided the HUD goes away and the screen shows VICTORY! (a picture), then
// a voiced line in a subtitle ("What'd you expect?"); both were silent.
// *(0x08B0CF20) (battle overlay data) is the battle's end object R, alive through the fight:
// R+0xA4 is -1 while the fight runs and then the result (0x3F or 0x40 won, 0x41 lost), and
// byte R+0xA8 is 1 when you won, 0 when you lost (both written by 0x08B097D0 from the
// winner check at 0x08B09D88). R+0xD4 then points at the voice record picked for the line
// (name "li_battle_110", the line's key as s16 at +0x10), and R+0x388C is the subtitle:
// +4 its text object, set while the line is on screen (0x08B1209C).
// The key is looked up in the voice line table at 0x09B6C2B0 { count, data }: data starts
// "FOF4", word 2+key times 4 is the line's offset, and there a u32 byte length and the
// UTF-16 text follow (0x0887AD78, 0x0887A800).
static const uint32_t END_ROOT = 0x08B0CF20u, END_CODE = 0xA4u, END_WON = 0xA8u, END_REC = 0xD4u;
static const uint32_t END_SUB = 0x388Cu, VOICE_TABLE = 0x09B6C2B0u, VOICE_MAGIC = 0x3446464Fu;
static const char* const kGroupEnd = "battle-end";
static int g_endSaid = -1;          // result spoken this fight: -1 none, 1 won, 0 lost
static uint32_t g_endLine = 0;      // subtitle text object last spoken
// Armed once the fight is seen running (result -1). Without it the last fight's result, still in
// memory while the next fight loads, would be said again (heard on the disc before tutorial fight 3).
static bool g_endArmed = false;
static bool VoiceLineText(int key, char* out, size_t cap)
{
    out[0] = 0;
    uint32_t count = u32(VOICE_TABLE), data = u32(VOICE_TABLE + 4u);
    if (!PdmHeap(data) || u32(data) != VOICE_MAGIC || key < 0 || count > 0x10000u || (uint32_t) key >= count)
        return false;
    uint32_t off = u32(data + 8u + 4u * (uint32_t) key) * 4u;
    if (!off || off > 0x01000000u) return false;
    uint32_t a = data + off, units = u32(a) / 2u;
    if (!units || units > 512u) return false;
    size_t n = 0;
    for (uint32_t i = 0; i < units; i++) {
        uint32_t ch = g_host->read16(g_host->ctx, a + 4u + 2u * i);
        if (ch == 0) break;
        if (ch == '\n' || ch == 0x3000) ch = ' ';
        else if (ch >= 0xFF01 && ch <= 0xFF5E) ch = ch - 0xFF01 + 0x21;
        else if (ch < 0x20 || ch == 0x7F || (ch >= 0xD800 && ch <= 0xDFFF)) continue;
        if (ch == ' ' && (n == 0 || out[n - 1] == ' ')) continue;
        if (!PutUtf8(out, &n, cap, ch)) break;
    }
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
    return n > 0;
}
static uint32_t EndRoot(void)
{
    if (!BattleOverlay()) return 0;
    uint32_t r = u32(END_ROOT);
    return (PdmHeap(r) && PdmHeap(u32(r))) ? r : 0;
}
// 1 won, 0 lost, -1 not decided (or no fight).
static int EndResult(uint32_t r)
{
    if (!r) return -1;
    uint32_t code = u32(r + END_CODE);
    uint8_t won = g_host->read8(g_host->ctx, r + END_WON);
    if ((code == 0x3Fu || code == 0x40u) && won == 1u) return 1;
    if (code == 0x41u && won == 0u) return 0;
    return -1;
}
// The winner's line while its subtitle is up; false otherwise.
static bool EndLineText(uint32_t r, char* out, size_t cap)
{
    out[0] = 0;
    if (!r || !u32(r + END_SUB + 4u)) return false;
    uint32_t rec = u32(r + END_REC);
    if (!PdmHeap(rec)) return false;
    return VoiceLineText((int16_t) g_host->read16(g_host->ctx, rec + 0x10u), out, cap);
}
static void EndFrame(void)
{
    uint32_t r = EndRoot();
    if (!r) { g_endArmed = false; g_endSaid = -1; g_endLine = 0; return; }
    if (u32(r + END_CODE) == 0xFFFFFFFFu) { g_endArmed = true; g_endSaid = -1; g_endLine = 0; return; }
    if (!g_endArmed) return;
    int res = EndResult(r);
    if (res >= 0 && res != g_endSaid) {
        g_endSaid = res;
        SayGrouped(res ? "Victory!" : "Defeat.", kGroupEnd, oga::Priority::High);
    }
    uint32_t sub = u32(r + END_SUB + 4u);
    if (!sub) { g_endLine = 0; return; }
    if (sub == g_endLine) return;
    char line[512];
    if (EndLineText(r, line, sizeof line)) { g_endLine = sub; SayGrouped(line, kGroupEnd, oga::Priority::Normal); }
}
static bool SayFightEnd(oga::Priority pri)
{
    uint32_t r = EndRoot();
    int res = g_endArmed ? EndResult(r) : -1;
    if (res < 0) return false;
    char line[600], q[512];
    snprintf(line, sizeof line, "%s%s%s", res ? "Victory!" : "Defeat.", EndLineText(r, q, sizeof q) ? " " : "", q);
    SayGrouped(line, kGroupEnd, pri);
    return true;
}
static void EndReset(void) { g_endSaid = -1; g_endLine = 0; g_endArmed = false; }

// ---- Lines before a fight (addendum 69) ----
// Before a fight the fighters can speak a voiced line with a subtitle ("Some things in life you
// just do."), which was silent. *(0x08B11E28) (battle overlay data) is the battle's line
// object Y: its subtitle at Y+0xA0 has the same layout as the one after a fight (+4 its text
// object, whose +4 is the line's length in characters; +0x18 is 1 while it shows). The line
// comes from an event command (opcode 0xD, word 2 = which line): the runner is
// *(*(Y+0x90)+0x10), its +4 the command running (cleared while it waits, so the line is
// caught as it appears). Line i's voice record is *(Y+0x78+16*i), i 0 or 1, the key as s16
// at +0x10 (0x08B11334). The line's length must match the text object's, and when the
// command is gone the one record whose line has that length is taken.
static const uint32_t PRE_ROOT = 0x08B11E28u, PRE_SUB = 0xA0u, PRE_RUNNER = 0x90u, PRE_RECS = 0x78u;
static const uint32_t PRE_OP_LINE = 0xDu;
static uint32_t g_preSaidText = 0;   // text object of the line last spoken, 0 none
static char g_preLine[512];
static int VoiceLineUnits(int key)
{
    uint32_t count = u32(VOICE_TABLE), data = u32(VOICE_TABLE + 4u);
    if (!PdmHeap(data) || u32(data) != VOICE_MAGIC || key < 0 || count > 0x10000u || (uint32_t) key >= count)
        return -1;
    uint32_t off = u32(data + 8u + 4u * (uint32_t) key) * 4u;
    if (!off || off > 0x01000000u) return -1;
    uint32_t a = data + off, units = u32(a) / 2u, n = 0;
    if (units > 512u) return -1;
    while (n < units && g_host->read16(g_host->ctx, a + 4u + 2u * n)) n++;
    return (int) n;
}
static int PreRecordKey(uint32_t y, uint32_t i)
{
    if (i > 1) return -1;
    uint32_t rec = u32(y + PRE_RECS + 16u * i);
    return PdmHeap(rec) ? (int16_t) g_host->read16(g_host->ctx, rec + 0x10u) : -1;
}
// The text object of the line on show, 0 when none. *y gets the line object.
static uint32_t PreShown(uint32_t* y)
{
    *y = 0;
    if (!BattleOverlay()) return 0;
    uint32_t o = u32(PRE_ROOT);
    if (!PdmHeap(o)) return 0;
    uint32_t text = u32(o + PRE_SUB + 4u);
    if (!PdmHeap(text) || u32(o + PRE_SUB + 0x18u) != 1u) return 0;
    *y = o;
    return text;
}
static bool PreLineText(uint32_t y, uint32_t text, char* out, size_t cap)
{
    out[0] = 0;
    int len = (int) u32(text + 4u);
    if (len < 1 || len > 512) return false;
    int key = -1;
    uint32_t m = u32(y + PRE_RUNNER), run = PdmHeap(m) ? u32(m + 0x10u) : 0;
    uint32_t cmd = PdmHeap(run) ? u32(run + 4u) : 0;
    if (PdmHeap(cmd) && u32(cmd) == PRE_OP_LINE) {
        int k = PreRecordKey(y, u32(cmd + 8u));
        if (k >= 0 && VoiceLineUnits(k) == len) key = k;
    } else {
        for (uint32_t i = 0; i < 2; i++) {
            int k = PreRecordKey(y, i);
            if (k < 0 || VoiceLineUnits(k) != len) continue;
            if (key >= 0) return false;   // both fit: can't tell which
            key = k;
        }
    }
    return key >= 0 && VoiceLineText(key, out, cap);
}
static void PreFrame(void)
{
    uint32_t y, text = PreShown(&y);
    if (!text) { g_preSaidText = 0; g_preLine[0] = 0; return; }
    if (text == g_preSaidText) return;
    if (PreLineText(y, text, g_preLine, sizeof g_preLine)) {
        g_preSaidText = text;
        SayGrouped(g_preLine, kGroupEnd, oga::Priority::Normal);
    }
}
static bool SayPreLine(oga::Priority pri)
{
    uint32_t y;
    if (!PreShown(&y) || !g_preSaidText || !g_preLine[0]) return false;
    SayGrouped(g_preLine, kGroupEnd, pri);
    return true;
}
static void PreReset(void) { g_preSaidText = 0; g_preLine[0] = 0; }

// ---- The Next prompt after a fight loads (addendum 70) ----
// When a fight has loaded, the loading screen shows a "NEXT" button and waits for Cross; nothing
// else is on screen. The running loading screen is *(0x08B86C64) (set by 0x088EBDEC, cleared when
// it ends; the object itself sits on the stack). Its class is 0x08AFB520 in the battle overlay, and
// +0x5C is its phase: 1 loading, 3 Next shown and waiting (0x08AF3284), 4 Cross pressed (0x08AF337C).
static const uint32_t LOAD_SLOT = 0x08B86C64u, LOAD_CLASS = 0x08AFB520u, LOAD_PHASE = 0x5Cu;
static const uint32_t LOAD_PHASE_NEXT = 3u;
static const char* const kNextPrompt = "Loaded. Cross to start.";
static bool g_nextSaid = false;
static uint32_t OiObj(void);
static bool NextShown(void)
{
    if (!BattleOverlay()) return false;
    uint32_t o = u32(LOAD_SLOT);
    return PdmHeap(o) && u32(o) == LOAD_CLASS && u32(o + LOAD_PHASE) == LOAD_PHASE_NEXT && !OiObj();   // Opponent Info reads its own
}
static void NextFrame(void)
{
    if (!NextShown()) { g_nextSaid = false; return; }
    if (g_nextSaid) return;
    g_nextSaid = true;
    SayGrouped(kNextPrompt, kGroupEnd, oga::Priority::Normal);
}
static bool SayNextPrompt(oga::Priority pri)
{
    if (!NextShown()) return false;
    SayGrouped(kNextPrompt, kGroupEnd, pri);
    return true;
}
static void NextReset(void) { g_nextSaid = false; }

// ---- The VS screen and Opponent Info before a fight (addendum 98) ----
// Quick Battle (and the other modes that show them) put up two screens while a fight loads,
// both on the loading screen above (*(0x08B86C64), class 0x08AFB520):
//   phase 2  the VS screen: both fighters with their levels, the stage and the judgment, and
//            Cross for Next. Story fights show tutorial pages in this phase instead (L+0x28
//            holds the page set, +0x44 set), so the screen counts only with no page set up.
//   phase 3  Opponent Info, when L+0x24 holds its object O (the Next prompt alone otherwise).
// L+0x34 and L+0x38 point to the two sides' records { fighter number, level, assist }, and
// L+0x88 is the "mess pak" the screens draw from: table 1 the fighters' names, 3 the stages.
// A fighter's name line is the word at 0x08AFB6E8 + 8 x fighter (battle overlay); the word
// after it is the manikin's name, used when that side's battle setup (G = 0x09AFB8A0 +
// side x 0x1060, the block the battle reads) names an enemy at s16 +0xF3C (-1 none) whose
// record, in the table at *(*(0x089D73A8)) { ?, count, 0x24-byte records from +8, sorted by
// u16 +0 }, has byte +3 clear (0x08AF90A4). The stage is s16 at G+0x25AC; its record in the
// table at *(*(0x089D6C10)) { ?, count, 0x5C-byte records from +8, sorted by u32 +0 } has its
// name's line at s16 +0x4A, -1 for none (0x08AFA81C).
// In O: the pages on show are slots: +0x38, +0x3C and +0x40 point to their lists and +0x44,
// +0x48 and +0x4C hold their kinds (0 Equipment, 1 Accessories, 2 Battlegen), and +0xF3C is the
// slot showing (L and R turn it). A foe with nothing on a page has no slot for it: the Delusory
// Dragoon (no gear) has two, Accessories at slot 0 and Battlegen at 1, and slot 2's pointer is 0
// (addendum 138). Each kind's list sits at O+0x50, O+0xB0 or O+0x144 (a list: +4 count,
// +8 cursor, Up and Down move it; 12-byte entries from +0x14 with the id at +4: gear numbers
// on Equipment, item numbers on the other two), +0xF44 the foe's record, +0x3B0 six stat rows
// of 0x14 bytes (total first: HP, CP, BRV, ATK, DEF, LUK), +0xAC4 the battle music's names
// (UTF-16 pointers), +0xEC4 their count and +0xEC8 the one picked (Left and Right).
static const uint32_t LOAD_OI = 0x24u, LOAD_SIDE0 = 0x34u, LOAD_SIDE1 = 0x38u, LOAD_PAK = 0x88u;
static const uint32_t LOAD_PHASE_VS = 2u;
static const int PAK_VS_NAMES = 1, PAK_VS_STAGES = 3;
static const uint32_t VS_NAME_LINES = 0x08AFB6E8u, VS_SETUP = 0x09AFB8A0u, VS_SIDE = 0x1060u;
static const uint32_t VS_SIDE_ENEMY = 0xF3Cu, VS_STAGE = 0x25ACu;
static const uint32_t VS_ENEMIES = 0x089D73A8u, VS_ENEMY_SIZE = 0x24u, VS_STAGES = 0x089D6C10u, VS_STAGE_SIZE = 0x5Cu;
static const uint32_t OI_PAGE = 0xF3Cu, OI_LISTS = 0x38u, OI_KINDS = 0x44u, OI_FOE = 0xF44u, OI_STATS = 0x3B0u;
static const uint32_t OI_BGM = 0xAC4u, OI_BGM_COUNT = 0xEC4u, OI_BGM_PICK = 0xEC8u, OI_BGM_MAX = 256u;
static const uint32_t OI_LIST_AT[3] = { 0x50u, 0xB0u, 0x144u };
static const uint32_t OI_LIST_MAX = 64u;
static const char* const kOiPages[3] = { "Equipment", "Accessories", "Battlegen" };
static const char* const kOiStats[6] = { "HP", "CP", "Bravery", "Attack", "Defense", "Luck" };
static const char* const kGroupVs = "versus";
static bool g_vsSaid = false;
static uint32_t g_oiSaid = 0;                    // the Opponent Info object spoken, 0 none
static int g_oiPage = -1, g_oiCursor = -1, g_oiBgm = -1;
static bool Cat(char* out, size_t* n, size_t cap, const char* s)
{
    for (; *s; s++) if (!PutUtf8(out, n, cap, (uint8_t) *s)) return false;
    return true;
}
// The running loading screen in the given phase, else 0.
static uint32_t LoadScreen(uint32_t phase)
{
    if (!BattleOverlay()) return 0;
    uint32_t o = u32(LOAD_SLOT);
    return PdmHeap(o) && u32(o) == LOAD_CLASS && u32(o + LOAD_PHASE) == phase ? o : 0;
}
// A sorted table { ?, count, records from +8 } behind holder: the record keyed k, else 0.
static uint32_t VsLookup(uint32_t holder, uint32_t size, int32_t k, bool half, uint32_t max)
{
    uint32_t h = u32(holder), t = PdmHeap(h) ? u32(h) : 0;
    if (!PdmHeap(t)) return 0;
    uint32_t cnt = u32(t + 4u), lo = 0, hi = cnt;
    if (cnt > max) return 0;
    while (lo < hi) {
        uint32_t mid = (lo + hi) / 2u, r = t + 8u + size * mid;
        int32_t key = half ? (int32_t) g_host->read16(g_host->ctx, r) : (int32_t) u32(r);
        if (key == k) return r;
        if (key < k) lo = mid + 1u; else hi = mid;
    }
    return 0;
}
// A side's record: its fighter (1 to 34) and level (1 to 100); false when it is not one.
static bool VsSide(uint32_t rec, int* fighter, int* level)
{
    if (!PdmHeap(rec)) return false;
    *fighter = (int8_t) g_host->read8(g_host->ctx, rec);
    *level = g_host->read8(g_host->ctx, rec + 1u);
    // Levels past 100 are the Scenario 000 gateways' ultimate-foe fights: the game's VS card
    // shows the enemy as "? Lv 127" (live 2027-01-01, Gateway of Artificial Life disc 12:
    // setup side 1 holds fighter 12, level 127, and the screenshot reads "? Lv 127, Stage:
    // Kefka's Tower (Omega)"). The old 100 cap silenced the whole VS line on those boards.
    return *fighter >= 1 && *fighter < RES_FIGHTERS && *level >= 1 && *level <= 127;
}
// "Vaan, level 1": side 0 or 1 of the battle setup, its record rec, names from pak.
static bool VsFighter(uint32_t pak, int side, uint32_t rec, char* out, size_t* n, size_t cap)
{
    int f, lv;
    if (!VsSide(rec, &f, &lv)) return false;
    char lvl[24];
    snprintf(lvl, sizeof lvl, ", level %d", lv);
    if (lv > 100) return Cat(out, n, cap, "?") && Cat(out, n, cap, lvl);   // the card's hidden name
    uint32_t g = VS_SETUP + VS_SIDE * (uint32_t) side, alt = 0;
    int16_t key = s16(g + VS_SIDE_ENEMY);
    if (key >= 0 && (int8_t) g_host->read8(g_host->ctx, g) == f) {
        uint32_t e = VsLookup(VS_ENEMIES, VS_ENEMY_SIZE, key, true, 4096u);
        if (e && g_host->read8(g_host->ctx, e + 3u) == 0) alt = 1;
    }
    int32_t line = (int32_t) u32(VS_NAME_LINES + 8u * (uint32_t) f + 4u * alt);
    char name[96];
    size_t shown;
    if (!MsgLine(PakTable(pak, PAK_VS_NAMES), line, name, sizeof name, &shown) || !name[0]) return false;
    return Cat(out, n, cap, name) && Cat(out, n, cap, lvl);
}
// "Bartz, level 1, versus Vaan, level 1. Stage: Old Chaos Shrine. Cross for next."
static bool VsLine(char* out, size_t cap)
{
    out[0] = 0;
    uint32_t l = LoadScreen(LOAD_PHASE_VS);
    if (!l) return false;
    uint32_t t = u32(l + TUT_SET);
    if (PdmHeap(t) && g_host->read8(g_host->ctx, t + 0x44u) == 1u) return false;   // a tutorial page
    uint32_t pak = l + LOAD_PAK;
    size_t n = 0;
    if (!VsFighter(pak, 0, u32(l + LOAD_SIDE0), out, &n, cap) || !Cat(out, &n, cap, ", versus ")
        || !VsFighter(pak, 1, u32(l + LOAD_SIDE1), out, &n, cap) || !Cat(out, &n, cap, ".")) { out[0] = 0; return false; }
    uint32_t st = VsLookup(VS_STAGES, VS_STAGE_SIZE, s16(VS_SETUP + VS_STAGE), false, 1024u);
    char stage[96];
    size_t shown;
    if (st && MsgLine(PakTable(pak, PAK_VS_STAGES), s16(st + 0x4Au), stage, sizeof stage, &shown) && stage[0]
        && !(Cat(out, &n, cap, " Stage: ") && Cat(out, &n, cap, stage) && Cat(out, &n, cap, "."))) { out[0] = 0; return false; }
    if (!Cat(out, &n, cap, " Cross for next.")) { out[0] = 0; return false; }
    out[n] = 0;
    return true;
}
static void VsFrame(void)
{
    char line[320];
    if (!VsLine(line, sizeof line)) { g_vsSaid = false; return; }
    if (g_vsSaid) return;
    g_vsSaid = true;
    SayGrouped(line, kGroupVs, oga::Priority::Normal);
}
static bool SayVs(oga::Priority pri)
{
    char line[320];
    if (!VsLine(line, sizeof line)) return false;
    SayGrouped(line, kGroupVs, pri);
    return true;
}
// The Opponent Info object on show, else 0.
static uint32_t OiObj(void)
{
    uint32_t l = LoadScreen(LOAD_PHASE_NEXT);
    uint32_t o = l ? u32(l + LOAD_OI) : 0;
    if (!PdmHeap(o)) return 0;
    // The slots: each in use points at its own kind's list, kinds in order, unused slots last.
    uint32_t pages = 0, last = 0;
    for (uint32_t p = 0; p < 3; p++) {
        uint32_t list = u32(o + OI_LISTS + 4u * p), kind = u32(o + OI_KINDS + 4u * p);
        if (!list) continue;
        if (pages != p || kind > 2u || (p && kind <= last) || list != o + OI_LIST_AT[kind]) return 0;
        last = kind;
        pages++;
    }
    if (u32(o + OI_PAGE) >= pages) return 0;           // also none in use
    return o;
}
// The kind of the page showing (0 Equipment, 1 Accessories, 2 Battlegen) and its list.
static uint32_t OiKind(uint32_t o) { return u32(o + OI_KINDS + 4u * u32(o + OI_PAGE)); }
static uint32_t OiList(uint32_t o) { return u32(o + OI_LISTS + 4u * u32(o + OI_PAGE)); }
// The page's highlighted entry: "Buckler, 1 of 2", or "none" on an empty page.
static bool OiEntry(uint32_t o, char* out, size_t* n, size_t cap)
{
    uint32_t page = OiKind(o), list = OiList(o), cnt = u32(list + 4u), cur = u32(list + 8u);
    if (cnt == 0) return Cat(out, n, cap, "none");
    if (cnt > OI_LIST_MAX || cur >= cnt) return false;
    int32_t id = (int32_t) u32(list + 0x18u + 12u * cur);
    if (!ResNamed(page == 0 ? kResGear : kResItem, id, out, n, cap)) return false;
    char pos[32];
    snprintf(pos, sizeof pos, ", %u of %u", cur + 1u, cnt);
    return Cat(out, n, cap, pos);
}
// ---- Opponent Info's effect box (addendum 142) ----
// Under the stats, Accessories and Battlegen show the highlighted item's effect. The box is a
// widget at O+0x678: +4 the effect table's handle (also kept at 0x089D72D4), +12 the item it
// shows. The game's 0x088CC77C takes the line from the item's definition (s16 at +4) and draws
// that line of the table. The table is the "UTF8" kind: the magic, a u32 count at +4 (the
// handle's own count too), u16 offsets from +8 in halfwords from the table, and each line a u16
// byte length (its terminator counted) then UTF-8 bytes with the message codes as bytes: 0x10 0
// and 4 bytes start a color, 0x1B 0 ends it, 0x1E 0 and 2 bytes an icon. A line break parts the
// box's lines: "Basic Accessory" then "Damage+3%".
static const uint32_t OI_EFFECT = 0x678u, UTF8_MAGIC = 0x38465455u, UTF8_LINE_MAX = 0x200u;
static bool Utf8LineAt(uint32_t handle, int idx, uint32_t* at, uint32_t* bytes)
{
    if (!RamPtr(handle)) return false;
    uint32_t tbl = u32(handle + 4u);
    if (!RamPtr(tbl) || u32(tbl) != UTF8_MAGIC) return false;
    uint32_t cnt = u32(tbl + 4u);
    if ((uint32_t) idx >= cnt || cnt != u32(handle)) return false;   // a negative one too
    uint32_t off = g_host->read16(g_host->ctx, tbl + 8u + 2u * (uint32_t) idx);
    if (off < 4u + cnt) return false;                  // inside the header
    uint32_t a = tbl + 2u * off, b = g_host->read16(g_host->ctx, a);
    if (b > UTF8_LINE_MAX) return false;
    *at = a + 2u; *bytes = b;
    return true;
}
// One such line appended to out, its lines parted by full stops: "Basic Accessory. Damage +3%".
static bool Utf8Plain(uint32_t a, uint32_t bytes, char* out, size_t* n, size_t cap)
{
    size_t before = *n;
    auto rd = [a](uint32_t k) { return (uint32_t) g_host->read8(g_host->ctx, a + k); };
    for (uint32_t k = 0; k < bytes; ) {
        uint32_t c = rd(k), ch;
        if (!c) break;
        if (c == 0x10u) { k += 6; continue; }
        if (c == 0x1Eu) { k += 4; continue; }
        if (c == 0x1Bu) {                                // a colored word ends: "Damage +3%"
            k += 2;
            uint32_t next = k < bytes ? rd(k) : 0;
            if ((next == '+' || next == '-') && !ResPut(out, n, cap, ' ')) return false;
            continue;
        }
        if (c == '\n') {
            while (*n > before && out[*n - 1] == ' ') (*n)--;
            if (*n > before && !strchr(".!?:", out[*n - 1]) && !PutUtf8(out, n, cap, '.')) return false;
            ch = ' ';
            k++;
        } else if (c < 0x80u) { ch = c; k++; }
        else if ((c & 0xE0u) == 0xC0u && k + 1 < bytes) { ch = ((c & 0x1Fu) << 6) | (rd(k + 1) & 0x3Fu); k += 2; }
        else if ((c & 0xF0u) == 0xE0u && k + 2 < bytes) {
            ch = ((c & 0x0Fu) << 12) | ((rd(k + 1) & 0x3Fu) << 6) | (rd(k + 2) & 0x3Fu);
            k += 3;
        } else return false;                             // not UTF-8 this reader knows
        if (!ResPut(out, n, cap, ch)) return false;
    }
    while (*n > before && out[*n - 1] == ' ') (*n)--;
    if (*n < cap) out[*n] = 0;
    return *n > before;
}
// Whether the effect box shows the highlighted entry. Nothing to wait for on Equipment, which
// has none, or with no effect table behind the box.
static const int OI_EFFECT_WAIT = 30;               // frames to wait for it before speaking without
static int g_oiWait = 0;
static bool OiEffectReady(uint32_t o)
{
    uint32_t list = OiList(o), cnt = u32(list + 4u), cur = u32(list + 8u), handle = u32(o + OI_EFFECT + 4u);
    if (OiKind(o) == 0 || !cnt || cnt > OI_LIST_MAX || cur >= cnt) return true;
    if (!RamPtr(handle) || !RamPtr(u32(handle + 4u)) || u32(u32(handle + 4u)) != UTF8_MAGIC) return true;
    return u32(o + OI_EFFECT + 12u) == u32(list + 0x18u + 12u * cur);
}
// The effect box's text for the highlighted entry, once the box shows it.
static bool OiEffect(uint32_t o, char* out, size_t* n, size_t cap)
{
    uint32_t list = OiList(o), cnt = u32(list + 4u), cur = u32(list + 8u);
    if (OiKind(o) == 0 || !cnt || cnt > OI_LIST_MAX || cur >= cnt) return false;
    uint32_t e = o + OI_EFFECT, id = u32(list + 0x18u + 12u * cur);
    if (u32(e + 12u) != id) return false;               // the box still shows the last one
    uint32_t d = ResDef(kResItem, (int32_t) id), a, bytes;
    return d && Utf8LineAt(u32(e + 4u), s16(d + 4u), &a, &bytes) && Utf8Plain(a, bytes, out, n, cap);
}
// "Battle BGM: FFXII - Esper Battle"
static bool OiBgm(uint32_t o, char* out, size_t* n, size_t cap)
{
    uint32_t cnt = u32(o + OI_BGM_COUNT), i = u32(o + OI_BGM_PICK);
    if (cnt > OI_BGM_MAX || i >= cnt) return false;
    uint32_t s = u32(o + OI_BGM + 4u * i);
    if (!PdmHeap(s & ~3u) || !Cat(out, n, cap, "Battle BGM: ")) return false;
    size_t before = *n;
    for (uint32_t k = 0; k < 64u; k++) {
        uint32_t ch = g_host->read16(g_host->ctx, s + 2u * k);
        if (!ch) break;
        if (!ResPut(out, n, cap, ch)) return false;
    }
    return *n > before;
}
// The whole screen (arrival and Where Am I) or one part of it.
enum { OI_ALL, OI_ITEM, OI_PAGE_ITEM, OI_MUSIC };
static bool OiLine(uint32_t o, int part, char* out, size_t cap)
{
    size_t n = 0;
    bool ok = true;
    out[0] = 0;
    if (part == OI_ALL) {
        uint32_t l = u32(LOAD_SLOT);
        ok = Cat(out, &n, cap, "Opponent Info. ") && VsFighter(l + LOAD_PAK, 1, u32(o + OI_FOE), out, &n, cap);
        for (uint32_t r = 0; ok && r < 6; r++) {
            char v[80];
            int32_t total = (int32_t) u32(o + OI_STATS + 0x14u * r), base = (int32_t) u32(o + OI_STATS + 0x14u * r + 4u);
            if (base && base != total)
                snprintf(v, sizeof v, "%s %s %d (base %d plus %d)", r ? "," : ".", kOiStats[r], (int) total, (int) base, (int) (total - base));
            else
                snprintf(v, sizeof v, "%s %s %d", r ? "," : ".", kOiStats[r], (int) total);
            ok = Cat(out, &n, cap, v);
        }
        ok = ok && Cat(out, &n, cap, ". ");
    }
    if (ok && part != OI_ITEM && part != OI_MUSIC) ok = Cat(out, &n, cap, kOiPages[OiKind(o)]) && Cat(out, &n, cap, ": ");
    if (ok && part != OI_MUSIC) ok = OiEntry(o, out, &n, cap) && Cat(out, &n, cap, ".");
    if (ok && part != OI_MUSIC) {                        // the effect box, when it has caught up
        size_t keep = n;
        if (!Cat(out, &n, cap, " Effect: ") || !OiEffect(o, out, &n, cap) || !Cat(out, &n, cap, ".")) n = keep;
    }
    if (ok && (part == OI_ALL || part == OI_MUSIC)) {
        size_t keep = n;
        if (part == OI_ALL && !Cat(out, &n, cap, " ")) ok = false;
        else if (!OiBgm(o, out, &n, cap) || !Cat(out, &n, cap, ".")) { if (part == OI_MUSIC) ok = false; else n = keep; }
    }
    if (ok && part == OI_ALL) ok = Cat(out, &n, cap, " Cross to start.");
    if (!ok) { out[0] = 0; return false; }
    out[n] = 0;
    return true;
}
static void OiFrame(void)
{
    uint32_t o = OiObj();
    if (!o) { g_oiSaid = 0; g_oiPage = g_oiCursor = g_oiBgm = -1; g_oiWait = 0; return; }
    int page = (int) u32(o + OI_PAGE), cur = (int) u32(OiList(o) + 8u), bgm = (int) u32(o + OI_BGM_PICK);
    int part = -1;
    if (o != g_oiSaid) part = OI_ALL;
    else if (page != g_oiPage) part = OI_PAGE_ITEM;
    else if (cur != g_oiCursor) part = OI_ITEM;
    else if (bgm != g_oiBgm) part = OI_MUSIC;
    if (part < 0) return;
    if (part != OI_MUSIC && !OiEffectReady(o) && g_oiWait++ < OI_EFFECT_WAIT) return;
    char line[768];
    if (!OiLine(o, part, line, sizeof line)) return;   // tried again next frame
    g_oiSaid = o; g_oiPage = page; g_oiCursor = cur; g_oiBgm = bgm; g_oiWait = 0;
    SayGrouped(line, kGroupVs, part == OI_ALL ? oga::Priority::Normal : oga::Priority::High);
}
static bool SayOi(oga::Priority pri)
{
    uint32_t o = OiObj();
    char line[768];
    if (!o || !OiLine(o, OI_ALL, line, sizeof line)) return false;
    SayGrouped(line, kGroupVs, pri);
    return true;
}
static void VsReset(void) { g_vsSaid = false; g_oiSaid = 0; g_oiPage = g_oiCursor = g_oiBgm = -1; g_oiWait = 0; }

// ---- Story subtitles (addendum 71) ----
// Story scenes, the opening movie among them, show their subtitles through one static object
// S = 0x08B8575C (0x088E4500 .. 0x088E4800). An event command picks the subtitle to show
// (0x088E4580 matches its key against the scene's list and stores the index):
//   S+0x680  how many subtitles the scene has, S+0x67C the one shown or last shown,
//   S+0x524  their keys (s16), S+0x394 their text objects (+4 the length without line breaks),
//   S+0x5EC  the first sprite drawing it; 0 until the scene's first subtitle comes up,
//   S+0x66C  the subtitle table: u16 count, then for key k the u16 at 2+2k gives the entry's
//            offset in halfwords; there a u16 byte length and the UTF-16 text.
// Subtitles fade in and out, so a new one is caught as its index (or text object) changes while
// the sprite is set; the first fades in after the scene starts, which is when the sprite appears.
static const uint32_t SUB_ROOT = 0x08B8575Cu, SUB_TEXTS = 0x394u, SUB_KEYS = 0x524u, SUB_SPRITE = 0x5ECu;
static const uint32_t SUB_TABLE = 0x66Cu, SUB_INDEX = 0x67Cu, SUB_COUNT = 0x680u, SUB_MAX = 98u;
static const char* const kGroupStory = "story-subtitle";
static bool g_subPrimed = false;
static uint32_t g_subSaidText = 0, g_subSaidIndex = 0xFFFFFFFFu;
// The subtitle now selected, or false. *text gets its text object (the latch).
static bool SubtitleText(uint32_t* textObj, char* out, size_t cap)
{
    out[0] = 0; *textObj = 0;
    uint32_t count = u32(SUB_ROOT + SUB_COUNT), i = u32(SUB_ROOT + SUB_INDEX);
    if (!count || count > SUB_MAX || i >= count || !u32(SUB_ROOT + SUB_SPRITE)) return false;
    uint32_t t = u32(SUB_ROOT + SUB_TEXTS + 4u * i), table = u32(SUB_ROOT + SUB_TABLE);
    if (!PdmHeap(t) || !PdmHeap(table)) return false;
    int key = (int16_t) g_host->read16(g_host->ctx, SUB_ROOT + SUB_KEYS + 2u * i);
    uint32_t n = g_host->read16(g_host->ctx, table);
    if (key < 0 || !n || n > 0x4000u || (uint32_t) key >= n) return false;
    uint32_t off = g_host->read16(g_host->ctx, table + 2u + 2u * (uint32_t) key);
    if (off <= n) return false;
    uint32_t a = table + 2u * off, units = g_host->read16(g_host->ctx, a) / 2u;
    if (!units || units > 512u) return false;
    size_t len = 0, shown = 0;
    for (uint32_t k = 0; k < units; k++) {
        uint32_t ch = g_host->read16(g_host->ctx, a + 2u + 2u * k);
        if (ch == 0) break;
        if (ch != '\n') shown++;
        if (ch == '\n' || ch == 0x3000) ch = ' ';
        else if (ch == 0x2015) ch = 0x2014;       // the bar the scenes use for a dash
        else if (ch >= 0xFF01 && ch <= 0xFF5E) ch = ch - 0xFF01 + 0x21;
        else if (ch < 0x20 || ch == 0x7F || (ch >= 0xD800 && ch <= 0xDFFF)) continue;
        if (ch == ' ' && (len == 0 || out[len - 1] == ' ')) continue;
        if (!PutUtf8(out, &len, cap, ch)) break;
    }
    while (len && out[len - 1] == ' ') len--;
    out[len] = 0;
    if (!len || u32(t + 4u) != shown) { out[0] = 0; return false; }
    *textObj = t;
    return true;
}
static void SubtitleFrame(void)
{
    char line[1024];
    uint32_t t;
    bool ok = SubtitleText(&t, line, sizeof line);
    uint32_t i = ok ? u32(SUB_ROOT + SUB_INDEX) : 0xFFFFFFFFu;
    if (!g_subPrimed) { g_subPrimed = true; g_subSaidText = t; g_subSaidIndex = i; return; }  // nothing old on attach
    if (!ok) { g_subSaidText = 0; g_subSaidIndex = 0xFFFFFFFFu; return; }
    if (t == g_subSaidText && i == g_subSaidIndex) return;
    g_subSaidText = t; g_subSaidIndex = i;
    SayGrouped(line, kGroupStory, oga::Priority::Normal);
}
static void SubtitleReset(void) { g_subPrimed = false; g_subSaidText = 0; g_subSaidIndex = 0xFFFFFFFFu; }
// Where Am I in a story scene (addendum 141). While a scene plays, S+0x680 holds how many
// subtitles it has (43 in Unshared Memories, Kuja and Cloud) from its fade-in until it ends,
// when the object is cleared; nothing else on Where Am I's list matched, so it said "Not on
// the field." It now says the scene, and the subtitle shown or last shown once the first is up.
static bool SaySceneWhere(oga::Priority p)
{
    uint32_t count = u32(SUB_ROOT + SUB_COUNT);
    if (!count || count > SUB_MAX) return false;
    char line[1024], out[1040];
    uint32_t t;
    if (SubtitleText(&t, line, sizeof line)) snprintf(out, sizeof out, "Story scene. %s", line);
    else snprintf(out, sizeof out, "Story scene.");
    SayLine(out, p);
    return true;
}

// ---- Pause menus (addendum 73) ----
// Start opens a PAUSED menu: in a story scene "Resume, Skip Cutscene", in a fight "Return to
// Game, Retry". Both are the same cursor widget (0x088D8328 starts it): the cursor object
// +0x0C is 1 while it takes input, +0x14 the cursor (-1 when closed), +0x1C the row count; its
// rows follow at +0x3C, 0x44 apart, each with its label's text object at +0x0C (+4 the label's
// length), the label's message at +0x18, a help message at +0x1C (-1 none), its cursor object at
// +0x30 and its own index at +0x38. Labels come from the pause table, *(0x089D69F0)+0x10 ->
// { count, table } (66 lines, "Return to Game" .. "Return to top menu"). A fight's pause shows
// the highlighted row's help line ("Close the pause menu.") from the fight's own table at
// 0x08B87700 -> { count, table }. The field's pause (Return to Game, Save and Quit, Help Manual)
// is a third copy of the widget at 0x08B837D8, its help lines from 0x08B83B00 (addendum 79).
// A gateway board's pause (Return to Game, Quicksave, Exit Gateway, Help Manual) is a fourth
// copy, built on the board's heap (addendum 90): 0x089D7810 points at the pause's help bar in
// every pause seen (the fight's 0x08B876D4, the field's 0x08B83AD4), whose +0x18 is the bar's
// kind word 0x089C9D30 and +0x2C its { count, table } of help lines; on the board the widget
// is the bar - 0x258 and its Yes or No box the bar - 0x30C. Each pause has one such box (the
// fight's at 0x08B87764, the field's at 0x08B83A44), its question one of the pause table's.
struct PauseDef { uint32_t cursor, help, box; };
static const PauseDef kPauses[] = {
    { 0x08B869A8u, 0, 0 },                        // story scenes
    { 0x08B878BCu, 0x08B87700u, 0x08B87764u },    // fights
    { 0x08B837D8u, 0x08B83B00u, 0x08B83A44u },    // the field (addendum 79)
};
static const int PAUSE_KINDS = (int) (sizeof kPauses / sizeof kPauses[0]) + 1;   // + the board's
static const uint32_t HELP_BAR = 0x089D7810u, HELP_KIND = 0x089C9D30u, HELP_LINES = 0x2Cu;
static const uint32_t BOARD_PAUSE_WIDGET = 0x258u, BOARD_PAUSE_BOX = 0x30Cu;
static bool PauseAt(int w, PauseDef* d)
{
    if (w < PAUSE_KINDS - 1) { *d = kPauses[w]; return true; }
    uint32_t bar = u32(HELP_BAR);
    if (!PdmHeap(bar) || bar < 0x08800000u + BOARD_PAUSE_BOX || u32(bar + 0x18u) != HELP_KIND) return false;
    for (const PauseDef& k : kPauses) if (k.help == bar + HELP_LINES) return false;   // a fixed pause's own bar
    d->cursor = bar - BOARD_PAUSE_WIDGET; d->help = bar + HELP_LINES; d->box = bar - BOARD_PAUSE_BOX;
    return true;
}
static const uint32_t PAUSE_TABLES = 0x089D69F0u, PAUSE_ROWS = 0x3Cu, PAUSE_ROW = 0x44u;
static const char* const kGroupPause = "pause";
static int g_pauseSaid = -1, g_pauseRow = -1;
// Inline pictures (0x15 + code) in message text, as the Customization intro draws them
// (addendum 75): a word for each, or "" to leave one out.
static const char* MsgPicture(uint32_t code)
{
    switch (code) {
    case 0x2439u: return "Manual";                 // the MANUAL START corner mark
    case 0x2311u: return "New";                    // the NEW tag
    default: return "";
    }
}
// One line of a message table (u16 count, u16 word offsets, each line a u16 byte length
// then UTF-16): 0x10 starts a two-unit colour code, 0x1E a button icon and 0x15 a picture
// (each one more unit), other controls are dropped. *shown gets the count of characters
// other than line breaks.
// Set while Options reads a help line: there a line that opens on a colour code is a value's own
// entry ("Action-style: Freely control character" then "RPG Mode: ..."), so it starts a sentence.
static bool g_msgColourItems = false;
// What a line's 0x13 stands for, when its reader fills it in (the PP Catalog's names, addendum 144).
static const char* g_msgFill = nullptr;
static bool MsgLine(uint32_t tbl, int msg, char* out, size_t cap, size_t* shown)
{
    out[0] = 0; *shown = 0;
    if (!RamPtr(tbl) || msg < 0) return false;
    uint32_t n = g_host->read16(g_host->ctx, tbl);
    if ((uint32_t) msg >= n) return false;
    uint32_t off = g_host->read16(g_host->ctx, tbl + 2u + 2u * (uint32_t) msg);
    if (off <= n) return false;
    uint32_t a = tbl + 2u * off, units = g_host->read16(g_host->ctx, a) / 2u;
    if (!units || units > 1024u) return false;
    size_t len = 0;
    bool afterIcon = false;   // a word straight after an icon gets a space ("Circle Bravery Attacks")
    bool bullet = false;      // a list bullet (the manual's "・" and "★") waits for its item
    bool lineStart = true;    // nothing written yet on this line (a bullet only counts here)
    int breaks = 0;           // line breaks since the last thing written
    // Before an item a list bullet leaves a comma, and a blank line a full stop, where the
    // text before them ends on a word ("Circle: Attack, Cross: Dodge", addendum 80).
    auto sep = [&]() {
        size_t e = len;
        while (e && out[e - 1] == ' ') e--;
        char last = e ? out[e - 1] : 0;
        bool word = (last >= '0' && last <= '9') || (last >= 'A' && last <= 'Z') || (last >= 'a' && last <= 'z') || last == ')';
        char c = !word ? 0 : bullet ? ',' : breaks >= 2 ? '.' : 0;
        bullet = false; breaks = 0; lineStart = false;
        if (!c) return true;
        len = e;
        return PutUtf8(out, &len, cap, (uint8_t) c) && PutUtf8(out, &len, cap, ' ');
    };
    for (uint32_t k = 0; k < units; k++) {
        uint32_t ch = g_host->read16(g_host->ctx, a + 2u + 2u * k);
        if (ch == 0) break;
        if (ch == 0x10) { if (g_msgColourItems && lineStart && breaks == 1) breaks = 2; k += 2; continue; }
        if (ch == 0x11) { k += 1; continue; }   // a style switch and its letter ("Cure (ground)", addendum 77)
        if (ch == 0x1F) { k += 1; continue; }   // a report's aqua term and its letter (addendum 140)
        if (ch == 0x13) {                         // the filler's place ("Unlocks <13> as a playable character.")
            if (!g_msgFill) continue;
            if (!*g_msgFill) { while (len > 0 && out[len - 1] == ' ') len--; continue; }   // "Adds ." -> "Adds."
            afterIcon = false;
            if (!sep()) break;
            size_t fl = strlen(g_msgFill);
            if (len + fl + 1 > cap) break;
            memcpy(out + len, g_msgFill, fl);
            len += fl;
            continue;
        }
        if ((ch == 0x1E || ch == 0x15) && k + 1 < units) {
            uint32_t code = g_host->read16(g_host->ctx, a + 4u + 2u * k);
            const char* name = ch == 0x1E ? TalkIcon(code) : MsgPicture(code);
            k++;
            if (ch == 0x1E && code == 0x2601u) name = "Start";   // START, drawn in two halves
            if (ch == 0x1E && code == 0x2701u) name = "";
            // A silent icon opening a line still starts an item there (the booster kinds' list,
            // addendum 126: "Booster Accessory types 1, Level-related boosts, HP-related ...").
            if (!*name) { if (ch == 0x1E && breaks == 1) bullet = true; continue; }
            if (lineStart && breaks == 1) bullet = true;   // a button on the next line starts an item ("Cross: One slot random, Square: All Random", addendum 104)
            if (!sep()) break;
            if (len && out[len - 1] != ' ' && !PutUtf8(out, &len, cap, ' ')) break;
            for (const char* p = name; *p; p++) if (!PutUtf8(out, &len, cap, (uint8_t) *p)) break;
            afterIcon = true;
            continue;
        }
        bool word = afterIcon && ((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || ch >= 0xC0);
        afterIcon = false;
        if (word && !PutUtf8(out, &len, cap, ' ')) break;
        if (ch != '\n') (*shown)++;
        else { breaks++; lineStart = true; }
        if (ch == '\n' || ch == 0x3000) ch = ' ';
        else if (ch >= 0xFF01 && ch <= 0xFF5E) ch = ch - 0xFF01 + 0x21;
        else if (ch == 0x25C6 || ch == 0x25C7) continue;          // the manual's diamond bullets
        else if ((ch == 0x30FB || ch == 0x2605) && lineStart) { bullet = true; continue; }   // its list bullets ("Difficulty: ★★☆" keeps its stars)
        else if (ch < 0x20 || ch == 0x7F || (ch >= 0xD800 && ch <= 0xDFFF)) continue;
        if (ch == ' ' && (len == 0 || out[len - 1] == ' ')) continue;
        if (ch != ' ' && !sep()) break;
        if (!PutUtf8(out, &len, cap, ch)) break;
    }
    while (len && out[len - 1] == ' ') len--;
    out[len] = 0;
    return len > 0;
}
// One line of a { count, table } holder.
static bool TableLine(uint32_t holder, int msg, char* out, size_t cap, size_t* shown)
{
    out[0] = 0; *shown = 0;
    if (!PdmHeap(holder)) return false;
    uint32_t count = u32(holder), tbl = u32(holder + 4u);
    if (!RamPtr(tbl) || msg < 0 || count > 0x4000u || (uint32_t) msg >= count) return false;
    return MsgLine(tbl, msg, out, cap, shown);
}
// The open pause menu's highlighted row: its label (and help line) in out; -1 when none is open.
static int PauseRow(int* which, char* out, size_t cap)
{
    out[0] = 0;
    uint32_t holder = u32(PAUSE_TABLES);
    if (!PdmHeap(holder)) return -1;
    holder += 0x10u;
    for (int w = 0; w < PAUSE_KINDS; w++) {
        PauseDef pd;
        if (!PauseAt(w, &pd)) continue;
        uint32_t co = pd.cursor;
        uint32_t count = u32(co + 0x1Cu), cur = u32(co + 0x14u);
        if (u32(co + 0x0Cu) != 1u || !count || count > 7u || cur >= count) continue;
        uint32_t row = co + PAUSE_ROWS + PAUSE_ROW * cur;
        if (u32(row + 0x30u) != co || u32(row + 0x38u) != cur) continue;
        uint32_t t = u32(row + 0x0Cu);
        if (!PdmHeap(t)) continue;
        char label[160];
        size_t shown;
        if (!TableLine(holder, (int32_t) u32(row + 0x18u), label, sizeof label, &shown) || u32(t + 4u) != shown) continue;
        char help[320];
        help[0] = 0;
        if (pd.help) TableLine(pd.help, (int32_t) u32(row + 0x1Cu), help, sizeof help, &shown);
        snprintf(out, cap, "%s%s%s%s", label, help[0] ? ". " : "", help, help[0] && help[strlen(help) - 1] != '.' ? "." : "");
        *which = w;
        return (int) cur;
    }
    return -1;
}
// After a defeat the fight's pause widget comes back as the Retry or Flee menu (addendum 130):
// the same rows without "Return to Game" (the pause's label 0), so it is no pause. Its arrival
// names its choices ("Retry or Flee. ") in place of "Paused. ".
static bool PauseChoices(int w, char* out, size_t cap)
{
    out[0] = 0;
    PauseDef pd;
    if (w != 1 || !PauseAt(w, &pd)) return false;
    uint32_t co = pd.cursor, count = u32(co + 0x1Cu), holder = u32(PAUSE_TABLES) + 0x10u;
    if (count > 7u || u32(co + PAUSE_ROWS + 0x18u) == 0) return false;
    size_t len = 0;
    for (uint32_t i = 0; i < count; i++) {
        char label[160];
        size_t shown;
        if (!TableLine(holder, (int32_t) u32(co + PAUSE_ROWS + PAUSE_ROW * i + 0x18u), label, sizeof label, &shown)) return false;
        int n = snprintf(out + len, cap - len, "%s%s", i == 0 ? "" : i + 1 == count ? " or " : ", ", label);
        if (n < 0 || (size_t) n >= cap - len) return false;
        len += (size_t) n;
    }
    return len > 0;
}
static bool SayPause(bool arrival, oga::Priority pri)
{
    char row[512], line[540], choices[200];
    int w;
    if (PauseRow(&w, row, sizeof row) < 0) return false;
    if (arrival && PauseChoices(w, choices, sizeof choices)) snprintf(line, sizeof line, "%s. %s", choices, row);
    else snprintf(line, sizeof line, "%s%s", arrival ? "Paused. " : "", row);
    SayGrouped(line, kGroupPause, pri);
    return true;
}
static void PauseFrame(void)
{
    char row[512];
    int w = -1, r = PauseRow(&w, row, sizeof row);
    g_pauseUp = r >= 0;
    int key = r < 0 ? -1 : w;
    if (key != g_pauseSaid) { g_pauseSaid = key; g_pauseRow = r; if (r >= 0) SayPause(true, oga::Priority::Normal); return; }
    if (r != g_pauseRow) { g_pauseRow = r; if (r >= 0) SayPause(false, oga::Priority::Normal); }
}
// The pauses' Yes or No boxes (addendum 79): Save and Quit asks "Save and return to the
// Start Menu?" (the pause table's line 0x3E) in a box object at 0x08B83A44. Its +0x04 is 1
// while it is open, +0x0C the cursor (0 Yes, 1 No, -1 closed), and its three parts (the two
// buttons and the question) point back to it at +0x28, +0x40 and +0x5C; the question's text
// object is at +0x7C, +4 its length. While the box is up the pause cursor takes no input.
// The box holds no line number, so its question is the pause table's question (a line with
// "?") of that length, counting what the box draws: on the board "Exit gateway? *KP gained
// in gateway will be lost." is 48, its line's closing control code not drawn (addendum 90).
static uint32_t MsgDrawn(uint32_t tbl, int msg)   // characters a box draws for one line
{
    if (!RamPtr(tbl) || msg < 0) return 0;
    uint32_t n = g_host->read16(g_host->ctx, tbl);
    if ((uint32_t) msg >= n) return 0;
    uint32_t off = g_host->read16(g_host->ctx, tbl + 2u + 2u * (uint32_t) msg);
    if (off <= n) return 0;
    uint32_t a = tbl + 2u * off, units = g_host->read16(g_host->ctx, a) / 2u, drawn = 0;
    if (units > 1024u) return 0;
    for (uint32_t k = 0; k < units; k++) {
        uint32_t ch = g_host->read16(g_host->ctx, a + 2u + 2u * k);
        if (ch == 0) break;
        if (ch == 0x10) { k += 2; continue; }
        if (ch == 0x11 || ch == 0x1E || ch == 0x15) { k += 1; continue; }
        if (ch >= 0x20 && ch != 0x7F) drawn++;
    }
    return drawn;
}
static int g_boxCur = -1;
static uint32_t g_boxAt = 0;
static int PauseBox(char* q, size_t cap, uint32_t* at)
{
    q[0] = 0;
    uint32_t holder = u32(PAUSE_TABLES);
    if (!PdmHeap(holder)) return -1;
    holder += 0x10u;
    uint32_t count = u32(holder), tbl = u32(holder + 4u);
    if (!RamPtr(tbl) || count > 0x400u) return -1;
    for (int w = 0; w < PAUSE_KINDS; w++) {
        PauseDef pd;
        if (!PauseAt(w, &pd) || !pd.box) continue;
        uint32_t b = pd.box, cur = u32(b + 0x0Cu);
        if (u32(b + 0x04u) != 1u || cur > 1u) continue;
        if (u32(b + 0x28u) != b || u32(b + 0x40u) != b || u32(b + 0x5Cu) != b) continue;
        uint32_t t = u32(b + 0x7Cu);
        if (!PdmHeap(t)) continue;
        uint32_t len = u32(t + 4u);
        for (uint32_t m = 0; len && m < count; m++) {
            size_t shown;
            if (MsgDrawn(tbl, (int) m) != len || !MsgLine(tbl, (int) m, q, cap, &shown) || !strchr(q, '?')) continue;
            *at = b;
            return (int) cur;
        }
        q[0] = 0;
    }
    return -1;
}
static bool SayFieldBox(bool where, oga::Priority pri)
{
    char q[256], line[300];
    uint32_t at;
    int cur = PauseBox(q, sizeof q, &at);
    if (cur < 0) return false;
    snprintf(line, sizeof line, "%s%s %s.", where ? "Paused. " : "", q, cur == 0 ? "Yes" : "No");
    SayGrouped(line, kGroupPause, pri);
    return true;
}
static void FieldBoxFrame(void)
{
    char q[256];
    uint32_t at = 0;
    int cur = PauseBox(q, sizeof q, &at);
    if (cur < 0) at = 0;
    if (cur == g_boxCur && at == g_boxAt) return;
    bool fresh = g_boxCur < 0 || at != g_boxAt;
    g_boxCur = cur; g_boxAt = at;
    if (cur < 0) return;
    if (fresh) SayFieldBox(false, oga::Priority::Normal);
    else SayGrouped(cur == 0 ? "Yes" : "No", kGroupPause, oga::Priority::Normal);
}
static void PauseReset(void) { g_pauseSaid = -1; g_pauseRow = -1; g_boxCur = -1; g_boxAt = 0; }

// ---- The Help Manual (addendum 80) ----
// The field pause's Help Manual row opens a list of topics ("World Map": The Basics, Saves,
// ...) and Cross opens a topic's pages, Left and Right turn them. The manual's block is
// *(0x08B84B4C) while it is open (0 once it closes; Customization uses the same word for
// something else), and 0x08B84B40 holds the handle of its "mess pak". In the block:
// +0x000 its state (6 the list, 14 a page), +0xEDC the pak handle again and +0xEE0 the table
// (9 on the world map; line 0 is the header), +0x018 the topic count (u16) and from +0x01A
// one 0x1C-byte record a topic: u16 +6 its page count, +8 its title line, +10 its page lines.
// The list's cursor object is at +0x10A0 (+4 the row, +0x2C pointing back at it), the page
// cursor's at +0x10E8 (+4 the page, +0xC the last page). The open page's title text object is
// at +0xF28 (+4 its length).
static uint32_t PakTable(uint32_t handle, uint32_t t);
static const uint32_t MAN_BLOCK = 0x08B84B4Cu, MAN_HANDLE = 0x08B84B40u;
static const uint32_t MAN_LIST = 6u, MAN_PAGE = 14u, MAN_MAX_TOPICS = 16u, MAN_MAX_PAGES = 9u;
static const char* const kGroupManual = "manual";
static int g_manKey = -1, g_manRow = -1, g_manPage = -1;
static uint32_t g_manBlock = 0;
struct ManView { uint32_t tbl, state; int row, rows, page, pages; char header[64], title[128]; };
static uint32_t FieldShopBlock(void);   // the field Moogle Shop is up (addendum 190)
// The open manual: false when none is up (or the block fails its checks).
static bool ManualView(ManView* v)
{
    uint32_t b = u32(MAN_BLOCK);
    if (!PdmHeap(b) || u32(b + 0x10CCu) != b + 0x10A0u) return false;
    uint32_t h = u32(b + 0xEDCu);
    // Customization's manual keeps its handle at MAN_HANDLE; the field Moogle Shop opens the same
    // kind of block with the help file's handle (table 5, the Shop pages) and no copy there.
    if (h != u32(MAN_HANDLE) && !(h && FieldShopBlock())) return false;
    v->tbl = PakTable(h, u32(b + 0xEE0u));
    v->state = u32(b);
    // The field Moogle Shop's manual block (the one opened over ctrl state 13) counts its two
    // states one higher: live 7 is the topic list and 15 a page, where Customization's manual
    // reads 6 and 14 (closed is state 1).
    if (h != u32(MAN_HANDLE)) {
        if (v->state == MAN_LIST + 1u) v->state = MAN_LIST;
        else if (v->state == MAN_PAGE + 1u) v->state = MAN_PAGE;
    }
    if (!v->tbl || (v->state != MAN_LIST && v->state != MAN_PAGE)) return false;
    v->rows = (int) g_host->read16(g_host->ctx, b + 0x18u);
    v->row = (int) u32(b + 0x10A4u);
    if (v->rows > (int) MAN_MAX_TOPICS || v->row < 0 || v->row >= v->rows) return false;
    uint32_t rec = b + 0x1Au + 0x1Cu * (uint32_t) v->row;
    v->pages = (int) g_host->read16(g_host->ctx, rec + 6u);
    v->page = v->state == MAN_PAGE ? (int) u32(b + 0x10ECu) : -1;
    if (v->pages < 1 || v->pages > (int) MAN_MAX_PAGES) return false;
    if (v->state == MAN_PAGE && (v->page < 0 || v->page >= v->pages || (int) u32(b + 0x10F4u) != v->pages - 1)) return false;
    size_t shown;
    if (!MsgLine(v->tbl, (int16_t) g_host->read16(g_host->ctx, rec + 8u), v->title, sizeof v->title, &shown)) return false;
    if (v->state == MAN_PAGE) {
        uint32_t t = u32(b + 0xF28u);            // the page's title, as drawn
        if (!PdmHeap(t) || u32(t + 4u) != shown) return false;
    }
    if (!MsgLine(v->tbl, 0, v->header, sizeof v->header, &shown)) v->header[0] = 0;
    return true;
}
// The open page's text, or "" when there is none.
static void ManualPage(const ManView& v, char* out, size_t cap)
{
    out[0] = 0;
    uint32_t b = u32(MAN_BLOCK), rec = b + 0x1Au + 0x1Cu * (uint32_t) v.row;
    size_t shown;
    if (v.page >= 0) MsgLine(v.tbl, (int16_t) g_host->read16(g_host->ctx, rec + 10u + 2u * (uint32_t) v.page), out, cap, &shown);
}
static bool SayManual(bool where, bool arrival, oga::Priority pri)
{
    ManView v;
    if (!ManualView(&v)) return false;
    char line[1800], head[128], text[1500];
    snprintf(head, sizeof head, "Help Manual%s%s. ", v.header[0] ? ", " : "", v.header);
    if (v.state == MAN_LIST) {
        snprintf(line, sizeof line, "%s%s, %d of %d.", where || arrival ? head : "", v.title, v.row + 1, v.rows);
    } else {
        char pg[32];
        pg[0] = 0;
        if (v.pages > 1) snprintf(pg, sizeof pg, "%sage %d of %d", arrival ? ", p" : "P", v.page + 1, v.pages);
        ManualPage(v, text, sizeof text);
        if (arrival) snprintf(line, sizeof line, "%s%s%s. %s", where ? head : "", v.title, pg, text);
        else snprintf(line, sizeof line, "%s. %s", pg[0] ? pg : v.title, text);
    }
    SayGrouped(line, kGroupManual, pri);
    return true;
}
static void ManualFrame(void)
{
    ManView v;
    uint32_t b = u32(MAN_BLOCK);
    if (b != g_manBlock) { g_manBlock = b; g_manKey = -1; }
    if (!ManualView(&v)) return;          // a frame between screens keeps what was said
    int key = (int) v.state;
    if (g_manKey < 0) { g_manKey = key; g_manRow = v.row; g_manPage = v.page; SayManual(false, true, oga::Priority::Normal); return; }
    if (key != g_manKey || v.row != g_manRow) {
        bool open = key == (int) MAN_PAGE;      // a topic opened (or another row's list line)
        g_manKey = key; g_manRow = v.row; g_manPage = v.page;
        SayManual(false, open, oga::Priority::Normal);
        return;
    }
    if (v.page != g_manPage) { g_manPage = v.page; SayManual(false, false, oga::Priority::Normal); }
}
static void ManualReset(void) { g_manKey = -1; g_manRow = -1; g_manPage = -1; }

// ---- The start menu's help lines and submenus (addendum 95) ----
// The start menu draws from one list of text objects, 0x096AEA78 + 4 * i (+4 the drawn length,
// +0xC the colour, alpha in the top byte: 0 hidden), with the handle of its "mess pak" just
// before it at 0x096AEA74; table 0 of that pak holds every label and help line. The main rows
// are slots 0 to 6 in screen order (Story Mode, Battle Mode, Data Config, Communications Mode,
// Collection, PP Catalog, Options; slot 5 is half alpha while PP Catalog is greyed). The
// submenu rows are slots 21 to 31, one per entry wherever it is listed, and only the rows on
// offer are drawn: Battle Mode showed 21, 22 and 23, Communications Mode 25 to 29, Collection
// 31 alone while Museum is locked. The row under the cursor is drawn again at slot 32 + k (and
// 43 + k), so the submenu's cursor (the k-th row drawn) has to agree with that copy before a
// row is read. Measured on the disc 2026-12-07 with the copy memstick's save.
static const uint32_t MENU_PAK = 0x096AEA74u, MENU_SLOTS = 0x096AEA78u;
static const int MSUB_FIRST = 21, MSUB_LIT = 32;
struct MenuRow { int slot, help; const char* name; };
static const MenuRow kMainRows[7] = {
    { 0, 17, "Story Mode" }, { 1, 67, "Battle Mode" }, { 3, 21, "Communications Mode" },
    { 5, 27, "PP Catalog" }, { 4, 28, "Collection" }, { 2, 29, "Data Config" }, { 6, 30, "Options" },
};
static const MenuRow kSubRows[11] = {
    { 21, 20, "Quick Battle (1-on-1)" }, { 22, 73, "Quick Battle (Party)" }, { 23, 18, "Arcade Mode" },
    { 24, 19, "Labyrinth" }, { 25, 22, "Online Lobby" }, { 26, 71, "Group Battle" },
    { 27, 23, "Friend Cards" }, { 28, 25, "Artifacts" }, { 29, 26, "Communications" },
    { 30, 68, "Museum" }, { 31, 69, "Creation" },
};
static uint32_t MenuSlot(int i)
{
    uint32_t t = u32(MenuA(MENU_SLOTS + 4u * (uint32_t) i));
    return PdmHeap(t) ? t : 0;
}
static bool MenuLit(int i) { uint32_t t = MenuSlot(i); return t && (u32(t + 0xCu) >> 24) != 0; }
// The characters and icons a pak line draws (not line breaks, colour codes or the code that
// ends a colour), or -1 when the line is out of reach.
static int PakDrawn(uint32_t tbl, int line)
{
    if (!RamPtr(tbl) || line < 0) return -1;
    uint32_t n = g_host->read16(g_host->ctx, tbl);
    if ((uint32_t) line >= n) return -1;
    uint32_t off = g_host->read16(g_host->ctx, tbl + 2u + 2u * (uint32_t) line);
    if (off <= n) return -1;
    uint32_t a = tbl + 2u * off, units = g_host->read16(g_host->ctx, a) / 2u;
    if (units > 1024u) return -1;
    int drawn = 0;
    for (uint32_t k = 0; k < units; k++) {
        uint32_t ch = g_host->read16(g_host->ctx, a + 2u + 2u * k);
        if (ch == 0) break;
        if (ch == 0x10) { k += 2; continue; }
        if (ch == 0x1F) { k++; continue; }   // a report's aqua term, not drawn (addendum 140)
        if (ch == 0x1E) { drawn++; k++; continue; }
        if (ch == '\n' || ch < 0x20) continue;
        drawn++;
    }
    return drawn;
}
// "Name. Help line." The help line comes only when the row's own slot draws the name's length,
// so a pak or a list that is not the start menu's adds nothing; the name alone otherwise.
static void MenuRowLine(const MenuRow& r, char* out, size_t cap)
{
    snprintf(out, cap, "%s", r.name);
    uint32_t t = MenuSlot(r.slot);
    if (!t || u32(t + 4u) != (uint32_t) strlen(r.name)) return;
    uint32_t tbl = PakTable(u32(MenuA(MENU_PAK)), 0);
    char help[256];
    size_t shown;
    if (!tbl || !MsgLine(tbl, r.help, help, sizeof help, &shown) || !help[0]) return;
    snprintf(out, cap, "%s. %s", r.name, help);
}
// PP Catalog (main row 3) takes a cursor step while it is greyed out. Its slot is then drawn at
// half alpha (0x7E against 0xFD for the others, measured on the disc 2026-12-07) and the help
// bar says line 34, "You cannot select this yet." Without its slot the row stays silent.
static const int MAIN_GREYED = 3, LINE_LOCKED = 34;
static bool SayMain(int m, oga::Priority pri)
{
    char line[320];
    if (m == MAIN_GREYED) {
        uint32_t t = MenuSlot(kMainRows[m].slot);
        uint32_t alpha = t ? u32(t + 0xCu) >> 24 : 0;
        if (!alpha) return false;
        if (alpha < 0xC0u) {
            char help[128];
            size_t shown;
            uint32_t tbl = PakTable(u32(MenuA(MENU_PAK)), 0);
            if (!tbl || !MsgLine(tbl, LINE_LOCKED, help, sizeof help, &shown) || !help[0])
                snprintf(help, sizeof help, "You cannot select this yet.");
            snprintf(line, sizeof line, "%s. %s", kMainRows[m].name, help);
            SayLine(line, pri);
            return true;
        }
    }
    MenuRowLine(kMainRows[m], line, sizeof line);
    SayLine(line, pri);
    return true;
}
// Circle on the main menu asks "Save and return to the title screen?" (line 58) in a box drawn
// at slot 81, which only holds a text object while the box is up. Its cursor is 0x096AECEC
// (tag 9 before it, the last index 1 two words after): 0 Yes, 1 No; it opens on No.
static const uint32_t QUIT_CURSOR = 0x096AECECu;
static const int QUIT_SLOT = 81, QUIT_LINE = 58;
static int QuitIndex(void)
{
    if (MainIndex() < 0 || !MenuLit(QUIT_SLOT)) return -1;
    if (u32(MenuA(QUIT_CURSOR - 4u)) != 9u || u32(MenuA(QUIT_CURSOR + 8u)) != 1u) return -1;
    uint32_t i = u32(MenuA(QUIT_CURSOR)), tbl = PakTable(u32(MenuA(MENU_PAK)), 0);
    if (i > 1u || !tbl || PakDrawn(tbl, QUIT_LINE) != (int) u32(MenuSlot(QUIT_SLOT) + 4u)) return -1;
    return (int) i;
}
static void SayQuit(int q, bool whole, oga::Priority pri)
{
    const char* row = q == 0 ? "Yes" : "No";
    char ask[128], line[192];
    size_t shown;
    if (!whole || !MsgLine(PakTable(u32(MenuA(MENU_PAK)), 0), QUIT_LINE, ask, sizeof ask, &shown) || !ask[0]) { SayLine(row, pri); return; }
    snprintf(line, sizeof line, "%s %s", ask, row);
    SayLine(line, pri);
}
// -2 no submenu drawn, -1 one is opening, closing or moving, else the kSubRows index of the row
// under the cursor.
static int SubIndex(void)
{
    if (MainIndex() < 0) return -2;
    int vis[11], n = 0, lit = -1, lits = 0;
    for (int k = 0; k < (int) MSUB_ROWS; k++) {
        if (MenuLit(MSUB_FIRST + k)) vis[n++] = k;
        if (MenuLit(MSUB_LIT + k)) { lit = k; lits++; }
    }
    if (n == 0) return -2;
    uint32_t cur = u32(MenuA(SETUP_ID));
    // The copy at 32+k is the row under the cursor, and it is the game's own indicator: kSubRows
    // lists the rows by slot number, which is not the display order (Collection shows Creation,
    // slot 31, above Museum, slot 30), so the copy is trusted and vis[cur] is not compared.
    if (!SubWords(cur) || n != (int) u32(MenuA(MSUB_MAX)) + 1 || lits != 1) return -1;
    (void) vis;
    return lit;
}
static void SaySub(int s, oga::Priority pri)
{
    char line[320];
    MenuRowLine(kSubRows[s], line, sizeof line);
    SayLine(line, pri);
}

// ---- Quick Battle's Player Select and CPU Select (addendum 96) ----
// Quick Battle (1-on-1) puts its select screen's manager at 0x096AEAE8, in the menu arena the
// start menu used: the same pointer twice, then the manager's list head 0x096AEAF0 (its +0x1C
// points back there) and the screen's pak handle at 0x096AEAF8. The manager's +4 is 2 on
// Player Select (its box included) and 6 on CPU Select; its +0x28 is the screen object, whose
// +0x590 holds that pak handle again. Measured on the disc 2026-12-07; leaving the screen the
// start menu writes its text pointers over all of these.
static const uint32_t QB_MGR = 0x096AEAE8u;
static const uint32_t QB_PAK = 0x590u, QB_SLOTS = 0x594u, QB_CURSOR = 0x5FCu, QB_KEY = 0x600u, QB_BOX = 0x604u;
// +0x5FC holds the select index (-2 on the "?" cell, the pick once a random box is up) and
// +0x600 the highlighted cell's key, the second halfword of the cells' 8-byte records (10 to
// a row: {used, key, index, ...}).
static const uint32_t QB_CELLS = 0x678u, QB_CELL_COUNT = 40u;
static const uint32_t QB_ON = 0x400u;                           // a text slot's +0x10 bit while it is drawn
static const uint32_t QB_RANDOM_INDEX = 0xFFFEu;                // the "?" cell
static const int QB_PLAYER = 2, QB_CPU = 6;
// The screen's own state word, +0x5EC with a copy at +0x5F0: 0x2BF1 on Player Select's grid,
// 0x6800 on its "?" cell, 0x113F4 with its box up, 0x2B11 and 0x11314 on CPU Select's. It
// reads 0 for the frames between (a box closing on Yes), when the manager's +4 already names
// the next state. Only its zero and its box bit are used.
static const uint32_t QB_STATE = 0x5ECu, QB_STATE_BOX = 0x10000u;
// The overlay's character table: 12-byte entries, the select index first; +6 is the
// character's number in the screen's pak (its description line in table 2), +8 its id in the
// save. Its values were checked against every panel and description shown on the disc.
static const uint32_t QB_CHARS = 0x08A864D0u, QB_CHAR_MAX = 32u;
static const int QB_T_LABELS = 0, QB_T_DESC = 2, QB_T_LOOKS = 6, QB_T_SETS = 7;
static const int QB_ASK_PLAY = 0, QB_ASK_FIGHT = 1, QB_LINE_RANDOM = 30, QB_LINE_RANDOM_HELP = 53;
static const int QB_SETS = 5, QB_SET_SLOT = 6, QB_LOOK_SLOT = 4, QB_ASK_SLOT = 0, QB_DESC_SLOT = 1, QB_HELP_SLOT = 2;
// The save's character records: the id's place in the byte list 0x089CBC98 (31 entries) picks
// the record *(0x089D712C) + 0xF58 + 1912 * place, whose byte +0x774 is the look shown; the
// overlay turns it into a line of pak table 6 through the halfwords at 0x08A85B92.
static const uint32_t QB_SAVE = 0x089D712Cu, QB_ORDER = 0x089CBC98u, QB_ORDER_LEN = 31u;
static const uint32_t QB_REC_FIRST = 0xF58u, QB_REC_SIZE = 1912u, QB_REC_LOOK = 0x774u, QB_LOOK_LINES = 0x08A85B92u, QB_LOOK_MAX = 16u;

static uint32_t QbObj(int* mode, uint32_t* pakOut)
{
    uint32_t s = u32(QB_MGR);
    if (!PdmHeap(s) || s != u32(QB_MGR + 4u) || u32(s + 0x1Cu) != QB_MGR + 8u) return 0;
    uint32_t o = u32(s + 0x28u), pak = u32(QB_MGR + 0x10u);
    if (!PdmHeap(o) || !pak || u32(o + QB_PAK) != pak) return 0;
    uint32_t tbl = PakTable(pak, QB_T_LABELS);
    if (PakDrawn(tbl, QB_ASK_PLAY) <= 0 || PakDrawn(tbl, QB_ASK_FIGHT) <= 0) return 0;
    int st = (int) u32(s + 4u);
    if (st != QB_PLAYER && st != QB_CPU) return 0;
    *mode = st; *pakOut = pak;
    return o;
}
static uint32_t QbSlot(uint32_t o, int i) { uint32_t t = u32(o + QB_SLOTS + 4u * (uint32_t) i); return PdmHeap(t) ? t : 0; }
static bool QbShown(uint32_t o, int i) { uint32_t t = QbSlot(o, i); return t && (u32(t + 0x10u) & QB_ON); }
static int QbLen(uint32_t o, int i) { uint32_t t = QbSlot(o, i); return t ? (int) u32(t + 4u) : -1; }
// The character table entry for a select index, or 0 when its numbers are out of range.
static uint32_t QbChar(uint32_t idx)
{
    if (idx >= QB_CHAR_MAX) return 0;
    uint32_t e = QB_CHARS + 12u * idx;
    int d = s16(e + 6u), id = s16(e + 8u);
    return d >= 1 && d <= (int) QB_CHAR_MAX && id >= 1 && id <= (int) QB_CHAR_MAX ? e : 0;
}
// The name's line in table 0: the original cast follow "Customization" (6 + d), Chaos stands
// apart, the 012 cast follow the Party lines (33 + d) and Feral Chaos comes last.
static int QbNameLine(int d) { return d <= 22 ? 6 + d : d == 23 ? 65 : d <= 31 ? 33 + d : 121; }

struct QbView {
    int mode = -1;          // QB_PLAYER or QB_CPU, -1 off the screen
    bool box = false;       // the "Play as / Fight against this character?" box is up
    int ask = -1, yes = -1; // its line and cursor (0 Yes, 1 No)
    int cell = -1;          // select index under the cursor, -2 the random cell
    int d = -1;             // the character's pak number
    int look = -1, set = -1;
    uint32_t o = 0, pak = 0;
    // The pak's tables: Quick Battle's own numbers, or Data Config's for its Party screens.
    int tNames = QB_T_LABELS, tDesc = QB_T_DESC, tLooks = QB_T_LOOKS, tSets = QB_T_SETS;
};
static int QbLook(uint32_t o, uint32_t e, uint32_t pak, int tLooks)
{
    if (!QbShown(o, QB_LOOK_SLOT)) return -1;
    uint32_t base = u32(QB_SAVE);
    if (!PdmHeap(base)) return -1;
    int id = s16(e + 8u);
    for (uint32_t p = 0; p < QB_ORDER_LEN; p++) {
        if (g_host->read8(g_host->ctx, QB_ORDER + p) != (uint32_t) id) continue;
        uint32_t v = g_host->read8(g_host->ctx, base + QB_REC_FIRST + QB_REC_SIZE * p + QB_REC_LOOK);
        if (v >= QB_LOOK_MAX) return -1;
        int line = s16(QB_LOOK_LINES + 2u * v);
        return PakDrawn(PakTable(pak, (uint32_t) tLooks), line) == QbLen(o, QB_LOOK_SLOT) ? line : -1;
    }
    return -1;
}
static int QbSet(uint32_t o, uint32_t pak, int tSets)
{
    uint32_t tbl = PakTable(pak, (uint32_t) tSets);
    for (int k = 0; k < QB_SETS; k++)
        if (QbShown(o, QB_SET_SLOT + 2 * k)) return PakDrawn(tbl, k) == QbLen(o, QB_SET_SLOT + 2 * k) ? k : -1;
    return -1;
}
// False while the screen is between states (a cursor half-moved, the box's text not laid out).
static bool QbRead(QbView* v)
{
    *v = QbView();
    int mode = -1;
    uint32_t pak = 0;
    uint32_t o = QbObj(&mode, &pak);
    if (!o) return true;
    uint32_t f = u32(o + QB_STATE);
    if (!f || f != u32(o + QB_STATE + 4u)) return false;
    // On the grid the cell under the hand is the one whose key matches +0x600 (the cursor
    // word keeps a random pick's index after its box is closed); in the box it is the cursor.
    uint32_t cur = u32(o + QB_CURSOR), key = u32(o + QB_KEY), want = cur;
    if (!(f & QB_STATE_BOX)) {
        uint32_t c = 0;
        for (; c < QB_CELL_COUNT; c++) {
            uint32_t r = o + QB_CELLS + 8u * c;
            if (g_host->read16(g_host->ctx, r) == 1u && g_host->read16(g_host->ctx, r + 2u) == key) break;
        }
        if (c == QB_CELL_COUNT) return false;
        want = g_host->read16(g_host->ctx, o + QB_CELLS + 8u * c + 4u);
        if (want != QB_RANDOM_INDEX && want != cur) return false;
    }
    v->o = o; v->pak = pak; v->mode = mode;
    if (want == QB_RANDOM_INDEX) {
        // The "?" cell's key moves a frame or two before its line is drawn (measured on the disc).
        if (PakDrawn(PakTable(v->pak, QB_T_LABELS), QB_LINE_RANDOM_HELP) != QbLen(o, QB_HELP_SLOT) || !QbShown(o, QB_HELP_SLOT)) return false;
        v->cell = -2;
    } else {
        uint32_t e = QbChar(cur);
        if (!e) return false;
        v->cell = (int) cur; v->d = s16(e + 6u);
        if (mode == QB_PLAYER) { v->look = QbLook(o, e, v->pak, v->tLooks); v->set = QbSet(o, v->pak, v->tSets); }
    }
    if (QbShown(o, QB_ASK_SLOT) != ((f & QB_STATE_BOX) != 0)) return false;
    if (f & QB_STATE_BOX) {
        uint32_t tbl = PakTable(v->pak, QB_T_LABELS), yes = u32(o + QB_BOX);
        int n = QbLen(o, QB_ASK_SLOT);
        int ask = PakDrawn(tbl, QB_ASK_PLAY) == n ? QB_ASK_PLAY : PakDrawn(tbl, QB_ASK_FIGHT) == n ? QB_ASK_FIGHT : -1;
        if (ask < 0 || yes > 1u || v->d < 0 || !QbShown(o, QB_DESC_SLOT)) return false;
        if (PakDrawn(PakTable(v->pak, QB_T_DESC), v->d) != QbLen(o, QB_DESC_SLOT)) return false;
        v->box = true; v->ask = ask; v->yes = (int) yes;
    }
    return true;
}
static void QbAdd(char* out, size_t cap, const char* s)
{
    if (!s || !*s) return;
    size_t n = strlen(out);
    snprintf(out + n, n < cap ? cap - n : 0, "%s%s", n ? " " : "", s);
}
static void QbPak(const QbView& v, int t, int line, char* out, size_t cap)
{
    size_t shown;
    if (!MsgLine(PakTable(v.pak, (uint32_t) t), line, out, cap, &shown)) out[0] = 0;
}
// "[Mimic] Mimes the attacks..." as "Mimic. Mimes the attacks...".
static void QbDesc(const QbView& v, char* out, size_t cap)
{
    char raw[256];
    QbPak(v, v.tDesc, v.d, raw, sizeof raw);
    const char* close = raw[0] == '[' ? strchr(raw, ']') : nullptr;
    if (!close) { snprintf(out, cap, "%s", raw); return; }
    int n = (int) (close - raw - 1);
    while (n > 0 && raw[n] == ' ') n--;
    const char* rest = close + 1;
    while (*rest == ' ') rest++;
    snprintf(out, cap, "%.*s.%s%s", n, raw + 1, *rest ? " " : "", rest);
}
static void QbName(const QbView& v, char* out, size_t cap)
{
    if (v.cell == -2) QbPak(v, v.tNames, QB_LINE_RANDOM, out, cap);
    else QbPak(v, v.tNames, QbNameLine(v.d), out, cap);
}
static void QbLookLine(const QbView& v, char* out, size_t cap)
{
    char s[48];
    out[0] = 0;
    if (v.look < 0) return;
    QbPak(v, v.tLooks, v.look, s, sizeof s);
    if (s[0]) snprintf(out, cap, "Look: %s.", s);
}
static void QbSetLine(const QbView& v, char* out, size_t cap)
{
    char s[48];
    out[0] = 0;
    if (v.set < 0) return;
    QbPak(v, v.tSets, v.set, s, sizeof s);
    if (s[0]) snprintf(out, cap, "%s.", s);
}
// The cell: "Bartz Klauser. Look: Normal. Set A." on Player Select, the name alone on CPU
// Select, "Random. A selectable character is chosen at random." on the "?". With full, the
// character's description follows.
static void QbCellLine(const QbView& v, bool full, char* out, size_t cap)
{
    char s[256];
    out[0] = 0;
    QbName(v, s, sizeof s);
    if (!s[0]) return;
    snprintf(out, cap, "%s.", s);
    if (v.cell == -2) {
        QbPak(v, v.tNames, QB_LINE_RANDOM_HELP, s, sizeof s);
        QbAdd(out, cap, s);
        return;
    }
    QbLookLine(v, s, sizeof s); QbAdd(out, cap, s);
    QbSetLine(v, s, sizeof s); QbAdd(out, cap, s);
    if (full) { QbDesc(v, s, sizeof s); QbAdd(out, cap, s); }
}
static void QbBoxLine(const QbView& v, bool whole, char* out, size_t cap)
{
    char s[256];
    out[0] = 0;
    if (whole) {
        QbName(v, s, sizeof s);
        if (s[0]) { snprintf(out, cap, "%s.", s); }
        QbDesc(v, s, sizeof s); QbAdd(out, cap, s);
        QbPak(v, v.tNames, v.ask, s, sizeof s); QbAdd(out, cap, s);
    }
    QbAdd(out, cap, v.yes == 0 ? "Yes" : "No");
}
static const char* QbTitle(int mode) { return mode == QB_PLAYER ? "Player Select." : "CPU Select."; }
static QbView g_qb;
static void QbReset(void) { g_qb = QbView(); }
// True while the select screen is up.
static bool QbFrame(void)
{
    QbView v;
    if (!QbRead(&v)) return true;
    const QbView& p = g_qb;
    char line[640], s[512];
    line[0] = 0;
    if (v.mode < 0) { g_qb = v; return false; }
    if (v.box) {
        if (!p.box || p.mode != v.mode) QbBoxLine(v, true, line, sizeof line);
        else if (v.yes != p.yes) QbBoxLine(v, false, line, sizeof line);
    } else if (v.mode != p.mode || p.box) {
        if (v.mode != p.mode) snprintf(line, sizeof line, "%s", QbTitle(v.mode));
        QbCellLine(v, false, s, sizeof s);
        QbAdd(line, sizeof line, s);
    } else if (v.cell != p.cell) {
        QbCellLine(v, false, line, sizeof line);
    } else {
        if (v.look != p.look) QbLookLine(v, line, sizeof line);
        if (v.set != p.set) { QbSetLine(v, s, sizeof s); QbAdd(line, sizeof line, s); }
    }
    g_qb = v;
    if (line[0]) SayLine(line, oga::Priority::Normal);
    return true;
}
static bool SayQb(oga::Priority pri)
{
    QbView v;
    if (!QbRead(&v) || v.mode < 0) return false;
    char line[640], s[512];
    if (v.box) QbBoxLine(v, true, line, sizeof line);
    else {
        snprintf(line, sizeof line, "%s", QbTitle(v.mode));
        QbCellLine(v, true, s, sizeof s);
        QbAdd(line, sizeof line, s);
    }
    SayLine(line, pri);
    return true;
}

// ---- Quick Battle's battle setup (addendum 96) ----
// After CPU Select the setup screen (Enter Battle, Stage, Strength, Level, Type, Rules) hangs
// its object at 0x096AEB34 (twice), with its list head at 0x096AEB3C and the pak handle at
// 0x096AEB44, which the object keeps again at +0x564. Its row list is the usual menu widget at
// +0x1DF0 (cursor +4, first row +0x20, last +0x24: 0..5). The settings sit at +0x710 as bytes,
// in their own order (0 stage, 1 level, 2 type, 3 strength, 5 rules): the value at +r, the
// option count at +6+r, and the option list at +0x11+64r. An option b names a 12-byte record
// in the overlay's table *(0x08AB2344 + 8r) (its count after it): +4 the line, +8 which of the
// list head's tables (+0xC + 4t) holds it. Level shows its number past Auto, and Rules a rule
// set's own name (UTF-16, +0x194 + 340 (b - 1)) where its list entry is not 0. Each value is
// drawn by the object's text slot +0x4D8 + 4r. Measured on the disc 2026-12-07.
static const uint32_t QS_MGR = 0x096AEB34u, QS_LIST = 0x096AEB3Cu, QS_PAK = 0x096AEB44u;
static const uint32_t QS_OBJ_PAK = 0x564u, QS_ROWS = 0x1DF0u, QS_DATA = 0x710u, QS_SLOTS = 0x4D8u;
static const uint32_t QS_OPTIONS = 0x08AB2344u, QS_RULE_NAMES = 0x194u, QS_RULE_SIZE = 340u, QS_RULE_SETS = 15u;
static const int QS_LAST_ROW = 5, QS_LEVEL = 1, QS_RULES = 5, QS_ENTER = 29;
struct QsRow { int data; const char* label; };
static const QsRow kQsRows[6] = {
    { -1, nullptr }, { 0, "Stage" }, { 3, "Strength (CPU)" }, { 1, "Level (CPU)" }, { 2, "Type (CPU)" }, { 5, "Rules" },
};
static uint32_t QsObj(void)
{
    uint32_t s = u32(QS_MGR), pak = u32(QS_PAK);
    if (!PdmHeap(s) || s != u32(QS_MGR + 4u) || !pak || u32(s + QS_OBJ_PAK) != pak) return 0;
    uint32_t w = s + QS_ROWS;
    if (u32(w + 0x20u) != 0u || u32(w + 0x24u) != (uint32_t) QS_LAST_ROW || u32(w + 4u) > (uint32_t) QS_LAST_ROW) return 0;
    return s;
}
static int s8at(uint32_t a) { return (int8_t) g_host->read8(g_host->ctx, a); }
// Where a settings block lives: its data bytes, its text slots, the pak and the list of the
// pak's tables the options name. Quick Battle's setup and the party setup's per-match box
// (addendum 105) keep the same layout in different objects.
struct QsSrc { uint32_t data, slots, pak, tables; };
// Option v of settings row r, as drawn: false when the text's length does not match.
static bool QsOption(const QsSrc& q, int r, int v, int drawn, char* out, size_t cap)
{
    uint32_t d = q.data;
    int b = s8at(d + 0x11u + 64u * (uint32_t) r + (uint32_t) v);
    out[0] = 0;
    if (r == QS_LEVEL && v > 0) {
        snprintf(out, cap, "%d", v);
        return (int) strlen(out) == drawn;
    }
    if (r == QS_RULES && b > 0 && (uint32_t) (b - 1) < QS_RULE_SETS) {
        uint32_t a = d + QS_RULE_NAMES + QS_RULE_SIZE * (uint32_t) (b - 1);
        size_t len = 0;
        int k = 0;
        for (; k < 32; k++) {
            uint32_t ch = g_host->read16(g_host->ctx, a + 2u * (uint32_t) k);
            if (ch < 0x20u || (ch >= 0xD800u && ch <= 0xDFFFu) || !PutUtf8(out, &len, cap, ch)) break;
        }
        out[len] = 0;
        return k == drawn && g_host->read16(g_host->ctx, a + 2u * (uint32_t) k) == 0 && out[0];
    }
    uint32_t t = u32(QS_OPTIONS + 8u * (uint32_t) r), cnt = u32(QS_OPTIONS + 8u * (uint32_t) r + 4u);
    if (b < 0 || (uint32_t) b >= cnt || cnt > 256u || !RamPtr(t)) return false;
    uint32_t rec = t + 12u * (uint32_t) b, which = u32(rec + 8u);
    if (which > 4u) return false;
    uint32_t tbl = PakTable(q.pak, u32(q.tables + 4u * which));
    int line = (int) g_host->read16(g_host->ctx, rec + 4u);
    size_t shown;
    if (PakDrawn(tbl, line) != drawn || !MsgLine(tbl, line, out, cap, &shown)) return false;
    return out[0] != 0;
}
// The value shown on a settings row, its place and the option count; false when the drawn
// text's length does not match.
static bool QsValueAt(const QsSrc& q, int r, char* out, size_t cap, int* place, int* count)
{
    int v = s8at(q.data + (uint32_t) r), n = s8at(q.data + 6u + (uint32_t) r);
    if (n <= 0 || v < 0 || v >= n) return false;
    *place = v + 1; *count = n;
    uint32_t slot = u32(q.slots + 4u * (uint32_t) r);
    if (!PdmHeap(slot)) return false;
    return QsOption(q, r, v, (int) u32(slot + 4u), out, cap);
}
static bool QsValue(uint32_t s, int r, char* out, size_t cap, int* place, int* count)
{
    QsSrc q = { s + QS_DATA, s + QS_SLOTS, u32(QS_PAK), QS_LIST + 0xCu };
    return QsValueAt(q, r, out, cap, place, count);
}
// "Stage: Old Chaos Shrine, 2 of 15." or with label false "Old Chaos Shrine, 2 of 15.";
// row 0 is "Enter Battle."
static bool QsRowLine(uint32_t s, int k, bool label, char* out, size_t cap)
{
    if (k == 0) {
        size_t shown;
        if (!MsgLine(PakTable(u32(QS_PAK), 0), QS_ENTER, out, cap, &shown) || !out[0]) return false;
        size_t n = strlen(out);
        snprintf(out + n, cap - n, ".");
        return true;
    }
    char v[96];
    int place = 0, count = 0;
    if (!QsValue(s, kQsRows[k].data, v, sizeof v, &place, &count)) return false;
    if (label) snprintf(out, cap, "%s: %s, %d of %d.", kQsRows[k].label, v, place, count);
    else snprintf(out, cap, "%s, %d of %d.", v, place, count);
    return true;
}
static int g_qsRow = -1;
static char g_qsValue[160] = "";
static void QsReset(void) { g_qsRow = -1; g_qsValue[0] = 0; }
// True while the setup screen is up.
static bool QsFrame(void)
{
    uint32_t s = QsObj();
    if (!s) { QsReset(); return false; }
    int k = (int) u32(s + QS_ROWS + 4u);
    char line[160];
    if (!QsRowLine(s, k, true, line, sizeof line)) return true;   // a value being redrawn
    if (k != g_qsRow) SayLine(line, oga::Priority::Normal);
    else if (strcmp(line, g_qsValue) != 0) {
        char v[160];
        if (QsRowLine(s, k, false, v, sizeof v)) SayLine(v, oga::Priority::Normal);
    }
    g_qsRow = k;
    snprintf(g_qsValue, sizeof g_qsValue, "%s", line);
    return true;
}
static bool SayQs(oga::Priority pri)
{
    uint32_t s = QsObj();
    if (!s) return false;
    char line[160];
    if (!QsRowLine(s, (int) u32(s + QS_ROWS + 4u), true, line, sizeof line)) return false;
    SayLine(line, pri);
    return true;
}

// ---- Quick Battle (Party): the party list, member select and Job Bonus Settings (addendum 104) ----
// The party screens hang one object P in the menu arena, its pointer twice at 0x096AEB6C (the
// list and the member screens) or at 0x096AEB74 (from CPU Select on). P keeps the select
// screen's pak handle at +0x714 and the numbers of the tables it reads at +0x718: 8 (party
// labels), 7, 9 (job names) and 10 (job descriptions). P+4 is 2 on the party list and 0xA once
// a party is being edited; P+0x740 is the list's cursor (Party A to E). Editing, P+0x704 and
// P+0x708 point to P+0xA80, whose +4 is 2 on the slot list (1st to 5th and OK, cursor
// P+0x10F8, 5 being OK), 4 with the character grid open and 8 on Job Bonus Settings. The
// party being edited is a copy at P+0x10AC in the save's record layout. The slot list's
// manager is at P+0x1140 (twice): its +4 is 0xA for Player Select, 0xB for CPU Select, and
// its +0x28 the grid, an object of Quick Battle's own select screen (addendum 96). Job Bonus
// Settings is at P+0xFA4 (twice): +4 2 its member list (cursor +0x8EC, 5 OK), 3 the job grid
// (row +0x938, column +0x964, two jobs a row). It works on its own copy of the party at +0x8A0,
// which takes a picked job at once; P+0x10AC catches up only on OK. Measured on the disc
// 2026-12-08. The block at P+0xA80 (E) holds the rest: the copy at E+0x62C, the cursor at
// E+0x678, the manager at E+0x6C0 and Job Bonus Settings at E+0x524. R on the battle setup
// (addendum 105) opens Job Bonus Settings in an object of the same kind, held twice at
// 0x096AEB7C, whose E is at P+0x1C00. Measured on the disc 2026-12-09.
// Data Config's Party Settings (addendum 111) builds the same object, held twice at 0x096AE5D0,
// with the same pak handle and its own table numbers in the same seven words (P+0x718: the
// party labels, the sets, the jobs, the job help, then the select screen's names,
// descriptions and looks): Quick Battle's 8, 7, 9, 10, 0, 2, 6, Data Config's 0, 1, 2, 3, 6,
// 5, 4. The tables hold the same lines either way.
static const uint32_t PTY_HOLDS[4] = { 0x096AEB6Cu, 0x096AEB74u, 0x096AEB7Cu, 0x096AE5D0u };
struct PtyTables { int labels, sets, jobs, jobHelp, names, desc, looks; };
static const PtyTables kPtyQb = { 8, 7, 9, 10, 0, 2, 6 }, kPtyDc = { 0, 1, 2, 3, 6, 5, 4 };
// Party Settings only (measured on the disc 2026-12-13): Cross on a party with members puts up
// Edit Party, Change Name, Delete Party (P+4 reads 3; the widget at P+0x744, tag 8, cursor
// +4, max 2 at +0xC; the label lines 0 to 2). Delete Party asks "Do you wish to delete this
// party?" (line 14; P+4 reads 5; the box at P+0x86C, tag 9, cursor +4 with 0 Yes and 1 No,
// max 1 at +0xC; it opens on No). Change Name shows the PSP's notice and then its keyboard
// (P+4 reads 4 throughout): the request at P+0x7DC (size 0x40, one field at +0x34 = P+0x81C),
// whose text pointers (+0x20 in, +0x28 out) point at P+0x770 only once the keyboard is up.
static const int PTY_DC_MENU = 3, PTY_DC_RENAME = 4, PTY_DC_DELETE = 5, PTY_ASK_DELETE = 14;
static const uint32_t PTY_MENU = 0x744u, PTY_BOX = 0x86Cu, PTY_OSK = 0x7DCu, PTY_OSK_DATA = 0x81Cu, PTY_OSK_TEXT = 0x770u;
static const uint32_t PTY_PAK = 0x714u, PTY_TABLES = 0x718u, PTY_CURSOR = 0x740u;
static const uint32_t PTY_EDIT_PTR = 0x704u, PTY_EDIT = 0xA80u, PTY_EDIT_SETUP = 0x1C00u;
static const uint32_t PTY_REC = 0x62Cu, PTY_SLOT = 0x678u, PTY_SEL = 0x6C0u, PTY_JOBS = 0x524u, PTY_JOB_REC = 0x8A0u;
static const uint32_t PTY_JOB_ROW = 0x8ECu, PTY_PICK_ROW = 0x938u, PTY_PICK_COL = 0x964u;
static const int PTY_LIST = 2, PTY_EDITING = 0xA, PTY_SUB_SLOTS = 2, PTY_SUB_GRID = 4, PTY_SUB_JOBS = 8;
static const int PTY_SIDE_PLAYER = 0xA, PTY_SIDE_CPU = 0xB, PTY_JOB_LIST = 2, PTY_JOB_PICK = 3;
// The save keeps the five parties from *(0x089D712C) + 0x3E75C, 0x48 bytes each: +0 used,
// +2 the member count (halfwords), +4 the name (UTF-16, 14 units with its end), and from +0x20
// five members {id, job}, the id the save's character id (0 none), the job -1 when unset.
static const uint32_t PTY_SAVE_PARTIES = 0x3E75Cu, PTY_PARTY_SIZE = 0x48u, PTY_NAME = 4u, PTY_NAME_MAX = 14u;
static const uint32_t PTY_MEMBERS = 0x20u, PTY_MEMBER_COUNT = 5u, PTY_JOB_COUNT = 16u;
// Lines: table 8 "Undecided" 3, "Party A" 4 to "Party E" 8, "Load party edit menu" 9, "OK"
// 10, "Job Bonus Settings" 21; table 0 the help under Player Select (105) and CPU Select (106),
// and the grid's two buttons on the "?" (54) and on the cell that clears slots (56). A party
// with members takes Triangle to edit (the corner's "Edit Party"); Cross goes to CPU Select.
static const int PTY_UNDECIDED = 3, PTY_PARTY_A = 4, PTY_LOAD_EDIT = 9, PTY_JOB_TITLE = 21;
static const int PTY_OK = 10, PTY_HELP_PLAYER = 105, PTY_HELP_CPU = 106, PTY_HELP_RANDOM = 54, PTY_HELP_RESET = 56;
static const uint32_t PTY_RESET_INDEX = 0xFFFDu;
static const char* const kOrdinals[5] = { "1st", "2nd", "3rd", "4th", "5th" };

enum PtyScreen { PTY_NONE = -1, PTY_S_LIST, PTY_S_SLOTS_PLAYER, PTY_S_SLOTS_CPU, PTY_S_GRID_PLAYER, PTY_S_GRID_CPU, PTY_S_JOBS, PTY_S_PICK, PTY_S_MENU, PTY_S_DELETE, PTY_S_RENAME };
struct PtyView {
    int screen = PTY_NONE;
    const PtyTables* t = &kPtyQb;   // the pak's tables; Data Config's when dc
    bool dc = false;
    uint32_t p = 0, e = 0, pak = 0;   // the object, its editing block
    int cursor = -1;        // the list's party, the slot, the member row, the job, the menu row or the box's (0 Yes)
    uint32_t grid = 0;      // the grid object, on the grid
    char item[512] = "";    // what the cursor is on
};

static bool PtyTablesAre(uint32_t p, const PtyTables& t)
{
    const int want[7] = { t.labels, t.sets, t.jobs, t.jobHelp, t.names, t.desc, t.looks };
    for (uint32_t i = 0; i < 7; i++) if (u32(p + PTY_TABLES + 4u * i) != (uint32_t) want[i]) return false;
    return true;
}
static uint32_t PtyObj(uint32_t* pakOut, const PtyTables** tOut)
{
    for (uint32_t h : PTY_HOLDS) {
        uint32_t p = u32(h);
        if (!PdmHeap(p) || u32(h + 4u) != p) continue;
        uint32_t pak = u32(p + PTY_PAK);
        const PtyTables* t = PtyTablesAre(p, kPtyQb) ? &kPtyQb : PtyTablesAre(p, kPtyDc) ? &kPtyDc : nullptr;
        if (!t || (t == &kPtyDc) != (h == PTY_HOLDS[3])) continue;
        if (PakDrawn(PakTable(pak, (uint32_t) t->labels), PTY_LOAD_EDIT) <= 0) continue;
        *pakOut = pak; *tOut = t;
        return p;
    }
    return 0;
}
static uint32_t PtyRenameOsk(void)
{
    if (!g_host) return 0;
    uint32_t pak = 0;
    const PtyTables* t = nullptr;
    uint32_t p = PtyObj(&pak, &t);
    if (!p || t != &kPtyDc || u32(p + 4u) != (uint32_t) PTY_DC_RENAME) return 0;
    uint32_t d = p + PTY_OSK_DATA;
    if (u32(p + PTY_OSK) != 0x40u || u32(p + PTY_OSK + 0x30u) != 1u || u32(p + PTY_OSK + 0x34u) != d) return 0;
    if (u32(d + 0x20u) != p + PTY_OSK_TEXT || u32(d + 0x28u) != p + PTY_OSK_TEXT) return 0;
    return d;
}
// A full stop at the end, unless the text already ends a sentence.
static void PtyStop(char* out, size_t cap)
{
    size_t n = strlen(out);
    if (n && out[n - 1] != '.' && out[n - 1] != '!' && out[n - 1] != '?') snprintf(out + n, n < cap ? cap - n : 0, ".");
}
static void PtyPak(uint32_t pak, int t, int line, char* out, size_t cap)
{
    size_t shown;
    if (!MsgLine(PakTable(pak, (uint32_t) t), line, out, cap, &shown)) out[0] = 0;
}
// A character's full name from its id in the save, "" when the id is not in the table.
static void PtyCharName(uint32_t pak, const PtyTables& t, uint32_t id, char* out, size_t cap)
{
    out[0] = 0;
    for (uint32_t i = 0; i < QB_CHAR_MAX; i++) {
        uint32_t e = QbChar(i);
        if (e && (uint32_t) s16(e + 8u) == id) { PtyPak(pak, t.names, QbNameLine(s16(e + 6u)), out, cap); return; }
    }
}
static void PtyJobName(uint32_t pak, const PtyTables& t, int job, char* out, size_t cap)
{
    if (job >= 0 && job < (int) PTY_JOB_COUNT) PtyPak(pak, t.jobs, job, out, cap);
    else PtyPak(pak, t.labels, PTY_UNDECIDED, out, cap);
}
static uint32_t PtyMembers(uint32_t rec) { uint32_t n = g_host->read16(g_host->ctx, rec + 2u); return n <= PTY_MEMBER_COUNT ? n : 0; }
static uint32_t PtyMemberId(uint32_t rec, uint32_t i) { return u32(rec + PTY_MEMBERS + 8u * i); }
static int PtyMemberJob(uint32_t rec, uint32_t i) { return (int32_t) u32(rec + PTY_MEMBERS + 8u * i + 4u); }
// "Party B." (or the name it was given), then "1st Lightning, Freelancer." for each member, or
// "Load party edit menu." for an empty party.
// The party's name ("Party B" or the name it was given); "" when it can't be read.
static void PtyName(uint32_t pak, const PtyTables& t, int c, char* name, size_t cap)
{
    name[0] = 0;
    uint32_t base = u32(QB_SAVE);
    if (!PdmHeap(base) || c < 0 || c > 4) return;
    uint32_t rec = base + PTY_SAVE_PARTIES + PTY_PARTY_SIZE * (uint32_t) c;
    size_t len = 0;
    uint32_t k = 0;
    if (g_host->read16(g_host->ctx, rec) != 0) {
        for (; k < PTY_NAME_MAX; k++) {
            uint32_t ch = g_host->read16(g_host->ctx, rec + PTY_NAME + 2u * k);
            if (!ch) break;
            if (ch < 0x20u || (ch >= 0xD800u && ch <= 0xDFFFu) || !PutUtf8(name, &len, cap, ch)) { len = 0; break; }
        }
        if (k == PTY_NAME_MAX) len = 0;
    }
    name[len] = 0;
    if (!name[0]) PtyPak(pak, t.labels, PTY_PARTY_A + c, name, cap);
}
static bool PtyListItem(uint32_t pak, const PtyTables& t, int c, char* out, size_t cap)
{
    uint32_t base = u32(QB_SAVE);
    if (!PdmHeap(base) || c < 0 || c > 4) return false;
    uint32_t rec = base + PTY_SAVE_PARTIES + PTY_PARTY_SIZE * (uint32_t) c;
    char name[64], s[160];
    PtyName(pak, t, c, name, sizeof name);
    if (!name[0]) return false;
    snprintf(out, cap, "%s.", name);
    uint32_t n = PtyMembers(rec);
    if (!n) {
        PtyPak(pak, t.labels, PTY_LOAD_EDIT, s, sizeof s);
        if (s[0]) { QbAdd(out, cap, s); PtyStop(out, cap); }
        return true;
    }
    for (uint32_t i = 0; i < n; i++) {
        char who[64], job[48];
        PtyCharName(pak, t, PtyMemberId(rec, i), who, sizeof who);
        if (!who[0]) continue;
        PtyJobName(pak, t, PtyMemberJob(rec, i), job, sizeof job);
        snprintf(s, sizeof s, "%s %s%s%s.", kOrdinals[i], who, job[0] ? ", " : "", job);
        QbAdd(out, cap, s);
    }
    return true;
}
// The grid's cell: the character (with the look and set on Player Select), the "?" or the cell
// that clears slots, each with its buttons. False while the cursor and the cell disagree.
static bool PtyGridItem(PtyView* v, uint32_t g, bool player, char* out, size_t cap)
{
    if (u32(g + QB_PAK) != v->pak) return false;
    uint32_t f = u32(g + QB_STATE);
    if (!f || f != u32(g + QB_STATE + 4u) || (f & QB_STATE_BOX)) return false;
    uint32_t cur = u32(g + QB_CURSOR), key = u32(g + QB_KEY), c = 0;
    for (; c < QB_CELL_COUNT; c++) {
        uint32_t r = g + QB_CELLS + 8u * c;
        if (g_host->read16(g_host->ctx, r) == 1u && g_host->read16(g_host->ctx, r + 2u) == key) break;
    }
    if (c == QB_CELL_COUNT) return false;
    uint32_t want = g_host->read16(g_host->ctx, g + QB_CELLS + 8u * c + 4u);
    if (want != (cur & 0xFFFFu)) return false;
    char s[256];
    out[0] = 0;
    if (want == QB_RANDOM_INDEX || want == PTY_RESET_INDEX) {
        int help = want == QB_RANDOM_INDEX ? PTY_HELP_RANDOM : PTY_HELP_RESET;
        if (PakDrawn(PakTable(v->pak, (uint32_t) v->t->names), help) != QbLen(g, QB_HELP_SLOT)) return false;
        if (want == QB_RANDOM_INDEX) PtyPak(v->pak, v->t->names, QB_LINE_RANDOM, s, sizeof s);
        else snprintf(s, sizeof s, "Reset");
        snprintf(out, cap, "%s.", s);
        PtyPak(v->pak, v->t->names, help, s, sizeof s);
        if (s[0]) { QbAdd(out, cap, s); PtyStop(out, cap); }
        v->cursor = (int) want;
        return true;
    }
    uint32_t e = QbChar(cur);
    if (!e) return false;
    QbView q;
    q.pak = v->pak; q.cell = (int) cur; q.d = s16(e + 6u);
    q.tNames = v->t->names; q.tDesc = v->t->desc; q.tLooks = v->t->looks; q.tSets = v->t->sets;
    if (player) { q.look = QbLook(g, e, v->pak, q.tLooks); q.set = QbSet(g, v->pak, q.tSets); }
    QbCellLine(q, false, out, cap);
    v->cursor = (int) cur;
    return out[0] != 0;
}
// False while the screen is between states.
static bool PtyRead(PtyView* v)
{
    *v = PtyView();
    uint32_t pak = 0;
    const PtyTables* t = nullptr;
    uint32_t p = PtyObj(&pak, &t);
    if (!p) return true;
    v->p = p; v->pak = pak; v->t = t; v->dc = t == &kPtyDc;
    int st = (int) u32(p + 4u);
    if (st == PTY_LIST) {
        int c = (int) u32(p + PTY_CURSOR);
        if (!PtyListItem(pak, *t, c, v->item, sizeof v->item)) return false;
        v->screen = PTY_S_LIST; v->cursor = c;
        return true;
    }
    if (t == &kPtyDc && st == PTY_DC_RENAME) {   // the PSP's notice and keyboard speak for themselves
        v->screen = PTY_S_RENAME;
        return true;
    }
    if (t == &kPtyDc && (st == PTY_DC_MENU || st == PTY_DC_DELETE)) {
        bool menu = st == PTY_DC_MENU;
        uint32_t w = p + (menu ? PTY_MENU : PTY_BOX), max = menu ? 2u : 1u;
        if (u32(w) != (menu ? 8u : 9u) || u32(w + 12u) != max) return false;
        uint32_t r = u32(w + 4u);
        if (r > max) return false;
        if (menu) PtyPak(pak, t->labels, (int) r, v->item, sizeof v->item);
        else snprintf(v->item, sizeof v->item, "%s", r == 0 ? "Yes" : "No");
        if (!v->item[0]) return false;
        PtyStop(v->item, sizeof v->item);
        v->screen = menu ? PTY_S_MENU : PTY_S_DELETE; v->cursor = (int) r;
        return true;
    }
    uint32_t e = u32(p + PTY_EDIT_PTR);
    if (st != PTY_EDITING || (e != p + PTY_EDIT && e != p + PTY_EDIT_SETUP) || u32(p + PTY_EDIT_PTR + 4u) != e) return false;
    v->e = e;
    int sub = (int) u32(e + 4u);
    uint32_t rec = e + PTY_REC, n = PtyMembers(rec);
    char s[256], who[64], job[48];
    if (sub == PTY_SUB_SLOTS || sub == PTY_SUB_GRID) {
        uint32_t sel = u32(e + PTY_SEL);
        if (!PdmHeap(sel) || u32(e + PTY_SEL + 4u) != sel) return false;
        int side = (int) u32(sel + 4u);
        if (side != PTY_SIDE_PLAYER && side != PTY_SIDE_CPU) return false;
        bool player = side == PTY_SIDE_PLAYER;
        if (sub == PTY_SUB_GRID) {
            uint32_t g = u32(sel + 0x28u);
            if (!PdmHeap(g) || !PtyGridItem(v, g, player, v->item, sizeof v->item)) return false;
            v->screen = player ? PTY_S_GRID_PLAYER : PTY_S_GRID_CPU; v->grid = g;
            return true;
        }
        int k = (int) u32(e + PTY_SLOT);
        if (k < 0 || k > 5) return false;
        if (k == 5) PtyPak(pak, t->labels, PTY_OK, s, sizeof s);
        else {
            uint32_t id = PtyMemberId(rec, (uint32_t) k);
            who[0] = 0;
            if (id) { PtyCharName(pak, *t, id, who, sizeof who); if (!who[0]) return false; }
            snprintf(s, sizeof s, "%s: %s", kOrdinals[k], who[0] ? who : "empty");
        }
        if (!s[0]) return false;
        snprintf(v->item, sizeof v->item, "%s.", s);
        v->screen = player ? PTY_S_SLOTS_PLAYER : PTY_S_SLOTS_CPU; v->cursor = k;
        return true;
    }
    if (sub != PTY_SUB_JOBS) return false;
    uint32_t j = u32(e + PTY_JOBS);
    if (!PdmHeap(j) || u32(e + PTY_JOBS + 4u) != j) return false;
    int js = (int) u32(j + 4u);
    rec = j + PTY_JOB_REC; n = PtyMembers(rec);
    if (js == PTY_JOB_LIST) {
        int r = (int) u32(j + PTY_JOB_ROW);
        if (r == 5) PtyPak(pak, t->labels, PTY_OK, s, sizeof s);
        else {
            if (r < 0 || (uint32_t) r >= n) return false;
            PtyCharName(pak, *t, PtyMemberId(rec, (uint32_t) r), who, sizeof who);
            int jb = PtyMemberJob(rec, (uint32_t) r);
            PtyJobName(pak, *t, jb, job, sizeof job);
            if (!who[0] || !job[0]) return false;
            char help[96] = "";
            if (jb >= 0 && jb < (int) PTY_JOB_COUNT) PtyPak(pak, t->jobHelp, jb, help, sizeof help);
            snprintf(s, sizeof s, "%s %s: %s%s%s", kOrdinals[r], who, job, help[0] ? ". " : "", help);
        }
        if (!s[0]) return false;
        snprintf(v->item, sizeof v->item, "%s", s);
        PtyStop(v->item, sizeof v->item);
        v->screen = PTY_S_JOBS; v->cursor = r;
        return true;
    }
    if (js != PTY_JOB_PICK) return false;
    uint32_t row = u32(j + PTY_PICK_ROW), col = u32(j + PTY_PICK_COL);
    if (row > 7u || col > 1u) return false;
    int jb = (int) (2u * row + col);
    char help[96];
    PtyPak(pak, t->jobs, jb, job, sizeof job);
    PtyPak(pak, t->jobHelp, jb, help, sizeof help);
    if (!job[0]) return false;
    snprintf(v->item, sizeof v->item, "%s.", job);
    QbAdd(v->item, sizeof v->item, help);
    PtyStop(v->item, sizeof v->item);
    v->screen = PTY_S_PICK; v->cursor = jb;
    return true;
}
// The heading a screen opens with: "Quick Battle (Party).", "Player Select." with its help,
// "CPU Select." with its help, "Job Bonus Settings."; none on the grid or the job grid.
static void PtyHeading(const PtyView& v, char* out, size_t cap)
{
    char s[256];
    out[0] = 0;
    switch (v.screen) {
    case PTY_S_LIST: snprintf(out, cap, "%s", v.dc ? "Party Settings." : "Quick Battle (Party)."); break;
    case PTY_S_SLOTS_PLAYER:
    case PTY_S_SLOTS_CPU:
        snprintf(out, cap, "%s", v.screen == PTY_S_SLOTS_PLAYER ? "Player Select." : "CPU Select.");
        PtyPak(v.pak, v.t->names, v.screen == PTY_S_SLOTS_PLAYER ? PTY_HELP_PLAYER : PTY_HELP_CPU, s, sizeof s);
        {   // the help's notes start with an asterisk ("*Set CPU strength...")
            size_t w = 0;
            for (size_t r = 0; s[r]; r++) if (s[r] != '*') s[w++] = s[r];
            s[w] = 0;
        }
        if (s[0]) { QbAdd(out, cap, s); PtyStop(out, cap); }
        break;
    case PTY_S_JOBS:
        PtyPak(v.pak, v.t->labels, PTY_JOB_TITLE, s, sizeof s);
        if (s[0]) snprintf(out, cap, "%s.", s);
        break;
    case PTY_S_DELETE: PtyPak(v.pak, v.t->labels, PTY_ASK_DELETE, out, cap); break;
    case PTY_S_MENU: {   // back from Change Name: the party's name as it now stands
        char name[64];
        PtyName(v.pak, *v.t, (int) u32(v.p + PTY_CURSOR), name, sizeof name);
        if (name[0]) snprintf(out, cap, "%s.", name);
        break;
    }
    default: break;
    }
}
static PtyView g_pty;
static int g_ptyEnded = PTY_NONE;   // the party screen last left
// Yes on Delete Party shows the menu again for a frame or two before the list comes back (seen
// on the disc), so the menu row waits this many frames after the box before it is said.
static const int PTY_MENU_WAIT = 8;
static int g_ptyWait = 0;
static void PtyReset(void) { g_pty = PtyView(); g_ptyEnded = PTY_NONE; g_ptyWait = 0; }
// A screen says its heading coming from outside its own steps: the slot list not from its own
// grid, Job Bonus Settings not from its job grid, the list only from outside the party screens.
static bool PtyNewHeading(int prev, int now)
{
    if (now == PTY_S_LIST) return prev == PTY_NONE;
    if (now == PTY_S_SLOTS_PLAYER) return prev != PTY_S_GRID_PLAYER;
    if (now == PTY_S_SLOTS_CPU) return prev != PTY_S_GRID_CPU;
    if (now == PTY_S_JOBS) return prev != PTY_S_PICK;
    if (now == PTY_S_DELETE) return true;
    if (now == PTY_S_MENU) return prev == PTY_S_RENAME;
    return false;
}
// True while a party screen is up.
static bool PtyFrame(void)
{
    PtyView v;
    if (!PtyRead(&v)) return g_pty.screen != PTY_NONE || v.p != 0;
    if (v.screen == PTY_NONE) {
        if (g_pty.screen != PTY_NONE) g_ptyEnded = g_pty.screen;
        g_pty = v;
        return false;
    }
    char line[800];
    line[0] = 0;
    if (v.screen == PTY_S_MENU && g_pty.screen == PTY_S_DELETE) {
        g_pty = v;
        g_ptyWait = PTY_MENU_WAIT;
        return true;
    }
    if (g_ptyWait > 0) {
        if (v.screen != PTY_S_MENU) g_ptyWait = 0;          // the list came back: the party went
        else if (--g_ptyWait > 0) return true;
        else g_pty.item[0] = 0;                              // still the menu: say its row
    }
    if (v.screen != g_pty.screen) {
        if (PtyNewHeading(g_pty.screen, v.screen)) PtyHeading(v, line, sizeof line);
        QbAdd(line, sizeof line, v.item);
    } else if (strcmp(v.item, g_pty.item) != 0) {
        snprintf(line, sizeof line, "%s", v.item);
    }
    g_pty = v;
    if (line[0]) SayLine(line, oga::Priority::Normal);
    return true;
}
static bool SayPty(oga::Priority pri)
{
    PtyView v;
    if (!PtyRead(&v) || v.screen == PTY_NONE || v.screen == PTY_S_RENAME) return false;
    char line[1024], s[512];
    PtyHeading(v, line, sizeof line);
    // On a grid, which slot or member it is for: "Player Select, 1st." or "Job Bonus Settings,
    // 1st Lightning."
    uint32_t rec = v.e + PTY_REC;
    if (v.screen == PTY_S_GRID_PLAYER || v.screen == PTY_S_GRID_CPU) {
        uint32_t k = u32(v.e + PTY_SLOT);
        if (k < PTY_MEMBER_COUNT) snprintf(line, sizeof line, "%s, %s.", v.screen == PTY_S_GRID_PLAYER ? "Player Select" : "CPU Select", kOrdinals[k]);
    } else if (v.screen == PTY_S_PICK) {
        uint32_t r = u32(u32(v.e + PTY_JOBS) + PTY_JOB_ROW);
        char who[64] = "", title[64];
        if (r < PtyMembers(rec)) PtyCharName(v.pak, *v.t, PtyMemberId(rec, r), who, sizeof who);
        PtyPak(v.pak, v.t->labels, PTY_JOB_TITLE, title, sizeof title);
        if (who[0] && title[0]) snprintf(line, sizeof line, "%s, %s %s.", title, kOrdinals[r], who);
    }
    if (v.screen == PTY_S_MENU) {   // "Party Settings. Party B. Edit Party, 1 of 3."
        char name[64];
        PtyName(v.pak, *v.t, (int) u32(v.p + PTY_CURSOR), name, sizeof name);
        snprintf(line, sizeof line, "Party Settings.");
        if (name[0]) { snprintf(s, sizeof s, "%s.", name); QbAdd(line, sizeof line, s); }
        PtyPak(v.pak, v.t->labels, v.cursor, s, sizeof s);
        size_t n = strlen(line);
        snprintf(line + n, sizeof line - n, " %s, %d of 3.", s, v.cursor + 1);
        SayLine(line, pri);
        return true;
    }
    QbAdd(line, sizeof line, v.item);
    if (v.screen == PTY_S_LIST && !v.dc) {
        uint32_t base = u32(QB_SAVE);
        if (PdmHeap(base) && PtyMembers(base + PTY_SAVE_PARTIES + PTY_PARTY_SIZE * (uint32_t) v.cursor))
            QbAdd(line, sizeof line, "Triangle: Edit Party.");
    }
    if ((v.screen == PTY_S_GRID_PLAYER || v.screen == PTY_S_GRID_CPU) && v.cursor >= 0 && v.cursor < (int) QB_CHAR_MAX) {
        uint32_t e = QbChar((uint32_t) v.cursor);
        if (e) { QbView q; q.pak = v.pak; q.d = s16(e + 6u); q.tDesc = v.t->desc; QbDesc(q, s, sizeof s); QbAdd(line, sizeof line, s); }
    }
    SayLine(line, pri);
    return true;
}

// ---- Data Config's Friend Card Settings (addendum 112) ----
// One object F, held at 0x096B99B0 (0 while the screen is off), its first word 0x08A1AB08 and
// its pak handle at F+0x26DC (tables: 1 the screen's lines, 2 the icons, 7 the party labels,
// 9 the rule settings). The rows' widget is at F+0x16C0 (tag 8, cursor +4, max 5 at +0xC):
// Icon, Edit message, Ghost, Rules, Character, Set; Up and Down wrap. Each row keeps {value,
// count} at F+0x1690 + 8 * row (Edit message 0, 0) and the screen draws "value, N of M".
// The card itself is the save's FRNDCARD record, *(0x089D712C) + 0x1FDD8: +0x24 the icon (a
// line of table 2), +0x30 the name and +0x4A the message (UTF-16), +0xE4 the lone ghost's
// character (a byte, the save's character id) and +0xF0 the party the ghost is (-1 for the
// lone ghost); each takes a change at once.
// The values' names: Rules 0 "Rules Off" (table 1, 168), then the five rule sets (table 9,
// 24 to 28); Ghost 0 "Ghost" (169), then the party by its name; Character the ghost's own
// character, or under a party ghost its members; Set A to C (107 to 109), D and E (155, 156).
// The help line under each row: 110, 111, 112, 203, 204 (205 under a party ghost) and 206.
// Edit message puts up the PSP's notice and then its keyboard: the request at H+0xB0 (H the
// hold), its one field at H+0x130, whose text pointers (+0x20 in, +0x28 out) point at H+4
// once the keyboard is up and stay so after it; +0x24 holds the length, 78. F+0x10FC reads 2
// from the notice until the keyboard goes (0 on the list). Square (Export) opens the PSP's
// save screen. Measured on the disc 2026-12-13.
static const uint32_t FC_HOLD = 0x096B99B0u, FC_VTABLE = 0x08A1AB08u, FC_PAK = 0x26DCu;
static const uint32_t FC_ROWS = 0x16C0u, FC_VALUES = 0x1690u;
static const uint32_t FC_OSK = 0xB0u, FC_OSK_DATA = 0x130u, FC_OSK_TEXT = 4u, FC_STEP = 0x10FCu, FC_STEP_MSG = 2u;
static const uint32_t FC_CARD = 0x1FDD8u, FC_ICON = 0x24u, FC_NAME = 0x30u, FC_MSG = 0x4Au, FC_CHAR = 0xE4u, FC_PARTY = 0xF0u;
static const uint32_t FC_MAGIC0 = 0x444E5246u, FC_MAGIC1 = 0x44524143u;   // "FRNDCARD"
static const uint32_t FC_MSG_UNITS = 76u;   // the field runs 0x9A bytes to +0xE4; the keyboard takes 75
static const int FC_T_LINES = 1, FC_T_ICONS = 2, FC_T_PARTY = 7, FC_T_RULES = 9;
static const int FC_ROW_COUNT = 6, FC_ROW_ICON = 0, FC_ROW_MSG = 1, FC_ROW_GHOST = 2, FC_ROW_RULES = 3, FC_ROW_CHAR = 4, FC_ROW_SET = 5;
static const int FC_RULES_OFF = 168, FC_GHOST = 169, FC_RULE_SET = 24, FC_RULE_SETS = 5, FC_PARTY_A = 4;
static const int kFcSets[5] = { 107, 108, 109, 155, 156 };
static const int kFcHelp[FC_ROW_COUNT] = { 110, 111, 112, 203, 204, 206 };
static const int FC_HELP_PARTY_CHAR = 205;
// The 012 cast's names in table 2 run in Quick Battle's select order from line 310
// (Lightning first; Gilgamesh, 29, at 339), then Cosmos, Chaos and Feral Chaos.
static const int FC_CAST = 310, FC_CAST_CHAOS = 341, FC_CAST_FERAL = 342;
static const char* const kFcRows[FC_ROW_COUNT] = { "Icon", "Edit message", "Ghost", "Rules", "Character", "Set" };

struct FcView {
    bool up = false;
    bool kbd = false;       // the message's keyboard is up
    uint32_t f = 0, pak = 0;
    int row = -1;
    int val = -1, count = 0;   // the row's value and how many it has
    bool party = false;     // the ghost is a party
    char value[128] = "";   // the row's value as drawn
    int glevel = -1;        // the ghost panel's Level, Rank and Behavior (see FcPanel)
    char grank[32] = "";
    char gbeh[32] = "";
};
// The ghost panel under the Rules row ("Ghost  Level : 100  Rank : SSS  Behavior : Valiant",
// live 2027-01-01). FUN_08a1a100 builds it from a 0x38-byte record per ghost member at
// *(*(0x08A23FF0) + 0x154) + 0x652C + 0x38 * slot: +0xF8 the character id, +0xFC the level,
// +0xFE the rank id and +0x100 the behavior id. A lone ghost uses slot 0; a party ghost uses
// the Character row's value (slot 0 The Emperor, slot 4 Prishe on Main 1). The rank and
// behavior ids index two u16 line tables in the menu overlay, 0x08A23AA4 (11 ranks: SSS, SS,
// S, A..H) and 0x08A23ABA (6 behaviors: Vicious, Tactician, Valiant, Cautious, Survivor,
// Calm), whose lines are table 1 of the screen's pak. The record's character must be the one
// the Character row names, or the panel stays silent.
static const uint32_t FC_PANEL_HOLD = 0x08A23FF0u, FC_PANEL_PTR = 0x154u;
static const uint32_t FC_PANEL_ARRAY = 0x652Cu, FC_PANEL_STRIDE = 0x38u, FC_PANEL_SLOTS = 5u;
static const uint32_t FC_PANEL_CHAR = 0xF8u, FC_PANEL_LEVEL = 0xFCu, FC_PANEL_RANK = 0xFEu, FC_PANEL_BEH = 0x100u;
static const uint32_t FC_RANK_TABLE = 0x08A23AA4u, FC_BEH_TABLE = 0x08A23ABAu;
static const uint32_t FC_RANK_MAX = 10u, FC_BEH_MAX = 5u;
static FcView g_fc;
static void FcPanel(FcView* v, uint32_t f);
static bool g_fcBack = false;   // the keyboard went down: say the message with the row

static uint32_t FcObj(void)
{
    if (!g_host) return 0;
    uint32_t f = u32(FC_HOLD);
    if (!PdmHeap(f) || u32(f) != FC_VTABLE) return 0;
    if (u32(f + FC_ROWS) != 8u || u32(f + FC_ROWS + 0xCu) != (uint32_t) (FC_ROW_COUNT - 1)) return 0;
    if (u32(f + FC_ROWS + 4u) >= (uint32_t) FC_ROW_COUNT) return 0;
    if (!PdmHeap(u32(f + FC_PAK))) return 0;
    return f;
}
static uint32_t FcMsgOsk(void)
{
    uint32_t f = FcObj();
    if (!f || u32(f + FC_STEP) != FC_STEP_MSG) return 0;
    uint32_t r = FC_HOLD + FC_OSK, d = FC_HOLD + FC_OSK_DATA, t = FC_HOLD + FC_OSK_TEXT;
    if (u32(r) != 0x40u || u32(r + 0x30u) != 1u || u32(r + 0x34u) != d) return 0;
    if (u32(d + 0x20u) != t || u32(d + 0x28u) != t) return 0;
    return d;
}
// The save's friend card, 0 when its record isn't there.
static uint32_t FcCard(void)
{
    uint32_t base = u32(QB_SAVE);
    if (!PdmHeap(base)) return 0;
    uint32_t c = base + FC_CARD;
    return u32(c) == FC_MAGIC0 && u32(c + 4u) == FC_MAGIC1 ? c : 0;
}
static void FcLine(uint32_t pak, int t, int line, char* out, size_t cap)
{
    size_t shown;
    if (line < 0 || !MsgLine(PakTable(pak, (uint32_t) t), line, out, cap, &shown)) out[0] = 0;
}
// A save character id's name, "" when it isn't one.
static void FcCharName(uint32_t pak, uint32_t id, char* out, size_t cap)
{
    out[0] = 0;
    for (uint32_t i = 0; i < QB_CHAR_MAX; i++) {
        uint32_t e = QbChar(i);
        if (!e || (uint32_t) s16(e + 8u) != id) continue;
        int line = i < 30u ? FC_CAST + (int) i : i == 30u ? FC_CAST_FERAL : FC_CAST_CHAOS;
        FcLine(pak, FC_T_ICONS, line, out, cap);
        return;
    }
}
// The party the ghost is, by its name ("Party B" or the name it was given).
static void FcPartyName(uint32_t pak, int c, char* out, size_t cap)
{
    out[0] = 0;
    uint32_t base = u32(QB_SAVE);
    if (!PdmHeap(base) || c < 0 || c > 4) return;
    uint32_t rec = base + PTY_SAVE_PARTIES + PTY_PARTY_SIZE * (uint32_t) c;
    if (g_host->read16(g_host->ctx, rec) != 0 && !NameTextAt(rec + PTY_NAME, out, cap, PTY_NAME_MAX - 1)) out[0] = 0;
    if (!out[0]) FcLine(pak, FC_T_PARTY, FC_PARTY_A + c, out, cap);
}
// The ghost panel's Level, Rank and Behavior for the selected Character row (see the constants
// above). Every field is cleared unless the whole chain reads and the record names the same
// character the Character row does.
static void FcPanel(FcView* v, uint32_t f)
{
    v->glevel = -1; v->grank[0] = 0; v->gbeh[0] = 0;
    if (!g_host || !v->pak) return;
    uint32_t card = FcCard();
    if (!card) return;
    uint32_t slot = 0, want = 0;
    if (v->party) {
        int c = s16(card + FC_PARTY);
        if (c < 0 || c > 4) return;
        uint32_t rec = u32(QB_SAVE) + PTY_SAVE_PARTIES + PTY_PARTY_SIZE * (uint32_t) c;
        uint32_t members = PtyMembers(rec);
        slot = u32(f + FC_VALUES + 8u * FC_ROW_CHAR);
        if (slot >= members) return;
        want = PtyMemberId(rec, slot);
    } else {
        want = g_host->read8(g_host->ctx, card + FC_CHAR);
    }
    uint32_t hold = u32(FC_PANEL_HOLD);
    if (!RamPtr(hold) || slot >= FC_PANEL_SLOTS) return;
    uint32_t base = u32(hold + FC_PANEL_PTR);
    if (!PdmHeap(base)) return;
    uint32_t rec = base + FC_PANEL_ARRAY + FC_PANEL_STRIDE * slot;
    if (!PdmHeap(rec)) return;
    if ((uint32_t) g_host->read16(g_host->ctx, rec + FC_PANEL_CHAR) != want) return;
    uint32_t lvl = g_host->read16(g_host->ctx, rec + FC_PANEL_LEVEL);
    if (lvl <= 999u) v->glevel = (int) lvl;
    if (RamPtr(FC_RANK_TABLE)) {
        uint32_t rid = g_host->read16(g_host->ctx, rec + FC_PANEL_RANK);
        if (rid <= FC_RANK_MAX) FcLine(v->pak, FC_T_LINES, (int) g_host->read16(g_host->ctx, FC_RANK_TABLE + 2u * rid), v->grank, sizeof v->grank);
    }
    if (RamPtr(FC_BEH_TABLE)) {
        uint32_t bid = g_host->read16(g_host->ctx, rec + FC_PANEL_BEH);
        if (bid <= FC_BEH_MAX) FcLine(v->pak, FC_T_LINES, (int) g_host->read16(g_host->ctx, FC_BEH_TABLE + 2u * bid), v->gbeh, sizeof v->gbeh);
    }
}
// "Level 100, Rank SSS, Behavior Valiant."; "" when none of the three could be read.
static void FcPanelLine(const FcView& v, char* out, size_t cap)
{
    out[0] = 0;
    char s[160];
    if (v.glevel >= 0) snprintf(s, sizeof s, "Level %d", v.glevel);
    else s[0] = 0;
    if (v.grank[0]) snprintf(s + strlen(s), sizeof s - strlen(s), "%sRank %s", s[0] ? ", " : "", v.grank);
    if (v.gbeh[0]) snprintf(s + strlen(s), sizeof s - strlen(s), "%sBehavior %s", s[0] ? ", " : "", v.gbeh);
    if (s[0]) snprintf(out, cap, "%s.", s);
}
static bool FcRead(FcView* v)
{
    *v = FcView();
    uint32_t f = FcObj();
    if (!f) return false;
    v->up = true;
    v->f = f;
    v->pak = u32(f + FC_PAK);
    v->kbd = FcMsgOsk() != 0;
    v->row = (int) u32(f + FC_ROWS + 4u);
    uint32_t card = FcCard();
    v->party = u32(f + FC_VALUES + 8u * FC_ROW_GHOST) != 0;
    FcPanel(v, f);
    if (v->row == FC_ROW_MSG) return true;
    uint32_t val = u32(f + FC_VALUES + 8u * (uint32_t) v->row), count = u32(f + FC_VALUES + 8u * (uint32_t) v->row + 4u);
    if (count == 0 || count > 999u || val >= count) return true;
    v->val = (int) val; v->count = (int) count;
    switch (v->row) {
    case FC_ROW_ICON:
        if (card) FcLine(v->pak, FC_T_ICONS, g_host->read16(g_host->ctx, card + FC_ICON), v->value, sizeof v->value);
        break;
    case FC_ROW_GHOST:
        if (val == 0) FcLine(v->pak, FC_T_LINES, FC_GHOST, v->value, sizeof v->value);
        else if (card) FcPartyName(v->pak, s16(card + FC_PARTY), v->value, sizeof v->value);
        break;
    case FC_ROW_RULES:
        if (val == 0) FcLine(v->pak, FC_T_LINES, FC_RULES_OFF, v->value, sizeof v->value);
        else if ((int) val <= FC_RULE_SETS) FcLine(v->pak, FC_T_RULES, FC_RULE_SET + (int) val - 1, v->value, sizeof v->value);
        break;
    case FC_ROW_CHAR:   // a party ghost lists its members
        if (!card) break;
        if (!v->party) { FcCharName(v->pak, g_host->read8(g_host->ctx, card + FC_CHAR), v->value, sizeof v->value); break; }
        if (int c = s16(card + FC_PARTY); c >= 0 && c <= 4) {
            uint32_t rec = u32(QB_SAVE) + PTY_SAVE_PARTIES + PTY_PARTY_SIZE * (uint32_t) c;
            if (val < PtyMembers(rec)) FcCharName(v->pak, PtyMemberId(rec, val), v->value, sizeof v->value);
        }
        break;
    case FC_ROW_SET:
        if (val < 5u) FcLine(v->pak, FC_T_LINES, kFcSets[val], v->value, sizeof v->value);
        break;
    default: break;
    }
    return true;
}
// "Thief, 2 of 56." (the count alone when the name can't be read).
static void FcValue(const FcView& v, char* out, size_t cap)
{
    out[0] = 0;
    if (v.val < 0) return;
    if (v.value[0]) snprintf(out, cap, "%s, %d of %d.", v.value, v.val + 1, v.count);
    else snprintf(out, cap, "%d of %d.", v.val + 1, v.count);
}
// "Icon: Warrior, 1 of 56." or "Edit message."
static void FcRow(const FcView& v, char* out, size_t cap)
{
    char val[192];
    FcValue(v, val, sizeof val);
    if (v.row < 0 || v.row >= FC_ROW_COUNT) { out[0] = 0; return; }
    if (val[0]) snprintf(out, cap, "%s: %s", kFcRows[v.row], val);
    else snprintf(out, cap, "%s.", kFcRows[v.row]);
}
static void FcHelp(const FcView& v, char* out, size_t cap)
{
    out[0] = 0;
    if (v.row < 0 || v.row >= FC_ROW_COUNT) return;
    FcLine(v.pak, FC_T_LINES, v.party && v.row == FC_ROW_CHAR ? FC_HELP_PARTY_CHAR : kFcHelp[v.row], out, cap);
}
// The card's message. The card wraps it on its own, so the default runs "card.Personalize":
// a space goes in where a sentence ends against a letter, so it reads as two sentences.
static void FcMessage(char* out, size_t cap)
{
    uint32_t card = FcCard();
    out[0] = 0;
    char raw[NAME_TEXT_MAX];
    if (!card || cap == 0) return;
    NameTextAt(card + FC_MSG, raw, sizeof raw, FC_MSG_UNITS);
    size_t n = 0;
    for (size_t i = 0; raw[i] && n + 2 < cap; i++) {
        out[n++] = raw[i];
        char c = raw[i], next = raw[i + 1];
        if ((c == '.' || c == '!' || c == '?') && ((next >= 'A' && next <= 'Z') || (next >= 'a' && next <= 'z'))) out[n++] = ' ';
    }
    out[n] = 0;
}
static void FcReset(void) { g_fc = FcView(); g_fcBack = false; }
// True while Friend Card Settings is up.
static bool FcFrame(void)
{
    FcView v;
    if (!FcRead(&v)) { g_fc = v; g_fcBack = false; return false; }
    if (v.kbd) { if (!g_fc.kbd) g_fcBack = true; g_fc = v; return true; }   // the keyboard reader speaks
    char line[1024], s[512], pl[128];
    line[0] = 0;
    FcPanelLine(v, pl, sizeof pl);
    bool panelChanged = v.glevel != g_fc.glevel || strcmp(v.grank, g_fc.grank) != 0 || strcmp(v.gbeh, g_fc.gbeh) != 0;
    if (!g_fc.up) {
        snprintf(line, sizeof line, "Friend Card Settings.");
        FcRow(v, s, sizeof s); QbAdd(line, sizeof line, s);
        FcHelp(v, s, sizeof s); QbAdd(line, sizeof line, s);
    } else if (g_fcBack) {   // back from the keyboard: the message as it stands
        char m[NAME_TEXT_MAX];
        FcMessage(m, sizeof m);
        if (m[0]) { snprintf(line, sizeof line, "Message: %s", m); PtyStop(line, sizeof line); }
        FcRow(v, s, sizeof s); QbAdd(line, sizeof line, s);
    } else if (v.row != g_fc.row) {
        FcRow(v, line, sizeof line);
        FcHelp(v, s, sizeof s); QbAdd(line, sizeof line, s);
    } else if (v.val != g_fc.val || v.count != g_fc.count || strcmp(v.value, g_fc.value) != 0) {
        FcValue(v, line, sizeof line);
    }
    if (panelChanged && pl[0]) QbAdd(line, sizeof line, pl);
    g_fcBack = false;
    g_fc = v;
    if (line[0]) SayLine(line, oga::Priority::Normal);
    return true;
}
// Where Am I: "Friend Card Settings. PPSSPP's card. Message: .... Icon: Warrior, 1 of 56.
// Select a player icon. Square: Export."
static bool SayFc(oga::Priority pri)
{
    FcView v;
    if (!FcRead(&v) || v.kbd) return false;
    char line[1400], s[512], m[NAME_TEXT_MAX], pl[128];
    snprintf(line, sizeof line, "Friend Card Settings.");
    uint32_t card = FcCard();
    if (card && NameTextAt(card + FC_NAME, m, sizeof m) && m[0]) { snprintf(s, sizeof s, "%s's card.", m); QbAdd(line, sizeof line, s); }
    FcMessage(m, sizeof m);
    if (m[0]) { snprintf(s, sizeof s, "Message: %s", m); PtyStop(s, sizeof s); QbAdd(line, sizeof line, s); }
    FcRow(v, s, sizeof s); QbAdd(line, sizeof line, s);
    FcHelp(v, s, sizeof s); QbAdd(line, sizeof line, s);
    FcPanelLine(v, pl, sizeof pl);
    if (pl[0]) QbAdd(line, sizeof line, pl);
    QbAdd(line, sizeof line, "Square: Export.");
    SayLine(line, pri);
    return true;
}

// ---- Data Config's Original Rules (addendum 113) ----
// One object O, its address at 0x096B6C10 while the screen is up (another screen's word
// otherwise). O+0xD4 is the pak handle (table 2 the labels: 27 "My Rules", 28 "Preset Rules",
// 30 "Last Update:", 31 to 34 the slot menu, 36 "Delete this rule?", 41 "No Rule", 42 "No
// Name"; table 7 the help lines and the preset rules' names, 24 to 28). Two columns of five:
// the rows' widget at O+0x52D0 (tag 8, cursor +4, max 4 at +0xC) and the columns' at
// O+0x52FC (tag 9, cursor +4: 0 My Rules, 1 Preset Rules; max 1 at +0xC). O+0x3D8 reads 2
// on the list and 7 in the rule editor. O+0x3DC holds what is open over the list: 0x80000
// the slot menu (Edit, Change Name, Assign to Battles, Delete; Cross on a slot of My Rules,
// its widget at O+0x5328, tag 8, max 3), 0x400000 "Delete this rule?" (its Yes/No box at
// 0x096B4B80, tag 9, cursor +4 with 0 Yes and 1 No, max 1 at +0xC; it opens on No), and
// 0x800000 Change Name's PSP notice and keyboard (the request at O+0x5710, its one field at
// O+0x5790, whose text pointers point at O+0x54FC once the keyboard is up). The help line:
// 52 under an empty slot, "Last Update: 2026/12/07" under a kept one, 47 to 51 under the
// presets. The save keeps the five rules from *(0x089D712C) + 0x3E0B0, 0x154 bytes each: the
// name at +0 (UTF-16, 12 units and its end), the settings from +0x1A as halfwords, and the
// last update at +0x150 (year << 20 | month << 16 | day << 11 | ..., 0 for an empty slot).
// The rule assigned to battles (a check mark on the list) is the word at +0x3E754, -1 for
// none. Measured on the disc 2026-12-13.
static const uint32_t OR_HOLD = 0x096B6C10u, OR_PAK = 0xD4u, OR_STATE = 0x3D8u, OR_FLAGS = 0x3DCu;
static const uint32_t OR_ROWS = 0x52D0u, OR_COLS = 0x52FCu, OR_MENU = 0x5328u, OR_BOX = 0x096B4B80u;
static const uint32_t OR_OSK = 0x5710u, OR_OSK_DATA = 0x5790u, OR_OSK_TEXT = 0x54FCu;
static const uint32_t OR_ON_LIST = 2u, OR_ON_EDITOR = 7u;
static const uint32_t OR_F_MENU = 0x80000u, OR_F_DELETE = 0x400000u, OR_F_RENAME = 0x800000u;
static const uint32_t OR_SAVE_RULES = 0x3E0B0u, OR_RULE_SIZE = 0x154u, OR_RULE_STAMP = 0x150u, OR_ASSIGNED = 0x3E754u;
static const uint32_t OR_NAME_UNITS = 12u;
static const int OR_RULES = 5, OR_MENU_ITEMS = 4;
static const int OR_T_LABELS = 2, OR_T_HELP = 7;
static const int OR_MY_RULES = 27, OR_LAST_UPDATE = 30, OR_MENU_LINE = 31, OR_ASK_DELETE = 36, OR_NO_RULE = 41, OR_NO_NAME = 42;
static const int OR_PRESET = 24, OR_PRESET_HELP = 47, OR_MY_HELP = 52;
enum OrScreen { OR_S_NONE = -1, OR_S_LIST, OR_S_MENU, OR_S_DELETE, OR_S_RENAME, OR_S_EDITOR };

struct OrView {
    int screen = OR_S_NONE;
    int col = -1, row = -1;
    int menu = -1;        // the slot menu's cursor
    int box = -1;         // Delete's Yes (0) or No (1)
    char slot[160] = "";  // the row as said: "No Name, assigned, 3 of 5."
    char help[192] = "";
};
static OrView g_or;

static uint32_t OrObj(uint32_t* pakOut)
{
    if (!g_host) return 0;
    uint32_t o = u32(OR_HOLD);
    if (!PdmHeap(o)) return 0;
    uint32_t st = u32(o + OR_STATE);
    if (st != OR_ON_LIST && st != OR_ON_EDITOR) return 0;
    if (u32(o + OR_ROWS) != 8u || u32(o + OR_ROWS + 0xCu) != (uint32_t) (OR_RULES - 1) || u32(o + OR_ROWS + 4u) >= (uint32_t) OR_RULES) return 0;
    if (u32(o + OR_COLS) != 9u || u32(o + OR_COLS + 0xCu) != 1u || u32(o + OR_COLS + 4u) > 1u) return 0;
    uint32_t pak = u32(o + OR_PAK);
    if (!PakTable(pak, (uint32_t) OR_T_HELP)) return 0;
    *pakOut = pak;
    return o;
}
static uint32_t OrRenameOsk(void)
{
    uint32_t pak = 0, o = OrObj(&pak);
    if (!o || u32(o + OR_STATE) != OR_ON_LIST || (u32(o + OR_FLAGS) & OR_F_RENAME) == 0) return 0;
    uint32_t d = o + OR_OSK_DATA;
    if (u32(o + OR_OSK) != 0x40u || u32(o + OR_OSK + 0x30u) != 1u || u32(o + OR_OSK + 0x34u) != d) return 0;
    if (u32(d + 0x20u) != o + OR_OSK_TEXT || u32(d + 0x28u) != o + OR_OSK_TEXT) return 0;
    return d;
}
static void OrLine(uint32_t pak, int t, int line, char* out, size_t cap)
{
    size_t shown;
    if (!MsgLine(PakTable(pak, (uint32_t) t), line, out, cap, &shown)) out[0] = 0;
}
// Slot k's record in the save, 0 when the save isn't there.
static uint32_t OrRule(int k)
{
    uint32_t base = u32(QB_SAVE);
    if (!PdmHeap(base) || k < 0 || k >= OR_RULES) return 0;
    return base + OR_SAVE_RULES + OR_RULE_SIZE * (uint32_t) k;
}
static bool OrKept(int k) { uint32_t r = OrRule(k); return r && u32(r + OR_RULE_STAMP) != 0; }
static bool OrAssigned(int k)
{
    uint32_t base = u32(QB_SAVE);
    return PdmHeap(base) && OrKept(k) && u32(base + OR_ASSIGNED) == (uint32_t) k;
}
// The row: "No Rule, 1 of 5.", "No Name, assigned, 3 of 5." or "Official, 1 of 5.".
static void OrSlot(uint32_t pak, int col, int row, char* out, size_t cap)
{
    char name[NAME_TEXT_MAX] = "";
    if (col == 1) OrLine(pak, OR_T_HELP, OR_PRESET + row, name, sizeof name);
    else if (!OrKept(row)) OrLine(pak, OR_T_LABELS, OR_NO_RULE, name, sizeof name);
    else {
        if (!NameTextAt(OrRule(row), name, sizeof name, OR_NAME_UNITS)) name[0] = 0;
        if (!name[0]) OrLine(pak, OR_T_LABELS, OR_NO_NAME, name, sizeof name);
    }
    out[0] = 0;
    if (!name[0]) { snprintf(out, cap, "%d of %d.", row + 1, OR_RULES); return; }
    snprintf(out, cap, "%s%s, %d of %d.", name, col == 0 && OrAssigned(row) ? ", assigned" : "", row + 1, OR_RULES);
}
// The help line under the list: the preset's own words, the slot's last update, or the
// line under an empty slot.
static void OrHelp(uint32_t pak, int col, int row, char* out, size_t cap)
{
    out[0] = 0;
    if (col == 1) { OrLine(pak, OR_T_HELP, OR_PRESET_HELP + row, out, cap); PtyStop(out, cap); return; }
    if (!OrKept(row)) { OrLine(pak, OR_T_HELP, OR_MY_HELP, out, cap); PtyStop(out, cap); return; }
    uint32_t t = u32(OrRule(row) + OR_RULE_STAMP), y = t >> 20, m = (t >> 16) & 0xFu, d = (t >> 11) & 0x1Fu;
    char lead[64];
    OrLine(pak, OR_T_LABELS, OR_LAST_UPDATE, lead, sizeof lead);
    if (lead[0] && m >= 1 && m <= 12 && d >= 1 && d <= 31) snprintf(out, cap, "%s %04u/%02u/%02u.", lead, y, m, d);
}
static bool OrRead(OrView* v, uint32_t* pakOut)
{
    *v = OrView();
    uint32_t pak = 0, o = OrObj(&pak);
    if (!o) return false;
    *pakOut = pak;
    v->col = (int) u32(o + OR_COLS + 4u);
    v->row = (int) u32(o + OR_ROWS + 4u);
    if (u32(o + OR_STATE) == OR_ON_EDITOR) { v->screen = OR_S_EDITOR; return true; }
    uint32_t f = u32(o + OR_FLAGS);
    OrSlot(pak, v->col, v->row, v->slot, sizeof v->slot);
    OrHelp(pak, v->col, v->row, v->help, sizeof v->help);
    if (f == 0) v->screen = OR_S_LIST;
    else if (f == OR_F_MENU && v->col == 0) {
        uint32_t m = o + OR_MENU;
        if (u32(m) != 8u || u32(m + 0xCu) != (uint32_t) (OR_MENU_ITEMS - 1) || u32(m + 4u) >= (uint32_t) OR_MENU_ITEMS) return false;
        v->screen = OR_S_MENU;
        v->menu = (int) u32(m + 4u);
    } else if (f == OR_F_DELETE && v->col == 0) {
        if (u32(OR_BOX) != 9u || u32(OR_BOX + 0xCu) != 1u || u32(OR_BOX + 4u) > 1u) return false;
        v->screen = OR_S_DELETE;
        v->box = (int) u32(OR_BOX + 4u);
    } else if (f == OR_F_RENAME && v->col == 0) v->screen = OR_S_RENAME;
    else return false;
    return true;
}
// "Edit, 1 of 4." An empty slot greys Assign to Battles and Delete, and Cross on them does
// nothing: "Delete, unavailable, 4 of 4."
static const int OR_MENU_KEPT_ONLY = 2;
static void OrMenuItem(uint32_t pak, int row, int i, char* out, size_t cap)
{
    char s[64];
    OrLine(pak, OR_T_LABELS, OR_MENU_LINE + i, s, sizeof s);
    const char* off = i >= OR_MENU_KEPT_ONLY && !OrKept(row) ? "unavailable, " : "";
    if (s[0]) snprintf(out, cap, "%s, %s%d of %d.", s, off, i + 1, OR_MENU_ITEMS);
    else snprintf(out, cap, "%s%d of %d.", off, i + 1, OR_MENU_ITEMS);
}
static void OrDelete(uint32_t pak, const OrView& v, bool ask, char* out, size_t cap)
{
    out[0] = 0;
    if (ask) OrLine(pak, OR_T_LABELS, OR_ASK_DELETE, out, cap);
    QbAdd(out, cap, v.box == 0 ? "Yes." : "No.");
}
// "My Rules." or "Preset Rules."
static void OrColumn(uint32_t pak, int col, char* out, size_t cap)
{
    OrLine(pak, OR_T_LABELS, OR_MY_RULES + col, out, cap);
    PtyStop(out, cap);
}
static void OrReset(void) { g_or = OrView(); }
// True while Original Rules is up.
static bool OrFrame(void)
{
    OrView v;
    uint32_t pak = 0;
    if (!OrRead(&v, &pak)) { g_or = v; return false; }
    char line[1024], s[256];
    line[0] = 0;
    bool fresh = g_or.screen == OR_S_NONE;
    if (v.screen == OR_S_RENAME || v.screen == OR_S_EDITOR) { g_or = v; return true; }   // the keyboard's reader and the editor's speak
    if (v.screen == OR_S_LIST) {
        if (fresh) {
            snprintf(line, sizeof line, "Original Rules.");
            OrColumn(pak, v.col, s, sizeof s); QbAdd(line, sizeof line, s);
            QbAdd(line, sizeof line, v.slot); QbAdd(line, sizeof line, v.help);
        } else if (v.col != g_or.col) {
            OrColumn(pak, v.col, line, sizeof line);
            QbAdd(line, sizeof line, v.slot); QbAdd(line, sizeof line, v.help);
        } else if (v.row != g_or.row || g_or.screen != OR_S_LIST || strcmp(v.slot, g_or.slot) != 0 || strcmp(v.help, g_or.help) != 0) {
            snprintf(line, sizeof line, "%s", v.slot);
            QbAdd(line, sizeof line, v.help);
        }
    } else if (v.screen == OR_S_MENU) {
        if (v.menu != g_or.menu) OrMenuItem(pak, v.row, v.menu, line, sizeof line);
    } else if (v.screen == OR_S_DELETE) {
        if (v.box != g_or.box) OrDelete(pak, v, g_or.screen != OR_S_DELETE, line, sizeof line);   // menu and box are -1 off their screens
    }
    g_or = v;
    if (line[0]) SayLine(line, oga::Priority::Normal);
    return true;
}
// Where Am I: "Original Rules. My Rules. No Name, assigned, 3 of 5. Last Update: 2026/12/07."
// with the slot menu's item or Delete's question after it.
static bool SayOr(oga::Priority pri)
{
    OrView v;
    uint32_t pak = 0;
    if (!OrRead(&v, &pak) || v.screen == OR_S_RENAME || v.screen == OR_S_EDITOR) return false;
    char line[1024], s[256];
    snprintf(line, sizeof line, "Original Rules.");
    OrColumn(pak, v.col, s, sizeof s); QbAdd(line, sizeof line, s);
    QbAdd(line, sizeof line, v.slot); QbAdd(line, sizeof line, v.help);
    if (v.screen == OR_S_MENU) { OrMenuItem(pak, v.row, v.menu, s, sizeof s); QbAdd(line, sizeof line, s); }
    if (v.screen == OR_S_DELETE) { OrDelete(pak, v, true, s, sizeof s); QbAdd(line, sizeof line, s); }
    SayLine(line, pri);
    return true;
}

// ---- Original Rules' rule editor (addendum 114) ----
// Edit on a slot of My Rules, or Cross on a preset, turns O+0x3D8 to 7: the rule's settings
// in five categories, L and R switching them (their widget at O+0x428: tag 10, cursor +4, max
// 4 at +0xC; their names are the help lines of table 1, 120 to 124). The rows' widget is at
// O+0x454 (tag 12, cursor +4, max at +0xC). The rule being edited is copied at O+0x5364 in
// the save's layout: the 21 balance settings as halfwords from +0x1A, in the rows' order. On a
// preset the editor only shows (O+0x5300 still 1) and the bottom line reads table 1, 125. O+0x3DC
// reads 2 on the rows, 0x100002 while a value is being changed and 0x200002 with "Return
// category settings to default?" up (Square; table 2, 35; the Yes/No box at 0x096B4B80 as for
// Delete). The row's setting is at O+0x54C8 and its value as kept at O+0x54CC (the copy takes a
// change later). While a value changes its step is at
// O+0x54D4, from O+0x54D8 to O+0x54DC; the value shown is (step + base) * size, per setting.
// Right past the top wraps to the bottom, and Square there puts the setting's default back.
// The battle settings (category 5) are Calendar Bonus and Artifacts (table 2, 39 and 40;
// help 44 and 45); a row's look is the halfword at O+0x566 + 8 * row, 0x32 when disabled,
// beside its slot's id 0x3D + row at O+0x564. The item, accessory and Summonstone lists
// (categories 2 to 4) were empty on the save measured and are not read yet. Measured on the
// disc 2026-12-13.
static const uint32_t ORE_CATS = 0x428u, ORE_ROWS = 0x454u, ORE_RULE = 0x5364u, ORE_VALUES = 0x1Au;
static const uint32_t ORE_EDIT_ROW = 0x54C8u, ORE_VALUE = 0x54CCu, ORE_STEP = 0x54D4u, ORE_STEP_MIN = 0x54D8u, ORE_STEP_MAX = 0x54DCu;
static const uint32_t ORE_LOOKS = 0x564u, ORE_LOOK_ID = 0x3Du, ORE_LOOK_OFF = 0x32u;
static const uint32_t ORE_F_ROWS = 2u, ORE_F_EDIT = 0x100002u, ORE_F_DEFAULT = 0x200002u;
static const int ORE_CAT_COUNT = 5, ORE_BALANCE = 0, ORE_BATTLE = 4, ORE_BALANCE_ROWS = 21, ORE_BATTLE_ROWS = 2;
static const int ORE_T_CATS = 1, ORE_CAT_HELP = 120, ORE_PRESET_LINE = 125, ORE_ASK_DEFAULT = 35;
static const int ORE_BATTLE_NAME = 39, ORE_BATTLE_HELP = 44;
// Each balance setting: its name and help in table 7, and how its step becomes the value shown.
struct OreSetting { int name, help, base, size; };
static const OreSetting kOreBalance[ORE_BALANCE_ROWS] = {
    { 0, 12, 0, 10 }, { 1, 13, 1, 100 }, { 2, 14, 0, 100 }, { 3, 15, 0, 10 }, { 4, 16, 0, 10 },
    { 5, 17, 1, 10 }, { 6, 18, 0, 1 }, { 7, 19, 0, 10 }, { 8, 20, 0, 100 }, { 9, 21, 1, 1 },
    { 10, 22, 0, 1 }, { 11, 23, -100, 1 }, { 29, 32, 0, 100 }, { 30, 33, 0, 100 }, { 31, 34, 0, 100 },
    { 36, 41, 0, 10 }, { 37, 42, 0, 10 }, { 38, 43, 0, 10 }, { 39, 44, 0, 100 }, { 40, 45, 0, 100 },
    { 35, 46, 1, 1 },
};
enum OreScreen { ORE_S_NONE = -1, ORE_S_ROWS, ORE_S_EDIT, ORE_S_DEFAULT };
struct OreView {
    int screen = ORE_S_NONE;
    int cat = -1, row = -1, rows = 0;
    bool preset = false;
    int box = -1;            // the default box's Yes (0) or No (1)
    int value = 0;           // the balance setting's value, saved or being changed
    bool hasValue = false;
    bool off = false;        // a battle setting disabled
    char name[96] = "";
};
static OreView g_ore;
static uint32_t OreObj(uint32_t* pakOut)
{
    uint32_t o = OrObj(pakOut);
    if (!o || u32(o + OR_STATE) != OR_ON_EDITOR) return 0;
    if (u32(o + ORE_CATS) != 10u || u32(o + ORE_CATS + 0xCu) != (uint32_t) (ORE_CAT_COUNT - 1) || u32(o + ORE_CATS + 4u) >= (uint32_t) ORE_CAT_COUNT) return 0;
    if (u32(o + ORE_ROWS) != 12u || u32(o + ORE_ROWS + 4u) > u32(o + ORE_ROWS + 0xCu)) return 0;
    if (!PakTable(*pakOut, (uint32_t) ORE_T_CATS)) return 0;
    return o;
}
static bool OreRead(OreView* v, uint32_t* pakOut)
{
    *v = OreView();
    uint32_t pak = 0, o = OreObj(&pak);
    if (!o) return false;
    *pakOut = pak;
    uint32_t f = u32(o + OR_FLAGS);
    v->cat = (int) u32(o + ORE_CATS + 4u);
    v->row = (int) u32(o + ORE_ROWS + 4u);
    v->rows = (int) u32(o + ORE_ROWS + 0xCu) + 1;
    v->preset = u32(o + OR_COLS + 4u) == 1u;
    if (v->cat == ORE_BALANCE) {
        if (v->rows != ORE_BALANCE_ROWS) return false;
        const OreSetting& s = kOreBalance[v->row];
        OrLine(pak, OR_T_HELP, s.name, v->name, sizeof v->name);
        // The row's value as kept: O+0x54CC follows the row (the copy at O+0x5364 takes a
        // change only later).
        if (u32(o + ORE_EDIT_ROW) == (uint32_t) v->row) v->value = (int32_t) u32(o + ORE_VALUE);
        else v->value = s16(o + ORE_RULE + ORE_VALUES + 2u * (uint32_t) v->row);
        v->hasValue = true;
        if (f == ORE_F_EDIT) {
            int32_t st = (int32_t) u32(o + ORE_STEP), lo = (int32_t) u32(o + ORE_STEP_MIN), hi = (int32_t) u32(o + ORE_STEP_MAX);
            if (u32(o + ORE_EDIT_ROW) != (uint32_t) v->row || lo < 0 || hi > 9999 || st < lo || st > hi) return false;
            v->value = (st + s.base) * s.size;
        }
    } else if (v->cat == ORE_BATTLE) {
        if (v->rows != ORE_BATTLE_ROWS) return false;
        uint32_t look = o + ORE_LOOKS + 8u * (uint32_t) v->row;
        if (g_host->read16(g_host->ctx, look) != ORE_LOOK_ID + (uint32_t) v->row) return false;
        OrLine(pak, OR_T_LABELS, ORE_BATTLE_NAME + v->row, v->name, sizeof v->name);
        v->off = g_host->read16(g_host->ctx, look + 2u) == ORE_LOOK_OFF;
    }
    if (f == ORE_F_ROWS) v->screen = ORE_S_ROWS;
    else if (f == ORE_F_EDIT && v->cat == ORE_BALANCE && !v->preset) v->screen = ORE_S_EDIT;
    else if (f == ORE_F_DEFAULT && !v->preset) {
        if (u32(OR_BOX) != 9u || u32(OR_BOX + 0xCu) != 1u || u32(OR_BOX + 4u) > 1u) return false;
        v->screen = ORE_S_DEFAULT;
        v->box = (int) u32(OR_BOX + 4u);
    } else return false;
    return true;
}
// "Category 1 of 5. Adjusts battle system and balance settings."
static void OreCategory(uint32_t pak, const OreView& v, char* out, size_t cap)
{
    char s[160];
    OrLine(pak, ORE_T_CATS, ORE_CAT_HELP + v.cat, s, sizeof s);
    PtyStop(s, sizeof s);
    snprintf(out, cap, "Category %d of %d.", v.cat + 1, ORE_CAT_COUNT);
    QbAdd(out, cap, s);
}
// "Initial Stage Bravery: 100, 1 of 21." or "Calendar Bonus, disabled, 1 of 2." Nothing for the
// lists not read.
static void OreRow(const OreView& v, bool pos, char* out, size_t cap)
{
    out[0] = 0;
    char where[24] = "";
    if (pos) snprintf(where, sizeof where, ", %d of %d", v.row + 1, v.rows);
    if (v.cat == ORE_BALANCE) {
        if (v.name[0]) snprintf(out, cap, "%s: %d%s.", v.name, v.value, where);
        else snprintf(out, cap, "%d%s.", v.value, where);
    } else if (v.cat == ORE_BATTLE) {
        snprintf(out, cap, "%s%s%s.", v.name[0] ? v.name : "", v.off ? (v.name[0] ? ", disabled" : "Disabled") : "", where);
        if (!v.name[0] && !v.off && pos) snprintf(out, cap, "%d of %d.", v.row + 1, v.rows);
    }
}
static void OreHelp(uint32_t pak, const OreView& v, char* out, size_t cap)
{
    out[0] = 0;
    if (v.cat == ORE_BALANCE) OrLine(pak, OR_T_HELP, kOreBalance[v.row].help, out, cap);
    else if (v.cat == ORE_BATTLE) OrLine(pak, OR_T_LABELS, ORE_BATTLE_HELP + v.row, out, cap);
    PtyStop(out, cap);
}
static void OreDefault(uint32_t pak, const OreView& v, bool ask, char* out, size_t cap)
{
    out[0] = 0;
    if (ask) OrLine(pak, OR_T_LABELS, ORE_ASK_DEFAULT, out, cap);
    QbAdd(out, cap, v.box == 0 ? "Yes." : "No.");
}
// The rule's name, from the copy being edited.
static void OreTitle(uint32_t pak, char* out, size_t cap)
{
    uint32_t o = u32(OR_HOLD);
    if (!NameTextAt(o + ORE_RULE, out, cap, OR_NAME_UNITS) || !out[0]) OrLine(pak, OR_T_LABELS, OR_NO_NAME, out, cap);
    PtyStop(out, cap);
}
static void OreArrival(uint32_t pak, const OreView& v, char* line, size_t cap)
{
    char s[512];
    OreTitle(pak, line, cap);
    if (v.preset) { OrLine(pak, ORE_T_CATS, ORE_PRESET_LINE, s, sizeof s); PtyStop(s, sizeof s); QbAdd(line, cap, s); }
    OreCategory(pak, v, s, sizeof s); QbAdd(line, cap, s);
    OreRow(v, true, s, sizeof s); QbAdd(line, cap, s);
    OreHelp(pak, v, s, sizeof s); QbAdd(line, cap, s);
}
static void OreReset(void) { g_ore = OreView(); }
// True while the rule editor is up.
static bool OreFrame(void)
{
    OreView v;
    uint32_t pak = 0;
    if (!OreRead(&v, &pak)) { g_ore = v; return false; }
    char line[1400], s[512];
    line[0] = 0;
    const OreView& w = g_ore;
    if (w.screen == ORE_S_NONE) {
        OreArrival(pak, v, line, sizeof line);
        if (v.screen == ORE_S_EDIT) { snprintf(s, sizeof s, "Changing: %d.", v.value); QbAdd(line, sizeof line, s); }
        if (v.screen == ORE_S_DEFAULT) { OreDefault(pak, v, true, s, sizeof s); QbAdd(line, sizeof line, s); }
    } else if (v.cat != w.cat) {
        OreCategory(pak, v, line, sizeof line);
        OreRow(v, true, s, sizeof s); QbAdd(line, sizeof line, s);
        OreHelp(pak, v, s, sizeof s); QbAdd(line, sizeof line, s);
    } else if (v.screen == ORE_S_EDIT) {
        if (w.screen != ORE_S_EDIT) snprintf(line, sizeof line, "Changing: %d.", v.value);
        else if (v.value != w.value) snprintf(line, sizeof line, "%d.", v.value);
    } else if (v.screen == ORE_S_DEFAULT) {
        if (v.box != w.box) OreDefault(pak, v, w.screen != ORE_S_DEFAULT, line, sizeof line);
    } else if (v.row != w.row) {
        OreRow(v, true, line, sizeof line);
        OreHelp(pak, v, s, sizeof s); QbAdd(line, sizeof line, s);
    } else if (w.screen != ORE_S_ROWS || v.value != w.value || v.off != w.off) {
        OreRow(v, false, line, sizeof line);   // the value kept or put back, the default, Cross on a battle setting
        if (v.cat == ORE_BATTLE && !v.off) QbAdd(line, sizeof line, "Enabled.");
    }
    g_ore = v;
    if (line[0]) SayLine(line, oga::Priority::Normal);
    return true;
}
// Where Am I: the rule, the category, the row and its help, and what is open over it.
static bool SayOre(oga::Priority pri)
{
    OreView v;
    uint32_t pak = 0;
    if (!OreRead(&v, &pak)) return false;
    char line[1400], s[512];
    OreArrival(pak, v, line, sizeof line);
    if (v.screen == ORE_S_EDIT) { snprintf(s, sizeof s, "Changing: %d. Left and Right to change, Square for the default, Cross to keep.", v.value); QbAdd(line, sizeof line, s); }
    if (v.screen == ORE_S_DEFAULT) { OreDefault(pak, v, true, s, sizeof s); QbAdd(line, sizeof line, s); }
    if (v.screen == ORE_S_ROWS && !v.preset) QbAdd(line, sizeof line, "Square: return the category to default.");
    SayLine(line, pri);
    return true;
}

// ---- Quick Battle (Party)'s battle setup (addendum 105) ----
// After CPU Select, the setup hangs one object S in the menu arena, its pointer twice at
// 0x096B6200. S+0x64C is the pak handle (Quick Battle's own) and S+0x650.. the numbers of the
// pak's tables an option record names: 0, 3, 1, 9, 12, 11. S+4 is 2 on the list of matches
// and 3 with a match's settings box open. The list's widget is at S+0x5A0 (cursor +4: 0 to 4
// the matches, 5 Enter Battle). *(S+0x7CA4) points to the format word: 0 Tournament (table 0,
// line 99), 1 Round-Robin (line 100); Square swaps it. The two parties: the player's at
// S+0x768, the CPU's at S+0x894, in the save's record layout. Row m pairs member m of each.
// Each match keeps a block 0x16DC long from S+0xA58: its settings at +0 (laid out like Quick
// Battle's setup, addendum 95) and the stage it has kept at +0x1584 (S+0x1FDC for the 1st),
// an option of its stage row. The row draws the stage's name in the text at S+0x52C+4m. The
// box (Cross on a match, Circle closes it and keeps the changes) has its widget at S+0x5CC
// (cursor +4: Stage, Strength (CPU), Level (CPU), Type (CPU), Rules) and its text slots at
// S+0x4D8; it works on the match's settings in place. Measured on the disc 2026-12-09.
static const uint32_t PS_HOLD = 0x096B6200u, PS_PAK = 0x64Cu, PS_TABLES = 0x650u;
static const uint32_t PS_LIST = 0x5A0u, PS_BOX = 0x5CCu, PS_FORMAT = 0x7CA4u, PS_PLAYER = 0x768u, PS_CPU = 0x894u;
static const uint32_t PS_STAGE = 0x1FDCu, PS_ROW_SLOTS = 0x52Cu, PS_BOX_DATA = 0xA58u, PS_BOX_SLOTS = 0x4D8u, PS_MATCH = 0x16DCu;
static const uint32_t kPsTables[6] = { 0, 3, 1, 9, 12, 11 };
static const int PS_ON_LIST = 2, PS_ON_BOX = 3, PS_ENTER = 5, PS_BOX_LAST = 4, PS_TOURNAMENT = 99;
enum PsScreen { PS_NONE = -1, PS_S_LIST, PS_S_BOX };
struct PsView {
    int screen = PS_NONE;
    int cursor = -1;
    int format = -1;
    uint32_t s = 0;
    char item[400] = "";
};
static uint32_t PsObj(uint32_t* pakOut)
{
    uint32_t s = u32(PS_HOLD);
    if (!PdmHeap(s) || u32(PS_HOLD + 4u) != s) return 0;
    for (uint32_t i = 0; i < 6u; i++) if (u32(s + PS_TABLES + 4u * i) != kPsTables[i]) return 0;
    uint32_t pak = u32(s + PS_PAK);
    if (!pak || PakDrawn(PakTable(pak, 0), QS_ENTER) <= 0) return 0;
    uint32_t w = s + PS_LIST;
    if (u32(w + 0x20u) != 0u || u32(w + 0x24u) != (uint32_t) PS_ENTER || u32(w + 4u) > (uint32_t) PS_ENTER) return 0;
    *pakOut = pak;
    return s;
}
static QsSrc PsBoxSrc(uint32_t s, uint32_t pak, uint32_t m) { QsSrc q = { s + PS_BOX_DATA + PS_MATCH * m, s + PS_BOX_SLOTS, pak, s + PS_TABLES }; return q; }
// "Tournament." or "Round-Robin."; false on any other word.
static bool PsFormat(uint32_t s, uint32_t pak, int* f, char* out, size_t cap)
{
    uint32_t p = u32(s + PS_FORMAT), w = PdmHeap(p) ? u32(p) : 2u;
    if (w > 1u) return false;
    *f = (int) w;
    PtyPak(pak, 0, PS_TOURNAMENT + (int) w, out, cap);
    if (!out[0]) return false;
    PtyStop(out, cap);
    return true;
}
// Match m: "1st: Vaan, Freelancer, against Tifa Lockhart. Stage: Random.", "2nd: Laguna Loire,
// Freelancer. Stage: Random." or "3rd: empty."; m 5 is "Enter Battle.". False when a name is
// not found or the stage's drawn text does not match.
static bool PsRow(uint32_t s, uint32_t pak, int m, char* out, size_t cap)
{
    if (m == PS_ENTER) {
        PtyPak(pak, 0, QS_ENTER, out, cap);
        PtyStop(out, cap);
        return out[0] != 0;
    }
    uint32_t pl = s + PS_PLAYER, cpu = s + PS_CPU, k = (uint32_t) m;
    bool hasP = k < PtyMembers(pl), hasC = k < PtyMembers(cpu);
    uint32_t slot = u32(s + PS_ROW_SLOTS + 4u * k);
    if (!hasP && !hasC) {
        if (slot) return false;
        snprintf(out, cap, "%s: empty.", kOrdinals[m]);
        return true;
    }
    char who[64] = "", job[64] = "", foe[64] = "", stage[96];
    if (hasP) {
        PtyCharName(pak, kPtyQb, PtyMemberId(pl, k), who, sizeof who);
        PtyJobName(pak, kPtyQb, PtyMemberJob(pl, k), job, sizeof job);
        if (!who[0] || !job[0]) return false;
    }
    if (hasC) {
        PtyCharName(pak, kPtyQb, PtyMemberId(cpu, k), foe, sizeof foe);
        if (!foe[0]) return false;
    }
    if (!PdmHeap(slot)) return false;
    int v = s8at(s + PS_STAGE + PS_MATCH * k), n = s8at(s + PS_BOX_DATA + PS_MATCH * k + 6u);
    if (v < 0 || v >= n || !QsOption(PsBoxSrc(s, pak, k), 0, v, (int) u32(slot + 4u), stage, sizeof stage)) return false;
    if (hasP && hasC) snprintf(out, cap, "%s: %s, %s, against %s. Stage: %s.", kOrdinals[m], who, job, foe, stage);
    else if (hasP) snprintf(out, cap, "%s: %s, %s. Stage: %s.", kOrdinals[m], who, job, stage);
    else snprintf(out, cap, "%s: against %s. Stage: %s.", kOrdinals[m], foe, stage);
    return true;
}
// A box row k as QsRowLine says it: "Stage: Random, 1 of 15." or with label false "Random, 1
// of 15.".
static bool PsBoxLine(uint32_t s, uint32_t pak, int k, bool label, char* out, size_t cap)
{
    uint32_t m = u32(s + PS_LIST + 4u);   // PsRead has checked m
    if (k < 0 || k > PS_BOX_LAST) return false;
    char v[96];
    int place = 0, count = 0;
    const QsRow& r = kQsRows[k + 1];
    if (!QsValueAt(PsBoxSrc(s, pak, m), r.data, v, sizeof v, &place, &count)) return false;
    if (label) snprintf(out, cap, "%s: %s, %d of %d.", r.label, v, place, count);
    else snprintf(out, cap, "%s, %d of %d.", v, place, count);
    return true;
}
static bool PsRead(PsView* v)
{
    *v = PsView();
    uint32_t pak = 0, s = PsObj(&pak);
    if (!s) return true;
    v->s = s;
    char f[64];
    if (!PsFormat(s, pak, &v->format, f, sizeof f)) return false;
    int st = (int) u32(s + 4u), c = (int) u32(s + PS_LIST + 4u);
    if (st == PS_ON_LIST) {
        if (!PsRow(s, pak, c, v->item, sizeof v->item)) return false;
        v->screen = PS_S_LIST; v->cursor = c;
        return true;
    }
    if (st != PS_ON_BOX || c == PS_ENTER) return false;
    uint32_t b = s + PS_BOX;
    if (u32(b + 0x20u) != 0u || u32(b + 0x24u) != (uint32_t) PS_BOX_LAST || u32(b + 4u) > (uint32_t) PS_BOX_LAST) return false;
    int k = (int) u32(b + 4u);
    if (!PsBoxLine(s, pak, k, true, v->item, sizeof v->item)) return false;
    v->screen = PS_S_BOX; v->cursor = k;
    return true;
}
static PsView g_ps;
static void PsReset(void) { g_ps = PsView(); }
// True while the setup is up.
static bool PsFrame(void)
{
    PsView v;
    if (!PsRead(&v)) return g_ps.screen != PS_NONE || v.s != 0;
    if (v.screen == PS_NONE) { g_ps = v; return false; }
    char line[512];
    line[0] = 0;
    uint32_t pak = u32(v.s + PS_PAK);
    if (g_ps.screen == PS_NONE) {
        char f[64];
        int fw;
        // back from Job Bonus Settings (R) the setup says only where the cursor is
        if (g_ptyEnded != PTY_S_JOBS) {
            snprintf(line, sizeof line, "Quick Battle (Party).");
            if (PsFormat(v.s, pak, &fw, f, sizeof f)) QbAdd(line, sizeof line, f);
        }
        QbAdd(line, sizeof line, v.item);
    } else if (v.screen != g_ps.screen || v.cursor != g_ps.cursor) {
        snprintf(line, sizeof line, "%s", v.item);
    } else if (v.format != g_ps.format) {
        int fw;
        PsFormat(v.s, pak, &fw, line, sizeof line);
    } else if (strcmp(v.item, g_ps.item) != 0) {
        if (v.screen != PS_S_BOX || !PsBoxLine(v.s, pak, v.cursor, false, line, sizeof line)) snprintf(line, sizeof line, "%s", v.item);
    }
    g_ps = v;
    g_ptyEnded = PTY_NONE;
    if (line[0]) SayLine(line, oga::Priority::Normal);
    return true;
}
// "Quick Battle (Party), Tournament. 1st: ..." or, in the box, "1st match. Stage: Random, 1 of 15."
static bool SayPs(oga::Priority pri)
{
    PsView v;
    if (!PsRead(&v) || v.screen == PS_NONE) return false;
    uint32_t pak = u32(v.s + PS_PAK);
    char line[512], f[64];
    int fw;
    if (v.screen == PS_S_BOX) snprintf(line, sizeof line, "%s match.", kOrdinals[u32(v.s + PS_LIST + 4u)]);
    else if (PsFormat(v.s, pak, &fw, f, sizeof f)) snprintf(line, sizeof line, "Quick Battle (Party), %s", f);
    else return false;
    QbAdd(line, sizeof line, v.item);
    SayLine(line, pri);
    return true;
}

// ---- Story Mode's screens before a chapter (addendum 94) ----
// Story Mode's own menu object hangs off the board's UI holder: *(0x08B41CC0) + 0x4F8 (0
// outside Story Mode), its working block at +8, which is the object + 0x80. In the block:
// +0x228 the handle of the "mess pak" it reads (table 2 its lines, table 11 the stage names),
// +0x22C one text object a slot (+4 the drawn length), +0x2A8 flags, +0x2AC the screen's state,
// +0x2B4 the highlighted scenario (+0x2B8 how many are offered, their ids from +0x308),
// +0x2BC a carousel position per scenario, +0x2C4 the box cursor (0 Yes or the first row), and
// from +0x628 a list of chapter ids per scenario, 0x2CC apart, its count at +0x30. A chapter
// id is a row of the game's own table (0x08A93A32 for scenario 0, 0x08A93A7A for the others),
// 8 bytes: the title line, the synopsis (or difficulty) line and the two "Play this story?"
// lines (flag 0x20 picks the second for scenario 0, the first for the others). The story in
// progress is the object's +0x20 record + 20 * scenario: +0x2A its stage line, +0x2C its
// chapter (1-based; scenario 1 maps it through 0x08A93ADA). Measured on the disc 2026-12-07.
static const uint32_t SM_HOLDER = 0x08B41CC0u, SM_OBJ = 0x4F8u, SM_BLOCK = 0x80u, SM_SAVE = 0x20u;
static const uint32_t SM_PAK = 0x228u, SM_SLOTS = 0x22Cu, SM_FLAGS = 0x2A8u, SM_STATE = 0x2ACu;
static const uint32_t SM_PICK = 0x2B4u, SM_PICKS = 0x2B8u, SM_CAROUSEL = 0x2BCu, SM_ROW = 0x2C4u, SM_SCENS = 0x308u;
static const uint32_t SM_LIST = 0x628u, SM_LIST_SIZE = 0x2CCu, SM_LIST_COUNT = 0x30u;
static const uint32_t SM_ROWS0 = 0x08A93A32u, SM_ROWS1 = 0x08A93A7Au, SM_ORDER1 = 0x08A93ADAu;
static const uint32_t SM_SCENARIO = 0x69u, SM_PROGRESS = 0x6Eu, SM_CONTINUE = 0x73u, SM_CHAPTERS = 0xCDu;
static const uint32_t SM_PLAY = 0xD2u, SM_ABANDON = 0xD7u, SM_DEPART = 0x19Au;
// The blue notice banner over the chapter-card screen (addendum 155): the game's text table
// holds "A new tale has been added to Story Mode!" (UTF-16LE, RAM 0x096b87a2 / 0x096b87f6).
// It is drawn while the Story Mode block's +0x2A8 flags have BOTH bits 0x100 and 0x200 set:
// measured on the old save's Epilogue-card arrival with the banner up (flags 0x30A) and on
// the same card after it faded (0x01A); the 0x30A -> 0x31A -> 0x01A fade leaves the banner
// visible until the 0x100/0x200 pair clears. The bits are cleared by the game itself, so the
// reader only observes them (writing them by hand is overwritten every frame).
static const uint32_t SM_BANNER_BITS = 0x300u;
static const char kSmTaleBanner[] = "A new tale has been added to Story Mode!";
// The Epilogue's two screens (measured on the disc 2026-12-26, the 100% save loaded): the
// Player Select party-order screen is state 0x131 and the "Play this story?" box that follows
// it is state 0x136 (a Bonus Line box). Rows 0-7 of the game's chapter table put the Bonus
// Line question in the fourth field too, so the box reads like SM_PLAY's with its row field.
// Scenario 000 (Confessions of the Creator, the select row "An Untold Tale") opens the
// Player Select party-order screen in state 0x195 (live 2026-12-31 on the 100% save, Cross on
// the scenario list): the same block layout as 0x131 (cursor +0x3A78, mode +0x3A80/+0x3A98,
// held slot +0x3AA0, five {id, job} pairs from +0x3A4C), but the scenario pick is 2 and the
// screen shows no help line. The phase word +0x3404 is 2 as on the 013 party-creation list,
// so party creation is keyed on the state, not on the phase.
static const uint32_t SM_PLAYER = 0x131u, SM_PLAYER_000 = 0x195u, SM_PLAY_ALT = 0x136u;
// Player Select: the five party members are {id, job} pairs from the block at +0x3A4C (8 bytes
// each); +0x3A78 is the cursor (0 to 4 the slots, 5 OK); +0x3A80 (mirrored at +0x3A98) is 5
// normally and 4 while a member is picked up, +0x3AA0 the picked slot. Cross on a member picks
// it up; Cross on another swaps the two (the cursor then stays on the target); Circle cancels
// the pick; Circle off a pick leaves for the carousel; Up and Down wrap the six rows. The pak's
// table 10 line 103 is the help "Cannot change party roster. *Party can be repositioned at any
// time." and its character names follow QbNameLine's numbering with table 10's offsets.
static const uint32_t SM_PARTY_LIST = 0x3A4Cu, SM_PARTY_CURSOR = 0x3A78u;
static const uint32_t SM_PARTY_MODE = 0x3A80u, SM_PARTY_MODE2 = 0x3A98u, SM_PARTY_SRC = 0x3AA0u;
static const uint32_t SM_PARTY_SLOTS = 5u, SM_PARTY_ITEMS = 6u;
static const uint32_t SM_PARTY_NORMAL = 5u, SM_PARTY_PICK = 4u;
static const int SM_PARTY_TEXT = 10, SM_PARTY_HELP = 103;
// Scenario 013's Epilogue party-creation screen (live 2026-12-29) reuses state 0x131
// with an EMPTY roster the player fills from a character grid: the screen's phase word at
// +0x3404 is 2 in the slot list and 3/4 in the character grid; the cursor (+0x3A78) is the
// slot being filled (0..4) or 5 OK; +0x3A80/+0x3A98 is 5 in the slot list and 4 in the grid
// (the same value the 012 party-order screen uses for "holding a member", so the phase word
// is what tells the two screens apart); the grid cursor is +0x434C row (0/1) and +0x4348
// column + 2 (0..5). Slots are empty (id 0) until filled; character tiles 0..9 are the ten
// original heroes, ids 1, 3, ..., 19 (measured: tile 0 Warrior of Light 1, tile 5 Terra 11);
// tile 10 is "One slot random" and tile 11 "Reset highlighted slot", the game's own banner
// words. The help line is the pak's table 10 line 104, "Please create a party. Party roster
// cannot be changed in a gateway." (line 103 is the 012 roster-order screen's).
static const uint32_t SM_PARTY_PHASE = 0x3404u, SM_GRID_ROW = 0x434Cu, SM_GRID_COL = 0x4348u;
static const uint32_t SM_PARTY_PHASE_LIST = 2u, SM_PARTY_PHASE_GRID = 3u, SM_PARTY_PHASE_GRID0 = 4u;
static const uint32_t SM_GRID_ROWS = 2u, SM_GRID_COLS = 6u;
static const int SM_PARTY_CREATE_HELP = 104;
// The Report pages after a chapter (addendum 140). In the block: +0x2D0 the report showing (an
// index into the s16 report ids from +0x32C), +0x2D4 its page and +0x2D8 how many pages. The
// page's text is a line of the pak's table 4 in slot 23. The game finds that line through the
// object's +0x1C record (0x08A96D90): +4 a count and +0x70 rows of 8 bytes, +2 a report id, +4
// the line, the report's pages in order. A word on a page in aqua (0x1F, a letter, then a
// colour up to 0x1B) is a term: Square points at it (state 0x1FC) and Cross on it offers a
// story in a Yes/No box (state 0x1FE), table 3's lines at +0x2E8 (its subtitle, slot 18), +0x2EC
// (what it is about, slot 19) and +0x2F0 (the question, slot 21), the cursor at +0x2C4.
static const uint32_t SM_REPORT = 0x1F9u, SM_REPORT_TERM = 0x1FCu, SM_REPORT_WATCH = 0x1FEu;
static const uint32_t SM_REP_SHOWING = 0x2D0u, SM_REP_PAGE = 0x2D4u, SM_REP_PAGES = 0x2D8u, SM_REP_IDS = 0x32Cu;
static const uint32_t SM_REP_RECORD = 0x1Cu, SM_REP_COUNT = 4u, SM_REP_ROWS = 0x70u, SM_REP_ROW = 8u;
// The disc's report list holds up to 20 ids (0..19) with 86 rows over all 20 (live 2026-12-31 on
// the 100% save, the Reports screen counting "19" and "20" at the end); the old bound of 18 left
// reports 19 and 20 silent. The report manager FUN_08a97750 (OVL_MENU_APP.ELF) keeps the number of
// unlocked reports at block+0x320 and puts their ids at +0x32C: only unlocked reports are in the
// list (6 on the old save in 012's Chapter 6 with flags 541..546 and 547..560 clear; 18 with 559
// and 560 clear; 20 on the 100% save), and the screen wraps past the end, so the index is bounded
// by that count (live 2027-01-01, t_d6937a13). A locked report has no row on the screen.
static const uint32_t SM_REP_IDS_MAX = 20u, SM_REP_ROWS_MAX = 256u, SM_REP_PAGES_MAX = 16u, SM_REP_LIST_COUNT = 0x320u;
static const uint32_t SM_WATCH_SUB = 0x2E8u, SM_WATCH_ABOUT = 0x2ECu, SM_WATCH_ASK = 0x2F0u;
static const int SM_REP_TEXT = 4, SM_SUBS = 3, SM_REP_SLOT = 23, SM_WATCH_SUB_SLOT = 18, SM_WATCH_ABOUT_SLOT = 19, SM_WATCH_ASK_SLOT = 21;
static const int SM_TEXT = 2, SM_STAGES = 11;
static const int SM_LINE_HEAD = 57, SM_LINE_CONTINUE = 58, SM_LINE_RETURN = 59, SM_LINE_ASK_CONTINUE = 60;
static const int SM_LINE_ABANDON = 62, SM_LINE_DEPART = 56;
static uint32_t g_smKey = 0xFFFFFFFFu;
static int g_smRow = -1, g_smChapter = -1;
static int16_t SmH(uint32_t a) { return (int16_t) g_host->read16(g_host->ctx, a); }
// The drawn length of a slot's text, or -1.
static int SmSlotLen(uint32_t blk, int slot)
{
    uint32_t t = u32(blk + SM_SLOTS + 4u * (uint32_t) slot);
    if (!PdmHeap(t)) return -1;
    uint32_t n = u32(t + 4u);
    return n > 512u ? -1 : (int) n;
}
// A line of the pak, when the slot shows it. The slot's length counts each character and
// button icon, not line breaks, colour codes or the code that ends a colour.
static bool SmLine(uint32_t tbl, int line, uint32_t blk, int slot, char* out, size_t cap)
{
    size_t shown;
    if (!MsgLine(tbl, line, out, cap, &shown)) return false;
    int drawn = PakDrawn(tbl, line);
    if (slot >= 0 && SmSlotLen(blk, slot) != drawn) { out[0] = 0; return false; }
    return true;
}
// "Difficulty: ★★☆☆☆" reads as "Difficulty: 2 of 5".
static void SmStars(char* s, size_t cap)
{
    static const char kOn[] = "\xE2\x98\x85", kOff[] = "\xE2\x98\x86";
    char* p = strstr(s, kOn);
    if (!p) return;
    int on = 0, all = 0;
    char* e = p;
    for (;;) {
        if (!strncmp(e, kOn, 3)) { on++; all++; e += 3; }
        else if (!strncmp(e, kOff, 3)) { all++; e += 3; }
        else break;
    }
    char tail[256];
    snprintf(tail, sizeof tail, "%s", e);
    snprintf(p, cap - (size_t) (p - s), "%d of %d%s", on, all, tail);
}
struct SmView { uint32_t blk, state, text, stages; int scen, pick, picks, chapter, chapters, id, row, report, page, pages, line; int pcur = -1, pmode = -1, psrc = -1; uint32_t pids[5] = {0, 0, 0, 0, 0}; int phase = -1, grow = -1, gcol = -1; bool partyCreate = false; };
static uint32_t SmRowAddr(int scen, int id) { return (scen == 0 ? SM_ROWS0 : SM_ROWS1) + 8u * (uint32_t) id; }
// The Report screens: the report, its page and the page's line, as the game looks it up.
static bool SmReportNow(uint32_t obj, SmView* v)
{
    v->scen = v->pick = v->picks = 0;
    v->chapter = v->chapters = v->id = -1;
    uint32_t h = u32(v->blk + SM_PAK);
    v->text = PakTable(h, SM_REP_TEXT);
    v->stages = PakTable(h, SM_SUBS);
    if (!v->text || !v->stages) return false;
    uint32_t showing = u32(v->blk + SM_REP_SHOWING), page = u32(v->blk + SM_REP_PAGE), pages = u32(v->blk + SM_REP_PAGES);
    uint32_t count = u32(v->blk + SM_REP_LIST_COUNT);
    if (count < 1u || count > SM_REP_IDS_MAX || showing >= count || pages > SM_REP_PAGES_MAX || page >= pages) return false;
    int id = SmH(v->blk + SM_REP_IDS + 2u * showing);
    uint32_t rec = u32(obj + SM_REP_RECORD);
    if (id < 0 || id >= (int) SM_REP_IDS_MAX || !PdmHeap(rec)) return false;
    uint32_t n = u32(rec + SM_REP_COUNT), rows = u32(rec + SM_REP_ROWS);
    if (n > SM_REP_ROWS_MAX || !PdmHeap(rows)) return false;
    int line = -1;
    uint32_t seen = 0;
    for (uint32_t i = 0; i < n && line < 0; i++) {
        uint32_t r = rows + SM_REP_ROW * i;
        if (SmH(r + 2u) != id) continue;
        if (seen++ == page) line = SmH(r + 4u);
    }
    if (line < 0) return false;
    v->report = id; v->page = (int) page; v->pages = (int) pages; v->line = line;
    v->row = (int) u32(v->blk + SM_ROW);
    if (v->state == SM_REPORT_WATCH && v->row != 0 && v->row != 1) return false;
    return true;
}
// The aqua terms of a report's page, joined by "; " into out; how many.
static int SmReportTerms(uint32_t tbl, int line, char* out, size_t cap)
{
    out[0] = 0;
    if (!RamPtr(tbl) || line < 0) return 0;
    uint32_t n = g_host->read16(g_host->ctx, tbl);
    if ((uint32_t) line >= n) return 0;
    uint32_t off = g_host->read16(g_host->ctx, tbl + 2u + 2u * (uint32_t) line);
    if (off <= n) return 0;
    uint32_t a = tbl + 2u * off, units = g_host->read16(g_host->ctx, a) / 2u;
    if (units > 1024u) return 0;
    size_t len = 0;
    int terms = 0;
    bool marked = false, in = false;
    for (uint32_t k = 0; k < units; k++) {
        uint32_t ch = g_host->read16(g_host->ctx, a + 2u + 2u * k);
        if (ch == 0) break;
        if (ch == 0x1F) { k++; marked = true; continue; }
        if (ch == 0x10) {
            k += 2;
            if (marked && !in) {
                if (terms && !(PutUtf8(out, &len, cap, ';') && PutUtf8(out, &len, cap, ' '))) break;
                terms++; in = true;
            }
            marked = false;
            continue;
        }
        if (ch == 0x1B) { while (in && len && (out[len - 1] == ' ' || out[len - 1] == '.')) len--; in = false; continue; }   // "great meaning." reads with one stop
        if (!in) continue;
        if (ch == '\n' || ch == 0x3000) ch = ' ';
        else if (ch < 0x20) continue;
        if (ch == ' ' && (len == 0 || out[len - 1] == ' ')) continue;
        if (!PutUtf8(out, &len, cap, ch)) break;
    }
    while (len && out[len - 1] == ' ') len--;
    out[len] = 0;
    return in ? 0 : terms;   // a term left open is not one the page draws
}
// The open Story Mode screen; false when none (or it fails a check).
static bool SmNow(SmView* v)
{
    uint32_t hold = u32(SM_HOLDER);
    if (!PdmHeap(hold)) return false;
    uint32_t obj = u32(hold + SM_OBJ);
    if (!PdmHeap(obj) || u32(obj + 8u) != obj + SM_BLOCK) return false;
    v->blk = obj + SM_BLOCK;
    v->state = u32(v->blk + SM_STATE);
    uint32_t s = v->state;
    if (s == SM_REPORT || s == SM_REPORT_TERM || s == SM_REPORT_WATCH) return SmReportNow(obj, v);
    if (s != SM_SCENARIO && s != SM_PROGRESS && s != SM_CONTINUE && s != SM_CHAPTERS && s != SM_PLAY && s != SM_ABANDON && s != SM_DEPART && s != SM_PLAYER && s != SM_PLAYER_000 && s != SM_PLAY_ALT) return false;
    uint32_t h = u32(v->blk + SM_PAK);
    v->text = PakTable(h, SM_TEXT);
    v->stages = PakTable(h, SM_STAGES);
    if (!v->text) return false;
    // The game's chapter table, by its first rows (a build check).
    if (SmH(SM_ROWS0) != 4 || SmH(SM_ROWS0 + 2u) != 25 || SmH(SM_ROWS1) != 13 || SmH(SM_ROWS1 + 2u) != 34) return false;
    uint32_t picks = u32(v->blk + SM_PICKS), pick = u32(v->blk + SM_PICK);
    if (picks < 1u || picks > 4u || pick >= picks) return false;
    uint32_t scen = u32(v->blk + SM_SCENS + 4u * pick);
    if (scen > 3u) return false;
    v->scen = (int) scen; v->pick = (int) pick; v->picks = (int) picks;
    v->row = (int) u32(v->blk + SM_ROW);
    v->chapter = v->chapters = v->id = -1;
    if (scen <= 1u) {
        uint32_t list = v->blk + SM_LIST + SM_LIST_SIZE * scen;
        uint32_t n = u32(list + SM_LIST_COUNT), c = u32(v->blk + SM_CAROUSEL + 4u * scen);
        uint32_t ids = scen == 0 ? 9u : 12u;
        if (n >= 1u && n <= ids && c < n) {
            uint32_t id = u32(list + 4u * c);
            if (id < ids) { v->chapter = (int) c; v->chapters = (int) n; v->id = (int) id; }
        }
    }
    if ((s == SM_CHAPTERS || s == SM_PLAY || s == SM_PLAY_ALT || s == SM_PLAYER) && v->id < 0) return false;
    if (s != SM_SCENARIO && s != SM_CHAPTERS && s != SM_PLAYER && s != SM_PLAYER_000 && v->row != 0 && v->row != 1) return false;
    if (s == SM_PLAYER || s == SM_PLAYER_000) {
        uint32_t cur = u32(v->blk + SM_PARTY_CURSOR), mode = u32(v->blk + SM_PARTY_MODE);
        if (cur >= SM_PARTY_ITEMS || mode != u32(v->blk + SM_PARTY_MODE2)) return false;
        uint32_t phase = u32(v->blk + SM_PARTY_PHASE);
        bool create = s == SM_PLAYER && (phase == SM_PARTY_PHASE_LIST || phase == SM_PARTY_PHASE_GRID || phase == SM_PARTY_PHASE_GRID0);
        if (create) {
            // 013 Epilogue party creation: the slot list (phase 2) holds mode 5 and cursor
            // 0..5; the character grid (phase 3/4) holds mode 4 and the slot being filled.
            if (phase == SM_PARTY_PHASE_LIST) {
                if (mode != SM_PARTY_NORMAL && mode != SM_PARTY_PICK) return false;
            } else {
                if ((mode != SM_PARTY_NORMAL && mode != SM_PARTY_PICK) || cur >= SM_PARTY_SLOTS) return false;
                uint32_t row = u32(v->blk + SM_GRID_ROW), col = u32(v->blk + SM_GRID_COL);
                if (row >= SM_GRID_ROWS || col < 2u || col >= 2u + SM_GRID_COLS) return false;
                v->grow = (int) row; v->gcol = (int) (col - 2u);
            }
            for (uint32_t i = 0; i < SM_PARTY_SLOTS; i++) {
                uint32_t id = u32(v->blk + SM_PARTY_LIST + 8u * i);
                if (id > 32u || !QbChar(0)) return false;   // 0 = an empty slot
                v->pids[i] = id;
            }
            v->partyCreate = true; v->phase = (int) phase;
            v->pcur = (int) cur; v->pmode = (int) mode; v->psrc = -1;
        } else {
            if (mode != SM_PARTY_NORMAL && mode != SM_PARTY_PICK) return false;
            uint32_t src = u32(v->blk + SM_PARTY_SRC);
            if (mode == SM_PARTY_PICK && (src >= SM_PARTY_SLOTS || cur >= SM_PARTY_SLOTS)) return false;
            for (uint32_t i = 0; i < SM_PARTY_SLOTS; i++) {
                uint32_t id = u32(v->blk + SM_PARTY_LIST + 8u * i);
                if (id < 1u || id > 32u || !QbChar(0)) return false;
                v->pids[i] = id;
            }
            v->pcur = (int) cur; v->pmode = (int) mode; v->psrc = (int) src;
        }
    }
    return true;
}
// The story in progress: its title and stage, as the box's panel shows them.
static bool SmProgress(const SmView& v, char* out, size_t cap)
{
    if (v.scen > 1 || !v.stages) return false;
    uint32_t rec = u32(v.blk - SM_BLOCK + SM_SAVE);
    if (!PdmHeap(rec)) return false;
    rec += 20u * (uint32_t) v.scen;
    int ch = SmH(rec + 0x2Cu) - 1;
    if (ch < 0) ch = 0;
    int id = ch;
    if (v.scen == 1) {
        id = -1;
        for (int k = 0; k < 12; k++) if (SmH(SM_ORDER1 + 2u * (uint32_t) k) == ch) id = k;
    }
    if (id < 0 || id >= (v.scen == 0 ? 9 : 12)) return false;
    char title[128], stage[96];
    if (!SmLine(v.text, SmH(SmRowAddr(v.scen, id)), v.blk, 10, title, sizeof title)) return false;
    if (!SmLine(v.stages, (int) g_host->read16(g_host->ctx, rec + 0x2Au), v.blk, 13, stage, sizeof stage)) return false;
    snprintf(out, cap, "%s, %s.", title, stage);
    return true;
}
// The chapter under the carousel: "Title, 1 of 2. Lead, Lv N. Synopsis".
static bool SmChapter(const SmView& v, bool strict, const char* lead, char* out, size_t cap)
{
    char title[128], more[192], head[256];
    uint32_t r = SmRowAddr(v.scen, v.id);
    if (!SmLine(v.text, SmH(r), v.blk, 10, title, sizeof title)) return false;
    if (!SmLine(v.text, SmH(r + 2u), v.blk, 11, more, sizeof more)) { if (strict) return false; more[0] = 0; }
    SmStars(more, sizeof more);
    if (v.chapters > 1) snprintf(head, sizeof head, "%s, %d of %d.", title, v.chapter + 1, v.chapters);
    else snprintf(head, sizeof head, "%s.", title);
    if (lead && lead[0]) snprintf(out, cap, "%s %s%s%s", head, lead, more[0] ? " " : "", more);
    else snprintf(out, cap, "%s%s%s", head, more[0] ? " " : "", more);
    return true;
}
// The chapter card's lead header (addendum 148). The game keeps a lead character id per
// chapter in the Story Mode block at +0x92C, 0x14 bytes a record: scenario 0's nine from
// record 0, the other scenarios' from record 9 (0x08A8EE9C). The character's level is in
// its record table at *(0x089D712C) + 0xF58, 0x778 bytes a record: byte +0 the character
// id, the current level at +0x773's page * 0xC6 + 0xD5 (0 falls back to the default level
// at +1) (0x08A8D0D8, 0x088CBAD0). The names are the game's own, verified on the disc's
// chapter cards; a character id whose name was not seen there is left unnamed rather than
// guessed, and the lead sentence is omitted. Measured on the disc 2026-12-26.
static const uint32_t SM_LEAD = 0x92Cu, SM_LEAD_STRIDE = 0x14u, SM_LEAD_SCEN1 = 9u, SM_LEAD_MAX = 20u;
static const uint32_t CHR_BASE_PTR = 0x089D712Cu, CHR_BASE_OFF = 0xF58u, CHR_REC = 0x778u, CHR_PAGE = 0x773u;
static const uint32_t CHR_CUR = 0xD5u, CHR_CUR_STEP = 0xC6u, CHR_COUNT = 32u;
struct SmLead { char name[96]; int id, level; };
static bool PartyMemberName(uint32_t pak, uint32_t id, char* out, size_t cap);
// A character's current level from the save's record table, 0 when it cannot be read.
static int CharLevel(int id)
{
    if (id < 1 || id > (int) CHR_COUNT) return 0;
    uint32_t p = u32(CHR_BASE_PTR);
    if (!RamPtr(p)) return 0;
    uint32_t base = p + CHR_BASE_OFF;
    if (!RamPtr(base) || base + CHR_REC * CHR_COUNT > 0x0A000000u) return 0;
    uint32_t rec = 0;
    for (uint32_t i = 0; i < CHR_COUNT; i++) {
        uint32_t r = base + CHR_REC * i;
        if ((int) g_host->read8(g_host->ctx, r) == id) { rec = r; break; }
    }
    if (!rec) return 0;
    uint32_t page = g_host->read8(g_host->ctx, rec + CHR_PAGE);
    int lvl = 0;
    if (page <= 8u) lvl = (int) g_host->read8(g_host->ctx, rec + page * CHR_CUR_STEP + CHR_CUR);
    if (lvl < 1) lvl = (int) g_host->read8(g_host->ctx, rec + 1u);
    return lvl >= 1 && lvl <= 100 ? lvl : 0;
}
static bool SmLeadOf(const SmView& v, SmLead* out)
{
    out->name[0] = 0; out->id = 0; out->level = 0;
    if (v.scen != 0 && v.scen != 1) return false;
    uint32_t idx = (v.scen == 0 ? 0u : SM_LEAD_SCEN1) + (uint32_t) v.id;
    if (idx > SM_LEAD_MAX || v.blk + SM_LEAD + SM_LEAD_STRIDE * (idx + 1u) > 0x0A000000u) return false;
    int id = (int) g_host->read8(g_host->ctx, v.blk + SM_LEAD + SM_LEAD_STRIDE * idx);
    if (id < 1 || id > (int) CHR_COUNT) return false;
    int lvl = CharLevel(id);
    if (lvl < 1) return false;
    out->id = id; out->level = lvl;
    // The name comes from the game's own character table (0x08A864D0 -> the story pak's table
    // 10), the same table Player Select uses: it holds every one of the 32 playable and story
    // fighters, so Scenario 013's leads (Warrior of Light, Cloud Strife, ...) are named too
    // (addendum 152; prologue card read live). A character the table cannot name stays unnamed.
    PartyMemberName(u32(v.blk + SM_PAK), (uint32_t) id, out->name, sizeof out->name);
    return true;
}
static bool SmLeadLine(const SmView& v, char* out, size_t cap)
{
    out[0] = 0;
    SmLead l;
    if (!SmLeadOf(v, &l) || !l.name[0]) return false;
    snprintf(out, cap, "%s, Lv %d.", l.name, l.level);
    return true;
}
// Player Select's character names: the story pak's table 10 lists the original cast from line
// 7 (number d 1 to 22), Chaos at 65, the 012 cast from line 57 (d 24 to 29), then Gilgamesh (d
// 30) at 64, Prishe (d 31) at 63 and Feral Chaos (d 32) at 121. d is the select table's +6.
static int PartyNameLine(int d)
{
    if (d >= 1 && d <= 22) return 6 + d;
    if (d == 23) return 65;
    if (d >= 24 && d <= 29) return 33 + d;
    if (d == 30) return 64;
    if (d == 31) return 63;
    if (d == 32) return 121;
    return -1;
}
static bool PartyMemberName(uint32_t pak, uint32_t id, char* out, size_t cap)
{
    out[0] = 0;
    for (uint32_t i = 0; i < QB_CHAR_MAX; i++) {
        uint32_t e = QbChar(i);
        if (!e || (uint32_t) SmH(e + 8u) != id) continue;
        int line = PartyNameLine((int) SmH(e + 6u));
        if (line < 0) return false;
        size_t shown;
        return MsgLine(PakTable(pak, (uint32_t) SM_PARTY_TEXT), line, out, cap, &shown) && out[0];
    }
    return false;
}
static bool PartyOrderLine(const SmView& v, char* out, size_t cap)
{
    size_t n = 0;
    out[0] = 0;
    for (uint32_t i = 0; i < SM_PARTY_SLOTS; i++) {
        char name[96], part[192];
        if (!PartyMemberName(u32(v.blk + SM_PAK), v.pids[i], name, sizeof name)) return false;
        int lv = CharLevel((int) v.pids[i]);
        if (lv) snprintf(part, sizeof part, "%s%s %s, Lv %d.", i ? " " : "", kOrdinals[i], name, lv);
        else snprintf(part, sizeof part, "%s%s %s.", i ? " " : "", kOrdinals[i], name);
        size_t pl = strlen(part);
        if (n + pl + 1 > cap) return false;
        memcpy(out + n, part, pl + 1);
        n += pl;
    }
    return true;
}
// The Scenario 013 Epilogue party-creation grid: tile names (the ten heroes by their ids,
// then the two utility tiles in the game's own banner words).
static bool PartyTileName(uint32_t pak, int row, int col, char* out, size_t cap, int* lvlOut)
{
    out[0] = 0; if (lvlOut) *lvlOut = 0;
    if (row < 0 || row >= (int) SM_GRID_ROWS || col < 0 || col >= (int) SM_GRID_COLS) return false;
    int idx = row * (int) SM_GRID_COLS + col;
    if (idx < 10) {
        int id = 2 * idx + 1;
        if (!PartyMemberName(pak, (uint32_t) id, out, cap)) return false;
        if (lvlOut) *lvlOut = CharLevel(id);
        return true;
    }
    if (idx == 10) { snprintf(out, cap, "One slot random"); return true; }
    if (idx == 11) { snprintf(out, cap, "Reset highlighted slot"); return true; }
    return false;
}
static bool PartyCreateOrderLine(const SmView& v, char* out, size_t cap)
{
    size_t n = 0;
    out[0] = 0;
    for (uint32_t i = 0; i < SM_PARTY_SLOTS; i++) {
        char part[192];
        if (!v.pids[i]) snprintf(part, sizeof part, "%s%s empty.", i ? " " : "", kOrdinals[i]);
        else {
            char name[96];
            if (!PartyMemberName(u32(v.blk + SM_PAK), v.pids[i], name, sizeof name)) return false;
            int lv = CharLevel((int) v.pids[i]);
            if (lv) snprintf(part, sizeof part, "%s%s %s, Lv %d.", i ? " " : "", kOrdinals[i], name, lv);
            else snprintf(part, sizeof part, "%s%s %s.", i ? " " : "", kOrdinals[i], name);
        }
        size_t pl = strlen(part);
        if (n + pl + 1 > cap) return false;
        memcpy(out + n, part, pl + 1);
        n += pl;
    }
    return true;
}
static bool PartyHelpLine(const SmView& v, int line, char* out, size_t cap)
{
    size_t shown;
    if (!MsgLine(PakTable(u32(v.blk + SM_PAK), (uint32_t) SM_PARTY_TEXT), line, out, cap, &shown) || !out[0]) return false;
    // The game's bullet asterisk is not read aloud; drop it and any space it leaves.
    char* w = out;
    for (char* r = out; *r; r++) {
        if (*r == '*') continue;
        if (*r == ' ' && w != out && w[-1] == ' ') continue;
        *w++ = *r;
    }
    *w = 0;
    return out[0] != 0;
}
// The screen's line: whole (its question, then the row) or the row alone. A panel is drawn a
// few frames after its screen: strict waits for all of it (false until then).
static bool SmSay(const SmView& v, bool whole, bool strict, oga::Priority pri)
{
    char line[1400], a[256], b[256];
    const char* yn = v.row == 0 ? "Yes" : "No";
    switch (v.state) {
    case SM_SCENARIO:
        if (!SmLine(v.text, v.scen, v.blk, 0, a, sizeof a)) return false;
        if (v.picks > 1) snprintf(line, sizeof line, "%s, %d of %d", a, v.pick + 1, v.picks);
        else snprintf(line, sizeof line, "%s", a);
        break;
    case SM_PROGRESS:
        if (!SmLine(v.text, v.row == 0 ? SM_LINE_CONTINUE : SM_LINE_RETURN, v.blk, v.row == 0 ? 6 : 8, b, sizeof b)) return false;
        if (!whole) { snprintf(line, sizeof line, "%s", b); break; }
        if (!SmLine(v.text, SM_LINE_HEAD, v.blk, 1, a, sizeof a)) return false;
        snprintf(line, sizeof line, "%s %s", a, b);
        break;
    case SM_CHAPTERS: {
        char lead[96], card[1200];
        SmLeadLine(v, lead, sizeof lead);
        if (!SmChapter(v, strict, lead, card, sizeof card)) return false;
        if ((u32(v.blk + SM_FLAGS) & SM_BANNER_BITS) == SM_BANNER_BITS)
            snprintf(line, sizeof line, "%s %s", kSmTaleBanner, card);
        else snprintf(line, sizeof line, "%s", card);
        break; }
    case SM_PLAYER_000:
        // Scenario 000's Player Select draws no help line, so none is spoken; the rest is the
        // 012 party-order screen's reader.
    case SM_PLAYER: {
        if (v.partyCreate) {
            char order[512], help[256];
            if (!PartyCreateOrderLine(v, order, sizeof order)) return false;
            if (!whole) {
                if (v.phase != (int) SM_PARTY_PHASE_LIST) {
                    char tile[96]; int lv = 0;
                    if (!PartyTileName(u32(v.blk + SM_PAK), v.grow, v.gcol, tile, sizeof tile, &lv)) return false;
                    if (lv) snprintf(line, sizeof line, "Choosing %s: %s, Lv %d", kOrdinals[v.pcur], tile, lv);
                    else snprintf(line, sizeof line, "Choosing %s: %s", kOrdinals[v.pcur], tile);
                    break;
                }
                if (v.pcur >= (int) SM_PARTY_SLOTS) { snprintf(line, sizeof line, "OK"); break; }
                if (!v.pids[v.pcur]) { snprintf(line, sizeof line, "%s empty", kOrdinals[v.pcur]); break; }
                char name[96];
                if (!PartyMemberName(u32(v.blk + SM_PAK), v.pids[v.pcur], name, sizeof name)) return false;
                int lv = CharLevel((int) v.pids[v.pcur]);
                if (lv) snprintf(line, sizeof line, "%s %s, Lv %d", kOrdinals[v.pcur], name, lv);
                else snprintf(line, sizeof line, "%s %s", kOrdinals[v.pcur], name);
                break;
            }
            if (!PartyHelpLine(v, SM_PARTY_CREATE_HELP, help, sizeof help)) return false;
            char on[192] = "";
            if (v.phase != (int) SM_PARTY_PHASE_LIST) {
                char tile[96]; int lv = 0;
                if (!PartyTileName(u32(v.blk + SM_PAK), v.grow, v.gcol, tile, sizeof tile, &lv)) return false;
                if (lv) snprintf(on, sizeof on, " Choosing %s: %s, Lv %d.", kOrdinals[v.pcur], tile, lv);
                else snprintf(on, sizeof on, " Choosing %s: %s.", kOrdinals[v.pcur], tile);
                snprintf(line, sizeof line, "Player Select. %s %s OK.%s", help, order, on);
                break;
            }
            if (v.pcur < (int) SM_PARTY_SLOTS) {
                if (!v.pids[v.pcur]) snprintf(on, sizeof on, " On %s empty.", kOrdinals[v.pcur]);
                else {
                    char name[96];
                    if (!PartyMemberName(u32(v.blk + SM_PAK), v.pids[v.pcur], name, sizeof name)) return false;
                    int lv = CharLevel((int) v.pids[v.pcur]);
                    if (lv) snprintf(on, sizeof on, " On %s %s, Lv %d.", kOrdinals[v.pcur], name, lv);
                    else snprintf(on, sizeof on, " On %s %s.", kOrdinals[v.pcur], name);
                }
            }
            snprintf(line, sizeof line, "Player Select. %s %s OK.%s", help, order, on);
            break;
        }
        char order[512], help[256];
        if (!PartyOrderLine(v, order, sizeof order)) return false;
        if (!whole) {
            if (v.pcur >= (int) SM_PARTY_SLOTS) { snprintf(line, sizeof line, "OK"); break; }
            char name[96];
            if (!PartyMemberName(u32(v.blk + SM_PAK), v.pids[v.pcur], name, sizeof name)) return false;
            int lv = CharLevel((int) v.pids[v.pcur]);
            if (lv) snprintf(line, sizeof line, "%s %s, Lv %d", kOrdinals[v.pcur], name, lv);
            else snprintf(line, sizeof line, "%s %s", kOrdinals[v.pcur], name);
            break;
        }
        help[0] = 0;
        if (v.state == SM_PLAYER && !PartyHelpLine(v, SM_PARTY_HELP, help, sizeof help)) return false;
        char on[192] = "";
        if (v.pmode == (int) SM_PARTY_PICK) {
            char name[96];
            if (!PartyMemberName(u32(v.blk + SM_PAK), v.pids[v.psrc], name, sizeof name)) return false;
            snprintf(on, sizeof on, " Holding %s %s; Cross a slot to swap, Circle to cancel.", kOrdinals[v.psrc], name);
            if (help[0]) snprintf(line, sizeof line, "Player Select. %s %s%s", help, order, on);
            else snprintf(line, sizeof line, "Player Select. %s%s", order, on);
        } else {
            if (v.pcur < (int) SM_PARTY_SLOTS) {
                char name[96];
                if (!PartyMemberName(u32(v.blk + SM_PAK), v.pids[v.pcur], name, sizeof name)) return false;
                int lv = CharLevel((int) v.pids[v.pcur]);
                if (lv) snprintf(on, sizeof on, " On %s %s, Lv %d.", kOrdinals[v.pcur], name, lv);
                else snprintf(on, sizeof on, " On %s %s.", kOrdinals[v.pcur], name);
            }
            if (help[0]) snprintf(line, sizeof line, "Player Select. %s %s OK.%s", help, order, on);
            else snprintf(line, sizeof line, "Player Select. %s OK.%s", order, on);
        }
        break; }
    case SM_CONTINUE: case SM_ABANDON: case SM_DEPART: case SM_PLAY: case SM_PLAY_ALT: {
        if (!whole) { snprintf(line, sizeof line, "%s", yn); break; }
        if (v.state == SM_PLAY || v.state == SM_PLAY_ALT) {
            uint32_t r = SmRowAddr(v.scen, v.id);
            bool second = (u32(v.blk + SM_FLAGS) & 0x20u) != 0;
            if (v.scen != 0) second = !second;
            if (!SmLine(v.text, SmH(r), v.blk, 10, b, sizeof b)) return false;
            if (!SmLine(v.text, SmH(r + (second ? 6u : 4u)), v.blk, 4, a, sizeof a)) return false;
            char lead[96];
            SmLeadLine(v, lead, sizeof lead);
            if (lead[0]) snprintf(line, sizeof line, "%s. %s %s %s", b, lead, a, yn);
            else snprintf(line, sizeof line, "%s. %s %s", b, a, yn);
            break;
        }
        int q = v.state == SM_CONTINUE ? SM_LINE_ASK_CONTINUE : v.state == SM_ABANDON ? SM_LINE_ABANDON : SM_LINE_DEPART;
        int slot = v.state == SM_CONTINUE ? 2 : v.state == SM_ABANDON ? 3 : 5;
        if (!SmLine(v.text, q, v.blk, slot, a, sizeof a)) return false;
        if (v.state != SM_DEPART && SmProgress(v, b, sizeof b)) snprintf(line, sizeof line, "%s %s %s", a, b, yn);
        else if (strict && v.state != SM_DEPART) return false;
        else snprintf(line, sizeof line, "%s %s", a, yn);
        break; }
    case SM_REPORT: case SM_REPORT_TERM: {
        char text[1024], terms[256];
        int count = SmReportTerms(v.text, v.line, terms, sizeof terms);
        if (v.state == SM_REPORT_TERM) {
            if (!count) return false;
            snprintf(line, sizeof line, "%s%s. Cross to open.", count > 1 ? "Aqua terms: " : "", terms);
            break;
        }
        g_msgColourItems = v.page == 0;   // the title page's lines each open on a colour
        bool ok = SmLine(v.text, v.line, v.blk, SM_REP_SLOT, text, sizeof text);
        g_msgColourItems = false;
        if (!ok) return false;
        int at = whole ? snprintf(line, sizeof line, "Report %d, page %d of %d. %s", v.report + 1, v.page + 1, v.pages, text)
                       : snprintf(line, sizeof line, "Page %d of %d. %s", v.page + 1, v.pages, text);
        if (count && at > 0 && (size_t) at < sizeof line)
            snprintf(line + at, sizeof line - (size_t) at, " Aqua term%s: %s.%s", count > 1 ? "s" : "", terms,
                     !whole ? "" : count > 1 ? " Square to highlight them." : " Square to highlight it.");
        break; }
    case SM_REPORT_WATCH: {
        if (!whole) { snprintf(line, sizeof line, "%s", yn); break; }
        char sub[128], about[256], ask[128];
        if (!SmLine(v.stages, SmH(v.blk + SM_WATCH_SUB), v.blk, SM_WATCH_SUB_SLOT, sub, sizeof sub)) return false;
        if (!SmLine(v.stages, SmH(v.blk + SM_WATCH_ABOUT), v.blk, SM_WATCH_ABOUT_SLOT, about, sizeof about)) return false;
        if (!SmLine(v.stages, SmH(v.blk + SM_WATCH_ASK), v.blk, SM_WATCH_ASK_SLOT, ask, sizeof ask)) return false;
        snprintf(line, sizeof line, "%s. %s %s %s", sub, about, ask, yn);
        break; }
    default: return false;
    }
    SayLine(line, pri);
    return true;
}
static const int SM_WAIT = 20;   // frames a new screen or chapter waits for its panel
static int g_smWait = 0;
static bool g_smBan = false;   // the chapter-card banner has been spoken on this visit
// Player Select (state 0x131) has its own change tracking: the cursor, the pick flag, the picked
// slot and the order can each change without the state changing.
static bool g_pmOn = false;
static int g_pmCur = -1, g_pmMode = -1, g_pmSrc = -1, g_pmPhase = -1, g_pmRow = -1, g_pmCol = -1;
static uint32_t g_pmIds = 0;
static uint32_t PartyIdsHash(const SmView& v) { uint32_t h = 0; for (uint32_t i = 0; i < SM_PARTY_SLOTS; i++) h = h * 33u + v.pids[i]; return h; }
static void PartyReset(void) { g_pmOn = false; g_pmCur = -1; g_pmMode = -1; g_pmSrc = -1; g_pmIds = 0; g_pmPhase = -1; g_pmRow = -1; g_pmCol = -1; }
static void PartyFrame(const SmView& v)
{
    uint32_t ids = PartyIdsHash(v);
    bool arrive = !g_pmOn;
    bool orderCh = g_pmOn && ids != g_pmIds;
    bool modeCh = g_pmOn && v.pmode != g_pmMode;
    bool curMove = g_pmOn && v.pcur != g_pmCur;
    bool srcCh = g_pmOn && v.pmode == (int) SM_PARTY_PICK && v.psrc != g_pmSrc;
    bool phaseCh = g_pmOn && v.phase != g_pmPhase;
    bool gridMove = g_pmOn && (v.grow != g_pmRow || v.gcol != g_pmCol);
    if (v.partyCreate) {
        // Scenario 013 Epilogue party creation: the slot list (phase 2) and the character
        // grid (phase 3/4) speak their own rows; assigning or clearing a member re-reads the
        // whole party.
        if (!arrive && !orderCh && !modeCh && !curMove && !phaseCh && !gridMove) return;
        if (arrive) SmSay(v, true, false, oga::Priority::Normal);
        else if (v.phase != (int) SM_PARTY_PHASE_LIST) SmSay(v, false, false, oga::Priority::Normal);
        else if (orderCh || modeCh) SmSay(v, true, false, oga::Priority::Normal);
        else SmSay(v, false, false, oga::Priority::Normal);
        g_pmOn = true; g_pmCur = v.pcur; g_pmMode = v.pmode; g_pmSrc = v.psrc; g_pmIds = ids;
        g_pmPhase = v.phase; g_pmRow = v.grow; g_pmCol = v.gcol;
        return;
    }
    if (!arrive && !orderCh && !modeCh && !curMove && !srcCh) return;
    char line[1400];
    if (arrive) {
        SmSay(v, true, false, oga::Priority::Normal);
    } else if (orderCh) {
        char order[512];
        if (PartyOrderLine(v, order, sizeof order)) { snprintf(line, sizeof line, "Swapped. %s", order); SayLine(line, oga::Priority::Normal); }
    } else if (modeCh && v.pmode == (int) SM_PARTY_PICK) {
        char name[96];
        if (PartyMemberName(u32(v.blk + SM_PAK), v.pids[v.psrc], name, sizeof name)) {
            snprintf(line, sizeof line, "%s %s picked up. Move to a slot and press Cross to swap, Circle to cancel.", kOrdinals[v.psrc], name);
            SayLine(line, oga::Priority::Normal);
        }
    } else if (curMove || modeCh || srcCh) {
        if (v.pmode == (int) SM_PARTY_PICK && v.pcur < (int) SM_PARTY_SLOTS) {
            char name[96];
            if (PartyMemberName(u32(v.blk + SM_PAK), v.pids[v.pcur], name, sizeof name)) {
                int lv = CharLevel((int) v.pids[v.pcur]);
                if (lv) snprintf(line, sizeof line, "%s %s, Lv %d. Cross to swap.", kOrdinals[v.pcur], name, lv);
                else snprintf(line, sizeof line, "%s %s. Cross to swap.", kOrdinals[v.pcur], name);
                SayLine(line, oga::Priority::Normal);
            }
        } else {
            SmSay(v, false, false, oga::Priority::Normal);
        }
    }
    g_pmOn = true; g_pmCur = v.pcur; g_pmMode = v.pmode; g_pmSrc = v.psrc; g_pmIds = ids;
}
static void StoryFrame(void)
{
    SmView v;
    if (!SmNow(&v)) { g_smKey = 0xFFFFFFFFu; g_smRow = -1; g_smChapter = -1; g_smWait = 0; g_smBan = false; PartyReset(); return; }
    if (v.state == SM_PLAYER || v.state == SM_PLAYER_000) { PartyFrame(v); return; }
    PartyReset();
    bool report = v.state == SM_REPORT || v.state == SM_REPORT_TERM || v.state == SM_REPORT_WATCH;
    uint32_t key = report ? v.state | ((uint32_t) v.report << 16) : v.state | ((uint32_t) v.scen << 16) | ((uint32_t) v.pick << 20);
    // A report's page turns within the report; its box's cursor moves.
    int at = v.state == SM_REPORT || v.state == SM_REPORT_TERM ? v.page : v.row;
    bool arrive = key != g_smKey;
    bool moved = !arrive && (v.state == SM_CHAPTERS ? v.chapter != g_smChapter : v.state != SM_SCENARIO && at != g_smRow);
    // The notice banner can come up after the card has arrived (it is the game's own transient
    // flag): speak the card again with the banner when it first appears, once per visit.
    bool banUp = v.state == SM_CHAPTERS && (u32(v.blk + SM_FLAGS) & SM_BANNER_BITS) == SM_BANNER_BITS;
    bool banNew = banUp && !g_smBan;
    g_smBan = banUp;
    if (!arrive && !moved && !banNew) { g_smWait = 0; return; }
    if (!arrive && !moved) { arrive = true; }   // force the whole card line with the banner
    // Back on a report's page from its term or box: the page again, without the report's number.
    bool back = v.state == SM_REPORT && arrive && ((g_smKey & 0xFFFFu) == SM_REPORT_TERM || (g_smKey & 0xFFFFu) == SM_REPORT_WATCH) && (g_smKey >> 16) == (uint32_t) v.report;
    bool whole = (arrive && !back) || v.state == SM_CHAPTERS || v.state == SM_REPORT_TERM;
    bool strict = g_smWait < SM_WAIT;
    g_smWait++;
    if (SmSay(v, whole, strict, oga::Priority::Normal)) {
        g_smKey = key; g_smRow = at; g_smChapter = v.chapter; g_smWait = 0;
    }
}
static bool SayStory(oga::Priority pri)
{
    SmView v;
    return SmNow(&v) && SmSay(v, true, false, pri);
}
static void StoryReset(void) { g_smKey = 0xFFFFFFFFu; g_smRow = -1; g_smChapter = -1; g_smWait = 0; g_smBan = false; }

// ---- Customization menu (addendum 75) ----
// Triangle on the field opens Customization: Abilities, Equipment, Accessories, Summons,
// Assist, Adjust Level, Shop, with the highlighted row's help line along the bottom. Its menu
// object lives in the menu's own overlay, *(0x08B01CF8) (on the field that word is code), and
// keeps its working block at +0x140, which is the menu arena *(0x08B84B28) plus 0x80 (that
// word is 0 on the field). In the block: +0xB3C the menu's state (5 on the top list, 9 in
// Abilities and Equipment, 0 while it closes), +0xB84 the top list's cursor (+4 the row, +0x20/+0x24 its bounds 0 and 6), one
// byte a row from +0xBB0 that is 0 for a greyed row, +0x89C and +0x8A0 handles of the two
// "mess pak" message files it reads (the help file and the labels file), and +0x2E04 the help
// line it shows (0xFFFF none; 0x08AF7134 sets it). Labels are the labels file's table 3, line
// = row; help lines are the help file's table 1. The first visit opens an introduction page
// first (the help file's table 2, title line 1, text line 14; Circle closes it), until event
// flag 0x646 is set in the flag words at *(0x089D726C).
static const uint32_t CUST_MENU = 0x08B01CF8u, CUST_ARENA = 0x08B84B28u, CUST_BLOCK = 0x140u;
static const uint32_t CUST_STATE = 0xB3Cu, CUST_CURSOR = 0xB84u, CUST_ON = 0xBB0u;
static const uint32_t CUST_HELP_FILE = 0x89Cu, CUST_LABEL_FILE = 0x8A0u, CUST_HELP = 0x2E04u;
static const uint32_t CUST_TOP = 5u, CUST_PART = 9u, CUST_ROWS = 7u, CUST_LEVEL = 7u;
static const uint32_t EVENT_FLAGS = 0x089D726Cu, FLAG_CUST_INTRO = 0x646u;
static const char* const kGroupCust = "custom";
static int g_custSaid = -1, g_custRow = -1, g_custHelp = -1, g_custWait = 0;
static const int CUST_HELP_WAIT = 6;
// A table of a loaded "mess pak" file, through its handle (a word holding the file's address).
static uint32_t PakTable(uint32_t handle, uint32_t t)
{
    if (!PdmHeap(handle)) return 0;
    uint32_t p = u32(handle);
    if (!PdmHeap(p) || u32(p) != 0x7373656Du || u32(p + 4u) != 0x6B617020u) return 0;   // "mess pak"
    uint32_t n = g_host->read16(g_host->ctx, p + 0x0Au);
    if (t >= n || n > 16u) return 0;
    uint32_t tbl = p + u32(p + 0x10u + 8u * t);
    return RamPtr(tbl) ? tbl : 0;
}
// An event flag: 1 set, 0 clear, -1 when the flag words are out of reach.
static int EventFlag(uint32_t f)
{
    uint32_t base = u32(EVENT_FLAGS);
    if (!PdmHeap(base)) return -1;
    return (int) ((u32(base + 4u * (f >> 5)) >> (f & 31u)) & 1u);
}

// ---- Options (start menu > Options; addendum 107) ----
// The Options list (Battle Style, Battle Information, ... Battle Tutorials) keeps its widget at
// a fixed heap address, O = 0x096B216C (the same on two sessions' saves): +0 the tag 8, +4 the
// cursor, +0xC the last row (25), +0x18 the rows drawn (5), +0x2C a pointer back to O, +0x4C
// its text table (174 lines, not a mess pak) and +0x50 a holder whose +4 is that table again.
// The settings being edited are bytes at O + 0x208, one per setting id, after a word
// that reads 0x089E0AC0. The row records come from the overlay: 0x089D76D8 points at a header
// (+2 the row count, 27; +4 the extra entries, 56) with the rows from 0x089D76DC to 0x089D76E0,
// 28 bytes each: +0 the row, +1 the setting id, +3 0xFF for a plain row (else an extra kind),
// +5 nonzero when the US disc lists it (Battle Voices is 0 and not drawn), +8 the label line,
// +0xA eight value lines (0xFFFF unused) and +0x1A the help line. The extra entries follow the
// rows, 8 bytes each: +0 a line, +2 an event flag (0xFFFF: always), +4 the kind. Kind 0 is the
// Battle Tutorials list in number order, kinds 1 to 4 the values of Battle Style, Skip All
// Cutscenes, Save Battle Replays and Data Install. A row of a kind offers the entries of that
// kind whose flag is set, and its byte picks among those: Battle Tutorials read 0 and 1 for
// "1:" and "2:", and with tutorial 5's flag written, 2 for "5: Quickmove". Data Install's two
// entries wait on flag 6; with it clear the row is drawn grey with no value, and with it
// written the row took Right and read Off. Start puts up "Return all settings to their
// defaults?" (text line 6) over the list: then O + 0x484 reads 0x12 (0x10 without it), O + 0xB0
// holds the box's node (0 without it) and the box's own widget sits at O - 0x2C: the tag 9, +4 its
// cursor (0 YES, 1 NO, which it opens on) and +0xC its last (1). That widget is left as it was
// when the box goes. Measured on the disc 2026-12-10.
static const uint32_t OPT_OBJ = 0x096B216Cu, OPT_ROWS_PTR = 0x089D76D8u;
static const uint32_t OPT_TAG = 8u, OPT_SHOWN = 5u, OPT_VALS = 0x208u, OPT_VALS_TAG = 0x089E0AC0u;
static const uint32_t OPT_ROW_SIZE = 28u, OPT_EXTRA_SIZE = 8u, OPT_MAX_ROWS = 40u, OPT_MAX_EXTRA = 96u;
static const uint32_t OPT_MAX_ID = 0x20u;
static const uint32_t OPT_STATE = 0x484u, OPT_STATE_BOX = 0x12u, OPT_BOX_NODE = 0xB0u, OPT_BOX = 0x2Cu, OPT_BOX_TAG = 9u;
static const int OPT_DEFAULTS_LINE = 6;
// Cross on Battle Tutorials shows that tutorial's picture pages over the list (addendum 108):
// O + 0x484 reads 0x50 while they are up, O + 0x490 is the page showing and O + 0x494 how many.
// The pictures are those of the tutorial record (the table the fight's tutorial pages use)
// whose flag is the list entry's flag, leaving out the records of kind 5 (the fight's lesson
// sets, which share tutorial 1's flag).
static const uint32_t OPT_STATE_PAGE = 0x50u, OPT_PAGE = 0x490u, OPT_PAGES = 0x494u, TUT_REC_LESSONS = 5u;
struct OptView { uint32_t tbl, rec; int row, rows, label, value, help, box, page, pages, pic; bool none; };
static int OptExtraLine(uint32_t first, uint32_t n, int kind, int pick, bool* none, uint32_t* flag)
{
    int seen = 0;
    *none = true;
    *flag = 0xFFFFu;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t e = first + OPT_EXTRA_SIZE * i;
        if (g_host->read8(g_host->ctx, e + 4u) != (uint32_t) kind) continue;
        uint32_t f = g_host->read16(g_host->ctx, e + 2u);
        if (f != 0xFFFFu && EventFlag(f) != 1) continue;
        *none = false;
        if (seen++ == pick) { *flag = f; return (int) g_host->read16(g_host->ctx, e); }
    }
    return -1;
}
// The picture on page `page` of the tutorial whose list entry has flag f, when the tutorial has
// `pages` pictures; 0 when the record can't be found, is not the only one or doesn't agree.
static int OptTutPicture(uint32_t f, int page, int pages)
{
    uint32_t tbl = u32(TUT_REC_TABLE), hdr = u32(TUT_REC_COUNT);
    if (f == 0xFFFFu || !PdmHeap(tbl) || !PdmHeap(hdr)) return 0;
    uint32_t n = u32(hdr + 8u);
    if (n == 0 || n > 256) return 0;
    int pic = 0, found = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t e = tbl + 16u * i;
        if (g_host->read16(g_host->ctx, e + 6u) != f || g_host->read16(g_host->ctx, e + 2u) == TUT_REC_LESSONS) continue;
        if (++found > 1) return 0;
        int k = 0;
        for (uint32_t sl = 0; sl < 3; sl++) {
            int p = (int16_t) g_host->read16(g_host->ctx, e + 8u + 2u * sl);
            if (p < 0) continue;
            if (p < 1 || p > TUT_PAGES) return 0;
            if (k++ == page) pic = p;
        }
        if (k != pages) return 0;
    }
    return pic;
}
// The Options row under the cursor: false when the list is not up (or fails its checks).
static bool OptRead(OptView* v)
{
    const uint32_t o = MenuA(OPT_OBJ);
    if (u32(o) != OPT_TAG || u32(o + 0x2Cu) != o || u32(o + 0x18u) != OPT_SHOWN) return false;
    uint32_t cur = u32(o + 4u), last = u32(o + 0xCu);
    if (last >= OPT_MAX_ROWS || cur > last) return false;
    uint32_t tbl = u32(o + 0x4Cu), hold = u32(o + 0x50u);
    if (!PdmHeap(tbl) || !PdmHeap(hold) || u32(hold + 4u) != tbl) return false;
    if (u32(o + OPT_VALS - 4u) != OPT_VALS_TAG) return false;
    uint32_t hdr = u32(OPT_ROWS_PTR), first = u32(OPT_ROWS_PTR + 4u), end = u32(OPT_ROWS_PTR + 8u);
    if (!PdmHeap(hdr) || first != hdr + 8u) return false;
    uint32_t n = g_host->read16(g_host->ctx, hdr + 2u), extras = g_host->read16(g_host->ctx, hdr + 4u);
    if (n > OPT_MAX_ROWS || extras > OPT_MAX_EXTRA || end != first + OPT_ROW_SIZE * n) return false;
    // The cursor counts the rows the disc lists; they have to number the widget's last row + 1.
    uint32_t rec = 0;
    int shown = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t r = first + OPT_ROW_SIZE * i;
        if (g_host->read8(g_host->ctx, r) != i || !g_host->read8(g_host->ctx, r + 5u)) continue;
        if ((uint32_t) shown == cur) rec = r;
        shown++;
    }
    if (!rec || (uint32_t) shown != last + 1u) return false;
    uint32_t id = g_host->read8(g_host->ctx, rec + 1u), kind = g_host->read8(g_host->ctx, rec + 3u);
    if (id >= OPT_MAX_ID) return false;
    int pick = (int) g_host->read8(g_host->ctx, o + OPT_VALS + id);
    v->tbl = tbl; v->rec = rec; v->row = (int) cur; v->rows = shown; v->none = false; v->box = -1;
    v->page = -1; v->pages = 0; v->pic = 0;
    uint32_t b = o - OPT_BOX;
    if (u32(o + OPT_STATE) == OPT_STATE_BOX && u32(o + OPT_BOX_NODE) && u32(b) == OPT_BOX_TAG && u32(b + 0xCu) == 1u && u32(b + 4u) <= 1u)
        v->box = (int) u32(b + 4u);
    v->label = (int) g_host->read16(g_host->ctx, rec + 8u);
    v->help = (int) g_host->read16(g_host->ctx, rec + 0x1Au);
    if (kind == 0xFFu) {
        uint32_t line = pick < 8 ? g_host->read16(g_host->ctx, rec + 0xAu + 2u * (uint32_t) pick) : 0xFFFFu;
        v->value = line == 0xFFFFu ? -1 : (int) line;
    } else {
        uint32_t flag;
        v->value = OptExtraLine(end, extras, (int) kind, pick, &v->none, &flag);
        int page = (int) u32(o + OPT_PAGE), pages = (int) u32(o + OPT_PAGES);
        if (kind == 0u && u32(o + OPT_STATE) == OPT_STATE_PAGE && !v->none && pages >= 1 && page >= 0 && page < pages) {
            v->pic = OptTutPicture(flag, page, pages);
            if (v->pic > 0) { v->page = page; v->pages = pages; }
        }
    }
    return true;
}
// "Battle Style: Action-style." (with ", 1 of 26" on Where Am I), then the help line. A grey
// row (nothing of its kind on offer) says "unavailable"; a value that can't be read is left out.
static bool OptLine(const OptView& v, bool where, bool help, char* out, size_t cap)
{
    char label[96], value[96], h[640], pos[32];
    size_t shown;
    if (!MsgLine(v.tbl, v.label, label, sizeof label, &shown) || !label[0]) return false;
    value[0] = 0;
    if (v.none) snprintf(value, sizeof value, "unavailable");
    else if (v.value >= 0 && !MsgLine(v.tbl, v.value, value, sizeof value, &shown)) value[0] = 0;
    pos[0] = 0;
    if (where) snprintf(pos, sizeof pos, ", %d of %d", v.row + 1, v.rows);
    h[0] = 0;
    g_msgColourItems = true;
    if (help && !MsgLine(v.tbl, v.help, h, sizeof h, &shown)) h[0] = 0;
    g_msgColourItems = false;
    size_t hl = strlen(h);
    const char* stop = hl && h[hl - 1] != '.' && h[hl - 1] != '!' && h[hl - 1] != '?' ? "." : "";
    snprintf(out, cap, "%s%s%s%s.%s%s%s", label, value[0] ? ": " : "", value, pos, h[0] ? " " : "", h, stop);
    return true;
}
// "Return all settings to their defaults? No." with the question, the choice alone after.
static bool OptBoxLine(const OptView& v, bool question, char* out, size_t cap)
{
    char q[160];
    size_t shown;
    const char* pick = v.box == 0 ? "Yes" : "No";
    if (!question) { snprintf(out, cap, "%s", pick); return true; }
    if (!MsgLine(v.tbl, OPT_DEFAULTS_LINE, q, sizeof q, &shown)) return false;
    snprintf(out, cap, "%s %s.", q, pick);
    return true;
}
// A tutorial page: its words, the page and what Cross and Circle do (as the page draws them).
static void OptPageLine(const OptView& v, char* out, size_t cap)
{
    bool last = v.page + 1 >= v.pages;
    const char* keys = last ? (v.page ? "Cross to close, Circle to go back." : "Cross to close.")
                            : (v.page ? "Cross for next, Circle to go back." : "Cross for next.");
    if (v.pages > 1) snprintf(out, cap, "%s Page %d of %d. %s", kTutPages[v.pic], v.page + 1, v.pages, keys);
    else snprintf(out, cap, "%s %s", kTutPages[v.pic], keys);
}
// Yes on the box puts the defaults in 12 frames after the box goes (measured on the disc), so the
// row waits OPT_BOX_WAIT frames before it is said.
static const int OPT_BOX_WAIT = 24;
static int g_optRow = -1, g_optValue = -2, g_optBox = -1, g_optWait = 0, g_optPage = -1, g_optPic = 0;
static bool g_optNone = false;
static void OptReset(void) { g_optRow = -1; g_optValue = -2; g_optBox = -1; g_optWait = 0; g_optNone = false; g_optPage = -1; g_optPic = 0; }
// True while the list is up. On arrival "Options. " and the row; a new row is said with its
// help line, a new value on the same row (Left and Right) alone. The defaults box is said with
// its question, its choice alone as it moves, and the row (without its help line, as it reads
// OPT_BOX_WAIT frames on) once it goes.
static bool OptFrame(void)
{
    OptView v;
    if (!OptRead(&v)) { OptReset(); return false; }
    char line[800], body[760];
    line[0] = 0;
    if (v.pic > 0) {
        if (v.page != g_optPage || v.pic != g_optPic) OptPageLine(v, line, sizeof line);
    } else if (g_optPage >= 0) {
        OptLine(v, false, false, line, sizeof line);   // back on the list from the pages
    } else if (v.box >= 0) {
        g_optWait = 0;
        if (g_optBox < 0) OptBoxLine(v, true, line, sizeof line);
        else if (v.box != g_optBox) OptBoxLine(v, false, line, sizeof line);
    } else if (g_optBox >= 0 || g_optWait > 0) {
        if (g_optBox >= 0) g_optWait = OPT_BOX_WAIT;
        if (--g_optWait > 0) { g_optBox = -1; return true; }
        OptLine(v, false, false, line, sizeof line);
    } else if (g_optRow < 0) {
        if (OptLine(v, false, true, body, sizeof body)) snprintf(line, sizeof line, "Options. %s", body);
    } else if (v.row != g_optRow) {
        OptLine(v, false, true, line, sizeof line);
    } else if (v.value != g_optValue || v.none != g_optNone) {
        size_t shown;
        if (v.none) snprintf(line, sizeof line, "unavailable");
        else if (v.value >= 0) MsgLine(v.tbl, v.value, line, sizeof line, &shown);
    }
    g_optRow = v.row; g_optValue = v.value; g_optNone = v.none; g_optBox = v.box; g_optPage = v.page; g_optPic = v.pic;
    if (line[0]) SayLine(line, oga::Priority::Normal);
    return true;
}
static bool SayOpt(oga::Priority pri)
{
    OptView v;
    char line[800], body[760];
    if (!OptRead(&v)) return false;
    if (v.pic > 0) {
        OptPageLine(v, line, sizeof line);
    } else if (v.box >= 0) {
        if (!OptBoxLine(v, true, line, sizeof line)) return false;
    } else {
        if (!OptLine(v, true, true, body, sizeof body)) return false;
        snprintf(line, sizeof line, "Options. %s", body);
    }
    SayLine(line, pri);
    return true;
}
// ---- The banners over Customization (addendum 120) ----
// Opening Customization after a chapter's events plays banners over the list before anything
// else ("New prizes creatable through Battlegen!", "Successfully accomplished 012 - Prologue!").
// While they play the block's word at +0xB40 is 4 (0 otherwise). Their queue is at block+0x2D34:
// 4 bytes an entry, a 16-bit kind and a 16-bit value (-1 none); +0x2D28 is the next entry and
// +0x2D24 how many are left. The routine that starts a banner (0x08AFBEB4) draws it into the
// text object at block+0x988 and moves on, so the one showing is the entry before the next.
// Each kind is 8 bytes from 0x08B015B8: +4 its line in the labels file's table 3, +6 its flags.
// With no value the line stands alone; flag 1 puts the value in as a number, no flags as an
// equipment piece's or an item's name. Flag 2 (accomplishments) walks a step count in the
// value instead: two steps an accomplishment, the list of them at the word at block+0xB64 (4
// bytes each: the accomplishment's number, the reward's kind and its 16-bit number at +2) and
// their count at block+0xB60. The even step is "Successfully accomplished X!" (line 20, X the
// line of the labels file's table 1 at +0x20 of the accomplishment's 40-byte record, from the
// word at 0x089D76B4); the odd one the reward (kind 1 a piece, line 14; 5 an item, line 15).
static const uint32_t CUST_BANNERS = 0xB40u, CUST_BANNERS_ON = 4u, BN_TEXT = 0x988u, BN_LEFT = 0x2D24u;
static const uint32_t BN_NEXT = 0x2D28u, BN_QUEUE = 0x2D34u, BN_QUEUE_MAX = 40u, BN_KINDS = 0x08B015B8u;
static const uint32_t BN_KIND_COUNT = 11u, BN_ACC_COUNT = 0xB60u, BN_ACC_LIST = 0xB64u, BN_ACC_TABLE = 0x089D76B4u;
static const uint32_t BN_ACC_SIZE = 40u, BN_ACC_NAME = 0x20u, BN_ACC_MAX = 64u;
static const int BN_LINE_ACC = 20, BN_LINE_PIECE = 14, BN_LINE_ITEM = 15;
static bool BnKind(int kind, int* line, int* flags)
{
    if (kind < 0 || kind >= (int) BN_KIND_COUNT) return false;
    uint32_t e = BN_KINDS + 8u * (uint32_t) kind;
    *line = (int) g_host->read16(g_host->ctx, e + 4u);
    *flags = (int) g_host->read16(g_host->ctx, e + 6u);
    return true;
}
// The banner up now: its queue entry and, for an accomplishment, its step (-1 otherwise).
static bool BnShowing(uint32_t b, int* entry, int* step)
{
    if (u32(b + CUST_BANNERS) != CUST_BANNERS_ON || !u32(b + BN_TEXT)) return false;
    uint32_t next = u32(b + BN_NEXT);
    int line, flags;
    if (next < BN_QUEUE_MAX) {   // an accomplishment still on its steps stays the next entry
        uint32_t e = b + BN_QUEUE + 4u * next;
        if (BnKind(s16(e), &line, &flags) && (flags & 2) && s16(e + 2u) > 0) {
            *entry = (int) next; *step = s16(e + 2u) - 1;
            return true;
        }
    }
    if (next < 1u || next > BN_QUEUE_MAX) return false;
    uint32_t e = b + BN_QUEUE + 4u * (next - 1u);
    if (!BnKind(s16(e), &line, &flags)) return false;
    *entry = (int) next - 1;
    *step = -1;
    if (flags & 2) {
        if (s16(e + 2u) < 1) return false;
        *step = s16(e + 2u) - 1;
    }
    return true;
}
static bool BnLine(uint32_t b, int entry, int step, char* out, size_t cap)
{
    out[0] = 0;
    if (entry < 0 || (uint32_t) entry >= BN_QUEUE_MAX) return false;
    uint32_t e = b + BN_QUEUE + 4u * (uint32_t) entry, labels = u32(b + CUST_LABEL_FILE);
    uint32_t tbl = PakTable(labels, 3u);
    int line, flags, v = s16(e + 2u);
    if (!tbl || !BnKind(s16(e), &line, &flags)) return false;
    ResArg a[1];
    if (flags & 2) {
        uint32_t k = (uint32_t) step >> 1, list = u32(b + BN_ACC_LIST);
        if (step < 0 || k >= u32(b + BN_ACC_COUNT) || k >= BN_ACC_MAX || !RamPtr(list)) return false;
        uint32_t r = list + 4u * k;
        if (!(step & 1)) {
            uint32_t recs = u32(BN_ACC_TABLE), names = PakTable(labels, 1u);
            if (!RamPtr(recs) || !names) return false;
            uint32_t rec = recs + BN_ACC_SIZE * g_host->read8(g_host->ctx, r);
            a[0] = { 4, s16(rec + BN_ACC_NAME), names };
            return TblRender(tbl, BN_LINE_ACC, a, 1, out, cap);
        }
        int kind = g_host->read8(g_host->ctx, r + 1u);
        a[0] = { 1, s16(r + 2u), 0 };
        if (kind == 1) return TblRender(tbl, BN_LINE_PIECE, a, 1, out, cap);
        if (kind == 5) return TblRender(tbl, BN_LINE_ITEM, a, 1, out, cap);
        return false;   // kind 8 (a player icon) draws its name from elsewhere: not read
    }
    if (v == -1) return TblRender(tbl, line, a, 0, out, cap);
    a[0] = (flags & 1) ? ResArg{ 0, v, 0 } : ResArg{ 1, v, 0 };
    return TblRender(tbl, line, a, 1, out, cap);
}
static int g_bnKey = -1;   // the banner last spoken: entry * 256 + step + 1, -1 none
static void CustBannerFrame(uint32_t b)
{
    int entry, step;
    char line[320];
    if (!BnShowing(b, &entry, &step)) return;
    int key = entry * 256 + step + 1;
    if (key == g_bnKey) return;
    g_bnKey = key;
    if (BnLine(b, entry, step, line, sizeof line)) SayGrouped(line, kGroupCust, oga::Priority::Normal);
}
// The menu's working block while the top list or one of its parts is up, else 0.
static uint32_t CustBlock(void)
{
    uint32_t arena = u32(CUST_ARENA), m = u32(CUST_MENU);
    if (!PdmHeap(arena) || !PdmHeap(m)) return 0;
    uint32_t b = u32(m + CUST_BLOCK);
    uint32_t st = u32(b + CUST_STATE);
    if (b != arena + 0x80u || (st != CUST_TOP && st != CUST_PART && st != CUST_LEVEL)) return 0;
    uint32_t c = b + CUST_CURSOR;
    if (u32(c + 0x20u) != 0 || u32(c + 0x24u) != CUST_ROWS - 1u || u32(c + 4u) >= CUST_ROWS) return 0;
    if (st == CUST_PART || st == CUST_LEVEL) return b;   // a part swaps the labels file for its own (addendum 76)
    uint32_t t = PakTable(u32(b + CUST_LABEL_FILE), 3u);
    if (!t || g_host->read16(g_host->ctx, t) < CUST_ROWS) return 0;   // the row labels
    return b;
}
// 0 none, 1 the introduction page, 2 the top list, 3 inside the part the cursor chose (*row),
// 4 the Adjust Level screen's state (addendum 78), 5 the banners before the list (addendum 120).
static bool CmUp(uint32_t b);
static int CustNow(uint32_t* block, int* row)
{
    uint32_t b = CustBlock();
    *block = b;
    if (!b) return 0;
    *row = (int) u32(b + CUST_CURSOR + 4u);
    if (u32(b + CUST_STATE) == CUST_LEVEL) return 4;
    if (u32(b + CUST_BANNERS) == CUST_BANNERS_ON) return 5;   // the page or the list comes after them
    int k = u32(b + CUST_STATE) == CUST_PART ? 3 : EventFlag(FLAG_CUST_INTRO) == 0 ? 1 : 2;   // no flag words: no page to claim
    return k != 1 && CmUp(b) ? 6 : k;   // Start's manual over the list or a part
}
// ---- The guide's pages (addendum 123) ----
// Before the list, the guide can put up a run of pages: the introduction, then one for each
// new thing (Equipping Accessories, Battlegen, ...), all while the introduction's flag is clear.
// The page window is the word at 0x08B84B4C (P): P+0xEDC the help file's handle and P+0xEE0 the
// table (2), P+0x10A4 the page showing. Page i is a 28-byte record from P+0x1A: s16 +0x20 how
// many texts it has, +0x22 its title's line and +0x24 its first text's line in that table.
static const uint32_t GUIDE_HOLDER = 0x08B84B4Cu, GUIDE_FILE = 0xEDCu, GUIDE_TABLE = 0xEE0u, GUIDE_PAGE = 0x10A4u;
static const uint32_t GUIDE_REC = 28u, GUIDE_COUNT = 0x20u, GUIDE_TITLE = 0x22u, GUIDE_TEXT = 0x24u, GUIDE_PAGES = 0x96u;
// A page of more than one text turns with Left and Right: P+0x10EC is the text showing, and the
// texts' lines are s16 from the record's +0x24 on (addendum 125).
static const uint32_t GUIDE_AT = 0x10ECu;
// The page showing and its lines; -1, with the lines untouched, when the window can't be read
// (the fixed introduction lines then stand). *at and *count say which of the page's texts shows.
// The window takes other help files too: the start menu's own (addendum 143), table 1.
static int GuidePageIn(uint32_t file, uint32_t table, int* title, int* text, int* at = nullptr, int* count = nullptr)
{
    uint32_t P = u32(GUIDE_HOLDER);
    if (!PdmHeap(P) || u32(P + GUIDE_FILE) != file || u32(P + GUIDE_TABLE) != table) return -1;
    uint32_t i = u32(P + GUIDE_PAGE);
    if (i >= GUIDE_PAGES) return -1;
    uint32_t r = P + GUIDE_REC * i, j = u32(P + GUIDE_AT);
    int n = (int16_t) g_host->read16(g_host->ctx, r + GUIDE_COUNT);
    if (n < 1 || n > 9 || j >= (uint32_t) n) return -1;
    *title = (int16_t) g_host->read16(g_host->ctx, r + GUIDE_TITLE);
    *text = (int16_t) g_host->read16(g_host->ctx, r + GUIDE_TEXT + 2u * j);
    if (at) *at = (int) j;
    if (count) *count = n;
    return (int) i;
}
static int GuidePage(uint32_t b, int* title, int* text, int* at = nullptr, int* count = nullptr)
{
    return GuidePageIn(u32(b + CUST_HELP_FILE), 2u, title, text, at, count);
}
// The page's lines as one number, so a new page reads as an arrival and the same page doesn't.
static int GuideKey(uint32_t b)
{
    int tl = 1, xl = 14;   // left as they are when the window can't be read
    GuidePage(b, &tl, &xl);
    return (tl & 0x3FF) * 1024 + (xl & 0x3FF);
}
static bool CustIntroLine(uint32_t b, char* out, size_t cap)
{
    uint32_t t = PakTable(u32(b + CUST_HELP_FILE), 2u);
    char title[96], text[1024], of[32] = "";
    size_t shown;
    int tl = 1, xl = 14, at = 0, n = 1;
    GuidePage(b, &tl, &xl, &at, &n);   // -1 leaves the introduction's lines
    if (!MsgLine(t, xl, text, sizeof text, &shown)) return false;
    if (!MsgLine(t, tl, title, sizeof title, &shown)) {
        if (tl != 1) return false;
        snprintf(title, sizeof title, "Introduction");
    }
    if (n > 1) snprintf(of, sizeof of, ", page %d of %d", at + 1, n);
    snprintf(out, cap, "Customization %s%s. %s Circle to close.", title, of, text);
    return true;
}
// ---- Start's manual (addendum 125) ----
// Start over Customization's list, or inside a part, opens the help manual in the guide's
// window: P+8 is 2 while its list of topics shows and 5 while a topic's page does, P+0x14 the
// heading's line ("Customization Menu", or the part's name), s16 P+0x18 how many topics (one
// record each, as the guide's pages), and the list's cursor P+0x10A0 (flags 0xC, +4 the row,
// which is the record and so the guide's page index, +0xC and +0x24 the last row). Cross
// opens a topic's page, Left and Right turn its texts, Circle goes back and closes.
static const uint32_t CM_STATE = 8u, CM_HEAD = 0x14u, CM_COUNT = 0x18u, CM_CURSOR = 0x10A0u;
static const int CM_LIST = 2, CM_PAGE = 5, CM_TOPICS = 30;
static void AddSentence(char* out, size_t cap, const char* text);
struct CmView { int state, head, topics, row, title, text, at, texts; };
static bool CmNowIn(uint32_t file, uint32_t table, CmView& m)
{
    uint32_t P = u32(GUIDE_HOLDER), c = P + CM_CURSOR;
    if (!PdmHeap(P) || u32(P + GUIDE_FILE) != file || u32(P + GUIDE_TABLE) != table) return false;
    m.state = (int) u32(P + CM_STATE);
    if (m.state != CM_LIST && m.state != CM_PAGE) return false;
    m.head = (int16_t) g_host->read16(g_host->ctx, P + CM_HEAD);
    m.topics = (int16_t) g_host->read16(g_host->ctx, P + CM_COUNT);
    if (m.topics < 1 || m.topics > CM_TOPICS) return false;
    uint32_t last = u32(c + 0xCu);
    if (u32(c) != 0xCu || u32(c + 0x20u) != 0 || u32(c + 0x24u) != last || last != (uint32_t) (m.topics - 1)) return false;
    m.at = 0; m.texts = 1;
    if (m.state == CM_PAGE) {
        m.row = GuidePageIn(file, table, &m.title, &m.text, &m.at, &m.texts);   // the cursor's row is the page index
        return m.row >= 0 && m.row < m.topics;
    }
    // On the list the text showing is whatever the last page left (or nothing yet): only the title.
    m.row = (int) u32(c + 4u);
    m.text = -1;
    m.title = (int16_t) g_host->read16(g_host->ctx, P + GUIDE_REC * (uint32_t) m.row + GUIDE_TITLE);
    return (uint32_t) m.row <= last;
}
static bool CmNow(uint32_t b, CmView& m) { return CmNowIn(u32(b + CUST_HELP_FILE), 2u, m); }
static bool CmUp(uint32_t b) { CmView m; return CmNow(b, m); }
// mode 0 a move or a turn, 1 arriving, 2 Where Am I.
static bool CmLineIn(uint32_t t, const CmView& m, int mode, char* out, size_t cap)
{
    char head[96], title[96], text[1024], of[32] = "";
    size_t shown;
    if (!MsgLine(t, m.title, title, sizeof title, &shown)) return false;
    if (MsgLine(t, m.head, text, sizeof text, &shown)) snprintf(head, sizeof head, "Manual, %s", text);
    else snprintf(head, sizeof head, "Manual");
    if (m.state == CM_LIST) {
        if (mode == 2) snprintf(out, cap, "%s: %s, %d of %d", head, title, m.row + 1, m.topics);
        else snprintf(out, cap, "%s%s%s", mode == 1 ? head : "", mode == 1 ? ". " : "", title);
        return true;
    }
    if (!MsgLine(t, m.text, text, sizeof text, &shown)) return false;
    if (m.texts > 1) snprintf(of, sizeof of, "%s %d of %d", mode == 0 ? "Page" : ", page", m.at + 1, m.texts);
    if (mode == 0) snprintf(out, cap, "%s", of);
    else snprintf(out, cap, "%s%s%s%s", mode == 2 ? head : "", mode == 2 ? ", " : "", title, of);
    AddSentence(out, cap, text);
    return true;
}
static bool CmLine(uint32_t b, const CmView& m, int mode, char* out, size_t cap)
{
    return CmLineIn(PakTable(u32(b + CUST_HELP_FILE), 2u), m, mode, out, cap);
}
static int g_cmKey = -1;
static void CmFrame(uint32_t b)
{
    CmView m;
    char line[1200];
    if (!CmNow(b, m)) return;
    int key = m.state * 4096 + m.row * 16 + m.at;
    if (key == g_cmKey) return;
    // Opening the manual names its heading and opening a page its topic; a move on the list, a
    // turn of the page or going back to the list reads only what changed.
    bool opened = m.state == CM_PAGE && (g_cmKey / 4096 != CM_PAGE || (g_cmKey / 16) % 256 != m.row);
    int mode = g_cmKey < 0 || opened ? 1 : 0;
    g_cmKey = key;
    if (CmLine(b, m, mode, line, sizeof line)) SayGrouped(line, kGroupCust, oga::Priority::Normal);
}
// ---- The start menu's manual and notices (addendum 143) ----
// The guide's window serves the start menu too, with the start menu's "mess pak" (the handle at
// MENU_PAK) and its table 1: line 0 "Start Menu", then the titles ("◆PP Catalog Unlocked!") and
// their texts. Start on the start menu opens it as a manual (P+0 15), its list of the notices
// seen so far, which reads as Customization's manual does. When something new is unlocked the
// game opens the window on that notice's page by itself (P+0 10, state 5, the page at
// P+0x10A4) with the list's cursor never set up (its first word 0): a notice. Circle closes
// either, and the start menu's row is read again then. Measured on the disc 2026-12-18 after
// the first chapter's report ("PP Catalog Unlocked!", page 1 of the two).
static const uint32_t STM_TABLE = 1u;
static const char* const kGroupStm = "startman";
static int g_stmKey = -1;
// 1 the manual, 2 a notice, 0 neither.
static int StmNow(CmView& m)
{
    uint32_t file = u32(MenuA(MENU_PAK));
    if (CmNowIn(file, STM_TABLE, m)) return 1;
    uint32_t P = u32(GUIDE_HOLDER);
    if (u32(P + CM_STATE) != (uint32_t) CM_PAGE || u32(P + CM_CURSOR) != 0) return 0;   // the window's own checks below
    m.state = CM_PAGE;
    m.head = (int16_t) g_host->read16(g_host->ctx, P + CM_HEAD);
    m.topics = (int16_t) g_host->read16(g_host->ctx, P + CM_COUNT);
    if (m.topics > CM_TOPICS) return 0;   // and the row below them, so at least one
    m.row = GuidePageIn(file, STM_TABLE, &m.title, &m.text, &m.at, &m.texts);
    return m.row >= 0 && m.row < m.topics ? 2 : 0;
}
// A notice: "PP Catalog Unlocked! The PP Catalog has been ... Circle to close." on arriving and
// in Where Am I, "Page 2 of 3. ..." on a turn.
static bool StmLine(int kind, const CmView& m, int mode, char* out, size_t cap)
{
    uint32_t t = PakTable(u32(MenuA(MENU_PAK)), STM_TABLE);
    if (kind == 1) return CmLineIn(t, m, mode, out, cap);
    char title[96], text[1024], of[32] = "";
    size_t shown;
    if (!MsgLine(t, m.title, title, sizeof title, &shown) || !MsgLine(t, m.text, text, sizeof text, &shown)) return false;
    if (m.texts > 1) snprintf(of, sizeof of, "%s %d of %d", mode == 0 ? "Page" : ", page", m.at + 1, m.texts);
    if (mode == 0) snprintf(out, cap, "%s", of);
    else snprintf(out, cap, "%s%s", title, of);
    AddSentence(out, cap, text);
    AddSentence(out, cap, "Circle to close.");
    return true;
}
static void StmFrame(void)
{
    CmView m;
    int kind = g_host ? StmNow(m) : 0;
    if (!kind) {
        if (g_stmKey >= 0) { g_stmKey = -1; g_lastMain = -1; g_lastSub = -2; }   // closed: the row again
        return;
    }
    int key = kind * 65536 + m.state * 4096 + m.row * 16 + m.at;
    if (key == g_stmKey) return;
    bool opened = m.state == CM_PAGE && (g_stmKey < 0 || (g_stmKey / 4096) % 16 != CM_PAGE || (g_stmKey / 16) % 256 != m.row);
    int mode = g_stmKey < 0 || opened ? 1 : 0;
    g_stmKey = key;
    char line[1200];
    if (StmLine(kind, m, mode, line, sizeof line)) SayGrouped(line, kGroupStm, oga::Priority::Normal);
}
static bool SayStm(oga::Priority pri)
{
    CmView m;
    int kind = g_host ? StmNow(m) : 0;
    char line[1200];
    if (!kind || !StmLine(kind, m, 2, line, sizeof line)) return false;
    SayGrouped(line, kGroupStm, pri);
    return true;
}
// ---- The PP Catalog (start menu > PP Catalog; addendum 144) ----
// The catalog's screen task is the word at CAT_TASK (0 on other screens), its arena X the word
// at task+0x138. X+0x884 is the catalog file F (header: s16 4, then the five tabs' item counts,
// 117 44 31 93 41; the items from F+0x10, 28 bytes each, tab after tab) and X+0x88C the handle
// of the screen's "mess pak": table 0 its own lines (5 "Use PP to obtain this item?", 6 "New
// items added to the PP Catalog!", 7 "You can now play as X!") and the items' names, 1 stage
// names, 2 character names, 3 the items' descriptions, 4 rulesets, 6 music, 7 the characters'
// blurbs, 8 Arcade Mode's courses. X+0x10E4 lists the tab's rows (the item numbers within the
// tab), X+0x14E4 points at the tab's first item, X+0x14E8 is the tab (Characters, System,
// Calendar, Icons, Etc), X+0x14F8 the screen's mode (0x100 the list, 0x2 the Yes or No box,
// 0x10 a character's unlock page, 0x200 the "New items" banner) and X+0x1500 the PP. The list
// object is X+0xB80 (tag 10, +4 the tab again, its cursor at +0x2C: tag 12, +4 the row, +0xC
// the last) and the box's cursor X+0xBD8 (tag 9, +4 0 Yes 1 No, +0xC the last, 1). An item: +0
// its cost, +4 its name line and +6 its description line, +8 a limit, +0xC the event flag its
// row is grey without (the level before it), +0xE the flag buying it sets, +0x12 its kind, and
// the name's and the description's filler at +0x14 and +0x18 (a kind, then a value: 0 a
// number, 1 a character, 2 a stage, 5 a ruleset, 7 a song, 9 an Arcade course). The rows that
// cost more than the PP are grey too. Measured on the disc 2026-12-18 (Garland bought for 30).
static const uint32_t CAT_TASK = 0x089D6668u, CAT_ARENA = 0x138u, CAT_FILE = 0x884u, CAT_PAK = 0x88Cu;
static const uint32_t CAT_OBJ = 0xB80u, CAT_ROWS = 0x10E4u, CAT_FIRST = 0x14E4u, CAT_TAB = 0x14E8u;
static const uint32_t CAT_MODE = 0x14F8u, CAT_PP = 0x1500u, CAT_BOX = 0xBD8u, CAT_ITEM = 28u;
static const uint32_t CAT_LIST = 0x100u, CAT_ASK = 0x2u, CAT_UNLOCK = 0x10u, CAT_NEWS = 0x200u;
static const uint32_t CAT_PCT = 0x1504u, CAT_LEVELS = 0x1524u;
static const int CAT_TABS = 5, CAT_MAX = 400, CAT_KINDS = 12;
static const char* const kCatTabs[CAT_TABS] = { "Characters", "System", "Calendar", "Icons", "Etc" };
static const char* const kGroupCat = "catalog";
struct CatView { uint32_t x, item, pak; int tab, row, rows, pp, box, pct; bool itemNew, tabNew; uint32_t mode; };
static int CatS16(uint32_t a) { return (int16_t) g_host->read16(g_host->ctx, a); }
// The game's own "not yet done" test (FUN_08a29b5c): 0 when the flag is 0xFFFF or is set, 1 when it
// is a real flag still clear.
static int CatB5c(int f)
{
    if (f < 0 || f == 0xFFFF) return 0;
    return EventFlag((uint32_t) f) == 1 ? 0 : 1;
}
// The game's item-new test (FUN_08a298f0), from its own flags and the level counters at
// X+0x1524 (FUN_08a29bc0 indexes them: kind 3 to 13 -> 1 to 11, every other kind 0). Live: Prishe
// unbought and its second flag clear marked NEW on the row and on the Characters tab, and the
// mark went off when it was bought (addendum 199).
static bool CatItemNew(uint32_t it, uint32_t levels)
{
    if (CatB5c(CatS16(it + 0xAu)) != 0) return false;
    int kind = CatS16(it + 0x12u);
    bool gated = kind == 1 || (kind > 2 && kind < 0xE);
    int lim = (int) (uint16_t) g_host->read16(g_host->ctx, it + 8u);
    int li = kind < 3 || kind > 0xD ? 0 : kind - 2;
    int lvl = li >= 0 && li < CAT_KINDS ? (int) u32(levels + 4u * (uint32_t) li) : 0;
    if (gated) {
        if (CatB5c(CatS16(it + 0xEu)) != 0) return false;
        if (lim > lvl) return false;
    }
    if (CatB5c(CatS16(it + 0xCu)) == 0) {
        if (gated && lvl < lim) return CatB5c(CatS16(it + 0x10u)) != 0;
        if (CatB5c(CatS16(it + 0xEu)) != 0) {
            int f10 = CatS16(it + 0x10u);
            return f10 >= 0 && f10 != 0xFFFF && EventFlag((uint32_t) f10) == 0;
        }
        return false;
    }
    return CatB5c(CatS16(it + 0x10u)) != 0;
}
static bool CatRead(CatView* v)
{
    uint32_t task = u32(CAT_TASK);
    if (!PdmHeap(task)) return false;
    uint32_t x = u32(task + CAT_ARENA), o = x + CAT_OBJ, f = u32(x + CAT_FILE);
    if (!PdmHeap(x) || !PdmHeap(f) || u32(o) != 10u || u32(o + 0x2Cu) != 12u || CatS16(f) != CAT_TABS - 1) return false;
    v->x = x; v->mode = u32(x + CAT_MODE);
    v->tab = (int) u32(x + CAT_TAB);
    if (!(v->mode & CAT_LIST) || v->tab < 0 || v->tab >= CAT_TABS || u32(o + 4u) != (uint32_t) v->tab) return false;
    int base = 0, count = 0;
    for (int t = 0; t <= v->tab; t++) {
        count = CatS16(f + 2u + 2u * (uint32_t) t);
        if (count < 1 || count > CAT_MAX) return false;
        if (t < v->tab) base += count;
    }
    if (u32(x + CAT_FIRST) != f + 0x10u + CAT_ITEM * (uint32_t) base) return false;
    v->row = (int) u32(o + 0x30u);
    v->rows = (int) u32(o + 0x38u) + 1;
    if (v->rows > count || v->row < 0 || v->row >= v->rows) return false;   // and so 1 or more rows
    uint32_t n = u32(x + CAT_ROWS + 4u * (uint32_t) v->row);
    if (n >= (uint32_t) count) return false;
    v->item = f + 0x10u + CAT_ITEM * ((uint32_t) base + n);
    v->pak = u32(x + CAT_PAK);
    if (!PakTable(v->pak, 0u)) return false;
    v->pp = (int) u32(x + CAT_PP);
    v->pct = -1;
    uint32_t pct = u32(x + CAT_PCT);
    if (pct <= 100u) v->pct = (int) pct;
    v->itemNew = CatItemNew(v->item, x + CAT_LEVELS);
    v->tabNew = false;
    for (int i = 0; !v->tabNew && i < count; i++) v->tabNew = CatItemNew(f + 0x10u + CAT_ITEM * ((uint32_t) base + (uint32_t) i), x + CAT_LEVELS);
    v->box = -1;
    uint32_t b = x + CAT_BOX;
    if ((v->mode & CAT_ASK) && u32(b) == 9u && u32(b + 0xCu) == 1u && u32(b + 4u) <= 1u) v->box = (int) u32(b + 4u);
    return true;
}
// The filler for a line's 0x13: a number, or a name from one of the pak's tables.
static void CatFill(const CatView& v, uint32_t at, char* out, size_t cap)
{
    int kind = CatS16(at), value = CatS16(at + 2u);
    size_t shown;
    out[0] = 0;
    if (kind == 0) { snprintf(out, cap, "%d", value); return; }
    int t = kind == 1 ? 2 : kind == 2 ? 1 : kind == 5 ? 4 : kind == 7 ? 6 : kind == 9 ? 8 : -1;
    if (t < 0 || !MsgLine(PakTable(v.pak, (uint32_t) t), value, out, cap, &shown)) out[0] = 0;
}
static bool CatText(const CatView& v, uint32_t t, int line, uint32_t fill, char* out, size_t cap)
{
    char name[96];
    size_t shown;
    CatFill(v, fill, name, sizeof name);
    g_msgFill = name;
    bool ok = MsgLine(PakTable(v.pak, t), line, out, cap, &shown);
    g_msgFill = nullptr;
    return ok;
}
// "Garland, bought", "The Emperor, 30 PP", "Shantotto, 100 PP, not enough PP", "EXP Icon Boost
// Lv 3, 120 PP, locked"; then the description unless short. Items that can be bought again and
// again (a limit with no kind) never say bought.
static bool CatRowLine(const CatView& v, bool desc, bool where, char* out, size_t cap)
{
    char name[96], text[640], pos[24] = "";
    if (!CatText(v, 0u, CatS16(v.item + 4u), v.item + 0x14u, name, sizeof name)) return false;
    int cost = CatS16(v.item), grey = CatS16(v.item + 0xCu), flag = CatS16(v.item + 0xEu);
    bool again = CatS16(v.item + 0x12u) == -1 && CatS16(v.item + 8u) != -1;
    if (where) snprintf(pos, sizeof pos, ", %d of %d", v.row + 1, v.rows);
    if (flag >= 0 && !again && EventFlag((uint32_t) flag) == 1) snprintf(out, cap, "%s, bought%s%s", name, v.itemNew ? ", new" : "", pos);
    else snprintf(out, cap, "%s, %d PP%s%s%s%s", name, cost,
                  grey >= 0 && EventFlag((uint32_t) grey) == 0 ? ", locked" : "",
                  cost > v.pp ? ", not enough PP" : "", v.itemNew ? ", new" : "", pos);
    if (desc && CatText(v, 3u, CatS16(v.item + 6u), v.item + 0x18u, text, sizeof text)) AddSentence(out, cap, text);
    return true;
}
// The character a bought item unlocks has its blurb in table 7, in the order of the roster screen.
static int CatBlurb(int c)
{
    if (c >= 0 && c <= 19) return c + 1;
    if (c == 21 || c == 22) return c;
    if (c == 20) return 23;
    if (c >= 45 && c <= 52) return c - 21;
    return c == 62 ? 32 : -1;
}
static bool CatUnlockLine(const CatView& v, char* out, size_t cap)
{
    char blurb[400];
    size_t shown;
    if (!CatText(v, 0u, 7, v.item + 0x14u, out, cap)) return false;
    int b = CatS16(v.item + 0x14u) == 1 ? CatBlurb(CatS16(v.item + 0x16u)) : -1;
    if (b >= 0 && MsgLine(PakTable(v.pak, 7u), b, blurb, sizeof blurb, &shown)) {
        char* p = blurb;
        if (*p == '[') { p++; char* e = strchr(p, ']'); if (e) *e = '.'; }   // "[Nemesis] Destroys ..."
        AddSentence(out, cap, p);
    }
    AddSentence(out, cap, "Cross to close.");
    return true;
}
// Yes on the box goes to the list for a few frames before a character's unlock page comes up
// (5 on the disc), so the row waits CAT_BOX_WAIT frames after the box before it is said.
static const int CAT_BOX_WAIT = 12;
static int g_catTab = -1, g_catRow = -1, g_catBox = -2, g_catWait = 0;
static uint32_t g_catItem = 0, g_catMode = 0;
static void CatReset(void) { g_catTab = -1; g_catRow = -1; g_catBox = -2; g_catWait = 0; g_catItem = 0; g_catMode = 0; }
// On arrival "PP Catalog, Characters, 120 PP." and the row; a new tab is named before its row;
// a new row is said with its description. The box is said with its question, then its choice
// alone as it moves; the unlock page whole; the banner as it comes. Back on the list from the
// box or the page the row is said again without its description, with the PP left.
static void CatFrame(void)
{
    CatView v;
    if (!g_host || !CatRead(&v)) { CatReset(); return; }
    char line[1400], part[800];
    size_t shown;
    line[0] = 0;
    if (v.mode & CAT_UNLOCK) {
        g_catWait = 0;
        if (!(g_catMode & CAT_UNLOCK)) CatUnlockLine(v, line, sizeof line);
    } else if (v.box >= 0) {
        g_catWait = 0;
        if (g_catBox < 0 && CatText(v, 0u, 5, v.item + 0x14u, line, sizeof line)) AddSentence(line, sizeof line, v.box == 0 ? "Yes." : "No.");
        else if (g_catBox >= 0 && v.box != g_catBox) snprintf(line, sizeof line, "%s", v.box == 0 ? "Yes" : "No");
    } else {
        if ((v.mode & CAT_NEWS) && !(g_catMode & CAT_NEWS)) MsgLine(PakTable(v.pak, 0u), 6, line, sizeof line, &shown);
        bool back = (g_catMode & CAT_UNLOCK) != 0;
        if (g_catBox >= 0) g_catWait = CAT_BOX_WAIT;
        else if (g_catWait > 0 && --g_catWait == 0) back = true;
        if (g_catTab < 0) {
            g_catWait = 0;
            snprintf(line, sizeof line, "PP Catalog, %s, %d PP.", kCatTabs[v.tab], v.pp);
            if (v.pct >= 0) { snprintf(part, sizeof part, "Complete %d percent.", v.pct); AddSentence(line, sizeof line, part); }
            if (v.tabNew) AddSentence(line, sizeof line, "New items.");
            if (CatRowLine(v, true, false, part, sizeof part)) AddSentence(line, sizeof line, part);
        } else if (v.tab != g_catTab) {
            g_catWait = 0;
            if (CatRowLine(v, true, false, part, sizeof part)) snprintf(line, sizeof line, "%s%s. %s", kCatTabs[v.tab], v.tabNew ? ", new items" : "", part);
        } else if (v.row != g_catRow || v.item != g_catItem) {
            g_catWait = 0;
            if (CatRowLine(v, true, false, part, sizeof part)) AddSentence(line, sizeof line, part);
        } else if (back && CatRowLine(v, false, false, part, sizeof part)) {
            AddSentence(line, sizeof line, part);
            snprintf(part, sizeof part, "%d PP.", v.pp);
            AddSentence(line, sizeof line, part);
        }
    }
    g_catTab = v.tab; g_catRow = v.row; g_catItem = v.item; g_catBox = v.box; g_catMode = v.mode;
    if (line[0]) SayGrouped(line, kGroupCat, oga::Priority::Normal);
}
static bool SayCat(oga::Priority pri)
{
    CatView v;
    char line[1400], part[800];
    if (!g_host || !CatRead(&v)) return false;
    if (v.mode & CAT_UNLOCK) {
        if (!CatUnlockLine(v, line, sizeof line)) return false;
    } else if (v.box >= 0) {
        if (!CatText(v, 0u, 5, v.item + 0x14u, line, sizeof line)) return false;
        AddSentence(line, sizeof line, v.box == 0 ? "Yes." : "No.");
    } else {
        if (!CatRowLine(v, true, true, part, sizeof part)) return false;
        if (v.pct >= 0) snprintf(line, sizeof line, "PP Catalog, %s%s, complete %d percent, %d PP. %s", kCatTabs[v.tab], v.tabNew ? ", new items" : "", v.pct, v.pp, part);
        else snprintf(line, sizeof line, "PP Catalog, %s%s, %d PP. %s", kCatTabs[v.tab], v.tabNew ? ", new items" : "", v.pp, part);
        AddSentence(line, sizeof line, "L and R change categories.");
    }
    SayGrouped(line, kGroupCat, pri);
    return true;
}
static bool CustRowLine(uint32_t b, int row, bool arrival, bool where, char* out, size_t cap)
{
    char label[96], help[320];
    size_t shown;
    if (!MsgLine(PakTable(u32(b + CUST_LABEL_FILE), 3u), row, label, sizeof label, &shown)) return false;
    int h = (int) g_host->read16(g_host->ctx, b + CUST_HELP);
    if (h == 0xFFFF || !MsgLine(PakTable(u32(b + CUST_HELP_FILE), 1u), h, help, sizeof help, &shown)) help[0] = 0;
    bool on = g_host->read8(g_host->ctx, b + CUST_ON + (uint32_t) row) != 0;
    char pos[24] = "";
    if (where) snprintf(pos, sizeof pos, ", %d of %u", row + 1, CUST_ROWS);
    snprintf(out, cap, "%s%s%s%s%s%s", arrival ? "Customization. " : "", label, on ? "" : ", unavailable", pos,
             help[0] ? ". " : "", help);
    return true;
}
// ---- The parts inside Customization (addendum 76) ----
// Cross on Abilities, Equipment, Accessories or Summons keeps the block's state at 9 and puts
// the part's object P at block+0xC04. Each part has its own first list: a cursor object at a
// part-specific offset in P (flags 8, +4 the row, +0x20/+0x24 its bounds 0 and rows-1), a mode
// word (0 on the first list; 0x1000 rides on it until the first move, 0x800 while a Yes/No box
// is up, 0x100 while a short list folds away back to it, other bits for the deeper screens), and labels that are fixed lines of the help file's
// table 0. The help line along the bottom is still block+0x2E04 into the help file's table 1.
// Cross on a row the part refuses plays the error sound: Equipment and Accessories check one
// byte a row (0 refused), Summons one byte for its whole list. Abilities' first two rows open a
// short list under the row (mode 0x40, cursor at P+0xF60). Remove All, Default and Optimize ask
// Yes or No: the box's text object is block+0x980 (0 when no box is up) and its cursor is
// block+0xBC0 (flags 9, 0 Yes, 1 No, opening on No); the question is a fixed line per row.
struct CustPartDef {
    uint32_t cursor, mode, enabled;   // offsets in P; enabled 0: every row is always on
    bool gate;                        // enabled is one byte for the whole list
    int rows;
    uint16_t labels[5], asks[5];      // the help file's table 0; asks 0: no Yes/No box
};
static const CustPartDef kCustParts[4] = {
    { 0xF34u, 0xF28u, 0u, false, 5, { 0x34, 0x37, 0x3B, 0x1D, 0x3C }, { 0, 0, 0x2F, 0x2E, 0 } },  // Abilities
    { 0x2568u, 0x255Cu, 0xA68Cu, false, 4, { 0x1B, 0x1C, 0x1D, 0x1E }, { 0, 0, 0x31, 0x32 } },    // Equipment
    { 0x1B98u, 0x1B80u, 0x46A8u, false, 3, { 0x1B, 0x1C, 0x1D }, { 0, 0, 0x30 } },              // Accessories
    { 0x1934u, 0x1928u, 0x19E3u, true, 4, { 0x1B, 0x1C, 0x8B, 0x8C }, { 0 } },                  // Summons
};
static const uint32_t CUST_PART_OBJ = 0xC04u, CUST_BOX_TEXT = 0x980u, CUST_BOX_CURSOR = 0xBC0u;
static const uint32_t CUST_SUB_CURSOR = 0xF60u, CUST_MODE_NEW = 0x1000u, CUST_MODE_BOX = 0x800u, CUST_MODE_SUB = 0x40u, CUST_MODE_CLOSE = 0x100u;
// Abilities' short lists, under Offensive Abilities and Basic Abilities.
static const uint16_t kCustSubs[2][3] = { { 0x35, 0x36, 0 }, { 0x38, 0x39, 0x3A } };
static const int kCustSubRows[2] = { 2, 3 };
// What is up inside a part. kind: 0 not a part, 1 its first list, 2 Abilities' short list,
// 3 a Yes/No box, 4 a screen not read yet, 9 Assist's screen.
// 5 Abilities' slot list (sub 0 Bravery Attacks, 1 HP Attacks), 6 the list of abilities to
// enable (sub is the list, 0 to 6; slot the slot row it was opened from, -1 for Basic Abilities).
// 7 and 8 Equipment's or Accessories' slots and item list, 10 an item list's sorts (sub the sort in use).
struct CustView { int kind, part, sub, row, rows; uint32_t b, p; int slot; };
static bool CustCursorOk(uint32_t c, uint32_t flags, int rows)
{
    return u32(c) == flags && u32(c + 0x20u) == 0 && u32(c + 0x24u) == (uint32_t) (rows - 1) && u32(c + 4u) < (uint32_t) rows;
}
// ---- Abilities' slots and lists (addendum 77) ----
// Cross on Bravery Attacks or HP Attacks (mode 0x42) shows that kind's slots: a cursor at
// P+0xF8C (flags 0xC, +4 the row, +0xC and +0x24 the last row 7, +0x20 the first row 1).
// Rows 1 to 3 are the Land slots and 5 to 7 the Air slots; rows 0 and 4 are their headings and
// the cursor skips them. Each row's ability name is drawn from the abilities' name file, and
// the game keeps the name's number per row at X+0xC1C+12*row (0xFFFF for an empty slot), with
// X the word at P+0xDB30 (P+0x10). Cross on a slot (mode 0x46), or on Actions, Support or Extra
// (mode 0x44, no slots), shows the list of abilities to enable: a cursor at P+0xFB8 (flags 0xC,
// +4 the row, +0xC and +0x24 the last row). The list's rows are the entries of one of seven
// lists, 1200 bytes apart from X+0x148A (0 and 1 Bravery Land and Air, 2 and 3 HP Land and Air,
// 4 Actions, 5 Support, 6 Extra): 8 bytes an entry, +0 the ability's number (0x7FFF ends the
// list), +4 its CP. A slot's list starts with Disable (the help file's fixed line 0x40). The
// abilities' table (40-byte records sorted by number from the word at 0x089D7294, the count at
// +8 of the word at 0x089D7290) gives the name's number (+2) and the description's (+4, in the
// part's labels file, table 0). Basic abilities are enabled when their entry's index is one of
// 64 bytes, two apart, at X + set*4992 + 128*(36+n) + 0x3EBA (n 0 Actions, 1 Support, 2 Extra;
// set is X+0x1210, 0xFF unused); a slot's list marks the ability already in that slot.
static const uint32_t CUST_SLOT_CURSOR = 0xF8Cu, CUST_LIST_CURSOR = 0xFB8u, CUST_ABIL_X = 0xDB30u;
static const uint32_t CUST_MODE_SLOTS = 0x42u, CUST_MODE_PICK = 0x46u, CUST_MODE_PICK_BASIC = 0x44u, CUST_MODE_ALL = 0x04u;
static const int ABIL_ALL = 7;   // the List row: the lists 0 to 6 together
static const uint32_t ABIL_NAMES = 0x09B49108u, ABIL_TABLE = 0x089D7294u, ABIL_INFO = 0x089D7290u;
static const uint32_t ABIL_LISTS = 0x148Au, ABIL_LIST_SIZE = 1200u, ABIL_ENTRIES = 150u, ABIL_SLOT_NAMES = 0xC1Cu, ABIL_LIST_NAMES = 0xC94u, ABIL_PARADIGM = 0x1214u;
static const uint32_t CUST_CP_USED = 0xC14u;   // the block's CP in use, then the CP there is
static const uint32_t ABIL_SET = 0x1210u, ABIL_SET_SIZE = 4992u, ABIL_SLOTS = 0x3EBAu;
static bool CustListCursorOk(uint32_t c, uint32_t first)
{
    uint32_t last = u32(c + 0xCu), row = u32(c + 4u);
    return u32(c) == 0xCu && u32(c + 0x20u) == first && u32(c + 0x24u) == last && last < ABIL_ENTRIES + 1u && row >= first && row <= last;
}
static uint32_t AbilX(uint32_t p)
{
    uint32_t x = u32(p + CUST_ABIL_X);
    return PdmHeap(x) && x >= p && x < p + 0x100u ? x : 0;
}
static int AbilListLen(uint32_t x, int k)
{
    uint32_t l = x + ABIL_LISTS + ABIL_LIST_SIZE * (uint32_t) k;
    for (uint32_t i = 0; i < ABIL_ENTRIES; i++)
        if (g_host->read16(g_host->ctx, l + 8u * i) == 0x7FFFu) return (int) i;
    return -1;
}
// ---- The lists' sorts (addendum 124) ----
// Triangle on Abilities' List, or on an item list of Equipment or Accessories, opens its sorts
// over the list: the mode word gains 0x200 (0x204 and 0x206), and the sorts have a cursor of
// their own (flags 8, +4 the row, bounds 0 and rows-1): 0x60 past the item list's cursor, and
// for Abilities at P+0x11F0. Their rows are the help file's fixed lines below and their help
// line the block's as ever. Cross on a row sorts the list by it and leaves the sorts up; the
// sort in use, drawn in brackets, is the word 0x48 past the item list's cursor (Abilities'
// P+0x121C), and the sorts open on it.
static const uint32_t SORT_MODE = 0x200u, SORT_CURSOR = 0x60u, SORT_NOW = 0x48u, SORT_ABIL_CURSOR = 0x11F0u, SORT_ABIL_NOW = 0x121Cu;
static const int kSortRows[3] = { 4, 5, 7 };   // Abilities, Equipment, Accessories
static const uint16_t kSortLabels[3][7] = { { 0x22, 0x1F, 0x20, 0x21 }, { 0x22, 0x29, 0x2A, 0x2B, 0x2C }, { 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28 } };
// The sorts are up when their cursor is: kind 10, sub the sort in use.
static bool SortView(CustView& v, uint32_t cursor, uint32_t now)
{
    int rows = kSortRows[v.part];
    if (!CustCursorOk(cursor, 8u, rows)) return false;
    uint32_t n = u32(now);
    v.kind = 10; v.sub = (int) n; v.row = (int) u32(cursor + 4u); v.rows = rows;
    return true;
}
static void CustAbilityView(CustView& v, uint32_t mode, int r)
{
    uint32_t p = v.p, x = AbilX(p);
    if (!x) return;
    uint32_t slots = p + CUST_SLOT_CURSOR, list = p + CUST_LIST_CURSOR;
    int sub = (int) u32(p + CUST_SUB_CURSOR + 4u);
    if (r == 0 && (mode == CUST_MODE_SLOTS || mode == CUST_MODE_PICK) && sub < 2 && CustListCursorOk(slots, 1u) && u32(slots + 0xCu) == 7u) {
        int s = (int) u32(slots + 4u);
        if (s == 0 || s == 4) return;
        if (mode == CUST_MODE_SLOTS) { v.kind = 5; v.sub = sub; v.row = s; v.rows = 6; return; }
        if (!CustListCursorOk(list, 0u)) return;
        v.kind = 6; v.sub = 2 * sub + (s > 4 ? 1 : 0); v.slot = s; v.row = (int) u32(list + 4u); v.rows = (int) u32(list + 0xCu) + 1;
        return;
    }
    if (r == 4 && mode == (CUST_MODE_ALL | SORT_MODE) && SortView(v, p + SORT_ABIL_CURSOR, p + SORT_ABIL_NOW)) return;
    if (r == 4 && mode == CUST_MODE_ALL && CustListCursorOk(list, 0u)) {   // List: every ability known
        v.kind = 6; v.sub = ABIL_ALL; v.slot = -1; v.row = (int) u32(list + 4u); v.rows = (int) u32(list + 0xCu) + 1;
        return;
    }
    if (r == 1 && mode == CUST_MODE_PICK_BASIC && sub < 3) {
        int k = 4 + sub, n = AbilListLen(x, k);
        if (n < 0) return;
        if (n == 0) { v.kind = 6; v.sub = k; v.slot = -1; v.row = -1; v.rows = 0; return; }   // nothing to enable
        if (!CustListCursorOk(list, 0u)) return;
        v.kind = 6; v.sub = k; v.slot = -1; v.row = (int) u32(list + 4u); v.rows = (int) u32(list + 0xCu) + 1;
    }
}
// The record of an ability in the abilities' table, by its number; 0 when not found.
static uint32_t AbilRecord(int id)
{
    uint32_t base = u32(ABIL_TABLE), info = u32(ABIL_INFO);
    if (!PdmHeap(base) || !PdmHeap(info)) return 0;
    uint32_t n = u32(info + 8u);
    if (!n || n > 4096u) return 0;
    uint32_t lo = 0, hi = n;
    while (lo < hi) {
        uint32_t mid = (lo + hi) / 2u, r = base + 40u * mid;
        int k = (int) g_host->read16(g_host->ctx, r);
        if (k == id) return r;
        if (k < id) lo = mid + 1u; else hi = mid;
    }
    return 0;
}
static bool AbilName(int nameId, char* out, size_t cap)
{
    size_t shown;
    uint32_t n = u32(ABIL_NAMES), t = u32(ABIL_NAMES + 4u);
    if (!n || n > 0x4000u || !RamPtr(t) || g_host->read16(g_host->ctx, t) != n) return false;
    return MsgLine(t, nameId, out, cap, &shown);
}
// One entry of a list: its name, CP and description. false when the entry or its record is missing.
struct AbilEntry { int id, nameId, cp; char name[96], desc[400]; };
static bool AbilEntryAt(const CustView& v, uint32_t x, int k, int i, AbilEntry& e)
{
    uint32_t a = x + ABIL_LISTS + ABIL_LIST_SIZE * (uint32_t) k + 8u * (uint32_t) i;
    e.id = (int) g_host->read16(g_host->ctx, a);
    e.cp = (int) g_host->read16(g_host->ctx, a + 4u);
    uint32_t r = e.id == 0x7FFF ? 0 : AbilRecord(e.id);
    if (!r) return false;
    e.nameId = (int) g_host->read16(g_host->ctx, r + 2u);
    size_t shown;
    if (!AbilName(e.nameId, e.name, sizeof e.name)) return false;
    if (!MsgLine(PakTable(u32(v.b + CUST_LABEL_FILE), 0u), (int) g_host->read16(g_host->ctx, r + 4u), e.desc, sizeof e.desc, &shown)) e.desc[0] = 0;
    return true;
}
// The entry of list k whose name is the drawn name nameId: its index, or -1.
static int AbilFind(const CustView& v, uint32_t x, int k, int nameId, AbilEntry& e)
{
    int n = AbilListLen(x, k);
    for (int i = 0; i < n; i++)
        if (AbilEntryAt(v, x, k, i, e) && e.nameId == nameId) return i;
    return -1;
}
// The entry shown in a slot row: 1 found, 0 an empty slot, -1 not read.
static int AbilSlotEntry(const CustView& v, uint32_t x, int sub, int row, AbilEntry& e)
{
    int nameId = (int) g_host->read16(g_host->ctx, x + ABIL_SLOT_NAMES + 12u * (uint32_t) row);
    if (nameId == 0xFFFF) return 0;   // empty
    return AbilFind(v, x, 2 * sub + (row > 4 ? 1 : 0), nameId, e) >= 0 ? 1 : -1;
}
static bool AbilEnabled(uint32_t x, int k, int i)
{
    uint32_t set = u32(x + ABIL_SET);
    if (set > 8u) return false;
    if (k < 4) {   // an attack: in any of the 36 slots of its kind (three paradigms of 12)
        for (uint32_t sl = 0; sl < 36u; sl++)
            if ((int) (sl % 12u / 3u) == k && g_host->read8(g_host->ctx, x + ABIL_SET_SIZE * set + 128u * sl + ABIL_SLOTS) == (uint32_t) i) return true;
        return false;
    }
    uint32_t a = x + ABIL_SET_SIZE * set + 128u * (uint32_t) (36 + k - 4) + ABIL_SLOTS;
    for (uint32_t j = 0; j < 64u; j++)
        if (g_host->read8(g_host->ctx, a + 2u * j) == (uint32_t) i) return true;
    return false;
}
// ---- Equipment's slots and item lists (addendum 117) ----
// Cross on Equip or Unequip (mode 2) shows the four slots, Weapon, Hand, Head and Body, as
// icons: a cursor at P+0x2594 (flags 8, +4 the row, bounds 0 and 3). The character record at
// block+0xC80 keeps the gear number in each slot at +0x9A (2 bytes a slot, 0xFFFF empty).
// Cross on a slot under Equip (mode 6) shows the slot's item list: a cursor at P+0x25C0 (flags
// 0xC, +4 the row, +0xC and +0x24 the last row, +0x20 the first, 0). Each slot has its list in
// P, 0x15F8 bytes apart from P+0x26BC: 8 bytes an entry, +0 the gear number (0x7FFF ends the
// list), +2 how many, +4 1 while it is new (the slot's NEW tag means its list has a new
// entry). P+0x95CC is the gear number the info box shows (0xFFFF none); the box's effects
// are drawn at P+0x16D8, and each stat row's numbers at P+0xD58+0x180*row in three 0x80-byte
// buffers: on the slots the total, the base and the bonus; on a list the value now, the value
// with the highlighted piece on, and the difference. A gear definition (0x68 bytes) has its
// kind at +0xD (31 kinds, each a fixed line of the help file) and its equip level at +0xE.
static const uint32_t EQ_SLOT_CURSOR = 0x2594u, EQ_ITEM_CURSOR = 0x25C0u, EQ_LISTS = 0x26BCu, EQ_LIST_SIZE = 0x15F8u;
static const uint32_t EQ_SHOWN = 0x95CCu, EQ_REDRAW = 0x95F0u, EQ_EFFECTS = 0x16D8u, EQ_STATS = 0xD58u, EQ_STAT_SIZE = 0x180u, EQ_WORN = 0xC80u + 0x9Au;
static const uint32_t EQ_ENTRIES = 703u, EQ_MODE_SLOTS = 2u, EQ_MODE_ITEMS = 6u;
static const char* const kEqSlots[4] = { "Weapon", "Hand", "Head", "Body" };
static const uint16_t kGearKinds[31] = { 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x6B, 0x6C, 0x6D, 0x6E, 0x6F, 0x70, 0x71,
    0x72, 0x73, 0x74, 0x7C, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x7B, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7 };
// ---- Accessories' slots and item list (addendum 118) ----
// Accessories works the same way with its own offsets: three slots (a cursor at P+0x1BC4,
// flags 8, bounds 0 and 2), the worn accessory in each at block+0xC80+0xA2 (2 bytes a slot,
// 0xFFFF empty), and one item list for the three slots (a cursor at P+0x1BF0 laid out as
// Equipment's) at P+0x1CB8, its entries counted at P+0x1CB4. The entries are numbers of the
// items' table. P+0x3638 is the accessory the info box shows and P+0x365C counts down to its
// drawing, and the stat rows are at P+0xC7A+0x180*row. The box's text is not kept in P: the
// game expands it into its one message buffer at 0x09B48C88 (UTF-16, with the message codes:
// 0x10 and two words start a color, 0x1E and a word an icon, 0x1B ends a color, a line break
// then 0x3000 starts the Effect line), which other text can use too, so it is read only once
// the box has been drawn with the row's accessory. An item's definition has the accessory's
// category at +0x12: 0 Basic, 1 Booster, 2 Special, 3 Trade (the help file's fixed lines 0x25
// to 0x28, the names of Triangle's sorts).
struct GearPart {
    uint32_t slotCursor, itemCursor, list, listSize, shown, redraw, stats, worn;
    int slots;
    uint32_t entries;
    const ResNames* names;
};
static const GearPart kGearParts[2] = {
    { EQ_SLOT_CURSOR, EQ_ITEM_CURSOR, EQ_LISTS, EQ_LIST_SIZE, EQ_SHOWN, EQ_REDRAW, EQ_STATS, EQ_WORN, 4, EQ_ENTRIES, &kResGear },
    { 0x1BC4u, 0x1BF0u, 0x1CB8u, 0u, 0x3638u, 0x365Cu, 0xC7Au, 0xC80u + 0xA2u, 10, 590u, &kResItem },   // ten slots with the boosters and extras unlocked (addendum 199)
};
static const uint32_t ACC_TEXT = 0x09B48C88u, ACC_TEXT_UNITS = 0x100u, ACC_CATEGORY = 0x12u;
// +0x14 is its rank (addendum 126), the star drawn at the row's end: 0 a plain star, one worn
// at a time; 1 A, up to two; 2 B, up to three; 3 C, any number.
static const uint32_t ACC_RANK = 0x14u;
static const char* const kAccRanks[4] = { "star rank, one at a time", "A rank, up to two", "B rank, up to three", "C rank, no limit" };
static const GearPart& GP(const CustView& v) { return kGearParts[v.part == 2 ? 1 : 0]; }
static uint32_t EqList(const CustView& v, int slot) { const GearPart& g = GP(v); return v.p + g.list + g.listSize * (uint32_t) slot; }
static int EqListLen(const CustView& v, int slot)
{
    uint32_t l = EqList(v, slot);
    for (uint32_t i = 0; i < GP(v).entries; i++)
        if (g_host->read16(g_host->ctx, l + 8u * i) == 0x7FFFu) return GP(v).listSize || u32(l - 4u) == i ? (int) i : -1;
    return -1;
}
static int EqWorn(const CustView& v, int slot) { return (int) g_host->read16(g_host->ctx, v.b + GP(v).worn + 2u * (uint32_t) slot); }
static void CustGearView(CustView& v, uint32_t mode, int r)
{
    const GearPart& g = GP(v);
    uint32_t p = v.p, slots = p + g.slotCursor, items = p + g.itemCursor;
    if (r > 1 || !CustCursorOk(slots, 8u, g.slots)) return;
    int s = (int) u32(slots + 4u);
    if (mode == EQ_MODE_SLOTS) { v.kind = 7; v.sub = r; v.row = s; v.rows = g.slots; return; }
    if (mode == (EQ_MODE_ITEMS | SORT_MODE) && r == 0 && SortView(v, items + SORT_CURSOR, items + SORT_NOW)) return;
    if (mode != EQ_MODE_ITEMS || r != 0) return;
    uint32_t last = u32(items + 0xCu), row = u32(items + 4u);
    int n = EqListLen(v, s);
    if (u32(items) != 0xCu || u32(items + 0x20u) != 0 || u32(items + 0x24u) != last || last >= g.entries || row > last) return;
    if (n < 0 || (n == 0 ? last != 0 : last != (uint32_t) n - 1u)) return;
    v.kind = 8; v.sub = s; v.row = n ? (int) row : -1; v.rows = n;
}
static int g_custGroup = -1;   // the slot group (0 Land, 1 Air) last named
// ---- Assist's screen (addendum 119) ----
// Cross on Assist shows the character's assist and its four attacks, one row each: the part
// object P (block+0xC04, with its working area at P+4, the word at P+0x850) keeps the row at
// P+0x5C4 (0 the assist, 1 and 2 its Bravery attacks, 3 and 4 its HP attacks, wrapping from 4 to
// 0) and the assist's fighter number at P+0x5B4, copied from block+0x2BFC as the screen opens.
// The attacks are 0x18-byte entries from P+0x678: +0 the name's number in the abilities' name
// file (-1 for none) and +0x14 the line of the info box in the labels file's table 0 (the
// assist's own, shorter than the fighter's: "[Mid] Fire machine gun."). Rows 1 and 2 are
// entries 0 and 1, rows 3 and 4 entries 4 and 5 (the code at 0x08AE3768 adds 2 past the
// Bravery attacks); entries 2 and 3 read -1. The assist's name and the "BRV
// ATTACK" and "HP ATTACK" headings are pictures; the name is the fighter's line in the world
// map's message file (table 2, 63 lines, the line from the fighter map above), found on the
// game's list of loaded message files at 0x09B48C60 (a count, then a handle and a word each 8
// bytes from +8). The help line under the screen is the help file's line 0x6A for every row.
// Measured on the disc with Laguna, Lightning's only assist: Cross, Triangle and Square did nothing.
static const uint32_t AS_ROW = 0x5C4u, AS_WHO = 0x5B4u, AS_WORK = 0x850u, AS_ATTACKS = 0x678u, AS_ATTACK_SIZE = 0x18u, AS_DESC = 0x14u;
static const uint32_t CUST_ASSIST = 0x2BFCu, MSG_STACK = 0x09B48C60u, MSG_STACK_MAX = 8u;
static const int AS_ROWS = 5, AS_HELP = 0x6A, WORLD_TABLES = 14, WORLD_NAMES = 2, WORLD_NAME_LINES = 63;
static void AddSentence(char* out, size_t cap, const char* text);
static void AssistView(CustView& v, uint32_t p)
{
    uint32_t row = u32(p + AS_ROW), who = u32(p + AS_WHO);
    if (u32(p + AS_WORK) != p + 4u || row >= (uint32_t) AS_ROWS || who != u32(v.b + CUST_ASSIST)) return;
    if (who == 0 || who >= (uint32_t) RES_FIGHTERS) return;
    v.p = p; v.kind = 9; v.row = (int) row; v.rows = AS_ROWS;
}
// The fighter's name from the world map's message file, if it is loaded.
static bool WorldFighterName(uint32_t f, char* out, size_t cap)
{
    uint32_t n = u32(MSG_STACK);
    if (n > MSG_STACK_MAX || f == 0 || f >= (uint32_t) RES_FIGHTERS) return false;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t h = u32(MSG_STACK + 8u + 8u * i), pk = PdmHeap(h) ? u32(h) : 0;
        if (!PdmHeap(pk)) continue;
        // Two layouts of the world map's message file are met: 14 tables with the fighter names at
        // table 2 (addendum 119), and 10 tables with them at table 1 (Scenario 000's field,
        // addendum 199). The line numbers are the same.
        uint32_t tabs = g_host->read16(g_host->ctx, pk + 0x0Au), names = 0;
        if (tabs == (uint32_t) WORLD_TABLES) names = (uint32_t) WORLD_NAMES;
        else if (tabs == 10u) names = 1u;
        else continue;
        uint32_t t = PakTable(h, names);
        if (!t || g_host->read16(g_host->ctx, t) != (uint32_t) WORLD_NAME_LINES) continue;
        size_t shown;
        return MsgLine(t, (int) u32(RES_FIGHTER_MAP + 4u * f), out, cap, &shown) && out[0];
    }
    return false;
}
// mode 0 a move, 1 arriving, 2 Where Am I, 3 arriving from the top list. "Laguna" on the
// assist's row, "BRV attack: Machine Gun. [Mid] Fire machine gun." on an attack's.
static bool AssistLine(const CustView& v, int mode, const char* part, char* out, size_t cap)
{
    char row[160], desc[400] = "", help[320] = "", pos[24] = "";
    size_t shown;
    if (v.row == 0) {
        if (!WorldFighterName(u32(v.p + AS_WHO), row, sizeof row)) return false;
    } else {
        uint32_t slot = (uint32_t) (v.row - 1) + (v.row > 2 ? 2u : 0u), e = v.p + AS_ATTACKS + AS_ATTACK_SIZE * slot;
        char name[96];
        if (!AbilName((int) u32(e), name, sizeof name)) return false;
        snprintf(row, sizeof row, "%s attack: %s", v.row > 2 ? "HP" : "BRV", name);
        if (!MsgLine(PakTable(u32(v.b + CUST_LABEL_FILE), 0u), (int) u32(e + AS_DESC), desc, sizeof desc, &shown)) desc[0] = 0;
    }
    if (mode != 0 && !MsgLine(PakTable(u32(v.b + CUST_HELP_FILE), 1u), AS_HELP, help, sizeof help, &shown)) help[0] = 0;
    if (mode == 2) snprintf(pos, sizeof pos, ", %d of %d", v.row + 1, v.rows);
    char head[128] = "";
    if (mode == 2) snprintf(head, sizeof head, "Customization, %s%s", part, v.row == 0 ? ": " : ", ");
    else if (mode == 3) snprintf(head, sizeof head, "%s. ", part);
    snprintf(out, cap, "%s%s%s", head, row, pos);
    AddSentence(out, cap, desc);
    AddSentence(out, cap, help);
    return true;
}
static CustView CustPart(uint32_t b, int top)
{
    CustView v = { 4, top, -1, -1, 0, b, 0 };
    if (top == 4) { AssistView(v, u32(b + CUST_PART_OBJ)); return v; }
    if (top < 0 || top >= 4) return v;
    uint32_t p = u32(b + CUST_PART_OBJ);
    const CustPartDef& d = kCustParts[top];
    if (!PdmHeap(p) || !CustCursorOk(p + d.cursor, 8u, d.rows)) return v;
    v.p = p;
    uint32_t mode = u32(p + d.mode) & ~CUST_MODE_NEW, box = b + CUST_BOX_CURSOR;
    if (PdmHeap(u32(b + CUST_BOX_TEXT)) && CustCursorOk(box, 9u, 2)) {
        v.kind = 3; v.row = (int) u32(box + 4u); v.rows = 2;
        v.sub = (mode & ~CUST_MODE_BOX) == 0 ? (int) u32(p + d.cursor + 4u) : -1;   // the row that asked
        return v;
    }
    if (mode == 0 || mode == CUST_MODE_CLOSE) { v.kind = 1; v.row = (int) u32(p + d.cursor + 4u); v.rows = d.rows; return v; }
    int r = (int) u32(p + d.cursor + 4u);
    if (top == 0 && mode == CUST_MODE_SUB && r < 2 && CustCursorOk(p + CUST_SUB_CURSOR, 8u, kCustSubRows[r])) {
        v.kind = 2; v.sub = r; v.row = (int) u32(p + CUST_SUB_CURSOR + 4u); v.rows = kCustSubRows[r];
    }
    if (top == 0) CustAbilityView(v, mode, r);
    if (top == 1 || top == 2) CustGearView(v, mode, r);
    return v;
}
static bool CustRowOn(const CustView& v)
{
    const CustPartDef& d = kCustParts[v.part];
    if (v.kind != 1 || !d.enabled) return true;
    return g_host->read8(g_host->ctx, v.p + d.enabled + (d.gate ? 0u : (uint32_t) v.row)) != 0;
}
// A part's own name. Inside a part the labels file is another one (two tables, without the top
// list's names), so the names are kept from the top list, with English ones until it is seen.
static char g_custNames[CUST_ROWS][96];
static const char* const kCustNames[CUST_ROWS] = { "Abilities", "Equipment", "Accessories", "Summons", "Assist", "Adjust Level", "Shop" };
static void CustKeepNames(uint32_t b)
{
    size_t shown;
    uint32_t t = PakTable(u32(b + CUST_LABEL_FILE), 3u);
    for (int i = 0; i < (int) CUST_ROWS; i++)
        if (!MsgLine(t, i, g_custNames[i], sizeof g_custNames[i], &shown)) g_custNames[i][0] = 0;
}
static bool CustTopLabel(uint32_t, int row, char* out, size_t cap)
{
    if (row < 0 || row >= (int) CUST_ROWS) return false;
    snprintf(out, cap, "%s", g_custNames[row][0] ? g_custNames[row] : kCustNames[row]);
    return true;
}
static bool CustHelpText(uint32_t b, char* out, size_t cap)
{
    size_t shown;
    int h = (int) g_host->read16(g_host->ctx, b + CUST_HELP);
    if (h == 0xFFFF || !MsgLine(PakTable(u32(b + CUST_HELP_FILE), 1u), h, out, cap, &shown)) out[0] = 0;
    return out[0] != 0;
}
static bool CustFixed(uint32_t b, int id, char* out, size_t cap)
{
    size_t shown;
    return id > 0 && MsgLine(PakTable(u32(b + CUST_HELP_FILE), 0u), id, out, cap, &shown);
}
// Adds a sentence to a line: after ". " unless the line already ends a sentence.
static void AddSentence(char* out, size_t cap, const char* text)
{
    if (!text || !text[0]) return;
    size_t n = strlen(out);
    const char* sep = n == 0 ? "" : strchr(".!?", out[n - 1]) ? " " : ". ";
    snprintf(out + n, n < cap ? cap - n : 0, "%s%s", sep, text);
}
// A text buffer the Equipment screen draws (UTF-16, up to 0x40 units), trimmed.
static void EqText(uint32_t a, char* out, size_t cap)
{
    size_t n = 0;
    out[0] = 0;
    for (uint32_t k = 0; k < 0x40u; k++) {
        uint32_t ch = g_host->read16(g_host->ctx, a + 2u * k);
        if (!ch) break;
        if (!ResPut(out, &n, cap, ch)) break;
    }
    while (n && out[n - 1] == ' ') n--;
    if (n < cap) out[n] = 0;
}
// A piece's name, kind and equip level, then its effects when the info box shows it.
// The info box's text of Accessories, from the game's message buffer (addendum 118).
static void AccText(char* out, size_t cap)
{
    size_t n = 0;
    out[0] = 0;
    for (uint32_t k = 0; k < ACC_TEXT_UNITS; k++) {
        uint32_t ch = g_host->read16(g_host->ctx, ACC_TEXT + 2u * k);
        if (!ch) break;
        if (ch == 0x10u) { k += 2; continue; }
        if (ch == 0x11u || ch == 0x1Eu) { k += 1; continue; }
        if (ch == '\n' && g_host->read16(g_host->ctx, ACC_TEXT + 2u * (k + 1u)) == 0x3000u) {   // a new line of its own
            while (n && out[n - 1] == ' ') n--;
            if (n && !strchr(".!?:", out[n - 1]) && n + 1 < cap) out[n++] = '.';
            if (n < cap) out[n] = 0;
            ch = ' ';
        }
        if (!ResPut(out, &n, cap, ch)) break;
    }
    while (n && out[n - 1] == ' ') n--;
    if (n < cap) out[n] = 0;
}
static bool EqPiece(const CustView& v, int id, char* name, size_t ncap, char* info, size_t icap)
{
    size_t n = 0;
    const GearPart& g = GP(v);
    if (!ResNamed(*g.names, id, name, &n, ncap)) return false;
    name[n < ncap ? n : ncap - 1] = 0;
    info[0] = 0;
    if (v.part == 2) {   // an accessory: its category, then the box's text once it is drawn
        uint32_t d = ResDef(kResItem, id);
        int cat = d ? (int) g_host->read8(g_host->ctx, d + ACC_CATEGORY) : 4;
        if (cat < 4) CustFixed(v.b, 0x25 + cat, info, icap);
        int rank = (int) g_host->read8(g_host->ctx, d + ACC_RANK);   // d is found: the name was read through it
        if (rank < 4) {
            size_t m = strlen(info);
            snprintf(info + m, m < icap ? icap - m : 0, "%s%s", m ? ", " : "", kAccRanks[rank]);
            if (info[0] >= 'a' && info[0] <= 'z') info[0] = (char) (info[0] - 'a' + 'A');   // with no category it opens the sentence
        }
        if ((int) g_host->read16(g_host->ctx, v.p + g.shown) == id && g_host->read16(g_host->ctx, v.p + g.redraw) == 0) {
            char fx[320];
            AccText(fx, sizeof fx);
            AddSentence(info, icap, fx);
        }
        return true;
    }
    uint32_t d = ResDef(kResGear, id);
    char kind[64] = "", lvl[64];
    int k = (int) g_host->read8(g_host->ctx, d + 0xDu), level = (int) g_host->read8(g_host->ctx, d + 0xEu);
    if (k < 31 && CustFixed(v.b, kGearKinds[k], kind, sizeof kind)) snprintf(info, icap, "%s", kind);
    if (!CustFixed(v.b, 0x57, lvl, sizeof lvl)) snprintf(lvl, sizeof lvl, "Equip Level");
    size_t m = strlen(info);
    snprintf(info + m, m < icap ? icap - m : 0, "%s%s %d", m ? ", " : "", lvl, level);
    if ((int) g_host->read16(g_host->ctx, v.p + EQ_SHOWN) == id) {
        char fx[160];
        EqText(v.p + EQ_EFFECTS, fx, sizeof fx);
        AddSentence(info, icap, fx);
    }
    return true;
}
// The item list's entry on the row: the one the info box shows when it is in the list (the box
// follows the row as drawn), else the list's entry at the row.
static uint32_t EqItemAt(const CustView& v)
{
    uint32_t l = EqList(v, v.sub);
    int shown = (int) g_host->read16(g_host->ctx, v.p + GP(v).shown);
    for (int i = 0; i < v.rows && shown != 0xFFFF; i++)
        if ((int) g_host->read16(g_host->ctx, l + 8u * (uint32_t) i) == shown) return l + 8u * (uint32_t) i;
    return l + 8u * (uint32_t) v.row;
}
// The piece on the row: the one in the slot, or the item list's entry; -1 elsewhere.
static int EqRowPiece(const CustView& v)
{
    if (v.kind == 7) return EqWorn(v, v.row);
    if (v.kind == 8 && v.rows > 0) return (int) g_host->read16(g_host->ctx, EqItemAt(v));
    if (v.kind == 10) return v.sub;   // the sort in use: Cross on the row reads it again
    return -1;
}
// Whether the info box has caught up with the row: on the disc P+0x95CC changes with the
// cursor and P+0x95F0 counts down from 2, the box's text drawn again when it reaches 0.
static bool EqSettled(const CustView& v)
{
    if (v.kind != 7 && v.kind != 8) return true;
    int id = EqRowPiece(v);
    if (g_host->read16(g_host->ctx, v.p + GP(v).redraw) != 0) return false;   // the box is still to be drawn
    return id < 0 || (int) g_host->read16(g_host->ctx, v.p + GP(v).shown) == id;
}
// A slot's name: Equipment's four by what they hold, Accessories' three by number.
static void EqSlotName(const CustView& v, int slot, char* out, size_t cap)
{
    if (v.part == 2) snprintf(out, cap, "Slot %d", slot + 1);
    else snprintf(out, cap, "%s", slot >= 0 && slot < 4 ? kEqSlots[slot] : "Slot");
}
// A slot row or an item row of Equipment or Accessories. mode as for CustViewLine.
static bool CustGearLine(const CustView& v, int mode, const char* part, char* out, size_t cap)
{
    char name[96], info[320], help[320], head[256] = "", pos[32] = "", row[256], slot[32];
    const GearPart& g = GP(v);
    CustHelpText(v.b, help, sizeof help);
    if (v.kind == 7) {
        int id = EqWorn(v, v.row), n = EqListLen(v, v.row);
        if (n < 0) return false;
        bool fresh = false;
        for (int i = 0; i < n && !fresh && v.part == 1; i++) fresh = g_host->read8(g_host->ctx, EqList(v, v.row) + 8u * (uint32_t) i + 4u) == 1;   // Accessories' slots show no tag
        if (id == 0xFFFF) { snprintf(name, sizeof name, "empty"); info[0] = 0; }
        else if (!EqPiece(v, id, name, sizeof name, info, sizeof info)) return false;
        char over[96];
        if (!CustFixed(v.b, kCustParts[v.part].labels[v.sub], over, sizeof over)) snprintf(over, sizeof over, v.sub ? "Unequip" : "Equip");
        if (mode == 2) { snprintf(head, sizeof head, "Customization, %s, %s: ", part, over); snprintf(pos, sizeof pos, ", %d of %d", v.row + 1, v.rows); }
        else if (mode != 0) snprintf(head, sizeof head, "%s. ", over);
        EqSlotName(v, v.row, slot, sizeof slot);
        snprintf(out, cap, "%s%s: %s%s%s", head, slot, name, fresh ? ", new items" : "", pos);
        AddSentence(out, cap, info);
        AddSentence(out, cap, help);
        if (mode == 2) {   // the stats panel: the totals
            char stats[256] = "", num[32];
            for (int k = 0; k < 6; k++) {
                EqText(v.p + g.stats + EQ_STAT_SIZE * (uint32_t) k, num, sizeof num);
                if (!num[0]) continue;
                size_t m = strlen(stats);
                snprintf(stats + m, sizeof stats - m, "%s%s %s", m ? ", " : "Stats: ", kOiStats[k], num);
            }
            AddSentence(out, cap, stats);
        }
        return true;
    }
    EqSlotName(v, v.sub, slot, sizeof slot);
    if (v.rows == 0) {
        snprintf(out, cap, "%s%s%s%s. No items to equip.", mode == 2 ? "Customization, " : "", mode == 2 ? part : "", mode == 2 ? ", " : "", slot);
        return true;
    }
    uint32_t e = EqItemAt(v);
    int id = (int) g_host->read16(g_host->ctx, e), count = (int) g_host->read16(g_host->ctx, e + 2u);
    if (!EqPiece(v, id, name, sizeof name, info, sizeof info)) return false;
    char worn[48] = "";
    if (EqWorn(v, v.sub) == id) snprintf(worn, sizeof worn, ", equipped");
    else for (int k = 0; k < g.slots && v.part == 2; k++)   // an accessory worn in another slot
        if (EqWorn(v, k) == id) { snprintf(worn, sizeof worn, ", in slot %d", k + 1); break; }
    snprintf(row, sizeof row, "%s x%d%s%s", name, count, g_host->read8(g_host->ctx, e + 4u) == 1 ? ", new" : "", worn);
    char change[256] = "";
    if ((int) g_host->read16(g_host->ctx, v.p + g.shown) == id) {   // what equipping it changes
        for (int k = 0; k < 6; k++) {
            char now[32], then[32];
            uint32_t a = v.p + g.stats + EQ_STAT_SIZE * (uint32_t) k;
            EqText(a, now, sizeof now); EqText(a + 0x80u, then, sizeof then);
            if (!now[0] || !then[0] || !strcmp(now, then)) continue;
            size_t m = strlen(change);
            snprintf(change + m, sizeof change - m, "%s%s %s to %s", m ? ", " : "", kOiStats[k], now, then);
        }
    }
    if (mode == 2) { snprintf(head, sizeof head, "Customization, %s, %s: ", part, slot); snprintf(pos, sizeof pos, ", %d of %d", v.row + 1, v.rows); }
    else if (mode != 0) {
        snprintf(head, sizeof head, "%s", slot);
        AddSentence(head, sizeof head, help);
        size_t m = strlen(head);
        snprintf(head + m, sizeof head - m, "%s ", strchr(".!?", head[m - 1]) ? "" : ".");
    }
    snprintf(out, cap, "%s%s%s", head, row, pos);
    AddSentence(out, cap, change);
    AddSentence(out, cap, info);
    return true;
}
// A slot row or a list row of Abilities (addendum 77). mode as for CustViewLine.
static bool CustAbilityLine(const CustView& v, int mode, const char* part, char* out, size_t cap)
{
    uint32_t x = AbilX(v.p);
    if (!x) return false;
    char kindName[96], help[320], row[640], head[512] = "", pos[32] = "";
    int sub = v.kind == 5 ? v.sub : v.sub < 4 ? v.sub / 2 : -1;
    int nameLine = v.sub == ABIL_ALL && v.kind == 6 ? 0x3C : sub >= 0 ? kCustSubs[0][sub] : kCustSubs[1][v.sub - 4];
    if (!CustFixed(v.b, nameLine, kindName, sizeof kindName)) return false;
    CustHelpText(v.b, help, sizeof help);
    AbilEntry e;
    if (v.kind == 5) {
        int group = v.row > 4 ? 1 : 0, r = AbilSlotEntry(v, x, v.sub, v.row, e);
        if (r < 0) return false;
        if (r == 0) snprintf(row, sizeof row, "Empty");
        else snprintf(row, sizeof row, "%s, %d CP", e.name, e.cp);
        const char* groupName = group ? "Air abilities" : "Land abilities";
        int slot = group ? v.row - 4 : v.row;
        if (mode == 2) {
            snprintf(head, sizeof head, "Customization, %s, %s slots, %s: ", part, kindName, groupName);
            snprintf(pos, sizeof pos, ", slot %d of 3", slot);
        } else if (mode != 0) {
            uint32_t used = u32(v.b + CUST_CP_USED), all = u32(v.b + CUST_CP_USED + 4u);
            char cp[48] = "";
            if (all && all < 10000u && used <= all) snprintf(cp, sizeof cp, ", CP %u of %u", used, all);
            snprintf(head, sizeof head, "%s slots%s. %s. ", kindName, cp, groupName);
        } else if (group != g_custGroup) snprintf(head, sizeof head, "%s. ", groupName);
        g_custGroup = group;
        snprintf(out, cap, "%s%s%s", head, row, pos);
        AddSentence(out, cap, help);
        if (r == 1) AddSentence(out, cap, e.desc);
        return true;
    }
    if (v.rows == 0) {
        snprintf(out, cap, "%s%s. No abilities to enable.", mode == 2 ? "Customization, Abilities, " : "", kindName);
        return true;
    }
    // The list shows only what fits the slot (Lightning's paradigms each have their own
    // attacks), so a row is read by the name drawn on it: the name's number per shown row is at
    // X+0xC94+8*row (0xFFFF for none), rows counted from the first shown, the cursor's +8.
    bool slotList = v.slot > 0;
    int shownRow = v.row - (int) u32(v.p + CUST_LIST_CURSOR + 0x10u);
    if (shownRow < 0 || shownRow >= 8) return false;
    int nameId = (int) g_host->read16(g_host->ctx, x + ABIL_LIST_NAMES + 8u * (uint32_t) shownRow);
    int k = v.sub, i = -1;
    if (nameId != 0xFFFF) {
        if (k != ABIL_ALL) i = AbilFind(v, x, k, nameId, e);
        else for (k = 0; k < ABIL_ALL && i < 0; k++) i = AbilFind(v, x, k, nameId, e);
        if (v.sub == ABIL_ALL) k--;
    }
    if (nameId == 0xFFFF) {
        if (!slotList || v.row != 0) return false;
        if (!CustFixed(v.b, 0x40, row, sizeof row)) snprintf(row, sizeof row, "Disable");
        e.desc[0] = 0;
    } else {
        if (i < 0) return false;
        bool mark = false;
        if (slotList) {
            AbilEntry here;
            mark = AbilSlotEntry(v, x, v.sub / 2, v.slot, here) == 1 && here.id == e.id;
        } else mark = AbilEnabled(x, k, i);
        snprintf(row, sizeof row, "%s, %d CP%s", e.name, e.cp, !mark ? "" : slotList ? ", in this slot" : k < 4 ? ", equipped" : ", enabled");
    }
    if (mode == 2) {
        snprintf(head, sizeof head, "Customization, %s, %s: ", part, kindName);
        snprintf(pos, sizeof pos, ", %d of %d", v.row + 1, v.rows);
    } else if (mode != 0) snprintf(head, sizeof head, "%s%s", help, help[0] ? " " : "");
    snprintf(out, cap, "%s%s%s", head, row, pos);
    if (i >= 0) AddSentence(out, cap, e.desc);
    return true;
}
// mode 0 a move, 1 arriving, 2 Where Am I, 3 arriving from the top list (names the part).
static bool CustViewLine(const CustView& v, int mode, char* out, size_t cap)
{
    char part[96], row[128], help[320], pos[24] = "", ask[160];
    if (!CustTopLabel(v.b, v.part, part, sizeof part)) return false;
    if (v.kind == 4) {
        snprintf(out, cap, mode == 2 ? "Customization, %s. This screen isn't read yet." : "%s. This screen isn't read yet.", part);
        return true;
    }
    if (v.kind == 9) {
        if (AssistLine(v, mode, part, out, cap)) return true;
        if (mode != 2) return false;   // a row not read stays silent; Where Am I says so
        snprintf(out, cap, "Customization, %s. This screen isn't read yet.", part);
        return true;
    }
    const CustPartDef& d = kCustParts[v.part];
    if (v.kind == 10) {
        if (!CustFixed(v.b, kSortLabels[v.part][v.row], row, sizeof row)) return false;
        CustHelpText(v.b, help, sizeof help);
        if (mode == 2) snprintf(pos, sizeof pos, ", %d of %d", v.row + 1, v.rows);
        char head[192] = "";
        if (mode == 2) snprintf(head, sizeof head, "Customization, %s, Sort: ", part);
        else if (mode != 0) snprintf(head, sizeof head, "Sort. ");
        snprintf(out, cap, "%s%s%s%s", head, row, v.row == v.sub ? ", current" : "", pos);
        AddSentence(out, cap, help);
        return true;
    }
    if (v.kind >= 5 && v.kind <= 8) {
        if (v.kind <= 6 ? CustAbilityLine(v, mode, part, out, cap) : CustGearLine(v, mode, part, out, cap)) return true;
        if (mode != 2) return false;   // a row not read stays silent; Where Am I says so
        snprintf(out, cap, "Customization, %s. This screen isn't read yet.", part);
        return true;
    }
    if (v.kind == 3) {
        const char* pick = v.row == 0 ? "Yes" : "No";
        if (v.sub < 0 || v.sub >= d.rows || !CustFixed(v.b, d.asks[v.sub], ask, sizeof ask)) snprintf(ask, sizeof ask, "Yes or No?");
        if (mode == 0) snprintf(out, cap, "%s", pick);
        else snprintf(out, cap, "%s%s %s.", mode == 2 ? "Customization. " : "", ask, pick);
        return true;
    }
    int id = v.kind == 1 ? d.labels[v.row] : kCustSubs[v.sub][v.row];
    if (!CustFixed(v.b, id, row, sizeof row)) return false;
    CustHelpText(v.b, help, sizeof help);
    bool on = CustRowOn(v);
    if (mode == 2) snprintf(pos, sizeof pos, ", %d of %d", v.row + 1, v.rows);
    char head[256] = "";
    if (mode == 2 && v.kind == 2) {
        char over[96];
        if (!CustFixed(v.b, d.labels[v.sub], over, sizeof over)) over[0] = 0;
        snprintf(head, sizeof head, "Customization, %s, %s: ", part, over);
    } else if (mode == 2) snprintf(head, sizeof head, "Customization, %s: ", part);
    else if (mode == 3 && v.kind == 1) snprintf(head, sizeof head, "%s. ", part);
    snprintf(out, cap, "%s%s%s%s%s%s", head, row, on ? "" : ", unavailable", pos, help[0] ? ". " : "", help);
    return true;
}
// The screen as one number, so a change of screen reads as an arrival.
static int CustViewKey(const CustView& v)
{
    if (v.kind == 3) return 100 + v.part;
    if (v.kind == 2) return 200 + v.part * 10 + v.sub;
    if (v.kind == 5) return 400 + v.sub;
    if (v.kind == 6) return 500 + v.sub * 10 + (v.slot > 0 ? 1 : 0);
    if (v.kind == 7) return 700 + v.part * 10 + v.sub;
    if (v.kind == 8) return 800 + v.part * 10 + v.sub;
    return 300 + v.kind * 10 + v.part;
}
// ---- Adjust Level (addendum 78) ----
// Cross on Adjust Level puts the block's state at 7 with the row (5) at block+0xB48, and the
// screen runs from the customization overlay's task (the word at 0x089D66BC): its +0x138 is the
// arena and +0x13C a work area W (W+0x920 holds W itself), whose +0x91C is the screen object;
// that object's first word D is its data. D+0x1A8 is the screen's state: 100 choosing the
// level, 200 the Yes/No box, 300 leaving. D+0x1D0 is the level to set less one (Left and
// Right, from 0 to D+0x1CC), D+0x1D4 the default level (Square sets it), D+0x1D8 the current
// level (Cross on it is refused). The box asks the help file's fixed line 0xB2 with D+0x1BC
// its cursor (0 Yes, 1 No, opening on No).
static const uint32_t CUST_PART_ROW = 0xB48u, LVL_TASK = 0x089D66BCu, LVL_ROW = 5u;
static const int LVL_PICK = 100, LVL_BOX = 200;
struct LevelView { int state, value, max, deflt, now, box; };
static bool LevelNow(uint32_t b, LevelView& lv)
{
    if (u32(b + CUST_STATE) != CUST_LEVEL || u32(b + CUST_PART_ROW) != LVL_ROW) return false;
    uint32_t t = u32(LVL_TASK);
    if (!PdmHeap(t) || u32(t + 0x138u) != b - 0x80u) return false;
    uint32_t w = u32(t + 0x13Cu);
    if (!PdmHeap(w) || u32(w + 0x920u) != w) return false;
    uint32_t o = u32(w + 0x91Cu);
    if (!PdmHeap(o)) return false;
    uint32_t d = u32(o);
    if (!PdmHeap(d)) return false;
    lv.state = (int) u32(d + 0x1A8u);
    lv.max = (int) u32(d + 0x1CCu); lv.value = (int) u32(d + 0x1D0u);
    lv.deflt = (int) u32(d + 0x1D4u); lv.now = (int) u32(d + 0x1D8u); lv.box = (int) u32(d + 0x1BCu);
    if (lv.state != LVL_PICK && lv.state != LVL_BOX) return false;
    if (lv.max < 0 || lv.max >= 100 || lv.value < 0 || lv.value > lv.max) return false;
    if (lv.deflt < 1 || lv.deflt > 100 || lv.now < 1 || lv.now > 100) return false;
    return lv.state != LVL_BOX || lv.box == 0 || lv.box == 1;
}
// The level to set, with the marks that matter: Cross on the current level does nothing.
static void LevelValue(const LevelView& lv, char* out, size_t cap)
{
    int v = lv.value + 1;
    bool cur = v == lv.now, def = v == lv.deflt;
    snprintf(out, cap, "%d%s", v, cur && def ? ", current and default level" : cur ? ", current level" : def ? ", default level" : "");
}
// mode 0 a change, 1 arriving, 2 Where Am I.
static bool LevelLine(uint32_t b, const LevelView& lv, int mode, char* out, size_t cap)
{
    char part[96], value[64], text[320];
    if (!CustTopLabel(b, (int) LVL_ROW, part, sizeof part)) return false;
    if (lv.state == LVL_BOX) {
        const char* pick = lv.box == 0 ? "Yes" : "No";
        if (mode == 0) { snprintf(out, cap, "%s", pick); return true; }
        if (!CustFixed(b, 0xB2, text, sizeof text)) snprintf(text, sizeof text, "Optimize equipment after level adjustment?");
        if (mode == 2) snprintf(out, cap, "Customization, %s. %s %s.", part, text, pick);
        else snprintf(out, cap, "%s %s.", text, pick);
        return true;
    }
    char change[64], help[160], dflt[96];
    LevelValue(lv, value, sizeof value);
    if (!CustFixed(b, 0xB1, change, sizeof change)) snprintf(change, sizeof change, "Change Lv");
    if (mode == 0) { snprintf(out, cap, "%s", value); return true; }
    if (mode == 2) {
        snprintf(out, cap, "Customization, %s: %s %s, of 1 to %d. Current level %d, default level %d.", part, change, value, lv.max + 1, lv.now, lv.deflt);
        return true;
    }
    if (!CustFixed(b, 0xB0, help, sizeof help)) help[0] = 0;
    if (!CustFixed(b, 0xAD, dflt, sizeof dflt)) dflt[0] = 0;
    snprintf(out, cap, "%s. %s %s.", part, change, value);
    AddSentence(out, cap, help);
    AddSentence(out, cap, dflt);
    size_t n = strlen(out);
    if (n && !strchr(".!?", out[n - 1])) snprintf(out + n, n < cap ? cap - n : 0, ".");
    return true;
}
static int g_lvlState = -1, g_lvlValue = -1, g_lvlBox = -1;
static void LevelFrame(uint32_t b)
{
    LevelView lv;
    char line[640];
    if (!LevelNow(b, lv)) return;
    if (lv.state != g_lvlState) {
        // Back from the box the level is read again, without the screen's name.
        int mode = g_lvlState == LVL_BOX && lv.state == LVL_PICK ? 0 : 1;
        g_lvlState = lv.state; g_lvlValue = lv.value; g_lvlBox = lv.box;
        if (mode == 0) {
            char change[64], value[64];
            if (!CustFixed(b, 0xB1, change, sizeof change)) snprintf(change, sizeof change, "Change Lv");
            LevelValue(lv, value, sizeof value);
            snprintf(line, sizeof line, "%s %s", change, value);
            SayGrouped(line, kGroupCust, oga::Priority::Normal);
        } else if (LevelLine(b, lv, 1, line, sizeof line)) SayGrouped(line, kGroupCust, oga::Priority::Normal);
        return;
    }
    bool moved = lv.state == LVL_PICK ? lv.value != g_lvlValue : lv.box != g_lvlBox;
    g_lvlValue = lv.value; g_lvlBox = lv.box;
    if (moved && LevelLine(b, lv, 0, line, sizeof line)) SayGrouped(line, kGroupCust, oga::Priority::Normal);
}
// ---- The Shop (Customization > Shop; addendum 145) ----
// Cross on Shop puts the block's state at 7 with the row (6) at block+0xB48, like Adjust Level.
// The shop's object S is the word at block+0x2C50: S+0x3DC its state (0 the Buy or Sell menu, 2
// a list, 390 the quantity box, 166 "Will you equip this now?", 198 "Gear equipped.", 1410 a
// trade's Yes or No), S+0x3FC the menu's cursor (tag 8, +4 0 Buy 1 Sell, +0xC 1), S+0x454 the
// list's cursor (tag 12, +4 the row, +0xC the last row, +0x10 the first row shown, 9 shown),
// S+0xB8 the category (0 weapons, 1 hand, 2 head, 3 body, 4 accessories, 5 other; S+0x42C the
// same), S+0x4C8 the trade box's cursor (tag 9, 0 Yes 1 No) and S-0x5C the quantity box (+0 the
// item, +4 the quantity, +8 the most, +0xC the price of one). S+0xC4 points 4 bytes into the
// shop's work area W: W+0xE72 holds the ids of the rows shown (0x12 apart, 0xFFFF after the
// last) and W+0x3264+0x3E80*category the category's stock, 0x14 a record: +0 the id, +3 flags
// (4 can't be bought now, 8 a trade), +4 the price (the selling price on Sell), +0xC how many
// are held; 0x7FFF ends it. Weapons and armor are gear (kResGear; the definition's s16s at
// +0x3C ATK, +0x3E DEF, +0x40 HP, +0x42 BRV are what the box shows, in the order HP BRV ATK
// DEF); accessories are items (kResItem), traded for the definition's materials (+0x2C, four
// bytes each: the id and how many, +0x38 how many kinds). The words are the help file's table 2
// (0 "Buy", 1 "Sell", 9 "Will you equip this now?", 10 "Gear equipped.", 16 "Accept this
// trade?") and the question along the bottom its table 1. Measured on the disc 2026-12-20
// (Chapter 2, Vaan, 1050 gil: a Knife bought, a Power Ring traded).
// The field's Moogle Shop (addendum 190): ctrl state 13. It is the SAME block and shop object as
// Customization's Shop (block = CUST_MENU + CUST_BLOCK, arena + 0x80), with the customization
// state word left at 0, and it is reached from the field's Moogle, not from Customization. Its
// prices are in KP, held at block + 0x2E94 (Customization's Shop spends gil): live, KP 7975 fell
// to 7315 when 11 Flametongue were bought at 60 KP. No Buy/Sell menu is shown: the shop opens on
// the list and its menu cursor stays on row 0; the quantity box, the equip question and the
// equipped note are the same states as Customization's Shop.
static const uint32_t SHOP_ROW = 6u, SHOP_OBJ = 0x2C50u, SHOP_STATE = 0x3DCu, SHOP_MENU = 0x3FCu, SHOP_LIST = 0x454u;
static const uint32_t FIELD_SHOP_STATE = 13u, SHOP_KP = 0x2E94u;
static const uint32_t SHOP_CAT = 0xB8u, SHOP_CAT2 = 0x42Cu, SHOP_TRADE = 0x4C8u, SHOP_WORK = 0xC4u, SHOP_QTY = 0x5Cu;
static const uint32_t SHOP_SHOWN = 0xE72u, SHOP_STOCK = 0x3264u, SHOP_STOCK_CAT = 0x3E80u, SHOP_REC = 0x14u;
static const int SHOP_SHOWN_ROWS = 9, SHOP_MAX = 800, SHOP_CATS = 6;
static const int SHOP_S_MENU = 0, SHOP_S_LIST = 2, SHOP_S_QTY = 390, SHOP_S_EQUIP = 166, SHOP_S_EQUIPPED = 198, SHOP_S_TRADE = 1410;
// The states measured on the 100% save (addendum 199): 10 is the Sort dialog (Triangle), 406 the
// "Sell anyway?" question for a piece that is equipped (its cursor at shop+0x49C), and 0x8002
// the "Can be equipped by:" popup (Square).
static const int SHOP_S_SORT = 10, SHOP_S_SELLQ = 406, SHOP_S_CHARS = 0x8002;
static const uint32_t SHOP_SORT_CURSOR = 0x49Cu, SHOP_SELLQ_CURSOR = 0x49Cu;
static const uint32_t SHOP_ITEMS_HAVE = 0x1E94u, SHOP_GEAR_HAVE = 0x147Cu;
static const int SHOP_ITEMS_MAX = 590, SHOP_GEAR_MAX = 640;
static const uint32_t SHOP_PREVIEW = 0x2C08u, SHOP_PREVIEW_AFTER = 0x2C64u;
static const char* const kShopCats[SHOP_CATS] = { "Weapons", "Hand", "Head", "Body", "Accessories", "Other" };
struct ShopView {
    uint32_t b, s, w, rec;
    int state, sell, menu, cat, row, rows, id, held, price, flags, qty, most, yes, gil, field;
    int sortHelp;   // the Sort dialog's help line index, -1 elsewhere
    bool chars;     // the "Can be equipped by:" popup
};
static int ShopU8(uint32_t a) { return g_host->read8(g_host->ctx, a); }
static bool ShopCursor(uint32_t c, uint32_t tag, int* row, int* last)
{
    if (u32(c) != tag) return false;
    *row = (int) u32(c + 4u); *last = (int) u32(c + 0xCu);
    return *row >= 0 && *last >= 0 && *row <= *last;
}
// The field Moogle Shop is open: ctrl state 13, with the customization block present and idle.
static uint32_t FieldShopBlock(void)
{
    uint32_t ctrl = u32(FIELD_CTRL_HOLDER);
    if (ctrl < 0x08800000u || ctrl >= 0x0A000000u || u32(ctrl + CTRL_STATE_OFF) != FIELD_SHOP_STATE) return 0;
    uint32_t m = u32(CUST_MENU);
    if (!PdmHeap(m)) return 0;
    uint32_t b = u32(m + CUST_BLOCK);
    if (!PdmHeap(b) || b != u32(CUST_ARENA) + 0x80u || u32(b + CUST_STATE) != 0u) return 0;
    return b;
}
static const char* ShopCur(const ShopView& v) { return v.field ? "KP" : "gil"; }
static const int FIELD_SHOP_CATS = 4;
static const char* const kFieldShopCats[FIELD_SHOP_CATS] = { "Equipment", "Accessories", "Summonstones", "Skills" };
static const uint32_t SKILL_RECORDS = 0x089D738Cu, SKILL_NAME_HANDLE = 0x09B4E838u, SKILL_DESC_HANDLE = 0x09B4E848u;
// A field Moogle Shop item's name line, and where it has one its description line, by category:
// gear and item definitions carry the name line at +2; a summonstone definition carries its name
// line at +4 and its help line (the help file's table 6) at +6; a skill's definition record
// (16 bytes, the item id at +0) has the name line in the low byte and the description line in the
// high byte of the word at +0xC. Live: skill id 3 -> Round Chain (line 2, desc 2), summon id
// 0x1c -> Asura (line 0x31, help 0x31), item id 0x60 -> Grounded (line 0x60), gear id 0x98 ->
// Flametongue (line 0x98).
static bool FieldItemLine(const ShopView& v, int id, int* line, int* desc)
{
    *line = -1; if (desc) *desc = -1;
    if (id < 0) return false;
    if (v.cat == 2) {
        uint32_t s = u32(RES_SUMMONS);
        if (!PdmHeap(s)) return false;
        uint32_t t = u32(s + 0x14u), cnt = RamPtr(t) ? u32(t + 4u) : 0u;
        if (cnt > 1024u) return false;
        for (uint32_t i = 0; i < cnt; i++) {
            uint32_t d = t + 8u + 0x58u * i;
            if ((int) g_host->read16(g_host->ctx, d) == id) {
                *line = (int) g_host->read16(g_host->ctx, d + 4u);
                if (desc) *desc = (int) g_host->read16(g_host->ctx, d + 6u);
                return true;
            }
        }
        return false;
    }
    if (v.cat == 3) {
        uint32_t r = u32(SKILL_RECORDS);
        if (!PdmHeap(r)) return false;
        for (int i = 0; i < 64; i++, r += 0x10u) {
            if ((int) g_host->read16(g_host->ctx, r) == id) {
                uint32_t w = g_host->read16(g_host->ctx, r + 0xCu);
                *line = (int) (w & 0xFFu);
                if (desc) *desc = (int) ((w >> 8) & 0xFFu);
                return true;
            }
        }
        return false;
    }
    if (v.cat == 0 || v.cat == 1) {
        uint32_t d = ResDef(v.cat == 0 ? kResGear : kResItem, id);
        if (!d) return false;
        *line = (int) s16(d + 2u);
        return true;
    }
    return false;
}
static bool ShopNow(uint32_t b, ShopView& v)
{
    // Customization's Shop: the block is on its level state with the Shop's row. The field Moogle
    // Shop: the customization block is idle and the field's shop screen is up.
    bool cust = u32(b + CUST_PART_ROW) == SHOP_ROW && u32(b + CUST_STATE) == CUST_LEVEL;
    bool field = FieldShopBlock() != 0 && b == FieldShopBlock();
    if (!cust && !field) return false;
    uint32_t s = u32(b + SHOP_OBJ);
    if (!PdmHeap(s)) return false;
    int last;
    v.b = b; v.s = s; v.w = 0; v.rec = 0; v.field = field ? 1 : 0;
    v.state = (int) u32(s + SHOP_STATE);
    if (!ShopCursor(s + SHOP_MENU, 8u, &v.menu, &last) || last != 1) return false;
    if (field && v.menu != 0) return false;   // only Buy is measured on the field shop
    v.sell = v.menu;
    v.cat = v.row = v.rows = v.id = v.held = v.price = v.flags = v.qty = v.most = v.yes = -1;
    v.sortHelp = -1; v.chars = false;
    v.gil = field ? (int) u32(b + SHOP_KP) : (int) u32(GIL_A);   // Customization updates the first copy only, so the pair disagrees here
    if ((uint32_t) v.gil > 99999999u) v.gil = -1;
    if (v.state == SHOP_S_MENU) return true;
    if (v.state == SHOP_S_SORT) {
        int h = (int) g_host->read16(g_host->ctx, b + CUST_HELP);
        if (h <= 0 || h == 0xFFFF) return false;
        v.sortHelp = h;
        return true;
    }
    if (v.state == SHOP_S_CHARS) {
        if (!PdmHeap(u32(s + SHOP_WORK) - 4u)) return false;
        v.chars = true;
        return true;
    }
    if (v.state != SHOP_S_LIST && v.state != SHOP_S_QTY && v.state != SHOP_S_EQUIP && v.state != SHOP_S_EQUIPPED && v.state != SHOP_S_TRADE && v.state != SHOP_S_SELLQ) return false;
    uint32_t w = u32(s + SHOP_WORK) - 4u, c = s + SHOP_LIST;
    if (!PdmHeap(w) || u32(s + SHOP_WORK + 4u) != w + 0x404u || u32(s + SHOP_WORK + 8u) != w + 0x884u) return false;
    v.w = w;
    v.cat = (int) u32(s + SHOP_CAT);
    if (v.cat < 0 || v.cat >= (field ? FIELD_SHOP_CATS : SHOP_CATS) || u32(s + SHOP_CAT2) != (uint32_t) v.cat) return false;
    int top = (int) u32(c + 0x10u);
    if (!ShopCursor(c, 12u, &v.row, &last) || last >= SHOP_MAX || top < 0 || top > v.row || v.row - top >= SHOP_SHOWN_ROWS) return false;
    int shownId = (int) g_host->read16(g_host->ctx, w + SHOP_SHOWN + 0x12u * (uint32_t) (v.row - top));
    if (shownId == 0xFFFF) {   // an empty category: one row, nothing on it
        if (v.row != 0 || last != 0 || v.state != SHOP_S_LIST) return false;
        v.rows = 0; v.id = -1;
        return true;
    }
    v.rows = last + 1;
    uint32_t r = w + SHOP_STOCK + SHOP_STOCK_CAT * (uint32_t) v.cat;
    if (!field) {
        v.id = shownId;
        for (int i = 0; i < SHOP_MAX && !v.rec; i++, r += SHOP_REC) {
            int id = (int) g_host->read16(g_host->ctx, r);
            if (id == 0x7FFF) break;
            if (id == v.id) v.rec = r;
        }
        if (!v.rec) {
            // The Other category's Extra Slot (its name line 0) has no stock record: the screen
            // shows it SOLD OUT (addendum 199).
            if (v.cat != 5) return false;
        }
    } else {
        // The field shop's shown list holds name-table lines (addendum 190): the row is the stock
        // record whose item has that name line.
        for (int i = 0; i < SHOP_MAX && !v.rec; i++, r += SHOP_REC) {
            int id = (int) g_host->read16(g_host->ctx, r);
            if (id == 0x7FFF) break;
            int nl = -1;
            if (!FieldItemLine(v, id, &nl, nullptr) || nl != shownId) continue;
            v.rec = r; v.id = id;
        }
        if (!v.rec) return false;
    }
    if (v.rec) {
        v.flags = ShopU8(v.rec + 3u);
        v.price = (int) u32(v.rec + 4u);
        v.held = ShopU8(v.rec + 0xCu);
        if (v.price < 0 || v.price > 999999) return false;
    } else {
        v.flags = 4; v.price = 0; v.held = 0;   // Other's Extra Slot: sold out
    }
    if (v.state == SHOP_S_QTY) {
        uint32_t q = s - SHOP_QTY;
        v.qty = (int) u32(q + 4u); v.most = (int) u32(q + 8u);
        if ((int) g_host->read16(g_host->ctx, q) != v.id || v.qty < 1 || v.most < v.qty || v.most > 999 || (int) u32(q + 0xCu) != v.price) return false;
    }
    if (v.state == SHOP_S_EQUIP && (!ShopCursor(b + CUST_BOX_CURSOR, 9u, &v.yes, &last) || last != 1)) return false;
    if (v.state == SHOP_S_TRADE && (!ShopCursor(s + SHOP_TRADE, 9u, &v.yes, &last) || last != 1)) return false;
    if (v.state == SHOP_S_SELLQ && (!ShopCursor(s + SHOP_SELLQ_CURSOR, 9u, &v.yes, &last) || last != 1)) return false;
    return true;
}
static bool ShopWord(const ShopView& v, uint32_t t, int line, char* out, size_t cap)
{
    size_t shown;
    return MsgLine(PakTable(u32(v.b + CUST_HELP_FILE), t), line, out, cap, &shown);
}
static bool ShopName(const ShopView& v, int id, char* out, size_t cap)
{
    size_t n = 0;
    if (v.field) {
        int line = -1;
        if (!FieldItemLine(v, id, &line, nullptr) || line < 0) return false;
        bool ok;
        if (v.cat == 2) {
            uint32_t s = u32(RES_SUMMONS);
            ok = PdmHeap(s) && ResPlain(s + 0x18u, line, out, &n, cap);
        } else if (v.cat == 3) ok = ResPlain(SKILL_NAME_HANDLE, line, out, &n, cap);
        else ok = ResPlain(v.cat == 0 ? kResGear.handle : kResItem.handle, line, out, &n, cap);
        if (!ok) return false;
        out[n < cap ? n : cap - 1] = 0;
        return true;
    }
    if (v.cat == 5) {   // the Other category: the shop pak's table 3, keyed by the shown id
        if (!ShopWord(v, 3u, id, out, cap) || !out[0]) return false;
        return true;
    }
    if (!ResNamed(v.cat == 4 ? kResItem : kResGear, id, out, &n, cap)) return false;
    out[n < cap ? n : cap - 1] = 0;
    return true;
}
// "HP +85, BRV -20, ATK +4, DEF +2", as the box shows them.
static void ShopStats(uint32_t d, char* out, size_t cap)
{
    static const char* const names[4] = { "HP", "BRV", "ATK", "DEF" };
    static const uint32_t at[4] = { 0x40u, 0x42u, 0x3Cu, 0x3Eu };
    size_t n = 0;
    out[0] = 0;
    for (int k = 0; k < 4; k++) {
        int x = s16(d + at[k]);
        if (!x) continue;
        n += (size_t) snprintf(out + n, n < cap ? cap - n : 0, "%s%s %+d", n ? ", " : "", names[k], x);
        if (n >= cap) { out[cap - 1] = 0; return; }
    }
}
// An accessory's box text, from the game's message buffer: "Basic Accessory. Damage +3%".
static void ShopAcc(char* out, size_t cap)
{
    size_t n = 0;
    bool breakPending = false;
    out[0] = 0;
    for (uint32_t k = 0; k < ACC_TEXT_UNITS; k++) {
        uint32_t ch = g_host->read16(g_host->ctx, ACC_TEXT + 2u * k);
        if (!ch) break;
        if (ch == 0x10u) { k += 2; continue; }
        if (ch == 0x11u || ch == 0x1Eu) { k += 1; continue; }
        if (ch == 0x1Bu) { breakPending = true; continue; }   // the text block ends here
        if (ch == '\n') {
            while (n && out[n - 1] == ' ') n--;
            // A bare newline is a wrapped line inside the box ("on the / ground"); a 0x1B before it
            // ends the section and starts a new sentence.
            if (n && (breakPending || strchr(".!?:", out[n - 1]))) {
                if (!strchr(".!?:", out[n - 1]) && n + 2 < cap) { out[n++] = '.'; out[n++] = ' '; }
            } else if (n && out[n - 1] != ' ' && n + 1 < cap) out[n++] = ' ';
            breakPending = false;
            continue;
        }
        if ((ch == '+' || ch == '-') && n && n + 1 < cap && isalpha((unsigned char) out[n - 1])) out[n++] = ' ';   // "Damage+3%"
        if (!ResPut(out, &n, cap, ch)) break;
    }
    while (n && out[n - 1] == ' ') n--;
    if (n < cap) out[n] = 0;
}
// How many of an item (or a piece of gear) the player holds: u16 id then u16 count whose low
// byte is held, the items at block+0x1E94 (590 entries, id 0 to 589) and the gear at
// block+0x147C (ids 37 on). Measured on the 100% save: item 431 held 10, gear 37 held 1.
static int ShopHeld(uint32_t b, int id, bool item)
{
    if (id < 0) return -1;
    if (item) {
        if (id >= SHOP_ITEMS_MAX) return -1;
        uint32_t e = b + SHOP_ITEMS_HAVE + 4u * (uint32_t) id;
        if ((int) g_host->read16(g_host->ctx, e) != id) return -1;
        return (int) (g_host->read16(g_host->ctx, e + 2u) & 0xFFu);
    }
    uint32_t t = b + SHOP_GEAR_HAVE;
    for (int i = 0; i < SHOP_GEAR_MAX; i++) {
        uint32_t e = t + 4u * (uint32_t) i;
        if ((int) g_host->read16(g_host->ctx, e) == id) return (int) (g_host->read16(g_host->ctx, e + 2u) & 0xFFu);
    }
    return -1;
}
// What a trade takes: "3 Flash's Desire (41 held) and 100 gil". The materials are four bytes each
// (id, count, 0 for a piece of gear or 1 for an item) -- at +0x2C for an item definition, with
// their number at +0x38, and at +0x50 for a gear definition, with their number at +0x5C
// (addendum 199: Chakram trades for 1 Boomerang, 1 Chocobo Powder and 22900 gil).
static void ShopTrade(const ShopView& v, char* out, size_t cap)
{
    size_t n = 0;
    int kinds = 0;
    uint32_t d = 0, mat = 0;
    out[0] = 0;
    if (v.field) {
        d = ResDef(kResItem, v.id); mat = 0x2Cu;
        kinds = d ? ShopU8(d + 0x38u) : 0;
    } else if (v.cat == 4) {
        d = ResDef(kResItem, v.id); mat = 0x2Cu;
        kinds = d ? ShopU8(d + 0x38u) : 0;
    } else {
        d = ResDef(kResGear, v.id); mat = 0x50u;
        kinds = d ? ShopU8(d + 0x5Cu) : 0;
    }
    for (int k = 0; k < kinds && k < 3; k++) {
        uint32_t e = d + mat + 4u * (uint32_t) k;
        int id = (int) g_host->read16(g_host->ctx, e), count = ShopU8(e + 2u);
        bool isItem = !v.field && ShopU8(e + 3u) != 0;
        char name[96];
        size_t m = 0;
        if (!ResNamed(isItem ? kResItem : kResGear, id, name, &m, sizeof name)) continue;
        name[m < sizeof name ? m : sizeof name - 1] = 0;
        int have = ShopHeld(v.b, id, isItem);
        if (have >= 0) n += (size_t) snprintf(out + n, n < cap ? cap - n : 0, "%s%d %s (%d held)", n ? ", " : "", count, name, have);
        else n += (size_t) snprintf(out + n, n < cap ? cap - n : 0, "%s%d %s", n ? ", " : "", count, name);
        if (n >= cap) { out[cap - 1] = 0; return; }
    }
    snprintf(out + n, n < cap ? cap - n : 0, "%s%d gil", n ? " and " : "", v.price);
}
// The status panel's preview: the character's stats now and with the row's piece (block+0x2C08 and
// +0x2C64, u32 each: HP, CP, BRV, LUK, ATK, DEF). Only the four gear categories show it, and only
// in Buy; the panel draws arrows only where the value moves. Live: Juji Shuriken 10049 to 10644
// (+595) on HP, 1154 to 1057 (-97) on BRV, 178 to 127 (-51) ATK, 181 to 179 (-2) DEF (addendum 199).
static void ShopPanel(const ShopView& v, char* out, size_t cap)
{
    static const char* const nm[4] = { "HP", "BRV", "ATK", "DEF" };
    static const uint32_t at[4] = { 0x00u, 0x10u, 0x18u, 0x1Cu };
    size_t n = 0;
    out[0] = 0;
    if (v.sell || v.field || v.cat < 0 || v.cat > 3) return;
    for (int k = 0; k < 4; k++) {
        int a = (int) u32(v.b + SHOP_PREVIEW + at[k]), b = (int) u32(v.b + SHOP_PREVIEW_AFTER + at[k]);
        if (a <= 0 || a > 999999 || b <= 0 || b > 999999) { out[0] = 0; return; }
        if (a == b) continue;
        n += (size_t) snprintf(out + n, n < cap ? cap - n : 0, "%s%s %d to %d (%+d)", n ? ", " : "", nm[k], a, b, b - a);
        if (n >= cap) { out[cap - 1] = 0; return; }
    }
}
// A row: "Knife, 500 gil, held 0. Dagger, Equip Level 1. ATK +2, DEF +2." With desc false the
// name, price and count alone.
static bool ShopRowLine(const ShopView& v, bool desc, bool where, char* out, size_t cap)
{
    char name[96], price[256], info[400] = "", pos[24] = "", note[48] = "";
    if (v.rows == 0) { snprintf(out, cap, "No items."); return true; }
    if (!ShopName(v, v.id, name, sizeof name)) return false;
    bool soldOut = v.cat == 5 && (v.flags & 4) && !v.sell;
    bool trade = !v.sell && !soldOut && (v.flags & 8);
    if (trade) { char t[240]; ShopTrade(v, t, sizeof t); snprintf(price, sizeof price, "trade %s", t); }
    else snprintf(price, sizeof price, "%d %s", v.price, ShopCur(v));
    if (!v.sell && !soldOut && (v.flags & 4)) snprintf(note, sizeof note, v.gil >= 0 && v.price > v.gil ? ", not enough %s" : trade ? ", not enough to trade" : ", unavailable", ShopCur(v));
    if (where) snprintf(pos, sizeof pos, ", %d of %d", v.row + 1, v.rows);
    if (soldOut) snprintf(out, cap, "%s, sold out%s", name, pos);
    else snprintf(out, cap, "%s, %s, held %d%s%s", name, price, v.held, note, pos);
    if (!desc) return true;
    if (v.cat == 5) {   // the Other category's description is the shop pak's table 4, keyed by the id
        if (!ShopWord(v, 4u, v.id, info, sizeof info)) info[0] = 0;
    } else if (v.field ? v.cat == 1 : v.cat == 4) ShopAcc(info, sizeof info);
    else if (v.field && v.cat == 3) {
        int nl = -1, dl = -1;
        size_t n = 0;
        if (FieldItemLine(v, v.id, &nl, &dl) && dl >= 0 && ResPlain(SKILL_DESC_HANDLE, dl, info, &n, sizeof info)) { info[n < sizeof info ? n : sizeof info - 1] = 0; }
    } else if (v.field && v.cat == 2) {
        int nl = -1, dl = -1;
        size_t shown;
        if (FieldItemLine(v, v.id, &nl, &dl) && dl >= 0) MsgLine(PakTable(u32(v.b + CUST_HELP_FILE), 6u), dl, info, sizeof info, &shown);
    } else {
        uint32_t d = ResDef(kResGear, v.id);
        char kind[64] = "", lvl[64], stats[128];
        int k = ShopU8(d + 0xDu), level = ShopU8(d + 0xEu);
        if (k < 31) CustFixed(v.b, kGearKinds[k], kind, sizeof kind);
        if (!CustFixed(v.b, 0x57, lvl, sizeof lvl)) snprintf(lvl, sizeof lvl, "Equip Level");
        snprintf(info, sizeof info, "%s%s%s %d", kind, kind[0] ? ", " : "", lvl, level);
        ShopStats(d, stats, sizeof stats);
        AddSentence(info, sizeof info, stats);
        // The gear box's effect line goes through the same message buffer as an accessory's
        // (measured: Chakram's "EX Force Absorption+3%"), addendum 199.
        if (v.cat <= 3) {
            char fx[400];
            ShopAcc(fx, sizeof fx);
            AddSentence(info, sizeof info, fx);
        }
    }
    AddSentence(out, cap, info);
    if (desc) {
        char pv[256];
        ShopPanel(v, pv, sizeof pv);
        AddSentence(out, cap, pv);
    }
    return true;
}
static void ShopTotal(const ShopView& v, char* out, size_t cap)
{
    int total = v.qty * v.price;
    const char* cur = ShopCur(v);
    if (v.gil < 0) snprintf(out, cap, "%d. Total %d %s.", v.qty, total, cur);
    else if (v.sell) snprintf(out, cap, "%d. Total %d %s, %d %s after.", v.qty, total, cur, v.gil + total, cur);
    else snprintf(out, cap, "%d. Total %d %s, %d %s left.", v.qty, total, cur, v.gil - total, cur);
}
// mode 0 a change, 1 arriving at the state, 2 Where Am I.
static bool ShopLine(const ShopView& v, int mode, bool fromBox, char* out, size_t cap)
{
    char word[160], help[320], row[1000], head[200] = "";
    const char* title = v.field ? "Moogle Shop" : "Customization, Shop";   // the field shop's own on-screen title
    const char* catn = v.field ? kFieldShopCats[v.cat] : kShopCats[v.cat];
    if (v.state == SHOP_S_MENU) {
        if (!ShopWord(v, 2u, v.menu, word, sizeof word)) return false;
        CustHelpText(v.b, help, sizeof help);
        if (mode == 2) snprintf(head, sizeof head, "%s: ", title);
        else if (mode == 1 && !fromBox) snprintf(head, sizeof head, "%s. ", v.field ? "Moogle Shop" : "Shop");
        snprintf(out, cap, "%s%s%s", head, word, mode == 2 ? (v.menu ? ", 2 of 2" : ", 1 of 2") : "");
        AddSentence(out, cap, help);
        if (mode == 2 && v.gil >= 0) { snprintf(word, sizeof word, "%d %s.", v.gil, ShopCur(v)); AddSentence(out, cap, word); }
        return true;
    }
    if (v.state == SHOP_S_SORT) {
        CustHelpText(v.b, help, sizeof help);
        if (!help[0]) return false;
        if (mode == 2) snprintf(out, cap, "%s, Sort: %s", title, help);
        else if (mode == 1 && !fromBox) snprintf(out, cap, "%sSort. %s", v.field ? "Moogle Shop. " : "", help);
        else snprintf(out, cap, "%s", help);
        return true;
    }
    if (v.state == SHOP_S_CHARS) {
        if (mode == 2) snprintf(out, cap, "%s, Can be equipped by: not read yet.", title);
        else if (mode == 1 && !fromBox) snprintf(out, cap, "%sCan be equipped by. This popup isn't read yet.", v.field ? "Moogle Shop. " : "");
        else return false;
        return true;
    }
    if (v.state == SHOP_S_LIST) {
        if (!ShopWord(v, 2u, v.sell, word, sizeof word)) snprintf(word, sizeof word, v.sell ? "Sell" : "Buy");
        if (!ShopRowLine(v, !fromBox, mode == 2, row, sizeof row)) return false;
        if (mode == 2) snprintf(out, cap, "%s, %s, %s: %s", title, word, catn, row);
        else if (mode == 1 && !fromBox) snprintf(out, cap, "%s%s, %s. %s", v.field ? "Moogle Shop. " : "", word, catn, row);
        else snprintf(out, cap, "%s", row);
        if ((mode == 2 || fromBox) && v.gil >= 0) { snprintf(word, sizeof word, "%d %s.", v.gil, ShopCur(v)); AddSentence(out, cap, word); }
        if (mode == 2) AddSentence(out, cap, "L and R change categories.");
        return true;
    }
    if (v.state == SHOP_S_QTY) {
        ShopTotal(v, row, sizeof row);
        if (mode == 0) { snprintf(out, cap, "%s", row); return true; }
        if (!CustHelpText(v.b, help, sizeof help)) snprintf(help, sizeof help, "How many?");
        char name[96];
        if (!ShopName(v, v.id, name, sizeof name)) return false;
        snprintf(out, cap, "%s", name);
        AddSentence(out, cap, help);
        AddSentence(out, cap, row);
        return true;
    }
    const char* pick = v.yes == 0 ? "Yes" : "No";
    if (v.state == SHOP_S_SELLQ) {
        char ask[200];
        if (!ShopWord(v, 2u, v.cat == 4 ? 7 : 6, ask, sizeof ask)) return false;
        if (mode == 0) { snprintf(out, cap, "%s", pick); return true; }
        snprintf(out, cap, "%s", ask);
        snprintf(word, sizeof word, "%s.", pick);
        AddSentence(out, cap, word);
        return true;
    }
    if (v.state == SHOP_S_EQUIPPED) {
        if (!ShopWord(v, 2u, 10, out, cap)) return false;
        AddSentence(out, cap, "Cross to close.");
        return true;
    }
    if (mode == 0) { snprintf(out, cap, "%s", pick); return true; }
    if (v.state == SHOP_S_EQUIP) {
        if (!ShopWord(v, 2u, 9, out, cap)) return false;
    } else {
        char name[96], t[200];
        if (!ShopWord(v, 2u, 16, out, cap) || !ShopName(v, v.id, name, sizeof name)) return false;
        ShopTrade(v, t, sizeof t);
        snprintf(row, sizeof row, "%s for %s.", name, t);
        AddSentence(out, cap, row);
    }
    snprintf(word, sizeof word, "%s.", pick);
    AddSentence(out, cap, word);
    return true;
}
// A change waits SHOP_SETTLE frames before it is said: the screens pass through other states
// for a frame or two, and the box's text follows the row a frame late.
static const int SHOP_SETTLE = 6;
static int g_shopKey = -1, g_shopWait = 0, g_shopState = -1, g_shopCat = -1, g_shopMenu = -1, g_shopRow = -1, g_shopId = -1;
static void ShopReset(void) { g_shopKey = -1; g_shopWait = 0; g_shopState = -1; g_shopCat = -1; g_shopMenu = -1; g_shopRow = -1; g_shopId = -1; }
static int ShopKey(const ShopView& v)
{
    return ((((((v.state * 7 + v.menu) * 7 + v.cat + 1) * 1009 + v.row + 1) * 4099 + v.id + 1) * 31 + (v.qty + 1)) * 3 + v.yes + 1) * 131 + v.sortHelp + 1;
}
static void ShopFrame(uint32_t b)
{
    ShopView v;
    if (!ShopNow(b, v)) { g_shopKey = -2; return; }
    int key = ShopKey(v);
    if (key != g_shopKey) { g_shopKey = key; g_shopWait = SHOP_SETTLE; return; }
    if (g_shopWait == 0 || --g_shopWait > 0) return;
    char line[1400];
    int mode = 1;
    bool fromBox = false;
    if (g_shopState >= 0 && v.state == g_shopState) mode = 0;
    else if (g_shopState >= 0) {
        fromBox = g_shopState != SHOP_S_MENU && v.state == SHOP_S_LIST;   // back on the list from a box
        if (g_shopState != SHOP_S_MENU && v.state == SHOP_S_MENU) fromBox = true;   // back on the menu: its row alone
        mode = 1;
    }
    if (v.state == SHOP_S_LIST && g_shopState == SHOP_S_LIST && v.cat != g_shopCat) {
        char row[1000];
        if (!ShopRowLine(v, true, false, row, sizeof row)) return;
        snprintf(line, sizeof line, "%s. %s", v.field ? kFieldShopCats[v.cat] : kShopCats[v.cat], row);
        SayGrouped(line, kGroupCust, oga::Priority::Normal);
    } else if (ShopLine(v, mode, fromBox, line, sizeof line)) SayGrouped(line, kGroupCust, oga::Priority::Normal);
    else return;   // not said: the next state is weighed against the last one said
    g_shopState = v.state; g_shopCat = v.cat; g_shopMenu = v.menu; g_shopRow = v.row; g_shopId = v.id;
}
// ---- Customization's character select (addendum 199) ----
// Triangle on the field opens a short list of the party to customize: block state 9 with its part
// row at 0xB48 reading 14, its object P at block+0xC04, P+0x63C 1, the part's work area at
// P+0x67C == P+4, the row at P+0x658, the count (1 to 5) at P+0x660 and the fighter numbers at
// P+0x664, four bytes each. Names are the world map's fighter names. Triangle customizes,
// Square opens the Player Select party editor, Circle leaves.
static const uint32_t CS_STATE = 0x63Cu, CS_WORK = 0x67Cu, CS_ROW = 0x658u, CS_COUNT = 0x660u, CS_IDS = 0x664u;
static const uint32_t CS_PART_ROW = 14u;
static const int CS_MAX = 5;
struct CsView { uint32_t b, p, ids[CS_MAX]; int row, rows; };
static bool CsNow(CsView* v)
{
    uint32_t m = u32(CUST_MENU);
    if (!PdmHeap(m)) return false;
    uint32_t b = u32(m + CUST_BLOCK);
    if (!PdmHeap(b) || u32(b + CUST_STATE) != CUST_PART || u32(b + CUST_PART_ROW) != CS_PART_ROW) return false;
    uint32_t p = u32(b + CUST_PART_OBJ);
    if (!PdmHeap(p) || u32(p + CS_STATE) != 1u || u32(p + CS_WORK) != p + 4u) return false;
    int rows = (int) u32(p + CS_COUNT), row = (int) u32(p + CS_ROW);
    if (rows < 1 || rows > CS_MAX || row < 0 || row >= rows) return false;
    for (int i = 0; i < rows; i++) {
        int id = (int) u32(p + CS_IDS + 4u * (uint32_t) i);
        if (id < 1 || id >= RES_FIGHTERS) return false;
        v->ids[i] = (uint32_t) id;
    }
    v->b = b; v->p = p; v->row = row; v->rows = rows;
    return true;
}
static bool CsLine(const CsView& v, bool arrive, bool where, char* out, size_t cap)
{
    char name[64], pos[24] = "";
    if (!WorldFighterName(v.ids[v.row], name, sizeof name)) return false;
    if (where) snprintf(pos, sizeof pos, ", %d of %d", v.row + 1, v.rows);
    if (where) snprintf(out, cap, "Customization character select: %s%s.", name, pos);
    else snprintf(out, cap, "%s%s%s", arrive ? "Customization. Select a character to customize. " : "", name, pos);
    return true;
}
static int g_csKey = -1;
static void CsFrame(void)
{
    CsView v;
    if (!CsNow(&v)) { g_csKey = -1; return; }
    int key = v.row * 64 + v.rows;
    if (key == g_csKey) return;
    int prev = g_csKey;
    g_csKey = key;
    char line[256];
    if (CsLine(v, prev < 0, false, line, sizeof line)) SayGrouped(line, kGroupCust, oga::Priority::Normal);
}
static bool SayCust(bool where, oga::Priority pri)
{
    char line[1200];
    uint32_t fb = FieldShopBlock();
    if (fb) {   // the field Moogle Shop (addendum 190)
        ShopView sv;
        if (ShopNow(fb, sv) && ShopLine(sv, where ? 2 : 1, false, line, sizeof line)) { SayGrouped(line, kGroupCust, pri); return true; }
        SayGrouped("Moogle Shop. This screen isn't read yet.", kGroupCust, pri);
        return true;
    }
    CsView cs;
    if (CsNow(&cs)) {
        if (!CsLine(cs, false, true, line, sizeof line)) return false;
        SayGrouped(line, kGroupCust, pri);
        return true;
    }
    uint32_t b;
    int row = -1, k = CustNow(&b, &row);
    if (k == 1 && CustIntroLine(b, line, sizeof line)) { SayGrouped(line, kGroupCust, pri); return true; }
    CmView m;
    if (k == 6 && CmNow(b, m) && CmLine(b, m, where ? 2 : 1, line, sizeof line)) { SayGrouped(line, kGroupCust, pri); return true; }
    if (k == 5) {
        int entry, step;
        char banner[320];
        if (BnShowing(b, &entry, &step) && BnLine(b, entry, step, banner, sizeof banner)) snprintf(line, sizeof line, "Customization. %s", banner);
        else snprintf(line, sizeof line, "Customization.");
        SayGrouped(line, kGroupCust, pri);
        return true;
    }
    if (k == 2 && CustRowLine(b, row, where, where, line, sizeof line)) { SayGrouped(line, kGroupCust, pri); return true; }
    if (k == 3 && CustViewLine(CustPart(b, row), where ? 2 : 1, line, sizeof line)) { SayGrouped(line, kGroupCust, pri); return true; }
    if (k == 4) {
        LevelView lv;
        char part[96];
        if (LevelNow(b, lv) && LevelLine(b, lv, where ? 2 : 1, line, sizeof line)) { SayGrouped(line, kGroupCust, pri); return true; }
        ShopView sv;
        if (ShopNow(b, sv) && ShopLine(sv, where ? 2 : 1, false, line, sizeof line)) { SayGrouped(line, kGroupCust, pri); return true; }
        // Another of the list's screens (the Shop takes the same state): named, not read.
        if (where && CustTopLabel(b, (int) u32(b + CUST_PART_ROW), part, sizeof part)) {
            snprintf(line, sizeof line, "Customization, %s. This screen isn't read yet.", part);
            SayGrouped(line, kGroupCust, pri);
            return true;
        }
    }
    return false;
}
// A part's screens settle over a few frames on the disc: opening one shows the old help line
// (or none) for a frame or two, and the mode word passes through other bits. An arrival inside
// a part waits for a new help line (up to CUST_SETTLE frames), and a screen not read yet has
// to hold for CUST_SETTLE_DEEP frames before it is named.
static const int CUST_SETTLE = 8, CUST_SETTLE_DEEP = 20;
static bool CustHelped(int kind) { return kind == 1 || kind == 2 || (kind >= 5 && kind <= 8) || kind == 10; }
static const int CUST_HOLD = 4;
static int g_custPara = -1, g_custParaWait = 0;   // the paradigm on Abilities' slots, -1 elsewhere
static int CustParadigm(const CustView& v)
{
    uint32_t x = v.kind == 5 ? AbilX(v.p) : 0;
    uint32_t pd = x ? u32(x + ABIL_PARADIGM) : 0xFFFFFFFFu;
    return pd < 3u ? (int) pd : -1;
}
static int g_custHold = 0, g_custTries = 0;
static const int CUST_TRIES = 10;   // how many times a row waits two frames for Equipment's info box
static int g_custReal = 0;          // the kind of screen inside a part last read on arriving
static int g_custPiece = -1;        // the piece on Equipment's row, so a change on the same row is read
static int g_custKey = -1, g_custPend = 0, g_custHelp0 = -1, g_custArrive = 1, g_custLastHelp = -1, g_custKind = 0;
static bool g_custSpoke = false;   // a line inside this visit to a part was spoken
static const int FIELD_SHOP_REFUSE = 120;
static int g_fshopWait = 0;        // frames the field Moogle Shop has been up without being read
static bool g_fshopTold = false;   // its "not read yet" line was spoken on this visit
static bool g_fshopManual = false; // the field shop's Help Manual was open over it
static int g_fshopManWait = 0;     // frames since the field shop's manual could not be read
static void CustFrame(void)
{
    CsFrame();   // the character select is its own screen: no list block is up
    uint32_t fb = FieldShopBlock();
    if (fb) {   // the field Moogle Shop (addendum 190): no customization screen is up
        // The Shop manual (the block at MAN_BLOCK with the help file's handle) can be over the
        // shop: don't read shop frames under it, and read the list again when it closes. A topic
        // opening passes through unreadable states for a frame or two, so only a run of frames
        // without the manual counts as closing it.
        ManView mv;
        if (ManualView(&mv)) { g_fshopManual = true; g_fshopManWait = 0; g_shopKey = -2; return; }
        if (g_fshopManual) {
            if (g_fshopManWait < 15) { g_fshopManWait++; g_shopKey = -2; return; }
            g_fshopManual = false; g_fshopManWait = 0; ShopReset();   // back on the list: said again
        }
        ShopView sv;
        if (ShopNow(fb, sv)) { g_fshopWait = 0; g_fshopTold = false; ShopFrame(fb); }
        // The shop passes through a closing state (386) for a few frames after a box; a screen that
        // still cannot be read after two seconds is named once rather than left silent.
        else if (++g_fshopWait >= FIELD_SHOP_REFUSE && !g_fshopTold) {
            g_fshopTold = true; g_shopKey = -2;
            SayGrouped("Moogle Shop. This screen isn't read yet.", kGroupCust, oga::Priority::Normal);
        }
        return;
    }
    g_fshopWait = 0; g_fshopTold = false;
    uint32_t b;
    int row = -1, k = CustNow(&b, &row);
    if (k == 4) {
        // Adjust Level keeps its own state; back on the list it reads as an arrival.
        LevelFrame(b);
        ShopFrame(b);
        g_custSaid = 4; g_custKey = 4;
        return;
    }
    if (k == 5) {
        // The banners come first; whatever is under them is read as an arrival afterwards.
        CustBannerFrame(b);
        g_custSaid = 5; g_custKey = 5;
        return;
    }
    if (k == 6) {
        // The manual keeps its own place; closing it reads the screen under it as an arrival.
        CmFrame(b);
        g_custSaid = 6; g_custKey = 6; g_custKind = 0;
        return;
    }
    g_cmKey = -1;
    g_bnKey = -1;
    g_lvlState = -1;
    ShopReset();
    CustView v = { 0, -1, -1, -1, 0, b, 0 };
    if (k == 3) v = CustPart(b, row);
    int key = k == 3 ? CustViewKey(v) : k == 1 ? 1 + 256 * GuideKey(b) : k;
    if (k == 1 || k == 2) CustKeepNames(b);
    int vrow = k == 3 ? v.row : row;
    bool helped = k == 2 || (k == 3 && CustHelped(v.kind));
    int h = helped ? (int) g_host->read16(g_host->ctx, b + CUST_HELP) : -1;
    char line[1200];
    int lastHelp = g_custLastHelp, lastKind = g_custKind;
    g_custLastHelp = b ? (int) g_host->read16(g_host->ctx, b + CUST_HELP) : -1;
    g_custKind = k == 3 ? v.kind : 0;
    int realKind = g_custReal;   // the last screen whose arrival was read
    if (k != g_custSaid || key != g_custKey) {
        if (g_custSaid != 3) { g_custArrive = 3; g_custSpoke = false; }
        else if (g_custSpoke) g_custArrive = 1;
        g_custSaid = k; g_custKey = key; g_custRow = vrow; g_custWait = 0; g_custHelp = h;
        g_custHelp0 = lastHelp;
        // Back from a Yes/No box the row's help line stays as it was: no wait.
        g_custPend = k != 3 ? 0 : v.kind == 4 ? CUST_SETTLE_DEEP - 1 : CustHelped(v.kind) && lastKind != 3 ? CUST_SETTLE - 1 : 0;
        if (g_custPend && CustHelped(v.kind) && h != 0xFFFF && h != lastHelp) g_custPend = 0;   // its own help line is up
        g_custGroup = -1;
        g_custPara = CustParadigm(v); g_custParaWait = 0;
        // Opening Abilities' slots or a list rewrites the enabled abilities a frame or two after
        // the help line changes on the disc: their first line holds CUST_HOLD frames more.
        g_custHold = k == 3 && v.kind >= 5 && v.kind <= 8 ? CUST_HOLD : 0;
        g_custTries = 0; g_custPiece = k == 3 ? EqRowPiece(v) : -1;
        if (k == 3 && v.kind == 7 && realKind == 8) g_custArrive = 0;   // back from a slot's list: the slot alone
        if (g_custPend == 0 && g_custHold) { g_custPend = -1; return; }
        if (g_custPend == 0) {
            if (k == 1 && CustIntroLine(b, line, sizeof line)) SayGrouped(line, kGroupCust, oga::Priority::Normal);
            if (k == 2 && CustRowLine(b, row, true, false, line, sizeof line)) SayGrouped(line, kGroupCust, oga::Priority::Normal);
            if (k == 3 && CustViewLine(v, g_custArrive, line, sizeof line)) {
                SayGrouped(line, kGroupCust, oga::Priority::Normal);
                g_custSpoke = true; g_custReal = v.kind;
                g_promptQueued = v.kind == 3;   // the box's question rides on this line
            }
        }
        return;
    }
    // Unequipping a piece, or sorting a list, changes the row under the cursor: read it again.
    int piece = k == 3 ? EqRowPiece(v) : -1;
    bool pieceMoved = piece != g_custPiece && vrow == g_custRow && g_custPiece >= 0 && piece >= 0;
    g_custPiece = piece;
    if (g_custPend > 0) {
        if (--g_custPend > 0 && (v.kind == 4 || h == 0xFFFF || h == g_custHelp0)) return;
        g_custPend = g_custHold ? -1 : 0;
        if (g_custPend) return;
        g_custRow = vrow; g_custHelp = h;
        if (CustViewLine(v, g_custArrive, line, sizeof line)) { SayGrouped(line, kGroupCust, oga::Priority::Normal); g_custSpoke = true; g_custReal = v.kind; }
        return;
    }
    if (g_custPend < 0) {
        if (--g_custHold > 0) return;
        if (k == 3 && !EqSettled(v) && g_custTries < CUST_TRIES) { g_custTries++; g_custHold = 2; return; }
        g_custPend = 0; g_custHold = 0; g_custTries = 0;
        g_custRow = vrow; g_custHelp = h;
        if (CustViewLine(v, g_custArrive, line, sizeof line)) { SayGrouped(line, kGroupCust, oga::Priority::Normal); g_custSpoke = true; g_custReal = v.kind; }
        return;
    }
    if (k == 3 && v.kind == 9) {   // Assist's rows have no help line of their own: read at once
        if (vrow == g_custRow) return;
        g_custRow = vrow;
        if (CustViewLine(v, 0, line, sizeof line)) SayGrouped(line, kGroupCust, oga::Priority::Normal);
        return;
    }
    if (k == 3 && v.kind == 3) {
        g_custRow = vrow;
        if (CustViewLine(v, KeepPrompt() ? 1 : 0, line, sizeof line)) SayGrouped(line, kGroupCust, oga::Priority::Normal);
        return;
    }
    // Triangle on the slots of Lightning, whose attacks go with her paradigms, shows the next
    // paradigm's slots (the paradigm is X+0x1214, its name the help file's line 0xA8 on).
    // The cursor goes back to the first slot and the names are drawn again over a few frames,
    // so the paradigm's line holds CUST_HOLD frames.
    int para = CustParadigm(v);
    if (para != g_custPara) {
        bool told = g_custPara >= 0 && para >= 0;
        g_custPara = para;
        g_custParaWait = told ? CUST_HOLD : 0;
        if (told) return;
    }
    if (g_custParaWait > 0) {
        if (--g_custParaWait > 0) return;
        char name[96], row[1100];
        g_custGroup = -1; g_custRow = vrow; g_custHelp = h; g_custWait = 0;
        if (CustFixed(b, 0xA8 + para, name, sizeof name) && CustViewLine(v, 0, row, sizeof row)) {
            snprintf(line, sizeof line, "%s. %s", name, row);
            SayGrouped(line, kGroupCust, oga::Priority::Normal);
        }
        return;
    }
    if (!helped) return;
    if (pieceMoved && vrow == g_custRow) g_custWait = 1;
    // A wrap from the last row to the first set the help line a frame after the cursor on the
    // disc: a new row waits up to CUST_HELP_WAIT frames for its own help line.
    if (vrow != g_custRow) { g_custRow = vrow; g_custWait = CUST_HELP_WAIT; g_custTries = 0; if (h == g_custHelp) return; }
    else if (h == g_custHelp && (g_custWait <= 0 || --g_custWait > 0)) return;
    g_custHelp = h; g_custWait = 0;
    // Equipment's info box is drawn a frame or two after its cursor: a row waits for it.
    if (k == 3 && !EqSettled(v) && g_custTries < CUST_TRIES) { g_custTries++; g_custWait = 2; return; }
    g_custTries = 0;
    if (k == 2 && CustRowLine(b, row, false, false, line, sizeof line)) SayGrouped(line, kGroupCust, oga::Priority::Normal);
    if (k == 3 && CustViewLine(v, 0, line, sizeof line)) SayGrouped(line, kGroupCust, oga::Priority::Normal);
}
static void CustReset(void) { g_lvlState = -1; g_lvlValue = -1; g_lvlBox = -1; g_custSaid = -1; g_custRow = -1; g_custHelp = -1; g_custWait = 0; g_custKey = -1; g_custPend = 0; g_custHelp0 = -1; g_custArrive = 1; g_custSpoke = false; g_custLastHelp = -1; g_custKind = 0; g_custGroup = -1; g_custHold = 0; g_custTries = 0; g_custPiece = -1; g_custReal = 0; g_custPara = -1; g_custParaWait = 0; g_bnKey = -1; g_cmKey = -1; g_fshopWait = 0; g_fshopTold = false; g_fshopManual = false; g_fshopManWait = 0; memset(g_custNames, 0, sizeof g_custNames); }

// The fight's own name for a fighter, from its model at +0x4CC (addendum 102's code table) and,
// for a side the battle setup marks as a manikin (its enemy record's byte +3 clear, addendum 98),
// the manikin line of the VS names map. Empty when the model or the names table can't be read.
static void FighterName(uint32_t f, int side, char* out, size_t cap)
{
    out[0] = 0;
    if (!PdmHeap(f)) return;
    char m[2 + AS_CODE_LEN + 3];   // "p_", the code, then the end or "_a" and the end
    for (uint32_t i = 0; i < sizeof m; i++) m[i] = (char) g_host->read8(g_host->ctx, f + AS_MODEL + i);
    if (m[0] != 'p' || m[1] != '_') return;
    for (uint32_t i = 2; i < 2 + AS_CODE_LEN; i++) if (!m[i]) return;
    if (!(m[2 + AS_CODE_LEN] == 0 || (m[2 + AS_CODE_LEN] == '_' && m[2 + AS_CODE_LEN + 1] == 'a' && m[2 + AS_CODE_LEN + 2] == 0))) return;
    uint32_t root = u32(RES_ROOT);
    if (!PdmHeap(root)) return;
    uint32_t fnum = 0;
    for (uint32_t k = 1; k < (uint32_t) RES_FIGHTERS; k++) {
        uint32_t e = AS_CODES + 8u * k, i = 0;
        while (i < AS_CODE_LEN && (char) g_host->read8(g_host->ctx, e + i) == m[2 + i]) i++;
        if (i == AS_CODE_LEN && g_host->read8(g_host->ctx, e + AS_CODE_LEN) == 0) { fnum = k; break; }
    }
    if (!fnum) return;
    int32_t line = (int32_t) u32(RES_FIGHTER_MAP + 4u * fnum);
    uint32_t g = VS_SETUP + VS_SIDE * (uint32_t) side;
    int16_t key = s16(g + VS_SIDE_ENEMY);
    if (key >= 0 && (int) g_host->read8(g_host->ctx, g) == (int) fnum) {
        uint32_t e = VsLookup(VS_ENEMIES, VS_ENEMY_SIZE, key, true, 4096u);
        if (e && g_host->read8(g_host->ctx, e + 3u) == 0) line = (int32_t) g_host->read16(g_host->ctx, VS_NAME_LINES + 8u * fnum + 4u);
    }

    if (line < 0) return;
    char name[64];
    size_t n = 0;
    if (!ResPlain(root + RES_NAMES, line, name, &n, sizeof name) || !n) return;
    name[n] = 0;
    snprintf(out, cap, "%s", name);
}

static bool SayBattleStatus(void)
{
    BattleHud b;
    if (!BattleLive(&b)) return false;
    char shown[MSG_TEXT_MAX * 2];
    MsgShown(shown, sizeof shown);
    char pdm[64];
    PdmShown(pdm, sizeof pdm);
    uint32_t own, foe;
    PdmFighters(&own, &foe);
    char exo[48], exf[48];
    ExPart(own, b.ownHP, exo, sizeof exo);
    ExPart(foe, b.foeHP, exf, sizeof exf);
    char aso[48], asf[48];
    AsPart(own, b.ownHP, aso, sizeof aso);
    AsPart(foe, b.foeHP, asf, sizeof asf);
    char wpn[64];
    WpnShown(wpn, sizeof wpn);
    char cec[56];
    CecShown(cec, sizeof cec);
    char ownName[64], foeName[64];
    FighterName(own, 0, ownName, sizeof ownName);
    FighterName(foe, 1, foeName, sizeof foeName);
    char line[160 + sizeof ownName + sizeof foeName + sizeof exo + sizeof exf + sizeof aso + sizeof asf + sizeof pdm + sizeof wpn + sizeof cec + sizeof shown];
    snprintf(line, sizeof line, "Your%s%s HP %d, Bravery %d%s%s. Foe%s%s HP %d, Bravery %d%s%s. Stage Bravery %d.%s%s%s%s%s%s",
             ownName[0] ? " " : "", ownName, b.ownHP, b.ownBRV, exo, aso, foeName[0] ? " " : "", foeName, b.foeHP, b.foeBRV, exf, asf, b.pool, pdm[0] ? " " : "", pdm, wpn, cec, shown[0] ? " " : "", shown);
    SayBattle(line, kGroupStatus, oga::Priority::High);
    return true;
}

// ---- Lock-on beacon (addendum 66) ----
// The host's lock-on beacon (the first game's design: centred, beeping faster as the target
// closes) needs only "locked" and the distance. A fighter keeps its position at +0x80/+0x84/
// +0x88 (the same offsets as the first game; +0x30.. holds the same values) and its target at
// +0x1114: the player's read the foe on every frame of the tutorial fight (0x08841F84 returns
// it), R and L did not change it, and the foe's own word read 0.
static const uint32_t FTR_POS = 0x80u, FTR_TARGET = 0x1114u;
static bool BeaconDist(float* d)
{
    uint32_t own, foe;
    PdmFighters(&own, &foe);
    if (!own || !foe || u32(own + FTR_TARGET) != foe) return false;
    float p[6];
    for (int i = 0; i < 3; i++) { p[i] = f32at(own + FTR_POS + 4u * (uint32_t) i); p[3 + i] = f32at(foe + FTR_POS + 4u * (uint32_t) i); }
    for (float v : p) if (!(v == v) || v > 1e6f || v < -1e6f) return false;   // NaN or wild
    float dx = p[3] - p[0], dy = p[4] - p[1], dz = p[5] - p[2];
    *d = sqrtf(dx * dx + dy * dy + dz * dz);
    return true;
}

// On demand (NextAlly or NextEnemy in a fight, the first game's foe query): how far the foe
// is, which way, and whether it is above or below. Y is up: a jump from the tutorial savestate lifted the
// player's +0x84 from 0 to 2.9 while the foe's stayed 0. Unlike the beacon this needs no
// lock, only both fighters.
static const float FOE_VERT_UNITS = 5.0f;   // the first game's threshold
// Which way the foe is (addendum 72). The fight's camera lives in the player object that
// *(0x089D4958) points to: its eye at +0xE0 and the point it looks at at +0xF0 (x, y, z
// floats; +0xA0.. holds the view matrix built from them). The stick moves the player relative
// to this camera, so the foe's side is taken from the player in the camera's frame, flattened
// to the ground: on the disc, a stick push right left the foe ahead left of the player and on
// the left of the screen, a push left left it ahead right and on the right.
static const uint32_t CAM_EYE = 0xE0u, CAM_LOOK = 0xF0u;
static const char* FoeSide(const float* own, const float* foe)
{
    uint32_t pl = u32(PDM_PLAYER);
    if (!PdmHeap(pl)) return nullptr;
    float e[3], t[3];
    for (int i = 0; i < 3; i++) { e[i] = f32at(pl + CAM_EYE + 4u * (uint32_t) i); t[i] = f32at(pl + CAM_LOOK + 4u * (uint32_t) i); }
    for (int i = 0; i < 3; i++) if (!(e[i] == e[i]) || !(t[i] == t[i]) || fabsf(e[i]) > 1e6f || fabsf(t[i]) > 1e6f) return nullptr;
    float fx = t[0] - e[0], fz = t[2] - e[2], fl = sqrtf(fx * fx + fz * fz);
    float rx = foe[0] - own[0], rz = foe[2] - own[2], rl = sqrtf(rx * rx + rz * rz);
    if (fl < 0.1f || rl < 0.5f) return nullptr;            // no camera yet, or the foe is on top of you
    float ahead = (rx * fx + rz * fz) / fl, right = (rx * -fz + rz * fx) / fl;
    float deg = atan2f(right, ahead) * 57.29578f;
    static const char* const kSide[] = { "behind", "behind left", "left", "ahead left", "ahead",
                                         "ahead right", "right", "behind right", "behind" };
    int k = (int) floorf((deg + 202.5f) / 45.0f);
    return kSide[k < 0 ? 0 : k > 8 ? 8 : k];
}
static bool FoeWhereLine(char* out, size_t cap)
{
    uint32_t own, foe;
    if (!g_battleLive) return false;
    PdmFighters(&own, &foe);
    if (!own || !foe) return false;
    float p[6];
    for (int i = 0; i < 3; i++) { p[i] = f32at(own + FTR_POS + 4u * (uint32_t) i); p[3 + i] = f32at(foe + FTR_POS + 4u * (uint32_t) i); }
    for (float v : p) if (!(v == v) || v > 1e6f || v < -1e6f) return false;
    float dx = p[3] - p[0], dy = p[4] - p[1], dz = p[5] - p[2];
    int d = (int) (sqrtf(dx * dx + dy * dy + dz * dz) + 0.5f);
    const char* vert = dy > FOE_VERT_UNITS ? ", above you" : dy < -FOE_VERT_UNITS ? ", below you" : "";
    const char* side = FoeSide(p, p + 3);
    snprintf(out, cap, "Foe %d away%s%s%s.", d, side ? ", " : "", side ? side : "", vert);
    return true;
}

static bool CueSnapshotFill(oga::CueSnapshot* out)
{
    if (!out) return false;
    *out = oga::CueSnapshot{};
    out->wall_bump = g_pendBump;   // field navigation: taken in or out of a fight
    g_pendBump = false;
    if (!g_host) return out->wall_bump;
    if (!g_battleLive) {
        FillFieldBeacon(out);
        return out->wall_bump || out->field;
    }
    out->battle = true;
    { float d; if (BeaconDist(&d)) { out->locked = true; out->dist = d; } }
    out->foe_beep = g_pendFoeBeep;
    out->foe_beep_hz = g_pendFoeHz;
    out->foe_beep_pan = g_pendFoeBeep ? 0.8f : 0.0f;
    out->own_beep = g_pendOwnBeep;
    out->own_beep_hz = g_pendOwnHz;
    out->own_beep_pan = g_pendOwnBeep ? -0.8f : 0.0f;
    g_pendFoeBeep = g_pendOwnBeep = false;
    g_pendFoeHz = g_pendOwnHz = 0.0f;
    return true;
}

static int g_lastTitle = -1;
// ---- Name keyboard keys (the PSP system keyboard, PPSSPP's own dialog) ----
// Heard on the disc 2026-12-02: it opens on "1" in the lowercase Latin grid every time;
// Right, Right, Down, Cross typed "e" (the shared grid and its wrap rules, Core/osk_echo.cpp);
// the name buffer changes the frame a key is typed or deleted.
static OskEcho g_kbd;

// Spoken name of one key or typed character. Symbols get words (a voice skips or garbles
// most of them) and capitals say "cap" so a name's case is never lost. Kana, Cyrillic and
// Hangul get their romanised names ("ka", "ya", "giyeok"); full-width keys read as their
// plain twins.
static void KbdKeyName(const char* raw, char* out, size_t cap)
{
    if (const char* r = OskEcho::romanize(raw)) { snprintf(out, cap, "%s", r); return; }
    std::string folded = OskEcho::fold(raw);
    const char* ch = folded.c_str();
    static const char* const kSym[][2] = {
        {"-", "dash"}, {"+", "plus"}, {"[", "left bracket"}, {"]", "right bracket"},
        {";", "semicolon"}, {"@", "at"}, {"~", "tilde"}, {",", "comma"}, {".", "period"},
        {"/", "slash"}, {"?", "question mark"}, {"\\", "backslash"}, {"=", "equals"},
        {"<", "less than"}, {">", "greater than"}, {"'", "apostrophe"}, {"&", "and"},
        {"*", "star"}, {"(", "left paren"}, {")", "right paren"}, {"!", "exclamation"},
        {"#", "number sign"}, {"$", "dollar"}, {"%", "percent"}, {"^", "caret"},
        {"_", "underscore"}, {"{", "left brace"}, {"}", "right brace"}, {":", "colon"},
        {"\"", "quote"}, {"`", "backquote"}, {"|", "bar"}, {" ", "space"},
        {"\xE2\x82\xAC", "euro"}, {"\xC2\xA5", "yen"}, {"\xC2\xA7", "section"}, {"\xC2\xA3", "pound"},
    };
    for (const auto& e : kSym)
        if (strcmp(ch, e[0]) == 0) { snprintf(out, cap, "%s", e[1]); return; }
    if (ch[0] >= 'A' && ch[0] <= 'Z' && ch[1] == 0) { snprintf(out, cap, "cap %s", ch); return; }
    snprintf(out, cap, "%s", ch);
}

// The name one character at a time, symbols as words: "P P S S P P e".
static void KbdSpell(const char* name, char* out, size_t cap)
{
    size_t n = 0;
    out[0] = 0;
    for (size_t i = 0; name[i] && n + 1 < cap;) {
        unsigned char c = (unsigned char) name[i];
        size_t len = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : 4;
        char ch[5] = {0}, word[48];
        memcpy(ch, name + i, len);
        i += len;
        if (ch[0] >= 'A' && ch[0] <= 'Z' && !ch[1]) snprintf(word, sizeof word, "%s", ch);
        else KbdKeyName(ch, word, sizeof word);
        n += (size_t) snprintf(out + n, cap - n, "%s%s", n ? " " : "", word);
        if (n >= cap) { out[cap - 1] = 0; break; }
    }
}

static void KbdNameLine(const char* name, char* out, size_t cap)
{
    // A message is read as text, not letter by letter: it runs to 78 characters.
    if (FcMsgOsk()) {
        if (!name[0]) snprintf(out, cap, "Message empty.");
        else { snprintf(out, cap, "Message: %s", name); PtyStop(out, cap); }
        return;
    }
    if (!name[0]) { snprintf(out, cap, "Name empty."); return; }
    char sp[NAME_TEXT_MAX * 4];
    KbdSpell(name, sp, sizeof sp);
    snprintf(out, cap, "Name %s.", sp);
}

static void KbdCurrentKey(char* out, size_t cap) { KbdKeyName(OskEcho::keyAt(g_kbd.layout, g_kbd.idx), out, cap); }

// A typed character pins the cursor: if it sits on exactly one key of the grid the reader
// believes is showing (or, failing that, of the other case), the cursor is on that key.
// This catches a press the host's echo missed. The name is read with full-width forms
// folded, so keys are folded too before they are compared.
static void KbdPinCursor(const char* ch)
{
    OskLayout order[2] = { g_kbd.layout, OskEcho::partner(g_kbd.layout) };
    for (OskLayout lay : order) {
        int hit = -1, hits = 0;
        int n = OskEcho::colsOf(lay) * OskEcho::rowsOf(lay);
        for (int i = 0; i < n; i++)
            if (OskEcho::fold(OskEcho::keyAt(lay, i)) == ch) { hit = i; hits++; }
        if (hits == 1) { g_kbd.layout = lay; g_kbd.idx = hit; return; }
        if (hits > 1) return;
    }
}

// Last UTF-8 code point of s (copied to out) and where it starts.
static size_t KbdLastChar(const char* s, char* out)
{
    size_t end = strlen(s), start = end ? end - 1 : 0;
    while (start > 0 && ((unsigned char) s[start] & 0xC0) == 0x80) start--;
    memcpy(out, s + start, end - start);
    out[end - start] = 0;
    return start;
}

// What changed in the name, as one line: the typed key, or what was deleted, then the name.
static void KbdEditLine(const char* before, const char* now, char* out, size_t cap)
{
    char name[NAME_TEXT_MAX * 4 + 16], last[5], word[48];
    KbdNameLine(now, name, sizeof name);
    // On a message a typed key or a deletion says only that; Where Am I reads the message.
    bool msg = FcMsgOsk() != 0;
    const char* sep = msg ? "" : " ";
    const char* tail = msg ? "" : name;
    size_t lb = strlen(before), ln = strlen(now);
    if (ln > lb && strncmp(before, now, lb) == 0 && KbdLastChar(now, last) == lb) {
        KbdPinCursor(last);
        KbdKeyName(last, word, sizeof word);
        snprintf(out, cap, "%s.%s%s", word, sep, tail);
        return;
    }
    if (lb > ln && strncmp(before, now, ln) == 0 && KbdLastChar(before, last) == ln) {
        KbdKeyName(last, word, sizeof word);
        snprintf(out, cap, "Deleted %s.%s%s", word, sep, tail);
        return;
    }
    snprintf(out, cap, "%s", name);
}

static void KbdArrivalLine(char* out, size_t cap, bool where)
{
    char nm[NAME_TEXT_MAX], name[NAME_TEXT_MAX * 4 + 16], key[48], kb[48] = "";
    NameText(nm, sizeof nm);
    KbdNameLine(nm, name, sizeof name);
    KbdCurrentKey(key, sizeof key);
    if (g_kbd.lang != oga::OskLanguage::English || g_kbd.layout != OskLayout::LatinLower)
        snprintf(kb, sizeof kb, " %s, %s.", OskEcho::languageName(g_kbd.lang), OskEcho::caseName(g_kbd.layout));
    if (g_kbd.layout == OskLayout::Korean) snprintf(kb, sizeof kb, " Korean.");
    const char* title = PtyRenameOsk() ? "Party Name Entry." : FcMsgOsk() ? "Edit message." : OrRenameOsk() ? "Rule Name Entry." : "Player Name Entry.";
    if (where)
        snprintf(out, cap, "%s %s On %s, row %d, column %d.%s Start to finish.", title, name, key,
                 g_kbd.idx / g_kbd.cols() + 1, g_kbd.idx % g_kbd.cols() + 1, kb);
    else
        snprintf(out, cap, "%s %s On %s.", title, name, key);
}

// D-pad and Select on the keyboard, echoed by the host on the press the game also got.
static bool KbdCommand(oga::Command cmd)
{
    if (!g_kbd.live || NameStep() != NAME_KBD) return false;
    switch (cmd) {
        case oga::Command::MenuNext: g_kbd.moveDown(); break;
        case oga::Command::MenuPrev: g_kbd.moveUp(); break;
        case oga::Command::MenuLeft: g_kbd.moveLeft(); break;
        case oga::Command::MenuRight: g_kbd.moveRight(); break;
        case oga::Command::OskShift:
        case oga::Command::OskPrevLang:
        case oga::Command::OskNextLang: {
            // Select swaps the case, L and R step through the languages: "Katakana. a.",
            // "Japanese, hiragana. a.", "Korean. 1." (the field's input type decides which).
            std::string kb = cmd == oga::Command::OskShift ? g_kbd.shift()
                : cmd == oga::Command::OskPrevLang ? g_kbd.prevLanguage() : g_kbd.nextLanguage();
            char key[48], line[112];
            KbdCurrentKey(key, sizeof key);
            snprintf(line, sizeof line, "%s %s.", kb.c_str(), key);
            SayGrouped(line, "osk", oga::Priority::High);
            return true;
        }
        default: return false;
    }
    char key[48];
    KbdCurrentKey(key, sizeof key);
    SayGrouped(key, "osk", oga::Priority::High);
    return true;
}

static int g_lastName = 0;
static char g_lastNameText[NAME_TEXT_MAX] = "";
static int g_lastSetupId = -1, g_lastSetupIdx = -1;
static int g_lastDcfg = -1, g_lastDcfgBox = -1;
static const char* g_lastDcfgDone = nullptr;
static uint32_t g_lastDcfgSub = 0xFFFFFFFFu;
static int g_lastCfg = -1;

static void SayTitle(int i, oga::Priority pri)
{
    const char* s = kTitleEntries[i];
    if (g_host->announce_q)
        oga::announce(g_host->announce_q, oga::Announcement{s, pri, "menu", nullptr, 0, 0, -1}, g_host->now_ms);
    else if (g_host->speak)
        g_host->speak(g_host->ctx, s, pri == oga::Priority::High);
}

// ---- The PSP's own Load screen and message boxes (addendum 97) ----
// Load Game on the title opens the firmware's savedata dialog and, with a Story Mode quicksave
// on the card, the next screen is the firmware's message box "Story Mode Quicksave data was
// detected. Resume from Quicksave data?" with Yes and No. The emulator draws both itself, so
// their cursors and sub-screens never reach guest memory; what does is the game's request block
// for each. The savedata request sits at 0x08BAEF18 (size 0x600, "ULUS10566" at +0x3C): +0x30 is
// 4 (list load) and +0x4C "GameData*" while the Load screen is up, +0x1C turns 1 when Circle backs
// out and +0x4C becomes "GameData00" once a load has finished. The message box's request sits at
// 0x08B84B54 (size 0x2C4): +0x34 1 for a message, +0x3C its text, +0x23C the options (0x10 Yes
// and No, 0x100 No first, 0x20 a lone OK) and +0x240 the button answered, which the game clears to 0 when it
// opens the box. Each screen ignores the pad while it fades in, so the reader follows the pad's
// echoes only once that many frames have passed (measured on the disc: 37 and 44).
static const uint32_t SD_PARAM = 0x08BAEF18u, SD_SIZE = 0x600u, SD_RESULT = 0x1Cu, SD_MODE = 0x30u, SD_NAME = 0x4Cu;
static const uint32_t SD_LISTLOAD = 4u;
static const int SD_FADE = 37;
static const uint32_t MD_PARAM = 0x08B84B54u, MD_SIZE = 0x2C4u, MD_TYPE = 0x34u, MD_TEXT = 0x3Cu, MD_TEXT_MAX = 512u;
static const uint32_t MD_OPTIONS = 0x23Cu, MD_PRESSED = 0x240u, MD_YESNO = 0x10u, MD_OK = 0x20u, MD_DEFAULT_NO = 0x100u;
static const int MD_FADE = 44;
static const uint32_t MD_FORMAT = 0x13u;
static bool AsciiAt(uint32_t a, const char* s, bool terminated)
{
    size_t i = 0;
    for (; s[i]; i++)
        if (g_host->read8(g_host->ctx, a + (uint32_t) i) != (uint8_t) s[i]) return false;
    return !terminated || g_host->read8(g_host->ctx, a + (uint32_t) i) == 0;
}
// Data Config's "Transfer save data" (a first boot with no save) opens the same list load for
// DISSIDIA FINAL FANTASY's own saves (ULUS10437, measured on the disc 2026-12-10).
static const char* const SD_SELF = "ULUS10566";
static const char* const SD_PREV = "ULUS10437";
static const uint32_t SD_LIST = 0x60u, SD_LIST_ENTRY = 20u, SD_LIST_MAX = 64u;
static const uint32_t SD_NO_DATA = 0x80110307u;   // the result after Circle on "There is no data"
static const uint32_t SD_CODE = 0x3Cu, SD_CODE_LEN = 9u;
// The request outlives the dialog: after a load finishes (the 100% save loaded from the title,
// 2026-12-26) the block still reads mode 4, "GameData*", result 0 on the main menu, so the reader
// said "Load. Cross to load your save..." over every screen past it. The dialog is up only while
// the screen that opened it still is: the title behind its Load Game, or Data Config behind its
// Transfer save data.
static bool SdLoadUp(void)
{
    if (!g_host || u32(SD_PARAM) != SD_SIZE) return false;
    if (!AsciiAt(SD_PARAM + SD_CODE, SD_SELF, true) && !AsciiAt(SD_PARAM + SD_CODE, SD_PREV, true)) return false;
    if (u32(SD_PARAM + SD_MODE) != SD_LISTLOAD || !AsciiAt(SD_PARAM + SD_NAME, "GameData*", true)) return false;
    if (u32(SD_PARAM + SD_RESULT) != 0u) return false;
    return TitleStructUp() || ConfigIndex() >= 0;
}
// Whether any save the list asks for is on the memory stick: the screen lists the folders named
// the game's code and one of the request's save names (GameData00, GameData01, ...), and says
// "There is no data" when none is there. The firmware keeps that answer to itself until the
// screen closes, so the folders come from the host. 1 some, 0 none, -1 unknown (no host verb, a
// list that does not fit, or a folder listing too long to be sure of).
static int SdHasData(void)
{
    if (!g_host || !g_host->list_saves) return -1;
    static char dirs[32768];
    uint32_t n = g_host->list_saves(g_host->ctx, dirs, sizeof dirs);
    if (n + 40 >= sizeof dirs) return -1;   // the host stops at whole names: one may be missing
    dirs[n] = 0;
    char code[SD_CODE_LEN + 1];
    for (uint32_t i = 0; i < SD_CODE_LEN; i++) code[i] = (char) g_host->read8(g_host->ctx, SD_PARAM + SD_CODE + i);
    code[SD_CODE_LEN] = 0;
    uint32_t list = u32(SD_PARAM + SD_LIST);
    if (list < 0x08800000u || list >= 0x0A000000u) return -1;
    for (uint32_t e = 0; e < SD_LIST_MAX; e++) {
        char name[SD_LIST_ENTRY + 1];
        uint32_t len = 0;
        for (; len < SD_LIST_ENTRY; len++) {
            uint8_t c = g_host->read8(g_host->ctx, list + e * SD_LIST_ENTRY + len);
            if (c == 0) break;
            if (c <= 0x20u || c >= 0x7Fu || c == '/' || c == '\\') return -1;
            name[len] = (char) c;
        }
        if (len == SD_LIST_ENTRY) return -1;
        if (len == 0) return 0;   // the end of the list: nothing on it was there
        name[len] = 0;
        char want[SD_CODE_LEN + SD_LIST_ENTRY + 2];
        snprintf(want, sizeof want, "%s%s\n", code, name);
        size_t wl = strlen(want);
        for (const char* p = dirs; *p; ) {
            if (!strncmp(p, want, wl)) return 1;
            const char* nl = strchr(p, '\n');
            if (!nl) break;
            p = nl + 1;
        }
    }
    return -1;
}
// The box's text with its line breaks as spaces; false unless it is printable UTF-8 ending in a 0.
static bool MdText(char* out, size_t cap)
{
    size_t n = 0;
    bool space = false;
    for (uint32_t i = 0; i < MD_TEXT_MAX; i++) {
        uint32_t c = g_host->read8(g_host->ctx, MD_PARAM + MD_TEXT + i);
        if (c == 0) { out[n] = 0; while (n && out[n - 1] == ' ') out[--n] = 0; return n > 0; }
        if (c == '\n' || c == ' ') { space = n > 0; continue; }
        if (c == MD_FORMAT) continue;   // "At least \x13352 KB": a mark before a number, not drawn
        if (c < 0x20u || c == 0x7Fu || c > 0xF4u) return false;   // UTF-8 passes through ("Memory Stick™")
        if (space && n + 1 < cap) out[n++] = ' ';
        space = false;
        if (n + 1 < cap) out[n++] = (char) c;
    }
    return false;
}
static bool MdUp(void)
{
    if (!g_host || u32(MD_PARAM) != MD_SIZE || u32(MD_PARAM + MD_TYPE) != 1u || u32(MD_PARAM + MD_PRESSED) != 0u) return false;
    char t[8];
    return MdText(t, sizeof t);
}
static bool g_titleMute = false;   // after a load, until the title struct is gone
static bool g_sdUp = false, g_sdLoading = false, g_sdNoData = false, g_sdPrev = false, g_mdUp = false, g_mdYes = true, g_mdYesNo = false, g_mdOk = false;
static int g_sdFrames = 0, g_mdFrames = 0;
static void SdLine(char* out, size_t cap)
{
    const char* line = g_sdNoData ? "There is no data. Circle to go back."
                     : g_sdLoading ? "Loading. Cross again to continue."
                     : g_sdPrev ? "Transfer. Cross to load your DISSIDIA FINAL FANTASY save, Circle to go back."
                     : "Load. Cross to load your save, Circle to go back.";
    snprintf(out, cap, "%s", line);
}
static void MdLine(bool whole, char* out, size_t cap)
{
    out[0] = 0;
    if (whole && !MdText(out, cap)) out[0] = 0;
    if (!g_mdYesNo && !g_mdOk) return;
    size_t n = strlen(out);
    snprintf(out + n, cap - n, "%s%s", n ? " " : "", g_mdYesNo ? (g_mdYes ? "Yes" : "No") : "OK");
}
// ---- Data Management's Save and Delete screens (addendum 109) ----
// The Options row Data Management opens the firmware's savedata screens too. Save is a list save
// (mode 5, name "GameData00", the 16 names GameData00 to GameData15 at +0x60, focus 0 at +0x5C8:
// the slot named), Delete first sizes the card (mode 8, no screen) behind the box "Proceeding to
// deletion screen", then lists every save folder on the memory stick (mode 7, "GameData*"). The
// request block stays exactly as it was until the screen closes, and stays after it too when a
// save ends well (the result at +0x1C reads 0 again), so the screen's witness is the Options
// widget: O + 0x484 reads 0x210 from the moment either screen opens until it closes (0x10 before
// and after). Measured on the disc 2026-12-12. The emulator draws these screens itself, so the
// slot cursor and the sub-screens are followed from the pad's echoes, as the emulator's dialog
// moves: Up and Down stop at each end, Cross on a slot with a save asks "Do you want to
// overwrite the data?" on No (an empty slot saves at once), Cross on a save in the Delete list
// asks "This save data will be deleted. Are you sure you want to continue?" on No, Circle or No
// go back to the list, and Circle closes the screen once it says "Save completed" (Delete goes
// back to the list, or to "There is no data"). The slots and folders come from the host's list,
// in the order the emulator lists them (folders before files, names compared without case).
// A held Up or Down repeats after 30 frames: then the cursor is only known to be somewhere
// between where it was and that end, and no slot is named until Up or Down settles it.
static const uint32_t OPT_STATE_SAVEDATA = 0x210u;
static const uint32_t SD_LISTSAVE = 5u, SD_LISTALLDELETE = 7u, SD_FOCUS = 0x5C8u;
static const int DM_HOLD = 28;       // frames a held Up or Down is trusted (the emulator repeats at 30)
// Either screen ignores the pad while it fades in: a press 38 frames after the witness rose was
// ignored and one 39 frames after was taken (measured on the disc). A press within two frames of
// that edge may have gone either way, so it only widens what the cursor might be.
static const int DM_FADE = 39, DM_EDGE = 2;
static const int DM_MAX = 256, DM_NAME = 40;   // folders on the card, and a list's names (Export has 100)
static const uint32_t DM_PAD_UP = 1u << 6, DM_PAD_DOWN = 1u << 7;   // the host's player pad bits
// Friend Card Settings' Export (Square, addendum 115) is a list save too, on the request at
// F+0x3164 (F the screen at FC_HOLD): mode 5, name "FCard*", the 100 names FCard00 to FCard99,
// focus 7 (the first empty slot). The game sizes the card on the same request first (mode 8)
// and leaves that step's result in it (0x801103C7 with no friend card saved), so the result
// says nothing while the screen is up. What does is the game's utility task word at 0x08BAED10:
// a heap pointer from the sizing until the screen closes, 0 otherwise (the PSP's message boxes
// before and after the list leave it 0). Measured on the disc 2026-12-13.
static const uint32_t FC_EXPORT = 0x3164u, UTIL_TASK = 0x08BAED10u;
enum { DM_OFF, DM_SAVE, DM_DELETE, DM_FCARD };
static uint32_t g_dmParam = SD_PARAM;   // the request the open screen follows
enum { DMS_LIST, DMS_CONFIRM, DMS_WRITE, DMS_UNSURE, DMS_NODATA };
static int g_dmKind = DM_OFF, g_dmSub = DMS_LIST, g_dmCount = 0, g_dmLo = 0, g_dmHi = -1, g_dmFrames = 0, g_dmHeld = 0;
static bool g_dmYes = false, g_dmKnown = false;
static char g_dmName[DM_MAX][DM_NAME];   // Save: the list's names; Delete: the folders
static bool g_dmHas[DM_MAX];             // Save: that slot's folder is on the card
static int DmUp(void)
{
    if (!g_host || u32(SD_PARAM) != SD_SIZE || !AsciiAt(SD_PARAM + SD_CODE, SD_SELF, true) || u32(SD_PARAM + SD_RESULT) != 0u) return DM_OFF;
    const uint32_t mode = u32(SD_PARAM + SD_MODE);
    const bool saveReq = mode == SD_LISTSAVE && AsciiAt(SD_PARAM + SD_NAME, "GameData00", true);
    const bool deleteReq = mode == SD_LISTALLDELETE && AsciiAt(SD_PARAM + SD_NAME, "GameData*", true);
    const uint32_t o = MenuA(OPT_OBJ);
    if (u32(o) == OPT_TAG && u32(o + 0x2Cu) == o && u32(o + 0x18u) == OPT_SHOWN && u32(o + OPT_STATE) == OPT_STATE_SAVEDATA) {
        if (saveReq) return DM_SAVE;
        if (deleteReq) return DM_DELETE;
        return DM_OFF;
    }
    // The Save list raised after the autosave dialog chain (addendum 150 E) has no Options
    // witness: O + 0x484 reads 0x10 while it is up, and the request block reads the same before
    // and after it closes. The emulator's own active-dialog flag is the witness; the visible
    // request is a list save, and no message box or keyboard covers it. Only Save is taken
    // this way: a Delete list or Load screen still needs its own guest witness.
    if (saveReq && g_host->utility_dialog && g_host->utility_dialog(g_host->ctx) && !MdUp() && NameStep() != NAME_KBD)
        return DM_SAVE;
    return DM_OFF;
}
static int DmFcardUp(void)
{
    if (!g_host || !PdmHeap(u32(UTIL_TASK))) return DM_OFF;
    uint32_t f = u32(FC_HOLD);
    if (!PdmHeap(f) || u32(f) != FC_VTABLE) return DM_OFF;
    uint32_t r = f + FC_EXPORT;
    if (u32(r) != SD_SIZE || !AsciiAt(r + SD_CODE, SD_SELF, true)) return DM_OFF;
    if (u32(r + SD_MODE) != SD_LISTSAVE || !AsciiAt(r + SD_NAME, "FCard*", true)) return DM_OFF;
    return DM_FCARD;
}
// strcasecmp's order: bytes compared with ASCII letters folded to lower case.
static int DmCaseCmp(const char* a, const char* b)
{
    for (;; a++, b++) {
        int x = (unsigned char) *a, y = (unsigned char) *b;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y || !x) return x - y;
    }
}
// The memory stick's save folders, sorted as the emulator lists them; -1 when they can't all be
// known (no host verb, a listing that may have been cut, a name too long or too many folders).
static int DmFolders(char (*out)[DM_NAME], int max)
{
    if (!g_host || !g_host->list_saves) return -1;
    static char dirs[32768];
    uint32_t n = g_host->list_saves(g_host->ctx, dirs, sizeof dirs);
    if (n + 40 >= sizeof dirs) return -1;
    dirs[n] = 0;
    int count = 0;
    for (const char* p = dirs; *p; ) {
        const char* nl = strchr(p, '\n');
        if (!nl) return -1;   // the host ends every name with a line break
        size_t len = (size_t) (nl - p);
        if (len == 0 || len >= DM_NAME || count >= max) return -1;
        memcpy(out[count], p, len);
        out[count][len] = 0;
        count++;
        p = nl + 1;
    }
    for (int i = 1; i < count; i++)   // insertion sort, names compared without case
        for (int j = i; j > 0 && DmCaseCmp(out[j - 1], out[j]) > 0; j--) {
            char t[DM_NAME];
            memcpy(t, out[j], DM_NAME); memcpy(out[j], out[j - 1], DM_NAME); memcpy(out[j - 1], t, DM_NAME);
        }
    return count;
}
// The Save list's names (GameData00, ...): their count, or -1 when the list can't be read.
static int DmSaveNames(void)
{
    uint32_t list = u32(g_dmParam + SD_LIST);
    if (list < 0x08800000u || list >= 0x0A000000u) return -1;
    for (uint32_t e = 0; e < (uint32_t) DM_MAX; e++) {
        uint32_t len = 0;
        for (; len < SD_LIST_ENTRY; len++) {
            uint8_t c = g_host->read8(g_host->ctx, list + e * SD_LIST_ENTRY + len);
            if (c == 0) break;
            if (c <= 0x20u || c >= 0x7Fu || c == '/' || c == '\\') return -1;
            g_dmName[e][len] = (char) c;
        }
        if (len == SD_LIST_ENTRY) return -1;
        g_dmName[e][len] = 0;
        if (len == 0) return e ? (int) e : -1;
    }
    return -1;
}
static void DmOpen(int kind)
{
    g_dmKind = kind;
    g_dmParam = kind == DM_FCARD ? u32(FC_HOLD) + FC_EXPORT : SD_PARAM;
    g_dmSub = DMS_LIST;
    g_dmYes = false;
    g_dmFrames = 0;
    g_dmHeld = 0;
    g_dmKnown = false;
    g_dmCount = 0;
    g_dmLo = 0; g_dmHi = -1;
    static char dirs[DM_MAX][DM_NAME];
    int nd = DmFolders(dirs, DM_MAX);
    if (nd < 0) return;
    uint32_t focus = u32(g_dmParam + SD_FOCUS);
    if (kind == DM_DELETE) {
        for (int i = 0; i < nd; i++) memcpy(g_dmName[i], dirs[i], DM_NAME);
        g_dmCount = nd;
        g_dmKnown = true;
        if (nd == 0) { g_dmSub = DMS_NODATA; return; }
        // The emulator's start rules that need nothing from the card: the slot named (no folder
        // carries a slot name in this list: the first), the first and the last.
        if (focus <= 1u) g_dmLo = g_dmHi = 0;
        else if (focus == 2u) g_dmLo = g_dmHi = nd - 1;
        else { g_dmLo = 0; g_dmHi = nd - 1; }
        return;
    }
    int n = DmSaveNames();
    if (n < 0) return;
    char want[SD_CODE_LEN + SD_LIST_ENTRY + 2];
    int first = -1, last = -1, firstEmpty = -1, lastEmpty = -1, named = 0;
    for (int i = 0; i < n; i++) {
        snprintf(want, sizeof want, "%s%s", SD_SELF, g_dmName[i]);
        g_dmHas[i] = false;
        for (int d = 0; d < nd; d++) if (!strcmp(dirs[d], want)) g_dmHas[i] = true;
        if (g_dmHas[i]) { if (first < 0) first = i; last = i; }
        else { if (firstEmpty < 0) firstEmpty = i; lastEmpty = i; }
    }
    for (int i = n - 1; i >= 0; i--) if (AsciiAt(g_dmParam + SD_NAME, g_dmName[i], true)) named = i;
    g_dmCount = n;
    g_dmKnown = true;
    int at = -1;
    switch (focus) {
    case 0: at = named; break;
    case 1: at = 0; break;
    case 2: at = n - 1; break;
    case 5: at = first < 0 ? 0 : first; break;
    case 6: at = last < 0 ? 0 : last; break;
    case 7: at = firstEmpty < 0 ? 0 : firstEmpty; break;
    case 8: at = lastEmpty < 0 ? 0 : lastEmpty; break;
    default: break;   // the latest or oldest save: dates the card keeps to itself
    }
    if (at >= 0) g_dmLo = g_dmHi = at;
    else { g_dmLo = 0; g_dmHi = n - 1; }
}
// One entry of the list: "Slot 1 of 16, your save." or "1 of 2: your save, slot 1."
static void DmEntry(int i, char* out, size_t cap)
{
    if (g_dmKind != DM_DELETE) {
        snprintf(out, cap, "Slot %d of %d, %s.", i + 1, g_dmCount, g_dmHas[i] ? (g_dmKind == DM_FCARD ? "a friend card" : "your save") : "empty");
        return;
    }
    const char* f = g_dmName[i];
    size_t cl = strlen(SD_SELF);
    char what[DM_NAME + 48];
    if (!strncmp(f, SD_SELF, cl)) {
        const char* r = f + cl;
        if (!strncmp(r, "GameData", 8) && r[8] >= '0' && r[8] <= '9' && r[9] >= '0' && r[9] <= '9' && !r[10])
            snprintf(what, sizeof what, "your save, slot %d", (r[8] - '0') * 10 + (r[9] - '0') + 1);
        else
            snprintf(what, sizeof what, "your save, %s", *r ? r : f);
    } else if (!strncmp(f, SD_PREV, cl)) {
        snprintf(what, sizeof what, "DISSIDIA FINAL FANTASY save, %s", f[cl] ? f + cl : f);
    } else {
        snprintf(what, sizeof what, "another game's save, %s", f);
    }
    snprintf(out, cap, "%d of %d: %s.", i + 1, g_dmCount, what);
}
static void DmLine(bool whole, char* out, size_t cap)
{
    const bool save = g_dmKind != DM_DELETE;
    const char* head = g_dmKind == DM_FCARD ? "Export your friend card. " : save ? "Save. " : "Delete. ";
    const char* keys = save ? " Up and Down choose a slot, Cross saves there, Circle goes back."
                            : " Up and Down choose a save, Cross deletes it, Circle goes back.";
    char e[DM_NAME + 96];
    out[0] = 0;
    if (!g_dmKnown) {
        snprintf(out, cap, "%s", g_dmKind == DM_FCARD ? "Export your friend card. Cross saves, Circle goes back." : save ? "Save. Cross saves, Circle goes back." : "Delete. Cross deletes, Circle goes back.");
        return;
    }
    switch (g_dmSub) {
    case DMS_NODATA:
        snprintf(out, cap, "There is no data. Circle to go back.");
        return;
    case DMS_WRITE:
        snprintf(out, cap, "%s", save ? "Saving. Circle goes back when it's done." : "Deleting. Circle goes back when it's done.");
        return;
    case DMS_UNSURE:
        snprintf(out, cap, "Not sure which screen is up. Circle goes back.");
        return;
    case DMS_CONFIRM:
        if (!whole) { snprintf(out, cap, "%s", g_dmYes ? "Yes" : "No"); return; }
        if (save) snprintf(out, cap, "Do you want to overwrite the data? %s", g_dmYes ? "Yes" : "No");
        else {
            DmEntry(g_dmLo, e, sizeof e);
            snprintf(out, cap, "%s This save data will be deleted. Are you sure you want to continue? %s", e, g_dmYes ? "Yes" : "No");
        }
        return;
    default:
        break;
    }
    if (g_dmLo == g_dmHi) DmEntry(g_dmLo, e, sizeof e);
    else snprintf(e, sizeof e, "%s", save ? "Not sure which slot is chosen. Up to the top finds it." : "Not sure which save is chosen. Up to the top finds it.");
    snprintf(out, cap, "%s%s%s", whole ? head : "", e, whole ? keys : "");
}
// A held Up or Down, from the host's own record of the player's pad.
static void DmHoldFrame(void)
{
    if (!g_host->player_pad || g_dmSub != DMS_LIST || g_dmCount <= 0) { g_dmHeld = 0; return; }
    uint32_t held = 0;
    g_host->player_pad(g_host->ctx, &held, nullptr);
    uint32_t dir = held & (DM_PAD_UP | DM_PAD_DOWN);
    if (!dir || dir == (DM_PAD_UP | DM_PAD_DOWN)) { g_dmHeld = 0; return; }
    if (++g_dmHeld != DM_HOLD) return;
    if (dir & DM_PAD_UP) g_dmLo = 0;
    else g_dmHi = g_dmCount - 1;
}
// After Delete's "Delete completed", Circle goes back to the list without the folder (or to
// "There is no data"); while the folder is still on the card the screen is left as it was.
static bool DmDeleted(void)
{
    static char dirs[DM_MAX][DM_NAME];
    int nd = DmFolders(dirs, DM_MAX);
    if (nd < 0) return false;
    for (int d = 0; d < nd; d++) if (!strcmp(dirs[d], g_dmName[g_dmLo])) return false;
    for (int i = 0; i < nd; i++) memcpy(g_dmName[i], dirs[i], DM_NAME);
    g_dmCount = nd;
    if (nd == 0) { g_dmSub = DMS_NODATA; return true; }
    if (g_dmLo > nd - 1) g_dmLo = nd - 1;
    g_dmHi = g_dmLo;
    g_dmSub = DMS_LIST;
    return true;
}
static bool DmCommand(oga::Command cmd)
{
    using C = oga::Command;
    if (g_dmKind == DM_OFF) return false;
    if (cmd != C::MenuNext && cmd != C::MenuPrev && cmd != C::MenuLeft && cmd != C::MenuRight && cmd != C::OskType && cmd != C::OskDelete) return false;
    if (!g_dmKnown || g_dmFrames < DM_FADE - DM_EDGE) return true;   // the screen ignores the pad while it fades in
    const bool edge = g_dmFrames < DM_FADE + DM_EDGE;
    char line[DM_NAME + 256];
    const bool save = g_dmKind != DM_DELETE;
    switch (g_dmSub) {
    case DMS_LIST:
        if (cmd == C::MenuPrev || cmd == C::MenuNext) {
            int d = cmd == C::MenuPrev ? -1 : 1;
            if (!edge || d < 0) g_dmLo += d;
            if (!edge || d > 0) g_dmHi += d;
            if (g_dmLo < 0) g_dmLo = 0;
            if (g_dmHi < 0) g_dmHi = 0;
            if (g_dmLo > g_dmCount - 1) g_dmLo = g_dmCount - 1;
            if (g_dmHi > g_dmCount - 1) g_dmHi = g_dmCount - 1;
            g_dmHeld = 0;
            DmLine(false, line, sizeof line);
            SayGrouped(line, "menu", oga::Priority::High);
        } else if (cmd == C::OskType) {
            if (g_dmLo != g_dmHi || edge) { g_dmSub = DMS_UNSURE; return true; }
            if (save && !g_dmHas[g_dmLo]) g_dmSub = DMS_WRITE;
            else { g_dmSub = DMS_CONFIRM; g_dmYes = false; }
            DmLine(true, line, sizeof line);
            SayGrouped(line, "menu", oga::Priority::High);
        }
        return true;
    case DMS_CONFIRM:
        if (cmd == C::MenuLeft || cmd == C::MenuRight) {
            g_dmYes = cmd == C::MenuLeft;
            DmLine(false, line, sizeof line);
            SayGrouped(line, "menu", oga::Priority::High);
        } else if (cmd == C::OskType || cmd == C::OskDelete) {
            g_dmSub = (cmd == C::OskType && g_dmYes) ? DMS_WRITE : DMS_LIST;
            DmLine(g_dmSub == DMS_WRITE, line, sizeof line);
            SayGrouped(line, "menu", oga::Priority::High);
        }
        return true;
    case DMS_WRITE:
        // Save: Circle closes the screen once the save is done. Delete: back to the list.
        if (cmd == C::OskDelete && !save && DmDeleted()) {
            DmLine(g_dmSub == DMS_NODATA, line, sizeof line);
            SayGrouped(line, "menu", oga::Priority::High);
        }
        return true;
    case DMS_UNSURE:
        if (cmd == C::OskDelete) g_dmSub = DMS_LIST;   // every screen but the list goes back to it
        return true;
    default:
        return true;
    }
}

// True while either screen is up: it covers everything else.
static bool DlgFrame(void)
{
    char line[640];
    bool md = MdUp();
    if (md && !g_mdUp) {
        uint32_t opt = u32(MD_PARAM + MD_OPTIONS);
        g_mdYesNo = (opt & MD_YESNO) != 0;
        g_mdOk = (opt & MD_OK) != 0;   // Yes and No win over OK (MdLine)
        g_mdYes = !(opt & MD_DEFAULT_NO);
        g_mdFrames = 0;
        MdLine(true, line, sizeof line);
        SayLine(line, oga::Priority::Normal);
    } else if (md) {
        g_mdFrames++;
    }
    bool sd = SdLoadUp();
    if (sd && !g_sdUp) {
        g_sdLoading = false;
        g_sdPrev = AsciiAt(SD_PARAM + SD_CODE, SD_PREV, true);
        g_sdNoData = SdHasData() == 0;
        g_sdFrames = 0;
        SdLine(line, sizeof line);
        SayLine(line, oga::Priority::Normal);
    } else if (sd) {
        g_sdFrames++;
    }
    int dm = md || sd ? DM_OFF : DmUp();
    if (dm == DM_OFF && !md && !sd) dm = DmFcardUp();
    if (dm != DM_OFF && dm != g_dmKind) {
        DmOpen(dm);
        DmLine(true, line, sizeof line);
        SayLine(line, oga::Priority::Normal);
    } else if (dm != DM_OFF) {
        g_dmFrames++;
        DmHoldFrame();
    } else if (g_dmKind != DM_OFF) {
        // Closed: with a save written and the result still 0, the save is done ("Save completed").
        if (g_dmKind != DM_DELETE && g_dmSub == DMS_WRITE && !md && u32(g_dmParam + SD_RESULT) == 0u)
            SayLine("Saved.", oga::Priority::Normal);
        g_dmKind = DM_OFF;
    }
    uint32_t res = u32(SD_PARAM + SD_RESULT);
    bool cancel = g_sdUp && !sd && (res == 1u || res == SD_NO_DATA);
    bool closed = (g_sdUp || g_mdUp) && !sd && !md;
    g_sdUp = sd;
    g_mdUp = md;
    // Backed out of the Load screen (Circle, or Circle on "There is no data"), the title's or
    // Data Config's row is said again. After a load the game
    // leaves the title, but its struct comes back for about 20 frames on the way (the byte
    // before the cursor reads 0 under the screens, then 1): the title stays quiet until its
    // struct is gone.
    if (cancel) { g_lastTitle = -1; g_lastCfg = -1; g_titleMute = false; }   // Data Config's row too
    else if (closed) g_titleMute = true;
    if (g_titleMute && u32(TITLE_CURSOR + 0x10) != 0xBE43u) g_titleMute = false;
    return md || sd || dm != DM_OFF;
}
// The pad's echoes: Left and Right move the box's Yes and No (it stops at each end), Cross on
// the Load screen starts the load.
static bool DlgCommand(oga::Command cmd)
{
    char line[128];
    if (g_mdUp && g_mdYesNo && (cmd == oga::Command::MenuLeft || cmd == oga::Command::MenuRight)) {
        if (g_mdFrames >= MD_FADE) g_mdYes = cmd == oga::Command::MenuLeft;
        MdLine(false, line, sizeof line);
        SayGrouped(line, "menu", oga::Priority::High);
        return true;
    }
    if (!g_mdUp && !g_sdUp && DmCommand(cmd)) return true;
    if (g_sdUp && !g_mdUp && cmd == oga::Command::OskType && g_sdNoData) {
        SdLine(line, sizeof line);   // Cross does nothing there: say what does
        SayGrouped(line, "menu", oga::Priority::High);
        return true;
    }
    if (g_sdUp && !g_mdUp && cmd == oga::Command::OskType && !g_sdLoading && g_sdFrames >= SD_FADE) {
        g_sdLoading = true;
        SdLine(line, sizeof line);
        SayGrouped(line, "menu", oga::Priority::High);
        return true;
    }
    return false;
}
static bool SayDlg(oga::Priority pri)
{
    char line[640];
    if (g_mdUp) { MdLine(true, line, sizeof line); SayLine(line, pri); return true; }
    if (g_sdUp) { SdLine(line, sizeof line); SayLine(line, pri); return true; }
    if (g_dmKind != DM_OFF) { DmLine(true, line, sizeof line); SayLine(line, pri); return true; }
    return false;
}
static void DlgReset(void) { g_sdUp = g_sdLoading = g_sdNoData = g_sdPrev = g_mdUp = false; g_mdYes = true; g_mdYesNo = g_mdOk = false; g_sdFrames = g_mdFrames = 0; g_titleMute = false; g_dmKind = DM_OFF; g_dmSub = DMS_LIST; g_dmCount = 0; g_dmKnown = false; }

// ---- The board's banner (addendum 121) ----
// Opening a chest on a gateway board shows "Obtained Buckler from chest!" across the board. The
// banner is an object kept at +0x20 of the board UI object's block (the one at +0xC8 whose first
// word is the board pak's handle); its class word at +0x24 is 0x089CEEE0. 0x0892E2C4 files a
// banner into a queue in it: up to 5 entries of 0x1C bytes from +0x48 (+4 the message handle,
// +8 the table, +0xC the line, +0x10 the value, +0x14 how many values), the count at +0xD4. The
// object takes the first entry off a frame or two later and draws it (0x0892E3CC, 0x0892E11C);
// the contents are rolled when the chest opens (0x088C1CD4), so the entry is all there is to
// read. The board pak's table 12 holds the chest's lines: 0 "Obtained <13> PP from chest!", 1
// gil, 2 a piece (<18>), 3 an item (<1A>) and 4 a name drawn from another file (not read).
static const uint32_t BB_SLOT = 0x20u, BB_CLASS_AT = 0x24u, BB_CLASS = 0x089CEEE0u, BB_QUEUE = 0x48u;
static const uint32_t BB_ENTRY = 0x1Cu, BB_COUNT = 0xD4u, BB_MAX = 5u, BB_CHEST = 12u;
struct BbEntry { uint32_t handle, table, line, argc; int32_t value; };
static BbEntry g_bbLast[BB_MAX];
static uint32_t g_bbLastN = 0;
static void BbReset(void) { g_bbLastN = 0; }
static uint32_t BbObject(void)
{
    uint32_t ui = u32(BOARD_UI_HOLDER);
    if (!Aligned(ui)) return 0;
    uint32_t blk = u32(ui + BOARD_UI_TEXT);
    if (!Aligned(blk)) return 0;
    uint32_t o = u32(blk + BB_SLOT);
    return Aligned(o) && u32(o + BB_CLASS_AT) == BB_CLASS ? o : 0;
}
// The words of a filed banner; false for one that can't be built.
static bool BbText(const BbEntry& e, char* out, size_t cap)
{
    out[0] = 0;
    uint32_t tbl = PakTable(e.handle, e.table);
    if (!tbl) return false;
    ResArg a[1];
    if (e.argc == 0) return TblRender(tbl, (int) e.line, a, 0, out, cap);
    if (e.argc != 1 || e.table != BB_CHEST || e.line > 3u) return false;
    a[0] = e.line <= 1u ? ResArg{ 0, e.value, 0 } : ResArg{ 1, e.value, 0 };
    return TblRender(tbl, (int) e.line, a, 1, out, cap);
}
// A banner is spoken as the object takes it off the queue to draw it.
static void BbFrame(void)
{
    uint32_t o = BbObject();
    if (!o) { BbReset(); return; }
    uint32_t n = u32(o + BB_COUNT);
    if (n > BB_MAX) { BbReset(); return; }
    BbEntry now[BB_MAX];
    for (uint32_t i = 0; i < n; i++) {
        uint32_t e = o + BB_QUEUE + BB_ENTRY * i;
        now[i] = { u32(e + 4u), u32(e + 8u), u32(e + 0xCu), u32(e + 0x14u), (int32_t) u32(e + 0x10u) };
    }
    if (n < g_bbLastN) {
        char line[640], one[320];
        size_t len = 0;
        line[0] = 0;
        for (uint32_t k = 0; k < g_bbLastN - n; k++) {
            if (!BbText(g_bbLast[k], one, sizeof one)) continue;
            int w = snprintf(line + len, sizeof line - len, "%s%s", len ? " " : "", one);
            if (w > 0 && (size_t) w < sizeof line - len) len += (size_t) w;
        }
        if (len) SayBoard(line, oga::Priority::Normal);
    }
    for (uint32_t i = 0; i < n; i++) g_bbLast[i] = now[i];
    g_bbLastN = n;
}

static void OnFrame(void)
{
    TalkFrame();
    MsgFrame();                       // battle lines speak whatever else owns the frame
    BannerFrame();
    BbFrame();
    ResultFrame();
    GrowthFrame();
    TutFrame();
    EndFrame();
    PreFrame();
    VsFrame();
    OiFrame();
    NextFrame();
    SubtitleFrame();
    PauseFrame();
    FieldBoxFrame();
    ManualFrame();
    CustFrame();
    StmFrame();
    CatFrame();
    g_frameNo++;
    if (DlgFrame()) return;         // the PSP's own Load screen or message box covers the game
    TitleCardFrame();
    TalkPromptFrame();
    WallBumpFrame();
    if (BoardFrame()) { GuideReset(); return; }         // gateway board mode owns its frames
    if (BattleFrame()) { GuideReset(); return; }        // a live fight owns its frames
    if (FieldPlayer()) { GuideMapWatch(); ObstacleAheadFrame(); MapFrame(); GatePanelFrame(); return; }   // on the field no menu watch applies
    g_gwSaid = -1;
    GuideReset();
    StoryFrame();
    bool qb = QbFrame();             // Quick Battle's screens write over the start menu's arena
    qb = QsFrame() || qb;
    qb = PtyFrame() || qb;
    qb = PsFrame() || qb;
    qb = OptFrame() || qb;
    qb = FcFrame() || qb;
    qb = OrFrame() || qb;
    qb = OreFrame() || qb;
    int t = g_titleMute ? -1 : TitleIndex();
    if (t != g_lastTitle) {
        g_lastTitle = t;
        if (t >= 0) SayTitle(t, oga::Priority::Normal);
    }
    int name = NameStep();
    if (name != g_lastName) {
        g_lastName = name;
        if (name == NAME_MSG) SayLine(kNickMsg, oga::Priority::Normal);
        if (name == NAME_KBD) {
            g_kbd.inputType = (int) KbdInputType();
            g_kbd.enter();
            NameText(g_lastNameText, sizeof g_lastNameText);
            g_kbd.seed(g_lastNameText);
            char line[NAME_TEXT_MAX * 4 + 112];
            KbdArrivalLine(line, sizeof line, false);
            SayLine(line, oga::Priority::Normal);
        } else {
            g_kbd.reset();
        }
    } else if (name == NAME_KBD) {
        char now[NAME_TEXT_MAX];
        NameText(now, sizeof now);
        if (strcmp(now, g_lastNameText) != 0) {
            char line[NAME_TEXT_MAX * 4 + 112];
            KbdEditLine(g_lastNameText, now, line, sizeof line);
            strcpy(g_lastNameText, now);
            g_kbd.resync(now);
            SayGrouped(line, "osk", oga::Priority::High);
        }
    }
    int si = -1;
    const SetupScreen* sc = SetupNow(&si);
    int sid = sc ? (int) sc->id : -1;
    if (sid != g_lastSetupId || si != g_lastSetupIdx) {
        int prevId = g_lastSetupId;
        g_lastSetupId = sid; g_lastSetupIdx = si;
        if (sc) {
            bool withPrompt = sid != prevId || KeepPrompt();
            SaySetup(sc, si, withPrompt, oga::Priority::Normal);
            g_promptQueued = withPrompt;
        }
    }
    // The settings block fills a few frames after id 25 appears (4 on the disc), so the
    // arrival line waits for the value, up to LANG_WAIT_FRAMES, before giving the heading alone.
    int li = LangIndex();
    if (li != g_lastLang) {
        int prev = g_lastLang;
        g_lastLang = li;
        if (prev == -2 && li != -2) g_langWait = 0;
        if (li >= 0 && (g_langWait >= 0 || KeepPrompt())) { SayLang(li, oga::Priority::Normal); g_langWait = -1; g_promptQueued = true; }
        else if (li >= 0) SayLine(kLangs[li], oga::Priority::Normal);
        if (li == -2) g_langWait = -1;
    }
    if (li == -1 && g_langWait >= 0 && ++g_langWait >= LANG_WAIT_FRAMES) {
        SayLang(-1, oga::Priority::Normal);
        g_langWait = -1;
        g_promptQueued = true;
    }
    int xi = XferIndex();
    if (xi != g_lastXfer) {
        int prev = g_lastXfer;
        g_lastXfer = xi;
        if (xi >= 0) {
            bool withPrompt = prev < 0 || KeepPrompt();
            SayXfer(xi, withPrompt, oga::Priority::Normal);
            g_promptQueued = withPrompt;
        }
    }
    int m = (sc || qb) ? -1 : MainIndex();
    int quit = m >= 0 ? QuitIndex() : -1;
    if (quit != g_lastQuit) {
        if (quit >= 0) SayQuit(quit, g_lastQuit < 0, oga::Priority::Normal);
        g_lastQuit = quit;
    }
    int sub = m >= 0 ? SubIndex() : -2;
    if (quit >= 0 || g_stmKey >= 0) {         // the start menu's manual or a notice: its own lines
        g_lastMain = m;                       // the main row under the box is not said again
        g_mainWait = -1;
    } else if (sub >= 0) {
        if (sub != g_lastSub) SaySub(sub, oga::Priority::Normal);
        g_lastSub = sub;
        g_lastMain = m;
        g_mainWait = -1;
    } else if (sub == -1) {
        g_lastMain = m;                       // a submenu fading in or out, or its cursor between rows
        g_mainWait = -1;
    } else {
        // Back from a submenu the main row is said again, once the main rows are drawn.
        // A submenu's own screen (Quick Battle) hides the whole menu: that is leaving, and the
        // menu's return is an arrival.
        bool hidden = m >= 0 && MenuSlot(kMainRows[m].slot);
        for (int i = 0; hidden && i < 7; i++) hidden = !MenuLit(i);
        if (hidden) { g_lastSub = -2; g_lastMain = -1; g_mainWait = -1; }
        bool back = g_lastSub >= 0 && m >= 0 && MenuLit(kMainRows[m].slot);
        if (g_lastSub < 0 || back || m < 0) g_lastSub = -2;
        // Back from a submenu's screen (Quick Battle) the main rows are drawn 14 frames before
        // the submenu's (measured on the disc), so on arrival the main row waits for a submenu.
        bool wait = false;
        if (m >= 0 && g_lastMain < 0 && !back) {
            if (g_mainWait < 0) g_mainWait = 0;
            wait = ++g_mainWait < MAIN_WAIT;
        }
        if (!wait && (m != g_lastMain || back)) {
            g_lastMain = m;
            g_mainWait = -1;
            if (m >= 0 && (MainShowing(m) || MenuSlot(kMainRows[m].slot))) SayMain(m, oga::Priority::Normal);
        }
    }
    int c = (sc || m >= 0) ? -1 : ConfigIndex();
    if (c != g_lastCfg) {
        g_lastCfg = c;
        if (c >= 0) SayLine(kCfgEntries[c], oga::Priority::Normal);
    }
    // Data Config's list says its question on arrival (from the start menu, or back from a
    // row's own screen with the new value), then the row; the box and the "changed." line on top.
    int dc = DcfgIndex();   // never with the main menu: its submenu holds 8 in the substate
    if (dc != g_lastDcfg) {
        int prev = g_lastDcfg;
        g_lastDcfg = dc;
        if (dc >= 0) {
            bool withPrompt = prev < 0 || KeepPrompt();
            SayDcfg(dc, withPrompt, false, oga::Priority::Normal);
            g_promptQueued = withPrompt;
        }
    }
    int bx = DcfgBox();
    if (bx != g_lastDcfgBox) {
        int prev = g_lastDcfgBox;
        g_lastDcfgBox = bx;
        if (bx >= 0) SayDcfgBox(prev < 0, oga::Priority::Normal);
    }
    // No (or Circle) shuts the box (substate 6 for 12 frames, then 0) and leaves the row's
    // screen with its cursor where it was: said again. Yes goes from 6 to 0x80 instead.
    uint32_t ds = (sc && (sc->id == 10u || sc->id == 12u)) ? u32(NAME_SUB) : 0xFFFFFFFFu;
    if (ds != g_lastDcfgSub) {
        if (ds == 0u && g_lastDcfgSub == DCFG_SUB_SHUT) SaySetup(sc, si, true, oga::Priority::Normal);
        g_lastDcfgSub = ds;
    }
    const char* dd = DcfgDone();
    if (dd != g_lastDcfgDone) {
        g_lastDcfgDone = dd;
        if (dd) SayLine(dd, oga::Priority::Normal);
    }
}

static void Command(oga::Command cmd)
{
    if (KbdCommand(cmd)) return;
    if (DlgCommand(cmd)) return;
    if (cmd == oga::Command::Guide) { GuideOnField(); return; }
    if (cmd == oga::Command::WhereAmI || cmd == oga::Command::MenuState) {
        if (SayDlg(oga::Priority::High)) return;
        if (SayPause(true, oga::Priority::High)) return;
        if (SayFieldBox(true, oga::Priority::High)) return;
        if (SayManual(true, true, oga::Priority::High)) return;
        if (SayCust(true, oga::Priority::High)) return;
        if (SayResult(oga::Priority::High)) return;
        // A conversation box over the board (a line after a chest, addendum 84's runner) is
        // what waits for Cross, so it comes before the disc she stands on (addendum 139).
        if (TalkLive() && (SayNarration(oga::Priority::High) || SayTalkMenuRow(oga::Priority::High) || SayTalkBox(oga::Priority::High))) return;
        int bg = -1;
        const BoardDef* bdef = nullptr;
        int bst = BoardCtrlState();
        if ((bst == 20 || bst == 21) && BoardCells(&bg, &bdef)) {
            char bl[512];
            // An open Engage prompt, or the disc under the Scan Mode cursor, before the disc
            // she stands on (addendum 131).
            int fg = GridForRecord(u32(BOARD_FOCUS));
            bool finish = false;
            if (BoardPromptUp(BoardMode()) && fg >= 0 && fg != bg && BoardPromptLine(bdef, fg, bl, sizeof bl, &finish)) {
                SayBoard(bl, oga::Priority::High);
                return;
            }
            int sg = GridForRecord(u32(BOARD_SCAN_PTR));
            if (sg >= 0) {
                BoardScanLine(bdef, sg, bl, sizeof bl);
                if (bl[0]) { SayBoard(bl, oga::Priority::High); return; }
            }
            BoardArrival(bdef, bg, bl, sizeof bl);
            if (bl[0]) { SayBoard(bl, oga::Priority::High); return; }
        }
        if (SayOi(oga::Priority::High) || SayVs(oga::Priority::High)) return;
        if (SayNextPrompt(oga::Priority::High)) return;
        if (SayTutorial(oga::Priority::High)) return;
        if (SayPreLine(oga::Priority::High)) return;
        if (SayBattleStatus()) return;
        if (TalkLive() && (SayNarration(oga::Priority::High) || SayTalkMenuRow(oga::Priority::High) || SayTalkBox(oga::Priority::High))) return;
        if (SayFightEnd(oga::Priority::High)) return;
        int t = g_titleMute ? -1 : TitleIndex();
        if (t >= 0) { SayTitle(t, oga::Priority::High); return; }
        if (SayDcfgBox(true, oga::Priority::High)) return;
        int si = -1;
        const SetupScreen* sc = SetupNow(&si);
        if (sc) { SaySetup(sc, si, true, oga::Priority::High); return; }
        int li = LangIndex();
        if (li != -2) { SayLang(li, oga::Priority::High); return; }
        int xi = XferIndex();
        if (xi >= 0) { SayXfer(xi, true, oga::Priority::High); return; }
        int ns = NameStep();
        if (ns == NAME_MSG) { SayLine(kNickMsg, oga::Priority::High); return; }
        if (ns == NAME_KBD) {
            char line[NAME_TEXT_MAX * 4 + 96];
            KbdArrivalLine(line, sizeof line, true);
            SayLine(line, oga::Priority::High);
            return;
        }
        char ml[96];
        if (MapLine(ml, sizeof ml)) { SayLine(ml, oga::Priority::High); return; }
        if (FieldPlayer()) { SayField(true); return; }
        if (SayStory(oga::Priority::High)) return;
        if (SayOpt(oga::Priority::High)) return;
        if (SayQb(oga::Priority::High) || SayQs(oga::Priority::High) || SayPty(oga::Priority::High) || SayPs(oga::Priority::High) || SayFc(oga::Priority::High) || SayOr(oga::Priority::High) || SayOre(oga::Priority::High)) return;
        if (SayStm(oga::Priority::High)) return;
        if (SayCat(oga::Priority::High)) return;
        int m = MainIndex();
        int quit = m >= 0 ? QuitIndex() : -1;
        if (quit >= 0) { SayQuit(quit, true, oga::Priority::High); return; }
        int sub = m >= 0 ? SubIndex() : -2;
        if (sub >= 0) { SaySub(sub, oga::Priority::High); return; }
        if (m >= 0) { if (MainShowing(m) || MenuSlot(kMainRows[m].slot)) SayMain(m, oga::Priority::High); return; }
        int c = ConfigIndex();
        if (c >= 0) { SayLine(kCfgEntries[c], oga::Priority::High); return; }
        int dc = DcfgIndex();
        if (dc >= 0) { SayDcfg(dc, true, true, oga::Priority::High); return; }
        if (SaySceneWhere(oga::Priority::High)) return;
        SayLine("Not on the field.", oga::Priority::High);
    }
    if (cmd == oga::Command::NextAlly || cmd == oga::Command::NextEnemy) {
        char line[64];
        if (FoeWhereLine(line, sizeof line)) SayLine(line, oga::Priority::High);
    }
}
static bool Ready(void) { return g_host && BuildOk(); }
bool FieldLiveForTest(void) { return FieldPlayer() != 0; }
int TitleIndexForTest(void) { return TitleIndex(); }
static void Detach(void) { g_host = nullptr; g_hud = 0; g_hudScan = HUD_SCAN_START; BattleReset(); g_lastTitle = -1; g_lastName = 0; g_lastNameText[0] = 0; g_kbd.reset(); g_lastCfg = -1; g_lastSetupId = -1; g_lastSetupIdx = -1; g_lastDcfg = -1; g_lastDcfgBox = -1; g_lastDcfgDone = nullptr; g_lastDcfgSub = 0xFFFFFFFFu; g_lastMain = -1; g_lastSub = -2; g_lastQuit = -1; g_mainWait = -1; g_lastLang = -2; g_lastXfer = -1; g_langWait = -1; g_promptQueued = false; BoardReset(); g_boardWasLive = false; g_boardSeenOff = false; g_boardFight = false; g_boardFightFrames = 0; g_lastTalkBox = 0; g_lastTalkRow = -1; g_lastTalkMenu = 0; g_talkBoxQueued = false; g_lastNarration = 0; MsgReset(); g_msgScan = HUD_SCAN_START; BannerReset(); BbReset(); ResultReset(); GrowthReset(); TutReset(); EndReset(); PreReset(); NextReset(); VsReset(); SubtitleReset(); PauseReset(); ManualReset(); CustReset(); StoryReset(); QbReset(); QsReset(); PtyReset(); PsReset(); DlgReset(); OptReset(); FcReset(); OrReset(); OreReset(); g_stmKey = -1; CatReset(); ShopReset(); }

} // namespace dissidia012

extern const Adapter kDissidia012;  // extern first: namespace-scope const is otherwise internal
const Adapter kDissidia012 = {
    "dissidia012",
    "Dissidia 012 Final Fantasy",
    "ULUS10566",
    dissidia012::Attach,
    dissidia012::OnFrame,
    dissidia012::Command,
    dissidia012::Ready,
    dissidia012::Detach,
    dissidia012::CueSnapshotFill,
    "Menus: title, setup, the nickname keyboard (Latin), Subtitle Language and the Prologus transfer, "
    "the start menu with its help lines and submenus, Save and Quit, the Load screen and firmware message "
    "boxes, all 26 Options rows with their defaults box and Battle Tutorial pages, Data Management's Save "
    "and Delete screens, Data Config (its eight rows and their values, Play Plan's five values included) and its Party Settings, Friend Card Settings (with its ghost panel's Level, Rank and Behavior), Original Rules and rule "
    "editor, the Help Manual, the start menu's notices and manual and the pause menus; Customization "
    "(banners, list, Abilities' slots and lists, Equipment and Accessories' slots, item lists and sorts, "
    "Assist, Adjust Level, Summons' first list, the Shop) and the PP Catalog; Story Mode (scenario select, "
    "chapter cards with lead and level, chapter notices, Report pages with aqua terms and story boxes, "
    "story subtitles, narration, field dialogue, Player Select party order); gateway boards (discs and "
    "neighbours, Engage prompts, Scan cursor, KP and Gil changes, chests, pieces, finishes, tabled for Main "
    "Scenario 012 with its Epilogue and optional blue gateways, and for Main Scenario 013 through Chapter 7 "
    "complete, Chapter 8's four boards, and the Epilogue's ten boards, and for Scenario 000's "
    "opening gateways, the Gateway to Departure, the Gateway of Good and Evil, Beyond the Continent, Encounters and Treason, Frozen Continent and the Gateway of Melting Snows); the field (position, gateways with on-foot "
    "routes, region gates listed as an unnamed Gateway, light-orbs, talk prompts, the R3 Guide cycle and beacon, wall ""and cliff warnings); battle "
    "(health beeps and milestones, BREAK, the message line, pop-up banners, Paradigm, Cecil's form, Vaan's "
    "weapons, EX and Assist gauges, assist name, Assist Lock timer, lock-on beacon, the foe query's "
    "distance, way and height, voiced pre-fight line, VS screen, Opponent Info with stats, gear, effects and "
    "Battlegen items, tutorial pages, Victory or Defeat with the winner's line, results and level ups); "
    "Quick Battle (1-on-1 and Party) selection, setup and VS; and the tutorial's picture pages",
    "Dissidia 012 Final Fantasy, USA (ULUS10566). Where Am I reads the current screen: field position "
    "with gateways, on-foot routes and orbs; the disc you stand on and its neighbours on a board; the "
    "highlighted row with its place and help in menus; battle HP and Bravery with both fighters' names (a "
    "manikin foe named by the battle's own manikin line), EX and Assist gauges, assist name, "
    "Paradigm, weapon, form and Stage Bravery; a story scene's subtitle; a Report page, shop row, PP Catalog "
    "row, Options row, Load screen or message box. Guide (R3) steps the field targets (nearest gateways, then "
    "orbs, then a talk-prompt NPC) with on-foot routes; Next Ally or Next Enemy gives the foe's distance, "
    "camera-relative side and height in a fight. Speech: the title, setup and keyboard (Latin keys and typed "
    "letters; the L and R keyboards are not tracked), the start menu and submenus, Save and Quit, the Load "
    "screen, message boxes, the firmware Save list raised by an autosave, Options' rows and values, Battle "
    "Tutorial pages opened from Options, Data Management's Save and Delete, Data Config's rows and its Party "
    "Settings, Friend Card Settings, Original Rules and rule editor, the Help Manual and start-menu notices. "
    "In battle, each hit plays a beep pitched by the health left (foe right, you left), health milestones and "
    "BREAK are spoken, the message line and pop-up banners are read, Paradigm, Cecil's form, Vaan's weapon, "
    "the EX and Assist gauges (with EX gauge full and Assist ready calls), the assist's name, the Assist Lock timer, Victory or Defeat with the winner's "
    "line, results and level ups are read; with battle cues on, a centred lock-on pulse quickens as the foe "
    "nears. Story scenes read subtitles and narration; story boards announce discs, prompts, Scan, chests, "
    "pieces, Stigma finishes and banners, and 112 boards are tabled for Main Scenario 012 (with the Epilogue "
    "and its optional blue gateways) and for Main Scenario 013: Chapters 1 through 10 (Chapters 8, 9 and 10 "
    "each with their own gateway boards, including Chapter 9's Confinement and Flight, Gateway of Sullen "
    "Eyes (repeatable) and Inherited Memories, and Chapter 10's Gateway of the Damned, Southern Lufenia "
    "Gateway, Conquered Trials Gateway, Conflicting Virtues and Pervasive Sorrow) and the Epilogue's ten "
    "boards (To a Foreign World, Gateway of Artificial Life, Inherited Memories, Confinement and Flight, "
    "Gateway of Infernos, Pervasive Sorrow, Solitary Salvation, and Edge of Discord's three floors). "
    "Chapter 9's Gateway of the Great Will (16 discs, entry 40, Stigma 4), its Ryukahn Gateway (18 discs, "
    "entry 42, Stigma 2, walked on foot across Shinryu's Isle's mainland through gate key 75) and its "
    "Gateway of Artificial Life (20 discs, entry 30, finish Exdeath Lv 25 on 36, the chapter ending and "
    "ending scene played) are tabled from their live walks; Scenario 000 (Confessions of the Creator) is "
    "entered through its Player Select and \"Depart on a journey?\" and its Gateway to Departure board is "
    "tabled from its live walk (14 discs, entry A, Emblems on B, E and I1, Fleeting Flash Lv 39 on C, "
    "Idle Sky Pirate Lv 39 on F, a three-round Lv 51 party on I2, the Stigma on H, the assist on J) and "
    "the Gateway of Good and Evil (20 discs, entry 32, Stigma 15, seven battles, all won live) and "
    "Beyond the Continent (19 discs, entry 30, Stigma 50, six battles won, its gate panel KP chance Win within 30 seconds) and Encounters and Treason beyond the Land of Discord region gate (012's 24-disc board without the pieces 012 puts on 30 and 34) and Frozen Continent on the third field (18 discs, entry 21, Stigma 3, four two-round party battles), a live "
    "battle piece with no table entry reading \"piece\" and never \"empty\", "
    "and Chapters 6, 7, 8 and 10 and the Epilogue were each walked through their ending; the Epilogue was walked to its ending, the credits and the post-clear shell: "
    "the scenario list gains Reports as 4 of 4 (20 reports, pages and aqua terms; the report list's count at block+0x320 bounds it, 6 on the old save in 012's Chapter 6 and 20 on the 100% save, and locked reports are absent from the list rather than shown locked), the Epilogue card stays "
    "selectable at Difficulty 6 of 6, and the PP Catalog System tab stays as it was. Assist, emblem and item "
    "discs on the Epilogue gateway boards are named live from the game's pak (the assist is random per entry). "
    "Customization reads its banners, list, character select list, Abilities' slots and lists, Equipment and "
    "Accessories' ten slots and item lists with sorts, Assist, Adjust Level, Summons' first list and the Shop "
    "(stats preview, trade material counts, the Sort dialog and the Other category); "
    "the field Moogle Shop (ctrl state 13) reads its four categories (Equipment, Accessories, Summonstones, "
    "Skills) with KP prices, the gear effect and accessory box text, the summonstone and skill descriptions, "
    "the quantity and equip boxes and its own Help Manual; "
    "the PP Catalog reads all five tabs, the Complete percentage, its rows' NEW and a tab's NEW, the buy box and the unlock page, and the System tab's Main Scenario: An Untold Tale bought from an unbought state for 2000 PP with its not-enough-PP row, confirmation, bought row and Complete percentage going 99 to 100. Quick Battle (1-on-1 and Party) "
    "selection, job settings, battle setup and VS/Opponent Info are read. Not read yet: the rest of Scenario 000 "
    "(An Untold Tale) beyond its Player Select, the Land of Discord field (Gateway to Departure, Gateway of Good and Evil, Beyond the Continent) "
    "and the next field's Encounters and Treason (the remaining Scenario 000 areas were not entered; the fields' armed gateways are named by the field reader), "
    "the rest of Main Scenario 013 (Chapter 8 is walked end to end through its Kuja boss, ending "
    "and clear, and a fresh boot lists Chapter 9 - A Treasure Hunt unlocked; Chapter 9 is walked through its "
    "opening board, Confinement and Flight, Gateway of Sullen Eyes, its Inherited Memories board and the "
    "Golbez boss, and its Gateway of the Great Will board through the Stigma scene and back to the field "
    "(the chapter's post-Golbez field is spot 86, whose Teleport Stone warp lands on Shinryu's Isle spot 84; "
    "the story-step callback that arms the Great-Will gate key does not fire on this completed-save "
    "replay, so the warp was driven with the gate key restored on spot 84; the island-to-mainland "
    "crossing is the P_kaname_02 smash then Triangle on its south side (Q_grind_02 rides to the "
    "mainland at (289,343)), driven with the break words restored because Bartz's field attack "
    "(Hazard Raid) sets the smash hit bit at 3 to 5 units but the break is refused by the attack's "
    "entity check on this save; the walk to Gateway of Artificial Life ran with the break words restored "
    "and the chapter ending played on the completed-save replay without a clear card read; the field "
    "Moogle Shop's Sort menu (Triangle, shop state 10) now reads its help line, as does Customization's; its "
    "character popup (Square, Can be equipped by) is named, not read; "
    "the object set spot 127 of the field's object-set table was found "
    "to be Scenario 000's Land of Discord, not Chapter 9's, and the only two spots that place the Teleport Stone (120 and 127) both load Scenario 000's gate set on a plain reload (addendum 186); Chapter 10 was walked on the completed save through its card, play box, six "
    "gateway boards, ending and clear card (its clear state past the selection card was not inspected); the Epilogue's "
    "credits read only the ending's last subtitle (the credits text itself is not read; Start then Skip Cutscene "
    "leaves them), no cleared marker is read for the Epilogue card after the clear, re-entering the completed "
    "Epilogue card from the save was not walked, and the PP Catalog's Confessions of the Creator auto-unlock "
    "after finishing 013 (its purchase from an unbought state was walked by clearing the item's bought and new flags on the 100% save); the floating-island gateways are "
    "reached by the quickmove rails - stand at a rail endpoint on the ground and press Triangle - which the Guide "
    "still reports as no way on foot; Gateway to the Shrine could not be entered), the Teleport Stone's "
    "Destination list and Teleport? Yes/No box (a teleport stone opens the map screen and it says only Map. Back. Circle.), the chapter-ending movies (they never finish under the headless core), Arcade, Labyrinth, the "
    "Communications Mode screens, Creation and Museum themselves, the deeper Summons screens, the shop's "
    "Can be equipped by popup, Sell's CP-item refusal, the Battlegen chance on Opponent Info (computed at "
    "draw time, only transiently held), and the fresh "
    "scenario unlock screens. Only an Android emulator and the host suite have run it: a physical phone, iOS, "
    "a screen reader on device and the beacon tones on hardware are not proven.",
};

} // namespace oga
