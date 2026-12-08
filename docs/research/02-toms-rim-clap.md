# 02 — TR-909 Low/Mid/Hi Tom, Rim Shot and Hand Clap: analog voice circuits for a VA model

Scope: the three toms, the rim shot and the hand clap on the TR-909 voicing board (73133090, PCB 2291084903). It also covers how these voices use the shared noise generator. Bass drum and snare, cymbals and hats, the sequencer/accent firmware and existing emulations are covered in `01`, `03`, `04` and `05`.

## Confidence markers

- 🟢 **Primary.** Read directly from the Roland Service Notes schematic, block diagram, text or scope figures, or confirmed by the Nava clone netlist, which uses Roland's designators. Also used for measurements of real units, and for plain arithmetic on primary values (marked "calc").
- 🟡 **Inferred.** Circuit analysis by me or by secondary sources, or behaviour derived from topology plus device physics.
- 🔴 **Guess.** Plausible but unverified; calibrate against recordings.

## Source keys

Full list in §7. Page numbers refer to the Service Notes PDF.

| Key | Source |
|---|---|
| **[SN]** | Roland TR-909 Service Notes, 15 Jun 1984. https://archive.org/details/roland_TR-909_SERVICE_NOTES (PDF: https://archive.org/download/roland_TR-909_SERVICE_NOTES/TR-909_SERVICE_NOTES.pdf). p.2 parts list, p.4 block diagram, p.5 circuit description, p.7 change information, p.9 scope waveforms, p.11 voicing-board circuit diagram. |
| **[NAVA]** | e-licktronic Nava v1.02 Eagle schematic. A 909 clone that keeps Roland's reference designators; I parsed the netlist to confirm connectivity. https://github.com/e-licktronic/Nava-v1.0/blob/master/Eagle/Nava_v1.02.sch |
| **[N909]** | Network 909 circuit analysis pages (same text as the older raf909 site): http://www.network-909.de/toms.htm, http://www.network-909.de/rimshot.htm, http://www.network-909.de/handclap.htm. Archived mirror: http://web.archive.org/web/2000/http://hardware.freepage.de/raf909/ |
| **[RW]** | Robin Whittle, *TR-909 sound mods* (2018). https://www.firstpr.com.au/rwi/tr-909/TR-909-Sound-Mods.pdf |
| **[LEM]** | lemus ro-drums-909: a circuit model fitted to recordings and checked against ngspice. https://lemusdev.org/ro-drums-909 and https://lemusdev.org/ro-drums-909/guide |
| **[WIN]** | tacowars/windsor issue #310, a fit of the 909 mid tom to a recording. https://github.com/tacowars/windsor/issues/310 |
| **[WG]** | wavegraph-909 docs. https://docs.rs/wavegraph-909/latest/wavegraph_909/ |

---

## 0. Overview and shared building blocks

### 0.1 Where these voices sit 🟢

All five voices are fully analog, on the voicing board [SN p.4, p.11].

| Voice | Core | Main ICs/transistors |
|---|---|---|
| LT / MT / HT | 3 triangle VCOs + pitch envelope + diode shapers + 3 transistor VCAs + gated "tom noise" | LT: IC14–IC19, Q13–Q22. MT: IC20–IC25, Q23–Q32. HT: IC42–IC47, Q53–Q62. Tom noise: IC27, Q33, Q34 |
| Rim shot | 3 op-amp bridged-T resonators (≈220/495/1050 Hz) → diode clipper → transistor VCA → HPF | IC48, IC49, IC50, Q63–Q65 |
| Hand clap | LFSR noise → MFB band-pass (≈963 Hz) → (a) OTA VCA driven by a comparator "sawtooth" envelope, (b) transistor VCA "reverb" | IC26, IC28, IC29 (AN6912), IC30 (BA662A), Q35–Q40 |

The block diagram gives tom IC numbers as "CV Gen IC14(20,42), VCO1 IC15(21,43), VCO2 IC17(24,46), VCO3 IC19(25,47), VCA1 Q19(26,57), VCA2 Q20(27,58), VCA3 Q21(28,59), Amp IC18a(23a,45a)" for LT(MT,HT) [SN p.4] 🟢.

### 0.2 Trigger and accent 🟢

- **Trigger.** TRIG is latched (IC1/IC10) and "appears as 5V positive going pulse on the correct output pin for 2ms" [SN p.5].
- **Accent.** Accent comes from 6-bit latches and D/A converters (resistor array RM0621). The block diagram marks the range "0–5V" [SN p.4].
  - Each tom has its own accent D/A: IC4 (LT), IC5 (MT), IC6 (HT).
  - **Rim shot and clap share one** ("RS, CP Accent Level", latch IC8) [SN p.4].
  - How firmware maps normal/accent/total-accent to D/A codes is in `04-sequencer-midi-panel.md`.
- **Accent buffers.** Each voice buffers its accent voltage with a non-inverting op-amp of gain ≈3.1. It then gates it with the trigger through a PNP switch, producing an "accent pulse" of 2 ms (toms) or about 0.3 ms (rim) that charges the envelope capacitors through diodes. Details per voice below.
- 🟡 **Consequence for modelling.** Accent sets envelope *peak voltages*. It does not set the pitch envelope or the VCO reset (toms), the resonator excitation (rim) or the sawtooth timing (clap).

### 0.3 The "saturated-transistor VCA", used for every tom VCA, the rim VCA, the clap reverb VCA and the tom-noise gate

**Topology** 🟢. It is identical in all of them, read off [SN p.11] and confirmed pin by pin in [NAVA]:

```
 waveform ──R_s (2.2k / 12k / 3.3k)──┬── collector
                                     R_p (47 Ω / 680 Ω)        NPN (2SC2603 in Nava; marked Ⓢ on the Roland drawing)
                                     │
                                    GND           base ──R_b (220k / 470k / 1M)── envelope capacitor (positive, decaying)
                                                  emitter ──► virtual ground of an inverting op-amp
                                                              (feedback = LEVEL pot as a rheostat)
```

- The signal is attenuated to a few tens of mV at a 47 Ω (or 680 Ω) node on the collector. Base current comes from the envelope through a large resistor. The emitter sits on the summing node.
- The transistor is therefore **saturated**: B ≈ +0.6 V, C ≈ ±tens of mV, E = 0 V. The C–E path acts as a conductance proportional to the base current.

**Ebers–Moll derivation** 🟡. Emitter current into the summing node, for collector voltage v_C and base current I_B:

```
I_E / I_B = β_R·[1 + β_F·(1 − e^(−x))] / (β_R + β_F·e^(−x)),   x = v_C / V_T
          ≈ β_R·(e^x − 1)          for β_F ≫ β_R and |v_C| ≲ 90 mV
```

So `i_out ≈ K · I_B(t) · (exp(v_C/V_T) − 1)` with `I_B = max(V_env − V_BE, 0)/R_b` (V_BE ≈ 0.55–0.6 V).

- **It multiplies.** Output is proportional to envelope current times signal.
- **It is asymmetric.** At the toms' ≈±12 mV drive (x ≈ ±0.45) the positive and negative peaks differ by about 1.5:1, which adds even harmonics. It also produces a small DC term proportional to I_B: the "thump" that follows the envelope. 🟡
- **Measured asymmetry is milder.** [WIN] found the 909 mid tom's "negative half-cycles are 1.08–1.18 of the positive ones". Treat the exponent scale (n·V_T) and K as calibration parameters 🟡.
- **Transistor type.** β_R and the meaning of the Ⓢ mark were not found. The parts list includes the muting transistors 2SC2878 (used for Q82/Q83, the master mute) and 2SD1469 (used for snare Q47/Q48), plus the 2SC2603 general NPN [SN p.2, p.11]. The Nava uses 2SC2603 for all VCA transistors [NAVA].

This is the same "linear filter plus memoryless nonlinearity" style used by Werner for the 808 [KW14].

### 0.4 Output amplifiers 🟢

- Each voice's VCA emitters sum into an inverting op-amp. The LEVEL pot is wired as a rheostat in the feedback path, so `v_out = −i_sum · R_LEVEL`.
  - Toms: VR12/VR15/VR18 50K(B) on IC18a/IC23a/IC45a.
  - Rim: VR19 **100K**(B) with C120 220 pF on IC50a.
  - Clap: VR20 50K(B) on IC28a.
- "B" is the Japanese marking for a linear taper, so **output amplitude is linear in knob position** and zero at the minimum [SN p.11].
- Op-amps are M5218L (dual, 4558-class) [SN p.2]. All three toms, the rim and the clap reach the MULTI OUT jacks through the jack board [SN p.12].

---

## 1. Toms (LT / MT / HT)

### 1.1 Signal flow 🟢 (block diagram [SN p.4], schematic [SN p.11], description [N909])

