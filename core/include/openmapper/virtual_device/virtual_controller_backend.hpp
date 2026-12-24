#pragma once

#include "openmapper/domain/result.hpp"
#include "openmapper/virtual_device/xbox360_report.hpp"

#include <functional>
#include <string>
#include <string_view>

namespace openmapper::virtual_device {

using RumbleCallback = std::function<void(float left_motor, float right_motor)>;

struct VirtualBackendDiagnostics {
    std::string backend_name;
    bool driver_available = false;
    bool connected = false;
    std::string status_message;
    uint64_t reports_submitted = 0;
    uint64_t report_errors = 0;
    uint64_t rumble_events_forwarded = 0;
};

// M2 Target Virtual Controller Backend Interface (Roadmap §4 M2, Spec §6.5).
class IVirtualControllerBackend {
public:
    virtual ~IVirtualControllerBackend() = default;

    virtual std::string_view name() const noexcept = 0;
    virtual bool isAvailable() const noexcept = 0;
    virtual bool isConnected() const noexcept = 0;
    virtual std::string statusMessage() const = 0;

    virtual Result<void> connect() = 0;
    virtual void disconnect() = 0;
    virtual Result<void> submitReport(const VirtualControllerState& state) = 0;
    virtual void setRumbleCallback(RumbleCallback cb) = 0;
};

// Safe default backend when no signed virtual Xbox 360 kernel/VHF driver is installed.
class NullVirtualControllerBackend final : public IVirtualControllerBackend {
public:
    std::string_view name() const noexcept override { return "None (Driver Not Installed)"; }
    bool isAvailable() const noexcept override { return false; }
    bool isConnected() const noexcept override { return false; }
    std::string statusMessage() const override {
        return "No signed virtual Xbox 360 driver installed. Keyboard/Mouse remapping is active; install a signed VHF/XUSB driver to enable Virtual Xbox 360 output.";
    }

    Result<void> connect() override {
        return Result<void>::err("BACKEND_UNAVAILABLE", statusMessage());
    }
    void disconnect() override {}
    Result<void> submitReport(const VirtualControllerState&) override {
        return Result<void>::err("BACKEND_UNAVAILABLE", statusMessage());
    }
    void setRumbleCallback(RumbleCallback) override {}
};

} // namespace openmapper::virtual_device
