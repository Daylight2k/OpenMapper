#include "openmapper/game_monitor/game_library.hpp"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <shellapi.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <regex>
#include <sstream>

namespace openmapper::game_monitor {

namespace {

std::string toLowerAscii(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

std::string unescapeVdfPath(std::string s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == '\\') {
            out.push_back('\\');
            ++i;
        } else {
            out.push_back(s[i]);
        }
    }
    return out;
}

std::optional<std::string> extractVdfKeyValue(std::string_view text, std::string_view key) {
    const std::string pattern = "\"" + std::string(key) + "\"\\s+\"([^\"]+)\"";
    std::regex re(pattern, std::regex::icase);
    std::cmatch match;
    if (std::regex_search(text.data(), text.data() + text.size(), match, re) && match.size() >= 2) {
        return unescapeVdfPath(match[1].str());
    }
    return std::nullopt;
}

std::vector<std::string> discoverExecutablesInDir(const std::filesystem::path& dir) {
    std::vector<std::string> exes;
    std::error_code ec;
    if (!std::filesystem::exists(dir, ec)) return exes;

    auto isIgnoredHelper = [](const std::string& lower_name) {
        return lower_name.find("unins") != std::string::npos ||
               lower_name.find("crash") != std::string::npos ||
               lower_name.find("redist") != std::string::npos ||
               lower_name.find("setup") != std::string::npos ||
               lower_name.find("unitycrashhandler") != std::string::npos;
    };

    // Scan top-level and 1 level deep for game executables
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (entry.is_regular_file() && toLowerAscii(entry.path().extension().string()) == ".exe") {
            auto name = toLowerAscii(entry.path().filename().string());
            if (!isIgnoredHelper(name)) exes.push_back(std::move(name));
        } else if (entry.is_directory()) {
            std::error_code ec2;
            for (const auto& sub : std::filesystem::directory_iterator(entry.path(), ec2)) {
                if (sub.is_regular_file() && toLowerAscii(sub.path().extension().string()) == ".exe") {
                    auto name = toLowerAscii(sub.path().filename().string());
                    if (!isIgnoredHelper(name)) exes.push_back(std::move(name));
                }
            }
        }
        if (exes.size() >= 6) break;
    }
    return exes;
}

std::optional<std::filesystem::path> querySteamRootPath() {
    HKEY key = nullptr;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return std::nullopt;
    }
    char buf[MAX_PATH]{};
    DWORD size = sizeof(buf);
    DWORD type = 0;
    const LSTATUS status = RegQueryValueExA(key, "SteamPath", nullptr, &type, reinterpret_cast<LPBYTE>(buf), &size);
    RegCloseKey(key);
    if (status == ERROR_SUCCESS && type == REG_SZ && buf[0] != '\0') {
        return std::filesystem::path(buf);
    }
    return std::nullopt;
}

std::string base64Encode(const std::vector<uint8_t>& data) {
    static constexpr char kTable[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((data.size() + 2) / 3) * 4);
    for (size_t i = 0; i < data.size(); i += 3) {
        const uint32_t b0 = data[i];
        const uint32_t b1 = (i + 1 < data.size()) ? data[i + 1] : 0;
        const uint32_t b2 = (i + 2 < data.size()) ? data[i + 2] : 0;
        const uint32_t triple = (b0 << 16) | (b1 << 8) | b2;
        out.push_back(kTable[(triple >> 18) & 0x3F]);
        out.push_back(kTable[(triple >> 12) & 0x3F]);
        out.push_back((i + 1 < data.size()) ? kTable[(triple >> 6) & 0x3F] : '=');
        out.push_back((i + 2 < data.size()) ? kTable[triple & 0x3F] : '=');
    }
    return out;
}

