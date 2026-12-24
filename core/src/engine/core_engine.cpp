#include "openmapper/engine/core_engine.hpp"
#include "openmapper/input/hid_adapter.hpp"
#include "openmapper/input/xinput_adapter.hpp"
#include "openmapper/virtual_device/vigem_virtual_backend.hpp"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <TlHelp32.h>
#ifdef DeviceCapabilities
#undef DeviceCapabilities
#endif

#include <spdlog/spdlog.h>

#include <chrono>
#include <cmath>

namespace openmapper::engine {

namespace {

nlohmann::json capabilitiesToJson(const DeviceCapabilities& c) {
    return {
        {"stick_count", c.stick_count},
        {"trigger_count", c.trigger_count},
        {"analog_triggers", c.analog_triggers},
        {"has_dpad", c.has_dpad},
        {"has_gyro", c.has_gyro},
        {"has_accelerometer", c.has_accelerometer},
        {"has_touchpad", c.has_touchpad},
        {"has_rumble", c.has_rumble},
        {"has_led", c.has_led},
        {"has_battery", c.has_battery},
        {"has_adaptive_triggers", c.has_adaptive_triggers},
        {"extra_button_count", c.extra_button_count}
    };
}

nlohmann::json deviceInfoToJson(const DeviceInfo& d) {
    nlohmann::json j = {
        {"id", d.id},
        {"name", d.name},
        {"family", std::string(toString(d.family))},
        {"connection_mode", std::string(toString(d.connection_mode))},
        {"vendor_id", d.vendor_id},
        {"product_id", d.product_id},
        {"serial_number", d.serial_number},
        {"backend", d.backend},
        {"connected", d.connected},
        {"is_virtual", d.is_virtual},
        {"capabilities", capabilitiesToJson(d.capabilities)}
    };
    if (d.battery_percent) j["battery_percent"] = *d.battery_percent;
    else j["battery_percent"] = nullptr;
    return j;
}

nlohmann::json controllerStateToJson(const std::string& device_id, const ControllerState& s) {
    nlohmann::json pressed = nlohmann::json::array();
    constexpr ButtonId all_buttons[] = {
        ButtonId::BtnSouth, ButtonId::BtnEast, ButtonId::BtnWest, ButtonId::BtnNorth,
        ButtonId::BtnLb, ButtonId::BtnRb, ButtonId::BtnSelect, ButtonId::BtnStart,
        ButtonId::BtnGuide, ButtonId::BtnL3, ButtonId::BtnR3,
        ButtonId::DpadUp, ButtonId::DpadDown, ButtonId::DpadLeft, ButtonId::DpadRight,
        ButtonId::BtnTouchpad, ButtonId::BtnCapture, ButtonId::BtnLt, ButtonId::BtnRt
    };
    for (ButtonId b : all_buttons) {
        if (hasButton(s.buttons, b)) pressed.push_back(std::string(toString(b)));
    }

    nlohmann::json j = {
        {"device_id", device_id},
        {"buttons_mask", s.buttons},
        {"pressed_buttons", pressed},
        {"left_stick", {{"x", s.left_stick.x}, {"y", s.left_stick.y}}},
        {"right_stick", {{"x", s.right_stick.x}, {"y", s.right_stick.y}}},
        {"left_trigger", s.left_trigger},
        {"right_trigger", s.right_trigger},
        {"timestamp_ns", s.timestamp_ns}
    };
    if (s.gyro) {
        j["gyro"] = {{"pitch", s.gyro->pitch}, {"yaw", s.gyro->yaw}, {"roll", s.gyro->roll}};
    }
    return j;
}

nlohmann::json engineStatusToJson(const EngineStatus& st, const std::string& active_game_title, const std::string& data_dir) {
    return {
        {"running", st.running},
        {"pid", static_cast<uint32_t>(GetCurrentProcessId())},
        {"remapping_enabled", st.remapping_enabled},
        {"live_preview_enabled", st.live_preview_enabled},
        {"active_profile_id", st.active_profile_id},
        {"active_profile_name", st.active_profile_name},
        {"active_layer_id", st.active_layer_id},
        {"selected_device_id", st.selected_device_id},
        {"active_game_title", active_game_title},
        {"data_dir", data_dir},
        {"virtual_backend_name", st.virtual_backend_name},
        {"virtual_backend_available", st.virtual_backend_available},
        {"virtual_backend_status", st.virtual_backend_status},
        {"connected_device_count", st.connected_device_count},
        {"metrics", {
            {"report_rate_hz", st.metrics.report_rate_hz},
            {"avg_processing_us", st.metrics.avg_processing_us},
            {"p95_processing_us", st.metrics.p95_processing_us},
            {"p99_processing_us", st.metrics.p99_processing_us},
            {"max_processing_us", st.metrics.max_processing_us},
            {"total_cycles", st.metrics.total_cycles},
            {"missed_cycles", st.metrics.missed_cycles},
            {"disconnect_recoveries", st.metrics.disconnect_recoveries}
        }}
    };
}

bool isProcessRunningByExeName(const std::string& lower_exe_name) {
    if (lower_exe_name.empty()) return false;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return true; // Assume running on snapshot error to avoid false fallback.

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(PROCESSENTRY32W);
    bool found = false;
    if (Process32FirstW(snap, &entry)) {
        do {
            const int len = static_cast<int>(std::wcslen(entry.szExeFile));
            const int needed = WideCharToMultiByte(CP_UTF8, 0, entry.szExeFile, len, nullptr, 0, nullptr, nullptr);
            if (needed > 0) {
                std::string name(static_cast<size_t>(needed), '\0');
                WideCharToMultiByte(CP_UTF8, 0, entry.szExeFile, len, name.data(), needed, nullptr, nullptr);
                if (game_monitor::normalizeExeName(name) == lower_exe_name) {
                    found = true;
                    break;
                }
            }
        } while (Process32NextW(snap, &entry));
    }
    CloseHandle(snap);
    return found;
}

uint64_t steadyNowMs() noexcept {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count()
    );
}

} // namespace

