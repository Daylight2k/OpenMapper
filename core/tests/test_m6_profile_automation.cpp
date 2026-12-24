#include <gtest/gtest.h>

#include "openmapper/game_monitor/auto_switch_coordinator.hpp"
#include "openmapper/game_monitor/game_library.hpp"
#include "openmapper/profile/profile.hpp"

#include <filesystem>

using namespace openmapper;
using namespace openmapper::game_monitor;
using namespace openmapper::profile;

namespace {

std::filesystem::path makeTempDir(const std::string& name) {
    auto dir = std::filesystem::temp_directory_path() / ("openmapper_m6_" + name);
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
    return dir;
}

} // namespace

TEST(M6ProfileAutomationTest, SchemaMigrationBackupDuplicateSearchAndConflictDetection) {
    // 1. Legacy v0 unversioned JSON safely migrates to schema v1
    nlohmann::json legacy = {
        {"id", "legacy-fps"},
        {"name", "Legacy FPS"},
        {"layers", nlohmann::json::array({{
            {"id", "main"},
            {"name", "Main"},
            {"mappings", nlohmann::json::array()}
        }})}
    };
    auto migrated = migrateProfileJson(legacy);
    ASSERT_TRUE(migrated.hasValue());
    EXPECT_EQ(migrated.value().value("schema_version", 0), kCurrentSchemaVersion);
    auto parsed = fromJson(migrated.value());
    ASSERT_TRUE(parsed.hasValue());
    EXPECT_EQ(parsed.value().id, "legacy-fps");

    // 2. Tags, search, duplicate, auto-backup & restore, conflict detection
    const auto dir = makeTempDir("profiles");
    ProfileStore store(dir);

    Profile p1 = createDefaultDesktopProfile();
    p1.id = "elden-ring";
    p1.name = "Elden Ring KBM";
    p1.tags = {"RPG", "Souls"};
    p1.game_executables = {"eldenring.exe"};
    ASSERT_TRUE(store.saveProfile(p1).hasValue());

    // Modify & re-save -> triggers automatic backup of original p1
    p1.name = "Elden Ring Modified";
    ASSERT_TRUE(store.saveProfile(p1).hasValue());
    EXPECT_EQ(store.loadProfile("elden-ring").value().name, "Elden Ring Modified");

    // Restore backup -> recovers original name cleanly
    auto restored = store.restoreBackup("elden-ring");
    ASSERT_TRUE(restored.hasValue());
    EXPECT_EQ(restored.value().name, "Elden Ring KBM");

    // Duplicate profile
    auto dup = store.duplicateProfile("elden-ring", "elden-ring-alt", "Elden Ring Alt");
    ASSERT_TRUE(dup.hasValue());
    EXPECT_EQ(dup.value().id, "elden-ring-alt");
    EXPECT_EQ(dup.value().tags.size(), 2u);

    // Search by tag and query
    EXPECT_EQ(store.searchProfiles("", "souls").size(), 2u);
    EXPECT_EQ(store.searchProfiles("alt", "").size(), 1u);

    // Both profiles claim eldenring.exe -> conflict detected!
    const auto conflicts = store.detectConflicts();
    ASSERT_EQ(conflicts.size(), 1u);
    EXPECT_EQ(conflicts[0].executable, "eldenring.exe");
    EXPECT_EQ(conflicts[0].profile_ids.size(), 2u);

    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
}

TEST(M6ProfileAutomationTest, MultipleExecutablesPriorityResolutionAndDebouncedAutoSwitch) {
    const auto dir = makeTempDir("games");
    GameLibrary lib(dir / "games.json");

    auto g1 = lib.addManualGame("Game A", R"(C:\Games\GameA\shipping.exe)");
    auto g2 = lib.addManualGame("Game B", R"(C:\Games\GameB\game_b.exe)");
    ASSERT_TRUE(g1.hasValue());
    ASSERT_TRUE(g2.hasValue());

    // Add a second executable ("shipping.exe") to Game B and give Game B higher priority
    ASSERT_TRUE(lib.addExecutableToGame(g2.value().id, "shipping.exe").hasValue());
    ASSERT_TRUE(lib.setGamePriority(g2.value().id, 10).hasValue());
    ASSERT_TRUE(lib.assignProfile(g1.value().id, "prof-a").hasValue());
    ASSERT_TRUE(lib.assignProfile(g2.value().id, "prof-b").hasValue());

    // Filename-only match -> higher priority Game B wins
    auto m_priority = lib.matchExecutable("shipping.exe");
    ASSERT_TRUE(m_priority.has_value());
    EXPECT_EQ(m_priority->id, g2.value().id);

    // Exact install_dir match -> Game A wins even though Game B has higher base priority
    auto m_dir = lib.matchExecutable(R"(C:\Games\GameA\shipping.exe)");
    ASSERT_TRUE(m_dir.has_value());
    EXPECT_EQ(m_dir->id, g1.value().id);

    // Debounced AutoSwitchCoordinator: ignores transient 100ms splash/overlay flaps
    AutoSwitchCoordinator coord(400);
    EXPECT_FALSE(coord.onForegroundChanged(R"(C:\Games\GameA\shipping.exe)", lib, 1000).has_value());
    EXPECT_FALSE(coord.tick(lib, 1200).has_value()); // Only 200ms elapsed (< 400ms debounce)

    // Flap to desktop for 100ms then back to Game B -> Game A never spuriously activates
    EXPECT_FALSE(coord.onForegroundChanged(R"(C:\Windows\explorer.exe)", lib, 1250).has_value());
    EXPECT_FALSE(coord.onForegroundChanged(R"(C:\Games\GameB\game_b.exe)", lib, 1300).has_value());

    // Stable for 450ms -> switches cleanly to prof-b!
    auto sw = coord.tick(lib, 1750);
    ASSERT_TRUE(sw.has_value());
    EXPECT_EQ(sw->target_profile_id, "prof-b");
    EXPECT_EQ(sw->reason, "game_started");

    // Process exit -> immediately restores desktop-default even under KeepLastGameProfile!
    lib.setFallbackPolicy(FallbackPolicy::KeepLastGameProfile);
    auto exit_sw = coord.onProcessExited("game_b.exe");
    ASSERT_TRUE(exit_sw.has_value());
    EXPECT_EQ(exit_sw->target_profile_id, "desktop-default");
    EXPECT_EQ(exit_sw->reason, "process_exited");

    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
}
