#include "openmapper/hidhide/hidhide_manager.hpp"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <winioctl.h>

#include <algorithm>
#include <cwctype>
#include <fstream>
#include <nlohmann/json.hpp>

namespace openmapper::hidhide {

namespace {

// Official Nefarius HidHide WDM control IOCTLs (\\.\HidHide)
constexpr DWORD kHidHideIoctlType = 32769u; // 0x8001
constexpr DWORD kIoctlGetWhitelist = CTL_CODE(kHidHideIoctlType, 2048u, METHOD_BUFFERED, FILE_READ_DATA);
constexpr DWORD kIoctlSetWhitelist = CTL_CODE(kHidHideIoctlType, 2049u, METHOD_BUFFERED, FILE_READ_DATA);
constexpr DWORD kIoctlGetBlacklist = CTL_CODE(kHidHideIoctlType, 2050u, METHOD_BUFFERED, FILE_READ_DATA);
constexpr DWORD kIoctlSetBlacklist = CTL_CODE(kHidHideIoctlType, 2051u, METHOD_BUFFERED, FILE_READ_DATA);
constexpr DWORD kIoctlGetActive    = CTL_CODE(kHidHideIoctlType, 2052u, METHOD_BUFFERED, FILE_READ_DATA);
constexpr DWORD kIoctlSetActive    = CTL_CODE(kHidHideIoctlType, 2053u, METHOD_BUFFERED, FILE_READ_DATA);

std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    const int src_len = static_cast<int>(s.size());
    const int needed = MultiByteToWideChar(CP_UTF8, 0, s.data(), src_len, nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    const int written = MultiByteToWideChar(CP_UTF8, 0, s.data(), src_len, out.data(), needed);
    if (written <= 0) return {};
    out.resize(static_cast<size_t>(written));
    return out;
}

bool equalsCaseInsensitive(const std::wstring& a, const std::wstring& b) noexcept {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::towlower(a[i]) != std::towlower(b[i])) return false;
    }
    return true;
}

std::vector<wchar_t> encodeMultiSz(const std::vector<std::wstring>& entries) {
    std::vector<wchar_t> buf;
    for (const auto& s : entries) {
        if (s.empty()) continue;
        buf.insert(buf.end(), s.begin(), s.end());
        buf.push_back(L'\0');
    }
    // REG_MULTI_SZ requires double-null termination (even when empty: two null wchars).
    if (buf.empty()) {
        buf.push_back(L'\0');
    }
    buf.push_back(L'\0');
    return buf;
}

std::vector<std::wstring> decodeMultiSz(const std::vector<wchar_t>& buf) {
    std::vector<std::wstring> out;
    size_t i = 0;
    while (i < buf.size() && buf[i] != L'\0') {
        size_t start = i;
        while (i < buf.size() && buf[i] != L'\0') ++i;
        if (i > start) {
            out.emplace_back(buf.data() + start, i - start);
        }
        ++i; // skip null terminator
    }
    return out;
}

class Win32HidHideDriverClient final : public IHidHideDriverClient {
public:
    bool isDriverPresent() const noexcept override {
        return driverPresence() == DriverPresence::Present;
    }

