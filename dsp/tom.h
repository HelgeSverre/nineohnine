#pragma once

// The tom voice of the TR-909. One class makes the low, the mid and the high
// tom: the three circuits are equal and differ only in capacitor values.
//
// The circuit, after docs/research/02-toms-rim-clap.md section 1:
//
// - Three triangle oscillators share one supply pair. TUNE sets the positive
//   supply VDD, and the frequency is in proportion to it: the knob covers
//   exactly one octave. The capacitors fix the ratios. VCO2 is the lowest,
//   VCO1 is 1.5 times and VCO3 about 2.75 times as high.
// - The trigger pulse lasts 2 ms. It holds the three integrators near zero
//   and releases them together, so every note starts in the same phase.
// - The pulse also charges two capacitors that pull the negative supply down.
//   Only the rising slope of the triangles follows the negative supply, so
//   the pitch starts about six semitones high and the triangle is asymmetric
//   during the sweep. The pulse has a fixed height: the sweep does not
//   depend on the accent.
// - A pair of diodes rounds each triangle. For the first milliseconds a
//   transistor drives the diodes of VCO1 ten times as hard, which makes it
//   nearly square.
// - Each oscillator has its own VCA, a saturated transistor whose gain is its
//   base current. VCO1 has a fast envelope plus the DECAY envelope. VCO2 has
//   the DECAY envelope only, which is two capacitors in a row and so fades
//   in. VCO3 has a short envelope and carries the tom noise.
// - The accent voltage sets the height of the pulse that charges the
//   amplitude envelopes and the noise burst.
//
// The diodes, the square attack and the exponential VCAs make harmonics, so
// the voice runs at twice the host rate.
//
// Where a measurement of a real unit differs from the printed part values,
// the measurement is used. The constants below say where.
//
// The hardware has one tom-noise circuit for the three toms. Here each tom
// has its own copy. The noise stops while the voice is silent.

#include "common.h"

namespace nineohnine::dsp {

class Tom {
public:
    enum class Kind { Low, Mid, High };

    struct Params {
        float tune = 0.5f;  // 909 TUNE: one octave
        float decay = 0.5f; // 909 DECAY
        // extended: range of the pitch envelope, 0.5 = stock
        float depth = 0.5f;
        // extended: time of the pitch envelope, 0.5 = stock
        float bend = 0.5f;
        // extended: level of the noise part, 0.5 = stock
        float tone = 0.5f;
    };

    explicit Tom(const Kind kind) noexcept : parts_(partsOf(kind)) {
        // The shaper of a triangle through the 10 k source resistor, for a
        // triangle value from 0 to 1.
        const double source = 1.0 / kShaperSourceOhms;
        for (std::size_t i = 0; i < shaperTable_.size(); ++i) {
            const double volts = kThresholdVolts * static_cast<double>(i) /
                                 kShaperTableSteps;
            shaperTable_[i] =
                diodeVolts(volts * source, source + 1.0 / kDividerOhms, 24);
        }
    }

    void prepare(const double sampleRate) {
        const double hostRate =
            std::isfinite(sampleRate) && sampleRate > 0.0 ? sampleRate
                                                          : 48000.0;
        rate_ = hostRate * kOversampling;
        step_ = 1.0 / rate_;
        smoothing_ = onePoleCoefficient(kSmoothingSeconds, hostRate);
        holdLength_ = std::max(1, static_cast<int>(kTriggerSeconds * rate_ +
                                                   0.5));
        noiseLowpass_ = onePoleCoefficient(
            1.0 / (kTwoPi * kNoiseLowpassHertz), rate_);
        burstHighpass_ = onePoleCoefficient(
            1.0 / (kTwoPi * kBurstHighpassHertz), rate_);
        noiseHighpassG_ = std::tan(kPi * kNoiseHighpassHertz / rate_);
        // The slope of each triangle per sample and per volt of supply. The
        // triangle covers four times the threshold in one period.
        const double unit =
            4.0 * parts_.centreHertz * step_ / kCentreSupplyVolts;
        slopes_ = {unit, unit * parts_.vco1Farads / parts_.vco2Farads,
                   unit * parts_.vco1Farads / parts_.vco3Farads};
        reset();
    }

