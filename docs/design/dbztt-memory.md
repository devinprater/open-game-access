# DBZ: Tenkaichi Tag Team (PSP, ULUS10537) — memory map for the adapter

Companion to `docs/reverse-engineering/dbz-tenkaichi-tag-team.md` (the 5,200-line
chronological research log: it is the full record, with retractions, and its
older status blocks are stale). This file is the MAP THE ADAPTER USES: every
constant in `Core/dbztt_adapter.cpp`, how it was observed, and which grade of
evidence stands behind it.

## Evidence grades

- **live-this-session** — read out of the running game over PPSSPP 1.20.4's
  debugger (`ws://127.0.0.1:12345/debugger`) while writing the foundation card
  (2026-12-24), against `ULUS10537` `"Dragon Ball Z: Tenkaichi Tag Team"`.
- **live-earlier** — confirmed live in the research sessions and recorded in the
  research log; not re-observed in the foundation session (the foundation
  session could not drive past the boot/title state from the debugger harness).
- **synthetic** — exercised only by the host test
  (`Core/dbztt_adapter_test.cpp`) against RAM built from the measured layout.

## What the running game is (live-this-session)

- `game.status` over the debugger: `{"id":"ULUS10537","version":"1.00","title":"Dragon Ball Z: Tenkaichi Tag Team"}`.
- The ELF is pre-linked: `RAM = ELF vaddr`, no base offset (see the research log's
  address-mapping section). Instruction literals in the 0x08800000 range are RAM
  addresses.
- Main RAM read for the live proof: 0x08800000..0x0A000000 (24 MiB) through the
  debugger's `memory.read`, one 1 MiB chunk at a time.

## Build fingerprints (live-this-session) — what `attach()` checks

Resident EBOOT strings, read live at the exact addresses below. Both must match
or `attach()` refuses and the registry falls through silently.

| address | content | notes |
|---|---|---|
| `0x08A73AD0` | ASCII `40_stage_select_cursor_%02d` | UI element name string; read byte for byte incl. the NUL |
| `0x08C85C82` | UTF-16LE `Goku` + NUL | opening of the roster text table (`Goku`, `Kid Gohan`, `Teen Gohan`, `Ultimate Gohan`, `Chiaotzu`, `Vegeta (Scouter)`, …) |

Also read live in the same pass (useful anchors, not asserted by attach):

| address | content |
|---|---|
| `0x08A68A8C` | ASCII `disc0:/PSP_GAME/USRDIR/PACKFILE.BIN` |
| `0x08C79956` | UTF-16LE tutorial block: `Missions are given at a stage. When the mission is completed the story progresses, …` |
| `0x08C7AE6E` | UTF-16LE ordered objective list: `Find Gohan!!`, `Head for Kame House!`, `Defeat Krillin!`, `Defeat Raditz and Save Gohan!`, `Defeat the Saibamen and Survive!`, `Defeat Piccolo!`, … |
| `0x08FB0000`..`0x08FE0000` | story/dialogue script region (UTF-16LE). EMPTY at boot/title (0 lines scanned); the corpus loads with a scene. No current-line cursor is known, so the adapter never speaks from it. |

## Fighter slots (four, tag team) — `0x0973CEE0 + N * 0x1A90`

| offset | width | field | grade |
|---|---|---|---|
| `+0x14` | u32 | HP current | live-earlier (training + story battles; drops under attack) |
| `+0x18` | u32 | HP max — measured 30000 in every battle; 0 when unpopulated | live-earlier |
| `+0x20` | u32 | gauge current (0..100000) | live-earlier |
| `+0x24` | u32 | gauge max — 100000 | live-earlier |
| `+0x1C` | u32 | team / alive count | live-earlier (not used by the adapter) |
| `+0x0B0` | 3 floats | world position (repeated at `+0x160`, `+0x1A0`) | found, movement not proven; NOT used by the adapter (the field uses its own triple below) |

Measured phase signatures of the slots:

| slots read | phase | grade |
|---|---|---|
| some slot `max` in 100..1000000 and `cur <= max` (real: `…/30000`) | **Battle** | live-earlier (training and story battles); 0/0 shape re-read live-this-session at boot |
| any slot word `== 0x3F800000` (float 1.0) | **Menu** (character select / lobby) | live-earlier |
| all four slots `0/0` (and gauge `0/0`) | **Inactive** — boot, title, attract, cutscene | live-this-session at boot/title (`cur=0 max=0 gauge=0 gaugeMax=0` on all four slots) |
| anything else | **None** (unrecognised; the adapter says `Screen not recognized.`) | host test |

The active pair differs by mode: Training read slots 0/1, the story battle read
slots 2/3 while 0/1 were empty. The adapter reads all four and never assumes a
pair; slots are spoken by number (Fighter 1..4), never by name (fighter identity
is unresolved — the research log retracted its "identity solved" claim) and never
as ally/enemy (the team pair is not stable across modes).

## Battle stats block — `0x08B49000`

