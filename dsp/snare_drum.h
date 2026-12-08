#pragma once

// The snare drum of the TR-909, as a reduced model of its circuit. The
// component names and values are those of the service notes; the analysis is
// in docs/research/01-bass-snare.md, section 4.
//
// The signal path:
// - Two triangle oscillators. Their integrating capacitors are 10 nF and
//   6.8 nF, so the second runs 1.47 times as fast as the first by the
//   parts. Both take their frequency from one voltage: TUNE sets it from
//   1.25 to 2.5 V, and every trigger adds a short bump that does not
//   depend on the accent. The trigger resets both, so they start in
//   phase.
// - The two comparators share the trigger line, and through it each one
//   moves the lower threshold of the other. This pulls the pair toward a
//   ratio of 3:2.
// - Each triangle goes through its own diode shaper and its own VCA, with
//   an envelope that decays through the base of the VCA transistor.
// - The snappy noise is the shared noise through a resonant low-pass. It
//   splits in two branches. Branch A is a high-pass at 1.5 kHz into a VCA
//   whose envelope stays at the accent level for about 24 ms and then
//   falls toward a negative voltage, at a rate that TONE sets. Branch B is
//   a resonant high-pass at 4 kHz into a VCA that opens for a fraction of
//   a millisecond when the trigger ends. SNAPPY is the level of both.
//
// The oscillators and the envelopes run at twice the host rate. The noise
// path runs at four times the host rate when that rate is below 70 kHz and
// at twice the host rate above: the low-pass at 8.5 kHz is too close to
// the top of the audio band for less. Both decimators delay the output by
// 8 host samples.
//
// Where a measured value of real units differs from the value that the
// printed parts give, the constant follows the measurement and its comment
// says so.

#include "bass_drum.h"
#include "common.h"

namespace nineohnine::dsp {

class SnareDrum {
public:
    struct Params {
        float tune = 0.5f;      // 909 TUNE
        float tone = 0.5f;      // 909 TONE: decay of the snappy noise
        float snappy = 0.5f;    // 909 SNAPPY: level of the noise
        float decay = 0.5f;     // extended: decay of the two oscillators,
                                // 0.5 = stock
        float depth = 0.5f;     // extended: range of the pitch bend,
                                // 0.5 = stock
        float snapDecay = 0.5f; // extended: scales the noise decay,
                                // 0.5 = stock
    };

    void prepare(const double sampleRate) {
        using namespace drumcircuit;
        const double hostRate = safeSampleRate(sampleRate);
        hostDt_ = 1.0 / hostRate;
        rate_ = kOversampling * hostRate;
        dt_ = 1.0 / rate_;
        noiseSteps_ = hostRate < kFastNoiseBelow ? 2 : 1;
        const double noiseRate = noiseSteps_ * rate_;
        triggerSamples_ =
            static_cast<std::uint32_t>(std::lround(kTriggerTime * rate_));
        holdSamples_ = static_cast<std::uint32_t>(
            std::lround((kTriggerTime + kSnappyHoldTime) * rate_));

        firstShaper_.design(kShaperInput, kFirstLoad + kNodeShunt,
                            1.02 * kHighThreshold);
        secondShaper_.design(kShaperInput, kSecondLoad + kNodeShunt,
                             1.02 * kHighThreshold);
        noise_.prepare(noiseRate);
        noiseLowpass_.design(kNoiseLowpass, kNoiseLowpassQ, noiseRate);
        snapHighpass_.design(kSnapHighpass, kSnapHighpassQ, noiseRate);
        noiseInputK_ = cornerCoefficient(kNoiseInputHighpass, noiseRate);
        snappyHighpassK_ = cornerCoefficient(kSnappyHighpass, noiseRate);
        mixHighpassK_ = cornerCoefficient(kMixHighpass, hostRate);

        bendChargeDecay_ = std::exp(-dt_ / (kR247 * kC66));
        bendDecay_ = std::exp(-dt_ / (kC66 * (kR248 + kR249)));
        firstResetDecay_ = std::exp(-dt_ / (kResetResistance * kC69));
        secondResetDecay_ = std::exp(-dt_ / (kResetResistance * kC71));
        firstTravel_ = kFrequencyTrim * dt_ / (kIntegratorResistance * kC69);
        secondTravel_ =
            kFrequencyTrim * dt_ / (kIntegratorResistance * kC71);
        oscillatorSmoothingK_ = onePoleCoefficient(kSmoothingTime, rate_);
        firstNodeStep_ = hostDt_ / kC70;
        secondNodeStep_ = hostDt_ / kC79;
        // The envelopes run at the host rate.
        snappyChargeK_ = onePoleCoefficient(kSnappyChargeTime, hostRate);
        smoothingK_ = onePoleCoefficient(kSmoothingTime, hostRate);

        update();
        reset();
    }

