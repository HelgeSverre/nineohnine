#pragma once

// The sound of the plugin: the eleven voices and the mixer.
//
// Each voice gets its knob positions from the parameters. In the Authentic
// mode the extended controls are replaced by their stock positions, so each
// voice is the hardware circuit.
//
// The mixer is the mixer of the hardware. Each voice has a level pot. The
// master output takes each voice through two resistors, one to the left and
// one to the right channel. Their ratio sets the position of the voice:
// bass drum, snare drum, mid tom, rim shot and hand clap in the centre, low
// tom and ride to the left, hi tom and hi-hat to the right, crash a little
// to the right. Both channels always carry the voice.
//
// Closed and open hi-hat are one voice with one level pot. A closed hi-hat
// cuts an open hi-hat that still sounds.
//
// Each voice also has its own output, as on the hardware. With the Outputs
// parameter at Separate the voices go to those outputs and leave the mix.
//
// The Extended mode adds effects (dsp/effects.h). The bass drum ducks the
// hi-hat, the cymbals and the delay. The hi-hat, the hand clap and the ride
// have a send to the delay, which returns to the mix. The compressor and
// the drive work on the mix. The order is: voices, levels, ducking, delay,
// output capacitors, compressor, drive, volume.
//
// setSampleRate() allocates. The other functions do not allocate, lock, or
// call the system.

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "bass_drum.h"
#include "common.h"
#include "cymbal.h"
#include "effects.h"
#include "hand_clap.h"
#include "hi_hat.h"
#include "rim_shot.h"
#include "snare_drum.h"
#include "tom.h"

#include "Parameters.hpp"
#include "Pattern.hpp"

namespace nineohnine::plugin {

struct StereoSample {
    double left;
    double right;
};

// The sample that the plugin sends to the host: finite, and inside a range
// that no host treats as an error.
inline float safeOutputSample(const double sample) noexcept {
    if (!std::isfinite(sample))
        return 0.0f;
    return static_cast<float>(std::clamp(sample, -8.0, 8.0));
}

// The sound sources of the mixer. The two hi-hats are one source.
enum Source : int {
    kSourceBassDrum = 0,
    kSourceSnareDrum,
    kSourceLowTom,
    kSourceMidTom,
    kSourceHiTom,
    kSourceRimShot,
    kSourceHandClap,
    kSourceHiHat,
    kSourceCrash,
    kSourceRide,
    kSourceCount
};

// The gain of each source to the left and to the right channel: 12 kOhm
// divided by the value of its mix resistor.
inline constexpr std::array<std::array<double, 2>, kSourceCount> kMixGains{{
    {{1.0, 1.0}},                 // bass drum: 12k, 12k
    {{1.0, 1.0}},                 // snare drum: 12k, 12k
    {{12.0 / 8.2, 12.0 / 15.0}},  // low tom: 8.2k, 15k
    {{1.0, 1.0}},                 // mid tom: 12k, 12k
    {{12.0 / 15.0, 12.0 / 8.2}},  // hi tom: 15k, 8.2k
    {{1.0, 1.0}},                 // rim shot: 12k, 12k
    {{1.0, 1.0}},                 // hand clap: 12k, 12k
    {{12.0 / 15.0, 12.0 / 8.2}},  // hi-hat: 15k, 8.2k
    {{1.0, 12.0 / 10.0}},         // crash: 12k, 10k
    {{12.0 / 8.2, 12.0 / 15.0}},  // ride: 8.2k, 15k
}};

// One output sample: the mix, and each source for its own output.
struct Frame : StereoSample {
    std::array<double, kSourceCount> voices;
};

// The sources that the bass drum ducks.
inline constexpr std::array<bool, kSourceCount> kDucked{{
    false, false, false, false, false, false, false, true, true, true,
}};

// The name of each voice output.
inline constexpr std::array<const char*, kSourceCount> kSourceNames{{
    "Bass Drum", "Snare Drum", "Low Tom", "Mid Tom", "Hi Tom",
    "Rim Shot",  "Hand Clap",  "Hi-Hat",  "Crash",   "Ride",
}};

inline constexpr std::array<const char*, kSourceCount> kSourceSymbols{{
    "bd", "sd", "lt", "mt", "ht", "rs", "cp", "hh", "cr", "rd",
}};

// The source that plays the voice `voice` (the lane minus 1).
constexpr int sourceForVoice(const int voice) noexcept {
    if (voice < 0 || voice >= kVoiceCount)
        return -1;
    if (voice <= 6)
        return voice;
    if (voice <= 8)
        return kSourceHiHat;
    return voice - 1;
}

// The level parameter of each source.
inline constexpr std::array<ParameterId, kSourceCount> kLevelParameters{{
    kParameterBdLevel, kParameterSdLevel, kParameterLtLevel,
    kParameterMtLevel, kParameterHtLevel, kParameterRsLevel,
    kParameterCpLevel, kParameterHhLevel, kParameterCrLevel,
    kParameterRdLevel,
}};

// The latency of each source, in samples: 8 for a voice that runs at a
// multiple of the sample rate, 16 for the sample players. The mixer delays
// each source so that all of them are 16 samples late.
inline constexpr int kLatencySamples = 16;
inline constexpr std::array<int, kSourceCount> kSourceLatency{{
    8, 8, 8, 8, 8, 8, 0, 16, 16, 16,
}};

// The gain of a level pot. The default position, 0.75, is unity.
inline double levelGain(const float position) noexcept {
    const double p =
        std::isfinite(position) ? std::clamp<double>(position, 0.0, 1.0) : 0.0;
    return p / 0.75;
}

// The gain of the volume pot.
inline double volumeGain(const float position) noexcept {
    const double p =
        std::isfinite(position) ? std::clamp<double>(position, 0.0, 1.0) : 0.0;
    return p * p;
}

class NineOhNineDSP {
public:
    using Parameters = std::array<float, kParameterCount>;

