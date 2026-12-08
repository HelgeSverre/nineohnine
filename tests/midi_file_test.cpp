// The MIDI file of a pattern: a valid file, the notes at the times of the
// sequencer, velocities that give the levels of the sequencer back, and the
// length of the pattern.

#include "FactoryPatterns.generated.hpp"
#include "MidiFile.hpp"
#include "Parameters.hpp"
#include "Pattern.hpp"
#include "check.h"

#include <cstdint>
#include <cstring>
#include <vector>

using namespace nineohnine::plugin;

namespace {

struct Note {
    int tick;
    int note;
    int velocity; // 0 for the end of a note
};

struct Parsed {
    bool ok = false;
    int division = 0;
    int tempo = 0; // microseconds for each quarter note
    int length = 0;
    std::vector<Note> notes;
};

Parsed parse(const MidiFile& file) {
    Parsed result;
    const std::uint8_t* const d = file.data.data();
    if (file.size < 22 || std::memcmp(d, "MThd", 4) != 0 ||
        std::memcmp(d + 14, "MTrk", 4) != 0)
        return result;
    if (d[7] != 6 || d[9] != 0 || d[11] != 1)
        return result;
    result.division = d[12] << 8 | d[13];
    const std::size_t length = static_cast<std::size_t>(d[18]) << 24 |
                               static_cast<std::size_t>(d[19]) << 16 |
                               static_cast<std::size_t>(d[20]) << 8 | d[21];
    if (22 + length != file.size)
        return result;
    std::size_t at = 22;
    int tick = 0;
    bool ended = false;
    while (at < file.size && !ended) {
        int delta = 0;
        while (at < file.size) {
            const std::uint8_t byte = d[at++];
            delta = delta << 7 | (byte & 0x7f);
            if ((byte & 0x80) == 0)
                break;
        }
        tick += delta;
        if (at >= file.size)
            return result;
        const std::uint8_t status = d[at++];
        if (status == 0xff) {
            if (at + 1 >= file.size)
                return result;
            const std::uint8_t type = d[at++];
            const std::size_t size = d[at++];
            if (at + size > file.size)
                return result;
            if (type == 0x51 && size == 3)
                result.tempo = d[at] << 16 | d[at + 1] << 8 | d[at + 2];
            if (type == 0x2f)
                ended = true;
            at += size;
        } else if ((status & 0xf0) == 0x90 || (status & 0xf0) == 0x80) {
            if (at + 1 >= file.size || (status & 0x0f) != kMidiChannel)
                return result;
            const int note = d[at++];
            const int velocity = d[at++];
            result.notes.push_back(
                {tick, note, (status & 0xf0) == 0x90 ? velocity : 0});
        } else {
            return result;
        }
    }
    result.length = tick;
    result.ok = ended && at == file.size;
    return result;
}

std::vector<Note> starts(const Parsed& parsed) {
    std::vector<Note> result;
    for (const Note& note : parsed.notes)
        if (note.velocity > 0)
            result.push_back(note);
    return result;
}

} // namespace

