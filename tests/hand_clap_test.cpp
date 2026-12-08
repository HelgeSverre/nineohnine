// Tests of the hand clap voice against the circuit analysis in
// docs/research/02-toms-rim-clap.md and the measurements in
// docs/research/06-open-source-algorithms.md.
//
// The clap is noise, so one hit says little about its envelope. The tests
// that measure the envelope take the RMS over many hits. The noise runs on
// between the hits, so each hit has other noise.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "check.h"
#include "hand_clap.h"

namespace {

using nineohnine::dsp::HandClap;
using nineohnine::dsp::kLevelAccent;
using nineohnine::dsp::kLevelMaximum;
using nineohnine::dsp::kLevelNormal;
using nineohnine::dsp::kTwoPi;

constexpr int kHits = 100;

std::size_t samples(const double seconds, const double rate) {
    return static_cast<std::size_t>(seconds * rate + 0.5);
}

std::vector<float> render(HandClap& clap, const std::size_t count) {
    std::vector<float> output(count);
    for (float& sample : output)
        sample = clap.process();
    return output;
}

double peakOf(const std::vector<float>& x, const std::size_t begin = 0,
              std::size_t end = std::numeric_limits<std::size_t>::max()) {
    end = std::min(end, x.size());
    double peak = 0.0;
    for (std::size_t i = begin; i < end; ++i)
        peak = std::max(peak, static_cast<double>(std::abs(x[i])));
    return peak;
}

// Many hits of one voice.
struct Ensemble {
    std::vector<double> rms;   // the RMS over the hits at each sample
    std::vector<double> peaks; // the peak of each hit, sorted
    std::vector<std::vector<float>> starts; // the first 50 ms of each hit
};

Ensemble ensemble(const double rate, const HandClap::Params& params,
                  const float level, const double seconds) {
    HandClap clap;
    clap.prepare(rate);
    clap.setParams(params);
    const std::size_t count = samples(seconds, rate);
    Ensemble result;
    result.rms.assign(count, 0.0);
    for (int hit = 0; hit < kHits; ++hit) {
        clap.trigger(level);
        const std::vector<float> x = render(clap, count);
        for (std::size_t i = 0; i < count; ++i)
            result.rms[i] += static_cast<double>(x[i]) * x[i] / kHits;
        result.peaks.push_back(peakOf(x));
        result.starts.emplace_back(
            x.begin(), x.begin() + static_cast<std::ptrdiff_t>(
                                       samples(0.05, rate)));
        // The sound is 60 dB down before the next hit.
        render(clap, samples(0.5, rate));
    }
    for (double& value : result.rms)
        value = std::sqrt(value);
    std::sort(result.peaks.begin(), result.peaks.end());
    return result;
}

// The RMS of the ensemble from `begin` to `end`, in seconds.
double level(const Ensemble& e, const double rate, const double begin,
             const double end) {
    double sum = 0.0;
    const std::size_t first = samples(begin, rate);
    const std::size_t last = samples(end, rate);
    for (std::size_t i = first; i < last; ++i)
        sum += e.rms[i] * e.rms[i];
    return std::sqrt(sum / static_cast<double>(last - first));
}

// The start of each burst, in milliseconds: the envelope, as the mean over
// 0.5 ms, rises from under a quarter to over half of its highest value
// within 1 ms.
std::vector<double> burstStarts(const Ensemble& e, const double rate) {
    const std::size_t box = samples(0.0005, rate);
    const std::size_t end = samples(0.06, rate);
    std::vector<double> envelope(end, 0.0);
    double highest = 0.0;
    for (std::size_t i = 0; i < end; ++i) {
        for (std::size_t j = 0; j < box; ++j)
            envelope[i] += e.rms[i + j] / static_cast<double>(box);
        highest = std::max(highest, envelope[i]);
    }
    std::vector<double> starts;
    const std::size_t back = samples(0.001, rate);
    for (std::size_t i = 1; i < end; ++i) {
        if (envelope[i] < 0.5 * highest || envelope[i - 1] >= 0.5 * highest)
            continue;
        const double before = i >= back ? envelope[i - back] : 0.0;
        if (before < 0.25 * highest)
            starts.push_back(1000.0 * static_cast<double>(i + box / 2) /
                             rate);
    }
    return starts;
}

// The magnitude of the Hann-windowed spectrum of x at `hertz`.
double magnitude(const std::vector<float>& x, const double rate,
                 const double hertz) {
    const double angle = kTwoPi * hertz / rate;
    const double stepRe = std::cos(angle);
    const double stepIm = std::sin(angle);
    double re = 1.0;
    double im = 0.0;
    double sumRe = 0.0;
    double sumIm = 0.0;
    const double length = static_cast<double>(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double window =
            0.5 - 0.5 * std::cos(kTwoPi * static_cast<double>(i) / length);
        sumRe += window * x[i] * re;
        sumIm += window * x[i] * im;
        const double next = re * stepRe - im * stepIm;
        im = re * stepIm + im * stepRe;
        re = next;
    }
    return std::hypot(sumRe, sumIm);
}

// The frequency with the most power in the bursts.
double spectralPeak(const Ensemble& e, const double rate) {
    double best = 0.0;
    double bestPower = 0.0;
    for (double hertz = 250.0; hertz < 5000.0; hertz *= 1.06) {
        double power = 0.0;
        for (const std::vector<float>& start : e.starts) {
            const double value = magnitude(start, rate, hertz);
            power += value * value;
        }
        if (power > bestPower) {
            bestPower = power;
            best = hertz;
        }
    }
    return best;
}

void testSilence(const double rate) {
    HandClap clap;
    clap.prepare(rate);
    CHECK(peakOf(render(clap, 2000)) == 0.0);
    clap.trigger(kLevelAccent);
    CHECK(peakOf(render(clap, 2000)) > 0.1);
    clap.reset();
    CHECK(peakOf(render(clap, 2000)) == 0.0);
    // A level of zero is not a hit.
    clap.trigger(0.0f);
    CHECK(peakOf(render(clap, 2000)) == 0.0);
    // The voice ends by itself.
    clap.trigger(kLevelMaximum);
    render(clap, samples(3.0, rate));
    CHECK(peakOf(render(clap, 2000)) == 0.0);
}

// The number of bursts, their distance and the long last burst.
void testBursts(const double rate, const Ensemble& accent,
                const Ensemble& normal, const Ensemble& maximum) {
    const std::vector<double> starts = burstStarts(accent, rate);
    CHECK(starts.size() == 4);
    if (starts.size() != 4)
        return;
    // Measured units: 0.2, 10.6, 21.9 and 32.4 ms, and 10.7 ms between
    // bursts on average. The last burst is the end of the window of
    // 31.7 ms.
    CHECK(starts[0] < 1.0);
    CHECK_NEAR(starts[1] - starts[0], 10.7, 0.5);
    CHECK_NEAR(starts[2] - starts[1], 10.7, 0.5);
    CHECK_NEAR(starts[3], 31.7, 0.8);
    CHECK_NEAR(starts[1], 10.57, 1.0);
    CHECK_NEAR(starts[2], 21.90, 1.0);
    CHECK_NEAR(starts[3], 32.38, 1.0);

    // Each of the first three bursts is over before the next one. The last
    // one is long.
    const double burst = level(accent, rate, 0.0005, 0.0015);
    for (std::size_t i = 0; i < 3; ++i) {
        const double gap = 0.001 * starts[i] + 0.008;
        CHECK(level(accent, rate, gap, gap + 0.001) < 0.25 * burst);
    }
    const double tail = 0.001 * starts[3] + 0.008;
    CHECK(level(accent, rate, tail, tail + 0.001) > 0.5 * burst);

    // The accent does not move the bursts.
    const std::vector<double> soft = burstStarts(normal, rate);
    const std::vector<double> loud = burstStarts(maximum, rate);
    CHECK(soft.size() == 4 && loud.size() == 4);
    if (soft.size() != 4 || loud.size() != 4)
        return;
    for (std::size_t i = 0; i < 4; ++i) {
        CHECK_NEAR(soft[i], starts[i], 0.2);
        CHECK_NEAR(loud[i], starts[i], 0.2);
    }
}

// The reverb tail: its level against the bursts, its decay and TAIL.
void testTail(const double rate, const Ensemble& stock) {
    // The envelope of the reverb rises for about 40 ms, so the tail is not
    // a decay from the start: the level around 100 ms is above half of the
    // level around 60 ms minus the last burst. A plain check: it is audible
    // and under the bursts.
    const double burst = level(stock, rate, 0.0005, 0.0015);
    const double reverb = level(stock, rate, 0.1, 0.15);
    CHECK(reverb > 0.03 * burst && reverb < 0.5 * burst);

    // The time constant between 120 and 300 ms. A real unit measures
    // 122 ms.
    const double early = level(stock, rate, 0.12, 0.18);
    const double late = level(stock, rate, 0.24, 0.30);
    CHECK_NEAR(0.12 / std::log(early / late), 0.122, 0.025);

    HandClap::Params params;
    params.tail = 0.0f;
    const Ensemble shortTail = ensemble(rate, params, kLevelAccent, 0.5);
    params.tail = 1.0f;
    const Ensemble longTail = ensemble(rate, params, kLevelAccent, 0.5);
    const double a = level(shortTail, rate, 0.15, 0.4);
    const double b = level(stock, rate, 0.15, 0.4);
    const double c = level(longTail, rate, 0.15, 0.4);
    CHECK(a < 0.5 * b && b < 0.8 * c);
    // TAIL leaves the bursts alone.
    CHECK_NEAR(level(shortTail, rate, 0.0, 0.03),
               level(stock, rate, 0.0, 0.03),
               0.1 * level(stock, rate, 0.0, 0.03));
    CHECK(burstStarts(shortTail, rate).size() == 4);
    CHECK(burstStarts(longTail, rate).size() == 4);
}

// The band-pass: its centre at stock and with TUNE.
void testTune(const double rate, const Ensemble& stock) {
    // The bursts go through a high-pass at 1.94 kHz behind the band-pass at
    // 963 Hz, so their peak is near 1 kHz.
    const double centre = spectralPeak(stock, rate);
    CHECK(centre > 800.0 && centre < 1400.0);
    HandClap::Params params;
    params.tune = 0.0f;
    const double low =
        spectralPeak(ensemble(rate, params, kLevelAccent, 0.06), rate);
    params.tune = 1.0f;
    const double high =
        spectralPeak(ensemble(rate, params, kLevelAccent, 0.06), rate);
    CHECK(low < 0.7 * centre);
    CHECK(high > 1.4 * centre);
}

void testAccent(const double rate, const Ensemble& accent,
                const Ensemble& normal, const Ensemble& maximum) {
    const double normalPeak = normal.peaks[kHits / 2];
    const double accentPeak = accent.peaks[kHits / 2];
    const double maximumPeak = maximum.peaks[kHits / 2];
    CHECK(normalPeak < accentPeak && accentPeak < maximumPeak);
    // The contract: an accented hit peaks near 0.5. The peak of noise
    // varies from hit to hit.
    CHECK(accentPeak > 0.4 && accentPeak < 0.6);
    CHECK(accent.peaks.front() > 0.25 && accent.peaks.back() < 1.0);
    // A real unit measures 5.1 dB between the accent levels 21 and 47.
    const double step = 20.0 * std::log10(level(maximum, rate, 0.0, 0.3) /
                                          level(accent, rate, 0.0, 0.3));
    CHECK_NEAR(step, 5.1, 1.2);
}

// A change of a knob on a sounding voice comes in gradually. Two voices
// with the same noise differ only by the change.
void testSmoothing(const double rate) {
    const auto difference = [&](const HandClap::Params& changed) {
        HandClap reference;
        reference.prepare(rate);
        HandClap voice;
        voice.prepare(rate);
        reference.trigger(kLevelAccent);
        voice.trigger(kLevelAccent);
        render(reference, samples(0.05, rate));
        render(voice, samples(0.05, rate));
        voice.setParams(changed);
        const std::size_t count = samples(0.05, rate);
        const std::vector<float> a = render(reference, count);
        const std::vector<float> b = render(voice, count);
        // The largest difference in the first 0.2 ms against the largest
        // difference later.
        double first = 0.0;
        double later = 0.0;
        for (std::size_t i = 0; i < count; ++i) {
            const double d = std::abs(static_cast<double>(a[i]) - b[i]);
            if (i < samples(0.0002, rate))
                first = std::max(first, d);
            else
                later = std::max(later, d);
        }
        CHECK(later > 1e-4);
        return first / later;
    };
    HandClap::Params params;
    params.tune = 1.0f;
    CHECK(difference(params) < 0.1);
    params = HandClap::Params{};
    params.tail = 1.0f;
    CHECK(difference(params) < 0.1);
}

// The default knob positions are the stock circuit: setting them gives the
// output of a voice that never had its parameters set.
void testStock(const double rate) {
    HandClap untouched;
    untouched.prepare(rate);
    HandClap defaults;
    defaults.prepare(rate);
    defaults.setParams(HandClap::Params{});
    HandClap stock;
    stock.prepare(rate);
    HandClap::Params params;
    params.tune = 0.25f;
    params.tail = 0.75f;
    stock.setParams(params);
    params.tune = 0.5f;
    params.tail = 0.5f;
    stock.setParams(params);
    untouched.trigger(kLevelAccent);
    defaults.trigger(kLevelAccent);
    stock.trigger(kLevelAccent);
    bool same = true;
    for (std::size_t i = 0; i < samples(0.5, rate); ++i) {
        const float a = untouched.process();
        const float b = defaults.process();
        const float c = stock.process();
        same = same && a == b && a == c;
    }
    CHECK(same);
}

// Every input gives a finite and bounded output.
void testRobust(const double rate) {
    std::uint32_t state = 0x3456789u + static_cast<std::uint32_t>(rate);
    const auto random = [&]() {
        state = state * 1664525u + 1013904223u;
        return static_cast<float>(state >> 8) / 16777216.0f;
    };
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();
    const auto value = [&]() {
        const float choice = random();
        if (choice < 0.08f)
            return nan;
        if (choice < 0.12f)
            return infinity;
        if (choice < 0.16f)
            return -infinity;
        if (choice < 0.24f)
            return 40.0f * random() - 20.0f;
        return random();
    };
    HandClap clap;
    clap.prepare(rate);
    bool finite = true;
    double peak = 0.0;
    for (int round = 0; round < 400; ++round) {
        HandClap::Params params;
        params.tune = value();
        params.tail = value();
        clap.setParams(params);
        if (random() < 0.7f)
            clap.trigger(value());
        const int count = 100 + static_cast<int>(3000.0f * random());
        for (int i = 0; i < count; ++i) {
            const float sample = clap.process();
            finite = finite && std::isfinite(sample);
            peak = std::max(peak, static_cast<double>(std::abs(sample)));
        }
    }
    CHECK(finite);
    CHECK(peak > 0.5 && peak < 6.0);
}

} // namespace

int main() {
    for (const double rate : {44100.0, 96000.0}) {
        testSilence(rate);
        const Ensemble accent =
            ensemble(rate, HandClap::Params{}, kLevelAccent, 0.5);
        const Ensemble normal =
            ensemble(rate, HandClap::Params{}, kLevelNormal, 0.5);
        const Ensemble maximum =
            ensemble(rate, HandClap::Params{}, kLevelMaximum, 0.5);
        testBursts(rate, accent, normal, maximum);
        testTail(rate, accent);
        testTune(rate, accent);
        testAccent(rate, accent, normal, maximum);
        testSmoothing(rate);
        testStock(rate);
        testRobust(rate);
    }
    return test::result("hand_clap");
}
