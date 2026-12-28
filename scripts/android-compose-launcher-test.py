#!/usr/bin/env python3
"""Verify the Compose launcher's contract with the native reader.

⛔ THIS REPLACES A JS-BRIDGE CHECK, AND THE REPLACEMENT MUST NOT BE WEAKER.
The old android-gb-bridge-test.py policed a WebView seam: it matched the names
Kotlin called in JS against the names the page defined, because a typo across that
seam was silence — which reads as a crash to someone who cannot see the screen.

The launcher is now Compose, so there is no seam to match across. What is still
worth guarding is the part a compiler cannot check, and the part that has actually
been wrong here before:

  1. The mGBA KEY BITS. A wrong bit is a wrong button, silently: the player presses
     Up and the game reads Right. GbKeys must match the core's order exactly.
  2. The JNI SYMBOLS GbAccessibilityScript declares. `external fun` resolves by
     mangled name, so a method with no matching Java_ symbol is an
     UnsatisfiedLinkError at the first ROM, not at compile time.
  3. THE ANNOUNCEMENT VIEW IS WIRED. This is the bug the Compose port fixes, and
     it has no compile-time symptom: without the call, AccessibilitySpeech's
     screen-reader path is unreachable and the app speaks through TTS on top of the
     screen reader — two voices on one output. If a later edit drops that call, this
     check fails.
  4. CAPABILITY IS ASKED, NOT ASSERTED. The launcher once hardcoded "not compiled
     into this test build" and kept saying it for weeks after the core landed.
  5. THE GAME LIBRARY DATA MATCHES THE REGISTRY. AdapterLibraryData.kt is
     generated from Core's adapter registry (tools/android-library-gen.cpp),
     but it is CHECKED IN, so it can go stale the day someone registers an
     adapter and forgets to regenerate. The count identity below — registry
     entries minus the two console-only placeholders the library filter
     excludes — is the part that catches exactly that, without the test
     having to parse C++ initializers.

Comments are stripped before scanning, because a check that fires on prose ABOUT a
defect is a false alarm — and that has happened here twice.
"""
import io
import os
import re
import sys

ROOT = os.environ.get("OGA_ROOT", os.path.expanduser("~/oga-work"))
if len(sys.argv) > 1:
    ROOT = sys.argv[1]
os.chdir(ROOT)

SESSION_KT = "app/src/main/java/com/devin/opengameaccess/GbGameSession.kt"
SCREEN_KT = "app/src/main/java/com/devin/opengameaccess/ui/LauncherScreen.kt"
ACTIVITY_KT = "app/src/main/java/com/devin/opengameaccess/MainActivity.kt"
GBSCRIPT_KT = ("app/native-overlay/app/src/main/java/me/magnum/melonds/"
               "accessibility/GbAccessibilityScript.kt")
DSSCRIPT_KT = ("app/native-overlay/app/src/main/java/me/magnum/melonds/"
               "accessibility/AccessibilityScript.kt")
JNI_CPP = "app/native-overlay/app/src/main/cpp/GbSessionJNI.cpp"
LEGACY_HTML = "app/src/main/assets/index.html"
LIBRARY_KT = "app/src/main/java/com/devin/opengameaccess/AdapterLibraryData.kt"
GAMES_SCREEN_KT = "app/src/main/java/com/devin/opengameaccess/ui/AdapterGamesScreen.kt"
REGISTRY_CPP = "Core/adapters.cpp"
PSP_SESSION_KT = "app/src/main/java/com/devin/opengameaccess/PspGameSession.kt"
PSP_SCRIPT_KT = ("app/native-overlay/app/src/main/java/me/magnum/melonds/"
                 "accessibility/PspAccessibilityScript.kt")
PSP_JNI_CPP = "app/native-overlay/app/src/main/cpp/PspSessionJNI.cpp"
PSP_HEADER = "Core/psp_core.h"
SYSTEMS_H = "Core/systems.h"
SYSREG_KT = ("app/native-overlay/app/src/main/java/me/magnum/melonds/"
             "accessibility/SystemRegistry.kt")
SYSREG_JNI_CPP = "app/native-overlay/app/src/main/cpp/SystemRegistryJNI.cpp"

# ⛔ SANITY: a missing file must be an ERROR, not a pass. An early version of this
# class of check scanned a file that did not exist, found no bad strings in nothing,
# and reported success.
for rel in (SESSION_KT, SCREEN_KT, ACTIVITY_KT, GBSCRIPT_KT, DSSCRIPT_KT, JNI_CPP,
            SYSTEMS_H, SYSREG_KT, SYSREG_JNI_CPP):
    if not os.path.exists(rel):
        print("!! %s is missing; refusing to report a pass" % rel)
        sys.exit(1)

fails = []
checks = 0


def ok(what):
    global checks
    checks += 1
    print("  ok   %s" % what)


def bad(what, why):
    global checks
    checks += 1
    fails.append(what)
    print("  FAIL %s  (%s)" % (what, why))


def read(rel):
    return io.open(rel, encoding="utf-8").read()


def strip_kt(src):
    """Remove block and line comments. Strings are left alone deliberately: the
    key-bit check below reads literal numbers, and stripping strings would hide
    them."""
    src = re.sub(r"/\*.*?\*/", "", src, flags=re.S)
    return re.sub(r"(?m)//[^\n]*$", "", src)


session = strip_kt(read(SESSION_KT))
screen = strip_kt(read(SCREEN_KT))
activity = strip_kt(read(ACTIVITY_KT))

# ---- 1. the key bits must match mGBA's own order ----------------------------
# A wrong bit is a wrong button with no error anywhere.
want = {"A": 1, "B": 2, "SELECT": 4, "START": 8, "RIGHT": 16,
        "LEFT": 32, "UP": 64, "DOWN": 128, "R": 256, "L": 512}
block = re.search(r"object\s+GbKeys\s*\{(.*?)\n\}", session, re.S)
if not block:
    bad("GbKeys is defined", "no `object GbKeys {` found")
else:
    got = {k: int(v) for k, v in
           re.findall(r"const\s+val\s+(\w+)\s*=\s*(\d+)", block.group(1))}
    if got == want:
        ok("the key bits match mGBA's order exactly (%d keys)" % len(want))
    else:
        diff = {k: (got.get(k), v) for k, v in want.items() if got.get(k) != v}
        bad("the key bits match mGBA's order exactly", "differs: %s" % diff)

# ---- 2. every external fun in GbAccessibilityScript has its JNI symbol -----
# ⛔ EXACT SYMBOL NAMES, not substrings: JNI resolves by the mangled symbol
# Java_<package>_<Class>_<method>, so a name-only grep passes on a renamed method.
gb = read(GBSCRIPT_KT)
jni = read(JNI_CPP)
jni_symbols = set(re.findall(r"Java_[A-Za-z0-9_]+", jni))
externals = re.findall(r"external\s+fun\s+(\w+)\s*\(", gb)
unbound = []
for name in externals:
    simple = ("Java_me_magnum_melonds_accessibility_GbAccessibilityScript_" + name)
    companion = ("Java_me_magnum_melonds_accessibility_GbAccessibilityScript_"
                 "_00024Companion_" + name)
    if simple not in jni_symbols and companion not in jni_symbols:
        unbound.append(name)
if not unbound:
    ok("every external fun has its exact JNI symbol (%d)" % len(externals))
else:
    bad("every external fun has its exact JNI symbol", "unbound: %s" % unbound)

# ---- 3. the announcement view is WIRED --------------------------------------
# ⛔ THE BUG THIS PORT EXISTS TO FIX, and it has no compile-time symptom. Without
# setAnnouncementView, AccessibilitySpeech cannot announce through the screen
# reader's live region, falls through to its "no view yet" branch, and speaks via
# TTS over the top of the screen reader.
# ⛔ THE ACTIVITY MAY GO THROUGH THE SESSION, so accept either route -- but require
# the whole chain, or this stops checking anything. Since the launch crash, the
# Activity calls GbGameSession.attachAnnouncementView (which stores the view and
# forwards it) and the session re-forwards on start; a check for the literal method
# name in the Activity would fail on the correct design.
session_for_view = strip_kt(read(SESSION_KT))
attaches = ("setAnnouncementView(" in activity
            or ("attachAnnouncementView(" in activity and "setAnnouncementView(" in session_for_view))
if attaches:
    ok("the announcement view is wired (the screen-reader speech path)")
else:
    bad("the announcement view is wired",
        "setAnnouncementView is never reached, so announcements fall back to TTS "
        "and the screen reader and TTS interrupt each other")

# It must be wired from a side effect / attached view, not during composition:
# an unattached view announces nothing. ⛔ MATCH THE CALL, NOT THE WORD: the
# import line alone contains "SideEffect", so a bare substring check passes
# even with the call deleted (the mutation suite proved exactly that).
if "SideEffect {" in activity:
    ok("the announcement view is wired after attachment (SideEffect)")
else:
    bad("the announcement view is wired after attachment",
        "no SideEffect, so the view may not be in the window yet")

# ---- 4. capability is ASKED, never asserted --------------------------------
if re.search(r"coreAvailable\s*\(", screen) or "coreAvailable(" in session:
    ok("the launcher asks whether the core is present")
else:
    bad("the launcher asks whether the core is present", "it assumes instead")

STALE = "not compiled into this test build"
prose_free = strip_kt(read(ACTIVITY_KT)) + strip_kt(read(SCREEN_KT))
if STALE in prose_free:
    bad("the stale capability claim is gone from CODE", "still present")
else:
    ok("the stale capability claim is gone from CODE")

# ---- 5. the WebView seam is actually gone ----------------------------------
# If the html is still loaded anywhere, the port is half-done and there are two
# launchers -- the exact situation where a fix reaches one path and not the other.
if "loadUrl(" in activity or "WebView(" in activity:
    bad("the Activity no longer hosts a WebView", "loadUrl/WebView still present")
else:
    ok("the Activity no longer hosts a WebView")

if os.path.exists(LEGACY_HTML):
    bad("the WebView's index.html is gone",
        "%s still exists; two launchers can drift apart" % LEGACY_HTML)
else:
    ok("the WebView's index.html is gone")


# ---- 6. NOTHING TOUCHES THE NATIVE SPEECH BRIDGE BEFORE A GAME RUNS ---------
# ⛔ THIS RULE EXISTS BECAUSE THE APP CRASHED ON LAUNCH WITH EVERY OTHER CHECK
# GREEN. `AccessibilityScript.initialize()` reaches the JNI method
# `setSpeechBridge`, and the native library is not loaded until a ROM loads, so
# calling it in onCreate dies with UnsatisfiedLinkError. It compiled, the key bits
# were right, and the announcement view was wired -- the defect was ORDERING, which
# only a rule about ordering can catch.
#
# The one legitimate pre-game use is the announcement VIEW: AccessibilitySpeech
# stores it and forwards it to its bridge when the bridge is built. Every other call
# into that class must be guarded by a running game.
activity_src = strip_kt(read(ACTIVITY_KT))
session_src = strip_kt(read(SESSION_KT))

# initialize() must not appear in the Activity at all: the bridge is built on demand.
if "initialize(" in activity_src:
    bad("the launcher does not build the speech bridge before a game",
        "AccessibilityScript.initialize() is called in the Activity, which reaches a "
        "JNI method before the native library is loaded (UnsatisfiedLinkError at launch)")
else:
    ok("the launcher does not build the speech bridge before a game")

# Any other call into AccessibilityScript from the Activity must be guarded by a
# running game. The view attach is exempt (it forwards, and is re-forwarded on start).
unguarded = []
for line in activity_src.splitlines():
    s = line.strip()
    if "AccessibilityScript." not in s:
        continue
    if "setAnnouncementView" in s:
        continue                     # the exempt, forwarding call
    if "isRunning" in s:
        continue                     # guarded on the same line
    if s.startswith("import") or s.startswith("*") or s.startswith("//"):
        continue
    unguarded.append(s)
if unguarded:
    bad("every native speech call in the launcher is guarded by a running game",
        "unguarded: %s" % unguarded)
else:
    ok("every native speech call in the launcher is guarded by a running game")

# And the view really is re-forwarded once the bridge exists, or the screen-reader
# path silently stays dead for the whole session (the bug this port fixes).
if "storedAnnouncementView" in session_src and "setAnnouncementView" in session_src:
    ok("the announcement view is re-forwarded when the bridge is built")
