# Touch controls card 12: game-screen cleanup — furniture, pad hiding, controller detection

Date: 2026-12-28. Branch: `touch-controls-sandfly` (on top of `436c226`).
Build + report only; nothing was installed on the phone.

## The report

Devin reported two things from playing:

1. Parts of the load game screen are still on the game screen.
2. The on-screen controls — D-pad and face buttons — are still there when a
   controller is connected.

Sarah's audit (`t_248f120e`) found three causes, all confirmed in this
checkout before editing:

- **Finding 1.** `LauncherScreen.kt` composed the "Open Game Access" title,
  the "Load a $extensions game" line, the Settings button and the "Games
  with readers" button unconditionally, above the running console's control
  groups. Only Select Game / Start Game were idle-only.
- **Finding 2.** The `!controllerConnected` gate existed only in the GB
  (final else), PSP and Mesen branches and on the touch overlay. The DS,
  Genesis, PS1, PS2 and N64 branches composed their pad groups
  unconditionally.
- **Finding 3.** `ControllerInput.refresh()` filtered with
  `.filter { it.isGameController() && !it.isKeyboard() }`. That was added on
  2026-12-25 to reject Devin's ProtoArc XK04 keyboard, but it also rejects a
  real pad whose descriptor declares the keyboard class alongside
  gamepad/joystick (some pads expose a keyboard HID interface for
  media/system keys). For such a pad `connectedName` stayed null forever:
  the pad never hid even on PSP, where the branch gate already existed.

Drift check against `origin/main`: no commit on `origin/main` after
`436c226` touched `LauncherScreen.kt` or `ControllerInput.kt` (the log over
`436c226..origin/main` for both files is empty); the only difference between
them is this branch's own touch-controls work.

## Fix 1 — the launcher furniture leaves the running screen

`app/src/main/java/com/devin/opengameaccess/ui/LauncherScreen.kt`: the four
furniture items are now inside `if (!anyRunning) { ... }`:

- "Open Game Access" heading
- "Load a $extensions game. The reader speaks the game's own content." line
- "Settings" button
- "Games with readers" button

The running screen keeps: the "Game screen" header with its Where Am I
custom action, the status line, the transient line, the game picture
(unchanged, settings-gated), the running console's groups, and Quit. Select
Game / Start Game stay under the existing idle condition. Nothing is
stranded: Settings is reachable during play from the touch separator's game
options menu (Open Settings), and quitting returns to the launcher where
both buttons live.

## Fix 2 — pad hiding on every console

After the change, per branch of `LauncherScreen.kt`:

| Branch | Groups hidden when `controllerConnected` | Groups that stay |
|---|---|---|
| **DS** | `DsDirectionalPad`, `DsActionButtons`, `DsSystemButtons` | `DsReaderGroup`; `DsPathGroup` + `DsReadingGroup` + `DsScriptSpeechGroup` (Pokémon) or `DsSpeechGroup`; `DsTouchGroup` (bottom-screen coarse taps, not the pad); `DsStateGroup`; `QuitDsGame` |
| **Genesis** | `GenesisDirectionalPad`, `GenesisActionButtons`, `GenesisSystemButtons` | `GenesisSpeechGroup`, `GenesisStateGroup`, `QuitGenesisGame` |
| **PS1** | `Ps1DirectionalPad`, `Ps1ActionButtons`, `Ps1ShoulderButtons`, `Ps1SystemButtons` | `Ps1ReaderGroup`, `Ps1SpeechGroup`, `Ps1StateGroup`, `QuitPs1Game` |
| **PS2** | `Ps2DirectionalPad`, `Ps2ActionButtons`, `Ps2ShoulderButtons`, `Ps2SystemButtons` | `Ps2SpeechGroup`, `Ps2StateGroup`, `QuitPs2Game` |
| **N64** | `N64StickButtons`, `N64DirectionalPad`, `N64ActionButtons`, `N64CButtons`, `N64TriggerButtons` | `N64SpeechGroup`, `N64StateGroup`, `QuitN64Game` |

