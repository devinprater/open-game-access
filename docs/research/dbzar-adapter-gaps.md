# DBZ Another Road — what is left before a blind player can finish the game

This is the working gap map for the Another Road adapter (`Core/dbzar_adapter.cpp`,
`ULUS10234`). It exists to be checked and amended, not trusted: read the current code and the
live docs it links.

## What already works (measured)

- Field-mode reader: 5 cities (id, x/z, health, max health, radius), 37 entity slots with
  team and position, `AR_MODE` (`0x089B51D4`), `AR_CHAPTER` (`0x089B51D5`), the
  `FIELD_LIVE` pointer gate, the city health-band latch (80 / 50 / 30 %, the game's own
  bands from `FUN_0001a90c`), and the target ring (enemies, then cities, then allies).
- Field radar: `CueSnapshotFill` with bearing from a measured heading, distance, target kind;
  the host synth and audio proof are written up in `dbzar-field-cue.md`.
- Host suite `scripts/dbzar-adapter-test.sh` passes (64 checks).
- Live reverse-engineering scripts in `scripts/psp-ar-*.mjs` cover: the main-menu / submenu
  screen anchor and `menuId`, character-select cursor (`PLAYER\0\0COM\0` + 0x10), the story
  text containers (`#MSG` parse, `psp-ar-story-reader.mjs`), chapter select as a graph, and
  the PPSSPP debugger API map (`dbzar-vm-hook.md`).

## What a blind player still cannot do

### 1. Cutscenes / story dialogue
The game's story text is readable from RAM containers (`dbzar-story-status.md`), but the
adapter does not speak it, and the automatic "which line is showing now" is unsolved. Open
lead: a READ data breakpoint on the live container's text-pointer array (`container + 0x18`),
then the script-VM state (script pointer + PC). Until then a blind player cannot follow the
story between field sections.

### 2. Menus (every one, not just the main menu)
The adapter speaks nothing on any menu. Known live anchors exist in `scripts/psp-ar-reader.mjs`
(screen `menuId`, main-menu cursor at heap `0x08C36F98`, character-select cursor) but are not
ported into the C++ adapter, and these screens are unmapped or unverified:
- Chapter select — a graph of chapter/mission nodes (map, not a list); entering one sets
  `AR_CHAPTER`. Needs spoken node names, which nodes are available/cleared, and the selected
  node.
- Pre-mission Customise / Booster screen (character, form, up to 9 boosters on two pages,
  partners), Booster Shop, Booster pick after a battle.
- Character select (reader script verified live) and partner select.
- Results / ranking / rewards / "Got a new Booster!" screens.
- Pause menu (field and battle), Save/Load, Options (item vocabulary in `dbzar-submenus.md`).
- Text source: the resident UI string pool (876 strings, `dbzar-ui-strings.txt`) is available
  to read from RAM; strings must come from the game, never be invented.

### 3. Field mode — the rest of the HUD
Not read/said yet:
- Senzu Beans remaining — the player's lives, and the rule that beating an enemy takes one.
- Player and ally health (carries over between fights; refills over a city).
- The Clear Condition and Mission text (timed and percentage missions change the rules) and
  any on-screen countdown timer.
- WHICH enemy is attacking WHICH city (the city module knows the pair only transiently; the
  adapter says it does not track it).
- Dragon Balls / other mission objects on the field for the mission types that use them.
- Enemy Senzu counts / whose side an entity belongs to beyond team 0/1 vs 2/3 is partially
  derived; confirm against live play.

### 4. Battle (1v1 Shin Budokai fight)
Nothing in the adapter. Known from the decompile/training work (dbz-another-road.md §8):
HUD renderer `FUN_000dbd68`, HP short at `[fighter_ptr+0x14]+0x10`, timer/hits/damage globals
are in a per-state overlay so EBOOT addresses do not hold in battle. Needed for play:
- Opponent name and both fighters' health (spoken on change / on request, never every frame).
- Player ki, blast stock, transformation state; timer when a timed fight.
- Win/loss and the hand-off back to the field (senzu loss, booster pick).
- Battle pause menu items.

### 5. App integration, docs, release
The iOS app lists only WhereAmI / Status / DumpState for `dbzar`; the target ring and city
list ride the generic Next/Prev keys. New readers need commands wired in `AdapterCommand.swift`
and Android `GameSettings.kt` / session code, the game settings entry verified, and the
release built and published (skills `oga-release`, `mac-ios-build-host`).

## Ground rules that keep biting on this title

- `EBOOT.dec` is relocatable: read LIVE instructions (`scripts/dbzar-live-addresses.mjs`),
  never static immediates.
- `AR_MODE` alone is not a liveness gate: `FIELD_LIVE` (the pointer) is the second gate.
- Verify every screen settled (two identical screenshots) before diffing.
- Vision models misread this game's logo/screens; trust only transcribed text, and magnify
  crops before believing a negative.
- PPSSPP debugger allows one client per connection; restart or reuse a connection.
- The host suite uses synthetic RAM and stub hosts; a passing host test is not a live proof.
  Grade claims: loads / reads real state / speaks — separately.
