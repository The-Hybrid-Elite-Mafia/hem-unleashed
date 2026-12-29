# What the player builds on

No outside code is copied into `engine/playback`. These parts are fetched at build time from their own projects,
with the exact version, address and checksum in `engine/playback/deps/versions.sh`.

| What | Used for | License |
|---|---|---|
| [FFmpeg](https://ffmpeg.org) 8.1.2, audio parts only, kept as separate shared libraries | reading and decoding song files | LGPL 2.1 or later |
| [TagLib](https://taglib.org) 2.1.1 | song names, covers, lyrics, ratings | LGPL 2.1 or MPL 1.1 |
| [The SoX Resampler library](https://sourceforge.net/projects/soxr/) 0.1.3 | the second sample rate converter | LGPL 2.1 or later |
| [libopenmpt](https://lib.openmpt.org) 0.8.11 | tracker music (MOD, XM, IT, S3M and others) | BSD 3-clause |
| [ASIO SDK](https://www.steinberg.net/developers/) 2.3.5, Windows only | sound through ASIO drivers | its GPLv3 option |
| MinGW-w64 runtime and winpthreads, GCC runtime, Windows only | what the compiler needs to run | ZPL 2.1, MIT and BSD; GPLv3 with the runtime exception |
| LLVM libc++, Android only | what the compiler needs to run | Apache 2.0 with the LLVM exception |

FFmpeg is built with no GPL-only and no non-free parts; `engine/playback/deps/build.sh` is the exact recipe.
Each app must ship these notices and say where the matching source is.

ASIO is a trademark and software of Steinberg Media Technologies GmbH.

**Other projects read while building this:** none so far, only the public headers and documents of the parts above. The USB driver was written from the public USB Audio Class 1.0 and 2.0 documents and the Linux kernel's public `usbdevice_fs.h`.

## The song library

| What | Used for | License |
|---|---|---|
| [SQLite](https://sqlite.org) 3.55.0 | the library database | public domain |

## The apps

| What | Used for | License |
|---|---|---|
| [Saira and Saira Semi Condensed](https://github.com/Omnibus-Type/Saira), The Saira Project Authors | the lettering, cut down to the weights we use and renamed inside the Windows files | SIL Open Font License 1.1 |
| Armor artwork, Hybrid Elite Mafia | every button, knob, slider, switch and frame | Copyright (C) 2026 Hybrid Elite Mafia, all rights reserved. The code license does not cover it |
| Kotlin, AndroidX and Jetpack Compose | the Android screens | Apache 2.0 |
| [AutoEq](https://github.com/jaakkopasanen/AutoEq), Jaakko Pasanen, fetched at build time by `engine/playback/deps/headphones.sh` | headphone corrections; its license text goes inside the app | MIT; the terms of the people who measured the headphones still have to be checked before a public release |
| Robolectric and JUnit, tests only, not in the app | drawing and testing the Android screens on a computer | MIT and Apache 2.0; EPL 1.0 |
