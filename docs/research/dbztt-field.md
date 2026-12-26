# DBZ: Tenkaichi Tag Team (PSP, ULUS10537) — Dragon Walker field reader

Research record for the DRAGON WALKER FIELD card (2026-12-24). Companion to
`docs/design/dbztt-memory.md` (the adapter constants), `docs/research/dbztt-field.md`
is this file, and `docs/reverse-engineering/dbz-tenkaichi-tag-team.md` (the
chronological log). Everything below was measured live in PPSSPP 1.20.4 with
PPSSPPWindows64 `--debugger=12345`, a session-1 window capture helper
(`scripts/psp-shot.py` via `C:\Users\Public\tt-shotd.py`), `gpu.buffer.screenshot`
over the debugger, and full 24 MiB RAM dumps.

## What the field is, and the predicate the adapter uses

The field is a flying overworld reached by Main Menu -> Dragon Walker ->
"Continue playing?" (temporary data). The active screen layer is the static
pointer `0x08B63CD8` -> layer object; `layer+0x40` is its vtable.

| state | `layer+0x40` | position triple `0x08B6A08C` | live read |
|---|---|---|---|
| Dragon Walker flying field | `0x08AEC540` | plausible world triple (intermittent, see below) | field dump `field1.bin`: 1568, -6, 1148 |
| field pause banner (START) | `0x08AEC540` (same layer) | overwritten: (0, 0, -2.3e18) in `fp1.bin`; (0, 1592, 50944) in `fp3.bin` | live |
| field map ("See a Map") | `0x08AEC540` (same layer) | overwritten: (0, 1592, 50944) in `map1.bin` | live |
| Main Menu | `0x08A84748` | (0, 0, -2.55e38) | live |
| battle context / attract battle | its own vtable | (0, 0, 0) or exponent garbage | live |

**The predicate is the field screen layer AND the validated player entity position.**
The layer vtable is the liveness half (the screen object exists only while the
field state is resident, and it is a build-constant in the pre-linked ELF); the
player entity position (`ReadPlayerPos`: `R32(0x08AEF73C)` world manager -> `+0x78`
player entity -> vtable `0x08AEA6C0` -> floats at `+0x14/+0x18/+0x1C`) is the data
half. `WorldTriple` rejects NaN/inf, anything outside the measured Dragon Walker bounds
(|x|,|z| <= 20000, |y| <= 1000, both horizontal axes non-tiny), and the Q7 camera-basis
constant (-512, -32, -128).

The table above records the old `0x08B6A08C` triple for history: the adapter no longer
reads it for position (it is kept only as a DumpState diagnostic). While flying it goes
unreadable for stretches and on pause/map it holds garbage, while the player entity
stays valid and true in all those states; the follow-up card switched the position line
and heading to the entity (see "Field position follow-up" below).

### ⛔ The position triple at 0x08B6A08C is INTERMITTENT while flying

The earlier finding said the triple holds world coordinates only while on the
flying field, and reads exponent garbage off-field. This card measured a further
fact: **while still flying on the field screen it goes unreadable for stretches.**

Polling `0x08B6A08C` at 2.5 Hz while holding the stick left (5 s):

```
 15 ms  -335.0   -4.0   947.0      (sane, moving)
450 ms  -391.0  -12.0   953.0
883 ms  -435.0  -23.0   944.0
1316 ms 2195.0  -16.0   941.0      (x jumps: world stream/wrap)
1750 ms 2153.0  -25.0   946.0
2185 ms 2075.0  -21.0   950.0
2618 ms 2025.0   -7.0   950.0
3051 ms 1959.0  -15.0   945.0
3484 ms 1947.0  -11.0   955.0
3919 ms    0.0 1592.0 50944.0      <- transition garbage, still flying
4353 ms    0.0 1592.0 50944.0
```

The same garbage `(0, 1592, 50944)` also appears on the field pause and map
screens, and `(0, 0, 0)` was read while flying; a later valid read was
`1441, -16, -483` then `1447, -5, 263` (mv1: `1435, -16, 1341`). The chevron
was still drawn (map/pause are the only places it disappears). So:

