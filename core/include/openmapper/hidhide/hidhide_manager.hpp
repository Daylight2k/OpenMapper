#pragma once

#include "openmapper/domain/result.hpp"

#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace openmapper::hidhide {

enum class DriverPresence : uint8_t {
    NotInstalled = 0, // Driver device node does not exist (ERROR_FILE_NOT_FOUND / ERROR_PATH_NOT_FOUND)
    Present,          // Driver opened successfully
    Inaccessible      // Driver exists or open failed transiently (e.g. ERROR_ACCESS_DENIED / busy)
};

// Abstraction over the Win32 \\.\HidHide DeviceIoControl driver interface.
// Production uses Win32HidHideDriverClient; unit tests inject a mock client.
class IHidHideDriverClient {
public:
    virtual ~IHidHideDriverClient() = default;

    virtual bool isDriverPresent() const noexcept = 0;
    virtual DriverPresence driverPresence() const noexcept {
        return isDriverPresent() ? DriverPresence::Present : DriverPresence::NotInstalled;
    }
    virtual Result<std::vector<std::wstring>> getWhitelist() const = 0;
    virtual Result<void> setWhitelist(const std::vector<std::wstring>& entries) = 0;
    virtual Result<std::vector<std::wstring>> getBlacklist() const = 0;
    virtual Result<void> setBlacklist(const std::vector<std::wstring>& entries) = 0;
    virtual Result<bool> getActive() const = 0;
    virtual Result<void> setActive(bool active) = 0;
    virtual Result<std::wstring> currentProcessNtPath() const = 0;
};

// Real Win32 \\.\HidHide IOCTL client (CTL_CODE(32769, 2048..2053, METHOD_BUFFERED, FILE_READ_DATA)).
std::unique_ptr<IHidHideDriverClient> createWin32HidHideDriverClient();

struct HidHideStatus {
    bool driver_installed = false;
    bool cloaking_active = false;
    std::vector<std::string> owned_hidden_devices;
};

// Safe, opt-in physical device hiding manager (Spec §13.2).
// Enforces that physical devices are NEVER hidden unless a virtual output is verified active,
// communicates directly with the HidHide driver via DeviceIoControl, and persists OpenMapper-owned
// hidden device instance IDs for crash/shutdown recovery without affecting unrelated user rules.
class HidHideManager {
public:
    explicit HidHideManager(
        std::filesystem::path recovery_manifest_path,
        std::unique_ptr<IHidHideDriverClient> driver_client = nullptr
    );

    bool isDriverInstalled() const noexcept;
    HidHideStatus status() const;

    // Refuses to hide unless virtual_output_active == true (prevents locking user out of their controller).
    // Whitelists current OpenMapper executable, appends device_instance_id to HidHide blacklist,
    // enables cloaking, and records ownership in recovery manifest ONLY if driver IOCTLs succeed.
    Result<void> hideDevice(const std::string& device_instance_id, bool virtual_output_active);

    // Removes device_instance_id from HidHide driver blacklist and recovery manifest.
    Result<void> unhideDevice(const std::string& device_instance_id);

    // Restores ONLY devices owned by OpenMapper from the HidHide driver blacklist (never touches user rules).
    size_t recoverAllOwned();

private:
    void loadManifestLocked();
    void saveManifestLocked() const;

    std::filesystem::path manifest_path_;
    std::unique_ptr<IHidHideDriverClient> driver_;
    mutable std::mutex mutex_;
    std::vector<std::string> owned_hidden_devices_;
};

} // namespace openmapper::hidhide
