/*
 * n64_adapter.cpp — the Nintendo 64 adapter. A SEAM THAT REFUSES, like the NES one.
 *
 * ⛔ WHY IT EXISTS AT ALL: the user asked for a StarFox adapter, and the honest
 * answer is that this console has TWO independent blockers, not one. Writing the
 * refusal down is how the next person avoids re-investigating it.
 *
 * BLOCKER 1 — NO CORE. RESOLVED: Core/n64_core.cpp runs Mupen64Plus-Next (software
 * path). pokecore's LoadN64Rom looks the cartridge up in the registry first and
 * selects this console row only when no game reader matches. The first game reader,
 * Pokémon Stadium (Rev 2), is at the bottom of this file; every other N64 game still
 * lands here and plays without speech, because an adapter that invented addresses
 * would speak confident nonsense. n64_read (big-endian CPU view of RDRAM,
 * KSEG0/KSEG1/physical) is the read path readers use.
 *
 * BLOCKER 2 — AND THE MOD ITSELF CANNOT BE PORTED, EVEN WITH A CORE. The StarFox 64
 * accessibility work (ohylli/blind-starship) is NOT an emulator mod. It is a fork of
 * HarbourMasters/Starship, the StarFox 64 DECOMPILATION PORT: the game's own source
 * code re-implemented and compiled natively for PC. It speaks through PRISM
 * (ethindp/prism), a cross-platform screen-reader library, and renders its spatial
 * cues as true 3D binaural (HRTF) audio via Steam Audio.
 *
 *   * There is no ROM and no memory image for an adapter to read, because the game is
 *     not being emulated.
 *   * Its own README limits gameplay accessibility to TRAINING MODE.
 *   * Its cue design (see docs/research/accessibility-mods-survey.md §2c) is the part
 *     worth copying, not its code.
 *
 * ⛔ SO A STARFOX ADAPTER WOULD BE A NEW N64 LUA READER written against the N64 core,
 * with blind-starship as the DESIGN REFERENCE. That is a project of its own. Until a
 * reader lands this refuses, which the UI correctly presents as "no reader".
 *
 * game_code is empty for the same reason as the NES adapter: an N64 ROM's header
 * carries a different layout and the registry's four-character-code match at 0x0C
 * does not apply, so selection must come from the system registry, not a code.
 */
#include "adapter.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace oga {

namespace {

bool N64Attach(const Host* host)
{
    // Refuses on purpose: the core runs, but no N64 reader exists. Returning true would make
    // poke_adapter_ready() report a reader that cannot read.
    (void) host;
    return false;
}

} // namespace

extern const Adapter kNintendo64;

const Adapter kNintendo64 = {
    "n64",
    "Nintendo 64",
    "",
    N64Attach,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,     // cue_snapshot
    "Console only — no game-specific speech yet",
    "This entry is the Nintendo 64 console. Games play on Mupen64Plus-Next. "
    "Pokémon Stadium (USA, Rev 2) has its own reader; other N64 games play "
    "without speech.",
};

// ============================================================================
// POKÉMON STADIUM (USA, REV 2) — the first N64 game reader.
//
// WHY IT LIVES IN THIS FILE: every build in the repo (iOS glue, both Android
// lists, the host build, a dozen hand-written test link lines) already compiles
// n64_adapter.cpp. A second N64 TU would have to be threaded through all of them
// (scripts/adapter-sources-check.py enforces three). When a second N64 game
// lands, move both readers into their own files and update the lists then.
//
// SELECTION: pokecore's LoadN64Rom looks up "n64:<cartridge id>:<header
// revision>" before falling back to the console row above, so only the Rev 2
// cartridge (NPOE, revision byte 0x02 — MD5 6dc6820c...) reaches this reader.
// Rev 1.0 / 1.1 have different addresses (the +0x140 shift measured against the
// decompilation) and fall through to the console row: silence, not nonsense.
//
// ⛔ THE ADDRESS TRANSLATION — READ THIS BEFORE COMPARING WITH THE DOCS.
// docs/reverse-engineering/pokemon-stadium.md was measured on a mupen64plus
// bench that snapshotted RDRAM RAW: host-order 32-bit words, values read
// little-endian. Host::read* here returns the N64 CPU's big-endian view
// (n64_read, Core/n64_core.cpp). An aligned u32 is the same in both; a byte at
// raw offset R is the CPU byte at R ^ 3, and a little-endian u16 at raw R is the
// big-endian u16 at R ^ 2. Every sub-word address below is the CPU address,
// with the doc's raw figure beside it. Addresses marked LIVE were measured on
// the owner's cartridge through this app's own core (2026-11-26, a headless
// drive from boot through lineup and three battle turns); the method and the
// raw observations are in docs/design/pokemon-stadium-adapter.md.
//
// WHAT IT READS (docs/accessibility-tricks.md names the mod each idea is from):
//   * battles — the command-menu line, the Fight menu with the C button that
//     picks each move, the switch list, HP changes as the bar settles, faints,
//     switches, status and stat stages, and the GAME'S OWN battle text
//     ("Charmander used Flamethrower!", "It's super effective!") from its
//     message lines, with the enemy's nickname replaced by its species (§15.12:
//     the game's words first);
//   * the lineup screen ("select three") — your six with the button that picks
//     each, then each pick as it lands (§2.4: decision screens are menus too);
//   * a BRIEF mode (PokemonStadiumBriefSpeech): HP only at half and a quarter,
//     move names without PP, and no reader lines the game's own text already
//     carries (§1.7, §3.2, §4.4, §25.4);
//   * an UNREADABLES log: anything it meets and cannot name goes to the
//     reading log once, so every session is a coverage report (§25.3);
//   * PARITY (§25.1): in battle, the enemy walk lists only the enemy Pokémon
//     that have been on the field — a sighted player does not see the other
//     side's picks before they are sent out.
// ============================================================================

