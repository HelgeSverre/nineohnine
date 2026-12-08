# 06 - Open-source TR-909 emulations: per-voice DSP algorithms and constants

Scope: the concrete algorithms and numbers in open-source TR-909 implementations, voice by voice, as input for our own C++ implementation (virtual-analog voices, 6-bit ROM playback model for hats and cymbals). This goes deeper than `05-existing-emulations.md`. Every project was cloned and its source read; nothing was built or run. Licences are not considered.

Research date: 2026-12-08.

Confidence markers on every section:
- 🟢 read directly in source (or the project's own docs in the repo)
- 🟡 inferred, or arithmetic on constants read in source (marked "→")
- 🔴 guess

Every number carries `repo:path:line`. "Not found" means I looked and it is not there.

---

## 0. Summary 🟢/🟡

**Best reference per voice**

| Voice | Most circuit-faithful | Best implementable block model | Notes |
|---|---|---|---|
| BD | Lemus netlist (DK solver, ngspice-checked, fitted to AudioRealism unit) and coolsynth-engine (WDF, ngspice-checked) | mw909 `BassDrum.h` (volts-domain, polyBLAMP VCO, every constant tagged schematic/fitted) | model909 is the compact fitted alternative |
| SD | Lemus `sd.cir` | mw909 `SnareDrum.h` | The "1.47" ratio is C69/C71 = 0.01/0.0068 |
| LT/MT/HT | Lemus `lt/mt/ht.cir` + `tomnoise.cir` | mw909 `Tom.h` | Three VCOs per tom; Lemus has a measured pitch-vs-TUNE table from a real unit |
| RS | Lemus `rs.cir`, Drum9 `rs.dsp` (bridged-T from parts) | mw909 `RimShot.h` | All three agree on 495/219/1053 Hz from parts; real unit 481/222/1019 Hz |
| CP | Lemus `hc.cir` (AN6912 sawtooth generator) | mw909 `HandClap.h` | Lemus has measured tooth times from three real units |
| CH/OH | Lemus `hihat.cpp` + `hh.cir`; mw909 `HiHat.h` + `PcmChain.h` | mw909 (exact-edge BLEP with the Sallen-Key filters folded into the kernel) | Lemus has measured decay tables; mw909 has the CC0 ROM-build pipeline |
| CR/RD | Lemus `cymbals.cpp` + `cr/rd.cir`; mw909 `Cymbal.h` | mw909 | Envelope is a 64-step staircase from the address counter |
| Noise | Lemus `noise.cpp` (bit-exact 36-stage 4006 chain, 320 kHz, box-averaged) | same | mw909 uses PSD-matched xorshift instead |
| Sequencer | Lemus runs the real v4.0 firmware and measured it against a real unit (`docs/firmware.md`, `docs/sequencer.md`) | mw909 `SeqTiming.h` (same shuffle law, sample-accurate) | |

**Main disagreements** (details in each voice section):
1. BD rest pitch: printed parts give **≈54 Hz**; real units measure **49.2-49.5 Hz**. Fits disagree on *which* part is off (coolsynth: R50 47k→60k; Lemus: C14 0.033→0.0342 µF and R27 1.5→1.59 MΩ). Most others hard-code 49-53 Hz.
2. Accent DAC codes: the firmware (Lemus, run from ROM) gives analog voices **10 / 21 / 47** (normal / accent / accent+full TOTAL ACCENT); mw909's fitted codes are **24 / 40 / 63**. Nava's firmware levels (0.8 V / 1.6 V) agree with Lemus.
3. Hat clock: **31.57 kHz** (Lemus, measured on two units) vs **31.9 kHz** (mw909, from ZOH sinc nulls). OH decay: mw909 follows the service manual (−20 dB at 490 ms), Lemus and the recordings say 278 ms at DECAY 100 %.
4. Flam: firmware gives **16-49 ms** with a 4 ms two-value quantisation from the panel scan (Lemus, measured); Nava/mw909 use 20-48 ms clean; andremichelle uses the older scope figures 10-38 ms, which Lemus shows are about 10 ms short.
5. Shuffle: firmware is **(key−1) ticks of 48 ppqn**, 50-75 % (Lemus, mw909 agree, measured); Nava uses half that (0-6 ticks of 96 ppqn, 50-62.5 %); Replicant 6 positions to 70.8 %; ReBirth up to 43.75 % of a 16th.
6. Noise: hardware LFSR x^31+x^13+1 at ~320 kHz (Lemus, from parts and a gate-level simulation), 300 kHz (ryandorward, citing Electric Druid), 250 kHz (naokiiwakami firmware), 455 kHz (ideal-gate formula, mw909 research). Nobody can measure it from recordings.

**What remains unknown**: why the printed BD parts are 9 % sharp; the SD 3:2 lock mechanism; the BD click network's edge sense; per-unit noise clock; the original ROM data (not distributable; only measurements of it); hit-to-hit clap tooth chaos (7-14 ms spacing on one sample set); the Vult Trummor and Hora sources (not found).

---

## 1. Projects read 🟢

Repo keys used in references below. Commit = the checkout read.

| Key | Repo | Commit | Lang | What it is |
|---|---|---|---|---|
| **mw909** | https://github.com/mattWoolly/mw909 | 33833a3 | C++20 | Volts-domain block models of all analog voices, ROM chain, sequencer |
| **LMu** | https://github.com/lemus-dev/lemus (`machines/tr909/`) | 295a68f | C++ | Upstream Lemus: netlists solved by nodal DK, real firmware on an emulated uPD7810. I read `docs/firmware.md`, `docs/sequencer.md`, `docs/circuit*.md`, `docs/model.md` directly |
| **LMd** | Lemus v0.2.12 vendored in https://github.com/kyr0/defuss-drum-machine (`vendor/lemus/tr909/core/`) | c13c7f8 (Lemus 0c79969) | C++/WASM | Same core, line refs for netlists and code |
| **LMn** | Lemus vendored in https://github.com/pinktentacle/norns-js (`gear/tr909/lemus/core/`) | 6a581a7 (Lemus 65f2da7) | C++ (SC UGen) | Same core, second set of line refs; `plugin/accent.h` for accent codes |
| **cool** | https://github.com/tomcoolpxl/coolsynth-engine | e66ea2e | C++20 | 909 BD only, WDF circuit + ngspice netlist |
| **m909** | https://github.com/DMDaudio/model909 | 2534dc0 | C fixed-point | BD/SD/toms/RS/CP fitted circuit-ish models; hats from user WAVs |
| **9W9** | https://github.com/athousanddetails/schwung-9W9 | a9e030d | C | BD/SD/toms/RS/CP fitted to recordings; hats/cymbals sampled |
| **Drum9** | https://gitlab.com/stanleyj/drum9 | 85ba826 | FAUST | Transfer functions from schematic + fits; self-declared not a softsynth |
| **MI** | https://github.com/pichenettes/eurorack (Plaits, Peaks) + stmlib d18def8 | f4cfa76 | C++ | Only `synthetic_snare_drum.h` is 909-derived |
| **Mz909** | https://github.com/simozzer/Mz909 | 3f16743 | C++ | Voices "reasoned from structure and sound"; synthesized 6-bit ROM stand-ins |
| **Rep** | https://github.com/DanimanX/Replicant909 | 2bb0973 | C++ | Invented constants |
| **Tr8s** | https://github.com/DanimanX/ReplicantTr8s | 46f31c3 | C++ | 909 part only; invented |
| **am** | https://github.com/andremichelle/tr-909 | 42447ff | TS | Recorded RE-909 samples + BD glide; sequencer |
| **ER99** | https://github.com/matthewcieplak/er-99 | aac7a58 | TS | Generic Web Audio |
| **Niner** | https://github.com/hyperfocusdsp/niner | 4ae990f | Rust | Kick synth + 909-style clap |
| **rrb** | https://github.com/varyform/re-rebirth | 2616317 | JS | Synth fitted to ReBirth exports |
| **ORB** | https://github.com/gitribs/OpenRB-ModLoader (`third_party/openrb-338/crates/orb-engine/src/`) | e64ec5a | Rust | Decompiled ReBirth RB-338 909 (sample playback) |
| **nsrc** | https://github.com/ryandorward/tr-909-noise-source | e4013f8 | C++ | LFSR noise only |
| **Nava** | https://github.com/e-licktronic/Nava-v1.0-code (`Nava_v1_028beta/`) | f94a0dc | Arduino | 909-replica firmware: timing |
| **NavaJ** | https://github.com/junk16/Nava_909_Custom_Firmware_V1.0 | 4b76817 | Arduino | Fork: flam table differs |
| **naoki** | https://github.com/naokiiwakami/tr909-clone-firmware | 0451d7a | C++ AVR | Clone firmware incl. hat player, LFSR |
| **avrhh** | https://github.com/TylerK07/AVR909-HiHat | c49aab0 | C AVR | 909 hat ROM player |
| **netpd** | https://github.com/reduzent/netpd-instruments | 7cbe61d | Pure Data | Sample-based 909 kit with tricks |
| **scdm** | https://github.com/fracnesco/sc-drum-machine | 9533556 | SuperCollider | Generic voices with 909 presets |
| **JSFE** | https://github.com/Jacquot-SFE/tr-909-analysis | 7126e0b | notes | Partial firmware disassembly |
| **MAME** | https://github.com/mamedev/mame `src/mame/roland/roland_tr909.cpp` | efab175 | C++ | Skeleton driver, no sound |

Also read and classified as toys or sample players (constants all invented, no schematic claims): SCLOrkSynths `snare909.scd` (6730c74), SuperCollider `examples/demonstrations/snare909.scd` (51f74f0), hallfjonas/cerulean-echoes (c89c690), taku-me/rumble (09c9ced), aboard-io/stellate `kick909.dsp` (19bb23a), Mehdalon/faust64 `nine09.dsp` (dfc1ef2), mishan/thinksynth `kick/crash/ride909.dsp` (f602862), 7j4p2bmkv6-byte/TR-9090 (46088da), karmellowh1/909-Drums (1ccfd2a), CarlosFranzetti/LoS.9x9 (cb9ecae), trando8230/tr909-ableton (204e732), jp206100/909-Kick-Builder-VST (36d0044), SVModular/DrumKit BD9 (58755a3), Justin-Kase/BrowserMusic (c3bc1e4), calacuda/calc09 (d6a66ef), L-A-Marchetti/nuovo (5551fdb), Electro-Dig/tr909-replica (3d1a8f1), BrendanJamesLynskey/Phatty (5bed1ef), sparkddr/spark-tr-E1 (1684d07), Slider2732/ESP-909 (616a602).

Not found as public source: Vult Trummor/Trummor 2 (named in `mw909:research/04-product-landscape.md:425-438`), Hora Analog Drums, VCV Drums (proprietary).

**Path abbreviations.** mw909: `BD.h`, `SD.h`, `Tom.h`, `RS.h`, `CP.h`, `HiHat.h`, `Cymbal.h` = `libs/mw909-core/include/mw909/voices/<Name>.h`; `dsp/` = `libs/mw909-core/include/mw909/dsp/`. Lemus netlists = `core/netlists/*.cir` (LMd/LMn) and docs = `machines/tr909/docs/` (LMu).

### 1.1 Provenance classes used below
- **Schematic**: the code quotes a designator and value (R59 47k, C14 0.033 µF) or does RC arithmetic on them.
- **Fitted (rec)**: fitted to recordings of a real 909. Recording sets named in the sources: AudioRealism "TR-909 Ultimate Sample Pack" (96 kHz, one late unit; mw909, Lemus, cool, m909 pot curves), Rob Roy Recordings 1995 set (cool, Lemus, mw909 pitch), "909 From Mars" (m909), "Gus's 909" plus Roland's plugin (9W9), Regebro and scherer.de sets (Lemus, held out).
- **Fitted (other)**: fitted to a non-909 reference (rrb: ReBirth exports; Mz909: RD-9 measurements for cymbals).
- **Tuned/invented**: no derivation in code or comments.

---

## 2. Bass drum

### 2.1 Comparison table 🟢

| Project | Oscillator | Base freq / tune | Pitch envelope | Amp envelope / decay | Noise | Click | Nonlinearity | Accent |
|---|---|---|---|---|---|---|---|---|
| **Lemus** | Integrator IC13a R59 47k / C14 0.033u + comparator IC13b R49 100k / R50 47k at ±14 V (LMd bd.cir:99-112; LMn bd.cir:102-112) | va = −(R28/R26·V_C9 + R28/R27·15 V), R26 330k, R27 1.5M, R28 150k (LMd bd.cir:86-91) → 54.0 Hz printed; `kBdPitchPrintedHz 54.19` (LMd voiceboard.h:65); unit fit 49.35 Hz via C14 0.0342u, R27 1.59M (LMd voiceboard.cpp:724-725). Measured AR f_end 49.22-49.54 Hz across TUNE (LMu docs/circuit/bd.md:293) | C9 0.33u (0.22u before SN 381500, LMd revisions.h:29) charged from trigger via D7 + R21 2.2k, discharged via R57 22k + VR2 100k(A) ∥ R26 (LMd bd.cir:80-85). → τ 6.8-29.4 ms. AR measured τ 7.6/9.7/11.8/14.5/29.1 ms at TUNE 0/25/50/75/100 %, nominal model 7.2/9.1/11.1/21.0/29.1 (LMu bd.md:295). First period AR 147/173/191/205/239 Hz (LMu bd.md:294) | ENV1 C8 0.33u (fit 0.40u), DECAY VR5 1M(A) + R58 47k, R54 470k to Q12 base (LMd bd.cir:65-74); hold ≈50 ms from C7 0.033u/Q3/Q4 (LMd bd.cir:11-12, 55-61). Unit pot law bdDecay {0:0, .25:.442, .5:.527, .75:.605, 1:1} (LMn voiceboard.cpp:779) | Bit-exact LFSR → R10 12k/R9 4.7k → C15 0.47u → R46 4.7k/C13 0.1u → R45 4.7k (LMn bd.cir:138-143) → 339 Hz LP | Q8 2 ms pulse → C2 3.3n / R7 100k → Sallen-Key Q9 (R16 39k, C4 100p, C3 4.7n) → C11 0.47u / R44 22k (fit 36k) (LMn bd.cir:122-136; LMn voiceboard.cpp:724). ATTACK VR3 500 Ω into VCA Q6, ENV2 C12 0.033u via R41 22k / R42 470k (LMn bd.cir:76-79, 145-148) | R52 10k into anti-parallel 1SS133 D10/D11 (IS 1.45n, N 1.71, RS 1.44; LMn models.cir:36), Gummel-Poon BJT VCAs | Accent DAC ×3.13 (IC11b 1+10k/4.7k) into ENV1 and ENV2 start voltages (LMn bd.cir:47-64); C9 is charged from the trigger, not the accent → no accent on the sweep 🟡 |
| **cool** | Same integrator + comparator, solved analytically between flips; IC12b/Q10 as ideal ±V_cv switch (cool:src/synth/v3/Tr909BassDrum.h:309, 323-394) | restHz = abs(V_cv)/(4·V_th·R59·C14), V_th = 13·R50/(R49+R50) (:186-190); **R50 = 60k fitted** (printed 47k) → 49.6 Hz 🟡 (:48-50, 63-65) | C9 exact RC after the front: g = 1/(22k+VR2) + 1/R26 (:241-247) → 6.8-29.4 ms | Hold from C7/Q3/Q4 circuit; C8 0.33u exact RC, g = 1/(VR5+R58) + 1/R54 (:420-422). Model t60 0.10 s (VR5 1 Ω) to 1.06 s (10 MΩ) (cool:KickGenerator.h:417-431). Real-unit DECAY pot R at 0/25/50/75/100 %: 39k/165k/284k/447k/1.299M (cool:tests/V3Tr909Tests.cpp:26-34) | xorshift32 at 3.0e-4 V²/Hz, mean 7.5 V, "4006 bits 0/15 V at about 380 kHz" (:446-456) | Full Q8/Q9 click WDF (:588-614), attack WDF (:617-640) | Ebers-Moll Is 10 fA, βF 300/250; diodes Is 2.52 nA, n 1.752 (:58-60); ±13 V mixer clamp (:287) | DAC×3.13 clamped ±13 V (:130); into Q5→ENV2 and Q4→C8, not pitch |
| **mw909** | Triangle VCO R59 47k, C14 0.033µ, reset R51 2.2k as RC discharge, polyBLAMP corners (mw909:BD.h:169, 213; dsp/TriangleVco.h:19-26, 148-155) | f_b = 49.5 Hz fitted (BD.h:149); V_cv = 1.5 V·2^(Pitch/12) + 0.4545·1.196·depth·V_C9 (BD.h:269-270); 33 Hz/V (BD.h:359); Pitch ext ±12 st | C9 0.33µ charged 2 ms from 13.8 V via R21 2.2k; discharge (R57 22k + VR2·taper) ∥ R26 330k; taper {0.0094, 0.0845, 0.1691, 0.2759, 0.9988} (BD.h:151, 171-172, 258-259). Fit targets τ 7.6/9.7/11.8/14.4/29.2 ms (BD.h:54-55); Δf ≈ 210-222 Hz (BD.h:54) | C7 hold ends at V_C7 < 0.88 V (fit) ≈ 60 ms, measured 61-63 (BD.h:153, 178, 390-399); C8 charge via R35 1.8k, soft clamp 2.63 V (BD.h:322-338); decay R58 47k + VR5·taper {0.0387, 0.1651, 0.2844, 0.4473, 1.2994} (BD.h:152, 260). Fit t(−20 dB) 98/143/174/208/299 ms (BD.h:60-62) | Shared PSD-matched xorshift (×2.435 V); ×4.7/16.7, HP 25.8 Hz, LP 513 Hz (BD.h:182-184, 436) | Q8 held during pulse, released as unipolar e^(−t/0.45 ms) pulse → SVF LP 3743 Hz Q 0.7 ×5.5 (BD.h:157-159, 422-434); ATTACK gain 47/(500(1−k)+47) smoothed 5 ms (BD.h:265-268) | Diode pair Is 2.5 nA, nVt 1.75·25.85 mV, Newton ≤10 it, 1024-pt table (BD.h:174; dsp/DiodeClipper.h:54-127); VCA softplus 26 mV knee, Vsat 38, even-order 0.08 (BD.h:154-156) | Code-to-volts DAC; enters Q8 height, C12, C8 target; not pitch (BD.h:322-338, 370-372) |
| **m909** | Naive triangle × tp 5.155 V → diode table (Is 2.5 nA, n 1.9) → u += 0.15u² (m909:src/t9_cal.h:7, 9; t9_analog.inc:47-67, 218) | 49.56 Hz (t9_cal.h:5) | f = 49.56 + 268.3·SW·e^(−t/τ) (t9_cal.h:6); τ table 7.60/9.64/11.83/14.32/27.96 ms (t9_cal.h:28) | 2.63 V × (0.55 / 1.0 accented); flat hold 50.0 ms (t9_cal.h:16); C8 = 0.33µ×1.6 = 0.528µ; Rd 47k-1.047 MΩ fitted taper (t9_cal.h:13-15, 29-30); VCA knee 0.30 V | LCG per voice (not shared) ±1 V → HP 26 Hz → LP 513 Hz ×0.1595 | Pulse 0.6 V (1.0 accented) → differentiator (482 Hz) → RBJ LP 3720 Hz Q 3.1 ×0.25; env2 τ 0.7 ms | Diode table, 0.15u², 20 mV VCA knee | Binary: envelope start ×0.55 or 1.0 |
| **Drum9** | Naive triangle by integrating sign(sine) (Drum9:function.lib:106-107) | f = 49.9 + 14.0671·V_env (bd.par:2-3) | Peak 13.0-14.1 V → 233-248 Hz start 🟡; τ 6.8 ms (TUNE 0) / 29.3 ms (TUNE 1) (envelope-tune.par:15-18) | Hold ≈59 ms at accent 1, τ 9.3-94 ms over DECAY (envelope-decay.par:20-29) 🟡 | White ×15 V; passive BPF from C15/C13/R46/R45/R56 (bd.dsp:59-68) | Fitted two-part pulse (attack-pulse.par) | Rational poly3/poly3 (function.lib:38) | Through envelope |
| **9W9** | Naive triangle, phase reset to 0.25 (9W9:src/dsp/webaudio.h:351-358; 9w9_circuit.h:319) | `W9_BD_BASE_HZ 49.0` measured (9w9_circuit.h:261) | f = 49 + df·e^(−t/τ) after **16 ms hold**; df = 4.6 Hz per ms of τ; τ = Tune pot 6-32 ms, default 13 (9w9_circuit.h:268-273, 329-336; 9w9_engine.c:133) | Hold 40 ms then exp; decay pot 100-4000 "nominal" = −100 dB time, τ = nominal/11.5 → 8.7-348 ms 🟡 (the comment derives 15-345 ms from C8 × (VR5 + R58)) (9w9_pots.h:35-41; 9w9_engine.c:136) | xorshift32 (webaudio.h:378-385) | 2-sample impulse + LP 2500 Hz noise, env 3 ms to −100 dB, attack 0.10 (9w9_circuit.h:354-367; 9w9_engine.c:137) | tanh(1.6x)/tanh(1.6) + 0.05x², DC block 20 Hz; "H3/H1 4-5 %, H2/H1 2-4 %" (9w9_circuit.h:408-414) | Output gain only (9w9_circuit.h:368) |
| **am** | Recorded single cycle (1024 frames, 44.1 kHz float32), linear interp (am:src/audio/processor/bassdrum.ts:50-54) | FreqEnd 53.0 (bassdrum.ts:9) | One-pole glide from 274 to 53 Hz, τ = TUNE 7-29.4 ms exp-mapped (bassdrum.ts:8-9, 34, 65; preset.ts:70) | Hold 60 ms (ReleaseStartTime 0.060), then exp τ 12-100 ms (bassdrum.ts:7, 49; preset.ts:71) | none | Recorded 215-frame attack sample (bassdrum.ts:36-37, 56-61) | none | Level only, −9 dB normal (processor.ts:16-17) |
| **rrb** | Sine + 2nd harmonic 0.07 | 56 Hz (am-like start 56×4.9 = 274) (rrb:src/audio/drums.js:298) | setTarget τ = 0.005 + 0.025·min(1, tune/0.78)^2.5 → 5-30 ms (drums.js:101-114) | t60 = 0.25 + 0.85·decay s | 7 kHz LP noise 12 ms | level 0.06·attack^0.45 | none | Per-step ×1.55 "measured +3.3 to +4.2 dB" (engine.js:41-42) |
| **MI** Plaits synthetic ("Inadvertently 909-ish") | Triangle → 2t/(1+abs(t)) crossfaded with sine (MI:plaits/dsp/drums/synthetic_bass_drum.h:114-122) | Note-driven | fm = 1 + 3.5·amount·lp(fm); FM τ 8 ms·(1 + 4·decay²) = 8-40 ms; phase held at 0.25 for 1.3 ms (:148-149, 163, 184-189) | Hold 1 ms, τ 20 ms·2^(5·decay²) = 20-640 ms (:151-152, 162) | LCG | Click SLOPE + SVF LP 5 kHz Q 2, τ 5 ms (:51-57, 153) | TransistorVCA 3s/(2+abs(s)) (:124-127) | Env start 0.3 + 0.7a (:161) |
| **MI** Peaks | SVF band-pass "punch" (808-style header) | MIDI 31 = 49.0 Hz ±7 st (MI:peaks/drums/bass_drum.h:64) | +17 st for 4 ms (bass_drum.cc:53, 80) | SVF resonance | — | Pulses | integer clip | none |
| **Mz909** | Naive triangle → softClip(1.7·tri) (Mz909:Vco.h:25-48) | 50·(0.97 + 0.06·t) = 48.5-51.5 Hz (BassDrum.h:54, 97) | f = hz·(1 + depth·p); depth 1.5-5, τ 8-45 ms; p starts at trigger height → accent deepens sweep (BassDrum.h:52-53, 62) | τ 60-420 ms (BassDrum.h:56) | xorshift ×√3 | HP of pulse τ 0.25 ms + 4.5 kHz LP puff τ 3 ms (BassDrum.h:42-44) | softClip | Trigger height 1-2× (Trigger.h:25-28) |
| **Rep** | Triangle → fastTanh(1.45(x + 0.035(x²−1))) (Rep:Source/Common909.h:178-183) | 52 Hz × 2^((tune−0.5)·1.4) = 32-84.5 Hz (Source/DSP/BassDrumVoice.cpp:46-47) | base + (230·e^(−110t)(1+0.45acc) + 65·e^(−22t))·ratio (:51-54) | e^(−2.8t/(0.18+1.95·decay)), τ 64-761 ms (:69-76) | xorshift per voice | BP 2800 Hz Q 1.8 noise + e^(−380t) (:80-86) | fastTanh | ×(1 + 0.45acc), into sweep depth |
| **ER99** | Free-running triangle, never reset (ER99:src/instrument.ts:57, 82) | 80 Hz, knob 40-120 (src/instruments.ts:74-87) | ×2.5 over 50 ms exp ramp | 300 ms | Noise 0.5 over 20 ms | — | (π+a)x/(π+a·abs(x)) 2× oversampled | Output × accent 2.0 |
| **scdm** | Additive sine + 3rd/9 + 5th·h5, band-limited (scdm:classes/DMKick.sc:63-65) | 49 Hz (DMKick.sc:32) | 20 st over 70 ms, curve −7 | 0.45 s | noise LP | 0.6 ms pulse HP 600 Hz | 2nd harmonic 0.035 "waveshaper's lean" (:67-69), tanh | — |
| **ORB** (ReBirth) | 4 recorded kick samples selected by `tune >> 5` (ORB:tr909.rs:381-401) | sample | sample | DT table τ ≈121 ms (decay 0) to 1.81 s 🟡 (tables/mod.rs:528-541) | — | Attack = one-pole LP c ∈ {0.92…0.001} (tables/data.rs:521) | — | AC·knob·0.03125 + 1 (tr909.rs:91-94) |
| **netpd** | 5 recorded kicks chosen by TUNE (netpd:abs/tr909-bd.pd:154-156) | sample | sample | `vline~ "1, 0 $1 55"` then `pow~ 3`: 55 ms hold, cubed linear 70-2000 ms (:164-165, 181) | — | ATTACK = lop~ 800-15000 Hz over first 3 ms (:166-174) | tanh punch | — |

Niner: three-layer sine kick; its "909" preset is fitted to a WAV by `tools/909-fit.py` (SUB 65→50 Hz over 71.8 ms; MID 204.5→87.5 Hz over 99.6 ms; click 3 kHz BP) (Niner:assets/factory_presets/909.json; tools/909-fit.py:35-38, the script notes a real 909 is a shaped triangle/sawtooth, not a sine). Not a circuit model.

### 2.2 Most circuit-faithful algorithm 🟢 (Lemus / coolsynth circuit; mw909 block form)

Circuit, as both Lemus and coolsynth run it (component values from `LMn bd.cir`, `cool:tools/kick909/bassdrum.cir`, `cool:Tr909BassDrum.h`):

```
inputs: trig 0/5 V for 2 ms (one panel scan); acc = 5 V·code/63 behind ~2.54-2.69 kΩ
Vbuf  = 3.13·acc                                  # IC11b: 1 + R37 10k / R38 4.7k
# pitch envelope (ENV3)
C9 (0.33 µF; 0.22 µF before SN 381500) charges from the trigger line via D7 + R21 2.2k,
   discharges through (R57 22k + VR2 TUNE 0..100k, audio taper) ∥ R26 330k into IC12a's virtual ground
Vcv   = -(R28/R27·15 V + R28/R26·V_C9) = -(1.5 V + 0.4545·V_C9)      # R27 1.5M, R28 150k
# VCO: integrator IC13a (R59 47k, C14 0.033 µF) + hysteresis comparator IC13b (R49 100k, R50 47k)
slope = ±Vcv/(R59·C14); flip at ±Vth, Vth = Vsat·R50/(R49+R50)
f     = abs(Vcv)/(4·Vth·R59·C14)             # → 54 Hz printed; real units 49.2-49.5 Hz
on trigger: Q7/Q11 short the integrator through R51 2.2k (τ = R51·C14 = 73 µs): phase reset
# shaper and body VCA
u     = diodePair(R52 10k into D10/D11 1SS133) → R53 2.2k / R43 47 Ω → emitter of VCA Q12
# amp envelope (ENV1) with hold
hold: C7 0.033 µF via D6 + R20 6.8k, drained by R18/R17 470k into Q3 → Q4 passes Vbuf
      through R35 1.8k + D9 into C8 while held (≈50-63 ms); D8 clamps at R36 47k / R22 10k node (2.63 V)
C8 (0.33 µF) discharges through (VR5 DECAY 0..1M audio + R58 47k) ∥ (R54 470k into Q12 base)
body  = Q12(u, V_C8)
# click (ENV2 + attack VCA)
Q8 makes a 2 ms pulse → C2 3.3 nF / R7 100k (differentiator) → Sallen-Key LP (R16 39k, C4 100p, C3 4.7n)
     around follower Q9 → C11 0.47 µF → R44 22k → node a1
noise (0/15 V) → R10 12k / R9 4.7k → C15 0.47 µF → R46 4.7k / C13 0.1 µF (≈339 Hz LP) → R45 4.7k → a1
a1 → ATTACK VR3 500 Ω (B) → R55 47 Ω → VCA Q6; ENV2 = C12 0.033 µF charged from Vbuf via R41 22k (Q5), drained R42 470k
out   = -VR4 LEVEL·(i_Q12 + i_Q6)            # IC11a summer
```

mw909's block-level implementation of the same, per sample (`mw909:BD.h`, constants as listed in the table; my copy of the fork's extraction):

