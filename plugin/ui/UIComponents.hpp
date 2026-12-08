#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#ifdef NINEOHNINE_UI_CAPTURE
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#ifdef __APPLE__
#include <OpenGL/gl.h>
#else
#define GL_GLEXT_PROTOTYPES 1
#include <GL/gl.h>
#include <GL/glext.h>
#endif
#endif

#include "DistrhoUI.hpp"
#ifdef NINEOHNINE_UI_CAPTURE
#include "Application.hpp"
#endif
#include "NineOhNineUIResources.hpp"
#include "UIInteraction.hpp"

namespace nineohnine::ui::shared {

using Color = DGL_NAMESPACE::Color;

inline constexpr float kPi = 3.14159265358979323846f;
// A knob turns through 270 degrees. The gap is at the bottom.
inline constexpr float kArcStart = 0.75f * kPi;
inline constexpr float kArcRange = 1.5f * kPi;

inline Color alpha(const Color& color, const float value) noexcept {
    Color result = color;
    result.alpha = value;
    return result;
}

// The look of the editor: the panel of the hardware. The colours come from
// a photograph of a unit. A light grey panel carries slate bars with the
// names of the sections, navy knobs with an orange pointer, beige keys, and
// a red display. Orange marks the names of control groups, as the orange
// legend bars of the hardware do.
inline const Color kPanel(227, 227, 219);     // window and voice sections
inline const Color kRaised(233, 233, 226);    // transport and pattern panel
inline const Color kWell(239, 238, 232);      // header, selectors, value boxes
inline const Color kRule(196, 196, 186);      // outlines and dividers
inline const Color kSlate(87, 102, 126);      // header bars, hints
inline const Color kInk(58, 66, 87);          // labels, ticks, key text
inline const Color kNavy(42, 53, 85);         // knob caps, selected controls
inline const Color kNavyEdge(28, 36, 64);     // edge of a knob cap
inline const Color kFlatCap(94, 104, 127);    // extended knobs
inline const Color kOrange(245, 130, 32);     // pointers, group names
inline const Color kChipText(27, 29, 34);     // text on orange and cream
inline const Color kKey(206, 199, 175);       // step keys and idle buttons
inline const Color kKeyEdge(169, 163, 140);   // border of a beige key
inline const Color kKeyShadow(142, 137, 115); // lower edge of a raised key
inline const Color kCream(240, 235, 207);     // start and stop keys
inline const Color kIvory(243, 241, 230);     // text on slate and navy
inline const Color kCellOff(208, 208, 199);   // empty step
inline const Color kCellBeat(189, 189, 179);  // empty step on a beat
inline const Color kStepFill(224, 138, 124);      // normal step
inline const Color kStepAccentFill(200, 40, 28);  // accented step
inline const Color kLens(58, 3, 6);           // tempo display
inline const Color kLensEdge(144, 2, 8);      // border of the display
inline const Color kDigits(255, 74, 61);      // digits of the display
inline const Color kLampOff(122, 42, 34);     // lamp of a section, dark
inline const Color kLampOn(255, 42, 26);      // lamp of a section, lit
inline const Color kLedOff(90, 26, 20);       // lamp of a step key, dark
inline const Color kLedNormal(217, 74, 58);   // lamp of a step key, normal step

struct KnobStyle {
    bool extended = false;    // a flat cap without ticks
    bool active = false;      // the pointer drags this knob
    bool highlighted = false; // hover
    bool focused = false;     // keyboard focus
    bool dimmed = false;      // the control has no effect now
};

class Canvas : public DISTRHO_NAMESPACE::UI {
protected:
    Canvas(const uint width, const uint height, const float logicalWidth,
           const float logicalHeight)
        : UI(width, height), logicalWidth_(logicalWidth),
          logicalHeight_(logicalHeight) {
        loadSharedResources();
        // Text uses Inter, Regular and Bold. The product name and the
        // tempo digits use Michroma. Both have the SIL Open Font License
        // (assets/ui/ui-font-OFL.txt, assets/ui/wordmark-font-OFL.txt).
        createFontFromMemory("regular", NineOhNineUIResources::ui_regularData,
                             NineOhNineUIResources::ui_regularDataSize, false);
        createFontFromMemory("bold", NineOhNineUIResources::ui_boldData,
                             NineOhNineUIResources::ui_boldDataSize, false);
        createFontFromMemory("wordmark", NineOhNineUIResources::wordmarkData,
                             NineOhNineUIResources::wordmarkDataSize, false);
    }