    void reset() noexcept {
        noise_.reset();
        toneDecimator_.reset();
        noiseDecimator_.reset();
        fastNoiseDecimator_.reset();
        resetNoiseFilters();
        mixHighpass_.state = 0.0;
        triangle_ = {0.0, 0.0};
        high_ = {true, true};
        firstCapacitor_ = 0.0;
        firstNode_ = 0.0;
        secondCapacitor_ = 0.0;
        secondNode_ = 0.0;
        snappyCapacitor_ = 0.0;
        snapCapacitor_ = 0.0;
        firstJunction_.reset();
        secondJunction_.reset();
        snappyJunction_.reset();
        snapJunction_.reset();
        firstBase_ = 0.0;
        secondBase_ = 0.0;
        snappyBase_ = 0.0;
        snapBase_ = 0.0;
        accent_ = 0.0;
        time_ = kTimeEnd;
        quietSamples_ = 0;
        noiseQuietSamples_ = drumcircuit::kTailSamples + 1;
        active_ = false;
        wiper_ = wiperTarget_;
        bend_ = bendTarget_;
        snappy_ = snappyTarget_;
        // At rest C66 sits at the wiper voltage.
        bendCapacitor_ = wiper_;
    }

    void setParams(const Params& params) noexcept {
        params_.tune = clamp01(params.tune);
        params_.tone = clamp01(params.tone);
        params_.snappy = clamp01(params.snappy);
        params_.decay = clamp01(params.decay);
        params_.depth = clamp01(params.depth);
        params_.snapDecay = clamp01(params.snapDecay);
        update();
        // A silent voice has nothing that could click.
        if (!active_) {
            wiper_ = wiperTarget_;
            bend_ = bendTarget_;
            snappy_ = snappyTarget_;
            bendCapacitor_ = wiper_;
        }
    }

    void trigger(const float level) noexcept {
        accent_ = drumcircuit::accentVoltage(level);
        if (noiseQuietSamples_ > drumcircuit::kTailSamples)
            resetNoiseFilters();
        time_ = 0;
        quietSamples_ = 0;
        noiseQuietSamples_ = 0;
        active_ = true;
    }

    float process() noexcept {
        if (!active_) {
            // The noise register runs on between hits.
            for (int i = 0; i < kOversampling * noiseSteps_; ++i)
                noise_.next();
            return 0.0f;
        }
        const bool quiet = stepEnvelopes();
        // The noise path stops when both snappy VCAs have been shut for
        // long enough to empty its decimator. That is most of the tail of
        // a hit.
        if (snappyBase_ > 0.0 || snapBase_ > 0.0 || time_ < holdSamples_)
            noiseQuietSamples_ = 0;
        else if (noiseQuietSamples_ <= drumcircuit::kTailSamples)
            ++noiseQuietSamples_;
        const bool noiseRuns =
            noiseQuietSamples_ <= drumcircuit::kTailSamples;
        double noise = 0.0;
        for (int i = 0; i < kOversampling; ++i) {
            toneDecimator_.push(stepTones());
            if (!noiseRuns) {
                for (int k = 0; k < noiseSteps_; ++k)
                    noise_.next();
            } else if (noiseSteps_ == 2) {
                fastNoiseDecimator_.push(stepNoise());
                fastNoiseDecimator_.push(stepNoise());
            } else {
                noiseDecimator_.push(stepNoise());
            }
        }
        if (noiseRuns)
            noise = static_cast<double>(noiseSteps_ == 2
                                            ? fastNoiseDecimator_.read()
                                            : noiseDecimator_.read());
        const double tones = static_cast<double>(toneDecimator_.read());
        // The noise mixer inverts, and C78 with R294 takes the DC of the
        // snappy VCAs away. The output op-amp inverts the sum.
        const double mixed =
            mixHighpass_.highpass(-kSnappyGain * snappy_ * noise,
                                  mixHighpassK_);
        if (std::abs(mixHighpass_.state) < 1e-30)
            mixHighpass_.state = 0.0;
        const float out = static_cast<float>(-kOutputGain * (tones + mixed));
        if (!std::isfinite(out)) {
            reset();
            return 0.0f;
        }
        if (!quiet) {
            quietSamples_ = 0;
        } else if (++quietSamples_ > drumcircuit::kTailSamples) {
            firstCapacitor_ = 0.0;
            firstNode_ = 0.0;
            secondCapacitor_ = 0.0;
            secondNode_ = 0.0;
            snappyCapacitor_ = std::min(snappyCapacitor_, 0.0);
            snapCapacitor_ = 0.0;
            firstBase_ = 0.0;
            secondBase_ = 0.0;
            snappyBase_ = 0.0;
            snapBase_ = 0.0;
            toneDecimator_.reset();
            noiseDecimator_.reset();
            fastNoiseDecimator_.reset();
            mixHighpass_.state = 0.0;
            noiseQuietSamples_ = drumcircuit::kTailSamples + 1;
            active_ = false;
        }
        return std::clamp(out, -kOutputLimit, kOutputLimit);
    }

private:
    static constexpr int kOversampling = 2;
    static constexpr std::uint32_t kTimeEnd = 0x7fffffffu;
    // The host rate below which the noise path runs at four times that
    // rate.
    static constexpr double kFastNoiseBelow = 70000.0;

