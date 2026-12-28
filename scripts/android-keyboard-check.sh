#!/usr/bin/env bash
# android-keyboard-check.sh — assert a physical keyboard can drive a session.
#
# ControllerInput.kt routes a pad's keys; a physical keyboard (the docked
# player's controller) joins the same funnel through its own device test
# and mapping. No host test compiles that file, and a dropped mapping row
# fails SILENTLY: the key is simply dead in-game and nothing anywhere
# reports it. So this script pins the behaviour instead — the acceptance
# gate and every mapping row, anchored on the emitted code lines.
#
# ⛔ Assert on the ACTUAL CODE LINES, not on prose or bare keycode names.
# A bare grep for "KEYCODE_Z" also matches the class doc's table and the
# keyboardKeyCodes set, so deleting the routing row would still pass —
# the same "gate that cannot fail" bug android-jit-check.sh documents.
# Every row assertion below is scoped to the body of the function that
# must carry it and anchors on its full emitted line, and the script is
# run once against mutated copies to prove a missing row is detected.
#
# The mapping (Devin's, 2026-11-11): arrows move; Z/X/A/S are the face
# diamond (south/east/west/north); Q/W are L1/R1; Enter is Start; J/K/L
# are the reader's previous/current/next item (Shift+J/L change
# category), P is Find path; Space is Where Am I and Tab is Menu
# Status; Shift tapped alone is Select. There are no keyboard modifier
# keys (no E/R): the reader keys perform the pad's chord commands
# directly, through the same routeChord/chord path the pad uses.
#
# Usage: scripts/android-keyboard-check.sh [repo-root]
set -euo pipefail
ROOT="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)}"
fail=0
ok()  { printf 'ok: %s\n' "$*"; }
bad() { printf 'FAIL: %s\n' "$*" >&2; fail=1; }

CI="$ROOT/app/src/main/java/com/devin/opengameaccess/ControllerInput.kt"

# Function bodies, extracted so row greps are scoped: the pad's when
# carries some identical lines (the D-pad rows), and only a scoped grep
# proves the KEYBOARD row exists. A body runs from its signature line
# to the first closing brace at the object's indent.
body_of() { awk -v pat="$2" 'index($0, pat) {f=1} f {print} f && /^    }$/ {exit}' "$1"; }
kb_set()  { awk '/private val keyboardKeyCodes = setOf\(/,/^    \)$/' "$1"; }

row() { # row <body> <line> <label>
  if printf '%s' "$1" | grep -qF "$2"; then ok "$3"; else bad "$3 — row missing or changed: $2"; fi
}
norow() { # norow <body> <regex> <label>
  if printf '%s' "$1" | grep -qE "$2"; then bad "$3 — found: $2"; else ok "$3"; fi
}

if [ ! -f "$CI" ]; then
  bad "app/src/main/java/com/devin/opengameaccess/ControllerInput.kt is missing"
  echo; exit 1
fi

KB="$(body_of "$CI" 'private fun handleKeyboardKeyEvent')"
RK="$(body_of "$CI" 'private fun readerKey')"
IK="$(body_of "$CI" 'private fun itemKey')"
SK="$(body_of "$CI" 'private fun shiftKey')"
SET="$(kb_set "$CI")"
[ -n "$KB" ]  || bad "handleKeyboardKeyEvent is missing from ControllerInput.kt"
[ -n "$RK" ]  || bad "readerKey is missing from ControllerInput.kt"
[ -n "$IK" ]  || bad "itemKey is missing from ControllerInput.kt"
[ -n "$SK" ]  || bad "shiftKey is missing from ControllerInput.kt"
[ -n "$SET" ] || bad "keyboardKeyCodes is missing from ControllerInput.kt"

echo "== a keyboard is accepted on its own device test, in-session only"
grep -qF 'private fun InputDevice.isKeyboard(): Boolean =' "$CI" \
  && ok "the keyboard has its own device test (it is not filed as a controller)" \
  || bad "InputDevice.isKeyboard is missing: keyboards have no acceptance test of their own"
grep -qF '(sources and InputDevice.SOURCE_KEYBOARD) == InputDevice.SOURCE_KEYBOARD' "$CI" \
  && ok "the keyboard test matches the complete source class (SOURCE_KEYBOARD shares bit 0 with the gamepad class)" \
  || bad "the keyboard test is not a complete-mask match: a nonzero test misfiles pads and keyboards in both directions"
