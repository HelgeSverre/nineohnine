#pragma once

// The bass drum of the TR-909, as a reduced model of its circuit. The
// component names and values are those of the service notes; the analysis is
// in docs/research/01-bass-snare.md, section 3.
//
// The signal path:
// - One triangle oscillator. Every trigger empties its integrator, so each
//   hit starts at 0 V, rising. Between hits it runs free.
// - A capacitor, C9, that the trigger charges and TUNE discharges, adds to
//   the oscillator frequency. The sweep is linear in Hz. It starts near
//   270 Hz and ends at the rest pitch. TUNE sets only its time constant.
// - Two diodes round the triangle to a pseudo-sine.
// - The body VCA is one saturated transistor. Its envelope, C8, is held at
//   the accent level by a timer for about 70 ms and then decays through
//   DECAY. The transistor needs about 0.55 V, so the tail ends abruptly.
// - The click is the edge at the end of the trigger pulse through a
//   resonant low-pass. It is mixed with low-passed noise and goes through
//   a second VCA with a short envelope, C12. ATTACK is the divider between
//   that mix and the VCA.
//
// The voice runs at twice the host rate. The triangle turns at exact
// sub-sample times, and the diodes add harmonics that fall fast enough for
// that rate. The decimator delays the output by 8 host samples.
//
// Where a measured value of real units differs from the value that the
// printed parts give, the constant follows the measurement and its comment
// says so.
//
// This file also holds the circuit blocks that the snare drum shares with
// the bass drum, in the namespace `drumcircuit`.

#include "common.h"

namespace nineohnine::dsp {

namespace drumcircuit {

inline constexpr double kThermalVoltage = 0.02585;
// The drop of a 1SS133 that charges an envelope capacitor.
inline constexpr double kDiodeDrop = 0.6;

// The accent buffer: the 5 V DAC range times 1 + 10k/4.7k. The op-amp
// clips near 13.8 V, which only a level above 55/63 reaches.
inline constexpr double kAccentRange = 5.0 * 3.13;
inline constexpr double kAccentLimit = 13.8;

// The gains of the 2SC2603 "(S)" VCA transistors. The reverse gain is not
// known. 6.5 is the value that the lemus project fitted to the level
// balance of the voices; with it the model gives the measured accent
// steps. It also gives more second harmonic than the measured units have
// (see the open questions of the report), which a value near 100 would
// repair at the price of wrong accent steps.
inline constexpr double kForwardGain = 350.0;
inline constexpr double kReverseGain = 6.5;
// The effective saturation current of the base junction. It puts the
// threshold of the VCAs near 0.55 V.
inline constexpr double kBaseSaturationCurrent = 1.7e-15;

// A voice is silent when the base current of each of its VCAs is below
// this value: about 100 dB below the current of an accented hit.
inline constexpr double kSilentCurrent = 1.0e-10;

// The output of the accent buffer for a level of code / 63.
inline double accentVoltage(const float level) noexcept {
    return std::min(kAccentRange * static_cast<double>(clamp01(level)),
                    kAccentLimit);
}

// The base junction of a VCA transistor, fed from a capacitor at `voltage`
// through `resistance`. current() returns the solution of
//
//     voltage = current * resistance + VT * ln(1 + current / IS)
//
// The unknown is the base voltage. The envelopes move slowly, so one
// Newton step per call from the last solution keeps up with them. The
// equation is convex: a step from above comes closer from above, and a
// step from below lands above, where the bound of the logarithm limits
// it.
//
// For a capacitor C whose only way out is the base, call current() with
// the resistance plus dt / C and take current * dt / C from the capacitor.
// That is an implicit Euler step, stable at every sample rate.
class Junction {
public:
    void reset() noexcept { base_ = 0.0; }

