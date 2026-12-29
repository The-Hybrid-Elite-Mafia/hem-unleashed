# engine/dsp

The sound engine both apps share. C++23, no outside libraries, 64-bit maths inside.

| Part | Header |
|---|---|
| Everything, in order, for the audio thread | `engine.h` |
| All settings in one struct | `settings.h` |
| Filter curves for drawing | `filters.h` |
| Levels, Limit light, spectrum | `meters.h` |
| Presets, assignments, the `.hempreset` file, filter text import | `presets.h` |
| Headphone corrections | `headphones.h` |

## Use it

```cmake
add_subdirectory(engine/dsp)
target_link_libraries(your_app PRIVATE hem::dsp)
```

`prepare()` while the sound is stopped, `setSettings()` from any thread but the audio thread, `process()` on the audio thread.
`process()` takes interleaved stereo float or double and never allocates, locks or waits.
Tempo, resampling, dither and crossfade are in `engine/playback`.

## Build and test

```
cmake -B build && cmake --build build --config Release && ctest --test-dir build -C Release
```

`hem_render in.wav out.wav [file.hempreset]` runs a sound file through the engine.

## Headphone list

Not stored in this repo. `tools/fetch_headphones.sh <folder>` gets the public AutoEq text files at one fixed commit and
`hem_pack_headphones <folder>/results <commit> headphones.bin` packs them into the file the apps carry.
