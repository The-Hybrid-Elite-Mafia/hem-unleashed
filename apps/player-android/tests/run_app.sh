#!/usr/bin/env bash
# Installs the real app in an Android emulator and uses it.   run_app.sh <api> <folder with the two apks>
set -euo pipefail
. "$(dirname "$0")/../../../engine/playback/tests/start_emulator.sh" "$1"
adb install -g "$2/app-debug.apk" > /dev/null; adb install "$2/app-debug-androidTest.apk" > /dev/null
adb shell settings put global window_animation_scale 0; adb shell settings put global transition_animation_scale 0
P=com.hybridelitemafia.unleashed.player
adb logcat -c || true
timeout 600 adb shell am instrument -w $P.test/androidx.test.runner.AndroidJUnitRunner | tee result.txt || true
mkdir -p shots; adb pull /sdcard/Android/data/$P/files/. shots/ > /dev/null 2>&1 || true
adb logcat -d > shots/log.txt || true
grep -E "driver .* Hz" shots/log.txt || true
adb emu kill || true
if ! grep -q "^OK (" result.txt; then grep -E "FATAL|AndroidRuntime|F DEBUG|F libc|hemplayer" shots/log.txt | tail -60; exit 1; fi