std::string imageFileToDataUrl(const std::filesystem::path& path) {
    constexpr size_t kMaxCoverBytes = 1024 * 1024; // 1 MiB cap
    std::error_code ec;
    const auto sz = std::filesystem::file_size(path, ec);
    if (ec || sz == 0 || sz > kMaxCoverBytes) return {};

    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    std::vector<uint8_t> bytes(static_cast<size_t>(sz));
    if (!f.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(sz))) return {};

    const auto ext = toLowerAscii(path.extension().string());
    std::string mime = "image/jpeg";
    if (ext == ".png") mime = "image/png";
    else if (ext == ".webp") mime = "image/webp";
    else if (ext == ".bmp") mime = "image/bmp";
    else if (ext == ".ico") mime = "image/x-icon";

    return "data:" + mime + ";base64," + base64Encode(bytes);
}

std::string extractExeIconDataUrl(const std::filesystem::path& exe_path) {
    std::error_code ec;
    if (!std::filesystem::exists(exe_path, ec)) return {};

    HICON hicon = nullptr;
    if (ExtractIconExW(exe_path.c_str(), 0, &hicon, nullptr, 1) == 0 || !hicon) {
        return {};
    }

    ICONINFO icon_info{};
    if (!GetIconInfo(hicon, &icon_info)) {
        DestroyIcon(hicon);
        return {};
    }

    BITMAP bmp{};
    GetObjectW(icon_info.hbmColor ? icon_info.hbmColor : icon_info.hbmMask, sizeof(BITMAP), &bmp);
    const int w = (bmp.bmWidth > 0 && bmp.bmWidth <= 256) ? bmp.bmWidth : 32;
    const int h = (bmp.bmHeight > 0 && bmp.bmHeight <= 256) ? bmp.bmHeight : 32;

    HDC hdc = GetDC(nullptr);
    HDC mem_dc = CreateCompatibleDC(hdc);

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = h; // bottom-up standard BMP
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP dib = CreateDIBSection(mem_dc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    std::string data_url;

    if (dib && bits) {
        HGDIOBJ old_obj = SelectObject(mem_dc, dib);
        std::memset(bits, 0, static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
        DrawIconEx(mem_dc, 0, 0, hicon, w, h, 0, nullptr, DI_NORMAL);
        SelectObject(mem_dc, old_obj);

        const uint32_t pixel_bytes = static_cast<uint32_t>(w * h * 4);
        const uint32_t file_size = 14 + 40 + pixel_bytes;
        std::vector<uint8_t> bmp_file(file_size, 0);
        // BITMAPFILEHEADER (14 bytes)
        bmp_file[0] = 'B';
        bmp_file[1] = 'M';
        std::memcpy(&bmp_file[2], &file_size, 4);
        const uint32_t pixel_offset = 54;
        std::memcpy(&bmp_file[10], &pixel_offset, 4);
        // BITMAPINFOHEADER (40 bytes)
        std::memcpy(&bmp_file[14], &bmi.bmiHeader, 40);
        std::memcpy(&bmp_file[54], bits, pixel_bytes);

        data_url = "data:image/bmp;base64," + base64Encode(bmp_file);
        DeleteObject(dib);
    }

    DeleteDC(mem_dc);
    ReleaseDC(nullptr, hdc);
    if (icon_info.hbmColor) DeleteObject(icon_info.hbmColor);
    if (icon_info.hbmMask) DeleteObject(icon_info.hbmMask);
    DestroyIcon(hicon);
    return data_url;
}

void resolveGameCover(GameEntry& entry, const std::optional<std::filesystem::path>& steam_root = std::nullopt) {
    // 1. Steam local library cache (exact 600x900 portrait box art!)
    if (entry.platform == "Steam" && entry.id.rfind("steam-", 0) == 0) {
        const std::string appid = entry.id.substr(6);
        auto root = steam_root ? steam_root : querySteamRootPath();
        if (root) {
            const auto cache = *root / "appcache" / "librarycache";
            const std::filesystem::path candidates[] = {
                cache / (appid + "_library_600x900.jpg"),
                cache / appid / "library_600x900.jpg",
                cache / (appid + "_library_capsule.jpg"),
                cache / appid / "library_capsule.jpg",
                cache / (appid + "_header.jpg"),
                cache / appid / "header.jpg",
            };
            std::error_code ec;
            for (const auto& c : candidates) {
                if (std::filesystem::exists(c, ec)) {
                    auto url = imageFileToDataUrl(c);
                    if (!url.empty()) {
                        entry.cover_path = c.string();
                        entry.cover_data_url = std::move(url);
                        return;
                    }
                }
            }
        }
    }

    // 2. Search for cover/poster/art image files inside the game's install_dir
    if (!entry.install_dir.empty()) {
        if (auto found = findCoverImageInDir(entry.install_dir)) {
            auto url = imageFileToDataUrl(*found);
            if (!url.empty()) {
                entry.cover_path = found->string();
                entry.cover_data_url = std::move(url);
                return;
            }
        }
    }

    // 3. Fallback: extract embedded icon directly from the game's executable
    if (!entry.install_dir.empty() && !entry.executables.empty()) {
        const auto exe_full = std::filesystem::path(entry.install_dir) / entry.executables.front();
        auto icon_url = extractExeIconDataUrl(exe_full);
        if (!icon_url.empty()) {
            entry.cover_path = exe_full.string();
            entry.cover_data_url = std::move(icon_url);
        }
    }
}

} // namespace

std::optional<std::filesystem::path> findCoverImageInDir(const std::filesystem::path& dir) {
    std::error_code ec;
    if (!std::filesystem::exists(dir, ec) || !std::filesystem::is_directory(dir, ec)) {
        return std::nullopt;
    }

    auto scoreCandidate = [](const std::filesystem::path& p) -> int {
        const auto ext = toLowerAscii(p.extension().string());
        if (ext != ".jpg" && ext != ".jpeg" && ext != ".png" && ext != ".webp") return -1;
        const auto stem = toLowerAscii(p.stem().string());
        if (stem.find("cover") != std::string::npos || stem.find("poster") != std::string::npos) return 100;
        if (stem.find("boxart") != std::string::npos || stem.find("capsule") != std::string::npos) return 95;
        if (stem.find("banner") != std::string::npos || stem.find("art") != std::string::npos) return 80;
        if (stem.find("logo") != std::string::npos || stem.find("icon") != std::string::npos) return 60;
        return 20;
    };

    std::optional<std::filesystem::path> best;
    int best_score = -1;

    auto consider = [&](const std::filesystem::path& p) {
        const int s = scoreCandidate(p);
        if (s > best_score) {
            best_score = s;
            best = p;
        }
    };

    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (entry.is_regular_file()) {
            consider(entry.path());
        } else if (entry.is_directory()) {
            std::error_code ec2;
            int checked = 0;
            for (const auto& sub : std::filesystem::directory_iterator(entry.path(), ec2)) {
                if (sub.is_regular_file()) consider(sub.path());
                if (++checked >= 24) break;
            }
        }
    }
    return best;
}

