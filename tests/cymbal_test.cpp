// Tests of the crash and the ride. The targets are the measurements of a
// real unit in docs/research/03-hats-cymbals.md. Run with an argument to
// print the measured values.

#include <complex>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

#include "check.h"
#include "cymbal.h"

using nineohnine::dsp::Cymbal;
using nineohnine::dsp::kLevelAccent;
using nineohnine::dsp::kLevelMaximum;
using nineohnine::dsp::kLevelNormal;
using nineohnine::dsp::kPi;
using nineohnine::dsp::kTwoPi;
namespace rom = nineohnine::dsp::rom;

namespace {

bool verbose = false;

using Signal = std::vector<float>;

const Cymbal::Kind kKinds[] = {Cymbal::Kind::Crash, Cymbal::Kind::Ride};

const char* name(const Cymbal::Kind kind) {
    return kind == Cymbal::Kind::Crash ? "crash" : "ride";
}

const rom::Image& image(const Cymbal::Kind kind) {
    return kind == Cymbal::Kind::Crash ? nineohnine::dsp::kCrashRom
                                       : nineohnine::dsp::kRideRom;
}

struct Hit {
    double seconds;
    float level;
};

Signal render(const double sampleRate, const Cymbal::Kind kind,
              const Cymbal::Params& params, const std::vector<Hit>& hits,
              const double seconds) {
    Cymbal voice(kind);
    voice.prepare(sampleRate);
    voice.setParams(params);
    Signal output(static_cast<std::size_t>(seconds * sampleRate));
    std::size_t next = 0;
    for (std::size_t n = 0; n < output.size(); ++n) {
        while (next < hits.size() &&
               hits[next].seconds * sampleRate <= static_cast<double>(n)) {
            voice.trigger(hits[next].level);
            ++next;
        }
        output[n] = voice.process();
    }
    return output;
}

Signal renderOne(const double sampleRate, const Cymbal::Kind kind,
                 const Cymbal::Params& params, const double seconds,
                 const float level = kLevelAccent) {
    return render(sampleRate, kind, params, {{0.0, level}}, seconds);
}

Cymbal::Params tuned(const float tune, const float decay = 1.0f) {
    Cymbal::Params params;
    params.tune = tune;
    params.decay = decay;
    return params;
}

// The signal without its slow part. The VCA transistor adds a pedestal that
// follows the envelope, and the 0.72 Hz high-pass of the level stage lets
// it through. It is below the audio band, but it would count as level.
Signal audible(const Signal& signal, const double sampleRate) {
    rom::OnePole filter;
    const double gain = rom::onePoleGain(300.0, sampleRate);
    Signal result(signal.size());
    for (std::size_t n = 0; n < signal.size(); ++n)
        result[n] = static_cast<float>(
            signal[n] - filter.lowpass(static_cast<double>(signal[n]), gain));
    return result;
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

void testSilenceBeforeTrigger(const double sampleRate,
                              const Cymbal::Kind kind) {
    Cymbal voice(kind);
    voice.prepare(sampleRate);
    bool silent = true;
    for (int n = 0; n < 4000; ++n)
        silent = silent && voice.process() == 0.0f;
    CHECK(silent);

    // reset() gives silence again, and the voice then sounds as a new one.
    voice.trigger(kLevelAccent);
    for (int n = 0; n < 3000; ++n)
        voice.process();
    voice.reset();
    silent = true;
    for (int n = 0; n < 4000; ++n)
        silent = silent && voice.process() == 0.0f;
    CHECK(silent);

    Cymbal fresh(kind);
    fresh.prepare(sampleRate);
    fresh.trigger(kLevelAccent);
    voice.trigger(kLevelAccent);
    bool equal = true;
    for (int n = 0; n < 4000; ++n)
        equal = equal && voice.process() == fresh.process();
    CHECK(equal);
}

void testClock() {
    // The measured sample clock at TUNE 0, 10 ... 100 %.
    const double measured[2][11] = {
        {28060.0, 28375.0, 30135.0, 32370.0, 34275.0, 36680.0, 38980.0,
         42075.0, 46610.0, 51945.0, 53835.0},
        {28065.0, 28585.0, 30090.0, 32395.0, 35000.0, 36830.0, 39820.0,
         43830.0, 48185.0, 54435.0, 56110.0},
    };
    for (int kind = 0; kind < 2; ++kind) {
        double last = 0.0;
        for (int i = 0; i <= 100; ++i) {
            const double clock =
                Cymbal::clockHertz(kKinds[kind], 0.01f * static_cast<float>(i));
            CHECK(clock > last);
            last = clock;
            if (i % 10 == 0)
                CHECK_NEAR(clock, measured[kind][i / 10], 0.5);
        }
    }
}

void testLength(const double sampleRate, const Cymbal::Kind kind) {
    // The envelope reaches zero when the counter enters the last of its 64
    // steps, after 63 x 512 samples. So the sound lasts 32,256 samples of
    // the clock at every TUNE, and the counter then runs through the last
    // 512 samples of the ROM without sound.
    const double latency = Cymbal(kind).latencySamples() / sampleRate;
    double lengths[3] = {};
    double clocks[3] = {};
    int index = 0;
    for (const float tune : {0.0f, 0.5f, 1.0f}) {
        const Signal signal =
            audible(renderOne(sampleRate, kind, tuned(tune), 1.5), sampleRate);
        const double clock = Cymbal::clockHertz(kind, tune);
        const double length =
            lastSound(signal, sampleRate, 1e-4 * peak(signal));
        CHECK_NEAR(length, (63.0 * 512.0 + 1.5) / clock + latency, 0.003);
        CHECK(length < Cymbal::kSamples / clock);
        lengths[index] = length - latency;
        clocks[index] = clock;
        ++index;
        if (verbose)
            std::printf("%.0f Hz: %s TUNE %.1f clock %.0f Hz: ends at %.1f ms "
                        "(63 x 512 samples: %.1f ms; ROM: %.1f ms)\n",
                        sampleRate, name(kind), tune, clock, 1e3 * length,
                        1e3 * 32256.0 / clock, 1e3 * 32768.0 / clock);
    }
    // The length is in inverse proportion to the clock.
    CHECK_NEAR(lengths[0] / lengths[2], clocks[2] / clocks[0], 0.01);
    CHECK_NEAR(lengths[0] / lengths[1], clocks[1] / clocks[0], 0.01);
    CHECK(lengths[0] > 1.1 && lengths[2] < 0.62);
}

void testDecayTimes(const double sampleRate, const Cymbal::Kind kind) {
    // The times to -20 dB and -40 dB on the measured unit at TUNE 0, 50
    // and 100 %, in ms.
    const double targets[2][2][3] = {
        {{858.0, 657.0, 457.0}, {1092.0, 834.0, 572.0}},
        {{706.0, 555.0, 376.0}, {1097.0, 834.0, 553.0}},
    };
    const int row = kind == Cymbal::Kind::Crash ? 0 : 1;
    int column = 0;
    for (const float tune : {0.0f, 0.5f, 1.0f}) {
        const Signal signal =
            audible(renderOne(sampleRate, kind, tuned(tune), 1.5), sampleRate);
        const double to20 = 1e3 * timeAbove(signal, sampleRate, 20.0);
        const double to40 = 1e3 * timeAbove(signal, sampleRate, 40.0);
        const double target20 = targets[row][0][column];
        const double target40 = targets[row][1][column];
        CHECK_NEAR(to20, target20, 0.08 * target20);
        CHECK_NEAR(to40, target40, 0.05 * target40);
        if (verbose)
            std::printf("%.0f Hz: %s TUNE %.1f: -20 dB at %.0f ms (%.0f), "
                        "-40 dB at %.0f ms (%.0f)\n",
                        sampleRate, name(kind), tune, to20, target20, to40,
                        target40);
        ++column;
    }
}

// The level of the samples of one envelope step, without their mean.
double stepLevel(const std::vector<double>& values) {
    double mean = 0.0;
    for (const double value : values)
        mean += value;
    mean /= static_cast<double>(values.size());
    double sum = 0.0;
    for (const double value : values)
        sum += (value - mean) * (value - mean);
    return std::sqrt(sum / static_cast<double>(values.size()));
}

// The gain of the envelope at step `step` relative to step 0, in decibels:
// the level of the output during that step against the level of the same
// samples of the ROM through the DAC and the transfer curve of the VCA.
double envelopeDecibels(const Signal& signal, const double sampleRate,
                        const Cymbal::Kind kind, const float tune,
                        const int step) {
    const double clock = Cymbal::clockHertz(kind, tune);
    const double latency = Cymbal(kind).latencySamples() / sampleRate;
    const auto output = [&](const int at) {
        const double start = (512.0 * at + 1.5) / clock + latency;
        std::vector<double> values;
        for (std::size_t n = static_cast<std::size_t>(start * sampleRate);
             n < static_cast<std::size_t>((start + 512.0 / clock) * sampleRate);
             ++n)
            values.push_back(signal[n]);
        return stepLevel(values);
    };
    const auto source = [&](const int at) {
        std::vector<double> volts;
        double mean = 0.0;
        for (std::size_t address = static_cast<std::size_t>(512 * at);
             address < static_cast<std::size_t>(512 * (at + 1)); ++address) {
            volts.push_back(rom::kDacNetwork.nodeVolts[image(kind)[address]]);
            mean += volts.back() / 512.0;
        }
        for (double& value : volts)
            value = std::exp((value - mean) / rom::kThermalVolts) - 1.0;
        return stepLevel(volts);
    };
    return decibels(output(step) / output(0) * source(0) / source(step));
}

void testEnvelopeLaw(const Cymbal::Kind kind) {
    // At 192 kHz the render holds the whole band of the output filter, so
    // the level of a step is that of its samples.
    const double sampleRate = 192000.0;
    // The gain at the steps 16, 32, 48 and 56 on the measured unit, in dB.
    const int steps[4] = {16, 32, 48, 56};
    const double targets[2][4] = {{-2.5, -6.2, -14.2, -21.6},
                                  {-2.6, -6.0, -13.5, -20.4}};
    const int row = kind == Cymbal::Kind::Crash ? 0 : 1;
    const double exponent = kind == Cymbal::Kind::Crash ? 1.10 : 1.07;
    const Signal low = renderOne(sampleRate, kind, tuned(0.0f), 1.5);
    const Signal centre = renderOne(sampleRate, kind, tuned(0.5f), 1.5);
    const Signal high = renderOne(sampleRate, kind, tuned(1.0f), 1.5);
    for (int i = 0; i < 4; ++i) {
        const double gain =
            envelopeDecibels(centre, sampleRate, kind, 0.5f, steps[i]);
        CHECK_NEAR(gain, targets[row][i], 1.2);
        // The ramp of the model: ((63 - step) / 63) ^ exponent.
        CHECK_NEAR(gain, exponent * decibels((63.0 - steps[i]) / 63.0), 0.7);
        // The envelope belongs to the address counter, so it is the same at
        // every TUNE.
        const double atLow =
            envelopeDecibels(low, sampleRate, kind, 0.0f, steps[i]);
        const double atHigh =
            envelopeDecibels(high, sampleRate, kind, 1.0f, steps[i]);
        CHECK_NEAR(atLow, gain, 0.7);
        CHECK_NEAR(atHigh, gain, 0.7);
        if (verbose)
            std::printf("%s envelope step %d: %.1f dB at TUNE 0, %.1f dB at "
                        "0.5, %.1f dB at 1 (%.1f)\n",
                        name(kind), steps[i], atLow, gain, atHigh,
                        targets[row][i]);
    }
}

void testDecayParameter(const double sampleRate, const Cymbal::Kind kind) {
    const double latency = Cymbal(kind).latencySamples() / sampleRate;
    const double clock = Cymbal::clockHertz(kind, 0.5f);
    const Signal stock =
        audible(renderOne(sampleRate, kind, tuned(0.5f), 0.1), sampleRate);
    const double stockStart =
        level(stock, sampleRate, latency, latency + 0.002);
    double last = 0.0;
    for (const float decay : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
        const Signal signal = audible(
            renderOne(sampleRate, kind, tuned(0.5f, decay), 1.5), sampleRate);
        const double length =
            lastSound(signal, sampleRate, 1e-4 * peak(signal));
        CHECK(length > 1.5 * last);
        last = length;
        // The start of the sound does not change.
        const double start =
            level(signal, sampleRate, latency, latency + 0.002);
        CHECK_NEAR(decibels(start / stockStart), 0.0, 1.0);
        if (verbose)
            std::printf("%.0f Hz: %s decay %.2f: ends at %.1f ms\n",
                        sampleRate, name(kind), decay, 1e3 * length);
    }
    // At 0 the envelope lasts 1/16 of the sample.
    const Signal shortest = audible(
        renderOne(sampleRate, kind, tuned(0.5f, 0.0f), 1.5), sampleRate);
    CHECK_NEAR(lastSound(shortest, sampleRate, 1e-4 * peak(shortest)),
               (32768.0 / 16.0 + 1.5) / clock + latency, 0.003);
}

void testRetrigger(const double sampleRate, const Cymbal::Kind kind) {
    // A new trigger resets the counter and the envelope with it.
    const Signal once = renderOne(sampleRate, kind, tuned(0.5f), 1.5);
    const Signal twice =
        render(sampleRate, kind, tuned(0.5f),
               {{0.0, kLevelAccent}, {0.4, kLevelAccent}}, 1.5);
    const double first =
        level(audible(once, sampleRate), sampleRate, 0.0, 0.05);
    const double again =
        level(audible(twice, sampleRate), sampleRate, 0.4, 0.45);
    CHECK_NEAR(decibels(again / first), 0.0, 0.5);
    const Signal tail = audible(twice, sampleRate);
    CHECK_NEAR(lastSound(tail, sampleRate, 1e-4 * peak(tail)),
               0.4 + 32256.0 / Cymbal::clockHertz(kind, 0.5f), 0.003);
}

void testAccent(const double sampleRate) {
    const Cymbal::Params params;
    for (const Cymbal::Kind kind : kKinds) {
        const auto hit = [&](const float level) {
            return renderOne(sampleRate, kind, params, 0.3, level);
        };
        const Signal normal = hit(kLevelNormal);
        const Signal accent = hit(kLevelAccent);
        const Signal maximum = hit(kLevelMaximum);
        CHECK(peak(normal) < peak(accent));
        CHECK(peak(accent) < peak(maximum));
        // The accent is a gain: 8.2 dB (crash) and 7.6 dB (ride) for the 15
        // codes of the accent DAC between the levels 32/63 and 47/63.
        const double span = kind == Cymbal::Kind::Crash ? 8.2 : 7.6;
        CHECK_NEAR(decibels(peak(accent) / peak(normal)), span * 11.0 / 15.0,
                   0.02);
        const Signal code32 = hit(32.0f / 63.0f);
        CHECK_NEAR(decibels(peak(maximum) / peak(code32)), span, 0.02);
        if (verbose)
            std::printf("%.0f Hz: %s peak at level 10/63 %.3f, 21/63 %.3f, "
                        "47/63 %.3f\n",
                        sampleRate, name(kind), peak(normal), peak(accent),
                        peak(maximum));
    }
    // An accented crash with TUNE at its centre peaks near 0.5. The peak
    // changes a little with the host rate, because more or less of the
    // image band fits under the Nyquist frequency.
    const Signal crash =
        renderOne(sampleRate, Cymbal::Kind::Crash, params, 0.3);
    const Signal ride = renderOne(sampleRate, Cymbal::Kind::Ride, params, 0.3);
    CHECK_NEAR(peak(crash), 0.5, 0.12);
    // The ride is quieter, as in the hardware: its gain is 6.65 dB lower.
    CHECK(peak(ride) < 0.7 * peak(crash));
    CHECK(peak(ride) > 0.3 * peak(crash));
}

// The staircase of the DAC has an image of every component f of the data
// at clock - f, clock + f, and so on, with the weight sinc^2(f / clock) of
// the hold. The output filter then acts on each. So the power of an image
// band follows from the power of the band it mirrors.
void testImages(const Cymbal::Kind kind) {
    const double sampleRate = 192000.0;
    const float tune = 0.0f;
    const Signal signal = renderOne(sampleRate, kind, tuned(tune), 1.3);
    const std::size_t size = std::size_t{1} << 18;
    const std::vector<double> power = powerSpectrum(signal, size);
    const double binHertz = sampleRate / static_cast<double>(size);
    const double clock = Cymbal::clockHertz(kind, tune);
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
    // At the lowest TUNE the first image band reaches down to 14 kHz and is
    // a part of the sound.
    const double base = bandPower(power, sampleRate, 4000.0, 12000.0);
    const double image =
        bandPower(power, sampleRate, clock - 12000.0, clock - 4000.0);
    CHECK(10.0 * std::log10(image / base) > -12.0);
    // Above the step low-pass of the renderer there is nothing.
    const double total = bandPower(power, sampleRate, 20.0, 96000.0);
    const double top = bandPower(power, sampleRate, 89600.0, 96000.0);
    CHECK(10.0 * std::log10(top / total) < -25.0);
    if (verbose)
        std::printf("%s images at 192 kHz, TUNE 0: worst error against "
                    "sinc^2 x filter %.2f dB; first image %.1f dB against its "
                    "base band; 89.6-96 kHz %.1f dB against the total\n",
                    name(kind), worst, 10.0 * std::log10(image / base),
                    10.0 * std::log10(top / total));
}

// A render at 44.1 kHz or 96 kHz holds the same signal as a render at
// 192 kHz, up to the edge of its step low-pass. Aliasing would show as a
// difference: a staircase that is sampled without care has aliases 20 dB to
// 30 dB under the signal.
void testAliasing(const Cymbal::Kind kind) {
    const int latency = Cymbal(kind).latencySamples();
    for (const float tune : {0.0f, 0.5f, 1.0f}) {
        const Cymbal::Params params = tuned(tune);
        const double seconds = 0.25;
        const Signal reference = renderOne(192000.0, kind, params, 0.3);
        const std::vector<double> low = frequencies(300.0, 15000.0, 120);
        const std::vector<double> high = frequencies(300.0, 32000.0, 120);
        const double error44 = spectrumError(
            spectrumAt(renderOne(44100.0, kind, params, 0.3), 44100.0, latency,
                       low, seconds),
            spectrumAt(reference, 192000.0, latency, low, seconds));
        const double error96 = spectrumError(
            spectrumAt(renderOne(96000.0, kind, params, 0.3), 96000.0, latency,
                       high, seconds),
            spectrumAt(reference, 192000.0, latency, high, seconds));
        CHECK(error44 < -50.0);
        CHECK(error96 < -50.0);
        if (verbose)
            std::printf("%s TUNE %.1f: 44.1 kHz against 192 kHz below 15 kHz: "
                        "%.1f dB; 96 kHz against 192 kHz below 32 kHz: "
                        "%.1f dB\n",
                        name(kind), tune, error44, error96);
    }
}

void testStockParameters(const double sampleRate, const Cymbal::Kind kind) {
    // The default Params are the stock positions, and a voice that never
    // got parameters plays the same.
    Cymbal::Params stock;
    stock.tune = 0.5f;
    stock.decay = 1.0f;
    Cymbal untouched(kind);
    untouched.prepare(sampleRate);
    Cymbal withDefaults(kind);
    withDefaults.prepare(sampleRate);
    withDefaults.setParams(Cymbal::Params{});
    Cymbal returned(kind);
    returned.prepare(sampleRate);
    returned.setParams(tuned(0.9f, 0.3f));
    returned.setParams(stock);
    untouched.trigger(kLevelAccent);
    withDefaults.trigger(kLevelAccent);
    returned.trigger(kLevelAccent);
    bool equal = true;
    bool sounds = false;
    for (int n = 0; n < static_cast<int>(sampleRate); ++n) {
        const float a = untouched.process();
        const float b = withDefaults.process();
        const float c = returned.process();
        equal = equal && a == b && a == c;
        sounds = sounds || a != 0.0f;
    }
    CHECK(equal);
    CHECK(sounds);
}

void testRobustness(const double sampleRate, const Cymbal::Kind kind) {
    std::uint32_t state = 0x7654321u;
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
    Cymbal voice(kind);
    voice.prepare(sampleRate);
    bool finite = true;
    double highest = 0.0;
    for (int block = 0; block < 600; ++block) {
        Cymbal::Params params;
        params.tune = value();
        params.decay = value();
        voice.setParams(params);
        if (random() < 0.7f)
            voice.trigger(value());
        const int length = 1 + static_cast<int>(random() * 2000.0f);
        for (int n = 0; n < length; ++n) {
            const float sample = voice.process();
            finite = finite && std::isfinite(sample);
            highest = std::max(highest, static_cast<double>(std::abs(sample)));
        }
    }
    CHECK(finite);
    // The highest level, code 63, is 23 dB above an accented step.
    CHECK(highest < 16.0);
    CHECK(highest > 0.2);

    // Sample rates that make no sense do not break the voice.
    for (const double rate : {0.0, -48000.0, 1.0e12,
                              std::numeric_limits<double>::quiet_NaN()}) {
        Cymbal odd(kind);
        odd.prepare(rate);
        odd.trigger(kLevelAccent);
        bool ok = true;
        for (int n = 0; n < 2000; ++n)
            ok = ok && std::isfinite(odd.process());
        CHECK(ok);
    }
    // A voice that was never prepared is silent.
    Cymbal unprepared(kind);
    unprepared.trigger(kLevelAccent);
    CHECK(unprepared.process() == 0.0f);
}

} // namespace

int main(const int argc, char**) {
    verbose = argc > 1;
    testClock();
    for (const double sampleRate : {44100.0, 96000.0}) {
        for (const Cymbal::Kind kind : kKinds) {
            testSilenceBeforeTrigger(sampleRate, kind);
            testLength(sampleRate, kind);
            testDecayTimes(sampleRate, kind);
            testDecayParameter(sampleRate, kind);
            testRetrigger(sampleRate, kind);
            testStockParameters(sampleRate, kind);
            testRobustness(sampleRate, kind);
        }
        testAccent(sampleRate);
    }
    for (const Cymbal::Kind kind : kKinds) {
        testEnvelopeLaw(kind);
        testImages(kind);
        testAliasing(kind);
    }
    return test::result("cymbal");
}