grep -qF 'device != null && device.isKeyboard()' "$CI" \
  && ok "acceptance requires a real device (no device-less keyboard path for stray key events)" \
  || bad "isKeyboardEvent does not require a device: stray events claiming the keyboard source would be swallowed"
grep -qF 'if (isKeyboardEvent(event.device)) return handleKeyboardKeyEvent(event)' "$CI" \
  && ok "non-pad key events route to the keyboard handler" \
  || bad "handleKeyEvent never routes to handleKeyboardKeyEvent: keyboard support is present but unreachable"
grep -qF 'if (!sessionActive) return false' "$CI" \
  && ok "the funnel refuses all input outside a session (keyboards included: the gate precedes routing)" \
  || bad "the session gate is missing from handleKeyEvent"
# refresh(): a controller is decided on what the device can DO (gamepad
# buttons or stick axes), never on the keyboard class alone. The old
# !isKeyboard() filter rejected real pads that declare the keyboard class
# for media keys (game-screen cleanup card, 2026-12-28); a keys-only combo
# keyboard (the ProtoArc XK04) has no gamepad inputs and is still rejected
# by ControllerProfile. See scripts/android-controller-input-test.sh.
REFRESH="$(body_of "$CI" 'private fun refresh()')"
[ -n "$REFRESH" ] || bad "refresh() is missing from ControllerInput.kt"
if printf '%s' "$REFRESH" | grep -qF 'ControllerProfile.verdict(' \
   && printf '%s' "$REFRESH" | grep -qF 'DebugChannel.log(' \
   && ! printf '%s' "$REFRESH" | grep -qF 'isKeyboard()'; then
  ok "connectedName scans real controllers by capability (ControllerProfile), never by the keyboard class, and logs each candidate"
else
  bad "refresh() must decide through ControllerProfile (gamepad buttons/axes), log each candidate through DebugChannel, and never exclude the keyboard class"
fi

echo
echo "== a combo keyboard/joystick device: letters reach the keyboard handler, the pad path is untouched"
grep -qF 'private val keyboardOnlyKeyCodes = keyboardKeyCodes - handledKeyCodes' "$CI" \
  && ok "keyboardOnlyKeyCodes is the keyboard map minus the gamepad's own keycodes" \
  || bad "keyboardOnlyKeyCodes is missing or is not keyboardKeyCodes - handledKeyCodes: the combo route has no keyboard-only set to test"
grep -qF 'if (isKeyboardEvent(event.device) && event.keyCode in keyboardOnlyKeyCodes) {' "$CI" \
  && ok "a combo device's keyboard-only keycodes route to the keyboard handler inside handleKeyEvent" \
  || bad "the combo keyboard route is missing: a keyboard that declares the joystick class dies in the pad branch"
# The combo route must be guarded by BOTH tests so a real gamepad (which
# never declares the keyboard class) cannot take it.
grep -qF 'if (isKeyboardEvent(event.device) && event.keyCode in keyboardOnlyKeyCodes) {' "$CI" \
  && ok "the combo route is guarded by isKeyboardEvent: a real gamepad never enters the keyboard handler" \
  || bad "the combo route is not guarded by isKeyboardEvent: real gamepad behavior could change"
# Set arithmetic on the actual source: keyboardOnlyKeyCodes must contain
# every letter/command key and NO gamepad code (DPAD_*, BUTTON_*), so a
# gamepad's keycodes can never be routed to the keyboard handler.
SETCHECK="$(mktemp)"
cat > "$SETCHECK" <<'PYEOF'
import re, sys
src = open(sys.argv[1], encoding="utf-8").read()
def codes(name):
    m = re.search(r"private val " + name + r" = setOf\((.*?)\n    \)", src, re.S)
    if not m:
        return None
    body = re.sub(r"//[^\n]*", "", m.group(1))
    return set(re.findall(r"KEYCODE_[A-Z0-9_]+", body))
kb = codes("keyboardKeyCodes")
gp = codes("handledKeyCodes")
if kb is None or gp is None:
    print("FAIL: keyboardKeyCodes or handledKeyCodes not found")
    sys.exit(1)
m = re.search(r"private val keyboardOnlyKeyCodes\s*=\s*([^\n]+)", src)
expr = m.group(1).strip() if m else ""
if expr == "keyboardKeyCodes - handledKeyCodes":
    only = kb - gp