else:
    bad("the announcement view is re-forwarded when the bridge is built",
        "no stored view to re-forward, so it stays null and speech falls back to TTS")

# ---- 7. THE GAME LIBRARY DATA MATCHES THE REGISTRY -------------------------
# AdapterLibraryData.kt is generated from the registry but checked in, so it
# can go stale. What is asserted here is the identity a regeneration cannot
# fake: one library entry per registered adapter, minus the console-only
# placeholders (the NES, N64, Genesis and PlayStation rows) that Core's LibraryAdapter filter
# excludes — if a tenth adapter is registered and the data is not
# regenerated, the counts diverge and this fails. The screen must also exist
# and be wired from the Activity, or the data is a list nobody can reach.
if not os.path.exists(LIBRARY_KT):
    bad("the game library data is present", "%s is missing" % LIBRARY_KT)
elif not os.path.exists(REGISTRY_CPP):
    bad("the game library data matches the registry",
        "%s is missing; refusing to report a pass" % REGISTRY_CPP)
else:
    registry = read(REGISTRY_CPP)
    block = re.search(r"kAdapters\[\]\s*=\s*\{(.*?)\};", registry, re.S)
    entries = re.findall(r"&(k\w+)", block.group(1)) if block else []
    placeholders = [e for e in entries
                    if e in ("kNintendoEntertainmentSystem", "kNintendo64",
                             "kSegaGenesis", "kSonyPlayStation")]
    want_count = len(entries) - len(placeholders)
    data = read(LIBRARY_KT)
    # One match is the data class declaration; the rest are list entries.
    got_count = data.count("AdapterGameInfo(") - 1
    ids = re.findall(r'id\s*=\s*"([^"]+)"', data)
    if got_count == want_count and len(ids) == want_count:
        ok("the game library lists every registered adapter's game (%d)"
           % want_count)
    else:
        bad("the game library lists every registered adapter's game",
            "registry says %d library games, data has %d entries / %d ids; "
            "regenerate with scripts/gen-android-library.sh"
            % (want_count, got_count, len(ids)))
    if len(ids) == len(set(ids)) and all(ids):
        ok("the game library ids are unique and non-empty")
    else:
        bad("the game library ids are unique and non-empty", "ids: %s" % ids)
    if os.path.exists(GAMES_SCREEN_KT) and "AdapterGamesScreen" in activity:
        ok("the game library screen exists and is wired from the Activity")
    else:
        bad("the game library screen exists and is wired from the Activity",
            "AdapterGamesScreen missing or not referenced by MainActivity")

# ---- 8. EVERY DS NATIVE CALL IS GUARDED ------------------------------------
# ⛔ THE SAME CRASH CLASS, ONE FILE DEEPER. AccessibilityScript's `external fun`s
# belong to the DS native host (PokeScriptJNI.cpp), which the GB build does not
# link — the only native library in the APK carries the GB host. Section 6 keeps
# the Activity from building the bridge early, but the calls INSIDE this file
# were reachable too: on device, Start died with UnsatisfiedLinkError from
# setSpeechBridge before the GB host could register anything. The fix guarded
# the bridge registration and speak(); this rule holds EVERY native call in the
# file to the same pattern — an UnsatisfiedLinkError catch in the calling
# member, with a fail-closed fallback — so the next unguarded call site fails
# here instead of on a device.
ds_src = strip_kt(read(DSSCRIPT_KT))
ds_natives = re.findall(r"external\s+fun\s+(\w+)", ds_src)
if not ds_natives:
    bad("every DS native call is guarded by an UnsatisfiedLinkError catch",
        "no `external fun` declarations found in %s; the file changed shape"
        % DSSCRIPT_KT)
else:
    ds_lines = ds_src.splitlines()
    # Member spans: a member of the object starts at exactly four spaces with
    # `fun`/`val`/`var` (optionally `private`). The `external fun` declarations
    # never match — `external` intervenes — and they sit before the first
    # member, so declaration lines are never mistaken for call sites.
    starts = [i for i, l in enumerate(ds_lines)
              if re.match(r"^    (private )?(fun|val|var) ", l)]
    unguarded = []
    for name in ds_natives:
        call = re.compile(r"(?<![\w.])" + re.escape(name) + r"\s*\(")
        for j, s0 in enumerate(starts):
            e0 = starts[j + 1] if j + 1 < len(starts) else len(ds_lines)
            body = "\n".join(ds_lines[s0:e0])
            if not call.search(body):
                continue
            if "catch" not in body or "UnsatisfiedLinkError" not in body:
                unguarded.append("%s (member at %s:%d)"
                                 % (name, DSSCRIPT_KT, s0 + 1))
    if unguarded:
        bad("every DS native call is guarded by an UnsatisfiedLinkError catch",
            "unguarded: %s" % unguarded)
    else:
        ok("every DS native call is guarded by an UnsatisfiedLinkError catch "
           "(%d natives)" % len(ds_natives))

# ---- 9. THE PSP SESSION: BUTTON IDS, JNI, ROUTING, THE HONEST PAGE ---------
# Stage 3 adds a second session beside the GB one, and the same three defect
# classes apply, with PSP twists:
#  * The button ids are indices into the core's own table, so they are
#    checked against Core/psp_core.h's PSP_BTN_* defines — not against a
#    Kotlin convention, and not against GbKeys (a different core's order).
#  * The PSP core shares the frontend .so with the GB host, so presence is
#    a JNI question: every external the Kotlin declares must resolve to an
#    exact symbol, and availability must be the guarded native probe — the
#    GB zip probe cannot tell the cores apart, so a PSP coreAvailable built
#    on it would say "present" on a build where the subset was left out.
#  * The library page must stop claiming there is no PSP core. A stale
#    platform line is section 4's defect wearing a PSP badge: measured
#    against the build, and the build runs PSP games now.
for rel in (PSP_SESSION_KT, PSP_SCRIPT_KT, PSP_JNI_CPP, PSP_HEADER,
            GAMES_SCREEN_KT):
    if not os.path.exists(rel):
        print("!! %s is missing; refusing to report a pass" % rel)
        sys.exit(1)

psp_session = strip_kt(read(PSP_SESSION_KT))
psp_header = read(PSP_HEADER)
poke_hdr_psp = read("Sources/CPokeCore/include/pokecore.h")
want_poke_psp = {k: int(v) for k, v in
                 re.findall(r"#define\s+POKE_BTN_(\w+)\s+(\d+)", poke_hdr_psp)}
want_psp = {k: int(v) for k, v in
            re.findall(r"#define\s+PSP_BTN_(\w+)\s+(\d+)", psp_header)}
want_psp.pop("COUNT", None)
PSP_SLOTS = {
    "CROSS": "A", "CIRCLE": "B", "SELECT": "SELECT", "START": "START",
    "RIGHT": "RIGHT", "LEFT": "LEFT", "UP": "UP", "DOWN": "DOWN",
    "R": "R", "L": "L", "TRIANGLE": "X", "SQUARE": "Y",
}
block = re.search(r"object\s+PspKeys\s*\{(.*?)\n\}", psp_session, re.S)
if not block:
    bad("PspKeys is defined", "no `object PspKeys {` found")
else:
    got_psp = {k: int(v) for k, v in
               re.findall(r"const\s+val\s+(\w+)\s*=\s*(\d+)", block.group(1))}
    wrong = {k: (got_psp.get(k), want_poke_psp.get(slot))
             for k, slot in PSP_SLOTS.items()
             if got_psp.get(k) != want_poke_psp.get(slot)}
    if not wrong and len(got_psp) == 12:
        ok("the PSP button ids are the shared slots their names ride (%d buttons)"
           % len(got_psp))
    else:
        bad("the PSP button ids are the shared slots their names ride",
            "differs: %s" % wrong)

psp_table = re.search(r"kPadToPsp\[POKE_BTN_COUNT\]\s*=\s*\{(.*?)\};",
                      read("Core/oga_core.cpp"), re.S)
psp_table_names = re.findall(r"PSP_BTN_(\w+)", psp_table.group(1)) if psp_table else []
wrong = {}
if len(psp_table_names) != 12:
    wrong["table"] = psp_table_names
else:
    for name, slot in PSP_SLOTS.items():
        idx = want_poke_psp[slot]
        if psp_table_names[idx] != name or name not in want_psp:
            wrong[name] = (psp_table_names[idx], want_psp.get(name))
if not wrong:
    ok("the core's PSP translation table lands every slot on the "
       "same-named PSP_BTN_*")
else:
    bad("the core's PSP translation table lands every slot on the "
        "same-named PSP_BTN_*", "differs: %s" % wrong)

psp_kt = read(PSP_SCRIPT_KT)
psp_jni = read(PSP_JNI_CPP)
psp_jni_symbols = set(re.findall(r"Java_[A-Za-z0-9_]+", psp_jni))
psp_externals = re.findall(r"external\s+fun\s+(\w+)\s*\(", psp_kt)
unbound = []
for name in psp_externals:
    simple = ("Java_me_magnum_melonds_accessibility_"
              "PspAccessibilityScript_" + name)
    if simple not in psp_jni_symbols:
        unbound.append(name)
if psp_externals and not unbound:
    ok("every PSP external fun has its exact JNI symbol (%d)"
       % len(psp_externals))
else:
    bad("every PSP external fun has its exact JNI symbol",
        "unbound: %s" % unbound)

if ("coreAvailable" in psp_session and "isCoreLinked" in psp_session
        and "UnsatisfiedLinkError" in psp_session):
    ok("PSP availability is the guarded native probe "
       "(the cores share one .so)")
else:
    bad("PSP availability is the guarded native probe",
        "the probe must reach the JNI existence check behind an "
        "UnsatisfiedLinkError catch; the GB zip probe cannot tell the "
        "cores apart")

# PSP speed: the frame clock paces the PSP at its own 60 Hz, never 120
# steps a second. 120 shipped once and was a real bug: one psp_frame is
# 1/60 s of emulation (Core/psp_core.cpp), so 120 steps a wall second
# ran every PSP game at 2x with sped-up, raised-pitch audio.
psp_clock = re.search(r"fun\s+rememberPspFrameClock.*?\n\}", psp_session, re.S)
if (psp_clock and re.search(r"\*\s*60\.0\b", psp_clock.group(0))
        and "120.0" not in psp_clock.group(0)):
    ok("the PSP frame clock paces the console at 60 frames a second")
else:
    bad("the PSP frame clock paces the console at 60 frames a second",
        "the clock must run 60 steps per wall second, not 120 (2x speed "
        "and sped-up audio)")

# ⛔ THIS ONE READS THE RAW SCREEN, NOT THE STRIPPED ONE. The picker's MIME
# string ("*/*") contains a "/*", which the comment stripper above reads as
# a block-comment opener; everything from the Select Game button to the next
# real "*/" — the whole Start block, this call included — is stripped as if
# it were prose. (The older checks never noticed: nothing they look for
# lives in that span.) The call is asserted with its parenthesis, and the
# raw file's only occurrence is the call itself.
if ("PspGameSession.start(" in read(SCREEN_KT) and '"iso"' in psp_kt
        and '"cso"' in psp_kt):
    ok("the launcher routes PSP disc images (.iso/.cso) to the PSP session")
else:
    bad("the launcher routes PSP disc images (.iso/.cso) to the PSP session",
        "no PspGameSession.start in the screen, or the PSP extension set "
        "lost iso/cso")

games_screen = strip_kt(read(GAMES_SCREEN_KT))
if "no PSP core" not in games_screen and "run in this Android build" in games_screen:
    ok("the game library's PSP page says PSP games run in this build")
else:
    bad("the game library's PSP page says PSP games run in this build",
        "the platform line is stale: the PSP core is compiled in and the "
        "launcher starts PSP games (stage 3)")

# The launcher's own lines during a PSP session ("Game started.", "State
# saved.") ride the SHARED speech bridge, exactly as the GB session's do:
# the PSP session builds the bridge at start and re-forwards its stored
# announcement view (section 6's two-step, second session), and the
# Activity's announce guard covers a PSP game. Drop any leg and those lines
# are typed into a status field nobody hears — the bridge is null (no
# voice) or the guard is closed (no call).
if ("AccessibilityScript.speechBridge(app)" in psp_session
        and "storedAnnouncementView" in psp_session
        and "PspGameSession.attachAnnouncementView" in activity_src
        and "PspGameSession.isRunning" in activity_src):
    ok("the PSP session builds the shared speech bridge and the launcher guard covers it")
