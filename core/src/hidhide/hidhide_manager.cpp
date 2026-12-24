#include "openmapper/hidhide/hidhide_manager.hpp"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>

namespace openmapper::hidhide {

HidHideManager::HidHideManager(std::filesystem::path recovery_manifest_path)
    : manifest_path_(std::move(recovery_manifest_path)) {
    std::scoped_lock lock(mutex_);
    loadManifestLocked();
}

bool HidHideManager::isDriverInstalled() const noexcept {
    HANDLE h = CreateFileW(
        L"\\\\.\\HidHide",
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (h != INVALID_HANDLE_VALUE) {
        CloseHandle(h);
        return true;
    }
    return false;
}

HidHideStatus HidHideManager::status() const {
    std::scoped_lock lock(mutex_);
    return HidHideStatus{isDriverInstalled(), owned_hidden_devices_};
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
    owned_hidden_devices_.erase(it);
    saveManifestLocked();
    return Result<void>::ok();
}

size_t HidHideManager::recoverAllOwned() {
    std::scoped_lock lock(mutex_);
    const size_t count = owned_hidden_devices_.size();
    if (count > 0) {
        owned_hidden_devices_.clear();
        saveManifestLocked();
    }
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
