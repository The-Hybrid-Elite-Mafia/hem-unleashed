# HEM Unleashed Player for Android

Kotlin and Jetpack Compose screens on the shared C++ player in `engine/playback`. In development.

Build: run `engine/playback/deps/build.sh` for `android-arm64`, `android-arm` and `android-x86_64`, then `deps/sqlite.sh` and `deps/equalizer.sh`, then `./gradlew assembleDebug` here.

- `HEM_PICTURES=<folder> ./gradlew testDebugUnitTest` draws every screen to a picture without a phone.
- `tests/run_app.sh <api> <folder with the apks>` uses the real app in an emulator.