    void reset() noexcept {
        decimator_.reset();
        noise_.prepare(rate_);
        tune_ = target_.tune;
        decay_ = target_.decay;
        depth_ = target_.depth;
        bend_ = target_.bend;
        tone_ = target_.tone;
        holdLeft_ = 0;
        pulse_ = 0.0;
        slow_ = fast_ = shaper_ = 0.0;
        envelope1_ = envelope3_ = envelopeA_ = envelopeB_ = burst_ = 0.0;
        for (Oscillator& oscillator : oscillators_)
            oscillator = Oscillator{};
        noiseLow_ = noiseState1_ = noiseState2_ = burstLow_ = 0.0;
        audible_ = false;
        asleep_ = true;
        quietSamples_ = 0;
        // The noise filters reach their normal state before the first note.
        const int samples = static_cast<int>(kPrimeSeconds * rate_);
        for (int i = 0; i < samples; ++i)
            filteredNoise();
    }

    void setParams(const Params& params) noexcept {
        target_.tune = position(params.tune);
        target_.decay = position(params.decay);
        target_.depth = position(params.depth);
        target_.bend = position(params.bend);
        target_.tone = position(params.tone);
        if (asleep_) {
            // Nothing sounds, so there is nothing to smooth.
            tune_ = target_.tune;
            decay_ = target_.decay;
            depth_ = target_.depth;
            bend_ = target_.bend;
            tone_ = target_.tone;
        }
    }

    // A level that is not above zero is not a hit.
    void trigger(const float level) noexcept {
        if (!(level > 0.0f))
            return;
        const double accentVolts = kDacVolts * clamp01(level);
        pulse_ = std::min(kAccentGain * accentVolts + kAccentOffsetVolts,
                          kPulseLimitVolts) -
                 kDiodeDropVolts;
        holdLeft_ = holdLength_;
        asleep_ = false;
    }

    float process() noexcept {
        if (asleep_)
            return 0.0f;
        tune_ += smoothing_ * (target_.tune - tune_);
        decay_ += smoothing_ * (target_.decay - decay_);
        depth_ += smoothing_ * (target_.depth - depth_);
        bend_ += smoothing_ * (target_.bend - bend_);
        tone_ += smoothing_ * (target_.tone - tone_);

        Controls controls;
        controls.supply = kSupplyVolts * (kTuneLowOhms + kTuneOhms * tune_) /
                          (kTuneHighOhms + kTuneOhms + kTuneLowOhms);
        controls.dischargeOhms = kDecaySeriesOhms + kDecayOhms * decay_;
        controls.sweep = 2.0 * depth_;
        controls.noise = 2.0 * tone_;
        // The time of the pitch envelope: a quarter to four times stock.
        const double time = std::exp2(4.0 * bend_ - 2.0);
        controls.slowDecay = decayFactor(step_ / (kSlowSeconds * time));
        controls.fastDecay = decayFactor(step_ / (kFastSeconds * time));
        controls.shaperDecay =
            decayFactor(step_ / (kShaperOhms * parts_.shaperFarads));

        for (int i = 0; i < kOversampling; ++i)
            decimator_.push(tick(controls));
        const float output = decimator_.read();
        if (!std::isfinite(output)) {
            reset();
            return 0.0f;
        }
        if (audible_) {
            quietSamples_ = 0;
        } else if (++quietSamples_ > kFlushSamples &&
                   envelopeA_ < kRestVolts && envelopeB_ < kRestVolts) {
            // The decimator is empty and the DECAY capacitors are empty.
            envelopeA_ = envelopeB_ = 0.0;
            asleep_ = true;
        }
        return output;
    }

private:
    // The parts that differ between the three toms.
    struct Parts {
        double centreHertz;  // VCO1 after the sweep, TUNE at the centre
        double vco1Farads;   // C18, C32, C97
        double vco2Farads;   // C19, C33, C102
        double vco3Farads;   // C20, C34, C103
        double env1Farads;   // C22, C36, C99
        double env2Farads;   // C21 = C23, C35 = C37, C98 = C100
        double env3Farads;   // C25, C39, C106
        double shaperFarads; // C24, C38, C101
    };

