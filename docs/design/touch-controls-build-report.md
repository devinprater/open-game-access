# Touch controls and SandFly speech: build and handoff report

Status: build and handoff card (card 6) for branch
`touch-controls-sandfly`. Date: 2026-12-24. Design authority: Devin's
`CONTROLS.md` from the handoff folder (`/home/devin/oga-touch-handoff/`).

The branch carries the whole accessible touch-controls scheme for the OGA
Android app and the SandFly speech channel, in six commits on top of
`e7762e0`:

- `805402a` foundation: Touch controls setting, per-game movement mapping
  hook, three-zone overlay skeleton, PSP analog stick path.
- `38ad2b9` + `3e3646b` the two pads: threshold-fired swipes, TalkBack
  diagonals, diamond face swipes and finger-count taps, Start/Select on
  the left pad's new touches.
- `7a3ffca` shoulders: 2/3-finger horizontal swipes for L/R and L2/R2,
  swipe-and-hold latch for L/R released by the same swipe, shared latch
  state.
- `c60fffe` separator: full-height edge-to-edge spoken strip with the
  status line, width presets in Settings, double-tap game options menu,
  latch announcements.
- `abadbef` SandFly speech: both AIDL interfaces, SPEAK permission and
  package query, SpeechCoalescer, bind queue, TTS fallback, Settings >
  Speech voice choice, routing in AccessibilitySpeech.
