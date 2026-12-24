#include "openmapper/device/device_manager.hpp"

#include <algorithm>

namespace openmapper::device {

void DeviceManager::registerAdapter(std::unique_ptr<input::IInputAdapter> adapter) {
    if (adapter) {
        adapters_.push_back(std::move(adapter));
    }
}

bool DeviceManager::refreshDevices() {
    std::vector<DeviceInfo> discovered;
    std::unordered_map<std::string, input::IInputAdapter*> routing;

    for (auto& adapter : adapters_) {
        auto list = adapter->enumerateDevices();
        for (auto& dev : list) {
            routing[dev.id] = adapter.get();
            discovered.push_back(std::move(dev));
        }
    }

    std::scoped_lock lock(mutex_);
    bool changed = (discovered.size() != devices_.size());
    if (!changed) {
        for (size_t i = 0; i < discovered.size(); ++i) {
            if (discovered[i].id != devices_[i].id ||
                discovered[i].connected != devices_[i].connected ||
                discovered[i].connection_mode != devices_[i].connection_mode) {
                changed = true;
                break;
            }
        }
    }

    devices_ = std::move(discovered);
    device_to_adapter_ = std::move(routing);
    return changed;
}

std::vector<DeviceInfo> DeviceManager::getConnectedDevices() const {
    std::scoped_lock lock(mutex_);
    return devices_;
}

std::optional<DeviceInfo> DeviceManager::getDevice(const std::string& device_id) const {
    std::scoped_lock lock(mutex_);
    for (const auto& d : devices_) {
        if (d.id == device_id) return d;
    }
    return std::nullopt;
}

std::optional<ControllerState> DeviceManager::pollDevice(const std::string& device_id) {
    input::IInputAdapter* adapter = nullptr;
    {
        std::scoped_lock lock(mutex_);
        auto it = device_to_adapter_.find(device_id);
        if (it == device_to_adapter_.end()) return std::nullopt;
        adapter = it->second;
    }
    return adapter->pollDevice(device_id);
}

Result<void> DeviceManager::setRumble(const std::string& device_id, float left_motor, float right_motor) {
    input::IInputAdapter* adapter = nullptr;
    {
        std::scoped_lock lock(mutex_);
        auto it = device_to_adapter_.find(device_id);
        if (it == device_to_adapter_.end()) {
            return Result<void>::err("DEVICE_NOT_FOUND", "Device not connected: " + device_id);
        }
        adapter = it->second;
    }
    return adapter->setRumble(device_id, left_motor, right_motor);
}

void DeviceManager::closeAll() {
    {
        std::scoped_lock lock(mutex_);
        devices_.clear();
        device_to_adapter_.clear();
    }
    for (auto& adapter : adapters_) {
        adapter->closeAll();
    }
}

} // namespace openmapper::device
