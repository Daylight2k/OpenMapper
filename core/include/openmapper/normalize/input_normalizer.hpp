#pragma once

#include "openmapper/domain/result.hpp"
#include "openmapper/domain/types.hpp"

#include <cstdint>
#include <span>

namespace openmapper::normalize {

// Raw XInput gamepad payload (decoupled from Windows.h so unit tests can construct directly).
struct RawXInputGamepad {
    uint16_t buttons = 0;
    uint8_t left_trigger = 0;
    uint8_t right_trigger = 0;
    int16_t thumb_lx = 0;
    int16_t thumb_ly = 0;
    int16_t thumb_rx = 0;
    int16_t thumb_ry = 0;
};

// Pure normalization functions (hot-loop safe, zero allocations).
ControllerState normalizeXInput(const RawXInputGamepad& raw, uint64_t timestamp_ns) noexcept;

// DualSense USB report (Report ID 0x01, >= 64 bytes).
Result<ControllerState> normalizeDualSenseUsb(std::span<const uint8_t> report, uint64_t timestamp_ns) noexcept;

// DualSense Bluetooth report (Report ID 0x31, >= 78 bytes).
Result<ControllerState> normalizeDualSenseBt(std::span<const uint8_t> report, uint64_t timestamp_ns) noexcept;

// DualShock 4 USB report (Report ID 0x01, >= 64 bytes).
Result<ControllerState> normalizeDualShock4Usb(std::span<const uint8_t> report, uint64_t timestamp_ns) noexcept;

} // namespace openmapper::normalize
