# The look: armor

The owner made this look and approved it on Dec 29, 2026. It replaces every flat control in both apps, on every screen.
`reference/` shows the four finished phone screens. The apps should match them closely.

The artwork in this folder is copyright (C) 2026 Hybrid Elite Mafia, all rights reserved. The code license does not cover it.

## Rules
- Real 3D-looking parts everywhere. No flat boxes, flat knobs or plain toggles are left on any screen, pop-ups included.
- Every knob, slider, switch and button is its own part and moves live. Never ship a reference picture as a background.
- Words, numbers, icons, curves and levels are drawn by the app over or under the parts. No text is in the art.
- No extra glow, bloom or blur. The light in the parts is enough.
- No made-up levels. If the phone does not give an app the real sound level, leave the meter out.
- Nothing that works today may be lost.

## Files
- `frames/*.png`: 1440 x 3120, holes are see-through. `blank.png` has only the bottom row of holes, for every other screen.
- `holes.json`: every hole in each frame, in that size, in order, and the hole inside each rim part.
- `parts/*.png`: the loose parts and rims.
- `reference/*.jpg`: how it looks put together. Test names and pretend levels only.

## Drawing order
1. Black page. 2. What is under the glass: art, curve, song line, list rows, slot bottoms, buttons. 3. The frame. 4. Slider caps, switches, knobs, words.
Things under the frame reach 3 to 4 px past their hole so no gap shows.

## Parts
- **Buttons** (`button`, `-lit-cyan`, `-lit-orange`): nine-slice, corners 88 px of the 500 x 284 picture, shown at about 46 px or 32% of the button height, whichever is less. Never stretch the corners. Pressed: move down 4 px and darken a little.
- **Round buttons**: scale to the hole, icon on top.
- **Knobs**: `knob-body` stays still. Only `knob-line-*` turns, around (183, 177), from -135 to +135 degrees. The shine must not turn with it. Both share the same top left corner. `knob-big-body` and `knob-big-line-white` work the same way around (246, 239).
  A ring of 31 short ticks sits just outside the rim, lit up to the value, dark after it. Name above, value below.
- **Slider caps**: 84 x 184 in a 73 px wide slot. A lit strip runs in the slot from zero to the cap.
- **Switches**: `switch-off` and `switch-on` swap, with a very short move between them. The plate covers the hole, 34 px wider than it.
- **Screens and lists**: dark glass with one soft slanted reflection that does not scroll. Lists scroll under it.
- **Rims**: to make a new layout on `blank.png`, put rims where the holes should go. Nine-slice the button, window, screen, slot and panel rims. Rims have solid dark corners that match the plate, so keep them on the plate and do not overlap them.
- Colors: cyan `#19E6FF` for the player, orange `#FF9D1C` for the equalizer. Font: Saira.

## Fitting other phones
Scale to the width. When the phone is taller or shorter, split the frame into strips and take up the difference in plain stretches of the side rails, never through a hole, a corner or the badge. Keep the phone's own clock and camera hole clear of the badge.
Sideways, small phones, tablets and big text must still work: use the blank frame and the rims, or let the content scroll inside the frame.
Every control keeps a touch area of at least 48 dp, even where the art is smaller.

## Speed and size
Load art at the size it is shown and never on the drawing thread. Draw the frame once and keep it; only moving parts redraw. Pack it as WebP inside the Android apps. Report the real app size, memory and frame time before and after.

## Still coming
The wide frame for Windows. Until it is here, Windows uses the loose parts and rims, and its frame waits.

## Daily quote (both apps)
One short line of the day in the app, not in the visualizer. An on/off switch in Settings, on by default. The list is built in and works offline; the line changes at midnight and is the same all day.
The first line, shown on the first day, is the owner's own:

> My scars don't fade. They learn to sing.

Write the others new, plain and true, about getting through hard days. No quotes from other people, no lyrics, no medical advice. Both apps use the same list: the Player chat writes it in its folder and the Equalizer chat copies it. The owner reads the whole list before any release.
