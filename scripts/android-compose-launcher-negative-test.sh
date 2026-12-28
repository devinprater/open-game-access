#!/usr/bin/env bash
# NEGATIVE TEST: every rule must FAIL when its defect is present.
# A check that cannot fail proves nothing.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 1
TEST=scripts/android-compose-launcher-test.py
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
bad=0

stage() {
  rm -rf "$TMP/t"
  mkdir -p "$TMP/t/app/src/main/java/com/devin/opengameaccess/ui" \
           "$TMP/t/app/src/main/java/me/magnum/melonds/accessibility" \
           "$TMP/t/app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility" \
           "$TMP/t/app/native-overlay/app/src/main/cpp" \
           "$TMP/t/scripts" \
           "$TMP/t/Sources/OpenGameAccess" \
           "$TMP/t/Sources/CPokeCore/include" \
           "$TMP/t/Core"
  cp Core/adapters.cpp "$TMP/t/Core/"
  cp Core/systems.h "$TMP/t/Core/"
  cp Core/psp_core.h "$TMP/t/Core/"
  cp Core/adapter.h "$TMP/t/Core/"
  cp Core/genesis_core.h "$TMP/t/Core/"
  cp Core/ps1_core.h "$TMP/t/Core/"
  cp Core/n64_core.h "$TMP/t/Core/"
  cp Core/oga_core.cpp "$TMP/t/Core/"
  cp Core/dissidia_adapter.cpp Core/dissidia012_adapter.cpp Core/dbzar_adapter.cpp Core/dbztt_adapter.cpp Core/mku_adapter.cpp \
     Core/khbbs_adapter.cpp "$TMP/t/Core/"
  cp Sources/OpenGameAccess/AdapterCommand.swift "$TMP/t/Sources/OpenGameAccess/"
  cp Sources/CPokeCore/include/pokecore.h "$TMP/t/Sources/CPokeCore/include/"
  cp app/src/main/java/com/devin/opengameaccess/*.kt \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/"
  cp app/src/main/java/com/devin/opengameaccess/ui/*.kt \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/ui/"
  cp app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/GbAccessibilityScript.kt \
     app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/DsRomResolver.kt \
     "$TMP/t/app/src/main/java/me/magnum/melonds/accessibility/"
  cp app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/GbAccessibilityScript.kt \
     app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/AccessibilityScript.kt \
     app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/SystemRegistry.kt \
     app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/PspAccessibilityScript.kt \
     app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/DsAccessibilityScript.kt \
     app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/MesenAccessibilityScript.kt \
     app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/GenesisAccessibilityScript.kt \
     app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/GenesisRomResolver.kt \
     app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/Ps1AccessibilityScript.kt \
     app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/Ps1RomResolver.kt \
     app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/N64AccessibilityScript.kt \
     app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/N64RomResolver.kt \
     "$TMP/t/app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/"
  cp app/native-overlay/app/src/main/cpp/GbSessionJNI.cpp \
     app/native-overlay/app/src/main/cpp/SystemRegistryJNI.cpp \
     app/native-overlay/app/src/main/cpp/PspSessionJNI.cpp \
     app/native-overlay/app/src/main/cpp/DsSessionJNI.cpp \
     app/native-overlay/app/src/main/cpp/MesenSessionJNI.cpp \
     app/native-overlay/app/src/main/cpp/DsBackendStubs.cpp \
     app/native-overlay/app/src/main/cpp/GenesisSessionJNI.cpp \
     app/native-overlay/app/src/main/cpp/Ps1SessionJNI.cpp \
     app/native-overlay/app/src/main/cpp/N64SessionJNI.cpp \
     "$TMP/t/app/native-overlay/app/src/main/cpp/"
  cp scripts/android-apply-overlay.sh "$TMP/t/scripts/"
  cp "$TEST" "$TMP/t/scripts/"
}

case_key() {   # sabotage: swap the UP and DOWN bit values
  sed -i 's/const val UP = 64/const val UP = 128/; s/const val DOWN = 128/const val DOWN = 64/' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/GbGameSession.kt"
}
case_announce() {  # sabotage: drop the announcement-view wiring (the bug we fixed)
  # The forwarding calls live in the session now, not the Activity (the chain
  # moved when the launch crash was fixed); remove both so the chain is broken.
  sed -i 's/AccessibilityScript\.setAnnouncementView(/\/\/ removed(/g' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/GbGameSession.kt"
}
case_sideeffect() { # sabotage: wire during composition instead of after attach
  sed -i 's/^        SideEffect {/        run {/' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/MainActivity.kt"
}
case_bridgelate() {  # sabotage: build the speech bridge before a game (the launch crash)
  python3 - "$TMP/t/app/src/main/java/com/devin/opengameaccess/MainActivity.kt" <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
s = s.replace("        setContent {",
              "        me.magnum.melonds.accessibility.AccessibilityScript.initialize(applicationContext)\n        setContent {", 1)
open(p, "w", encoding="utf-8").write(s)
PYEOF
}
case_jni() {  # sabotage: rename a JNI symbol so it no longer resolves
  sed -i 's/Java_me_magnum_melonds_accessibility_GbAccessibilityScript_nativeGbLoadRom/Java_me_magnum_melonds_accessibility_GbAccessibilityScript_nativeGbLoadRomRenamed/' \
     "$TMP/t/app/native-overlay/app/src/main/cpp/GbSessionJNI.cpp"
}
case_gbstopspeech() {  # sabotage: Stop speech tears the Game Boy game down again (the old bug)
  sed -i 's/GbAccessibilityScript\.stopSpeech()/GbAccessibilityScript.stop()/' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/GbGameSession.kt"
}
case_gbprobe() {  # sabotage: Game Boy availability asserted instead of asked
  sed -i 's/GbAccessibilityScript\.isCoreLinked()/true/' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/GbGameSession.kt"
}
case_gbstubs() {  # sabotage: the GBA refusal stub comes back beside the real gba_core
  printf '\nGbaCore *gba_create(void) { return nullptr; }\n' \
     >> "$TMP/t/app/native-overlay/app/src/main/cpp/DsBackendStubs.cpp"
}
case_gbglue() {  # sabotage: the overlay stops compiling gba_core into the shared-Core glue
  sed -i 's/gba_core/gbacore_removed/g' "$TMP/t/scripts/android-apply-overlay.sh"
}
case_webview() {  # sabotage: a second WebView launcher returns
  printf '\n// loadUrl("https://appassets.androidplatform.net/assets/index.html")\n' \
     >> "$TMP/t/app/src/main/java/com/devin/opengameaccess/MainActivity.kt"
  sed -i 's|// loadUrl|loadUrl|' "$TMP/t/app/src/main/java/com/devin/opengameaccess/MainActivity.kt"
}
case_stale() {  # sabotage: the stale capability claim comes back into CODE
  printf '\nval msg = "not compiled into this test build"\n' \
     >> "$TMP/t/app/src/main/java/com/devin/opengameaccess/ui/LauncherScreen.kt"
}
case_library() {  # sabotage: a registry game vanishes from the library data
  sed -i '/id = "alttp"/,+6d' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/AdapterLibraryData.kt"
}
case_dsguard() {  # sabotage: the DS-native guards come out of AccessibilityScript
  sed -i '/catch (e: UnsatisfiedLinkError)/d' \
     "$TMP/t/app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/AccessibilityScript.kt"
}
case_pspkeys() {  # sabotage: swap the CROSS and CIRCLE slots (a wrong button, silently)
  sed -i 's/const val CROSS = 0/const val CROSS = 1/; s/const val CIRCLE = 1/const val CIRCLE = 0/' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/PspGameSession.kt"
}
case_pspjni() {  # sabotage: rename a PSP JNI symbol so it no longer resolves
  sed -i 's/Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspLoadRom/Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspLoadRomRenamed/' \
     "$TMP/t/app/native-overlay/app/src/main/cpp/PspSessionJNI.cpp"
}
case_pspline() {  # sabotage: the library page claims there is no PSP core again
  printf '\nval stalePspLine = "there is no PSP core in it"\n' \
     >> "$TMP/t/app/src/main/java/com/devin/opengameaccess/ui/AdapterGamesScreen.kt"
}
case_pspbridge() {  # sabotage: the PSP session never builds the speech bridge
  sed -i '/AccessibilityScript.speechBridge(app)/d' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/PspGameSession.kt"
}
case_pspcmd() {  # sabotage: a command value no longer matches adapter.h's enum
  sed -i 's/const val GUIDE = 41/const val GUIDE = 40/' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/PspGameSession.kt"
}
case_pspregistry() {  # sabotage: the shared-Core glue drops a PSP adapter or stops driving pokecore
  sed -i 's/khbbs_adapter/khbbs_adapter_dropped/g' \
     "$TMP/t/scripts/android-apply-overlay.sh"
}
case_dsjni() {  # sabotage: rename a DS JNI symbol so it no longer resolves
  sed -i 's/Java_me_magnum_melonds_accessibility_DsAccessibilityScript_nativeDsLoadRom/Java_me_magnum_melonds_accessibility_DsAccessibilityScript_nativeDsLoadRomRenamed/' \
     "$TMP/t/app/native-overlay/app/src/main/cpp/DsSessionJNI.cpp"
}
case_dskeys() {  # sabotage: swap the A and B button ids (a wrong button, silently)
  sed -i 's/const val A = 0/const val A = 1/; s/const val B = 1/const val B = 0/' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/DsGameSession.kt"
}
case_mesenjni() {  # sabotage: rename a Mesen JNI symbol so it no longer resolves
  sed -i 's/Java_me_magnum_melonds_accessibility_MesenAccessibilityScript_nativeMesenLoadRom/Java_me_magnum_melonds_accessibility_MesenAccessibilityScript_nativeMesenLoadRomRenamed/' \
     "$TMP/t/app/native-overlay/app/src/main/cpp/MesenSessionJNI.cpp"
}
case_mesenkeys() {  # sabotage: swap the A and B button ids (a wrong button, silently)
  sed -i 's/const val A = 0/const val A = 1/; s/const val B = 1/const val B = 0/' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/MesenGameSession.kt"
}
case_mesenstubs() {  # sabotage: a NES stub creeps back beside the real glue
  printf '\nNesCore *nes_create(void) { return nullptr; }\n' \
     >> "$TMP/t/app/native-overlay/app/src/main/cpp/DsBackendStubs.cpp"
}
case_genkeys() {  # sabotage: swap the Genesis A and B slot ids (a wrong button, silently)
  sed -i 's/const val A = 0/const val A = 1/; s/const val B = 1/const val B = 0/' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/GenesisGameSession.kt"
}
case_genjni() {  # sabotage: rename a Genesis JNI symbol so it no longer resolves
  sed -i 's/Java_me_magnum_melonds_accessibility_GenesisAccessibilityScript_nativeGenesisLoadRom/Java_me_magnum_melonds_accessibility_GenesisAccessibilityScript_nativeGenesisLoadRomRenamed/' \
     "$TMP/t/app/native-overlay/app/src/main/cpp/GenesisSessionJNI.cpp"
}
case_ps1keys() {  # sabotage: swap the PlayStation Cross and Circle slot ids
  sed -i 's/const val CROSS = 0/const val CROSS = 1/; s/const val CIRCLE = 1/const val CIRCLE = 0/' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/Ps1GameSession.kt"
}
case_ps1jni() {  # sabotage: rename a PlayStation JNI symbol so it no longer resolves
  sed -i 's/Java_me_magnum_melonds_accessibility_Ps1AccessibilityScript_nativePs1LoadRom/Java_me_magnum_melonds_accessibility_Ps1AccessibilityScript_nativePs1LoadRomRenamed/' \
     "$TMP/t/app/native-overlay/app/src/main/cpp/Ps1SessionJNI.cpp"
}
case_ps1bios() {  # sabotage: the BIOS pick stops being imported (a BIOS becomes a "game")
  sed -i 's/Ps1GameSession\.isBiosName(pickedName)/false/' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/ui/LauncherScreen.kt"
}
case_ps1sniff() {  # sabotage: a .iso/.pbp/.bin is routed by name again, never read
  sed -i 's/(ps1Available \&\& Ps1GameSession.isPs1Disc(context, uri, extension))/false/' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/ui/LauncherScreen.kt"
}
case_ps1folder() {  # sabotage: the folder grant is not kept, so tracks are never reachable
  sed -i 's/takePersistableUriPermission/takeNothing/' \
     "$TMP/t/app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/Ps1RomResolver.kt"
}
case_ps1clock() {  # sabotage: the PlayStation clock is fixed at the NTSC rate again
  sed -i 's|(1_000_000_000.0 / Ps1GameSession.frameRate)|(1_000_000_000.0 / 59.94)|' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/Ps1GameSession.kt"
}
case_ps1triggers() {  # sabotage: a controller's L2 stays a reader modifier on the PlayStation
  sed -i 's/EmuButton.Ps1(Ps1Keys.L2)/EmuButton.Ps1(Ps1Keys.L1)/g' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/ControllerInput.kt"
}
case_n64keys() {  # sabotage: swap the Nintendo 64 Z and R slot ids
  sed -i 's/const val R = 8/const val R = 9/; s/const val Z = 9/const val Z = 8/' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/N64GameSession.kt"
}
case_n64jni() {  # sabotage: rename a Nintendo 64 JNI symbol so it no longer resolves
  sed -i 's/Java_me_magnum_melonds_accessibility_N64AccessibilityScript_nativeN64LoadRom/Java_me_magnum_melonds_accessibility_N64AccessibilityScript_nativeN64LoadRomRenamed/' \
     "$TMP/t/app/native-overlay/app/src/main/cpp/N64SessionJNI.cpp"
}
case_n64stick() {  # sabotage: the controller's left stick stops reaching the N64 analog input
  sed -i 's/N64GameSession\.setStick(x \* scale, y \* scale)/Unit/; s/N64GameSession\.setStick(0f, 0f)/Unit/g' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/ControllerInput.kt"
}
case_n64thread() {  # sabotage: the frame loop runs a frame outside the frame lock
  sed -i 's/val ok = synchronized(frameLock) {/val ok = run {/' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/N64GameSession.kt"
}
case_pspsupported() {  # sabotage: a generated command set drops a real button
  sed -i 's/commands = listOf(0, 7, 1, 3, 43, 41, 40, 6)/commands = listOf(0, 7, 1, 3, 41, 40, 6)/' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/AdapterLibraryData.kt"
}
case_sysregid() {  # sabotage: swap SYS_DS and SYS_GB ids in SystemRegistry.kt
  sed -i 's/const val SYS_DS = 1/const val SYS_DS = 2/; s/const val SYS_GB = 2/const val SYS_GB = 1/' \
     "$TMP/t/app/native-overlay/app/src/main/java/me/magnum/melonds/accessibility/SystemRegistry.kt"
}
case_sysregjni() {  # sabotage: rename a SystemRegistry JNI symbol so it no longer resolves
  sed -i 's/Java_me_magnum_melonds_accessibility_SystemRegistry_nativeSystemIdForExtension/Java_me_magnum_melonds_accessibility_SystemRegistry_nativeSystemIdForExtensionRenamed/' \
     "$TMP/t/app/native-overlay/app/src/main/cpp/SystemRegistryJNI.cpp"
}
case_furniture() {  # sabotage: the load-screen furniture leaves its !anyRunning gate
  python3 - "$TMP/t/app/src/main/java/com/devin/opengameaccess/ui/LauncherScreen.kt" <<'PYEOF2'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
old = "            if (!anyRunning) {"
assert s.count(old) == 1, "furniture gate anchor matched %d" % s.count(old)
open(p, "w", encoding="utf-8").write(s.replace(old, "            if (true) {"))
PYEOF2
}
case_padbranch() {
  python3 - "$TMP/t/app/src/main/java/com/devin/opengameaccess/ui/LauncherScreen.kt" "$1" "$2" <<'PYEOF2'
import sys
p, branch, first = sys.argv[1], sys.argv[2], sys.argv[3]
s = open(p, encoding="utf-8").read()
old = "                if (!controllerConnected) {\n                    " + first
new = "                if (true) {\n                    " + first
assert s.count(old) == 1, "%s pad gate anchor matched %d" % (branch, s.count(old))
open(p, "w", encoding="utf-8").write(s.replace(old, new))
PYEOF2
}
case_dspad() { case_padbranch ds DsDirectionalPad; }
case_genesis_pad() { case_padbranch genesis GenesisDirectionalPad; }
case_ps1pad() { case_padbranch ps1 Ps1DirectionalPad; }
case_ps2pad() { case_padbranch ps2 Ps2DirectionalPad; }
case_n64pad() { case_padbranch n64 N64StickButtons; }

case_sysregroute() {  # sabotage: drop unsupportedReason refusal in LauncherScreen
  sed -i 's/SystemRegistry\.unsupportedReason(pickedName)/""/g' \
     "$TMP/t/app/src/main/java/com/devin/opengameaccess/ui/LauncherScreen.kt"
}

# CONTROL: the staged tree, unmutated, must PASS. Without this, a staging gap
# makes every case below "fail as required" vacuously and the suite proves
# nothing (this bit us: GbAccessibilityScript.kt was staged at a path the test
# never reads, so the sanity check failed before any rule ran).
stage
if python3 "$TMP/t/scripts/android-compose-launcher-test.py" "$TMP/t" >/dev/null 2>&1; then
  printf '  ok %-12s staged tree passes unmutated\n' "control"
else
  printf '  !! %-12s staged tree FAILS unmutated; every case below is vacuous\n' "control"
  bad=1
fi

for s in key announce sideeffect jni webview stale bridgelate library dsguard pspkeys pspjni pspline pspbridge pspcmd pspregistry pspsupported dsjni dskeys mesenjni mesenkeys mesenstubs genkeys genjni ps1keys ps1jni ps1bios ps1sniff ps1folder ps1clock ps1triggers n64keys n64jni n64stick n64thread gbstopspeech gbprobe gbstubs gbglue sysregid sysregjni sysregroute furniture dspad genesis_pad ps1pad ps2pad n64pad; do
  stage
  "case_$s"
  if python3 "$TMP/t/scripts/android-compose-launcher-test.py" "$TMP/t" >/dev/null 2>&1; then
    printf '  !! %-12s test PASSED with the defect present (not covered)\n' "$s"
    bad=1
  else
    printf '  ok %-12s test fails as required\n' "$s"
  fi
done

echo
if [ "$bad" -ne 0 ]; then
  echo "FAIL: the contract test does not guard everything it claims." >&2
  exit 1
fi
echo "PASS: every rule is proved by mutation."
