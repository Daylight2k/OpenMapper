#include "openmapper/profile/profile.hpp"

#include <algorithm>
#include <fstream>
#include <unordered_map>
#include <unordered_set>

namespace openmapper::profile {

namespace {

std::string toString(OutputMode m) {
    switch (m) {
        case OutputMode::KeyboardMouse: return "keyboard_mouse";
        case OutputMode::VirtualController: return "virtual_controller";
        case OutputMode::Hybrid: return "hybrid";
    }
    return "keyboard_mouse";
}

OutputMode outputModeFromString(std::string_view s) {
    if (s == "virtual_controller") return OutputMode::VirtualController;
    if (s == "hybrid") return OutputMode::Hybrid;
    return OutputMode::KeyboardMouse;
}

std::string toString(VirtualControllerType t) {
    switch (t) {
        case VirtualControllerType::None: return "None";
        case VirtualControllerType::Xbox360: return "Xbox360";
        case VirtualControllerType::DualShock4: return "DualShock4";
    }
    return "None";
}

VirtualControllerType virtualTypeFromString(std::string_view s) {
    if (s == "Xbox360") return VirtualControllerType::Xbox360;
    if (s == "DualShock4") return VirtualControllerType::DualShock4;
    return VirtualControllerType::None;
}

std::string toString(ActivatorType t) {
    switch (t) {
        case ActivatorType::SinglePress: return "SinglePress";
        case ActivatorType::Hold: return "Hold";
        case ActivatorType::LongPress: return "LongPress";
        case ActivatorType::DoublePress: return "DoublePress";
        case ActivatorType::TriplePress: return "TriplePress";
        case ActivatorType::DoubleHold: return "DoubleHold";
        case ActivatorType::Release: return "Release";
        case ActivatorType::Toggle: return "Toggle";
        case ActivatorType::Turbo: return "Turbo";
    }
    return "SinglePress";
}

std::optional<ActivatorType> activatorTypeFromString(std::string_view s) {
    if (s == "SinglePress") return ActivatorType::SinglePress;
    if (s == "Hold") return ActivatorType::Hold;
    if (s == "LongPress") return ActivatorType::LongPress;
    if (s == "DoublePress") return ActivatorType::DoublePress;
    if (s == "TriplePress") return ActivatorType::TriplePress;
    if (s == "DoubleHold") return ActivatorType::DoubleHold;
    if (s == "Release") return ActivatorType::Release;
    if (s == "Toggle") return ActivatorType::Toggle;
    if (s == "Turbo") return ActivatorType::Turbo;
    return std::nullopt;
}

std::string toString(VirtualAxisId a) {
    switch (a) {
        case VirtualAxisId::LeftStickX: return "LeftStickX";
        case VirtualAxisId::LeftStickY: return "LeftStickY";
        case VirtualAxisId::RightStickX: return "RightStickX";
        case VirtualAxisId::RightStickY: return "RightStickY";
        case VirtualAxisId::LeftTrigger: return "LeftTrigger";
        case VirtualAxisId::RightTrigger: return "RightTrigger";
    }
    return "LeftStickX";
}

std::optional<VirtualAxisId> virtualAxisFromString(std::string_view s) {
    if (s == "LeftStickX") return VirtualAxisId::LeftStickX;
    if (s == "LeftStickY") return VirtualAxisId::LeftStickY;
    if (s == "RightStickX") return VirtualAxisId::RightStickX;
    if (s == "RightStickY") return VirtualAxisId::RightStickY;
    if (s == "LeftTrigger") return VirtualAxisId::LeftTrigger;
    if (s == "RightTrigger") return VirtualAxisId::RightTrigger;
    return std::nullopt;
}

std::string toString(LayerShiftMode m) {
    switch (m) {
        case LayerShiftMode::Hold: return "Hold";
        case LayerShiftMode::Toggle: return "Toggle";
        case LayerShiftMode::Persistent: return "Persistent";
    }
    return "Hold";
}

LayerShiftMode layerShiftModeFromString(std::string_view s) {
    if (s == "Toggle") return LayerShiftMode::Toggle;
    if (s == "Persistent") return LayerShiftMode::Persistent;
    return LayerShiftMode::Hold;
}

std::string toString(MouseButtonId b) {
    switch (b) {
        case MouseButtonId::Left: return "Left";
        case MouseButtonId::Right: return "Right";
        case MouseButtonId::Middle: return "Middle";
        case MouseButtonId::X1: return "X1";
        case MouseButtonId::X2: return "X2";
    }
    return "Left";
}

MouseButtonId mouseButtonFromString(std::string_view s) {
    if (s == "Right") return MouseButtonId::Right;
    if (s == "Middle") return MouseButtonId::Middle;
    if (s == "X1") return MouseButtonId::X1;
    if (s == "X2") return MouseButtonId::X2;
    return MouseButtonId::Left;
}

std::string toString(StickOutputMode m) {
    switch (m) {
        case StickOutputMode::None: return "None";
        case StickOutputMode::VirtualStick: return "VirtualStick";
        case StickOutputMode::Mouse: return "Mouse";
        case StickOutputMode::Keyboard: return "Keyboard";
        case StickOutputMode::FlickStick: return "FlickStick";
    }
    return "None";
}

StickOutputMode stickOutputModeFromString(std::string_view s) {
    if (s == "VirtualStick") return StickOutputMode::VirtualStick;
    if (s == "Mouse") return StickOutputMode::Mouse;
    if (s == "Keyboard") return StickOutputMode::Keyboard;
    if (s == "FlickStick") return StickOutputMode::FlickStick;
    return StickOutputMode::None;
}

std::string toString(sensors::GyroOutputMode m) {
    switch (m) {
        case sensors::GyroOutputMode::None: return "None";
        case sensors::GyroOutputMode::Mouse: return "Mouse";
        case sensors::GyroOutputMode::VirtualRightStick: return "VirtualRightStick";
        case sensors::GyroOutputMode::VirtualLeftStick: return "VirtualLeftStick";
    }
    return "None";
}

sensors::GyroOutputMode gyroOutputModeFromString(std::string_view s) {
    if (s == "Mouse") return sensors::GyroOutputMode::Mouse;
    if (s == "VirtualRightStick") return sensors::GyroOutputMode::VirtualRightStick;
    if (s == "VirtualLeftStick") return sensors::GyroOutputMode::VirtualLeftStick;
    return sensors::GyroOutputMode::None;
}

std::string toString(sensors::TouchpadOutputMode m) {
    switch (m) {
        case sensors::TouchpadOutputMode::None: return "None";
        case sensors::TouchpadOutputMode::Mouse: return "Mouse";
        case sensors::TouchpadOutputMode::VirtualRightStick: return "VirtualRightStick";
        case sensors::TouchpadOutputMode::MultiZone: return "MultiZone";
    }
    return "None";
}

sensors::TouchpadOutputMode touchpadOutputModeFromString(std::string_view s) {
    if (s == "Mouse") return sensors::TouchpadOutputMode::Mouse;
    if (s == "VirtualRightStick") return sensors::TouchpadOutputMode::VirtualRightStick;
    if (s == "MultiZone") return sensors::TouchpadOutputMode::MultiZone;
    return sensors::TouchpadOutputMode::None;
}

std::string toString(analog::ResponseCurveType c) {
    switch (c) {
        case analog::ResponseCurveType::Linear: return "Linear";
        case analog::ResponseCurveType::Aggressive: return "Aggressive";
        case analog::ResponseCurveType::Smooth: return "Smooth";
        case analog::ResponseCurveType::CustomBezier: return "CustomBezier";
    }
    return "Linear";
}

analog::ResponseCurveType curveTypeFromString(std::string_view s) {
    if (s == "Aggressive") return analog::ResponseCurveType::Aggressive;
    if (s == "Smooth") return analog::ResponseCurveType::Smooth;
    if (s == "CustomBezier") return analog::ResponseCurveType::CustomBezier;
    return analog::ResponseCurveType::Linear;
}

std::string toString(MacroStepType t) {
    switch (t) {
        case MacroStepType::KeyDown: return "KeyDown";
        case MacroStepType::KeyUp: return "KeyUp";
        case MacroStepType::MouseDown: return "MouseDown";
        case MacroStepType::MouseUp: return "MouseUp";
        case MacroStepType::Delay: return "Delay";
    }
    return "Delay";
}

std::optional<MacroStepType> macroStepTypeFromString(std::string_view s) {
    if (s == "KeyDown") return MacroStepType::KeyDown;
    if (s == "KeyUp") return MacroStepType::KeyUp;
    if (s == "MouseDown") return MacroStepType::MouseDown;
    if (s == "MouseUp") return MacroStepType::MouseUp;
    if (s == "Delay") return MacroStepType::Delay;
    return std::nullopt;
}

nlohmann::json stickToJson(const StickMapping& sm) {
    return {
        {"inner_deadzone", sm.config.inner_deadzone},
        {"outer_deadzone", sm.config.outer_deadzone},
        {"anti_deadzone", sm.config.anti_deadzone},
        {"sensitivity_x", sm.config.sensitivity_x},
        {"sensitivity_y", sm.config.sensitivity_y},
        {"smoothing", sm.config.smoothing},
        {"invert_x", sm.config.invert_x},
        {"invert_y", sm.config.invert_y},
        {"swap_axes", sm.config.swap_axes},
        {"curve_type", toString(sm.config.curve_type)},
        {"bezier_x1", sm.config.bezier_x1},
        {"bezier_y1", sm.config.bezier_y1},
        {"bezier_x2", sm.config.bezier_x2},
        {"bezier_y2", sm.config.bezier_y2},
        {"output_mode", toString(sm.output_mode)},
        {"mouse_speed", sm.mouse_speed},
        {"key_up", sm.key_up},
        {"key_down", sm.key_down},
        {"key_left", sm.key_left},
        {"key_right", sm.key_right},
        {"key_threshold", sm.key_threshold},
        {"haptic_feedback", sm.haptic_feedback},
        {"haptic_strength", sm.haptic_strength},
        {"flick_counts_per_360", sm.flick_stick.counts_per_360},
        {"flick_time_ms", sm.flick_stick.flick_time_ms},
    };
}

StickMapping stickFromJson(const nlohmann::json& j) {
    StickMapping sm{};
    sm.config.inner_deadzone = j.value("inner_deadzone", 0.08f);
    sm.config.outer_deadzone = j.value("outer_deadzone", 0.98f);
    sm.config.anti_deadzone  = j.value("anti_deadzone", 0.0f);
    sm.config.sensitivity_x  = j.value("sensitivity_x", 1.0f);
    sm.config.sensitivity_y  = j.value("sensitivity_y", 1.0f);
    sm.config.smoothing      = j.value("smoothing", 0.0f);
    sm.config.invert_x       = j.value("invert_x", false);
    sm.config.invert_y       = j.value("invert_y", false);
    sm.config.swap_axes      = j.value("swap_axes", false);
    sm.config.curve_type     = curveTypeFromString(j.value("curve_type", std::string("Linear")));
    sm.config.bezier_x1      = j.value("bezier_x1", 0.25f);
    sm.config.bezier_y1      = j.value("bezier_y1", 0.25f);
    sm.config.bezier_x2      = j.value("bezier_x2", 0.75f);
    sm.config.bezier_y2      = j.value("bezier_y2", 0.75f);
    sm.output_mode           = stickOutputModeFromString(j.value("output_mode", std::string("None")));
    sm.mouse_speed           = j.value("mouse_speed", 12.0f);
    sm.key_up                = j.value("key_up", std::string("W"));
    sm.key_down              = j.value("key_down", std::string("S"));
    sm.key_left              = j.value("key_left", std::string("A"));
    sm.key_right             = j.value("key_right", std::string("D"));
    sm.key_threshold         = j.value("key_threshold", 0.35f);
    sm.haptic_feedback       = j.value("haptic_feedback", false);
    sm.haptic_strength       = std::clamp(j.value("haptic_strength", 0.25f), 0.0f, 1.0f);
    sm.flick_stick.counts_per_360 = j.value("flick_counts_per_360", 1600.0f);
    sm.flick_stick.flick_time_ms  = j.value("flick_time_ms", 100.0f);
    return sm;
}

nlohmann::json gyroToJson(const sensors::GyroConfig& g) {
    return {
        {"output_mode", toString(g.output_mode)},
        {"activation_button", std::string(openmapper::toString(g.activation_button))},
        {"activation_invert", g.activation_invert},
        {"sensitivity_x", g.sensitivity_x},
        {"sensitivity_y", g.sensitivity_y},
        {"deadzone_dps", g.deadzone_dps},
        {"smoothing", g.smoothing},
        {"invert_x", g.invert_x},
        {"invert_y", g.invert_y},
        {"counts_per_degree", g.counts_per_degree},
        {"max_dps_for_stick", g.max_dps_for_stick},
    };
}

sensors::GyroConfig gyroFromJson(const nlohmann::json& j) {
    sensors::GyroConfig g{};
    g.output_mode = gyroOutputModeFromString(j.value("output_mode", std::string("None")));
    if (auto btn = buttonIdFromString(j.value("activation_button", std::string("NONE")))) {
        g.activation_button = *btn;
    }
    g.activation_invert = j.value("activation_invert", false);
    g.sensitivity_x = j.value("sensitivity_x", 1.0f);
    g.sensitivity_y = j.value("sensitivity_y", 1.0f);
    g.deadzone_dps = j.value("deadzone_dps", 1.5f);
    g.smoothing = j.value("smoothing", 0.20f);
    g.invert_x = j.value("invert_x", false);
    g.invert_y = j.value("invert_y", false);
    g.counts_per_degree = j.value("counts_per_degree", 1.5f);
    g.max_dps_for_stick = j.value("max_dps_for_stick", 180.0f);
    return g;
}

nlohmann::json touchpadToJson(const sensors::TouchpadConfig& t) {
    return {
        {"output_mode", toString(t.output_mode)},
        {"mouse_sensitivity", t.mouse_sensitivity},
        {"swipe_threshold", t.swipe_threshold},
        {"split_four_zones", t.split_four_zones},
    };
}

sensors::TouchpadConfig touchpadFromJson(const nlohmann::json& j) {
    sensors::TouchpadConfig t{};
    t.output_mode = touchpadOutputModeFromString(j.value("output_mode", std::string("None")));
    t.mouse_sensitivity = j.value("mouse_sensitivity", 180.0f);
    t.swipe_threshold = j.value("swipe_threshold", 0.25f);
    t.split_four_zones = j.value("split_four_zones", false);
    return t;
}

nlohmann::json actionToJson(const Action& a) {
    switch (a.type) {
        case ActionType::Key:
            return {{"type", "Key"}, {"code", a.key_code}};
        case ActionType::MouseButton:
            return {{"type", "MouseButton"}, {"button", toString(a.mouse_button)}};
        case ActionType::VirtualButton:
            return {{"type", "VirtualButton"}, {"button", std::string(openmapper::toString(a.virtual_button))}};
        case ActionType::VirtualAxis:
            return {
                {"type", "VirtualAxis"},
                {"axis", toString(a.virtual_axis)},
                {"value", a.axis_value}
            };
        case ActionType::LayerShift:
            return {
                {"type", "LayerShift"},
                {"layer_id", a.target_layer_id},
                {"mode", toString(a.layer_mode)}
            };
        case ActionType::ProfileSwitch:
            return {{"type", "ProfileSwitch"}, {"profile_id", a.target_profile_id}};
        case ActionType::Macro: {
            nlohmann::json steps = nlohmann::json::array();
            for (const auto& s : a.macro_steps) {
                steps.push_back({
                    {"type", toString(s.type)},
                    {"code", s.code},
                    {"delay_ms", s.delay_ms}
                });
            }
            return {{"type", "Macro"}, {"steps", steps}};
        }
        case ActionType::None:
        default:
            return {{"type", "None"}};
    }
}

Result<Action> actionFromJson(const nlohmann::json& j) {
    Action a{};
    const std::string type = j.value("type", std::string("None"));
    if (type == "None") {
        a.type = ActionType::None;
    } else if (type == "Key") {
        a.type = ActionType::Key;
        a.key_code = j.value("code", std::string());
    } else if (type == "MouseButton") {
        a.type = ActionType::MouseButton;
        a.mouse_button = mouseButtonFromString(j.value("button", std::string("Left")));
    } else if (type == "VirtualButton") {
        a.type = ActionType::VirtualButton;
        auto btn = buttonIdFromString(j.value("button", std::string()));
        if (!btn) return Result<Action>::err("INVALID_BUTTON", "Unknown virtual button in action.");
        a.virtual_button = *btn;
    } else if (type == "VirtualAxis") {
        a.type = ActionType::VirtualAxis;
        auto axis = virtualAxisFromString(j.value("axis", std::string("LeftStickX")));
        if (!axis) return Result<Action>::err("INVALID_AXIS", "Unknown virtual axis in action.");
        a.virtual_axis = *axis;
        a.axis_value = std::clamp(j.value("value", 1.0f), -1.0f, 1.0f);
    } else if (type == "LayerShift") {
        a.type = ActionType::LayerShift;
        a.target_layer_id = j.value("layer_id", std::string());
        a.layer_mode = layerShiftModeFromString(j.value("mode", std::string("Hold")));
    } else if (type == "ProfileSwitch") {
        a.type = ActionType::ProfileSwitch;
        a.target_profile_id = j.value("profile_id", std::string());
    } else if (type == "Macro") {
        a.type = ActionType::Macro;
        if (j.contains("steps") && j["steps"].is_array()) {
            for (const auto& sj : j["steps"]) {
                auto st = macroStepTypeFromString(sj.value("type", std::string()));
                if (!st) return Result<Action>::err("INVALID_MACRO_STEP", "Unknown macro step type.");
                a.macro_steps.push_back(MacroStep{
                    *st,
                    sj.value("code", std::string()),
                    sj.value("delay_ms", 0u)
                });
            }
        }
    } else {
        return Result<Action>::err("UNKNOWN_ACTION", "Unsupported action type: " + type);
    }
    return Result<Action>::ok(std::move(a));
}

bool isSafeId(std::string_view id) noexcept {
    if (id.empty() || id.size() > 128) return false;
    for (char c : id) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '-' || c == '_';
        if (!ok) return false;
    }
    return true;
}

} // namespace

