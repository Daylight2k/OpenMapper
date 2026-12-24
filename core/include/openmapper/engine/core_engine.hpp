#pragma once

#include "openmapper/device/device_manager.hpp"
#include "openmapper/diagnostics/metrics_collector.hpp"
#include "openmapper/domain/types.hpp"
#include "openmapper/game_monitor/auto_switch_coordinator.hpp"
#include "openmapper/game_monitor/foreground_monitor.hpp"
#include "openmapper/game_monitor/game_library.hpp"
#include "openmapper/hidhide/hidhide_manager.hpp"
#include "openmapper/ipc/named_pipe_server.hpp"
#include "openmapper/output/keyboard_mouse_output.hpp"
#include "openmapper/profile/profile.hpp"
#include "openmapper/remap/mapping_engine.hpp"
#include "openmapper/virtual_device/virtual_device_manager.hpp"

#include <atomic>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace openmapper::engine {

class CoreEngine {
public:
    explicit CoreEngine(
        std::filesystem::path profile_dir,
        std::function<void()> on_shutdown_requested = nullptr
    );
    ~CoreEngine();

    void start();
    void stop();

    // Direct IPC command entrypoint (also usable in unit tests without Named Pipes).
    nlohmann::json handleIpcCommand(const std::string& command, const nlohmann::json& payload);

    EngineStatus getStatus() const;
    device::DeviceManager& deviceManager() noexcept { return device_manager_; }

    // Deterministic entrypoints for end-to-end M6 auto-switch testing without OS hooks.
    void processForegroundChangeAt(const std::string& executable_path, uint64_t now_ms);
    void tickAutoSwitchAt(uint64_t now_ms);
    void notifyProcessExited(const std::string& executable_name);
    std::string coordinatorActiveProfileId() const;

private:
    void inputLoop(std::stop_token st);
    void onForegroundWindowChanged(const game_monitor::ForegroundWindowInfo& info);
    bool applyAutoSwitchDecision(const game_monitor::SwitchDecision& decision);
    void stopLoopsAndReleaseResources();

    std::function<void()> on_shutdown_requested_;

    device::DeviceManager device_manager_;
    output::KeyboardMouseOutput kb_mouse_output_;
    virtual_device::VirtualDeviceManager virtual_device_manager_;
    hidhide::HidHideManager hidhide_manager_;
    profile::ProfileStore profile_store_;
    mutable std::mutex game_mutex_;
    game_monitor::GameLibrary game_library_;
    game_monitor::AutoSwitchCoordinator auto_switch_coordinator_{400};
    game_monitor::ForegroundMonitor foreground_monitor_;
    std::atomic<bool> auto_switch_enabled_{true};
    std::string active_game_title_;
    std::string active_game_exe_;
    std::string selected_device_id_;
    std::string pending_profile_switch_id_;
    remap::MappingEngine mapping_engine_;
    diagnostics::MetricsCollector metrics_;
    ipc::NamedPipeServer ipc_server_;

    std::atomic<bool> running_{false};
    std::atomic<bool> shutting_down_{false};
    std::atomic<bool> live_preview_{false};
    std::jthread input_thread_;
};

} // namespace openmapper::engine
