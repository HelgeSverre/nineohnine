// The geometry of the editor: every control is inside the window, no two
// controls share a point, a click on the centre of a control finds it, and
// the pattern edits obey the rules of the hardware.

#include "DistrhoPluginInfo.h"
#include "NineOhNineUIModel.hpp"
#include "Parameters.hpp"
#include "Pattern.hpp"
#include "check.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace nineohnine::plugin;
using namespace nineohnine::ui;

static_assert(static_cast<int>(kWidth) == DISTRHO_UI_DEFAULT_WIDTH);
static_assert(static_cast<int>(kHeight) == DISTRHO_UI_DEFAULT_HEIGHT);

namespace {

struct Control {
    Rect rect;
    Hit hit;
    const char* name;
};

std::vector<Control> controls() {
    std::vector<Control> all;
    all.push_back({kitPrevious(), {Target::KitPrevious}, "kit previous"});
    all.push_back({kitNext(), {Target::KitNext}, "kit next"});
    all.push_back(
        {patternPrevious(), {Target::PatternPrevious}, "pattern previous"});
    all.push_back({patternNext(), {Target::PatternNext}, "pattern next"});
    for (int mode = 0; mode < 2; ++mode)
        all.push_back({modeRect(mode), {Target::Mode, mode}, "mode"});
    all.push_back({sizeRect(), {Target::Size}, "size"});
    for (const KnobDef& knob : kKnobs)
        all.push_back({knobRect(knob),
                       {Target::Knob, static_cast<int>(knob.parameter)},
                       knob.label});
    all.push_back({startRect(), {Target::Start}, "start"});
    all.push_back({stopRect(), {Target::Stop}, "stop"});
    all.push_back({tempoRect(), {Target::Tempo}, "tempo"});
    for (int bank = 0; bank < kBankCount; ++bank)
        all.push_back({bankRect(bank), {Target::Bank, bank}, "bank"});
    for (int slot = 0; slot < kPatternsPerBank; ++slot)
        all.push_back({slotRect(slot), {Target::Slot, slot}, "slot"});
    for (int mode = 0; mode < 3; ++mode)
        all.push_back({playModeRect(mode), {Target::PlayMode, mode}, "play"});
    all.push_back({intSeqRect(), {Target::IntSeq}, "int seq"});
    all.push_back({hostSyncRect(), {Target::HostSync}, "host sync"});
    for (int lane = 0; lane < kLaneCount; ++lane) {
        all.push_back({laneNameRect(lane), {Target::LaneName, lane}, "lane"});
        if (lane != kLaneAccent) {
            all.push_back({muteRect(lane), {Target::Mute, lane}, "mute"});
            all.push_back({soloRect(lane), {Target::Solo, lane}, "solo"});
        }
        for (int step = 0; step < kStepCount; ++step)
            all.push_back(
                {cellRect(lane, step), {Target::Cell, lane, step}, "cell"});
    }
    for (int step = 0; step < kStepCount; ++step)
        all.push_back({stepKeyRect(step), {Target::StepKey, -1, step}, "key"});
    for (int lane = kLaneBassDrum; lane < kLaneCount; ++lane)
        all.push_back({legendRect(lane), {Target::Legend, lane}, "legend"});
    for (int scale = 0; scale < kScaleCount; ++scale)
        all.push_back({scaleRect(scale), {Target::Scale, scale}, "scale"});
    for (int shuffle = 0; shuffle <= kShuffleMaximum; ++shuffle)
        all.push_back(
            {shuffleRect(shuffle), {Target::Shuffle, shuffle}, "shuffle"});
    all.push_back({lastStepRect(), {Target::LastStep}, "last step"});
    all.push_back({flamRect(), {Target::Flam}, "flam"});
    for (int button = 0; button < kEditCount; ++button)
        all.push_back({editRect(button), {Target::Edit, button}, "edit"});
    all.push_back({restoreRect(), {Target::Restore}, "restore"});
    all.push_back({exportRect(), {Target::ExportMidi}, "export"});
    all.push_back({dragRect(), {Target::DragMidi}, "drag"});
    for (int tab = 0; tab < kPanelTabCount; ++tab)
        all.push_back({panelTabRect(tab), {Target::PanelTab, tab}, "tab"});
    return all;
}

bool overlap(const Rect& a, const Rect& b) {
    return a.x < b.right() && b.x < a.right() && a.y < b.bottom() &&
           b.y < a.bottom();
}

bool inside(const Rect& inner, const Rect& outer) {
    return inner.x >= outer.x && inner.y >= outer.y &&
           inner.right() <= outer.right() + 0.01f &&
           inner.bottom() <= outer.bottom() + 0.01f;
}

} // namespace

