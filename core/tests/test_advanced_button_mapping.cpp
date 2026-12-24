#include <gtest/gtest.h>

#include "openmapper/activator/activator_engine.hpp"
#include "openmapper/profile/profile.hpp"
#include "openmapper/remap/mapping_engine.hpp"

#include <string>
#include <unordered_set>
#include <vector>

using namespace openmapper;
using namespace openmapper::activator;
using namespace openmapper::profile;
using namespace openmapper::remap;

namespace {

constexpr uint64_t ms(uint64_t m) { return m * 1'000'000ULL; }

struct KeyEvent {
    std::string key;
    bool down;
};

class EventRecordingSink final : public output::IOutputSink {
public:
    void setKeyState(const std::string& key_code, bool pressed) override {
        const bool was_down = held_keys.contains(key_code);
        if (pressed == was_down) return;
        if (pressed) held_keys.insert(key_code);
        else held_keys.erase(key_code);
        events.push_back(KeyEvent{key_code, pressed});
    }
    void setMouseButtonState(MouseButtonId, bool) override {}
    void moveMouseRelative(int32_t, int32_t) override {}
    void releaseAllOwned() override {
        for (const auto& k : held_keys) events.push_back(KeyEvent{k, false});
        held_keys.clear();
    }
    size_t ownedOutputCount() const noexcept override { return held_keys.size(); }

    int countKeyDown(const std::string& key) const {
        int c = 0;
        for (const auto& e : events) if (e.key == key && e.down) ++c;
        return c;
    }

    std::unordered_set<std::string> held_keys;
    std::vector<KeyEvent> events;
};

Profile makeProfileWithButton(ButtonId btn, std::vector<ActivatorConfig> activators) {
    Profile p{};
    p.schema_version = kCurrentSchemaVersion;
    p.id = "adv-btn-test";
    p.name = "Advanced Button Test";
    p.default_layer_id = "main";
    Layer l{};
    l.id = "main";
    l.name = "Main";
    l.mappings.push_back(ButtonMapping{btn, std::move(activators)});
    p.layers.push_back(std::move(l));
    return p;
}

ActivatorConfig makeClick(const std::string& key, uint32_t pulse_ms = 35) {
    ActivatorConfig c{};
    c.trigger_type = ActivatorType::SinglePress;
    c.click_pulse_ms = pulse_ms;
    c.action = Action{ActionType::Key, key};
    return c;
}

ActivatorConfig makeHold(const std::string& key, uint32_t hold_ms = 500) {
    ActivatorConfig c{};
    c.trigger_type = ActivatorType::Hold;
    c.hold_time_ms = hold_ms;
    c.action = Action{ActionType::Key, key};
    return c;
}

ActivatorConfig makeDouble(const std::string& key, uint32_t interval_ms = 250) {
    ActivatorConfig c{};
    c.trigger_type = ActivatorType::DoublePress;
    c.double_press_window_ms = interval_ms;
    c.action = Action{ActionType::Key, key};
    return c;
}

ActivatorConfig makeTriple(const std::string& key, uint32_t interval_ms = 250) {
    ActivatorConfig c{};
    c.trigger_type = ActivatorType::TriplePress;
    c.double_press_window_ms = interval_ms;
    c.action = Action{ActionType::Key, key};
    return c;
}

} // namespace

// §2.1: Only Click -> direct press/hold/release with 0ms latency
TEST(AdvancedButtonMappingTest, SingleClickOnlyMirrorsPhysicalHoldAndRelease) {
    EventRecordingSink sink;
    MappingEngine engine(sink);
    ASSERT_TRUE(engine.applyProfile(makeProfileWithButton(ButtonId::BtnWest, {makeClick("E")})).hasValue());

    ControllerState f{};
    f.buttons = toMask(ButtonId::BtnWest);
    f.timestamp_ns = ms(0);
    engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.contains("E"));

    // Still held at 1000ms -> stays held, no duplicate KeyDown
    f.timestamp_ns = ms(1000);
    engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.contains("E"));
    EXPECT_EQ(sink.countKeyDown("E"), 1);

    // Released -> immediately KeyUp(E)
    f.buttons = 0;
    f.timestamp_ns = ms(1010);
    engine.processFrame(f);
    EXPECT_FALSE(sink.held_keys.contains("E"));
}

