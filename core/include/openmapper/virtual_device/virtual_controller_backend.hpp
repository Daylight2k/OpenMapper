#pragma once

#include "openmapper/domain/result.hpp"
#include "openmapper/domain/types.hpp"
#include "openmapper/profile/profile.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace openmapper::virtual_device {

using DeviceHandle = uint64_t;

struct VirtualDeviceConfig {
    profile::VirtualControllerType type = profile::VirtualControllerType::Xbox360;
    std::string label;
};

struct DeviceFeedback {
    float left_motor = 0.0f;
    float right_motor = 0.0f;
};

// Driver-agnostic virtual controller backend interface (Spec §6.5, ADR-0002).
class IVirtualControllerBackend {
public:
    virtual ~IVirtualControllerBackend() = default;

    virtual std::string_view name() const noexcept = 0;
    virtual bool isAvailable() const noexcept = 0;
    virtual std::string statusMessage() const = 0;

    virtual Result<DeviceHandle> createDevice(const VirtualDeviceConfig& config) = 0;
    virtual Result<void> updateState(DeviceHandle handle, const ControllerState& state) = 0;
    virtual Result<void> sendFeedback(DeviceHandle handle, const DeviceFeedback& feedback) = 0;
    virtual Result<void> destroyDevice(DeviceHandle handle) = 0;
};

// Phase 0-2 default backend: explicitly reports unavailable rather than fabricating support.
class NullVirtualControllerBackend final : public IVirtualControllerBackend {
public:
    std::string_view name() const noexcept override { return "None (VHF Phase 5 Pending)"; }
    bool isAvailable() const noexcept override { return false; }
    std::string statusMessage() const override {
        return "Virtual controller driver not installed. Keyboard/Mouse output is active; VHF UMDF2 backend scheduled for Phase 5.";
    }

    Result<DeviceHandle> createDevice(const VirtualDeviceConfig&) override {
        return Result<DeviceHandle>::err("BACKEND_UNAVAILABLE", statusMessage());
    }
    Result<void> updateState(DeviceHandle, const ControllerState&) override {
        return Result<void>::err("BACKEND_UNAVAILABLE", statusMessage());
    }
    Result<void> sendFeedback(DeviceHandle, const DeviceFeedback&) override {
        return Result<void>::err("BACKEND_UNAVAILABLE", statusMessage());
    }
    Result<void> destroyDevice(DeviceHandle) override {
        return Result<void>::ok();
    }
};

} // namespace openmapper::virtual_device
