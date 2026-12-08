#pragma once

// The geometry of the editor, the text of its values, and the edits of a
// pattern. Drawing and hit tests call the same functions, so a control is
// where it is drawn. The header does not depend on the plugin framework.
//
// The editor is 1280 by 820 logical pixels. From top to bottom: the header,
// the ten voice sections in the order of the hardware panel, the transport
// row, and the sequencer with the pattern panel at its right.

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "Parameters.hpp"
#include "Pattern.hpp"
#include "ui/UIInteraction.hpp"

namespace nineohnine::ui {

using shared::Rect;
using namespace nineohnine::plugin;

inline constexpr float kWidth = 1280.0f;
inline constexpr float kHeight = 820.0f;
inline constexpr float kMargin = 16.0f;

// ---- Header ----

inline constexpr float kHeaderHeight = 48.0f;

constexpr Rect kitBox() noexcept { return {411.0f, 10.0f, 244.0f, 28.0f}; }
constexpr Rect kitPrevious() noexcept { return {457.0f, 10.0f, 24.0f, 28.0f}; }
constexpr Rect kitNext() noexcept { return {631.0f, 10.0f, 24.0f, 28.0f}; }
constexpr Rect patternBox() noexcept { return {667.0f, 10.0f, 292.0f, 28.0f}; }
constexpr Rect patternPrevious() noexcept {
    return {737.0f, 10.0f, 24.0f, 28.0f};
}
constexpr Rect patternNext() noexcept { return {931.0f, 10.0f, 24.0f, 28.0f}; }
// The two halves of the mode switch: 0 Authentic, 1 Extended.
constexpr Rect modeRect(const int mode) noexcept {
    return {1014.0f + 90.0f * static_cast<float>(mode), 10.0f, 90.0f, 28.0f};
}
constexpr Rect sizeRect() noexcept { return {1208.0f, 10.0f, 56.0f, 28.0f}; }

// The editor sizes in percent.
inline constexpr std::array<int, 4> kScales{{75, 100, 125, 150}};

constexpr int validScale(const int percent) noexcept {
    int best = 100;
    for (const int scale : kScales)
        if (percent >= scale - 12 && percent < scale + 13)
            best = scale;
    return best;
}

constexpr int nextScale(const int percent) noexcept {
    for (std::size_t i = 0; i < kScales.size(); ++i)
        if (kScales[i] == percent)
            return kScales[(i + 1) % kScales.size()];
    return 100;
}

// ---- Voice sections ----

inline constexpr int kSectionCount = 10;
inline constexpr float kSectionY = 60.0f;
inline constexpr float kSectionHeight = 246.0f;
inline constexpr float kSectionGap = 4.0f;
inline constexpr float kSectionHeader = 24.0f;

struct Section {
    const char* name;
    float weight;
    // The voices whose hits light the lamp of the section: a first voice
    // and a count.
    int firstVoice;
    int voiceCount;
};

inline constexpr std::array<Section, kSectionCount> kSections{{
    {"ACCENT", 5.0f, 0, 0},
    {"BASS DRUM", 10.0f, 0, 1},
    {"SNARE DRUM", 10.0f, 1, 1},
    {"LOW TOM", 8.0f, 2, 1},
    {"MID TOM", 8.0f, 3, 1},
    {"HI TOM", 8.0f, 4, 1},
    {"RIM \xc2\xb7 CLAP", 10.0f, 5, 2},
    {"HI HAT", 10.0f, 7, 2},
    {"CRASH \xc2\xb7 RIDE", 10.0f, 9, 2},
    {"MASTER", 6.0f, 0, 0},
}};

constexpr Rect sectionRect(const int section) noexcept {
    float total = 0.0f;
    for (const Section& s : kSections)
        total += s.weight;
    const float unit =
        (kWidth - 2.0f * kMargin - kSectionGap * (kSectionCount - 1)) / total;
    float x = kMargin;
    for (int i = 0; i < section; ++i)
        x += kSections[static_cast<std::size_t>(i)].weight * unit + kSectionGap;
    return {x, kSectionY,
            kSections[static_cast<std::size_t>(section)].weight * unit,
            kSectionHeight};
}

// The rows of a section. Rows 0 and 1 hold the knobs of the hardware. The
// Extended row holds the smaller extended knobs. The Large row holds one
// large knob.
enum KnobRow : int { kRowUpper = 0, kRowLower, kRowExtended, kRowLarge };

struct KnobDef {
    ParameterId parameter;
    const char* label;
    int section;
    int row;
    int column;
    int columns;
};

inline constexpr std::array<KnobDef, 51> kKnobs{{
    {kParameterTotalAccent, "TOTAL", 0, kRowUpper, 0, 1},

    {kParameterBdTune, "TUNE", 1, kRowUpper, 0, 2},
    {kParameterBdLevel, "LEVEL", 1, kRowUpper, 1, 2},
    {kParameterBdAttack, "ATTACK", 1, kRowLower, 0, 2},
    {kParameterBdDecay, "DECAY", 1, kRowLower, 1, 2},
    {kParameterBdPitch, "PITCH", 1, kRowExtended, 0, 3},
    {kParameterBdDepth, "DEPTH", 1, kRowExtended, 1, 3},
    {kParameterBdDrive, "DRIVE", 1, kRowExtended, 2, 3},

    {kParameterSdTune, "TUNE", 2, kRowUpper, 0, 2},
    {kParameterSdLevel, "LEVEL", 2, kRowUpper, 1, 2},
    {kParameterSdTone, "TONE", 2, kRowLower, 0, 2},
    {kParameterSdSnappy, "SNAPPY", 2, kRowLower, 1, 2},
    {kParameterSdDecay, "DECAY", 2, kRowExtended, 0, 3},
    {kParameterSdDepth, "DEPTH", 2, kRowExtended, 1, 3},
    {kParameterSdSnapDecay, "SNAP DCY", 2, kRowExtended, 2, 3},

    {kParameterLtTune, "TUNE", 3, kRowUpper, 0, 2},
    {kParameterLtLevel, "LEVEL", 3, kRowUpper, 1, 2},
    {kParameterLtDecay, "DECAY", 3, kRowLower, 0, 1},
    {kParameterLtDepth, "DEPTH", 3, kRowExtended, 0, 3},
    {kParameterLtBend, "BEND", 3, kRowExtended, 1, 3},
    {kParameterLtTone, "TONE", 3, kRowExtended, 2, 3},

    {kParameterMtTune, "TUNE", 4, kRowUpper, 0, 2},
    {kParameterMtLevel, "LEVEL", 4, kRowUpper, 1, 2},
    {kParameterMtDecay, "DECAY", 4, kRowLower, 0, 1},
    {kParameterMtDepth, "DEPTH", 4, kRowExtended, 0, 3},
    {kParameterMtBend, "BEND", 4, kRowExtended, 1, 3},
    {kParameterMtTone, "TONE", 4, kRowExtended, 2, 3},

    {kParameterHtTune, "TUNE", 5, kRowUpper, 0, 2},
    {kParameterHtLevel, "LEVEL", 5, kRowUpper, 1, 2},
    {kParameterHtDecay, "DECAY", 5, kRowLower, 0, 1},
    {kParameterHtDepth, "DEPTH", 5, kRowExtended, 0, 3},
    {kParameterHtBend, "BEND", 5, kRowExtended, 1, 3},
    {kParameterHtTone, "TONE", 5, kRowExtended, 2, 3},

    // The extended knobs of the rim shot are below its level knob, and the
    // ones of the hand clap below its level knob.
    {kParameterRsLevel, "RIM LEVEL", 6, kRowUpper, 0, 2},
    {kParameterCpLevel, "CLAP LEVEL", 6, kRowUpper, 1, 2},
    {kParameterRsTune, "TUNE", 6, kRowExtended, 0, 4},
    {kParameterRsDecay, "DECAY", 6, kRowExtended, 1, 4},
    {kParameterCpTune, "TUNE", 6, kRowExtended, 2, 4},
    {kParameterCpTail, "TAIL", 6, kRowExtended, 3, 4},

    {kParameterHhLevel, "LEVEL", 7, kRowUpper, 0, 1},
    {kParameterChDecay, "CH DECAY", 7, kRowLower, 0, 2},
    {kParameterOhDecay, "OH DECAY", 7, kRowLower, 1, 2},
    {kParameterHhTune, "TUNE", 7, kRowExtended, 0, 2},
    {kParameterHhTone, "TONE", 7, kRowExtended, 1, 2},

    {kParameterCrLevel, "CR LEVEL", 8, kRowUpper, 0, 2},
    {kParameterRdLevel, "RD LEVEL", 8, kRowUpper, 1, 2},
    {kParameterCrTune, "CR TUNE", 8, kRowLower, 0, 2},
    {kParameterRdTune, "RD TUNE", 8, kRowLower, 1, 2},
    {kParameterCrDecay, "CR DECAY", 8, kRowExtended, 0, 2},
    {kParameterRdDecay, "RD DECAY", 8, kRowExtended, 1, 2},

    {kParameterVolume, "VOLUME", 9, kRowLarge, 0, 1},
}};

inline constexpr std::size_t kKnobCount = kKnobs.size();

// The radius of a knob with its ring of ticks.
constexpr float knobRadius(const KnobDef& knob) noexcept {
    return knob.row == kRowExtended ? 14.0f
                                    : (knob.row == kRowLarge ? 31.0f : 22.0f);
}

constexpr float knobCentreX(const KnobDef& knob) noexcept {
    const Rect section = sectionRect(knob.section);
    const float pad = knob.row == kRowExtended ? 2.0f : 4.0f;
    return section.x + pad +
           (section.width - 2.0f * pad) *
               (static_cast<float>(knob.column) + 0.5f) /
               static_cast<float>(knob.columns);
}

constexpr float knobCentreY(const KnobDef& knob) noexcept {
    const float top = kSectionY + kSectionHeader;
    switch (knob.row) {
    case kRowUpper:
        return top + 32.0f;
    case kRowLower:
        return top + 100.0f;
    case kRowExtended:
        return top + 169.0f;
    default:
        return top + 41.0f;
    }
}

// The centre of the label below a knob.
constexpr float knobLabelY(const KnobDef& knob) noexcept {
    return knobCentreY(knob) + knobRadius(knob) + 10.0f;
}

// The area that takes the pointer: the knob and its label.
constexpr Rect knobRect(const KnobDef& knob) noexcept {
    const float r = knobRadius(knob);
    return {knobCentreX(knob) - r - 3.0f, knobCentreY(knob) - r - 2.0f,
            2.0f * r + 6.0f, 2.0f * r + 20.0f};
}

// The y position of the line between the hardware knobs and the extended
// knobs of a section.
inline constexpr float kExtendedRuleY = kSectionY + kSectionHeader + 146.0f;

// The slot of a parameter in kKnobs, or -1.
constexpr int knobSlot(const std::uint32_t parameter) noexcept {
    for (std::size_t slot = 0; slot < kKnobCount; ++slot)
        if (kKnobs[slot].parameter == parameter)
            return static_cast<int>(slot);
    return -1;
}

// ---- Transport ----

constexpr Rect transportRect() noexcept {
    return {kMargin, 316.0f, kWidth - 2.0f * kMargin, 84.0f};
}
constexpr Rect startRect() noexcept { return {28.0f, 334.0f, 62.0f, 46.0f}; }
constexpr Rect stopRect() noexcept { return {96.0f, 334.0f, 62.0f, 46.0f}; }
constexpr Rect tempoRect() noexcept { return {176.0f, 328.0f, 92.0f, 44.0f}; }
inline constexpr float kTransportLabelY = 336.0f;
inline constexpr float kTransportKeyY = 350.0f;
constexpr Rect bankRect(const int bank) noexcept {
    return {304.0f + 34.0f * static_cast<float>(bank), kTransportKeyY, 30.0f,
            30.0f};
}
constexpr Rect slotRect(const int slot) noexcept {
    return {454.0f + 34.0f * static_cast<float>(slot), kTransportKeyY, 30.0f,
            30.0f};
}
constexpr Rect playModeRect(const int mode) noexcept {
    constexpr float x[4] = {894.0f, 940.0f, 1026.0f, 1084.0f};
    return {x[mode], kTransportKeyY, x[mode + 1] - x[mode], 30.0f};
}
constexpr Rect intSeqRect() noexcept { return {1150.0f, 334.0f, 102.0f, 24.0f}; }
constexpr Rect hostSyncRect() noexcept {
    return {1150.0f, 364.0f, 102.0f, 24.0f};
}

// ---- Sequencer grid ----

inline constexpr float kGridLabelWidth = 156.0f;
inline constexpr float kCellWidth = 50.0f;
inline constexpr float kCellGap = 3.0f;
inline constexpr float kRowHeight = 20.0f;
inline constexpr float kGridNumbersY = 417.0f;
inline constexpr float kGridY = 427.0f;

constexpr float cellX(const int step) noexcept {
    return kMargin + kGridLabelWidth + kCellGap +
           (kCellWidth + kCellGap) * static_cast<float>(step);
}
constexpr float rowY(const int lane) noexcept {
    return kGridY + (kRowHeight + kCellGap) * static_cast<float>(lane);
}
constexpr Rect cellRect(const int lane, const int step) noexcept {
    return {cellX(step), rowY(lane), kCellWidth, kRowHeight};
}
constexpr Rect laneNameRect(const int lane) noexcept {
    return {kMargin, rowY(lane), 110.0f, kRowHeight};
}
constexpr Rect muteRect(const int lane) noexcept {
    return {kMargin + 113.0f, rowY(lane), 20.0f, kRowHeight};
}
constexpr Rect soloRect(const int lane) noexcept {
    return {kMargin + 136.0f, rowY(lane), 20.0f, kRowHeight};
}

inline constexpr float kStepKeyY = rowY(kLaneCount) + 4.0f;
constexpr Rect stepKeyRect(const int step) noexcept {
    return {cellX(step), kStepKeyY, kCellWidth, 46.0f};
}

// The legend boxes below the step keys select the lane, as the printed
// boxes of the hardware panel name the instruments. The first five voices
// have a box of two steps.
constexpr Rect legendRect(const int lane) noexcept {
    const float y = kStepKeyY + 46.0f + 8.0f;
    if (lane >= kLaneBassDrum && lane <= kLaneHiTom) {
        const int first = (lane - kLaneBassDrum) * 2;
        return {cellX(first), y, 2.0f * kCellWidth + kCellGap, 20.0f};
    }
    if (lane >= kLaneRimShot && lane < kLaneCount)
        return {cellX(10 + lane - kLaneRimShot), y, kCellWidth, 20.0f};
    return {0.0f, 0.0f, 0.0f, 0.0f};
}

inline constexpr std::array<const char*, kLaneCount> kLegendNames{{
    "",       "BASS DRUM", "SNARE DRUM", "LOW TOM", "MID TOM", "HI TOM",
    "RIM",    "CLAP",      "CLOSED",     "OPEN",    "CRASH",   "RIDE",
}};

// ---- Pattern panel ----

constexpr Rect panelRect() noexcept {
    return {1032.0f, 410.0f, 232.0f, 398.0f};
}
inline constexpr float kPanelX = 1044.0f;
inline constexpr float kPanelWidth = 208.0f;

// The panel has two pages: the settings of the pattern, and the effects
// with the output routing. A row of two tabs at its top selects the page.
enum PanelTab : int { kPanelPattern = 0, kPanelEffects, kPanelTabCount };

inline constexpr std::array<const char*, kPanelTabCount> kPanelTabNames{{
    "PATTERN",
    "FX",
}};

constexpr Rect panelTabRect(const int tab) noexcept {
    return {kPanelX + 106.0f * static_cast<float>(tab), 418.0f, 102.0f, 22.0f};
}

// The y positions of the captions and the text of the pattern page.
inline constexpr float kScaleChipY = 448.0f;
inline constexpr float kShuffleChipY = 499.0f;
inline constexpr float kShuffleHintY = 552.0f;
inline constexpr float kLastStepChipY = 568.0f;
inline constexpr float kEditRuleY = 620.0f;
inline constexpr float kEditChipY = 627.0f;
inline constexpr float kEditHintY = 709.0f;

constexpr Rect scaleRect(const int scale) noexcept {
    return {kPanelX + 53.0f * static_cast<float>(scale), 466.0f, 49.0f, 24.0f};
}
constexpr Rect shuffleRect(const int shuffle) noexcept {
    const float width = (kPanelWidth - 18.0f) / 7.0f;
    return {kPanelX + (width + 3.0f) * static_cast<float>(shuffle), 517.0f,
            width, 24.0f};
}
constexpr Rect lastStepRect() noexcept {
    return {kPanelX, 586.0f, 100.0f, 26.0f};
}
constexpr Rect flamRect() noexcept {
    return {kPanelX + 108.0f, 586.0f, 100.0f, 26.0f};
}

// The buttons of the Edit group, in two rows of three.
enum EditButton : int {
    kEditCopy = 0,
    kEditPaste,
    kEditClear,
    kEditShiftLeft,
    kEditShiftRight,
    kEditRandom,
    kEditCount
};

inline constexpr std::array<const char*, kEditCount> kEditNames{{
    "COPY", "PASTE", "CLEAR", "\xe2\x80\xb9 SHIFT", "SHIFT \xe2\x80\xba",
    "RANDOM",
}};

constexpr Rect editRect(const int button) noexcept {
    const float width = (kPanelWidth - 8.0f) / 3.0f;
    return {kPanelX + (width + 4.0f) * static_cast<float>(button % 3),
            645.0f + 28.0f * static_cast<float>(button / 3), width, 24.0f};
}
// The pattern as a MIDI file: a button that opens a file dialog, and an
// area that the user drags to the host.
constexpr Rect exportRect() noexcept {
    return {kPanelX, 736.0f, 100.0f, 28.0f};
}
constexpr Rect dragRect() noexcept {
    return {kPanelX + 108.0f, 736.0f, 100.0f, 28.0f};
}
constexpr Rect restoreRect() noexcept {
    return {kPanelX, 770.0f, kPanelWidth, 28.0f};
}

// ---- Effects page ----

// The knobs of the effects page. They are extended controls: small, and
// without effect in the Authentic mode.
struct PanelKnob {
    ParameterId parameter;
    const char* label;
    float x;
    float y;
};

inline constexpr float kPanelKnobRadius = 14.0f;
inline constexpr float kDuckChipY = 448.0f;
inline constexpr float kMasterChipX = kPanelX + 104.0f;
inline constexpr float kDelayRuleY = 526.0f;
inline constexpr float kDelayChipY = 534.0f;
inline constexpr float kOutputsRuleY = 704.0f;
inline constexpr float kOutputsChipY = 712.0f;
inline constexpr float kOutputsHintY = 772.0f;

inline constexpr std::array<PanelKnob, 9> kPanelKnobs{{
    {kParameterDuckAmount, "AMOUNT", kPanelX + 26.0f, 486.0f},
    {kParameterDuckRelease, "RELEASE", kPanelX + 78.0f, 486.0f},
    {kParameterCompAmount, "COMP", kPanelX + 130.0f, 486.0f},
    {kParameterDrive, "DRIVE", kPanelX + 182.0f, 486.0f},
    {kParameterDelayHh, "HI HAT", kPanelX + 35.0f, 572.0f},
    {kParameterDelayCp, "CLAP", kPanelX + 104.0f, 572.0f},
    {kParameterDelayRd, "RIDE", kPanelX + 173.0f, 572.0f},
    {kParameterDelayFeedback, "FEEDBACK", kPanelX + 35.0f, 628.0f},
    {kParameterDelayTone, "TONE", kPanelX + 104.0f, 628.0f},
}};

// The centre of the label below a panel knob.
constexpr float panelKnobLabelY(const PanelKnob& knob) noexcept {
    return knob.y + kPanelKnobRadius + 10.0f;
}

// The area that takes the pointer: the knob and its label.
constexpr Rect panelKnobRect(const PanelKnob& knob) noexcept {
    return {knob.x - 23.0f, knob.y - kPanelKnobRadius - 2.0f, 46.0f,
            2.0f * kPanelKnobRadius + 20.0f};
}

inline constexpr int kDelayTimeCount = 5;
constexpr Rect delayTimeRect(const int time) noexcept {
    const float width = (kPanelWidth - 12.0f) / 5.0f;
    return {kPanelX + (width + 3.0f) * static_cast<float>(time), 668.0f, width,
            24.0f};
}

constexpr Rect outputsRect(const int outputs) noexcept {
    return {kPanelX + 106.0f * static_cast<float>(outputs), 730.0f, 102.0f,
            26.0f};
}

// ---- Menus ----

// The lists that open below the two selectors of the header. A list lies
// over the other controls while it is open.
enum Menu : int { kMenuNone = 0, kMenuKit, kMenuPattern, kMenuSize };

inline constexpr float kMenuRowHeight = 22.0f;
inline constexpr float kMenuPadding = 5.0f;
inline constexpr float kPatternMenuColumn = 168.0f;
inline constexpr float kPatternMenuHeader = 22.0f;

constexpr Rect kitMenuRect(const int kits) noexcept {
    return {kitBox().x, 42.0f, kitBox().width,
            2.0f * kMenuPadding + kMenuRowHeight * static_cast<float>(kits)};
}
constexpr Rect kitMenuItemRect(const int kit) noexcept {
    return {kitBox().x + kMenuPadding,
            42.0f + kMenuPadding + kMenuRowHeight * static_cast<float>(kit),
            kitBox().width - 2.0f * kMenuPadding, kMenuRowHeight};
}

// The list of editor sizes, below the size control. Its right edge is the
// right edge of the control.
inline constexpr float kSizeMenuWidth = 76.0f;
constexpr Rect sizeMenuRect() noexcept {
    return {sizeRect().right() - kSizeMenuWidth, 42.0f, kSizeMenuWidth,
            2.0f * kMenuPadding +
                kMenuRowHeight * static_cast<float>(kScales.size())};
}
constexpr Rect sizeMenuItemRect(const int index) noexcept {
    return {sizeMenuRect().x + kMenuPadding,
            42.0f + kMenuPadding + kMenuRowHeight * static_cast<float>(index),
            kSizeMenuWidth - 2.0f * kMenuPadding, kMenuRowHeight};
}

// The largest size that a display of `width` by `height` points shows
// completely, with room for the title bar of the window. The smallest size
// is the answer when none fits. Without a known display (0 by 0) every size
// fits.
constexpr bool scaleFits(const int percent, const float width,
                         const float height) noexcept {
    if (!(width > 0.0f) || !(height > 0.0f))
        return true;
    return kWidth * static_cast<float>(percent) / 100.0f <= width &&
           kHeight * static_cast<float>(percent) / 100.0f + 30.0f <= height;
}
constexpr int largestFittingScale(const int percent, const float width,
                                  const float height) noexcept {
    int best = kScales[0];
    for (const int scale : kScales)
        if (scale <= percent && scaleFits(scale, width, height))
            best = scale;
    return best;
}

// The pattern list: one column for each bank, with the name of the bank
// above it.
constexpr Rect patternMenuRect() noexcept {
    const float width =
        2.0f * kMenuPadding + kPatternMenuColumn * static_cast<float>(kBankCount);
    return {patternBox().centreX() - width * 0.5f, 42.0f, width,
            2.0f * kMenuPadding + kPatternMenuHeader +
                kMenuRowHeight * static_cast<float>(kPatternsPerBank)};
}
constexpr Rect patternMenuItemRect(const int pattern) noexcept {
    const Rect menu = patternMenuRect();
    return {menu.x + kMenuPadding +
                kPatternMenuColumn * static_cast<float>(pattern / kPatternsPerBank),
            menu.y + kMenuPadding + kPatternMenuHeader +
                kMenuRowHeight * static_cast<float>(pattern % kPatternsPerBank),
            kPatternMenuColumn, kMenuRowHeight};
}

// The entry of the open list at a point, or -1. `kits` is the number of
// kits.
constexpr int menuItemAt(const int menu, const int kits, const double x,
                         const double y) noexcept {
    if (menu == kMenuKit) {
        for (int kit = 0; kit < kits; ++kit)
            if (kitMenuItemRect(kit).contains(x, y))
                return kit;
    } else if (menu == kMenuPattern) {
        for (int pattern = 0; pattern < kPatternCount; ++pattern)
            if (patternMenuItemRect(pattern).contains(x, y))
                return pattern;
    } else if (menu == kMenuSize) {
        for (int index = 0; index < static_cast<int>(kScales.size()); ++index)
            if (sizeMenuItemRect(index).contains(x, y))
                return index;
    }
    return -1;
}

constexpr bool menuContains(const int menu, const int kits, const double x,
                            const double y) noexcept {
    return (menu == kMenuKit && kitMenuRect(kits).contains(x, y)) ||
           (menu == kMenuPattern && patternMenuRect().contains(x, y)) ||
           (menu == kMenuSize && sizeMenuRect().contains(x, y));
}

// ---- Hit test ----

enum class Target {
    None,
    Knob,     // a: the parameter
    Tempo,
    Cell,     // a: the lane, b: the step
    LaneName, // a: the lane
    Mute,     // a: the lane
    Solo,     // a: the lane
    StepKey,  // b: the step
    Legend,   // a: the lane
    Start,
    Stop,
    Bank,     // a: the bank
    Slot,     // a: the slot in the bank
    PlayMode, // a: the mode
    IntSeq,
    HostSync,
    Scale,    // a: the scale
    Shuffle,  // a: the shuffle
    LastStep,
    Flam,
    Edit,     // a: the button
    Restore,
    Mode,     // a: the mode
    Size,
    KitPrevious,
    KitNext,
    PatternPrevious,
    PatternNext,
    KitMenu,     // the kit selector: opens the list
    PatternMenu, // the pattern selector: opens the list
    ExportMidi,
    DragMidi,
    PanelTab,  // a: the page
    DelayTime, // a: the time
    Outputs,   // a: the routing
};

struct Hit {
    Target target = Target::None;
    int a = -1;
    int b = -1;

