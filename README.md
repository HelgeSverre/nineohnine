# NineOhNine

[![Build](https://github.com/HelgeSverre/nineohnine/actions/workflows/build.yml/badge.svg)](https://github.com/HelgeSverre/nineohnine/actions/workflows/build.yml)
![VST3](https://img.shields.io/badge/VST3-supported-success)
![CLAP](https://img.shields.io/badge/CLAP-supported-success)
![LV2](https://img.shields.io/badge/LV2-supported-success)
![Audio Unit](https://img.shields.io/badge/Audio%20Unit-supported-success)
[![Licence MIT](https://img.shields.io/badge/licence-MIT-blue)](LICENSE)

**A TR-909 drum machine with eleven voices and a 48-pattern step sequencer.**

Program a beat in the grid or trigger each voice from MIDI. **Authentic** keeps
the hardware controls. **Extended** adds pitch and envelope controls, ducking,
delay, compression and drive.

[Install](#install) · [Quick start](#quick-start) · [Controls](#controls) · [Build](#build) · [References](#references)

| Pattern | FX |
| :---: | :---: |
| [![Chicago House 1 playing with the Deep House kit](docs/screenshots/nineohnine-playing.png)](docs/screenshots/nineohnine-playing.png) | [![Effects and output routing in Extended mode](docs/screenshots/nineohnine-effects.png)](docs/screenshots/nineohnine-effects.png) |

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

Download the [latest release](https://github.com/HelgeSverre/nineohnine/releases/latest) for your system and extract the archive. You can also [build from source](#build).

Copy the entire bundle for your format into the matching folder. From a source checkout, `just install` builds and copies the bundles for your user account.

| System | VST3 | CLAP | LV2 | Audio Unit |
| --- | --- | --- | --- | --- |
| macOS | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/CLAP` | `~/Library/Audio/Plug-Ins/LV2` | `~/Library/Audio/Plug-Ins/Components` |
| Linux | `~/.vst3` | `~/.clap` | `~/.lv2` | — |
| Windows | `%LOCALAPPDATA%\Programs\Common\VST3` | `%LOCALAPPDATA%\Programs\Common\CLAP` | `%APPDATA%\LV2` | — |

Rescan plugins in your DAW and look for **NineOhNine** under instruments.

## Quick start

1. Load **NineOhNine** on an instrument track. Choose the **Deep House** kit and pattern **A-04 · Chicago House 1**.
2. Select **Live**, turn **INT SEQ** on and press **START**. With **HOST SYNC** on, you can also start playback in your DAW.
3. Raise **SHUFFLE** to delay every second step. Switch to **Extended** and open **FX** to try the delay.

To play the drum sounds from a MIDI track, turn **INT SEQ** off and use the [note map](#midi).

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

See the [parameter map](#parameters-and-automation), [MIDI messages](#midi) and [kits and patterns](#presets-and-state).

## How it works

```text
Pattern or MIDI → triggers and accents → voices → mixer and effects → stereo
                                             ↘ separate outputs where supported
```

Seven analogue voices model the hardware circuits. The hi-hats, crash and ride
play 6-bit samples through a model of the converter and filters. The sequencer
runs at 48 ticks per quarter note. See [DSP](#dsp) for the voice models,
mixer and differences from the hardware.

### Repository layout

<details>
<summary>Source files, directories and saved session compatibility</summary>

| File | Content |
| --- | --- |
| `dsp/common.h` | The noise generator, the decimator, and the contract of a voice. |
| `dsp/bass_drum.h`, `dsp/snare_drum.h`, `dsp/tom.h`, `dsp/rim_shot.h`, `dsp/hand_clap.h` | The analogue voices. |
| `dsp/rom_playback.h`, `dsp/hi_hat.h`, `dsp/cymbal.h` | The sample players. |
| `plugin/NineOhNineSequencer.hpp` | The step sequencer. |
| `plugin/MidiFile.hpp` | A pattern as a MIDI file. |
| `dsp/effects.h` | The ducking, the delay, the compressor and the drive. |
| `plugin/NineOhNineDSP.hpp` | The voices, the mixer and the outputs. |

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

</details>

## Build

You need CMake 3.15 or later, Ninja, a C++17 compiler, Python 3, and
[`just`](https://github.com/casey/just). The first configure downloads a
pinned revision of the
[DISTRHO Plugin Framework](https://github.com/DISTRHO/DPF) (DPF).

```sh
just build
just test
```

Find the bundles in `output/`. Run `just install` to copy them to the
[plugin folders](#install) or `just ui` to open the standalone editor.

The recipes run on macOS, Linux and Windows. On Windows they run in
PowerShell and build with MinGW-w64 (`gcc`, `g++` and `ninja` on the `PATH`,
for example from MSYS2), because DPF does not build with Visual Studio. On
Linux, the editor needs the X11 and OpenGL development packages:
`libx11-dev libxext-dev libxrandr-dev libxcursor-dev libgl1-mesa-dev
libdbus-1-dev` on Debian and Ubuntu.

<details>
<summary>Commands, validation and generated files</summary>

| Command | Purpose |
| --- | --- |
| `just build` | Configure and build everything. Copies the plugin bundles to `output/`. |
| `just test` | Build and run all tests. |
| `just warnings` | A strict warning pass (`-Wall -Wextra -Wpedantic -Werror`) over the headers. |
| `just ui` | Open the standalone editor. |
| `just screenshots` | macOS and Linux: write the pictures in `docs/screenshots/` again. |
| `just install` | Copy the bundles from `output/` to the plugin folders of the current user (see [Install](#install)). |
| `just validate` | macOS and Linux: validate the LV2 bundle. On macOS, also install the plugin and run `auval`. |
| `just validate-hosts` | macOS and Linux: run `pluginval` at strictness 10 on the VST3 and the Audio Unit, and `clap-validator` on the CLAP bundle. |
| `just sign "<identity>"`, `just notarize <profile>` | macOS: sign the bundles with a Developer ID identity, and send them to the Apple notary service. |
| `just clean` | Delete `build/` and `output/`. |

`just --list` shows only the recipes for the system it runs on.

The environment variables `NINEOHNINE_BUILD_DIR`, `NINEOHNINE_OUTPUT_DIR`, and
`NINEOHNINE_BUILD_TYPE` change the defaults. `NINEOHNINE_CMAKE_FLAGS` adds
CMake arguments to the configure step, for example
`-DNINEOHNINE_BUILD_STANDALONE=OFF` on a machine without an audio backend.

Two files are generated and are part of the repository:

| File | Made by |
| --- | --- |
| `plugin/FactoryPatterns.generated.hpp` | `tools/generate_patterns.py` from `tools/factory_patterns.txt` |
| `dsp/rom_data.generated.h` | `tools/generate_rom_data.py` from the three sample images |

</details>

### Releases

A tag `vX.Y.Z` that names the version in `CMakeLists.txt` makes a GitHub
release with one archive for each system. A tag with a suffix, for example
`v0.2.0-rc.1`, makes a pre-release.

[CHANGELOG.md](CHANGELOG.md) lists the changes of each version.

## References

[Parameters and automation](#parameters-and-automation) · [MIDI](#midi) · [Presets and state](#presets-and-state) · [DSP](#dsp) · [Sources](#sources)

### Parameters and automation

All 69 parameters support automation. IDs are zero-based indices and stay
stable across versions. The key is the LV2 symbol. Knobs use 0 to 1 in the
host and 0 to 100 in the editor.

<details>
<summary>All 69 parameters by group</summary>

| Group | Meaning |
| --- | --- |
| Hardware | A knob of the hardware panel. |
| Extended | Works only in the Extended mode. At the default the voice is the hardware. |
| Effect | Works only in the Extended mode. At the default the effect is off. |
| Mode, Sequencer, Output | Not part of a kit. |

| ID | Parameter | Key | Range or values | Default | Automation | Group |
| ---: | --- | --- | --- | --- | --- | --- |
| 0 | Total Accent | `total_accent` | 0 to 1 | 0.5 | Yes | Hardware |
| 1 | BD Tune | `bd_tune` | 0 to 1 | 0.5 | Yes | Hardware |
| 2 | BD Level | `bd_level` | 0 to 1 | 0.75 | Yes | Hardware |
| 3 | BD Attack | `bd_attack` | 0 to 1 | 0.5 | Yes | Hardware |
| 4 | BD Decay | `bd_decay` | 0 to 1 | 0.5 | Yes | Hardware |
| 5 | SD Tune | `sd_tune` | 0 to 1 | 0.5 | Yes | Hardware |
| 6 | SD Level | `sd_level` | 0 to 1 | 0.75 | Yes | Hardware |
| 7 | SD Tone | `sd_tone` | 0 to 1 | 0.5 | Yes | Hardware |
| 8 | SD Snappy | `sd_snappy` | 0 to 1 | 0.5 | Yes | Hardware |
| 9 | LT Tune | `lt_tune` | 0 to 1 | 0.5 | Yes | Hardware |
| 10 | LT Level | `lt_level` | 0 to 1 | 0.75 | Yes | Hardware |
| 11 | LT Decay | `lt_decay` | 0 to 1 | 0.5 | Yes | Hardware |
| 12 | MT Tune | `mt_tune` | 0 to 1 | 0.5 | Yes | Hardware |
| 13 | MT Level | `mt_level` | 0 to 1 | 0.75 | Yes | Hardware |
| 14 | MT Decay | `mt_decay` | 0 to 1 | 0.5 | Yes | Hardware |
| 15 | HT Tune | `ht_tune` | 0 to 1 | 0.5 | Yes | Hardware |
| 16 | HT Level | `ht_level` | 0 to 1 | 0.75 | Yes | Hardware |
| 17 | HT Decay | `ht_decay` | 0 to 1 | 0.5 | Yes | Hardware |
| 18 | Rim Shot Level | `rs_level` | 0 to 1 | 0.75 | Yes | Hardware |
| 19 | Hand Clap Level | `cp_level` | 0 to 1 | 0.75 | Yes | Hardware |
| 20 | Hi-Hat Level | `hh_level` | 0 to 1 | 0.75 | Yes | Hardware |
| 21 | CH Decay | `ch_decay` | 0 to 1 | 0.35 | Yes | Hardware |
| 22 | OH Decay | `oh_decay` | 0 to 1 | 0.6 | Yes | Hardware |
| 23 | Crash Level | `cr_level` | 0 to 1 | 0.75 | Yes | Hardware |
| 24 | Ride Level | `rd_level` | 0 to 1 | 0.75 | Yes | Hardware |
| 25 | Crash Tune | `cr_tune` | 0 to 1 | 0.5 | Yes | Hardware |
| 26 | Ride Tune | `rd_tune` | 0 to 1 | 0.5 | Yes | Hardware |
| 27 | Volume | `volume` | 0 to 1 | 0.7 | Yes | Hardware |
| 28 | BD Pitch | `bd_pitch` | 0 to 1 | 0.5 | Yes | Extended |
| 29 | BD Depth | `bd_depth` | 0 to 1 | 0.5 | Yes | Extended |
| 30 | BD Drive | `bd_drive` | 0 to 1 | 0 | Yes | Extended |
| 31 | SD Decay | `sd_decay` | 0 to 1 | 0.5 | Yes | Extended |
| 32 | SD Depth | `sd_depth` | 0 to 1 | 0.5 | Yes | Extended |
| 33 | SD Snappy Decay | `sd_snap_decay` | 0 to 1 | 0.5 | Yes | Extended |
| 34 | LT Depth | `lt_depth` | 0 to 1 | 0.5 | Yes | Extended |
| 35 | LT Bend | `lt_bend` | 0 to 1 | 0.5 | Yes | Extended |
| 36 | LT Tone | `lt_tone` | 0 to 1 | 0.5 | Yes | Extended |
| 37 | MT Depth | `mt_depth` | 0 to 1 | 0.5 | Yes | Extended |
| 38 | MT Bend | `mt_bend` | 0 to 1 | 0.5 | Yes | Extended |
| 39 | MT Tone | `mt_tone` | 0 to 1 | 0.5 | Yes | Extended |
| 40 | HT Depth | `ht_depth` | 0 to 1 | 0.5 | Yes | Extended |
| 41 | HT Bend | `ht_bend` | 0 to 1 | 0.5 | Yes | Extended |
| 42 | HT Tone | `ht_tone` | 0 to 1 | 0.5 | Yes | Extended |
| 43 | Rim Shot Tune | `rs_tune` | 0 to 1 | 0.5 | Yes | Extended |
| 44 | Rim Shot Decay | `rs_decay` | 0 to 1 | 0.5 | Yes | Extended |
| 45 | Hand Clap Tune | `cp_tune` | 0 to 1 | 0.5 | Yes | Extended |
| 46 | Hand Clap Tail | `cp_tail` | 0 to 1 | 0.5 | Yes | Extended |
| 47 | Hi-Hat Tune | `hh_tune` | 0 to 1 | 0.5 | Yes | Extended |
| 48 | Hi-Hat Tone | `hh_tone` | 0 to 1 | 0.5 | Yes | Extended |
| 49 | Crash Decay | `cr_decay` | 0 to 1 | 1 | Yes | Extended |
| 50 | Ride Decay | `rd_decay` | 0 to 1 | 1 | Yes | Extended |
| 51 | Mode | `mode` | 0 = Authentic, 1 = Extended | 1 = Extended | Yes | Mode |
| 52 | Run | `run` | 0 = Off, 1 = On | 0 = Off | Yes | Sequencer |
| 53 | Pattern | `pattern` | 0 to 47 (A-01 to D-12) | 0 | Yes | Sequencer |
| 54 | Play Mode | `play_mode` | 0 = Live, 1 = Host Note, 2 = Chain | 0 = Live | Yes | Sequencer |
| 55 | Internal Sequencer | `int_seq` | 0 = Off, 1 = On | 1 = On | Yes | Sequencer |
| 56 | Host Sync | `host_sync` | 0 = Off, 1 = On | 1 = On | Yes | Sequencer |
| 57 | Tempo | `tempo` | 37 to 290 BPM | 120 | Yes | Sequencer |
| 58 | Duck Amount | `duck_amount` | 0 to 1 | 0 | Yes | Effect |
| 59 | Duck Release | `duck_release` | 0 to 1 | 0.5 | Yes | Effect |
| 60 | Delay Hi-Hat | `delay_hh` | 0 to 1 | 0 | Yes | Effect |
| 61 | Delay Hand Clap | `delay_cp` | 0 to 1 | 0 | Yes | Effect |
| 62 | Delay Ride | `delay_rd` | 0 to 1 | 0 | Yes | Effect |
| 63 | Delay Time | `delay_time` | 0 = 1/16, 1 = 1/8T, 2 = 1/8, 3 = 1/8D, 4 = 1/4 | 3 = 1/8D | Yes | Effect |
| 64 | Delay Feedback | `delay_feedback` | 0 to 1 | 0.35 | Yes | Effect |
| 65 | Delay Tone | `delay_tone` | 0 to 1 | 0.5 | Yes | Effect |
| 66 | Compressor | `comp_amount` | 0 to 1 | 0 | Yes | Effect |
| 67 | Drive | `drive` | 0 to 1 | 0 | Yes | Effect |
| 68 | Outputs | `outputs` | 0 = Mix, 1 = Separate | 0 = Mix | Yes | Output |

</details>

### MIDI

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

#### MIDI files

A MIDI file holds one cycle of the pattern with its shuffle, flams and
accents, on channel 10 and with the notes of the table above. Its velocities
give the levels of the sequencer back, so the file plays the pattern as the
sequencer does when the host sends it to the plugin with INT SEQ off. The
distance of the two hits of a flam is a time, so it is right at the tempo of
the moment of the export.

### Presets and state

The six kits are **Init Kit**, **Deep House**, **Hard Techno**, **Tight**,
**Long Boom** and **Trance**. A kit sets the voice and effects controls.
The mode, pattern, sequencer and output routing stay as they are.

The session keeps pattern edits. The pattern menu marks changes with an
asterisk. **RESTORE FACTORY PATTERN** restores the current slot. In **Host Note**
mode, use the MIDI note in the table on channel 16 to select the slot.

<details>
<summary>All 48 factory patterns and their selection notes</summary>

| Slot | MIDI note | Pattern | Genre | Factory BPM |
| --- | ---: | --- | --- | ---: |
| A-01 | 0 | Detroit Techno 1 | Detroit techno | 125 |
| A-02 | 1 | Detroit Techno 2 | Detroit techno | 128 |
| A-03 | 2 | Detroit Techno Fill | Detroit techno | 126 |
| A-04 | 3 | Chicago House 1 | Chicago house | 122 |
| A-05 | 4 | Chicago House 2 | Chicago house | 123 |
| A-06 | 5 | Chicago House Fill | Chicago house | 122 |
| A-07 | 6 | Deep House 1 | Deep house | 121 |
| A-08 | 7 | Deep House 2 | Deep house | 122 |
| A-09 | 8 | Deep House Fill | Deep house | 121 |
| A-10 | 9 | UK Garage 2-Step 1 | UK garage | 132 |
| A-11 | 10 | UK Garage 2-Step 2 | UK garage | 132 |
| A-12 | 11 | UK Garage Fill | UK garage | 132 |
| B-01 | 12 | Berlin Techno 1 | Berlin techno | 125 |
| B-02 | 13 | Berlin Techno 2 | Berlin techno | 141 |
| B-03 | 14 | Berlin Techno Fill | Berlin techno | 125 |
| B-04 | 15 | Dub Techno 1 | Dub techno | 121 |
| B-05 | 16 | Dub Techno 2 | Dub techno | 121 |
| B-06 | 17 | Dub Techno Break | Dub techno | 121 |
| B-07 | 18 | Hardgroove 1 | Hardgroove | 135 |
| B-08 | 19 | Hardgroove 3 | Hardgroove | 135 |
| B-09 | 20 | Hardgroove Fill | Hardgroove | 135 |
| B-10 | 21 | Industrial Techno 1 | Hard techno | 128 |
| B-11 | 22 | Hard Techno 148 | Hard techno | 148 |
| B-12 | 23 | Hard Techno Fill | Hard techno | 148 |
| C-01 | 24 | Uplifting Trance | Trance | 138 |
| C-02 | 25 | Trance Peak (Ride) | Trance | 138 |
| C-03 | 26 | Trance Build Bar | Trance | 138 |
| C-04 | 27 | Gabber 1 | Gabber | 180 |
| C-05 | 28 | Gabber 2 | Gabber | 185 |
| C-06 | 29 | Gabber Fill | Gabber | 183 |
| C-07 | 30 | Electro 1 | Electro | 124 |
| C-08 | 31 | Electro 4 Miami Bass | Electro | 126 |
| C-09 | 32 | Electro Fill | Electro | 125 |
| C-10 | 33 | Disco/Italo 1 | Italo disco | 120 |
| C-11 | 34 | Hi-NRG 1 | Italo disco | 130 |
| C-12 | 35 | Disco Break Tom Run | Italo disco | 123 |
| D-01 | 36 | Breakbeat 1 | Breakbeat | 130 |
| D-02 | 37 | Breakbeat 2 | Breakbeat | 130 |
| D-03 | 38 | Jungle 1 | Jungle | 165 |
| D-04 | 39 | Jungle 2 | Jungle | 165 |
| D-05 | 40 | Jungle Fill | Jungle | 165 |
| D-06 | 41 | Drum & Bass 1 | Drum and bass | 173 |
| D-07 | 42 | Drum & Bass 2 | Drum and bass | 173 |
| D-08 | 43 | Drum & Bass Drop Fill | Drum and bass | 173 |
| D-09 | 44 | Boom Bap 1 | Hip-hop | 90 |
| D-10 | 45 | Boom Bap 2 | Hip-hop | 83 |
| D-11 | 46 | Owner's Manual Example | Manual example | 120 |
| D-12 | 47 | Triplet Snare Roll | Fills | 140 |

</details>

### DSP

#### Levels

The hardware sets the level of a hit with a 6-bit converter. The sequencer
sends the same codes: 10 for a normal step, 21 for an accented step, and up
to 26 more for a step on the ACCENT lane. Each voice turns the code into the
charge of its envelope capacitors, as its circuit does, so an accent changes
the tone and the length of a sound and not only its level.

<details>
<summary>Voice models and mixer</summary>

#### The analogue voices

| Voice | Model |
| --- | --- |
| Bass drum | A triangle oscillator with a pitch sweep from about 270 Hz to 49 Hz, a diode shaper, a body envelope that holds and then falls, and a click with noise. |
| Snare drum | Two coupled triangle oscillators that lock at a ratio of 3:2, and two noise branches with their own filters and envelopes. |
| Toms | Three triangle oscillators at ratios of about 1 : 1.5 : 2.7 with a pitch sweep, three envelopes, and a noise burst. |
| Rim shot | Three resonators at about 220, 480 and 1020 Hz that an impulse excites, with a clamp at the supply voltage. |
| Hand clap | Noise through a band-pass filter, a sawtooth envelope that makes four bursts about 10.7 ms apart, and a longer reverb envelope. |

Each amplifier is one saturated transistor, as on the hardware. The voices
with oscillators run at two or four times the sample rate.

#### The hi-hats and the cymbals

These voices play the sample data of the hardware: 6-bit values, 24,576 for
the open hi-hat, 8,192 for the closed hi-hat and 32,768 for each cymbal. The
data is part of the plugin (`dsp/rom_data.generated.h`); the plugin loads no
file. A model of the converter, of the envelope amplifier and of the four-pole
output filter follows. The steps of the converter are placed at their exact
times between the samples of the host, so the images of the low clock rate
(about 31.6 kHz for the hi-hat, 28 kHz to 56 kHz for the cymbals) are there
as on the hardware and do not alias.

#### The mixer

The mixer pans the voices as the resistors of the hardware do: low tom and
ride to the left, hi tom and hi-hat to the right, the crash a little to the
right. It delays each voice so that all of them are 16 samples late, and it
removes frequencies below 5 Hz.

The signal goes through these stages: the voices, their level controls, the
ducking, the send to the delay, the pan resistors, the 5 Hz filter, the
compressor, the drive, the volume. A voice output takes the voice after the
ducking, through its own 5 Hz filter and the volume, without the pan.

</details>

#### Where the model is not the hardware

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

### Sources

| Source | What it documents |
| --- | --- |
| [Bass and snare](docs/research/01-bass-snare.md), [toms, rim and clap](docs/research/02-toms-rim-clap.md), [hats and cymbals](docs/research/03-hats-cymbals.md) | Circuit models, sample playback and measured behaviour. |
| [Sequencer and panel](docs/research/04-sequencer-midi-panel.md) and [firmware timing](docs/research/07-firmware-timing.md) | Clock resolution, shuffle, accents, flam and MIDI. |
| [Emulation survey](docs/research/05-existing-emulations.md) and [algorithm survey](docs/research/06-open-source-algorithms.md) | Other implementations and modelling choices. |
| [Pattern research](docs/research/08-patterns.md) and [factory bank](tools/factory_patterns.txt) | Pattern origins, rhythms and slot order. |
| [Parameters and kits](plugin/Parameters.hpp) and [pattern storage](plugin/PatternStore.hpp) | Host IDs, kit values and session state. |

## Licence and credits

[MIT](LICENSE).

The plugin contains the Inter font and the Michroma font, which have the SIL
Open Font License (see [Inter licence](assets/ui/ui-font-OFL.txt) and
[Michroma licence](assets/ui/wordmark-font-OFL.txt)). It is built with DPF, which has the ISC
licence.
