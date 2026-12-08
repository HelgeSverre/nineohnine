#pragma once

// The effects of the Extended mode. The hardware has none of them.
//
//   Ducker       a gain that the bass drum pulls down and that then returns
//   PingPongDelay  a delay in time with the tempo; its repeats change sides
//   Compressor   a stereo compressor for the mix
//   Drive        a soft limit for the mix
//
// At its default position each effect does not change the signal.
//
// prepare() may allocate. The other functions do not allocate, lock, or call
// the system.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include "common.h"

namespace nineohnine::dsp {

// The gain of the ducked voices. A trigger pulls the envelope to 1 in about
// 1 ms. Then the envelope falls with the release time. The gain is
// 1 - amount * envelope.
class Ducker {
public:
    void prepare(const double sampleRate) noexcept {
        sampleRate_ = sampleRate;
        attack_ = onePoleCoefficient(0.0004, sampleRate);
        setRelease(0.5f);
    }

    void reset() noexcept {
        envelope_ = 0.0;
        rising_ = false;
    }

    // `position` 0 to 1: 40 ms to 400 ms, 126 ms at the centre.
    void setRelease(const float position) noexcept {
        const double seconds = 0.04 * std::pow(10.0, clamp01(position));
        release_ = std::exp(-1.0 / (seconds * sampleRate_));
    }

    void trigger() noexcept { rising_ = true; }

    // The envelope of this sample, 0 to 1.
    double process() noexcept {
        if (rising_) {
            envelope_ += attack_ * (1.05 - envelope_);
            if (envelope_ >= 1.0) {
                envelope_ = 1.0;
                rising_ = false;
            }
        } else {
            envelope_ *= release_;
            if (envelope_ < 1.0e-9)
                envelope_ = 0.0;
        }
        return envelope_;
    }

private:
    double sampleRate_ = 48000.0;
    double attack_ = 1.0;
    double release_ = 0.0;
    double envelope_ = 0.0;
    bool rising_ = false;
};

// Two delay lines in a ring. The input goes into the first line. The first
// line is the left output and feeds the second line. The second line is the
// right output and feeds the first line through the feedback gain. So the
// first repeat is on the left, the second on the right, and so on.
//
// A high-pass and a low-pass filter stand before the first line. Each
// repeat passes them once more, so the repeats get thinner.
class PingPongDelay {
public:
    // The longest delay: a quarter note at 37 BPM.
    static constexpr double kMaximumSeconds = 1.65;

    void prepare(const double sampleRate) {
        sampleRate_ = sampleRate;
        const auto length =
            static_cast<std::size_t>(std::ceil(sampleRate * kMaximumSeconds)) +
            4;
        lines_[0].assign(length, 0.0);
        lines_[1].assign(length, 0.0);
        glide_ = onePoleCoefficient(0.08, sampleRate);
        setTone(0.5f);
        reset();
    }

    void reset() noexcept {
        for (auto& line : lines_)
            std::fill(line.begin(), line.end(), 0.0);
        position_ = 0;
        delay_ = delayTarget_;
        highPassState_ = 0.0;
        lowPassState_ = 0.0;
    }

    void setTime(const double seconds) noexcept {
        if (lines_[0].empty())
            return;
        const double samples =
            (std::isfinite(seconds) ? seconds : 0.25) * sampleRate_;
        delayTarget_ = std::clamp(
            samples, 1.0, static_cast<double>(lines_[0].size() - 3));
    }

    // `position` 0 to 1: the share of each repeat that returns, 0 to 0.9.
    void setFeedback(const float position) noexcept {
        feedback_ = 0.9 * clamp01(position);
    }

    // `position` 0 to 1: from dark (100 Hz to 3 kHz) to thin (1.2 kHz to
    // 12 kHz). The centre is 350 Hz to 6 kHz.
    void setTone(const float position) noexcept {
        const double p = clamp01(position);
        const double pi = 3.141592653589793;
        highPass_ = onePoleCoefficient(
            1.0 / (2.0 * pi * 100.0 * std::pow(12.0, p)), sampleRate_);
        lowPass_ = onePoleCoefficient(
            1.0 / (2.0 * pi * 3000.0 * std::pow(4.0, p)), sampleRate_);
    }

    // One sample. The result is the repeats only, left and right.
    std::array<double, 2> process(const double input) noexcept {
        if (lines_[0].empty())
            return {0.0, 0.0};
        delay_ += glide_ * (delayTarget_ - delay_);
        const double left = read(lines_[0]);
        const double right = read(lines_[1]);

        double sample = input + feedback_ * right;
        highPassState_ += highPass_ * (sample - highPassState_);
        sample -= highPassState_;
        lowPassState_ += lowPass_ * (sample - lowPassState_);
        sample = lowPassState_;
        if (!(std::abs(sample) > 1.0e-18) || !std::isfinite(sample))
            sample = 0.0;
        if (!(std::abs(highPassState_) > 1.0e-18))
            highPassState_ = 0.0;
        if (!(std::abs(lowPassState_) > 1.0e-18))
            lowPassState_ = 0.0;

        lines_[0][position_] = sample;
        lines_[1][position_] = left;
        position_ = position_ + 1 == lines_[0].size() ? 0 : position_ + 1;
        return {left, right};
    }

private:
    // The sample that is delay_ samples old, between two stored samples.
    double read(const std::vector<double>& line) const noexcept {
        const std::size_t size = line.size();
        const auto whole = static_cast<std::size_t>(delay_);
        const double fraction = delay_ - static_cast<double>(whole);
        const std::size_t newer = (position_ + size - whole) % size;
        const std::size_t older = (newer + size - 1) % size;
        return line[newer] + fraction * (line[older] - line[newer]);
    }