    // The part values give 91.6, 111.9 and 134.3 Hz for VCO1 at the centre
    // of TUNE. A real unit measures 90.9, 113.6 and 133.8 Hz
    // (docs/research/06-open-source-algorithms.md section 4), and those
    // values are used. The measured unit covers 1.97, 1.89 and 1.93 times
    // from one end of TUNE to the other. The model keeps the exact octave of
    // the circuit.
    static constexpr Parts partsOf(const Kind kind) noexcept {
        switch (kind) {
        case Kind::Low:
            return {90.9,    0.022e-6, 0.033e-6, 0.012e-6,
                    0.22e-6, 0.68e-6,  0.056e-6, 0.01e-6};
        case Kind::Mid:
            return {113.6,   0.018e-6, 0.027e-6, 0.010e-6,
                    0.15e-6, 0.47e-6,  0.056e-6, 0.0068e-6};
        case Kind::High:
        default:
            return {133.8,   0.015e-6, 0.022e-6, 0.0082e-6,
                    0.15e-6, 0.47e-6,  0.047e-6, 0.0056e-6};
        }
    }

    static constexpr int kOversampling = 2;
    static constexpr double kSmoothingSeconds = 0.005;
    static constexpr double kPrimeSeconds = 0.004;
    static constexpr double kTriggerSeconds = 0.002;

    // TUNE: VR10 10 k between R113 68 k to +15 V and R112 10 k to ground.
    static constexpr double kSupplyVolts = 15.0;
    static constexpr double kTuneOhms = 10e3;
    static constexpr double kTuneHighOhms = 68e3;
    static constexpr double kTuneLowOhms = 10e3;
    static constexpr double kCentreSupplyVolts =
        kSupplyVolts * (kTuneLowOhms + 0.5 * kTuneOhms) /
        (kTuneHighOhms + kTuneOhms + kTuneLowOhms);

    // The comparators switch at half the saturation voltage of the op-amp.
    static constexpr double kThresholdVolts = 6.75;
    // While the pulse is high, each integrator is an amplifier with the gain
    // -10 k / 47 k from VDD.
    static constexpr double kResetGain = -10.0 / 47.0;

    // The pitch envelope: C16 0.1 u through R60 2.2 M and C17 0.047 u
    // through R61 470 k into the summer with R64 100 k.
    static constexpr double kPitchPulseVolts = 14.4;
    static constexpr double kSlowSeconds = 2.2e6 * 0.1e-6;
    static constexpr double kFastSeconds = 470e3 * 0.047e-6;
    static constexpr double kSlowWeight = 100e3 / 2.2e6;
    static constexpr double kFastWeight = 100e3 / 470e3;

    // The accent buffer IC18b and the diode behind it.
    static constexpr double kDacVolts = 5.0;
    static constexpr double kAccentGain = 3.17;
    static constexpr double kAccentOffsetVolts = 0.68;
    static constexpr double kPulseLimitVolts = 13.5;
    static constexpr double kDiodeDropVolts = 0.6;

    // The amplitude envelopes.
    static constexpr double kBaseEmitterVolts = 0.6;
    static constexpr double kEnv1Ohms = 470e3;       // R107
    static constexpr double kEnv2Ohms = 220e3;       // R108, R109
    static constexpr double kEnv3Ohms = 470e3;       // R110
    static constexpr double kEnv2LinkOhms = 100e3;   // R100
    static constexpr double kDecaySeriesOhms = 56e3; // R111
    static constexpr double kDecayOhms = 500e3;      // VR11
    // A base drive below this is silence: 120 dB under a full envelope.
    static constexpr double kSilentVolts = 1e-5;
    // The DECAY capacitors count as empty below this.
    static constexpr double kRestVolts = 1e-4;

    // The wave shapers. The saturation current and the slope of the 1SS133
    // diodes are estimates.
    static constexpr double kShaperSourceOhms = 10e3; // R103, R105, R117
    static constexpr double kShaperBypassOhms = 1e3;  // R102
    static constexpr double kShaperOhms = 1e6;        // R101
    static constexpr double kShaperSpanVolts = 13.8;
    static constexpr double kDividerOhms = 2247.0;    // 2.2 k + 47 ohm
    static constexpr double kDiodeAmps = 3e-9;
    static constexpr double kDiodeSlopeVolts = 1.8 * 0.02585;
    static constexpr int kNewtonSteps = 4;
    static constexpr int kShaperTableSteps = 1024;

