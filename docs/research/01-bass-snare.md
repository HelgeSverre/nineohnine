# TR-909 Bass Drum and Snare Drum: circuit analysis for a virtual-analog model

Research date: 2026-12-08. Scope: the BASS DRUM and SNARE DRUM voices of the TR-909 voicing board
(73133090), plus the trigger, accent and noise circuitry that feeds them. Toms, rim shot, clap,
hats, cymbals, the sequencer and existing emulations are covered in sibling documents.

## 0. How to read this document

Confidence markers (on every section and on most table rows):

- 🟢 **Primary.** Read directly off the Roland service notes ([SN]: schematic p.11, circuit text
  p.5-6, change list p.7, scope sketches p.9), or measured on real units. "calc" means I derived the
  number from printed component values, with the arithmetic shown. Measurements of real-unit
  recordings made by third parties are marked 🟢 and attributed.
- 🟡 **Secondary.** Inferred from secondary analyses: clone netlists, SPICE-checked analyses, mod
  write-ups, third-party firmware disassembly.
- 🔴 **Guess.** My own hypothesis, not checked against a source.

How the material was gathered:

- **Schematic.** I read it myself from the 400 dpi scan of the service notes (page 11 of the
  archive.org PDF, 8110 × 5732 px), zooming into the BD, SD, noise and accent-DAC areas. Every
  designator and value below comes from that scan unless a note says otherwise.
- **lemus.** The most valuable secondary source is the lemus "ro-drums-909" project ([LPAGE];
  docs [LBD], [LSD], [LNOISE], [LIF], [LFW], [LS], [LRES]). It re-reads the same schematic,
  cross-checks it against the e-licktronic NAVA clone netlist, simulates each voice in ngspice, and
  compares the result with knob-sweep recordings of three real units: AudioRealism's 96 kHz pack
  [AR] ("AR" below), Zoe Blade's "Rob Roy" set ("RR") and Regebro's unit. Where this document says
  "lemus", it means that project.
- **Agreement.** My own schematic reading agrees with lemus on every value I checked. Disagreements
  with other sources are listed where they occur.

---

## 1. Overview: what matters most for a faithful model

1. **BD oscillator** 🟢
   - The BD is one triangle VCO: an integrator, a Schmitt comparator and a ±1 polarity switch.
   - It is hard-reset on every trigger.
   - One RC envelope (C9) sweeps its frequency, and the sweep is linear in Hz: f(t) = f_end +
     A·e^(−t/τ). It is not exponential in pitch.
   - **TUNE only sets τ** (6.8-29.4 ms). It changes neither the start pitch (≈265-275 Hz) nor the
     end pitch.
   - The end pitch is fixed by parts: 54-56 Hz with the printed values. Real units measure
     49.2-52.7 Hz.
2. **BD waveshaper** 🟢 calc
   - The triangle (±4.5 V) goes through 10 kΩ into anti-parallel 1SS133 diodes, which round it to
     ≈±0.52 V.
   - A ÷48 divider then feeds the VCA. At stock drive, H3 is ≈ −32 dB, and it is very sensitive to
     the drive.
3. **VCAs** 🟢/🟡
   - Every VCA is a single saturated NPN marked "(S)". Its collector sits on a 47 Ω node and its
     emitter at an op-amp virtual ground.
   - Gain ∝ base current, with a threshold of ≈0.5-0.6 V on the envelope capacitor.
   - The half-cycles come out asymmetric, and a DC component follows the envelope.
   - A closed-form Ebers-Moll expression is given in §2.4.
4. **BD amplitude envelope (ENV1)** 🟢 is **hold-then-decay**, not AR. A timer (C7 → Q3 → Q4)
   holds C8 at the accent level for ≈50-90 ms, then C8 decays with τ = 14-107 ms (DECAY). The
   VCA's threshold makes the tail end abruptly.
5. **BD attack** 🟢/🟡
   - A ≈5.3 kHz, Q ≈ 3.4 Sallen-Key "ring" is excited mainly by the *trailing* edge of the
     trigger, ≈2.3 ms after the hit.
   - It is mixed with ≈530 Hz low-passed LFSR noise.
   - Both go through a second VCA, ENV2 (τ 15.5 ms, scaled by accent).
   - ATTACK only spans ≈7.5-8 dB and never removes the click.
6. **SD oscillators** 🟢
   - Two triangle VCOs, C69 10 nF and C71 6.8 nF, so VCO-2 runs ×1.47 nominal. Some units lock at
     3:2.
   - Their frequency is ∝ the supply rail of a 4069 inverter (V_DD = −V_SS).
   - TUNE moves the rail from 1.25 to 2.5 V: a ×2 range, linear.
   - A 2 ms bump, independent of accent, lifts the rail to ≈4 V: a pitch bend of ×1.8-2.8 that
     decays with τ ≈ 5.7 ms.
7. **SD snappy** 🟢
   - Source: the shared LFSR noise through a Sallen-Key low-pass (8.5 kHz, Q 1.9).
   - **Branch A:** a 1.5 kHz high-pass into a VCA whose envelope is flat at the accent level for
     ≈24 ms, then decays (TONE: τ 32-76 ms) *toward a negative voltage*, so it ends abruptly.
   - **Branch B:** a 4 kHz, Q 1.3 Sallen-Key high-pass into a VCA that opens for ≈0.1-0.3 ms at the
     end of the trigger.
   - SNAPPY is only the noise level. TONE acts only on branch A's decay.
8. **Trigger and accent** 🟢/🟡
   - The trigger is a 5 V latch pulse of ≈2 ms (1.92 or 2.11 ms, set by the firmware's scan).
   - Each voice turns it into a +15 V pulse that does not depend on accent.
   - Accent is a per-voice 6-bit DAC (0-5 V) amplified ×3.13, gated by the trigger into the
     envelope capacitors.
   - Accent scales the amplitudes, the click and the noise. **It never changes the pitch envelopes.**
9. **Accent codes** 🟡 (firmware)
   - BD/SD from the sequencer: normal = code 10, accent = 21; at maximum TOTAL ACCENT, 21 and 47
     (of 63).
   - MIDI velocity maps through an expanding table (v64→14, v100→37, v127→63) and bypasses TOTAL
     ACCENT.
10. **Noise** 🟢/🟡
    - A 31-bit Fibonacci LFSR, x³¹ + x¹³ + 1 (two 4006s, 36 stages, taps 13 and 31, output at stage
      36).
    - Clocked by a 4070 RC astable: 455 kHz by the textbook formula, ≈300-320 kHz by other
      estimates, not measured.
    - **One generator is shared** by BD, SD, toms and clap, so their noise is correlated.

---

## 2. Shared circuitry: trigger, accent, noise, building blocks

### 2.1 Trigger 🟢 (timing details 🟡)

- **The latch pulse.** SN p.5 [SN-TXT]: *"TRIG is latched into IC1 or IC10, and appears as 5V
  positive going pulse on the correct output pin for 2ms. TRIG is used either solely or in
  combination with ACCENT to reset generator(s) and to create various envelopes for controlling
  pitch, tone color, contour, loudness, etc."*
- **Which latch.** IC1 is an HD14174BP hex D flip-flop on +5 V. BD is TRIG latch 1 bit 1 and SD is
  bit 2 [LFW] 🟡.
- **Width.** The firmware holds the trigger high from one panel-scan write to the next: 10 × 192 µs
  = **1.92 ms** or 11 × 192 µs = **2.11 ms** [LFW] 🟡. Model it as 2.0 ms, optionally alternating
  between the two values.
- **Conversion to +15 V.** Each voice turns the 5 V latch pulse into an accent-independent +15 V
  pulse:
  - BD: TRIG → R1 22K (R2 10K to ground) → Q1 (NPN) → R4 47K/R3 100K/D4 → Q2 (PNP, emitter
    at +15 V). Q2's collector is node "n2", loaded by R19 2.2K.
  - SD: TRIG → R239 22K (R242 10K) → Q39 (NPN) → R246 22K/R244 10K → Q40 (PNP, R245 100 Ω emitter
    resistor). Q40's collector is the "PULSE" line, ≈+14.9 V.
- **Q1's collector, n1.** It is pulled low for the trigger and drives the accent gate Q5 and the
  VCO-reset pulse Q7 (§3).
- **n2 runs long.** BD's n2 lasts ≈0.3 ms longer than the trigger because Q2's base network
  (R3/D4/C6 0.0022 µF + R11 4.7K) recovers slowly [LBD] 🟡.
- **MIDI.** SN p.15 [SN-TXT]: transmitted Note On velocity is "64 - 96 (accent min-max)"; received
  velocity is 1-127.

### 2.2 Accent

**Circuit** 🟢 [SN p.5, p.11]

- **The DACs.** Each voice has its own accent latch (IC2-IC9, 4174). The latch drives an RM0621
  resistor array, which the schematic inset draws as "R = 5K: R, 2R, 4R, 8R, 16R, 32R" (5k, 10k,
  20k, 40k, 80k and 160k into a common node). That makes a 6-bit binary-weighted DAC. SN p.5:
  *"Latched ACCENT code is converted to analog equivalent at the output of associated resistor array
  RM0621. The voltage is clamped to the level until it is replaced by the next incoming data."*
- **Voice buffer.** A non-inverting op-amp with gain 1 + 10k/4.7k = **×3.13**: BD IC11b (R37 10K,
  R38 4.7K), SD IC34b (R241 10K, R240 4.7K).
- **No common bus.** There is no common analog accent bus for BD/SD. The TOTAL ACCENT pot VR1
  100K(B) is read by the CPU's A/D (SN p.5 port table: "AN 3 Analog Voltage Input from TOTAL
  Control") and folded into each voice's code in firmware.
- **Shared DACs.** RS/HC share one DAC, and so do crash/ride (other docs).

**DAC transfer** 🟡 [LIF]

- V_dac = 5 V · code / 63 behind ≈2.54 kΩ.
- The latches' ≈455 Ω output resistance bends this slightly: +4 % at code 10, −0.5 % at code 47,
  and a small non-monotonic step at code 32.
- The 0-5 V range is corroborated by the NAVA clone ("the 0-5V the 909 voice circuits need") [VOS].

**After the ×3.13 buffer** 🟢 calc, also given by [LBD]:

| code | V_dac | ac = 3.13·V_dac | meaning (sequencer) |
|---|---|---|---|
| 10 | 0.794 V | 2.48 V | normal step, TOTAL ACCENT (TA) 0 |
| 14 | 1.11 V | 3.48 V | normal at TA ≈ half |
| 21 | 1.67 V | 5.21 V | accented at TA 0 = normal at TA max |
| 33 | 2.62 V | 8.20 V | accented at TA ≈ half |
| 47 | 3.73 V | 11.67 V | accented at TA max (sequencer maximum) |
| 63 | 5.0 V | 15.6 V → clips at ≈13.5-14 V (M5218 swing) | only reachable over MIDI (v127) |

**Firmware mapping** 🟡 (third-party disassembly [LFW], [LRES])

- **Formula.** code = `table[(base + TA) >> 1] >> 1`, where TA = (AN3 A/D value) >> 3, which is
  0-31 on steps flagged TOTAL ACCENT and 0 otherwise. For BD, SD and toms, base = 0x32 (normal) or
  0x50 (accent).
- **Result.** Codes 10 / 21 / 21 / 47 for normal / accent / normal + full TA / accent + full TA.
- **Glitch.** The 64-entry table (ROM address 1F80, an expanding curve) has one non-monotonic entry
  (index 43: 0x28 after 0x30). An accented step at TA 6-7 is therefore slightly *quieter* than at
  TA 0-5.
- **MIDI velocity.** code = `table[v >> 1] >> 1`; TOTAL ACCENT is ignored. Published sample points:

| velocity | 1 | 32 | 64 | 80 | 84 | 86 | 88 | 100 | 127 |
|---|---|---|---|---|---|---|---|---|---|
| code | 2 | 6 | 14 | 21 | 24 | 20 | 27 | 37 | 63 |

- **Table not reproduced.** The full table is ROM data and is not reproduced in the sources. Use a
  monotone curve through these points, or offer "909 firmware curve" against "linear" as an option.

**Effect of accent on these voices.** Summarised here; the circuit detail is in §3.5 and §4.5.

- **BD** 🟢: accent scales the body envelope peak (ENV1, through Q4, with a soft knee above
  ≈3.2 V) and the attack envelope (ENV2, through Q5: click and noise). It does not change the pitch
  sweep, the VCO reset, the click pulse's shape or the hold time.
- **SD** 🟢: accent scales both tone envelopes (ENV3/ENV2), the main snappy envelope (ENV4, through
  Q42/D60) and the high snappy burst (ENV5, through Q41/D64). It also sets ENV4's negative
  discharge target, −0.1·ac. It does not change the pitch bend (ENV1).

### 2.3 Noise generator 🟢 (clock rate 🟡)

**Parts** 🟢 (schematic grid L-M 14-16)

- IC31 HD14070BP quad XOR.
- IC32, IC33 HD14006BP 18-bit static shift registers.
- All on +15 V, decoupled by C48 0.1 µF ceramic.

**The register**

- Each 4006 is wired pin 1 → 13 → 4 → 12 → 5 → 10 → 6 → 9, i.e. 4 + 5 + 4 + 5 = **18 stages**.
  IC32 pin 9 drives IC33 pin 1: **36 stages** in total.
- **Feedback.** IC31c XORs the IC32 pin 10/6 junction (stage 13) with the IC33 pin 10/6 junction
  (stage 31). The result goes through R187 47K back into IC32 pin 1.
  - Recurrence: x[n] = x[n−13] ⊕ x[n−31].
  - Polynomial: **x³¹ + x¹³ + 1**.
- **Output.** IC33 pin 9 (stage 36), a copy of the register delayed by 5 clocks.
- **"32 stages" versus 36.** SN p.6 says *"two shift registers (IC32, IC33) connected in cascade
  making up 32 stages"*. The drawing has 36 stages with taps at 13 and 31, so the effective length
  is 31. Electric Druid agrees: *"It's definitely a 31-stage shift register"*, taps *"31 and 13"*
  [ED]. lemus reads the same wiring and cross-checks it against the NAVA netlist [LNOISE].
- **Period.** I checked that x^(2³¹) ≡ x mod (x³¹ + x¹³ + 1) and that the polynomial has no root.
  Its degree is prime, so it is irreducible, and since 2³¹ − 1 is a Mersenne prime it is primitive.
  The period is therefore **2³¹ − 1 = 2 147 483 647 clocks** 🟢 calc.
- **A misreading to avoid.** Reading the 4006 as four 4-stage sections would give
  x²⁸ + x¹² + 1 with a period of at most 508 clocks, an audible ≈900 Hz buzz. The recordings rule
  this out (snare-noise autocorrelation ≤ 0.07 at every lag from 0.05 to 20 ms) [LRES] 🟢 meas.

**Clock** (the 4070 RC astable)

- IC31a has pin 1 tied high, so it is an inverter. IC31b has pin 5 grounded, so it is a buffer.
- Timing parts: **R184 10K and C47 100P**. R185 33K is the series resistor into IC31b's input.
- Rate estimates:
  - Textbook f = 1/(2.2·R184·C47) = **455 kHz** 🟢 calc.
  - Electric Druid: *"roughly 300KHz, although this can vary significantly depending on the brand
    of 4070 chip used"*, with no measurement stated [ED] 🟡.
  - lemus's time-domain simulation (gate delays, ≈7 pF input capacitance behind R185): **≈320 kHz
    typical, 280-340 kHz across units** [LNOISE] 🟡.
- **Not measured.** No real-unit measurement was found. It barely matters: the bit stream's
  sinc² roll-off at 20 kHz differs by only tenths of a dB between candidate clocks.

**Start-up and output**

- **Start-up** 🟢: C46 4.7 µF, R182 10K, D49, and IC31d as a buffer with R183 10K/R186 100K
  hysteresis. Through D48 this forces 1s into stage 1 for ≈37-50 ms at power-on, so the sequence
  always starts from all-ones. SN p.6: *"On power-up, a trigger is applied into pin 1 of IC32 via
  D48 for starting running."*
- **Output level** 🟡: 0/+15 V CMOS. The 4006's ≈430 Ω output resistance into the four voices'
  ≈6.6 kΩ combined load drops the high level to ≈14 V [LNOISE].

**Loads** 🟢. All four voices take the same bit stream, so their noise is correlated: SD and clap
hit together phase against each other, which AudioRealism recorded on purpose [LRES].

| voice | input network | signal after divider |
|---|---|---|
| BD | R10 12K → R9 4.7K to ground | 4.22 Vpp |
| SD | R286 10K → R285 3.3K to ground | 3.72 Vpp |
| toms | R190 22K | (other doc) |
| clap | R208 47K | (other doc) |

### 2.4 Building blocks used by both voices

#### (a) Triangle VCO with hard reset 🟢

- **Structure.** An op-amp integrator plus a Schmitt comparator. The integrator's input is switched
  between +V_cv and −V_cv: BD uses the IC12b ×(±1) stage, SD uses 4069 inverters whose supply pins
  are ±V_cv.
- **Frequency.** f = V_cv / (2·(V_hi − V_lo)·R·C), linear in V_cv.
- **Reset.** On every trigger a transistor empties the integrating capacitor through a resistor,
  and a diode forces the comparator's state. SN p.6 for the SD: *"The base of Q44 which discharges
  C69, canceling VCO-1 output. The combination of a) and b) resets VCO-1 to the starting point at
  which VCO-2 also starts oscillation, phasing the initial waveforms of both VCOs."*
