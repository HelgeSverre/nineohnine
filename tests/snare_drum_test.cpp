// Tests of the snare drum against the targets of
// docs/research/01-bass-snare.md: the two oscillators, the pitch bend, the
// snappy noise, the accent.

#include "snare_drum.h"
#include "check.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <vector>

namespace {

using nineohnine::dsp::kLevelAccent;
using nineohnine::dsp::kLevelMaximum;
using nineohnine::dsp::kLevelNormal;
using nineohnine::dsp::SnareDrum;

constexpr double kPi = 3.141592653589793;
// The delay of the decimators in host samples.
constexpr int kLatency = 8;

long allocations = 0;

} // namespace

void* operator new(const std::size_t size) {
    ++allocations;
    if (void* const memory = std::malloc(size > 0 ? size : 1))
        return memory;
    throw std::bad_alloc();
}

void operator delete(void* const memory) noexcept { std::free(memory); }

void operator delete(void* const memory, std::size_t) noexcept {
    std::free(memory);
}

namespace {

std::vector<float> render(const double sampleRate,
                          const SnareDrum::Params& params, const float level,
                          const double seconds) {
    SnareDrum drum;
    drum.prepare(sampleRate);
    drum.setParams(params);
    drum.trigger(level);
    std::vector<float> out(static_cast<std::size_t>(seconds * sampleRate));
    for (float& sample : out)
        sample = drum.process();
    return out;
}

// The index of the sample at `seconds` after the trigger.
std::size_t at(const double seconds, const double sampleRate) {
    return static_cast<std::size_t>(seconds * sampleRate) + kLatency;
}

double rms(const std::vector<float>& in, const double sampleRate,
           const double from, const double to) {
    double sum = 0.0;
    std::size_t count = 0;
    for (std::size_t i = at(from, sampleRate);
         i < at(to, sampleRate) && i < in.size(); ++i) {
        sum += static_cast<double>(in[i]) * static_cast<double>(in[i]);
        ++count;
    }
    return count > 0 ? std::sqrt(sum / static_cast<double>(count)) : 0.0;
}

double peak(const std::vector<float>& in) {
    double most = 0.0;
    for (const float sample : in)
        most = std::max(most, std::abs(static_cast<double>(sample)));
    return most;
}

double decibels(const double ratio) { return 20.0 * std::log10(ratio); }

// The magnitude of the spectrum at `frequency`, of the part between
// `from` and `to` seconds under a Hann window.
double magnitude(const std::vector<float>& in, const double sampleRate,
                 const double from, const double to,
                 const double frequency) {
    const std::size_t first = at(from, sampleRate);
    const std::size_t last = at(to, sampleRate);
    double real = 0.0;
    double imaginary = 0.0;
    for (std::size_t i = first; i < last && i < in.size(); ++i) {
        const double window =
            0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i - first) /
                                 static_cast<double>(last - first));
        const double phase =
            2.0 * kPi * frequency * static_cast<double>(i) / sampleRate;
        real += window * static_cast<double>(in[i]) * std::cos(phase);
        imaginary += window * static_cast<double>(in[i]) * std::sin(phase);
    }
    return std::hypot(real, imaginary);
}

// The frequency between `low` and `high` with the largest magnitude.
double strongest(const std::vector<float>& in, const double sampleRate,
                 const double from, const double to, const double low,
                 const double high, double* const level = nullptr) {
    double best = 0.0;
    double where = low;
    for (double frequency = low; frequency <= high; frequency += 0.5) {
        const double value = magnitude(in, sampleRate, from, to, frequency);
        if (value > best) {
            best = value;
            where = frequency;
        }
    }
    if (level != nullptr)
        *level = best;
    return where;
}

// A high-pass at 2 kHz, 24 dB per octave, without delay: a second-order
// stage forward and the same stage backward. It keeps the snappy noise
// and drops the two oscillators.
std::vector<float> noisePart(const std::vector<float>& in,
                             const double sampleRate) {
    const double w = 2.0 * kPi * 2000.0 / sampleRate;
    const double cosine = std::cos(w);
    const double alpha = std::sin(w) / std::sqrt(2.0);
    const double b0 = 0.5 * (1.0 + cosine) / (1.0 + alpha);
    const double b1 = -(1.0 + cosine) / (1.0 + alpha);
    const double a1 = -2.0 * cosine / (1.0 + alpha);
    const double a2 = (1.0 - alpha) / (1.0 + alpha);
    std::vector<double> work(in.begin(), in.end());
    for (int pass = 0; pass < 2; ++pass) {
        double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
        for (double& sample : work) {
            const double y =
                b0 * sample + b1 * x1 + b0 * x2 - a1 * y1 - a2 * y2;
            x2 = x1;
            x1 = sample;
            y2 = y1;
            y1 = y;
            sample = y;
        }
        std::reverse(work.begin(), work.end());
    }
    return std::vector<float>(work.begin(), work.end());
}

