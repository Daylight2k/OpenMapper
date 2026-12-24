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

    // Touchpad finger 0 (DualSense body offset 32..35: [contact_byte, x_lo, x_hi|y_lo, y_hi], 1920x1080)
    if (body.size() >= 36) {
        const uint8_t contact = body[32];
        const bool active = (contact & 0x80u) == 0; // Bit 7 = 0 means finger is touching
        const uint16_t raw_x = static_cast<uint16_t>(body[33] | ((body[34] & 0x0Fu) << 8));
        const uint16_t raw_y = static_cast<uint16_t>((body[34] >> 4) | (body[35] << 4));
        s.touchpad = TouchPoint{
            active,
            static_cast<uint8_t>(contact & 0x7Fu),
            std::clamp(static_cast<float>(raw_x) / 1920.0f, 0.0f, 1.0f),
            std::clamp(static_cast<float>(raw_y) / 1080.0f, 0.0f, 1.0f),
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

    auto body = report.subspan(1);
    ControllerState s{};
    s.timestamp_ns = timestamp_ns;

    s.left_stick.x = normalizeUint8AxisX(body[0]);
    s.left_stick.y = normalizeUint8AxisY(body[1]);
    s.right_stick.x = normalizeUint8AxisX(body[2]);
    s.right_stick.y = normalizeUint8AxisY(body[3]);

    const uint8_t b0 = body[4];
    const uint8_t b1 = body[5];
    const uint8_t b2 = body[6];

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

    s.left_trigger = static_cast<float>(body[7]) / 255.0f;
    s.right_trigger = static_cast<float>(body[8]) / 255.0f;

    if (body.size() >= 24) {
        constexpr float kGyroScale = 2000.0f / 32768.0f;
        constexpr float kAccelScale = 4.0f / 32768.0f;
        s.gyro = GyroState{
            static_cast<float>(readLe16(body, 12)) * kGyroScale,
            static_cast<float>(readLe16(body, 14)) * kGyroScale,
            static_cast<float>(readLe16(body, 16)) * kGyroScale,
        };
        s.accelerometer = AccelerometerState{
            static_cast<float>(readLe16(body, 18)) * kAccelScale,
            static_cast<float>(readLe16(body, 20)) * kAccelScale,
            static_cast<float>(readLe16(body, 22)) * kAccelScale,
        };
    }

    return Result<ControllerState>::ok(s);
}

Result<ControllerState> normalizeDualShock4Bt(std::span<const uint8_t> report, uint64_t timestamp_ns) noexcept {
    if (report.size() < 78 || report[0] != 0x11) {
        return Result<ControllerState>::err("INVALID_REPORT", "Expected DualShock 4 Bluetooth report ID 0x11 (>= 78 bytes).");
    }

    // Bluetooth 0x11 has 2 header bytes (report[1..2]) before the DS4 body at report[3].
    auto body = report.subspan(3);
    ControllerState s{};
    s.timestamp_ns = timestamp_ns;

    s.left_stick.x = normalizeUint8AxisX(body[0]);
    s.left_stick.y = normalizeUint8AxisY(body[1]);
    s.right_stick.x = normalizeUint8AxisX(body[2]);
    s.right_stick.y = normalizeUint8AxisY(body[3]);

    const uint8_t b0 = body[4];
    const uint8_t b1 = body[5];
    const uint8_t b2 = body[6];

    s.buttons |= decodeHatSwitch(b0);
    if (b0 & 0x10) s.buttons |= toMask(ButtonId::BtnWest);
    if (b0 & 0x20) s.buttons |= toMask(ButtonId::BtnSouth);
    if (b0 & 0x40) s.buttons |= toMask(ButtonId::BtnEast);
    if (b0 & 0x80) s.buttons |= toMask(ButtonId::BtnNorth);

    if (b1 & 0x01) s.buttons |= toMask(ButtonId::BtnLb);
    if (b1 & 0x02) s.buttons |= toMask(ButtonId::BtnRb);
    if (b1 & 0x04) s.buttons |= toMask(ButtonId::BtnLt);
    if (b1 & 0x08) s.buttons |= toMask(ButtonId::BtnRt);
    if (b1 & 0x10) s.buttons |= toMask(ButtonId::BtnSelect);
    if (b1 & 0x20) s.buttons |= toMask(ButtonId::BtnStart);
    if (b1 & 0x40) s.buttons |= toMask(ButtonId::BtnL3);
    if (b1 & 0x80) s.buttons |= toMask(ButtonId::BtnR3);

    if (b2 & 0x01) s.buttons |= toMask(ButtonId::BtnGuide);
    if (b2 & 0x02) s.buttons |= toMask(ButtonId::BtnTouchpad);

    s.left_trigger = static_cast<float>(body[7]) / 255.0f;
    s.right_trigger = static_cast<float>(body[8]) / 255.0f;

    if (body.size() >= 24) {
        constexpr float kGyroScale = 2000.0f / 32768.0f;
        constexpr float kAccelScale = 4.0f / 32768.0f;
        s.gyro = GyroState{
            static_cast<float>(readLe16(body, 12)) * kGyroScale,
            static_cast<float>(readLe16(body, 14)) * kGyroScale,
            static_cast<float>(readLe16(body, 16)) * kGyroScale,
        };
        s.accelerometer = AccelerometerState{
            static_cast<float>(readLe16(body, 18)) * kAccelScale,
            static_cast<float>(readLe16(body, 20)) * kAccelScale,
            static_cast<float>(readLe16(body, 22)) * kAccelScale,
        };
    }

    return Result<ControllerState>::ok(s);
}

Result<ControllerState> normalizeSwitchProFull(std::span<const uint8_t> report, uint64_t timestamp_ns) noexcept {
    if (report.size() < 49 || report[0] != 0x30) {
        return Result<ControllerState>::err("INVALID_REPORT", "Expected Switch Pro full report ID 0x30 (>= 49 bytes).");
    }

    ControllerState s{};
    s.timestamp_ns = timestamp_ns;

    const uint8_t right_btns = report[3];
    const uint8_t shared_btns = report[4];
    const uint8_t left_btns = report[5];

    // Positional canonical mapping: South=B, East=A, West=Y, North=X
    if (right_btns & 0x01) s.buttons |= toMask(ButtonId::BtnWest);
    if (right_btns & 0x02) s.buttons |= toMask(ButtonId::BtnNorth);
    if (right_btns & 0x04) s.buttons |= toMask(ButtonId::BtnSouth);
    if (right_btns & 0x08) s.buttons |= toMask(ButtonId::BtnEast);
    if (right_btns & 0x40) s.buttons |= toMask(ButtonId::BtnRb);
    if (right_btns & 0x80) {
        s.buttons |= toMask(ButtonId::BtnRt);
        s.right_trigger = 1.0f;
    }

    if (shared_btns & 0x01) s.buttons |= toMask(ButtonId::BtnSelect);  // Minus
    if (shared_btns & 0x02) s.buttons |= toMask(ButtonId::BtnStart);   // Plus
    if (shared_btns & 0x04) s.buttons |= toMask(ButtonId::BtnR3);
    if (shared_btns & 0x08) s.buttons |= toMask(ButtonId::BtnL3);
    if (shared_btns & 0x10) s.buttons |= toMask(ButtonId::BtnGuide);   // Home
    if (shared_btns & 0x20) s.buttons |= toMask(ButtonId::BtnCapture); // Capture

    if (left_btns & 0x01) s.buttons |= toMask(ButtonId::DpadDown);
    if (left_btns & 0x02) s.buttons |= toMask(ButtonId::DpadUp);
    if (left_btns & 0x04) s.buttons |= toMask(ButtonId::DpadRight);
    if (left_btns & 0x08) s.buttons |= toMask(ButtonId::DpadLeft);
    if (left_btns & 0x40) s.buttons |= toMask(ButtonId::BtnLb);
    if (left_btns & 0x80) {
        s.buttons |= toMask(ButtonId::BtnLt);
        s.left_trigger = 1.0f;
    }

    // 12-bit packed analog sticks (0..4095, center 2048, +Y is up)
    auto norm12 = [](uint16_t raw) noexcept -> float {
        return std::clamp((static_cast<float>(raw) - 2048.0f) / 1600.0f, -1.0f, 1.0f);
    };
    const uint16_t lx = static_cast<uint16_t>(report[6] | ((report[7] & 0x0Fu) << 8));
    const uint16_t ly = static_cast<uint16_t>((report[7] >> 4) | (report[8] << 4));
    const uint16_t rx = static_cast<uint16_t>(report[9] | ((report[10] & 0x0Fu) << 8));
    const uint16_t ry = static_cast<uint16_t>((report[10] >> 4) | (report[11] << 4));

    s.left_stick.x = norm12(lx);
    s.left_stick.y = norm12(ly);
    s.right_stick.x = norm12(rx);
    s.right_stick.y = norm12(ry);

    // First IMU sample starts at offset 13 (Accel X,Y,Z then Gyro X,Y,Z)
    constexpr float kAccelScale = 8.0f / 32768.0f;
    constexpr float kGyroScale = 2000.0f / 32768.0f;
    s.accelerometer = AccelerometerState{
        static_cast<float>(readLe16(report, 13)) * kAccelScale,
        static_cast<float>(readLe16(report, 15)) * kAccelScale,
        static_cast<float>(readLe16(report, 17)) * kAccelScale,
    };
    s.gyro = GyroState{
        static_cast<float>(readLe16(report, 19)) * kGyroScale,
        static_cast<float>(readLe16(report, 21)) * kGyroScale,
        static_cast<float>(readLe16(report, 23)) * kGyroScale,
    };

    return Result<ControllerState>::ok(s);
}

Result<ControllerState> normalizeSwitchProSimple(std::span<const uint8_t> report, uint64_t timestamp_ns) noexcept {
    if (report.size() < 12 || report[0] != 0x3F) {
        return Result<ControllerState>::err("INVALID_REPORT", "Expected Switch Pro simple report ID 0x3F (>= 12 bytes).");
    }

    ControllerState s{};
    s.timestamp_ns = timestamp_ns;

    const uint8_t b0 = report[1];
    const uint8_t b1 = report[2];
    const uint8_t hat = report[3];

    if (b0 & 0x01) s.buttons |= toMask(ButtonId::BtnSouth); // B
    if (b0 & 0x02) s.buttons |= toMask(ButtonId::BtnEast);  // A
    if (b0 & 0x04) s.buttons |= toMask(ButtonId::BtnWest);  // Y
    if (b0 & 0x08) s.buttons |= toMask(ButtonId::BtnNorth); // X
    if (b0 & 0x10) s.buttons |= toMask(ButtonId::BtnLb);
    if (b0 & 0x20) s.buttons |= toMask(ButtonId::BtnRb);
    if (b0 & 0x40) { s.buttons |= toMask(ButtonId::BtnLt); s.left_trigger = 1.0f; }
    if (b0 & 0x80) { s.buttons |= toMask(ButtonId::BtnRt); s.right_trigger = 1.0f; }

    if (b1 & 0x01) s.buttons |= toMask(ButtonId::BtnSelect);
    if (b1 & 0x02) s.buttons |= toMask(ButtonId::BtnStart);
    if (b1 & 0x04) s.buttons |= toMask(ButtonId::BtnL3);
    if (b1 & 0x08) s.buttons |= toMask(ButtonId::BtnR3);
    if (b1 & 0x10) s.buttons |= toMask(ButtonId::BtnGuide);
    if (b1 & 0x20) s.buttons |= toMask(ButtonId::BtnCapture);

    s.buttons |= decodeHatSwitch(hat);

    auto readU16 = [&](size_t off) noexcept -> uint16_t {
        return static_cast<uint16_t>(report[off] | (static_cast<uint16_t>(report[off + 1]) << 8));
    };
    auto normU16X = [](uint16_t v) noexcept -> float {
        return std::clamp((static_cast<float>(v) - 32768.0f) / 32768.0f, -1.0f, 1.0f);
    };
    auto normU16Y = [](uint16_t v) noexcept -> float {
        return std::clamp((32768.0f - static_cast<float>(v)) / 32768.0f, -1.0f, 1.0f);
    };

    s.left_stick.x = normU16X(readU16(4));
    s.left_stick.y = normU16Y(readU16(6));
    s.right_stick.x = normU16X(readU16(8));
    s.right_stick.y = normU16Y(readU16(10));

    return Result<ControllerState>::ok(s);
}

Result<ControllerState> normalizeGenericHidGamepad(std::span<const uint8_t> report, uint64_t timestamp_ns) noexcept {
    if (report.size() < 7) {
        return Result<ControllerState>::err("INVALID_REPORT", "Generic HID gamepad report too short (< 7 bytes).");
    }

    // Offset 1 skips the Windows HID Report ID byte (0x00 or 0x01).
    auto body = report.subspan(1);
    ControllerState s{};
    s.timestamp_ns = timestamp_ns;

    s.left_stick.x = normalizeUint8AxisX(body[0]);
    s.left_stick.y = normalizeUint8AxisY(body[1]);
    s.right_stick.x = normalizeUint8AxisX(body[2]);
    s.right_stick.y = normalizeUint8AxisY(body[3]);

    const uint8_t b0 = body[4];
    const uint8_t b1 = body[5];

    s.buttons |= decodeHatSwitch(b0);
    if (b0 & 0x10) s.buttons |= toMask(ButtonId::BtnSouth);
    if (b0 & 0x20) s.buttons |= toMask(ButtonId::BtnEast);
    if (b0 & 0x40) s.buttons |= toMask(ButtonId::BtnWest);
    if (b0 & 0x80) s.buttons |= toMask(ButtonId::BtnNorth);

    if (b1 & 0x01) s.buttons |= toMask(ButtonId::BtnLb);
    if (b1 & 0x02) s.buttons |= toMask(ButtonId::BtnRb);
    if (b1 & 0x04) s.buttons |= toMask(ButtonId::BtnLt);
    if (b1 & 0x08) s.buttons |= toMask(ButtonId::BtnRt);
    if (b1 & 0x10) s.buttons |= toMask(ButtonId::BtnSelect);
    if (b1 & 0x20) s.buttons |= toMask(ButtonId::BtnStart);
    if (b1 & 0x40) s.buttons |= toMask(ButtonId::BtnL3);
    if (b1 & 0x80) s.buttons |= toMask(ButtonId::BtnR3);

    if (body.size() >= 8) {
        s.left_trigger = static_cast<float>(body[6]) / 255.0f;
        s.right_trigger = static_cast<float>(body[7]) / 255.0f;
    } else {
        s.left_trigger = hasButton(s.buttons, ButtonId::BtnLt) ? 1.0f : 0.0f;
        s.right_trigger = hasButton(s.buttons, ButtonId::BtnRt) ? 1.0f : 0.0f;
    }

    return Result<ControllerState>::ok(s);
}

std::optional<uint8_t> extractHidBatteryPercent(
    ControllerFamily family,
    ConnectionMode mode,
    std::span<const uint8_t> report
) noexcept {
    if (report.empty()) return std::nullopt;

    if (family == ControllerFamily::DualShock4) {
        const size_t offset = (mode == ConnectionMode::Bluetooth) ? 32u : 30u;
        if (report.size() > offset) {
            const uint8_t level = report[offset] & 0x0Fu;
            return static_cast<uint8_t>(std::min<uint32_t>(100u, static_cast<uint32_t>(level) * 10u));
        }
    } else if (family == ControllerFamily::DualSense) {
        const size_t offset = (mode == ConnectionMode::Bluetooth) ? 54u : 53u;
        if (report.size() > offset) {
            const uint8_t level = report[offset] & 0x0Fu;
            return static_cast<uint8_t>(std::min<uint32_t>(100u, static_cast<uint32_t>(level + 1u) * 10u));
        }
    } else if (family == ControllerFamily::SwitchPro && report[0] == 0x30 && report.size() >= 3) {
        const uint8_t nibble = (report[2] >> 4) & 0x0Eu;
        switch (nibble) {
            case 8: return uint8_t{100};
            case 6: return uint8_t{75};
            case 4: return uint8_t{50};
            case 2: return uint8_t{25};
            default: return uint8_t{0};
        }
    }

    return std::nullopt;
}

} // namespace openmapper::normalize
