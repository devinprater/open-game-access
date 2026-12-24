#!/usr/bin/env bash
# dbzar-adapter-test.sh -- host test for the DBZ: Shin Budokai - Another Road (PSP) adapter.
#
# Same shape as dbz-adapter-test.sh: compile the adapter with its test against synthetic
# RAM and run it. No ROM, no emulator, no PSP.
#
# ⛔ THE ROOT IS DERIVED FROM THIS SCRIPT'S OWN LOCATION, never hardcoded: a dev-machine
# path makes a gate a different program in CI, and this project has been bitten by that
# twice.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${OGA_TEST_OUT:-$ROOT/.build/host-tests}"
mkdir -p "$OUT"
CXX="${CXX:-g++}"

"$CXX" -std=c++17 -O0 -g -I "$ROOT/Core" \
  -o "$OUT/dbzar-test" \
  "$ROOT/Core/dbzar_adapter_test.cpp" \
  "$ROOT/Core/dbzar_adapter.cpp" \
  "$ROOT/Core/dbztt_adapter.cpp" \
  "$ROOT/Core/alttp_adapter.cpp" "$ROOT/Core/ct_adapter.cpp" "$ROOT/Core/alttp_text.cpp" "$ROOT/Core/alttp_names.cpp" "$ROOT/Core/alttp_rooms.cpp" "$ROOT/Core/alttp_graph.cpp" "$ROOT/Core/alttp_dungeon_graph.cpp" "$ROOT/Core/adapters.cpp" "$ROOT/Core/genesis_adapter.cpp" "$ROOT/Core/ps1_adapter.cpp" "$ROOT/Core/ps2_adapter.cpp" "$ROOT/Core/mkt_adapter.cpp" "$ROOT/Core/cc_adapter.cpp" \
  "$ROOT/Core/mku_adapter.cpp" \
  "$ROOT/Core/khbbs_adapter.cpp" \
  "$ROOT/Core/announce.cpp"

"$OUT/dbzar-test"
