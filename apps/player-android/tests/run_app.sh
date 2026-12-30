#!/usr/bin/env bash
# Installs the real app in an Android emulator and uses it.   run_app.sh <api> <folder with the two apks>
set -euo pipefail
. "$(dirname "$0")/../../../engine/playback/tests/start_emulator.sh" "$1"
mkdir -p shots
# When the virtual phone itself falls over, say in which part of it.
why() {
  set +e # one step failing here must not hide the rest
  cp emulator.log shots/emulator.txt; tail -12 emulator.log
  # It may still be writing its record, which is big.
  for _ in $(seq 60); do pgrep -f qemu-system > /dev/null && [ -n "$(ls /tmp/cores 2> /dev/null)" ] || break; sleep 1; done
  ls -la /tmp/cores || true
  c=$(ls -t /tmp/cores/* 2> /dev/null | head -1 || true); [ -n "$c" ] || return 0
  command -v gdb > /dev/null || { sudo apt-get update -q > /dev/null 2>&1; sudo apt-get install -yq gdb 2>&1 | tail -2; }; q=$ANDROID_HOME/emulator/qemu/linux-x86_64/qemu-system-x86_64-headless; ls -la "$q"
  sudo timeout 240 gdb -batch -ex "set solib-search-path $ANDROID_HOME/emulator/lib64:$ANDROID_HOME/emulator/lib64/gles_swiftshader:$ANDROID_HOME/emulator/lib64/vulkan:$ANDROID_HOME/emulator/lib64/qt/lib" -ex bt "$q" "$c" 2>&1 | grep -E "^#|terminated|SIG" | tee shots/emulator-stack.txt | head -40
}
trap why EXIT
# The phone's own log, written down as it happens: if the whole virtual phone dies, its last words are here.
timeout 2300 adb logcat -v threadtime > shots/live.txt 2>&1 &
alive() { timeout 20 adb shell true || { echo "the virtual phone died $1"; ps aux | grep -c "[q]emu-system" || true; free -m; tail -60 shots/live.txt; exit 1; }; }
sleep $([ "$1" -ge 35 ] && echo 60 || echo 0) # a new Android is still busy with itself after the start
timeout 180 adb install -g "$2/app-debug.apk" > /dev/null; timeout 60 adb install "$2/app-debug-androidTest.apk" > /dev/null
# On the newest Androids the finished build goes first: it is what people get.
if [ "$1" -ge 35 ]; then
  timeout 180 adb install -g "$2/app-measure.apk" > /dev/null 2>&1 || { adb uninstall com.hybridelitemafia.unleashed.player; timeout 180 adb install -g "$2/app-measure.apk"; }
  timeout 660 python3 -u "$(dirname "$0")/tour.py" com.hybridelitemafia.unleashed.player shots || first=bad
  alive "in the finished build"
  adb uninstall com.hybridelitemafia.unleashed.player > /dev/null; timeout 180 adb install -g "$2/app-debug.apk" > /dev/null
fi
timeout 60 adb shell settings put global window_animation_scale 0; adb shell settings put global transition_animation_scale 0
P=com.hybridelitemafia.unleashed.player
adb logcat -c || true
T=$P.test/androidx.test.runner.AndroidJUnitRunner
adb get-state # a virtual phone that is gone must say so here, not hang
timeout 1100 adb shell am instrument -w -e class $P.RealAppTest $T | tee result.txt || true
alive "in the app tests"
 adb pull /sdcard/Android/data/$P/files/. shots/ > /dev/null 2>&1 || true
adb logcat -d > shots/log.txt || true
grep -E "driver .* Hz|visuals: |full screen is" shots/log.txt | tail -20 || true
# Frame times and memory, on a fresh start and with 200 songs. Virtual phones have no graphics chip, so compare, do not trust the size.
adb shell pm clear $P > /dev/null; for x in POST_NOTIFICATIONS READ_MEDIA_AUDIO READ_EXTERNAL_STORAGE; do adb shell pm grant $P android.permission.$x 2> /dev/null || true; done
adb logcat -c || true
adb shell am force-stop $P; timeout 300 python3 "$(dirname "$0")/tour.py" $P settle || true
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
timeout 660 python3 -u "$(dirname "$0")/tour.py" $P shots || small=bad
echo "MEASURE app file: $(stat -c %s "$2/app-debug.apk") bytes, arm64 parts only: $(unzip -v "$2/app-debug.apk" | awk '$8 !~ /lib\/(armeabi|x86)/ && NF==8 {n+=$3} END {print n}') bytes"
adb emu kill || true
[ -z "${small:-}${first:-}" ] || exit 1
grep -q "^OK (" measure.txt || { echo "measuring failed"; exit 1; }
if ! grep -q "^OK (" result.txt; then grep -E "FATAL|AndroidRuntime|F DEBUG|F libc|hemplayer" shots/log.txt | tail -60; exit 1; fi
