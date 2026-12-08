#pragma once

// The crash and the ride. The two circuits are equal except for the ROM,
// one resistor of the envelope and the wiring of the counter. Each plays
// all 32,768 samples of its ROM once. rom_playback.h describes the path
// from the ROM to the output.
//
// TUNE sets the rate of the sample clock, from 28 kHz to 54 kHz (crash) or
// 56 kHz (ride). The counter still steps through every address, so pitch
// and length change together: 1.17 s to 0.6 s.
//
// The envelope is not a capacitor. The bits 9 to 14 of the address counter
// drive a second 6-bit DAC, and its current sets the gain of the VCA. The
// gain falls in 64 steps of 512 samples and reaches zero in the last step.
// So the envelope lasts exactly as long as the sample at every TUNE. A new
// trigger resets the counter, and the envelope with it.
//
// Where the service notes and measurements of real units disagree, this
// file follows the measurements (the Lemus project, on the AudioRealism
// recordings of one unit):
//
// - The clock. The formula for the oscillator with the values of its parts
//   gives rates that are 28 % too high and a range of 2.47 to 1. The unit
//   has a range of 1.92 to 1 (crash) with flat zones at both ends of the
//   pot. `kClockHertz` is the measured rate at 11 positions.
// - The shape of the envelope. The notes call it "anti-log", a falling
//   exponential. The circuit gives a straight line, and the unit follows
//   ((63 - step) / 63) ^ 1.10 for the crash. An exponential does not fit.
//   The exponent of the ride, 1.07, is fitted to four measured points.
// - The level of the ride. The resistors give 4.7 dB under the crash, the
//   unit gave 6.65 dB.
// - The accent. The parts give 0.535 dB per code of the accent DAC. The
//   unit gave 8.2 dB (crash) and 7.6 dB (ride) for 15 codes.
//
// The extended parameter `decay` shortens the envelope. At 1 the gain
// reaches zero at the end of the sample, as in the hardware. Below 1 it
// runs through the same 64 steps sooner, with shorter steps, down to 1/16
// of the sample at 0. The voice stops there.
//
// The output has a latency of latencySamples().

#include "common.h"
#include "rom_data.generated.h"
#include "rom_playback.h"

namespace nineohnine::dsp {

class Cymbal {
public:
    enum class Kind { Crash, Ride };

    struct Params {
        float tune = 0.5f; // 909 TUNE: the sample clock over the hardware
                           // range
        float decay = 1.0f; // extended: 1 = stock (the full sample length),
                            // lower is shorter
    };

    static constexpr int kSamples = 0x8000;
    // The envelope DAC takes the counter bits from this one up.
    static constexpr int kEnvelopeShift = 9;
    static constexpr int kEnvelopeSteps = 63;

    explicit Cymbal(const Kind kind) noexcept
        : kind_(kind), rom_(kind == Kind::Crash ? &kCrashRom : &kRideRom) {}

    // The sample clock for a position of the TUNE knob. The period is
    // close to a straight line between the measured positions, so the
    // function interpolates the period.
    static double clockHertz(const Kind kind, const float tune) noexcept {
        const auto& table = kClockHertz[kind == Kind::Crash ? 0 : 1];
        const double position =
            10.0 * static_cast<double>(clamp01(finiteOr(tune, 0.5f)));
        const std::size_t index =
            std::min(static_cast<std::size_t>(position), std::size_t{9});
        const double fraction = position - static_cast<double>(index);
        const double period =
            1.0 / table[index] +
            fraction * (1.0 / table[index + 1] - 1.0 / table[index]);
        return 1.0 / period;
    }

    void prepare(const double sampleRate) {
        sampleRate_ = rom::usableSampleRate(sampleRate);
        renderer_.prepare(sampleRate_);
        reset();
        update();
    }

    void reset() noexcept {
        renderer_.reset();
        dac_.reset();
        highpass_ = rom::OnePole{};
        running_ = false;
        counter_ = 0;
        nextTick_ = 0.0;
        restSamples_ = 0.0;
        envelopeStep_ = -1;
        envelope_ = 0.0;
        accent_ = 1.0;
    }

    void setParams(const Params& params) noexcept {
        params_.tune = clamp01(finiteOr(params.tune, 0.5f));
        params_.decay = clamp01(finiteOr(params.decay, 1.0f));
        update();
    }

    void trigger(const float level) noexcept {
        if (sampleRate_ <= 0.0)
            return;
        if (!running_) {
            // The oscillator is gated. It starts with the trigger, and the
            // latch takes the first sample 1.5 clock periods later. When
            // the voice runs, the oscillator keeps its phase.
            dac_.rest(restSamples_ / sampleRate_);
            nextTick_ = 1.5 * period_;
        }
        running_ = true;
        counter_ = 0;
        const bool crash = kind_ == Kind::Crash;
        accent_ = kOutputScale * (crash ? 1.0 : kRideGain) *
                  rom::accentGain(level, crash ? kCrashAccentDecibelsPerCode
                                               : kRideAccentDecibelsPerCode);
        // The envelope DAC shows step 0 at once: the VCA opens on the code
        // that the latch still holds.
        envelopeStep_ = 0;
        envelope_ = 1.0;
        renderer_.step(0.0, static_cast<float>(accent_ * dac_.held()));
    }

