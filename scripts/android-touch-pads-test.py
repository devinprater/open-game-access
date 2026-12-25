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
OVERLAY = "app/src/main/java/com/devin/opengameaccess/ui/TouchControlsOverlay.kt"
LAUNCHER = "app/src/main/java/com/devin/opengameaccess/ui/LauncherScreen.kt"
TEST_SRC = "scripts/touch-pads-host-test/TouchPadsHostTest.kt"

for rel in (RECOGNIZER, OVERLAY, LAUNCHER, TEST_SRC):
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
        "overlay takes the per-game movement mapping":
            "movementInput: TouchControls.MovementInput" in s and s.count("movementInput") >= 2,
    }


overlay_raw = open(OVERLAY, encoding="utf-8").read()
launcher_src = strip_comments(open(LAUNCHER, encoding="utf-8").read())
recognizer_src = strip_comments(open(RECOGNIZER, encoding="utf-8").read())

for name, ok in wiring_checks(overlay_raw).items():
    check(name, ok)

check(
    "launcher resolves the movement mapping and passes it to the overlay",
    "TouchControls.movementInput(" in launcher_src and "movementInput =" in launcher_src,
)
check(
    "recogniser stays free of Android imports (host-testable)",
    "import android." not in recognizer_src and "import androidx." not in recognizer_src,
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
    cmd = [kotlinc, recognizer_path, os.path.join(ROOT, TEST_SRC), "-include-runtime", "-d", jar]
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
        "if (dx * dx + dy * dy >= config.swipeThresholdPx * config.swipeThresholdPx) {",
        "if (false) {",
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
        "            mode = TouchPadRecognizer.Mode.FACE,\n            swipeThresholdPx = swipeThresholdPx,\n            shoulderLatch = shoulderLatch,",
        "            mode = TouchPadRecognizer.Mode.FACE,\n            swipeThresholdPx = swipeThresholdPx,\n            shoulderLatch = TouchShoulderLatch(),",
    )
    static_mutant(
        "R2 shoulder mapping disabled",
        "TouchPadShoulder.R2 -> ControllerInput.TouchButton.R2",
        "TouchPadShoulder.R2 -> ControllerInput.TouchButton.R",
    )
finally:
    shutil.rmtree(tmp, ignore_errors=True)

print()
print("%d checks, %d failure(s)" % (checks, len(fails)))
if fails:
    print("FAILED: " + ", ".join(fails))
    sys.exit(1)
print("PASS")