std::string normalizeExeName(std::string_view path_or_name) {
    std::filesystem::path p(path_or_name);
    return toLowerAscii(p.filename().string());
}

std::vector<std::string> parseSteamLibraryFoldersVdf(std::string_view vdf_content) {
    std::vector<std::string> paths;
    std::regex re("\"path\"\\s+\"([^\"]+)\"", std::regex::icase);
    std::cregex_iterator it(vdf_content.data(), vdf_content.data() + vdf_content.size(), re);
    std::cregex_iterator end;
    for (; it != end; ++it) {
        if (it->size() >= 2) {
            paths.push_back(unescapeVdfPath((*it)[1].str()));
        }
    }
    return paths;
}

std::optional<GameEntry> parseSteamAppManifestAcf(std::string_view acf_content, const std::filesystem::path& steamapps_dir) {
    const auto appid = extractVdfKeyValue(acf_content, "appid");
    const auto name = extractVdfKeyValue(acf_content, "name");
    const auto installdir = extractVdfKeyValue(acf_content, "installdir");
    if (!appid || !name || !installdir) return std::nullopt;

    // Skip Steamworks Common Redistributables (228980)
    if (*appid == "228980") return std::nullopt;

    const auto full_dir = steamapps_dir / "common" / *installdir;
    GameEntry entry{};
    entry.id = "steam-" + *appid;
    entry.title = *name;
    entry.platform = "Steam";
    entry.install_dir = full_dir.string();
    entry.executables = discoverExecutablesInDir(full_dir);
    return entry;
}