CoreEngine::CoreEngine(std::filesystem::path profile_dir, std::function<void()> on_shutdown_requested)
    : on_shutdown_requested_(std::move(on_shutdown_requested)),
      virtual_device_manager_(virtual_device::createDefaultVirtualControllerBackend()),
      hidhide_manager_(profile_dir.parent_path() / "hidden_devices.json"),
      profile_store_(profile_dir),
      game_library_(profile_dir.parent_path() / "games.json"),
      foreground_monitor_([this](const game_monitor::ForegroundWindowInfo& info) {
          onForegroundWindowChanged(info);
      }),
      mapping_engine_(kb_mouse_output_, &virtual_device_manager_),
      ipc_server_([this](const std::string& cmd, const nlohmann::json& payload) {
          return handleIpcCommand(cmd, payload);
      }) {
    device_manager_.registerAdapter(std::make_unique<input::XInputAdapter>());
    device_manager_.registerAdapter(std::make_unique<input::HidAdapter>());

    // Forward virtual Xbox 360 rumble back to the selected (or first) physical controller.
    virtual_device_manager_.setRumbleForwardCallback([this](float left, float right) {
        std::string target_id;
        {
            std::scoped_lock lock(game_mutex_);
            target_id = selected_device_id_;
        }
        if (!target_id.empty()) {
            device_manager_.setRumble(target_id, left, right);
            return;
        }
        const auto devs = device_manager_.getConnectedDevices();
        if (!devs.empty()) {
            device_manager_.setRumble(devs.front().id, left, right);
        }
    });

    // Defer ProfileSwitch actions out of processFrame() to avoid disk I/O inside the hot loop.
    mapping_engine_.setProfileSwitchCallback([this](const std::string& target_profile_id) {
        pending_profile_switch_id_ = target_profile_id;
    });

    // Forward stick deflection haptic feedback (e.g. Right Stick mouse glide) to the selected physical controller.
    mapping_engine_.setHapticCallback([this](float left, float right) {
        std::string target_id;
        {
            std::scoped_lock lock(game_mutex_);
            target_id = selected_device_id_;
        }
        if (!target_id.empty()) {
            device_manager_.setRumble(target_id, left, right);
            return;
        }
        const auto devs = device_manager_.getConnectedDevices();
        if (!devs.empty()) {
            device_manager_.setRumble(devs.front().id, left, right);
        }
    });

    if (profile_store_.listProfiles().empty()) {
        auto def = profile::createDefaultDesktopProfile();
        profile_store_.saveProfile(def);
        mapping_engine_.applyProfile(std::move(def));
    } else {
        auto def = profile_store_.loadProfile("desktop-default");
        if (def) {
            mapping_engine_.applyProfile(std::move(def.value()));
        } else {
            mapping_engine_.applyProfile(profile::createDefaultDesktopProfile());
        }
    }
}