    double current(const double voltage, const double resistance) noexcept {
        if (!(voltage > 0.0)) {
            base_ = 0.0;
            return 0.0;
        }
        const double scale = resistance * kBaseSaturationCurrent;
        const double start = std::min(base_, voltage);
        const double e = std::exp(start / kThermalVoltage);
        const double error = start + scale * (e - 1.0) - voltage;
        double next = start - error / (1.0 + scale * e / kThermalVoltage);
        if (next > start + kThermalVoltage)
            next = std::min(
                next, kThermalVoltage * std::log1p(voltage / scale));
        base_ = std::min(next, voltage);
        return (voltage - base_) / resistance;
    }

private:
    double base_ = 0.0;
};

// The Newton steps of a VCA node after its linear start. The node moves
// by less than the thermal voltage, and more steps than one change the
// output by less than 0.01 dB.
inline constexpr int kVcaIterations = 1;

// The saturated-transistor VCA. The collector sits on a node that a source
// `sourceVoltage` drives through `sourceResistance`; the emitter is at a
// virtual ground. The function solves the node voltage v from
//
//     (sourceVoltage - v) / sourceResistance = Ic(v)
//     Ic(v) = Ib * (x - 1 - 1/br) / (x/bf + 1/br),  x = exp(v / VT)
//
// and returns the emitter current, Ic + Ib. The node solve matters when
// the conductance of the transistor comes near that of the node, as in
// the snappy VCAs of the snare drum.
inline double saturatedVca(const double sourceVoltage,
                           const double sourceResistance,
                           const double base, const double forwardGain,
                           const double reverseGain) noexcept {
    if (!(base > 0.0))
        return 0.0;
    const double inverseForward = 1.0 / forwardGain;
    const double inverseReverse = 1.0 / reverseGain;
    const double slopeScale =
        base *
        (inverseReverse + (1.0 + inverseReverse) * inverseForward) /
        kThermalVoltage;
    // The first step starts at v = 0 and needs no exponential.
    const double restDenominator = inverseForward + inverseReverse;
    const double restCurrent = -base * inverseReverse / restDenominator;
    const double restSlope =
        slopeScale / (restDenominator * restDenominator);
    const double conductance = 1.0 / sourceResistance;
    double v = (sourceVoltage * conductance - restCurrent) /
               (conductance + restSlope);
    for (int i = 0; i < kVcaIterations; ++i) {
        const double x = std::exp(v / kThermalVoltage);
        const double denominator = x * inverseForward + inverseReverse;
        const double collector =
            base * (x - 1.0 - inverseReverse) / denominator;
        const double slope = slopeScale * x / (denominator * denominator);
        const double error = (sourceVoltage - v) * conductance - collector;
        v += error / (conductance + slope);
    }
    return (sourceVoltage - v) * conductance + base;
}

// The diode shaper: a triangle through `inputResistance` into two
// anti-parallel 1SS133 to ground, loaded by `loadResistance`. The table
// holds the solution of
//
//     (in - v) / Rin = 2 IS sinh(v / (N VT)) + v / Rload
//
// for inputs from 0 to `maximum`. The function is odd.
class DiodeShaper {
public:
    void design(const double inputResistance, const double loadResistance,
                const double maximum) noexcept {
        // The fit of the 1SS133 curve that the report gives.
        constexpr double kSaturationCurrent = 1.45e-9;
        const double slopeVoltage = 1.71 * kThermalVoltage;
        scale_ = static_cast<double>(kSize - 1) / maximum;
        for (std::size_t i = 0; i < kSize; ++i) {
            const double in = static_cast<double>(i) / scale_;
            // Both start values are upper bounds, and the equation is
            // convex for v >= 0.
            double v = std::min(
                in * loadResistance / (inputResistance + loadResistance),
                slopeVoltage * std::asinh(in / (2.0 * kSaturationCurrent *
                                                inputResistance)));
            for (int k = 0; k < 40; ++k) {
                const double diode = 2.0 * kSaturationCurrent *
                                     std::sinh(v / slopeVoltage);
                const double diodeSlope = 2.0 * kSaturationCurrent *
                                          std::cosh(v / slopeVoltage) /
                                          slopeVoltage;
                const double error =
                    v + inputResistance * (diode + v / loadResistance) - in;
                const double step =
                    error / (1.0 + inputResistance *
                                       (diodeSlope + 1.0 / loadResistance));
                v -= step;
                if (std::abs(step) < 1e-13)
                    break;
            }
            table_[i] = v;
        }
    }