else:
    bad("the PSP session builds the shared speech bridge and the launcher guard covers it",
        "without the bridge built at PSP start, the view re-forward and the "
        "widened announce guard, launcher lines during PSP play reach no voice")

# ---- 10. PSP ON THE SHARED CORE: GLUE, REGISTRY, COMMANDS, SWIFT SETS ------
# PSP now runs on Core/pokecore.cpp through PspSessionJNI.cpp, matching every
# other Android console, and the Android-only PspAdapterHost.{h,cpp} is gone:
#  * PspSessionJNI.cpp drives pokecore (poke_load_rom, poke_set_psp_asset_dir,
#    poke_start, poke_command, poke_debug_set_dir, poke_set_hud_gauge_cues)
#    and PspGameSession wires DebugChannel.dir;
#  * the overlay stages the PSP adapter TUs, announce/osk_echo, Core/story,
#    and PspSessionJNI.cpp into the shared-Core glue (section 9);
#  * PspAdapterCommands mirrors adapter.h's Command enum;
#  * AdapterLibraryData matches AdapterCommand.supported() and title.
OVERLAY_SH = "scripts/android-apply-overlay.sh"
ADAPTER_H = "Core/adapter.h"
SWIFT_CMD = "Sources/OpenGameAccess/AdapterCommand.swift"
for rel in (OVERLAY_SH, ADAPTER_H, SWIFT_CMD):
    if not os.path.exists(rel):
        print("!! %s is missing; refusing to report a pass" % rel)
        sys.exit(1)

overlay_sh = read(OVERLAY_SH)

# The shared-Core glue wiring: the overlay must stage announce, osk_echo,
# the PSP adapters, Core/story and PspSessionJNI.cpp in section 9, and the
# retired Android-only PspAdapterHost must stay gone.
psp_glue_names = ("announce", "osk_echo", "dissidia_adapter",
                  "dissidia012_adapter", "dbzar_adapter", "dbztt_adapter",
                  "mku_adapter", "khbbs_adapter")
ds_loop_m = re.search(r'DS_GLUE="\$FRONTEND/app/ds-glue".*?\nfor f in (.*?); do',
                      overlay_sh, re.S)
ds_loop_tokens = set(ds_loop_m.group(1).replace("\\", " ").split()) if ds_loop_m else set()
missing_glue = [g for g in psp_glue_names if g not in ds_loop_tokens]
if (not missing_glue
        and "PspSessionJNI.cpp" in overlay_sh
        and "Core/story" in overlay_sh
        and not os.path.exists("app/native-overlay/app/src/main/cpp/PspAdapterHost.cpp")
        and not os.path.exists("app/native-overlay/app/src/main/cpp/PspAdapterHost.h")):
    ok("the overlay wires PspSessionJNI and the PSP adapters into the "
       "shared-Core glue and the old PspAdapterHost is gone")
else:
    bad("the overlay wires PspSessionJNI and the PSP adapters into the "
        "shared-Core glue and the old PspAdapterHost is gone",
        "missing from DS_GLUE: %s" % missing_glue)

if (all(call in psp_jni for call in ("poke_load_rom(", "poke_set_psp_asset_dir(",
                                     "poke_start(", "poke_command(",
                                     "poke_debug_set_dir(", "poke_set_hud_gauge_cues("))
        and "DebugChannel.dir(" in psp_session):
    ok("the PSP JNI surface drives pokecore and joins the debug channel")
else:
    bad("the PSP JNI surface drives pokecore and joins the debug channel",
        "PspSessionJNI.cpp must drive pokecore and PspGameSession must wire DebugChannel.dir")

# The ABI itself: adapter.h's Command enum, values by position.
adapter_h = read(ADAPTER_H)
enum_span = re.search(r"enum class Command \{(.*?)\n\};", adapter_h, re.S)
enum_names = []
if enum_span:
    enum_body = re.sub(r"//[^\n]*", "", enum_span.group(1))
    enum_names = re.findall(r"([A-Za-z_]\w*)\s*,", enum_body)
enum_value = {name: i for i, name in enumerate(enum_names)}
if len(enum_names) == 47 and enum_names[0] == "WhereAmI" \
        and enum_names[-1] == "OskNextLang":
    ok("adapter.h's Command enum parsed (%d commands, append-only order)"
       % len(enum_names))
else:
    bad("adapter.h's Command enum parsed",
        "got %d names, first/last %s/%s"
        % (len(enum_names), enum_names[:1], enum_names[-1:]))

# The registry TU owns AdapterNoteSpoken / AdapterSpeechReset and all 5 ULUS
# adapters; pokecore dispatches through adapters.cpp directly.
registry = read(REGISTRY_CPP)
registered = sorted(set(re.findall(r"&(k\w+)", registry)))
core_tus = {}
for fname in os.listdir("Core"):
    if fname.endswith(".cpp"):
        core_tus[fname] = read(os.path.join("Core", fname))
expected_psp = set()
for struct in registered:
    for fname, text in core_tus.items():
        block = re.search(r"const Adapter %s = \{(.*?)\n\};" % struct,
                          text, re.S)
        if block:
            literals = re.findall(r'"([^"]*)"', block.group(1))
            if len(literals) >= 3 and literals[2].startswith("ULUS"):
                expected_psp.add(struct)
            break
if len(expected_psp) == 6:
    ok("the shared registry carries all 6 ULUS PSP adapters (%s)"
       % ", ".join(sorted(expected_psp)))
else:
    bad("the shared registry carries all 6 ULUS PSP adapters",
        "registry's PSP set is %s" % sorted(expected_psp))
if ("bool AdapterNoteSpoken(const char* s)" in registry
        and "void AdapterSpeechReset(void)" in registry
        and "bool AdapterNoteSpoken(const char* s) {" not in psp_jni
        and "void AdapterSpeechReset(void) {" not in psp_jni):
    ok("the spoken-line dedup helpers live in the registry TU only")
else:
    bad("the spoken-line dedup helpers live in the registry TU only",
        "the adapters call oga::AdapterNoteSpoken/AdapterSpeechReset; "
        "they must be defined exactly once, by Core/adapters.cpp")

# The Kotlin command mirror, checked value by value against the enum.
def snake(name):
    return re.sub(r"(?<=[a-z0-9])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])",
                  "_", name).upper()

cmd_block = re.search(r"object\s+PspAdapterCommands\s*\{(.*?)\n\}",
                      psp_session, re.S)
if not cmd_block:
    bad("PspAdapterCommands is defined", "no `object PspAdapterCommands {` found")
else:
    got_cmds = {k: int(v) for k, v in
                re.findall(r"const\s+val\s+(\w+)\s*=\s*(\d+)",
                           cmd_block.group(1))}
    wrong = {}
    for k, v in got_cmds.items():
        match = [n for n in enum_names if snake(n) == k]
        if not match or enum_value[match[0]] != v:
            wrong[k] = (v, enum_value.get(match[0]) if match else None)
    if got_cmds and not wrong and got_cmds.get("STOP_SPEECH") == 37:
        ok("every PspAdapterCommands value matches adapter.h's enum "
           "(%d commands)" % len(got_cmds))
    else:
        bad("every PspAdapterCommands value matches adapter.h's enum",
            "wrong: %s" % wrong)

# The generated command sets vs AdapterCommand.swift's supported().
swift = read(SWIFT_CMD)
sup_start = swift.find("static func supported")
sup_span = swift[sup_start:swift.find("\n}\n", sup_start)] \
    if sup_start >= 0 else ""
swift_sets = {}
for m in re.finditer(
        r'case "([^"]+)":(?:\s|//[^\n]*)*?return \[([^\]]*)\]',
        sup_span):
    names = re.findall(r"\.(\w+)", m.group(2))
    swift_sets[m.group(1)] = [enum_value[n[0].upper() + n[1:]]
                              for n in names]
library_raw = read(LIBRARY_KT)
generated_sets = {}
for m in re.finditer(
        r'AdapterGameInfo\(\s*id = "([^"]+)".*?commands = listOf\(([^)]*)\)',
        library_raw, re.S):
    generated_sets[m.group(1)] = [int(x) for x in
                                  re.findall(r"\d+", m.group(2))]
set_diffs = {}
for gid, gset in generated_sets.items():
    if gset != swift_sets.get(gid, []):
        set_diffs[gid] = (gset, swift_sets.get(gid, []))
for sid in swift_sets:
    if sid not in generated_sets:
        set_diffs[sid] = (None, swift_sets[sid])
if swift_sets and not set_diffs:
    ok("the generated command sets match AdapterCommand.supported() "
       "for every game (%d with buttons)"
       % sum(1 for v in swift_sets.values() if v))
else:
    bad("the generated command sets match AdapterCommand.supported() "
        "for every game", "differs: %s" % set_diffs)

# The generated titles vs the Swift title switch, for every command a
# generated set names (a button with the wrong label is a wrong button).
swift_titles = {}
title_at = swift.find("var title")
title_span = ""
if title_at >= 0:
    title_end = swift.find("\n    var ", title_at + 10)
    title_span = swift[title_at:title_end if title_end >= 0
                       else title_at + 6000]
swift_titles = {n[0].upper() + n[1:]: t for n, t in
                re.findall(r'case \.(\w+):\s*return "([^"]*)"', title_span)}
generated_titles = {int(v): t for v, t in
                    re.findall(r'(\d+) to "([^"]*)"', library_raw)}
title_diffs = {}
for used in {c for s in generated_sets.values() for c in s}:
    name = enum_names[used] if used < len(enum_names) else None
    if generated_titles.get(used) != swift_titles.get(name):
        title_diffs[used] = (generated_titles.get(used),
                             swift_titles.get(name))
if not title_diffs:
    ok("every generated command title matches AdapterCommand.title")
else:
    bad("every generated command title matches AdapterCommand.title",
        "differs: %s" % title_diffs)

# The PSP platform line: the reader is in the build NOW. (Sliced from
# platformLine itself: the screen's other when()s have "psp" rows too.)
games_raw = read(GAMES_SCREEN_KT)
pline_at = games_raw.find("private fun platformLine")
psp_line_span = re.search(r'"psp"\s*->\s*(.*?)\n\s*"snes"',
                          games_raw[pline_at:] if pline_at >= 0 else "",
                          re.S)
psp_line = "".join(re.findall(r'"([^"]*)"', psp_line_span.group(1))) \
    if psp_line_span else ""
if "reader is in the build" in psp_line and "not in the" not in psp_line \
        and "next stage" not in psp_line:
    ok("the game library's PSP page says the reader is in this build")
else:
    bad("the game library's PSP page says the reader is in this build",
        "the platform line is stale: %r" % psp_line)

# The session-side wiring: bridge registered at start and cleared at
# stop, the command entry point, the pad echoes, and the screen groups.
wiring = {
    "the PSP session registers the speech bridge with the adapter host":
        "PspAccessibilityScript.setSpeechBridge(" in psp_session,
    "the PSP session clears the host's speech bridge at stop":
        "setSpeechBridge(null)" in psp_session,
    "the PSP session exposes sendAdapterCommand":
        "fun sendAdapterCommand" in psp_session,
    "the PSP session forwards pad presses as adapter echoes":
        "forwardPadEcho(button)" in psp_session,
    "the PSP screen shows the reader and speech groups":
        # The RAW screen, not the stripped one: the PSP branch lives in
        # the span section 9's note describes (the picker's MIME string
        # blinds the comment stripper to everything after it).
        "PspReaderGroup(PspGameSession)" in read(SCREEN_KT)
        and "PspSpeechGroup(PspGameSession," in read(SCREEN_KT),
}
for what, present in wiring.items():
    if present:
        ok(what)
    else:
        bad(what, "the stage-4 surface was edited away")


