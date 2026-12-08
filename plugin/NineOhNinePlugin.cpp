#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "DistrhoPlugin.hpp"

#include "FactoryPatterns.generated.hpp"
#include "NineOhNineDSP.hpp"
#include "MidiFile.hpp"
#include "NineOhNineSequencer.hpp"
#include "NineOhNineShared.hpp"
#include "Parameters.hpp"
#include "Pattern.hpp"
#include "PatternStore.hpp"

START_NAMESPACE_DISTRHO

class NineOhNinePlugin final : public nineohnine::plugin::NineOhNinePluginBase {
public:
    NineOhNinePlugin()
        : NineOhNinePluginBase(
              nineohnine::plugin::kParameterCount,
              static_cast<std::uint32_t>(nineohnine::plugin::kPrograms.size()),
              nineohnine::plugin::kStateCount) {
        using namespace nineohnine::plugin;
        for (std::uint32_t i = 0; i < kParameterCount; ++i)
            parameters_[i].store(kParameterSpecs[i].defaultValue,
                                 std::memory_order_relaxed);
        for (int index = 0; index < kPatternCount; ++index)
            shared.store.store(
                index, kFactoryPatterns[static_cast<std::size_t>(index)].pattern);
#if defined(NINEOHNINE_PREVIEW) && !defined(NINEOHNINE_PREVIEW_SILENT)
        // The preview program has no host. It plays the first pattern at
        // once, at its own tempo.
        parameters_[kParameterRun].store(1.0f, std::memory_order_relaxed);
        parameters_[kParameterHostSync].store(0.0f, std::memory_order_relaxed);
#endif
        dsp_.setVoiceOutputsAvailable(DISTRHO_PLUGIN_NUM_OUTPUTS > 2);
        dsp_.setSampleRate(getSampleRate());
        dsp_.reset(parameterSnapshot());
        sequencer_.reset();
    }

protected:
    const char* getLabel() const override { return "nineohnine"; }
    const char* getDescription() const override {
        return "A drum machine with the voices and the sequencer of the "
               "TR-909.";
    }
    const char* getMaker() const override { return "Helge Sverre"; }
    const char* getHomePage() const override { return "https://helgesver.re"; }
    const char* getLicense() const override { return "GPL-3.0-or-later"; }
    std::uint32_t getVersion() const override { return d_version(0, 2, 0); }

    void initAudioPort(const bool input, const std::uint32_t index,
                       AudioPort& port) override {
        using namespace nineohnine::plugin;
        if (input || index < 2) {
            port.groupId = kPortGroupStereo;
            Plugin::initAudioPort(input, index, port);
            return;
        }
        // One output for each sound source. Each is a group of its own, so
        // that a host shows it as a mono bus.
        const std::size_t source = index - 2;
        if (source >= kSourceNames.size())
            return;
        port.name = kSourceNames[source];
        port.symbol = String("out_") + kSourceSymbols[source];
        port.groupId = static_cast<std::uint32_t>(source);
    }

    void initPortGroup(const std::uint32_t groupId,
                       PortGroup& portGroup) override {
        using namespace nineohnine::plugin;
        if (groupId < kSourceNames.size()) {
            portGroup.name = kSourceNames[groupId];
            portGroup.symbol = String("voice_") + kSourceSymbols[groupId];
            return;
        }
        Plugin::initPortGroup(groupId, portGroup);
    }

    void initParameter(const std::uint32_t index,
                       Parameter& parameter) override {
        using namespace nineohnine::plugin;
        if (index >= kParameterCount)
            return;

        const ParameterSpec& spec = kParameterSpecs[index];
        parameter.name = spec.name;
        parameter.symbol = spec.symbol;
        parameter.unit = spec.unit;
        parameter.ranges.min = spec.minimum;
        parameter.ranges.max = spec.maximum;
        parameter.ranges.def = spec.defaultValue;
        if (spec.automatable)
            parameter.hints |= kParameterIsAutomatable;
        if (spec.integer)
            parameter.hints |= kParameterIsInteger;
        if (index == kParameterMode) {
            setEnumeration(parameter, kModeNames);
        } else if (index == kParameterPlayMode) {
            setEnumeration(parameter, kPlayModeNames);
        } else if (index == kParameterDelayTime) {
            setEnumeration(parameter, kDelayTimeNames);
        } else if (index == kParameterOutputs) {
            setEnumeration(parameter, kOutputsNames);
        } else if (index == kParameterRun || index == kParameterIntSeq ||
                   index == kParameterHostSync) {
            parameter.hints |= kParameterIsBoolean;
            setEnumeration(parameter, kSwitchNames);
        }
    }

