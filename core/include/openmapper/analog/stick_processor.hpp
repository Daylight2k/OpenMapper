#pragma once

#include "openmapper/domain/types.hpp"

#include <cstdint>

namespace openmapper::analog {

enum class ResponseCurveType : uint8_t {
    Linear = 0,
    Aggressive,
    Smooth,
    CustomBezier
};

struct StickConfig {
    float inner_deadzone = 0.08f; // [0.0, 0.9]
    float outer_deadzone = 0.98f; // [inner + 0.05, 1.0]
    float sensitivity_x = 1.0f;
    float sensitivity_y = 1.0f;
    bool invert_x = false;
    bool invert_y = false;
    bool swap_axes = false;
    ResponseCurveType curve_type = ResponseCurveType::Linear;
    // Cubic Bezier control points for CustomBezier (p0=(0,0), p3=(1,1))
    float bezier_x1 = 0.25f;
    float bezier_y1 = 0.25f;
    float bezier_x2 = 0.75f;
    float bezier_y2 = 0.75f;
};

struct TriggerConfig {
    float inner_deadzone = 0.05f;
    float outer_deadzone = 0.98f;
    float digital_threshold = 0.50f;
};

// Pure deterministic analog processing functions.
float evaluateCurve(float t, const StickConfig& cfg) noexcept;
StickState processStick(const StickState& raw, const StickConfig& cfg) noexcept;
float processTrigger(float raw, const TriggerConfig& cfg) noexcept;
bool isTriggerPressed(float processed, const TriggerConfig& cfg) noexcept;

} // namespace openmapper::analog