    DriverPresence driverPresence() const noexcept override {
        HANDLE h = openControlDevice();
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
            return DriverPresence::Present;
        }
        const DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) {
            return DriverPresence::NotInstalled;
        }
        return DriverPresence::Inaccessible;
    }

    Result<std::vector<std::wstring>> getWhitelist() const override {
        return getMultiSzIoctl(kIoctlGetWhitelist, "IOCTL_GET_WHITELIST");
    }

    Result<void> setWhitelist(const std::vector<std::wstring>& entries) override {
        return setMultiSzIoctl(kIoctlSetWhitelist, entries, "IOCTL_SET_WHITELIST");
    }

    Result<std::vector<std::wstring>> getBlacklist() const override {
        return getMultiSzIoctl(kIoctlGetBlacklist, "IOCTL_GET_BLACKLIST");
    }

    Result<void> setBlacklist(const std::vector<std::wstring>& entries) override {
        return setMultiSzIoctl(kIoctlSetBlacklist, entries, "IOCTL_SET_BLACKLIST");
    }

    Result<bool> getActive() const override {
        HANDLE h = openControlDevice();
        if (h == INVALID_HANDLE_VALUE) {
            return Result<bool>::err("HIDHIDE_OPEN_FAILED", "Failed to open \\\\.\\HidHide control device.");
        }
        BOOLEAN active = FALSE;
        DWORD bytes_returned = 0;
        const BOOL ok = DeviceIoControl(
            h, kIoctlGetActive, nullptr, 0, &active, sizeof(active), &bytes_returned, nullptr
        );
        CloseHandle(h);
        if (!ok) {
            return Result<bool>::err("HIDHIDE_IOCTL_FAILED", "IOCTL_GET_ACTIVE failed.");
        }
        return Result<bool>::ok(active != FALSE);
    }

    Result<void> setActive(bool active) override {
        HANDLE h = openControlDevice();
        if (h == INVALID_HANDLE_VALUE) {
            return Result<void>::err("HIDHIDE_OPEN_FAILED", "Failed to open \\\\.\\HidHide control device.");
        }
        BOOLEAN val = active ? TRUE : FALSE;
        DWORD bytes_returned = 0;
        const BOOL ok = DeviceIoControl(
            h, kIoctlSetActive, &val, sizeof(val), nullptr, 0, &bytes_returned, nullptr
        );
        CloseHandle(h);
        if (!ok) {
            return Result<void>::err("HIDHIDE_IOCTL_FAILED", "IOCTL_SET_ACTIVE failed.");
        }
        return Result<void>::ok();
    }

    Result<std::wstring> currentProcessNtPath() const override {
        wchar_t win32_path[MAX_PATH]{};
        const DWORD len = GetModuleFileNameW(nullptr, win32_path, MAX_PATH);
        if (len < 3 || win32_path[1] != L':') {
            return Result<std::wstring>::err("PATH_ERROR", "Unable to resolve current executable path.");
        }
        wchar_t drive[3] = {win32_path[0], L':', L'\0'};
        wchar_t nt_device[512]{};
        if (QueryDosDeviceW(drive, nt_device, 512) == 0) {
            return Result<std::wstring>::err("PATH_ERROR", "QueryDosDeviceW failed for executable drive.");
        }
        std::wstring result(nt_device);
        result += (win32_path + 2); // append \path\to\openmapper-core.exe
        return Result<std::wstring>::ok(std::move(result));
    }

private:
    static HANDLE openControlDevice() noexcept {
        return CreateFileW(
            L"\\\\.\\HidHide",
            GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            nullptr
        );
    }

    static Result<std::vector<std::wstring>> getMultiSzIoctl(DWORD ioctl, const char* name) {
        HANDLE h = openControlDevice();
        if (h == INVALID_HANDLE_VALUE) {
            return Result<std::vector<std::wstring>>::err("HIDHIDE_OPEN_FAILED", "Failed to open \\\\.\\HidHide.");
        }
        DWORD needed_bytes = 0;
        if (!DeviceIoControl(h, ioctl, nullptr, 0, nullptr, 0, &needed_bytes, nullptr)) {
            CloseHandle(h);
            return Result<std::vector<std::wstring>>::err("HIDHIDE_IOCTL_FAILED", std::string(name) + " size query failed.");
        }
        if (needed_bytes < sizeof(wchar_t)) {
            CloseHandle(h);
            return Result<std::vector<std::wstring>>::ok({});
        }
        std::vector<wchar_t> buf((needed_bytes + sizeof(wchar_t) - 1) / sizeof(wchar_t), L'\0');
        DWORD returned = 0;
        const BOOL ok = DeviceIoControl(
            h, ioctl, nullptr, 0, buf.data(), static_cast<DWORD>(buf.size() * sizeof(wchar_t)), &returned, nullptr
        );
        CloseHandle(h);
        if (!ok) {
            return Result<std::vector<std::wstring>>::err("HIDHIDE_IOCTL_FAILED", std::string(name) + " read failed.");
        }
        return Result<std::vector<std::wstring>>::ok(decodeMultiSz(buf));
    }

    static Result<void> setMultiSzIoctl(DWORD ioctl, const std::vector<std::wstring>& entries, const char* name) {
        HANDLE h = openControlDevice();
        if (h == INVALID_HANDLE_VALUE) {
            return Result<void>::err("HIDHIDE_OPEN_FAILED", "Failed to open \\\\.\\HidHide.");
        }
        auto buf = encodeMultiSz(entries);
        DWORD returned = 0;
        const BOOL ok = DeviceIoControl(
            h, ioctl, buf.data(), static_cast<DWORD>(buf.size() * sizeof(wchar_t)), nullptr, 0, &returned, nullptr
        );
        CloseHandle(h);
        if (!ok) {
            return Result<void>::err("HIDHIDE_IOCTL_FAILED", std::string(name) + " write failed.");
        }
        return Result<void>::ok();
    }
};

} // namespace

