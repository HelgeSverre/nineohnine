// The complete instrument: every voice sounds, stays finite and falls
// silent, the mixer pans as the resistors of the hardware say, the levels
// and the volume work, the Authentic mode ignores the extended controls and
// the effects, each voice has its own output, and the effects do their work
// inside the mixer.

#include "NineOhNineDSP.hpp"
#include "Parameters.hpp"
#include "Pattern.hpp"
#include "check.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <utility>
#include <vector>

using namespace nineohnine::plugin;

namespace {

constexpr double kSampleRate = 48000.0;

NineOhNineDSP::Parameters defaults() {
    NineOhNineDSP::Parameters parameters{};
    for (std::uint32_t i = 0; i < kParameterCount; ++i)
        parameters[i] = kParameterSpecs[i].defaultValue;
    return parameters;
}

struct Render {
    double peakLeft = 0.0;
    double peakRight = 0.0;
    double energyLeft = 0.0;
    double energyRight = 0.0;
    double tail = 0.0;
    bool finite = true;
    std::vector<double> left;
    std::vector<double> right;
    // The peak of each voice output.
    std::array<double, kSourceCount> voicePeaks{};
};

// The energy of `signal` from `from` to `to` seconds.
double energy(const std::vector<double>& signal, const double from,
              const double to) {
    double sum = 0.0;
    for (auto i = static_cast<std::size_t>(from * kSampleRate);
         i < static_cast<std::size_t>(to * kSampleRate) && i < signal.size();
         ++i)
        sum += signal[i] * signal[i];
    return sum;
}

// One hit of `voice` and `seconds` of sound.
Render render(NineOhNineDSP& mixer, const NineOhNineDSP::Parameters& parameters,
              const int voice, const float level, const double seconds) {
    mixer.reset(parameters);
    mixer.trigger(voice, level);
    Render result;
    const auto frames = static_cast<std::size_t>(seconds * kSampleRate);
    result.left.reserve(frames);
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const Frame sample = mixer.process();
        result.finite = result.finite && std::isfinite(sample.left) &&
                        std::isfinite(sample.right);
        for (std::size_t source = 0; source < kSourceCount; ++source) {
            result.finite =
                result.finite && std::isfinite(sample.voices[source]);
            result.voicePeaks[source] = std::max(
                result.voicePeaks[source], std::abs(sample.voices[source]));
        }
        result.right.push_back(sample.right);
        result.peakLeft = std::max(result.peakLeft, std::abs(sample.left));
        result.peakRight = std::max(result.peakRight, std::abs(sample.right));
        result.energyLeft += sample.left * sample.left;
        result.energyRight += sample.right * sample.right;
        if (frame + 480 >= frames)
            result.tail = std::max(
                result.tail, std::max(std::abs(sample.left),
                                      std::abs(sample.right)));
        result.left.push_back(sample.left);
    }
    return result;
}

} // namespace