std::optional<GameEntry> parseEpicManifestJson(const nlohmann::json& j) {
    if (!j.is_object()) return std::nullopt;
    const std::string app_name = j.value("AppName", std::string());
    const std::string display_name = j.value("DisplayName", std::string());
    const std::string install_loc = j.value("InstallLocation", std::string());
    const std::string launch_exe = j.value("LaunchExecutable", std::string());
    if (app_name.empty() || display_name.empty()) return std::nullopt;

    GameEntry entry{};
    entry.id = "epic-" + app_name;
    entry.title = display_name;
    entry.platform = "Epic";
    entry.install_dir = install_loc;
    if (!launch_exe.empty()) {
        entry.executables.push_back(normalizeExeName(launch_exe));
    }
    return entry;
}

nlohmann::json gameEntryToJson(const GameEntry& g) {
    return {
        {"id", g.id},
        {"title", g.title},
        {"platform", g.platform},
        {"install_dir", g.install_dir},
        {"executables", g.executables},
        {"assigned_profile_id", g.assigned_profile_id},
        {"cover_path", g.cover_path},
        {"cover_data_url", g.cover_data_url}
    };
}

GameLibrary::GameLibrary(std::filesystem::path storage_file)
    : storage_file_(std::move(storage_file)) {
    load();
}

void GameLibrary::load() {
    games_.clear();
    std::ifstream f(storage_file_);
    if (!f) return;
    try {
        nlohmann::json j = nlohmann::json::parse(f);
        const std::string fb = j.value("fallback_policy", std::string("desktop_profile"));
        fallback_policy_ = (fb == "keep_last")
            ? FallbackPolicy::KeepLastGameProfile
            : FallbackPolicy::DesktopProfile;

        if (j.contains("games") && j["games"].is_array()) {
            for (const auto& gj : j["games"]) {
                GameEntry g{};
                g.id = gj.value("id", std::string());
                g.title = gj.value("title", std::string());
                g.platform = gj.value("platform", std::string("Manual"));
                g.install_dir = gj.value("install_dir", std::string());
                g.assigned_profile_id = gj.value("assigned_profile_id", std::string());
                g.cover_path = gj.value("cover_path", std::string());
                if (gj.contains("executables") && gj["executables"].is_array()) {
                    for (const auto& e : gj["executables"]) {
                        if (e.is_string()) g.executables.push_back(normalizeExeName(e.get<std::string>()));
                    }
                }
                if (!g.id.empty() && !g.title.empty()) {
                    resolveGameCover(g);
                    games_.push_back(std::move(g));
                }
            }
        }
    } catch (...) {
        // Keep empty on corrupt storage
    }
}

void GameLibrary::save() const {
    std::error_code ec;
    std::filesystem::create_directories(storage_file_.parent_path(), ec);
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& g : games_) {
        // Persist lightweight metadata (re-resolve base64 cover from disk on load to keep games.json small)
        arr.push_back({
            {"id", g.id},
            {"title", g.title},
            {"platform", g.platform},
            {"install_dir", g.install_dir},
            {"executables", g.executables},
            {"assigned_profile_id", g.assigned_profile_id},
            {"cover_path", g.cover_path}
        });
    }

    nlohmann::json root = {
        {"schema_version", 1},
        {"fallback_policy", fallback_policy_ == FallbackPolicy::KeepLastGameProfile ? "keep_last" : "desktop_profile"},
        {"games", arr}
    };
    std::ofstream f(storage_file_, std::ios::trunc);
    if (f) f << root.dump(2);
}

