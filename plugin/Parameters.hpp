#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nineohnine::plugin {

// Hosts store these IDs in sessions. Do not rename, reorder, or remove an
// entry. Add new parameters at the end.
//
// The first block is the panel of the hardware. The second block is the
// extended controls: at their default position the voice equals the
// hardware. The third block is the sequencer and the editor mode. The
// fourth block is the effects and the output routing: at their default
// position the effects are off.
enum ParameterId : std::uint32_t {
    kParameterTotalAccent = 0,
    kParameterBdTune,
    kParameterBdLevel,
    kParameterBdAttack,
    kParameterBdDecay,
    kParameterSdTune,
    kParameterSdLevel,
    kParameterSdTone,
    kParameterSdSnappy,
    kParameterLtTune,
    kParameterLtLevel,
    kParameterLtDecay,
    kParameterMtTune,
    kParameterMtLevel,
    kParameterMtDecay,
    kParameterHtTune,
    kParameterHtLevel,
    kParameterHtDecay,
    kParameterRsLevel,
    kParameterCpLevel,
    kParameterHhLevel,
    kParameterChDecay,
    kParameterOhDecay,
    kParameterCrLevel,
    kParameterRdLevel,
    kParameterCrTune,
    kParameterRdTune,
    kParameterVolume,

    kParameterBdPitch,
    kParameterBdDepth,
    kParameterBdDrive,
    kParameterSdDecay,
    kParameterSdDepth,
    kParameterSdSnapDecay,
    kParameterLtDepth,
    kParameterLtBend,
    kParameterLtTone,
    kParameterMtDepth,
    kParameterMtBend,
    kParameterMtTone,
    kParameterHtDepth,
    kParameterHtBend,
    kParameterHtTone,
    kParameterRsTune,
    kParameterRsDecay,
    kParameterCpTune,
    kParameterCpTail,
    kParameterHhTune,
    kParameterHhTone,
    kParameterCrDecay,
    kParameterRdDecay,

    kParameterMode,
    kParameterRun,
    kParameterPattern,
    kParameterPlayMode,
    kParameterIntSeq,
    kParameterHostSync,
    kParameterTempo,

    kParameterDuckAmount,
    kParameterDuckRelease,
    kParameterDelayHh,
    kParameterDelayCp,
    kParameterDelayRd,
    kParameterDelayTime,
    kParameterDelayFeedback,
    kParameterDelayTone,
    kParameterCompAmount,
    kParameterDrive,
    kParameterOutputs,
    kParameterCount
};

// The parameters that a kit sets: the two sound blocks.
inline constexpr std::uint32_t kSoundParameterCount = kParameterMode;
// The first extended control.
inline constexpr std::uint32_t kFirstExtendedParameter = kParameterBdPitch;
// The effects: the kick ducking, the delay, the compressor and the drive.
inline constexpr std::uint32_t kFirstEffectParameter = kParameterDuckAmount;
inline constexpr std::uint32_t kEffectParameterEnd = kParameterOutputs;

constexpr bool isEffectParameter(const std::uint32_t index) noexcept {
    return index >= kFirstEffectParameter && index < kEffectParameterEnd;
}

// A kit sets the sound parameters and the effects. It does not set the
// sequencer, the editor mode or the output routing.
constexpr bool isKitParameter(const std::uint32_t index) noexcept {
    return index < kSoundParameterCount || isEffectParameter(index);
}

// A control that only the Extended mode uses. In the Authentic mode it has
// the effect of its default position.
constexpr bool isExtendedParameter(const std::uint32_t index) noexcept {
    return (index >= kFirstExtendedParameter && index < kSoundParameterCount) ||
           isEffectParameter(index);
}

struct ParameterSpec {
    const char* name;
    const char* symbol;
    const char* unit;
    float minimum;
    float maximum;
    float defaultValue;
    bool integer;
    bool logarithmic;
    bool automatable;
};

// A knob: a position from 0 to 1.
constexpr ParameterSpec knob(const char* const name, const char* const symbol,
                             const float defaultValue) noexcept {
    return {name, symbol, "", 0.0f, 1.0f, defaultValue, false, false, true};
}