- the triple is the best *validity* gate found (it fails loudly, never a
  plausible wrong value once the bounds are applied), but it is NOT a
  field-wide indicator on its own;
- an unreadable triple on the field screen is reported as
  "Dragon Walker. Position unreadable." -- the adapter does not claim the game
  paused (it cannot tell pause from a streamed region), and recovers silently
  when the triple reads again;
- the static address is not the whole story: the field's per-scene objects are
  reloaded per region (whole-heap differencing between two flying dumps showed
  terrain/node lists at fresh heap addresses such as `0x095F7BEC`, and the
  static triple read zero/garbage while those moved). A position source that
  is valid across regions was NOT found (scoped negative). The candidate
  `0x08B6A14C` etc. in the same band are render-node records, not the player.

### Heading

The game stores no facing; the adapter measures it from the validated player entity's
successive positions (map axes: x east, z south; north = -z). Measured flight: a 2.2 s
stick leg displaced 63-105 units; heading commits at 15 units of displacement from an
anchor and goes stale 1.5 s after the last commit. The spoken heading and the cue
snapshot's relative bearing share this one entity tracker. Live-dump proof over the
running-session dumps (`live_c1` -> `live_c2`, entity 1231.5,0,950 -> 1474.5,0,950):
speaks "Moving east." (90 deg). The old field1/mv1 triple pair (1568,-6,1148 ->
1435,-16,1341) spoke "Moving south-west." under the old tracker; the entity pair is
the current source. A direction change needs >= 60 degrees and 1.5 s since the last
spoken direction, so a sweeping turn reads as one or two lines; stopping speaks
"Stopped."

## Objective position and bearing — FOUND (field-gaps card, 2026-12-25)

Superseded: the old sweep above searched fixed triples; the marker is a moving/
scripted position in the shared UI manager, not a constant in the BSS band.

- **Marker position**: `R32(0x08A7F708) + 0xA8E0` holds four floats (x, y, z, w) and
  byte `+0xA8F0` is 1 while the marker is active (0 with no objective). The See-a-Map
  overlay path calls `FUN_08a82a2c` (in `mod1.bin` at 0x08a82a2c) to copy exactly
  those four floats: its instructions are `lui a1,0x08a8; lw a1,-0x8f8(a1)` (= R32(
  0x08A7F708), the manager) `addiu a1, a1, 0x5310; addiu a1, a1, 0x55d0` (= +0xA8E0,
  the sum of the two offsets). `FUN_08acb27c` uses the copy for the blue objective
  ring and `FUN_08a88398` on the player entity for the cyan arrow, mapping both to
  the 240-px map through the map bounds struct at `R32(R32(0x08AEF73C)+0x7C)`.
- **Player position**: static 0x08AEF73C -> world manager; `R32(wm+0x78)` -> player
  entity (vtable at `+0x08` = 0x08AEA6C0); world position floats at `+0x14/+0x18/
  +0x1C`. Live field: (930, 0, 950). After left stick x=1 for 2.2 s (dump `d8`) the
  entity read (1231.5, 0, 950) - it moves, and the old 0x08B6A08C triple did not
  follow the stick (it read 1558,-5,1190), confirming the triple is not the player.
  The entity is also the source of the HUD stats (`entity+0x90`).
- **Live objective**: mission 66 "Find Gohan!!" marker (1610, 0, 1175); from the
  player (930,0,950) that is 716 units at bearing 108.3 deg (east-southeast). After the
  2.2 s stick-right leg: 440 units at 120.7 deg (east-southeast). Pause and map dumps
  (`d5`/`d6`) kept the same marker and player positions while the old triple was
  garbage.
- The bearing is 2D (map x east, z south, north = -z), 16-point compass word; the
  adapter speaks it as "Objective 440 units east-southeast." and refuses with
  "Objective unreadable." when the marker is active but either position fails
  validation. When the marker byte is not 1 no objective line is spoken.