CoreEngine::~CoreEngine() {
    stop();
}

void CoreEngine::start() {
    if (running_.exchange(true)) return;
    spdlog::info("Starting OpenMapper 2.0 Core Engine...");
    ipc_server_.start();
    foreground_monitor_.start();
    input_thread_ = std::jthread([this](std::stop_token st) { inputLoop(st); });
}

void CoreEngine::stopLoopsAndReleaseResources() {
    // 1. Stop accepting new mapping ops and release all owned keyboard/mouse outputs
    mapping_engine_.emergencyStop();
    // 2. Stop Win32 SetWinEventHook foreground monitor
    foreground_monitor_.stop();
    // 3. Stop input/output hot loop thread
    input_thread_.request_stop();
    if (input_thread_.joinable()) {
        input_thread_.join();
    }
    // 4. Disconnect virtual controller safely (submits neutral report) and recover owned HidHide rules
    virtual_device_manager_.disconnectSafe();
    hidhide_manager_.recoverAllOwned();
    // 5. Close all open HID device handles
    device_manager_.closeAll();
}

void CoreEngine::stop() {
    if (!running_.exchange(false)) {
        stopLoopsAndReleaseResources();
        ipc_server_.stop();
        return;
    }
    spdlog::info("Stopping OpenMapper Core Engine...");
    stopLoopsAndReleaseResources();
    ipc_server_.stop();
}

EngineStatus CoreEngine::getStatus() const {
    EngineStatus st{};
    st.running = running_.load(std::memory_order_acquire);
    st.remapping_enabled = mapping_engine_.isRemappingEnabled();
    st.live_preview_enabled = live_preview_.load(std::memory_order_acquire);
    if (auto p = mapping_engine_.activeProfile()) {
        st.active_profile_id = p->id;
        st.active_profile_name = p->name;
    }
    st.active_layer_id = mapping_engine_.activeLayerId();
    {
        std::scoped_lock lock(game_mutex_);
        st.selected_device_id = selected_device_id_;
    }
    const auto vdiag = virtual_device_manager_.diagnostics();
    st.virtual_backend_name = vdiag.backend_name;
    st.virtual_backend_available = vdiag.driver_available;
    st.virtual_backend_status = vdiag.status_message;
    st.connected_device_count = static_cast<uint32_t>(device_manager_.getConnectedDevices().size());
    st.metrics = metrics_.snapshot();
    return st;
}

void CoreEngine::onForegroundWindowChanged(const game_monitor::ForegroundWindowInfo& info) {
    processForegroundChangeAt(info.executable_path, steadyNowMs());
}

void CoreEngine::processForegroundChangeAt(const std::string& executable_path, uint64_t now_ms) {
    if (!auto_switch_enabled_.load(std::memory_order_acquire)) {
        return;
    }
    std::optional<game_monitor::SwitchDecision> decision;
    {
        std::scoped_lock lock(game_mutex_);
        decision = auto_switch_coordinator_.onForegroundChanged(executable_path, game_library_, now_ms);
    }
    if (decision) {
        (void)applyAutoSwitchDecision(*decision);
    }
}

void CoreEngine::tickAutoSwitchAt(uint64_t now_ms) {
    if (!auto_switch_enabled_.load(std::memory_order_acquire)) {
        return;
    }
    std::optional<game_monitor::SwitchDecision> decision;
    {
        std::scoped_lock lock(game_mutex_);
        decision = auto_switch_coordinator_.tick(game_library_, now_ms);
    }
    if (decision) {
        (void)applyAutoSwitchDecision(*decision);
    }
}