// A switch or a choice with the values 0 to `maximum`.
constexpr ParameterSpec choice(const char* const name,
                               const char* const symbol, const float maximum,
                               const float defaultValue) noexcept {
    return {name, symbol, "", 0.0f, maximum, defaultValue, true, false, true};
}

inline constexpr std::array<ParameterSpec, kParameterCount> kParameterSpecs{{
    knob("Total Accent", "total_accent", 0.5f),
    knob("BD Tune", "bd_tune", 0.5f),
    knob("BD Level", "bd_level", 0.75f),
    knob("BD Attack", "bd_attack", 0.5f),
    knob("BD Decay", "bd_decay", 0.5f),
    knob("SD Tune", "sd_tune", 0.5f),
    knob("SD Level", "sd_level", 0.75f),
    knob("SD Tone", "sd_tone", 0.5f),
    knob("SD Snappy", "sd_snappy", 0.5f),
    knob("LT Tune", "lt_tune", 0.5f),
    knob("LT Level", "lt_level", 0.75f),
    knob("LT Decay", "lt_decay", 0.5f),
    knob("MT Tune", "mt_tune", 0.5f),
    knob("MT Level", "mt_level", 0.75f),
    knob("MT Decay", "mt_decay", 0.5f),
    knob("HT Tune", "ht_tune", 0.5f),
    knob("HT Level", "ht_level", 0.75f),
    knob("HT Decay", "ht_decay", 0.5f),
    knob("Rim Shot Level", "rs_level", 0.75f),
    knob("Hand Clap Level", "cp_level", 0.75f),
    knob("Hi-Hat Level", "hh_level", 0.75f),
    knob("CH Decay", "ch_decay", 0.35f),
    knob("OH Decay", "oh_decay", 0.6f),
    knob("Crash Level", "cr_level", 0.75f),
    knob("Ride Level", "rd_level", 0.75f),
    knob("Crash Tune", "cr_tune", 0.5f),
    knob("Ride Tune", "rd_tune", 0.5f),
    knob("Volume", "volume", 0.7f),

    knob("BD Pitch", "bd_pitch", 0.5f),
    knob("BD Depth", "bd_depth", 0.5f),
    knob("BD Drive", "bd_drive", 0.0f),
    knob("SD Decay", "sd_decay", 0.5f),
    knob("SD Depth", "sd_depth", 0.5f),
    knob("SD Snappy Decay", "sd_snap_decay", 0.5f),
    knob("LT Depth", "lt_depth", 0.5f),
    knob("LT Bend", "lt_bend", 0.5f),
    knob("LT Tone", "lt_tone", 0.5f),
    knob("MT Depth", "mt_depth", 0.5f),
    knob("MT Bend", "mt_bend", 0.5f),
    knob("MT Tone", "mt_tone", 0.5f),
    knob("HT Depth", "ht_depth", 0.5f),
    knob("HT Bend", "ht_bend", 0.5f),
    knob("HT Tone", "ht_tone", 0.5f),
    knob("Rim Shot Tune", "rs_tune", 0.5f),
    knob("Rim Shot Decay", "rs_decay", 0.5f),
    knob("Hand Clap Tune", "cp_tune", 0.5f),
    knob("Hand Clap Tail", "cp_tail", 0.5f),
    knob("Hi-Hat Tune", "hh_tune", 0.5f),
    knob("Hi-Hat Tone", "hh_tone", 0.5f),
    knob("Crash Decay", "cr_decay", 1.0f),
    knob("Ride Decay", "rd_decay", 1.0f),

    choice("Mode", "mode", 1.0f, 1.0f),
    choice("Run", "run", 1.0f, 0.0f),
    choice("Pattern", "pattern", 47.0f, 0.0f),
    choice("Play Mode", "play_mode", 2.0f, 0.0f),
    choice("Internal Sequencer", "int_seq", 1.0f, 1.0f),
    choice("Host Sync", "host_sync", 1.0f, 1.0f),
    {"Tempo", "tempo", "BPM", 37.0f, 290.0f, 120.0f, false, false, true},

    knob("Duck Amount", "duck_amount", 0.0f),
    knob("Duck Release", "duck_release", 0.5f),
    knob("Delay Hi-Hat", "delay_hh", 0.0f),
    knob("Delay Hand Clap", "delay_cp", 0.0f),
    knob("Delay Ride", "delay_rd", 0.0f),
    choice("Delay Time", "delay_time", 4.0f, 3.0f),
    knob("Delay Feedback", "delay_feedback", 0.35f),
    knob("Delay Tone", "delay_tone", 0.5f),
    knob("Compressor", "comp_amount", 0.0f),
    knob("Drive", "drive", 0.0f),
    choice("Outputs", "outputs", 1.0f, 0.0f),
}};

