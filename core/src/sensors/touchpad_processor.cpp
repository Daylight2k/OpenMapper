#include "openmapper/sensors/touchpad_processor.hpp"

#include <algorithm>
#include <cmath>

namespace openmapper::sensors {

TouchpadOutput TouchpadProcessor::update(const TouchPoint& pt, const TouchpadConfig& cfg) noexcept {
    TouchpadOutput out{};
    if (cfg.output_mode == TouchpadOutputMode::None) {
        was_active_ = false;
        return out;
    }

    if (!pt.active) {
        was_active_ = false;
        swipe_fired_ = false;
        frac_x_ = 0.0f;
        frac_y_ = 0.0f;
        return out;
    }

    const float x = std::clamp(pt.x, 0.0f, 1.0f);
    const float y = std::clamp(pt.y, 0.0f, 1.0f);
    out.touching = true;

    // Classify active zone
    if (cfg.split_four_zones) {
        if (y < 0.5f) out.active_zone = (x < 0.5f) ? TouchpadZone::TopLeft : TouchpadZone::TopRight;
        else          out.active_zone = (x < 0.5f) ? TouchpadZone::BottomLeft : TouchpadZone::BottomRight;
    } else {
        out.active_zone = (x < 0.5f) ? TouchpadZone::Left : TouchpadZone::Right;
    }

    const bool new_contact = !was_active_ || (pt.contact_id != prev_contact_id_);
    if (new_contact) {
        was_active_ = true;
        prev_contact_id_ = pt.contact_id;
        start_x_ = x;
        start_y_ = y;
        prev_x_ = x;
        prev_y_ = y;
        swipe_fired_ = false;
        frac_x_ = 0.0f;
        frac_y_ = 0.0f;
    } else {
        // Trackpad relative mouse movement
        if (cfg.output_mode == TouchpadOutputMode::Mouse) {
            frac_x_ += (x - prev_x_) * cfg.mouse_sensitivity;
            frac_y_ += (y - prev_y_) * cfg.mouse_sensitivity;
            out.mouse_dx = static_cast<int32_t>(std::trunc(frac_x_));
            out.mouse_dy = static_cast<int32_t>(std::trunc(frac_y_));
            frac_x_ -= static_cast<float>(out.mouse_dx);
            frac_y_ -= static_cast<float>(out.mouse_dy);
        }

        // Swipe gesture detection (fires once per contact)
        if (!swipe_fired_) {
            const float total_dx = x - start_x_;
            const float total_dy = y - start_y_;
            const float thresh = std::clamp(cfg.swipe_threshold, 0.08f, 0.80f);
            if (std::abs(total_dx) >= thresh || std::abs(total_dy) >= thresh) {
                if (std::abs(total_dx) >= std::abs(total_dy)) {
                    out.swipe = (total_dx > 0.0f) ? TouchpadSwipe::Right : TouchpadSwipe::Left;
                } else {
                    out.swipe = (total_dy > 0.0f) ? TouchpadSwipe::Down : TouchpadSwipe::Up;
                }
                swipe_fired_ = true;
            }
        }

        prev_x_ = x;
        prev_y_ = y;
    }

    if (cfg.output_mode == TouchpadOutputMode::VirtualRightStick) {
        out.stick.x = std::clamp((x - 0.5f) * 2.0f, -1.0f, 1.0f);
        out.stick.y = std::clamp((0.5f - y) * 2.0f, -1.0f, 1.0f);
    }

    return out;
}

void TouchpadProcessor::reset() noexcept {
    was_active_ = false;
    prev_contact_id_ = 0;
    start_x_ = 0.0f;
    start_y_ = 0.0f;
    prev_x_ = 0.0f;
    prev_y_ = 0.0f;
    frac_x_ = 0.0f;
    frac_y_ = 0.0f;
    swipe_fired_ = false;
}

} // namespace openmapper::sensors
