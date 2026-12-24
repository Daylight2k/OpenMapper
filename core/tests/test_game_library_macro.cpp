#include <gtest/gtest.h>

#include "openmapper/game_monitor/game_library.hpp"
#include "openmapper/macro_engine/macro_runner.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>
#include <vector>

using namespace openmapper::game_monitor;
using namespace openmapper::macro_engine;
using namespace openmapper::profile;

TEST(GameLibraryTest, ParsesSteamLibraryFoldersVdf) {
    const std::string vdf = R"(
"libraryfolders"
{
    "0"
    {
        "path"      "C:\\Program Files (x86)\\Steam"
    }
    "1"
    {
        "path"      "D:\\SteamLibrary"
    }
}
)";
    const auto paths = parseSteamLibraryFoldersVdf(vdf);
    ASSERT_EQ(paths.size(), 2u);
    EXPECT_EQ(paths[0], "C:\\Program Files (x86)\\Steam");
    EXPECT_EQ(paths[1], "D:\\SteamLibrary");
}

TEST(GameLibraryTest, ParsesSteamAcfAndEpicJson) {
    const std::string acf = R"(
"AppState"
{
    "appid"         "1091500"
    "name"          "Cyberpunk 2077"
    "installdir"    "Cyberpunk 2077"
}
)";
    auto steam_entry = parseSteamAppManifestAcf(acf, "C:\\Steam\\steamapps");
    ASSERT_TRUE(steam_entry.has_value());
    EXPECT_EQ(steam_entry->id, "steam-1091500");
    EXPECT_EQ(steam_entry->title, "Cyberpunk 2077");
    EXPECT_EQ(steam_entry->platform, "Steam");

    nlohmann::json epic = {
        {"AppName", "Fortnite"},
        {"DisplayName", "Fortnite"},
        {"InstallLocation", "C:\\Epic\\Fortnite"},
        {"LaunchExecutable", "FortniteGame\\Binaries\\Win64\\FortniteClient-Win64-Shipping.exe"}
    };
    auto epic_entry = parseEpicManifestJson(epic);
    ASSERT_TRUE(epic_entry.has_value());
    EXPECT_EQ(epic_entry->id, "epic-Fortnite");
    ASSERT_EQ(epic_entry->executables.size(), 1u);
    EXPECT_EQ(epic_entry->executables[0], "fortniteclient-win64-shipping.exe");
}

TEST(GameLibraryTest, MatchesManualExecutableCaseInsensitive) {
    const auto tmp = std::filesystem::temp_directory_path() / "openmapper_test_games.json";
    std::error_code ec;
    std::filesystem::remove(tmp, ec);

    GameLibrary lib(tmp);
    auto added = lib.addManualGame("Elden Ring", "D:\\Games\\EldenRing\\Game\\eldenring.exe");
    ASSERT_TRUE(added.hasValue());
    ASSERT_TRUE(lib.assignProfile(added.value().id, "elden-profile").hasValue());

    auto matched = lib.matchExecutable("C:\\OtherDrive\\ELDENRING.EXE");
    ASSERT_TRUE(matched.has_value());
    EXPECT_EQ(matched->title, "Elden Ring");
    EXPECT_EQ(matched->assigned_profile_id, "elden-profile");

    std::filesystem::remove(tmp, ec);
}

TEST(GameLibraryTest, DiscoversCoverImageFromGameDirectory) {
    const auto dir = std::filesystem::temp_directory_path() / "openmapper_cover_test";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);

    {
        std::ofstream f(dir / "random.png", std::ios::binary);
        f << "fake";
    }
    {
        std::ofstream f(dir / "game_cover.jpg", std::ios::binary);
        f << "fake-cover";
    }

    auto found = findCoverImageInDir(dir);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found->filename().string(), "game_cover.jpg");

    std::filesystem::remove_all(dir, ec);
}

namespace {
class RecordingSink final : public openmapper::output::IOutputSink {
public:
    void setKeyState(const std::string& key_code, bool pressed) override {
        events.push_back(key_code + (pressed ? ":DOWN" : ":UP"));
    }
    void setMouseButtonState(MouseButtonId, bool) override {}
    void moveMouseRelative(int32_t, int32_t) override {}
    void releaseAllOwned() override {}
    size_t ownedOutputCount() const noexcept override { return 0; }

    std::vector<std::string> events;
};
} // namespace

TEST(MacroRunnerTest, ExecutesBalancedKeySequence) {
    RecordingSink sink;
    MacroRunner runner(sink);
    runner.start();

    runner.enqueue({
        MacroStep{MacroStepType::KeyDown, "C", 0},
        MacroStep{MacroStepType::KeyUp, "C", 15}
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(80));
    runner.stop();

    ASSERT_EQ(sink.events.size(), 2u);
    EXPECT_EQ(sink.events[0], "C:DOWN");
    EXPECT_EQ(sink.events[1], "C:UP");
}