    // The VCAs. The emitter current of the saturated transistor is
    //
    //     reverse gain * base current * (exp(collector volts / slope) - 1)
    //
    // The reverse current gain of the transistors is not known. In this
    // voice it only sets the output level. The slope is not the thermal
    // voltage: it is fitted so that one half-cycle is 1.13 times the other,
    // the middle of what a recording of a mid tom shows (1.08 to 1.18). The
    // thermal voltage gives 1.6.
    static constexpr double kVcaReverseGain = 20.0;
    static constexpr double kVcaSlopeVolts = 0.1;
    static constexpr double kCollectorShare = 47.0 / 2247.0;
    static constexpr double kNoiseCollectorOhms = 45.9; // 47 || 2.2 k || 22 k

    // The tom noise. R190, C161 and the Sallen-Key high-pass around IC27b
    // load each other. The exact transfer function of the network is a
    // low-pass at 1311 Hz, a high-pass at 782 Hz with a Q of 1.134 and a
    // gain of 1.174. The report gives the unloaded values (1539 Hz, 722 Hz,
    // Q 2.35).
    static constexpr double kNoiseVolts = 7.5; // the 0 to 15 V bits, AC part
    static constexpr double kNoiseLowpassHertz = 1311.2;
    static constexpr double kNoiseHighpassHertz = 782.2;
    static constexpr double kNoiseHighpassQ = 1.134;
    static constexpr double kNoiseGain = 1.1739;
    static constexpr double kBurstHighpassHertz = 3234.0; // C53, R195 + R199
    static constexpr double kBurstShare = 47.0 / 1047.0;
    static constexpr double kBurstOhms = 200e3;    // R198 + R200
    static constexpr double kBurstFarads = 4.7e-9; // C54, from SN 426700
    static constexpr double kSteadyOhms = 100e3;   // R194, from SN 426700
    static constexpr double kBusOhms = 22e3;       // R193, and R114 per tom

    // The output is the summed emitter current times this. The value gives
    // an accented hit a peak near 0.5 with the knobs at the centre.
    static constexpr double kOutputPerAmp = 9.0e3;

    static constexpr int kFlushSamples = Decimator<kOversampling>::kTaps;

    struct Oscillator {
        double value = 0.0; // the triangle, 1 = the comparator threshold
        bool rising = false;
    };

    // What the knobs set, for one host sample.
    struct Controls {
        double supply;        // VDD in volts
        double dischargeOhms; // R111 + VR11
        double sweep;         // gain of the pitch envelope
        double noise;         // gain of the noise part
        double slowDecay;
        double fastDecay;
        double shaperDecay;
    };

    static double position(const float value) noexcept {
        return static_cast<double>(clamp01(finiteOr(value, 0.5f)));
    }

    // exp(-x) for a small x.
    static double decayFactor(const double x) noexcept {
        return (2.0 - x) / (2.0 + x);
    }

    // The voltage across a pair of antiparallel diodes that a current source
    // and a conductance feed:
    //
    //     conductance * v + 2 Is sinh(v / slope) = current
    //
    // The start value is above the solution, where Newton's method goes down
    // to it without overshoot.
    static double diodeVolts(const double current, const double conductance,
                             const int steps = kNewtonSteps) noexcept {
        const double drive = std::abs(current);
        double v = std::min(drive / conductance,
                            kDiodeSlopeVolts *
                                std::asinh(drive / (2.0 * kDiodeAmps)));
        for (int i = 0; i < steps; ++i) {
            const double e = std::exp(v / kDiodeSlopeVolts);
            const double inverse = 1.0 / e;
            const double error =
                conductance * v + kDiodeAmps * (e - inverse) - drive;
            const double slope = conductance + kDiodeAmps / kDiodeSlopeVolts *
                                                   (e + inverse);
            v -= error / slope;
        }
        return std::copysign(v, current);
    }

