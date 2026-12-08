// The step sequencer: step timing, shuffle, flam, accent levels, the
// position in the song, and the same hits for every block size.

#include "NineOhNineSequencer.hpp"
#include "Pattern.hpp"
#include "check.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

using namespace nineohnine::plugin;

namespace {

constexpr double kSampleRate = 48000.0;

struct Event {
    std::uint64_t frame;
    int voice;
    float level;
};

bool operator<(const Event& a, const Event& b) {
    return a.frame != b.frame ? a.frame < b.frame : a.voice < b.voice;
}

// Plays `total` frames in blocks of `block` frames.
std::vector<Event> play(Sequencer& sequencer, const Pattern& pattern,
                        const std::uint64_t total, const std::uint32_t block,
                        const double bpm, const float knob = 0.0f) {
    std::vector<Event> events;
    std::uint64_t at = 0;
    while (at < total) {
        const auto frames =
            static_cast<std::uint32_t>(std::min<std::uint64_t>(block, total - at));
        sequencer.processBlock(
            frames, kSampleRate, bpm, knob,
            [&](bool) { return pattern; },
            [&](const std::uint32_t frame, const int voice, const float level) {
                events.push_back({at + frame, voice, level});
            });
        at += frames;
    }
    std::sort(events.begin(), events.end());
    return events;
}

Pattern fourOnTheFloor() {
    Pattern pattern;
    for (int step = 0; step < kStepCount; step += 4)
        pattern.steps[kLaneBassDrum][static_cast<std::size_t>(step)] =
            kStepNormal;
    return pattern;
}

} // namespace

