#!/usr/bin/env bash
# android-touch-pads-test.sh — touch controls card 2: the two direct-touch
# pads (movement pad and face pad).
#
# WHY THE .sh WRAPPER EXISTS. adapter-tests.sh invokes every entry in its
# list as `bash scripts/<name>`, so a .py there silently does nothing --
# which is how a check stops running without anyone noticing. The python
# file holds the rules: wiring checks on TouchControlsOverlay.kt, the host
# test of TouchPadRecognizer.kt (compiled with a real Kotlin compiler and
# run on the JVM), and the mutation pass that proves each check can fail.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 1

python3 scripts/android-touch-pads-test.py "$ROOT" || exit 1
