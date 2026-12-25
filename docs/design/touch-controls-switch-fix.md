# Touch controls switch not findable: fix report (2026-12-25)

## What Devin reported

After a fresh install of the touch-controls build at 01:36 CT, he found no
switch to turn the new touch controls on.

## Root cause: two launcher icons, both called "Open Game Access"

The switch itself was in the build all along: `SettingsScreen.kt` renders a
"Touch controls" heading and a `Switch` labelled "Touch controls", wired to
`TouchControls.setEnabled` and persisted as `touch_controls_enabled`.

The defect was ABOVE the switch. The merged manifest carried TWO launcher
activities with the SAME label:

- `me.magnum.melonds.dev/com.devin.opengameaccess.MainActivity` — the OGA
  launcher; its **Settings** screen is the one with the Touch controls switch.
- `me.magnum.melonds.dev/me.magnum.melonds.ui.romlist.RomListActivity` — the
  upstream melonDS ROM list, which the overlay had given the same label
  (`@string/oga_app_name` = "Open Game Access"). Its **Settings** is the
  upstream melonDS settings screen and has NO OGA switches.

Proven on the phone (read-only `adb`): the installed package at 01:36 was
`me.magnum.melonds.dev` and `cmd package query-activities -a MAIN -c LAUNCHER`
returned TWO activities, one `RomListActivity` and one `MainActivity`; a bare
launcher resolve returned `ResolverActivity` (ambiguous). A blind player
opening the wrong "Open Game Access" icon lands in the ROM list, opens its
Settings, and hears none of the OGA switches — exactly "there is no toggle".

## The fix

1. **One launcher entry** (`scripts/android-apply-overlay.sh`, new step 3a):
   strip the `MAIN`/`LAUNCHER` intent-filter from the upstream
   `RomListActivity`, by anchor with asserts (the block must exist exactly
   once, the filter must be the MAIN one, and exactly one LAUNCHER category
   must remain), idempotent (a second run prints "already not a launcher
   entry" and changes nothing). Proven locally: first run strips it; md5 of
   the manifest is identical after a second run; the manifest now has exactly
   one `android.intent.category.LAUNCHER`, on our MainActivity.
2. **Touch controls is the first section of Settings**, right after Back and
   before Core — so the switch is not under three other sections in a long
   scroll.
3. **The overlay's conditions are announced, not silent** (`LauncherScreen.kt`):
   - A connected controller still hides the overlay, and the connection line
     now says so: "Controller connected: <name>. Touch controls hidden."
     and on disconnect, "Controller disconnected. Touch controls shown."
   - The game-screen element (the read-first stop, also the "Where am I"
     target) now carries the touch state in its description: "Touch controls
     on." while the overlay is shown, "Touch controls hidden while a
     controller is connected.", and "Touch controls on, shown once a game
     starts." at the idle launcher.
   - Settings' Touch controls description now states: "If a physical
     controller is connected while a game is running, the touch controls are
     hidden, and the game screen says so."

## Exact screen-reader path to the switch

1. Open the single **Open Game Access** icon (now the OGA launcher).
2. Swipe to the **Settings** button (first button after the "Open Game Access"
   heading and the "Load a ... game." line) and activate it.
3. Settings opens. The **first section after Back** is the "Touch controls"
   heading, then the "Touch controls" switch (off). Double-tap it; you hear
   "Touch controls on."
4. Back → start a game → the overlay appears while the game runs. The
   "Game screen" element reads "Touch controls on."; if a physical controller
   is connected, the connection is announced and the description reads
   "Touch controls hidden while a controller is connected."

## Tests

- `scripts/android-touch-pads-test.sh`: 81 checks, all pass, including new
  gates for the single launcher entry, the first-section placement, the
  Settings controller note, and the controller-connection announcement —
  each with a mutation that was required to fail.
- `scripts/android-sandfly-test.sh`: 66 checks, PASS.
- `scripts/android-compose-launcher-test.sh`: PASS.
- Full local Android build: see commit message / build log (BUILD SUCCESSFUL);
  the merged manifest in the built APK has exactly one LAUNCHER activity.
