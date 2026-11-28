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
 * WHAT IT DOES NOT READ YET (and stays silent about): dialogue text, menus, shops, battles,
 * the world map's own position and entrances, chests, and the path to an exit (Guide gives
 * the offset in tiles, not a route). Character names: the party's chosen names are not read;
 * each character is spoken by the default name.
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

const char* const kCharNames[7] = { "Crono", "Marle", "Lucca", "Robo", "Frog", "Ayla", "Magus" };

// The eight world maps, by the era label the game prints on them.
struct Era { const char* name; const char* year; };
const Era kEras[8] = {
    { "Present", "1000 A.D." }, { "Middle Ages", "600 A.D." }, { "Future", "2300 A.D." },
    { "Prehistoric", "65,000,000 B.C." }, { "Dark Ages", "12,000 B.C." },
    { "Kingdom of Zeal", "12,000 B.C." }, { "Last Village", "12,000 B.C." },
    { "Apocalypse", "1999 A.D." },
};

struct Exit { int x, y, len; bool vertical; unsigned dest; };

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
    char h[32] = "", v[32] = "";
    if (dx) snprintf(h, sizeof h, "%d %s %s", dx < 0 ? -dx : dx, (dx == 1 || dx == -1) ? "tile" : "tiles", dx < 0 ? "left" : "right");
    if (dy) snprintf(v, sizeof v, "%d %s", dy < 0 ? -dy : dy, dy < 0 ? "up" : "down");
    if (dx && dy) snprintf(out, cap, "%s, %s", h, v);
    else if (dx) snprintf(out, cap, "%s", h);
    else snprintf(out, cap, "%d %s %s", dy < 0 ? -dy : dy, (dy == 1 || dy == -1) ? "tile" : "tiles", dy < 0 ? "up" : "down");
}

/// The place line: "Crono's Kitchen." / "World map: Present, 1000 A.D." / nullptr.
bool PlaceLine(unsigned loc, char* out, size_t cap)
{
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
    if (loc == s_spokenLoc || (Ct8(kTransfer) & 0x80)) return;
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

void OnFrame(void)
{
    if (!s_host) return;
    TrackLocation();
    TrackNaming();
}

// ---- commands ----

void CmdWhereAmI(void)
{
    unsigned loc = Location();
    char line[320], place[160];
    if (s_naming) { Say("Naming screen. A types a letter; Start keeps the name shown.", "whereami", Priority::High); return; }
    if (Attract()) { Say("The title demo is playing.", "whereami", Priority::High); return; }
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
            snprintf(line + n, sizeof line - n, " The game has control.");
    }
    Say(line, "whereami", Priority::High);
}

/// Guide: each exit in turn, with where it leads and how far it is in tiles.
void CmdGuide(void)
{
    unsigned loc = Location();
    if (s_naming || Attract()) {
        Say(s_naming ? "Naming screen. Start keeps the name shown." : "The title demo is playing.", "whereami", Priority::High);
        return;
    }
    if (!IsField(loc)) {
        Say(IsWorld(loc) ? "On the world map, places are not listed yet." : "No exits to list here.", "whereami", Priority::High);
        return;
    }
    Exit ex[kMaxExits];
    int count = ReadExits(loc, ex, kMaxExits);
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
    char dest[160], where[64], line[320];
    const char* name = PlaceName(e.dest, dest, sizeof dest);
    int px, py;
    if (LeadTile(&px, &py)) OffsetWords(e, px, py, where, sizeof where);
    else snprintf(where, sizeof where, "position unknown");
    if (name) snprintf(line, sizeof line, "To %s: %s. %d of %d.", name, where, s_guide + 1, count);
    else snprintf(line, sizeof line, "Exit: %s. %d of %d.", where, s_guide + 1, count);
    Say(line, "whereami", Priority::High);
}

/// One party member: "Crono, level 1, HP 70 of 70, MP 8 of 8".
void MemberLine(unsigned id, char* out, size_t cap)
{
    uint32_t b = kStats + id * 0x50;
    snprintf(out, cap, "%s, level %u, HP %u of %u, MP %u of %u", kCharNames[id], Ct8(b + 0x12),
             Ct16(b + 3), Ct16(b + 5), Ct16(b + 7), Ct16(b + 9));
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
    AdapterSpeechReset();
    return host != nullptr;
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
    nullptr,              // cue_snapshot: no cues yet
    "Reads where you are, the room's exits and where they lead, the naming screen, and the party",
    "Places: each room's name as you arrive, and the world map's era (Present, 1000 A.D.).\n"
    "Where Am I: the place, how many exits it has, and when the game has taken control (a scene "
    "or a text box). Guide: each exit in turn, where it leads and how far it is in tiles from "
    "your lead character (\"To Crono's Kitchen: 1 tile left, 5 down\"). The exits come from the "
    "game's own exit table, so a room's ways out are known without walking it.\n"
    "Naming screen: said when it opens. A types a letter there; Start keeps the name shown.\n"
    "Status: each party member's level, HP and MP, and your gold. Next and Previous Ally walk "
    "the party.\n"
    "Not yet read: dialogue and text boxes, menus, shops, battles, chests, the world map's own "
    "position and entrances, and a walking route to an exit. Characters are spoken by their "
    "default names even if you renamed them.\n"
    "Supported version: Chrono Trigger, USA (SNES).",
};

} // namespace oga
