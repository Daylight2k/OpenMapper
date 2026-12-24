#include "openmapper/analog/stick_processor.hpp"

#include <algorithm>
#include <cmath>

namespace openmapper::analog {

float evaluateCurve(float t, const StickConfig& cfg) noexcept {
    const float u = std::clamp(t, 0.0f, 1.0f);
    switch (cfg.curve_type) {
        case ResponseCurveType::Linear:
            return u;
        case ResponseCurveType::Aggressive:
            return std::pow(u, 0.65f);
        case ResponseCurveType::Smooth:
            return u * u * (3.0f - 2.0f * u);
        case ResponseCurveType::CustomBezier: {
            // Evaluate 1D cubic Bezier Y(u) with P0=0, P1=y1, P2=y2, P3=1
            const float inv = 1.0f - u;
            const float y = 3.0f * inv * inv * u * std::clamp(cfg.bezier_y1, 0.0f, 1.0f)
                          + 3.0f * inv * u * u * std::clamp(cfg.bezier_y2, 0.0f, 1.0f)
                          + u * u * u;
            return std::clamp(y, 0.0f, 1.0f);
        }
    }
    return u;
}

StickState processStick(const StickState& raw, const StickConfig& cfg) noexcept {
    float x = cfg.swap_axes ? raw.y : raw.x;
    float y = cfg.swap_axes ? raw.x : raw.y;

    if (cfg.invert_x) x = -x;
    if (cfg.invert_y) y = -y;

    const float mag = std::hypot(x, y);
    const float inner = std::clamp(cfg.inner_deadzone, 0.0f, 0.90f);
    const float outer = std::clamp(cfg.outer_deadzone, inner + 0.01f, 1.0f);

    if (mag <= inner || mag < 1e-6f) {
        return StickState{0.0f, 0.0f};
    }

    const float normalized_mag = std::clamp((mag - inner) / (outer - inner), 0.0f, 1.0f);
    const float curved_mag = evaluateCurve(normalized_mag, cfg);

    const float dir_x = x / mag;
    const float dir_y = y / mag;

    return StickState{
        std::clamp(dir_x * curved_mag * cfg.sensitivity_x, -1.0f, 1.0f),
        std::clamp(dir_y * curved_mag * cfg.sensitivity_y, -1.0f, 1.0f),
    };
}

float processTrigger(float raw, const TriggerConfig& cfg) noexcept {
    const float inner = std::clamp(cfg.inner_deadzone, 0.0f, 0.90f);
    const float outer = std::clamp(cfg.outer_deadzone, inner + 0.01f, 1.0f);
    if (raw <= inner) return 0.0f;
    return std::clamp((raw - inner) / (outer - inner), 0.0f, 1.0f);
}

bool isTriggerPressed(float processed, const TriggerConfig& cfg) noexcept {
    return processed >= std::clamp(cfg.digital_threshold, 0.01f, 0.99f);
}

} // namespace openmapper::analog
