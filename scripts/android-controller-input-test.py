#!/usr/bin/env python3
"""Controller detection: the profile host tests and the refresh() wiring.

Finding 3 of the game-screen cleanup card. The on-screen pads never hid for
Devin even on PSP, where the branch gate exists, because refresh() rejected
any device declaring the keyboard class:

    .filter { it.isGameController() && !it.isKeyboard() }

That exclusion was meant for the ProtoArc XK04 (a keyboard that also declares
the joystick class, keys only), but it also rejects a REAL pad whose
descriptor carries a keyboard HID interface for media/system keys. The rule
must discriminate on what the device can do — gamepad key codes or joystick
motion ranges — not on the keyboard class alone.

Two kinds of proof:

  1. BEHAVIOUR of ControllerProfile.kt, compiled with a real Kotlin compiler
     (1.9.24, the same version the Android build uses) and run on the JVM.
     Pins the XK04 profile (sources 0x01000301, no gamepad buttons, no axes)
     as not-a-controller AND a pad profile WITH the keyboard class plus
     gamepad buttons/axes as a controller.
  2. WIRING of ControllerInput.kt: refresh() decides through
     ControllerProfile, asks each device for gamepad buttons (hasKeys) and
     stick axes (getMotionRange AXIS_X/AXIS_Y), and logs a DebugChannel line
     naming each candidate, its sources and the verdict. It must no longer
     exclude keyboard-class devices.

Then the mutation pass: each mutant breaks one rule in a temp copy and the
host tests or wiring gate MUST fail. Per the skill's rule, a mutation asserts
its pattern applied and the file hash changed.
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

PROFILE = "app/src/main/java/com/devin/opengameaccess/ControllerProfile.kt"
CONTROLLER = "app/src/main/java/com/devin/opengameaccess/ControllerInput.kt"
DEBUG_CHANNEL = "app/src/main/java/com/devin/opengameaccess/DebugChannel.kt"
TEST_SRC = "scripts/controller-input-host-test/ControllerInputHostTest.kt"

for rel in (CONTROLLER, DEBUG_CHANNEL, TEST_SRC):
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
    src = re.sub(r"/\*.*?\*/", "", src, flags=re.S)
    src = re.sub(r"(?m)//[^\n]*$", "", src)
    return src


def sha(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def body_of(src, signature):
    """The body of one object member: from its signature line to the next
    line that is exactly four spaces and a closing brace."""
    lines = src.splitlines()
    for i, line in enumerate(lines):
        if signature in line:
            out = [line]
            for nxt in lines[i + 1:]:
                out.append(nxt)
                if nxt == "    }":
                    return "\n".join(out)
            return "\n".join(out)
    return ""


# ---- 0. sanity on the production files --------------------------------------

profile_src = None
if not os.path.exists(PROFILE):
    check("ControllerProfile.kt exists (pure Kotlin, host-testable)", False, "file is missing")
else:
    profile_src = open(PROFILE, encoding="utf-8").read()
    check(
        "ControllerProfile.kt stays free of Android imports (host-testable)",
        "import android." not in profile_src and "import androidx." not in profile_src,
    )

controller_raw = open(CONTROLLER, encoding="utf-8").read()
controller = strip_comments(controller_raw)

refresh = body_of(controller, "private fun refresh()")

# ---- 1. wiring: refresh() decides on capability, not the keyboard class ----

check(
    "refresh() no longer excludes keyboard-class devices",
    "!it.isKeyboard()" not in refresh
    and "isKeyboard()" not in refresh,
    "the !isKeyboard() exclusion is still in refresh()",
)
check(
    "refresh() decides through ControllerProfile",
    "ControllerProfile.isController(" in refresh or "ControllerProfile.verdict(" in refresh,
    "refresh() does not call ControllerProfile",
)
check(
    "refresh() asks each device for gamepad buttons (hasKeys over the gamepad keycodes)",
    "hasGamepadButtons()" in refresh
    and "private fun InputDevice.hasGamepadButtons()" in controller
    and "hasKeys(*ControllerProfile.GAMEPAD_KEYCODES)" in controller,
    "the gamepad-button capability probe is missing",
)
check(
    "refresh() asks each device for stick axes (AXIS_X / AXIS_Y motion ranges)",
    "hasJoystickAxes()" in refresh
    and "private fun InputDevice.hasJoystickAxes()" in controller
    and "getMotionRange(MotionEvent.AXIS_X)" in controller
    and "getMotionRange(MotionEvent.AXIS_Y)" in controller,
    "the joystick-axis capability probe is missing",
)
check(
    "refresh() logs each candidate device, its sources and why it was accepted or rejected",
    "DebugChannel.log(" in refresh
    and "Integer.toHexString(device.sources)" in refresh
    and "verdict" in refresh,
    "the DebugChannel log line naming the candidate, its sources and verdict is missing",
)
check(
    "DebugChannel.log writes the line to a pullable file and logcat",
    "fun log(" in open(DEBUG_CHANNEL, encoding="utf-8").read()
    and 'File(dir(context), "controller.log")' in open(DEBUG_CHANNEL, encoding="utf-8").read(),
    "DebugChannel has no log() helper or it does not write controller.log",
)
check(
    "the combo keyboard route in handleKeyEvent is untouched",
    "if (isKeyboardEvent(event.device) && event.keyCode in keyboardOnlyKeyCodes) {" in controller,
    "a real pad or the XK04 keyboard lost its routing",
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


def compile_and_run(kotlinc, profile_path, workdir):
    jar = os.path.join(workdir, "controller-profile-test.jar")
    cmd = [kotlinc, profile_path, os.path.join(ROOT, TEST_SRC),
           "-include-runtime", "-d", jar]
    proc = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if proc.returncode != 0:
        return False, "compile failed:\n" + proc.stdout[-2000:]
    if not os.path.exists(jar):
        return False, "no jar produced by kotlinc"
    run = subprocess.run(["java", "-jar", jar], stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT, text=True)
    return run.returncode == 0, run.stdout


kotlinc = find_kotlinc()
if kotlinc is None:
    kotlinc = fetch_kotlinc()
if kotlinc is None:
    print("!! UNRUN: no Kotlin compiler (not on PATH, OGA_KOTLINC unset, fetch failed)")
    print("!! refusing to report a pass without running the host tests")
    sys.exit(1)

print("kotlinc: %s" % kotlinc)
tmp = tempfile.mkdtemp(prefix="oga-controller-profile-")
try:
    if profile_src is None:
        print("FAIL host tests cannot run: ControllerProfile.kt is missing")
        fails.append("host tests")
    else:
        ok, out = compile_and_run(kotlinc, PROFILE, tmp)
        print(out.strip())
        if not ok:
            print("FAIL host tests did not pass")
            fails.append("host tests")
        else:
            check("host tests pass (behaviour of ControllerProfile.kt)", True)

        # ---- 3. mutation pass: behaviour -----------------------------------

        def mutate_and_expect_failure(name, old, new):
            src = open(PROFILE, encoding="utf-8").read()
            count = src.count(old)
            if count != 1:
                print("!! mutation %s: pattern matched %d times, expected 1" % (name, count))
                fails.append("mutation " + name)
                return
            mutated = src.replace(old, new)
            workdir = tempfile.mkdtemp(prefix="cip-mut-", dir=tmp)
            path = os.path.join(workdir, "ControllerProfile.kt")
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
            check("mutation detected: %s" % name, detected,
                  "mutant still passed" if not detected else "")
            if detected:
                for line in out_m.splitlines():
                    if line.startswith("FAIL "):
                        print("       caught by: %s" % line)
                        break

        # Discriminating on the keyboard class again must fail the real-pad test.
        mutate_and_expect_failure(
            "keyboard class blanket-excludes a real pad",
            "        else -> Verdict.ACCEPTED",
            "        (sources and SOURCE_KEYBOARD) == SOURCE_KEYBOARD -> Verdict.REJECTED_NO_GAMEPAD_INPUTS\n"
            "        else -> Verdict.ACCEPTED",
        )
        # Dropping the capability test must let the keys-only XK04 through.
        mutate_and_expect_failure(
            "keys-only keyboard accepted (gamepad-input test dropped)",
            "!(hasGamepadButtons || hasStickAxes) -> Verdict.REJECTED_NO_GAMEPAD_INPUTS",
            "false -> Verdict.REJECTED_NO_GAMEPAD_INPUTS",
        )
        # Dropping the source test must accept a plain keyboard.
        mutate_and_expect_failure(
            "plain keyboard accepted (source-class test dropped)",
            "!sourceIsGamepad(sources) -> Verdict.REJECTED_NOT_GAMEPAD_SOURCE",
            "false -> Verdict.REJECTED_NOT_GAMEPAD_SOURCE",
        )
        # Virtual devices must stay out.
        mutate_and_expect_failure(
            "virtual device accepted (virtual check dropped)",
            "isVirtual -> Verdict.REJECTED_VIRTUAL",
            "false -> Verdict.REJECTED_VIRTUAL",
        )

    # ---- 4. mutation pass: wiring -------------------------------------------

    def mutate_wiring(name, old, new, expect_check):
        """Apply one exact replacement to a temp ControllerInput.kt and require
        the named wiring check to fail (re-run the check function on the copy)."""
        src = controller_raw
        count = src.count(old)
        if count != 1:
            print("!! wiring mutation %s: pattern matched %d times, expected 1" % (name, count))
            fails.append("wiring mutation " + name)
            return
        mutated = src.replace(old, new)
        workdir = tempfile.mkdtemp(prefix="cip-wire-", dir=tmp)
        path = os.path.join(workdir, "ControllerInput.kt")
        with open(path, "w", encoding="utf-8") as f:
            f.write(mutated)
        before = hashlib.sha256(src.encode("utf-8")).hexdigest()
        if before == sha(path):
            print("!! wiring mutation %s did not change the file" % name)
            fails.append("wiring mutation " + name)
            return
        m_raw = open(path, encoding="utf-8").read()
        m_code = strip_comments(m_raw)
        m_refresh = body_of(m_code, "private fun refresh()")
        m_profile = open(PROFILE, encoding="utf-8").read() if os.path.exists(PROFILE) else ""
        ok_flag = expect_check(m_refresh, m_code, m_profile)
        check("wiring mutation detected: %s" % name, not ok_flag,
              "mutant still passed the wiring gate" if ok_flag else "")

    def has_verdict_call(refresh_body, code, _profile):
        return "ControllerProfile.isController(" in refresh_body or "ControllerProfile.verdict(" in refresh_body

    def logs_candidate(refresh_body, code, _profile):
        return ("DebugChannel.log(" in refresh_body
                and "Integer.toHexString(device.sources)" in refresh_body
                and "verdict" in refresh_body)

    def has_button_probe(refresh_body, code, _profile):
        return ("hasGamepadButtons()" in refresh_body
                and "hasKeys(*ControllerProfile.GAMEPAD_KEYCODES)" in code)

    def has_axis_probe(refresh_body, code, _profile):
        return ("hasJoystickAxes()" in refresh_body
                and "getMotionRange(MotionEvent.AXIS_X)" in code
                and "getMotionRange(MotionEvent.AXIS_Y)" in code)

    mutate_wiring(
        "refresh() stops calling ControllerProfile",
        "ControllerProfile.verdict(",
        "ControllerProfile.verdictRemoved(",
        has_verdict_call,
    )
    mutate_wiring(
        "candidate log line dropped from refresh()",
        "DebugChannel.log(",
        "DebugChannel.removed(",
        logs_candidate,
    )
    mutate_wiring(
        "gamepad-button capability probe dropped",
        "hasKeys(*ControllerProfile.GAMEPAD_KEYCODES).any { it }",
        "false",
        has_button_probe,
    )
    mutate_wiring(
        "stick-axis capability probe dropped",
        "getMotionRange(MotionEvent.AXIS_X) != null",
        "false",
        has_axis_probe,
    )
finally:
    shutil.rmtree(tmp, ignore_errors=True)

print()
if fails:
    print("FAIL: the controller detection rules are broken:")
    for f in fails:
        print("  - %s" % f)
    sys.exit(1)
print("PASS: controller detection is capability-based and the profile tests hold (%d checks)." % checks)