namespace {

const Host* s_host = nullptr;

uint8_t  St8 (uint32_t a) { return s_host && s_host->read8  ? s_host->read8 (s_host->ctx, a) : 0; }
uint16_t St16(uint32_t a) { return s_host && s_host->read16 ? s_host->read16(s_host->ctx, a) : 0; }
uint32_t St32(uint32_t a) { return s_host && s_host->read32 ? s_host->read32(s_host->ctx, a) : 0; }

// ---- addresses (CPU view; raw bench figure or LIVE in the comment) ----
constexpr uint32_t kStGameState   = 0x800757A8;  // u32, gCurrentGameState (LIVE: 1, 2, 4, 0x10, 0x20)
constexpr uint32_t kStFragTable   = 0x800A58F0;  // gFragments[]: 8 bytes each, u32 base first
constexpr int      kStFragLineup  = 94;          // LIVE: loaded on the lineup screen only (VS 97, battle 42+89)
constexpr uint32_t kStPickCountA  = 0x37AA;      // LIVE: lineup fragment base + this = picks made (0..3)
constexpr uint32_t kStPickCountB  = 0x37BB;      // LIVE: a second copy; both must agree
constexpr uint32_t kStPlayerStore = 0x800AE690;  // six records, word-aligned base
constexpr uint32_t kStFoeStore    = 0x800AE8AC;
constexpr uint32_t kStCountBack   = 0x1A;        // LIVE: store - 0x1A = team count (6 before battle, 3 in it)
constexpr uint32_t kStStride      = 0x54;
constexpr uint32_t kStOffSpecies  = 0x00;        // raw +0x03; national dex number (LIVE)
constexpr uint32_t kStOffHp       = 0x02;        // u16; raw u16 LE +0x00. The DISPLAYED HP: drains (LIVE)
constexpr uint32_t kStOffLevel    = 0x04;        // raw +0x07
constexpr uint32_t kStOffStatus   = 0x05;        // raw +0x06
constexpr uint32_t kStOffMoves    = 0x09;        // [U,R,D,L]; raw +0x0A,+0x09,+0x08,+0x0F
constexpr uint32_t kStOffPp       = 0x20;        // [U,R,D,L]; raw +0x23,+0x22,+0x21,+0x20
constexpr uint32_t kStOffMaxHp    = 0x26;        // u16; raw u16 LE +0x24
constexpr uint32_t kStOffNick     = 0x30;        // LIVE: nickname, NUL-terminated ("CHOP-MA")
constexpr uint32_t kStHudPlayer   = 0x800FCC58;  // u32: the HP the bar is heading to (LIVE: jumps first)
constexpr uint32_t kStHudFoe      = 0x800FCC5C;
constexpr uint32_t kStPhase       = 0x80285294;  // u32: 0 command (and intro), 1 Fight menu, 2 switch, 3 turn
constexpr uint32_t kStStageAttack  = 0x80285318; // stage + 7; raw index 3
constexpr uint32_t kStStageDefense = 0x80285319; //            raw index 2
constexpr uint32_t kStStageSpecial = 0x8028531B; //            raw index 0
constexpr uint32_t kStMsgBase     = 0x802860F9;  // LIVE: battle message lines, NUL-terminated ASCII
constexpr uint32_t kStMsgStride   = 0x40;
constexpr int      kStMsgSlots    = 8;
constexpr int      kStMsgMax      = 63;
// 0x8028531A (raw index 1) is Speed by the Gen 1 order, and Accuracy and
// Evasion would follow at 0x8028531C/D — but none was ever seen to move, so
// none is read. The foe's stage array is unlocated.

constexpr int kStRecords = 6;
constexpr int kStSettleFrames = 12;  // the displayed HP must hold this long before it is spoken
constexpr int kStLeaveFrames  = 30;  // frames without battle signals before battle state is dropped

const char* const kStSpecies[152] = {
    nullptr,
    "Bulbasaur", "Ivysaur", "Venusaur", "Charmander", "Charmeleon", "Charizard",
    "Squirtle", "Wartortle", "Blastoise", "Caterpie", "Metapod", "Butterfree",
    "Weedle", "Kakuna", "Beedrill", "Pidgey", "Pidgeotto", "Pidgeot",
    "Rattata", "Raticate", "Spearow", "Fearow", "Ekans", "Arbok",
    "Pikachu", "Raichu", "Sandshrew", "Sandslash", "Nidoran female", "Nidorina",
    "Nidoqueen", "Nidoran male", "Nidorino", "Nidoking", "Clefairy", "Clefable",
    "Vulpix", "Ninetales", "Jigglypuff", "Wigglytuff", "Zubat", "Golbat",
    "Oddish", "Gloom", "Vileplume", "Paras", "Parasect", "Venonat",
    "Venomoth", "Diglett", "Dugtrio", "Meowth", "Persian", "Psyduck",
    "Golduck", "Mankey", "Primeape", "Growlithe", "Arcanine", "Poliwag",
    "Poliwhirl", "Poliwrath", "Abra", "Kadabra", "Alakazam", "Machop",
    "Machoke", "Machamp", "Bellsprout", "Weepinbell", "Victreebel", "Tentacool",
    "Tentacruel", "Geodude", "Graveler", "Golem", "Ponyta", "Rapidash",
    "Slowpoke", "Slowbro", "Magnemite", "Magneton", "Farfetch'd", "Doduo",
    "Dodrio", "Seel", "Dewgong", "Grimer", "Muk", "Shellder",
    "Cloyster", "Gastly", "Haunter", "Gengar", "Onix", "Drowzee",
    "Hypno", "Krabby", "Kingler", "Voltorb", "Electrode", "Exeggcute",
    "Exeggutor", "Cubone", "Marowak", "Hitmonlee", "Hitmonchan", "Lickitung",
    "Koffing", "Weezing", "Rhyhorn", "Rhydon", "Chansey", "Tangela",
    "Kangaskhan", "Horsea", "Seadra", "Goldeen", "Seaking", "Staryu",
    "Starmie", "Mr. Mime", "Scyther", "Jynx", "Electabuzz", "Magmar",
    "Pinsir", "Tauros", "Magikarp", "Gyarados", "Lapras", "Ditto",
    "Eevee", "Vaporeon", "Jolteon", "Flareon", "Porygon", "Omanyte",
    "Omastar", "Kabuto", "Kabutops", "Aerodactyl", "Snorlax", "Articuno",
    "Zapdos", "Moltres", "Dratini", "Dragonair", "Dragonite", "Mewtwo",
    "Mew",
};

// Gen 1 move indices 1..165 (Pound .. Struggle). Run-together names from the
// GB era are split so a speech engine says them as words.
const char* const kStMoves[166] = {
    nullptr,
    "Pound", "Karate Chop", "Double Slap", "Comet Punch", "Mega Punch", "Pay Day",
    "Fire Punch", "Ice Punch", "Thunder Punch", "Scratch", "Vice Grip", "Guillotine",
    "Razor Wind", "Swords Dance", "Cut", "Gust", "Wing Attack", "Whirlwind",
    "Fly", "Bind", "Slam", "Vine Whip", "Stomp", "Double Kick",
    "Mega Kick", "Jump Kick", "Rolling Kick", "Sand Attack", "Headbutt", "Horn Attack",
    "Fury Attack", "Horn Drill", "Tackle", "Body Slam", "Wrap", "Take Down",
    "Thrash", "Double-Edge", "Tail Whip", "Poison Sting", "Twineedle", "Pin Missile",
    "Leer", "Bite", "Growl", "Roar", "Sing", "Supersonic",
    "Sonic Boom", "Disable", "Acid", "Ember", "Flamethrower", "Mist",
    "Water Gun", "Hydro Pump", "Surf", "Ice Beam", "Blizzard", "Psybeam",
    "Bubble Beam", "Aurora Beam", "Hyper Beam", "Peck", "Drill Peck", "Submission",
    "Low Kick", "Counter", "Seismic Toss", "Strength", "Absorb", "Mega Drain",
    "Leech Seed", "Growth", "Razor Leaf", "Solar Beam", "Poison Powder", "Stun Spore",
    "Sleep Powder", "Petal Dance", "String Shot", "Dragon Rage", "Fire Spin", "Thunder Shock",
    "Thunderbolt", "Thunder Wave", "Thunder", "Rock Throw", "Earthquake", "Fissure",
    "Dig", "Toxic", "Confusion", "Psychic", "Hypnosis", "Meditate",
    "Agility", "Quick Attack", "Rage", "Teleport", "Night Shade", "Mimic",
    "Screech", "Double Team", "Recover", "Harden", "Minimize", "Smokescreen",
    "Confuse Ray", "Withdraw", "Defense Curl", "Barrier", "Light Screen", "Haze",
    "Reflect", "Focus Energy", "Bide", "Metronome", "Mirror Move", "Self-Destruct",
    "Egg Bomb", "Lick", "Smog", "Sludge", "Bone Club", "Fire Blast",
    "Waterfall", "Clamp", "Swift", "Skull Bash", "Spike Cannon", "Constrict",
    "Amnesia", "Kinesis", "Soft-Boiled", "Hi Jump Kick", "Glare", "Dream Eater",
    "Poison Gas", "Barrage", "Leech Life", "Lovely Kiss", "Sky Attack", "Transform",
    "Bubble", "Dizzy Punch", "Spore", "Flash", "Psywave", "Splash",
    "Acid Armor", "Crabhammer", "Explosion", "Fury Swipes", "Bonemerang", "Rest",
    "Rock Slide", "Hyper Fang", "Sharpen", "Conversion", "Tri Attack", "Super Fang",
    "Slash", "Substitute", "Struggle",
};

// The four move slots in CPU order, named by the button that picks them. LIVE:
// the C buttons pick a move on the Fight menu; the d-pad does not.
const char* const kStSlotNames[4] = { "C-up", "C-right", "C-down", "C-left" };

// The lineup screen's button for each roster slot, as the screen draws it (LIVE,
// both teams: row one B, C-left, C-up; row two A, C-down, C-right — and the
// store's pre-battle order matched the screen's order for all twelve Pokémon).
const char* const kStLineupButtons[6] = { "B", "C-left", "C-up", "A", "C-down", "C-right" };

// The player's choice (a setting, not session state: attach/detach leave it).
bool s_brief = false;

struct StMon {
    bool valid;
    int species, level, status, hp, maxhp;
    int move[4];
    int pp[4];
};

/// One record, or valid=false when the bytes are not a Pokémon.
StMon StReadMon(uint32_t store, int i)
{
    StMon m{};
    uint32_t b = store + (uint32_t) i * kStStride;
    m.species = St8(b + kStOffSpecies);
    m.level   = St8(b + kStOffLevel);
    m.status  = St8(b + kStOffStatus);
    m.hp      = St16(b + kStOffHp);
    m.maxhp   = St16(b + kStOffMaxHp);
    for (int s = 0; s < 4; s++) {
        int id = St8(b + kStOffMoves + (uint32_t) s);
        m.move[s] = (id >= 1 && id <= 165) ? id : 0;
        // Gen 1 packing: the top two bits count PP Ups, the low six are the PP
        // left (the bench's "Metronome byte from 208" = three PP Ups, 16 PP).
        m.pp[s] = St8(b + kStOffPp + (uint32_t) s) & 0x3F;
    }
    m.valid = m.species >= 1 && m.species <= 151 && m.level >= 1 && m.level <= 100 &&
              m.maxhp >= 1 && m.maxhp <= 999 && m.hp <= m.maxhp;
    return m;
}

/// How many records the team has (LIVE: 6 before battle, 3 in it), or 0.
int StTeamCount(uint32_t store)
{
    int n = St8(store - kStCountBack);
    return (n >= 1 && n <= kStRecords) ? n : 0;
}

/// The status the byte proves, or nullptr. Freeze (0x20) is encoded but was
/// never seen live, so it is not spoken (docs/design/pokemon-stadium-adapter.md).
const char* StStatusWord(int s)
{
    if (s & 0x07) return "asleep";
    if (s & 0x40) return "paralyzed";
    if (s & 0x10) return "burned";
    if (s & 0x08) return "poisoned";
    return nullptr;
}

/// The status a byte proves, as a category, so a sleep counter ticking 3 -> 2
/// is not a change.
int StStatusKind(int s)
{
    if (s & 0x07) return 1;
    if (s & 0x40) return 2;
    if (s & 0x10) return 3;
    if (s & 0x08) return 4;
    return 0;
}

struct StSide {
    uint32_t store;
    uint32_t hud;
    const char* owner;      // "Your" / "Enemy"
    int active;             // record index, -1 = not resolved
    int lastActive;
    int spokenHp;           // the displayed HP last announced (or baselined)
    int pendingHp;
    int pendingFrames;
    int lastStatusKind;
    int cursor;             // NextAlly/NextEnemy position
    unsigned seen;          // bit i: record i has been on the field this battle
};

StSide s_me  = { kStPlayerStore, kStHudPlayer, "Your",  -1, -1, -1, -1, 0, 0, -1, 0 };
StSide s_foe = { kStFoeStore,    kStHudFoe,    "Enemy", -1, -1, -1, -1, 0, 0, -1, 0 };

bool s_inBattle = false;
int  s_outFrames = 0;
int  s_lastPhase = -1;
int  s_stages[3] = { 0, 0, 0 };      // Attack, Defense, Special; 0 = no baseline
char s_msg[kStMsgSlots][kStMsgMax + 1];
int  s_textGroup = 0;

bool s_onLineup = false;
int  s_picks = -1;
uint32_t s_lastState = 0xFFFFFFFF;

// One-shot health beeps for the cue synth (the MKT/MKU family: foe right, you left).
bool  s_foeBeep = false, s_ownBeep = false;
float s_foeBeepHz = 0, s_ownBeepHz = 0;

// The unreadables log: each key is logged once per attach.
uint32_t s_unread[32];
int      s_unreadCount = 0;

void StSay(const char* s, const char* group, Priority pri, uint32_t expiry = kAnnounceDefault)
{
    if (!AdapterNoteSpoken(s) && pri != Priority::High) return;
    if (s_host && s_host->announce_q)
        announce(s_host->announce_q, Announcement{s, pri, group, nullptr, expiry, 0, -1}, s_host->now_ms);
    else if (s_host && s_host->speak)
        s_host->speak(s_host->ctx, s, pri == Priority::High);
}

void StLog(const char* s)
{
    if (s_host && s_host->log) s_host->log(s_host->ctx, s);
}

/// Log something the reader met and could not name — once per key.
void StUnread(uint32_t key, const char* what)
{
    for (int i = 0; i < s_unreadCount; i++) if (s_unread[i] == key) return;
    if (s_unreadCount < (int) (sizeof s_unread / sizeof s_unread[0])) s_unread[s_unreadCount++] = key;
    char line[192];
    snprintf(line, sizeof line, "UNREAD stadium: %s", what);
    StLog(line);
}

int StPhase(void)
{
    uint32_t p = St32(kStPhase);
    return p <= 3 ? (int) p : -1;
}

/// The HUD HP word, or -1 when it is not an HP value.
int StHud(const StSide& side)
{
    uint32_t v = St32(side.hud);
    return v <= 999 ? (int) v : -1;
}

const char* StName(int species) { return (species >= 1 && species <= 151) ? kStSpecies[species] : "Pokémon"; }

/// Which record is on the field: the one whose HP matches the HUD word, among
/// the team's own records. A tie keeps the battler already known; a tie with
/// none known resolves only when every tied record is the same species. While
/// a bar drains the HUD word is already at its target and nothing matches; the
/// caller keeps the battler it had.
int StResolve(const StSide& side)
{
    int hud = StHud(side);
    int n = StTeamCount(side.store);
    if (hud < 0 || !n) return -1;
    int first = -1, count = 0;
    bool sameSpecies = true;
    int species = 0;
    for (int i = 0; i < n; i++) {
        StMon m = StReadMon(side.store, i);
        if (!m.valid || m.hp != hud) continue;
        if (i == side.active) return i;
        // A fainted Pokémon is never sent out: when the battler on the field is
        // knocked out, the HUD word reaches 0 before its own record has drained,
        // and a teammate that fainted earlier must not "match" it.
        if (m.hp == 0) continue;
        if (first < 0) { first = i; species = m.species; }
        else if (m.species != species) sameSpecies = false;
        count++;
    }
    if (count == 1 || (count > 1 && sameSpecies)) return first;
    return -1;
}

/// True when some real record of the team shows the HUD's HP.
bool StHudMatches(const StSide& side)
{
    int hud = StHud(side);
    int n = StTeamCount(side.store);
    if (hud < 0 || !n) return false;
    for (int i = 0; i < n; i++) {
        StMon m = StReadMon(side.store, i);
        if (m.valid && m.hp == hud) return true;
    }
    return false;
}

/// The words that hold for the whole battle: a phase value, HUD words that are
/// HP values, and a team count on both sides.
bool StBattleSignals(void)
{
    return StPhase() >= 0 && StHud(s_me) >= 0 && StHud(s_foe) >= 0 &&
           StTeamCount(kStPlayerStore) && StTeamCount(kStFoeStore);
}

/// ENTERING a battle needs more: each HUD word must match a real record and
/// the two must not both be zero. ⛔ LIVE 2026-11-26: the store is already full
/// on the ladder, VS and lineup screens, where both HUD words read 0 — a
/// looser entry spoke "Your Pokémon, 0 HP" there. Once in, the signals alone
/// keep the battle: mid-hit the HUD word is at its target while the record
/// drains toward it, so they do not match for a second or two (that gap is
/// why an earlier gate dropped out and spoke no damage at all).
bool StBattleEntry(void)
{
    return StBattleSignals() && StHudMatches(s_me) && StHudMatches(s_foe) &&
           (StHud(s_me) > 0 || StHud(s_foe) > 0);
}

/// "Your Charmander, 111 of 126" (+ ", paralyzed"), from the record on the field.
void StBattlerLine(const StSide& side, char* out, size_t cap)
{
    if (side.active < 0) {
        int hud = StHud(side);
        if (hud >= 0) snprintf(out, cap, "%s Pokémon, %d HP", side.owner, hud);
        else snprintf(out, cap, "%s Pokémon, health unknown", side.owner);
        return;
    }
    StMon m = StReadMon(side.store, side.active);
    const char* st = StStatusWord(m.status);
    // LIVE: a fainted Pokémon keeps its status byte ("burned, 0 of 142" was the
    // first wording). Fainted is the only fact that matters then.
    if (m.hp == 0) snprintf(out, cap, "%s %s, fainted", side.owner, StName(m.species));
    else if (st) snprintf(out, cap, "%s %s, %s, %d of %d", side.owner, StName(m.species), st, m.hp, m.maxhp);
    else    snprintf(out, cap, "%s %s, %d of %d", side.owner, StName(m.species), m.hp, m.maxhp);
}

void StTurnLine(char* out, size_t cap)
{
    char a[96], b[96];
    StBattlerLine(s_me, a, sizeof a);
    StBattlerLine(s_foe, b, sizeof b);
    snprintf(out, cap, "%s. %s.", a, b);
}

/// "C-up, Flamethrower, 15 PP. C-right, Slash, 20 PP. ..." — each move with the
/// button that picks it; brief mode drops the PP (Status still has it).
bool StMovesLine(char* out, size_t cap, bool withPp)
{
    if (s_me.active < 0) return false;
    StMon m = StReadMon(s_me.store, s_me.active);
    size_t n = 0;
    out[0] = 0;
    for (int s = 0; s < 4; s++) {
        if (!m.move[s]) continue;
        int w = withPp
            ? snprintf(out + n, cap - n, "%s%s, %s, %d PP.", n ? " " : "", kStSlotNames[s], kStMoves[m.move[s]], m.pp[s])
            : snprintf(out + n, cap - n, "%s%s, %s.", n ? " " : "", kStSlotNames[s], kStMoves[m.move[s]]);
        if (w < 0 || (size_t) w >= cap - n) break;
        n += (size_t) w;
    }
    return n > 0;
}

/// One team member: "Ivysaur, level 50, 95 of 141, poisoned".
void StMonLine(const StMon& m, char* out, size_t cap)
{
    const char* st = StStatusWord(m.status);
    if (m.hp == 0)
        snprintf(out, cap, "%s, level %d, fainted", StName(m.species), m.level);
    else if (st)
        snprintf(out, cap, "%s, level %d, %d of %d, %s", StName(m.species), m.level, m.hp, m.maxhp, st);
    else
        snprintf(out, cap, "%s, level %d, %d of %d", StName(m.species), m.level, m.hp, m.maxhp);
}

/// The switch screen: who can come in (the team's own records only).
void StBenchLine(char* out, size_t cap)
{
    size_t n = (size_t) snprintf(out, cap, "Switch.");
    int shown = 0;
    int count = StTeamCount(s_me.store);
    for (int i = 0; i < count && n < cap; i++) {
        if (i == s_me.active) continue;
        StMon m = StReadMon(s_me.store, i);
        if (!m.valid || m.hp == 0) continue;
        char one[96];
        StMonLine(m, one, sizeof one);
        int w = snprintf(out + n, cap - n, " %s.", one);
        if (w < 0) break;
        n += (size_t) w;
        shown++;
    }
    if (!shown && n < cap) snprintf(out + n, cap - n, " No one else can battle.");
}

float StPitch(float lo, float hi, float frac)
{
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    return lo * powf(hi / lo, frac);   // logarithmic: full health high, near death low
}

// ---- the game's own battle text -------------------------------------------

bool StUpper(char c) { return c >= 'A' && c <= 'Z'; }
bool StLetter(char c) { return StUpper(c) || (c >= 'a' && c <= 'z'); }

/// A record's nickname, raw bytes (may carry the ♀/♂ glyph bytes), or "" when unset.
void StNick(uint32_t store, int i, uint8_t* out, int cap)
{
    int n = 0;
    uint32_t b = store + (uint32_t) i * kStStride + kStOffNick;
    for (; n < cap - 1 && n < 11; n++) {
        uint8_t c = St8(b + (uint32_t) n);
        if (!c) break;
        out[n] = c;
    }
    out[n] = 0;
}

/// Turn one raw message line into speech: the enemy's nicknames become
/// "Enemy <species>" (the game shows reversed nicknames such as CHOP-MA; the
/// spec says speech names the species), your own nicknames become the species,
/// leftover non-ASCII bytes are dropped (logged as unreadable), and ALL-CAPS
/// words are put in ordinary case so a speech engine does not spell them.
bool StCleanMessage(const uint8_t* raw, int len, int slot, char* out, size_t cap)
{
    struct Name { uint8_t nick[12]; int nlen; char word[48]; };
    Name names[2 * kStRecords];
    int nn = 0;
    for (int t = 0; t < 2; t++) {
        const StSide& side = t ? s_foe : s_me;
        for (int i = 0; i < kStRecords; i++) {
            StMon m = StReadMon(side.store, i);
            if (!m.valid) continue;
            Name& nm = names[nn];
            StNick(side.store, i, nm.nick, sizeof nm.nick);
            nm.nlen = (int) strlen((const char*) nm.nick);
            if (nm.nlen < 2) continue;
            snprintf(nm.word, sizeof nm.word, "%s%s", t ? "Enemy " : "", StName(m.species));
            nn++;
        }
    }
    char tmp[256];
    size_t n = 0;
    bool dropped = false;
    for (int i = 0; i < len && n < sizeof tmp - 1;) {
        bool startOk = i == 0 || !StLetter((char) raw[i - 1]);
        int hit = -1;
        for (int k = 0; startOk && k < nn; k++) {
            if (i + names[k].nlen > len || memcmp(raw + i, names[k].nick, (size_t) names[k].nlen) != 0) continue;
            int after = i + names[k].nlen;
            if (after < len && StLetter((char) raw[after])) continue;
            if (hit < 0 || names[k].nlen > names[hit].nlen) hit = k;
        }
        if (hit >= 0) {
            int w = snprintf(tmp + n, sizeof tmp - n, "%s", names[hit].word);
            if (w > 0) n += (size_t) w;
            i += names[hit].nlen;
            continue;
        }
        uint8_t c = raw[i++];
        if (c >= 32 && c < 127) tmp[n++] = (char) c;
        else dropped = true;
    }
    tmp[n < sizeof tmp ? n : sizeof tmp - 1] = 0;
    if (dropped) {
        char what[96];
        snprintf(what, sizeof what, "message line %d had bytes that are not text: \"%.40s\"", slot, tmp);
        StUnread(0x40000000u | (uint32_t) slot, what);
    }
    // Ordinary case for ALL-CAPS words, except the game's own abbreviations.
    int letters = 0;
    size_t o = 0;
    for (size_t i = 0; tmp[i] && o < cap - 1;) {
        if (StUpper(tmp[i])) {
            size_t j = i;
            while (tmp[j] && (StUpper(tmp[j]) || ((tmp[j] == '-' || tmp[j] == '\'') && StUpper(tmp[j + 1])))) j++;
            size_t wl = j - i;
            bool keep = wl < 2 || (wl == 2 && ((tmp[i] == 'H' && tmp[i + 1] == 'P') || (tmp[i] == 'P' && tmp[i + 1] == 'P') ||
                                               (tmp[i] == 'O' && tmp[i + 1] == 'K')));
            bool wordEnds = !StLetter(tmp[j]);
            for (size_t k = i; k < j && o < cap - 1; k++) {
                char c = tmp[k];
                // "KARATE CHOP" -> "Karate Chop", "SAND-ATTACK" -> "Sand-Attack",
                // "FARFETCH'D" -> "Farfetch'd". A run that runs into lowercase
                // ("MACHOPs") is left alone: it is not a whole capitalised word.
                if (!keep && wordEnds && k > i && StUpper(c) && tmp[k - 1] != '-') c = (char) (c + 32);
                out[o++] = c;
                if (StLetter(c)) letters++;
            }
            i = j;
            continue;
        }
        if (StLetter(tmp[i])) letters++;
        out[o++] = tmp[i++];
    }
    out[o] = 0;
    return letters >= 2;
}

/// Every message line that changed since the last frame, spoken in line order
/// as one item. LIVE: the game writes a whole action's lines at once as it
/// resolves (the move, then "It was burned!" a few lines down), a little ahead
/// of the animation, and clears a line by zeroing its first byte.
void StTrackMessages(void)
{
    char batch[512];
    size_t n = 0;
    batch[0] = 0;
    for (int s = 0; s < kStMsgSlots; s++) {
        uint8_t raw[kStMsgMax + 1];
        int len = 0;
        uint32_t base = kStMsgBase + kStMsgStride * (uint32_t) s;
        for (; len < kStMsgMax; len++) {
            uint8_t c = St8(base + (uint32_t) len);
            if (!c) break;
            raw[len] = c;
        }
        raw[len] = 0;
        if (strcmp((const char*) raw, s_msg[s]) == 0) continue;
        memcpy(s_msg[s], raw, (size_t) len + 1);
        if (!len) continue;
        char line[192];
        if (!StCleanMessage(raw, len, s, line, sizeof line)) continue;
        int w = snprintf(batch + n, sizeof batch - n, "%s%s", n ? " " : "", line);
        if (w > 0 && (size_t) w < sizeof batch - n) n += (size_t) w;
    }
    if (!n) return;
    // Rotating groups: a batch must not replace the one still waiting behind
    // the line in flight (one pending item per group).
    static const char* const kGroups[4] = { "stadium-text-a", "stadium-text-b", "stadium-text-c", "stadium-text-d" };
    StSay(batch, kGroups[s_textGroup], Priority::Normal, 12000);
    s_textGroup = (s_textGroup + 1) % 4;
}

// ---- battle tracking ---------------------------------------------------------

void StBaselineSide(StSide& side)
{
    side.active = StResolve(side);
    side.lastActive = side.active;
    side.seen = side.active >= 0 ? (1u << side.active) : 0;
    StMon m = side.active >= 0 ? StReadMon(side.store, side.active) : StMon{};
    side.spokenHp = side.active >= 0 ? m.hp : -1;
    side.pendingHp = -1;
    side.pendingFrames = 0;
    side.lastStatusKind = side.active >= 0 ? StStatusKind(m.status) : 0;
    side.cursor = -1;
}

void StBaselineStages(void)
{
    const uint32_t addrs[3] = { kStStageAttack, kStStageDefense, kStStageSpecial };
    for (int k = 0; k < 3; k++) {
        int v = St8(addrs[k]);
        s_stages[k] = (v >= 1 && v <= 13) ? v : 0;
    }
}

void StResetBattle(void)
{
    s_inBattle = false;
    s_outFrames = 0;
    s_lastPhase = -1;
    s_me.active = s_me.lastActive = s_foe.active = s_foe.lastActive = -1;
    s_me.cursor = s_foe.cursor = -1;
    s_me.seen = s_foe.seen = 0;
    s_stages[0] = s_stages[1] = s_stages[2] = 0;
    s_foeBeep = s_ownBeep = false;
    memset(s_msg, 0, sizeof s_msg);
}

const char* StGroup(const StSide& side) { return &side == &s_me ? "stadium-me" : "stadium-foe"; }

/// A new battler on the field. Returns true when it changed this frame.
bool StTrackSwitch(StSide& side)
{
    int now = StResolve(side);
    if (now >= 0) side.active = now;
    if (side.active < 0 || side.active == side.lastActive) return false;
    bool first = side.lastActive < 0;
    side.lastActive = side.active;
    side.seen |= 1u << side.active;
    StMon m = StReadMon(side.store, side.active);
    side.spokenHp = m.hp;
    side.pendingHp = -1;
    side.pendingFrames = 0;
    side.lastStatusKind = StStatusKind(m.status);
    // Brief mode leaves this to the game's own "Go! ...!" line.
    if (!first && !s_brief) {
        char line[96];
        if (&side == &s_me) snprintf(line, sizeof line, "Go, %s.", StName(m.species));
        else snprintf(line, sizeof line, "Enemy sent out %s.", StName(m.species));
        StSay(line, StGroup(side), Priority::Normal, 4000);
    }
    return true;
}

/// HP changes on the battler on the field, read from its RECORD — the value the
/// bar shows as it drains — and spoken once it has held still. Full mode says
/// every settled change; brief mode only a fall below half or a quarter. Both
/// say a faint, and a drop raises the side's health beep.
void StTrackHp(StSide& side)
{
    if (side.active < 0) return;
    StMon m = StReadMon(side.store, side.active);
    if (!m.valid) return;
    int hp = m.hp;
    if (side.spokenHp < 0) { side.spokenHp = hp; return; }
    if (hp == side.spokenHp) { side.pendingHp = -1; side.pendingFrames = 0; return; }
    if (hp != side.pendingHp) { side.pendingHp = hp; side.pendingFrames = 0; return; }
    if (++side.pendingFrames < kStSettleFrames) return;

    int was = side.spokenHp;
    side.spokenHp = hp;
    side.pendingHp = -1;
    side.pendingFrames = 0;

    const char* name = StName(m.species);
    char line[128];
    line[0] = 0;
    if (hp == 0) {
        snprintf(line, sizeof line, "%s %s fainted.", side.owner, name);
    } else if (!s_brief) {
        if (hp < was) snprintf(line, sizeof line, "%s %s took %d. %d of %d.", side.owner, name, was - hp, hp, m.maxhp);
        else snprintf(line, sizeof line, "%s %s recovered %d. %d of %d.", side.owner, name, hp - was, hp, m.maxhp);
    } else if (hp < was) {
        // Thresholds (Budokai Access's "below half, below a quarter").
        if (was * 4 > m.maxhp && hp * 4 <= m.maxhp)
            snprintf(line, sizeof line, "%s %s, below a quarter. %d of %d.", side.owner, name, hp, m.maxhp);
        else if (was * 2 > m.maxhp && hp * 2 <= m.maxhp)
            snprintf(line, sizeof line, "%s %s, below half. %d of %d.", side.owner, name, hp, m.maxhp);
    }
    if (line[0]) StSay(line, StGroup(side), Priority::Normal, 6000);

    if (hp < was) {
        float frac = (float) hp / (float) m.maxhp;
        if (&side == &s_me) { s_ownBeep = true; s_ownBeepHz = StPitch(110.0f, 440.0f, frac); }
        else                { s_foeBeep = true; s_foeBeepHz = StPitch(220.0f, 880.0f, frac); }
    }
}

/// A status landing or clearing on the battler on the field (full mode; the
/// game's own text says "It was burned!" in both).
void StTrackStatus(StSide& side)
{
    if (side.active < 0) return;
    StMon m = StReadMon(side.store, side.active);
    if (!m.valid) return;
    int kind = StStatusKind(m.status);
    if (kind == side.lastStatusKind) return;
    int was = side.lastStatusKind;
    side.lastStatusKind = kind;
    if (m.hp == 0 || s_brief) return;   // a faint clears status; the faint line says enough
    char line[96];
    if (kind) snprintf(line, sizeof line, "%s %s is %s.", side.owner, StName(m.species), StStatusWord(m.status));
    else if (was == 1) snprintf(line, sizeof line, "%s %s woke up.", side.owner, StName(m.species));
    else snprintf(line, sizeof line, "%s %s is cured.", side.owner, StName(m.species));
    StSay(line, StGroup(side), Priority::Normal, 4000);
}

/// The player's stat stages that are crowned: Attack, Defense, Special (full mode).
void StTrackStages(bool switched)
{
    if (switched) { StBaselineStages(); return; }
    static const char* const kStat[3] = { "Attack", "Defense", "Special" };
    const uint32_t addrs[3] = { kStStageAttack, kStStageDefense, kStStageSpecial };
    int now[3];
    for (int k = 0; k < 3; k++) {
        now[k] = St8(addrs[k]);
        if (now[k] < 1 || now[k] > 13) { StBaselineStages(); return; }   // transition garbage
    }
    for (int k = 0; k < 3; k++) {
        if (!s_stages[k]) { s_stages[k] = now[k]; continue; }
        int d = now[k] - s_stages[k];
        s_stages[k] = now[k];
        if (!d || s_brief) continue;
        char line[64];
        const char* how = d >= 2 ? "rose sharply" : d == 1 ? "rose" : d == -1 ? "fell" : "fell sharply";
        snprintf(line, sizeof line, "Your %s %s.", kStat[k], how);
        StSay(line, "stadium-stage", Priority::Normal, 4000);
    }
}

void StTrackPhase(void)
{
    int phase = StPhase();
    if (phase == s_lastPhase) return;
    s_lastPhase = phase;
    char line[512];
    switch (phase) {
        case 0:
            StTurnLine(line, sizeof line);
            StSay(line, "stadium-prompt", Priority::Normal, 8000);
            break;
        case 1:
            if (StMovesLine(line, sizeof line, !s_brief)) StSay(line, "stadium-prompt", Priority::Normal, 8000);
            break;
        case 2:
            StBenchLine(line, sizeof line);
            StSay(line, "stadium-prompt", Priority::Normal, 8000);
            break;
        default:
            break;   // 3: the turn plays out; its events and the game's text speak for themselves
    }
}

// ---- the lineup screen ------------------------------------------------------

/// The lineup fragment's base while that screen is loaded, else 0.
uint32_t StLineupBase(void)
{
    uint32_t base = St32(kStFragTable + (uint32_t) kStFragLineup * 8);
    if (base < 0x80000000u || base >= 0x80800000u) return 0;
    if (!StTeamCount(kStPlayerStore) || !StReadMon(kStPlayerStore, 0).valid) return 0;
    return base;
}

/// Picks made so far, or -1 when the two copies disagree.
int StPicks(uint32_t base)
{
    int a = St8(base + kStPickCountA), b = St8(base + kStPickCountB);
    return (a == b && a <= kStRecords) ? a : -1;
}

/// "B, Bulbasaur. C-left, Ivysaur. ..." for your roster.
void StLineupTeamLine(char* out, size_t cap)
{
    size_t n = 0;
    out[0] = 0;
    int count = StTeamCount(kStPlayerStore);
    for (int i = 0; i < count && i < kStRecords; i++) {
        StMon m = StReadMon(kStPlayerStore, i);
        if (!m.valid) continue;
        int w = snprintf(out + n, cap - n, "%s%s, %s.", n ? " " : "", kStLineupButtons[i], StName(m.species));
        if (w < 0 || (size_t) w >= cap - n) break;
        n += (size_t) w;
    }
}

void StTrackLineup(void)
{
    uint32_t base = StLineupBase();
    if (!base) {
        s_onLineup = false;
        s_picks = -1;
        return;
    }
    char line[512], team[400];
    if (!s_onLineup) {
        s_onLineup = true;
        s_picks = StPicks(base);
        s_me.cursor = s_foe.cursor = -1;
        StLineupTeamLine(team, sizeof team);
        snprintf(line, sizeof line, "Choose your team. %s", team);
        StSay(line, "stadium-prompt", Priority::Normal, 15000);
        return;
    }
    int picks = StPicks(base);
    if (picks < 0 || picks == s_picks) return;
    s_picks = picks;
    snprintf(line, sizeof line, "Picked %d.", picks);
    StSay(line, "stadium-prompt", Priority::Normal, 4000);
}

// ---- the frame ---------------------------------------------------------------

const char* StScreenName(uint32_t state)
{
    // Only the values seen live on the Rev 2 cartridge.
    switch (state) {
        case 0x01: return "Opening";
        case 0x02: return "Title screen";
        case 0x04: return "Main menu";
        case 0x10: return "Area select";
        case 0x20: return "Pokémon Stadium";
        default:   return nullptr;
    }
}

void StTrackState(void)
{
    uint32_t st = St32(kStGameState);
    if (st == s_lastState) return;
    s_lastState = st;
    if (!StScreenName(st)) {
        char what[64];
        snprintf(what, sizeof what, "game state 0x%X has no name", st);
        StUnread(0x10000000u | (st & 0x0FFFFFFFu), what);
    }
}

void StOnFrame(void)
{
    if (!s_host) return;
    StTrackState();
    if (s_inBattle ? StBattleSignals() : StBattleEntry()) {
        s_outFrames = 0;
    } else {
        if (s_inBattle) {
            // Log what broke the battle, once: a phase word or team count the
            // reader has no meaning for.
            uint32_t p = St32(kStPhase);
            if (p > 3) {
                char what[64];
                snprintf(what, sizeof what, "battle phase word 0x%08X", p);
                StUnread(0x20000000u | (p & 0x0FFFFFFFu), what);
            }
            if (++s_outFrames >= kStLeaveFrames) StResetBattle();
        }
        StTrackLineup();
        return;
    }
    s_onLineup = false;
    if (!s_inBattle) {
        s_inBattle = true;
        StBaselineSide(s_me);
        StBaselineSide(s_foe);
        StBaselineStages();
        memset(s_msg, 0, sizeof s_msg);
        s_lastPhase = -1;
    }
    bool meSwitched = StTrackSwitch(s_me);
    StTrackSwitch(s_foe);
    StTrackHp(s_me);
    StTrackHp(s_foe);
    StTrackStatus(s_me);
    StTrackStatus(s_foe);
    StTrackStages(meSwitched);
    StTrackMessages();
    StTrackPhase();
}

// ---- commands ----------------------------------------------------------------

void StCmdWhereAmI(void)
{
    char line[512];
    if (s_inBattle) {
        StTurnLine(line, sizeof line);
        StSay(line, "whereami", Priority::High);
        return;
    }
    uint32_t base = StLineupBase();
    if (base) {
        char team[400];
        StLineupTeamLine(team, sizeof team);
        int picks = StPicks(base);
        if (picks >= 0) snprintf(line, sizeof line, "Lineup, %d picked. %s", picks, team);
        else snprintf(line, sizeof line, "Lineup. %s", team);
        StSay(line, "whereami", Priority::High);
        return;
    }
    const char* screen = StScreenName(St32(kStGameState));
    if (screen) snprintf(line, sizeof line, "%s. Only battles and the lineup are read so far.", screen);
    else snprintf(line, sizeof line, "Not in a battle. Only battles and the lineup are read so far.");
    StSay(line, "whereami", Priority::High);
}

/// The long form (Accessible Arena's "details on request"): the battler on the
/// field, every move with its PP, and any crowned stat stage that has moved.
void StCmdStatus(void)
{
    if (!s_inBattle || s_me.active < 0) { StCmdWhereAmI(); return; }
    StMon m = StReadMon(s_me.store, s_me.active);
    char moves[320], line[512];
    if (!StMovesLine(moves, sizeof moves, true)) moves[0] = 0;
    size_t n = (size_t) snprintf(line, sizeof line, "%s, %d of %d. %s", StName(m.species), m.hp, m.maxhp, moves);
    static const char* const kStat[3] = { "Attack", "Defense", "Special" };
    const uint32_t addrs[3] = { kStStageAttack, kStStageDefense, kStStageSpecial };
    for (int k = 0; k < 3 && n < sizeof line; k++) {
        int v = St8(addrs[k]);
        if (v < 1 || v > 13 || v == 7) continue;
        int w = snprintf(line + n, sizeof line - n, " %s %+d.", kStat[k], v - 7);
        if (w > 0) n += (size_t) w;
    }
    StSay(line, "whereami", Priority::High);
}

/// Walk a team. In battle: your team's own records; the enemy's only as far as
/// they have been on the field. On the lineup: both rosters, yours with buttons.
void StCmdCycle(StSide& side, int dir)
{
    bool lineup = !s_inBattle && StLineupBase();
    if (!s_inBattle && !lineup) { StSay("Not in a battle.", "whereami", Priority::High); return; }
    bool foe = &side == &s_foe;
    int count = StTeamCount(side.store);
    // The records this walk may name.
    bool allowed[kStRecords] = {};
    int total = 0;
    for (int i = 0; i < count; i++) {
        if (!StReadMon(side.store, i).valid) continue;
        if (s_inBattle && foe && !(side.seen & (1u << i))) continue;
        allowed[i] = true;
        total++;
    }
    if (!total) {
        StSay(foe ? "No enemy Pokémon seen yet." : "Your team is not readable.", "whereami", Priority::High);
        return;
    }
    for (int step = 0; step < kStRecords; step++) {
        side.cursor = (side.cursor + dir + kStRecords) % kStRecords;
        if (!allowed[side.cursor]) continue;
        int pos = 0;
        for (int i = 0; i <= side.cursor; i++) if (allowed[i]) pos++;
        StMon m = StReadMon(side.store, side.cursor);
        char one[96], line[224];
        if (lineup) {
            if (foe) snprintf(line, sizeof line, "%s, level %d. %d of %d.", StName(m.species), m.level, pos, total);
            else snprintf(line, sizeof line, "%s, %s, level %d. %d of %d.", kStLineupButtons[side.cursor],
                          StName(m.species), m.level, pos, total);
        } else {
            StMonLine(m, one, sizeof one);
            if (foe) {
                int unseen = 0;
                for (int i = 0; i < count; i++) if (StReadMon(side.store, i).valid && !(side.seen & (1u << i))) unseen++;
                snprintf(line, sizeof line, "%s%s. %d of %d seen%s", side.cursor == side.active ? "On the field: " : "",
                         one, pos, total, unseen ? ", more not yet seen." : ".");
            } else {
                snprintf(line, sizeof line, "%s%s. %d of %d.", side.cursor == side.active ? "On the field: " : "",
                         one, pos, total);
            }
        }
        StSay(line, "whereami", Priority::High);
        return;
    }
}

void StCmdMenuState(void)
{
    static const char* const kPhase[4] = { "battle-command", "battle-moves", "battle-switch", "battle-turn" };
    char line[64];
    int phase = s_inBattle ? StPhase() : -1;
    if (phase >= 0) snprintf(line, sizeof line, "MENU %s", kPhase[phase]);
    else snprintf(line, sizeof line, "MENU %s", StLineupBase() ? "lineup" : "none");
    StLog(line);
}

void StCmdDump(void)
{
    char line[256];
    uint32_t lb = StLineupBase();
    snprintf(line, sizeof line, "stadium: state=%08X phase=%08X hud=%u/%u count=%d/%d stages=%02X %02X %02X active=%d/%d lineup=%08X picks=%d brief=%d",
             St32(kStGameState), St32(kStPhase), St32(kStHudPlayer), St32(kStHudFoe),
             St8(kStPlayerStore - kStCountBack), St8(kStFoeStore - kStCountBack),
             St8(kStStageAttack), St8(kStStageDefense), St8(kStStageSpecial), s_me.active, s_foe.active,
             lb, lb ? StPicks(lb) : -1, s_brief ? 1 : 0);
    StLog(line);
    for (int t = 0; t < 2; t++) {
        uint32_t store = t ? kStFoeStore : kStPlayerStore;
        for (int i = 0; i < kStRecords; i++) {
            uint32_t b = store + (uint32_t) i * kStStride;
            snprintf(line, sizeof line, "stadium: %s[%d] %08X %08X %08X %08X | %08X | %08X %08X",
                     t ? "foe" : "me", i, St32(b), St32(b + 4), St32(b + 8), St32(b + 12),
                     St32(b + 0x20), St32(b + 0x24), St32(b + 0x28));
            StLog(line);
        }
    }
}

bool StAttach(const Host* host)
{
    // Selection already proved the cartridge and its revision (LoadN64Rom), so
    // there is nothing left to refuse on.
    s_host = host;
    StResetBattle();
    s_onLineup = false;
    s_picks = -1;
    s_lastState = 0xFFFFFFFF;
    s_unreadCount = 0;
    AdapterSpeechReset();
    return host != nullptr;
}

void StCommand(Command cmd)
{
    switch (cmd) {
        case Command::WhereAmI:  StCmdWhereAmI(); break;
        case Command::Status:    StCmdStatus(); break;
        case Command::NextAlly:  StCmdCycle(s_me, +1); break;
        case Command::PrevAlly:  StCmdCycle(s_me, -1); break;
        case Command::NextEnemy: StCmdCycle(s_foe, +1); break;
        case Command::PrevEnemy: StCmdCycle(s_foe, -1); break;
        case Command::MenuState: StCmdMenuState(); break;
        case Command::DumpState: StCmdDump(); break;
        default: break;
    }
}

bool StReady(void) { return s_host != nullptr; }

void StDetach(void) { StResetBattle(); s_onLineup = false; s_host = nullptr; }

bool StCueSnapshot(CueSnapshot* out)
{
    if (!out || !s_inBattle) return false;
    *out = CueSnapshot{};
    out->battle = true;     // no lock mechanic: the beacon stays off (locked = false)
    out->foe_beep = s_foeBeep;
    out->foe_beep_hz = s_foeBeep ? s_foeBeepHz : 0.0f;
    out->foe_beep_pan = s_foeBeep ? 0.8f : 0.0f;
    out->own_beep = s_ownBeep;
    out->own_beep_hz = s_ownBeep ? s_ownBeepHz : 0.0f;
    out->own_beep_pan = s_ownBeep ? -0.8f : 0.0f;
    s_foeBeep = s_ownBeep = false;   // one-shots: each hit sounds once
    return true;
}

} // namespace