    // The trigger is one scan of the firmware: 1.92 or 2.11 ms. Q40 makes
    // the PULSE line of it, at 14.86 V.
    static constexpr double kTriggerTime = 2.0e-3;
    static constexpr double kPulseVoltage = 14.86;

    // The pitch voltage. TUNE, between R287 and R284, gives 1.25 to
    // 2.5 V. The PULSE line charges C66 through D56 and R247; C66 relaxes
    // to the wiper through R248 + R249. The oscillators see the wiper plus
    // R249 / (R248 + R249) of the difference.
    static constexpr double kWiperLow = 1.25;
    static constexpr double kWiperSpan = 1.25;
    static constexpr double kC66 = 0.01e-6;
    static constexpr double kR247 = 47e3;
    static constexpr double kR248 = 470e3;
    static constexpr double kR249 = 100e3;
    static constexpr double kBendShare = kR249 / (kR248 + kR249);

    // The oscillators: R261 and R264 into the integrators, C69 and C71.
    static constexpr double kIntegratorResistance = 47e3;
    // The printed value is 10 nF. 10.35 nF is the value of the lemus
    // project for a unit whose oscillators lock at 3:2, which two of the
    // three measured units do.
    static constexpr double kC69 = 0.01035e-6;
    static constexpr double kC71 = 0.0068e-6;
    // The comparator thresholds. The upper one is half the op-amp swing.
    // The lower one is -7 V by the parts alone; the diodes to the PULSE
    // line lift it to -3.80 V while only this comparator is low and to
    // -4.72 V while both are.
    static constexpr double kHighThreshold = 7.03;
    static constexpr double kLowThresholdAlone = -3.80;
    static constexpr double kLowThresholdBoth = -4.72;
    // A common factor on both frequencies, fitted so that the first
    // oscillator rests at the frequencies measured on a real unit: 116.3,
    // 173.4 and 230.7 Hz at TUNE 0, 50 and 100 %.
    static constexpr double kFrequencyTrim = 1.016;
    // The trigger empties the integrators through R263 and R268 to about
    // 0.8 V and forces both comparators high.
    static constexpr double kResetResistance = 10e3;
    static constexpr double kResetVoltage = 0.8;

    // The shapers: R283 and R305 into the diodes, R288 and R304 to the
    // 47 ohm resistors at the collectors of the tone VCAs.
    static constexpr double kShaperInput = 10e3;
    static constexpr double kFirstLoad = 1.5e3;
    static constexpr double kSecondLoad = 2.2e3;
    static constexpr double kNodeShunt = 47.0;

