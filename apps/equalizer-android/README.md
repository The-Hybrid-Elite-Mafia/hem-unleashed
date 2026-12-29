# HEM Unleashed Equalizer for Android

Kotlin and Jetpack Compose screens. The curves come from `engine/dsp`. In development: the main screens are drawn, the sound is not connected yet.
Our curve is loaded straight into the phone's own filter, on the picked app or on everything the phone plays, so nothing is copied or delayed.

`HEM_PICTURES=<folder> ./gradlew testDebugUnitTest` draws every screen to a picture without a phone, with curves from the real engine code.
