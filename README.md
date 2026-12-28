# Open Game Access

Accessibility infrastructure for mainstream games, built on **semantic game-state
inspection** rather than pixels.

The goal is to expose otherwise inaccessible games through screen-reader speech,
structured review interfaces, spatial audio, navigation assistance, and safe input
automation — by asking the game what it already knows.

> **Model the game, not the screen.**
> When real game state is available, read it. OCR and pixel position are fallbacks,
> never the primary abstraction.

## What this is now

This began as `pokemon-access-mobile` — an accessible Pokémon Black/White player
for Android and iOS. It has been refactored **incrementally, not rewritten**, into a
general framework with game-specific adapters. The working Pokémon code is
untouched and still runs.

Current work and open items live in [`TODO.md`](TODO.md); dated status snapshots
from earlier milestones are in [`docs/history/`](docs/history/).

### Platform

| Piece | State |
|---|---|
| DS emulation (melonDS + Lua 5.4) | working; iOS, Android (shared Core), host harness |
| GB / GBC / GBA emulation (mGBA) | working; iOS, Android (shared Core) |
| NES / SNES emulation (MesenCE) | working; iOS, Android (shared Core) |
| Sega Genesis emulation (Genesis Plus GX) | working; iOS, Android (shared Core) |
| N64 emulation (Mupen64Plus-Next, software path) | working; iOS, Android (shared Core), host-proved in CI |
| PlayStation 1 emulation (PCSX ReARMed, interpreter + software GPU) | working; iOS, Android (shared Core), host-proved in CI |
| PlayStation 2 wrapper (`Core/ps2_core.cpp`, runtime libretro core) | Android runtime loader, host-tested |
| PSP emulation (PPSSPP, IR interpreter + software GPU) | working; iOS (shared Core, CI boots Dissidia), Android (`PspSessionJNI`) |
| Adapter seam (`Core/adapter.h`) | native game adapters, keyed on ROM game code, CRC, or disc serial |
| Announcement queue (`Core/announce.*`) | one line in flight, priorities, dedup; wired on iOS, Android, and in all adapters |
| In-game debug channel (`Core/debug_channel.h`) | `cmd.txt` + Reading log typed commands; wired on shared Core — [design](docs/design/debug-channel.md) |
| Speech engine, VoiceOver / TalkBack routing, input & controller bridging | working on iOS and Android (Compose launcher) |

### Games

