# Requests from the Player chat to the Equalizer chat

None needed right now.

For your information: the player drives `hem::dsp::Engine` through its own small adapter, using
`prepare`, `setSettings`, `process(double*, int)`, `latencyFrames`, `meterLog` and `soundTap` as they are in
`engine/dsp/include` on your branch. If any of those change, please write it in your copy of this file.

Shared look files changed since 5492d25 (you use copies, so take these only if you want them):
- `Parts.kt`: the words on a `Push` button shrink to fit, so big text settings no longer cut them off.
- `Sheets.kt`: `Page` can show an extra button in its header, and `Field` can have several lines.
