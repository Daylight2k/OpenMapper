#include <gtest/gtest.h>

#include "openmapper/profile/profile.hpp"

using namespace openmapper::profile;

TEST(ProfileTest, DefaultProfileRoundTripAndValidates) {
    const Profile def = createDefaultDesktopProfile();
    const auto report = validateProfile(def);
    EXPECT_TRUE(report.valid);
    EXPECT_TRUE(report.errors.empty());

    const auto j = toJson(def);
    const auto parsed = fromJson(j);
    ASSERT_TRUE(parsed.hasValue());
    EXPECT_EQ(parsed.value().id, def.id);
    EXPECT_EQ(parsed.value().layers.size(), def.layers.size());
    EXPECT_EQ(parsed.value().layers[0].mappings.size(), def.layers[0].mappings.size());
}

TEST(ProfileTest, RejectsUnsupportedSchemaVersion) {
    nlohmann::json j = toJson(createDefaultDesktopProfile());
    j["schema_version"] = 99;
    const auto parsed = fromJson(j);
    EXPECT_FALSE(parsed.hasValue());
    EXPECT_EQ(parsed.error().code, "UNSUPPORTED_SCHEMA_VERSION");
}

TEST(ProfileTest, RejectsUnbalancedMacroDownUp) {
    Profile p = createDefaultDesktopProfile();
    Action macro{};
    macro.type = ActionType::Macro;
    macro.macro_steps = {
        MacroStep{MacroStepType::KeyDown, "C", 0}
        // Missing KeyUp!
    };
    p.layers[0].mappings.push_back(ButtonMapping{
        openmapper::ButtonId::BtnNorth,
        {ActivatorConfig{ActivatorType::SinglePress, 300, 300, 80, macro}}
    });

    const auto report = validateProfile(p);
    EXPECT_FALSE(report.valid);
}

TEST(ProfileTest, RejectsSelfReferencingLayerShiftLoop) {
    Profile p = createDefaultDesktopProfile();
    Action shift{};
    shift.type = ActionType::LayerShift;
    shift.target_layer_id = "main";
    p.layers[0].mappings.push_back(ButtonMapping{
        openmapper::ButtonId::BtnSelect,
        {ActivatorConfig{ActivatorType::SinglePress, 300, 300, 80, shift}}
    });

    const auto report = validateProfile(p);
    EXPECT_FALSE(report.valid);
}
