#include "openmapper/virtual_device/xbox360_report.hpp"

#include <algorithm>
#include <cmath>

namespace openmapper::virtual_device {

namespace {

int16_t floatAxisToInt16(float v) noexcept {
    const float clamped = std::clamp(v, -1.0f, 1.0f);
    if (clamped >= 0.0f) {
        return static_cast<int16_t>(std::lround(clamped * 32767.0f));
    }
    return static_cast<int16_t>(std::lround(clamped * 32768.0f));
}

uint8_t floatTriggerToUint8(float v) noexcept {
    const float clamped = std::clamp(v, 0.0f, 1.0f);
    return static_cast<uint8_t>(std::lround(clamped * 255.0f));
}

} // namespace

Xbox360Report translateToXbox360Report(const VirtualControllerState& state) noexcept {
    Xbox360Report r{};

    if (hasButton(state.buttons, ButtonId::DpadUp))    r.buttons |= x360_bits::kDpadUp;
    if (hasButton(state.buttons, ButtonId::DpadDown))  r.buttons |= x360_bits::kDpadDown;
    if (hasButton(state.buttons, ButtonId::DpadLeft))  r.buttons |= x360_bits::kDpadLeft;
    if (hasButton(state.buttons, ButtonId::DpadRight)) r.buttons |= x360_bits::kDpadRight;
    if (hasButton(state.buttons, ButtonId::BtnStart))  r.buttons |= x360_bits::kStart;
    if (hasButton(state.buttons, ButtonId::BtnSelect)) r.buttons |= x360_bits::kBack;
    if (hasButton(state.buttons, ButtonId::BtnL3))     r.buttons |= x360_bits::kLeftThumb;
    if (hasButton(state.buttons, ButtonId::BtnR3))     r.buttons |= x360_bits::kRightThumb;
    if (hasButton(state.buttons, ButtonId::BtnLb))     r.buttons |= x360_bits::kLeftShoulder;
    if (hasButton(state.buttons, ButtonId::BtnRb))     r.buttons |= x360_bits::kRightShoulder;
    if (hasButton(state.buttons, ButtonId::BtnGuide))  r.buttons |= x360_bits::kGuide;
    if (hasButton(state.buttons, ButtonId::BtnSouth))  r.buttons |= x360_bits::kA;
    if (hasButton(state.buttons, ButtonId::BtnEast))   r.buttons |= x360_bits::kB;
    if (hasButton(state.buttons, ButtonId::BtnWest))   r.buttons |= x360_bits::kX;
    if (hasButton(state.buttons, ButtonId::BtnNorth))  r.buttons |= x360_bits::kY;

    // Digital trigger fallback if analog trigger is 0 but BtnLt/BtnRt was mapped as a virtual button
    const float lt = (state.left_trigger > 0.0f)
        ? state.left_trigger
        : (hasButton(state.buttons, ButtonId::BtnLt) ? 1.0f : 0.0f);
    const float rt = (state.right_trigger > 0.0f)
        ? state.right_trigger
        : (hasButton(state.buttons, ButtonId::BtnRt) ? 1.0f : 0.0f);

    r.left_trigger = floatTriggerToUint8(lt);
    r.right_trigger = floatTriggerToUint8(rt);
    r.thumb_lx = floatAxisToInt16(state.left_stick.x);
    r.thumb_ly = floatAxisToInt16(state.left_stick.y);
    r.thumb_rx = floatAxisToInt16(state.right_stick.x);
    r.thumb_ry = floatAxisToInt16(state.right_stick.y);
    return r;
}

Xbox360Report neutralXbox360Report() noexcept {
    return Xbox360Report{};
}

} // namespace openmapper::virtual_device
