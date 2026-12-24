#pragma once

#include "openmapper/activator/activator_engine.hpp"
#include "openmapper/domain/result.hpp"
#include "openmapper/domain/types.hpp"
#include "openmapper/layer/layer_manager.hpp"
#include "openmapper/macro_engine/macro_runner.hpp"
#include "openmapper/output/output_sink.hpp"
#include "openmapper/profile/profile.hpp"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace openmapper::remap {

class MappingEngine {
public:
    explicit MappingEngine(output::IOutputSink& output_sink);

    // Hot-reload: validates, swaps immutable profile snapshot, and releases stale owned outputs.
    Result<profile::ValidationReport> applyProfile(profile::Profile new_profile);

    // Processes one normalized controller frame. Hot-loop safe (no disk/UI I/O).
    void processFrame(const ControllerState& state);

    // Safety operations (Spec §13.1): release all owned outputs immediately.
    void onDeviceDisconnected();
    void emergencyStop();

    void setRemappingEnabled(bool enabled);
    bool isRemappingEnabled() const noexcept { return remapping_enabled_.load(std::memory_order_acquire); }

    std::shared_ptr<const profile::Profile> activeProfile() const noexcept;
    std::string activeLayerId() const;

private:
    void resetRuntimeStateLocked();

    output::IOutputSink& output_;
    macro_engine::MacroRunner macro_runner_;
    std::atomic<bool> remapping_enabled_{true};

    mutable std::mutex profile_mutex_;
    std::shared_ptr<const profile::Profile> active_profile_;

    mutable std::mutex runtime_mutex_;
    layer::LayerManager layer_manager_;
    std::unordered_map<uint64_t, activator::ActivatorRuntimeState> activator_states_;
    std::string last_applied_profile_id_;
};

} // namespace openmapper::remap
