#!/usr/bin/env bash
# cc-adapter-test.sh — build and run the Chrono Cross adapter's host test.
#
# Feeds the adapter a synthetic 2 MiB PS1 RAM buffer with Disc 1 (SLUS-01041)
# structures planted at verified addresses. Milliseconds, no ROM required.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

OUT="${OUT:-$HOME/oga-cc-test}"
rm -f "$OUT"

g++ -std=c++17 -O1 -g -ICore -ISources/CPokeCore/include \
    -o "$OUT" Core/cc_adapter_test.cpp \
    Core/cc_adapter.cpp Core/mkt_adapter.cpp Core/ps1_adapter.cpp Core/ps2_adapter.cpp \
    Core/n64_adapter.cpp Core/genesis_adapter.cpp Core/nes_adapter.cpp \
    Core/alttp_adapter.cpp Core/ct_adapter.cpp Core/alttp_text.cpp Core/alttp_names.cpp Core/alttp_rooms.cpp Core/alttp_graph.cpp Core/alttp_dungeon_graph.cpp \
    Core/dbz_adapter.cpp Core/dbzar_adapter.cpp Core/dbztt_adapter.cpp Core/dissidia_adapter.cpp Core/dissidia012_adapter.cpp Core/dq9_adapter.cpp Core/mku_adapter.cpp Core/khbbs_adapter.cpp Core/osk_echo.cpp \
    Core/adapters.cpp Core/announce.cpp
"$OUT"
