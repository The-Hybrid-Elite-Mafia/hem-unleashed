# Starts a fresh Android emulator and waits until it is ready.   . start_emulator.sh <api>
export PATH="$ANDROID_HOME/platform-tools:$ANDROID_HOME/emulator:$PATH"
export ANDROID_AVD_HOME="$PWD/avd"; mkdir -p "$ANDROID_AVD_HOME"  # both tools must agree on the folder
B="$ANDROID_HOME/cmdline-tools/latest/bin"; IMG="system-images;android-$([ "$1" = 37 ] && echo 37.0 || echo "$1");google_apis;x86_64"
sudo chmod 666 /dev/kvm
# The download sometimes arrives broken. Only the download is tried again, never a test.
for try in 1 2 3; do "$B/sdkmanager" "$IMG" emulator platform-tools < <(yes 2> /dev/null) > /dev/null && break; [ $try = 3 ] && exit 1; sleep 15; done
echo no | "$B/avdmanager" create avd -n t -k "$IMG" -d pixel_6 --force > /dev/null
mkdir -p /tmp/cores; echo "/tmp/cores/%e.%p" | sudo tee /proc/sys/kernel/core_pattern > /dev/null; ulimit -c unlimited || true
emulator -avd t -no-window -no-snapshot -no-boot-anim -gpu swiftshader_indirect -memory $([ "$1" -ge 35 ] && echo 6144 || echo 3072) -cores 4 > emulator.log 2>&1 &
sleep 5; kill -0 $! || { cat emulator.log; exit 1; }
timeout 300 adb wait-for-device shell 'while [ "$(getprop sys.boot_completed)" != 1 ]; do sleep 1; done' || { tail -30 emulator.log; exit 1; }
echo "Android $(adb shell getprop ro.build.version.release)"
