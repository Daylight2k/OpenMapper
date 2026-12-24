#include <gtest/gtest.h>

#include "openmapper/normalize/input_normalizer.hpp"

#include <array>

using namespace openmapper;
using namespace openmapper::normalize;

TEST(NormalizerTest, XInputButtonsAndAxes) {
    RawXInputGamepad raw{};
    raw.buttons = 0x1000 | 0x0100 | 0x0001; // A + LB + DpadUp
    raw.left_trigger = 255;
    raw.right_trigger = 128;
    raw.thumb_lx = 32767;
    raw.thumb_ly = -32768;
    raw.thumb_rx = 0;
    raw.thumb_ry = 16384;

    const auto st = normalizeXInput(raw, 123456);
    EXPECT_EQ(st.timestamp_ns, 123456u);
    EXPECT_TRUE(hasButton(st.buttons, ButtonId::BtnSouth));
    EXPECT_TRUE(hasButton(st.buttons, ButtonId::BtnLb));
    EXPECT_TRUE(hasButton(st.buttons, ButtonId::DpadUp));
    EXPECT_TRUE(hasButton(st.buttons, ButtonId::BtnLt));
    EXPECT_FALSE(hasButton(st.buttons, ButtonId::BtnEast));

    EXPECT_NEAR(st.left_trigger, 1.0f, 1e-3f);
    EXPECT_NEAR(st.right_trigger, 128.0f / 255.0f, 1e-3f);
    EXPECT_NEAR(st.left_stick.x, 1.0f, 1e-3f);
    EXPECT_NEAR(st.left_stick.y, -1.0f, 1e-3f);
    EXPECT_NEAR(st.right_stick.y, 0.5f, 1e-3f);
}

TEST(NormalizerTest, DualSenseUsbReportFixture) {
    std::array<uint8_t, 64> report{};
    report[0] = 0x01; // USB report ID
    report[1] = 255;  // LX full right
    report[2] = 0;    // LY full up (0 = up in Sony HID)
    report[3] = 128;  // RX center
    report[4] = 128;  // RY center
    report[5] = 255;  // L2 full
    report[6] = 0;    // R2 released
    report[8] = 0x20 | 0x02; // Cross (BtnSouth) + DpadRight (hat=2)
    report[9] = 0x02;        // R1 (BtnRb)
    report[10] = 0x02;       // Touchpad click

    const auto res = normalizeDualSenseUsb(report, 999);
    ASSERT_TRUE(res.hasValue());
    const auto& st = res.value();

    EXPECT_NEAR(st.left_stick.x, 1.0f, 1e-2f);
    EXPECT_NEAR(st.left_stick.y, 1.0f, 1e-2f);
    EXPECT_NEAR(st.left_trigger, 1.0f, 1e-3f);
    EXPECT_TRUE(hasButton(st.buttons, ButtonId::BtnSouth));
    EXPECT_TRUE(hasButton(st.buttons, ButtonId::DpadRight));
    EXPECT_TRUE(hasButton(st.buttons, ButtonId::BtnRb));
    EXPECT_TRUE(hasButton(st.buttons, ButtonId::BtnTouchpad));
    EXPECT_TRUE(st.gyro.has_value());
}

TEST(NormalizerTest, DualSenseBtReportFixture) {
    std::array<uint8_t, 78> report{};
    report[0] = 0x31; // Bluetooth report ID
    report[1] = 0x02; // BT header byte
    report[2] = 0;    // LX full left
    report[3] = 255;  // LY full down
    report[9] = 0x40 | 0x08; // Circle (BtnEast) + centered hat (8)

    const auto res = normalizeDualSenseBt(report, 777);
    ASSERT_TRUE(res.hasValue());
    EXPECT_NEAR(res.value().left_stick.x, -1.0f, 1e-2f);
    EXPECT_NEAR(res.value().left_stick.y, -1.0f, 1e-2f);
    EXPECT_TRUE(hasButton(res.value().buttons, ButtonId::BtnEast));
}

TEST(NormalizerTest, RejectsInvalidReportId) {
    std::array<uint8_t, 64> bad{};
    bad[0] = 0xFF;
    EXPECT_FALSE(normalizeDualSenseUsb(bad, 0).hasValue());
    EXPECT_FALSE(normalizeDualShock4Usb(bad, 0).hasValue());
}