std::unique_ptr<IHidHideDriverClient> createWin32HidHideDriverClient() {
    return std::make_unique<Win32HidHideDriverClient>();
}

HidHideManager::HidHideManager(
    std::filesystem::path recovery_manifest_path,
    std::unique_ptr<IHidHideDriverClient> driver_client
)
    : manifest_path_(std::move(recovery_manifest_path)),
      driver_(driver_client ? std::move(driver_client) : createWin32HidHideDriverClient()) {
    std::scoped_lock lock(mutex_);
    loadManifestLocked();
}

bool HidHideManager::isDriverInstalled() const noexcept {
    return driver_ && driver_->isDriverPresent();
}

HidHideStatus HidHideManager::status() const {
    std::scoped_lock lock(mutex_);
    const bool installed = isDriverInstalled();
    bool active = false;
    if (installed) {
        if (auto act = driver_->getActive()) {
            active = act.value();
        }
    }
    return HidHideStatus{installed, active, owned_hidden_devices_};
}

Result<void> HidHideManager::hideDevice(const std::string& device_instance_id, bool virtual_output_active) {
    if (device_instance_id.empty()) {
        return Result<void>::err("INVALID_DEVICE_ID", "Device instance ID cannot be empty.");
    }
    if (!virtual_output_active) {
        return Result<void>::err(
            "VIRTUAL_OUTPUT_REQUIRED",
            "Refusing to hide physical controller while virtual controller output is not active (Spec §13.2)."
        );
    }
    if (!isDriverInstalled()) {
        return Result<void>::err(
            "HIDHIDE_NOT_INSTALLED",
            "HidHide driver (\\\\.\\HidHide) is not installed on this system."
        );
    }

    std::scoped_lock lock(mutex_);

    // 1. Ensure current OpenMapper process is whitelisted in HidHide so Core can still read the physical device.
    auto proc_nt = driver_->currentProcessNtPath();
    if (!proc_nt) {
        return Result<void>::err(proc_nt.error().code, proc_nt.error().message);
    }
    auto wl = driver_->getWhitelist();
    if (!wl) {
        return Result<void>::err(wl.error().code, wl.error().message);
    }
    bool already_whitelisted = false;
    for (const auto& entry : wl.value()) {
        if (equalsCaseInsensitive(entry, proc_nt.value())) {
            already_whitelisted = true;
            break;
        }
    }
    if (!already_whitelisted) {
        auto next_wl = wl.value();
        next_wl.push_back(proc_nt.value());
        auto set_wl = driver_->setWhitelist(next_wl);
        if (!set_wl) {
            return set_wl;
        }
    }

    // 2. Append device_instance_id to HidHide driver blacklist (preserving all existing entries).
    const std::wstring target_wide = utf8ToWide(device_instance_id);
    auto bl = driver_->getBlacklist();
    if (!bl) {
        return Result<void>::err(bl.error().code, bl.error().message);
    }
    auto next_bl = bl.value();
    bool already_blacklisted = false;
    for (const auto& entry : next_bl) {
        if (equalsCaseInsensitive(entry, target_wide)) {
            already_blacklisted = true;
            break;
        }
    }
    if (!already_blacklisted) {
        next_bl.push_back(target_wide);
        auto set_bl = driver_->setBlacklist(next_bl);
        if (!set_bl) {
            return set_bl;
        }
    }

    // 3. Activate HidHide cloaking in the driver.
    auto set_act = driver_->setActive(true);
    if (!set_act) {
        return set_act;
    }

    // 4. Record ownership in recovery manifest ONLY after driver IOCTLs succeeded.
    if (std::find(owned_hidden_devices_.begin(), owned_hidden_devices_.end(), device_instance_id) == owned_hidden_devices_.end()) {
        owned_hidden_devices_.push_back(device_instance_id);
        saveManifestLocked();
    }
    return Result<void>::ok();
}