    double process(const double in) const noexcept {
        const double position =
            std::min(std::abs(in) * scale_, static_cast<double>(kSize - 1));
        const std::size_t index = std::min(
            static_cast<std::size_t>(position), kSize - 2);
        const double fraction = position - static_cast<double>(index);
        const double v =
            table_[index] + fraction * (table_[index + 1] - table_[index]);
        return in < 0.0 ? -v : v;
    }

private:
    static constexpr std::size_t kSize = 1025;
    std::array<double, kSize> table_{};
    double scale_ = 1.0;
};

// A one-pole low-pass, y += k * (x - y), and the high-pass that is the
// input minus that low-pass.
struct OnePole {
    double state = 0.0;

    double lowpass(const double input, const double k) noexcept {
        state += k * (input - state);
        return state;
    }

    double highpass(const double input, const double k) noexcept {
        state += k * (input - state);
        return input - state;
    }
};

// The coefficient of a OnePole with its corner at `frequency`.
inline double cornerCoefficient(const double frequency,
                                const double sampleRate) noexcept {
    return onePoleCoefficient(1.0 / (kTwoPi * frequency), sampleRate);
}

// A state-variable filter in the topology-preserving form, for the
// Sallen-Key stages. Its corner is exact at every sample rate.
class StateVariable {
public:
    void design(const double frequency, const double q,
                const double sampleRate) noexcept {
        const double g = std::tan(
            kPi * std::min(frequency, 0.49 * sampleRate) / sampleRate);
        damping_ = 1.0 / q;
        a1_ = 1.0 / (1.0 + g * (g + damping_));
        a2_ = g * a1_;
        a3_ = g * a2_;
    }

    void reset() noexcept {
        first_ = 0.0;
        second_ = 0.0;
    }

    double lowpass(const double input) noexcept {
        step(input);
        return low_;
    }

    double highpass(const double input) noexcept {
        step(input);
        return input - damping_ * band_ - low_;
    }

private:
    void step(const double input) noexcept {
        const double v3 = input - second_;
        band_ = a1_ * first_ + a2_ * v3;
        low_ = second_ + a2_ * first_ + a3_ * v3;
        first_ = 2.0 * band_ - first_;
        second_ = 2.0 * low_ - second_;
    }

    double damping_ = 1.0;
    double a1_ = 0.0;
    double a2_ = 0.0;
    double a3_ = 0.0;
    double first_ = 0.0;
    double second_ = 0.0;
    double band_ = 0.0;
    double low_ = 0.0;
};

// The position of a pot wiper, from the positions measured at each quarter
// of the knob travel, with straight lines between them.
inline double potTaper(const std::array<double, 5>& points,
                       const double knob) noexcept {
    const double position = 4.0 * std::clamp(knob, 0.0, 1.0);
    const std::size_t index =
        std::min(static_cast<std::size_t>(position), std::size_t{3});
    const double fraction = position - static_cast<double>(index);
    return points[index] + fraction * (points[index + 1] - points[index]);
}

// The sample rate that a voice works with for a host rate that may be
// invalid.
inline double safeSampleRate(const double sampleRate) noexcept {
    if (!std::isfinite(sampleRate) || sampleRate <= 0.0)
        return 44100.0;
    return std::clamp(sampleRate, 8000.0, 768000.0);
}

// The time constant of the smoothing of knobs that act as a gain or as a
// frequency.
inline constexpr double kSmoothingTime = 0.005;

// The host samples that a voice keeps running after it fell silent, so
// that the decimator empties.
inline constexpr int kTailSamples = 24;

} // namespace drumcircuit

class BassDrum {
public:
    struct Params {
        float tune = 0.5f;   // 909 TUNE: the time of the pitch sweep
        float attack = 0.5f; // 909 ATTACK: the level of the click
        float decay = 0.5f;  // 909 DECAY
        float pitch = 0.5f;  // extended: base pitch, 0.5 = stock, +-1 octave
        float depth = 0.5f;  // extended: range of the pitch sweep, 0.5 = stock
        float drive = 0.0f;  // extended: output saturation, 0 = stock (none)
    };