- This card adds only this report and a status-line update to
  `docs/design/touch-controls.md` (documentation only; the built and tested
  sources are the five touch-controls commits' code unchanged).

## What was built

The screen splits into three zones while a game runs, the Settings switch
"Touch controls" is on, and no physical controller is connected:

- Left pad (direct touch, no semantics): swipe up/left/down/right presses
  that direction on the 24 dp threshold; diagonals decompose into their two
  cardinals (45° ± 22.5°), the TalkBack way; swipe-and-hold holds the
  direction; a 2-finger tap is Start and a 3-finger tap is Select, counted
  as NEW touches in the 100 ms landing window, so a held movement finger
  does not change the count. Left-pad 1-finger and 4-finger taps remain
  open slots and fire nothing. The pad drives the D-pad or the analog stick
  per game: Dissidia and N64 default to analog, every other game to D-pad,
  and the game options menu can override that per game.
- Right pad (direct touch, no semantics): swipes follow the physical
  diamond (down = A, right = B, up = Y, left = X); finger-count taps are
  1 = A, 2 = B, 3 = Y, 4 = X, counted in the same 100 ms window and
  resolving when the window closes or every finger lifts. A swipe or tap
  that stays down holds the button (Pokémon's hold-B-to-run); a quick
  flick keeps a 60 ms minimum pulse so the game cannot miss it.
- Either pad: a 2-finger horizontal swipe is L (left) or R (right), a
  3-finger horizontal swipe is L2 or R2; staying down past the 250 ms
  dwell latches L or R, lifting leaves it held, and the same swipe again
  from either pad releases it. L2/R2 never latch. A multi-finger move
  cancels its tap batch so it can never also fire a face button or
  Start/Select.
- Middle separator (the one screen-reader-native element, not direct
  touch): full screen height edge to edge, width from a 48/56/64 dp
  Settings preset ("Separator width", default 56). It is a Button-role
  clickable element with a polite live region. Its content description
  is the status line: "Touch controls separator.", movement mode
  ("Movement: D-pad." / "Movement: analog."), latch wording ("L held.",
  "R held.", "L and R held.") and "Double tap for options." Latch changes
  are spoken as they happen through the app's speech path. Its
  double-tap (or activate) opens the spoken "Game options" screen:
  Back to game, per-game movement pad override (D-pad / analog stick /
  use game default), App settings; every change is announced through the
  bridge and a live region. No adjustment gestures exist on the play
  surface: width is changed only in Settings.
- Speech: Settings > Speech chooses "Android text to speech" (default)
  or "SandFly". SandFly speaks through its bound AIDL service (tries the
  current `io.github.aaron_gh.sandfly` action first, falls back to the
  deprecated `fyi.quin.backtalk` one), rate/pitch/volume 1.0, mirrored
  client rate budget (burst 5, 1 per 1035 ms) in SpeechCoalescer, bind
  queue of 32, and falls back to the existing screen-reader live-region /
  TextToSpeech path on bind failure, timeout, disconnect, or a throwing
  `speak()`.

## Build evidence

Local build on the Legion WSL (Ubuntu-24.04, JDK 21, Android SDK 36.0.0):

- `bash scripts/android-build-local.sh` from `/home/devin/oga-touch`:
  BUILD SUCCESSFUL in 10m 36s (76 tasks, 9 executed).
- APK: `/home/devin/frontend/app/build/outputs/apk/gitHubProd/debug/app-gitHub-prod-debug.apk`,
  114,755,401 bytes.
- The build script's step 8 gates (mirroring `.github/workflows/android-apk.yml`)
  all passed: GB/GBA reader set (oga_bootstrap.lua, mgba_compat.lua, gb.lua,
  gba.lua, pokemon.lua), both NES reader sets, no game data or vendored
  emulator source in the tree.
- APK verification by hand (build-tools 36.0.0 dexdump / aapt2 / apksigner):
  - classes11.dex and classes19.dex carry both AIDL stubs
    (`fyi/quin/backtalk/speech/ISpeechControl` and
    `io/github/aaron_gh/sandfly/speech/ISpeechControl`, Stub and Proxy).
  - classes11.dex carries `SandFlySpeech`, `SpeechCoalescer`,
    `SpeechSettings`, and 16 `AccessibilitySpeech` members.
  - classes14.dex and classes16.dex carry `TouchPadRecognizer` (with Mode,
    Config, Role, Batch, Pointer), `TouchShoulderLatch`, `TouchControls`,
    `TouchControlsOverlayKt`, `GameOptionsScreenKt`, `ControllerInput` touch
    types.
  - Literals present: "Touch controls separator.", "Double tap for
    options.", "Speech voice:", `touch_separator_width`,
    `touch_controls_enabled`, `touch_movement.`.
  - Manifest: permission `io.github.aaron_gh.sandfly.permission.SPEAK` and a
    `<queries>` entry for `io.github.aaron_gh.sandfly`.

## Test evidence

- `OGA_TEST_JOBS=6 bash scripts/adapter-tests.sh`: exit 0, all 18 suites
  green, no failures. Per suite:
  - dbz-adapter-test.sh: 68 passed, 0 failed
  - dbzar-adapter-test.sh: 440 checks, 0 failed
  - dbztt-adapter-test.sh: 261 checks, 0 failed
  - gba-adapter-test.sh: ALL PASS
  - dissidia-adapter-test.sh: ALL DISSIDIA ADAPTER TESTS PASSED
  - dissidia012-adapter-test.sh: 2954 passed, 0 failed
  - dq9-adapter-test.sh: 68 passed, 0 failed
  - mku-adapter-test.sh: 199 passed, 0 failed
  - khbbs-adapter-test.sh: 556 passed, 0 failed
  - alttp-adapter-test.sh: 150 passed, 0 failed
  - mkt-adapter-test.sh: PASS (148 checks)
  - cc-adapter-test.sh: 266 checks, 0 failed
  - stadium-adapter-test.sh: 118 passed, 0 failed
  - ct-adapter-test.sh: 281 passed, 0 failed
  - osk-echo-test.sh: all pass
  - android-compose-launcher-test.sh: PASS (103 checks), every rule proved
    by mutation
  - android-touch-pads-test.sh: 225 host assertions, 72 gate checks, 27
    behavioural/static mutations detected
  - android-sandfly-test.sh: 66 gate checks, 67 host assertions, 21 mutations
    detected
- `python3 scripts/path-check.py`: PASS, 59 CI-reachable scripts.
- `bash scripts/check-shell-syntax.sh`: 267 tracked scripts checked, 0
  broken.

## Spec sanity check against CONTROLS.md

- Threshold-fired swipes: yes, 24 dp from landing, fired in `onMove`, not
  on lift (TouchPadRecognizer.kt `crossThreshold`).
- TalkBack diagonals: yes, `directionsFor` returns both cardinals inside
  45° ± 22.5°, pressed together.
- Face buttons: diamond swipes (down A, right B, up Y, left X) and
  finger-count taps (1 A, 2 B, 3 Y, 4 X) both present; 5+ fingers fire
  nothing.
- Multi-finger shoulders with latch: yes, 2-finger L/R, 3-finger L2/R2 from
  either pad, L/R latch past the 250 ms dwell and release on the same
  swipe; shared TouchShoulderLatch drives the status line.
- Left-pad Start/Select counting new touches: yes, 2-finger Start,
  3-finger Select over the landing batch; a held movement finger has
  already left the batch at the threshold, and tests cover Start while a
  direction or latched R is held.
- Full-height spoken separator with status line and options menu: yes,
  `fillMaxHeight()` in the root Row beside the two `weight(1f)` pads,
  status description as above, double-tap opens GameOptionsScreen, Back
  leaves options first.
- No adjustment gestures on the play surface: yes, the strip answers only
  the click/activate; width is three Settings presets (48/56/64 dp) and
  the enum is the whole range.
- Known limits carried from the card notes: L2/R2 map to game buttons only
  on PS1/PS2 (PSP and the older consoles have no L2/R2 in their pad
  tables, so a 3-finger swipe fires nothing there); the options menu covers
  only the per-game movement override today; 1-finger and 4-finger
  left-pad taps are open slots by design.

## Signing and install

- The locally built APK is signed with the debug keystore on this machine:
  `CN=Android Debug, O=Android, C=US`, SHA-256
  `7e499a5413db6f62c5905b4df95fd6118d8209fa4686f4a4c945ada933df10e0`.
- CI builds (`.github/workflows/android-apk.yml`, `assembleGitHubProdDebug`
  on a fresh ubuntu runner) sign with that runner's own fresh debug keystore,
  so every CI build has a different signing certificate. The certificate on
  the app currently on the phone was not checked (the phone was not touched
  for this card).
- If the certificate does not match the installed app, Android will refuse an
  in-place update and installing this build will need uninstall + fresh
  install first, which wipes the app's internal settings (including the new
  Touch controls switch, speech voice and separator width, which reset to
  off / Android TTS / standard). That is Devin's call; nothing was installed
  or uninstalled for this card.
- The touch controls switch defaults OFF. To try the new scheme after
  installing: Settings > Touch controls on, then start a game. Speech voice
  is in Settings > Speech.

## What could not be verified without a hand on the glass

- Anything on the actual device: installing and launching this APK.
- Live SandFly integration: the bind to SandFly's AIDL service, the SPEAK
  permission grant, SandFly's "Let other apps speak" Allow prompt, and
  actual spoken output through SandFly. SandFly never confirms a line was
  spoken, so logs can only say "sent".
- SandFly's AIDL method order against the installed SandFly binary (checked
  against aaron-gh/SandFly source files only).
