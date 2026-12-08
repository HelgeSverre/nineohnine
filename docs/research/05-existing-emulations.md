# 05 - Existing TR-909 emulations: features, DSP approaches, UI, user wishes

Scope: commercial and open-source TR-909 emulations, as input for a new TR-909 drum-synth plugin (VST3/CLAP/AU, C++, DPF). Benchmark: D16 Group Drumazon 1 and 2. Original-hardware circuits and sequencer timing are covered by other research topics and only touched on here where an emulation's behaviour depends on them.

Research date: 2026-12-08. Primary documents were downloaded and read in full (Drumazon 1 and 2 manuals, Roland Cloud TR-909 manual, TR-8S reference, ADM manual, RD-9 manual, D16 changelog). Open-source repositories were cloned and the DSP source read.

Confidence markers used on every section:
- 🟢 primary source (manual, vendor document, source code read directly)
- 🟡 inferred from reviews, demos, forum posts, or from a second-hand summary
- 🔴 guess

"Not found" means I looked and could not locate it. Nothing below is filled in from memory.

---

## 0. Executive summary 🟢/🟡

1. **Drumazon 2 is the feature ceiling to match or beat.** 11 synthesized voices with extra per-voice controls, a per-voice channel strip (filter, 2-band EQ, compressor), two 5-slot FX buses, 3-band master compressor plus limiter, 3 audible trigger outs, 16 stereo outputs, 64-step sequencer with flam and sub-steps on every track, 48 patterns, randomizer, tap recording, MIDI drag-out, a tag-based preset browser. Source: [Drumazon 2 manual](https://d16.pl/pub/manuals/Drumazon%202-manual-gb.pdf).
2. **The one gap users name repeatedly in Drumazon 2 is per-track pattern length (polymeter)**, which Roland's plugin has. Second: MIDI file import. Both are in the KVR thread and the CDM review ([KVR](https://www.kvraudio.com/forum/viewtopic.php?p=8754088), [CDM](https://cdm.link/d16-drumazon-2-909-review/)).
3. **Hats and cymbals are where emulations differ and where users complain.** Roland uses its own ROM through ACB; Drumazon 2 fully synthesizes them (and v1 hats drew "lack of high frequency detail" complaints); ADM and RD-9 use samples; open-source projects either synthesize stand-ins or load user-supplied ROMs.
4. **There is a legally clean way to get ROM-style hats**: build 6-bit "ROM" images from CC0 recordings (Versilian Community Sample Library) and play them back through a clock-rate/6-bit-DAC/VCA chain, with a user-ROM import slot. [mw909](https://github.com/mattWoolly/mw909) does this (AGPL code, but the CC0 sources are free to reuse).
5. **Reusable open-source code is thin.** Only four projects are MIT and carry real 909 DSP worth borrowing: `coolsynth-engine` (BD circuit model), `model909` (fixed-point BD/SD/toms/rim/clap), Mutable Instruments Plaits (snare/BD with 909 "magic numbers"), `tr-909-noise-source` (LFSR). The deepest 909 emulation found (`mw909`) is AGPL-3.0: idea only.
6. **Two things users hate in competitors are cheap to avoid**: online authentication (Roland Cloud) and no standalone build (Drumazon).

---

## 1. Drumazon 1 and 2 in depth

### 1.1 Product facts 🟢
- Drumazon 1: first released 2007 per [gearnews](https://www.gearnews.com/d16-groups-drumazon-2-will-get-new-effects-busses-trigger-outs/) (KVR thread claims 2005 for the code base: [KVR](https://www.kvraudio.com/forum/viewtopic.php?t=623896)). Drumazon 2: released 9 Sept 2023 (909 Day), 2.0.7 current (30 June 2025). EUR 119, intro EUR 89, upgrade EUR 29 ([Synth Anatomy](https://synthanatomy.com/2023/09/d16-group-drumazon-2-major-update-for-the-popular-tr-909-emulation.html)). Formats: Win VST2/VST3/AAX; Mac VST2/VST3/AU/AAX; **no standalone, no Linux, no CLAP**. Manual requirements page: Windows 7+, macOS 10.13+.
- Drumazon 2 changelog (primary, [Changelist.txt](https://d16.pl/pub/changelogs/Drumazon%202%20-%20Changelist.txt)):
  - 2.0.1: default state now includes a basic automation map; fixes for sample rates above 44.1 kHz.
  - 2.0.2: Audio Outputs Setup can detach an instrument from master/bus; load/save of output setups; new instrument presets; note pitch and frequency shown in the BD Pitch tooltip.
  - 2.0.3: pattern copy/paste between instances.
  - 2.0.5: configurable pattern import and instrument order in the editor; multi-pattern import by drag-and-drop; scroll-wheel pattern scrolling; dirty-state asterisk before preset name.
  - 2.0.7: "Audio artifacts appearing in cymbal instruments" fixed (tells us the cymbals are a synthesis/resampling path, not static samples).

### 1.2 Per-instrument parameters 🟢
From the manual pages 7-8 and the screenshots on pages 5 and 7 (I rendered and viewed them).

| Voice | Knobs in the Synth view (Drumazon 2) | Manual meaning |
|---|---|---|
| Bass drum | Attack, Level, Tune, Decay, **Pitch**, **Tune Depth** | Tune = release time of the frequency envelope; Attack = amplitude of initial transient; Decay = amp decay; Pitch = base frequency; Tune Depth = range of the frequency envelope |
| Snare | **Tune Depth**, Level, Tune, **Decay**, Tone, Snappy | Tune = freq-env release; Tone = noise amplitude release; Snappy = noise amplitude; Decay = amp decay |
| Rim shot | Level, **Tune**, **Decay** | Tune = base frequency |
| Hand clap | Level, **Tune** (screenshot) / Decay (text), Reverb | Reverb = reverb time. Text and screenshot disagree; Drumazon 1's manual says Decay |
| Low/Mid/High tom | Tune Depth, Level, Tune, Decay, **Tone**, **Tune Decay** | Tune = base frequency; Tune Depth = freq-env range; Tone = noise amp release; Tune Decay = freq-env decay |
| Closed hat, Open hat | Level, **Tune**, Decay (each with its own Level) | Tune = base frequency |
| Crash, Ride | Level, Tune, **Decay** | |

Bold = beyond the original 909 panel. Drumazon 1 had the same set except SD Tune Depth/Decay were absent in the text list (D1 manual p.12-13: SD has Tune, Tone, Tune depth, Decay, Snappy; so also present). Level in D2 sits after the strip. Two **CHOKE** toggles appear in the screenshots (under the toms and under CH/OH) and are not documented in the text 🟡 (semantics unverified).

Other per-voice facts: Mute/Solo LEDs stop new triggers but let envelopes ring out (D1 and D2 manuals). Activity LED per voice. Tune controls are percentage-scaled, not note-scaled (users complain, [KVR](https://www.kvraudio.com/forum/viewtopic.php?p=8744462)); 2.0.2 added a note/Hz readout for BD Pitch only.

### 1.3 Channel strip, buses, master 🟢
- **Strip per instrument** (Strips view): Filter/EQ (Low Cut, Hi Cut with shared resonance, 2 parametric bands with width 4 to 0.5 oct and gain +/-24 dB), Compressor (look-ahead off/1/5 ms, pre/post EQ, attack/release 1-500 ms, threshold 0 to -48 dB, ratio 1:1-1:20), Audio Out (Route To Master/Bus1/Bus2, **Bus Slot 1-5**, Pan, **Stereo Spread** as L/R delay, Level), Bus Send (route, slot, pan, spread, Pre Lev, Amount), copy/paste of Filter/EQ and Comp sections, per-instrument presets.
- **FX buses**: 2 buses x 5 serial slots; 8 algorithms (Distortion with diode clipper + crossover, 4-band Parametric EQ, Delay with filtered feedback and tempo sync, Reverb with early/late sections, Chorus, Bitcrusher with resampler/jitter/approximation filters, Dynamics (compressor with sidechain from any instrument, or "VCA" AHR envelope triggered by instruments), Filter with LFO or instrument-triggered envelope). Slots reorderable by drag, swappable between buses, "More" button expands all parameters. Bus 1 can split into Bus 2.
- **Master**: 3-band multiband compressor (look-ahead, per-band solo) and limiter with soft clip; Output Volume knob always visible.
- **Trigger Outs**: up to 3 audible trigger sounds (D1 had 1), each with Source instrument, Route To, Bus Slot, Pan, Level. Off by default.
- **Audio outputs**: 16 stereo outputs (D1: 12 stereo or mono, AU stereo only). Options > Audio Outputs > Edit Setup; unticking the checkbox on an output sends the signal there *without* the bus/master processing.
- **Quality**: Real-time and Offline settings (levels undocumented).

### 1.4 Sequencer 🟢
- Two play modes: **Internal** (Int Seq on) and **External** (sound module; MIDI notes trigger voices, GM/909 map, continuous velocity 127 levels). The drum map is editable via an on-screen keyboard or MIDI learn, 4-octave range, load/save map files.
- **48 patterns** (banks A-D x 12), up to **64 steps**, Scale 1/64 to 1/4 each as Full/Dotted/Triplet, Shuffle (percentage), all **per pattern** (no per-track length). D1: 96 patterns (8 banks x 12), 16 steps, 4 scales.
- Pattern trigger: **Live** (queued to the end of the current pattern, blue LED = queued) and **Host Note** (48 MIDI notes, note-on plays, note-off stops). **Host Link Active** option: sync to host position once vs continuously (follows DAW loops). **Follow** (edit what plays). MIDI Out of the sequence on by default (can be disabled for loopback issues).
- Grid: Global Accent row + 11 tracks with M/S; Normal and Accent step types on **every** track (Ctrl-draw for the other type); Flam and Sub Step x2/x3/x4 on **every** track, right-click cycles articulation. Per-pattern velocity values (Normal, Accent, Gl.Acc. boost, additive). Flam: delay (100% = half a step) and grace-note volume. Sub step: start/end volume ramp.
- Edit tools: select tracks (Ctrl multi), copy/paste/clear track, shift track left/right, shift whole pattern, copy/paste/clear pattern.
- **Randomizer**: per-track density Amount knobs, modifiers (accent/normal/articulations), Next/Prev through seeds. **Tap** mode: pads (upper half accent, lower half normal), or MIDI keyboard (velocity > 64 = accent).
- **Export**: drag a pattern as a MIDI clip (velocities from Normal/Accent/Gl.Acc.) or in the native file format (works between instances). Drag-and-drop multi-pattern import. D1 pattern files are XML (`.drptr`, `.drptrb`; D1 manual p.? "Files saved by Drumazon are in standard XML format"). D1 patterns import into D2 (via D16 helpdesk, cited in [mw909 research](https://github.com/mattWoolly/mw909/blob/main/research/04-product-landscape.md), 🟡).
- No pattern chaining, no song mode in D2 (D1 had range cycling in Native mode: Ctrl-click two patterns).

### 1.5 Presets, MIDI learn, automation 🟢
- **Hierarchy**: Scene (all sound parameters + 48 patterns + Int Seq state) contains Drum Kit (11 voices, strips, buses, master) contains Instrument preset (synth + strip) and Master preset; Pattern presets alongside. Browser: Factory/User sources, cascading Groups of Tags with Any/All operator, info pane, rename/delete/export, user tags and groups. "Over 1000 presets and patterns" ([D16 page](https://d16.pl/drumazon)). D1 had a fixed bank of 128 presets with groups.
- **MIDI learn**: right-click any parameter > Learn (CC), CC map load/save. **Host automation is opt-in per parameter** ("thousands of sound parameters"), saveable as a template, plus a MIDI/Automation Summary window. Right-click shows the value but cannot type one; Ctrl/Cmd-drag for fine; double-click resets.
- Default state: user can save the current state as the default for new instances.

### 1.6 UI layout and sizes 🟢 (layout) / 🟡 (dimensions)
- Single window, landscape, approx 1.5:1 (measured from the manual screenshot, 632 x 424 px at 110 dpi render). **Exact pixel dimensions: not found.** Manual: "several default skin sizes" plus a "System Scale" factor for HiDPI; revert-timer when changing scale ([CDM](https://cdm.link/d16-drumazon-2-909-review/)). D1's GUI was "too small" per [Synth Anatomy](https://synthanatomy.com/2023/09/d16-group-drumazon-2-major-update-for-the-popular-tr-909-emulation.html).
- Top: header strip with OPTIONS, SCENE preset, INT SEQ toggle, DRUM KIT preset, logo. Then the **11 voice columns in hardware order** (BD, SD, RS, CP, LT, MT, HT, CH, OH, CR, RD) as 3 knob rows each, a **VIEW selector** at the right (SYNTH / STRIPS / MASTER / TRIGGERS-MIDI) with a big OUTPUT VOLUME knob and meter. Under it the two FX buses (5 slot tabs each). The bottom half is the **always-visible sequencer**: a grid (Global Acc + 11 rows with M/S) on the left, properties column (Edit/Random/Tap tabs, Scale, Length, Shuffle, step type, articulation, velocity) at the centre-right, pattern keys 1-12 and A-D, Live/Host Note tabs, Start/Stop at the right.
- Palette: light warm-grey panel, dark red Level knobs, orange labels on dark section headers, red/brown steps. Looks like a skeuomorphic hardware panel.

### 1.7 What changed in Drumazon 2 🟢/🟡
- New resizable HiDPI UI with permanent sequencer; strips; 2 buses; master section; 3 trigger outs; rebuilt sequencer (64 steps, flam/substep on all tracks, randomizer, tap, MIDI export); tag-based preset browser; "each drum sound is fully synthesized" ([MusicTech](https://musictech.com/news/gear/d16-group-drumazon-2/) via search, page blocked on direct fetch; [Synth Anatomy](https://synthanatomy.com/2023/09/d16-group-drumazon-2-major-update-for-the-popular-tr-909-emulation.html)).
- D16 staff on KVR: noise generator replaced "to one based on emulating linear feedback shift register" and an "improved hats generator" ([KVR p.8744462](https://www.kvraudio.com/forum/viewtopic.php?p=8744462), staff quote as relayed by the page summary 🟡).
- Not a "huge update" per Synth Anatomy; VI-Control user prefers v1's more lo-fi sound 🟡.

### 1.8 Reception 🟡
- Praise: sequencer flam/accent control is "rare" (CDM); strips and "out of the box" sound; MusicRadar gives "brilliant" with no cons listed ([MusicRadar](https://www.musicradar.com/reviews/d16-drumazon-2-review)); KVR A/B vs Roland Cloud: Drumazon 2 better for "all other 909-ish duties", Roland Cloud better for "exactly like a song made with a real 909" ([KVR t=623896](https://www.kvraudio.com/forum/viewtopic.php?t=623896)).
- Criticism: bus/strip routing confusing, no send overview, MORE button should be click-to-toggle, slot enable lag (CDM); view switching hides synth/mixer/master simultaneously, no standalone ([Sound7](https://sound7.com/blogs/synth-talk/d16-drumazon-2-review)); "synthesis tweaking options seem pretty limited", "doesn't sound as good as processed samples" (KVR user Ou_Tis); stereo spread "phases like crazy in mono"; CPU 60% on an empty project for one user ([KVR start=195](https://www.kvraudio.com/forum/viewtopic.php?t=601082&start=195)).

---

## 2. Roland first-party: Cloud TR-909 (ACB), TR-09, TR-8S

### 2.1 Roland Cloud TR-909 Software Rhythm Composer 🟢
Source: [Owner's Manual](https://static.roland.com/assets/media/pdf/TR-909_Software_Rhythm_Composer_eng04_W.pdf) (read in full), [product page](https://www.roland.com/global/products/rc_tr-909/).
- **Engine**: ACB circuit modelling for analog voices; the digital voices (hats, crash, ride) use Roland's own sample data (ROM) per Roland/retail descriptions 🟡 ([Gear4music](https://www.gear4music.com/us/en/Recording-and-Computers/Roland-Cloud-TR-909-Virtual-Instrument/3U8Z), [MusicRadar](https://www.musicradar.com/news/rolands-tr-909-plugin-is-now-available-in-the-cloud)). 11 voices polyphony. VST3/AU/AAX.
- **Controls (manual, CC table p.8)**: BD Tune/Attack/Decay/Level; SD Tune/Snappy/Tone/Level; LT/MT/HT Tune/Decay/Level; RS Level; CP Level; CH Decay/Level; OH Decay/Level; Crash Tune/Level; Ride Tune/Level; Total Accent; Shuffle; Volume. **The plugin adds a [PANEL] button that flips the edit knobs to GAIN and PAN per instrument** (manual p.3; GAIN "adjusts the gain of each instrument"; secondary sources say it can overdrive the circuits and adds a BD-only Tune 🟡). Rim, clap and hat Tune/Decay are *not* in the CC list; a Gearspace user reported the CC/UI parameters for RS/CP/CH/OH tune/decay don't exist and that Roland said the manual was out of date 🟡 ([Gearspace search summary](https://equipboard.com/items/roland-cloud-tr-909)).
- **Sequencer**: 8 variations A-H x 16 steps per pattern, 128 patterns + 128 kits per bank, unlimited banks (files). **Per-instrument LAST STEP** (polymeter; instrument outlined in red). **Per-instrument SHUFFLE slider multiplied by the main SHUFFLE knob**. WEAK steps (Shift-click). FLAM with 9 spacing types (Type1 = 0 ms, Types 2-9 = 20-48 ms in 4 ms steps), per pattern. SUB STEP duplets/triplets/quadruplets, selectable per step, combinable with weak. Right-click switches flam/sub-step without lighting the button. TOTAL ACCENT row + knob. Variation copy/paste/clear/swap; instrument copy/paste/clear/**invert**/**all**.
- **I/O**: Main out + 11 sub outs; 909 note map plus notes 24-31 = variation A-H and 32/33 = start/stop; fixed CC map (7 volume, 9 shuffle, 20/21/23/24 BD, 25/26/28/29 SD, 46-54 toms, 57/60/62/63/81/82/83/85/86/88 etc., 71 total accent); MIDI learn via right-click ("Learn MIDI CC"/"Forget MIDI CC", one CC per control); **drag a variation to the DAW as MIDI or as audio**; send/get patterns to/from a TR-8S.
- **UI options**: Layout Original/Compact, Zoom, "Optimize for Lower CPU Usage", Position Lock to DAW.
- **Reception 🟡**: very accurate to hardware when dry; factory presets heavily processed ([KVR](https://www.kvraudio.com/forum/viewtopic.php?t=623896)). Biggest complaint is Roland Cloud online authentication and subscription ([Gearspace](https://gearspace.com/board/electronic-music-instruments-and-electronic-music-production/1305706-constant-roland-cloud-authentication-issues.html), 2018-2020 era, search summary).

### 2.2 TR-09 (Boutique) 🟡
Second-hand only (the TR-09 manual was not read here). ACB digital remake, 24-bit/96 kHz per [Polynominal](https://www.polynominal.com/Roland-TR-09-boutique/). Per [mw909's landscape research](https://github.com/mattWoolly/mw909/blob/main/research/04-product-landscape.md) (which cites the TR-09 manual and MIDI chart): GAIN/TUNE/DECAY editable on every voice (so rim/clap/hats become tunable), COMP for BD and SD, PAN and mute/solo added in v1.04, half-step "backbeat" entry giving 32 steps, finer shuffle/flam via the tempo dial, a programmable trigger-out track, 4 USB parallel outs. Treat as unverified until the TR-09 manual is read.

### 2.3 TR-8S 🟢
Source: [TR-8S Reference](https://static.roland.com/assets/media/pdf/TR-8S_Reference_eng01_W.pdf) (INST Edit section read).
- Every instrument has Tune (-128..+127), Decay (0-255), Level, Gain, Pan, Reverb send, Delay send, INST FX (HPF, LPF, LPF/HPF, H/L boost, Isolator, **Transient**, **Compressor**, Drive, Comp+Drive, **Crusher**), an LFO that can modulate Tune/Decay/etc., and a **[CTRL] knob** with a per-kit assignable parameter.
- ACB tone-specific parameters: BD **Attack**, SD **Snappy**, 909 toms **Color** ("amount of ambience (amount of noise)" for 909 toms; resonance for 808NoiseTom; pitch change for 707). Sample tones get Coarse tune, Rate (reverse), Spread, Bit Reduce, Attack, Hold mode/time/step, filter with envelope and velocity.
- Sequencer extras (reference TOC and text): variations A-H plus 2 fill-ins, variation Last Step **and per-track Last Step** (track wins), sub-steps 1/2, 1/3, 1/4, flam (spacing 0-8), probability, motion recording of Tune/Decay/CTRL/FX knobs per step, Scatter (type 1-10, depth), Auto Fill In every N measures, roll, per-step velocity ("accent level"), random pattern. 

---

## 3. AudioRealism ADM (909 mode) 🟢

Sources: [product page](https://www.audiorealism.se/adm.html), [manual PDF](https://www.audiorealism.se/uploads/4/5/5/4/45545237/adm_manual.pdf) (read), [MusicRadar review](https://www.musicradar.com/reviews/tech/audio-realism-adm-121891) (2008).
- 25 modelled drum generators + 4 PCM players = 34 sounds. Each slot selects 606/808/909/sample independently. 909 mode: BD, SD, toms, RS, CP are circuit-modelled ("bridged-T accent behaviour faithfully replicated"); **909 hats and crash/ride are PCM-based "as on the original hardware"** (manual p.16, "the 909 hihat is PCM based"). ADM ships *replacement* samples (not Roland's ROM) and lets users load their own WAV/AIFF.
- **Per-voice controls in 909 mode (manual)**: BD Level/Tone/Decay/Tuning; SD Level/Tone/Snappy/Tuning (Tone = noise duration); toms Level/Tuning/Decay; RS Level only; CP Level only (reviewer wants tuning/length); Crash Tuning only; cymbal/ride Level/Tuning/Decay; hats Level/Decay. CH/OH are mutually exclusive (closed cuts open); closed+open on one step: only the last programmed one sounds.
- **Sequencer**: 32 steps, global accent per step, three-state steps for 909 parts (off/half/on), flam amount per pattern, shuffle per pattern, 4 prescales (1/16, 1/32, 1/8T, 1/16T), 128 patterns, expand/shrink/swap/duplicate/shift/randomize (pattern or part)/undo, import ReBirth patterns, import 909 SysEx (via free tool), 80+ factory patterns.
- **Pattern Controlled Filter/FX (PCF)**: per-step automation of any parameter (filter cutoff/Q/attack/decay, snappy amount, "mangle" distortion, voice switch such as maracas to clap "giving the illusion of more polyphony", whether FX applies). The closest thing to per-step parameter locks in a 909 plugin.
- **I/O**: 11 individual unprocessed outputs + 2 master (VST), MIDI CC learn, two MIDI modes (Pattern/Note), "output quality" master setting.
- **UX 🟡**: reviewers say it "might not look quite like a Roland beatbox", sample loading is fiddly, "a bit fiddly and restrictive", "over the top" for one KVR user. Ranking in one 2026 roundup: Roland most authentic, Drumazon best mix-ready, ADM most flexible/least polished ([Internet Tattoo](https://www.internettattoo.com/blog/best-tr-909-vst-plugins-hardware)).

---

## 4. Behringer RD-9 (hardware, analog clone) 🟢

Sources: [RD-9 User Manual](https://gzhls.at/blob/ldb/5/c/d/a/f45872d020af698f563961b0c91d8a12ccca.pdf) (mirror of the official PDF; read), [gearnews](https://www.gearnews.com/behringer-rd-9-rhythm-designer-full-details-and-price/).
- Analog voices; **cymbals sample-based** (gearnews, 🟡). Up to 10 voices polyphony.
- **Extras vs the 909 and what they reveal about user demand**:
  - **Enhanced vs Authentic mode** (PREFS): Enhanced activates BD **Pitch** and **Pitch Depth** and **hi-hat Tune**; Authentic switches the extras off (also the Wave Designer, filter, probability, repeats per the manual summary). The plugin should copy this switch.
  - **Wave Designer** (attack/sustain transient shaper, per-voice assignable FX bus), **dual-mode analog 12 dB LPF/HPF** automatable per step, 64-step sequencer with **polymeter**, **step repeat** (1/2/4/8), **note repeat**, **probability**, **flam** on any voice (width 0-24), accent per voice (independent or global), swing 25%-75%, step sizes 1/8, 1/8T, 1/16, 1/16T, 1/32, **256 patterns / 16 songs**, pattern chaining and song mode, auto fill, auto scroll, parameter chaining (global / per song / per pattern for tempo, swing, flam, probability, mutes, FX assigns), editable MIDI map.
  - 10 individual outputs (hats shared), 3 trigger outs (RS, CP, assignable), +5 V 2 ms. A used individual jack removes the voice from the mix.
- Praise: Wave Designer is "my favorite feature" (Sweetwater user), close to original. Criticism: too clean, menu diving, some owners find it weaker in punch ([Gearspace RD-909 thread](https://gearspace.com/threads/behringer-rd-909-rhythm-designer.1230125/page-172), search summary 🟡).
- Observation 🟢: the BD "Tune" is described by D16 as the pitch envelope **release time**, by Behringer as the pitch envelope **depth**; the extra Pitch/Pitch Depth/Tune Depth controls exist in all three of Drumazon, RD-9 and Roland (BD-only Tune) because the 909's single BD Tune knob moves the sweep, not the base pitch.
- Observation 🟡: SD "Tone" is interpreted four different ways: Roland manual "tension of the head"; D16 "noise amplitude release time"; ADM "duration of the noise"; RD-9 "applies a filter, reducing high frequencies". Hand this to the hardware-circuit topic for ground truth before naming our knobs.

---

## 5. DIY hardware clones: e-licktronic Nava and DinSync RE-909

### 5.1 e-licktronic Nava 🟡/🟢
- A 1:1 analog replica of the 909 voice board (sellers: identical components) with a redesigned microcontroller sequencer; hats/crash/ride from 3 x 27C256 EPROMs holding the original sounds ([Reverb listing](https://reverb.com/item/37598113-e-licktronic-nava-v1-02-diy-kit-erica-synths-case-chassis-909-clone-analog-drum-synth-elicktronic), [gearnews 909 day](https://www.gearnews.com/909-day-synth/)). Kit launched 2016 at EUR 319, later discontinued; a "Nava Extra 9" board and assembled units were announced 🟡.
- Features per seller: 128 patterns of 1-16 steps, 16 tracks of 999 measures, MIDI + DIN sync + trigger out, multi-out per instrument, individual accents + total accent, 30-250 BPM, 7 shuffle levels, one external-instrument track per pattern.
- **Schematic/BOM 🟢 (derived)**: no standalone BOM page found. The Eagle schematic `Nava_v1.02.sch` is in a public fork ([sandormatyi/Nava-909-firmware](https://github.com/sandormatyi/Nava-909-firmware/tree/master/Eagle)). Parsing it gave 1,695 part entries including 36 x M5218 op-amps, 56 x 2SC2603 and 19 x 2SA1115 transistors, 95 x 1N4148, 3 x 27x256 EPROM, 2 x CD4006 plus 1 x CD4070 (plausibly the noise shift register and XOR; unverified), 3 x CD4040, 4 x CD4069, 7 x 74x595, 5 x 74x165, an ATmega644/1284-class MCU, TL072, LM2596. The Nava firmware repository (`e-licktronic/Nava-v1.0-code`) has no licence file I could find; the hardware licence is **not stated**, so treat the schematic as reference only.
- Firmware forks: [MSS firmware](https://github.com/Modularsoundsystems/mss-nava-firmware), [Nava-2021-Firmware](https://github.com/BenZonneveld/Nava-2021-Firmware).

### 5.2 DinSync RE-909 🟡
- A "replica" with identical circuitry, PCBs and rare parts (BA662 VCA clones), led by Christian Hartig; DIY kit EUR 368, assembled EUR 2,340 ([gearnews](https://www.gearnews.com/909-day-synth/), [gearnews RE-909](https://www.gearnews.com/re-909-din-sync-turns-their-attention-to-another-classic-drum-machine/)). Build guide, BOM and PCB-change documents are listed on the [RE-303 shop build page](https://shop.re-303.com/build-it-2/); **I could not retrieve the BOM or schematic PDFs themselves** (not found in accessible results). Self-build estimates of USD 1500-2000 on Gearspace.
- The "Revolution 909" v5 firmware/memory expansion is a third-party upgrade; its feature list could not be retrieved (site SSL error, Gearspace 403): **not found**.
- Why it matters for us: André Michelle recorded his web 909 from an RE-909 (credit in the README of [andremichelle/tr-909](https://github.com/andremichelle/tr-909)), and Drumazon 2 was favourably compared to it in CDM. Users treat the RE-909 as the hardware benchmark for fidelity.

---

## 6. Other commercial 909-capable products (brief) 🟡

| Product | Notes | Source |
|---|---|---|
| Super 909 (AudioKit Pro, Nov 2026, free, iOS/macOS AUv3) | 12 instruments, 4 kick modes (1984 909, RD-9, TR-8, TR-1000), advanced clap (noise/length/spread), per-track last step for polyrhythm, per-track swing, all 9 flam types, normal/ghost/accent steps, 2x-4x substeps, 8 chainable patterns, drag-and-drop MIDI import/export, stems export, 8 outs, 11-part mix. Described as "all-synthesis" in one passage and "hybrid" in another; code "to be open sourced later". | [Synth Anatomy](https://synthanatomy.com/2026/11/audiokit-pro-super-909-drums-for-ios-macos-a-free-tr-909-emulation-for-ios-and-macos.html) |
| DR.89 (Sender Spike, free VST2, Windows, May 2026) | Fully synthesized, single minimal panel | [Bedroom Producers Blog](https://bedroomproducersblog.com/2026/05/07/sender-spike-dr-89/) |
| Roland TR-1000 hardware | Real analog engine plus ACB, "circuit-bent" 8X/9X options | [gearnews](https://www.gearnews.com/909-day-synth/) |
| Wave Alchemy Revolution / Transistor Revolution, Pure909 | Sample libraries of real units with per-voice FX and step locks | via [mw909 research](https://github.com/mattWoolly/mw909/blob/main/research/04-product-landscape.md) |

Super 909 is notable because it shipped *after* Drumazon 2 with per-track last step, 9 flam types, MIDI drag-in/out and free price: the bar for sequencer features is moving.

---

## 7. Open-source 909 implementations (DSP read from source)

Method: cloned each repo, read the voice source. Licences from the LICENSE file (checked against GitHub metadata where possible). "Reuse" column: **code** = MIT/ISC/BSD, can be borrowed with notice; **idea only** = GPL/AGPL/unlicensed, read but do not copy.

### 7.1 Summary table

| Project | Licence | Lang | What it models | Quality (my read) | Reuse |
|---|---|---|---|---|---|
| [mattWoolly/mw909](https://github.com/mattWoolly/mw909) | **AGPL-3.0** (JUCE 8 AGPL) | C++20 core + JUCE shell, VST3/CLAP/LV2/standalone | Full 909 emulation: 7 analog voices simulated in volts from the voicing-board schematic (parts designators), 4 ROM voices through clock/6-bit DAC/VCA/Sallen-Key chain, whole sequencer, FX buses/strips/trigger outs patterned on Drumazon 2 | Highest rigour found: 547 tests, golden renders, fit-to-recordings tables, an honest "what it doesn't do yet" list. Brand-new (first commit Oct 2026), single author. | **idea only** (CC0 hat sources reusable, see 7.3) |
| [tomcoolpxl/coolsynth-engine](https://github.com/tomcoolpxl/coolsynth-engine) | **MIT** | C++20 (JUCE 9 shell; BD header only needs std + `CircuitWdf.h`) | **Only the 909 bass drum** as a wave-digital-filter circuit, checked against an ngspice netlist (`tools/kick909/bassdrum.cir`) and recordings | Very rigorous, but heavy (WDF with R-type roots) and BD only. One fitted part (R50 = 60k instead of 47k printed). | **code** |
| [DMDaudio/model909](https://github.com/DMDaudio/model909) | **MIT** | C, fixed-point (Q24/Q29/Q31), for Elektron Model:Cycles firmware | BD, SD, toms, rim, clap as integer circuit models fitted to recordings of a real 909 ("909 From Mars" hits); 808/606 extras; hats/cymbals need 4 user WAVs | Careful and measured (pot taper fits at 5 positions), but fixed-point and embedded-specific; constants live in `t9_cal.h`. Fitted against commercial sample recordings. | **code** (port to float) |
| [pichenettes/eurorack](https://github.com/pichenettes/eurorack) (Plaits, Peaks) | **MIT** (STM32 code) | C++ | `plaits/dsp/drums/synthetic_snare_drum.h` ("magic numbers taken from the 909 schematics"), `synthetic_bass_drum.h` ("Inadvertently 909-ish"). `analog_*` and `hi_hat.h` are **808** models. | Production quality, tiny CPU, not 909-faithful beyond the noted numbers. | **code** |
| [ryandorward/tr-909-noise-source](https://github.com/ryandorward/tr-909-noise-source) | **MIT** | C++/JUCE | The 909 pseudo-noise generator as a 31-bit LFSR x^31 + x^13 + 1 at ~300 kHz | Narrow. Claim about the exact hardware polynomial/clock should be verified by the circuit topic (the Nava schematic shows CD4006 + CD4070 parts, which does not obviously equal a 31-bit register). | **code** (verify first) |
| [fracnesco/sc-drum-machine](https://github.com/fracnesco/sc-drum-machine) | **MIT** | SuperCollider | 15 general voices with 909 presets (e.g. kick 49 Hz base, snare shells ratio 1.47, hat "909 closed/open" with sampled-grit bits) | Reasonable approximations, well commented, not circuit-accurate | **code** (as parameter reference) |
| [DanimanX/Replicant909](https://github.com/DanimanX/Replicant909) | **MIT** | C++/JUCE, VST3/CLAP/AU | 11 voices + sequencer + dual skin UI | See 7.2: UI ideas good, DSP constants invented | **code** but not recommended |
| [andremichelle/tr-909](https://github.com/andremichelle/tr-909) | **AGPL-3.0-or-later** (README). Note: the mw909 research doc says MIT; the repo's own README says AGPL | TypeScript, Web Audio | Sample-driven: ships `public/resources/*.raw` for every voice; BD is a recorded single cycle + attack sample with exponential pitch envelope 274 to 53 Hz | UI/workflow very faithful to the 909, DSP is playback of recordings from an RE-909 | **idea only** |
| [matthewcieplak/er-99](https://github.com/matthewcieplak/er-99) | **GPL-3.0** | TypeScript, Web Audio | Web Audio nodes (oscillator + noise + filter + waveshaper); hats/crash/ride are WAV files | Rough approximations | **idea only** |
| [hyperfocusdsp/niner](https://github.com/hyperfocusdsp/niner) | **GPL-3.0-or-later** | Rust (nih-plug) VST3/CLAP, Linux/macOS/Windows | 3-layer kick synth + 909-style clap (3 bursts 10 ms apart, 5 ms windows, then tail; SVF band-pass), 16-step sequencer | Good plugin engineering; not a 909 | **idea only** |
| [Mz909 (simozzer)](https://github.com/simozzer/Mz909) | **AGPL-3.0** | C++, VST3 + standalone | Analog voices modelled, hats/crash/ride as 6-bit ROM images **synthesized as stand-ins** shaped to measurements; no sequencer yet | Sensible design, early | **idea only** |
| [kyr0/defuss-drum-machine](https://github.com/kyr0/defuss-drum-machine) | **AGPL-3.0** | TypeScript + WASM | Solves 7 analog voices' circuits sample by sample; runs the original firmware on an emulated CPU if you supply ROMs | Ambitious; requires user ROMs for hats | **idea only** |
| [Drum9 (gitlab stanleyj)](https://gitlab.com/stanleyj/drum9) | **GPL-3.0-or-later** | FAUST | SPICE/transfer-function models; README itself says unsuitable as a softsynth (per [mw909 research](https://github.com/mattWoolly/mw909/blob/main/research/04-product-landscape.md)) | Research asset | **idea only** |
| VCV Drums (Vult) | **proprietary** (paid) | VCV Rack | BD/SD/toms/rim/clap modelled from measured PCBs in Wolfram SystemModeler; cymbals resynthesized from analysis of public-domain recordings, ~16 kB data | Not source-available; article is the value ([Making of VCV Drums](https://www.vult-dsp.com/post/making-of-the-vcv-drums)) | **idea only** |
| LoS.9x9, sonicarchetype/TR909, ds909, MicroGroove etc. | LoS.9x9 README claims MIT but no LICENSE file (treat as unlicensed); TR909 and ds909 MIT | JUCE standalone / JS web (samples) / Teensy | UI or sample-based toys | Low DSP value | skip |
| Geonkick, LMMS (Kicker), Hydrogen | GPL-3.0 / GPL-2.0 | C++ | General kick synth or sampler. **No 909-specific DSP.** | n/a | skip |

Not found: any 909 project written for **DPF**, **Pure Data**, or a dedicated **FAUST plugin that works** (gh searches returned nothing). iO-808-like web projects were not pursued further since they model the 808.

### 7.2 Algorithms and constants found

All excerpts are short and for citation only.

**Replicant909 (MIT), `Source/DSP/BassDrumVoice.cpp`** ([file](https://github.com/DanimanX/Replicant909/blob/main/Source/DSP/BassDrumVoice.cpp)). Triangle VCO with a *two-exponential* pitch drop, soft-clip shaper, exp amp envelope, click from noise through a band-pass:
```
const float baseFreq = 52.0f * tuneRatio;                 // tuneRatio = 2^((tune-0.5)*1.4)
const float fastEnv = std::exp(-envTime * 110.0f);
const float medEnv  = std::exp(-envTime * 22.0f);
const float instFreq = baseFreq + (230.0f * fastEnv * chirpDepth + 65.0f * medEnv) * tuneRatio;
const float ampEnv = std::exp(-envTime * (2.8f / decayScale));   // decayScale = 0.18 + decay*1.95
clickFilter.process(rawNoise, 2800.0f * tuneRatio, 1.8f, ...);   // click band-pass 2.8 kHz
```
Snare: two sine "shells" at 185 and 340 Hz (65%/35%), shell env `exp(-17.5 t)`, noise env = 0.65 exp(-24 t/s) + 0.35 exp(-8 t/s), noise band 1.6-3.8 kHz via `tone`. **Hats/cymbals** are "ROMs" built procedurally in `TR909RomData.h`: six hat "modes" `{317, 466, 628, 795, 1045, 1412}` Hz as square waves plus five sine "shimmer" partials `{2850, 4120, 6380, 8900, 12400}` Hz plus noise, quantised to 6 bit at 32 kHz. Assessment 🟢: the README claims "recorded Paiste Formula 602" cymbals and "circuit-accurate 1:1", but the code synthesizes everything from invented partials; none of the constants are tied to the schematic or to measurements. The sequencer README is useful (6-position hardware shuffle at 50/54.2/58.3/62.5/66.7/70.8%, flam 10-45 ms, jack-cut mode).

**andremichelle/tr-909 (AGPL), `src/audio/processor/bassdrum.ts`** ([file](https://github.com/andremichelle/tr-909/blob/main/src/audio/processor/bassdrum.ts)): hybrid. A recorded single-cycle waveform (`bassdrum-cycle.raw`, 4096 bytes) is read at a phase increment that follows an exponential glide, plus a one-shot recorded attack burst:
```
static readonly ReleaseStartTime = 0.060
static readonly FreqStart = 274.0
static readonly FreqEnd   = 53.0
this.#freqEnvelope = FreqEnd + this.#freqCoefficient * (this.#freqEnvelope - FreqEnd)   // coeff = exp(-1/(sr*tune))
if (time > ReleaseStartTime) gainEnvelope *= gainCoefficient                       // 60 ms hold, then exp decay
```
Snare = recorded `snare-tone` (rate 2^tune) + recorded `snare-noise` with exponential gain release (the 909 TONE knob drives that release); toms/rim/clap/hats/crash/ride are one-shot recordings through `BasicTuneDecayVoice` (rate = 2^tune playback, post-hold exponential decay). Useful as a precise statement of the knob-to-parameter mapping of a faithful web 909 (parameters in `preset.ts`: bassdrum tune/level/attack/decay, snaredrum tune/level/tone/snappy, toms tune/level/decay, hats share one level, crash and ride level/tune). Not reusable code.

**mw909 (AGPL), `libs/mw909-core/include/mw909/voices/BassDrum.h`** ([file](https://github.com/mattWoolly/mw909/blob/main/libs/mw909-core/include/mw909/voices/BassDrum.h)): "A block model of the original circuit, simulated in volts". Header comment lists the VCO as integrator `IC13a (R59 47k, C14 0.033u)` + comparator, pitch envelope `C9 0.33u` (0.22u early units) charged through `D7 + R21 2.2k` and discharged through `R57 22k + VR2 TUNE`, giving tau 6.8..29.4 ms, shaper `D10/D11 (1SS133)`, hold timer `C7 0.033u`, decay through `R58 47k + VR5 DECAY (1M)`. Fitted values: base 49.5 Hz, sweep df 210-222 Hz, tau 7.6 / 9.7 / 11.8 / 14.4 / 29.2 ms at TUNE 0/25/50/75/100 %, hold 61-63 ms, -20 dB points 98/143/174/208/299 ms at DECAY 0/25/50/75/100 %. Sample voices: counter clocked by gated RC oscillator (clock ~31.9 kHz hats, 37.7 kHz crash/ride, "TUNE is the clock rate"), 6-bit zero-order-hold DAC with bit-weight error, anti-log VCA, two Sallen-Key filters; **one hat circuit: open hat in first 24,576 words, closed hat in the last 8,192 of one 32,768-word ROM, closed hit restarts the counter in the closed region (the choke)**. Clap: band-pass ~930 Hz, bursts at 0 / 10.0 / 21.9 / 31.3 ms. Snare: 174.0 + 261.8 Hz. Toms settled at 91.6 / 111.6 / 130.9 Hz. Rim: 222 / 479 / 1017 Hz ring bands. (These are mw909's measured/fitted values from the README table; hand to the circuit-topic agents for verification.)

**coolsynth-engine (MIT), `src/synth/v3/Tr909BassDrum.h`** ([file](https://github.com/tomcoolpxl/coolsynth-engine/blob/main/src/synth/v3/Tr909BassDrum.h)): WDF netlist of the BD voicing board (Q1..Q12, IC11-13), Ebers-Moll `Is 10 fA, betaF 300/250`, diodes `Is 2.52 nA, n 1.752`, triangle corners band-limited with polyBLAMP, `r49 = 100k, r50 = 60k (fitted from printed 47k), r51 = 2.2k, r59 = 47k`. Open item stated: H2 6 dB above real units. Best reference if we model the BD from the circuit.

**Mutable Plaits (MIT), `plaits/dsp/drums/synthetic_snare_drum.h`** ([file](https://github.com/pichenettes/eurorack/blob/master/plaits/dsp/drums/synthetic_snare_drum.h)):
```
// Uses a few magic numbers taken from the 909 schematics:
// - Ratio between the two modes of the drum set to 1.47.
// - Funky coupling between the two modes.
// - Noise coloration filters and envelope shapes for the snare.
phase_[1] += f * 1.47f;
hold_counter_ = (0.04f + decay * 0.03f) * kSampleRate;   // snare noise hold 40-70 ms before decay
```
`synthetic_bass_drum.h`: sine with FM envelope, `fm_decay = 1 - 1/(0.008 (1 + fm_envelope_decay*4) sr)` (8 ms+), body decay base 20 ms scaled by semitones, transient decay 5 ms, 1.0/1.3 ms pulse widths; "inadvertently 909-ish". Plaits `hi_hat.h` is a **808** SquareNoise (six squares at ratios `1.0, 1.304, 1.466, 1.787, 1.932, 2.536` of 414 Hz) and is *not* a 909 hat, but the same file has a noise variant useful as a hat source.

**ER-99 (GPL), `src/instruments.ts`**: BD `frequency 80, decay 300 ms, tone_decay 20 ms, env_amount 2.5, env_duration 50 ms, lowpass 3 kHz`; SD `220 Hz, decay 100 ms, noise tone_decay 250 ms, notch 1 kHz`; toms `100/200/300 Hz, decay 200 ms`; hats/cymbals loaded from WAVs. Generic Web Audio values, not 909-specific.

**Niner (GPL), `src/dsp/clap.rs`**: white noise, SVF band-pass, baked envelope of 3 burst "tents" at `burst_gap_ms = 10`, `burst_window_ms = 5`, then an exponential tail. Same structure as mw909's measured burst times.

**model909 (MIT)**, `src/t9_analog.inc`: "the analog voices ... fixed point ... Accent (PUNCH) sets the envelopes' start voltages, as on the 909, instead of a gain after the voice"; VCA transistor knee 20 mV; anti-parallel diode pair via a 0-8 V table; triangle VCO in Q29; voices start on the trigger's 2 ms pulse (`TRIG_N 96` at 48 kHz). BD at 49.5 Hz base, sweep about 270 Hz above it, CONTOUR (tune) sweep tau 7.6-28 ms. Hats/cymbals: user supplies four WAVs; played as 32 kHz 4-bit ADPCM.

**tr-909-noise-source (MIT)**: x^31 + x^13 + 1 LFSR with startup forcing; D16 says Drumazon 2 emulates a "linear feedback shift register used by claps, toms and snare" so the architecture agrees with commercial practice.

### 7.3 Licence-clean sources for hats/cymbals 🟢
`mw909/assets/rom/PROVENANCE.md` records that its factory hat/crash/ride ROM images are built from four **CC0** recordings in the [Versilian Community Sample Library](https://github.com/sgossner/VCSL) (`Hi-Hat Cymbal/HiHat_HitC_v4_rr2_Mid.wav`, `HiHat_HitO_rr2_Mid.wav`, `Suspended Cymbal 2/susCymb2_hit_stick_mf1.wav` and `_mp1.wav`), trimmed, voicing-EQ'd towards published spectral statistics, envelope-flattened, quantised to 6 bits. CC0 means we may do the same independently of mw909's AGPL code. Roland's own ROM data is Roland's; do not ship it. Vult took a third route (public-domain recordings analysed to ~16 kB of resynthesis parameters), D16 fully synthesizes.

### 7.4 Overall open-source quality assessment 🟡
There is **still no complete, maintained, permissively licensed 909 plugin with sequencer**. The newest projects (Oct-Dec 2026) show signs of rapid, possibly AI-assisted authorship (e.g. `CLAUDE.md` in LoS.9x9, `AGENTS.md` in defuss); README claims ("circuit-accurate", "1:1") must not be taken at face value. The ones with evidence (tests, SPICE netlists, measurement tables) are mw909 and coolsynth-engine.

---

## 8. Synthesis approach per voice across emulations

| Voice | Drumazon 2 | Roland Cloud/TR-09/TR-8S | ADM (909) | RD-9 | Open source best-in-class |
|---|---|---|---|---|---|
| BD | "fully synthesized", sweep via Tune/Tune Depth/Pitch | ACB circuit model | bridged-T model, accent replicated | real analog | WDF circuit (coolsynth, MIT); volts-domain (mw909, AGPL) |
| SD | synthesized, LFSR noise | ACB | modelled; 909 differs in noise envelope and tuning | analog | volts-domain (mw909); two shells 1.47 ratio + 40-70 ms hold (Plaits) |
| Toms | synthesized + noise, tune decay | ACB, TR-8S "Color" noise | bridged-T | analog | mw909 (shared noise circuit noted) |
| Rim | synthesized | ACB | modelled | analog | 3 ring bands ~222/479/1017 Hz (mw909) |
| Clap | synthesized, LFSR noise, reverb | ACB | modelled (808-like, filters retuned) | analog | burst generator 3 x ~10 ms then tail (mw909, Niner) |
| CH/OH | **synthesized** ("improved hats generator") | Roland ROM through ACB | PCM stand-ins, mutually exclusive | samples (provenance unknown) | 6-bit ROM from CC0 recordings through clock/DAC/VCA, shared circuit chokes (mw909) |
| Crash/Ride | synthesized (cymbal artifacts fixed in 2.0.7) | Roland ROM | PCM, Tune (+Decay on ride) | samples | same as above |

🟢 for what manuals state; 🟡 for "ACB" internals (not disclosed).

---

## 9. Feature matrix

Legend: Y yes, N no, P partial, ? not found/unverified. Columns: D1/D2 = Drumazon 1/2, RC = Roland Cloud TR-909, 8S = TR-8S, ADM = AudioRealism, RD9 = Behringer RD-9, S909 = AudioKit Super 909, mw909 = open-source AGPL.

| Capability | D1 | D2 | RC | 8S | ADM | RD9 | S909 | mw909 |
|---|---|---|---|---|---|---|---|---|
| All 11 909 voices | Y | Y | Y | Y | Y | Y | Y | Y |
| Hats/cymbals method | ? (likely sampled) | synthesized | Roland ROM | Roland ROM/ACB | PCM stand-ins | samples | synthesized/hybrid (conflicting) | 6-bit ROM from CC0 + user ROM |
| Extra Tune/Decay on every voice | P | Y (CP Tune vs Decay conflict) | P (CC list: no RS/CP/CH tune) | Y | P | P (BD, hats) | ? | Y |
| BD base Pitch separate from sweep Tune | Y | Y | P (BD tune extra, 🟡) | CTRL/tune | N | Y (Enhanced) | Y (kick modes) | Y |
| Tom/snare extras (Tune Depth, Tune Decay, Tone) | Y | Y | N | Color | N | N | ? | P |
| Per-voice filter/EQ/comp | N | Y | N (GAIN/PAN only) | Y (INST FX) | PCF filter | master filter | send FX | Y |
| FX send buses | N | 2 x 5 slots | N | Reverb/Delay | FX mangler | Wave Designer bus | delay/reverb per instrument | 2 buses |
| Master dynamics | N | 3-band + limiter | N | Y | ? | N | master chain | Y |
| Audible trigger-out | 1 | 3 | N | trigger track | N | 3 jacks | N | 3 |
| Individual outputs | 12 st/mono | 16 st, detachable | Main + 11 | Mix + 6 assign | 11 + 2 | 10 + mix | 8 | 11 st |
| Max steps | 16 | 64 | 16 per variation | 16 x A-H | 32 | 64 | ? | 64 |
| Per-track length / polymeter | N | **N** | Y | Y | N | Y | Y | Y |
| Per-track shuffle | N | N | Y (x global) | ? | N | ? | Y | Y |
| Flam | per step, 1 knob | all tracks, ms-like + volume | 9 types | spacing 0-8 | amount | width 0-24 | 9 types | Y |
| Sub-steps | N | x2/3/4 + volume ramp | x2/3/4 | 1/2, 1/3, 1/4 | N | step/note repeat | x2-4 | Y |
| Weak/ghost steps | N | N (velocity values) | Y | Y (velocity) | 3-state | accent per voice | Y | Y |
| Probability | N | N | N | Y | N | Y | ? | ? |
| Per-step parameter locks | N | N | N | Motion | PCF | filter | N | N |
| Randomizer | Y | Y (density per track, seeds) | N | Y | Y | Y | Y | Y |
| Tap record | Y | Y | ? | Y | ? | Y | Y | Y |
| Pattern memory | 96 | 48 | 128 x banks | 128 | 128 | 256 + 16 songs | 8 chainable | 96 + tracks |
| Chain/song | range cycling | N | variations | Y | N | Y | A-H chain | Y |
| Drag-out MIDI | ? | Y (+native) | Y MIDI/audio | ? | ? | n/a | Y | Y (MIDI) |
| MIDI file import | N | N (user request) | N | n/a | ReBirth + 909 SysEx | n/a | Y | Y |
| Editable note map | file only | Y (GUI + learn) | N | Y | ? | Y | ? | N |
| Fixed documented CC map | N | N | Y | Y | learn | ? | ? | Y (Roland family) |
| MIDI learn | Y | Y (right-click) | Y | n/a | Y | n/a | ? | Y |
| Preset system | 128 flat + groups | Scene/Kit/Instrument/Pattern + tags | patterns/kits/banks | kits | 80+ patterns | n/a | 60+ | kit/pattern/full |
| Authentic-mode switch | N | N | n/a | n/a | N | Y | N | N |
| Resizable / HiDPI | N | Y | Zoom + Compact | n/a | ? | n/a | ? | Y 0.6-2.0x |
| Standalone build | N | N | ? | n/a | Y | n/a | Y | Y |
| Linux | N | N | N | n/a | N | n/a | N | Y |
| Online authentication | N | N (key) | **Y (complained about)** | n/a | key file | n/a | N | N |

Sources for the matrix: sections 1-8 above. Cells marked "?" were not found in the accessible sources. TR-09 and Nava omitted from the columns (TR-09 second-hand only; Nava/RE-909 reproduce the original feature set).

---

## 10. Per-voice extended controls across emulations, and recommended control set

Bold in the last column = ship in v1 of our plugin.

| Voice | Original 909 panel | Drumazon 1/2 adds | Roland plugin / TR-8S adds | ADM | RD-9 | **Recommended for our plugin** |
|---|---|---|---|---|---|---|
| Bass drum | Tune (sweep), Level, Attack, Decay | Pitch (base Hz), Tune Depth (sweep range) | GAIN, PAN, BD Tune (🟡), TR-8S Attack, comp (TR-09 🟡) | Tone, Decay, Tuning | Pitch, Pitch Depth (Enhanced) | **Tune (909 meaning: sweep time), Attack, Decay, Level + Pitch (Hz/note readout), Tune Depth, Drive.** Optional: Click tone, Comp. |
| Snare | Tune, Level, Tone, Snappy | Tune Depth, Decay, Tune Decay? (Tone = noise release) | GAIN, PAN, TR-8S Snappy CTRL, comp (TR-09 🟡) | Level, Tone, Snappy, Tuning | Tone = LP filter | **Tune, Tone, Snappy, Level + Decay (shell), Tune Depth, Snappy Decay.** Resolve the Tone definition with the circuit topic first. |
| Rim shot | Level | Tune, Decay | GAIN, PAN | Level only | Level | **Level + Tune, Decay** |
| Hand clap | Level | Tune or Decay (conflict), Reverb | GAIN, PAN | Level only (reviewer wants tune/length) | Level | **Level + Decay (tail), Reverb (room), Tune (band-pass centre).** Super 909 adds Noise, Length, Spread, so add **Spread** (burst spacing) as phase 2. |
| Toms (x3) | Tune, Level, Decay | Tune Depth, Tone (noise), Tune Decay | TR-8S Color (noise) | Level, Tuning, Decay | Tune, Level | **Tune, Decay, Level + Tune Depth, Tune Decay, Tone** |
| Closed hat | Level (shared), CH Decay | own Level, Tune, Decay | TR-09 Tune/Decay (🟡), Roland plugin: Decay, Level | Level, Decay | Level, Tune (Enhanced), CH Decay | **Level, Decay + Tune (ROM clock rate), Choke on/off.** Optional: Grit (bit/rate reduction), Tone. |
| Open hat | shared Level, OH Decay | own Level, Tune, Decay | same | Level, Decay | OH Decay | same as CH |
| Crash | Level, Tune | Decay | n/a | Tuning only | Tune | **Level, Tune + Decay** |
| Ride | Level, Tune | Decay | n/a | Level, Tuning, Decay | Tune | **Level, Tune + Decay** |
| Common | Total Accent, Volume, Shuffle | Per-voice strip, Pan, Stereo Spread, mute/solo, outputs | GAIN, PAN, Reverb/Delay sends (8S), per-instrument shuffle | PCF per-step param | Wave Designer, filter | **Per voice: Pan, Gain/Drive, Mute/Solo, output assignment, send levels.** Master: Total Accent, Volume, Shuffle. |

Concrete rule: **every control beyond the original lives on a second row of "flat-cap" knobs under the authentic row, and a global Authentic/Extended switch (RD-9 precedent) disables the extras and the sequencer extensions.** All pitch-like extras should show Hz and note names (KVR complaint).

---

## 11. UI comparison and reinterpretations 🟢/🟡

| Product | Voice layout | Step buttons/grid | Global controls | Sizing | Notes |
|---|---|---|---|---|---|
| Drumazon 2 | 11 columns, 3 knob rows, hardware order, view switch SYNTH/STRIPS/MASTER/TRIGGERS | Grid with 11 rows + Global Acc, mouse-drawn; pattern keys 1-12 + A-D | Preset browsers top, output volume knob right | Multiple skins + system scale | Sequencer always visible; light-grey panel, red knobs |
| Roland Cloud 909 | Faithful hardware panel (instrument edit section with [PANEL] toggle GAIN/PAN), EDIT window with per-instrument step lanes | 16 step buttons, variation buttons A-H | LIST/WRITE for banks | Original/Compact layout, Zoom | Minimal GUI praised; some find the Cloud UIs "horrible" (KVR reviewer) |
| ADM | Row of part selectors with 606/808/909/SPL selector per part, 3 knobs | Step buttons for 32 steps | PCF row, FX | Fixed | "Might not look like a Roland box" |
| TR-8S/RD-9 | hardware | hardware | hardware | n/a | RD-9 hides many functions behind button combos and menus (criticised) |
| Replicant909 (MIT) | Two procedural skins: Classic ivory/orange and **Modern Obsidian** (matte carbon, neon cyan/amber, knurled dials with arc meters, OLED display) | Sliding Pattern Drawer with 12 x 16 matrix, per-track M/S, probability sliders, MIDI export | Editable 7-segment tempo, tap tempo, virtual rear panel | vector, resizable | The only dark reinterpretation found in a real plugin (screenshots in repo `assets/`) |
| mw909 | PANEL view: hardware-order voices, hardware knobs on skirted caps above, extended knobs on flat caps below | Always-visible sequencer strip under 4 views | | 1280 x 760 default, 0.6x-2.0x fixed aspect | Same "authentic row + extended row" idea recommended above |
| LoS.9x9 | Dark-mode JUCE standalone; paint-mode sequencer | | | | not a plugin |

Reviewer praise: Drumazon's hardware feel, flam/accent controls, always-visible sequencer. Criticism: hidden views (cannot see synth+mixer+master together), strip/bus confusion, tiny D1 GUI, no standalone.

---

## 12. User-reported gaps and wishes 🟡

Collected from KVR ([t=601082](https://www.kvraudio.com/forum/viewtopic.php?t=601082&start=195), [p=8744462](https://www.kvraudio.com/forum/viewtopic.php?p=8744462), [p=8754088](https://www.kvraudio.com/forum/viewtopic.php?p=8754088), [t=623896](https://www.kvraudio.com/forum/viewtopic.php?t=623896)), CDM, Sound7. Gearspace and Reddit pages returned 403 or no results to the tools used, so those are only represented through search summaries.

1. **Per-instrument pattern length / polymeter** in Drumazon 2 ("the only thing keeping me from using it"; CDM: no good way to polyrhythms).
2. **MIDI file import** (Roland-exported patterns can't be loaded into Drumazon).
3. **Tune by note**, not percent; exact-value typing (right-click shows value but cannot edit).
4. **Mono-compatible stereo spread** ("phases like crazy in mono").
5. **Kick**: lowest Attack setting still too strong (D1's click "could be almost removed"); sub tail hard to dial (decay resolution; Ctrl-drag helps).
6. **UI workflow**: auto-select the instrument in the Strips view when its MIDI note or step is triggered; left-click should simply toggle a step, right-click cycle velocity; click-to-expand instead of MORE; send overview; slot-enable lag.
7. **Hats**: v1 hats "lack high frequency detail" vs hardware; D2 improved but A/B vs Roland still favours Roland for authenticity; clap hit-to-hit variation raised a "waveform reset" request (answered: it is authentic).
8. **Sound realism vs processing**: Drumazon/Roland presets are heavily processed; users want a clean "Init" kit and to process externally.
9. **No standalone, no Linux/CLAP** (Sound7; platform gap per mw909 research 🟡).
10. **No online licence checks** (Roland Cloud authentication is the most repeated complaint).
11. **CPU**: one report of 60% on an empty D2 project; Roland has an "Optimize for lower CPU" option.
12. Hardware owners ask for the **extras the RD-9 popularised**: Wave Designer, per-voice filter, probability, step/note repeat, polymeter.

---

## 13. Reusable open-source references, ranked by usefulness

| Rank | Reference | Licence | Use it for |
|---|---|---|---|
| 1 | [mw909](https://github.com/mattWoolly/mw909) `research/` + voice headers | AGPL-3.0 | Design of an "authentic + extended" 909 with exact data model, test strategy (voice pitch/decay/level measured at 4 sample rates, golden renders), documented gaps. **Read, cross-check, do not copy.** Also its feature research: [04-product-landscape.md](https://github.com/mattWoolly/mw909/blob/main/research/04-product-landscape.md). |
| 2 | [coolsynth-engine `Tr909BassDrum.h`](https://github.com/tomcoolpxl/coolsynth-engine/blob/main/src/synth/v3/Tr909BassDrum.h) + `tools/kick909` | MIT | Only borrowable circuit-level BD, plus an ngspice netlist to validate our own BD. Heavy; consider as an offline "reference render" to tune a cheaper model. |
| 3 | [model909](https://github.com/DMDaudio/model909) `src/t9_analog.inc`, `t9_cal.h`, `research/909-circuits.md` | MIT | Compact voice models for BD/SD/toms/rim/clap including accent-as-start-voltage; fitted constants; pot-taper fits (TUNE 7.6-28 ms). Port from fixed-point to float. |
| 4 | [Plaits drums](https://github.com/pichenettes/eurorack/tree/master/plaits/dsp/drums) | MIT | Cheap, good-sounding snare (1.47 ratio, 40-70 ms hold, oscillator reset coupling) and 909-ish BD as a CPU-light fallback or quality-mode "Eco" voice. |
| 5 | VCSL CC0 cymbal recordings (as used by mw909) | CC0 | Source audio for legally clean 6-bit hat/crash/ride ROM images. |
| 6 | [tr-909-noise-source](https://github.com/ryandorward/tr-909-noise-source) | MIT | LFSR noise generator (verify polynomial/clock against the circuit topic first). |
| 7 | [Replicant909](https://github.com/DanimanX/Replicant909) | MIT | UI ideas (dual skin, pattern drawer, jack-cut mode, MIDI preset vault) and shuffle/flam tables. Not DSP. |
| 8 | [sc-drum-machine](https://github.com/fracnesco/sc-drum-machine) | MIT | Starting parameter values for 909 kick/snare/clap/hat/tom presets (well commented). |
| 9 | [andremichelle/tr-909](https://github.com/andremichelle/tr-909) | AGPL-3 | Exact parameter-to-behaviour mapping of a very faithful 909 workflow (hold times, ranges). Idea only. |
| 10 | [Niner](https://github.com/hyperfocusdsp/niner), [ER-99](https://github.com/matthewcieplak/er-99), [Drum9](https://gitlab.com/stanleyj/drum9) | GPL-3 | Reading material only. |
| 11 | Vult "Making of the VCV Drums" | article | The cymbal-resynthesis idea (impulse + ringing generator, ~16 kB data). |

Licence guidance: our plugin on DPF (ISC) can include MIT/ISC/CC0 material with notices. Anything AGPL/GPL (mw909, Mz909, defuss, Niner, ER-99, andremichelle, Drum9) would force the plugin's licence if copied; treat as specification references only. VCV Drums is proprietary.

---

## 14. Recommendations (specific)

**Sound engine**
1. Model BD, SD, toms, rim, clap as analog-style voices with the accent applied as *start voltages / drive* (as model909 and mw909 do), not as a post gain. Use Plaits' snare numbers (1.47 ratio, 40-70 ms noise hold) as the starting point, then replace with schematic-derived values from the circuit research. Use coolsynth's BD output as the offline reference for tuning ours.
2. For CH/OH/Crash/Ride use **6-bit ROM-style playback**: ROM images built from the CC0 VCSL recordings (or our own synthesis), played through a TUNE = clock rate, 6-bit DAC, anti-log VCA chain, with **one shared hat circuit so closed chokes open**, plus a **User ROM slot** (import WAV, quantise to 6 bit) like mw909 and model909. This addresses the "hats lack HF detail" complaint with a defendable licence story and avoids Drumazon's "everything synthesized" criticism.
3. Provide an **Authentic/Extended switch** (RD-9 precedent). Authentic = original panel only, 16 steps, 4 scales, accent only on BD/SD/toms/CH, 8 flam values; Extended = everything below.

**Controls**
4. Ship the control set in section 10. Labels in the authentic row use the 909 names; the extended row uses flat caps. Show Hz/note for every pitch control and let users type values.
5. Per voice: pan, gain/drive, mute/solo (tails ring), output assignment; BD/SD comp optional. **Defer** Drumazon-style full strips and 2 x 5 FX buses to v2: provide v1 with per-voice Gain/Pan, two sends (reverb, delay), a master compressor/limiter with soft clip. Drumazon's FX architecture is the main reason for its price and complexity; our differentiator should be fidelity plus sequencer.
6. Make stereo spread mono-compatible (offer a Haas-free option such as detune/pan law only).

**Sequencer**
7. **Per-track length (polymeter) and per-track shuffle from day one**; this is the most requested missing feature in the benchmark and Roland/Super 909 already have it.
8. 64 steps, scales 1/4 to 1/64 x Full/Dotted/Triplet, normal/weak/accent on every track in Extended, flam in ms (0 and 20-48 ms in 4 ms steps, Roland-compatible) plus a grace-note volume, sub-steps x2/3/4 with start-end volume ramp (Drumazon), probability (RD-9/TR-8S).
9. **Import and export**: drag-out MIDI *and audio* (Roland), **MIDI file import** (Drumazon gap), multi-file pattern drop (Drumazon 2.0.5); optional 909 SysEx bank import (ADM only).
10. Pattern memory: 4 banks x 12 or 96, chain/queue at pattern end, Live and Host Note modes, Host Link (sync once vs continuous) as in Drumazon.
11. MIDI: 909 receive map (35/36 BD, 37 RS, 38/40 SD, 39 CP, 41/43 LT, 42/44 CH, 45/47 MT, 46 OH, 48/50 HT, 49 CR, 51 RD), Roland plugin extras (24-31 variation select, 32/33 start/stop), Roland CC map as factory default (so TR-09/TR-8S templates work) with right-click MIDI learn, editable note map, auto-select instrument on trigger.
12. Outputs: main + 11 stereo individual, "detach from master" per output (Drumazon 2.0.2), optional "shared hat output" mirror of the 909's 10 jacks, optional audible trigger-out (up to 3, source selectable).

**UI**
13. One resizable window with fixed aspect (~1.5:1 like Drumazon, or 1280 x 760 like mw909), hardware-order voice columns, **sequencer always visible**. Provide a view selector for strips/master but also an optional side-by-side mixer so the synth panel is not hidden (Sound7 complaint).
14. Left-click toggles steps; right-click cycles accent/weak/flam/sub-step (Roland and Drumazon both use right-click for articulation); Ctrl-click draws the alternative step type.
15. Offer two skins: light hardware-faithful and a dark skin (Replicant909's "Modern Obsidian" is the only precedent; no commercial plugin offers one). No coloured left-border accents on callouts or cards in the UI (house design rule).
16. Plugin infrastructure: ship **standalone + VST3 + CLAP + AU** via DPF, **no online authentication**, a documented CC map, opt-in host automation is not needed (DPF exposes all parameters; Drumazon's opt-in scheme exists only because of its thousands of parameters).
17. Preset system: Kit + Pattern + Scene with tag filtering (Drumazon-style) and a clean "Init" kit.

**Priority order**: (1) voices + hats ROM chain + choke, (2) sequencer with per-track length/shuffle/flam/sub-steps/MIDI import-export, (3) MIDI/CC maps and outputs, (4) UI skins and scaling, (5) sends/master, (6) strips and FX buses.

---

## 15. What could not be determined

- Exact pixel dimensions of Drumazon 1 and 2 windows (only the manual's "multiple skin sizes + system scale" and an aspect ratio estimate).
- Whether Drumazon 1's hats/cymbals were samples; what the two CHOKE toggles do; clap middle knob Tune vs Decay (manual text and screenshot disagree).
- D16 internal algorithms (only forum statements about LFSR noise and an "improved hats generator").
- Roland Cloud's complete per-voice extended parameters beyond GAIN/PAN: secondary sources conflict on a BD-only Tune and on rim/clap/hat Tune/Decay; the TR-09 manual was not read.
- DinSync RE-909 and Nava BOM/schematic documents as published by the vendors (only an Eagle schematic from a third-party fork and shop page listings); the licence of Nava hardware/firmware is not stated.
- Revolution 909 v5 feature list.
- Reddit threads; Gearspace threads were blocked (403) so only search summaries were used.
- Whether the mw909 numbers (fitted to reference recordings that are not redistributable) are correct; they must be verified by the circuit-research topic.
- Whether `tr-909-noise-source`'s LFSR polynomial/clock matches the real 909 (the Nava schematic's CD4006/CD4070 parts suggest a different structure).

## 16. Source index

- Drumazon 2 manual: https://d16.pl/pub/manuals/Drumazon%202-manual-gb.pdf ; Drumazon 1 manual: https://archive.org/details/d16_Drumazon_owners_manual ; changelog: https://d16.pl/pub/changelogs/Drumazon%202%20-%20Changelist.txt ; product page: https://d16.pl/drumazon
- Reviews: https://cdm.link/d16-drumazon-2-909-review/ , https://www.musicradar.com/reviews/d16-drumazon-2-review , https://sound7.com/blogs/synth-talk/d16-drumazon-2-review , https://synthanatomy.com/2023/09/d16-group-drumazon-2-major-update-for-the-popular-tr-909-emulation.html , https://www.gearnews.com/d16-groups-drumazon-2-will-get-new-effects-busses-trigger-outs/ , https://musictech.com/news/gear/d16-group-drumazon-2/
- Forums: https://www.kvraudio.com/forum/viewtopic.php?t=601082&start=195 , https://www.kvraudio.com/forum/viewtopic.php?p=8744462 , https://www.kvraudio.com/forum/viewtopic.php?p=8754088 , https://www.kvraudio.com/forum/viewtopic.php?t=623896
- Roland: https://static.roland.com/assets/media/pdf/TR-909_Software_Rhythm_Composer_eng04_W.pdf , https://static.roland.com/assets/media/pdf/TR-8S_Reference_eng01_W.pdf , https://www.roland.com/global/products/rc_tr-909/
- ADM: https://www.audiorealism.se/adm.html , https://www.audiorealism.se/uploads/4/5/5/4/45545237/adm_manual.pdf , https://www.musicradar.com/reviews/tech/audio-realism-adm-121891
- RD-9: https://gzhls.at/blob/ldb/5/c/d/a/f45872d020af698f563961b0c91d8a12ccca.pdf , https://www.gearnews.com/behringer-rd-9-rhythm-designer-full-details-and-price/
- Clones: https://www.gearnews.com/909-day-synth/ , https://shop.re-303.com/build-it-2/ , https://github.com/sandormatyi/Nava-909-firmware
- Super 909: https://synthanatomy.com/2026/11/audiokit-pro-super-909-drums-for-ios-macos-a-free-tr-909-emulation-for-ios-and-macos.html
- Open source: https://github.com/mattWoolly/mw909 , https://github.com/tomcoolpxl/coolsynth-engine , https://github.com/DMDaudio/model909 , https://github.com/pichenettes/eurorack , https://github.com/DanimanX/Replicant909 , https://github.com/andremichelle/tr-909 , https://github.com/matthewcieplak/er-99 , https://github.com/hyperfocusdsp/niner , https://github.com/ryandorward/tr-909-noise-source , https://github.com/fracnesco/sc-drum-machine , https://github.com/simozzer/Mz909 , https://github.com/kyr0/defuss-drum-machine , https://gitlab.com/stanleyj/drum9 , https://www.vult-dsp.com/post/making-of-the-vcv-drums , https://github.com/sgossner/VCSL
