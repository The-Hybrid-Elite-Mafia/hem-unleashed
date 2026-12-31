# The visuals: for both apps

The owner made his picks in a try-out page and said on Dec 30, 2026: put them in the equalizer and in the player, both.
These are his visuals. Do not add, drop, restyle or tone any of them down. He goes through them later with Like and Nope, inside the apps.

## What is here
| | |
|---|---|
| `looks/*.frag` | 51 finished shaders, plain OpenGL ES 3.0 text. Nothing left to put together |
| `looks.json` | id, name, `image` (uses a picture), `trails` (draws on top of its own last picture), `cost` (1 = middle), `start` (part of the full size to start at) |
| `show.json` | 430 versions: a look, a number and nine settings, then a tenth (`shake`) and an eleventh (`shine`) on the ones where they are not 1 |
| `thumbs/*.jpg` | 260 x 260 picture of each look for menus |
| `cpp/visuals.h`, `.cpp` | working code: `Ear` (hears), `Show` (picks), `Painter` (draws). Only needs OpenGL ES 3.0 |
| `cpp/check.cpp` | tests all of it without a window. Its first lines say how to run it |

The Player chat owns the visual engine: move `cpp` into `engine/visualizer`, make it your own, and keep the tests running. The Equalizer chat takes it from there at a fixed commit, as always.
Pack the shaders and pictures inside the app. No internet. All of the code is original and GPL-3.0-or-later. The pictures in `thumbs` are part of it.

## How it must behave, the same in both apps
- A button **Visuals** turns them on in the big window (cover or curve). Tap the picture: full screen. Back or tap: out again.
- **Three places, all of them with both sizes** (the owner, Dec 30): the player's main screen, the equalizer page inside the player, and the separate equalizer app.
- **Two sizes, his choice: in the window, or full screen.** Full screen is a must. It fills the whole phone edge to edge, with the status bar and the navigation bar hidden, upright and sideways. A full screen button he can see is there in all three places, besides the tap. A setting picks which size visuals open in, and the app remembers it.
- In the player and its equalizer page it is one and the same show: going from one to the other does not start it over.
- **It runs by itself.** A new one every 10 seconds, always. Setting: 5, 10, 20, 30 seconds, or stay on this one.
- The new one melts in over 0.6 seconds. No black in between, no freeze.
- Shuffled: nothing comes round again until the rest had a turn, and never the same look twice in a row. `Show` does this.
- Under the picture, in the armor look: **Nope** (thumb down), **Next**, **Like** (thumb up). In full screen they lie over the picture, hide after 3 seconds, and the first tap only brings them back.
- **Not rated: stays in. Like: saved, stays in. Nope: out for good, and the next one starts right away.**
- In Menu, Visuals: play all or only my likes, the list of likes, the list of what was kicked out with a way to bring back one or all, seconds, screen stays on, and a wall of the 51 looks to start any of them.
- The name of what is playing shows small ("Glow Woods 4"). The first version of a look shows just the name.
- Likes and nopes are saved by `Item::id()` right away, survive updates, and go in the backup. If both apps are installed, sharing them would be nice, but say so if it is hard.
- The picture used by Photo Star, Photo Storm and Photo Tunnel: a photo the owner picks, else the cover of the song playing. The two `photo-` looks only play when there is one. `planet-tunnel` always may; with no picture at all give it the crown from the app's own badge.
- Nothing playing: they keep moving slowly (`Ear::silence`). Paused or out of sight: stop drawing.
- Never on a page where the music would suffer. If sound drops out even once with visuals on, that is a bug.

## Drawing
- One thread with its own GL context, never the audio thread or the thread that draws the screens.
- Building a shader can take a phone half a second or more. Start the next one (`warm`) as soon as the last change is done, and only change when `ready` says so. If the phone cannot tell (`GL_KHR_parallel_shader_compile` missing), build on a second thread with a shared context.
  Keep finished ones on disk with `save` and `restore`, so it only happens once. The key: app version, `GL_RENDERER` and `GL_VERSION`.
