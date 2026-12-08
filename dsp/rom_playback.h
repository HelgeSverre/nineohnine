#pragma once

// The playback hardware that the hi-hat, the crash and the ride share.
//
// Each of these voices reads a 6-bit sample ROM with its own clock. The
// clock sets the pitch: there is no resampling, and the output of the DAC
// is a staircase with one step per clock tick. The chain is:
//
//   address counter -> ROM -> latch -> 6-bit resistor DAC -> 10 uF ->
//   22 ohm -> one transistor as the VCA -> two Sallen-Key low-passes
//   (together a 4-pole Butterworth near 26.8 kHz) -> level stage
//
// Everything up to the VCA output is constant between two clock ticks, so
// the voices compute one value per tick: `DacVca` gives the value of the
// sample, the voice multiplies it with its envelope and accent.
//
// `StepRenderer` turns that staircase into samples at the host rate. The
// method is a band-limited step (BLEP) with the analogue filter folded into
// it: every step of the staircase adds the step response of [a low-pass
// just below the host Nyquist frequency, followed by the two Sallen-Key
// filters] at its exact time between two host samples. The reasons:
//
// - The staircase has images of the sample data around every multiple of
//   the clock rate. The output filter leaves the images below 26.8 kHz in
//   the signal, and they are a part of the sound. The step response keeps
//   every image below the host Nyquist frequency at its true level and
//   removes the rest, so nothing folds back.
// - The images move with the clock, as in the hardware. A resampler with a
//   fixed rate would not do that.
// - The cost is one table row per clock tick and no oversampling. An
//   oversampled hold with a decimator needs a far higher rate for the same
//   rejection, because the spectrum of a staircase falls by only 6 dB per
//   octave.
//
// The renderer has a latency of `kStepLatency` host samples.

#include <vector>

#include "common.h"

namespace nineohnine::dsp::rom {

inline constexpr std::size_t kRomSize = 32768;
using Image = std::array<std::uint8_t, kRomSize>;

// The code of silence. The data is offset binary.
inline constexpr int kSilentCode = 32;

// --- The DAC and the VCA ---------------------------------------------------

inline constexpr double kLogicVolts = 5.0;
// RM0621: six resistors R, 2R ... 32R with R = 5 k. The most significant bit
// has R.
inline constexpr double kDacUnitOhms = 5000.0;
// The output resistance of one 4174 latch output. The service notes do not
// give it. 450 ohms is the value that the Lemus project fitted to recordings
// of a real unit. It makes code 32 land 2.4 % under code 31.
inline constexpr double kLatchOhms = 450.0;
// C157, C127, C128 and R482, R431, R438.
inline constexpr double kCouplingFarads = 10.0e-6;
inline constexpr double kShuntOhms = 22.0;
// The thermal voltage of the VCA transistor at 27 degrees Celsius.
inline constexpr double kThermalVolts = 0.02585;

struct DacNetwork {
    std::array<double, 64> nodeVolts{}; // at the 22 ohm resistor, per code
    double couplingSeconds = 0.0;       // the time constant of the 10 uF
};

constexpr DacNetwork makeDacNetwork() noexcept {
    std::array<double, 6> conductance{};
    double total = 0.0;
    double ohms = kDacUnitOhms;
    for (int bit = 5; bit >= 0; --bit) {
        conductance[static_cast<std::size_t>(bit)] = 1.0 / (ohms + kLatchOhms);
        total += conductance[static_cast<std::size_t>(bit)];
        ohms *= 2.0;
    }
    const double sourceOhms = 1.0 / total;
    const double divider = kShuntOhms / (sourceOhms + kShuntOhms);
    DacNetwork network{};
    for (int code = 0; code < 64; ++code) {
        double sum = 0.0;
        for (int bit = 0; bit < 6; ++bit) {
            if (((code >> bit) & 1) != 0)
                sum += conductance[static_cast<std::size_t>(bit)];
        }
        network.nodeVolts[static_cast<std::size_t>(code)] =
            kLogicVolts * sum / total * divider;
    }
    network.couplingSeconds = kCouplingFarads * (sourceOhms + kShuntOhms);
    return network;
}

inline constexpr DacNetwork kDacNetwork = makeDacNetwork();

// The latch, the DAC, the coupling capacitor and the transfer curve of the
// VCA transistor. The transistor is saturated and works as a conductance in
// proportion to its base current. The current through it is
//
//     I = gain * (exp(V / Vt) - 1)
//
// with V the voltage at the 22 ohm resistor, at most 20 mV. The curve is
// the source of the even harmonics and of the larger positive peaks of the
// hardware. `gain` is the envelope and the accent. The voice applies it.
class DacVca {
public:
    void reset() noexcept {
        code_ = kSilentCode;
        coupling_ = kDacNetwork.nodeVolts[kSilentCode];
        held_ = 0.0;
    }