// The time in seconds after which the level stays more than `drop` dB
// below its highest level. The level is the RMS over 5 ms.
double timeToFall(const std::vector<float>& in, const double sampleRate,
                  const double drop) {
    const std::size_t window = static_cast<std::size_t>(0.005 * sampleRate);
    const std::size_t hop = window / 4;
    std::vector<double> level;
    for (std::size_t i = 0; i + window < in.size(); i += hop) {
        double sum = 0.0;
        for (std::size_t k = i; k < i + window; ++k)
            sum += static_cast<double>(in[k]) * static_cast<double>(in[k]);
        level.push_back(std::sqrt(sum / static_cast<double>(window)));
    }
    const double threshold = *std::max_element(level.begin(), level.end()) *
                             std::pow(10.0, -drop / 20.0);
    for (std::size_t i = level.size(); i-- > 0;) {
        if (level[i] >= threshold)
            return (static_cast<double>(i * hop + window / 2) - kLatency) /
                   sampleRate;
    }
    return 0.0;
}

double largestStep(const std::vector<float>& in, const std::size_t from,
                   const std::size_t to) {
    double most = 0.0;
    for (std::size_t i = std::max<std::size_t>(from, 1);
         i < to && i < in.size(); ++i)
        most = std::max(most, std::abs(static_cast<double>(in[i]) -
                                       static_cast<double>(in[i - 1])));
    return most;
}

void testSilence(const double sampleRate) {
    SnareDrum drum;
    drum.prepare(sampleRate);
    bool silent = true;
    for (int i = 0; i < 4000; ++i)
        silent = silent && drum.process() == 0.0f;
    CHECK(silent);

    drum.trigger(kLevelAccent);
    for (int i = 0; i < 2000; ++i)
        drum.process();
    drum.reset();
    silent = true;
    for (int i = 0; i < 1000; ++i)
        silent = silent && drum.process() == 0.0f;
    CHECK(silent);

    // A level of zero opens no VCA.
    CHECK(peak(render(sampleRate, SnareDrum::Params{}, 0.0f, 0.2)) == 0.0);
}

// The rest frequencies of the two oscillators, from the part of a hit
// after the pitch bend.
struct Tones {
    double first;
    double second;
    double balance; // the second oscillator against the first, in dB
};

Tones measureTones(const double sampleRate, const SnareDrum::Params& params,
                   const float level) {
    const std::vector<float> out = render(sampleRate, params, level, 0.2);
    Tones tones{};
    double firstLevel = 0.0;
    double secondLevel = 0.0;
    tones.first =
        strongest(out, sampleRate, 0.04, 0.16, 50.0, 300.0, &firstLevel);
    tones.second = strongest(out, sampleRate, 0.04, 0.16, 1.3 * tones.first,
                             1.7 * tones.first, &secondLevel);
    tones.balance = decibels(secondLevel / firstLevel);
    return tones;
}

void testOscillators(const double sampleRate) {
    // The first oscillator of a real unit at TUNE 0, 50 and 100 %.
    const double targets[3] = {116.3, 173.4, 230.7};
    for (int i = 0; i < 3; ++i) {
        SnareDrum::Params params;
        params.snappy = 0.0f;
        params.tune = 0.5f * static_cast<float>(i);
        const Tones tones = measureTones(sampleRate, params, kLevelAccent);
        CHECK_NEAR(tones.first, targets[i], 0.015 * targets[i]);
        // The parts give 1.47; two of three measured units lock at 1.50,
        // and so does the model.
        CHECK_NEAR(tones.second / tones.first, 1.5, 0.03);
        // The second oscillator is 9.8 to 10.2 dB below the first.
        CHECK_NEAR(tones.balance, -10.0, 1.5);
    }

    // The accent does not move the pitch.
    SnareDrum::Params params;
    params.snappy = 0.0f;
    const Tones soft = measureTones(sampleRate, params, kLevelNormal);
    const Tones loud = measureTones(sampleRate, params, kLevelMaximum);
    CHECK_NEAR(soft.first, loud.first, 0.6);
    CHECK_NEAR(soft.second, loud.second, 0.6);
}