    // The tone envelopes. The gated accent charges C83 and C82 through a
    // diode during the trigger. Each discharges through a resistor into a
    // small capacitor (the onset) and on through a second resistor into
    // the base. During the trigger Q46 and Q49 hold the small capacitors
    // at ground.
    static constexpr double kC83 = 0.1e-6;
    static constexpr double kR291 = 220e3;
    static constexpr double kC70 = 0.0047e-6;
    static constexpr double kR290 = 22e3;
    static constexpr double kC82 = 0.047e-6;
    static constexpr double kR295 = 220e3;
    static constexpr double kC79 = 0.01e-6;
    static constexpr double kR293 = 220e3;
    // The resistance of the path that charges an envelope capacitor from
    // the accent: a saturated transistor and a diode. The service notes
    // give no value; this is a guess that only shapes the first 0.1 ms.
    static constexpr double kGateResistance = 1e3;
    // A factor on C83 and C82, fitted to the time in which the drum part
    // of a real unit falls by 20 dB: 84 to 88 ms. With the printed values
    // the model needs 65 ms.
    static constexpr double kToneCapacitorTrim = 1.25;

    // The snappy noise: the 15 V bit stream through R286 / R285, C85 (a
    // high-pass) and the Sallen-Key low-pass IC40a.
    static constexpr double kNoiseVolts = 7.5 * 3.3 / 13.3;
    static constexpr double kNoiseInputHighpass = 47.7;
    static constexpr double kNoiseLowpass = 8490.0;
    static constexpr double kNoiseLowpassQ = 1.94;
    // Branch A: C80 and R299 into R298, the collector of Q48.
    static constexpr double kSnappyHighpass = 1524.0;
    static constexpr double kSnappySeries = 4.7e3;
    // Branch B: the Sallen-Key high-pass IC39a, then R278 into R279, the
    // collector of Q47.
    static constexpr double kSnapHighpass = 4047.0;
    static constexpr double kSnapHighpassQ = 1.31;
    static constexpr double kSnapSeries = 2.2e3;
    // The gains of the 2SD1469 of the two snappy VCAs, from the device
    // model of the lemus project.
    static constexpr double kSnappyForwardGain = 260.0;
    static constexpr double kSnappyReverseGain = 50.0;

    // The envelope of branch A: Q42 holds C67 at the accent level until
    // about 24 ms after the start of the trigger. Then C67 discharges
    // through TONE + R254 toward -0.1 times the accent voltage, and
    // through R297 into the base. D59 clamps it below ground.
    // The printed value is 0.47 uF. The factor 1.12, inside the tolerance
    // of the electrolytic part, fits the snappy decay of a real unit at
    // every TONE setting; the mw909 project uses the same factor.
    static constexpr double kC67 = 0.47e-6 * 1.12;
    static constexpr double kR254 = 100e3;
    static constexpr double kR297 = 220e3;
    // The printed value is 500k. With 600k the snappy decay at TONE 25 %
    // and above matches a real unit; the fit is from the lemus project.
    static constexpr double kTonePot = 600e3;
    static constexpr double kSnappyHoldTime = 22e-3;
    static constexpr double kSnappyChargeTime = 0.2e-3;
    static constexpr double kSnappyClamp = -0.45;
    static constexpr double kSnappyTargetShare = -0.1;

    // The envelope of branch B: C73, charged during the trigger, with R280
    // into the base. Q43 holds the base at ground during the trigger.
    static constexpr double kC73 = 470e-12;
    static constexpr double kR280 = 220e3;

    // The noise mixer IC39b has SNAPPY, 10k, as its feedback and feeds the
    // output op-amp through C78 and R294, 47k.
    static constexpr double kSnappyGain = 10e3 / 47e3;
    static constexpr double kMixHighpass = 7.2;

    // The amperes of emitter current that give an output of 1. It puts the
    // peak of an accented hit, with the knobs at their centre, at 0.5.
    static constexpr double kOutputGain = 1.0 / 197.0e-6;
    static constexpr float kOutputLimit = 2.0f;

    void resetNoiseFilters() noexcept {
        noiseLowpass_.reset();
        snapHighpass_.reset();
        noiseInput_.state = 0.0;
        snappyHighpass_.state = 0.0;
    }

