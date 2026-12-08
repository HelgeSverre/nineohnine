// The complete instrument: every voice sounds, stays finite and falls
// silent, the mixer pans as the resistors of the hardware say, the levels
// and the volume work, and the Authentic mode ignores the extended controls.

#include "NineOhNineDSP.hpp"
#include "Parameters.hpp"
#include "Pattern.hpp"
#include "check.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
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
};

// One hit of `voice` and `seconds` of sound.
Render render(NineOhNineDSP& mixer, const NineOhNineDSP::Parameters& parameters,
              const int voice, const float level, const double seconds) {
    mixer.reset(parameters);
    mixer.trigger(voice, level);
    Render result;
    const auto frames = static_cast<std::size_t>(seconds * kSampleRate);
    result.left.reserve(frames);
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const StereoSample sample = mixer.process();
        result.finite = result.finite && std::isfinite(sample.left) &&
                        std::isfinite(sample.right);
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
        for (std::uint32_t i = kFirstExtendedParameter;
             i < kSoundParameterCount; ++i)
            changed[i] = kParameterSpecs[i].defaultValue > 0.5f ? 0.1f : 0.9f;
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

    // All voices at once at the highest level, and bad input: the output
    // stays finite and inside the range of the plugin.
    {
        NineOhNineDSP::Parameters loud = stock;
        for (std::uint32_t i = 0; i < kSoundParameterCount; ++i)
            loud[i] = 1.0f;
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