```
TRIG (5 V, 2 ms) ─► Q16 ─► Q15 (PNP, +15 V pulse) ─┬─► reset Q13/Q22/Q14 (shorts the 3 integrator caps)  = SYNC
                                                   ├─► D13/D32/D33: force the 3 comparators low
                                                   ├─► D15/D14: charge C16 (0.1µ), C17 (0.047µ) = ENV4 (pitch)
                                                   └─► D17: charge C24 (VCO1 attack-shaper timer)
ACCENT D/A (0–5 V) ─► IC18b (×3.17, +0.68 V) ─► Q17 (PNP, gated by TRIG) ─┬─► D24 → C22  ENV1 (VCO1 extra)
                                                                          ├─► D25 → C25  ENV3 (VCO3 + noise)
                                                                          ├─► D19 → C21 ─R100─ C23  ENV2 (DECAY)
                                                                          └─► D45 → C54  tom-noise burst (shared)

TUNE VR10 ─► IC14a = VDD ─┐   ENV4 ─► IC14b = VSS = −VDD − 0.045·V_C16 − 0.213·V_C17
                          └──► supply pins of one 4069UB (6 inverters = 3 VCOs)

VCO1 (C18) ─ tri ─► R103 10k ─► D20/D21 clipper (Q18+R102 1k bypass for ≈10 ms) ─► 2.2k/47Ω ─► Q19 VCA1 ◄─ ENV1(470k)+ENV2(220k)
VCO2 (C19) ─ tri ─► R105 10k ─► D22/D23 clipper ──────────────────────────────────► 2.2k/47Ω ─► Q20 VCA2 ◄─ ENV2(220k)
VCO3 (C20) ─ tri ─► R117 10k ─► D27/D28 clipper ─► 2.2k ─┬─ 47Ω ──────────────────────────────► Q21 VCA3 ◄─ ENV3(470k)
TOM NOISE bus ──────────────────────────────────── 22k ──┘
                                    Q19+Q20+Q21 emitters ─► IC18a (− in) ── VR12 LEVEL 50k ─► LOW TOM OUT
```

### 1.2 Component values per tom 🟢 ([SN p.11], cross-checked in [NAVA])

| Function | LT | MT | HT |
|---|---|---|---|
| TUNE pot / top R / bottom R | VR10 10K(B) / R113 68K to +15 V / R112 10K | VR13 / R172 68K / R173 10K | VR16 / R386 68K / R384 10K |
| ENV4 caps (slow, fast) | C16 0.1µ, C17 0.047µ | C30 0.1µ, C31 0.047µ | C95 0.1µ, C96 0.047µ |
| ENV4 resistors (slow, fast) into VSS summer | R60 2.2M, R61 470K | R121 2.2M, R122 470K | R331 2.2M, R332 470K |
| VSS summer in/feedback | R66 100K / R64 100K (IC14b) | R127 / R125 100K (IC20b) | R335 / R337 100K (IC42) |
| VDD–VSS clamp | D16 RD18JB2 (18 V zener) | D34 | D72 |
| Integrator R (all VCOs) | 47K (R73, R75, R78) | 47K (R134, R136, R139) | 47K (R364, R366, R368) |
| **VCO1 cap** | **C18 0.022µ** | **C32 0.018µ** | **C97 0.015µ** |
| **VCO2 cap** (lowest, DECAY-controlled) | **C19 0.033µ** | **C33 0.027µ** | **C102 0.022µ** |
| **VCO3 cap** (highest, short) | **C20 0.012µ** | **C34 0.01µ** | **C103 0.0082µ** |
| Comparator net (each VCO) | 10K from reset diode, 100K from integrator, 100K/100K hysteresis divider, 100K to 4069 input | same | same |
| Reset switch | Q13/Q22/Q14, 1M base R, 10K across cap | Q30/Q32/Q31 | Q53/Q55/Q54 |
| VCO1 attack shaper | Q18, R102 1K, R101 1M, **C24 0.01µ**, D17 | Q23, R163 1K, R162 1M, **C38 0.0068µ**, D31 | Q56, R359 1K, R360 1M, **C101 0.0056µ**, D76 |
| Clipper feed R / diodes | 10K / 1SS133 pairs (D20-21, D22-23, D27-28) | 10K / D38-39, D40-41, D46-47 | 10K / D77-78, D79-80, D85-86 |
| VCA input divider | 2.2K / 47 Ω (R104/R99, R106/R98, R116/R115) | R165/R159, **R167/R160**, R176/R175 | R357/47 Ω (designator illegible), R355/R350, R380/R379 |
| Noise into VCA3 | R114 22K | R177 22K | R387 22K |
| **ENV1** (VCO1) | **C22 0.22µ (T)** via R107 470K | **C36 0.15µ** via R168 470K | **C99 0.15µ** via R354 470K |
| ENV2 into VCA1 | R108 220K | R169 220K | R353 220K |
| **ENV2** (VCO1+VCO2) | **C21 0.68µ, C23 0.68µ** (T), R100 100K, R109 220K | **C35, C37 0.47µ**, R161, R170 | **C98, C100 0.47µ**, R341, R352 |
| DECAY pot + series R | VR11 500K(B) + R111 56K | VR14 + R171 56K | VR17 + R385 56K |
| **ENV3** (VCO3+noise) | **C25 0.056µ** via R110 470K | **C39 0.056µ** via R174 | **C106 0.047µ** via R378 |
| Accent buffer | IC18b: R119 10K, R120 4.7K, R118 220K to −15 V | IC23b: R179, R180, R178 | IC45b: R382, R383, R381 |
| Output amp / LEVEL | IC18a / VR12 50K(B) | IC23a / VR15 50K(B) | IC45a / VR18 50K(B) |

**Note on R167** 🟡. The Service Notes print **R167 = 22K** (MT, VCO2 into VCA2). LT and HT have 2.2K in that position, and the Nava netlist has R167 = 2.2K [NAVA]. Treat 22K as a misprint and use 2.2K.

The (T) mark on C21/C22/C23 denotes tantalum capacitors [SN p.11] 🟢.

### 1.3 VCO core 🟢 topology / 🟡 equations

**Service Notes description** 🟢. The tom VCOs use the snare's circuit ("SNARE, BASS, TOM TOM operate basically in the same manner"). Each VCO "comprises a hysteresis comparator …, inverting buffers configured as voltage-dependent resistor (in IC36 [4069UB]) and an integrator … with Q44 switcher. In this arrangement VCO-1 generates triangle waveform" [SN p.5]. [N909] confirms the tom VCOs are the snare circuit with different capacitors.

**How it runs** 🟡 (derived from [SN p.11]):

- Comparator (e.g. IC15a): its + input is `V_out·100k/(100k+100k)`, so the thresholds are **±V_sat/2 ≈ ±6.75 V** with M5218 V_sat ≈ 13.5 V. Its − input follows the integrator output through 100K.
- Comparator high → paralleled 4069 inverters output **VSS** (negative) → 47K → inverting integrator ramps **up** at `|VSS|/(47k·C)`.
- Comparator low → inverters output **VDD** → integrator ramps **down** at `VDD/(47k·C)`.
- Triangle amplitude: ≈13.5 V p-p.

```
T = 13.5 V · 47k · C · (1/VDD + 1/|VSS|)          f = 1/T
steady state (|VSS| = VDD):   f = VDD / (27 V · 47k · C)
```

**Frequency ratios** 🟢 calc. All three VCOs of a tom share one 4069 package and so one VDD/VSS, with identical 47K and comparator resistors. Their ratios are therefore fixed by the capacitors:

- LT: VCO2 : VCO1 : VCO3 = 1 : 1.500 : 2.750
- MT: 1 : 1.500 : 2.700
- HT: 1 : 1.467 : 2.683