elif expr == "keyboardKeyCodes":
    only = kb
elif expr == "keyboardKeyCodes + handledKeyCodes":
    only = kb | gp
else:
    print("FAIL: keyboardOnlyKeyCodes is not keyboardKeyCodes - handledKeyCodes (found: %r)" % expr)
    sys.exit(1)
want = {
    "KEYCODE_Z", "KEYCODE_X", "KEYCODE_A", "KEYCODE_S",
    "KEYCODE_Q", "KEYCODE_W", "KEYCODE_ENTER",
    "KEYCODE_SHIFT_LEFT", "KEYCODE_SHIFT_RIGHT",
    "KEYCODE_J", "KEYCODE_K", "KEYCODE_L", "KEYCODE_P",
    "KEYCODE_SPACE", "KEYCODE_TAB",
}
bad = []
if only != want:
    bad.append("keyboardOnlyKeyCodes = %s, expected the %d keyboard-only codes" % (sorted(only), len(want)))
if any(c.startswith(("KEYCODE_DPAD_", "KEYCODE_BUTTON_")) for c in only):
    bad.append("a gamepad keycode (DPAD_*/BUTTON_*) is in keyboardOnlyKeyCodes: a real gamepad's presses could reach the keyboard handler")
for c in sorted(want):
    if c not in only:
        bad.append("%s would not reach the keyboard handler on a combo device" % c)
if bad:
    for b in bad:
        print("FAIL: " + b)
    sys.exit(1)
print("ok: the combo route covers exactly the %d keyboard-only codes (Z/X/A/S, Q/W, Enter, Shift, J/K/L/P, Space, Tab) and no DPAD_*/BUTTON_* code" % len(want))
PYEOF
if python3 "$SETCHECK" "$CI"; then
  :
else
  bad "keyboardOnlyKeyCodes set arithmetic failed: the combo route does not cover exactly the keyboard-only codes"
fi

echo
echo "== directions: the arrow keys"
row "$KB" 'KeyEvent.KEYCODE_DPAD_UP -> { direction(PadDir.UP, source, pressed); true }' "arrow up moves up"
row "$KB" 'KeyEvent.KEYCODE_DPAD_DOWN -> { direction(PadDir.DOWN, source, pressed); true }' "arrow down moves down"
row "$KB" 'KeyEvent.KEYCODE_DPAD_LEFT -> { direction(PadDir.LEFT, source, pressed); true }' "arrow left moves left"
row "$KB" 'KeyEvent.KEYCODE_DPAD_RIGHT -> { direction(PadDir.RIGHT, source, pressed); true }' "arrow right moves right"

echo
echo "== the face diamond, by position: Z south, X east, A west, S north"
row "$KB" 'KeyEvent.KEYCODE_Z -> { faceButton(Face.SOUTH, source, pressed); true }' "Z is the south face button"
row "$KB" 'KeyEvent.KEYCODE_X -> { faceButton(Face.EAST, source, pressed); true }' "X is the east face button"
row "$KB" 'KeyEvent.KEYCODE_A -> { faceButton(Face.WEST, source, pressed); true }' "A is the west face button"
row "$KB" 'KeyEvent.KEYCODE_S -> { faceButton(Face.NORTH, source, pressed); true }' "S is the north face button"

echo
echo "== shoulders and Start"
row "$KB" 'KeyEvent.KEYCODE_Q -> { set(source, emuButton(GbKeys.L, PspKeys.L, MesenKeys.L, GenesisKeys.X, Ps1Keys.L1, N64Keys.Z), pressed); true }' "Q is L1 (the pad's L1 targets)"
row "$KB" 'KeyEvent.KEYCODE_W -> { set(source, emuButton(GbKeys.R, PspKeys.R, MesenKeys.R, GenesisKeys.Z, Ps1Keys.R1, N64Keys.R), pressed); true }' "W is R1 (the pad's R1 targets)"
row "$KB" 'KeyEvent.KEYCODE_ENTER -> { set(source, emuButton(GbKeys.START, PspKeys.START, MesenKeys.START, GenesisKeys.START, Ps1Keys.START, N64Keys.START), pressed); true }' "Enter is Start"