    // May allocate. Not for the audio thread.
    void setSampleRate(const double sampleRate) {
        sampleRate_ =
            std::isfinite(sampleRate) && sampleRate >= 1000.0 ? sampleRate
                                                              : 48000.0;
        bassDrum_.prepare(sampleRate_);
        snareDrum_.prepare(sampleRate_);
        lowTom_.prepare(sampleRate_);
        midTom_.prepare(sampleRate_);
        hiTom_.prepare(sampleRate_);
        rimShot_.prepare(sampleRate_);
        handClap_.prepare(sampleRate_);
        hiHat_.prepare(sampleRate_);
        crash_.prepare(sampleRate_);
        ride_.prepare(sampleRate_);
        // The output capacitors of the hardware: a high-pass at 5 Hz. It
        // removes the slow offset that the sample players make.
        blocker_ = dsp::onePoleCoefficient(1.0 / (2.0 * 3.141592653589793 * 5.0),
                                           sampleRate_);
        // The gains reach a new position in about 5 ms.
        smoothing_ = dsp::onePoleCoefficient(0.005, sampleRate_);
        ducker_.prepare(sampleRate_);
        delay_.prepare(sampleRate_);
        compressor_.prepare(sampleRate_);
        setTempo(tempo_);
    }

    // Without voice outputs (a format with one stereo output) the Outputs
    // parameter has no effect.
    void setVoiceOutputsAvailable(const bool available) noexcept {
        voiceOutputs_ = available;
    }

    // The tempo sets the time of the delay. Call before setParameters().
    void setTempo(const double bpm) noexcept {
        tempo_ = std::isfinite(bpm) && bpm >= 20.0 ? std::min(bpm, 400.0)
                                                   : 120.0;
    }

    double sampleRate() const noexcept { return sampleRate_; }

    // Silence. The gains jump to the positions in `parameters`.
    void reset(const Parameters& parameters) noexcept {
        // The voices get the positions before their reset, because a
        // reset takes the positions without a glide.
        setParameters(parameters);
        bassDrum_.reset();
        snareDrum_.reset();
        lowTom_.reset();
        midTom_.reset();
        hiTom_.reset();
        rimShot_.reset();
        handClap_.reset();
        hiHat_.reset();
        crash_.reset();
        ride_.reset();
        for (auto& line : delays_)
            line.fill(0.0);
        delayPosition_ = 0;
        blockerState_ = {0.0, 0.0};
        voiceBlockers_.fill(0.0);
        setParameters(parameters);
        gains_ = gainTargets_;
        volume_ = volumeTarget_;
        effects_ = effectTargets_;
        ducker_.reset();
        delay_.reset();
        compressor_.reset();
        driveLeft_.reset();
        driveRight_.reset();
    }

