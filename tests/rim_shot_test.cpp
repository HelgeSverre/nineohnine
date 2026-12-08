// Tests of the rim shot voice against the circuit analysis in
// docs/research/02-toms-rim-clap.md and the measurements in
// docs/research/06-open-source-algorithms.md.

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "check.h"
#include "rim_shot.h"

namespace {

using nineohnine::dsp::kLevelAccent;
using nineohnine::dsp::kLevelMaximum;
using nineohnine::dsp::kLevelNormal;
using nineohnine::dsp::kTwoPi;
using nineohnine::dsp::RimShot;

// The three resonators as a real unit measures: F2, F1 and F3.
constexpr std::array<double, 3> kResonatorHertz{222.0, 481.0, 1019.0};

std::size_t samples(const double seconds, const double rate) {
    return static_cast<std::size_t>(seconds * rate + 0.5);
}

std::vector<float> render(RimShot& rim, const std::size_t count) {
    std::vector<float> output(count);
    for (float& sample : output)
        sample = rim.process();
    return output;
}

std::vector<float> hit(const double rate, const RimShot::Params& params,
                       const float level, const double seconds) {
    RimShot rim;
    rim.prepare(rate);
    rim.setParams(params);
    rim.trigger(level);
    return render(rim, samples(seconds, rate));
}

double peakOf(const std::vector<float>& x) {
    double peak = 0.0;
    for (const float sample : x)
        peak = std::max(peak, static_cast<double>(std::abs(sample)));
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
    const int steps = 80;
    double best = low;
    double bestValue = 0.0;
    for (int i = 0; i <= steps; ++i) {
        const double hertz = low + (high - low) * i / steps;
        const double value = magnitude(x, begin, end, rate, hertz);
        if (value > bestValue) {
            bestValue = value;
            best = hertz;
        }
    }
    return best;
}

// The last time, in milliseconds, at which the peak level over 2 ms is
// above `fraction` of the highest peak.
double lengthMs(const std::vector<float>& x, const double rate,
                const double fraction) {
    const double peak = peakOf(x);
    const std::size_t window = samples(0.002, rate);
    double last = 0.0;
    for (std::size_t begin = 0; begin + window < x.size();
         begin += window / 4) {
        double level = 0.0;
        for (std::size_t i = begin; i < begin + window; ++i)
            level = std::max(level, static_cast<double>(std::abs(x[i])));
        if (level > fraction * peak)
            last = 1000.0 * static_cast<double>(begin + window / 2) / rate;
    }
    return last;
}

void testSilence(const double rate) {
    RimShot rim;
    rim.prepare(rate);
    CHECK(peakOf(render(rim, 2000)) == 0.0);
    rim.trigger(kLevelAccent);
    CHECK(peakOf(render(rim, 2000)) > 0.1);
    rim.reset();
    CHECK(peakOf(render(rim, 2000)) == 0.0);
    // A level of zero is not a hit.
    rim.trigger(0.0f);
    CHECK(peakOf(render(rim, 2000)) == 0.0);
    // The voice ends by itself.
    rim.trigger(kLevelMaximum);
    render(rim, samples(1.5, rate));
    CHECK(peakOf(render(rim, 2000)) == 0.0);
}

// The spectrum has a peak at each of the three resonators.
void testResonators(const double rate) {
    const std::vector<float> x =
        hit(rate, RimShot::Params{}, kLevelAccent, 0.2);
    const std::size_t end = samples(0.1, rate);
    for (const double target : kResonatorHertz) {
        const double hertz =
            peakHertz(x, 0, end, rate, 0.92 * target, 1.08 * target);
        CHECK_NEAR(hertz, target, 0.025 * target);
        const double level = magnitude(x, 0, end, rate, hertz);
        CHECK(level > 2.0 * magnitude(x, 0, end, rate, 0.85 * target));
        CHECK(level > 2.0 * magnitude(x, 0, end, rate, 1.15 * target));
    }
    // The lowest resonator is the strongest, as on the measured unit.
    CHECK(magnitude(x, 0, end, rate, 222.0) >
          magnitude(x, 0, end, rate, 481.0));
    CHECK(magnitude(x, 0, end, rate, 222.0) >
          magnitude(x, 0, end, rate, 1019.0));

    // Once the diodes have let go, the lowest resonator rings alone. Its
    // ring time is R1 C = 8.78 ms, under the VCA envelope of 47 ms.
    const std::size_t span = samples(0.02, rate);
    const std::size_t begin = samples(0.04, rate);
    const double ratio =
        magnitude(x, begin + span, begin + 2 * span, rate, 222.0) /
        magnitude(x, begin, begin + span, rate, 222.0);
    const double expected = std::exp(-0.02 / 0.00878 - 0.02 / 0.047);
    CHECK_NEAR(ratio, expected, 0.25 * expected);
}

// TUNE moves the resonators one octave down and up.
void testTune(const double rate) {
    RimShot::Params params;
    params.tune = 0.0f;
    const std::vector<float> low = hit(rate, params, kLevelAccent, 0.2);
    params.tune = 1.0f;
    const std::vector<float> high = hit(rate, params, kLevelAccent, 0.2);
    const std::size_t end = samples(0.1, rate);
    for (const double target : kResonatorHertz) {
        const double down = 0.5 * target;
        const double up = 2.0 * target;
        CHECK_NEAR(peakHertz(low, 0, end, rate, 0.92 * down, 1.08 * down),
                   down, 0.03 * down);
        CHECK_NEAR(peakHertz(high, 0, end, rate, 0.92 * up, 1.08 * up), up,
                   0.03 * up);
    }
}

// The length of the sound. A real unit is at -6, -20 and -40 dB after 9.7,
// 21.5 and 85 ms. The circuit model has no part that rings as long as the
// last figure: it reaches -40 dB after about 43 ms.
void testLength(const double rate) {
    const std::vector<float> x =
        hit(rate, RimShot::Params{}, kLevelAccent, 0.5);
    const double minus6 = lengthMs(x, rate, 0.5);
    const double minus20 = lengthMs(x, rate, 0.1);
    const double minus40 = lengthMs(x, rate, 0.01);
    CHECK_NEAR(minus6, 9.7, 5.0);
    CHECK_NEAR(minus20, 21.5, 5.0);
    CHECK(minus40 > 35.0 && minus40 < 85.0);

    // DECAY orders the length.
    std::array<double, 3> lengths{};
    for (std::size_t i = 0; i < 3; ++i) {
        RimShot::Params params;
        params.decay = 0.5f * static_cast<float>(i);
        lengths[i] =
            lengthMs(hit(rate, params, kLevelAccent, 1.0), rate, 0.1);
    }
    CHECK(lengths[0] < 0.7 * lengths[1]);
    CHECK(lengths[1] < 0.7 * lengths[2]);
    CHECK_NEAR(lengths[1], minus20, 0.01);
}

// The accent sets the level and nothing else.
void testAccent(const double rate) {
    const RimShot::Params params;
    const std::vector<float> normal = hit(rate, params, kLevelNormal, 0.2);
    const std::vector<float> accent = hit(rate, params, kLevelAccent, 0.2);
    const std::vector<float> maximum = hit(rate, params, kLevelMaximum, 0.2);
    const double normalPeak = peakOf(normal);
    const double accentPeak = peakOf(accent);
    CHECK(normalPeak < accentPeak && accentPeak < peakOf(maximum));
    // The contract: an accented hit peaks near 0.5.
    CHECK(accentPeak > 0.4 && accentPeak < 0.6);
    // The envelope starts at 0.85 * 3.13 * the accent voltage, and the
    // gain is what is above 0.6 V.
    const double expected = (0.85 * 3.13 * 5.0 * kLevelAccent - 0.6) /
                            (0.85 * 3.13 * 5.0 * kLevelNormal - 0.6);
    CHECK_NEAR(accentPeak / normalPeak, expected, 0.01 * expected);
    double difference = 0.0;
    for (std::size_t i = 0; i < normal.size(); ++i)
        difference = std::max(
            difference,
            std::abs(normal[i] / normalPeak - accent[i] / accentPeak));
    CHECK(difference < 1e-3);

    // The envelope capacitor keeps its charge: a normal hit soon after an
    // accented one is as loud as the charge that is left.
    RimShot rim;
    rim.prepare(rate);
    rim.trigger(kLevelMaximum);
    render(rim, samples(0.02, rate));
    rim.trigger(kLevelNormal);
    CHECK(peakOf(render(rim, samples(0.2, rate))) > 2.0 * normalPeak);
    // Later the charge is gone.
    render(rim, samples(2.0, rate));
    rim.trigger(kLevelNormal);
    CHECK_NEAR(peakOf(render(rim, samples(0.2, rate))), normalPeak,
               0.01 * normalPeak);
}

// A change of a knob on a sounding voice does not make a step in the output.
void testSmoothing(const double rate) {
    const std::size_t before = samples(0.012, rate);
    const std::size_t after = samples(0.03, rate);
    const auto largestStep = [&](const RimShot::Params& changed) {
        RimShot rim;
        rim.prepare(rate);
        rim.trigger(kLevelAccent);
        render(rim, before);
        rim.setParams(changed);
        const std::vector<float> x = render(rim, after);
        double step = 0.0;
        for (std::size_t i = 1; i < x.size(); ++i)
            step = std::max(step,
                            static_cast<double>(std::abs(x[i] - x[i - 1])));
        return step;
    };
    const double reference = largestStep(RimShot::Params{});
    RimShot::Params params;
    params.tune = 1.0f;
    CHECK(largestStep(params) < 3.0 * reference);
    params = RimShot::Params{};
    params.decay = 0.0f;
    CHECK(largestStep(params) < 2.0 * reference);
    params.decay = 1.0f;
    CHECK(largestStep(params) < 2.0 * reference);
}

// The default knob positions are the stock circuit: setting them gives the
// output of a voice that never had its parameters set.
void testStock(const double rate) {
    RimShot untouched;
    untouched.prepare(rate);
    RimShot defaults;
    defaults.prepare(rate);
    defaults.setParams(RimShot::Params{});
    RimShot stock;
    stock.prepare(rate);
    RimShot::Params params;
    params.tune = 0.25f;
    params.decay = 0.75f;
    stock.setParams(params);
    params.tune = 0.5f;
    params.decay = 0.5f;
    stock.setParams(params);
    untouched.trigger(kLevelAccent);
    defaults.trigger(kLevelAccent);
    stock.trigger(kLevelAccent);
    bool same = true;
    for (std::size_t i = 0; i < samples(0.3, rate); ++i) {
        const float a = untouched.process();
        const float b = defaults.process();
        const float c = stock.process();
        same = same && a == b && a == c;
    }
    CHECK(same);
}

// Every input gives a finite and bounded output.
void testRobust(const double rate) {
    std::uint32_t state = 0x2345678u + static_cast<std::uint32_t>(rate);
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
    RimShot rim;
    rim.prepare(rate);
    bool finite = true;
    double peak = 0.0;
    for (int round = 0; round < 400; ++round) {
        RimShot::Params params;
        params.tune = value();
        params.decay = value();
        rim.setParams(params);
        if (random() < 0.7f)
            rim.trigger(value());
        const int count = 100 + static_cast<int>(3000.0f * random());
        for (int i = 0; i < count; ++i) {
            const float sample = rim.process();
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
        testResonators(rate);
        testTune(rate);
        testLength(rate);
        testAccent(rate);
        testSmoothing(rate);
        testStock(rate);
        testRobust(rate);
    }
    return test::result("rim_shot");
}
