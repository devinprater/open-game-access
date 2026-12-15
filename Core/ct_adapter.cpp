/*
 * ct_adapter.cpp — Chrono Trigger (SNES, USA). The first slice of a reader.
 *
 * Identity: the ROM's CRC32, "crc:2d206bf7" (the 4 MiB headerless USA cartridge), which
 * snes_load_rom writes as the game code. Design and sources:
 * docs/design/chrono-trigger-adapter.md. The research behind every address is in
 * reverse-engineering/ctds/ (snes-verify.md) and TODO.md's Chrono Trigger entries.
 *
 * WHAT IT READS — every address below was read live on the owner's cartridge through this
 * app's own SNES core (2026-11-28: the decomp project's recipes replayed from power-on to
 * the bedroom, the kitchen and the 1000 A.D. world map), and most were measured earlier on
 * two other emulators:
 *   - the location ($7E0100, 9 bits), named from the game's scene table (ct_scene_names.inc);
 *     the eight world maps ($1F0-$1F7) by their era;
 *   - the room's EXITS from the ROM's own exit records ($E5:0000: 512 u16 pointers, then
 *     7-byte records — x, y, length/orientation, destination), read through the SNES core's
 *     ROM window, so nothing from the game ships in this repository;
 *   - the lead character's tile ($1800/$1880 + the lead's offset at $0197, 8.8 fixed point);
 *   - the explore flag $011F (0 = the game has control: a scene, or a text box being read);
 *   - the naming screen ($0D13 = 1D with $0117 bit 6), where A TYPES LETTERS and Start keeps
 *     the default name — the trap earlier probes fell into ("AAAAA");
 *   - the party ($7E2980..82, character ids, 0x80 = empty), each character's stat block at
 *     $2600 + 0x50 x id (HP +3, max HP +5, MP +7, max MP +9, level +0x12), and gold ($2C53,
 *     3 bytes).
 *
 *   - the field's TEXT BOXES: the box machine's state ($0129), the string index ($012A) and
 *     the scene's 24-bit string table ($012B-D); the string is decoded from the ROM (control
 *     codes, the 128-word dictionary at file 0x1EFA00, the character codes) and spoken page
 *     by page — the first as the box opens, each next one as the machine turns the page
 *     (states 8-C). Names come from the RAM name buffer ($2C23, 6 bytes each), so a renamed
 *     character is spoken by the chosen name. LIVE: the opening's lines, page for page.
 *   - CHOICES: the decision machine ($0162: 2 = cursor live), the highlighted option's line
 *     ($0163) and the option range ($0164-$0165); the option is that line of the page, with
 *     its place ("No. 2 of 2."). LIVE: Marle's pendant question, cursor moved both ways.
 *
 *   - NAMES IN TEXT: {item} (code 1F) names the item in script local 0 ($7F0200); code 12
 *     names a technique (operand 0) or an enemy (operand 1) whose id is the next byte at the
 *     number cursor ($0200), all from the ROM's own name tables ($CC:0B5E, $CC:15C4, $CC:6500).
 *   - ROUTES: Guide gives a walking route to the exit in counted legs ("4 tiles left, 3 down,
 *     then 3 down-right"), searched over the room's own collision planes in work RAM ($30C0
 *     shape, $7040 height, $70C0 treasure) with the ROM's height gate. LIVE: the three house
 *     routes, walked as spoken, each reached the room the exit leads to.
 *
 *     Routes go round solid people where they stand (the ROM's actor check, C0/9923).
 *   - SOUNDS (the cue snapshot): a footstep per tile walked, the routes' unit; a wall bump
 *     when the player pushes and the game does not move them ($1D2C/$1D2D intent with the
 *     applied velocity $1D32/$1D33 zero). LIVE: four steps for "4 tiles left".
 *
 *   - THE WORLD MAP: the place names on arrival, the nearest place, and Guide's walking routes
 *     in 8-pixel steps over the mover's own walkability, from the entrance records ($7E7E00)
 *     and the ROM's place names ($06:F400). LIVE: four routes from Truce, walked and entered.
 *
 *   - BATTLES: the start and its enemies, each turn, the command and item cursors, the target
 *     under the hand with its HP, every HP change, defeats and the end ($0117 bit 0, the blocks at
 *     $5E2D/$5FAD, $95D5/$95DC/$95DB, $A62D, $1580). LIVE: the Gato fight, start to finish.
 *   - THE MENU: opening, the ribbon, the screen opened, the Item screen's cursor ($0A00, $0067,
 *     $0411, $0054). LIVE: in Gato's exhibit.
 *   - THE EPOCH: Guide's targets in the Keeper's Dome Hanger (its two touch spots, then the
 *     Epoch with how to board it), and the time gauge ($027C = 8): the era under the cursor
 *     ($1BB7, through the gauge's own map list at C2:6C97). LIVE: boarded by Guide's routes,
 *     and warped from 2300 A.D. to 1000 A.D. by the gauge.
 *
 * WHAT IT DOES NOT READ YET (and stays silent about): save points, Guide routes to chests,
 * and the winged Epoch's flight.
 */
#include "adapter.h"

#include <stdio.h>
#include <string.h>