nlohmann::json toJson(const Profile& p) {
    nlohmann::json layers = nlohmann::json::array();
    for (const auto& layer : p.layers) {
        nlohmann::json mappings = nlohmann::json::array();
        for (const auto& m : layer.mappings) {
            nlohmann::json acts = nlohmann::json::array();
            for (const auto& a : m.activators) {
                acts.push_back({
                    {"trigger_type", toString(a.trigger_type)},
                    {"hold_time_ms", a.hold_time_ms},
                    {"double_press_window_ms", a.double_press_window_ms},
                    {"turbo_interval_ms", a.turbo_interval_ms},
                    {"click_pulse_ms", a.click_pulse_ms},
                    {"priority", a.priority},
                    {"cancels_lower_priority", a.cancels_lower_priority},
                    {"action", actionToJson(a.action)}
                });
            }
            mappings.push_back({
                {"input", std::string(openmapper::toString(m.input))},
                {"activators", acts}
            });
        }
        layers.push_back({
            {"id", layer.id},
            {"name", layer.name},
            {"mappings", mappings},
            {"sticks", {
                {"LEFT_STICK", stickToJson(layer.left_stick)},
                {"RIGHT_STICK", stickToJson(layer.right_stick)}
            }},
            {"triggers", {
                {"LEFT_TRIGGER", {
                    {"inner_deadzone", layer.left_trigger.inner_deadzone},
                    {"outer_deadzone", layer.left_trigger.outer_deadzone},
                    {"digital_threshold", layer.left_trigger.digital_threshold},
                    {"soft_pull_threshold", layer.left_trigger.soft_pull_threshold},
                    {"full_pull_threshold", layer.left_trigger.full_pull_threshold}
                }},
                {"RIGHT_TRIGGER", {
                    {"inner_deadzone", layer.right_trigger.inner_deadzone},
                    {"outer_deadzone", layer.right_trigger.outer_deadzone},
                    {"digital_threshold", layer.right_trigger.digital_threshold},
                    {"soft_pull_threshold", layer.right_trigger.soft_pull_threshold},
                    {"full_pull_threshold", layer.right_trigger.full_pull_threshold}
                }}
            }},
            {"gyro", gyroToJson(layer.gyro)},
            {"touchpad", touchpadToJson(layer.touchpad)}
        });
    }

    return {
        {"schema_version", p.schema_version},
        {"id", p.id},
        {"name", p.name},
        {"game_executables", p.game_executables},
        {"tags", p.tags},
        {"controller_family", std::string(openmapper::toString(p.controller_family))},
        {"output", {
            {"mode", toString(p.output_mode)},
            {"virtual_type", toString(p.virtual_type)}
        }},
        {"default_layer_id", p.default_layer_id},
        {"layers", layers}
    };
}