    // The shaper with the 10 k source resistor, from the table.
    double shaped(const double triangle) const noexcept {
        const double place =
            std::min(std::abs(triangle), 1.0) * kShaperTableSteps;
        const std::size_t index =
            std::min(static_cast<std::size_t>(place),
                     static_cast<std::size_t>(kShaperTableSteps - 1));
        const double fraction = place - static_cast<double>(index);
        const double volts =
            shaperTable_[index] +
            fraction * (shaperTable_[index + 1] - shaperTable_[index]);
        return std::copysign(volts, triangle);
    }

    static double vcaAmps(const double baseAmps,
                          const double collectorVolts) noexcept {
        return kVcaReverseGain * baseAmps *
               (std::exp(collectorVolts / kVcaSlopeVolts) - 1.0);
    }

    // The noise after the filter around IC27b, in volts.
    double filteredNoise() noexcept {
        const double input = kNoiseGain * kNoiseVolts * noise_.next();
        noiseLow_ += noiseLowpass_ * (input - noiseLow_);
        const double g = noiseHighpassG_;
        const double k = 1.0 / kNoiseHighpassQ;
        const double high = (noiseLow_ - (g + k) * noiseState1_ -
                             noiseState2_) /
                            (1.0 + g * (g + k));
        const double band = g * high + noiseState1_;
        const double low = g * band + noiseState2_;
        noiseState1_ = g * high + band;
        noiseState2_ = g * band + low;
        return high;
    }

    // One sample at the oversampled rate.
    double tick(const Controls& controls) noexcept {
        const double supply = controls.supply;
        const bool held = holdLeft_ > 0;
        if (held) {
            // The pulse charges every capacitor and holds the oscillators.
            --holdLeft_;
            slow_ = fast_ = shaper_ = kPitchPulseVolts;
            envelope1_ = std::max(envelope1_, pulse_);
            envelope3_ = std::max(envelope3_, pulse_);
            envelopeA_ = std::max(envelopeA_, pulse_);
            burst_ = std::max(burst_, pulse_);
            for (Oscillator& oscillator : oscillators_) {
                oscillator.value = kResetGain * supply / kThresholdVolts;
                oscillator.rising = false;
            }
        } else {
            slow_ *= controls.slowDecay;
            fast_ *= controls.fastDecay;
            shaper_ *= controls.shaperDecay;
        }

        // The amplitude envelopes. The capacitors discharge into the bases.
        double over1 = envelope1_ - kBaseEmitterVolts;
        double overB = envelopeB_ - kBaseEmitterVolts;
        double over3 = envelope3_ - kBaseEmitterVolts;
        over1 = over1 > kSilentVolts ? over1 : 0.0;
        overB = overB > kSilentVolts ? overB : 0.0;
        over3 = over3 > kSilentVolts ? over3 : 0.0;
        const double base1 = over1 / kEnv1Ohms;
        const double baseB = overB / kEnv2Ohms;
        const double base3 = over3 / kEnv3Ohms;
        const double link = (envelopeA_ - envelopeB_) / kEnv2LinkOhms;
        envelope1_ -= step_ * base1 / parts_.env1Farads;
        envelope3_ -= step_ * base3 / parts_.env3Farads;
        envelopeA_ -= step_ * (envelopeA_ / controls.dischargeOhms + link) /
                      parts_.env2Farads;
        envelopeB_ += step_ * (link - 2.0 * baseB) / parts_.env2Farads;

        audible_ = held || over1 > 0.0 || overB > 0.0 || over3 > 0.0;
        if (!audible_)
            return 0.0;

        // The negative supply follows the pitch envelope. Only the rising
        // slope uses it.
        const double negative =
            supply + controls.sweep * (kSlowWeight * slow_ +
                                       kFastWeight * fast_);
        if (!held) {
            for (std::size_t i = 0; i < oscillators_.size(); ++i) {
                Oscillator& oscillator = oscillators_[i];
                const double rate = slopes_[i];
                // A corner inside the sample: the rest of the sample runs
                // with the other slope.
                if (oscillator.rising) {
                    oscillator.value += rate * negative;
                    if (oscillator.value >= 1.0) {
                        oscillator.value = 1.0 - (oscillator.value - 1.0) *
                                                     supply / negative;
                        oscillator.rising = false;
                    }
                } else {
                    oscillator.value -= rate * supply;
                    if (oscillator.value <= -1.0) {
                        oscillator.value = -1.0 + (-1.0 - oscillator.value) *
                                                      negative / supply;
                        oscillator.rising = true;
                    }
                }
                oscillator.value = std::clamp(oscillator.value, -1.0, 1.0);
            }
        }

        // The wave shapers. Q18 lowers the source resistance of VCO1 while
        // C24 holds its charge.
        const double bypass =
            std::max(0.0, (shaper_ - kBaseEmitterVolts) / kShaperSpanVolts);
        double diode1;
        if (bypass > 0.0) {
            const double source =
                1.0 / kShaperSourceOhms + bypass / kShaperBypassOhms;
            diode1 = diodeVolts(kThresholdVolts * oscillators_[0].value *
                                    source,
                                source + 1.0 / kDividerOhms);
        } else {
            diode1 = shaped(oscillators_[0].value);
        }
        const double diode2 = shaped(oscillators_[1].value);
        const double diode3 = shaped(oscillators_[2].value);

        // The tom noise: a steady part and a burst of about 1 ms that
        // starts when the pulse ends.
        const double noise = filteredNoise();
        burstLow_ += burstHighpass_ * (noise - burstLow_);
        double burstBase = 0.0;
        if (!held) {
            burstBase = std::max(burst_ - kBaseEmitterVolts, 0.0) / kBurstOhms;
            burst_ -= step_ * burstBase / kBurstFarads;
        }
        double bus = noise / kSteadyOhms;
        if (burstBase > 0.0)
            bus += vcaAmps(burstBase, (noise - burstLow_) * kBurstShare);
        bus *= -kBusOhms;

        const double collector1 = diode1 * kCollectorShare;
        const double collector2 = diode2 * kCollectorShare;
        const double collector3 =
            (diode3 / 2.2e3 + controls.noise * bus / kBusOhms) *
            kNoiseCollectorOhms;
        const double sum = vcaAmps(base1 + baseB, collector1) +
                           vcaAmps(baseB, collector2) +
                           vcaAmps(base3, collector3);
        // The output amplifier inverts.
        return -sum * kOutputPerAmp;
    }

