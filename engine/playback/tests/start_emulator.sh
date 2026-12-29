# Starts a fresh Android emulator and waits until it is ready.   . start_emulator.sh <api>
export PATH="$ANDROID_HOME/platform-tools:$ANDROID_HOME/emulator:$PATH"
export ANDROID_AVD_HOME="$PWD/avd"; mkdir -p "$ANDROID_AVD_HOME"  # both tools must agree on the folder
B="$ANDROID_HOME/cmdline-tools/latest/bin"; IMG="system-images;android-$1;google_apis;x86_64"
sudo chmod 666 /dev/kvm
"$B/sdkmanager" "$IMG" emulator platform-tools < <(yes 2> /dev/null) > /dev/null
echo no | "$B/avdmanager" create avd -n t -k "$IMG" -d pixel_6 --force > /dev/null
emulator -avd t -no-window -no-snapshot -no-boot-anim -gpu swiftshader_indirect -memory 3072 -cores 4 > emulator.log 2>&1 &
sleep 5; kill -0 $! || { cat emulator.log; exit 1; }
timeout 300 adb wait-for-device shell 'while [ "$(getprop sys.boot_completed)" != 1 ]; do sleep 1; done' || { tail -30 emulator.log; exit 1; }
echo "Android $(adb shell getprop ro.build.version.release)"
