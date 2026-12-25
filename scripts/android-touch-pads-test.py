#!/usr/bin/env python3
"""Touch controls cards 2–3: the two direct-touch pads, shoulders, Start/Select.

Two kinds of proof, because the pads have two failure surfaces a compiler
cannot see:

  1. BEHAVIOUR of TouchPadRecognizer.kt. The file is pure Kotlin on
     purpose; this script compiles it with a real Kotlin compiler (1.9.24,
     the same version the app's kotlin-android plugin uses) plus the host
     test beside it, and runs the test on the JVM with synthetic pointer
     events and a fake clock. Threshold fire, held swipes, diagonal
     decomposition, face swipes, finger-count taps 1-4, the landing window,
     the dwell/min-pulse rules, the 2/3-finger shoulder swipes on both
     pads, the L/R latch and release, and Start/Select on new touches
     (including while a direction is held) are all measured there.
  2. WIRING of ui/TouchControlsOverlay.kt. The skeleton's placeholder
     pointer loop must be gone and every TouchPadAction kind (directions,
     face, system, shoulders) must reach TouchControls/ControllerInput —
     a recogniser that produces actions nobody dispatches is silent on
     the phone with a green host test. The shared latch must reach both
     pads and the separator status line.

Then the mutation pass: each mutant breaks one behavioural rule in a temp
copy of the recogniser and the host test MUST fail; a static mutant drops
a dispatch or latch wiring line and the wiring gate MUST fail. Per the
skill's rule, a mutation asserts its pattern applied and the file hash
changed - a sed that matched nothing would otherwise read as "gate cannot
catch this".

Finding the compiler: OGA_KOTLINC, then `kotlinc` on PATH, then the cache
this script fills (~/.cache/oga-kotlin, pinned 1.9.24 zip). No checkout
path is hardcoded; a compiler that cannot be found or fetched is an
error, never a quiet pass.
"""
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request
import zipfile

KOTLIN_VERSION = "1.9.24"