void CoreEngine::notifyProcessExited(const std::string& executable_name) {
    if (!auto_switch_enabled_.load(std::memory_order_acquire)) {
        return;
    }
    std::optional<game_monitor::SwitchDecision> decision;
    {
        std::scoped_lock lock(game_mutex_);
        decision = auto_switch_coordinator_.onProcessExited(executable_name);
    }
    if (decision) {
        (void)applyAutoSwitchDecision(*decision);
    }
}

std::string CoreEngine::coordinatorActiveProfileId() const {
    std::scoped_lock lock(game_mutex_);
    return auto_switch_coordinator_.activeProfileId();
}

bool CoreEngine::applyAutoSwitchDecision(const game_monitor::SwitchDecision& decision) {
    auto loaded = profile_store_.loadProfile(decision.target_profile_id);
    if (!loaded) {
        spdlog::warn("Auto-switch target profile '{}' failed to load: {}",
                     decision.target_profile_id, loaded.error().message);
        return false;
    }
    auto applied = mapping_engine_.applyProfile(loaded.value());
    if (!applied) {
        spdlog::warn("Auto-switch target profile '{}' failed to apply: {}",
                     decision.target_profile_id, applied.error().message);
        return false;
    }

    {
        std::scoped_lock lock(game_mutex_);
        auto_switch_coordinator_.confirmApplied(decision);
        if (decision.reason == "game_started") {
            active_game_title_ = decision.game_title;
            active_game_exe_ = decision.executable_name;
        } else {
            active_game_title_.clear();
            active_game_exe_.clear();
        }
    }

    spdlog::info("Auto-switched profile to '{}' (reason={}, exe={})",
                 loaded.value().name, decision.reason, decision.executable_name);
    ipc_server_.emitEvent("profile_auto_switched", {
        {"game_id", decision.game_id},
        {"game_title", decision.game_title},
        {"executable", decision.executable_name},
        {"profile_id", loaded.value().id},
        {"profile_name", loaded.value().name},
        {"reason", decision.reason}
    });
    ipc_server_.emitEvent(
        "engine_status_changed",
        engineStatusToJson(getStatus(), decision.reason == "game_started" ? decision.game_title : "",
                           profile_store_.directory().parent_path().string())
    );
    return true;
}

