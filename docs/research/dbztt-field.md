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

**The predicate is the field screen layer AND a plausible position triple.**
The layer vtable is the liveness half (the screen object exists only while the
field state is resident, and it is a build-constant in the pre-linked ELF); the
position validity is the data half. Pausing the field does NOT change the layer
vtable, so the triple's failure is what makes the pause/map refuse. `WorldTriple`
rejects NaN/inf, anything outside the measured Dragon Walker bounds (|x|,|z| <=
20000, |y| <= 1000, both horizontal axes non-tiny), and the Q7 camera-basis
constant (-512, -32, -128).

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

The game stores no facing; the adapter measures it from its own successive
positions (map axes: x east, z south; north = -z). Measured flight: a 2.2 s
stick leg displaced 63-105 units; heading commits at 15 units of displacement
from an anchor and goes stale 1.5 s after the last commit. Live-dump proof
(`dbztt-live-seq` on `field1.bin` then `mv1.bin`): 1568,-6,1148 -> 1435,-16,1341
speaks "Moving south-west." (expected 214.6 deg -> south-west). A direction
change needs >= 60 degrees and 1.5 s since the last spoken direction, so a
sweeping turn reads as one or two lines; stopping speaks "Stopped."

## Objective position — scoped negative, and why

`scripts/psp-tt-fieldband.mjs` (phase-gated; refuses unless the player triple
is valid, then four stick legs of 2.2 s with settle):

- region `0x08B69000-0x08B6C000`: 63 world triples, **8 "fixed", all eight the
  Q7 camera-basis constant (-512, -32, -128)**. No stationary entity triple in
  the band. This resolves the earlier "0 fixed vs 10 fixed" contradiction as a
  pure phase artefact.
- whole heap `0x08F00000-0x0A000000`: 28,027 world triples, 25,461 "fixed"
  across the legs -- the constancy filter is hopeless there, as recorded before.

The objective position was not found. The chevron is drawn from something the
renderer computes, but no RAM source for it was located either.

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

## Field HUD — scoped negative

The field HUD (live screenshots): player portrait, full green health bar, a
green badge `2`, a dark bar with badge `0`, a blue/purple orb badge `2`, and a
two-segment blue ki gauge at top right. The battle fighter array reads 0/0 on
the field (no 30000 hp / 100000 ki pairs anywhere in `field1.bin`), so the
field HUD is drawn from different data. No numeric field for health, gauge or
the enemy count was located; the adapter speaks none of them.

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
             Dragon Walker. Position X 1568, Y minus 6, Z 1148. Not moving.
             Dragon Walker. Position X 1568, Y minus 6, Z 1148. Not moving. Mission text and field HUD not tracked yet.
             fieldgate screen=1 live=1 headingSeen=0 headingLive=0 heading=0.0
fp1/map1   : Screen not recognized.            (entry, pre-suppression: fixed -> Dragon Walker. Position unreadable.)
             Dragon Walker. Position unreadable.
field1->mv1: Moving south-west.
```

Host suite: 284 checks, 0 failed (`scripts/dbztt-adapter-test.sh`), including
synthetic refusals: plausible triple without the field layer, field screen
with garbage/NaN/camera-constant/transition-garbage triple, main menu with
garbage triple, stale heading, direction-change hysteresis.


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
