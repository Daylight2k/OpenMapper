#include <gtest/gtest.h>

#include "openmapper/analog/stick_processor.hpp"
#include "openmapper/normalize/input_normalizer.hpp"
#include "openmapper/profile/profile.hpp"
#include "openmapper/remap/mapping_engine.hpp"
#include "openmapper/sensors/gyro_processor.hpp"
#include "openmapper/sensors/touchpad_processor.hpp"

#include <array>
#include <unordered_set>

using namespace openmapper;
using namespace openmapper::analog;
using namespace openmapper::normalize;
using namespace openmapper::profile;
using namespace openmapper::remap;
using namespace openmapper::sensors;

namespace {

constexpr uint64_t ms(uint64_t m) { return m * 1'000'000ULL; }

class SensorTestSink final : public output::IOutputSink {
public:
    void setKeyState(const std::string& key_code, bool pressed) override {
        if (pressed) held_keys.insert(key_code);
        else held_keys.erase(key_code);
    }
    void setMouseButtonState(MouseButtonId, bool) override {}
    void moveMouseRelative(int32_t dx, int32_t dy) override {
        total_dx += dx;
        total_dy += dy;
    }
    void releaseAllOwned() override { held_keys.clear(); }
    size_t ownedOutputCount() const noexcept override { return held_keys.size(); }

    std::unordered_set<std::string> held_keys;
    int32_t total_dx = 0;
    int32_t total_dy = 0;
};

} // namespace

TEST(M5AnalogSensorsTest, AntiDeadzoneSmoothingAndTriggerZones) {
    StickConfig cfg{};
    cfg.inner_deadzone = 0.10f;
    cfg.outer_deadzone = 1.00f;
    cfg.anti_deadzone = 0.25f;

    // Inside inner deadzone -> 0
    EXPECT_FLOAT_EQ(processStick({0.05f, 0.0f}, cfg).x, 0.0f);
    // Just outside inner deadzone -> lifted to >= anti_deadzone (0.25)
    const auto lifted = processStick({0.11f, 0.0f}, cfg);
    EXPECT_GE(lifted.x, 0.25f);
    EXPECT_LT(lifted.x, 0.30f);

    // EMA StickSmoother
    StickSmoother smoother;
    EXPECT_FLOAT_EQ(smoother.update({0.0f, 0.0f}, 0.5f).x, 0.0f);
    EXPECT_NEAR(smoother.update({1.0f, 0.0f}, 0.5f).x, 0.5f, 0.001f);
    EXPECT_NEAR(smoother.update({1.0f, 0.0f}, 0.5f).x, 0.75f, 0.001f);

    // Dual-stage Trigger Zones
    TriggerConfig tcfg{};
    tcfg.soft_pull_threshold = 0.35f;
    tcfg.full_pull_threshold = 0.85f;
    EXPECT_EQ(evaluateTriggerZone(0.20f, tcfg), TriggerZone::None);
    EXPECT_EQ(evaluateTriggerZone(0.50f, tcfg), TriggerZone::SoftPull);
    EXPECT_EQ(evaluateTriggerZone(0.90f, tcfg), TriggerZone::FullPull);
}

TEST(M5AnalogSensorsTest, FlickStickInitialSweepAndContinuousSpin) {
    FlickStickProcessor flick;
    FlickStickConfig cfg{};
    cfg.engage_threshold = 0.75f;
    cfg.counts_per_360 = 1600.0f; // 90 deg = 400 counts
    cfg.flick_time_ms = 100.0f;

    // Flick directly right (+X = 90 degrees) over 100ms in 10ms steps
    int32_t total_dx = 0;
    for (uint64_t t = 10; t <= 120; t += 10) {
        total_dx += flick.update({1.0f, 0.0f}, ms(t), cfg);
    }
    EXPECT_TRUE(flick.isEngaged());
    EXPECT_NEAR(total_dx, 400, 15);

    // Rotate 90 deg further clockwise to down (0, -1) -> another ~400 counts
    int32_t spin_dx = flick.update({0.0f, -1.0f}, ms(130), cfg);
    EXPECT_NEAR(spin_dx, 400, 5);

    // Release to center -> disengages with 0 snap-back
    int32_t release_dx = flick.update({0.0f, 0.0f}, ms(140), cfg);
    EXPECT_FALSE(flick.isEngaged());
    EXPECT_EQ(release_dx, 0);
}

TEST(M5AnalogSensorsTest, GyroCalibratorEliminatesDriftAndActivationGatesOutput) {
    GyroProcessor gp;
    GyroConfig cfg{};
    cfg.output_mode = GyroOutputMode::Mouse;
    cfg.activation_button = ButtonId::BtnLt;
    cfg.deadzone_dps = 0.5f;
    cfg.smoothing = 0.0f;
    cfg.counts_per_degree = 2.0f;

    // Feed 64 stationary samples with constant drift bias (yaw=2.5, pitch=-1.5)
    for (int i = 0; i < 64; ++i) {
        gp.calibrator().addSample(GyroState{-1.5f, 2.5f, 0.0f});
    }
    ASSERT_TRUE(gp.calibrator().isCalibrated());

    // Stationary biased sample after calibration -> zero drift!
    auto rest = gp.update(GyroState{-1.5f, 2.5f, 0.0f}, toMask(ButtonId::BtnLt), ms(10), cfg);
    EXPECT_TRUE(rest.active);
    EXPECT_EQ(rest.mouse_dx, 0);
    EXPECT_EQ(rest.mouse_dy, 0);

    // Without activation button (BtnLt not held) -> inactive even with strong motion
    auto gated = gp.update(GyroState{-1.5f, 92.5f, 0.0f}, 0, ms(20), cfg);
    EXPECT_FALSE(gated.active);
    EXPECT_EQ(gated.mouse_dx, 0);

    // With BtnLt held: net yaw = 90 dps over 100ms (10 steps of 10ms) = 9 deg * 2 counts/deg = ~18 counts
    int32_t sum_dx = 0;
    for (uint64_t t = 30; t <= 120; t += 10) {
        auto out = gp.update(GyroState{-1.5f, 92.5f, 0.0f}, toMask(ButtonId::BtnLt), ms(t), cfg);
        sum_dx += out.mouse_dx;
    }
    EXPECT_NEAR(sum_dx, 18, 2);
}

