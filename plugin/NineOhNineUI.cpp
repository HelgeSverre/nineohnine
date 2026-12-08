#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "FactoryPatterns.generated.hpp"
#include "MidiFile.hpp"
#include "NineOhNineShared.hpp"
#include "NineOhNineUIModel.hpp"
#include "Parameters.hpp"
#include "Pattern.hpp"
#include "PatternStore.hpp"
#include "ui/FileDrag.hpp"
#include "ui/UIComponents.hpp"

START_NAMESPACE_DISTRHO

namespace {

namespace model = nineohnine::ui;
using namespace nineohnine::plugin;
using namespace nineohnine::ui::shared;
using model::Hit;
using model::Target;

using Clock = std::chrono::steady_clock;

// A lamp stays lit for this time after a hit.
constexpr double kLampSeconds = 0.09;
// After an edit in the editor, the copy of the processor is not read for
// this time: the processor can still hold the pattern from before the edit.
constexpr double kEditHoldSeconds = 0.4;

} // namespace

class NineOhNineUI final : public nineohnine::ui::shared::Canvas,
                           private DGL_NAMESPACE::IdleCallback {
public:
    NineOhNineUI()
        : Canvas(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT,
                 model::kWidth, model::kHeight) {
        for (std::uint32_t i = 0; i < kParameterCount; ++i)
            parameters_[i] = kParameterSpecs[i].defaultValue;
        for (int index = 0; index < kPatternCount; ++index)
            patterns_[static_cast<std::size_t>(index)] =
                kFactoryPatterns[static_cast<std::size_t>(index)].pattern;

        // The plugin instance, when the host runs the editor in the process
        // of the plugin.
        if (void* const instance = getPluginInstancePointer()) {
            shared_ = &static_cast<NineOhNinePluginBase*>(
                           static_cast<Plugin*>(instance))
                           ->shared;
            for (int index = 0; index < kPatternCount; ++index)
                patterns_[static_cast<std::size_t>(index)] =
                    shared_->store.load(index);
            for (int voice = 0; voice < kVoiceCount; ++voice) {
                mutes_[static_cast<std::size_t>(voice)] =
                    shared_->store.mute(voice);
                hits_[static_cast<std::size_t>(voice)] =
                    shared_->hits[static_cast<std::size_t>(voice)].load(
                        std::memory_order_relaxed);
            }
        }
        lastEdit_ = Clock::now() - std::chrono::seconds(10);
        // A timer of the editor itself. Some hosts call the idle function
        // of a plugin only 30 times in a second, and the playhead is then
        // visibly late.
        addIdleCallback(this, 16);
    }

    ~NineOhNineUI() override { removeIdleCallback(this); }

protected:
    void idleCallback() override { onIdle(); }

    void parameterChanged(const std::uint32_t index,
                          const float value) override {
        if (index >= kParameterCount)
            return;
        const float clamped = clampParameter(index, value);
        if (parameters_[index] == clamped)
            return;
        parameters_[index] = clamped;
        repaint();
    }

    void programLoaded(const std::uint32_t index) override {
        if (index >= kPrograms.size())
            return;
        for (std::uint32_t i = 0; i < kParameterCount; ++i)
            if (isKitParameter(i))
                parameters_[i] = programValue(kPrograms[index], i);
        program_ = static_cast<int>(index);
        repaint();
    }

    void stateChanged(const char* const key, const char* const value) override {
        if (std::strcmp(key, kStateUiScale) == 0) {
            applyScale(model::validScale(std::atoi(value)));
            return;
        }
        if (std::strcmp(key, kStateMutes) == 0) {
            if (value != nullptr && std::strlen(value) == kVoiceCount)
                for (std::size_t voice = 0; voice < kVoiceCount; ++voice)
                    if (value[voice] >= '0' && value[voice] <= '2')
                        mutes_[voice] =
                            static_cast<std::uint8_t>(value[voice] - '0');
            repaint();
            return;
        }
        const int index = patternForStateKey(key);
        if (index >= 0 &&
            patternFromText(value, patterns_[static_cast<std::size_t>(index)]))
            repaint();
    }

    // The editor draws again only when the picture changes: the playhead
    // moved, a lamp changed, or the processor has another pattern.
    void onIdle() override {
        if (capturing() || shared_ == nullptr)
            return;
        const Clock::time_point now = Clock::now();
        bool changed = false;

        const bool running = shared_->running.load(std::memory_order_relaxed);
        const int step = shared_->step.load(std::memory_order_relaxed);
        const int playing =
            shared_->playingPattern.load(std::memory_order_relaxed);
        const float tempo = shared_->tempo.load(std::memory_order_relaxed);
        if (running != running_ || step != step_ || playing != playing_ ||
            std::abs(tempo - tempo_) >= 0.5f) {
            running_ = running;
            step_ = step;
            playing_ = playing;
            tempo_ = tempo;
            changed = true;
        }

        for (std::size_t voice = 0; voice < kVoiceCount; ++voice) {
            const std::uint32_t hits =
                shared_->hits[voice].load(std::memory_order_relaxed);
            const bool lit = lampLit(voice, now);
            if (hits != hits_[voice]) {
                hits_[voice] = hits;
                lamps_[voice] = now;
                changed = true;
            } else if (lit != lampWasLit_[voice]) {
                changed = true;
            }
            lampWasLit_[voice] = lampLit(voice, now);
        }

        if (std::chrono::duration<double>(now - lastEdit_).count() >
            kEditHoldSeconds) {
            const int current = currentPattern();
            const Pattern stored = shared_->store.load(current);
            if (!(stored == patterns_[static_cast<std::size_t>(current)])) {
                patterns_[static_cast<std::size_t>(current)] = stored;
                changed = true;
            }
            for (int voice = 0; voice < kVoiceCount; ++voice) {
                const std::uint8_t mute = shared_->store.mute(voice);
                if (mute != mutes_[static_cast<std::size_t>(voice)]) {
                    mutes_[static_cast<std::size_t>(voice)] = mute;
                    changed = true;
                }
            }
        }
        if (changed)
            repaint();
    }

    void onNanoDisplay() override {
        beginLogicalFrame();
        drawSurface();
        drawHeader();
        for (int section = 0; section < model::kSectionCount; ++section)
            drawSection(section);
        for (const model::KnobDef& knob : model::kKnobs)
            drawControl(knob);
        drawTransport();
        drawGrid();
        drawStepKeys();
        drawPatternPanel();
        drawMenu();
        endLogicalFrame();
    }

    bool onMouse(const MouseEvent& event) override {
        const double x = logicalX(event.pos.getX());
        const double y = logicalY(event.pos.getY());
        if (!event.press)
            return endDrags();
        if (menu_ != model::kMenuNone) {
            // A click on an entry selects it. A click at another place
            // closes the list and does nothing more.
            const int item = model::menuItemAt(menu_, kitCount(), x, y);
            const int menu = menu_;
            closeMenu();
            if (item >= 0 && event.button == DGL_NAMESPACE::kMouseButtonLeft) {
                if (menu == model::kMenuKit)
                    applyProgram(item);
                else if (menu == model::kMenuSize) {
                    if (scaleFits(model::kScales[static_cast<std::size_t>(item)]))
                        setScale(model::kScales[static_cast<std::size_t>(item)]);
                }
                else
                    setParameter(kParameterPattern, static_cast<float>(item));
            }
            return true;
        }
        const Hit hit = model::hitTest(x, y, panelTab_);

        if (event.button == DGL_NAMESPACE::kMouseButtonRight) {
            // The right button sets and removes a flam on a voice step.
            if (hit.target == Target::Cell && hit.a != kLaneAccent) {
                toggleFlam(hit.a, hit.b);
                return true;
            }
            if (hit.target == Target::StepKey && lane_ != kLaneAccent) {
                toggleFlam(lane_, hit.b);
                return true;
            }
            if (hit.target == Target::LastStep) {
                stepLastStep(-1);
                return true;
            }
            if (hit.target == Target::Flam) {
                stepFlam(-1);
                return true;
            }
            return false;
        }
        if (event.button != DGL_NAMESPACE::kMouseButtonLeft)
            return false;

        const bool doubleClick =
            hit == lastClick_ && event.time != 0 && lastClickTime_ != 0 &&
            event.time - lastClickTime_ <= 350;
        lastClick_ = hit;
        lastClickTime_ = event.time;

        switch (hit.target) {
        case Target::None:
            return false;
        case Target::Knob:
        case Target::Tempo: {
            const auto index = hit.target == Target::Tempo
                                   ? static_cast<std::uint32_t>(kParameterTempo)
                                   : static_cast<std::uint32_t>(hit.a);
            focused_ = static_cast<int>(index);
            if (doubleClick) {
                lastClick_ = {};
                setParameter(index, kParameterSpecs[index].defaultValue);
                return true;
            }
            drag_.begin(static_cast<int>(index), x, y,
                        normaliseParameter(index, parameters_[index]));
            editParameter(index, true);
            repaint();
            return true;
        }
        case Target::Cell: {
            Pattern& pattern = editedPattern();
            const std::uint8_t value = model::nextStepValue(
                hit.a, pattern.steps[static_cast<std::size_t>(hit.a)]
                                    [static_cast<std::size_t>(hit.b)]);
            model::setStep(pattern, hit.a, hit.b, value);
            paintLane_ = hit.a;
            paintValue_ = value;
            lane_ = hit.a;
            pushPattern();
            return true;
        }
        case Target::StepKey: {
            Pattern& pattern = editedPattern();
            const std::uint8_t value = model::nextStepValue(
                lane_, pattern.steps[static_cast<std::size_t>(lane_)]
                                    [static_cast<std::size_t>(hit.b)]);
            model::setStep(pattern, lane_, hit.b, value);
            paintLane_ = lane_;
            paintValue_ = value;
            pushPattern();
            return true;
        }
        case Target::LaneName:
        case Target::Legend:
            lane_ = hit.a;
            repaint();
            return true;
        case Target::Mute:
            toggleMute(hit.a - 1, kMuteOn);
            return true;
        case Target::Solo:
            toggleMute(hit.a - 1, kMuteSolo);
            return true;
        case Target::Start:
            pressed_ = Target::Start;
            setParameter(kParameterRun, 1.0f);
            repaint();
            return true;
        case Target::Stop:
            pressed_ = Target::Stop;
            setParameter(kParameterRun, 0.0f);
            repaint();
            return true;
        case Target::Bank:
            setParameter(kParameterPattern,
                         static_cast<float>(hit.a * kPatternsPerBank +
                                            currentPattern() % kPatternsPerBank));
            return true;
        case Target::Slot:
            setParameter(kParameterPattern,
                         static_cast<float>(currentPattern() /
                                                kPatternsPerBank *
                                                kPatternsPerBank +
                                            hit.a));
            return true;
        case Target::PlayMode:
            setParameter(kParameterPlayMode, static_cast<float>(hit.a));
            return true;
        case Target::IntSeq:
            toggleParameter(kParameterIntSeq);
            return true;
        case Target::HostSync:
            toggleParameter(kParameterHostSync);
            return true;
        case Target::Scale: {
            Pattern& pattern = editedPattern();
            pattern.scale = static_cast<std::uint8_t>(hit.a);
            sanitisePattern(pattern);
            pushPattern();
            return true;
        }
        case Target::Shuffle:
            editedPattern().shuffle = static_cast<std::uint8_t>(hit.a);
            pushPattern();
            return true;
        case Target::LastStep:
            stepLastStep(1);
            return true;
        case Target::Flam:
            stepFlam(1);
            return true;
        case Target::Edit:
            edit(hit.a);
            return true;
        case Target::Restore:
            editedPattern() =
                kFactoryPatterns[static_cast<std::size_t>(currentPattern())]
                    .pattern;
            pushPattern();
            return true;
        case Target::Mode:
            setParameter(kParameterMode, static_cast<float>(hit.a));
            return true;
        case Target::Size:
            openMenu(model::kMenuSize);
            return true;
        case Target::KitPrevious:
            loadProgram(-1);
            return true;
        case Target::KitNext:
            loadProgram(1);
            return true;
        case Target::PatternPrevious:
            setParameter(kParameterPattern,
                         static_cast<float>((currentPattern() + kPatternCount -
                                             1) %
                                            kPatternCount));
            return true;
        case Target::PatternNext:
            setParameter(kParameterPattern,
                         static_cast<float>((currentPattern() + 1) %
                                            kPatternCount));
            return true;
        case Target::KitMenu:
            openMenu(model::kMenuKit);
            return true;
        case Target::PatternMenu:
            openMenu(model::kMenuPattern);
            return true;
        case Target::ExportMidi:
            exportMidi();
            return true;
        case Target::DragMidi:
            // On a system without the drag, the control saves the file.
            if (!dragMidi())
                exportMidi();
            return true;
        case Target::PanelTab:
            panelTab_ = hit.a;
            hovered_ = {};
            repaint();
            return true;
        case Target::DelayTime:
            setParameter(kParameterDelayTime, static_cast<float>(hit.a));
            return true;
        case Target::Outputs:
            if (kVoiceOutputs)
                setParameter(kParameterOutputs, static_cast<float>(hit.a));
            return true;
        }
        return false;
    }

    bool onMotion(const MotionEvent& event) override {
        if (capturing())
            return false;
        const double x = logicalX(event.pos.getX());
        const double y = logicalY(event.pos.getY());
        if (drag_.active()) {
            const bool fine = (event.mod & DGL_NAMESPACE::kModifierShift) != 0;
            const auto index = static_cast<std::uint32_t>(drag_.parameter());
            setParameter(index,
                         denormaliseParameter(
                             index, drag_.valueAt(x, y, 0.0f, 1.0f,
                                                  fine ? 800.0 : 200.0)),
                         false);
            return true;
        }
        if (menu_ != model::kMenuNone) {
            const int item = model::menuItemAt(menu_, kitCount(), x, y);
            if (item != menuHover_) {
                menuHover_ = item;
                repaint();
            }
            const bool available =
                item >= 0 &&
                (menu_ != model::kMenuSize ||
                 scaleFits(model::kScales[static_cast<std::size_t>(item)]));
            setPointer(available ? model::Cursor::Hand : model::Cursor::Arrow);
            return true;
        }
        const Hit next = model::hitTest(x, y, panelTab_);
        if (paintLane_ >= 0) {
            // A drag over the steps gives each of them the value of the
            // first one.
            const bool onLane =
                (next.target == Target::Cell && next.a == paintLane_) ||
                (next.target == Target::StepKey && paintLane_ == lane_);
            if (onLane) {
                Pattern& pattern = editedPattern();
                if (pattern.steps[static_cast<std::size_t>(paintLane_)]
                                 [static_cast<std::size_t>(next.b)] !=
                    paintValue_) {
                    model::setStep(pattern, paintLane_, next.b, paintValue_);
                    pushPattern();
                }
            }
            return true;
        }
        if (next != hovered_) {
            hovered_ = next;
            repaint();
        }
        // The two MIDI controls take no click where the system has no file
        // drag.
        const bool unavailable =
            (!model::kFileDragAvailable &&
             (next.target == Target::ExportMidi ||
              next.target == Target::DragMidi)) ||
            (!kVoiceOutputs && next.target == Target::Outputs);
        setPointer(unavailable ? model::Cursor::Arrow
                               : model::cursorFor(next.target));
        return next.target != Target::None;
    }

    bool onScroll(const ScrollEvent& event) override {
        if (menu_ != model::kMenuNone)
            return true;
        const Hit hit = model::hitTest(logicalX(event.pos.getX()),
                                       logicalY(event.pos.getY()), panelTab_);
        const bool fine = (event.mod & DGL_NAMESPACE::kModifierShift) != 0;
        if (hit.target == Target::LastStep || hit.target == Target::Flam) {
            const float steps = scroll_.steps(
                hit.target == Target::LastStep ? -2 : -3, event.delta.getY(),
                true);
            if (steps != 0.0f) {
                if (hit.target == Target::LastStep)
                    stepLastStep(steps > 0.0f ? 1 : -1, false);
                else
                    stepFlam(steps > 0.0f ? 1 : -1, false);
            }
            return true;
        }
        int parameter = -1;
        if (hit.target == Target::Knob)
            parameter = hit.a;
        else if (hit.target == Target::Tempo)
            parameter = kParameterTempo;
        if (parameter < 0)
            return false;
        const auto index = static_cast<std::uint32_t>(parameter);
        const float steps = scroll_.steps(
            parameter, event.delta.getY() * (fine ? 0.25 : 1.0), false);
        if (focused_ != parameter) {
            focused_ = parameter;
            repaint();
        }
        if (steps != 0.0f)
            nudge(index, steps);
        return true;
    }

    bool onKeyboard(const KeyboardEvent& event) override {
        if (event.press && menu_ != model::kMenuNone &&
            event.key == DGL_NAMESPACE::kKeyEscape) {
            closeMenu();
            return true;
        }
        if (!event.press || focused_ < 0)
            return false;
        float steps = 0.0f;
        switch (event.key) {
        case DGL_NAMESPACE::kKeyUp:
        case DGL_NAMESPACE::kKeyRight:
            steps = 1.0f;
            break;
        case DGL_NAMESPACE::kKeyDown:
        case DGL_NAMESPACE::kKeyLeft:
            steps = -1.0f;
            break;
        default:
            return false;
        }
        if ((event.mod & DGL_NAMESPACE::kModifierShift) != 0)
            steps *= 10.0f;
        nudge(static_cast<std::uint32_t>(focused_), steps);
        return true;
    }

#ifdef NINEOHNINE_UI_CAPTURE
    std::size_t captureStateCount() const override { return 6; }
    const char* captureStateName(const std::size_t state) const override {
        switch (state) {
        case 0:
            return "nineohnine";
        case 1:
            return "nineohnine-playing";
        case 2:
            return "nineohnine-authentic";
        case 3:
            return "nineohnine-pattern-list";
        case 4:
            return "nineohnine-size-list";
        default:
            return "nineohnine-effects";
        }
    }
    void applyCaptureState(const std::size_t state) override {
        for (std::uint32_t i = 0; i < kParameterCount; ++i)
            parameters_[i] = kParameterSpecs[i].defaultValue;
        for (int index = 0; index < kPatternCount; ++index)
            patterns_[static_cast<std::size_t>(index)] =
                kFactoryPatterns[static_cast<std::size_t>(index)].pattern;
        mutes_.fill(kMuteOff);
        hovered_ = {};
        focused_ = -1;
        program_ = 0;
        lane_ = kLaneBassDrum;
        running_ = false;
        step_ = -1;
        playing_ = 0;
        tempo_ = 120.0f;
        captureLamps_ = false;
        panelTab_ = model::kPanelPattern;
        menu_ = state == 3 ? model::kMenuPattern
                           : (state == 4 ? model::kMenuSize : model::kMenuNone);
        menuHover_ = state == 3 ? 17 : (state == 4 ? 2 : -1);
        if (state == 1) {
            // A pattern that plays: the playhead is on step 5, where the
            // bass drum and the hi-hat sound. One voice is in solo.
            parameters_[kParameterRun] = 1.0f;
            parameters_[kParameterPattern] = 3.0f;
            playing_ = 3;
            running_ = true;
            step_ = 4;
            tempo_ = 122.0f;
            captureLamps_ = true;
            lane_ = kLaneClosedHat;
            mutes_[kLaneRimShot - 1] = kMuteOn;
            program_ = 1;
            for (std::uint32_t i = 0; i < kParameterCount; ++i)
                if (isKitParameter(i))
                    parameters_[i] = programValue(kPrograms[1], i);
        } else if (state == 5) {
            // The effects page with the Trance kit and its pattern.
            panelTab_ = model::kPanelEffects;
            program_ = 5;
            for (std::uint32_t i = 0; i < kParameterCount; ++i)
                if (isKitParameter(i))
                    parameters_[i] = programValue(kPrograms[5], i);
            parameters_[kParameterPattern] = 24.0f;
            playing_ = 24;
            lane_ = kLaneOpenHat;
        } else if (state == 2) {
            parameters_[kParameterMode] = kModeAuthentic;
            parameters_[kParameterPattern] = 14.0f;
            playing_ = 14;
            lane_ = kLaneSnareDrum;
        }
    }
#endif

private:
    int currentPattern() const noexcept {
        return std::clamp(static_cast<int>(parameters_[kParameterPattern]), 0,
                          kPatternCount - 1);
    }

    Pattern& editedPattern() noexcept {
        return patterns_[static_cast<std::size_t>(currentPattern())];
    }

    const Pattern& shownPattern() const noexcept {
        return patterns_[static_cast<std::size_t>(currentPattern())];
    }

    bool extended() const noexcept {
        return parameters_[kParameterMode] >= 0.5f;
    }

    bool lampLit(const std::size_t voice,
                 const Clock::time_point now) const noexcept {
        return std::chrono::duration<double>(now - lamps_[voice]).count() <
               kLampSeconds;
    }

    void setParameter(const std::uint32_t index, const float value,
                      const bool bracketEdit = true) {
        const float clamped = clampParameter(index, value);
        if (clamped == parameters_[index])
            return;
        if (bracketEdit)
            editParameter(index, true);
        parameters_[index] = clamped;
        setParameterValue(index, clamped);
        if (bracketEdit)
            editParameter(index, false);
        // The sound is no longer the sound of a kit.
        if (isKitParameter(index))
            program_ = -1;
        repaint();
    }

    void toggleParameter(const std::uint32_t index) {
        setParameter(index, parameters_[index] >= 0.5f ? 0.0f : 1.0f);
    }

    // One step is 1 % of the travel of a knob.
    void nudge(const std::uint32_t index, const float steps) {
        setParameter(index,
                     denormaliseParameter(
                         index, normaliseParameter(index, parameters_[index]) +
                                    steps / 100.0f));
    }

    bool endDrags() {
        bool handled = false;
        if (pressed_ != Target::None) {
            pressed_ = Target::None;
            handled = true;
        }
        if (drag_.active()) {
            editParameter(static_cast<std::uint32_t>(drag_.parameter()), false);
            drag_.end();
            handled = true;
        }
        if (paintLane_ >= 0) {
            paintLane_ = -1;
            handled = true;
        }
        if (handled)
            repaint();
        return handled;
    }

    // Sends the pattern of the editor to the processor and to the plugin
    // state.
    void pushPattern() {
        const int index = currentPattern();
        sanitisePattern(patterns_[static_cast<std::size_t>(index)]);
        char text[kPatternTextLength + 1];
        patternToText(patterns_[static_cast<std::size_t>(index)], text);
        setState(patternStateKey(index).text, text);
        lastEdit_ = Clock::now();
        repaint();
    }

    void toggleFlam(const int lane, const int step) {
        Pattern& pattern = editedPattern();
        const std::uint8_t value =
            pattern.steps[static_cast<std::size_t>(lane)]
                         [static_cast<std::size_t>(step)];
        model::setStep(pattern, lane, step,
                       value == kStepFlam ? kStepOff : kStepFlam);
        lane_ = lane;
        pushPattern();
    }

    void stepLastStep(const int direction, const bool wrap = true) {
        Pattern& pattern = editedPattern();
        const int maximum = maximumLastStep(pattern.scale);
        int next = pattern.lastStep + direction;
        if (next > maximum)
            next = wrap ? 1 : maximum;
        if (next < 1)
            next = wrap ? maximum : 1;
        if (next == pattern.lastStep)
            return;
        pattern.lastStep = static_cast<std::uint8_t>(next);
        pushPattern();
    }

    void stepFlam(const int direction, const bool wrap = true) {
        Pattern& pattern = editedPattern();
        int next = pattern.flam + direction;
        if (next > kFlamMaximum)
            next = wrap ? 0 : kFlamMaximum;
        if (next < 0)
            next = wrap ? kFlamMaximum : 0;
        if (next == pattern.flam)
            return;
        pattern.flam = static_cast<std::uint8_t>(next);
        pushPattern();
    }

    void edit(const int button) {
        Pattern& pattern = editedPattern();
        const auto lane = static_cast<std::size_t>(lane_);
        switch (button) {
        case model::kEditCopy:
            clipboard_ = pattern.steps[lane];
            clipboardValid_ = true;
            repaint();
            return;
        case model::kEditPaste:
            if (!clipboardValid_)
                return;
            for (int step = 0; step < kStepCount; ++step)
                model::setStep(pattern, lane_, step,
                               clipboard_[static_cast<std::size_t>(step)]);
            break;
        case model::kEditClear:
            model::clearLane(pattern, lane_);
            break;
        case model::kEditShiftLeft:
            model::shiftLane(pattern, lane_, -1);
            break;
        case model::kEditShiftRight:
            model::shiftLane(pattern, lane_, 1);
            break;
        case model::kEditRandom:
            random_ = random_ * 1664525u + 1013904223u;
            model::randomiseLane(pattern, lane_, random_);
            break;
        default:
            return;
        }
        pushPattern();
    }

    void toggleMute(const int voice, const std::uint8_t value) {
        if (voice < 0 || voice >= kVoiceCount)
            return;
        std::uint8_t& mute = mutes_[static_cast<std::size_t>(voice)];
        mute = mute == value ? kMuteOff : value;
        char text[kVoiceCount + 1];
        for (std::size_t i = 0; i < kVoiceCount; ++i)
            text[i] = static_cast<char>('0' + mutes_[i]);
        text[kVoiceCount] = '\0';
        setState(kStateMutes, text);
        lastEdit_ = Clock::now();
        repaint();
    }

    int kitCount() const noexcept { return static_cast<int>(kPrograms.size()); }

    void applyProgram(const int index) {
        if (index < 0 || index >= kitCount())
            return;
        for (std::uint32_t i = 0; i < kParameterCount; ++i)
            if (isKitParameter(i))
                setParameter(
                    i,
                    programValue(kPrograms[static_cast<std::size_t>(index)], i));
        program_ = index;
        repaint();
    }

    void loadProgram(const int direction) {
        const int count = kitCount();
        applyProgram(program_ < 0 ? 0 : (program_ + direction + count) % count);
    }

    void openMenu(const int menu) {
        menu_ = menu;
        menuHover_ = -1;
        hovered_ = {};
        repaint();
    }

    void closeMenu() {
        menu_ = model::kMenuNone;
        menuHover_ = -1;
        repaint();
    }

    // The name of a pattern as the editor shows it: "A-04 Chicago House 1".
    void patternName(const int index, char* const buffer,
                     const std::size_t size) const {
        char slot[8]{};
        model::slotName(index, slot, sizeof(slot));
        std::snprintf(buffer, size, "%s %s", slot,
                      kFactoryPatterns[static_cast<std::size_t>(index)].name);
    }

    // The tempo that the sequencer uses, as far as the editor knows it.
    float shownTempo() const noexcept {
        const bool hostSync = parameters_[kParameterHostSync] >= 0.5f;
        return shared_ != nullptr && (hostSync || running_)
                   ? tempo_
                   : parameters_[kParameterTempo];
    }

    // The selected pattern as a MIDI file, and its file name.
    MidiFile currentMidi(char* const name, const std::size_t size) const {
        char title[64]{};
        patternName(currentPattern(), title, sizeof(title));
        midiFileName(title, name, size);
        return patternToMidi(shownPattern(), shownTempo(),
                             parameters_[kParameterTotalAccent], title);
    }

    bool dragMidi() {
        char name[80]{};
        const MidiFile file = currentMidi(name, sizeof(name));
        return model::dragFile(getWindow().getNativeWindowHandle(), name,
                               file.data.data(), file.size);
    }

    bool exportMidi() {
        char name[80]{};
        const MidiFile file = currentMidi(name, sizeof(name));
        return model::saveFile(getWindow().getNativeWindowHandle(), name,
                               file.data.data(), file.size);
    }

    // The user selected a size: keep it in the plugin state and apply it.
    void setScale(const int percent) {
        char value[8]{};
        std::snprintf(value, sizeof(value), "%d", percent);
        setState(kStateUiScale, value);
        applyScale(percent);
    }

    void setPointer(const model::Cursor cursor) {
        if (cursor == cursor_)
            return;
        cursor_ = cursor;
        getWindow().setCursor(
            cursor == model::Cursor::Hand
                ? DGL_NAMESPACE::kMouseCursorHand
                : (cursor == model::Cursor::Drag
                       ? DGL_NAMESPACE::kMouseCursorUpDown
                       : DGL_NAMESPACE::kMouseCursorArrow));
    }

    // True when the display shows the whole window at `percent`.
    bool scaleFits(const int percent) const {
        float width = 0.0f;
        float height = 0.0f;
        if (!model::displaySize(getWindow().getNativeWindowHandle(), width,
                                height))
            return true;
        return model::scaleFits(percent, width, height);
    }

    void applyScale(int percent) {
        // A session from a larger display can ask for a size that this
        // display does not show completely. The size control would then be
        // outside the display.
        if (!capturing()) {
            float width = 0.0f;
            float height = 0.0f;
            if (model::displaySize(getWindow().getNativeWindowHandle(), width,
                                   height))
                percent = model::largestFittingScale(percent, width, height);
        }
        if (percent == scale_ || capturing())
            return;
        // The window size is in pixels. The number of pixels for one unit
        // comes from the current size, because the window can be on a
        // display with another scale than the one it opened on.
        const double pixels =
            static_cast<double>(getWidth()) / (model::kWidth * scale_ / 100.0);
        scale_ = percent;
        const double factor = pixels * percent / 100.0;
        setSize(static_cast<uint>(model::kWidth * factor + 0.5),
                static_cast<uint>(model::kHeight * factor + 0.5));
        repaint();
    }

    bool hover(const Target target, const int a = -1, const int b = -1) const {
        return hovered_ == Hit{target, a, b};
    }

    // ---- Drawing ----

    void drawSelector(const Rect& box, const char* const caption,
                      const Rect& previous, const Rect& next,
                      const char* const value, const bool hoverPrevious,
                      const bool hoverNext, const bool open) {
        fillRect(box, 4.0f, kWell);
        outlineRect(box, 4.0f, kRule);
        boldLabel(box.x + 10.0f, box.centreY() + 0.5f, caption, 10.0f, kSlate,
                  ALIGN_LEFT | ALIGN_MIDDLE, 1.0f);
        boldLabel(previous.centreX(), previous.centreY(), "\xe2\x80\xb9", 15.0f,
                  hoverPrevious ? kNavy : kSlate);
        boldLabel(next.centreX(), next.centreY(), "\xe2\x80\xba", 15.0f,
                  hoverNext ? kNavy : kSlate);
        const float centre = (previous.right() + next.x) * 0.5f;
        boldLabel(centre, box.centreY() + 0.5f, value, 12.0f, kNavy);
        // A triangle after the value: a click opens the list.
        const float caret = centre + textWidth(value) * 0.5f + 9.0f;
        beginPath();
        moveTo(caret - 3.5f, box.centreY() - 1.5f);
        lineTo(caret + 3.5f, box.centreY() - 1.5f);
        lineTo(caret, box.centreY() + 3.0f);
        closePath();
        fillColor(open ? kOrange : kSlate);
        fill();
    }

    void drawMenuRow(const Rect& r, const char* const string,
                     const bool current, const bool highlighted) {
        if (current)
            fillRect(r, 2.0f, kNavy);
        else if (highlighted)
            fillRect(r, 2.0f, kKey);
        boldLabel(r.x + 8.0f, r.centreY() + 0.5f, string, 11.0f,
                  current ? kIvory : kInk, ALIGN_LEFT | ALIGN_MIDDLE, 0.2f);
    }

    // The open list. It lies over the controls below the header.
    void drawMenu() {
        if (menu_ == model::kMenuNone)
            return;
        const Rect r = menu_ == model::kMenuKit
                           ? model::kitMenuRect(kitCount())
                           : (menu_ == model::kMenuSize
                                  ? model::sizeMenuRect()
                                  : model::patternMenuRect());
        fillRect({r.x + 1.0f, r.y + 3.0f, r.width, r.height}, 4.0f,
                 alpha(kNavy, 0.18f));
        fillRect(r, 4.0f, kIvory);
        outlineRect(r, 4.0f, kSlate);
        if (menu_ == model::kMenuKit) {
            for (int kit = 0; kit < kitCount(); ++kit)
                drawMenuRow(model::kitMenuItemRect(kit),
                            kPrograms[static_cast<std::size_t>(kit)].name,
                            kit == program_, kit == menuHover_);
            return;
        }
        if (menu_ == model::kMenuSize) {
            for (std::size_t index = 0; index < model::kScales.size(); ++index) {
                char name[8]{};
                std::snprintf(name, sizeof(name), "%d %%", model::kScales[index]);
                // A size that the display cannot show is not available.
                const bool fits = scaleFits(model::kScales[index]);
                if (!fits)
                    globalAlpha(0.35f);
                drawMenuRow(model::sizeMenuItemRect(static_cast<int>(index)),
                            name, model::kScales[index] == scale_,
                            fits && static_cast<int>(index) == menuHover_);
                if (!fits)
                    globalAlpha(1.0f);
            }
            return;
        }
        const int current = currentPattern();
        for (int bank = 0; bank < kBankCount; ++bank) {
            const Rect first = model::patternMenuItemRect(bank * kPatternsPerBank);
            char title[16]{};
            std::snprintf(title, sizeof(title), "BANK %c",
                          static_cast<char>('A' + bank));
            boldLabel(first.x + 8.0f, first.y - model::kPatternMenuHeader * 0.5f,
                      title, 9.0f, kSlate, ALIGN_LEFT | ALIGN_MIDDLE, 1.0f);
        }
        for (int pattern = 0; pattern < kPatternCount; ++pattern) {
            char name[64]{};
            patternName(pattern, name, sizeof(name));
            if (!(patterns_[static_cast<std::size_t>(pattern)] ==
                  kFactoryPatterns[static_cast<std::size_t>(pattern)].pattern))
                std::strncat(name, " *", sizeof(name) - std::strlen(name) - 1);
            drawMenuRow(model::patternMenuItemRect(pattern), name,
                        pattern == current, pattern == menuHover_);
        }
    }

    void drawHeader() {
        fillRect({0.0f, 0.0f, model::kWidth, model::kHeaderHeight}, 0.0f,
                 kWell);
        fillRect({0.0f, model::kHeaderHeight - 1.0f, model::kWidth, 1.0f},
                 0.0f, kRule);
        wordmarkLabel(model::kMargin, 25.0f, "NINEOHNINE", 17.0f, kNavy,
                      ALIGN_LEFT | ALIGN_MIDDLE, 3.0f);
        wordmarkLabel(212.0f, 26.5f, "RHYTHM COMPOSER", 9.0f, kSlate,
                      ALIGN_LEFT | ALIGN_MIDDLE, 3.0f);

        const char* const kit =
            program_ >= 0 ? kPrograms[static_cast<std::size_t>(program_)].name
                          : "Custom";
        drawSelector(model::kitBox(), "KIT", model::kitPrevious(),
                     model::kitNext(), kit, hover(Target::KitPrevious),
                     hover(Target::KitNext), menu_ == model::kMenuKit);

        const int current = currentPattern();
        char slot[8]{};
        model::slotName(current, slot, sizeof(slot));
        const FactoryPattern& factory =
            kFactoryPatterns[static_cast<std::size_t>(current)];
        char name[64]{};
        std::snprintf(name, sizeof(name), "%s \xc2\xb7 %s%s", slot,
                      factory.name,
                      shownPattern() == factory.pattern ? "" : " *");
        drawSelector(model::patternBox(), "PATTERN", model::patternPrevious(),
                     model::patternNext(), name,
                     hover(Target::PatternPrevious),
                     hover(Target::PatternNext),
                     menu_ == model::kMenuPattern);

        for (int mode = 0; mode < 2; ++mode)
            drawKey(model::modeRect(mode),
                    mode == kModeAuthentic ? "AUTHENTIC" : "EXTENDED",
                    extended() == (mode == kModeExtended),
                    hover(Target::Mode, mode), 10.0f, 1.0f);
        char size[8]{};
        std::snprintf(size, sizeof(size), "%d%%", scale_);
        drawKey(model::sizeRect(), size, false, hover(Target::Size), 11.0f,
                0.0f);
    }

    void drawSection(const int section) {
        const model::Section& info =
            model::kSections[static_cast<std::size_t>(section)];
        const Rect r = model::sectionRect(section);
        outlineRect(r, 3.0f, kRule);
        // The bar with the name. Its lower corners are square.
        fillRect({r.x, r.y, r.width, model::kSectionHeader}, 3.0f, kSlate);
        fillRect({r.x, r.y + model::kSectionHeader - 4.0f, r.width, 4.0f}, 0.0f,
                 kSlate);
        boldLabel(r.x + 8.0f, r.y + model::kSectionHeader * 0.5f + 0.5f,
                  info.name, 10.0f, kIvory, ALIGN_LEFT | ALIGN_MIDDLE, 1.2f);

        if (info.voiceCount > 0) {
            bool lit = false;
#ifdef NINEOHNINE_UI_CAPTURE
            if (captureLamps_ && step_ >= 0)
                for (int voice = info.firstVoice;
                     voice < info.firstVoice + info.voiceCount; ++voice)
                    lit = lit ||
                          shownPattern().steps[static_cast<std::size_t>(voice + 1)]
                                              [static_cast<std::size_t>(step_)] !=
                              kStepOff;
#else
            const Clock::time_point now = Clock::now();
            for (int voice = info.firstVoice;
                 voice < info.firstVoice + info.voiceCount; ++voice)
                lit = lit || lampLit(static_cast<std::size_t>(voice), now);
#endif
            beginPath();
            circle(r.right() - 11.0f, r.y + model::kSectionHeader * 0.5f, 3.0f);
            fillColor(lit ? kLampOn : kLampOff);
            fill();
        }

        // The line between the hardware knobs and the extended knobs.
        bool hasExtended = false;
        for (const model::KnobDef& knob : model::kKnobs)
            hasExtended = hasExtended || (knob.section == section &&
                                          knob.row == model::kRowExtended);
        if (hasExtended)
            fillRect({r.x + 8.0f, model::kExtendedRuleY, r.width - 16.0f, 1.0f},
                     0.0f, kRule);
    }

    void drawControl(const model::KnobDef& knob) {
        drawKnobAt(static_cast<std::uint32_t>(knob.parameter), knob.label,
                   model::knobCentreX(knob), model::knobCentreY(knob),
                   model::knobRadius(knob), model::knobLabelY(knob),
                   knob.row == model::kRowExtended);
    }

    // A knob with its label. An extended knob is small, and it is dimmed
    // in the Authentic mode.
    void drawKnobAt(const std::uint32_t index, const char* const name,
                    const float cx, const float cy, const float radius,
                    const float labelY, const bool isExtended) {
        const bool dimmed = isExtended && !extended();
        const bool hovered = hover(Target::Knob, static_cast<int>(index));
        const bool active =
            drag_.active() && drag_.parameter() == static_cast<int>(index);
        KnobStyle style;
        style.extended = isExtended;
        style.active = active;
        style.highlighted = hovered;
        style.focused = focused_ == static_cast<int>(index);
        style.dimmed = dimmed;
        if (dimmed)
            globalAlpha(0.3f);
        drawKnob(cx, cy, radius, normaliseParameter(index, parameters_[index]),
                 style);
        // While the pointer is on a knob, its label shows the value.
        char value[16]{};
        const char* string = name;
        if (hovered || active) {
            model::formatValue(index, parameters_[index], value, sizeof(value));
            string = value;
        }
        boldLabel(cx, labelY, string, isExtended ? 9.0f : 10.0f,
                  isExtended ? kSlate : kInk, ALIGN_CENTER | ALIGN_MIDDLE,
                  isExtended ? 0.4f : 0.6f);
        if (dimmed)
            globalAlpha(1.0f);
    }

    void drawTransport() {
        const Rect r = model::transportRect();
        fillRect(r, 3.0f, kRaised);
        outlineRect(r, 3.0f, kRule);

        // START stays down and its lamp is on while the sequencer runs.
        // STOP is down while the button of the mouse is down on it.
        const bool runs = shared_ != nullptr
                              ? running_
                              : parameters_[kParameterRun] >= 0.5f;
        drawCreamKey(model::startRect(), "START", hover(Target::Start),
                     runs || pressed_ == Target::Start, true, runs);
        drawCreamKey(model::stopRect(), "STOP", hover(Target::Stop),
                     pressed_ == Target::Stop, false, false);

        const Rect lens = model::tempoRect();
        fillRect(lens, 3.0f, kLens);
        outlineRect(lens, 3.0f, kLensEdge);
        const bool hostSync = parameters_[kParameterHostSync] >= 0.5f;
        const float tempo =
            shared_ != nullptr && (hostSync || running_)
                ? tempo_
                : parameters_[kParameterTempo];
        char digits[8]{};
        std::snprintf(digits, sizeof(digits), "%3d",
                      static_cast<int>(tempo + 0.5f));
        wordmarkLabel(lens.centreX() + 1.5f, lens.centreY() + 1.0f, digits,
                      23.0f, kDigits, ALIGN_CENTER | ALIGN_MIDDLE, 3.0f);
        boldLabel(lens.centreX(), lens.bottom() + 9.0f,
                  hostSync ? "TEMPO \xc2\xb7 HOST" : "TEMPO", 9.0f, kSlate,
                  ALIGN_CENTER | ALIGN_MIDDLE, 1.0f);

        fillRect({286.0f, r.y + 16.0f, 1.0f, 52.0f}, 0.0f, kRule);
        fillRect({876.0f, r.y + 16.0f, 1.0f, 52.0f}, 0.0f, kRule);

        const int current = currentPattern();
        drawChip(model::bankRect(0).x, model::kTransportLabelY - 6.0f, "BANK");
        for (int bank = 0; bank < kBankCount; ++bank) {
            const char name[2] = {static_cast<char>('A' + bank), '\0'};
            drawKey(model::bankRect(bank), name,
                    current / kPatternsPerBank == bank,
                    hover(Target::Bank, bank), 12.0f, 0.0f);
        }
        drawChip(model::slotRect(0).x, model::kTransportLabelY - 6.0f,
                 "PATTERN");
        for (int slot = 0; slot < kPatternsPerBank; ++slot) {
            char name[4]{};
            std::snprintf(name, sizeof(name), "%d", slot + 1);
            const Rect key = model::slotRect(slot);
            const int pattern = current / kPatternsPerBank * kPatternsPerBank +
                                slot;
            drawKey(key, name, pattern == current, hover(Target::Slot, slot),
                    12.0f, 0.0f);
            // A red lamp marks the pattern that plays.
            if (running_ && pattern == playing_) {
                beginPath();
                circle(key.right() - 5.0f, key.y + 5.0f, 2.2f);
                fillColor(kLampOn);
                fill();
            }
        }
        drawChip(model::playModeRect(0).x, model::kTransportLabelY - 6.0f,
                 "PLAY MODE");
        const int playMode = static_cast<int>(parameters_[kParameterPlayMode]);
        for (int mode = 0; mode < 3; ++mode) {
            static constexpr const char* kNames[3] = {"LIVE", "HOST NOTE",
                                                      "CHAIN"};
            drawKey(model::playModeRect(mode), kNames[mode], mode == playMode,
                    hover(Target::PlayMode, mode));
        }
        drawKey(model::intSeqRect(),
                parameters_[kParameterIntSeq] >= 0.5f ? "INT SEQ ON"
                                                      : "INT SEQ OFF",
                parameters_[kParameterIntSeq] >= 0.5f, hover(Target::IntSeq));
        drawKey(model::hostSyncRect(), "HOST SYNC", hostSync,
                hover(Target::HostSync));
    }

    void drawGrid() {
        const Pattern& pattern = shownPattern();
        const bool playhead = running_ && playing_ == currentPattern();
        for (int step = 0; step < kStepCount; ++step) {
            char number[4]{};
            std::snprintf(number, sizeof(number), "%d", step + 1);
            const bool beyond = step >= pattern.lastStep;
            boldLabel(model::cellX(step) + model::kCellWidth * 0.5f,
                      model::kGridNumbersY, number, 10.0f,
                      playhead && step == step_
                          ? kStepAccentFill
                          : (step % 4 == 0 && !beyond ? kNavy : kSlate));
        }
        for (int lane = 0; lane < kLaneCount; ++lane) {
            const bool selected = lane == lane_;
            const Rect name = model::laneNameRect(lane);
            if (selected)
                fillRect(name, 2.0f, kNavy);
            else if (hover(Target::LaneName, lane))
                fillRect(name, 2.0f, kRaised);
            boldLabel(name.x + 7.0f, name.centreY() + 0.5f,
                      kLaneNames[static_cast<std::size_t>(lane)], 10.0f,
                      selected ? kIvory : kInk, ALIGN_LEFT | ALIGN_MIDDLE,
                      0.6f);
            if (lane != kLaneAccent) {
                const std::uint8_t mute =
                    mutes_[static_cast<std::size_t>(lane - 1)];
                drawKey(model::muteRect(lane), "M", mute == kMuteOn,
                        hover(Target::Mute, lane), 9.0f, 0.0f);
                drawKey(model::soloRect(lane), "S", mute == kMuteSolo,
                        hover(Target::Solo, lane), 9.0f, 0.0f);
            }
            for (int step = 0; step < kStepCount; ++step)
                drawCell(pattern, lane, step, playhead && step == step_);
        }
    }

    void drawCell(const Pattern& pattern, const int lane, const int step,
                  const bool playhead) {
        const Rect r = model::cellRect(lane, step);
        const std::uint8_t value =
            pattern.steps[static_cast<std::size_t>(lane)]
                         [static_cast<std::size_t>(step)];
        const bool beyond = step >= pattern.lastStep;
        Color colour = step % 4 == 0 ? kCellBeat : kCellOff;
        if (value != kStepOff)
            colour = lane == kLaneAccent
                         ? kOrange
                         : (value == kStepNormal ? kStepFill : kStepAccentFill);
        // A step after the last step does not play.
        if (beyond)
            globalAlpha(0.35f);
        fillRect(r, 2.0f, colour);
        if (value == kStepFlam) {
            // Two ivory bars mark the two hits of a flam.
            fillRect({r.centreX() - 5.0f, r.y + 4.0f, 3.0f, r.height - 8.0f},
                     1.0f, kIvory);
            fillRect({r.centreX() + 2.0f, r.y + 4.0f, 3.0f, r.height - 8.0f},
                     1.0f, kIvory);
        }
        if (beyond)
            globalAlpha(1.0f);
        if (playhead && !beyond)
            outlineRect(r, 2.0f, kNavy, 2.0f);
        else if (hover(Target::Cell, lane, step))
            outlineRect(r, 2.0f, kSlate);
    }

    void drawStepKeys() {
        const Pattern& pattern = shownPattern();
        const bool playhead = running_ && playing_ == currentPattern();
        boldLabel(model::kMargin, model::kStepKeyY + 15.0f, "STEP KEYS", 9.0f,
                  kSlate, ALIGN_LEFT | ALIGN_MIDDLE, 1.0f);
        boldLabel(model::kMargin, model::kStepKeyY + 31.0f,
                  kLaneNames[static_cast<std::size_t>(lane_)], 12.0f, kNavy,
                  ALIGN_LEFT | ALIGN_MIDDLE, 0.6f);
        for (int step = 0; step < kStepCount; ++step) {
            const Rect r = model::stepKeyRect(step);
            const std::uint8_t value =
                pattern.steps[static_cast<std::size_t>(lane_)]
                             [static_cast<std::size_t>(step)];
            const bool beyond = step >= pattern.lastStep;
            if (beyond)
                globalAlpha(0.45f);
            fillRect({r.x, r.y + 3.0f, r.width, r.height}, 3.0f, kKeyShadow);
            fillRect(r, 3.0f,
                     hover(Target::StepKey, -1, step) ? Color(216, 210, 188)
                                                      : kKey);
            const bool current = playhead && step == step_ && !beyond;
            outlineRect(r, 3.0f, current ? kNavy : kKeyShadow,
                        current ? 2.0f : 1.0f);
            // The lamp: dark for off, red for a normal step, bright red
            // with a glow for an accent or a flam.
            const Rect lamp{r.centreX() - 9.0f, r.y + 6.0f, 18.0f, 5.0f};
            if (value >= kStepAccent) {
                beginPath();
                rect(lamp.x - 6.0f, lamp.y - 6.0f, lamp.width + 12.0f,
                     lamp.height + 12.0f);
                fillPaint(boxGradient(lamp.x, lamp.y, lamp.width, lamp.height,
                                      2.0f, 7.0f, alpha(kLampOn, 0.55f),
                                      alpha(kLampOn, 0.0f)));
                fill();
            }
            fillRect(lamp, 1.0f,
                     value == kStepOff
                         ? kLedOff
                         : (value == kStepNormal ? kLedNormal : kLampOn));
            char number[4]{};
            std::snprintf(number, sizeof(number), "%d", step + 1);
            boldLabel(r.centreX(), r.bottom() - 13.0f, number, 11.0f, kInk);
            if (beyond)
                globalAlpha(1.0f);
        }
        boldLabel(model::kMargin, model::legendRect(kLaneBassDrum).centreY(),
                  "INSTRUMENT", 9.0f, kSlate, ALIGN_LEFT | ALIGN_MIDDLE, 1.0f);
        for (int lane = kLaneBassDrum; lane < kLaneCount; ++lane) {
            const Rect r = model::legendRect(lane);
            const bool selected = lane == lane_;
            if (selected)
                fillRect(r, 2.0f, kNavy);
            else if (hover(Target::Legend, lane))
                fillRect(r, 2.0f, kRaised);
            outlineRect(r, 2.0f, selected ? kNavy : kSlate);
            boldLabel(r.centreX(), r.centreY() + 0.5f,
                      model::kLegendNames[static_cast<std::size_t>(lane)], 9.0f,
                      selected ? kIvory : kInk, ALIGN_CENTER | ALIGN_MIDDLE,
                      0.8f);
        }
    }

    void drawPatternPanel() {
        const Pattern& pattern = shownPattern();
        const Rect r = model::panelRect();
        fillRect(r, 3.0f, kRaised);
        outlineRect(r, 3.0f, kRule);

        for (int tab = 0; tab < model::kPanelTabCount; ++tab)
            drawKey(model::panelTabRect(tab),
                    model::kPanelTabNames[static_cast<std::size_t>(tab)],
                    panelTab_ == tab, hover(Target::PanelTab, tab), 10.0f,
                    0.8f);
        if (panelTab_ == model::kPanelEffects) {
            drawEffectsPage();
            return;
        }

        drawChip(model::kPanelX, model::kScaleChipY, "SCALE");
        for (int scale = 0; scale < kScaleCount; ++scale)
            drawKey(model::scaleRect(scale),
                    kScaleNames[static_cast<std::size_t>(scale)],
                    pattern.scale == scale, hover(Target::Scale, scale), 10.0f,
                    0.0f);

        drawChip(model::kPanelX, model::kShuffleChipY, "SHUFFLE");
        for (int shuffle = 0; shuffle <= kShuffleMaximum; ++shuffle) {
            char number[4]{};
            std::snprintf(number, sizeof(number), "%d", shuffle);
            drawKey(model::shuffleRect(shuffle), number,
                    pattern.shuffle == shuffle,
                    hover(Target::Shuffle, shuffle), 11.0f, 0.0f);
        }
        char hint[64]{};
        if (pattern.scale == kScale16th)
            std::snprintf(hint, sizeof(hint), "Swing %d %%",
                          model::swingPercent(pattern.shuffle));
        else if (pattern.scale == kScale32nd)
            std::snprintf(hint, sizeof(hint), "Off-beat steps late by %d/48",
                          pattern.shuffle / 2);
        else
            std::snprintf(hint, sizeof(hint), "No shuffle at a triplet scale");
        label(model::kPanelX, model::kShuffleHintY, hint, 10.0f, kSlate,
              ALIGN_LEFT | ALIGN_MIDDLE);

        drawChip(model::lastStepRect().x, model::kLastStepChipY, "LAST STEP");
        char number[8]{};
        std::snprintf(number, sizeof(number), "%d", pattern.lastStep);
        drawValueBox(model::lastStepRect(), number, hover(Target::LastStep));
        drawChip(model::flamRect().x, model::kLastStepChipY, "FLAM");
        if (pattern.flam == 0)
            std::snprintf(number, sizeof(number), "Off");
        else
            std::snprintf(number, sizeof(number), "%d ms",
                          20 + 4 * (pattern.flam - 1));
        drawValueBox(model::flamRect(), number, hover(Target::Flam));

        fillRect({model::kPanelX, model::kEditRuleY, model::kPanelWidth, 1.0f},
                 0.0f, kRule);
        drawChip(model::kPanelX, model::kEditChipY, "EDIT");
        for (int button = 0; button < model::kEditCount; ++button) {
            const bool unavailable =
                button == model::kEditPaste && !clipboardValid_;
            if (unavailable)
                globalAlpha(0.45f);
            drawKey(model::editRect(button),
                    model::kEditNames[static_cast<std::size_t>(button)], false,
                    !unavailable && hover(Target::Edit, button), 10.0f, 0.4f);
            if (unavailable)
                globalAlpha(1.0f);
        }
        label(model::kPanelX, model::kEditHintY,
              "Applies to the selected instrument.", 10.0f, kSlate,
              ALIGN_LEFT | ALIGN_MIDDLE);
        label(model::kPanelX, model::kEditHintY + 13.0f,
              "Right-click a step for a flam.", 10.0f, kSlate,
              ALIGN_LEFT | ALIGN_MIDDLE);

        // The two MIDI controls need the system side of ui/FileDrag.hpp.
        if (!model::kFileDragAvailable)
            globalAlpha(0.45f);
        drawKey(model::exportRect(), "EXPORT MIDI", false,
                model::kFileDragAvailable && hover(Target::ExportMidi), 10.0f,
                0.4f);
        drawKey(model::dragRect(), "DRAG MIDI", false,
                model::kFileDragAvailable && hover(Target::DragMidi), 10.0f,
                0.4f);
        if (!model::kFileDragAvailable)
            globalAlpha(1.0f);
        drawKey(model::restoreRect(), "RESTORE FACTORY PATTERN", false,
                hover(Target::Restore), 10.0f, 0.8f);
    }

    // The effects and the output routing. The effects are extended
    // controls: dimmed in the Authentic mode.
    void drawEffectsPage() {
        const bool dimmed = !extended();
        drawChip(model::kPanelX, model::kDuckChipY, "DUCK");
        drawChip(model::kMasterChipX, model::kDuckChipY, "MASTER");
        fillRect({model::kPanelX, model::kDelayRuleY, model::kPanelWidth, 1.0f},
                 0.0f, kRule);
        drawChip(model::kPanelX, model::kDelayChipY, "DELAY");
        for (const model::PanelKnob& knob : model::kPanelKnobs)
            drawKnobAt(static_cast<std::uint32_t>(knob.parameter), knob.label,
                       knob.x, knob.y, model::kPanelKnobRadius,
                       model::panelKnobLabelY(knob), true);

        const int time = static_cast<int>(parameters_[kParameterDelayTime]);
        if (dimmed)
            globalAlpha(0.3f);
        for (int index = 0; index < model::kDelayTimeCount; ++index)
            drawKey(model::delayTimeRect(index),
                    kDelayTimeNames[static_cast<std::size_t>(index)],
                    time == index, hover(Target::DelayTime, index), 10.0f,
                    0.0f);
        if (dimmed)
            globalAlpha(1.0f);

        fillRect(
            {model::kPanelX, model::kOutputsRuleY, model::kPanelWidth, 1.0f},
            0.0f, kRule);
        drawChip(model::kPanelX, model::kOutputsChipY, "OUTPUTS");
        const int outputs =
            kVoiceOutputs ? static_cast<int>(parameters_[kParameterOutputs])
                          : kOutputsMix;
        if (!kVoiceOutputs)
            globalAlpha(0.45f);
        static constexpr const char* names[2] = {"MIX", "SEPARATE"};
        for (int index = 0; index < 2; ++index)
            drawKey(model::outputsRect(index), names[index], outputs == index,
                    kVoiceOutputs && hover(Target::Outputs, index), 10.0f,
                    0.8f);
        if (!kVoiceOutputs)
            globalAlpha(1.0f);
        const char* first = "Mix: all voices on the stereo output.";
        const char* second = "";
        if (!kVoiceOutputs) {
            first = "This format has the stereo output";
            second = "only. Use VST3, CLAP or LV2.";
        } else if (outputs == kOutputsSeparate) {
            first = "One output for each voice. The";
            second = "stereo output carries the delay.";
        }
        label(model::kPanelX, model::kOutputsHintY, first, 10.0f, kSlate,
              ALIGN_LEFT | ALIGN_MIDDLE);
        label(model::kPanelX, model::kOutputsHintY + 13.0f, second, 10.0f,
              kSlate, ALIGN_LEFT | ALIGN_MIDDLE);
    }

    // A build with NINEOHNINE_STEREO_ONLY has no voice outputs. The
    // screenshot build shows the editor of the formats that have them.
#if defined(NINEOHNINE_STEREO_ONLY) && !defined(NINEOHNINE_UI_CAPTURE)
    static constexpr bool kVoiceOutputs = false;
#else
    static constexpr bool kVoiceOutputs = true;
#endif

    std::array<float, kParameterCount> parameters_{};
    std::array<Pattern, kPatternCount> patterns_{};
    std::array<std::uint8_t, kVoiceCount> mutes_{};
    SharedState* shared_ = nullptr;

    // What the processor does, as the editor last read it.
    bool running_ = false;
    int step_ = -1;
    int playing_ = 0;
    float tempo_ = 120.0f;
    std::array<std::uint32_t, kVoiceCount> hits_{};
    std::array<Clock::time_point, kVoiceCount> lamps_{};
    std::array<bool, kVoiceCount> lampWasLit_{};
    Clock::time_point lastEdit_{};
#ifdef NINEOHNINE_UI_CAPTURE
    bool captureLamps_ = false;
#endif

    // The state of the editor itself.
    int lane_ = kLaneBassDrum;
    int program_ = 0;
    int scale_ = 100;
    int focused_ = -1;
    Hit hovered_{};
    Hit lastClick_{};
    uint lastClickTime_ = 0;
    VerticalDrag drag_;
    ScrollAccumulator scroll_;
    Target pressed_ = Target::None;
    model::Cursor cursor_ = model::Cursor::Arrow;
    int menu_ = model::kMenuNone;
    int menuHover_ = -1;
    int panelTab_ = model::kPanelPattern;
    int paintLane_ = -1;
    std::uint8_t paintValue_ = kStepOff;
    std::array<std::uint8_t, kStepCount> clipboard_{};
    bool clipboardValid_ = false;
    std::uint32_t random_ = 0x909u;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NineOhNineUI)
};

UI* createUI() { return new NineOhNineUI(); }

END_NAMESPACE_DISTRHO
