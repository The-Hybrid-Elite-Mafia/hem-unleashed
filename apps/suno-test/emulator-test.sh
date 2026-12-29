#!/usr/bin/env bash
# Runs the sound test app on a running emulator against the stand-in music app, and checks the readings.
# Usage: emulator-test.sh <app.apk> <tone.apk>
set -uo pipefail
APP=com.hybridelitemafia.unleashed.soundtest
TONE=com.hybridelitemafia.unleashed.tone
WAIT=${WAIT:-12}   # seconds to let things settle; more on slow machines
bad=0
adb root >/dev/null; adb wait-for-device
adb install -r -g "$1" >/dev/null && adb install -r "$2" >/dev/null || { echo "install failed"; exit 1; }
adb shell appops set $APP PROJECT_MEDIA allow      # answers the capture question
adb shell input keyevent WAKEUP; adb shell wm dismiss-keyguard

screen() {
  adb shell uiautomator dump /sdcard/s.xml >/dev/null 2>&1
  adb shell cat /sdcard/s.xml | grep -oE '(text|content-desc)="[^"]+"' | sed -E 's/^[a-z-]+="//; s/"$//; s/&#10;/\n/g'
}
tap() {  # taps the button with this text
  local b
  b=$(adb shell "uiautomator dump /sdcard/s.xml >/dev/null; cat /sdcard/s.xml" | grep -oE "text=\"$1\"[^>]*bounds=\"[^\"]+\"" | head -1 | grep -oE '[0-9]+' | tail -4 | tr '\n' ' ')
  set -- $b
  [ $# = 4 ] && adb shell input tap $((($1 + $3) / 2)) $((($2 + $4) / 2))
}
expect() {  # name, pattern, text
  if grep -qE "$2" <<<"$3"; then echo "  ok: $1"; else echo "  FAIL: $1 (wanted: $2)"; bad=1; fi
}
round() {  # title, tone extras
  echo "$1"
  adb shell am force-stop $APP; adb shell am force-stop $TONE
  adb shell am start -W -n $APP/.MainActivity --es app $TONE >/dev/null
  tap Start; sleep 3
  adb shell am start -n $TONE/.ToneActivity $2 >/dev/null; sleep 2
  adb shell am start -W -n $APP/.MainActivity >/dev/null; sleep "$WAIT"
  seen=$(screen)
  sed 's/^/    /' <<<"$seen"
}
media() { adb shell cmd media_session volume --stream 3 --get 2>/dev/null | grep -oE 'volume is [0-9]+' | grep -oE '[0-9]+'; }

adb shell cmd media_session volume --stream 3 --set 8 >/dev/null 2>&1
round "1. App that announces its session: muted by session" "--ez announce true"
expect "sound comes through" "Sound came through: yes" "$seen"
expect "muted by session" "muted by: session [0-9]+" "$seen"
expect "delay measured" "Delay: [0-9]+ ms" "$seen"
expect "input still at full level while the original is muted" "In level -[5-7] dB" "$seen"

round "2. App that says nothing: muted by volume swap" ""
expect "sound comes through" "Sound came through: yes" "$seen"
expect "muted by swap" "muted by: volume swap" "$seen"
expect "input still at full level while media volume is zero" "In level -[5-7] dB" "$seen"
expect "media volume is zero" "^0$" "$(media)"
tap Stop; sleep 3
expect "media volume is back" "^8$" "$(media)"

adb shell pm grant $APP android.permission.DUMP
round "3. Same, with the special permission: finds the session itself" ""
expect "muted by session" "muted by: session [0-9]+" "$seen"

round "4. App that blocks capture: says so" "--ez block true"
expect "no sound, and says it" "may block capture" "$seen"
expect "volume left alone" "^8$" "$(media)"

adb shell am force-stop $TONE; tap Stop
crash=$(adb logcat -d -b crash | grep -A8 "$APP" | head -30)
[ -z "$crash" ] || { echo "CRASH: $crash"; bad=1; }
exit $bad