echo
echo "== Shift: Select on an unused tap, category modifier with J/L"
row "$KB" 'KeyEvent.KEYCODE_SHIFT_LEFT, KeyEvent.KEYCODE_SHIFT_RIGHT -> { shiftKey(source, pressed); true }' "Shift routes to its own two-job handler"
row "$SK" 'val button = emuButton(GbKeys.SELECT, PspKeys.SELECT, MesenKeys.SELECT, GenesisKeys.MODE, Ps1Keys.SELECT, N64Keys.C_DOWN)' "the Shift tap means Select (the pad's Select targets)"
row "$SK" 'if (shiftHeld.isEmpty() && shiftTapArmed) {' "Select fires only when the last Shift comes up with its tap still armed"
row "$SK" 'set(source, button, true)' "the tap presses Select"
row "$SK" 'set(source, button, false)' "the tap releases Select (pressed and released at once)"
row "$IK" 'shiftTapArmed = false' "using Shift with J/L spends the tap: no Select fires afterwards"

echo
echo "== the reader's keys perform the pad's chord commands directly"
row "$RK" 'val held = if (ask) askHeld else browseHeld' "readerKey picks the ask or browse held set, like a held trigger"
row "$RK" 'held.add(source)' "readerKey registers the hold for the routing call"
row "$RK" 'val consumed = routeChord(input, source, pressed)' "readerKey routes through the pad's own chord path (the command is the chord's, by construction)"
row "$RK" 'held.remove(source)' "readerKey drops the hold when the call returns (nothing strands)"
row "$KB" 'KeyEvent.KEYCODE_J -> { itemKey(previous = true, event, source, pressed); true }' "J is previous item (previous category with Shift)"
row "$KB" 'KeyEvent.KEYCODE_L -> { itemKey(previous = false, event, source, pressed); true }' "L is next item (next category with Shift)"
row "$IK" 'readerKey(Input.Pad(if (previous) PadDir.LEFT else PadDir.RIGHT), ask = false, source, pressed)' "plain J/L are the browse chords' item commands (browse + D-pad left/right)"
row "$IK" 'readerKey(Input.Pad(if (previous) PadDir.UP else PadDir.DOWN), ask = false, source, pressed)' "Shift+J/L are the browse chords' group commands (browse + D-pad up/down)"
row "$KB" 'KeyEvent.KEYCODE_K -> { readerKey(Input.FaceBtn(Face.SOUTH), ask = false, source, pressed); true }' "K re-speaks the current item (the browse chord's south command)"
row "$KB" 'KeyEvent.KEYCODE_P -> { readerKey(Input.FaceBtn(Face.WEST), ask = true, source, pressed); true }' "P finds the path to the item (the ask chord's west command)"
row "$KB" 'KeyEvent.KEYCODE_SPACE -> { if (pressed) perform(Slot.WHERE_AM_I); true }' "Space asks Where Am I (press-only, like L3)"
row "$KB" 'KeyEvent.KEYCODE_TAB -> { if (pressed) perform(Slot.MENU_STATUS); true }' "Tab asks Menu Status (press-only, like R3) and is consumed, so focus stays put"

echo
echo "== dropped keys stay dropped: no E/R modifiers, no M, no WASD movement"
norow "$KB" 'KeyEvent\.KEYCODE_[ER] ->' "no E or R row routes anything (the keyboard has no modifier keys)"
norow "$SET" 'KeyEvent\.KEYCODE_[ER],' "neither E nor R is in the handled set"
norow "$KB" 'KeyEvent\.KEYCODE_M ->' "no M row (Menu Status is Tab)"
norow "$SET" 'KeyEvent\.KEYCODE_M,' "M is not in the handled set"

echo
echo "== key repeats: mapped keys are consumed silently, the rest fall through"
if printf '%s' "$KB" | grep -qF 'return event.keyCode in keyboardKeyCodes'; then
  ok "the keyboard handler consumes repeats of mapped keys only"
else
  bad "the keyboard repeat guard is missing: held keys would re-fire chords, or unmapped repeats get swallowed"
fi
for code in KEYCODE_Z KEYCODE_X KEYCODE_A KEYCODE_S KEYCODE_Q KEYCODE_W KEYCODE_J KEYCODE_K KEYCODE_L KEYCODE_P KEYCODE_SPACE KEYCODE_TAB KEYCODE_ENTER KEYCODE_SHIFT_LEFT KEYCODE_SHIFT_RIGHT; do
  if printf '%s' "$SET" | grep -qF "KeyEvent.$code"; then ok "$code is in the handled set"
  else bad "$code is not in keyboardKeyCodes: its repeats would fall through unconsumed"; fi