    double sampleRate_ = 48000.0;
    std::array<std::vector<double>, 2> lines_;
    std::size_t position_ = 0;
    double delay_ = 1.0;
    double delayTarget_ = 1.0;
    double glide_ = 1.0;
    double feedback_ = 0.0;
    double highPass_ = 0.0;
    double lowPass_ = 1.0;
    double highPassState_ = 0.0;
    double lowPassState_ = 0.0;
};

// A stereo compressor. Both channels get the same gain, from the louder
// channel. The detector follows a peak in 3 ms and falls in 150 ms, so the
// start of a bass drum passes before the gain falls.
//
// One control. From 0 to a quarter of its range the ratio rises from 1 to 4;
// over the whole range the threshold falls from +6 dB to -24 dB, where 0 dB
// is the level 1. A quarter of the reduction of a 0 dB signal is given back
// as gain. At 0 the gain is exactly 1.
class Compressor {
public:
    void prepare(const double sampleRate) noexcept {
        attack_ = onePoleCoefficient(0.003, sampleRate);
        release_ = onePoleCoefficient(0.150, sampleRate);
    }

    void reset() noexcept { level_ = 0.0; }

    // The gain for the sample pair, with the control at `amount`, 0 to 1.
    double process(const double left, const double right,
                   const double amount) noexcept {
        const double peak = std::max(std::abs(left), std::abs(right));
        const double input = std::isfinite(peak) ? peak : 0.0;
        level_ += (input > level_ ? attack_ : release_) * (input - level_);
        if (!(amount > 0.0))
            return 1.0;
        const double slope = 0.75 * std::min(1.0, amount * 4.0);
        const double threshold = 6.0 - 30.0 * std::min(1.0, amount);
        const double levelDb = 20.0 * std::log10(std::max(level_, 1.0e-6));
        // A knee of 6 dB around the threshold.
        const double over = levelDb - threshold;
        double excess = 0.0;
        if (over >= 3.0)
            excess = over;
        else if (over > -3.0)
            excess = (over + 3.0) * (over + 3.0) / 12.0;
        const double makeup = 0.25 * slope * std::max(0.0, -threshold);
        return std::pow(10.0, (makeup - slope * excess) / 20.0);
    }

private:
    double attack_ = 1.0;
    double release_ = 1.0;
    double level_ = 0.0;
};

// A soft limit: tanh(k x) / k, with a gain that returns a part of the lost
// level. k rises with the square of the control, to 4. The curve is
// evaluated as the mean between two samples (the difference of its
// integral, ln cosh), which removes most of the aliasing and delays the
// signal by half a sample. At 0 the signal passes unchanged.
class Drive {
public:
    void reset() noexcept {
        previous_ = 0.0;
        wasActive_ = false;
    }

    double process(const double input, const double amount) noexcept {
        const double x = std::isfinite(input) ? input : 0.0;
        const double k = 4.0 * amount * amount;
        if (!(k > 1.0e-4)) {
            previous_ = x;
            wasActive_ = false;
            return x;
        }
        // Both ends of the step use the k of this sample. With the
        // integral of the last sample stored, a k that moves would put the
        // difference of two curves into the output: a loud crackle while
        // the control turns.
        const double u = k * x;
        const double v = k * previous_;
        double result;
        if (!wasActive_ || std::abs(u - v) < 1.0e-6)
            result = std::tanh(0.5 * (u + v)) / k;
        else
            result = (logCosh(u) - logCosh(v)) / (k * (u - v));
        previous_ = x;
        wasActive_ = true;
        return result * std::sqrt(k / std::tanh(k));
    }

private:
    // ln cosh u. The series is exact enough below 0.25 and keeps the
    // digits that the closed form loses there.
    static double logCosh(const double u) noexcept {
        const double a = std::abs(u);
        if (a < 0.25) {
            const double s = u * u;
            return s * (0.5 +
                        s * (-1.0 / 12.0 +
                             s * (1.0 / 45.0 +
                                  s * (-17.0 / 2520.0 + s * 31.0 / 14175.0))));
        }
        return a + std::log1p(std::exp(-2.0 * a)) - 0.6931471805599453;
    }

    double previous_ = 0.0;
    bool wasActive_ = false;
};

} // namespace nineohnine::dsp
