#pragma once

#include "openmapper/analog/stick_processor.hpp"
#include "openmapper/domain/result.hpp"
#include "openmapper/domain/types.hpp"
#include "openmapper/sensors/gyro_processor.hpp"
#include "openmapper/sensors/touchpad_processor.hpp"

#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

namespace openmapper::profile {

constexpr int kCurrentSchemaVersion = 1;
constexpr size_t kMaxProfileBytes = 256 * 1024;
constexpr size_t kMaxMacroSteps = 64;

enum class OutputMode : uint8_t {
    KeyboardMouse = 0,
    VirtualController,
    Hybrid
};

enum class VirtualControllerType : uint8_t {
    None = 0,
    Xbox360,
    DualShock4
};

enum class ActivatorType : uint8_t {
    SinglePress = 0,
    Hold,
    LongPress,
    DoublePress,
    TriplePress,
    DoubleHold,
    Release,
    Toggle,
    Turbo
};

enum class ActionType : uint8_t {
    None = 0,
    Key,
    MouseButton,
    VirtualButton,
    VirtualAxis,
    LayerShift,
    Macro,
    ProfileSwitch
};

enum class VirtualAxisId : uint8_t {
    LeftStickX = 0,
    LeftStickY,
    RightStickX,
    RightStickY,
    LeftTrigger,
    RightTrigger
};

enum class MouseButtonId : uint8_t {
    Left = 0,
    Right,
    Middle,
    X1,
    X2
};

enum class LayerShiftMode : uint8_t {
    Hold = 0,
    Toggle,
    Persistent
};

enum class MacroStepType : uint8_t {
    KeyDown = 0,
    KeyUp,
    MouseDown,
    MouseUp,
    Delay
};

struct MacroStep {
    MacroStepType type = MacroStepType::Delay;
    std::string code; // Key name or mouse button name
    uint32_t delay_ms = 0;
};

struct Action {
    ActionType type = ActionType::None;
    std::string key_code;                     // For Key
    MouseButtonId mouse_button = MouseButtonId::Left; // For MouseButton
    ButtonId virtual_button = ButtonId::None; // For VirtualButton
    VirtualAxisId virtual_axis = VirtualAxisId::LeftStickX; // For VirtualAxis
    float axis_value = 0.0f;                  // [-1.0, 1.0] for VirtualAxis
    std::string target_layer_id;              // For LayerShift
    LayerShiftMode layer_mode = LayerShiftMode::Hold;
    std::vector<MacroStep> macro_steps;       // For Macro
    std::string target_profile_id;            // For ProfileSwitch
};

struct ActivatorConfig {
    ActivatorType trigger_type = ActivatorType::SinglePress;
    uint32_t hold_time_ms = 500;
    uint32_t double_press_window_ms = 250;
    uint32_t turbo_interval_ms = 80;
    Action action{};
    int32_t priority = 0;                     // Higher priority evaluates first & can cancel lower on same input
    bool cancels_lower_priority = false;
    uint32_t click_pulse_ms = 35;             // Non-blocking pulse duration for delayed Click/Double/Triple
};

struct ButtonMapping {
    ButtonId input = ButtonId::None;
    std::vector<ActivatorConfig> activators;
};

enum class StickOutputMode : uint8_t {
    None = 0,
    VirtualStick,
    Mouse,
    Keyboard,
    FlickStick
};

struct StickMapping {
    analog::StickConfig config{};
    StickOutputMode output_mode = StickOutputMode::None;
    float mouse_speed = 12.0f; // pixels per tick at full deflection
    std::string key_up = "W";
    std::string key_down = "S";
    std::string key_left = "A";
    std::string key_right = "D";
    float key_threshold = 0.35f; // deflection threshold [0..1] for Keyboard mode
    bool haptic_feedback = false; // organic XY mouse micro-jitter/deviation in Mouse mode (breaks robotic straight lines)
    float haptic_strength = 0.25f; // [0.0..1.0] XY mouse deviation intensity
    analog::FlickStickConfig flick_stick{};
};

struct Layer {
    std::string id;
    std::string name;
    std::vector<ButtonMapping> mappings;
    StickMapping left_stick{};
    StickMapping right_stick{};
    analog::TriggerConfig left_trigger{};
    analog::TriggerConfig right_trigger{};
    sensors::GyroConfig gyro{};
    sensors::TouchpadConfig touchpad{};
};

struct Profile {
    int schema_version = kCurrentSchemaVersion;
    std::string id;
    std::string name;
    std::vector<std::string> game_executables;
    std::vector<std::string> tags;
    ControllerFamily controller_family = ControllerFamily::Xbox;
    OutputMode output_mode = OutputMode::KeyboardMouse;
    VirtualControllerType virtual_type = VirtualControllerType::None;
    std::string default_layer_id = "main";
    std::vector<Layer> layers;
};

struct ProfileSummary {
    std::string id;
    std::string name;
    ControllerFamily controller_family = ControllerFamily::Xbox;
    OutputMode output_mode = OutputMode::KeyboardMouse;
    size_t layer_count = 0;
    size_t mapping_count = 0;
    std::vector<std::string> tags;
};

struct ProfileConflict {
    std::string executable;
    std::vector<std::string> profile_ids;
};

struct ValidationReport {
    bool valid = true;
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
};

nlohmann::json toJson(const Profile& profile);
Result<nlohmann::json> migrateProfileJson(const nlohmann::json& raw_json);
Result<Profile> fromJson(const nlohmann::json& j);
ValidationReport validateProfile(const Profile& profile);
std::vector<ProfileConflict> detectProfileConflicts(const std::vector<Profile>& profiles);
Profile createDefaultDesktopProfile();

class ProfileStore {
public:
    explicit ProfileStore(std::filesystem::path directory);

    std::vector<ProfileSummary> listProfiles() const;
    std::vector<ProfileSummary> searchProfiles(std::string_view query, std::string_view tag = {}) const;
    Result<Profile> loadProfile(const std::string& id) const;
    Result<ValidationReport> saveProfile(const Profile& profile);
    Result<void> deleteProfile(const std::string& id);
    Result<Profile> duplicateProfile(const std::string& source_id, const std::string& new_id, const std::string& new_name);
    Result<std::filesystem::path> createBackup(const std::string& id) const;
    Result<Profile> restoreBackup(const std::string& id);
    std::vector<ProfileConflict> detectConflicts() const;

    const std::filesystem::path& directory() const noexcept { return dir_; }

private:
    std::filesystem::path dir_;
};

} // namespace openmapper::profile
