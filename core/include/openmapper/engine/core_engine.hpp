#pragma once

#include "openmapper/device/device_manager.hpp"
#include "openmapper/diagnostics/metrics_collector.hpp"
#include "openmapper/domain/types.hpp"
#include "openmapper/game_monitor/foreground_monitor.hpp"
#include "openmapper/game_monitor/game_library.hpp"
#include "openmapper/ipc/named_pipe_server.hpp"
#include "openmapper/output/keyboard_mouse_output.hpp"
#include "openmapper/profile/profile.hpp"
#include "openmapper/remap/mapping_engine.hpp"
#include "openmapper/virtual_device/virtual_controller_backend.hpp"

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

private:
    void inputLoop(std::stop_token st);
    void onForegroundWindowChanged(const game_monitor::ForegroundWindowInfo& info);
    void stopLoopsAndReleaseResources();

    std::function<void()> on_shutdown_requested_;

    device::DeviceManager device_manager_;
    output::KeyboardMouseOutput kb_mouse_output_;
    std::unique_ptr<virtual_device::IVirtualControllerBackend> virtual_backend_;
    profile::ProfileStore profile_store_;
    mutable std::mutex game_mutex_;
    game_monitor::GameLibrary game_library_;
    game_monitor::ForegroundMonitor foreground_monitor_;
    std::string active_game_title_;
    std::string active_game_exe_;
    remap::MappingEngine mapping_engine_;
    diagnostics::MetricsCollector metrics_;
    ipc::NamedPipeServer ipc_server_;

    std::atomic<bool> running_{false};
    std::atomic<bool> shutting_down_{false};
    std::atomic<bool> live_preview_{false};
    std::jthread input_thread_;
};

} // namespace openmapper::engine
