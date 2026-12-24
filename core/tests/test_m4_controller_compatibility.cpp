#include <gtest/gtest.h>

#include "openmapper/device/device_registry.hpp"
#include "openmapper/normalize/input_normalizer.hpp"
#include "openmapper/profile/profile.hpp"
#include "openmapper/remap/mapping_engine.hpp"

#include <array>
#include <unordered_set>

using namespace openmapper;
using namespace openmapper::device;
using namespace openmapper::normalize;
using namespace openmapper::profile;
using namespace openmapper::remap;

namespace {

class RecordingSink final : public output::IOutputSink {
public:
    void setKeyState(const std::string& key_code, bool pressed) override {
        if (pressed) held_keys.insert(key_code);
        else held_keys.erase(key_code);
    }
    void setMouseButtonState(MouseButtonId, bool) override {}
    void moveMouseRelative(int32_t dx, int32_t dy) override {
        total_dx += dx;
        total_dy += dy;
        move_calls++;
    }
    void releaseAllOwned() override { held_keys.clear(); }
    size_t ownedOutputCount() const noexcept override { return held_keys.size(); }

    std::unordered_set<std::string> held_keys;
    int32_t total_dx = 0;
    int32_t total_dy = 0;
    int move_calls = 0;
};

} // namespace

TEST(M4ControllerCompatibilityTest, DeviceRegistryRecognizesAllMajorFamiliesAndStableIds) {
    EXPECT_GE(knownDeviceCount(), 20u);

    auto elite2 = lookupKnownDevice(0x045E, 0x0B00);
    ASSERT_TRUE(elite2.has_value());
    EXPECT_EQ(elite2->family, ControllerFamily::Xbox);
    EXPECT_EQ(elite2->capabilities.extra_button_count, 4);

    auto x360 = lookupKnownDevice(0x045E, 0x028E);
    ASSERT_TRUE(x360.has_value());
    EXPECT_EQ(x360->family, ControllerFamily::Xbox);
    EXPECT_TRUE(isXInputHidDevicePath(R"(\\?\hid#vid_045e&pid_028e&ig_00#7&1234)"));
    EXPECT_FALSE(isXInputHidDevicePath(R"(\\?\hid#vid_054c&pid_0ce6#6&1234)"));

    auto ds4 = lookupKnownDevice(0x054C, 0x09CC);
    ASSERT_TRUE(ds4.has_value());
    EXPECT_EQ(ds4->family, ControllerFamily::DualShock4);
    EXPECT_TRUE(ds4->capabilities.has_touchpad);

    auto dse = lookupKnownDevice(0x054C, 0x0DF2);
    ASSERT_TRUE(dse.has_value());
    EXPECT_EQ(dse->family, ControllerFamily::DualSense);
    EXPECT_TRUE(dse->capabilities.has_adaptive_triggers);
    EXPECT_EQ(dse->capabilities.extra_button_count, 4);

    auto switch_pro = lookupKnownDevice(0x057E, 0x2009);
    ASSERT_TRUE(switch_pro.has_value());
    EXPECT_EQ(switch_pro->family, ControllerFamily::SwitchPro);
    EXPECT_FALSE(switch_pro->capabilities.analog_triggers);

    auto eightbitdo = lookupKnownDevice(0x2DC8, 0x6003);
    ASSERT_TRUE(eightbitdo.has_value());
    EXPECT_EQ(eightbitdo->family, ControllerFamily::GenericHid);
    EXPECT_EQ(eightbitdo->capabilities.extra_button_count, 2);

    // Generic HID fallback accepts Gamepad (0x05) and rejects Keyboard (0x06)
    auto generic = classifyHidDevice(0x1234, 0x5678, 0x01, 0x05);
    ASSERT_TRUE(generic.has_value());
    EXPECT_EQ(generic->family, ControllerFamily::GenericHid);
    EXPECT_FALSE(classifyHidDevice(0x1234, 0x5678, 0x01, 0x06).has_value());

    // Transport detection (USB vs Bluetooth)
    EXPECT_EQ(detectHidTransport(ControllerFamily::DualShock4, 78, R"(\\?\hid#vid_054c&pid_09cc#1)"), ConnectionMode::Bluetooth);
    EXPECT_EQ(detectHidTransport(ControllerFamily::SwitchPro, 49, R"(\\?\hid#{00001124-0000-1000-8000-00805f9b34fb}_vid&0002057e_pid&2009#8)"), ConnectionMode::Bluetooth);
    EXPECT_EQ(detectHidTransport(ControllerFamily::DualSense, 64, R"(\\?\hid#vid_054c&pid_0ce6#6&1234)"), ConnectionMode::Usb);

    // Two identical controllers get distinct, deterministic IDs
    const auto id1 = buildStableHidDeviceId(0x054C, 0x0CE6, "", R"(\\?\hid#vid_054c&pid_0ce6#port1)");
    const auto id2 = buildStableHidDeviceId(0x054C, 0x0CE6, "", R"(\\?\hid#vid_054c&pid_0ce6#port2)");
    const auto id1_again = buildStableHidDeviceId(0x054C, 0x0CE6, "", R"(\\?\hid#vid_054c&pid_0ce6#port1)");
    EXPECT_NE(id1, id2);
    EXPECT_EQ(id1, id1_again);
}

