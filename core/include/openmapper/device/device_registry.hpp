#pragma once

#include "openmapper/domain/types.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace openmapper::device {

struct KnownDeviceSpec {
    uint16_t vendor_id = 0;
    uint16_t product_id = 0;
    std::string_view name;
    ControllerFamily family = ControllerFamily::Unknown;
    DeviceCapabilities capabilities{};
    bool supports_hid_rumble = false;
    bool supports_hid_led = false;
};

// Look up a known controller in the VID/PID database.
std::optional<KnownDeviceSpec> lookupKnownDevice(uint16_t vendor_id, uint16_t product_id) noexcept;

// Look up known device or synthesize a GenericHid spec for standard HID gamepads (UsagePage 0x01, Usage 0x04/0x05).
std::optional<KnownDeviceSpec> classifyHidDevice(
    uint16_t vendor_id,
    uint16_t product_id,
    uint16_t usage_page,
    uint16_t usage
) noexcept;

// Detect USB vs Bluetooth transport using Windows HID path hints and report descriptor length.
ConnectionMode detectHidTransport(
    ControllerFamily family,
    uint16_t input_report_byte_length,
    std::string_view device_path
) noexcept;

// Official Microsoft check: returns true if a Windows HID device path belongs to an XInput
// interface (contains "IG_"), so HidAdapter does not duplicate/misparsed XInput controllers.
bool isXInputHidDevicePath(std::string_view device_path) noexcept;

// Build a stable runtime device ID that differentiates multiple identical controllers.
// Prefers hardware serial number; falls back to deterministic FNV-1a hash of the device path.
std::string buildStableHidDeviceId(
    uint16_t vendor_id,
    uint16_t product_id,
    std::string_view serial_number,
    std::string_view device_path
);

// Returns total number of entries in the built-in VID/PID database.
size_t knownDeviceCount() noexcept;

} // namespace openmapper::device