TEST(M5AnalogSensorsTest, TouchpadMouseStickMultiZoneSwipeAndDualSenseParsing) {
    // 1. Verify DualSense USB report parses touchpad finger 0 coordinates
    std::array<uint8_t, 64> ds{};
    ds[0] = 0x01;
    // Touchpad finger 0 at body[32..35] -> report[33..36]
    // Active (bit 7 = 0), contact_id = 3, x = 960 (0x3C0), y = 540 (0x21C)
    ds[33] = 0x03;
    ds[34] = 0xC0;               // x low 8 bits
    ds[35] = 0xC3;               // x high 4 bits (0x3) | y low 4 bits (0xC << 4)
    ds[36] = 0x21;               // y high 8 bits
    auto parsed_ds = normalizeDualSenseUsb(ds, ms(1));
    ASSERT_TRUE(parsed_ds.hasValue());
    ASSERT_TRUE(parsed_ds.value().touchpad.has_value());
    EXPECT_TRUE(parsed_ds.value().touchpad->active);
    EXPECT_NEAR(parsed_ds.value().touchpad->x, 0.5f, 0.01f);
    EXPECT_NEAR(parsed_ds.value().touchpad->y, 0.5f, 0.01f);

    // 2. TouchpadProcessor: Mouse + MultiZone + Swipe
    TouchpadProcessor tp;
    TouchpadConfig cfg{};
    cfg.output_mode = TouchpadOutputMode::Mouse;
    cfg.mouse_sensitivity = 200.0f;
    cfg.swipe_threshold = 0.25f;
    cfg.split_four_zones = true;

    auto t0 = tp.update(TouchPoint{true, 1, 0.20f, 0.20f}, cfg);
    EXPECT_EQ(t0.active_zone, TouchpadZone::TopLeft);
    EXPECT_EQ(t0.mouse_dx, 0);

    auto t1 = tp.update(TouchPoint{true, 1, 0.60f, 0.20f}, cfg);
    EXPECT_EQ(t1.active_zone, TouchpadZone::TopRight);
    EXPECT_EQ(t1.mouse_dx, 80); // 0.40 * 200
    EXPECT_EQ(t1.swipe, TouchpadSwipe::Right);

    // 3. Touchpad-to-Stick
    cfg.output_mode = TouchpadOutputMode::VirtualRightStick;
    auto t2 = tp.update(TouchPoint{true, 2, 1.0f, 0.0f}, cfg);
    EXPECT_NEAR(t2.stick.x, 1.0f, 0.01f);
    EXPECT_NEAR(t2.stick.y, 1.0f, 0.01f);
}

TEST(M5AnalogSensorsTest, MappingEngineIntegratesM5SensorsAndProfileRoundTrip) {
    SensorTestSink sink;
    MappingEngine engine(sink);

    Profile p{};
    p.schema_version = kCurrentSchemaVersion;
    p.id = "m5-sensors";
    p.name = "M5 Sensors";
    p.default_layer_id = "main";

    Layer l{};
    l.id = "main";
    l.name = "Main";
    l.mappings.push_back(ButtonMapping{
        ButtonId::BtnSouth,
        {ActivatorConfig{ActivatorType::SinglePress, 300, 300, 80, Action{ActionType::Key, "Space"}}}
    });
    l.right_stick.output_mode = StickOutputMode::FlickStick;
    l.right_stick.config.anti_deadzone = 0.15f;
    l.right_stick.config.smoothing = 0.20f;
    l.gyro.output_mode = GyroOutputMode::Mouse;
    l.gyro.activation_button = ButtonId::None;
    l.gyro.smoothing = 0.0f;
    l.gyro.counts_per_degree = 2.0f;
    l.touchpad.output_mode = TouchpadOutputMode::Mouse;
    l.touchpad.mouse_sensitivity = 100.0f;
    p.layers.push_back(std::move(l));

    // Verify full M5 profile JSON round-trip
    const auto parsed = fromJson(toJson(p));
    ASSERT_TRUE(parsed.hasValue());
    EXPECT_EQ(parsed.value().layers[0].right_stick.output_mode, StickOutputMode::FlickStick);
    EXPECT_NEAR(parsed.value().layers[0].right_stick.config.anti_deadzone, 0.15f, 0.001f);
    EXPECT_EQ(parsed.value().layers[0].gyro.output_mode, GyroOutputMode::Mouse);
    EXPECT_EQ(parsed.value().layers[0].touchpad.output_mode, TouchpadOutputMode::Mouse);

    ASSERT_TRUE(engine.applyProfile(parsed.value()).hasValue());

    // Process frame with simultaneous button + gyro + touchpad -> zero interference
    ControllerState f{};
    f.buttons = toMask(ButtonId::BtnSouth);
    f.gyro = GyroState{0.0f, 100.0f, 0.0f};
    f.touchpad = TouchPoint{true, 1, 0.2f, 0.5f};
    f.timestamp_ns = ms(10);
    engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.contains("Space"));

    f.touchpad = TouchPoint{true, 1, 0.5f, 0.5f};
    f.timestamp_ns = ms(30);
    engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.contains("Space"));
    EXPECT_GT(sink.total_dx, 25); // Both touchpad (+30) and gyro contributed cleanly
}