- Still unchanged in the field-gaps card: the 0x08B6A08C position triple remained the
  adapter's position line and failed closed on pause/map/transitions. RESOLVED by the
  follow-up card below: the position line and heading now read the validated player
  entity, the objective reader was not changed, and the old triple is diagnostic only.

## Mission title and objective text

The resident message table is at `0x08C73540` (static pointer array
`0x08A78EF8[0]`, language index `0x08A78F38`, resolver `FUN_0883ee74`). The
mission titles are contiguous ids:

| id | text |
|---|---|
| 66 | `Find Gohan!!` |
| 67 | `Head for Kame House!` |
| 68 | `Defeat Krillin!` |
| ... | ... (69, 70, 71, 72, 73, 74, 75 ...) |

Static mission-id list tables sit at `0x08A7014C` (66, 67, 68, 69, 70, 71, 72,
89, 90, 97, 98, ...) and nearby, but nothing live points at them.

**How the live mission id is resolved (proven):** a CPU breakpoint on the
resolver entry `0x0883ee74` hit when the field pause opened, at the exact
instruction with the pause draw on the stack (`0x089D01xx`, `0x089D07xx`,
`0x089C2EEC`). So the pause banner resolves id 66 live. The pause window is a
command-script layer whose template is `CMN_PAUSE_WINDOW_S` at `0x08AEDAB0`;
its row message ids `[1, 64, 2, 3]` sit in the layer vtable block at
`0x08AEDAA0` (Return to Game, See a Map, Customize, Return to Main Menu), and
the pause layer object is stack-allocated (`0x09FFE8C0`, vtable `0x08AEDAA0`).

**Scoped negative:** the field/struct that holds the live mission id was NOT
located. On the field dump, no word equals 66 in the field state; the pause's
resolved title string pointer appeared only transiently on the stack
(`0x09FFEA58` in `fp1.bin`) and was absent from a later pause dump (`fp3.bin`),
so it is not a stable source. The ordered mission list and both static id
tables are in RAM, but the index/id that selects the current one was not found.
The adapter therefore refuses: "Mission text and field HUD not tracked yet."

## Field HUD — RESOLVED (field-gaps card, 2026-12-25)

Superseded: the old scoped negative above was a blind sweep. Going through the
decompiled HUD writer functions in the runtime module (Ghidra TTMOD, `modules.bin`
at 0x08AA0000..0x08B60000 and `mod1.bin` at 0x08A81000..0x08A9FFFF) located the
numbers. The field HUD layer is created by `FUN_08ad0894` (vtable 0x08AED3E8, static
0x08AEF748 -> layer). Its HUD layer is at +0x60 (vtable 0x08AECDC0, `FUN_08ac8b8c`)
and the HUD manager at +0x104 (vtable 0x08AED7F8, `FUN_08ad4cac`). The manager holds:

- `+0xA8`: two child HUD panel pointers (1P/2P, vtable 0x08AED5D0, constructor
  `FUN_08ad3118`). A child has `+0x84` back-link to the manager, `+0xEC` slot index
  (0 = 1P) and the embedded HP gauge at `+0x68` with HP current `+0x70` and HP max
  `+0x74`.
- `+0xAC`: pointer to the two active-slot bytes. Live on the field: 1, 0 (1P active,
  2P empty).
- `+0xB0`, `+0xB4`, `+0xB8`: three gauge objects (0x1C bytes): `+0x00` target, `+0x04`
  speed, `+0x08` current/displayed (getter `FUN_08ad30e4`), `+0x0C` clamp maximum
  (getter `FUN_08ad30f4`), `+0x10` secondary display, `+0x18` animating byte. The
  manager update `FUN_08ad6098` animates them via `FUN_08ad300c`.
  - `+0xB0` = senzu count (`DW_SENZU_1P` / `DW_SENZU`), live 2 of 9.
  - `+0xB4` = ki (`DW_KIRYOKU`), live 200 of 200; `FUN_08ad5594`/`FUN_08ad6614` copy
    it to the `DW_KIRYOKU` element fill.
  - `+0xB8` = union stock (`DW_UNIONSTOCK` / `BTL_UNION_1P`), live 0 of 500000; the bar
    fill wraps every 100000 (`DAT_08aed880` = 0x186a0).

