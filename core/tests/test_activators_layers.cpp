#include <gtest/gtest.h>

#include "openmapper/activator/activator_engine.hpp"
#include "openmapper/layer/layer_manager.hpp"

using namespace openmapper;
using namespace openmapper::activator;
using namespace openmapper::profile;
using namespace openmapper::layer;

namespace {
constexpr uint64_t ms(uint64_t m) { return m * 1'000'000ULL; }
}

TEST(ActivatorTest, SinglePressImmediate) {
    ActivatorConfig cfg{};
    cfg.trigger_type = ActivatorType::SinglePress;
    ActivatorRuntimeState st{};

    EXPECT_TRUE(evaluateActivator(cfg, st, true, ms(0)));
    EXPECT_FALSE(evaluateActivator(cfg, st, false, ms(10)));
}

TEST(ActivatorTest, HoldActivatesAfterThreshold) {
    ActivatorConfig cfg{};
    cfg.trigger_type = ActivatorType::Hold;
    cfg.hold_time_ms = 200;
    ActivatorRuntimeState st{};

    EXPECT_FALSE(evaluateActivator(cfg, st, true, ms(0)));
    EXPECT_FALSE(evaluateActivator(cfg, st, true, ms(150)));
    EXPECT_TRUE(evaluateActivator(cfg, st, true, ms(200)));
    EXPECT_TRUE(evaluateActivator(cfg, st, true, ms(300)));
    EXPECT_FALSE(evaluateActivator(cfg, st, false, ms(310)));
}

TEST(ActivatorTest, DoublePressWithinWindow) {
    ActivatorConfig cfg{};
    cfg.trigger_type = ActivatorType::DoublePress;
    cfg.double_press_window_ms = 250;
    ActivatorRuntimeState st{};

    EXPECT_FALSE(evaluateActivator(cfg, st, true, ms(0)));
    EXPECT_FALSE(evaluateActivator(cfg, st, false, ms(50)));
    EXPECT_TRUE(evaluateActivator(cfg, st, true, ms(150)));
    EXPECT_FALSE(evaluateActivator(cfg, st, false, ms(200)));
}

TEST(ActivatorTest, ToggleFlipsOnRisingEdge) {
    ActivatorConfig cfg{};
    cfg.trigger_type = ActivatorType::Toggle;
    ActivatorRuntimeState st{};

    EXPECT_TRUE(evaluateActivator(cfg, st, true, ms(0)));
    EXPECT_TRUE(evaluateActivator(cfg, st, false, ms(20)));
    EXPECT_FALSE(evaluateActivator(cfg, st, true, ms(40)));
    EXPECT_FALSE(evaluateActivator(cfg, st, false, ms(60)));
}

TEST(LayerManagerTest, HoldAndToggleTransitions) {
    LayerManager lm;
    lm.reset("main");
    EXPECT_EQ(lm.activeLayerId(), "main");

    EXPECT_TRUE(lm.applyShift("combat", LayerShiftMode::Toggle, true));
    EXPECT_EQ(lm.activeLayerId(), "combat");

    // Hold overrides Toggle while held
    EXPECT_TRUE(lm.applyShift("menu", LayerShiftMode::Hold, true));
    EXPECT_EQ(lm.activeLayerId(), "menu");

    // Releasing Hold falls back to Toggle
    EXPECT_TRUE(lm.applyShift("menu", LayerShiftMode::Hold, false));
    EXPECT_EQ(lm.activeLayerId(), "combat");

    // Toggling off returns to default
    EXPECT_TRUE(lm.applyShift("combat", LayerShiftMode::Toggle, true));
    EXPECT_EQ(lm.activeLayerId(), "main");
}
