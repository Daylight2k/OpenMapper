#include <gtest/gtest.h>

#include "openmapper/engine/core_engine.hpp"
#include "openmapper/remap/mapping_engine.hpp"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <mutex>
#include <thread>
#include <unordered_set>
#include <vector>

using namespace openmapper;
using namespace openmapper::profile;
using namespace openmapper::remap;

namespace {

class MockOutputSink final : public output::IOutputSink {
public:
    void setKeyState(const std::string& key_code, bool pressed) override {
        std::scoped_lock lock(mtx);
        if (pressed) {
            if (held_keys.insert(key_code).second) {
                key_press_order.push_back(key_code);
            }
        } else {
            held_keys.erase(key_code);
        }
    }

    void setMouseButtonState(MouseButtonId button, bool pressed) override {
        if (pressed) held_mouse.insert(static_cast<uint8_t>(button));
        else held_mouse.erase(static_cast<uint8_t>(button));
    }

    void moveMouseRelative(int32_t dx, int32_t dy) override {
        total_dx += dx;
        total_dy += dy;
        abs_dy_sum += std::abs(dy);
    }

    void releaseAllOwned() override {
        release_all_calls++;
        held_keys.clear();
        held_mouse.clear();
    }

    size_t ownedOutputCount() const noexcept override {
        return held_keys.size() + held_mouse.size();
    }

    mutable std::mutex mtx;
    std::unordered_set<std::string> held_keys;
    std::vector<std::string> key_press_order;
    std::unordered_set<uint8_t> held_mouse;
    int32_t total_dx = 0;
    int32_t total_dy = 0;
    int32_t abs_dy_sum = 0;
    int release_all_calls = 0;
};

} // namespace

TEST(MappingEngineTest, MapsButtonToKeyboardKeyAndReleases) {
    MockOutputSink sink;
    MappingEngine engine(sink);
    ASSERT_TRUE(engine.applyProfile(createDefaultDesktopProfile()).hasValue());

    ControllerState frame{};
    frame.buttons = toMask(ButtonId::BtnSouth); // Mapped to Space
    frame.timestamp_ns = 1'000'000;

    engine.processFrame(frame);
    EXPECT_TRUE(sink.held_keys.contains("Space"));

    frame.buttons = 0;
    frame.timestamp_ns = 2'000'000;
    engine.processFrame(frame);
    EXPECT_FALSE(sink.held_keys.contains("Space"));
}

TEST(MappingEngineTest, HotReloadReleasesHeldOutputs) {
    MockOutputSink sink;
    MappingEngine engine(sink);
    ASSERT_TRUE(engine.applyProfile(createDefaultDesktopProfile()).hasValue());

    ControllerState frame{};
    frame.buttons = toMask(ButtonId::BtnSouth);
    engine.processFrame(frame);
    EXPECT_EQ(sink.ownedOutputCount(), 1u);

    // Hot-reload a new profile while button is still held -> no stuck Space key
    Profile next = createDefaultDesktopProfile();
    next.id = "second-profile";
    ASSERT_TRUE(engine.applyProfile(next).hasValue());
    EXPECT_EQ(sink.ownedOutputCount(), 0u);
}

TEST(MappingEngineTest, DisconnectAndEmergencyStopReleaseAllOwned) {
    MockOutputSink sink;
    MappingEngine engine(sink);
    ASSERT_TRUE(engine.applyProfile(createDefaultDesktopProfile()).hasValue());

    ControllerState frame{};
    frame.buttons = toMask(ButtonId::BtnSouth) | toMask(ButtonId::BtnRb);
    engine.processFrame(frame);
    EXPECT_EQ(sink.ownedOutputCount(), 2u);

    engine.onDeviceDisconnected();
    EXPECT_EQ(sink.ownedOutputCount(), 0u);

    engine.processFrame(frame);
    EXPECT_EQ(sink.ownedOutputCount(), 2u);

    engine.emergencyStop();
    EXPECT_EQ(sink.ownedOutputCount(), 0u);
    EXPECT_FALSE(engine.isRemappingEnabled());

    // Subsequent frames must be ignored while stopped
    engine.processFrame(frame);
    EXPECT_EQ(sink.ownedOutputCount(), 0u);
}

TEST(CoreEngineShutdownTest, ShutdownIpcReturnsAckReleasesResourcesAndRejectsFurtherOps) {
    const auto tmp_dir = std::filesystem::temp_directory_path() / "openmapper_shutdown_test_profiles";
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);

    std::atomic<bool> callback_fired{false};
    openmapper::engine::CoreEngine core(tmp_dir, [&]() {
        callback_fired.store(true);
    });

    const auto status_before = core.handleIpcCommand("get_engine_status", nlohmann::json::object());
    EXPECT_GT(status_before.value("pid", 0u), 0u);

    const auto ack = core.handleIpcCommand("shutdown", nlohmann::json::object());
    EXPECT_TRUE(ack.value("shutdown_ack", false));
    EXPECT_TRUE(ack.value("outputs_released", false));
    EXPECT_TRUE(ack.value("loops_stopped", false));
    EXPECT_TRUE(ack.value("resources_released", false));
    EXPECT_GT(ack.value("pid", 0u), 0u);
    EXPECT_TRUE(callback_fired.load());

    // Subsequent commands after shutdown must be rejected
    const auto after = core.handleIpcCommand("apply_profile", nlohmann::json::object());
    EXPECT_TRUE(after.contains("__error"));

    std::filesystem::remove_all(tmp_dir, ec);
}