The actual values are fed by `FUN_08ad5d98` (called by `FUN_08ad0c38` when a field party
record arrives, and by `FUN_08ac8ff0`). It takes a party-member entity, calls the entity
vtable method `+0xAC`, and reads the stats struct at `entity+0x90`: HP current `+0x94`,
HP max `+0x98`, ki current (float) `+0x9C`, ki max (float) `+0xA0`. Live field Goku
entity read HP 30000/30000, ki 200.0/200.0, matching the HUD after it was copied in.
Senzu comes from `func_0x08a95c5c(vm, 0x197)` and union stock from `func_0x08a82980()`;
the gauges store those current values at `+0x08`.

The visible badges were mapped to LUI names by walking the named node trees and their
runtime screen positions (the names live at 0x085xxxxx, outside main RAM, read through
the debugger):

- green circle `2` attached to the health bar = `DW_SENZU_1P` (screen position 68,41;
  node fill 2.0 from the senzu gauge current 2).
- yellow `0` in the lower dark gauge = `BTL_UNION_1P` (12,46) with `DW_UNIONSTOCK`
  (5,44) as the empty bar; value 0.
- blue orb `2` = the `DW_SENZU` number element (79,51). `FUN_08ad5288` passes
  `FUN_08ad30e4(gauge+0xB0)` = 2 to `FUN_08ad5194` for that element, and its LUI
  document root is named `02_2` (the digit-2 sprite). Both `2`s are the senzu count.
- `DW_KIRYOKU` (342,0) is the top-right ki gauge; `DW_HP`/`DW_HP_A`/`DW_HP_B`/`DW_HP_C`
  are the health bar layers (`DW_HP_A` fill 1 from `FUN_08ad4468`; the full bar read 199
  of 200).
- `DW_TEAM` exists as a named node in the 1P child layout (`50_hontai` children:
  `DW_CHARA`, `DW_TEAM`, `DW_HP_C`, `DW_HP_B`, `DW_HP_A`, `DW_HP`) but no field HUD
  update function writes a numeric value to it and no live runtime element carried a
  separate team count. **Scoped negative:** no separate team-count number exists in
  this HUD data; the green and blue `2`s are the senzu count, the yellow `0` is union
  stock. (`DW_ANNOUNCE` and `DW_MISSION_NAME` are also named layout nodes with no
  numeric feed in this module; mission text comes from the shared UI manager list.)

Live verification (PPSSPP 1.20.4, ULUS10537, 2026-12-25; RAM dumps `d3_field`,
`d4_field`, `d5_pause`, `d6_map`, `d7_fly`, `d8_fly` and screenshots `shot12`,
`shot14`): field HUD outer 0x0979D040, manager 0x0979D144, 1P child 0x097B8FC0, HP
30000/30000, ki 200/200, senzu 2, union stock 0, active 1,0. After resuming from the
pause/map (dump `d5`/`d6`) the HUD chain still read the same values while the old
0x08B6A08C triple was garbage. Flight (dump `d8`, left stick x=1 for 2.2 s) moved the
player entity from x 930 to 1231.5 while the HP/ki/senzu values stayed valid.

## The objective chevron bearing — old estimator failed live, template estimator validated

- A real live **right-pointing** frame (`ex11` capture, chevron ">>", confirmed
  by magnified crop and eye) read **-168.8 deg** with the old PCA `sparse-perp`
  method (`psp-tt-glyph.py` / `psp-tt-glyph-validate.py`). Its 8/8 validation
  was on synthetic rotations of an UP glyph only; the right-pointing glyph's
  covariance is nearly isotropic (sxx 534 vs syy 531), so the principal axis
  is unstable exactly where the direction matters. The doc's earlier "92%,
  discrete flip" was measured on frames that all pointed up.
