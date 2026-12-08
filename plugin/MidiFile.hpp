#pragma once

// A pattern as a Standard MIDI File, for the drag to the host and for the
// export. The file has format 0 and one cycle of the pattern, with the
// shuffle, the flams and the accents as the sequencer plays them. The notes
// are those that the plugin itself receives, so the file plays the same
// pattern when the host sends it back.
//
// The functions do not allocate and do not depend on the plugin framework.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "NineOhNineSequencer.hpp"
#include "Pattern.hpp"
#include "common.h"

namespace nineohnine::plugin {

inline constexpr int kMidiTicksPerQuarter = 480;
// The MIDI channel of the notes, from 0: the drum channel.
inline constexpr int kMidiChannel = 9;
// The length of a note, in MIDI ticks. The voices ignore it.
inline constexpr int kMidiNoteTicks = 12;

// The note that a file uses for the voice `voice` (the lane minus 1).
constexpr int noteForVoice(const int voice) noexcept {
    constexpr int notes[kVoiceCount] = {36, 38, 43, 47, 50, 37,
                                        39, 42, 46, 49, 51};
    return voice >= 0 && voice < kVoiceCount ? notes[voice] : -1;
}

// The level of a note from the host. The curve rises faster than the
// velocity, as the firmware table of the hardware does: velocity 64 is near
// a normal step and velocity 127 is the highest level.
inline float velocityLevel(const int velocity) noexcept {
    const float v = static_cast<float>(std::clamp(velocity, 0, 127)) / 127.0f;
    return dsp::kLevelMaximum * v * std::sqrt(v);
}

// The velocity that gives `level`: the inverse of velocityLevel().
inline int velocityForLevel(const float level) noexcept {
    if (!(level > 0.0f))
        return 1;
    const float v = std::pow(level / dsp::kLevelMaximum, 2.0f / 3.0f);
    return std::clamp(static_cast<int>(v * 127.0f + 0.5f), 1, 127);
}

struct MidiFile {
    // Enough for a hit and a flam on every voice of every step.
    std::array<std::uint8_t, 4096> data{};
    std::size_t size = 0;
};

namespace midifile {

struct Event {
    std::int32_t tick;
    std::uint8_t on;
    std::uint8_t note;
    std::uint8_t velocity;
};

inline void put(MidiFile& file, const std::uint8_t byte) noexcept {
    if (file.size < file.data.size())
        file.data[file.size++] = byte;
}

inline void put32(MidiFile& file, const std::uint32_t value) noexcept {
    put(file, static_cast<std::uint8_t>(value >> 24));
    put(file, static_cast<std::uint8_t>(value >> 16));
    put(file, static_cast<std::uint8_t>(value >> 8));
    put(file, static_cast<std::uint8_t>(value));
}

// A variable-length quantity.
inline void putLength(MidiFile& file, std::uint32_t value) noexcept {
    std::uint8_t bytes[5];
    int count = 0;
    do {
        bytes[count++] = static_cast<std::uint8_t>(value & 0x7fu);
        value >>= 7;
    } while (value != 0u);
    while (count > 0) {
        --count;
        put(file, static_cast<std::uint8_t>(bytes[count] |
                                            (count > 0 ? 0x80u : 0u)));
    }
}

} // namespace midifile

// Writes one cycle of `pattern`. `bpm` goes into the file as its tempo and
// sets the distance of the two hits of a flam, which is a time. `name` is
// the name of the track; it can be null.
inline MidiFile patternToMidi(Pattern pattern, const double bpm,
                              const float totalAccentKnob,
                              const char* const name = nullptr) noexcept {
    using midifile::Event;
    sanitisePattern(pattern);
    const double tempo =
        std::isfinite(bpm) ? std::clamp(bpm, 20.0, 400.0) : 120.0;
    const int scale = kMidiTicksPerQuarter / kTicksPerQuarter;
    const int ticksPerStep = kTicksPerStep[pattern.scale] * scale;
    const int length = pattern.lastStep * ticksPerStep;
    const int flamTicks = std::max(
        2, static_cast<int>(Sequencer::flamSeconds(pattern.flam) * tempo /
                                60.0 * kMidiTicksPerQuarter +
                            0.5));

    std::array<Event, 4 * kVoiceCount * kStepCount> events{};
    std::size_t count = 0;
    const auto note = [&](const int tick, const int voice, const float level,
                          const int ticks) noexcept {
        const auto number = static_cast<std::uint8_t>(noteForVoice(voice));
        events[count++] = {tick, 1, number,
                           static_cast<std::uint8_t>(velocityForLevel(level))};
        events[count++] = {tick + ticks, 0, number, 0};
    };
    for (int step = 0; step < pattern.lastStep; ++step) {
        const auto s = static_cast<std::size_t>(step);
        const int tick = step * ticksPerStep +
                         Sequencer::shuffleTicks(pattern, step) * scale;
        const bool totalAccent = pattern.steps[kLaneAccent][s] != kStepOff;
        for (int lane = 1; lane < kLaneCount; ++lane) {
            const std::uint8_t value =
                pattern.steps[static_cast<std::size_t>(lane)][s];
            if (value == kStepOff)
                continue;
            if (value == kStepFlam && pattern.flam > 0) {
                note(tick, lane - 1,
                     Sequencer::hitLevel(false, totalAccent, totalAccentKnob),
                     std::min(kMidiNoteTicks, flamTicks - 1));
                note(tick + flamTicks, lane - 1,
                     Sequencer::hitLevel(true, totalAccent, totalAccentKnob),
                     kMidiNoteTicks);
            } else {
                note(tick, lane - 1,
                     Sequencer::hitLevel(value != kStepNormal, totalAccent,
                                         totalAccentKnob),
                     kMidiNoteTicks);
            }
        }
    }
    // By time; at one time the ends of notes come first.
    std::sort(events.begin(), events.begin() + static_cast<std::ptrdiff_t>(count),
              [](const Event& a, const Event& b) noexcept {
                  if (a.tick != b.tick)
                      return a.tick < b.tick;
                  if (a.on != b.on)
                      return a.on < b.on;
                  return a.note < b.note;
              });

    MidiFile file;
    using midifile::put;
    using midifile::put32;
    using midifile::putLength;
    for (const char c : {'M', 'T', 'h', 'd'})
        put(file, static_cast<std::uint8_t>(c));
    put32(file, 6);
    put(file, 0);
    put(file, 0); // format 0
    put(file, 0);
    put(file, 1); // one track
    put(file, static_cast<std::uint8_t>(kMidiTicksPerQuarter >> 8));
    put(file, static_cast<std::uint8_t>(kMidiTicksPerQuarter & 0xff));
    for (const char c : {'M', 'T', 'r', 'k'})
        put(file, static_cast<std::uint8_t>(c));
    const std::size_t lengthAt = file.size;
    put32(file, 0);
    const std::size_t trackStart = file.size;

    if (name != nullptr && name[0] != '\0') {
        const std::size_t characters = std::min<std::size_t>(std::strlen(name), 100);
        put(file, 0);
        put(file, 0xff);
        put(file, 0x03);
        putLength(file, static_cast<std::uint32_t>(characters));
        for (std::size_t i = 0; i < characters; ++i)
            put(file, static_cast<std::uint8_t>(name[i]));
    }
    // The tempo, in microseconds for each quarter note.
    const auto microseconds = static_cast<std::uint32_t>(60.0e6 / tempo + 0.5);
    put(file, 0);
    put(file, 0xff);
    put(file, 0x51);
    put(file, 3);
    put(file, static_cast<std::uint8_t>(microseconds >> 16));
    put(file, static_cast<std::uint8_t>(microseconds >> 8));
    put(file, static_cast<std::uint8_t>(microseconds));

    int now = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const Event& event = events[i];
        putLength(file, static_cast<std::uint32_t>(event.tick - now));
        now = event.tick;
        put(file, static_cast<std::uint8_t>((event.on != 0 ? 0x90 : 0x80) |
                                            kMidiChannel));
        put(file, event.note);
        put(file, event.velocity);
    }
    // The track ends where the pattern ends, so that the host makes a clip
    // of the length of the pattern.
    putLength(file, static_cast<std::uint32_t>(std::max(0, length - now)));
    put(file, 0xff);
    put(file, 0x2f);
    put(file, 0);