TEST(M4ControllerCompatibilityTest, DualShock4BluetoothReportAndBatteryFixture) {
    std::array<uint8_t, 78> report{};
    report[0] = 0x11; // DS4 Bluetooth report ID
    report[3] = 255;  // LX = +1.0
    report[4] = 0;    // LY = +1.0 (up)
    report[5] = 128;  // RX centered
    report[6] = 128;  // RY centered
    report[7] = 0x20 | 0x02; // Cross (BtnSouth) + DpadRight
    report[8] = 0x03; // L1 + R1
    report[9] = 0x02; // Touchpad click
    report[10] = 128; // L2 ~50%
    report[11] = 255; // R2 100%
    report[32] = 0x08; // Battery level 8 -> 80%

    auto res = normalizeDualShock4Bt(report, 1000);
    ASSERT_TRUE(res.hasValue());
    const auto& s = res.value();
    EXPECT_TRUE(hasButton(s.buttons, ButtonId::BtnSouth));
    EXPECT_TRUE(hasButton(s.buttons, ButtonId::DpadRight));
    EXPECT_TRUE(hasButton(s.buttons, ButtonId::BtnLb));
    EXPECT_TRUE(hasButton(s.buttons, ButtonId::BtnRb));
    EXPECT_TRUE(hasButton(s.buttons, ButtonId::BtnTouchpad));
    EXPECT_NEAR(s.left_stick.x, 1.0f, 0.02f);
    EXPECT_NEAR(s.left_stick.y, 1.0f, 0.02f);
    EXPECT_NEAR(s.right_trigger, 1.0f, 0.01f);
    EXPECT_TRUE(s.gyro.has_value());

    auto batt = extractHidBatteryPercent(ControllerFamily::DualShock4, ConnectionMode::Bluetooth, report);
    ASSERT_TRUE(batt.has_value());
    EXPECT_EQ(*batt, 80);
}