    constexpr bool operator==(const Hit& other) const noexcept {
        return target == other.target && a == other.a && b == other.b;
    }
    constexpr bool operator!=(const Hit& other) const noexcept {
        return !(*this == other);
    }
};

// The mouse cursor over a target: a hand over a control that takes a click,
// a vertical arrow over a control that the user drags up and down, and the
// arrow of the system over the rest.
enum class Cursor { Arrow, Hand, Drag };

constexpr Cursor cursorFor(const Target target) noexcept {
    switch (target) {
    case Target::None:
        return Cursor::Arrow;
    case Target::Knob:
    case Target::Tempo:
        return Cursor::Drag;
    default:
        return Cursor::Hand;
    }
}

// `tab` is the page that the panel shows.
constexpr Hit hitTest(const double x, const double y,
                      const int tab = kPanelPattern) noexcept {
    if (y < kHeaderHeight) {
        if (kitPrevious().contains(x, y))
            return {Target::KitPrevious};
        if (kitNext().contains(x, y))
            return {Target::KitNext};
        if (patternPrevious().contains(x, y))
            return {Target::PatternPrevious};
        if (patternNext().contains(x, y))
            return {Target::PatternNext};
        if (kitBox().contains(x, y))
            return {Target::KitMenu};
        if (patternBox().contains(x, y))
            return {Target::PatternMenu};
        for (int mode = 0; mode < 2; ++mode)
            if (modeRect(mode).contains(x, y))
                return {Target::Mode, mode};
        if (sizeRect().contains(x, y))
            return {Target::Size};
        return {};
    }
    if (y < kSectionY + kSectionHeight) {
        for (const KnobDef& knob : kKnobs)
            if (knobRect(knob).contains(x, y))
                return {Target::Knob, static_cast<int>(knob.parameter)};
        return {};
    }
    if (transportRect().contains(x, y)) {
        if (startRect().contains(x, y))
            return {Target::Start};
        if (stopRect().contains(x, y))
            return {Target::Stop};
        if (tempoRect().contains(x, y))
            return {Target::Tempo};
        for (int bank = 0; bank < kBankCount; ++bank)
            if (bankRect(bank).contains(x, y))
                return {Target::Bank, bank};
        for (int slot = 0; slot < kPatternsPerBank; ++slot)
            if (slotRect(slot).contains(x, y))
                return {Target::Slot, slot};
        for (int mode = 0; mode < 3; ++mode)
            if (playModeRect(mode).contains(x, y))
                return {Target::PlayMode, mode};
        if (intSeqRect().contains(x, y))
            return {Target::IntSeq};
        if (hostSyncRect().contains(x, y))
            return {Target::HostSync};
        return {};
    }
    if (panelRect().contains(x, y)) {
        for (int page = 0; page < kPanelTabCount; ++page)
            if (panelTabRect(page).contains(x, y))
                return {Target::PanelTab, page};
        if (tab == kPanelEffects) {
            for (const PanelKnob& knob : kPanelKnobs)
                if (panelKnobRect(knob).contains(x, y))
                    return {Target::Knob, static_cast<int>(knob.parameter)};
            for (int time = 0; time < kDelayTimeCount; ++time)
                if (delayTimeRect(time).contains(x, y))
                    return {Target::DelayTime, time};
            for (int outputs = 0; outputs < 2; ++outputs)
                if (outputsRect(outputs).contains(x, y))
                    return {Target::Outputs, outputs};
            return {};
        }
        for (int scale = 0; scale < kScaleCount; ++scale)
            if (scaleRect(scale).contains(x, y))
                return {Target::Scale, scale};
        for (int shuffle = 0; shuffle <= kShuffleMaximum; ++shuffle)
            if (shuffleRect(shuffle).contains(x, y))
                return {Target::Shuffle, shuffle};
        if (lastStepRect().contains(x, y))
            return {Target::LastStep};
        if (flamRect().contains(x, y))
            return {Target::Flam};
        for (int button = 0; button < kEditCount; ++button)
            if (editRect(button).contains(x, y))
                return {Target::Edit, button};
        if (exportRect().contains(x, y))
            return {Target::ExportMidi};
        if (dragRect().contains(x, y))
            return {Target::DragMidi};
        if (restoreRect().contains(x, y))
            return {Target::Restore};
        return {};
    }
    for (int lane = 0; lane < kLaneCount; ++lane) {
        if (y < rowY(lane) || y > rowY(lane) + kRowHeight)
            continue;
        if (laneNameRect(lane).contains(x, y))
            return {Target::LaneName, lane};
        if (lane != kLaneAccent && muteRect(lane).contains(x, y))
            return {Target::Mute, lane};
        if (lane != kLaneAccent && soloRect(lane).contains(x, y))
            return {Target::Solo, lane};
        for (int step = 0; step < kStepCount; ++step)
            if (cellRect(lane, step).contains(x, y))
                return {Target::Cell, lane, step};
    }
    for (int step = 0; step < kStepCount; ++step)
        if (stepKeyRect(step).contains(x, y))
            return {Target::StepKey, -1, step};
    for (int lane = kLaneBassDrum; lane < kLaneCount; ++lane)
        if (legendRect(lane).contains(x, y))
            return {Target::Legend, lane};
    return {};
}

// ---- Text ----

// The value of a parameter as the editor shows it: a knob as a number from
// 0 to 100, the tempo in BPM.
inline void formatValue(const std::uint32_t index, const float value,
                        char* const buffer, const std::size_t size) noexcept {
    if (size == 0)
        return;
    if (index == kParameterTempo)
        std::snprintf(buffer, size, "%d", static_cast<int>(value + 0.5f));
    else if (index < kParameterCount && !kParameterSpecs[index].integer)
        std::snprintf(buffer, size, "%d",
                      static_cast<int>(normaliseParameter(index, value) *
                                           100.0f +
                                       0.5f));
    else
        std::snprintf(buffer, size, "%d", static_cast<int>(value));
}

// The name of a pattern slot: "A-01" to "D-12".
inline void slotName(const int pattern, char* const buffer,
                     const std::size_t size) noexcept {
    const int index = pattern < 0 ? 0 : pattern % kPatternCount;
    std::snprintf(buffer, size, "%c-%02d",
                  static_cast<char>('A' + index / kPatternsPerBank),
                  index % kPatternsPerBank + 1);
}

// The swing of a shuffle setting at the 16th scale, in percent.
constexpr int swingPercent(const int shuffle) noexcept {
    return ((12 + shuffle) * 100 + 12) / 24;
}

// ---- Pattern edits ----

// The value that a click gives to a step: off, normal, accent, off. The
// Total Accent lane has off and on. A flam step goes to off.
constexpr std::uint8_t nextStepValue(const int lane,
                                     const std::uint8_t value) noexcept {
    if (lane == kLaneAccent)
        return value == kStepOff ? kStepAccent : kStepOff;
    if (value == kStepOff)
        return kStepNormal;
    if (value == kStepNormal)
        return kStepAccent;
    return kStepOff;
}

// Sets a step. A closed hi-hat removes the open hi-hat of the step and the
// other way round, because the hardware has one hi-hat for each step.
constexpr void setStep(Pattern& pattern, const int lane, const int step,
                       const std::uint8_t value) noexcept {
    if (lane < 0 || lane >= kLaneCount || step < 0 || step >= kStepCount)
        return;
    const auto s = static_cast<std::size_t>(step);
    pattern.steps[static_cast<std::size_t>(lane)][s] =
        lane == kLaneAccent && value != kStepOff ? kStepAccent : value;
    if (value != kStepOff) {
        if (lane == kLaneClosedHat)
            pattern.steps[kLaneOpenHat][s] = kStepOff;
        else if (lane == kLaneOpenHat)
            pattern.steps[kLaneClosedHat][s] = kStepOff;
    }
}

// Turns the steps of a lane by one step inside the length of the pattern.
// `direction` is -1 for earlier and 1 for later.
constexpr void shiftLane(Pattern& pattern, const int lane,
                         const int direction) noexcept {
    if (lane < 0 || lane >= kLaneCount || pattern.lastStep < 2)
        return;
    const int length = pattern.lastStep;
    std::array<std::uint8_t, kStepCount> old =
        pattern.steps[static_cast<std::size_t>(lane)];
    for (int step = 0; step < length; ++step) {
        const int from = ((step - direction) % length + length) % length;
        setStep(pattern, lane, step, old[static_cast<std::size_t>(from)]);
    }
}

constexpr void clearLane(Pattern& pattern, const int lane) noexcept {
    if (lane < 0 || lane >= kLaneCount)
        return;
    for (std::uint8_t& value : pattern.steps[static_cast<std::size_t>(lane)])
        value = kStepOff;
}

// Fills a lane with hits from a pseudo-random sequence. About one step in
// three gets a hit, and about one hit in three is an accent.
constexpr void randomiseLane(Pattern& pattern, const int lane,
                             std::uint32_t seed) noexcept {
    if (lane < 0 || lane >= kLaneCount)
        return;
    clearLane(pattern, lane);
    for (int step = 0; step < pattern.lastStep; ++step) {
        seed = seed * 1664525u + 1013904223u;
        const std::uint32_t hit = (seed >> 16) % 100u;
        seed = seed * 1664525u + 1013904223u;
        const std::uint32_t accent = (seed >> 16) % 100u;
        if (hit < 32u)
            setStep(pattern, lane, step,
                    accent < 30u ? kStepAccent : kStepNormal);
    }
}

} // namespace nineohnine::ui