    // Turns the knob positions into the values that the steps use.
    void update() noexcept {
        wiperTarget_ =
            kWiperLow + kWiperSpan * static_cast<double>(params_.tune);
        // No bend to twice the stock bend.
        bendTarget_ = 2.0 * static_cast<double>(params_.depth);
        snappyTarget_ = static_cast<double>(params_.snappy);

        // A quarter to four times the stock decay.
        const double toneScale =
            kToneCapacitorTrim *
            std::pow(4.0, 2.0 * static_cast<double>(params_.decay) - 1.0);
        firstStep_ = hostDt_ / (kC83 * toneScale);
        secondStep_ = hostDt_ / (kC82 * toneScale);
        firstChargeK_ =
            onePoleCoefficient(kGateResistance * kC83 * toneScale,
                               1.0 / hostDt_);
        secondChargeK_ =
            onePoleCoefficient(kGateResistance * kC82 * toneScale,
                               1.0 / hostDt_);

        const double snappyCapacitor =
            kC67 *
            std::pow(4.0, 2.0 * static_cast<double>(params_.snapDecay) - 1.0);
        const double toneResistance =
            kR254 + kTonePot * static_cast<double>(params_.tone);
        snappyStep_ = hostDt_ / snappyCapacitor;
        snappyDecay_ =
            std::exp(-hostDt_ / (snappyCapacitor * toneResistance));
    }

    // One step of the amplitude envelopes at the host rate. The envelopes
    // are slow, and the images of their steps lie where the decimators
    // remove them. Returns whether all four VCAs are shut.
    bool stepEnvelopes() noexcept {
        using namespace drumcircuit;
        const bool trigger = time_ < triggerSamples_;
        const bool hold = time_ < holdSamples_;
        const double gated = accent_ - kDiodeDrop;

        snappy_ += smoothingK_ * (snappyTarget_ - snappy_);

        // The tone envelopes.
        if (trigger) {
            if (gated > firstCapacitor_)
                firstCapacitor_ += firstChargeK_ * (gated - firstCapacitor_);
            if (gated > secondCapacitor_)
                secondCapacitor_ +=
                    secondChargeK_ * (gated - secondCapacitor_);
            firstNode_ = 0.0;
            secondNode_ = 0.0;
            firstBase_ = 0.0;
            secondBase_ = 0.0;
            firstJunction_.reset();
            secondJunction_.reset();
        } else {
            firstBase_ = stepToneEnvelope(firstCapacitor_, firstNode_,
                                          firstJunction_, firstStep_,
                                          firstNodeStep_, kR291, kR290);
            secondBase_ = stepToneEnvelope(secondCapacitor_, secondNode_,
                                           secondJunction_, secondStep_,
                                           secondNodeStep_, kR295, kR293);
        }

        // The envelope of branch A.
        if (hold) {
            if (gated > snappyCapacitor_)
                snappyCapacitor_ +=
                    snappyChargeK_ * (gated - snappyCapacitor_);
        } else {
            const double target = kSnappyTargetShare * accent_;
            snappyCapacitor_ = std::max(
                target + (snappyCapacitor_ - target) * snappyDecay_,
                kSnappyClamp);
        }
        snappyBase_ =
            snappyJunction_.current(snappyCapacitor_, kR297 + snappyStep_);
        snappyCapacitor_ -= snappyBase_ * snappyStep_;

        // The envelope of branch B.
        const double snapStep = hostDt_ / kC73;
        if (trigger) {
            snapCapacitor_ = std::max(snapCapacitor_, gated);
            snapBase_ = 0.0;
            snapJunction_.reset();
        } else {
            snapBase_ =
                snapJunction_.current(snapCapacitor_, kR280 + snapStep);
            snapCapacitor_ -= snapBase_ * snapStep;
            // The burst is over within a millisecond. What is left of it
            // is far below the noise of branch A.
            if (snapBase_ < kSilentCurrent) {
                snapCapacitor_ = 0.0;
                snapBase_ = 0.0;
            }
        }

        return !hold && firstBase_ < kSilentCurrent &&
               secondBase_ < kSilentCurrent &&
               snappyBase_ < kSilentCurrent && snapBase_ < kSilentCurrent;
    }