void testPitchBend(const double sampleRate) {
    SnareDrum::Params params;
    params.snappy = 0.0f;
    const std::vector<float> out =
        render(sampleRate, params, kLevelAccent, 0.2);
    const double rest = strongest(out, sampleRate, 0.04, 0.16, 50.0, 300.0);
    // The strongest line of the first 20 ms of a real unit is at 198 Hz,
    // against 173 Hz at rest.
    const double early = strongest(out, sampleRate, 0.002, 0.020, 50.0, 600.0);
    CHECK(early > 1.1 * rest);
    CHECK_NEAR(early, 198.0, 25.0);

    // The bend is the same for every accent level.
    const double soft = strongest(render(sampleRate, params, kLevelNormal, 0.2),
                                  sampleRate, 0.002, 0.020, 50.0, 600.0);
    CHECK_NEAR(soft, early, 2.0);

    // The oscillators are muted during the 2 ms of the trigger.
    CHECK(rms(out, sampleRate, 0.0, 0.0015) < 0.002);
    CHECK(rms(out, sampleRate, 0.0025, 0.0060) > 0.05);

    // Depth 0 removes the bend, Depth 1 doubles it.
    params.depth = 0.0f;
    const double flat = strongest(render(sampleRate, params, kLevelAccent, 0.2),
                                  sampleRate, 0.002, 0.020, 50.0, 600.0);
    params.depth = 1.0f;
    const double deep = strongest(render(sampleRate, params, kLevelAccent, 0.2),
                                  sampleRate, 0.002, 0.020, 50.0, 600.0);
    CHECK_NEAR(flat, rest, 6.0);
    CHECK(deep > early + 10.0);
}

void testSnappy(const double sampleRate) {
    // SNAPPY at 0 leaves the two oscillators alone: TONE and the decay of
    // the noise then change nothing.
    SnareDrum::Params params;
    params.snappy = 0.0f;
    params.tone = 0.0f;
    const std::vector<float> dry =
        render(sampleRate, params, kLevelAccent, 0.4);
    params.tone = 1.0f;
    params.snapDecay = 1.0f;
    const std::vector<float> dryLong =
        render(sampleRate, params, kLevelAccent, 0.4);
    CHECK(std::memcmp(dry.data(), dryLong.data(),
                      dry.size() * sizeof(float)) == 0);

    // SNAPPY is the level of the noise. The noise above 2 kHz between 20
    // and 60 ms, against the whole hit up to 50 ms, measures -18.2,
    // -12.8, -9.0 and -6.8 dB on a real unit.
    const double targets[4] = {-18.2, -12.8, -9.0, -6.8};
    const double dryNoise =
        rms(noisePart(dry, sampleRate), sampleRate, 0.02, 0.06);
    double last = dryNoise;
    for (int i = 0; i < 4; ++i) {
        params = SnareDrum::Params{};
        params.snappy = 0.25f * static_cast<float>(i + 1);
        const std::vector<float> out =
            render(sampleRate, params, kLevelAccent, 0.4);
        const double noise =
            rms(noisePart(out, sampleRate), sampleRate, 0.02, 0.06);
        CHECK(noise > last);
        CHECK_NEAR(decibels(noise / rms(out, sampleRate, 0.0, 0.05)),
                   targets[i], 2.0);
        last = noise;
    }
    // Without the noise, what is left above 2 kHz is 30 dB lower.
    params = SnareDrum::Params{};
    const double wet = rms(
        noisePart(render(sampleRate, params, kLevelAccent, 0.4), sampleRate),
        sampleRate, 0.02, 0.06);
    CHECK(dryNoise < 0.03 * wet);

    // SNAPPY does not change the decay of the noise.
    params.snappy = 1.0f;
    const double full = timeToFall(
        noisePart(render(sampleRate, params, kLevelAccent, 0.6), sampleRate),
        sampleRate, 20.0);
    params.snappy = 0.5f;
    const double half = timeToFall(
        noisePart(render(sampleRate, params, kLevelAccent, 0.6), sampleRate),
        sampleRate, 20.0);
    CHECK_NEAR(full, half, 0.01);
}