    void prepare(const double sampleRate) {
        using namespace drumcircuit;
        const double hostRate = safeSampleRate(sampleRate);
        hostDt_ = 1.0 / hostRate;
        rate_ = kOversampling * hostRate;
        dt_ = 1.0 / rate_;
        triggerSamples_ = toSamples(kTriggerTime);
        pulseSamples_ = toSamples(kTriggerTime + kPulseExtraTime);

        shaper_.design(kR52, kR53 + kR43, 1.02 * kThreshold);
        noise_.prepare(rate_);
        clickFilter_.design(kClickFrequency, kClickQ, rate_);

        resetDecay_ = std::exp(-dt_ / (kR51 * kC14));
        switchDecay_ = std::exp(-dt_ / (kR14 * kC5));
        clickHighpassK_ = cornerCoefficient(kClickHighpass, rate_);
        couplingK_ = cornerCoefficient(kCouplingHighpass, rate_);
        noiseHighpassK_ = cornerCoefficient(kNoiseHighpass, rate_);
        noiseLowpassK_ = cornerCoefficient(kNoiseLowpass, rate_);
        // The envelopes run at the host rate.
        holdChargeK_ = onePoleCoefficient(kR20 * kC7, hostRate);
        holdReleaseK_ = onePoleCoefficient(kR18 * kC7, hostRate);
        attackChargeK_ = onePoleCoefficient(kR41 * kC12, hostRate);
        smoothingK_ = onePoleCoefficient(kSmoothingTime, hostRate);

        update();
        reset();
    }

    void reset() noexcept {
        noise_.reset();
        decimator_.reset();
        clickFilter_.reset();
        // The switch Q8 rests at +15 V, and C2 is charged to it.
        switchVoltage_ = kSupply;
        clickHighpass_.state = kSupply;
        coupling_.state = 0.0;
        noiseHighpass_.state = 0.0;
        noiseLowpass_.state = 0.0;
        triangle_ = 0.0;
        rising_ = true;
        sweepCapacitor_ = 0.0;
        holdCapacitor_ = 0.0;
        bodyCapacitor_ = 0.0;
        attackCapacitor_ = 0.0;
        bodyJunction_.reset();
        attackJunction_.reset();
        bodyBase_ = 0.0;
        attackBase_ = 0.0;
        accent_ = 0.0;
        time_ = kTimeEnd;
        quietSamples_ = 0;
        active_ = false;
        snapSmoothing();
    }

    void setParams(const Params& params) noexcept {
        params_.tune = clamp01(params.tune);
        params_.attack = clamp01(params.attack);
        params_.decay = clamp01(params.decay);
        params_.pitch = clamp01(params.pitch);
        params_.depth = clamp01(params.depth);
        params_.drive = clamp01(params.drive);
        update();
        // A silent voice has nothing that could click.
        if (!active_)
            snapSmoothing();
    }

    void trigger(const float level) noexcept {
        accent_ = drumcircuit::accentVoltage(level);
        time_ = 0;
        quietSamples_ = 0;
        active_ = true;
    }

    float process() noexcept {
        if (!active_) {
            // The noise register and the oscillator run on between hits.
            for (int i = 0; i < kOversampling; ++i) {
                noise_.next();
                advanceTriangle(pitch_ * kRestTravel * dt_);
            }
            return 0.0f;
        }
        const bool quiet = stepEnvelopes();
        for (int i = 0; i < kOversampling; ++i)
            decimator_.push(step());
        const float out = decimator_.read();
        if (!std::isfinite(out)) {
            reset();
            return 0.0f;
        }
        if (!quiet) {
            quietSamples_ = 0;
        } else if (++quietSamples_ > drumcircuit::kTailSamples) {
            bodyCapacitor_ = 0.0;
            attackCapacitor_ = 0.0;
            bodyBase_ = 0.0;
            attackBase_ = 0.0;
            decimator_.reset();
            active_ = false;
        }
        return std::clamp(out, -kOutputLimit, kOutputLimit);
    }

private:
    static constexpr int kOversampling = 2;
    static constexpr std::uint32_t kTimeEnd = 0x7fffffffu;

    // The trigger is one scan of the firmware: 1.92 or 2.11 ms. The pulse
    // that Q2 makes of it, n2, ends about 0.3 ms later.
    static constexpr double kTriggerTime = 2.0e-3;
    static constexpr double kPulseExtraTime = 0.3e-3;
    static constexpr double kSupply = 15.0;
    static constexpr double kPulseVoltage = 14.9;