Result<nlohmann::json> migrateProfileJson(const nlohmann::json& raw_json) {
    if (!raw_json.is_object()) {
        return Result<nlohmann::json>::err("INVALID_JSON", "Profile root must be a JSON object.");
    }

    nlohmann::json migrated = raw_json;
    const int ver = migrated.value("schema_version", 0);
    if (ver == kCurrentSchemaVersion) {
        return Result<nlohmann::json>::ok(std::move(migrated));
    }

    // Safe migration from legacy v0 (unversioned) profiles into schema v1.
    if (ver == 0 && migrated.contains("id") && migrated.contains("layers")) {
        migrated["schema_version"] = kCurrentSchemaVersion;
        if (!migrated.contains("default_layer_id") && migrated["layers"].is_array() && !migrated["layers"].empty()) {
            migrated["default_layer_id"] = migrated["layers"][0].value("id", std::string("main"));
        }
        if (!migrated.contains("tags")) {
            migrated["tags"] = nlohmann::json::array();
        }
        return Result<nlohmann::json>::ok(std::move(migrated));
    }

    return Result<nlohmann::json>::err(
        "UNSUPPORTED_SCHEMA_VERSION",
        "Unsupported profile schema_version: " + std::to_string(ver) + " (expected 1)."
    );
}

Result<Profile> fromJson(const nlohmann::json& j) {
    if (!j.is_object()) {
        return Result<Profile>::err("INVALID_JSON", "Profile root must be a JSON object.");
    }

    const int ver = j.value("schema_version", 0);
    if (ver != kCurrentSchemaVersion) {
        return Result<Profile>::err(
            "UNSUPPORTED_SCHEMA_VERSION",
            "Unsupported profile schema_version: " + std::to_string(ver) + " (expected 1)."
        );
    }

    Profile p{};
    p.schema_version = ver;
    p.id = j.value("id", std::string());
    p.name = j.value("name", std::string());
    p.default_layer_id = j.value("default_layer_id", std::string("main"));
    p.controller_family = controllerFamilyFromString(j.value("controller_family", std::string("Xbox")));

    if (j.contains("game_executables") && j["game_executables"].is_array()) {
        for (const auto& exe : j["game_executables"]) {
            if (exe.is_string()) p.game_executables.push_back(exe.get<std::string>());
        }
    }
    if (j.contains("tags") && j["tags"].is_array()) {
        for (const auto& tag : j["tags"]) {
            if (tag.is_string()) p.tags.push_back(tag.get<std::string>());
        }
    }

    if (j.contains("output") && j["output"].is_object()) {
        p.output_mode = outputModeFromString(j["output"].value("mode", std::string("keyboard_mouse")));
        p.virtual_type = virtualTypeFromString(j["output"].value("virtual_type", std::string("None")));
    }

    if (!j.contains("layers") || !j["layers"].is_array()) {
        return Result<Profile>::err("MISSING_LAYERS", "Profile must contain a layers array.");
    }

    for (const auto& lj : j["layers"]) {
        Layer layer{};
        layer.id = lj.value("id", std::string());
        layer.name = lj.value("name", std::string());

        if (lj.contains("mappings") && lj["mappings"].is_array()) {
            for (const auto& mj : lj["mappings"]) {
                auto btn = buttonIdFromString(mj.value("input", std::string()));
                if (!btn) {
                    return Result<Profile>::err("INVALID_INPUT", "Unknown input button: " + mj.value("input", std::string()));
                }
                ButtonMapping bm{};
                bm.input = *btn;

                if (mj.contains("activators") && mj["activators"].is_array()) {
                    for (const auto& aj : mj["activators"]) {
                        auto at = activatorTypeFromString(aj.value("trigger_type", std::string("SinglePress")));
                        if (!at) {
                            return Result<Profile>::err("INVALID_ACTIVATOR", "Unknown activator trigger_type.");
                        }
                        if (!aj.contains("action") || !aj["action"].is_object()) {
                            return Result<Profile>::err("MISSING_ACTION", "Activator missing action object.");
                        }
                        auto act = actionFromJson(aj["action"]);
                        if (!act) return Result<Profile>::err(act.error().code, act.error().message);

                        ActivatorConfig ac{};
                        ac.trigger_type = *at;
                        ac.hold_time_ms = aj.value("hold_time_ms", 500u);
                        ac.double_press_window_ms = aj.value("double_press_window_ms", 250u);
                        ac.turbo_interval_ms = aj.value("turbo_interval_ms", 80u);
                        ac.click_pulse_ms = aj.value("click_pulse_ms", 35u);
                        ac.priority = aj.value("priority", 0);
                        ac.cancels_lower_priority = aj.value("cancels_lower_priority", false);
                        ac.action = std::move(act.value());
                        bm.activators.push_back(std::move(ac));
                    }
                }
                layer.mappings.push_back(std::move(bm));
            }
        }

        if (lj.contains("sticks") && lj["sticks"].is_object()) {
            if (lj["sticks"].contains("LEFT_STICK")) {
                layer.left_stick = stickFromJson(lj["sticks"]["LEFT_STICK"]);
            }
            if (lj["sticks"].contains("RIGHT_STICK")) {
                layer.right_stick = stickFromJson(lj["sticks"]["RIGHT_STICK"]);
            }
        }

        if (lj.contains("triggers") && lj["triggers"].is_object()) {
            if (lj["triggers"].contains("LEFT_TRIGGER")) {
                const auto& tj = lj["triggers"]["LEFT_TRIGGER"];
                layer.left_trigger.inner_deadzone = tj.value("inner_deadzone", 0.05f);
                layer.left_trigger.outer_deadzone = tj.value("outer_deadzone", 0.98f);
                layer.left_trigger.digital_threshold = tj.value("digital_threshold", 0.50f);
                layer.left_trigger.soft_pull_threshold = tj.value("soft_pull_threshold", 0.35f);
                layer.left_trigger.full_pull_threshold = tj.value("full_pull_threshold", 0.85f);
            }
            if (lj["triggers"].contains("RIGHT_TRIGGER")) {
                const auto& tj = lj["triggers"]["RIGHT_TRIGGER"];
                layer.right_trigger.inner_deadzone = tj.value("inner_deadzone", 0.05f);
                layer.right_trigger.outer_deadzone = tj.value("outer_deadzone", 0.98f);
                layer.right_trigger.digital_threshold = tj.value("digital_threshold", 0.50f);
                layer.right_trigger.soft_pull_threshold = tj.value("soft_pull_threshold", 0.35f);
                layer.right_trigger.full_pull_threshold = tj.value("full_pull_threshold", 0.85f);
            }
        }

        if (lj.contains("gyro") && lj["gyro"].is_object()) {
            layer.gyro = gyroFromJson(lj["gyro"]);
        }
        if (lj.contains("touchpad") && lj["touchpad"].is_object()) {
            layer.touchpad = touchpadFromJson(lj["touchpad"]);
        }

        p.layers.push_back(std::move(layer));
    }

    return Result<Profile>::ok(std::move(p));
}

