# Ideas

Possible additions, not planned work. Ranked by value for trance production
per unit of effort. Effort is an estimate: S is about a day, M a few days,
L a release of its own.

Written 2026-12-08, after version 0.2.0. Nobody has checked whether MIDI out
or a resizable UI already exist in some form.

| # | Idea | What it gives | Effort |
|---|---|---|---|
| 1 | Roll / ratchet with level ramp | Hold a roll button (1/8, 1/16, 1/32, automatable rate) and the snare or clap rolls with a rising level: the trance build. | M |
| 2 | Pattern switch by MIDI note, plus chain | Notes in a low octave select patterns, quantised to the bar, so the DAW arrangement drives intro, peak and build. A chain inside the plugin covers standalone use. | M |
| 3 | Ghost kick for ducking | A second, silent trigger row drives the ducker, so hats and delay keep pumping in a breakdown with no audible kick. It also goes to its own output as a sidechain key for the DAW. | S |
| 4 | Kick tuning readout and long decay | Shows the settled pitch of the bass drum as a note and in Hz, with an extended decay range and pitch-envelope depth, so the kick can be tuned to the key of the track. | S–M |
| 5 | Reverb send with gate | A small plate for clap, snare and rim shot, with an optional gate, and with the return ducked. | M |
| 6 | Per-step probability and micro-timing | Hats that vary, ghost notes, and steps pushed early or late. | M |
| 7 | Per-voice filter and saturation | High-pass and low-pass per channel, and drive on the kick alone instead of the whole mix. | M |
| 8 | Unit variation | A "serial number" seed gives each instance small component tolerances and drift, so no two sound identical. | S |
| 9 | Per-step parameter locks | Tune, decay or delay send per step. The most powerful idea and the largest job: it touches pattern storage, the UI and the state format. | L |
| 10 | MIDI out from the sequencer | The patterns drive other instruments, or layer with samples. | S |
| 11 | Loop and stem export to WAV | Drag audio, not only MIDI, into the DAW. | M |
| 12 | Signed installer and resizable UI | Makes a release usable by other people without Gatekeeper workarounds. | M |
| 13 | More trance patterns | More factory slots for builds and fills. Best after 1 and 2, because the builds can then use rolls. | S |

## Suggested order

1, 2, 3 and 4 together as the next release. They change how the plugin is
played and none of them changes the voice models. 9 afterwards, as a release
of its own.