ROOT = os.environ.get("OGA_ROOT", os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
if len(sys.argv) > 1:
    ROOT = sys.argv[1]
os.chdir(ROOT)

RECOGNIZER = "app/src/main/java/com/devin/opengameaccess/TouchPadRecognizer.kt"
TOUCH_CONTROLS = "app/src/main/java/com/devin/opengameaccess/TouchControls.kt"
OVERLAY = "app/src/main/java/com/devin/opengameaccess/ui/TouchControlsOverlay.kt"
LAUNCHER = "app/src/main/java/com/devin/opengameaccess/ui/LauncherScreen.kt"
SETTINGS = "app/src/main/java/com/devin/opengameaccess/ui/SettingsScreen.kt"
GAME_OPTIONS = "app/src/main/java/com/devin/opengameaccess/ui/GameOptionsScreen.kt"
ACTIVITY = "app/src/main/java/com/devin/opengameaccess/MainActivity.kt"
OVERLAY_REL = "scripts/android-apply-overlay.sh"
TEST_SRC = "scripts/touch-pads-host-test/TouchPadsHostTest.kt"
HINT = "app/src/main/java/com/devin/opengameaccess/DirectTouchHint.kt"

for rel in (RECOGNIZER, HINT, TOUCH_CONTROLS, OVERLAY, LAUNCHER, SETTINGS, GAME_OPTIONS, ACTIVITY, TEST_SRC):
    if not os.path.exists(rel):
        print("!! %s is missing; refusing to report a pass" % rel)
        sys.exit(1)

fails = []
checks = 0


def check(name, ok, detail=""):
    global checks
    checks += 1
    if ok:
        print("ok   %s" % name)
    else:
        fails.append(name)
        print("FAIL %s%s" % (name, (" — " + detail) if detail else ""))


def strip_comments(src):
    """Remove // line comments and /* */ block comments so prose about a
    defect can never trip a check (the repo has been bitten by that twice)."""
    src = re.sub(r"/\*.*?\*/", "", src, flags=re.S)
    src = re.sub(r"//[^\n]*", "", src)
    return src


def sha(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


# ---- 1. static wiring gate --------------------------------------------------

def wiring_checks(raw):
    """Every check the overlay must satisfy. Returned as an ordered dict so
    the real file (all pass) and the mutants (some fail) run the SAME gate."""
    s = strip_comments(raw)
    return {
        "overlay builds a MOVEMENT recogniser":
            "TouchPadRecognizer.Mode.MOVEMENT" in s,
        "overlay builds a FACE recogniser":
            "TouchPadRecognizer.Mode.FACE" in s,
        "overlay feeds pointer down/move/up to the recogniser":
            all(tok in s for tok in ("recognizer.onDown(", "recognizer.onMove(", "recognizer.onUp(")),
        "overlay ticks the recogniser clock":
            "recognizer.tick(" in s,
        "overlay cancels held touches when disposed":
            "recognizer.cancel(" in s,
        "the skeleton's placeholder pointer loop is gone":
            "awaitPointerEvent()" not in s.replace(" ", ""),
        "movement directions dispatch to TouchControls.pressMovement":
            s.count("TouchControls.pressMovement(") >= 2
            and "PressDirection" in s and "ReleaseDirection" in s,
        "face actions dispatch to ControllerInput.touchFace":
            s.count("ControllerInput.touchFace(") >= 2
            and "PressFace" in s and "ReleaseFace" in s,
        "system buttons dispatch to ControllerInput.touchButton":
            s.count("ControllerInput.touchButton(") >= 2
            and "PressSystem" in s and "ReleaseSystem" in s,
        "shoulder actions dispatch to ControllerInput.touchButton on both pads":
            s.count("ControllerInput.touchButton(") >= 4
            and s.count("action.shoulder.toTouchButton()") >= 4
            and "PressShoulder" in s and "ReleaseShoulder" in s,
        "all four shoulder mappings reach their own buttons":
            all(t in s for t in (
                "TouchPadShoulder.L -> ControllerInput.TouchButton.L",
                "TouchPadShoulder.R -> ControllerInput.TouchButton.R",
                "TouchPadShoulder.L2 -> ControllerInput.TouchButton.L2",
                "TouchPadShoulder.R2 -> ControllerInput.TouchButton.R2",
            )),
        "both pads share one shoulder latch":
            "val shoulderLatch = remember { TouchShoulderLatch() }" in s
            and s.count("shoulderLatch = shoulderLatch") >= 3,
        "latch state is surfaced on the separator status line":
            "TouchShoulderLatch.statusText" in s
            and "latchLine" in s
            and "append(latchLine)" in s,
        "swipe threshold is derived from dp, not a raw pixel guess":
            re.search(r"with\s*\(\s*LocalDensity\.current\s*\)\s*\{\s*24\.dp\.toPx\(\)\s*\}", s)
            is not None,
        "quick flick floor and speed are derived from dp and passed to both pads":
            re.search(r"with\s*\(\s*LocalDensity\.current\s*\)\s*\{\s*8\.dp\.toPx\(\)\s*\}", s)
            is not None
            and re.search(r"with\s*\(\s*LocalDensity\.current\s*\)\s*\{\s*300\.dp\.toPx\(\)\s*\}\s*/\s*1000f", s)
            is not None
            and s.count("flickMinDistancePx = flickMinDistancePx") >= 2
            and s.count("flickVelocityPxPerMs = flickVelocityPxPerMs") >= 2,
        "the recogniser's up event carries the lift position for flick detection":
            "recognizer.onUp(id, time, change.position.x, change.position.y)" in s,
        "overlay takes the per-game movement mapping":
            "movementInput: TouchControls.MovementInput" in s and s.count("movementInput") >= 2,
        "latch changes are announced from the separator status line":
            "TouchShoulderLatch.announcementText(" in s
            and "if (line.isNotEmpty()) latestOnAnnounce.value(line)" in s
            and "onAnnounce: (String) -> Unit" in s,
    }


def separator_slice(raw):
    """The separator Box alone, between its own markers, comments stripped."""
    a = raw.find("// Middle separator")
    b = raw.find("// Right pad")
    if a < 0 or b < 0 or b <= a:
        return ""
    return strip_comments(raw[a:b])


def separator_checks(raw):
    """Card 4's separator contract, returned as an ordered dict so the real
    file and its mutants run the SAME gate."""
    s = separator_slice(raw)
    whole = strip_comments(raw)
    return {
        "separator spans the full screen height edge to edge":
            "fillMaxHeight()" in s
            and "Row(modifier = modifier.fillMaxSize())" in whole,
        "separator width comes from a 48-64 dp preset, not a hardcoded dp":
            "separatorWidth.widthDp.dp" in s
            and re.search(r"\.width\(\s*\d+\.dp\s*\)", s) is None,
        "separator is one clickable spoken element that opens options":
            ".clickable(onClick = onOpenOptions)" in s
            and "role = Role.Button" in s
            and "contentDescription = buildString" in s,
        "separator description is the status line: mode, latch, and the double-tap hint":
            all(tok in s for tok in (
                "Touch controls separator. ",
                "if (status.isNotEmpty()) append(status)",
                "if (latchLine.isNotEmpty()) append(latchLine)",
                "Double tap for options.",
            )),
        "separator is a polite live region (status changes are spoken)":
            "liveRegion = LiveRegionMode.Polite" in s,
        "no adjustment gestures on the play surface or the separator":
            not any(tok in s for tok in (
                "pointerInput", "detectDragGestures", "draggable", "swipeable",
                "detectTapGestures", "awaitPointerEvent",
            )),
    }


def activity_checks(raw):
    s = strip_comments(raw)
    return {
        "separator double-tap opens the game options menu, not Settings":
            "onOpenTouchOptions = { showGameOptions = true }" in s
            and "GameOptionsScreen(" in s
            and "onOpenTouchOptions = { showSettings = true }" not in s,
        "system Back leaves the game options menu before the other screens":
            "BackHandler(enabled = showSettings || showGames || showGameOptions)" in s
            and "showGameOptions -> showGameOptions = false" in s,
        "game options announcements go through the app's speech bridge":
            "announce = { text -> announceLine(text, true) }" in s,
        "separator width preset changes are persisted from Settings":
            "TouchControls.setSeparatorWidth(context, width)" in s
            and "onSeparatorWidthChanged = { width ->" in s,
    }


def game_options_checks(raw):
    s = strip_comments(raw)
    return {
        "game options screen is a titled spoken screen with a way back":
            'text = "Game options"' in s
            and "onClick = { onBack() }" in s
            and "heading()" in s
            and 'Text("Back to game"' in s,
        "options screen writes the game's movement override through the hook":
            "TouchControls.setMovementOverride(context, game!!.id, option)" in s
            and "TouchControls.setMovementOverride(context, game!!.id, null)" in s
            and "TouchControls.movementOverride(" in s
            and "TouchControls.defaultMovementInput(" in s,
        "options screen offers every movement mapping and use game default":
            "TouchControls.MovementInput.values()" in s
            and 'Text("Use game default"' in s,
        "options screen speaks every change (bridge plus live region)":
            "fun changed(line: String)" in s
            and "announce(line)" in s
            and "liveRegion = LiveRegionMode.Polite" in s
            and 'changed("Movement pad for $gameName: $label.")' in s,
        "options screen says so honestly when the game has no per-game options":
            "This game has no per-game options yet." in s,
    }


def launcher_touch_state_checks(raw):
    """The overlay's conditions must be discoverable, not silent: a
    connected controller hides the overlay, and the player is told.
    Checked on the RAW source: the file's "*/*" extension literal contains
    "/*", which unbalances the shared comment stripper and would eat this
    description (measured: the tokens vanished only after stripping)."""
    s = raw
    return {
        "a connected controller hides the overlay AND says so":
            "val hidesTouch = touchControlsEnabled && anyRunning" in s
            and "Controller connected: $controllerName. Touch controls hidden." in s
            and "Controller disconnected. Touch controls shown." in s,
        "game screen description states touch controls on, hidden, or pending a game":
            '" Touch controls hidden while a controller is connected."' in s
            and '" Touch controls on."' in s
            and '" Touch controls on, shown once a game starts."' in s,
    }


def single_launcher_checks(raw):
    """The overlay must leave ONE launcher entry: the upstream ROM list's
    LAUNCHER filter shares our label, so two identical icons appeared and the
    blind player who opened the wrong one found a Settings with no switch."""
    o = raw
    return {
        "overlay strips the upstream ROM list's LAUNCHER entry (one icon, one Settings)":
            "RomListActivity" in o
            and "removed the upstream ROM list's LAUNCHER intent-filter" in o
            and "expected exactly one LAUNCHER activity left (ours)" in o
            and "upstream ROM list is already not a launcher entry" in o,
        "overlay keeps our MainActivity as the launcher entry":
            "com.devin.opengameaccess.MainActivity" in o
            and "android.intent.category.LAUNCHER" in o,
    }


def launcher_gate_checks():
    """Both places that verify the built APK must carry the one-launcher gate
    (the skill's rule: fix every copy of a gate; a CI gate and a local gate
    that differ are two different programs)."""
    files = {
        "scripts/android-build-local.sh": "",
        ".github/workflows/android-apk.yml": "",
    }
    for rel in list(files):
        if os.path.exists(rel):
            files[rel] = open(rel, encoding="utf-8").read()
    return {
        "%s checks the built APK has exactly one launcher activity" % rel:
            "launchable-activity:" in text
            and "com.devin.opengameaccess.MainActivity" in text
            and 'AAPT2=$(ls "$ANDROID_HOME"/build-tools/*/aapt2' in text
            for rel, text in files.items()
    }


def settings_checks(raw):
    s = strip_comments(raw)
    return {
        "Touch controls is the first section of Settings, before Core":
            s.count('text = "Touch controls",') >= 2
            and s.index('text = "Touch controls",') < s.index('text = "Core",'),
        "Settings says a connected controller hides the touch controls":
            '"If a physical controller is connected while a game is " +' in s
            and '"running, the touch controls are hidden, and the game " +' in s
            and '"screen says so.",' in s,
        "separator width presets live in Settings, never on the play surface":
            "TouchControls.SeparatorWidth.values()" in s
            and "onSeparatorWidthChanged(preset)" in s
            and 'changed("Separator width: $label.")' in s,
        "each width preset names its selected state for the screen reader":
            'contentDescription =\n                            "Separator width, $label" + if (isSelected) ", selected." else "."' in s,
    }


def width_preset_checks(raw):
    """The SeparatorWidth enum itself: the three presets, each inside 48-64 dp."""
    s = strip_comments(raw)
    m = re.search(r"enum class SeparatorWidth\(val widthDp: Int\)\s*\{(.*?)\}", s, re.S)
    if not m:
        return {"SeparatorWidth presets exist": False}
    values = [int(v) for v in re.findall(r"\(\s*(\d+)\s*\)", m.group(1))]
    return {
        "SeparatorWidth has the three presets 48, 56, 64 dp":
            values == [48, 56, 64],
        "every SeparatorWidth preset is inside 48-64 dp":
            len(values) > 0 and all(48 <= v <= 64 for v in values),
    }


overlay_raw = open(OVERLAY, encoding="utf-8").read()
launcher_src = strip_comments(open(LAUNCHER, encoding="utf-8").read())
launcher_raw = open(LAUNCHER, encoding="utf-8").read()
recognizer_src = strip_comments(open(RECOGNIZER, encoding="utf-8").read())

for name, ok in wiring_checks(overlay_raw).items():
    check(name, ok)
for name, ok in separator_checks(overlay_raw).items():
    check(name, ok)

touch_controls_raw = open(TOUCH_CONTROLS, encoding="utf-8").read()
settings_raw = open(SETTINGS, encoding="utf-8").read()
game_options_raw = open(GAME_OPTIONS, encoding="utf-8").read()
activity_raw = open(ACTIVITY, encoding="utf-8").read()

for name, ok in width_preset_checks(touch_controls_raw).items():
    check(name, ok)
for name, ok in settings_checks(settings_raw).items():
    check(name, ok)
for name, ok in launcher_touch_state_checks(launcher_raw).items():
    check(name, ok)
overlay_script_raw = ""
if os.path.exists(OVERLAY_REL):
    overlay_script_raw = open(OVERLAY_REL, encoding="utf-8").read()
for name, ok in single_launcher_checks(overlay_script_raw).items():
    check(name, ok)
for name, ok in launcher_gate_checks().items():
    check(name, ok)
for name, ok in game_options_checks(game_options_raw).items():
    check(name, ok)
for name, ok in activity_checks(activity_raw).items():
    check(name, ok)
check(
    "launcher passes the separator width preset and the speech callback to the overlay",
    "separatorWidth = touchSeparatorWidth" in launcher_src
    and "onAnnounce = { line -> say(line) }" in launcher_src
    and "TouchControls.separatorWidth(context)" in launcher_src
    and "val touchSeparatorWidth = remember(" in launcher_src,
)

check(
    "launcher resolves the movement mapping and passes it to the overlay",
    "TouchControls.movementInput(" in launcher_src and "movementInput =" in launcher_src,
)
hint_src = strip_comments(open(HINT, encoding="utf-8").read())
check(
    "recogniser stays free of Android imports (host-testable)",
    "import android." not in recognizer_src and "import androidx." not in recognizer_src,
)
check(
    "direct-touch hint stays free of Android imports (host-testable)",
    "import android." not in hint_src and "import androidx." not in hint_src,
)


# ---- 2. locate a Kotlin compiler -------------------------------------------

def find_kotlinc():
    env = os.environ.get("OGA_KOTLINC")
    if env and os.path.exists(env):
        return env
    on_path = shutil.which("kotlinc")
    if on_path:
        return on_path
    cache = os.path.join(os.path.expanduser("~"), ".cache", "oga-kotlin")
    for candidate in (
        os.path.join(cache, "kotlinc", "bin", "kotlinc"),
        os.path.join(cache, "kotlinc", "kotlinc", "bin", "kotlinc"),
    ):
        if os.path.exists(candidate):
            return candidate
    return None


def fetch_kotlinc():
    cache = os.path.join(os.path.expanduser("~"), ".cache", "oga-kotlin")
    bin_path = os.path.join(cache, "kotlinc", "bin", "kotlinc")
    if os.path.exists(bin_path):
        return bin_path
    url = (
        "https://github.com/JetBrains/kotlin/releases/download/"
        "v%s/kotlin-compiler-%s.zip" % (KOTLIN_VERSION, KOTLIN_VERSION)
    )
    os.makedirs(cache, exist_ok=True)
    zip_path = os.path.join(cache, "kotlin-compiler-%s.zip" % KOTLIN_VERSION)
    try:
        print("   fetching kotlinc %s (pinned; cached in ~/.cache/oga-kotlin)" % KOTLIN_VERSION)
        urllib.request.urlretrieve(url, zip_path)
        with zipfile.ZipFile(zip_path) as z:
            z.extractall(cache)
    except Exception as exc:  # noqa: BLE001 — report the real reason, never pass
        print("!! could not fetch Kotlin compiler: %s" % exc)
        return None
    return bin_path if os.path.exists(bin_path) else None


def compile_and_run(kotlinc, recognizer_path, workdir):
    jar = os.path.join(workdir, "touch-pads-test.jar")
    cmd = [kotlinc, recognizer_path, os.path.join(ROOT, HINT), os.path.join(ROOT, TEST_SRC),
           "-include-runtime", "-d", jar]
    proc = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if proc.returncode != 0:
        return False, "compile failed:\n" + proc.stdout[-2000:]
    if not os.path.exists(jar):
        return False, "no jar produced by kotlinc"
    run = subprocess.run(["java", "-jar", jar], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    return run.returncode == 0, run.stdout


kotlinc = find_kotlinc()
if kotlinc is None:
    kotlinc = fetch_kotlinc()
if kotlinc is None:
    print("!! UNRUN: no Kotlin compiler (not on PATH, OGA_KOTLINC unset, fetch failed)")
    print("!! refusing to report a pass without running the host tests")
    sys.exit(1)

print("kotlinc: %s" % kotlinc)
tmp = tempfile.mkdtemp(prefix="oga-touch-pads-")
try:
    ok, out = compile_and_run(kotlinc, RECOGNIZER, tmp)
    print(out.strip())
    if not ok:
        print("FAIL host tests did not pass")
        fails.append("host tests")
    else:
        check("host tests pass (behaviour of TouchPadRecognizer.kt)", True)

    # ---- 3. mutation pass: behaviour -------------------------------------

    def mutate_and_expect_failure(name, old, new):
        """Apply one exact replacement to a temp copy and require the host
        test to fail. Asserts the pattern matched exactly once and the hash
        changed: a mutation that does not apply proves nothing."""
        src = open(RECOGNIZER, encoding="utf-8").read()
        count = src.count(old)
        if count != 1:
            print("!! mutation %s: pattern matched %d times, expected 1" % (name, count))
            fails.append("mutation " + name)
            return
        mutated = src.replace(old, new)
        workdir = tempfile.mkdtemp(prefix="ota-mut-", dir=tmp)
        path = os.path.join(workdir, "TouchPadRecognizer.kt")
        with open(path, "w", encoding="utf-8") as f:
            f.write(mutated)
        before = hashlib.sha256(src.encode("utf-8")).hexdigest()
        after = sha(path)
        if before == after:
            print("!! mutation %s did not change the file" % name)
            fails.append("mutation " + name)
            return
        ok_m, out_m = compile_and_run(kotlinc, path, workdir)
        detected = not ok_m
        check("mutation detected: %s" % name, detected, "mutant still passed" if not detected else "")
        if detected:
            for line in out_m.splitlines():
                if line.startswith("FAIL "):
                    print("       caught by: %s" % line)
                    break

    mutate_and_expect_failure(
        "swipe threshold fire disabled",
        "if (distanceSq >= config.swipeThresholdPx * config.swipeThresholdPx) return true",
        "if (false) return true",
    )
    mutate_and_expect_failure(
        "quick flick speed check disabled",
        "if (jump / sampleDt >= config.flickVelocityPxPerMs) return true",
        "if (false) return true",
    )
    mutate_and_expect_failure(
        "flick lift position ignored",
        "if (p.role == Role.TAP_MEMBER && !x.isNaN() && !y.isNaN()) {",
        "if (false && !x.isNaN() && !y.isNaN()) {",
    )
    mutate_and_expect_failure(
        "diagonals no longer decompose",
        "return if (minor >= major * config.diagonalRatio) {",
        "return if (false) {",
    )
    mutate_and_expect_failure(
        "landing window collapsed to zero (staggered fingers never join a tap)",
        "if (b != null && !b.resolved && !b.cancelled && timeMs - b.startTime <= config.landingWindowMs) {",
        "if (b != null && !b.resolved && !b.cancelled && timeMs - b.startTime <= 0L) {",
    )
    mutate_and_expect_failure(
        "minimum pulse removed",
        "token.releaseAt = maxOf(liftTime, token.pressTime + config.minPulseMs)",
        "token.releaseAt = liftTime",
    )
    mutate_and_expect_failure(
        "4-finger tap mapped to the wrong face",
        "4 -> TouchPadFace.WEST // X",
        "4 -> TouchPadFace.SOUTH // X",
    )
    mutate_and_expect_failure(
        "3-finger left tap maps to Start instead of Select",
        "3 -> TouchPadSystemButton.SELECT",
        "3 -> TouchPadSystemButton.START",
    )
    mutate_and_expect_failure(
        "dwell threshold removed (everything reads as HOLD)",
        "kind = if (duration >= config.holdDwellMs) TouchPadGestureKind.HOLD",
        "kind = if (true) TouchPadGestureKind.HOLD",
    )
    mutate_and_expect_failure(
        "2-finger shoulder directions swapped (left is R, right is L)",
        "2 -> if (right) TouchPadShoulder.R else TouchPadShoulder.L",
        "2 -> if (right) TouchPadShoulder.L else TouchPadShoulder.R",
    )
    mutate_and_expect_failure(
        "3-finger swipe maps to L/R instead of L2/R2",
        "3 -> if (right) TouchPadShoulder.R2 else TouchPadShoulder.L2",
        "3 -> if (right) TouchPadShoulder.R else TouchPadShoulder.L",
    )
    mutate_and_expect_failure(
        "shoulder latch never engages at the dwell",
        "if (timeMs >= t.pressTime + config.holdDwellMs) {",
        "if (false) {",
    )
    mutate_and_expect_failure(
        "unlatch swipe does not release the latched shoulder",
        "actions.add(TouchPadAction.ReleaseShoulder(shoulder))",
        "Unit",
    )
    mutate_and_expect_failure(
        "shoulder swipe leaves its batch live so it resolves as a tap",
        "        b.cancelled = true\n        if (batch === b) batch = null\n        val latchable = shoulder == TouchPadShoulder.L || shoulder == TouchPadShoulder.R",
        "        b.cancelled = false\n        val latchable = shoulder == TouchPadShoulder.L || shoulder == TouchPadShoulder.R",
    )
    mutate_and_expect_failure(
        "L2/R2 are allowed to latch like L/R",
        "if (shoulder != TouchPadShoulder.L && shoulder != TouchPadShoulder.R) continue",
        "if (false) continue",
    )

    # ---- 4. mutation pass: static wiring gate ---------------------------

    def static_mutant(name, old, new):
        """Break one dispatch line in a temp copy of the overlay and require
        the SAME wiring gate to fail on it."""
        src = open(OVERLAY, encoding="utf-8").read()
        if src.count(old) != 1:
            print("!! static mutation %s: pattern matched %d times, expected 1" % (name, src.count(old)))
            fails.append("static mutation " + name)
            return
        mutated = src.replace(old, new)
        gate = wiring_checks(mutated)
        detected = not all(gate.values())
        caught = [k for k, v in gate.items() if not v]
        check("static mutation detected: %s" % name, detected,
              "overlay gate still passed" if not detected else "")
        if detected:
            print("       caught by: %s" % caught[0])

    static_mutant(
        "recogniser feed removed",
        "recognizer.onDown(id, change.position.x, change.position.y, time)",
        "emptyList()",
    )
    static_mutant(
        "face dispatch removed",
        "ControllerInput.touchFace(action.face.toTouchFace(), pressed = true)",
        "Unit",
    )
    static_mutant(
        "clock tick removed",
        "val actions = recognizer.tick(SystemClock.uptimeMillis())",
        "val actions = emptyList<TouchPadAction>()",
    )
    static_mutant(
        "latch state stopped reaching the separator status line",
        "latchLineState.value = TouchShoulderLatch.statusText(latched)",
        "latchLineState.value = \"\"",
    )
    static_mutant(
        "face pad given its own latch instead of the shared one",
        "            mode = TouchPadRecognizer.Mode.FACE,\n            swipeThresholdPx = swipeThresholdPx,\n            flickMinDistancePx = flickMinDistancePx,\n            flickVelocityPxPerMs = flickVelocityPxPerMs,\n            shoulderLatch = shoulderLatch,",
        "            mode = TouchPadRecognizer.Mode.FACE,\n            swipeThresholdPx = swipeThresholdPx,\n            flickMinDistancePx = flickMinDistancePx,\n            flickVelocityPxPerMs = flickVelocityPxPerMs,\n            shoulderLatch = TouchShoulderLatch(),",
    )
    static_mutant(
        "R2 shoulder mapping disabled",
        "TouchPadShoulder.R2 -> ControllerInput.TouchButton.R2",
        "TouchPadShoulder.R2 -> ControllerInput.TouchButton.R",
    )

    # ---- 5. mutation pass: the separator and options menu (card 4) ------

    def mutate_gate(label, rel, old, new, gate, label_name):
        """Mutate one line in another file and require THAT gate to fail.
        Asserts the pattern matched exactly once and the file hash changed."""
        path = os.path.join(ROOT, rel)
        src = open(path, encoding="utf-8").read()
        count = src.count(old)
        if count != 1:
            print("!! mutation %s: pattern matched %d times in %s, expected 1"
                  % (label, count, rel))
            fails.append("mutation " + label)
            return
        mutated = src.replace(old, new)
        if hashlib.sha256(src.encode("utf-8")).hexdigest() == hashlib.sha256(mutated.encode("utf-8")).hexdigest():
            print("!! mutation %s did not change the file" % label)
            fails.append("mutation " + label)
            return
        result = gate(mutated)
        detected = not all(result.values())
        caught = [k for k, v in result.items() if not v]
        check("%s mutation detected: %s" % (label_name, label), detected,
              "%s gate still passed" % label_name if not detected else "")
        if detected:
            print("       caught by: %s" % caught[0])

    mutate_gate(
        "separator width hardcoded instead of a preset",
        OVERLAY,
        ".width(separatorWidth.widthDp.dp)",
        ".width(56.dp)",
        separator_checks, "separator",
    )
    mutate_gate(
        "separator no longer spans the full height",
        OVERLAY,
        "                .width(separatorWidth.widthDp.dp)\n                .fillMaxHeight()\n                .background(Color(0xFF202020))",
        "                .width(separatorWidth.widthDp.dp)\n                .height(200.dp)\n                .background(Color(0xFF202020))",
        separator_checks, "separator",
    )
    mutate_gate(
        "separator double-tap opens nothing",
        OVERLAY,
        ".clickable(onClick = onOpenOptions)",
        ".clickable(onClick = {})",
        separator_checks, "separator",
    )
    mutate_gate(
        "movement mode dropped from the separator description",
        OVERLAY,
        "if (status.isNotEmpty()) append(status).append(' ')",
        "if (false) append(status).append(' ')",
        separator_checks, "separator",
    )
    mutate_gate(
        "separator stops being a live region",
        OVERLAY,
        "liveRegion = LiveRegionMode.Polite",
        "",
        separator_checks, "separator",
    )
    mutate_gate(
        "an adjustment gesture added to the separator",
        OVERLAY,
        ".clickable(onClick = onOpenOptions)",
        ".pointerInput(Unit) {}\n                .clickable(onClick = onOpenOptions)",
        separator_checks, "separator",
    )
    mutate_gate(
        "latch announcement dropped from the separator",
        OVERLAY,
        "if (line.isNotEmpty()) latestOnAnnounce.value(line)",
        "if (false) latestOnAnnounce.value(line)",
        wiring_checks, "overlay",
    )
    mutate_gate(
        "options menu reverted to the Settings screen",
        ACTIVITY,
        "onOpenTouchOptions = { showGameOptions = true }",
        "onOpenTouchOptions = { showSettings = true }",
        activity_checks, "activity",
    )
    mutate_gate(
        "system Back no longer leaves the game options menu",
        ACTIVITY,
        "showGameOptions -> showGameOptions = false",
        "showGameOptions -> Unit",
        activity_checks, "activity",
    )
    mutate_gate(
        "separator width change not persisted from Settings",
        ACTIVITY,
        "TouchControls.setSeparatorWidth(context, width)",
        "Unit",
        activity_checks, "activity",
    )
    mutate_gate(
        "width preset outside the 48-64 dp rule",
        TOUCH_CONTROLS,
        "WIDE(64)",
        "WIDE(72)",
        width_preset_checks, "width preset",
    )
    mutate_gate(
        "movement override write dropped from the options screen",
        GAME_OPTIONS,
        "TouchControls.setMovementOverride(context, game!!.id, option)",
        "Unit",
        game_options_checks, "game options",
    )
    mutate_gate(
        "movement change no longer spoken from the options screen",
        GAME_OPTIONS,
        'changed("Movement pad for $gameName: $label.")',
        "Unit",
        game_options_checks, "game options",
    )
    mutate_gate(
        "separator width button stops reporting its change",
        SETTINGS,
        "onSeparatorWidthChanged(preset)",
        "Unit",
        settings_checks, "settings",
    )
    mutate_gate(
        "controller connection no longer says the touch controls are hidden",
        LAUNCHER,
        "Controller connected: $controllerName. Touch controls hidden.",
        "Controller connected: $controllerName",
        launcher_touch_state_checks, "launcher touch state",
    )
    mutate_gate(
        "overlay stops stripping the upstream ROM list's launcher entry",
        OVERLAY_REL,
        "removed the upstream ROM list's LAUNCHER intent-filter",
        "left the upstream ROM list as a second launcher entry",
        single_launcher_checks, "single launcher",
    )
    mutate_gate(
        "Touch controls section moved back below Core",
        SETTINGS,
        '        Text(\n            text = "Touch controls",\n            fontSize = 18.sp,',
        '        Text(\n            text = "Moved",\n            fontSize = 18.sp,',
        settings_checks, "settings",
    )
finally:
    shutil.rmtree(tmp, ignore_errors=True)

print()
print("%d checks, %d failure(s)" % (checks, len(fails)))
if fails:
    print("FAILED: " + ", ".join(fails))
    sys.exit(1)
print("PASS")