// §2.2: Click + Hold (500ms) -> short tap fires E on release; hold >= 500ms fires F only, NEVER E!
TEST(AdvancedButtonMappingTest, ClickPlusHoldShortTapAndHoldThresholdNeverOverlap) {
    EventRecordingSink sink;
    MappingEngine engine(sink);
    ASSERT_TRUE(engine.applyProfile(makeProfileWithButton(
        ButtonId::BtnWest, {makeClick("E", 35), makeHold("F", 500)}
    )).hasValue());

    ControllerState f{};
    // 1. Short tap: press at 0ms, release at 200ms (< 500ms) -> E fires on release, F never fires
    f.buttons = toMask(ButtonId::BtnWest);
    f.timestamp_ns = ms(0);
    engine.processFrame(f);
    EXPECT_FALSE(sink.held_keys.contains("E")); // Must NOT fire E while waiting for Hold!
    EXPECT_FALSE(sink.held_keys.contains("F"));

    f.buttons = 0;
    f.timestamp_ns = ms(200);
    engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.contains("E"));
    EXPECT_EQ(sink.countKeyDown("F"), 0);

    // Pulse completes after 35ms
    f.timestamp_ns = ms(240);
    engine.processFrame(f);
    EXPECT_FALSE(sink.held_keys.contains("E"));

    // 2. Hold: press at 1000ms, hold to 1500ms -> F fires, E is NEVER sent!
    sink.events.clear();
    f.buttons = toMask(ButtonId::BtnWest);
    f.timestamp_ns = ms(1000);
    engine.processFrame(f);
    f.timestamp_ns = ms(1499); // 1ms before threshold
    engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.empty());

    f.timestamp_ns = ms(1500); // exact threshold
    engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.contains("F"));
    EXPECT_EQ(sink.countKeyDown("E"), 0);

    // Continued hold at 2000ms -> F held, no repeat
    f.timestamp_ns = ms(2000);
    engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.contains("F"));
    EXPECT_EQ(sink.countKeyDown("F"), 1);

    // Release at 2100ms -> F released, E STILL never sent!
    f.buttons = 0;
    f.timestamp_ns = ms(2100);
    engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.empty());
    EXPECT_EQ(sink.countKeyDown("E"), 0);
}

// §2.3: Click + Double Click (250ms)
TEST(AdvancedButtonMappingTest, ClickPlusDoubleClickSeparatesCleanly) {
    EventRecordingSink sink;
    MappingEngine engine(sink);
    ASSERT_TRUE(engine.applyProfile(makeProfileWithButton(
        ButtonId::BtnWest, {makeClick("E", 35), makeDouble("G", 250)}
    )).hasValue());

    ControllerState f{};
    // 1. Single tap -> waits until > 250ms after release, then fires E only
    f.buttons = toMask(ButtonId::BtnWest); f.timestamp_ns = ms(0); engine.processFrame(f);
    f.buttons = 0; f.timestamp_ns = ms(50); engine.processFrame(f);
    f.timestamp_ns = ms(290); engine.processFrame(f);
    EXPECT_EQ(sink.countKeyDown("E"), 0); // still within 250ms window (50 + 250 = 300)

    f.timestamp_ns = ms(310); engine.processFrame(f);
    EXPECT_EQ(sink.countKeyDown("E"), 1);
    EXPECT_EQ(sink.countKeyDown("G"), 0);

    f.timestamp_ns = ms(360); engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.empty());

    // 2. Double tap within 250ms -> fires G only, NEVER E!
    sink.events.clear();
    f.buttons = toMask(ButtonId::BtnWest); f.timestamp_ns = ms(1000); engine.processFrame(f);
    f.buttons = 0; f.timestamp_ns = ms(1050); engine.processFrame(f);
    f.buttons = toMask(ButtonId::BtnWest); f.timestamp_ns = ms(1180); engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.contains("G"));
    EXPECT_EQ(sink.countKeyDown("E"), 0);

    f.buttons = 0; f.timestamp_ns = ms(1250); engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.empty());
    EXPECT_EQ(sink.countKeyDown("E"), 0);
    EXPECT_EQ(sink.countKeyDown("G"), 1);
}

