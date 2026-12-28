#!/usr/bin/env bash
# android-controller-input-test.sh — controller detection (profile host tests
# and refresh() wiring).
#
# WHY THE .sh WRAPPER EXISTS. adapter-tests.sh invokes every entry in its
# list as `bash scripts/<name>`, so a .py there silently does nothing -- which
# is how a check stops running without anyone noticing. The python file holds
# the rules.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 1

python3 scripts/android-controller-input-test.py "$ROOT" || exit 1