void testTone(const double sampleRate) {
    // The times in which the noise above 2 kHz of a real unit falls by 20
    // and by 40 dB, at TONE 0, 50 and 100 %.
    const double targets[3] = {0.085, 0.178, 0.224};
    const double ends[3] = {0.100, 0.229, 0.300};
    double last = 0.0;
    for (int i = 0; i < 3; ++i) {
        SnareDrum::Params params;
        params.tone = 0.5f * static_cast<float>(i);
        const std::vector<float> noise = noisePart(
            render(sampleRate, params, kLevelAccent, 0.8), sampleRate);
        const double time = timeToFall(noise, sampleRate, 20.0);
        const double end = timeToFall(noise, sampleRate, 40.0);
        CHECK(time > last);
        CHECK_NEAR(time, targets[i], 0.1 * targets[i]);
        CHECK_NEAR(end, ends[i], 0.1 * ends[i]);
        // The envelope falls toward a negative voltage: the noise ends
        // abruptly, the last 20 dB in less time than the first.
        CHECK(end - time < 0.5 * time);
        last = time;

        // The noise holds its level for the first 24 ms.
        const double early = rms(noise, sampleRate, 0.004, 0.012);
        const double held = rms(noise, sampleRate, 0.014, 0.022);
        CHECK_NEAR(decibels(held / early), 0.0, 1.5);
    }

    // The noise starts with the trigger, before the oscillators.
    const std::vector<float> noise = noisePart(
        render(sampleRate, SnareDrum::Params{}, kLevelAccent, 0.1),
        sampleRate);
    CHECK(rms(noise, sampleRate, 0.0005, 0.0018) >
          0.3 * rms(noise, sampleRate, 0.004, 0.012));

    // The extended decay of the noise scales the TONE time.
    SnareDrum::Params params;
    params.snapDecay = 0.0f;
    const double shorter = timeToFall(
        noisePart(render(sampleRate, params, kLevelAccent, 0.8), sampleRate),
        sampleRate, 20.0);
    params.snapDecay = 1.0f;
    const double longer = timeToFall(
        noisePart(render(sampleRate, params, kLevelAccent, 1.5), sampleRate),
        sampleRate, 20.0);
    CHECK(shorter < 0.6 * targets[1]);
    CHECK(longer > 1.8 * targets[1]);
}

void testDrumDecay(const double sampleRate) {
    // The drum part of a real unit falls by 20 dB in 84 to 88 ms.
    SnareDrum::Params params;
    params.snappy = 0.0f;
    const double stock = timeToFall(
        render(sampleRate, params, kLevelAccent, 1.0), sampleRate, 20.0);
    CHECK_NEAR(stock, 0.086, 0.010);

    params.decay = 0.0f;
    const double shorter = timeToFall(
        render(sampleRate, params, kLevelAccent, 1.0), sampleRate, 20.0);
    params.decay = 1.0f;
    const double longer = timeToFall(
        render(sampleRate, params, kLevelAccent, 2.0), sampleRate, 20.0);
    CHECK(shorter < 0.6 * stock);
    CHECK(longer > 1.8 * stock);
}

void testAccent(const double sampleRate) {
    const SnareDrum::Params params;
    const std::vector<float> normal =
        render(sampleRate, params, kLevelNormal, 0.5);
    const std::vector<float> accent =
        render(sampleRate, params, kLevelAccent, 0.5);
    const std::vector<float> maximum =
        render(sampleRate, params, kLevelMaximum, 0.5);
    const std::vector<float> full = render(sampleRate, params, 1.0f, 0.5);

    const double normalLevel = rms(normal, sampleRate, 0.0, 0.05);
    const double accentLevel = rms(accent, sampleRate, 0.0, 0.05);
    const double maximumLevel = rms(maximum, sampleRate, 0.0, 0.05);
    CHECK(normalLevel < accentLevel);
    CHECK(accentLevel < maximumLevel);
    CHECK(maximumLevel < rms(full, sampleRate, 0.0, 0.05));

    // Codes 10 to 21: the tone envelopes start at the accent voltage less
    // a diode and a junction, which gives about 9 dB.
    CHECK_NEAR(decibels(accentLevel / normalLevel), 9.0, 1.5);
    // Codes 21 to 47: measured +6.1 dB.
    CHECK_NEAR(decibels(maximumLevel / accentLevel), 6.1, 1.0);

    // The drum part grows more with the accent than the noise does: the
    // snappy VCA saturates.
    const double noiseStep = decibels(
        rms(noisePart(maximum, sampleRate), sampleRate, 0.004, 0.02) /
        rms(noisePart(accent, sampleRate), sampleRate, 0.004, 0.02));
    CHECK(noiseStep > 0.5);
    CHECK(noiseStep < decibels(maximumLevel / accentLevel));

    // The output scale of the voice contract.
    CHECK_NEAR(peak(accent), 0.5, 0.08);
    CHECK(peak(full) < 2.0);
}

