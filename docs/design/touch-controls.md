# Accessible touch controls: input path and foundation

Status: foundation landed on branch `touch-controls-sandfly` (2026-12-24).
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

- Card 2 (pads): the left pad's swipe threshold, swipe-and-hold, diagonal
  decomposition and Start/Select taps; the right pad's face-button swipe
  compass and finger-count tap window, plus a face-button hold path.
- Card 3 (shoulders): L/R and L2/R2 swipes and the latch grammar, with
  latch state surfaced for speech.
- Card 4 (separator and options): the separator's spoken status line and
  the game options menu, plus any width presets kept in Settings (never
  on the play surface).

## Honest limits of this card

- No gesture logic is present yet, so turning the switch on shows the zone
  skeleton and the spoken separator only.
- The feel and timing of the scheme cannot be judged without Devin's hand
  on the glass; that waits for a build he approves and installs.