    void beginLogicalFrame() {
        // NanoVG fills a path that has several parts with the stencil
        // buffer and expects it to be zero. After the window moves to a
        // display with another scale, the buffer is new and holds other
        // values. The first frame then fills the whole bounding box of such
        // a path. Clear the buffer for each frame.
        glStencilMask(0xffffffffu);
        glClearStencil(0);
        glClear(GL_STENCIL_BUFFER_BIT);
        save();
        scale(static_cast<float>(getWidth()) / logicalWidth_,
              static_cast<float>(getHeight()) / logicalHeight_);
        fontFace("regular");
    }

    void endLogicalFrame() { restore(); }

    double logicalX(const double x) const noexcept {
        return logicalCoordinate(x, logicalWidth_,
                                 static_cast<double>(getWidth()));
    }

    double logicalY(const double y) const noexcept {
        return logicalCoordinate(y, logicalHeight_,
                                 static_cast<double>(getHeight()));
    }

    // True only in the screenshot build while it writes images. Pointer
    // motion and animation must not change a scripted image.
    bool capturing() const noexcept {
#ifdef NINEOHNINE_UI_CAPTURE
        return captureDirectory_ != nullptr;
#else
        return false;
#endif
    }

    void roundedPath(const Rect& r, const float radius) {
        beginPath();
        roundedRect(r.x, r.y, r.width, r.height, radius);
    }

    void fillRect(const Rect& r, const float radius, const Color& color) {
        roundedPath(r, radius);
        fillColor(color);
        fill();
    }

    // A line of one pixel inside the edge of `r`.
    void outlineRect(const Rect& r, const float radius, const Color& color,
                     const float width = 1.0f) {
        const float inset = width * 0.5f;
        beginPath();
        roundedRect(r.x + inset, r.y + inset, r.width - width,
                    r.height - width, radius);
        strokeWidth(width);
        strokeColor(color);
        stroke();
    }

    // One line of text in the regular face.
    void label(const float x, const float y, const char* const string,
               const float size, const Color& color,
               const int align = ALIGN_CENTER | ALIGN_MIDDLE) {
        fontSize(size);
        textAlign(align);
        fillColor(color);
        text(x, y, string, nullptr);
    }

    // One line of text in the bold face. `spacing` is the space between the
    // letters.
    void boldLabel(const float x, const float y, const char* const string,
                   const float size, const Color& color,
                   const int align = ALIGN_CENTER | ALIGN_MIDDLE,
                   const float spacing = 0.0f) {
        fontFace("bold");
        textLetterSpacing(spacing);
        label(x, y, string, size, color, align);
        textLetterSpacing(0.0f);
        fontFace("regular");
    }

    // One line of text in the face of the product name.
    void wordmarkLabel(const float x, const float y, const char* const string,
                       const float size, const Color& color, const int align,
                       const float spacing) {
        fontFace("wordmark");
        textLetterSpacing(spacing);
        label(x, y, string, size, color, align);
        textLetterSpacing(0.0f);
        fontFace("regular");
    }

    float textWidth(const char* const string) {
        DGL_NAMESPACE::Rectangle<float> bounds;
        return textBounds(0.0f, 0.0f, string, nullptr, bounds);
    }

    // The window background: the panel.
    void drawSurface() {
        beginPath();
        rect(0.0f, 0.0f, logicalWidth_, logicalHeight_);
        fillColor(kPanel);
        fill();
    }

