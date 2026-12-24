#pragma once

#include "openmapper/domain/types.hpp"
#include "openmapper/input/input_adapter.hpp"

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace openmapper::device {

class DeviceManager {
public:
    DeviceManager() = default;

    void registerAdapter(std::unique_ptr<input::IInputAdapter> adapter);

    // Refreshes device list across all adapters. Returns true if device topology changed.
    bool refreshDevices();

    std::vector<DeviceInfo> getConnectedDevices() const;
    std::optional<DeviceInfo> getDevice(const std::string& device_id) const;
    std::optional<ControllerState> pollDevice(const std::string& device_id);
    Result<void> setRumble(const std::string& device_id, float left_motor, float right_motor);
    void closeAll();

private:
    std::vector<std::unique_ptr<input::IInputAdapter>> adapters_;
    mutable std::mutex mutex_;
    std::vector<DeviceInfo> devices_;
    std::unordered_map<std::string, input::IInputAdapter*> device_to_adapter_;
};

} // namespace openmapper::device
