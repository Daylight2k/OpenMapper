#pragma once

#include "openmapper/virtual_device/virtual_controller_backend.hpp"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>

namespace openmapper::virtual_device {

// Runtime-detected Virtual Xbox 360 backend communicating with an installed ViGEmBus driver
// via the MIT-licensed ViGEmClient static library. Strictly isolated behind IVirtualControllerBackend
// so MappingEngine has zero coupling to ViGEmBus and can swap to another driver backend later.
class VigemBusVirtualBackend final : public IVirtualControllerBackend {
public:
    VigemBusVirtualBackend();
    ~VigemBusVirtualBackend() override;

    VigemBusVirtualBackend(const VigemBusVirtualBackend&) = delete;
    VigemBusVirtualBackend& operator=(const VigemBusVirtualBackend&) = delete;

    std::string_view name() const noexcept override { return "ViGEmBus (Xbox 360)"; }
    bool isAvailable() const noexcept override;
    bool isConnected() const noexcept override;
    std::string statusMessage() const override;

    Result<void> connect() override;
    void disconnect() override;
    Result<void> submitReport(const VirtualControllerState& state) override;
    void setRumbleCallback(RumbleCallback cb) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Factory returning the best available Virtual Xbox 360 backend (ViGEmBus when compiled in,
// otherwise NullVirtualControllerBackend).
std::unique_ptr<IVirtualControllerBackend> createDefaultVirtualControllerBackend();

} // namespace openmapper::virtual_device