    // One implicit step of a tone envelope. The large capacitor,
    // `capacitor`, feeds the small one at `node` through `feed`, and the
    // node feeds the base through `baseResistance`. The steps are dt / C
    // of the two capacitors. Returns the base current.
    double stepToneEnvelope(double& capacitor, double& node,
                            drumcircuit::Junction& junction,
                            const double capacitorStep,
                            const double nodeStep, const double feed,
                            const double baseResistance) const noexcept {
        const double share = 1.0 / (1.0 + nodeStep / feed);
        const double source =
            (node + (nodeStep / feed) * capacitor) * share;
        const double step = nodeStep * share;
        const double base = junction.current(source, baseResistance + step);
        node = source - base * step;
        capacitor -= (capacitor - node) / feed * capacitorStep;
        return base;
    }

    // Moves both triangles through one sample and turns them at their
    // thresholds in the order in which they get there. The travels are in
    // volts per sample.
    void advanceOscillators(const std::array<double, 2>& travel) noexcept {
        double remaining = 1.0;
        for (int event = 0; event < 8; ++event) {
            std::array<double, 2> time{};
            for (std::size_t i = 0; i < 2; ++i) {
                const double low =
                    high_[1 - i] ? kLowThresholdAlone : kLowThresholdBoth;
                const double room = high_[i] ? kHighThreshold - triangle_[i]
                                             : triangle_[i] - low;
                // A triangle that is past a threshold that just moved
                // turns at once.
                time[i] = room > 0.0 ? room / travel[i] : 0.0;
            }
            const double first = std::min(time[0], time[1]);
            const double span = std::min(first, remaining);
            for (std::size_t i = 0; i < 2; ++i)
                triangle_[i] += (high_[i] ? span : -span) * travel[i];
            if (first >= remaining)
                return;
            remaining -= first;
            const std::size_t turning = time[0] <= time[1] ? 0 : 1;
            high_[turning] = !high_[turning];
        }
    }

    // One sample of the two oscillators and their VCAs at the oversampled
    // rate: the sum of the two emitter currents.
    double stepTones() noexcept {
        using namespace drumcircuit;
        const bool trigger = time_ < triggerSamples_;
        if (time_ < kTimeEnd)
            ++time_;

        wiper_ += oscillatorSmoothingK_ * (wiperTarget_ - wiper_);
        bend_ += oscillatorSmoothingK_ * (bendTarget_ - bend_);

        // The pitch voltage. It does not depend on the accent.
        if (trigger) {
            const double top = kPulseVoltage - kDiodeDrop;
            bendCapacitor_ = top + (bendCapacitor_ - top) * bendChargeDecay_;
        } else {
            bendCapacitor_ =
                wiper_ + (bendCapacitor_ - wiper_) * bendDecay_;
        }
        const double pitch = std::max(
            wiper_ + kBendShare * bend_ * (bendCapacitor_ - wiper_), 0.1);

        if (trigger) {
            triangle_[0] = kResetVoltage +
                           (triangle_[0] - kResetVoltage) * firstResetDecay_;
            triangle_[1] = kResetVoltage +
                           (triangle_[1] - kResetVoltage) * secondResetDecay_;
            high_ = {true, true};
            return 0.0;
        }
        advanceOscillators({pitch * firstTravel_, pitch * secondTravel_});

        const double first = saturatedVca(
            firstShaper_.process(triangle_[0]) * kFirstDivider, kFirstNode,
            firstBase_, kForwardGain, kReverseGain);
        const double second = saturatedVca(
            secondShaper_.process(triangle_[1]) * kSecondDivider, kSecondNode,
            secondBase_, kForwardGain, kReverseGain);
        return first + second;
    }

    // One sample of the snappy noise at its own rate: the sum of the
    // emitter currents of the two snappy VCAs.
    double stepNoise() noexcept {
        using namespace drumcircuit;
        const double bits = kNoiseVolts * static_cast<double>(noise_.next());
        const double low = noiseLowpass_.lowpass(
            noiseInput_.highpass(bits, noiseInputK_));
        const double snappy = snappyHighpass_.highpass(low, snappyHighpassK_);
        const double snap = snapHighpass_.highpass(low);
        return saturatedVca(snappy * kSnappyDivider, kSnappyNode, snappyBase_,
                            kSnappyForwardGain, kSnappyReverseGain) +
               saturatedVca(snap * kSnapDivider, kSnapNode, snapBase_,
                            kSnappyForwardGain, kSnappyReverseGain);
    }

