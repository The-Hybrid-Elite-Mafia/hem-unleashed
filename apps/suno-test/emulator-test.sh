#!/usr/bin/env bash
# Runs the sound test app on a running emulator against the stand-in music app, and checks the readings.
# Usage: emulator-test.sh <app.apk> <tone.apk>
set -uo pipefail
# ROUNDS="1 4" runs only those.
APP=com.hybridelitemafia.unleashed.soundtest
TONE=com.hybridelitemafia.unleashed.tone
WAIT=${WAIT:-12}   # seconds to let things settle; more on slow machines
bad=0
ROUNDS=${ROUNDS:-1 2 3 4 5}
want() { [[ " $ROUNDS " == *" $1 "* ]]; }
adb root >/dev/null; adb wait-for-device
adb install -r -g "$1" >/dev/null && adb install -r "$2" >/dev/null || { echo "install failed"; exit 1; }
tone_uid=$(adb shell dumpsys package $TONE | grep -oE "(userId|appId|uid)=[0-9]+" | head -1 | cut -d= -f2)
adb shell pm revoke $APP android.permission.DUMP   # -g gave it; only round 3 has it
adb shell appops set $APP PROJECT_MEDIA allow      # answers the capture question
adb shell input keyevent WAKEUP; adb shell wm dismiss-keyguard

screen() { adb shell dumpsys activity $APP/.MainActivity | tr -d '\r' | sed -n '/START-BUTTON/,/^Phone/p'; }
press_start() {  # the same button starts and stops
  local x
  for _ in 1 2 3 4 5 6; do
    x=$(screen | grep START-BUTTON | cut -d' ' -f2,3)
    [ -n "$x" ] && [ "$x" != "0 0" ] && adb shell input tap $x && return
    sleep 3
  done
  echo "  the Start button never appeared"; bad=1
}
expect() {  # name, pattern, text
  if grep -qE "$2" <<<"$3"; then echo "  ok: $1"; else echo "  FAIL: $1 (wanted: $2)"; bad=1; fi
}
round() {  # title, tone extras, mute way
  echo "$1"
  adb shell am force-stop $APP; adb shell am force-stop $TONE
  adb shell am start -W -n $APP/.MainActivity --es app $TONE --es way "${3:-AUTO}" >/dev/null
  press_start; sleep 3
  adb shell am start -n $TONE/.ToneActivity $2 >/dev/null
  for _ in $(seq 40); do  # until it really plays
    adb shell dumpsys audio | grep -q "AudioPlaybackConfiguration.*u/pid:$tone_uid/.*state:started" && break
    sleep 1
  done
  adb shell am start -W -n $APP/.MainActivity >/dev/null; sleep "$WAIT"
  seen=$(screen)
  sed 's/^/    /' <<<"$seen"
}
media() { adb shell cmd media_session volume --stream 3 --get 2>/dev/null | grep -oE 'volume is [0-9]+' | grep -oE '[0-9]+'; }

adb shell cmd media_session volume --stream 3 --set 8 >/dev/null 2>&1
if want 1; then
round "1. App that announces its session: muted by session" "--ez announce true"
expect "sound comes through" "Sound came through: yes" "$seen"
expect "muted by session" "muted by: session [0-9]+" "$seen"
expect "delay measured" "Delay: [0-9]+ ms" "$seen"
expect "input still at full level while the original is muted" "In level -[5-7] dB" "$seen"
fi

if want 2; then
round "2. App that says nothing: muted by volume swap" ""
expect "sound comes through" "Sound came through: yes" "$seen"
expect "muted by swap" "muted by: volume swap" "$seen"
expect "input still at full level while media volume is zero" "In level -[5-7] dB" "$seen"
expect "media volume is zero" "^0$" "$(media)"
press_start; sleep 3
seen=$(screen)
expect "stopped" "STATUS Not running" "$seen"
expect "results still say how it was muted after Stop" "muted by: volume swap" "$seen"
expect "media volume is back" "^8$" "$(media)"
fi

if want 3; then
# The app's own granting code, run with the same shell rights the helper app gives it.
adb unroot >/dev/null; sleep 2; adb wait-for-device
adb shell "CLASSPATH=\$(pm path $APP | cut -d: -f2) app_process / $APP.GrantService" | sed 's/^/  /'
adb root >/dev/null; sleep 2; adb wait-for-device
round "3. Same, with the special permission: finds the session itself" ""
expect "permission given by our own code" "Special permission: given" "$seen"
expect "muted by session" "muted by: session [0-9]+" "$seen"
fi

if want 4; then
round "4. App that blocks capture: says so" "--ez block true --ez announce true"
expect "no sound, and says it" "may block capture" "$seen"
expect "not muted" "muted by: nothing" "$seen"
expect "volume left alone" "^8$" "$(media)"
fi

if want 5; then
adb shell pm revoke $APP android.permission.DUMP
round "5. Main output turned down (what headphones get). Ears must judge if our copy survives; here we check it is applied and undone" "" MIX
expect "sound still arrives" "Sound came through: yes" "$seen"
expect "input still at full level" "In level -[5-7] dB" "$seen"
expect "main output held down" "muted by: main output" "$seen"
expect "volume left alone" "^8$" "$(media)"
adb shell dumpsys media.audio_flinger > "${FLINGER:-/dev/null}"
press_start; sleep 3
expect "results kept after Stop" "muted by: main output" "$(screen)"
fi

adb shell am force-stop $TONE; press_start
crash=$(adb logcat -d -b crash | grep -A8 "$APP" | head -30)
[ -z "$crash" ] || { echo "CRASH: $crash"; bad=1; }
exit $bad