| Game | Kind | State |
|---|---|---|
| Pokémon Black/White (DS) | Lua (Ola's `main.lua`) | working |
| Pokémon Red/Blue/Yellow, Gold/Silver/Crystal, Emerald, FireRed/LeafGreen | Lua (`gba-lua` readers) | working |
| Dragon Warrior & The Legend of Zelda (NES) | Lua (MesenCE reader sets) | bundled and staged on iOS and Android |
| Fire Emblem: Shadow Dragon (DS) | native | map reader (cursor, terrain, units, allies/enemies) and title/menu/difficulty — [notes](docs/fire-emblem-shadow-dragon-memory.md) |
| Dissidia Final Fantasy (PSP, ULUS10437) | native | menus, dialogs, battle + EX Burst prompts, board, name entry, story speakers — host-tested; [notes](docs/reverse-engineering/dissidia-final-fantasy.md) |
| Dissidia 012 Final Fantasy (PSP, ULUS10566) | native | menus, setup/OSK, Data Config, Options and tutorials, story scenarios (Main Scenario 012 end to end; 013 through Chapter 3), Reports, gateway boards, field Guide with on-foot routes and beacon, battle HUD/cues/gauges/Paradigm/forms, VS and Opponent Info, results, Customization, Shop, PP Catalog, Quick Battle (1-on-1 and Party) — live-verified in PPSSPP, heard on an Android emulator; host-tested; [what is open](docs/research/dissidia012-adapter-gaps.md) |
| Dragon Ball Z: Shin Budokai — Another Road (PSP, ULUS10234) | native | field radar + audio cue, menus, character select, pause, team/booster screens, story cutscene dialogue, 1v1 battle, results — host-tested; [notes](docs/reverse-engineering/dbz-another-road.md) |
| Dragon Ball Z: Tenkaichi Tag Team (PSP, ULUS10537) | native | menus, character select, MAP SELECT, pause, four-fighter battle + health/ki cues + named fighters + results, Dragon Walker field position/heading, story cutscene lines with speakers, tutorial pages, live mission objectives — live-verified in PPSSPP and host-tested; [notes](docs/reverse-engineering/dbz-tenkaichi-tag-team.md), [gaps](docs/research/dbztt-adapter-gaps.md) |
| The Legend of Zelda: A Link to the Past (SNES) | native | dialogue, menus, file select, status, light/dark overworld + dungeon Guide routes, objectives, overworld auto-walk (per-game setting) — host-tested; [plan](docs/plans/alttp-reader.md), [auto-walk](docs/design/auto-walk.md) |
| Dragon Ball Z: Attack of the Saiyans (DS) | native | party HP/Ki — [notes](docs/reverse-engineering/dbz-attack-of-the-saiyans.md) |
| Dragon Quest IX (DS, YDQE) | native | menu speech (title, character creation, name entry), where-am-I, party cycling, nearby scan, dump — [notes](docs/reverse-engineering/dragon-quest-ix.md) |
| Mortal Kombat: Unchained (PSP, ULUS10102) | native | menus, character select, fight state + health/proximity cues + panned fight voices, pause, Konquest dialogue/objectives/bouts/free-roam guide — host-tested; [notes](docs/reverse-engineering/mortal-kombat-unchained.md) |
| Mortal Kombat Trilogy (PS1, SLUS00330) | native | menus, character select, ladder/continue, fight state + health/closeness cues + panned fight voices, pause — host-tested; [notes](docs/reverse-engineering/mortal-kombat-trilogy.md) |
| Kingdom Hearts: Birth by Sleep (PSP, ULUS10505) | native | title/difficulty, Trinity Archives, field state, camp menu + command inventory + meld, lock-on/enemy roster, world map, Mirage Arena, Command Board, save/load, landmark guide — host-tested; [notes](docs/reverse-engineering/kingdom-hearts-birth-by-sleep.md) |
| Pokémon Stadium (N64, USA Rev 2) | native | lineup picks; battles: the game's own battle text, both Pokémon on the field, moves by C button with PP, switch list, hits, status, faints, stat stages; brief-speech setting — host-tested and driven live through three turns; [spec](docs/design/pokemon-stadium-adapter.md) |
| Chrono Trigger (SNES, USA) | native | dialogue, choices, place names, room exits & world-map walking routes (with footsteps/wall bumps), chests, shops, Formation/Settings/Item/Equip/Tech menus, battles, naming screen, party HP/MP/level/gold — host-tested; [design](docs/design/chrono-trigger-adapter.md) |
| Chrono Cross (PS1, Disc 1 & 2, USA) | native | name entry, field dialogue/choices, room announcements & nearby actor scanner, El Nido world map, Element Shop & Blacksmith, Deep Camp (allocation, memory card saves, status/elements/equip), battle HUD/turn countdown/named attackers/hit cues & victory gains — host-tested; [design](docs/design/chrono-cross-adapter.md) |

Every native reader reads the game's own structures, verified against a running
emulator; what is verified, what is not, and the method for each is in the linked
notes.

## ⛔ No ROMs, ever

**This repository contains no game data.** No ROMs, no BIOS or firmware dumps, no
save files, no patches derived from them. You supply your own legally obtained game
files.

`scripts/git-hooks/pre-commit` enforces this: it **refuses the commit** if anything
matching a ROM, save, BIOS, firmware or emulator object file is staged (enable it
with `git config core.hooksPath scripts/git-hooks`), and CI runs
`scripts/check-no-roms.sh` before uploading builds. `.gitignore` is a further line
of defence, not the first.

## Downloads

Builds are published on the [Releases](../../releases) page.

| Platform | Artifact | Status |
|---|---|---|
| **iOS** | `open-game-access-ios-simulator.zip` — iOS Simulator `.app` | built in CI |
| **iOS** | device `.ipa` (arm64, sideload) | built on a machine with an Apple Developer certificate; see below |
| **Android** | `app-*.apk` (arm64-v8a / armeabi-v7a / x86_64) | built in CI |

**iOS device builds are not published as a ready-to-install `.ipa`.** Signing an
`.ipa` for a physical device requires an Apple Developer certificate and
provisioning profile belonging to *your* account, so a generic download would not
install on your phone anyway. Instead the workflow documents the exact steps
(`docs/building.md`) and CI produces the unsigned app for inspection. The simulator
build needs no signing at all and is the artifact CI ships.

## Building

See [`docs/building.md`](docs/building.md). Short version:

```bash
# iOS (Linux/WSL or macOS): fetches and builds the core, then the app
./scripts/bootstrap-deps.sh          # fetch melonDS-lua + Lua 5.4 + Apple SDK notes
./wsl.sh build-core                  # device core archive
./wsl.sh build-sim-app               # iOS Simulator .app

# Android
cd app && ./gradlew :app:assembleGitHubProdDebug
```

The emulator core is **fetched, not vendored** — see below.

## Third-party components and attribution

This project is a front-end and an accessibility layer. Nearly all of the emulation
is other people's work, and their licences apply.

### melonDS — Nintendo DS emulation core
- Upstream: <https://github.com/melonDS-emu/melonDS> — **GPL-3.0-or-later**
- Lua-scripting fork used here: <https://github.com/NPO-197/melonDS-lua> (based on
  the upstream Lua support proposed in [PR #1671](https://github.com/melonDS-emu/melonDS/pull/1671))
- Android frontend (the basis of the Android port):
  <https://github.com/rafaelvcaetano/melonDS-android> — GPL-3.0
- melonDS is Copyright the melonDS team. It is licensed under the GPL and is
  redistributed/derived here under the same terms.

### Lua 5.4
- <https://www.lua.org/> — **MIT licence**
- Copyright © 1994–2024 Lua.org, PUC-Rio.

### teakra (DSi DSP emulator)
- <https://github.com/nds-emulator-SDK/teakra> — **MIT licence / CC0**
- A hard dependency of melonDS's DSi DSP support.

### mGBA — Game Boy / GBC / GBA emulation core
- <https://mgba.io/> / <https://github.com/mgba-emu/mgba> — **MPL-2.0**
- Runs the Game Boy family of scripts on iOS and Android.

### PPSSPP — PlayStation Portable emulation core
- <https://www.ppsspp.org/> / <https://github.com/hrydgard/ppsspp> — **GPL-2.0-or-later**
- Copyright Henrik Rydgård and the PPSSPP contributors.
- Fetched at a pinned revision by `scripts/bootstrap-deps.sh` (not vendored); an
  audited subset (IR interpreter + software GPU) is compiled into the iOS core, and
  its runtime asset files (`compat.ini`, `langregion.ini`, the PPGe atlas, VFPU
  tables) are bundled with the app.
- Since 2026-10-23 the same subset is also compiled into the **Android** app
  (superseding a 2026-10-03 decision to keep PSP iOS-only; see TODO.md). The
  consequence, stated plainly: like the iOS build, the distributed Android app
  is a GPL combined work, and its source offer covers PPSSPP too — the exact
  pinned revision above, fetched and built by this repository's public scripts
  (`scripts/bootstrap-deps.sh`, `scripts/core-sources.sh`,
  `scripts/android-apply-overlay.sh`). Linking a GPL core is not reversible
  for a distributed build; that was the reason for the original deferral, and
  the decision to proceed was made with it on the table.
- Not shipped: PPSSPP's `flash0` firmware files are Sony IP; PPSSPP installs
  them from the game disc's own updater partition on first boot. Game images
  are never distributed with the app.

### DQ9-Access
- <https://github.com/RetroSanity/Dragon-quest-9-access> — the Dragon Quest IX accessibility
  mod whose documented addresses the DQ9 adapter is built on (git submodule at
  `third-party/DQ9-Access`). Renamed from `RetroSanity/DQ9-Access` (old URL 404s); the
  submodule is pinned to release v0.61 (2026-12-14). Credited to its authors.

### Apple SDK / Swift
- The iOS build uses Apple's Darwin SDK, obtained via your own Apple Developer
  account. See `docs/building.md` and the `xtool` notes below.

### xtool — cross-platform Xcode replacement
- <https://github.com/xtool-org/xtool> — **MIT licence**
- Builds and signs the iOS app from Linux/Windows without Xcode.

### Accessibility Lua scripts

⛔ **These are the user's own work and are the reason the project exists. They are
NOT third-party code — credit and licence are the author's.** Attribution here is
by request and is not a claim of ownership by this project:

- **Nintendo DS reader** — `main.lua`, the "Pokémon Access" loader. Bundled at
  `Sources/OpenGameAccess/Resources/main.lua` (byte-identical to the original,
  sha256 `abb73784…649c`). Its header credits Ola and the Pokémon Access project.
  The desktop predecessor and the sibling Game Boy/GBA branch:
  <https://github.com/nuive/pokemon-access>
- **Game Boy / GBC / GBA readers** — the `lua/gb/` script set (Pokémon Crystal,
  FireRed/LeafGreen, Ruby/Sapphire/Emerald, Gold/Silver/Crystal, and the shared
  `gb.lua` / `gba.lua` / `a-star.lua` / `serpent.lua` helpers). Same project as
  above; credited to Ola and contributors.
- **BizHawk compatibility shim** — `bizhawk_compat.lua`, written for this project
  to map the BizHawk Lua surface onto melonDS-lua. MIT, by this project.

If you are one of these authors and want a different credit, licence or removal,
please open an issue.

### Reverse-engineering references

Documentation, not code, but this project would not exist without it:

- **fe11-us** — Fire Emblem: Shadow Dragon decompilation by Eebit and contributors:
  <https://github.com/Eebit/fe11-us>. Its `symbols.txt` and class headers are the
  source of every address in `docs/fire-emblem-shadow-dragon-memory.md`.
- **Fire Emblem Universe** FE11 documentation thread:
  <https://feuniverse.us/t/fire-emblem-shadow-dragon-fe11-documentation/27666>
- **StanHash/GBA-Fire-Embem-for-Screen-Readers** — prior art for a tactics-game
  screen reader: <https://github.com/StanHash/GBA-Fire-Embem-for-Screen-Readers>

### Accessibility design references

Studied for approach; no code copied:

- [president-lion/bdc_access](https://github.com/president-lion/bdc_access) — semantic
  categories over a point-and-click game
- [Vicorin/Blindest-Dungeon](https://github.com/Vicorin/Blindest-Dungeon) — live
  memory reading, event log
- [Makenann/FtlAccess](https://github.com/Makenann/FtlAccess) — structured review
  layer for a real-time game
- [HappyStarfish/VcmiAccess](https://github.com/HappyStarfish/VcmiAccess) — review
  cursor independent of movement
- [stephenso1120-cmyk/SRWY-Accessibility](https://github.com/stephenso1120-cmyk/SRWY-Accessibility)
  — tactical-map accessibility in a strategy RPG
- [zersiax/cultaccess](https://github.com/zersiax/cultaccess) — semantic filters,
  earcons, autowalk
- [Yakku5226/SO2RAccess](https://github.com/Yakku5226/SO2RAccess) — navigation modes
  for a free-roaming JRPG

## Licence

The code in this repository is licensed under the **GNU General Public License
v3.0 or later**, because it links against melonDS, which is GPL-3.0. See
[`LICENSE`](LICENSE). Where a bundled component carries a different licence
(Lua 5.4 — MIT; teakra — MIT/CC0; mGBA — MPL-2.0; PPSSPP — GPL-2.0-or-later,
compatible with GPL-3.0), that component's licence governs
it; those are listed above.

The accessibility Lua scripts have their own authorship — see the attribution
section.

## Design rules

**Speech is for meaning; audio is for geometry and time.** Names, HP, terrain, menu
text and objectives are speech. Bearing, distance, danger and arrival are eventually
earcons — not a voice reading numbers continuously.

**Review must not equal action.** The player can inspect the world without
committing to a move.

**Use the game's real actions.** Send normal inputs and drive the real cursor; do
not teleport units or mutate gameplay state. The accessibility layer exposes the
game; it does not replace its rules.

**Read-only until there is a clear reason not to be.** No RAM writes anywhere so far.

**Fail safe.** Every read is bounds-checked and every pointer range-validated. If
expected state is missing, the feature stands down and says so — it does not crash
the emulator and it does not read garbage at the player.
