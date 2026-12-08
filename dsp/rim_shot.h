#pragma once

// The rim shot voice of the TR-909.
//
// The circuit, after docs/research/02-toms-rim-clap.md section 2:
//
// - The rising edge of the trigger makes a spike of 2.2 V that decays in
//   0.3 ms. It excites three bridged-T resonators at the same time. The
//   spike does not depend on the accent.
// - Each resonator is an op-amp with two equal capacitors in series from its
//   output to its inverting input, a resistor R2 from their junction to
//   ground and a resistor R1 across them. The frequency is
//   1 / (2 pi C sqrt(R1 R2)) and the ring decays with the time R1 C.
// - The spike drives the first and the third resonator into the supply rails
//   of their op-amps. The clipping happens inside the feedback loop, so it
//   is part of the state equations here.
// - The three outputs add through resistors into a pair of diodes, which
//   turns the first 10 ms into something close to a square wave.
// - A saturated transistor follows as the VCA. The accent sets the start of
//   its envelope and nothing else, so it changes the level and not the tone.
// - The output stage is a low-pass at 14.5 kHz and a high-pass with a gain
//   of 2.
//
// The rail clipping and the diodes work on signals of 200 to 1000 Hz at full
// level, so the voice runs at four times the host rate.
//
// Where a measurement of a real unit differs from the printed part values,
// the measurement is used. The constants below say where.

#include "common.h"

namespace nineohnine::dsp {

class RimShot {
public:
    struct Params {
        // extended: scales the three resonators, 0.5 = stock, +-1 octave
        float tune = 0.5f;
        // extended: scales the envelope time, 0.5 = stock
        float decay = 0.5f;
    };

    RimShot() noexcept {
        // The voltage of the mixer node for a current from 0 to the most
        // that the three resonators can give at their rails.
        double conductance = 1.0 / kLoadOhms;
        for (const ResonatorParts& parts : kResonators) {
            conductance += 1.0 / parts.mixOhms;
            mixerLimitAmps_ += kRailVolts / parts.mixOhms;
        }
        for (std::size_t i = 0; i < mixerTable_.size(); ++i)
            mixerTable_[i] =
                diodeVolts(mixerLimitAmps_ * static_cast<double>(i) /
                               kMixerTableSteps,
                           conductance);
    }

    void prepare(const double sampleRate) {
        const double hostRate =
            std::isfinite(sampleRate) && sampleRate > 0.0 ? sampleRate
                                                          : 48000.0;
        rate_ = hostRate * kOversampling;
        step_ = 1.0 / rate_;
        smoothing_ = onePoleCoefficient(kSmoothingSeconds, hostRate);
        spikeDecay_ = std::exp(-step_ / kSpikeSeconds);
        lowpass_ = onePoleCoefficient(
            1.0 / (kTwoPi * kOutputLowpassHertz), rate_);
        highpassG_ = std::tan(kPi * kOutputHighpassHertz / rate_);
        sleepSamples_ = static_cast<int>(kSettleSeconds * hostRate);
        hostStep_ = 1.0 / hostRate;
        reset();
    }

    void reset() noexcept {
        decimator_.reset();
        tune_ = targetTune_;
        decay_ = targetDecay_;
        configure();
        envelope_ = 0.0;
        sleep();
    }

    void setParams(const Params& params) noexcept {
        targetTune_ = position(params.tune);
        targetDecay_ = position(params.decay);
        if (asleep_) {
            // Nothing sounds, so there is nothing to smooth.
            tune_ = targetTune_;
            decay_ = targetDecay_;
            configure();
        }
    }

    // A level that is not above zero is not a hit.
    void trigger(const float level) noexcept {
        if (!(level > 0.0f))
            return;
        const double accentVolts = kDacVolts * clamp01(level);
        envelope_ = std::max(envelope_, kChargeShare * std::min(
                                            kAccentGain * accentVolts,
                                            kRailVolts));
        spike_ = kSpikeVolts;
        quietSamples_ = 0;
        asleep_ = false;
    }