std::vector<GameEntry> GameLibrary::scanInstalledGames() {
    std::vector<GameEntry> discovered;

    // 1. Steam Scanner
    try {
        if (auto steam_root = querySteamRootPath()) {
            std::vector<std::filesystem::path> library_roots{*steam_root};
            const auto vdf_path = *steam_root / "steamapps" / "libraryfolders.vdf";
            if (std::ifstream vf(vdf_path); vf) {
                std::stringstream ss;
                ss << vf.rdbuf();
                for (const auto& lib : parseSteamLibraryFoldersVdf(ss.str())) {
                    std::filesystem::path lp(lib);
                    if (lp != *steam_root) library_roots.push_back(std::move(lp));
                }
            }

            for (const auto& root : library_roots) {
                const auto steamapps = root / "steamapps";
                std::error_code ec;
                if (!std::filesystem::exists(steamapps, ec)) continue;
                for (const auto& entry : std::filesystem::directory_iterator(steamapps, ec)) {
                    if (!entry.is_regular_file()) continue;
                    const auto fname = entry.path().filename().string();
                    if (fname.rfind("appmanifest_", 0) == 0 && entry.path().extension() == ".acf") {
                        std::ifstream af(entry.path());
                        if (!af) continue;
                        std::stringstream ss;
                        ss << af.rdbuf();
                        if (auto parsed = parseSteamAppManifestAcf(ss.str(), steamapps)) {
                            resolveGameCover(*parsed, steam_root);
                            discovered.push_back(std::move(*parsed));
                        }
                    }
                }
            }
        }
    } catch (...) {
        // Modular scanner isolation (Spec §4.6)
    }

    // 2. Epic Games Scanner
    try {
        const std::filesystem::path epic_dir = "C:\\ProgramData\\Epic\\EpicGamesLauncher\\Data\\Manifests";
        std::error_code ec;
        if (std::filesystem::exists(epic_dir, ec)) {
            for (const auto& entry : std::filesystem::directory_iterator(epic_dir, ec)) {
                if (!entry.is_regular_file() || entry.path().extension() != ".item") continue;
                std::ifstream ef(entry.path());
                if (!ef) continue;
                auto j = nlohmann::json::parse(ef, nullptr, false);
                if (auto parsed = parseEpicManifestJson(j)) {
                    resolveGameCover(*parsed);
                    discovered.push_back(std::move(*parsed));
                }
            }
        }
    } catch (...) {
        // Modular scanner isolation
    }

    // Merge discovered entries while preserving existing profile assignments
    for (auto& d : discovered) {
        auto it = std::find_if(games_.begin(), games_.end(), [&](const GameEntry& g) { return g.id == d.id; });
        if (it == games_.end()) {
            games_.push_back(std::move(d));
        } else {
            it->title = d.title;
            it->install_dir = d.install_dir;
            if (!d.cover_data_url.empty()) {
                it->cover_path = d.cover_path;
                it->cover_data_url = d.cover_data_url;
            }
            if (!d.executables.empty() && it->executables.empty()) {
                it->executables = std::move(d.executables);
            }
        }
    }

    save();
    return games_;
}