ValidationReport validateProfile(const Profile& p) {
    ValidationReport rep{};
    auto addError = [&](std::string msg) {
        rep.valid = false;
        rep.errors.push_back(std::move(msg));
    };

    if (p.schema_version != kCurrentSchemaVersion) {
        addError("Unsupported schema_version: " + std::to_string(p.schema_version));
    }
    if (!isSafeId(p.id)) {
        addError("Profile id must be 1..128 alphanumeric, '-' or '_' characters.");
    }
    if (p.name.empty() || p.name.size() > 128) {
        addError("Profile name must be 1..128 characters.");
    }
    if (p.layers.empty()) {
        addError("Profile must contain at least one layer.");
        return rep;
    }

    std::unordered_set<std::string> layer_ids;
    for (const auto& l : p.layers) {
        if (!isSafeId(l.id)) {
            addError("Invalid layer id: '" + l.id + "'");
        }
        if (!layer_ids.insert(l.id).second) {
            addError("Duplicate layer id: '" + l.id + "'");
        }
    }

    if (!layer_ids.contains(p.default_layer_id)) {
        addError("default_layer_id '" + p.default_layer_id + "' does not match any layer.");
    }

    for (const auto& l : p.layers) {
        auto validateStick = [&](const StickMapping& sm, const char* label) {
            if (sm.config.inner_deadzone < 0.0f || sm.config.inner_deadzone >= 0.95f) {
                addError(std::string(label) + " inner_deadzone out of range [0.0, 0.95).");
            }
            if (sm.config.outer_deadzone <= sm.config.inner_deadzone || sm.config.outer_deadzone > 1.0f) {
                addError(std::string(label) + " outer_deadzone must be > inner_deadzone and <= 1.0.");
            }
        };
        validateStick(l.left_stick, "LEFT_STICK");
        validateStick(l.right_stick, "RIGHT_STICK");

        std::unordered_set<ButtonId> seen_inputs;
        for (const auto& m : l.mappings) {
            if (!seen_inputs.insert(m.input).second) {
                rep.warnings.push_back("Duplicate mapping block for " + std::string(openmapper::toString(m.input)) + " in layer " + l.id);
            }

            std::unordered_set<ActivatorType> seen_activators;
            for (const auto& a : m.activators) {
                if (!seen_activators.insert(a.trigger_type).second) {
                    addError("Duplicate activator type on " + std::string(openmapper::toString(m.input)) + " in layer " + l.id);
                }
                if ((a.trigger_type == ActivatorType::Hold || a.trigger_type == ActivatorType::LongPress ||
                     a.trigger_type == ActivatorType::DoubleHold) &&
                    (a.hold_time_ms < 50 || a.hold_time_ms > 5000)) {
                    addError("Hold threshold must be between 50ms and 5000ms.");
                }
                if ((a.trigger_type == ActivatorType::DoublePress || a.trigger_type == ActivatorType::TriplePress ||
                     a.trigger_type == ActivatorType::DoubleHold) &&
                    (a.double_press_window_ms < 50 || a.double_press_window_ms > 2000)) {
                    addError("Double/Triple click interval must be between 50ms and 2000ms.");
                }
                if (a.click_pulse_ms < 10 || a.click_pulse_ms > 500) {
                    addError("Click pulse duration must be between 10ms and 500ms.");
                }
                if (a.trigger_type == ActivatorType::Turbo && a.turbo_interval_ms < 20) {
                    addError("Turbo interval must be >= 20ms.");
                }
                if (a.action.type == ActionType::Key && a.action.key_code.empty()) {
                    addError("Key action missing key code.");
                }
                if (a.action.type == ActionType::ProfileSwitch && !isSafeId(a.action.target_profile_id)) {
                    addError("ProfileSwitch targets invalid profile_id.");
                }
                if (a.action.type == ActionType::LayerShift) {
                    if (!layer_ids.contains(a.action.target_layer_id)) {
                        addError("LayerShift targets unknown layer: '" + a.action.target_layer_id + "'");
                    }
                    if (a.action.target_layer_id == l.id) {
                        addError("LayerShift in layer '" + l.id + "' cannot target itself (loop).");
                    }
                }
                if (a.action.type == ActionType::Macro) {
                    if (a.action.macro_steps.size() > kMaxMacroSteps) {
                        addError("Macro exceeds max step limit (" + std::to_string(kMaxMacroSteps) + ").");
                    }
                    // Validate balanced KeyDown/KeyUp and MouseDown/MouseUp
                    std::unordered_map<std::string, int> held_keys;
                    std::unordered_map<std::string, int> held_mouse;
                    for (const auto& step : a.action.macro_steps) {
                        if (step.type == MacroStepType::KeyDown) held_keys[step.code]++;
                        else if (step.type == MacroStepType::KeyUp) {
                            if (held_keys[step.code] <= 0) {
                                addError("Macro has unmatched KeyUp for '" + step.code + "'.");
                            } else {
                                held_keys[step.code]--;
                            }
                        } else if (step.type == MacroStepType::MouseDown) held_mouse[step.code]++;
                        else if (step.type == MacroStepType::MouseUp) {
                            if (held_mouse[step.code] <= 0) {
                                addError("Macro has unmatched MouseUp for '" + step.code + "'.");
                            } else {
                                held_mouse[step.code]--;
                            }
                        }
                    }
                    for (const auto& [code, count] : held_keys) {
                        if (count != 0) addError("Macro leaves key '" + code + "' held (unmatched KeyDown).");
                    }
                    for (const auto& [code, count] : held_mouse) {
                        if (count != 0) addError("Macro leaves mouse button '" + code + "' held (unmatched MouseDown).");
                    }
                }
            }
        }
    }

    return rep;
}

