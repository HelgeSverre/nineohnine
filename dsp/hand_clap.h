#pragma once

// The hand clap voice of the TR-909.
//
// The circuit, after docs/research/02-toms-rim-clap.md section 3:
//
// - The noise goes through a band-pass at 963 Hz and then two ways.
// - The pulse path is an OTA whose control current comes from the
//   "sawtooth" envelope. A comparator opens a window of 31.7 ms at the
//   trigger. Inside the window a transistor dumps the capacitor C65 each
//   time its voltage has recovered to a threshold, about every 10.7 ms. An
//   exponential converter turns each recovery into a short burst of gain.
//   When the window closes, the capacitor is dumped once more and then
//   recovers slowly, so the last burst is long. Most units show four bursts.
// - The reverb path is a low-passed copy of the noise through a saturated
//   transistor. Its envelope is two capacitors in a row, so it rises for
//   about 40 ms and then fades.
// - The accent sets the control current of the OTA and the start of the
//   reverb envelope. It does not change the time or the number of bursts.
//
// The signal is band-limited noise and both gain elements work at a low
// level, so the voice runs at the host rate.
//
// Where a measurement of a real unit differs from the printed part values,
// the measurement is used. The constants below say where.
//
// The noise stops while the voice is silent.

#include "common.h"

namespace nineohnine::dsp {

class HandClap {
public:
    struct Params {
        // extended: centre of the band-pass, 0.5 = stock, +-1 octave
        float tune = 0.5f;
        // extended: time of the reverb tail, 0.5 = stock
        float tail = 0.5f;
    };

    void prepare(const double sampleRate) {
        rate_ = std::isfinite(sampleRate) && sampleRate > 0.0 ? sampleRate
                                                              : 48000.0;
        step_ = 1.0 / rate_;
        smoothing_ = onePoleCoefficient(kSmoothingSeconds, rate_);
        pulseLength_ =
            std::max(1, static_cast<int>(kTriggerSeconds * rate_ + 0.5));
        settleLength_ = static_cast<int>(kSettleSeconds * rate_);
        windowRise_ = onePoleCoefficient(kWindowOhms * kWindowFarads, rate_);
        dumpDecay_ = std::exp(-step_ / (kDumpOhms * kSawtoothFarads));
        recovery_ =
            onePoleCoefficient(kRecoveryOhms * kSawtoothFarads, rate_);
        slowRecovery_ =
            onePoleCoefficient(kSlowRecoveryOhms * kSawtoothFarads, rate_);
        pulseHighpassIn_ = prewarped(kPulseInputHertz);
        pulseHighpassOut_ = prewarped(kPulseOutputHertz);
        reverbLowpass_ = prewarped(kReverbLowpassHertz);
        reset();
    }

    void reset() noexcept {
        noise_.prepare(rate_);
        tune_ = targetTune_;
        tail_ = targetTail_;
        configure();
        bandState1_ = bandState2_ = 0.0;
        pulseInState_ = pulseOutState_ = reverbState_ = 0.0;
        pulseLeft_ = 0;
        window_ = 0.0;
        sawtooth_ = 0.0;
        dumpLeft_ = 0.0;
        bursts_ = kBurstCount;
        gateOpen_ = false;
        accent_ = 0.0;
        reverbFirst_ = reverbSecond_ = 0.0;
        quietSamples_ = 0;
        asleep_ = true;
        // The band-pass rings at its normal level before the first note.
        const int samples = static_cast<int>(kPrimeSeconds * rate_);
        for (int i = 0; i < samples; ++i)
            bandNoise();
    }

    void setParams(const Params& params) noexcept {
        targetTune_ = position(params.tune);
        targetTail_ = position(params.tail);
        if (asleep_) {
            // Nothing sounds, so there is nothing to smooth.
            tune_ = targetTune_;
            tail_ = targetTail_;
            configure();
        }
    }

    // A level that is not above zero is not a hit.
    void trigger(const float level) noexcept {
        if (!(level > 0.0f))
            return;
        const double accentVolts = kDacVolts * clamp01(level);
        accent_ = std::min(kAccentGain * accentVolts + kAccentOffsetVolts,
                           kAccentLimitVolts);
        pulseLeft_ = pulseLength_;
        bursts_ = 0;
        quietSamples_ = 0;
        asleep_ = false;
    }

