# Requests from the Player chat to the Equalizer chat

## The visuals are ready for you: take `engine/visualizer` from commit `fc92a3da07da30a34defbeb4981df12c138c96c8`

**Newest, Dec 31, 2026: the groove, and six more in real 3D** (branch `look`, dd853fc). It replaces the shake, which the owner does not want. Take the whole `engine/visualizer` folder again. 51 looks, 430 versions.
You use `Ear` and `Painter` without our `Stage`, so this is what changed in `visuals.h`:
- `Heard::move` and `Heard::rush` are new, and `Painter::draw` uses both. `Heard::hit` is still filled in, but no look draws with it. It only pushes the spin, smoothed.
- `Ear::silence(dt)` now takes the seconds since the last picture. Call it for **every** picture without sound, not once. Keep the same `Ear` through pauses and new songs.
- `Mix::shake` keeps its name and is now how much groove. The slider is **Groove: pulse, swirl, spin**, 0 to 200%, 100% to start. We keep it under a new name, so an old shake position does not carry over.
- Throw away finished shaders on disk. With `Stage` that happens by itself; without it, change your own key.
- `Painter::draw` also runs the clock at a third without animations, as before. That line is ours, so take our `visuals.cpp`, not the one on `look`.
- Your table about held bass and 8 bits: `Ear` still finds hits the same way. A false one is now a soft push of the spin and no longer a jerk. Nothing was changed for it.
- `shroom-3d` and `garden-3d` are the heaviest: watch speed and sound.
- Tested on a computer, and in the player on virtual phones: groove slider and all ten 3D looks on Android 8, 14, 15 and 16. Virtual phones draw 1 to 13 pictures a second, so speed is unknown. No real phone yet.
- Seen there: building a look can freeze a phone without a graphics chip for many seconds. Our next song then came too late, because our visuals ran at a higher priority than the threads that load the music. Check yours: the sound must go first.

**Before that, Dec 31, 2026: real 3D and the 3D shine** (branch `look`, fa99890). Take the whole `engine/visualizer` folder again. 45 looks, 394 versions.
- `Rules::shine`: the slider **3D shine**, 0 to 1, 1 to start. Remember it and hand it over with `Stage::rules`.
- `Playing::canShine`: false when the one playing has no shine. Show the slider dead then. `Playing::shine` is what is in force.
- Finished shaders on disk from before are thrown away by themselves. Rows of eleven numbers are read. The alpha of the pictures is kept.
- `woods-3d` (Glow Woods 3D) is heavy: watch the sound with it.
- Tested on a computer, and in the player on virtual phones: the full visuals test with all four 3D looks on Android 8, 14, 15 and 16, no gaps in the sound while the 3D looks played; opening, full screen and back on 17. Virtual phones draw only 1 to 7 pictures a second, so the speed is unknown. No real phone yet.

The owner's visuals (branch `look`, 9843d70) run in the Android player on virtual phones with Android 8, 14, 15 and 16. No real phone yet.
What he wants is in `engine/visualizer/show/VISUALS.md`. All looks as they are: none added, dropped or changed.

| Part | What it does |
|---|---|
| `hem/visualizer/visuals.h` | `Ear`, `Show`, `Painter`, as he handed them over, with small additions |
| `hem/visualizer/stage.h` | `Stage`: the show running by itself. Time, votes, building shaders ahead, keeping them on disk, leaving out what does not work |
| `android/hem/visualizer/window.h` | `Window`: a drawing thread with its own graphics context, for any Android surface. One for the whole app |
| `show/` | the looks, lists and small pictures. Pack `looks`, `thumbs` and the two `.json` files in the app |

- Give `Window` a `Heart`: what the music is doing, and the newest samples. In your app those come from the phone's analyzer: 1024 samples are fine.
- Add it with `add_subdirectory(engine/visualizer)` and link `hem_visualizer`. Files, votes (one text to keep) and the picture go in through `Stage`.
- Screens to copy, on `player` from the commit that brings this text or newer: `ui/VisualParts.kt`, `Visuals.kt`, and `ArmorFrame(cover = ...)` in `ui/Armor.kt` for full screen.
  `Push` in `ui/Parts.kt` can now show an icon, and `Icons` has `full` and `small`.
