// Tests of the bass drum against the targets of
// docs/research/01-bass-snare.md: pitch, sweep, envelope, accent, click.

#include "bass_drum.h"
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

using nineohnine::dsp::BassDrum;
using nineohnine::dsp::kLevelAccent;
using nineohnine::dsp::kLevelMaximum;
using nineohnine::dsp::kLevelNormal;

// The delay of the decimator in host samples.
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
                          const BassDrum::Params& params, const float level,
                          const double seconds) {
    BassDrum drum;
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

// A low-pass at about 1 kHz without delay: one pole forward, one pole
// backward. It takes the click and the noise off the body.
std::vector<double> smooth(const std::vector<float>& in,
                           const double sampleRate) {
    const double k = 1.0 - std::exp(-2.0 * 3.141592653589793 * 1000.0 /
                                    sampleRate);
    std::vector<double> out(in.size());
    double state = 0.0;
    for (std::size_t i = 0; i < in.size(); ++i) {
        state += k * (static_cast<double>(in[i]) - state);
        out[i] = state;
    }
    state = 0.0;
    for (std::size_t i = in.size(); i-- > 0;) {
        state += k * (out[i] - state);
        out[i] = state;
    }
    return out;
}

// The times in seconds, after the trigger, at which the smoothed body goes
// from positive to negative. The body starts in that direction.
std::vector<double> fallingCrossings(const std::vector<float>& in,
                                     const double sampleRate,
                                     const double from) {
    const std::vector<double> body = smooth(in, sampleRate);
    std::vector<double> times;
    for (std::size_t i = at(from, sampleRate); i < body.size(); ++i) {
        if (body[i - 1] > 0.0 && body[i] <= 0.0) {
            const double fraction = body[i - 1] / (body[i - 1] - body[i]);
            times.push_back((static_cast<double>(i - 1) + fraction - kLatency) /
                            sampleRate);
        }
    }
    return times;
}

// The mean frequency between `from` and `to` seconds, from the crossings.
double pitchBetween(const std::vector<float>& in, const double sampleRate,
                    const double from, const double to) {
    const std::vector<double> times = fallingCrossings(in, sampleRate, from);
    std::size_t last = 0;
    while (last + 1 < times.size() && times[last + 1] < to)
        ++last;
    if (last == 0)
        return 0.0;
    return static_cast<double>(last) / (times[last] - times[0]);
}

// The time constant of the sweep in seconds: the slope of the logarithm
// of the frequency above the rest pitch, over the cycles in which it is
// more than 8 Hz above.
double sweepTime(const std::vector<float>& in, const double sampleRate,
                 const double rest) {
    const std::vector<double> times = fallingCrossings(in, sampleRate, 0.0021);
    double sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
    int count = 0;
    for (std::size_t i = 1; i < times.size(); ++i) {
        const double excess = 1.0 / (times[i] - times[i - 1]) - rest;
        if (excess < 8.0)
            break;
        const double x = 0.5 * (times[i] + times[i - 1]);
        const double y = std::log(excess);
        sx += x;
        sy += y;
        sxx += x * x;
        sxy += x * y;
        ++count;
    }
    if (count < 2)
        return 0.0;
    const double slope = (count * sxy - sx * sy) / (count * sxx - sx * sx);
    return -1.0 / slope;
}

// The cycles that the body ran by the time of its 12th crossing, beyond
// the cycles that the rest pitch alone would have given. It is the height
// of the sweep times its time constant.
double excessCycles(const std::vector<float>& in, const double sampleRate,
                    const double rest) {
    const std::vector<double> times = fallingCrossings(in, sampleRate, 0.0021);
    if (times.size() < 12)
        return 0.0;
    return 12.0 - rest * (times[11] - 0.002);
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

// The time in seconds after which the level of the body stays more than
// `drop` dB below its highest level. The level is half the swing within
// one cycle of the rest pitch.
double timeToFall(const std::vector<float>& in, const double sampleRate,
                  const double drop) {
    const std::size_t window = static_cast<std::size_t>(sampleRate / 49.4);
    const std::size_t hop = 16;
    std::vector<double> level;
    for (std::size_t i = 0; i + window < in.size(); i += hop) {
        const auto [low, high] =
            std::minmax_element(in.begin() + static_cast<std::ptrdiff_t>(i),
                                in.begin() +
                                    static_cast<std::ptrdiff_t>(i + window));
        level.push_back(0.5 * (static_cast<double>(*high) -
                               static_cast<double>(*low)));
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

// The second difference: it keeps the click and drops the body.
std::vector<double> secondDifference(const std::vector<float>& in) {
    std::vector<double> out(in.size(), 0.0);
    for (std::size_t i = 2; i < in.size(); ++i)
        out[i] = static_cast<double>(in[i]) -
                 2.0 * static_cast<double>(in[i - 1]) +
                 static_cast<double>(in[i - 2]);
    return out;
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
    BassDrum drum;
    drum.prepare(sampleRate);
    bool silent = true;
    for (int i = 0; i < 4000; ++i)
        silent = silent && drum.process() == 0.0f;
    CHECK(silent);

    // A hit ends in exact silence, and reset() gives it at once.
    drum.trigger(kLevelAccent);
    for (int i = 0; i < static_cast<int>(12.0 * sampleRate); ++i)
        drum.process();
    silent = true;
    for (int i = 0; i < 1000; ++i)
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
}

void testPitch(const double sampleRate) {
    BassDrum::Params params;
    params.decay = 1.0f;
    params.attack = 0.0f;

    // The rest pitch measured on real units: 49.2 to 49.5 Hz.
    const std::vector<float> centre =
        render(sampleRate, params, kLevelAccent, 0.5);
    const double rest = pitchBetween(centre, sampleRate, 0.15, 0.40);
    CHECK_NEAR(rest, 49.4, 0.4);

    // TUNE sets the time of the sweep and leaves the rest pitch alone.
    params.tune = 0.0f;
    const std::vector<float> shortSweep =
        render(sampleRate, params, kLevelAccent, 0.5);
    params.tune = 1.0f;
    const std::vector<float> longSweep =
        render(sampleRate, params, kLevelAccent, 0.5);
    CHECK_NEAR(pitchBetween(shortSweep, sampleRate, 0.15, 0.40), rest, 0.2);
    CHECK_NEAR(pitchBetween(longSweep, sampleRate, 0.20, 0.40), rest, 0.2);

    // The measured time constants are 7.6, 11.8 and 29.1 ms.
    CHECK_NEAR(sweepTime(centre, sampleRate, rest), 0.0118, 0.0015);
    CHECK_NEAR(sweepTime(longSweep, sampleRate, rest), 0.0291, 0.0025);
    const double shortCycles = excessCycles(shortSweep, sampleRate, rest);
    const double centreCycles = excessCycles(centre, sampleRate, rest);
    const double longCycles = excessCycles(longSweep, sampleRate, rest);
    CHECK(shortCycles < centreCycles);
    CHECK(centreCycles < longCycles);
    // Height times time constant: about 225 Hz times 7.6 and 29.1 ms.
    CHECK_NEAR(shortCycles, 225.0 * 0.0076, 0.4);
    CHECK_NEAR(longCycles, 225.0 * 0.0291, 1.0);

    // The sweep starts near 270 Hz. The body starts 2 ms after the
    // trigger; with the longest sweep its first cycle is close to the
    // start pitch.
    const std::vector<double> crossings =
        fallingCrossings(longSweep, sampleRate, 0.0025);
    CHECK(!crossings.empty());
    if (!crossings.empty())
        CHECK_NEAR(1.0 / (crossings[0] - 0.002), 270.0, 15.0);

    // The first cycle after it, measured on a real unit at TUNE 50 and
    // 100 %: 191 and 239 Hz.
    const std::vector<double> centreCrossings =
        fallingCrossings(centre, sampleRate, 0.0025);
    CHECK(crossings.size() > 1 && centreCrossings.size() > 1);
    if (crossings.size() > 1 && centreCrossings.size() > 1) {
        CHECK_NEAR(1.0 / (crossings[1] - crossings[0]), 239.0, 12.0);
        CHECK_NEAR(1.0 / (centreCrossings[1] - centreCrossings[0]), 191.0,
                   19.0);
    }

    // The accent does not change the pitch envelope.
    const std::vector<float> normal =
        render(sampleRate, params, kLevelNormal, 0.5);
    const std::vector<double> normalCrossings =
        fallingCrossings(normal, sampleRate, 0.0025);
    CHECK(normalCrossings.size() > 5 && crossings.size() > 5);
    if (normalCrossings.size() > 5 && crossings.size() > 5) {
        CHECK_NEAR(1.0 / (normalCrossings[5] - normalCrossings[0]),
                   1.0 / (crossings[5] - crossings[0]), 0.5);
    }
}

void testExtendedPitch(const double sampleRate) {
    BassDrum::Params params;
    params.decay = 1.0f;
    params.attack = 0.0f;
    params.pitch = 1.0f;
    CHECK_NEAR(pitchBetween(render(sampleRate, params, kLevelAccent, 0.5),
                            sampleRate, 0.15, 0.40),
               98.8, 0.8);
    params.pitch = 0.0f;
    CHECK_NEAR(pitchBetween(render(sampleRate, params, kLevelAccent, 0.6),
                            sampleRate, 0.15, 0.50),
               24.7, 0.4);

    // Depth 0 removes the sweep: the first cycle is at the rest pitch.
    params.pitch = 0.5f;
    params.depth = 0.0f;
    const std::vector<double> crossings = fallingCrossings(
        render(sampleRate, params, kLevelAccent, 0.2), sampleRate, 0.0025);
    CHECK(!crossings.empty());
    if (!crossings.empty())
        CHECK_NEAR(1.0 / (crossings[0] - 0.002), 49.4, 2.0);
}

void testDecay(const double sampleRate) {
    // The times to -20 dB measured on a real unit at ATTACK 0.
    const double targets[5] = {0.106, 0.152, 0.174, 0.213, 0.289};
    double last = 0.0;
    double lastEnd = 0.0;
    for (int i = 0; i < 5; ++i) {
        BassDrum::Params params;
        params.attack = 0.0f;
        params.decay = 0.25f * static_cast<float>(i);
        const std::vector<float> out =
            render(sampleRate, params, kLevelAccent, 1.5);
        const double time = timeToFall(out, sampleRate, 20.0);
        const double end = timeToFall(out, sampleRate, 40.0);
        CHECK(time > last);
        CHECK(end > lastEnd);
        CHECK_NEAR(time, targets[i], 0.1 * targets[i]);
        // The transistor shuts below 0.55 V: the last 20 dB go faster
        // than the first.
        CHECK(end - time < time);
        last = time;
        lastEnd = end;
    }

    // The level holds before it decays: at 50 ms it is still within 1 dB
    // of the level at 25 ms, whatever DECAY says.
    BassDrum::Params params;
    params.attack = 0.0f;
    params.decay = 0.0f;
    params.tune = 0.0f;
    const std::vector<float> out =
        render(sampleRate, params, kLevelAccent, 0.3);
    const double early = rms(out, sampleRate, 0.020, 0.040);
    const double late = rms(out, sampleRate, 0.040, 0.060);
    CHECK_NEAR(decibels(late / early), 0.0, 1.0);
}

void testAccent(const double sampleRate) {
    const BassDrum::Params params;
    const std::vector<float> normal =
        render(sampleRate, params, kLevelNormal, 0.5);
    const std::vector<float> accent =
        render(sampleRate, params, kLevelAccent, 0.5);
    const std::vector<float> maximum =
        render(sampleRate, params, kLevelMaximum, 0.5);
    const std::vector<float> full = render(sampleRate, params, 1.0f, 0.5);
    const std::vector<float> none = render(sampleRate, params, 0.0f, 0.5);

    const double normalLevel = rms(normal, sampleRate, 0.0, 0.05);
    const double accentLevel = rms(accent, sampleRate, 0.0, 0.05);
    const double maximumLevel = rms(maximum, sampleRate, 0.0, 0.05);
    CHECK(normalLevel < accentLevel);
    CHECK(accentLevel < maximumLevel);
    CHECK(maximumLevel < rms(full, sampleRate, 0.0, 0.05));
    CHECK(peak(none) == 0.0);

    // Codes 10 to 21: the base current of the VCA grows by 8.1 dB.
    CHECK_NEAR(decibels(accentLevel / normalLevel), 8.1, 1.0);
    // Codes 21 to 47: measured +6.7 dB.
    CHECK_NEAR(decibels(maximumLevel / accentLevel), 6.7, 0.7);

    // The output scale of the voice contract.
    CHECK_NEAR(peak(accent), 0.5, 0.08);
    CHECK(peak(full) < 2.0);
}

// The RMS of the second difference between `from` and `to` seconds, and
// the place of its largest value.
double clickLevel(const std::vector<float>& in, const double sampleRate,
                  const double from, const double to,
                  double* const where = nullptr) {
    const std::vector<double> edges = secondDifference(in);
    double most = 0.0;
    double sum = 0.0;
    for (std::size_t i = at(from, sampleRate); i < at(to, sampleRate); ++i) {
        sum += edges[i] * edges[i];
        if (std::abs(edges[i]) > most) {
            most = std::abs(edges[i]);
            if (where != nullptr)
                *where = (static_cast<double>(i) - kLatency) / sampleRate;
        }
    }
    return std::sqrt(sum);
}

void testAttack(const double sampleRate) {
    BassDrum::Params params;
    double levels[3] = {};
    for (int i = 0; i < 3; ++i) {
        params.attack = 0.5f * static_cast<float>(i);
        const std::vector<float> out =
            render(sampleRate, params, kLevelAccent, 0.05);
        double where = 0.0;
        levels[i] = clickLevel(out, sampleRate, 0.0, 0.008, &where);
        // The click comes with the edge at the end of the trigger pulse,
        // 2.3 ms after the trigger.
        CHECK(where > 0.0022 && where < 0.0030);
    }
    CHECK(levels[0] < levels[1]);
    CHECK(levels[1] < levels[2]);
    // The ATTACK network spans 7.4 dB; a real unit measures 7.9 dB. The
    // click never goes away.
    CHECK_NEAR(decibels(levels[2] / levels[0]), 7.9, 1.0);
    CHECK(levels[0] > 0.0);

    // The click follows the accent.
    params.attack = 0.5f;
    const double soft =
        clickLevel(render(sampleRate, params, kLevelNormal, 0.05),
                   sampleRate, 0.0, 0.008);
    CHECK(soft < levels[1]);

    // The noise starts with the trigger, before the body.
    const std::vector<float> out =
        render(sampleRate, params, kLevelAccent, 0.05);
    CHECK(rms(out, sampleRate, 0.0003, 0.0019) > 0.0);
}

void testRetrigger(const double sampleRate) {
    BassDrum drum;
    drum.prepare(sampleRate);
    drum.setParams({});
    drum.trigger(kLevelAccent);
    std::vector<float> out;
    const std::size_t again = static_cast<std::size_t>(0.0229 * sampleRate);
    for (std::size_t i = 0; i < again; ++i)
        out.push_back(drum.process());
    // The body is near a peak here.
    CHECK(std::abs(out.back()) > 0.2f);
    drum.trigger(kLevelAccent);
    for (int i = 0; i < static_cast<int>(0.05 * sampleRate); ++i)
        out.push_back(drum.process());

    // The oscillator resets: 2 ms after the second trigger the body
    // leaves zero in the same direction as on the first hit.
    const std::vector<double> body = smooth(out, sampleRate);
    const std::size_t start = again + at(0.002, sampleRate);
    CHECK(std::abs(body[start]) < 0.12);
    CHECK(body[start + static_cast<std::size_t>(0.0012 * sampleRate)] < -0.2);

    // The integrator empties through 2.2k: 73 us. The step of that reset
    // is no larger than the click of the hit itself.
    const double firstHit = largestStep(out, 0, again);
    const double second = largestStep(out, again, out.size());
    CHECK(second < 1.5 * firstHit);
}

void testSmoothChanges(const double sampleRate) {
    BassDrum drum;
    drum.prepare(sampleRate);
    BassDrum::Params params;
    params.attack = 0.0f;
    drum.setParams(params);
    drum.trigger(kLevelAccent);
    std::vector<float> out;
    const std::size_t change = static_cast<std::size_t>(0.030 * sampleRate);
    for (std::size_t i = 0; i < change; ++i)
        out.push_back(drum.process());
    params.attack = 1.0f;
    params.pitch = 0.7f;
    params.depth = 1.0f;
    params.drive = 0.6f;
    params.tune = 1.0f;
    params.decay = 1.0f;
    drum.setParams(params);
    for (int i = 0; i < static_cast<int>(0.03 * sampleRate); ++i)
        out.push_back(drum.process());

    // The body moves by less than this per sample before the change. A
    // jump of the drive alone would be ten times larger.
    const double before = largestStep(out, change - 200, change);
    const double after = largestStep(out, change, change + 40);
    CHECK(after < 4.0 * before + 0.004);
}

void testRobustness(const double sampleRate) {
    std::uint32_t seed = 0x12345u;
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

    BassDrum drum;
    drum.prepare(sampleRate);
    bool finite = true;
    double most = 0.0;
    for (int round = 0; round < 300; ++round) {
        BassDrum::Params params;
        params.tune = value();
        params.attack = value();
        params.decay = value();
        params.pitch = value();
        params.depth = value();
        params.drive = value();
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
        BassDrum odd;
        odd.prepare(rate);
        odd.trigger(1.0f);
        bool ok = true;
        for (int i = 0; i < 5000; ++i)
            ok = ok && std::isfinite(odd.process());
        CHECK(ok);
    }
}

void testNoAllocation(const double sampleRate) {
    BassDrum drum;
    drum.prepare(sampleRate);
    const long before = allocations;
    BassDrum::Params params;
    for (int round = 0; round < 20; ++round) {
        params.tune = 0.05f * static_cast<float>(round);
        params.drive = 0.05f * static_cast<float>(round);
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
        render(sampleRate, BassDrum::Params{}, kLevelAccent, 0.4);

    // The stock positions, written out.
    BassDrum::Params stock;
    stock.tune = 0.5f;
    stock.attack = 0.5f;
    stock.decay = 0.5f;
    stock.pitch = 0.5f;
    stock.depth = 0.5f;
    stock.drive = 0.0f;
    const std::vector<float> same =
        render(sampleRate, stock, kLevelAccent, 0.4);
    CHECK(std::memcmp(reference.data(), same.data(),
                      reference.size() * sizeof(float)) == 0);

    // A voice that never had setParams() plays the stock sound.
    BassDrum untouched;
    untouched.prepare(sampleRate);
    untouched.trigger(kLevelAccent);
    bool equal = true;
    for (const float sample : reference)
        equal = equal && untouched.process() == sample;
    CHECK(equal);

    // Extended parameters that moved away and came back while the voice
    // was silent leave no trace: nothing glides into the next hit.
    BassDrum drum;
    drum.prepare(sampleRate);
    BassDrum::Params moved;
    moved.pitch = 0.9f;
    moved.depth = 0.1f;
    moved.drive = 1.0f;
    drum.setParams(moved);
    drum.setParams(BassDrum::Params{});
    BassDrum fresh;
    fresh.prepare(sampleRate);
    drum.trigger(kLevelAccent);
    fresh.trigger(kLevelAccent);
    equal = true;
    for (int i = 0; i < 10000; ++i)
        equal = equal && drum.process() == fresh.process();
    CHECK(equal);

    // Each extended parameter does something away from stock.
    BassDrum::Params driven;
    driven.drive = 0.5f;
    CHECK(render(sampleRate, driven, kLevelAccent, 0.4) != reference);
    // Drive keeps the level of a hit that peaks at 0.5 and lifts a softer
    // one.
    const double soft =
        peak(render(sampleRate, BassDrum::Params{}, kLevelNormal, 0.2));
    const double softDriven =
        peak(render(sampleRate, driven, kLevelNormal, 0.2));
    CHECK(softDriven > 1.3 * soft);
    CHECK(softDriven < 0.6);
}

} // namespace

int main() {
    for (const double sampleRate : {44100.0, 96000.0}) {
        testSilence(sampleRate);
        testPitch(sampleRate);
        testExtendedPitch(sampleRate);
        testDecay(sampleRate);
        testAccent(sampleRate);
        testAttack(sampleRate);
        testRetrigger(sampleRate);
        testSmoothChanges(sampleRate);
        testRobustness(sampleRate);
        testNoAllocation(sampleRate);
        testStock(sampleRate);
    }
    return test::result("bass_drum");
}