# ---- 11. THE DS SESSION: BUTTON IDS, JNI, ROUTING, THE HONEST PAGE --------
# Parity stage 4 (DS half) adds a third session beside GB and PSP, over the
# shared Core DS host (Core/pokecore.cpp) rather than a new slice. The same
# defect classes apply, with DS twists:
#  * The button ids index the shared pad table, so they are checked against
#    pokecore.h's POKE_BTN_* defines — not against PspKeys (a different
#    core's order) and not against a Kotlin convention.
#  * The host shares the frontend .so with both other cores, so presence is
#    a JNI question: every external the Kotlin declares must resolve to an
#    exact symbol in DsSessionJNI.cpp, and availability must be the guarded
#    native probe.
#  * The command integers are the same C ABI as PSP's (adapter.h's enum),
#    mirrored in DsAdapterCommands and checked the same way (section 10's
#    enum parse and snake() are reused).
#  * The overlay must actually stage and wire the host (its section 9): a
#    DS page over an unwired host is the defect sections 7-8 exist to catch
#    — files present, nothing compiled — wearing a DS badge.
#  * The library page must stop saying the DS reader "is not in the Android
#    build yet", and its Load button (the DS half of the Stage 2 load flow)
#    must exist.
DS_SESSION_KT = "app/src/main/java/com/devin/opengameaccess/DsGameSession.kt"
DS_SCRIPT_KT = ("app/native-overlay/app/src/main/java/me/magnum/melonds/"
                "accessibility/DsAccessibilityScript.kt")
DS_JNI_CPP = "app/native-overlay/app/src/main/cpp/DsSessionJNI.cpp"
POKE_HEADER = "Sources/CPokeCore/include/pokecore.h"
for rel in (DS_SESSION_KT, DS_SCRIPT_KT, DS_JNI_CPP, POKE_HEADER):
    if not os.path.exists(rel):
        print("!! %s is missing; refusing to report a pass" % rel)
        sys.exit(1)

ds_session = strip_kt(read(DS_SESSION_KT))
poke_header = read(POKE_HEADER)
want_ds = {k: int(v) for k, v in
           re.findall(r"#define\s+POKE_BTN_(\w+)\s+(\d+)", poke_header)}
want_ds.pop("COUNT", None)  # a count, not a button; DsKeys holds buttons
want_ds.pop("EXT_COUNT", None)
# The Nintendo 64's names for two of the extended slots (POKE_BTN_N64_C_UP,
# POKE_BTN_N64_L): aliases of slots 12 and 13, checked in section 12c.
want_n64_ext = {k[len("N64_"):]: want_ds.pop(k) for k in list(want_ds)
                if k.startswith("N64_")}
# The extended slots (POKE_BTN_L2..R3, past POKE_BTN_COUNT) exist only on
# the PlayStation's pad; the twelve-button consoles hold the shared twelve.
want_ext = {k: v for k, v in want_ds.items() if v >= 12}
for k in want_ext:
    want_ds.pop(k)
want_all = dict(want_ds, **want_ext)
block = re.search(r"object\s+DsKeys\s*\{(.*?)\n\}", ds_session, re.S)
if not block:
    bad("DsKeys is defined", "no `object DsKeys {` found")
else:
    got_ds = {k: int(v) for k, v in
              re.findall(r"const\s+val\s+(\w+)\s*=\s*(\d+)", block.group(1))}
    if got_ds == want_ds and len(want_ds) == 12:
        ok("the DS button ids match pokecore.h exactly (%d buttons)"
           % len(want_ds))
    else:
        diff = {k: (got_ds.get(k), v) for k, v in want_ds.items()
                if got_ds.get(k) != v}
        bad("the DS button ids match pokecore.h exactly",
            "differs: %s" % diff)

ds_kt = read(DS_SCRIPT_KT)
ds_jni = read(DS_JNI_CPP)
ds_jni_symbols = set(re.findall(r"Java_[A-Za-z0-9_]+", ds_jni))
ds_externals = re.findall(r"external\s+fun\s+(\w+)\s*\(", ds_kt)
unbound = []
for name in ds_externals:
    simple = ("Java_me_magnum_melonds_accessibility_"
              "DsAccessibilityScript_" + name)
    if simple not in ds_jni_symbols:
        unbound.append(name)
if ds_externals and not unbound:
    ok("every DS external fun has its exact JNI symbol (%d)"
       % len(ds_externals))
else:
    bad("every DS external fun has its exact JNI symbol",
        "unbound: %s" % unbound)

if ("coreAvailable" in ds_session and "isCoreLinked" in ds_session
        and "UnsatisfiedLinkError" in ds_session):
    ok("DS availability is the guarded native probe "
       "(the cores share one .so)")
else:
    bad("DS availability is the guarded native probe",
        "the probe must reach the JNI existence check behind an "
        "UnsatisfiedLinkError catch; the package cannot tell the "
        "cores apart")

# The raw screen, like section 9's routing check (the stripped screen
# loses the span after the picker's MIME string).
if "DsGameSession.start(" in read(SCREEN_KT) and '"nds"' in ds_kt:
    ok("the launcher routes DS cartridges (.nds) to the DS session")
else:
    bad("the launcher routes DS cartridges (.nds) to the DS session",
        "no DsGameSession.start in the screen, or the DS extension "
        "set lost nds")

cmd_block = re.search(r"object\s+DsAdapterCommands\s*\{(.*?)\n\}",
                      ds_session, re.S)
if not cmd_block:
    bad("DsAdapterCommands is defined",
        "no `object DsAdapterCommands {` found")
else:
    got_cmds = {k: int(v) for k, v in
                re.findall(r"const\s+val\s+(\w+)\s*=\s*(\d+)",
                           cmd_block.group(1))}
    wrong = {}
    for k, v in got_cmds.items():
        match = [n for n in enum_names if snake(n) == k]
        if not match or enum_value[match[0]] != v:
            wrong[k] = (v, enum_value.get(match[0]) if match else None)
    if got_cmds and not wrong and got_cmds.get("STOP_SPEECH") == 37:
        ok("every DsAdapterCommands value matches adapter.h's enum "
           "(%d commands)" % len(got_cmds))
    else:
        bad("every DsAdapterCommands value matches adapter.h's enum",
            "wrong: %s" % wrong)

if ("OGA_DS_GLUE" in overlay_sh and "DsSessionJNI" in overlay_sh
        and "ds-glue" in overlay_sh):
    ok("the overlay stages the DS host and wires it into the frontend target")
else:
    bad("the overlay stages the DS host and wires it into the frontend target",
        "section 9's staging/CMake wiring is missing from "
        "android-apply-overlay.sh")

# Reused frontends must not keep a stale translation-unit list: section 9
# reconciles the anchored OGA_DS_GLUE block on every run and verifies that
# its ds-glue entries equal the staged list written by the staging loop.
if ("OGA_DS_GLUE_BEGIN" in overlay_sh and "OGA_DS_GLUE_END" in overlay_sh
        and "reconciled" in overlay_sh
        and ".oga-tus.list" in overlay_sh
        and "do not match the staged list" in overlay_sh
        and "if grep -q 'OGA_DS_GLUE'" not in overlay_sh):
    ok("section 9 reconciles the anchored OGA_DS_GLUE block and checks it against the staged TU list")
else:
    bad("section 9 reconciles the anchored OGA_DS_GLUE block and checks it against the staged TU list",
        "android-apply-overlay.sh must replace an existing OGA_DS_GLUE block "
        "(anchors OGA_DS_GLUE_BEGIN/OGA_DS_GLUE_END) and verify its ds-glue "
        "entries against the staged list")

if ("not in the Android build yet" not in games_screen
        and "Nintendo DS games run in this Android build" in games_screen
        and "Load this game" in games_screen):
    ok("the game library's DS page says DS games run in this build "
       "and offers Load")
else:
    bad("the game library's DS page says DS games run in this build "
        "and offers Load",
        "the platform line is stale, or the DS Load button is missing")

activity_raw = read(ACTIVITY_KT)
if ("AccessibilityScript.speechBridge(app)" in ds_session
        and "storedAnnouncementView" in ds_session
        and "DsGameSession.attachAnnouncementView" in activity_raw
        and "DsGameSession.isRunning" in activity_raw):
    ok("the DS session builds the shared speech bridge and the "
       "launcher guard covers it")
else:
    bad("the DS session builds the shared speech bridge and the "
        "launcher guard covers it",
        "without the bridge built at DS start, the view re-forward and "
        "the widened announce guard, launcher lines during DS play "
        "reach no voice")

# ---- 12. THE GENESIS SESSION: BUTTON SLOTS, JNI, ROUTING, THE HONEST PAGE ---
# Parity stage 6 (Genesis half) adds a fourth session beside GB, PSP and
# DS, over the same shared Core host: pokecore routes the cartridge to
# the Genesis Plus GX backend (Core/genesis_core.cpp). The defect
# classes are the DS ones, with Genesis twists:
#  * The button ids are the shared pad's POKE_BTN_* slots carrying
#    GENESIS names (Mode rides Select, X rides L, Z rides R, C rides
#    X), so they are checked against pokecore.h AND against the core's
#    own translation table (Core/oga_core.cpp's kGenButton) and the
#    wrapper's GEN_BTN_* defines: the three must agree, or a name on
#    the screen is a different button in the game.
#  * Availability is the guarded native probe, as ever.
#  * The overlay must actually stage and wire the core (its section
#    10): a Genesis page over an unwired core is sections 7-8's defect
#    wearing a Genesis badge.
#  * The page must stay HONEST: Genesis has no reader, so there is no
#    reader group to render, the library carries no Genesis entry
#    (section 7's count, with kSegaGenesis among the excluded console
#    rows), and Where Am I answers with the no-reader line.
GEN_SESSION_KT = "app/src/main/java/com/devin/opengameaccess/GenesisGameSession.kt"
GEN_SCRIPT_KT = ("app/native-overlay/app/src/main/java/me/magnum/melonds/"
                 "accessibility/GenesisAccessibilityScript.kt")
GEN_JNI_CPP = "app/native-overlay/app/src/main/cpp/GenesisSessionJNI.cpp"
GEN_CORE_H = "Core/genesis_core.h"
OGA_CORE_CPP = "Core/oga_core.cpp"
CONTROLLER_KT = "app/src/main/java/com/devin/opengameaccess/ControllerInput.kt"
for rel in (GEN_SESSION_KT, GEN_SCRIPT_KT, GEN_JNI_CPP, GEN_CORE_H,
            OGA_CORE_CPP, CONTROLLER_KT):
    if not os.path.exists(rel):
        print("!! %s is missing; refusing to report a pass" % rel)
        sys.exit(1)

gen_session = strip_kt(read(GEN_SESSION_KT))
# The Genesis names and the shared slots they ride (Core/systems.cpp's
# Genesis table, Core/oga_core.cpp's translation comments).
GEN_SLOTS = {"A": "A", "B": "B", "MODE": "SELECT", "START": "START",
             "RIGHT": "RIGHT", "LEFT": "LEFT", "UP": "UP", "DOWN": "DOWN",
             "Z": "R", "X": "L", "C": "X", "Y": "Y"}
block = re.search(r"object\s+GenesisKeys\s*\{(.*?)\n\}", gen_session, re.S)
if not block:
    bad("GenesisKeys is defined", "no `object GenesisKeys {` found")
else:
    got_gen = {k: int(v) for k, v in
               re.findall(r"const\s+val\s+(\w+)\s*=\s*(\d+)", block.group(1))}
    wrong = {k: (got_gen.get(k), want_ds[slot])
             for k, slot in GEN_SLOTS.items()
             if got_gen.get(k) != want_ds[slot]}
    if not wrong and len(got_gen) == 12:
        ok("the Genesis button ids are the shared slots their names "
           "ride (%d buttons)" % len(got_gen))
    else:
        bad("the Genesis button ids are the shared slots their names ride",
            "differs: %s" % wrong)

# The core's own translation (oga_core.cpp's kGenButton, indexed by the
# shared slot) must land every GenesisKeys slot on the GEN_BTN_* of the
# same name, and that define must exist in genesis_core.h.
gen_core_h = read(GEN_CORE_H)
gen_btns = {k: int(v) for k, v in
            re.findall(r"#define\s+GEN_BTN_(\w+)\s+(\d+)", gen_core_h)}
table = re.search(r"kGenButton\[12\]\s*=\s*\{(.*?)\};",
                  read(OGA_CORE_CPP), re.S)
table_names = re.findall(r"GEN_BTN_(\w+)", table.group(1)) if table else []
wrong = {}
if len(table_names) != 12:
    wrong["table"] = table_names
else:
    for name, slot in GEN_SLOTS.items():
        idx = want_ds[slot]
        if table_names[idx] != name or name not in gen_btns:
            wrong[name] = (table_names[idx], gen_btns.get(name))
if not wrong:
    ok("the core's Genesis translation table lands every slot on the "
       "same-named GEN_BTN_*")