    // The name of a control group: dark text on an orange bar. `x` and `y`
    // are the upper left corner. The result is the width of the bar.
    float drawChip(const float x, const float y, const char* const string) {
        fontFace("bold");
        fontSize(9.0f);
        textLetterSpacing(1.0f);
        const float width = textWidth(string) + 10.0f;
        fillRect({x, y, width, 13.0f}, 2.0f, kOrange);
        textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        fillColor(kChipText);
        text(x + 5.0f, y + 7.0f, string, nullptr);
        textLetterSpacing(0.0f);
        fontFace("regular");
        return width;
    }

    // A knob. `radius` is the radius of the ring of ticks. A hardware knob
    // has eleven ticks, a navy cap and an orange pointer. An extended knob
    // is a flat slate cap with an ivory pointer and no ticks.
    void drawKnob(const float cx, const float cy, const float radius,
                  const float value, const KnobStyle& style = {}) {
        const float angle =
            kArcStart + kArcRange * std::clamp(value, 0.0f, 1.0f);
        const float cap = style.extended ? radius : radius - 6.0f;
        if (!style.extended) {
            beginPath();
            for (int tick = 0; tick <= 10; ++tick) {
                const float a = kArcStart + kArcRange * 0.1f * tick;
                moveTo(cx + std::cos(a) * (radius - 4.5f),
                       cy + std::sin(a) * (radius - 4.5f));
                lineTo(cx + std::cos(a) * radius, cy + std::sin(a) * radius);
            }
            strokeWidth(1.2f);
            strokeColor(kInk);
            stroke();
            // The shadow below the cap.
            beginPath();
            circle(cx, cy + 1.5f, cap + 1.0f);
            fillColor(alpha(kNavy, 0.28f));
            fill();
        }
        beginPath();
        circle(cx, cy, cap);
        if (style.extended)
            fillColor(style.highlighted || style.active ? Color(108, 118, 142)
                                                        : kFlatCap);
        else
            fillColor(style.highlighted || style.active ? Color(54, 66, 102)
                                                        : kNavy);
        fill();
        beginPath();
        circle(cx, cy, cap - 0.5f);
        strokeWidth(1.0f);
        strokeColor(style.focused ? kOrange
                                  : (style.extended ? kInk : kNavyEdge));
        stroke();

        const float outer = cap - 2.0f;
        const float inner = cap - (style.extended ? 10.0f : 13.0f);
        beginPath();
        moveTo(cx + std::cos(angle) * inner, cy + std::sin(angle) * inner);
        lineTo(cx + std::cos(angle) * outer, cy + std::sin(angle) * outer);
        strokeWidth(2.0f);
        lineCap(ROUND);
        strokeColor(style.extended ? kIvory : kOrange);
        stroke();
        lineCap(BUTT);
    }

    // A key with a text. Selected: navy with ivory text. Idle: beige.
    void drawKey(const Rect& r, const char* const string, const bool selected,
                 const bool highlighted, const float textSize = 10.0f,
                 const float spacing = 0.8f) {
        fillRect(r, 3.0f,
                 selected ? kNavy
                          : (highlighted ? Color(216, 210, 188) : kKey));
        outlineRect(r, 3.0f, selected ? kNavy : kKeyEdge);
        boldLabel(r.centreX(), r.centreY() + 0.5f, string, textSize,
                  selected ? kIvory : kInk, ALIGN_CENTER | ALIGN_MIDDLE,
                  spacing);
    }

