#pragma once

#include "openmapper/domain/types.hpp"

#include <cstdint>

namespace openmapper::virtual_device {

// Canonical normalized virtual controller state (hot-loop stack value, zero allocations).
struct VirtualControllerState {
    ButtonMask buttons = 0;
    StickState left_stick{};
    StickState right_stick{};
    float left_trigger = 0.0f;   // [0.0, 1.0]
    float right_trigger = 0.0f;  // [0.0, 1.0]

    bool operator==(const VirtualControllerState&) const noexcept = default;
};

// Binary-compatible Xbox 360 (XUSB / XInput) input report payload.
struct Xbox360Report {
    uint16_t buttons = 0;
    uint8_t left_trigger = 0;
    uint8_t right_trigger = 0;
    int16_t thumb_lx = 0;
    int16_t thumb_ly = 0;
    int16_t thumb_rx = 0;
    int16_t thumb_ry = 0;

    bool operator==(const Xbox360Report&) const noexcept = default;
};

// XUSB / XInput Xbox 360 button bitmasks.
namespace x360_bits {
constexpr uint16_t kDpadUp        = 0x0001;
constexpr uint16_t kDpadDown      = 0x0002;
constexpr uint16_t kDpadLeft      = 0x0004;
constexpr uint16_t kDpadRight     = 0x0008;
constexpr uint16_t kStart         = 0x0010;
constexpr uint16_t kBack          = 0x0020;
constexpr uint16_t kLeftThumb     = 0x0040;
constexpr uint16_t kRightThumb    = 0x0080;
constexpr uint16_t kLeftShoulder  = 0x0100;
constexpr uint16_t kRightShoulder = 0x0200;
constexpr uint16_t kGuide         = 0x0400;
constexpr uint16_t kA             = 0x1000;
constexpr uint16_t kB             = 0x2000;
constexpr uint16_t kX             = 0x4000;
constexpr uint16_t kY             = 0x8000;
} // namespace x360_bits

// Pure deterministic translation from normalized virtual state to Xbox 360 binary report.
Xbox360Report translateToXbox360Report(const VirtualControllerState& state) noexcept;
Xbox360Report neutralXbox360Report() noexcept;

} // namespace openmapper::virtual_device
