#include <gtest/gtest.h>

#include "openmapper/analog/stick_processor.hpp"

using namespace openmapper;
using namespace openmapper::analog;

TEST(AnalogTest, InnerAndOuterDeadzoneClamping) {
    StickConfig cfg{};
    cfg.inner_deadzone = 0.10f;
    cfg.outer_deadzone = 0.90f;
    cfg.curve_type = ResponseCurveType::Linear;

    // Inside inner deadzone -> zero
    auto s0 = processStick(StickState{0.05f, 0.05f}, cfg);
    EXPECT_FLOAT_EQ(s0.x, 0.0f);
    EXPECT_FLOAT_EQ(s0.y, 0.0f);

    // Midpoint between 0.10 and 0.90 -> 0.50
    auto s_mid = processStick(StickState{0.50f, 0.0f}, cfg);
    EXPECT_NEAR(s_mid.x, 0.50f, 1e-4f);
    EXPECT_NEAR(s_mid.y, 0.0f, 1e-4f);

    // Beyond outer deadzone -> 1.0
    auto s_max = processStick(StickState{0.95f, 0.0f}, cfg);
    EXPECT_NEAR(s_max.x, 1.0f, 1e-4f);
}

TEST(AnalogTest, ResponseCurvesMatchReferencePoints) {
    StickConfig linear{};
    linear.curve_type = ResponseCurveType::Linear;
    EXPECT_FLOAT_EQ(evaluateCurve(0.5f, linear), 0.5f);

    StickConfig smooth{};
    smooth.curve_type = ResponseCurveType::Smooth;
    EXPECT_FLOAT_EQ(evaluateCurve(0.0f, smooth), 0.0f);
    EXPECT_FLOAT_EQ(evaluateCurve(0.5f, smooth), 0.5f);
    EXPECT_FLOAT_EQ(evaluateCurve(1.0f, smooth), 1.0f);
    EXPECT_LT(evaluateCurve(0.25f, smooth), 0.25f);

    StickConfig aggressive{};
    aggressive.curve_type = ResponseCurveType::Aggressive;
    EXPECT_GT(evaluateCurve(0.25f, aggressive), 0.25f);

    StickConfig bezier{};
    bezier.curve_type = ResponseCurveType::CustomBezier;
    bezier.bezier_y1 = 0.0f;
    bezier.bezier_y2 = 1.0f;
    EXPECT_NEAR(evaluateCurve(0.5f, bezier), 0.5f, 1e-4f);
}

TEST(AnalogTest, TriggerDeadzoneAndDigitalThreshold) {
    TriggerConfig tc{};
    tc.inner_deadzone = 0.10f;
    tc.outer_deadzone = 0.90f;
    tc.digital_threshold = 0.50f;

    EXPECT_FLOAT_EQ(processTrigger(0.05f, tc), 0.0f);
    EXPECT_FALSE(isTriggerPressed(processTrigger(0.40f, tc), tc));
    EXPECT_TRUE(isTriggerPressed(processTrigger(0.60f, tc), tc));
    EXPECT_FLOAT_EQ(processTrigger(0.95f, tc), 1.0f);
}