TEST(M4ControllerCompatibilityTest, SwitchProFullAndSimpleReportsFixture) {
    // Full 0x30 report
    std::array<uint8_t, 49> full{};
    full[0] = 0x30;
    full[2] = 0x60; // Battery nibble 6 -> 75%
    full[3] = 0x04 | 0x80; // B (BtnSouth) + ZR (BtnRt)
    full[4] = 0x20; // Capture
    full[5] = 0x02 | 0x40; // DpadUp + L (BtnLb)
    // Pack LX = 3648 (+1.0), LY = 2048 (0.0)
    const uint16_t lx = 3648;
    const uint16_t ly = 2048;
    full[6] = static_cast<uint8_t>(lx & 0xFF);
    full[7] = static_cast<uint8_t>(((lx >> 8) & 0x0F) | ((ly & 0x0F) << 4));
    full[8] = static_cast<uint8_t>((ly >> 4) & 0xFF);

    auto r_full = normalizeSwitchProFull(full, 2000);
    ASSERT_TRUE(r_full.hasValue());
    EXPECT_TRUE(hasButton(r_full.value().buttons, ButtonId::BtnSouth));
    EXPECT_TRUE(hasButton(r_full.value().buttons, ButtonId::BtnRt));
    EXPECT_TRUE(hasButton(r_full.value().buttons, ButtonId::BtnCapture));
    EXPECT_TRUE(hasButton(r_full.value().buttons, ButtonId::DpadUp));
    EXPECT_NEAR(r_full.value().left_stick.x, 1.0f, 0.02f);
    EXPECT_NEAR(r_full.value().left_stick.y, 0.0f, 0.02f);
    EXPECT_FLOAT_EQ(r_full.value().right_trigger, 1.0f);

    auto batt = extractHidBatteryPercent(ControllerFamily::SwitchPro, ConnectionMode::Usb, full);
    ASSERT_TRUE(batt.has_value());
    EXPECT_EQ(*batt, 75);

    // Simple 0x3F report
    std::array<uint8_t, 12> simple{};
    simple[0] = 0x3F;
    simple[1] = 0x02 | 0x10; // A (BtnEast) + L (BtnLb)
    simple[2] = 0x02; // Plus (BtnStart)
    simple[3] = 0x04; // DpadDown
    // LX = 65535 (+1.0), LY = 0 (+1.0 up)
    simple[4] = 0xFF; simple[5] = 0xFF;
    simple[6] = 0x00; simple[7] = 0x00;
    simple[8] = 0x00; simple[9] = 0x80;  // RX center
    simple[10] = 0x00; simple[11] = 0x80; // RY center

    auto r_simple = normalizeSwitchProSimple(simple, 3000);
    ASSERT_TRUE(r_simple.hasValue());
    EXPECT_TRUE(hasButton(r_simple.value().buttons, ButtonId::BtnEast));
    EXPECT_TRUE(hasButton(r_simple.value().buttons, ButtonId::BtnStart));
    EXPECT_TRUE(hasButton(r_simple.value().buttons, ButtonId::DpadDown));
    EXPECT_NEAR(r_simple.value().left_stick.x, 1.0f, 0.02f);
    EXPECT_NEAR(r_simple.value().left_stick.y, 1.0f, 0.02f);
}

TEST(M4ControllerCompatibilityTest, GenericHid8BitDoReportFixture) {
    std::array<uint8_t, 9> report{};
    report[0] = 0x01; // Report ID
    report[1] = 0;    // LX = -1.0
    report[2] = 255;  // LY = -1.0 (down)
    report[3] = 128;  // RX center
    report[4] = 128;  // RY center
    report[5] = 0x10 | 0x06; // BtnSouth + DpadLeft
    report[6] = 0x20; // BtnStart
    report[7] = 255;  // LT = 1.0
    report[8] = 0;    // RT = 0.0

    auto res = normalizeGenericHidGamepad(report, 4000);
    ASSERT_TRUE(res.hasValue());
    EXPECT_TRUE(hasButton(res.value().buttons, ButtonId::BtnSouth));
    EXPECT_TRUE(hasButton(res.value().buttons, ButtonId::DpadLeft));
    EXPECT_TRUE(hasButton(res.value().buttons, ButtonId::BtnStart));
    EXPECT_NEAR(res.value().left_stick.x, -1.0f, 0.02f);
    EXPECT_NEAR(res.value().left_stick.y, -1.0f, 0.02f);
    EXPECT_FLOAT_EQ(res.value().left_trigger, 1.0f);
}

