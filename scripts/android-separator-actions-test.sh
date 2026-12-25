#!/usr/bin/env bash
# android-separator-actions-test.sh — the middle separator strip's custom
# accessibility actions for the current adapter (touch-controls handoff,
# 2026-12-25).
#
# WHY THE .sh WRAPPER EXISTS. adapter-tests.sh invokes every entry in its
# list as `bash scripts/<name>`, so a .py there silently does nothing --
# which is how a check stops running without anyone noticing. The python
# file holds the rules: the host test of SeparatorActions.kt (compiled with
# a real Kotlin compiler and run on the JVM), the wiring gates for the
# overlay, launcher, MainActivity and Another Road's provider, and the
# mutation passes that prove each check can fail.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 1

python3 scripts/android-separator-actions-test.py "$ROOT" || exit 1
