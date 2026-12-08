#pragma once

// The pattern data of the sequencer, and its text form for the plugin state.
//
// A pattern has 12 lanes of 16 steps. Lane 0 is Total Accent. Lanes 1 to 11
// are the voices in the order of the hardware panel. Closed and open hi-hat
// are two lanes, but the hardware stores one hi-hat field for each step: a
// step can hold a closed or an open hi-hat, not both.
//
// The text form is 196 characters: scale, last step, shuffle and flam as one
// hexadecimal digit each (last step as its value minus 1), then the 192
// steps, lane after lane, as the digits 0 to 3.

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace nineohnine::plugin {

inline constexpr int kStepCount = 16;
inline constexpr int kBankCount = 4;
inline constexpr int kPatternsPerBank = 12;
inline constexpr int kPatternCount = kBankCount * kPatternsPerBank;

enum Lane : int {
    kLaneAccent = 0,
    kLaneBassDrum,
    kLaneSnareDrum,
    kLaneLowTom,
    kLaneMidTom,
    kLaneHiTom,
    kLaneRimShot,
    kLaneHandClap,
    kLaneClosedHat,
    kLaneOpenHat,
    kLaneCrash,
    kLaneRide,
    kLaneCount
};

// The voices are the lanes without Total Accent: voice = lane - 1.
inline constexpr int kVoiceCount = kLaneCount - 1;

inline constexpr std::array<const char*, kLaneCount> kLaneNames{{
    "ACCENT",     "BASS DRUM", "SNARE DRUM", "LOW TOM",
    "MID TOM",    "HI TOM",    "RIM SHOT",   "HAND CLAP",
    "CLOSED HAT", "OPEN HAT",  "CRASH",      "RIDE",
}};

// What a step holds. The Total Accent lane uses kStepOff and kStepAccent.
// A flam step plays two hits: a grace note at the normal level, then the
// main hit at the accent level.
enum Step : std::uint8_t { kStepOff = 0, kStepNormal, kStepAccent, kStepFlam };

// The length of one step.
// - 16th: 4 steps for each quarter note.
// - 32nd: 8 steps for each quarter note.
// - 8th triplet: 3 steps for each quarter note. The last step is 12 at most.
// - 16th triplet: 6 steps for each quarter note. The last step is 12 at most.
enum Scale : std::uint8_t {
    kScale16th = 0,
    kScale32nd,
    kScale8thTriplet,
    kScale16thTriplet,
    kScaleCount
};

inline constexpr std::array<const char*, kScaleCount> kScaleNames{{
    "1/16",
    "1/32",
    "1/8T",
    "1/16T",
}};

// The sequencer clock has 48 ticks for each quarter note.
inline constexpr int kTicksPerQuarter = 48;
inline constexpr std::array<int, kScaleCount> kTicksPerStep{{12, 6, 16, 8}};

inline constexpr int kShuffleMaximum = 6;
inline constexpr int kFlamMaximum = 8;

struct Pattern {
    std::array<std::array<std::uint8_t, kStepCount>, kLaneCount> steps{};
    std::uint8_t scale = kScale16th;
    std::uint8_t lastStep = kStepCount; // 1 to 16
    std::uint8_t shuffle = 0;           // 0 to 6: the off-beat step is late
                                        // by this number of ticks
    std::uint8_t flam = 0;              // 0 to 8: 0 plays flam steps as
                                        // accents; 1 to 8 are 20 to 48 ms

    constexpr bool operator==(const Pattern& other) const noexcept {
        for (int lane = 0; lane < kLaneCount; ++lane)
            for (int step = 0; step < kStepCount; ++step)
                if (steps[static_cast<std::size_t>(lane)]
                         [static_cast<std::size_t>(step)] !=
                    other.steps[static_cast<std::size_t>(lane)]
                               [static_cast<std::size_t>(step)])
                    return false;
        return scale == other.scale && lastStep == other.lastStep &&
               shuffle == other.shuffle && flam == other.flam;
    }
};

inline constexpr std::size_t kPatternTextLength =
    4 + static_cast<std::size_t>(kLaneCount) * kStepCount;

// The highest last step that `scale` allows.
constexpr int maximumLastStep(const int scale) noexcept {
    return scale == kScale8thTriplet || scale == kScale16thTriplet ? 12
                                                                   : kStepCount;
}

// Makes every field valid: ranges, the Total Accent lane, and one hi-hat for
// each step (the open hi-hat wins, as on the hardware).
constexpr void sanitisePattern(Pattern& pattern) noexcept {
    if (pattern.scale >= kScaleCount)
        pattern.scale = kScale16th;
    const int maximum = maximumLastStep(pattern.scale);
    if (pattern.lastStep < 1)
        pattern.lastStep = 1;
    if (pattern.lastStep > maximum)
        pattern.lastStep = static_cast<std::uint8_t>(maximum);
    if (pattern.shuffle > kShuffleMaximum)
        pattern.shuffle = kShuffleMaximum;
    if (pattern.flam > kFlamMaximum)
        pattern.flam = kFlamMaximum;
    for (int step = 0; step < kStepCount; ++step) {
        const auto s = static_cast<std::size_t>(step);
        for (int lane = 0; lane < kLaneCount; ++lane) {
            std::uint8_t& value = pattern.steps[static_cast<std::size_t>(lane)][s];
            if (value > kStepFlam)
                value = kStepOff;
        }
        std::uint8_t& accent = pattern.steps[kLaneAccent][s];
        if (accent != kStepOff)
            accent = kStepAccent;
        if (pattern.steps[kLaneOpenHat][s] != kStepOff)
            pattern.steps[kLaneClosedHat][s] = kStepOff;
    }
}

// Writes kPatternTextLength characters and a terminating zero to `text`.
inline void patternToText(const Pattern& pattern,
                          char (&text)[kPatternTextLength + 1]) noexcept {
    static constexpr char kDigits[] = "0123456789abcdef";
    text[0] = kDigits[pattern.scale & 15];
    text[1] = kDigits[(pattern.lastStep - 1) & 15];
    text[2] = kDigits[pattern.shuffle & 15];
    text[3] = kDigits[pattern.flam & 15];
    std::size_t at = 4;
    for (int lane = 0; lane < kLaneCount; ++lane)
        for (int step = 0; step < kStepCount; ++step)
            text[at++] = kDigits[pattern.steps[static_cast<std::size_t>(lane)]
                                              [static_cast<std::size_t>(step)] &
                                 3];
    text[at] = '\0';
}

// Reads the text form. Returns false, and leaves `pattern` unchanged, when
// the text does not have the right length or holds another character.
inline bool patternFromText(const char* const text, Pattern& pattern) noexcept {
    if (text == nullptr || std::strlen(text) != kPatternTextLength)
        return false;
    const auto digit = [](const char c) noexcept -> int {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        return -1;
    };
    Pattern result;
    const int header[4] = {digit(text[0]), digit(text[1]), digit(text[2]),
                           digit(text[3])};
    for (const int value : header)
        if (value < 0)
            return false;
    result.scale = static_cast<std::uint8_t>(header[0]);
    result.lastStep = static_cast<std::uint8_t>(header[1] + 1);
    result.shuffle = static_cast<std::uint8_t>(header[2]);
    result.flam = static_cast<std::uint8_t>(header[3]);
    std::size_t at = 4;
    for (int lane = 0; lane < kLaneCount; ++lane)
        for (int step = 0; step < kStepCount; ++step) {
            const int value = digit(text[at++]);
            if (value < 0 || value > kStepFlam)
                return false;
            result.steps[static_cast<std::size_t>(lane)]
                        [static_cast<std::size_t>(step)] =
                static_cast<std::uint8_t>(value);
        }
    sanitisePattern(result);
    pattern = result;
    return true;
}

// A factory pattern: its name, its typical tempo, and its data.
struct FactoryPattern {
    const char* name;
    const char* genre;
    int tempo;
    Pattern pattern;
};

} // namespace nineohnine::plugin
