#pragma once

// The patterns and the mute switches, as the processor and the editor share
// them. Each value is one atomic byte, so a thread can read while another
// writes, without a lock. A reader can see a pattern of which some steps are
// new and some are old. Both are valid steps, and the next read is complete.
//
// The class does not depend on the plugin framework.

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "Pattern.hpp"

namespace nineohnine::plugin {

// What the mute switch of a voice says. A voice plays when no voice is in
// solo and it is not muted, or when it is in solo. A muted voice gets no new
// hits. A hit that sounds already rings out.
enum Mute : std::uint8_t { kMuteOff = 0, kMuteOn, kMuteSolo };

class PatternStore {
public:
    PatternStore() noexcept {
        const Pattern empty;
        for (int index = 0; index < kPatternCount; ++index)
            store(index, empty);
    }

    Pattern load(const int index) const noexcept {
        Pattern pattern;
        if (index < 0 || index >= kPatternCount)
            return pattern;
        const std::size_t base = static_cast<std::size_t>(index) * kCells;
        pattern.scale = cells_[base].load(std::memory_order_relaxed);
        pattern.lastStep = cells_[base + 1].load(std::memory_order_relaxed);
        pattern.shuffle = cells_[base + 2].load(std::memory_order_relaxed);
        pattern.flam = cells_[base + 3].load(std::memory_order_relaxed);
        std::size_t at = base + 4;
        for (auto& lane : pattern.steps)
            for (std::uint8_t& step : lane)
                step = cells_[at++].load(std::memory_order_relaxed);
        sanitisePattern(pattern);
        return pattern;
    }

    void store(const int index, Pattern pattern) noexcept {
        if (index < 0 || index >= kPatternCount)
            return;
        sanitisePattern(pattern);
        const std::size_t base = static_cast<std::size_t>(index) * kCells;
        cells_[base].store(pattern.scale, std::memory_order_relaxed);
        cells_[base + 1].store(pattern.lastStep, std::memory_order_relaxed);
        cells_[base + 2].store(pattern.shuffle, std::memory_order_relaxed);
        cells_[base + 3].store(pattern.flam, std::memory_order_relaxed);
        std::size_t at = base + 4;
        for (const auto& lane : pattern.steps)
            for (const std::uint8_t step : lane)
                cells_[at++].store(step, std::memory_order_relaxed);
    }

    // True when the pattern has a hit on a voice lane.
    bool hasSteps(const int index) const noexcept {
        if (index < 0 || index >= kPatternCount)
            return false;
        const std::size_t base =
            static_cast<std::size_t>(index) * kCells + 4 + kStepCount;
        for (std::size_t i = 0;
             i < static_cast<std::size_t>(kVoiceCount * kStepCount); ++i)
            if (cells_[base + i].load(std::memory_order_relaxed) != kStepOff)
                return true;
        return false;
    }

    std::uint8_t mute(const int voice) const noexcept {
        if (voice < 0 || voice >= kVoiceCount)
            return kMuteOff;
        return mutes_[static_cast<std::size_t>(voice)].load(
            std::memory_order_relaxed);
    }

    void setMute(const int voice, const std::uint8_t value) noexcept {
        if (voice < 0 || voice >= kVoiceCount)
            return;
        mutes_[static_cast<std::size_t>(voice)].store(
            value <= kMuteSolo ? value : kMuteOff, std::memory_order_relaxed);
    }

    // True when the voice gets new hits.
    bool audible(const int voice) const noexcept {
        if (voice < 0 || voice >= kVoiceCount)
            return false;
        bool solo = false;
        for (const auto& value : mutes_)
            solo = solo || value.load(std::memory_order_relaxed) == kMuteSolo;
        const std::uint8_t own = mute(voice);
        return solo ? own == kMuteSolo : own != kMuteOn;
    }

    // The mute switches as text: one digit for each voice.
    void mutesToText(char (&text)[kVoiceCount + 1]) const noexcept {
        for (int voice = 0; voice < kVoiceCount; ++voice)
            text[voice] = static_cast<char>('0' + mute(voice));
        text[kVoiceCount] = '\0';
    }

    // Reads the text form. A text with another length or another character
    // changes nothing.
    bool mutesFromText(const char* const text) noexcept {
        if (text == nullptr || std::strlen(text) != static_cast<std::size_t>(kVoiceCount))
            return false;
        for (int voice = 0; voice < kVoiceCount; ++voice)
            if (text[voice] < '0' || text[voice] > '2')
                return false;
        for (int voice = 0; voice < kVoiceCount; ++voice)
            setMute(voice, static_cast<std::uint8_t>(text[voice] - '0'));
        return true;
    }

private:
    static constexpr std::size_t kCells = kPatternTextLength;

    std::array<std::atomic<std::uint8_t>, kPatternCount * kCells> cells_{};
    std::array<std::atomic<std::uint8_t>, kVoiceCount> mutes_{};
};

// The keys of the plugin states.
inline constexpr const char* kStateUiScale = "ui_scale";
inline constexpr const char* kStateMutes = "mutes";
inline constexpr int kStateCount = 2 + kPatternCount;

// The key of the state that holds pattern `index`: "pattern_00" to
// "pattern_47".
struct PatternKey {
    char text[11];
};

inline PatternKey patternStateKey(const int index) noexcept {
    PatternKey key{};
    std::snprintf(key.text, sizeof(key.text), "pattern_%02d",
                  index < 0 ? 0 : index % 100);
    return key;
}

// The pattern that a state key names, or -1.
inline int patternForStateKey(const char* const key) noexcept {
    if (key == nullptr || std::strncmp(key, "pattern_", 8) != 0 ||
        std::strlen(key) != 10)
        return -1;
    if (key[8] < '0' || key[8] > '9' || key[9] < '0' || key[9] > '9')
        return -1;
    const int index = (key[8] - '0') * 10 + (key[9] - '0');
    return index < kPatternCount ? index : -1;
}

} // namespace nineohnine::plugin
