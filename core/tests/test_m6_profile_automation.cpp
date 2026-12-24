#include <gtest/gtest.h>

#include "openmapper/engine/core_engine.hpp"
#include "openmapper/game_monitor/auto_switch_coordinator.hpp"
#include "openmapper/game_monitor/game_library.hpp"
#include "openmapper/profile/profile.hpp"

#include <filesystem>
#include <fstream>

using namespace openmapper;
using namespace openmapper::engine;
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
    const auto dir = makeTempDir("profiles");
    ProfileStore store(dir);

    // 1. Write a raw legacy v0 (unversioned) profile directly to disk -> listProfiles & loadProfile auto-migrate!
    nlohmann::json legacy = {
        {"id", "legacy-fps"},
        {"name", "Legacy FPS"},
        {"layers", nlohmann::json::array({{
            {"id", "main"},
            {"name", "Main"},
            {"mappings", nlohmann::json::array()}
        }})}
    };
    {
        std::ofstream f(dir / "legacy-fps.json", std::ios::trunc);
        f << legacy.dump(2);
    }

    const auto listed = store.listProfiles();
    ASSERT_EQ(listed.size(), 1u);
    EXPECT_EQ(listed[0].id, "legacy-fps");

    auto loaded_legacy = store.loadProfile("legacy-fps");
    ASSERT_TRUE(loaded_legacy.hasValue());
    EXPECT_EQ(loaded_legacy.value().schema_version, kCurrentSchemaVersion);
    EXPECT_EQ(loaded_legacy.value().default_layer_id, "main");

    // 2. Tags, auto-backup & restore, duplicate overwrite protection, search, conflict detection
    Profile p1 = createDefaultDesktopProfile();
    p1.id = "elden-ring";
    p1.name = "Elden Ring KBM";
    p1.tags = {"RPG", "Souls"};
    p1.game_executables = {"eldenring.exe"};
    ASSERT_TRUE(store.saveProfile(p1).hasValue());

    p1.name = "Elden Ring Modified";
    ASSERT_TRUE(store.saveProfile(p1).hasValue());
    EXPECT_EQ(store.loadProfile("elden-ring").value().name, "Elden Ring Modified");

    auto restored = store.restoreBackup("elden-ring");
    ASSERT_TRUE(restored.hasValue());
    EXPECT_EQ(restored.value().name, "Elden Ring KBM");

    // Duplicate into an existing ID must fail with ALREADY_EXISTS and never overwrite
    auto dup_overwrite = store.duplicateProfile("elden-ring", "elden-ring", "Should Not Overwrite");
    EXPECT_FALSE(dup_overwrite.hasValue());
    EXPECT_EQ(dup_overwrite.error().code, "ALREADY_EXISTS");
    EXPECT_EQ(store.loadProfile("elden-ring").value().name, "Elden Ring KBM");

    auto dup = store.duplicateProfile("elden-ring", "elden-ring-alt", "Elden Ring Alt");
    ASSERT_TRUE(dup.hasValue());
    EXPECT_EQ(dup.value().id, "elden-ring-alt");
    EXPECT_EQ(dup.value().tags.size(), 2u);

    EXPECT_EQ(store.searchProfiles("", "souls").size(), 2u);
    EXPECT_EQ(store.searchProfiles("alt", "").size(), 1u);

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

    ASSERT_TRUE(lib.addExecutableToGame(g2.value().id, "shipping.exe").hasValue());
    ASSERT_TRUE(lib.setGamePriority(g2.value().id, 10).hasValue());
    ASSERT_TRUE(lib.assignProfile(g1.value().id, "prof-a").hasValue());
    ASSERT_TRUE(lib.assignProfile(g2.value().id, "prof-b").hasValue());

    auto m_priority = lib.matchExecutable("shipping.exe");
    ASSERT_TRUE(m_priority.has_value());
    EXPECT_EQ(m_priority->id, g2.value().id);

    auto m_dir = lib.matchExecutable(R"(C:\Games\GameA\shipping.exe)");
    ASSERT_TRUE(m_dir.has_value());
    EXPECT_EQ(m_dir->id, g1.value().id);

    AutoSwitchCoordinator coord(400);
    EXPECT_FALSE(coord.onForegroundChanged(R"(C:\Games\GameA\shipping.exe)", lib, 1000).has_value());
    EXPECT_FALSE(coord.tick(lib, 1200).has_value());
    EXPECT_FALSE(coord.onForegroundChanged(R"(C:\Windows\explorer.exe)", lib, 1250).has_value());
    EXPECT_FALSE(coord.onForegroundChanged(R"(C:\Games\GameB\game_b.exe)", lib, 1300).has_value());

    auto sw = coord.tick(lib, 1750);
    ASSERT_TRUE(sw.has_value());
    EXPECT_EQ(sw->target_profile_id, "prof-b");
    // Before confirmApplied(), coordinator has NOT prematurely mutated activeProfileId!
    EXPECT_EQ(coord.activeProfileId(), "desktop-default");
    coord.confirmApplied(*sw);
    EXPECT_EQ(coord.activeProfileId(), "prof-b");

    lib.setFallbackPolicy(FallbackPolicy::KeepLastGameProfile);
    auto exit_sw = coord.onProcessExited("game_b.exe");
    ASSERT_TRUE(exit_sw.has_value());
    EXPECT_EQ(exit_sw->target_profile_id, "desktop-default");
    coord.confirmApplied(*exit_sw);
    EXPECT_EQ(coord.activeProfileId(), "desktop-default");

    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
}

