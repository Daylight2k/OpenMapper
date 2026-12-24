#include "openmapper/device/device_registry.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>

namespace openmapper::device {

namespace {

constexpr DeviceCapabilities makeXboxCaps(bool has_battery, uint8_t extra_buttons = 0) noexcept {
    DeviceCapabilities c{};
    c.stick_count = 2;
    c.trigger_count = 2;
    c.analog_triggers = true;
    c.has_dpad = true;
    c.has_rumble = true;
    c.has_battery = has_battery;
    c.extra_button_count = extra_buttons;
    return c;
}

constexpr DeviceCapabilities makeDualShock4Caps() noexcept {
    DeviceCapabilities c{};
    c.stick_count = 2;
    c.trigger_count = 2;
    c.analog_triggers = true;
    c.has_dpad = true;
    c.has_gyro = true;
    c.has_accelerometer = true;
    c.has_touchpad = true;
    c.has_rumble = true;
    c.has_led = true;
    c.has_battery = true;
    return c;
}

constexpr DeviceCapabilities makeDualSenseCaps(uint8_t extra_buttons = 0) noexcept {
    DeviceCapabilities c = makeDualShock4Caps();
    c.has_adaptive_triggers = true;
    c.extra_button_count = extra_buttons;
    return c;
}

constexpr DeviceCapabilities makeSwitchProCaps() noexcept {
    DeviceCapabilities c{};
    c.stick_count = 2;
    c.trigger_count = 2;
    c.analog_triggers = false;
    c.has_dpad = true;
    c.has_gyro = true;
    c.has_accelerometer = true;
    c.has_rumble = true;
    c.has_led = true;
    c.has_battery = true;
    return c;
}

constexpr DeviceCapabilities make8BitDoCaps(bool analog_triggers, bool has_gyro, uint8_t extra_buttons = 0) noexcept {
    DeviceCapabilities c{};
    c.stick_count = 2;
    c.trigger_count = 2;
    c.analog_triggers = analog_triggers;
    c.has_dpad = true;
    c.has_gyro = has_gyro;
    c.has_accelerometer = has_gyro;
    c.has_rumble = true;
    c.has_battery = true;
    c.extra_button_count = extra_buttons;
    return c;
}

constexpr std::array<KnownDeviceSpec, 25> kKnownDevices = {{
    // Microsoft Xbox 360 / One / Series / Elite (VID 0x045E)
    {0x045E, 0x028E, "Xbox 360 Controller", ControllerFamily::Xbox, makeXboxCaps(false), false, false},
    {0x045E, 0x02A1, "Xbox 360 Wireless Controller", ControllerFamily::Xbox, makeXboxCaps(true), false, false},
    {0x045E, 0x0719, "Xbox 360 Wireless Receiver", ControllerFamily::Xbox, makeXboxCaps(true), false, false},
    {0x045E, 0x02D1, "Xbox One Controller", ControllerFamily::Xbox, makeXboxCaps(true), false, false},
    {0x045E, 0x02DD, "Xbox One Controller (2015)", ControllerFamily::Xbox, makeXboxCaps(true), false, false},
    {0x045E, 0x02EA, "Xbox One S Controller", ControllerFamily::Xbox, makeXboxCaps(true), false, false},
    {0x045E, 0x02FD, "Xbox One S Controller (BT)", ControllerFamily::Xbox, makeXboxCaps(true), false, false},
    {0x045E, 0x02E3, "Xbox One Elite Controller", ControllerFamily::Xbox, makeXboxCaps(true, 4), false, false},
    {0x045E, 0x0B00, "Xbox Elite Wireless Controller Series 2", ControllerFamily::Xbox, makeXboxCaps(true, 4), false, false},
    {0x045E, 0x0B05, "Xbox Elite Series 2 (BT)", ControllerFamily::Xbox, makeXboxCaps(true, 4), false, false},
    {0x045E, 0x0B22, "Xbox Elite Series 2 (BLE)", ControllerFamily::Xbox, makeXboxCaps(true, 4), false, false},
    {0x045E, 0x0B12, "Xbox Series X|S Controller", ControllerFamily::Xbox, makeXboxCaps(true), false, false},
    {0x045E, 0x0B13, "Xbox Series X|S Controller (BT)", ControllerFamily::Xbox, makeXboxCaps(true), false, false},

    // Sony PlayStation DualShock 4 & DualSense (VID 0x054C)
    {0x054C, 0x05C4, "PlayStation DualShock 4 (v1)", ControllerFamily::DualShock4, makeDualShock4Caps(), true, true},
    {0x054C, 0x09CC, "PlayStation DualShock 4 (v2)", ControllerFamily::DualShock4, makeDualShock4Caps(), true, true},
    {0x054C, 0x0BA0, "PlayStation DualShock 4 (Wireless Adapter)", ControllerFamily::DualShock4, makeDualShock4Caps(), true, true},
    {0x054C, 0x0CE6, "PlayStation DualSense", ControllerFamily::DualSense, makeDualSenseCaps(0), true, true},
    {0x054C, 0x0DF2, "PlayStation DualSense Edge", ControllerFamily::DualSense, makeDualSenseCaps(4), true, true},

    // Nintendo Switch Pro (VID 0x057E)
    {0x057E, 0x2009, "Nintendo Switch Pro Controller", ControllerFamily::SwitchPro, makeSwitchProCaps(), true, true},

    // 8BitDo (VID 0x2DC8)
    {0x2DC8, 0x6001, "8BitDo SN30 Pro+", ControllerFamily::GenericHid, make8BitDoCaps(true, true), true, false},
    {0x2DC8, 0x6101, "8BitDo SN30 Pro", ControllerFamily::GenericHid, make8BitDoCaps(false, true), true, false},
    {0x2DC8, 0x6003, "8BitDo Pro 2", ControllerFamily::GenericHid, make8BitDoCaps(true, true, 2), true, false},
    {0x2DC8, 0x3010, "8BitDo Pro 2 Wired", ControllerFamily::GenericHid, make8BitDoCaps(true, false, 2), true, false},
    {0x2DC8, 0x3016, "8BitDo Ultimate Bluetooth", ControllerFamily::GenericHid, make8BitDoCaps(true, true, 2), true, false},
    {0x2DC8, 0x3106, "8BitDo Ultimate 2.4G", ControllerFamily::GenericHid, make8BitDoCaps(true, false, 2), true, false},
}};

bool containsCaseInsensitive(std::string_view haystack, std::string_view needle) noexcept {
    if (needle.empty() || needle.size() > haystack.size()) return false;
    for (size_t i = 0; i + needle.size() <= haystack.size(); ++i) {
        bool match = true;
        for (size_t j = 0; j < needle.size(); ++j) {
            if (std::tolower(static_cast<unsigned char>(haystack[i + j])) !=
                std::tolower(static_cast<unsigned char>(needle[j]))) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

uint64_t fnv1a64(std::string_view data) noexcept {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : data) {
        h ^= static_cast<uint64_t>(std::tolower(c));
        h *= 1099511628211ULL;
    }
    return h;
}

std::string formatHex4(uint16_t v) {
    char buf[8]{};
    std::snprintf(buf, sizeof(buf), "%04x", v);
    return std::string(buf);
}

std::string formatHex8(uint32_t v) {
    char buf[12]{};
    std::snprintf(buf, sizeof(buf), "%08x", v);
    return std::string(buf);
}

} // namespace

std::optional<KnownDeviceSpec> lookupKnownDevice(uint16_t vendor_id, uint16_t product_id) noexcept {
    for (const auto& entry : kKnownDevices) {
        if (entry.vendor_id == vendor_id && entry.product_id == product_id) {
            return entry;
        }
    }
    return std::nullopt;
}

std::optional<KnownDeviceSpec> classifyHidDevice(
    uint16_t vendor_id,
    uint16_t product_id,
    uint16_t usage_page,
    uint16_t usage
) noexcept {
    // Only consider HID Generic Desktop Gamepad (0x05) or Joystick (0x04)
    if (usage_page != 0x01 || (usage != 0x05 && usage != 0x04)) {
        return std::nullopt;
    }
    if (auto known = lookupKnownDevice(vendor_id, product_id)) {
        return known;
    }
    KnownDeviceSpec generic{};
    generic.vendor_id = vendor_id;
    generic.product_id = product_id;
    generic.name = "Generic HID Gamepad";
    generic.family = ControllerFamily::GenericHid;
    generic.capabilities.stick_count = 2;
    generic.capabilities.trigger_count = 2;
    generic.capabilities.analog_triggers = true;
    generic.capabilities.has_dpad = true;
    return generic;
}

ConnectionMode detectHidTransport(
    ControllerFamily family,
    uint16_t input_report_byte_length,
    std::string_view device_path
) noexcept {
    // Windows Bluetooth HID paths typically include "bth" or Bluetooth HID Service GUID "00001124".
    if (containsCaseInsensitive(device_path, "bth") ||
        containsCaseInsensitive(device_path, "00001124") ||
        containsCaseInsensitive(device_path, "bthenum")) {
        return ConnectionMode::Bluetooth;
    }
    // DualSense & DualShock 4 Bluetooth reports are >= 78 bytes (USB is 64 bytes).
    if ((family == ControllerFamily::DualSense || family == ControllerFamily::DualShock4) &&
        input_report_byte_length >= 78) {
        return ConnectionMode::Bluetooth;
    }
    return ConnectionMode::Usb;
}

bool isXInputHidDevicePath(std::string_view device_path) noexcept {
    // Per Microsoft's official XInput/DirectInput coexistence specification, all XInput-backed
    // HID interfaces include "IG_" in their PnP device interface path.
    return containsCaseInsensitive(device_path, "ig_");
}

std::string buildStableHidDeviceId(
    uint16_t vendor_id,
    uint16_t product_id,
    std::string_view serial_number,
    std::string_view device_path
) {
    std::string prefix = "hid:" + formatHex4(vendor_id) + ":" + formatHex4(product_id) + ":";
    if (!serial_number.empty()) {
        std::string clean;
        clean.reserve(serial_number.size());
        for (char c : serial_number) {
            if (std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_') {
                clean.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
            }
        }
        if (!clean.empty()) {
            return prefix + clean;
        }
    }
    const uint32_t path_hash = static_cast<uint32_t>(fnv1a64(device_path) & 0xFFFFFFFFULL);
    return prefix + formatHex8(path_hash);
}

size_t knownDeviceCount() noexcept {
    return kKnownDevices.size();
}

} // namespace openmapper::device
