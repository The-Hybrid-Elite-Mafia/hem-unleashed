#!/usr/bin/env bash
# Installs the real app in an Android emulator and uses it.   run_app.sh <api> <folder with the two apks>
set -euo pipefail
. "$(dirname "$0")/../../../engine/playback/tests/start_emulator.sh" "$1"
trap 'mkdir -p shots; tail -40 emulator.log | tee shots/emulator.txt' EXIT
sleep $([ "$1" -ge 35 ] && echo 60 || echo 0) # a new Android is still busy with itself after the start
timeout 180 adb install -g "$2/app-debug.apk" > /dev/null; timeout 60 adb install "$2/app-debug-androidTest.apk" > /dev/null
timeout 60 adb shell settings put global window_animation_scale 0; adb shell settings put global transition_animation_scale 0
P=com.hybridelitemafia.unleashed.player
adb logcat -c || true
T=$P.test/androidx.test.runner.AndroidJUnitRunner
adb get-state # a virtual phone that is gone must say so here, not hang
timeout 600 adb shell am instrument -w -e class $P.RealAppTest $T | tee result.txt || true
mkdir -p shots; adb pull /sdcard/Android/data/$P/files/. shots/ > /dev/null 2>&1 || true
adb logcat -d > shots/log.txt || true
grep -E "driver .* Hz" shots/log.txt || true
# Frame times and memory, on a fresh start and with 200 songs. Virtual phones have no graphics chip, so compare, do not trust the size.
adb shell pm clear $P > /dev/null; for x in POST_NOTIFICATIONS READ_MEDIA_AUDIO READ_EXTERNAL_STORAGE; do adb shell pm grant $P android.permission.$x 2> /dev/null || true; done
adb logcat -c || true
timeout 300 adb shell am instrument -w -e class $P.MeasureTest $T | tee measure.txt || true
adb logcat -d | grep -o "MEASURE .*" || true
adb pull /sdcard/Android/data/$P/files/failed-measure.png shots/ > /dev/null 2>&1 || true
# A fresh app from the icon: how long until it shows, and the first tip. First this test build, which Android runs slowly on purpose, then one built like a finished app.
starts() {
  adb logcat -c || true
  timeout 200 python3 "$(dirname "$0")/cold_start.py" $P "$1" || true
  adb logcat -d | grep -o "HEM.*: start: .*" | tail -9 | sed "s/^/MEASURE /" || true
}
adb shell pm clear $P > /dev/null; for x in POST_NOTIFICATIONS READ_MEDIA_AUDIO READ_EXTERNAL_STORAGE; do adb shell pm grant $P android.permission.$x 2> /dev/null || true; done
echo "MEASURE test build"; starts shots/0-start.png
adb uninstall $P > /dev/null; adb install -g "$2/app-measure.apk" > /dev/null
echo "MEASURE finished kind of build"; starts shots/0-start-finished.png
# A phone turns the listed code into fast code by itself, some time after installing. Do that now, and time it again.
adb shell cmd package compile -m speed-profile -f $P; echo "MEASURE finished kind of build, after Android prepared it"; starts shots/0-start-prepared.png
# The smaller build must still work: open every page of the bottom bar.
timeout 420 python3 "$(dirname "$0")/tour.py" $P shots || small=bad
echo "MEASURE app file: $(stat -c %s "$2/app-debug.apk") bytes, arm64 parts only: $(unzip -v "$2/app-debug.apk" | awk '$8 !~ /lib\/(armeabi|x86)/ && NF==8 {n+=$3} END {print n}') bytes"
adb emu kill || true
[ -z "${small:-}" ] || exit 1
grep -q "^OK (" measure.txt || { echo "measuring failed"; exit 1; }
if ! grep -q "^OK (" result.txt; then grep -E "FATAL|AndroidRuntime|F DEBUG|F libc|hemplayer" shots/log.txt | tail -60; exit 1; fi
