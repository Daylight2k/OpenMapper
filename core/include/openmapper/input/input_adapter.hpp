#pragma once

#include "openmapper/domain/result.hpp"
#include "openmapper/domain/types.hpp"

#include <optional>
#include <string>
#include <vector>

namespace openmapper::input {

class IInputAdapter {
public:
    virtual ~IInputAdapter() = default;

    virtual std::string_view name() const noexcept = 0;
    virtual std::vector<DeviceInfo> enumerateDevices() = 0;
    virtual std::optional<ControllerState> pollDevice(const std::string& device_id) = 0;
    virtual Result<void> setRumble(const std::string& device_id, float left_motor, float right_motor) = 0;
    virtual void closeAll() {}
};

} // namespace openmapper::input