else:
    bad("the core's Genesis translation table lands every slot on the "
        "same-named GEN_BTN_*", "differs: %s" % wrong)

gen_kt = read(GEN_SCRIPT_KT)
gen_jni = read(GEN_JNI_CPP)
gen_jni_symbols = set(re.findall(r"Java_[A-Za-z0-9_]+", gen_jni))
gen_externals = re.findall(r"external\s+fun\s+(\w+)\s*\(", gen_kt)
unbound = []
for name in gen_externals:
    simple = ("Java_me_magnum_melonds_accessibility_"
              "GenesisAccessibilityScript_" + name)
    if simple not in gen_jni_symbols:
        unbound.append(name)
if gen_externals and not unbound:
    ok("every Genesis external fun has its exact JNI symbol (%d)"
       % len(gen_externals))
else:
    bad("every Genesis external fun has its exact JNI symbol",
        "unbound: %s" % unbound)

if ("coreAvailable" in gen_session and "isCoreLinked" in gen_session
        and "UnsatisfiedLinkError" in gen_session):
    ok("Genesis availability is the guarded native probe "
       "(the cores share one .so)")
else:
    bad("Genesis availability is the guarded native probe",
        "the probe must reach the JNI existence check behind an "
        "UnsatisfiedLinkError catch; the package cannot tell the "
        "cores apart")

screen_raw = read(SCREEN_KT)
if "GenesisGameSession.start(" in screen_raw and '"md"' in gen_kt:
    ok("the launcher routes Genesis cartridges (.md) to the Genesis "
       "session")
else:
    bad("the launcher routes Genesis cartridges (.md) to the Genesis "
        "session",
        "no GenesisGameSession.start in the screen, or the Genesis "
        "extension set lost md")

if ("oga-gpgx" in overlay_sh and "oga-genesis-glue" in overlay_sh
        and "GenesisSessionJNI" in overlay_sh):
    ok("the overlay stages the Genesis core and wires it into the "
       "frontend")
else:
    bad("the overlay stages the Genesis core and wires it into the "
        "frontend",
        "section 10's staging/CMake wiring is missing from "
        "android-apply-overlay.sh")

if ("GenesisGameSession.attachAnnouncementView" in activity_raw
        and "GenesisGameSession.isRunning" in activity_raw):
    ok("the Genesis session builds the shared speech bridge and the "
       "launcher guard covers it")
else:
    bad("the Genesis session builds the shared speech bridge and the "
        "launcher guard covers it",
        "without the bridge built at Genesis start, the view "
        "re-forward and the widened announce guard, launcher lines "
        "during Genesis play reach no voice")

screen_kt = strip_kt(read(SCREEN_KT))
# The picture branch is checked against the RAW screen, like section
# 11's routing check: the stripped screen loses the span after the
# picker's MIME string ("*/*" reads as a comment opener to the naive
# stripper), and the GamePicture block sits inside that span.
if ("BackHandler(enabled = genesisRunning)" in screen_kt
        and "GenesisGameSession.currentFrame()" in screen_raw
        and "QuitGenesisGame(GenesisGameSession" in screen_kt):
    ok("the Genesis page quits on Back, shows the game picture and "
       "quits with a save first")
else:
    bad("the Genesis page quits on Back, shows the game picture and "
        "quits with a save first",
        "the Back handler, the GamePicture Genesis branch or the "
        "quit-with-save control is missing")

# ⛔ THE HONEST PAGE: no Genesis reader exists, so no reader group may
# be rendered for it. If a real Genesis reader lands one day, this
# check is removed in the same commit that adds its group — the
# deliberate second step, not a silent deletion.
if "GenesisReaderGroup" not in screen_kt and "genesisRunning ->" in screen_kt:
    ok("the Genesis page offers no reader group and answers Where "
       "Am I honestly")
else:
    bad("the Genesis page offers no reader group and answers Where "
        "Am I honestly",
        "a GenesisReaderGroup appeared (no Genesis reader exists), "
        "or the Where Am I arm lost its honest line")

controller_kt = strip_kt(read(CONTROLLER_KT))
if ("EmuButton.Genesis" in controller_kt
        and "GenesisKeys.MODE" in controller_kt
        and "GenesisKeys.X" in controller_kt
        and "GenesisKeys.Z" in controller_kt
        and "GenesisGameSession.pressButton" in controller_kt):
    ok("the controller layer drives Genesis (Mode on Select, X on "
       "L1, Z on R1)")
else:
    bad("the controller layer drives Genesis (Mode on Select, X on "
        "L1, Z on R1)",
        "the Genesis arm of ControllerInput is missing or its "
        "shoulder/Select mapping moved")


# ---- 12b. THE PLAYSTATION SESSION: BUTTON SLOTS, JNI, ROUTING, THE PAGE ----
# The Genesis section's checks, over the PlayStation session that the
# PCSX ReARMed backend (Core/ps1_core.cpp) sits behind. Twists:
#  * The slots carry Sony names (Cross on A, Circle on B, Triangle on X,
#    Square on Y, L1 on L, R1 on R), checked against pokecore.h AND the
#    core's kPs1Button table AND ps1_core.h's PS1_BTN_* defines.
#  * The overlay builds the core 64-bit only (section 10b) and must put
#    the JNI surface in the frontend target under the same gate.
#  * The pick of a PlayStation BIOS is an import, never a pending game,
#    and it must be tested BEFORE routing: Genesis claims .bin.
#  * The page stays honest: no PlayStation reader exists.
PS1_SESSION_KT = "app/src/main/java/com/devin/opengameaccess/Ps1GameSession.kt"
PS1_SCRIPT_KT = ("app/native-overlay/app/src/main/java/me/magnum/melonds/"
                 "accessibility/Ps1AccessibilityScript.kt")
PS1_RESOLVER_KT = ("app/native-overlay/app/src/main/java/me/magnum/melonds/"
                   "accessibility/Ps1RomResolver.kt")
PS1_JNI_CPP = "app/native-overlay/app/src/main/cpp/Ps1SessionJNI.cpp"
PS1_CORE_H = "Core/ps1_core.h"
for rel in (PS1_SESSION_KT, PS1_SCRIPT_KT, PS1_RESOLVER_KT, PS1_JNI_CPP,
            PS1_CORE_H):
    if not os.path.exists(rel):
        print("!! %s is missing; refusing to report a pass" % rel)
        sys.exit(1)

ps1_session = strip_kt(read(PS1_SESSION_KT))
PS1_SLOTS = {"CROSS": "A", "CIRCLE": "B", "SELECT": "SELECT",
             "START": "START", "RIGHT": "RIGHT", "LEFT": "LEFT",
             "UP": "UP", "DOWN": "DOWN", "R1": "R", "L1": "L",
             "TRIANGLE": "X", "SQUARE": "Y",
             "L2": "L2", "R2": "R2", "L3": "L3", "R3": "R3"}
block = re.search(r"object\s+Ps1Keys\s*\{(.*?)\}", ps1_session, re.S)
if not block:
    bad("Ps1Keys is defined", "no `object Ps1Keys {` found")
else:
    got_ps1 = {k: int(v) for k, v in
               re.findall(r"const\s+val\s+(\w+)\s*=\s*(\d+)", block.group(1))}
    wrong = {k: (got_ps1.get(k), want_all.get(slot))
             for k, slot in PS1_SLOTS.items()
             if got_ps1.get(k) != want_all.get(slot)}
    if not wrong and len(got_ps1) == 16 and len(want_ext) == 4:
        ok("the PlayStation button ids are the shared slots their names "
           "ride (%d buttons)" % len(got_ps1))
    else:
        bad("the PlayStation button ids are the shared slots their names "
            "ride", "differs: %s (count %d)" % (wrong, len(got_ps1)))

ps1_btns = {k: int(v) for k, v in
            re.findall(r"#define\s+PS1_BTN_(\w+)\s+(\d+)", read(PS1_CORE_H))}
table = re.search(r"kPs1Button\[POKE_BTN_EXT_COUNT\]\s*=\s*\{(.*?)\};",
                  read(OGA_CORE_CPP), re.S)
table_names = re.findall(r"PS1_BTN_(\w+)", table.group(1)) if table else []
wrong = {}
if len(table_names) != 16:
    wrong["table"] = table_names
else:
    for name, slot in PS1_SLOTS.items():
        idx = want_all[slot]
        if table_names[idx] != name or name not in ps1_btns:
            wrong[name] = (table_names[idx], ps1_btns.get(name))
if not wrong:
    ok("the core's PlayStation translation table lands every slot on "
       "the same-named PS1_BTN_*")
else:
    bad("the core's PlayStation translation table lands every slot on "
        "the same-named PS1_BTN_*", "differs: %s" % wrong)

ps1_kt = read(PS1_SCRIPT_KT)
ps1_jni_symbols = set(re.findall(r"Java_[A-Za-z0-9_]+", read(PS1_JNI_CPP)))
ps1_externals = re.findall(r"external\s+fun\s+(\w+)\s*\(", ps1_kt)
unbound = [n for n in ps1_externals
           if ("Java_me_magnum_melonds_accessibility_"
               "Ps1AccessibilityScript_" + n) not in ps1_jni_symbols]
if ps1_externals and not unbound:
    ok("every PlayStation external fun has its exact JNI symbol (%d)"
       % len(ps1_externals))
else:
    bad("every PlayStation external fun has its exact JNI symbol",
        "unbound: %s" % unbound)

if ("coreAvailable" in ps1_session and "isCoreLinked" in ps1_session
        and "UnsatisfiedLinkError" in ps1_session):
    ok("PlayStation availability is the guarded native probe")
else:
    bad("PlayStation availability is the guarded native probe",
        "the probe must reach the JNI existence check behind an "
        "UnsatisfiedLinkError catch")

if "Ps1GameSession.start(" in screen_raw and '"chd"' in ps1_kt:
    ok("the launcher routes PlayStation discs (.chd) to the PlayStation "
       "session")
else:
    bad("the launcher routes PlayStation discs (.chd) to the PlayStation "
        "session",
        "no Ps1GameSession.start in the screen, or the extension set "
        "lost chd")

# The disc sniff: a .iso/.pbp/.bin is read for a PlayStation header (the
# core resolver's own test, through JNI) before the by-name registry lookup
# gives it to PSP or Genesis.
sniff_at = screen_raw.find("Ps1GameSession.isPs1Disc(context, uri, extension)")
reg_route_at = screen_raw.find("SystemRegistry.systemIdForExtension(extension)")
ps1_jni_raw = read(PS1_JNI_CPP)
if (0 <= sniff_at < reg_route_at
        and "oga_disc_header_is_ps1(" in ps1_jni_raw
        and re.search(r'SNIFFED_EXTENSIONS\s*=\s*setOf\("iso",\s*"pbp",\s*"bin"\)', ps1_kt)):
    ok("a .iso, .pbp or .bin is read for a PlayStation header before the "
       "PSP or Genesis claims it")
else:
    bad("a .iso, .pbp or .bin is read for a PlayStation header before the "
        "PSP or Genesis claims it",
        "the launcher's sniff call, its place before the by-name registry "
        "routing, or the JNI's shared-Core test is missing")

# A cue sheet's tracks: the folder picker answers needsFolder and the
# grant is kept, so the resolver can copy the listed files.
ps1_resolver = read("app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/Ps1RomResolver.kt")
if ("ActivityResultContracts.OpenDocumentTree()" in screen_raw
        and "Ps1GameSession.needsFolder" in screen_raw
        and "takePersistableUriPermission" in ps1_resolver
        and "persistedUriPermissions" in ps1_resolver
        and "needsFolder = true" in ps1_resolver):
    ok("a .cue, .m3u or .ccd asks for its folder once and copies the "
       "files it lists from the kept grant")
else:
    bad("a .cue, .m3u or .ccd asks for its folder once and copies the "
        "files it lists from the kept grant",
        "the folder picker, the needsFolder answer or the kept tree grant "
        "is missing")

# PAL speed: the clock paces by the disc's own rate, not a fixed NTSC one.
clock = re.search(r"fun\s+rememberPs1FrameClock.*?\n\}", ps1_session, re.S)
if (clock and "Ps1GameSession.frameRate" in clock.group(0)
        and "59.94" not in clock.group(0)
        and "Ps1AccessibilityScript.frameRate()" in ps1_session):
    ok("the PlayStation frame clock paces by the disc's own rate (PAL at 50)")