Result<void> HidHideManager::unhideDevice(const std::string& device_instance_id) {
    std::scoped_lock lock(mutex_);
    auto it = std::find(owned_hidden_devices_.begin(), owned_hidden_devices_.end(), device_instance_id);
    if (it == owned_hidden_devices_.end()) {
        return Result<void>::err("NOT_OWNED", "Device is not in OpenMapper's owned hidden list.");
    }

    if (isDriverInstalled()) {
        const std::wstring target_wide = utf8ToWide(device_instance_id);
        auto bl = driver_->getBlacklist();
        if (!bl) {
            return Result<void>::err(bl.error().code, bl.error().message);
        }
        std::vector<std::wstring> next_bl;
        next_bl.reserve(bl.value().size());
        for (const auto& entry : bl.value()) {
            if (!equalsCaseInsensitive(entry, target_wide)) {
                next_bl.push_back(entry);
            }
        }
        auto set_bl = driver_->setBlacklist(next_bl);
        if (!set_bl) {
            return set_bl;
        }
    }

    owned_hidden_devices_.erase(it);
    saveManifestLocked();
    return Result<void>::ok();
}

size_t HidHideManager::recoverAllOwned() {
    std::scoped_lock lock(mutex_);
    const size_t count = owned_hidden_devices_.size();
    if (count == 0) return 0;

    const DriverPresence presence = driver_ ? driver_->driverPresence() : DriverPresence::NotInstalled;
    if (presence == DriverPresence::Inaccessible) {
        // CRITICAL: Driver exists or failed transiently (e.g. access denied / busy).
        // Never wipe recovery manifest when driver access failed!
        return 0;
    }

    if (presence == DriverPresence::Present) {
        auto bl = driver_->getBlacklist();
        if (!bl) {
            // Preserve recovery manifest so a subsequent retry can still unhide the device!
            return 0;
        }
        std::vector<std::wstring> owned_wide;
        owned_wide.reserve(owned_hidden_devices_.size());
        for (const auto& id : owned_hidden_devices_) {
            owned_wide.push_back(utf8ToWide(id));
        }
        std::vector<std::wstring> next_bl;
        next_bl.reserve(bl.value().size());
        for (const auto& entry : bl.value()) {
            bool is_owned = false;
            for (const auto& ow : owned_wide) {
                if (equalsCaseInsensitive(entry, ow)) {
                    is_owned = true;
                    break;
                }
            }
            if (!is_owned) {
                next_bl.push_back(entry); // Preserve all unrelated user HidHide rules!
            }
        }
        auto set_res = driver_->setBlacklist(next_bl);
        if (!set_res) {
            // CRITICAL: Do NOT clear recovery manifest if driver blacklist update failed!
            return 0;
        }
    }

    owned_hidden_devices_.clear();
    saveManifestLocked();
    return count;
}

void HidHideManager::loadManifestLocked() {
    owned_hidden_devices_.clear();
    std::ifstream f(manifest_path_);
    if (!f) return;
    try {
        auto j = nlohmann::json::parse(f);
        if (j.contains("owned_hidden_devices") && j["owned_hidden_devices"].is_array()) {
            for (const auto& item : j["owned_hidden_devices"]) {
                if (item.is_string()) owned_hidden_devices_.push_back(item.get<std::string>());
            }
        }
    } catch (...) {
        // Ignore corrupt recovery file
    }
}

void HidHideManager::saveManifestLocked() const {
    std::error_code ec;
    std::filesystem::create_directories(manifest_path_.parent_path(), ec);
    nlohmann::json root = {
        {"schema_version", 1},
        {"owned_hidden_devices", owned_hidden_devices_}
    };
    std::ofstream f(manifest_path_, std::ios::trunc);
    if (f) f << root.dump(2);
}

} // namespace openmapper::hidhide