```
on trigger: pulse=2ms; vco.hold(); hold=1; hzPerV = 49.5/1.5·2^(semis/12)
C9 += charge from 13.8 V via 2.2k (diode) while pulse; C9 → 0 via g9 = 1/((22k + 100k·tuneTaper(k)) ∥ 330k)
vcv  = 1.5·2^(pitch/12) + 0.4545·1.196·2·depth·V_C9
tri  = vco.tick(slope = 4·hzPerV·vcv/fs)          # ±1, polyBLAMP, reset RC τ = 2.2k·0.033u
node = diodePair(4.884·tri, Rin = 10k·4^(1−2·shaper), Rload = 2247, Is 2.5 nA, nVt 45.2 mV)
C7: charge 14.4 V via 6.8k during pulse; drain 470k→base + 10M; hold ends when V_C7 < 0.88 V
C8: while pulse||hold charge toward X−0.6 through 1/(1/1.8k + w/8.25k)   (soft 2.63 V clamp)
    always → 0 via 47k + 1M·decayTaper(k), and 470k into base
C12: during pulse → (vbuf−0.1) via 22k, else → 0 via 22k; 470k base
q8:  during pulse hold max(0,(vbuf/22k + 14.4/100k)/(1/22k + 1/100k) − 0.6); after: ×exp(−dt/0.45 ms)
click = 5.5·SVF_LP(3743 Hz, Q 0.7)(q8)
nz    = LP513(HP25.8(2.435·noise·4.7/16.7))
vN    = (click/22k + nz/4.7k)/(1/22k + 1/4.7k + 1/(330 ∥ (500(1−att) + 47)))
body  = vcaGain(drive(C8 via 470k), Vsat 38) · node·47/2247 · (1 + 0.08·2·node)
y     = −12.3·(body + vcaGain(drive(C12), 1.2)·vN·smooth5ms(47/(500(1−att) + 47)))
```