else:
    bad("the PlayStation frame clock paces by the disc's own rate (PAL at 50)",
        "the clock is fixed, or the rate is never read from the core")

# The DualShock's extras reach the game from a controller.
ctrl = strip_kt(read("app/src/main/java/com/devin/opengameaccess/ControllerInput.kt"))
if all(t in ctrl for t in ("EmuButton.Ps1(Ps1Keys.L2)", "EmuButton.Ps1(Ps1Keys.R2)",
                           "EmuButton.Ps1(Ps1Keys.L3)", "EmuButton.Ps1(Ps1Keys.R3)",
                           "Ps1GameSession.setStick(0", "Ps1GameSession.setStick(",
                           "MotionEvent.AXIS_RZ")):
    ok("a controller's L2, R2, L3, R3 and both sticks reach the PlayStation")
else:
    bad("a controller's L2, R2, L3, R3 and both sticks reach the PlayStation",
        "a trigger, a stick click or a stick is not routed to Ps1Keys")
if all(('"%s", session, Ps1Keys.%s' % (n, n)) in screen_kt for n in ("L2", "R2", "L3", "R3")):
    ok("the PlayStation page has L2, R2, L3 and R3 buttons")
else:
    bad("the PlayStation page has L2, R2, L3 and R3 buttons", "one is missing")

bios_at = screen_raw.find("Ps1GameSession.isBiosName(pickedName)")
if (bios_at >= 0 and reg_route_at > bios_at
        and "Ps1GameSession.importBios(" in screen_raw):
    ok("a picked PlayStation BIOS is imported, and tested before the "
       "Genesis .bin routing")
else:
    bad("a picked PlayStation BIOS is imported, and tested before the "
        "Genesis .bin routing",
        "the BIOS test is missing or comes after the by-name registry claims .bin")

ps1_cmake = re.search(r"OGA_PS1.*?endif", overlay_sh, re.S)
if ("oga-pcsx" in overlay_sh and "oga-ps1-glue" in overlay_sh
        and ps1_cmake and "Ps1SessionJNI.cpp" in ps1_cmake.group(0)
        and "armeabi-v7a" in ps1_cmake.group(0)):
    ok("the overlay builds the PlayStation core and puts its JNI surface "
       "in the frontend, 64-bit only")
else:
    bad("the overlay builds the PlayStation core and puts its JNI surface "
        "in the frontend, 64-bit only",
        "section 10b's staging or the gated Ps1SessionJNI.cpp source is "
        "missing from android-apply-overlay.sh")

if ("Ps1GameSession.attachAnnouncementView" in activity_raw
        and "Ps1GameSession.isRunning" in activity_raw
        and "Ps1GameSession.stop()" in activity_raw):
    ok("the PlayStation session builds the shared speech bridge, the "
       "launcher guard covers it and the Activity stops it")
else:
    bad("the PlayStation session builds the shared speech bridge, the "
        "launcher guard covers it and the Activity stops it",
        "the view attach, the widened guard or the onDestroy stop is "
        "missing from MainActivity")

if ("BackHandler(enabled = ps1Running)" in screen_kt
        and "Ps1GameSession.currentFrame()" in screen_raw
        and "QuitPs1Game(Ps1GameSession" in screen_kt):
    ok("the PlayStation page quits on Back, shows the game picture and "
       "quits with a save first")
else:
    bad("the PlayStation page quits on Back, shows the game picture and "
        "quits with a save first",
        "the Back handler, the GamePicture branch or the quit control "
        "is missing")

if ("Ps1ReaderGroup" in screen_kt
        and "fun sendAdapterCommand" in ps1_session
        and "Ps1GameSession.sendAdapterCommand(" in screen_raw
        and "ps1Running ->" in screen_kt):
    ok("the PlayStation page offers Ps1ReaderGroup when a game reader "
       "supports commands and answers Where Am I")
else:
    bad("the PlayStation page offers Ps1ReaderGroup when a game reader "
        "supports commands and answers Where Am I",
        "Ps1ReaderGroup, Ps1GameSession.sendAdapterCommand, or the Where "
        "Am I arm is missing")

if ("EmuButton.Ps1" in controller_kt
        and "Ps1Keys.L1" in controller_kt and "Ps1Keys.R1" in controller_kt
        and "Ps1Keys.CROSS" in controller_kt
        and "Ps1Keys.SELECT" in controller_kt
        and "Ps1GameSession.pressButton" in controller_kt):
    ok("the controller layer drives PlayStation (Cross south, L1/R1, "
       "Select)")
else:
    bad("the controller layer drives PlayStation (Cross south, L1/R1, "
        "Select)",
        "the PlayStation arm of ControllerInput is missing or moved")

# ---- 12c. THE NINTENDO 64 SESSION: SLOTS, JNI, STICK, ROUTING, THE PAGE ---
# Section 12b's checks over the Nintendo 64 session that the
# Mupen64Plus-Next backend (Core/n64_core.cpp) sits behind. Twists:
#  * The slots carry N64 names (Z on L, C-down on Select, C-left on X,
#    C-right on Y), checked against pokecore.h AND the core's kN64Button
#    table AND n64_core.h's N64_BTN_* defines.
#  * The analog stick is its own JNI call (poke_set_analog), and the
#    controller layer must send the left stick there while N64 runs.
#  * Frames run on the session's own thread, never a Compose frame clock,
#    and everything that touches the whole core between frames is locked.
#  * The overlay builds the core 64-bit only (section 10c) and must put
#    the JNI surface in the frontend target under the same gate.
#  * The page stays honest: no Nintendo 64 reader exists.
N64_SESSION_KT = "app/src/main/java/com/devin/opengameaccess/N64GameSession.kt"
N64_SCRIPT_KT = ("app/native-overlay/app/src/main/java/me/magnum/melonds/"
                 "accessibility/N64AccessibilityScript.kt")
N64_RESOLVER_KT = ("app/native-overlay/app/src/main/java/me/magnum/melonds/"
                   "accessibility/N64RomResolver.kt")
N64_JNI_CPP = "app/native-overlay/app/src/main/cpp/N64SessionJNI.cpp"
N64_CORE_H = "Core/n64_core.h"
for rel in (N64_SESSION_KT, N64_SCRIPT_KT, N64_RESOLVER_KT, N64_JNI_CPP,
            N64_CORE_H):
    if not os.path.exists(rel):
        print("!! %s is missing; refusing to report a pass" % rel)
        sys.exit(1)

n64_session = strip_kt(read(N64_SESSION_KT))
N64_SLOTS = {"A": "A", "B": "B", "C_DOWN": "SELECT", "START": "START",
             "RIGHT": "RIGHT", "LEFT": "LEFT", "UP": "UP", "DOWN": "DOWN",
             "R": "R", "Z": "L", "C_LEFT": "X", "C_RIGHT": "Y"}
# C-up and the N64's own L ride the extended slots, under pokecore.h's own
# N64 names (POKE_BTN_N64_C_UP / POKE_BTN_N64_L).
N64_EXT_SLOTS = {"C_UP": "C_UP", "L": "L"}
want_n64 = {k: want_ds[slot] for k, slot in N64_SLOTS.items()}
want_n64.update({k: want_n64_ext.get(slot) for k, slot in N64_EXT_SLOTS.items()})
block = re.search(r"object\s+N64Keys\s*\{(.*?)\}", n64_session, re.S)
if not block:
    bad("N64Keys is defined", "no `object N64Keys {` found")
else:
    got_n64 = {k: int(v) for k, v in
               re.findall(r"const\s+val\s+(\w+)\s*=\s*(\d+)", block.group(1))}
    wrong = {k: (got_n64.get(k), v) for k, v in want_n64.items()
             if v is None or got_n64.get(k) != v}
    if not wrong and len(got_n64) == 14:
        ok("the Nintendo 64 button ids are the shared slots their names "
           "ride (%d buttons)" % len(got_n64))
    else:
        bad("the Nintendo 64 button ids are the shared slots their names "
            "ride", "differs: %s (count %d)" % (wrong, len(got_n64)))

n64_btns = {k: int(v) for k, v in
            re.findall(r"#define\s+N64_BTN_(\w+)\s+(\d+)", read(N64_CORE_H))}
table = re.search(r"kN64Button\[14\]\s*=\s*\{(.*?)\};",
                  read(OGA_CORE_CPP), re.S)
table_names = re.findall(r"N64_BTN_(\w+)", table.group(1)) if table else []
wrong = {}
if len(table_names) != 14:
    wrong["table"] = table_names
else:
    for name, idx in want_n64.items():
        if idx is None or table_names[idx] != name or name not in n64_btns:
            wrong[name] = (table_names[idx] if idx is not None else None, n64_btns.get(name))
if not wrong:
    ok("the core's Nintendo 64 translation table lands every slot on "
       "the same-named N64_BTN_*")
else:
    bad("the core's Nintendo 64 translation table lands every slot on "
        "the same-named N64_BTN_*", "differs: %s" % wrong)

n64_kt = read(N64_SCRIPT_KT)
n64_jni_raw = read(N64_JNI_CPP)
n64_jni_symbols = set(re.findall(r"Java_[A-Za-z0-9_]+", n64_jni_raw))
n64_externals = re.findall(r"external\s+fun\s+(\w+)\s*\(", n64_kt)
unbound = [n for n in n64_externals
           if ("Java_me_magnum_melonds_accessibility_"
               "N64AccessibilityScript_" + n) not in n64_jni_symbols]
if n64_externals and not unbound:
    ok("every Nintendo 64 external fun has its exact JNI symbol (%d)"
       % len(n64_externals))
else:
    bad("every Nintendo 64 external fun has its exact JNI symbol",
        "unbound: %s" % unbound)

if ("nativeN64SetStick" in n64_externals
        and "poke_set_analog(" in n64_jni_raw):
    ok("the Nintendo 64 stick reaches the core's analog input")
else:
    bad("the Nintendo 64 stick reaches the core's analog input",
        "nativeN64SetStick is missing, or its JNI body does not call "
        "poke_set_analog")

if ("coreAvailable" in n64_session and "isCoreLinked" in n64_session
        and "UnsatisfiedLinkError" in n64_session):
    ok("Nintendo 64 availability is the guarded native probe")
else:
    bad("Nintendo 64 availability is the guarded native probe",
        "the probe must reach the JNI existence check behind an "
        "UnsatisfiedLinkError catch")

frame_body = re.search(r"fun\s+frameLoop\(.*?\n    \}\n", n64_session, re.S)
locked = all(re.search(r"fun\s+%s\(.*?synchronized\s*\(\s*frameLock\s*\)" % f,
                       n64_session, re.S)
             for f in ("saveState", "loadState", "currentFrame"))
if (frame_body and "synchronized(frameLock)" in frame_body.group(0)
        and "runFrame()" in frame_body.group(0) and locked
        and "rememberN64FrameClock" not in screen_kt
        and "stopFrameLoop()" in n64_session):
    ok("Nintendo 64 frames run on the session's own thread, locked "
       "against the picture and the savestates")
else:
    bad("Nintendo 64 frames run on the session's own thread, locked "
        "against the picture and the savestates",
        "the frame loop, its lock, the locked whole-core calls or the "
        "joined stop is missing (or a Compose clock came back)")

if "N64GameSession.start(" in screen_raw and '"z64"' in n64_kt:
    ok("the launcher routes Nintendo 64 cartridges (.z64) to the "
       "Nintendo 64 session")
else:
    bad("the launcher routes Nintendo 64 cartridges (.z64) to the "
        "Nintendo 64 session",
        "no N64GameSession.start in the screen, or the extension set "
        "lost z64")

n64_cmake = re.search(r"OGA_N64.*?endif", overlay_sh, re.S)
if ("oga-n64-glue" in overlay_sh and "n64-android-cmake.py" in overlay_sh
        and n64_cmake and "N64SessionJNI.cpp" in n64_cmake.group(0)
        and "armeabi-v7a" in n64_cmake.group(0)):
    ok("the overlay builds the Nintendo 64 core and puts its JNI surface "
       "in the frontend, 64-bit only")
else:
    bad("the overlay builds the Nintendo 64 core and puts its JNI surface "
        "in the frontend, 64-bit only",
        "section 10c's staging or the gated N64SessionJNI.cpp source is "
        "missing from android-apply-overlay.sh")

