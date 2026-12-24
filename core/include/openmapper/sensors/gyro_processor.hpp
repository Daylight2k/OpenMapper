#pragma once

#include "openmapper/domain/types.hpp"

#include <cstdint>

namespace openmapper::sensors {

enum class GyroOutputMode : uint8_t {
    None = 0,
    Mouse,
    VirtualRightStick,
    VirtualLeftStick
};

struct GyroConfig {
    GyroOutputMode output_mode = GyroOutputMode::None;
    ButtonId activation_button = ButtonId::None; // None = always active when output_mode != None
    bool activation_invert = false;              // True = suppress gyro while activation_button is held
    float sensitivity_x = 1.0f;
    float sensitivity_y = 1.0f;
    float deadzone_dps = 1.5f;                   // Stationary noise floor (degrees/sec)
    float smoothing = 0.20f;                     // [0.0, 0.95] EMA smoothing
    bool invert_x = false;
    bool invert_y = false;
    float counts_per_degree = 1.5f;              // Mouse counts per degree of rotation
    float max_dps_for_stick = 180.0f;            // Degrees/sec mapped to full stick deflection
};

struct GyroOutput {
    int32_t mouse_dx = 0;
    int32_t mouse_dy = 0;
    StickState stick{};
    bool active = false;
};

// Stationary gyro bias calibrator (zero-drift compensation).
class GyroCalibrator {
public:
    static constexpr uint32_t kDefaultRequiredSamples = 64;
    static constexpr float kMaxStationaryDps = 15.0f;

    // Feed a raw gyro sample; returns true once calibration completes.
    bool addSample(const GyroState& raw) noexcept;
    void reset() noexcept;

    bool isCalibrated() const noexcept { return calibrated_; }
    uint32_t sampleCount() const noexcept { return sample_count_; }
    GyroState bias() const noexcept { return bias_; }

    GyroState apply(const GyroState& raw) const noexcept;

private:
    double sum_pitch_ = 0.0;
    double sum_yaw_ = 0.0;
    double sum_roll_ = 0.0;
    uint32_t sample_count_ = 0;
    bool calibrated_ = false;
    GyroState bias_{};
};

// Deterministic zero-allocation Gyro-to-Mouse / Gyro-to-Stick processor.
class GyroProcessor {
public:
    GyroOutput update(
        const GyroState& raw_gyro,
        ButtonMask buttons,
        uint64_t timestamp_ns,
        const GyroConfig& cfg
    ) noexcept;

    GyroCalibrator& calibrator() noexcept { return calibrator_; }
    const GyroCalibrator& calibrator() const noexcept { return calibrator_; }

    void reset() noexcept;

private:
    GyroCalibrator calibrator_{};
    float smoothed_yaw_ = 0.0f;
    float smoothed_pitch_ = 0.0f;
    float frac_x_ = 0.0f;
    float frac_y_ = 0.0f;
    uint64_t prev_timestamp_ns_ = 0;
    bool initialized_ = false;
};

} // namespace openmapper::sensors
