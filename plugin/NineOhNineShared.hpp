#pragma once

// What the processor shows to the editor. The editor reads these values
// directly from the plugin instance. A host that runs the editor in another
// process gives no instance. The editor then shows no playhead and keeps its
// own copy of the patterns from the plugin states.

#include <array>
#include <atomic>
#include <cstdint>

#include "DistrhoPlugin.hpp"

#include "Pattern.hpp"
#include "PatternStore.hpp"

namespace nineohnine::plugin {

struct SharedState {
    PatternStore store;
    // True while the sequencer plays.
    std::atomic<bool> running{false};
    // The step that played last, from 0, or -1.
    std::atomic<int> step{-1};
    // The pattern that the sequencer plays.
    std::atomic<int> playingPattern{0};
    // The tempo in use, in BPM.
    std::atomic<float> tempo{120.0f};
    // The number of hits that each voice got. The editor lights the lamp of
    // a voice when its number changes.
    std::array<std::atomic<std::uint32_t>, kVoiceCount> hits{};
};

class NineOhNinePluginBase : public DISTRHO_NAMESPACE::Plugin {
public:
    using Plugin::Plugin;
    SharedState shared;
};

} // namespace nineohnine::plugin
