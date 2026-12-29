#!/usr/bin/env bash
# HEM Unleashed. GPL-3.0-or-later. Runs the real app on a virtual or real phone that is already connected.
# Usage: run_phone.sh <RealAppTest | RealSoundTest | Photos> [serial]     Build first: ./gradlew assembleDebug assembleDebugAndroidTest
# To check what the virtual phone's speaker gets, start it with "-audio wav" and QEMU_WAV_PATH set, run RealSoundTest#forTheRecording, then check_wav.py on that file.
set -euo pipefail
cd "$(dirname "$0")/../app/build/outputs/apk"
A="adb ${2:+-s $2}"; P=com.hybridelitemafia.unleashed.equalizer
$A install -r -g debug/app-debug.apk >/dev/null; $A install -r androidTest/debug/app-debug-androidTest.apk >/dev/null
$A shell settings put global hide_error_dialogs 1   # a slow virtual phone covers the app with its own warnings
out=$($A shell am instrument -w -e class "$P.$1" "$P.test/androidx.test.runner.AndroidJUnitRunner"); echo "$out"
grep -q '^OK' <<<"$out"