    // Call once for each block, before process().
    void setParameters(const Parameters& parameters) noexcept {
        const bool extended = parameters[kParameterMode] >= 0.5f;
        // The position of an extended control: its stock position in the
        // Authentic mode.
        const auto ext = [&](const ParameterId id) noexcept {
            return extended ? parameters[id] : kParameterSpecs[id].defaultValue;
        };
        const auto amount = [&](const ParameterId id) noexcept {
            return static_cast<double>(dsp::clamp01(ext(id)));
        };

        effectTargets_.duck = amount(kParameterDuckAmount);
        effectTargets_.sends = {amount(kParameterDelayHh),
                                amount(kParameterDelayCp),
                                amount(kParameterDelayRd)};
        effectTargets_.compressor = amount(kParameterCompAmount);
        effectTargets_.drive = amount(kParameterDrive);
        ducker_.setRelease(ext(kParameterDuckRelease));
        const int time = std::clamp(
            static_cast<int>(ext(kParameterDelayTime) + 0.5f), 0,
            static_cast<int>(kDelayTimeQuarters.size()) - 1);
        delay_.setTime(60.0 / tempo_ *
                       kDelayTimeQuarters[static_cast<std::size_t>(time)]);
        delay_.setFeedback(ext(kParameterDelayFeedback));
        delay_.setTone(ext(kParameterDelayTone));
        separate_ = voiceOutputs_ && parameters[kParameterOutputs] >= 0.5f;

        dsp::BassDrum::Params bd;
        bd.tune = parameters[kParameterBdTune];
        bd.attack = parameters[kParameterBdAttack];
        bd.decay = parameters[kParameterBdDecay];
        bd.pitch = ext(kParameterBdPitch);
        bd.depth = ext(kParameterBdDepth);
        bd.drive = ext(kParameterBdDrive);
        bassDrum_.setParams(bd);

        dsp::SnareDrum::Params sd;
        sd.tune = parameters[kParameterSdTune];
        sd.tone = parameters[kParameterSdTone];
        sd.snappy = parameters[kParameterSdSnappy];
        sd.decay = ext(kParameterSdDecay);
        sd.depth = ext(kParameterSdDepth);
        sd.snapDecay = ext(kParameterSdSnapDecay);
        snareDrum_.setParams(sd);

        const auto tom = [&](dsp::Tom& voice, const ParameterId tune,
                             const ParameterId decay, const ParameterId depth,
                             const ParameterId bend,
                             const ParameterId tone) noexcept {
            dsp::Tom::Params p;
            p.tune = parameters[tune];
            p.decay = parameters[decay];
            p.depth = ext(depth);
            p.bend = ext(bend);
            p.tone = ext(tone);
            voice.setParams(p);
        };
        tom(lowTom_, kParameterLtTune, kParameterLtDecay, kParameterLtDepth,
            kParameterLtBend, kParameterLtTone);
        tom(midTom_, kParameterMtTune, kParameterMtDecay, kParameterMtDepth,
            kParameterMtBend, kParameterMtTone);
        tom(hiTom_, kParameterHtTune, kParameterHtDecay, kParameterHtDepth,
            kParameterHtBend, kParameterHtTone);

        dsp::RimShot::Params rs;
        rs.tune = ext(kParameterRsTune);
        rs.decay = ext(kParameterRsDecay);
        rimShot_.setParams(rs);

        dsp::HandClap::Params cp;
        cp.tune = ext(kParameterCpTune);
        cp.tail = ext(kParameterCpTail);
        handClap_.setParams(cp);

        dsp::HiHat::Params hh;
        hh.closedDecay = parameters[kParameterChDecay];
        hh.openDecay = parameters[kParameterOhDecay];
        hh.tune = ext(kParameterHhTune);
        hh.tone = ext(kParameterHhTone);
        hiHat_.setParams(hh);

        dsp::Cymbal::Params cr;
        cr.tune = parameters[kParameterCrTune];
        cr.decay = ext(kParameterCrDecay);
        crash_.setParams(cr);

        dsp::Cymbal::Params rd;
        rd.tune = parameters[kParameterRdTune];
        rd.decay = ext(kParameterRdDecay);
        ride_.setParams(rd);

        for (int source = 0; source < kSourceCount; ++source)
            gainTargets_[static_cast<std::size_t>(source)] = levelGain(
                parameters[kLevelParameters[static_cast<std::size_t>(source)]]);
        volumeTarget_ = volumeGain(parameters[kParameterVolume]);
    }

    // Starts the voice `voice` (the lane minus 1) at `level`, a fraction of
    // the accent DAC range.
    void trigger(const int voice, const float level) noexcept {
        const float l = dsp::clamp01(level);
        switch (voice) {
        case 0:
            bassDrum_.trigger(l);
            ducker_.trigger();
            break;
        case 1:
            snareDrum_.trigger(l);
            break;
        case 2:
            lowTom_.trigger(l);
            break;
        case 3:
            midTom_.trigger(l);
            break;
        case 4:
            hiTom_.trigger(l);
            break;
        case 5:
            rimShot_.trigger(l);
            break;
        case 6:
            handClap_.trigger(l);
            break;
        case 7:
            hiHat_.trigger(l, false);
            break;
        case 8:
            hiHat_.trigger(l, true);
            break;
        case 9:
            crash_.trigger(l);
            break;
        case 10:
            ride_.trigger(l);
            break;
        default:
            break;
        }
    }

