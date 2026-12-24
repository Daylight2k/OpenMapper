#pragma once

#include "openmapper/domain/types.hpp"

#include <cstdint>

namespace openmapper::sensors {

enum class TouchpadOutputMode : uint8_t {
    None = 0,
    Mouse,
    VirtualRightStick,
    MultiZone
};

enum class TouchpadSwipe : uint8_t {
    None = 0,
    Up,
    Down,
    Left,
    Right
};

enum class TouchpadZone : uint8_t {
    None = 0,
    Left,
    Right,
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight
};

struct TouchpadConfig {
    TouchpadOutputMode output_mode = TouchpadOutputMode::None;
    float mouse_sensitivity = 180.0f; // Mouse counts per full touchpad width
    float swipe_threshold = 0.25f;    // Normalized distance [0..1] to trigger swipe
    bool split_four_zones = false;    // False = Left/Right halves; True = 4 quadrants
};

struct TouchpadOutput {
    int32_t mouse_dx = 0;
    int32_t mouse_dy = 0;
    StickState stick{};
    TouchpadZone active_zone = TouchpadZone::None;
    TouchpadSwipe swipe = TouchpadSwipe::None;
    bool touching = false;
};

// Zero-allocation touchpad processor: mouse trackpad, stick, multi-zone, and swipe gestures.
class TouchpadProcessor {
public:
    TouchpadOutput update(const TouchPoint& pt, const TouchpadConfig& cfg) noexcept;
    void reset() noexcept;

private:
    bool was_active_ = false;
    uint8_t prev_contact_id_ = 0;
    float start_x_ = 0.0f;
    float start_y_ = 0.0f;
    float prev_x_ = 0.0f;
    float prev_y_ = 0.0f;
    float frac_x_ = 0.0f;
    float frac_y_ = 0.0f;
    bool swipe_fired_ = false;
};

} // namespace openmapper::sensors