TEST(M6ProfileAutomationTest, CoreEngineAutoSwitchEndToEndWithFailureRollbackAndProcessExit) {
    const auto root = makeTempDir("e2e_engine");
    const auto profiles_dir = root / "profiles";
    CoreEngine engine(profiles_dir);

    // Save two real game profiles via IPC
    Profile pa = createDefaultDesktopProfile();
    pa.id = "prof-a";
    pa.name = "Game A Profile";
    Profile pb = createDefaultDesktopProfile();
    pb.id = "prof-b";
    pb.name = "Game B Profile";
    ASSERT_FALSE(engine.handleIpcCommand("save_profile", {{"profile", toJson(pa)}}).contains("__error"));
    ASSERT_FALSE(engine.handleIpcCommand("save_profile", {{"profile", toJson(pb)}}).contains("__error"));

    // Register Game A, Game B, and Broken Game (points to non-existent profile)
    auto ga = engine.handleIpcCommand("add_game", {{"title", "Game A"}, {"executable_path", R"(C:\Games\A\game_a.exe)"}});
    auto gb = engine.handleIpcCommand("add_game", {{"title", "Game B"}, {"executable_path", R"(C:\Games\B\game_b.exe)"}});
    auto gc = engine.handleIpcCommand("add_game", {{"title", "Broken"}, {"executable_path", R"(C:\Games\C\broken.exe)"}});
    ASSERT_FALSE(engine.handleIpcCommand("assign_game_profile", {{"game_id", ga["id"]}, {"profile_id", "prof-a"}}).contains("__error"));
    ASSERT_FALSE(engine.handleIpcCommand("assign_game_profile", {{"game_id", gb["id"]}, {"profile_id", "prof-b"}}).contains("__error"));
    ASSERT_FALSE(engine.handleIpcCommand("assign_game_profile", {{"game_id", gc["id"]}, {"profile_id", "does-not-exist"}}).contains("__error"));

    // 1. Game A -> Desktop -> Game B end-to-end
    engine.processForegroundChangeAt(R"(C:\Games\A\game_a.exe)", 1000);
    engine.tickAutoSwitchAt(1200); // still debouncing
    EXPECT_EQ(engine.getStatus().active_profile_id, "desktop-default");

    engine.tickAutoSwitchAt(1450); // debounce elapsed -> switched to prof-a!
    EXPECT_EQ(engine.getStatus().active_profile_id, "prof-a");
    EXPECT_EQ(engine.coordinatorActiveProfileId(), "prof-a");

    engine.processForegroundChangeAt(R"(C:\Windows\explorer.exe)", 2000);
    engine.tickAutoSwitchAt(2500); // returned to desktop-default
    EXPECT_EQ(engine.getStatus().active_profile_id, "desktop-default");

    engine.processForegroundChangeAt(R"(C:\Games\B\game_b.exe)", 3000);
    engine.tickAutoSwitchAt(3500); // switched to prof-b
    EXPECT_EQ(engine.getStatus().active_profile_id, "prof-b");

    // 2. Game B exits while launcher (steam.exe) is still foreground under KeepLastGameProfile -> restores desktop-default!
    engine.handleIpcCommand("set_fallback_policy", {{"policy", "keep_last"}});
    engine.processForegroundChangeAt(R"(C:\Steam\steam.exe)", 4000);
    engine.tickAutoSwitchAt(4500);
    EXPECT_EQ(engine.getStatus().active_profile_id, "prof-b"); // kept while game still running

    engine.notifyProcessExited("game_b.exe");
    EXPECT_EQ(engine.getStatus().active_profile_id, "desktop-default");
    EXPECT_EQ(engine.coordinatorActiveProfileId(), "desktop-default");

    // 3. Missing target profile fails cleanly without corrupting coordinator state
    engine.processForegroundChangeAt(R"(C:\Games\C\broken.exe)", 5000);
    engine.tickAutoSwitchAt(5500);
    EXPECT_EQ(engine.getStatus().active_profile_id, "desktop-default");
    EXPECT_EQ(engine.coordinatorActiveProfileId(), "desktop-default");

    // 4. Disabling auto-switch via IPC stops further switches
    engine.handleIpcCommand("set_auto_switch_enabled", {{"enabled", false}});
    engine.processForegroundChangeAt(R"(C:\Games\A\game_a.exe)", 6000);
    engine.tickAutoSwitchAt(6500);
    EXPECT_EQ(engine.getStatus().active_profile_id, "desktop-default");

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}
