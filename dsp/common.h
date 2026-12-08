#pragma once

// Parts that every voice uses: the noise generator, a decimator for
// oversampled voices, and small helpers.
//
// Voice contract. Each voice in dsp/ is one class with these members:
//
//   struct Params { ... };            knob positions, 0 to 1
//   void prepare(double sampleRate);  may allocate; not on the audio thread
//   void reset() noexcept;            silence, all state cleared
//   void setParams(const Params&) noexcept;
//   void trigger(float level) noexcept;
//   float process() noexcept;         one sample at the host rate
//
// `level` is the accent voltage of the hardware as a fraction of its 6-bit
// DAC range: code / 63. The sequencer sends 10/63 for a normal step, 21/63
// for an accented step and up to 47/63 with Total Accent. A voice maps the
// level to its amplitude the way its circuit does. The pitch envelopes do
// not depend on the level.
//
// The output is the signal at the voice's level pot, before that pot. An
// accented hit (level 21/63) with the knobs at their centre peaks near 0.5.
// The output is finite for every input. A voice oversamples inside process()
// when its circuit needs it.
//
// Extended parameters have a stock position. At that position the voice
// equals the hardware circuit. The position is 0.5 unless the Params struct
// says something else.
//
// prepare() may allocate. The other functions do not allocate, lock, or call
// the system.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nineohnine::dsp {

inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kTwoPi = 2.0 * kPi;

// The level of a normal step, an accented step, and the highest level the
// sequencer sends, as fractions of the accent DAC range.
inline constexpr float kLevelNormal = 10.0f / 63.0f;
inline constexpr float kLevelAccent = 21.0f / 63.0f;
inline constexpr float kLevelMaximum = 47.0f / 63.0f;

inline float finiteOr(const float value, const float fallback) noexcept {
    return std::isfinite(value) ? value : fallback;
}

inline float clamp01(const float value) noexcept {
    return std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : 0.0f;
}

// The value between `low` and `high` at `position` on an exponential scale.
inline double exponentialMap(const double low, const double high,
                             const double position) noexcept {
    return low * std::pow(high / low, position);
}

// The coefficient of a one-pole filter with the time constant `seconds`:
// y += k * (x - y).
inline double onePoleCoefficient(const double seconds,
                                 const double sampleRate) noexcept {
    if (!(seconds > 0.0) || !(sampleRate > 0.0))
        return 1.0;
    return 1.0 - std::exp(-1.0 / (seconds * sampleRate));
}

// The noise generator of the hardware: a 31-bit shift register with the
// feedback x^31 + x^13 + 1, clocked at about 320 kHz. The output is the
// mean of the bits that the register produced during one output sample,
// from -1 to 1.
class Noise {
public:
    void prepare(const double sampleRate, const std::uint32_t seed = 0x2A5F01u,
                 const double clockRate = 320000.0) noexcept {
        clocksPerSample_ = sampleRate > 0.0 ? clockRate / sampleRate : 1.0;
        seed_ = (seed & 0x7fffffffu) != 0u ? (seed & 0x7fffffffu) : 1u;
        reset();
    }

    // Starts the sequence again, so that a reset voice makes the same
    // sound each time.
    void reset() noexcept {
        state_ = seed_;
        phase_ = 0.0;
    }

    float next() noexcept {
        phase_ += clocksPerSample_;
        int clocks = static_cast<int>(phase_);
        phase_ -= clocks;
        if (clocks < 1) {
            // The register did not move in this sample: hold its output.
            return (state_ & 1u) != 0u ? 1.0f : -1.0f;
        }
        clocks = std::min(clocks, 64);
        int sum = 0;
        for (int i = 0; i < clocks; ++i) {
            const std::uint32_t bit = ((state_ >> 30) ^ (state_ >> 12)) & 1u;
            state_ = ((state_ << 1) | bit) & 0x7fffffffu;
            sum += bit != 0u ? 1 : -1;
        }
        return static_cast<float>(sum) / static_cast<float>(clocks);
    }

private:
    double clocksPerSample_ = 1.0;
    double phase_ = 0.0;
    std::uint32_t seed_ = 1u;
    std::uint32_t state_ = 1u;
};

// Brings an oversampled signal back to the host rate. `Factor` is 2 or 4.
// Call push() Factor times, then read(). The filter is a windowed sinc with
// its cutoff just below the host Nyquist frequency.
template <int Factor>
class Decimator {
public:
    static constexpr int kTaps = 16 * Factor + 1;

    Decimator() noexcept {
        const double cutoff = 0.45 / Factor; // cycles per oversampled sample
        const int centre = (kTaps - 1) / 2;
        double sum = 0.0;
        for (int i = 0; i < kTaps; ++i) {
            const double t = static_cast<double>(i - centre);
            const double sinc = t == 0.0 ? 2.0 * cutoff
                                         : std::sin(kTwoPi * cutoff * t) /
                                               (kPi * t);
            const double window =
                0.42 - 0.5 * std::cos(kTwoPi * i / (kTaps - 1)) +
                0.08 * std::cos(2.0 * kTwoPi * i / (kTaps - 1));
            taps_[static_cast<std::size_t>(i)] = sinc * window;
            sum += sinc * window;
        }
        for (double& tap : taps_)
            tap /= sum;
        reset();
    }

    void reset() noexcept {
        history_.fill(0.0);
        position_ = 0;
    }

    // The history is stored twice, so that read() takes it from one
    // contiguous range.
    void push(const double sample) noexcept {
        history_[position_] = sample;
        history_[position_ + kLength] = sample;
        if (++position_ == kLength)
            position_ = 0;
    }

    float read() const noexcept {
        double sum = 0.0;
        const double* const history = history_.data() + position_;
        for (std::size_t i = 0; i < kLength; ++i)
            sum += taps_[i] * history[i];
        return static_cast<float>(sum);
    }

private:
    static constexpr std::size_t kLength = static_cast<std::size_t>(kTaps);
    std::array<double, kTaps> taps_{};
    std::array<double, 2 * kTaps> history_{};
    std::size_t position_ = 0;
};

} // namespace nineohnine::dsp
