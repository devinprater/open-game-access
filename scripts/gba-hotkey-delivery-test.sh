#!/usr/bin/env bash
# gba-hotkey-delivery-test.sh — the reader's hotkey letters actually reach the shim.
#
# ⛔ WHAT THIS PROVES THAT A DEVICE RUN FOUND AND NO EXISTING TEST SAW. On Android the
# reader said "Ready", read screen content automatically, and answered nothing when the
# player pressed a reader button (Where am I, etc.). Cause: `oga_set_keys` is declared
# LOCAL in mgba_compat.lua, and its `function oga_set_keys(keys)` definition resolves to
# that local, so the C host's PushHotkeys (Core/gba_core.cpp) — which does
# `lua_getglobal(L, "oga_set_keys")` — got nil, skipped the push, and every player hotkey
# died silently while main_loop kept running.
#
# A grep for `oga_set_keys` in the shim would pass the whole time. So this DRIVES the
# shipped shim in a real Lua 5.4 with a stand-in host, pushes a key through the GLOBAL
# entry point the C host uses, and asserts the reader-facing input.read() sees it.
# It then removes the export and requires the run to FAIL.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CANON="$ROOT/Sources/OpenGameAccess/Resources/gba-lua"
SHIM="$CANON/mgba_compat.lua"
CORE_C="$ROOT/Core/gba_core.cpp"

LUA_BIN="${1:-}"
if [ -z "$LUA_BIN" ]; then
  for cand in "$HOME/src/lua-5.4.7/src/lua" lua lua5.4 lua5.3; do
    if command -v "$cand" >/dev/null 2>&1; then LUA_BIN="$(command -v "$cand")"; break; fi
    if [ -x "$cand" ]; then LUA_BIN="$cand"; break; fi
  done
fi
if [ -z "$LUA_BIN" ]; then
  echo "SKIP: no Lua interpreter found (tried lua, lua5.4, lua5.3, ~/src/lua-5.4.7)"
  exit 0
fi
[ -f "$SHIM" ] || { echo "!! missing $SHIM" >&2; exit 1; }

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

echo "== the C host still pushes hotkeys through the global oga_set_keys"
grep -q 'lua_getglobal(L, "oga_set_keys")' "$CORE_C" \
  || { echo "!! gba_core.cpp no longer calls lua_getglobal(L, \"oga_set_keys\")" >&2; exit 1; }
echo "   ok native PushHotkeys looks up the global entry point"

cat > "$WORK/drive.lua" <<'LUA'
-- Stand-in mGBA host; only what the shim touches at load time and one input read.
emu = setmetatable({}, {
  __index = function()
    return function() return 0 end
  end,
})
_G.oga_say = function() end
console = nil

local chunk, err = loadfile(os.getenv("SHIM_LUA"))
if not chunk then io.stderr:write("  FAIL: cannot load mgba_compat.lua: " .. tostring(err) .. "\n"); os.exit(1) end
chunk()

local function check(name, cond)
  if not cond then io.stderr:write("  FAIL: " .. name .. "\n"); os.exit(1) end
end

-- The host's entry point must be the GLOBAL, not a local hidden in the chunk.
check("oga_set_keys is a global function", type(_G.oga_set_keys) == "function")
check("the reader-facing input table exists", type(_G.oga_biz_input) == "table")

-- Exactly what PushHotkeys does: call the global with a list of letters.
_G.oga_set_keys({ "E" })
check("a pushed key reaches input.read()", _G.oga_biz_input.read().E == true)

-- Release must clear it, so the reader sees a fresh edge.
_G.oga_set_keys({})
local held = 0
for _, v in pairs(_G.oga_biz_input.read()) do if v then held = held + 1 end end
check("releasing clears the key set", held == 0)

print("OK: hotkey letters reach the shim through the global oga_set_keys")
LUA

run_case() { SHIM_LUA="$1" "$LUA_BIN" "$WORK/drive.lua"; }

echo "== pass 1: the shipped shim must pass"
run_case "$SHIM" || { echo "!! the shipped shim fails its own hotkey-delivery contract" >&2; exit 1; }

echo "== pass 2: removing the export must make the run FAIL"
python3 - "$SHIM" "$WORK/noexport.lua" <<'PY'
import io, sys
s = io.open(sys.argv[1], encoding="utf-8", errors="surrogateescape", newline="").read()
old = "_G.oga_set_keys = oga_set_keys"
assert old in s, "export anchor missing"
io.open(sys.argv[2], "w", encoding="utf-8", errors="surrogateescape", newline="").write(s.replace(old, "-- export removed", 1))
PY
if run_case "$WORK/noexport.lua" >/dev/null 2>&1; then
  echo "  !! MUTATION SURVIVED: hotkeys stayed unreachable without the export" >&2
  exit 1
fi
echo "  ok without the export the hotkey never reaches input.read()"

echo
echo "PASS: reader hotkeys reach the shim through the global oga_set_keys (1 mutation)."
