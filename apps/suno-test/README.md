# Sound test app

A small Android app that answers one question: can another app's sound be captured, run through our engine and
played back with the original muted, and how big is the delay?

- Captures the app you pick with Android's own playback capture (you agree each time).
- Mutes the original in one of three ways:
  - its sound session, when the app announces it or the special permission is given;
  - the phone's main music output, while our copy plays on the fast output (used with headphones; depends on the phone
    mixing the two separately, so it must be confirmed by ear);
  - swapping volumes (media to zero, our copy on the alarm channel). Phone speaker only: with headphones connected Android
    limits the alarm channel to the media volume, which makes our copy nearly vanish.
  Volumes are put back on Stop and on the next start.
- Can also work directly, with no capture and no copy: our curve is loaded into the phone's own filter, on the app's sound
  session if known, otherwise on everything the phone plays (many phones allow that, not all).
- Shows live levels, the delay the phone reports from capture to output, gaps, and a report to send.

`tone/` is a stand-in music app used only by `emulator-test.sh`.
