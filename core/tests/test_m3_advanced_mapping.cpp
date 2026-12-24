#include <gtest/gtest.h>

#include "openmapper/activator/activator_engine.hpp"
#include "openmapper/layer/layer_manager.hpp"
#include "openmapper/remap/mapping_engine.hpp"
#include "openmapper/virtual_device/virtual_device_manager.hpp"

#include <unordered_set>

using namespace openmapper;
using namespace openmapper::activator;
using namespace openmapper::layer;
using namespace openmapper::profile;
using namespace openmapper::remap;
using namespace openmapper::virtual_device;

namespace {

constexpr uint64_t ms(uint64_t m) { return m * 1'000'000ULL; }

class TrackingSink final : public output::IOutputSink {
public:
    void setKeyState(const std::string& key_code, bool pressed) override {
        if (pressed) held_keys.insert(key_code);
        else held_keys.erase(key_code);
    }
    void setMouseButtonState(MouseButtonId, bool) override {}
    void moveMouseRelative(int32_t, int32_t) override {}
    void releaseAllOwned() override { held_keys.clear(); }
    size_t ownedOutputCount() const noexcept override { return held_keys.size(); }

    std::unordered_set<std::string> held_keys;
};

class CaptureVirtualBackend final : public IVirtualControllerBackend {
public:
    std::string_view name() const noexcept override { return "CaptureVirtual"; }
    bool isAvailable() const noexcept override { return true; }
    bool isConnected() const noexcept override { return connected; }
    std::string statusMessage() const override { return "OK"; }
    Result<void> connect() override { connected = true; return Result<void>::ok(); }
    void disconnect() override { connected = false; }
    Result<void> submitReport(const VirtualControllerState& st) override {
        last_report = translateToXbox360Report(st);
        return Result<void>::ok();
    }
    void setRumbleCallback(RumbleCallback) override {}

    bool connected = false;
    Xbox360Report last_report{};
};

} // namespace

TEST(M3AdvancedMappingTest, TriplePressAndReleaseActivators) {
    ActivatorConfig triple{};
    triple.trigger_type = ActivatorType::TriplePress;
    triple.double_press_window_ms = 250;
    ActivatorRuntimeState st{};

    EXPECT_FALSE(evaluateActivator(triple, st, true, ms(0)));
    EXPECT_FALSE(evaluateActivator(triple, st, false, ms(30)));
    EXPECT_FALSE(evaluateActivator(triple, st, true, ms(100)));
    EXPECT_FALSE(evaluateActivator(triple, st, false, ms(130)));
    EXPECT_TRUE(evaluateActivator(triple, st, true, ms(220)));
    EXPECT_FALSE(evaluateActivator(triple, st, false, ms(260)));

    ActivatorConfig rel{};
    rel.trigger_type = ActivatorType::Release;
    ActivatorRuntimeState rel_st{};
    EXPECT_FALSE(evaluateActivator(rel, rel_st, true, ms(0)));
    EXPECT_FALSE(evaluateActivator(rel, rel_st, true, ms(50)));
    EXPECT_TRUE(evaluateActivator(rel, rel_st, false, ms(100)));  // Rising pulse on falling edge
    EXPECT_FALSE(evaluateActivator(rel, rel_st, false, ms(110))); // Pulse clears next frame
}

TEST(M3AdvancedMappingTest, PersistentLayerPriorityStack) {
    LayerManager lm;
    lm.reset("main");

    // Persistent switches base layer permanently
    EXPECT_TRUE(lm.applyShift("vehicle", LayerShiftMode::Persistent, true));
    EXPECT_EQ(lm.activeLayerId(), "vehicle");

    // Toggle overlays Persistent
    EXPECT_TRUE(lm.applyShift("combat", LayerShiftMode::Toggle, true));
    EXPECT_EQ(lm.activeLayerId(), "combat");

    // Hold overlays Toggle
    EXPECT_TRUE(lm.applyShift("menu", LayerShiftMode::Hold, true));
    EXPECT_EQ(lm.activeLayerId(), "menu");

    // Release Hold -> back to Toggle
    EXPECT_TRUE(lm.applyShift("menu", LayerShiftMode::Hold, false));
    EXPECT_EQ(lm.activeLayerId(), "combat");

    // Toggle off -> back to Persistent ("vehicle"), NOT "main"
    EXPECT_TRUE(lm.applyShift("combat", LayerShiftMode::Toggle, true));
    EXPECT_EQ(lm.activeLayerId(), "vehicle");
}

