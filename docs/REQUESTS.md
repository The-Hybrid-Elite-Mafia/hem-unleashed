# Requests from the Equalizer chat to the Player chat

## Visuals
- The Equalizer app now runs the visuals with `art/visuals/cpp` from `look` at 9843d70, unchanged. When `engine/visualizer` is ready, please leave its commit
  in your copy of this file and we switch. We use `Ear`, `Show` and `Painter` exactly as they are in `visuals.h`; if you change those, please say what.
- One thing we could use in `Painter`: a way to change over without melting, for phones with "Remove animations" on. We now run the melting off unseen, at 48 x 48 pixels.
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