    void initProgramName(const std::uint32_t index,
                         String& programName) override {
        if (index < nineohnine::plugin::kPrograms.size())
            programName = nineohnine::plugin::kPrograms[index].name;
    }

    // A kit sets the sound parameters and the effects. It does not change
    // the sequencer or the output routing.
    void loadProgram(const std::uint32_t index) override {
        using namespace nineohnine::plugin;
        if (index >= kPrograms.size())
            return;
        for (std::uint32_t i = 0; i < kParameterCount; ++i)
            if (isKitParameter(i))
                parameters_[i].store(programValue(kPrograms[index], i),
                                     std::memory_order_relaxed);
    }

    void initState(const std::uint32_t index, State& state) override {
        using namespace nineohnine::plugin;
        if (index == 0) {
            state.key = kStateUiScale;
            state.label = "Editor size";
            state.defaultValue = "100";
        } else if (index == 1) {
            state.key = kStateMutes;
            state.label = "Mute and solo";
            state.defaultValue = "00000000000";
        } else if (index < static_cast<std::uint32_t>(kStateCount)) {
            const int pattern = static_cast<int>(index) - 2;
            state.key = patternStateKey(pattern).text;
            state.label = String("Pattern ") + String(pattern + 1);
            char text[kPatternTextLength + 1];
            patternToText(
                kFactoryPatterns[static_cast<std::size_t>(pattern)].pattern,
                text);
            state.defaultValue = text;
        }
    }

    String getState(const char* const key) const override {
        using namespace nineohnine::plugin;
        if (std::strcmp(key, kStateUiScale) == 0)
            return String(uiScale_.load(std::memory_order_relaxed));
        if (std::strcmp(key, kStateMutes) == 0) {
            char text[kVoiceCount + 1];
            shared.store.mutesToText(text);
            return String(text);
        }
        const int pattern = patternForStateKey(key);
        if (pattern >= 0) {
            char text[kPatternTextLength + 1];
            patternToText(shared.store.load(pattern), text);
            return String(text);
        }
        return String();
    }

    void setState(const char* const key, const char* const value) override {
        using namespace nineohnine::plugin;
        if (std::strcmp(key, kStateUiScale) == 0) {
            const int scale = std::atoi(value);
            uiScale_.store(scale >= 125 ? (scale >= 150 ? 150 : 125)
                                        : (scale <= 75 ? 75 : 100),
                           std::memory_order_relaxed);
            return;
        }
        if (std::strcmp(key, kStateMutes) == 0) {
            shared.store.mutesFromText(value);
            return;
        }
        const int index = patternForStateKey(key);
        if (index < 0)
            return;
        Pattern pattern;
        if (patternFromText(value, pattern))
            shared.store.store(index, pattern);
    }

    float getParameterValue(const std::uint32_t index) const override {
        if (index >= nineohnine::plugin::kParameterCount)
            return 0.0f;
        return parameters_[index].load(std::memory_order_relaxed);
    }

    void setParameterValue(const std::uint32_t index,
                           const float value) override {
        if (index >= nineohnine::plugin::kParameterCount)
            return;
        parameters_[index].store(
            nineohnine::plugin::clampParameter(index, value),
            std::memory_order_relaxed);
    }

    void activate() override {
        dsp_.setSampleRate(getSampleRate());
        dsp_.reset(parameterSnapshot());
        sequencer_.reset();
        hostWasPlaying_ = false;
    }

    void sampleRateChanged(const double sampleRate) override {
        dsp_.setSampleRate(sampleRate);
        dsp_.reset(parameterSnapshot());
    }