    // The pitch envelope: n2 charges C9 through D7 and R21. C9 discharges
    // through R57 + TUNE, parallel with R26 into the frequency summer.
    static constexpr double kR21 = 2.2e3;
    static constexpr double kC9 = 0.33e-6;
    static constexpr double kR57 = 22e3;
    static constexpr double kR26 = 330e3;
    static constexpr double kR28 = 150e3;
    static constexpr double kTunePot = 100e3;
    // The track of the TUNE pot at each quarter of its travel. The values
    // follow from the time constants of the sweep measured on a real unit:
    // 7.6, 9.7, 11.8, 14.5 and 29.1 ms. The printed parts with an ideal
    // pot would give 6.8 to 29.4 ms.
    static constexpr std::array<double, 5> kTuneTaper{0.028, 0.103, 0.181,
                                                      0.287, 0.983};

    // The oscillator. The printed parts give a rest pitch of 54 Hz and
    // 36 Hz per volt. Real units measure 49.2 to 49.5 Hz (two units) or
    // 52.5 Hz (others); the model uses the first.
    static constexpr double kRestPitch = 49.4;
    // The frequency that 1 V on C9 adds: R28 / R26 of the rest pitch per
    // 1.5 V, times a fitted factor. The measured sweep is 211 to 229 Hz
    // high; the printed ratio alone would give 194 Hz. With the factor the
    // sweep starts near 272 Hz.
    static constexpr double kSweepTrim = 1.15;
    static constexpr double kSweepPerVolt =
        kRestPitch / 1.5 * (kR28 / kR26) * kSweepTrim;
    // The comparator thresholds: the op-amp swing times 47 / 147.
    static constexpr double kThreshold = 4.48;
    // The volts per second that the triangle travels per Hz.
    static constexpr double kTravelPerHertz = 4.0 * kThreshold;
    static constexpr double kRestTravel = kTravelPerHertz * kRestPitch;
    static constexpr double kR51 = 2.2e3;
    static constexpr double kC14 = 0.033e-6;

    // The shaper and the divider to the collector of the body VCA.
    static constexpr double kR52 = 10e3;
    static constexpr double kR53 = 2.2e3;
    static constexpr double kR43 = 47.0;
    static constexpr double kBodyDivider = kR43 / (kR53 + kR43);
    static constexpr double kBodyNode = kR43 * kR53 / (kR53 + kR43);

    // The hold timer: n2 charges C7 through D6 and R20; C7 bleeds through
    // R18 into Q3, which keeps the accent gate Q4 open.
    static constexpr double kR20 = 6.8e3;
    static constexpr double kC7 = 0.033e-6;
    static constexpr double kR18 = 470e3;
    static constexpr double kHoldPeak = 14.3;
    static constexpr double kHoldFloor = 0.55;
    // The voltages on C7 between which Q4 lets go. They are fitted to the
    // level of the body over time measured on a real unit: the gate closes
    // from 62 to 80 ms after the trigger. A plain calculation from the
    // parts gives 47 ms, a SPICE run 50 to 60 ms.
    static constexpr double kHoldOpen = 0.84;
    static constexpr double kHoldClosed = 0.64;

    // The body envelope: Q4 charges C8 through R35 and D9, with the soft
    // knee of D8 above 3.23 V. C8 drains through DECAY + R58 and through
    // R54 into the base of the VCA.
    static constexpr double kR35 = 1.8e3;
    // The printed value is 0.33 uF. 0.40 uF, inside the tolerance of the
    // tantalum part, fits the decay times measured on a real unit.
    static constexpr double kC8 = 0.40e-6;
    static constexpr double kR58 = 47e3;
    static constexpr double kR54 = 470e3;
    static constexpr double kKneeVoltage = 3.23;
    static constexpr double kKneeSlope = 0.82;
    static constexpr double kDecayPot = 1e6;
    // The track of the DECAY pot at each quarter of its travel. The values
    // are fitted, together with the hold above, to the times to -20 dB
    // measured on a real unit: 106, 152, 174, 213 and 289 ms.
    static constexpr std::array<double, 5> kDecayTaper{0.0, 0.105, 0.156,
                                                       0.280, 0.668};

