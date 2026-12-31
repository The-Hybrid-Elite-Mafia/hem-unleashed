# HEM Unleashed Equalizer for Android

Kotlin and Jetpack Compose screens. The curves come from `engine/dsp`.
Our curve is loaded straight into the phone's own filter, on the picked app or on everything the phone plays, so nothing is copied or delayed.

`HEM_PICTURES=<folder> ./gradlew testDebugUnitTest` draws every screen to a picture without a phone, with curves from the real engine code.

## Visuals
`tools/visuals.sh` takes the owner's looks, pictures and drawing code from the branch `look` at one fixed commit; the build runs it by itself. Nothing of it is changed.
`Stage.kt` runs them on a thread of their own, builds shaders ahead on another, and keeps the finished ones on the phone. The drawing code moves over to the player's `engine/visualizer` when that is there.
Tests on a phone: `tests/run_phone.sh RealVisualsTest` (on and off, both sizes, votes, hearing, every look drawn, and the shake).
