# NineOhNine

![version 0.2.0](https://img.shields.io/badge/version-0.2.0-informational)
![VST3](https://img.shields.io/badge/VST3-supported-success)
![CLAP](https://img.shields.io/badge/CLAP-supported-success)
![LV2](https://img.shields.io/badge/LV2-supported-success)
![Audio Unit](https://img.shields.io/badge/Audio%20Unit-supported-success)
[![licence MIT](https://img.shields.io/badge/licence-MIT-blue)](LICENSE)

**A drum machine plugin that models the circuits of the TR-909.**

The seven analogue voices are models of their circuits: oscillators,
envelopes, diode shapers and transistor amplifiers. The hi-hats and the
cymbals play the 6-bit samples of the hardware through a model of its
converter and filters. The step sequencer follows the timing of the hardware
firmware: 48 ticks for each quarter note, shuffle, flam and two accent
levels.

![The NineOhNine editor](docs/screenshots/nineohnine-playing.png)

## What it does

- **Eleven voices.** Bass drum, snare drum, three toms, rim shot, hand clap,
  closed and open hi-hat, crash and ride.
- **The controls of the hardware, and more.** In the Extended mode each
  voice has extra controls below a line, for example the pitch and the sweep
  depth of the bass drum. In the Authentic mode these controls are at their
  stock positions and the sound is that of the hardware panel.
- **A step sequencer with 48 patterns** in four banks of twelve. Each
  pattern has its own scale, last step, shuffle and flam time.
- **Factory patterns** for house, techno, trance, electro, breaks, jungle,
  drum and bass, and hip-hop. You can change each one and bring the factory
  version back.
- **Sync to the host.** The sequencer follows the tempo, the position and
  the transport of the host, or runs on its own tempo.
- **MIDI.** Notes play the voices. In the Host Note mode, notes on channel 16
  select patterns.
- **Mute and solo** for each voice.
- **Effects** in the Extended mode: the bass drum ducks the hi-hat and the
  cymbals, a ping-pong delay in time with the tempo, a compressor and a
  drive for the mix.
- **One output for each voice** next to the stereo output (VST3, CLAP and
  LV2).

## Formats and systems

| Format | Bundle |
| --- | --- |
| VST3 | `NineOhNine.vst3` |
| CLAP | `NineOhNine.clap` |
| LV2 | `NineOhNine.lv2` |
| Audio Unit (macOS) | `NineOhNine.component` |

The plugin is an instrument. It runs on macOS, Linux and Windows.

| Format | Outputs |
| --- | --- |
| VST3, CLAP, LV2 | The stereo output and ten mono outputs: Bass Drum, Snare Drum, Low Tom, Mid Tom, Hi Tom, Rim Shot, Hand Clap, Hi-Hat, Crash, Ride |
| Audio Unit | The stereo output |

## Install

Download the archive for your system from the
[releases](https://github.com/HelgeSverre/nineohnine/releases) and copy the
bundles to the plugin folders of your system. The table in [Build](#build)
lists the folders.

## Controls

### The voices

The knobs above the line of a section are those of the hardware. The smaller
knobs below the line work only in the Extended mode.

| Section | Hardware knobs | Extended knobs |
| --- | --- | --- |
| **ACCENT** | TOTAL: how much a step on the ACCENT lane adds to all voices | |
| **BASS DRUM** | TUNE (the time of the pitch sweep), LEVEL, ATTACK (the click), DECAY | PITCH, DEPTH (of the sweep), DRIVE |
| **SNARE DRUM** | TUNE, LEVEL, TONE (the length of the noise), SNAPPY (the level of the noise) | DECAY, DEPTH (of the pitch bend), SNAP DCY |
| **LOW, MID, HI TOM** | TUNE, LEVEL, DECAY | DEPTH and BEND (the pitch sweep), TONE |
| **RIM · CLAP** | RIM LEVEL, CLAP LEVEL | Rim shot TUNE and DECAY, clap TUNE and TAIL |
| **HI HAT** | LEVEL, CH DECAY, OH DECAY | TUNE, TONE |
| **CRASH · RIDE** | CR LEVEL, RD LEVEL, CR TUNE, RD TUNE | CR DECAY, RD DECAY |
| **MASTER** | VOLUME | |

The lamp of a section lights when one of its voices gets a hit.

### The header

| Control | What it does |
| --- | --- |
| **KIT** | A click on the name opens the list of kits. The arrows load the previous or the next kit: Init Kit, Deep House, Hard Techno, Tight, Long Boom, Trance. A kit sets the sound controls and the effects, not the sequencer and not the outputs. It shows "Custom" after you change a knob. A host also lists the kits as programs. |
| **PATTERN** | A click on the name opens the list of all 48 patterns, one column for each bank. The arrows select the previous or the next pattern. A `*` marks a pattern that is not the factory version. |
| **AUTHENTIC / EXTENDED** | The mode. |
| **Size button** | Opens the list of editor sizes: 75 %, 100 %, 125 % or 150 %. The session stores the size. On macOS, a size that the display does not show completely is not available. |

### The transport

| Control | What it does |
| --- | --- |
| **START / STOP** | Start and stop the sequencer. With HOST SYNC on, the sequencer also plays while the host plays. |
| **Tempo display** | Drag to set the tempo, 37 to 290 BPM. With HOST SYNC on it shows the tempo of the host. |
| **BANK**, **PATTERN** | Select one of the 48 patterns. A red lamp marks the pattern that plays. A new pattern starts when the current one ends. |
| **PLAY MODE** | **LIVE**: the selected pattern plays. **HOST NOTE**: a note on MIDI channel 16 selects the pattern; notes 0 to 47 are patterns A-01 to D-12. **CHAIN**: after a pattern, the next pattern of the bank that has steps plays. |
| **INT SEQ** | Off: the sequencer makes no sound, and the plugin is a sound module for MIDI notes. |
| **HOST SYNC** | On: tempo, position and transport come from the host. |

### The grid and the pattern panel

| Control | What it does |
| --- | --- |
| **A cell** | A click goes from off to a normal step, to an accented step, to off. Drag to paint. A right-click sets or removes a flam. |
| **ACCENT lane** | A step here is louder on all voices, by the amount of the TOTAL knob. |
| **M / S** | Mute and solo. A muted voice gets no new hits; a sound that plays rings out. |
| **Step keys** | The sixteen steps of the selected instrument, as on the hardware. Select the instrument with its name in the grid or with the boxes below the keys. |
| **SCALE** | The length of a step: 1/16, 1/32, 1/8 triplet or 1/16 triplet. The triplet scales have at most 12 steps. |
| **SHUFFLE** | 0 to 6. Each second step is late by this number of ticks (1/48 of a quarter note). 6 is a swing of 75 %. The 1/32 scale uses half of the value. The triplet scales have no shuffle. |
| **LAST STEP** | The length of the pattern. Click, right-click or scroll. |
| **FLAM** | The time between the two hits of a flam step: off, or 20 ms to 48 ms. It does not change with the tempo. |
| **EDIT** | Copy, paste, clear, shift and fill with random steps. The buttons work on the selected instrument. |
| **EXPORT MIDI** | Saves the selected pattern as a MIDI file. macOS only. |
| **DRAG MIDI** | Drag from this button to a track of the host or to a folder: the selected pattern as a MIDI file. macOS only. |
| **RESTORE FACTORY PATTERN** | Brings the factory version of the selected pattern back. |

The panel has two pages. **PATTERN** shows the controls above from SCALE
down. **FX** shows the effects and the outputs.

### The FX page

![The FX page of the editor](docs/screenshots/nineohnine-effects.png)

The effects work only in the Extended mode. At their default positions they
are off. A kit sets them.

| Control | What it does |
| --- | --- |
| **DUCK: AMOUNT** | How far each bass drum hit pulls down the hi-hat, the crash, the ride and the delay. |
| **DUCK: RELEASE** | The time in which the level returns: 40 ms to 400 ms. |
| **MASTER: COMP** | A compressor for the stereo mix. More is a lower threshold and, in the first quarter of the range, a higher ratio (to 4:1). |
| **MASTER: DRIVE** | A soft limit for the stereo mix. Quiet parts get louder, peaks stay. |
| **DELAY: HI HAT, CLAP, RIDE** | How much of the voice goes to the delay. |
| **DELAY: FEEDBACK** | How many repeats. |
| **DELAY: TONE** | The repeats from dark to thin. |
| **1/16, 1/8T, 1/8, 1/8D, 1/4** | The time of the delay at the tempo of the sequencer: a 16th, an 8th triplet, an 8th, a dotted 8th, a quarter. The first repeat is on the left, the second on the right, and so on. |
| **OUTPUTS** | **MIX**: all voices are on the stereo output. **SEPARATE**: each voice is on its own output only, at its level and after the ducking, and the stereo output carries only the delay. The Audio Unit has the stereo output only. |

A kit does not change OUTPUTS.

A step holds a closed hi-hat or an open hi-hat, not both: the hardware has
one hi-hat voice, and a closed hit stops an open one.

### Mouse and keyboard

| Action | Result |
| --- | --- |
| Drag a knob up or down | Changes the value. Hold Shift for a fine change. |
| Double-click a knob | Sets the default value. |
| Scroll on a knob | Changes the value in steps. Hold Shift for smaller steps. |
| Arrow keys | Change the knob that you clicked last. Shift gives steps of 10. |
| Pointer on a knob | The label shows the value, from 0 to 100. |

## Parameters

A host can automate every parameter. The number is the index of the
parameter in the plugin; a session stores it, so the numbers do not change
between versions. The symbol is the name in LV2. A knob goes from 0 to 1; the
editor shows it as 0 to 100.

| Group | Meaning |
| --- | --- |
| Hardware | A knob of the hardware panel. |
| Extended | Works only in the Extended mode. At the default the voice is the hardware. |
| Effect | Works only in the Extended mode. At the default the effect is off. |
| Mode, Sequencer, Output | Not part of a kit. |

| No. | Name | Symbol | Range | Default | Group |
| --- | --- | --- | --- | --- | --- |
| 0 | Total Accent | `total_accent` | 0 to 1 | 0.5 | Hardware |
| 1 | BD Tune | `bd_tune` | 0 to 1 | 0.5 | Hardware |
| 2 | BD Level | `bd_level` | 0 to 1 | 0.75 | Hardware |
| 3 | BD Attack | `bd_attack` | 0 to 1 | 0.5 | Hardware |
| 4 | BD Decay | `bd_decay` | 0 to 1 | 0.5 | Hardware |
| 5 | SD Tune | `sd_tune` | 0 to 1 | 0.5 | Hardware |
| 6 | SD Level | `sd_level` | 0 to 1 | 0.75 | Hardware |
| 7 | SD Tone | `sd_tone` | 0 to 1 | 0.5 | Hardware |
| 8 | SD Snappy | `sd_snappy` | 0 to 1 | 0.5 | Hardware |
| 9 | LT Tune | `lt_tune` | 0 to 1 | 0.5 | Hardware |
| 10 | LT Level | `lt_level` | 0 to 1 | 0.75 | Hardware |
| 11 | LT Decay | `lt_decay` | 0 to 1 | 0.5 | Hardware |
| 12 | MT Tune | `mt_tune` | 0 to 1 | 0.5 | Hardware |
| 13 | MT Level | `mt_level` | 0 to 1 | 0.75 | Hardware |
| 14 | MT Decay | `mt_decay` | 0 to 1 | 0.5 | Hardware |
| 15 | HT Tune | `ht_tune` | 0 to 1 | 0.5 | Hardware |
| 16 | HT Level | `ht_level` | 0 to 1 | 0.75 | Hardware |
| 17 | HT Decay | `ht_decay` | 0 to 1 | 0.5 | Hardware |
| 18 | Rim Shot Level | `rs_level` | 0 to 1 | 0.75 | Hardware |
| 19 | Hand Clap Level | `cp_level` | 0 to 1 | 0.75 | Hardware |
| 20 | Hi-Hat Level | `hh_level` | 0 to 1 | 0.75 | Hardware |
| 21 | CH Decay | `ch_decay` | 0 to 1 | 0.35 | Hardware |
| 22 | OH Decay | `oh_decay` | 0 to 1 | 0.6 | Hardware |
| 23 | Crash Level | `cr_level` | 0 to 1 | 0.75 | Hardware |
| 24 | Ride Level | `rd_level` | 0 to 1 | 0.75 | Hardware |
| 25 | Crash Tune | `cr_tune` | 0 to 1 | 0.5 | Hardware |
| 26 | Ride Tune | `rd_tune` | 0 to 1 | 0.5 | Hardware |
| 27 | Volume | `volume` | 0 to 1 | 0.7 | Hardware |
| 28 | BD Pitch | `bd_pitch` | 0 to 1 | 0.5 | Extended |
| 29 | BD Depth | `bd_depth` | 0 to 1 | 0.5 | Extended |
| 30 | BD Drive | `bd_drive` | 0 to 1 | 0 | Extended |
| 31 | SD Decay | `sd_decay` | 0 to 1 | 0.5 | Extended |
| 32 | SD Depth | `sd_depth` | 0 to 1 | 0.5 | Extended |
| 33 | SD Snappy Decay | `sd_snap_decay` | 0 to 1 | 0.5 | Extended |
| 34 | LT Depth | `lt_depth` | 0 to 1 | 0.5 | Extended |
| 35 | LT Bend | `lt_bend` | 0 to 1 | 0.5 | Extended |
| 36 | LT Tone | `lt_tone` | 0 to 1 | 0.5 | Extended |
| 37 | MT Depth | `mt_depth` | 0 to 1 | 0.5 | Extended |
| 38 | MT Bend | `mt_bend` | 0 to 1 | 0.5 | Extended |
| 39 | MT Tone | `mt_tone` | 0 to 1 | 0.5 | Extended |
| 40 | HT Depth | `ht_depth` | 0 to 1 | 0.5 | Extended |
| 41 | HT Bend | `ht_bend` | 0 to 1 | 0.5 | Extended |
| 42 | HT Tone | `ht_tone` | 0 to 1 | 0.5 | Extended |
| 43 | Rim Shot Tune | `rs_tune` | 0 to 1 | 0.5 | Extended |
| 44 | Rim Shot Decay | `rs_decay` | 0 to 1 | 0.5 | Extended |
| 45 | Hand Clap Tune | `cp_tune` | 0 to 1 | 0.5 | Extended |
| 46 | Hand Clap Tail | `cp_tail` | 0 to 1 | 0.5 | Extended |
| 47 | Hi-Hat Tune | `hh_tune` | 0 to 1 | 0.5 | Extended |
| 48 | Hi-Hat Tone | `hh_tone` | 0 to 1 | 0.5 | Extended |
| 49 | Crash Decay | `cr_decay` | 0 to 1 | 1 | Extended |
| 50 | Ride Decay | `rd_decay` | 0 to 1 | 1 | Extended |
| 51 | Mode | `mode` | 0 = Authentic, 1 = Extended | 1 = Extended | Mode |
| 52 | Run | `run` | 0 = Off, 1 = On | 0 = Off | Sequencer |
| 53 | Pattern | `pattern` | 0 to 47 (A-01 to D-12) | 0 | Sequencer |
| 54 | Play Mode | `play_mode` | 0 = Live, 1 = Host Note, 2 = Chain | 0 = Live | Sequencer |
| 55 | Internal Sequencer | `int_seq` | 0 = Off, 1 = On | 1 = On | Sequencer |
| 56 | Host Sync | `host_sync` | 0 = Off, 1 = On | 1 = On | Sequencer |
| 57 | Tempo | `tempo` | 37 to 290 BPM | 120 | Sequencer |
| 58 | Duck Amount | `duck_amount` | 0 to 1 | 0 | Effect |
| 59 | Duck Release | `duck_release` | 0 to 1 | 0.5 | Effect |
| 60 | Delay Hi-Hat | `delay_hh` | 0 to 1 | 0 | Effect |
| 61 | Delay Hand Clap | `delay_cp` | 0 to 1 | 0 | Effect |
| 62 | Delay Ride | `delay_rd` | 0 to 1 | 0 | Effect |
| 63 | Delay Time | `delay_time` | 0 = 1/16, 1 = 1/8T, 2 = 1/8, 3 = 1/8D, 4 = 1/4 | 3 = 1/8D | Effect |
| 64 | Delay Feedback | `delay_feedback` | 0 to 1 | 0.35 | Effect |
| 65 | Delay Tone | `delay_tone` | 0 to 1 | 0.5 | Effect |
| 66 | Compressor | `comp_amount` | 0 to 1 | 0 | Effect |
| 67 | Drive | `drive` | 0 to 1 | 0 | Effect |
| 68 | Outputs | `outputs` | 0 = Mix, 1 = Separate | 0 = Mix | Output |

## MIDI

| Note | Voice | Note | Voice |
| --- | --- | --- | --- |
| 35, 36 | Bass drum | 39 | Hand clap |
| 38, 40 | Snare drum | 42, 44 | Closed hi-hat |
| 41, 43 | Low tom | 46 | Open hi-hat |
| 45, 47 | Mid tom | 49 | Crash |
| 48, 50 | Hi tom | 51 | Ride |
| 37 | Rim shot | | |

The velocity sets the level. Velocity 127 is the level of an accented step
with TOTAL at its maximum. Notes on channel 16 play no voice in the Host Note
mode.

### MIDI files

A MIDI file holds one cycle of the pattern with its shuffle, flams and
accents, on channel 10 and with the notes of the table above. Its velocities
give the levels of the sequencer back, so the file plays the pattern as the
sequencer does when the host sends it to the plugin with INT SEQ off. The
distance of the two hits of a flam is a time, so it is right at the tempo of
the moment of the export.

## How it works

### Levels

The hardware sets the level of a hit with a 6-bit converter. The sequencer
sends the same codes: 10 for a normal step, 21 for an accented step, and up
to 26 more for a step on the ACCENT lane. Each voice turns the code into the
charge of its envelope capacitors, as its circuit does, so an accent changes
the tone and the length of a sound and not only its level.

### The analogue voices

| Voice | Model |
| --- | --- |
| Bass drum | A triangle oscillator with a pitch sweep from about 270 Hz to 49 Hz, a diode shaper, a body envelope that holds and then falls, and a click with noise. |
| Snare drum | Two coupled triangle oscillators that lock at a ratio of 3:2, and two noise branches with their own filters and envelopes. |
| Toms | Three triangle oscillators at ratios of about 1 : 1.5 : 2.7 with a pitch sweep, three envelopes, and a noise burst. |
| Rim shot | Three resonators at about 220, 480 and 1020 Hz that an impulse excites, with a clamp at the supply voltage. |
| Hand clap | Noise through a band-pass filter, a sawtooth envelope that makes four bursts about 10.7 ms apart, and a longer reverb envelope. |

Each amplifier is one saturated transistor, as on the hardware. The voices
with oscillators run at two or four times the sample rate.

### The hi-hats and the cymbals

These voices play the sample data of the hardware: 6-bit values, 24,576 for
the open hi-hat, 8,192 for the closed hi-hat and 32,768 for each cymbal. The
data is part of the plugin (`dsp/rom_data.generated.h`); the plugin loads no
file. A model of the converter, of the envelope amplifier and of the four-pole
output filter follows. The steps of the converter are placed at their exact
times between the samples of the host, so the images of the low clock rate
(about 31.6 kHz for the hi-hat, 28 kHz to 56 kHz for the cymbals) are there
as on the hardware and do not alias.

### The mixer

The mixer pans the voices as the resistors of the hardware do: low tom and
ride to the left, hi tom and hi-hat to the right, the crash a little to the
right. It delays each voice so that all of them are 16 samples late, and it
removes frequencies below 5 Hz.

The signal goes through these stages: the voices, their level controls, the
ducking, the send to the delay, the pan resistors, the 5 Hz filter, the
compressor, the drive, the volume. A voice output takes the voice after the
ducking, through its own 5 Hz filter and the volume, without the pan.

### Where the model is not the hardware

- The hardware fires the bass drum, the snare drum and two toms about 2 ms
  apart from the other voices. The plugin fires all voices of a step at once.
- Each voice has its own noise generator. The hardware has one.
- The length of the trigger pulse is 2.0 ms. The hardware alternates between
  1.92 ms and 2.11 ms.
- The tail of the rim shot is shorter than that of a measured unit (-40 dB
  after 43 ms, not 85 ms), and its highest resonance is too loud.
- Some part values are fitted to measurements of real units and are not the
  printed values. The top of each file in `dsp/` lists them.
- On the hardware, a plug in a voice output takes the voice out of the mix.
  The plugin has the OUTPUTS switch for all voices together.
- The voice outputs follow the VOLUME knob. On the hardware they do not.
- The ducking, the delay, the compressor and the drive are not on the
  hardware. The Authentic mode switches them off.

The research that the models come from is in `docs/research/`.

### Source files

| File | Content |
| --- | --- |
| `dsp/common.h` | The noise generator, the decimator, and the contract of a voice. |
| `dsp/bass_drum.h`, `dsp/snare_drum.h`, `dsp/tom.h`, `dsp/rim_shot.h`, `dsp/hand_clap.h` | The analogue voices. |
| `dsp/rom_playback.h`, `dsp/hi_hat.h`, `dsp/cymbal.h` | The sample players. |
| `plugin/NineOhNineSequencer.hpp` | The step sequencer. |
| `plugin/MidiFile.hpp` | A pattern as a MIDI file. |
| `dsp/effects.h` | The ducking, the delay, the compressor and the drive. |
| `plugin/NineOhNineDSP.hpp` | The voices, the mixer and the outputs. |

## Build

You need CMake 3.15 or later, Ninja, a C++17 compiler, Python 3, and
[`just`](https://github.com/casey/just). The first configure downloads a
pinned revision of the
[DISTRHO Plugin Framework](https://github.com/DISTRHO/DPF) (DPF).

```
just build      # the bundles go to output/
just install    # copy them to the plugin folders of the current user
```

The recipes run on macOS, Linux and Windows. On Windows they run in
PowerShell and build with MinGW-w64 (`gcc`, `g++` and `ninja` on the `PATH`,
for example from MSYS2), because DPF does not build with Visual Studio. On
Linux, the editor needs the X11 and OpenGL development packages:
`libx11-dev libxext-dev libxrandr-dev libxcursor-dev libgl1-mesa-dev
libdbus-1-dev` on Debian and Ubuntu.

| Command | Purpose |
| --- | --- |
| `just build` | Configure and build everything. Copies the plugin bundles to `output/`. |
| `just test` | Build and run all tests. |
| `just warnings` | A strict warning pass (`-Wall -Wextra -Wpedantic -Werror`) over the headers. |
| `just ui` | Open the standalone editor. |
| `just screenshots` | macOS and Linux: write the pictures in `docs/screenshots/` again. |
| `just install` | Copy the bundles from `output/` to the plugin folders of the current user (table below). |
| `just validate` | macOS and Linux: validate the LV2 bundle. On macOS, also install the plugin and run `auval`. |
| `just validate-hosts` | macOS and Linux: run `pluginval` at strictness 10 on the VST3 and the Audio Unit, and `clap-validator` on the CLAP bundle. |
| `just sign "<identity>"`, `just notarize <profile>` | macOS: sign the bundles with a Developer ID identity, and send them to the Apple notary service. |
| `just clean` | Delete `build/` and `output/`. |

`just --list` shows only the recipes for the system it runs on.

`just install` needs no administrator rights. It copies to these folders:

| System | VST3 | CLAP | LV2 | Audio Unit |
| --- | --- | --- | --- | --- |
| macOS | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/CLAP` | `~/Library/Audio/Plug-Ins/LV2` | `~/Library/Audio/Plug-Ins/Components` |
| Linux | `~/.vst3` | `~/.clap` | `~/.lv2` | |
| Windows | `%LOCALAPPDATA%\Programs\Common\VST3` | `%LOCALAPPDATA%\Programs\Common\CLAP` | `%APPDATA%\LV2` | |

The environment variables `NINEOHNINE_BUILD_DIR`, `NINEOHNINE_OUTPUT_DIR`, and
`NINEOHNINE_BUILD_TYPE` change the defaults. `NINEOHNINE_CMAKE_FLAGS` adds
CMake arguments to the configure step, for example
`-DNINEOHNINE_BUILD_STANDALONE=OFF` on a machine without an audio backend.

Two files are generated and are part of the repository:

| File | Made by |
| --- | --- |
| `plugin/FactoryPatterns.generated.hpp` | `tools/generate_patterns.py` from `tools/factory_patterns.txt` |
| `dsp/rom_data.generated.h` | `tools/generate_rom_data.py` from the three sample images |

## Releases

A tag `vX.Y.Z` that names the version in `CMakeLists.txt` makes a GitHub
release with one archive for each system. A tag with a suffix, for example
`v0.2.0-rc.1`, makes a pre-release.

[CHANGELOG.md](CHANGELOG.md) lists the changes of each version.

## Layout

| Path | Content |
| --- | --- |
| `dsp/` | The voices. Header-only, without the plugin framework. |
| `plugin/` | The plugin (`NineOhNinePlugin.cpp`), the mixer (`NineOhNineDSP.hpp`), the sequencer (`NineOhNineSequencer.hpp`), parameters and kits (`Parameters.hpp`), patterns (`Pattern.hpp`, `PatternStore.hpp`), what the editor reads from the processor (`NineOhNineShared.hpp`), the editor (`NineOhNineUI.cpp`) and its geometry (`NineOhNineUIModel.hpp`). |
| `plugin/ui/` | Editor components: drawing, screenshot capture, drag, scroll, and the macOS file drag and save dialog (`FileDrag.mm`). |
| `tests/` | One test program for each area. None of them needs DPF. |
| `tools/` | The generators, the DPF patches (`patch_dpf.py`), `install.cmake`, `warnings.cmake`, `screenshots.sh`, and the LV2 vocabulary for validation. |
| `docs/research/` | The circuit, firmware and pattern research. |
| `assets/ui/runtime/` | The fonts that the plugin contains. |

Parameter IDs and ranges are a contract with host sessions. Do not rename,
reorder, or remove an entry of `ParameterId` in `plugin/Parameters.hpp`. Add
new parameters at the end. The same holds for the kits in `kPrograms`, for
the state keys in `plugin/PatternStore.hpp` and for the text form of a
pattern in `plugin/Pattern.hpp`.

## Licence

[MIT](LICENSE).

The plugin contains the Inter font and the Michroma font, which have the SIL
Open Font License (see `assets/ui/ui-font-OFL.txt` and
`assets/ui/wordmark-font-OFL.txt`). It is built with DPF, which has the ISC
licence.