int main() {
    // The velocity curve and its inverse.
    for (int velocity = 1; velocity <= 127; ++velocity)
        CHECK(velocityForLevel(velocityLevel(velocity)) == velocity);
    CHECK_NEAR(velocityLevel(127), nineohnine::dsp::kLevelMaximum, 1.0e-6);
    CHECK(velocityLevel(0) == 0.0f);
    CHECK(velocityForLevel(0.0f) == 1);
    CHECK(velocityForLevel(10.0f) == 127);
    CHECK(velocityForLevel(nineohnine::dsp::kLevelNormal) <
          velocityForLevel(nineohnine::dsp::kLevelAccent));

    // The notes are those that the plugin receives.
    for (int voice = 0; voice < kVoiceCount; ++voice)
        CHECK(voiceForNote(noteForVoice(voice)) == voice);
    CHECK(noteForVoice(-1) == -1);
    CHECK(noteForVoice(kVoiceCount) == -1);

    // Four bass drums: the times, the tempo and the length.
    {
        Pattern pattern;
        for (int step = 0; step < kStepCount; step += 4)
            pattern.steps[kLaneBassDrum][static_cast<std::size_t>(step)] =
                kStepNormal;
        pattern.steps[kLaneBassDrum][0] = kStepAccent;
        const Parsed parsed = parse(patternToMidi(pattern, 120.0, 0.5f, "Four"));
        CHECK(parsed.ok);
        CHECK(parsed.division == 480);
        CHECK(parsed.tempo == 500000);
        CHECK(parsed.length == 4 * 480);
        const std::vector<Note> notes = starts(parsed);
        CHECK(notes.size() == 4);
        CHECK(parsed.notes.size() == 8);
        for (std::size_t i = 0; i < notes.size(); ++i) {
            CHECK(notes[i].tick == static_cast<int>(i) * 480);
            CHECK(notes[i].note == 36);
        }
        if (notes.size() == 4) {
            CHECK_NEAR(velocityLevel(notes[0].velocity),
                       nineohnine::dsp::kLevelAccent, 0.01);
            CHECK_NEAR(velocityLevel(notes[1].velocity),
                       nineohnine::dsp::kLevelNormal, 0.01);
        }
    }

    // Shuffle, the last step, the scale and the Total Accent lane.
    {
        Pattern pattern;
        pattern.shuffle = 6;
        pattern.lastStep = 6;
        for (int step = 0; step < 6; ++step)
            pattern.steps[kLaneClosedHat][static_cast<std::size_t>(step)] =
                kStepNormal;
        pattern.steps[kLaneClosedHat][10] = kStepNormal; // after the last step
        pattern.steps[kLaneAccent][2] = kStepAccent;
        Parsed parsed = parse(patternToMidi(pattern, 133.0, 1.0f));
        CHECK(parsed.ok);
        CHECK(parsed.length == 6 * 120);
        std::vector<Note> notes = starts(parsed);
        CHECK(notes.size() == 6);
        if (notes.size() == 6) {
            CHECK(notes[0].tick == 0);
            CHECK(notes[1].tick == 180);
            CHECK(notes[2].tick == 240);
            CHECK(notes[3].tick == 420);
            CHECK(notes[0].note == 42);
            CHECK_NEAR(velocityLevel(notes[2].velocity), 36.0 / 63.0, 0.01);
            CHECK(notes[2].velocity > notes[1].velocity);
        }
        pattern.scale = kScale8thTriplet;
        parsed = parse(patternToMidi(pattern, 133.0, 1.0f));
        notes = starts(parsed);
        CHECK(parsed.length == 6 * 160);
        if (notes.size() == 6)
            CHECK(notes[1].tick == 160);
    }

    // A flam: two notes, the second at the accent level, 32 ms apart.
    {
        Pattern pattern;
        pattern.flam = 4;
        pattern.steps[kLaneSnareDrum][4] = kStepFlam;
        for (const double bpm : {60.0, 120.0, 240.0}) {
            const Parsed parsed = parse(patternToMidi(pattern, bpm, 0.0f));
            CHECK(parsed.ok);
            const std::vector<Note> notes = starts(parsed);
            CHECK(notes.size() == 2);
            if (notes.size() != 2)
                continue;
            CHECK(notes[0].tick == 480);
            CHECK_NEAR(notes[1].tick - notes[0].tick, 0.032 * bpm / 60.0 * 480.0,
                       0.51);
            CHECK(notes[1].velocity > notes[0].velocity);
            // The first note ends before the second starts.
            CHECK(parsed.notes.size() == 4);
            CHECK(parsed.notes[1].velocity == 0);
            CHECK(parsed.notes[1].tick <= notes[1].tick);
        }
        // Without a flam time the step is one accented note.
        pattern.flam = 0;
        CHECK(starts(parse(patternToMidi(pattern, 120.0, 0.0f))).size() == 1);
    }

    // Every factory pattern makes a valid file with a note for each hit.
    for (const FactoryPattern& factory : kFactoryPatterns) {
        const MidiFile file =
            patternToMidi(factory.pattern, factory.tempo, 0.5f, factory.name);
        const Parsed parsed = parse(file);
        CHECK(parsed.ok);
        CHECK(file.size < file.data.size());
        std::size_t hits = 0;
        for (int lane = 1; lane < kLaneCount; ++lane)
            for (int step = 0; step < factory.pattern.lastStep; ++step) {
                const std::uint8_t value =
                    factory.pattern.steps[static_cast<std::size_t>(lane)]
                                         [static_cast<std::size_t>(step)];
                hits += value == kStepOff
                            ? 0u
                            : (value == kStepFlam && factory.pattern.flam > 0
                                   ? 2u
                                   : 1u);
            }
        CHECK(starts(parsed).size() == hits);
        CHECK(parsed.length >=
              factory.pattern.lastStep *
                  kTicksPerStep[factory.pattern.scale] * 10);
        int tick = 0;
        for (const Note& note : parsed.notes) {
            CHECK(note.tick >= tick);
            tick = note.tick;
        }
    }

    // The fullest pattern fits, and bad input gives a valid file.
    {
        Pattern full;
        full.flam = 8;
        for (int lane = 0; lane < kLaneCount; ++lane)
            for (auto& value : full.steps[static_cast<std::size_t>(lane)])
                value = kStepFlam;
        const MidiFile file = patternToMidi(full, 37.0, 1.0f, "Full");
        CHECK(file.size < file.data.size());
        const Parsed parsed = parse(file);
        CHECK(parsed.ok);
        // One hi-hat for each step: ten voices, two notes each.
        CHECK(starts(parsed).size() == 16u * 10u * 2u);
        CHECK(parse(patternToMidi(full, NAN, NAN)).ok);
    }

    // File names.
    {
        char name[64];
        midiFileName("A-04 Chicago House 1", name, sizeof(name));
        CHECK(std::strcmp(name, "A-04 Chicago House 1.mid") == 0);
        midiFileName("a/b:c", name, sizeof(name));
        CHECK(std::strcmp(name, "a-b-c.mid") == 0);
        midiFileName("", name, sizeof(name));
        CHECK(std::strcmp(name, "pattern.mid") == 0);
        midiFileName(nullptr, name, sizeof(name));
        CHECK(std::strcmp(name, "pattern.mid") == 0);
        char small[8];
        midiFileName("A long name", small, sizeof(small));
        CHECK(std::strlen(small) < sizeof(small));
    }

    return test::result("midi_file");
}