TEST(M3AdvancedMappingTest, HigherPriorityActivatorCancelsLowerOnSameInput) {
    TrackingSink sink;
    MappingEngine engine(sink);

    Profile p{};
    p.schema_version = kCurrentSchemaVersion;
    p.id = "priority-test";
    p.name = "Priority Test";
    p.default_layer_id = "main";

    Layer l{};
    l.id = "main";
    l.name = "Main";

    // Low priority SinglePress -> Space; High priority Hold (200ms) -> E (cancels lower!)
    ActivatorConfig single{};
    single.trigger_type = ActivatorType::SinglePress;
    single.priority = 1;
    single.action = Action{ActionType::Key, "Space"};

    ActivatorConfig hold{};
    hold.trigger_type = ActivatorType::Hold;
    hold.hold_time_ms = 200;
    hold.priority = 10;
    hold.cancels_lower_priority = true;
    hold.action = Action{ActionType::Key, "E"};

    l.mappings.push_back(ButtonMapping{ButtonId::BtnSouth, {single, hold}});
    p.layers.push_back(std::move(l));

    ASSERT_TRUE(engine.applyProfile(std::move(p)).hasValue());

    ControllerState f{};
    f.buttons = toMask(ButtonId::BtnSouth);

    // Before 200ms: SinglePress active (Space), Hold not yet active
    f.timestamp_ns = ms(0);
    engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.contains("Space"));
    EXPECT_FALSE(sink.held_keys.contains("E"));

    // At 250ms: Hold activates (E) and cancels SinglePress (Space released!)
    f.timestamp_ns = ms(250);
    engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.contains("E"));
    EXPECT_FALSE(sink.held_keys.contains("Space"));
}

TEST(M3AdvancedMappingTest, VirtualAxisAndProfileSwitchActionsWorkEndToEnd) {
    auto vbackend = std::make_unique<CaptureVirtualBackend>();
    auto* raw_vbackend = vbackend.get();
    VirtualDeviceManager vdm(std::move(vbackend));
    ASSERT_TRUE(vdm.ensureConnected().hasValue());

    TrackingSink sink;
    MappingEngine engine(sink, &vdm);

    std::string switched_to;
    engine.setProfileSwitchCallback([&](const std::string& pid) { switched_to = pid; });

    Profile p{};
    p.schema_version = kCurrentSchemaVersion;
    p.id = "m3-actions";
    p.name = "M3 Actions";
    p.output_mode = OutputMode::Hybrid;
    p.default_layer_id = "main";

    Layer l{};
    l.id = "main";
    l.name = "Main";

    Action vaxis{};
    vaxis.type = ActionType::VirtualAxis;
    vaxis.virtual_axis = VirtualAxisId::RightTrigger;
    vaxis.axis_value = 0.8f;

    Action pswitch{};
    pswitch.type = ActionType::ProfileSwitch;
    pswitch.target_profile_id = "fps-profile";

    l.mappings.push_back(ButtonMapping{
        ButtonId::BtnRb,
        {ActivatorConfig{ActivatorType::SinglePress, 300, 300, 80, vaxis}}
    });
    l.mappings.push_back(ButtonMapping{
        ButtonId::BtnSelect,
        {ActivatorConfig{ActivatorType::SinglePress, 300, 300, 80, pswitch}}
    });
    p.layers.push_back(std::move(l));

    // Verify JSON round-trip preserves all M3 fields
    const auto j = toJson(p);
    const auto parsed = fromJson(j);
    ASSERT_TRUE(parsed.hasValue());
    ASSERT_TRUE(engine.applyProfile(parsed.value()).hasValue());

    ControllerState f{};
    f.buttons = toMask(ButtonId::BtnRb);
    f.timestamp_ns = ms(10);
    engine.processFrame(f);
    EXPECT_NEAR(raw_vbackend->last_report.right_trigger, 204, 2);

    f.buttons = toMask(ButtonId::BtnSelect);
    f.timestamp_ns = ms(20);
    engine.processFrame(f);
    EXPECT_EQ(switched_to, "fps-profile");
}