void testRetriggerAndChanges(const double sampleRate) {
    // A second trigger restarts both oscillators and stays in range.
    SnareDrum drum;
    drum.prepare(sampleRate);
    SnareDrum::Params params;
    params.snappy = 0.0f;
    drum.setParams(params);
    drum.trigger(kLevelAccent);
    std::vector<float> out;
    const std::size_t again = static_cast<std::size_t>(0.020 * sampleRate);
    for (std::size_t i = 0; i < again; ++i)
        out.push_back(drum.process());
    drum.trigger(kLevelAccent);
    for (int i = 0; i < static_cast<int>(0.05 * sampleRate); ++i)
        out.push_back(drum.process());
    // The trigger mutes the oscillators for 2 ms, as on the first hit.
    double muted = 0.0;
    for (std::size_t i = again + at(0.0006, sampleRate);
         i < again + at(0.0016, sampleRate); ++i)
        muted = std::max(muted, std::abs(static_cast<double>(out[i])));
    CHECK(muted < 0.03);
    CHECK(peak(out) < 1.0);
    const std::vector<float> second(out.begin() +
                                        static_cast<std::ptrdiff_t>(again),
                                    out.end());
    CHECK(rms(second, sampleRate, 0.003, 0.02) > 0.1);

    // A jump of TUNE on a sounding voice glides: no step larger than the
    // wave itself makes.
    SnareDrum moving;
    moving.prepare(sampleRate);
    moving.setParams(params);
    moving.trigger(kLevelAccent);
    out.clear();
    const std::size_t change = static_cast<std::size_t>(0.015 * sampleRate);
    for (std::size_t i = 0; i < change; ++i)
        out.push_back(moving.process());
    params.tune = 1.0f;
    params.depth = 1.0f;
    params.decay = 1.0f;
    moving.setParams(params);
    for (int i = 0; i < static_cast<int>(0.03 * sampleRate); ++i)
        out.push_back(moving.process());
    const double before = largestStep(out, change - 400, change);
    const double after = largestStep(out, change, change + 400);
    CHECK(after < 2.5 * before);

    // A jump of SNAPPY fades in over a few milliseconds.
    params = SnareDrum::Params{};
    params.snappy = 0.0f;
    SnareDrum quiet;
    SnareDrum opened;
    quiet.prepare(sampleRate);
    opened.prepare(sampleRate);
    quiet.setParams(params);
    opened.setParams(params);
    quiet.trigger(kLevelAccent);
    opened.trigger(kLevelAccent);
    for (std::size_t i = 0; i < change; ++i) {
        quiet.process();
        opened.process();
    }
    params.snappy = 1.0f;
    opened.setParams(params);
    std::vector<float> difference;
    for (int i = 0; i < static_cast<int>(0.03 * sampleRate); ++i)
        difference.push_back(opened.process() - quiet.process());
    const double start = rms(difference, sampleRate, 0.0, 0.0005);
    const double settled = rms(difference, sampleRate, 0.015, 0.025);
    CHECK(settled > 0.01);
    CHECK(start < 0.15 * settled);
}

