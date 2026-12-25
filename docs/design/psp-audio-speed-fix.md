# PSP audio runs sped up: cause and fix

Date: 2026-12-25. Branch: `touch-controls-sandfly`. Report from Devin's first
session with the touch-controls build: PPSSPP (PSP) audio is sped up, his
diagnosis "probably not locked to 60fps."

## Cause

`rememberPspFrameClock` in
`app/src/main/java/com/devin/opengameaccess/PspGameSession.kt` drove the PSP
core at **120 emulated frames per wall-clock second** (`owed += dt * 120.0`).

One `PspGameSession.runFrame()` advances exactly one emulated 1/60 s frame:
`Core/psp_core.cpp`'s `psp_frame` runs `PSP_RunLoopFor(kChunk)` with
`kChunk = usToCycles(1000000 / 60)` (16.666 ms of emulated PSP clock) until
PPSSPP sets `CORE_NEXTFRAME`. So 120 steps a second is **2 seconds of game
time per wall second**: the game, timers, music and sound effects all run at
double tempo with raised pitch, while the audio ring drops the surplus the
AudioTrack cannot consume.

The 120 came from commit `248f0e0` ("Fix PSP frame pacing (the docked
stutter) and the announcement-view lifecycle", 2026-11-11), which is in
`origin/main`. That commit reasoned from a device heartbeat reading "~280-306
audio samples per frame at 32768 Hz" and concluded 60 steps a second starved
the AudioTrack. That number was an artifact of the measurement: while the
drain is capped at `AUDIO_MAX_LEAD_FRAMES` ahead of the track's playback
head, `audioFramesWritten / framesCompleted` is the AudioTrack's consumption
(32768 samples/s) divided by the running frame rate. At 117 steps/s that is
32768 / 117 = 280 samples/step. It says nothing about what the core
produces, and cannot be met by lowering the step rate because it is derived
from the step rate.

### Measured, not inferred

A host probe (the real `Core/psp_core.cpp` and the audited PPSSPP subset
objects from the current pin, booting Dissidia CSO `ULUS10437`, draining the
ring after every frame) reports:

- `avg_samples_per_frame=548.3` over 300 frames at the app's 32768 Hz.

548 samples per frame at 60 frames/s is 32,900 samples/s, i.e. real time
against the 32768 samples/s the AudioTrack consumes (the ~0.4% surplus is
resampler/rounding overhead and is absorbed by the drain's lead bound and the
ring's oldest-push drop). At 60 steps a second there is no starvation; the
core produces a full frame's audio per step. Probe source and build kept at
`/home/devin/psp-audio-probe.cpp`, `/home/devin/build-psp-audio-probe.sh`.

## Fix

`rememberPspFrameClock` now paces **60 emulated frames per wall second**,
the PSP's own rate (`owed += dt * 60.0`), still accumulated against the
Compose frame signal so it is independent of panel refresh (one step per
tick on a 60 Hz panel, one step every other tick on a 120 Hz panel). The
comment on the clock and on the audio drain were corrected to record what
was measured and why 120 was wrong. `MainActivity`'s comment about asking
the display for its fastest mode no longer claims a 60 Hz panel starves the
PSP audio; the request stays as a tick-jitter improvement for the
vsync-driven clocks.

There is no fast-forward option in the Android frontend to change:
`param.fastForward = false` and `param.fpsLimit` stays the default in
`psp_load_rom`, and no UI or setting exposes a speed multiplier.

A contract check was added to `scripts/android-compose-launcher-test.py`
requiring the PSP clock to pace at 60 (not 120); it was proved by mutation
(changing the constant to 120 fails the check, restoring 60 passes) and the
full mutation self-test of that script still passes.

## Other cores

All other Android frame clocks already pace to their console's own rate and
do not share the bug:

- Game Boy / GBA (`rememberFrameClock`): 59.7275 Hz slot-paced.
- DS (`rememberDsFrameClock`): 59.8261 Hz slot-paced.
- Genesis (`rememberGenesisFrameClock`): NTSC 59.9227 Hz slot-paced; a PAL
  cartridge runs about a fifth fast, already documented as a known limit.
- NES / SNES through Mesen (`rememberMesenFrameClock`): 60.0988 Hz
  slot-paced.
- PS1 / PS2: paced by the disc's own reported frame rate (50 Hz PAL, ~59.94
  NTSC).
- N64: its own session clock, console-paced.
- iOS: one `poke_frame` per `CADisplayLink` tick with
  `preferredFrameRateRange` preferred 60, so 1x.

Only the PSP clock used an accumulator rate above the console's frame rate.

## Did this predate the touch-controls branch?

Yes. The 120-step clock is commit `248f0e0`, an ancestor of `origin/main`,
from 2026-11-11. The touch-controls branch never edited the cadence; the
only change the branch made to `PspGameSession.kt` was adding the analog-stick
path. So the previous main-based install would have had the same sped-up
PSP audio; this is not a touch-controls regression.
