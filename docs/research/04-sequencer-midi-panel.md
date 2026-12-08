# TR-909: sequencer, accent, MIDI, outputs, front panel

Scope: sequencer behaviour, accent system, shuffle/flam, sync/tempo, MIDI, individual outputs and front-panel layout/visual design of the original Roland TR-909 (1983), for building (a) a faithful internal step sequencer and (b) a dark reinterpretation of the UI. Voice circuits are covered elsewhere.

Confidence markers: 🟢 primary source (Roland owner's manual / service notes / Roland's own later manuals / direct measurement or first-hand reading of the primary scans), 🟡 inferred or from secondary sources (forums, emulator docs, reviews), 🔴 guess or my own extrapolation. "Not found" means I looked and there was nothing citable.

How I read the primary sources: I downloaded the archive.org scans of the 1983 Owner's Manual (43 pp.) and the 15 Jun 1984 Service Notes (16 A3 pages) and read both the OCR text and the page images (panel drawing, oscilloscope page, Multi Jack Board schematic). Page refs below are the manual's printed page numbers.

Short list of things that differ from what you might assume:
- The original has no colour-grouped step keys. All 16 keys are the same beige; the grouping is done by printed legends (section 7.3).
- Accent is not a single mechanism. There are two (per-voice and per-step "Total"), the per-voice one has only two fixed levels, and the Total one is scaled by a knob. Only 6 of the 11 voices have the per-voice one.
- Shuffle has 7 keys but key 1 is "off", so there are six real settings, in steps of 2/96 of a beat, topping out at exactly 75 % swing at key 7.
- Hi-hat: closed and open share ONE generator and ONE output and ONE level knob. Closed after open cuts the open.
- There are 10 individual outputs, and the stereo master is pre-panned by fixed resistor ratios on the jack board.

## Corrections from the firmware (2026-12-08)

`07-firmware-timing.md` reads the v4 ROM disassembly and overrides this report where they disagree:
- **Internal clock:** 48 ticks per quarter note, not 24. Shuffle half-steps come from that clock (sections 3.1, 4).
- **Shuffle:** every second 16th is late by (key−1)/48 beat; at 32nd scale by ⌊(key−1)/2⌋/48 beat; triplet scales get none.
- **Flam:** no separate per-step flam flag. The interval is about 20–48 ms and does not depend on tempo; the first hit is the grace note at normal level, the second is at accent level (section 3.2).
- **Hi-hat:** closed and open share one 2-bit field per step, so open hat is not a separate lane and the two never fall on the same step (sections 1.4, 1.5, 1.7).
- **Accent:** Total Accent stacks on top of per-voice accent. Bass-drum DAC codes are 10 normal, 21 accent, 47 accent with full Total Accent, out of 63 (section 2.2).
- **"0x40 + knob":** that value is the MIDI-out accent velocity, not the internal accent level.
- **Trigger stagger:** BD, SD, LT and MT fire one scanner pass (about 2 ms) apart from the other voices on the same step.

---

## 1. Sequencer model 🟢 (structure) / 🟡 (some firmware behaviours)

### 1.1 Memory structure 🟢
Owner's Manual p.2, p.9-18, p.40; Service Notes spec page.
- 2 banks (I, II). Each bank: 3 pattern groups x 16 patterns = 48 patterns; 96 patterns total. A pattern is selected by (bank, group 1-3, main key 1-16). Banks cannot be played continuously; a bank change needs Track Play mode and a stopped machine.
- Per pattern: 1 to 16 steps, a Scale, a Last Step, a Shuffle value (1-7) and a Flam interval (9-16). The manual's printed pattern worksheets have fields "Scale", "SHUFFLE: 1-7", "FLAM: 9-16" per pattern, so these are per-pattern, not global. Also confirmed by the statement that "Scale, Last Step and Shuffle data are common" to internal and external rhythm patterns (p.37).
- 4 tracks per bank (8 total) = songs. A track is a list of pattern numbers (one entry per measure); up to 896 measures shared by the 4 tracks in a bank (not 224 each). Each track can store its own tempo (Tempo Memory, p.32; tempo knob is then ignored for that track).
- Pattern chaining ("Chain Function", p.28): adjoining patterns can be chained into one logical pattern (press the left and right end main keys, then Enter; any adjoining range up to the whole group of 16). Used for more than 16 steps (e.g. 32nds across a 4/4 bar, 5/4, 7/8). Chained patterns must be written in the same scale. A cleared pattern drops out of its chain.
- Block pattern play (p.14): pressing two pattern keys together plays the range between them in sequence.
- Pattern change during play takes effect at the start of the next measure (p.14). 🟢
- Song/track play, Cycle (loop track), Forward/Back to navigate measures, "Track play from set measure", Insert/Delete/Copy of measures (p.15-19, 27-31). 🟢
- Wikipedia's infobox says "1232 patterns and 23 songs"; that contradicts the manual (96 patterns, 8 tracks) and is wrong. Wikipedia text elsewhere agrees with 96 patterns / 896 measures. https://en.wikipedia.org/wiki/Roland_TR-909

### 1.2 Pattern length and scale 🟢
Owner's Manual p.24 (the scale glyphs were lost in OCR; the step counts are confirmed from the manual's "last step is automatically set to 16 ... 12" and from the TR-09 manual which documents the same four scales).
| Scale | Steps per beat | Auto last step | Pattern spans | 24-PPQN clocks per step |
|---|---|---|---|---|
| 16th (default) | 4 | 16 | 4 beats | 6 |
| 32nd | 8 | 16 | 2 beats | 3 |
| 8th triplet | 3 | 12 | 4 beats | 8 |
| 16th triplet | 6 | 12 | 2 beats | 4 |
(The clocks-per-step column is my arithmetic, 🔴 only in the sense that Roland does not print it.)
- Scale is changed with the SCALE button while running (cycles through the 4). Last Step: hold LAST STEP and press main key 1-16, also while running (p.24). Changing scale resets last step to 16 or 12.
- Pattern length is therefore always 1-16 steps at any scale. There is no per-voice length (unlike Roland Cloud/TR-8S, which have per-instrument LAST STEP).
- Odd/short patterns: "if the total number of measures [sic, steps] is odd, the last step will not take on the bounce" (p.26): with shuffle, an odd-length pattern's last, unpaired step is not delayed. 🟢
- Source for TR-09 scale list: https://static.roland.com/assets/media/pdf/TR-09_eng03_W.pdf (via local pdftotext of the fetched PDF) and Lemus guide https://lemusdev.org/ro-drums-909/guide (🟡: lists 16th/32nd/8th triplet/16th triplet with last step 16/16/12/12).

