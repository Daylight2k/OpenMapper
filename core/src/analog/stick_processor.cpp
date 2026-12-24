#include "openmapper/analog/stick_processor.hpp"

#include <algorithm>
#include <cmath>

namespace openmapper::analog {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

float wrapPi(float rad) noexcept {
    while (rad > kPi) rad -= kTwoPi;
    while (rad < -kPi) rad += kTwoPi;
    return rad;
}

} // namespace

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
    const float anti_dz = std::clamp(cfg.anti_deadzone, 0.0f, 0.50f);
    const float final_mag = std::clamp(anti_dz + (1.0f - anti_dz) * curved_mag, 0.0f, 1.0f);

    const float dir_x = x / mag;
    const float dir_y = y / mag;

    return StickState{
        std::clamp(dir_x * final_mag * cfg.sensitivity_x, -1.0f, 1.0f),
        std::clamp(dir_y * final_mag * cfg.sensitivity_y, -1.0f, 1.0f),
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

TriggerZone evaluateTriggerZone(float processed, const TriggerConfig& cfg) noexcept {
    const float soft = std::clamp(cfg.soft_pull_threshold, 0.05f, 0.90f);
    const float full = std::clamp(cfg.full_pull_threshold, soft + 0.05f, 0.99f);
    if (processed >= full) return TriggerZone::FullPull;
    if (processed >= soft) return TriggerZone::SoftPull;
    return TriggerZone::None;
}

StickState StickSmoother::update(const StickState& input, float smoothing) noexcept {
    const float alpha = std::clamp(smoothing, 0.0f, 0.95f);
    if (!initialized_ || alpha <= 0.001f) {
        prev_ = input;
        initialized_ = true;
        return input;
    }
    prev_.x = prev_.x * alpha + input.x * (1.0f - alpha);
    prev_.y = prev_.y * alpha + input.y * (1.0f - alpha);
    return prev_;
}

void StickSmoother::reset() noexcept {
    prev_ = StickState{};
    initialized_ = false;
}

int32_t FlickStickProcessor::update(
    const StickState& stick,
    uint64_t timestamp_ns,
    const FlickStickConfig& cfg
) noexcept {
    float dt_s = 0.001f;
    if (prev_timestamp_ns_ > 0 && timestamp_ns > prev_timestamp_ns_) {
        dt_s = std::clamp(static_cast<float>(timestamp_ns - prev_timestamp_ns_) * 1e-9f, 0.0001f, 0.05f);
    }
    prev_timestamp_ns_ = timestamp_ns;

    const float mag = std::hypot(stick.x, stick.y);
    const float threshold = std::clamp(cfg.engage_threshold, 0.30f, 0.95f);
    float delta_rad = 0.0f;

    if (mag >= threshold) {
        // Angle 0 = up (+Y), +PI/2 = right (+X), +-PI = down (-Y)
        const float angle = std::atan2(stick.x, stick.y);
        if (!engaged_) {
            engaged_ = true;
            prev_angle_rad_ = angle;
            pending_flick_rad_ = angle;
            flick_remaining_s_ = std::max(0.001f, cfg.flick_time_ms * 0.001f);
        } else {
            // Continuous angular spin while held past threshold
            delta_rad += wrapPi(angle - prev_angle_rad_);
            prev_angle_rad_ = angle;
        }
    } else {
        engaged_ = false;
    }

    // Drain any ongoing initial flick sweep smoothly across flick_time_ms
    if (flick_remaining_s_ > 0.0f && std::abs(pending_flick_rad_) > 1e-6f) {
        const float step_fraction = std::clamp(dt_s / flick_remaining_s_, 0.0f, 1.0f);
        const float slice = pending_flick_rad_ * step_fraction;
        delta_rad += slice;
        pending_flick_rad_ -= slice;
        flick_remaining_s_ = std::max(0.0f, flick_remaining_s_ - dt_s);
    }

    const float counts = (delta_rad / kTwoPi) * cfg.counts_per_360;
    frac_counts_ += counts;
    const int32_t dx = static_cast<int32_t>(std::trunc(frac_counts_));
    frac_counts_ -= static_cast<float>(dx);
    return dx;
}

void FlickStickProcessor::reset() noexcept {
    engaged_ = false;
    prev_angle_rad_ = 0.0f;
    pending_flick_rad_ = 0.0f;
    flick_remaining_s_ = 0.0f;
    frac_counts_ = 0.0f;
    prev_timestamp_ns_ = 0;
}

} // namespace openmapper::analog