Profile createDefaultDesktopProfile() {
    Profile p{};
    p.schema_version = kCurrentSchemaVersion;
    p.id = "desktop-default";
    p.name = "Desktop Default (Keyboard & Mouse)";
    p.controller_family = ControllerFamily::Xbox;
    p.output_mode = OutputMode::KeyboardMouse;
    p.virtual_type = VirtualControllerType::None;
    p.default_layer_id = "main";

    Layer main_layer{};
    main_layer.id = "main";
    main_layer.name = "Main Layer";
    main_layer.right_stick.output_mode = StickOutputMode::Mouse;
    main_layer.right_stick.config.inner_deadzone = 0.10f;
    main_layer.right_stick.mouse_speed = 10.0f;

    main_layer.mappings = {
        ButtonMapping{ButtonId::BtnSouth, {ActivatorConfig{ActivatorType::SinglePress, 300, 300, 80, Action{ActionType::Key, "Space"}}}},
        ButtonMapping{ButtonId::BtnEast,  {ActivatorConfig{ActivatorType::SinglePress, 300, 300, 80, Action{ActionType::Key, "Escape"}}}},
        ButtonMapping{ButtonId::BtnRb,    {ActivatorConfig{ActivatorType::SinglePress, 300, 300, 80, Action{ActionType::MouseButton, "", MouseButtonId::Left}}}},
        ButtonMapping{ButtonId::BtnLb,    {ActivatorConfig{ActivatorType::SinglePress, 300, 300, 80, Action{ActionType::MouseButton, "", MouseButtonId::Right}}}},
    };

    p.layers.push_back(std::move(main_layer));
    return p;
}

