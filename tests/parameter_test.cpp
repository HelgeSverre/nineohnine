// The parameter table: stable IDs, valid ranges, unique symbols, the kits
// and the note map.

#include "Parameters.hpp"
#include "Pattern.hpp"
#include "check.h"

#include <cctype>
#include <cmath>
#include <cstring>

using namespace nineohnine::plugin;

// The IDs are a contract with saved projects and automation.
static_assert(kParameterTotalAccent == 0);
static_assert(kParameterBdTune == 1);
static_assert(kParameterVolume == 27);
static_assert(kParameterBdPitch == 28);
static_assert(kParameterMode == 51);
static_assert(kParameterRun == 52);
static_assert(kParameterPattern == 53);
static_assert(kParameterPlayMode == 54);
static_assert(kParameterIntSeq == 55);
static_assert(kParameterHostSync == 56);
static_assert(kParameterTempo == 57);
static_assert(kParameterDuckAmount == 58);
static_assert(kParameterDuckRelease == 59);
static_assert(kParameterDelayHh == 60);
static_assert(kParameterDelayCp == 61);
static_assert(kParameterDelayRd == 62);
static_assert(kParameterDelayTime == 63);
static_assert(kParameterDelayFeedback == 64);
static_assert(kParameterDelayTone == 65);
static_assert(kParameterCompAmount == 66);
static_assert(kParameterDrive == 67);
static_assert(kParameterOutputs == 68);
static_assert(kParameterCount == 69);
static_assert(kSoundParameterCount == 51);

