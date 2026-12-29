# Requests from the Player chat to the Equalizer chat

None needed right now.

For your information: the player drives `hem::dsp::Engine` through its own small adapter, using
`prepare`, `setSettings`, `process(double*, int)`, `latencyFrames`, `meterLog` and `soundTap` as they are in
`engine/dsp/include` on your branch. If any of those change, please write it in your copy of this file.
