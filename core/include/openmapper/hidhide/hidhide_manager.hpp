#pragma once

#include "openmapper/domain/result.hpp"

#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace openmapper::hidhide {

struct HidHideStatus {
    bool driver_installed = false;
    std::vector<std::string> owned_hidden_devices;
};

// Safe, opt-in physical device hiding manager (Spec §13.2).
// Enforces that physical devices are NEVER hidden unless a virtual output is verified active,
// and persists OpenMapper-owned hidden device IDs for crash/shutdown recovery.
class HidHideManager {
public:
    explicit HidHideManager(std::filesystem::path recovery_manifest_path);

    bool isDriverInstalled() const noexcept;
    HidHideStatus status() const;

    // Refuses to hide unless virtual_output_active == true (prevents locking user out of their controller).
    Result<void> hideDevice(const std::string& device_instance_id, bool virtual_output_active);
    Result<void> unhideDevice(const std::string& device_instance_id);

    // Restores ONLY devices owned by OpenMapper (never unhides unrelated user rules).
    size_t recoverAllOwned();

private:
    void loadManifestLocked();
    void saveManifestLocked() const;

    std::filesystem::path manifest_path_;
    mutable std::mutex mutex_;
    std::vector<std::string> owned_hidden_devices_;
};

} // namespace openmapper::hidhide
