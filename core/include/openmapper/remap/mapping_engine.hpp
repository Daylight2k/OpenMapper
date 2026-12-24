#pragma once

#include "openmapper/activator/activator_engine.hpp"
#include "openmapper/analog/stick_processor.hpp"
#include "openmapper/domain/result.hpp"
#include "openmapper/domain/types.hpp"
#include "openmapper/layer/layer_manager.hpp"
#include "openmapper/macro_engine/macro_runner.hpp"
#include "openmapper/output/output_sink.hpp"
#include "openmapper/profile/profile.hpp"
#include "openmapper/sensors/gyro_processor.hpp"
#include "openmapper/sensors/touchpad_processor.hpp"
#include "openmapper/virtual_device/virtual_device_manager.hpp"

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace openmapper::remap {

class MappingEngine {
public:
    explicit MappingEngine(
        output::IOutputSink& output_sink,
        virtual_device::VirtualDeviceManager* virtual_manager = nullptr
    );

    // Hot-reload: validates, pre-compiles zero-alloc snapshot, swaps atomically, releases stale outputs.
    Result<profile::ValidationReport> applyProfile(profile::Profile new_profile);

    // Processes one normalized controller frame. Zero heap allocations in the hot loop.
    void processFrame(const ControllerState& state);

    // Safety operations (Spec §13.1): release all owned outputs immediately.
    void onDeviceDisconnected();
    void emergencyStop();

    void setRemappingEnabled(bool enabled);
    bool isRemappingEnabled() const noexcept { return remapping_enabled_.load(std::memory_order_acquire); }

    void setProfileSwitchCallback(std::function<void(const std::string& profile_id)> cb);
    void setHapticCallback(std::function<void(float left_motor, float right_motor)> cb);

    std::shared_ptr<const profile::Profile> activeProfile() const noexcept;
    std::string activeLayerId() const;

private:
    static constexpr size_t kNoGroup = static_cast<size_t>(-1);

    struct CompiledButtonGroup {
        ButtonId input = ButtonId::None;
        activator::ButtonGroupConfig config{};
        size_t state_index = 0;
    };

    struct CompiledActivator {
        ButtonId input = ButtonId::None;
        profile::ActivatorConfig config{};
        uint16_t resolved_vk = 0; // Pre-resolved Win32 VK for zero-alloc hot-loop aggregation
        size_t state_index = 0;
        size_t group_index = kNoGroup;
    };

    struct CompiledStickKeys {
        uint16_t up_vk = 0;
        uint16_t down_vk = 0;
        uint16_t left_vk = 0;
        uint16_t right_vk = 0;
    };

    struct CompiledLayer {
        std::string id;
        std::vector<CompiledButtonGroup> button_groups;
        std::vector<CompiledActivator> activators;
        profile::StickMapping left_stick{};
        CompiledStickKeys left_stick_vks{};
        profile::StickMapping right_stick{};
        CompiledStickKeys right_stick_vks{};
        analog::TriggerConfig left_trigger{};
        analog::TriggerConfig right_trigger{};
        sensors::GyroConfig gyro{};
        sensors::TouchpadConfig touchpad{};
    };

    struct CompiledSnapshot {
        std::shared_ptr<const profile::Profile> raw_profile;
        std::vector<CompiledLayer> layers;
        size_t total_activator_states = 0;
        size_t total_group_states = 0;
    };

    void resetRuntimeStateLocked();

    output::IOutputSink& output_;
    virtual_device::VirtualDeviceManager* virtual_manager_ = nullptr;
    macro_engine::MacroRunner macro_runner_;
    std::function<void(const std::string&)> on_profile_switch_;
    std::function<void(float, float)> on_haptic_;
    std::atomic<bool> remapping_enabled_{true};

    mutable std::mutex profile_mutex_;
    std::shared_ptr<const CompiledSnapshot> active_snapshot_;

    mutable std::mutex runtime_mutex_;
    layer::LayerManager layer_manager_;
    std::vector<activator::ActivatorRuntimeState> activator_states_;
    std::vector<activator::ButtonGroupRuntimeState> group_states_;
    const CompiledSnapshot* last_seen_snapshot_ = nullptr;
    float mouse_frac_x_ = 0.0f;
    float mouse_frac_y_ = 0.0f;
    float mouse_jitter_time_sec_ = 0.0f;
    uint64_t mouse_jitter_last_ns_ = 0;
    uint32_t mouse_jitter_rng_ = 0x9E3779B9u;
    float mouse_jitter_lat_ = 0.0f;
    float mouse_jitter_ax_ = 0.0f;
    analog::StickSmoother left_stick_smoother_{};
    analog::StickSmoother right_stick_smoother_{};
    analog::FlickStickProcessor flick_stick_{};
    sensors::GyroProcessor gyro_processor_{};
    sensors::TouchpadProcessor touchpad_processor_{};
    bool haptic_active_ = false;
    float last_haptic_left_ = 0.0f;
    float last_haptic_right_ = 0.0f;
    uint64_t last_haptic_ns_ = 0;
};

} // namespace openmapper::remap
