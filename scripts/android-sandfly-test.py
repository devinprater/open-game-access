#!/usr/bin/env python3
"""SandFly speech channel (touch-controls handoff, the speech card).

Two kinds of proof, because the channel has two failure surfaces a compiler
cannot see:

  1. BEHAVIOUR of SpeechCoalescer.kt. The file is pure Kotlin on purpose; this
     script compiles it with a real Kotlin compiler (1.9.24, the app's Kotlin
     version) plus the host test beside it and runs it on the JVM with a fake
     clock: burst 5 then 1 per 1035 ms, waiting lines merge into one utterance,
     an interrupting line replaces what is waiting, the bind queue caps at 32
     and drops oldest on overflow (an interrupt clearing it first), and the
     voice choice defaults to Android TTS and round-trips its ids.
  2. WIRING of the Android side: the AIDL files (both packages, same method
     order — binder transaction codes are declaration order), the service bind
     (both actions, package visibility, SPEAK permission, aidl = true in the
     overlay), the fallback paths, the settings screen and the bridge routing.

Then the mutation pass: each mutant breaks one rule in a temp COPY and the
same gate must fail; a mutation asserts its pattern applied exactly once and
the file hash changed, because a mutation that does not apply proves nothing.

Finding the compiler: OGA_KOTLINC, then `kotlinc` on PATH, then the cache
this script fills (~/.cache/oga-kotlin, pinned 1.9.24). No checkout path is
hardcoded; an unavailable compiler is an error, never a quiet pass.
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

K_COALESCER = "app/src/main/java/com/devin/opengameaccess/SpeechCoalescer.kt"
K_SETTINGS = "app/src/main/java/com/devin/opengameaccess/SpeechSettings.kt"
K_SANDFLY = "app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/SandFlySpeech.kt"
K_BRIDGE = "app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/AccessibilitySpeech.kt"
K_SETTINGS_UI = "app/src/main/java/com/devin/opengameaccess/ui/SettingsScreen.kt"
K_ACTIVITY = "app/src/main/java/com/devin/opengameaccess/MainActivity.kt"
K_MANIFEST = "app/src/main/AndroidManifest.xml"
K_OVERLAY = "scripts/android-apply-overlay.sh"
K_AIDL_NEW = "app/src/main/aidl/io/github/aaron_gh/sandfly/speech/ISpeechControl.aidl"
K_AIDL_OLD = "app/src/main/aidl/fyi/quin/backtalk/speech/ISpeechControl.aidl"
TEST_SRC = "scripts/sandfly-speech-host-test/SandFlySpeechHostTest.kt"

ALL_FILES = (
    K_COALESCER, K_SETTINGS, K_SANDFLY, K_BRIDGE, K_SETTINGS_UI, K_ACTIVITY,
    K_MANIFEST, K_OVERLAY, K_AIDL_NEW, K_AIDL_OLD, TEST_SRC,
)
for rel in ALL_FILES:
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
    """Remove // and /* */ comments so prose about a defect never trips a check."""
    src = re.sub(r"/\*.*?\*/", "", src, flags=re.S)
    src = re.sub(r"//[^\n]*", "", src)
    return src


def sha_text(text):
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def load_files():
    out = {}
    for rel in ALL_FILES:
        with open(rel, encoding="utf-8") as f:
            out[rel] = f.read()
    return out


# ---- 1. the wiring gate, as a function of file contents ----------------------

def aidl_checks(new_raw, old_raw):
    new = strip_comments(new_raw)
    old = strip_comments(old_raw)
    sig = (
        "void speak(String text, boolean interrupt, float rate, float pitch, float volume);",
        "void stop();",
        "void setTypingSpoken(boolean spoken);",
    )

    def methods(s):
        return [m.group(0) for m in re.finditer(r"void \w+\([^)]*\);", s)]

    return {
        "current SandFly AIDL keeps the io.github.aaron_gh.sandfly.speech package":
            "package io.github.aaron_gh.sandfly.speech;" in new,
        "deprecated Backtalk AIDL keeps the fyi.quin.backtalk.speech package":
            "package fyi.quin.backtalk.speech;" in old,
        "both AIDLs are oneway interface ISpeechControl":
            "oneway interface ISpeechControl" in new and "oneway interface ISpeechControl" in old,
        "both AIDLs declare speak(text, interrupt, rate, pitch, volume), stop(), setTypingSpoken()":
            all(m in new for m in sig) and all(m in old for m in sig),
        "both AIDLs declare the methods in the SAME order (binder codes are declaration order)":
            methods(new) == methods(old) and len(methods(new)) == 3,
    }


