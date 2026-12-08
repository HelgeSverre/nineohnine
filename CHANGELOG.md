# Changelog

All notable changes to NineOhNine. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the versions
follow [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.2.0] - 2026-12-08

### Added

- **Kick ducking.** Each bass drum hit pulls down the hi-hat, the crash, the
  ride and the delay. Controls: AMOUNT and RELEASE.
- **Ping-pong delay** in time with the tempo, with sends from the hi-hat,
  the hand clap and the ride. Controls: FEEDBACK, TONE, and the time (1/16,
  1/8T, 1/8, 1/8D, 1/4).
- **Compressor and drive** for the stereo mix.
- **One output for each voice** (ten mono outputs) in VST3, CLAP and LV2,
  with the OUTPUTS switch: MIX or SEPARATE.
- **FX page** in the right-hand panel of the editor, next to the PATTERN
  page.
- **Trance kit.**
- Eleven parameters, numbers 58 to 68. The README lists all parameters.

### Changed

- The three trance patterns (C-01 to C-03) are new: "Uplifting Trance",
  "Trance Peak (Ride)" and a build bar that goes from 8th to 16th notes.
  A session keeps the patterns that it stored.
- A kit sets the effects too. The five older kits switch them off.
- VST3, CLAP and LV2 have 12 output channels, not 2. A host can ask for
  the outputs of an older session again.
- The Audio Unit keeps the stereo output only.
- The controls of the PATTERN page moved down to make room for the tabs.

The effects work only in the Extended mode, and at their default positions
they are off. The numbers of the parameters 0 to 57 did not change.

## [0.1.1] - 2026-12-08

### Fixed

- CLAP: a host that gives the saved state in small parts got the default
  values of the parameters back.

## [0.1.0] - 2026-12-08

The first release: the eleven voices of the TR-909, the step sequencer with
48 patterns, the Authentic and the Extended mode, five kits, MIDI input,
MIDI file export and drag, as VST3, CLAP, LV2 and Audio Unit for macOS,
Linux and Windows.

[0.2.0]: https://github.com/HelgeSverre/nineohnine/compare/v0.1.1...v0.2.0
[0.1.1]: https://github.com/HelgeSverre/nineohnine/compare/v0.1.0...v0.1.1
[0.1.0]: https://github.com/HelgeSverre/nineohnine/releases/tag/v0.1.0