    // The coupling capacitor sees one clock period per tick.
    void setClockRate(const double hertz) noexcept {
        couplingCoefficient_ =
            onePoleCoefficient(kDacNetwork.couplingSeconds, hertz);
    }

    // The clock has stopped for `seconds`: the capacitor moves to the code
    // that the latch holds.
    void rest(const double seconds) noexcept {
        const double target =
            kDacNetwork.nodeVolts[static_cast<std::size_t>(code_)];
        coupling_ += (target - coupling_) *
                     (1.0 - std::exp(-std::max(seconds, 0.0) /
                                     kDacNetwork.couplingSeconds));
        held_ = transfer(target - coupling_);
    }

    // One clock tick: the latch takes `code`. Returns exp(V / Vt) - 1.
    double latch(const std::uint8_t code) noexcept {
        code_ = code & 63;
        const double volts =
            kDacNetwork.nodeVolts[static_cast<std::size_t>(code_)];
        coupling_ += couplingCoefficient_ * (volts - coupling_);
        held_ = transfer(volts - coupling_);
        return held_;
    }

    // The value of the code that the latch holds now.
    double held() const noexcept { return held_; }

private:
    static double transfer(const double volts) noexcept {
        return std::exp(volts / kThermalVolts) - 1.0;
    }

    int code_ = kSilentCode;
    double coupling_ = kDacNetwork.nodeVolts[kSilentCode];
    double couplingCoefficient_ = 0.0;
    double held_ = 0.0;
};

// --- The output filter -----------------------------------------------------

// SK1: 5.6 k, 5.6 k, 1200 pF, 1000 pF. SK2: 5.6 k, 5.6 k, 2700 pF, 390 pF.
inline constexpr double kFilterOhms = 5600.0;
inline constexpr std::array<double, 2> kFilterFeedbackFarads = {1200.0e-12,
                                                               2700.0e-12};
inline constexpr std::array<double, 2> kFilterGroundFarads = {1000.0e-12,
                                                             390.0e-12};

// The corner frequency of a unity-gain Sallen-Key low-pass with two equal
// resistors: 25.9 kHz and 27.7 kHz.
inline double filterHertz(const std::size_t stage) noexcept {
    return 1.0 / (kTwoPi * kFilterOhms *
                  std::sqrt(kFilterFeedbackFarads[stage] *
                            kFilterGroundFarads[stage]));
}

// Its Q: 0.548 and 1.316.
inline double filterQ(const std::size_t stage) noexcept {
    return 0.5 * std::sqrt(kFilterFeedbackFarads[stage] /
                           kFilterGroundFarads[stage]);
}

// The power gain of the two stages at `hertz`.
inline double filterPowerGain(const double hertz) noexcept {
    double gain = 1.0;
    for (std::size_t stage = 0; stage < 2; ++stage) {
        const double x = hertz / filterHertz(stage);
        const double q = filterQ(stage);
        gain /= (1.0 - x * x) * (1.0 - x * x) + x * x / (q * q);
    }
    return gain;
}

// --- The staircase at the host rate ----------------------------------------

// The low-pass of the step is a sinc with a Kaiser window. It reaches 16
// host samples to each side, which is the latency. Its gain is one half at
// 0.45 times the host rate, it is flat up to 0.36 times the host rate
// (15.9 kHz at 44.1 kHz) and it removes everything above 0.54 times the
// host rate by about 90 dB.
inline constexpr int kStepLatency = 16;
inline constexpr double kStepCutoff = 0.45; // cycles per host sample
inline constexpr double kStepKaiserBeta = 9.0;
// The table holds the step response at this number of positions between two
// host samples. The renderer interpolates between two positions.
inline constexpr int kStepPhases = 128;
// The table follows the ringing of the Sallen-Key filters for this time
// after the low-pass has settled. The slower filter has fallen by 115 dB.
inline constexpr double kFilterTailSeconds = 200.0e-6;

// The modified Bessel function of the first kind and order zero.
inline double besselI0(const double x) noexcept {
    double sum = 1.0;
    double term = 1.0;
    for (int k = 1; k < 64; ++k) {
        term *= (0.5 * x / k) * (0.5 * x / k);
        sum += term;
        if (term < 1e-18 * sum)
            break;
    }
    return sum;
}

class StepRenderer {
public:
    // Builds the table of the step response for the host rate. Allocates.
    void prepare(const double sampleRate) {
        const int tailSamples =
            static_cast<int>(std::ceil(kFilterTailSeconds * sampleRate));
        taps_ = 2 * kStepLatency + tailSamples;
        const std::size_t taps = static_cast<std::size_t>(taps_);
        const std::size_t points = taps * kStepPhases + 1;

        // The step response of the windowed sinc at kStepPhases points per
        // host sample: the running integral of its impulse response.
        const std::size_t sincPoints =
            static_cast<std::size_t>(2 * kStepLatency * kStepPhases) + 1;
        std::vector<double> step(points, 1.0);
        double previous = 0.0;
        double integral = 0.0;
        for (std::size_t i = 0; i < sincPoints; ++i) {
            const double t =
                static_cast<double>(i) / kStepPhases - kStepLatency;
            const double x = kTwoPi * kStepCutoff * t;
            const double sinc = std::abs(x) < 1e-9 ? 1.0 : std::sin(x) / x;
            const double u = t / kStepLatency;
            const double window = besselI0(
                kStepKaiserBeta * std::sqrt(std::max(0.0, 1.0 - u * u)));
            const double impulse = sinc * window;
            if (i > 0)
                integral += 0.5 * (previous + impulse);
            previous = impulse;
            step[i] = integral;
        }
        for (std::size_t i = 0; i < sincPoints; ++i)
            step[i] /= integral;

        // The two Sallen-Key stages, run at kStepPhases times the host rate.
        // At that rate the trapezoidal integrators are exact enough.
        const double fineRate = sampleRate * kStepPhases;
        for (std::size_t stage = 0; stage < 2; ++stage) {
            const double g = std::tan(kPi * filterHertz(stage) / fineRate);
            const double k = 1.0 / filterQ(stage);
            const double a1 = 1.0 / (1.0 + g * (g + k));
            const double a2 = g * a1;
            const double a3 = g * a2;
            double s1 = 0.0;
            double s2 = 0.0;
            for (double& value : step) {
                const double v3 = value - s2;
                const double v1 = a1 * s1 + a2 * v3;
                const double v2 = s2 + a2 * s1 + a3 * v3;
                s1 = 2.0 * v1 - s1;
                s2 = 2.0 * v2 - s2;
                value = v2;
            }
        }

        // Row p holds the response at the times j + p / kStepPhases, minus
        // its final value, for the host samples j.
        table_.assign((kStepPhases + 1) * taps, 0.0f);
        for (std::size_t phase = 0; phase <= kStepPhases; ++phase) {
            for (std::size_t j = 0; j < taps; ++j) {
                const std::size_t point = j * kStepPhases + phase;
                table_[phase * taps + j] = point < points
                    ? static_cast<float>(step[point] - 1.0)
                    : 0.0f;
            }
        }

        std::size_t size = 1;
        while (size < taps)
            size *= 2;
        ring_.assign(size, 0.0f);
        reset();
    }

