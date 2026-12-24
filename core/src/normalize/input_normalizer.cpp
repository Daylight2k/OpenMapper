#include "openmapper/normalize/input_normalizer.hpp"

#include <algorithm>
#include <cmath>

namespace openmapper::normalize {

namespace {

constexpr float kDigitalTriggerThreshold = 0.5f;

float normalizeInt16Axis(int16_t v) noexcept {
    if (v >= 0) {
        return std::clamp(static_cast<float>(v) / 32767.0f, -1.0f, 1.0f);
    }
    return std::clamp(static_cast<float>(v) / 32768.0f, -1.0f, 1.0f);
}

// Sony HID sticks are 0..255 with 128 center; Y is inverted (0 = up, 255 = down).
float normalizeUint8AxisX(uint8_t v) noexcept {
    return std::clamp((static_cast<float>(v) - 127.5f) / 127.5f, -1.0f, 1.0f);
}

float normalizeUint8AxisY(uint8_t v) noexcept {
    return std::clamp((127.5f - static_cast<float>(v)) / 127.5f, -1.0f, 1.0f);
}

ButtonMask decodeHatSwitch(uint8_t hat) noexcept {
    ButtonMask m = 0;
    switch (hat & 0x0F) {
        case 0: m |= toMask(ButtonId::DpadUp); break;
        case 1: m |= toMask(ButtonId::DpadUp) | toMask(ButtonId::DpadRight); break;
        case 2: m |= toMask(ButtonId::DpadRight); break;
        case 3: m |= toMask(ButtonId::DpadDown) | toMask(ButtonId::DpadRight); break;
        case 4: m |= toMask(ButtonId::DpadDown); break;
        case 5: m |= toMask(ButtonId::DpadDown) | toMask(ButtonId::DpadLeft); break;
        case 6: m |= toMask(ButtonId::DpadLeft); break;
        case 7: m |= toMask(ButtonId::DpadUp) | toMask(ButtonId::DpadLeft); break;
        default: break; // 8 = centered
    }
    return m;
}

int16_t readLe16(std::span<const uint8_t> data, size_t offset) noexcept {
    return static_cast<int16_t>(
        static_cast<uint16_t>(data[offset]) |
        (static_cast<uint16_t>(data[offset + 1]) << 8)
    );
}

ControllerState parseDualSenseBody(std::span<const uint8_t> body, uint64_t timestamp_ns) noexcept {
    ControllerState s{};
    s.timestamp_ns = timestamp_ns;

    // Body starts at LX byte (offset 1 for USB 0x01, offset 2 for BT 0x31).
    s.left_stick.x  = normalizeUint8AxisX(body[0]);
    s.left_stick.y  = normalizeUint8AxisY(body[1]);
    s.right_stick.x = normalizeUint8AxisX(body[2]);
    s.right_stick.y = normalizeUint8AxisY(body[3]);
    s.left_trigger  = static_cast<float>(body[4]) / 255.0f;
    s.right_trigger = static_cast<float>(body[5]) / 255.0f;

    const uint8_t b0 = body[7];
    const uint8_t b1 = body[8];
    const uint8_t b2 = body[9];

    s.buttons |= decodeHatSwitch(b0);
    if (b0 & 0x10) s.buttons |= toMask(ButtonId::BtnWest);   // Square
    if (b0 & 0x20) s.buttons |= toMask(ButtonId::BtnSouth);  // Cross
    if (b0 & 0x40) s.buttons |= toMask(ButtonId::BtnEast);   // Circle
    if (b0 & 0x80) s.buttons |= toMask(ButtonId::BtnNorth);  // Triangle

    if (b1 & 0x01) s.buttons |= toMask(ButtonId::BtnLb);     // L1
    if (b1 & 0x02) s.buttons |= toMask(ButtonId::BtnRb);     // R1
    if (b1 & 0x04) s.buttons |= toMask(ButtonId::BtnLt);     // L2 digital
    if (b1 & 0x08) s.buttons |= toMask(ButtonId::BtnRt);     // R2 digital
    if (b1 & 0x10) s.buttons |= toMask(ButtonId::BtnSelect); // Create
    if (b1 & 0x20) s.buttons |= toMask(ButtonId::BtnStart);  // Options
    if (b1 & 0x40) s.buttons |= toMask(ButtonId::BtnL3);
    if (b1 & 0x80) s.buttons |= toMask(ButtonId::BtnR3);

    if (b2 & 0x01) s.buttons |= toMask(ButtonId::BtnGuide);    // PS
    if (b2 & 0x02) s.buttons |= toMask(ButtonId::BtnTouchpad); // Touchpad click
    if (b2 & 0x04) s.buttons |= toMask(ButtonId::BtnCapture);  // Mute button

    // Gyro & Accelerometer (offsets 15..26 in body)
    if (body.size() >= 27) {
        constexpr float kGyroScale = 2000.0f / 32768.0f;
        constexpr float kAccelScale = 4.0f / 32768.0f;
        s.gyro = GyroState{
            static_cast<float>(readLe16(body, 15)) * kGyroScale,
            static_cast<float>(readLe16(body, 17)) * kGyroScale,
            static_cast<float>(readLe16(body, 19)) * kGyroScale,
        };
        s.accelerometer = AccelerometerState{
            static_cast<float>(readLe16(body, 21)) * kAccelScale,
            static_cast<float>(readLe16(body, 23)) * kAccelScale,
            static_cast<float>(readLe16(body, 25)) * kAccelScale,
        };
    }

    return s;
}

} // namespace

ControllerState normalizeXInput(const RawXInputGamepad& raw, uint64_t timestamp_ns) noexcept {
    ControllerState s{};
    s.timestamp_ns = timestamp_ns;

    // Standard XINPUT_GAMEPAD_* bitmasks
    if (raw.buttons & 0x0001) s.buttons |= toMask(ButtonId::DpadUp);
    if (raw.buttons & 0x0002) s.buttons |= toMask(ButtonId::DpadDown);
    if (raw.buttons & 0x0004) s.buttons |= toMask(ButtonId::DpadLeft);
    if (raw.buttons & 0x0008) s.buttons |= toMask(ButtonId::DpadRight);
    if (raw.buttons & 0x0010) s.buttons |= toMask(ButtonId::BtnStart);
    if (raw.buttons & 0x0020) s.buttons |= toMask(ButtonId::BtnSelect);
    if (raw.buttons & 0x0040) s.buttons |= toMask(ButtonId::BtnL3);
    if (raw.buttons & 0x0080) s.buttons |= toMask(ButtonId::BtnR3);
    if (raw.buttons & 0x0100) s.buttons |= toMask(ButtonId::BtnLb);
    if (raw.buttons & 0x0200) s.buttons |= toMask(ButtonId::BtnRb);
    if (raw.buttons & 0x1000) s.buttons |= toMask(ButtonId::BtnSouth); // A
    if (raw.buttons & 0x2000) s.buttons |= toMask(ButtonId::BtnEast);  // B
    if (raw.buttons & 0x4000) s.buttons |= toMask(ButtonId::BtnWest);  // X
    if (raw.buttons & 0x8000) s.buttons |= toMask(ButtonId::BtnNorth); // Y

    s.left_trigger = static_cast<float>(raw.left_trigger) / 255.0f;
    s.right_trigger = static_cast<float>(raw.right_trigger) / 255.0f;
    if (s.left_trigger >= kDigitalTriggerThreshold) s.buttons |= toMask(ButtonId::BtnLt);
    if (s.right_trigger >= kDigitalTriggerThreshold) s.buttons |= toMask(ButtonId::BtnRt);

    s.left_stick.x = normalizeInt16Axis(raw.thumb_lx);
    s.left_stick.y = normalizeInt16Axis(raw.thumb_ly);
    s.right_stick.x = normalizeInt16Axis(raw.thumb_rx);
    s.right_stick.y = normalizeInt16Axis(raw.thumb_ry);

    return s;
}

Result<ControllerState> normalizeDualSenseUsb(std::span<const uint8_t> report, uint64_t timestamp_ns) noexcept {
    if (report.size() < 64 || report[0] != 0x01) {
        return Result<ControllerState>::err("INVALID_REPORT", "Expected DualSense USB report ID 0x01 (>= 64 bytes).");
    }
    return Result<ControllerState>::ok(parseDualSenseBody(report.subspan(1), timestamp_ns));
}

Result<ControllerState> normalizeDualSenseBt(std::span<const uint8_t> report, uint64_t timestamp_ns) noexcept {
    if (report.size() < 78 || report[0] != 0x31) {
        return Result<ControllerState>::err("INVALID_REPORT", "Expected DualSense Bluetooth report ID 0x31 (>= 78 bytes).");
    }
    // Bluetooth 0x31 has 1 header byte after report ID before LX.
    return Result<ControllerState>::ok(parseDualSenseBody(report.subspan(2), timestamp_ns));
}

Result<ControllerState> normalizeDualShock4Usb(std::span<const uint8_t> report, uint64_t timestamp_ns) noexcept {
    if (report.size() < 64 || report[0] != 0x01) {
        return Result<ControllerState>::err("INVALID_REPORT", "Expected DualShock 4 USB report ID 0x01 (>= 64 bytes).");
    }

    ControllerState s{};
    s.timestamp_ns = timestamp_ns;

    s.left_stick.x = normalizeUint8AxisX(report[1]);
    s.left_stick.y = normalizeUint8AxisY(report[2]);
    s.right_stick.x = normalizeUint8AxisX(report[3]);
    s.right_stick.y = normalizeUint8AxisY(report[4]);

    const uint8_t b0 = report[5];
    const uint8_t b1 = report[6];
    const uint8_t b2 = report[7];

    s.buttons |= decodeHatSwitch(b0);
    if (b0 & 0x10) s.buttons |= toMask(ButtonId::BtnWest);   // Square
    if (b0 & 0x20) s.buttons |= toMask(ButtonId::BtnSouth);  // Cross
    if (b0 & 0x40) s.buttons |= toMask(ButtonId::BtnEast);   // Circle
    if (b0 & 0x80) s.buttons |= toMask(ButtonId::BtnNorth);  // Triangle

    if (b1 & 0x01) s.buttons |= toMask(ButtonId::BtnLb);
    if (b1 & 0x02) s.buttons |= toMask(ButtonId::BtnRb);
    if (b1 & 0x04) s.buttons |= toMask(ButtonId::BtnLt);
    if (b1 & 0x08) s.buttons |= toMask(ButtonId::BtnRt);
    if (b1 & 0x10) s.buttons |= toMask(ButtonId::BtnSelect); // Share
    if (b1 & 0x20) s.buttons |= toMask(ButtonId::BtnStart);  // Options
    if (b1 & 0x40) s.buttons |= toMask(ButtonId::BtnL3);
    if (b1 & 0x80) s.buttons |= toMask(ButtonId::BtnR3);

    if (b2 & 0x01) s.buttons |= toMask(ButtonId::BtnGuide);
    if (b2 & 0x02) s.buttons |= toMask(ButtonId::BtnTouchpad);

    s.left_trigger = static_cast<float>(report[8]) / 255.0f;
    s.right_trigger = static_cast<float>(report[9]) / 255.0f;

    return Result<ControllerState>::ok(s);
}

} // namespace openmapper::normalize