int main() {
    for (std::uint32_t i = 0; i < kParameterCount; ++i) {
        const ParameterSpec& spec = kParameterSpecs[i];
        CHECK(spec.name != nullptr && std::strlen(spec.name) > 0);
        CHECK(spec.symbol != nullptr && std::strlen(spec.symbol) > 0);
        CHECK(spec.unit != nullptr);
        CHECK(spec.minimum < spec.maximum);
        CHECK(spec.defaultValue >= spec.minimum);
        CHECK(spec.defaultValue <= spec.maximum);
        if (spec.symbol == nullptr)
            continue;
        // A symbol is a valid LV2 symbol.
        CHECK(std::isalpha(static_cast<unsigned char>(spec.symbol[0])) ||
              spec.symbol[0] == '_');
        for (const char* c = spec.symbol; *c != '\0'; ++c)
            CHECK(std::isalnum(static_cast<unsigned char>(*c)) || *c == '_');
        for (std::uint32_t j = 0; j < i; ++j) {
            CHECK(std::strcmp(kParameterSpecs[j].symbol, spec.symbol) != 0);
            CHECK(std::strcmp(kParameterSpecs[j].name, spec.name) != 0);
        }

        CHECK(clampParameter(i, spec.minimum - 10.0f) == spec.minimum);
        CHECK(clampParameter(i, spec.maximum + 10.0f) == spec.maximum);
        CHECK(clampParameter(i, NAN) == spec.defaultValue);
        CHECK(clampParameter(i, INFINITY) == spec.defaultValue);
        CHECK_NEAR(normaliseParameter(i, spec.minimum), 0.0, 1.0e-6);
        CHECK_NEAR(normaliseParameter(i, spec.maximum), 1.0, 1.0e-6);
        CHECK_NEAR(denormaliseParameter(i, 0.0f), spec.minimum, 1.0e-4);
        CHECK_NEAR(denormaliseParameter(i, 1.0f), spec.maximum, 1.0e-4);
        if (spec.integer)
            CHECK(clampParameter(i, spec.minimum + 0.4f) == spec.minimum);
    }

    // The sound parameters are knobs from 0 to 1.
    for (std::uint32_t i = 0; i < kSoundParameterCount; ++i) {
        CHECK(kParameterSpecs[i].minimum == 0.0f);
        CHECK(kParameterSpecs[i].maximum == 1.0f);
        CHECK(!kParameterSpecs[i].integer);
    }
    CHECK(kParameterSpecs[kParameterTempo].minimum == 37.0f);
    CHECK(kParameterSpecs[kParameterTempo].maximum == 290.0f);
    CHECK(kParameterSpecs[kParameterPattern].maximum ==
          static_cast<float>(kPatternCount - 1));
    CHECK(clampParameter(99, 0.3f) == 0.0f || clampParameter(99, 0.3f) == 0.3f);

    // The effects are off at their defaults, and they are extended
    // controls and kit parameters. The routing and the sequencer are not.
    CHECK(kParameterSpecs[kParameterDuckAmount].defaultValue == 0.0f);
    CHECK(kParameterSpecs[kParameterDelayHh].defaultValue == 0.0f);
    CHECK(kParameterSpecs[kParameterDelayCp].defaultValue == 0.0f);
    CHECK(kParameterSpecs[kParameterDelayRd].defaultValue == 0.0f);
    CHECK(kParameterSpecs[kParameterCompAmount].defaultValue == 0.0f);
    CHECK(kParameterSpecs[kParameterDrive].defaultValue == 0.0f);
    CHECK(kParameterSpecs[kParameterOutputs].defaultValue == kOutputsMix);
    CHECK(kParameterSpecs[kParameterDelayTime].maximum ==
          static_cast<float>(kDelayTimeNames.size() - 1));
    for (std::uint32_t i = 0; i < kParameterCount; ++i) {
        const bool effect =
            i >= kParameterDuckAmount && i <= kParameterDrive;
        CHECK(isEffectParameter(i) == effect);
        CHECK(isKitParameter(i) == (i < kSoundParameterCount || effect));
        CHECK(isExtendedParameter(i) ==
              ((i >= kFirstExtendedParameter && i < kSoundParameterCount) ||
               effect));
    }
    // A host can automate every parameter.
    for (std::uint32_t i = 0; i < kParameterCount; ++i)
        CHECK(kParameterSpecs[i].automatable);

    // The kits. The first is the table of defaults.
    for (std::uint32_t i = 0; i < kParameterCount; ++i)
        if (isKitParameter(i))
            CHECK(programValue(kPrograms[0], i) ==
                  kParameterSpecs[i].defaultValue);
    for (std::size_t p = 0; p < kPrograms.size(); ++p) {
        const Program& program = kPrograms[p];
        CHECK(program.name != nullptr && std::strlen(program.name) > 0);
        CHECK(program.changeCount <= program.changes.size());
        for (std::size_t c = 0; c < program.changeCount; ++c) {
            const KitChange& change = program.changes[c];
            CHECK(isKitParameter(change.parameter));
            CHECK(change.value >= 0.0f && change.value <= 1.0f);
            CHECK(change.value !=
                  kParameterSpecs[change.parameter].defaultValue);
            CHECK(programValue(program, change.parameter) == change.value);
            for (std::size_t d = 0; d < c; ++d)
                CHECK(program.changes[d].parameter != change.parameter);
        }
        for (std::size_t q = 0; q < p; ++q)
            CHECK(std::strcmp(kPrograms[q].name, program.name) != 0);
    }

    // The General MIDI drum notes.
    CHECK(voiceForNote(36) == kLaneBassDrum - 1);
    CHECK(voiceForNote(35) == kLaneBassDrum - 1);
    CHECK(voiceForNote(38) == kLaneSnareDrum - 1);
    CHECK(voiceForNote(40) == kLaneSnareDrum - 1);
    CHECK(voiceForNote(37) == kLaneRimShot - 1);
    CHECK(voiceForNote(39) == kLaneHandClap - 1);
    CHECK(voiceForNote(41) == kLaneLowTom - 1);
    CHECK(voiceForNote(45) == kLaneMidTom - 1);
    CHECK(voiceForNote(48) == kLaneHiTom - 1);
    CHECK(voiceForNote(42) == kLaneClosedHat - 1);
    CHECK(voiceForNote(44) == kLaneClosedHat - 1);
    CHECK(voiceForNote(46) == kLaneOpenHat - 1);
    CHECK(voiceForNote(49) == kLaneCrash - 1);
    CHECK(voiceForNote(51) == kLaneRide - 1);
    CHECK(voiceForNote(0) < 0);
    CHECK(voiceForNote(60) < 0);
    CHECK(voiceForNote(127) < 0);
    // Every voice has a note.
    for (int voice = 0; voice < kVoiceCount; ++voice) {
        bool found = false;
        for (int note = 0; note < 128; ++note)
            found = found || voiceForNote(note) == voice;
        CHECK(found);
    }

    return test::result("parameter");
}
