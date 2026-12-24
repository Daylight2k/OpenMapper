#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace openmapper {

enum class ControllerFamily : uint8_t {
    Unknown = 0,
    Xbox,
    DualShock4,
    DualSense,
    SwitchPro,
    GenericHid
};

enum class ConnectionMode : uint8_t {
    Unknown = 0,
    Usb,
    Bluetooth,
    WirelessDongle,
    VirtualTest
};

// Canonical normalized button identifiers (bitmask-compatible).
enum class ButtonId : uint32_t {
    None        = 0,
    BtnSouth    = 1u << 0,  // Xbox A / PS Cross / Switch B
    BtnEast     = 1u << 1,  // Xbox B / PS Circle / Switch A
    BtnWest     = 1u << 2,  // Xbox X / PS Square / Switch Y
    BtnNorth    = 1u << 3,  // Xbox Y / PS Triangle / Switch X
    BtnLb       = 1u << 4,  // L1 / LB
    BtnRb       = 1u << 5,  // R1 / RB
    BtnSelect   = 1u << 6,  // View / Share / Create / Minus
    BtnStart    = 1u << 7,  // Menu / Options / Plus
    BtnGuide    = 1u << 8,  // Xbox / PS / Home
    BtnL3       = 1u << 9,  // Left Stick Click
    BtnR3       = 1u << 10, // Right Stick Click
    DpadUp      = 1u << 11,
    DpadDown    = 1u << 12,
    DpadLeft    = 1u << 13,
    DpadRight   = 1u << 14,
    BtnTouchpad = 1u << 15, // PS Touchpad Click
    BtnCapture  = 1u << 16, // Switch Capture / DualSense Mute
    BtnLt       = 1u << 17, // Digital LT threshold view
    BtnRt       = 1u << 18, // Digital RT threshold view
};

using ButtonMask = uint32_t;

inline constexpr ButtonMask toMask(ButtonId id) noexcept {
    return static_cast<ButtonMask>(id);
}

inline constexpr bool hasButton(ButtonMask mask, ButtonId id) noexcept {
    return (mask & toMask(id)) != 0;
}

std::string_view toString(ControllerFamily family) noexcept;
std::string_view toString(ConnectionMode mode) noexcept;
std::string_view toString(ButtonId id) noexcept;
std::optional<ButtonId> buttonIdFromString(std::string_view name) noexcept;
ControllerFamily controllerFamilyFromString(std::string_view name) noexcept;

struct StickState {
    // Normalized [-1.0, 1.0]. Convention: +X is right, +Y is up.
    float x = 0.0f;
    float y = 0.0f;
};

struct GyroState {
    // Degrees per second (device-reported, normalized orientation).
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;
};

struct AccelerometerState {
    // Gravity units (g).
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct TouchPoint {
    bool active = false;
    uint8_t contact_id = 0;
    float x = 0.0f; // Normalized [0.0, 1.0], left to right
    float y = 0.0f; // Normalized [0.0, 1.0], top to bottom
};

struct ControllerState {
    ButtonMask buttons = 0;
    StickState left_stick{};
    StickState right_stick{};
    float left_trigger = 0.0f;   // [0.0, 1.0]
    float right_trigger = 0.0f;  // [0.0, 1.0]
    std::optional<GyroState> gyro;
    std::optional<AccelerometerState> accelerometer;
    std::optional<TouchPoint> touchpad;
    uint64_t timestamp_ns = 0;   // Monotonic steady_clock nanoseconds
};

struct DeviceCapabilities {
    uint8_t stick_count = 2;
    uint8_t trigger_count = 2;
    bool analog_triggers = true;
    bool has_dpad = true;
    bool has_gyro = false;
    bool has_accelerometer = false;
    bool has_touchpad = false;
    bool has_rumble = false;
    bool has_led = false;
    bool has_battery = false;
    bool has_adaptive_triggers = false;
    uint8_t extra_button_count = 0;
};

struct DeviceInfo {
    std::string id;              // Stable runtime identifier (e.g. "xinput:0" or "hid:054c:0ce6:...")
    std::string name;
    ControllerFamily family = ControllerFamily::Unknown;
    ConnectionMode connection_mode = ConnectionMode::Unknown;
    uint16_t vendor_id = 0;
    uint16_t product_id = 0;
    std::string serial_number;
    std::string backend;         // "XInput", "WindowsHID"
    bool connected = false;
    bool is_virtual = false;
    std::optional<uint8_t> battery_percent; // 0..100 when hardware reports it
    DeviceCapabilities capabilities{};
};

struct EngineMetrics {
    double report_rate_hz = 0.0;
    double avg_processing_us = 0.0;
    double p95_processing_us = 0.0;
    double p99_processing_us = 0.0;
    double max_processing_us = 0.0;
    uint64_t total_cycles = 0;
    uint64_t missed_cycles = 0;
    uint64_t disconnect_recoveries = 0;
};

struct EngineStatus {
    bool running = false;
    bool remapping_enabled = true;
    bool live_preview_enabled = false;
    std::string active_profile_id;
    std::string active_profile_name;
    std::string active_layer_id;
    std::string selected_device_id;
    std::string virtual_backend_name;
    bool virtual_backend_available = false;
    std::string virtual_backend_status;
    uint32_t connected_device_count = 0;
    EngineMetrics metrics{};
};

} // namespace openmapper