- New estimator: **`scripts/psp-tt-bearing.py`** stores the up-pointing glyph
  as a 61x61 binary template (centroid-centred, 156 px span) and picks the
  rotation (0..357 deg, step 3) with the smallest L1 error against the
  candidate's fill mask.
- Validation on the real glyph (crop rotations via PIL, `--validate`):
  **9/9 exact to the 3-degree grid** (+0, +30, +45, +90, +135, +180, -45, -90,
  -135). Live frames: right-pointing frame -> +90.0 (err 0.091), up-pointing
  frame -> +0.0 (err 0.000), field_a -> +90.0.
- `psp-tt-beacon.py` now uses this estimator plus a 3-sample circular median
  instead of the single-frame jump rejection.
- Still not run live as a full beacon loop (its window capture needs the
  interactive desktop, which this session could not drive); the estimator is
  validated on real frames and known rotations.

## What the adapter speaks on the field (live-verified over dumps)

`dbztt-live-proof` / `dbztt-live-seq`:

```
field1.bin : Dragon Walker.
             (old triple fixture, field-gaps card) Dragon Walker. Position X 1568, Y minus 6, Z 1148. Not moving.
             Dragon Walker. Position X 1568, Y minus 6, Z 1148. Not moving. Field HUD not readable.
             fieldgate screen=1 live=1 headingSeen=0 headingLive=0 heading=0.0
fp1/map1   : Screen not recognized.            (entry, pre-suppression: fixed -> Dragon Walker. Position unreadable.)
             Dragon Walker. Position unreadable.
field1->mv1: Moving south-west.                 (old triple tracker, superseded)
```

(Field-gaps card, 2026-12-25: with a live HUD chain the Status line now reads
`Health 30000 of 30000. Ki 200 of 200. Senzu 2. Union stock 0. Objective 716 units
east-southeast.` after the position sentence; the old fixtures without a HUD chain
speak `Field HUD not readable.`.)

(FIELD-POSITION FOLLOW-UP CARD, 2026-12-25 — current output over the live dumps, real
adapter `dbztt-live-proof` / `dbztt-live-seq`):

```
d4_field    : Dragon Walker. Position X 930, Y 0, Z 950. Not moving. Health 30000 of
              30000. Ki 200 of 200. Senzu 2. Union stock 0. Objective 716 units
              east-southeast.        (old triple in d4: 1664,-23,1180 — ignored)
d5_pause    : the same position/HUD/objective line (entity valid 930,0,950; old triple
d6_map        garbage 0,0,-2.3e18; WhereAmI takes menu precedence and says Menu.)
d7_fly->d8  : Moving east. then Position X 1232, Y 0, Z 950. ... Objective 440 units
              east-southeast.       (entity 1231.5,0,950; old triple 1550,-5,1190)
live_c1->c3 : Moving east. on c2; c2/c3 old triple garbage (0,1592,50944) while the
              entity moved 1231.5,0,950 -> 1474.5,0,950 -> 1474.5,0,1166.
LOG         : DBZTT field player=930.00 0.00 950.00 entityOk=1 legacy 0x08B6A08C=...
```

Host suite: 487 checks, 0 failed (`scripts/dbztt-adapter-test.sh`), including
synthetic refusals: valid entity without the field layer, each broken entity-chain link
(world manager pointer, player pointer, vtable, NaN, camera constant, transition
garbage, altitude bound), plausible legacy triple with no entity, garbage legacy triple
with a valid entity, pause/map reporting the true position, stale heading,
direction-change hysteresis, and the updated dump LOG line.


## Mission trigger and map navigation (2026-12-25, encounter-trigger card)

- **The map overlay is the navigator.** Field pause -> down -> cross opens "See a Map":
  a world map with a cyan player arrow (RGB 40,236,255) and a pure-blue objective ring
  (RGB 0,0,254). Stick right -> arrow +x px, stick up -> arrow -y px, ~93 px/s at full
  stick, toroidal wrap period ~1480 px on both axes. The objective also appears in the
  3D field as a glowing yellow ring (RGB ~248,200-248,40-80).