    const auto trackLength = static_cast<std::uint32_t>(file.size - trackStart);
    file.data[lengthAt] = static_cast<std::uint8_t>(trackLength >> 24);
    file.data[lengthAt + 1] = static_cast<std::uint8_t>(trackLength >> 16);
    file.data[lengthAt + 2] = static_cast<std::uint8_t>(trackLength >> 8);
    file.data[lengthAt + 3] = static_cast<std::uint8_t>(trackLength);
    return file;
}

// A file name for a pattern: `name` without the characters that a file
// system does not take, and ".mid".
inline void midiFileName(const char* const name, char* const buffer,
                         const std::size_t size) noexcept {
    if (size == 0)
        return;
    std::size_t at = 0;
    for (const char* c = name; c != nullptr && *c != '\0' && at + 5 < size;
         ++c) {
        const auto u = static_cast<unsigned char>(*c);
        const bool ok = (u >= '0' && u <= '9') || (u >= 'A' && u <= 'Z') ||
                        (u >= 'a' && u <= 'z') || u == '-' || u == '_' ||
                        u == ' ';
        buffer[at++] = ok ? *c : '-';
    }
    if (at == 0 && size > 12) {
        std::memcpy(buffer, "pattern", 7);
        at = 7;
    }
    if (at + 5 <= size) {
        std::memcpy(buffer + at, ".mid", 5);
    } else {
        buffer[at] = '\0';
    }
}

} // namespace nineohnine::plugin
