#!/usr/bin/env bash
# gba-scroll-shadow-test.sh — the reader's screen map reads the game's own BG scroll shadow.
#
# ⛔ WHAT THIS PROVES. The GBA reader's get_screen_starting_position() maps the visible screen
# onto the game's CPU-side BG tilemap buffers by calling memory.readword(0x04000010 + 4*bg) —
# the BGxHOFS/BGxVOFS hardware registers. On mGBA those do not match the buffers: in Emerald's
# moving-truck scene mGBA reported 219 on all eight registers while the game's BgConfig2 shadow
# (sGpuBgConfigs2, RAM_BG_TILEMAPS) held 0. get_bg_screen() then indexed the buffers 27 tiles
# off, returned an empty screen, get_textbox() found no border, and the reader was silent after
# "Ready" for every textbox. The shim now serves the shadow's 24.8 fixed-point bg_x/bg_y for
# those eight addresses (gba.lua stays unmodified; the mapping is host-compatibility, which is
# the shim's job).
#
# A grep would pass even if the override were dead. So this loads the shipped shim in a real
# Lua with a stand-in host whose hardware scroll registers disagree with its shadow, and
# asserts what memory.readword returns for both. Then it removes the override and requires the
# run to FAIL.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CANON="$ROOT/Sources/OpenGameAccess/Resources/gba-lua"
SHIM="$CANON/mgba_compat.lua"
READER="$CANON/gba.lua"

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

# The shipped reader must still look the scroll up through memory.readword at those addresses.
grep -q 'memory.readword(IO_BG_CONTROL +0x10 +4 \*bg)' "$READER" \
  || { echo "!! gba.lua no longer reads the BGxHOFS registers for the screen map" >&2; exit 1; }

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

cat > "$WORK/drive.lua" <<'LUA'
-- Stand-in host: hardware scroll registers all report 219 (the measured mGBA value), while
-- the game's BgConfig2 shadow holds 0 for BG0, and a negative fixed-point value for BG2.
local HW_SCROLL = 219
local SHADOW = {
  [0] = { x = 0, y = 0 },
  [1] = { x = 0, y = 0 },
  [2] = { x = -256 * 256, y = 0x00020000 },   -- -256 px on x, +512 px on y (fixed point)
  [3] = { x = 0, y = 0 },
}
local BASE = 0x030008F8
local reads = { hw = 0, shadow = 0 }

emu = setmetatable({}, {
  __index = function(_, name)
    if name == "read16" then
      return function(_, a)
        if a >= 0x04000010 and a <= 0x0400001E then reads.hw = reads.hw + 1 end
        return HW_SCROLL
      end
    elseif name == "read32" then
      return function(_, a)
        if a >= BASE and a < BASE + 64 then
          reads.shadow = reads.shadow + 1
          local bg = math.floor((a - BASE) / 16)
          local off = (a - BASE) % 16
          local s = SHADOW[bg]
          if s and off == 8 then return s.x & 0xFFFFFFFF end
          if s and off == 12 then return s.y & 0xFFFFFFFF end
        end
        return 0
      end
    end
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

-- A Game Boy cartridge defines no RAM_BG_TILEMAPS: the hardware register is passed through.
check("GB: no shadow -> hardware value", memory.readword(0x04000010) == HW_SCROLL)

-- On a GBA the game's shadow answers instead of the disagreeing hardware register.
_G.RAM_BG_TILEMAPS = BASE
check("BG0 x comes from the shadow", memory.readword(0x04000010) == 0)
check("BG0 y comes from the shadow", memory.readword(0x04000012) == 0)
check("BG2 x wraps a negative fixed-point scroll", memory.readword(0x04000018) == (512 - 256))
check("BG2 y converts fixed point to pixels", memory.readword(0x0400001A) == 512 % 512)

-- Everything else must be untouched: a non-scroll register and readdword pass through.
check("a non-scroll register still reads the hardware", memory.readword(0x04000000) == HW_SCROLL)
check("readdword is untouched", memory.readdword(0x04000010) == 0)

print("OK: BG scroll words read the game's BgConfig2 shadow, other reads pass through")
LUA

run_case() { SHIM_LUA="$1" "$LUA_BIN" "$WORK/drive.lua"; }

echo "== pass 1: the shipped shim must pass"
run_case "$SHIM" || { echo "!! the shipped shim fails its own scroll-shadow contract" >&2; exit 1; }

echo "== pass 2: removing the override must make the run FAIL"
python3 - "$SHIM" "$WORK/nooverride.lua" <<'PY'
import io, sys
s = io.open(sys.argv[1], encoding="utf-8", errors="surrogateescape", newline="").read()
old = "local raw_readword = memory.readword"
assert old in s, "override anchor missing"
io.open(sys.argv[2], "w", encoding="utf-8", errors="surrogateescape", newline="").write(
    s.replace(old, "local raw_readword = nil -- override removed", 1))
PY
if run_case "$WORK/nooverride.lua" >/dev/null 2>&1; then
  echo "  !! MUTATION SURVIVED: the reader saw the hardware scroll again" >&2
  exit 1
fi
echo "  ok without the override the hardware scroll (219) comes back and the reader is blind"

echo
echo "PASS: GBA screen map reads the game's own BG scroll shadow (1 mutation)."