done

echo
echo "== negative control: removing a row or the route must FAIL this check"
# Inline, like android-jit-check.sh's control: mutate throwaway copies and
# show the same scoped greps come up empty. Do NOT re-run this script
# against the copies (that re-runs the control and never terminates).
TMP="$(mktemp -d)"; mkdir -p "$TMP/app/src/main/java/com/devin/opengameaccess"
MUT="$TMP/app/src/main/java/com/devin/opengameaccess/ControllerInput.kt"
sed '/KEYCODE_SPACE ->/d' "$CI" > "$MUT"
if body_of "$MUT" 'private fun handleKeyboardKeyEvent' | grep -qF 'KeyEvent.KEYCODE_SPACE -> { if (pressed) perform(Slot.WHERE_AM_I); true }'; then
  bad "the control mutation did not remove the Space row"
else
  ok "deleting the Space row is detectable (the row assertion anchors on the emitted line)"
fi
sed 's|return handleKeyboardKeyEvent(event)|return false|' "$CI" > "$MUT"
if grep -qF 'if (isKeyboardEvent(event.device)) return handleKeyboardKeyEvent(event)' "$MUT"; then
  bad "the control mutation did not remove the keyboard route"
else
  ok "deleting the keyboard route is detectable"
fi
# Combo routing controls: dropping the route, or dropping its
# isKeyboardEvent guard, must each fail the same greps.
sed '/event.keyCode in keyboardOnlyKeyCodes/d' "$CI" > "$MUT"
if grep -qF 'if (isKeyboardEvent(event.device) && event.keyCode in keyboardOnlyKeyCodes) {' "$MUT"; then
  bad "the control mutation did not remove the combo route"
else
  ok "deleting the combo route is detectable"
fi
sed 's|if (isKeyboardEvent(event.device) && event.keyCode in keyboardOnlyKeyCodes) {|if (event.keyCode in keyboardOnlyKeyCodes) {|' "$CI" > "$MUT"
if grep -qF 'if (isKeyboardEvent(event.device) && event.keyCode in keyboardOnlyKeyCodes) {' "$MUT"; then
  bad "the control mutation did not drop the isKeyboardEvent guard"
else
  ok "dropping the combo route's isKeyboardEvent guard is detectable"
fi
sed 's|verdict == ControllerProfile.Verdict.ACCEPTED|verdict == ControllerProfile.Verdict.ACCEPTED \&\& !device.isKeyboard()|' "$CI" > "$MUT"
if body_of "$MUT" 'private fun refresh()' | grep -qF 'isKeyboard()'; then
  ok "re-adding the !isKeyboard() exclusion to refresh() is detectable"
else
  bad "the control mutation did not re-add the keyboard exclusion to refresh()"
fi
sed 's|private val keyboardOnlyKeyCodes = keyboardKeyCodes - handledKeyCodes|private val keyboardOnlyKeyCodes = keyboardKeyCodes|' "$CI" > "$MUT"
if python3 "$SETCHECK" "$MUT" > /dev/null 2>&1; then
  bad "keyboardOnlyKeyCodes = keyboardKeyCodes (gamepad codes included) still passed the set check"
else
  ok "putting DPAD_*/BUTTON_* into keyboardOnlyKeyCodes fails the set check (a real gamepad keycode could reach the keyboard handler)"
fi
sed 's|KeyEvent.KEYCODE_TAB -> { if (pressed) perform(Slot.MENU_STATUS); true }|KeyEvent.KEYCODE_E -> { setModifier(askHeld, source, pressed); true }|' "$CI" > "$MUT"
if body_of "$MUT" 'private fun handleKeyboardKeyEvent' | grep -qE 'KeyEvent\.KEYCODE_[ER] ->'; then
  ok "re-adding an E/R modifier row is detectable (the dropped-keys assertion can fail)"
else
  bad "the control mutation did not re-add an E row where Tab was"
fi
rm -rf "$TMP" "$SETCHECK"

echo
[ "$fail" -eq 0 ] || exit 1
echo "PASS: a physical keyboard (alone or as a combo keyboard/joystick device) is accepted in-session and every mapped key routes where the table says"