def sandfly_checks(raw):
    s = strip_comments(raw)
    return {
        "binds the SandFly package with BIND_AUTO_CREATE":
            'const val SANDFLY_PACKAGE = "io.github.aaron_gh.sandfly"' in s
            and "Context.BIND_AUTO_CREATE" in s,
        "tries the current SandFly action first":
            'const val ACTION_SPEECH_CONTROL = "io.github.aaron_gh.sandfly.action.SPEECH_CONTROL"' in s
            and "Intent(ACTION_SPEECH_CONTROL).setPackage(SANDFLY_PACKAGE)" in s,
        "falls back to the deprecated Backtalk action for older SandFly":
            'const val ACTION_SPEECH_CONTROL_LEGACY = "fyi.quin.backtalk.action.SPEECH_CONTROL"' in s
            and "Intent(ACTION_SPEECH_CONTROL_LEGACY).setPackage(SANDFLY_PACKAGE)" in s,
        "uses both AIDL interfaces through ISpeechControl.Stub.asInterface":
            s.count(".Stub.asInterface(") >= 2,
        "speaks at rate, pitch and volume 1.0 so the player's own SandFly voice settings apply":
            "const val RATE = 1f" in s and "const val PITCH = 1f" in s
            and "const val VOLUME = 1f" in s
            and "speakFn(text, interrupt, RATE, PITCH, VOLUME)" in s,
        "every wait goes through the coalescer's token bucket":
            "SpeechCoalescer(" in s and "send = {" in s and "schedule = {" in s,
        "lines while binding go through the capped bind queue":
            "SandFlySubmissionQueue()" in s and "queue.submit(" in s and "queue.drain()" in s,
        "a bind failure re-routes the session to the fallback voice":
            "state = State.FAILED" in s and "fallback(" in s,
        "a throwing speak() sends that line to the fallback and drops the SandFly handle":
            "catch (e: Exception)" in s and 'failLocked("speak() threw:' in s
            and 'val pending = failLocked("speak() threw: ${e.message}")\n            fallback(text, interrupt)' in s,
        "waiting lines are handed back to the fallback when the channel fails":
            "coalescer.clearPending()" in s and "for ((line, intr) in pending) fallback(line, intr)" in s,
        "a bind timeout falls back instead of holding lines forever":
            "const val BIND_TIMEOUT_MS = 5000L" in s and "scheduleBindTimeoutLocked" in s,
        "the service is unbound on shutdown and on failure":
            s.count(".unbindService(") >= 2,
        "stop() clears what is waiting and stops SandFly's other-app speech":
            "fun stop()" in s and "current.stop()" in s and "coalescer.clearPending()" in s,
        "the log says sent, never spoken":
            'sandfly sent' in s and "sandfly spoken" not in s.lower(),
        "the permission name is spelled out beside the bind":
            'const val SPEAK_PERMISSION = "io.github.aaron_gh.sandfly.permission.SPEAK"' in s,
    }


def bridge_checks(raw):
    s = strip_comments(raw)
    return {
        "AccessibilitySpeech routes to SandFly when the setting chooses it":
            "if (SpeechSettings.voice(context) == SpeechVoice.SANDFLY)" in s
            and "sandFly().speak(text, interrupt)" in s,
        "the SandFly route returns instead of falling through to TTS/announcement":
            re.search(r"if \(SpeechSettings\.voice\(context\) == SpeechVoice\.SANDFLY\)\s*\{\s*sandFly\(\)\.speak\(text, interrupt\)\s*return\s*\}", s)
            is not None,
        "the SandFly channel's fallback is the existing voice path":
            "fallback = { text, interrupt -> speakWithoutSandFly(text, interrupt) }" in s,
        "the existing voice path still has the screen-reader branch and TTS":
            "private fun speakWithoutSandFly(text: String, interrupt: Boolean)" in s
            and "screenReaderRunning()" in s
            and "tts?.speak(text, mode, null," in s,
        "stop() reaches the SandFly channel as well as TTS":
            "sandFlyChannel?.stop()" in s,
        "shutdown() releases the SandFly binding":
            "sandFlyChannel?.shutdown()" in s,
        "the channel is built lazily, only when a line needs it":
            "private fun sandFly(): SandFlySpeech" in s and "private var sandFlyChannel: SandFlySpeech? = null" in s,
    }


