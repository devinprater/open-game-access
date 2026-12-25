# Touch controls card 8: quick flicks and a spoken direct-touch hint

Date: 2026-12-25. Branch: `touch-controls-sandfly` (on top of `5690838`).
Build + report only; nothing was installed on the phone.

## What Devin reported

From the main chat, 2026-12-25 15:44 CT, on the separator-actions build
(direct-touch `503c69b` + separator-actions `5690838`):

> "after manually enabling direct touch for Open game access in Sandfly
> settings, not sure I should have to do that or not, it mostly works. I have
> to swipe a long swipe, not just a quick flick like in Sandfly."

Two fixes, both tuning/guidance rather than a repair of direct touch itself.

## Fix 1 — quick flick recognition

`TouchPadRecognizer` (`app/src/main/java/com/devin/opengameaccess/TouchPadRecognizer.kt`):

- New `Config.flickMinDistancePx` (8 dp, Android touch slop) and
  `Config.flickVelocityPxPerMs` (300 dp/s). `TouchControlsOverlay` derives
  both from `LocalDensity` (`8.dp.toPx()`, `300.dp.toPx() / 1000f`) and
  passes them to both pads.
- `crossesSwipe()` fires a swipe when either the existing 24 dp travel
  threshold is reached at any speed, or the finger has travelled at least
  the 8 dp flick floor at 300 dp/s or faster. Speed is measured both per
  recent sample (so a fast finish after a slow start counts) and over the
  whole stroke (so a coalesced move counts).
- `onUp()` now takes the lift coordinates (`x`, `y`, defaults `NaN` so host
  callers stay source-compatible) and runs the same check before a tap batch
  resolves, so a flick whose move events coalesced into the lift still fires.
  The Compose pointer loop passes `change.position` on up.
- Swipe-and-hold, the 24 dp slow-swipe threshold, fingers-count taps
  (1–4 on the face pad, 2/3-finger Start/Select on the movement pad),
  diagonals, the landing window, the 60 ms minimum pulse and the hold dwell
  are unchanged. Slow small movements stay taps.

Benchmark reference: SandFly's own `Swipe.java`
(`aaron-gh/SandFly` master) starts tracking after `ViewConfiguration` touch
slop and reads a swipe by distance/speed; the 8 dp floor matches touch slop
and 300 dp/s captures a short flick without turning small jittery taps into
swipes.

## Fix 2 — speak once when direct touch is not reaching the pads

`DirectTouchClient` can only send its claim: SandFly's `IDirectTouch` is
oneway and never reports whether the claim was accepted or whether direct
touch is enabled for Open Game Access. When direct touch is off, SandFly
consumes every touch as explore-by-touch and the pads receive no pointer
events at all, so silence is the only available signal.

- New pure-Kotlin `DirectTouchHint.kt`
  (`app/src/main/java/com/devin/opengameaccess/DirectTouchHint.kt`), free of
  Android imports and host-tested. States: `IDLE`, `ARMED`, `SEEN`,
  `SPOKEN`.
- `TouchControlsOverlay` arms it when the overlay appears and
  `AccessibilityManager.isTouchExplorationEnabled` is true, then checks it
  on a 250 ms coroutine tick. If it is still armed after 5 seconds
  (`DirectTouchHint.DEFAULT_DELAY_MS = 5000`), it speaks once through the
  existing `onAnnounce` speech channel (SandFly speech when allowed, Android
  TTS fallback):
  "Direct touch for Open Game Access is not on. Turn it on for Open Game
  Access in SandFly settings to use the touch pads."
- The first raw pointer event on either pad proves direct touch is working
  and disarms the hint for the overlay session (`onPadTouch` from both
  `TouchPadSurface` pointer loops). The hint never fires twice in one
  session. With touch exploration off there is no reader taking touch, so
  the hint is spent immediately and nothing is said.

## Verification

- `scripts/android-touch-pads-test.sh`: host tests 252 assertions (new quick
  flick, slow small drag, slow-start flick, lift-detected flick, face flick
  vs tap, diagonal flick, held flick, five `DirectTouchHint` checks) and
  88 static/mutation checks (new flick wiring checks plus mutants disabling
  the flick speed check, ignoring the lift position and disabling the 24 dp
  threshold). PASS.
- `scripts/android-direct-touch-test.sh`: 45 checks, new overlay checks for
  the hint watchdog and pad-touch disarm plus three new mutations (hint not
  spoken, pad touch no longer disarms, touch-exploration check ignored).
  PASS.
- `scripts/android-separator-actions-test.sh`: 16 + 53 checks, PASS
  (regression check on the overlay the hint code touched).
- `OGA_TEST_JOBS=6 bash scripts/adapter-tests.sh`: exit 0, all suites
  PASS (log `/home/devin/card8-adapter-tests.log`).
- `python3 scripts/path-check.py`: PASS (59 CI-reachable scripts).
- Local Android build: `bash scripts/android-build-local.sh`, BUILD
  SUCCESSFUL in 7m 57s, all step 8 APK gates passed.
  - APK: `/home/devin/frontend/app/build/outputs/apk/gitHubProd/debug/app-gitHub-prod-debug.apk`
    (114,755,562 bytes; MD5 `68b136c1d8d20b98c92d4216228ec53b`; SHA-256
    `9d04b8d36db58831cae2de64711e6072680e81367d25985f670d3771a4fad374`).
  - APK content assertions: `DirectTouchHint`, the hint literal, `HINT_TEXT`,
    `flickVelocityPxPerMs`, `crossesSwipe`, `onPadTouch` present in dex
    (classes14/16); permissions include `DIRECT_TOUCH` and `SPEAK`.
- APK copy for install:
  `/home/devin/oga-touch-handoff/app-gitHub-prod-debug-flick-hint.apk`.

## Installing and trying it

- Signed with the same local Android Debug cert as the earlier local builds
  (SHA-256 `7e499a5413db6f62c5905b4df95fd6118d8209fa4686f4a4c945ada933df10e0`);
  if the phone's installed build has a different certificate, uninstall +
  fresh install is required and wipes app settings (touch controls switch
  resets off).
- After install: Settings > Touch controls on, start a game.
  - A quick short flick on a pad should fire its direction/button, like a
    SandFly swipe; swipe-and-hold should still hold; taps unchanged.
  - With direct touch off for Open Game Access in SandFly settings and a game
    running, after about 5 seconds without any raw pad event the app should
    speak the hint once. Turning direct touch on should make pad touches work
    and silence the hint for that session.

## What could not be verified without a hand on the glass

- The actual feel of the 8 dp / 300 dp/s flick against SandFly's own flick on
  Devin's phone; thresholds are derived from SandFly's source and host-tested
  with synthetic events only.
- Whether a coalesced flick's lift position arrives as expected through
  SandFly's passthrough region in Compose on the device.
- That the 5-second silent-pad hint does not false-fire when direct touch is
  already on and the player simply has not touched a pad yet. This is the
  fundamental tradeoff of detecting absence of touch events; the hint is
  once per overlay session and is disarmed by the first pad touch.
- The spoken hint through SandFly's speech channel vs Android TTS fallback
  on the device.