    // A raised cream key: start and stop.
    // `pressed`: the key is down, so it sits on its shadow. `lit`: the lamp
    // of the key is on. `lamp` says whether the key has a lamp at all.
    void drawCreamKey(const Rect& r, const char* const string,
                      const bool highlighted, const bool pressed,
                      const bool lamp, const bool lit) {
        const float travel = pressed ? 2.0f : 0.0f;
        const Rect face{r.x, r.y + travel, r.width, r.height};
        fillRect({r.x, r.y + 3.0f, r.width, r.height}, 3.0f, kKeyEdge);
        fillRect(face, 3.0f,
                 pressed ? Color(226, 220, 190)
                         : (highlighted ? Color(250, 247, 230) : kCream));
        outlineRect(face, 3.0f, highlighted || pressed ? kSlate : kKeyEdge);
        if (lamp) {
            const Rect led{face.centreX() - 9.0f, face.y + 7.0f, 18.0f, 5.0f};
            if (lit) {
                beginPath();
                rect(led.x - 6.0f, led.y - 6.0f, led.width + 12.0f,
                     led.height + 12.0f);
                fillPaint(boxGradient(led.x, led.y, led.width, led.height, 2.0f,
                                      7.0f, alpha(kLampOn, 0.55f),
                                      alpha(kLampOn, 0.0f)));
                fill();
            }
            fillRect(led, 1.0f, lit ? kLampOn : kLedOff);
        }
        boldLabel(face.centreX(), face.centreY() + (lamp ? 5.0f : 0.5f), string,
                  10.0f, kChipText, ALIGN_CENTER | ALIGN_MIDDLE, 1.0f);
    }

    // A box that shows a value: light, with a thin border.
    void drawValueBox(const Rect& r, const char* const string,
                      const bool highlighted) {
        fillRect(r, 3.0f, highlighted ? Color(247, 246, 241) : kWell);
        outlineRect(r, 3.0f, kKeyEdge);
        boldLabel(r.centreX(), r.centreY() + 0.5f, string, 13.0f, kNavy);
    }

    // Called from the host's UI timer. A subclass uses it for work that it
    // delayed.
    virtual void onIdle() {}

    void uiIdle() override {
        onIdle();
#ifdef NINEOHNINE_UI_CAPTURE
        captureIdle();
#endif
    }

#ifdef NINEOHNINE_UI_CAPTURE
    // Capture build only (`just screenshots`). The UI applies each state that
    // the subclass defines, draws it, and writes the framebuffer to
    // $NINEOHNINE_UI_CAPTURE_DIR/<state name>.bmp. It quits after the last one.
    virtual std::size_t captureStateCount() const { return 1; }
    virtual const char* captureStateName(std::size_t) const { return "ui"; }
    virtual void applyCaptureState(std::size_t) {}

    // Display test (`tools/display_test.sh`): NINEOHNINE_UI_MOVE holds window
    // positions as "x,y;x,y". The editor moves its window to each position
    // in turn, with a pause between the moves, and prints its size and scale factor.
    void moveIdle() {
        if (movePositions_ == nullptr || ++moveTicks_ % 150 != 0)
            return;
        int x = 0;
        int y = 0;
        int used = 0;
        if (std::sscanf(movePositions_, "%d,%d%n", &x, &y, &used) != 2) {
            movePositions_ = nullptr;
            return;
        }
        movePositions_ += used;
        if (*movePositions_ == ';')
            ++movePositions_;
        getWindow().setOffset(x, y);
        std::printf("move %d,%d\n", x, y);
        std::fflush(stdout);
        moveReport_ = 75;
    }

    void captureIdle() {
        moveIdle();
        if (moveReport_ > 0 && --moveReport_ == 0) {
            std::printf("size %ux%u scale %.2f\n", getWidth(), getHeight(),
                        getScaleFactor());
            std::fflush(stdout);
        }
        if (captureDirectory_ == nullptr)
            return;
        // Let the host window reach its final size before the first frame.
        if (++captureIdleTicks_ < 30)
            return;
        if (captureState_ >= captureStateCount()) {
            getApp().quit();
            return;
        }
        if (!captureApplied_) {
            applyCaptureState(captureState_);
            captureApplied_ = true;
            captureWritten_ = false;
            captureFrames_ = 0;
        } else if (captureWritten_) {
            ++captureState_;
            captureApplied_ = false;
            return;
        }
        repaint();
    }

private:
    void onDisplay() override {
        NanoVG::beginFrame(getWidth(), getHeight());
        onNanoDisplay();
        NanoVG::endFrame();
        if (captureApplied_ && !captureWritten_ && ++captureFrames_ >= 2)
            writeCapture();
    }