    float process() noexcept {
        if (asleep_)
            return 0.0f;
        if (tune_ != targetTune_ || tail_ != targetTail_) {
            tune_ = glide(tune_, targetTune_);
            tail_ = glide(tail_, targetTail_);
            configure();
        }

        const double band = bandNoise();
        const double control = sawtoothAmps();

        // The pulse path: a high-pass, the divider R202 / R201, the OTA and
        // the split of its output current between R237 and C58.
        const double pulseIn =
            highpass(band, pulseHighpassIn_, pulseInState_) * kPulseShare;
        const double ota =
            control * (std::tanh(pulseIn / (2.0 * kThermalVolts)) +
                       kOtaFeedthrough);
        const double pulse = highpass(ota, pulseHighpassOut_, pulseOutState_);

        // The reverb path: a low-pass, the divider R205 / R203 and the VCA.
        const double collector =
            lowpass(band, reverbLowpass_, reverbState_) * kReverbShare;
        double over = reverbSecond_ - kBaseEmitterVolts;
        over = over > kSilentVolts ? over : 0.0;
        const double base = over / kReverbOhms;
        const double link = (reverbFirst_ - reverbSecond_) / kReverbOhms;
        reverbFirst_ -= link * reverbDrop_;
        reverbSecond_ += (link - base) * reverbDrop_;
        reverbSecond_ = std::max(reverbSecond_, -kClampVolts);
        const double reverb =
            kVcaReverseGain * base *
            (std::exp(collector / kVcaSlopeVolts) - 1.0);

        // The output amplifier inverts.
        const double output = -(pulse + reverb) * kOutputPerAmp;
        if (!std::isfinite(output)) {
            reset();
            return 0.0f;
        }
        if (pulseLeft_ > 0 || gateOpen_ || over > 0.0 ||
            sawtooth_ < kSilentSawtoothVolts) {
            quietSamples_ = 0;
        } else if (++quietSamples_ > settleLength_) {
            // Both gains are closed and the output filter has run out.
            pulseOutState_ = 0.0;
            asleep_ = true;
        }
        return static_cast<float>(output);
    }

private:
    // The number of bursts in one clap. Most units show four: the sawtooth
    // makes all but the last, and the end of the window makes the last.
    static constexpr int kBurstCount = 4;

    static constexpr double kSmoothingSeconds = 0.005;
    static constexpr double kPrimeSeconds = 0.004;
    static constexpr double kSettleSeconds = 0.01;
    static constexpr double kTriggerSeconds = 0.002;
    static constexpr double kThermalVolts = 0.02585;

    // The noise and the band-pass IC26b: 962.9 Hz, Q 2.13, gain -1.6.
    static constexpr double kNoiseVolts = 7.5; // the 0 to 15 V bits, AC part
    static constexpr double kBandHertz = 962.9;
    static constexpr double kBandQ = 2.133;
    static constexpr double kBandGain = -1.596;

    // The window: the trigger pulls C62 0.027 u to -15 V, and R229 1 M
    // brings it back. The gate is open while C62 is below -5 V, which is
    // 2 ms + R229 C62 ln 3 = 31.7 ms.
    static constexpr double kWindowOhms = 1e6;
    static constexpr double kWindowFarads = 0.027e-6;
    static constexpr double kWindowDumpVolts = -15.0;
    static constexpr double kWindowGateVolts = -5.0;

    // The sawtooth on C65. Q40 pulls it towards -15 V through R223 330 ohm
    // and holds on for 0.25 ms after the comparator turns at -10.1 V, which
    // leaves about -14 V. Inside the window it recovers towards -0.51 V
    // through R220 82 k in parallel with 485 k, and Q40 fires again at
    // -10.1 V. Outside it recovers through 485 k alone.
    //
    // C65 is printed as 0.47 u, which gives a burst every 11.7 ms here.
    // Measured units show 10.4 to 11.3 ms and 10.7 ms on average, so the
    // capacitor has the value that gives 10.7 ms. It is an electrolytic
    // part with a wide tolerance.
    static constexpr double kSawtoothFarads = 0.42e-6;
    static constexpr double kDumpOhms = 330.0;
    static constexpr double kDumpVolts = -15.0;
    static constexpr double kDumpHoldSeconds = 0.25e-3;
    static constexpr double kRecoveryOhms = 70.1e3;
    static constexpr double kRecoveryVolts = -0.51;
    static constexpr double kSlowRecoveryOhms = 485e3;
    static constexpr double kFireVolts = -10.1;

    // The exponential converter Q38. The trimmer TM is drawn at 25.5 % of
    // its travel. A unit that was fitted to recordings has it at 30 %, and
    // that value is used.
    static constexpr double kTrimmerPosition = 0.30;
    static constexpr double kSawtoothShare = 0.0309; // R238 / (R224 + R238)
    static constexpr double kTrimmerShare = 0.0447;  // R230 / (R494 + R230)
    static constexpr double kTrimmerVolts =
        kTrimmerShare * -15.0 * (1.0 - kTrimmerPosition);
    static constexpr double kTailOhms = 15e3; // R235