Result<GameEntry> GameLibrary::addManualGame(const std::string& title, const std::string& executable_path) {
    if (executable_path.empty()) {
        return Result<GameEntry>::err("INVALID_EXE", "Executable path cannot be empty.");
    }
    const std::string exe_name = normalizeExeName(executable_path);
    if (exe_name.empty()) {
        return Result<GameEntry>::err("INVALID_EXE", "Could not extract executable filename.");
    }

    std::string id = "manual-";
    for (char c : exe_name) {
        if (std::isalnum(static_cast<unsigned char>(c))) id.push_back(c);
        else id.push_back('-');
    }

    GameEntry entry{};
    entry.id = id;
    entry.title = title.empty() ? exe_name : title;
    entry.platform = "Manual";
    entry.install_dir = std::filesystem::path(executable_path).parent_path().string();
    entry.executables = {exe_name};
    resolveGameCover(entry);

    auto it = std::find_if(games_.begin(), games_.end(), [&](const GameEntry& g) { return g.id == entry.id; });
    if (it != games_.end()) {
        *it = entry;
    } else {
        games_.push_back(entry);
    }
    save();
    return Result<GameEntry>::ok(std::move(entry));
}

Result<void> GameLibrary::addExecutableToGame(const std::string& game_id, const std::string& executable_path) {
    const std::string exe_name = normalizeExeName(executable_path);
    if (exe_name.empty()) {
        return Result<void>::err("INVALID_EXE", "Could not extract executable filename.");
    }
    auto it = std::find_if(games_.begin(), games_.end(), [&](const GameEntry& g) { return g.id == game_id; });
    if (it == games_.end()) {
        return Result<void>::err("GAME_NOT_FOUND", "Game not found: " + game_id);
    }
    if (std::find(it->executables.begin(), it->executables.end(), exe_name) == it->executables.end()) {
        it->executables.push_back(exe_name);
        save();
    }
    return Result<void>::ok();
}

Result<void> GameLibrary::setGamePriority(const std::string& game_id, int32_t priority) {
    auto it = std::find_if(games_.begin(), games_.end(), [&](const GameEntry& g) { return g.id == game_id; });
    if (it == games_.end()) {
        return Result<void>::err("GAME_NOT_FOUND", "Game not found: " + game_id);
    }
    it->priority = priority;
    save();
    return Result<void>::ok();
}

Result<void> GameLibrary::assignProfile(const std::string& game_id, const std::string& profile_id) {
    auto it = std::find_if(games_.begin(), games_.end(), [&](const GameEntry& g) { return g.id == game_id; });
    if (it == games_.end()) {
        return Result<void>::err("GAME_NOT_FOUND", "Game not found: " + game_id);
    }
    it->assigned_profile_id = profile_id;
    save();
    return Result<void>::ok();
}

Result<void> GameLibrary::removeGame(const std::string& game_id) {
    auto it = std::find_if(games_.begin(), games_.end(), [&](const GameEntry& g) { return g.id == game_id; });
    if (it == games_.end()) {
        return Result<void>::err("GAME_NOT_FOUND", "Game not found: " + game_id);
    }
    games_.erase(it);
    save();
    return Result<void>::ok();
}

std::optional<GameEntry> GameLibrary::matchExecutable(std::string_view full_exe_path) const {
    const std::string target = normalizeExeName(full_exe_path);
    if (target.empty()) return std::nullopt;
    const std::string target_dir = toLowerAscii(std::filesystem::path(full_exe_path).parent_path().string());

    std::optional<GameEntry> best;
    int32_t best_score = INT32_MIN;

    for (const auto& g : games_) {
        bool matched = false;
        for (const auto& exe : g.executables) {
            if (normalizeExeName(exe) == target) {
                matched = true;
                break;
            }
        }
        if (!matched) continue;

        // Priority resolution: exact install_dir match adds +1000 bonus over filename-only match.
        int32_t score = g.priority;
        if (!target_dir.empty() && !g.install_dir.empty() &&
            target_dir.find(toLowerAscii(g.install_dir)) != std::string::npos) {
            score += 1000;
        }
        if (!best || score > best_score) {
            best = g;
            best_score = score;
        }
    }
    return best;
}

void GameLibrary::setFallbackPolicy(FallbackPolicy policy) {
    fallback_policy_ = policy;
    save();
}

} // namespace openmapper::game_monitor
