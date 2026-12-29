# Sound test app

A small Android app that answers one question: can another app's sound be captured, run through our engine and
played back with the original muted, and how big is the delay?

- Captures the app you pick with Android's own playback capture (you agree each time).
- Mutes the original in one of two ways: by its sound session, or by swapping volumes (media to zero, our copy on the
  alarm channel). Volumes are put back on Stop and on the next start.
- Shows live levels, the delay the phone reports from capture to output, gaps, and a report to send.

`tone/` is a stand-in music app used only by `emulator-test.sh`.