- `Painter` draws smaller when the phone is slow and bigger when there is room, and remembers that for each look. Start at `start` from looks.json, and never above 1440 pixels on the short side.
- A screen that runs at 120: draw the visuals at 60, on every second tick.
- Hot phone (`PowerManager` thermal status moderate or worse): go down to 30 a second and half size, and say nothing.
- The context can be lost any time: make a new `Painter` and go on with the same look.
- Phone in "remove animations" mode: run at a third of the speed, no melting.
- `u_resolution` is what is really drawn, not the screen. `Painter` handles that.

## Hearing
`Ear::step` takes the newest 2048 samples that are **coming out of the speaker now** (both sides added and halved) once per picture.
- **Player**: from the tap of finished sound, minus the delay of the device. Bluetooth is late by a lot, so use the real number.
- **Equalizer on Android**: from the phone's own analyzer, the way `Bars.kt` does it already: `getWaveForm`, 1024 steps, 8 bit, (value - 128) / 128. Use `SCALING_MODE_NORMALIZED`. Tested with 1024: beats still come out right.
  The phone only gives this out with its "record audio" permission. Ask for it the first time he turns visuals on, in plain words: "Android calls this the microphone. We only use it to see the music, never to record or listen to you." If he says no, the visuals still run, just not with the music, and the page says so with a button to try again.
- **Windows**: the player as above, the equalizer from the sound passing through it.

## What was checked, and what was not
- The first 41 compile in three different strict readers and draw the same as the try-out page (Mesa and Chrome, average difference under 1 of 255; Paint Fight 3, because it builds on its own splashes).
- Each version was run over a few seconds of one loud song: at most 6 light and dark swings of 10% in any second, over the whole picture and in 18 parts of it.
- **Not checked: any real phone**, how fast they run there, battery and heat, and whole songs. The Windows app needs OpenGL ES through ANGLE, or the same text under desktop OpenGL 4.3 or newer; neither was tried.
- If one is broken or crawls on his phone even at the smallest size, leave it out of the show, tell him which one, and write it in REQUESTS.

## His own truck
`big-rig-7` is the one the owner saved himself: the red truck, all nine settings plain. It is his second favorite. Show it as "My Big Rig 1", and let it start out already liked.

## Rain, guitar and butterflies in real 3D (Dec 31, 2026, late)
Newest part. Take again: `looks/*.frag`, `looks.json`, `show.json`, `thumbs`. The code in `cpp` did not change, only two numbers in `cpp/check.cpp`.
- New: `rain-3d` (Rain Street 3D), `guitar-3d` (Guitar 3D), `garden-3d` (Butterfly Garden 3D), six versions each. 51 looks, 430 versions. All three have a ground, so they follow the drone rule.
- No version of `rainbow-coil` or `backdraft` uses mirrors any more: the mirror made them look flat. Five of them are calmer too (flash limit).
- `garden-3d` is heavy, about like `woods-3d`. Not seen on a real phone.
- The owner also has looks that bring their own picture along (`u_image`, 2048 x 2048, one per look). Those are his private files and are not in this repo. He saves them out of the studio as visualizer files with an `image.png` of about 4 MB, and they use `u_move`, so an opened file must get every input the built in looks get.

## Three more in real 3D, and the drone rule (Dec 31, 2026, night)
Take again: `looks/*.frag`, `looks.json`, `show.json`, `thumbs`. The code in `cpp` did not change.
- New: `shroom-3d` (Mushroom Drone 3D), `wax-3d` (Wax 3D), `temple-3d` (Temple 3D), six versions each. 48 looks, 412 versions.
- The owner about the mushrooms: "it don't need a swirl. It needs to do like a slow drone fly through". So looks with a ground (every `-3d` one, and `shroom-trip`) no longer lean, turn or swirl with the groove; they only breathe a little with the bass. That is in the shaders. The mushroom ones also have a lower groove number, so they stay slow.
- `shroom-trip` has no 3D shine any more, and the moon in the water of `woods-3d` no longer breaks into a white blob.
- `shroom-3d` is the heaviest look of all, a bit heavier than `woods-3d`. Not seen on a real phone.

