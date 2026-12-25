# Touch controls card 11: combo keyboard/joystick devices

Date: 2026-12-25. Branch: `touch-controls-sandfly` (on top of `e815cc0`).
Build + report only; nothing was installed on the phone.

## The report

Devin's ProtoArc XK04 Bluetooth keyboard gave no letter or command input in
game sessions (tested in DBZ Another Road, PSP). Touch input and the session
gate worked, so the keys were dying in classification.

`dumpsys input` for the XK04: Sources = KEYBOARD | DPAD | JOYSTICK, mask
`0x01000301`. It passes `isKeyboard()` ((sources & 0x101) == 0x101), but it
also declares the complete `SOURCE_JOYSTICK` class, so it passes
`isGameController()` too. `handleKeyEvent` tested `isGamepadEvent` first,
which classifies by device (`device.isGameController()`) and never reads the
event source, so every key from the XK04 entered the pad branch. In the pad
`when`, Z/X/A/S/Q/W/Enter/Shift/Space/Tab/J/K/L/P match nothing and died at
`else -> false`. The keyboard branch was never evaluated.

## The fix (ControllerInput.kt)

1. **Combo route in `handleKeyEvent`.** After the existing non-pad branch
   (unchanged, including the exact
   `if (isKeyboardEvent(event.device)) return handleKeyboardKeyEvent(event)`
   line), the pad path now first checks:

   ```kotlin
   if (isKeyboardEvent(event.device) && event.keyCode in keyboardOnlyKeyCodes) {
       return handleKeyboardKeyEvent(event)
   }
   ```

   `keyboardOnlyKeyCodes` is
   `private val keyboardOnlyKeyCodes = keyboardKeyCodes - handledKeyCodes`:
   the 15 keyboard-only codes — Z, X, A, S, Q, W, Enter, Shift left/right,
   J, K, L, P, Space, Tab. Every one of them now reaches
   `handleKeyboardKeyEvent`, whose mapping is untouched: Z → Face.SOUTH,
   Enter → Start, Shift tap → Select, Space → Where Am I, Tab → Menu Status,
   J/K/L/P → the reader's browse/ask commands.

   - **The arrows stay on the pad path.** `DPAD_UP/DOWN/LEFT/RIGHT` are in
     both `keyboardKeyCodes` and `handledKeyCodes`, so they are subtracted out
     of `keyboardOnlyKeyCodes` and continue through the pad branch exactly as
     before. Both branches call `direction()` with the same
     `key:<deviceId>:<keyCode>` source string, so the held/release bookkeeping
     is identical anyway.
   - **A real gamepad is unchanged.** The route requires
     `isKeyboardEvent(event.device)` — `!isVirtual && (sources &
     SOURCE_KEYBOARD) == SOURCE_KEYBOARD` — and no real pad declares the
     keyboard class or sends letter keycodes. `BUTTON_*` and `DPAD_*` codes
     are not in `keyboardOnlyKeyCodes`. `handledKeyCodes`, `isGameController`
     and the whole pad `when` are untouched.

2. **Pad-hiding side effect in `refresh()`.** The connected-controller scan
   was `.filter { it.isGameController() }`; the XK04 therefore also set
   `connectedName` and hid the on-screen pad as a "controller". It now reads
   `.filter { it.isGameController() && !it.isKeyboard() }`. A combo device is
   a keyboard the player is typing on, so it never names itself the
   connected controller or hides the pad; a real pad never declares the
   keyboard class, so pad detection is unchanged.

Note on motion events: `handleMotionEvent` still classifies by
`isGamepadEvent`, so the XK04 counts as a pad there. The card scoped this fix
to key events; the XK04's reported GENERIC_1 axis is not AXIS_X/Y or
AXIS_HAT_X/Y, so nothing in `handleMotionEvent` reads it today. If a future
combo device reports real stick axes, that path would need the same
`!isKeyboard()` filter.

## Verification

- `scripts/android-keyboard-check.sh`: extended with a combo section — the
  combo route line, the `isKeyboardEvent` guard (so a real gamepad can never
  take it), the refresh filter, and a Python set-arithmetic check that reads
  the actual `keyboardKeyCodes` and `handledKeyCodes` sets and asserts
  `keyboardKeyCodes - handledKeyCodes` is exactly the 15 keyboard-only codes
  and contains no `DPAD_*`/`BUTTON_*` code. Negative controls: deleting the
  combo route, dropping its `isKeyboardEvent` guard, reverting the refresh
  filter, and making `keyboardOnlyKeyCodes = keyboardKeyCodes` (all keyboard
  codes incl. gamepad ones) each FAIL the check. Whole script PASS.
- `OGA_TEST_JOBS=6 bash scripts/adapter-tests.sh`: exit 0, all 18 suites
  PASS (log `/home/devin/card11-adapter-tests.log`).
- `OGA_ROOT=/home/devin/oga-touch python3 scripts/android-compose-launcher-test.py`:
  PASS (104 checks). (Its default root is `~/oga-work` when `OGA_ROOT` is
  unset; against this branch's checkout pass `OGA_ROOT`.)
- `python3 scripts/path-check.py`: PASS (59 scripts).
- `bash scripts/check-shell-syntax.sh`: 269 checked, 0 broken.
- Local Android build (below).

## Installing and trying it

- Signed with the same local Android Debug cert as the earlier local builds
  (SHA-256 `7e499a5413db6f62c5905b4df95fd6118d8209fa4686f4a4c945ada933df10e0`);
  if the phone's installed build has a different certificate, uninstall +
  fresh install is required and wipes app settings (touch controls switch
  resets off).
- With the XK04 connected and a game running, Z/X/A/S should be the face
  diamond, Q/W shoulders, Enter Start, Shift Select, Space Where Am I, Tab
  Menu Status, J/K/L/P the reader keys; the on-screen pad should stay visible
  while the keyboard is connected.

## What could not be verified without the device

- The XK04's real key events through the new route on Devin's phone: the
  source masks are from his `dumpsys input`; the routing is static-gated and
  the keyboard mapping is host-checked, not exercised on Android against a
  live combo device.
- Whether the XK04 emits any motion event that `handleMotionEvent` reads
  (see the note above).
- The arrows' field feel (menu cursor vs analog movement) is Devin's own
  discriminator, unchanged by this card.

## Local Android build

- `bash scripts/android-build-local.sh`: BUILD SUCCESSFUL in 8m 4s, all
  step 8 APK gates passed (log `/home/devin/card11-build.log`).
- APK: `/home/devin/frontend/app/build/outputs/apk/gitHubProd/debug/app-gitHub-prod-debug.apk`
  (114,755,786 bytes; MD5 `8eab23ea44868243ed12197d6e1e4d2a`; SHA-256
  `4bb33628a4345b554fe890c624a8e8e6d93d3902ca64744354b146725b8a6269`).
- APK content assertion: `keyboardOnlyKeyCodes` and `isKeyboard` present in
  `classes16.dex`.
- APK copy for install:
  `/home/devin/oga-touch-handoff/app-gitHub-prod-debug-keyboard-combo.apk`.
