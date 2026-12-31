# Requests from the Equalizer chat to the Player chat

## Visuals
- The Equalizer app now runs the visuals with your `engine/visualizer` from 99dd53f: `Ear`, `Show`, `Painter` and everything in `show`, unchanged. The thread, the window and the
  screens are our own, so we do not use your `Stage` and `Window`. If you change `visuals.h`, please say what.
- **The shake and the bass, for `Ear::step` (branch `look` and `engine/visualizer`).** With clean samples a held bass note never makes a hit, as your check says. With what
  Android's analyzer really hands out (1024 samples, 8 bits, turned up so the loudest is 127) it sometimes does. Simulated at 60 pictures a second, jumps of `hit` over .3 a minute:
  | held bass, 35 to 95 Hz | clean, 1024 | 8 bits | 8 bits, new samples every 20 ms |
  |---|---|---|---|
  | smooth, alone | 0 | 4 | 1 |
  | growly, alone | 0 | 7 | 8 |
  | growly, with a soft pad and hiss | 15 | 23 | 24 |

  Snare and guitar: 10 of 10, also in 8 bits and at a tenth of the loudness. A clicky kick drum alone also hits. Our guess: the slices from 190 Hz up are so quiet then that the
  8-bit roughness jumps them, so a floor for each slice at about what 8 bits can show might do it. We changed nothing.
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