void PokemonStadiumBriefSpeech(bool brief) { s_brief = brief; }

extern const Adapter kPokemonStadium;
const Adapter kPokemonStadium = {
    "pokestadium",
    "Pokémon Stadium",
    "n64:NPOE:2",        // cartridge ID + header revision; LoadN64Rom builds the same key
    StAttach,
    StOnFrame,
    StCommand,
    StReady,
    StDetach,
    StCueSnapshot,
    "Reads the lineup and battles: the game's battle text, both Pokémon, moves by C button, hits and faints",
    "Lineup: when the pick screen opens, your six with the button that picks each, then each pick as "
    "it lands.\n"
    "Battles: the game's own battle text as it appears (\"Charmander used Flamethrower!\", "
    "\"It's super effective!\"), with the enemy named by species. When your command menu comes up, both "
    "Pokémon on the field with their health and status; on the Fight menu, each move with the C button "
    "that picks it (C-up, C-right, C-down, C-left) and its PP; on the switch screen, who can come in. As "
    "the turn plays out: each Pokémon's health once its bar stops moving, faints, switches, status, and "
    "your Attack, Defense or Special rising or falling. A beep on every hit, its pitch the health left "
    "(the enemy on the right, you on the left).\n"
    "Brief battle speech (a per-game setting): health only when it falls below half or a quarter, moves "
    "without PP, and no reader lines for what the game's own text already says. Status gives the long "
    "form: every move with its PP, and any stat stage that has moved.\n"
    "Where Am I says both Pokémon on the field, or on the lineup your six and how many are picked. Next "
    "and Previous Ally walk your team; Next and Previous Enemy walk the enemy's — in battle only the "
    "ones that have been on the field, as a sighted player sees them.\n"
    "Not yet read: the menus, cup and Gym Leader Castle screens and the rental grid; the switch "
    "screen's buttons; confusion, freeze and substitute as state (the game's own text still says "
    "them); Speed, Accuracy and Evasion stages and the enemy's stages; the Keep battling prompt; "
    "minigames.\n"
    "Moves and lineup picks use the C buttons: on the app's pad they are C up, C left, C right and "
    "C down; on a game controller, the right stick.\n"
    "Supported version: Pokémon Stadium, USA, Rev 2 (V1.2) only.",
};

} // namespace oga
