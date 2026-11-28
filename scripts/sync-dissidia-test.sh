#!/bin/bash
# sync dissidia adapter files into the canonical tree and build+run the host test.
set -eu
R="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
W="$ROOT"
cp -f "$W/Core/dissidia_adapter.cpp Core/dbzar_adapter.cpp" "$R/Core/dissidia_adapter.cpp Core/dbzar_adapter.cpp"
cp -f "$W/Core/dissidia_adapter_test.cpp" "$R/Core/dissidia_adapter_test.cpp"
cp -f "$W/Core/osk_echo.cpp" "$R/Core/osk_echo.cpp" 2>/dev/null || true
cp -f "$W/Core/osk_echo.h" "$R/Core/osk_echo.h" 2>/dev/null || true
cp -f "$W/Core/adapters.cpp" "$R/Core/adapters.cpp"
cp -f "$W/Core/genesis_adapter.cpp" "$R/Core/genesis_adapter.cpp"
cp -f "$W/Core/ps1_adapter.cpp" "$W/Core/ps2_adapter.cpp" "$R/Core/ps1_adapter.cpp" "$R/Core/ps2_adapter.cpp"
cp -f "$W/Core/mkt_adapter.cpp" "$R/Core/mkt_adapter.cpp"
cp -f "$W/Core/mkt_adapter.h" "$R/Core/mkt_adapter.h"
cp -f "$W/Core/cc_adapter.cpp" "$R/Core/cc_adapter.cpp"
cp -f "$W/Core/cc_adapter.h" "$R/Core/cc_adapter.h"
cp -f "$W/Core/mku_adapter.cpp" "$R/Core/mku_adapter.cpp" 2>/dev/null || true
cp -f "$W/scripts/build-host.sh" "$R/scripts/build-host.sh"
cp -f "$W/scripts/core-sources.sh" "$R/scripts/core-sources.sh"
cp -f "$W/scripts/psp-find-widget.py" "$R/scripts/psp-find-widget.py" 2>/dev/null || true
cp -f "$W/scripts/psp-find-uiroot.py" "$R/scripts/psp-find-uiroot.py" 2>/dev/null || true
cp -f "$W/scripts/psp-find-uiroot2.py" "$R/scripts/psp-find-uiroot2.py" 2>/dev/null || true
cp -f "$W/scripts/psp-find-uiroot3.py" "$R/scripts/psp-find-uiroot3.py" 2>/dev/null || true
cp -f "$W/scripts/psp-find-uiroot4.py" "$R/scripts/psp-find-uiroot4.py" 2>/dev/null || true
echo "=== status ==="
git -C "$R" status --short
mkdir -p /home/devin/oga-test
echo "=== build ==="
g++ -O1 -g -fwrapv -fno-strict-aliasing -I"$R/Core" -I"$R/Sources/CPokeCore/include" -std=c++17 \
  -o /home/devin/oga-test/dissidia-test \
  "$R/Core/dissidia_adapter_test.cpp" \
  "$R/Core/dissidia_adapter.cpp Core/dbzar_adapter.cpp" \
  "$R/Core/osk_echo.cpp" \
  "$R/Core/adapters.cpp" "$R/Core/genesis_adapter.cpp" "$R/Core/ps1_adapter.cpp" "$R/Core/ps2_adapter.cpp" "$R/Core/mkt_adapter.cpp" "$R/Core/cc_adapter.cpp" "$R/Core/mku_adapter.cpp"
echo "build rc=$?"
echo "=== run ==="
/home/devin/oga-test/dissidia-test