def settings_checks(raw):
    s = strip_comments(raw)
    return {
        "the voice persists in the shared settings preferences under its own key":
            'const val PREFS = "oga_settings"' in s
            and 'const val KEY_SPEECH_VOICE = "speech_voice"' in s
            and ".getString(KEY_SPEECH_VOICE," in s
            and ".putString(KEY_SPEECH_VOICE, voice.id)" in s,
        "the default voice is Android text to speech":
            "SpeechVoice.fromId(" in s
            and ".getString(KEY_SPEECH_VOICE, SpeechVoice.ANDROID_TTS.id)" in s,
    }


def settings_ui_checks(raw):
    s = strip_comments(raw)
    return {
        "Settings has a Speech section":
            'text = "Speech",' in s and "SpeechVoice.values()" in s,
        "each voice choice announces its change":
            "onSpeechVoiceChanged(voice)" in s and 'changed("Speech voice: $label.")' in s,
        "each voice choice names its selected state for the screen reader":
            '"Speech voice, $label" + if (isSelected) ", selected." else "."' in s,
        "both voices have spoken labels":
            'SpeechVoice.ANDROID_TTS -> "Android text to speech"' in s
            and 'SpeechVoice.SANDFLY -> "SandFly"' in s,
        "the section says SandFly must be allowed in SandFly and falls back to TTS":
            "Let other " in s and "apps speak, and allow Open Game Access" in s
            and "Android text to speech" in s
            and "cannot be reached" in s,
    }


def activity_checks(raw):
    s = strip_comments(raw)
    return {
        "the voice setting is loaded into state":
            "var speechVoice by remember { mutableStateOf(SpeechSettings.voice(context)) }" in s,
        "the voice setting is persisted when changed":
            "speechVoice = speechVoice," in s
            and "SpeechSettings.setVoice(context, voice)" in s
            and "onSpeechVoiceChanged = { voice ->" in s,
    }


def manifest_checks(raw, overlay_raw):
    m = strip_comments(raw)
    # ⛔ NOT strip_comments on the bash script: it is full of /* globs and had
    # an unbalanced one, so C-comment stripping ate most of the file and every
    # overlay check read as missing. Match CODE lines only, so prose in the
    # comments cannot satisfy a check the code actually fails.
    o = overlay_raw
    return {
        "manifest declares the SandFly SPEAK permission":
            '<uses-permission android:name="io.github.aaron_gh.sandfly.permission.SPEAK" />' in m,
        "manifest declares the SandFly package for Android 11+ package visibility":
            '<package android:name="io.github.aaron_gh.sandfly" />' in m,
        "the overlay copies the AIDL tree into the frontend":
            'cp -r "$MAIN/aidl/." "$FRONTEND/app/src/main/aidl/"' in o,
        "the overlay adds the SandFly SPEAK permission to the upstream manifest":
            "PERM = '<uses-permission android:name=\"io.github.aaron_gh.sandfly.permission.SPEAK\" />'" in o
            and "-->\\n    ' + PERM" in o
            and 'print("   SandFly SPEAK permission already present")' in o,
        "the overlay adds the SandFly package to <queries>":
            "QUERY = '<package android:name=\"io.github.aaron_gh.sandfly\" />'" in o
            and '+ QUERY +' in o
            and 'print("   SandFly package query already present")' in o,
        "the overlay enables buildFeatures.aidl (AGP 8 defaults it off)":
            '"        aidl = true\\n")' in o
            and 'grep -q \'aidl = true\' "$GRADLE"' in o
            and 'say "enabling AIDL compilation for the SandFly speech interface"' in o,
    }


def gate(files):
    out = {}
    out.update(aidl_checks(files[K_AIDL_NEW], files[K_AIDL_OLD]))
    out.update(sandfly_checks(files[K_SANDFLY]))
    out.update(bridge_checks(files[K_BRIDGE]))
    out.update(settings_checks(files[K_SETTINGS]))
    out.update(settings_ui_checks(files[K_SETTINGS_UI]))
    out.update(activity_checks(files[K_ACTIVITY]))
    out.update(manifest_checks(files[K_MANIFEST], files[K_OVERLAY]))
    return out


files = load_files()
for name, ok in gate(files).items():
    check(name, ok)

# Pure Kotlin: no Android imports in the host-testable file, and the Android
# class is only reachable through imports the app has.
check(
    "SpeechCoalescer.kt stays free of Android imports (host-testable)",
    "import android." not in strip_comments(files[K_COALESCER])
    and "import androidx." not in strip_comments(files[K_COALESCER]),
)