// - Authentic: the extended controls have no effect. Each voice is the
//   hardware circuit.
// - Extended: the extended controls are active.
enum Mode : int { kModeAuthentic = 0, kModeExtended };

inline constexpr std::array<const char*, 2> kModeNames{{
    "Authentic",
    "Extended",
}};

// How the sequencer selects the pattern that it plays.
// - Live: the Pattern parameter. A change waits for the end of the pattern.
// - Host Note: a note on MIDI channel 16. Notes 0 to 47 are the patterns.
// - Chain: after each pattern, the next pattern of the bank that has steps.
enum PlayMode : int { kPlayModeLive = 0, kPlayModeHostNote, kPlayModeChain };

inline constexpr std::array<const char*, 3> kPlayModeNames{{
    "Live",
    "Host Note",
    "Chain",
}};

// The time of the delay, in 16th notes times 3: a 16th, an 8th triplet, an
// 8th, a dotted 8th and a quarter.
inline constexpr std::array<const char*, 5> kDelayTimeNames{{
    "1/16",
    "1/8T",
    "1/8",
    "1/8D",
    "1/4",
}};

// The length of each delay time in quarter notes.
inline constexpr std::array<double, 5> kDelayTimeQuarters{{
    0.25,
    1.0 / 3.0,
    0.5,
    0.75,
    1.0,
}};

// - Mix: the stereo output carries all voices. The voice outputs are silent.
// - Separate: each voice goes to its own output. The stereo output carries
//   only the delay.
enum Outputs : int { kOutputsMix = 0, kOutputsSeparate };

inline constexpr std::array<const char*, 2> kOutputsNames{{
    "Mix",
    "Separate",
}};

inline constexpr std::array<const char*, 2> kSwitchNames{{
    "Off",
    "On",
}};

inline float clampParameter(const std::uint32_t index,
                            const float value) noexcept {
    if (index >= kParameterCount)
        return 0.0f;
    const ParameterSpec& spec = kParameterSpecs[index];
    if (!std::isfinite(value))
        return spec.defaultValue;
    const float clamped = std::clamp(value, spec.minimum, spec.maximum);
    return spec.integer ? std::round(clamped) : clamped;
}

// The position of a value on its control, 0 to 1.
inline float normaliseParameter(const std::uint32_t index,
                                const float value) noexcept {
    if (index >= kParameterCount)
        return 0.0f;
    const ParameterSpec& spec = kParameterSpecs[index];
    return (clampParameter(index, value) - spec.minimum) /
           (spec.maximum - spec.minimum);
}

inline float denormaliseParameter(const std::uint32_t index,
                                  const float position) noexcept {
    if (index >= kParameterCount)
        return 0.0f;
    const ParameterSpec& spec = kParameterSpecs[index];
    const float limited =
        std::isfinite(position) ? std::clamp(position, 0.0f, 1.0f) : 0.0f;
    return clampParameter(index, spec.minimum +
                                     (spec.maximum - spec.minimum) * limited);
}

// A kit: a name and the values of the kit parameters (isKitParameter) that
// differ from their defaults. A kit does not change the sequencer
// parameters.
struct KitChange {
    ParameterId parameter;
    float value;
};

struct Program {
    const char* name;
    std::array<KitChange, 16> changes;
    std::size_t changeCount;
};