    // The attack envelope: the accent charges C12 through Q5 and R41
    // during the trigger. Its only discharge is R42 into the base.
    static constexpr double kR41 = 22e3;
    static constexpr double kC12 = 0.033e-6;
    static constexpr double kR42 = 470e3;
    static constexpr double kGateDrop = 0.1;

    // The click: the switch Q8 falls while n2 is high (R14, C5) and snaps
    // back to +15 V at its end. C2 into R7 and R15 is a high-pass and a
    // divider by two; the Sallen-Key stage around Q9 is a resonant
    // low-pass; C11 couples it through R44 into the attack mix.
    static constexpr double kR14 = 22e3;
    static constexpr double kC5 = 0.0068e-6;
    static constexpr double kClickHighpass = 241.0;
    static constexpr double kClickFrequency = 5257.0;
    static constexpr double kClickQ = 3.40;
    static constexpr double kCouplingHighpass = 15.0;
    // The printed value is 22k. With it the click is 4.4 dB louder than on
    // two measured units; 36k is the fitted value of the lemus project.
    static constexpr double kR44 = 36e3;
    // Keeps the states of the click filters out of the denormal range.
    static constexpr double kTinyVoltage = 1e-18;

    // The attack noise: the 15 V bit stream through R10 / R9, C15 (a
    // high-pass), R46 with C13 (a low-pass) and R45.
    static constexpr double kNoiseVolts = 7.5 * 4.7 / 16.7;
    static constexpr double kNoiseHighpass = 26.0;
    static constexpr double kNoiseLowpass = 530.0;
    static constexpr double kNoiseResistance = 12.8e3;

    // The attack mix: R56 to ground, the ATTACK rheostat VR3, and R55 at
    // the collector of the attack VCA.
    static constexpr double kR56 = 330.0;
    static constexpr double kR55 = 47.0;
    static constexpr double kAttackPot = 500.0;

    // The amperes of emitter current that give an output of 1. It puts the
    // peak of an accented hit, with the knobs at their centre, at 0.5.
    static constexpr double kOutputGain = 1.0 / 66.0e-6;
    static constexpr float kOutputLimit = 2.0f;
    // The output saturation at Drive 1: tanh(kDriveGain * x), scaled so
    // that a level of kDriveReference stays where it is.
    static constexpr double kDriveGain = 12.0;
    static constexpr double kDriveReference = 0.5;

    std::uint32_t toSamples(const double seconds) const noexcept {
        return static_cast<std::uint32_t>(std::lround(seconds * rate_));
    }

    // Turns the knob positions into the values that the steps use.
    void update() noexcept {
        using namespace drumcircuit;
        const double tuneResistance =
            kR57 +
            kTunePot * potTaper(kTuneTaper,
                                static_cast<double>(params_.tune));
        const double drain = 1.0 / tuneResistance + 1.0 / kR26;
        const double charge = 1.0 / kR21 + drain;
        sweepTarget_ = (kPulseVoltage - kDiodeDrop) / kR21 / charge;
        sweepChargeDecay_ = std::exp(-dt_ * charge / kC9);
        sweepDecay_ = std::exp(-dt_ * drain / kC9);

        bodyDrain_ =
            1.0 /
            (kR58 + kDecayPot * potTaper(kDecayTaper,
                                         static_cast<double>(params_.decay)));

        attackTarget_ = static_cast<double>(params_.attack);
        // One octave down to one octave up, for the whole oscillator: the
        // sweep keeps its ratio to the rest pitch.
        pitchTarget_ =
            std::pow(2.0, 2.0 * static_cast<double>(params_.pitch) - 1.0);
        // No sweep to twice the stock sweep.
        depthTarget_ = 2.0 * static_cast<double>(params_.depth);
        driveTarget_ = static_cast<double>(params_.drive);
    }

    void snapSmoothing() noexcept {
        attack_ = attackTarget_;
        pitch_ = pitchTarget_;
        depth_ = depthTarget_;
        drive_ = driveTarget_;
        updateAttackNetwork();
    }