int main() {
    const std::vector<Control> all = controls();
    const Rect window{0.0f, 0.0f, kWidth, kHeight};

    for (std::size_t i = 0; i < all.size(); ++i) {
        const Control& control = all[i];
        const bool ok = control.rect.width > 0.0f &&
                        control.rect.height > 0.0f &&
                        inside(control.rect, window);
        if (!ok)
            std::fprintf(stderr, "outside the window: %s\n", control.name);
        CHECK(ok);
        const Hit hit = hitTest(control.rect.centreX(), control.rect.centreY());
        if (hit != control.hit)
            std::fprintf(stderr, "no hit at the centre: %s (%d, %d)\n",
                         control.name, control.hit.a, control.hit.b);
        CHECK(hit == control.hit);
        for (std::size_t j = 0; j < i; ++j) {
            if (!overlap(control.rect, all[j].rect))
                continue;
            std::fprintf(stderr, "overlap: %s (%d, %d) and %s (%d, %d)\n",
                         control.name, control.hit.a, control.hit.b,
                         all[j].name, all[j].hit.a, all[j].hit.b);
            CHECK(false);
        }
    }

    // The cursor: a hand over every control that takes a click, a vertical
    // arrow over a knob and the tempo, the arrow over the empty areas.
    for (const Control& control : all) {
        const Cursor cursor = cursorFor(control.hit.target);
        const bool drag = control.hit.target == Target::Knob ||
                          control.hit.target == Target::Tempo;
        CHECK(cursor == (drag ? Cursor::Drag : Cursor::Hand));
    }
    CHECK(cursorFor(Target::None) == Cursor::Arrow);
    CHECK(cursorFor(Target::KitMenu) == Cursor::Hand);
    CHECK(cursorFor(Target::PatternMenu) == Cursor::Hand);

    // The empty areas take no click.
    CHECK(hitTest(-5.0, -5.0).target == Target::None);
    CHECK(hitTest(kWidth + 5.0, 400.0).target == Target::None);
    CHECK(hitTest(2.0, 2.0).target == Target::None);
    CHECK(hitTest(kWidth - 2.0, kHeight - 2.0).target == Target::None);

    // The sections fill the width of the window between the margins.
    CHECK_NEAR(sectionRect(0).x, kMargin, 0.01);
    CHECK_NEAR(sectionRect(kSectionCount - 1).right(), kWidth - kMargin, 0.05);
    for (int section = 1; section < kSectionCount; ++section)
        CHECK_NEAR(sectionRect(section).x - sectionRect(section - 1).right(),
                   kSectionGap, 0.01);

    // Every sound parameter has one knob in a section that exists, and the
    // knob is inside its section.
    for (std::uint32_t parameter = 0; parameter < kSoundParameterCount;
         ++parameter) {
        int count = 0;
        for (const KnobDef& knob : kKnobs)
            count += knob.parameter == parameter ? 1 : 0;
        if (count != 1)
            std::fprintf(stderr, "parameter %u has %d knobs\n", parameter,
                         count);
        CHECK(count == 1);
        CHECK(knobSlot(parameter) >= 0);
    }
    CHECK(knobSlot(kParameterTempo) == -1);
    for (const KnobDef& knob : kKnobs) {
        CHECK(knob.section >= 0 && knob.section < kSectionCount);
        CHECK(knob.column >= 0 && knob.column < knob.columns);
        CHECK(inside(knobRect(knob), sectionRect(knob.section)));
        CHECK(knobRect(knob).y >= kSectionY + kSectionHeader);
        CHECK(std::strlen(knob.label) > 0);
        // An extended knob is an extended parameter and the other way round.
        CHECK((knob.row == kRowExtended) ==
              (knob.parameter >= kFirstExtendedParameter));
        if (knob.row == kRowExtended)
            CHECK(knobRect(knob).y > kExtendedRuleY);
        else
            CHECK(knobLabelY(knob) + 6.0f < kExtendedRuleY);
    }

    // The grid, the keys and the panel.
    CHECK(inside(cellRect(kLaneCount - 1, kStepCount - 1),
                 {0.0f, 0.0f, panelRect().x - 4.0f, kHeight}));
    for (int step = 0; step < kStepCount; ++step) {
        CHECK_NEAR(stepKeyRect(step).centreX(),
                   cellRect(0, step).centreX(), 0.01);
        CHECK(stepKeyRect(step).y >= rowY(kLaneCount));
    }
    CHECK(soloRect(1).right() <= cellX(0));
    CHECK(inside(restoreRect(), panelRect()));
    CHECK(inside(scaleRect(kScaleCount - 1), panelRect()));
    CHECK(inside(shuffleRect(kShuffleMaximum), panelRect()));
    CHECK(inside(editRect(kEditCount - 1), panelRect()));
    CHECK(inside(hostSyncRect(), transportRect()));

    // The effects page of the panel: every effect parameter has one
    // control, the controls lie inside the panel below the tabs, do not
    // overlap, and take the pointer only while the page shows.
    {
        std::vector<Control> page;
        for (const PanelKnob& knob : kPanelKnobs)
            page.push_back({panelKnobRect(knob),
                            {Target::Knob, static_cast<int>(knob.parameter)},
                            knob.label});
        for (int time = 0; time < kDelayTimeCount; ++time)
            page.push_back({delayTimeRect(time), {Target::DelayTime, time},
                            "delay time"});
        for (int outputs = 0; outputs < 2; ++outputs)
            page.push_back(
                {outputsRect(outputs), {Target::Outputs, outputs}, "outputs"});
        for (std::size_t i = 0; i < page.size(); ++i) {
            const Control& control = page[i];
            CHECK(inside(control.rect, panelRect()));
            CHECK(control.rect.y >= panelTabRect(0).bottom());
            const double x = control.rect.centreX();
            const double y = control.rect.centreY();
            CHECK(hitTest(x, y, kPanelEffects) == control.hit);
            CHECK(hitTest(x, y, kPanelPattern) != control.hit);
            CHECK(hitTest(x, y) == hitTest(x, y, kPanelPattern));
            for (std::size_t j = 0; j < i; ++j)
                CHECK(!overlap(control.rect, page[j].rect));
        }
        // The tabs work on both pages. The pattern controls take nothing
        // on the effects page.
        for (int tab = 0; tab < kPanelTabCount; ++tab)
            CHECK(hitTest(panelTabRect(tab).centreX(),
                          panelTabRect(tab).centreY(), kPanelEffects) ==
                  (Hit{Target::PanelTab, tab}));
        CHECK(hitTest(restoreRect().centreX(), restoreRect().centreY(),
                      kPanelEffects)
                  .target != Target::Restore);
        CHECK(hitTest(scaleRect(0).centreX(), scaleRect(0).centreY(),
                      kPanelEffects)
                  .target != Target::Scale);
        // The delay time has a key for each value. Each effect knob is
        // on the page once, and no effect knob is in a voice section.
        CHECK(kDelayTimeCount == static_cast<int>(kDelayTimeNames.size()));
        for (std::uint32_t parameter = 0; parameter < kParameterCount;
             ++parameter) {
            int count = 0;
            for (const PanelKnob& knob : kPanelKnobs)
                count += knob.parameter == parameter ? 1 : 0;
            const bool expected = isEffectParameter(parameter) &&
                                  parameter != kParameterDelayTime;
            CHECK(count == (expected ? 1 : 0));
            if (isEffectParameter(parameter))
                CHECK(knobSlot(parameter) < 0);
        }
        CHECK(cursorFor(Target::PanelTab) == Cursor::Hand);
        CHECK(cursorFor(Target::DelayTime) == Cursor::Hand);
        CHECK(cursorFor(Target::Outputs) == Cursor::Hand);
    }
    CHECK(inside(slotRect(kPatternsPerBank - 1), transportRect()));

    // The selectors open their lists where the arrows are not.
    CHECK(hitTest(kitBox().x + 20.0, 24.0).target == Target::KitMenu);
    CHECK(hitTest(kitBox().centreX(), 24.0).target == Target::KitMenu);
    CHECK(hitTest(patternBox().centreX(), 24.0).target == Target::PatternMenu);

    // The lists: inside the window, every entry inside its list, and a
    // click on an entry finds it.
    {
        const int kits = static_cast<int>(kPrograms.size());
        CHECK(inside(kitMenuRect(kits), window));
        CHECK(inside(patternMenuRect(), window));
        for (int kit = 0; kit < kits; ++kit) {
            const Rect r = kitMenuItemRect(kit);
            CHECK(inside(r, kitMenuRect(kits)));
            CHECK(menuItemAt(kMenuKit, kits, r.centreX(), r.centreY()) == kit);
        }
        for (int pattern = 0; pattern < kPatternCount; ++pattern) {
            const Rect r = patternMenuItemRect(pattern);
            CHECK(inside(r, patternMenuRect()));
            CHECK(menuItemAt(kMenuPattern, kits, r.centreX(), r.centreY()) ==
                  pattern);
        }
        CHECK(inside(sizeMenuRect(), window));
        for (int index = 0; index < static_cast<int>(kScales.size()); ++index) {
            const Rect r = sizeMenuItemRect(index);
            CHECK(inside(r, sizeMenuRect()));
            CHECK(menuItemAt(kMenuSize, kits, r.centreX(), r.centreY()) ==
                  index);
        }
        // A size that the display does not show completely is not offered.
        CHECK(scaleFits(150, 0.0f, 0.0f));
        CHECK(scaleFits(100, 1512.0f, 944.0f));
        CHECK(!scaleFits(125, 1512.0f, 944.0f));
        CHECK(!scaleFits(150, 1512.0f, 944.0f));
        CHECK(scaleFits(150, 2560.0f, 1415.0f));
        CHECK(largestFittingScale(150, 1512.0f, 944.0f) == 100);
        CHECK(largestFittingScale(150, 2560.0f, 1415.0f) == 150);
        CHECK(largestFittingScale(125, 2560.0f, 1415.0f) == 125);
        CHECK(largestFittingScale(150, 800.0f, 600.0f) == 75);
        CHECK(largestFittingScale(150, 0.0f, 0.0f) == 150);
        CHECK(menuItemAt(kMenuNone, kits, 700.0, 100.0) == -1);
        CHECK(menuItemAt(kMenuKit, kits, 5.0, 5.0) == -1);
        CHECK(menuContains(kMenuPattern, kits, patternMenuRect().x + 1.0,
                           patternMenuRect().y + 1.0));
        CHECK(!menuContains(kMenuKit, kits, 5.0, 300.0));
        CHECK(!menuContains(kMenuNone, kits, 700.0, 100.0));
    }

    // The sizes of the editor.
    CHECK(validScale(100) == 100);
    CHECK(validScale(150) == 150);
    CHECK(validScale(0) == 100);
    CHECK(validScale(110) == 100);
    CHECK(nextScale(75) == 100);
    CHECK(nextScale(150) == 75);
    CHECK(nextScale(3) == 100);

    // The text.
    {
        char buffer[16];
        slotName(0, buffer, sizeof(buffer));
        CHECK(std::strcmp(buffer, "A-01") == 0);
        slotName(47, buffer, sizeof(buffer));
        CHECK(std::strcmp(buffer, "D-12") == 0);
        slotName(13, buffer, sizeof(buffer));
        CHECK(std::strcmp(buffer, "B-02") == 0);
        formatValue(kParameterBdTune, 0.5f, buffer, sizeof(buffer));
        CHECK(std::strcmp(buffer, "50") == 0);
        formatValue(kParameterTempo, 127.6f, buffer, sizeof(buffer));
        CHECK(std::strcmp(buffer, "128") == 0);
        formatValue(kParameterVolume, 1.0f, buffer, sizeof(buffer));
        CHECK(std::strcmp(buffer, "100") == 0);
        CHECK(swingPercent(0) == 50);
        CHECK(swingPercent(6) == 75);
        CHECK(swingPercent(4) == 67);
    }

    // The edits.
    {
        CHECK(nextStepValue(kLaneBassDrum, kStepOff) == kStepNormal);
        CHECK(nextStepValue(kLaneBassDrum, kStepNormal) == kStepAccent);
        CHECK(nextStepValue(kLaneBassDrum, kStepAccent) == kStepOff);
        CHECK(nextStepValue(kLaneBassDrum, kStepFlam) == kStepOff);
        CHECK(nextStepValue(kLaneAccent, kStepOff) == kStepAccent);
        CHECK(nextStepValue(kLaneAccent, kStepAccent) == kStepOff);

        Pattern pattern;
        setStep(pattern, kLaneClosedHat, 3, kStepNormal);
        setStep(pattern, kLaneOpenHat, 3, kStepAccent);
        CHECK(pattern.steps[kLaneClosedHat][3] == kStepOff);
        CHECK(pattern.steps[kLaneOpenHat][3] == kStepAccent);
        setStep(pattern, kLaneClosedHat, 3, kStepNormal);
        CHECK(pattern.steps[kLaneOpenHat][3] == kStepOff);
        // To clear one hi-hat does not clear the other.
        setStep(pattern, kLaneOpenHat, 3, kStepOff);
        CHECK(pattern.steps[kLaneClosedHat][3] == kStepNormal);
        setStep(pattern, kLaneAccent, 0, kStepNormal);
        CHECK(pattern.steps[kLaneAccent][0] == kStepAccent);
        const Pattern before = pattern;
        setStep(pattern, -1, 0, kStepNormal);
        setStep(pattern, kLaneCount, 0, kStepNormal);
        setStep(pattern, kLaneBassDrum, kStepCount, kStepNormal);
        CHECK(pattern == before);

        // A shift turns the lane inside the length of the pattern.
        Pattern shifted;
        shifted.lastStep = 8;
        shifted.steps[kLaneBassDrum][0] = kStepAccent;
        shifted.steps[kLaneBassDrum][7] = kStepNormal;
        shiftLane(shifted, kLaneBassDrum, 1);
        CHECK(shifted.steps[kLaneBassDrum][0] == kStepNormal);
        CHECK(shifted.steps[kLaneBassDrum][1] == kStepAccent);
        CHECK(shifted.steps[kLaneBassDrum][7] == kStepOff);
        CHECK(shifted.steps[kLaneBassDrum][8] == kStepOff);
        shiftLane(shifted, kLaneBassDrum, -1);
        CHECK(shifted.steps[kLaneBassDrum][0] == kStepAccent);
        CHECK(shifted.steps[kLaneBassDrum][7] == kStepNormal);

        clearLane(shifted, kLaneBassDrum);
        for (const std::uint8_t value : shifted.steps[kLaneBassDrum])
            CHECK(value == kStepOff);

        // Random: hits only inside the pattern, the same for the same seed,
        // and no step with two hi-hats.
        Pattern random;
        random.lastStep = 10;
        for (int step = 0; step < kStepCount; ++step)
            random.steps[kLaneOpenHat][static_cast<std::size_t>(step)] =
                kStepNormal;
        randomiseLane(random, kLaneClosedHat, 1234u);
        Pattern again;
        again.lastStep = 10;
        randomiseLane(again, kLaneClosedHat, 1234u);
        int hits = 0;
        for (int step = 0; step < kStepCount; ++step) {
            const auto s = static_cast<std::size_t>(step);
            const std::uint8_t value = random.steps[kLaneClosedHat][s];
            CHECK(value == again.steps[kLaneClosedHat][s]);
            CHECK(value <= kStepAccent);
            if (step >= 10)
                CHECK(value == kStepOff);
            if (value != kStepOff) {
                ++hits;
                CHECK(random.steps[kLaneOpenHat][s] == kStepOff);
            }
        }
        CHECK(hits > 0);
    }

    return test::result("ui_model");
}