// Factory kits. Add new kits at the end: hosts store the kit number.
inline constexpr std::array<Program, 6> kPrograms{{
    {"Init Kit", {}, 0},
    {"Deep House",
     {{{kParameterBdTune, 0.4f},
       {kParameterBdAttack, 0.3f},
       {kParameterBdDecay, 0.72f},
       {kParameterChDecay, 0.22f},
       {kParameterOhDecay, 0.5f},
       {kParameterSdSnappy, 0.4f},
       {kParameterCpTail, 0.62f}}},
     7},
    {"Hard Techno",
     {{{kParameterBdTune, 0.7f},
       {kParameterBdAttack, 0.85f},
       {kParameterBdDecay, 0.6f},
       {kParameterBdDrive, 0.6f},
       {kParameterSdSnappy, 0.8f},
       {kParameterSdTone, 0.7f},
       {kParameterChDecay, 0.2f},
       {kParameterOhDecay, 0.75f},
       {kParameterRdTune, 0.6f},
       {kParameterTotalAccent, 0.8f}}},
     10},
    {"Tight",
     {{{kParameterBdDecay, 0.25f},
       {kParameterSdTone, 0.3f},
       {kParameterLtDecay, 0.25f},
       {kParameterMtDecay, 0.25f},
       {kParameterHtDecay, 0.25f},
       {kParameterChDecay, 0.1f},
       {kParameterOhDecay, 0.3f},
       {kParameterCrDecay, 0.5f},
       {kParameterRdDecay, 0.5f}}},
     9},
    {"Long Boom",
     {{{kParameterBdTune, 0.3f},
       {kParameterBdDecay, 1.0f},
       {kParameterBdPitch, 0.4f},
       {kParameterBdAttack, 0.35f},
       {kParameterLtDecay, 0.8f},
       {kParameterLtTune, 0.3f}}},
     6},
    // A short kick, the open hat closed before the next kick, the hats
    // ducked by the kick and repeated by the delay.
    {"Trance",
     {{{kParameterBdTune, 0.55f},
       {kParameterBdAttack, 0.75f},
       {kParameterBdDecay, 0.38f},
       {kParameterSdSnappy, 0.65f},
       {kParameterChDecay, 0.2f},
       {kParameterOhDecay, 0.45f},
       {kParameterCpTail, 0.6f},
       {kParameterRdLevel, 0.55f},
       {kParameterDuckAmount, 0.5f},
       {kParameterDuckRelease, 0.4f},
       {kParameterDelayHh, 0.3f},
       {kParameterDelayCp, 0.15f},
       {kParameterDelayFeedback, 0.4f},
       {kParameterCompAmount, 0.35f}}},
     14},
}};

// The value that `program` gives to the kit parameter `index`.
constexpr float programValue(const Program& program,
                             const std::uint32_t index) noexcept {
    for (std::size_t i = 0; i < program.changeCount; ++i)
        if (program.changes[i].parameter == index)
            return program.changes[i].value;
    return kParameterSpecs[index].defaultValue;
}

// The MIDI notes of the voices, as the hardware receives them. Two notes
// play the same voice where the hardware has two. The result is the voice
// number (the lane minus 1) or -1.
constexpr int voiceForNote(const int note) noexcept {
    switch (note) {
    case 35:
    case 36:
        return 0; // bass drum
    case 38:
    case 40:
        return 1; // snare drum
    case 41:
    case 43:
        return 2; // low tom
    case 45:
    case 47:
        return 3; // mid tom
    case 48:
    case 50:
        return 4; // hi tom
    case 37:
        return 5; // rim shot
    case 39:
        return 6; // hand clap
    case 42:
    case 44:
        return 7; // closed hi-hat
    case 46:
        return 8; // open hi-hat
    case 49:
        return 9; // crash
    case 51:
        return 10; // ride
    default:
        return -1;
    }
}

// The MIDI channel, from 0, that selects patterns in the Host Note mode.
inline constexpr int kPatternSelectChannel = 15;

} // namespace nineohnine::plugin