    Frame process() noexcept {
        const std::array<double, kSourceCount> sources{{
            bassDrum_.process(), snareDrum_.process(), lowTom_.process(),
            midTom_.process(),   hiTom_.process(),     rimShot_.process(),
            handClap_.process(), hiHat_.process(),     crash_.process(),
            ride_.process(),
        }};
        volume_ += smoothing_ * (volumeTarget_ - volume_);
        effects_.duck += smoothing_ * (effectTargets_.duck - effects_.duck);
        effects_.compressor +=
            smoothing_ * (effectTargets_.compressor - effects_.compressor);
        effects_.drive += smoothing_ * (effectTargets_.drive - effects_.drive);
        for (std::size_t send = 0; send < effects_.sends.size(); ++send)
            effects_.sends[send] += smoothing_ * (effectTargets_.sends[send] -
                                                  effects_.sends[send]);
        // An amount that has reached 0 is exactly 0, so that the effect is
        // exactly off.
        const auto settled = [](const double value,
                                const double target) noexcept {
            return target == 0.0 && value < 1.0e-6 ? 0.0 : value;
        };
        const double duck =
            1.0 - settled(effects_.duck, effectTargets_.duck) *
                      ducker_.process();

        Frame frame{};
        double left = 0.0;
        double right = 0.0;
        double sent = 0.0;
        for (std::size_t source = 0; source < kSourceCount; ++source) {
            gains_[source] +=
                smoothing_ * (gainTargets_[source] - gains_[source]);
            // The delay line holds kLatencySamples samples. A source reads
            // the sample that is as old as its own latency is short.
            auto& line = delays_[source];
            line[delayPosition_] =
                std::isfinite(sources[source]) ? sources[source] : 0.0;
            const std::size_t delay = static_cast<std::size_t>(
                kLatencySamples - kSourceLatency[source]);
            double sample =
                line[(delayPosition_ + kDelayLength - delay) % kDelayLength] *
                gains_[source];
            if (kDucked[source])
                sample *= duck;
            if (source == kSourceHandClap)
                sent += sample * effects_.sends[1];
            else if (source == kSourceHiHat)
                sent += sample * effects_.sends[0];
            else if (source == kSourceRide)
                sent += sample * effects_.sends[2];
            if (separate_) {
                // The output capacitor of the voice output.
                voiceBlockers_[source] +=
                    blocker_ * (sample - voiceBlockers_[source]);
                frame.voices[source] =
                    (sample - voiceBlockers_[source]) * volume_;
            } else {
                left += sample * kMixGains[source][0];
                right += sample * kMixGains[source][1];
            }
        }
        delayPosition_ = (delayPosition_ + 1) % kDelayLength;

        const std::array<double, 2> repeats = delay_.process(sent);
        left += repeats[0] * duck;
        right += repeats[1] * duck;

        blockerState_[0] += blocker_ * (left - blockerState_[0]);
        blockerState_[1] += blocker_ * (right - blockerState_[1]);
        left -= blockerState_[0];
        right -= blockerState_[1];

        const double gain = compressor_.process(
            left, right,
            settled(effects_.compressor, effectTargets_.compressor));
        const double drive = settled(effects_.drive, effectTargets_.drive);
        frame.left = driveLeft_.process(left * gain, drive) * volume_;
        frame.right = driveRight_.process(right * gain, drive) * volume_;
        return frame;
    }

private:
    double sampleRate_ = 48000.0;
    double smoothing_ = 1.0;
    std::array<double, kSourceCount> gains_{};
    std::array<double, kSourceCount> gainTargets_{};
    double volume_ = 0.0;
    double volumeTarget_ = 0.0;
    static constexpr std::size_t kDelayLength = 32;
    std::array<std::array<double, kDelayLength>, kSourceCount> delays_{};
    std::size_t delayPosition_ = 0;
    double blocker_ = 0.0;
    std::array<double, 2> blockerState_{};
    std::array<double, kSourceCount> voiceBlockers_{};

    // The amounts of the effects, 0 to 1. The sends are hi-hat, hand clap
    // and ride.
    struct Effects {
        double duck = 0.0;
        std::array<double, 3> sends{};
        double compressor = 0.0;
        double drive = 0.0;
    };
    Effects effects_;
    Effects effectTargets_;
    double tempo_ = 120.0;
    bool voiceOutputs_ = true;
    bool separate_ = false;
    dsp::Ducker ducker_;
    dsp::PingPongDelay delay_;
    dsp::Compressor compressor_;
    dsp::Drive driveLeft_;
    dsp::Drive driveRight_;

    dsp::BassDrum bassDrum_;
    dsp::SnareDrum snareDrum_;
    dsp::Tom lowTom_{dsp::Tom::Kind::Low};
    dsp::Tom midTom_{dsp::Tom::Kind::Mid};
    dsp::Tom hiTom_{dsp::Tom::Kind::High};
    dsp::RimShot rimShot_;
    dsp::HandClap handClap_;
    dsp::HiHat hiHat_;
    dsp::Cymbal crash_{dsp::Cymbal::Kind::Crash};
    dsp::Cymbal ride_{dsp::Cymbal::Kind::Ride};
};

} // namespace nineohnine::plugin
