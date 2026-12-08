#!/usr/bin/env python3
"""Generate the C++ factory-pattern table from tools/factory_patterns.txt.

The text file holds the curated bank as fenced ```pattern blocks, in slot
order. This script validates every block and writes
plugin/FactoryPatterns.generated.hpp. Run it from anywhere:

    python3 -I tools/generate_patterns.py

With --check it writes nothing and fails if the header is stale.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

THIS_DIR = Path(__file__).resolve().parent
PROJECT_ROOT = THIS_DIR.parent
SOURCE = THIS_DIR / "factory_patterns.txt"
OUTPUT = PROJECT_ROOT / "plugin" / "FactoryPatterns.generated.hpp"

BANK_COUNT = 4
PATTERNS_PER_BANK = 12
PATTERN_COUNT = BANK_COUNT * PATTERNS_PER_BANK
STEP_COUNT = 16
NAME_MAXIMUM = 22
SHUFFLE_MAXIMUM = 6
FLAM_MAXIMUM = 8
TEMPO_MINIMUM = 60
TEMPO_MAXIMUM = 200

# Row label, lane comment. The order is the lane order of Pattern.hpp.
LANES = (
    ("AC", "ACCENT"),
    ("BD", "BASS DRUM"),
    ("SD", "SNARE DRUM"),
    ("LT", "LOW TOM"),
    ("MT", "MID TOM"),
    ("HT", "HI TOM"),
    ("RS", "RIM SHOT"),
    ("CP", "HAND CLAP"),
    ("CH", "CLOSED HAT"),
    ("OH", "OPEN HAT"),
    ("CR", "CRASH"),
    ("RD", "RIDE"),
)
LANE_LABELS = tuple(label for label, _ in LANES)

# Scale name in the text, C++ constant, highest last step.
SCALES = {
    "16": ("kScale16th", 16),
    "32": ("kScale32nd", 16),
    "8t": ("kScale8thTriplet", 12),
    "16t": ("kScale16thTriplet", 12),
}

STEP_OFF, STEP_NORMAL, STEP_ACCENT, STEP_FLAM = 0, 1, 2, 3
VOICE_SYMBOLS = {".": STEP_OFF, "x": STEP_NORMAL, "X": STEP_ACCENT, "f": STEP_FLAM}
ACCENT_SYMBOLS = {".": STEP_OFF, "A": STEP_ACCENT, "X": STEP_ACCENT}

REQUIRED_FIELDS = ("name", "genre", "bpm", "scale", "length", "shuffle", "flam")
# Fields of the research library that say where a pattern comes from.
IGNORED_FIELDS = ("id", "ref", "basis", "src", "conf", "knobs", "note")

FENCE_OPEN = "```pattern"
FENCE_CLOSE = "```"


class PatternError(Exception):
    pass


def fail(where: str, message: str) -> None:
    raise PatternError(f"{where}: {message}")


def slot_name(index: int) -> str:
    bank = chr(ord("A") + index // PATTERNS_PER_BANK)
    return f"{bank}-{index % PATTERNS_PER_BANK + 1:02d}"


def read_blocks(text: str, file_name: str) -> list[tuple[int, list[tuple[int, str]]]]:
    """Returns (first line number, [(line number, line)]) for each block."""
    blocks = []
    current = None
    start = 0
    for number, raw in enumerate(text.splitlines(), start=1):
        line = raw.rstrip()
        if current is None:
            if line == FENCE_OPEN:
                current = []
                start = number
        elif line == FENCE_CLOSE:
            blocks.append((start, current))
            current = None
        elif line == FENCE_OPEN:
            fail(f"{file_name}:{number}", f"the block of line {start} is not closed")
        else:
            current.append((number, line))
    if current is not None:
        fail(f"{file_name}:{start}", "the block is not closed")
    return blocks


def parse_integer(where: str, field: str, value: str, low: int, high: int) -> int:
    if not (value.isascii() and value.isdigit()):
        fail(where, f"{field} must be a whole number, found '{value}'")
    number = int(value)
    if not low <= number <= high:
        fail(where, f"{field} must be {low} to {high}, found {number}")
    return number


def parse_tempo(where: str, value: str) -> int:
    parts = value.split("-")
    if len(parts) not in (1, 2) or not all(
        part.isascii() and part.isdigit() for part in parts
    ):
        fail(where, f"bpm must be a number or a range like 120-130, found '{value}'")
    low, high = int(parts[0]), int(parts[-1])
    if low > high:
        fail(where, f"bpm range {value} runs backwards")
    tempo = (low + high + 1) // 2  # the middle, with a half rounded up
    if not TEMPO_MINIMUM <= tempo <= TEMPO_MAXIMUM:
        fail(where, f"tempo must be {TEMPO_MINIMUM} to {TEMPO_MAXIMUM}, found {tempo}")
    return tempo


def parse_block(file_name: str, start: int, lines: list[tuple[int, str]]) -> dict:
    fields: dict[str, str] = {}
    rows: dict[str, tuple[int, str]] = {}
    for number, line in lines:
        where = f"{file_name}:{number}"
        if not line.strip():
            continue
        key, separator, value = line.partition(":")
        if not separator:
            fail(where, f"expected 'field: value', found '{line}'")
        value = value.strip()
        if key in LANE_LABELS:
            if key in rows:
                fail(where, f"row {key} appears twice")
            rows[key] = (number, value)
        elif key in REQUIRED_FIELDS or key in IGNORED_FIELDS:
            if key in fields:
                fail(where, f"field '{key}' appears twice")
            fields[key] = value
        elif key == "chain":
            fail(where, "chained patterns (more than 16 steps) are not supported")
        else:
            fail(where, f"unknown field or row '{key}'")

    where = f"{file_name}:{start}"
    for key in REQUIRED_FIELDS:
        if key not in fields:
            fail(where, f"field '{key}' is missing")

    name = fields["name"]
    where = f"{file_name}:{start} ('{name}')"
    if not name:
        fail(where, "name is empty")
    if len(name) > NAME_MAXIMUM:
        fail(where, f"name has {len(name)} characters, the limit is {NAME_MAXIMUM}")
    genre = fields["genre"]
    if not genre:
        fail(where, "genre is empty")
    for field, value in (("name", name), ("genre", genre)):
        if not all(" " <= c <= "~" for c in value):
            fail(where, f"{field} must be printable ASCII, found '{value}'")

    tempo = parse_tempo(where, fields["bpm"])

    if fields["scale"] not in SCALES:
        fail(
            where,
            f"scale must be one of {', '.join(SCALES)}, found '{fields['scale']}'",
        )
    scale_constant, length_maximum = SCALES[fields["scale"]]
    length = parse_integer(where, "length", fields["length"], 1, 10**6)
    if length > length_maximum:
        fail(
            where,
            f"length {length} is above {length_maximum}, "
            f"the limit of scale {fields['scale']}",
        )
    shuffle = parse_integer(where, "shuffle", fields["shuffle"], 0, SHUFFLE_MAXIMUM)
    flam = parse_integer(where, "flam", fields["flam"], 0, FLAM_MAXIMUM)

    if "AC" not in rows:
        fail(where, "the AC row is missing")
    steps = {label: [STEP_OFF] * STEP_COUNT for label in LANE_LABELS}
    for label, (number, row) in rows.items():
        row_where = f"{file_name}:{number} ('{name}', row {label})"
        if len(row) != STEP_COUNT:
            fail(row_where, f"the row has {len(row)} steps, it must have {STEP_COUNT}")
        symbols = ACCENT_SYMBOLS if label == "AC" else VOICE_SYMBOLS
        for index, symbol in enumerate(row):
            if symbol not in symbols:
                hint = ""
                if symbol == "F":
                    hint = " (the pattern model has no accented flam)"
                elif label == "AC":
                    hint = " (the AC row uses only '.' and 'A' or 'X')"
                fail(row_where, f"unknown symbol '{symbol}' on step {index + 1}{hint}")
            # Steps after the last step are not played: write them as off.
            if index < length:
                steps[label][index] = symbols[symbol]
        if label != "AC" and not any(steps[label]):
            fail(row_where, f"the row has no step within the length {length}")

    for index in range(STEP_COUNT):
        if steps["CH"][index] and steps["OH"][index]:
            fail(
                where,
                f"closed and open hat are both on step {index + 1}; they are one voice",
            )
    if not any(any(steps[label]) for label in LANE_LABELS if label != "AC"):
        fail(where, "the pattern has no active step")

    return {
        "name": name,
        "genre": genre,
        "tempo": tempo,
        "scale": scale_constant,
        "length": length,
        "shuffle": shuffle,
        "flam": flam,
        "steps": steps,
    }


def parse(text: str, file_name: str) -> list[dict]:
    patterns = [
        parse_block(file_name, start, lines)
        for start, lines in read_blocks(text, file_name)
    ]
    if len(patterns) != PATTERN_COUNT:
        fail(
            file_name,
            f"found {len(patterns)} patterns, there must be exactly {PATTERN_COUNT}",
        )
    seen: dict[str, int] = {}
    for index, pattern in enumerate(patterns):
        name = pattern["name"]
        if name in seen:
            fail(
                file_name,
                f"name '{name}' is used by {slot_name(seen[name])} "
                f"and {slot_name(index)}",
            )
        seen[name] = index
    return patterns


def c_string(value: str) -> str:
    return '"' + value.replace("\\", "\\\\").replace('"', '\\"') + '"'


def render(patterns: list[dict]) -> str:
    lines = [
        f"// Generated by tools/{Path(__file__).name} from tools/{SOURCE.name}.",
        "// Do not edit by hand.",
        "#pragma once",
        "",
        "#include <array>",
        "",
        '#include "Pattern.hpp"',
        "",
        "namespace nineohnine::plugin {",
        "",
        "// The factory bank: 4 banks (A to D) of 12 patterns. Each entry is name,",
        "// genre, tempo, then the pattern: 12 lanes of 16 steps (0 off, 1 normal,",
        "// 2 accent, 3 flam), scale, last step, shuffle, flam.",
        "inline constexpr std::array<FactoryPattern, kPatternCount> kFactoryPatterns{{",
    ]
    label_width = max(len(comment) for _, comment in LANES)
    for index, pattern in enumerate(patterns):
        lines.append(f"    // {slot_name(index)}")
        lines.append(
            f"    {{{c_string(pattern['name'])}, {c_string(pattern['genre'])}, "
            f"{pattern['tempo']},"
        )
        lines.append("     {{{")
        for label, comment in LANES:
            values = ", ".join(str(value) for value in pattern["steps"][label])
            lines.append(
                f"          {{{{{values}}}}}, // {comment:<{label_width}}".rstrip()
            )
        lines.append("      }},")
        lines.append(
            f"      {pattern['scale']}, {pattern['length']}, "
            f"{pattern['shuffle']}, {pattern['flam']}}}}},"
        )
    lines.extend(["}};", "", "} // namespace nineohnine::plugin", ""])
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument(
        "--check",
        action="store_true",
        help="write nothing; fail if the generated header is stale",
    )
    args = parser.parse_args()

    source_name = f"tools/{SOURCE.name}"
    output_name = f"plugin/{OUTPUT.name}"
    try:
        try:
            text = SOURCE.read_text(encoding="utf-8")
        except (OSError, UnicodeDecodeError) as error:
            fail(source_name, f"cannot read the file ({error})")
        generated = render(parse(text, source_name))
    except PatternError as error:
        print(f"error: {error}", file=sys.stderr)
        return 1

    if args.check:
        if not OUTPUT.is_file() or OUTPUT.read_text(encoding="utf-8") != generated:
            print(
                f"error: {output_name} is stale; run "
                f"python3 -I tools/{Path(__file__).name}",
                file=sys.stderr,
            )
            return 1
        print(f"verified {output_name}")
        return 0

    OUTPUT.write_text(generated, encoding="utf-8")
    print(f"wrote {output_name} ({PATTERN_COUNT} patterns)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
