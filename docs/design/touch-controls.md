# Accessible touch controls: input path and foundation

Status: foundation and the two pads (cards 1–2), the shoulders and
system buttons (card 3), the separator strip and game options menu
(card 4) and the SandFly speech channel (card 5) landed on branch
`touch-controls-sandfly` (2026-12-24); the build and handoff report is
`docs/design/touch-controls-build-report.md` (card 6). SandFly direct touch
for the two pads and landscape orientation while touch controls are active
landed on the branch on 2026-12-25 (card 7, below). Custom accessibility
actions on the separator strip for the running adapter — Devin's design —
landed the same day (card 8, below).
The design authority is Devin's `/home/devin/oga-touch-handoff/CONTROLS.md`
from the handoff; this document records what the foundation card found in
the Android app and what it landed, so the pad, shoulder and separator
cards build on one shared plumbing layer.

## The Android input path today

- `MainActivity.dispatchKeyEvent` and `MainActivity.onGenericMotionEvent`
  are the single input funnel. They offer events to `ControllerInput`
  first; unconsumed keys keep their normal Android and screen-reader path,
  and nothing outside a running game is eaten.
- `ControllerInput.handleKeyEvent` handles gamepad key events and a
  physical keyboard's keys; `handleMotionEvent` handles gamepad axes
  (triggers, sticks, hat). Both route into the same helpers:
  `direction()`, `faceButton()` and `set()`.
- `ControllerInput.set()` tracks holders per emulated button and dispatches
  through `dispatch()` to the running session's own input API:
  `GbGameSession.pressKey` / `releaseKey`, `PspGameSession.pressButton` /
  `releaseButton`, and the sibling methods on the Mesen, Genesis, Ps1, Ps2
  and N64 sessions. Analog sticks go to `N64GameSession.setStick`,
  `Ps1GameSession.setStick` and `Ps2GameSession.setStick`.
- The existing accessible on-screen pad buttons in `ui/LauncherScreen.kt`
  (`HoldButton`, `PspHoldButton`, the per-session pad groups) call those
  same session press/release methods directly. That is why the reader's
  echoes see them.
- PSP echoes: `PspGameSession.pressButton` calls `forwardPadEcho`, so a
  press reaches the adapter's echo commands (menus, the PSP OSK) whether
  it came from a physical pad, a keyboard, the accessible buttons or the
  new touch sink.

## Where the touch layer injects input

- Direction, face and shoulder/system presses go through the new touch
  sink in `ControllerInput`: `touchDirection`, `touchFace`, `touchButton`.
  They call the same `direction()` / `faceButton()` / `set()` helpers as
  every other input, with `touch:...` source names, so releases, session
  boundaries and controller disconnects behave like any other holder.
- Movement goes through `TouchControls.pressMovement`, which reads the
  per-game movement mapping: D-pad games call
  `ControllerInput.touchDirection`; analog games call the running
  session's `setStick`. The stick vector is normalised, up is -y and down
  is +y, matching the core's convention.
- PSP analog support was missing and is added here:
  `PspAccessibilityScript.setAnalog` -> `nativePspSetAnalog` in
  `PspSessionJNI.cpp` -> `poke_set_analog` -> `PspSetAnalog` ->
  `psp_set_analog` -> `__CtrlSetAnalogXY`, plus
  `PspGameSession.setStick`. The session resets the stick to centre on
  stop.

## The touch controls setting

- `TouchControls.enabled(context)` / `setEnabled` persist
  `touch_controls_enabled` in the shared `oga_settings` preferences,
  defaulting to off until the gesture cards land.
- The Settings screen has a "Touch controls" section with a named switch;
  every change is spoken through the screen's existing live region and
  announcement path.
- `MainActivity` holds the state and passes it to `SettingsScreen` and
  `LauncherScreen`.

## Per-game movement mapping hook

- `TouchControls.movementInput(context, gameId, systemId)` returns
  `MovementInput.DPAD` or `MovementInput.ANALOG`.
- Resolution order: a stored per-game override under
  `touch_movement.<game id>`, then a game default keyed by adapter registry
  id (`dissidia` is analog because its D-pad is camera), then the console
  default (`SYS_N64` is analog; every other console here starts on the
  D-pad).
- `setMovementOverride(context, gameId, input)` writes or clears the
  override; the later cards and the game options menu can expose it
  without changing the hook.
- `currentAdapterId()` and `currentSystemId()` read the running session so
  the overlay can label the current mapping on the separator.

## The three-zone overlay skeleton

- `ui/TouchControlsOverlay.kt` hosts the three zones: the left direct-touch
  pad, the middle separator strip, and the right direct-touch pad.