ProfileStore::ProfileStore(std::filesystem::path directory) : dir_(std::move(directory)) {
    std::error_code ec;
    std::filesystem::create_directories(dir_, ec);
}

std::vector<ProfileSummary> ProfileStore::listProfiles() const {
    std::vector<ProfileSummary> summaries;
    std::error_code ec;
    if (!std::filesystem::exists(dir_, ec)) return summaries;

    for (const auto& entry : std::filesystem::directory_iterator(dir_, ec)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".json") continue;
        if (entry.file_size(ec) > kMaxProfileBytes) continue;

        std::ifstream f(entry.path());
        if (!f) continue;
        try {
            nlohmann::json j = nlohmann::json::parse(f);
            auto migrated = migrateProfileJson(j);
            if (!migrated) continue;
            auto parsed = fromJson(migrated.value());
            if (!parsed) continue;
            const auto& p = parsed.value();
            size_t total_mappings = 0;
            for (const auto& l : p.layers) total_mappings += l.mappings.size();
            summaries.push_back(ProfileSummary{
                p.id, p.name, p.controller_family, p.output_mode, p.layers.size(), total_mappings, p.tags
            });
        } catch (...) {
            continue;
        }
    }
    return summaries;
}

std::vector<ProfileSummary> ProfileStore::searchProfiles(std::string_view query, std::string_view tag) const {
    auto toLower = [](std::string_view s) {
        std::string out(s);
        std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return out;
    };
    const std::string q_lower = toLower(query);
    const std::string tag_lower = toLower(tag);

    std::vector<ProfileSummary> out;
    for (auto s : listProfiles()) {
        if (!tag_lower.empty()) {
            bool has_tag = false;
            for (const auto& t : s.tags) {
                if (toLower(t) == tag_lower) {
                    has_tag = true;
                    break;
                }
            }
            if (!has_tag) continue;
        }
        if (!q_lower.empty()) {
            const bool name_hit = toLower(s.name).find(q_lower) != std::string::npos;
            const bool id_hit = toLower(s.id).find(q_lower) != std::string::npos;
            bool tag_hit = false;
            for (const auto& t : s.tags) {
                if (toLower(t).find(q_lower) != std::string::npos) {
                    tag_hit = true;
                    break;
                }
            }
            if (!name_hit && !id_hit && !tag_hit) continue;
        }
        out.push_back(std::move(s));
    }
    return out;
}

