#pragma once

// The hi-hat. The hardware has one voice for the closed and the open hat:
// one address counter, one ROM, one envelope capacitor and one VCA. A new
// trigger restarts all of them, so a closed hat cuts an open hat at once.
//
// The ROM holds two recordings. The open hat is 24,576 samples at 0x0000.
// The closed hat is 8,192 samples at 0x6000. It is not a short open hat.
// The clock runs at 31.57 kHz: 778 ms for the open hat, 259 ms for the
// closed hat. rom_playback.h describes the path from the ROM to the output.
//
// The envelope is the charge of C135, 1 uF. The trigger empties it for
// 2 ms, and the VCA is fully open for that time. Then the capacitor charges
// and the gain falls as exp(-t / tau):
//
// - Open: through R452 100 k + OH DECAY 1 M(A), in parallel with R453 220 k.
// - Closed: the same paths, and R451 10 k + CH DECAY 100 k(B) in parallel.
//   So the OH DECAY knob also makes the closed hat longer.
//
// The recordings were made flat before Roland stored them. The envelope
// gives them their decay back.
//
// Where the service notes and measurements of real units disagree, this
// file follows the measurements (the Lemus project, on the AudioRealism
// recordings of one unit):
//
// - The clock. The notes say "about 60 kHz" divided by two. Two units ran
//   at 31.57 kHz.
// - The open decay. The parts give 69 ms to 183 ms, and a clean audio taper
//   for the pot. The unit gave 68.6 ms to 168.1 ms with its own curve, so
//   OH DECAY uses the measured table. The parts of the closed path agree
//   with the unit within 8 %, so CH DECAY is computed from them.
// - The accent. The parts give 0.51 dB per code of the accent DAC. The unit
//   gave 7.0 dB (closed) and 7.3 dB (open) for 15 codes: 0.477 dB per code.
//
// Extended parameters:
//
// - `tune` moves the clock by one octave each way. Pitch and length change
//   together. The envelope does not change, as with the tune modification
//   that owners make to the hardware.
// - `tone` at 0.5 is the early board: C134 is 10 uF and the level stage
//   passes everything above 0.72 Hz. Above 0.5 the corner of that high-pass
//   rises. At 0.75 it is the 723 Hz of the boards from serial number 415300
//   (C134 0.01 uF), at 1 it is 2.9 kHz. Below 0.5 a 12 dB per octave
//   low-pass comes down from above the audio band to 800 Hz.
//
// The output has a latency of latencySamples().

#include "common.h"
#include "rom_data.generated.h"
#include "rom_playback.h"

namespace nineohnine::dsp {

// The closed hat region of the public ROM image starts with 65 samples of
// silence (2.06 ms). The voice skips this number of samples, so the closed
// hat sounds at the trigger.
//
// It is an open question if the silence is in the chip or if it is an offset
// of the capture that the image comes from. No dump of a raw chip is public.
// Recordings of an open hat that a closed hat cuts show the closed hat
// starting at the trigger, with a median gap of -0.09 ms in 14 takes, so the
// silence is most probably not in the chip. Set this to 0 to play the
// region from its first address: the closed hat then starts 2.06 ms late.
inline constexpr int kClosedLeadSamples = 65;

class HiHat {
public:
    struct Params {
        float closedDecay = 0.5f; // 909 CH DECAY
        float openDecay = 0.5f;   // 909 OH DECAY
        float tune = 0.5f; // extended: sample clock, 0.5 = stock 31.57 kHz,
                           // +-1 octave
        float tone = 0.5f; // extended: 0.5 = stock; below darkens (lower
                           // low-pass), above thins (the 723 Hz high-pass
                           // of late units is reached at 0.75, more above)
    };

    // The clock of the hardware, in samples per second.
    static constexpr double kClockHertz = 31570.0;
    static constexpr int kOpenSamples = 0x6000;
    static constexpr int kClosedSamples = 0x2000;
    static constexpr int kClosedAddress = 0x6000;

    // The sample clock for a position of the tune knob.
    static double clockHertz(const float tune) noexcept {
        const double position = sanitise(tune);
        return kClockHertz * std::pow(2.0, 2.0 * (position - 0.5));
    }

