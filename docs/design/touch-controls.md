# Accessible touch controls: input path and foundation

Status: foundation and the two pads (cards 1–2) and the shoulders and
system buttons (card 3) landed on branch `touch-controls-sandfly`
(2026-12-24).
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
- Card 4 (separator and options): the separator's spoken status line and
  the game options menu, plus any width presets kept in Settings (never
  on the play surface). Card 4 reads the latch wording from
  `TouchShoulderLatch.statusText()` (already shown in the separator's
  content description) and announces changes through SandFly.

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
