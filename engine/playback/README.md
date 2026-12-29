# HEM Unleashed playback engine

Song files and radio streams in, sound out. C++23, builds alone, for Windows, Android and Linux (tests).

**Path of the sound:** file or stream, decode, ReplayGain, sample rate, tempo, mix (gapless or crossfade),
a 300 ms queue, then on the audio thread: equalizer slot, fades, volume, visualizer tap, dither, device.
Everything inside is 64-bit. The audio thread never asks for memory, waits or touches files.

| Header | What it is |
|---|---|
| `player.h` | the whole player: play, next, seek, fades, settings, events |
| `renderer.h` | the audio thread side, and `Processor`, the slot the equalizer engine plugs into |
| `output.h` | sound devices: WASAPI shared and exclusive, ASIO, AAudio, OpenSL ES, or a recorder |
| `decoder.h`, `byte_source.h` | opening files, phone documents and web streams |
| `resampler.h`, `dither.h`, `tempo.h`, `dsd.h` | rate change, dither, speed without pitch, DSD both ways |
| `tags.h`, `queue.h` | tags, covers, lyrics, CUE, playlists; the lock-free queue |

## Build and test

    deps/build.sh linux
    tests/make_fixtures.sh "$PWD/fixtures"
    cmake -S . -B build -G Ninja -DHEM_FIXTURES="$PWD/fixtures"
    cmake --build build && ctest --test-dir build --output-on-failure

Windows is built on Linux with MinGW-w64: `deps/build.sh windows`, `deps/asio.sh <folder>`, then
`-DCMAKE_TOOLCHAIN_FILE=cmake/mingw.cmake -DHEM_DEPS=... -DHEM_ASIO_SDK=...`.
The GitHub workflow `player-engine` does all of it: Linux on Intel and ARM, memory and thread checkers,
real Windows, and Android emulators.

`hem-render` plays or renders songs from the command line: `hem-render a.flac b.mp3 -o out.wav --crossfade 3000`.

## Known limits

- Songs in Matroska with Vorbis seek to within about 1 ms, not to the exact sample.
- HLS radio (`.m3u8` made of small pieces) is not supported. Normal MP3, AAC, Ogg and FLAC stations are.
- WASAPI has no raw DSD; there it goes as DSD over PCM. Raw DSD needs ASIO.
- No free tool makes APE, MPC, TAK or real studio DSD files, so those decoders have not been tested with real files.

## The song library (`library/`)

`hem/library/library.h` finds music and remembers everything about it: lists, search, playlists, the queue, likes,
play counts, bookmarks, settings, backup. `hem/library/play_order.h` decides what plays next: repeat, shuffle, queue.
Both apps use the same code. It needs SQLite: `deps/sqlite.sh` fetches and checks it. Test groups: `library`, `order`.

A song that moves or disappears for a while keeps its likes, counts and playlist places. If a whole music folder can not
be opened, nothing is changed.
