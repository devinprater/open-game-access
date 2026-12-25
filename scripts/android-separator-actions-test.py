#!/usr/bin/env python3
"""Separator bar: accessibility actions for the current adapter (2026-12-25).

Devin's design: the middle separator strip is a real accessibility widget, so
give it custom accessibility actions — the standard AccessibilityNodeInfo
custom-action mechanism a TalkBack-family reader presents on a focused
element. Its DEFAULT activation (double-tap) stays the game options menu.
The extra actions are the CURRENT ADAPTER's, published at runtime through a
registration surface; nothing adapter-specific is hardcoded in the shell.
First registrations: Another Road's "Where am I" and "Change beacon
tracking".

Two kinds of proof, because this feature has two failure surfaces a compiler
cannot see:

  1. BEHAVIOUR of SeparatorActions.kt (the shell's registration surface).
     The file is pure Kotlin, compiled with a real Kotlin compiler (1.9.24,
     the version the app's kotlin-android plugin uses) with the host test
     beside it and run on the JVM: lookups are per adapter id, a provider is
     asked on every lookup (runtime state), an unknown/blank id gives an
     empty list, a throwing provider publishes nothing, the returned list is
     a snapshot, unregister replaces nothing else, clear empties everything,
     and perform hands the action the speech callback.
  2. WIRING of the Compose code: TouchControlsOverlay turns the published
     list into CustomAccessibilityAction(label = action.label) entries and
     keeps the default click on onOpenOptions; LauncherScreen asks
     SeparatorActions with the running adapter's id and passes the speech
     callback through perform; Another Road registers "dbzar" with the
     WhereAmI and Guide commands; MainActivity installs the providers.

Then the mutation passes: Kotlin mutants must fail the host tests, and
static mutants must fail the same in-memory gates. Every mutation asserts its
pattern applied and the file hash changed.

Finding the compiler: OGA_KOTLINC, then `kotlinc` on PATH, then the cache
this script fills (~/.cache/oga-kotlin, pinned 1.9.24 zip). No checkout path
is hardcoded; a compiler that cannot be found or fetched is an error.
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

REGISTRY = "app/src/main/java/com/devin/opengameaccess/SeparatorActions.kt"
PROVIDERS = "app/src/main/java/com/devin/opengameaccess/adapters/AdapterActionProviders.kt"
ANOTHER_ROAD = "app/src/main/java/com/devin/opengameaccess/adapters/AnotherRoadActions.kt"
OVERLAY = "app/src/main/java/com/devin/opengameaccess/ui/TouchControlsOverlay.kt"
LAUNCHER = "app/src/main/java/com/devin/opengameaccess/ui/LauncherScreen.kt"
ACTIVITY = "app/src/main/java/com/devin/opengameaccess/MainActivity.kt"
TEST_SRC = "scripts/separator-actions-host-test/SeparatorActionsHostTest.kt"

for rel in (REGISTRY, PROVIDERS, ANOTHER_ROAD, OVERLAY, LAUNCHER, ACTIVITY, TEST_SRC):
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


def sha_text(text):
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def separator_slice(raw):
    """The separator Box alone, between its own markers, comments stripped."""
    a = raw.find("// Middle separator")
    b = raw.find("// Right pad")
    if a < 0 or b < 0 or b <= a:
        return ""
    return strip_comments(raw[a:b])


# ---- static gates, as pure functions of file contents ------------------------

def overlay_checks(raw):
    s = strip_comments(raw)
    sep = separator_slice(raw)
    return {
        "overlay imports Compose's custom accessibility actions and the registry":
            "import androidx.compose.ui.semantics.CustomAccessibilityAction" in s
            and "import androidx.compose.ui.semantics.customActions" in s
            and "import com.devin.opengameaccess.SeparatorActions" in s,
        "overlay takes the adapter's published actions and a handler for them":
            "adapterActions: List<SeparatorActions.AdapterAction> = emptyList()" in s
            and "onAdapterAction: (SeparatorActions.AdapterAction) -> Unit = {}" in s,
        "separator turns the published actions into custom accessibility actions":
            "customActions = adapterActions.map { action ->" in sep
            and "CustomAccessibilityAction(label = action.label)" in sep
            and "latestOnAdapterAction.value(action)" in sep,
        "custom actions are offered only when the adapter published some":
            "if (adapterActions.isNotEmpty()) {" in sep,
        "picking a custom action reports success back to the reader":
            "latestOnAdapterAction.value(action)\n                                true" in sep,
        "separator keeps its default click: double-tap opens the game options menu":
            ".clickable(onClick = onOpenOptions)" in sep,
        "the status line (description, button role, live region) is unchanged":
            all(tok in sep for tok in (
                "Touch controls separator. ",
                "if (status.isNotEmpty()) append(status)",
                "if (latchLine.isNotEmpty()) append(latchLine)",
                "Double tap for options.",
                "role = Role.Button",
                "liveRegion = LiveRegionMode.Polite",
            )),
        "no adapter-specific label or id is hardcoded in the overlay":
            not any(tok in s for tok in (
                "dbzar", "Where am I", "Change beacon tracking",
            )),
    }


def registry_checks(raw):
    s = strip_comments(raw)
    return {
        "registry is a pure Kotlin registration surface (host-testable, no Android imports)":
            "import android." not in s and "import androidx." not in s,
        "registry exposes register, unregister, clear, registeredAdapterIds and actionsFor":
            all(tok in s for tok in (
                "fun register(adapterId: String, provider: () -> List<AdapterAction>)",
                "fun unregister(adapterId: String)",
                "fun clear()",
                "fun registeredAdapterIds(): Set<String>",
                "fun actionsFor(adapterId: String?): List<AdapterAction>",
            )),
        "registry looks up the provider by the running adapter id":
            "providers[adapterId] ?: return emptyList()" in s,
        "registry asks the provider on every lookup (runtime state)":
            "provider().toList()" in s,
        "registry gives nothing for a blank or unknown adapter":
            "if (adapterId.isNullOrBlank()) return emptyList()" in s,
        "a throwing provider publishes nothing instead of crashing the strip":
            "catch (t: Throwable)" in s,
        "each action carries a spoken label and receives the speech callback when performed":
            "class AdapterAction(" in s and "val label: String" in s
            and "val perform: (speak: (String) -> Unit) -> Unit" in s,
        "no adapter-specific label or id is hardcoded in the registry":
            not any(tok in s for tok in (
                "dbzar", "Where am I", "Change beacon tracking",
            )),
    }


def another_road_checks(raw):
    s = strip_comments(raw)
    return {
        "Another Road registers under its adapter registry id dbzar":
            'const val ADAPTER_ID = "dbzar"' in s
            and "SeparatorActions.register(ADAPTER_ID) { actions }" in s,
        "Another Road publishes Where am I and Change beacon tracking, in that order":
            s.find('SeparatorActions.AdapterAction("Where am I")') >= 0
            and s.find('SeparatorActions.AdapterAction("Change beacon tracking")') > 0
            and s.find('SeparatorActions.AdapterAction("Where am I")')
            < s.find('SeparatorActions.AdapterAction("Change beacon tracking")'),
        "'Where am I' sends the adapter's WhereAmI command":
            re.search(
                r'SeparatorActions\.AdapterAction\("Where am I"\)\s*\{\s*speak\s*->\s*sendOrRefuse\(PspAdapterCommands\.WHERE_AM_I, speak\)',
                s) is not None,
        "'Change beacon tracking' sends the adapter's Guide (R3) command":
            re.search(
                r'SeparatorActions\.AdapterAction\("Change beacon tracking"\)\s*\{\s*speak\s*->\s*sendOrRefuse\(PspAdapterCommands\.GUIDE, speak\)',
                s) is not None,
        "actions go through the session's ordinary adapter-command path":
            "PspGameSession.sendAdapterCommand(command)" in s,
        "a refused command speaks the controller layer's refusal lines":
            '"Not ready yet."' in s and '"No reader."' in s,
        "install is idempotent and only registers a provider":
            "fun install()" in s and "SeparatorActions.register(" in s,
    }


def providers_checks(raw):
    s = strip_comments(raw)
    return {
        "providers bootstrap installs Another Road's provider":
            "AnotherRoadActions.install()" in s and "object AdapterActionProviders" in s,
    }


def launcher_checks(raw):
    # Raw source: LauncherScreen's "*/*" extension literal unbalances the
    # shared C-comment stripper (same reason the touch-pads gate reads it raw).
    s = raw
    return {
        "launcher asks the registry for the running adapter's actions":
            "SeparatorActions.actionsFor(TouchControls.currentAdapterId())" in s,
        "launcher offers separator actions only while a game runs":
            re.search(
                r"val separatorActions = if \(anyRunning\) \{\s*SeparatorActions\.actionsFor\(TouchControls\.currentAdapterId\(\)\)\s*\} else \{\s*emptyList\(\)\s*\}",
                s) is not None,
        "launcher passes the published actions and handler to the overlay":
            "adapterActions = separatorActions," in s
            and "onAdapterAction = { action -> action.perform { line -> say(line) } }," in s,
        "launcher does not name an adapter id or action label for the separator":
            "SeparatorActions.actionsFor(\"" not in strip_comments(raw),
    }


def activity_checks(raw):
    s = strip_comments(raw)
    return {
        "MainActivity installs the adapter separator-action providers at start":
            "AdapterActionProviders.install()" in s
            and "import com.devin.opengameaccess.adapters.AdapterActionProviders" in s,
    }


# ---- 1. run the static gates on the real files -------------------------------

files = {rel: open(rel, encoding="utf-8").read() for rel in
         (REGISTRY, PROVIDERS, ANOTHER_ROAD, OVERLAY, LAUNCHER, ACTIVITY)}

for name, ok in overlay_checks(files[OVERLAY]).items():
    check(name, ok)
for name, ok in registry_checks(files[REGISTRY]).items():
    check(name, ok)
for name, ok in another_road_checks(files[ANOTHER_ROAD]).items():
    check(name, ok)
for name, ok in providers_checks(files[PROVIDERS]).items():
    check(name, ok)
for name, ok in launcher_checks(files[LAUNCHER]).items():
    check(name, ok)
for name, ok in activity_checks(files[ACTIVITY]).items():
    check(name, ok)

# ---- 2. locate a Kotlin compiler ---------------------------------------------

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


def compile_and_run(kotlinc, registry_path, workdir):
    jar = os.path.join(workdir, "separator-actions-test.jar")
    cmd = [kotlinc, registry_path, os.path.join(ROOT, TEST_SRC),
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
tmp = tempfile.mkdtemp(prefix="oga-sep-actions-")
try:
    ok, out = compile_and_run(kotlinc, REGISTRY, tmp)
    print(out.strip())
    if not ok:
        print("FAIL host tests did not pass")
        fails.append("host tests")
    else:
        check("host tests pass (behaviour of SeparatorActions.kt)", True)

    # ---- 3. mutation pass: behaviour ----------------------------------------

    def mutate_host(name, old, new):
        src = open(REGISTRY, encoding="utf-8").read()
        count = src.count(old)
        if count != 1:
            print("!! host mutation %s: pattern matched %d times, expected 1" % (name, count))
            fails.append("host mutation " + name)
            return
        mutated = src.replace(old, new)
        if sha_text(mutated) == sha_text(src):
            print("!! host mutation %s did not change the file" % name)
            fails.append("host mutation " + name)
            return
        workdir = tempfile.mkdtemp(prefix="sep-mut-", dir=tmp)
        path = os.path.join(workdir, "SeparatorActions.kt")
        with open(path, "w", encoding="utf-8") as f:
            f.write(mutated)
        ok_m, out_m = compile_and_run(kotlinc, path, workdir)
        detected = not ok_m
        check("host mutation detected: %s" % name, detected,
              "mutant still passed" if not detected else "")
        if detected:
            for line in out_m.splitlines():
                if line.startswith("FAIL "):
                    print("       caught by: %s" % line)
                    break

    mutate_host(
        "actionsFor always returns nothing",
        "val provider = providers[adapterId] ?: return emptyList()",
        "return emptyList()\n        val provider = providers[adapterId] ?: return emptyList()",
    )
    mutate_host(
        "lookup ignores the adapter id (returns some other adapter's actions)",
        "val provider = providers[adapterId] ?: return emptyList()",
        "val provider = providers.values.firstOrNull() ?: return emptyList()",
    )
    mutate_host(
        "provider answer is not snapshotted (caller can mutate the backing list)",
        "provider().toList()",
        "provider()",
    )
    mutate_host(
        "throwing provider propagates instead of publishing nothing",
        "        return try {\n"
        "            provider().toList()\n"
        "        } catch (t: Throwable) {\n"
        "            emptyList()\n"
        "        }",
        "        return provider().toList()",
    )
    mutate_host(
        "register accepts a blank adapter id",
        "        if (adapterId.isBlank()) return\n        providers[adapterId] = provider",
        "        providers[adapterId] = provider",
    )
    mutate_host(
        "unregister clears every adapter instead of one",
        "providers.remove(adapterId)",
        "providers.clear()",
    )
    mutate_host(
        "re-registering an adapter keeps the old provider",
        "        providers[adapterId] = provider",
        "        if (!providers.containsKey(adapterId)) providers[adapterId] = provider",
    )

    # ---- 4. mutation pass: static gates -------------------------------------

    mutations = [
        ("custom actions no longer built from the published list", OVERLAY,
         "customActions = adapterActions.map { action ->",
         "customActions = emptyList<CustomAccessibilityAction>()", "overlay"),
        ("custom action label no longer the adapter's label", OVERLAY,
         "CustomAccessibilityAction(label = action.label) {",
         'CustomAccessibilityAction(label = "Open options") {', "overlay"),
        ("custom actions offered to the reader even when the list is empty", OVERLAY,
         "if (adapterActions.isNotEmpty()) {", "if (adapterActions.isEmpty()) {", "overlay"),
        ("default double-tap no longer opens the options menu", OVERLAY,
         ".clickable(onClick = onOpenOptions)", ".clickable(onClick = {})", "overlay"),
        ("status line hint dropped from the separator", OVERLAY,
         'append("Double tap for options.")', 'append("")', "overlay"),
        ("adapter id lookup replaced with null", LAUNCHER,
         "SeparatorActions.actionsFor(TouchControls.currentAdapterId())",
         "SeparatorActions.actionsFor(null)", "launcher"),
        ("launcher stops passing the actions to the overlay", LAUNCHER,
         "            adapterActions = separatorActions,\n", "", "launcher"),
        ("picking an action no longer runs the adapter action with speech", LAUNCHER,
         "onAdapterAction = { action -> action.perform { line -> say(line) } },",
         "onAdapterAction = { action -> },", "launcher"),
        ("providers never installed at app start", ACTIVITY,
         "        AdapterActionProviders.install()\n", "        Unit\n", "activity"),
        ("Another Road registers the wrong adapter id", ANOTHER_ROAD,
         'const val ADAPTER_ID = "dbzar"', 'const val ADAPTER_ID = "dbz"', "another_road"),
        ("'Where am I' sends the wrong command", ANOTHER_ROAD,
         "sendOrRefuse(PspAdapterCommands.WHERE_AM_I, speak)",
         "sendOrRefuse(PspAdapterCommands.GUIDE, speak)", "another_road"),
        ("'Change beacon tracking' loses the Guide command", ANOTHER_ROAD,
         "sendOrRefuse(PspAdapterCommands.GUIDE, speak)",
         "sendOrRefuse(PspAdapterCommands.WHERE_AM_I, speak)", "another_road"),
        ("'Change beacon tracking' label shortened", ANOTHER_ROAD,
         'SeparatorActions.AdapterAction("Change beacon tracking")',
         'SeparatorActions.AdapterAction("Beacon tracking")', "another_road"),
        ("adapter action no longer routes through the session's command path", ANOTHER_ROAD,
         "if (PspGameSession.sendAdapterCommand(command)) return",
         "return", "another_road"),
        ("bootstrap stops installing Another Road", PROVIDERS,
         "AnotherRoadActions.install()", "// AnotherRoadActions.install()", "providers"),
        ("adapter-specific id hardcoded into the shell's registry", REGISTRY,
         "object SeparatorActions {\n",
         'object SeparatorActions {\n    const val DEFAULT_ADAPTER = "dbzar"\n', "registry"),
    ]

    gates = {
        "overlay": lambda: overlay_checks(files[OVERLAY]),
        "launcher": lambda: launcher_checks(files[LAUNCHER]),
        "activity": lambda: activity_checks(files[ACTIVITY]),
        "another_road": lambda: another_road_checks(files[ANOTHER_ROAD]),
        "providers": lambda: providers_checks(files[PROVIDERS]),
        "registry": lambda: registry_checks(files[REGISTRY]),
    }

    for label, rel, old, new, gate_name in mutations:
        src = files[rel]
        count = src.count(old)
        if count != 1:
            print("!! mutation %s: pattern matched %d times in %s, expected 1"
                  % (label, count, rel))
            fails.append("mutation " + label)
            continue
        mutated = src.replace(old, new)
        if sha_text(mutated) == sha_text(src):
            print("!! mutation %s did not change the file" % label)
            fails.append("mutation " + label)
            continue
        files[rel] = mutated
        try:
            result = gates[gate_name]()
            detected = not all(result.values())
            caught = [k for k, v in result.items() if not v]
            check("mutation detected: %s" % label, detected,
                  "gate still passed" if not detected else "")
            if detected:
                print("       caught by: %s" % caught[0])
        finally:
            files[rel] = src
finally:
    shutil.rmtree(tmp, ignore_errors=True)

print()
print("%d checks, %d failure(s)" % (checks, len(fails)))
if fails:
    print("FAILED: " + ", ".join(fails))
    sys.exit(1)
print("PASS")