- Screen-reader behaviour on the play surface: whether TalkBack/SandFly
  treats the pads as direct-touch and leaves raw pointers to the app as
  intended, focus order on entering a game, whether the separator is an
  easy double-tap target at each of the 48/56/64 dp presets, and whether
  the spoken status line is read in time.
- Gesture feel and timing: the 24 dp threshold, 100 ms landing window,
  250 ms dwell/latch, 60 ms minimum pulse and 8 ms tick are engineering
  starting values and may need tuning against real fingers.
- Hold-B-to-run, two-hand direction-plus-button specials, double-tap dash
  and other field-evaluation cases from the handoff notes.
- The Android state machine in `SandFlySpeech.kt` is compiled and statically
  gated only; the host tests cover the pure coalescer and bind queue.
- No live adapter echo or gameplay input check on a device: the touch sink
  calls the same ControllerInput/session methods as physical input and is
  wired the same way, but that is a static claim until a game responds to a
  touch press on the phone.

## Repo state

- Branch `touch-controls-sandfly` pushed to origin; not merged to main.
- `origin/main` had advanced beyond this branch's base `e7762e0` since the
  clone (dbztt commits `36b3265`, `6eb37b3`, `3f2bd9f`, later a `v0.6.10`
  release). No merge was attempted; a merge to main will need to carry both.
- `.github/workflows/android-apk.yml` runs on pushes to `main` (path-filtered)
  and tags, so pushing this branch did not trigger CI; the local build above
  is the build evidence.

## Addendum (2026-12-25): the switch was unfindable after install

Devin's first hands-on report: no switch to turn touch controls on. The switch
was in this build; the merged manifest carried TWO launcher activities with the
same label ("Open Game Access"), and the upstream ROM list's icon opened a
Settings with none of OGA's switches. Fixed on the branch: the overlay strips
the upstream LAUNCHER entry (one icon), Touch controls is now the first
section of Settings, and a connected controller that hides the overlay is
announced. Full root cause, evidence and the screen-reader path:
docs/design/touch-controls-switch-fix.md.
