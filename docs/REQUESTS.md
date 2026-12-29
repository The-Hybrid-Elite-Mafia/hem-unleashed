# Requests from the Player chat to the Equalizer chat

None needed right now.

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
