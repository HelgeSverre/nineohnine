# 03 — TR-909 sample voices: hi-hats (CH/OH), crash, ride

Scope: the TR-909's three ROM-based voices, from trigger to output jack, at the level needed to emulate the playback hardware in a plugin. The analog voices, the sequencer/firmware and existing emulations are covered in the other reports. The firmware is touched here only where it sets hat/cymbal accent codes.

Confidence markers:
- 🟢 Primary source: I read it myself on the Roland service-notes schematic, the service-notes text or a component datasheet. Also used for measurements of real units; each such measurement names who took it.
- 🟡 Secondary or derived: from someone else's analysis, or my own calculation from 🟢 component values.
- 🔴 Guess or unverified.

Notation:
- "SN" = Roland TR-909 Service Notes, 1st ed., 15 Jun 1984 ([archive.org scan](https://archive.org/details/synth_Roland_TR-909_service_notes), [OCR text](https://archive.org/stream/synth_Roland_TR-909_service_notes/Roland_TR-909_service_notes_djvu.txt), [PDF](https://archive.org/download/synth_Roland_TR-909_service_notes/Roland_TR-909_service_notes.pdf)).
- SN p.11 is the voicing-board schematic (VG 73133090). I read it from the 400 dpi scan in the PDF; the hat/cymbal circuits are at grid rows A–F, columns 4–26.
- "Lemus" = the AGPL-3.0 [lemus-dev/lemus](https://github.com/lemus-dev/lemus) TR-909 emulator docs. They are the most detailed public analysis of this subsystem and include measurements of real units: AudioRealism's 96 kHz sample pack ("AR") and Rob Roy's 1995 samples ("RR").
- **Lemus is AGPL. Use its numbers and reasoning as references only; do not copy its code.**

---

## 1. Overview

### 1.1 Signal chain

The same topology is used three times (SN p.5: *"Circuit configurations and operations of these voices are basically the same. The following description takes Hi-Hat as a representative."*) 🟢

```
TRIG (5 V, 2 ms) --C/R differentiator (100p/100k)--> reset counters + timing FFs
                                     |
4011UB 2-gate RC astable --> 4013 ÷2 "TIMING GEN" --> 4040 + ½4520 address counter (15 bit + stop bit)
   (HH: fixed R/C;                                       |                \
    CY: TUNE pot)                                        |                 (CY only) counter bits 9-14
                                                         v                  --> RM0621 6-bit DAC --> R --> op-amp servo
                                    HN61256P 32Kx8 mask ROM (6 of 8 data bits used)                    + 2SA798 PNP pair
                                                         |                                             (accent + mute on its
                                                         v                                              base) --> VCA base current
                                    4174 hex latch --> RM0621 binary-weighted 6-bit DAC                              |
                                                         |                                                           v
                                    10 uF coupling --> 22 Ω shunt --> single (S) NPN "voltage-controlled potentiometer"
                                                                         --> op-amp I→V (47 k)
                                                                         --> 2 × Sallen-Key LPF ≈ 4th-order Butterworth @ 26.8 kHz
                                                                         --> coupling C --> LEVEL amp (22 k in, 50 k(B) feedback)
                                                                         --> multi-jack board RC (1 k / 10 nF) --> MULTI OUT / mix bus
(HH only: the envelope is an analog RC decay on C135 [CH/OH DECAY], not an address DAC)
```

### 1.2 Key numbers

| Quantity | HH (CH/OH) | Crash | Ride | Conf. |
|---|---|---|---|---|
| ROM | HN61256P-PC43, IC69 | HN61256P-PC42, IC62 | HN61256P-PC44, IC54 | 🟢 SN parts list, p.11 |
| Samples played | OH 24 576 / CH 8 192 | 32 768 | 32 768 | 🟢 SN p.5 + p.11 logic |
| Bits used | 6 of 8 | 6 of 8 | 6 of 8 | 🟢 SN p.11 |
| Sample clock | fixed, ≈31.57 kHz measured ("about 60 kHz ÷ 2" in SN) | TUNE: ≈28.1 → 36.7 → 53.8 kHz | TUNE: ≈28.1 → 36.8 → 56.1 kHz | 🟢 SN text + measurements (Lemus) |
| Playback length | OH 778 ms, CH 259 ms | 1.17 s (TUNE min) … 0.61 s (max) | 1.17 … 0.58 s | 🟡 calc from the above |
| Envelope | analog RC: τ_OH 69–183 ms, τ_CH 8.7–69 ms (calc) | address-DAC linear ramp, 64 steps of 512 samples | same, lower current | 🟢 parts, 🟡 calc, 🟢 measured |
| Reconstruction LPF | 25.9 kHz Q 0.548 + 27.7 kHz Q 1.316 | same | same | 🟢 parts, 🟡 calc |
| Level stage | gain 0…2.27, linear pot | same | same | 🟢 parts, 🟡 calc |
| HPF at level stage | 0.72 Hz (early) / **723 Hz from SN 415300** | 0.72 Hz | 0.72 Hz | 🟢 SN p.7, p.11 |

---

## 2. ROM data

### 2.1 Chips 🟢

- **Three ROMs.** The SN parts list ([OCR](https://archive.org/stream/synth_Roland_TR-909_service_notes/Roland_TR-909_service_notes_djvu.txt), PDF p.2) gives:
  - `15179633 HN61256P-PC42 CMOS MASK ROM Crash`
  - `15179634 HN61256P-PC43 CMOS MASK ROM Hi-hat`
  - `15179635 HN61256P-PC44 CMOS MASK ROM Ride`
- On the schematic (SN p.11) they are IC62 (crash, "C42"), IC69 (hi-hat, "C43") and IC54 (ride, "C44").
- **HN61256P**, from the Hitachi IC Memories Data Book 1985, printed p.226 ([bitsavers PDF](https://bitsavers.trailing-edge.com/components/hitachi/_dataBooks/1985_M11_Hitachi_IC_Memories_Data_Book.pdf), PDF page 227):
  - "32768 x 8-bit or 65536 x 4-bit CMOS Mask Programmable ROM".
  - Address access 3.5 µs max; read cycle 4.0 µs min.
  - **The address is latched on a clocked CE.** CS and CE active levels are mask options.
- **HN61256P pinout** (datasheet "PIN ARRANGEMENT"; it differs from a 27256):

  | Pin | Function |
  |---|---|
  | 1 | NC (A15 in ×4 mode) |
  | 2 | A13 |
  | 3–10 | A7, A6, A5, A4, A3, A2, A1, A0 |
  | 11–13 | D0–D2 |
  | 14 | Vss |
  | 15–19 | D3–D7 |
  | 20 | A11 |
  | 21 | A10 |
  | 22 | CE |
  | 23 | A12 |
  | 24 | A9 |
  | 25 | A8 |
  | 26 | CS |
  | 27 | A14 |
  | 28 | Vcc |

- **CE polarity.** Colin Fraser, who cloned the circuit with 27256s, says the hi-hat ROM's pin 22 (CE) is **active HIGH**, while the crash and ride ROMs' CE is active LOW ([909cyms.htm, archived](http://web.archive.org/web/20020301114251/http://www.colinfraser.com:80/tr909/909cyms.htm)).
  - The schematic agrees: the HH CE is driven from IC73b **Q** (pin 13), the cymbal CEs from IC60a **/Q** and IC56a **/Q** (pin 2). 🟢
- **Pins 20/26.** Fraser writes that "pins 20 & 26 need to be swapped. On the Roland ROMs, pin 20 is a Chip Select line, and pin 26 an address line."
  - That contradicts the datasheet (20 = A11, 26 = CS) and the schematic (pin 26 labelled CS). Fraser is evidently describing the swap needed when a 27256 replaces the mask ROM (27256: 20 = /CE, 26 = A13). 🟡

### 2.2 Data width, which bits are used, encoding

- 🟢 **Only six data outputs are wired.** On all three ROMs, pins 11, 12, 13, 15, 16, 17 (D0–D5) go to the 4174 hex latch inputs 14, 13, 11, 6, 4, 3. Pins 18/19 (D6/D7) are not connected. (SN p.11: IC69→IC68, IC62→IC63, IC54→IC53.)
- 🟢 **Linear DAC, no companding.** The latch outputs drive an **RM0621** array, drawn on SN p.11 as *"R, 2R, 4R, 8R, 16R, 32R, R = 5K"*. That is a binary-weighted 5 k…160 k ladder into one node.
- 🟡 **Order of the six bits.** Which ROM data pin gets which weight depends on the RM0621's internal pin order, which the schematic does not show.
  - Lemus infers D2=32, D3=16, D1=8, D4=4, D0=2, D5=1 on the raw chip, assuming the drawn order equals weight order ([research.md §B.2.2](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/research.md)). Unverified; no raw chip dump is public.
  - Fraser: *"I only had to work out which bits were which on the data lines"* ([909cyms](http://web.archive.org/web/20020301114251/http://www.colinfraser.com:80/tr909/909cyms.htm)).
- 🟡 **Byte format of the public images** (the MAME `tr909` set, Colin Fraser's WAVs and the 9090 HEX files; Lemus reports them byte-identical):
  - 6-bit code = `byte >> 2`, MSB in bit 7.
  - **Offset binary, 0x80 (code 32) is the zero level.**
  - Bits 1..0 are 0 in the crash and ride images. In the HH image they are non-zero only in 0x3FC1–0x5FBA, the quiet OH tail. They look like extra LSBs, presumably from the chip's unconnected D6/D7 outputs. The hardware ignores them, so **use `byte >> 2`**. ([Lemus research.md §B.3](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/research.md))
  - Fraser: *"Each sample is shifted by two bits to occupy eight bits (unsigned), so the lowest 2 bits are not used"* ([my909.htm](http://www.colinfraser.com/tr909/my909.htm)).
- 🟢/🟡 **"Compression" means the stored envelope is flattened, not companded.**
  - SN p.5: *"the Hi-Hat sounds have been compressed before being digitalized and Pulse Code Modulated (PCM) in order to have greater S/N ratio and higher digital resolution."*
  - SN p.5 on the crash: *"Before being stored into the ROM, the envelope of CRASH is changed with the following compensation measure taken into consideration."*
  - Hoshiai (designer): *"No EQ or compression was applied but the amplitude was processed on a computer after digitization"* ([Attack Magazine 2024](https://www.attackmagazine.com/features/interview/atsushi-hoshiai-the-man-behind-the-tr-909/)).
  - So the stored amplitude was normalised to use the 6 bits fully, and the analog VCA restores the decay. Fraser: *"heavily compressed to make maximum use of the bits, and the original envelope is then restored by the vcas"* ([my909](http://www.colinfraser.com/tr909/my909.htm)).
  - Lemus measured the stored crash/ride block RMS falling only ≈9 dB across the whole ROM (🟡).
- Sample ranges in the images: HH −32…+31, crash −29…+28, ride −27…+28 codes (🟡, Lemus).
- **Original recording rate and bit depth of Roland's master: not found.**
  - Hoshiai's chain: Sony C-38 microphone, Pioneer reel-to-reel, an in-house A/D, editing on a CP/M-80 computer ([Attack Magazine](https://www.attackmagazine.com/features/interview/atsushi-hoshiai-the-man-behind-the-tr-909/); [Roland Articles 2020](https://articles.roland.com/atsushi-hoshiai-tr-909/): *"He sampled the hi-hats at 6-bit"*).
  - Cymbals: hi-hat = 14″ Paiste Sound Edge top with 14″ A. Zildjian New Beat bottom; crash and ride = **one** Paiste 18″ Thin Crash, struck on the edge (crash) and on the bow (ride) ([Attack Magazine](https://www.attackmagazine.com/features/interview/atsushi-hoshiai-the-man-behind-the-tr-909/)).

### 2.3 Address scrambling on the PCB 🟢 (read from SN p.11 + datasheet)

The counter bits do not go to the ROM's A0..A14 in order. Fraser: *"The address and data lines on the Roland ROMs are also jumbled up, presumably to simplify PCB routing."*

| Counter bit | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| HH + crash: ROM pin | 10 | 9 | 20 | 21 | 23 | 24 | 7 | 6 | 8 | 5 | 4 | 25 | 3 | 27 | 2 | 26 (CS)¹ |
| HH + crash: chip addr | A0 | A1 | A11 | A10 | A12 | A9 | A3 | A4 | A2 | A5 | A6 | A8 | A7 | A14 | A13 | CS |
| Ride: ROM pin | 8 | 20 | 9 | 10 | 21 | 7 | 6 | 23 | 25 | 2 | 24 | 4 | 5 | 3 | 27 | 26 (CS) |
| Ride: chip addr | A2 | A11 | A1 | A0 | A10 | A3 | A4 | A12 | A8 | A13 | A9 | A6 | A5 | A7 | A14 | CS |

¹ The HH has no bit-15 path: its CS (pin 26) is driven by RUN/STOP, and counter bits 13/14 are diode-ORed with CLOSED (§2.4).

- Counter chips:
  - HH: IC71 4040 (bits 0–11) → IC70 4520 half B, clocked on EN by Q12 (bits 12–14).
  - Crash: IC61 4040 (bits 0–11) → IC58a 4520 (bits 12–15).
  - **Ride, the other way round:** IC58b 4520 (bits 0–3) → its Q4 clocks IC55 4040 (bits 4–15).
  - These assignments agree with Lemus's [cymbals.md §3](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/cymbals.md). Its older research.md says the ride uses the same pin sequence as the crash; that is wrong.
- **Consequence:** a raw chip dump read through a plain HN61256→27256 pin-function adapter would be in chip-address order and need the per-chip permutation above (and the data-bit permutation) to become playback order.
  - 🟡 The public images are already in playback order. Fraser captured them in-circuit, and Lemus reports that every one of the 105 address-bit transpositions makes the spectrum whiter than file order ([research.md §B.2.2](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/research.md)).
  - The MAME driver loads them flat with no descramble ([roland_tr909.cpp](https://github.com/mamedev/mame/blob/master/src/mame/roland/roland_tr909.cpp)).

### 2.4 Hi-hat ROM layout: open and closed are separate regions 🟢

SN p.5:

> *"a logic (D196 — 199 OR gates) places ROM beginning and end at different locations according to H or L of the CLOSED/OPEN as shown in the table. IC72a turns its output to L (stop) when the counter increments to: 110 0000 0000 0000.... in OPEN mode; 010 0000 0000 0000 .... in CLOSED mode"*
>
> ADDRESS TABLE: *"OPEN HI-HAT 000 0000 0000 0000 ↓ COMMON ADDRESS 110 0000 0000 0000 ↓ 111 1111 1111 1111 CLOSED HI-HAT"*

The logic, as I read it on SN p.11:
- D199 ORs counter bit 13 (IC70 pin 12) with CLOSED onto ROM pin 27 (A14). D198 ORs bit 14 (pin 13) with CLOSED onto ROM pin 2 (A13).
- D196/D197 carry CLOSED; R486/R487 10 k are the pull-downs.
- NAND IC72a takes bit 13 and the (bit 14 OR CLOSED) line.
- So RUN/STOP goes low when `bit13 ∧ (bit14 ∨ CLOSED)`.

| Mode | Counter runs | ROM region read (playback order) | Samples |
|---|---|---|---|
| OPEN | 0x0000 → stops at 0x6000 | 0x0000–0x5FFF | 24 576 |
| CLOSED | 0x0000 → stops at 0x2000, bits 13/14 forced high | 0x6000–0x7FFF | 8 192 |

- **The closed hat is not a truncated open hat.** It is a separate 8 K region with its own onset, played with a shorter envelope.
  - Contents of the public image (🟡, Lemus): the OH data ends at 0x5FBA. The CH region starts with **65 samples of 0x80** (0x6000–0x6040, 2.06 ms), and its last non-zero sample is 0x7C79.
- 🟡 **Disputed: the CH region's 65-sample lead-in.** It is unclear whether this silence is real hardware behaviour or an offset in the public capture.
  - Lemus's early analysis took it as real: the silence lines up with the 2 ms envelope hold, so the CH sound would start when the decay begins.
  - Their later comparison with recordings (OH cut by CH, AR and RR units) found the CH sound starting right at the trigger. So they now read the CH region from 0x6041 ([hh.md §2](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/hh.md)).
  - **Make this a parameter** (`chLeadSamples` = 0 or 65) until a raw dump or scope capture settles it.
- Crash and ride play all 32 768 samples. Data ends at 0x7EA2 (crash) and 0x7FBD (ride), then 0x80 (🟡 Lemus).

### 2.5 Loop behaviour 🟢

None. Every voice is one-shot.
- The HH stops at 0x6000 (open) or 0x2000 (closed).
- The cymbals stop when counter bit 15 rises at 0x8000. Bit 15 drives ROM CS (pin 26) and the RUN/STOP gate (crash IC59d, ride IC57a).
- Stopping does three things: it gates the oscillator off, deselects the ROM, and mutes the VCA through a 2.2 k resistor into the PNP pair's base network (HH R488, crash R427, ride R437). See §5.3.

### 2.6 Identifying user-supplied images

From the [MAME driver](https://github.com/mamedev/mame/blob/master/src/mame/roland/roland_tr909.cpp), each 0x8000 bytes:

| File | CRC | SHA1 |
|---|---|---|
| `hn61256p__c43.ic69` (hi-hat) | 2aaae11b | 22a34d603e78673bb096f5e56a8971afe14d8fee |
| `hn61256p__c42.ic62` (crash) | dc61cf1a | bc730107b0c391f4879c9777a3e85f3e57f3aad6 |
| `hn61256p__c44.ic54` (ride) | 01a9b435 | daa54c58c7e3ae3398f125568537ec82d5bd1dfd |

MAME itself marks the machine `MACHINE_NOT_WORKING | MACHINE_NO_SOUND`.

---

## 3. Playback clocking

### 3.1 Circuit 🟢 (SN p.5, p.11)

- **Trigger and reset.** The CPU latches TRIG into IC1/IC10. SN p.5: *"appears as 5V positive going pulse on the correct output pin for 2ms"*. A 100 pF / 100 k differentiator turns the TRIG edge into a ≈10 µs reset:
  - HH: C159/R491
  - Crash: C50/R189
  - Ride: 100P/R188
  - The reset clears the 4040, the 4520 half and the two 4013 timing flip-flops.
- **Oscillator.** A two-gate RC astable in a TC4011UBP (unbuffered NAND), gated by RUN.
  - **HH:** IC72c/d with **R492 12K**, **R493 33K** (series input resistor), **C160 470P "polystyrene"** (circled S). No tune control.
  - **Crash:** IC59c/b with **VR25 10K(B) TUNE as a rheostat + R443 6.8K**, **C131 470P**, input resistor **R442 33K, changed to 10K from SN 392600** (annotated on p.11, not in the p.7 change list).
  - **Ride:** IC57b/c with **VR27 10K(B) + R441 6.8K**, **C130 470P**, **R440 33K→10K** (same serial).
  - The 4011 must be the unbuffered type. The 9090 guide and RE-909 guide both insist on it ([RE-909 voiceboard guide](https://shop.re-303.com/files/files/RE-909_build_guide_part3_voiceboard_EN.pdf): *"the 4011 ICs must be unbuffered type! For example CD4011UBE!"*).
- **Timing generator.** Two 4013 toggle flip-flops on opposite oscillator phases (HH IC73a/b, crash IC60a/b, ride IC56a/b) give two f_osc/2 square waves in quadrature:
  - one clocks the 4040 (counts on its falling edge);
  - one drives the ROM's clocked CE;
  - a NAND of both clocks the 4174 latch.
  - So **sample rate = f_osc / 2**. SN p.5 (HH): *"starts oscillation and outputs about 60kHz, which is divided by two and shaped up by IC73 flip-flop (TIMING GEN), clocking the address counters."*
- **Gated restart** (🟡 Lemus [hh.md §2](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/hh.md)). The oscillator is stopped while idle and restarts from the trigger, so a hit from idle always starts at the same clock phase. The first sample is latched about 1.5 clock periods (≈24 µs) after the trigger. On a retrigger while the voice is running, the oscillator keeps its phase.

### 3.2 Pitch is changed by the clock, not by resampling 🟢

- TUNE changes only the astable's timing resistance. The counter still steps through every address, so pitch and duration scale together. Fraser: *"The cymbal Tune knobs change the rate at which the recording is read out"* ([my909](http://www.colinfraser.com/tr909/my909.htm)).
- The cymbal envelope is driven by the address counter (§5.2), so it always spans the whole sample at any TUNE. SOS: Roland *"made the decay rate of the AR envelope dependent upon the progress of the address counter"* ([Practical Cymbal Synthesis](https://www.soundonsound.com/techniques/practical-cymbal-synthesis)).
- **Hats have no tune on the original.** Panel controls are LEVEL, CH DECAY and OH DECAY only (SN p.11; potentiometer list p.2). Known mods:
  - Fraser replaces R492 with 6k9 + a 22 k linear pot ([909mods](http://web.archive.org/web/20020207075617/http://www.colinfraser.com:80/tr909/909mods/909mods.htm)).
  - Whittle gets *"from about 0.43 to about 1.7 of the original frequency"* ([TR-909 Sound Mods](https://www.firstpr.com.au/rwi/tr-909/TR-909-Sound-Mods.pdf)).

### 3.3 Rates

Do **not** use the textbook astable formula. 1/(2.2·R·C) with R492/C160 predicts a 40.3 kHz sample clock; the units run at 31.57 kHz. 🟡

**Hi-hat (fixed):**
- 🟢 Lemus measured 31 570–31 580 Hz on AR and 31 560–31 580 Hz on RR, by cross-correlating ROM data with recordings.
- 🟢 Other units: 31 187 Hz (scherer's), 30 590 Hz (Regebro's).
- 🟡 Roland's own TR-909 plugin runs it at 32 850 Hz (+68 cents).
- Sources: [hh.md §10, §14](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/hh.md); [research.md §B.4](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/research.md).
- So **f_s ≈ 31.57 kHz, with about 3 % unit-to-unit spread.** It agrees with SN's "about 60 kHz ÷ 2".

**Crash/ride vs TUNE** 🟢 (measured by Lemus on AR, Hz; [research.md §B.4](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/research.md)):

| TUNE | 0 % | 10 | 20 | 30 | 40 | 50 | 60 | 70 | 80 | 90 | 100 % |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Crash | 28 060 | 28 375 | 30 135 | 32 370 | 34 275 | 36 680 | 38 980 | 42 075 | 46 610 | 51 945 | 53 835 |
| Ride | 28 065 | 28 585 | 30 090 | 32 395 | 35 000 | 36 830 | 39 820 | 43 830 | 48 185 | 54 435 | 56 110 |

- RR unit: crash 27 620 (dial 0) … 55 780 (dial 10); ride 26 750 … 55 480.
- 🟡 Roland plugin crash: 26 661 / 35 267 / 51 882 Hz at 0 / 0.5 / 1.
- 🟡 **Shape of the law.** The period is nearly linear in rotation, T_s ≈ 35.6 µs − 17.1 µs·x (AR crash). There is a dead zone of ≈7–10 % at each end of the pot. The span is ≈1.92–2.0×, against a nominal (6.8k+10k)/6.8k = 2.47×.
- 🟡 Lemus could only reproduce the rates by fitting the gates' drive and a gate-drain capacitance ([cymbals.md §2, §15](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/cymbals.md)). **Use a measured lookup table, not a circuit-derived formula.**
- 🟡 Musically, the fixed HH clock equals cymbal TUNE ≈ 26 %, and TUNE centre plays the cymbal data ≈ 2.6 semitones faster than the hat rate.
- Early units (R442/R440 = 33 k, before SN 392600): **rates not measured.** Lemus's simulation puts them 0.4–1.1 % slower (🔴).

### 3.4 What variable-clock ZOH playback means for the sound 🟡

- The DAC output is a zero-order-hold staircase at f_s. Its spectrum is the stored baseband (0…f_s/2) plus images around k·f_s ± f, weighted by |sinc(f/f_s)|.
- Because the clock itself moves, **the images move with the pitch**. A fixed-rate resampler would keep its images fixed instead.
- At f_s = 31.57 kHz the first image band (15.8–31.6 kHz) is **not** removed: the analog LPF corner is ≈26.8 kHz (§4.3).
- Lemus ([research.md §B.2.3](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/research.md)): *"Images up to ≈27 kHz pass, and part of the hats' top-end 'sizzle' is aliasing image energy."*
- At low cymbal TUNE (28 kHz) the images reach down to 14 kHz, which is audible "grit". At TUNE max (≈55 kHz) they sit above 27 kHz and are mostly filtered out.
- 6-bit quantisation noise (≈38 dB SNR re full-scale sine) rides on the flattened stored envelope. The VCA then scales it, so **the grain decays with the sound** instead of forming a fixed noise floor.
- A 2009 Gearspace claim of a "≈60 kHz sampling frequency … mirror image starts at ≈31 kHz" ([thread](https://gearspace.com/board/electronic-music-instruments-and-electronic-music-production/438818-analog-909-hi-hats.html)) misread the image structure. The clock is 31.6 kHz. Fraser's "32 kHz" is 1.4 % high.

---

## 4. DAC and reconstruction

### 4.1 DAC 🟢 (SN p.11)

- **6-bit binary-weighted resistor DAC.** No R-2R ladder and no DAC IC: a 4174 CMOS latch (HD14174BP) drives an **RM0621** array (R…32R, R = 5 k) into one node.
  - HH: IC68 → RA9
  - Crash: IC63 → RA10
  - Ride: IC53 → RA12
- 🟡 Calculated: the open-circuit output is 5 V · code/63 and the Thevenin resistance is 2.54 kΩ.
- 🟡 Lemus models the latch's output resistance at ≈450 Ω. That makes the DAC slightly non-monotonic: code 32 lands ≈2.4 % under code 31. Lemus says it shows in the OH decay measured on AR ([hh.md §3, §10](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/hh.md)). Model the DAC as a 64-entry lookup table so this can be calibrated.
- **AC coupling.** The DAC node goes through **10 µF/16 V** into a **22 Ω** shunt to ground:
  - HH: C157 / R482
  - Crash: C127 / R431
  - Ride: C128 / R438
  - 🟡 That is a ≈6.2 Hz high-pass, and it turns the DAC into a small current source: about ±21 mV across the 22 Ω at full scale (±18 mV for the HH data).

### 4.2 VCA ("voltage controlled potentiometer") 🟢 topology, 🟡 behaviour

- **Topology** 🟢. A single NPN marked with a circled **(S)** (HH **Q85**, crash **Q71**, ride **Q69**):
  - collector on the 22 Ω node;
  - emitter at the virtual ground of an M5218L op-amp I→V stage with a **47 K** feedback resistor (HH R483/IC67b, crash R425/IC51b, ride R424/IC51a);
  - base fed by the envelope/accent current.
  - SN p.5: Q71 *"is configured as a voltage controlled potentiometer"*.
  - The default transistors are 2SC2603-F (NPN) and 2SA1115-F (PNP). The parts list gives no separate number for the (S) parts.
  - 🟡 Lemus argues that (S) = selected for reverse β (the VCA gain), as in Roland's JX-3P and MKS-30 notes ([s-transistors.md](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/s-transistors.md)).
- **Behaviour** 🟡. The transistor is saturated with V_CE of only a few tens of mV, so it acts as a conductance proportional to its base current. Ebers-Moll:

  **I_out ≈ β_R · I_B · (exp(V_CE/V_T) − 1)**

  - Gain is linear in I_B.
  - The signal goes through a **static exponential nonlinearity**. At ±18–21 mV (V/V_T ≈ 0.7–0.8) this gives clear even-order distortion and asymmetry.
  - 🟢 Lemus measured positive/negative peak ratios of **1.23–1.65 on the AR unit**, against 1.0–1.25 for the ROM data through a linear chain ([hh.md §10](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/hh.md)).
  - The exponential also rectifies a small envelope-following low-frequency pedestal. Early-revision hi-hats pass it (C134 = 10 µF) and late ones remove it (§4.4). (🟡 Lemus §10)
- β_R sets the absolute level only, and it varies per unit.

### 4.3 Reconstruction low-pass 🟢 parts, 🟡 analysis

After the I→V stage, the same part values in all three voices: **two unity-gain Sallen-Key low-passes**, each buffered by an emitter follower with a 10 k pull-down to −15 V.

| Stage | R | C (bootstrap to follower emitter) | C (to ground) | Follower | f0 (calc) | Q (calc) |
|---|---|---|---|---|---|---|
| SK1 | 5.6 k + 5.6 k (HH R480/R475, CR R456/R457, RD R462/R463) | 1200 pF (C148 / C136 / C144) | 1000 pF (C149 / C137 / C145) | Q80 / Q75 / Q77 | **25.9 kHz** | **0.548** |
| SK2 | 5.6 k + 5.6 k (R477/R479, R459/R461, R465/R467) | 2700 pF (C150 / C138 / C146) | 390 pF (C151 / C139 / C147) | Q81 / Q76 / Q78 | **27.7 kHz** | **1.316** |

- Together these are a **≈4th-order Butterworth at ≈26.8 kHz** (Butterworth Qs are 0.541 and 1.307).
- This is a reconstruction filter tuned for the *top* of the cymbal clock range. **It leaves the HH first image band mostly intact.**
- There is no other anti-imaging stage.

### 4.4 Level stage, DC handling, jack board 🟢

- **Level stage.** Coupling capacitor → **22 K** → inverting op-amp, with a **50 K(B) pot as a feedback rheostat**:

  | Voice | Coupling C | Input R | Op-amp | Pot |
  |---|---|---|---|---|
  | HH | C134 | R444 | IC65b | VR22 |
  | Crash | C132 10 µ/16 | R445 | IC65a | VR24 |
  | Ride | C133 10 µ/16 (per Lemus) | R446 22 K (per Lemus) | IC64a | VR26 |

  - 🟡 Gain = −VR/22 k = **0 … 2.27 (+7.1 dB max), linear in rotation, 0 = mute.**
- **Revision change on the HH coupling capacitor.** SN p.7, from serial **415300**: *"HI-HAT Capacitor C134. From 10uF to 0.01uF. For rolling off unnecessary lower frequencies."* p.11 annotates C134 "SN 415300-UP 0.01".
  - 🟡 With 22 k into a virtual ground: **0.72 Hz (early) → 723 Hz (late) first-order high-pass.** This is the most audible revision difference in this subsystem.
  - 🟢 Lemus found the AR unit to be late (−10 dB at 200 Hz) and the RR unit early (flat to 200 Hz).
- **DC handling.** Two DC blocks: the 10 µF DAC coupling (≈6 Hz) and the level-stage coupling capacitor (C134/C132/C133). The multi-jack 0.01 µF capacitors are shunts to ground (a low-pass), not DC blocks. No DC servo.
- **Multi-jack board JK-1** (SN p.12). Each voice gets a 1 k series resistor and 0.01 µF to ground, then the jack's normalling contact, then two mix resistors into the L/R mix virtual grounds:

  | Voice | Series R | Shunt C | Mix resistors |
  |---|---|---|---|
  | HH | R521 1K | C508 .01 | R522 15K, R523 8.2K |
  | Crash | R524 1K | C509 .01 | R525 12K, R526 10K |
  | Ride | R527 1K | C510 .01 | R528 8.2K, R529 15K |

  - The capacitors were fitted from SN 415300 (*"SN 415300-UP C500-512"*).
  - I could not read from my crop which resistor of each pair feeds L and which feeds R.
  - 🟡 Calculated corners:
    - plug in a MULTI OUT: 15.9 kHz (the voice also drops out of the mix);
    - no plug, loaded by the mix resistors (≈5.3 kΩ): ≈18.9 kHz, with ≈−1.5 dB of flat loss.
- 🟢 Lemus: both reference units lose 3–5 dB at 15–20 kHz, consistent with the jack RC plus the 4-pole LPF.

---

## 5. Envelopes, accent, mute and choke

### 5.1 Hi-hat envelope: analog RC on C135

**Circuit** 🟢 (SN p.11 grid B 5–8; p.5 text):

- **R453 220K** feeds the envelope current from C135's node into **IC67a**'s summing node. IC67a's (+) input is at +5 V.
  - On p.11 the "bar with dot" supply symbol is +5 V. Lemus confirmed this from the e-licktronic Nava netlist.
- **IC67a** (C156 1000P across it) drives, through **R484 2.2K**, the common emitters of **Q84 2SA798**, a matched dual PNP. The reference transistor's collector returns to IC67a's summing node.
  - So the reference collector current is servoed to **I_env = (5 V − V_C135)/220 k**.
  - The output transistor's collector feeds Q85's base through **R485 10K**.
- **Q74** (base from TRIG via R454 22K, R455 10K to ground) **discharges C135 1 µ/50 to 0 V while TRIG is high (2 ms).** During that time the VCA sits at full gain: a 2 ms "hold".
- After the trigger, C135 charges toward +5 V, so I_env decays exponentially to zero. Charging paths:
  - **R452 100K + VR23 1M(A) "OH DECAY"** from +5 V: always connected.
  - **R451 10K + VR21 100K(B) "CH DECAY"**: through **Q73** (PNP switch, R450 10K / R449 22K), turned on by **Q72** (R447 22K, R448 10K from CLOSED/OPEN) when CLOSED is high.
  - SN p.5: *"A high CLOSED/OPEN on Q72 base removes a positive voltage from its collector which in turn allows Q73 to charge DECAY capacitor C135 through R451 and VR21. Since this charging path is 1/tenth the total resistance of R452 and VR23, the charging rate of C135 depends on VR21 setting. OPEN..... With low CLOSED/OPEN, CH charging path is disconnected from the DC supply source at Q73 [and the] OH path becomes conductive."*
  - **R453 itself also charges C135**: its far end is held at +5 V by IC67a.

**Time constants** 🟡 (calculated, agreeing with [Lemus](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/hh.md)):

τ_OH = C135 · ((R452 + VR23) ∥ R453) = **68.8 ms (OH DECAY min) … 183 ms (max)**

τ_CH = C135 · ((R451 + VR21) ∥ (R452 + VR23) ∥ R453), which depends on both knobs:

| | VR21 = 0 (CH min) | VR21 = 100 k (CH max) |
|---|---|---|
| OH DECAY min | 8.7 ms | 42.3 ms |
| OH DECAY max | 9.5 ms | 68.8 ms |

- **The OH DECAY knob lengthens the closed hat.**
- **Leaving out R453 makes the OH far too long.** The naive (100 k + 1 M)·1 µF gives 1.1 s.

**Measured** 🟢. Lemus, gain extracted against the ROM data ([hh.md §10, §14](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/hh.md)):

| Unit / sweep | Setting | τ (ms) |
|---|---|---|
| AR, CH DECAY (OH DECAY 0) | 0 / 25 / 50 / 75 / 100 % | **8.7 / 25.1 / 32.0 / 37.5 / 41.9** |
| AR, OH DECAY | 0 / 25 / 50 / 75 / 100 % | **68.6 / 108.0 / 122.3 / 134.4 / 168.1** |
| AR, CH with both DECAYs at 100 % | — | 61.5–62.0 |
| RR, CH (dial) | 0 / 2 / 4 / 6 / 8 / 10 | 9.6 / 19.0 / 29.1 / 37.9 / 42.6 / 43.5 |
| RR, OH (dial) | 0 / 2 / 4 / 6 / 8 / 10 | 73.3 / 98.6 / 118.9 / 137.3 / 161.8 / 173.8 |

- Lemus's older research.md gives somewhat different RR values (CH 10.4–50.6, OH 77–202 ms) from an earlier extraction. **Prefer the newer hh.md values; treat the spread as unit tolerance.**
- The fit **"g = 1 for t < 2.0 ms, then exp(−(t − 2 ms)/τ)"** reproduced every take within 0.2–0.4 dB rms ([research.md §B.2.4](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/research.md)).
- Levels to −20 dB (AR): CH 25 → 93 ms over the CH DECAY range; OH 137 → 278 ms.
- **VR23 taper.** VR23 is a 1 M "A" (audio) pot, and the real track is not a clean two-segment approximation. Lemus fitted a breakpoint law to AR's sweep: rotation 0.335 → 0.5 and 0.76 → 0.612 of the netlist knob, which then goes through an a0.15 taper. **Use a measured lookup table for OH DECAY.** VR21 (B, linear) fits a straight law.
- **Hard stop.** The OH data ends at sample 24 506 (776 ms) and the counter stops at 778 ms. At max OH DECAY the VCA is around −36 dB by then, so the cut is barely audible but present (🟡). The CH stops at 259 ms.
- **Mod-only artifact** 🟢 (Whittle, [TR-909 Sound Mods](https://www.firstpr.com.au/rwi/tr-909/TR-909-Sound-Mods.pdf)). With the HH clock slowed by a tune mod and a short OH DECAY, *"there is a second soft burst of HH sound some fraction of a second after the main burst"*. The cause is Q84's emitters being driven strongly negative once I_env → 0; the fix is a 1N4148 clamp. Not relevant to a stock unit; optional to model.

### 5.2 Crash and ride envelope: a DAC on the address counter

**Circuit** 🟢 (SN p.5, p.11):

- **A second RM0621 DAC** takes **counter bits 9–14** (bit 14 → R, MSB; bit 9 → 32R):
  - crash RA11 (IC61 Q10–Q12, IC58a Q1–Q3);
  - ride RA13 (IC55 Q6–Q11).
- It feeds **R432 270K** (crash) or **R439 470K** (ride) into **IC52b** / **IC52a** (1000P C126 / C125, (+) at +5 V).
- That op-amp drives the **2SA798 pair Q70** (crash) or **Q68** (ride) through R430 / R436 2.2K, whose output collector supplies the base current of Q71 / Q69.
- SN p.5: *"When CRASH sound data are read successively from ROM (IC62) with correct addresses, the same addresses are also converted to analog voltages through RA11, anti-log tapered by IC52b and Q70, and are applied to the base of Q71 (VCA)… to give the incoming voltage the CRASH decay curve."*

**What it does** 🟡 (calculated):
- I_env = (5 V − V_DAC)/(R + 2.54 k) = **18.3 µA · (63 − e)/63** (crash) and **10.6 µA · (63 − e)/63** (ride).
- e = counter >> 9, so **64 steps of 512 samples**, falling linearly to 0 over the last block.
- Because the ramp is driven by the counter, **it is identical at every TUNE**. At 28 kHz each step lasts 18 ms; at 54 kHz, 9.5 ms.

**"Exponential" or linear? The sources disagree:**
- The SN ("anti-log tapered"), SOS ("anti-log converter" in the block diagram, [Reid 2002](https://www.soundonsound.com/techniques/practical-cymbal-synthesis)) and Fraser (*"converted to an exponential decay with the same length as the sample regardless of tune setting"*, [my909](http://www.colinfraser.com/tr909/my909.htm)) all describe an exponential envelope.
- In the circuit, the PNP pair's exponential acts on the **accent/mute base voltages**. The address DAC enters as a **linear current**, and the VCA gain is linear in that current. 🟡
- 🟢 **Measured** (Lemus on AR, per 512-sample block, all TUNE settings coincide): g = ((63 − e)/63)^**1.10**, with 0.27 dB rms error.
  - At e = 32 / 48 / 56 / 60: −6.2 / −14.5 / −21.7 / −31 dB. A pure linear law gives −6.2 / −12.5 / −19.1 / −26.4 dB.
  - RR's crash fits exponent 1.0.
  - **An exponential (straight line in dB) does not fit** ([research.md §B.2.5](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/research.md); [cymbals.md §10](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/cymbals.md)).
- **Model it as a linear ramp with an exponent parameter γ ∈ [1.0, 1.1].**
- Ride vs crash level: calculated −4.7 dB from the 470 k vs 270 k resistors; 🟢 measured 6.65 dB lower on AR (Lemus).
- 🟢 Lemus's AR timing, at TUNE 0 / 0.5 / 1: **crash** −20 dB at 858 / 657 / 457 ms and −40 dB at 1092 / 834 / 572 ms; **ride** −20 dB at 706 / 555 / 376 ms and −40 dB at 1097 / 834 / 553 ms ([cymbals.md §15](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/cymbals.md)).

### 5.3 Accent and mute on the PNP pair's base 🟢 topology, 🟡 numbers

The reference transistor's base network sets the output/reference current ratio, exp((V_B,ref − V_B,out)/V_T). The output transistor's base is tied to +5 V through a small resistor. **Accent is therefore exponential: dB-linear in the accent-DAC voltage.**

| Voice | Ref base to +5 V | Accent DAC (ACC) | From RUN/STOP | Other base to +5 V |
|---|---|---|---|---|
| HH | R489 150 Ω | R481 4.7 K | R488 2.2 K | R490 100 Ω |
| Crash | R428 220 Ω | R426 4.7 K | R427 2.2 K | R429 100 Ω |
| Ride | R433 220 Ω | R435 4.7 K | R437 2.2 K | R434 100 Ω |

**Sensitivity** 🟡:
- HH: ≈**6.4 dB per volt** of accent-DAC open-circuit voltage, i.e. ≈0.51 dB per DAC code.
- Crash/ride: 9.0 dB/V with one cymbal's network loading the DAC. Lemus later corrected this to **6.7 dB/V (0.535 dB/code)** because crash and ride share one DAC node ([cymbals.md §5](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/cymbals.md)).
- **Cross-coupling** (🟡 model result): while the ride runs, its network pulls the shared node and the crash is **+1.35 dB** louder.

**Mute:**
- RUN/STOP low pulls the reference base down by ≈0.3–0.55 V, which is **> 100 dB attenuation**. The VCA is shut whenever the counter is stopped.
- On the HH, RUN/STOP also drives ROM CS. On the cymbals, bit 15 does.

**Which DAC feeds which voice, and the codes the firmware writes** 🟡 ([Lemus firmware.md](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/firmware.md); MAME maps the 8 accent DACs at 0x4001–0x4008):
- **DAC7** (addr 4007) feeds both hats. **DAC8** (4008) is shared by crash and ride. When two voices on a shared DAC fire in one scan, both get the code written last.
- Sequencer codes:

  | Voice | Normal | Accented | Range with full TOTAL ACCENT |
  |---|---|---|---|
  | CH | 25 | 40 | up to 55 |
  | OH, crash, ride | 32 | — (no per-step accent) | up to 47 |

- MIDI velocity v → code ≈ v/2 for HH/crash/ride (linear table): 1→1, 64→32, 100→50, 127→63.
- 🟢 Measured accent ranges (AR "accent000→100"): **CH +7.0, OH +7.3, crash +8.2, ride +7.6 dB** ([research.md §B.5](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/research.md)).
- 🟡 Accent changes **level only** on these voices. Decay times are unchanged (CH τ 61.5–62.0 ms across the accent series). On the analog voices, by contrast, an accented hit is also longer ([Gazillion](https://gazillionindustries.com/tr-909/)); that does not apply here.

### 5.4 Choke: one voice, one counter 🟢 circuit, 🟢 measured

- There is **one** hi-hat voice: one counter, one ROM, one C135, one VCA. "Choke" is simply a retrigger.
- The firmware holds CLOSED/OPEN as a level between triggers (🟡 Lemus firmware: 1 after a CH, 0 after an OH). A new hat trigger does three things at the same instant:
  1. **resets the counter** (C159/R491 → IC70/IC71/IC73 resets, ≈7 µs);
  2. **sets the address region** (CLOSED forces A13/A14 high);
  3. **re-discharges C135** through Q74 for the 2 ms TRIG, so the envelope restarts at full gain, and **switches the CH charging path** in or out via Q72/Q73.
- So **CH cuts OH instantly**, with no fade. The new envelope starts at maximum gain from wherever the old one was, and the counter starts the new region on the next clock edges (first latch ≈23–31 µs after the trigger, depending on phase; 🟡 Lemus). OH after CH, and same-type retriggers, behave the same way.
- Fraser: *"the hi-hat can't be open and closed at the same time"* ([my909](http://www.colinfraser.com/tr909/my909.htm)).
- 🟢 Measured (Lemus, 14 AR takes of OH cut by CH): the open hat's ROM data stays coherent until the closed hat's data starts. Median gap **−0.09 ms**. This is the evidence behind the 65-sample CH lead-in question in §2.4.
- Same-step CH + OH: the firmware writes one CLOSED/OPEN level per trigger. **Which one wins was not verified** (🔴; see the sequencer report).
- Cymbals: a retrigger also resets the counter. The envelope DAC jumps to code 0 (full current) and the clock keeps its phase if running. Crash and ride never choke each other; they only share the accent DAC.

---

## 6. Front-panel controls (electrical function) 🟢

| Control | Part | What it does electrically |
|---|---|---|
| HI-HAT LEVEL | VR22 50K(B) | Feedback rheostat of IC65b (R444 22K in): gain 0…2.27, linear; shared by CH and OH |
| CH DECAY | VR21 100K(B) | In series with R451 10K, switched in by Q73 only when CLOSED; charges C135. τ_CH 8.7–69 ms, also depends on OH DECAY |
| OH DECAY | VR23 1M(A) | In series with R452 100K, always charging C135. τ_OH 69–183 ms; also sets the CH maximum |
| CRASH LEVEL | VR24 50K(B) | IC65a level stage, as above |
| CRASH TUNE | VR25 10K(B) | Rheostat in series with R443 6.8K in the IC59 astable (C131 470P): sample clock ≈28→54 kHz. Pitch and duration change together; envelope shape unchanged |
| RIDE LEVEL | VR26 50K(B) | IC64a level stage |
| RIDE TUNE | VR27 10K(B) | With R441 6.8K, C130 470P: ≈28→56 kHz |
| Hi-hat tune | — | **None** on the original; the clock is fixed by R492/C160 |
| Accent | firmware → DAC7/DAC8 | TOTAL ACCENT (read by the CPU's ADC) and per-step accent become a 6-bit code; exponential gain (§5.3) |

- Pot part numbers from the SN parts list: EVJFDAF30B54 (50K B), EVJFDAF30B15 (100K B), EVJFDAF30A16 (1M A), EVJFDAF30B14 (10K B) ([OCR](https://archive.org/stream/synth_Roland_TR-909_service_notes/Roland_TR-909_service_notes_djvu.txt)).
- 🟡 Lemus found the cymbal TUNE pots in the AR unit flat over the first ≈7 % and last ≈5 % of rotation.
- 🟡 Controls added by clones, not original: Behringer RD-9 has an HH tune in enhanced mode; Tiptop HATS909 has HH tune + CV and a "raw" switch ([Tiptop](https://tiptopaudio.com/909-2/)); Drumazon adds HH tune/decay per an EM review ([Plugin Boutique](https://www.pluginboutique.com/articles/41-Emusician-review-D16-Group-Drumazon)). Offer them in an "extended" mode, separate from the authentic controls.

---

## 7. Legal status of the ROM data and options

**Not legal advice.** This is a summary of the public facts and the options; get counsel before shipping anything that contains Roland data.

### 7.1 What the data is

- The three ROMs hold **sound recordings that Roland made and published**: Hoshiai recorded them at Roland for the TR-909 ([Attack Magazine](https://www.attackmagazine.com/features/interview/atsushi-hoshiai-the-man-behind-the-tr-909/)), and Roland published them in the TR-909 (released 1983; service notes dated June 1984). They are not facts or synthesis parameters.
- 🟡 **Japan.** Phonogram producer's neighbouring right: 70 years from the year after publication, after the 2018 amendment, which covered phonograms still protected on 30 Dec 2018 ([Japanese Copyright Act, Art. 101](https://www.japaneselawtranslation.go.jp/en/laws/view/3379); [Bunka-cho overview](https://www.bunka.go.jp/english/policy/copyright/pdf/93468601_01.pdf)). That runs to roughly 2053–54 (🔴: the exact publication date is not established here).
- 🟡 **EU/EEA.** Phonogram producers' right: 70 years from lawful publication ([Directive 2011/77/EU](https://eur-lex.europa.eu/legal-content/EN/ALL/?uri=CELEX:32011L0077)).
  - In *Pelham v Hütter* (CJEU C-476/17, 2019) the court held that taking **even a very short sound sample** is in principle a reproduction "in part" of the phonogram. The exception is a sample used in modified form *unrecognisable to the ear* ([judgment](https://eur-lex.europa.eu/legal-content/EN/TXT/?uri=celex%3A62017CJ0476); [press release](https://curia.europa.eu/site/upload/docs/application/pdf/2019-07/cp190098en.pdf)).
  - Shipping the whole 96 KB of ROM data verbatim is reproduction of the entire phonogram content.
- 🟡 **US.** Protected as a post-1972 sound recording. Case law on de minimis sampling is split (*Bridgeport v. Dimension Films*, 6th Cir. 2005 vs *VMG Salsoul v. Ciccone*, 9th Cir. 2016), and neither helps with copying the complete recording.
- 🟡 **Names.** "Roland", "TR-909" and the panel trade dress raise separate trademark issues, outside this report.

### 7.2 How existing products and projects handle it

| Product / project | Hat & cymbal source | Evidence |
|---|---|---|
| Roland TR-909 (Roland Cloud plugin) | Original ROM data (Roland owns it); HH clock 32.85 kHz per Lemus measurement | [Tapechild](https://tapechild.com/blog/roland-tr-909) (🟡), [Lemus hh.md §14](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/hh.md) (🟡) |
| D16 Drumazon / Drumazon 2 | **Not documented by D16.** Marketing says only "emulates all the sounds of the original 909". An EM review says it reproduces the "6-bit sampled hi-hats and cymbals". A Gearspace thread speculates both ways (hearsay about Roland pressure, resampled vs ROM) | [d16.pl](https://d16.pl/drumazon2), [EM review](https://www.pluginboutique.com/articles/41-Emusician-review-D16-Group-Drumazon), [Gearspace](https://gearspace.com/board/electronic-music-instruments-and-electronic-music-production/1017393-anybody-notice-tr-909-prices-way-up-but-why-17.html) (🔴) |
| Behringer RD-9 | Sampled hats and cymbals (6-bit per a third-party developer); **origin of the data not published** | [Tapechild](https://tapechild.com/blog/roland-tr-909), [Mz909](https://github.com/simozzer/Mz909) (🟡) |
| Tiptop HATS909 / CYMBL909 | *"low-fi 6-bit sound samples processed through analog elements"*; origin not published | [Tiptop](https://tiptopaudio.com/909-2/) |
| DIY clones (9090, e-licktronic Nava, RE-909, tkilla64 Eurorack) | Community-circulated dumps (Colin Fraser's 2000s in-circuit capture) burned to 27C256/27C512; the RE-909 uses 9090 EPROMs via adapter boards | [RE-909 guide](https://shop.re-303.com/files/files/RE-909_build_guide_part3_voiceboard_EN.pdf), [tkilla64](https://github.com/tkilla64/eurorack/tree/main/909-cymbals), [Lemus §B.6](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/research.md) |
| MAME, Lemus ro-drums-909 | **Bring your own ROM**: code only; the user supplies the images, checked by CRC/SHA1; voices are silent without them | [MAME](https://github.com/mamedev/mame/blob/master/src/mame/roland/roland_tr909.cpp), [Lemus guide](https://lemusdev.org/ro-drums-909/guide) |

### 7.3 Options for us, by legal risk and fidelity

1. **License the data from Roland.** Highest fidelity, lowest risk; commercial cost and availability unknown (🔴).
2. **Bring-your-own-ROM loader.** Ship no Roland data.
   - Accept the three 32 KB images and verify them by CRC/SHA1 (§2.6).
   - Accept both the public playback-order format and raw chip dumps, descrambled with §2.3. The raw data-bit order is unverified (§2.2), so test it.
   - Fall back to option 3 when no ROM is present.
   - Precedent: MAME and Lemus. The legal burden shifts to the user. Fine for an open-source or "expert" feature; awkward for a mainstream commercial product.
3. **Self-recorded replacement data processed the 909 way.** Recommended as the default.
   - Record our own cymbals. Optionally use the same models Hoshiai named: Paiste Sound Edge 14″ top + A. Zildjian New Beat 14″ bottom; one Paiste 18″ Thin Crash struck at the edge and on the bow.
   - **Flatten the amplitude envelope** the way Roland did (divide by a smoothed envelope, aiming for ≈9 dB of residual block-RMS decay like the originals).
   - Quantise to **6 bits** (offset binary, 0x80 = zero; dither optional, Roland's likely had none 🔴) at the original lengths: OH 24 576, CH 8 192, cymbals 32 768 samples, mastered for 31.57 kHz / ~36.7 kHz playback.
   - Store them in the same layout, so the exact hardware emulation of §8 runs on our data.
   - Everything audible about the *playback hardware* is reproduced: 6-bit grain, ZOH images moving with TUNE, the VCA's asymmetry, the address-locked envelope, the choke and the filters. The *cymbal timbre* will differ.
   - Clean, as long as the recordings are ours or licensed CC0/commercial with redistribution rights.
4. **Synthesis-based source signal.** Feed the same playback chain from a synthesised table: e.g. modal/additive metal models, or noise through resonator banks and band-passes (cf. Reid's cymbal-synthesis series, [SOS](https://www.soundonsound.com/techniques/practical-cymbal-synthesis)), rendered offline into the 6-bit tables. Clean, but the furthest from the 909.
5. **Resynthesis fitted to the original ROM.** For example, matching spectral envelopes or onset shapes, then generating new noise. **Grey area.** The more recognisable the result, the closer it comes to the *Pelham* reproduction test. Don't ship fitted tables without counsel.

Using the Lemus code itself is not an option for closed-source use (AGPL-3.0). Its *measurements* are facts we can cite and validate against.

---

## 8. DSP recipe

### 8.1 Design principle

Everything between the counter and the VCA output is, to a very good approximation, **piecewise constant between sample-clock ticks**:
- the latched DAC code;
- the coupling network (6 Hz corner, so its droop is negligible within one tick);
- the VCA's static exponential;
- the cymbal envelope DAC.

The HH RC envelope changes by at most 0.36 % per tick (τ ≥ 8.7 ms at 31.6 kHz). And a memoryless nonlinearity applied to a staircase is still a staircase.

So: **compute one output value per clock tick in the "clock domain"**, including the 6-bit DAC table, the coupling, the VCA nonlinearity, the envelope and the accent. Then **render the resulting staircase band-limited, at exact fractional times**, and run it through the purely linear analog post-chain: the 4-pole LPF, the level-stage HPF, LEVEL and the jack RC. 🟡

This keeps the authentic ZOH images and sinc droop up to the host Nyquist, never aliases, and needs no oversampling of the nonlinearity.

The only asynchronous gain events are trigger and mute. Each becomes one extra step event at its exact time.

### 8.2 Voice state and per-tick logic (pseudo-code)

```cpp
// ---------- constants (defaults = late board, nominal parts) ----------
constexpr double VT        = 0.02585;          // thermal voltage at ~27 °C (could follow a "temperature" param)
constexpr double kNode     = 22.0 / (2540.0 + 22.0);   // DAC Thevenin 2.54k into 22 Ω  → ±21 mV FS
// dacLUT[64]: node voltage for each code incl. latch Rout (≈450 Ω) non-monotonic 31/32 step; default ideal:
//   dacLUT[c] = kNode * 5.0 * (c - 31.5) / 63.0
// rom[]: 32768 bytes; code = rom[addr] >> 2 (public images are playback order)

struct Step { double t; double delta; };       // step event: exact time (s) and height of the staircase change

// ---------- shared helpers ----------
double vcaOut(double v_node, double iB) {      // Ebers–Moll saturated NPN as conductance
    return kVca * iB * (std::exp(v_node / VT) - 1.0);   // kVca = beta_R * 47k (unit level trim)
}
double accentFactor(int code, double dBperCode /*HH≈0.508, CY≈0.535*/) {
    return std::pow(10.0, dBperCode * (code - 63) / 20.0);   // exponential (dB-linear) accent
}

// All times in seconds. Each voice schedules its own sample-clock edges (nextTick) and
// emits step events {t, delta}; section 8.3 turns them into audio.

// ---------- hi-hat ----------
struct HiHat {
    double fClk = 31570.0;           // per-unit trim 30.6–31.6 kHz (fixed: no TUNE on the original)
    int    chLead = 65;              // 0 or 65: open question §2.4 (65 = skip the image's silent lead-in)
    unsigned counter = 0x2000;       // power-on: stopped at 2000h, CLOSED high
    bool   closed = true, running = false;
    double vc = 5.0;                 // C135 voltage; 5 V = no envelope current
    double holdUntil = -1.0;         // end of the 2 ms TRIG pulse (Q74 holds C135 at 0 V)
    double lastEnvT = 0.0;
    double accGain = 1.0, heldNode = 0.0, hpState = 0.0, lastY = 0.0;
    double nextTick = INFINITY;      // next sample-clock edge; INFINITY = oscillator gated off

    double gOH, gCH;                 // siemens, from the knobs (VR23: measured audio-taper LUT; VR21: linear)
    void setKnobs(double ohRot, double chRot) {
        gOH = 1.0 / (100e3 + vr23Ohms(ohRot)) + 1.0 / 220e3;   // (R452 + VR23) ∥ R453
        gCH = 1.0 / (10e3 + 100e3 * chRot);                    // R451 + VR21, only while CLOSED
    }
    void advanceEnv(double t) {      // C135 charges toward +5 V; knob moves take effect at once
        double from = std::max(lastEnvT, holdUntil);
        if (t > from) {
            double G = gOH + (closed ? gCH : 0.0);
            vc += (5.0 - vc) * (1.0 - std::exp(-(t - from) * G / 1e-6));   // C135 = 1 µF
        }
        lastEnvT = t;
    }
    double iB(double t) { advanceEnv(t); return (5.0 - vc) / 220e3 * accGain; }  // 22.7 µA·e^(−t/τ)·accent

    void trigger(double t, bool isClosed, int accCode, std::vector<Step>& out) {
        advanceEnv(t);
        closed = isClosed; counter = 0; running = true;   // reset counter, select region + decay path
        vc = 0.0; holdUntil = t + 0.002; lastEnvT = t;    // C135 emptied for the TRIG width
        accGain = accentFactor(accCode, 0.508);
        if (nextTick == INFINITY) nextTick = t + 1.5 / fClk;   // gated osc restarts; else keep its phase
        emitStep(out, t, vcaOut(heldNode, iB(t)));        // gain jumps to max; latch still holds old code
    }
    void tick(std::vector<Step>& out) {                   // call while nextTick <= current time
        double t = nextTick;
        nextTick += 1.0 / fClk;
        if (!running) { nextTick = INFINITY; return; }
        unsigned addr = closed ? 0x6000 + std::min<unsigned>(counter + chLead, 0x1FFF) : counter;
        double v = dacLUT[rom[addr] >> 2];                // playback-order image, code in bits 7..2
        hpState += (v - hpState) * hpCoef;                // ~6.2 Hz coupling HPF (C157), clock domain
        heldNode = v - hpState;
        emitStep(out, t, vcaOut(heldNode, iB(t)));
        ++counter;
        if ((counter & 0x2000) && ((counter & 0x4000) || closed)) {   // IC72a: stop at 6000h / 2000h
            running = false; nextTick = INFINITY;
            emitStep(out, t + 1.0 / fClk, 0.0);           // R488 mutes VCA (>100 dB); osc gated off
        }
    }
};

// ---------- crash / ride ----------
struct Cymbal {
    double fClk;                     // from the measured TUNE LUT (§3.3); may change per block
    double iMax;                     // 18.3e-6 (crash, R432 270k) or 10.6e-6 (ride, R439 470k)
    double gamma = 1.0;              // envelope-law exponent: 1.0 nominal … 1.10 (AR crash)
    unsigned counter = 0x8000;       // stopped
    bool running = false;
    double accGain = 1.0, heldNode = 0.0, hpState = 0.0, lastY = 0.0, nextTick = INFINITY;

    void trigger(double t, int accCode, std::vector<Step>& out) {
        counter = 0; running = true;
        accGain = accentFactor(accCode, 0.535);          // DAC8 shared with the other cymbal (§5.3)
        if (nextTick == INFINITY) nextTick = t + 1.5 / fClk;
        emitStep(out, t, vcaOut(heldNode, iMax * accGain));   // envelope DAC → code 0 (full) at once
    }
    void tick(std::vector<Step>& out) {
        double t = nextTick;
        nextTick += 1.0 / fClk;
        if (!running) { nextTick = INFINITY; return; }
        double v = dacLUT[rom[counter] >> 2];
        hpState += (v - hpState) * hpCoef;
        heldNode = v - hpState;
        int e = (counter >> 9) & 63;                      // counter bits 9-14 → RA11 / RA13
        double ib = iMax * std::pow((63 - e) / 63.0, gamma) * accGain;
        emitStep(out, t, vcaOut(heldNode, ib));
        if (++counter == 0x8000) {                        // bit 15: ROM CS off, R427/R437 mute, osc off
            running = false; nextTick = INFINITY;
            emitStep(out, t + 1.0 / fClk, 0.0);
        }
    }
};
// emitStep(out, t, y) { out.push_back({t, y - lastY}); lastY = y; }
// hpCoef = 1 − exp(−2π·6.2 Hz / fClk)
```

**Clock advance:** for each output sample at time `T_n`, run `while (nextTick <= T_n) voice.tick(out);`. Every step event carries its exact fractional time. If TUNE is modulated, update `fClk` per block or per sample; the real circuit has no glide or smoothing.

### 8.3 Rendering the staircase at an arbitrary host rate

There are two tiers; both keep the images below the host Nyquist and never alias.

**A. "Analog-chain BLEP" at host rate.** Recommended: exact for the linear chain, cheap.

1. The post-VCA chain is linear: I→V, SK1, SK2, and optionally the jack RC. Its high-frequency part (all corners ≥ 15.9 kHz) settles in a few hundred µs.
2. Precompute at `prepareToPlay` the **band-limited step response** S(τ) of [ideal LPF with cutoff ≈ 0.45·F_host, Kaiser-windowed, β≈9, 16–32 zero crossings] ∗ [the analog filter's continuous-time impulse response]. Tabulate it at 64–256 fractional phases.
   - Get the analog response in closed form from the two biquads' poles (f0/Q from §4.3) or by simulating the netlist at ~10 MHz.
3. For each step event {t, Δ}, add Δ·(S(n − t) − u(n − t)) over the kernel span into a ring buffer, and add Δ to a "held level" accumulator.
4. Output = held level (delayed by the kernel's latency) + ring buffer. This is the minBLEP/BLEP pattern with the analog filter folded into the kernel.
5. Run the **low-frequency linear parts** as ordinary IIRs at host rate: the level-stage HPF (0.72 Hz early / 723 Hz late HH; 0.72 Hz cymbals), the LEVEL gain (0…2.27), and the jack RC if it is not in the kernel.
6. Latency is half the windowed-sinc length (≈8–16 samples). Report it to the host, or use a minimum-phase kernel.
7. Cost per voice ≈ (clock rate) × (kernel taps): 56 k ticks/s × 32 ≈ 1.8 M MAC/s worst case.

**B. Oversampled reference.** Simpler to verify.

1. Internal rate F_int = 4·F_host (176.4/192 kHz).
2. Insert steps with a windowed-sinc BLEP residual (≥8 taps each side; polyBLEP is too leaky for an exact reference).
3. Run the analog chain as TPT/bilinear biquads prewarped at their f0.
4. Decimate with a polyphase FIR (passband ≥ 20 kHz, stopband at F_host/2).

Lemus's equivalent (sinc lines, 192 kHz) came within 0.3 dB to 15 kHz and 0.7 dB at 15–20 kHz of SPICE; 96 kHz lost 1–1.7 dB in the top octave ([hh.md §8](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/hh.md), [cymbals.md §9](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/cymbals.md)). 🟡

**What not to do:**
- Don't resample the ROM data to host rate with a good SRC: it deletes the 15.8–24 kHz image band, which is part of the sound.
- Don't use linear interpolation or a naive drop-sample ZOH at host rate: they give wrong images plus aliasing.

### 8.4 Parameters to expose (internal / "service menu")

- `boardRevision`: early (C134 = 10 µF, no C508–C510) vs late (≥ SN 415300).
- `oscRevision`: R442/R440 33 k vs 10 k. The rate difference is unmeasured; the simulation says ≈1 % (🔴).
- `hhClockHz` (31 570 default; range 30 590–31 580 seen in units).
- TUNE lookup tables (§3.3).
- `chLeadSamples` (0 / 65).
- `cymbalEnvGamma` (1.0–1.1).
- `vcaBetaR` (level).
- `dacLatchOhms` (0–450).
- Optional "extended" controls: HH tune (Fraser/Whittle ranges), separate CH/OH level.
- Optional `hhTuneModArtifact` (Whittle's second burst) for authenticity nerds.

### 8.5 Validation targets 🟢 (measured; Lemus on AR/RR unless noted)

- Clock by ROM cross-correlation: HH 31.57 kHz; crash/ride tables in §3.3.
- HH τ grids and −20 dB times (§5.1). OH DECAY 0 must still give τ ≈ 69 ms; the Roland plugin's 31 ms is wrong ([hh.md §14](https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/hh.md)).
- Cymbal block-gain law at e = 16 / 32 / 48 / 56: AR crash −2.5 / −6.2 / −14.2 / −21.6 dB; AR ride −2.6 / −6.0 / −13.5 / −20.4 dB.
- Accent spans: CH +7.0, OH +7.3, crash +8.2, ride +7.6 dB.
- Ride ≈6.65 dB under the crash.
- Asymmetry ratio (positive/negative peaks, first 20 ms) 1.23–1.65.
- Late-HH response −10 dB at 200 Hz.
- 3–5 dB loss at 15–20 kHz at the jack.
- Choke gap ≈0 ms.

---

## 9. Open questions

1. **CH region lead-in:** 65 silent samples (2.06 ms) in the public image. Is it real, or a capture offset? Needs a raw chip dump or a scope on IC68. (Most choke-timing evidence says a capture offset.)
2. **Raw chip data-bit order:** the RM0621 internal pin order is unknown, which only matters for descrambling raw dumps. No raw dump is public.
3. **Q85/Q71/Q69 "(S)" selection:** what exactly was selected, and the per-unit β_R. This sets each unit's level and the bend of the cymbal law (γ 1.0 vs 1.1).
4. **Early units (< SN 392600):** cymbal TUNE range with R442/R440 = 33 k is unmeasured.
5. **HH clock spread:** the AR/RR units sit at 31.57 kHz, others at 31.19 and 30.59 kHz. The population distribution and temperature drift are unknown.
6. **VR23 (OH DECAY) audio-taper law:** differs between units; only one sweep (AR) is fitted.
7. **Same-step CH+OH priority** in the firmware: not verified here (sequencer report).
8. **Multi-jack pan:** which mix resistor (15 k / 8.2 k etc.) feeds L or R for HH/crash/ride. Not legible in my crop of SN p.12 (mixer/sequencer reports).
9. **Original master rate and bit depth** of Roland's recordings: not found.
10. **Whether D16, Behringer and Tiptop use original ROM data:** not documented by any of them.
11. **HH OH-tail hard stop audibility** at max DECAY on real units: predicted ≈−36 dB, not directly measured.
12. **Level-stage clipping** at LEVEL max with full accent: possible on the ±15 V M5218 (my rough estimate puts peaks near the rails). Unverified 🔴.

---

## 10. Sources

**Primary (read directly)**
- Roland TR-909 Service Notes, 1st ed., 15 Jun 1984:
  - p.2 parts list; p.5 circuit description and address table; p.7 change information; p.11 voicing-board schematic; p.12 multi-jack board.
  - https://archive.org/details/synth_Roland_TR-909_service_notes
  - OCR: https://archive.org/stream/synth_Roland_TR-909_service_notes/Roland_TR-909_service_notes_djvu.txt
  - PDF: https://archive.org/download/synth_Roland_TR-909_service_notes/Roland_TR-909_service_notes.pdf
- Hitachi IC Memories Data Book 1985, HN61256P/FP datasheet (printed pp. 226–227):
  - https://bitsavers.trailing-edge.com/components/hitachi/_dataBooks/1985_M11_Hitachi_IC_Memories_Data_Book.pdf
- MAME `roland_tr909.cpp` (ROM names, CRC/SHA1, accent DAC map): https://github.com/mamedev/mame/blob/master/src/mame/roland/roland_tr909.cpp

**Secondary: analyses, measurements, clone docs**
- Colin Fraser:
  - "808/909 Clone": http://www.colinfraser.com/tr909/my909.htm
  - "Cloning the TR-909 Cymbals" (archived): http://web.archive.org/web/20020301114251/http://www.colinfraser.com:80/tr909/909cyms.htm
  - "909 Mods" (HH tune; archived): http://web.archive.org/web/20020207075617/http://www.colinfraser.com:80/tr909/909mods/909mods.htm
- Lemus TR-909 emulator docs (AGPL-3.0; real-unit measurements):
  - hi-hat: https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/hh.md
  - crash/ride: https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/cymbals.md
  - (S) transistors: https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/circuit/s-transistors.md
  - research digest §4: https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/research.md
  - firmware/accent codes: https://github.com/lemus-dev/lemus/blob/main/machines/tr909/docs/firmware.md
  - user guide: https://lemusdev.org/ro-drums-909/guide
- R. Whittle, "TR-909 sound mods" (HH tune, Q84 second-burst fix), 2018: https://www.firstpr.com.au/rwi/tr-909/TR-909-Sound-Mods.pdf
- RE-909 voice-board build guide (EPROM adapters, 4011UB): https://shop.re-303.com/files/files/RE-909_build_guide_part3_voiceboard_EN.pdf
- tkilla64 Eurorack 909 cymbals (27C256/27C512 clone, DAC/VCA topology): https://github.com/tkilla64/eurorack/tree/main/909-cymbals
- G. Reid, "Synth Secrets: Practical Cymbal Synthesis", Sound On Sound, Jul 2002: https://www.soundonsound.com/techniques/practical-cymbal-synthesis
- Hoshiai interviews:
  - Attack Magazine 2024: https://www.attackmagazine.com/features/interview/atsushi-hoshiai-the-man-behind-the-tr-909/
  - Roland Articles 2020: https://articles.roland.com/atsushi-hoshiai-tr-909/
- Gazillion Industries, "The TR-909: what is analog, what is sampled": https://gazillionindustries.com/tr-909/
- Forum threads, read only via search snippets and Lemus because they returned 403:
  - Gearspace "analog 909 hi hats": https://gearspace.com/board/electronic-music-instruments-and-electronic-music-production/438818-analog-909-hi-hats.html
  - Mod Wiggler "909 EPROM": https://www.modwiggler.com/forum/viewtopic.php?t=229113
  - Mod Wiggler "Anyone have original 909 6-bit rom samples?": https://modwiggler.com/forum/viewtopic.php?t=71285

**Products and licensing**
- Tapechild TR-909 overview (Roland plugin uses the original cymbal ROM; RD-9 sampled): https://tapechild.com/blog/roland-tr-909
- D16 Drumazon 2: https://d16.pl/drumazon2
- EM review via Plugin Boutique: https://www.pluginboutique.com/articles/41-Emusician-review-D16-Group-Drumazon
- Gearspace Drumazon/ROM speculation: https://gearspace.com/board/electronic-music-instruments-and-electronic-music-production/1017393-anybody-notice-tr-909-prices-way-up-but-why-17.html
- Tiptop Audio 909 series: https://tiptopaudio.com/909-2/
- Mz909 (RD-9 hats 6-bit): https://github.com/simozzer/Mz909
- CJEU C-476/17 *Pelham*:
  - https://eur-lex.europa.eu/legal-content/EN/TXT/?uri=celex%3A62017CJ0476
  - press release: https://curia.europa.eu/site/upload/docs/application/pdf/2019-07/cp190098en.pdf
- Directive 2011/77/EU: https://eur-lex.europa.eu/legal-content/EN/ALL/?uri=CELEX:32011L0077
- Japanese Copyright Act (Art. 101): https://www.japaneselawtranslation.go.jp/en/laws/view/3379
- Bunka-cho 2018 amendment overview: https://www.bunka.go.jp/english/policy/copyright/pdf/93468601_01.pdf