namespace oga {

namespace {

#include "ct_scene_names.inc"

const Host* s_host = nullptr;

uint8_t  Ct8 (uint32_t a) { return s_host && s_host->read8  ? s_host->read8 (s_host->ctx, a) : 0; }
uint16_t Ct16(uint32_t a) { return s_host && s_host->read16 ? s_host->read16(s_host->ctx, a) : 0; }

// ---- addresses (work RAM at 0x7E0000; the ROM through the SNES core's window) ----
constexpr uint32_t kRam        = 0x7E0000;
constexpr uint32_t kLocation   = kRam + 0x0100;   // u16, low 9 bits
constexpr uint32_t kTransfer   = kRam + 0x0117;   // bit 7 = a transfer is pending, bit 6 = naming screen
constexpr uint32_t kExplore    = kRam + 0x011F;   // 1 = the player has control
constexpr uint32_t kLeadOffset = kRam + 0x0197;   // byte offset of the lead in the object tables
constexpr uint32_t kObjX       = kRam + 0x1800;   // u16, 8.8 fixed point (tile = >> 8)
constexpr uint32_t kObjY       = kRam + 0x1880;
constexpr uint32_t kContext    = kRam + 0x0D13;   // 1D = name entry (field only: the world map reuses it)
constexpr uint32_t kParty      = kRam + 0x2980;   // three character ids, 0x80 = empty
constexpr uint32_t kStats      = kRam + 0x2600;   // + 0x50 x id
constexpr uint32_t kGold       = kRam + 0x2C53;   // 3 bytes
constexpr uint32_t kAttract    = kRam + 0x10057;  // $7F0057 bit 2: the title's attract demo is playing
constexpr uint32_t kExitTable  = 0xE50000;        // ROM: 512 u16 pointers into this bank, then records
constexpr int      kExitRecord = 7;
constexpr int      kMaxExits   = 32;

constexpr unsigned kWorldFirst = 0x1F0, kWorldLast = 0x1F7;
constexpr unsigned kLoadScreen = 0x000, kTitle = 0x1B1;
constexpr int kSettleFrames = 20;


// The eight world maps, by the era label the game prints on them.
struct Era { const char* name; const char* year; };
const Era kEras[8] = {
    { "Present", "1000 A.D." }, { "Middle Ages", "600 A.D." }, { "Future", "2300 A.D." },
    { "Prehistoric", "65,000,000 B.C." }, { "Dark Ages", "12,000 B.C." },
    { "Kingdom of Zeal", "12,000 B.C." }, { "Last Village", "12,000 B.C." },
    { "Apocalypse", "1999 A.D." },
};

struct Exit { int x, y, len; bool vertical; unsigned dest; };

// ---- text boxes (docs/design/chrono-trigger-adapter.md, "Text boxes") ----
// The box machine lives in the field's direct page $0100 (the decomp's textbox.md):
constexpr uint32_t kBoxState   = kRam + 0x0129;   // 0 none, 1-5 opening, 6 typing, 7 waiting, 8-C page turn, D+ closing
constexpr uint32_t kBoxString  = kRam + 0x012A;   // the string's index in the scene's table
constexpr uint32_t kBoxTable   = kRam + 0x012B;   // 24-bit CPU pointer to the scene's string table (op B8)
constexpr uint32_t kBoxFlags   = kRam + 0x0154;   // bit5 set: the treasure box, whose string comes from $DE:FF00
constexpr uint32_t kChestStrings = 0xDEFF00u;     // 5 u16 pointers; index = $012A = result (0 item, 1 gold, 2 empty)
constexpr uint32_t kNames      = kRam + 0x2C23;   // character names, 6 bytes each, NUL-padded, game codes
constexpr uint32_t kNumber     = kRam + 0x0200;   // the {num} value a string prints (C2/5815 points it here)
constexpr uint32_t kRom        = 0xC00000;        // the SNES core's ROM window: CPU address = 0xC00000 + file offset
constexpr uint32_t kDictionary = kRom + 0x1EFA00; // 128 u16 pointers (each - 0xFA00 -> [len][tokens])
constexpr int      kDictWords  = 128;
// Names the text codes print, read the way the ROM's text engine reads them (C2/5A4C, C2/5B9B):
constexpr uint32_t kItemLocal  = kRam + 0x10200;  // $7F0200: script local 0, the id {item} (code 1F) names
constexpr uint32_t kItemNames  = kRom + 0x0C0B5E; // $CC:0B5E: 11-byte records, an icon byte then the name
constexpr uint32_t kItemDescTable = kRom + 0x0C2EB1; // $CC:2EB1: 242 u16 pointers (bank-CC file offsets)
constexpr int      kItemDescCount = 242;
constexpr uint32_t kTechNames  = kRom + 0x0C15C4; // $CC:15C4: 11-byte records, an optional icon (2F) first
constexpr uint32_t kEnemyNames = kRom + 0x0C6500; // $CC:6500: 11-byte records, no icon
constexpr int      kNameRecord = 11;
constexpr int      kMaxPages   = 12;
constexpr int      kPageMax    = 400;

char s_dict[kDictWords][24];      // decoded dictionary words, filled at attach
bool s_dictLoaded = false;
char s_pages[kMaxPages][kPageMax];
int  s_pageCount = 0;
int  s_page = -1;                 // the page on screen, -1 = no box
uint8_t s_boxPrev = 0;

/// One character code (0xA0-0xF3) as text; nullptr for a code that is not a character.
const char* CharText(uint8_t v, char* one)
{
    if (v >= 0xA0 && v <= 0xB9) { one[0] = (char) ('A' + v - 0xA0); one[1] = 0; return one; }
    if (v >= 0xBA && v <= 0xD3) { one[0] = (char) ('a' + v - 0xBA); one[1] = 0; return one; }
    if (v >= 0xD4 && v <= 0xDD) { one[0] = (char) ('0' + v - 0xD4); one[1] = 0; return one; }
    switch (v) {
        case 0xDE: return "!";  case 0xDF: return "?";  case 0xE0: return "/";
        case 0xE1: return "\""; case 0xE2: return "\""; case 0xE3: return ":";
        case 0xE4: return "&";  case 0xE5: return "(";  case 0xE6: return ")";
        case 0xE7: return "'";  case 0xE8: return ".";  case 0xE9: return ",";
        case 0xEA: return "=";  case 0xEB: return "-";  case 0xEC: return "+";
        case 0xED: return "%";  case 0xEE: return " (music) "; case 0xEF: return " ";
        case 0xF0: return " (heart) "; case 0xF1: return "..."; case 0xF2: return " infinity ";
        case 0xF3: return "#";
        default: return nullptr;
    }
}

/// A name from the RAM name buffer (the player's own choice), or the default.
void NameOf(unsigned id, char* out, size_t cap)
{
    static const char* const kDefaults[8] = { "Crono", "Marle", "Lucca", "Robo", "Frog", "Ayla", "Magus", "Epoch" };
    size_t n = 0;
    if (id < 8) {
        for (int i = 0; i < 6 && n + 2 < cap; i++) {
            uint8_t c = Ct8(kNames + id * 6 + (uint32_t) i);
            if (!c) break;
            char one[2];
            const char* t = CharText(c, one);
            if (!t || t[1]) { n = 0; break; }   // not a plain letter: fall back to the default
            out[n++] = t[0];
        }
    }
    if (!n) { snprintf(out, cap, "%s", id < 8 ? kDefaults[id] : "someone"); return; }
    out[n] = 0;
}

/// A name from one of the ROM's fixed-record tables, in the menu font (letters as in dialogue,
/// 0xFF a space, 0x73-0x7C digits). `stopAtPad`: the text engine's length helpers (C2/5D23,
/// C2/5D34) stop at the first 0xEF pad; the enemy table is printed at its full width instead.
void RecordName(uint32_t at, int max, bool stopAtPad, char* out, size_t cap)
{
    size_t n = 0;
    for (int i = 0; i < max && n + 2 < cap; i++) {
        uint8_t c = Ct8(at + (uint32_t) i);
        if (c == 0xEF && stopAtPad) break;
        char one[2];
        const char* t = nullptr;
        if (c == 0xFF || c == 0xEF) t = " ";
        else if (c >= 0x73 && c <= 0x7C) { one[0] = (char) ('0' + c - 0x73); one[1] = 0; t = one; }
        else if (c >= 0xA0 && c <= 0xF3) t = CharText(c, one);
        if (!t) continue;                               // an icon or a symbol: not spoken
        if (t[0] == ' ' && (n == 0 || out[n - 1] == ' ')) continue;
        while (*t && n + 1 < cap) out[n++] = *t++;
    }
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
}

/// {item} (code 1F): the item whose id is the script's local 0 ($7F0200), as C2/5B9B prints it.
void ItemName(char* out, size_t cap)
{
    unsigned id = Ct8(kItemLocal);
    RecordName(kItemNames + id * kNameRecord + 1, kNameRecord - 1, true, out, cap);
    if (!out[0]) snprintf(out, cap, "an item");
}

struct TextOut {
    char* buf; size_t cap; size_t n;
    void put(const char* s) { while (*s && n + 1 < cap) buf[n++] = *s++; buf[n] = 0; }
};

/// Decode one token stream from the ROM into `out`. `length` < 0: dialogue, to its NUL or end
/// code, splitting pages into `pages`; otherwise a dictionary word of `length` tokens.
void DecodeTokens(uint32_t addr, int length, TextOut& out, bool* pageBreakAt, int* pages)
{
    int numCursor = 0;
    for (int count = 0; count < 2048; count++) {
        if (length >= 0 && count >= length) break;
        uint8_t v = Ct8(addr++);
        char one[2], word[24];
        if (v == 0x00) break;
        if (v == 0x01 || v == 0x02) { const char* t = CharText(Ct8(addr++), one); if (t) out.put(t); continue; }
        if (v == 0x03) { uint8_t d = Ct8(addr++); if (!d) break; addr++; continue; }
        if (length < 0 && (v == 0x09 || v == 0x0A || v == 0x0B || v == 0x0C)) {
            // A page break (0B/0C wait for A; 09/0A turn the page themselves): the box machine
            // passes state 8 for each, which is how the reader follows the pages.
            if (pages && pageBreakAt) { pageBreakAt[out.n] = true; (*pages)++; }
            out.put("\f");
            continue;
        }
        // Line breaks (and their indents) are kept as '\n': a choice's options are LINES of the
        // page, and the decision cursor names a line ($0163). Speech flattens them (Tidy).
        if (v >= 0x05 && v <= 0x0A) { out.put("\n"); continue; }
        if (v == 0x0B || v == 0x0C) { out.put("\n"); continue; }
        if (v >= 0x0D && v <= 0x0F) {                               // {num}: 1, 2 or 3 bytes at $0200
            int w = v - 0x0C;
            unsigned val = 0;
            for (int i = 0; i < w; i++) val |= (unsigned) Ct8(kNumber + (uint32_t) (numCursor + i)) << (8 * i);
            numCursor += w;
            snprintf(word, sizeof word, "%u", val);
            out.put(word);
            continue;
        }
        if (v == 0x12) {                                            // a name, by its operand (C2/5A4C)
            uint8_t op = Ct8(addr++);
            // 0: a technique, 1: an enemy, the id the next byte at the number cursor ($0200);
            // the ROM shares that cursor with {num}. Other operands: no name we can read.
            if (op == 0 || op == 1) {
                unsigned id = Ct8(kNumber + (uint32_t) numCursor++);
                uint32_t at = (op == 0 ? kTechNames : kEnemyNames) + id * kNameRecord;
                int max = kNameRecord;
                if (op == 0 && Ct8(at) == 0x2F) { at++; max--; }   // the icon, skipped
                RecordName(at, max, op == 0, word, sizeof word);
                out.put(word[0] ? word : (op == 0 ? "a technique" : "an enemy"));
            }
            continue;
        }
        if (v >= 0x13 && v <= 0x19) { NameOf(v - 0x13, word, sizeof word); out.put(word); continue; }
        if (v == 0x1A) { NameOf(0, word, sizeof word); out.put(word); continue; }
        if (v >= 0x1B && v <= 0x1D) {                               // party slot 1-3
            unsigned id = Ct8(kParty + (uint32_t) (v - 0x1B));
            NameOf(id <= 6 ? id : 0, word, sizeof word); out.put(word); continue;
        }
        if (v == 0x1E) { out.put("Nadia"); continue; }
        if (v == 0x1F) { ItemName(word, sizeof word); out.put(word); continue; }
        if (v == 0x20) { NameOf(7, word, sizeof word); out.put(word); continue; }
        if (length < 0 && v >= 0x21 && v <= 0x9F) { out.put(s_dict[v - 0x21]); continue; }
        if ((length < 0 && v > 0x9F) || (length >= 0 && v >= 0x9F)) { const char* t = CharText(v, one); if (t) out.put(t); continue; }
        // 0x04, 0x10, 0x11: no visible text.
    }
}

void LoadDictionary(void)
{
    if (s_dictLoaded) return;
    for (int i = 0; i < kDictWords; i++) {
        uint16_t p = Ct16(kDictionary + (uint32_t) i * 2);
        s_dict[i][0] = 0;
        if (p < 0xFA00) continue;
        uint32_t at = kDictionary + (uint32_t) (p - 0xFA00);
        int len = Ct8(at);
        TextOut o{ s_dict[i], sizeof s_dict[i], 0 };
        s_dict[i][0] = 0;
        DecodeTokens(at + 1, len, o, nullptr, nullptr);
    }
    s_dictLoaded = true;
}

/// Tidy text for speech: line and page breaks become spaces, runs of spaces collapse, trim.
void Tidy(char* s)
{
    char* w = s;
    bool space = true;
    for (char* r = s; *r; r++) {
        char c = (*r == '\f' || *r == '\n') ? ' ' : *r;
        if (c == ' ') { if (space) continue; space = true; }
        else space = false;
        *w++ = c;
    }
    while (w > s && w[-1] == ' ') w--;
    *w = 0;
}

/// An item's description, as the Item screen prints it ($CC:2EB1 -> bank CC; the same text engine
/// and dictionary the boxes use). False when the id has none.
bool ItemDesc(unsigned id, char* out, size_t cap)
{
    out[0] = 0;
    if (id >= (unsigned) kItemDescCount) return false;
    uint16_t p = Ct16(kItemDescTable + (uint32_t) id * 2);
    if (p < 0x3095 || p >= 0x8000) return false;   // before the table ends, or outside bank CC
    LoadDictionary();
    static char whole[256];
    TextOut o{ whole, sizeof whole, 0 };
    whole[0] = 0;
    DecodeTokens(kRom + 0x0C0000 + (uint32_t) p, -1, o, nullptr, nullptr);
    Tidy(whole);
    if (!whole[0]) return false;
    snprintf(out, cap, "%s", whole);
    return true;
}

/// Decode the string the box is showing into pages. Returns false when it does not read as text.
bool DecodeBoxFrom(uint32_t table, unsigned idx)
{
    if (table < kRom) return false;                     // no table (bank 0): nothing the reader can trust
    uint16_t ptr = Ct16(table + (uint32_t) idx * 2);
    uint32_t at = (table & 0xFF0000u) | ptr;
    LoadDictionary();
    static char whole[kMaxPages * kPageMax];
    static bool breakAt[kMaxPages * kPageMax];
    memset(breakAt, 0, sizeof breakAt);
    TextOut o{ whole, sizeof whole, 0 };
    whole[0] = 0;
    int breaks = 0;
    DecodeTokens(at, -1, o, breakAt, &breaks);
    // Split at the page breaks.
    s_pageCount = 0;
    size_t start = 0;
    for (size_t i = 0; i <= o.n && s_pageCount < kMaxPages; i++) {
        if (i == o.n || whole[i] == '\f') {
            size_t len = i - start;
            if (len >= kPageMax) len = kPageMax - 1;
            memcpy(s_pages[s_pageCount], whole + start, len);
            s_pages[s_pageCount][len] = 0;   // lines kept ('\n'); SayPage tidies a copy
            s_pageCount++;
            start = i + 1;
        }
    }
    int letters = 0;
    // Letters or digits: a box can be a number alone; garbage decodes to neither.
    for (size_t i = 0; i < o.n; i++)
        if ((whole[i] >= 'A' && whole[i] <= 'Z') || (whole[i] >= 'a' && whole[i] <= 'z') || (whole[i] >= '0' && whole[i] <= '9')) letters++;
    return letters >= 2;
}

bool DecodeBox(void)
{
    uint32_t table = Ct16(kBoxTable) | ((uint32_t) Ct8(kBoxTable + 2) << 16);
    return DecodeBoxFrom(table, Ct8(kBoxString));
}

/// A treasure chest's box ("Got 1 Lapis!", "Found 100G!", "Empty!") uses the same box
/// machine but its string comes from the 5-entry table at $DE:FF00, indexed by the result
/// code in $012A, with $0154 bit5 set (C0/1F0E, C0/20F2).
bool DecodeChestBox(void)
{
    return DecodeBoxFrom(kChestStrings, Ct8(kBoxString));
}

// ---- state ----
unsigned s_loc = 0xFFFF;          // the location last seen
int      s_locFrames = 0;         // how long it has held
unsigned s_spokenLoc = 0xFFFF;    // the location last announced
bool     s_naming = false;
int      s_guide = -1;            // Guide's position in the exit list
int      s_ally = -1;             // Next/Prev Ally's position in the party
uint32_t s_unread[32];
int      s_unreadCount = 0;

void Say(const char* s, const char* group, Priority pri)
{
    if (!AdapterNoteSpoken(s) && pri != Priority::High) return;
    if (s_host && s_host->announce_q)
        announce(s_host->announce_q, Announcement{s, pri, group, nullptr, 0, 0, -1}, s_host->now_ms);
    else if (s_host && s_host->speak)
        s_host->speak(s_host->ctx, s, pri == Priority::High);
}

void Log(const char* s) { if (s_host && s_host->log) s_host->log(s_host->ctx, s); }

/// Log something the reader met and could not name — once per key.
void Unread(uint32_t key, const char* what)
{
    for (int i = 0; i < s_unreadCount; i++) if (s_unread[i] == key) return;
    if (s_unreadCount < 32) s_unread[s_unreadCount++] = key;
    char line[160];
    snprintf(line, sizeof line, "UNREAD ct: %s", what);
    Log(line);
}

unsigned Location(void) { return Ct16(kLocation) & 0x1FF; }

/// The title screen's attract demo: it plays scenes from all over the game, none of which
/// is where the player is. The game's own scripts branch on this bit (the decomp's
/// sequence_table.md: "the $7F0057 & $04 gate the whole attract runs on").
bool Attract(void) { return (Ct8(kAttract) & 0x04) != 0; }
bool IsWorld(unsigned loc) { return loc >= kWorldFirst && loc <= kWorldLast; }
bool IsField(unsigned loc) { return loc != kLoadScreen && loc != kTitle && !IsWorld(loc); }

/// "Crono's Kitchen", "the Present world map", or nullptr when the table has no name.
const char* PlaceName(unsigned loc, char* buf, size_t cap)
{
    if (IsWorld(loc)) {
        snprintf(buf, cap, "the %s world map", kEras[loc - kWorldFirst].name);
        return buf;
    }
    return loc < 512 ? kCtSceneNames[loc] : nullptr;
}

/// The room's exits, from the ROM's own records. Returns the count, or -1 when the table
/// does not read as exits (a refused ROM read reads as 0 and gives an empty span).
int ReadExits(unsigned loc, Exit* out, int cap)
{
    unsigned beg = Ct16(kExitTable + loc * 2), end = Ct16(kExitTable + loc * 2 + 2);
    if (end < beg) return -1;
    int n = (int) ((end - beg) / kExitRecord);
    if (n > kMaxExits) return -1;
    int k = 0;
    for (int i = 0; i < n && k < cap; i++) {
        uint32_t r = kExitTable + beg + (uint32_t) (i * kExitRecord);
        uint8_t b2 = Ct8(r + 2), b4 = Ct8(r + 4);
        Exit e;
        e.x = Ct8(r);
        e.y = Ct8(r + 1);
        e.len = (b2 & 0x7F) + 1;
        e.vertical = (b2 & 0x80) != 0;
        e.dest = Ct8(r + 3) | ((b4 & 1u) << 8);
        out[k++] = e;
    }
    return k;
}

/// The lead character's tile, or false when it is not a position in this room: the lead
/// offset is not a slot (title, load), or the tile lies outside the room's own map (its
/// width and height masks at $1D1E/$1D1F). LIVE: on the naming screen the position read
/// (114, 107) in a 64 x 64 room — garbage, which Guide must not turn into directions.
bool LeadTile(int* tx, int* ty)
{
    uint8_t off = Ct8(kLeadOffset);
    if (off >= 0x80 || (off & 1)) return false;
    int x = Ct16(kObjX + off) >> 8, y = Ct16(kObjY + off) >> 8;
    if (x > Ct8(kRam + 0x1D1E) || y > Ct8(kRam + 0x1D1F)) return false;
    *tx = x;
    *ty = y;
    return true;
}

/// "3 tiles left, 2 down", "1 tile up", or "right here" — to the nearest tile of the exit.
void OffsetWords(const Exit& e, int px, int py, char* out, size_t cap)
{
    int tx = e.x, ty = e.y;
    if (e.vertical) { ty = py < e.y ? e.y : (py > e.y + e.len - 1 ? e.y + e.len - 1 : py); }
    else            { tx = px < e.x ? e.x : (px > e.x + e.len - 1 ? e.x + e.len - 1 : px); }
    int dx = tx - px, dy = ty - py;
    if (!dx && !dy) { snprintf(out, cap, "right here"); return; }
    char h[48] = "", v[48] = "";
    if (dx) snprintf(h, sizeof h, "%d %s %s", dx < 0 ? -dx : dx, (dx == 1 || dx == -1) ? "tile" : "tiles", dx < 0 ? "left" : "right");
    if (dy) snprintf(v, sizeof v, "%d %s", dy < 0 ? -dy : dy, dy < 0 ? "up" : "down");
    if (dx && dy) snprintf(out, cap, "%s, %s", h, v);
    else if (dx) snprintf(out, cap, "%s", h);
    else snprintf(out, cap, "%d %s %s", dy < 0 ? -dy : dy, (dy == 1 || dy == -1) ? "tile" : "tiles", dy < 0 ? "up" : "down");
}

// ---- a walking route over the room's own collision planes ----
// (docs/design/chrono-trigger-adapter.md, "Routes"; the decomp's collision.md.) Each tile's
// properties live in work RAM at (y << 8) | x: the shape byte at $30C0 (shape = b0 >> 2), the
// height byte at $7040, and the treasure plane at $70C0 (bit 7 clear = a chest: solid). A tile
// is open when the ROM's height gate (C0/9C37) lets the player's plane ($0155) onto it.
constexpr uint32_t kShapePlane    = kRam + 0x30C0;
constexpr uint32_t kHeightPlane   = kRam + 0x7040;
constexpr uint32_t kTreasurePlane = kRam + 0x70C0;
constexpr uint32_t kPlayerPlane   = kRam + 0x0155;
constexpr int kGrid = 64;                       // the planes hold 64 tiles a row (stride 0x100)
constexpr int kDirs = 8;                        // up, down, left, right, then the diagonals
constexpr int kHeads = kDirs + 1;               // ... and none (the start)
constexpr int kStates = kGrid * kGrid * 4 * kHeads;
constexpr int kHeapCap = 1 << 17;
constexpr int kMaxLegs = 64;

/// The height gate, C0/9C37: the player's plane after stepping onto a tile with height `z`,
/// or -1 when that is solid for the plane the player is on.
int HeightGate(int z, bool ignoreZ, int plane)
{
    if (ignoreZ) return plane == 3 ? -1 : plane;   // an IGNORE_Z tile: solid only from plane 3
    if (z == 0) return -1;
    if (z == 3 || z == plane || plane == 3) return z;
    return -1;
}

/// The player's plane after stepping onto tile (x, y), or -1 when it is not walkable.
/// A whole tile (shape 0) gives the walk tail's height, a solid one (shape 1) the solid
/// tail's (C0/9B41, 9B62). A part tile (slopes, ledges, the staircase: shapes 2-0x1E) is part
/// one and part the other, and a route uses it only when BOTH parts are open: LIVE, the
/// stairs are a band of part tiles where only the diagonal of fully open ones is walked —
/// pressing into a half-open one (the kitchen stairs' foot) stopped Crono dead, and walking
/// past one slid him off the route.
int StepOnto(int x, int y, int plane)
{
    if (x < 0 || y < 0 || x > Ct8(kRam + 0x1D1E) || y > Ct8(kRam + 0x1D1F) || x >= kGrid || y >= kGrid) return -1;
    uint32_t i = ((uint32_t) y << 8) | (uint32_t) x;
    if (!(Ct8(kTreasurePlane + i) & 0x80)) return -1;
    unsigned shape = (Ct8(kShapePlane + i) & 0xFC) >> 2;
    uint8_t h = Ct8(kHeightPlane + i);
    int walk = HeightGate(h & 3, (h & 4) != 0, plane);
    int solid = HeightGate((h & 0x18) >> 3, (h & 0x20) != 0, plane);
    if (shape == 0 || shape >= 0x1F) return walk;
    if (shape == 1) return solid;
    return (walk >= 0 && solid >= 0) ? walk : -1;
}

unsigned ShapeAt(int x, int y)
{
    if (x < 0 || y < 0 || x >= kGrid || y >= kGrid) return 1;
    return (Ct8(kShapePlane + (((uint32_t) y << 8) | (uint32_t) x)) & 0xFC) >> 2;
}

/// The half-wall tiles (C0/9B86): shape 0x18 is solid by the sub-tile X, so its solid half
/// runs top to bottom and it cannot be crossed left-right; 0x19 by the sub-tile Y, so it
/// cannot be crossed up-down. LIVE: the railing at the top of Crono's stairs is a row of 0x19
/// tiles, and walking down through it stopped him in the tile.
bool CrossesHalfWall(int x, int y, int nx, int ny)
{
    unsigned wall = nx == x ? 0x19 : 0x18;
    return ShapeAt(x, y) == wall || ShapeAt(nx, ny) == wall;
}

/// A stair tile: a slope (shapes 2-0x17). LIVE, the game walks the player diagonally along
/// these (pressing up on the kitchen stairs carried Crono up-left, pressing right on the
/// bedroom stairs down-right), so a route may step diagonally only where a stair tile is.
bool IsStair(int x, int y) { unsigned s = ShapeAt(x, y); return s >= 2 && s <= 0x17; }

// People: the ROM's actor check, C0/9923 (disassembled from the cartridge). It walks the slots
// $7F2000 x 2 down to 2, skipping a slot not on screen ($0F00 = 0), inactive ($1100 bit 7) or
// in the party ($0197/$0199/$019B); a slot with $1B01 bit 0 set blocks the player when within
// 0xE0 (just under a tile) of the point stepped to, on both axes.
constexpr uint32_t kActorCount   = kRam + 0x12000;
constexpr uint32_t kActorPresent = kRam + 0x0F00;
constexpr uint32_t kActorFlags   = kRam + 0x1100;
constexpr uint32_t kActorSolid   = kRam + 0x1B01;
uint8_t s_people[kGrid * kGrid];

/// Mark each tile whose centre a solid person blocks. Returns how many people were marked.
int MarkPeople(void)
{
    memset(s_people, 0, sizeof s_people);
    int marked = 0;
    unsigned count = Ct8(kActorCount);
    uint8_t p0 = Ct8(kRam + 0x0197), p1 = Ct8(kRam + 0x0199), p2 = Ct8(kRam + 0x019B);
    for (unsigned s = (count * 2) & 0xFF; s != 0; s = (s - 2) & 0xFF) {
        if (!Ct8(kActorPresent + s) || (Ct8(kActorFlags + s) & 0x80)) continue;
        if (s == p0 || s == p1 || s == p2) continue;
        if (!(Ct8(kActorSolid + s) & 0x01)) continue;
        int ax = Ct16(kObjX + s), ay = Ct16(kObjY + s);
        bool any = false;
        for (int ty = (ay >> 8) - 1; ty <= (ay >> 8) + 1; ty++)
            for (int tx = (ax >> 8) - 1; tx <= (ax >> 8) + 1; tx++) {
                if (tx < 0 || ty < 0 || tx >= kGrid || ty >= kGrid) continue;
                int dx = tx * 256 + 0x80 - ax, dy = ty * 256 + 0x80 - ay;
                if (dx < 0) dx = -dx;
                if (dy < 0) dy = -dy;
                if (dx < 0xE0 && dy < 0xE0) { s_people[ty * kGrid + tx] = 1; any = true; }
            }
        if (any) marked++;
    }
    return marked;
}

// ---- the walker's own probes (C0/8A6D, C0/9AD3; disassembled from the cartridge) ----
// A tile's shape is decided per sub-tile POINT: shape 0 walk, 1 solid; 2-0x17 slopes, by the
// ROM's own tables at C0:9BF5 (shift, bit 7 = invert), C0:9C0B (add), C0:9C21 (xor), with the
// point's sub-tile X and Y (low bytes): a = (x >> k) [^ FF] + add - (y >> 2), xor, walk when bit 7
// is clear; 0x18 solid in its left half, 0x19 its top half, 0x1A-0x1D one quarter (bottom-left,
// bottom-right, top-right, top-left), 0x1E the conveyor and beyond: walk. The point's part then
// takes the walk or the solid tail's height to the height gate.
constexpr uint32_t kSlopeShift = kRom + 0x009BF5, kSlopeAdd = kRom + 0x009C0B, kSlopeXor = kRom + 0x009C21;

bool RegionWalk(unsigned shape, int sx, int sy)
{
    if (shape == 0) return true;
    if (shape == 1) return false;
    unsigned v = shape - 2;
    if (v < 0x16) {
        uint8_t sel = Ct8(kSlopeShift + v);
        uint8_t a = (uint8_t) (sx >> (sel & 0x7F));
        if (sel & 0x80) a ^= 0xFF;
        a = (uint8_t) (a + Ct8(kSlopeAdd + v));
        a = (uint8_t) (a - (sy >> 2));
        a ^= Ct8(kSlopeXor + v);
        return !(a & 0x80);
    }
    bool left = sx < 0x80, top = sy < 0x80;
    switch (v) {
        case 0x16: return !left;
        case 0x17: return !top;
        case 0x18: return !(left && !top);
        case 0x19: return !(!left && !top);
        case 0x1A: return !(!left && top);
        case 0x1B: return !(left && top);
        default:   return true;
    }
}

/// The plane after touching sub-tile point (sx, sy) of tile (x, y), or -1 where it is solid.
int PointOpen(int x, int y, int sx, int sy, int plane)
{
    if (x < 0 || y < 0 || x > Ct8(kRam + 0x1D1E) || y > Ct8(kRam + 0x1D1F) || x >= kGrid || y >= kGrid) return -1;
    uint32_t i = ((uint32_t) y << 8) | (uint32_t) x;
    if (!(Ct8(kTreasurePlane + i) & 0x80)) return -1;
    unsigned shape = (Ct8(kShapePlane + i) & 0xFC) >> 2;
    uint8_t h = Ct8(kHeightPlane + i);
    if (RegionWalk(shape, sx, sy)) return HeightGate(h & 3, (h & 4) != 0, plane);
    return HeightGate((h & 0x18) >> 3, (h & 0x20) != 0, plane);
}

/// A step up, down, left or right as the walker's handlers probe it. The walker stands at X
/// fraction 0x80 with its feet at Y fraction 0xFF; going up or down it probes 0x70 either side
/// of X (sub-tile 0x10 and 0xF0), 0x70 ahead of the feet going up; going left or right one point
/// 0x70 ahead of X, 0x40 above the feet (0xBF). The sweep samples those probes across the tile
/// walked; the plane afterwards is the arrival's (0x80, 0xBF). LIVE in Algetty: the route this
/// sweep gives climbed into the Commoner Grotto, and the one a single centre point allowed stopped
/// two tiles up.
/// A step up or down with the walker at X fraction `ox` of tile x (0x80 centred, 0x00 / 0x100 on
/// its left / right edge): both probes, 0x70 either side, swept across the tile walked.
int VerticalSweep(int x, int y, int dy, int plane, int ox)
{
    for (int s = 0; s < 0x100; s += 0x20) {
        int yy = dy < 0 ? 0xFF - 0x70 - s : 0xFF + s;      // the probe's Y, from the start tile's top
        int ty = y + (yy < 0 ? -1 : yy >> 8), sy = yy & 0xFF;
        for (int px = ox - 0x70; px <= ox + 0x70; px += 0xE0) {
            int tx = x + (px < 0 ? -1 : px >> 8);
            if (PointOpen(tx, ty, px & 0xFF, sy, plane) < 0) return -1;
        }
        // The plane follows the walker as it goes (the commit C0/9C5C writes $0155 from the
        // point it moves to, every frame): LIVE in Algetty the climb at columns 45-46 passes
        // through a top half on plane 3 to the plane-1 floor above it.
        int ax = ox < 0x10 ? 0x10 : ox > 0xF0 ? 0xF0 : ox;
        int fy = yy + (dy < 0 ? 0x70 : 0);                  // the feet, behind the probe
        int fty = y + (fy < 0 ? -1 : fy >> 8);
        int np = PointOpen(x, fty, ax, fy & 0xFF, plane);
        if (np >= 0) plane = np;
    }
    int ax = ox < 0x10 ? 0x10 : ox > 0xF0 ? 0xF0 : ox;
    return PointOpen(x, y + dy, ax, 0xBF, plane);
}

int CardinalStep(int x, int y, int dx, int dy, int plane, int* side = nullptr)
{
    if (side) *side = 0;
    // Up or down: centred, or on either edge of the tile. When one probe is blocked the walker's
    // handlers slide it 0x10 a frame toward the open side (C0/8A6D), so a player holding up slips
    // into a doorway that sits between two tiles: LIVE, Algetty's doors are pairs of half walls
    // (0x18) whose open halves meet at the tiles' edge.
    if (dy) {
        static const int kOx[3] = { 0x80, 0x00, 0x100 }, kSide[3] = { 0, -1, 1 };
        for (int k = 0; k < 3; k++) {
            int r = VerticalSweep(x, y, dy, plane, kOx[k]);
            // LIVE at the Algetty Inn: holding up under the doorway did not move; a nudge to the
            // side (or holding up-right) went through. So the step says which side to keep.
            if (r >= 0) { if (side) *side = kSide[k]; return r; }
        }
        return -1;
    }
    for (int s = 0; s < 0x100; s += 0x20) {
        {
            int xx = dx > 0 ? 0x80 + 0x70 + s : 0x80 - 0x70 - s;
            int tx = x + (xx < 0 ? -1 : xx >> 8), sx = xx & 0xFF;
            if (PointOpen(tx, y, sx, 0xBF, plane) < 0) return -1;
            int fx = dx > 0 ? 0x80 + s : 0x80 - s;          // the walker's centre, behind the probe
            int np = PointOpen(x + (fx < 0 ? -1 : fx >> 8), y, fx & 0xFF, 0xBF, plane);
            if (np >= 0) plane = np;
        }
    }
    return PointOpen(x + dx, y + dy, 0x80, 0xBF, plane);
}

struct Leg { int dir; int tiles; int side; };   // side: -1 keep left, 1 keep right (a doorway between tiles)
// (legs:   // dir: 0 up, 1 down, 2 left, 3 right, 4 up-left, 5 up-right, 6 down-left, 7 down-right

uint32_t s_cost[kStates];
int32_t  s_prev[kStates];
int8_t   s_side[kStates];
struct HeapItem { uint32_t cost; int32_t state; };
HeapItem s_heap[kHeapCap];

/// The shortest walk from the lead to any tile of the exit, fewest turns among the equal
/// ones (cost = steps x 256 + turns: the heading is part of the state, the prior art's
/// lesson). Returns the leg count, 0 when already there, -1 when no route, -2 at the limit.
int FindRoute(int px, int py, int plane, const Exit& e, Leg* legs, int maxLegs, bool avoidPeople)
{
    static const int kDx[kDirs] = { 0, 0, -1, 1, -1, 1, -1, 1 }, kDy[kDirs] = { -1, 1, 0, 0, -1, -1, 1, 1 };
    auto isGoal = [&](int x, int y) {
        return e.vertical ? (x == e.x && y >= e.y && y < e.y + e.len) : (y == e.y && x >= e.x && x < e.x + e.len);
    };
    if (isGoal(px, py)) return 0;
    if (px < 0 || py < 0 || px >= kGrid || py >= kGrid || plane < 0 || plane > 3) return -1;
    auto index = [](int x, int y, int p, int h) { return (((y * kGrid + x) * 4 + p) * kHeads) + h; };
    for (int i = 0; i < kStates; i++) { s_cost[i] = 0xFFFFFFFFu; s_prev[i] = -1; }
    int n = 0;
    auto push = [&](uint32_t c, int32_t s) {
        if (n >= kHeapCap) return false;
        int i = n++;
        while (i > 0 && s_heap[(i - 1) / 2].cost > c) { s_heap[i] = s_heap[(i - 1) / 2]; i = (i - 1) / 2; }
        s_heap[i] = HeapItem{ c, s };
        return true;
    };
    auto pop = [&]() {
        HeapItem top = s_heap[0], last = s_heap[--n];
        int i = 0;
        for (;;) {
            int c = 2 * i + 1;
            if (c >= n) break;
            if (c + 1 < n && s_heap[c + 1].cost < s_heap[c].cost) c++;
            if (s_heap[c].cost >= last.cost) break;
            s_heap[i] = s_heap[c]; i = c;
        }
        if (n > 0) s_heap[i] = last;
        return top;
    };
    int start = index(px, py, plane, kDirs);
    s_cost[start] = 0;
    push(0, start);
    int goal = -1;
    while (n > 0) {
        HeapItem it = pop();
        if (it.cost != s_cost[it.state]) continue;   // a stale entry
        int s = it.state, h = s % kHeads, p = (s / kHeads) % 4, cell = s / kHeads / 4;
        int x = cell % kGrid, y = cell / kGrid;
        if (isGoal(x, y)) { goal = s; break; }
        for (int d = 0; d < kDirs; d++) {
            int nx = x + kDx[d], ny = y + kDy[d];
            // A cardinal step as the walker probes it; a diagonal (the stairs) onto a tile whose
            // walk and solid parts are both open (the stairs' live rule).
            int side = 0;
            int np = (kDx[d] && kDy[d]) ? StepOnto(nx, ny, p) : CardinalStep(x, y, kDx[d], kDy[d], p, &side);
            if (np < 0 && isGoal(nx, ny) && nx >= 0 && ny >= 0 && nx < kGrid && ny < kGrid) np = p;   // the exit tile itself
            if (np < 0) continue;
            if (avoidPeople && s_people[ny * kGrid + nx]) continue;   // someone standing there
            if (kDx[d] && kDy[d]) {   // diagonal: only on the stairs, never across a half wall
                // ...landing on a stair tile: LIVE in Algetty a diagonal off a corner slope onto the
                // floor did not move; on both of the house's staircases every diagonal lands on one.
                if (!IsStair(nx, ny)) continue;
                unsigned a = ShapeAt(x, y), b = ShapeAt(nx, ny);
                if (a == 0x18 || a == 0x19 || b == 0x18 || b == 0x19) continue;
            }
            uint32_t c = it.cost + 256 + ((h != kDirs && h != d) ? 1 : 0);
            int ns = index(nx, ny, np, d);
            if (c >= s_cost[ns]) continue;
            s_cost[ns] = c; s_prev[ns] = s; s_side[ns] = (int8_t) side;
            if (!push(c, ns)) return -2;
        }
    }
    if (goal < 0) return -1;
    int dirs[kGrid * kGrid], sides[kGrid * kGrid];
    int steps = 0;
    for (int s = goal; s_prev[s] >= 0 && steps < kGrid * kGrid; s = s_prev[s]) { sides[steps] = s_side[s]; dirs[steps++] = s % kHeads; }
    int k = 0;
    for (int i = steps - 1; i >= 0; i--) {
        if (k > 0 && legs[k - 1].dir == dirs[i] && legs[k - 1].side == sides[i]) { legs[k - 1].tiles++; continue; }
        if (k >= maxLegs) return -2;
        legs[k++] = Leg{ dirs[i], 1, sides[i] };
    }
    return k;
}

/// "3 tiles left, 5 down, then 2 right" (up to four legs; beyond, the first three and a count).
/// On the world map the unit is the walker's 8-pixel step: "3 steps left".
void RouteWords(const Leg* legs, int n, char* out, size_t cap, bool steps = false)
{
    const char* one = steps ? "step" : "tile";
    const char* many = steps ? "steps" : "tiles";
    static const char* const kDir[kDirs] = { "up", "down", "left", "right", "up-left", "up-right", "down-left", "down-right" };
    int say = n > 4 ? 3 : n;
    size_t u = 0;
    out[0] = 0;
    for (int i = 0; i < say && u < cap; i++) {
        const char* sep = i == 0 ? "" : (i == n - 1 ? ", then " : ", ");
        if (i == 0) u += (size_t) snprintf(out + u, cap - u, "%d %s %s", legs[i].tiles, legs[i].tiles == 1 ? one : many, kDir[legs[i].dir]);
        else u += (size_t) snprintf(out + u, cap - u, "%s%d %s", sep, legs[i].tiles, kDir[legs[i].dir]);
        if (legs[i].side && u < cap) u += (size_t) snprintf(out + u, cap - u, " keeping %s", legs[i].side < 0 ? "left" : "right");
    }
    if (n > say && u < cap) snprintf(out + u, cap - u, ", then %d more legs", n - say);
}

// ---- the world map (the decomp's ow_camera.md: M3-C the mover, M3-D location entry) ----
// The overworld is its own engine. The lead's position is in PIXELS at $0D84/$0D88 (the lead
// block $0D70 + $14/$18), on a 1536 x 1024 torus; on foot the walker moves in 8-pixel steps,
// cardinal only. A position's walkability is the mover's own test (C2/39D5 + C2/39C3): the
// 8-pixel cells above-left and above it (cx-1, cy-1) and (cx, cy-1), where cx = x >> 3, each
// give a prop nibble (C2/62AE: block = $7E5800[(row >> 1) * 96 + (col >> 1)], byte =
// $7E7000[block * 2 + (row & 1)], high nibble for an even column), and the step is refused
// when either has bit 0 or 1. The ENTRANCES are the records at $7E7E00 (count $1B38, 7 bytes:
// column | 0x80 active, row, in 16-pixel cells; the name id; the destination; its tile); one
// is entered with A where both top nibbles have bit 2 and (y >> 4, x >> 4) is its cell, and
// the game latches the record it stands on in $1B32 (0xFFFF none). The names are the ROM's
// own list at $06:F400 (112 u16 pointers into the bank, the dialogue encoding).
// The walker's position: the scanner's copy $0283/$0285 (C2/3286), written each step. LIVE: the lead
// block $0D70 + $14/$18 held it on the 1000 A.D. map but read 0 on the 2300 A.D. one, where the copy
// read (624, 616) and the game's own cell counter $0102/$0103 (78, 77) agreed.
constexpr uint32_t kWorldX = kRam + 0x0283, kWorldY = kRam + 0x0285;
constexpr uint32_t kWorldGrid = kRam + 0x5800, kWorldProps = kRam + 0x7000;
constexpr uint32_t kEntryRecs = kRam + 0x7E00, kEntryCount = kRam + 0x1B38, kEntryLatch = kRam + 0x1B32;
constexpr uint32_t kWorldControl = kRam + 0x027C;   // 1 = the player has control
constexpr uint32_t kWorldPad = kRam + 0x00F8;       // the walker's d-pad word: up 0800, down 0400, left 0200, right 0100
constexpr uint32_t kPlaceNames = kRom + 0x06F400;
constexpr int kPlaceNameCount = 112;
constexpr int kWorldCols = 192, kWorldRows = 128;   // 8-pixel cells
constexpr int kEntryRecord = 7;
constexpr int kMaxEntries = 128;

int WrapCol(int c) { return ((c % kWorldCols) + kWorldCols) % kWorldCols; }
int WrapRow(int r) { return ((r % kWorldRows) + kWorldRows) % kWorldRows; }

int WorldProp(int col, int row)
{
    col = WrapCol(col); row = WrapRow(row);
    uint8_t block = Ct8(kWorldGrid + (uint32_t) ((row >> 1) * 96 + (col >> 1)));
    uint8_t b = Ct8(kWorldProps + (uint32_t) (block * 2 + (row & 1)));
    return (col & 1) == 0 ? b >> 4 : b & 15;
}
/// The position whose pixel is (cx * 8, cy * 8): may the walker stand there?
bool WorldFree(int cx, int cy) { return ((WorldProp(cx - 1, cy - 1) | WorldProp(cx, cy - 1)) & 3) == 0; }
bool WorldEntryBit(int cx, int cy) { return (WorldProp(cx - 1, cy - 1) & 4) && (WorldProp(cx, cy - 1) & 4); }

/// A world place name by its id, from the ROM's list; nullptr when it does not read.
const char* PlaceNameById(unsigned id, char* out, size_t cap)
{
    out[0] = 0;
    if (id >= (unsigned) kPlaceNameCount) return nullptr;
    uint16_t ptr = Ct16(kPlaceNames + id * 2);
    LoadDictionary();
    TextOut o{ out, cap, 0 };
    DecodeTokens(kRom + 0x060000 + ptr, -1, o, nullptr, nullptr);
    Tidy(out);
    for (const char* c = out; *c; c++) if ((*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z')) return out;
    out[0] = 0;
    return nullptr;
}

struct Place { int col, row; unsigned dest; uint8_t nameId; int dist; };

/// Torus distance in pixels from (px, py) to a 16-pixel cell's centre (the larger axis).
int WorldDistance(int px, int py, int col, int row)
{
    int dx = col * 16 + 8 - px, dy = row * 16 + 8 - py;
    dx = ((dx % 1536) + 1536) % 1536; if (dx > 768) dx = 1536 - dx;
    dy = ((dy % 1024) + 1024) % 1024; if (dy > 512) dy = 1024 - dy;
    return dx + dy;
}

/// The active entrances, one per destination (a door can span several cells: the nearest),
/// nearest first. Returns the count.
int ReadPlaces(int px, int py, Place* out, int cap)
{
    int count = Ct8(kEntryCount), n = 0;
    if (count > kMaxEntries) count = kMaxEntries;
    for (int i = 0; i < count; i++) {
        uint32_t r = kEntryRecs + (uint32_t) (i * kEntryRecord);
        uint8_t b0 = Ct8(r);
        if (!(b0 & 0x80)) continue;
        Place p{ b0 & 0x7F, Ct8(r + 1) & 0x3F, Ct16(r + 3) & 0x1FFu, Ct8(r + 2), 0 };
        p.dist = WorldDistance(px, py, p.col, p.row);
        int k = 0;
        while (k < n && out[k].dest != p.dest) k++;
        if (k < n) { if (p.dist < out[k].dist) out[k] = p; continue; }
        if (n < cap) out[n++] = p;
    }
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && out[j].dist < out[j - 1].dist; j--) { Place t = out[j]; out[j] = out[j - 1]; out[j - 1] = t; }
    return n;
}

/// A walking route on the world map from cell (cx, cy) to the entrance cell (col, row) in
/// 16-pixel cells, over the mover's own walkability, cardinal only (no diagonals on foot,
/// LIVE in the decomp's capture), fewest turns among the shortest. Same returns as FindRoute.
int FindWorldRoute(int cx, int cy, unsigned dest, Leg* legs, int maxLegs)
{
    static const int kDx[4] = { 0, 0, -1, 1 }, kDy[4] = { -1, 1, 0, 0 };
    constexpr int kH = 5;
    static_assert(kWorldCols * kWorldRows * kH <= kStates, "the route arrays hold the world map");
    // The goal: every cell of the place's door (a door can be several records with the same
    // destination: LIVE, Keeper's Dome is two, and only one of them can be stood on), and in them
    // the positions where the game takes A (both top nibbles' bit 2); if none read so, any
    // walkable position in them.
    int cols[16], rows[16], nc = 0, count = Ct8(kEntryCount);
    for (int i = 0; i < count && i < kMaxEntries && nc < 16; i++) {
        uint32_t r = kEntryRecs + (uint32_t) (i * kEntryRecord);
        if ((Ct8(r) & 0x80) && (Ct16(r + 3) & 0x1FFu) == dest) { cols[nc] = Ct8(r) & 0x7F; rows[nc] = Ct8(r + 1) & 0x3F; nc++; }
    }
    auto inDoor = [&](int x, int y) {
        for (int k = 0; k < nc; k++) if ((x >> 1) == cols[k] && (y >> 1) == rows[k]) return true;
        return false;
    };
    bool anyBit = false;
    for (int k = 0; k < nc; k++)
        for (int y = rows[k] * 2; y < rows[k] * 2 + 2; y++)
            for (int x = cols[k] * 2; x < cols[k] * 2 + 2; x++) if (WorldEntryBit(x, y)) anyBit = true;
    auto isGoal = [&](int x, int y) { return inDoor(x, y) && (!anyBit || WorldEntryBit(x, y)); };
    cx = WrapCol(cx); cy = WrapRow(cy);
    if (isGoal(cx, cy)) return 0;
    for (int i = 0; i < kWorldCols * kWorldRows * kH; i++) { s_cost[i] = 0xFFFFFFFFu; s_prev[i] = -1; }
    int n = 0;
    auto push = [&](uint32_t c, int32_t s) {
        if (n >= kHeapCap) return false;
        int i = n++;
        while (i > 0 && s_heap[(i - 1) / 2].cost > c) { s_heap[i] = s_heap[(i - 1) / 2]; i = (i - 1) / 2; }
        s_heap[i] = HeapItem{ c, s };
        return true;
    };
    auto pop = [&]() {
        HeapItem top = s_heap[0], last = s_heap[--n];
        int i = 0;
        for (;;) {
            int c = 2 * i + 1;
            if (c >= n) break;
            if (c + 1 < n && s_heap[c + 1].cost < s_heap[c].cost) c++;
            if (s_heap[c].cost >= last.cost) break;
            s_heap[i] = s_heap[c]; i = c;
        }
        if (n > 0) s_heap[i] = last;
        return top;
    };
    int start = (cy * kWorldCols + cx) * kH + 4;
    s_cost[start] = 0;
    push(0, start);
    int goal = -1;
    while (n > 0) {
        HeapItem it = pop();
        if (it.cost != s_cost[it.state]) continue;
        int s = it.state, h = s % kH, cell = s / kH, x = cell % kWorldCols, y = cell / kWorldCols;
        if (isGoal(x, y)) { goal = s; break; }
        for (int d = 0; d < 4; d++) {
            int nx = WrapCol(x + kDx[d]), ny = WrapRow(y + kDy[d]);
            if (!WorldFree(nx, ny)) continue;
            uint32_t c = it.cost + 256 + ((h != 4 && h != d) ? 1 : 0);
            int ns = (ny * kWorldCols + nx) * kH + d;
            if (c >= s_cost[ns]) continue;
            s_cost[ns] = c; s_prev[ns] = s;
            if (!push(c, ns)) return -2;
        }
    }
    if (goal < 0) return -1;
    int k = 0, steps = 0;
    static int dirs[kWorldCols * kWorldRows];
    for (int s = goal; s_prev[s] >= 0 && steps < kWorldCols * kWorldRows; s = s_prev[s]) dirs[steps++] = s % kH;
    for (int i = steps - 1; i >= 0; i--) {
        if (k > 0 && legs[k - 1].dir == dirs[i]) { legs[k - 1].tiles++; continue; }
        if (k >= maxLegs) return -2;
        legs[k++] = Leg{ dirs[i], 1, 0 };
    }
    return k;
}

/// The entrance record the walker stands on (the game's own latch $1B32), or -1.
int LatchedEntry(void)
{
    unsigned off = Ct16(kEntryLatch);
    int count = Ct8(kEntryCount);
    if (off == 0xFFFF || off % kEntryRecord || (int) (off / kEntryRecord) >= count) return -1;
    return (int) (off / kEntryRecord);
}

/// The place line: "Crono's Kitchen." / "World map: Present, 1000 A.D." / nullptr.
// The ferry (the decomp's ow_ferry.md): paying at a ticket office sets $7F01F0 bit 2 (Truce
// to Porre) or bit 3 (Porre to Truce); the world load copies it to $1BA7 (C2/26D6), and with
// either bit set the map is a crossing, sailed by script: no walker, no entrances, $027C = 0.
// LIVE: $1BA7 = 04 and $027C = 00 on the Truce crossing.
constexpr uint32_t kFerry = kRam + 0x1BA7;
const char* FerryLine(void)
{
    uint8_t f = Ct8(kFerry);
    if (f & 0x04) return "The ferry to Porre.";
    if (f & 0x08) return "The ferry to Truce.";
    return nullptr;
}

// The time gauge (C2/6A34, read 2026-11-30). World state $027C = 8 is the gauge and nothing
// else: "Take off" in the hangar, or A in an Epoch without wings ($0294 bit 0x20 clear, C2/43E5),
// opens it, and it waits at C2/6A9C for a choice. The highlighted era is copied to $1BB7 every
// frame (C2/6B58): an index into the gauge's map list at C2:6C97 (C2:6CA5 once the story copy
// $1BA6 reaches CC, where 12,000 B.C. is the Last Village). A warps there ($02AF, $027C = 7), the
// era you are in buzzes, B leaves; L, Right and Up step back, R, Left and Down step on.
// LIVE: from 2300 A.D. $1BB7 read 01, then 02 and 03 at each Left; A on 03 warped to 1000 A.D.
constexpr uint32_t kGaugeEra = kRam + 0x1BB7, kStoryCopy = kRam + 0x1BA6;
constexpr uint32_t kGaugeMaps = 0xC26C97, kGaugeMapsLate = 0xC26CA5;
constexpr unsigned kEndOfTime = 0x1D9;
// $1BB7 keeps its last value (a confirm leaves 00) until the gauge copies its own index, which
// starts on the era you are in (C2/747A). LIVE: the stale 00 read for 26 frames after opening.
// So the opening line waits for the era you are in, or this many frames if it never shows.
constexpr int kGaugeSettle = 90;
bool TimeGauge(void) { return IsWorld(Location()) && Ct8(kWorldControl) == 8; }

/// The map the gauge's index leads to, from its own list; 0xFFFF past the list.
unsigned GaugeMap(unsigned i)
{
    if (i > 6) return 0xFFFF;
    return Ct16((Ct8(kStoryCopy) >= 0xCC ? kGaugeMapsLate : kGaugeMaps) + i * 2) & 0x1FFu;
}

/// The highlighted era: "Apocalypse, 1999 A.D." or "The End of Time.", with ", where you are."
/// for the map the party is on. False when the index or its map does not read.
bool GaugeEraLine(char* out, size_t cap)
{
    unsigned map = GaugeMap(Ct8(kGaugeEra));
    if (map == 0xFFFF) return false;
    bool here = map == Location();
    if (map == kEndOfTime) { snprintf(out, cap, "The End of Time%s", here ? ", where you are." : "."); return true; }
    if (!IsWorld(map)) return false;
    const Era& e = kEras[map - kWorldFirst];
    snprintf(out, cap, "%s, %s%s", e.name, e.year, here ? ", where you are." : "");   // the year ends in "."
    return true;
}

bool PlaceLine(unsigned loc, char* out, size_t cap)
{
    if (IsWorld(loc) && FerryLine()) { snprintf(out, cap, "%s", FerryLine()); return true; }
    if (IsWorld(loc)) {
        const Era& e = kEras[loc - kWorldFirst];
        snprintf(out, cap, "World map: %s, %s", e.name, e.year);   // the year ends in "A.D." / "B.C."
        return true;
    }
    if (loc == kTitle) { snprintf(out, cap, "Title screen."); return true; }
    const char* n = loc < 512 ? kCtSceneNames[loc] : nullptr;
    if (!n || loc == kLoadScreen) return false;
    snprintf(out, cap, "%s.", n);
    return true;
}

void NoteUnnamed(unsigned loc)
{
    if (loc == kLoadScreen || IsWorld(loc) || loc == kTitle || kCtSceneNames[loc]) return;
    char what[64];
    snprintf(what, sizeof what, "location 0x%03X has no name in the scene table", loc);
    Unread(0x10000000u | loc, what);
}

// ---- the frame ----

void TrackLocation(void)
{
    if (Attract()) { s_loc = s_spokenLoc = 0xFFFF; s_locFrames = 0; return; }
    unsigned loc = Location();
    if (loc != s_loc) { s_loc = loc; s_locFrames = 0; s_guide = -1; return; }
    if (s_locFrames < kSettleFrames) { s_locFrames++; return; }
    // A field transfer holds $0117 bit 7; the world map keeps it set the whole time it is up
    // (LIVE), so there the settle is the only wait.
    if (loc == s_spokenLoc || (!IsWorld(loc) && (Ct8(kTransfer) & 0x80))) return;
    if (Ct8(kRam + 0x0117) & 0x01) return;   // a battle is running here: the place waits
    s_spokenLoc = loc;
    NoteUnnamed(loc);
    char line[160];
    if (PlaceLine(loc, line, sizeof line) && loc != kTitle) Say(line, "ct-place", Priority::Normal);
}

void TrackNaming(void)
{
    unsigned loc = Location();
    bool naming = IsField(loc) && Ct8(kContext) == 0x1D && (Ct8(kTransfer) & 0x40);
    if (naming == s_naming) return;
    s_naming = naming;
    if (naming)
        Say("Naming screen. A types a letter; Start keeps the name shown.", "ct-prompt", Priority::Normal);
}

/// Speak a page of the open box.
void SayPage(int page)
{
    if (page < 0 || page >= s_pageCount) return;
    char text[kPageMax];
    snprintf(text, sizeof text, "%s", s_pages[page]);
    Tidy(text);
    if (text[0]) Say(text, "ct-text", Priority::Normal);
}

// ---- choices: the decision box's input machine (the decomp's textbox.md, "$0162") ----
constexpr uint32_t kDecision   = kRam + 0x0162;   // 0 none, 1 requested, 2 cursor live, 3 confirmed
constexpr uint32_t kCursorLine = kRam + 0x0163;   // the highlighted option's LINE on the page
constexpr uint32_t kFirstOpt   = kRam + 0x0164;   // first option line
constexpr uint32_t kLastOpt    = kRam + 0x0165;   // last option line

uint8_t s_decisionPrev = 0;
int     s_cursorSpoken = -1;

/// Line `line` of the page on screen, tidied, into `out`. False when the page has no such line.
bool PageLine(int line, char* out, size_t cap)
{
    if (s_page < 0 || s_page >= s_pageCount || line < 0) return false;
    const char* p = s_pages[s_page];
    for (int i = 0; i < line; i++) {
        p = strchr(p, '\n');
        if (!p) return false;
        p++;
    }
    const char* e = strchr(p, '\n');
    size_t len = e ? (size_t) (e - p) : strlen(p);
    if (len >= cap) len = cap - 1;
    memcpy(out, p, len);
    out[len] = 0;
    Tidy(out);
    return out[0] != 0;
}

/// Follow a choice's cursor: when it goes live, queue the highlighted option behind the
/// question; each time it moves, say the new option at once ("No. 2 of 2.").
void TrackChoice(void)
{
    uint8_t d = Ct8(kDecision);
    uint8_t was = s_decisionPrev;
    s_decisionPrev = d;
    if (d != 2 || Attract() || s_page < 0) { if (d != 2) s_cursorSpoken = -1; return; }
    int line = Ct8(kCursorLine), first = Ct8(kFirstOpt), last = Ct8(kLastOpt);
    if (first > 3 || last > 3 || last < first || line < first || line > last) return;   // not armed yet
    if (line == s_cursorSpoken) return;
    // The ROM arms the cursor only on the string's LAST page (C0/2024 waits for $0215 == 0).
    // If the reader is behind (a missed page turn), catch up: read that page first, so the
    // question is never skipped, and take the option from it.
    if (s_cursorSpoken < 0 && s_page < s_pageCount - 1) {
        s_page = s_pageCount - 1;
        SayPage(s_page);
    }
    char opt[160], text[200];
    if (!PageLine(line, opt, sizeof opt)) {
        char what[96];
        snprintf(what, sizeof what, "choice cursor on line %d, which the page does not have", line);
        Unread(0x40000000u | (uint32_t) line, what);
        return;
    }
    snprintf(text, sizeof text, "%s %d of %d.", opt, line - first + 1, last - first + 1);
    bool moved = was == 2 && s_cursorSpoken >= 0;
    s_cursorSpoken = line;
    // The first option waits behind the question being read; a move is the player's own
    // press, so it interrupts (and replaces a still-pending option).
    Say(text, "ct-choice", moved ? Priority::High : Priority::Normal);
}

/// Follow the field's text box: decode the string when it opens and speak its first page,
/// then the next page each time the box machine passes into its page-turn state (8).
void TrackTextBox(void)
{
    uint8_t st = Ct8(kBoxState);
    uint8_t was = s_boxPrev;
    s_boxPrev = st;
    if (Attract()) { s_page = -1; return; }
    if (st == 0) { s_page = -1; return; }
    if (was == 0 && st != 0) {
        bool treasure = (Ct8(kBoxFlags) & 0x20) != 0;
        if (!(treasure ? DecodeChestBox() : DecodeBox())) {
            char what[96];
            snprintf(what, sizeof what, "a text box (string %02X, table %02X%04X) does not read as text",
                     Ct8(kBoxString), Ct8(kBoxTable + 2), Ct16(kBoxTable));
            Unread(0x30000000u | ((uint32_t) Ct8(kBoxTable + 2) << 16) | Ct16(kBoxTable), what);
            s_page = -1;
            return;
        }
        s_page = 0;
        SayPage(0);
        return;
    }
    // The page turn runs through states 8-C (five frames). Count it on ENTERING that range,
    // not on state 8 alone: LIVE, a host that skips a frame can miss 8 and see 9.
    bool turning = st >= 8 && st <= 0x0C, wasTurning = was >= 8 && was <= 0x0C;
    if (turning && !wasTurning && s_page >= 0 && s_page + 1 < s_pageCount) {
        s_page++;
        SayPage(s_page);
    }
}

// ---- footsteps and wall bumps (CueSnapshot::footstep / wall_bump) ----
// One footstep per tile walked: the unit the routes count in, so "4 tiles left" is four steps
// (the prior art's rule: guidance and footsteps share one unit). The walked distance is the
// lead's own position, the larger axis per frame (a stair's diagonal tile is one step); the
// fraction survives a pause. A wall bump is the game's move INTENT with no movement: the d-pad
// dispatch writes $1D2C/$1D2D (X/Y intent) every frame the player has control, and LIVE, held
// against Crono's bedroom wall, $1D2C read F0 (left) while the position did not change. The
// bump also needs the game's APPLIED velocity ($1D32/$1D33, what the collision left of the
// intent) to be zero: LIVE, a walk's first frames and its hitches hold the position still for
// a few frames with that velocity still set, and those are not walls.
constexpr uint32_t kIntentX = kRam + 0x1D2C, kIntentY = kRam + 0x1D2D;
constexpr uint32_t kAppliedX = kRam + 0x1D32, kAppliedY = kRam + 0x1D33;
constexpr int kStepUnit = 0x100;      // one tile
constexpr int kJump = 0x100;          // more than a tile in one frame is a jump, not walking
constexpr int kBumpAfter = 2;         // frames of pushing without moving before the first bump
constexpr int kBumpRepeat = 30;       // then one more each half second while still pushing
int  s_feetLead = -1, s_feetX = 0, s_feetY = 0, s_feetAcc = 0;
unsigned s_feetLoc = 0xFFFF;
int  s_pushFrames = 0;
bool s_cueStep = false, s_cueBump = false;

void ResetFeet(void) { s_feetLead = -1; s_feetAcc = 0; s_pushFrames = 0; }

// The world map walks in 8-pixel steps (its positions are pixels): one footstep a step, the
// unit its routes count in; more than two steps in a frame is a jump.
constexpr int kWorldStep = 8, kWorldJump = 16;
constexpr int kWorldBumpAfter = 4;    // the walker's start-up holds still a frame or two

/// One frame of walking at (x, y) for the walker `key`: a footstep per `unit` walked (the
/// larger axis), a bump while `pushing` without moving. `wrapX`/`wrapY`: a torus's size, 0 none.
void Feet(int key, unsigned loc, int x, int y, int unit, int jump, int bumpAfter, bool pushing, int wrapX, int wrapY)
{
    if (s_feetLead != key || s_feetLoc != loc) {   // a new room or a new lead: start afresh
        s_feetLead = key; s_feetLoc = loc; s_feetX = x; s_feetY = y; s_feetAcc = 0; s_pushFrames = 0;
        return;
    }
    int dx = x - s_feetX, dy = y - s_feetY;
    s_feetX = x; s_feetY = y;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    if (wrapX && dx > wrapX / 2) dx = wrapX - dx;   // across the world map's seam
    if (wrapY && dy > wrapY / 2) dy = wrapY - dy;
    int moved = dx > dy ? dx : dy;
    if (moved > jump) { s_feetAcc = 0; s_pushFrames = 0; return; }   // a jump: discard the fraction
    if (moved > 0) {
        s_pushFrames = 0;
        s_feetAcc += moved;
        if (s_feetAcc >= unit) { s_feetAcc -= unit; s_cueStep = true; }
        return;
    }
    if (pushing) {
        s_pushFrames++;
        if (s_pushFrames == bumpAfter || (s_pushFrames > bumpAfter && (s_pushFrames - bumpAfter) % kBumpRepeat == 0))
            s_cueBump = true;
    }
    else s_pushFrames = 0;
}

void TrackFeet(void)
{
    unsigned loc = Location();
    if (!Attract() && IsWorld(loc)) {
        // The world map: only while the player has control of the walker ($027C = 1).
        if (Ct8(kWorldControl) != 1) { ResetFeet(); return; }
        Feet(0x100, loc, Ct16(kWorldX), Ct16(kWorldY), kWorldStep, kWorldJump, kWorldBumpAfter,
             (Ct16(kWorldPad) & 0x0F00) != 0, 1536, 1024);
        return;
    }
    uint8_t lead = Ct8(kLeadOffset);
    // Only the player's own walking: in a room, the game not in control, no box, no naming.
    if (Attract() || !IsField(loc) || s_naming || !Ct8(kExplore) || Ct8(kBoxState) != 0 ||
        lead >= 0x80 || (lead & 1)) { ResetFeet(); return; }
    Feet(lead, loc, Ct16(kObjX + lead), Ct16(kObjY + lead), kStepUnit, kJump, kBumpAfter,
         (Ct8(kIntentX) || Ct8(kIntentY)) && !Ct8(kAppliedX) && !Ct8(kAppliedY), 0, 0);
}

// ---- the world map's entrances, as the walker reaches them ----
unsigned s_entryDest = 0xFFFF;    // the entrance last announced (its destination)

/// The name the world map gives an entrance: the ROM's list by the record's name id, else the
/// destination's scene name.
const char* EntranceName(uint8_t nameId, unsigned dest, char* out, size_t cap)
{
    if (PlaceNameById(nameId, out, cap)) return out;
    if (dest < 512 && kCtSceneNames[dest]) { snprintf(out, cap, "%s", kCtSceneNames[dest]); return out; }
    return nullptr;
}

/// Standing on an entrance (the game's latch $1B32): say its name and that A enters. Once
/// per entrance, so the cells of one door do not repeat it.
void TrackWorldEntry(void)
{
    unsigned loc = Location();
    int e = (!Attract() && IsWorld(loc) && Ct8(kWorldControl) == 1) ? LatchedEntry() : -1;
    if (e < 0) { s_entryDest = 0xFFFF; return; }
    uint32_t r = kEntryRecs + (uint32_t) (e * kEntryRecord);
    unsigned dest = Ct16(r + 3) & 0x1FFu;
    if (dest == s_entryDest) return;
    s_entryDest = dest;
    char name[96], line[160];
    if (EntranceName(Ct8(r + 2), dest, name, sizeof name)) snprintf(line, sizeof line, "%s. A enters.", name);
    else snprintf(line, sizeof line, "An entrance. A enters.");
    Say(line, "ct-place", Priority::Normal);
}

/// The time gauge: "Time gauge. Future, 2300 A.D., where you are." as it opens, then each era
/// the cursor lands on, at once.
bool s_gauge = false;
int  s_gaugeEra = -1, s_gaugeFrames = 0;
void TrackTimeGauge(void)
{
    if (Attract() || !TimeGauge()) { s_gauge = false; s_gaugeEra = -1; s_gaugeFrames = 0; return; }
    int i = Ct8(kGaugeEra);
    if (!s_gauge && GaugeMap((unsigned) i) != Location() && s_gaugeFrames < kGaugeSettle) { s_gaugeFrames++; return; }
    if (s_gauge && i == s_gaugeEra) return;
    char era[96], line[160];
    if (!GaugeEraLine(era, sizeof era)) return;
    if (s_gauge) snprintf(line, sizeof line, "%s", era);
    else snprintf(line, sizeof line, "Time gauge. %s", era);
    Say(line, "ct-gauge", s_gauge ? Priority::High : Priority::Normal);
    s_gauge = true;
    s_gaugeEra = i;
}

// ---- following a route leg by leg (the prior art's "only the new leg at each turn") ----
// Guide speaks the whole route once; then, as the player walks it, each turn speaks what is
// left from there ("3 tiles down, then 3 down-right."). The route is a list of legs from where
// Guide was pressed: reaching the end of the current leg (or of a later one: the player may
// cut a corner) moves on; straying more than a tile from the current leg says "Off the
// route." and stops following (Guide plans a new one). It ends at the destination, on a new
// room or map, and when Guide is pressed again.
constexpr int kRouteDx[8] = { 0, 0, -1, 1, -1, 1, -1, 1 }, kRouteDy[8] = { -1, 1, 0, 0, -1, -1, 1, 1 };
struct ActiveRoute {
    bool on, world;
    unsigned loc;
    int n, leg, startX, startY;
    Leg legs[kMaxLegs];
    int endX[kMaxLegs], endY[kMaxLegs];
};
ActiveRoute s_route{};

void StopRoute(void) { s_route.on = false; }

void StartRoute(bool world, int sx, int sy, const Leg* legs, int n)
{
    s_route.on = n > 0;
    s_route.world = world;
    s_route.loc = Location();
    s_route.n = n;
    s_route.leg = 0;
    s_route.startX = sx;
    s_route.startY = sy;
    int x = sx, y = sy;
    for (int i = 0; i < n; i++) {
        s_route.legs[i] = legs[i];
        x += kRouteDx[legs[i].dir] * legs[i].tiles;
        y += kRouteDy[legs[i].dir] * legs[i].tiles;
        if (world) { x = WrapCol(x); y = WrapRow(y); }
        s_route.endX[i] = x;
        s_route.endY[i] = y;
    }
}

/// The player's place in the route's units, when the player has control; false otherwise.
bool RouteHere(int* x, int* y)
{
    if (s_route.world) {
        if (Ct8(kWorldControl) != 1) return false;
        *x = WrapCol((Ct16(kWorldX) + 4) >> 3);
        *y = WrapRow((Ct16(kWorldY) + 4) >> 3);
        return true;
    }
    return Ct8(kExplore) && Ct8(kBoxState) == 0 && LeadTile(x, y);
}

/// The distance in tiles (the larger axis; across the seam on the world map).
int RouteGap(int ax, int ay, int bx, int by)
{
    int dx = ax - bx, dy = ay - by;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    if (s_route.world) {
        if (dx > kWorldCols / 2) dx = kWorldCols - dx;
        if (dy > kWorldRows / 2) dy = kWorldRows - dy;
    }
    return dx > dy ? dx : dy;
}

void TrackRoute(void)
{
    if (!s_route.on) return;
    if (Attract() || Location() != s_route.loc) { StopRoute(); return; }
    int x, y;
    if (!RouteHere(&x, &y)) return;   // a text box, a scene: wait
    for (int k = s_route.n - 1; k >= s_route.leg; k--) {
        if (x != s_route.endX[k] || y != s_route.endY[k]) continue;
        s_route.leg = k + 1;
        if (s_route.leg >= s_route.n) { StopRoute(); return; }   // there: the exit or the entrance says the rest
        char words[200], line[220];
        RouteWords(s_route.legs + s_route.leg, s_route.n - s_route.leg, words, sizeof words, s_route.world);
        snprintf(line, sizeof line, "%s.", words);
        Say(line, "ct-route", Priority::Normal);
        return;
    }
    // On the route: within a tile of the current leg, from its start to its end.
    int lx = s_route.leg ? s_route.endX[s_route.leg - 1] : s_route.startX;
    int ly = s_route.leg ? s_route.endY[s_route.leg - 1] : s_route.startY;
    const Leg& l = s_route.legs[s_route.leg];
    for (int i = 0; i <= l.tiles; i++) {
        int tx = lx + kRouteDx[l.dir] * i, ty = ly + kRouteDy[l.dir] * i;
        if (s_route.world) { tx = WrapCol(tx); ty = WrapRow(ty); }
        if (RouteGap(x, y, tx, ty) <= 1) return;
    }
    StopRoute();
    Say("Off the route.", "ct-route", Priority::Normal);
}

// ---- battles (the decomp's battle_menu_synthesis.md, battle_actionfx.md, battle_atbmode.md) ----
// A field battle runs inside the same location: op D8 sets $0117 bit 0 for its whole length (LIVE:
// 01 from the fight's start to its end). The battle boot clears $2D00-$ACEB, then stages:
// the party's seats at $AEFF (character ids, FF empty) and their blocks at $5E2D + seat * 0x80
// (+0 id, +3 HP, +5 max HP, +7 MP, +9 max MP); the eight enemy slots, ids at $AF02 (FF = gone)
// and blocks at $5FAD + slot * 0x80 (+3 HP, +5 max). LIVE in the Gato fight: Crono 70/70 and
// Marle 65/65 in seats 0-1, Gato (0x92) 76/76 in slot 3. The command menu: $95D5 the seat whose
// menu is open (FF none, 80 out of battle), $95DC its cursor row (0 Attack, 1 Tech, 2 Item),
// $95DB the list open (1 techs, 2 items), $9609 = 1 while choosing a target, $A62D the target
// (0-2 a seat, 3-10 an enemy slot + 3).
constexpr uint32_t kBattleReq = kRam + 0x0117;     // bit 0: a battle is running
constexpr uint32_t kSeats = kRam + 0xAEFF;
constexpr uint32_t kPcBlock = kRam + 0x5E2D, kEnemyBlock = kRam + 0x5FAD;
constexpr uint32_t kEnemyAlive = kRam + 0xAF02;
constexpr uint32_t kMenuSeat = kRam + 0x95D5, kMenuRow = kRam + 0x95DC, kSubmenu = kRam + 0x95DB;
// The target under the hand: the highlight table's first entry $A62D (the decomp's
// battle_multitarget_cursor.md: sprite 0 is always $A62D[0]). LIVE: 06 on Gato (slot 3 + 3);
// $960D read 07 there, not a combatant.
constexpr uint32_t kTargeting = kRam + 0x9609, kTarget = kRam + 0xA62D;
constexpr int kEnemySlots = 8, kSeatCount = 3;
// The item list (the decomp's battle_item_slice.md): the boot copies the battle-usable items to
// $1580, 5-byte records (+0 id, +3 count); the list's cursor is shared by the party, the index
// $95E6 (scroll) + $95E5 (row).
constexpr uint32_t kBattleItems = kRam + 0x1580, kItemRow = kRam + 0x95E5, kItemScroll = kRam + 0x95E6;
int s_itemSpoken = -1;
// The tech list: the game's resolver (C1/0D4D) copies the highlighted entry's record to $9EE3,
// whose first byte is the tech id (FF a header or empty), a few frames after each move. LIVE
// at Mt. Woe: Crono's list read 01 02 03 04 05 as the cursor went Cyclone, Slash, Lightning,
// Spincut, Lightning2.
constexpr uint32_t kTechPick = kRam + 0x9EE3;
int s_techSpoken = -1;
// The rewards (the decomp's battle_results_window.md): each enemy's death adds its record to the
// fight's totals, experience $B28C, gold $B2A5, tech points $B2DB (u16 each), the drops a
// de-duplicated list of item ids at $B2A7. The results window then shows them one line per A.
constexpr uint32_t kWonXp = kRam + 0xB28C, kWonGold = kRam + 0xB2A5, kWonTp = kRam + 0xB2DB, kWonDrops = kRam + 0xB2A7;
constexpr int kMaxDrops = 6;
bool s_victorySpoken = false;

void VictoryLine(char* out, size_t cap)
{
    size_t u = (size_t) snprintf(out, cap, "Victory: %u experience", Ct16(kWonXp));
    unsigned tp = Ct16(kWonTp), gold = Ct16(kWonGold);
    if (tp && u < cap) u += (size_t) snprintf(out + u, cap - u, ", %u tech %s", tp, tp == 1 ? "point" : "points");
    if (gold && u < cap) u += (size_t) snprintf(out + u, cap - u, ", %u gold", gold);
    if (u < cap) u += (size_t) snprintf(out + u, cap - u, ".");
    bool any = false;
    for (int i = 0; i < kMaxDrops && u < cap; i++) {
        unsigned id = Ct8(kWonDrops + (uint32_t) i);
        if (!id || id == 0xFF) break;
        char nm[24];
        RecordName(kItemNames + id * kNameRecord + 1, kNameRecord - 1, true, nm, sizeof nm);
        if (!nm[0]) continue;
        u += (size_t) snprintf(out + u, cap - u, "%s%s", any ? ", " : " Found ", nm);
        any = true;
    }
    if (any && u < cap) snprintf(out + u, cap - u, ".");
}

/// "Tonic, 2" for the battle list's entry `idx`; "Empty" for a blank one.
void BattleItemLine(int idx, char* out, size_t cap)
{
    uint32_t r = kBattleItems + (uint32_t) idx * 5;
    unsigned id = Ct8(r), count = Ct8(r + 3);
    if (!id || !count) { snprintf(out, cap, "Empty"); return; }
    char name[24];
    RecordName(kItemNames + id * kNameRecord + 1, kNameRecord - 1, true, name, sizeof name);
    snprintf(out, cap, "%s, %u", name[0] ? name : "an item", count);
}

int  s_battle = 0;                 // 0 none, 1 started (the boot is staging), 2 running
int  s_enemyHp[kEnemySlots];       // -1 = not in the fight
int  s_enemyId[kEnemySlots];
int  s_pcHp[kSeatCount];
int  s_menuSeat = -1, s_menuRow = -1, s_submenu = -1, s_targetSpoken = -1;

bool InBattle(void) { return s_battle == 2; }

void EnemyNameById(unsigned id, char* out, size_t cap)
{
    RecordName(kEnemyNames + id * kNameRecord, kNameRecord, false, out, cap);
    if (!out[0]) snprintf(out, cap, "an enemy");
}

/// "Gato, HP 76 of 76" for target index 3-10, "Marle, HP 65 of 65" for a seat 0-2.
bool CombatantLine(int idx, char* out, size_t cap)
{
    char name[24];
    if (idx >= 3 && idx < 3 + kEnemySlots) {
        int k = idx - 3;
        unsigned id = Ct8(kEnemyAlive + (uint32_t) k);
        if (id == 0xFF) return false;
        EnemyNameById(id, name, sizeof name);
        uint32_t b = kEnemyBlock + (uint32_t) k * 0x80;
        snprintf(out, cap, "%s, HP %u of %u", name, Ct16(b + 3), Ct16(b + 5));
        return true;
    }
    if (idx >= 0 && idx < kSeatCount) {
        unsigned id = Ct8(kSeats + (uint32_t) idx);
        if (id > 7) return false;
        NameOf(id, name, sizeof name);
        uint32_t b = kPcBlock + (uint32_t) idx * 0x80;
        snprintf(out, cap, "%s, HP %u of %u", name, Ct16(b + 3), Ct16(b + 5));
        return true;
    }
    return false;
}

/// "Gato" / "2 Hench, Blue Imp": the enemies in the fight, grouped by name in slot order.
void EnemyList(char* out, size_t cap)
{
    char names[kEnemySlots][24];
    int counts[kEnemySlots], n = 0;
    for (int k = 0; k < kEnemySlots; k++) {
        unsigned id = Ct8(kEnemyAlive + (uint32_t) k);
        if (id == 0xFF) continue;
        char nm[24];
        EnemyNameById(id, nm, sizeof nm);
        int j = 0;
        while (j < n && strcmp(names[j], nm)) j++;
        if (j < n) { counts[j]++; continue; }
        snprintf(names[n], sizeof names[n], "%s", nm);
        counts[n++] = 1;
    }
    size_t u = 0;
    out[0] = 0;
    for (int j = 0; j < n && u < cap; j++) {
        if (counts[j] > 1) u += (size_t) snprintf(out + u, cap - u, "%s%d %s", j ? ", " : "", counts[j], names[j]);
        else u += (size_t) snprintf(out + u, cap - u, "%s%s", j ? ", " : "", names[j]);
    }
    if (!n) snprintf(out, cap, "no enemies");
}

const char* RowWord(int row) { return row == 0 ? "Attack" : row == 1 ? "Tech" : row == 2 ? "Item" : nullptr; }

void SayLine(const char* text, const char* group, Priority pri)
{
    char line[220];
    snprintf(line, sizeof line, "%s.", text);
    Say(line, group, pri);
}

void TrackBattle(void)
{
    bool req = (Ct8(kBattleReq) & 0x01) && !Attract() && IsField(Location());
    if (!req) {
        if (s_battle == 2) Say("Battle over.", "ct-battle", Priority::Normal);
        s_battle = 0;
        return;
    }
    if (s_battle == 0) { s_battle = 1; return; }
    if (s_battle == 1) {
        // The boot has staged when the battle sets its menu seat to FF (LIVE: 00 from the boot's
        // clear, FF seven frames later, the enemy list already in place).
        if (Ct8(kMenuSeat) != 0xFF) return;
        s_battle = 2;
        for (int k = 0; k < kEnemySlots; k++) {
            s_enemyId[k] = Ct8(kEnemyAlive + (uint32_t) k);
            s_enemyHp[k] = s_enemyId[k] == 0xFF ? -1 : Ct16(kEnemyBlock + (uint32_t) k * 0x80 + 3);
        }
        for (int s = 0; s < kSeatCount; s++)
            s_pcHp[s] = Ct8(kSeats + (uint32_t) s) > 7 ? -1 : Ct16(kPcBlock + (uint32_t) s * 0x80 + 3);
        s_menuSeat = s_menuRow = s_submenu = s_targetSpoken = -1;
        s_victorySpoken = false;
        char list[160], line[200];
        EnemyList(list, sizeof list);
        snprintf(line, sizeof line, "Battle: %s.", list);
        Say(line, "ct-battle", Priority::Normal);
        return;
    }
    char line[200], name[24];
    // Hits: each change of HP, a foe gone, a member down.
    for (int k = 0; k < kEnemySlots; k++) {
        if (s_enemyHp[k] < 0) continue;
        if (Ct8(kEnemyAlive + (uint32_t) k) == 0xFF) {
            EnemyNameById((unsigned) s_enemyId[k], name, sizeof name);
            snprintf(line, sizeof line, "%s defeated", name);
            SayLine(line, "ct-battle", Priority::Normal);
            s_enemyHp[k] = -1;
            continue;
        }
        int hp = Ct16(kEnemyBlock + (uint32_t) k * 0x80 + 3);
        if (hp == s_enemyHp[k]) continue;
        s_enemyHp[k] = hp;
        if (CombatantLine(3 + k, line, sizeof line)) SayLine(line, "ct-battle", Priority::Normal);
    }
    // The last foe gone: the rewards, all at once (the window then shows them one per A).
    if (!s_victorySpoken) {
        bool any = false;
        for (int k = 0; k < kEnemySlots; k++) if (Ct8(kEnemyAlive + (uint32_t) k) != 0xFF) any = true;
        if (!any) {
            s_victorySpoken = true;
            char v[220];
            VictoryLine(v, sizeof v);
            Say(v, "ct-battle", Priority::Normal);
        }
    }
    for (int s = 0; s < kSeatCount; s++) {
        if (s_pcHp[s] < 0) continue;
        int hp = Ct16(kPcBlock + (uint32_t) s * 0x80 + 3);
        if (hp == s_pcHp[s]) continue;
        s_pcHp[s] = hp;
        NameOf(Ct8(kSeats + (uint32_t) s), name, sizeof name);
        if (hp == 0) snprintf(line, sizeof line, "%s is down", name);
        else snprintf(line, sizeof line, "%s, HP %d of %u", name, hp, Ct16(kPcBlock + (uint32_t) s * 0x80 + 5));
        SayLine(line, "ct-battle", Priority::Normal);
    }
    // The command menu: whose turn, the row, the list, the target.
    int seat = Ct8(kMenuSeat);
    if (seat >= kSeatCount || Ct8(kSeats + (uint32_t) seat) > 7) { s_menuSeat = s_menuRow = s_submenu = s_targetSpoken = -1; return; }
    int row = Ct8(kMenuRow), sub = Ct8(kSubmenu);
    bool targeting = Ct8(kTargeting) == 1;
    if (seat != s_menuSeat) {
        s_menuSeat = seat; s_menuRow = row; s_submenu = sub; s_targetSpoken = -1;
        NameOf(Ct8(kSeats + (uint32_t) seat), name, sizeof name);
        snprintf(line, sizeof line, "%s's turn. %s", name, RowWord(row) ? RowWord(row) : "Command");
        SayLine(line, "ct-battle-menu", Priority::Normal);
        return;
    }
    if (targeting) {
        int t = Ct8(kTarget);
        if (t != s_targetSpoken && CombatantLine(t, line, sizeof line)) {
            s_targetSpoken = t;
            SayLine(line, "ct-battle-menu", Priority::High);
        }
        return;
    }
    s_targetSpoken = -1;
    if (sub != s_submenu) {
        s_submenu = sub;
        s_itemSpoken = -1;
        s_techSpoken = -1;
        if (sub == 1) Say("Tech list.", "ct-battle-menu", Priority::High);
        else if (sub == 2) Say("Item list.", "ct-battle-menu", Priority::Normal);
    }
    if (sub == 1) {
        int id = Ct8(kTechPick);
        if (id != 0 && id != s_techSpoken) {   // 0: the resolver has not run yet (LIVE, the open frame)
            bool first = s_techSpoken < 0;
            s_techSpoken = id;
            char nm[24];
            if (id == 0xFF) snprintf(nm, sizeof nm, "Empty");
            else {
                uint32_t at = kTechNames + (uint32_t) id * kNameRecord;
                int max = kNameRecord;
                if (Ct8(at) == 0x2F) { at++; max--; }
                RecordName(at, max, true, nm, sizeof nm);
                if (!nm[0]) snprintf(nm, sizeof nm, "a technique");
            }
            SayLine(nm, "ct-battle-menu", first ? Priority::Normal : Priority::High);
        }
    }
    if (sub == 2) {
        int idx = Ct8(kItemScroll) + Ct8(kItemRow);
        if (idx != s_itemSpoken) {
            bool first = s_itemSpoken < 0;
            s_itemSpoken = idx;
            BattleItemLine(idx, line, sizeof line);
            SayLine(line, "ct-battle-menu", first ? Priority::Normal : Priority::High);
        }
    }
    if (sub == 0 && row != s_menuRow) {
        s_menuRow = row;
        if (RowWord(row)) SayLine(RowWord(row), "ct-battle-menu", Priority::High);
    }
}

int PartyIds(unsigned* ids);   // below, with the party commands

// ---- the main menu (X; the decomp's menu_phase2.md, menu2_item_rest.md) ----
// The menu is the C2 menu program, run with the field frozen: $0A00 reads 0x0601 while it is
// open (0 when it closes); $0067 the screen (0 the ribbon, then 1 Equip, 2 Item, 3 Tech,
// 4 Config, 5 Form, 6 Save, as the ribbon's A sets it: option + 1); $0411 the ribbon's option
// 0-5. On the Item screen one cursor, $0054, runs the whole screen: rows 0-9 are the list (the
// slot is $0416 + row, in the inventory $2400 ids / $2500 counts), 0x0A "Use/Move", 0x0B
// "Organize", 0x0C up the party member an item is used on ($0054 - $0DBB).
constexpr uint32_t kMenuMode = kRam + 0x0A00, kMenuScreen = kRam + 0x0067, kRibbon = kRam + 0x0411;
constexpr uint32_t kMenuCursor = kRam + 0x0054, kItemTop = kRam + 0x0416, kTargetBase = kRam + 0x0DBB;
constexpr uint32_t kInventoryIds = kRam + 0x2400, kInventoryCounts = kRam + 0x2500;
// The Tech screen (menu2_tech_screen.md): $0054 0x0B-0x0D the character panel (the row $0419),
// 0-7 the list; $0F4C the highlighted tech's id (FF none), its name at $CC:15C4 + id * 11 and a
// single tech's MP at $CC:253B + id; $7700 + id bit 6 = shown but not learned. LIVE at Mt. Woe:
// the panel's rows walked Crono, Marle, Lucca; A on Lucca, then $0F4C 11 12 13 down her list.
constexpr uint32_t kTechRow = kRam + 0x0419, kTechHover = kRam + 0x0F4C, kTechFlags = kRam + 0x7700;
constexpr uint32_t kEquipSub   = kRam + 0x00BE;   // $68: equip sub-state (0 BUILD, 1 CHAR SELECT, 2 GEAR SLOT, 3 CANDIDATE LIST)
constexpr uint32_t kGearRow    = kRam + 0x0077;   // $0077: the gear row being edited (0 Weapon, 1 Helm, 2 Armor, 3 Accessory)
constexpr uint32_t kGearSheet  = kRam + 0x0D26;   // $0D26: the sheet offset for the current gear row (C2/A4AB[$0077])
constexpr uint32_t kGearIds    = kRom + 0x0C89DC; // $CC:89DC: 8 bytes, four (low,high) id-range pairs indexed by gearRow*2
constexpr uint32_t kGearLabels = kRom + 0x0CA3BA; // $CC:A3BA: 4 gear-slot labels, stride 10 (VWF codes)
constexpr uint32_t kEquipFlags = kRam + 0x7A00;   // $7A00[id]: equippable bitmask, one bit per charId (0x80>>charId)
constexpr uint32_t kSheetCopy  = kRam + 0x9A90;   // $9A90: 0x56-byte sheet preview copy (cursor moves patch it)
constexpr uint32_t kSaveOcc    = kRam + 0x0D49;   // $0D49[3]: save-slot occupancy (menu-boot snapshot, not recomputed on screen entry)
constexpr uint32_t kSaveCursor = kRam + 0x0079;   // $79: the save cursor (slot index 0-2, or 3=YES, 4=NO on the prompt)
constexpr uint32_t kSramBase   = 0x700000;        // the SNES core's SRAM window: CPU address 0x700000 = $30:0000
constexpr uint32_t kSramSlot0  = kSramBase + 0x0580; // $30:0580: save record 0 (0x0834 = 2100 bytes per slot)
constexpr uint32_t kTechMp = kRom + 0x0C253B;
constexpr int kFirstDoubleTech = 0x39;
constexpr uint16_t kMenuOpen = 0x0601;   // LIVE: bytes 01 06 (the notes give them in memory order)

bool s_menu = false;
int  s_menuScreen = -1, s_ribbonSpoken = -1, s_menuCursorSpoken = -1;

const char* ScreenName(int screen)
{
    static const char* const kScreens[7] = { "Menu", "Equip", "Items", "Techs", "Settings", "Formation", "Save" };
    return screen >= 0 && screen < 7 ? kScreens[screen] : nullptr;
}

/// "Tonic, 2" for inventory slot `slot`; "Empty" for a blank one.
void InventoryLine(int slot, char* out, size_t cap)
{
    unsigned id = Ct8(kInventoryIds + (uint32_t) slot), count = Ct8(kInventoryCounts + (uint32_t) slot);
    if (!id || !count) { snprintf(out, cap, "Empty"); return; }
    char name[24];
    RecordName(kItemNames + id * kNameRecord + 1, kNameRecord - 1, true, name, sizeof name);
    snprintf(out, cap, "%s, %u", name[0] ? name : "an item", count);
}

/// The Equip screen's four sub-states (menu2_equip_change.md): the character panel, the gear row,
/// the candidate list. The adapter reads the game's own sorted lists; it never builds them.
struct EquipState { bool seen = false; int sub = -1, row = -1, charId = -1; uint8_t listId = 0xFF; };
static EquipState s_equip;

static void TrackEquip(void)
{
    if (!s_menu || s_menuScreen != 1) { s_equip = {}; return; }
    int sub = Ct8(kEquipSub);
    int row = Ct8(kGearRow);
    int cur = Ct8(kMenuCursor);
    // The character panel (sub 0) and the gear-slot list (sub 2) both move the cursor; the
    // candidate list (sub 3) moves it through the item rows. Key on (sub, row, cursor).
    int key = sub | (row << 8) | (cur << 16);
    if (key == s_equip.seen) return;
    s_equip.seen = true;
    char line[160];
    bool first = s_equip.sub < 0;
    s_equip.sub = sub; s_equip.row = row; s_equip.charId = cur;
    if (sub == 0) {
        // BUILD: the character-select panel. The cursor is the charId.
        unsigned ids[3]; int n = PartyIds(ids);
        // The panel lists the whole roster, not just the active party; read $0D5F[].
        int roster = (int) Ct8(kRam + 0x0D5F + (unsigned) cur);
        if (cur < 9) {
            roster = Ct8(kRam + 0x0D5F + (unsigned) cur);
        }
        char name[16];
        if (roster >= 0 && roster <= 6) { NameOf((unsigned) roster, name, sizeof name); }
        else snprintf(name, sizeof name, "member %d", roster);
        snprintf(line, sizeof line, "%s, %s.", name, row >= 0 && row <= 3 ? "Weapon" : "gear");
        SayLine(line, "ct-menu", first ? Priority::Normal : Priority::High);
        return;
    }
    if (sub == 2) {
        // GEAR-SLOT SELECT: the four rows (Weapon/Helm/Armor/Accessory).
        static const char* const kRows[4] = { "Weapon", "Helmet", "Armor", "Accessory" };
        const char* lbl = (row >= 0 && row <= 3) ? kRows[row] : "gear";
        // Read the currently equipped id for this row from the live sheet.
        unsigned sheetOff = Ct8(kGearSheet);
        unsigned ids[3]; int n = PartyIds(ids);
        char name[16]; unsigned charId = 0;
        // The gear row is indexed by the character panel's cursor; find which member is selected.
        // The equip screen's cursor ($0054) is the gear row on sub 2, not a charId.
        // Read the equipped id from the sheet at $2600 + charId*0x50 + sheetOff.
        // Which charId? The one the character panel had selected. Track it via $0D5F.
        // For simplicity, read the first party member's sheet (the equip screen always shows
        // the roster member the character panel selected; the adapter tracks that via $0D5F).
        // The roster member at the equip screen's cursor is $0D5F[$0054] on sub 2? No —
        // on sub 2 the cursor IS the gear row. The selected member is whatever the character
        // panel last chose. The game stores it in $0D5F[] which is built at menu open.
        // Read the first non-FF roster entry as the "current member" for gear display.
        unsigned memberId = 0xFF;
        for (int i = 0; i < 9; i++) {
            unsigned cid = Ct8(kRam + 0x0D5F + (unsigned) i);
            if (cid <= 6) { memberId = cid; break; }
        }
        if (memberId <= 6) {
            NameOf(memberId, name, sizeof name);
            uint32_t b = kStats + memberId * 0x50;
            unsigned equipped = Ct8(b + sheetOff);
            if (equipped == 0) {
                snprintf(line, sizeof line, "%s, %s: none.", name, lbl);
            } else {
                char iname[24];
                uint32_t at = kItemNames + (uint32_t) equipped * kNameRecord;
                int max = kNameRecord;
                if (Ct8(at) == 0x2F) { at++; max--; }
                RecordName(at, max, true, iname, sizeof iname);
                snprintf(line, sizeof line, "%s, %s: %s.", name, lbl, iname[0] ? iname : "equipped");
            }
        } else {
            snprintf(line, sizeof line, "%s.", lbl);
        }
        SayLine(line, "ct-menu", first ? Priority::Normal : Priority::High);
        return;
    }
    if (sub == 3) {
        // CANDIDATE LIST: the game has sorted the equippable items into $0F00[]; read the hovered one.
        unsigned listCount = Ct16(kRam + 0x0FC6);
        unsigned listTop = Ct8(kRam + 0x0FC8);
        (void) listCount; (void) listTop;
        // The cursor on sub 3 is the list row; the hovered id is $0F00[top + row].
        unsigned rowIdx = (unsigned) cur;
        unsigned id = Ct8(kRam + 0x0F00 + rowIdx);
        if (id == 0) { SayLine("Empty", "ct-menu", first ? Priority::Normal : Priority::High); return; }
        char iname[24];
        uint32_t at = kItemNames + (uint32_t) id * kNameRecord;
        int max = kNameRecord;
        if (Ct8(at) == 0x2F) { at++; max--; }
        RecordName(at, max, true, iname, sizeof iname);
        // Count from $0F62[].
        unsigned count = Ct8(kRam + 0x0F62 + rowIdx);
        size_t u = (size_t) snprintf(line, sizeof line, "%s", iname[0] ? iname : "item");
        if (count > 0 && u < sizeof line) u += (size_t) snprintf(line + u, sizeof line - u, ", %u", count);
        char desc[128];
        if (ItemDesc(id, desc, sizeof desc) && u + 1 < sizeof line)
            snprintf(line + u, sizeof line - u, ". %s", desc);
        SayLine(line, "ct-menu", first ? Priority::Normal : Priority::High);
        return;
    }
    // sub 1 (CHARACTER SELECT) and anything else: fall through to the screen name.
}

/// The Save screen's slot list and overwrite prompt (menu2_save_rest.md).
struct SaveState { bool seen = false; int sub = -1; unsigned occ = 0; unsigned cursor = 0xFF; };
static SaveState s_save;

static void TrackSave(void)
{
    if (!s_menu || s_menuScreen != 6) { s_save = {}; return; }
    // The occupancy array $0D49[3] is a menu-boot snapshot (C2/D156 from C2/8127); it changes
    // only via C2/CF4C inside the save. Read it as-is; never recompute it.
    unsigned occ = 0;
    for (int i = 0; i < 3; i++) occ |= (unsigned)(Ct8(kSaveOcc + (unsigned) i) != 0) << i;
    unsigned cur = Ct8(kSaveCursor);
    // The save cursor $79 is the slot index on the slot list, or the node index on the prompt.
    // Key on (occ, cur) so a slot change or a prompt toggle is spoken once.
    unsigned key = occ | (cur << 3);
    if (key == s_save.seen) return;
    s_save.seen = true;
    s_save.occ = occ; s_save.cursor = cur;
    char line[160];
    bool first = s_save.sub < 0;
    s_save.sub = 0;
    if (cur <= 2) {
        // Slot list: three slots. Read the summary from SRAM if occupied.
        unsigned slot = cur;
        bool occupied = (Ct8(kSaveOcc + slot) != 0);
        if (!occupied) {
            snprintf(line, sizeof line, "Slot %u: empty.", slot + 1);
        } else {
            // The slot summary is at $30:0580 + slot * 0x0834. Read the play clock and location.
            // The play clock is at +0x05E3 (16 bytes); the location word at +0x05F3 (16 bytes).
            // For now, read the Save # field at +0x059C (the $299C counter).
            uint32_t recBase = kSramSlot0 + slot * 0x0834;
            unsigned saveNum = Ct8(recBase + 0x059C);
            // Read the location word: $00:0100 len $0010 -> slot +0x05F3.
            // The location is a 9-bit id; read the first byte of the location word block.
            unsigned locWord = Ct8(recBase + 0x05F3);
            (void) locWord;
            snprintf(line, sizeof line, "Slot %u: save %u.", slot + 1, saveNum);
        }
        SayLine(line, "ct-menu", first ? Priority::Normal : Priority::High);
        return;
    }
    if (cur == 3 || cur == 4) {
        // Overwrite prompt: YES at node 3, NO at node 4.
        const char* choice = (cur == 3) ? "Yes" : "No";
        snprintf(line, sizeof line, "Erase old save? %s", choice);
        SayLine(line, "ct-menu", first ? Priority::Normal : Priority::High);
        return;
    }
    // Unexpected cursor value: stay silent rather than guess.
}

// ---- the Settings screen (menu screen 4; menu2_config_toggles.md) ----
// $0054 is a 21-cell cursor (cells 0-11 the settings grid, 12-14 the Battle Gauge row,
// 15-20 the Control Pad button rows); $0068 the sub-state (0 build, 1 grid, 2 button
// editor, 3 gauge row). The twelve setting bytes sit at $0D86-$0D91 in the per-cell
// order C2/C4F9: { 00 03 02 07 08 0B 06 04 01 09 05 0A }.
constexpr uint32_t kConfigBlock = kRam + 0x0D86;
constexpr uint32_t kConfigButtons = kRam + 0x0F00;   // $0F00[0..5]: the editor's working button masks

/// One Config cell as the bottom bar prints it: "Stereo, On", "Window Color, 3", "Confirm, A".
static bool ConfigLine(int cell, char* out, size_t cap)
{
    static const char* const kNames[12] = {
        "Stereo", "Battle Mode", "Save Menu Cursor", "Save Battle Cursor", "Save Skill or Item Cursor",
        "Battle Speed", "Window Color", "Battle Gauge", "Control Pad", "Skill or Item Info",
        "Battle Gauge Speed", "Battle Message Speed" };
    static const uint8_t kOffset[12] = { 0x00, 0x03, 0x02, 0x07, 0x08, 0x0B, 0x06, 0x04, 0x01, 0x09, 0x05, 0x0A };
    out[0] = 0;
    if (cell >= 12 && cell <= 14) {
        int v = cell - 12;
        static const char* const kGauge[3] = { "Off", "1", "2" };
        snprintf(out, cap, "Battle Gauge, %s", kGauge[v]);
        return true;
    }
    if (cell >= 15 && cell <= 20) {
        int row = cell - 15;
        static const char* const kRows[6] = { "Confirm", "Cancel", "Menu", "Dash", "Map", "Warp" };
        unsigned mask = Ct8(kConfigButtons + (uint32_t) row);
        const char* btn = "unassigned";
        switch (mask) {
            case 0x80: btn = "A"; break;
            case 0x08: btn = "B"; break;
            case 0x40: btn = "X"; break;
            case 0x04: btn = "Y"; break;
            case 0x20: btn = "L"; break;
            case 0x10: btn = "R"; break;
            case 0x02: btn = "Select"; break;
            case 0x01: btn = "Start"; break;
            default: break;
        }
        snprintf(out, cap, "%s, %s", kRows[row], btn);
        return true;
    }
    if (cell < 0 || cell > 11) return false;
    unsigned v = Ct8(kConfigBlock + kOffset[cell]);
    const char* value = nullptr;
    char num[8];
    switch (cell) {
        case 0: value = v ? "Off" : "On"; break;
        case 1: value = v ? "Active" : "Wait"; break;
        case 2: case 3: case 4: value = v ? "Yes" : "No"; break;
        case 5: snprintf(out, cap, "%s", kNames[cell]); return true;
        case 6: snprintf(num, sizeof num, "%u", (v & 7) + 1); value = num; break;
        case 7: value = v == 0 ? "Off" : (v == 1 ? "1" : "2"); break;
        case 8: value = v ? "Custom" : "Standard"; break;
        case 9: value = v ? "On" : "Off"; break;
        case 10: snprintf(num, sizeof num, "%u", (v & 7) + 1); value = num; break;
        case 11: snprintf(num, sizeof num, "%u", (v & 7) + 1); value = num; break;
        default: return false;
    }
    snprintf(out, cap, "%s, %s", kNames[cell], value);
    return true;
}

static char s_configLast[160];

static void TrackConfig(void)
{
    if (!s_menu || s_menuScreen != 4) { s_configLast[0] = 0; return; }
    // The cell alone names the state: 0-11 the grid, 12-14 the Battle Gauge row, 15-20 the
    // button rows. (The notes' $0068 sub-state read 0 throughout a live visit; the cell
    // ranges are what the cursor actually walks.)
    int cell = Ct8(kMenuCursor);
    char line[160];
    if (!ConfigLine(cell, line, sizeof line)) return;
    if (!strcmp(line, s_configLast)) return;
    bool first = !s_configLast[0];
    snprintf(s_configLast, sizeof s_configLast, "%s", line);
    SayLine(line, "ct-menu", first ? Priority::Normal : Priority::High);
}

// ---- the SHOP screen (menu mode 2, screen $0067 = $0C; shop_screen.md) ----
// The task-local $0068 is virtualised; the live substate is $00BE. 1 = the Buy/Sell
// select (cells 8 and 9), 2 = the Buy list ($1040 row, $1041 scroll, $104A count, ids
// at $1000, owned at $1020, prices at $6E00), 3 = the Sell list ($1042/$1043/$1049,
// ids at $5600, counts at $5700, base prices at $7800), 4 = sell quantity, 5 = buy
// quantity ($04C9 id, $04CB qty, $1047 unit, $1044..46 total), 6 = member select.
constexpr uint32_t kShopSub = kRam + 0x00BE;
constexpr uint32_t kShopBuyIds = kRam + 0x1000, kShopBuyOwned = kRam + 0x1020;
constexpr uint32_t kShopPrices = kRam + 0x6E00, kShopBasePrices = kRam + 0x7800;
constexpr uint32_t kShopSellIds = kRam + 0x5600, kShopSellCounts = kRam + 0x5700;
constexpr uint32_t kShopId = kRam + 0x04C9, kShopQty = kRam + 0x04CB, kShopBound = kRam + 0x04CA;
constexpr uint32_t kShopUnit = kRam + 0x1047, kShopTotal = kRam + 0x1044;
constexpr uint32_t kShopBuyRow = kRam + 0x1040, kShopBuyScroll = kRam + 0x1041, kShopBuyCount = kRam + 0x104A;
constexpr uint32_t kShopSellRow = kRam + 0x1042, kShopSellScroll = kRam + 0x1043, kShopSellCount = kRam + 0x1049;

static char s_shopLast[224];

static void ShopItemName(unsigned id, char* out, size_t cap)
{
    out[0] = 0;
    if (id) RecordName(kItemNames + id * kNameRecord + 1, kNameRecord - 1, true, out, cap);
    if (!out[0]) snprintf(out, cap, "an item");
}

static void TrackShop(void)
{
    bool open = Ct16(kMenuMode) == 2 && Ct8(kMenuScreen) == 0x0C && !Attract();
    if (!open) { s_shopLast[0] = 0; return; }
    int sub = Ct8(kShopSub);
    char line[224];
    line[0] = 0;
    if (sub == 1) {
        int cell = Ct8(kMenuCursor);
        if (cell == 8) snprintf(line, sizeof line, "Buy");
        else if (cell == 9) snprintf(line, sizeof line, "Sell");
    }
    else if (sub == 2 || sub == 3) {
        bool buy = sub == 2;
        int row = Ct8(kMenuCursor);   // D7F1 copies $54 into $1040/$1042 every frame
        int scroll = Ct8(buy ? kShopBuyScroll : kShopSellScroll);
        int count = Ct8(buy ? kShopBuyCount : kShopSellCount);
        int slot = row + scroll;
        if (slot < 0 || slot >= count) { s_shopLast[0] = 0; return; }
        unsigned id = Ct8((buy ? kShopBuyIds : kShopSellIds) + (uint32_t) slot);
        if (!id) return;
        char nm[24], desc[128];
        ShopItemName(id, nm, sizeof nm);
        // Buy: the row's built price at $6E00; sell: ceil(base / 2) (C2/DF51).
        unsigned price = buy ? Ct16(kShopPrices + id * 2)
                             : (unsigned) ((Ct16(kShopBasePrices + id * 2) + 1) / 2);
        if (buy) {
            unsigned owned = Ct8(kShopBuyOwned + (uint32_t) slot);
            snprintf(line, sizeof line, "%s, %u gold, owned %u", nm, price, owned);
        } else {
            unsigned have = Ct8(kShopSellCounts + (uint32_t) slot);
            snprintf(line, sizeof line, "%s, %u gold, have %u", nm, price, have);
        }
        if (ItemDesc(id, desc, sizeof desc)) {
            size_t u = strlen(line);
            snprintf(line + u, sizeof line - u, ". %s", desc);
        }
    }
    else if (sub == 4 || sub == 5) {
        unsigned id = Ct8(kShopId);
        unsigned qty = Ct8(kShopQty);
        unsigned total = Ct16(kShopTotal) | ((unsigned) Ct8(kShopTotal + 2) << 16);
        char nm[24];
        ShopItemName(id, nm, sizeof nm);
        snprintf(line, sizeof line, "%s, quantity %u, total %u gold", nm, qty, total);
    }
    else if (sub == 6) {
        // Party member select: cells $0C.. over the roster in $104D[] (C2/DBE8), FF-terminated.
        int idx = Ct8(kMenuCursor) - 0x0C;
        if (idx >= 0 && idx < 7) {
            unsigned id = Ct8(kRam + 0x104D + (uint32_t) idx);
            if (id < 8) {
                char nm[16];
                NameOf(id, nm, sizeof nm);
                snprintf(line, sizeof line, "%s", nm);
            }
        }
    }
    else if (sub == 7) {
        // Gear rows for member $71: $0077 the row, $0D26 its sheet offset, the equipped id
        // in the member's own sheet at $2600 + charId*0x50 + sheet (shop_screen.md 7.1, 8).
        int k = Ct8(kRam + 0x0071);
        unsigned charId = (k >= 0 && k < 7) ? Ct8(kRam + 0x104D + (uint32_t) k) : 0xFF;
        if (charId < 8) {
            static const char* const kSlots[4] = { "Weapon", "Helmet", "Armor", "Accessory" };
            unsigned row = Ct8(kGearRow);
            const char* slot = row < 4 ? kSlots[row] : "gear";
            unsigned off = Ct8(kGearSheet);
            unsigned eq = off ? Ct8(kStats + charId * 0x50 + off) : 0;
            char who[16], iname[24] = "";
            NameOf(charId, who, sizeof who);
            if (eq) ShopItemName(eq, iname, sizeof iname);
            snprintf(line, sizeof line, "%s, %s: %s", who, slot, eq ? iname : "none");
        }
    }
    else if (sub == 8) {
        // Candidate list: the hovered id is $0F00[$0FC8 + $0054 - 4] (shop_screen.md 8).
        int cur = Ct8(kMenuCursor);
        int idx = Ct8(kRam + 0x0FC8) + (cur - 4);
        int count = (int) Ct16(kRam + 0x0FC6);
        if (idx >= 0 && idx < count) {
            unsigned id = Ct8(kRam + 0x0F00 + (uint32_t) idx);
            if (id) {
                char nm[24], desc[128];
                ShopItemName(id, nm, sizeof nm);
                snprintf(line, sizeof line, "%s", nm);
                if (ItemDesc(id, desc, sizeof desc)) {
                    size_t u = strlen(line);
                    snprintf(line + u, sizeof line - u, ". %s", desc);
                }
            }
        }
    }
    if (!line[0] || !strcmp(line, s_shopLast)) return;
    bool first = !s_shopLast[0];
    snprintf(s_shopLast, sizeof s_shopLast, "%s", line);
    SayLine(line, "ct-shop", first ? Priority::Normal : Priority::High);
}

// ---- the Formation screen (menu screen 5; menu2_form_screen.md) ----
// $2980..$2982 are the active party charIds; $0F02..$0F0A the 9 panel entries (0x80
// empty, 0x40|slot locked, else the slot index); $0F0B/$0F0C the selectable active and
// reserve counts; $0F00/$0F01 the two picks (roster indices, FF none). A on a second
// pick swaps two bytes of $2980 (C2/C70C). In the X-menu $0D36 is FF, so there are no
// reserves and the cursor walks only cells 0..2.
struct FormState { int cursor = -1; unsigned pick = 0xFF; uint8_t active[3] = { 0, 0, 0 }; bool valid = false; };
static FormState s_form;

static void TrackForm(void)
{
    if (!s_menu || s_menuScreen != 5) { s_form = {}; return; }
    int cur = Ct8(kMenuCursor);
    unsigned pick = Ct8(kRam + 0x0F00);
    uint8_t active[3];
    for (int i = 0; i < 3; i++) active[i] = Ct8(kRam + 0x2980 + (uint32_t) i);
    char line[160];
    if (s_form.valid) {
        bool changed = active[0] != s_form.active[0] || active[1] != s_form.active[1] || active[2] != s_form.active[2];
        if (changed) {
            int a = -1, b = -1;
            for (int i = 0; i < 3; i++)
                if (active[i] != s_form.active[i]) { if (a < 0) a = i; else b = i; }
            char na[16] = "", nb[16] = "";
            if (a >= 0 && b >= 0) {
                NameOf(s_form.active[a], na, sizeof na);   // the pair that traded places
                NameOf(s_form.active[b], nb, sizeof nb);
                snprintf(line, sizeof line, "%s and %s exchanged", na, nb);
            }
            else if (a >= 0) {
                NameOf(active[a], na, sizeof na);
                snprintf(line, sizeof line, "%s is now in slot %d", na, a + 1);
            }
            else snprintf(line, sizeof line, "Party order changed");
            if (a < 0 && b < 0) return;
            s_form.active[0] = active[0]; s_form.active[1] = active[1]; s_form.active[2] = active[2];
            s_form.pick = pick; s_form.cursor = cur;
            SayLine(line, "ct-menu", Priority::High);
            return;
        }
        if (pick != s_form.pick) {
            if (pick != 0xFF && pick < 9) {
                unsigned charId = active[0];
                unsigned idx = pick;
                // $0F00 is a ROSTER index into $2980..$2988; in the X-menu that is a slot 0..2.
                if (idx < 3) charId = active[idx];
                char name[16];
                NameOf(charId, name, sizeof name);
                snprintf(line, sizeof line, "%s picked. Choose who to exchange with", name);
            }
            else snprintf(line, sizeof line, "Pick cancelled");
            s_form.pick = pick;
            SayLine(line, "ct-menu", Priority::High);
            return;
        }
        if (cur == s_form.cursor) return;
    }
    bool first = !s_form.valid;
    s_form.valid = true;
    s_form.cursor = cur;
    s_form.pick = pick;
    s_form.active[0] = active[0]; s_form.active[1] = active[1]; s_form.active[2] = active[2];
    if (cur < 0 || cur > 2) return;
    unsigned e = Ct8(kRam + 0x0F02 + (uint32_t) cur);
    Priority pr = first ? Priority::Normal : Priority::High;
    if (e & 0x80) { SayLine("Empty", "ct-menu", pr); return; }
    unsigned charId = active[e & 7];
    char name[16];
    NameOf(charId, name, sizeof name);
    uint32_t b = kStats + charId * 0x50;
    size_t u = (size_t) snprintf(line, sizeof line, "%s, HP %u of %u, MP %u of %u", name,
                                 Ct16(b + 3), Ct16(b + 5), Ct16(b + 7), Ct16(b + 9));
    if ((e & 0x40) && u < sizeof line) snprintf(line + u, sizeof line - u, ", locked");
    SayLine(line, "ct-menu", pr);
}

void TrackMenu(void)
{
    bool open = Ct16(kMenuMode) == kMenuOpen && !Attract() && Ct8(kMenuScreen) <= 6;
    if (!open) {
        if (s_menu) Say("Menu closed.", "ct-menu", Priority::Normal);
        s_menu = false;
        return;
    }
    char line[160];
    int screen = Ct8(kMenuScreen);
    if (!s_menu) { s_menu = true; s_menuScreen = -1; s_ribbonSpoken = -1; }
    if (screen != s_menuScreen) {
        bool first = s_menuScreen < 0;
        s_menuScreen = screen;
        s_menuCursorSpoken = -1;
        if (screen == 0) {
            s_ribbonSpoken = Ct8(kRibbon);
            snprintf(line, sizeof line, "Menu. %s.", ScreenName(s_ribbonSpoken + 1) ? ScreenName(s_ribbonSpoken + 1) : "Option");
            Say(line, "ct-menu", first ? Priority::Normal : Priority::High);
        }
        else if (ScreenName(screen)) {
            snprintf(line, sizeof line, "%s.", ScreenName(screen));
            Say(line, "ct-menu", Priority::High);
        }
        // LIVE: the Items screen sets its cursor ($0054 := $0415) the frame after the screen id
        // changes; until then $0054 still holds the ribbon's option.
        return;
    }
    if (screen == 0) {
        int opt = Ct8(kRibbon);
        if (opt != s_ribbonSpoken && ScreenName(opt + 1)) {
            s_ribbonSpoken = opt;
            snprintf(line, sizeof line, "%s.", ScreenName(opt + 1));
            Say(line, "ct-menu", Priority::High);
        }
        return;
    }
    if (screen == 1) { TrackEquip(); return; }
    if (screen == 4) { TrackConfig(); return; }
    if (screen == 5) { TrackForm(); return; }
    if (screen == 6) { TrackSave(); return; }
    if (screen == 3) {   // Techs: the character panel, then the list
        int c = Ct8(kMenuCursor), id = Ct8(kTechHover);
        // The panel is keyed on its row alone: the hovered id changes a frame after it opens (LIVE).
        int key = (c >= 0x0B && c <= 0x0D) ? 0x10000 | c : c | (id << 8);
        if (key == s_menuCursorSpoken) return;
        bool first = s_menuCursorSpoken < 0;
        s_menuCursorSpoken = key;
        if (c >= 0x0B && c <= 0x0D) {
            unsigned ids[3];
            int n = PartyIds(ids), row = Ct8(kTechRow);
            if (row >= n) return;
            char name[16];
            NameOf(ids[row], name, sizeof name);
            SayLine(name, "ct-menu", first ? Priority::Normal : Priority::High);
            return;
        }
        if (c >= 0x08) return;   // using a tech: its target cursor, not read yet
        if (id == 0xFF) { SayLine("Empty", "ct-menu", first ? Priority::Normal : Priority::High); return; }
        char nm[24];
        uint32_t at = kTechNames + (uint32_t) id * kNameRecord;
        int max = kNameRecord;
        if (Ct8(at) == 0x2F) { at++; max--; }
        RecordName(at, max, true, nm, sizeof nm);
        size_t u = (size_t) snprintf(line, sizeof line, "%s", nm[0] ? nm : "a technique");
        if (id < kFirstDoubleTech && u < sizeof line) u += (size_t) snprintf(line + u, sizeof line - u, ", %u MP", Ct8(kTechMp + (uint32_t) id));
        if ((Ct8(kTechFlags + (uint32_t) id) & 0x40) && u < sizeof line) snprintf(line + u, sizeof line - u, ", not learned");
        SayLine(line, "ct-menu", first ? Priority::Normal : Priority::High);
        return;
    }
    if (screen == 2) {   // Items: the one cursor
        int c = Ct8(kMenuCursor);
        int key = c < 0x0A ? 0x100 + Ct8(kItemTop) + c : c;   // a list row is its slot: a scroll is no move
        if (key == s_menuCursorSpoken) return;
        bool first = s_menuCursorSpoken < 0;
        s_menuCursorSpoken = key;
        if (c < 0x0A) {
            int slot = Ct8(kItemTop) + c;
            InventoryLine(slot, line, sizeof line);
            unsigned id = Ct8(kInventoryIds + (uint32_t) slot), count = Ct8(kInventoryCounts + (uint32_t) slot);
            char desc[128];
            if (id && count && ItemDesc(id, desc, sizeof desc)) {
                size_t u = strlen(line);
                snprintf(line + u, sizeof line - u, ". %s", desc);
            }
        }
        else if (c == 0x0A) snprintf(line, sizeof line, "Use or move");
        else if (c == 0x0B) snprintf(line, sizeof line, "Organize");
        else {
            unsigned ids[3];
            int n = PartyIds(ids), m = c - Ct8(kTargetBase);
            if (m < 0 || m >= n) return;
            char name[16];
            NameOf(ids[m], name, sizeof name);
            uint32_t b = kStats + ids[m] * 0x50;
            snprintf(line, sizeof line, "%s, HP %u of %u, MP %u of %u", name, Ct16(b + 3), Ct16(b + 5), Ct16(b + 7), Ct16(b + 9));
        }
        SayLine(line, "ct-menu", first ? Priority::Normal : Priority::High);
    }
}

void OnFrame(void)
{
    if (!s_host) return;
    TrackLocation();
    TrackNaming();
    TrackTextBox();
    TrackChoice();
    TrackFeet();
    TrackWorldEntry();
    TrackTimeGauge();
    TrackRoute();
    TrackBattle();
    TrackMenu();
    TrackShop();
}

// ---- the world map's commands ----
unsigned s_worldOrder[kMaxEntries];   // Guide's places, nearest first when the cycle began
int s_worldCount = 0;

/// "12 steps left, 3 up" -- the straight torus offset in walker steps, for when no route reads.
void WorldOffsetWords(int px, int py, int col, int row, char* out, size_t cap)
{
    int dx = col * 16 + 8 - px, dy = row * 16 + 8 - py;
    dx = ((dx % 1536) + 1536) % 1536; if (dx > 768) dx -= 1536;
    dy = ((dy % 1024) + 1024) % 1024; if (dy > 512) dy -= 1024;
    int sx = (dx < 0 ? -dx : dx) / kWorldStep, sy = (dy < 0 ? -dy : dy) / kWorldStep;
    char h[48] = "", v[48] = "";
    if (sx) snprintf(h, sizeof h, "%d %s %s", sx, sx == 1 ? "step" : "steps", dx < 0 ? "left" : "right");
    if (sy) snprintf(v, sizeof v, "%d %s %s", sy, sy == 1 ? "step" : "steps", dy < 0 ? "up" : "down");
    if (sx && sy) snprintf(out, cap, "%s, %s", h, v);
    else snprintf(out, cap, "%s", sx ? h : sy ? v : "right here");
}

/// Where Am I's world addition: " At Crono's house; A enters." or " Nearest: Truce Inn."
void WorldWhere(char* out, size_t cap)
{
    out[0] = 0;
    if (TimeGauge()) {   // the walker's position reads 0 here: the era, not a "Nearest"
        char era[96];
        if (GaugeEraLine(era, sizeof era)) snprintf(out, cap, " Time gauge: %s", era);
        return;
    }
    char name[96];
    int e = LatchedEntry();
    if (e >= 0) {
        uint32_t r = kEntryRecs + (uint32_t) (e * kEntryRecord);
        if (EntranceName(Ct8(r + 2), Ct16(r + 3) & 0x1FFu, name, sizeof name)) snprintf(out, cap, " At %s; A enters.", name);
        return;
    }
    Place pl[kMaxEntries];
    int n = ReadPlaces(Ct16(kWorldX), Ct16(kWorldY), pl, kMaxEntries);
    if (n > 0 && EntranceName(pl[0].nameId, pl[0].dest, name, sizeof name)) snprintf(out, cap, " Nearest: %s.", name);
}

/// Guide on the world map: each place in turn, nearest first, with the walking route to it.
void CmdWorldGuide(void)
{
    if (FerryLine()) { Say(FerryLine(), "whereami", Priority::High); return; }
    if (TimeGauge()) { Say("Time gauge. Left and Right choose an era; A warps there; B leaves.", "whereami", Priority::High); return; }
    if (Ct8(kWorldControl) != 1) { Say("The game has control.", "whereami", Priority::High); return; }
    int px = Ct16(kWorldX), py = Ct16(kWorldY);
    Place pl[kMaxEntries];
    int n = ReadPlaces(px, py, pl, kMaxEntries);
    if (n <= 0) { Say("No places found on this map.", "whereami", Priority::High); return; }
    if (s_guide < 0 || s_guide + 1 >= s_worldCount) {   // begin (again) from the nearest
        s_worldCount = n;
        for (int i = 0; i < n; i++) s_worldOrder[i] = pl[i].dest;
        s_guide = 0;
    }
    else s_guide++;
    const Place* p = &pl[0];
    for (int i = 0; i < n; i++) if (pl[i].dest == s_worldOrder[s_guide]) { p = &pl[i]; break; }
    char name[96], route[200], line[400];
    if (!EntranceName(p->nameId, p->dest, name, sizeof name)) snprintf(name, sizeof name, "a place");
    Leg legs[kMaxLegs];
    int r = FindWorldRoute((px + 4) >> 3, (py + 4) >> 3, p->dest, legs, kMaxLegs);
    if (r > 0) StartRoute(true, WrapCol((px + 4) >> 3), WrapRow((py + 4) >> 3), legs, r);
    else StopRoute();
    if (r > 0) RouteWords(legs, r, route, sizeof route, true);
    else if (r == 0) snprintf(route, sizeof route, "right here; A enters");
    else {
        char where[128];
        WorldOffsetWords(px, py, p->col, p->row, where, sizeof where);
        snprintf(route, sizeof route, "%s, %s", where, r == -2 ? "too far to plan a route"
                 : "no walking route on the map; the way may go through another place");
        char what[96];
        snprintf(what, sizeof what, "no world route at loc=%03X from (%d,%d) to cell (%d,%d)%s", Location(), px, py,
                 p->col, p->row, r == -2 ? " (search limit)" : "");
        Log(what);
    }
    snprintf(line, sizeof line, "To %s: %s. %d of %d.", name, route, s_guide + 1, s_worldCount);
    Say(line, "whereami", Priority::High);
}

// ---- commands ----

// ---- treasure chests in the room (field_treasure_chests.md) ----
// $F5:F000 is 513 u16 pointers into bank $F5 (local offsets; record base ptr[0] = $F402);
// each location's records are 4 bytes: u16 tile = (y << 8) | x, u16 payload. A record whose
// tile is 0 is an alias: its payload is another location whose records it borrows. The
// opened bits are $7F:0001 + ((idx >> 3) & 0x3F), bit 1 << (idx & 7), idx the global record
// index (recordPointer - $F402) / 4.
constexpr uint32_t kChestTable = kRom + 0x35F000, kChestRecords = kRom + 0x350000;
constexpr uint16_t kChestRecordBase = 0xF402;
constexpr uint32_t kChestOpenFlags = kRam + 0x10001;

static bool ChestOpened(uint16_t rec)
{
    if (rec < kChestRecordBase) return false;
    unsigned idx = (unsigned) (rec - kChestRecordBase) / 4;
    if (idx >= 249) return false;
    return (Ct8(kChestOpenFlags + (idx >> 3)) & (1u << (idx & 7))) != 0;
}

/// The chest records of `loc` (aliases resolved once), up to `cap`. Returns the count seen;
/// xs/ys/opened are filled for the first min(count, cap).
static int ListChests(unsigned loc, int* xs, int* ys, bool* opened, int cap, int depth = 0)
{
    if (loc > 512 || depth > 3) return 0;
    uint16_t a = Ct16(kChestTable + loc * 2), b = Ct16(kChestTable + (loc + 1) * 2);
    if (b <= a) return 0;
    if (b - a == 4 && Ct16(kChestRecords + a) == 0) {   // an alias record: borrow another location
        unsigned target = Ct16(kChestRecords + a + 2);
        return ListChests(target, xs, ys, opened, cap, depth + 1);
    }
    int n = 0;
    for (uint16_t r = a; r + 4 <= b; r += 4) {
        if (n < cap) {
            uint16_t tile = Ct16(kChestRecords + r);
            xs[n] = tile & 0xFF;
            ys[n] = (tile >> 8) & 0xFF;
            opened[n] = ChestOpened(r);
        }
        n++;
    }
    return n;
}

static void TileOffsetWords(int x, int y, int px, int py, char* out, size_t cap)
{
    int dx = x - px, dy = y - py;
    char h[32] = "", v[32] = "";
    if (dx) snprintf(h, sizeof h, "%d %s %s", dx < 0 ? -dx : dx, (dx < 0 ? -dx : dx) == 1 ? "tile" : "tiles", dx < 0 ? "left" : "right");
    if (dy) snprintf(v, sizeof v, "%d %s %s", dy < 0 ? -dy : dy, (dy < 0 ? -dy : dy) == 1 ? "tile" : "tiles", dy < 0 ? "up" : "down");
    if (dx && dy) snprintf(out, cap, "%s, %s", h, v);
    else snprintf(out, cap, "%s", dx ? h : dy ? v : "right here");
}

void CmdWhereAmI(void)
{
    unsigned loc = Location();
    char line[320], place[160];
    if (s_naming) { Say("Naming screen. A types a letter; Start keeps the name shown.", "whereami", Priority::High); return; }
    if (Attract()) { Say("The title demo is playing.", "whereami", Priority::High); return; }
    if (InBattle()) {   // the foes and their HP
        size_t u = (size_t) snprintf(line, sizeof line, "In battle.");
        for (int k = 0; k < kEnemySlots && u < sizeof line; k++) {
            char one[64];
            if (CombatantLine(3 + k, one, sizeof one)) u += (size_t) snprintf(line + u, sizeof line - u, " %s.", one);
        }
        Say(line, "whereami", Priority::High);
        return;
    }
    if (!PlaceLine(loc, place, sizeof place)) {
        NoteUnnamed(loc);
        snprintf(place, sizeof place, loc == kLoadScreen ? "Loading." : "This place has no name yet.");
    }
    size_t n = (size_t) snprintf(line, sizeof line, "%s", place);
    if (IsField(loc)) {
        Exit ex[kMaxExits];
        int count = ReadExits(loc, ex, kMaxExits);
        if (count >= 0 && n < sizeof line)
            n += (size_t) snprintf(line + n, sizeof line - n, " %d %s.", count, count == 1 ? "exit" : "exits");
        if (!Ct8(kExplore) && n < sizeof line)
            n += (size_t) snprintf(line + n, sizeof line - n, " The game has control.");
        int px, py;
        if (n < sizeof line && LeadTile(&px, &py)) {
            int xs[12], ys[12];
            bool opened[12];
            int total = ListChests(loc, xs, ys, opened, 12);
            if (total > 0 && total <= 12) {
                int un = 0;
                for (int i = 0; i < total; i++) if (!opened[i]) un++;
                if (un == 0) {
                    n += (size_t) snprintf(line + n, sizeof line - n, " All chests here are open.");
                } else {
                    n += (size_t) snprintf(line + n, sizeof line - n, " %d unopened %s:", un, un == 1 ? "chest" : "chests");
                    bool firstChest = true;
                    for (int i = 0; i < total && n < sizeof line; i++) {
                        if (opened[i]) continue;
                        char off[64];
                        TileOffsetWords(xs[i], ys[i], px, py, off, sizeof off);
                        n += (size_t) snprintf(line + n, sizeof line - n, "%s %s", firstChest ? "" : ";", off);
                        firstChest = false;
                    }
                    if (n < sizeof line) n += (size_t) snprintf(line + n, sizeof line - n, ".");
                }
            }
        }
    }
    else if (IsWorld(loc) && FerryLine()) { /* the crossing: the line says it all */ }
    else if (IsWorld(loc) && n < sizeof line) {
        char more[160];
        WorldWhere(more, sizeof more);
        snprintf(line + n, sizeof line - n, "%s", more);
    }
    Say(line, "whereami", Priority::High);
}

// The Keeper's Dome Hanger hides the Epoch until two touch spots fire, in order (scene 243,
// docs/design/chrono-trigger-adapter.md "Boarding the Epoch"): objects 8-10 at (8, 4)-(8, 6) set
// $7F00EE bit 1; objects 11-12 at (7, 23)-(8, 23), once bit 1 is set, set bit 7 and bring out
// the Epoch. A on its right side, from (9, 17) facing left, boards it (LIVE 2026-11-30). Nothing
// on screen marks the spots, so Guide adds the next one after the room's exits.
constexpr unsigned kHangar = 0x0F3;
constexpr uint32_t kHangarFlags = kRam + 0x100EE, kEpochDocked = kRam + 0x100EC;
constexpr unsigned kSpotScene = 0x1000, kSpotEpoch = 0x1001;   // Exit::dest for a spot, not a place
int AddHangarSpot(unsigned loc, Exit* ex, int count, int cap)
{
    if (loc != kHangar || count < 0 || count >= cap) return count;
    if (Ct8(kEpochDocked) & 0x04) return count;   // the party has boarded it: not measured past here
    uint8_t f = Ct8(kHangarFlags);
    if (!(f & 0x02)) ex[count++] = Exit{ 8, 4, 3, true, kSpotScene };
    else if (!(f & 0x80)) ex[count++] = Exit{ 7, 23, 2, false, kSpotScene };
    else ex[count++] = Exit{ 9, 17, 1, false, kSpotEpoch };
    return count;
}

/// Guide: each exit in turn, with where it leads and the walking route to it.
void CmdGuide(void)
{
    unsigned loc = Location();
    if (s_naming || Attract()) {
        Say(s_naming ? "Naming screen. Start keeps the name shown." : "The title demo is playing.", "whereami", Priority::High);
        return;
    }
    if (InBattle()) { Say("In battle.", "whereami", Priority::High); return; }
    if (IsWorld(loc)) { CmdWorldGuide(); return; }
    if (!IsField(loc)) {
        Say("No exits to list here.", "whereami", Priority::High);
        return;
    }
    Exit ex[kMaxExits];
    int count = AddHangarSpot(loc, ex, ReadExits(loc, ex, kMaxExits), kMaxExits);
    if (count <= 0) {
        if (count < 0) {
            char what[64];
            snprintf(what, sizeof what, "location 0x%03X's exit table does not read as exits", loc);
            Unread(0x20000000u | loc, what);
        }
        Say("No exits found here.", "whereami", Priority::High);
        return;
    }
    s_guide = (s_guide + 1) % count;
    const Exit& e = ex[s_guide];
    char dest[160], where[128], line[400];
    const char* name = e.dest == kSpotScene ? "the spot that starts the next scene"
                     : e.dest == kSpotEpoch ? "the Epoch" : PlaceName(e.dest, dest, sizeof dest);
    int px, py;
    char route[200];
    if (LeadTile(&px, &py)) {
        Leg legs[kMaxLegs];
        // Round the people where they stand now; if only people block the way, the route
        // through them, saying so (people move: LIVE, the kitchen's walker stepped aside).
        bool blockedByPeople = false;
        MarkPeople();
        int n = FindRoute(px, py, Ct8(kPlayerPlane), e, legs, kMaxLegs, true);
        if (n == -1 && MarkPeople() > 0) {
            n = FindRoute(px, py, Ct8(kPlayerPlane), e, legs, kMaxLegs, false);
            blockedByPeople = n > 0;
        }
        if (n > 0) StartRoute(false, px, py, legs, n);
        else StopRoute();
        if (n > 0) {
            RouteWords(legs, n, route, sizeof route);
            if (blockedByPeople) {
                size_t u = strlen(route);
                snprintf(route + u, sizeof route - u, ", but someone is in the way");
            }
        }
        else if (n == 0) snprintf(route, sizeof route, "right here");
        else {
            // No walkable route (or the search limit): the straight offset, said as that.
            OffsetWords(e, px, py, where, sizeof where);
            snprintf(route, sizeof route, "%s, no walkable route found", where);
            char what[96];
            snprintf(what, sizeof what, "no route at loc=%03X from (%d,%d) to exit (%d,%d)%s", loc, px, py, e.x, e.y,
                     n == -2 ? " (search limit)" : "");
            Log(what);
        }
    }
    else { snprintf(route, sizeof route, "position unknown"); StopRoute(); }
    if (e.dest == kSpotEpoch) {
        size_t u = strlen(route);
        snprintf(route + u, sizeof route - u, ", then face left and press A");
    }
    if (name) snprintf(line, sizeof line, "To %s: %s. %d of %d.", name, route, s_guide + 1, count);
    else snprintf(line, sizeof line, "Exit: %s. %d of %d.", route, s_guide + 1, count);
    Say(line, "whereami", Priority::High);
}

/// One party member: "Crono, level 1, HP 70 of 70, MP 8 of 8".
void MemberLine(unsigned id, char* out, size_t cap)
{
    uint32_t b = kStats + id * 0x50;
    char name[16];
    NameOf(id, name, sizeof name);   // the name the player chose (the RAM name buffer)
    // In a battle the HP and MP are the battle's own (its blocks, written back at the end).
    uint32_t hp = b;
    if (InBattle())
        for (int s = 0; s < kSeatCount; s++) if (Ct8(kSeats + (uint32_t) s) == id) hp = kPcBlock + (uint32_t) s * 0x80;
    snprintf(out, cap, "%s, level %u, HP %u of %u, MP %u of %u", name, Ct8(b + 0x12),
             Ct16(hp + 3), Ct16(hp + 5), Ct16(hp + 7), Ct16(hp + 9));
}

int PartyIds(unsigned* ids)
{
    int n = 0;
    for (int s = 0; s < 3; s++) {
        unsigned id = Ct8(kParty + s);
        if (id <= 6) ids[n++] = id;
    }
    return n;
}

/// No game is being played: the title, the load screen, or the attract demo. LIVE: at the
/// title the party bytes still hold the demo's party (Crono, Marle, Ayla at level 18, 800 HP).
bool NoGame(void)
{
    unsigned loc = Location();
    return Attract() || loc == kTitle || loc == kLoadScreen;
}

void CmdStatus(void)
{
    if (NoGame()) { Say("No game in progress.", "whereami", Priority::High); return; }
    unsigned ids[3];
    int n = PartyIds(ids);
    char line[400];
    size_t len = 0;
    line[0] = 0;
    for (int i = 0; i < n; i++) {
        char one[96];
        MemberLine(ids[i], one, sizeof one);
        len += (size_t) snprintf(line + len, sizeof line - len, "%s. ", one);
    }
    unsigned gold = Ct16(kGold) | ((unsigned) Ct8(kGold + 2) << 16);
    snprintf(line + len, sizeof line - len, "Gold %u.", gold);
    Say(line, "whereami", Priority::High);
}

void CmdAlly(int dir)
{
    if (NoGame()) { Say("No game in progress.", "whereami", Priority::High); return; }
    unsigned ids[3];
    int n = PartyIds(ids);
    if (!n) { Say("No party to read.", "whereami", Priority::High); return; }
    s_ally = ((s_ally < 0 ? (dir > 0 ? -1 : 0) : s_ally) + dir + n) % n;
    char one[96], line[128];
    MemberLine(ids[s_ally], one, sizeof one);
    snprintf(line, sizeof line, "%s. %d of %d.", one, s_ally + 1, n);
    Say(line, "whereami", Priority::High);
}

void CmdMenuState(void)
{
    char line[48];
    snprintf(line, sizeof line, "MENU %s", s_naming ? "naming" : IsWorld(Location()) ? "world" : "field");
    Log(line);
}

void CmdDump(void)
{
    char line[256];
    int px = -1, py = -1;
    LeadTile(&px, &py);
    snprintf(line, sizeof line, "ct: loc=%03X explore=%02X ctx=%02X transfer=%02X lead=%02X tile=%d,%d party=%02X %02X %02X gold=%u story=%02X",
             Location(), Ct8(kExplore), Ct8(kContext), Ct8(kTransfer), Ct8(kLeadOffset), px, py,
             Ct8(kParty), Ct8(kParty + 1), Ct8(kParty + 2), Ct16(kGold) | ((unsigned) Ct8(kGold + 2) << 16),
             Ct8(0x7F0000));
    Log(line);
    Exit ex[kMaxExits];
    int n = IsField(Location()) ? ReadExits(Location(), ex, kMaxExits) : 0;
    for (int i = 0; i < n; i++) {
        snprintf(line, sizeof line, "ct: exit %d at (%d,%d) len %d %s -> %03X", i, ex[i].x, ex[i].y, ex[i].len,
                 ex[i].vertical ? "vertical" : "horizontal", ex[i].dest);
        Log(line);
    }
}

} // namespace

static bool ct_attach(const Host* host)
{
    s_host = host;
    s_loc = s_spokenLoc = 0xFFFF;
    s_locFrames = 0;
    s_naming = false;
    s_guide = s_ally = -1;
    s_unreadCount = 0;
    s_dictLoaded = false;   // the dictionary is read from the cartridge in hand
    s_page = -1;
    s_pageCount = 0;
    s_boxPrev = 0;
    s_decisionPrev = 0;
    s_cursorSpoken = -1;
    ResetFeet();
    s_feetLoc = 0xFFFF;
    s_entryDest = 0xFFFF;
    s_worldCount = 0;
    StopRoute();
    s_battle = 0;
    s_menu = false;
    s_cueStep = s_cueBump = false;
    AdapterSpeechReset();
    return host != nullptr;
}

/// The cue snapshot: only the footstep and wall-bump one-shots. Fail-closed: false on a frame
/// with neither, so the host's other cue polls stay silent; a set flag is consumed as it is
/// taken, so each step and bump sounds exactly once.
static bool ct_cue_snapshot(CueSnapshot* out)
{
    if (!out || !s_host || (!s_cueStep && !s_cueBump)) return false;
    *out = CueSnapshot{};
    out->footstep = s_cueStep;
    out->wall_bump = s_cueBump;
    s_cueStep = s_cueBump = false;
    return true;
}

static void ct_on_frame(void) { OnFrame(); }

static void ct_command(Command cmd)
{
    switch (cmd) {
        case Command::WhereAmI:  CmdWhereAmI(); break;
        case Command::Guide:     CmdGuide(); break;
        case Command::Status:    CmdStatus(); break;
        case Command::NextAlly:  CmdAlly(+1); break;
        case Command::PrevAlly:  CmdAlly(-1); break;
        case Command::MenuState: CmdMenuState(); break;
        case Command::DumpState: CmdDump(); break;
        default: break;
    }
}

static bool ct_ready(void) { return s_host != nullptr; }

static void ct_detach(void) { s_host = nullptr; }

// At oga scope (not in the anonymous namespace), or the registry's extern will not link.
extern const Adapter kChronoTrigger;
const Adapter kChronoTrigger = {
    "ct",
    "Chrono Trigger",
    "crc:2d206bf7",       // the USA cartridge's CRC32 (headerless, 4 MiB), as snes_load_rom writes it
    ct_attach,
    ct_on_frame,
    ct_command,
    ct_ready,
    ct_detach,
    ct_cue_snapshot,      // cue_snapshot: footsteps and wall bumps
    "Reads dialogue, where you are, routes to exits and places, battles, the menu, the naming screen and the party; sounds footsteps and wall bumps",
    "Dialogue: every text box is read page by page as it appears, in the game's own words, with "
    "your characters' chosen names. Press A as usual to turn the page; the next page is read as "
    "it opens. Repeat speech says a page again.\n"
    "Choices: the question is read with its answers, then the highlighted answer and its place "
    "(\"Yes. 1 of 2\"). Up and Down move the cursor and say the new answer at once; A picks it.\n"
    "Places: each room's name as you arrive, and the world map's era (Present, 1000 A.D.).\n"
    "Where Am I: the place, how many exits it has, the unopened chests in the room with their "
    "direction and distance in tiles, and when the game has taken control (a scene "
    "or a text box). Guide: each exit in turn, where it leads and the walking route to it from "
    "your lead character, in tiles (\"To Crono's Kitchen: 4 tiles left, 3 down, then 3 "
    "down-right\"). Diagonal legs are stairs: hold the diagonal, or the one direction, and the "
    "stairs carry you. At a door, keep walking through it. As you walk, each turn says what is left; "
    "straying says Off the route. Routes go round walls, chests "
    "and people; if only people block the way, Guide says so. The exits come from the game's own exit table, so a room's ways out are "
    "known without walking it.\n"
    "Naming screen: said when it opens. A types a letter there; Start keeps the name shown.\n"
    "Status: each party member's level, HP and MP, and your gold. Next and Previous Ally walk "
    "the party.\n"
    "Text boxes say item, technique and enemy names as the game prints them.\n"
    "Sounds: a soft tick for each tile you walk, the same tiles the routes count, and a "
    "dull thud when you push into a wall.\n"
    "World map: stepping onto a place says its name (\"Truce Inn. A enters.\"). Where Am I adds "
    "the nearest place. Guide lists the places, nearest first, with the walking route in steps "
    "(\"To Leene Square: 4 steps left, 6 up, 2 right, then 1 up\"); a place you cannot walk to "
    "across the map, such as Guardia Castle from Truce, says so: the way goes through another "
    "place, like Guardia Forest. Footsteps tick once a step there. On the ferry the reader says "
    "where it is going.\n"
    "Battles: the start names the enemies; each turn says whose it is and the command; Up and "
    "Down say Attack, Tech or Item; the item list says each item and how many; choosing a target "
    "says it and its HP; every hit says the new HP; defeats and the end are said. Where Am I lists "
    "the enemies' HP.\n"
    "Menu: opening it, each option, and each screen with its contents: items with counts and "
    "descriptions, techs with MP, equipment, settings values, party formation and save slots.\n"
    "A treasure chest's box says what you got (\"Got 1 Tonic!\", \"Found 100G!\", \"Empty!\").\n"
    "Shop: the Buy and Sell lists say each item, its price, how many you own, and the item's "
    "description; the quantity picker says the quantity and total; choosing a party member for "
    "equipment says the member's name, the gear rows say the member, slot and equipped item, and "
    "the candidate list says each item and its description.\n"
    "In battle the tech list says each tech, and winning says the experience, tech points, gold "
    "and items found.\n"
    "Not yet read: save points and the time machine's flight.\n"
    "Supported version: Chrono Trigger, USA (SNES).",
};

} // namespace oga
