# Starts a fresh Android emulator and waits until it is ready.   . start_emulator.sh <api>
export PATH="$ANDROID_HOME/platform-tools:$ANDROID_HOME/emulator:$PATH"
export ANDROID_AVD_HOME="$PWD/avd"; mkdir -p "$ANDROID_AVD_HOME"  # both tools must agree on the folder
B="$ANDROID_HOME/cmdline-tools/latest/bin"
sudo chmod 666 /dev/kvm
phone() { # phone <Android's image number>
  local IMG="system-images;android-$1;google_apis;x86_64" try
  # The download sometimes arrives broken. Only the download is tried again, never a test.
  for try in 1 2 3; do "$B/sdkmanager" "$IMG" emulator platform-tools < <(yes 2> /dev/null) > /dev/null && break; [ $try = 3 ] && return 1; sleep 15; done
  echo no | "$B/avdmanager" create avd -n t -k "$IMG" -d pixel_6 --force > /dev/null
}
mkdir -p /tmp/cores; echo "/tmp/cores/%e.%p" | sudo tee /proc/sys/kernel/core_pattern > /dev/null; ulimit -c unlimited || true
begin() { # begin <more settings>
  emulator -avd t -wipe-data -no-window -no-snapshot -no-boot-anim -memory $([ "$API_NOW" -ge 35 ] && echo 6144 || echo 3072) -cores 4 "$@" > emulator.log 2>&1 &
  EMU=$!; sleep 5; kill -0 $EMU || { cat emulator.log; return 1; }
  timeout 300 adb wait-for-device shell 'while [ "$(getprop sys.boot_completed)" != 1 ]; do sleep 1; done' || { tail -30 emulator.log; return 1; }
}
# Android 17's first image crashes in its own screen program here, before any app is on it: it reads the colors
# under the bar at the bottom, which this emulator answers wrongly. So a newer image, or plain buttons and no bar.
# Whichever keeps the bare phone up for a minute is used. Later crashes still count.
steady() {
  local was now; was=$(timeout 20 adb shell pidof surfaceflinger system_server) || return 1
  sleep 60; now=$(timeout 20 adb shell pidof surfaceflinger system_server) || return 1
  echo "  screen program and system: before $was, after $now, $(timeout 20 adb shell service check package)"
  [ "$was" = "$now" ] && timeout 20 adb shell service check package | grep -q ": found"
}
API_NOW=$1
if [ "$API_NOW" -lt 37 ]; then phone "$API_NOW" || exit 1; begin -gpu swiftshader_indirect || exit 1
else
  up=
  for way in "37.2 bar" "37.0 buttons" "37.2 buttons"; do
    phone "${way% *}" || { echo "no image for $way"; continue; }
    if begin -gpu swiftshader_indirect; then
      if [ "${way#* }" = buttons ]; then timeout 20 adb shell cmd overlay enable-exclusive --category com.android.internal.systemui.navbar.threebutton || true; sleep 10; fi
      if steady; then up=1; echo "the bare phone stays up with: $way"; break; fi
    fi
    echo "the bare phone does not stay up with: $way"
    timeout 20 adb logcat -d -b crash 2> /dev/null | grep "Abort message" | sed "s/.*Abort/Abort/" | sort | uniq -c || true
    kill $EMU 2> /dev/null || true; for _ in $(seq 20); do kill -0 $EMU 2> /dev/null || break; sleep 1; done; kill -9 $EMU 2> /dev/null || true; pkill -9 -f "[q]emu-system.*-avd t" || true
    rm -f avd/t.avd/*.lock; rm -rf /tmp/cores/*; sleep 3
  done
  [ -n "$up" ] || { echo "Android $API_NOW never stayed up here"; exit 1; }
fi
echo "Android $(adb shell getprop ro.build.version.release)"
