#pragma once

#include "openmapper/input/input_adapter.hpp"

#include <memory>
#include <mutex>
#include <unordered_map>

namespace openmapper::input {

// Windows HID adapter targeting Sony DualSense / DualShock 4 and Switch Pro controllers.
class HidAdapter final : public IInputAdapter {
public:
    HidAdapter();
    ~HidAdapter() override;

    std::string_view name() const noexcept override { return "WindowsHID"; }
    std::vector<DeviceInfo> enumerateDevices() override;
    std::optional<ControllerState> pollDevice(const std::string& device_id) override;
    Result<void> setRumble(const std::string& device_id, float left_motor, float right_motor) override;
    void closeAll() override;

private:
    struct OpenHidDevice;
    std::mutex mutex_;
    std::unordered_map<std::string, std::unique_ptr<OpenHidDevice>> open_devices_;
};

} // namespace openmapper::input