// §2.4: Click + Double + Triple Click -> strict mutual exclusion
TEST(AdvancedButtonMappingTest, ClickDoubleTripleStrictPriorityNoOverlap) {
    EventRecordingSink sink;
    MappingEngine engine(sink);
    ASSERT_TRUE(engine.applyProfile(makeProfileWithButton(
        ButtonId::BtnWest, {makeClick("E", 35), makeDouble("G", 250), makeTriple("H", 250)}
    )).hasValue());

    ControllerState f{};
    // 3 quick taps -> ONLY H fires!
    f.buttons = toMask(ButtonId::BtnWest); f.timestamp_ns = ms(0); engine.processFrame(f);
    f.buttons = 0; f.timestamp_ns = ms(40); engine.processFrame(f);
    f.buttons = toMask(ButtonId::BtnWest); f.timestamp_ns = ms(120); engine.processFrame(f);
    f.buttons = 0; f.timestamp_ns = ms(160); engine.processFrame(f);
    f.buttons = toMask(ButtonId::BtnWest); f.timestamp_ns = ms(240); engine.processFrame(f);

    EXPECT_TRUE(sink.held_keys.contains("H"));
    EXPECT_EQ(sink.countKeyDown("E"), 0);
    EXPECT_EQ(sink.countKeyDown("G"), 0);
    EXPECT_EQ(sink.countKeyDown("H"), 1);

    f.buttons = 0; f.timestamp_ns = ms(300); engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.empty());

    // 2 taps + timeout -> ONLY G fires!
    sink.events.clear();
    f.buttons = toMask(ButtonId::BtnWest); f.timestamp_ns = ms(1000); engine.processFrame(f);
    f.buttons = 0; f.timestamp_ns = ms(1040); engine.processFrame(f);
    f.buttons = toMask(ButtonId::BtnWest); f.timestamp_ns = ms(1120); engine.processFrame(f);
    f.buttons = 0; f.timestamp_ns = ms(1160); engine.processFrame(f);
    f.timestamp_ns = ms(1420); engine.processFrame(f);

    EXPECT_EQ(sink.countKeyDown("G"), 1);
    EXPECT_EQ(sink.countKeyDown("E"), 0);
    EXPECT_EQ(sink.countKeyDown("H"), 0);
}

// §2.5 + §9 Safety: Click + Hold + Double coexistence, profile switch during pending Click, disconnect during Hold, two sources sharing 1 key
TEST(AdvancedButtonMappingTest, CoexistenceSafetyAndMultiSourceOwnership) {
    EventRecordingSink sink;
    MappingEngine engine(sink);

    Profile p = makeProfileWithButton(
        ButtonId::BtnWest, {makeClick("E", 35), makeHold("F", 500), makeDouble("G", 250)}
    );
    // Add second source (BtnNorth) also mapped to F -> verify shared key ownership
    p.layers[0].mappings.push_back(ButtonMapping{ButtonId::BtnNorth, {makeClick("F")}});
    ASSERT_TRUE(engine.applyProfile(p).hasValue());

    ControllerState f{};
    // Hold BtnWest -> F active; also press BtnNorth -> release BtnWest -> F MUST remain held!
    f.buttons = toMask(ButtonId::BtnWest); f.timestamp_ns = ms(0); engine.processFrame(f);
    f.timestamp_ns = ms(500); engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.contains("F"));

    f.buttons = toMask(ButtonId::BtnWest) | toMask(ButtonId::BtnNorth);
    f.timestamp_ns = ms(520); engine.processFrame(f);
    f.buttons = toMask(ButtonId::BtnNorth); // release BtnWest while BtnNorth still held
    f.timestamp_ns = ms(540); engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.contains("F"));

    // Disconnect during hold -> immediately releases F!
    engine.onDeviceDisconnected();
    EXPECT_TRUE(sink.held_keys.empty());

    // Profile switch while Click is pending in WaitingNextTap -> stale Click must NEVER fire!
    sink.events.clear();
    f.buttons = toMask(ButtonId::BtnWest); f.timestamp_ns = ms(2000); engine.processFrame(f);
    f.buttons = 0; f.timestamp_ns = ms(2050); engine.processFrame(f); // now WaitingNextTap
    ASSERT_TRUE(engine.applyProfile(makeProfileWithButton(ButtonId::BtnSouth, {makeClick("Space")})).hasValue());

    f.timestamp_ns = ms(2400); // past old 250ms window
    engine.processFrame(f);
    EXPECT_EQ(sink.countKeyDown("E"), 0);
    EXPECT_TRUE(sink.held_keys.empty());
}

