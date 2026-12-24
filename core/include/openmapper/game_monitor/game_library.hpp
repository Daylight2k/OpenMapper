#pragma once

#include "openmapper/domain/result.hpp"

#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace openmapper::game_monitor {

enum class FallbackPolicy : uint8_t {
    DesktopProfile = 0,
    KeepLastGameProfile
};

struct GameEntry {
    std::string id;
    std::string title;
    std::string platform; // "Steam", "Epic", "Manual"
    std::string install_dir;
    std::vector<std::string> executables; // Normalized lowercase filenames or full paths
    std::string assigned_profile_id;      // Empty = use desktop default
    std::string cover_path;               // Local image file path if found
    std::string cover_data_url;           // Base64 data URL (image or extracted .exe icon)
    int32_t priority = 0;                 // Higher priority wins when multiple games match the same exe
};

// Pure parsers for unit testing without touching the host registry/filesystem.
std::vector<std::string> parseSteamLibraryFoldersVdf(std::string_view vdf_content);
std::optional<GameEntry> parseSteamAppManifestAcf(std::string_view acf_content, const std::filesystem::path& steamapps_dir);
std::optional<GameEntry> parseEpicManifestJson(const nlohmann::json& j);
std::string normalizeExeName(std::string_view path_or_name);
std::optional<std::filesystem::path> findCoverImageInDir(const std::filesystem::path& dir);

class GameLibrary {
public:
    explicit GameLibrary(std::filesystem::path storage_file);

    void load();
    void save() const;

    // Scans Steam & Epic Games launchers and merges new entries without overwriting user profile assignments.
    std::vector<GameEntry> scanInstalledGames();

    Result<GameEntry> addManualGame(const std::string& title, const std::string& executable_path);
    Result<void> addExecutableToGame(const std::string& game_id, const std::string& executable_path);
    Result<void> setGamePriority(const std::string& game_id, int32_t priority);
    Result<void> assignProfile(const std::string& game_id, const std::string& profile_id);
    Result<void> removeGame(const std::string& game_id);

    std::vector<GameEntry> listGames() const { return games_; }
    std::optional<GameEntry> matchExecutable(std::string_view full_exe_path) const;

    FallbackPolicy fallbackPolicy() const noexcept { return fallback_policy_; }
    void setFallbackPolicy(FallbackPolicy policy);

private:
    std::filesystem::path storage_file_;
    std::vector<GameEntry> games_;
    FallbackPolicy fallback_policy_ = FallbackPolicy::DesktopProfile;
};

nlohmann::json gameEntryToJson(const GameEntry& g);

} // namespace openmapper::game_monitor