    // Draw the editor into an offscreen buffer and write that buffer. The
    // window itself can be smaller than the editor at the capture scale,
    // when the screen is too small for it. The offscreen buffer always has
    // the full size.
    void writeCapture() {
        const int width = static_cast<int>(getWidth());
        const int height = static_cast<int>(getHeight());
        const std::size_t rowBytes =
            (static_cast<std::size_t>(width) * 3U + 3U) & ~std::size_t{3};
        std::vector<unsigned char> pixels(rowBytes *
                                          static_cast<std::size_t>(height));

        GLint previousBuffer = 0;
        GLint viewport[4]{};
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousBuffer);
        glGetIntegerv(GL_VIEWPORT, viewport);
        GLuint buffer = 0;
        GLuint colour = 0;
        GLuint stencil = 0;
        glGenFramebuffers(1, &buffer);
        glBindFramebuffer(GL_FRAMEBUFFER, buffer);
        glGenTextures(1, &colour);
        glBindTexture(GL_TEXTURE_2D, colour);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA,
                     GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glBindTexture(GL_TEXTURE_2D, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                               GL_TEXTURE_2D, colour, 0);
        // NanoVG fills paths with the stencil buffer.
        glGenRenderbuffers(1, &stencil);
        glBindRenderbuffer(GL_RENDERBUFFER, stencil);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width,
                              height);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                                  GL_RENDERBUFFER, stencil);

        const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) ==
                              GL_FRAMEBUFFER_COMPLETE;
        if (complete) {
            glViewport(0, 0, width, height);
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT |
                    GL_STENCIL_BUFFER_BIT);
            NanoVG::beginFrame(getWidth(), getHeight());
            onNanoDisplay();
            NanoVG::endFrame();
            glPixelStorei(GL_PACK_ALIGNMENT, 4);
            glReadBuffer(GL_COLOR_ATTACHMENT0);
            // BMP stores BGR rows from the bottom up with 4-byte row
            // alignment. OpenGL returns the same layout, so the pixels need
            // no conversion.
            glReadPixels(0, 0, width, height, GL_BGR, GL_UNSIGNED_BYTE,
                         pixels.data());
        } else {
            std::fprintf(stderr, "capture: the offscreen buffer is not complete\n");
        }
        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previousBuffer));
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        glDeleteRenderbuffers(1, &stencil);
        glDeleteTextures(1, &colour);
        glDeleteFramebuffers(1, &buffer);
        captureWritten_ = true;
        if (!complete)
            return;

        const std::string path = std::string(captureDirectory_) + "/" +
                                 captureStateName(captureState_) + ".bmp";
        if (std::FILE* const file = std::fopen(path.c_str(), "wb")) {
            const auto size = static_cast<unsigned>(54U + pixels.size());
            const auto word = [](unsigned char* out, const unsigned value) {
                out[0] = static_cast<unsigned char>(value);
                out[1] = static_cast<unsigned char>(value >> 8);
                out[2] = static_cast<unsigned char>(value >> 16);
                out[3] = static_cast<unsigned char>(value >> 24);
            };
            unsigned char header[54] = {'B', 'M'};
            word(header + 2, size);
            word(header + 10, 54);
            word(header + 14, 40);
            word(header + 18, static_cast<unsigned>(width));
            word(header + 22, static_cast<unsigned>(height));
            header[26] = 1;
            header[28] = 24;
            word(header + 34, static_cast<unsigned>(pixels.size()));
            std::fwrite(header, 1, sizeof(header), file);
            std::fwrite(pixels.data(), 1, pixels.size(), file);
            std::fclose(file);
            std::printf("%s\n", path.c_str());
        }
    }

    const char* captureDirectory_ = std::getenv("NINEOHNINE_UI_CAPTURE_DIR");
    const char* movePositions_ = std::getenv("NINEOHNINE_UI_MOVE");
    int moveTicks_ = 0;
    int moveReport_ = 0;
    std::size_t captureState_ = 0;
    int captureIdleTicks_ = 0;
    int captureFrames_ = 0;
    bool captureApplied_ = false;
    bool captureWritten_ = false;
#endif

private:
    float logicalWidth_;
    float logicalHeight_;
};

} // namespace nineohnine::ui::shared