- **`0x08B6A08C` is NOT a player position.** While flying it read 0/garbage
  (`0,0,0`, `50944,-3.5e13,...`, `-21,1835`, `188,1877`) and at rest it sits near
  `1561,-6,1155`. Any heading/navigation built on it is unreliable; the map arrow is
  the measured source.
- **How missions advance** (observed live): mission 66 "Find Gohan!!" completed by
  reaching the object ring at the northeast city (mission list pack `0x01 -> 0x02`).
  Mission 67 "Head for Kame House!" required flying into the 3D glow at the turtle and
  pressing CROSS on the bottom-right X prompt (field talk dialogue lines 10969..10992),
  after which the pack went `0x02 -> 0x00 -> 0x03` (mission 68 "Defeat Krillin!"). While
  the talk box is open the stick does not move the player. Mission 68's objective
  arrival loaded the story battle (ctx state 3 with the About Battle tutorial, then 4).
  See docs/design/dbztt-memory.md for the story-battle RAM layout and sides.

## Field cue: the objective beacon (cue-snapshot card, 2026-12-25)

The mission objective marker is now a positional audio cue, fed by the same RAM chain
the spoken objective uses, through the existing host `CueSnapshot` contract (no synth
change on either platform):

- **What the host plays**: the field beacon, `kind = 2` (the destination timbre:
  780 Hz base), pulse RATE from distance on the host's field band (60..2500 world
  units; live objectives 440..716), pan from `bearing_deg`, pitch/brightness from
  ahead vs behind, a chirp for elevation, and a centred pan when the heading is stale.
- **Heading**: measured from the VALIDATED player entity (`ReadPlayerPos`: world
  manager -> +0x78 -> vtable 0x08AEA6C0 -> +0x14), not the intermittent 0x08B6A08C
  triple. 15 units of displacement commit a heading; 1.5 s without it goes stale and
  resets when the field screen is not active (so leaving the field for a battle and
  returning cannot inherit an anchor). `bearing_deg` is the objective's map-north
  bearing MINUS that heading (0 ahead, +90 right) — the host's pan is sin(bearing), so
  +90 plays on the right.
- **Elevation**: marker y minus player y, ±10-unit deadband; level in every live dump
  (both y 0).
- **Silence**: no active marker, marker/player position fails validation, a live story
  box (dialogue or narration) or tutorial popup owns the screen. The beacon keeps
  sounding on the field pause and See-a-Map overlays because the marker and player
  entity stay valid there (d5_pause/d6_map read the same objective values as d4).

Live verification (PPSSPP 1.20.4, ULUS10537, 2026-12-25):
- Running emulator session, driven with the debugger's analog stick and RAM-dumped
  (`live_c1..c3`, `scripts/dbztt-cue-live-proof`):
  - c1: player entity (1231.5, 0, 950), marker (1610, 0, 1175) -> `field=1 kind=2
    dist=440.0 bearing=120.7 headingLive=0` (no heading yet, so absolute bearing and
    the host centres the pan).
  - after 1.8 s stick right (east): player (1474.5, 0, 950) -> heading east 90 deg;
    objective absolute bearing 148.9 -> `bearing=58.9 dist=263.0 headingLive=1`.
  - after 1.6 s stick down (south): player (1474.5, 0, 1166) -> heading 180 deg;
    objective absolute bearing 93.8 -> `bearing=273.8 dist=136.0 headingLive=1`
    (the objective is now to the left when heading south: pan sin(273.8) = -0.998).
- Archived dumps: d4_field `dist=716 bearing=108.3 headingLive=0`; d7_fly -> d8_fly
  (player x 930 -> 1231.5, east) `dist=440 bearing=30.7 headingLive=1`; d3_field
  refused because the About Buildings tutorial popup was live (also live-observed in
  the running session: the popup froze the stick and the snapshot went silent until
  CROSS closed its pages).
