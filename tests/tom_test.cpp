// Tests of the tom voice against the circuit analysis in
// docs/research/02-toms-rim-clap.md and the measurements in
// docs/research/06-open-source-algorithms.md.

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "check.h"
#include "tom.h"

namespace {

using nineohnine::dsp::kLevelAccent;
using nineohnine::dsp::kLevelMaximum;
using nineohnine::dsp::kLevelNormal;
using nineohnine::dsp::kTwoPi;
using nineohnine::dsp::Tom;

// The decimator of the voice delays the output by 8 host samples.
constexpr std::size_t kLatency = 8;
constexpr double kPulseSeconds = 0.002;

struct Target {
    Tom::Kind kind;
    const char* name;
    // VCO1 after the sweep at TUNE 0, 0.5 and 1, measured on a real unit.
    std::array<double, 3> measured;
    // The capacitor ratios: VCO1 / VCO2 and VCO3 / VCO2 in frequency.
    double ratio1;
    double ratio3;
    double env2Farads;
    // The gain of the DECAY envelope at DECAY 0, 0.5 and 1 from the report,
    // for a pulse of 10 V: the time of the peak and the time at -20 dB.
    std::array<double, 3> peakMs;
    std::array<double, 3> minus20Ms;
};

const std::array<Target, 3> kTargets{{
    {Tom::Kind::Low, "low", {62.5, 90.9, 123.1}, 33.0 / 22.0, 33.0 / 12.0,
     0.68e-6, {34.0, 53.0, 58.0}, {132.0, 304.0, 372.0}},
    {Tom::Kind::Mid, "mid", {78.7, 113.6, 148.4}, 27.0 / 18.0, 27.0 / 10.0,
     0.47e-6, {24.0, 37.0, 40.0}, {91.0, 210.0, 257.0}},
    {Tom::Kind::High, "high", {90.8, 133.8, 175.1}, 22.0 / 15.0, 22.0 / 8.2,
     0.47e-6, {24.0, 37.0, 40.0}, {91.0, 210.0, 257.0}},
}};

// The level that makes the accent pulse 10 V high.
const float kTenVoltLevel = static_cast<float>((10.0 - 0.68) / 3.17 / 5.0);

std::size_t samples(const double seconds, const double rate) {
    return static_cast<std::size_t>(seconds * rate + 0.5);
}

std::vector<float> render(Tom& tom, const std::size_t count) {
    std::vector<float> output(count);
    for (float& sample : output)
        sample = tom.process();
    return output;
}

std::vector<float> hit(const Tom::Kind kind, const double rate,
                       const Tom::Params& params, const float level,
                       const double seconds) {
    Tom tom(kind);
    tom.prepare(rate);
    tom.setParams(params);
    tom.trigger(level);
    return render(tom, samples(seconds, rate));
}

double peakOf(const std::vector<float>& x, const std::size_t begin = 0,
              std::size_t end = std::numeric_limits<std::size_t>::max()) {
    end = std::min(end, x.size());
    double peak = 0.0;
    for (std::size_t i = begin; i < end; ++i)
        peak = std::max(peak, static_cast<double>(std::abs(x[i])));
    return peak;
}

// The magnitude of the Hann-windowed spectrum of x[begin, end) at `hertz`.
double magnitude(const std::vector<float>& x, const std::size_t begin,
                 const std::size_t end, const double rate,
                 const double hertz) {
    const double angle = kTwoPi * hertz / rate;
    const double stepRe = std::cos(angle);
    const double stepIm = std::sin(angle);
    double re = 1.0;
    double im = 0.0;
    double sumRe = 0.0;
    double sumIm = 0.0;
    const double length = static_cast<double>(end - begin);
    for (std::size_t i = begin; i < end; ++i) {
        const double window =
            0.5 - 0.5 * std::cos(kTwoPi * static_cast<double>(i - begin) /
                                 length);
        sumRe += window * x[i] * re;
        sumIm += window * x[i] * im;
        const double next = re * stepRe - im * stepIm;
        im = re * stepIm + im * stepRe;
        re = next;
    }
    return std::hypot(sumRe, sumIm);
}

// The frequency of the strongest spectral peak between `low` and `high`.
double peakHertz(const std::vector<float>& x, const std::size_t begin,
                 const std::size_t end, const double rate, const double low,
                 const double high) {
    const int steps = 60;
    const double step = (high - low) / steps;
    int best = 0;
    std::vector<double> values(static_cast<std::size_t>(steps) + 1);
    for (int i = 0; i <= steps; ++i) {
        values[static_cast<std::size_t>(i)] =
            magnitude(x, begin, end, rate, low + i * step);
        if (values[static_cast<std::size_t>(i)] >
            values[static_cast<std::size_t>(best)])
            best = i;
    }
    if (best == 0 || best == steps)
        return low + best * step;
    const double a = values[static_cast<std::size_t>(best) - 1];
    const double b = values[static_cast<std::size_t>(best)];
    const double c = values[static_cast<std::size_t>(best) + 1];
    return low + (best + 0.5 * (a - c) / (a - 2.0 * b + c)) * step;
}

// The amplitudes of sinusoids with known frequencies in x[begin, end), by a
// least-squares fit of a constant, a cosine and a sine for each frequency.
std::array<double, 3> amplitudes(const std::vector<float>& x,
                                 const std::size_t begin,
                                 const std::size_t end, const double rate,
                                 const std::array<double, 3>& hertz) {
    constexpr std::size_t n = 7;
    double matrix[n][n + 1] = {};
    for (std::size_t i = begin; i < end; ++i) {
        double basis[n];
        basis[0] = 1.0;
        for (std::size_t k = 0; k < 3; ++k) {
            const double angle =
                kTwoPi * hertz[k] * static_cast<double>(i) / rate;
            basis[1 + 2 * k] = std::cos(angle);
            basis[2 + 2 * k] = std::sin(angle);
        }
        for (std::size_t r = 0; r < n; ++r) {
            for (std::size_t c = 0; c < n; ++c)
                matrix[r][c] += basis[r] * basis[c];
            matrix[r][n] += basis[r] * x[i];
        }
    }
    for (std::size_t column = 0; column < n; ++column) {
        std::size_t pivot = column;
        for (std::size_t r = column + 1; r < n; ++r)
            if (std::abs(matrix[r][column]) > std::abs(matrix[pivot][column]))
                pivot = r;
        for (std::size_t c = 0; c <= n; ++c)
            std::swap(matrix[column][c], matrix[pivot][c]);
        for (std::size_t r = 0; r < n; ++r) {
            if (r == column)
                continue;
            const double factor = matrix[r][column] / matrix[column][column];
            for (std::size_t c = column; c <= n; ++c)
                matrix[r][c] -= factor * matrix[column][c];
        }
    }
    std::array<double, 3> result{};
    for (std::size_t k = 0; k < 3; ++k) {
        const std::size_t c = 1 + 2 * k;
        const std::size_t d = 2 + 2 * k;
        result[k] = std::hypot(matrix[c][n] / matrix[c][c],
                               matrix[d][n] / matrix[d][d]);
    }
    return result;
}

// The frequency of a tom relative to its frequency after the sweep, by the
// report's formula: only the rising slope follows the negative supply.
double sweepRatio(const double tune, const double seconds,
                  const double timeScale) {
    const double supply = 15.0 * (10.0 + 10.0 * tune) / 88.0;
    const double negative =
        supply + 14.4 * (100.0 / 470.0 *
                             std::exp(-seconds / (0.02209 * timeScale)) +
                         100.0 / 2200.0 *
                             std::exp(-seconds / (0.22 * timeScale)));
    return 2.0 / (1.0 + supply / negative);
}

double semitones(const double ratio) { return 12.0 * std::log2(ratio); }

// The base current that the DECAY envelope gives, by the report's
// equations, in steps of 10 microseconds from the start of the trigger: C21
// charged for 2 ms, discharged through R111 + VR11 and linked through R100
// to C23, which feeds two bases through 220 k each.
std::vector<double> decayEnvelope(const double farads, const double knob,
                                  const double seconds) {
    const double step = 1e-5;
    const double discharge = 56e3 + 500e3 * knob;
    double first = 0.0;
    double second = 0.0;
    std::vector<double> gain;
    for (double t = 0.0; t < seconds; t += step) {
        if (t < kPulseSeconds)
            first = std::max(first, 9.4);
        const double base = std::max(second - 0.6, 0.0) / 220e3;
        const double link = (first - second) / 100e3;
        first -= step * (first / discharge + link) / farads;
        second += step * (link - 2.0 * base) / farads;
        gain.push_back(base);
    }
    return gain;
}

void testSilence(const double rate) {
    Tom tom(Tom::Kind::Mid);
    tom.prepare(rate);
    CHECK(peakOf(render(tom, 2000)) == 0.0);
    tom.trigger(kLevelAccent);
    CHECK(peakOf(render(tom, 2000)) > 0.1);
    tom.reset();
    CHECK(peakOf(render(tom, 2000)) == 0.0);
    // A level of zero is not a hit.
    tom.trigger(0.0f);
    CHECK(peakOf(render(tom, 2000)) == 0.0);
}

// The three oscillators without the pitch envelope: the frequency at three
// TUNE positions, the octave and the ratios.
void testPitch(const double rate, const Target& target) {
    Tom::Params params;
    params.depth = 0.0f;
    params.decay = 1.0f;
    params.tone = 0.0f;
    std::array<double, 3> vco1{};
    for (std::size_t i = 0; i < 3; ++i) {
        params.tune = 0.5f * static_cast<float>(i);
        const std::vector<float> x =
            hit(target.kind, rate, params, kLevelAccent, 0.4);
        const std::size_t begin = samples(0.05, rate);
        const std::size_t end = samples(0.35, rate);
        const double expected = target.measured[i];
        vco1[i] = peakHertz(x, begin, end, rate, 0.9 * expected,
                            1.1 * expected);
        // The measured unit does not cover an exact octave, the circuit
        // does: the ends are within 4 % of the measurement.
        CHECK_NEAR(vco1[i], expected, (i == 1 ? 0.005 : 0.04) * expected);

        const double low = vco1[i] / target.ratio1;
        const double vco2 =
            peakHertz(x, begin, end, rate, 0.94 * low, 1.06 * low);
        CHECK_NEAR(vco1[i] / vco2, target.ratio1, 0.005 * target.ratio1);

        // VCO3 is short. Its frequency comes from the first 45 ms, which
        // is too short a time for the lowest TUNE setting.
        if (i == 0)
            continue;
        const double high = low * target.ratio3;
        const double vco3 =
            peakHertz(x, samples(0.003, rate), samples(0.048, rate), rate,
                      0.9 * high, 1.1 * high);
        CHECK_NEAR(vco3 / vco2, target.ratio3, 0.02 * target.ratio3);
    }
    CHECK_NEAR(vco1[2] / vco1[0], 2.0, 0.004);
    CHECK_NEAR(vco1[1] / vco1[0], 1.5, 0.003);
}

// The frequency of VCO1 over the 40 ms that follow the trigger pulse, in
// semitones above its frequency after the sweep.
double startOffset(const double rate, const Target& target,
                   const Tom::Params& params, const float level) {
    const std::vector<float> x = hit(target.kind, rate, params, level, 0.1);
    const double settled =
        target.measured[1] * (1.0 + params.tune) / 1.5;
    const std::size_t begin = kLatency + samples(kPulseSeconds, rate);
    const double hertz = peakHertz(x, begin, begin + samples(0.04, rate),
                                   rate, 0.95 * settled, 1.9 * settled);
    return semitones(hertz / settled);
}

void testPitchEnvelope(const double rate, const Target& target) {
    // With the longest envelope time the pitch stays near its start value
    // for the length of the measurement.
    Tom::Params params;
    params.tone = 0.0f;
    params.bend = 1.0f;
    double expected = 0.0;
    for (int i = 0; i < 40; ++i)
        expected += sweepRatio(0.5, (i + 0.5) * 0.001, 4.0) / 40.0;
    const double stock = startOffset(rate, target, params, kLevelAccent);
    CHECK_NEAR(stock, semitones(expected), 0.6);
    // The report gives 6.1 semitones at the end of the pulse.
    CHECK_NEAR(semitones(sweepRatio(0.5, 0.0, 1.0)), 6.1, 0.05);
    CHECK(stock > 4.8 && stock < 6.1);

    // The accent does not change the pitch.
    CHECK_NEAR(startOffset(rate, target, params, kLevelNormal), stock, 0.25);
    CHECK_NEAR(startOffset(rate, target, params, kLevelMaximum), stock, 0.25);

    // The sweep is wider at low TUNE settings: 7.3 against 5.2 semitones.
    Tom::Params low = params;
    low.tune = 0.0f;
    Tom::Params high = params;
    high.tune = 1.0f;
    const double atLow = startOffset(rate, target, low, kLevelAccent);
    const double atHigh = startOffset(rate, target, high, kLevelAccent);
    CHECK(atLow > stock + 0.5);
    CHECK(atHigh < stock - 0.4);

    // DEPTH scales the range, and 0 removes the sweep.
    Tom::Params none = params;
    none.depth = 0.0f;
    Tom::Params twice = params;
    twice.depth = 1.0f;
    CHECK_NEAR(startOffset(rate, target, none, kLevelAccent), 0.0, 0.5);
    CHECK(startOffset(rate, target, twice, kLevelAccent) > stock + 1.5);

    // BEND scales the time: with a short time the same window is lower.
    Tom::Params fast = params;
    fast.bend = 0.0f;
    CHECK(startOffset(rate, target, fast, kLevelAccent) < stock - 2.0);
}

// The DECAY envelope, measured on VCO2, which has no other envelope: its
// course against the report's equations, with the fade-in, and the time at
// -20 dB against the report's table.
void testDecay(const double rate, const Target& target) {
    Tom::Params params;
    params.depth = 0.0f;
    params.tone = 0.0f;
    const double vco1 = target.measured[1];
    const std::array<double, 3> hertz{vco1, vco1 / target.ratio1,
                                      vco1 * target.ratio3 / target.ratio1};
    const std::size_t start = kLatency;
    const std::size_t window = samples(0.04, rate);
    const std::size_t hop = samples(0.005, rate);
    std::array<double, 3> lengths{};
    for (std::size_t i = 0; i < 3; ++i) {
        params.decay = 0.5f * static_cast<float>(i);
        const std::vector<float> x =
            hit(target.kind, rate, params, kTenVoltLevel, 0.8);
        std::vector<double> gain;
        for (std::size_t begin = start; begin + window < x.size();
             begin += hop)
            gain.push_back(
                amplitudes(x, begin, begin + window, rate, hertz)[1]);
        std::size_t peak = 0;
        for (std::size_t k = 0; k < gain.size(); ++k)
            if (gain[k] > gain[peak])
                peak = k;
        std::size_t last = peak;
        for (std::size_t k = peak; k < gain.size(); ++k)
            if (gain[k] > 0.1 * gain[peak])
                last = k;
        // The time of a window is its centre.
        const double lastMs = 5.0 * static_cast<double>(last) + 20.0;
        CHECK_NEAR(lastMs, target.minus20Ms[i], 0.08 * target.minus20Ms[i]);
        lengths[i] = lastMs;

        // The reference envelope has its peak where the report has it.
        const std::vector<double> reference =
            decayEnvelope(target.env2Farads, 0.5 * static_cast<double>(i),
                          0.8);
        std::size_t referencePeak = 0;
        for (std::size_t k = 0; k < reference.size(); ++k)
            if (reference[k] > reference[referencePeak])
                referencePeak = k;
        CHECK_NEAR(0.01 * static_cast<double>(referencePeak),
                   target.peakMs[i], 2.0);
        CHECK(reference[samples(kPulseSeconds, 1e5)] <
              0.3 * reference[referencePeak]);
        // At the shortest DECAY the envelope moves too fast for windows of
        // 40 ms.
        if (i == 0)
            continue;
        // The amplitude of VCO2 follows the mean of the reference in each
        // window, and it fades in.
        double worst = 0.0;
        for (std::size_t k = 0; k < gain.size(); ++k) {
            double mean = 0.0;
            for (std::size_t j = 0; j < 4000; ++j)
                mean += reference[500 * k + j] / 4000.0;
            worst = std::max(worst,
                             std::abs(gain[k] / gain[peak] -
                                      mean / reference[referencePeak]));
        }
        CHECK(worst < 0.15);
        CHECK(gain[0] < 0.85 * gain[peak]);

        // VCO3 has no fade-in and is over long before VCO2.
        const std::size_t pulse = samples(kPulseSeconds, rate);
        const double early = amplitudes(x, start + pulse,
                                        start + pulse + window, rate,
                                        hertz)[2];
        const double late = amplitudes(x, start + samples(0.06, rate),
                                       start + samples(0.06, rate) + window,
                                       rate, hertz)[2];
        CHECK(late < 0.4 * early);
    }
    CHECK(lengths[0] < lengths[1] && lengths[1] < lengths[2]);
}

void testAccent(const double rate, const Target& target) {
    const Tom::Params params;
    const double normal =
        peakOf(hit(target.kind, rate, params, kLevelNormal, 0.5));
    const double accent =
        peakOf(hit(target.kind, rate, params, kLevelAccent, 0.5));
    const double maximum =
        peakOf(hit(target.kind, rate, params, kLevelMaximum, 0.5));
    CHECK(normal < accent && accent < maximum);
    // The contract: an accented hit peaks near 0.5.
    CHECK(accent > 0.35 && accent < 0.65);
    // The service notes show 2 to 2.5 times between the two levels. The
    // envelope voltages give 2.4.
    CHECK(accent / normal > 1.9 && accent / normal < 3.0);
}

// The energy of the second difference, which holds the high frequencies.
double roughness(const std::vector<float>& x, const std::size_t begin,
                 const std::size_t end) {
    double sum = 0.0;
    for (std::size_t i = begin + 2; i < end; ++i) {
        const double d = x[i] - 2.0 * x[i - 1] + x[i - 2];
        sum += d * d;
    }
    return sum;
}

void testNoise(const double rate, const Target& target) {
    // The noise sits on VCO3 and is over with its envelope.
    const std::size_t begin = kLatency + samples(0.004, rate);
    const std::size_t end = begin + samples(0.03, rate);
    std::array<double, 3> rough{};
    for (std::size_t i = 0; i < 3; ++i) {
        Tom::Params params;
        params.tone = 0.5f * static_cast<float>(i);
        rough[i] = roughness(
            hit(target.kind, rate, params, kLevelAccent, 0.1), begin, end);
    }
    CHECK(rough[0] < rough[1] && rough[1] < rough[2]);
    CHECK(rough[2] > 2.0 * rough[0]);
}

// The trigger pulse holds the oscillators, and they start in the same phase
// on every hit.
void testRestart(const double rate, const Target& target) {
    Tom tom(target.kind);
    tom.prepare(rate);
    Tom::Params params;
    params.tone = 0.0f;
    tom.setParams(params);
    tom.trigger(kLevelAccent);
    const std::vector<float> first = render(tom, samples(5.0, rate));
    tom.trigger(kLevelAccent);
    const std::vector<float> second = render(tom, samples(0.3, rate));
    const double peak = peakOf(first);
    double difference = 0.0;
    for (std::size_t i = 0; i < second.size(); ++i)
        difference = std::max(
            difference, static_cast<double>(std::abs(first[i] - second[i])));
    CHECK(difference < 1e-4 * peak);

    // While the pulse is high, the output does not move.
    const auto flat = [&](const std::vector<float>& x,
                          const std::size_t origin) {
        double step = 0.0;
        for (std::size_t i = origin + samples(0.0006, rate);
             i < origin + samples(0.0016, rate); ++i)
            step = std::max(step,
                            static_cast<double>(std::abs(x[i] - x[i - 1])));
        return step;
    };
    CHECK(flat(first, kLatency) < 0.01 * peak);

    // A hit on a sounding voice restarts the oscillators too.
    tom.trigger(kLevelAccent);
    render(tom, samples(0.0437, rate));
    tom.trigger(kLevelAccent);
    const std::vector<float> again = render(tom, samples(0.1, rate));
    CHECK(flat(again, kLatency) < 0.01 * peak);
    // After the pulse the wave is the wave of a first hit. The envelopes
    // differ, so the levels do not.
    const std::size_t begin = kLatency + samples(0.0025, rate);
    const std::size_t end = begin + samples(0.02, rate);
    double product = 0.0;
    double power1 = 0.0;
    double power2 = 0.0;
    for (std::size_t i = begin; i < end; ++i) {
        product += static_cast<double>(first[i]) * again[i];
        power1 += static_cast<double>(first[i]) * first[i];
        power2 += static_cast<double>(again[i]) * again[i];
    }
    CHECK(product / std::sqrt(power1 * power2) > 0.9);
}

// A change of a knob on a sounding voice does not make a step in the output.
void testSmoothing(const double rate, const Target& target) {
    const std::size_t before = samples(0.1, rate);
    const std::size_t after = samples(0.05, rate);
    const auto largestStep = [&](const Tom::Params& changed) {
        Tom tom(target.kind);
        tom.prepare(rate);
        tom.trigger(kLevelAccent);
        render(tom, before);
        tom.setParams(changed);
        const std::vector<float> x = render(tom, after);
        double step = 0.0;
        for (std::size_t i = 1; i < x.size(); ++i)
            step = std::max(step,
                            static_cast<double>(std::abs(x[i] - x[i - 1])));
        return step;
    };
    const double reference = largestStep(Tom::Params{});
    Tom::Params params;
    params.tune = 1.0f;
    CHECK(largestStep(params) < 3.0 * reference);
    params = Tom::Params{};
    params.decay = 0.0f;
    CHECK(largestStep(params) < 1.5 * reference);
    params = Tom::Params{};
    params.depth = 1.0f;
    params.bend = 1.0f;
    CHECK(largestStep(params) < 3.0 * reference);
    params = Tom::Params{};
    params.tone = 1.0f;
    CHECK(largestStep(params) < 2.0 * reference);
}

// The default knob positions are the stock circuit: setting them gives the
// output of a voice that never had its parameters set.
void testStock(const double rate, const Target& target) {
    Tom untouched(target.kind);
    untouched.prepare(rate);
    Tom defaults(target.kind);
    defaults.prepare(rate);
    defaults.setParams(Tom::Params{});
    Tom stock(target.kind);
    stock.prepare(rate);
    Tom::Params params;
    params.tune = 0.25f;
    stock.setParams(params);
    params.tune = 0.5f;
    params.decay = 0.5f;
    params.depth = 0.5f;
    params.bend = 0.5f;
    params.tone = 0.5f;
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
void testRobust(const double rate, const Target& target) {
    std::uint32_t state = 0x1234567u + static_cast<std::uint32_t>(rate);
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
    Tom tom(target.kind);
    tom.prepare(rate);
    bool finite = true;
    double peak = 0.0;
    for (int round = 0; round < 300; ++round) {
        Tom::Params params;
        params.tune = value();
        params.decay = value();
        params.depth = value();
        params.bend = value();
        params.tone = value();
        tom.setParams(params);
        if (random() < 0.7f)
            tom.trigger(value());
        const int count = 200 + static_cast<int>(3000.0f * random());
        for (int i = 0; i < count; ++i) {
            const float sample = tom.process();
            finite = finite && std::isfinite(sample);
            peak = std::max(peak, static_cast<double>(std::abs(sample)));
        }
    }
    CHECK(finite);
    CHECK(peak > 0.5 && peak < 4.0);
}

} // namespace

int main() {
    for (const double rate : {44100.0, 96000.0}) {
        testSilence(rate);
        for (const Target& target : kTargets) {
            testPitch(rate, target);
            testPitchEnvelope(rate, target);
            testDecay(rate, target);
            testAccent(rate, target);
            testNoise(rate, target);
            testRestart(rate, target);
            testSmoothing(rate, target);
            testStock(rate, target);
            testRobust(rate, target);
        }
    }
    return test::result("tom");
}