**What the others do differently 🟢**
- model909 replaces the hold network with a fixed 50 ms counter and C8 by 1.6×C8 with a fitted taper; pitch is an explicit exponential `fb + df·e^(−t/τ)` with a measured τ table (m909:t9_cal.h:5-33).
- 9W9 models the sweep as hold-then-exponential *in Hz* with the height tied to τ (4.6 Hz/ms) and a 16 ms hold before the fall, fitted to four TUNE recordings with a 35 ms analysis window (9W9:9w9_circuit.h:69-77, 262-273). Its start pitch (≈109 Hz at τ 13 ms 🟡) is far below the ≈270 Hz the circuit and am/rrb give; the comment admits the window smears the start (9w9_engine.c:120-123).
- am, rrb: one-pole glide 274 → 53/56 Hz, τ = TUNE 5/7-29/30 ms, plus a recorded or noise click (am:bassdrum.ts:8-9, 34; rrb:drums.js:298).
- Mz909, Rep: accent increases sweep depth (Mz909:BassDrum.h:62; Rep:BassDrumVoice.cpp:51-54). The circuit charges C9 from the trigger, not the accent (cool:Tr909BassDrum.h:130 accent only into Q5/Q4; mw909 research/01:56, 221 refutes accent on pitch by schematic and measurement).

### 2.3 Disagreeing constants 🟢/🟡

