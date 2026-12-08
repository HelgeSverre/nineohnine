// The effects by themselves: the ducker, the ping-pong delay, the
// compressor and the drive. Each one is off at 0.

#include "check.h"
#include "effects.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace nineohnine::dsp;

namespace {

constexpr double kSampleRate = 48000.0;

} // namespace

int main() {
    // The ducker: 0 before a trigger, 1 within 2 ms after it, then a fall
    // that the release sets. At the centre the envelope is at 1/e after
    // about 126 ms.
    {
        Ducker ducker;
        ducker.prepare(kSampleRate);
        ducker.reset();
        for (int i = 0; i < 100; ++i)
            CHECK(ducker.process() == 0.0);
        ducker.trigger();
        double peak = 0.0;
        int peakAt = 0;
        std::vector<double> envelope;
        for (int i = 0; i < 48000; ++i) {
            envelope.push_back(ducker.process());
            if (envelope.back() > peak) {
                peak = envelope.back();
                peakAt = i;
            }
            CHECK(envelope.back() >= 0.0 && envelope.back() <= 1.0);
        }
        CHECK(peak == 1.0);
        CHECK(peakAt < 96);
        CHECK_NEAR(envelope[static_cast<std::size_t>(peakAt + 6048)],
                   std::exp(-1.0), 0.01);
        CHECK(envelope.back() < 1.0e-3);

        // A short release falls faster than a long one. Bad input is the
        // range limit.
        double after[3]{};
        const float positions[3] = {0.0f, 1.0f, NAN};
        for (int n = 0; n < 3; ++n) {
            ducker.reset();
            ducker.setRelease(positions[n]);
            ducker.trigger();
            for (int i = 0; i < 4800; ++i)
                after[n] = ducker.process();
        }
        CHECK(after[0] < 0.1);
        CHECK(after[1] > 0.7);
        CHECK(std::isfinite(after[2]));

        // A new trigger during the fall returns to 1.
        ducker.reset();
        ducker.setRelease(0.5f);
        ducker.trigger();
        for (int i = 0; i < 9600; ++i)
            ducker.process();
        ducker.trigger();
        double again = 0.0;
        for (int i = 0; i < 200; ++i)
            again = std::max(again, ducker.process());
        CHECK(again == 1.0);
    }

    // The delay: an impulse returns on the left after the time, on the
    // right after twice the time, and each pair is weaker than the last.
    {
        PingPongDelay delay;
        // Before prepare() the delay is silent and does not crash.
        CHECK(delay.process(1.0)[0] == 0.0);
        delay.prepare(kSampleRate);
        delay.setTime(0.1);
        delay.setFeedback(0.5f);
        delay.setTone(0.5f);
        delay.reset();
        std::vector<double> left;
        std::vector<double> right;
        for (int i = 0; i < 48000; ++i) {
            // A short burst at 2 kHz, inside the band of the filters.
            const double input =
                i < 96 ? std::sin(2.0 * kPi * 2000.0 * i / kSampleRate) : 0.0;
            const auto out = delay.process(input);
            left.push_back(out[0]);
            right.push_back(out[1]);
        }
        const auto energy = [](const std::vector<double>& signal,
                               const int from, const int to) {
            double sum = 0.0;
            for (int i = from; i < to; ++i)
                sum += signal[static_cast<std::size_t>(i)] *
                       signal[static_cast<std::size_t>(i)];
            return sum;
        };
        // Nothing before the time.
        CHECK(energy(left, 0, 4700) == 0.0);
        CHECK(energy(right, 0, 9500) == 0.0);
        const double l1 = energy(left, 4800, 5300);
        const double r1 = energy(right, 9600, 10100);
        const double l2 = energy(left, 14400, 14900);
        const double r2 = energy(right, 19200, 19700);
        std::printf("delay: L %.4f, R %.4f, L %.4f, R %.4f\n", l1, r1, l2, r2);
        CHECK(l1 > 1.0);
        CHECK_NEAR(r1, l1, l1 * 1.0e-9);
        CHECK(l2 > 0.0 && l2 < 0.3 * l1);
        CHECK_NEAR(r2, l2, l2 * 1.0e-9);
        // The right channel is silent while the left repeats, and the
        // reverse.
        CHECK(energy(right, 4800, 5300) == 0.0);
        CHECK(energy(left, 9600, 10100) < 1.0e-6 * l1);

        // Without feedback there is one pair only.
        delay.setFeedback(0.0f);
        delay.reset();
        double late = 0.0;
        for (int i = 0; i < 48000; ++i) {
            const auto out = delay.process(i == 0 ? 1.0 : 0.0);
            if (i > 10200)
                late += std::abs(out[0]) + std::abs(out[1]);
        }
        CHECK(late < 1.0e-6);

        // The tone: the dark end keeps less of a high burst than the thin
        // end, and more of a low burst.
        const auto kept = [&](const float tone, const double hertz) {
            delay.setTone(tone);
            delay.setFeedback(0.0f);
            delay.reset();
            double sum = 0.0;
            for (int i = 0; i < 9600; ++i) {
                const double input =
                    i < 2400 ? std::sin(2.0 * kPi * hertz * i / kSampleRate)
                             : 0.0;
                const double out = delay.process(input)[0];
                sum += out * out;
            }
            return sum;
        };
        CHECK(kept(0.0f, 9000.0) < 0.5 * kept(1.0f, 9000.0));
        CHECK(kept(0.0f, 200.0) > 2.0 * kept(1.0f, 200.0));

        // Full feedback and bad input: the output stays finite and falls.
        delay.setTone(0.5f);
        delay.setFeedback(5.0f);
        delay.setTime(NAN);
        delay.reset();
        double peakEarly = 0.0;
        double peakLate = 0.0;
        bool finite = true;
        for (int i = 0; i < 960000; ++i) {
            const auto out = delay.process(i < 4800 ? 1.0 : (i == 5000 ? NAN : 0.0));
            finite = finite && std::isfinite(out[0]) && std::isfinite(out[1]);
            const double magnitude = std::max(std::abs(out[0]), std::abs(out[1]));
            if (i < 96000)
                peakEarly = std::max(peakEarly, magnitude);
            if (i > 864000)
                peakLate = std::max(peakLate, magnitude);
        }
        CHECK(finite);
        CHECK(peakEarly > 0.1);
        CHECK(peakLate < 0.1 * peakEarly);

        // The range of the time: the shortest and the longest setting work.
        for (const double seconds : {0.0, 1.0e-6, 1.65, 100.0}) {
            delay.setTime(seconds);
            delay.reset();
            bool ok = true;
            for (int i = 0; i < 96000; ++i)
                ok = ok && std::isfinite(delay.process(i == 0 ? 1.0 : 0.0)[0]);
            CHECK(ok);
        }
    }

    // The compressor: gain 1 at 0; at the full setting a steady signal at
    // level 1 gets the gain of the curve, a quiet signal gets the make-up
    // gain only, and a louder signal gets less gain.
    {
        Compressor compressor;
        compressor.prepare(kSampleRate);
        compressor.reset();
        for (int i = 0; i < 4800; ++i)
            CHECK(compressor.process(3.0, -2.0, 0.0) == 1.0);
        const auto settle = [&](const double level, const double amount) {
            compressor.reset();
            double gain = 1.0;
            for (int i = 0; i < 48000; ++i)
                gain = compressor.process(level, -level, amount);
            return gain;
        };
        const double makeup = 0.25 * 0.75 * 24.0;
        CHECK_NEAR(20.0 * std::log10(settle(1.0, 1.0)), makeup - 0.75 * 24.0,
                   0.01);
        CHECK_NEAR(20.0 * std::log10(settle(0.001, 1.0)), makeup, 0.01);
        double last = 100.0;
        for (const double level : {0.01, 0.05, 0.1, 0.5, 1.0, 4.0}) {
            const double out = level * settle(level, 1.0);
            // The output still rises with the input, and the gain falls.
            CHECK(settle(level, 1.0) <= last + 1.0e-12);
            last = settle(level, 1.0);
            CHECK(out > 0.0);
        }
        // More of the control is more reduction of a loud signal.
        CHECK(settle(2.0, 0.25) < 1.0);
        CHECK(settle(2.0, 0.6) < settle(2.0, 0.25));
        // The gain moves without a jump near 0.
        CHECK_NEAR(settle(2.0, 1.0e-4), 1.0, 1.0e-3);
        // The start of a loud signal passes before the gain falls.
        compressor.reset();
        const double first = compressor.process(1.0, 1.0, 1.0);
        CHECK(first > settle(1.0, 1.0) * 2.0);
        CHECK(std::isfinite(compressor.process(NAN, INFINITY, 1.0)));
        CHECK(std::isfinite(compressor.process(1.0, 1.0, 5.0)));
    }

    // The drive: the signal itself at 0; a limit, odd symmetry and more
    // level for a quiet signal at the full setting.
    {
        Drive drive;
        drive.reset();
        for (int i = 0; i < 100; ++i) {
            const double x = std::sin(0.1 * i) * 3.0;
            CHECK(drive.process(x, 0.0) == x);
        }
        const auto run = [](const double amplitude, const double amount,
                            double& peak, double& sum) {
            Drive d;
            d.reset();
            peak = 0.0;
            sum = 0.0;
            for (int i = 0; i < 48000; ++i) {
                const double out = d.process(
                    amplitude * std::sin(2.0 * kPi * 100.0 * i / kSampleRate),
                    amount);
                peak = std::max(peak, std::abs(out));
                sum += out;
            }
        };
        double peak = 0.0;
        double sum = 0.0;
        run(10.0, 1.0, peak, sum);
        CHECK_NEAR(peak, 0.5, 0.01);
        CHECK(std::abs(sum) < 1.0);
        run(0.001, 1.0, peak, sum);
        CHECK_NEAR(peak, 0.002, 1.0e-5);
        // A small amount changes a normal signal a little.
        run(0.5, 0.05, peak, sum);
        CHECK_NEAR(peak, 0.5, 1.0e-3);
        // More drive is more level for a quiet signal.
        double quieter = 0.0;
        run(0.05, 0.3, quieter, sum);
        run(0.05, 0.8, peak, sum);
        CHECK(peak > quieter);
        // While the control moves, the output stays near the plain curve
        // tanh(k x) / k: no crackle. The sweep is slow and fast, up and
        // down, and through the point where the drive switches on.
        for (const double seconds : {2.0, 0.05, 0.005}) {
            for (const double hertz : {60.0, 2000.0}) {
                Drive sweep;
                sweep.reset();
                double worst = 0.0;
                double before = 0.0;
                const int frames = static_cast<int>(seconds * kSampleRate);
                for (int i = 0; i < 2 * frames; ++i) {
                    const double amount =
                        i < frames ? static_cast<double>(i) / frames
                                   : 2.0 - static_cast<double>(i) / frames;
                    const double x =
                        0.7 * std::sin(2.0 * kPi * hertz * i / kSampleRate);
                    const double k = 4.0 * amount * amount;
                    // The curve at the middle of the step, as the drive
                    // evaluates it.
                    const double middle = 0.5 * (x + before);
                    const double plain =
                        k > 1.0e-4 ? std::tanh(k * middle) / k *
                                         std::sqrt(k / std::tanh(k))
                                   : x;
                    worst = std::max(worst,
                                     std::abs(sweep.process(x, amount) - plain));
                    before = x;
                }
                if (worst >= 0.05)
                    std::fprintf(stderr, "drive sweep %g s at %g Hz: %g\n",
                                 seconds, hertz, worst);
                CHECK(worst < 0.05);
            }
        }
        // A small drive on a quiet signal adds no noise: the output is the
        // mean of two input samples to ten digits.
        {
            Drive quiet;
            quiet.reset();
            double worst = 0.0;
            double before = 0.0;
            for (int i = 0; i < 48000; ++i) {
                const double x =
                    1.0e-3 * std::sin(2.0 * kPi * 50.0 * i / kSampleRate);
                const double out = quiet.process(x, 0.006);
                if (i > 0)
                    worst = std::max(worst,
                                     std::abs(out - 0.5 * (x + before)));
                before = x;
            }
            CHECK(worst < 1.0e-10);
        }

        Drive d;
        CHECK(std::isfinite(d.process(NAN, 1.0)));
        CHECK(std::isfinite(d.process(1.0e300, 1.0)));
        CHECK(std::isfinite(d.process(-1.0e300, 1.0)));
    }

    return test::result("effects");
}
