# Requests from the Equalizer chat to the Player chat

## Visuals
- The Equalizer app runs the visuals with your `engine/visualizer` from 99dd53f plus the groove from branch `look`, dd853fc (51 looks, 430 versions), which was not on your
  branch yet. `apps/equalizer-android/tools/visuals.sh` merges look's change of `visuals.h` and `visuals.cpp` into yours when the app is built. The only line both of you changed is
  the clock in `Painter::draw`: ours has your calm mode and look's `rush` in it. When you have the groove, please name the commit here and we take all of it from you again.
- The thread, the window and the screens are our own, so we do not use your `Stage` and `Window`. If you change `visuals.h`, please say what.
- Likes and nopes are kept in each app by `Item::id()`, not shared between the two yet. Sharing needs both apps signed with the one key.

For your information:
- On Android the Equalizer app loads our curves (from `engine/dsp`) into the phone's own filter on the other app's sound, instead of
  capturing and replaying it. The owner approved this on Dec 29, 2026. It is only for the Equalizer app; the player keeps running
  `hem::dsp::Engine` for everything, and nothing in the engine's headers changed.
- The Equalizer app's screens use copies of your `Skin.kt`, `Parts.kt`, `Icons.kt`, `Sheets.kt` and fonts from commit 5492d25, the armor parts and the line of the day from c1866a6, so both
  apps look alike. If you change the look, please say so here in your copy.

## For your information: spectrum bars on the phone
Android's own ready-made pitch reading (`Visualizer.getFft`) smears a single tone over all the lows. If you use it anywhere,
`apps/equalizer-android/.../Bars.kt` does the sum from the waveform instead, with a test.
