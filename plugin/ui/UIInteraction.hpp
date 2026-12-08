#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace nineohnine::ui::shared {

struct Rect {
    float x;
    float y;
    float width;
    float height;

    constexpr bool contains(const double px, const double py) const noexcept {
        return px >= x && px <= x + width && py >= y && py <= y + height;
    }
    constexpr float centreX() const noexcept { return x + width * 0.5f; }
    constexpr float centreY() const noexcept { return y + height * 0.5f; }
    constexpr float right() const noexcept { return x + width; }
    constexpr float bottom() const noexcept { return y + height; }
};

inline double logicalCoordinate(const double coordinate,
                                const double logicalSize,
                                const double physicalSize) noexcept {
    return physicalSize > 0.0 ? coordinate * logicalSize / physicalSize : 0.0;
}

class VerticalDrag {
public:
    bool active() const noexcept { return parameter_ >= 0; }
    int parameter() const noexcept { return parameter_; }

    void begin(const int parameter, const double y,
               const float value) noexcept {
        begin(parameter, 0.0, y, value);
    }

    void begin(const int parameter, const double x, const double y,
               const float value) noexcept {
        parameter_ = parameter;
        startX_ = x;
        startY_ = y;
        startValue_ = value;
    }

    void end() noexcept { parameter_ = -1; }

    float valueAt(const double y, const float minimum, const float maximum,
                  const double sensitivity) const noexcept {
        return valueAt(startX_, y, minimum, maximum, sensitivity);
    }

    float valueAt(const double x, const double y, const float minimum,
                  const float maximum,
                  const double sensitivity) const noexcept {
        if (!active() || !(maximum > minimum) || !(sensitivity > 0.0))
            return startValue_;
        // Upward or rightward motion increases the value.
        const double normalisedDelta =
            ((startY_ - y) + (x - startX_)) / sensitivity;
        return std::clamp(startValue_ + static_cast<float>(normalisedDelta) *
                                            (maximum - minimum),
                          minimum, maximum);
    }

private:
    int parameter_ = -1;
    double startX_ = 0.0;
    double startY_ = 0.0;
    float startValue_ = 0.0f;
};

// Converts scroll deltas to parameter steps.
//
// A trackpad sends many small deltas, for example 0.1 per event. An integer
// parameter rounds `value + 0.1` back to `value`, so adding each delta to the
// value loses all of them. This class keeps the fraction between events and
// returns only whole steps for an integer parameter.
class ScrollAccumulator {
public:
    float steps(const int parameter, const double delta,
                const bool integer) noexcept {
        if (!std::isfinite(delta))
            return 0.0f;
        if (!integer) {
            parameter_ = parameter;
            remainder_ = 0.0;
            return static_cast<float>(delta);
        }
        if (parameter != parameter_) {
            parameter_ = parameter;
            remainder_ = 0.0;
        }
        remainder_ += delta;
        const double whole = std::trunc(remainder_);
        remainder_ -= whole;
        return static_cast<float>(whole);
    }

    void reset() noexcept {
        parameter_ = -1;
        remainder_ = 0.0;
    }

private:
    int parameter_ = -1;
    double remainder_ = 0.0;
};

} // namespace nineohnine::ui::shared
