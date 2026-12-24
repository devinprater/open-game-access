#!/usr/bin/env bash
# Build and run the standalone Chrono Trigger (SNES, USA) adapter host test.
#
# The test lays fake work RAM and the ROM's exit table out the way the owner's cartridge
# was read live on this app's SNES core (docs/design/chrono-trigger-adapter.md), and
# drives the reader frame by frame. No ROM, no emulator.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
OUT="${OUT:-$HOME/oga-ct-test}"

rm -f "$OUT"
g++ -O1 -g -fwrapv -fno-strict-aliasing \
    -I"$ROOT/Core" -I"$ROOT/Sources/CPokeCore/include" -std=c++17 \
    -o "$OUT" Core/ct_adapter_test.cpp \
    Core/mku_adapter.cpp Core/khbbs_adapter.cpp Core/dbz_adapter.cpp Core/dbzar_adapter.cpp Core/dbztt_adapter.cpp Core/dissidia_adapter.cpp Core/dissidia012_adapter.cpp \
    Core/dq9_adapter.cpp Core/osk_echo.cpp Core/nes_adapter.cpp \
    Core/n64_adapter.cpp Core/genesis_adapter.cpp Core/ps1_adapter.cpp Core/ps2_adapter.cpp Core/mkt_adapter.cpp Core/cc_adapter.cpp Core/alttp_adapter.cpp Core/ct_adapter.cpp Core/alttp_text.cpp Core/alttp_names.cpp Core/alttp_rooms.cpp Core/alttp_graph.cpp Core/alttp_dungeon_graph.cpp Core/adapters.cpp Core/announce.cpp \
    -lm
"$OUT"
