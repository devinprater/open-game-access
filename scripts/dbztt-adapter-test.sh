#!/usr/bin/env bash
# dbztt-adapter-test.sh -- host test for the DBZ: Tenkaichi Tag Team (PSP) adapter.
#
# Same shape as dbz-adapter-test.sh and dbzar-adapter-test.sh: compile the adapter
# with its test against SYNTHETIC RAM built from the measured layout and run it.
# No ROM, no emulator, no PSP.
#
# The registry TU references every sibling adapter, so the test file itself defines
# null shells for them; this binary links only the registry, the announcement queue
# and the dbztt adapter, which keeps the focused suite fast.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${OGA_TEST_OUT:-$ROOT/.build/host-tests}"
mkdir -p "$OUT"
CXX="${CXX:-g++}"

"$CXX" -std=c++17 -O0 -g -I "$ROOT/Core" \
  -o "$OUT/dbztt-test" \
  "$ROOT/Core/dbztt_adapter_test.cpp" \
  "$ROOT/Core/dbztt_adapter.cpp" \
  "$ROOT/Core/adapters.cpp" \
  "$ROOT/Core/announce.cpp"

"$OUT/dbztt-test"
