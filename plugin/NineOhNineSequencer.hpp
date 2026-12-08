#pragma once

// The step sequencer. It follows the timing of the hardware firmware:
//
// - The clock has 48 ticks for each quarter note. A step is 12, 6, 16 or 8
//   ticks long (16th, 32nd, 8th triplet, 16th triplet).
// - Shuffle makes every second step late by `shuffle` ticks at the 16th
//   scale and by half of that, rounded down, at the 32nd scale. The triplet
//   scales have no shuffle. With shuffle 6 the 16th scale has a swing of
//   exactly 75 %.
// - A flam step plays a grace note at the normal level and then the main
//   hit at the accent level. The time between them is 20 ms for flam 1 and
//   4 ms more for each higher setting, up to 48 ms. It does not depend on
//   the tempo. With flam 0 a flam step is an accented step.
// - The level of a hit is the code of the accent DAC of the hardware: 10
//   for a normal step and 21 for an accented step. A step on the Total
//   Accent lane adds up to 26, as the Total Accent knob says. The code is
//   sent as a fraction of 63.
//
// processBlock() does not allocate, lock, or call the system. The class
// does not depend on the plugin framework.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "Pattern.hpp"

namespace nineohnine::plugin {

class Sequencer {
public:
    // The time between the two hits of a flam step, in seconds.
    static constexpr double flamSeconds(const int flam) noexcept {
        return flam <= 0 ? 0.0 : (20.0 + 4.0 * (flam - 1)) / 1000.0;
    }

    // The delay of step `step`, from 0, in ticks.
    static constexpr int shuffleTicks(const Pattern& pattern,
                                      const int step) noexcept {
        if (step % 2 == 0)
            return 0;
        if (pattern.scale == kScale16th)
            return pattern.shuffle;
        if (pattern.scale == kScale32nd)
            return pattern.shuffle / 2;
        return 0;
    }

    // The level of a hit as a fraction of the accent DAC range.
    static float hitLevel(const bool accented, const bool totalAccent,
                          const float totalAccentKnob) noexcept {
        const float knob = std::isfinite(totalAccentKnob)
                               ? std::clamp(totalAccentKnob, 0.0f, 1.0f)
                               : 0.0f;
        const float code = (accented ? 21.0f : 10.0f) +
                           (totalAccent ? 26.0f * knob : 0.0f);
        return code / 63.0f;
    }

    void reset() noexcept {
        running_ = false;
        step_ = -1;
        nextStep_ = 0;
        ticksUntilStep_ = 0.0;
        cycles_ = 0;
        for (Pending& pending : pending_)
            pending.voice = -1;
    }

    bool running() const noexcept { return running_; }
    // The step that played last, from 0, or -1 when the sequencer is
    // stopped.
    int step() const noexcept { return running_ ? step_ : -1; }
    // The number of pattern starts since start().
    std::uint32_t cycles() const noexcept { return cycles_; }

    // Starts at step 1. The first step plays in the next block, at frame 0.
    void start() noexcept {
        running_ = true;
        step_ = -1;
        nextStep_ = 0;
        ticksUntilStep_ = 0.0;
        cycles_ = 0;
    }

    // Stops. Hits of a flam that were already due still play.
    void stop() noexcept {
        running_ = false;
        step_ = -1;
    }

    // Moves the sequencer to the song position `ticks`, counted from the
    // start of the song. The pattern repeats from the start of the song.
    void locate(const double ticks, const Pattern& pattern) noexcept {
        const int ticksPerStep = kTicksPerStep[pattern.scale % kScaleCount];
        const int lastStep = std::clamp<int>(pattern.lastStep, 1, kStepCount);
        const double length = static_cast<double>(lastStep * ticksPerStep);
        double position =
            std::isfinite(ticks) && ticks > 0.0 ? std::fmod(ticks, length) : 0.0;
        // A position that is a hair before a step, from rounding in the
        // host, must not skip that step.
        const double tolerance = 1.0e-6;
        for (int step = 0; step < lastStep; ++step) {
            const double at = static_cast<double>(
                step * ticksPerStep + shuffleTicks(pattern, step));
            if (at + tolerance >= position) {
                nextStep_ = step;
                ticksUntilStep_ = std::max(0.0, at - position);
                step_ = step - 1;
                return;
            }
        }
        nextStep_ = 0;
        ticksUntilStep_ = std::max(0.0, length - position);
        step_ = lastStep - 1;
    }