    float process() noexcept {
        if (running_) {
            while (running_ && nextTick_ <= 1.0) {
                tick(nextTick_);
                nextTick_ += period_;
            }
            nextTick_ -= 1.0;
        } else {
            restSamples_ += 1.0;
            if (renderer_.settled())
                highpass_.flush();
        }
        double signal = static_cast<double>(renderer_.next());
        signal -= highpass_.lowpass(signal, highpassGain_);
        if (!std::isfinite(signal)) {
            reset();
            return 0.0f;
        }
        return static_cast<float>(signal);
    }

    // The delay of the output in host samples.
    int latencySamples() const noexcept { return rom::kStepLatency; }

private:
    // The measured sample clock at TUNE 0, 10 ... 100 %: crash, ride.
    static constexpr std::array<std::array<double, 11>, 2> kClockHertz = {{
        {28060.0, 28375.0, 30135.0, 32370.0, 34275.0, 36680.0, 38980.0,
         42075.0, 46610.0, 51945.0, 53835.0},
        {28065.0, 28585.0, 30090.0, 32395.0, 35000.0, 36830.0, 39820.0,
         43830.0, 48185.0, 54435.0, 56110.0},
    }};
    // The exponent of the envelope ramp.
    static constexpr double kCrashEnvelopeExponent = 1.10;
    static constexpr double kRideEnvelopeExponent = 1.07;
    static constexpr double kCrashAccentDecibelsPerCode = 8.2 / 15.0;
    static constexpr double kRideAccentDecibelsPerCode = 7.6 / 15.0;
    // The gain of the ride relative to the crash: -6.65 dB.
    static constexpr double kRideGain = 0.465;
    // Fitted: an accented crash with TUNE at its centre peaks at 0.5 at a
    // host rate of 48 kHz.
    static constexpr double kOutputScale = 0.604;
    // The level stage: 22 k with 10 uF.
    static constexpr double kHighpassHertz = 0.7234;
    // Chosen, not from the hardware: the share of the sample that the
    // envelope lasts with `decay` at 0.
    static constexpr double kShortestDecay = 1.0 / 16.0;

    void update() noexcept {
        if (sampleRate_ <= 0.0)
            return;
        const double clock = clockHertz(kind_, params_.tune);
        period_ = sampleRate_ / clock;
        dac_.setClockRate(clock);
        highpassGain_ = rom::onePoleGain(kHighpassHertz, sampleRate_);
        // The speed of the envelope: the counter value that it sees per
        // sample. It is exactly 1 at the stock position.
        envelopeRate_ =
            params_.decay >= 1.0f
                ? 1.0
                : 1.0 / exponentialMap(kShortestDecay, 1.0,
                                       static_cast<double>(params_.decay));
        envelopeStep_ = -1;
    }

    // One tick of the sample clock at `position` inside the host sample.
    void tick(const double position) noexcept {
        // Bit 15 of the counter stops the clock and closes the VCA.
        if (counter_ >= kSamples) {
            stop(position);
            return;
        }
        const int step = std::min(
            static_cast<int>(counter_ * envelopeRate_) >> kEnvelopeShift,
            kEnvelopeSteps);
        if (step != envelopeStep_) {
            envelopeStep_ = step;
            envelope_ = std::pow(
                static_cast<double>(kEnvelopeSteps - step) / kEnvelopeSteps,
                kind_ == Kind::Crash ? kCrashEnvelopeExponent
                                     : kRideEnvelopeExponent);
        }
        // The envelope current has reached zero. The hardware counts on to
        // the end of the ROM without sound.
        if (step >= kEnvelopeSteps) {
            stop(position);
            return;
        }
        const double sample =
            dac_.latch((*rom_)[static_cast<std::size_t>(counter_)]);
        ++counter_;
        renderer_.step(position,
                       static_cast<float>(accent_ * envelope_ * sample));
    }

    void stop(const double position) noexcept {
        renderer_.step(position, 0.0f);
        running_ = false;
        restSamples_ = 0.0;
    }

    Kind kind_;
    const rom::Image* rom_;
    Params params_{};
    double sampleRate_ = 0.0;
    rom::StepRenderer renderer_;
    rom::DacVca dac_;
    rom::OnePole highpass_;

    bool running_ = false;
    int counter_ = 0;
    int envelopeStep_ = -1;
    double period_ = 1.0;      // host samples per clock tick
    double nextTick_ = 0.0;    // host samples from now to the next tick
    double restSamples_ = 0.0; // host samples since the clock stopped
    double envelope_ = 0.0;
    double envelopeRate_ = 1.0;
    double accent_ = 1.0;
    double highpassGain_ = 0.0;
};

} // namespace nineohnine::dsp