    void run(const float**, float** outputs, const std::uint32_t frames,
             const MidiEvent* const midiEvents,
             const std::uint32_t midiEventCount) override {
        using namespace nineohnine::plugin;
        if (outputs == nullptr || outputs[0] == nullptr ||
            outputs[1] == nullptr)
            return;

        const NineOhNineDSP::Parameters parameters = parameterSnapshot();
        const double sampleRate = dsp_.sampleRate();
        eventCount_ = 0;

        const int requested = static_cast<int>(parameters[kParameterPattern]);
        const int playMode = static_cast<int>(parameters[kParameterPlayMode]);

        // Notes from the host: hits, and pattern numbers in the Host Note
        // mode.
        for (std::uint32_t i = 0; i < midiEventCount; ++i) {
            const MidiEvent& event = midiEvents[i];
            if (event.size < 3 || event.size > MidiEvent::kDataSize)
                continue;
            const int status = event.data[0] & 0xf0;
            const int channel = event.data[0] & 0x0f;
            const int note = event.data[1] & 0x7f;
            const int velocity = event.data[2] & 0x7f;
            if (status != 0x90 || velocity == 0)
                continue;
            if (playMode == kPlayModeHostNote &&
                channel == kPatternSelectChannel) {
                if (note < kPatternCount)
                    noteSelected_ = note;
                continue;
            }
            const int voice = voiceForNote(note);
            if (voice >= 0 && shared.store.audible(voice))
                addEvent(event.frame < frames ? event.frame : frames - 1,
                         voice, velocityLevel(velocity));
        }

        // The transport. With Host Sync the sequencer follows the position
        // and the tempo of the host. Without it, or while the host stands
        // still, the Run parameter starts and stops the sequencer.
        const TimePosition& time = getTimePosition();
        const bool intSeq = parameters[kParameterIntSeq] >= 0.5f;
        const bool hostSync = parameters[kParameterHostSync] >= 0.5f;
        const bool hostPlaying = hostSync && time.playing;
        const bool wantRun =
            intSeq && (hostPlaying || parameters[kParameterRun] >= 0.5f);
        double bpm = parameters[kParameterTempo];
        if (hostSync && time.bbt.valid && time.bbt.beatsPerMinute > 0.0)
            bpm = time.bbt.beatsPerMinute;
        const double ticksPerFrame = bpm * kTicksPerQuarter / (60.0 * sampleRate);
        // The delay keeps time with the sequencer.
        dsp_.setTempo(bpm);
        dsp_.setParameters(parameters);

        if (!wantRun) {
            if (sequencer_.running())
                sequencer_.stop();
        } else {
            if (!sequencer_.running()) {
                sequencer_.start();
                playing_ = playMode == kPlayModeHostNote ? noteSelected_
                                                         : requested;
                lastRequested_ = requested;
                expectedTicks_ = -1.0;
            }
            if (hostPlaying && time.bbt.valid) {
                const double ticks = hostTicks(time);
                // Move only when the host started or jumped. Between those
                // the sequencer counts by itself, so rounding in the host
                // position cannot move a step.
                if (!hostWasPlaying_ || expectedTicks_ < 0.0 ||
                    std::abs(ticks - expectedTicks_) > 0.5)
                    sequencer_.locate(ticks, shared.store.load(playing_));
                expectedTicks_ = ticks + ticksPerFrame * frames;
            } else {
                expectedTicks_ = -1.0;
            }
        }
        hostWasPlaying_ = hostPlaying;

        sequencer_.processBlock(
            frames, sampleRate, bpm, parameters[kParameterTotalAccent],
            [&](const bool cycleStart) noexcept {
                if (cycleStart)
                    choosePattern(requested, playMode);
                return shared.store.load(playing_);
            },
            [&](const std::uint32_t frame, const int voice,
                const float level) noexcept {
                if (shared.store.audible(voice))
                    addEvent(frame, voice, level);
            });

        sortEvents();
        std::size_t next = 0;
        for (std::uint32_t i = 0; i < frames; ++i) {
            while (next < eventCount_ && events_[next].frame <= i) {
                const Event& event = events_[next++];
                dsp_.trigger(event.voice, event.level);
                shared.hits[static_cast<std::size_t>(event.voice)].fetch_add(
                    1, std::memory_order_relaxed);
            }
            const Frame output = dsp_.process();
#ifdef NINEOHNINE_PREVIEW_SILENT
            // The screenshot build must not play.
            (void)output;
            outputs[0][i] = 0.0f;
            outputs[1][i] = 0.0f;
#else
            outputs[0][i] = safeOutputSample(output.left);
            outputs[1][i] = safeOutputSample(output.right);
#endif
#if DISTRHO_PLUGIN_NUM_OUTPUTS > 2
            for (std::size_t source = 0; source < kSourceCount; ++source)
                if (outputs[source + 2] != nullptr)
                    outputs[source + 2][i] =
                        safeOutputSample(output.voices[source]);
#endif
        }

        shared.running.store(sequencer_.running(), std::memory_order_relaxed);
        shared.step.store(sequencer_.step(), std::memory_order_relaxed);
        shared.playingPattern.store(
            sequencer_.running() ? playing_ : requested,
            std::memory_order_relaxed);
        shared.tempo.store(static_cast<float>(bpm), std::memory_order_relaxed);
    }

private:
    struct Event {
        std::uint32_t frame;
        int voice;
        float level;
    };