std::vector<ProfileConflict> detectProfileConflicts(const std::vector<Profile>& profiles) {
    std::unordered_map<std::string, std::vector<std::string>> exe_to_profiles;
    for (const auto& p : profiles) {
        for (const auto& exe : p.game_executables) {
            std::string norm = exe;
            std::transform(norm.begin(), norm.end(), norm.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            auto& list = exe_to_profiles[norm];
            if (std::find(list.begin(), list.end(), p.id) == list.end()) {
                list.push_back(p.id);
            }
        }
    }
    std::vector<ProfileConflict> conflicts;
    for (auto& [exe, ids] : exe_to_profiles) {
        if (ids.size() > 1) {
            conflicts.push_back(ProfileConflict{exe, std::move(ids)});
        }
    }
    return conflicts;
}

Result<Profile> ProfileStore::loadProfile(const std::string& id) const {
    if (!isSafeId(id)) {
        return Result<Profile>::err("INVALID_ID", "Invalid profile id.");
    }
    const auto path = dir_ / (id + ".json");
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        return Result<Profile>::err("NOT_FOUND", "Profile not found: " + id);
    }
    if (std::filesystem::file_size(path, ec) > kMaxProfileBytes) {
        return Result<Profile>::err("FILE_TOO_LARGE", "Profile exceeds 256 KiB limit.");
    }
    std::ifstream f(path);
    if (!f) return Result<Profile>::err("IO_ERROR", "Failed to open profile file.");
    try {
        nlohmann::json j = nlohmann::json::parse(f);
        auto migrated = migrateProfileJson(j);
        if (!migrated) {
            return Result<Profile>::err(migrated.error().code, migrated.error().message);
        }
        return fromJson(migrated.value());
    } catch (const std::exception& ex) {
        return Result<Profile>::err("PARSE_ERROR", ex.what());
    }
}