Unchanged: Mesen (`MesenDirectionalPad` / `MesenActionButtons` /
`MesenSystemButtons`), PSP (`PspDirectionalPad` / `PspActionButtons` /
`PspSystemButtons`), GB (`DirectionalPad` / `ActionButtons` /
`SystemButtons`), all under the same `if (!controllerConnected)` gate, and
the touch overlay condition `touchControlsEnabled && anyRunning &&
!controllerConnected`.

## Fix 3 — a controller is decided on capability, not the keyboard class

New pure-Kotlin file
`app/src/main/java/com/devin/opengameaccess/ControllerProfile.kt` (no Android
imports, host-testable):

- `GAMEPAD_KEYCODES`: Android's standard gamepad button key codes
  (`KEYCODE_BUTTON_A`/`B`/`C`/`X`/`Y`/`Z`, L1/R1/L2/R2, THUMBL/R, START,
  SELECT, MODE, and `KEYCODE_BUTTON_1..16`).
- `sourceIsGamepad(sources)`: the same complete-mask test as before
  (`SOURCE_GAMEPAD` 0x401 or `SOURCE_JOYSTICK` 0x01000010).
- `verdict(isVirtual, sources, hasGamepadButtons, hasStickAxes)` →
  `ACCEPTED`, `REJECTED_VIRTUAL`, `REJECTED_NOT_GAMEPAD_SOURCE` or
  `REJECTED_NO_GAMEPAD_INPUTS`. A device is accepted only when it is real,
  declares a gamepad/joystick source class, and exposes at least one gamepad
  key code or stick axis. The keyboard class is never consulted.

`ControllerInput.kt` now:

- `refresh()` iterates every device, asks `hasGamepadButtons()` (an
  `InputDevice.hasKeys(*ControllerProfile.GAMEPAD_KEYCODES).any { it }`
  probe) and `hasJoystickAxes()` (`getMotionRange(MotionEvent.AXIS_X)` or
  `AXIS_Y`), and accepts the first device whose verdict is `ACCEPTED`.
- Logs one `DebugChannel.log(...)` line per candidate device, naming the
  device, its id, `sources=0x...`, `gamepadKeys=...`, `stickAxes=...` and
  the verdict, e.g.:

  ```
  controller scan: 'ProtoArc XK04' id=12 sources=0x1000311 gamepadKeys=false stickAxes=false -> REJECTED_NO_GAMEPAD_INPUTS
  ```

  `DebugChannel.log(context, message)` echoes the line to logcat under the
  existing `OgaDebugChannel` tag and appends it to
  `Android/data/com.devin.opengameaccess/files/oga-debug/controller.log`,
  so the next on-device report can be pulled and checked against evidence.
- `isGameController()` delegates to `ControllerProfile.sourceIsGamepad`, so
  the source rule lives in one place.
- The combo keyboard route in `handleKeyEvent`
  (`isKeyboardEvent(device) && keyCode in keyboardOnlyKeyCodes`) is
  untouched: a keyboard-class pad's letter keys still reach the keyboard
  handler, while its gamepad button codes stay on the pad path.

### Note on the recorded XK04 mask

The card record and `docs/design/touch-controls-keyboard-combo.md` give the
XK04 profile as sources `0x01000301`, "KEYBOARD | DPAD | JOYSTICK". Measured
against the platform constants (`javap` on `android-36/android.jar`:
`SOURCE_KEYBOARD = 0x101`, `SOURCE_DPAD = 0x201`, `SOURCE_JOYSTICK =
0x01000010`), the complete KEYBOARD|DPAD|JOYSTICK mask would be `0x01000311`;
`0x01000301` does not carry the `0x10` joystick class bit and is rejected
by the source-class test as well as by the capability test. The host test
pins the exact recorded profile (`0x01000301`, no gamepad buttons, no axes)
as required, and also pins the keys-only `0x01000311` profile as
not-a-controller, so the capability rule itself is proved independently of
that mask. The new controller.log line prints each device's real sources, so
the next phone report settles the actual mask.

## Verification

