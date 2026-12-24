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

enum class TriggerZone : uint8_t {
    None = 0,
    SoftPull,
    FullPull
};

struct StickConfig {
    float inner_deadzone = 0.08f; // [0.0, 0.9]
    float outer_deadzone = 0.98f; // [inner + 0.05, 1.0]
    float anti_deadzone = 0.0f;   // [0.0, 0.5] lifts non-zero output above in-game deadzone
    float sensitivity_x = 1.0f;
    float sensitivity_y = 1.0f;
    float smoothing = 0.0f;       // [0.0, 0.95] EMA smoothing factor (0 = disabled)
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
    float soft_pull_threshold = 0.35f;
    float full_pull_threshold = 0.85f;
};

// Pure deterministic analog processing functions.
float evaluateCurve(float t, const StickConfig& cfg) noexcept;
StickState processStick(const StickState& raw, const StickConfig& cfg) noexcept;
float processTrigger(float raw, const TriggerConfig& cfg) noexcept;
bool isTriggerPressed(float processed, const TriggerConfig& cfg) noexcept;
TriggerZone evaluateTriggerZone(float processed, const TriggerConfig& cfg) noexcept;

// Lightweight stateful EMA stick smoother (zero allocations).
class StickSmoother {
public:
    StickState update(const StickState& input, float smoothing) noexcept;
    void reset() noexcept;

private:
    StickState prev_{};
    bool initialized_ = false;
};

// Flick Stick processor (Jibb Smart algorithm): instant flick to target azimuth + continuous spin.
struct FlickStickConfig {
    float engage_threshold = 0.75f;
    float counts_per_360 = 1600.0f; // Mouse counts for a full 360-degree turn
    float flick_time_ms = 100.0f;   // Duration to smoothly sweep the initial flick
};

class FlickStickProcessor {
public:
    // Returns horizontal mouse delta (dx) in counts for this frame.
    int32_t update(const StickState& stick, uint64_t timestamp_ns, const FlickStickConfig& cfg) noexcept;
    void reset() noexcept;
    bool isEngaged() const noexcept { return engaged_; }

private:
    bool engaged_ = false;
    float prev_angle_rad_ = 0.0f;
    float pending_flick_rad_ = 0.0f;
    float flick_remaining_s_ = 0.0f;
    float frac_counts_ = 0.0f;
    uint64_t prev_timestamp_ns_ = 0;
};

} // namespace openmapper::analog