    // The accent buffer IC26a. The report gives 3.13 times the accent
    // voltage, and 3.23 times plus 1.5 V for units up to serial number
    // 371499. The second form is used: it gives 6.0 dB between the accent
    // levels 21 and 47, the first form gives 7.1 dB, and a real unit
    // measures 5.1 dB (docs/research/06-open-source-algorithms.md
    // section 6).
    static constexpr double kDacVolts = 5.0;
    static constexpr double kAccentGain = 3.23;
    static constexpr double kAccentOffsetVolts = 1.5;
    static constexpr double kAccentLimitVolts = 13.5;
    static constexpr double kBaseEmitterVolts = 0.6;

    // The pulse path.
    static constexpr double kPulseInputHertz = 181.0;   // C56, R202 + R201
    static constexpr double kPulseShare = 1.0 / 40.0;   // R201 / (R202 + R201)
    static constexpr double kPulseOutputHertz = 1941.0; // R237, C58
    // The share of the control current that reaches the output without a
    // signal. It makes the click at the start of each burst. The value is a
    // guess.
    static constexpr double kOtaFeedthrough = 0.02;
    // The sawtooth voltage above which the bursts are silent: 120 dB under
    // their peak.
    static constexpr double kSilentSawtoothVolts = -2.4;

    // The reverb path: C59 0.1 u, R233 470 k, C61 0.1 u, R234 470 k.
    static constexpr double kReverbLowpassHertz = 440.0; // R204, C57
    static constexpr double kReverbShare = 47.0 / 3347.0; // R203, R205
    static constexpr double kReverbOhms = 470e3;
    static constexpr double kReverbFarads = 0.1e-6;
    static constexpr double kClampVolts = 0.6; // D53
    // A base drive below this is silence: 120 dB under a full envelope.
    static constexpr double kSilentVolts = 1e-5;

    // The VCA of the reverb path. The emitter current of the saturated
    // transistor is
    //
    //     reverse gain * base current * (exp(collector volts / slope) - 1)
    //
    // The reverse current gain of the transistor is not known. Here it sets
    // the level of the reverb against the bursts. The slope is the value
    // that the tom voice fits to a recording.
    static constexpr double kVcaReverseGain = 20.0;
    static constexpr double kVcaSlopeVolts = 0.1;

    // The output is the summed current times this. The value gives an
    // accented hit a peak near 0.5 with the knobs at the centre.
    static constexpr double kOutputPerAmp = 1.13e4;

    // The window holds every burst of the sawtooth but the last one.
    static constexpr double kBurstSeconds = 10.7e-3;
    static constexpr double kWindowSeconds = 31.7e-3;
    static_assert((kBurstCount - 2) * kBurstSeconds < kWindowSeconds &&
                      (kBurstCount - 1) * kBurstSeconds > kWindowSeconds,
                  "the window does not hold this number of bursts");

    static double position(const float value) noexcept {
        return static_cast<double>(clamp01(finiteOr(value, 0.5f)));
    }

    // One smoothing step. It ends on the target.
    double glide(const double value, const double target) const noexcept {
        const double next = value + smoothing_ * (target - value);
        return std::abs(target - next) < 1e-6 ? target : next;
    }

    // The gain g / (1 + g) of a one-pole filter with its corner at `hertz`.
    double prewarped(const double hertz) const noexcept {
        const double g = std::tan(kPi * std::min(hertz, 0.45 * rate_) / rate_);
        return g / (1.0 + g);
    }

    static double lowpass(const double input, const double gain,
                          double& state) noexcept {
        const double v = (input - state) * gain;
        const double low = v + state;
        state = low + v;
        return low;
    }

    static double highpass(const double input, const double gain,
                           double& state) noexcept {
        return input - lowpass(input, gain, state);
    }

    // Sets the band-pass and the reverb time from the knob positions. TUNE
    // moves the centre one octave down to one octave up. TAIL scales the
    // two reverb capacitors: a quarter to four times.
    void configure() noexcept {
        const double hertz =
            std::min(kBandHertz * std::exp2(2.0 * tune_ - 1.0), 0.45 * rate_);
        bandG_ = std::tan(kPi * hertz / rate_);
        reverbDrop_ =
            step_ / (kReverbFarads * std::exp2(4.0 * tail_ - 2.0));
    }

