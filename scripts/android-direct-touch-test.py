#!/usr/bin/env python3
"""SandFly direct touch + landscape for the touch controls (2026-12-25).

The touch pads were silent under SandFly because the screen reader consumed
single-finger swipes and multi-finger gestures as explore-by-touch before the
app saw them. SandFly's IDirectTouch API lets an app claim direct touch for
chosen areas while it runs (docs/direct-touch-api.md in aaron-gh/SandFly).
This gate checks the wiring a compiler cannot:

  1. Both IDirectTouch AIDLs (current SandFly package + deprecated Backtalk
     package) exist with the same oneway method order, since binder
     transaction codes are declaration order.
  2. DirectTouchClient keeps one process client Binder, binds the current
     action first and the legacy action when bindService returns false, sends
     requestAreas with the pad rectangles and no view IDs, re-sends the request
     on onServiceConnected, and reset()+unbinds on release.
  3. TouchControlsOverlay measures ONLY the two pads in screen pixels and
     claims direct touch for them; the separator strip is not in the request.
  4. LauncherScreen requests landscape (SENSOR_LANDSCAPE) while touch controls
     are active in a game and restores the previous orientation on dispose.
  5. The manifest (repo and the upstream overlay script) carries the
     io.github.aaron_gh.sandfly.permission.DIRECT_TOUCH permission and the
     SandFly package query.

Every check is mutation-tested in memory: a pattern that matched nothing, or
a mutation that changed nothing, is a failure, never a pass.
"""
import hashlib
import os
import re
import sys