- `bash scripts/android-controller-input-test.sh` — **PASS (17 checks)**:
  - host tests compile `ControllerProfile.kt` with kotlinc 1.9.24 and run
    on the JVM: **11 checks, 0 failures**. Includes the two required
    profiles: XK04 (`sources 0x01000301`, no gamepad buttons, no axes) is
    **not** a controller; a pad WITH the keyboard class plus gamepad
    buttons/axes (`0x01000311` and `0x501`) **is** a controller. Also pins
    the keys-only `0x01000311` keyboard, a plain keyboard `0x101`, a plain
    gamepad `0x401`, a gamepad source with no inputs, and a virtual device.
  - wiring gate: `refresh()` no longer excludes keyboard-class devices,
    decides through `ControllerProfile`, probes gamepad buttons and axes,
    logs the candidate via `DebugChannel.log` with sources and verdict;
    `DebugChannel.log` writes `controller.log`; combo route intact.
  - mutation pass (all detected): keyboard class blanket-excludes a real
    pad, keys-only keyboard accepted, plain keyboard accepted, virtual
    device accepted, `refresh()` stops calling `ControllerProfile`, log line
    dropped, button probe dropped, axis probe dropped.
- `OGA_ROOT=/home/devin/oga-touch bash scripts/android-compose-launcher-test.sh`
  — **PASS (110 checks) plus mutation suite PASS**. Section 16 adds six
  checks: furniture composed only under `if (!anyRunning)`, and one per DS /
  Genesis / PS1 / PS2 / N64 branch asserting the pad groups are inside
  `if (!controllerConnected)` and the reader/speech/state/quit groups sit
  outside it. Negative controls added for the furniture gate and each of
  the five branches; all fail as required.
- `bash scripts/android-keyboard-check.sh /home/devin/oga-touch` — **PASS**
  (refresh filter pin updated to the capability rule; control mutation
  re-adding the keyboard exclusion is detected).
- `OGA_TEST_JOBS=6 bash scripts/adapter-tests.sh` — **exit 0, 20 suites**
  (log `/home/devin/cleanup-adapter-tests.log`).
- `python3 scripts/path-check.py` — PASS (59 scripts).
- `bash scripts/check-shell-syntax.sh` — 269 checked, 0 broken.
- `python3 scripts/test-strength-check.py` — PASS (20 host suites at floor).

## Local Android build

- `bash scripts/android-build-local.sh`: **BUILD SUCCESSFUL in 11m 40s**,
  step 8 APK gates all passed (log `/home/devin/cleanup-build.log`).
- APK: `/home/devin/frontend/app/build/outputs/apk/gitHubProd/debug/app-gitHub-prod-debug.apk`
  (114,795,614 bytes; MD5 `61f673d6a4f61a7ae96e0ecfdd6ef7a5`; SHA-256
  `c83f94f58fabdc613dc415b0d8c7bb9d8a954bcebb68ba19b773b9854637008c`).
- APK content assertion: `ControllerProfile`, the `controller scan:` log
  string and `hasGamepadButtons` are present in the dex classes.
- Handoff copy (not installed; Sarah installs after Devin's go):
  `/home/devin/oga-touch-handoff/app-gitHub-prod-debug-game-screen-cleanup.apk`
  (same SHA-256).
- Signed with the same local Android Debug cert as the earlier local builds
  (SHA-256 `7e499a5413db6f62c5905b4df95fd6118d8209fa4686f4a4c945ada933df10e0`).

## What could not be verified without the device

- That the pad Devin uses declares the keyboard class and therefore needed
  the capability rule. The code now accepts it if it exposes gamepad buttons
  or axes; the `controller.log` lines from the next on-device run will name
  each device's real sources and verdict.
- The XK04's recorded `0x01000301` mask against the real `dumpsys` output
  (see the note above).
- On-device visuals: the running screen's swipe order without the launcher
  furniture, and the pad groups disappearing on DS / Genesis / PS1 / PS2 /
  N64 with a controller connected.
- Whether the DS bottom-screen `DsTouchGroup` should also hide for a
  controller: it was left in place because it is the DS touchscreen tap
  group, not the on-screen pad.
