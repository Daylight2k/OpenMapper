#pragma once

#include "openmapper/game_monitor/game_library.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace openmapper::game_monitor {

struct SwitchDecision {
    std::string target_profile_id;
    std::string game_id;
    std::string game_title;
    std::string executable_name;
    std::string reason; // "game_started", "process_exited", "desktop_fallback"
};

// Debounced, flap-resistant auto-switch coordinator for M6 Game Detection.
// Transactional: active_profile_id_ is ONLY updated when confirmApplied() is called after
// ProfileStore::loadProfile() + MappingEngine::applyProfile() actually succeed.
class AutoSwitchCoordinator {
public:
    explicit AutoSwitchCoordinator(uint64_t debounce_ms = 400);

    // Record a foreground window change; returns an immediate decision only when debounce == 0.
    std::optional<SwitchDecision> onForegroundChanged(
        std::string_view executable_path,
        const GameLibrary& library,
        uint64_t now_ms
    );

    // Poll pending debounced transition at now_ms; returns a SwitchDecision once stable for debounce_ms.
    std::optional<SwitchDecision> tick(const GameLibrary& library, uint64_t now_ms);

    // Explicitly handle process termination of the currently active game executable.
    std::optional<SwitchDecision> onProcessExited(std::string_view executable_name);

    // Commit coordinator state ONLY after the target profile was loaded & applied successfully.
    void confirmApplied(const SwitchDecision& decision);

    void setDefaultProfileId(std::string id) { default_profile_id_ = std::move(id); }
    void setDebounceMs(uint64_t ms) noexcept { debounce_ms_ = ms; }
    const std::string& activeProfileId() const noexcept { return active_profile_id_; }
    const std::string& activeGameExe() const noexcept { return active_game_exe_; }
    void setActiveProfileId(std::string id) { active_profile_id_ = std::move(id); }
    void clearPending() noexcept { has_pending_ = false; }

private:
    std::optional<SwitchDecision> evaluateTarget(std::string_view exe_path, const GameLibrary& library) const;

    uint64_t debounce_ms_ = 400;
    std::string default_profile_id_ = "desktop-default";
    std::string active_profile_id_ = "desktop-default";
    std::string active_game_exe_;

    bool has_pending_ = false;
    std::string pending_exe_path_;
    uint64_t pending_since_ms_ = 0;
};

} // namespace openmapper::game_monitor
