# HEM Unleashed: rules for every session

Two native apps on one shared C++23 engine, Windows and Android. Two chats work here: **Player** and **Equalizer**.

## Real software only
Android is a real .apk (Kotlin screens, C++ engine through the NDK). Windows is native C++23 with a real Setup.exe. No JUCE, no web pages, no HTML app, no web view wrapper, no Electron, no mockups.

## Who owns what
| Folder | Chat and branch |
|---|---|
| `engine/playback`, `engine/visualizer`, `apps/player-android`, `apps/player-windows`, `installer/player` | Player, branch `player` |
| `engine/dsp`, `apps/suno-test`, `apps/equalizer-android`, `apps/equalizer-windows`, `installer/equalizer` | Equalizer, branch `equalizer` |

Change only your own folders. Use the other chat's parts through their public headers, from its branch at a fixed commit. Need something changed there? Write it in `docs/REQUESTS.md` on your own branch, and read the other branch's copy at the start of every stage.
Workflow files are named `player-*.yml` or `equalizer-*.yml` and start by hand only (`workflow_dispatch`).

## Always
- Our own names, look, icons, words and code. No other product's name anywhere in this repo.
- Audio thread: no allocating, no locks, no waiting, no files. Tested.
- Every control is real and drawn live. No placeholders, no fake numbers.
- This repo is public: no keys, passwords, songs, private notes or personal data. The ASIO SDK is fetched and checksum checked at build time, never committed.
- No merge to main and no public release without the owner's yes.
- No sub-agents. No timers. Everything free.
- **At the visualizer stage: build the loader, then STOP and tell the owner "I'm ready for your visualizers." Do not invent looks.**