    // The dividers from each source to its 47 ohm node, and the
    // resistance of each node.
    static constexpr double kFirstDivider =
        kNodeShunt / (kFirstLoad + kNodeShunt);
    static constexpr double kFirstNode =
        kNodeShunt * kFirstLoad / (kFirstLoad + kNodeShunt);
    static constexpr double kSecondDivider =
        kNodeShunt / (kSecondLoad + kNodeShunt);
    static constexpr double kSecondNode =
        kNodeShunt * kSecondLoad / (kSecondLoad + kNodeShunt);
    static constexpr double kSnappyDivider =
        kNodeShunt / (kSnappySeries + kNodeShunt);
    static constexpr double kSnappyNode =
        kNodeShunt * kSnappySeries / (kSnappySeries + kNodeShunt);
    static constexpr double kSnapDivider =
        kNodeShunt / (kSnapSeries + kNodeShunt);
    static constexpr double kSnapNode =
        kNodeShunt * kSnapSeries / (kSnapSeries + kNodeShunt);

    Params params_{};
    double rate_ = 2.0 * 44100.0;
    double dt_ = 1.0 / (2.0 * 44100.0);
    double hostDt_ = 1.0 / 44100.0;
    int noiseSteps_ = 2;
    std::uint32_t triggerSamples_ = 0;
    std::uint32_t holdSamples_ = 0;

    // Values that prepare() sets.
    double bendChargeDecay_ = 0.0;
    double bendDecay_ = 0.0;
    double firstResetDecay_ = 0.0;
    double secondResetDecay_ = 0.0;
    double firstTravel_ = 0.0;
    double secondTravel_ = 0.0;
    double firstNodeStep_ = 0.0;
    double secondNodeStep_ = 0.0;
    double snappyChargeK_ = 1.0;
    double noiseInputK_ = 1.0;
    double snappyHighpassK_ = 1.0;
    double mixHighpassK_ = 1.0;
    double smoothingK_ = 1.0;
    double oscillatorSmoothingK_ = 1.0;

    // Values that update() sets from the knobs.
    double wiperTarget_ = kWiperLow + 0.5 * kWiperSpan;
    double bendTarget_ = 1.0;
    double snappyTarget_ = 0.5;
    double firstStep_ = 0.0;
    double secondStep_ = 0.0;
    double firstChargeK_ = 1.0;
    double secondChargeK_ = 1.0;
    double snappyStep_ = 0.0;
    double snappyDecay_ = 0.0;

    // The smoothed knobs.
    double wiper_ = kWiperLow + 0.5 * kWiperSpan;
    double bend_ = 1.0;
    double snappy_ = 0.5;

    // The state of the circuit.
    double accent_ = 0.0;
    std::uint32_t time_ = kTimeEnd;
    std::array<double, 2> triangle_{};
    std::array<bool, 2> high_{true, true};
    double bendCapacitor_ = kWiperLow + 0.5 * kWiperSpan;
    double firstCapacitor_ = 0.0;
    double firstNode_ = 0.0;
    double secondCapacitor_ = 0.0;
    double secondNode_ = 0.0;
    double snappyCapacitor_ = 0.0;
    double snapCapacitor_ = 0.0;
    double firstBase_ = 0.0;
    double secondBase_ = 0.0;
    double snappyBase_ = 0.0;
    double snapBase_ = 0.0;
    drumcircuit::Junction firstJunction_;
    drumcircuit::Junction secondJunction_;
    drumcircuit::Junction snappyJunction_;
    drumcircuit::Junction snapJunction_;
    drumcircuit::OnePole noiseInput_;
    drumcircuit::OnePole snappyHighpass_;
    drumcircuit::OnePole mixHighpass_;
    drumcircuit::StateVariable noiseLowpass_;
    drumcircuit::StateVariable snapHighpass_;
    drumcircuit::DiodeShaper firstShaper_;
    drumcircuit::DiodeShaper secondShaper_;
    Noise noise_;
    Decimator<kOversampling> toneDecimator_;
    Decimator<kOversampling> noiseDecimator_;
    Decimator<2 * kOversampling> fastNoiseDecimator_;

    bool active_ = false;
    int quietSamples_ = 0;
    int noiseQuietSamples_ = drumcircuit::kTailSamples + 1;
};

} // namespace nineohnine::dsp