    void reset() noexcept {
        std::fill(ring_.begin(), ring_.end(), 0.0f);
        position_ = 0;
        pending_ = 0;
        level_ = 0.0f;
    }

    // The staircase changes to `value` at `position` inside the host sample
    // that the next call of next() ends: 0 is the time of the previous
    // output sample, 1 the time of the next one.
    void step(const double position, const float value) noexcept {
        const float delta = value - level_;
        if (delta == 0.0f || ring_.empty())
            return;
        level_ = value;
        const double scaled =
            (1.0 - std::clamp(position, 0.0, 1.0)) * kStepPhases;
        const int phase = std::min(static_cast<int>(scaled), kStepPhases - 1);
        const float fraction = static_cast<float>(scaled - phase);
        const std::size_t taps = static_cast<std::size_t>(taps_);
        const float* const low =
            table_.data() + static_cast<std::size_t>(phase) * taps;
        const float* const high = low + taps;
        const float lowGain = delta * (1.0f - fraction);
        const float highGain = delta * fraction;
        const std::size_t first = std::min(taps, ring_.size() - position_);
        float* target = ring_.data() + position_;
        for (std::size_t j = 0; j < first; ++j)
            target[j] += lowGain * low[j] + highGain * high[j];
        target = ring_.data();
        for (std::size_t j = first; j < taps; ++j)
            target[j - first] += lowGain * low[j] + highGain * high[j];
        pending_ = taps_;
    }

