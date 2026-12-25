# Touch controls card 7: SandFly direct touch and landscape

Date: 2026-12-25. Branch: `touch-controls-sandfly` (on top of `838fb94`).
Build + report only; nothing was installed on the phone.

## What was wrong

The two pads were direct-touch surfaces (no semantics, raw Compose pointer
events), but under SandFly the screen reader consumed single-finger swipes and
multi-finger gestures as explore-by-touch before the app's pointer layer saw
them. The touch layer never claimed direct touch / passthrough from SandFly,
so the pads received no raw swipes in game.

## What changed

- `DirectTouchClient.kt` (new, native-overlay accessibility package) binds
  SandFly's `IDirectTouch` service (`io.github.aaron_gh.sandfly.action.DIRECT_TOUCH`,
  falling back to deprecated `fyi.quin.backtalk.action.DIRECT_TOUCH`), keeps
  one process `Binder`, and sends `requestAreas(client, areas, emptyArray())`
  with the pad rectangles. It re-sends on `onServiceConnected`, rebinds after
  a disconnect / throwing call while a request is pending, and calls
  `reset(client)` + `unbindService` when the overlay is disposed.
- Both `IDirectTouch.aidl` files copied verbatim into `app/src/main/aidl/`
  (`io.github.aaron_gh.sandfly.directtouch` and
  `fyi.quin.backtalk.directtouch`), same five oneway methods in the same order.
- `TouchControlsOverlay.kt` measures ONLY the two pad boxes in screen pixels
  (`onGloballyPositioned` + `boundsInWindow()` + `getLocationOnScreen`) and
  calls `DirectTouchClient.claim` for those two rectangles. The middle
  separator strip is deliberately excluded and stays a normal accessibility
  widget (double-tap opens the game options menu).
- `LauncherScreen.kt` requests `SCREEN_ORIENTATION_SENSOR_LANDSCAPE` while
  touch controls are active in a game (switch on, game running, no controller
  connected) and restores the Activity's previous `requestedOrientation` when
  the overlay goes away.
- Manifest: `io.github.aaron_gh.sandfly.permission.DIRECT_TOUCH` added to the
  repo manifest and, idempotently with assert anchors, to
  `scripts/android-apply-overlay.sh` section 3b. The SandFly `<queries>`
  entry already existed.
- `scripts/android-direct-touch-test.py` + `.sh` added to
  `scripts/adapter-tests.sh`: 25 static checks and 15 in-memory mutations, all
  passing. Existing `android-touch-pads-test.sh` (83 checks) and
  `android-sandfly-test.sh` (66 checks) still pass.
- `docs/design/touch-controls.md` gained the Card 7 section and the
  `setSpeechBridge` note.

## Build evidence

Local build on the Legion WSL (Ubuntu-24.04, JDK 21, Android SDK 37):

- `bash scripts/android-build-local.sh`: BUILD SUCCESSFUL, all step 8 APK
  gates passed (one launcher entry, Game Boy / GBA reader set, both NES
  reader sets, no game data in the tree).
- APK: `/home/devin/frontend/app/build/outputs/apk/gitHubProd/debug/app-gitHub-prod-debug.apk`
  (114,755,257 bytes; MD5 `cdf051d169848f100171a26e612b04b7`; SHA-256
  `0b6893580ca6c360fa5fd266fa3b75e3d15a2951256f4af9c3acdcacac658a60`).
- APK content assertions (aapt2 / unzip + strings):
  - permissions include `io.github.aaron_gh.sandfly.permission.SPEAK` and
    `io.github.aaron_gh.sandfly.permission.DIRECT_TOUCH`.
  - one launchable activity: `com.devin.opengameaccess.MainActivity`.
  - `DirectTouchClient` and `OgaDirectTouch` in `classes11.dex`.
  - new `io/github/aaron_gh/sandfly/directtouch/IDirectTouch` in
    `classes11.dex` and `classes19.dex`; legacy
    `fyi/quin/backtalk/directtouch/IDirectTouch` in `classes11.dex` and
    `classes20.dex`.
  - `TouchControlsOverlay` in `classes14.dex`.

## Installing and trying it

- APK copy for install:
  `/home/devin/oga-touch-handoff/app-gitHub-prod-debug-direct-touch.apk`.
- Signed with the same local Android Debug cert as the earlier local builds
  (SHA-256 `7e499a5413db6f62c5905b4df95fd6118d8209fa4686f4a4c945ada933df10e0`);
  if the phone's installed build has a different certificate, uninstall +
  fresh install is required and wipes app settings (touch controls switch
  resets off).
- After install: Settings > Touch controls on, then start a game. With SandFly
  running and OGA in front, SandFly should announce "Direct touch on" when the
  touch overlay appears and the screen should rotate to landscape.
- SandFly's Touch > Direct touch must be on for Open Game Access. SandFly
  turns it on for OGA the first time it sees the manifest declaration; the
  player can switch it off there at any time, and nothing in the app
  overrides that.
- Speech voice is still Android TTS by default; choose SandFly in Settings >
  Speech if wanted (not changed by this card).

## Loose thread: `No implementation found ... AccessibilityScript.setSpeechBridge`

Harmless and by design in this build. `AccessibilityScript` is the old
PokeScript-shaped object whose own native methods are not linked (the DS host
is the shared pokecore host behind `DsAccessibilityScript`). Its
`initialize()` calls `registerSpeechBridge`, which catches
`UnsatisfiedLinkError` and logs that line, then logs "speech bridge ready"
because the Kotlin `AccessibilitySpeech` bridge exists. The bridge actually
reaches the DS host via `DsAccessibilityScript.setSpeechBridge` -> JNI
`Java_me_magnum_melonds_accessibility_DsAccessibilityScript_setDsSpeechBridge`
in `DsSessionJNI.cpp`. No code change made.

## What could not be verified without a hand on the glass

- The live bind to the installed SandFly and whether the installed SandFly
  version's `IDirectTouch` matches the aaron-gh/SandFly master AIDL (checked
  against source only).
- Whether SandFly's direct touch is enabled for OGA on the device and whether
  raw single- and multi-finger gestures now land on the pads; whether the
  separator remains explorable and its double-tap still opens the options
  menu.
- The landscape rotation on the phone, restoration on exit, and layout/feel
  after rotation.
- The legacy Backtalk action fallback (SandFly 0.7 and earlier).
