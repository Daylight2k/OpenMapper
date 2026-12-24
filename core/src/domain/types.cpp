#include "openmapper/domain/types.hpp"

#include <array>
#include <utility>

namespace openmapper {

std::string_view toString(ControllerFamily family) noexcept {
    switch (family) {
        case ControllerFamily::Xbox: return "Xbox";
        case ControllerFamily::DualShock4: return "DualShock4";
        case ControllerFamily::DualSense: return "DualSense";
        case ControllerFamily::SwitchPro: return "SwitchPro";
        case ControllerFamily::GenericHid: return "GenericHid";
        case ControllerFamily::Unknown:
        default: return "Unknown";
    }
}

ControllerFamily controllerFamilyFromString(std::string_view name) noexcept {
    if (name == "Xbox") return ControllerFamily::Xbox;
    if (name == "DualShock4") return ControllerFamily::DualShock4;
    if (name == "DualSense") return ControllerFamily::DualSense;
    if (name == "SwitchPro") return ControllerFamily::SwitchPro;
    if (name == "GenericHid") return ControllerFamily::GenericHid;
    return ControllerFamily::Unknown;
}

std::string_view toString(ConnectionMode mode) noexcept {
    switch (mode) {
        case ConnectionMode::Usb: return "USB";
        case ConnectionMode::Bluetooth: return "Bluetooth";
        case ConnectionMode::WirelessDongle: return "WirelessDongle";
        case ConnectionMode::VirtualTest: return "VirtualTest";
        case ConnectionMode::Unknown:
        default: return "Unknown";
    }
}

namespace {
constexpr std::array<std::pair<ButtonId, std::string_view>, 19> kButtonNames = {{
    {ButtonId::BtnSouth,    "BTN_SOUTH"},
    {ButtonId::BtnEast,     "BTN_EAST"},
    {ButtonId::BtnWest,     "BTN_WEST"},
    {ButtonId::BtnNorth,    "BTN_NORTH"},
    {ButtonId::BtnLb,       "BTN_LB"},
    {ButtonId::BtnRb,       "BTN_RB"},
    {ButtonId::BtnSelect,   "BTN_SELECT"},
    {ButtonId::BtnStart,    "BTN_START"},
    {ButtonId::BtnGuide,    "BTN_GUIDE"},
    {ButtonId::BtnL3,       "BTN_L3"},
    {ButtonId::BtnR3,       "BTN_R3"},
    {ButtonId::DpadUp,      "DPAD_UP"},
    {ButtonId::DpadDown,    "DPAD_DOWN"},
    {ButtonId::DpadLeft,    "DPAD_LEFT"},
    {ButtonId::DpadRight,   "DPAD_RIGHT"},
    {ButtonId::BtnTouchpad, "BTN_TOUCHPAD"},
    {ButtonId::BtnCapture,  "BTN_CAPTURE"},
    {ButtonId::BtnLt,       "BTN_LT"},
    {ButtonId::BtnRt,       "BTN_RT"},
}};
} // namespace

std::string_view toString(ButtonId id) noexcept {
    for (const auto& [btn, name] : kButtonNames) {
        if (btn == id) return name;
    }
    return "NONE";
}

std::optional<ButtonId> buttonIdFromString(std::string_view name) noexcept {
    for (const auto& [btn, label] : kButtonNames) {
        if (label == name) return btn;
    }
    return std::nullopt;
}

} // namespace openmapper