    // The time constant of the envelope after the hold.
    static double decaySeconds(const Params& params, const bool open) noexcept {
        // OH DECAY: the measured time constant of the open hat at five
        // positions of the knob, with straight lines between them. It
        // includes R453.
        const double position = 4.0 * sanitise(params.openDecay);
        const std::size_t index =
            std::min(static_cast<std::size_t>(position), std::size_t{3});
        const double fraction = position - static_cast<double>(index);
        const double from = kOpenDecaySeconds[index];
        const double to = kOpenDecaySeconds[index + 1];
        const double openSeconds = from + fraction * (to - from);
        if (open)
            return openSeconds;
        // CH DECAY adds R451 + VR21 in parallel.
        const double closedPathSeconds =
            kEnvelopeFarads *
            (kClosedPathOhms + kClosedPotOhms * sanitise(params.closedDecay));
        return 1.0 / (1.0 / openSeconds + 1.0 / closedPathSeconds);
    }

    void prepare(const double sampleRate) {
        sampleRate_ = rom::usableSampleRate(sampleRate);
        renderer_.prepare(sampleRate_);
        reset();
        update();
    }

    void reset() noexcept {
        renderer_.reset();
        dac_.reset();
        lowpass_ = {};
        highpass_ = rom::OnePole{};
        running_ = false;
        closed_ = true;
        counter_ = 0;
        nextTick_ = 0.0;
        restSamples_ = 0.0;
        envelope_ = 0.0;
        holdSeconds_ = 0.0;
        accent_ = 1.0;
    }

    void setParams(const Params& params) noexcept {
        params_.closedDecay = limited(params.closedDecay);
        params_.openDecay = limited(params.openDecay);
        params_.tune = limited(params.tune);
        params_.tone = limited(params.tone);
        update();
    }

    // Restarts the one voice: a closed hat chokes an open hat.
    void trigger(const float level, const bool open) noexcept {
        if (sampleRate_ <= 0.0)
            return;
        if (!running_) {
            // The oscillator is gated. It starts with the trigger, and the
            // latch takes the first sample 1.5 clock periods later. When
            // the voice runs, the oscillator keeps its phase.
            dac_.rest(restSamples_ / sampleRate_);
            nextTick_ = 1.5 * period_;
        }
        running_ = true;
        closed_ = !open;
        counter_ = 0;
        length_ = open ? kOpenSamples : kClosedSamples;
        accent_ = kOutputScale * rom::accentGain(level, kAccentDecibelsPerCode);
        // Q74 holds C135 empty while the trigger pulse is high. The first
        // tick subtracts one clock period.
        envelope_ = 1.0;
        holdSeconds_ = kHoldSeconds - nextTick_ / sampleRate_ + tickSeconds_;
        updateDecay();
        // The VCA opens at once, on the code that the latch still holds.
        renderer_.step(0.0, static_cast<float>(accent_ * dac_.held()));
    }

    float process() noexcept {
        if (running_) {
            while (running_ && nextTick_ <= 1.0) {
                tick(nextTick_);
                nextTick_ += period_;
            }
            nextTick_ -= 1.0;
        } else {
            restSamples_ += 1.0;
            if (renderer_.settled()) {
                lowpass_[0].flush();
                lowpass_[1].flush();
                highpass_.flush();
            }
        }
        double signal = static_cast<double>(renderer_.next());
        if (darkens_) {
            signal = lowpass_[0].lowpass(signal, lowpassGain_);
            signal = lowpass_[1].lowpass(signal, lowpassGain_);
        }
        signal -= highpass_.lowpass(signal, highpassGain_);
        if (!std::isfinite(signal)) {
            reset();
            return 0.0f;
        }
        return static_cast<float>(signal);
    }

    // The delay of the output in host samples.
    int latencySamples() const noexcept { return rom::kStepLatency; }

private:
    // C135.
    static constexpr double kEnvelopeFarads = 1.0e-6;
    // R451 and VR21.
    static constexpr double kClosedPathOhms = 10.0e3;
    static constexpr double kClosedPotOhms = 100.0e3;
    // The width of the trigger pulse.
    static constexpr double kHoldSeconds = 0.002;
    // The measured time constant of the open hat with OH DECAY at 0, 25, 50,
    // 75 and 100 %.
    static constexpr std::array<double, 5> kOpenDecaySeconds = {
        0.0686, 0.1080, 0.1223, 0.1344, 0.1681};
    static constexpr double kAccentDecibelsPerCode = 0.477;
    // The voice stops when the envelope is 120 dB down. The hardware counts
    // on, without sound.
    static constexpr double kEnvelopeFloor = 1.0e-6;
    // Fitted: an accented closed hat with the knobs at their centre peaks
    // at 0.5 at a host rate of 48 kHz.
    static constexpr double kOutputScale = 0.485;
    // The level stage: R444 22 k with C134 10 uF, or 0.01 uF on late boards.
    static constexpr double kEarlyHighpassHertz = 0.7234;
    static constexpr double kLateHighpassHertz = 723.4;
    // Chosen, not from the hardware: the ends of the tone knob.
    static constexpr double kThinnestHighpassHertz = 4.0 * kLateHighpassHertz;
    static constexpr double kDarkestLowpassHertz = 800.0;
    static constexpr double kOpenLowpassHertz = 40000.0;