A Mod Wiggler analysis gives the same LT ratios "VCO3:VCO1:VCO2 = 1:1.5:2.77" (search snippet; thread blocked: https://modwiggler.com/forum/viewtopic.php?t=222069) 🟡.

**TUNE → VDD** 🟢 calc. VR10 is a linear 10K between R113 68K (to +15 V) and R112 10K (to GND), buffered by IC14a:

```
VDD(t) = 15 V · (10k + 10k·t) / 88k = 1.705 V … 3.409 V   (t = knob 0..1)
```

So frequency is **linear in the knob and spans exactly one octave** in the ideal model.

**Steady-state frequencies** (ideal formula, V_sat = 13.5 V) 🟡:

| Tom | VCO | f at TUNE min / centre / max (Hz) |
|---|---|---|
| LT | VCO2 (fundamental, long) | 40.7 / 61.1 / 81.4 |
| LT | VCO1 (×1.5) | 61.1 / 91.6 / 122.1 |
| LT | VCO3 (×2.75, short) | 111.9 / 167.9 / 223.9 |
| MT | VCO2 | 49.7 / 74.6 / 99.5 |
| MT | VCO1 | 74.6 / 111.9 / 149.2 |
| MT | VCO3 | 134.3 / 201.5 / 268.6 |
| HT | VCO2 | 61.1 / 91.6 / 122.1 |
| HT | VCO1 | 89.5 / 134.3 / 179.1 |
| HT | VCO3 | 163.8 / 245.7 / 327.6 |

Between toms, VCO2 runs MT/LT = 1.222 and HT/LT = 1.500.

**Cross-checks against measurements:**

- [WIN] fitted a real mid tom as "two phase-locked rounded triangles at … 92.7 and 56.9 Hz (1:1.63)" at an unknown TUNE setting. The lower tone sits inside my MT VCO2 range. The 1.63 ratio, against 1.5 nominal, is within the stack-up of two ±5–10 % capacitors 🟡.
- [LEM] reports the toms are "46–80 ¢ off RMS" with the schematic's values (14–20 ¢ after fitting), and that "another unit's toms sit 14–92 cents higher". So expect **tens of cents of unit spread** and calibrate 🟢 (measurement by others).

**Second-order effects** 🟡:

- The 4069UB channel resistance at these low supplies (VDD−VSS = 3.4–7 V) adds a few hundred Ω to a few kΩ in series with 47K. This lowers the frequency slightly, most at minimum TUNE. It is the service notes' "voltage-dependent resistor". Model it as `R_eff = 47k + R_on(VDD−VSS)`, a 1–5 % correction (🔴 magnitude).
- D16 (18 V zener) only clamps VDD−VSS above 18 V, which never happens at stock values.

### 1.4 Pitch envelope (ENV4) 🟢 topology / 🟡 numbers

**Charging** 🟢. During the 2 ms trigger, Q15 (PNP, emitter to +15 V via R91 100 Ω) pulls the shared "reset" net to ≈+15 V. That net charges C16 and C17 through D15/D14 to ≈14.4 V [SN p.11, NAVA: Q15.C → D13/D14/D15/D17/D32/D33/R72/R74/R76].

**Not accent dependent.** The amplitude does not depend on accent. Whittle makes the same point for the snare: the pulse gives "a peak frequency which depends on the Tune pot setting, and is not affected by the accent level" [RW p.2].

**Discharge.** The caps discharge only into the virtual ground of the IC14b summer:

```
τ_fast = R61·C17 = 470k·0.047µ = 22.1 ms    weight R64/R61 = 0.213
τ_slow = R60·C16 = 2.2M·0.1µ   = 220 ms     weight R64/R60 = 0.0455
|VSS|(t) = VDD + 14.4·(0.213·e^(−t/22.1ms) + 0.0455·e^(−t/220ms))
```

The same values apply to all three toms 🟢 calc.

**Effect on pitch** 🟡. Only the VSS slope steepens, so the triangle becomes **asymmetric during the sweep**. Its rise fraction is 0.29 at t = 0 at centre TUNE, against 0.5 at rest, so the attack carries extra even harmonics.

Pitch above steady state (same for all VCOs, since it is a common factor):

| t after trigger end | TUNE min | TUNE centre | TUNE max |
|---|---|---|---|
| 0 ms | +7.3 st | +6.1 st | +5.2 st |
| 10 ms | +6.2 | +5.0 | +4.2 |
| 22 ms | +5.0 | +3.9 | +3.2 |
| 50 ms | +3.1 | +2.3 | +1.8 |
| 100 ms | +1.9 | +1.3 | +1.0 |
| 220 ms | +1.1 | +0.8 | +0.6 |
| 500 ms | +0.3 | +0.2 | +0.2 |

**Cross-check.** [WIN] measured the MT upper tone at 106 Hz over 20–100 ms and 96.5 Hz over 100–300 ms (+1.6 st between windows). The table predicts ≈+1.6 st between those windows' averages at centre TUNE 🟡.

### 1.5 Reset / sync 🟢 ([SN p.4 "SYNC"], [N909], [NAVA])

During the 2 ms TRIG:

- The +15 V reset net drives each comparator's − input high through D13 and 10K, so the comparator output goes low.
- It turns on Q13/Q22/Q14 through 1M, which shunt each integrator capacitor with 10K. Each integrator becomes an inverting amp with gain −10k/47k, so its output is held at ≈ −0.21·VDD (≈ −0.36 … −0.73 V).

When TRIG ends, all three VCOs restart together, near zero and ramping negative. [N909]: "a positive pulse at the bases of Q30,31,32, discharging C32,33,34 and resetting VCO's to sync them together." 🟡 The audible note therefore starts about 2 ms after the trigger edge, with all partials phase-aligned.

### 1.6 Waveshapers 🟢 topology / 🟡 behaviour

**Diode clipper** (all VCOs). The triangle (±6.75 V) drives R 10K into antiparallel 1SS133 diodes. The node is also loaded by the 2.2K + 47 Ω VCA divider. Thevenin model:

```
v_th = 0.184·v_tri     R_th = 1.84 kΩ
v_d  solves  v_d + R_th·2·I_s·sinh(v_d/(n·V_T)) = v_th
```

1SS133 starting values: I_s ≈ 2–4 nA, n ≈ 1.8 🔴. The result clips to about ±0.55–0.65 V and is clipped for roughly half of each cycle: a rounded trapezoid / "near sine" [N909: "diode clipper … to get sine waves"]. The snare's equivalent node is annotated "0.6V" on the schematic [SN p.11] 🟢.

**VCO1 attack shaper (Q18 / Q23 / Q56).**

- D17 charges C24 from the reset net during TRIG. C24 then drives Q18's base through R101 1M, so Q18's drive fades with **τ = 10 ms (LT), 6.8 ms (MT), 5.6 ms (HT)** 🟢 calc.
- While on, Q18 puts R102 1K in parallel with R103 10K, so the clipper is driven ≈10× harder and VCO1 is nearly square.
- [N909]: "a slow change from square (low resistance in collector-emitter path, hard clipping) to sine (softer clipping)". The block diagram draws "∿ → ⊓ / ∿ … ON/OFF" [SN p.4] 🟢.
- 🟡 Q18 conducts better in forward than reverse mode, so the early square is asymmetric.
- Model it as a source resistance `R_src(t) = 1 / (1/10k + g(t)/1k)` with `g(t) = e^(−t/τ_s)` 🟡.

### 1.7 VCAs and amplitude envelopes 🟢 topology / 🟡 numbers

| Partial | VCA base drive (I_B) | Envelope τ / shape |
|---|---|---|
| VCO1 (×1.5) | `(V_C22−0.6)/470k + (V_C23−0.6)/220k` | ENV1 τ = R·C = **103 ms LT, 70.5 ms MT/HT**, instant attack; plus ENV2 |
| VCO2 (×1) | `(V_C23−0.6)/220k` | ENV2: two-pole, slow attack, DECAY-controlled |
| VCO3 (×2.7) + noise | `(V_C25−0.6)/470k` | ENV3 τ = **26.3 ms LT/MT, 22.1 ms HT** |

**VCO1 also follows ENV2** 🟢. R108/R169/R353 220K connect VCA1's base to the ENV2 node [SN p.11; NAVA: Q19.B ↔ R107 470K + R108 220K]. Two partials therefore sustain (1 : 1.5), which matches [WIN]'s two sustained tones. [N909] says "you hear just one oscillator after some milliseconds" for long decays; the schematic contradicts this.

**ENV2 network** 🟢 topology:

- Q17 charges C21 through D19.
- C21 discharges to GND through `R_dis = R111 56k + VR11 (0…500k, linear rheostat)`.
- C21 feeds C23 through R100 100K. C23 feeds the two bases through 220K each.

Simulated with a 10 V accent pulse, gain ∝ I_B 🟡:

| DECAY knob | R_dis | LT peak / −20 dB / −60 dB | MT, HT peak / −20 dB / −60 dB |
|---|---|---|---|
| 0 | 56k | 34 / 132 / 153 ms | 24 / 91 / 106 ms |
| 0.5 | 306k | 53 / 304 / 417 ms | 37 / 210 / 288 ms |
| 1 | 556k | 58 / 372 / 551 ms | 40 / 257 / 381 ms |

**ENV2 has a slow attack (peaks after 24–58 ms).** The fundamental VCO2 fades in while VCO1 (ENV1, instant), VCO3 and the noise carry the attack. The scope icon next to ENV2 on the schematic shows the rounded rise [SN p.11] 🟢.

**Envelope peak voltages** 🟢 topology, 🟡 numbers. All of ENV1/2/3 charge to `V_pulse − 0.6 V`, where

```
V_pulse = min(3.17·V_acc + 0.68 V, ≈13.5 V)
```

This follows from IC18b: gain 1 + 10k/4.7k + 10k/220k, plus a 0.68 V offset from R118 220K to −15 V at the inverting input [NAVA: IC18 −IN ↔ R118, R119, R120].

**Service Notes scope** [SN p.9] 🟢:

- "LT with accent" (0.5 V/div) shows a squarish first half-cycle with a labelled "noise" spike.
- "w/o accent" shows roughly 2–2.5× less amplitude (my reading of the drawing).
- At 50 ms/div, LT rings longer than MT/HT.
- [LEM] reads the notes' traces as ≈5.8 dB of LT accent.

### 1.8 Tom noise (shared by all three toms) 🟢 topology / 🟡 numbers

**Path** [SN p.11 "TOM NOISE"; NAVA]:

```
NOISE (LFSR, 0/15 V) ─R190 22k─┬─C161 4.7n─GND          (1-pole LP, 1.54 kHz)
                               └─C51 4.7n─┬─C52 4.7n─┬─ IC27b (unity buffer)
                                          R191 10k   R192 220k                (Sallen-Key HP: f0 722 Hz, Q 2.35)
                                          └► out     GND
IC27b out ─┬─ C53 0.047µ ─ R195 1k ─┬─ R199 47Ω ─ GND       (HP 3.2 kHz, ×0.045) ─► Q33 collector  [burst VCA]
           │                        Q33 base ◄─ R200 100k ◄─┬─ R198 100k ◄─ C54 ◄─ D45/D44/D26 (LT/MT/HT accent pulses)
           │                                                └─ Q34 (on while any tom TRIG via D1–D3) shorts the drive
           └─ R194 47k (100k from SN 426700) ─┐                              constant noise feed
                              Q33 emitter ────┴─► IC27a (− in), R193 22k feedback ─► TOM NOISE bus
TOM NOISE bus ─► R114 / R177 / R387 22k ─► each tom's VCA3 collector node (with VCO3 via 2.2k, 47 Ω to GND)
```

**What it does** 🟡:

- **Constant part.** Filtered noise (−R193/R194 = −0.47, or −0.22 after SN 426700) is always present on the bus. Each tom passes it only through its own VCA3, so it is gated by that tom's **ENV3** (22–26 ms).
- **Burst part.**
  - C54 charges to the accent pulse level during TRIG while Q34 holds Q33 off.
  - When TRIG ends, at the same moment the VCOs restart, C54 discharges into Q33's base through 200K.
  - The result is a **≈1 ms high-passed noise click**: τ = 200k·C54 = **0.94 ms** (0.44 ms on early units).
- This is the "noise" spike in the scope figure [SN p.9]. [N909]: "VCO-3 signal is also mixed with Tom Noise before reaching the VCA. This causes a more natural sound in the attack phase."

**Change at SN 426700** 🟢 [SN p.7]: "TOM Noises Capacitor C54. From 0.0022uF to 0.0047uF. R194 47k to 100k. This change will emphasize attack of TOM TOMs." The longer burst and halved constant noise give a stronger click relative to the body.

**Level estimate** 🔴. The noise reaching each VCA3 collector is roughly −20 dB below VCO3. The burst's collector drive (tens of mV) pushes Q33's exponential hard, so the burst is rectified and gritty. Calibrate against recordings.

### 1.9 Front-panel controls 🟢 (electrical), 🟡 (mapping)

| Control | Electrical function | Mapping (knob k ∈ 0..1) |
|---|---|---|
| TUNE (VR10/13/16, 10K B) | Sets VDD (= −VSS at rest) of the 4069 → all 3 VCO slopes | `VDD = 1.705·(1+k)` V; f ∝ VDD (≈1 octave) |
| DECAY (VR11/14/17, 500K B) | Discharge R of the ENV2 first capacitor (C21/C35/C98) | `R_dis = 56k + 500k·k` |
| LEVEL (VR12/15/18, 50K B) | Feedback R of the output transimpedance amp | `R = 50k·k`, so output ∝ k |

There are no internal trimmers in the tom circuits [SN p.11]. Tune-range mod (Korn): "Tom Tune Range extended R112 10k Original parallel 4,7k and R113 68k orig parallel ca. 30k" (https://jacobkorn.de/news/roland-tr-909-tunedecay-mods-firmware-upgrade.html). This confirms R112/R113 set the range 🟢.

### 1.10 Accent summary 🟡

- Accent scales ENV1/2/3 and the noise burst, so it sets level and attack-noise amount. Because the transistors only conduct above V_BE (I_B ∝ V−0.6), the effective decay to a given absolute level is slightly longer when accented.
- Accent does **not** affect pitch (ENV4), the VCO1 square-attack timer or the VCO reset 🟢 (these hang off Q15's unaccented pulse [NAVA]).
- 🔴 The service-notes trace shows a large attack spike with accent, so the burst scaling with accent is audible.

### 1.11 DSP recipe — toms

Run at **2× oversampling** (192 kHz-class internal rate is luxurious but not needed).

- Triangle corners are already compressed by the diode log-curve.
- The VCO1 square attack and the exponential VCA create harmonics that alias at 1×.
- Alternative: 1× with exact corner timing for the triangle, first-order ADAA on the diode clipper and the VCA exponential.

```cpp
// ---------- per-tom constants ----------
struct TomConsts { double C1, C2, C3, Cenv1, Cenv3, Cenv2 /*C21=C23*/, Cshape; };
// LT: {0.022e-6, 0.033e-6, 0.012e-6, 0.22e-6, 0.056e-6, 0.68e-6, 0.01e-6}
// MT: {0.018e-6, 0.027e-6, 0.010e-6, 0.15e-6, 0.056e-6, 0.47e-6, 0.0068e-6}
// HT: {0.015e-6, 0.022e-6, 0.0082e-6, 0.15e-6, 0.047e-6, 0.47e-6, 0.0056e-6}
const double Rint = 47e3, Vth = 6.75 /*=Vsat/2*/, VT = 0.02585, VBE = 0.6;

// ---------- state ----------
double V16, V17;            // pitch-env caps
double tri[3]; bool up[3];  // VCO integrators + comparator state
double Vshape;              // C24 (VCO1 attack-shaper timer)
double Ve1, Ve3, VeA, VeB;  // ENV1 (C22), ENV3 (C25), ENV2 (C21, C23)
double trigLeft;            // remaining reset time (2 ms)

void noteOn(double Vacc /*0..5 V from accent DAC*/) {
  trigLeft = 2e-3;
  double Vp = std::min(3.17*Vacc + 0.68, 13.5) - 0.6;  // accented pulse minus diode
  Ve1 = std::max(Ve1, Vp); Ve3 = std::max(Ve3, Vp); VeA = std::max(VeA, Vp);
  V16 = V17 = 14.4; Vshape = 14.4;                     // unaccented +15 V pulse minus diode
  tomNoiseBus.burst(Vp);                                // shared C54 (see below)
}

double process(double dt, double knobTune, double knobDecay, double knobLevel, double noiseBus) {
  double VDD = 15.0 * (10e3 + 10e3*knobTune) / 88e3;
  double VSS = VDD + 0.0455*V16 + 0.2128*V17;          // magnitude of the negative rail
  if (trigLeft > 0) {                                   // RESET: VCOs held, envelopes charged
    trigLeft -= dt;
    for (int i = 0; i < 3; ++i) { tri[i] = -0.213*VDD; up[i] = false; }
  } else {
    V16 *= exp(-dt/0.220); V17 *= exp(-dt/0.0221);
    const double C[3] = {k.C1, k.C2, k.C3};
    for (int i = 0; i < 3; ++i) {                       // slope-switching triangle; do the corner
      double s = (up[i] ? VSS : -VDD) / (Rint*C[i]);    // with sub-sample accuracy (reflect overshoot)
      tri[i] += s*dt;
      if (up[i] && tri[i] >= Vth)   { up[i] = false; tri[i] = Vth - (tri[i]-Vth)*VDD/VSS; }
      if (!up[i] && tri[i] <= -Vth) { up[i] = true;  tri[i] = -Vth + (-Vth-tri[i])*VSS/VDD; }
    }
    Vshape *= exp(-dt/(1e6*k.Cshape));
  }
  // --- waveshapers (Thevenin + antiparallel diodes; Newton or table/ADAA) ---
  double g   = std::max(0.0, (Vshape-0.6)/13.8);          // Q18 drive 0..1 (approx.)
  double Rs1 = 1.0/(1.0/10e3 + g/1e3);
  double vd1 = diodeClip(tri[0], Rs1, 2247.0);            // returns diode node voltage
  double vd2 = diodeClip(tri[1], 10e3, 2247.0);
  double vd3 = diodeClip(tri[2], 10e3, 2247.0);
  // --- VCA collector nodes ---
  double vc1 = vd1*47.0/2247.0, vc2 = vd2*47.0/2247.0;
  double vc3 = (vd3/2.2e3 + noiseBus/22e3) * 45.9;        // 47||2.2k||22k
  // --- envelopes (capacitors discharge into the bases) ---
  double ib1a = std::max(Ve1-VBE,0.0)/470e3, ibB = std::max(VeB-VBE,0.0)/220e3;
  double ib3  = std::max(Ve3-VBE,0.0)/470e3;
  double Rdis = 56e3 + 500e3*knobDecay;
  Ve1 += -dt*ib1a/k.Cenv1;
  Ve3 += -dt*ib3 /k.Cenv3;
  double iAB = (VeA-VeB)/100e3;
  VeA += dt*(-VeA/Rdis - iAB)/k.Cenv2;
  VeB += dt*( iAB - 2.0*ibB)/k.Cenv2;                     // two 220k loads: VCA1 + VCA2
  // --- saturated-transistor VCAs (section 0.3) ---
  auto vca = [&](double ib, double vc){ return Kvca*ib*(exp(vc/VTeff) - 1.0); };
  double isum = vca(ib1a + ibB, vc1) + vca(ibB, vc2) + vca(ib3, vc3);
  return -isum * (50e3*knobLevel);                        // IC18a, LEVEL rheostat
}
```

```cpp
// Shared TOM NOISE bus (one instance for LT/MT/HT)
struct TomNoiseBus {
  double Vc54 = 0, trigHold = 0;  // C54 burst cap; Q34 holds Q33 off while any TRIG is high
  void burst(double Vp) { Vc54 = std::max(Vc54, Vp); trigHold = 2e-3; }
  double process(double dt, double lfsr0to15) {
    double x  = lp1_1539Hz(lfsr0to15);
    double hp = skHP_722Hz_Q2_35(x);                       // unity-gain Sallen-Key HP
    double ib = 0;
    if (trigHold > 0) trigHold -= dt;
    else { ib = std::max(Vc54-0.6, 0.0)/200e3; Vc54 -= dt*ib/C54; }   // C54 = 4.7n (late) / 2.2n (early)
    double vc = hp1_3234Hz(hp) * 47.0/1047.0;
    double i33 = Kvca*ib*(exp(vc/VTeff) - 1.0);
    return -22e3 * (i33 + hp/R194);                        // R194 = 100k (late) / 47k (early)
  }
};
```

**Calibration knobs to expose internally:**

- `Kvca` (β_R) and `VTeff` (sets the VCA asymmetry; target 1.08–1.18 negative/positive [WIN]).
- Per-tom VCO cap tolerances (ratio 1.5 → about 1.63 seen in [WIN]).
- V_sat, LFSR level, and a "board revision" switch (early/late C54, R194).

---

## 2. Rim shot

### 2.1 Signal flow 🟢 ([SN p.4 block diagram]: "IC48a F1, IC49a F2, IC49b F3 Band Pass Filter → Clipper D91 D92 → VCA Q65 → High Pass Filter IC50b"; [SN p.11]; [NAVA])

```
RIM TRIG (5 V, 2 ms) ─C111 0.018µ─┬─ D89 ─ R396 22k ─┬─ R395 22k ─ GND
                                  │                  └─► + inputs of IC48a, IC49a, IC49b   (excitation ≈ 2.2 V spike, τ≈0.3 ms)
                                  └─ R399 22k/R398 10k ─► Q63 ─► Q64 (PNP, emitter = IC48b accent buffer ×3.13)
                                                                  └─ R401 2.7k ─► C119 0.047µ = ENV ─ R403 1M ─► Q65 base
IC48a: + = exc, bridged-T feedback C113/C112 0.01µ, R394 2.2k, R407 470k  ─► F1 ─ R408 12k ──┐
IC49a: + = exc, bridged-T feedback C116/C115 0.027µ, R411 2.2k, R414 330k ─► F2 ─ R415 12k ──┼─┬─ D91/D92 (±0.6 V) ─ R423 12k ─┬─ R418 680Ω ─ GND
IC49b: + = exc, bridged-T feedback C118/C117 0.0047µ, R404 2.2k, R416 470k ─► F3 ─ R417 ─────┘                               └─► Q65 collector
                                          (R417 = 12k; 3.3k from SN 415300)
Q65 emitter ─► IC50a (−) ── VR19 LEVEL 100k(B) ∥ C120 220p ─► C121/C122 0.01µ, R422 22k, R420 220k, R419/R421 4.7k, IC50b (×2) ─► RIM SHOT OUT
```

### 2.2 Excitation 🟢 topology / 🟡 numbers

- The **rising edge** of the 5 V trigger passes C111 and D89. It reaches the + inputs through the 22K/22K divider as a positive spike of ≈(5 − 0.6)/2 ≈ **2.2 V** that decays with τ ≈ C111·(R396+R395 ∥ R399 path) ≈ **0.3 ms**.
- The falling edge is blocked by D89.
- [N909]: "When TRIG is applied, oscillators 1,2,3 get a positive pulse from D89 and start oscillation." 🟢
- **The excitation is not accent dependent** 🟢 (accent only reaches Q64/C119).

**Calibration check** 🟡. A 2.2 V, 0.3 ms exponential spike into the three linear resonators gives 33 / 16 / 45 V p-p. The schematic's own annotations read **F1 30 V p-p, F2 15 V p-p, F3 30 V p-p** [SN p.11 rim-shot section]. So F2 matches, and F1 and F3 are **limited by the op-amp rails (±13.5–14 V)**. Rail saturation is part of the stock sound.

### 2.3 Resonators 🟢 values / 🟡 derivation

Each resonator is an op-amp with a bridged-T (two equal capacitors C in series from output to − input, R2 = 2.2K from their midpoint to GND, R1 across them). The excitation drives the + input. With the − input unloaded:

```
G(s) = V_out/V_+ = 1 + (s/(R2·C)) / (s² + s·2/(R1·C) + 1/(R1·R2·C²))
f0 = 1/(2π·C·√(R1·R2))      Q = ½·√(R1/R2)      amplitude decay τ = R1·C
band-pass peak gain = R1/(2·R2);   impulse response amplitude = (input area)/(R2·C)
```

The output therefore carries the excitation spike itself (the "1 +" term) plus a decaying sinusoid. [N909] gives the same Q formula: "Q=(sqrt(R1/R2))/(sqrt(C1/C2)+sqrt(C2/C1))".

| | C | R1 | f0 (calc) | Q | τ = R1·C | T60 | Schematic annotation [SN p.11] | [N909] |
|---|---|---|---|---|---|---|---|---|
| F1 (IC48a) | 0.01µ | 470K (R407) | **494.9 Hz** | 7.31 | **4.70 ms** | 32 ms | "T1 ≈ 2 ms, 30 V p-p, 20 ms" | 500 Hz |
| F2 (IC49a) | 0.027µ | 330K (R414) | **218.8 Hz** | 6.12 | **8.91 ms** | 62 ms | "T2 ≈ 4.5 ms, 15 V p-p, 25 ms" | 220 Hz |
| F3 (IC49b) | 0.0047µ | 470K (R416) | **1053 Hz** | 7.31 | **2.21 ms** | 15 ms | "T3 ≈ 1 ms, 30 V p-p, 5 ms" | 1000 Hz |

**Disagreement** 🟡. Roland's annotated T values are almost exactly **half** the R1·C amplitude time constant. They may be energy time constants (τ/2), or a different convention. Use τ = R1·C for the poles, which is mathematically determined, and check against a recording.

Replicant909 claims "250 Hz, 495 Hz, 1580 Hz" (https://github.com/DanimanX/Replicant909). That is not supported by the components. The same README also mis-describes the toms as bridged-T resonators, so treat it as unreliable.

### 2.4 Mixer / clipper 🟢 topology / 🟡 numbers

The three outputs sum through 12K / 12K / R417 into the D91/D92 antiparallel pair, which is also loaded by R423 12K + R418 680 Ω. Open-circuit weights before the diodes:

- **Early (R417 = 12K):** 0.253·(F1+F2+F3).
- **Late (R417 = 3.3K):** 0.152·F1 + 0.152·F2 + 0.552·F3. So F3 (1 kHz) is 3.6× louder relative to F1/F2.

**Revision** 🟢 [SN p.7]: "415300. RIM SHOT Resistor R417. From 12k to 3.3k. For giving the voice more realistic sound." The p.9 scope figure shows both waveforms at 2 ms/div: R417 = 3.3K is visibly brighter.

With ±13 V resonator outputs the diodes are driven hard, so the first ≈10 ms is close to a **square wave of the summed signal**. That is the gritty/clicky part. After that, F2's tail (τ 8.9 ms) decays through the soft knee 🟡.

The VCA collector sees `v_node·680/12680 = 0.054·v_node` ≈ ±32 mV (≈±1.25 V_T). The exponential VCA is driven harder than in the toms, adding more asymmetric distortion 🟡.

### 2.5 VCA, envelope and output 🟢 topology / 🟡 numbers

**Envelope.**

- Q63 turns on during the C111 spike, so Q64 conducts and C119 charges through R401 2.7K (τ 0.13 ms) to ≈0.85·V_pulse, with `V_pulse = 3.13·V_acc` (IC48b: R406 10K/R397 4.7K).
- C119 then discharges into Q65's base through R403 1M: **τ = 47 ms**, gain ∝ (V − 0.6).
- Because the clipper output is close to constant amplitude, the audible envelope is about 10 ms of plateau, then F2's decay. This matches the tapering envelope drawn in the scope figure (≈12–15 ms total) [SN p.9] 🟡.

**Output.**

- IC50a with VR19 100K(B) ∥ 220 pF is a transimpedance stage with a 1-pole LPF at 1/(2π·R·220p): 14.5 kHz at mid level, 7.2 kHz at max.
- IC50b network (C121 = C122 = 0.01µ, R422 22K from their junction to the inverting node, R420 220K, R419 = R421 = 4.7K, gain 2) is a high-pass with **−3 dB ≈ 85 Hz**: −2.5 dB at 100 Hz, −1.3 dB at 220 Hz (calc).
- **Disagreement on which stage feeds the jack** 🟡:
  - The schematic and Nava take the jack from the high-pass stage IC50b [SN p.4, p.11; NAVA: RM_OUT = op-amp output with R421].
  - [LEM] states: "Output comes from IC50a, not the drawn IC50b, per five units' waveforms."
  - Offer both (difference: +6 dB and a gentle 85 Hz HP).

### 2.6 Controls, trimmers, accent

- LEVEL only (VR19, 100K B, linear rheostat). No internal trimmers 🟢 [SN p.11].
- Accent (shared RS/CP D/A) scales only the VCA envelope, so it changes level and not timbre 🟢 topology.
- The rim also drives TRIG OUT, "Rim Shot: +14V, 20 ms pulse", through Q66/Q67 [SN p.1 specifications, p.7]. This is not part of the audio.

### 2.7 Variation and mods

- [N909]: "frequency depends on every resistor (5% types used) and every capacitor … can cause large differences between the same sound from machine to machine." 🟡
- Korn's mod "RIM Tune R414 (1M rev log)" (https://jacobkorn.de/news/roland-tr-909-tunedecay-mods-firmware-upgrade.html) confirms R414 sets F2. Its frequency goes as 1/√R414 and its decay as R414 🟢 calc.
- [LEM]: Roland's own TR-909 plugin has a "rim shot tail … half as long as the real unit's."

### 2.8 DSP recipe — rim shot

Use **4× oversampling**, because op-amp rail clipping and a hard diode clipper act on 0.2–1 kHz content. Alternatively 2× with ADAA on the clipper.

```cpp
// Excitation: 2.2 V exponential spike (tau 0.3 ms) on trigger; not accent dependent.
// Resonators: simulate the real feedback structure so rail clipping happens INSIDE the loop:
//   the passive bridged-T (states: the two capacitor voltages) is driven by v_out;
//   ideal op-amp => choose v_out so that the bridged-T output node equals v_plus;
//   then clamp v_out to ±Vrail (≈13.5 V) and advance the network states with the clamped v_out.
struct BridgedTRes {
  double C, R1, R2 = 2.2e3, vC1 = 0, vC2 = 0;           // trapezoidal/implicit integration of 2 caps
  double step(double vplus, double dt) {
    // solve linear 2-state system for unclamped vout given vplus (precompute matrices per fs);
    double vout = solveVoutForMinusEqualsPlus(vplus);
    vout = std::clamp(vout, -13.5, 13.5);               // or a soft rail model
    advanceStates(vout, dt);
    return vout;
  }
};
// F1 {0.01e-6, 470e3}, F2 {0.027e-6, 330e3}, F3 {0.0047e-6, 470e3}

double process(double dt) {
  double x  = excite.next(dt);                          // 2.2*exp(-t/0.3ms)
  double y1 = F1.step(x,dt), y2 = F2.step(x,dt), y3 = F3.step(x,dt);
  double R3 = lateRevision ? 3.3e3 : 12e3;
  // mixer node with antiparallel diodes and 12.68k load: Newton on
  //   (y1-v)/12k + (y2-v)/12k + (y3-v)/R3 = v/12.68e3 + 2*Is*sinh(v/(n*VT))
  double v  = solveDiodeNode(y1, y2, y3, R3);
  double vc = v * 680.0/12680.0;
  double ib = std::max(Venv - 0.6, 0.0)/1e6;  Venv -= dt*ib/0.047e-6;   // Venv set to 0.85*3.13*Vacc at trigger
  double i  = Kvca*ib*(exp(vc/VTeff) - 1.0);
  double a  = lp1(-i * 100e3*level, 1.0/(2*M_PI*std::max(100e3*level,1.0)*220e-12)); // IC50a
  return useIC50bHP ? hp_IC50b(a) /* ×2, −3 dB 85 Hz */ : a;
}
```

---

## 3. Hand clap

### 3.1 Signal flow 🟢 ([SN p.4]: "Band Pass Filter → VCA IC30 ← SAW TOOTH ENV (IC29, Q40, Q38); → VCA Q37 ← ENV (C61); → Amp IC28"; [SN p.11]; [NAVA])

```
NOISE (LFSR 0/15 V) ─R208 47k─► IC26b MFB band-pass (C42=C43 4.7n, R209 10k, R207 150k)  f0 963 Hz, Q 2.13, gain −1.6
   │
   ├─ C56 0.022µ ─ R202 39k ─┬─ R201 1k ─ GND         (HP 181 Hz, ÷40)
   │                         └─► IC30 BA662A OTA (−in; +in via R236 1k to GND)
   │                                 I_ABC ◄─ Q38 (2SA798 dual PNP exp-converter) ◄─ ENV1 "sawtooth" (C65) & TM trimmer
   │                                 out ─┬─ R237 82k ─ GND
   │                                      └─ C58 1n ──────────┐     (current split = HP 1.94 kHz)
   └─ C55 0.47µ ─ R204 1k ─┬─ C57 0.47µ ─ GND                 │     (LP ≈ 440 Hz)
                           └─ R205 3.3k ─┬─ R203 47Ω ─ GND    │
                                         └─► Q37 collector    │
                          Q37 base ◄─ R234 470k ◄─ C61 0.1µ ◄─ R233 470k ◄─ C59 0.1µ ◄─ D52 ◄─ Q36 (accent pulse)
                          Q37 emitter ───────────────────────┴─► IC28a (−) ── VR20 LEVEL 50k(B) ─► HAND CLAP OUT
```

[N909] summarises it: "The filtered noise is divided into two parts. The first part passes through a VCA (IC 30) which is controlled by a special envelope (ENV-1) … It simulates clapping of several hands … The second part also passes through a VCA (Q37), which is controlled by a simple envelope … It sounds like a reverb. Both parts are mixed and amplified by IC28a."

### 3.2 Noise and band-pass 🟢 values / 🟡 calc

**Noise input.** The clap takes the **raw LFSR output** (0/+15 V CMOS square-ish random bits) through R208 47K. The NOISE net is IC33 (4006) output → R10 (BD), R190 (tom noise), R208 (clap), R286 (snare) [NAVA]. Whittle: "the raw 0 to 15V digital noise signal" [RW p.5]. The DC offset is blocked by the band-pass.

**One shared noise generator.** All voices get the **same noise sequence at the same time**. A Nava add-on "secondary noise source board" exists because a shared source "gets rid of the phasing between the clap and snare if triggered at the same time" (http://www.e-licktronic.com/forum/viewtopic.php?f=26&t=772) 🟢 (user report). **Model one shared LFSR**, not one per voice. LFSR polynomial and clock (x³¹+x¹³+1, ≈300–455 kHz) are in `01-bass-snare.md §2.3`.

**MFB band-pass** (equal C, R1 = 47K, R2 = 10K, R3 = 150K):

```
f0 = 1/(2π·C·√(R3·(R1∥R2))) = 962.9 Hz      Q = ½·√(R3/(R1∥R2)) = 2.13      centre gain = −R3/(2·R1) = −1.60
```

- [WG] also uses "a nominal 963 Hz" from IC26b's components.
- Other figures: Oden on KVR computed "1140 Hz and Q of 1.95" (https://www.kvraudio.com/forum/viewtopic.php?t=466450). Replicant909 uses 1180 Hz, Q≈1.8.
- My calc matches the components. The higher figures may reflect the pulse path's extra 1.94 kHz high-pass, which moves the pulse path's peak to ≈1.0 kHz and its −3 dB band to 822–1359 Hz.

**Clap-tune mods confirm R207 sets the pitch:**

- Korn: "CLAP Tune R207 (500k lin + 13,7k)" (https://jacobkorn.de/news/roland-tr-909-tunedecay-mods-firmware-upgrade.html).
- e-licktronic users: R207 → 250K pot + 47K.
- Since f0 ∝ 1/√R207 and Q ∝ √R207, tuning up also lowers Q 🟢 calc.

### 3.3 Pulse path: OTA VCA 🟢 topology / 🟡 numbers

**Filtering:**

- **Input.** Band-pass output → HP 181 Hz (C56 with R202+R201) → ÷40 → BA662A inverting input. With an estimated ≈1.4 V RMS band-pass output 🔴, the OTA sees ≈36 mV RMS. Its tanh input stage is moderately saturated.
- **Output.** The OTA output current splits between R237 82K to GND and C58 1 nF into IC28a's virtual ground. This is a **first-order high-pass at 1.94 kHz** on the pulse path only.

**OTA saturation** 🟡. Whittle replaced R201 with a 10K pot ("Intensity"), allowing up to 10× more input. He found the boost "subjectively not that extreme" [RW p.9], consistent with the OTA input already saturating. He also notes that with the signal turned off "we still hear some clicks from the VCA, due to feed-through from the pulses of control current" [RW p.9]. Model a small I_ABC feedthrough term, which C58 differentiates into clicks at each tooth onset 🔴 magnitude.

**Accent** 🟢. Q38's tail resistor R235 15K is fed from **IC26a's output**, the clap accent buffer (gain 1 + 10k/4.7k = 3.13) [NAVA: R235 ↔ IC26.OUT; SN p.11]. So `I_tail ≈ (3.13·V_acc − V_E,Q38)/15k`, where Q38's common emitter sits one V_BE above the lower base (≈ +0.2 V while a tooth is active). Clap pulse loudness therefore scales with accent.

Early units also have R496 100K from IC26a's inverting input to −15 V. The schematic note reads "SN UP to 371499. SURFACE MOUNTED". It adds ≈+1.5 V offset 🟢 reading / 🟡 effect.

### 3.4 The "sawtooth" envelope (ENV1): how the 3–4 claps are made 🟢 netlist / 🟡 operation

**Parts** (IC29 AN6912 quad comparator, open-collector, supplied **V+ = GND, V− = −15 V**; all nodes live between −15 and 0 V) [SN p.11; NAVA]:

| Element | Connection |
|---|---|
| Ladder | R219, R217, R214 4.7K from GND to −15 V → **P = −5 V**, **Q = −10 V** |
| Trigger node T | Q36 collector → R213 22K → T → R218 22K → −15 V. Rest −15 V; during TRIG ≈ (V_accbuf − 15)/2 |
| Comparator a | −: T; +: Q; out → **C62 0.027µ ∥ R229 1M** to GND |
| Comparator b | +: C62; −: P; out (G) → R227 2.7K/R228 5.6K → **H** (= 0.675·G); G → C64 1n → D55/R226 68K → Q40 base |
| Comparator c | −: G; +: P; out → R220 82K to GND and **D54 → E** |
| Comparator d | +: E via R225 1M, plus C63 220p from its own output; −: H; out → R222 10K to GND, R221 18K → **Q40** base |
| Q40 (NPN, emitter −15 V) | collector → R223 330 Ω → **E = C65 0.47µ/50 V** (+ terminal to GND) |
| E → exponential converter | E → R224 470K → Q38 base 1 (R238 15K to GND): **V_B1 = 0.0309·V_E** |
| TM trimmer (10K B, GND…−15 V) | wiper → R494 47K → Q38 base 2 (R230 2.2K to GND): **V_B2 = 0.0447·V_TM** |

**State machine** 🟡. This is my analysis; it agrees with the 808's documented behaviour in [BARA] and the 3/4-tooth observations in [LEM].

1. **Trigger (2 ms).**
   - T rises above Q, so **a** dumps C62 to ≈−14.8 V.
   - **b** sees C62 < P, so its output G goes low (−15 V): the **gate opens**. H = −10.1 V.
   - **c** sees P > G, so it releases. Its output is pulled to GND through R220, which enables a recovery path into E through D54.
2. **First clap.**
   - **d** sees E (0 V) > H (−10.1 V), so it releases and Q40 fires. Q40 dumps C65 through 330 Ω (τ 0.155 ms).
   - C63/R225 hold d released for ≈0.25 ms, so E reaches ≈**−14 V** (the reset depth). V_B1 drops to −0.43 V and Q38 steers current into the OTA: a tooth starts at full level.
3. **Recovery while the gate is open.** E rises toward −0.5 V with **τ = C65·(82k∥485k) = 33 ms**.
   - Above Q38's threshold, I_ABC falls exponentially with **τ_tooth ≈ V_T/(0.0309·dV_E/dt) ≈ 2.6 ms**. This is the "sawtooth" tooth (Whittle: Q38 "functions along the lines of a log to linear converter, to make the sawtooth peaks very high indeed" [RW p.9]).
   - When E crosses H (−10.1 V), d fires Q40 again.
   - **Period ≈ 33 ms·ln((14 − 0.5)/(10.1 − 0.5)) ≈ 11.3 ms.** It is sensitive to reset depth: 8.7–13.6 ms for −13…−15 V.
4. **Gate close.**
   - After TRIG, C62 recovers toward 0 V (τ = R229·C62 = 27 ms). It crosses P (−5 V) at **2 ms + 27 ms·ln 3 ≈ 31.3–31.7 ms**, and **b** releases (H → 0 V).
   - **c** sinks (−15 V), so D54 blocks and E's fast recovery path is cut. E now recovers through R224+R238 only: **τ = 0.47µ·485k = 228 ms**.
   - Since E < 0 = H, **d** never fires again.
   - The last tooth therefore decays slowly, with **τ_tooth ≈ 14–16 ms**: the long final "slap".

**Number of teeth: 3 or 4, depending on the unit** 🟡. With nominal parts the 4th firing (≈33.8 ms) races the gate close (≈31.5 ms). My behavioural simulation gives:

| C65 | C62 | Firings (ms) | Gate closes | Last tooth |
|---|---|---|---|---|
| 0.40µ | 0.027µ | 0, 9.6, 19.2, 28.7 | 31.3 | short, then slow tail from E ≈ −11 V |
| 0.47µ | 0.027µ | 0, 11.3, 22.5 | 31.3 | 3 teeth only |
| 0.47µ | 0.030µ | 0, 11.3, 22.5, 33.8 | 34.6 | **long (1/e 13.7 ms, −20 dB 35 ms)** |
| 0.55µ | any | 0, 13.2, 26.3 | | 3 teeth |

C65 is an electrolytic, so wide tolerance is expected.

**Measurements and secondary sources:**

- "four bursts spaced about 10.7 ms apart … matched to the AudioRealism captures" [WG]. "Triggers four times in rapid succession … roughly 11ms apart" (KVR, https://www.kvraudio.com/forum/viewtopic.php?t=466450).
- The Service Notes scope (10 ms/div) shows three sharp spikes and a fourth longer burst merging into the tail [SN p.9] 🟢.
- [LEM]: "The fourth tooth is 'a spike where three units have a full tooth', and a fourth unit has it 3–12 dB down", and "Roland's software places the fourth burst 3–5 ms late." 🟢 (measurement by others)
- 808 analogue for comparison [BARA]: "A 30 ms pulse is generated … Each cycle lasts 10 ms … After, there's a final uninterrupted discharge lasting 20 ms." The Nava guide calls the 909 clap envelope "identical to that of TR-808" (http://www.e-licktronic.com/img/cms/e-licktronic%20Nava%20TR-909%20clone%20assembly%20guide.pdf) 🟡.
- Tiptop's CP909 clone describes "a special triple-saw envelope generator" (https://www.milkaudiostore.com/us/shop/tiptop-audio-cp909/). Replicant909 uses "3 micro-bursts spaced 10 ms, followed by the main slap" (https://github.com/DanimanX/Replicant909). Both describe the 3 + 1 structure 🟡.

**Recommendation.** Default to **4 teeth at ≈10.7 ms spacing with the 4th long** (most real units). Expose "tooth period" (9.5–12 ms) and "gate length" (30–35 ms) as hidden unit-variation parameters, and let the 3-tooth case emerge.

### 3.5 TM trimmer (internal) 🟢

- 10K B trimmer between GND and −15 V, driving Q38's second base through R494 47K [SN p.11; NAVA TM1].
- Adjustment printed on the schematic: "ADJUSTMENT LEVEL: Center, MULTI OUT 2Vp-p" [SN p.11].
- Electrically it sets the threshold of the exponential converter. It therefore sets **tooth peak level exponentially**: each 26 mV at V_B2 (≈0.58 V at the wiper, ≈4 % of rotation) is a factor of *e*. It also sets **how far the teeth merge**.
  - Whittle: TM "controls the overall level of these pulses, and the degree to which they drive the VCA continually, rather than constituting separate pulses". His added Density pot "ACW … almost no pulses and CW the pulses join to be one long pulse" [RW p.9].
  - Tiptop: the CP909's trimmer "is used to balance between the clap sound and the clap reverb sound" and ships set per the service manual (search snippet; https://www.tiptopaudio.com/manuals/Tiptop_Audio_CP909_ns.pdf).
- [LEM]: "The TM wiper is 25.5 % in the schematic and 30 % fitted … At the measured unit's TM, the clap reads 4.1 Vp-p, against the adjustment's 2", and at 2 V p-p "the clap sits 6 dB under the other voices". **Real units vary by ≈6 dB here.** Expose TM as a hidden "clap intensity" calibration.

### 3.6 Reverb path 🟢 topology / 🟡 numbers

**Signal.** Band-pass output → C55 → R204 1K → C57 0.47µ (LP ≈ **440 Hz**, loaded by R205) → R205 3.3K / R203 47 Ω (÷71) → Q37 collector. The tail is the darker part of the noise: combined peak ≈920 Hz, −3 dB 681–1128 Hz (calc). The collector drive is ≈20 mV RMS (≈0.8 V_T), so the VCA is moderately nonlinear 🔴.

**Envelope.**

- During TRIG, D52 charges C59 0.1µ from Q36's collector, i.e. to the accent-buffer voltage (≈3.13·V_acc) minus a diode [NAVA: D52.A = Q36.C].
- C59 then feeds R233 470K → C61 0.1µ (D53 clamps it ≥ −0.6 V) → R234 470K → Q37's base.
- Two equal RC sections give modes at **τ = 18 ms and 123 ms**.
- Simulated I_B (gain): **peak at ≈44 ms**, −6 dB at ≈148 ms, −20 dB at ≈350 ms (V0 = 10 V).
- 808 analogue: "a smooth, relatively long (100 ms) decay" [BARA].

**Mods** 🟢:

- "C61 … If you replace it with a capacitor that's .02uF, the reverb will get twice as long" (Zifcak via http://www.e-licktronic.com/forum/viewtopic.php?f=26&t=772). That post says C61 is ".01uF", but the Service Notes and Nava both show **0.1 µF**; trust the schematic. One builder adding capacitance in parallel "heard no difference".
- Whittle and Korn disable the reverb by shorting C61 [RW p.9; Korn].

### 3.7 Output, controls, accent

- Both paths sum into IC28a. **LEVEL** = VR20 50K(B) rheostat, so output is linear in the knob 🟢.
- **Internal trimmer: TM** (above). No other clap trimmers 🟢.
- **Accent** (shared RS/CP D/A):
  - Scales the pulse path through I_tail (R235 from IC26a) and the reverb through the C59 peak.
  - Does **not** change tooth timing or count 🟢 topology.
  - The service notes give only one clap trace, so the accent ratio is not documented.

### 3.8 DSP recipe — hand clap

Base rate (1×) is adequate: everything is band-limited noise and the OTA nonlinearity is mild. Use 2× if modelling the OTA tanh and the exponential VCA very accurately. Generate the LFSR at its own clock and box-average into the audio rate (see `01`).

```cpp
// ---- shared input ----
double bp = mfbBP(lfsr0to15V);                 // f0 962.9 Hz, Q 2.13, gain -1.6 (exact biquad from R/C values)

// ---- gate (C62/R229, comparators a,b) ----
if (trigLeft > 0) { V62 = -14.8; trigLeft -= dt; }
else V62 += dt*(0 - V62)/(1e6*0.027e-6);       // tau 27 ms
bool gate = V62 < -5.0;                         // P = -5 V

// ---- sawtooth (C65, Q40, comparators c,d) ----
if (gate) {
  E += dt*(-0.51 - E)/(0.47e-6*70.1e3);         // tau 33 ms via R220 82k || 485k
  if (E > -10.1) fireReset();                   // H = 0.675 * (-15 V)
} else {
  E += dt*(0.0 - E)/(0.47e-6*485e3);            // tau 228 ms, no more firings
}
// fireReset(): drive E toward -15 V through 330 ohm for ~0.25 ms (or set E = Ereset ≈ -14 V)

// ---- exponential converter (Q38) -> OTA ----
double VB1 = 0.0309*E, VB2 = 0.0447*Vtm;        // Vtm = -15*tm, tm calibrated (≈0.7..0.75 for 2-4 Vpp)
double Itail = std::max(VaccBuf - 0.6 - std::min(VB1,VB2), 0.0)/15e3;  // VaccBuf = 3.13*Vacc (+ early offset)
double Iabc  = Itail/(1.0 + exp((VB1 - VB2)/VT));
double vin   = hp1(bp, 181.0)/40.0;
double iota  = Iabc*tanh(vin/(2*VT)) + kFeed*Iabc;  // kFeed: small control feedthrough (clicks), calibrate
double ip    = hp1_current(iota, 1941.0);        // R237/C58 split into the virtual ground

// ---- reverb (C59 -> 470k -> C61 -> 470k -> Q37 base) ----
// on trigger: Vn = max(Vn, VaccBuf - 0.6)
double i1 = (Vn - Vm)/470e3, ib37 = std::max(Vm - 0.6, 0.0)/470e3;
Vn -= dt*i1/0.1e-6;  Vm += dt*(i1 - ib37)/0.1e-6;  Vm = std::max(Vm, -0.6);
double vc37 = lp1(bp, 440.0) * 47.0/3347.0;
double ir   = Kvca*ib37*(exp(vc37/VTeff) - 1.0);

out = -(ip + ir) * (50e3*level);                 // IC28a, LEVEL rheostat
```

**Calibration targets:**

- 4 teeth, ≈10.7 ms apart; 4th long [WG, LEM, SN p.9].
- ≈2 V p-p (service adjustment) to ≈4 V p-p (measured unit) at LEVEL centre [SN p.11, LEM].
- Reverb peak ≈40 ms.

---

## 4. Shared noise generator: how these voices use it 🟢

- **Hardware.** IC31 (4070) RC clock (C47 100p, R184 10K, R185 33K). IC32/IC33 HD14006BP shift registers with XOR feedback, plus start-up kick via D48 [SN p.5, p.11]. The Service Notes describe "a quasi-random noise generator having two shift registers (IC32, IC33) connected in cascade making up 32 stages … Two Ex-OR gates of IC31 clock the shift registers at a higher frequency" [SN p.5]. Taps, period and clock rate: see `01-bass-snare.md §2.3`.
- **Clap.** Raw 0/15 V bits → R208 47K → MFB band-pass. No other conditioning.
- **Toms.** Raw bits → R190 22K → 1.54 kHz LP → 722 Hz Q 2.35 Sallen-Key HP → shared TOM NOISE bus (constant part plus accent-scaled ≈1 ms burst) → each tom's VCA3.
- **Rim shot.** Uses **no noise** 🟢.
- **Sharing.** One sequence feeds BD, SD, toms and clap simultaneously. Correlation between voices, such as clap + snare phasing, is a property of the original 🟢 (user report, e-licktronic forum above).

## 5. Oversampling and implementation notes 🟡

| Voice | Main aliasing sources | Recommendation |
|---|---|---|
| Toms | triangle corners (compressed by diodes), VCO1 square attack (≈10 ms), exponential VCAs, noise burst | 2× (or 1× + exact corner timing + ADAA) |
| Rim | op-amp rail clipping at 0.5–1 kHz, hard diode clipper on ±13 V signals, exponential VCA | 4× (or 2× + ADAA) |
| Clap | OTA tanh, exponential reverb VCA; sharp I_ABC onset (0.15 ms) | 1× fine; 2× optional |

Discretise the linear RC parts by bilinear transform from the analog prototypes, as Werner does for the 808 ("coefficients are calculated with the bilinear transform") [KW14]. Treat diodes and transistor VCAs as memoryless nonlinearities after the linear sections where the topology allows, and solve implicitly (Newton) where it does not: the rim mixer node and the tom diode nodes. Werner's later wave-digital-filter work is a route to a fully coupled model [KWD].

## 6. Open questions and unknowns

1. **Ⓢ transistor marking** on all VCA transistors: meaning not found in the drawing legend [SN p.11]. Also not found: their **reverse β (β_R)**, which sets the absolute VCA gain. The Nava uses 2SC2603 throughout.
2. **R167 (MT VCO2 → VCA2)** printed as 22K versus 2.2K on LT/HT and in Nava. Assumed misprint; not verified on a real board.
3. **Exact op-amp saturation** (M5218), which sets VCO thresholds and therefore pitch (±4 %), and the rim rail clipping. The 4069UB on-resistance at 3–7 V supply is also unknown. Both are needed for cent-accurate TUNE; [LEM] needed fitting to get within 14–20 ¢.
4. **Accent D/A mapping** for normal / accent / total accent: here only "0–5V" [SN p.4]. Firmware codes are in `04`. Buffer equations: toms 3.17·V + 0.68 V; RS/CP 3.13·V.
5. **Rim output tap**: IC50b high-pass (schematic, Nava) versus IC50a ([LEM], "five units' waveforms").
6. **Rim decay annotations** (T ≈ 2 / 4.5 / 1 ms) are half of the computed R1·C. The convention is unknown; needs a measurement.
7. **Clap tooth period**: 11.3 ms computed versus 10.7–11 ms measured. Whether a given unit makes 3 or 4 teeth depends on tolerances (C62, C65, R220, R229).
8. **Clap reverb tail**: no real-unit measurement of its peak time or decay found. Computed peak ≈44 ms, −20 dB ≈350 ms.
9. **BA662 control feedthrough** level ("clicks" [RW]) and BA662 I_ABC limits not found.
10. **Tom noise levels**: noise-to-tone ratio and burst distortion estimated only (🔴). Needs recordings of each tom at minimum LEVEL of the others.
11. **VCA asymmetry**: the device model predicts ≈1.5:1 half-cycle asymmetry at the toms' drive; [WIN] measured 1.08–1.18 on the composite. Calibrate `VTeff`.
12. **Tom TUNE law**: linear-pot assumption (B taper) not measured on a unit; pot tolerance ±20 %.
13. **Network 909 says one oscillator remains at long decays**, but the schematic and Nava show VCA1 is fed by ENV2 (R108 220K), so two partials sustain. I follow the schematic.

## 7. Sources

**Primary (schematics, service data, netlists, measurements):**

- Roland, *TR-909 Service Notes*, 15 Jun 1984 — https://archive.org/details/roland_TR-909_SERVICE_NOTES ; PDF https://archive.org/download/roland_TR-909_SERVICE_NOTES/TR-909_SERVICE_NOTES.pdf ; OCR text https://archive.org/stream/synth_Roland_TR-909_service_notes/Roland_TR-909_service_notes_djvu.txt
- e-licktronic, Nava v1.02 Eagle schematic (909 clone, Roland designators) — https://github.com/e-licktronic/Nava-v1.0/blob/master/Eagle/Nava_v1.02.sch
- e-licktronic, Nava assembly guide — http://www.e-licktronic.com/img/cms/e-licktronic%20Nava%20TR-909%20clone%20assembly%20guide.pdf
- lemus, ro-drums-909 (fitted circuit model, unit measurements, ngspice checks) — https://lemusdev.org/ro-drums-909 ; guide https://lemusdev.org/ro-drums-909/guide
- tacowars/windsor issue #310 (mid-tom fit to a recording) — https://github.com/tacowars/windsor/issues/310
- wavegraph-909 docs (clap timing from AudioRealism captures) — https://docs.rs/wavegraph-909/latest/wavegraph_909/

**Circuit analyses and mods:**

- Network 909 circuit analysis: toms http://www.network-909.de/toms.htm ; rim shot http://www.network-909.de/rimshot.htm ; hand clap http://www.network-909.de/handclap.htm ; snare http://www.network-909.de/snaredru.htm (index http://www.network-909.de/circuit.htm ; archived raf909 originals http://web.archive.org/web/20000604171959/http://hardware.freepage.de:80/raf909/toms.htm )
- Robin Whittle, *TR-909 sound mods* — https://www.firstpr.com.au/rwi/tr-909/TR-909-Sound-Mods.pdf ; page https://www.firstpr.com.au/rwi/tr-909/
- Jacob Korn, TR-909 tune/decay mods — https://jacobkorn.de/news/roland-tr-909-tunedecay-mods-firmware-upgrade.html
- e-licktronic forum, "collection of 909 mods" — http://www.e-licktronic.com/forum/viewtopic.php?f=26&t=772
- KVR, "Emulating the TR-909(808) clap in detail" — https://www.kvraudio.com/forum/viewtopic.php?t=466450
- Mod Wiggler, NeinOhNein CLAP thread (direct fetch blocked; used via search summary) — https://www.modwiggler.com/forum/viewtopic.php?t=73423
- Mod Wiggler, "TR-909 Tom and Snare oscillator frequencies" (blocked; ratio quoted from search snippet) — https://modwiggler.com/forum/viewtopic.php?t=222069
- Baratatronix, 808 clap synthesis (808 service-manual timing) — https://www.baratatronix.com/blog/cascadia-808-clap-synthesis
- Mickey Delp, Thunderclap (909-style filter/VCA, LM13700 replacing BA662A) — https://mickeydelp.com/blog/thunderclap
- Tiptop CP909 — https://www.milkaudiostore.com/us/shop/tiptop-audio-cp909/ ; manual https://www.tiptopaudio.com/manuals/Tiptop_Audio_CP909_ns.pdf

**DSP and modelling literature (methodology):**

- K. J. Werner, J. S. Abel, J. O. Smith, "A Physically-Informed, Circuit-Bendable, Digital Model of the Roland TR-808 Bass Drum Circuit", DAFx-14 — https://www.dafx14.fau.de/papers/dafx14_kurt_james_werner_a_physically_informed,_ci.pdf
- K. J. Werner, *Virtual Analog Modeling of Audio Circuitry Using Wave Digital Filters* (PhD, Stanford) — https://stacks.stanford.edu/file/druid:jy057cz8322/KurtJamesWernerDissertation-augmented.pdf
- K. J. Werner et al., "The TR-808 Cymbal: a Physically-Informed, Circuit-Bendable, Digital Model" — https://pure.qub.ac.uk/files/125044847/tr_808_cymbal_a_physically_informed_circuit_bendable_digital.pdf

**Cited as a counter-example (unreliable for these voices):**

- Replicant909 README — https://github.com/DanimanX/Replicant909. It claims bridged-T toms and "transistor white noise", both contradicted by the Service Notes.

**Derived numbers in this document** (filter responses, ENV2 and reverb envelopes, clap state machine, rim excitation calibration) come from small scripts run on the component values above. They are reproducible from the formulas given in each section.
