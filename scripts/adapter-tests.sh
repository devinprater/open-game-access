#!/usr/bin/env bash
# Run all standalone registered-adapter host tests.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

for test_script in dbz-adapter-test.sh dbzar-adapter-test.sh gba-adapter-test.sh dissidia-adapter-test.sh dissidia012-adapter-test.sh dq9-adapter-test.sh mku-adapter-test.sh khbbs-adapter-test.sh alttp-adapter-test.sh mkt-adapter-test.sh cc-adapter-test.sh stadium-adapter-test.sh ct-adapter-test.sh osk-echo-test.sh android-compose-launcher-test.sh; do
  printf '\n== %s ==\n' "$test_script"
  bash "$ROOT/scripts/$test_script"
done
