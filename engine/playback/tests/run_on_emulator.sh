#!/usr/bin/env bash
# Runs the test program inside an Android emulator.   run_on_emulator.sh <api> <program folder> <fixtures folder>
set -euo pipefail
API="$1" T="$2" FX="$3"
B="$ANDROID_HOME/cmdline-tools/latest/bin"; IMG="system-images;android-$API;google_apis;x86_64"
export PATH="$ANDROID_HOME/platform-tools:$ANDROID_HOME/emulator:$PATH"
export ANDROID_AVD_HOME="$PWD/avd"; mkdir -p "$ANDROID_AVD_HOME"  # both tools must agree on the folder
sudo chmod 666 /dev/kvm
"$B/sdkmanager" "$IMG" emulator platform-tools < <(yes 2> /dev/null) > /dev/null
echo no | "$B/avdmanager" create avd -n t -k "$IMG" --force > /dev/null
emulator -avd t -no-window -no-snapshot -no-boot-anim -gpu swiftshader_indirect -memory 3072 -cores 4 > emulator.log 2>&1 &
sleep 5; kill -0 $! || { cat emulator.log; exit 1; }
timeout 300 adb wait-for-device shell 'while [ "$(getprop sys.boot_completed)" != 1 ]; do sleep 1; done' || { tail -30 emulator.log; exit 1; }
adb shell getprop ro.build.version.release
P=/data/local/tmp/hem
adb shell mkdir -p $P/fx; adb push "$T"/. $P/ > /dev/null; adb push "$FX"/. $P/fx/ > /dev/null
adb shell chmod 755 $P/hem_playback_tests
bad=0
for g in sheets tags decode sound queue player stream library order android; do
  timeout 300 adb shell "cd $P && TMPDIR=$P LD_LIBRARY_PATH=$P HEM_FIXTURES=$P/fx ./hem_playback_tests $g" || { echo "GROUP $g FAILED"; bad=1; }
done
adb emu kill || true
exit $bad
