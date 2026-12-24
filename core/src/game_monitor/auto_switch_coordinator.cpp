#include "openmapper/game_monitor/auto_switch_coordinator.hpp"

namespace openmapper::game_monitor {

namespace {

bool isSelfProcess(std::string_view exe_name) noexcept {
    return exe_name == "openmapper-shell.exe" || exe_name == "openmapper-core.exe";
}

} // namespace

AutoSwitchCoordinator::AutoSwitchCoordinator(uint64_t debounce_ms)
    : debounce_ms_(debounce_ms) {}

std::optional<SwitchDecision> AutoSwitchCoordinator::onForegroundChanged(
    std::string_view executable_path,
    const GameLibrary& library,
    uint64_t now_ms
) {
    const std::string exe_name = normalizeExeName(executable_path);
    if (exe_name.empty() || isSelfProcess(exe_name)) {
        return std::nullopt;
    }

    if (debounce_ms_ == 0) {
        has_pending_ = false;
        return evaluateTarget(executable_path, library);
    }

    has_pending_ = true;
    pending_exe_path_ = std::string(executable_path);
    pending_since_ms_ = now_ms;
    return std::nullopt;
}

std::optional<SwitchDecision> AutoSwitchCoordinator::tick(const GameLibrary& library, uint64_t now_ms) {
    if (!has_pending_) return std::nullopt;
    if (now_ms < pending_since_ms_ || (now_ms - pending_since_ms_) < debounce_ms_) {
        return std::nullopt;
    }
    has_pending_ = false;
    return evaluateTarget(pending_exe_path_, library);
}

std::optional<SwitchDecision> AutoSwitchCoordinator::onProcessExited(std::string_view executable_name) {
    const std::string norm = normalizeExeName(executable_name);
    if (norm.empty() || active_game_exe_.empty() || norm != active_game_exe_) {
        return std::nullopt;
    }
    if (active_profile_id_ == default_profile_id_) {
        active_game_exe_.clear();
        return std::nullopt;
    }
    return SwitchDecision{
        default_profile_id_,
        "",
        "Desktop",
        norm,
        "process_exited"
    };
}

void AutoSwitchCoordinator::confirmApplied(const SwitchDecision& decision) {
    active_profile_id_ = decision.target_profile_id;
    if (decision.reason == "game_started") {
        active_game_exe_ = decision.executable_name;
    } else {
        active_game_exe_.clear();
    }
}

std::optional<SwitchDecision> AutoSwitchCoordinator::evaluateTarget(
    std::string_view exe_path,
    const GameLibrary& library
) const {
    const std::string exe_name = normalizeExeName(exe_path);
    auto matched = library.matchExecutable(exe_path);

    if (matched && !matched->assigned_profile_id.empty()) {
        if (active_profile_id_ == matched->assigned_profile_id && active_game_exe_ == exe_name) {
            return std::nullopt;
        }
        return SwitchDecision{
            matched->assigned_profile_id,
            matched->id,
            matched->title,
            exe_name,
            "game_started"
        };
    }

    if (library.fallbackPolicy() == FallbackPolicy::DesktopProfile) {
        if (active_profile_id_ == default_profile_id_) {
            return std::nullopt;
        }
        return SwitchDecision{
            default_profile_id_,
            "",
            "Desktop",
            exe_name,
            "desktop_fallback"
        };
    }

    // KeepLastGameProfile: stay on current game profile until process exits or another game starts.
    return std::nullopt;
}

} // namespace openmapper::game_monitor