    // Plays `frames` frames.
    //
    // `fetch(bool cycleStart)` returns the pattern to play as a `Pattern`.
    // The sequencer calls it once at the start of the block and once more
    // before each first step of the pattern, with `cycleStart` true. The
    // caller changes to another pattern only in a call with `cycleStart`.
    //
    // `emit(frame, voice, level)` receives each hit. `voice` is the lane
    // minus 1. The hits do not arrive in the order of their frames: the
    // second hit of a flam can come before the hits of an earlier frame.
    template <typename Fetch, typename Emit>
    void processBlock(const std::uint32_t frames, const double sampleRate,
                      const double bpm, const float totalAccentKnob,
                      Fetch&& fetch, Emit&& emit) noexcept {
        if (frames == 0 || !(sampleRate > 0.0))
            return;

        // The second hits of flam steps.
        for (Pending& pending : pending_) {
            if (pending.voice < 0)
                continue;
            if (pending.frames < static_cast<double>(frames)) {
                emit(static_cast<std::uint32_t>(std::max(0.0, pending.frames)),
                     pending.voice, pending.level);
                pending.voice = -1;
            } else {
                pending.frames -= static_cast<double>(frames);
            }
        }

        if (!running_)
            return;

        const double tempo =
            std::isfinite(bpm) ? std::clamp(bpm, 20.0, 400.0) : 120.0;
        const double ticksPerFrame =
            tempo * kTicksPerQuarter / (60.0 * sampleRate);
        Pattern pattern = fetch(false);
        double frame = 0.0;

        while (true) {
            const double due = frame + ticksUntilStep_ / ticksPerFrame;
            // A step sounds at the first frame that is not before its
            // time. The tolerance keeps a step that is due exactly on a
            // frame on that frame, in spite of rounding.
            const double at = std::max(0.0, std::ceil(due - 1.0e-6));
            if (!(at < static_cast<double>(frames))) {
                // The rest can be a fraction of a frame below zero: the
                // step then plays on the first frame of the next block and
                // the steps after it keep their exact times.
                ticksUntilStep_ -=
                    (static_cast<double>(frames) - frame) * ticksPerFrame;
                return;
            }
            frame = due;

            if (nextStep_ == 0) {
                pattern = fetch(true);
                ++cycles_;
            }
            const int lastStep =
                std::clamp<int>(pattern.lastStep, 1, kStepCount);
            if (nextStep_ >= lastStep)
                nextStep_ = 0;
            const int step = nextStep_;
            step_ = step;
            playStep(pattern, step, static_cast<std::uint32_t>(at),
                     sampleRate, totalAccentKnob, frames, emit);

            // The time to the next step. A shuffled step is late, so the
            // step before it is longer and the step itself is shorter.
            const int ticksPerStep = kTicksPerStep[pattern.scale % kScaleCount];
            const int next = step + 1 < lastStep ? step + 1 : 0;
            const int nextDelay = next == 0 ? 0 : shuffleTicks(pattern, next);
            ticksUntilStep_ = static_cast<double>(
                ticksPerStep + nextDelay - shuffleTicks(pattern, step));
            nextStep_ = next;
        }
    }

private:
    struct Pending {
        int voice = -1;
        float level = 0.0f;
        double frames = 0.0;
    };

    template <typename Emit>
    void playStep(const Pattern& pattern, const int step,
                  const std::uint32_t frame, const double sampleRate,
                  const float totalAccentKnob, const std::uint32_t frames,
                  Emit&& emit) noexcept {
        const auto s = static_cast<std::size_t>(step);
        const bool totalAccent = pattern.steps[kLaneAccent][s] != kStepOff;
        for (int lane = 1; lane < kLaneCount; ++lane) {
            const std::uint8_t value =
                pattern.steps[static_cast<std::size_t>(lane)][s];
            if (value == kStepOff)
                continue;
            const int voice = lane - 1;
            if (value == kStepFlam && pattern.flam > 0) {
                emit(frame, voice,
                     hitLevel(false, totalAccent, totalAccentKnob));
                const double delay =
                    flamSeconds(pattern.flam) * sampleRate;
                const float level =
                    hitLevel(true, totalAccent, totalAccentKnob);
                const double at = static_cast<double>(frame) + delay;
                if (at < static_cast<double>(frames)) {
                    emit(static_cast<std::uint32_t>(at), voice, level);
                } else {
                    schedule(voice, level, at - static_cast<double>(frames));
                }
            } else {
                emit(frame, voice,
                     hitLevel(value != kStepNormal, totalAccent,
                              totalAccentKnob));
            }
        }
    }

    void schedule(const int voice, const float level,
                  const double frames) noexcept {
        for (Pending& pending : pending_) {
            if (pending.voice < 0) {
                pending.voice = voice;
                pending.level = level;
                pending.frames = frames;
                return;
            }
        }
        // All slots are in use. The hit is lost; that needs more than one
        // flam for each voice in less than 48 ms.
    }

    bool running_ = false;
    int step_ = -1;
    int nextStep_ = 0;
    double ticksUntilStep_ = 0.0;
    std::uint32_t cycles_ = 0;
    std::array<Pending, 2 * kVoiceCount> pending_{};
};

} // namespace nineohnine::plugin
