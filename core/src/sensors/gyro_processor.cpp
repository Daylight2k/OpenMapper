#include "openmapper/sensors/gyro_processor.hpp"

#include <algorithm>
#include <cmath>

namespace openmapper::sensors {

bool GyroCalibrator::addSample(const GyroState& raw) noexcept {
    // Reject samples with intentional movement so calibration only captures resting bias.
    if (std::abs(raw.pitch) > kMaxStationaryDps ||
        std::abs(raw.yaw) > kMaxStationaryDps ||
        std::abs(raw.roll) > kMaxStationaryDps) {
        return calibrated_;
    }

    sum_pitch_ += static_cast<double>(raw.pitch);
    sum_yaw_ += static_cast<double>(raw.yaw);
    sum_roll_ += static_cast<double>(raw.roll);
    ++sample_count_;

    if (sample_count_ >= kDefaultRequiredSamples) {
        const double inv = 1.0 / static_cast<double>(sample_count_);
        bias_.pitch = static_cast<float>(sum_pitch_ * inv);
        bias_.yaw = static_cast<float>(sum_yaw_ * inv);
        bias_.roll = static_cast<float>(sum_roll_ * inv);
        calibrated_ = true;
    }
    return calibrated_;
}

void GyroCalibrator::reset() noexcept {
    sum_pitch_ = 0.0;
    sum_yaw_ = 0.0;
    sum_roll_ = 0.0;
    sample_count_ = 0;
    calibrated_ = false;
    bias_ = GyroState{};
}

GyroState GyroCalibrator::apply(const GyroState& raw) const noexcept {
    if (!calibrated_) return raw;
    return GyroState{
        raw.pitch - bias_.pitch,
        raw.yaw - bias_.yaw,
        raw.roll - bias_.roll,
    };
}

GyroOutput GyroProcessor::update(
    const GyroState& raw_gyro,
    ButtonMask buttons,
    uint64_t timestamp_ns,
    const GyroConfig& cfg
) noexcept {
    GyroOutput out{};
    if (cfg.output_mode == GyroOutputMode::None) {
        prev_timestamp_ns_ = timestamp_ns;
        return out;
    }

    // Check activation button gate (None = always active; activation_invert = suppress while held)
    bool enabled = true;
    if (cfg.activation_button != ButtonId::None) {
        const bool btn_down = hasButton(buttons, cfg.activation_button);
        enabled = cfg.activation_invert ? !btn_down : btn_down;
    }

    if (!enabled) {
        smoothed_yaw_ = 0.0f;
        smoothed_pitch_ = 0.0f;
        frac_x_ = 0.0f;
        frac_y_ = 0.0f;
        prev_timestamp_ns_ = timestamp_ns;
        return out;
    }

    float dt_s = 0.004f; // Fallback 250Hz delta if first sample
    if (prev_timestamp_ns_ > 0 && timestamp_ns > prev_timestamp_ns_) {
        dt_s = std::clamp(static_cast<float>(timestamp_ns - prev_timestamp_ns_) * 1e-9f, 0.0001f, 0.05f);
    }
    prev_timestamp_ns_ = timestamp_ns;

    const GyroState cal = calibrator_.apply(raw_gyro);
    const float dz = std::max(0.0f, cfg.deadzone_dps);

    auto applyDz = [dz](float v) noexcept -> float {
        const float mag = std::abs(v);
        if (mag <= dz) return 0.0f;
        return std::copysign(mag - dz, v);
    };

    float yaw_dps = applyDz(cal.yaw);
    float pitch_dps = applyDz(cal.pitch);

    if (cfg.invert_x) yaw_dps = -yaw_dps;
    if (cfg.invert_y) pitch_dps = -pitch_dps;

    const float alpha = std::clamp(cfg.smoothing, 0.0f, 0.95f);
    if (!initialized_ || alpha <= 0.001f) {
        smoothed_yaw_ = yaw_dps;
        smoothed_pitch_ = pitch_dps;
        initialized_ = true;
    } else {
        smoothed_yaw_ = smoothed_yaw_ * alpha + yaw_dps * (1.0f - alpha);
        smoothed_pitch_ = smoothed_pitch_ * alpha + pitch_dps * (1.0f - alpha);
    }

    out.active = true;

    if (cfg.output_mode == GyroOutputMode::Mouse) {
        const float deg_x = smoothed_yaw_ * dt_s;
        const float deg_y = smoothed_pitch_ * dt_s;
        frac_x_ += deg_x * cfg.counts_per_degree * cfg.sensitivity_x;
        frac_y_ += -deg_y * cfg.counts_per_degree * cfg.sensitivity_y;
        out.mouse_dx = static_cast<int32_t>(std::trunc(frac_x_));
        out.mouse_dy = static_cast<int32_t>(std::trunc(frac_y_));
        frac_x_ -= static_cast<float>(out.mouse_dx);
        frac_y_ -= static_cast<float>(out.mouse_dy);
    } else {
        const float max_dps = std::max(10.0f, cfg.max_dps_for_stick);
        out.stick.x = std::clamp((smoothed_yaw_ / max_dps) * cfg.sensitivity_x, -1.0f, 1.0f);
        out.stick.y = std::clamp((smoothed_pitch_ / max_dps) * cfg.sensitivity_y, -1.0f, 1.0f);
    }

    return out;
}

void GyroProcessor::reset() noexcept {
    smoothed_yaw_ = 0.0f;
    smoothed_pitch_ = 0.0f;
    frac_x_ = 0.0f;
    frac_y_ = 0.0f;
    prev_timestamp_ns_ = 0;
    initialized_ = false;
}

} // namespace openmapper::sensors