void CoreEngine::inputLoop(std::stop_token st) {
    using clock = std::chrono::steady_clock;
    auto last_discovery = clock::now() - std::chrono::seconds(5);
    auto last_preview_emit = clock::now();
    auto last_autoswitch_tick = clock::now();
    auto last_process_check = clock::now();
    std::string active_input_device_id;

    while (!st.stop_requested()) {
        const auto cycle_start = clock::now();

        if (cycle_start - last_autoswitch_tick >= std::chrono::milliseconds(50)) {
            last_autoswitch_tick = cycle_start;
            tickAutoSwitchAt(steadyNowMs());
        }

        if (cycle_start - last_process_check >= std::chrono::seconds(1)) {
            last_process_check = cycle_start;
            std::string watched_exe;
            {
                std::scoped_lock lock(game_mutex_);
                watched_exe = auto_switch_coordinator_.activeGameExe();
            }
            if (!watched_exe.empty() && !isProcessRunningByExeName(watched_exe)) {
                notifyProcessExited(watched_exe);
            }
        }

        if (cycle_start - last_discovery >= std::chrono::milliseconds(500)) {
            last_discovery = cycle_start;
            if (device_manager_.refreshDevices()) {
                auto devs = device_manager_.getConnectedDevices();
                nlohmann::json arr = nlohmann::json::array();
                bool active_still_present = false;
                for (const auto& d : devs) {
                    arr.push_back(deviceInfoToJson(d));
                    if (d.id == active_input_device_id) active_still_present = true;
                }
                ipc_server_.emitEvent("device_list_changed", {{"devices", arr}});

                // Per-device disconnect recovery: release owned outputs even if another controller remains plugged in!
                if (!active_input_device_id.empty() && !active_still_present) {
                    spdlog::warn("Active controller '{}' disconnected; releasing all owned outputs.", active_input_device_id);
                    mapping_engine_.onDeviceDisconnected();
                    metrics_.recordDisconnectRecovery();
                    active_input_device_id.clear();
                }
            }
        }

        const auto devices = device_manager_.getConnectedDevices();
        std::string locked_device_id;
        {
            std::scoped_lock lock(game_mutex_);
            locked_device_id = selected_device_id_;
        }

        if (!devices.empty()) {
            std::optional<ControllerState> preview_state;
            std::string preview_device_id;
            bool active_device_polled = false;

            if (!locked_device_id.empty()) {
                if (auto state = device_manager_.pollDevice(locked_device_id)) {
                    preview_state = *state;
                    preview_device_id = locked_device_id;
                    if (locked_device_id == active_input_device_id) active_device_polled = true;
                }
            } else {
                for (const auto& dev : devices) {
                    if (auto state = device_manager_.pollDevice(dev.id)) {
                        if (dev.id == active_input_device_id) active_device_polled = true;
                        const bool has_activity =
                            state->buttons != 0 ||
                            std::abs(state->left_stick.x) > 0.15f || std::abs(state->left_stick.y) > 0.15f ||
                            std::abs(state->right_stick.x) > 0.15f || std::abs(state->right_stick.y) > 0.15f ||
                            state->left_trigger > 0.1f || state->right_trigger > 0.1f;

                        if (!preview_state || has_activity) {
                            preview_state = *state;
                            preview_device_id = dev.id;
                        }
                    }
                }
            }

            if (!active_input_device_id.empty() && !active_device_polled) {
                spdlog::warn("Active controller '{}' failed poll (unplugged); releasing owned outputs.", active_input_device_id);
                mapping_engine_.onDeviceDisconnected();
                metrics_.recordDisconnectRecovery();
                active_input_device_id.clear();
            }

            if (preview_state) {
                active_input_device_id = preview_device_id;
                mapping_engine_.processFrame(*preview_state);

                if (!pending_profile_switch_id_.empty()) {
                    std::string target_id = std::move(pending_profile_switch_id_);
                    pending_profile_switch_id_.clear();
                    if (auto loaded = profile_store_.loadProfile(target_id)) {
                        if (mapping_engine_.applyProfile(loaded.value())) {
                            spdlog::info("Action ProfileSwitch switched to '{}'", loaded.value().name);
                            std::string game_title;
                            {
                                std::scoped_lock lock(game_mutex_);
                                game_title = active_game_title_;
                            }
                            ipc_server_.emitEvent(
                                "engine_status_changed",
                                engineStatusToJson(getStatus(), game_title, profile_store_.directory().parent_path().string())
                            );
                        }
                    } else {
                        spdlog::warn("Action ProfileSwitch target '{}' not found: {}", target_id, loaded.error().message);
                    }
                }

                const auto cycle_end = clock::now();
                const double proc_us = std::chrono::duration<double, std::micro>(cycle_end - cycle_start).count();
                const uint64_t now_ns = static_cast<uint64_t>(
                    std::chrono::duration_cast<std::chrono::nanoseconds>(cycle_end.time_since_epoch()).count()
                );
                metrics_.recordCycle(proc_us, now_ns, proc_us > 4000.0);

                if (live_preview_.load(std::memory_order_acquire) &&
                    (cycle_end - last_preview_emit) >= std::chrono::milliseconds(16)) {
                    last_preview_emit = cycle_end;
                    ipc_server_.emitEvent("live_input_state", controllerStateToJson(preview_device_id, *preview_state));
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    }
}

nlohmann::json CoreEngine::handleIpcCommand(const std::string& command, const nlohmann::json& payload) {
    auto currentGameTitle = [&]() {
        std::scoped_lock lock(game_mutex_);
        return active_game_title_;
    };

    const std::string data_dir = profile_store_.directory().parent_path().string();

    if (command == "shutdown") {
        spdlog::info("Graceful shutdown IPC command received; stopping loops and releasing resources...");
        shutting_down_.store(true, std::memory_order_release);
        running_.store(false, std::memory_order_release);
        stopLoopsAndReleaseResources();
        if (on_shutdown_requested_) {
            on_shutdown_requested_();
        }
        return {
            {"shutdown_ack", true},
            {"pid", static_cast<uint32_t>(GetCurrentProcessId())},
            {"outputs_released", true},
            {"loops_stopped", true},
            {"resources_released", true}
        };
    }

    if (shutting_down_.load(std::memory_order_acquire)) {
        return {{"__error", "Core Engine is shutting down."}};
    }

    if (command == "get_engine_status") {
        return engineStatusToJson(getStatus(), currentGameTitle(), data_dir);
    }
    if (command == "get_connected_devices") {
        device_manager_.refreshDevices();
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& d : device_manager_.getConnectedDevices()) {
            arr.push_back(deviceInfoToJson(d));
        }
        return {{"devices", arr}};
    }
    if (command == "get_device_capabilities") {
        const std::string id = payload.value("device_id", std::string());
        auto dev = device_manager_.getDevice(id);
        if (!dev) return {{"__error", "Device not found: " + id}};
        return capabilitiesToJson(dev->capabilities);
    }
    if (command == "test_rumble") {
        const std::string id = payload.value("device_id", std::string());
        const float left = payload.value("left_motor", 0.5f);
        const float right = payload.value("right_motor", 0.5f);
        const uint32_t duration_ms = std::min(payload.value("duration_ms", 250u), 1500u);
        auto res = device_manager_.setRumble(id, left, right);
        if (!res) return {{"__error", res.error().message}};
        std::thread([this, id, duration_ms]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(duration_ms));
            device_manager_.setRumble(id, 0.0f, 0.0f);
        }).detach();
        return {{"rumble_started", true}};
    }
    if (command == "list_profiles") {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& s : profile_store_.listProfiles()) {
            arr.push_back({
                {"id", s.id},
                {"name", s.name},
                {"controller_family", std::string(toString(s.controller_family))},
                {"layer_count", s.layer_count},
                {"mapping_count", s.mapping_count}
            });
        }
        return {{"profiles", arr}};
    }
    if (command == "get_profile") {
        const std::string id = payload.value("profile_id", std::string());
        auto res = profile_store_.loadProfile(id);
        if (!res) return {{"__error", res.error().message}};
        return profile::toJson(res.value());
    }
    if (command == "save_profile") {
        if (!payload.contains("profile")) return {{"__error", "Missing profile field."}};
        auto parsed = profile::fromJson(payload["profile"]);
        if (!parsed) return {{"__error", parsed.error().message}};
        auto saved = profile_store_.saveProfile(parsed.value());
        if (!saved) return {{"__error", saved.error().message}};
        return {{"profile_id", parsed.value().id}, {"warnings", saved.value().warnings}};
    }
    if (command == "delete_profile") {
        const std::string id = payload.value("profile_id", std::string());
        auto res = profile_store_.deleteProfile(id);
        if (!res) return {{"__error", res.error().message}};
        return {{"deleted", true}};
    }
    if (command == "duplicate_profile") {
        auto res = profile_store_.duplicateProfile(
            payload.value("source_id", std::string()),
            payload.value("new_id", std::string()),
            payload.value("new_name", std::string())
        );
        if (!res) return {{"__error", res.error().message}};
        return {{"profile", profile::toJson(res.value())}};
    }
    if (command == "backup_profile") {
        auto res = profile_store_.createBackup(payload.value("profile_id", std::string()));
        if (!res) return {{"__error", res.error().message}};
        return {{"backup_path", res.value().string()}};
    }
    if (command == "restore_profile_backup") {
        auto res = profile_store_.restoreBackup(payload.value("profile_id", std::string()));
        if (!res) return {{"__error", res.error().message}};
        return {{"profile", profile::toJson(res.value())}};
    }
    if (command == "search_profiles") {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& s : profile_store_.searchProfiles(
                 payload.value("query", std::string()),
                 payload.value("tag", std::string()))) {
            arr.push_back({
                {"id", s.id},
                {"name", s.name},
                {"controller_family", std::string(toString(s.controller_family))},
                {"layer_count", s.layer_count},
                {"mapping_count", s.mapping_count},
                {"tags", s.tags}
            });
        }
        return {{"profiles", arr}};
    }
    if (command == "detect_profile_conflicts") {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& c : profile_store_.detectConflicts()) {
            arr.push_back({{"executable", c.executable}, {"profile_ids", c.profile_ids}});
        }
        return {{"conflicts", arr}};
    }
    if (command == "apply_profile") {
        if (!payload.contains("profile")) return {{"__error", "Missing profile field."}};
        auto parsed = profile::fromJson(payload["profile"]);
        if (!parsed) return {{"__error", parsed.error().message}};
        auto applied = mapping_engine_.applyProfile(parsed.value());
        if (!applied) {
            ipc_server_.emitEvent("profile_apply_failed", {
                {"profile_id", parsed.value().id},
                {"errors", nlohmann::json::array({applied.error().message})}
            });
            return {{"__error", applied.error().message}};
        }
        profile_store_.saveProfile(parsed.value());
        mapping_engine_.setRemappingEnabled(true);
        ipc_server_.emitEvent("engine_status_changed", engineStatusToJson(getStatus(), currentGameTitle(), data_dir));
        return {
            {"applied", true},
            {"profile_id", parsed.value().id},
            {"warnings", applied.value().warnings}
        };
    }
    if (command == "get_active_profile") {
        auto p = mapping_engine_.activeProfile();
        if (!p) return {{"profile", nullptr}};
        return {{"profile", profile::toJson(*p)}};
    }
    if (command == "list_games") {
        std::scoped_lock lock(game_mutex_);
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& g : game_library_.listGames()) arr.push_back(game_monitor::gameEntryToJson(g));
        return {
            {"games", arr},
            {"fallback_policy", game_library_.fallbackPolicy() == game_monitor::FallbackPolicy::KeepLastGameProfile ? "keep_last" : "desktop_profile"},
            {"auto_switch_enabled", auto_switch_enabled_.load(std::memory_order_acquire)}
        };
    }
    if (command == "set_auto_switch_enabled") {
        const bool enabled = payload.value("enabled", true);
        auto_switch_enabled_.store(enabled, std::memory_order_release);
        if (!enabled) {
            std::scoped_lock lock(game_mutex_);
            auto_switch_coordinator_.clearPending();
        }
        return {{"auto_switch_enabled", enabled}};
    }
    if (command == "add_game_executable") {
        std::scoped_lock lock(game_mutex_);
        auto res = game_library_.addExecutableToGame(
            payload.value("game_id", std::string()),
            payload.value("executable_path", std::string())
        );
        if (!res) return {{"__error", res.error().message}};
        return {{"added", true}};
    }
    if (command == "set_game_priority") {
        std::scoped_lock lock(game_mutex_);
        auto res = game_library_.setGamePriority(
            payload.value("game_id", std::string()),
            payload.value("priority", 0)
        );
        if (!res) return {{"__error", res.error().message}};
        return {{"priority", payload.value("priority", 0)}};
    }
    if (command == "scan_installed_games") {
        std::scoped_lock lock(game_mutex_);
        auto games = game_library_.scanInstalledGames();
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& g : games) arr.push_back(game_monitor::gameEntryToJson(g));
        return {{"games", arr}};
    }
    if (command == "add_game") {
        std::scoped_lock lock(game_mutex_);
        auto res = game_library_.addManualGame(
            payload.value("title", std::string()),
            payload.value("executable_path", std::string())
        );
        if (!res) return {{"__error", res.error().message}};
        return game_monitor::gameEntryToJson(res.value());
    }
    if (command == "assign_game_profile") {
        std::scoped_lock lock(game_mutex_);
        auto res = game_library_.assignProfile(
            payload.value("game_id", std::string()),
            payload.value("profile_id", std::string())
        );
        if (!res) return {{"__error", res.error().message}};
        return {{"assigned", true}};
    }
    if (command == "delete_game") {
        std::scoped_lock lock(game_mutex_);
        auto res = game_library_.removeGame(payload.value("game_id", std::string()));
        if (!res) return {{"__error", res.error().message}};
        return {{"deleted", true}};
    }
    if (command == "set_fallback_policy") {
        std::scoped_lock lock(game_mutex_);
        const std::string pol = payload.value("policy", std::string("desktop_profile"));
        game_library_.setFallbackPolicy(
            pol == "keep_last" ? game_monitor::FallbackPolicy::KeepLastGameProfile
                               : game_monitor::FallbackPolicy::DesktopProfile
        );
        return {{"fallback_policy", pol}};
    }
    if (command == "set_live_preview") {
        const bool enabled = payload.value("enabled", false);
        live_preview_.store(enabled, std::memory_order_release);
        return {{"enabled", enabled}};
    }
    if (command == "set_selected_device") {
        const std::string dev_id = payload.value("device_id", std::string());
        {
            std::scoped_lock lock(game_mutex_);
            selected_device_id_ = dev_id;
        }
        // Release any held outputs from the previous device so switching devices never leaves stuck keys.
        mapping_engine_.onDeviceDisconnected();
        ipc_server_.emitEvent("engine_status_changed", engineStatusToJson(getStatus(), currentGameTitle(), data_dir));
        return {{"selected_device_id", dev_id}};
    }
    if (command == "set_remapping_enabled") {
        const bool enabled = payload.value("enabled", true);
        mapping_engine_.setRemappingEnabled(enabled);
        ipc_server_.emitEvent("engine_status_changed", engineStatusToJson(getStatus(), currentGameTitle(), data_dir));
        return {{"remapping_enabled", enabled}};
    }
    if (command == "emergency_stop") {
        mapping_engine_.emergencyStop();
        ipc_server_.emitEvent("engine_status_changed", engineStatusToJson(getStatus(), currentGameTitle(), data_dir));
        return {
            {"stopped", true},
            {"released_owned_outputs", true},
            {"remapping_enabled", false}
        };
    }
    if (command == "virtual_connect") {
        auto res = virtual_device_manager_.ensureConnected();
        ipc_server_.emitEvent("engine_status_changed", engineStatusToJson(getStatus(), currentGameTitle(), data_dir));
        if (!res) return {{"__error", res.error().message}, {"error_code", res.error().code}};
        const auto d = virtual_device_manager_.diagnostics();
        return {{"connected", d.connected}, {"backend_name", d.backend_name}, {"status", d.status_message}};
    }
    if (command == "virtual_disconnect") {
        virtual_device_manager_.disconnectSafe();
        hidhide_manager_.recoverAllOwned();
        ipc_server_.emitEvent("engine_status_changed", engineStatusToJson(getStatus(), currentGameTitle(), data_dir));
        return {{"connected", false}};
    }
    if (command == "get_virtual_diagnostics") {
        const auto vd = virtual_device_manager_.diagnostics();
        const auto hh = hidhide_manager_.status();
        return {
            {"backend_name", vd.backend_name},
            {"driver_available", vd.driver_available},
            {"connected", vd.connected},
            {"status_message", vd.status_message},
            {"reports_submitted", vd.reports_submitted},
            {"report_errors", vd.report_errors},
            {"rumble_events_forwarded", vd.rumble_events_forwarded},
            {"hidhide_installed", hh.driver_installed},
            {"hidhide_active", hh.cloaking_active},
            {"hidhide_owned_devices", hh.owned_hidden_devices}
        };
    }

    return {{"__error", "Unknown command: " + command}};
}

bool isProcessRunningByExeName(const std::string& lower_exe_name) {
    if (lower_exe_name.empty()) return false;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return true; // Assume running on snapshot error to avoid false fallback.

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(PROCESSENTRY32W);
    bool found = false;
    if (Process32FirstW(snap, &entry)) {
        do {
            const int len = static_cast<int>(std::wcslen(entry.szExeFile));
            const int needed = WideCharToMultiByte(CP_UTF8, 0, entry.szExeFile, len, nullptr, 0, nullptr, nullptr);
            if (needed > 0) {
                std::string name(static_cast<size_t>(needed), '\0');
                WideCharToMultiByte(CP_UTF8, 0, entry.szExeFile, len, name.data(), needed, nullptr, nullptr);
                if (game_monitor::normalizeExeName(name) == lower_exe_name) {
                    found = true;
                    break;
                }
            }
        } while (Process32NextW(snap, &entry));
    }
    CloseHandle(snap);
    return found;
}

uint64_t steadyNowMs() noexcept {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count()
    );
}

} // namespace openmapper::engine