    float process() noexcept {
        if (asleep_) {
            // C119 keeps its charge while nothing rings. A hit that comes
            // soon after a louder one starts from that charge.
            const double over = envelope_ - kBaseEmitterVolts;
            if (over > 0.0)
                envelope_ -= over * hostStep_ / (baseOhms_ * kEnvelopeFarads);
            return 0.0f;
        }
        if (tune_ != targetTune_ || decay_ != targetDecay_) {
            tune_ = glide(tune_, targetTune_);
            decay_ = glide(decay_, targetDecay_);
            configure();
        }
        for (int i = 0; i < kOversampling; ++i)
            decimator_.push(tick());
        const float output = decimator_.read();
        if (!std::isfinite(output)) {
            reset();
            return 0.0f;
        }
        double ring = std::abs(spike_);
        for (const Resonator& resonator : resonators_)
            ring += std::abs(resonator.charge1) + std::abs(resonator.charge2);
        if (ring > kSilentVolts &&
            envelope_ > kBaseEmitterVolts + kSilentVolts) {
            quietSamples_ = 0;
        } else if (++quietSamples_ > sleepSamples_) {
            // The rings have ended or the VCA is closed, and the output
            // filters have run out.
            sleep();
        }
        return output;
    }

private:
    static constexpr int kOversampling = 4;
    static constexpr double kSmoothingSeconds = 0.005;
    // The time the output filters need to fall silent after the VCA closes.
    static constexpr double kSettleSeconds = 0.05;

    // The excitation: C111 0.018 u, D89 and the divider R396 / R395.
    static constexpr double kSpikeVolts = 2.2;
    static constexpr double kSpikeSeconds = 0.3e-3;

    // The resonators. The capacitors are not listed: each one follows from
    // the frequency. The printed 0.01 u, 0.027 u and 0.0047 u give 494.9,
    // 218.8 and 1053 Hz. A real unit measures 481, 222 and 1019 Hz
    // (docs/research/06-open-source-algorithms.md section 5), and those
    // values are used. The ring times R1 C follow: 4.84, 8.78 and 2.28 ms.
    struct ResonatorParts {
        double hertz;
        double acrossOhms; // R1: R407, R414, R416
        double mixOhms;    // R408, R415, R417
    };
    static constexpr std::array<ResonatorParts, 3> kResonators{{
        {481.0, 470e3, 12e3},
        {222.0, 330e3, 12e3},
        // R417 is 3.3 k from serial number 415300. It was 12 k before.
        {1019.0, 470e3, 3.3e3},
    }};
    static constexpr double kGroundOhms = 2.2e3; // R2: R394, R411, R404
    static constexpr double kRailVolts = 13.5;

    // The mixer node: the diodes D91 and D92, loaded by R423 + R418. The
    // saturation current and the slope of the diodes are estimates.
    static constexpr double kLoadOhms = 12e3 + 680.0;
    static constexpr double kCollectorShare = 680.0 / kLoadOhms;
    static constexpr double kDiodeAmps = 3e-9;
    static constexpr double kDiodeSlopeVolts = 1.8 * 0.02585;
    static constexpr int kNewtonSteps = 24;
    static constexpr int kMixerTableSteps = 2048;

    // The envelope: the accent buffer IC48b charges C119 through R401 to
    // 0.85 of its output, and C119 discharges through R403 into the base.
    static constexpr double kDacVolts = 5.0;
    static constexpr double kAccentGain = 3.13;
    static constexpr double kChargeShare = 0.85;
    static constexpr double kBaseEmitterVolts = 0.6;
    static constexpr double kEnvelopeOhms = 1e6;      // R403
    static constexpr double kEnvelopeFarads = 0.047e-6; // C119
    // A base drive or a ring below this is silence: 120 dB under full
    // level.
    static constexpr double kSilentVolts = 1e-5;

    // The VCA. The emitter current of the saturated transistor is
    //
    //     reverse gain * base current * (exp(collector volts / slope) - 1)
    //
    // The reverse current gain of the transistor is not known. In this voice
    // it only sets the output level. The slope is the value that the tom
    // voice fits to a recording.
    static constexpr double kVcaReverseGain = 20.0;
    static constexpr double kVcaSlopeVolts = 0.1;

