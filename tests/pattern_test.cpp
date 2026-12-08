// Patterns: the text form of the plugin state, the limits, the shared
// store, the mute switches and the state keys.

#include "FactoryPatterns.generated.hpp"
#include "Pattern.hpp"
#include "PatternStore.hpp"
#include "check.h"

#include <cstring>
#include <memory>
#include <string>

using namespace nineohnine::plugin;

int main() {
    // Every factory pattern survives the text form.
    for (const FactoryPattern& factory : kFactoryPatterns) {
        char text[kPatternTextLength + 1];
        patternToText(factory.pattern, text);
        CHECK(std::strlen(text) == kPatternTextLength);
        Pattern read;
        CHECK(patternFromText(text, read));
        CHECK(read == factory.pattern);
    }

    // All fields and all step values.
    {
        Pattern pattern;
        pattern.scale = kScale16thTriplet;
        pattern.lastStep = 11;
        pattern.shuffle = 5;
        pattern.flam = 7;
        pattern.steps[kLaneAccent][0] = kStepAccent;
        pattern.steps[kLaneSnareDrum][3] = kStepFlam;
        pattern.steps[kLaneRide][10] = kStepNormal;
        char text[kPatternTextLength + 1];
        patternToText(pattern, text);
        Pattern read;
        CHECK(patternFromText(text, read));
        CHECK(read == pattern);
    }

    // A bad text changes nothing.
    {
        Pattern pattern;
        pattern.shuffle = 3;
        const Pattern before = pattern;
        CHECK(!patternFromText(nullptr, pattern));
        CHECK(!patternFromText("", pattern));
        CHECK(!patternFromText("0123", pattern));
        char text[kPatternTextLength + 1];
        patternToText(before, text);
        text[20] = '!';
        CHECK(!patternFromText(text, pattern));
        const std::string longer = std::string(text) + "0";
        CHECK(!patternFromText(longer.c_str(), pattern));
        CHECK(pattern == before);
    }

    // The limits.
    {
        CHECK(maximumLastStep(kScale16th) == 16);
        CHECK(maximumLastStep(kScale32nd) == 16);
        CHECK(maximumLastStep(kScale8thTriplet) == 12);
        CHECK(maximumLastStep(kScale16thTriplet) == 12);

        Pattern pattern;
        pattern.scale = 9;
        pattern.lastStep = 0;
        pattern.shuffle = 200;
        pattern.flam = 200;
        pattern.steps[kLaneBassDrum][0] = 77;
        pattern.steps[kLaneAccent][1] = kStepFlam;
        pattern.steps[kLaneClosedHat][2] = kStepNormal;
        pattern.steps[kLaneOpenHat][2] = kStepNormal;
        sanitisePattern(pattern);
        CHECK(pattern.scale < kScaleCount);
        CHECK(pattern.lastStep >= 1);
        CHECK(pattern.shuffle <= kShuffleMaximum);
        CHECK(pattern.flam <= kFlamMaximum);
        CHECK(pattern.steps[kLaneBassDrum][0] <= kStepFlam);
        CHECK(pattern.steps[kLaneAccent][1] != kStepFlam);
        // One hi-hat for each step: the open hi-hat wins.
        CHECK(pattern.steps[kLaneClosedHat][2] == kStepOff);
        CHECK(pattern.steps[kLaneOpenHat][2] == kStepNormal);

        pattern.scale = kScale8thTriplet;
        pattern.lastStep = 16;
        sanitisePattern(pattern);
        CHECK(pattern.lastStep == 12);
    }

    // The store. It is too large for the stack of some hosts, so the plugin
    // keeps it in the instance; the test keeps it on the heap.
    {
        const auto store = std::make_unique<PatternStore>();
        CHECK(!store->hasSteps(0));
        CHECK(store->load(0) == Pattern{});
        for (int index = 0; index < kPatternCount; ++index)
            store->store(index,
                         kFactoryPatterns[static_cast<std::size_t>(index)]
                             .pattern);
        for (int index = 0; index < kPatternCount; ++index) {
            CHECK(store->load(index) ==
                  kFactoryPatterns[static_cast<std::size_t>(index)].pattern);
            CHECK(store->hasSteps(index));
        }
        // An accent alone is not a hit.
        Pattern accent;
        accent.steps[kLaneAccent][0] = kStepAccent;
        store->store(5, accent);
        CHECK(!store->hasSteps(5));
        // A bad index does nothing.
        store->store(-1, accent);
        store->store(kPatternCount, accent);
        CHECK(store->load(-1) == Pattern{});
        CHECK(!store->hasSteps(kPatternCount));

        // Mute and solo.
        for (int voice = 0; voice < kVoiceCount; ++voice)
            CHECK(store->audible(voice));
        store->setMute(2, kMuteOn);
        CHECK(!store->audible(2));
        CHECK(store->audible(3));
        store->setMute(4, kMuteSolo);
        CHECK(store->audible(4));
        CHECK(!store->audible(3));
        CHECK(!store->audible(2));
        store->setMute(4, 9);
        CHECK(store->mute(4) == kMuteOff);
        CHECK(!store->audible(-1));
        CHECK(!store->audible(kVoiceCount));

        char text[kVoiceCount + 1];
        store->setMute(10, kMuteSolo);
        store->mutesToText(text);
        CHECK(std::strcmp(text, "00100000002") == 0);
        CHECK(store->mutesFromText("10000000000"));
        CHECK(store->mute(0) == kMuteOn);
        CHECK(store->mute(2) == kMuteOff);
        CHECK(!store->mutesFromText("1"));
        CHECK(!store->mutesFromText("3000000000x"));
        CHECK(!store->mutesFromText(nullptr));
        CHECK(store->mute(0) == kMuteOn);
    }

    // The state keys.
    {
        CHECK(std::strcmp(patternStateKey(0).text, "pattern_00") == 0);
        CHECK(std::strcmp(patternStateKey(47).text, "pattern_47") == 0);
        for (int index = 0; index < kPatternCount; ++index)
            CHECK(patternForStateKey(patternStateKey(index).text) == index);
        CHECK(patternForStateKey("pattern_48") == -1);
        CHECK(patternForStateKey("pattern_1") == -1);
        CHECK(patternForStateKey("pattern_1x") == -1);
        CHECK(patternForStateKey("mutes") == -1);
        CHECK(patternForStateKey(nullptr) == -1);
        CHECK(kStateCount == 50);
    }

    return test::result("pattern");
}