- Rendered bytes (`scripts/dbztt-cue-render.cpp` + `dbztt-cue-analyze.py`, a mirror of
  the shipped synth): heading east with the target left rendered 781 Hz hard left
  (L/R = -1.00, R rms 0.0000); heading north, target ahead rendered 858 Hz centred at
  8.94 pulses/s; target behind-left rendered 716 Hz pan -0.53 at 3.15 pulses/s (the
  host's 0.35 behind factor against ~8.9 ahead); a stale heading with the stored
  bearing 206.6 rendered 858 Hz centred (fresh: 710 Hz, pan -0.45), confirming the
  host centres on `heading_live=false`. Peak levels -19 to -21 dBFS for the field
  beacon. What this cannot prove: the Swift/Kotlin synths byte-for-byte (no device
  here) — the shipped synths are the reference.

## Field position follow-up — position line now reads the player entity (2026-12-25)

The follow-up card switched `Core/dbztt_adapter.cpp` from the old `0x08B6A08C` triple
to the validated player entity chain that the objective and cue already used:

- **Predicate**: field screen layer vtable AND `ReadPlayerPos` (world manager
  `R32(0x08AEF73C)` -> `+0x78` player entity -> vtable `0x08AEA6C0` -> position
  `+0x14/+0x18/+0x1C` bounded by `WorldTriple`). Every link fails closed; a missing
  world manager/player pointer, wrong vtable, NaN, camera constant or out-of-bounds
  position yields `Dragon Walker. Position unreadable.` (WhereAmI/Status still append
  proven HUD numbers, and Status no longer sees a readable objective when the player
  entity is broken).
- **Heading**: the separate old-triple heading tracker was removed; the single entity
  tracker feeds both the spoken heading (`Moving east.` / `Stopped.` / stale) and the
  cue snapshot's relative bearing. Live sequence proof `d7_fly -> d8_fly` and
  `live_c1 -> live_c2` both speak `Moving east.` when the entity moves +x. When the
  heading goes stale the field line says `Direction stale. Move to refresh.` and the cue
  sets `heading_live=false`.
- **Pause / See-a-Map**: the player entity stays valid on both overlays while the old
  triple goes garbage there. Because the old triple also fails intermittently while
  flying, its garbage was never a pause signal. The adapter now reports the true player
  position on pause/map (live `d5_pause`/`d6_map`: 930,0,950 with HUD and objective
  intact) instead of a false `Position unreadable.` refusal; the overlays are not
  separately identified in RAM, so the reader reports the frozen position and the
  heading ages out to stale. This is documented as a limit, not hidden.
- **Diagnostic**: the old triples are still read in `CmdDump` only:
  `DBZTT field player=930.00 0.00 950.00 entityOk=1 legacy 0x08B6A08C=1664.00 -23.00
  1180.00 alt 0x08B69E0C=1664.00 -16.00 1170.00`.
- **Live proof over the archived dumps** (real adapter, all 24 MiB dumps from the
  field-gaps/cue sessions): `d4_field`, `d5_pause`, `d6_map` -> `Dragon Walker.
  Position X 930, Y 0, Z 950. Not moving. Health 30000 of 30000. Ki 200 of 200. Senzu
  2. Union stock 0. Objective 716 units east-southeast.`; `d8_fly` -> `Position X 1232,
  Y 0, Z 950. ... Objective 440 units east-southeast.`; `live_c1` -> `live_c2` ->
  `live_c3` -> `Moving east.` then silence inside the turn guard, while c2/c3's old
  triple read `(0, 1592, 50944)`.
- **Gates**: `scripts/dbztt-adapter-test.sh` 487 checks, 0 failed;
  `scripts/test-strength-check.py` PASS (dbztt floor 485);
  `scripts/audit-adapter-speech.py --check` 16 files, 0 violations;
  `dbztt-cue-live-proof` over d4/d5/d6/d7/d8/live_c1..c3 unchanged (c1 440/120.7 ->
  c2 263/58.9 -> c3 136/273.8).
- **Remaining limits**: pause/map overlays are not separately detectable in RAM (true
  position spoken, heading goes stale); HUD/objective readers unchanged; the objective
  bearing is only spoken on WhereAmI/Status; no story/tutorial regression observed.

