# DBZ: Another Road — Budokai 3 Access-inspired polish (2026-12-24)

Source read: `github.com/BlindChallengerX/BudokaiAccess` README + `src/fight.c` (distance hum,
altitude chirp), `src/du.c` (guide beep high ahead / low behind), `src/menus.c` (value speech).
What transferred to Another Road, what could not be found honestly, and the evidence for each.

## 1. Altitude cue in field flight — done

`CueSnapshot` gained two TRAILING members (value-initialised, so every existing adapter and
positional initializer compiles unchanged): `int elevation` (−1 target below, 0 level/unknown,
+1 target above) and `bool bearing_live` (the same freshness as `heading_live`, named for the
pitch rule). `poke_cue_snapshot_field` gained a trailing `int *elevation` out-param; the PSP,
DS and Mesen JNI polls carry it as int slot 7, their `CuePoll` Kotlin classes expose it, and
iOS/Android pass it into the field beacon.

Reader: `CityInfo`/`Target` now carry the target's `y` (city `+0x14`, entity `+0x04`), and
`CueSnapshotFill` computes `dy = target.y - player.y` with a **20-unit deadband**
(`kAltDeadband`). Live check: in a real chapter-1 field the player and enemy read `y = 497`
(level → 0), while the three cities read `y = 45 / 45 / 46` (450 units below → −1). No player
row or no target still refuses (early return leaves elevation 0, cleared on refusal).

Host synth (Swift `CueSynth` and Kotlin `PspCueSynth`, mirrored in the C++ capture harness):
a dedicated altitude voice, riding the beacon level, plays a 0.14 s glide every 1.4 s with a
raised-sine envelope (zero at both ends, no click). Above = **rising** 1500 → 2100 Hz, below =
**falling** 2100 → 1500 Hz, level = silent. The band sits above the ally timbre's shifted
ceiling (1120 × 1.10 = 1232 Hz), so altitude cannot be mistaken for target identity.

Host tests (`dbzar_adapter_test.cpp`): above, below, level, and the 20-unit deadband from both
sides (21 above → +1, 19 above → level, 21 below → −1), a city at y=45 under a player at
y=497 → −1, and a pre-filled struct cleared to 0 when the snapshot refuses.

Capture proof: `scripts/cue-field-capture.sh` now drives the field with the D-pad (the analog
stick left the bearing frozen), records a cue-only WAV beside the mixed one, and writes a
per-frame trace. `scripts/cue-field-analyze.py` reads them; see the measured numbers below.

## 2. Ahead/behind pitch for the field beacon — done

`updateFieldBeacon` now maps the measured bearing (0° ahead, 180° behind) to a ±10% pitch
shift and ±20% gain brightness: `freq = base * (1 + 0.10 * cos(bearing))`, `gain *= (1 + 0.20
* cos(bearing))`. The three timbres still stay disjoint at the extremes (enemy 468–572, city
702–858, ally 1008–1232 Hz). A **stale heading** has no trustworthy bearing: pitch and
brightness are neutral and the behind-rate throttle is dropped, while pan still centres (the
old stale rule). Spoken clock directions are unchanged.

Host tests: pitch/rate/brightness are synth-side (Swift type-checked, Kotlin and C++ mirror),
and the adapter's bearing/elevation/freshness are covered by the 372-check adapter suite.

## 3. Toggle-row values in menus — done (the old known gap closed)

Live investigation (PPSSPP debugger + screenshots transcribed with vision):

* Menu item descriptors (`S + 0x214 + row*0x78`) carry the toggle metadata:
  `+0x24` widget type (**1 = two-value toggle**, 4/5 = Sound sliders, 7 = disabled/plain),
  `+0x38` current value index, `+0x3C` value count (2 on every toggle observed).
* Options (menu 6) row 5 Voice Select: value 0 = **Japanese**, 1 = **English** (default 1;
  the two UTF-16 words live in the loaded option text block near `Select Language` /
  `Voice Select`).
* Screen Display (menu 18): row 0 **Gauge Display** 0 = **Off**, 1 = **On** (row 2 Camera
  Angle is a plain row); row 1 **Display Priority** 0 = **Front**, 1 = **Behind**.
* Connection Style (menu 20): row 0 **Accept Battle** 0 = **On**, 1 = **Off** (rows 1..5 are
  disabled/plain in the observed modes).

Speech: on `MenuLeft`/`MenuRight` the selected toggle row speaks `<row>: <value>.` (for
example `Voice Select: Japanese.`) **only when the value index changed**. A shared latch is
primed silently when a row gains focus; the command path and the per-frame menu watch both
check it, so command-before-frame ordering still speaks exactly one line and a clamped press
at the end of a range stays quiet. The command path's dedup key includes the value index. A
malformed widget (wrong type/count/index) or an unknown toggle row falls back to the existing
row-only speech and never invents a value.