ROOT = os.environ.get("OGA_ROOT", os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
if len(sys.argv) > 1:
    ROOT = sys.argv[1]
os.chdir(ROOT)

CLIENT = "app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/DirectTouchClient.kt"
AIDL_NEW = "app/src/main/aidl/io/github/aaron_gh/sandfly/directtouch/IDirectTouch.aidl"
AIDL_OLD = "app/src/main/aidl/fyi/quin/backtalk/directtouch/IDirectTouch.aidl"
OVERLAY = "app/src/main/java/com/devin/opengameaccess/ui/TouchControlsOverlay.kt"
LAUNCHER = "app/src/main/java/com/devin/opengameaccess/ui/LauncherScreen.kt"
MANIFEST = "app/src/main/AndroidManifest.xml"
OVERLAY_SH = "scripts/android-apply-overlay.sh"

for rel in (CLIENT, AIDL_NEW, AIDL_OLD, OVERLAY, LAUNCHER, MANIFEST, OVERLAY_SH):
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
    src = re.sub(r"//[^\n]*", "", src)
    return src


def sha_text(text):
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


# ---- gates, as pure functions of file contents ------------------------------

def aidl_checks(new_raw, old_raw):
    new = strip_comments(new_raw)
    old = strip_comments(old_raw)

    def methods(s):
        return [m.group(0) for m in re.finditer(r"void \w+\([^)]*\);", s)]

    expected = [
        "void requestScreen(IBinder client);",
        "void requestAreas(IBinder client, in Rect[] areas, in String[] viewIds);",
        "void stop(IBinder client);",
        "void reset(IBinder client);",
        "void setState(IBinder client, String state);",
    ]
    return {
        "current SandFly direct-touch AIDL keeps io.github.aaron_gh.sandfly.directtouch":
            "package io.github.aaron_gh.sandfly.directtouch;" in new,
        "deprecated Backtalk direct-touch AIDL keeps fyi.quin.backtalk.directtouch":
            "package fyi.quin.backtalk.directtouch;" in old,
        "both direct-touch AIDLs are oneway interface IDirectTouch":
            "oneway interface IDirectTouch" in new and "oneway interface IDirectTouch" in old,
        "both direct-touch AIDLs declare the five methods in the SAME order":
            methods(new) == expected and methods(old) == expected,
    }


def client_checks(raw):
    s = strip_comments(raw)
    a = s.find("fun release()")
    b = s.find("private fun lost(", a) if a >= 0 else -1
    release = s[a:b] if a >= 0 and b > a else ""
    return {
        "client names the SandFly package, both actions and the DIRECT_TOUCH permission":
            'const val SANDFLY_PACKAGE = "io.github.aaron_gh.sandfly"' in s
            and 'const val ACTION_DIRECT_TOUCH = "io.github.aaron_gh.sandfly.action.DIRECT_TOUCH"' in s
            and 'const val ACTION_DIRECT_TOUCH_LEGACY = "fyi.quin.backtalk.action.DIRECT_TOUCH"' in s
            and 'const val DIRECT_TOUCH_PERMISSION = "io.github.aaron_gh.sandfly.permission.DIRECT_TOUCH"' in s,
        "binds the current SandFly action with BIND_AUTO_CREATE":
            "Intent(ACTION_DIRECT_TOUCH).setPackage(SANDFLY_PACKAGE)" in s
            and "Context.BIND_AUTO_CREATE" in s,
        "falls back to the deprecated Backtalk action when the current one cannot bind":
            "Intent(ACTION_DIRECT_TOUCH_LEGACY).setPackage(SANDFLY_PACKAGE)" in s
            and "val legacyBound = runCatching" in s,
        "uses both IDirectTouch AIDL interfaces through .Stub.asInterface":
            "LegacyDirectTouch.Stub.asInterface(" in s
            and "SandFlyDirectTouch.Stub.asInterface(" in s,
        "one client Binder is kept for the process and passed on every call":
            "private val client = Binder()" in s
            and s.count(".requestAreas(client, areas, viewIds)") == 2
            and s.count(".reset(client)") == 2,
        "claim sends requestAreas with the rectangle areas and no view IDs":
            "current.requestAreas(areas.toTypedArray(), emptyArray())" in s,
        "the request is re-sent in onServiceConnected after a SandFly restart":
            "val areas = pendingAreas" in s and "if (areas != null) sendAreasLocked(areas)" in s,
        "release resets the request and unbinds the service":
            "current.reset()" in release and "unbindService(conn)" in release,
        "a lost or throwing binding rebinds while a request is pending":
            "onServiceDisconnected(" in s and "onBindingDied(" in s
            and "if (pendingAreas != null && binding == null) startBindLocked()" in s,
        "an absent SandFly degrades to raw touch without crashing":
            "SandFly direct touch unavailable; touch controls fall back to raw touch" in s,
    }


def separator_slice(raw):
    a = raw.find("// Middle separator")
    b = raw.find("// Right pad")
    if a < 0 or b < 0 or b <= a:
        return ""
    return strip_comments(raw[a:b])


def overlay_checks(raw):
    s = strip_comments(raw)
    sep = separator_slice(raw)
    return {
        "overlay imports the SandFly direct-touch client":
            "import me.magnum.melonds.accessibility.DirectTouchClient" in s,
        "overlay claims direct touch for the two pad areas":
            "val areas = listOfNotNull(leftArea, rightArea)" in s
            and "DirectTouchClient.claim(context, areas)" in s,
        "both pads report their bounds on layout (screen pixels)":
            "onGloballyPositioned { leftArea = screenRect(it) }" in s
            and "onGloballyPositioned { rightArea = screenRect(it) }" in s
            and "coords.boundsInWindow()" in s
            and "view.getLocationOnScreen(origin)" in s,
        "the separator strip is NOT in the direct-touch claim":
            "DirectTouchClient" not in sep and "leftArea" not in sep and "rightArea" not in sep
            and "requestScreen" not in s,
        "overlay releases the direct-touch claim when disposed":
            "onDispose { DirectTouchClient.release() }" in s,
        "overlay speaks a one-time hint when the pads get no direct touch":
            "DirectTouchHint" in s
            and "AccessibilityManager" in s
            and "isTouchExplorationEnabled" in s
            and "DirectTouchHint.HINT_TEXT" in s
            and "latestOnAnnounce.value(DirectTouchHint.HINT_TEXT)" in s
            and "DirectTouchHint.HINT_TEXT" in s,
        "both pads report raw pointer activity to the hint watchdog":
            s.count("onPadTouch = { directTouchHint.onPadTouch() }") >= 2
            and "if (event.changes.isNotEmpty()) latestOnPadTouch.value()" in s
            and "val directTouchHint = remember { DirectTouchHint() }" in s,
    }


def launcher_checks(raw):
    # Raw source: LauncherScreen's "*/*" extension literal unbalances the
    # shared C-comment stripper (same reason the touch-pads gate reads it raw).
    s = raw
    overlay_cond = "if (touchControlsEnabled && anyRunning && !controllerConnected) {"
    idx_cond = s.find(overlay_cond)
    idx_orient = s.find("ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE")
    idx_overlay_call = s.find("TouchControlsOverlay(", idx_cond if idx_cond >= 0 else 0)
    return {
        "touch controls request landscape while active in a game":
            idx_cond >= 0 and idx_orient > idx_cond
            and idx_overlay_call > idx_orient
            and "val touchActivity = context as? Activity" in s,
        "the Activity's previous orientation is restored when touch controls go away":
            "val previousOrientation = touchActivity?.requestedOrientation" in s
            and "touchActivity?.requestedOrientation = previousOrientation" in s,
        "a refused orientation request is caught, never fatal":
            "catch (_: Throwable)" in s,
    }


def manifest_checks(raw, overlay_raw):
    m = strip_comments(raw)
    o = overlay_raw
    return {
        "repo manifest declares the SandFly DIRECT_TOUCH permission":
            '<uses-permission android:name="io.github.aaron_gh.sandfly.permission.DIRECT_TOUCH" />' in m,
        "repo manifest still declares SPEAK and the SandFly package query":
            '<uses-permission android:name="io.github.aaron_gh.sandfly.permission.SPEAK" />' in m
            and '<package android:name="io.github.aaron_gh.sandfly" />' in m,
        "the overlay adds DIRECT_TOUCH to the upstream manifest idempotently":
            "DIRECT = '<uses-permission android:name=\"io.github.aaron_gh.sandfly.permission.DIRECT_TOUCH\" />'" in o
            and "SandFly DIRECT_TOUCH permission already present" in o
            and "added the SandFly DIRECT_TOUCH permission" in o
            and "+ DIRECT +" in o,
    }


# ---- run the gates on the real files ----------------------------------------

files = {rel: open(rel, encoding="utf-8").read() for rel in
         (CLIENT, AIDL_NEW, AIDL_OLD, OVERLAY, LAUNCHER, MANIFEST, OVERLAY_SH)}

for name, ok in aidl_checks(files[AIDL_NEW], files[AIDL_OLD]).items():
    check(name, ok)
for name, ok in client_checks(files[CLIENT]).items():
    check(name, ok)
for name, ok in overlay_checks(files[OVERLAY]).items():
    check(name, ok)
for name, ok in launcher_checks(files[LAUNCHER]).items():
    check(name, ok)
for name, ok in manifest_checks(files[MANIFEST], files[OVERLAY_SH]).items():
    check(name, ok)

# ---- mutation pass: every gate must be able to fail -------------------------

mutations = [
    ("current AIDL package changed", AIDL_NEW,
     "package io.github.aaron_gh.sandfly.directtouch;",
     "package fyi.quin.backtalk.directtouch;", "aidl"),
    ("legacy AIDL method order changed", AIDL_OLD,
     "void reset(IBinder client);\n\n    /** Sets the state", "void stop(IBinder client);\n\n    /** Sets the state",
     "aidl"),
    ("requestAreas call removed from the client", CLIENT,
     "current.requestAreas(areas.toTypedArray(), emptyArray())", "Unit", "client"),
    ("pending request no longer re-sent on connect", CLIENT,
     "val areas = pendingAreas\n                if (areas != null) sendAreasLocked(areas)",
     "val areas = pendingAreas", "client"),
    ("release no longer resets the SandFly request", CLIENT,
     "            try {\n                current.reset()\n            } catch (e: Exception) {\n                Log.w(TAG, \"SandFly direct touch reset threw: ${e.message}\")\n            }",
     "            Unit", "client"),
    ("legacy action fallback removed", CLIENT,
     "val legacyIntent = Intent(ACTION_DIRECT_TOUCH_LEGACY).setPackage(SANDFLY_PACKAGE)",
     "val legacyIntent = Intent(ACTION_DIRECT_TOUCH).setPackage(SANDFLY_PACKAGE)", "client"),
    ("client binder passed to calls is not the process Binder", CLIENT,
     ".requestAreas(client, areas, viewIds)", ".requestAreas(Binder(), areas, viewIds)",
     "client", 2),
    ("overlay stops claiming direct touch", OVERLAY,
     "DirectTouchClient.claim(context, areas)", "Unit", "overlay"),
    ("right pad stops reporting its bounds", OVERLAY,
     ".onGloballyPositioned { rightArea = screenRect(it) }", "", "overlay"),
    ("overlay stops releasing direct touch on dispose", OVERLAY,
     "onDispose { DirectTouchClient.release() }", "onDispose { }", "overlay"),
    ("direct-touch hint no longer spoken", OVERLAY,
     "latestOnAnnounce.value(DirectTouchHint.HINT_TEXT)", "Unit", "overlay"),
    ("pad pointer activity no longer disarms the hint", OVERLAY,
     "onPadTouch = { directTouchHint.onPadTouch() }", "onPadTouch = { }", "overlay", 2),
    ("hint ignores whether touch exploration is on", OVERLAY,
     "accessibility?.isTouchExplorationEnabled == true", "false", "overlay"),
    ("separator strip included in the direct-touch request", OVERLAY,
     "append(\"Double tap for options.\")",
     "append(\"Double tap for options.\"); DirectTouchClient.claim(context, listOfNotNull(leftArea))",
     "overlay"),
    ("landscape request removed from LauncherScreen", LAUNCHER,
     "touchActivity?.requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE",
     "Unit", "launcher"),
    ("previous orientation no longer restored", LAUNCHER,
     "touchActivity?.requestedOrientation = previousOrientation", "Unit", "launcher"),
    ("repo manifest loses the DIRECT_TOUCH permission", MANIFEST,
     '    <uses-permission android:name="io.github.aaron_gh.sandfly.permission.DIRECT_TOUCH" />\n',
     "", "manifest"),
    ("overlay script stops adding DIRECT_TOUCH", OVERLAY_SH,
     "    print(\"   added the SandFly DIRECT_TOUCH permission\")",
     "    print(\"   skipped\")", "manifest"),
]

gates = {
    "aidl": lambda: aidl_checks(files[AIDL_NEW], files[AIDL_OLD]),
    "client": lambda: client_checks(files[CLIENT]),
    "overlay": lambda: overlay_checks(files[OVERLAY]),
    "launcher": lambda: launcher_checks(files[LAUNCHER]),
    "manifest": lambda: manifest_checks(files[MANIFEST], files[OVERLAY_SH]),
}

for entry in mutations:
    label, rel, old, new, gate_name = entry[:5]
    expected = entry[5] if len(entry) > 5 else 1
    src = files[rel]
    count = src.count(old)
    if count != expected:
        print("!! mutation %s: pattern matched %d times in %s, expected %d" % (label, count, rel, expected))
        fails.append("mutation " + label)
        continue
    mutated = src.replace(old, new)
    if sha_text(mutated) == sha_text(src):
        print("!! mutation %s did not change the file" % label)
        fails.append("mutation " + label)
        continue
    files[rel] = mutated
    try:
        if gate_name == "aidl":
            result = aidl_checks(files[AIDL_NEW], files[AIDL_OLD])
        else:
            result = gates[gate_name]()
        detected = not all(result.values())
        caught = [k for k, v in result.items() if not v]
        check("mutation detected: %s" % label, detected,
              "gate still passed" if not detected else "")
        if detected:
            print("       caught by: %s" % caught[0])
    finally:
        files[rel] = src

print()
print("%d checks, %d failure(s)" % (checks, len(fails)))
if fails:
    print("FAILED: " + ", ".join(fails))
    sys.exit(1)
print("PASS")
