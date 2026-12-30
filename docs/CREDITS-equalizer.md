# What the sound engine builds on

No outside code is copied into `engine/dsp`.

| What | Used for | License |
|---|---|---|
| Audio EQ Cookbook, Robert Bristow-Johnson (published formulas) | the shapes of the six filter types; the tests check against them | public W3C note, formulas only |
| Trapezoidal state-variable filter, as described in Andrew Simper's technical papers | how those shapes are calculated | published maths, no code used |
| [AutoEq](https://github.com/jaakkopasanen/AutoEq), Jaakko Pasanen | headphone corrections, fetched at build time | MIT, notice must ship with the apps |

**To settle before any public release:** the headphone measurements behind AutoEq come from other people
(oratory1990, crinacle, Rtings, Innerfidelity and more). Their own terms have not been checked yet.

## Sound test app
- Shizuku API 13.1.5 (`dev.rikka.shizuku:api` and `:provider`), MIT license. Used as a library, only to ask for the one-time permission.

## Equalizer app for Android
- Saira and Saira Semi Condensed, The Saira Project Authors, SIL Open Font License 1.1 (license text is inside the app).
- Kotlin, AndroidX and Jetpack Compose, Apache 2.0.
- Tests only, not in the app: Robolectric (MIT and Apache 2.0), JUnit (EPL 1.0).

## Windows
- VB-CABLE virtual audio cable by VB-Audio (Vincent Burel), www.vb-cable.com. It is donationware: free to use, and all participations are welcome.
  Used unchanged, as it comes from its maker. It is not part of this repository.
