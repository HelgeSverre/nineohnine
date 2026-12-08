# 08. TR-909 pattern feature and factory pattern library

Research report for the nineohnine project. Date: 2026-12-08.

Scope: (A) how D16 Drumazon 1 and 2 handle patterns, and a recommended pattern feature with data model; (B) a library of 116 TR-909 patterns across the requested genres; (C) how to organise the factory bank, the default first-load pattern, and what a pattern should and should not carry of the kit settings.

Confidence legend, used on every section and every pattern:

- 🟢 primary: read directly from the manufacturer or a printed pattern book (Owner's Manual p.9, Bardet's 260 Drum Machine Patterns).
- 🟡 secondary: the same grid or the same conventions appear in at least two independent secondary sources (tutorials, pattern sites), or one detailed tutorial that names the drum voices.
- 🔴 constructed: our own construction from documented genre conventions, or a variation or fill whose exact steps are our choice, or a grid known only from a search-result summary. Nothing marked red is claimed as a transcription of a record.

Hard facts used throughout come from `04-sequencer-midi-panel.md` (original sequencer model) and `05-existing-emulations.md` (emulation feature matrix). Where this report adds to them it says so.

The section mark on a genre heading is the grade of that genre's basic pattern. Each pattern has its own mark.


# Part A. Drumazon pattern feature

## A1. What the manuals say

Sources: D16 Drumazon 1 manual and Drumazon 2 manual (both read in full for the pattern chapters), `05-existing-emulations.md`, Synth Anatomy and MusicRadar reviews for context. Items marked "not documented" were searched for in the manual text and not found.