if ("N64GameSession.attachAnnouncementView" in activity_raw
        and "N64GameSession.isRunning" in activity_raw
        and "N64GameSession.stop()" in activity_raw):
    ok("the Nintendo 64 session builds the shared speech bridge, the "
       "launcher guard covers it and the Activity stops it")
else:
    bad("the Nintendo 64 session builds the shared speech bridge, the "
        "launcher guard covers it and the Activity stops it",
        "the view attach, the widened guard or the onDestroy stop is "
        "missing from MainActivity")

if ("BackHandler(enabled = n64Running)" in screen_kt
        and "N64GameSession.currentFrame()" in screen_raw
        and "QuitN64Game(N64GameSession" in screen_kt
        and "N64StickButtons(N64GameSession)" in screen_kt):
    ok("the Nintendo 64 page quits on Back, shows the game picture, has "
       "the stick and quits with a save first")
else:
    bad("the Nintendo 64 page quits on Back, shows the game picture, has "
        "the stick and quits with a save first",
        "the Back handler, the GamePicture branch, the stick or the quit "
        "control is missing")

if "N64ReaderGroup" not in screen_kt and "n64Running ->" in screen_kt:
    ok("the Nintendo 64 page offers no reader group and answers Where "
       "Am I honestly")
else:
    bad("the Nintendo 64 page offers no reader group and answers Where "
        "Am I honestly",
        "an N64ReaderGroup appeared (no Nintendo 64 reader exists), or "
        "the Where Am I arm is missing")

if ("EmuButton.N64" in controller_kt
        and "N64Keys.Z" in controller_kt and "N64Keys.R" in controller_kt
        and "N64Keys.A" in controller_kt
        and "N64Keys.C_DOWN" in controller_kt
        and "N64GameSession.pressButton" in controller_kt
        and "N64GameSession.setStick" in controller_kt):
    ok("the controller layer drives Nintendo 64 (A south, Z/R, C-down, "
       "the analog stick)")
else:
    bad("the controller layer drives Nintendo 64 (A south, Z/R, C-down, "
        "the analog stick)",
        "the Nintendo 64 arm of ControllerInput is missing or moved")


# ---- 13. THE MESEN SESSION: BUTTON IDS, JNI, READER SETS, THE PAGES -----
# Parity stage 5 adds a fourth session beside GB, PSP and DS, over the
# SAME shared Core host (Core/pokecore.cpp): its NES and SNES branches,
# driving the MesenCE glue (Core/mesen_core.cpp / Core/snes_core.cpp)
# that the overlay's section 11 now builds. The same defect classes
# apply, with Mesen twists:
#  * The button ids index the shared pad table, so they are checked
#    against pokecore.h's POKE_BTN_* defines, exactly as the DS ids
#    are (section 11) — the SNES and NES button orders live in the
#    glue, reached through these shared indices.
#  * Presence is a JNI question again: every external the Kotlin
#    declares must resolve to an exact symbol in MesenSessionJNI.cpp,
#    and availability must be the guarded native probe.
#  * The command integers are the same C ABI (adapter.h's enum),
#    mirrored in MesenAdapterCommands and checked the same way
#    (section 10's enum parse and snake() are reused).
#  * The stubs must have let go: DsBackendStubs.cpp used to refuse the
#    NES/SNES ABIs; with the real glue linked into the same .so, a
#    leftover nes_create/snes_create there is a duplicate symbol, and
#    a removed gba_create is a missing refusal. Both directions are
#    checked.
#  * The Lua readers must be wired, not just present: the session
#    stages the reader set the core names (stageReaderSet) and hands
#    its directory over (setScriptDir) between load and start, and
#    the overlay stages the sets from the canonical tree (its
#    section 1c) and builds the cores (its section 11).
#  * The library pages must stop saying NES/SNES "cannot run in this
#    Android build yet": the platform lines claim the build runs
#    them, and canRun lets their Load buttons open the picker.
MESEN_SESSION_KT = "app/src/main/java/com/devin/opengameaccess/MesenGameSession.kt"
MESEN_SCRIPT_KT = ("app/native-overlay/app/src/main/java/me/magnum/melonds/"
                   "accessibility/MesenAccessibilityScript.kt")
MESEN_JNI_CPP = "app/native-overlay/app/src/main/cpp/MesenSessionJNI.cpp"
STUBS_CPP = "app/native-overlay/app/src/main/cpp/DsBackendStubs.cpp"
for rel in (MESEN_SESSION_KT, MESEN_SCRIPT_KT, MESEN_JNI_CPP, STUBS_CPP):
    if not os.path.exists(rel):
        print("!! %s is missing; refusing to report a pass" % rel)
        sys.exit(1)

mesen_session = strip_kt(read(MESEN_SESSION_KT))
block = re.search(r"object\s+MesenKeys\s*\{(.*?)\n\}", mesen_session, re.S)
if not block:
    bad("MesenKeys is defined", "no `object MesenKeys {` found")
else:
    got_mesen = {k: int(v) for k, v in
                 re.findall(r"const\s+val\s+(\w+)\s*=\s*(\d+)",
                            block.group(1))}
    if got_mesen == want_ds and len(want_ds) == 12:
        ok("the Mesen button ids match pokecore.h exactly (%d buttons)"
           % len(want_ds))
    else:
        diff = {k: (got_mesen.get(k), v) for k, v in want_ds.items()
                if got_mesen.get(k) != v}
        bad("the Mesen button ids match pokecore.h exactly",
            "differs: %s" % diff)

mesen_kt = read(MESEN_SCRIPT_KT)
mesen_jni = read(MESEN_JNI_CPP)
mesen_jni_symbols = set(re.findall(r"Java_[A-Za-z0-9_]+", mesen_jni))
mesen_externals = re.findall(r"external\s+fun\s+(\w+)\s*\(", mesen_kt)
unbound = []
for name in mesen_externals:
    simple = ("Java_me_magnum_melonds_accessibility_"
              "MesenAccessibilityScript_" + name)
    if simple not in mesen_jni_symbols:
        unbound.append(name)
if mesen_externals and not unbound:
    ok("every Mesen external fun has its exact JNI symbol (%d)"
       % len(mesen_externals))
else:
    bad("every Mesen external fun has its exact JNI symbol",
        "unbound: %s" % unbound)

if ("coreAvailable" in mesen_session and "isCoreLinked" in mesen_session
        and "UnsatisfiedLinkError" in mesen_session):
    ok("Mesen availability is the guarded native probe "
       "(the cores share one .so)")
else:
    bad("Mesen availability is the guarded native probe",
        "the probe must reach the JNI existence check behind an "
        "UnsatisfiedLinkError catch; the package cannot tell the "
        "cores apart")

if ("MesenGameSession.start(" in read(SCREEN_KT)
        and '"nes"' in mesen_kt and '"sfc"' in mesen_kt):
    ok("the launcher routes NES and SNES cartridges to the Mesen session")
else:
    bad("the launcher routes NES and SNES cartridges to the Mesen session",
        "no MesenGameSession.start in the screen, or the Mesen "
        "extension sets lost nes/sfc")

cmd_block = re.search(r"object\s+MesenAdapterCommands\s*\{(.*?)\n\}",
                      mesen_session, re.S)
if not cmd_block:
    bad("MesenAdapterCommands is defined",
        "no `object MesenAdapterCommands {` found")
else:
    got_cmds = {k: int(v) for k, v in
                re.findall(r"const\s+val\s+(\w+)\s*=\s*(\d+)",
                           cmd_block.group(1))}
    wrong = {}
    for k, v in got_cmds.items():
        match = [n for n in enum_names if snake(n) == k]
        if not match or enum_value[match[0]] != v:
            wrong[k] = (v, enum_value.get(match[0]) if match else None)
    if got_cmds and not wrong and got_cmds.get("STOP_SPEECH") == 37:
        ok("every MesenAdapterCommands value matches adapter.h's enum "
           "(%d commands)" % len(got_cmds))
    else:
        bad("every MesenAdapterCommands value matches adapter.h's enum",
            "wrong: %s" % wrong)

stubs = read(STUBS_CPP)
if ("nes_create" not in stubs and "snes_create" not in stubs
        and "gba_create" not in stubs):
    ok("the backend stubs refuse neither Mesen nor the Game Boy "
       "(both glues are real)")
else:
    bad("the backend stubs refuse neither Mesen nor the Game Boy "
        "(both glues are real)",
        "a leftover nes_create/snes_create/gba_create stub would "
        "duplicate the real symbol in the frontend .so")

if ("OGA_MESEN" in overlay_sh and "MesenSessionJNI" in overlay_sh
        and "mesen/glue" in overlay_sh and "assets/nes-lua" in overlay_sh):
    ok("the overlay builds the MesenCE cores, stages the NES reader "
       "sets and wires the session into the frontend target")
else:
    bad("the overlay builds the MesenCE cores, stages the NES reader "
        "sets and wires the session into the frontend target",
        "section 11's subproject/wiring or section 1c's asset "
        "staging is missing from android-apply-overlay.sh")

if ("stageReaderSet" in mesen_session and "setScriptDir" in mesen_session
        and "readerSet" in mesen_session):
    ok("the Mesen session stages the reader set the core names and "
       "hands its directory over before the start")
else:
    bad("the Mesen session stages the reader set the core names and "
        "hands its directory over before the start",
        "without the staged writable copy and the setScriptDir call "
        "between load and start, the NES Lua readers never load")

games_raw = read(GAMES_SCREEN_KT)
pline_at = games_raw.find("private fun platformLine")
pline_span = games_raw[pline_at:] if pline_at >= 0 else ""
snes_m = re.search(r'"snes"\s*->\s*(.*?)\n\s*"nes"', pline_span, re.S)
nes_m = re.search(r'"nes"\s*->\s*(.*?)\n\s*else', pline_span, re.S)
snes_line = "".join(re.findall(r'"([^"]*)"', snes_m.group(1))) if snes_m else ""
nes_line = "".join(re.findall(r'"([^"]*)"', nes_m.group(1))) if nes_m else ""
can_run_at = games_screen.find("val canRun")
can_run = games_screen[can_run_at:can_run_at + 300] if can_run_at >= 0 else ""
if ("run in this Android build" in snes_line
        and "cannot run" not in snes_line
        and "run in this Android build" in nes_line
        and "cannot run" not in nes_line
        and 'game.console == "nes"' in can_run
        and 'game.console == "snes"' in can_run):
    ok("the game library's NES and SNES pages say their games run in "
       "this build, and their Load buttons open the picker")
else:
    bad("the game library's NES and SNES pages say their games run in "
        "this build, and their Load buttons open the picker",
        "a platform line is stale or canRun excludes them: "
        "snes=%r nes=%r canRun=%r" % (snes_line, nes_line, can_run))

if ("AccessibilityScript.speechBridge(app)" in mesen_session
        and "storedAnnouncementView" in mesen_session
        and "MesenGameSession.attachAnnouncementView" in activity_raw
        and "MesenGameSession.isRunning" in activity_raw):
    ok("the Mesen session builds the shared speech bridge and the "
       "launcher guard covers it")
else:
    bad("the Mesen session builds the shared speech bridge and the "
        "launcher guard covers it",
        "without the bridge built at Mesen start, the view "
        "re-forward and the widened announce guard, launcher lines "
        "during NES/SNES play reach no voice")
if ("nativeMesenSetAlttpAutoWalk" in mesen_externals
        and "poke_set_alttp_auto_walk(" in mesen_jni
        and "setAlttpAutoWalk(" in mesen_session
        and "effectiveAlttpAutoWalk" in mesen_session
        and "ID_ALTTP" in mesen_session):
    ok("the Mesen session pushes ALttP's effective auto-walk setting at start")
else:
    bad("the Mesen session pushes ALttP's effective auto-walk setting at start",
        "nativeMesenSetAlttpAutoWalk -> poke_set_alttp_auto_walk or "
        "MesenGameSession's ID_ALTTP push is missing")
if cmd_block and got_cmds.get("WALK_TOGGLE") == 44:
    ok("MesenAdapterCommands mirrors WalkToggle (44)")
else:
    bad("MesenAdapterCommands mirrors WalkToggle (44)",
        "WALK_TOGGLE = 44 is missing from MesenAdapterCommands")