    // The noise after the band-pass, in volts.
    double bandNoise() noexcept {
        const double input = kNoiseVolts * noise_.next();
        const double g = bandG_;
        const double k = 1.0 / kBandQ;
        const double high = (input - (g + k) * bandState1_ - bandState2_) /
                            (1.0 + g * (g + k));
        const double band = g * high + bandState1_;
        const double low = g * band + bandState2_;
        bandState1_ = g * high + band;
        bandState2_ = g * band + low;
        return kBandGain * k * band;
    }

    // Q40 stays on until the sawtooth is below the firing voltage and then
    // for the hold time. The time is exact, not a number of samples: the
    // depth of the dump sets the gain of the burst through an exponential.
    void startDump() noexcept {
        const double above = (sawtooth_ - kDumpVolts) /
                             (kFireVolts - kDumpVolts);
        dumpLeft_ = kDumpHoldSeconds +
                    (above > 1.0 ? kDumpOhms * kSawtoothFarads *
                                       std::log(above)
                                 : 0.0);
        ++bursts_;
    }

    // Runs the window and the sawtooth for one sample and gives the control
    // current of the OTA.
    double sawtoothAmps() noexcept {
        const bool wasOpen = gateOpen_;
        if (pulseLeft_ > 0) {
            --pulseLeft_;
            window_ = kWindowDumpVolts;
            // D52 charges the first reverb capacitor during the pulse.
            reverbFirst_ =
                std::max(reverbFirst_, accent_ - kBaseEmitterVolts);
        } else {
            window_ -= window_ * windowRise_;
        }
        gateOpen_ = window_ < kWindowGateVolts;

        if (gateOpen_) {
            if (!(dumpLeft_ > 0.0) && bursts_ < kBurstCount - 1 &&
                sawtooth_ > kFireVolts)
                startDump();
        } else if (wasOpen && bursts_ < kBurstCount) {
            // The closing edge of the window fires Q40 through C64.
            startDump();
        }

        // The part of this sample that is left for the recovery.
        double rest = 1.0;
        if (dumpLeft_ >= step_) {
            sawtooth_ = kDumpVolts + (sawtooth_ - kDumpVolts) * dumpDecay_;
            dumpLeft_ -= step_;
            rest = 0.0;
        } else if (dumpLeft_ > 0.0) {
            sawtooth_ = kDumpVolts +
                        (sawtooth_ - kDumpVolts) *
                            std::exp(-dumpLeft_ /
                                     (kDumpOhms * kSawtoothFarads));
            rest = 1.0 - dumpLeft_ * rate_;
            dumpLeft_ = 0.0;
        }
        if (gateOpen_)
            sawtooth_ += (kRecoveryVolts - sawtooth_) * recovery_ * rest;
        else
            sawtooth_ -= sawtooth_ * slowRecovery_ * rest;

        // Q38 steers the current of R235 between its two halves. The half
        // on the sawtooth side feeds the OTA.
        const double sawtoothBase = kSawtoothShare * sawtooth_;
        const double tail =
            std::max(accent_ - kBaseEmitterVolts -
                         std::min(sawtoothBase, kTrimmerVolts),
                     0.0) /
            kTailOhms;
        return tail / (1.0 + std::exp((sawtoothBase - kTrimmerVolts) /
                                      kThermalVolts));
    }

    double targetTune_ = 0.5;
    double targetTail_ = 0.5;
    double tune_ = 0.5;
    double tail_ = 0.5;

    double rate_ = 48000.0;
    double step_ = 1.0 / 48000.0;
    double smoothing_ = 1.0;
    int pulseLength_ = 96;
    int settleLength_ = 480;
    double windowRise_ = 0.0;
    double dumpDecay_ = 0.0;
    double recovery_ = 0.0;
    double slowRecovery_ = 0.0;
    double pulseHighpassIn_ = 0.0;
    double pulseHighpassOut_ = 0.0;
    double reverbLowpass_ = 0.0;
    double bandG_ = 0.0;
    double reverbDrop_ = 0.0;

    double bandState1_ = 0.0;
    double bandState2_ = 0.0;
    double pulseInState_ = 0.0;
    double pulseOutState_ = 0.0;
    double reverbState_ = 0.0;
    int pulseLeft_ = 0;
    double window_ = 0.0;   // C62
    double sawtooth_ = 0.0; // C65
    double dumpLeft_ = 0.0; // the time that Q40 stays on, in seconds
    int bursts_ = kBurstCount;
    bool gateOpen_ = false;
    double accent_ = 0.0;       // the output of the accent buffer, in volts
    double reverbFirst_ = 0.0;  // C59
    double reverbSecond_ = 0.0; // C61
    int quietSamples_ = 0;
    bool asleep_ = true;

    Noise noise_;
};

} // namespace nineohnine::dsp
