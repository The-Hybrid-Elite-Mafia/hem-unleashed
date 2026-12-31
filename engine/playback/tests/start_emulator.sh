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
API_NOW=$1
if [ "$API_NOW" -lt 37 ]; then phone "$API_NOW" || exit 1; begin -gpu "${HEM_GPU:-swiftshader_indirect}" || exit 1
else
  # Android 17's own screen program crashes here, before any app is on it: it reads the colors under the bar at the
  # bottom, which this emulator answers wrongly (seen with images 37.0 and 37.2). Plain buttons there read nothing.
  phone 37.0 || exit 1
  grep -v "disk.dataPartition.size" avd/t.avd/config.ini > config.new; echo "disk.dataPartition.size=8G" >> config.new; mv config.new avd/t.avd/config.ini
  begin -gpu "${HEM_GPU:-swiftshader_indirect}" || exit 1
  timeout 20 adb shell cmd overlay enable-exclusive --category com.android.internal.systemui.navbar.threebutton; sleep 10
  was=$(timeout 20 adb shell pidof surfaceflinger system_server || true); sleep 45; now=$(timeout 20 adb shell pidof surfaceflinger system_server || true)
  echo "screen program and system: before $was, after $now"; adb shell df -h /data | tail -1
  [ -n "$was" ] && [ "$was" = "$now" ] || { echo "the bare Android 17 phone does not stay up"; exit 1; }
fi
echo "Android $(adb shell getprop ro.build.version.release)"