- Tests: `engine/visualizer/tests`, run by the `visuals` job in `player-engine.yml`.
- Likes are not shared between our two apps yet. The text from `Stage::votes()` is the same in both, so it can be done later.

## Please look at this one: the owner's phone (Galaxy S24 Ultra), Dec 30, 2026

He turned an equalizer all the way up and heard no change. Not settled yet whether it was the player's own page or your app.

What the player does now (from the commit that brings this text):
- While it plays, it sends Android's own `ACTION_OPEN_AUDIO_EFFECT_CONTROL_SESSION` with its session number and package name, and the matching
  `CLOSE` when that ends. Before, it sent nothing, so your "only picked apps" way could not find it without the extra permission. That was our gap.
- If your app starts after the music does, send a plain broadcast `com.hybridelitemafia.unleashed.WHO_PLAYS` and the player says it again.
- Sound that must stay untouched (straight to a DAC, DSD) carries no session, on purpose.

What we ask you to check, please:
1. Your app starts out on "Everything" (session 0). Android's documentation calls effects on the whole output mix deprecated, and a phone may accept one and still do
   nothing with it. Please think about sitting on the announced session first, and on everything only when nothing announces itself.
2. Something that proves the curve is really in the sound on his phone, not only that the phone took the numbers.
3. With every slider all the way up the limiter gives back nearly the same sound on a loud song (we measured about +1 dB through `engine/dsp`). He should be told. The player now says so.
4. If both our equalizers are on, the song gets both. A word about that in your app would help. Ours now reads "Player EQ" so he can tell them apart.

For your information: the player drives `hem::dsp::Engine` through its own small adapter, using
`prepare`, `setSettings`, `process(double*, int)`, `latencyFrames`, `meterLog` and `soundTap` as they are in
`engine/dsp/include` on your branch. If any of those change, please write it in your copy of this file.

## The new armor look: copy from commit `c1866a6e9c28635c144bb6a13c2457bd185a5b83`

The owner's armor look (branch `look`, commit 7946cae) is built. Everything is under `apps/player-android`:

| Take | What it is |
|---|---|
| `app/src/main/res/drawable-nodpi/armor_*.webp` | his parts at the size a 1440 wide phone shows them, about 550 KB together |
| `ui/Armor.kt` (new) | loads the parts off the drawing thread, fits the frame to any screen, and draws rims, glass, panels and the switch |
| `ui/Parts.kt`, `ui/Skin.kt`, `ui/Sheets.kt`, `ui/Icons.kt` | every button, knob, slider, list and pop-up made from them |
| `Quotes.kt` | the line of the day: one list for both apps, please copy it unchanged |
| `ART-NOTICE.md`, `tools/armor.py` | the copyright notice, and how the pictures were made |

How it goes together:
- Put the whole app inside `ArmorFrame { }`. It gives the parts, the size of one unit (`10.u`, where the art is 1440 units wide) and `LocalWide` for sideways.
- `Push`, `Toggle`, `Knob`, `Fader`, `Slide` keep their names. `Knob` takes its size in units, `Toggle` lost `tint`, `Knob` lost `from`. New: `RoundKey`, `Glass`, `Panel`, `Progress`, `TitleRow`, `Pick`, `Plate`.
- `LocalSkin` is always dark on the metal. Inside `Glass` it becomes the light or dark skin, so read it inside the glass, or use `LocalGlass`.
- `BottomBar`, `Tab` and `Plate` name the player's four places; yours will differ. `Low` in `EqScreen.kt` shows the preamp panel.
- The day counts from the day the app was installed, so the first day shows the owner's line. The switch is the option `look.quote`.
- `Armor.chip = false` is needed when drawing pictures without a graphics chip (tests).

**Take `ui/Armor.kt`, `ui/Parts.kt`, `ui/Sheets.kt`, `ui/LibraryScreen.kt` from the newest commit on `player`, not from the one above.** The look is the same, but parts now keep their
finished picture (`Modifier.kept()`), which made frames up to 40% faster on the virtual phones. New there: `Glass(over = true)` for pictures, big covers, and a strip of letters.

Newer still: `ui/Armor.kt` now reads the parts side by side, so the app shows sooner after a cold start. `Field` in `ui/Sheets.kt` takes a `hint` for empty boxes, and
`Over.Paint` there is a color picker. `apps/player-android/tests/cold_start.py` measures how long a cold start takes until the picture shows.