void testRobustness(const double sampleRate) {
    std::uint32_t seed = 0x54321u;
    const auto random = [&seed]() {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<float>(seed >> 8) / 16777216.0f;
    };
    const float specials[] = {std::numeric_limits<float>::quiet_NaN(),
                              std::numeric_limits<float>::infinity(),
                              -std::numeric_limits<float>::infinity(),
                              -3.0f,
                              7.0f,
                              1e30f};
    const auto value = [&]() {
        const float pick = random();
        if (pick < 0.25f)
            return specials[static_cast<int>(random() * 5.99f)];
        return random();
    };

    SnareDrum drum;
    drum.prepare(sampleRate);
    bool finite = true;
    double most = 0.0;
    for (int round = 0; round < 300; ++round) {
        SnareDrum::Params params;
        params.tune = value();
        params.tone = value();
        params.snappy = value();
        params.decay = value();
        params.depth = value();
        params.snapDecay = value();
        drum.setParams(params);
        drum.trigger(value());
        const int count = 50 + static_cast<int>(random() * 3000.0f);
        for (int i = 0; i < count; ++i) {
            const float out = drum.process();
            finite = finite && std::isfinite(out);
            most = std::max(most, std::abs(static_cast<double>(out)));
        }
    }
    CHECK(finite);
    CHECK(most <= 2.0);
    CHECK(most > 0.1);

    // Sample rates that no host should send.
    for (const double rate : {0.0, -1.0, 1.0e9, 100.0,
                              std::numeric_limits<double>::quiet_NaN(),
                              std::numeric_limits<double>::infinity()}) {
        SnareDrum odd;
        odd.prepare(rate);
        odd.trigger(1.0f);
        bool ok = true;
        for (int i = 0; i < 5000; ++i)
            ok = ok && std::isfinite(odd.process());
        CHECK(ok);
    }
}

void testNoAllocation(const double sampleRate) {
    SnareDrum drum;
    drum.prepare(sampleRate);
    const long before = allocations;
    SnareDrum::Params params;
    for (int round = 0; round < 20; ++round) {
        params.tune = 0.05f * static_cast<float>(round);
        params.snapDecay = 0.05f * static_cast<float>(round);
        drum.setParams(params);
        drum.trigger(kLevelAccent);
        for (int i = 0; i < 3000; ++i)
            drum.process();
        if (round % 7 == 6)
            drum.reset();
    }
    CHECK(allocations == before);
}

void testStock(const double sampleRate) {
    const std::vector<float> reference =
        render(sampleRate, SnareDrum::Params{}, kLevelAccent, 0.4);

    // The stock positions, written out.
    SnareDrum::Params stock;
    stock.tune = 0.5f;
    stock.tone = 0.5f;
    stock.snappy = 0.5f;
    stock.decay = 0.5f;
    stock.depth = 0.5f;
    stock.snapDecay = 0.5f;
    const std::vector<float> same =
        render(sampleRate, stock, kLevelAccent, 0.4);
    CHECK(std::memcmp(reference.data(), same.data(),
                      reference.size() * sizeof(float)) == 0);

    // A voice that never had setParams() plays the stock sound.
    SnareDrum untouched;
    untouched.prepare(sampleRate);
    untouched.trigger(kLevelAccent);
    bool equal = true;
    for (const float sample : reference)
        equal = equal && untouched.process() == sample;
    CHECK(equal);

    // Extended parameters that moved away and came back while the voice
    // was silent leave no trace: nothing glides into the next hit.
    SnareDrum::Params moved;
    moved.decay = 0.9f;
    moved.depth = 0.1f;
    moved.snapDecay = 1.0f;
    moved.tune = 0.0f;
    SnareDrum fresh;
    fresh.prepare(sampleRate);
    SnareDrum back;
    back.prepare(sampleRate);
    back.setParams(moved);
    back.setParams(SnareDrum::Params{});
    back.trigger(kLevelAccent);
    fresh.trigger(kLevelAccent);
    equal = true;
    for (int i = 0; i < 10000; ++i)
        equal = equal && back.process() == fresh.process();
    CHECK(equal);

    // Each extended parameter does something away from stock.
    for (int which = 0; which < 3; ++which) {
        SnareDrum::Params changed;
        (which == 0 ? changed.decay
                    : which == 1 ? changed.depth : changed.snapDecay) = 0.8f;
        CHECK(render(sampleRate, changed, kLevelAccent, 0.4) != reference);
    }
}

} // namespace

int main() {
    for (const double sampleRate : {44100.0, 96000.0}) {
        testSilence(sampleRate);
        testOscillators(sampleRate);
        testPitchBend(sampleRate);
        testSnappy(sampleRate);
        testTone(sampleRate);
        testDrumDecay(sampleRate);
        testAccent(sampleRate);
        testRetriggerAndChanges(sampleRate);
        testRobustness(sampleRate);
        testNoAllocation(sampleRate);
        testStock(sampleRate);
    }
    return test::result("snare_drum");
}
