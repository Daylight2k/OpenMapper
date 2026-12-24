#pragma once

#include "openmapper/input/input_adapter.hpp"

namespace openmapper::input {

class XInputAdapter final : public IInputAdapter {
public:
    XInputAdapter() = default;
    ~XInputAdapter() override = default;

    std::string_view name() const noexcept override { return "XInput"; }
    std::vector<DeviceInfo> enumerateDevices() override;
    std::optional<ControllerState> pollDevice(const std::string& device_id) override;
    Result<void> setRumble(const std::string& device_id, float left_motor, float right_motor) override;
};

} // namespace openmapper::input