- **Between hits** the VCOs free-run; the VCAs are shut.

#### (b) Diode waveshaper 🟢 (circuit); diode parameters 🟡

- **Circuit.** The triangle goes through 10 kΩ into an anti-parallel 1SS133 pair to ground. That
  node drives 1.5-2.2 kΩ into 47 Ω to ground, which is the VCA's collector node.
- **Static equation:** (v_in − v)/R_in = 2·I_S·sinh(v/(N·V_T)) + v/R_load.
- **1SS133 fit** from the Rohm curve [LMOD]: I_S = 1.45 nA, N = 1.71, R_S = 1.44 Ω.
- **Result at BD drive** (my calc, ±4.48 V triangle, R_in 10k, R_load 2.247k):
  - output ±0.515 V;
  - H3 −31.7 dB, H5 −36.8 dB re the fundamental;
  - ±10.8 mV at the 47 Ω node.
- **Drive sensitivity.** H3 depends strongly on drive. With R52 at 7k, H3 rises to −20.6 dB. So
  unit-to-unit spread in the comparator swing, R52 and the diodes changes the timbre (§3.6).

#### (c) Single-transistor VCA, "(S)" 🟢 (topology) / 🟡 (parameters)

**Topology.** Collector on the 47 Ω node, emitter into an op-amp virtual ground, base current from
an envelope capacitor through 220-470 kΩ. V_CE swings only ±10-20 mV, so the transistor stays
saturated: it works forward on one half-cycle and inverted on the other, as a conductance ∝ I_B.

**Ebers-Moll** at fixed I_B, emitter at 0 V, with x = e^(V_CE/V_T) (my derivation; lemus gives the
same small-signal result [LS]):

```
I_C  = I_B · (x − 1 − 1/β_R) / (x/β_F + 1/β_R)            (into the collector node)
I_E  = I_B · (x·(1 + 1/β_F) − 1) / (x/β_F + 1/β_R)          (into the op-amp's summing node)
g(V_CE=0) = I_B · β_Fβ_R/(β_F+β_R) · (1 + 1/(β_F+β_R)) / V_T ≈ β_R·I_B/V_T
limits: I_E → (β_F+1)·I_B for V_CE ≫ V_T ;  I_E → −β_R·I_B for V_CE ≪ −V_T
DC at V_CE = 0: I_E = I_B·β_R/(β_F+β_R)
```

**Consequences**

- **Gain.** It follows I_B = (V_env − V_BE)/R_B, with V_BE ≈ 0.5-0.6 V. Whittle: *"These single
  transistor VCAs are rather crude, and when their input voltage, via R297 in this case, is below
  about 0.4 volts, they do not let any signal through"* [RWI].
