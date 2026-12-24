#include <gtest/gtest.h>

#include "openmapper/engine/core_engine.hpp"
#include "openmapper/remap/mapping_engine.hpp"

#include <atomic>
#include <filesystem>
#include <unordered_set>

using namespace openmapper;
using namespace openmapper::profile;
using namespace openmapper::remap;

namespace {

class MockOutputSink final : public output::IOutputSink {
public:
    void setKeyState(const std::string& key_code, bool pressed) override {
        if (pressed) held_keys.insert(key_code);
        else held_keys.erase(key_code);
    }

    void setMouseButtonState(MouseButtonId button, bool pressed) override {
        if (pressed) held_mouse.insert(static_cast<uint8_t>(button));
        else held_mouse.erase(static_cast<uint8_t>(button));
    }

    void moveMouseRelative(int32_t dx, int32_t dy) override {
        total_dx += dx;
        total_dy += dy;
    }

    void releaseAllOwned() override {
        release_all_calls++;
        held_keys.clear();
        held_mouse.clear();
    }

    size_t ownedOutputCount() const noexcept override {
        return held_keys.size() + held_mouse.size();
    }

    std::unordered_set<std::string> held_keys;
    std::unordered_set<uint8_t> held_mouse;
    int32_t total_dx = 0;
    int32_t total_dy = 0;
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
