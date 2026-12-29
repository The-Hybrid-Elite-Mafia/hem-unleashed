#!/usr/bin/env bash
# Runs the test program inside an Android emulator.   run_on_emulator.sh <api> <program folder> <fixtures folder>
set -euo pipefail
API="$1" T="$2" FX="$3"
. "$(dirname "$0")/start_emulator.sh" "$API"
P=/data/local/tmp/hem
adb shell mkdir -p $P/fx; adb push "$T"/. $P/ > /dev/null; adb push "$FX"/. $P/fx/ > /dev/null
adb shell chmod 755 $P/hem_playback_tests
bad=0
for g in analysis sheets tags decode sound queue player stream library order session android; do
  timeout 300 adb shell "cd $P && TMPDIR=$P LD_LIBRARY_PATH=$P HEM_FIXTURES=$P/fx ./hem_playback_tests $g" || { echo "GROUP $g FAILED"; bad=1; }
done
adb emu kill || true
exit $bad