- The separator is a real accessibility widget, 56 dp wide (inside
  Android's 48–64 dp rule) and full screen height so no sideways swipe can
  slip around it. Its content description says "Touch controls separator"
  plus the current movement mapping, and its activate/double-tap invokes
  the options callback.
- The pads are direct-touch surfaces: they carry no semantics
  (`clearAndSetSemantics`) and use `pointerInput` placeholders. The app
  reads raw touch there rather than relying on screen-reader passthrough.
- `LauncherScreen` composes the overlay in a root `Box` over the normal
  screen only while a game runs, the setting is on, and no physical
  controller is connected (the same hide rule as the on-screen pad
  groups). Disposing the overlay releases held touch inputs.
- The separator's options callback is wired through `MainActivity` to the
  Settings screen for now; card 4 replaces that with the dedicated spoken
  game options menu.

## What the next cards fill in

- Card 2 (pads): landed — see "Card 2: the two pads" below.
- Card 3 (shoulders): landed — see "Card 3: shoulders and system
  buttons" below.
- Card 4 (separator and options): landed — see "Card 4: the separator
  strip and game options menu" below.

## Honest limits of this card

- The feel and timing of the scheme cannot be judged without Devin's hand
  on the glass; that waits for a build he approves and installs.
- L2 and R2 exist only on the PlayStation 1/2 cores here. The PSP core's
  pad table (Core/psp_core.h, `PSP_BTN_COUNT`) ends at L/R — the PSP
  hardware has no trigger buttons — and the Game Boy, NES/SNES, Genesis
  and N64 pad tables have no L2/R2 either. A 3-finger swipe fires L2/R2
  on PS1/PS2 and nothing on the other consoles, the same way a physical
  L2/R2 is not a game button there (on a physical pad those two are the
  reader's chord modifiers).

## Card 2: the two pads

The gesture logic lives in `TouchPadRecognizer.kt`: pure Kotlin, no Android
imports, so a host test can drive it with synthetic pointer events and a
fake clock. `ui/TouchControlsOverlay.kt` is the thin Compose adapter: it
feeds pointer events to one recogniser per pad, ticks an 8 ms timer for
the timed transitions, and maps each returned action onto
`TouchControls.pressMovement` (directions), `ControllerInput.touchFace`
(face buttons) or `ControllerInput.touchButton` (Start/Select) — the same
input path a physical controller uses, so reader echoes see a touch press
exactly as any other.

Left pad = movement (per-game D-pad or analog via the foundation card's
mapping hook, resolved in `LauncherScreen` and passed to the overlay):

- Swipe up / left / down / right presses that direction on the short
  distance threshold (24 dp), not on finger-lift — a flick fires as fast as
  a tap.
- Swipe-and-hold holds the direction until lift.
- Diagonals decompose into their two cardinals pressed together (up-right =
  up + right), the TalkBack way; the diagonal band is 45° ± 22.5°. A
  direction set is latched at the threshold, so a wobbling thumb never
  re-aims a held direction.
- A 2-finger tap is Start, a 3-finger tap is Select. Taps count NEW touches
  landing inside the 100 ms landing window, so tapping with two new fingers
  while a movement finger is held still means Start. The 1-finger and
  4-finger left taps are open slots and fire nothing.
- A quick swipe (lift before the 250 ms dwell) is a STEP; staying down past
  it is a HOLD. The press is held until lift either way; the classification
  is reported through the recogniser's gesture callback for later speech or
  haptics.

Right pad = face buttons:

- Swipes follow the physical diamond: down = A (south), right = B (east),
  up = Y (north), left = X (west). A diagonal swipe takes the dominant axis.
- Finger-count taps: 1 = A, 2 = B, 3 = Y, 4 = X. Fingers land staggered, so
  the count is taken over the same 100 ms landing window and resolves when
  the window closes (fingers still down) or when every finger in the batch
  lifts (a fast tap). Five or more fingers fire nothing.
- Hold path for a face button (Pokémon's hold-B-to-run): a swipe that stays
  down holds its button, and a tap that stays down past the window holds
  its button until lift. A quick swipe or tap that lifts before the 60 ms
  minimum pulse keeps the press for the pulse, so the emulated game cannot
  miss a flick between two frames.
- A pointer that crosses the swipe threshold stops being a tap candidate,
  so a swipe never also fires a tap on lift; a resolved tap (held) never
  fires a second face button when its finger drags.

### Verification

`scripts/android-touch-pads-test.sh` (in `adapter-tests.sh`):

- compiles `TouchPadRecognizer.kt` + `scripts/touch-pads-host-test/TouchPadsHostTest.kt`
  with Kotlin 1.9.24 (the app's compiler version; `OGA_KOTLINC`, PATH or the
  script's `~/.cache/oga-kotlin` fetch) and runs 104 assertions on the JVM:
  threshold fire, minimum pulse, swipe-and-hold, all four cardinals, all
  four diagonal decompositions, the diagonal band edges, direction latching,
  multi-pointer direction refcounting, Start/Select on new touches, the
  landing-window boundary at 100 vs 101 ms, face swipes A/B/Y/X, face hold,
  finger-count taps 1–4, fast taps, the 110 ms boundary, 5 fingers, the
  tap-and-hold path, multi-finger move not becoming a face tap, and cancel.
- runs a static wiring gate over `TouchControlsOverlay.kt` and
  `LauncherScreen.kt` (both pads constructed, pointer events fed, clock
  ticked, cancel on dispose, placeholder loop gone, every action kind
  dispatched, threshold derived from dp, movement mapping passed through,
  recogniser free of Android imports).
- proves both halves can fail: seven behavioural mutations and three static
  mutations must each be detected, with the pattern match and file hash
  asserted.

### Honest limits of this card

- Everything above is host-verified. What has NOT been checked is the
  overlay compiling and running on the phone — that is the APK build and
  Devin's install — and how the gestures feel on glass: thresholds (24 dp,
  100 ms window, 250 ms dwell, 60 ms pulse) are engineering starting values
  and may need tuning by hand.
- The face pad's multi-finger move is inert until card 3 lands the shoulder
  swipes; it is deliberately never read as a face tap (card 3 now maps its
  horizontal form to L/R/L2/R2 and leaves the vertical form inert).

## Card 3: shoulders and system buttons

Shoulders work from EITHER pad's multi-finger swipe grammar (the finger
count comes from the batch of fingers that landed inside the 100 ms
landing window, so a held movement finger does not add to it):

- Swipe left with 2 fingers = L; swipe right with 2 fingers = R.
- Swipe left with 3 fingers = L2; swipe right with 3 fingers = R2.
- The press fires at the 24 dp threshold. L2/R2 hold until the last finger
  lifts (with the 60 ms minimum pulse). L/R also latch: staying down past
  the 250 ms dwell latches the shoulder, so lifting the fingers leaves it
  held; the same swipe again (L or R, from either pad) releases the latch.
- A multi-finger swipe cancels its tap batch, so it can never also fire a
  face button or Start/Select. A multi-finger move that is not a
  horizontal shoulder (vertical, diagonal, 4+ fingers) fires nothing and
  taints the batch.
- On the movement pad a single finger still drives movement; two fingers
  starting together and moving vertically still drive movement per
  pointer.
- Latch state is one shared `TouchShoulderLatch` for both pads, exposed as
  `latched` (the set of latched L/R) and `statusText()` — "L held.",
  "R held.", "L and R held.", or "" when none. The separator's content
  description already appends that wording; card 4 speaks it. Cancelling
  the overlay (disposal, toggle off, quit) releases latched shoulders as
  well as held buttons.
- Start/Select stay on the left pad as 2-finger Start and 3-finger Select
  taps, counted as NEW touches landing in the batch, so a held direction
  finger does not turn Start into Select (and a latched shoulder does not
  swallow them). Left-pad 1-finger and 4-finger taps remain open slots.

### Verification (card 3)

`scripts/android-touch-pads-test.sh` now also runs the shoulder and
system-button host assertions: 2/3-finger L/R/L2/R2 on both pads, press
at threshold, release on the last lift, no tap leakage, latch dwell
boundary (289 ms not latched, 290 ms latched), latch surviving finger
lift, same-swipe release including from the other pad, shared latch
status wording, L2/R2 not latching, Start and Select while a direction
is held, Start while R is latched, cancel releasing a latch, and
below-threshold travel not firing or latching. New behavioural mutations
prove the gate can fail: swapped L/R, 3-finger mapped to L/R, latch
dwell removed, unlatch release dropped, batch cancellation removed, and
L2/R2 allowed to latch; new static mutations cover latch status wiring,
the shared latch, and the R2 mapping.

### Honest limits of card 3

- L2/R2 inject game buttons only on PS1/PS2 (the only cores here whose
  pad tables carry them; `ControllerInput.TouchButton` grew L2/R2 for
  that). On PSP (including Dissidia) a 3-finger swipe fires nothing,
  because the PSP has no L2/R2; L/R and their latch are the PSP
  shoulders.
- The latch dwell is the same 250 ms as the hold classification; like the
  other thresholds it is an engineering starting value for Devin's phone
  test.
- Speech of latch changes is card 4's separator job; this card exposes
  the state and puts it in the separator's content description.

## Card 4: the separator strip and game options menu

The middle separator is the piece that makes the two-pad layout
trustworthy for a blind player, so it is a real accessibility widget,
not a direct-touch surface — and nothing else.

- **Full height, edge to edge.** The strip is a `Box` inside the
  overlay's full-screen `Row`, with `fillMaxHeight()` and the pads
  `weight(1f)` beside it; no gaps above or below, so a sideways swipe
  crossing the middle always meets the spoken widget.
- **Width is a preset, 48–64 dp.** `TouchControls.SeparatorWidth` has
  exactly three values — `NARROW(48)`, `STANDARD(56)`, `WIDE(64)` — and
  the enum is the whole range, so no stored value can leave the 48–64 dp
  rule. `TouchControls.separatorWidth(context)` reads it (default
  `STANDARD`), `setSeparatorWidth` writes it, and `LauncherScreen` passes
  it to the overlay. The presets live in Settings under "Separator
  width" as three named buttons (each saying which one is selected), and
  every change is announced through the screen's usual live region and
  speech path. **No adjustment gestures on the play surface** (Devin,
  2026-12-24): the strip answers the screen reader's activate gesture
  only.
- **One spoken, clickable element.** The strip carries
  `contentDescription`, `role = Role.Button`, a click action wired to
  `onOpenOptions`, and `liveRegion = LiveRegionMode.Polite`. Its
  description is the status line: "Touch controls separator." then the
  movement mode ("Movement: D-pad." / "Movement: analog."), the shoulder
  latch wording from card 3 ("L held.", "R held.", "L and R held."), and
  "Double tap for options."
- **Latch changes are spoken as they happen.** Card 3's
  `TouchShoulderLatch` fires `onChange` on every latch/unlatch; the
  overlay turns each change into a line with the pure helper
  `TouchShoulderLatch.announcementText(previous, current)` ("L held.",
  "L released.", "R held.", "L and R held.", "L and R released.", and
  empty when nothing changed) and calls the overlay's `onAnnounce`
  callback — `LauncherScreen` passes `say`, so the line goes through the
  app's speech path (and the reading log) like every other launcher line.
  Mode changes are announced where they are changed, in the options
  screen below.
- **Double-tap opens the game options menu.** `MainActivity` owns
  `showGameOptions`; the strip's `onOpenTouchOptions` sets it, system
  Back leaves it first, and `ui/GameOptionsScreen.kt` is the standard
  spoken screen: a "Game options" heading, "Back to game", and the
  running game's per-game touch option — which control the left pad
  drives for THIS game (`Movement pad for <game>: D-pad / analog
  stick`, or "Use game default" to clear the override), written through
  the foundation card's mapping hook (`TouchControls.movementOverride`,
  `defaultMovementInput`, `setMovementOverride`). Every change is
  announced twice, the Per Game Settings pattern: through the app's
  speech bridge and a polite live-region line. A game with no adapter id
  says "This game has no per-game options yet." rather than showing dead
  controls. An "App settings" button leads to the global Settings screen
  (where the separator width presets live); the game keeps running
  behind the menu.

### Verification (card 4)

`scripts/android-touch-pads-test.sh` (in `adapter-tests.sh`) now also
proves the separator contract:

- Host assertions on `TouchShoulderLatch.announcementText`: latching L
  announces "L held.", no change announces nothing, releasing L
  announces "L released.", latching R while L is held announces only the
  new R, releasing one of two names the one released, clearing both
  names both, and a recorded latch stream (latch L, latch R, release L,
  clear) speaks "L held. R held. L released. R released.". The host
  suite now runs 225 assertions.
- Static gate checks: the strip spans full height edge to edge; its
  width comes from the `SeparatorWidth` preset, not a hardcoded dp; it is
  one clickable spoken element with the options action, button role and
  the status-line description (mode, latch, double-tap hint); it is a
  polite live region; it carries no adjustment gestures; latch changes
  are announced; `MainActivity` opens the game options screen (not
  Settings) from the strip and Back leaves it first; the options screen
  has a heading and a way back, writes and clears the per-game movement
  override through the hook, offers every mapping, and announces every
  change; Settings has the three width presets with selected-state
  descriptions and persists them; `LauncherScreen` passes the width
  preset and the speech callback; the enum is exactly 48/56/64 dp and
  every value is inside 48–64 dp.
- Mutation pass: seven separator mutations (hardcoded width, height cut
  short, click action dropped, mode dropped from the description, live
  region removed, an adjustment gesture added, latch announcement
  dropped), three activity mutations (options reverted to Settings, Back
  handler dropped, width not persisted), two options-screen mutations
  (override write dropped, change not spoken), a Settings mutation
  (width button stops reporting) and a preset-range mutation
  (`WIDE(64)` → `WIDE(72)`); the first run of the gate let three
  mutations through (a substring check matched the mutated line) and the
  checks were tightened until all of them failed the gate.

### Honest limits of card 4

- Everything here is host- or statically verified: the Compose screens
  compiled in the local Android build and the APK's dex carries the new
  classes, but what SandFly/TalkBack actually focus and say on the phone
  — whether the strip is easy to land on, whether the double-tap is
  comfortable at each preset width — waits for Devin's hand on the glass.
- The strip's "mode" line names the movement mapping only; there are no
  other play-surface modes yet.
- Speech of the latch and options changes goes through OGA's existing
  speech path in this card. The SandFly speech channel is card 5; once
  it lands, these lines ride it like any other app line when SandFly is
  chosen.
- Turning touch controls off from the options menu is not offered here;
  the options screen links to Settings, where the switch lives.

## Card 5 — the SandFly speech channel

### What it is

SandFly (Aaron Hewitt's screen reader, `io.github.aaron_gh.sandfly`) exposes a
bound AIDL service that lets an allowed app speak in the user's own SandFly
voice and speech settings (`docs/speech-api.md` in aaron-gh/SandFly). OGA now
offers it as a **choice** beside Android's own TextToSpeech: Settings >
Speech holds two buttons, **Android text to speech** (the default) and
**SandFly**, stored in the shared `oga_settings` preferences under
`speech_voice` (`SpeechSettings.kt`, `SpeechVoice` enum in
`SpeechCoalescer.kt`).

### The interface, both names

- Current: action `io.github.aaron_gh.sandfly.action.SPEECH_CONTROL`, package
  `io.github.aaron_gh.sandfly`, interface
  `io.github.aaron_gh.sandfly.speech.ISpeechControl`.
- Deprecated (SandFly 0.7 and earlier, and still answered by 0.8.0+):
  action `fyi.quin.backtalk.action.SPEECH_CONTROL`, interface
  `fyi.quin.backtalk.speech.ISpeechControl` — the names the handoff research
  found in Dragon Fury. SandFly's own docs say to change action and interface
  together and to try the new action first, falling back to the deprecated
  one when `bindService` returns false. `SandFlySpeech.kt` does exactly that.
- Both AIDLs are copied verbatim from aaron-gh/SandFly into
  `app/src/main/aidl/...`. They declare the same three oneway methods in the
  same order: `speak(String text, boolean interrupt, float rate, float pitch,
  float volume)`, `stop()`, `setTypingSpoken(boolean)` — order matters because
  binder transaction codes are declaration order, so the gate compares the two
  method lists.
- Manifest: `<uses-permission
  android:name="io.github.aaron_gh.sandfly.permission.SPEAK" />` (SandFly
  checks the client's manifest for it) and a `<queries>` entry for the SandFly
  package (Android 11+ visibility). Added to the repo manifest and patched
  into the upstream frontend manifest by `scripts/android-apply-overlay.sh`
  section 3b, idempotently with assert-anchored inserts.
- AIDL compilation: AGP 8 defaults `buildFeatures.aidl` to false, so the
  overlay's section 6c turns it on (`aidl = true`) beside `viewBinding` and
  `compose`.
- Speech is sent at rate, pitch and volume **1.0** so the player's own SandFly
  voice, rate and pitch apply unchanged.

### The rate budget

SandFly allows another app a burst of 5 utterances, then about 1 per second,
and **silently drops** the excess (its own `SpeechControlPolicy.RateLimiter`
is burst 5, 1 per 1000 ms). OGA mirrors Dragon Fury's client-side budget in
`SpeechCoalescer`: a token bucket, burst 5, refilling 1 token per **1035 ms**
(a hair slower than SandFly's own). A line with a token available is sent at
once with its own interrupt flag; waiting non-interrupting lines **merge into
one utterance** (joined with one space after `.`/`!`/`?`, otherwise `. `); an
interrupting line **replaces** what is waiting; each token schedules one
main-looper wake-up for when it lands. Blank lines cost nothing. In a
sustained burst a line can arrive up to about 1 s late — the price of never
being dropped.

### Fallback discipline

- While the service is binding, lines are held in `SandFlySubmissionQueue`
  (cap 32). An interrupting line clears the queue first; on overflow the
  **oldest** waiting line is dropped so the newest speech survives. On bind
  the queue drains through the coalescer in arrival order.
- If the bind fails (SandFly not installed, refused, or no answer within
  5000 ms), the channel marks the session failed, the lines already waiting
  go to the fallback voice, and every later line goes straight there. The
  fallback is `AccessibilitySpeech.speakWithoutSandFly` — exactly the voice
  OGA had before: the screen reader's live region while one runs, otherwise
  Android TextToSpeech.
- If an individual `speak()` throws, that line alone goes to the fallback and
  the SandFly handle is dropped; the rest of the session falls back too.
- `stop()` clears what is waiting and calls SandFly's `stop()` (which only
  stops other apps' speech, never SandFly's own); `shutdown()` unbinds.

### Routing

Every reader line and every app line already crosses one funnel,
`AccessibilitySpeech.speakImmediately`, which records spoken history there.
The voice choice is read at speak time from `SpeechSettings`: when it is
SandFly, the line goes to `SandFlySpeech` and returns. SandFly is then the
ONLY voice — announcing through the view as well would put SandFly's own
screen-reader speech on top of its own speech-service speech, two voices from
one reader. The SandFly channel is built lazily on the first line that needs
it, so nothing binds while the setting is Android TTS; flipping the setting
takes effect on the next line.

### Evidence (card 5)

- `scripts/android-sandfly-test.sh`: 66 gate checks pass (AIDL package and
  method order, bind of both actions with `BIND_AUTO_CREATE`, 1.0
  rate/pitch/volume, coalescer and queue wiring, fallback lines, settings
  UI and persistence, overlay script code lines), plus a 67-assertion JVM
  host test of `SpeechCoalescer.kt` with a fake clock and recording sink.
- Mutation pass: 10 behavioural mutants of the coalescer (burst, refill,
  token check, interrupt replacement, merge punctuation, wait arithmetic,
  queue cap, overflow policy, interrupt clearing the queue, unknown-voice
  default) and 11 static mutants (aidl flag, manifest permission and query,
  bridge routing, stop, legacy bind action, rate, throwing-speak fallback,
  settings persistence, selected-state semantics, AIDL method order) all
  detected. One check had to be tightened during the pass: the overlay is a
  bash script full of `/*` globs, and C-comment stripping ate it, so overlay
  checks now match code lines only.

### Honest limits of card 5

- Not run against a live SandFly service on a device: the bind, the SPEAK
  permission grant and SandFly's Allow prompt are untested end to end.
  SandFly also never confirms a line was spoken, so logs can only say
  "sent".
- The host tests cover the coalescer and queue (pure Kotlin), not the
  Android state machine in `SandFlySpeech.kt`; that compiled in the local
  build and its wiring is gated statically, but a device run with SandFly is
  what proves the bind on glass.
- The AIDL method order was verified against aaron-gh/SandFly's AIDL files,
  not against the installed SandFly binary.
- SandFly's own sound-before-other-apps option, its off/paused state and the
  screen-locked rule are SandFly's behaviour; the app does not declare
  `SPEAK_WHEN_LOCKED`, so nothing is said through SandFly while locked.

## Card 7 (2026-12-25) — SandFly direct touch and landscape

### The defect

The pads were direct-touch surfaces with no semantics that read raw Compose
pointer events, but under a running screen reader that is not enough: SandFly
consumed single-finger swipes and multi-finger gestures as explore-by-touch
before the app's pointer layer saw them. Logcat showed SandFly's gesture layer
interpreting touches over the game with no direct-touch / passthrough claim
from OGA, so the pads never moved.

### The fix

SandFly exposes a bound AIDL service for this, `IDirectTouch`
(`docs/direct-touch-api.md` in aaron-gh/SandFly): an app can claim direct touch
on the whole screen or chosen areas, in screen pixels or by view ID, while it
is in front.

- `DirectTouchClient.kt` (new, native-overlay accessibility package) keeps one
  process `Binder` client, binds `io.github.aaron_gh.sandfly.action.DIRECT_TOUCH`
  with `BIND_AUTO_CREATE` and falls back to the deprecated
  `fyi.quin.backtalk.action.DIRECT_TOUCH` action when the current one does not
  bind. Both AIDLs are copied verbatim into `app/src/main/aidl/...` (five
  oneway methods, same order).
- `claim(context, areas)` sends `requestAreas(client, areas, emptyArray())`
  with the two pad rectangles; it replaces the previous request on every
  layout change. The request is re-sent in `onServiceConnected` (SandFly drops
  a request when it restarts) and the binding rebinds while a request is
  pending after a disconnect or a throwing binder call.
- `release()` calls `reset(client)` (not `stop()`, which would suppress even
  the player's own whole-screen choice for OGA) and unbinds the service. It
  runs when the overlay leaves composition: toggle off, game quit, controller
  connected.
- `TouchControlsOverlay` measures ONLY the two pads: each pad's
  `onGloballyPositioned` converts `boundsInWindow()` to screen pixels with the
  view's `getLocationOnScreen`, so the claim follows rotation and separator
  width changes. The middle separator strip is deliberately NOT in the
  request: it stays a normal accessibility widget SandFly explores, speaks and
  activates (double-tap opens the game options menu).
- Manifest: the repo manifest and the upstream overlay script (section 3b,
  idempotent and anchor-asserted) declare
  `io.github.aaron_gh.sandfly.permission.DIRECT_TOUCH`; the existing
  `<queries>` entry makes SandFly visible on Android 11+. SandFly checks the
  manifest declaration (not Android's runtime grant) and turns direct touch on
  for OGA the first time it sees the declaration. The player can turn it off
  at any time in SandFly's Touch > Direct touch; SandFly speaks "Direct touch
  on" / "Direct touch off" unless that announcement is disabled. If SandFly is
  absent or the bind fails, the client logs one line and the pads fall back to
  raw touch where Android delivers it.

### Landscape

`LauncherScreen` requests `ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE`
while touch controls are active in a game (the same condition as the overlay:
switch on, a game running, no physical controller), saving the Activity's
previous `requestedOrientation` and restoring it when the overlay goes away.
The layout is the landscape one: left half movement, right half face buttons,
center separator. `MainActivity` already declares
`configChanges="orientation|screenSize|keyboardHidden|screenLayout|smallestScreenSize"`,
so the rotation does not recreate the Activity or interrupt the game.

### Verification

`scripts/android-direct-touch-test.sh` (in `adapter-tests.sh`) is a static
wiring gate with an in-memory mutation pass: 25 checks pass (both AIDL method
orders, the bind actions and fallback, the process Binder, `requestAreas` with
no view IDs, re-send on connect, reset+unbind on release, the pads-only claim
with the separator excluded, landscape request + restore, and the manifest /
overlay-script permission), and 15 mutations are each detected. The existing
suites still pass (android-touch-pads 83 checks, android-sandfly 66 checks).

### Honest limits of card 7

- Not verified on the phone: the actual bind to the installed SandFly, whether
  SandFly's Touch > Direct touch is on for OGA on the device, and whether raw
  single- and multi-finger gestures reach the pads once the passthrough region
  is set. The API contract and AIDL were checked against aaron-gh/SandFly
  source (master, 2026-12-25), not the installed SandFly binary.
- If the player has turned direct touch off for OGA in SandFly, or another
  accessibility service replaces the shared pass-through region, nothing in
  the app can override that; the pads then read only touches Android delivers.
- Rectangles are sent from the overlay's layout; the claim covers exactly the
  two pad bounds and excludes the separator strip. The Activity window itself
  is intersected by SandFly, so a window offset is handled.
- The legacy Backtalk action fallback is for SandFly 0.7 and earlier and is
  untested against such a build.
- Speech voice remains Android TTS by default until the player chooses
  SandFly in Settings > Speech (unchanged by this card; zero `ISpeechControl`
  binds in the card's log are expected while that setting is Android TTS).

### The `setSpeechBridge` log line (loose thread)

`No implementation found for void me.magnum.melonds.accessibility.AccessibilityScript.setSpeechBridge(...)`
is expected and harmless in this build. `AccessibilityScript` is the old
PokeScript-shaped object whose own natives are not linked by design (the DS
host is the shared pokecore host behind `DsAccessibilityScript`); its
`initialize()` calls `registerSpeechBridge`, which catches
`UnsatisfiedLinkError` and logs that line, then logs "speech bridge ready"
because the Kotlin `AccessibilitySpeech` bridge exists. The bridge is actually
registered with the DS host through `DsAccessibilityScript.setSpeechBridge`
-> JNI `Java_me_magnum_melonds_accessibility_DsAccessibilityScript_setDsSpeechBridge`
in `DsSessionJNI.cpp`. No change was needed.

## Card 8 — the separator's accessibility actions for the current adapter

Devin's design (2026-12-25): adapter features do not get game-input gestures.
The middle separator strip is already the one screen-reader-native widget on
the play surface, so it carries **custom accessibility actions** — the
standard `AccessibilityNodeInfo` custom-action mechanism a TalkBack-family
reader presents on a focused element. The player focuses the strip, opens its
actions, and picks one. The strip's default activation (double-tap) is
unchanged: it still opens the game options menu.

### The shell's side

- `SeparatorActions.kt` is the registration surface: `register(adapterId,
  provider)`, `unregister`, `clear`, `registeredAdapterIds`, and
  `actionsFor(adapterId)`. A provider is a function evaluated on every lookup,
  so an adapter's list follows its running state. An unknown or blank adapter
  id returns an empty list; a provider that throws publishes nothing rather
  than taking the strip down; the returned list is a snapshot.
- Each `AdapterAction` has a spoken `label` and a `perform` function that is
  handed the app's speech callback, so an adapter can speak a refusal in its
  own words (the controller layer's "Not ready yet." / "No reader." lines for
  the first two) instead of going silent.
- **Nothing adapter-specific is hardcoded in the shell.** The registry, the
  overlay and the launcher contain no adapter id or action label: the overlay
  turns whatever list it is given into `CustomAccessibilityAction(label =
  action.label)` entries on the separator's existing semantics node, keeping
  the click, button role, live region and status-line description intact.
  `LauncherScreen` asks `SeparatorActions.actionsFor(TouchControls
  .currentAdapterId())` only while a game runs, and passes
  `adapterActions`/`onAdapterAction` to `TouchControlsOverlay`.
- `adapters/AdapterActionProviders.install()` is the one wiring point, called
  in `MainActivity.onCreate` (platform calls only, safe before the native
  library loads). Each adapter module registers its own provider through the
  surface.

### The first registrations: Another Road

`adapters/AnotherRoadActions.kt` publishes for registry id `dbzar`:

- **Where am I** — sends `PspAdapterCommands.WHERE_AM_I` (the adapter's
  `Command::WhereAmI`), the same readout the other Where Am I doors ask for.
- **Change beacon tracking** — sends `PspAdapterCommands.GUIDE` (the R3/Guide
  target selection, stepping the beacon through enemies, cities and allies).

Both use `PspGameSession.sendAdapterCommand`, the ordinary adapter-command
path every other button and pad uses, and speak the controller layer's
refusal lines if the adapter is not ready or absent. An adapter with no
provider leaves the strip with only its default menu activation.

### Verification (card 8)

`scripts/android-separator-actions-test.sh` (in `adapter-tests.sh`):

- Host behaviour: `SeparatorActions.kt` is compiled with a real Kotlin
  compiler (1.9.24) with `scripts/separator-actions-host-test` and run on the
  JVM — 16 checks covering per-adapter lookup, label order, no leakage
  between adapters, provider evaluation on every call, perform with the
  speech callback, replacement/unregister/clear, a throwing provider, the
  snapshot copy and ignored blank ids. Seven Kotlin mutants (always empty,
  id ignored, no snapshot, propagating throw, blank accepted, unregister
  clears all, re-register no-op) each fail the host test.
- Static wiring gates: 29 checks on the overlay (custom actions built from the
  published labels, offered only when non-empty, default click and status
  line unchanged, no adapter literals), the registry (pure Kotlin, full
  surface, lookup by id, runtime provider, throw safety, no adapter
  literals), Another Road (id `dbzar`, both labels in order mapped to
  WhereAmI and Guide, refusal lines, ordinary command path), the providers
  bootstrap, the launcher (lookup by running adapter id, only while a game
  runs, actions and speech handler passed) and `MainActivity`'s install call.
  Sixteen static mutations are each detected by the same gates.
- Existing suites still pass (android-touch-pads 83 checks,
  android-direct-touch 40 checks) and the local Android build compiles the
  new Compose and Kotlin code.

### Honest limits of card 8

- Host- and statically verified only. Whether SandFly actually presents the
  strip's custom actions (and in what order, with what spoken labels) and
  whether the adapter's answer rides the SandFly speech channel on the phone
  waits for Devin's hand on the glass; no phone install was made.
- The actions are published while Another Road runs regardless of screen
  state; the adapter's own command handling answers honestly outside the
  field (Guide and WhereAmI are routed through the same command switch as
  the on-screen buttons).
- Changing beacon tracking is the existing R3/Guide step through every
  target; it does not offer direct enemy/city/ally category jumps.

## Card 9 (2026-12-25) — quick flicks and the direct-touch hint

Devin's hands-on report on the separator-actions build (direct touch on for
Open Game Access in SandFly's settings): the pads worked but "I have to swipe
a long swipe, not just a quick flick like in SandFly", and before enabling
direct touch in SandFly the pads simply did nothing with no explanation.
This card is tuning plus guidance, not a repair.

### Quick flick recognition

`TouchPadRecognizer` already fired a swipe at the 24 dp travel threshold.
A quick flick is shorter than that and was dropped. The recogniser now reads
a second, faster path, matching how SandFly's own swipe layer starts on touch
slop and reads speed:

- **Flick floor** (`Config.flickMinDistancePx`, 8 dp — Android's touch slop).
  Below it a gesture is still a tap, never a swipe.
- **Flick speed** (`Config.flickVelocityPxPerMs`, 300 dp/s, passed from
  `TouchControlsOverlay` as `300.dp.toPx() / 1000f`). Once a pointer has
  passed the floor at or above that speed, it fires in its direction
  immediately, without waiting for 24 dp. Speed is tested both over the last
  sample (so a flick after a slow start still counts) and over the whole
  stroke (so a coalesced move still counts).
- **Lift position**: `onUp` takes the lift coordinates (defaults `NaN` keep
  host callers compatible) and runs the same check before a tap batch
  resolves, so a fast flick whose move events coalesced into the lift still
  lands. The Compose overlay now passes `change.position` on up.
- The 24 dp threshold still fires slow swipes; swipe-and-hold, the face
  diamond swipe, diagonals (both cardinals pressed together), finger-count
  taps, the landing window, the minimum pulse and the dwell are unchanged.

### Spoken hint when direct touch is not reaching the pads

`DirectTouchClient` can only send its claim (`IDirectTouch` is oneway); it
never learns whether SandFly accepted it or the player left direct touch off
for Open Game Access. When direct touch is off, SandFly consumes every touch
as explore-by-touch and the pads see no pointer events at all, so silence is
the only signal available.

- New pure-Kotlin `DirectTouchHint` (host-tested) is armed when the overlay
  appears while the system reports touch exploration on
  (`AccessibilityManager.isTouchExplorationEnabled`).
- The first raw pointer event on either pad proves direct touch works and
  disarms the hint for the session (`onPadTouch` from both pads' pointer
  loops).
- If 5 seconds pass with the hint still armed, the overlay speaks once
  through the existing `onAnnounce` speech channel (SandFly speech when
  allowed, Android TTS fallback):
  "Direct touch for Open Game Access is not on. Turn it on for Open Game
  Access in SandFly settings to use the touch pads."
- With touch exploration off there is no reader taking touch, so the hint is
  spent immediately and nothing is said. Once spoken it never repeats in the
  same overlay session.

### Verification (card 9)

- `scripts/android-touch-pads-test.sh`: host tests 252 assertions (new quick
  flick, slow small drag, slow-start flick, lift-detected flick, face flick
  vs tap, diagonal flick, held flick, and five DirectTouchHint checks) and
  88 static/mutation checks (new flick wiring checks and three new analyser
  mutants: flick speed off, lift position ignored, threshold off).
- `scripts/android-direct-touch-test.sh`: 45 checks, new overlay checks for
  the hint watchdog and pad-touch disarm plus three new mutations (hint not
  spoken, pad touch no longer disarms, touch-exploration check ignored).
- `docs/design/touch-controls-flick-hint.md` is the build report.