### 1.3 Step write and tap write 🟢
Owner's Manual p.9-12, 14.
- Step write: with the machine running, hold INSTRUMENT SELECT and press the instrument's main key(s) (see 1.4) to choose the voice; then press main keys 1-16 to toggle steps. A flashing LED chases left to right showing the playhead. Pattern is audible while writing.
- Tap write: Shift+TAP (Pattern Write Mode), Clear the target pattern, Start, optionally GUIDE (a rim-shot click on every quarter, p.14); then tap main keys live. Input is quantised to the current scale grid ("not possible to write shorter timing than the one set with the Scale", p.14). Accents are entered by which key you hit: left key of a pair = accent, right key = normal. Total Accent cannot be written in tap mode (p.25). Tap-written accent intensity cannot be changed (p.26).
- CLEAR: hold CLEAR and press a pattern key to wipe it (Step Write step 3). In tap mode, holding CLEAR + a voice key erases that voice while held (p.14).

### 1.4 Step buttons: how voices share 16 keys 🟢
Owner's Manual p.8, 11, panel drawing.
The legends printed under the keys give the voice-select layout (hold INSTRUMENT SELECT + key):
| Main keys | Voice | Notes |
|---|---|---|
| 1, 2 | Bass drum | 1 = with accent, 2 = without |
| 3, 4 | Snare | 3 accent, 4 normal |
| 5, 7, 9 | Low, Mid, Hi tom | accent keys |
| 6, 8, 10 | Low, Mid, Hi tom | normal keys |
| 11 | Rim shot | single key |
| 12 | Hand clap | single key |
| 13 | Closed hat | accent |
| 14 | Closed hat | normal |
| 13 + 14 together | Open hat | pressed simultaneously |
| 15 | Crash | |
| 16 | Ride | |
(The manual's p.8 table reads "5,7,9 - with accent / 6,8,10 - without accent" for LT/MT/HT; the panel legend boxes place LOW TOM over keys 5-6, MID TOM over 7-8, HI TOM over 9-10, so 5/6 = low tom, 7/8 = mid, 9/10 = hi.)
- Key reuse: the same 16 keys also serve as numerals 1-9,0 (black legend bar), COPY (11), INS (12), DEL (13), SAVE (14), VERIFY (15), LOAD (16) when used with SHIFT, and as step keys when writing.
- Writing states per step: for BD, SD, LT, MT, HT and closed hat the LED cycles: off -> dim (normal) -> bright (accent) -> off (press the key twice for accent; p.11, 25). For RS, HC, OH, CR, RD it is on/off only. (p.11: "press twice" vs "press once" cancel rule.)
- Pressing both keys of a BD/SD/tom pair at once enters "Flam Write mode" (p.10). Release by pressing the single appropriate key.
- Open hat: written by selecting both 13 and 14 together; it is its own step lane with on/off only. Open and closed are separate step lanes but one sound generator (1.7).
- Roland Cloud and TR-09/TR-8S changed this model (11 independent lanes, WEAK/FLAM/SUB-STEP buttons); they are extensions, not the original. https://www.rolandcloud.com/getmedia/38e821fb-17fd-4b17-95ca-04cd728fccde/TR-909-Manual-E.pdf?ext=.pdf

### 1.5 Per-step data model (derived) 🟡
Combining 1.3/1.4/2/3: per step, per voice: BD/SD/LT/MT/HT/CH have 3 states {off, normal, accent}; RS/HC/OH/CR/RD have 2 states. Per step: 1 Total Accent flag; BD/SD/LT/MT/HT also have a per-step Flam flag. Per pattern: scale, last step, shuffle (1-7), flam interval (9-16 -> 8 values). Pattern-level scale/last step/shuffle apply equally to the external-instrument tracks (16 MIDI-only tracks per pattern, notes 36-51; no flam; fixed gate) (p.37-38; Sound On Sound https://www.soundonsound.com/reviews/roland-tr909).
Total Accent row is shown in the printed worksheets as an extra "ACCENT" row above RIDE, i.e. a 12th lane.

### 1.6 Tracks and songs 🟢
- Track program: select track (1-4), SHIFT+DEL+LAST MEAS+ENTER to clear, press START, select pattern(s) with group/key, press ENTER to append a measure. The display (MEAS/TEMPO) shows the measure number (p.15).
- Real-time keys work during track play. Tape Sync / Cartridge not relevant for a plugin.

### 1.7 Hi-hat / cymbals as shared generators 🟢
Service Notes p.4 "Digital voice generators": hi-hat (closed and open together), crash and ride are three PCM ROM voices. A hat trigger resets the address counters; a CLOSED/OPEN line selects where in ROM it stops. So there is one hat voice: a new closed or open trigger restarts it, and closed after open truncates the open. Only DECAY differs (VR21 closed, VR23 open). https://archive.org/stream/synth_Roland_TR-909_service_notes/Roland_TR-909_service_notes_djvu.txt

---

## 2. Accent

### 2.1 Two mechanisms 🟢
Owner's Manual p.25-26. The manual itself calls them "Accent A = Total Accent" and "Accent B = merely Accent".
- Accent B (per voice, per step): only BD, SD, LT, MT, HT and closed hat. Two fixed levels per step (normal vs accent). "The intensity of this Accent cannot be changed."
- Accent A (Total Accent, per step): a 12th lane written with INSTRUMENT SELECT + TOTAL ACCENT(ENTER) then main keys 1-16. "All the voices in that step will take on accents", including voices with no per-voice accent (RS, HC, OH, CR, RD). Intensity set live by the TOTAL ACCENT knob; knob is read when the step plays (hardware ADC, see 2.3).
- Both together: allowed, "but if the Total Accent Knob is set high, Accent may not be noticed." 🟢 (p.26)
- Voices without per-voice accent: Total only. This is why the open hat is usually accented by Total Accent in 909 programming. 🟡 (Aulart https://www.aulart.com/blog/create-a-detroit-techno-pattern-with-the-tr-909/)

### 2.2 Level model 🟡 / 🔴
- Combination model reported for a firmware-based emulation: a voice's own accent is a fixed level; Total Accent raises every voice on the step by the knob amount; "a normal note at full TOTAL ACCENT is at the accent's level" (Lemus guide, https://lemusdev.org/ro-drums-909/guide). 🟡 This implies: gain code = normal + (voice-accent ? A : 0) + (total-flag ? knob*A : 0), clamped, i.e. knob at max makes a normal note as loud as a voice accent, and the two do not stack beyond that. Treat the clamp as 🟡: the manual's "may not be noticed" is consistent but not a measurement.
- Firmware hint 🔴 (my reading of the community disassembly, https://github.com/Jacquot-SFE/tr-909-analysis, disassembly/disassem-markedup.txt around 0x0967-0x0977): the total-accent pot is ADC channel 3 (8-bit). Code builds a per-voice accent byte as either `0x40` (base) or `0x40 + (ADC >> 3)` (so +0..31 for the knob). This lines up with the primary-source MIDI spec "velocity 64-96 (accent min-max)" in section 5. I have not traced the full path to the DAC; do not treat the 0x40 and >>3 as verified.
- Accent DAC resolution: forum claim of 64 levels (6-bit) per instrument via MIDI, 128-velocity halved (Gearspace "TR-909 Experts: Bassdrum via MIDI - Velocity Behaviour", search snippet only, page blocked by Cloudflare: https://gearspace.com/threads/tr-909-experts-bassdrum-via-midi-velocity-behaviour.1275543/). 🔴
- Hardware path 🟢: "Accent data on the CPU bus is latched into one of ACCENT latches (IC2-IC9) ... converted to analog equivalent at the output of associated resistor array RMQ621. The voltage is clamped to the level until it is replaced by the next incoming data." TRIG is a separate latched 5 V, 2 ms positive pulse. (Service Notes p.4, same URL as above.) Total accent knob: CPU ADC channel; CPU is a uPD7811G (IC604).
- Block diagram shows "Accent Gen 0-8V" (voltage range of the accent bus). 🟢 (Service Notes block diagram; legible as "Accent 0-8V"). Per-voice DAC values not given.

### 2.3 Ratios (dB) 🟡 / 🔴 - no authoritative figure
- Service Notes p.9 shows scope photos "observed at MULTI OUT jack with all knobs set to center", with/without accent, for BD (200 mV/div), SD, LT, MT/HT, CH, OH, RS, HC, CR, RD. I read amplitudes by eye from the hand-drawn traces: BD roughly 2.5x peak-to-peak (about +8 dB), LT about 2.5x. 🔴 (low precision).
- The Lemus project, which compared its model to the same service-note traces, reports "the notes' traces" give low tom accent about 5.8 dB and closed hat about 4.7 dB, while its own model produces 8 dB and 6.5 dB (flagged as known failures). https://lemusdev.org/ro-drums-909 🟡 So: published traces suggest roughly +5 to +6 dB for voice accent on LT and about +4.7 dB on CH; my own eyeball reading is higher (about +8 dB). Disagreement flagged; not resolved.
- TOTAL ACCENT knob range: the knob reads about 0 to 31 on a 5-bit scale if the `>>3` reading is right (see above). Maximum Total Accent level equals voice accent level per Lemus. Knob law (linear vs log) not found.
- Hardware parts: "ACCENT LEVEL" resistors R308/R309 (33K) appear on the schematic; not interpretable from OCR.

### 2.4 Which voices change tone, not just level 🟢 / 🟡
- Snare 🟢: Service Notes p.5: the accent voltage, gated by the trigger, drives (a) the level of the VCO-1 drum voice via ENV 3 and (b) ENV 5 which "determines the amount of high frequency noise components in the SNAPPY", i.e. accent changes brightness of the snappy as well as level.
- Service Notes p.4: the trigger/accent are "used either solely or in combination with ACCENT to reset generator(s) and to create various envelopes controlling pitch, tone color, contour, loudness" generally. So accent is not purely a gain multiplier in the analogue voices. 🟢
- BD, LT, MT, HT 🟡: Gazillion Industries says "The accent system works by sending a control voltage into the envelope circuits ... an accented hit is longer, not just louder, because the envelope capacitors charge further" (https://gazillionindustries.com/tr-909/). Replicant909 README claims accent also deepens the bass drum initial chirp (secondary, unverified): https://github.com/DanimanX/Replicant909. The scope trace for LT with accent shows a visible noise/click at the start that is smaller without accent (Service Notes p.9, 🟢 as an observation).
- Hi-hat, crash, ride (PCM) 🟡: accent goes into VCA level (block diagram "Accent" feeding the CH/OH/CR/RD level multiplier). No evidence of tone change; Gazillion: sampled voices are 6-bit PCM from ROM. Not found: explicit statement.
- Implementation suggestion 🔴: model accent as an amplitude boost plus, for BD and SD, an envelope/click/snappy-brightness boost; hats/cymbals amplitude only.

---

## 3. Shuffle and flam

### 3.1 Shuffle 🟢 (structure, scale limits) / 🟡 (exact delays)
Owner's Manual p.26.
- Hold SHUFFLE/FLAM and press main key 1-7 (only while running in step write; hold SHUFFLE/FLAM alone to see current setting).
- Available only with 16th or 32nd scale (not triplets). 16th scale: 7 options, key 1 gives no effect, "faster bounce" towards 7. 32nd scale: only four options: 1(=2), 3(=4), 5(=6), 7 - keys 1 and 2 are identical (none), 3 and 4, 5 and 6.
- Odd last step is not shuffled.

Exact delay (16th scale). Measured and reported:
- KVR post by neoxtrope (2009-08-31): sampled 1/16th rimshots at 96 kHz, "each of the six shuffle settings running at the slowest tempo". Delay of every even-numbered 1/16th: 2/96 beat (setting "1"), 4/96, 6/96, 8/96, 10/96, 12/96 (setting "6"). https://www.kvraudio.com/forum/viewtopic.php?t=261858 🟡 (fetched and confirmed). Note "six settings" = keys 2-7, because key 1 is "off" (manual), so the post's "setting 1" is key 2.
- Lemus guide (firmware-based emulator): "Every second 16th is delayed by (key number - 1) in 48ths of a beat", key 1 none, key 7 = 75 % swing; and "within 0.84 ms at all seven settings" versus real-unit recordings. https://lemusdev.org/ro-drums-909/guide and https://lemusdev.org/ro-drums-909 🟡
- These two agree exactly: delay = (key-1) x 2/96 beat = (key-1)/48 beat.

Resulting table (16th scale), my arithmetic from the above 🟡:
| Key | Delay (96-PPQN ticks) | Delay (beat) | Delay in 24-PPQN clocks | Off-beat position in the 16th pair (swing %) | Delay at 120 BPM |
|---|---|---|---|---|---|
| 1 | 0 | 0 | 0 | 50.0 | 0 |
| 2 | 2 | 1/48 | 0.5 | 54.2 | 10.4 ms |
| 3 | 4 | 2/48 | 1 | 58.3 | 20.8 ms |
| 4 | 6 | 3/48 | 1.5 | 62.5 | 31.3 ms |
| 5 | 8 | 4/48 | 2 | 66.7 | 41.7 ms |
| 6 | 10 | 5/48 | 2.5 | 70.8 | 52.1 ms |
| 7 | 12 | 6/48 | 3 | 75.0 | 62.5 ms |
(A 16th pair = 48 ticks at 96 PPQN; swing % = (24 + delay)/48.)

Disagreements to note:
- Replicant909 (a plugin) offers only six positions 50.0/54.2/58.3/62.5/66.7/70.8 %, no 75 % (https://github.com/DanimanX/Replicant909). That treats keys 1-6 as the set; manual + Lemus say 7 keys with key 7 = 75 %. Primary evidence (7 keys, "key 1 = none") favours Lemus. KVR measured only 6 non-zero settings, never key 7, so 75 % is extrapolated (🟡).
- Tempo dependence: a Gearspace poster claims real 909 shuffle timing varies with tempo as well as setting; the KVR measurement was at slowest tempo only; I found nothing measuring it at other tempos. Lemus' "fixed 1/48 beat per step" model implies tempo-proportional delay. Unresolved. (search-result snippet only: https://gearspace.com/threads/getting-the-tr-909-swing-on-the-jomox-xbase-999.902028/ - fetch blocked)
- Mod Wiggler: the CPU polls the tempo oscillator every ~2 ms (attributed to Colin Fraser), which can delay alternate 16ths by about 1 ms even with no shuffle (search summary: https://www.modwiggler.com/forum/viewtopic.php?t=135002, fetch blocked). 🔴
- Guesses in that thread that key 2 is about 52-54 % and key 3 about 56-58 % are consistent with the table.
- 32nd scale: delay scale per key not found. The manual says only 4 distinct options. A 32nd pair is 24 ticks (96 PPQN), so the 16th-scale delays (up to 12 ticks) would be too large unless scaled; either scaled by 1/2 or by pair. Not found. 🔴

Internal clock resolution: the shuffle step of 2/96 beat implies the sequencer's timebase is at least 48 PPQN (shuffle moves a hit by half a 24-PPQN clock). I did not find an authoritative statement of the internal PPQN. The firmware notes by Jacquot-SFE list "24 ppq" under "Expectations" (not confirmed) (https://github.com/Jacquot-SFE/tr-909-analysis, disassembly/globals.md). 🔴 Not found. Open question: how shuffle is applied when slaved to DIN/MIDI clock (24 PPQN) - the half-clock steps then cannot come from the incoming clock alone.

### 3.2 Flam 🟢 (mechanism) / 🟡 (intervals)
Owner's Manual p.27.
- Written for BD, SD, LT, MT, HT only. Press both keys of a voice (e.g. 1+2) while holding INSTRUMENT SELECT to enter Flam Write mode; then tap steps as in step write. External instruments: no flam (p.37).
- 8 flam intervals, selected by holding SHUFFLE/FLAM + main key 9-16 (only while running in step write); longer toward 16. Interval is per pattern (printed worksheet "FLAM: 9..16"; Lemus: CLEAR sets it to key 13).
- Realisation: the first sound of the flam is "in time for a step", the second follows; the tempo knob does not affect the interval. 🟢 (manual p.27: "The position of the Tempo Knob does not affect the interval between"). So it is a fixed time offset (ms), not tempo-proportional.
- Writing a flam over a non-flam step (or vice versa) replaces it ("new data always has priority"); can't be dubbed.
- Interval values:
  - Lemus guide: key 9 = 16-20 ms to key 16 = 44-49 ms; "constant across tempos"; the interval takes one of two values about 4 ms apart depending on how the step falls against the CPU scan; high tom always gets the longer one; grace note plays normal level, main note accent level. Validated against 40 recordings of a real unit to within 0.7 ms. https://lemusdev.org/ro-drums-909/guide, https://lemusdev.org/ro-drums-909 🟡 Per-key table: not published, only the endpoints.
  - Roland's 2018 TR-909 Software (Roland Cloud): TYPE1 = 0 ms; TYPE2-9 = 20-48 ms in 4 ms steps. This is an 8-value "new" scale, not a measurement of the hardware. https://www.rolandcloud.com/getmedia/38e821fb-17fd-4b17-95ca-04cd728fccde/TR-909-Manual-E.pdf?ext=.pdf 🟢 for the software, 🟡 as a proxy for hardware.
  - Replicant909: "1 to 8 sub-clock ticks, about 10-45 ms" (https://github.com/DanimanX/Replicant909) 🔴 (unsourced).
  - Disagreement: hardware 16-49 ms (Lemus) vs software 20-48 ms in 4 ms steps. A linear interpolation 17 ms + 4.5 ms x (key-9) hits both endpoints within the quoted tolerance: 🔴 my suggestion only.
- Double trigger: flam = two ordinary triggers (the voice is retriggered), the first at normal accent level and the second at accent level. 🟡 (Lemus)

---

## 4. Tempo, sync, trigger out, timing characteristics

### 4.1 Tempo 🟢
- Tempo knob range quarter note = 37 to 290 (Owner's Manual spec p.40 and Service Notes spec page). Lemus says 36-290, default about 120 🟡; difference of one BPM, probably calibration. Tempo knob read via CPU ADC channel 0 (disassembly notes 🟡). The MEAS/TEMPO display shows measure number, or tempo while the TEMPO button is held. No real-time knob units beyond that.

### 4.2 Sync modes 🟢
Owner's Manual p.34-36, MIDI chart.
- TEMPO MODE: SHIFT + TEMPO MODE cycles INT -> MIDI -> DIN (changed only when stopped). Power-up always INT. In MIDI or DIN mode only the external unit can start/stop.
- DIN sync in: 5-pin DIN, pin 1 Run/Stop, 2 GND, 3 Clock, 5 Continue (pin 4 unused); slave only, no sync out. Roland DIN sync is 24 pulses per quarter ("Sync24"); DIN is clock-edge triggered on the positive-going edge (Service Notes MIDI IMPLEMENTATION note *5). https://en.wikipedia.org/wiki/DIN_sync 🟡 for the 24 figure (not printed in the 909 manual).
- MIDI: sends/receives Timing Clock, Start, Continue, Stop, Song Position Pointer (SPP only in Track Play+Stop), Song Select (track number 0-7). Clock recognised only in MIDI tempo mode. (Service Notes p.15)
- Tape sync (FSK-like, pilot tone) and cartridge: out of scope.
- No SPP on tape sync (Sound On Sound).

### 4.3 Trigger out 🟢
Rim-shot trigger jack: "+14 V, 20 ms pulse" in the specification (Owner's Manual p.40, Service Notes spec page); the manual body text on p.38 says "positive 14 V, 18 ms". Disagreement 18 vs 20 ms within the same manual. Pulses at the interval of the written rim shots. Also a foot-switch jack (DP-2) for start/stop. Internal voice trigger pulses are 5 V, 2 ms (Service Notes p.4). 🟢

### 4.4 Jitter / timing characteristics 🟡
- Innerclock Systems figures quoted on Gearspace (search summary only, page blocked): max step-to-step jitter internal 214 samples (4.46 ms), DIN sync 307 samples (6.40 ms), MIDI clock 374 samples (7.79 ms). Another user test: internal, DIN and MIDI (via USAMO) all comparable, about 1-2 ms. https://gearspace.com/board/electronic-music-instruments-and-electronic-music-production/1022404-there-way-improve-tr-909-timing-jitter.html and https://gearspace.com/board/electronic-music-instruments-and-electronic-music-production/1111455-roland-tr909-jitter-test-results-internal-sequencer-din-sync-midi-clock-slaved.html (both blocked for direct fetch). Disagreement between them noted.
- Lemus: factory song over 2 min 19 s, every hit within about 2 ms of the real unit; firmware lags MIDI clock by 3.2 ms; MIDI note to sound 0.3-2.2 ms. https://lemusdev.org/ro-drums-909 🟡
- Firmware revisions: Service Notes p.13 note that on MIDI clock sync "there are glitches"; TR-909 "falls behind if STOP then CONTINUE"; ROM Ver. 2 fixes it. Robin Whittle: v4.0 fixes misreading the first MIDI Clock byte after Start (gap about 1 ms; many sources send Clock about 0.3 ms after Start). https://www.firstpr.com.au/rwi/tr-909/ 🟢/🟡
- Plugin implication 🔴: a faithful model could add tiny (about 1-2 ms) deterministic jitter and the flam two-value quantisation, but this should be optional.

---

## 5. MIDI implementation

### 5.1 Note map 🟢
Service Notes p.13-15 (MIDI KEY ASSIGNMENT; receive range 35-51, transmit 36-51); Owner's Manual p.C-3 chart.
| Voice | Receive notes | GM name at that note |
|---|---|---|
| Bass drum | 35, 36 | 35 Acoustic BD / 36 Electric BD |
| Rim shot | 37 | Side stick |
| Snare | 38, 40 | Acoustic snare / Electric snare |
| Hand clap | 39 | Hand clap |
| Low tom | 41, 43 | Low floor tom / High floor tom |
| Closed hat | 42, 44 | Closed hat / Pedal hat |
| Mid tom | 45, 47 | Low tom / Low-mid tom |
| Open hat | 46 | Open hat |
| Hi tom | 48, 50 | High-mid tom / High tom |
| Crash | 49 | Crash 1 |
| Ride | 51 | Ride 1 |
- "Two keys are for duplicating the voice with convenient key placement." The two notes are the same voice and the same sound; they are NOT the accent/normal pair. All other keys ignored.
- GM correspondence: the 909 map is the GM drum map for 35-51 with toms assigned in two groups so that low/mid/hi each have a pair; GM names from https://en.wikipedia.org/wiki/General_MIDI. For a plugin default, the receive map above is exactly right and also maps GM drum kits sensibly: low floor/high floor -> LT; low/low-mid -> MT; high-mid/high -> HT. 🟢/🟡
- Roland's 2018 software retains the same 35-51 map and adds notes 24-31 (variation select A-H), 32 start, 33 stop (Roland Cloud manual), and CC 71 = Total Accent; CC list in that manual. 🟢 (for the software)
- External-instrument mode transmits notes 36-51 on the send channel for the 16 external lanes (Owner's Manual p.37-38).

### 5.2 Velocity 🟢 / 🟡
- Receive: Note On velocity 1-127 recognised; Note On with velocity 0 and Note Off are ignored; each Note On acts as a trigger (Service Notes *7, notes at p.15). 🟢
- Transmit: velocity 64-96 "accent min-max" for the external track/sequencer data; velocity range maps with the Total Accent knob (min 64, max 96). 🟢 for the numbers, 🟡 for the interpretation as knob-dependent (Gearspace poster: only two velocities sent, accented one ranges 64-96 as the knob turns).
- Receive mapping velocity -> level: Service Notes give no table. Lemus: "the firmware's own table", 50 = sequencer normal level, 80 = sequencer accent level (🟡 emulator, uses the firmware); Sound On Sound: "full velocity response" (🟡 review). A forum post says 127 = full accent and lower velocity scale continuously, with 64 internal levels (🔴 unverified). Not found: the authoritative curve. A Quadelectra Jackbox (a clone, not the original) uses a threshold at 100 (🔴 irrelevant).
- Practical default for a plugin 🔴: continuous velocity -> accent DAC code; velocity <= 50 about normal, 80 about voice accent, up to 127 = Total-Accent-max-like (higher than 80 saturating or continuing). Provide a "Hardware-like two-level" option (threshold between 50 and 80).

### 5.3 Channels 🟢
- Receive default: omni on, poly mode at power-up (Owner's Manual p.38: "0" = omni; Service Notes: "powers up with channel 10 and OMNI mode ON"). Set receive channel by holding SHUFFLE/FLAM + main key 1-16 in Track Play (sets OMNI OFF, POLY, channel N). Transmit default 11 (set by holding LAST STEP + key; transmits Omni Off + Poly mode messages on that channel).
- Mono modes: OMNI OFF MONO is accepted but irrelevant ("TR-909 is a one voice rhythm machine").
- MIDI Thru-like behaviour: all valid MIDI IN messages are forwarded to MIDI OUT except Timing Clock and SysEx; two MIDI OUT jacks.
- Song Select selects tracks 0-7 (bank I tracks 1-4, bank II tracks 1-4); SPP only in Track Play. SysEx: bank dump (16 blocks x 512 bytes, Roland ID 41h, operation codes 51h/52h/53h/54h) - bank request/response protocol (Service Notes p.16). Specifics are probably irrelevant for the plugin.
- Notes on the MIDI chart: Note numbers 36-51 transmitted, 35-51 recognised; Pitch Bend, Aftertouch, Control Change, Program Change not used; Mode messages 124-127 recognised. 🟢

---

## 6. Individual outputs and master mix

### 6.1 Outputs 🟢
Owner's Manual p.32 and spec p.40; Service Notes spec page.
- 10 multi outs: Bass drum, Snare, Low tom, Mid tom, Hi tom, Rim shot, Hand clap, Hi-hat, Crash, Ride. Closed and open hat share the single "Hi-Hat" out (and a single hat LEVEL knob). Sound On Sound: "10 individual outputs, one for each sound... The sounds are pre-panned at the main stereo output." https://www.soundonsound.com/reviews/roland-tr909 🟡
- Plugging a Multi Out jack removes that voice from the master mix; the signal is at a level determined by its own LEVEL knob (so it is pre-master-volume) (p.32). Jacks are switched (normalling). A plugin: "Jack Auto-Cut" option (Replicant909 offers this).
- Master Out L, R/MONO; 6 Vp-p, 1 k ohm (spec). Master VOLUME knob only affects the master mix.
- Level calibration: scope traces at multi out "all knobs center" (Service Notes p.9): BD about 0.2 V/div, SD 0.5 V/div; not a spec.

### 6.2 Pan positions in the master mix 🟢 (resistors) / 🟡 (assignment of L/R)
Service Notes p.12, Multi Jack Board schematic (read from the page image): each voice has two summing resistors, one to LMIX and one to RMIX (pins 43/45 of CN-6):
| Voice | R (upper) | R (lower) | Level skew |
|---|---|---|---|
| Bass drum | R501 12K | R502 12K | centre |
| Snare | R504 12K | R505 12K | centre |
| Low tom | R507 8.2K | R508 15K | strong skew |
| Mid tom | R510 12K | R511 12K | centre |
| Hi tom | R513 15K | R514 8.2K | strong skew (opposite) |
| Rim shot | R516 12K | R517 12K | centre |
| Hand clap | R519 12K | R520 12K | centre |
| Hi-hat | R522 15K | R523 8.2K | strong skew (as hi tom) |
| Crash | R525 12K | R526 10K | slight skew |
| Ride | R528 8.2K | R529 15K | strong skew (as low tom) |
- Gain is proportional to 1/R, so for a 8.2K:15K pair the louder side is +5.3 dB above the other (about +3.3 dB / -1.9 dB relative to a 12K/12K centre voice). Crash 10K vs 12K = 1.6 dB, "slightly" panned.
- Which side is L: Lemus states "low tom and ride left; high tom, hi-hats right; crash slightly right" (https://lemusdev.org/ro-drums-909/guide, 🟡). That is consistent with the upper resistor going to LMIX and the lower to RMIX (low tom 8.2K upper, hi tom 15K upper). I could not independently trace the L/R bus wiring from the schematic image. 🟡 So: BD, SD, MT, RS, HC centre; LT and Ride left (about 5 dB L over R); HT and HH right (about 5 dB R over L); Crash slightly right (1.6 dB).
- A hard-pan is not used: both channels always carry each voice; this is amplitude-ratio panning, not constant-power.
- Master VOLUME (potentiometer EVJFDAF30B15, 100 kB) after the mix.

---

## 7. Front panel

### 7.1 Overall geometry 🟢 / 🟡
- Body 486 (W) x 105 (H) x 300 (D) mm, 4.5 kg (Owner's Manual p.40, Service Notes). Aspect of top face about 1.62:1 (486:300). The Wikimedia front photo of the unit (cheeks included) is 2284 x 1349 px = 1.69:1. Suggested UI canvas about 1.7:1 (e.g. 1360 x 800 or 1700 x 1000), plus a slim front lip. 🟡 for the suggestion.
- Photo used for measurements: https://commons.wikimedia.org/wiki/File:Roland_TR-909_(large).png (CC BY-SA 2.0). Panel drawing: Owner's Manual page "Panel Description": https://archive.org/details/synthmanual-roland-tr-909-owners-manual

### 7.2 Inventory, left to right, top to bottom 🟢
Top band: Roland logo (orange, top-left), "TR-909" large wordmark (left), "RHYTHM COMPOSER" extended lettering (right, above the voice sections).

Voice section (header bars in slate with orange caps text; thin vertical dividers between sections; each knob has a printed tick ring and a small label; two knob rows: upper row top, lower row below):
| # | Section header | Upper-row knobs | Lower-row knobs | Count |
|---|---|---|---|---|
| 1 | TOTAL ACCENT | none | knob (unlabelled, below header) | 1 |
| 2 | BASS DRUM | TUNE, LEVEL | ATTACK, DECAY | 4 |
| 3 | SNARE DRUM | TUNE, LEVEL | TONE, SNAPPY | 4 |
| 4 | LOW TOM | TUNE, LEVEL | DECAY | 3 |
| 5 | MID TOM | TUNE, LEVEL | DECAY | 3 |
| 6 | HI TOM | TUNE, LEVEL | DECAY | 3 |
| 7 | RIM SHOT / HAND CLAP | LEVEL (rim), LEVEL (clap) | none | 2 |
| 8 | HI HAT | LEVEL (single, right) | CH DECAY, OH DECAY | 3 |
| 9 | CYMBAL | LEVEL (crash), LEVEL (ride) | CRASH TUNE, RIDE TUNE | 4 |
Total voice-section knobs: Total Accent 1; BD 4; SD 4; LT 3; MT 3; HT 3; RS 1; HC 1; HH 3; Cymbals 4 = 27. Plus TEMPO and VOLUME = 29 knobs. The spec "Sound sources (and controls)" (Owner's Manual p.40) lists BD: Level, Tune, Decay, Attack; SD: Level, Tune, Tone, Snappy; Toms: Level, Tune, Decay; RS: Level; HC: Level; hi-hat: Level, Decay; crash: Level, Tune; ride: Level, Tune.) The panel has no separate CH LEVEL and OH LEVEL; one HAT LEVEL. 🟢 (panel drawing and photo)

Middle row (left to right):
1. START, STOP/CONT: two large square keys with cream caps, no LED (labels above).
2. MEAS/TEMPO: 3-digit red 7-segment window (dark-red lens).
3. TEMPO knob: large dark knob with a ring of fine tick marks, SLOW (left) to FAST (right).
4. TRACK PLAY 1-4: four small square LED buttons; orange legend bar "TRACK WRITE" (Shift function) below.
5. PATTERN PLAY 1-3 + EXT INST: four small LED buttons; orange legend bars "PATTERN WRITE" and "EXT INST".
6. TEMPO (STEP), BACK (TAP), FWD (I), AVAILABLE MEAS (II): four buttons; below them orange bars "PATTERN WRITE MODE" (covering STEP/TAP) and "BANK" (covering I/II).
7. CYCLE/GUIDE, TAPE SYNC: two buttons; orange bars "LAST MEAS", "TEMPO MODE".
8. CARTRIDGE/ENTER: one large key with a small LED window; label "TOTAL ACCENT" printed beneath (Total Accent key shares Enter).
9. VOLUME: large knob, MIN to MAX tick ring.
(Left block under the transport, 2 x 3 grid of small square keys: LAST STEP / SCALE; SHUFFLE/FLAM / CLEAR; INSTRUMENT SELECT / SHIFT. SHIFT label is white-on-orange/black reversed.)

Step section:
- Four horizontal "rhythm chart" bars (slate with white/orange tick-and-note glyphs) above the keys, each with a small LED dot on its left edge = SCALE indicator LEDs (the four scales). Glyphs: dotted/tied eighth-note glyphs on the top two bars, quarter-note glyphs on the bottom two, showing where beats fall for each scale. I could not decode which bar is which scale. 🔴
- 16 step keys (numbers 1-16 printed above), square cream/beige keycaps, each with a small dark LED slot in the top edge (red when lit; dim = normal, bright = accent).
- Below the keys: a black/slate bar with white numerals "1 2 3 4 5 6 7 8 9 0 COPY INS DEL SAVE VERIFY LOAD" and under it six outlined legend boxes "BASS DRUM" (keys 1-2), "SNARE DRUM" (3-4), "LOW TOM" (5-6), "MID TOM" (7-8), "HI TOM" (9-10), then smaller boxes "RIM SHOT" (11), "HAND CLAP" (12), "CLOSED / OPEN / CLOSED" (13-14, with OPEN centred across the boundary), "CRASH" (15), "RIDE" (16). Thin vertical rules separate groups.
- Displays/LEDs: one 3-digit 7-segment display; LEDs in each pattern/track/tempo/cycle button; 16 step LEDs; 4 scale LEDs; Enter key LED.
- Switches: the power switch location was not established (the manual only says to handle it gently; the schematic has POWER SW on the power board). Rear: MULTI OUT x10, MASTER OUT L/R, MIDI IN/OUT x2, DIN SYNC IN, TRIG OUT, FOOT SW, TAPE SAVE/LOAD, cartridge slot, power. (Owner's Manual p.6, 32-40; schematic)

Number of buttons: 16 step + 6 left block + START + STOP + 4 track + 4 pattern + 4 (tempo/back/fwd/avail) + 2 (cycle/tape sync) + Enter = 39.

### 7.3 Step-button colouring groups 🟢
- There is no colour grouping. All 16 keys share one beige keycap colour (photo sampled about #CEC7AF). Grouping is by printed legend boxes, thin vertical rules and the numeral bar. (Photo; panel drawing; Sound On Sound: "chunky beige console-style design".) This differs from the TR-808 (coloured key groups) and from the TR-8S/Boutique skins. If your brief assumed 808-style orange/yellow/white groups, that does not apply to the 909.
- Orange is used for: Roland logo, section header text, the "Shift function" legend bars (TRACK WRITE, PATTERN WRITE, EXT INST, PATTERN WRITE MODE, BANK, LAST MEAS, TEMPO MODE) and the SHIFT label, and knob pointer lines.

### 7.4 Colour palette (sampled from the Wikimedia photo; photo has a warm/cool cast) 🟡
| Element | Approx hex | Notes |
|---|---|---|
| Panel face | #E3E3DB to #E3E4E2 | warm light grey / off-white |
| Section header bars, rhythm-chart bars | #57667E to #5E687F | desaturated slate blue |
| Step key caps | #CEC7AF | beige |
| Enter key cap | #CBC6B5 | beige-grey |
| START/STOP keys | #FFFCDB (specular) to #F0EBCF | lighter cream |
| Orange (logo, labels) | #FE8308 (saturated, photo clipped); realistic approx #F26B1D to #F58220 | "Roland orange" |
| Knob caps | #2A3555 to #383F58 | very dark navy, appears near-black |
| Knob pointer / ticks | orange line / dark ticks on panel | |
| Display lens (unlit) | #900208 | dark red |
| LED lit | red-orange | not sampled |
| Side cheeks | #A09972 | olive-grey in photo |
| Wordmark TR-909 | dark slate (#3A4257 approx) | not reliably sampled |
Source colours sampled with ImageMagick from https://commons.wikimedia.org/wiki/File:Roland_TR-909_(large).png; treat as +/-10 % and re-check against a calibrated photo. Replicant909's skin hexes (chassis #2d2f34, orange #f36b21, yellow #f4b025; "Modern Obsidian" chassis #181a20, cyan #00e5ff) are design choices, not measurements: https://github.com/DanimanX/Replicant909 🔴.

### 7.5 Typography 🟡
- Wordmark "TR-909" and "RHYTHM COMPOSER": the face "Earth" (wide, extended, squarish geometric) per Fonts In Use; all other panel text in Helvetica (bold weights for header bars, regular for knob legends). https://fontsinuse.com/uses/53445/roland-tr-909-rhythm-composer
- A fan font recreating the logo: PBIO (Gregor Adams), discussed on Mod Wiggler (https://www.modwiggler.com/forum/viewtopic.php?p=1468008, blocked; known only from search summary) 🔴.
- Legends use uppercase, small cap-height, tight tracking; knob tick numbers not printed.

### 7.6 Layout proportions 🟡 (normalised from the photo)
Approximate fractions of photo width (W=2000 reference) / height (H=1181 reference):
- Roland logo y about 7 %; TR-909 wordmark y about 28 %, x 7-29 %; RHYTHM COMPOSER x 63-91 %.
- Voice header bars y about 33 %; x spans: Total Accent 7-14 %, BD 14.6-23.7 %, SD 24-33 %, LT 33.5-42.6 %, MT 43-52 %, HI 52.4-61.5 %, RS/HC 61.8-71 %, HH 71.3-80.5 %, CYM 80.8-90 %.
- Knob rows y about 39 % (upper) and 46 % (lower). Transport row y 55-65 %. Rhythm-chart bars y 67-75 %. Step keys y 77-85 %. Numeral bar y 87 %, legend boxes y 90 %.
- Step key pitch about 4.75 % of width; key size about 3.9 % wide.
Not found: a dimensioned panel drawing (mm). The Roland service parts list has panel part numbers (top panel 2221039300) but no dimensions.

### 7.7 Motifs worth keeping in a dark skin 🔴 (design recommendation)
- The slate header bars with orange all-caps labels per voice group.
- The numeral bar plus outlined legend boxes under the step keys, with thin vertical rules marking voice pairs (the main "909" signature in a dark theme).
- The four rhythm-chart bars with beat glyphs above the steps (and the SCALE LEDs at their left edge).
- Orange "Shift function" legend bars under the transport buttons.
- Large knobs with tick rings (TEMPO, VOLUME) vs small voice knobs; dark knobs with a single orange pointer.
- 3-digit red 7-segment MEAS/TEMPO display.
- Dim/bright LED semantic for normal/accent steps (brightness encodes level).
- Square cream-capped keys with a recessed LED slot; in a dark skin invert to dark caps with a faint beige edge.
- Avoid: the exact Roland logo/lettering and the name "TR-909" in marketing (trademarks); neither is needed for the UI to "read as 909". Also (user rule) do not use a coloured left-border accent for notes/callouts; use full borders or tints.

---

## Open questions
1. Internal sequencer resolution (PPQN) and how shuffle (2/96-beat steps) is realised and then handled when slaved to 24-PPQN DIN or MIDI clock. Disassembly in https://github.com/Jacquot-SFE/tr-909-analysis (disassembly/ and datasheets/chip-notes.md) would answer it; I only skimmed it.
2. Shuffle behaviour at 32nd scale (four distinct options): the per-option delay.
3. Per-key flam table (only the 16-20 ms and 44-49 ms endpoints are published), and the real-vs-fixed-ms nature at all tempos.
4. Accent: exact normal vs accent vs total-accent level in dB for each voice; the knob law; the DAC resolution (6-bit or 7-bit); whether accent changes pitch or decay on BD/toms; velocity curve for MIDI-in.
5. Whether the hi-hat/cymbal PCM voices change anything but level with accent.
6. Which of each resistor pair on the jack board goes to L or R (only inferred from Lemus).
7. Whether 909 shuffle timing depends on tempo (conflicting forum claims).
8. Authoritative colour values (needs a calibrated photo or paint codes).
9. Which scale each of the four rhythm-chart bars corresponds to.
10. Source access: Gearspace and Mod Wiggler block automated fetches (Cloudflare); their numbers here come from search-result summaries, not first-hand reading.

## Sources
Primary:
- Roland TR-909 Owner's Manual (Dec 1983), archive.org scan: https://archive.org/details/synthmanual-roland-tr-909-owners-manual (OCR: https://archive.org/stream/synthmanual-roland-tr-909-owners-manual/rolandtr-909ownersmanual_djvu.txt)
- Roland TR-909 Service Notes (15 Jun 1984): https://archive.org/details/synth_Roland_TR-909_service_notes (OCR: https://archive.org/stream/synth_Roland_TR-909_service_notes/Roland_TR-909_service_notes_djvu.txt); also https://archive.org/details/roland_TR-909_SERVICE_NOTES
- Roland TR-909 Software Rhythm Composer owner's manual (Roland Cloud): https://www.rolandcloud.com/getmedia/38e821fb-17fd-4b17-95ca-04cd728fccde/TR-909-Manual-E.pdf?ext=.pdf
- Roland TR-09 owner's manual: https://static.roland.com/assets/media/pdf/TR-09_eng03_W.pdf
- Roland TR-909 Story: https://www.roland.com/global/promos/roland_tr-909/
Secondary:
- Lemus ro-drums-909 guide and page (firmware-based emulation, measured against a real unit): https://lemusdev.org/ro-drums-909/guide , https://lemusdev.org/ro-drums-909
- KVR forum, neoxtrope, measured shuffle: https://www.kvraudio.com/forum/viewtopic.php?t=261858
- Jacquot-SFE TR-909 firmware reverse engineering: https://github.com/Jacquot-SFE/tr-909-analysis
- Robin Whittle TR-909 firmware page: https://www.firstpr.com.au/rwi/tr-909/
- Replicant909 plugin README: https://github.com/DanimanX/Replicant909
- Sound On Sound review: https://www.soundonsound.com/reviews/roland-tr909
- Wikipedia: https://en.wikipedia.org/wiki/Roland_TR-909 , https://en.wikipedia.org/wiki/DIN_sync , https://en.wikipedia.org/wiki/General_MIDI
- Gazillion Industries: https://gazillionindustries.com/tr-909/
- Fonts In Use: https://fontsinuse.com/uses/53445/roland-tr-909-rhythm-composer
- Aulart: https://www.aulart.com/blog/create-a-detroit-techno-pattern-with-the-tr-909/
- Photo: https://commons.wikimedia.org/wiki/File:Roland_TR-909_(large).png
- Via search-result summaries only (direct fetch blocked): Gearspace threads https://gearspace.com/threads/getting-the-tr-909-swing-on-the-jomox-xbase-999.902028/ , https://gearspace.com/board/electronic-music-instruments-and-electronic-music-production/1022404-there-way-improve-tr-909-timing-jitter.html , https://gearspace.com/board/electronic-music-instruments-and-electronic-music-production/1111455-roland-tr909-jitter-test-results-internal-sequencer-din-sync-midi-clock-slaved.html , https://gearspace.com/threads/tr-909-experts-bassdrum-via-midi-velocity-behaviour.1275543/ ; Mod Wiggler https://www.modwiggler.com/forum/viewtopic.php?t=135002