// Phase C: Backward compatibility & threshold validation
TEST(AdvancedButtonMappingTest, ProfileRoundTripAndThresholdValidation) {
    // 1. Old single-Click profile JSON without click_pulse_ms loads cleanly without adding extra activators
    nlohmann::json old_profile = toJson(createDefaultDesktopProfile());
    old_profile["layers"][0]["mappings"][0]["activators"][0].erase("click_pulse_ms");
    auto parsed_old = fromJson(old_profile);
    ASSERT_TRUE(parsed_old.hasValue());
    ASSERT_EQ(parsed_old.value().layers[0].mappings[0].activators.size(), 1u);
    EXPECT_EQ(parsed_old.value().layers[0].mappings[0].activators[0].click_pulse_ms, 35u);

    // 2. Multi-activator profile preserves custom ms settings across JSON round-trip
    Profile multi = makeProfileWithButton(
        ButtonId::BtnWest,
        {makeClick("E", 45), makeHold("F", 650), makeDouble("G", 220), makeTriple("H", 280)}
    );
    auto parsed_multi = fromJson(toJson(multi));
    ASSERT_TRUE(parsed_multi.hasValue());
    const auto& acts = parsed_multi.value().layers[0].mappings[0].activators;
    ASSERT_EQ(acts.size(), 4u);
    EXPECT_EQ(acts[0].click_pulse_ms, 45u);
    EXPECT_EQ(acts[1].hold_time_ms, 650u);
    EXPECT_EQ(acts[2].double_press_window_ms, 220u);
    EXPECT_EQ(acts[3].double_press_window_ms, 280u);
    EXPECT_TRUE(validateProfile(parsed_multi.value()).valid);

    // 3. Invalid threshold values rejected by validator
    Profile bad_hold = makeProfileWithButton(ButtonId::BtnWest, {makeHold("F", 10)});
    EXPECT_FALSE(validateProfile(bad_hold).valid);

    Profile bad_interval = makeProfileWithButton(ButtonId::BtnWest, {makeDouble("G", 5000)});
    EXPECT_FALSE(validateProfile(bad_interval).valid);

    Profile dup_act = makeProfileWithButton(ButtonId::BtnWest, {makeClick("E"), makeClick("F")});
    EXPECT_FALSE(validateProfile(dup_act).valid);
}

TEST(AdvancedButtonMappingTest, DoubleHoldClickThenHoldWorksWithoutOverlappingClickOrDouble) {
    EventRecordingSink sink;
    MappingEngine engine(sink);

    ActivatorConfig dhold{};
    dhold.trigger_type = ActivatorType::DoubleHold;
    dhold.double_press_window_ms = 250;
    dhold.hold_time_ms = 400;
    dhold.action = Action{ActionType::Key, "H"};

    Profile p = makeProfileWithButton(
        ButtonId::BtnWest, {makeClick("E", 35), makeHold("F", 500), makeDouble("G", 250), dhold}
    );
    auto parsed = fromJson(toJson(p));
    ASSERT_TRUE(parsed.hasValue());
    ASSERT_TRUE(engine.applyProfile(parsed.value()).hasValue());

    ControllerState f{};
    // 1. Tap 1 (0..40ms), then press & HOLD tap 2 (120..600ms) -> ONLY H activates at 520ms, NEVER E/F/G!
    f.buttons = toMask(ButtonId::BtnWest); f.timestamp_ns = ms(0); engine.processFrame(f);
    f.buttons = 0; f.timestamp_ns = ms(40); engine.processFrame(f);
    f.buttons = toMask(ButtonId::BtnWest); f.timestamp_ns = ms(120); engine.processFrame(f);
    f.timestamp_ns = ms(500); engine.processFrame(f); // 380ms < 400ms
    EXPECT_TRUE(sink.held_keys.empty());

    f.timestamp_ns = ms(520); engine.processFrame(f); // 400ms exact threshold -> H held!
    EXPECT_TRUE(sink.held_keys.contains("H"));
    EXPECT_EQ(sink.countKeyDown("E"), 0);
    EXPECT_EQ(sink.countKeyDown("F"), 0);
    EXPECT_EQ(sink.countKeyDown("G"), 0);

    // Release -> H cleanly released
    f.buttons = 0; f.timestamp_ns = ms(600); engine.processFrame(f);
    EXPECT_TRUE(sink.held_keys.empty());

    // 2. Quick double tap (tap 2 released at 100ms < 400ms) -> ONLY G (Double Click) fires, NEVER H!
    sink.events.clear();
    f.buttons = toMask(ButtonId::BtnWest); f.timestamp_ns = ms(1000); engine.processFrame(f);
    f.buttons = 0; f.timestamp_ns = ms(1040); engine.processFrame(f);
    f.buttons = toMask(ButtonId::BtnWest); f.timestamp_ns = ms(1120); engine.processFrame(f);
    f.buttons = 0; f.timestamp_ns = ms(1200); engine.processFrame(f);
    EXPECT_EQ(sink.countKeyDown("G"), 1);
    EXPECT_EQ(sink.countKeyDown("H"), 0);
    EXPECT_EQ(sink.countKeyDown("E"), 0);
}