    // The output stage. IC50a with the LEVEL pot at its centre, 50 k, and
    // C120 220 p is a low-pass. IC50b is a high-pass: C121 = C122 = 0.01 u,
    // R422 22 k from their junction to the inverting input, R420 220 k to
    // ground and a gain of 2. That network has its corner at
    // 1 / (2 pi C sqrt(R422 R420)) = 228.8 Hz and a Q of 1.58. The report
    // gives 85 Hz, which does not follow from these parts.
    static constexpr double kOutputLowpassHertz = 14470.0;
    static constexpr double kOutputHighpassHertz = 228.8;
    static constexpr double kOutputHighpassQ = 1.58;
    static constexpr double kOutputHighpassGain = 2.0;

    // The output is the emitter current times this. The value gives an
    // accented hit a peak near 0.5 with the knobs at the centre.
    static constexpr double kOutputPerAmp = 5.5e3;

    // One resonator, as the two capacitor voltages. With the output voltage
    // y of the op-amp:
    //
    //     C dq1/dt = (y - q1) / R2 - (q1 + q2) / R1
    //     C dq2/dt = -(q1 + q2) / R1
    //
    // While the op-amp is inside its rails, y = spike + q1 + q2. Outside,
    // y stays at the rail. The step is the trapezoidal rule: the new state
    // is `p + drive * y`, where p holds everything known.
    struct Resonator {
        double charge1 = 0.0;
        double charge2 = 0.0;
        double output = 0.0;
        // The trapezoidal step.
        double a11 = 0.0;
        double a12 = 0.0;
        double a21 = 0.0;
        double a22 = 0.0;
        double drive1 = 0.0;
        double drive2 = 0.0;
        double solve = 1.0; // 1 / (1 - drive1 - drive2)

        double process(const double spike) noexcept {
            const double p1 = a11 * charge1 + a12 * charge2 + drive1 * output;
            const double p2 = a21 * charge1 + a22 * charge2 + drive2 * output;
            output = std::clamp((spike + p1 + p2) * solve, -kRailVolts,
                                kRailVolts);
            charge1 = p1 + drive1 * output;
            charge2 = p2 + drive2 * output;
            return output;
        }
    };

    static double position(const float value) noexcept {
        return static_cast<double>(clamp01(finiteOr(value, 0.5f)));
    }

    // Silence. The charge of the envelope capacitor stays.
    void sleep() noexcept {
        decimator_.reset();
        for (Resonator& resonator : resonators_)
            resonator.charge1 = resonator.charge2 = resonator.output = 0.0;
        spike_ = 0.0;
        lowState_ = highState1_ = highState2_ = 0.0;
        quietSamples_ = 0;
        tune_ = targetTune_;
        decay_ = targetDecay_;
        configure();
        asleep_ = true;
    }

    // The voltage of the mixer node, from the table.
    double mixerVolts(const double current) const noexcept {
        const double place = std::min(std::abs(current) / mixerLimitAmps_,
                                      1.0) *
                             kMixerTableSteps;
        const std::size_t index =
            std::min(static_cast<std::size_t>(place),
                     static_cast<std::size_t>(kMixerTableSteps - 1));
        const double fraction = place - static_cast<double>(index);
        const double volts =
            mixerTable_[index] +
            fraction * (mixerTable_[index + 1] - mixerTable_[index]);
        return std::copysign(volts, current);
    }

    // One smoothing step. It ends on the target.
    double glide(const double value, const double target) const noexcept {
        const double next = value + smoothing_ * (target - value);
        return std::abs(target - next) < 1e-6 ? target : next;
    }