TEST(M4ControllerCompatibilityTest, LeftStickToWasdAndRightStickSubpixelMouse) {
    RecordingSink sink;
    MappingEngine engine(sink);

    Profile p{};
    p.schema_version = kCurrentSchemaVersion;
    p.id = "wasd-and-mouse";
    p.name = "WASD + Subpixel Mouse";
    p.default_layer_id = "main";

    Layer l{};
    l.id = "main";
    l.name = "Main";
    l.left_stick.output_mode = StickOutputMode::Keyboard;
    l.left_stick.key_up = "W";
    l.left_stick.key_down = "S";
    l.left_stick.key_left = "A";
    l.left_stick.key_right = "D";
    l.left_stick.key_threshold = 0.35f;

    l.right_stick.output_mode = StickOutputMode::Mouse;
    l.right_stick.config.inner_deadzone = 0.05f;
    l.right_stick.mouse_speed = 1.0f; // Small speed to verify sub-pixel accumulation

    p.layers.push_back(std::move(l));

    // Verify JSON round-trip preserves Keyboard stick mode and directional keys
    const auto parsed = fromJson(toJson(p));
    ASSERT_TRUE(parsed.hasValue());
    EXPECT_EQ(parsed.value().layers[0].left_stick.output_mode, StickOutputMode::Keyboard);
    EXPECT_EQ(parsed.value().layers[0].left_stick.key_up, "W");

    ASSERT_TRUE(engine.applyProfile(parsed.value()).hasValue());

    // Push LS diagonally up-right -> W + D held
    ControllerState f{};
    f.left_stick = {0.8f, 0.8f};
    f.timestamp_ns = 1'000'000ULL;
    engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.contains("W"));
    EXPECT_TRUE(sink.held_keys.contains("D"));
    EXPECT_FALSE(sink.held_keys.contains("A"));
    EXPECT_FALSE(sink.held_keys.contains("S"));

    // Release LS to center -> W + D cleanly released
    f.left_stick = {0.0f, 0.0f};
    f.timestamp_ns = 2'000'000ULL;
    engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.empty());

    // Subtle RS tilt (~0.25 px/frame): without sub-pixel accumulator this would stay 0 forever!
    f.right_stick = {0.30f, 0.0f};
    for (int i = 0; i < 10; ++i) {
        f.timestamp_ns += 1'000'000ULL;
        engine.processFrame(f);
    }
    EXPECT_GT(sink.total_dx, 0);
}

TEST(M4ControllerCompatibilityTest, RightStickHapticFeedbackScalesWithDeflectionAndStopsAtCenter) {
    RecordingSink sink;
    MappingEngine engine(sink);

    int haptic_calls = 0;
    engine.setHapticCallback([&](float, float) {
        haptic_calls++;
    });

    Profile p{};
    p.schema_version = kCurrentSchemaVersion;
    p.id = "rs-haptic";
    p.name = "RS Haptic";
    p.default_layer_id = "main";

    Layer l{};
    l.id = "main";
    l.name = "Main";
    l.right_stick.output_mode = StickOutputMode::Mouse;
    l.right_stick.config.inner_deadzone = 0.08f;
    l.right_stick.haptic_feedback = true;
    l.right_stick.haptic_strength = 0.40f;
    p.layers.push_back(std::move(l));

    // Verify JSON round-trip preserves haptic fields
    const auto parsed = fromJson(toJson(p));
    ASSERT_TRUE(parsed.hasValue());
    EXPECT_TRUE(parsed.value().layers[0].right_stick.haptic_feedback);
    EXPECT_NEAR(parsed.value().layers[0].right_stick.haptic_strength, 0.40f, 0.001f);

    ASSERT_TRUE(engine.applyProfile(parsed.value()).hasValue());

    // Pure horizontal RS tilt -> organic XY mouse deviation (non-zero Y wobble) without physical controller rumble
    ControllerState f{};
    f.right_stick = {1.0f, 0.0f};
    int32_t max_abs_dy = 0;
    for (int i = 1; i <= 50; ++i) {
        const int32_t prev_dy = sink.total_dy;
        f.timestamp_ns = static_cast<uint64_t>(i) * 4'000'000ULL;
        engine.processFrame(f);
        max_abs_dy = std::max(max_abs_dy, std::abs(sink.total_dy - prev_dy));
    }
    EXPECT_GT(sink.total_dx, 0);
    EXPECT_GT(max_abs_dy, 0);
    EXPECT_EQ(haptic_calls, 0);

    // Return to center -> immediate stop (no idle mouse drift)
    const int32_t dx_at_stop = sink.total_dx;
    const int32_t dy_at_stop = sink.total_dy;
    f.right_stick = {0.0f, 0.0f};
    for (int i = 51; i <= 60; ++i) {
        f.timestamp_ns = static_cast<uint64_t>(i) * 4'000'000ULL;
        engine.processFrame(f);
    }
    EXPECT_EQ(sink.total_dx, dx_at_stop);
    EXPECT_EQ(sink.total_dy, dy_at_stop);
    EXPECT_EQ(haptic_calls, 0);
}
