// The factory pattern bank: every entry is valid pattern data with a usable
// name and tempo, and the first slot is the default groove.

#include "FactoryPatterns.generated.hpp"
#include "Pattern.hpp"
#include "check.h"

#include <cstddef>
#include <cstring>

using namespace nineohnine::plugin;

namespace {

// The table is usable in constant expressions.
constexpr Pattern kFirstPattern = kFactoryPatterns[0].pattern;
static_assert(kFactoryPatterns.size() == 48);
static_assert(kFirstPattern.lastStep >= 1);

constexpr std::size_t kNameMaximum = 22;

bool hasActiveStep(const Pattern& pattern) {
    for (int lane = kLaneBassDrum; lane < kLaneCount; ++lane)
        for (int step = 0; step < pattern.lastStep; ++step)
            if (pattern.steps[static_cast<std::size_t>(lane)]
                             [static_cast<std::size_t>(step)] != kStepOff)
                return true;
    return false;
}

bool silentAfterLastStep(const Pattern& pattern) {
    for (int lane = 0; lane < kLaneCount; ++lane)
        for (int step = pattern.lastStep; step < kStepCount; ++step)
            if (pattern.steps[static_cast<std::size_t>(lane)]
                             [static_cast<std::size_t>(step)] != kStepOff)
                return false;
    return true;
}

} // namespace

int main() {
    CHECK(kFactoryPatterns.size() == static_cast<std::size_t>(kPatternCount));

    for (std::size_t i = 0; i < kFactoryPatterns.size(); ++i) {
        const FactoryPattern& factory = kFactoryPatterns[i];

        CHECK(factory.name != nullptr);
        CHECK(factory.genre != nullptr);
        if (factory.name == nullptr || factory.genre == nullptr)
            continue;
        CHECK(std::strlen(factory.name) > 0);
        CHECK(std::strlen(factory.name) <= kNameMaximum);
        CHECK(std::strlen(factory.genre) > 0);
        for (std::size_t j = 0; j < i; ++j)
            CHECK(kFactoryPatterns[j].name == nullptr ||
                  std::strcmp(kFactoryPatterns[j].name, factory.name) != 0);

        CHECK(factory.tempo >= 60);
        CHECK(factory.tempo <= 200);

        Pattern sanitised = factory.pattern;
        sanitisePattern(sanitised);
        CHECK(sanitised == factory.pattern);

        CHECK(hasActiveStep(factory.pattern));
        CHECK(silentAfterLastStep(factory.pattern));

        char text[kPatternTextLength + 1];
        patternToText(factory.pattern, text);
        Pattern restored;
        restored.lastStep = 1; // differs from every default: the read must set it
        restored.shuffle = 6;
        CHECK(patternFromText(text, restored));
        CHECK(restored == factory.pattern);

        if (test::failures != 0) {
            std::fprintf(stderr, "first failing slot: %zu (%s)\n", i,
                         factory.name);
            break;
        }
    }

    // Slot A-01 is the first-load default: a bass drum on step 1.
    CHECK(kFactoryPatterns[0].pattern.steps[kLaneBassDrum][0] != kStepOff);

    // The bank shows more than the default scale and length.
    bool hasTriplet = false;
    for (const FactoryPattern& factory : kFactoryPatterns)
        if (factory.pattern.scale == kScale8thTriplet ||
            factory.pattern.scale == kScale16thTriplet)
            hasTriplet = true;
    CHECK(hasTriplet);

    return test::result("factory_patterns");
}