    // A knob position from 0 to 1. A value that is not a number is the
    // centre.
    static float limited(const float value) noexcept {
        return clamp01(finiteOr(value, 0.5f));
    }

    static double sanitise(const float value) noexcept {
        return static_cast<double>(limited(value));
    }

    void update() noexcept {
        if (sampleRate_ <= 0.0)
            return;
        const double clock = clockHertz(params_.tune);
        period_ = sampleRate_ / clock;
        tickSeconds_ = 1.0 / clock;
        dac_.setClockRate(clock);
        updateDecay();

        const double tone = sanitise(params_.tone);
        double highpassHertz = kEarlyHighpassHertz;
        if (tone > 0.75) {
            highpassHertz = exponentialMap(kLateHighpassHertz,
                                           kThinnestHighpassHertz,
                                           (tone - 0.75) / 0.25);
        } else if (tone > 0.5) {
            highpassHertz = exponentialMap(kEarlyHighpassHertz,
                                           kLateHighpassHertz,
                                           (tone - 0.5) / 0.25);
        }
        highpassGain_ = rom::onePoleGain(highpassHertz, sampleRate_);
        darkens_ = tone < 0.5;
        lowpassGain_ = rom::onePoleGain(
            exponentialMap(kDarkestLowpassHertz, kOpenLowpassHertz, tone / 0.5),
            sampleRate_);
    }

    void updateDecay() noexcept {
        decayRate_ = 1.0 / decaySeconds(params_, !closed_);
        decayPerTick_ = std::exp(-tickSeconds_ * decayRate_);
    }

    // One tick of the sample clock at `position` inside the host sample.
    void tick(const double position) noexcept {
        // IC72a stops the counter at 0x6000 (open) or 0x2000 (closed) and
        // closes the VCA.
        if (counter_ >= length_) {
            stop(position);
            return;
        }
        const int lead = (counter_ + kClosedLeadSamples) & (kClosedSamples - 1);
        const int address = closed_ ? (kClosedAddress | lead) : counter_;
        ++counter_;
        const double sample =
            dac_.latch(kHiHatRom[static_cast<std::size_t>(address)]);
        if (holdSeconds_ > 0.0) {
            holdSeconds_ -= tickSeconds_;
            if (holdSeconds_ < 0.0)
                envelope_ = std::exp(holdSeconds_ * decayRate_);
        } else {
            envelope_ *= decayPerTick_;
        }
        if (envelope_ < kEnvelopeFloor) {
            stop(position);
            return;
        }
        renderer_.step(position,
                       static_cast<float>(accent_ * envelope_ * sample));
    }

    void stop(const double position) noexcept {
        renderer_.step(position, 0.0f);
        running_ = false;
        restSamples_ = 0.0;
    }

    Params params_{};
    double sampleRate_ = 0.0;
    rom::StepRenderer renderer_;
    rom::DacVca dac_;
    std::array<rom::OnePole, 2> lowpass_{};
    rom::OnePole highpass_;

    bool running_ = false;
    bool closed_ = true;
    int counter_ = 0;
    int length_ = kClosedSamples;
    double period_ = 1.0;      // host samples per clock tick
    double tickSeconds_ = 0.0; // seconds per clock tick
    double nextTick_ = 0.0;    // host samples from now to the next tick
    double restSamples_ = 0.0; // host samples since the clock stopped
    double envelope_ = 0.0;
    double holdSeconds_ = 0.0;
    double decayRate_ = 0.0;
    double decayPerTick_ = 0.0;
    double accent_ = 1.0;
    double highpassGain_ = 0.0;
    double lowpassGain_ = 1.0;
    bool darkens_ = false;
};

} // namespace nineohnine::dsp