## The groove (Dec 31, 2026, evening). It REPLACES the shake
The owner saw the shake on his phone: "That shaky shit, left, right, it just ruins the whole thing. With vocals, instrumentals, and bass, that should be pulsing, spinning, swirling." Measured in his recording: the picture flipped left and right 10 to 15 times a second. It is gone. Take these again, whatever version you have:
- all of `looks/*.frag`: `u_hit` is gone, `uniform vec4 u_move` is new. Throw away finished shaders kept on disk.
- `cpp/visuals.h` and `.cpp`: `Heard::move` (how far it has spun, the swirl, the bass pulse, the voice) and `Heard::rush`, worked out in the new `Ear::glide`, all smoothed. `Painter::draw` hands over `u_move` and runs a look's clock faster with `rush`. `Heard::hit` is still there, but nothing draws with it any more.
- **`Ear::silence(dt)` must now be called for every picture while nothing plays**, not once: it lets the motion settle. Do not make a new `Ear` for a pause, a jump in the song or a new song. Use `reset()`: it keeps the turn, so the picture does not jump.
- Bass pulses the picture in and out, voices swirl it, drums and guitar push the spin and the speed. Looks with an up and a down (trucks, woods, city) only lean a little: that is in the shader.
- `show.json`: the tenth number keeps its name (`shake` in the code), but now it is how much groove. All new values.
- The slider in the menu, the window and full screen: call it **Groove: pulse, swirl, spin**, 0 to 200%, 100% to start. If he had moved the old shake slider, start it at 100% again. "Remove animations": a quarter of it, as before.
- `cpp/check.cpp` tests it: the spin never goes backwards and nothing jumps, also when the music stops. Six versions have no groove and still go over the flicker limit in one small part of the picture: `neon-city` 1, 2, 7, `hex-reactor` 4, 6, `fractal-temple` 11. Above 100% was not checked for flicker.
- The 3D shine takes its samples closer together now, so tiny dots no longer turn into little plus signs.

## Real 3D, and the 3D shine (Dec 31, 2026)
The owner: "takes a plain Jane and turns it into this 3D render", and then "use it on the rest of the visuals too". If you took this folder before this part was here, take these again:
- **Four new looks**: `rig-3d`, `woods-3d`, `drive-3d`, `planet-3d` (Big Rig 3D, Glow Woods 3D, Night Drive 3D, Alien Planet 3D), six versions each. The flat ones stay. `looks`, `looks.json`, `show.json` and `thumbs` all have them.
- **3D shine** on 33 others: raised edges, a moving light, glow. It is inside `looks/*.frag`, so throw away finished shaders kept on disk once more. All thumbs are new too.
- `cpp/visuals.h` and `.cpp`: `Mix::shine` (new, the eleventh number, 1 when show.json leaves it out) and `K_SHINE` in `Painter::draw`. Nothing else changed. `cpp/check.cpp` reads eleven numbers and tests it. **A reader of show.json that only takes nine or ten numbers will skip rows: let it take eleven.**
- A shiny look keeps its brightness in the ALPHA of its picture and reads it back from `u_previous` in the next one. So the two pictures that take turns must stay RGBA8, blending off, all four color masks on, as `Painter` does it. What goes on the screen has alpha 1.
- `trails` in looks.json still means the seven that paint on their own last picture. The shiny ones read it too, but need nothing special.
- In Menu, Visuals: a slider **3D shine**, 0 to 100%, 100% to start, that multiplies `shine` in every version, and is remembered. At 0 the picture is the old one. Hide it, or show it dead, while a look without shine plays: the four 3D ones, `fireworks`, and the seven with `trails`.
- `show.json`: more versions have a calmer shake or shine, because they flickered. Likes and nopes keep working, no number changed. `big-rig-7`, the owner's own truck, has shine 0: he saved it plain, leave it plain.
- `woods-3d` is one of the heavy ones, like Shroom Trip. Not seen on a real phone.

## Own files
The try-out page also saves single visuals ending in `.hemviz` or `.hemviz.zip`: a zip with `visual.frag`, `info.json`, `thumb.png` and maybe `image.png`. Same inputs, no `K_` settings. `Painter` draws those as they are. Opening them can come after the show works.