    // The ATTACK network: the ohms that turn the click and noise currents
    // into the open voltage at the collector of the attack VCA, and the
    // resistance of that node.
    void updateAttackNetwork() noexcept {
        const double rheostat = kAttackPot * (1.0 - attack_);
        const double loop = kR56 + rheostat + kR55;
        attackTransfer_ = kR56 * kR55 / loop;
        attackNode_ = kR55 * (rheostat + kR56) / loop;
    }

    // Moves the triangle by `travel` volts and turns it at the thresholds
    // at the exact place.
    void advanceTriangle(double travel) noexcept {
        travel = std::min(travel, 2.0 * kThreshold);
        for (int i = 0; i < 4; ++i) {
            const double room =
                rising_ ? kThreshold - triangle_ : triangle_ + kThreshold;
            if (travel < room) {
                triangle_ += rising_ ? travel : -travel;
                return;
            }
            triangle_ = rising_ ? kThreshold : -kThreshold;
            rising_ = !rising_;
            travel -= room;
        }
    }

    // One step of the knob smoothing and of the two amplitude envelopes,
    // at the host rate. The envelopes are slow, and the images of their
    // steps lie where the decimator removes them. Returns whether both
    // VCAs are shut.
    bool stepEnvelopes() noexcept {
        using namespace drumcircuit;
        const bool trigger = time_ < triggerSamples_;
        const bool pulse = time_ < pulseSamples_;

        attack_ += smoothingK_ * (attackTarget_ - attack_);
        pitch_ += smoothingK_ * (pitchTarget_ - pitch_);
        depth_ += smoothingK_ * (depthTarget_ - depth_);
        drive_ += smoothingK_ * (driveTarget_ - drive_);
        updateAttackNetwork();

        // The hold timer and the gate Q4.
        holdCapacitor_ += pulse
                              ? holdChargeK_ * (kHoldPeak - holdCapacitor_)
                              : holdReleaseK_ * (kHoldFloor - holdCapacitor_);
        const double opening = std::clamp(
            (holdCapacitor_ - kHoldClosed) / (kHoldOpen - kHoldClosed), 0.0,
            1.0);
        const double gate = opening * opening * (3.0 - 2.0 * opening);

        // The body envelope: an implicit step for its resistors, then one
        // for the base current.
        const double kneed =
            accent_ < kKneeVoltage
                ? accent_
                : kKneeVoltage + kKneeSlope * (accent_ - kKneeVoltage);
        const double source = kneed - kDiodeDrop;
        const double chargeConductance =
            source > bodyCapacitor_ ? gate / kR35 : 0.0;
        const double bodyStep = hostDt_ / kC8;
        bodyCapacitor_ =
            (bodyCapacitor_ + bodyStep * chargeConductance * source) /
            (1.0 + bodyStep * (chargeConductance + bodyDrain_));
        bodyBase_ = bodyJunction_.current(bodyCapacitor_, kR54 + bodyStep);
        bodyCapacitor_ -= bodyBase_ * bodyStep;

        // The attack envelope.
        const double attackSource = accent_ - kGateDrop;
        if (trigger && attackSource > attackCapacitor_)
            attackCapacitor_ +=
                attackChargeK_ * (attackSource - attackCapacitor_);
        const double attackStep = hostDt_ / kC12;
        attackBase_ =
            attackJunction_.current(attackCapacitor_, kR42 + attackStep);
        attackCapacitor_ -= attackBase_ * attackStep;

        return !pulse && bodyBase_ < kSilentCurrent &&
               attackBase_ < kSilentCurrent;
    }