int main() {
    const auto mixer = std::make_unique<NineOhNineDSP>();
    mixer->setSampleRate(kSampleRate);
    CHECK(mixer->sampleRate() == kSampleRate);
    const NineOhNineDSP::Parameters stock = defaults();

    // Silence without a hit.
    mixer->reset(stock);
    for (int frame = 0; frame < 4800; ++frame) {
        const StereoSample sample = mixer->process();
        CHECK(std::abs(sample.left) < 1.0e-4);
        CHECK(std::abs(sample.right) < 1.0e-4);
        if (std::abs(sample.left) >= 1.0e-4)
            break;
    }

    // Every voice: a sound, no overload at the highest level, and silence
    // at the end. The crash is the longest sound.
    for (int voice = 0; voice < kVoiceCount; ++voice) {
        const Render accent =
            render(*mixer, stock, voice, nineohnine::dsp::kLevelMaximum, 4.0);
        std::printf("%-12s peak L %.3f R %.3f tail %.5f\n",
                    kLaneNames[static_cast<std::size_t>(voice + 1)],
                    accent.peakLeft, accent.peakRight, accent.tail);
        CHECK(accent.finite);
        CHECK(accent.peakLeft > 0.02);
        CHECK(accent.peakRight > 0.02);
        CHECK(accent.peakLeft < 4.0);
        CHECK(accent.peakRight < 4.0);
        CHECK(accent.tail < 2.0e-3);

        // A normal hit is quieter than an accented one.
        const Render normal = render(*mixer, stock, voice, nineohnine::dsp::kLevelNormal, 1.0);
        const Render loud = render(*mixer, stock, voice, nineohnine::dsp::kLevelAccent, 1.0);
        CHECK(normal.finite && loud.finite);
        CHECK(normal.peakLeft > 0.002);
        CHECK(normal.energyLeft < loud.energyLeft);
    }

    // The pan: the ratio of the two channels is the ratio of the mix
    // resistors.
    for (int voice = 0; voice < kVoiceCount; ++voice) {
        const Render hit = render(*mixer, stock, voice, nineohnine::dsp::kLevelAccent, 0.5);
        const auto source = static_cast<std::size_t>(sourceForVoice(voice));
        const double expected = kMixGains[source][1] / kMixGains[source][0];
        CHECK_NEAR(std::sqrt(hit.energyRight / hit.energyLeft), expected,
                   1.0e-6);
    }
    CHECK(sourceForVoice(7) == kSourceHiHat);
    CHECK(sourceForVoice(8) == kSourceHiHat);
    CHECK(sourceForVoice(9) == kSourceCrash);
    CHECK(sourceForVoice(10) == kSourceRide);
    CHECK(sourceForVoice(-1) == -1);
    CHECK(sourceForVoice(kVoiceCount) == -1);

    // The levels and the volume.
    {
        const Render reference =
            render(*mixer, stock, 0, nineohnine::dsp::kLevelAccent, 0.5);
        NineOhNineDSP::Parameters parameters = stock;
        parameters[kParameterBdLevel] = 0.0f;
        CHECK(render(*mixer, parameters, 0, nineohnine::dsp::kLevelAccent, 0.5).peakLeft <
              1.0e-6);
        // The level of another voice changes nothing.
        parameters = stock;
        parameters[kParameterSdLevel] = 0.0f;
        CHECK_NEAR(render(*mixer, parameters, 0, nineohnine::dsp::kLevelAccent, 0.5).peakLeft,
                   reference.peakLeft, 1.0e-9);
        parameters = stock;
        parameters[kParameterBdLevel] = 0.375f;
        CHECK_NEAR(render(*mixer, parameters, 0, nineohnine::dsp::kLevelAccent, 0.5).peakLeft,
                   reference.peakLeft * 0.5, 1.0e-6);
        parameters = stock;
        parameters[kParameterVolume] = 0.0f;
        CHECK(render(*mixer, parameters, 0, nineohnine::dsp::kLevelAccent, 0.5).peakLeft <
              1.0e-9);
        CHECK_NEAR(levelGain(0.75f), 1.0, 1.0e-9);
        CHECK(levelGain(NAN) == 0.0);
        CHECK_NEAR(volumeGain(1.0f), 1.0, 1.0e-9);
        CHECK(volumeGain(-1.0f) == 0.0);
    }

    // The Authentic mode ignores the extended controls; the Extended mode
    // uses them.
    {
        NineOhNineDSP::Parameters authentic = stock;
        authentic[kParameterMode] = kModeAuthentic;
        NineOhNineDSP::Parameters changed = authentic;
        for (std::uint32_t i = 0; i < kParameterCount; ++i)
            if (isExtendedParameter(i))
                changed[i] =
                    kParameterSpecs[i].defaultValue > 0.5f ? 0.1f : 0.9f;
        NineOhNineDSP::Parameters extended = changed;
        extended[kParameterMode] = kModeExtended;
        for (int voice = 0; voice < kVoiceCount; ++voice) {
            const Render a = render(*mixer, authentic, voice, nineohnine::dsp::kLevelAccent, 0.3);
            const Render b = render(*mixer, changed, voice, nineohnine::dsp::kLevelAccent, 0.3);
            const Render c = render(*mixer, extended, voice, nineohnine::dsp::kLevelAccent, 0.3);
            bool same = true;
            bool differs = false;
            for (std::size_t i = 0; i < a.left.size(); ++i) {
                same = same && a.left[i] == b.left[i];
                differs = differs || std::abs(a.left[i] - c.left[i]) > 1.0e-4;
            }
            if (!same || !differs)
                std::fprintf(stderr, "mode check: voice %d same %d differs %d\n",
                             voice, same, differs);
            CHECK(same);
            CHECK(differs);
        }
    }

    // The closed hi-hat stops the open hi-hat: one voice plays both. The
    // closed hi-hat is at its shortest, so that it is silent itself.
    {
        NineOhNineDSP::Parameters shortHat = stock;
        shortHat[kParameterChDecay] = 0.0f;
        double open = 0.0;
        double choked = 0.0;
        for (int pass = 0; pass < 2; ++pass) {
            mixer->reset(shortHat);
            mixer->trigger(8, nineohnine::dsp::kLevelAccent);
            for (int frame = 0; frame < 2400; ++frame)
                mixer->process();
            if (pass == 1)
                mixer->trigger(7, nineohnine::dsp::kLevelAccent);
            for (int frame = 0; frame < 4800; ++frame)
                mixer->process();
            double& sum = pass == 0 ? open : choked;
            for (int frame = 0; frame < 2400; ++frame)
                sum += std::abs(mixer->process().left);
        }
        std::printf("hi-hat: open %.3f, after a closed hit %.3f\n", open,
                    choked);
        CHECK(open > 1.0);
        CHECK(choked < open * 0.05);
    }

    // The voice outputs. In the Mix setting they are silent. In the
    // Separate setting each voice is on its own output only, at the level
    // that it has in the mix before the pan resistors, and the mix is
    // silent.
    {
        NineOhNineDSP::Parameters separate = stock;
        separate[kParameterOutputs] = kOutputsSeparate;
        for (int voice = 0; voice < kVoiceCount; ++voice) {
            const auto source = static_cast<std::size_t>(sourceForVoice(voice));
            const Render mix =
                render(*mixer, stock, voice, nineohnine::dsp::kLevelAccent, 0.5);
            for (const double peak : mix.voicePeaks)
                CHECK(peak == 0.0);
            const Render own = render(*mixer, separate, voice,
                                      nineohnine::dsp::kLevelAccent, 0.5);
            CHECK(own.finite);
            CHECK(own.peakLeft == 0.0);
            CHECK(own.peakRight == 0.0);
            for (std::size_t other = 0; other < kSourceCount; ++other) {
                if (other == source)
                    CHECK_NEAR(own.voicePeaks[other] * kMixGains[source][0],
                               mix.peakLeft, mix.peakLeft * 1.0e-9);
                else
                    CHECK(own.voicePeaks[other] == 0.0);
            }
        }
        // A format with one stereo output ignores the setting.
        mixer->setVoiceOutputsAvailable(false);
        const Render stereo =
            render(*mixer, separate, 0, nineohnine::dsp::kLevelAccent, 0.5);
        const Render mix =
            render(*mixer, stock, 0, nineohnine::dsp::kLevelAccent, 0.5);
        CHECK(stereo.peakLeft == mix.peakLeft);
        CHECK(stereo.voicePeaks[0] == 0.0);
        mixer->setVoiceOutputsAvailable(true);
        // The send to the delay stays in the mix output.
        separate[kParameterDelayHh] = 1.0f;
        separate[kParameterChDecay] = 0.0f;
        const Render wet =
            render(*mixer, separate, 7, nineohnine::dsp::kLevelAccent, 0.5);
        CHECK(wet.peakLeft > 1.0e-3);
        CHECK(wet.voicePeaks[kSourceHiHat] > 1.0e-3);
    }

    // The ducking. A bass drum hit pulls down the hi-hat, the crash and
    // the ride, and no other voice. Without a bass drum hit nothing
    // changes.
    {
        NineOhNineDSP::Parameters ducked = stock;
        ducked[kParameterDuckAmount] = 1.0f;
        ducked[kParameterDuckRelease] = 1.0f;
        ducked[kParameterOutputs] = kOutputsSeparate;
        NineOhNineDSP::Parameters plain = stock;
        plain[kParameterOutputs] = kOutputsSeparate;
        for (int voice = 1; voice < kVoiceCount; ++voice) {
            const auto source = static_cast<std::size_t>(sourceForVoice(voice));
            double peaks[3]{};
            for (int pass = 0; pass < 3; ++pass) {
                mixer->reset(pass == 0 ? plain : ducked);
                if (pass != 1)
                    mixer->trigger(0, nineohnine::dsp::kLevelAccent);
                mixer->trigger(voice, nineohnine::dsp::kLevelAccent);
                for (int frame = 0; frame < 4800; ++frame)
                    peaks[pass] = std::max(
                        peaks[pass],
                        std::abs(mixer->process().voices[source]));
            }
            // 0: bass drum without ducking. 1: ducking without bass drum.
            // 2: both.
            CHECK(peaks[0] > 1.0e-3);
            CHECK(peaks[1] == peaks[0]);
            if (kDucked[source])
                CHECK(peaks[2] < 0.25 * peaks[0]);
            else
                CHECK(peaks[2] == peaks[0]);
        }
        // The bass drum itself keeps its level.
        const Render with =
            render(*mixer, ducked, 0, nineohnine::dsp::kLevelAccent, 0.3);
        const Render without =
            render(*mixer, plain, 0, nineohnine::dsp::kLevelAccent, 0.3);
        CHECK(with.voicePeaks[0] == without.voicePeaks[0]);
        // Half the amount is half the reduction.
        ducked[kParameterDuckAmount] = 0.5f;
        mixer->reset(ducked);
        mixer->trigger(0, nineohnine::dsp::kLevelAccent);
        for (int frame = 0; frame < 960; ++frame)
            mixer->process();
        mixer->trigger(7, nineohnine::dsp::kLevelAccent);
        double half = 0.0;
        for (int frame = 0; frame < 2400; ++frame)
            half = std::max(half,
                            std::abs(mixer->process().voices[kSourceHiHat]));
        mixer->reset(plain);
        for (int frame = 0; frame < 960; ++frame)
            mixer->process();
        mixer->trigger(7, nineohnine::dsp::kLevelAccent);
        double full = 0.0;
        for (int frame = 0; frame < 2400; ++frame)
            full = std::max(full,
                            std::abs(mixer->process().voices[kSourceHiHat]));
        std::printf("ducked hi-hat at half amount: %.3f of %.3f\n", half, full);
        CHECK(half > 0.45 * full);
        CHECK(half < 0.62 * full);
    }

    // The delay. A closed hi-hat with its send open returns on the left
    // after the delay time and on the right after twice the time. The
    // time follows the tempo. A voice without a send does not return.
    {
        NineOhNineDSP::Parameters echo = stock;
        echo[kParameterChDecay] = 0.0f;
        echo[kParameterDelayHh] = 1.0f;
        echo[kParameterDelayTime] = 2.0f; // an 8th: 0.25 s at 120 BPM
        echo[kParameterDelayFeedback] = 0.0f;
        mixer->setTempo(120.0);
        const Render dry =
            render(*mixer, stock, 7, nineohnine::dsp::kLevelAccent, 1.2);
        const Render wet =
            render(*mixer, echo, 7, nineohnine::dsp::kLevelAccent, 1.2);
        CHECK(wet.finite);
        const double hit = energy(wet.left, 0.0, 0.1);
        std::printf("delay: hit %.4f, left %.4f, right %.4f\n", hit,
                    energy(wet.left, 0.25, 0.35), energy(wet.right, 0.5, 0.6));
        CHECK(hit > 0.0);
        const double repeat = energy(wet.left, 0.25, 0.35);
        CHECK(repeat > 0.02 * hit);
        CHECK(energy(dry.left, 0.25, 0.35) < 0.01 * repeat);
        CHECK(energy(wet.right, 0.25, 0.35) < 0.01 * repeat);
        CHECK(energy(wet.right, 0.5, 0.6) > 0.02 * hit);
        CHECK(energy(wet.left, 0.5, 0.6) < 1.0e-6 * hit);
        CHECK(energy(wet.left, 0.75, 1.2) < 1.0e-6 * hit);

        // At 240 BPM the time is half.
        mixer->setTempo(240.0);
        const Render fast =
            render(*mixer, echo, 7, nineohnine::dsp::kLevelAccent, 1.2);
        CHECK(energy(fast.left, 0.125, 0.225) > 0.02 * hit);
        CHECK(energy(fast.left, 0.4, 0.5) < 0.01 * repeat);
        // A tempo that is not a tempo is 120 BPM.
        mixer->setTempo(NAN);
        const Render safe =
            render(*mixer, echo, 7, nineohnine::dsp::kLevelAccent, 1.2);
        CHECK(energy(safe.left, 0.25, 0.35) > 0.02 * hit);
        mixer->setTempo(120.0);

        // The feedback adds repeats.
        echo[kParameterDelayFeedback] = 0.8f;
        const Render repeats =
            render(*mixer, echo, 7, nineohnine::dsp::kLevelAccent, 1.2);
        CHECK(energy(repeats.left, 0.75, 0.85) > 1.0e-3 * hit);

        // The snare drum has no send.
        const Render snare =
            render(*mixer, echo, 1, nineohnine::dsp::kLevelAccent, 2.0);
        const Render snareDry =
            render(*mixer, stock, 1, nineohnine::dsp::kLevelAccent, 2.0);
        CHECK(snare.left == snareDry.left);
        // The hand clap and the ride have one.
        for (const auto& [voice, send] :
             {std::pair<int, ParameterId>{6, kParameterDelayCp},
              std::pair<int, ParameterId>{10, kParameterDelayRd}}) {
            NineOhNineDSP::Parameters sent = stock;
            sent[send] = 1.0f;
            sent[kParameterDelayTime] = 4.0f; // a quarter: 0.5 s
            const Render a =
                render(*mixer, stock, voice, nineohnine::dsp::kLevelAccent, 1.0);
            const Render b =
                render(*mixer, sent, voice, nineohnine::dsp::kLevelAccent, 1.0);
            CHECK(energy(b.left, 0.5, 0.7) > energy(a.left, 0.5, 0.7) * 1.5 +
                                                 1.0e-9);
        }
    }

    // The compressor and the drive change the mix, and at 0 they do not.
    {
        const Render reference =
            render(*mixer, stock, 0, nineohnine::dsp::kLevelAccent, 0.5);
        NineOhNineDSP::Parameters squeezed = stock;
        squeezed[kParameterCompAmount] = 1.0f;
        const Render compressed =
            render(*mixer, squeezed, 0, nineohnine::dsp::kLevelAccent, 0.5);
        NineOhNineDSP::Parameters driven = stock;
        driven[kParameterDrive] = 1.0f;
        const Render saturated =
            render(*mixer, driven, 0, nineohnine::dsp::kLevelAccent, 0.5);
        std::printf("bass drum peak: %.3f, compressed %.3f, driven %.3f\n",
                    reference.peakLeft, compressed.peakLeft,
                    saturated.peakLeft);
        CHECK(compressed.finite && saturated.finite);
        CHECK(compressed.left != reference.left);
        CHECK(saturated.left != reference.left);
        // The tail of the compressed bass drum is lower against its start.
        CHECK(energy(compressed.left, 0.05, 0.3) / energy(compressed.left, 0.0, 0.005) <
              energy(reference.left, 0.05, 0.3) / energy(reference.left, 0.0, 0.005));
        // The drive holds the peak below the limit of its curve times the
        // volume.
        CHECK(saturated.peakLeft <= 0.5 * volumeGain(0.7f) + 1.0e-6);
    }

    // All voices at once at the highest level, and bad input: the output
    // stays finite and inside the range of the plugin.
    {
        NineOhNineDSP::Parameters loud = stock;
        for (std::uint32_t i = 0; i < kParameterCount; ++i)
            if (isKitParameter(i))
                loud[i] = kParameterSpecs[i].maximum;
        mixer->reset(loud);
        double peak = 0.0;
        bool finite = true;
        for (int frame = 0; frame < 48000; ++frame) {
            if (frame % 6000 == 0)
                for (int voice = 0; voice < kVoiceCount; ++voice)
                    mixer->trigger(voice, frame == 12000 ? NAN : 1.0f);
            const StereoSample sample = mixer->process();
            finite = finite && std::isfinite(sample.left) &&
                     std::isfinite(sample.right);
            peak = std::max(peak, std::abs(sample.left));
        }
        std::printf("all voices, all knobs at maximum: peak %.2f\n", peak);
        CHECK(finite);
        CHECK(peak < 60.0);
        mixer->trigger(-1, 1.0f);
        mixer->trigger(99, 1.0f);
        CHECK(safeOutputSample(NAN) == 0.0f);
        CHECK(safeOutputSample(1.0e9) == 8.0f);
        CHECK(safeOutputSample(-1.0e9) == -8.0f);

        // Other sample rates.
        for (const double rate : {44100.0, 96000.0, 192000.0}) {
            mixer->setSampleRate(rate);
            mixer->reset(stock);
            for (int voice = 0; voice < kVoiceCount; ++voice)
                mixer->trigger(voice, nineohnine::dsp::kLevelAccent);
            double energy = 0.0;
            bool ok = true;
            for (int frame = 0; frame < static_cast<int>(rate * 0.25); ++frame) {
                const StereoSample sample = mixer->process();
                ok = ok && std::isfinite(sample.left);
                energy += sample.left * sample.left;
            }
            CHECK(ok);
            CHECK(energy > 0.0);
        }
        mixer->setSampleRate(NAN);
        CHECK(mixer->sampleRate() == 48000.0);
    }

    return test::result("mixer");
}