    // Sets the resonators and the envelope from the knob positions. TUNE
    // scales the capacitors: one octave down to one octave up. DECAY scales
    // the time of the VCA envelope and of the three rings by the same
    // factor, a quarter to four times. For the rings it scales R1 up and R2
    // down, which leaves the frequency alone.
    void configure() noexcept {
        const double pitch = std::exp2(2.0 * tune_ - 1.0);
        const double time = std::exp2(4.0 * decay_ - 2.0);
        for (std::size_t i = 0; i < resonators_.size(); ++i) {
            const ResonatorParts& parts = kResonators[i];
            const double across = parts.acrossOhms * time;
            const double ground = kGroundOhms / time;
            const double farads =
                1.0 / (kTwoPi * parts.hertz * pitch *
                       std::sqrt(parts.acrossOhms * kGroundOhms));
            // dq/dt = A q + b y with half a step folded in.
            const double half = 0.5 * step_ / farads;
            const double m11 = -half * (1.0 / ground + 1.0 / across);
            const double m12 = -half / across;
            const double b1 = half / ground;
            // The inverse of I - A.
            const double p11 = 1.0 - m11;
            const double p22 = 1.0 - m12;
            const double scale = 1.0 / (p11 * p22 - m12 * m12);
            const double i11 = p22 * scale;
            const double i12 = m12 * scale;
            const double i22 = p11 * scale;
            Resonator& resonator = resonators_[i];
            resonator.a11 = i11 * (1.0 + m11) + i12 * m12;
            resonator.a12 = i11 * m12 + i12 * (1.0 + m12);
            resonator.a21 = i12 * (1.0 + m11) + i22 * m12;
            resonator.a22 = i12 * m12 + i22 * (1.0 + m12);
            resonator.drive1 = i11 * b1;
            resonator.drive2 = i12 * b1;
            resonator.solve =
                1.0 / (1.0 - resonator.drive1 - resonator.drive2);
        }
        envelopeDrop_ = step_ / (kEnvelopeOhms * time * kEnvelopeFarads);
        baseOhms_ = kEnvelopeOhms * time;
    }

    // The voltage across a pair of antiparallel diodes that a current source
    // and a conductance feed:
    //
    //     conductance * v + 2 Is sinh(v / slope) = current
    //
    // The start value is above the solution, where Newton's method goes down
    // to it without overshoot. It runs once, for the table.
    static double diodeVolts(const double current,
                             const double conductance) noexcept {
        const double drive = std::abs(current);
        double v = std::min(drive / conductance,
                            kDiodeSlopeVolts *
                                std::asinh(drive / (2.0 * kDiodeAmps)));
        for (int i = 0; i < kNewtonSteps; ++i) {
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

    // One sample at the oversampled rate.
    double tick() noexcept {
        spike_ *= spikeDecay_;
        double current = 0.0;
        for (std::size_t i = 0; i < resonators_.size(); ++i)
            current += resonators_[i].process(spike_) / kResonators[i].mixOhms;
        const double collector = mixerVolts(current) * kCollectorShare;

        double over = envelope_ - kBaseEmitterVolts;
        over = over > kSilentVolts ? over : 0.0;
        envelope_ -= over * envelopeDrop_;
        const double emitter = kVcaReverseGain * over / baseOhms_ *
                               (std::exp(collector / kVcaSlopeVolts) - 1.0);

        // The output amplifier inverts.
        lowState_ += lowpass_ * (-emitter * kOutputPerAmp - lowState_);
        const double g = highpassG_;
        const double k = 1.0 / kOutputHighpassQ;
        const double high = (lowState_ - (g + k) * highState1_ - highState2_) /
                            (1.0 + g * (g + k));
        const double band = g * high + highState1_;
        const double low = g * band + highState2_;
        highState1_ = g * high + band;
        highState2_ = g * band + low;
        return kOutputHighpassGain * high;
    }

    double targetTune_ = 0.5;
    double targetDecay_ = 0.5;
    double tune_ = 0.5;
    double decay_ = 0.5;

    double rate_ = 192000.0;
    double step_ = 1.0 / 192000.0;
    double smoothing_ = 1.0;
    double spikeDecay_ = 0.0;
    double lowpass_ = 1.0;
    double highpassG_ = 0.0;
    double envelopeDrop_ = 0.0;
    double baseOhms_ = kEnvelopeOhms;
    double hostStep_ = 1.0 / 48000.0;
    int sleepSamples_ = 2400;

    std::array<Resonator, 3> resonators_{};
    double spike_ = 0.0;
    double envelope_ = 0.0; // C119
    double lowState_ = 0.0;
    double highState1_ = 0.0;
    double highState2_ = 0.0;
    int quietSamples_ = 0;
    bool asleep_ = true;

    double mixerLimitAmps_ = 0.0;
    std::array<double, kMixerTableSteps + 1> mixerTable_{};
    Decimator<kOversampling> decimator_;
};

} // namespace nineohnine::dsp