    template <std::size_t Size>
    static void setEnumeration(Parameter& parameter,
                               const std::array<const char*, Size>& names) {
        parameter.enumValues.count = static_cast<std::uint8_t>(Size);
        parameter.enumValues.restrictedMode = true;
        parameter.enumValues.values = new ParameterEnumerationValue[Size];
        for (std::size_t index = 0; index < Size; ++index) {
            parameter.enumValues.values[index].value =
                parameter.ranges.min + static_cast<float>(index);
            parameter.enumValues.values[index].label = names[index];
        }
    }

    // The position of the host in sequencer ticks from the start of the
    // song.
    static double hostTicks(const TimePosition& time) noexcept {
        const double beatType = time.bbt.beatType > 0.0f ? time.bbt.beatType : 4.0;
        const double beatsPerBar =
            time.bbt.beatsPerBar > 0.0f ? time.bbt.beatsPerBar : 4.0;
        const double ticksPerBeat =
            time.bbt.ticksPerBeat > 0.0 ? time.bbt.ticksPerBeat : 1920.0;
        const double beats =
            static_cast<double>(time.bbt.bar > 0 ? time.bbt.bar - 1 : 0) *
                beatsPerBar +
            static_cast<double>(time.bbt.beat > 0 ? time.bbt.beat - 1 : 0) +
            time.bbt.tick / ticksPerBeat;
        return beats * 4.0 / beatType * nineohnine::plugin::kTicksPerQuarter;
    }

    // Called before each first step of the pattern.
    void choosePattern(const int requested, const int playMode) noexcept {
        using namespace nineohnine::plugin;
        if (playMode == kPlayModeHostNote) {
            playing_ = noteSelected_;
        } else if (playMode == kPlayModeChain && requested == lastRequested_ &&
                   sequencer_.cycles() > 0) {
            // The next pattern of the bank that has steps.
            const int bank = playing_ / kPatternsPerBank;
            for (int offset = 1; offset <= kPatternsPerBank; ++offset) {
                const int candidate =
                    bank * kPatternsPerBank +
                    (playing_ % kPatternsPerBank + offset) % kPatternsPerBank;
                if (shared.store.hasSteps(candidate)) {
                    playing_ = candidate;
                    break;
                }
            }
        } else {
            playing_ = requested;
        }
        lastRequested_ = requested;
    }

    void addEvent(const std::uint32_t frame, const int voice,
                  const float level) noexcept {
        if (eventCount_ < events_.size())
            events_[eventCount_++] = {frame, voice, level};
    }

    // Orders the hits by frame. Hits of the same frame keep their order.
    void sortEvents() noexcept {
        for (std::size_t i = 1; i < eventCount_; ++i) {
            const Event event = events_[i];
            std::size_t at = i;
            while (at > 0 && events_[at - 1].frame > event.frame) {
                events_[at] = events_[at - 1];
                --at;
            }
            events_[at] = event;
        }
    }

    nineohnine::plugin::NineOhNineDSP::Parameters
    parameterSnapshot() const noexcept {
        nineohnine::plugin::NineOhNineDSP::Parameters result{};
        for (std::uint32_t i = 0; i < nineohnine::plugin::kParameterCount; ++i)
            result[i] = parameters_[i].load(std::memory_order_relaxed);
        return result;
    }

    std::array<std::atomic<float>, nineohnine::plugin::kParameterCount>
        parameters_;
    nineohnine::plugin::NineOhNineDSP dsp_;
    nineohnine::plugin::Sequencer sequencer_;
    std::array<Event, 256> events_{};
    std::size_t eventCount_ = 0;
    std::atomic<int> uiScale_{100};
    int playing_ = 0;
    int lastRequested_ = 0;
    int noteSelected_ = 0;
    double expectedTicks_ = -1.0;
    bool hostWasPlaying_ = false;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NineOhNinePlugin)
};

Plugin* createPlugin() { return new NineOhNinePlugin(); }

END_NAMESPACE_DISTRHO
