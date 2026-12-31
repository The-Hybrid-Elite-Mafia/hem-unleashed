# The 3D truck test

A separate small app to find out whether a real 3D engine is worth having. It is not part of the player, has its own name and its
own package (`com.hybridelitemafia.unleashed.truck3d`), and lives only on branch `player-3d-test`.

One scene: our own big rig on a wet road at night, with chrome, headlights, glow, fog and rain. A finger turns the camera, two fingers zoom.
The lights, the glow under the truck, the trailer's lamps and the house windows follow the same `Ear` numbers as the player's visuals.
On the screen: measured frames a second, the longest wait between two, the size it is drawn at, and the gaps in the sound.
A gap in the sound makes the picture lighter at once. The sound never waits for the picture.

| Folder | What |
|---|---|
| `model/truck.py`, `model/sky.py` | draw the truck and the sky from numbers (Blender's `bpy` 5.3.1) |
| `scene/made` | their finished files, and the materials, made with `tools/assets.sh` and Filament 1.82.0's own `matc` |
| `scene` | the scene and its materials, C++ on Filament |
| `tools/get.sh` | fetches Filament 1.82.0, checksum checked |
| `tools/preview.cpp` | draws the scene on a computer without a window |
| `app` | the Android app |

## Licenses

* **The truck, sky, road, city and beat: our own.** No outside model, picture, brand name or badge. Copyright (C) 2026 Hybrid Elite Mafia, GPL-3.0-or-later like the code.
* **[Filament](https://github.com/google/filament) 1.82.0: Apache License 2.0**, free for commercial use. Its text ships in the app.
* The sound engine's parts: `docs/CREDITS-player.md`.