| Constant | Values (project) | Traceable to schematic? |
|---|---|---|
| Rest pitch | 54.0-54.3 printed parts (Lemus nominal LMu bd.md:293; LMd voiceboard.h:65 = 54.19); 49.35 fit (Lemus); 49.5 (mw909); 49.56 (m909); 49.6 (cool, R50 = 60k); 49.9 (Drum9); 49.0 (9W9, Peaks); 53 (am); 56 (rrb); 52 (Rep); 51.5 (Tr8s); 48.5-51.5 (Mz909); 49 (scdm); 80 (ER99). Measured AR 49.22-49.54 Hz (LMu bd.md:293); "52.5-53 Hz on other units and in Roland's plugin" (LMn voiceboard.cpp:721-722 comment) | Printed parts = 54 Hz. Every ≈49.5 value is **fitted to recordings**. The two circuit fits blame different parts: R50 47k→60k (cool:Tr909BassDrum.h:48-50) vs C14 +3.6 % and R27 +6 % (LMd voiceboard.cpp:724-725) |
| Sweep τ range | 6.8-29.4 ms RC (cool, Lemus, Drum9 6.8-29.3, am 7-29.4); measured 7.6/9.7/11.8/14.4(14.5)/29.2(29.1) (mw909 BD.h:54-55; LMu bd.md:295); m909 7.60-27.96 (fitted table); rrb 5-30; 9W9 6-32 + 16 ms hold; Mz909 8-45; Rep fixed 9.1 + 45 ms | **Schematic**: C9 0.33 µF × ((22k + VR2) ∥ 330k). The measured mid-travel values follow the pot's audio taper (mw909 taper table BD.h:151; Lemus pot law LMn voiceboard.cpp:778) |
| Sweep start | ≈274 Hz derived (LMd bd.cir 🟡, peak V_C9 ≈ 13.4 V); am FreqStart 274; rrb 56×4.9 = 274; mw909 Δf ≈ 220 Hz at TUNE 50 🟡; m909 Δf 268.3 Hz; Drum9 233-248 Hz; AR first period 147-239 Hz (LMu bd.md:294); 9W9 ≈ +60 Hz | **Schematic** for 274 (Vcv peak); first-period measurements are lower because the first cycle averages the falling sweep |
| Amp hold | ≈50 ms (Lemus netlist comment, m909 fixed 50.0); 59 ms (Drum9); 60 ms (am); 61-63 measured (mw909); 40 ms (9W9); 55 ms (netpd) | Schematic in Lemus/cool/mw909 (C7/Q3 dynamics); fixed numbers elsewhere are fitted or by ear |
| Decay | mw909 t(−20 dB) 98/143/174/208/299 ms (fit); cool t60 0.10-1.06 s over VR5; m909 τ 22.6-171 ms; am τ 12-100 ms; 9W9 pot τ 8.7-348 ms 🟡 (comment: "C8 0.33 uF through VR5 1M(A) plus R58 47K — tau 15 ms … 345 ms", 9w9_pots.h:35-41); Mz909 60-420; Rep 64-761 | Schematic: C8 × (VR5 + R58) ∥ R54 into the VCA's knee; mw909 research/05:56 and research/01:239 give two different measured −20 dB tables (contradiction inside mw909) |
| Diode model | Is 2.5 nA, n 1.75 (mw909); Is 2.52 nA, n 1.752 (cool); Is 2.5 nA, n 1.9 (m909); 1SS133 IS 1.45 nA, N 1.71, RS 1.44 Ω (Lemus, "datasheet fits") | Lemus fitted to 1SS133 data; mw909 says 1SS133 data was unavailable and used 1N4148-class (mw909 research/01:258) |
| Accent → sweep | No (Lemus topology, cool, mw909); yes (Mz909, Rep) | Schematic says no |
| Even harmonics | mw909 0.08 even-order term; m909 0.15u²; 9W9 0.05x²; scdm 0.035; cool "H2 6 dB over the units'" (cool:Tr909BassDrum.h:50) | Fitted (cool's circuit model leaves H2 6 dB high: unresolved) |

---

## 3. Snare drum

### 3.1 Comparison table 🟢

| Project | Oscillators | Freq / ratio | Pitch env | Shell amp env | Noise path | Noise env / TONE | Nonlinearity | Accent |
|---|---|---|---|---|---|---|---|---|
| **Lemus** | Two triangle VCOs, comparator → three 4069UB inverters on rails ±(TUNE + ENV1) → integrator R 47k; VCO-1 C69 0.01u / R261 47k, VCO-2 C71 0.0068u / R264 47k (LMn sd.cir:57-115) | Ratio C69/C71 = 1.4706; unit fit C69 0.01035u so the VCOs "lock at 3:2" (LMd voiceboard.cpp:753-755). TUNE VR6 10k between R287 100k and R284 10k → wiper 1.25-2.5 V 🟡 | ENV1 C66 0.01u charged via D56/R247 47k, summed via R248 470k, R249 100k (LMd sd.cir:57-73) | ENV3 C83 0.1u → R291 220k → C70 4.7n → R290 22k → Q50; ENV2 C82 0.047u → R295 220k → C79 0.01u → R293 220k → Q51 (LMn sd.cir:125-145) | SK LP 8.5 kHz (R301/R300 22k, C81 3.3n, C84 220p), run at 2× (LMn sd.cir:151-159, 220-223). Path A C80 0.022u → Q48; path B SK HP 4 kHz (C76/C75 2.2n, R276 6.8k, R277 47k) → Q47 (LMn sd.cir:166-182) | ENV4 C67 0.47u discharged by TONE VR7 500k (fit 600k) + R254 100k toward −0.1·accent → τ 47-282 ms 🟡; hold C68 6.8n / R256 1M ≈ 24 ms (LMn sd.cir:34-36, 46-56, 161-165). ENV5 C73 470p / R280 220k ≈ 0.1 ms | R283 10k into D65/D66 → R288 1.5k; R305 10k into D69/D70 → R304 2.2k (LMn sd.cir:119-140) | ×3.13 into all envelopes (LMn sd.cir:37-39) |
| **mw909** | 2 triangle VCOs C69 0.01µ, C71 0.0068µ, R 47k, reset 10k (mw909:SD.h:162, 190-191) | f1 = 90.64·(A + 0.045), A = 1.25-2.50 V → 117.4/174.0/230.7 Hz at TUNE 0/50/100 🟡; f2 = 1.5·f1·(1 + 0.055·e^(−t/30 ms)) (SD.h:132-135, 345-347) | bend 2.38 V, τ 5.1 ms → +216 Hz (SD.h:136-137, 337-344) | ENV3/ENV2 as Lemus, taus 25.1/24.3 ms (fit) (SD.h:69-70, 139-140, 353-370) | ×0.2419, HP 47.03 Hz, SVF LP 8110 Hz Q 1.767 (loaded SK); path a one-pole HP 1524 Hz ×47/4747; path b SVF HP 4047 Hz Q 1.315 ×47/2247; mix HP 7.2 Hz (SD.h:168-174, 403-411) | C68 hold4 until V < 0.62 V; C67 0.47µ×1.12 = 0.5264µ·decay → R254 100k×0.69 = 69k + 500k·tone; end voltage 0 V; clamp ≥ −0.6 V (SD.h:81-88, 144-146, 385) | Diode pairs 10k into 1.547k / 2.247k; VCA Vsat 4.0 drum, 2.32 snappy (SD.h:141-142, 163, 193-196) | ENV2/3/5, ENV4 during hold (SD.h:320-332) |
| **m909** | Triangles × 3.94 V → diode table | VCO1 196.9 Hz, VCO2 = 1.6373× = 322.3 Hz; "Mars: 198 and 315 Hz" (m909:t9_analog.inc:249; t9_cal.h SD_F1_HZ16, SD_R2) | +142 Hz, τ 6.37 ms (SD_BEND_HZ16, SD_KB) | Exponentials τ 20.8 / 16.9 ms × CONTOUR; VCO2 level 0.534 | ±0.25 V → HP 48 Hz → SVF LP 11.8 kHz Q 0.605 (fit at its bound); path a HP 1520 Hz; path b RBJ HP 4050 Hz Q 1.31 | ENV4 10.14 V·a, hold 15.2 ms, Rdec = 100k + 500k·TONE into 0.47 µF; vend 0.5 V·a (JSON fit −0.86 V conflicts) | Sum through diode table ×13.495 for the 2f1−f2 line | a = 0.55/1.0 scales drum, ENV4, path b |
| **Drum9** | Two oscillators | osc1 124.35-246.22 Hz, osc2 181.04-359.23 Hz → ratio ≈1.46 🟡 (Drum9:sd.par:1-7) | τ ≈5.8 ms 🟡 (envelope-tune.par:2-4) | — | HP C85/R302, SK LP (R301, R300, C81, C84); shot path SK HP with a "TODO" 2-4 ms env (sd.dsp:162, 172-176) | hold 34-40 ms, τ 24-69 ms over TONE 🟡 (envelope-tone.par:13-20) | — | — |
| **9W9** | 2 triangles each with own diode round (tanh(2x)/tanh 2) (9W9:9w9_circuit.h:416-430) | 205 Hz, ratio 1.585 ("D-network ratio", measured 205/325) (9w9_engine.c:147, 365) | ×1.045 over 30 ms ("206→198 Hz measured") (9w9_engine.c:367-368) | One envelope for both, decay 340 → τ ≈ 28-30 ms measured (9w9_engine.c:369-377) | HP 1000 Hz + LP 6500 Hz Butterworth biquads (9w9_circuit.h:289-293; 9w9_engine.c:379-380) | 24 ms plateau ("C73"), then exp to −100 dB over 0.7·noise_decay, VCA threshold 0.0002 gate (9w9_circuit.h:54-60, 144-158, 443-460) | Snappy mix 1.95 fitted (9w9_circuit.h:142) | Output gain |
| **MI** Plaits synthetic ("magic numbers taken from the 909 schematics") | Two phase oscillators, triangle·4 − 1.3 → 2t/(1+abs(t)) (MI:plaits/dsp/drums/synthetic_snare_drum.h:65-68, 148-149) | f0 and **1.47·f0**; mix −0.1 + 0.60·o1 + 0.25·o2 (:148-149, 166-168) | f0(1 + 4·fm_amount²·fm), fm τ 7 ms (:81, 87, 147) | τ = 15 ms·2^((72·dxt + 12·fm − 7·snappy)/12) (:82-84) | Unipolar rand → SVF LP at 35·f0, Q 0.5 + 2·snappy; one-pole HP 10·f0 (:95-100, 172) | **Hold (0.04 + 0.03·decay) s = 40-70 ms** (:107, 121-123), then τ 10 ms·2^((60d + 7sn)/12) (:85-86) | Phase reset coupling `reset_noise_amount`, wrap at 1 ± 0.025·amount, reflection (:135-164) | Env start 0.3 + 0.7a (:104) |
| **am** | Recorded tone sample at rate 2^tune (±0.5 oct) (am:snaredrum.ts:22) | sample | — | none (sample) | Recorded noise sample | Exp release from t=0, τ = TONE 40-200 ms (snaredrum.ts:29; preset.ts:73) | — | Level |
| **rrb** | Two sines | 122·(1 + 0.975·tune^1.1) = 122-241 Hz and 1.35× (rrb:drums.js:303-307) | ×1.3 over 20 ms | env2 drop to 0.2 in 60 ms then 0.45/0.3 s | HP 1200 → LP 3000 + 9000·tone | decay 0.18 s, level 0.02 + 0.45·snappy | — | ×1.55 |
| **Mz909** | Two naive triangles | 185 / 330 Hz (ratio 1.78) × 0.8-1.25 (Mz909:SnareDrum.h:52, 98-99) | ×(1 + 0.5·e^(−t/12 ms)) | τ 50 / 28 ms | two LPs 2.5-11 kHz by TONE, SVF HP 500 Hz | τ 75 ms fixed; TONE = brightness | softClip | trigger height |
| **Rep** | Sines | 185 / 340 Hz (ratio 1.84) (Rep:SnareDrumVoice.cpp:47-51) | 1 + 0.6·e^(−90t) | e^(−17.5t) fixed | SVF 1.6-3.8 kHz Q 1.5 | 0.65e^(−24t/s) + 0.35e^(−8t/s) | fastTanh | ×(1 + 0.5acc) |
| **ORB** | Tone sample sd1..sd5 by tune; 3 noise samples in a fixed 32-step rotation (ORB:tables/data.rs:508-516) | sample | — | sample | sample | held tone+30 blocks (43.5-228 ms), then ×0.998/pair τ ≈22.7 ms 🟡 (tr909.rs:158-162) | — | — |
| **netpd** | Tone sample rate 0.5-1.0× | sample | — | attack 0.3 ms, decay 200-1000 ms (abs/tr909-sd.pd:8, 53) | Snappy sample | **40 ms hold**, then TONE 50-2000 ms (:46, 58-59) | — | — |

Other ratios: SCLOrk/SC example snare909 185 & 330 Hz (1.78) with a 1 kHz `Latch` noise for grit (SCLOrkSynths:SynthDefs/drums/snare909.scd:14, 25-31); scdm blends 1.97 (808) → **1.47** (909) and a 37 ms noise hold (scdm:classes/DMSnare.sc:58-65); ER99 single 220 Hz triangle + 1 kHz notch; Tr8s 186/344 (1.85).

### 3.2 Most circuit-faithful algorithm 🟢 (Lemus circuit; mw909 block form)

```
# Lemus sd.cir (values above). mw909 block form per sample:
wiper = 1.25..2.5 V (TUNE); on pulse: bend = 2.38 V (τ 5.1 ms after), lock = 0.055 (τ 30 ms)
f1 = 90.64·2^(semis/12)·(wiper + 2·depth·bend + 0.045);  s1 = 4·f1/fs;  s2 = 1.5·s1·(1 + lock)
u1 = diode(5.868·vco1(s1), 10k, 1547);  u2 = diode(5.868·vco2(s2), 10k, 2247)
gated = softplus-knee(vbuf − 0.7) during pulse (and during hold4 for ENV4)
C83 (0.0918 µ·decay) ← 1k ← gated (pulse);  C83 −220k− C70 (4.7 n) −22k− Q50 base;  C70 := 0 during pulse
C82 (0.0442 µ·decay) ← 1k ← gated;          C82 −220k− C79 (10 n) −220k− Q51 base;   C79 := 0 during pulse
C68 (6.8 n): charge 14.4 V via 1k during pulse; 1M base + 10M leak; hold4 until V < 0.62 V
C67 (0.5264 µ·decay): ← 1k ← gated while hold4; → 0 V via 69k + 500k·tone; 220k base; 10M leak; ≥ −0.6 V
C73 (470 p): ← 1k ← gated (pulse); 220k base
lp   = SVF_LP(8110, Q 1.767)(HP47(0.2419·2.435·noise))
va   = HP1524(lp)·47/4747 ;  vb = SVF_HP(4047, Q 1.315)(lp)·47/2247
snap = HP7.2( smooth5ms(0.87·snappy)·(vcaGain(d67·100/220, 2.32)·va + 0.25·vcaGain(d73·100/220, 2.32)·vb) )
drum = pulse ? 0 : vcaGain(d70·100/22, 4)·u1·47/1547 + 0.912·vcaGain(d79·100/220, 4)·u2·47/2247
y    = −29.1·(drum + snap)
```

**Differences 🟢**: Lemus builds the VCOs from 4069UB MOSFET models whose rails move with the pitch envelope, and the coupling comes from the PULSE line lifting the comparators' threshold through D62/R275 10k (LMn sd.cir:74-80); mw909 imposes the 3:2 lock as a term, "not its mechanism" (mw909:SD.h:49-62). model909 fits a 1.637 ratio and a diode on the *sum* to get the 2f1−f2 line; 9W9 argues the opposite (shaping the sum creates a phantom 120 Hz difference tone, so each shell is rounded separately; 9w9_circuit.h:418-424). Plaits keeps only ratio, coupling-by-reset and the 40-70 ms hold.

### 3.3 Disagreeing constants 🟢/🟡

| Constant | Values | Traceable? |
|---|---|---|
| VCO ratio | 1.4706 = C69/C71 (Lemus nominal); 1.47 (Plaits, scdm); ≈1.46 (Drum9); 1.50 / 3:2 lock (mw909; Lemus unit fit → 1.52 effective); 1.585 (9W9 measured 205/325); 1.6373 (m909 fit, "Mars" 198/315 = 1.59); 1.35 (rrb); 1.78 (Mz909, SC); 1.84 (Rep); 1.85 (Tr8s) | **Schematic** = 1.47. Recordings show the pair locked near 3:2 (mw909 research/01:346; LMd voiceboard.cpp:753-755); 9W9/m909 fits read 1.59-1.64, possibly from a different measurement method or unit 🟡 |
| Settled f1 | 117.4/174.0/230.7 Hz over TUNE (mw909); 124.35-246.22 (Drum9); 122-241 (rrb); 196.9 (m909); 205 (9W9 default, 130-320 range); 185 (Mz909, Rep); 164.8 (Peaks) | mw909/Drum9/rrb agree on ≈120-240 Hz over TUNE; m909/9W9 values are single-setting fits |
| Bend | +216 Hz τ 5.1 ms (mw909); +142 Hz τ 6.37 ms (m909); τ 5.8 ms (Drum9); ×1.045 over 30 ms (9W9); derived τ C66·(R248+R249) = 5.7 ms (mw909 research/01:355) | Schematic for τ; depth disagrees by 50 % |
| Shell decay | τ 25.1/24.3 ms (mw909 fit); 20.8/16.9 ms (m909); 28-30 ms (9W9 measured on two refs); τ 57 ms (Rep) | Schematic topology (two-cap networks); values fitted |
| Noise hold | ≈24 ms (Lemus C68/R256; 9W9); hold4 until C68 < 0.62 V (mw909); 15.2 ms (m909); 34-40 ms (Drum9); 37 ms (scdm); 40 ms (netpd); 40-70 ms (Plaits) | Schematic C68 6.8 nF × R256 1 MΩ |
| TONE | Snappy decay via VR7 500k + R254 100k on C67 0.47 µF → τ 47-282 ms (Lemus; m909 100k + 500k·TONE; mw909 69k + 500k·tone ×1.12); noise release 40-200 ms (am); brightness LP (Mz909) | **Schematic**: TONE is the noise-envelope decay, not a filter |
| Snappy LP | 8.5 kHz (Lemus SK); 8110 Hz Q 1.767 loaded (mw909); 8.49 kHz Q 1.94 (mw909 research/01:48); 11.8 kHz Q 0.605 (m909 fit at its upper bound) | Schematic SK; the loaded-source reading (8.1 kHz) is the more careful |
| ENV4 end voltage | −0.1·accent (Lemus); 0 V with R254×0.69 (mw909); −0.52 V (mw909 research fit); +0.5 V·a (m909) vs −0.86 V (m909 JSON) | Unresolved |

---

## 4. Toms (LT, MT, HT)

### 4.1 Comparison table 🟢

| Project | Oscillators | Freq / tune | Pitch env | Amp env / decay | Noise / stick | Nonlinearity | Accent |
|---|---|---|---|---|---|---|---|
| **Lemus** | Three triangle VCOs per tom, comparator → two 4069 → integrator R 47k; caps LT C18/C19/C20 22n/33n/12n, MT 18n/27n/10n, HT 15n/22n/8.2n (LMn lt.cir:17, 69-89; mt.cir; ht.cir) | TUNE VR10 10k between R113 68k and R112 10k sets VDD → 1.70-3.41 V 🟡 (LMn lt.cir:51-55). Measured AR "pitch after" at TUNE 0/0.5/1: LT 62.5/90.9/123.1, MT 78.7/113.6/148.4, HT 90.8/133.8/175.1 Hz (LMu docs/circuit/toms.md:551-553). Unit VCO ratio LT 1.471, MT 1.481 vs 1.50 drawn (LMd voiceboard.cpp:745) | VSS only: −(VDD + V_C16·R64/R60 + V_C17·R64/R61); C16 0.1u × R60 2.2M = 220 ms, C17 0.047u × R61 470k = 22 ms (LMn lt.cir:56-68) | ENV1 C22 0.22u → R107 470k (103 ms 🟡); ENV2 C21 0.68u (MT/HT 0.47u) via DECAY VR11 500k (fit 600k) + R111 56k → C23 via R100 100k (38-378 ms 🟡); ENV3 C25 0.056u → R110 470k (26 ms 🟡) (LMn lt.cir:103-170) | Shared tom noise: R190 22k / C161 4.7n, SK HP ≈720 Hz (C51/C52 4.7n, R191 10k, R192 220k), steady path R194 100k (47k before SN 426700), burst VCA Q33 C54 4.7n "≈1 ms" (LMn tomnoise.cir:7-14, 37-56); into VCO3 VCA via R114 22k (lt.cir:132) | VCO1: Q18 across diodes while C24 0.01u (MT 6.8n, HT 5.6n) holds — "hard clipping at first, then soft" (LMn lt.cir:90-101) | Gain 1 + R119/R120 + R119/R118, +0.68 V offset (LMn lt.cir:34-38) |
| **mw909** | 3 VCOs, same caps, R 47k, reset 10k (mw909:Tom.h:178-182, 205) | f_s = K·(wiper + V0), wiper 1.705-3.409 V; K 35.28/40.74/49.21 Hz/V, V0 −0.088/+0.056/−0.023 → settled LT 57.0/87.1/117.2, MT 71.7/106.5/141.2, HT 82.8/124.7/166.6 Hz 🟡 (Tom.h:184-195, 307, 390-392). VCO2/VCO1 0.679/0.673/0.675; VCO3/VCO1 1.88/1.77/1.95 | fast 3.02 V τ 22.1 ms, slow 0.645 V τ 220 ms on VSS; up slope ∝ VDD, down ∝ VSS → f = f_s·2/(1 + VDD/VSS) (Tom.h:148-149, 208, 312-313, 381-395) | ENV1/ENV2/ENV3 with per-tom cap scales (fitted), decayEnd 0.324/0.339/0.319 V "UNVERIFIED" (Tom.h:79-89, 178-195, 422-446) | ×1.1739, one-pole LP 1311.2 Hz, SVF HP 782.2 Hz Q 1.134; tick via HP 3.23 kHz on C54 VCA; one copy per tom (hardware shares one) (Tom.h:213-218, 457-468) | 10k into 2.247k diode table; Q18 overdrive min(1, drive/13.2) "UNVERIFIED" (Tom.h:109-111, 403-417) | −0.54 V buffer offset (dsp/TransistorVca.h:73) |
| **m909** | 3 triangles on shared rails, down-slope at f·abs(VSS)/VDD | f1 60.75/91.5/120.06 Hz; VCO2 ratio 0.628/0.613/0.726; VCO3 1.708/1.634/1.700 (m909:t9_cal.h:73-75) | vf 2.908/1.973/3.389 V τ 21.4/25.2/24.5 ms; vs 0.723/0.617/0.634 V τ 225.8/222.7/164.1 ms | t1 133.3/93.2/99.3 ms; τ_D 56.9-306.8 / 30.0-244.0 / 23.3-240.5 ms; t3 57.2/37.1/47.7 ms | RBJ BP ≈400 Hz Q 0.51-0.74 (fit; circuit network peaks ≈900 Hz per m909 research/909-circuits.md:339); tick τ 0.47 ms | VCO1 overdrive 12200/(10000/d + 2200) | **Output gain** 0.45/1.0 (contradicts its own start-voltage claim) |
| **9W9** | 3 triangles, ratios **1 : 1.50 : 2.75** from caps ("same resistor, f ∝ 1/C") (9W9:9w9_tom909.h:10-26, 51-54) | 68 / 102 / 132 Hz measured ("68.5 / 102 / 131.5"), trim pots 50-90 / 80-125 / 110-170 Hz (9w9_engine.c:153-174; 9w9_pots.h:79-109) | ×1.12 falling over 200/180/160 ms ("71 → 64.5 Hz on the low tom") | Fundamental on Decay pot (1700/1050/1100 → t60 ≈1.0/0.64/0.66 s); VCO2 0.55 @110 ms, VCO3 0.45 @70 ms fixed (9w9_tom909.h:111-124) | BP 1200 Hz Q 1.2, 8 ms (9w9_tom909.h:80, 126-129) | tanh(2x)/tanh 2 per VCO | Output gain |
| **Drum9** | LT only; caps 22n/12n/33n into fitted tune→freq map (Drum9:toms.lib:86-118) | tunefreq.par | — | VCO3 env ymax 8.93, rate 19.9/s, hold 45 ms; VCO1 decay "TODO" (toms.lib:35, 74-80) | — | — | — |
| **am** | Recorded samples at 2^tune (±0.5 oct) | sample | sample | Hold 30 ms then τ 40-150 ms (am:preset.ts:72, 198) | — | — | Level |
| **rrb** | Sine | base × (0.8 + 0.5·tune), base 90/108/122 Hz | ×1.2/1.2/1.3 over 40/40/50 ms | (0.75/0.55/0.5)·(0.3 + 0.7·decay) s | 6 kHz LP noise 40 ms | — | — |
| **Rep** | Sine + 0.08·2nd | 92/132/185 Hz × 2^((tune−0.5)·1.4) (Rep:TomVoice.cpp:45-52) | ×(1 + (0.80 + 0.35acc)·e^(−30t)) | e^(−6t/(0.25 + 2.1·decay)) | unfiltered noise × e^(−175t) | fastTanh | — |
| **Mz909** | Naive triangle | 100/140/200 Hz ±½ oct (Mz909:Toms.h:33, 52) | ×(1 + 0.6·h·e^(−t/30 ms)) | length × 60-350 ms | LP 1.8 kHz τ 12 ms | softClip | trigger height |
| **ER99** | Triangle (+ second at f+100 Hz on LT only, via the noise gain) | 100/200/300 Hz | ×2 over 100 ms | 200 ms | 0.05 over 100 ms | shaper | — |

### 4.2 Most circuit-faithful algorithm 🟢 (mw909 block form of the Lemus/schematic circuit)

```
vdd = wiper + V0 ;  at pulse: fast = 3.02 V, slow = 0.645 V; then decay τ 22.1 ms·sw, 220 ms·sw
vss = vdd + 2·depth·(fast + slow);  s0 = 4·K·2^(semis/12)·vdd/fs;  down = s0·vss/vdd
t1..t3 = vco_i(up = s0·r_i, down = down·r_i),  r = 1, 0.679, 1.88 (LT)
C24: charge 13.8 V via 100 Ω during pulse, 1M base;  over = min(1, drive/13.2)
u1 = lerp(diode10k(t1), diode(10k ∥ 1k)(t1), over);  u2, u3 = diode10k
g1 = twoSourceBase(ENV1 via 470k, ENV2 via 220k)
C_A ← 100 Ω ← gated(pulse); → 0.324 V via 56k + 500k·1.022·k; −100k− C_ENV2 −220k→ Q20 base
ENV3 ← 100 Ω ← gated; 470k base; 60M leak
noiseIn = smooth5ms(2·noiseKnob)·(−(g54·HP3230(tn)·47/1047 + tn·22/100))·47/22k
tn = SVF_HP(782.2, Q 1.134)(LP1311(1.1739·2.435·noise))
y = −30.74·(g1·u1·em + 1.031·g2·u2·em + g3·(1.304·u3·em + noiseIn)),  em = 47/2247, Vsat 2.91
```

**Differences 🟢**: model909 keeps the asymmetric-slope VCO but fits every amplitude; 9W9 keeps the three VCOs at cap ratios but puts the upper two on fixed short envelopes because "after ~60 ms the ring is very nearly a pure sine" (9w9_tom909.h:111-117); everyone else uses one sine/triangle with a sweep.

### 4.3 Disagreeing constants 🟢/🟡

| Constant | Values | Traceable? |
|---|---|---|
| VCO ratios | 1 : 1.5 : 2.75 from caps, VCO2 lowest (9W9; Lemus caps); mw909 VCO2/VCO1 0.679 (=1/1.47), VCO3/VCO1 1.88; m909 fitted 0.61-0.73 and 1.63-1.71; Lemus unit fit 1.471/1.481 | Schematic caps give 1.5 (33n/22n) and 1.83 (22n/12n) relative to VCO1; real units measure ≈1.47-1.48 |
| Pitch | AR measured LT 62.5-123.1, MT 78.7-148.4, HT 90.8-175.1 Hz over TUNE (Lemus); mw909 settled LT 57-117, MT 72-141, HT 83-167; m909 60.75/91.5/120.06; 9W9 68.5/102/131.5; mw909 README 91.6/111.6/130.9 (cited in 05); rrb 90/108/122; Rep 92/132/185; Mz909 100/140/200; ER99 100/200/300 | Lemus table is measured on a real unit at 11 TUNE points: the best reference |
| Pitch env τ | 22 ms + 220 ms (schematic: Lemus, mw909); m909 fitted 21-25 / 164-226 ms; 9W9 ×1.12 over 160-200 ms; Rep 33 ms; Mz909 30 ms | **Schematic** (R61·C17, R60·C16) |
| Tom noise filter | SK HP ≈720 Hz (Lemus); LP 1311 + HP 782 Q 1.134 (mw909 loaded); research "LP 1.54 kHz × SK HP 722 Hz Q 2.35" corrected (mw909 research/01:507, 670); m909 BP ≈400 Hz (fit) vs ≈900 Hz (its own research); 9W9 BP 1200 Hz | Schematic HP ≈720-780 Hz; m909's fit disagrees with its own part values |
| Accent | start voltages with −0.54/+0.68 V offset (mw909/Lemus); output gain (m909, 9W9, others) | Schematic: start voltages |

---

## 5. Rim shot

### 5.1 Comparison table 🟢

| Project | Structure | Frequencies / Q | Excitation | Envelope | Nonlinearity / filter | Accent |
|---|---|---|---|---|---|---|
| **Lemus** | Three bridged-T resonators fed by one pulse (C111 0.018u differentiator, D89) (LMn rs.cir:31-36, 53-70) | R407 470k / C112-113 0.01u / R394 2.2k; R414 330k / 0.027u / R411 2.2k; R416 470k / 0.0047u / R404 2.2k → 495/219/1053 Hz, Q 7.3/6.1/7.3 🟡. Unit fit caps +2.7/−2.0/+3.2 % (LMn voiceboard.cpp:731-735). **Measured AR 222 / 481 (−8.0 dB) / 1019 (−18.7 dB) Hz; 220/480 Hz ring 7.2/4.6 ms; −6/−20/−40 dB at 9.7/21.5/85 ms** (LMu docs/circuit/rshc.md:521-523) | Pulse | C119 0.047u via R401 2.7k, R403 1M → τ 47 ms 🟡 (LMn rs.cir:44-52) | Mix R408 12k, R415 12k, R417 3.3k (12k early) → D91/D92 clipper; output HP C121/C122 0.01u gain 2 (fit bypasses it) (rs.cir:72-92) | ×3.13 |
| **mw909** | 3 bridged-T, TPT closed form with tan(x)/x prewarp and decay correction (mw909:dsp/BridgedT.h:11-21, 50-77) | F1 494.9 → 481 Hz Q 7.3; F2 218.8 → 222 Hz Q 6.1; F3 1053 → 1019 Hz Q 7.3 (trimmed to measurement) (RS.h:13-16, 88-90); ring τ 4.84/8.78/2.28 ms derived vs 4.6/9.6/2.8-3.0 measured (research/01:541-543) | Kick 0.5 V (fit; derived 2.2 V "a stand-in, not a derivation"), τ 0.79 ms (RS.h:36-45, 91, 106-107) | C119 0.047µ via R401 2.7k for a 1 ms gate, R403 1M → ≈47 ms (RS.h:25-26, 116, 245-251) | ±13.5 V rails; diode gIn 1/12k+1/12k+1/3.3k, load 12.68k; LP 14.47 kHz; SVF HP 228.8 Hz Q 1.58 (RS.h:113-119, 255-258) | VCA envelope only |
| **Drum9** | Bridged-T BPFs from components | 494 / 218 / 1053 Hz, Q 7.3/6.1/7.3 (Drum9:rs.dsp:73-80) | — | fitted accent envelope | fitted rational shaper; HP from schematic (rs.dsp:85-97) | fitted |
| **m909** | 3 Chamberlin SVFs clamped ±13.77 V | 476.1 Hz Q 7.19 g 23.6; 213.5 Hz Q 10.09 g 3.73; 1020.9 Hz Q 7.95 g 10.71 (m909:t9_cal.h:79-91) | Kick 1.763 V, τ 3.0 ms | (0.55/1.0)·e^(−t/100.1 ms) | Rim diode table; LP 3 kHz; RBJ HP **120 Hz** Q 0.55 (comment still says 229 Hz) | Env start |
| **9W9** | Two biquad BPs pinged by a 2-sample impulse + noise inside the pulse (9W9:9w9_perc909.h:87-108) | 210 / 480 Hz (480/210 = 2.286 pinned), Q 10 / 11 measured "ring 15.5 ms at 210 Hz, 7.5 ms at 480" (9w9_perc909.h:53-58; 9w9_engine.c:186-198, 398) | 2-sample impulse, noise 0.35 | −100 dB over 200 ms ("−30 dB at ~30 ms") | gains 60 / 32, HP 120 Hz | Output |
| **rrb** | Sine partials | 221 / 480 / 1000 / 1700 Hz at 1 / 0.45 / 0.2 / 0.1 (rrb:drums.js:157-168, 314) | noise BP 2500 Hz 10 ms | 70 ms | — | — |
| **ER99** | 200 fixed noise floats through 3 BPs | 220 / 500 / 950 Hz Q 10.5 (ER99:generator.ts:135-145) | — | 30 ms | shaper ×20 | — |
| **Rep** | Fixed sines | 250 / 495 / 1580 Hz (Rep:RimShotVoice.cpp:44-46) | — | e^(−65t) | fastTanh | — |
| **Mz909** | 2 SVF BPs (808 structure) | 500 Hz Q 15.7, 1700 Hz Q 32 (Mz909:RimShot.h:33-35) | shaped pulse | τ 4.5 ms | HP 350 Hz | — |
| **Tr8s** | Sines | 265 / 520 / 1640 Hz | — | — | tanh | — |

### 5.2 Most circuit-faithful algorithm 🟢 (mw909)

```
edge: kick = 0.5 V; gate = 1 ms; else kick *= exp(−dt/0.792 ms)
for F1..F3: bridgedT(a = tune/(Rb·C'), b = tune/(2.2k·C'), d = 2·tune/(Rb·C'·decay), drive = b·kick), clamp Vout ±13.5 V
            C' = C/trim (481/494.9, 222/218.8, 1019/1053.1);  Rb 470k/330k/470k;  C 10n/27n/4.7n
node = diode( Σ(kick + u_k)/R_k / gIn ),  R = 12k, 12k, 3.3k
C119: ← 2.7k ← (vbuf − 0.1) during gate; 1M·decay into base; g = vcaGain(d·0.1, 0.8)
y = 34.6·SVF_HP(228.8, Q 1.58)( LP14.47k( −g·node·680/12680 ) )
```
Bridged-T state equations (mw909:dsp/BridgedT.h:11-21): dw/dt = a·u, du/dt = −d·u − b·w + drive, a = 1/(R2·C1), b = G_M/C2, d = (C1+C2)/(R2·C1·C2), w0² = a·b.

### 5.3 Disagreeing constants 🟢

| Constant | Values | Traceable? |
|---|---|---|
| Ring frequencies | 495/219/1053 Hz from parts (Lemus, Drum9, mw909 nominal); measured 481/222/1019 (AR, Lemus; mw909 trims to these); Regebro 218/502/1019; Rob Roy (early, R417 12k) 221/459/899 (LMu rshc.md:539-543); m909 476/213.5/1021; 9W9 210/480; rrb 221/480/1000/1700; ER99 220/500/950; Rep 250/495/1580; Mz909 500/1700 | **Schematic** gives ±3 % of measured; early units differ on F3 (R417 12k vs 3.3k) |
| Output HP | 228.8 Hz Q 1.58 (mw909, m909 research); 120 Hz Q 0.55 (m909 fit); bypassed (Lemus fit) | Schematic says 229 Hz; two fits drop it, unresolved |
| Excitation | derived 2.2 V vs 0.5 V stand-in (mw909); 1.763 V (m909) | mw909 admits stand-in |

---

## 6. Hand clap

### 6.1 Comparison table 🟢

| Project | Noise filter | Burst generator | Burst timing | Tail ("reverb") | Accent |
|---|---|---|---|---|---|
| **Lemus** | MFB band-pass IC26b R208 47k, R209 10k, C42/C43 4.7n, R207 150k → f0 963 Hz, Q 2.13, gain −1.6 (LMu rshc.md:169-171), run at 2× | AN6912 quad comparator: window C62 0.027u / R229 1M = 2 ms + R229·C62·ln 3 = **31.7 ms**; sawtooth ENV1 on C65 0.47u rises via R220 82k / D54, slammed to −15 V by Q86 through R223 330 Ω (τ 0.16 ms) when it crosses p = −10.1 V; C64 1n / R226 68k kick a 4th tooth at window end; after the window ENV1 recovers via R224 470k + R238 15k (τ 0.23 s) (LMu rshc.md:136-152) | **Measured AR 0.21 / 10.57 / 21.90 / 32.38 ms**; nominal model 0.08 / 12.64 / 25.08 / 31.78; calibrated (C65 0.39u) 0.23 / 11.21 / 21.85 / 31.57 (LMu rshc.md:527). Regebro 0.4/10.6/21.3/30.8; Rob Roy 11.8/24.3-25.8 (rshc.md:539-542). One sample set shows 7-14 ms spacing hit to hit (rshc.md:549) | C55 0.47u / R204 1k / C57 0.47u band ≈80-440 Hz into VCA Q37; env D52 → C59 0.1u → R233 470k → C61 0.1u → R234 470k (LMn hc.cir:107-121). Measured AR tail 94 ms (60-250 ms) / 122 ms (120-300 ms) (rshc.md:531) | Accent buffer 3.23·ACC + 1.5 V → 4.06/6.88/13.54 V at codes 10/21/47 (rshc.md:126); measured accent 21→47: +5.11 dB (rshc.md:533). OTA BA662A I_ABC from Q38 split vs TM trimmer (0.255 SN, fit 0.30) |
| **mw909** | SVF BP 962.9 Hz Q 2.133, unity peak × −1.596 (mw909:CP.h:123, 292-293) | u: during slam ×exp(−dt/0.144 ms); in gate u += (1−u)(1−e^(−dt/30 ms)); refire when u ≥ 0.31 + 1.0·t[s]; gBurst = (exp(−14u + β(1−u)) − e^−14)/(1 − e^−14) (CP.h:32-59, 248-255); "generator's wiring is UNVERIFIED" | Model 0 / 10.0 / 21.9 / 31.3 vs target 0 / 9.8 / 21.5 / 31.4 ms (CP.h:34-35); gate 31.4 ms (CP.h:104, 128) | LP 440 Hz·47/3347 × VCA(C59→R233→C61→R234→Q37, caps ×0.80 fit) · (2·rev)² (CP.h:107, 127, 278-289); derived eigen-τ 18/123 ms, measured ≈90 ms (research/01:603) | β = 0.85·ln(vbuf/vbuf_normal) into the burst exponent (CP.h:248-255) |
| **m909** | TPT SVF BP 889.75 Hz Q 1.686 (JSON: 988.6, Q 1.557) | ctl reset to 1 at each onset, τ 23.3 ms; after 4th τ 134.2 ms; g = (e^(D·ctl) − 1)/(e^D − 1), D ≈7.41 | 0 / 10.56 / 25.02 / 29.83 ms (JSON 10.9/23.9/29.8) | LP 489 Hz × (e^(−t/117.1 ms) − e^(−t/14.5 ms)) | 0.7/1.0 on bursts |
| **Drum9** | MFB BP | 79 Hz saw → 12.7 ms spacing 🟡, 31 ms window, 30 ms per-pulse decay, last 150 ms (Drum9:cp.dsp:63-70) | — | 2 ms gate ×13.5·accent → RC 500k·0.1u → RC 470k·0.1u (cp.dsp:54) | — |
| **9W9** | Biquad BP 950 Hz Q 2 (fit "burst spectrum 925") + HP 400 Hz (9W9:9w9_engine.c:204-210) | 4 events, levels raw 0.62/0.70/0.86/1.0 compensated to 1.22/1.35/1.68/1.0, each exp to −100 dB over 50 ms (9w9_perc909.h:175-195) | spacing 12 ms pinned (9w9_engine.c:358) | Starts at the 4th event, level 0.58, −100 dB over 345 ms (τ ≈30 ms) | Output |
| **Niner** | Cytomic SVF BP Q 1.8, 500-5000 Hz default 1200 (Niner:src/dsp/clap.rs:79-87) | Triangular "tents" at 0/10/20 ms, 5 ms wide (clap.rs:90-118) | 10 ms | From 30 ms: 0.7·e^(−6t/tail), tail 50-400 ms (clap.rs:120-134) | — |
| **rrb** | BP 1100 Hz Q 1.3 → HP 600 Hz | full then setTarget(0, at+1 ms, τ 3.5 ms) (rrb:drums.js:171-185) | 0 / 11 / 22 ms | at 33 ms, 0.12·level, τ ≈109 ms | — |
| **Rep** | SVF BP 1180 Hz Q 1.8 | e^(−4.5·frac(t/10 ms)) for t < 30 ms (Rep:HandClapVoice.cpp:47-52) | 0/10/20 ms | 0.75·e^(−(t−30 ms)·7/(0.25 + 2.2·reverb)) | — |
| **Tr8s** | BPs 1220 + 3500 Hz | e^(−3.9·frac) | 4 × 9.6 ms | parallel from t=0 | — |
| **Mz909** | SVF BP 1150 Hz Q 1.8 | 4 teeth τ 2.5 ms (Mz909:HandClap.h:33-37) | 9 ms apart | 0.8·(e^(−t/110 ms) − e^(−t/7 ms)) | — |
| **ER99** | HP 900 Q 1.2 → BP 1200 Q 0.7; tail BP 2200 Q 2 | 5 pulses peaks 0.1/0.8/0.5/0.3/0.2, setTarget τ dc/3… (ER99:generator.ts:3-30) | 0, dc, 2dc, 3dc, 4dc; dc = 10 ms (knob 2-60) | 250 ms | — |
| **netpd** | Recorded clap | Sliced at offsets `0 451 959 1405 1860 2371 2820 29745` samples; **3 slices chosen at random from 6** per hit, then tail (netpd:abs/tr909-hc.pd:45, 72-81) | 10.2-11.6 ms | recorded tail | — |
| **scdm** | BP 1250 Hz Q 0.35 | 4 bursts 0.7 → 0.0007 over 20 ms | gap 4 + 20·color = 10 ms, ±35 %·color jitter (scdm:DMClap.sc:60-67) | room 0.15-1.3 s | — |

### 6.2 Most circuit-faithful algorithm 🟢 (mw909 block form of the AN6912 generator)

```
trigger: (if asleep: prime BP with 4 ms of noise); slam 0.4 ms; gate on; β = max(−14, 0.85·ln(vbuf/vbufNormal))
u: during slam u *= exp(−dt/0.144 ms); in gate u += (1 − u)(1 − exp(−dt/30 ms));
   refire slam when u ≥ 0.31 + 1.0·t[s];  after gate (31.4 ms; final slam at gate end) u recovers with τ 200 ms
gBurst = (exp(−14u + β(1 − u)) − e^−14)/(1 − e^−14)                     # exponential OTA law
band   = −1.596·SVF_BP_unity(962.9·2^(tune/12), Q 2.133)(2.435·noise)
burst  = HP1941( HP180.9(band)/40 · gBurst )
reverb = LP440(band)·47/3347·vcaGain(d61·100/470, 1.0)·0.855·(2·rev)²
y      = −64.1·trim·(burst + reverb)
```
Lemus runs the actual comparator netlist; its teeth spacing is set by C65 (τ = (R220 ∥ 485k)·C65) except the first interval and the fourth tooth, which is the window's end (LMu rshc.md:315-317, 486-489).

### 6.3 Disagreeing constants 🟢

| Constant | Values | Traceable? |
|---|---|---|
| BP centre / Q | 963 Hz Q 2.13 from MFB parts (Lemus, mw909); 889.75 Q 1.686 / 988.6 Q 1.557 (m909 header / JSON); 950 Q 2 (9W9); 1100-1250 Hz (rrb, Rep, Tr8s, Mz909, scdm); Niner 1200; "Oden's 1140 Hz is not this circuit" (LMu rshc.md:171) | **Schematic** = 963 Hz |
| Tooth times | measured 0.21/10.57/21.90/32.38 (AR) and Regebro 0.4/10.6/21.3/30.8; mw909 0/10.0/21.9/31.3; m909 0/10.56/25.02/29.83; Lemus nominal 12.64/25.08 (C65 0.47 µF), fit 11.21/21.85 (C65 0.39 µF); fixed 10 ms (Niner, Rep), 11 ms (rrb), 12 ms (9W9), 9 ms (Mz909), 9.6 ms (Tr8s), 12.7 ms (Drum9) | Window end = 31.7 ms from R229·C62 (schematic); inner teeth depend on C65 (an electrolytic, fit −17 %) |
| Number of pulses | 4 incl. window-end tooth (Lemus, mw909, m909, 9W9, Mz909, Tr8s); 3 + tail (Niner, rrb, Rep) | Schematic: 4 |
| Tail | measured τ 94/122 ms (AR windows); mw909 ≈90 measured vs 123 derived; m909 117.1 ms; 9W9 ≈30 ms; Niner 180 default | Schematic two-RC network; measured ≈90-120 ms |

---

## 7. Hi-hats (CH, OH)

### 7.1 Comparison table 🟢

| Project | ROM layout | Clock / tune | Clock rendering | DAC | Envelope / VCA | Filters | Choke | Accent |
|---|---|---|---|---|---|---|---|---|
| **Lemus** | One 32 KiB ROM, 6 bits (byte >> 2) (LMn hihat.cpp:179); OH counter 0..0x5FFF (24 576), CH 0x6000|((n+65)&0x1FFF) for 8 192, **65-sample lead-in skipped** (hihat.cpp:138-155; hihat.h:97) | Astable R492 12k, C160 470p, kAstable 2.808 → 63.14 kHz → **31.57 kHz** sample clock; unit fit 31 577 Hz; ideal 1/(2.2RC) would be 40.8 kHz; measured 31.57/31.58 (AR), 31.56-31.58 (Rob Roy) (LMu docs/circuit/hh.md:46-49; LMd hihat.h:93-94). No TUNE | Each latch edge as an integrated Kaiser-windowed sinc step, 16 steps long, cutoff 0.45, β 9, latency 8 (LMn hihat.cpp:19-23, 57-87); sample voices at 2× board rate (LMu docs/model.md "Rates") | RA9 5k…160k + 450 Ω latch R → C157 10u → R482 22 Ω (LMd hh.cir:45-59) | Q74 empties C135 1u per trigger; charges via R452 100k + OH DECAY VR23 1M(A), plus R451 10k + CH DECAY VR21 100k when CLOSED; I = (5 V − V_C135)/R453 220k → OH τ 0.1-1.1 s, CH τ ≈9-100 ms 🟡 (LMn hh.cir:66, 77-92). Anti-log pair Q84: gain exponential in accent | Two SK LPs ≈4th-order Butterworth at 27 kHz; late C134 0.01u → ≈720 Hz HP, early 10u (LMn hh.cir:93-105; LMd revisions.h:37) | One counter + one C135: a CH restarts the counter in its region (LMn hihat.cpp:264-277) | Codes CH 25/40 (55 with full TA), OH 32 (47) (LMu docs/firmware.md:190-195) |
| **mw909** | 32 768 words 0..63, 32 = silence; OH 0x0000-0x5FFF, CH 0x6000-0x7FFF (mw909:dsp/Rom.h:19-24) | `kHatClockHz = 31900` MEASURED via ZOH sinc nulls (dsp/PcmClock.h:31; research/05:386-392); service manual "≈60 kHz ÷ 2 = 30 kHz"; ideal 40.3 kHz (research/02:57, 180-198). Extension TUNE ±12 st (HiHat.h:260-263) | Double-precision edge accumulator; each word a band-limited step at its exact fractional time; kernel = step response of Kaiser sinc (β 9.5, −6 dB at host Nyquist) **folded with both Sallen-Key stages by pole-residue integration**, 256 phases, linear between phases; 32/48/64 taps (dsp/PcmChain.h:117-121, 180-198; dsp/PcmBlep.h:13-23, 73-77, 102-226, 350-370; PcmCommon.h:33-41) | D(c) = (Σ bit_i·2^i·(1+e_i) − 32)/32, bit tolerances 0.5/0.5/0.75/1/1.5/2 % ASSUMED; coupling HP 3.4 Hz per clock edge (PcmChain.h:58-78, 192-193) | u held 1 during 2 ms trigger, then ×exp(−1/(τ·fs)); τ = C135 1 µF × (CH: R451 10k + 100k·d ∥ OH path; OH: R452 100k + 1M·audioTaper(d)), audio taper k = 2 ln 9 → CH 9.5/46.2/71 ms, OH 100/200 ms/1.1 s 🟡 (HiHat.h:105-111, 247-272; PcmCommon.h:126-129). **Residual data envelope** (because their ROMs are flattened): closed −40 dB·x^1.25, open −36 dB·x^6 (HiHat.h:30-35, 224-246). Control smoothing τ = R453 220k·C156 1000p = 0.22 ms | SK1 5.6k/5.6k, 1200p/1000p → 25.9 kHz Q 0.548; SK2 5.6k/5.6k, 2700p/390p → 27.7 kHz Q 1.316 (PcmCommon.h:53-71); output HP 22k·C134 0.01 µF = 723 Hz late, 10 µF early (HiHat.h:125-127) | Choke on: one circuit; region change writes old channel back to 0 (HiHat.h:274-300; PcmChain.h:35-39) | exp((V − V_normal)·spanDb/ΔV…), span CH +6.8 dB, OH +7.2 dB FITTED; accent does not change decay (HiHat.h:48-53; PcmCommon.h:87-96) |
| **Drum9** | Closed starts at 2^15 − 2^13 = 24 576; SR flip-flop picks region (Drum9:hh.dsp:27-35); ships 32 KB `hh.bin` | 31.5 kHz fixed (hh/tune.par:1) | Integer index, zero-order hold at host rate (function.lib:128): aliases | s·5/63 (function.lib:132) | CH τ 9.5-69 ms, OH 69-183 ms 🟡, holds 2.15/2.24 ms | 22 Ω/10 µF HP, two SK LPs, level HP (hh.dsp:79-87) | region switch | — |
| **naoki** | `hi_hat_wav[32767]`; OH 0..0x603F, CH from 0x6040 (naoki:hi_hat_wav.hpp:6-9); 8-bit bytes with 2 LSBs 0 (6-bit) | Timer2 reload `tune + 168`, two overflows per sample → 1 MHz/(256 − reload) = 11.36-40 kHz 🟡 (main.cpp:150-167; instruments.hpp:95-98) | Hardware DAC (external 6-bit) | external | analog (not in firmware) | analog | One pointer; newest hit wins (instruments.hpp:139-165) | PWM CV vel+128 |
| **avrhh** | 24 576 bytes packing 32 768 6-bit samples 4-in-3; OH bytes 0..18444, CH from 18447 (avrhh:AVR909.ino:25, 88, 144-153) | TCA0 PER 625 = 32 kHz at 20 MHz; 1 V/oct `PER = (25 MHz/8000)/2^(adc·5/1024)` (AVR909.ino:38-42, 51, 105-108) — 25 vs 20 MHz inconsistency | PORTD output | external | external (3 control lines) | external | One pointer; 1 ms line drop on retrigger, 5 ms lockout (AVR909.ino:75-126) | — |
| **Mz909** | Separate synthesized ROMs: CH 21 600 words, OH 24 000 (Mz909:RomProfiles.h:49, 84) | 48 kHz (Roms.cpp:39); no hat tune | ZOH staircase with band-limited step residual: Kaiser sinc cutoff 0.47, β 6, ±16 taps, 64 sub-sample phases; latency 16 (Rom.h:46-194) | −32…31 /32 | shared envelope; CH τ 40-360 ms, OH 60-400 ms; VCA threshold (e − 0.3)/0.7 (HiHat.h:45-46, 62, 79) | 30 Hz DC HP | Shared player swaps ROM and decay (HiHat.h:50-57) | height^1.661 (+10 dB at 2×) |
| **Rep** | Synthesized arrays: CH 4096, OH 16 384 at 32 kHz (Rep:Source/DSP/TR909RomData.h:18-22) | 32 kHz × tune (±0.175 oct) | **Linear interpolation at host rate**, no ZOH (Source/DSP/CymbalVoice.cpp:90-105) | linear /31.5 (comment says nonlinear ladder) | e^(−t·k/ds), CH k 26, OH 3.6 | SVF 6500 Hz Q 1.4 | ×0.965 per sample (SR-dependent) (CymbalVoice.cpp:137-146) | ×(1+0.45acc) |
| **am** | Recorded CH 7368 / OH 22 086 frames at 44.1 kHz | rate 2^tune | linear interp | — | CH hold 6 ms + τ 8-60 ms; OH hold 12 ms + τ 30-160 ms (am:preset.ts:74-75) | — | Shared monophonic channel, 7 ms linear fade (am:channel.ts:36; common.ts:14) | level |
| **9W9** | OH sample; CH plays the same buffer with a shorter gate (9W9:9w9_engine.c:221-242) | rate 0.25-4× | linear interp | — | exp to −100 dB over decay (OH 20-1200 ms, CH 15-300 ms) | — | 3 ms exp fade of the other hat (9w9_engine.c:419-430) | vgain |
| **ORB** | Samples | — | — | — | CH m = DT^8 (τ ≈15 ms at decay 0) | — | CH sets OH multiplier 0.996/pair (τ ≈11 ms) (ORB:tr909.rs:147, 336-357) | — |
| **netpd** | Samples | — | — | — | CH hold 3 ms + 50-1000 ms; OH hold 20 ms + 300-2000 ms | — | Mutual `"stop, 0 5"` 5 ms ramp (netpd:abs/tr909-ch.pd:51; oh.pd:52) | — |

Synthesized (non-ROM) hat sources, for completeness: Plaits `hi_hat.h` is an 808 model (six squares 1.0/1.304/1.466/1.787/1.932/2.536 × 414 Hz, MI:plaits/dsp/drums/hi_hat.h:58-61); rrb uses 808 squares ×1.3 (rrb:drums.js:9, 189-212); mw909 has an optional `MetalSynth.h` (8-32 log-spaced partials per band, xorshift noise, tuned by ear, mw909:dsp/MetalSynth.h:75-115).

### 7.2 Most circuit-faithful algorithm 🟢 (mw909 PCM chain; Lemus equivalent)

```
on trigger (sample 0 of next render): counter = region start; clock phase = 0; u = 1 (held 2 ms)
period = fs / fclk            # fclk = 31.9 kHz (mw909) | 31.57 kHz (Lemus); cymbals 28.3-56.6 kHz
for each host sample n:
  while next_edge < n+1:                          # exact fractional edge time
     code = rom[counter++]; if counter == region_end: write step to 0 (RUN/STOP closes VCA)
     d   = DAC[code]                              # (Σ bit_i 2^i (1+e_i) − 32)/32
     cs += (1 − e^(−2π·3.4/fclk))·(d − cs); x = d − cs     # DAC coupling HP
     v   = g(t_edge)·x                            # g linearly interpolated inside the host sample
     ring.addStep(v − v_prev, frac(next_edge))    # step kernel = Kaiser sinc (β 9.5) ⊛ SK1 ⊛ SK2, 256 phases
     next_edge += period
  u   = (n < 2 ms) ? 1 : u·exp(−1/(τ·fs))         # τ = 1 µF × R(CH/OH DECAY pots)
  g   = u · residualEnv(counter) · accentGain     # residual only needed for flattened ROM images
  y[n] = hold + ring.pop();  y[n] = HP_TPT(723 Hz late | 0.72 Hz early)(y[n])
```
Lemus: same structure but the D/A, VCA and filters are a netlist run at 2× the board rate, and the edge kernel (16-step Kaiser β 9, cutoff 0.45) does not include the analog filters (LMn hihat.cpp:19-23).

### 7.3 Disagreeing constants 🟢

| Constant | Values | Traceable? |
|---|---|---|
| Hat sample clock | 31.57 kHz measured on two units (Lemus); 31.9 kHz from ZOH nulls (mw909); 31.5 (Drum9); 32 kHz (Rep, avrhh default); 48 kHz (Mz909, invented); ideal astable 40.3-40.8 kHz; SN "≈60 kHz ÷ 2" | Parts give 40.8 kHz only with ideal gates; both measured values are **fitted (rec)**; Lemus's is the more direct measurement (several units) |
| CH decay | Measured AR CH t(−20 dB) 25/78/93 ms at DECAY 0/50/100 % (OH DECAY 0); 120-121 ms with both DECAYs 100 % (LMu hh.md:478-482); mw909 fit targets 20/54/65/79/88 ms (DECAY 0-100 %) (HiHat.h:36-47) | Schematic RC (1 µF × R451 + VR21) ∥ OH path; mw909 and AR targets differ by up to 24 ms at mid travel |
| OH decay | AR t(−20 dB) 137/203/220/239/278 ms at OH DECAY 0-100 % (LMu hh.md:479); service manual −14/−20 dB at 290/490 ms, which mw909 follows while noting a recorded OH reaches −20 dB at 0.25 s (HiHat.h:36-47) | Recordings and Lemus agree; mw909's manual-based target is ≈2× too long |
| CH region start | 0x6000 (mw909, Drum9); 0x6000 + 65-sample lead-in skip (Lemus); 0x6040 (naoki data) | Lemus from logic timing |
| Output HP | 723 Hz (C134 0.01 µF, late) vs 0.72 Hz (10 µF, early) | Schematic production change |
| Accent span | CH +6.8 dB, OH +7.2 dB (mw909 fit); CH −7.08 dB / OH −7.29 dB at accent 0 vs 1 (Lemus measured vs model, hh.md:298-299); Mz909 +10 dB at 2× | Exponential law is schematic (anti-log pair); spans fitted |

---

## 8. Crash and ride

### 8.1 Comparison table 🟢

| Project | ROM / length | Clock / TUNE | Envelope | Filters | Accent |
|---|---|---|---|---|---|
| **Lemus** | 32 768 samples; stops when counter reaches 0x8000 (LMn cymbals.cpp:362) | 4011UB astable R443 6.8k + TUNE VR25 10k(B) rheostat, C131 470p, R442 10k (33k before SN 392600) → astable 56-112 kHz → **sample clock 28-56 kHz**; 36.68 kHz at TUNE centre (unit) (LMn crclk.cir:17, 49-53; cymbals.h:22-23; cymbals.cpp:72-76). Clock timed by running the clock netlist at 100 MHz at 41 TUNE points, Catmull-Rom between (cymbals.h:118-119). Unit fits VR25 8355 Ω, VR27 9031 Ω, C130 450.6p (LMn voiceboard.cpp:760-764) | Counter bits 9-14 → second 6-bit DAC (RA11) → R432 **270k (crash)** / R439 **470k (ride)**: "the current falls in 64 steps of 512 samples to none" (LMn cr.cir:18-19, 58; rd.cir:59) | As hats: SK LPs, ≈723 Hz HP (C127/R431) | Shared DAC8; exponential in accent |
| **mw909** | 32 768 words (PcmClock.h:59-67) | f = 56 600/(1 + (1 − k)) → 28.3 / 37.73 / 56.6 kHz at TUNE 0 / 0.5 / 1 (fit); schematic pot ratio 1.47 (2.47:1) kept unused as `kCymbalPotRatioSchematic` (PcmClock.h:32-43) | Address-locked staircase step = counter >> 9 (64 steps); g(x) = (1 − a·x)/(1 + b·x), crash a 0.992 b 2.25, ride a 0.97 b 3.4 (fitted) (Cymbal.h:26-33, 85-86, 176, 205-210). Targets crash −10/−20/−30 dB at 354/607/776 ms, ride 194/564/761 ms (TUNE 50). Smoothing R432·C126 0.27 ms, R439·C125 0.47 ms | Same SK chain; HP 10 µF → 0.72 Hz (Cymbal.h:132) | Crash +7.9 dB, ride +7.7 dB fitted; shared DAC follows partner (Engine.cpp:544-545) |
| **Drum9** | 32 KB cb.bin/rb.bin | 27.5-57 kHz linear in TUNE, default 0.7275 (Drum9:cymbals/tune.par; cb.dsp:18) | address >> 9 → 6-bit DAC, linear, exp(7.77·accent) scaling (cymbal.lib:28-35) | — | exp |
| **Mz909** | 45 600 words synthesized (0.95 s at 48 kHz) (Mz909:RomProfiles.h:151, 227) | clock ratio 0.68-1.47 (Cymbal.h:40) | none (plays to end) | 30 Hz HP | height^1.661 |
| **Rep** | 32 768 synthesized at 32 kHz | 2^((tune−0.5)·1.6) | e^(−t·k/ds), crash 1.35, ride 1.15 | SVF 4800/5200 Hz | — |
| **am** | Recorded ≈905 ms each | rate 2^tune ±0.5 oct | none | — | level |
| **ORB** | samples, T909 pitch table 256·2^((tune−64)/144) (ORB:tables/mod.rs:484-526) | ±5.3 st | none (m = 1) | — | — |

### 8.2 Algorithm 🟢
Same PCM chain as §7.2 with: no 2 ms hold, no choke, `env = g(counter >> 9)` instead of the RC envelope, clock from the TUNE pot. → Lengths at 28.3 / 37.73 / 56.6 kHz: 1.158 / 0.868 / 0.579 s 🟡 (mw909 arithmetic). The envelope is locked to the address, so it stretches with TUNE (mw909:Cymbal.h:176; LMn cr.cir:18-19).

### 8.3 Disagreeing constants 🟢
| Constant | Values | Traceable? |
|---|---|---|
| Clock at centre | 36.68 kHz (Lemus unit); 37.73 kHz (mw909 fit) | Both fitted; range 28-56 kHz agrees and is schematic (pot rheostat + astable) |
| Clock law | Lemus: SPICE-timed 41-point table; mw909: 56.6/(2 − k) fit; Drum9: linear 27.5-57 | mw909 notes the schematic 1.47 pot ratio does not match the measured unit |
| Envelope law | Linear 64-step DAC current through 270k/470k (Lemus, Drum9); rational fit (mw909) "service-manual drawings show a plateau-then-fall crash; code follows the measured unit" | Schematic topology agrees (64 steps of 512 words); law shape fitted |

---

## 9. Techniques worth adopting

### 9.1 Noise generator (shared LFSR) 🟢
- **Hardware** (Lemus from parts; LMu docs/circuit/noise.md:28-60, 76-100; LMd noise.h:7-27): two HD14006 chained to 36 stages; feedback x[n] = x[n−13] ⊕ x[n−31] (x^31 + x^13 + 1, period 2^31 − 1 = 1.86 h at 320 kHz); stages 32-36 are a pure delay (output 35 clocks late). Clock: 4070 astable R184 10k / C47 100p. Ideal-gate formula 2.2RC = 455 kHz; gate-level simulation with input capacitance through R185 33k gives **320 kHz typical**, 279-341 kHz over 60 random units. Output 0/15 V (≈14 V loaded), mean 7.5 V. Power-on: input held high for **37 ms** (C46/R182), then the sequence is identical after every power-on.
- Lemus rendering: the exact time-average of the zero-order-hold bitstream over each output sample (a box filter, exact for ZOH), with sub-steps for oversampled partitions (LMd noise.cpp:32-49).
- nsrc: 31-bit LFSR bit31 ⊕ bit13, 300 kHz phase accumulator, startup 7500 forced-high clocks (25 ms), 16-tap Hamming sinc at 300 kHz (header claims 32), cites Electric Druid (nsrc:Source/NoiseSource.cpp:19-28, 87-131; NoiseSource.h:47, 101, 110-111; README.md:126-128). 🟡 16 taps at 300 kHz is a weak anti-alias filter.
- naoki: x^31 + x^13 + 1, seed all ones, clocked ≈250 kHz from the main loop (jittery) (naoki:main.cpp:476, 513-527).
- mw909: documents the LFSR (36 stages, 455 kHz derived) but uses xorshift32 summed ×4, PSD-defined σ = (1/154.919)·√(fs/2) so in-band level is sample-rate independent; 2.47e-4 V²/Hz bus PSD (mw909:dsp/Noise.h:26-53; BD.h:187-189). coolsynth: 3.0e-4 V²/Hz, "about 380 kHz".
- **Who shares it**: BD, SD, LT/MT/HT, CP share one generator; RS uses none (mw909:src/Engine.cpp:112, 186, 586-601; Lemus voiceboard). The toms additionally share one tom-noise circuit (Lemus `tomnoise.cir`). m909 and Rep give each voice its own generator (not faithful).
- Recommendation 🟡: bit-exact LFSR at 320 kHz with per-sample box averaging (cheap: ~7 LFSR steps per 48 kHz sample) and a 37 ms power-on fill.

### 9.2 Anti-aliasing and oversampling 🟢
| Project | Analog voices | Sample voices |
|---|---|---|
| mw909 | No oversampling; triangle as integrator with RC-discharge reset and 2-point **polyBLAMP** at corners (1-sample delay, unreported) (mw909:dsp/TriangleVco.h:13-26, 148-155) | Exact-edge BLEP with analog filters folded into the kernel (§7.2) |
| cool | polyBLAMP (Esqueda/Välimäki/Bilbao DAFx 2016) at ≈96 kHz: 2× below 70 kHz host, polyphase IIR all-pass elliptic half-band, ≈−96 dB (cool:Tr909BassDrum.h:372-382; src/synth/Part.h:119-121; HalfBand2x.h:12-21) | n/a |
| Lemus | Board at 2× host below 80 kHz; SD and CP noise filters at a further 2×; Kaiser half-band FIR decimation, last stage 32 taps/side 110 dB (LMu docs/model.md "Rates"; LMd oversampler.h:9-24). 4× tried and removed: +0.9-3.4 dB above 16 kHz, nothing below 8 kHz, 1.5× CPU, not heard in A/B (LMu model.md) | 2× board rate; Kaiser sinc steps |
| m909, 9W9, Mz909, Rep, Drum9 | Naive triangles (Mz909: "1/n² harmonics make it unnecessary", Vco.h:25-48) | m909 linear interp; Drum9 ZOH; Rep linear |
| MI | polyBLEP for squares; Peaks runs its hat SVF twice per sample "for stability" (MI:peaks/drums/high_hat.cc:79-82) | — |

### 9.3 Variable-clock 6-bit playback 🟢
Best practice found (mw909, Lemus, Mz909 all converge): keep a fractional edge clock at the ROM rate; at each edge emit a **band-limited step** of the DAC/VCA output at its exact sub-sample time (BLEP of a zero-order hold), then run (or pre-fold) the reconstruction filters. Kernel parameters: mw909 Kaiser β 9.5, 32/48/64 taps by quality, 256 phases, SK filters folded in, latency taps/2; Lemus β 9, 16 steps, cutoff 0.45, latency 8; Mz909 β 6, ±16 taps, 64 phases, cutoff 0.47, latency 16. Avoid: linear interpolation at host rate (Rep, 9W9, am), integer-index ZOH at host rate (Drum9). Firmware-style alternative: naoki reloads an 8-bit timer per sample (`tune + 168`).

### 9.4 ROM images for hats/cymbals 🟢
- **mw909 pipeline** (mw909:assets/rom/PROVENANCE.md:30-49; tools/rombuild/main.cpp:110-205; src/rom/RomBuild.cpp:53-167): CC0 VCSL recordings (`HiHat_HitC_v4_rr2_Mid`, `HiHat_HitO_rr2_Mid`, `susCymb2_hit_stick_mf1` / `_mp1`) → sox left channel, trim (CH 7.5 ms + 400 ms; OH 7.8 ms + 1.0 s; cymbals 0 + 1.1 s) → voicing EQ RBJ at 44.1 kHz (OH HP 800 Hz Q 0.5; crash HP 1 kHz Q 0.707 + 4 dB high shelf at 6 kHz; ride HP 1 kHz) → remove mean, onset at 5 % of peak minus 1 ms → Kaiser β 10 sinc resampler (24 zero crossings) to 31.9 / 37.73 kHz, cutoff 0.40/0.45 → **flatten** by a centred 25 ms RMS (floor −40 dB) → normalise 99.9th percentile to full scale → `code = 32 + floor(31.5·v + 0.5)`, no dither → 2 ms fade, last word 32, pad with 32. The voice re-applies a fitted residual envelope (§7.1) because real 909 ROM data is compressed, not flat. Internal inconsistency: research recommends a 2-5 ms RMS tracker, `Rom.h:40` says 20-50 ms, code uses 25 ms.
- **Mz909**: STFT reshaping of noise + partials to 18 band energies per frame (frame 512, hop 128), onset shaped 1 ms at a time for 40 ms (Mz909:Roms.cpp:41, 105-251), fitted to RD-9 measurements.
- **Rep**: invented partials (not useful).
- User ROM import: mw909 runs the same `romFromAudio` off the audio thread with a lock-free handover (mw909:src/Machine.h:93-98, 174-180).

### 9.5 Hat choke 🟢
Circuit-faithful: one counter and one envelope capacitor; a CH trigger restarts the counter in the CH region and empties C135 (Lemus, mw909, Drum9, naoki, avrhh). mw909 adds a "choke off" mode with two copies (HiHat.h:274-300). Fade-based approximations: 3 ms exp (9W9), 4 ms setTarget (rrb), 5 ms linear (netpd), 7 ms linear (am), ×0.996 per sample pair (ORB), ×0.965 per sample (Rep: sample-rate dependent, avoid). Firmware: CH and OH share one trigger line plus a held select level (latch 2 bit 3: 1 after CH, 0 after OH); CH wins on a shared step (LMu firmware.md:172-177; Nava:Clock.ino:119-122).

### 9.6 Clap multi-pulse envelope 🟢
Circuit (Lemus): comparator window 31.7 ms, sawtooth slammed by Q86 each time it crosses threshold, exponential OTA → spikes; 4th tooth = window end. Block approximations, best first: mw909 (state machine with refire threshold rising in time and exp OTA law, §6.2), m909 (onset table + exp gain table), 9W9 (4 events with rising levels, tail from 4th), fixed-spacing tents (Niner, Rep, rrb). Hit-to-hit variation: real units vary (7-14 ms on one set, LMu rshc.md:549); netpd picks 3 of 6 recorded slices at random; scdm jitters ±35 %; Niner reseeds noise per hit.

### 9.7 Accent 🟢
Circuit: accent DAC voltage ×3.13 (BD/SD/RS) or 3.23 + 1.5 V (HC) sets envelope **start voltages** (Lemus, cool, mw909). Firmware codes in §10.3. Approximations that apply accent as output gain (m909 toms, 9W9, am, Rep) lose the timbre change.

### 9.8 Parameter smoothing, denormals, triggers 🟢
- Smoothing: mw909 5 ms one-pole on BD Attack/Shaper, SD Snappy, tom Noise; others change R/C instantly; engine 10 ms linear ramps on level/pan/send/drive (mw909:BD.h:223-224; SD.h:208; Tom.h:270; Engine.cpp:50). Hat control smoothing as circuit τ 0.22 ms (mw909:HiHat.h:107). coolsynth re-analyses a WDF sub-circuit on resistor change, per block. Lemus ignores knob moves < 1e-4 and rebuilds solver matrices between blocks; a running cymbal clock retunes by scaling the remaining half-period (LMn plugin/TR909.cpp:89; cymbals.cpp:221-224). Niner 10-20 ms linear. m909, Rep: none.
- Denormals: `ScopedNoDenormals` (mw909, cool, Mz909, Rep, nsrc); `killDenormal` < 1e-30 (mw909:dsp/Math.h:45-48); Niner `is_subnormal()` flushes in every filter. Voice sleep thresholds: 1e-7 V (mw909), 1e-5 V (Lemus, Mz909, every 32 samples in Mz909); mw909 adds a non-physical drain C/0.5 s once drive < −70 dB so nodes can sleep (dsp/TransistorVca.h:35-53).
- Trigger: hardware pulse 2 ms (one panel scan, measured 1.89-2.16 ms; LMu firmware.md:346). Sample-accurate render splitting at each hit (mw909:src/Machine.cpp:7-11, 416-425); Lemus runs trigger edges in 8 sub-steps; block-quantised triggers in Rep (one audio block) and m909 (32 samples = 0.67 ms).
- Retrigger: m909 half-cosine declick over 2 ms (m909:t9.c:401-420); voices reset VCO phase on trigger (mw909, Lemus by circuit, 9W9, MI synth SD); ER99 never resets (wrong).

---

## 10. Sequencer and timing

### 10.1 Firmware ground truth (Lemus runs v4.0 ROM; checked against a real unit) 🟢
Source: LMu `machines/tr909/docs/firmware.md` and `docs/sequencer.md`.
- **Clock**: 48 ppqn; 16th = 12 ticks, 32nd = 6, 8th triplet = 16, 16th triplet = 8 (firmware.md:348). Tempo tick ETM1 = floor(1 099 138 / B) µs, B = 32 + floor(225·v/256), v = filtered TEMPO A/D → **36.4-290.0 BPM in 224 steps of ≈1.14 BPM** (firmware.md:310-316). Display shows v + 36.
- **Panel/voice scan**: every 10th A/D interrupt (192 µs each) → 1.92 ms or 2.11 ms (mean ≈2.04 ms) (firmware.md:157-159, 344). Triggers go out only at scans, so **step timing jitters by one scan (sd 1.0-2.0 ms)** (firmware.md:374-375).
- **Trigger groups**: BD/SD/LT/MT on one scan, HT/RS/HC/HH/CR/RD on the alternate scan: on any step the two groups are **1.89-2.16 ms apart, either first** (firmware.md:145-151, 347).
- **Shuffle**: SHUFFLE/FLAM + key 1-7: the first 16th of a pair is 12 + s ticks, the second 12 − s, s = key − 1 (0-6) → **50-75 % swing**; 32nds (12 + s)//2 (keys 1=2, 3=4, 5=6, 7); none on triplets or an odd last step (firmware.md:349; sequencer.md:65-68). Real unit vs emulation at 113.7 BPM: first 16th 131.58/142.85/153.96/165.15/175.12/186.48/196.96 ms for keys 1-7, all within 0.9 ms (firmware.md:364-375).
- **Flam**: SHUFFLE/FLAM + key 9-16; the main note comes f + 4 or f + 5 group periods (≈4.04-4.08 ms each) after the grace note, f = key − 9 → key 9: 15.9-20.6 ms … key 16: 43.8-49.0 ms; which of the two depends on the step's phase against the scan groups; HT (group B) is always f + 5; the first flam after START is always f + 5; tempo-independent (firmware.md:350). Real-unit flam per key (BD): 20.29, 20.28, 24.29, 32.48, 32.14, 36.09, 44.76, 48.57 ms; every recorded interval matches an emulated value within 0.7 ms (firmware.md:379-389). **Flam levels**: grace note at the normal code, main note at the accent code (firmware.md:199). Only BD-HT can flam (sequencer.md:22-24).
- **Accent codes** (6-bit DAC, V = 5·code/63; table at ROM 1F80 for BD-HT/RS/HC, 1FC0 linear for HH/CR/RD; TA = AN3 >> 3, 32 positions) (firmware.md:184-198):

| Voice | normal | accent | normal + full TA | accent + full TA |
|---|---|---|---|---|
| BD, SD, LT, MT, HT | 10 | 21 | 21 | 47 |
| CH | 25 | 40 | 40 | 55 |
| RS, HC | 21 | - | 47 | - |
| OH, crash, ride | 32 | - | 47 | - |

  Half TOTAL ACCENT: 14 and 33. The sequencer never reaches code 63. MIDI velocity sets `table[v >> 1] >> 1` directly: BD-HT/RS/HC v 1→2, 32→6, 64→14, 84→24, 86→20 (table dip), 88→27, 100→37, 127→63; HH/CR/RD ≈ v/2 (firmware.md:203-206). Same table in LMn `plugin/accent.h:14-54`.
- **Sync**: MIDI F8 = 24 ppqn, the firmware halves the measured interval to make the in-between 48 ppqn tick; steps land 0.8-5.0 ms after their clock (firmware.md:317-319, 352). DIN: each clock edge treated as an F8.
- **Other**: EXT INST note-off 5 ticks after note-on; tap-write guide RS at codes 22/7 (firmware.md:200-201, 288).

### 10.2 Implementations compared 🟢
| Project | Tick resolution | Shuffle | Flam | Accent |
|---|---|---|---|---|
| **mw909** | No tick clock; hit at floor((ppq − ppq0)·spp + extra + 0.5 + 1e-6) samples; shuffle stored in 1/96 beat (mw909:src/seq/Sequencer.cpp:126-131; SeqTiming.h:15) | keys 1-7 → 2·(key−1)/96 beat = firmware law; swing 50/54.2/58.3/62.5/66.7/70.8/75 %; own measurement 0.00/2.01/4.04/6.04/7.88/9.95/11.89 ticks; per-track override + global scale (Pattern.h:121-128; SeqTiming.h:27-37; research/05:91, 691) | 20 + 4·(key−1) ms clean, range 1-100 ms, grace on grid at `flamGrace` % (default 100) (Pattern.h:130-143; Sequencer.cpp:468-514) | Fitted codes 24 / 12 weak / +16 accent / +round(39·TA) (Voices.h:56-87) — **disagrees with firmware 10/21/47** |
| **Nava** | 96 PPQN; Timer1 CTC /8, OCR1A = (F_CPU/8)/((bpm·96)/60), integer-truncated (121 BPM plays 120.6) (Nava:define.h:105-109; timer.ino:9-26) | `{0},{0,−1},…,{0,−6}` ticks of 96 PPQN on every second step → 50-62.5 % (half the firmware's), 7 settings (define.h:356-371; Clock.ino:72-77) | 20-48 ms in 4 ms steps via Timer3 (4 µs/count, table 4999…11999), "flam timings from EchoBoy"; both hits same level; BD-HT only (define.h:373-374, 525; Mux.ino:39-75) | 12-bit DAC, `velocity << 5` mV; table "match with original TR909": BD/SD/toms/RS/CP high 50 / low 25 → 1.6 V / 0.8 V (matches firmware codes 21 / 10 → 1.67 / 0.79 V 🟡); total accent +4 per unit, 0-13 (define.h:122, 425-430; Mux.ino:23-68). mw909 research/03:244 says this table contradicts its comment; the code arithmetic (4 µs × 5000 = 20 ms) is consistent 🟡 |
| **NavaJ** | same | same | 20, 24, 32, 44, 60, 80, 104, 120 ms + flam repeats 1-25 (NavaJ:define.h:374; Mod.ino:52) | + per-step probability |
| **am** | Float position in bars per 128-frame quantum, frame-accurate placement (am:common.ts:5; channel.ts:26) | `ShuffleDelays[i] = i/32`, power-curve time warp per 8th pair → off-beat delayed by i/16 of a 16th (max 37.5 %); comment "too little shuffle by ear" (am:memory.ts:196-197, 315-363) | `10 + 4i` ms, i = 0-7 → **10-38 ms** (memory.ts:198) = the older scope figures Lemus shows are ≈10 ms short | Weak −18 dB, full −9 dB, + 9·knob dB with total accent |
| **Rep** | 16th steps, clock once per audio block | {0, 0.084, 0.166, 0.250, 0.334, 0.416} of a 16th, i.e. 1/12-of-a-16th steps (= 2 ticks of 96 ppqn), 6 positions to 70.8 % (Rep:GrooveSequencer909.cpp:270-313) | 0.010 + 0.005·interval s → 15-50 ms (comment says 10-45), block-quantised; grace vel 0.55 / main 1.0 (:247-259, 348-356) | Bug: normal velocity 0.85 > 0.75 threshold → every step accented (:337) |
| **ORB** (ReBirth) | 192 ppq, ticks quantised to 64-sample blocks (ORB:seq.rs:163-188) | 96·floor(t/96) + max(0, t mod 96 − shuffle/6): up to 21 of 48 ticks per 16th (43.75 %) | flam_tick = tick + flam·tempo/700000 + 1 → 0.446 ms/unit, 0-56.7 ms 🟡 | step ×0.8 / ×2.0 "double"; flam retrigger ×1.5 |
| **rrb** | Web Audio lookahead 120 ms on 25 ms timer | odd steps + 0.42·shuffle·step | grace 0.5 level, main 6 + 30·flam ms later | ×1.55 per step |
| **naoki** | 128 µs app tick; 24 ppqn sequencer clock, 192 positions per 2 bars (naoki:main.cpp:66-99; sequencer.hpp:15-21, 111-119) | not found | not found | levels 127/85/50 → PWM CV |
| **9W9**, **Mz909**, **m909**, **cool**, **Niner** | no 909 sequencer (host sequencing); Niner 16 steps, buffer-granular | — | — | — |
| **ER99** | setTimeout per 16th | offset = T·(1 − 16/(16 + swing)), swing 0-7 | not found | per step |
| **909-Drums** (karmellowh1) | 960 PPQ export; continuous scheduling | "Nine Swing" 0.5·sw (50-75 %), MPC 0.42, etc. (Source/dsp/Engine.cpp:52-65) | not found | — |
| **LoS.9x9** | per-sample | odd-step delay accumulates as tempo error 🟡 (Source/Sequencer.cpp:192-232) | flag only | 1.0 / 0.78 |
| **JSFE**, **MAME** | Disassembly: TM0/TM1/TMM and ETMM set-up, routine 0x17F8 halves the event counter (24 → 48 ppqn) 🟡 (JSFE:disassembly/disassem-markedup.txt:511-531, 3757-3781); MAME memory map DAC 0x4001-0x4008, triggers 0x4009/0x400A (MAME:roland_tr909.cpp:164-180) | not decoded | not decoded | not decoded |

### 10.3 Disagreements 🟢
| Quantity | Values | Ground truth |
|---|---|---|
| Internal resolution | 48 ppqn (firmware, Lemus; mw909 research "48 ppqn DERIVED, 96 UNVERIFIED", research/03:60, 349); 96 (Nava); 192 (ReBirth); none/sample-accurate (mw909, am) | 48 ppqn |
| Shuffle step | 1 tick of 48 ppqn per key (firmware, mw909, Rep ≈); 1 tick of 96 ppqn (Nava); 1/16 of a 16th (am); 0.446·… (ReBirth) | firmware: s/12 of a 16th, keys 1-7 |
| Flam | 16-49 ms quantised to the scan (firmware, measured); 20-48 ms clean (mw909, Nava); 10-38 ms (am, EchoBoy scope); 15-50 ms (Rep); 0-57 ms (ReBirth) | firmware; mw909 research/03:230-245 also lists 10-38 vs 20-48 as conflicting, Lemus resolves it with recordings |
| Flam levels | grace normal / main accent (firmware); equal (Nava); 0.55 / 1.0 (Rep); 0.5 / 1.0 (rrb) | firmware |
| Accent codes | 10/21/47 (firmware; Nava's 0.8/1.6 V agrees); 24/40/63 (mw909 fit) | firmware |
| Step jitter | 1-2 ms sd from the 2 ms scan (firmware, measured 1.0-1.3 ms RMS by mw909, research/05:692); mw909 optional 0-4 ms (research says 0-2) | firmware |
| Group offset | BD/SD/LT/MT vs the rest ≈2 ms apart per step (firmware) | not modelled by any implementation other than Lemus |

---

## 11. What could not be determined
- Why the printed BD parts give ≈54 Hz while units measure 49.2-49.5 Hz (two incompatible fits; Lemus notes 52.5-53 Hz on other units).
- The SD VCO 3:2 lock mechanism (Lemus models it through the PULSE-line threshold coupling and a +3.4 % C69 fit; mw909 imposes it).
- The BD click network's edge sense and Q (mw909 lists three different Q values and marks the edge UNVERIFIED; coolsynth/Lemus run the netlist with three schematic re-readings).
- Tom ENV2 end voltage (`decayEnd` ≈0.33 V) and Q18 overdrive law (mw909 UNVERIFIED).
- The clap's fourth tooth (model is a 0.2 ms spike, recordings show a full tooth) and its first interval (LMu rshc.md:347-348, 556).
- A unit's own noise clock (280-340 kHz spread; not measurable from recordings, LMu noise.md:100).
- The original hat/cymbal ROM data (not redistributable); only measurements of decay, clock and spectra exist. Whether the ROM data is "compressed" in level as mw909 assumes is inferred from its fit, not measured directly.
- Shuffle/flam tables from the firmware disassembly by JSFE: not decoded there; Lemus obtains them by running the ROM.
- Source for Vult Trummor, Hora Analog Drums: not found.