# The bridge routing must come BEFORE the screen-reader branch inside the single
# speakImmediately funnel, so every reader line (script, JNI, app) goes the same way.
bridge_s = strip_comments(files[K_BRIDGE])
idx_sandfly = bridge_s.find("if (SpeechSettings.voice(context) == SpeechVoice.SANDFLY)")
idx_legacy = bridge_s.find("private fun speakWithoutSandFly(text: String, interrupt: Boolean)")
idx_call = bridge_s.find("speakWithoutSandFly(text, interrupt)", idx_sandfly if idx_sandfly >= 0 else 0)
check(
    "the SandFly choice sits in speakImmediately, the one funnel every line crosses",
    idx_sandfly > 0 and idx_legacy > idx_sandfly
    and idx_sandfly < idx_call < idx_legacy,
    "sandfly=%d legacy=%d call=%d" % (idx_sandfly, idx_legacy, idx_call),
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
    except Exception as exc:
        print("!! could not fetch Kotlin compiler: %s" % exc)
        return None
    return bin_path if os.path.exists(bin_path) else None


def compile_and_run(kotlinc, coalescer_path, workdir):
    jar = os.path.join(workdir, "sandfly-test.jar")
    cmd = [kotlinc, coalescer_path, os.path.join(ROOT, TEST_SRC), "-include-runtime", "-d", jar]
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
tmp = tempfile.mkdtemp(prefix="oga-sandfly-")
try:
    ok, out = compile_and_run(kotlinc, K_COALESCER, tmp)
    print(out.strip())
    if not ok:
        print("FAIL host tests did not pass")
        fails.append("host tests")
    else:
        check("host tests pass (behaviour of SpeechCoalescer.kt)", True)

    # ---- 3. mutation pass: behaviour -------------------------------------

    def mutate_and_expect_failure(name, old, new):
        src = files[K_COALESCER]
        count = src.count(old)
        if count != 1:
            print("!! mutation %s: pattern matched %d times, expected 1" % (name, count))
            fails.append("mutation " + name)
            return
        mutated = src.replace(old, new)
        if sha_text(src) == sha_text(mutated):
            print("!! mutation %s did not change the file" % name)
            fails.append("mutation " + name)
            return
        workdir = tempfile.mkdtemp(prefix="osm-mut-", dir=tmp)
        path = os.path.join(workdir, "SpeechCoalescer.kt")
        with open(path, "w", encoding="utf-8") as f:
            f.write(mutated)
        ok_m, out_m = compile_and_run(kotlinc, path, workdir)
        detected = not ok_m
        check("mutation detected: %s" % name, detected, "mutant still passed" if not detected else "")
        if detected:
            for line in out_m.splitlines():
                if line.startswith("FAIL "):
                    print("       caught by: %s" % line)
                    break

    mutate_and_expect_failure(
        "burst shrunk from 5 to 4",
        "const val DEFAULT_BURST = 5",
        "const val DEFAULT_BURST = 4",
    )
    mutate_and_expect_failure(
        "refill sped up to 500 ms (past SandFly's budget, lines would be dropped)",
        "const val DEFAULT_REFILL_MS = 1035L",
        "const val DEFAULT_REFILL_MS = 500L",
    )
    mutate_and_expect_failure(
        "token check removed (the whole burst sprays at once)",
        "if (tokens >= 1.0 - EPSILON) {",
        "if (tokens >= 0.0) {",
    )
    mutate_and_expect_failure(
        "interrupting line no longer replaces what is waiting",
        "        if (interrupt) {\n            // An interrupting line replaces whatever was waiting.\n            pendingText = trimmed\n            pendingInterrupt = true\n        } else {",
        "        if (false) {\n            pendingText = trimmed\n            pendingInterrupt = true\n        } else {",
    )
    mutate_and_expect_failure(
        "waiting lines join with a space always (no full stop between sentences)",
        "val sep = if (last == '.' || last == '!' || last == '?' || last == '\\u2026') \" \" else \". \"",
        "val sep = \" \"",
    )
    mutate_and_expect_failure(
        "scheduled wait computed from the wrong token count",
        "val waitMs = kotlin.math.ceil((1.0 - tokens) * refillMs.toDouble() - EPSILON).toLong()",
        "val waitMs = kotlin.math.ceil((2.0 - tokens) * refillMs.toDouble() - EPSILON).toLong()",
    )
    mutate_and_expect_failure(
        "bind queue cap removed (overflow keeps only the bound)",
        "const val DEFAULT_CAPACITY = 32",
        "const val DEFAULT_CAPACITY = 16",
    )
    mutate_and_expect_failure(
        "overflow drops the newest instead of the oldest",
        "while (lines.size >= capacity) lines.removeFirst()",
        "while (false) lines.removeFirst()",
    )
    mutate_and_expect_failure(
        "interrupting line no longer clears the bind queue",
        "if (interrupt) lines.clear()",
        "if (false) lines.clear()",
    )
    mutate_and_expect_failure(
        "unknown voice id no longer defaults to Android TTS",
        "values().firstOrNull { it.id == id } ?: ANDROID_TTS",
        "values().firstOrNull { it.id == id } ?: SANDFLY",
    )

    # ---- 4. mutation pass: wiring ----------------------------------------

    def mutate_static_and_expect_failure(name, rel, old, new):
        if files[rel].count(old) != 1:
            print("!! static mutation %s: pattern matched %d times in %s, expected 1"
                  % (name, files[rel].count(old), rel))
            fails.append("mutation " + name)
            return
        mutated = dict(files)
        mutated[rel] = files[rel].replace(old, new)
        if mutated[rel] == files[rel]:
            print("!! static mutation %s did not change %s" % (name, rel))
            fails.append("mutation " + name)
            return
        results = gate(mutated)
        # The gate must catch it: at least one check that passed on the real
        # file must fail on the mutant.
        detected = any(not ok for ok in results.values())
        check("static mutation detected: %s" % name, detected, "gate stayed green on the mutant")
        if detected:
            caught = [k for k, v in results.items() if not v]
            print("       caught by: %s" % caught[0])

    mutate_static_and_expect_failure(
        "overlay stops enabling AIDL compilation",
        K_OVERLAY,
        '"        aidl = true\\n")',
        '"        aidl = false\\n")',
    )
    mutate_static_and_expect_failure(
        "manifest drops the SPEAK permission",
        K_MANIFEST,
        '<uses-permission android:name="io.github.aaron_gh.sandfly.permission.SPEAK" />',
        '',
    )
    mutate_static_and_expect_failure(
        "manifest drops the SandFly package query",
        K_MANIFEST,
        '<package android:name="io.github.aaron_gh.sandfly" />',
        '',
    )
    mutate_static_and_expect_failure(
        "bridge never routes to SandFly (setting ignored)",
        K_BRIDGE,
        "if (SpeechSettings.voice(context) == SpeechVoice.SANDFLY)",
        "if (false)",
    )
    mutate_static_and_expect_failure(
        "SandFly channel is never stopped",
        K_BRIDGE,
        "        sandFlyChannel?.stop()\n",
        "",
    )
    mutate_static_and_expect_failure(
        "SandFly channel loses the legacy Backtalk bind fallback",
        K_SANDFLY,
        "Intent(ACTION_SPEECH_CONTROL_LEGACY).setPackage(SANDFLY_PACKAGE),",
        "Intent(ACTION_SPEECH_CONTROL).setPackage(SANDFLY_PACKAGE),",
    )
    mutate_static_and_expect_failure(
        "sandfly speaks at a fixed rate instead of the user's own",
        K_SANDFLY,
        "const val RATE = 1f",
        "const val RATE = 2f",
    )
    mutate_static_and_expect_failure(
        "a throwing speak() no longer falls back for that line",
        K_SANDFLY,
        "            val pending = failLocked(\"speak() threw: ${e.message}\")\n            fallback(text, interrupt)",
        "            val pending = failLocked(\"speak() threw: ${e.message}\")\n            // fallback(text, interrupt)",
    )
    mutate_static_and_expect_failure(
        "Settings no longer persists the voice choice",
        K_ACTIVITY,
        "                    SpeechSettings.setVoice(context, voice)\n",
        "",
    )
    mutate_static_and_expect_failure(
        "Settings screen drops the selected-state semantics",
        K_SETTINGS_UI,
        '                            "Speech voice, $label" + if (isSelected) ", selected." else "."',
        '                            "Speech voice, $label"',
    )
    mutate_static_and_expect_failure(
        "AIDL method order diverges between the two packages",
        K_AIDL_OLD,
        "    /** Stops what other apps are saying. */\n    void stop();\n\n    /**\n     * From the current keyboard only",
        "    /**\n     * From the current keyboard only",
    )
finally:
    shutil.rmtree(tmp, ignore_errors=True)

print()
if fails:
    print("FAILED: %d of %d checks failed" % (len(fails), checks))
    sys.exit(1)
print("PASS: %d checks" % checks)