    // One sample at the oversampled rate.
    double step() noexcept {
        using namespace drumcircuit;
        const bool trigger = time_ < triggerSamples_;
        const bool pulse = time_ < pulseSamples_;
        if (time_ < kTimeEnd)
            ++time_;

        // The pitch envelope. It does not depend on the accent.
        if (pulse) {
            sweepCapacitor_ =
                sweepTarget_ +
                (sweepCapacitor_ - sweepTarget_) * sweepChargeDecay_;
        } else {
            sweepCapacitor_ *= sweepDecay_;
            if (sweepCapacitor_ < 1e-12)
                sweepCapacitor_ = 0.0;
        }
        const double frequency =
            pitch_ * (kRestPitch + depth_ * kSweepPerVolt * sweepCapacitor_);

        // The oscillator. The trigger empties the integrator through R51
        // and forces the comparator high.
        if (trigger) {
            triangle_ *= resetDecay_;
            rising_ = true;
        } else {
            advanceTriangle(kTravelPerHertz * frequency * dt_);
        }
        const double shaped = shaper_.process(triangle_) * kBodyDivider;
        const double body = saturatedVca(shaped, kBodyNode, bodyBase_,
                                         kForwardGain, kReverseGain);

        // The click.
        switchVoltage_ = pulse ? switchVoltage_ * switchDecay_ : kSupply;
        const double edge =
            0.5 * clickHighpass_.highpass(switchVoltage_, clickHighpassK_);
        const double ring = clickFilter_.lowpass(edge + kTinyVoltage);
        const double clickCurrent =
            coupling_.highpass(ring, couplingK_) / kR44;

        // The noise.
        const double bits = kNoiseVolts * static_cast<double>(noise_.next());
        const double noiseCurrent =
            noiseLowpass_.lowpass(
                noiseHighpass_.highpass(bits, noiseHighpassK_),
                noiseLowpassK_) /
            kNoiseResistance;

        const double attack =
            saturatedVca((clickCurrent + noiseCurrent) * attackTransfer_,
                         attackNode_, attackBase_, kForwardGain,
                         kReverseGain);

        // The output op-amp inverts.
        double out = -kOutputGain * (body + attack);
        if (drive_ > 1e-6) {
            const double gain = kDriveGain * drive_;
            out = std::tanh(gain * out) * kDriveReference /
                  std::tanh(gain * kDriveReference);
        }
        return std::clamp(out, -static_cast<double>(kOutputLimit),
                          static_cast<double>(kOutputLimit));
    }

    Params params_{};
    double rate_ = 2.0 * 44100.0;
    double dt_ = 1.0 / (2.0 * 44100.0);
    double hostDt_ = 1.0 / 44100.0;
    std::uint32_t triggerSamples_ = 0;
    std::uint32_t pulseSamples_ = 0;

    // Values that prepare() sets.
    double resetDecay_ = 0.0;
    double holdChargeK_ = 1.0;
    double holdReleaseK_ = 1.0;
    double attackChargeK_ = 1.0;
    double switchDecay_ = 0.0;
    double clickHighpassK_ = 1.0;
    double couplingK_ = 1.0;
    double noiseHighpassK_ = 1.0;
    double noiseLowpassK_ = 1.0;
    double smoothingK_ = 1.0;

    // Values that update() sets from the knobs.
    double sweepTarget_ = 0.0;
    double sweepChargeDecay_ = 0.0;
    double sweepDecay_ = 0.0;
    double bodyDrain_ = 0.0;
    double attackTarget_ = 0.5;
    double pitchTarget_ = 1.0;
    double depthTarget_ = 1.0;
    double driveTarget_ = 0.0;

    // The smoothed knobs and what follows from them.
    double attack_ = 0.5;
    double pitch_ = 1.0;
    double depth_ = 1.0;
    double drive_ = 0.0;
    double attackTransfer_ = 0.0;
    double attackNode_ = 1.0;

    // The state of the circuit.
    double accent_ = 0.0;
    std::uint32_t time_ = kTimeEnd;
    double triangle_ = 0.0;
    bool rising_ = true;
    double sweepCapacitor_ = 0.0;
    double holdCapacitor_ = 0.0;
    double bodyCapacitor_ = 0.0;
    double attackCapacitor_ = 0.0;
    double bodyBase_ = 0.0;
    double attackBase_ = 0.0;
    double switchVoltage_ = kSupply;
    drumcircuit::Junction bodyJunction_;
    drumcircuit::Junction attackJunction_;
    drumcircuit::OnePole clickHighpass_{kSupply};
    drumcircuit::OnePole coupling_;
    drumcircuit::OnePole noiseHighpass_;
    drumcircuit::OnePole noiseLowpass_;
    drumcircuit::StateVariable clickFilter_;
    drumcircuit::DiodeShaper shaper_;
    Noise noise_;
    Decimator<kOversampling> decimator_;

    bool active_ = false;
    int quietSamples_ = 0;
};

} // namespace nineohnine::dsp
