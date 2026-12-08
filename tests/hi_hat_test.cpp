// Tests of the hi-hat voice. The targets are the measurements of a real
// unit in docs/research/03-hats-cymbals.md. Run with an argument to print
// the measured values.

#include <complex>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

#include "check.h"
#include "hi_hat.h"

using nineohnine::dsp::HiHat;
using nineohnine::dsp::kLevelAccent;
using nineohnine::dsp::kLevelMaximum;
using nineohnine::dsp::kLevelNormal;
using nineohnine::dsp::kPi;
using nineohnine::dsp::kTwoPi;
namespace rom = nineohnine::dsp::rom;

namespace {

bool verbose = false;

using Signal = std::vector<float>;

struct Hit {
    double seconds;
    float level;
    bool open;
};

Signal render(const double sampleRate, const HiHat::Params& params,
              const std::vector<Hit>& hits, const double seconds) {
    HiHat voice;
    voice.prepare(sampleRate);
    voice.setParams(params);
    Signal output(static_cast<std::size_t>(seconds * sampleRate));
    std::size_t next = 0;
    for (std::size_t n = 0; n < output.size(); ++n) {
        while (next < hits.size() &&
               hits[next].seconds * sampleRate <= static_cast<double>(n)) {
            voice.trigger(hits[next].level, hits[next].open);
            ++next;
        }
        output[n] = voice.process();
    }
    return output;
}

Signal renderOne(const double sampleRate, const HiHat::Params& params,
                 const bool open, const double seconds,
                 const float level = kLevelAccent) {
    return render(sampleRate, params, {{0.0, level, open}}, seconds);
}

double peak(const Signal& signal) {
    double result = 0.0;
    for (const float sample : signal)
        result = std::max(result, static_cast<double>(std::abs(sample)));
    return result;
}

// The RMS level between two times.
double level(const Signal& signal, const double sampleRate, const double from,
             const double to) {
    const std::size_t first = static_cast<std::size_t>(from * sampleRate);
    const std::size_t last =
        std::min(static_cast<std::size_t>(to * sampleRate), signal.size());
    double sum = 0.0;
    for (std::size_t n = first; n < last; ++n)
        sum += static_cast<double>(signal[n]) * signal[n];
    return last > first ? std::sqrt(sum / static_cast<double>(last - first))
                        : 0.0;
}

// The last time at which the level, in windows of 10 ms, is within
// `decibels` of its highest value.
double timeAbove(const Signal& signal, const double sampleRate,
                 const double decibels) {
    std::vector<double> levels;
    for (double start = 0.0;
         (start + 0.010) * sampleRate < static_cast<double>(signal.size());
         start += 0.001)
        levels.push_back(level(signal, sampleRate, start, start + 0.010));
    double highest = 0.0;
    for (const double value : levels)
        highest = std::max(highest, value);
    const double threshold = highest * std::pow(10.0, -decibels / 20.0);
    double result = 0.0;
    for (std::size_t i = 0; i < levels.size(); ++i) {
        if (levels[i] > threshold)
            result = 0.001 * static_cast<double>(i) + 0.005;
    }
    return result;
}

// The time of the last sample above `threshold`.
double lastSound(const Signal& signal, const double sampleRate,
                 const double threshold) {
    std::size_t last = 0;
    for (std::size_t n = 0; n < signal.size(); ++n) {
        if (std::abs(signal[n]) > threshold)
            last = n;
    }
    return static_cast<double>(last) / sampleRate;
}

double decibels(const double ratio) { return 20.0 * std::log10(ratio); }

void fft(std::vector<std::complex<double>>& data) {
    const std::size_t size = data.size();
    for (std::size_t i = 1, j = 0; i < size; ++i) {
        std::size_t bit = size >> 1;
        for (; (j & bit) != 0; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(data[i], data[j]);
    }
    for (std::size_t length = 2; length <= size; length <<= 1) {
        const std::complex<double> root =
            std::polar(1.0, -kTwoPi / static_cast<double>(length));
        for (std::size_t start = 0; start < size; start += length) {
            std::complex<double> w = 1.0;
            for (std::size_t k = 0; k < length / 2; ++k) {
                const std::complex<double> a = data[start + k];
                const std::complex<double> b = data[start + k + length / 2] * w;
                data[start + k] = a + b;
                data[start + k + length / 2] = a - b;
                w *= root;
            }
        }
    }
}

// The power in each bin of a transform of `size` points.
std::vector<double> powerSpectrum(const Signal& signal,
                                  const std::size_t size) {
    std::vector<std::complex<double>> data(size);
    for (std::size_t n = 0; n < std::min(size, signal.size()); ++n)
        data[n] = signal[n];
    fft(data);
    std::vector<double> power(size / 2);
    for (std::size_t k = 0; k < power.size(); ++k)
        power[k] = std::norm(data[k]);
    return power;
}

double bandPower(const std::vector<double>& power, const double sampleRate,
                 const double from, const double to) {
    const double binHertz =
        sampleRate / (2.0 * static_cast<double>(power.size()));
    double sum = 0.0;
    for (std::size_t k = static_cast<std::size_t>(from / binHertz);
         k < std::min(static_cast<std::size_t>(to / binHertz), power.size());
         ++k)
        sum += power[k];
    return sum;
}

// The spectrum of the continuous signal that the samples stand for, at the
// given frequencies, with a Hann window over `seconds` from the trigger.
// Renders of one sound at two host rates give the same values where neither
// has lost or gained anything.
std::vector<std::complex<double>> spectrumAt(const Signal& signal,
                                             const double sampleRate,
                                             const int latency,
                                             const std::vector<double>& hertz,
                                             const double seconds) {
    std::vector<std::complex<double>> result;
    for (const double frequency : hertz) {
        // The sample n is the signal at the time (n + 1 - latency) / rate:
        // the trigger acts at the time of the sample before the first one.
        const double origin = static_cast<double>(1 - latency) / sampleRate;
        const std::complex<double> rotation =
            std::polar(1.0, -kTwoPi * frequency / sampleRate);
        std::complex<double> phasor =
            std::polar(1.0, -kTwoPi * frequency * origin);
        std::complex<double> sum = 0.0;
        for (std::size_t n = 0; n < signal.size(); ++n) {
            const double time = origin + static_cast<double>(n) / sampleRate;
            if (time >= 0.0 && time <= seconds) {
                const double window =
                    0.5 - 0.5 * std::cos(kTwoPi * time / seconds);
                sum += static_cast<double>(signal[n]) * window * phasor;
            }
            phasor *= rotation;
        }
        result.push_back(sum / sampleRate);
    }
    return result;
}

// The difference between two spectra relative to the second, in decibels.
double spectrumError(const std::vector<std::complex<double>>& a,
                     const std::vector<std::complex<double>>& b) {
    double difference = 0.0;
    double reference = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        difference += std::norm(a[i] - b[i]);
        reference += std::norm(b[i]);
    }
    return 10.0 * std::log10(difference / reference);
}

std::vector<double> frequencies(const double from, const double to,
                                const int count) {
    std::vector<double> result;
    for (int i = 0; i < count; ++i)
        result.push_back(from + (to - from) * (i + 0.37) / count);
    return result;
}

// The late board, as the measured unit had it.
HiHat::Params lateBoard(const float closedDecay, const float openDecay) {
    HiHat::Params params;
    params.closedDecay = closedDecay;
    params.openDecay = openDecay;
    params.tone = 0.75f;
    return params;
}

void testSilenceBeforeTrigger(const double sampleRate) {
    HiHat voice;
    voice.prepare(sampleRate);
    bool silent = true;
    for (int n = 0; n < 4000; ++n)
        silent = silent && voice.process() == 0.0f;
    CHECK(silent);

    // reset() gives silence again, and the voice then sounds as a new one.
    voice.trigger(kLevelAccent, true);
    for (int n = 0; n < 3000; ++n)
        voice.process();
    voice.reset();
    silent = true;
    for (int n = 0; n < 4000; ++n)
        silent = silent && voice.process() == 0.0f;
    CHECK(silent);

    HiHat fresh;
    fresh.prepare(sampleRate);
    fresh.trigger(kLevelAccent, false);
    voice.trigger(kLevelAccent, false);
    bool equal = true;
    for (int n = 0; n < 4000; ++n)
        equal = equal && voice.process() == fresh.process();
    CHECK(equal);
}

void testDecayTimeConstants() {
    // The measured time constants, in ms.
    const double open[5] = {68.6, 108.0, 122.3, 134.4, 168.1};
    const double closed[5] = {8.7, 25.1, 32.0, 37.5, 41.9};
    double lastOpen = 0.0;
    double lastClosed = 0.0;
    for (int i = 0; i < 5; ++i) {
        HiHat::Params params;
        params.openDecay = 0.25f * static_cast<float>(i);
        const double openMs = 1e3 * HiHat::decaySeconds(params, true);
        CHECK_NEAR(openMs, open[i], 0.05);
        CHECK(openMs > lastOpen);
        lastOpen = openMs;

        params.openDecay = 0.0f;
        params.closedDecay = 0.25f * static_cast<float>(i);
        const double closedMs = 1e3 * HiHat::decaySeconds(params, false);
        CHECK_NEAR(closedMs, closed[i], 0.08 * closed[i]);
        CHECK(closedMs > lastClosed);
        lastClosed = closedMs;
        if (verbose)
            std::printf("tau: OH DECAY %3d %% %6.1f ms (%.1f)   "
                        "CH DECAY %3d %% %5.1f ms (%.1f)\n",
                        25 * i, openMs, open[i], 25 * i, closedMs, closed[i]);
    }
    // OH DECAY makes the closed hat longer: 61.5 to 62 ms measured with
    // both knobs at their maximum.
    HiHat::Params params;
    params.closedDecay = 1.0f;
    params.openDecay = 1.0f;
    const double both = 1e3 * HiHat::decaySeconds(params, false);
    CHECK_NEAR(both, 61.75, 0.08 * 61.75);
    CHECK(both > lastClosed);
    if (verbose)
        std::printf("tau: closed, both knobs at 100 %% %.1f ms (61.5-62.0)\n",
                    both);
    // The closed hat is always shorter than the open hat.
    for (const float knob : {0.0f, 0.5f, 1.0f}) {
        params.closedDecay = 1.0f;
        params.openDecay = knob;
        CHECK(HiHat::decaySeconds(params, false) <
              HiHat::decaySeconds(params, true));
    }
}

void testEnvelope(const double sampleRate) {
    HiHat::Params shortDecay;
    shortDecay.openDecay = 0.0f;
    HiHat::Params longDecay;
    longDecay.openDecay = 1.0f;
    const Signal a = renderOne(sampleRate, shortDecay, true, 0.3);
    const Signal b = renderOne(sampleRate, longDecay, true, 0.3);

    // The VCA is fully open for the 2 ms of the trigger pulse: the decay
    // knob has no effect there. A step acts on the output from the sample
    // before its time on.
    const std::size_t holdSamples =
        static_cast<std::size_t>(0.002 * sampleRate) - 2;
    double difference = 0.0;
    double sound = 0.0;
    for (std::size_t n = 0; n < holdSamples; ++n) {
        difference = std::max(
            difference, static_cast<double>(std::abs(a[n] - b[n])));
        sound = std::max(sound, static_cast<double>(std::abs(a[n])));
    }
    CHECK(sound > 0.05);
    CHECK(difference < 1e-6);

    // After the hold the gain is exp(-(t - 2 ms) / tau). The two renders
    // play the same samples, so the ratio of their levels is the ratio of
    // their envelopes.
    const double latency = HiHat().latencySamples() / sampleRate;
    const double ratioEarly = level(a, sampleRate, 0.040, 0.045) /
                              level(b, sampleRate, 0.040, 0.045);
    const double ratioLate = level(a, sampleRate, 0.140, 0.145) /
                             level(b, sampleRate, 0.140, 0.145);
    const double rate = 1.0 / HiHat::decaySeconds(shortDecay, true) -
                        1.0 / HiHat::decaySeconds(longDecay, true);
    CHECK_NEAR(std::log(ratioEarly / ratioLate), 0.100 * rate, 0.01 * rate);
    CHECK_NEAR(std::log(ratioEarly), -(0.0405 - latency) * rate,
               0.0015 * rate);
}

void testLengths(const double sampleRate) {
    // The time to -20 dB on the measured unit, in ms.
    struct Target {
        bool open;
        float closedDecay;
        float openDecay;
        double milliseconds;
    };
    const Target targets[] = {
        {false, 0.0f, 0.0f, 25.0},   {false, 0.5f, 0.0f, 78.0},
        {false, 1.0f, 0.0f, 93.0},   {false, 1.0f, 1.0f, 120.5},
        {true, 0.5f, 0.0f, 137.0},   {true, 0.5f, 0.25f, 203.0},
        {true, 0.5f, 0.5f, 220.0},   {true, 0.5f, 0.75f, 239.0},
        {true, 0.5f, 1.0f, 278.0},
    };
    for (const Target& target : targets) {
        const Signal signal = renderOne(
            sampleRate, lateBoard(target.closedDecay, target.openDecay),
            target.open, 1.0);
        const double measured = 1e3 * timeAbove(signal, sampleRate, 20.0);
        CHECK_NEAR(measured, target.milliseconds,
                   std::max(0.10 * target.milliseconds, 3.0));
        if (verbose)
            std::printf("%.0f Hz: %s CH DECAY %.2f OH DECAY %.2f: -20 dB at "
                        "%.0f ms (%.1f)\n",
                        sampleRate, target.open ? "open" : "closed",
                        target.closedDecay, target.openDecay, measured,
                        target.milliseconds);
    }

    // The order over the knobs.
    double last = 0.0;
    for (const float knob : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
        const double length = timeAbove(
            renderOne(sampleRate, lateBoard(knob, 0.5f), false, 1.0),
            sampleRate, 20.0);
        CHECK(length > last);
        last = length;
    }
    last = 0.0;
    for (const float knob : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
        const double length = timeAbove(
            renderOne(sampleRate, lateBoard(0.5f, knob), true, 1.0),
            sampleRate, 20.0);
        CHECK(length > last);
        last = length;
    }
    // OH DECAY makes the closed hat longer too, and a closed hat is shorter
    // than an open hat.
    const double closedShort = timeAbove(
        renderOne(sampleRate, lateBoard(1.0f, 0.0f), false, 1.0), sampleRate,
        20.0);
    const double closedLong = timeAbove(
        renderOne(sampleRate, lateBoard(1.0f, 1.0f), false, 1.0), sampleRate,
        20.0);
    const double openShort = timeAbove(
        renderOne(sampleRate, lateBoard(1.0f, 0.0f), true, 1.0), sampleRate,
        20.0);
    CHECK(closedLong > closedShort + 0.010);
    CHECK(closedShort < openShort);

    // The counter stops the sound after 24,576 samples (open) or 8,192
    // samples (closed) of the 31.57 kHz clock: 778 ms and 259 ms. The tune
    // knob scales that time.
    const double latency = HiHat().latencySamples() / sampleRate;
    for (const float tune : {0.0f, 0.5f, 1.0f}) {
        HiHat::Params params = lateBoard(1.0f, 1.0f);
        params.tune = tune;
        const double clock = HiHat::clockHertz(tune);
        const double open =
            lastSound(renderOne(sampleRate, params, true, 2.0), sampleRate,
                      1e-6);
        const double closed =
            lastSound(renderOne(sampleRate, params, false, 2.0), sampleRate,
                      1e-6);
        const double openEnd =
            (HiHat::kOpenSamples + 1.5) / clock + latency;
        const double closedEnd =
            (HiHat::kClosedSamples + 1.5) / clock + latency;
        CHECK(open < openEnd + 0.004);
        CHECK(closed < closedEnd + 0.004);
        if (tune >= 0.5f) {
            CHECK(open > openEnd - 0.004);
            CHECK(closed > closedEnd - 0.004);
        } else {
            // At half the clock rate the envelope has closed before the
            // counter stops. The sound ends with the data of the ROM.
            CHECK(open > openEnd - 0.020);
            CHECK(closed > 0.85 * closedEnd);
        }
        if (verbose)
            std::printf("%.0f Hz: tune %.1f clock %.0f Hz: open ends at %.1f "
                        "ms (%.1f), closed at %.1f ms (%.1f)\n",
                        sampleRate, tune, clock, 1e3 * open,
                        1e3 * HiHat::kOpenSamples / clock, 1e3 * closed,
                        1e3 * HiHat::kClosedSamples / clock);
    }
    CHECK_NEAR(HiHat::clockHertz(0.5f), 31570.0, 1e-9);
    CHECK_NEAR(HiHat::clockHertz(0.0f), 15785.0, 1e-6);
    CHECK_NEAR(HiHat::clockHertz(1.0f), 63140.0, 1e-6);
}

void testClosedLead(const double sampleRate) {
    // The closed hat sounds at the trigger: the 65 silent samples at the
    // start of its region are skipped. Its first 2 ms hold as much sound as
    // the 2 ms after them.
    CHECK(nineohnine::dsp::kClosedLeadSamples == 65);
    const Signal signal =
        renderOne(sampleRate, lateBoard(1.0f, 1.0f), false, 0.1);
    const double latency = HiHat().latencySamples() / sampleRate;
    const double first = level(signal, sampleRate, latency, latency + 0.002);
    const double second =
        level(signal, sampleRate, latency + 0.002, latency + 0.004);
    CHECK(first > 0.5 * second);
}

void testChoke(const double sampleRate) {
    const HiHat::Params params = lateBoard(0.0f, 1.0f);
    const double at = 0.030;
    const Signal open = renderOne(sampleRate, params, true, 0.3);
    const Signal choked = render(
        sampleRate, params,
        {{0.0, kLevelAccent, true}, {at, kLevelAccent, false}}, 0.3);
    const Signal closed =
        render(sampleRate, params, {{at, kLevelAccent, false}}, 0.3);

    // From 3 ms after the closed trigger the sound is that of a closed hat
    // alone. The open hat is as loud there and would add about 3 dB.
    const double from = at + 0.003;
    const double to = at + 0.013;
    const double chokedLevel = level(choked, sampleRate, from, to);
    const double closedLevel = level(closed, sampleRate, from, to);
    const double openLevel = level(open, sampleRate, from, to);
    CHECK(openLevel > 0.7 * closedLevel);
    CHECK_NEAR(decibels(chokedLevel / closedLevel), 0.0, 0.5);
    // Later the open hat would still sound. It is gone.
    const double openLater = level(open, sampleRate, at + 0.050, at + 0.080);
    const double chokedLater =
        level(choked, sampleRate, at + 0.050, at + 0.080);
    CHECK(chokedLater < 0.02 * openLater);
    if (verbose)
        std::printf("%.0f Hz: choke: 3-13 ms after the closed trigger %.2f dB "
                    "against a closed hat alone; 50-80 ms after: %.1f dB "
                    "against the open hat\n",
                    sampleRate, decibels(chokedLevel / closedLevel),
                    decibels(chokedLater / openLater));

    // An open trigger cuts a closed hat the same way, and the open hat then
    // has its full length.
    const Signal reopened = render(
        sampleRate, lateBoard(1.0f, 1.0f),
        {{0.0, kLevelAccent, false}, {0.050, kLevelAccent, true}}, 1.0);
    CHECK_NEAR(lastSound(reopened, sampleRate, 1e-6),
               0.050 + HiHat::kOpenSamples / HiHat::kClockHertz, 0.004);
}

void testAccent(const double sampleRate) {
    const HiHat::Params params;
    const auto closed = [&](const float level) {
        return renderOne(sampleRate, params, false, 0.3, level);
    };
    const Signal normal = closed(kLevelNormal);
    const Signal accent = closed(kLevelAccent);
    const Signal maximum = closed(kLevelMaximum);
    CHECK(peak(normal) < peak(accent));
    CHECK(peak(accent) < peak(maximum));
    // An accented hit with the knobs at their centre peaks near 0.5.
    // The peak rises with the host rate, because more of the image band
    // above 15.8 kHz fits under the Nyquist frequency.
    CHECK_NEAR(peak(accent), 0.5, 0.08);
    CHECK_NEAR(peak(renderOne(sampleRate, params, true, 0.3, kLevelAccent)),
               0.45, 0.1);
    // The accent is a gain: 0.477 dB per code of the accent DAC. The codes
    // of the firmware for a closed hat, 25 and 40, are 7.15 dB apart: the
    // unit gave 7.0 dB (closed) and 7.3 dB (open).
    CHECK_NEAR(decibels(peak(accent) / peak(normal)), 0.477 * 11.0, 0.02);
    const Signal code25 = closed(25.0f / 63.0f);
    const Signal code40 = closed(40.0f / 63.0f);
    CHECK_NEAR(decibels(peak(code40) / peak(code25)), 7.15, 0.02);
    // The accent does not change the decay.
    CHECK_NEAR(timeAbove(normal, sampleRate, 20.0),
               timeAbove(maximum, sampleRate, 20.0), 0.0015);
    if (verbose)
        std::printf("%.0f Hz: closed peak at level 10/63 %.3f, 21/63 %.3f, "
                    "47/63 %.3f\n",
                    sampleRate, peak(normal), peak(accent), peak(maximum));
}

void testAsymmetry() {
    // The VCA transistor makes the positive peaks larger: 1.23 to 1.65
    // times the negative peaks in the first 20 ms on the measured unit.
    for (const bool open : {false, true}) {
        const Signal signal =
            renderOne(48000.0, lateBoard(0.5f, 0.5f), open, 0.02);
        double positive = 0.0;
        double negative = 0.0;
        for (const float sample : signal) {
            positive = std::max(positive, static_cast<double>(sample));
            negative = std::max(negative, static_cast<double>(-sample));
        }
        CHECK(positive / negative > 1.2);
        CHECK(positive / negative < 1.75);
        if (verbose)
            std::printf("%s: positive / negative peak %.2f (1.23-1.65)\n",
                        open ? "open" : "closed", positive / negative);
    }
}

// The staircase of the DAC has an image of every component f of the data
// at clock - f, clock + f, and so on, with the weight sinc^2(f / clock) of
// the hold. The output filter then acts on each. So the power of an image
// band follows from the power of the band it mirrors.
void testImages() {
    const double sampleRate = 192000.0;
    HiHat::Params params;
    params.openDecay = 1.0f;
    const Signal signal = renderOne(sampleRate, params, true, 1.0);
    const std::size_t size = std::size_t{1} << 18;
    const std::vector<double> power = powerSpectrum(signal, size);
    const double binHertz = sampleRate / static_cast<double>(size);
    const double clock = HiHat::clockHertz(0.5f);
    const auto weight = [clock](const double hertz) {
        const double x = kPi * hertz / clock;
        const double sinc = std::sin(x) / x;
        return sinc * sinc * rom::filterPowerGain(hertz);
    };
    double worst = 0.0;
    for (double band = 4000.0; band < 12000.0; band += 1000.0) {
        double predictedFirst = 0.0;
        double predictedSecond = 0.0;
        for (std::size_t k = static_cast<std::size_t>(band / binHertz);
             k < static_cast<std::size_t>((band + 1000.0) / binHertz); ++k) {
            const double hertz = static_cast<double>(k) * binHertz;
            predictedFirst += power[k] * weight(clock - hertz) / weight(hertz);
            predictedSecond += power[k] * weight(clock + hertz) / weight(hertz);
        }
        const double first =
            bandPower(power, sampleRate, clock - band - 1000.0, clock - band);
        const double second =
            bandPower(power, sampleRate, clock + band, clock + band + 1000.0);
        const double errorFirst = 10.0 * std::log10(first / predictedFirst);
        const double errorSecond = 10.0 * std::log10(second / predictedSecond);
        CHECK_NEAR(errorFirst, 0.0, 0.5);
        CHECK_NEAR(errorSecond, 0.0, 0.5);
        worst = std::max({worst, std::abs(errorFirst), std::abs(errorSecond)});
    }
    // The first image band is a part of the sound: at 20 kHz to 27 kHz it
    // is less than 12 dB under the band that it mirrors.
    const double base = bandPower(power, sampleRate, 4570.0, 11570.0);
    const double image = bandPower(power, sampleRate, 20000.0, 27000.0);
    CHECK(10.0 * std::log10(image / base) > -12.0);
    // Above the step low-pass of the renderer there is nothing.
    const double total = bandPower(power, sampleRate, 20.0, 96000.0);
    const double top = bandPower(power, sampleRate, 89600.0, 96000.0);
    CHECK(10.0 * std::log10(top / total) < -25.0);
    if (verbose)
        std::printf("images at 192 kHz: worst error against sinc^2 x filter "
                    "%.2f dB; 20-27 kHz image %.1f dB against its base band; "
                    "89.6-96 kHz %.1f dB against the total\n",
                    worst, 10.0 * std::log10(image / base),
                    10.0 * std::log10(top / total));
}

// A render at 44.1 kHz or 96 kHz holds the same signal as a render at
// 192 kHz, up to the edge of its step low-pass. Aliasing would show as a
// difference: a staircase that is sampled without care has aliases 20 dB to
// 30 dB under the signal.
void testAliasing() {
    const int latency = HiHat().latencySamples();
    for (const float tune : {0.5f, 1.0f, 0.0f}) {
        HiHat::Params params;
        params.tune = tune;
        const double seconds = 0.25;
        const Signal reference = renderOne(192000.0, params, true, 0.3);
        const std::vector<double> low = frequencies(300.0, 15000.0, 120);
        const std::vector<double> high = frequencies(300.0, 32000.0, 120);
        const double error44 = spectrumError(
            spectrumAt(renderOne(44100.0, params, true, 0.3), 44100.0, latency,
                       low, seconds),
            spectrumAt(reference, 192000.0, latency, low, seconds));
        const double error96 = spectrumError(
            spectrumAt(renderOne(96000.0, params, true, 0.3), 96000.0, latency,
                       high, seconds),
            spectrumAt(reference, 192000.0, latency, high, seconds));
        CHECK(error44 < -50.0);
        CHECK(error96 < -50.0);
        if (verbose)
            std::printf("tune %.1f: 44.1 kHz against 192 kHz below 15 kHz: "
                        "%.1f dB; 96 kHz against 192 kHz below 32 kHz: "
                        "%.1f dB\n",
                        tune, error44, error96);
    }
}

void testTone(const double sampleRate) {
    const std::size_t size = std::size_t{1} << 17;
    const auto spectrum = [&](const float tone) {
        HiHat::Params params;
        params.tone = tone;
        return powerSpectrum(renderOne(sampleRate, params, true, 1.0), size);
    };
    const std::vector<double> stock = spectrum(0.5f);
    const std::vector<double> late = spectrum(0.75f);
    const std::vector<double> thin = spectrum(1.0f);
    const std::vector<double> dark = spectrum(0.0f);
    const std::vector<double> halfDark = spectrum(0.25f);
    const auto change = [&](const std::vector<double>& a, const double from,
                            const double to) {
        return 10.0 * std::log10(bandPower(a, sampleRate, from, to) /
                                 bandPower(stock, sampleRate, from, to));
    };
    // At 0.75 the high-pass of the late boards: 723 Hz, first order. That
    // is -11.5 dB at 200 Hz (the measured late unit: -10 dB) and -3 dB at
    // 723 Hz.
    CHECK_NEAR(change(late, 190.0, 210.0), -11.5, 0.5);
    CHECK_NEAR(change(late, 713.0, 733.0), -3.0, 0.3);
    CHECK_NEAR(change(late, 8000.0, 12000.0), 0.0, 0.1);
    // Above that it thins more.
    CHECK(change(thin, 713.0, 733.0) < change(late, 713.0, 733.0) - 6.0);
    CHECK(change(thin, 12000.0, 15000.0) > -1.0);
    // Below 0.5 it darkens, and the low end stays.
    CHECK(change(dark, 8000.0, 12000.0) < -30.0);
    CHECK(change(halfDark, 8000.0, 12000.0) < -3.0);
    CHECK(change(halfDark, 8000.0, 12000.0) > change(dark, 8000.0, 12000.0));
    CHECK_NEAR(change(dark, 100.0, 300.0), 0.0, 1.0);
    // The knob is continuous at its stock position.
    CHECK_NEAR(change(spectrum(0.499f), 1000.0, 15000.0), 0.0, 0.3);
    CHECK_NEAR(change(spectrum(0.501f), 100.0, 15000.0), 0.0, 0.1);
}

void testStockParameters(const double sampleRate) {
    // The default Params are the stock positions, and a voice that never
    // got parameters plays the same.
    HiHat::Params stock;
    stock.closedDecay = 0.5f;
    stock.openDecay = 0.5f;
    stock.tune = 0.5f;
    stock.tone = 0.5f;
    HiHat::Params other;
    other.closedDecay = 0.1f;
    other.openDecay = 0.9f;
    other.tune = 0.8f;
    other.tone = 0.2f;
    for (const bool open : {false, true}) {
        HiHat untouched;
        untouched.prepare(sampleRate);
        HiHat withDefaults;
        withDefaults.prepare(sampleRate);
        withDefaults.setParams(HiHat::Params{});
        HiHat returned;
        returned.prepare(sampleRate);
        returned.setParams(other);
        returned.setParams(stock);
        untouched.trigger(kLevelAccent, open);
        withDefaults.trigger(kLevelAccent, open);
        returned.trigger(kLevelAccent, open);
        bool equal = true;
        bool sounds = false;
        for (int n = 0; n < 20000; ++n) {
            const float a = untouched.process();
            const float b = withDefaults.process();
            const float c = returned.process();
            equal = equal && a == b && a == c;
            sounds = sounds || a != 0.0f;
        }
        CHECK(equal);
        CHECK(sounds);
    }
}

void testRobustness(const double sampleRate) {
    std::uint32_t state = 0x1234567u;
    const auto random = [&state]() {
        state = state * 1664525u + 1013904223u;
        return static_cast<float>(state >> 8) / 16777216.0f;
    };
    const float specials[] = {std::numeric_limits<float>::quiet_NaN(),
                              std::numeric_limits<float>::infinity(),
                              -std::numeric_limits<float>::infinity(),
                              -1.0e30f,
                              1.0e30f,
                              std::numeric_limits<float>::denorm_min()};
    const auto value = [&]() {
        const float pick = random();
        if (pick < 0.15f)
            return specials[static_cast<std::size_t>(random() * 5.99f)];
        return pick < 0.3f ? 3.0f * random() - 1.0f : random();
    };
    HiHat voice;
    voice.prepare(sampleRate);
    bool finite = true;
    double highest = 0.0;
    for (int block = 0; block < 600; ++block) {
        HiHat::Params params;
        params.closedDecay = value();
        params.openDecay = value();
        params.tune = value();
        params.tone = value();
        voice.setParams(params);
        if (random() < 0.7f)
            voice.trigger(value(), random() < 0.5f);
        const int length = 1 + static_cast<int>(random() * 2000.0f);
        for (int n = 0; n < length; ++n) {
            const float sample = voice.process();
            finite = finite && std::isfinite(sample);
            highest = std::max(highest, static_cast<double>(std::abs(sample)));
        }
    }
    CHECK(finite);
    // The highest level, code 63, is 20 dB above an accented step.
    CHECK(highest < 12.0);
    CHECK(highest > 0.5);

    // Sample rates that make no sense do not break the voice.
    for (const double rate : {0.0, -48000.0, 1.0e12,
                              std::numeric_limits<double>::quiet_NaN()}) {
        HiHat odd;
        odd.prepare(rate);
        odd.trigger(kLevelAccent, true);
        bool ok = true;
        for (int n = 0; n < 2000; ++n)
            ok = ok && std::isfinite(odd.process());
        CHECK(ok);
    }
    // A voice that was never prepared is silent.
    HiHat unprepared;
    unprepared.trigger(kLevelAccent, true);
    CHECK(unprepared.process() == 0.0f);
}

} // namespace

int main(const int argc, char**) {
    verbose = argc > 1;
    testDecayTimeConstants();
    testAsymmetry();
    for (const double sampleRate : {44100.0, 96000.0}) {
        testSilenceBeforeTrigger(sampleRate);
        testEnvelope(sampleRate);
        testLengths(sampleRate);
        testClosedLead(sampleRate);
        testChoke(sampleRate);
        testAccent(sampleRate);
        testTone(sampleRate);
        testStockParameters(sampleRate);
        testRobustness(sampleRate);
    }
    testImages();
    testAliasing();
    return test::result("hi_hat");
}
