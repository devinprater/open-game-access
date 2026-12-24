/*
 * adapters.cpp — the adapter registry.
 *
 * Adapters come in two kinds:
 *
 *   * SCRIPT — Pokémon Black/White. All its logic is Ola's main.lua, bundled as
 *     an asset; the core needs nothing from it beyond the Lua memory/input/speech
 *     surface it already provides. It is not registered here because it needs no
 *     native code at all.
 *   * NATIVE — the six registered below. Fire Emblem set the pattern: its
 *     tactical state is a pointer graph (gMapStateManager -> cursor, gUnitList
 *     array of records) that is far cheaper to read in C++ than to walk from Lua
 *     every frame.
 *
 * ⛔ The registry is keyed on the ROM header's game code (0x0C..0x0F) so an
 * adapter is selected at ROM-load time and the Pokémon path is untouched.
 */
#include "adapter.h"
#include <string.h>
#include <stdio.h>

namespace oga {

// Implemented in fe_access.cpp — the Fire Emblem adapter's command surface.
// Declared here rather than in the header so adapter.h stays game-agnostic.
extern const Adapter kFireEmblemShadowDragon;
// Implemented in gba_adapter.cpp — the Game Boy / GBC / GBA adapter. A SCRIPT adapter in
// kind (the readers are existing Lua), but it also answers the host's own commands natively
// so the UI can report position without a Lua round-trip. It also accepts GB/GBC titles,
// which the reader identifies by their 27-byte header title rather than a 4-char game code.
extern const Adapter kGameBoyAdvance;
// Implemented in dbz_adapter.cpp — Dragon Ball Z: Attack of the Saiyans (BRPE). A
// NATIVE adapter: the party is a NUL-terminated pointer array into a 0x24C-stride
// character record array, and each member's HP/Ki sit at fixed offsets in the record.
// Every address was confirmed against the game's own Status screens, not inferred.
extern const Adapter kDragonBallZSaiyans;
// Implemented in dissidia_adapter.cpp — Dissidia Final Fantasy (PSP, ULUS10437).
// The largest adapter: title/setup and main menus (RAM cursors, frame-polled),
// YES/NO dialogs, battle + EX Burst prompts, the story board, the PPSSPP OSK
// name entry and story-dialogue speakers. Status and open RE are in TODO.md and
// docs/reverse-engineering/dissidia-final-fantasy.md.
extern const Adapter kDissidiaFinalFantasy;
// Implemented in dissidia012_adapter.cpp — Dissidia 012 (PSP, ULUS10566). Skeleton.
extern const Adapter kDissidia012;

// Implemented in dq9_adapter.cpp — Dragon Quest IX: Sentinels of the Starry
// Skies (US, YDQE). A NATIVE front over the mod's own documented addresses
// (third-party/DQ9-Access): WhereAmI, party cycling, the nearby scan,
// DumpState, and menu speech — queried and automatic — including the title
// menus, character creation and the name-entry keyboard. Dialogue, shops
// and travel stay mod (Lua) territory.
extern const Adapter kDragonQuestIX;

// Implemented in mku_adapter.cpp — Mortal Kombat: Unchained (PSP,
// ULUS10102). Main menu, Kombat submenu, character select, fight state,
// pause menu and Konquest dialogue are mapped, spoken and live-verified;
// Konquest free-roam is the active frontier. Status and method:
// docs/reverse-engineering/mortal-kombat-unchained.md.
extern const Adapter kMortalKombatUnchained;

// Implemented in khbbs_adapter.cpp — Kingdom Hearts: Birth by Sleep (PSP,
// ULUS10505). Title and difficulty menus, field state (character, health,
// selected command, gauge), world + room names and player position, camp
// menu and command inventory, the Meld Commands screen, lock-on foe
// readout and the beacon data feed are mapped, spoken and live-verified;
// movement-derived facing is wired for the directions work. Status and
// method: docs/reverse-engineering/kingdom-hearts-birth-by-sleep.md.
extern const Adapter kKingdomHeartsBirthBySleep;

// ⛔ IMPLEMENTED? NO — AND THE REGISTRY SAYS SO. kNintendoEntertainmentSystem
// exists so the NES has a home in the code BEFORE its backend does, which is the
// order this repo has settled on (the system registry lists a console before its
// core; the adapter registry can do the same). Its `attach` returns false, so the
// core refuses cleanly and nothing speaks a guess.
//
// What must NOT happen is this becoming a silently dead entry that looks
// integrated. When Core/nes_core.cpp lands, this adapter gets its real reads and
// the registry row moves PLANNED -> READY in the same commit.
// Implemented in dbzar_adapter.cpp -- Dragon Ball Z: Shin Budokai - Another Road (PSP,
// ULUS10234). Its STORY MODE is a FIELD MODE: the player flies a wide map and must keep
// the cities on it alive, so the reader speaks city health (the game's own +0x20/+0x24
// figure), worst city first, and the nearest city in distance bands. Its addresses were
// read from LIVE memory, not from the file: EBOOT.dec is relocatable, so the static
// lui/addiu immediates in the decompile are not the runtime bases.
extern const Adapter kDragonBallZAnotherRoad;

// Implemented in dbztt_adapter.cpp — Dragon Ball Z: Tenkaichi Tag Team (PSP,
// ULUS10537). Foundation reader: build fingerprint, screen phase detection, the
// four tag-team fighter slots' health and gauges, battle stats and the field
// position. Status and the measured map: docs/design/dbztt-memory.md.
extern const Adapter kDbztt;

// Implemented in alttp_adapter.cpp — The Legend of Zelda: A Link to the Past
// (SNES, USA 1.0). Keyed on "crc:777aac2f" because a 1991 cartridge has no
// usable four-letter game code; the SNES core writes that id from the ROM
// image it actually runs. Status: docs/plans/alttp-reader.md.
extern const Adapter kZeldaLinkToThePast;

// Implemented in ct_adapter.cpp — Chrono Trigger (SNES, USA). Keyed on "crc:2d206bf7",
// the same content identity the ALttP row uses. Reads places, exits (from the ROM's own
// exit table, through the SNES core's ROM window), the naming screen and the party.
// Design: docs/design/chrono-trigger-adapter.md.
extern const Adapter kChronoTrigger;

extern const Adapter kNintendoEntertainmentSystem;

// ⛔ SAME RULE AS THE NES ROW, AND FOR TWO REASONS RATHER THAN ONE.
// kNintendo64 exists so the console has a home before its backend does. Two
// independent blockers keep its `attach` refusing, and both are recorded in
// Core/n64_adapter.cpp:
//   1. no N64 core (systems.cpp reports it OGA_BACKEND_PLANNED), and
//   2. the accessible StarFox 64 work is a DECOMPILATION PORT (blind-starship, a fork
//      of HarbourMasters/Starship), not an emulator mod -- so there is no ROM image to
//      read even with a core. See docs/research/accessibility-mods-survey.md.
// A StarFox reader for this app would be a NEW N64 Lua reader, gated on blocker 1.
extern const Adapter kNintendo64;
// Pokémon Stadium (USA, Rev 2), the first N64 game reader. Defined in n64_adapter.cpp
// beside the console row (that file is already in every build list). Keyed on
// "n64:NPOE:2" -- cartridge ID plus header revision -- which LoadN64Rom builds, so
// Rev 1.0/1.1 fall through to the console row instead of reading Rev 2 addresses.
extern const Adapter kPokemonStadium;
extern const Adapter kSegaGenesis;
// The PlayStation console row (Core/ps1_adapter.cpp): refuses, and never
// matches a disc. A game reader registers its disc serial as its own row.
extern const Adapter kSonyPlayStation;
// Mortal Kombat Trilogy (Core/mkt_adapter.cpp), the first PlayStation game reader: it
// registers the disc serial SLUS00330, so LoadPs1Rom picks it before the console row.
extern const Adapter kMortalKombatTrilogy;
// Chrono Cross (Core/cc_adapter.cpp), Disc 1 (SLUS01041) & Disc 2 (SLUS01080) USA.
extern const Adapter kChronoCross;
// The PlayStation 2 console row (Core/ps2_adapter.cpp): refuses, and never
// matches a disc. A game reader registers its disc serial as its own row.
extern const Adapter kSonyPlayStation2;

static const Adapter* const kAdapters[] = {
    &kFireEmblemShadowDragon,
    &kGameBoyAdvance,
    &kDragonBallZSaiyans,
    &kDissidiaFinalFantasy,
    &kDissidia012,
    &kDragonBallZAnotherRoad,
    &kDragonQuestIX,
    &kMortalKombatUnchained,
    &kKingdomHeartsBirthBySleep,
    &kZeldaLinkToThePast,
    &kChronoTrigger,
    &kNintendoEntertainmentSystem,
    &kNintendo64,
    &kPokemonStadium,
    &kSegaGenesis,
    &kSonyPlayStation,
    &kMortalKombatTrilogy,
    &kChronoCross,
    &kSonyPlayStation2,
    &kDbztt,
};

const Adapter* const* all_adapters(int* count)
{
    if (count) *count = (int) (sizeof(kAdapters) / sizeof(kAdapters[0]));
    return kAdapters;
}

/// `once` suppression (BT2 Speaker.say(once=True)): consecutive identical
/// AUTOMATIC lines never speak twice. Player-requested (High) lines are only
/// noted here, never suppressed: the adapters' Say() lets High through, per
/// announcement-queue.md ("High items bypass dedup: the player asked"), so
/// Where am I right after an identical automatic line still answers.
/// Tests reset this alongside their NSPOKEN counters via AdapterSpeechReset.
static char g_lastSpoken[256] = {0};
static bool g_haveLast = false;

bool AdapterNoteSpoken(const char* s)
{
    if (!s || !*s) return true;
    if (g_haveLast && strcmp(g_lastSpoken, s) == 0) return false;
    strncpy(g_lastSpoken, s, sizeof(g_lastSpoken) - 1);
    g_lastSpoken[sizeof(g_lastSpoken) - 1] = 0;
    g_haveLast = true;
    return true;
}

void AdapterSpeechReset(void)
{
    g_lastSpoken[0] = 0;
    g_haveLast = false;
}

const Adapter* find_by_game_code(const char* code)
{
    if (!code || !*code) return nullptr;
    int n = 0;
    const Adapter* const* list = all_adapters(&n);
    for (int i = 0; i < n; i++) {
        const Adapter* a = list[i];
        if (!a || !a->game_code || !*a->game_code) continue;
        // FULL-string compare, not a 4-char prefix: NDS codes are exactly 4
        // chars so this is identical for them, but PSP IDs share prefixes
        // (every USA game starts ULUS) and a prefix match would hand every
        // PSP game to whichever PSP adapter sorts first.
        if (strcmp(code, a->game_code) == 0) return a;
    }
    // Chrono Cross USA Disc 2 (SLUS-01080) shares Disc 1's engine and RAM layout.
    if (strcmp(code, "SLUS01080") == 0) return &kChronoCross;
    return nullptr;
}

} // namespace oga