| offset | width | field | grade |
|---|---|---|---|
| `+0x44` (`0x08B49044`) | u32 | Max Damage — matched the result screens' printed values (7460, 13610, …) | live-earlier, confirmed twice |
| `+0x54` (`0x08B49054`) | u32 | Max Hit — matched "20 Hits", "13 Hits" | live-earlier, confirmed twice |

⚠️ **Observed live-this-session: the stats block read 2530 / 11 while all four
fighter slots read 0/0 on the title/inactive state.** So the two fields survive a
battle into non-battle screens; the adapter reads them ONLY in the Battle phase
and only appends them to Status when they are non-zero. They are never used as a
phase signal.

## Field (Dragon Walker flight) position

| address | grade |
|---|---|
| `0x08B6A08C` | **the field phase gate.** live-earlier: rest-to-rest method, cross-validated on both axes (N-S 1565,-13,1153 → 1648,-8,1144; E-W 1662,-16,1165 → 1558,-6,1160). Off-field it reads zeros, denormals, NaN or exponent garbage (e.g. `0.0, -2.2e12, -9.1e12`), which is why it is a loud phase gate |
| `0x08B69E0C` | a second copy in the same cluster (same values in the rest-to-rest cross-validation). Logged by DumpState only; NOT the gate |

At boot/title the gate read `0.00 0.00 0.00` (and the alt copy too) —
live-this-session. The gate accepts a finite triple within ±100000 with at least
one horizontal axis ≥ 1.0.

The objective position is NOT found (both RAM routes recorded as dead ends in the
research log), and the objective chevron bearing estimator (~92 %, with a discrete
180° flip) is not part of this foundation.

## What is NOT in the adapter (honest refusals)

- **Menus**: the Main Menu list was read live in the research sessions (Dragon Walker,
  Free Battle, Multiplayer, Customize, Training) but no cursor address is confirmed
  (`ctx+0x68` in code, `ctx` unresolved). The four menu commands answer
  `Menu rows are not tracked yet.`
- **Fighter identity** (which character is in which slot): unresolved.
- **Story dialogue / current-line cursor**: unresolved; the corpus is resident but
  scene-scoped and the line selector is not known.
- **Sides** (player vs enemy slot pair): not stable across modes; not spoken.
- **Cue snapshot**: none yet (no host-side audio cue data).

## Adapter constants — `Core/dbztt_adapter.cpp`

| constant | value |
|---|---|
| `FIGHTER_BASE` | `0x0973CEE0` |
| `FIGHTER_STRIDE` | `0x1A90` |
| `FIGHTER_SLOTS` | 4 |
| `OFF_HP_CUR` / `OFF_HP_MAX` | `+0x14` / `+0x18` |
| `OFF_GAUGE_CUR` / `OFF_GAUGE_MAX` | `+0x20` / `+0x24` |
| `BATTLE_STATS` + `OFF_MAX_DAMAGE` / `OFF_MAX_HIT` | `0x08B49000` + `0x44` / `0x54` |
| `FIELD_POS` / `FIELD_POS_ALT` | `0x08B6A08C` / `0x08B69E0C` |
| `FP_UI_NAME` / `FP_ROSTER` | `0x08A73AD0` / `0x08C85C82` |
| `MENU_SENTINEL` | `0x3F800000` |

## Live verification reached (foundation card, 2026-12-24)

Grade: **the adapter attached and answered WhereAmI against a LIVE RAM DUMP of the
running game in PPSSPP** (title / inactive state), and the whole host build
compiled and linked with it. The Battle, Menu and Field phases were NOT observed
live in this session: scripted presses through the debugger did not drive the game
past its title/attract state, so those three phases are covered by the host test
(synthetic RAM built from the live-earlier map) and the research log only.

Recipe used:

1. PPSSPP 1.20.4 (`--debugger=12345`) running
   `Dragon Ball Z - Tenkaichi Tag Team (USA) (En,Fr,Es).cso`.
2. Dump main RAM 0x08800000..0x0A000000 (24 MiB) through `memory.read` chunks to
   `live_title.bin`.
3. `g++ -std=c++17 -O1 -I Core -o dbztt-live-proof scripts/dbztt-live-proof.cpp Core/dbztt_adapter.cpp Core/adapters.cpp Core/announce.cpp`
4. `./dbztt-live-proof live_title.bin`

Observed output (abridged):

```
LIVE: dump 25165824 bytes (expected 25165824 for main RAM)
LIVE: registry lookup ULUS10537 -> dbztt
LIVE-LOG: dbztt: attached (ULUS10537)
LIVE: attach -> true
LIVE: ready -> true
LIVE-SAY: Not in a battle.
LIVE-SAY: Not in a battle.
LIVE-SAY: Not in a battle.
LIVE-LOG: DBZTT phase=inactive fingerprint=1
LIVE-LOG: DBZTT slot[0] cur=0 max=0 gauge=0 gaugeMax=0 populated=0
... all four slots 0/0 ...
LIVE-LOG: DBZTT stats maxDamage=2530 maxHit=11
LIVE-LOG: DBZTT field 0x08B6A08C=0.00 0.00 0.00 plausible=0 alt 0x08B69E0C=0.00 0.00 0.00
LIVE-SAY: Menu rows are not tracked yet.
```