- **Asymmetry.** The half-cycles are asymmetric, and the output carries a DC component that follows
  the envelope (rectification). My calc, with the BD's ±11 mV swing, β_F 350 and β_R 6.5: DC ≈
  0.3·I_B against an AC peak ≈ 3·I_B; H2 ≈ −20 dB, independent of level; positive/negative peak
  ratio 1.21 (0.83 after IC11a's inversion).
- **What "(S)" means.** The service notes don't say. lemus argues it is Roland's selection by VCA
  gain (β_R), citing JX-3P "selected for VCA" and MKS-30 "Gm selected" sheets of the same years,
  and fits β_R ≈ 6.5 for the 2SC2603 [LS] 🟡. RE-909 builders select these transistors to equal
  h_FE so that voice levels match [RE909] 🟡.
- **Transistor types.** Default parts per SN p.11: NPN 2SC2603-F, PNP 2SA1115-F, diodes 1SS133.
  The snappy VCAs Q47 and Q48 are marked **2SD1469**, a low-V_CE(sat) part; lemus models it with
  β_R ≈ 50 and β_F ≈ 260 [LMOD] 🟡. Trevor Page (9090 clone) says it was chosen for low V_CE(sat)
  and that a BC549 makes the snappy quieter [LRES] 🟡.

#### (d) RC envelopes that discharge only through the VCA's base 🟢

- **Linear-in-dB decay.** When the only discharge path is through R_B into the base (BD C12, SD
  C83/C82/C73), the base current and hence the gain decay exponentially toward V_BE, with
  τ ≈ R_B·C. Whittle: *"a capacitor is discharged through a resistor into the base of the
  transistor, with this being the only discharge path. Therefore, the current is naturally
  exponential, whatever the critical voltage of the transistor"* [RWI].
- **Finite-time end.** When there is also a resistive drain (BD C8 to ground; SD C67 to a negative
  voltage), the capacitor voltage crosses V_BE in finite time, and the sound ends abruptly.

---

## 3. Bass drum

### 3.1 Signal flow 🟢

```
                ┌──────────────── TRIG 5 V, 2 ms ────────────────┐
                │ Q1 ── n1 (low during TRIG)                      │
                │   ├─ C1/R12 → Q7 → R47 → Q11: empty C14 (VCO reset); R48/D12: comparator high
                │   └─ R34/D5 → Q5 gate: ac → R41 → C12  = ENV2 (attack envelope)
                │ Q2 ── n2 = +15 V for ≈2.3 ms (accent-independent)
                │   ├─ D7/R21 → C9        = ENV3 (pitch envelope)  ── drained by TUNE (VR2+R57) ∥ R26
                │   ├─ D6/R20 → C7 (hold timer) → R18 → Q3 → R32 → Q4 gate: ac → R35 → D9 → C8 = ENV1
                │   └─ R5 → Q8 (PNP switch) → C5/R14 → "PULSE" shaper
                └─────────────────────────────────────────────────┘
 ACCENT DAC → IC11b ×3.13 → ac (to Q4, Q5)

 C9 ─R26─► IC12a Σ (R27 offset from +15 V, R28 fb) ─► IC12b ×(+1/−1) (Q10) ─R59─► IC13a ∫ (C14)
                                                          ▲                         │ triangle ±4.5 V
                                                          └──── IC13b Schmitt ◄─────┤
                                                                                    └─R52─► D10/D11 ─R53─► 47 Ω (R43) ─► Q12 (S) ─┐
                                                                                         (base: C8 via R54)                        │
 Q8 edge ─C2─R7/R15 (HP 241 Hz)─► Sallen-Key LP around Q9 (5.3 kHz, Q 3.4) ─C11─R44─┐                                       │
 NOISE ─R10/R9─C15─R46─C13 (LP ≈530 Hz)─R45──────────────────────────────────────┴─► sum (R56 330) ─VR3 ATTACK─► 47 Ω (R55) ─► Q6 (S) ─┤
                                                                                         (base: C12 via R42)                         │
                                                                 IC11a Σ, VR4 LEVEL in feedback (inverting) ◄────────────────────────┘ ─► BD OUT
```

Network-909 describes the same structure in words [N909BD]. Sound On Sound draws it as EG3 (pitch),
EG1 (amplitude), EG2 (click/noise) [SOS34], but calls the oscillator a "sawtooth"; the schematic and
SN p.6 say triangle (see §6).

### 3.2 Stage by stage

#### 3.2.1 Trigger and gates 🟢 (Q-polarities 🟡)

| part | value | role |
|---|---|---|
| R1, R2 | 22K, 10K | TRIG divider into Q1 (NPN) |
| R4, R3, D4, C6, R11 | 47K, 100K, 1SS133, 0.0022 µF, 4.7K | Q1 pulls Q2's base (PNP, emitter +15 V) low |
| R19 | 2.2K | n2's load to ground |
| C1, R12, R13, Q7 | 0.068 µF, 100K, 47K, PNP | n1's falling edge turns Q7 on for the trigger's length (R12·C1 = 6.8 ms > 2 ms) |
| R47, Q11, R51 | 330K, NPN, 2.2K | Q11 empties C14 (R51·C14 = 73 µs) |
| R48, D12 | 22K, 1SS133 | force IC13b's (+) input high, so the triangle restarts at 0 V *rising* |
| R39, R34, D5, Q5 | 1M, 100K, 1SS133, PNP | accent gate for ENV2, on only while n1 is low |

- **Polarities.** Q2, Q4, Q5, Q7, Q8 and Q10 are PNP. This is confirmed by the 9090 clone's vector
  schematics and the NAVA netlist [LRES], [LBD] 🟡, and it is consistent with the scan.

#### 3.2.2 Pitch envelope ENV3 (C9) and TUNE 🟢

- **Charge.** n2 → D7 → **R21 2.2K** → **C9 0.33 µF (T)**. Before serial 381500 C9 was 0.22 µF;
  SN p.7: *"Capacitor C9. From 0.22uF to 0.33 uF. For expanding the TUNE range."* Charge τ =
  R21·C9 = 0.73 ms, so C9 reaches ≈12-13 V during the ≈2.3 ms of n2 (lemus model: 12.96 V at TUNE
  centre [LBD]).
- **Discharge.** Through (**R57 22K** + **VR2 100K(A) TUNE**, a rheostat) to ground, in parallel
  with **R26 330K** into IC12a's virtual ground:
  - τ = C9·((R57 + VR2) ∥ R26) = 0.33 µF·20.6 kΩ … 0.33 µF·89.1 kΩ = **6.8 … 29.4 ms** 🟢 calc;
  - with C9 = 0.22 µF: 4.5 … 19.6 ms.
- **Fraser:** *"The Tune control is really a decay control for a simple envelope generator that
  provides the intial falling pitch sweep… The standard range is very narrow - from around 30 to 120
  milliseconds"*. That is an audible length, ≈4τ [CF] 🟡.

#### 3.2.3 CV stage: IC12a and IC12b 🟢

- **IC12a** is an inverting summer:
  - inputs: R26 330K from C9 and **R27 1.5M** from +15 V; feedback **R28 150K**; (+) input to
    ground through R25 100K;
  - v_a = −(R28/R26·v_C9 + R28/R27·15 V) = −(0.4545·v_C9 + 1.5 V);
  - −1.5 V at rest, ≈ −7.4 V at the top of the sweep 🟢 calc.
- **IC12b** is a ×(+1)/×(−1) switch: R29, R30, R31 100K, with PNP **Q10** (base from the comparator
  through R23 100K, R24 22K to ground) grounding its (+) input. Comparator high → Q10 off → v_b =
  v_a, and the triangle rises. Comparator low → v_b = −v_a, and it falls.

#### 3.2.4 VCO: IC13a and IC13b 🟢

- **Parts.** Integrator **R59 47K**, **C14 0.033 µF**. Comparator **R49 100K** (feedback), **R50
  47K** (to ground): thresholds ±V_sat·47/147.
- **Thresholds.** The M5218L swings ≈ ±13.5 V (data-book typical ±14 V into 10k), giving thresholds
  **±4.32 … ±4.48 V**.
- **Frequency.** f = |v_a|/(4·V_th·R59·C14) = **37.3 … 36.0 Hz per volt** of |v_a| 🟢 calc:

| | V_sat 13.5 V | V_sat 14 V |
|---|---|---|
| rest (|v_a| = 1.5 V), printed parts | 56.0 Hz | 54.0 Hz |
| top of sweep (|v_a| ≈ 7.4 V) | 276 Hz | 266 Hz |

- **Measured end pitch (f_end)** 🟢 meas:
  - 49.22-49.54 Hz on AR's unit, at every TUNE setting;
  - 49.3-49.5 Hz on RR's unit;
  - 52.3-52.7 Hz on Regebro's and KB6's units and on Roland's own plugin [LBD], [LPAGE];
  - other reports: "about 55Hz" [NS] and "about 52 Hz (G#)", the latter a Gearspace snippet whose
    page was blocked [LRES].
- **Why units differ.** No trimmer exists for the BD; the end pitch is pure component tolerance
  (C14, R27, R59, the comparator's swing). lemus fitted C14 at 0.0342 µF and R27 at 1.59 MΩ to the
  AR unit [LBD] 🟡.
- **Sweep shape** 🟢 meas (AR):
  - f(t) = f_end + A·e^(−t/τ), with **A = 226-229 Hz** independent of TUNE (RR: 211-222 Hz), so f(0)
    ≈ 275 Hz [LRES];
  - first measured period, at TUNE 0/25/50/75/100 %: **147 / 173 / 191 / 205 / 239 Hz**;
  - τ: **7.6 / 9.7 / 11.8 / 14.5 / 29.1 ms** [LBD].
- **Reset blip** 🟡: the VCO free-runs at f_end between hits. At a trigger, Q11 needs ≈0.4 ms to
  bring C14 to 0, so the first ≈0.5 ms can carry a small blip whose size depends on the phase (up
  to ≈1/10 of the body's swing; not repeatable) [LBD].

#### 3.2.5 Waveshaper 🟢

- **Path.** Triangle → **R52 10K** → **D10/D11** (anti-parallel 1SS133 to ground) → **R53 2.2K** →
  **R43 47 Ω** to ground. Q12's collector sits on this node, which swings ≈ ±11 mV (§2.4b).
- **Whittle:** *"The BD oscillator produces a triangle wave, which is rounded somewhat to make it
  more like a sine wave, by two back-to-back diodes, which turn on around 0.5 to 0.6 volts above
  and below ground"* [RWI].
- **Drive mod** 🟡: R52 → 1K + 10K pot [CF]: *"from about 0.9 of the normal level to about 10 times
  the drive… closer to that of a square wave"* [RWI].

#### 3.2.6 Body VCA Q12 and ENV1 (C8, DECAY)

**VCA** 🟢: **Q12 (S)**. Collector on the R53/R43 node, emitter into IC11a's (−) input, base from
**C8 0.33 µF (T)** through **R54 470K**. This is the transistor-symbol orientation on p.11 (base
bar at the bottom, emitter arrow toward IC11a); NAVA agrees [LBD] 🟡.

**ENV1 charge** 🟢

- **Path.** ac → **Q4** (PNP; R33 1M base-emitter; base pulled down through **R32 47K** by Q3) →
  **R35 1.8K** → node j → **D9** → C8. τ ≈ R35·C8 = 0.6 ms.
- **Soft knee.**
  - **D8** runs from j (anode) to the divider **R36 47K** (from +15 V; the scan shows R36's supply
    arrow) / **R22 10K** (to ground). That is 2.63 V behind 8.25 kΩ.
  - Above j ≈ 3.2 V, C8 rises only 0.82 V per volt of ac: a soft knee, not a clamp 🟢 calc.
  - lemus SPICE: C8 holds at 2.05 / 4.35 / 9.56 / 11.05 V for codes 10 / 21 / 47 / 63 [LBD] 🟡.
- **An earlier misreading.** lemus's own research digest first called D8 "a clamp at 2.6 V". The
  later SPICE-checked doc corrects it to a knee [LRES] → [LBD].

**Hold timer** 🟢

- **Parts.** n2 → **D6** → **R20 6.8K** → **C7 0.033 µF** (τ 0.22 ms, ≈14.3 V). C7 → **R18 470K**
  → Q3's base, **R17 470K** to ground. Q3 (NPN) holds Q4 on.
- **Timing.** C7 bleeds with τ = R18·C7 = 15.5 ms toward ≈0.55 V. Q3 stops holding Q4 at C7 ≈
  1.2 V: 15.5 ms·ln(13.4/0.65) ≈ **47 ms** 🟢 calc.
- **SPICE** 🟡: Q3 leaves saturation at ≈50 ms, and Q4 lets go over the next ≈10 ms [LBD].
- **Measured "hold"** (time to the start of the fall, TUNE 50 %, ATTACK 0, AR) 🟢 meas: **67 / 71 /
  76 / 79 / 90 ms** at DECAY 0/25/50/75/100 % [LBD].
- **Network-909:** *"ENV-1 is actually an important part of this circuit. It's shape… looks like a
  compressed Drum sound and that's the reason for the big punch"* [N909BD].

**ENV1 decay** 🟢

- **Path.** C8 drains through (**VR5 1M(A) DECAY**, a rheostat, + **R58 47K**) to ground, in
  parallel with R54 into the base. τ = 0.33 µF·(47k ∥ 470k … 1047k ∥ 470k) = **14.1 … 107 ms**
  🟢 calc.
- **Measured** (AR; TUNE 50 %, ATTACK 0) 🟢 meas [LBD]:

| DECAY | 0 % | 25 % | 50 % | 75 % | 100 % |
|---|---|---|---|---|---|
| t −20 dB | 106 ms | 152 | 174 | 213 | 289 |
| t −40 dB | 154 ms | 188 | 219 | 327 | 488 |
| tail τ | 29 ms | 29 | 36 | 52 | 90 |

- **Calibration** 🟡: lemus needed C8 ≈ 0.40 µF (within a tantalum's tolerance) to fit the longest
  decays, and a fitted DECAY law (§3.7).
- **Abrupt end.** Because C8 also drains to ground, the VCA closes in finite time once V_C8 < V_BE.

#### 3.2.7 Attack: click pulse, noise, ENV2 and ATTACK

**Click pulse** (🟢 parts; Q8/R8 connection 🟡)

- **Q8** is a PNP switch, emitter at +15 V. Its base sits on **R6 22K** (to +15 V) and **R5 100K**
  (to n2) [LBD]; this is consistent with the scan.
  - At rest Q8 is saturated: its collector is at +15 V, loaded by **R14 22K** and **C5 0.0068 µF**
    to ground.
  - While n2 is high, Q8 is off and the collector falls toward 0 V (τ R14·C5 = 0.15 ms).
  - When n2 ends, the collector snaps back to +15 V within µs.
- **Filter chain.** That edge goes through **C2 0.0033 µF** into **R7 100K** and **R15 100K** to
  ground, a high-pass at 1/(2π·3.3 nF·200 kΩ) = **241 Hz**. Then into a unity-gain Sallen-Key
  low-pass around emitter follower **Q9**:
  - R7 ∥ R15 = 50 kΩ (Thevenin), **R16 39K**, **C3 0.0047 µF** (to Q9's emitter), **C4 100P** (to
    ground);
  - **f₀ = 5.26 kHz, Q = 3.40** 🟢 calc (lemus: 5.3 kHz, 3.4).
- **R8 10K.** Q9's emitter load. NAVA and the PCB copper put it to **−15 V**; the SN drawing is
  ambiguous [LBD] 🟡.
- **Coupling.** Q9's emitter → **C11 0.47 µF/50** → **R44 22K** → the attack sum node.
- **Result:** a ≈5 kHz ringing burst, mostly on Q8's hard edge at the *end* of the trigger (≈2.3 ms
  after the hit), plus a smaller one at the soft start [LBD] 🟡. Network-909 calls this "a low pass
  filter (Q8…) and a band pass filter (Q9…)" [N909BD].

**Noise** 🟢

- **Path.** NOISE → **R10 12K** / **R9 4.7K** (0/15 V becomes 0/4.22 V behind 3.38 kΩ) → **C15
  0.47 µF/50** → **R46 4.7K** → node c13, which has **C13 0.1 µF** to ground → **R45 4.7K** → sum
  node.
- **Corner.** C13 sees both resistive paths:
  - τ = C13·((3.38k + 4.7k) ∥ (4.7k + R_sum)) ≈ 0.1 µF·3.0 kΩ, so the low-pass is **≈530 Hz
    (one-pole)** 🟢 calc;
  - C15 adds a ≈26 Hz high-pass;
  - lemus/RES quote 339 Hz, using R46 alone [LRES].

**Sum node and ATTACK** 🟢

- **Parts.** The sum node has **R56 330 Ω** to ground. It goes through **VR3 500 Ω(B) ATTACK**, a
  rheostat, to Q6's collector, which has **R55 47 Ω** to ground.
- **Range.** At ATTACK max, VR3 = 0 and the node is 330 ∥ 47. At ATTACK min, Q6's node is ×47/547
  of the sum. That is a **×2.3 (7.4 dB) range** 🟢 calc; measured 7.9 dB (AR) [LBD].
- **Measured click level** 🟢 meas (1-8 kHz over 1.5-4.5 ms, re the body over 10-40 ms; AR, TUNE
  50 %, DECAY 100 %) [LBD]:

| ATTACK | 0 % | 25 % | 50 % | 75 % | 100 % |
|---|---|---|---|---|---|
| click re body | −38.8 dB | −37.2 | −35.5 | −34.6 | −30.9 |

- **Calibration** 🟡: the printed-value model is 4.3-4.5 dB too hot on two units. lemus fits R44 →
  36 kΩ; the real cause is unknown.

**ENV2 (C12)** 🟢

- **Charge.** For the trigger's length only: Q5 → **R41 22K** → **C12 0.033 µF**, τ 0.73 ms. C12
  reaches 2.25 / 4.72 / 10.5 V at codes 10 / 21 / 47 [LBD] 🟡.
- **Discharge.** The only path is **R42 470K** into Q6's base. The base current decays
  exponentially with τ = **15.5 ms** toward V_BE.
- **Early units.** Up to serial 371499 there is **R495 150K**, surface-mounted, from Q6's base to
  ground. SN p.11: *"SN UP to 371499 SURFACE MOUNTED"*.
  - Q6 then needs C12 above ≈0.6·(1 + 470/150) ≈ 2.5 V to conduct, and C12 drains through R42 +
    R495 (τ ≈ 20 ms);
  - an unaccented hit on an early board has almost no click or noise [LBD] 🟡.
- **Timing consequence** 🟢: ENV2 charges during the trigger, so the noise starts at t = 0, about
  2 ms before the body. The body's VCO is held until the trigger ends.

**Attack VCA** 🟢: **Q6 (S)**, oriented like Q12. Its emitter also sums into IC11a.

#### 3.2.8 Output 🟢

- **IC11a** sums the emitter currents of Q12 and Q6. **VR4 100K(B) LEVEL** is its feedback, a
  rheostat, so level is linear in rotation.
- **Inversion.** The output is inverted: the body's first swing is negative at the jack. The p.9
  sketch starts with a negative spike.
- **DC coupling.** The output is DC-coupled to the multi-jack board: **R500 1K**, **C500 0.01 µF**
  (from serial 415300), **R501/R502 12K** to the L/R mix buses [SN p.7, p.12]. R500/C500 form a
  15.9 kHz low-pass at the jack 🟢 calc.
- **DC excursion** 🟡: Q12's envelope-following DC current shows at the output. Recordings made
  through interfaces with ≈6.5 Hz high-passes turn it into a slow excursion after the body [LBD].

### 3.3 Numbers at a glance (BD)

| quantity | value | conf. | source |
|---|---|---|---|
| trigger / n2 length | 2.0 ms (1.92 or 2.11) / +0.3 ms | 🟢/🟡 | [SN], [LFW], [LBD] |
| pitch-envelope charge τ | R21·C9 = 0.73 ms | 🟢 calc | |
| pitch-envelope decay τ (TUNE 0 → max) | 6.8 → 29.4 ms (C9 0.22 µF: 4.5 → 19.6) | 🟢 calc | |
| " measured | 7.6 / 9.7 / 11.8 / 14.5 / 29.1 ms (0/25/50/75/100 %) | 🟢 meas | [LBD] |
| VCO gain | 36.0-37.3 Hz per volt of |v_a| | 🟢 calc | |
| f at top of sweep / f_end (printed parts) | 266-276 Hz / 54-56 Hz | 🟢 calc | |
| f_end measured | 49.2-49.5 Hz (2 units), 52.3-52.7 Hz (others) | 🟢 meas | [LBD], [LPAGE] |
| sweep amplitude A | 226-229 Hz (AR), 211-222 Hz (RR) | 🟢 meas | [LRES] |
| triangle | ±4.32-4.48 V | 🟢 calc | |
| shaper output / VCA collector swing | ±0.52 V / ±11 mV | 🟢 calc | |
| ENV1 charge / hold / decay τ | 0.6 ms / ≈47-60 ms (calc/SPICE), 67-90 ms measured / 14.1-107 ms | 🟢 | [LBD] |
| ENV2 charge / decay τ | 0.73 ms / 15.5 ms | 🟢 calc | |
| click filter | HP 241 Hz → SK LP 5.26 kHz, Q 3.40 | 🟢 calc | |
| attack noise filter | 0/4.22 V, HP ≈26 Hz, LP ≈530 Hz (one-pole) | 🟢 calc | |
| ATTACK range | ×2.3 = 7.4 dB (calc), 7.9 dB (meas) | 🟢 | [LBD] |
| harmonics of the body (real) | H2 −28 dB, H3 −26 dB re fundamental; +/− peak ratio 0.95 | 🟢 meas | [LBD] |
| accent: code 21 → 47 | +6.70 dB (RMS 0-50 ms, AR) | 🟢 meas | [LBD] |

### 3.4 What each BD control does

| control | part | electrically | audible effect |
|---|---|---|---|
| **TUNE** 🟢 | VR2 100K(A), rheostat in series with R57 22K | discharge resistance of C9: τ_pitch 6.8-29.4 ms | Length of the downward pitch sweep. **Not** the base pitch, **not** the start pitch: "Tune - controls the decay time of a short falling pitch envelope" [CF]; "does not control the overall frequency" [RWI]. |
| **ATTACK** 🟢 | VR3 500 Ω(B), rheostat between the sum node and R55 47 Ω | divider ratio into Q6's collector, ×47/547 → ×1 | Click+noise level over ≈7.5-8 dB. Never fully off. |
| **DECAY** 🟢 | VR5 1M(A), rheostat in series with R58 47K | C8 drain: τ 14-107 ms after the hold | Body length; the hold (≈65-90 ms) stays. |
| **LEVEL** 🟢 | VR4 100K(B) in IC11a's feedback | transimpedance 0-100 kΩ | Linear output level, 0 at CCW. |

- **Unsupported claim** 🔴: the Waldorf Attack manual, quoted on Gearspace, says the BD
  oscillator's pitch shifts a little with DECAY. I found nothing in the schematic that couples DECAY
  to the VCO, and lemus measures f_end independent of the knobs. Treat it as unsupported.

### 3.5 Accent behaviour (BD) 🟢 (values 🟡)

- **Body.** ENV1's peak follows ac through the D8 knee: C8 ≈ 2.05 / 4.35 / 9.56 V at codes 10 / 21
  / 47. The VCA's gain follows I_B ∝ (V_C8 − V_BE), so by that simple estimate (my calc, V_BE
  0.55 V) the body grows ≈ +8.1 dB from code 10 to 21 and ≈ +7.5 dB from 21 to 47. lemus's full
  model gives +6.35 dB for 21 → 47; measured is +6.7 dB (AR, RMS 0-50 ms) [LBD].
- **Click and noise.** ENV2's peak = ac, so both scale with accent. On early units (R495) the click
  needs accent to appear at all.
- **No effect** on the pitch sweep (n2 is a fixed +15 V), the start/end frequencies, the VCO reset
  or the hold time.
- **Service notes sketch** (p.9, 200 mV/div, 5 ms/div, all knobs centred): the "with accent" trace
  is ≈2× the "w/o accent" trace. The sketch is hand-traced and has no graticule, so its time axis
  can't be scaled [SN] 🟢.

### 3.6 Nonlinearities and "character" worth modelling (BD)

1. **Diode shaper** 🟢. The triangle sits right at the diodes' knee, so H3 swings from −32 dB to
   −20 dB for a 30 % change in drive. Unit spread is large here. Expose a "drive" trim; the R52 mod
   extends it to ×10.
2. **Saturated-transistor VCA** 🟢/🟡. It brings the threshold, the gain ∝ base current, asymmetric
   half-cycles, an envelope-following DC term and a level-independent H2. See the β_R open question
   in §6: real units show *less* H2 than β_R = 6.5 predicts.
3. **Hold-then-decay ENV1 with a finite-time end** 🟢. This is the "punch".
4. **Hard VCO reset with a fixed starting phase** 🟢, so every hit starts identically, apart from
   the ≈0.5 ms reset blip 🟡.
5. **The click comes on the trailing trigger edge** 🟢 calc/🟡 (2.3 ms), and the noise burst starts
   ≈2 ms before the body.
6. **Unit-to-unit variation** 🟢 meas:
   - f_end 49-55 Hz (no trim);
   - TUNE/DECAY pot tapers (RR's TUNE dial 7 gives τ 18.0 ms where AR's 75 % gives 14.5 ms);
   - C8, C9 tantalum tolerance ±20 %;
   - click level;
   - early boards: C9 0.22 µF (before 381500) and R495 (up to 371499).
7. **Op-amp limits** 🟢. IC11b clips at code 63 (MIDI only). IC11a can clip at high LEVEL with
   strong accent.
8. **Known mods worth exposing as "extended" controls** 🟡 [CF], [RWI], [NS]:
   - **Pitch:** R59 → 10K + 100K pot gives 0.43-4.7× the stock frequency [RWI]; 40k + 25k pot gives
     39-66 Hz [NS].
   - **Drive:** R52 → 1K + 10K pot.
   - **Tune depth:** R27 replaced by an offset on IC12b, R28 up to 300K for 2× sweep.
   - **Extended DECAY:** +1 µF across C8.
   - **Extended TUNE:** +1 µF across C9, 560 Ω across R21 and 6.2K across R57, for ×4 maximum τ.

### 3.7 DSP recipe (BD)

**Approach** 🟡 (my recommendation, grounded in the analysis above):

- Use a *component-parameterised* reduced model: closed-form RC updates, an analytic triangle, a
  static shaper LUT and an algebraic VCA, all driven by the printed values.
- Avoid a full MNA/Newton solve: lemus's netlist approach costs ≈25 % of a core per BD [LBD]. The
  reduced model costs well under 1 % and keeps every audible mechanism.

**Run rate.** 2× the host rate (88.2/96 kHz) is a safe default (§5). All times are in seconds and
all voltages in volts.

**Constants and parameter mappings**

```
// --- constants (SN p.11; "cal" = per-unit calibration parameter) ---
VT = 0.02585
T_TRIG = 2.0e-3          // or 1.92e-3 / 2.11e-3
T_N2   = T_TRIG + 0.3e-3 // Q2 releases n2 ~0.3 ms late
VN2    = 14.9, VD = 0.6
R21=2.2e3  C9=0.33e-6 (early: 0.22e-6)  R57=22e3  R26=330e3  R27=1.5e6  R28=150e3
R59=47e3   C14=0.033e-6  VTH=4.48 (cal: ±V_sat·47/147, 4.32..4.48)
K_PITCH = 1.0            // cal: 0.913 → AR unit (49.4 Hz rest); 1.0 → printed parts (54 Hz)
R35=1.8e3  C8=0.33e-6 (cal 0.40e-6 fits AR)  R58=47e3  R54=470e3
V_KNEE=3.23  KNEE_SLOPE=0.82                 // D8 / R36 / R22
R20=6.8e3  C7=0.033e-6  R18=470e3            // hold timer
R41=22e3   C12=0.033e-6  R42=470e3  R495=∞ (early: 150e3)
R44=22e3 (cal 36e3)  R56=330  R55=47  VR3MAX=500
BF=350  BR=6.5 (cal; see open questions)  ISB≈1.7e-15 (effective base saturation current)

// --- knob 0..1 → part value ---
VR2(tune)  = 100e3 · taperA(tune)    // A taper; AR-fitted points: 0→0.6 %, .25→8.8 %, .5→17.4 %, .75→28.5 %, 1→100 % of track [LBD]
VR5(decay) = 1e6  · taperA2(decay)   // AR-fitted: 0→0 %, .25→13 %, .5→20 %, .75→33 %, 1→100 %
VR3(attack)= 500 · (1 − attack)      // B taper rheostat (500 Ω at CCW)
RLEVEL     = 100e3 · level           // B taper
```

**Per hit and per sample**

```
on trigger(code):                    // code 0..63 from sequencer or the velocity table (§2.2)
  ac = min(3.13 · 5.0·code/63, 13.8);  t = 0

per sample (dt):
  trig = t < T_TRIG;   n2 = t < T_N2

  // 1  pitch envelope C9 (exact one-pole; the charge path only while n2)
  Rd = par(R57 + VR2, R26)
  if n2:  G = 1/R21 + 1/Rd;  v9t = ((VN2−VD)/R21)/G;  v9 = v9t + (v9 − v9t)·exp(−dt·G/C9)
  else:   v9 *= exp(−dt/(Rd·C9))
  va    = (R28/R26)·v9 + (R28/R27)·15.0           // |IC12a output|: 1.5 V … ≈7.4 V
  slope = K_PITCH · va/(R59·C14)                  // triangle slope, V/s

  // 2  VCO with hard reset (Q7/Q11 while TRIG; D12 forces "rising")
  if trig: tri *= exp(−dt/(2.2e3·C14));  rising = true
  else:    advanceTriangle(tri, rising, slope·dt, +VTH, −VTH)   // exact reflection, remainder carried

  // 3  shaper + divider (memoryless LUT of the diode equation, R_in 10k, R_load 2.247k)
  vc12 = shaperLUT(tri) · 47/2247

  // 4  hold timer (C7 → Q3 → Q4)
  if n2: v7 = 14.3 + (v7 − 14.3)·exp(−dt/(R20·C7))
  else:  v7 = 0.55 + (v7 − 0.55)·exp(−dt/(R18·C7))
  g4 = smoothstep(V7_OFF≈0.9, V7_ON≈1.6, v7)     // Q4's soft release; tune for hold ≈50-60 ms (+C8 fall → 67 ms meas.)

  // 5  ENV1 (C8)
  x   = ac < V_KNEE ? ac : V_KNEE + KNEE_SLOPE·(ac − V_KNEE)
  src = x − VD
  Gc  = (g4 > 0 && src > v8) ? g4/R35 : 0;   Gd = 1/(VR5 + R58)
  v8  = rcStep(v8, Gc, src, Gd, C8, dt)            // closed-form one-pole toward Gc·src/(Gc+Gd)
  ib12 = baseCurrent(v8, R54);  v8 −= ib12·dt/C8

  // 6  body VCA
  ie12 = satVCA(vc12, ib12)

  // 7  ENV2 (C12): charged only while TRIG; drained only by Q6's base (and R495 on early boards)
  if trig: v12 = ac + (v12 − ac)·exp(−dt/(R41·C12))
  vth = v12·R495/(R42 + R495);  rth = par(R42, R495)       // base node's Thevenin (R495 = ∞ → vth = v12, rth = R42)
  ib6 = baseCurrent(vth, rth);  vb = vth − ib6·rth          // Q6 base current and base voltage
  v12 −= (v12 − vb)/R42 · dt/C12                            // C12's only discharge is through R42

  // 8  click: Q8 switch → C2 into R7/R15 (HP 241 Hz, ×0.5 divider) → Sallen-Key LP (TPT SVF, prewarped) → C11 → R44
  vq8  = n2 ? vq8·exp(−dt/0.15e-3) : 15.0
  p    = svfLP(0.5·hp1(vq8, 241 Hz), f0 = 5257 Hz, Q = 3.40)
  iclk = hp1(p, 15 Hz)/R44                                  // C11·R44 ≈ 10 ms

  // 9  attack noise (shared LFSR, box-averaged over the sample, 0..15 V)
  inz = lp1(hp1(noise.sample() · 4.7/16.7, 26 Hz), 530 Hz) / 12.8e3   // 12.8k = R10∥R9 + R46 + R45

  // 10 ATTACK network and Q6
  Rk = VR3;  Rsum = par(R56, Rk + R55)
  vc6 = (iclk + inz)·Rsum · R55/(Rk + R55)
  ie6 = satVCA(vc6, ib6)

  // 11 output (IC11a; DC-coupled, inverting)
  out = clamp(−RLEVEL·(ie12 + ie6), −13.5, +13.5)
  t += dt
```

**Helpers**

```
satVCA(vc, ib):  x = exp(vc/VT);  return ib·(x·(1+1/BF) − 1)/(x/BF + 1/BR)
baseCurrent(v, R): solve v = ib·R + VT·ln(1 + ib/ISB) for ib ≥ 0
                   (2 Newton steps from last value, or a 1-D LUT per R; ≈0 below 0.5 V)
advanceTriangle:   while travel > room: move to threshold, flip direction, subtract room
                   (sub-sample exact; no free-running phase accumulator)
rcStep(v, G1, v1, G0, C, dt): vt = G1·v1/(G1+G0);  return vt + (v − vt)·exp(−dt·(G1+G0)/C)
```

**Output scaling.** The absolute level at LEVEL 100 % with code 21 is a few volts. Normalise to the
plugin's gain staging, but keep relative levels between body, click and accent codes, because
those are what the calibration numbers in §3.3 test.

**Optional output stage.** A ≈6.5 Hz first-order high-pass reproduces how most real-909 recordings
were captured; lemus needed it to match AR's waveforms below 100 Hz [LSD], [LBD].

---

## 4. Snare drum

### 4.1 Signal flow 🟢

```
TRIG → Q39 → Q40 → PULSE line (+14.9 V, 2 ms, accent-independent)
   ├─ D56/R247 → C66 = ENV1 (pitch bend) ─R248─┐
   │  TUNE VR6 wiper (1.25-2.5 V) ─R249────────┴─► IC35a follower → V_DD;  IC35b inverter → V_SS = −V_DD
   ├─ D62/R275, D63/R274 → force IC37a/IC38a high;  R258/R267 → Q44/Q45 empty C69/C71   (VCO reset)
   ├─ Q46, Q49 hold C70/C79 at 0 (tone VCAs muted during the trigger);  Q43 holds Q47's base low
 Q39 collector (low during TRIG) → gates Q41 (ac → "gated accent" line) and Q42 (ac → D60 → C67 = ENV4)

 VCO-1: IC37a Schmitt → IC36 inverters (rails ±V_DD) → R261 → IC37b ∫ C69 0.01 µF  → R283 → D65/D66 → R288 → 47 Ω → Q50 (S) ─┐
 VCO-2: IC38a Schmitt → IC36 inverters (rails ±V_DD) → R264 → IC38b ∫ C71 0.0068 µF → R305 → D69/D70 → R304 → 47 Ω → Q51 (S) ─┤
        ENV3 (Q50): gated accent → D68 → C83 → R291 → C70 → R290 → base                                                          │
        ENV2 (Q51): gated accent → D67 → C82 → R295 → C79 → R293 → base                                                          │
 NOISE → R286/R285 → C85 (HP 48 Hz) → IC40a Sallen-Key LP 8.5 kHz Q1.9 ─┬─ C80 (HP 1.5 kHz) → R299 → 47 Ω → Q48 (ENV4) ─┐        │
                                                                         └─ IC39a SK HP 4.0 kHz Q1.3 → R278 → 47 Ω → Q47 (ENV5) ─┤  │
                                                    IC39b Σ, SNAPPY VR9 in feedback ◄────────────────────────────────────────────┘  │
                                                    → C78 → R294 ─► IC40b Σ, LEVEL VR8 in feedback ◄────────────────────────────────┘ ─► SD OUT
```

SN p.6 describes the drum part in these terms [SN-TXT]; Network-909 paraphrases it [N909SD];
Sound On Sound redraws the same blocks [SOS36].

### 4.2 Stage by stage

#### 4.2.1 Trigger and accent gates 🟢

- **Trigger.** TRIG → R239 22K (R242 10K) → Q39 → R246 22K/R244 10K → **Q40** (PNP, R245 100 Ω) →
  PULSE line. It is accent-independent.
- **Accent buffers.** **IC34b** ×3.13 gives ac. **IC34a** (R255 100K in, R243 10K feedback)
  outputs **ac10 = −0.1·ac**, ENV4's discharge target.
- **Q41** (PNP, emitter at ac; base through **R257 100K** + **D58** to Q39's collector) conducts
  only during the trigger. It puts ac on the "gated accent" line, which charges ENV2, ENV3 and ENV5.
  - SN p.6: *"ACCENT signal is gated through Q41 by the trigger from Q39 collector and is coupled
    to the base of Q47 VCA as ENV 5."*
  - **Disagreement:** Whittle calls ENV5 accent-independent and Q41 a VCA [RWI]. The wiring (D64
    hangs on Q41's collector) supports Roland [LSD], [LRES].
- **Q42** (PNP, emitter at ac) charges **ENV4** through **D60**.
  - Its base: **R256 1M** to a node held by **C68 0.0068 µF** (from ac) and **D61** (to Q39's
    collector).
  - After the trigger, C68 keeps Q42 conducting while its base current charges C68 through R256.
  - The result is a **≈24 ms flat top**. Whittle measured it: *"It stays at its maximum level for
    about 24 ms (milliseconds) before the decay begins"* [RWI] 🟢 meas. lemus SPICE: ENV4 within
    0.1 V of its peak from 4 to 23 ms [LSD] 🟡.

#### 4.2.2 Pitch CV: ENV1 and TUNE (IC35) 🟢

- **TUNE.** **VR6 10K(B)** sits between **R287 100K** (from +15 V) and **R284 10K** (to ground).
  Its wiper spans 15·10/120 … 15·20/120 = **1.25 … 2.50 V**, linear 🟢 calc.
- **ENV1.** The PULSE line → **D56** → **R247 47K** → **C66 0.01 µF**, charge τ 0.47 ms, to ≈14 V
  within 2 ms.
- **Mixing.** IC35a's (+) input sums the wiper through **R249 100K** and C66 through **R248 470K**:
  - V_DD = 0.8246·V_wiper + 0.1754·v_C66.
  - At rest C66 sits at the wiper voltage, so V_DD = V_wiper.
  - After the trigger C66 relaxes toward the wiper with τ = C66·(R248 + R249) ≈ **5.7 ms** 🟢 calc.
- **Rails.** IC35a is a follower that senses V_DD after **R250 1K**. IC35b inverts it (R251/R252
  100K, sensing after **R253 1K**), so V_SS = −V_DD. **D57 RD18JB2** (an 18 V zener) protects
  V_DD − V_SS.
- **Peak** (my calc, TUNE centre): 0.8246·1.875 + 0.1754·≈14 ≈ **4.0 V** against 1.875 V at rest,
  ×2.1.
  - At TUNE 0 the bump is ×2.8; at TUNE max ×1.8.
  - lemus SPICE: 1.875 V → **4.10 V** at the trigger's end, 3.20 V at +3 ms, 2.44 V at +8 ms,
    1.98 V at +18 ms [LSD] 🟡.
  - SN p.6 sketch: V_DD from ≈2 V to 5 V within 2 ms and back over ≈20 ms, V_SS mirrored 🟢. The
    service notes draw 5 V; lemus computes 4.1 V.
- **Accent-independent.** Whittle: *"This pulse is the same for all SD notes, and is not related to
  the accent level"* [RWI].

#### 4.2.3 VCO-1 and VCO-2 🟢 (coupling 🟡)

**VCO-1**

- **Comparator IC37a.** (+) node: **R260 100K** from its output, **R262 100K** to ground, **R275
  10K** from D62. (−) input: the triangle through **R269 100K**. Thresholds ≈ ±V_sat/2 ≈ ±7.0 V.
- **Switch.** Its output drives three paralleled **IC36 (4069UBP)** inverters through **R259 100K**
  (inputs 9, 11, 13; outputs 8, 10, 12; pin 14 = V_DD, pin 7 = V_SS). The inverters output ±V_DD.
- **Integrator.** **R261 47K** → **IC37b** with **C69 0.01 µF**. Slope = V_DD/(R261·C69) = 2.13 V
  per ms per volt of V_DD.
- **Reset.** **Q44** (base from the PULSE line through **R258**, value **not printed** on SN; NAVA:
  1M) empties C69 through **R263 10K**.

**VCO-2** is the same circuit with IC38, the other three inverters, **R270, R271, R272, R273
100K**, **R274 10K**, **D63**, **R264 47K**, **C71 0.0068 µF**, Q45 (**R267 1M**) and **R268
10K**. Nominal ratio: C69/C71 = **1.471** 🟢 calc.

**Start of each hit.** During the trigger both comparators are forced high and the integrators are
emptied. When the trigger ends, each triangle starts from ≈+0.8 V, *rising* [LSD] 🟡.

- **A slip in the SN text.** SN p.6 says D62 "turns its output to low". The wiring forces the
  comparator *high*; lemus follows the wiring [LSD].

**Inter-VCO coupling** 🟡 (from lemus's SPICE work; it explains the measured frequencies)

- **Mechanism.** Between triggers the PULSE line floats, held only by the 122 kΩ base dividers.
  While a comparator is low, its D62/D63 conducts from the line, which drops to ≈ −2.6 V. That
  lifts that comparator's lower threshold from −7.0 V to **−3.80 V**; with both comparators low,
  each lower threshold is **−4.72 V**. The upper threshold stays at +7.03 V.
- **Check** (my calc, which reproduces these numbers): line Thevenin ≈ 40 kΩ to ground →
  D62 → 10 kΩ → (+) node at −7 V behind 50 kΩ gives 64 µA, line = −2.56 V, node = −3.80 V.
- **Effects:**
  - the triangles are offset (≈+7.0 / −3.8 … −4.7 V), so the shaped wave is asymmetric;
  - they run ≈30 % faster than ±7 V would give;
  - each VCO's flips move the other's turning point, which pulls the pair toward **3:2**.
- **Measured locking** 🟢 meas: the AR unit is locked at 1.500 at every TUNE setting; RR's runs free
  at 1.430-1.446; the archive.org set is locked at 1.500 [LSD], [LRES]. lemus predicts the lock when
  C69 is ≈3.5 % above nominal [LSD] 🟡.
- **Effective sensitivity:** VCO-1 ≈ **92-93 Hz per volt of V_DD** (calc 90.5-98.2 depending on
  the other comparator; fitted on AR: 116.3/1.25, 173.4/1.875, 230.7/2.5) 🟢 calc + 🟢 meas.
  Without the coupling (±7 V) it would be 75.8 Hz/V. That is the "≈18 % above calc" puzzle in
  [LRES], resolved in [LSD].

**Measured resting frequencies** 🟢 meas [LSD], [LRES]:

| TUNE | 0 % | 25 % | 50 % | 75 % | 100 % |
|---|---|---|---|---|---|
| VCO-1 (AR) | 116.3 Hz | 144.1 | 173.4 | 200.9 | 230.7 |
| VCO-2 (AR) | 177.4 Hz | 217.0 | 260.1 | 301.2 | 346.1 |
| VCO-2 / VCO-1 (AR) | 1.525 | 1.506 | 1.500 | 1.499 | 1.500 |
| VCO-2 level re VCO-1 (AR) | −10.2 dB | −9.8 | −9.8 | −9.8 | −9.9 |
| strongest line 2-20 ms (AR) | 149 Hz | 166 | 198 | 229 | 259 |

- **RR's unit:** VCO-1 131.2 → 234.3 Hz over its dial 0 → 10; ratio 1.430-1.446.
- **TUNE law:** linear on both units, span ×1.98 (calc ×2.00).
- **SOS's 180/330 Hz** "0,1 mode" partials are Reid's theoretical snare model, not 909 measurements
  [SOS36]. A real 909 at TUNE centre gives ≈173/260 Hz.

#### 4.2.4 Shapers and tone VCAs 🟢

- **Shapers.**
  - VCO-1: **R283 10K** → **D65/D66** → **R288 1.5K** → **R289 47 Ω** → **Q50 (S)** collector
    (≈ ±18 mV).
  - VCO-2: **R305 10K** → **D69/D70** → **R304 2.2K** → **R303 47 Ω** → **Q51 (S)** collector
    (≈ ±12.5 mV).
  - Both emitters go to IC40b's virtual ground.
  - The triangles here are larger (≈ +7 / −4 V) than the BD's, so the shaping is harder: closer to
    a rounded trapezoid, and asymmetric because of the offset.
- **ENV3** (Q50): gated accent → **D68** → **C83 0.1 µF** → **R291 220K** → **C70 0.0047 µF** →
  **R290 22K** → base.
  - **Q46** (base from the PULSE line, R281 100K/R282 22K) holds C70 at ground during the trigger.
    SN p.6: *"The base of Q46 which cuts off VCA Q50, muting unwanted noises in the VCO-1 path."*
  - Onset τ ≈ R291·C70 ≈ 1.0 ms. Decay: τ ≈ C83·(R291 + R290) ≈ **24 ms**, exponential base
    current 🟢 calc.
- **ENV2** (Q51): **D67** → **C82 0.047 µF** → **R295 220K** → **C79 0.01 µF** → **R293 220K** →
  base.
  - **Q49** (R292 100K/R296 22K) mutes it during the trigger.
  - Onset τ ≈ R295·C79 ≈ 2.2 ms. Decay τ ≈ C82·(R295 + R293) ≈ **21 ms** 🟢 calc.
- **Measured drum decay** (SNAPPY 0, AR): t −20 dB = **84-88 ms**, t −40 dB 147-148 ms (near the
  recording's floor) [LSD] 🟢 meas. The printed-value model gives 74-83 ms [LSD] 🟡.

#### 4.2.5 Snappy 🟢

**Input**

- **Path.** NOISE → **R286 10K** / **R285 3.3K** (÷4.03: 3.72 Vpp) → **C85 0.015 µF**, with **R302
  220K** to ground (high-pass 47.7 Hz) → **IC40a**.
- **IC40a** is a unity-gain Sallen-Key low-pass: **R301 22K**, **R300 22K**, **C81 0.0033 µF** (to
  the output), **C84 220P** (at the (+) input). **f₀ = 8.49 kHz, Q = 1.94** 🟢 calc.

**Branch A** (the main snappy; ENV4, TONE)

- **Path.** IC40a → **C80 0.022 µF** → **R299 4.7K** → node with **R298 47 Ω** to ground, a
  first-order high-pass at **1.52 kHz** 🟢 calc → **Q48 (2SD1469)** → IC39b's virtual ground. Base
  through **R297 220K** from ENV4.
- **ENV4** = **C67 0.47 µF/50, bipolar ("BP")**, with **D59** (anode to ground) clamping at ≈ −0.3
  … −0.6 V.
  - Charged to ≈ ac − V_D by Q42/D60 and held ≈24 ms (above).
  - Then discharged through **VR7 500K(B) TONE** (rheostat) + **R254 100K** toward **IC34a's output
    (−0.1·ac)**, and loaded by R297.
  - τ = C67·((R254 + VR7) ∥ R297) = **32 ms (TONE 0) … 76 ms (TONE max)** 🟢 calc.
- **Why it ends abruptly.** The target is below ground and the VCA cuts off at ≈0.5 V, so the
  branch closes in finite time. Whittle: *"Its decay is faster than the normal, natural,
  exponential decay due to the discharge path (VR7 500k - the Tone pot - in series with R254, 100k)
  being to a negative voltage, rather than to zero"*.
- **Saturation.** Whittle: *"In about the top half of the voltage range, such as above 8 volts, I
  think there is little change in VCA output, due to the transistor Q48 being very much turned
  on"* [RWI] 🟢 obs.
  - This matters: with a 2SD1469 (high reverse gain), the C-E conductance gets close to the 47 Ω
    shunt, so the VCA *saturates*. The noise burst gets a compressed flat top, a "steam valve" as
    Whittle calls it.
  - **Model it with the node solve in §4.7, not the stiff-node formula.**
- **Lower drive?** The 9090 clone substitutes BC549s and gets a quieter snappy [LRES] 🟡.

**Branch B** (high "snap"; ENV5)

- **Path.** IC40a → **IC39a**, a unity-gain Sallen-Key high-pass: **C76, C75 0.0022 µF**, **R276
  6.8K** (to the output), **R277 47K** (to ground). **f₀ = 4.05 kHz, Q = 1.31** 🟢 calc. Then →
  **R278 2.2K** → **R279 47 Ω** → **Q47 (2SD1469)**.
- **ENV5** = **C73 470P**, charged from the gated accent through **D64**, into the base through
  **R280 220K**.
  - **Q43** (R266 100K/R265 22K from the PULSE line) holds Q47's base at ground during the trigger.
  - So ENV5 opens Q47 only *as the trigger ends*, for C73·R280 ≈ **0.1 ms** (a few hundred µs in
    all): a short burst of the high band [LSD] 🟡.
  - It is accent-scaled.
  - Whittle finds it "quiet and very brief… probably inaudible" next to branch A [RWI]. SN p.6:
    *"ENV 5 determines the amount of high frequency noise components in the SNAPPY."*

**Mix and measurements**

- **Mix.** **IC39b** sums the Q48 and Q47 emitter currents. **VR9 10K(B) SNAPPY** (rheostat) is its
  feedback, with **C77 10P** across it (pole at 1.6 MHz: negligible). Then **C78 0.47 µF/50** +
  **R294 47K** (high-pass ≈7.2 Hz) into IC40b.
- **Measured snappy decay** (above 2 kHz, SNAPPY 50 %, AR) 🟢 meas [LSD]:

| TONE | 0 % | 25 % | 50 % | 75 % | 100 % |
|---|---|---|---|---|---|
| t −20 dB / t −40 dB | 85 / 100 ms | 147 / 181 | 178 / 229 | 195 / 261 | 224 / 300 |

- SNAPPY doesn't move the decay, on AR or in the model.
- **Calibration** 🟡: lemus's printed-value model is 10-13 % short at TONE ≥ 25 %; it fits VR7 at
  600K.
- **Noise level re hit** (above 2 kHz, RMS 20-60 ms, re the hit's RMS 0-50 ms; AR): **−18.2 /
  −12.8 / −9.0 / −6.8 dB** at SNAPPY 25 / 50 / 75 / 100 % 🟢 meas [LSD].
- **Real-unit voltage:** **1.70 Vpp (1.2 V avg)** of snappy noise "between C78 and R294" on an
  original TR-909, settings not stated [RE909] 🟢 meas.

#### 4.2.6 Output 🟢

- **IC40b** sums Q50, Q51 and the snappy current. **VR8 50K(B) LEVEL** (rheostat) is its feedback.
- **Jack board:** R503 1K, C502 0.01 µF (from serial 415300), R504/R505 12K to the mix buses
  [SN p.12].
- **Inversion and DC.** The output is inverted and DC-coupled. lemus finds the tone VCAs' base
  current leaves a negative DC step at the start of AR's drum part [LSD] 🟡.

### 4.3 Numbers at a glance (SD)

| quantity | value | conf. | source |
|---|---|---|---|
| tune wiper (= rest V_DD) | 1.25-2.50 V, linear | 🟢 calc | |
| pitch bend | V_DD ×1.8-2.8 at the trigger's end; τ ≈ 5.7 ms; ≈4.0-4.1 V peak at TUNE centre | 🟢 calc / 🟡 | [LSD] |
| VCO-1 / VCO-2 rest | 116-231 Hz / 177-346 Hz over TUNE (AR) | 🟢 meas | [LSD] |
| ratio | 1.471 nominal; 1.500 locked (2 units), 1.43-1.45 free (RR) | 🟢 | [LSD], [LRES] |
| comparator thresholds | +7.03 V / −3.80 … −4.72 V (coupled), ±7.0 V uncoupled | 🟡 / 🟢 calc | [LSD] |
| tone envelopes | ENV3 onset 1 ms, τ ≈ 24 ms; ENV2 onset 2.2 ms, τ ≈ 21 ms | 🟢 calc | |
| drum t −20 dB | 84-88 ms (AR) | 🟢 meas | [LSD] |
| snappy input filters | HP 48 Hz, SK LP 8.49 kHz Q 1.94 | 🟢 calc | |
| branch A | HP 1.52 kHz; ENV4 hold ≈24 ms, τ 32-76 ms toward −0.1·ac | 🟢 | [RWI] |
| branch B | SK HP 4.05 kHz Q 1.31; ≈0.1 ms burst at the trigger's end | 🟢 calc / 🟡 | [LSD] |
| snappy t −20 dB (TONE 0 → 100 %) | 85 → 224 ms (AR) | 🟢 meas | [LSD] |
| accent | 0 % take (code 21) re 100 % (code 47): −6.1 dB (RMS 0-50 ms); spectral centroid falls with accent (drum part grows more than the noise) | 🟢 meas | [LSD] |

### 4.4 What each SD control does

| control | part | electrically | audible effect |
|---|---|---|---|
| **TUNE** 🟢 | VR6 10K(B) between R287 100K and R284 10K | ±V_DD rails of both VCOs: 1.25-2.5 V | Both tones ×2 (linear), keeping their ratio. The pitch-bend *ratio* shrinks as TUNE rises (the bump is additive). |
| **TONE** 🟢 | VR7 500K(B) + R254 100K | discharge of ENV4 (branch A only) | Snappy length (−20 dB 85 → 224 ms). **No effect when SNAPPY = 0** (measured, [LRES]). |
| **SNAPPY** 🟢 | VR9 10K(B) in IC39b's feedback | gain of the noise mix (both branches) | Noise level only, 0 at CCW. Doesn't change the decay. |
| **LEVEL** 🟢 | VR8 50K(B) in IC40b's feedback | output transimpedance | Linear overall level. |

### 4.5 Accent behaviour (SD) 🟢

- **Tones.** The gated accent line charges C83 and C82, so tone amplitude follows (ac − V_D − V_BE).
- **Noise.** ENV4 (branch A) peaks at ≈ ac − V_D, and its decay target −0.1·ac becomes more negative
  with accent: a slightly faster finite-time cut, partly offset by the higher start. ENV5's peak ≈
  ac.
- **Balance.** In AR's takes the drum part grows faster with accent than the noise: the centroid
  moves from 2117 to 1136 Hz between codes 21 and 47 [LSD] 🟢 meas.
- **No effect** on the pitch bend (the PULSE line is a fixed +15 V), the VCO reset or ENV4's hold
  length.
- **Service notes sketch** (p.9, 0.5 V/div, 2 ms/div): "with accent" ≈2× "w/o accent" 🟢.

### 4.6 Nonlinearities and "character" (SD)

1. **Inter-VCO coupling and 3:2 locking** 🟡. Offset, asymmetric triangles give asymmetric shaped
   waves, so even harmonics. This is unit-dependent (locked or free); expose it as "VCO coupling" or
   "lock".
2. **CMOS inverters as rail-follower switches** 🟢/🟡. Their channel resistance (≈200-600 Ω, which
   grows at low V_DD) barely matters at stock TUNE: 0.4-0.6 % of the integrating current [LSD].
   Near V_DD ≈ 1 V they stop switching cleanly. Whittle's extended-TUNE mod exploits this: the
   oscillators stall except during the bump [RWI].
3. **Hard diode shaping** of the ±(4-7) V triangles 🟢. It is harder than the BD's.
4. **Saturating snappy VCA (Q48)** 🟢 obs. It compresses the top of the noise burst; a level-
   dependent knee.
5. **ENV4's flat top and finite-time end** 🟢: the 1980s "steam valve" snappy [RWI].
6. **Shared noise stream** 🟢: SD+clap phasing on the master bus, and correlation with BD/toms.
7. **Envelope-following DC** from the tone VCAs 🟡.
8. **Unit variation** 🟢 meas: VCO-1 3-4 % between units, lock or no lock, TONE pot ±20 % (lemus
   VR7 600K), snappy level.
9. **Mods worth exposing** 🟡 [RWI]:
   - remove C68: no 24 ms flat top, natural exponential decay;
   - put 0.1 µF across C80: more mid-range noise;
   - extend TUNE downward: oscillators stall, leaving only the bump;
   - external snappy input.

### 4.7 DSP recipe (SD)

**Approach.** Same as the BD: closed-form RC updates, analytic triangles, static LUT shapers and an
algebraic VCA. The only per-sample iteration is a 1-2 step Newton solve for the snappy VCA nodes.
Run at 2× the host rate; run the snappy noise path at 4× when the host is 44.1/48 kHz (§5).

**Constants and parameter mappings**

```
// --- constants (SN p.11) ---
T_TRIG = 2.0e-3;  VP = 14.86 (PULSE line);  VD = 0.6
C66=0.01e-6  R247=47e3  R248=470e3  R249=100e3
C69=0.01e-6 (cal 0.01035e-6 → AR's lock)  C71=0.0068e-6  RINT=47e3
VHI=+7.03  VLO_ONE=−3.80  VLO_BOTH=−4.72  (set both to −7.0 to disable coupling)
C83=0.1e-6 R291=220e3 C70=0.0047e-6 R290=22e3        // ENV3 → Q50
C82=0.047e-6 R295=220e3 C79=0.01e-6 R293=220e3       // ENV2 → Q51
C67=0.47e-6 R254=100e3 R297=220e3  T_HOLD4 ≈ 22e-3   // ENV4 → Q48 (hold from C68/R256)
C73=470e-12 R280=220e3                               // ENV5 → Q47
BF_S=350 BR_S=6.5 (tone VCAs)   BF_D=260 BR_D=50 (2SD1469, snappy VCAs)

// --- knob 0..1 → part value ---
Vw       = 1.25 + 1.25·tune        // VR6 10K(B)
R_tone   = R254 + 500e3·tone       // VR7 500K(B) (cal 600e3)
R_snappy = 10e3·snappy             // VR9 10K(B)
R_level  = 50e3·level              // VR8 50K(B)
```

**Per hit and per sample**

```
on trigger(code):  ac = min(3.13·5.0·code/63, 13.8);  ac10 = −0.1·ac;  t = 0

per sample (dt):
  pulse = t < T_TRIG

  // 1  pitch bend and rails
  if pulse: v66 = (VP−VD) + (v66 − (VP−VD))·exp(−dt/(R247·C66))
  else:     v66 = Vw + (v66 − Vw)·exp(−dt/(C66·(R248+R249)))
  vdd = Vw + (R249/(R248+R249))·(v66 − Vw)          // = 0.8246·Vw + 0.1754·v66

  // 2  two coupled triangle VCOs (hard reset during pulse)
  for i in (1,2):
    if pulse: tri[i] = 0.8 + (tri[i] − 0.8)·exp(−dt/(10e3·C[i]));  up[i] = true
    else:
      lo = up[other(i)] ? VLO_ONE : VLO_BOTH          // up = comparator high = ramping up
      advanceTriangle(tri[i], up[i], KTRIM[i]·vdd/(RINT·C[i])·dt, VHI, lo)
      // process both VCOs' flips in time order inside the sample if exactness matters

  // 3  shapers (same diode LUT, different loads)
  vc50 = shaperLUT_1547(tri[1]) · 47/1547;   vc51 = shaperLUT_2247(tri[2]) · 47/2247

  // 4  tone envelopes (gated accent charges C83/C82; Q46/Q49 short C70/C79 during the pulse)
  if pulse: v83 = max(v83, ac − VD);  v82 = max(v82, ac − VD);  v70 = 0;  v79 = 0
  else:
    ib50 = baseCurrent(v70, R290);  i = (v83 − v70)/R291;  v83 −= i·dt/C83;  v70 += (i − ib50)·dt/C70
    ib51 = baseCurrent(v79, R293);  i = (v82 − v79)/R295;  v82 −= i·dt/C82;  v79 += (i − ib51)·dt/C79
    // integrate the C70/C79 nodes semi-implicitly; their τ is 1-2 ms
  ie50 = satVCA(vc50, ib50, BF_S, BR_S);   ie51 = satVCA(vc51, ib51, BF_S, BR_S)

  // 5  snappy filters (shared LFSR, box-averaged; TPT SVFs prewarped at f0)
  n   = hp1(noise.sample()·3.3/13.3, 47.7 Hz)
  nlp = svfLP(n, 8490 Hz, Q 1.94)
  nA  = hp1(nlp, 1524 Hz)                   // C80 into R299 + R298
  nB  = svfHP(nlp, 4047 Hz, Q 1.31)         // IC39a

  // 6  ENV4: accent level held ≈22 ms after the pulse (Q42 + C68), then TONE decay toward ac10, D59 clamp
  if t < T_TRIG + T_HOLD4: v67 = (ac − VD) + (v67 − (ac − VD))·exp(−dt/0.2e-3)
  else:                    v67 = ac10 + (v67 − ac10)·exp(−dt/(C67·R_tone));  v67 = max(v67, −0.45)
  ib48 = baseCurrent(v67, R297);  v67 −= ib48·dt/C67

  // 7  ENV5: charged during the pulse; Q43 holds Q47 off during the pulse
  if pulse: v73 = ac − VD;  ib47 = 0
  else:     ib47 = baseCurrent(v73, R280);  v73 −= ib47·dt/C73

  // 8  snappy VCAs: solve the 47 Ω node, because Q48/Q47's conductance can approach 1/47 Ω
  iA = nodeVCA(nA, R299=4.7e3, Rsh=47, ib48, BF_D, BR_D)
  iB = nodeVCA(nB, R278=2.2e3, Rsh=47, ib47, BF_D, BR_D)
  vsn = −R_snappy·(iA + iB)                  // IC39b
  isn = hp1(vsn, 7.2 Hz)/47e3                // C78 + R294 into IC40b

  // 9  output (IC40b; inverting, DC-coupled)
  out = clamp(−R_level·(ie50 + ie51 + isn), −13.5, +13.5)
  t += dt
```

**The node solve**

```
nodeVCA(vs, Rser, Rsh, ib, bf, br):
   solve (vs − v)/Rser = v/Rsh + Ic(v)   for v   (Ic from §2.4c; monotone, so Newton converges;
                                                   warm-start from the last sample)
   return Ic(v) + ib                              // emitter current into the summing node
```

---

## 5. Cross-cutting implementation notes

**Rate and anti-aliasing** 🟡

- **Triangles.** The VCO triangles are piecewise linear. Integrate them exactly, with sub-sample
  turn-arounds and the remainder carried. Their aliasing is then negligible at any rate.
- **Shapers.** The diode shapers are static nonlinearities on a slow signal. At stock drive the
  harmonics are below −30 dB past H3 and fall about 12 dB/octave. 2× is plenty; with the drive mod
  turned up, use 4× or ADAA.
- **Resonant filters.** Use topology-preserving SVFs prewarped at f₀: click 5.26 kHz Q 3.4; snappy
  8.49 kHz Q 1.94 and 4.05 kHz Q 1.31. Bilinear warping still compresses the octave above f₀.
  lemus measured 1.4 / 2.3 / 3.6 dB missing at 10 / 12.7 / 16 kHz with the snappy low-pass at
  96 kHz, and fixed it by stepping that filter at 2× (192 kHz) [LSD]. For a 44.1/48 kHz host, run
  the snappy noise path at 4×; it is cheap.
- **Noise.** Clock the LFSR at f_clk (default 320 kHz, a per-unit parameter of 280-455 kHz). Box-
  average the 0/15 V stream over each output sample: exact for the zero-order-hold stream, and it
  removes the aliasing of the chip rate [LNOISE], [LRES]. Keep **one** instance shared by BD, SD,
  toms and clap. If modelling power-on, seed the register with all ones.
- **Envelopes and VCAs.** Closed-form one-pole updates. Compute base currents by Newton or LUT. The
  VCA is algebraic per sample.
- **Cost.** All of the above is a few hundred flops per voice-sample. lemus's full-netlist solver
  costs ≈25 % of a core for the BD and ≈80-90 % for the SD at 96 kHz [LBD], [LSD], which is why a
  reduced model is recommended.

**Calibration targets.** These are the numbers to test the model against; all are measured (🟢)
unless marked.

- **BD**
  - f_end: 49.4 Hz (AR/RR) or 52.5 Hz (others).
  - Sweep τ and first period versus TUNE (§3.2.4).
  - Hold and t −20 / t −40 versus DECAY (§3.2.6).
  - Click versus ATTACK (§3.2.7).
  - Body H2 −28 dB, H3 −26 dB; +/− peak ratio 0.95.
  - Accent 21 → 47: +6.7 dB.
- **SD**
  - VCO-1/VCO-2 versus TUNE and the ratio (§4.2.3).
  - Drum t −20 84-88 ms.
  - Snappy t −20 / t −40 versus TONE.
  - Noise level re hit versus SNAPPY (§4.2.5).
  - Accent 21 → 47: +6.1 dB.
- **Reference audio.** The AudioRealism 96 kHz knob-sweep pack [AR] is the reference set behind
  most of these. lemus's comparison script `tools/compare/real909.py` documents its measurement
  method (zero-crossing pitch tracking with an exponential fit, t −20 / t −40, band energies) [LRES].

**Variants to expose** 🟢 [SN p.7, p.11]

- "Early" BD: C9 0.22 µF (before 381500) and R495 150K (up to 371499).
- From serial 415300, C500-C512 (0.01 µF) across the multi-outs.

---

## 6. Open questions and unknowns

1. **What reverse β do the "(S)" VCA transistors have?** 🔴/🟡
   - lemus fits β_R ≈ 6.5 from voice-to-voice level balance [LS].
   - My quick Ebers-Moll calc points the other way. With β_R 6.5 the BD body's H2 is ≈ −20 dB and
     its +/− peak ratio ≈0.83 after inversion; the measured real unit has **−28 dB and 0.95**. A
     muting-transistor-like β_R ≈ 100-150 reproduces both (H2 −28 dB, ratio 0.93).
   - The parts list does contain 2SC2878-A/B, a muting transistor with typical reverse h_FE 150 per
     lemus's datasheet notes [LMOD]. The schematic only tags Q82/Q83 with it.
   - With β_R that high, the VCAs would load their 47 Ω nodes and compress at the envelope peak, a
     possible extra source of the "compressed" punch.
   - **Unresolved.** Make β_F/β_R calibration parameters, and use the node-solve VCA for every voice
     so that both regimes are handled.
2. **BD click level** 🟡. The printed-value click is 4.3-4.5 dB too strong on two units; the
   responsible part is unknown (lemus fits R44 = 36 kΩ).
3. **BD body harmonics** 🟡. The mechanism behind the real unit's H2/H3 balance isn't identified
   (see item 1 and the shaper drive sensitivity in §2.4b). A third unit shows H2 −24.5 to −27 dB
   and H3 −31 to −33 dB, so the spread between units is real [LBD].
4. **BD decay after the hold at low DECAY** 🟡. The model falls faster than the unit (t −20 93
   against 106 ms). Q3/Q4's release shape and the VCA's law near threshold are suspects.
5. **Noise clock frequency** 🟡. No real measurement exists; estimates range from 300 to 455 kHz. A
   scope on IC31 pin 3 would settle it. It is inaudible within that range.
6. **SD 3:2 lock** 🟡. The coupling mechanism comes from SPICE analysis of the PULSE line (§4.2.3).
   It is consistent with two units but not physically measured, and which units lock (and why some
   don't) is open.
7. **SD pitch bend's first milliseconds** 🟡 run 3-10 % high in lemus's model against AR. The
   culprit could be C66, R248 or R249 tolerance.
8. **SD drum versus noise balance** 🟡: 1-1.5 dB off in the model. The RE-909 group reports
   ground-impedance-dependent doubling at the R298/R279 dividers in clones [RE909].
9. **The full 64-entry accent/velocity table** (ROM data) isn't published. Only the sample points
   in §2.2 are available.
10. **R258's value** isn't printed in the SN; NAVA and lemus use 1 MΩ.
11. **ENV1 hold** (BD): 47 ms by a simple calc, ≈50-60 ms in SPICE, 67-90 ms measured as "hold".
    The definitions differ; calibrate on the measured t −20 / t −40.
12. **Disagreements to note** 🟢/🟡:
    - **Sound On Sound** calls the BD oscillator a sawtooth and ENV1 a plain AR [SOS34]; the
      schematic and SN p.6 show a triangle and a hold-then-decay.
    - **Whittle** says ENV5 is accent-independent [RWI]; the schematic says it is accent-gated
      (Q41/D64).
    - **lemus's research digest** first called D8 a 2.6 V clamp and Q8 an emitter follower, and
      estimated ATTACK's range at ≈10×. The later, SPICE-checked docs give a soft knee, a switch and
      2.3× [LBD].
    - **Replicant909's README** claims a BD sweep from "280 Hz down to 42–75 Hz" with decay
      "0.15s–1.1s" [REPL]. That doesn't match the measured f_end, which is 49-53 Hz and independent
      of TUNE.
    - **vibebox.studio** claims a "Bridged-T" BD oscillator; that is the TR-808's method and wrong
      for the 909.
13. **Absolute output levels** of the multi-outs aren't specified beyond "Master Out 6 Vp-p"
    [SN-TXT]. Normalise per the relative targets.

---

## 7. Sources

**Primary**

- [SN] Roland TR-909 Service Notes, 1st ed., 15 Jun 1984 (archive.org item):
  https://archive.org/details/synth_Roland_TR-909_service_notes
- [SN-PDF] The PDF read for this report (voicing-board schematic p.11, scope sketches p.9,
  change information p.7):
  https://archive.org/download/synth_Roland_TR-909_service_notes/Roland_TR-909_service_notes.pdf
- [SN-TXT] OCR text of the same (circuit descriptions p.5-6, MIDI p.14-15):
  https://archive.org/stream/synth_Roland_TR-909_service_notes/Roland_TR-909_service_notes_djvu.txt

**Secondary analyses with real-unit measurements**

- [LPAGE] lemus, "ro-drums-909" project page (accuracy, revisions): https://lemusdev.org/ro-drums-909
- [LBD] lemus, bass drum circuit doc:
  https://github.com/lemus-dev/lemus/blob/ro-drums-909-v0.2.13/machines/tr909/docs/circuit/bd.md
- [LSD] lemus, snare drum circuit doc:
  https://github.com/lemus-dev/lemus/blob/ro-drums-909-v0.2.13/machines/tr909/docs/circuit/sd.md
- [LNOISE] lemus, noise generator doc:
  https://github.com/lemus-dev/lemus/blob/ro-drums-909-v0.2.13/machines/tr909/docs/circuit/noise.md
- [LIF] lemus, trigger/accent interface doc:
  https://github.com/lemus-dev/lemus/blob/ro-drums-909-v0.2.13/machines/tr909/docs/circuit/interface.md
- [LFW] lemus, firmware notes (accent codes, velocity table, trigger timing):
  https://github.com/lemus-dev/lemus/blob/ro-drums-909-v0.2.13/machines/tr909/docs/firmware.md
- [LS] lemus, the "(S)" transistors:
  https://github.com/lemus-dev/lemus/blob/ro-drums-909-v0.2.13/machines/tr909/docs/circuit/s-transistors.md
- [LRES] lemus, research digest (measurements of AudioRealism, Rob Roy and archive.org units; source
  table): https://github.com/lemus-dev/lemus/blob/ro-drums-909-v0.2.13/machines/tr909/docs/research.md
- [LMOD] lemus, SPICE device models (1SS133, 2SC2603(S), 2SD1469, 2SC2878, 4069UB):
  https://github.com/lemus-dev/lemus/blob/ro-drums-909-v0.2.13/machines/tr909/core/netlists/models.cir
- [AR] AudioRealism TR-909 96 kHz/24-bit multisample pack, the reference recordings:
  https://audiorealism.se/downloads/TR-909-96kHz-24bit.zip

**Mod write-ups and circuit descriptions**

- [RWI] Robin Whittle, "TR-909 sound mods - BD, SD, HH Tuning and HCP" (2018):
  https://www.firstpr.com.au/rwi/tr-909/TR-909-Sound-Mods.pdf
- [CF] Colin Fraser, "909 Sound Mods" (2004): http://www.colinfraser.com/tr909/909mods/909mods.htm
- [N909BD] Network-909, Bass Drum circuit description: http://www.network-909.de/bassdrum.htm
- [N909SD] Network-909, Snare Drum circuit description: http://www.network-909.de/snaredru.htm
- [ED] Electric Druid, "TR-909 noise generator": https://electricdruid.net/tr-909-noise-generator/
- [NS] Normal Sounds, "TR-909 Modifications": https://normalsounds.com/blog/tr-909-modifications/
- [RE909] RE-909 builders' additional advisory, Rev F (2023), with a real-909 snappy measurement and
  (S)-transistor selection: https://sunshine-jones.com/wp-content/uploads/2023/05/RE-909-additional-advisory-RevF.pdf
- [VOS] Jacob Vosmaer, "Hacking the Nava drum machine" (accent DAC 0-5 V):
  https://blog.jacobvosmaer.nl/0043-nava-dmux/
- NAVA clone (e-licktronic), sources and build guide: https://github.com/e-licktronic/Nava-v1.0 ;
  http://www.e-licktronic.com/img/cms/e-licktronic%20Nava%20TR-909%20clone%20assembly%20guide.pdf

**Tutorials, emulations and methodology**

- [SOS34] Gordon Reid, "Practical Bass Drum Synthesis", Sound On Sound, Feb 2002:
  https://www.soundonsound.com/techniques/practical-bass-drum-synthesis (text mirror:
  https://github.com/micjamking/synth-secrets/blob/master/part-34.md)
- [SOS36] Gordon Reid, "Practical Snare Drum Synthesis", Sound On Sound, Apr 2002:
  http://www.soundonsound.com/sos/Apr02/articles/synthsecrets0402.asp (text mirror:
  https://github.com/micjamking/synth-secrets/blob/master/part-36.md)
- [OPR] HelveticaScenario/operator, TR-909 circuit models (MNA + Ebers-Moll), an independent
  reading of the same schematic: https://github.com/HelveticaScenario/operator/pull/169 ; code:
  https://github.com/HelveticaScenario/operator/tree/HEAD/crates/modular_drums_dsp/src/tr909
- [REPL] Replicant909 README (emulation claims, not measurements): https://github.com/DanimanX/Replicant909
- Methodology (no 909-specific peer-reviewed paper was found; lemus's search of DAFx, AES, ICMC and
  arXiv agrees [LRES]):
  - K. J. Werner, J. S. Abel, J. O. Smith, "A Physically-Informed, Circuit-Bendable, Digital Model
    of the Roland TR-808 Bass Drum Circuit", DAFx-14:
    https://www.dafx.de/paper-archive/2014/dafx14_kurt_james_werner_a_physically_informed,_ci.pdf
  - K. J. Werner, *Virtual Analog Modeling of Audio Circuitry Using Wave Digital Filters*, PhD thesis,
    Stanford 2016: https://purl.stanford.edu/jy057cz8322

**Not obtained**

- Gearspace thread "Synthesizing a TR-909 kick drum" (HTTP 403):
  https://gearspace.com/threads/synthesizing-a-tr-909-kick-drum.1099922/
- Eric Archer: no 909-specific notes found.
- Trevor Page's 9090 schematics: only through [LRES].
- Tiptop BD909/SD909 manuals: not read.
