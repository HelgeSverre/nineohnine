# TR-909 firmware: sequencer timing and trigger behaviour

Scope: what the TR-909's own firmware does about clock, tempo, shuffle, flam, trigger and accent output, MIDI in, hi-hat handling and pattern storage. The goal is a step sequencer that behaves like the hardware. This report follows on from report 04 (`04-sequencer-midi-panel.md`) and answers its open questions 1, 2, 3, 4 (CPU side only) and 7.

Confidence markers:
- 🟢 read directly in the firmware: an instruction, constant or ROM table, with its location given.
- 🟡 inferred: derived from code plus datasheet arithmetic, or from code plus an outside measurement.
- 🔴 guess.

"Not found" means I looked and the firmware does not say.

## How this was read

- Firmware: Roland TR-909 ROM v4.0, 8 KB, SHA-1 `b94374e2…15c4`. This is the same image as MAME's `tr909_v4.ic609`, and the repo's `german-chip/RolandTR909v4_0.BIN` is byte-identical. v1.0 (`bcd75490…3067`) was used to cross-check.
- Disassembly: github.com/Jacquot-SFE/tr-909-analysis at commit `7126e0b` (2022-07-24). The repo was cloned read-only and nothing in it was built or run.
- Citation format: `L1291 @08C9` means line 1291 of `disassembly/disassem-markedup.txt`, address 0x08C9. `ROM @1F80` means a byte offset in `rom-binaries/TR909-V4.EPR`. V1 addresses refer to `disassembly/V1/disassembly-untouched.txt`.
- The repo's own annotations are sparse and sometimes wrong. Examples: `ORI MKH,$01` is commented "Enable ADC IRQ" but actually masks it; several skip comments are inverted; and 0x0008–0x000F is decoded as code when it is the bit-mask table `01 02 04 08 10 20 40 80`. Every instruction's meaning was therefore re-derived from:
  - the NEC µPD7810/11 datasheet and the µPD78C10 user's manual in the repo's `datasheets/` folder (scanned PDFs, OCR'd locally);
  - MAME's µPD7810 core (`src/devices/cpu/upd7810/upd7810*.cpp`), for opcode semantics, skip and overlay rules (`MVI A` / `LXI H` string effect, `RETS`, `TABLE` = PC+3+A) and cycle counts.
- Memory map (MAME `src/mame/roland/roland_tr909.cpp`, 🟢 as MAME's reading of the board):
  - 0x4001–0x4008: eight accent DAC latches, data bits D1–D6 (mask 0x7E).
  - 0x4009: trigger latch 1 (D1–D5).
  - 0x400A: trigger latch 2 (D1–D6).
  - 0x4000 (read): key matrix.
  - CPU: µPD7810/7811 with a **12 MHz** crystal.
  - The firmware copies RAM shadows 0xFF00–0xFF09 to 0x4001–0x400A (L450-456 @02B4), which agrees with that map.

### Clock constants used throughout 🟢 (datasheet) / 🟡 (scanner period)

| Quantity | Value at 12 MHz | Source |
|---|---|---|
| CPU "state" | 3 oscillator clocks = 250 ns | µPD7811 datasheet fig. 3 note "1 CL = 3/f (250 ns: 12 MHz)" |
| Timer/event counter ECNT clock | φ/12 = **1 µs** | ETMM bits 1–0 = 00 → "internal clock (φ/12)" (µPD78C10 manual fig. 6-3; datasheet fig. 3 "4 CL") |
| A/D conversion | 192 states = **48 µs** per channel | datasheet p.4-82 "Conversion time: 48 µs"; manual table 8-1; ANM = 0 at L480 @02E5 |
| A/D interrupt (scan mode AN0–AN3) | every 4 conversions = **192 µs** | manual §8: "When all four conversion result registers contain results, the INTAD interrupt request is generated" |
| Key/LED/trigger scanner | every 10th INTAD = **1.92 ms nominal** (≈2.0 ms average, see below) | L40-45 @0020, L248 @0131 |
| MIDI baud check | SMH=0x0E, SML=0x4E: 12 MHz/24/16 = 31 250 | L524-527 @0334 (confirms the 12 MHz crystal) |

The scanner period is the time base for trigger pulse width, flam and trigger jitter. Nominally it is 10 × 192 µs = 1.92 ms. 🟡 However, the scanner routine keeps the A/D interrupt masked from entry until `ANI MKH,$FE` (L461 @02C8). I summed MAME's cycle table along the idle paths from INTAD entry to that unmask and got **1355–1605 states, about 339–401 µs**, depending on scan phase and LED column. That excludes interrupt-entry overhead and nested tick or MIDI interrupts.

Whenever that time exceeds 384 µs (two A/D periods), two A/D requests merge into one pending flag. That pass then lasts 11 × 192 µs = **2.11 ms**. Real passes should therefore alternate between 1.92 and 2.11 ms, averaging about **2.0 ms**.

Three outside sources support that average:
- the Service Notes' "2 ms" trigger pulse;
- Lemus' measured flam values (16/20 … 44/48 ms), from an emulator that runs the v4 ROM unmodified;
- Roland's own 2018 software flam table (20–48 ms in 4 ms steps), which is exactly 2·(f+5) × 2.0 ms (section 3).

Below I write **Ts** for the scanner period and give numbers for Ts = 2.0 ms, with the 1.92 ms nominal where it matters.

---

## Summary of answers

| # | Question | Answer | Conf. |
|---|---|---|---|
| 1 | Internal resolution | **48 ticks per quarter note**. 16th = 12 ticks, 32nd = 6, 8th-triplet = 16, 16th-triplet = 8. MIDI clock out = every 2nd tick | 🟢 |
| 1 | Tempo → timer | Hardware interval timer, period **T = ⌊1 099 138 / B⌋ µs** with **B = 32 + ⌊225·v/256⌋**, where v = 1…254 is the filtered TEMPO pot reading. Display shows v + 36 (37–290). Actual BPM = 1 250 000 / T = B × 290/255 ≈ 36.4…290.0 | 🟢 |
| 1 | Quantisation/jitter | Tick period exact to 1 µs and does not drift (hardware reload). Triggers are only latched by the ≈2 ms scanner, adding 0–2 scans of latency per step | 🟢 / 🟡 (ms) |
| 2 | Shuffle | Setting s = key−1 (0–6) lengthens the first step of each pair by s ticks and shortens the second by s. **16th: delay s/48 beat; 32nd: ⌊s/2⌋/48 beat; triplets: none.** An unpaired last step is not lengthened | 🟢 |
| 2 | Under DIN/MIDI sync | Each incoming 24-PPQN clock makes one tick, and a second tick is interpolated at **half the previous clock interval**, so shuffle still works in 48-PPQN steps | 🟢 |
| 3 | Flam | Second hit after **2·(f+5) scanner passes** (f = key−9, 0–7) for HT. BD/SD/LT/MT get that or 2 passes less, depending on scan phase. ≈20, 24 … 48 ms (HT); 16/20 … 44/48 ms (others). **Not tempo-dependent.** First hit = grace at normal level, second = accent level; Total Accent adds to both | 🟢 (counts) / 🟡 (ms) |
| 4 | Trigger pulse | One scanner pass, ≈1.9–2.1 ms | 🟢 / 🟡 |
| 4 | Accent output | 6-bit DAC per voice from two ROM tables, indexed by a "virtual velocity" v>>1. Sequencer v: normal 50, accent 80, RS/HC 80, OH/CR/RD 64, + Total Accent 0–31. Codes, e.g. BD normal 10, accent 21, accent + TA max 47 (of 63) | 🟢 |
| 4 | Voice order/offsets | Two fixed groups: **A = BD SD LT MT** and **B = HT RS HC HH CR RD**, latched on alternate scanner passes, so ≈2 ms apart; which group goes first varies | 🟢 / 🟡 (ms) |
| 5 | MIDI in | Notes 35–51 (map in §5). DAC = same table[vel>>1], **continuous, no threshold**, no Total Accent. Vel 0 and note-off ignored. Omni on at power-up, basic channel 10 | 🟢 |
| 6 | Hi-hat | One 2-bit field per step: off / CH normal / CH accent / **OH (both bits)**, so CH and OH cannot share a step. One trigger line plus a latched CLOSED/OPEN line; the CPU does no choke beyond that | 🟢 |
| 7 | Pattern data | 2 bytes per step for 11 voices (key layout, 2 bits for BD..HT/CH, 1 bit for RS/HC/CR/RD), 2 bytes per step for the 16 ext-MIDI tracks, 1 accent byte per step (bit 0 = Total Accent), 2-byte header (last step, scale, shuffle, flam, chain flag) | 🟢 |
| 8 | Other | Step counter advances before the step's triggers are computed. Start (INT) plays step 1 **5.12 ms** after MIDI Start is sent. Continue resumes mid-step. Scale or Last-Step change while writing restarts at step 1 on the next tick. GUIDE click levels. Curve-table glitch at index 43 | 🟢 |

---

## 1. Clock, tempo, resolution

### 1.1 Tick source 🟢
The tempo clock is the 16-bit timer/event counter ECNT counting 1 µs, cleared on ECNT = ETM1, with interrupt INTE1 (vector 0x0018).

```
033b: 69 0c        MVI  A,$0C        ; ETMM = 0x0C: clock φ/12 (1 µs), clear when ECNT = ETM1   L529-530
033d: 4d cc        MOV  ETMM,A
0345: 64 07 bf     MVI  MKL,$BF      ; only INTE1 (ECNT=ETM1) unmasked                           L533
```

The timer interrupt in internal mode (L197-223 @00E6-010A):

```
00e8: 55 63 03     OFFIW VV:63,$03   ; VV:63 bit0 = MIDI sync, bit1 = DIN sync; both clear → internal
00ec: 58 5b        BIT  0,VV:5B      ; alternate ticks
00ef: 30 5b        DCRW VV:5B        ;   odd tick: just tick
00f1: 8b           CALT ($0096)      ;   → 12A8 tick handler
00f4: 71 5b 01     MVIW VV:5B,$01    ;   even tick:
00f7: 69 f8        MVI  A,$F8        ;     send MIDI Timing Clock
00fb: 7d 08        CALF $0D08
00fd: 8b           CALT ($0096)      ;     and tick
00ff: 01 44 … 0105: 48 d3  DMOV ETM1,EA   ; reload period from VV:45:44 every tick
```

So there are two internal ticks per MIDI clock, giving **48 ticks per quarter note**, with MIDI clock out at 24 PPQN. The tick handler (L2939-2967 @12A8) increments the pending-tick counter VV:D1. The main loop consumes ticks one at a time (L2996-3029 @1313-1358: `DCRW VV:D1`, then `DCRW VV:60`) and calls the step routine when the per-step countdown VV:60 underflows. Ticks are counted, never dropped: a busy main loop runs late steps back to back.

### 1.2 Step lengths 🟢
Step routine at @08C9 (CALT 0x84), L1291-1399. VV:47 holds the scale bits (bit 5 = triplet, bit 4 = "double speed"). VV:60 = ticks in this step − 1.

| Scale (header bits 5:4) | Ticks/step | Code |
|---|---|---|
| 16th (00) | 12 | `MVI A,$0B` → VV:60 (L1348 @093A) |
| 32nd (01) | 6 | `MVI A,$05` (L1349 @093C) |
| 8th triplet (10) | 16 | `MVI A,$0F` (L1324 @090A) |
| 16th triplet (11) | 8 | `MVI A,$07` (L1325 @090C) |

The SPP code has the same numbers as 24-PPQN clocks per step: table `06 03 08 04` at ROM @1AE5 and @1B53 (L4170 @1AE2). This confirms report 04's clocks-per-step column.

### 1.3 Tempo pot → timer period 🟢
Pot filter (L3114-3135 @13FC). CR0 is AN0, the TEMPO pot, 8-bit. VV:31 only moves when the ADC differs by ≥2, and then lands at ADC∓1, so it stays in **1…254**. It is copied to VV:30. (Tempo memory and knob-pickup logic: L3137-3154 @1418.)

Period calculation, CALT 0xAA @1432 (L3156-3175):

```
1433: 01 30   LDAW VV:30         ; v = 1..254
1435: 6a e1   MVI  B,$E1         ; ×225
1437: 48 2e   MUL  B             ; EA = v·225
1439: 08      MOV  A,EAH         ; ⌊v·225/256⌋
143a: 46 20   ADI  A,$20         ; B = 32 + ⌊225v/256⌋   (32..255)
143d: 44 c5 10 LXI EA,$10C5      ; long division 0x10C582 / B:
1440: 48 3d   DIV  A             ;   high byte → VV:45
1446: 69 82   MVI  A,$82
1449: 48 3e   DIV  B             ;   low byte  → VV:44
```

Arithmetic:
- Tick period T = ⌊0x10C582 / B⌋ µs = ⌊1 099 138 / B⌋ µs, loaded into ETM1 at each tick (@00FF-0105).
- BPM = 60 000 000 / (48·T) = 1 250 000 / T.
- 1 099 138 = 1 250 000 × 255/290, so **actual BPM ≈ B × 290/255**.
- Displayed tempo = v + 36 (L3195-3201 @146C `MVI A,$24; EADD`, digits split at @0039), so the display reads **37–290**. This matches the manual's range. The real range is 36.39–290.02 BPM, which explains Lemus' "36–290".

| Display | v | B | T (µs) | Actual BPM | 16th step |
|---|---|---|---|---|---|
| 37 | 1 | 32 | 34 348 | 36.39 | 412.2 ms |
| 90 | 54 | 79 | 13 913 | 89.84 | 167.0 ms |
| 100 | 64 | 88 | 12 490 | 100.08 | 149.9 ms |
| 120 | 84 | 105 | 10 467 | 119.42 | 125.6 ms |
| 125 | 89 | 110 | 9 992 | 125.10 | 119.9 ms |
| 128 | 92 | 112 | 9 813 | 127.38 | 117.8 ms |
| 130 | 94 | 114 | 9 641 | 129.65 | 115.7 ms |
| 140 | 104 | 123 | 8 936 | 139.88 | 107.2 ms |
| 174 | 138 | 153 | 7 183 | 174.02 | 86.2 ms |
| 200 | 164 | 176 | 6 245 | 200.16 | 74.9 ms |
| 290 | 254 | 255 | 4 310 | 290.02 | 51.7 ms |

- Step size: the display moves in 1-BPM steps, but the timer only in steps of 290/255 ≈ 1.14 BPM. 30 of the 253 adjacent pot positions give the same B; for example, displays 126 and 127 both run at 126.24 BPM. The error against the display is −1.6 % at 37 and within ±0.6 % from about 60 BPM up. 🟢
- Timer quantisation: integer µs, so ≤0.03 % error at the fastest tempo. The reload is done in hardware on the compare match, so interrupt latency (tens of µs) shifts single ticks but never accumulates. A ±1 µs ambiguity on whether the period is ETM1 or ETM1+1 counts was not resolved and does not matter. 🟢
- Tempo changes take effect at the next tick after the pot is re-read. The pot is re-read about every 10 scanner passes (@0209 `CALT ($00AC)`). 🟢

### 1.4 Trigger jitter 🟢 (mechanism) / 🟡 (size)
The tick itself is accurate. Audible timing is set by when the scanner latches triggers (sections 4.3 and 4.4):
- after the main loop runs the step routine, the step's voices wait for the next matching scanner pass;
- group A and group B go out on alternate passes, so each group waits 0 to 2·Ts (≈0–4 ms);
- the two groups are exactly one pass (≈2 ms) apart.

This fits the "max step-to-step jitter, internal ≈4.46 ms" figure quoted in report 04 §4.4 (≈2·Ts plus main-loop latency). Report 04's forum claim that the CPU "polls the tempo oscillator every ~2 ms" gets the mechanism wrong: tempo comes from a hardware timer, and the 2 ms is the key/LED/trigger scanner.

---

## 2. Shuffle

### 2.1 Storage 🟢
The shuffle key handler (L1834-1868 @0BFA) stores key index 0–6 (keys 1–7; key 8 is ignored by `NEI A,$07`) in header byte 1 bits 2:0 and in VV:46. The pattern load (L1466-1468 @09FB) reads `ANI A,$07 → VV:46`.

### 2.2 Delay per setting 🟢
From the step routine (L1327-1360 @0910-0950). VV:32 bit 0 = step parity, VV:61 = steps left.

```
0927: 58 32   BIT 0,VV:32        ; second step of a pair?
092a: 5c 47   BIT 4,VV:47
092c: 69 17   MVI A,$17          ;   16th: 23 − VV:43   → length 24 − VV:43
092e: 69 0b   MVI A,$0B          ;   32nd: 11 − VV:43   → length 12 − VV:43
0930: 74 e0 43 SUBW VV:43
0934: 75 61 00 EQIW VV:61,$00    ; first step of a pair: is it the last step?
0938..093c:                      ;   yes → plain 12 / 6 ticks (no bounce on an unpaired last step)
093f: 01 46   LDAW VV:46         ;   no → s
0941: 46 0c   ADI  A,$0C         ;   12 + s
0943: 55 47 10 OFFIW VV:47,$10
0946: 48 21   SLR  A             ;   32nd: (12+s)>>1
0948: 63 43   STAW VV:43         ;   = length of the first step
```

So the first step (0-based even index: 1st, 3rd, 5th …) is lengthened and the second shortened. The **even-numbered steps 2, 4 … 16 (1-based) are delayed**. Triplet scales skip this code entirely: there is no shuffle in triplets.

Example timings at display 120 (T = 10 467 µs):

| Key | s | 16th: delay (ticks) | 16th: swing % | 16th: ms @120 | 32nd: delay (ticks) | 32nd: swing % | 32nd: ms @120 |
|---|---|---|---|---|---|---|---|
| 1 | 0 | 0 | 50.0 | 0 | 0 | 50.0 | 0 |
| 2 | 1 | 1 | 54.2 | 10.5 | 0 | 50.0 | 0 |
| 3 | 2 | 2 | 58.3 | 20.9 | 1 | 58.3 | 10.5 |
| 4 | 3 | 3 | 62.5 | 31.4 | 1 | 58.3 | 10.5 |
| 5 | 4 | 4 | 66.7 | 41.9 | 2 | 66.7 | 20.9 |
| 6 | 5 | 5 | 70.8 | 52.3 | 2 | 66.7 | 20.9 |
| 7 | 6 | 6 | 75.0 | 62.8 | 3 | 75.0 | 31.4 |

- 16th scale: delay = s/48 beat. This is exactly the KVR measurement and the Lemus statement, and key 7 = 75 % is now confirmed rather than extrapolated.
- 32nd scale: delay = ⌊s/2⌋/48 beat. Keys 1=2, 3=4, 5=6 and 7 pair up, which matches the manual's "four options".
- The delay is a fixed fraction of the beat, so it scales with tempo. The ≈2 ms scanner quantisation is a constant-ms error on top, so measured swing % strays more at fast tempos. That may be what the Gearspace "depends on tempo" claim saw. 🟡
- Changing the scale clears shuffle to key 1 (L1612-1614 @0AC1 `ANI A,$F0` on header byte 1). 🟢

### 2.3 Shuffle under DIN / MIDI sync 🟢
Each DIN clock (INT1, L20-27 → @00BC) or MIDI F8 in MIDI mode (realtime table ROM @1683 → @17BD → `CALL $17F8`) runs @17F8 (L3748-3775):

```
1804: 48 c0   DMOV EA,ECNT       ; µs since the previous clock (ECNT restarted at each clock)
1806: 48 a0   DSLR EA            ; half of it
1811/1815:    STAW VV:3E / VV:3D ; remember the half-period
181c: 48 d3   DMOV ETM1,EA       ; compare at half-period → interpolated tick
181e..1824:   ETMM=0 then 4      ; restart ECNT, free-running
1826: 8b      CALT ($0096)       ; tick now
```

When ECNT reaches the half-period, the timer interrupt (L224-241 @010B-0129) makes the interpolated tick. ETM1 is then set to 0xFFFF as a timeout; an overflow flag adds 0x8000 to the next measurement for very slow clocks. If a new clock arrives before the midpoint tick has fired (clock speeding up), the missed tick is inserted at a quarter period (@1817 `DSLR`). Ticks are never lost.

So under external sync the 909 still has 48 ticks per quarter:
- even ticks sit on the incoming clocks;
- odd ticks are placed from the previous interval.

Shuffle settings with odd s (keys 2, 4, 6) put the delayed step on an interpolated tick, which tempo changes and clock jitter push around. On the first clock after Start, the half-period stored from the previous run is used (@17FB-1803). In DIN mode each DIN clock is also re-sent as MIDI F8 (@00BC-00C0).

---

## 3. Flam

### 3.1 Storage 🟢
- Flam interval f = key−9 (0–7) lives in header byte 1 bits 6:4 (L1851-1858 @0C11) and in VV:3F.
- Clearing a pattern writes header `0F 40` (L2004-2007 @0CF0): 16th scale, 16 steps, shuffle key 1, **flam key 13** (f = 4). This confirms Lemus.
- There is no separate flam lane: **a flam is a voice whose accent bit and normal bit are both set** (BD/SD/LT/MT/HT only, see 3.2).

### 3.2 Which hit is which 🟢
Inside the step routine, 09B1 is called twice (L1385-1392 @097D-098B; body L1414-1426 @09B1):

```
0982: 6b aa   MVI C,$AA          ; group A byte (BD SD LT MT): all four can flam
0984: 79 b1   CALF $09B1
0989: 6b 02   MVI C,$02          ; group B byte: only HT (bits 1:0) can flam
098b: 79 b1   CALF $09B1
; 09B1:
09b3: 2b      LDAX (HL)          ; d = step byte
09b4: 60 8b   ANA  A,C
09b6: 48 21   SLR  A
09b8: 70 8b   ANAX (HL)          ; F = accent-bit positions of voices with both bits set
09ba: 3c      STAX (DE+)         ; VV:0C / VV:0E = F           → delayed hits, decoded as ACCENT
09bb: 16 ff   XRI  A,$FF
09bd: 70 8b   ANAX (HL)          ; d & ~F: flammed voices keep only the NORMAL bit
09bf: 60 9a   ORA  A,B           ; + any second hit still pending from the last step
09c1: 3c      STAX (DE+)         ; VV:0D / VV:0F               → immediate hits
```

- The **first hit is on the step time at normal level** (virtual velocity 50). This is the grace note.
- The **second, delayed hit is at accent level** (80).
- A flammed step cannot carry its own accent choice, because both bits are used up.
- Total Accent (VV:0A) is added to both hits when each one fires (@121D `ADDW VV:0A`).
- If the next step starts before the second hit has fired, that hit is moved into the next step's immediate group: it fires with the next step, at accent level plus that step's Total Accent. This can happen at 32nd scale or heavy shuffle at fast tempos, e.g. 290 BPM 32nds: 25.9 ms step < 36 ms default flam.

### 3.3 Interval 🟢 (counts) / 🟡 (ms)
- The countdown is `VV:5C = VV:3F + 5` (L1397-1399 @0997), loaded at every step.
- It is decremented only on **phase-B** scanner passes (L375-381 @0226).
- The group-A delayed hits fire on the phase-A pass where VV:5C = 0 (L390-393 @0246). The group-B delayed hits fire on the phase-B pass where it underflows.
- With N = f+5, walking through both scanner phases gives:
  - **HT (group B): always 2N passes.**
  - **BD/SD/LT/MT (group A): 2N passes if the first pass after the step was phase A, otherwise 2N−2.**

This is Lemus' "one of two values about 4 ms apart … high tom always gets the longer one", explained by the code. The interval is counted in scanner passes and **does not depend on tempo** (manual p.27 agrees).

| Key | f | Passes HT / others | ms at Ts = 2.0 (HT / others) | ms at Ts = 1.92 nominal |
|---|---|---|---|---|
| 9 | 0 | 10 / 10 or 8 | 20 / 20 or 16 | 19.2 / 15.4 |
| 10 | 1 | 12 / 12 or 10 | 24 / 24 or 20 | 23.0 / 19.2 |
| 11 | 2 | 14 / 14 or 12 | 28 / 28 or 24 | 26.9 / 23.0 |
| 12 | 3 | 16 / 16 or 14 | 32 / 32 or 28 | 30.7 / 26.9 |
| 13 (default) | 4 | 18 / 18 or 16 | 36 / 36 or 32 | 34.6 / 30.7 |
| 14 | 5 | 20 / 20 or 18 | 40 / 40 or 36 | 38.4 / 34.6 |
| 15 | 6 | 22 / 22 or 20 | 44 / 44 or 40 | 42.2 / 38.4 |
| 16 | 7 | 24 / 24 or 22 | 48 / 48 or 44 | 46.1 / 42.2 |

The Ts = 2.0 column equals Lemus' endpoints (16–20 ms, 44–49 ms) and Roland's 2018 software (TYPE2–9 = 20…48 ms). Report 04's interpolation 17 + 4.5·(key−9) ms (🔴) is superseded. Replicant909's "1 to 8 sub-clock ticks" is wrong: the unit is scanner passes, not clock ticks.

---

## 4. Trigger and accent output

### 4.1 Shadow registers and the latch write 🟢
At the end of every scanner pass (L450-461 @02B4-02C8):

```
02b4: ba        DI
02b5: 34 00 ff  LXI HL,$FF00     ; VV:00..07 = 8 DAC shadows, VV:08/09 = trigger shadows
02b8: 24 01 40  LXI DE,$4001
02bb: 6b 09     MVI C,$09
02bd: 31        BLOCK            ; copy 10 bytes → 0x4001..0x400A, 13 states (3.25 µs) per byte
02be: 71 08 00  MVIW VV:08,$00   ; clear trigger latch 1 shadow
02c1: 05 09 08  ANIW VV:09,$08   ; clear latch 2 shadow EXCEPT bit 3 (hi-hat CLOSED/OPEN select)
```

- **Pulse width = one scanner pass** (set on pass k, written low on pass k+1), so ≈1.92–2.11 ms. This matches the Service Notes' "5 V, 2 ms". 🟢 / 🟡
- The accent DACs are written in the same burst, 3–30 µs before the trigger bytes, and **hold their value until overwritten** (they are never cleared).
- If the same voice is triggered again on the very next pass (only possible from MIDI), the latch stays high with no new edge, so two triggers less than one pass apart merge into one. 🟢

| Latch | Bit | Voice | DAC (0x4001+n) |
|---|---|---|---|
| Trig 1 (0x4009) | 1 / 2 / 3 / 4 / 5 | BD / SD / LT / MT / HT | 0 / 1 / 2 / 3 / 4 |
| Trig 2 (0x400A) | 1 | RS | 5 (shared with HC) |
| | 6 | HC | 5 |
| | 2 | HH trigger | 6 |
| | 3 | HH **CLOSED(1)/OPEN(0) select**, latched | – |
| | 4 / 5 | CR / RD | 7 (shared) |

(Decoded from the scanner, L400-449, and the MIDI note table, ROM @173B, which agree.)

### 4.2 Level: "virtual velocity" and the two DAC tables 🟢
Each voice gets a 7-bit virtual velocity v. The DAC byte is `table[v >> 1]`, and the 6-bit DAC code is that byte >> 1.
- **Curve table** at ROM @1F80 for BD, SD, LT, MT, HT, RS, HC.
- **Linear table** at ROM @1FC0 for HH, CR, RD. In MIDI-in: `LTI C,$06` selects between them (L3665-3667 @1754); in the scanner: `MVI L,$C0` before the hat (L408 @026D).

```
121d: 74 c0 0a  ADDW VV:0A       ; v += Total Accent offset
1220: 48 21     SLR  A           ; index = v >> 1
1222: ac        LDAX (HL+A)      ; table byte
1223: 3c        STAX (DE+)       ; → DAC shadow
```

Sequencer v values:
- 2-bit voices, `CALT 1216` (L2837-2857): accent bit → **0x50 = 80**, normal bit → **0x32 = 50**.
- RS, HC: `CALT 122D` → **80**.
- Hi-hat (L413-427 @0275-028B): CH accent 80, CH normal 50, OH **0x40 = 64**.
- CR, RD: **64** (L430-438).

Total Accent (L1366-1376 @095F-096E):

```
0964: 47 01   ONI  A,$01         ; step's Total-Accent bit
0967: 4c e3   MOV  A,CR3         ; TOTAL ACCENT pot (AN3), read at step time
0969: 7d 96   CALF $0D96         ; >> 3  → 0..31
096e: 3c      STAX (DE+)         ; VV:0A (0 if the bit is clear)
```

The same code puts `0x40 + (pot>>3)` = 64…95 in VV:0B, but that is only the **MIDI velocity sent for the external-instrument accent** (@0B4D). This is what report 04's "0x40 base" hint actually saw.

The tables, as DAC codes by index 0…63 (ROM @1F80-1FFF, identical in v1):

```
curve : 2 2 2 2 3 3 3 3 4 4 4 4 5 5 5 5 6 6 7 7 8 8 9 9 10 10 11 11 12 12 13 13
        14 14 15 16 17 18 19 20 21 22 24 20 27 28 30 31 33 35 37 39 41 43 45 47 49 51 53 55 57 59 61 63
linear: 1 1 2 3 4 ... (code = index for index ≥ 1) ... 63
```

Note index 43 = 20, a dip in the curve. Its effect on Total Accent is shown in the table below.

Resulting DAC codes (0–63). The dB values are for the CV only, assuming a linear DAC: 🟢 for codes, 🟡 for dB.

| Voice / state | v | Code | + TA max (v+31) | Ratio |
|---|---|---|---|---|
| BD SD LT MT HT normal | 50 | **10** | 21 | – |
| BD SD LT MT HT accent | 80 | **21** | **47** | accent/normal = 2.1 (+6.4 dB); TA max on accent ×2.24 (+7.0 dB) |
| RS, HC | 80 | 21 | 47 | always at the "accent" level |
| CH normal | 50 | 25 | 40 | – |
| CH accent | 80 | 40 | 55 | 1.6 (+4.1 dB) |
| OH | 64 | 32 | 47 | – |
| CR, RD | 64 | 32 | 47 | – |

- Total Accent **stacks on top of voice accent; there is no clamp**. Normal + full TA = accent level (21 = 21), which agrees with Lemus. Accent + full TA = 47, far above.
- The pot → offset path has 32 values, but index = (v + t) >> 1 with even v, so the TA pot has **16 effective steps**.
- Because of the curve glitch at index 43, an accented BD..HT with the TA pot at about 19–25 % (ADC 48–63, t = 6–7) drops to code 20, *below* plain accent (21). 🟢 (bytes); whether Roland intended this: 🔴 (looks like a typo for ≈0x32).
- These are CPU-side CV codes only. How each analogue voice turns accent CV into loudness, decay or snap is **not in the firmware**. For reference, Lemus' trace readings (LT accent ≈5.8 dB, CH ≈4.7 dB) are of the same order as the CV ratios (6.4 and 4.1 dB). The DAC output voltage scale (the "0–8 V" in the Service Notes) is not in the firmware either.

### 4.3 Order within a step and per-voice offsets 🟢 / 🟡
The scanner alternates phases on every pass (toggle of VV:64 bit 7, L256-258 @013F, L286 @0176). Each phase writes only one group (L373-449 @0222-02B1):

```
0222: 5f 64   BIT 7,VV:64
0224: 4e 20   JRE $0246          ; phase A: B = VV:0D (+VV:0C when flam due) → E=0: BD SD LT MT
0226: ...                        ; phase B: B = VV:0F (+VV:0E when flam due) → E=4: HT RS HC HH CR RD
```

So every step fires as two bursts **one scanner pass (≈2 ms) apart**:
- group A: BD, SD, LT, MT;
- group B: HT, RS, HC, HH, CR, RD.

Which group goes first depends on the scan phase when the step routine finishes; it is effectively free-running against the tempo. Within a burst all voices share one latch write; latch 1 lands 3.25 µs before latch 2. There is no per-voice offset table in the firmware. MIDI-in notes skip the phase split (they write VV:08/09 directly, @1760-177D) and fire on the next pass of either phase.

### 4.4 Step advance relative to trigger output 🟢
1. The main loop calls the step routine on the tick where VV:60 underflows.
2. The step routine first advances the step counter: `DCRW VV:61`, then either wrap to step 0 (`ANIW VV:32,$F0`, reload last step) or `INRW VV:32` (L1292-1305 @08C9-08E5).
3. It then computes the GUIDE click, the step length, Total Accent, the four group bytes VV:0C..0F, the external-MIDI note-ons, and the flam countdown.
4. Triggers leave the CPU on the following scanner passes.
5. The GUIDE click is written straight into VV:05 / VV:09 bit 1, so it is not phase-split.

---

## 5. Incoming MIDI

### 5.1 Note → voice 🟢
Note-on handler L3636-3686 @1724-177E; table at ROM @173B, indexed by note−35. Each entry: low 3 bits = DAC index, high nibble = trigger bit.

| Notes | Entry | Voice |
|---|---|---|
| 35, 36 | 10 | BD |
| 37 | 15 | RS |
| 38, 40 | 21 | SD |
| 39 | 65 | HC |
| 41, 43 | 32 | LT |
| 42, 44 | 96 | CH (trigger bits 0x0C = trigger + CLOSED) |
| 45, 47 | 43 | MT |
| 46 | 86 | OH (clears bit 3, trigger 0x04) |
| 48, 50 | 54 | HT |
| 49 | 47 | CR |
| 51 | 57 | RD |

This is the same as report 04 §5.1.

### 5.2 Velocity 🟢

```
172f: 66 23   SUI A,$23          ; note − 35
1731: 27 10   GTI A,$10          ; > 16 → ignore
1733: 74 6c 00 NEI D,$00         ; velocity 0 → ignore
175d: 48 21   SLR A              ; velocity >> 1
175f: ac      LDAX (HL+A)        ; same curve/linear tables
```

- **No threshold, no Total Accent, no flam.** DAC code = curve[vel>>1] for BD..HC, or vel>>1 (min 1) for HH/CR/RD.
- Velocity 50 = sequencer normal, 80 = sequencer accent, 64 = OH/CR/RD level.
- 127 gives code 63, which is more than the sequencer ever produces: its maximum is 47 on curve voices and 55 for CH accent + TA.
- Below velocity 32 the curve voices only reach codes 2–5.
- Note-off (0x8n) is not handled. Note-on with velocity 0 is ignored.
- RS/HC and CR/RD share a DAC: two notes inside one pass (≈2 ms) leave both voices at the last-written level.

### 5.3 Channel / omni 🟢
Status dispatch L3558-3582 @16A6-16D0:
- Note-on is accepted if omni is on (VV:66 bit 2 clear, its power-up state; internal RAM is zeroed at reset, L484-487 @02ED). Otherwise it is accepted if (channel − basic) < VV:74.
- Basic channel VV:41 = 9 (channel 10) at reset (L496 @02FF). VV:74 = 1.
- Mode messages (L3691-3717 @1787) are only taken on the basic channel:
  - CC 124 → omni off;
  - CC 125 → omni on;
  - CC 126 (mono, M) → VV:74 = M, so the 909 then listens on M channels starting at the basic channel;
  - CC 127 → VV:74 = 1.
- Setting the channel from the panel (@0480) sets omni off and VV:74 = 1.
- All accepted bytes are echoed to MIDI out (CALT 19D2). Received F8 is re-sent only in MIDI-sync mode (L3499-3501 @1642).

---

## 6. Hi-hat 🟢
- **Data**: group-B bits 4 (key 13) and 5 (key 14) form one field: `10` = CH accent (v 80), `01` = CH normal (v 50), `11` = **OH** (v 64, no own accent, but takes Total Accent). This is decoded at L408-427 @026D-028B.
  - Open and closed **cannot both be on one step**: writing OH sets both bits, overwriting a CH. Instrument-select with keys 13+14 gives the 2-bit mask 0x30 (table at ROM @1284 → VV:6C/6D, L2910-2918 @127F).
  - This contradicts report 04 §1.4–1.5 ("separate step lanes").
- **Output**: one trigger bit (latch 2 bit 2) plus a latched CLOSED/OPEN line (bit 3: CH writes 1, OH clears it). The line is preserved across trigger clears (`ANIW VV:09,$08`).
- **Choke**: there is no CPU-side choke routine. Every hat trigger restarts the single PCM hat voice, and the select line holds the type of the last hat until the next one. "Closed after open cuts the open" is the restart of the shared voice. Within one pass, MIDI CH and OH resolve as last-written-wins.
- The sequencer can only produce one hat type per step, so it never hits that case.

---

## 7. Pattern data layout 🟢
Addresses are derived from the pointer VV:33:VV:32:
- VV:33 = bank (0x20 bank I / 0x30 bank II) | group·4 | bit 1 (ext-instrument edit) | 0x40 (cartridge).
- VV:32 = pattern·16 + step.
- Helpers: CALT 002B, L52-59 @002B; CALT 0068/006C, L95-107.

| Data | Address | Contents |
|---|---|---|
| Voice byte A | (VV:33 & 0xFC) : pattern·16+step | bits 0–7 = keys 1–8: BD acc, BD norm, SD acc, SD norm, LT acc, LT norm, MT acc, MT norm |
| Voice byte B | +0x100 | keys 9–16: HT acc, HT norm, RS, HC, CH acc, CH norm, CR, RD |
| Ext-MIDI bytes | +0x200 / +0x300 | notes 36–43 / 44–51 (one bit each), sent on channel 11 at velocity 64, or 64–95 with ext accent; gate = half a step (note-off at the VV:40 midpoint, @0B83) |
| Accent byte | bank\|0x0C\|group : same L | bit 0 = **Total Accent**, bit 1 = ext-instrument accent; bits 7–2 reused for track (song) measure data |
| Header (2 bytes) | bank\|0x0F : 0x80 + pattern·8 + group·2 | byte 0: bits 3–0 last step (length−1), bits 5–4 scale (00 16th, 01 32nd, 10 8th-trip, 11 16th-trip), bit 7 chain link; byte 1: bits 2–0 shuffle (key−1), bits 6–4 flam (key−9) |

- Each step therefore stores per voice: off / normal / accent / flam (both bits) for BD..HT; off / CH-normal / CH-accent / OH for the hat; on/off for RS, HC, CR, RD. On top of that: a Total Accent bit per step, and per pattern last step, scale, shuffle and flam.
- Pattern length is 1–16 steps (last step + 1).
- A scale change also sets last step to 16 (straight) or 12 (triplet), L1607-1611 @0AB8.
- Track entries packed into the spare accent-byte bits come from the store routine at @0DCF (L2181-2190). 🟡 for that interpretation; it does fit 768 + 128 = 896 measures per bank.

---

## 8. Other behaviour that affects what you hear 🟢
- **Start (internal clock)**, L3061-3074 @1397-13AF:
  - ETM1 = 0x1400 = **5120 µs**, then the MIDI Start (FA) is sent.
  - The first tick, the first F8 and **step 1** come 5.12 ms after the start is processed. Step 1 plays on the very first tick, because VV:60 = VV:61 = 0 after @0D9D.
- **Start (external)**: step 1 plays on the first incoming clock (VV:5B = 0xFF arms it, @0C7C).
  - V4 arms the clock receiver inside the serial interrupt when FA/FB arrives (L3723-3737 @17C5-17E2). V1 only sets a flag (V1 @1771), so an F8 0.3 ms after Start could be missed. This is the documented v4 fix.
- **Continue (FB)**: VV:60/61/32 are not reset, so playback resumes at the exact tick inside the step.
- **Stop**: ticks stop counting at once and the run flag clears at the next tick boundary that matches a MIDI clock (L2949-2960 @12BA-12D0). Internal voices simply ring out; external notes get note-offs (@1326-132A).
- **Next pattern / chain / track measure** is loaded when 2 ticks remain in the last step (main loop on return value 2, L3019-3023 @1344-134C). The new pattern's scale, shuffle and flam apply from its first step.
- **Editing while running**: SCALE (@0AAA, L1599-1616) and LAST STEP (@0810-0820) both call @0D9D, which zeroes VV:60/61, so the **pattern restarts at step 1 on the next tick**. That is not quantised to the bar. Shuffle and flam keys take effect from the next step without a restart.
- **GUIDE click** (tap write with GUIDE on), L1297-1337: rim shot on DAC 5 at byte **0x2D** (code 22) on the bar's first step and **0x0F** (code 7) on the other beats. Beats are every 4 steps (16th), 8 (32nd), 3 (8th triplet) or 6 (16th triplet). If RS or HC is also programmed on that step, the scanner overwrites the shared DAC with the RS/HC level.
- **Power-up**: 0x400A is written with 0x3C (L561-567 @036C) with the HH/CR DACs at 0, giving one silent trigger pulse to the PCM voices before the first scan clears it. 🟡 (purpose inferred: putting the PCM counters into their stopped state)
- **V1 vs V4**: the tempo constants (V1 @13F4-1405), scanner reload (@012F), step-length/shuffle (@0924/0939), flam (+5 @0991) and both DAC tables are byte-identical. Timing differences between versions are in MIDI start/continue handling.

---

## Contradictions with report 04
1. §1.4/1.5 "Open and closed are separate step lanes; OH its own lane": **wrong**. One 2-bit field per step; OH = both bits; CH and OH are mutually exclusive.
2. §1.5 "BD/SD/LT/MT/HT also have a per-step Flam flag": **there is no flag**. A flam is both bits of the voice's accent/normal pair set, so a flammed note is always normal-then-accent.
3. §2.2 "normal at full TA = accent, and the two do not stack beyond that": the first half is right; the **second half is wrong**. Accent + full TA gives code 47 vs 21 for accent, about +7 dB of CV.
4. §2.2 firmware hint "per-voice accent byte = 0x40 or 0x40 + ADC>>3": a **misread**. 0x40 + ADC>>3 is the external-MIDI accent velocity (64–95). Internal voices use virtual velocities 50/80/64 plus (ADC>>3) when the step's TA bit is set, mapped through the ROM tables.
5. §2.3 "TA knob reads 0–31": the offset is 0–31 but has **16 effective steps**, and there is a dip at about 19–25 % of the pot for accented curve voices.
6. §3.1 "internal PPQN not found; 24 PPQ expected": the clock is **48 ticks per quarter**. 32nd-scale shuffle ("not found") = ⌊(key−1)/2⌋/48 beat. Key 7 = 75 % is confirmed in firmware, not extrapolated. External sync uses interpolated midpoint ticks.
7. §3.2 / Replicant909 "flam = 1–8 sub-clock ticks, ~10–45 ms": **wrong unit**. Flam counts scanner passes: 2·(f+5) passes ≈ 20–48 ms. Report 04's 17 + 4.5·(key−9) ms suggestion is replaced by the table in §3.3.
8. §4.4 "CPU polls the tempo oscillator every ~2 ms": the tempo is a hardware timer. The ≈2 ms grid is the trigger-latching scanner.
9. §5.2 plugin suggestion "≤50 normal, 80 accent, 127 TA-max-like": the firmware is a continuous lookup, and 127 goes beyond anything the sequencer outputs (code 63 vs a maximum of 47/55). Hats and cymbals use a linear table, the drums a curve.
10. §5.3 "mono modes irrelevant": CC 126 with M > 1 makes the 909 listen on M channels. Minor.

Report 04's 37–290 range, 2 ms trigger pulse, odd-last-step rule, MIDI note map, omni at power-up and per-pattern scale/shuffle/flam are all confirmed.

## Still unknown
- The exact scanner period. Nominal is 1.92 ms; by my cycle estimate some passes stretch to 2.11 ms, averaging ≈2.0 ms. Settling it needs a cycle-accurate run or a scope on the trigger lines. It sets the trigger width, the flam milliseconds and the trigger jitter.
- Main-loop latency from tick to step routine. It is small in normal play but was not measured.
- What the voice circuits do with the accent CV (loudness, decay, snap per voice), and the DAC's output voltage scale. Not in the firmware.
- Tap-write quantisation and the full step-write toggle logic. Not traced.
- DIN Run/Continue pin handling (PC5/PC6 tests at @12E2, @135E). Not traced in detail.

## Suggested model for the plugin (🟡, follows directly from the above)

```
tick_us   = floor(1099138 / (32 + floor(225*v/256)))      ; v = displayTempo - 36, 1..254
48 ticks/quarter; step ticks 16th 12 | 32nd 6 | 8T 16 | 16T 8
16th: pair = (12+s, 12-s); 32nd: (6+s/2, 6-s/2) [integer]; unpaired last step = plain length
per step: v = 50 normal | 80 accent | 80 RS,HC | 64 OH,CR,RD ; + (TAbit ? pot>>3 : 0)
dac = curve[v>>1] for BD..HC, linear[v>>1] for HH,CR,RD   (tables ROM @1F80/@1FC0)
scanner: free-running, Ts ≈ 2.0 ms (or 1.92 nominal); alternating phases A/B
  group A (BD SD LT MT) fires on the first A-pass after the step, group B on the first B-pass
  trigger high for one pass; flam 2nd hit: HT +2(f+5) passes; A-group +2(f+5), or +2(f+4)
  if its first pass came after a B-pass
MIDI in: dac = table[vel>>1], fires on the next pass of either phase
```

Offer the scanner quantisation (latency, group offset, two-value flam) as a "hardware timing" switch. With it off, fire on the tick, use flam = 4·(f+5) ms, and keep the same levels.

## Sources
- Firmware analysis repo: https://github.com/Jacquot-SFE/tr-909-analysis (commit 7126e0b), files `disassembly/disassem-markedup.txt`, `disassembly/V1/disassembly-untouched.txt`, `rom-binaries/TR909-V4.EPR`, `rom-binaries/v1/TR909-V1.bin`, `datasheets/UPD7811_NEC.pdf` (p.4-82, fig. 3), `datasheets/uPD78C10_Details.pdf` (ch. 6 ETMM, ch. 8 A/D).
- MAME TR-909 skeleton driver (memory map, 12 MHz): https://github.com/mamedev/mame/blob/master/src/mame/roland/roland_tr909.cpp
- MAME µPD7810 core (opcode semantics, skip/overlay rules, cycle tables): https://github.com/mamedev/mame/tree/master/src/devices/cpu/upd7810
- Lemus ro-drums-909 (runs the v4 ROM on an emulated µPD7811; measured flam/shuffle): https://lemusdev.org/ro-drums-909 , https://lemusdev.org/ro-drums-909/guide
- Robin Whittle, TR-909 v4 firmware notes: https://www.firstpr.com.au/rwi/tr-909/
- Report 04 (`04-sequencer-midi-panel.md`) for the manual, Service Notes and forum figures cited for comparison.