# ---- 14. THE GAME BOY RUNS ON THE SHARED CORE ------------------------------
# The Android-only Game Boy host (MGBARunner/MGBACore/MGBAScriptJNI) is gone;
# the Game Boy family rides pokecore through GbSessionJNI.cpp, exactly as on
# iOS. Hold the pieces that make that true, and the stop-speech fix that came
# with it:
#  * the overlay stages Core/gba_core.cpp with the rest of the shared-Core
#    glue and lists GbSessionJNI.cpp in the frontend target;
#  * the JNI surface drives pokecore (load, script folder, start), never mGBA;
#  * availability is the guarded native probe (the DS/Mesen/Genesis shape),
#    not the old "is there any frontend .so in the APK" zip walk, which says
#    yes on a 32-bit build where the shared-Core glue is not compiled;
#  * Stop speech stops the VOICE (pokecore's StopSpeech command) and leaves
#    the game running. It used to call the session's stop, which tore the
#    core down while the screen still showed the game.
gb_jni_raw = read(JNI_CPP)
gb_session_raw = read(SESSION_KT)
if ("gba_core" in overlay_sh and "GbSessionJNI.cpp" in overlay_sh
        and not os.path.exists("app/native-overlay/app/src/main/cpp/MGBARunner.cpp")
        and not os.path.exists("app/native-overlay/app/src/main/cpp/MGBAScriptJNI.cpp")):
    ok("the overlay builds the Game Boy into the shared-Core glue and the "
       "old Android-only host is gone")
else:
    bad("the overlay builds the Game Boy into the shared-Core glue and the "
        "old Android-only host is gone",
        "section 9 must stage gba_core and list GbSessionJNI.cpp, and "
        "MGBARunner/MGBAScriptJNI must not come back beside it")
if all(call in gb_jni_raw for call in ("poke_load_rom(", "poke_set_script_dir(",
                                       "poke_start(", "poke_read_audio(")):
    ok("the Game Boy JNI surface drives pokecore")
else:
    bad("the Game Boy JNI surface drives pokecore",
        "GbSessionJNI.cpp no longer loads, boots or drains through poke_*")
if ("isCoreLinked" in session and "UnsatisfiedLinkError" in session
        and "ZipFile" not in session):
    ok("Game Boy availability is the guarded native probe")
else:
    bad("Game Boy availability is the guarded native probe",
        "GbGameSession.coreAvailable must ask GbAccessibilityScript."
        "isCoreLinked under an UnsatisfiedLinkError catch")
stop_body = re.search(r"fun\s+stopSpeech\s*\(\)\s*\{(.*?)\n    \}", session, re.S)
if (stop_body and "GbAccessibilityScript.stopSpeech()" in stop_body.group(1)
        and "GbAccessibilityScript.stop()" not in stop_body.group(1)
        and "kCommandStopSpeech = 37" in gb_jni_raw):
    ok("Stop speech stops the voice and leaves the Game Boy game running")
else:
    bad("Stop speech stops the voice and leaves the Game Boy game running",
        "GbGameSession.stopSpeech must send pokecore's StopSpeech (37), "
        "not stop the session")

# ---- 15. THE LAUNCHER READS THE SHARED SYSTEM REGISTRY (Core/systems.h) ----
# Android's launcher routes picked files through Core/systems.cpp over JNI
# (SystemRegistry.kt + SystemRegistryJNI.cpp) instead of maintaining seven
# overlapping pickedIs* booleans and falling through to Game Boy for unknown
# files. Hold every seam the compiler cannot check:
#  * every SYS_* constant in SystemRegistry.kt matches OgaSystemId in Core/systems.h;
#  * every external fun in SystemRegistry.kt has its exact Java_... JNI symbol;
#  * the overlay compiles SystemRegistryJNI.cpp into the 64-bit shared-Core glue
#    and the JNI surface delegates to oga_system_* / oga_unsupported_reason;
#  * LauncherScreen routes through SystemRegistry and refuses unknown files
#    with SystemRegistry.unsupportedReason instead of falling through to GB.
systems_h_raw = read(SYSTEMS_H)
sys_enum_m = re.search(r"typedef\s+enum\s*\{(.*?)\}\s*OgaSystemId\s*;",
                       systems_h_raw, re.S)
sysreg_kt_raw = read(SYSREG_KT)
sysreg_kt = strip_kt(sysreg_kt_raw)
sysreg_jni_raw = read(SYSREG_JNI_CPP)
if not sys_enum_m:
    bad("SystemRegistry SYS_* constants match Core/systems.h OgaSystemId",
        "OgaSystemId enum not found in Core/systems.h")
else:
    c_sys_ids = {k: int(v) for k, v in
                 re.findall(r"OGA_(SYS_\w+)\s*=\s*(\d+)", sys_enum_m.group(1))}
    kt_sys_ids = {k: int(v) for k, v in
                  re.findall(r"const\s+val\s+(SYS_\w+)\s*=\s*(\d+)", sysreg_kt)}
    if c_sys_ids and c_sys_ids == kt_sys_ids:
        ok("every SystemRegistry SYS_* constant matches Core/systems.h "
           "OgaSystemId (%d systems)" % len(c_sys_ids))
    else:
        bad("SystemRegistry SYS_* constants match Core/systems.h OgaSystemId",
            "mismatch: C=%s Kotlin=%s" % (c_sys_ids, kt_sys_ids))

sysreg_jni_symbols = set(re.findall(r"Java_[A-Za-z0-9_]+", sysreg_jni_raw))
sysreg_externals = re.findall(r"external\s+fun\s+(\w+)\s*\(", sysreg_kt)
unbound_sysreg = []
for name in sysreg_externals:
    simple = ("Java_me_magnum_melonds_accessibility_"
              "SystemRegistry_" + name)
    if simple not in sysreg_jni_symbols:
        unbound_sysreg.append(name)
if sysreg_externals and not unbound_sysreg:
    ok("every SystemRegistry external fun has its exact JNI symbol (%d)"
       % len(sysreg_externals))
else:
    bad("every SystemRegistry external fun has its exact JNI symbol",
        "unbound: %s" % unbound_sysreg)

ds_glue_block = re.search(r"OGA_DS_GLUE.*?endif", overlay_sh, re.S)
if (ds_glue_block and "SystemRegistryJNI.cpp" in ds_glue_block.group(0)
        and all(call in sysreg_jni_raw for call in (
            "oga_system_for_extension(", "oga_system_by_id(",
            "oga_system_is_runnable(", "oga_unsupported_reason("))):
    ok("the overlay wires SystemRegistryJNI.cpp into the shared-Core glue "
       "and delegates to oga_system_*")
else:
    bad("the overlay wires SystemRegistryJNI.cpp into the shared-Core glue "
        "and delegates to oga_system_*",
        "SystemRegistryJNI.cpp is missing from section 9 OGA_DS_GLUE or "
        "does not call oga_system_* / oga_unsupported_reason")

old_flags = ("pickedIsPsp", "pickedIsDs", "pickedIsMesen", "pickedIsGenesis",
             "pickedIsPs1", "pickedIsPs2", "pickedIsN64")
# Strip // comments only: strip_kt's /*...*/ regex eats everything between the
# two "*/*" MIME literals in LauncherScreen.kt (lines ~499 and ~985).
screen_code = re.sub(r"(?m)//[^\n]*$", "", screen_raw)
leftover_flags = [f for f in old_flags if f in screen_code]
if ("SystemRegistry.systemIdForExtension(" in screen_code
        and "SystemRegistry.unsupportedReason(" in screen_code
        and "SystemRegistry.extensionsForSystem(" in screen_code
        and not leftover_flags):
    ok("LauncherScreen routes picks and refusals through SystemRegistry "
       "with no leftover pickedIs* flags")
else:
    bad("LauncherScreen routes picks and refusals through SystemRegistry "
        "with no leftover pickedIs* flags",
        "leftover flags=%s or missing SystemRegistry calls in LauncherScreen.kt"
        % leftover_flags)

# ---- 16. THE RUNNING SCREEN: FURNITURE LEAVES, EVERY CONSOLE HIDES ITS PAD ---
# Devin's two field reports (2026-12-28):
#  (1) the game screen still carried the load screen's furniture — the
#      "Open Game Access" title, the "Load a ... game" line, Settings and
#      "Games with readers" — above the running console's controls;
#  (2) the on-screen pad stayed on DS, Genesis, PS1, PS2 and N64 even with a
#      controller connected (the gate existed only on GB, PSP and Mesen).
# Read the RAW screen and strip line comments only: strip_kt's /*...*/ rule
# eats everything between the picker's two "*/*" MIME literals.
code = re.sub(r"(?m)//[^\n]*$", "", screen_raw)


def brace_block(src, open_index):
    """Return the body of the balanced { ... } block at src[open_index]."""
    if open_index < 0 or open_index >= len(src) or src[open_index] != "{":
        return ""
    depth = 0
    for i in range(open_index, len(src)):
        c = src[i]
        if c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                return src[open_index + 1:i]
    return ""


def branch_body(src, condition):
    marker = "} else if (%s) {" % condition
    at = src.find(marker)
    if at < 0:
        return ""
    return brace_block(src, at + len(marker) - 1)


furniture = ('text = "Open Game Access"',
             'text = "Load a $extensions game.',
             'Text("Settings", fontSize = 18.sp)',
             'Text("Games with readers", fontSize = 18.sp)')
gate_at = code.find("if (!anyRunning) {")
furniture_ok = False
if gate_at >= 0:
    gate_body = brace_block(code, gate_at + len("if (!anyRunning) {") - 1)
    idle_at = code.find("if (!running && !pspRunning")
    furniture_ok = (idle_at > gate_at
                    and all(tok in gate_body for tok in furniture)
                    and all(code.count(tok) == 1 for tok in furniture))
if furniture_ok:
    ok("the idle launcher furniture is composed only when no game is running")
else:
    bad("the idle launcher furniture is composed only when no game is running",
        "the Open Game Access title, the Load a ... line, Settings and Games "
        "with readers must sit inside `if (!anyRunning) { ... }`, so the game "
        "screen keeps only its header, status, picture, controls and Quit")

PAD_BRANCHES = {
    "dsRunning": (["DsDirectionalPad", "DsActionButtons", "DsSystemButtons"],
                  ["DsReaderGroup", "DsSpeechGroup", "DsStateGroup", "QuitDsGame", "DsTouchGroup"]),
    "genesisRunning": (["GenesisDirectionalPad", "GenesisActionButtons", "GenesisSystemButtons"],
                       ["GenesisSpeechGroup", "GenesisStateGroup", "QuitGenesisGame"]),
    "ps1Running": (["Ps1DirectionalPad", "Ps1ActionButtons", "Ps1ShoulderButtons", "Ps1SystemButtons"],
                   ["Ps1ReaderGroup", "Ps1SpeechGroup", "Ps1StateGroup", "QuitPs1Game"]),
    "ps2Running": (["Ps2DirectionalPad", "Ps2ActionButtons", "Ps2ShoulderButtons", "Ps2SystemButtons"],
                   ["Ps2SpeechGroup", "Ps2StateGroup", "QuitPs2Game"]),
    "n64Running": (["N64StickButtons", "N64DirectionalPad", "N64ActionButtons", "N64CButtons", "N64TriggerButtons"],
                   ["N64SpeechGroup", "N64StateGroup", "QuitN64Game"]),
}
for condition, (pads, stays) in PAD_BRANCHES.items():
    body = branch_body(code, condition)
    gated = False
    if body:
        head = "if (!controllerConnected) {"
        g_at = body.find(head)
        if g_at >= 0:
            gate_body = brace_block(body, g_at + len(head) - 1)
            after_gate = body[g_at + len(head) + len(gate_body) + 1:]
            gated = (all((p + "(") in gate_body for p in pads)
                     and not any((p + "(") in after_gate for p in pads)
                     and all((g + "(") in after_gate for g in stays))
    label = ("the %s branch hides its pad while a controller is connected and "
             "keeps the reader, speech, state and quit groups"
             % condition.replace("Running", ""))
    if gated:
        ok(label)
    else:
        bad(label,
            "the pad groups (%s) must sit inside `if (!controllerConnected) { ... }` "
            "and the reader/speech/state/quit groups outside it" % ", ".join(pads))

print()
if fails:
    print("FAIL: the Compose launcher contract is broken:")
    for f in fails:
        print("  - %s" % f)
    sys.exit(1)
print("PASS: the Compose launcher contract holds (%d checks)." % checks)