int main() {
    // 120 BPM: a quarter note is 24000 frames, a 16th is 6000.
    {
        Sequencer sequencer;
        sequencer.start();
        const auto events = play(sequencer, fourOnTheFloor(), 96000, 512, 120.0);
        CHECK(events.size() == 4);
        for (std::size_t i = 0; i < events.size(); ++i) {
            CHECK(events[i].frame == i * 24000);
            CHECK(events[i].voice == kLaneBassDrum - 1);
            CHECK_NEAR(events[i].level, 10.0 / 63.0, 1.0e-6);
        }
        CHECK(sequencer.cycles() == 1);
    }

    // The hits do not depend on the block size.
    {
        Pattern pattern = fourOnTheFloor();
        pattern.shuffle = 4;
        pattern.flam = 3;
        for (int step = 0; step < kStepCount; ++step)
            pattern.steps[kLaneClosedHat][static_cast<std::size_t>(step)] =
                step % 3 == 0 ? kStepAccent : kStepNormal;
        pattern.steps[kLaneSnareDrum][4] = kStepFlam;
        pattern.steps[kLaneSnareDrum][12] = kStepFlam;
        Sequencer reference;
        reference.start();
        const auto expected = play(reference, pattern, 200000, 200000, 133.0);
        for (const std::uint32_t block : {1u, 17u, 64u, 511u, 4096u}) {
            Sequencer sequencer;
            sequencer.start();
            const auto events = play(sequencer, pattern, 200000, block, 133.0);
            CHECK(events.size() == expected.size());
            if (events.size() != expected.size())
                continue;
            for (std::size_t i = 0; i < events.size(); ++i) {
                // The position is a sum of fractions, so a hit can move by
                // one frame.
                CHECK(std::llabs(static_cast<long long>(events[i].frame) -
                                 static_cast<long long>(expected[i].frame)) <= 1);
                CHECK(events[i].voice == expected[i].voice);
                CHECK(events[i].level == expected[i].level);
            }
        }
    }

    // Shuffle 6 at the 16th scale is a swing of 75 %: the second 16th is 18
    // ticks after the first, and the third is on the grid.
    {
        Pattern pattern;
        for (int step = 0; step < 4; ++step)
            pattern.steps[kLaneClosedHat][static_cast<std::size_t>(step)] =
                kStepNormal;
        pattern.shuffle = 6;
        Sequencer sequencer;
        sequencer.start();
        const auto events = play(sequencer, pattern, 24000, 256, 120.0);
        CHECK(events.size() == 4);
        if (events.size() == 4) {
            CHECK(events[0].frame == 0);
            CHECK(events[1].frame == 9000);
            CHECK(events[2].frame == 12000);
            CHECK(events[3].frame == 21000);
        }
        CHECK(Sequencer::shuffleTicks(pattern, 1) == 6);
        pattern.scale = kScale32nd;
        CHECK(Sequencer::shuffleTicks(pattern, 1) == 3);
        pattern.shuffle = 1;
        CHECK(Sequencer::shuffleTicks(pattern, 1) == 0);
        pattern.shuffle = 6;
        pattern.scale = kScale8thTriplet;
        CHECK(Sequencer::shuffleTicks(pattern, 1) == 0);
    }

    // The scales: a step is 12, 6, 16 or 8 ticks.
    {
        const std::uint64_t expected[kScaleCount] = {6000, 3000, 8000, 4000};
        for (int scale = 0; scale < kScaleCount; ++scale) {
            Pattern pattern;
            pattern.scale = static_cast<std::uint8_t>(scale);
            pattern.steps[kLaneRimShot][0] = kStepNormal;
            pattern.steps[kLaneRimShot][1] = kStepNormal;
            Sequencer sequencer;
            sequencer.start();
            const auto events = play(sequencer, pattern, 8001, 128, 120.0);
            CHECK(events.size() >= 2);
            if (events.size() >= 2)
                CHECK(events[1].frame == expected[scale]);
        }
    }

    // The last step: a pattern of 12 steps repeats after 12 steps.
    {
        Pattern pattern;
        pattern.lastStep = 12;
        pattern.steps[kLaneBassDrum][0] = kStepNormal;
        Sequencer sequencer;
        sequencer.start();
        const auto events = play(sequencer, pattern, 150000, 300, 120.0);
        CHECK(events.size() == 3);
        if (events.size() == 3) {
            CHECK(events[1].frame == 72000);
            CHECK(events[2].frame == 144000);
        }
    }

    // A flam: a grace note at the normal level, then the main hit at the
    // accent level. The time between them does not depend on the tempo.
    {
        CHECK_NEAR(Sequencer::flamSeconds(1), 0.020, 1.0e-12);
        CHECK_NEAR(Sequencer::flamSeconds(8), 0.048, 1.0e-12);
        CHECK(Sequencer::flamSeconds(0) == 0.0);
        for (const double bpm : {80.0, 160.0}) {
            Pattern pattern;
            pattern.flam = 4;
            pattern.steps[kLaneSnareDrum][0] = kStepFlam;
            Sequencer sequencer;
            sequencer.start();
            const auto events = play(sequencer, pattern, 6000, 64, bpm);
            CHECK(events.size() == 2);
            if (events.size() == 2) {
                CHECK(events[0].frame == 0);
                CHECK(events[1].frame == 1536); // 32 ms
                CHECK_NEAR(events[0].level, 10.0 / 63.0, 1.0e-6);
                CHECK_NEAR(events[1].level, 21.0 / 63.0, 1.0e-6);
            }
        }
        // With flam 0 a flam step is one accented hit.
        Pattern pattern;
        pattern.steps[kLaneSnareDrum][0] = kStepFlam;
        Sequencer sequencer;
        sequencer.start();
        const auto events = play(sequencer, pattern, 6000, 64, 120.0);
        CHECK(events.size() == 1);
        if (!events.empty())
            CHECK_NEAR(events[0].level, 21.0 / 63.0, 1.0e-6);
    }

    // The levels are the codes of the accent DAC.
    {
        CHECK_NEAR(Sequencer::hitLevel(false, false, 1.0f), 10.0 / 63.0, 1.0e-6);
        CHECK_NEAR(Sequencer::hitLevel(true, false, 1.0f), 21.0 / 63.0, 1.0e-6);
        CHECK_NEAR(Sequencer::hitLevel(true, true, 1.0f), 47.0 / 63.0, 1.0e-6);
        CHECK_NEAR(Sequencer::hitLevel(false, true, 0.5f), 23.0 / 63.0, 1.0e-6);
        CHECK_NEAR(Sequencer::hitLevel(true, true, NAN), 21.0 / 63.0, 1.0e-6);

        Pattern pattern;
        pattern.steps[kLaneAccent][0] = kStepAccent;
        pattern.steps[kLaneBassDrum][0] = kStepAccent;
        pattern.steps[kLaneBassDrum][1] = kStepNormal;
        Sequencer sequencer;
        sequencer.start();
        const auto events = play(sequencer, pattern, 8000, 64, 120.0, 1.0f);
        CHECK(events.size() == 2);
        if (events.size() == 2) {
            CHECK_NEAR(events[0].level, 47.0 / 63.0, 1.0e-6);
            CHECK_NEAR(events[1].level, 10.0 / 63.0, 1.0e-6);
        }
    }

    // The position in the song. Tick 42 is in step 4 of the 16th scale;
    // step 5 comes 6 ticks later.
    {
        Pattern pattern = fourOnTheFloor();
        Sequencer sequencer;
        sequencer.start();
        sequencer.locate(42.0, pattern);
        auto events = play(sequencer, pattern, 20000, 128, 120.0);
        CHECK(events.size() == 1);
        if (!events.empty())
            CHECK(events[0].frame == 3000);
        CHECK(sequencer.step() == 6);

        // A position on a step plays that step, also with a rounding error.
        sequencer.start();
        sequencer.locate(48.0 - 1.0e-9, pattern);
        events = play(sequencer, pattern, 100, 100, 120.0);
        CHECK(events.size() == 1);
        if (!events.empty())
            CHECK(events[0].frame == 0);

        // The position wraps at the length of the pattern.
        pattern.lastStep = 8;
        sequencer.start();
        sequencer.locate(96.0 * 5.0, pattern);
        events = play(sequencer, pattern, 100, 100, 120.0);
        CHECK(events.size() == 1);

        // A bad position is the start.
        sequencer.start();
        sequencer.locate(NAN, pattern);
        events = play(sequencer, pattern, 100, 100, 120.0);
        CHECK(events.size() == 1);
    }

    // Stopped: no hits. A flam hit that was due still plays.
    {
        Pattern pattern;
        pattern.flam = 8;
        pattern.steps[kLaneSnareDrum][0] = kStepFlam;
        Sequencer sequencer;
        auto events = play(sequencer, pattern, 10000, 256, 120.0);
        CHECK(events.empty());
        CHECK(sequencer.step() == -1);
        sequencer.start();
        events = play(sequencer, pattern, 64, 64, 120.0);
        CHECK(events.size() == 1);
        CHECK(sequencer.step() == 0);
        sequencer.stop();
        CHECK(!sequencer.running());
        events = play(sequencer, pattern, 10000, 256, 120.0);
        CHECK(events.size() == 1);
        if (!events.empty())
            CHECK(events[0].frame == 2304 - 64);
        sequencer.reset();
    }

    // The pattern changes only at the start of a cycle.
    {
        Pattern first = fourOnTheFloor();
        Pattern second;
        second.steps[kLaneRimShot][0] = kStepNormal;
        Sequencer sequencer;
        sequencer.start();
        int cycle = 0;
        std::vector<Event> events;
        std::uint64_t at = 0;
        while (at < 192000) {
            sequencer.processBlock(
                256, kSampleRate, 120.0, 0.0f,
                [&](const bool cycleStart) {
                    if (cycleStart)
                        ++cycle;
                    return cycle <= 1 ? first : second;
                },
                [&](const std::uint32_t frame, const int voice, float) {
                    events.push_back({at + frame, voice, 0.0f});
                });
            at += 256;
        }
        std::sort(events.begin(), events.end());
        CHECK(events.size() == 5);
        if (events.size() == 5) {
            CHECK(events[3].voice == kLaneBassDrum - 1);
            CHECK(events[4].voice == kLaneRimShot - 1);
            CHECK(events[4].frame == 96000);
        }
    }

    // Bad input makes no hits and no crash.
    {
        Sequencer sequencer;
        sequencer.start();
        const Pattern pattern = fourOnTheFloor();
        int hits = 0;
        const auto fetch = [&](bool) { return pattern; };
        const auto emit = [&](std::uint32_t, int, float) { ++hits; };
        sequencer.processBlock(0, kSampleRate, 120.0, 0.0f, fetch, emit);
        sequencer.processBlock(64, 0.0, 120.0, 0.0f, fetch, emit);
        CHECK(hits == 0);
        sequencer.processBlock(64, kSampleRate, NAN, 0.0f, fetch, emit);
        CHECK(hits == 1);
    }

    return test::result("sequencer");
}