Host tests: Voice Select both directions, clamped press, command-before-frame ordering,
Screen Display both rows, Connection Style Accept Battle both directions, and three refusal
cases (count 3, index 2, unmapped row).

Still open: Sound sliders (type 4/5, 8 levels) are not spoken yet; their scale is unverified
(probably volume steps, but no percent wording was invented).

## 4. Battle announcements — Time up implemented; the rest scoped negatives

Implemented: **Time up.** The battle clock at `0x08B24A70` counts down in 60ths of a second
(pause dump read 3646 = 60.7 s left; −1 = no time limit). `BattleFrameWatch` now speaks
`Time up.` once on a positive-to-zero crossing, re-arms only if time is restored, never
triggers on the −1 sentinel, and resets with the battle watch (which Attach/Detach now reset
too, so a fresh session cannot inherit a latched value). Host tests cover the crossing, the
no-repeat, the re-arm after restore, −1 staying silent, and a fresh battle already at zero.

Scoped negatives — what is NOT detected, and the scope of the search:

* **Ready / Fight! intro calls:** no mapped battle phase word or timer value distinguishes a
  pre-fight call from the live fight; the HUD module state `0x08B24A6C` is simply 2 while the
  HUD records are live, and the timer starts counting immediately. Not spoken rather than
  timed by guesswork. (Decompile of the intro call functions was not done.)
* **Guard break / counter events:** the mapped battle state (`0x08B24600` HUD records,
  `0x08B24A68/6C/70/78/7C`, pause struct `0x08B44D20`) holds no guard-break or counter flag;
  no such flag was found in the mapped words. Searched scope: the live-verified battle HUD
  and adjacent state words plus `pause_battle.bin`; a whole-binary scan of battle event
  writers was NOT done, so this is "not found in the mapped battle state", not a proof.
* **Ring/arena edge warning:** arena bounds are not readable in the mapped battle state;
  skipped as instructed.
* **Distance hum during a fight:** both fighters' world positions are not mapped in battle;
  the HUD carries no coordinates, and guessing from HUD values was explicitly refused. Skipped.

## Verification commands

```bash
bash scripts/dbzar-adapter-test.sh          # 372 checks, 0 failed
bash scripts/swift-check.sh                 # CueSynth.swift really type-checked on Linux
PPSPP_SRC=$HOME/src/ppsspp-v2 DBZ_RING_STEPS=1 \
  DBZ_CUE_TRACE=$HOME/cue-field-out/cue-trace.csv \
  bash scripts/cue-field-capture.sh 12
python3 scripts/cue-field-analyze.py \
  $HOME/cue-field-out/field-cue.wav.solo.wav $HOME/cue-field-out/cue-trace.csv
```

Capture measurements (12 s field capture, city target at elevation −1; cue-only WAV measured
by `scripts/cue-field-analyze.py`):

```
kind 2 (base 780 Hz), 180 ahead frames / 180 behind frames
  ahead frames : ahead_tone 70383.4  mid 11798.8  behind_tone  9044.3  other kinds 5163.6
  behind frames: ahead_tone  4955.4  mid  6375.3  behind_tone 37979.1  other kinds 4035.0
  ratio behind_tone/other 9.41
chirps falling (target below) over 9 periods:
  early low 60.6 high 199.3 | late low 199.4 high 61.0   direction check: PASS
```

So ahead and behind tones are clearly distinguishable (858 Hz vs 702 Hz on the city timbre,
each >7× the opposite bin; enemy/ally bins stay low), and the altitude chirp slides DOWN for a
city 450 units below the player. A separate plain live snapshot in the same field read
`kind=2 elevation=-1` with no override, and the enemy run read `kind=1 elevation=0` (level,
no chirp), confirming the adapter fills the field from real RAM.

Honest scope of the pitch capture: the scripted capture's field steering left the derived
heading frozen at one bearing (measured: analog stick and D-pad both reached one angle and
stopped changing it), so the pitch measurement uses `DBZ_CUE_BEARING=1`, which sweeps the
bearing 0/90/180/270 through the SAME encoder over real field audio while the game runs.
That proves the ahead/behind encoding; the live snapshot's own bearing came from the adapter's
heading derivation, which is live-verified separately in `dbzar-field-mode.md`.

LIVE vs HOST distinction: the altitude deadband, city/player altitudes, toggle metadata and
value words, and the battle timer are live-read evidence from PPSSPP. The spoken toggle lines,
elevation field, Time-up crossing, and the cue changes are host-tested; the cue encoding was
measured on a real field capture (cue-only render, Goertzel) but has not run on a device.