Result<ValidationReport> ProfileStore::saveProfile(const Profile& profile) {
    auto report = validateProfile(profile);
    if (!report.valid) {
        return Result<ValidationReport>::err("VALIDATION_FAILED", report.errors.front());
    }

    std::error_code ec;
    std::filesystem::create_directories(dir_, ec);
    const auto path = dir_ / (profile.id + ".json");
    const auto tmp_path = dir_ / (profile.id + ".json.tmp");

    // Auto-backup existing profile before overwriting so edits are always recoverable.
    if (std::filesystem::exists(path, ec)) {
        (void)createBackup(profile.id);
    }

    {
        std::ofstream f(tmp_path, std::ios::trunc);
        if (!f) return Result<ValidationReport>::err("IO_ERROR", "Failed to write temporary profile file.");
        f << toJson(profile).dump(2);
    }
    std::filesystem::rename(tmp_path, path, ec);
    if (ec) {
        std::filesystem::remove(tmp_path, ec);
        return Result<ValidationReport>::err("IO_ERROR", "Failed to commit profile file.");
    }
    return Result<ValidationReport>::ok(std::move(report));
}

Result<Profile> ProfileStore::duplicateProfile(
    const std::string& source_id,
    const std::string& new_id,
    const std::string& new_name
) {
    if (!isSafeId(new_id)) {
        return Result<Profile>::err("INVALID_ID", "New profile id contains invalid characters.");
    }
    std::error_code ec;
    if (std::filesystem::exists(dir_ / (new_id + ".json"), ec)) {
        return Result<Profile>::err("ALREADY_EXISTS", "Target profile already exists: " + new_id);
    }
    auto src = loadProfile(source_id);
    if (!src) return src;

    Profile copy = src.value();
    copy.id = new_id;
    copy.name = new_name.empty() ? (copy.name + " (Copy)") : new_name;
    auto saved = saveProfile(copy);
    if (!saved) {
        return Result<Profile>::err(saved.error().code, saved.error().message);
    }
    return Result<Profile>::ok(std::move(copy));
}

Result<std::filesystem::path> ProfileStore::createBackup(const std::string& id) const {
    if (!isSafeId(id)) {
        return Result<std::filesystem::path>::err("INVALID_ID", "Invalid profile id.");
    }
    const auto src = dir_ / (id + ".json");
    std::error_code ec;
    if (!std::filesystem::exists(src, ec)) {
        return Result<std::filesystem::path>::err("NOT_FOUND", "Profile file does not exist: " + id);
    }
    const auto backup_dir = dir_ / "_backups";
    std::filesystem::create_directories(backup_dir, ec);
    const auto dst = backup_dir / (id + ".bak.json");
    std::filesystem::copy_file(src, dst, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        return Result<std::filesystem::path>::err("BACKUP_FAILED", "Failed to copy profile backup.");
    }
    return Result<std::filesystem::path>::ok(dst);
}

Result<Profile> ProfileStore::restoreBackup(const std::string& id) {
    if (!isSafeId(id)) {
        return Result<Profile>::err("INVALID_ID", "Invalid profile id.");
    }
    const auto bak = dir_ / "_backups" / (id + ".bak.json");
    std::error_code ec;
    if (!std::filesystem::exists(bak, ec)) {
        return Result<Profile>::err("BACKUP_NOT_FOUND", "No backup found for profile: " + id);
    }
    std::ifstream f(bak);
    if (!f) return Result<Profile>::err("IO_ERROR", "Failed to open backup file.");
    try {
        auto parsed = fromJson(nlohmann::json::parse(f));
        if (!parsed) return parsed;
        auto saved = saveProfile(parsed.value());
        if (!saved) return Result<Profile>::err(saved.error().code, saved.error().message);
        return parsed;
    } catch (const std::exception& ex) {
        return Result<Profile>::err("PARSE_ERROR", ex.what());
    }
}

std::vector<ProfileConflict> ProfileStore::detectConflicts() const {
    std::vector<Profile> all;
    for (const auto& s : listProfiles()) {
        if (auto p = loadProfile(s.id)) {
            all.push_back(std::move(p.value()));
        }
    }
    return detectProfileConflicts(all);
}

Result<void> ProfileStore::deleteProfile(const std::string& id) {
    if (!isSafeId(id)) {
        return Result<void>::err("INVALID_ID", "Invalid profile id.");
    }
    const auto path = dir_ / (id + ".json");
    std::error_code ec;
    if (!std::filesystem::remove(path, ec)) {
        return Result<void>::err("NOT_FOUND", "Profile not found: " + id);
    }
    return Result<void>::ok();
}

} // namespace openmapper::profile