(Three `Not in a battle.` lines: the frame-watch entry announcement, WhereAmI and
Status — each commanded answer is High and bypasses dedup, as designed.)

Also re-verified live this session: the resident fingerprint strings and text
tables (table above), the four slots reading 0/0 at boot, the field gate reading
zeros at boot, and the dialogue script region scanning empty at boot.

### Live proof in the OGA core (the shipped PPSSPP embedding)

Grade: **the game booted in OGA's own PokeCore PSP path (the PPSSPP embedding the
app uses), the registry selected `dbztt` by `ULUS10537`, the adapter attached at
frame 21 and answered WhereAmI** — no debugger, no dump.

`scripts/psp-tt-live-proof-main.cpp` is the proof main (same shape as
`psp-live-proof-main.cpp`). Its linked binary lives at
`~/oga-ppsspp-proof/tt-live-proof`; link recipe:

```
g++ -O1 -g -std=c++17 -I Core -I Sources/CPokeCore/include \
    scripts/psp-tt-live-proof-main.cpp -c -o ~/oga-ppsspp-proof/tt-live-main.o
# archive Vendor/hostobj/*.o (current build-host objects, incl. dbztt_adapter.o)
# + ~/oga-ppsspp-proof/host-obj/*.o EXCLUDING the stale g_* glue copies
#   (g_adapters.o, g_pokecore.o, g_announce.o, g_dbzar_adapter.o) and proof-main.o,
# keeping g_psp_core.o and g_alttp_adapter.o (ppsspp-lang TUs build-host does not cover)
g++ -O1 -g ~/oga-ppsspp-proof/tt-live-main.o ~/oga-ppsspp-proof/libttlive.a \
    -o ~/oga-ppsspp-proof/tt-live-proof -lz -lpthread -ldl -lm -lEGL -lGL \
    ~/ffmpeg-host/lib/libavformat.a ~/ffmpeg-host/lib/libavcodec.a \
    ~/ffmpeg-host/lib/libswresample.a ~/ffmpeg-host/lib/libswscale.a \
    ~/ffmpeg-host/lib/libavutil.a
PPSSPP_ASSETS=~/oga-ppsspp-proof/asset-subset ./tt-live-proof <TT.cso> ~/oga-ppsspp-proof/host-save 600
```

Observed (abridged):

```
LIVE: adapter id=dbztt name=Dragon Ball Z: Tenkaichi Tag Team code=ULUS10537
LIVE-LOG: dbztt: build fingerprint mismatch   (x20: the ELF is not in RAM yet while booting)
LIVE-LOG: dbztt: attached (ULUS10537)
LIVE: adapter ready at frame 21
LIVE-SAY: Not in a battle.
LIVE-LOG: DBZTT phase=inactive fingerprint=1
LIVE-LOG: DBZTT slot[0..3] cur=0 max=0 gauge=0 gaugeMax=0 populated=0
LIVE-LOG: DBZTT stats maxDamage=0 maxHit=0
LIVE-LOG: DBZTT field 0x08B6A08C=0.00 0.00 0.00 plausible=0 alt 0x08B69E0C=0.00 0.00 0.00
LIVE-PASS: live RAM attaches, readies, and answers
```

The early `build fingerprint mismatch` lines are the core retrying attach
(`poke_adapter_ready`) on each poll until the EBOOT strings are resident; refusal
until they are is the intended behaviour. Status' line was queued behind
WhereAmI's and needs frames to drain (the host test drains the queue).

⚠️ Archive-link trap found while doing this: `~/oga-ppsspp-proof/host-obj/` still
carries old `g_*.o` OGA-glue objects (g_adapters.o, g_pokecore.o, ...); an archive
that includes them can satisfy `oga::find_by_game_code` from the STALE
g_adapters.o (no kDbztt) while the current Vendor/hostobj/adapters.o sits unused —
the symptom is `adapter id=(none)` with a correct game code. Exclude the stale
copies and keep only the ppsspp-lang objects build-host does not compile
(g_psp_core.o, g_alttp_adapter.o).

## Still to verify live (next cards)

- A real battle: read all four slots against the on-screen bars and confirm the
  `max ~= 30000, cur <= max` phase gate in live gameplay (then WhereAmI/Status in
  Battle).
- The Main Menu cursor address (or an input-echo tracker with a RAM menu-live
  gate), and whether the main menu reads the float-1.0 sentinel or 0/0 in the slots.
- The field: re-confirm the `0x08B6A08C` triple while flying (movement, both axes)
  and the objective position.
- Fighter identity per slot.

## Read-only

The adapter only reads RAM and never writes it; the live proof and the host test
both run it read-only.
