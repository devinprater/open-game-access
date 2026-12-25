#!/usr/bin/env bash
# android-sandfly-test.sh — the SandFly speech channel (touch-controls handoff,
# the speech card).
#
# WHY THE .sh WRAPPER EXISTS. adapter-tests.sh invokes every entry in its list
# as `bash scripts/<name>`, so a .py there silently does nothing. The python
# file holds the rules: wiring checks on the AIDL, the Android channel, the
# bridge, Settings and the overlay script, the host test of SpeechCoalescer.kt
# (compiled with a real Kotlin compiler and run on the JVM), and the mutation
# pass that proves each check can fail.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 1

python3 scripts/android-sandfly-test.py "$ROOT" || exit 1
