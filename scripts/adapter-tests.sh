#!/usr/bin/env bash
# Run all standalone registered-adapter host tests.
# Runs concurrently (default: nproc; override with OGA_TEST_JOBS=1 for serial)
# because every script builds into its own output directory, and replays each
# script's output in list order so failures remain readable.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

TESTS=(
  dbz-adapter-test.sh
  dbzar-adapter-test.sh
  dbztt-adapter-test.sh
  gba-adapter-test.sh
  dissidia-adapter-test.sh
  dissidia012-adapter-test.sh
  dq9-adapter-test.sh
  mku-adapter-test.sh
  khbbs-adapter-test.sh
  alttp-adapter-test.sh
  mkt-adapter-test.sh
  cc-adapter-test.sh
  stadium-adapter-test.sh
  ct-adapter-test.sh
  osk-echo-test.sh
  android-compose-launcher-test.sh
  android-touch-pads-test.sh
  android-controller-input-test.sh
  android-sandfly-test.sh
  android-direct-touch-test.sh
  android-separator-actions-test.sh
)

JOBS="${OGA_TEST_JOBS:-$(nproc 2>/dev/null || echo 4)}"
if ! [[ "$JOBS" =~ ^[0-9]+$ ]] || [ "$JOBS" -lt 1 ]; then
  JOBS=1
fi

if [ "$JOBS" -eq 1 ]; then
  for test_script in "${TESTS[@]}"; do
    printf '\n== %s ==\n' "$test_script"
    bash "$ROOT/scripts/$test_script"
  done
  exit 0
fi

LOG_DIR="$(mktemp -d "${TMPDIR:-/tmp}/oga-adapter-tests.XXXXXX")"
trap 'rm -rf "$LOG_DIR"' EXIT

declare -a PIDS=()
running=0
for test_script in "${TESTS[@]}"; do
  (
    rc=0
    bash "$ROOT/scripts/$test_script" >"$LOG_DIR/$test_script.log" 2>&1 || rc=$?
    printf '%d\n' "$rc" >"$LOG_DIR/$test_script.rc"
  ) &
  PIDS+=("$!")
  running=$((running + 1))
  if [ "$running" -ge "$JOBS" ]; then
    wait -n 2>/dev/null || wait "${PIDS[0]}"
    running=$((running - 1))
  fi
done
wait

failed=()
for test_script in "${TESTS[@]}"; do
  printf '\n== %s ==\n' "$test_script"
  cat "$LOG_DIR/$test_script.log"
  rc="$(cat "$LOG_DIR/$test_script.rc" 2>/dev/null || echo 1)"
  if [ "$rc" -ne 0 ]; then
    failed+=("$test_script (exit $rc)")
  fi
done

if [ "${#failed[@]}" -gt 0 ]; then
  printf '\nFAILED: %s\n' "${failed[*]}" >&2
  exit 1
fi
