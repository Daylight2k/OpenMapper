#include "openmapper/input/xinput_adapter.hpp"
#include "openmapper/normalize/input_normalizer.hpp"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <Xinput.h>

#include <algorithm>
#include <chrono>
#include <charconv>

namespace openmapper::input {

namespace {

uint64_t steadyNowNs() noexcept {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count()
    );
}

std::optional<DWORD> parseSlot(const std::string& device_id) noexcept {
    constexpr std::string_view kPrefix = "xinput:";
    if (device_id.size() <= kPrefix.size() ||
        std::string_view(device_id).substr(0, kPrefix.size()) != kPrefix) {
        return std::nullopt;
    }
    DWORD slot = 0;
    const auto* begin = device_id.data() + kPrefix.size();
    const auto* end = device_id.data() + device_id.size();
    auto [ptr, ec] = std::from_chars(begin, end, slot);
    if (ec != std::errc{} || ptr != end || slot >= XUSER_MAX_COUNT) {
        return std::nullopt;
    }
    return slot;
}

std::optional<uint8_t> readBatteryPercent(DWORD slot) noexcept {
    XINPUT_BATTERY_INFORMATION batt{};
    if (XInputGetBatteryInformation(slot, BATTERY_DEVTYPE_GAMEPAD, &batt) != ERROR_SUCCESS) {
        return std::nullopt;
    }
    if (batt.BatteryType == BATTERY_TYPE_WIRED || batt.BatteryType == BATTERY_TYPE_DISCONNECTED) {
        return std::nullopt;
    }
    switch (batt.BatteryLevel) {
        case BATTERY_LEVEL_EMPTY:  return uint8_t{10};
        case BATTERY_LEVEL_LOW:    return uint8_t{30};
        case BATTERY_LEVEL_MEDIUM: return uint8_t{65};
        case BATTERY_LEVEL_FULL:   return uint8_t{100};
        default: return std::nullopt;
    }
}

ConnectionMode detectConnectionMode(DWORD slot) noexcept {
    XINPUT_BATTERY_INFORMATION batt{};
    if (XInputGetBatteryInformation(slot, BATTERY_DEVTYPE_GAMEPAD, &batt) == ERROR_SUCCESS) {
        if (batt.BatteryType == BATTERY_TYPE_WIRED) return ConnectionMode::Usb;
        if (batt.BatteryType == BATTERY_TYPE_ALKALINE || batt.BatteryType == BATTERY_TYPE_NIMH) {
            return ConnectionMode::WirelessDongle;
        }
    }
    return ConnectionMode::Unknown;
}

} // namespace

std::vector<DeviceInfo> XInputAdapter::enumerateDevices() {
    std::vector<DeviceInfo> devices;
    for (DWORD slot = 0; slot < XUSER_MAX_COUNT; ++slot) {
        XINPUT_STATE state{};
        if (XInputGetState(slot, &state) != ERROR_SUCCESS) {
            continue;
        }

        DeviceInfo info{};
        info.id = "xinput:" + std::to_string(slot);
        info.name = "Xbox Controller (Slot " + std::to_string(slot + 1) + ")";
        info.family = ControllerFamily::Xbox;
        info.connection_mode = detectConnectionMode(slot);
        info.vendor_id = 0x045E; // Microsoft XInput compatible
        info.product_id = 0x028E;
        info.backend = "XInput";
        info.connected = true;
        info.is_virtual = false;
        info.battery_percent = readBatteryPercent(slot);

        info.capabilities.stick_count = 2;
        info.capabilities.trigger_count = 2;
        info.capabilities.analog_triggers = true;
        info.capabilities.has_dpad = true;
        info.capabilities.has_rumble = true;
        info.capabilities.has_battery = info.battery_percent.has_value();
        info.capabilities.has_gyro = false;
        info.capabilities.has_accelerometer = false;
        info.capabilities.has_touchpad = false;
        info.capabilities.has_led = false;
        info.capabilities.has_adaptive_triggers = false;

        devices.push_back(std::move(info));
    }
    return devices;
}

std::optional<ControllerState> XInputAdapter::pollDevice(const std::string& device_id) {
    const auto slot = parseSlot(device_id);
    if (!slot) return std::nullopt;

    XINPUT_STATE state{};
    if (XInputGetState(*slot, &state) != ERROR_SUCCESS) {
        return std::nullopt;
    }

    normalize::RawXInputGamepad raw{};
    raw.buttons = state.Gamepad.wButtons;
    raw.left_trigger = state.Gamepad.bLeftTrigger;
    raw.right_trigger = state.Gamepad.bRightTrigger;
    raw.thumb_lx = state.Gamepad.sThumbLX;
    raw.thumb_ly = state.Gamepad.sThumbLY;
    raw.thumb_rx = state.Gamepad.sThumbRX;
    raw.thumb_ry = state.Gamepad.sThumbRY;

    return normalize::normalizeXInput(raw, steadyNowNs());
}

Result<void> XInputAdapter::setRumble(const std::string& device_id, float left_motor, float right_motor) {
    const auto slot = parseSlot(device_id);
    if (!slot) {
        return Result<void>::err("INVALID_DEVICE", "Unknown XInput device ID: " + device_id);
    }

    XINPUT_VIBRATION vib{};
    vib.wLeftMotorSpeed = static_cast<WORD>(std::clamp(left_motor, 0.0f, 1.0f) * 65535.0f);
    vib.wRightMotorSpeed = static_cast<WORD>(std::clamp(right_motor, 0.0f, 1.0f) * 65535.0f);

    if (XInputSetState(*slot, &vib) != ERROR_SUCCESS) {
        return Result<void>::err("RUMBLE_FAILED", "XInputSetState failed for " + device_id);
    }
    return Result<void>::ok();
}

} // namespace openmapper::input