TEST(MappingEngineTest, StickMouseOrganicXYJitterDeviatesWithoutRumble) {
    MockOutputSink sink;
    MappingEngine engine(sink);

    int rumble_calls = 0;
    engine.setHapticCallback([&](float, float) { rumble_calls++; });

    // 1. Disabled -> pure horizontal stick deflection produces dead-straight X movement (abs_dy_sum == 0)
    Profile straight_prof = createDefaultDesktopProfile();
    straight_prof.layers[0].right_stick.output_mode = StickOutputMode::Mouse;
    straight_prof.layers[0].right_stick.mouse_speed = 12.0f;
    straight_prof.layers[0].right_stick.haptic_feedback = false;
    ASSERT_TRUE(engine.applyProfile(straight_prof).hasValue());

    ControllerState frame{};
    frame.right_stick = {1.0f, 0.0f};
    for (int i = 1; i <= 40; ++i) {
        frame.timestamp_ns = static_cast<uint64_t>(i) * 4'000'000ULL;
        engine.processFrame(frame);
    }
    EXPECT_GT(sink.total_dx, 0);
    EXPECT_EQ(sink.abs_dy_sum, 0);
    EXPECT_EQ(rumble_calls, 0);

    // 2. Enabled -> pure horizontal stick deflection introduces organic Y deviation, still zero controller rumble
    sink.total_dx = 0;
    sink.total_dy = 0;
    sink.abs_dy_sum = 0;
    Profile jitter_prof = straight_prof;
    jitter_prof.layers[0].right_stick.haptic_feedback = true;
    jitter_prof.layers[0].right_stick.haptic_strength = 0.5f;
    ASSERT_TRUE(engine.applyProfile(jitter_prof).hasValue());

    for (int i = 1; i <= 60; ++i) {
        frame.timestamp_ns = static_cast<uint64_t>(i) * 4'000'000ULL;
        engine.processFrame(frame);
    }
    EXPECT_GT(sink.total_dx, 0);
    EXPECT_GT(sink.abs_dy_sum, 0);
    EXPECT_EQ(rumble_calls, 0);

    // 3. Centered stick -> zero movement (no idle drift)
    sink.total_dx = 0;
    sink.abs_dy_sum = 0;
    frame.right_stick = {0.0f, 0.0f};
    for (int i = 61; i <= 80; ++i) {
        frame.timestamp_ns = static_cast<uint64_t>(i) * 4'000'000ULL;
        engine.processFrame(frame);
    }
    EXPECT_EQ(sink.total_dx, 0);
    EXPECT_EQ(sink.abs_dy_sum, 0);
}

TEST(MappingEngineTest, KeyComboMacroSequenceExecutesInOrderWithDelaysAndNoInterference) {
    MockOutputSink sink;
    MappingEngine engine(sink);

    Profile prof = createDefaultDesktopProfile();
    prof.layers[0].mappings.clear();

    // Button Y is also bound to Key "R" (released) to prove MappingEngine doesn't cut off Macro's "R"
    ButtonMapping bm_y{};
    bm_y.input = ButtonId::BtnNorth;
    ActivatorConfig act_y{};
    act_y.trigger_type = ActivatorType::SinglePress;
    act_y.action.type = ActionType::Key;
    act_y.action.key_code = "R";
    bm_y.activators.push_back(act_y);
    prof.layers[0].mappings.push_back(bm_y);

    // Button X triggers sequential combo: 3 -> (25ms) -> R -> (25ms) -> 1
    ButtonMapping bm_x{};
    bm_x.input = ButtonId::BtnWest;
    ActivatorConfig act_x{};
    act_x.trigger_type = ActivatorType::SinglePress;
    act_x.action.type = ActionType::Macro;
    act_x.action.macro_steps = {
        {MacroStepType::KeyDown, "3", 0},
        {MacroStepType::KeyUp,   "3", 20},
        {MacroStepType::KeyDown, "R", 25},
        {MacroStepType::KeyUp,   "R", 20},
        {MacroStepType::KeyDown, "1", 25},
        {MacroStepType::KeyUp,   "1", 20},
    };
    bm_x.activators.push_back(act_x);
    prof.layers[0].mappings.push_back(bm_x);

    ASSERT_TRUE(engine.applyProfile(prof).hasValue());

    // Press X and keep polling frames while macro runs (simulating real 4ms loop)
    ControllerState frame{};
    frame.buttons = toMask(ButtonId::BtnWest);
    frame.timestamp_ns = 1'000'000ULL;
    engine.processFrame(frame);

    const auto start = std::chrono::steady_clock::now();
    while (std::chrono::steady_clock::now() - start < std::chrono::milliseconds(260)) {
        frame.timestamp_ns += 5'000'000ULL;
        engine.processFrame(frame);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    // Release X
    frame.buttons = 0;
    frame.timestamp_ns += 5'000'000ULL;
    engine.processFrame(frame);

    std::scoped_lock lock(sink.mtx);
    ASSERT_EQ(sink.key_press_order.size(), 3u);
    EXPECT_EQ(sink.key_press_order[0], "3");
    EXPECT_EQ(sink.key_press_order[1], "R");
    EXPECT_EQ(sink.key_press_order[2], "1");
    EXPECT_TRUE(sink.held_keys.empty());
}