| Topic | Drumazon 1 (VST, 2000s design) | Drumazon 2 (2023) |
|---|---|---|
| Pattern storage | 96 patterns in memory. Native mode selects with the 12 Step buttons plus an octave range; MIDI selects patterns across 8 octaves x 12 = 96. | 48 patterns: banks A-D x 12. Default pattern on load is A-1. Same storage shared by Live and Host Note modes. |
| Steps | 16 steps; last step settable | Up to 64 steps (Length) |
| Scale (step duration) | 4 tempo scales, as the hardware: 8, 4 (default), 6 or 3 steps per quarter note, shown on the Active scale bar | Note value 1/64 to 1/4 x modifier Full / Dotted / Triplet |
| Shuffle | Hardware-style shuffle, per pattern | Shuffle amount per pattern; numeric range not documented |
| Flam | Hardware-style flam, per pattern | Flam per step as an articulation; per pattern Delay (100 % = half a step) and Volume of the grace note |
| Per-step data | Instrument on/off, per-voice accent, Total Accent row | Normal or Accented step per voice (velocities set per pattern), Global Accent row with a boost value that adds to the step velocity, articulation per step: none, Flam, Sub Step x2, x3, x4 (start and end volume per pattern) |
| Tempo | Each pattern has its own tempo when Int. Sync is on (Tempo dial in Pattern Write mode); host tempo otherwise | Host tempo only; scale changes the grid, not the tempo |
| Chain / song | Pattern range cycling in Native mode: click the first and last Step button (or press two keys) and Drumazon cycles through the range. Hardware chain concept otherwise. | None. A waiting pattern is queued and starts when the current pattern finishes its last step (blue LED). No song mode. |
| MIDI trigger | Native mode: Step buttons or MIDI notes; held key plays the pattern, release stops it. | Live mode: select by GUI. Host Note mode: 48 notes from the C of the second-lowest octave over 4 octaves; Note On starts, Note Off stops; DAW transport has no effect. MIDI-CC pattern select appears on the product page but not in the manual (not documented). |
| Internal versus external | Internal sequencer or external MIDI (sound-module use) | Int Seq or External; External makes it a sound module and the drum map (General MIDI by default, restorable) applies. Randomizer works only in Internal mode. |
| Input | Step Write and Tap mode (Step buttons; left button of a pair enters a normal hit, right button an accented hit) | Mouse draw (CTRL held draws the alternative step type), right-click cycles articulation, Tap tab records live from the pads or MIDI keyboard |
| Editing tools | Pattern write mode | Per-track Copy / Paste / Clear, Shift left / right (per track and whole pattern), pattern Copy / Paste / Clear, Randomizer (per-track density, step-type modifiers, Next / Prev seeds) |
| Follow | not documented | Follow: the playing pattern is also the edited one; otherwise blue LED = edited, red LED = playing |
| Host sync | Int. Sync on or off | Host Link Active: continuously re-aligns the cursor with the host position |
| File format | `.drptr` (single pattern) and `.drptrb` (bank of 96), both standard XML | Pattern Browser with Save and Export. Export panel offers Drag MIDI file (velocities derived from the pattern's Normal / Accent / Global values) and Drag pattern (native format, also works between instances). Native extension not documented. MIDI import not documented. |
| Factory content | Preset bank of 128 kit presets in groups; factory pattern list not itemised in the manual | Patterns and presets share a Group and Tag filter (Factory read-only, User editable); the pattern list is not itemised in the manual |

Observations that matter for nineohnine:

1. Drumazon 2 stores accent as a per-pattern pair of velocities (Normal and Accent) plus a Global Accent boost. That is a deliberate move away from the hardware's fixed two levels, and it is the same idea as the Authentic / Extended switch recommended in report 05.
2. Only Drumazon 1 has per-pattern tempo, and only with internal sync. For a Web Audio or plug-in product this is best kept as a hint (`bpm`) that the host may adopt.
3. Neither product has a song mode. The hardware's chain is the only arrangement tool both inherit, so a modest chain is enough.
4. The MIDI drag-out of a pattern is the cheapest and most useful interchange feature. Import is not documented in either manual, so it is a place to be better than the incumbent.

## A2. Recommended pattern feature

Principle: the default is the original 909 model (report 04), and the Extended features are opt-in per pattern, so every Authentic pattern is also a valid Extended pattern.

### A2.1 Bank structure

- 96 pattern slots, addressed as 8 banks (A-H) x 12 slots. This keeps the hardware count and the Drumazon 1 layout (12 buttons x 8). A pattern id is `bank` + `slot`, for example `A1`, `H12`.
- Selection while playing is queued: a newly selected pattern starts when the current pattern ends (Drumazon 2 behaviour; blue pending indicator). A second control, "switch now", cuts immediately for live use.
- Factory slots are read-only; user edits are written to a separate user bank and survive updates. A "Reset slot to factory" action restores a factory slot.
- The library (Part B, 116 patterns) is larger than the 96 slots, so the full library is a browsable collection with tags; a curated 96 are laid out in the slots (Part C).

### A2.2 Length, scale, tempo

| Field | Authentic | Extended |
|---|---|---|
| `length` | 1 to 16 (last-step key) | 1 to 64 |
| `scale` | `16`, `32`, `8t`, `16t` | adds dotted values and 1/64 to 1/4 note values, as Drumazon 2 |
| `chain` | derived: `ceil(length / 16)` hardware patterns chained | not needed beyond 64 |
| `bpm` | hint only, host may adopt | same |

Steps per bar on each scale (4/4): `16` = 16, `32` = 32, `8t` = 12, `16t` = 24. In Authentic mode a pattern longer than 16 steps is stored as chained 16-step groups, which is how the hardware does it.

### A2.3 Per-step data

| Layer | Values | Rule |
|---|---|---|
| Voice hit | off, normal, accent | Per-voice accent exists only on BD, SD, LT, MT, HT, CH (report 04). On RS, CP, OH, CR, RD the only accent route is the Total Accent row. |
| Flam | off, normal flam, accent flam | BD, SD, LT, MT, HT only. Pattern-level `flam` = 0 (off) or 1 to 8 (hardware flam keys 9-16). |
| Total Accent row | off, on per step | Boost set by one pattern-level value. |
| Sub-step (Extended) | none, x2, x3, x4 | After Drumazon 2. |
| Per-step velocity (Extended) | 1-127 | Replaces the two fixed levels; Authentic mode quantises back to two levels. |
| Hat voice rule | CH and OH are one generator | A CH on a step after an OH cuts the OH. A CH and OH on the same step resolve to the OH. The editor must show the conflict instead of allowing it silently. |

### A2.4 Shuffle and flam

Shuffle is stored as 0 to 6 and delays only the even-numbered steps (2, 4, ... ) of the 16th and 32nd scales. Hardware key n+1 maps to value n (key 1 = off).

| Stored value | Hardware key | Swing |
|---|---|---|
| 0 | 1 | 50.0 % |
| 1 | 2 | 54.2 % |
| 2 | 3 | 58.3 % |
| 3 | 4 | 62.5 % |
| 4 | 5 | 66.7 % |
| 5 | 6 | 70.8 % |
| 6 | 7 | 75.0 % |

Consequences used in the library: shuffle is 0 on the triplet scales (8t, 16t); a shuffle value on a pattern with no hit on an even-numbered step has no audible effect and the editor should warn about it. In Extended mode the shuffle field may be a free percentage (50-75 %). Flam is `0..8`: 0 off, 1 to 8 are hardware keys 9 to 16, which set the delay between grace note and main note (report 04 for the timing values).

### A2.5 Chain and song

Chain: patterns stored as chained groups of 16 steps (above). Song/arrangement: not in either Drumazon. Recommended minimum, in this order of priority: (1) queued pattern switching, (2) a 16-slot "pattern queue" (play A3 x2, then A4) as a light chain, (3) optional full song mode as the original 909 had it (report 04) later. Do not make (3) a blocker.

### A2.6 MIDI pattern trigger notes

- Host Note mode: 96 consecutive notes map to slots A1 to H12. Drumazon 2 documents only "C of the second-lowest octave" for its 48 notes and Drumazon 1 "8 octaves = 96", with no note numbers. A 96-note range cannot avoid the drum notes (35-51, report 04 section 5.1) on one channel, so pattern trigger listens on its own MIDI channel (default: a different channel from the drum channel) with a configurable base note; the default base C0 (MIDI 12) is our choice, not a documented value.
- Note On starts the pattern, Note Off stops it, DAW transport is ignored in this mode (Drumazon 2). Offer an option "Note On queues, transport starts" for users who prefer the DAW to run.
- Drum-voice notes use the hardware map (35-51), unaffected by pattern trigger. Roland's own 2018 software puts variation select A-H on notes 24-31 and start/stop on 32/33 (report 04), a precedent for control notes outside the drum range; offer it as a second, Roland-compatible trigger scheme for the first 8 slots. Do not rely on MIDI CC for pattern select; the Drumazon 2 manual does not document it.

### A2.7 Internal versus external mode

Internal: pattern sequencer plays the kit. External: the app is a sound module driven by incoming notes and the pattern UI is hidden. Both share one kit and one sound preset. Randomizer and Tap are available in Internal only. A "Follow" toggle ties the edited slot to the playing slot.

### A2.8 Input and editing tools

- Step write and tap: step-by-step entry from the grid or 16 step keys (left and right key variants for normal and accent as in Drumazon 1 Tap mode), and live tap recording from pads or MIDI.
- Per-track copy, paste, clear; shift left and right (per track and whole pattern); pattern copy, paste, clear (all in Drumazon 2).
- Randomize with per-track density and step-type modifiers, reversible with Prev / Next seeds (Drumazon 2). The randomizer must respect the hat rule and the accent-voice rule above.
- Undo for every edit (Drumazon 1 has an Undo after randomisation; neither manual documents a general undo and redo).

### A2.9 File format and exchange

Recommended native format: JSON, one file per pattern and one for a bank, with a schema version; plus Standard MIDI File export and import. Drumazon 1 shows that an XML text format is acceptable to users; JSON is the web equivalent. MIDI drag-and-drop out of the pattern editor (Drumazon 2) is a must-have; MIDI import (undocumented in Drumazon) is the improvement.

MIDI export mapping: the 909 note map from report 04 section 5.1, using the primary note of each pair (BD 36, RS 37, SD 38, CP 39, LT 41, CH 42, MT 45, OH 46, HT 48, CR 49, RD 51), velocities from the pattern's Normal, Accent and Total Accent values, shuffle rendered as note timing. State the map in the UI; Drumazon likewise defaults to a General MIDI based layout.

### A2.10 Data model

```json
{
  "schema": 1,
  "pattern": {
    "id": "DET-1",
    "name": "Detroit Techno 1 (909-native, Aulart)",
    "genre": "detroit-techno",
    "tags": ["techno", "detroit", "basic"],
    "bpm": 125,
    "scale": "16",
    "length": 16,
    "shuffle": 3,
    "flam": 0,
    "levels": { "normal": 80, "accent": 120, "totalAccent": 30 },
    "rows": {
      "BD": "X...X...X...X...",
      "CP": "....x.......x...",
      "OH": "..x...x...x...x.",
      "CH": ".x.X.x.X.x.X.x.X"
    },
    "ac": "A...A...A...A...",
    "ext": { "subStep": null, "velocity": null },
    "ref": "constructed",
    "src": ["AUL", "MR4", "BKS"],
    "conf": "Y",
    "kitHint": { "BD.decay": "long", "OH.decay": "medium" },
    "note": "one line"
  }
}
```

Row alphabet: `.` rest, `x` normal, `X` accent (BD, SD, LT, MT, HT, CH only), `f` flam, `F` accented flam (BD, SD, LT, MT, HT only). The `ac` row uses `A` for Total Accent. A pattern longer than 16 steps is written as 16-character groups separated by a space in the text form (the JSON form may store plain strings). `kitHint` is advisory (see C3). The `ext` object is empty in Authentic mode.

Bank model:

```json
{
  "schema": 1,
  "bank": {
    "name": "Factory Starter 96",
    "slots": [ { "slot": "A1", "pattern": "DET-1" }, { "slot": "A2", "pattern": "DET-2" } ],
    "hostNoteBase": 12, "hostChannel": 2,
    "queue": "pattern-end"
  }
}
```

Validation (the library lint): scale in {16, 32, 8t, 16t}; shuffle 0..6 and 0 on 8t/16t; flam 0..8 and `f` only if flam > 0; X only on the six accent voices; CH and OH never on the same step; shuffle with no even-step hit is a warning.


# Part B. Pattern library

## B-notation. Reading a pattern block

Every pattern is a text block with these fields: `name`, `id`, `genre`, `bpm` (a range, a hint), `scale`, `length`, `chain` (only when length is above 16), `shuffle` (0-6), `flam` (0-8), `ref`, `basis` (what the grid follows), `src` (IDs from the source table), `conf`, `knobs`, `note`, then the voice rows, then the Total Accent row `AC`.

- Rows are BD, SD, LT, MT, HT, RS, CP, CH, OH, CR, RD. A row is shown only if the voice is used. The AC row is always shown.
- Symbols: `.` rest, `x` normal, `X` accent, `f` flam (normal), `F` flam (accented). `A` in the AC row is a Total Accent step.
- `X` appears only on BD, SD, LT, MT, HT and CH, because those are the only voices with a per-voice accent on the hardware. For RS, CP, OH, CR and RD, emphasis is written through the AC row.
- A step is one position on the `scale`: 16 = sixteenth notes, 32 = thirty-second notes, 8t = eighth-note triplets (12 per bar), 16t = sixteenth-note triplets (24 per bar). `length` counts steps; groups of 16 are separated by a space.
- `shuffle` 0-6 means 50 % to 75 % swing in equal steps (table in A2.4). It moves even-numbered steps only. Nothing here uses it on the triplet scales.
- `flam` is the flam interval 1-8 (hardware keys 9-16); 0 means no flam.
- Hat rule: CH and OH are one voice. No block puts both on one step. Where a source writes both on one step (for example Step Atlas psytrance at 145 BPM, step 3/7/11/15) the block keeps the OH and says so in `basis`.
- `ref: constructed` always means "built by us from the conventions named in `basis`". Grids named after a record (Energy Flash, The Bells, Captain Hollywood) are in the style of the published description, not transcriptions. Only MAN-1, ITA-1, ITA-4 and ITA-5 are read from a printed page.
- `bpm` is the range the source gives for the genre, not a property of the grid.

## B-counts. How many patterns per genre

Total: **116 patterns**, in 32 groups (101 genre patterns, 14 dedicated fills/rolls, 1 manual example). Confidence overall: 4 🟢, 63 🟡, 49 🔴.

In the genre groups, the first pattern is the basic, the second a busier variation, and the last a fill, roll or break; groups with extra patterns (UK garage, hardgroove, electro, Italo, EBM / new beat, drum and bass, hip-hop) carry additional variations.

| Genre | Patterns | IDs | 🟢 / 🟡 / 🔴 |
|---|---|---|---|
| Owner's Manual example | 1 | MAN-1 | 1 / 0 / 0 |
| Chicago house | 3 | CHI-1, CHI-2, CHI-3 | 0 / 2 / 1 |
| Deep house | 3 | DEP-1, DEP-2, DEP-3 | 0 / 2 / 1 |
| Acid house | 3 | ACH-1, ACH-2, ACH-3 | 0 / 1 / 2 |
| US garage | 3 | USG-1, USG-2, USG-3 | 0 / 2 / 1 |
| UK garage / 2-step | 4 | UKG-1, UKG-2, UKG-3, UKG-4 | 0 / 4 / 0 |
| French house / filter | 3 | FRH-1, FRH-2, FRH-3 | 0 / 0 / 3 |
| Tech house | 3 | TEC-1, TEC-2, TEC-3 | 0 / 2 / 1 |
| Progressive house | 3 | PRG-1, PRG-2, PRG-3 | 0 / 2 / 1 |
| Detroit techno | 3 | DET-1, DET-2, DET-3 | 0 / 3 / 0 |
| Minimal techno | 3 | MIN-1, MIN-2, MIN-3 | 0 / 2 / 1 |
| Hard / industrial techno | 3 | HRD-1, HRD-2, HRD-3 | 0 / 2 / 1 |
| Berlin techno | 3 | BER-1, BER-2, BER-3 | 0 / 2 / 1 |
| Dub techno | 3 | DUB-1, DUB-2, DUB-3 | 0 / 2 / 1 |
| Acid techno | 3 | ACT-1, ACT-2, ACT-3 | 0 / 1 / 2 |
| Hardgroove | 4 | HGV-1, HGV-2, HGV-3, HGV-4 | 0 / 2 / 2 |
| Classic trance | 3 | TRN-1, TRN-2, TRN-3 | 0 / 3 / 0 |
| Progressive trance | 3 | PRT-1, PRT-2, PRT-3 | 0 / 2 / 1 |
| Psytrance | 3 | PSY-1, PSY-2, PSY-3 | 0 / 1 / 2 |
| Hard trance | 3 | HDT-1, HDT-2, HDT-3 | 0 / 1 / 2 |
| Gabber | 3 | GAB-1, GAB-2, GAB-3 | 0 / 2 / 1 |
| Hardstyle | 3 | HST-1, HST-2, HST-3 | 0 / 1 / 2 |
| Rave / breakbeat hardcore | 3 | RAV-1, RAV-2, RAV-3 | 0 / 1 / 2 |
| Electro | 5 | ELC-1, ELC-2, ELC-3, ELC-4, ELC-5 | 0 / 4 / 1 |
| Italo / Hi-NRG / disco | 5 | ITA-1, ITA-2, ITA-3, ITA-4, ITA-5 | 3 / 1 / 1 |
| EBM / new beat | 5 | EBM-1, EBM-2, NBT-1, NBT-2, EBM-3 | 0 / 1 / 4 |
| Synth-pop | 3 | SYP-1, SYP-2, SYP-3 | 0 / 2 / 1 |
| Breakbeat | 3 | BRK-1, BRK-2, BRK-3 | 0 / 2 / 1 |
| Jungle | 3 | JNG-1, JNG-2, JNG-3 | 0 / 3 / 0 |
| Drum and bass | 5 | DNB-1, DNB-2, DNB-3, DNB-4, DNB-5 | 0 / 5 / 0 |
| Hip-hop / new jack swing | 4 | HIP-1, HIP-2, HIP-3, HIP-4 | 0 / 2 / 2 |
| Fills, rolls, build-ups | 14 | FIL-1, FIL-2, FIL-3, FIL-4, FIL-5, FIL-6, FIL-7, FIL-8, FIL-9, FIL-10, FIL-11, FIL-12, FIL-13, FIL-14 | 0 / 3 / 11 |

Each genre rests on at least two distinct sources (listed under each genre heading). Gabber is the thinnest: Step Atlas plus a search summary of Beatkey/soundwitches.


# Pattern blocks

## B0. Reference grid from the Owner's Manual

### 🟢 Owner's Manual example (1)

Sources: OM909.

#### 🟢 MAN-1  Owner's Manual Step-Write Example

```pattern
name: Owner's Manual Step-Write Example
id: MAN-1
genre: manual-example
bpm: 120
scale: 16
length: 16
shuffle: 0
flam: 0
ref: TR-909 Owner's Manual p.9 (Pattern Write and Play, Step Write example)
src: OM909
conf: 🟢
knobs: none specified by the manual
note: The only complete pattern printed in the manual: CH on all 16, SD on 2 and 4, BD 1/8/9/12, Total Accent on the four beats. Tempo, shuffle and per-voice accents are not given (chart shows hits only); 120 and shuffle 0 are our defaults.
BD: x......xx..x....
SD: ....x.......x...
CH: xxxxxxxxxxxxxxxx
AC: A...A...A...A...
```

## B1. House

### 🟡 Chicago house (3)

Sources: SA-CHICAGO, MR4, LUM-HOUSE, NNAUD, ATK-JACKIN, LUM-DISCO, ATK-ROLLS.

#### 🟡 CHI-1  Chicago House 1

```pattern
name: Chicago House 1
id: CHI-1
genre: chicago-house
bpm: 118-125
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: four on the floor + clap on 2 and 4 + off-beat open hat (Step Atlas Chicago 124 BPM / 58 %, Lumbeat, MusicRadar, nnaud agree). Written straight: add even-step hats and shuffle 1-2 for the swung version (CHI-2)
src: SA-CHICAGO, MR4, LUM-HOUSE, NNAUD
conf: 🟡
knobs: BD DECAY medium, TUNE low-mid; OH DECAY medium-short so it closes before the next kick
note: The skeleton every source gives for 909 house; the groove lives in the 1/16 shuffle and in how long the open hat rings.
BD: X...X...X...X...
CP: ....x.......x...
OH: ..x...x...x...x.
AC: ................
```

#### 🟡 CHI-2  Chicago House 2 (Jackin' 16ths)

```pattern
name: Chicago House 2 (Jackin' 16ths)
id: CHI-2
genre: chicago-house
bpm: 120-126
scale: 16
length: 16
shuffle: 3
flam: 0
ref: constructed
basis: off-beat accented closed hats with ghost 16ths and 60-65 % swing (Attack Simple Jackin' House); kick+clap as CHI-1
src: ATK-JACKIN, LUM-DISCO, SA-CHICAGO
conf: 🟡
knobs: CH DECAY short; TOTAL ACCENT low (only the CH accent should speak)
note: 16th closed hats with the 'and' of every beat accented; shuffle 3 (62.5 %) sits inside Attack's 60-65 %.
BD: X...X...X...X...
CP: ....x.......x...
CH: xxXxxxXxxxXxxxXx
AC: ................
```

#### 🔴 CHI-3  Chicago House Fill (Clap/Snare Pickup)

```pattern
name: Chicago House Fill (Clap/Snare Pickup)
id: CHI-3
genre: chicago-house
bpm: 118-126
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: kick drops out for the last beat, snare/clap roll on beat 4 (SA fill description, Attack 10 Snare Rolls)
src: SA-CHICAGO, ATK-ROLLS
conf: 🔴
knobs: SD SNAPPY up for the roll
note: One-bar fill: normal hits on beats 1-3, then a short snare roll with the last two hits accented.
BD: X...X...X.......
SD: ............xxXX
CP: ....x.......x...
OH: ..x...x...x.....
AC: ................
```

### 🟡 Deep house (3)

Sources: LUM-DISCO, SA-DEEP, MYLOOPS-DEEP, ATK-ROLLING.

#### 🟡 DEP-1  Deep House 1

```pattern
name: Deep House 1
id: DEP-1
genre: deep-house
bpm: 118-124
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: soft kick/clap, off-beat rim and light closed-hat 16ths, 54 % swing (Lumbeat deep house); sparse so the bass can talk
src: LUM-DISCO, SA-DEEP, MYLOOPS-DEEP
conf: 🟡
knobs: BD TUNE low, DECAY medium-long; CH DECAY short; keep RS and CP LEVEL low
note: Rim on 4, 11 and 15 and soft even-step hats give the loose deep-house shuffle (hat rows move with shuffle).
BD: x...x...x...x...
RS: ...x......x...x.
CP: ....x.......x...
CH: .x.x.x.x.x.x.x.x
AC: ................
```

#### 🟡 DEP-2  Deep House 2 (Tom Shuffle)

```pattern
name: Deep House 2 (Tom Shuffle)
id: DEP-2
genre: deep-house
bpm: 120-124
scale: 16
length: 16
shuffle: 2
flam: 0
ref: constructed
basis: 909-style tom on steps 3, 9 and 11 reinforces the shuffle (Attack Rolling Deep House, search-summary only); DEP-1 as base
src: ATK-ROLLING, MYLOOPS-DEEP
conf: 🟡
knobs: MT TUNE low-mid, DECAY short; CH DECAY short
note: The mid tom on the odd 'e/a' steps pulls the groove along; one open hat on 15 turns the bar.
BD: x...x...x...x...
MT: ..x.....x.x.....
CP: ....x.......x...
CH: .x.x.x.x.x.x.x.x
OH: ..............x.
AC: ................
```

#### 🔴 DEP-3  Deep House Fill (Rim/Tom Turn)

```pattern
name: Deep House Fill (Rim/Tom Turn)
id: DEP-3
genre: deep-house
bpm: 118-124
scale: 16
length: 16
shuffle: 2
flam: 0
ref: constructed
basis: soft fills on rim and toms rather than a snare roll
src: MYLOOPS-DEEP
conf: 🔴
knobs: TOM DECAY short; LEVEL low
note: Rim 16ths into a mid-low tom answer on the last beat.
BD: x...x...x...x...
LT: ...............x
MT: ............x...
RS: ...........x.xxx
CP: ....x...........
AC: ................
```

### 🟡 Acid house (3)

Sources: NI-ACID, LUM-HOUSE, MR4, ATK-ROLLS, MRROLL.

#### 🟡 ACH-1  Acid House 1

```pattern
name: Acid House 1
id: ACH-1
genre: acid-house
bpm: 120-128
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: 909 + 303 era: kicks on every beat, claps on 2 and 4, closed hats on the first two 16ths of each beat (Native Instruments acid-house tutorial, search-summary only); OH on the off-beats is our addition
src: NI-ACID, LUM-HOUSE, MR4
conf: 🟡
knobs: BD DECAY medium; OH DECAY short (CH on the next beat chokes it)
note: Drums stay out of the way of the 303: tick-tick-open on every beat.
BD: X...X...X...X...
CP: ....x.......x...
CH: xx..xx..xx..xx..
OH: ..x...x...x...x.
AC: ................
```

#### 🔴 ACH-2  Acid House 2 (Rim + Toms)

```pattern
name: Acid House 2 (Rim + Toms)
id: ACH-2
genre: acid-house
bpm: 122-128
scale: 16
length: 16
shuffle: 2
flam: 0
ref: constructed
basis: ACH-1 plus off-beat rim and a short tom answer; accented 16th hats
src: NI-ACID, LUM-HOUSE
conf: 🔴
knobs: HT/LT TUNE high/low spread; TOM DECAY short
note: Busier variation: accented hat on the 2nd 16th of each beat, rim syncopation, tom answer at the end of the bar.
BD: X...X...X...X...
LT: ...............x
HT: ...........x....
RS: ...x.....x.....x
CP: ....x.......x...
CH: xX..xX..xX..xX..
OH: ..x...x...x...x.
AC: ................
```

#### 🔴 ACH-3  Acid House Fill (16th Snare Ramp)

```pattern
name: Acid House Fill (16th Snare Ramp)
id: ACH-3
genre: acid-house
bpm: 120-128
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: last half-bar snare roll with accent step-up (Attack 10 Snare Rolls roll 3), kick keeps going
src: ATK-ROLLS, MRROLL
conf: 🔴
knobs: SD SNAPPY up, TONE up
note: Snare 16ths from step 9: normal then accented; kick keeps the pulse.
BD: X...X...X...X...
SD: ........xxxxXXXX
CP: ....x...........
AC: ................
```

### 🟡 US garage (3)

Sources: ATK-GSHUF, LUM-HOUSE, MR4, ATK-JACKIN, ATK-ROLLS.

#### 🟡 USG-1  Garage Shuffle (Off-beat Kick)

```pattern
name: Garage Shuffle (Off-beat Kick)
id: USG-1
genre: us-garage
bpm: 120-125
scale: 16
length: 16
shuffle: 3
flam: 0
ref: constructed
basis: Attack Garage Shuffle: kick on beat 1 with the other three hits off the beat, snare on 2 and 4 with a ghost at the end of the bar, many ghost hats, 60-65 % swing. Exact kick steps 7/10/15 are ours
src: ATK-GSHUF
conf: 🟡
knobs: SD SNAPPY medium; CP layered low under SD; CH DECAY short
note: Syncopated kick and gap-filling ghost hats; the step-16 snare ghost is the turnaround Attack describes.
BD: X.....x..x....x.
SD: ....X.......X..x
CP: ....x.......x...
CH: .xxx.x.xx.xx.x..
AC: ................
```

#### 🟡 USG-2  NY Garage 4x4

```pattern
name: NY Garage 4x4
id: USG-2
genre: us-garage
bpm: 122-126
scale: 16
length: 16
shuffle: 3
flam: 0
ref: constructed
basis: house skeleton (four on the floor, snare+clap on 2 and 4, off-beat open hat) pushed to 62.5 % swing with even-step hats
src: LUM-HOUSE, MR4, ATK-JACKIN
conf: 🟡
knobs: OH DECAY medium; CH DECAY short; SD TONE low
note: More lilt than Chicago house: hats on the even 16ths carry the swing, one rim on 16 answers the snare.
BD: X...X...X...X...
SD: ....x.......x...
RS: ...............x
CP: ....x.......x...
CH: .x.x.x.x.x.x.x.x
OH: ..x...x...x...x.
AC: ................
```

#### 🔴 USG-3  Garage Shuffle Fill

```pattern
name: Garage Shuffle Fill
id: USG-3
genre: us-garage
bpm: 120-125
scale: 16
length: 16
shuffle: 3
flam: 0
ref: constructed
basis: end-of-bar snare turnaround (Attack Garage Shuffle ghost at the end of the bar) extended to a 4-hit pickup
src: ATK-GSHUF, ATK-ROLLS
conf: 🔴
knobs: SD SNAPPY up
note: Off-beat kick stops at 10; snares 13-16 with the last accented.
BD: X.....x..x......
SD: ....X.......xxxX
CP: ....x.......x...
CH: .xxx.x.xx.xx....
AC: ................
```

### 🟡 UK garage / 2-step (4)

Sources: VEENA-UKG, NNAUD, SA-UKG, ATK-UKG, ATK-PIRATE.

#### 🟡 UKG-1  UK Garage 2-Step 1

```pattern
name: UK Garage 2-Step 1
id: UKG-1
genre: uk-garage
bpm: 130-134
scale: 16
length: 16
shuffle: 4
flam: 0
ref: constructed
basis: kick on 1 and the 'and' of 3 (no kick on beat 3), clap on 2 and 4, rim on the 'a' of 2 and 4, 16th hats loud on the off-beats, ~64-68 % swing (Veena, nnaud, Step Atlas, Attack UK Garage agree on the kick/hat skeleton; Attack uses rim shots in place of the snare/clap)
src: VEENA-UKG, NNAUD, SA-UKG, ATK-UKG
conf: 🟡
knobs: BD DECAY short and tight; CH DECAY short; RS LEVEL moderate
note: The missing beat-3 kick is what separates 2-step from house. Shuffle 4 = 66.7 %; sources range 64-69 % (3-5).
BD: X.........X.....
RS: .......x.......x
CP: ....x.......x...
CH: xxXxxxXxxxXxxxXx
AC: ................
```

#### 🟡 UKG-2  UK Garage 2-Step 2 (Skippy Kick)

```pattern
name: UK Garage 2-Step 2 (Skippy Kick)
id: UKG-2
genre: uk-garage
bpm: 130-134
scale: 16
length: 16
shuffle: 4
flam: 0
ref: constructed
basis: Veena 'skippy kick' variation (kick on 1, 7, 10) with the UKG-1 backbone; open hat on 15 as the 'turn'; Attack 2-step (93 BPM) also uses off-grid kick skips
src: VEENA-UKG, ATK-PIRATE
conf: 🟡
knobs: as UKG-1; OH DECAY short
note: Kick skips around the grid, the step-16 rim answers the step-15 open hat.
BD: X.....x..x......
RS: .......x.......x
CP: ....x.......x...
CH: xxXxxxXxxxXxxx.x
OH: ..............x.
AC: ................
```

#### 🟡 UKG-3  Speed Garage / 4x4 Garage

```pattern
name: Speed Garage / 4x4 Garage
id: UKG-3
genre: uk-garage
bpm: 130-136
scale: 16
length: 16
shuffle: 4
flam: 0
ref: constructed
basis: Veena 'four-to-the-floor lift': kicks on all beats, claps and rims unchanged, off-beat hat opened
src: VEENA-UKG, SA-UKG
conf: 🟡
knobs: BD DECAY medium (4x4 kick needs more body); OH DECAY medium
note: UKG-1 with the full four-to-the-floor kick; OH replaces the loud off-beat hat (open hat wins the step).
BD: X...X...X...X...
RS: .......x.......x
CP: ....x.......x...
CH: xx.xxx.xxx.xxx.x
OH: ..x...x...x...x.
AC: ................
```

#### 🟡 UKG-4  UK Garage Fill (Kick Drop-out + Rim Turn)

```pattern
name: UK Garage Fill (Kick Drop-out + Rim Turn)
id: UKG-4
genre: uk-garage
bpm: 130-134
scale: 16
length: 16
shuffle: 4
flam: 0
ref: constructed
basis: Veena 'dropout' bar (kick removed, claps/rims/hats continue) plus the open-hat turn on 15 and the step-16 rim answer
src: VEENA-UKG
conf: 🟡
knobs: RS LEVEL up; SD SNAPPY medium
note: Pre-drop bar: no kick, rims on 14-16, snare ghosts into step 16.
SD: ..............xx
RS: .......x.....x.x
CP: ....x.......x...
CH: xxxxxxxxxxxxxx.x
OH: ..............x.
AC: ................
```

### 🔴 French house / filter (3)

Sources: ATK-DAFUNK, LUM-HOUSE, LUM-DISCO, ATK-ROLLS.

#### 🔴 FRH-1  French House 1

```pattern
name: French House 1
id: FRH-1
genre: french-house
bpm: 118-126
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Attack Da Funk dissection: deep club kick, layered 909 + noise clap on the backbeat, 909 hat carrying the groove; heavy kick-keyed compression on the whole mix (done outside the pattern)
src: ATK-DAFUNK, LUM-HOUSE
conf: 🔴
knobs: BD LEVEL high, DECAY short; CP + SD layered; OH DECAY short
note: Straight, no shuffle: the pump comes from external sidechain. SD layered under CP stands in for the noise-clap layer.
BD: X...X...X...X...
SD: ....x.......x...
CP: ....x.......x...
CH: x...x...x...x...
OH: ..x...x...x...x.
AC: ................
```

#### 🔴 FRH-2  French House 2 (Filter-Disco 16ths)

```pattern
name: French House 2 (Filter-Disco 16ths)
id: FRH-2
genre: french-house
bpm: 120-126
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: disco-derived 16th hats with accented off-beats over the FRH-1 backbone
src: LUM-DISCO, ATK-DAFUNK
conf: 🔴
knobs: CH DECAY short; RS LEVEL low
note: Busier: 16th hats (accent on the off-beat), a rim on 16.
BD: X...X...X...X...
SD: ....x.......x...
RS: ...............x
CP: ....x.......x...
CH: xxXxxxXxxxXxxxXx
AC: ................
```

#### 🔴 FRH-3  French House Fill (Filter-Build Clap Roll)

```pattern
name: French House Fill (Filter-Build Clap Roll)
id: FRH-3
genre: french-house
bpm: 118-126
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: clap roll over the last beat while the filter opens (filter automation is outside the pattern)
src: ATK-ROLLS
conf: 🔴
knobs: CP LEVEL up
note: Kick + OH continue; claps 5, 11, then 13-16 in 16ths.
BD: X...X...X...X...
CP: ....x.....x.xxxx
OH: ..x...x.........
AC: ................
```

### 🟡 Tech house (3)

Sources: SA-TECH, ATK-NAUGHTY, LANDR, MR4, ATK-JACKIN, ATK-ROLLS.

#### 🟡 TEC-1  Tech House 1

```pattern
name: Tech House 1
id: TEC-1
genre: tech-house
bpm: 124-128
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: Step Atlas tech-house grid (kick 4x4, clap 2/4 + ghost clap on 16, accented off-beat open hat, ghost closed hats between), 56 % swing; Attack Naughty/Dirty Tech House agree on 909 4x4 kick + claps
src: SA-TECH, ATK-NAUGHTY, LANDR
conf: 🟡
knobs: OH DECAY short; CH DECAY short; CP LEVEL moderate
note: Open hat on the off-beat, closed hats around it. CH+OH never share a step here, so no hat-voice conflict.
BD: X...X...X...X...
CP: ....x.......x..x
CH: xx.xxx.xxx.xxx.x
OH: ..x...x...x...x.
AC: ..A...A...A...A.
```

#### 🔴 TEC-2  Tech House 2 (Perc + Ghost Snares)

```pattern
name: Tech House 2 (Perc + Ghost Snares)
id: TEC-2
genre: tech-house
bpm: 124-128
scale: 16
length: 16
shuffle: 2
flam: 0
ref: constructed
basis: MusicRadar funkier/jackin' house steps (ghost snares, closed hats and percussion on even 16ths, more swing); LANDR syncopated hats
src: MR4, LANDR, ATK-JACKIN
conf: 🔴
knobs: SD TONE low, SNAPPY low for ghosts; RS and HT as percussion
note: Busier: rim, hi tom, mid tom and ghost snares around the off-beat OH.
BD: X...X...X...X...
SD: .........x.....x
MT: ...........x....
HT: .....x.......x..
RS: ...x...x......x.
CP: ....x.......x...
CH: xx..x...x...x...
OH: ..x...x...x...x.
AC: ................
```

#### 🟡 TEC-3  Tech House Fill (16th Snare Roll)

```pattern
name: Tech House Fill (16th Snare Roll)
id: TEC-3
genre: tech-house
bpm: 124-128
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: MusicRadar pumping tech house: '16th-note snare roll builds' at the end of eight- or 16-bar sections
src: MR4, ATK-ROLLS
conf: 🟡
knobs: SD SNAPPY up
note: Kick continues; snare roll from step 9 with accent step-up on 15-16.
BD: X...X...X...X...
SD: ........x.x.xxXX
CP: ....x...........
OH: ..x...x.........
AC: ................
```

### 🟡 Progressive house (3)

Sources: SA-PROGH, MR4, LUM-HOUSE, ATK-ROLLS.

#### 🟡 PRG-1  Progressive House 1

```pattern
name: Progressive House 1
id: PRG-1
genre: progressive-house
bpm: 122-128
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas progressive-house grid: 4x4 kick, clap 2/4, accented off-beat open hat, soft closed 16ths with a push on the 2nd 16th of each beat
src: SA-PROGH, MR4, LUM-HOUSE
conf: 🟡
knobs: BD DECAY medium; OH DECAY medium-short; CH DECAY short
note: Straight 16ths (no shuffle), long and even. The CH accent on 2/6/10/14 is the only 'groove' element.
BD: X...X...X...X...
CP: ....x.......x...
CH: xX.xxX.xxX.xxX.x
OH: ..x...x...x...x.
AC: ..A...A...A...A.
```

#### 🔴 PRG-2  Progressive House 2 (Ride + Rim)

```pattern
name: Progressive House 2 (Ride + Rim)
id: PRG-2
genre: progressive-house
bpm: 124-128
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: PRG-1 plus an off-beat-of-the-off-beat ride and a rim pickup
src: SA-PROGH, MR4
conf: 🔴
knobs: RD TUNE mid; RD DECAY short
note: Busier: ride on 4/8/12/16 and rim on 16.
BD: X...X...X...X...
RS: .............x..
CP: ....x.......x...
CH: xX..xX..xX..xX..
OH: ..x...x...x...x.
RD: ...x...x...x...x
AC: ................
```

#### 🟡 PRG-3  Progressive House Fill (8th>16th Snare)

```pattern
name: Progressive House Fill (8th>16th Snare)
id: PRG-3
genre: progressive-house
bpm: 122-128
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas fill: snare/clap roll on the last beat with rising velocity, kick makes room; extended to the second half-bar
src: SA-PROGH, ATK-ROLLS
conf: 🟡
knobs: SD SNAPPY up
note: Eighths then sixteenths; the kick stays on 1, 5 and 9 only.
BD: X...X...X.......
SD: ........x.x.xxXX
CP: ....x...........
OH: ..x...x.........
AC: ................
```

## B2. Techno

### 🟡 Detroit techno (3)

Sources: AUL, MR4, BKS, SA-DETROIT, ATK-UR, VEENA-TECHNO.

#### 🟡 DET-1  Detroit Techno 1 (909-native, Aulart)

```pattern
name: Detroit Techno 1 (909-native, Aulart)
id: DET-1
genre: detroit-techno
bpm: 120-130
scale: 16
length: 16
shuffle: 3
flam: 0
ref: Aulart 'Create a Detroit techno pattern with the TR-909' (tutorial pattern, not a specific record)
src: AUL, MR4, BKS
conf: 🟡
knobs: lengthen BD and hat envelopes (Aulart); OH DECAY medium; TOTAL ACCENT knob around mid
note: Written on the 909 itself: BD accented, CP 2/4, OH off-beats, CH on the 'e/a' steps (2/6/10/14 normal, 4/8/12/16 accent), Total Accent on the beats, shuffle key 4 (= shuffle 3). The CH on 4/8/12/16 chokes the open hats into short gated hits.
BD: X...X...X...X...
CP: ....x.......x...
CH: .x.X.x.X.x.X.x.X
OH: ..x...x...x...x.
AC: A...A...A...A...
```

#### 🟡 DET-2  Detroit Techno 2 (Clave Rim)

```pattern
name: Detroit Techno 2 (Clave Rim)
id: DET-2
genre: detroit-techno
bpm: 126-130
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: Step Atlas Detroit grid (4x4, clap 2/4, 16th hats with accented off-beats, clave on 1/4/7/11/14); Attack Underground Resistance dissection (909 hat on off-beats, tom, snare 2/4)
src: SA-DETROIT, ATK-UR, BKS
conf: 🟡
knobs: RS LEVEL moderate (acts as a clave); CH DECAY short
note: Busier: rim clave against the 4/4. The 'double open-hat hit in bar 2' trick (Attack Belleville) needs a 2-bar pattern.
BD: X...X...X...X...
RS: x..x..x...x..x..
CP: ....x.......x...
CH: xxXxxxXxxxXxxxXx
AC: ................
```

#### 🟡 DET-3  Detroit Techno Fill (Tom Motif)

```pattern
name: Detroit Techno Fill (Tom Motif)
id: DET-3
genre: detroit-techno
bpm: 122-130
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: Veena tom motif: low tom 8, mid tom 12, high tom 15, kick dropped for beats 3-4
src: VEENA-TECHNO, ATK-UR
conf: 🟡
knobs: TOM TUNE spread low/mid/high; TOM DECAY short
note: Fill bar: kick only on 1 and 5, descending-rising tom motif, closed hat off-beats continue.
BD: X...X...........
LT: .......x........
MT: ...........x....
HT: ..............x.
CP: ....x...........
CH: ..x...x...x.....
AC: ................
```

### 🟡 Minimal techno (3)

Sources: SA-MINIMAL, ATK-MINHOUSE, BKS, STBR.

#### 🟡 MIN-1  Minimal Techno 1

```pattern
name: Minimal Techno 1
id: MIN-1
genre: minimal-techno
bpm: 124-128
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: Step Atlas minimal grid (4x4, clap 2/4 with the first one soft, closed hat on off-beats, syncopated rims), 54 % swing; Attack Minimal House (123-127 BPM, 55-60 %)
src: SA-MINIMAL, ATK-MINHOUSE
conf: 🟡
knobs: RS TUNE high; CH DECAY short; keep CP LEVEL low
note: Sparse: the rim syncopation (4, 7, 12, 15) is the groove. Soft clap on 5 modelled as normal; accent via Total Accent on 13.
BD: X...X...X...X...
RS: ...x..x....x..x.
CP: ....x.......x...
CH: ..x...x...x...x.
AC: ............A...
```

#### 🟡 MIN-2  Minimal Techno 2 (Rim Every 3 Steps)

```pattern
name: Minimal Techno 2 (Rim Every 3 Steps)
id: MIN-2
genre: minimal-techno
bpm: 126-130
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Breakbeat Sample Packs: 'a rimshot repeated every three sixteenths' (128 BPM) against a 4x4 kick and soft off-beat hat
src: BKS, STBR
conf: 🟡
knobs: RS TUNE mid, DECAY n/a; CH DECAY short
note: 3-against-4 polymeter in one bar: rim on 1/4/7/10/13/16, so it meets the kick on beats 1 and 4... of each bar and drifts between. A true 3-step loop over several bars needs per-voice length.
BD: X...X...X...X...
RS: x..x..x..x..x..x
CH: ..x...x...x...x.
AC: ................
```

#### 🔴 MIN-3  Minimal Techno Fill (32nd Hat Roll + Clap)

```pattern
name: Minimal Techno Fill (32nd Hat Roll + Clap)
id: MIN-3
genre: minimal-techno
bpm: 124-130
scale: 32
length: 32
chain: 2
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas fill: hi-hat roll on the last beat plus clap pickup; written on the 32nd scale (one bar = 32 steps = two chained hardware patterns)
src: SA-MINIMAL
conf: 🔴
knobs: CH DECAY very short
note: Hat roll in 32nds over the last beat; kick keeps 4x4 until the roll.
BD: X.......X....... X...............
RS: ................ ......x.........
CP: ........x....... ........x.......
CH: ....x.......x... ....x.....x.x.xx
AC: ................ ................
```

### 🟡 Hard / industrial techno (3)

Sources: ATK-IND, SA-HARD, VEENA-TECHNO, ATK-ROLLS.

#### 🟡 HRD-1  Industrial Techno 1

```pattern
name: Industrial Techno 1
id: HRD-1
genre: hard-techno
bpm: 126-130
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Attack Industrial Techno: 909 kick 4x4, 909 closed hat on the off-beats, 909 low tom layered over kick/hat at reduced velocity, woodblock-like perc, snare on 2 and 4
src: ATK-IND, SA-HARD
conf: 🟡
knobs: BD ATTACK up (distort outside), DECAY medium; LT TUNE low; SD TONE high
note: Bitcrush/overdrive carry the sound, not the pattern. Rim stands in for the woodblock.
BD: X...X...X...X...
SD: ....X.......X...
LT: x.......x.......
RS: .....x.......x..
CH: ..x...x...x...x.
AC: ................
```

#### 🟡 HRD-2  Hard Techno 148

```pattern
name: Hard Techno 148
id: HRD-2
genre: hard-techno
bpm: 145-150
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas hard techno (148 BPM: 4x4 kick + extra kick on 16, clap 2/4, 16th hats with off-beat accents, syncopated perc); Veena hard/industrial (snare+clap stacked)
src: SA-HARD, VEENA-TECHNO
conf: 🟡
knobs: BD DECAY long-ish, TUNE low; SD+CP stacked; CH DECAY short
note: Busier: kick pickup on 16, perc on 1/4/7/10/13/15.
BD: X...X...X...X..x
SD: ....X.......X...
RS: x..x..x..x..x.x.
CP: ....x.......x...
CH: xxXxxxXxxxXxxxXx
AC: ................
```

#### 🔴 HRD-3  Hard Techno Fill (Kick Roll)

```pattern
name: Hard Techno Fill (Kick Roll)
id: HRD-3
genre: hard-techno
bpm: 145-150
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas fill: snare/clap roll on the last beat with rising velocity, kick makes room; kick roll variant after Veena (extra kick at end of bar)
src: SA-HARD, VEENA-TECHNO, ATK-ROLLS
conf: 🔴
knobs: BD DECAY short for the roll
note: Kick on beats 1-3, kick 16ths on the last beat (accent on the last), snare/clap stack ramps.
BD: X...X...X...xxxX
SD: ..........x.x.X.
CP: ....x.......x...
CH: ..x...x...x.....
AC: ................
```

### 🟡 Berlin techno (3)

Sources: ATK-BERLIN, BKS, ATK-CLARKE, ATK-UR.

#### 🟡 BER-1  Berlin Techno 1 (Dubby Kick, Tom as 2nd Kick)

```pattern
name: Berlin Techno 1 (Dubby Kick, Tom as 2nd Kick)
id: BER-1
genre: berlin-techno
bpm: 120-130
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Attack Dark Berlin Techno: deep dubby 4x4 kick, filtered low tom acting as a second kick (steps 7/15), clap on the second kick only, noise stab on the third kick, compressed off-beat 909 open hat; BKS/MusicRadar: Berlin starts around 120 BPM
src: ATK-BERLIN, BKS
conf: 🟡
knobs: BD TUNE low, ATTACK soft, DECAY medium-long; LT TUNE low with short DECAY; OH DECAY short
note: Rim stands in for the 'noise stab' on beat 3. Tom positions 7/15 read from Attack's '7 and 15'.
BD: X...X...X...X...
LT: ......x.......x.
RS: ........x.......
CP: ....x...........
OH: ..x...x...x...x.
AC: ................
```

#### 🟡 BER-2  Berlin Techno 2 (Rolling Hats, Dave-Clarke-style)

```pattern
name: Berlin Techno 2 (Rolling Hats, Dave-Clarke-style)
id: BER-2
genre: berlin-techno
bpm: 136-145
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Attack Dave Clarke dissection: 909 kick 4x4, snare on 2 and 4, clicky closed hat on every step, mid tom doubling the snare for an 80s feel
src: ATK-CLARKE, ATK-UR
conf: 🟡
knobs: CH DECAY very short (clicky); SD SNAPPY medium; MT TUNE mid
note: Busier and faster: closed hat on each 16th with off-beat accents; straight timing.
BD: X...X...X...X...
SD: ....X.......X...
MT: ....x.......x...
CH: xxXxxxXxxxXxxxXx
AC: ................
```

#### 🔴 BER-3  Berlin Techno Fill (Clap Turnaround)

```pattern
name: Berlin Techno Fill (Clap Turnaround)
id: BER-3
genre: berlin-techno
bpm: 120-130
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Attack Dark Berlin Techno: 'an extra clap in the last bar works as a turnaround'; tom pattern repeats
src: ATK-BERLIN
conf: 🔴
knobs: CP DECAY medium; LT as BER-1
note: Clap on 5, 13 and a 14/15/16 stutter; low tom on 7 and 15.
BD: X...X...X...X...
LT: ......x.......x.
CP: ....x.......xx.x
OH: ..x...x...x...x.
AC: ................
```

### 🟡 Dub techno (3)

Sources: SA-DUB, ATK-DUBTECH, STBR-DUB, LUM-TECHNO.

#### 🟡 DUB-1  Dub Techno 1

```pattern
name: Dub Techno 1
id: DUB-1
genre: dub-techno
bpm: 118-124
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas dub-techno grid (4x4 kick, rim on 2 (soft) and 4, closed hat on off-beats; shaker omitted because CH is the only hat voice) 55 % swing; Attack Basic Channel-style dub techno (4x4 kick + off-beat hat, groove from delay)
src: SA-DUB, ATK-DUBTECH, STBR-DUB
conf: 🟡
knobs: BD ATTACK soft (low-pass the 909 kick), DECAY medium; CH LEVEL low; all hats/rims into a delay outside the plugin
note: Almost nothing: kick, rim, off-beat hat. Movement comes from the delay and chord stabs, not the pattern.
BD: x...x...x...x...
RS: ....x.......x...
CH: ..x...x...x...x.
AC: ................
```

#### 🔴 DUB-2  Dub Techno 2 (Delay-Throw Percussion)

```pattern
name: Dub Techno 2 (Delay-Throw Percussion)
id: DUB-2
genre: dub-techno
bpm: 118-124
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: DUB-1 plus rim on 16 and a mid-tom throw on 12, open hat on 3 and 11 (so the delay has material); Lumbeat: put a dotted-eighth delay on the rim
src: ATK-DUBTECH, STBR-DUB, LUM-TECHNO
conf: 🔴
knobs: MT TUNE low, DECAY short; OH DECAY short
note: Sparse throw hits that a dotted-8th delay turns into rhythm.
BD: x...x...x...x...
MT: ...........x....
RS: ....x.......x..x
CH: ......x.......x.
OH: ..x.......x.....
AC: ................
```

#### 🟡 DUB-3  Dub Techno Break (Kick Drop-out)

```pattern
name: Dub Techno Break (Kick Drop-out)
id: DUB-3
genre: dub-techno
bpm: 118-124
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas fill: in the second half of the bar kick and bass pause, only hats/percussion continue
src: SA-DUB
conf: 🟡
knobs: as DUB-1
note: Kick on 1 and 5 only; rim and toms fill the second half.
BD: x...x...........
LT: ...............x
MT: .............x..
RS: ....x...x.x.x...
CH: ..x...x.........
OH: ..............x.
AC: ................
```

### 🟡 Acid techno (3)

Sources: SA-ACID, LUM-TECHNO, ATK-EFLASH, ROL-EFLASH, ATK-ROLLS, MRROLL.

#### 🟡 ACT-1  Acid Techno 1

```pattern
name: Acid Techno 1
id: ACT-1
genre: acid-techno
bpm: 130-140
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas acid-techno grid (135 BPM, straight: 4x4, clap 2/4, closed hat with off-beat accents, two perc hits); Lumbeat techno 'kick, open hats and soft sixteenths' is the same skeleton
src: SA-ACID, LUM-TECHNO
conf: 🟡
knobs: BD DECAY medium; CH DECAY short; the 303 supplies the interest
note: Drums stay simple and straight; accent on the off-beat hat.
BD: X...X...X...X...
RS: ......x......x..
CP: ....x.......x...
CH: xxXxxxXxxxXxxxXx
AC: ................
```

#### 🔴 ACT-2  Acid Techno 2 (Energy-Flash-style Hats)

```pattern
name: Acid Techno 2 (Energy-Flash-style Hats)
id: ACT-2
genre: acid-techno
bpm: 123-135
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: after the published descriptions of Joey Beltram 'Energy Flash' (Attack Deconstructed, Roland article): 909 kick 4x4, 16th closed hat interplaying with open hats that accent the off-beat, '3-against-2' hat regularity, clap on 2/4, steady crash, syncopated ride. Not a transcription
src: ATK-EFLASH, ROL-EFLASH
conf: 🔴
knobs: BD dry, DECAY medium; OH DECAY short; CR TUNE mid
note: OH shares the hat voice, so the closed-hat accent loop (every 3rd step) skips step 7. Total accent on the off-beat OH.
BD: X...X...X...X...
CP: ....x.......x...
CH: Xx.Xx..x.X..Xx.X
OH: ..x...x...x...x.
CR: x...............
RD: .....x.....x....
AC: ..A...A...A...A.
```

#### 🔴 ACT-3  Acid Techno Roll (Accent Ramp)

```pattern
name: Acid Techno Roll (Accent Ramp)
id: ACT-3
genre: acid-techno
bpm: 130-140
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Attack 10 Snare Rolls (16th roll with velocity ramp) on the 909 two-level accent: normal then accented
src: ATK-ROLLS, MRROLL
conf: 🔴
knobs: SD DECAY (TONE) up through the roll; SNAPPY up
note: Half-bar roll: 8 snares, the last four accented, kick drops on 13-16.
BD: X...X...X.......
SD: ........xxxxXXXX
CP: ....x...........
CH: ..x...x...x.....
AC: ................
```

### 🟡 Hardgroove (4)

Sources: MRMILLS, ATK-BELLS, STBR, MELODIGGING-HG.

#### 🟡 HGV-1  Hardgroove 1 (Rolling Off-beat OH + Ride)

```pattern
name: Hardgroove 1 (Rolling Off-beat OH + Ride)
id: HGV-1
genre: hardgroove
bpm: 130-140
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: MusicRadar Jeff-Mills-style rolling 909 drums (137 BPM): kick every beat, off-beat open hat, ride duplicating the open-hat notes
src: MRMILLS, ATK-BELLS
conf: 🟡
knobs: BD overdriven (outside), DECAY medium; OH DECAY long-ish; RD TUNE mid, DECAY short
note: Kick, open hat and ride; no clap. Ride on the open-hat steps thickens the off-beat.
BD: X...X...X...X...
OH: ..x...x...x...x.
RD: ..x...x...x...x.
AC: ................
```

#### 🔴 HGV-2  Hardgroove 2 (The-Bells-style 8th Ride + Claps)

```pattern
name: Hardgroove 2 (The-Bells-style 8th Ride + Claps)
id: HGV-2
genre: hardgroove
bpm: 134-140
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: after Attack Deconstructed 'The Bells' (137.52 BPM): overdriven 909 4x4 kick, off-beat 909 open hat, 909 rides in a 1/8-note pattern, claps entering later. Not a transcription: the article gives no step grid
src: ATK-BELLS, MRMILLS
conf: 🔴
knobs: BD overdriven; RD TUNE mid; OH DECAY medium
note: Ride on every 8th, open hat on the off-beat; claps on 2/4 (they enter at bar 17 in the record).
BD: X...X...X...X...
CP: ....x.......x...
OH: ..x...x...x...x.
RD: x...x...x...x...
AC: ................
```

#### 🟡 HGV-3  Hardgroove 3 (Call-and-Response Toms)

```pattern
name: Hardgroove 3 (Call-and-Response Toms)
id: HGV-3
genre: hardgroove
bpm: 130-140
scale: 16
length: 16
shuffle: 2
flam: 0
ref: constructed
basis: Studio Brootle: 'low toms carry the first half of the bar and mid toms the second half', heavily reverbed clap, swing for funk; Brootle 'simple slammer' double tom at the end of the bar
src: STBR, MRMILLS
conf: 🟡
knobs: LT TUNE low, MT TUNE mid, both DECAY medium; CP reverb outside
note: Busier: toms answer each other across the bar; off-beat open hat; clap on 13 only.
BD: X...X...X...X...
LT: .x.x...x........
MT: .........x.x.x.x
CP: ............x...
OH: ..x...x...x...x.
AC: ................
```

#### 🔴 HGV-4  Hardgroove Fill (Tom/Conga Roll)

```pattern
name: Hardgroove Fill (Tom/Conga Roll)
id: HGV-4
genre: hardgroove
bpm: 130-140
scale: 16
length: 16
shuffle: 2
flam: 0
ref: constructed
basis: hardgroove tom-and-conga fill at the end of a phrase (GitHub drum-generator spec via search summary); hi/mid/low tom as congas
src: STBR, MELODIGGING-HG
conf: 🔴
knobs: TOM TUNE high for conga feel; DECAY short
note: Toms run 9-16 with accent on the last of each group; kick stays.
BD: X...X...X...X...
LT: ............x..x
MT: ..........x..xX.
HT: ........xX.x....
OH: ..x...x.........
AC: ................
```

## B3. Trance

### 🟡 Classic trance (3)

Sources: VEENA-TRANCE, BKTRANCE, SA-UPLIFT, MR4, MRROLL, ATK-ROLLS.

#### 🟡 TRN-1  Classic Trance 1

```pattern
name: Classic Trance 1
id: TRN-1
genre: trance
bpm: 136-140
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: kick on every beat, off-beat open hat, snare+clap on 2 and 4 (Veena trance, Beatkey trance, Step Atlas uplifting trance, nnaud, MusicRadar agree)
src: VEENA-TRANCE, BKTRANCE, SA-UPLIFT, MR4
conf: 🟡
knobs: BD DECAY short-medium (short tail, punchy); OH DECAY set so it closes before the next kick; SD+CP layered (reverb outside)
note: No shuffle. The 909 open hat has no accent of its own: lift it with Total Accent on 3/7/11/15.
BD: X...X...X...X...
SD: ....x.......x...
CP: ....x.......x...
OH: ..x...x...x...x.
AC: ..A...A...A...A.
```

#### 🟡 TRN-2  Classic Trance 2 (Perc + Rolling Hats)

```pattern
name: Classic Trance 2 (Perc + Rolling Hats)
id: TRN-2
genre: trance
bpm: 136-140
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Beatkey: rolling 16th/odd-step hats and off-beat percussion on 2/6/10/14; hats on odd steps collide with the open hat on 3/7/11/15 and the OH wins on the 909
src: BKTRANCE, VEENA-TRANCE
conf: 🟡
knobs: HT TUNE high, DECAY short (conga/bongo feel)
note: Busier: hi-tom percussion on the 'e' of each beat, closed hat on the beats only (hat voice is shared with OH).
BD: X...X...X...X...
SD: ....x.......x...
HT: .x...x...x...x..
CP: ....x.......x...
CH: x...x...x...x...
OH: ..x...x...x...x.
AC: ................
```

#### 🟡 TRN-3  Trance Build Bar (16th Snare, Kick Out)

```pattern
name: Trance Build Bar (16th Snare, Kick Out)
id: TRN-3
genre: trance
bpm: 136-140
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Veena/Beatkey: build-up snare roll over the last bar, kick pulled for the final bar so the drop lands; velocity rising from soft to full
src: VEENA-TRANCE, MRROLL, ATK-ROLLS
conf: 🟡
knobs: SD DECAY up through the roll; TOTAL ACCENT on the last four steps
note: No kick: snare 16ths, normal for 1-8, accented 9-16, Total Accent on 13-16.
SD: xxxxxxxxXXXXXXXX
CR: x...............
AC: ............AAAA
```

### 🟡 Progressive trance (3)

Sources: SA-PROGT, VEENA-TRANCE, BKTRANCE.

#### 🟡 PRT-1  Progressive Trance 1

```pattern
name: Progressive Trance 1
id: PRT-1
genre: progressive-trance
bpm: 128-134
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas progressive trance (132 BPM): 4x4, clap 2/4, off-beat open hat, closed hat with a push on the 2nd 16th
src: SA-PROGT, VEENA-TRANCE, BKTRANCE
conf: 🟡
knobs: BD DECAY medium; OH DECAY medium; CH DECAY short
note: Same skeleton as progressive house, slightly faster; the arpeggio/bass carries the interest.
BD: X...X...X...X...
CP: ....x.......x...
CH: xX.xxX.xxX.xxX.x
OH: ..x...x...x...x.
AC: ................
```

#### 🔴 PRT-2  Progressive Trance 2 (Off-beat Ride)

```pattern
name: Progressive Trance 2 (Off-beat Ride)
id: PRT-2
genre: progressive-trance
bpm: 128-134
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: PRT-1 + ride on the 16th before each beat and a rim answer; layered clap+snare
src: SA-PROGT, BKTRANCE
conf: 🔴
knobs: RD DECAY short
note: Busier: ride 4/8/12/16, SD under the clap, rim on 16.
BD: X...X...X...X...
SD: ....x.......x...
RS: ...............x
CP: ....x.......x...
CH: x...x...x...x...
OH: ..x...x...x...x.
RD: ...x...x...x...x
AC: ................
```

#### 🟡 PRT-3  Progressive Trance Fill (8th>16th Roll)

```pattern
name: Progressive Trance Fill (8th>16th Roll)
id: PRT-3
genre: progressive-trance
bpm: 128-134
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas fill (snare/clap roll on last beat, rising velocity, kick makes room) extended to the second half-bar; Veena build 'quarter > 8th > 16th'
src: SA-PROGT, VEENA-TRANCE
conf: 🟡
knobs: SD SNAPPY up
note: Eighth-note snares 9/11, then 16ths 13-16, accent step-up on 15-16.
BD: X...X...........
SD: ........x.x.xxXX
CP: ....x...........
OH: ..x...x.........
AC: ................
```

### 🟡 Psytrance (3)

Sources: SA-PSY, MYLOOPS-PSY, VEENA-TRANCE, BKTRANCE, ATK-ROLLS.

#### 🟡 PSY-1  Psytrance 1

```pattern
name: Psytrance 1
id: PSY-1
genre: psytrance
bpm: 140-148
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas psytrance (145 BPM): 4x4 kick, clap 2/4 (soft), off-beat open hat, closed hat on the other steps; the source writes CH and OH on 3/7/11/15 together and the 909 resolves that to OH
src: SA-PSY, MYLOOPS-PSY, VEENA-TRANCE
conf: 🟡
knobs: BD DECAY short (rolling bass sits between kicks), TUNE low; OH DECAY short
note: The rolling off-beat bass is not a 909 voice; the drums only need to leave the three 16ths after each kick free.
BD: X...X...X...X...
CP: ....x.......x...
CH: x..xx..xx..xx..x
OH: ..x...x...x...x.
AC: ................
```

#### 🔴 PSY-2  Psytrance 2 (Percussion Layer)

```pattern
name: Psytrance 2 (Percussion Layer)
id: PSY-2
genre: psytrance
bpm: 142-148
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: PSY-1 plus off-beat hi-tom percussion on 2/6/10/14 (Beatkey percussion steps) and rim on 8/16; no psytrance-specific hat/clap source found
src: BKTRANCE, SA-PSY
conf: 🔴
knobs: HT TUNE high, DECAY short; RS LEVEL low
note: Busier: syncopated percussion over the 4/4 with the bass lane left free.
BD: X...X...X...X...
HT: .x...x...x...x..
RS: .......x.......x
CP: ....x.......x...
CH: x...x...x...x...
OH: ..x...x...x...x.
AC: ................
```

#### 🔴 PSY-3  Psytrance Fill (Kick Out + Snare Roll)

```pattern
name: Psytrance Fill (Kick Out + Snare Roll)
id: PSY-3
genre: psytrance
bpm: 142-148
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: psytrance transition: bass/kick drop, snare 16ths into the next phrase (generic build convention, Veena/Step Atlas)
src: SA-PSY, ATK-ROLLS
conf: 🔴
knobs: SD DECAY up
note: Kick on 1/5/9, 16th snares 11-16 with accent on the last three.
BD: X...X...X.......
SD: ..........xxxXXX
CP: ....x...........
OH: ..x...x.........
AC: ................
```

### 🟡 Hard trance (3)

Sources: ATK-DANA, BKTRANCE, VEENA-TRANCE, SA-HARD, SA-PSY, ATK-ROLLS.

#### 🟡 HDT-1  Hard Trance 1

```pattern
name: Hard Trance 1
id: HDT-1
genre: hard-trance
bpm: 145-155
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Attack Dana Montana-inspired techno/trance (147 BPM): 909 kick, open hat on the third step of each quarter (3/7/11/15), clap on 5 and 13 with a rim copy; Beatkey/Veena put hard trance at 145-160 BPM
src: ATK-DANA, BKTRANCE, VEENA-TRANCE
conf: 🟡
knobs: BD TUNE low, DECAY medium (distort outside); OH DECAY short; CP+RS on the backbeat
note: Faster, harder trance skeleton; rim copies the clap pattern for a harder backbeat.
BD: X...X...X...X...
RS: ....x.......x...
CP: ....x.......x...
OH: ..x...x...x...x.
AC: ................
```

#### 🔴 HDT-2  Hard Trance 2 (Kick Pickups + 16th Hats)

```pattern
name: Hard Trance 2 (Kick Pickups + 16th Hats)
id: HDT-2
genre: hard-trance
bpm: 145-155
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: HDT-1 plus off-beat kick pickups on 16 and 16th closed hats (rave-era hard trance convention; the sources only fix tempo and the 4/4 skeleton)
src: ATK-DANA, SA-HARD
conf: 🔴
knobs: BD DECAY short for the pickups
note: Busier: extra kick on 16, closed hats on the non-OH steps, snare layered.
BD: X...X...X...X..x
SD: ....x.......x...
CP: ....x.......x...
CH: xx.xxx.xxx.xxx.x
OH: ..x...x...x...x.
AC: ................
```

#### 🔴 HDT-3  Hard Trance Fill (Kick + Snare Roll)

```pattern
name: Hard Trance Fill (Kick + Snare Roll)
id: HDT-3
genre: hard-trance
bpm: 145-155
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: snare roll over the last beat with kick dropout (Step Atlas fill)
src: SA-PSY, ATK-ROLLS
conf: 🔴
knobs: SD SNAPPY up
note: Kick 1/5/9; snare 16ths 13-16 normal to accented.
BD: X...X...X.......
SD: ..........x.xXXX
CP: ....x...........
OH: ..x...x.........
AC: ................
```

## B4. Hard dance and rave

### 🟡 Gabber (3)

Sources: SA-GABBER, BEATKEY-GABBER.

#### 🟡 GAB-1  Gabber 1

```pattern
name: Gabber 1
id: GAB-1
genre: gabber
bpm: 170-190
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas gabber (180 BPM): distorted 4x4 kick, clap 2/4, accented off-beat open hat; soundwitches/Beatkey (search-summary only): straight relentless 4/4, 909 kick distorted, off-beat OH/ride, no swing
src: SA-GABBER, BEATKEY-GABBER
conf: 🟡
knobs: BD TUNE low, ATTACK high, DECAY long (distort outside); OH DECAY short
note: Total Accent on the off-beats lifts the open hat (the 909 OH has no accent of its own).
BD: X...X...X...X...
CP: ....x.......x...
OH: ..x...x...x...x.
AC: ..A...A...A...A.
```

#### 🔴 GAB-2  Gabber 2 (Snare Layer + Ride)

```pattern
name: Gabber 2 (Snare Layer + Ride)
id: GAB-2
genre: gabber
bpm: 175-195
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: GAB-1 plus snare layered on the clap and a ride on the 16ths before each beat (rave-hardcore convention; no gabber-specific step grid found beyond Step Atlas)
src: SA-GABBER
conf: 🔴
knobs: BD DECAY long; SD TONE high
note: Busier: SD+CP stacked on 2/4, ride on 4/8/12/16, kick pickup on 16.
BD: X...X...X...X..x
SD: ....X.......X...
CP: ....x.......x...
OH: ..x...x...x...x.
RD: ...x...x...x....
AC: ................
```

#### 🟡 GAB-3  Gabber Fill (Double Kick + Snare Roll)

```pattern
name: Gabber Fill (Double Kick + Snare Roll)
id: GAB-3
genre: gabber
bpm: 175-190
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas variation B: double kick on 15 and 16 and a snare roll leading into the next section
src: SA-GABBER
conf: 🟡
knobs: BD DECAY short for the double kick
note: Kicks 1/5/9/13 plus 15 and 16; snare 16ths 9-14 ramp.
BD: X...X...X...X.XX
SD: ........xxxxXX..
CP: ....x...........
AC: ................
```

### 🟡 Hardstyle (3)

Sources: SA-HARDSTYLE, BPMTAP-HS, NI-HS.

#### 🟡 HST-1  Hardstyle 1

```pattern
name: Hardstyle 1
id: HST-1
genre: hardstyle
bpm: 150-160
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas hardstyle (150 BPM) and bpm-tap.com (search summary): kick 1/5/9/13, clap 5/13, closed hat 3/7/11, open hat 15; the offbeat 'reverse bass' is not a 909 voice
src: SA-HARDSTYLE, BPMTAP-HS, NI-HS
conf: 🟡
knobs: BD DECAY long, TUNE low (the kick is the lead); CP high-passed and distorted outside
note: Clap/hat skeleton only; the kick is distorted and the reverse bass fills the off-beats.
BD: X...X...X...X...
CP: ....x.......x...
CH: ..x...x...x.....
OH: ..............x.
AC: ................
```

#### 🔴 HST-2  Hardstyle 2 (Layered Clap/Snare)

```pattern
name: Hardstyle 2 (Layered Clap/Snare)
id: HST-2
genre: hardstyle
bpm: 150-160
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Native Instruments: snare layered on the duplicated clap, high-passed distorted clap (search summary); HST-1 base plus crash on beat 1
src: NI-HS, SA-HARDSTYLE
conf: 🔴
knobs: SD TONE high; CR TUNE mid
note: Busier: SD+CP on 2/4, closed hats 3/7/11, crash on 1, open hat 15.
BD: X...X...X...X...
SD: ....x.......x...
CP: ....x.......x...
CH: ..x...x...x.....
OH: ..............x.
CR: x...............
AC: ................
```

#### 🔴 HST-3  Hardstyle Fill (Triplet Snare Roll)

```pattern
name: Hardstyle Fill (Triplet Snare Roll)
id: HST-3
genre: hardstyle
bpm: 150-160
scale: 8t
length: 12
shuffle: 0
flam: 0
ref: constructed
basis: Native Instruments hardstyle tutorial programs 'a triplet roll at the end for fills' (search summary); written on the 8th-triplet scale (12 steps = one bar)
src: NI-HS
conf: 🔴
knobs: SD SNAPPY up
note: Kick on beats 1-2, snare triplets over beats 3-4 with accent step-up on the last three.
BD: X..X........
SD: ......xxxXXX
CP: ...x........
AC: ............
```

### 🟡 Rave / breakbeat hardcore (3)

Sources: ATK-BBTECH, SA-JUNGLE, AMEN, ATK-ROLLS.

#### 🟡 RAV-1  Breakbeat Hardcore 1 (909 Kick + Amen-style)

```pattern
name: Breakbeat Hardcore 1 (909 Kick + Amen-style)
id: RAV-1
genre: rave-breakbeat-hardcore
bpm: 135-145
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: Amen-style break rendered on 909 voices (kick 1/3/11, snare 5/13, ghost snares 8/10/16, ride 8ths: SA jungle, drumfaster, DnB Academy) with Attack Breakbeat Techno's open hats landing on the snares (136-140 BPM, 55-60 %)
src: ATK-BBTECH, SA-JUNGLE, AMEN
conf: 🟡
knobs: SD TUNE high, SNAPPY high (break feel); RD DECAY short; BD DECAY short
note: Ghost snares are normal level, main snares accented (the 909's two per-voice levels).
BD: X.X.......X.....
SD: ....X..x.x..X..x
OH: ....x.......x...
RD: x.x.x.x.x.x.x.x.
AC: ................
```

#### 🔴 RAV-2  Rave 4x4 + Breaks Layer

```pattern
name: Rave 4x4 + Breaks Layer
id: RAV-2
genre: rave-breakbeat-hardcore
bpm: 135-145
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: 909 4x4 kick layered under break snares (search-summary advice: 'combine 4/4 kicks with layered breakbeats'); open hats on the snares as RAV-1
src: ATK-BBTECH, SA-JUNGLE
conf: 🔴
knobs: BD DECAY medium; SD SNAPPY high
note: Busier: kick every beat, amen-style snares and ghosts, off-beat ride.
BD: X...X...X...X...
SD: ....X..x.x..X..x
CH: x.......x.......
OH: ....x.......x...
RD: ..x...x...x...x.
AC: ................
```

#### 🔴 RAV-3  Rave Fill (Snare Roll + Tom)

```pattern
name: Rave Fill (Snare Roll + Tom)
id: RAV-3
genre: rave-breakbeat-hardcore
bpm: 135-145
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: fills and turnarounds every 8-16 bars; snare ramp + tom drop (search-summary genre guidance)
src: ATK-ROLLS, SA-JUNGLE
conf: 🔴
knobs: SD TUNE rise via automation outside
note: Kick 1/3; snare 16ths 9-16 ramp; mid tom on 8.
BD: X.X.............
SD: ....X...xxxxXXXX
MT: .......x........
OH: ....x...........
AC: ................
```

## B5. Electro, Italo, EBM, synth-pop

### 🟡 Electro (5)

Sources: SA-ELECTRO, LUM-ELECTROG, LUM-ELECTRO, HHELEC, ATK-CYBO.

#### 🟡 ELC-1  Electro 1 (Kick 1-8-11)

```pattern
name: Electro 1 (Kick 1-8-11)
id: ELC-1
genre: electro
bpm: 118-130
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: kick on 1, 8 and 11, snare on 2/4 with ghost claps on 8 and 15, straight 16th hats with off-beat accents (Step Atlas electro 128 BPM; Lumbeat electro 118 BPM kick 1/8/11, 'the 808 had no swing')
src: SA-ELECTRO, LUM-ELECTROG, LUM-ELECTRO
conf: 🟡
knobs: BD DECAY medium-long, TUNE low; SD TONE mid; CH DECAY short
note: Straight 16ths: electro has no shuffle. Kick and bass lock to the same syncopation.
BD: X......X..X.....
SD: ....X.......X...
CP: .......x......x.
CH: xxXxxxXxxxXxxxXx
AC: ................
```

#### 🔴 ELC-2  Electro 2 (Kick 1-7-11-14)

```pattern
name: Electro 2 (Kick 1-7-11-14)
id: ELC-2
genre: electro
bpm: 115-130
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: the '1-7-11-14' electro pattern reported for Cybotron 'Clear' (Hip Hop Electronic, search summary; the source does not say which drum) used here as the kick; Attack Cybotron dissection: clap/snare on 2 and 4, separate open/closed hat patterns
src: HHELEC, ATK-CYBO
conf: 🔴
knobs: BD DECAY medium; OH DECAY short
note: Kick placement is an interpretation; claps/snares and hats follow Attack's description. Open hat on 16 closes at the next CH.
BD: X.....X...X..X..
SD: ....X.......X...
CP: ....x.......x...
CH: x.x.x.x.x.x.x.x.
OH: ...............x
AC: ................
```

#### 🟡 ELC-3  Electro 3 (Tom Run)

```pattern
name: Electro 3 (Tom Run)
id: ELC-3
genre: electro
bpm: 112-122
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Lumbeat 'electro with a tom run': sparse kick, clap 2/4, short high-to-low tom run in the second half
src: LUM-ELECTRO
conf: 🟡
knobs: TOM TUNE spread high/mid/low; TOM DECAY short
note: Sparse kick (1, 11), tom run 12/14/16 with the low tom accented.
BD: X.........X.....
LT: ...............X
MT: .............x..
HT: ...........x....
CP: ....x.......x...
CH: x.x.x.x.x.x.x.x.
AC: ................
```

#### 🟡 ELC-4  Electro 4 (Miami Bass)

```pattern
name: Electro 4 (Miami Bass)
id: ELC-4
genre: electro
bpm: 120-132
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Lumbeat Miami bass (132 BPM): the kick is the focus with a long decay, claps 2/4, 16th hats with the off-beats accented
src: LUM-ELECTRO
conf: 🟡
knobs: BD DECAY long (each hit rings), TUNE low
note: Kick 1/7/11 with the first and third accented.
BD: X.....x...X.....
CP: ....x.......x...
CH: xxXxxxXxxxXxxxXx
AC: ................
```

#### 🟡 ELC-5  Electro Fill (End-of-bar Snare Roll)

```pattern
name: Electro Fill (End-of-bar Snare Roll)
id: ELC-5
genre: electro
bpm: 118-132
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Lumbeat Miami bass roll: snare soft, soft, then accents building to the end of the bar (written as steps 27-32 of 32; here the last six 16ths)
src: LUM-ELECTRO
conf: 🟡
knobs: SD TONE up
note: Total Accent on the last two hits (the source marks them 'A A').
BD: X.........X.....
SD: ..........xxXXXX
CP: ....x...........
AC: ..............AA
```

### 🟢 Italo / Hi-NRG / disco (5)

Sources: BARDET, NNAUD, LUM-DISCO, WIKI-HINRG, ATK-EURO.

#### 🟢 ITA-1  Disco/Italo 1 (Bardet Disco:1)

```pattern
name: Disco/Italo 1 (Bardet Disco:1)
id: ITA-1
genre: italo-hinrg
bpm: 115-125
scale: 16
length: 16
shuffle: 0
flam: 0
ref: Rene-Pierre Bardet, 260 Drum Machine Patterns (1987), 'Disco:1', grid read from the scan
src: BARDET
conf: 🟢
knobs: OH DECAY short (it sits on the snare)
note: Four-on-the-floor kick, snare on 2/4, 8th-note closed hats with the open hat on 2 and 4 (the book's grid has no accent row for this pattern). Tempo not given by the book; 115-125 is the disco/Italo range.
BD: x...x...x...x...
SD: ....x.......x...
CH: x.x...x.x.x...x.
OH: ....x.......x...
AC: ................
```

#### 🟡 ITA-2  Hi-NRG 1

```pattern
name: Hi-NRG 1
id: ITA-2
genre: italo-hinrg
bpm: 125-135
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: kick on every beat, snare/clap 2 and 4, 16th hats with off-beat open hat, straight ('slamming rather than swinging': Wikipedia/search summary) (nnaud 'Disco', Lumbeat disco)
src: NNAUD, LUM-DISCO, WIKI-HINRG
conf: 🟡
knobs: BD DECAY short; OH DECAY short (choke by the next CH); SD TONE high
note: Hat voice is shared: the open hat on 3/7/11/15 is cut by the closed hat on the next 16th.
BD: X...X...X...X...
SD: ....X.......X...
CP: ....x.......x...
CH: xx.xxx.xxx.xxx.x
OH: ..x...x...x...x.
AC: ................
```

#### 🔴 ITA-3  Eurodisco / Hi-NRG 2 (Ride 16ths + Hi Tom)

```pattern
name: Eurodisco / Hi-NRG 2 (Ride 16ths + Hi Tom)
id: ITA-3
genre: italo-hinrg
bpm: 124-130
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: after Attack's Captain-Hollywood-Project dissection (126 BPM, 909 Core kit): 909 kick 4x4, open hat on 3/7/11/15, clap on 5 and 13, rolling ride/tambourine on every step, syncopated conga (hi tom), wood-block. Hi-tom/rim steps are ours (the article only shows them as images)
src: ATK-EURO
conf: 🔴
knobs: RD DECAY short (tambourine-like); HT TUNE high
note: Busier: ride on every 16th, hi-tom syncopation, rim on 6/14.
BD: X...X...X...X...
HT: ...x.....x....x.
RS: .....x.......x..
CP: ....x.......x...
OH: ..x...x...x...x.
RD: xxxxxxxxxxxxxxxx
AC: ................
```

#### 🟢 ITA-4  Disco Break (Bardet Break:5, Tom Run)

```pattern
name: Disco Break (Bardet Break:5, Tom Run)
id: ITA-4
genre: italo-hinrg
bpm: 115-130
scale: 16
length: 16
shuffle: 0
flam: 0
ref: Rene-Pierre Bardet, 260 Drum Machine Patterns, Disco 'Break:5', grid read from the scan
src: BARDET
conf: 🟢
knobs: TOM TUNE spread high/mid/low
note: Fill: crash/open hat on 1, kick on 5, snare 9-11, mid tom 12-13, low tom 14-16. Open hat is what the book's grid shows in its OH row on step 1; use CR if you want a crash.
BD: ....x...........
SD: ........xxx.....
LT: .............xxx
MT: ...........xx...
OH: x...............
AC: ................
```

#### 🟢 ITA-5  Disco Break (Bardet Break:4, Snare/Tom)

```pattern
name: Disco Break (Bardet Break:4, Snare/Tom)
id: ITA-5
genre: italo-hinrg
bpm: 115-130
scale: 16
length: 16
shuffle: 0
flam: 0
ref: Rene-Pierre Bardet, 260 Drum Machine Patterns, Disco 'Break:4', grid read from the scan
src: BARDET
conf: 🟢
knobs: TOM TUNE high/mid
note: Fill: snare on 3, hi tom on 5 and 7, snare 9-12, mid tom 13-16.
SD: ..x.....xxxx....
MT: ............xxxx
HT: ....x.x.........
AC: ................
```

### 🟡 EBM / new beat (5)

Sources: SA-EBM, ATK-SILENT, NEWBEAT-WIKI, NEWBEAT-GS, ATK-ROLLS.

#### 🟡 EBM-1  EBM 1

```pattern
name: EBM 1
id: EBM-1
genre: ebm-newbeat
bpm: 115-130
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas EBM (122 BPM): 4x4 kick, snare 2/4, closed hat on off-beats, accented open hat on 15; the source writes CH and OH together on 15 and the 909 resolves that to OH
src: SA-EBM, ATK-SILENT
conf: 🟡
knobs: BD DECAY medium, TUNE low; SD TONE high; OH DECAY short
note: Total Accent on 15 for the open hat. Straight timing, 16-step sequencer feel.
BD: X...X...X...X...
SD: ....X.......X...
CH: ..x...x...x.....
OH: ..............x.
AC: ..............A.
```

#### 🔴 EBM-2  EBM 2 (Hypnotic, Silent-Servant-style)

```pattern
name: EBM 2 (Hypnotic, Silent-Servant-style)
id: EBM-2
genre: ebm-newbeat
bpm: 126-130
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Attack Silent Servant dissection (EBM-driven hypnotic techno): 909 4x4, 909 closed hat on off-beats, 909 low tom on top of kick/hat at lowered velocity, woodblock perc, noise-based snare on 2/4
src: ATK-SILENT, SA-EBM
conf: 🔴
knobs: LT TUNE low, DECAY short; SD TONE high, SNAPPY high; RS TUNE high
note: Busier: low-tom stabs and rim syncopation; step choice for tom/rim is ours.
BD: X...X...X...X...
SD: ....x.......x...
LT: ..x......x....x.
RS: .....x.x.....x.x
CH: ..x...x...x...x.
AC: ................
```

#### 🔴 NBT-1  New Beat 1

```pattern
name: New Beat 1
id: NBT-1
genre: ebm-newbeat
bpm: 100-115
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: new beat = slow, kick-heavy, relentless (Wikipedia and Gearspace via search summary: 105-115 BPM, TR-909 + TB-303 + Juno-106 + sampler); no published step grid found
src: NEWBEAT-WIKI, NEWBEAT-GS
conf: 🔴
knobs: BD TUNE low, DECAY long (the low bass-drum thud); OH DECAY short
note: Constructed: four-to-the-floor, clap 2/4, a single open hat per bar.
BD: X...X...X...X...
CP: ....x.......x...
OH: ..............x.
AC: ................
```

#### 🔴 NBT-2  New Beat 2 (Hats + Rim)

```pattern
name: New Beat 2 (Hats + Rim)
id: NBT-2
genre: ebm-newbeat
bpm: 105-115
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: NBT-1 + off-beat hat and sparse rim; EBM-style 16-step sequence feel
src: NEWBEAT-WIKI, SA-EBM
conf: 🔴
knobs: CH DECAY short; RS TUNE mid
note: Busier but still sparse: closed hats on 3/7/11, rim on 8 and 16.
BD: X...X...X...X...
RS: .......x.......x
CP: ....x.......x...
CH: ..x...x...x.....
OH: ..............x.
AC: ................
```

#### 🔴 EBM-3  EBM Fill (Snare Ramp)

```pattern
name: EBM Fill (Snare Ramp)
id: EBM-3
genre: ebm-newbeat
bpm: 115-130
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas fill: kick/bass drop on the last beat, snare/clap roll with rising velocity
src: SA-EBM, ATK-ROLLS
conf: 🔴
knobs: SD TONE high
note: Snares 9-16, the second half accented; kick on 1 and 5 only.
BD: X...X...........
SD: ........xxxxXXXX
CH: ..x...x.........
AC: ................
```

### 🟡 Synth-pop (3)

Sources: ATK-80S, BARDET, ATK-NEWWAVE, NNAUD.

#### 🟡 SYP-1  Synth-pop 1 (Early-80s Groove)

```pattern
name: Synth-pop 1 (Early-80s Groove)
id: SYP-1
genre: synth-pop
bpm: 110-120
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Attack Early 80s Groove (110-120 BPM, digital drum machines): four-to-the-floor kick with a hit on the final off-beat, snare on 2 and 4, very simple quarter-note closed hat. Source swing 60-65 % only moves even 16ths and nothing here sits on one, so shuffle is 0
src: ATK-80S, BARDET
conf: 🟡
knobs: BD DECAY short; SD TONE low, SNAPPY low (gated-reverb feel outside); CH DECAY short
note: Clap layered on the snare. Quarter-note hats are the 80s-pop signature.
BD: X...X...X...X.x.
SD: ....X.......X...
CP: ....x.......x...
CH: x...x...x...x...
AC: ................
```

#### 🟡 SYP-2  Synth-pop 2 (New-Wave 16ths)

```pattern
name: Synth-pop 2 (New-Wave 16ths)
id: SYP-2
genre: synth-pop
bpm: 110-125
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Attack New Wave Drums (110-125 BPM, 'familiar 80s pattern', hats programmed to play 16ths with varied velocity, open and closed hats sometimes on the same hit) with nnaud's pushed-kick pop pattern (kick 1/9/11, snare 5/13)
src: ATK-NEWWAVE, NNAUD
conf: 🟡
knobs: CH DECAY short, OH DECAY medium; SD+CP layered
note: OH on 8 and 16 replaces the closed hat there: on the 909 'open + closed on the same step' is just the open hat.
BD: X.......X.x.....
SD: ....X.......X...
CH: XxxxXxx.XxxxXxx.
OH: .......x.......x
AC: ................
```

#### 🔴 SYP-3  Synth-pop Fill (Linn-style Tom Run)

```pattern
name: Synth-pop Fill (Linn-style Tom Run)
id: SYP-3
genre: synth-pop
bpm: 110-125
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Attack Early 80s Groove (LinnDrum low and high toms, duplicated high tom for a third pitch) + Attack New Wave: tom fills at the bar end
src: ATK-80S, ATK-NEWWAVE
conf: 🔴
knobs: TOM TUNE high/mid/low; DECAY medium
note: Descending tom run on the last beat ending on the low tom, snare on 2/4.
BD: X...X...X...X...
SD: ....X.......X..X
LT: ..............X.
MT: .............x..
HT: ..........xx....
CH: x...x...x...x...
AC: ................
```

## B6. Breaks and hip-hop

### 🟡 Breakbeat (3)

Sources: SA-BREAK, NNAUD, ATK-ROLLS.

#### 🟡 BRK-1  Breakbeat 1

```pattern
name: Breakbeat 1
id: BRK-1
genre: breakbeat
bpm: 120-140
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: kick 1, 3, 11; snare 5 and 13 with ghost snares 8 and 10; 8th hats; open hat on 15 (Step Atlas breakbeat 130 BPM / 52 %; nnaud breakbeat 130 BPM kick 1/3/11, snare ghosts 8/10)
src: SA-BREAK, NNAUD
conf: 🟡
knobs: SD TUNE high, SNAPPY high; BD DECAY short; OH DECAY short
note: Ghost snares are normal level, backbeats accented. Shuffle 1 = 54 % (source swing 52 %).
BD: X.x.......X.....
SD: ....X..x.x..X...
CH: x.x.x.x.x.x.x...
OH: ..............x.
AC: ................
```

#### 🟡 BRK-2  Breakbeat 2 (Pickup Kick)

```pattern
name: Breakbeat 2 (Pickup Kick)
id: BRK-2
genre: breakbeat
bpm: 120-140
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: Step Atlas variation B: extra kick on 14 and a ghost snare on 15 so the end of the bar gets busier
src: SA-BREAK
conf: 🟡
knobs: as BRK-1
note: Busier: kick pickup 14, ghost snare 15.
BD: X.x.......X..x..
SD: ....X..x.x..X.x.
CH: x.x.x.x.x.x.x...
OH: ..............x.
AC: ................
```

#### 🔴 BRK-3  Breakbeat Fill (Ghost-Snare Run)

```pattern
name: Breakbeat Fill (Ghost-Snare Run)
id: BRK-3
genre: breakbeat
bpm: 120-140
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: snare/clap roll on the last beat with rising velocity (Step Atlas fill); ghosts mirror the break
src: SA-BREAK, ATK-ROLLS
conf: 🔴
knobs: SD SNAPPY up
note: Kick on 1 and 3 only; snares 5, 8, 10 then 12-16 in a ramp.
BD: X.x.............
SD: ....X..x.x.xxXXX
CH: x.x.x.x.x.......
AC: ................
```

### 🟡 Jungle (3)

Sources: SA-JUNGLE, AMEN, DNBACAD, VEENA-DNB.

#### 🟡 JNG-1  Jungle 1 (Amen-style on 909 voices)

```pattern
name: Jungle 1 (Amen-style on 909 voices)
id: JNG-1
genre: jungle
bpm: 160-170
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: Step Atlas jungle (165 BPM, 54 %): kick 1/3/11/12, snare 5/13 with ghosts 8/10/16; amen sources (drumfaster, DnB Academy via search summary) put ride on every 8th and ghosts 8/10/16
src: SA-JUNGLE, AMEN, DNBACAD
conf: 🟡
knobs: SD TUNE high, SNAPPY high, TONE mid; RD DECAY short; BD DECAY short
note: Not a copy of the Amen break (that is a recording): the 909 voices follow its published grid. Main snares accented, ghosts normal.
BD: X.X.......XX....
SD: ....X..x.x..X..x
RD: x.x.x.x.x.x.x.x.
AC: ................
```

#### 🟡 JNG-2  Jungle 2 (Late Kick + Snare Pickups)

```pattern
name: Jungle 2 (Late Kick + Snare Pickups)
id: JNG-2
genre: jungle
bpm: 160-170
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: Step Atlas variation B: kick moves to 14 and two quick snares at the end lead into the next bar; steps for the pickup snares are ours
src: SA-JUNGLE
conf: 🟡
knobs: as JNG-1
note: Busier variation: kick 1/3/14, ghost snares 7/8/10/15/16.
BD: X.X..........X..
SD: ....X.xx.x..X.xx
RD: x.x.x.x.x.x.x.x.
AC: ................
```

#### 🟡 JNG-3  Jungle Fill (Snare Roll)

```pattern
name: Jungle Fill (Snare Roll)
id: JNG-3
genre: jungle
bpm: 160-170
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Step Atlas fill and Veena drop fill: snare/clap roll across the last beat with rising velocity, kick drops out; Veena 'climbing 50 to 127'
src: SA-JUNGLE, VEENA-DNB
conf: 🟡
knobs: SD SNAPPY up
note: Kick on 1 and 3, snare roll 9-16 ramp (normal then accented); crash on the next bar's 1 is not in the pattern.
BD: X.X.............
SD: ....X...xxxxXXXX
AC: ................
```

### 🟡 Drum and bass (5)

Sources: VEENA-DNB, SA-DNB, NNAUD, ATK-ROLLS.

#### 🟡 DNB-1  Drum & Bass 1 (Two-Step)

```pattern
name: Drum & Bass 1 (Two-Step)
id: DNB-1
genre: dnb
bpm: 170-176
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: kick 1 and 11, snare 5 and 13, 8th hats; Veena two-step (hats ~85 on the off-beats), Step Atlas dnb (172 BPM), nnaud DnB two-step (172 BPM)
src: VEENA-DNB, SA-DNB, NNAUD
conf: 🟡
knobs: BD DECAY short, TUNE low; SD SNAPPY high; CH DECAY short
note: The skeleton of every DnB pattern; 909 voices are the 'electronic' layer under a break.
BD: X.........X.....
SD: ....X.......X...
CH: x.x.x.x.x.x.x.x.
AC: ................
```

#### 🟡 DNB-2  Drum & Bass 2 (Full Roller)

```pattern
name: Drum & Bass 2 (Full Roller)
id: DNB-2
genre: dnb
bpm: 170-176
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Veena full roller: kick 1/11, snare 5/13, 8th hats (off-beat hats louder), ghost snares on 8/10/16 at velocity ~30-50
src: VEENA-DNB, SA-DNB
conf: 🟡
knobs: SD SNAPPY medium; CH DECAY short
note: Ghost snares are the normal level, backbeats accented; hats off-beats accented.
BD: X.........X.....
SD: ....X..x.x..X..x
CH: x.X.x.X.x.X.x.X.
AC: ................
```

#### 🟡 DNB-3  Drum & Bass 3 (Stepper)

```pattern
name: Drum & Bass 3 (Stepper)
id: DNB-3
genre: dnb
bpm: 170-176
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Veena stepper: kick 1/8/11, snare 5/13, sparse hats
src: VEENA-DNB
conf: 🟡
knobs: BD DECAY short
note: Extra kick on 8 gives the 'stepper' lilt.
BD: X......X..X.....
SD: ....X.......X...
CH: ..x...x...x...x.
AC: ................
```

#### 🟡 DNB-4  Drum & Bass 4 (Half-time)

```pattern
name: Drum & Bass 4 (Half-time)
id: DNB-4
genre: dnb
bpm: 170-176
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Veena half-time: kick 1/12, snare 9 only, 16th hats; feels like 85-87 BPM
src: VEENA-DNB, NNAUD
conf: 🟡
knobs: BD DECAY longer; SD TONE low
note: Half-time feel at DnB tempo.
BD: X..........X....
SD: ........X.......
CH: xxxxxxxxxxxxxxxx
AC: ................
```

#### 🟡 DNB-5  Drum & Bass Drop Fill

```pattern
name: Drum & Bass Drop Fill
id: DNB-5
genre: dnb
bpm: 170-176
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Veena drop fill: 'all 16 steps, climbing 50 to 127' snare, no kick; crash on step 1 of the next bar
src: VEENA-DNB, ATK-ROLLS
conf: 🟡
knobs: SD SNAPPY up; SD TUNE rise via automation
note: 16th snares: first eight normal, last eight accented; Total Accent on 13-16 is the 909's closest thing to the velocity ramp.
SD: xxxxxxxxXXXXXXXX
AC: ............AAAA
```

### 🟡 Hip-hop / new jack swing (4)

Sources: LUM-HIPHOP, NNAUD, SWEETWATER-NJS, WIKI-NJS.

#### 🟡 HIP-1  Boom Bap 1

```pattern
name: Boom Bap 1
id: HIP-1
genre: hiphop-njs
bpm: 85-95
scale: 16
length: 16
shuffle: 1
flam: 0
ref: constructed
basis: Lumbeat boom bap (90 BPM, 56 % on the hats): kick 1/8/11, snare 5/13, 8th closed hats; nnaud boom bap (85-95 BPM, 55-60 %) agrees
src: LUM-HIPHOP, NNAUD
conf: 🟡
knobs: SD TUNE low, TONE low (fat snare); BD DECAY medium; CH DECAY short
note: Rarely a 909 record: the 909 supplies the snare/kick/hat sounds. Hats are on odd steps so shuffle 1 does not move them; it only matters if you add even-step ghosts.
BD: X......x..X.....
SD: ....X.......X...
CH: x.x.x.x.x.x.x.x.
AC: ................
```

#### 🟡 HIP-2  Boom Bap 2 (Ghost Snare)

```pattern
name: Boom Bap 2 (Ghost Snare)
id: HIP-2
genre: hiphop-njs
bpm: 70-95
scale: 16
length: 16
shuffle: 2
flam: 0
ref: constructed
basis: nnaud lo-fi/boom-bap grids: kick 1/4/11, snare 5/13 with a ghost on 16; swing 55-60 %
src: NNAUD, LUM-HIPHOP
conf: 🟡
knobs: SD TONE low; CH DECAY short
note: Busier: ghost snare on 16 and even-step hats feel the swing.
BD: X..x......X.....
SD: ....X.......X..x
RS: .......x........
CH: x.x.x.x.x.x.x.x.
AC: ................
```

#### 🔴 HIP-3  New Jack Swing 1

```pattern
name: New Jack Swing 1
id: HIP-3
genre: hiphop-njs
bpm: 100-115
scale: 16
length: 16
shuffle: 4
flam: 0
ref: constructed
basis: NJS = loud backbeat snare on 2/4, ghost kicks after the main kick, 16th hats on a triplet-style swing (Sweetwater/Melodigging/Wikipedia via search summary; Teddy Riley's documented machine was the Korg DDD-1, not the 909). Constructed with 909 voices
src: SWEETWATER-NJS, WIKI-NJS
conf: 🔴
knobs: SD TUNE mid, TONE high, SNAPPY high; CP layered; CH DECAY short
note: Shuffle 4 (66.7 %) approximates 16th-note triplets; the 16T scale (below, HIP-4) is the literal triplet grid.
BD: X..x......x..x..
SD: ....X.......X...
CP: ....x.......x...
CH: xxxxxxxxxxxxxxxx
AC: ................
```

#### 🔴 HIP-4  New Jack Swing Fill (Repeated Snares)

```pattern
name: New Jack Swing Fill (Repeated Snares)
id: HIP-4
genre: hiphop-njs
bpm: 100-115
scale: 16
length: 16
shuffle: 4
flam: 0
ref: constructed
basis: NJS 'characteristic fill of repeated snare hits, often in the 4th bar' (note.com walkthrough via search summary)
src: SWEETWATER-NJS
conf: 🔴
knobs: SD SNAPPY up
note: Snare 13-16 with accent on the last; swung.
BD: X..x......x.....
SD: ....X.......xxxX
CP: ....x...........
CH: xxxxxxxxxxxx....
AC: ................
```

## B7. Fills, rolls and build-ups (32nd and triplet scales)

### 🟡 Fills, rolls, build-ups (14)

Sources: ATK-ROLLS, MRROLL, QUAD, BARDET, ATK-BEG, LUM-ELECTRO, SA-GABBER, BKTRANCE, VEENA-TRANCE, VEENA-UKG.

#### 🟡 FIL-1  Snare Roll 16ths, Accent Step-up (1 bar)

```pattern
name: Snare Roll 16ths, Accent Step-up (1 bar)
id: FIL-1
genre: fills
bpm: 100-180
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: Attack '10 Snare Rolls' rolls 1-3 and MusicRadar snare build-up (16th snares, velocity ramp from soft to full); the 909 has only normal/accent plus Total Accent, so the ramp is a two-step staircase
src: ATK-ROLLS, MRROLL
conf: 🟡
knobs: SD DECAY up, SNAPPY up; a per-step velocity ramp (Extended mode) is the faithful version
note: Eight normal hits then eight accented, Total Accent on the last four.
SD: xxxxxxxxXXXXXXXX
AC: ............AAAA
```

#### 🟡 FIL-2  Speed-Up Roll 4-4-8 (2 bars, 16th scale)

```pattern
name: Speed-Up Roll 4-4-8 (2 bars, 16th scale)
id: FIL-2
genre: fills
bpm: 100-180
scale: 16
length: 32
chain: 2
shuffle: 0
flam: 0
ref: constructed
basis: Attack '10 Snare Rolls' roll 9 'Speed Up Roll': four quarter notes, four eighth notes, eight 16th notes; tempo constant, density rises
src: ATK-ROLLS
conf: 🟡
knobs: SD SNAPPY up through the roll
note: Two chained hardware patterns on the 16th scale: bar 1 quarters, bar 2 eighths then sixteenths (accented).
SD: x...x...x...x... x.x.x.x.XXXXXXXX
AC: ................ ................
```

#### 🟡 FIL-3  Snare Roll 8th>16th>32nd (1 bar, 32nd scale)

```pattern
name: Snare Roll 8th>16th>32nd (1 bar, 32nd scale)
id: FIL-3
genre: fills
bpm: 100-180
scale: 32
length: 32
chain: 2
shuffle: 0
flam: 0
ref: constructed
basis: Quadrophone snare rolls (search/fetch summary): four eighths, four sixteenths, eight 32nds with rising velocity; on the 32nd scale a bar is 32 steps
src: QUAD, ATK-ROLLS
conf: 🟡
knobs: SD SNAPPY up; keep BD out for the bar
note: Shuffle must be 0 for a clean roll. Two chained hardware patterns.
SD: x...x...x...x... x.x.x.x.XXXXXXXX
AC: ................ ................
```

#### 🔴 FIL-4  32nd Snare Roll, Accent Ramp (last half-bar)

```pattern
name: 32nd Snare Roll, Accent Ramp (last half-bar)
id: FIL-4
genre: fills
bpm: 110-180
scale: 32
length: 32
chain: 2
shuffle: 0
flam: 0
ref: constructed
basis: MusicRadar/Attack build-up logic (rate doubles, velocity rises) on the 32nd scale; first half is a plain 4x4 so it can drop in as a one-bar fill
src: MRROLL, ATK-ROLLS
conf: 🔴
knobs: SD DECAY up; SD TUNE automated up outside
note: Beats 1-2 kick+clap, beats 3-4 snare in 32nds (steps 17-32): normal 17-24, accented 25-32, Total Accent 29-32.
BD: X.......X....... ................
SD: ................ xxxxxxxxXXXXXXXX
CP: ........x....... ................
AC: ................ ............AAAA
```

#### 🔴 FIL-5  Triplet Snare Roll (8th-triplet scale, 1 bar)

```pattern
name: Triplet Snare Roll (8th-triplet scale, 1 bar)
id: FIL-5
genre: fills
bpm: 100-180
scale: 8t
length: 12
shuffle: 0
flam: 0
ref: constructed
basis: Triplet (8th-triplet scale, 12 steps = 4 beats) staircase roll; roll patterns in Attack/Quadrophone are in even note values, the triplet form is our adaptation for the 909's 8T scale
src: ATK-ROLLS
conf: 🔴
knobs: SD SNAPPY up
note: Kick on 1, clap on beat 2, snare triplets across beats 3-4, accent on the last three.
BD: X..X........
SD: ......xxxXXX
CP: ...x........
AC: ............
```

#### 🔴 FIL-6  16th-Triplet Roll (16T scale, 1 bar = 24 steps)

```pattern
name: 16th-Triplet Roll (16T scale, 1 bar = 24 steps)
id: FIL-6
genre: fills
bpm: 100-160
scale: 16t
length: 24
chain: 2
shuffle: 0
flam: 0
ref: constructed
basis: 16th-triplet scale has 6 steps per beat, so one bar needs two chained 12-step patterns; roll in the last two beats, staircase accent
src: ATK-ROLLS
conf: 🔴
knobs: SD SNAPPY up
note: Kick on 1 and 7, clap on 7 (beat 2), snare sextuplets over beats 3-4 (steps 13-24).
BD: X.....X......... ........
SD: ............xxxx xxXXXXXX
CP: ......x......... ........
AC: ................ ........
```

#### 🔴 FIL-7  Tom Run Descending (16th)

```pattern
name: Tom Run Descending (16th)
id: FIL-7
genre: fills
bpm: 100-160
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: shape after Bardet Disco Break:5 (snare 9-11, mid tom 12-13, low tom 14-16) on the three 909 toms
src: BARDET
conf: 🔴
knobs: TOM TUNE spread high/mid/low; TOM DECAY short
note: Hi tom 9-11, mid tom 12-13, low tom 14-16 (accent on 14).
BD: X...X...........
LT: .............Xxx
MT: ...........xx...
HT: ........xxx.....
CP: ....x...........
AC: ................
```

#### 🔴 FIL-8  Tom Run Ascending (Climb)

```pattern
name: Tom Run Ascending (Climb)
id: FIL-8
genre: fills
bpm: 100-160
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: reverse of FIL-7: low to high toms rising to the accented hi tom
src: ATK-BEG
conf: 🔴
knobs: TOM TUNE spread low/mid/high
note: Low tom 9-11, mid tom 12-13, hi tom 14-16, accent at the end.
BD: X...X...........
LT: ........xxx.....
MT: ...........xx...
HT: .............xxX
CP: ....x...........
AC: ................
```

#### 🔴 FIL-9  Triplet Tom Run (8th-triplet scale)

```pattern
name: Triplet Tom Run (8th-triplet scale)
id: FIL-9
genre: fills
bpm: 100-140
scale: 8t
length: 12
shuffle: 0
flam: 0
ref: constructed
basis: three-tom triplet run (hand-drummed feel) written on the 8T scale; tom-run idea from Lumbeat electro and Bardet
src: LUM-ELECTRO, BARDET
conf: 🔴
knobs: TOM TUNE spread; TOM DECAY short
note: Hi tom 7-9, mid tom 10-11, low tom 12 (accented).
BD: X..X........
LT: ...........X
MT: .........xx.
HT: ......xxx...
CP: ...x........
AC: ............
```

#### 🔴 FIL-10  Tom Cascade 32nds (1 bar, 32nd scale)

```pattern
name: Tom Cascade 32nds (1 bar, 32nd scale)
id: FIL-10
genre: fills
bpm: 100-150
scale: 32
length: 32
chain: 2
shuffle: 0
flam: 0
ref: constructed
basis: 32nd-scale cascade: four hits per tom over the second half of the bar
src: ATK-BEG
conf: 🔴
knobs: TOM DECAY short
note: Hi tom 17-20, mid tom 21-24, low tom 25-32 with the last four accented.
BD: X.......X....... ................
LT: ................ ........xxxxXXXX
MT: ................ ....xxxx........
HT: ................ xxxx............
CP: ........x....... ................
AC: ................ ................
```

#### 🔴 FIL-11  Flam Snare Fill

```pattern
name: Flam Snare Fill
id: FIL-11
genre: fills
bpm: 100-140
scale: 16
length: 16
shuffle: 0
flam: 4
ref: constructed
basis: Attack beginner's guide: 909 variation D uses snare flams on steps 8, 9, 10, 12 (type not stated); here on the last beat. 909 flam is per-pattern interval (flam 1-8 = keys 9-16)
src: ATK-BEG
conf: 🔴
knobs: SD TONE low; flam interval 4 (about key 12)
note: Flam = grace note + main hit; written on snare only; the last flam is accented (F).
BD: X...X...X.......
SD: ..........f.f.fF
CP: ....x...........
AC: ................
```

#### 🔴 FIL-12  Kick Roll (16ths, hard dance)

```pattern
name: Kick Roll (16ths, hard dance)
id: FIL-12
genre: fills
bpm: 140-190
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: kick on the last beat in 16ths with accent on the last (gabber/hard-trance convention; Step Atlas gabber variation B has a double kick)
src: SA-GABBER
conf: 🔴
knobs: BD DECAY short
note: Kick 1/5/9 then four 16ths; Total Accent on 16.
BD: X...X...X...xxxX
CP: ....x...........
AC: ...............A
```

#### 🔴 FIL-13  Clap Roll Break (Kick Out)

```pattern
name: Clap Roll Break (Kick Out)
id: FIL-13
genre: fills
bpm: 118-140
scale: 16
length: 16
shuffle: 0
flam: 0
ref: constructed
basis: kick-less break bar with accelerating claps and a crash on beat 1 (build-up convention: Veena/Beatkey 'pull the kick before the drop')
src: BKTRANCE, VEENA-TRANCE
conf: 🔴
knobs: CP DECAY medium; CR TUNE mid
note: Claps 9, 11, 13-16 (eighths into sixteenths), crash on 1.
CP: ....x...x.x.xxxx
CR: x...............
AC: ................
```

#### 🔴 FIL-14  Rim/Open-hat Stutter Turn

```pattern
name: Rim/Open-hat Stutter Turn
id: FIL-14
genre: fills
bpm: 118-135
scale: 16
length: 16
shuffle: 2
flam: 0
ref: constructed
basis: open-hat turn on 15 with a step-16 rim answer (Veena UKG 'open-hat turn'), extended to a rim 16th stutter
src: VEENA-UKG
conf: 🔴
knobs: RS LEVEL up; OH DECAY short
note: Rims 13-16, open hat 15, kick drops at 9.
BD: X...X...X.......
RS: ............xx.x
CP: ....x...........
OH: ..............x.
AC: ................
```


## B-sources. Source IDs

The grade is the grade of the source type, not of any one pattern. "search summary only" means the page could not be fetched in full and only a search-result excerpt was used; patterns that depend on such a source cite a second source or are marked 🔴. Step Atlas and Lumbeat are generic pattern sites that appear auto-generated and are weak sources; they were never the only source for a pattern marked 🟡. Two named records used for "in the style of" labels (Energy Flash, The Bells) have no published step grids anywhere that was found.

| ID | Grade | Source | URL | How obtained | Patterns citing |
|---|---|---|---|---|---|
| OM909 | 🟢 | Roland TR-909 Owner's Manual (scan, p.9 Step Write example) | https://archive.org/details/synthmanual-roland-tr-909-owners-manual | fetched, page image read | 1 |
| BARDET | 🟢 | Rene-Pierre Bardet, 260 Drum Machine Patterns (1987), Disco section | https://archive.org/details/260DrumMachinePatterns | fetched, grids read from the page scans | 6 |
| AUL | 🟡 | Aulart, Create a Detroit techno pattern with the TR-909 | https://www.aulart.com/blog/create-a-detroit-techno-pattern-with-the-tr-909/ | fetched | 1 |
| ATK-ROLLS | 🟡 | Attack Magazine, 10 Snare Rolls for the Drop | https://www.attackmagazine.com/technique/tutorials/10-snare-rolls-for-the-drop/ | fetched | 21 |
| ATK-BEG | 🟡 | Attack Magazine, Beginner's Guide to the TR-909 | https://www.attackmagazine.com/technique/tutorials/the-beginners-guide-to-the-tr-909/ | fetched | 3 |
| ATK-JACKIN | 🟡 | Attack, Beat Dissected: Simple Jackin' House (60-65 % swing) | https://www.attackmagazine.com/technique/beat-dissected/simple-jackin-house/ | fetched | 3 |
| ATK-ROLLING | 🔴 | Attack, Beat Dissected: Rolling Deep House (tom on steps 3/9/11) | https://www.attackmagazine.com/technique/beat-dissected/rolling-deep-house/ | search summary only | 1 |
| ATK-GSHUF | 🟡 | Attack, Beat Dissected: Garage Shuffle (120-125 BPM) | https://www.attackmagazine.com/technique/beat-dissected/garage-shuffle/ | fetched; grid is an image, read from text | 2 |
| ATK-UKG | 🟡 | Attack, Beat Dissected: UK Garage (124-132 BPM, rim shots, no 909) | https://www.attackmagazine.com/technique/beat-dissected/uk-garage/ | fetched | 1 |
| ATK-PIRATE | 🟡 | Attack, Syncopated 2-step grooves like Pirate (93 BPM, 50 %) | https://www.attackmagazine.com/technique/beat-dissected/create-syncopated-2-step-grooves-like-a-pirate/ | fetched | 1 |
| ATK-DAFUNK | 🟡 | Attack, Deconstructed: Daft Punk, Da Funk | https://www.attackmagazine.com/technique/deconstructed/daft-punk-da-funk/ | fetched | 2 |
| ATK-NAUGHTY | 🟡 | Attack, Beat Dissected: Naughty Tech-House | https://www.attackmagazine.com/technique/beat-dissected/naughty-tech-house/ | fetched | 1 |
| ATK-MINHOUSE | 🟡 | Attack, Beat Dissected: Minimal House | https://www.attackmagazine.com/technique/beat-dissected/minimal-house/ | fetched | 1 |
| ATK-UR | 🟡 | Attack, Beat Dissected: Underground Resistance, The Final Frontier | https://www.attackmagazine.com/technique/beat-dissected/underground-resistance-the-final-frontier/ | fetched | 3 |
| ATK-IND | 🟡 | Attack, Beat Dissected: Industrial Techno | https://www.attackmagazine.com/technique/beat-dissected/industrial-techno/ | fetched | 1 |
| ATK-BERLIN | 🟡 | Attack, Beat Dissected: Dark Berlin Techno | https://www.attackmagazine.com/technique/beat-dissected/dark-berlin-techno/ | fetched | 2 |
| ATK-CLARKE | 🔴 | Attack, How to Program Techno Like Dave Clarke | https://www.attackmagazine.com/technique/beat-dissected/how-to-program-techno-like-dave-clarke/ | listing entry only | 1 |
| ATK-DUBTECH | 🟡 | Attack, Beat Dissected: Basic Channel-style Dub Techno | https://www.attackmagazine.com/technique/beat-dissected/basic-channel-style-dub-techno/ | fetched | 2 |
| ATK-EFLASH | 🟡 | Attack, Deconstructed: Joey Beltram, Energy Flash | https://www.attackmagazine.com/technique/deconstructed/joey-beltram-energy-flash/ | fetched | 1 |
| ATK-BELLS | 🟡 | Attack, Deconstructed: Jeff Mills, The Bells | https://www.attackmagazine.com/technique/deconstructed/jeff-mills-the-bells/ | fetched | 2 |
| ATK-DANA | 🟡 | Attack, Beat Dissected: Dana Montana-inspired Techno (147 BPM) | https://www.attackmagazine.com/technique/beat-dissected/dana-montana-inspired-techno/ | fetched | 2 |
| ATK-BBTECH | 🟡 | Attack, Beat Dissected: Breakbeat Techno | https://www.attackmagazine.com/technique/beat-dissected/breakbeat-techno/ | fetched | 2 |
| ATK-CYBO | 🟡 | Attack, Electro beat inspired by Cybotron, Clear | https://www.attackmagazine.com/technique/beat-dissected/how-to-make-an-electro-beat-inspired-by-cybotrons-clear/ | fetched | 1 |
| ATK-EURO | 🟡 | Attack, High-octane Eurodisco inspired by Captain Hollywood Project | https://www.attackmagazine.com/technique/beat-dissected/high-octane-eurodisco-inspired-by-captain-hollywood-project/ | fetched | 1 |
| ATK-SILENT | 🟡 | Attack, Raw hypnotic techno like Silent Servant | https://www.attackmagazine.com/technique/beat-dissected/create-raw-hypnotic-techno-like-silent-servant/ | fetched | 2 |
| ATK-80S | 🟡 | Attack, Beat Dissected: Early 80s Groove | https://www.attackmagazine.com/technique/beat-dissected/early-80s-groove/ | fetched | 2 |
| ATK-NEWWAVE | 🟡 | Attack, Beat Dissected: New Wave Drums | https://www.attackmagazine.com/technique/beat-dissected/new-wave-drums/ | fetched | 2 |
| SA-CHICAGO | 🟡 | Step Atlas, Chicago house | https://stepatlas.eu/en/house/chicago-house/ | fetched; generic site | 3 |
| SA-DEEP | 🟡 | Step Atlas, deep house | https://stepatlas.eu/en/house/deep-house/ | fetched; generic site | 1 |
| SA-PROGH | 🟡 | Step Atlas, progressive house | https://stepatlas.eu/en/house/progressive-house/ | fetched; generic site | 3 |
| SA-TECH | 🟡 | Step Atlas, tech house | https://stepatlas.eu/en/house/tech-house/ | fetched; generic site | 1 |
| SA-UKG | 🟡 | Step Atlas, UK garage | https://stepatlas.eu/en/breaks/uk-garage/ | fetched; generic site | 2 |
| SA-DETROIT | 🟡 | Step Atlas, Detroit techno | https://stepatlas.eu/en/techno/detroit/ | fetched; generic site | 1 |
| SA-MINIMAL | 🟡 | Step Atlas, minimal techno | https://stepatlas.eu/en/techno/minimal/ | fetched; generic site | 2 |
| SA-HARD | 🟡 | Step Atlas, hard techno | https://stepatlas.eu/en/techno/hard/ | fetched; generic site | 4 |
| SA-DUB | 🟡 | Step Atlas, dub techno | https://stepatlas.eu/en/techno/dub/ | fetched; generic site | 2 |
| SA-ACID | 🟡 | Step Atlas, acid techno | https://stepatlas.eu/en/techno/acid/ | fetched; generic site | 1 |
| SA-UPLIFT | 🟡 | Step Atlas, uplifting trance | https://stepatlas.eu/en/trance/uplifting-trance/ | fetched; generic site | 1 |
| SA-PROGT | 🟡 | Step Atlas, progressive trance | https://stepatlas.eu/en/trance/progressive-trance/ | fetched; generic site | 3 |
| SA-PSY | 🟡 | Step Atlas, psytrance (145 BPM) | https://stepatlas.eu/en/trance/psytrance/ | fetched; generic site | 4 |
| SA-GABBER | 🟡 | Step Atlas, gabber (180 BPM) | https://stepatlas.eu/en/hard/gabber/ | fetched; generic site | 4 |
| SA-HARDSTYLE | 🟡 | Step Atlas, hardstyle (150 BPM) | https://stepatlas.eu/en/hard/hardstyle/ | fetched; generic site | 2 |
| SA-ELECTRO | 🟡 | Step Atlas, electro | https://stepatlas.eu/en/electro/electro/ | fetched; generic site | 1 |
| SA-EBM | 🟡 | Step Atlas, EBM | https://stepatlas.eu/en/electro/ebm/ | fetched; generic site | 4 |
| SA-BREAK | 🟡 | Step Atlas, breakbeat | https://stepatlas.eu/en/breaks/breakbeat/ | fetched; generic site | 3 |
| SA-JUNGLE | 🟡 | Step Atlas, jungle (165 BPM, 54 %) | https://stepatlas.eu/en/breaks/jungle/ | fetched; generic site | 6 |
| SA-DNB | 🟡 | Step Atlas, drum and bass | https://stepatlas.eu/en/breaks/dnb/ | fetched; generic site | 2 |
| MR4 | 🟡 | MusicRadar, How to program 6 different four-to-the-floor grooves | https://www.musicradar.com/how-to/how-to-program-6-different-four-to-the-floor-grooves | fetched | 9 |
| MRROLL | 🟡 | MusicRadar, How to create the ultimate snare roll build-up | https://www.musicradar.com/how-to/how-to-create-the-ultimate-snare-roll-build-up | fetched | 5 |
| MRMILLS | 🟡 | MusicRadar, Program Jeff Mills-style 909 drums (137 BPM) | https://www.musicradar.com/how-to/program-jeff-mills-style-909-drums-1 | fetched | 3 |
| LUM-HOUSE | 🟡 | Lumbeat, house drum patterns | https://lumbeat.com/drum-machine/genres/house/ | fetched; generic site | 6 |
| LUM-DISCO | 🟡 | Lumbeat, disco-house patterns | https://lumbeat.com/drum-machine/patterns/disco-house/ | fetched; generic site | 4 |
| LUM-TECHNO | 🟡 | Lumbeat, techno patterns | https://lumbeat.com/drum-machine/patterns/techno/ | fetched; generic site | 2 |
| LUM-ELECTRO | 🟡 | Lumbeat, electro / Miami bass patterns | https://lumbeat.com/drum-machine/patterns/electro-miami-bass/ | fetched; generic site | 5 |
| LUM-ELECTROG | 🟡 | Lumbeat, electro genre page (118 BPM) | https://lumbeat.com/drum-machine/genres/electro/ | fetched; generic site | 1 |
| LUM-HIPHOP | 🟡 | Lumbeat, hip-hop (boom bap 90 BPM) | https://lumbeat.com/drum-machine/genres/hip-hop/ | fetched; generic site | 2 |
| NNAUD | 🟡 | nnaud.io, Learn: drum patterns | https://www.nnaud.io/learn/drum-patterns | fetched; generic site | 9 |
| VEENA-UKG | 🟡 | Veena, UK garage drum pattern | https://www.veena.studio/make/uk-garage-drum-pattern | fetched; generic site | 5 |
| VEENA-TECHNO | 🟡 | Veena, techno drum pattern | https://veena.studio/make/techno-drum-pattern | fetched; generic site | 3 |
| VEENA-TRANCE | 🟡 | Veena, trance | https://www.veena.studio/make/trance-music | fetched; generic site | 8 |
| VEENA-DNB | 🟡 | Veena, drum and bass drum pattern | https://veena.studio/make/drum-and-bass-drum-pattern | fetched; generic site | 6 |
| BKS | 🟡 | Breakbeat Sample Packs, Techno drum patterns | https://blog.breakbeatsamplepacks.com/blog/techno-drum-patterns | fetched | 4 |
| STBR | 🟡 | Studio Brootle, Techno drum patterns and programming tips | https://www.studiobrootle.com/techno-drum-patterns-and-drum-programming-tips/ | fetched | 3 |
| STBR-DUB | 🟡 | Studio Brootle, Dub techno production | https://www.studiobrootle.com/dub-techno-production/ | fetched | 2 |
| MYLOOPS-DEEP | 🟡 | MyLoops, Programming deep house drums and groove | https://www.myloops.net/programming-deep-house-drums-and-groove | fetched | 3 |
| MYLOOPS-PSY | 🟡 | MyLoops, How to make a psytrance rolling bassline | https://www.myloops.net/how-to-make-a-psytrance-rolling-bassline | fetched | 1 |
| LANDR | 🟡 | LANDR, Drum programming | https://blog.landr.com/drum-programming/ | fetched | 2 |
| NI-ACID | 🔴 | Native Instruments blog, Acid house | https://blog.native-instruments.com/acid-house/ | search summary only | 2 |
| NI-HS | 🔴 | Native Instruments blog, Hardstyle | https://blog.native-instruments.com/hardstyle-music/ | search summary only | 3 |
| BPMTAP-HS | 🔴 | bpm-tap.com, Hardstyle | https://bpm-tap.com/en/genres/hardstyle/ | search summary only | 1 |
| BKTRANCE | 🟡 | Beatkey, How to make trance music | https://beatkey.app/how-to-make-trance-music | fetched | 7 |
| BEATKEY-GABBER | 🔴 | Beatkey, How to make gabber music (and note.com/soundwitches, search summary) | https://beatkey.app/how-to-make-gabber-music | search summary only | 1 |
| AMEN | 🟡 | DrumFaster, Amen break | https://drumfaster.com/play/classics/amen-break/ | fetched | 2 |
| DNBACAD | 🔴 | DnB Academy, drum and bass drum patterns | https://app.dnbacademy.net/learn/drum-and-bass-drum-patterns | search summary only | 1 |
| HHELEC | 🔴 | Hip Hop Electronic, Cybotron Clear (1-7-11-14) | https://www.hiphopelectronic.com/no-daw-its-old-school-bangers/electro-songs-cybotron-clear | search summary only | 1 |
| ROL-EFLASH | 🟡 | Roland Articles, Energy Flash (Joey Beltram) | https://articles.roland.com/energy-flash-joey-beltram/ | fetched | 1 |
| MELODIGGING-HG | 🔴 | Melodigging, hardgroove techno (and a GitHub drum-generator spec whose URL was not retained) | https://www.melodigging.com/genre/hardgroove-techno | search summary only | 1 |
| WIKI-HINRG | 🔴 | Wikipedia, Hi-NRG | https://en.wikipedia.org/wiki/Hi-NRG | search summary only | 1 |
| WIKI-NJS | 🔴 | Wikipedia, New jack swing | https://en.wikipedia.org/wiki/New_jack_swing | search summary only | 1 |
| SWEETWATER-NJS | 🔴 | Sweetwater inSync, Recreating 80s new jack swing in the box | https://www.sweetwater.com/insync/recreating-80s-new-jack-swing-in-the-box/ | search summary only | 2 |
| NEWBEAT-WIKI | 🔴 | Wikipedia, New beat | https://en.wikipedia.org/wiki/New_beat | search summary only | 2 |
| NEWBEAT-GS | 🔴 | Gearspace thread on new beat (URL not retained; Gearspace was not fetchable) | n/a | search summary only | 1 |
| QUAD | 🟡 | Quadrophone, Snare rolls | https://quadrophone.com/drums/snare-rolls/ | fetched | 1 |

Other pages consulted for Part A and report context, not cited by any pattern: https://d16.pl/pub/manuals/Drumazon%202-manual-gb.pdf, https://archive.org/details/d16_Drumazon_owners_manual, https://synthanatomy.com/2023/09/d16-group-drumazon-2-major-update-for-the-popular-tr-909-emulation.html, https://www.musicradar.com/reviews/d16-drumazon-2-review, https://cdm.link/d16-drumazon-2-909-review/, https://static.roland.com/assets/media/pdf/TR-909_Software_Rhythm_Composer_eng04_W.pdf.



# Part C. Recommendations

## C1. Organising the factory bank

1. Keep two layers. The **library** holds all 116 patterns with Group and Tag filters (genre, role, scale, tempo band, confidence), as the Drumazon 2 preset browser does. The **slots** hold a curated, hardware-sized 96 that the user can play without opening a browser.
2. In the slots, group by genre and put each genre's basic, busier variation and fill next to each other, in that order, so that three adjacent slots are one musical idea and a fill is always one slot to the right of its groove. Four genres fill one bank of twelve.
3. Order the genres from the most familiar house/techno sounds outward, because the first bank is what every new user sees. Banks are laid out below. Genres with more than three patterns contribute their best basic, variation and fill; the rest stay in the library.
4. Long fills use the chain: the 32nd-scale fills (FIL-3, FIL-4, FIL-10, MIN-3) are 32 steps and chain as two 16-step hardware patterns; the triplet fills use 12 or 24 steps. Put one of each scale type (16, 32, 8t, 16t, flam) in the utility group of the last bank so the scale feature is demonstrated by factory content.
5. Mark confidence in the browser (the three markers) and show `ref` and `basis` in a tooltip, so users know what is a transcription (four patterns) and what is a convention.

Proposed slot map ("Starter 96"):

| Bank | Slots | Content (basic, variation, fill) |
|---|---|---|
| A | 1-12 | Chicago house: CHI-1, CHI-2, CHI-3; Deep house: DEP-1, DEP-2, DEP-3; Acid house: ACH-1, ACH-2, ACH-3; US garage: USG-1, USG-2, USG-3 |
| B | 13-24 | UK garage / 2-step: UKG-1, UKG-2, UKG-4; French house / filter: FRH-1, FRH-2, FRH-3; Tech house: TEC-1, TEC-2, TEC-3; Progressive house: PRG-1, PRG-2, PRG-3 |
| C | 25-36 | Detroit techno: DET-1, DET-2, DET-3; Minimal techno: MIN-1, MIN-2, MIN-3; Hard / industrial techno: HRD-1, HRD-2, HRD-3; Berlin techno: BER-1, BER-2, BER-3 |
| D | 37-48 | Dub techno: DUB-1, DUB-2, DUB-3; Acid techno: ACT-1, ACT-2, ACT-3; Hardgroove: HGV-1, HGV-2, HGV-4; Classic trance: TRN-1, TRN-2, TRN-3 |
| E | 49-60 | Progressive trance: PRT-1, PRT-2, PRT-3; Psytrance: PSY-1, PSY-2, PSY-3; Hard trance: HDT-1, HDT-2, HDT-3; Gabber: GAB-1, GAB-2, GAB-3 |
| F | 61-72 | Hardstyle: HST-1, HST-2, HST-3; Rave / breakbeat hardcore: RAV-1, RAV-2, RAV-3; Electro: ELC-1, ELC-2, ELC-5; Italo / Hi-NRG / disco: ITA-1, ITA-2, ITA-4 |
| G | 73-84 | EBM / new beat: EBM-1, EBM-2, EBM-3; Synth-pop: SYP-1, SYP-2, SYP-3; Breakbeat: BRK-1, BRK-2, BRK-3; Jungle: JNG-1, JNG-2, JNG-3 |
| H | 85-96 | Drum and bass: DNB-1, DNB-2, DNB-5; Hip-hop / new jack swing: HIP-1, HIP-3, HIP-4; Utility: MAN-1, FIL-1, FIL-3, FIL-5, FIL-6, FIL-11 |

Slot count check: 30 genres x 3 = 90, plus 6 utility = 96. Bank H holds the last two genres plus the utility set.

## C2. Default first-load pattern

Recommendation: **DET-1**, Detroit Techno 1 (909-native, Aulart), in slot A1.

- Its source is a tutorial written on the 909 itself (Aulart), the only genre pattern here with that provenance: kick accented, clap on 2 and 4, open hat off-beat, closed hat on the "e/a" steps with accents, and Total Accent on the beats. It therefore demonstrates both accent mechanisms, the shared hat voice and shuffle in one bar.
- It is musically neutral and at a tempo (120-130 BPM) that works in any DAW.
- It sounds like "a 909" within one bar and is not a genre cliche that a user dislikes.

Second choice: CHI-1 (Chicago house, plain four-on-the-floor with clap and off-beat open hat), the most widely recognised 909 groove and the easiest to read. Put MAN-1 (Owner's Manual example) in the utility group as the "authentic hardware" demo; it is the only pattern with a printed manual source. Whatever is chosen, load it with the kit's default preset, not with a pattern-specific kit, so that the first sound the user hears is the neutral 909 kit.

## C3. Which kit tweaks belong with patterns and which with sound presets

Principle: a pattern describes what is played; a sound preset describes how the kit sounds. Loading a pattern must never silently change the kit, because users audition patterns on their own kit and expect it to stay.

Belongs to the **pattern** (stored in the pattern, applied on load):
- scale, length, shuffle, flam interval, chain;
- the Normal and Accent levels and the Total Accent boost (Drumazon 2 stores these per pattern; on the hardware the Total Accent level is a knob, so this is an Extended feature and should be marked as such);
- tempo as a hint only.

Belongs to the **sound preset** (kit file, 128 slots as in Drumazon 1):
- BD tune, decay, attack, level; SD tone, tune, snappy; tom tunes and decays; hat decays; clap and rim levels; crash/ride tune; effects and mixing.

Middle ground: `kitHint` / `knobs`. Every pattern in Part B has a `knobs` line (for example "CH DECAY short; OH DECAY set so it closes before the next kick"). Store it as an advisory hint, displayed beside the pattern with an "apply to kit" button and a "save as preset" option. It must not apply automatically. Two hints are structural and deserve a warning rather than a hint, because the pattern relies on them: (1) open-hat decay in patterns where a CH deliberately chokes the OH; (2) tom tunes in the tom runs (FIL-7 to FIL-10, ELC-3, HGV-3), which need low / mid / high separation to sound like a run. Show a "kit mismatch" indicator when the current kit contradicts those two, but do not change the kit.

## C4. Limitations and what could not be found

- No published step grids exist for classic 909 tracks. Energy Flash, The Bells and the Captain Hollywood eurodisco patterns are constructed from published descriptions (Attack, MusicRadar, Roland article) and labelled "in the style of". Several Attack grids are images; only their text was read.
- Primary-source patterns are four: MAN-1 (Owner's Manual p.9) and ITA-1, ITA-4, ITA-5 (Bardet's disco section). Bardet's book predates most of the genres here.
- New beat: no step grid was found; NBT-1 and NBT-2 are constructed from Wikipedia and a Gearspace thread summary (URL not retained, Gearspace not fetchable).
- Psytrance: no genre-specific source for hat and clap placement; the hat and clap grid is taken from Step Atlas psytrance and a generic trance source.
- New jack swing and hip-hop: the 909 was not the defining machine (Teddy Riley's documented machine was the Korg DDD-1). These patterns use 909 voices for the documented conventions only.
- Whether "Move Your Body" used a 707 or 909 is disputed; no pattern depends on it.
- Gearspace and Reddit threads were inaccessible; no forum material is used.
- Step Atlas and Lumbeat look generic and possibly auto-generated; they appear only alongside a better source in patterns marked 🟡.
- Drumazon 2: native pattern file extension not documented; no documented MIDI import; shuffle range not documented; MIDI-CC pattern select claimed on the product page but absent from the manual.
- Fill patterns marked 🔴 are our constructions of conventions from snare-roll tutorials (Attack, MusicRadar, Quadrophone); step choices for percussion layers (rim, tom, conga) are ours.
- Sources marked "search summary only" were not read in full.