    // The knob positions as numbers from 0 to 1.
    struct Positions {
        double tune = 0.5;
        double decay = 0.5;
        double depth = 0.5;
        double bend = 0.5;
        double tone = 0.5;
    };

    Parts parts_;
    Positions target_{};
    double tune_ = 0.5;
    double decay_ = 0.5;
    double depth_ = 0.5;
    double bend_ = 0.5;
    double tone_ = 0.5;

    double rate_ = 96000.0;
    double step_ = 1.0 / 96000.0;
    double smoothing_ = 1.0;
    int holdLength_ = 192;
    double noiseLowpass_ = 0.0;
    double burstHighpass_ = 0.0;
    double noiseHighpassG_ = 0.0;
    std::array<double, 3> slopes_{}; // VCO1, VCO2, VCO3

    int holdLeft_ = 0;
    double pulse_ = 0.0;      // the accent pulse behind its diode, in volts
    double slow_ = 0.0;       // C16
    double fast_ = 0.0;       // C17
    double shaper_ = 0.0;     // C24
    double envelope1_ = 0.0;  // C22
    double envelope3_ = 0.0;  // C25
    double envelopeA_ = 0.0;  // C21
    double envelopeB_ = 0.0;  // C23
    double burst_ = 0.0;      // C54
    std::array<Oscillator, 3> oscillators_{}; // VCO1, VCO2, VCO3
    double noiseLow_ = 0.0;
    double noiseState1_ = 0.0;
    double noiseState2_ = 0.0;
    double burstLow_ = 0.0;
    bool audible_ = false;
    bool asleep_ = true;
    int quietSamples_ = 0;

    std::array<double, kShaperTableSteps + 1> shaperTable_{};
    Noise noise_;
    Decimator<kOversampling> decimator_;
};

} // namespace nineohnine::dsp