    // The next output sample.
    float next() noexcept {
        if (ring_.empty())
            return 0.0f;
        const float output = level_ + ring_[position_];
        ring_[position_] = 0.0f;
        position_ = (position_ + 1) & (ring_.size() - 1);
        if (pending_ > 0)
            --pending_;
        return output;
    }

    // True when every step has settled: the output equals the staircase.
    bool settled() const noexcept { return pending_ == 0; }

private:
    std::vector<float> table_;
    std::vector<float> ring_;
    std::size_t position_ = 0;
    int taps_ = 0;
    int pending_ = 0;
    float level_ = 0.0f;
};

// --- Small parts at the host rate ------------------------------------------

// The gain g / (1 + g) of a one-pole filter with the corner `hertz`.
inline double onePoleGain(const double hertz,
                          const double sampleRate) noexcept {
    const double g =
        std::tan(kPi * std::clamp(hertz, 0.01, 0.49 * sampleRate) / sampleRate);
    return g / (1.0 + g);
}

struct OnePole {
    double state = 0.0;

    double lowpass(const double input, const double gain) noexcept {
        const double v = (input - state) * gain;
        const double low = v + state;
        state = low + v;
        return low;
    }

    // Keeps the state out of the denormal range when the input is silent.
    void flush() noexcept {
        if (std::abs(state) < 1e-20)
            state = 0.0;
    }
};

// The gain of the accent. The base of the PNP pair that feeds the VCA takes
// the accent voltage, so the gain is exponential: a fixed number of decibels
// per code of the accent DAC. `level` is code / 63. The gain is 1 at the
// level of an accented step.
inline double accentGain(const float level,
                         const double decibelsPerCode) noexcept {
    const double codes =
        63.0 * static_cast<double>(clamp01(level) - kLevelAccent);
    return std::pow(10.0, decibelsPerCode * codes / 20.0);
}

// The host rates that the voices accept.
inline double usableSampleRate(const double sampleRate) noexcept {
    if (!std::isfinite(sampleRate))
        return 44100.0;
    return std::clamp(sampleRate, 8000.0, 768000.0);
}

} // namespace nineohnine::dsp::rom
