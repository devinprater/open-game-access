#!/usr/bin/env bash
# android-direct-touch-test.sh — SandFly direct touch + landscape (touch-controls
# handoff, 2026-12-25). adapter-tests.sh invokes every entry in its list as
# `bash scripts/<name>`, so the wrapper keeps the .py rules reachable.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 1

python3 scripts/android-direct-touch-test.py "$ROOT" || exit 1
