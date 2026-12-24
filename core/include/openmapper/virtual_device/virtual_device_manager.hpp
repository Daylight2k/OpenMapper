#pragma once

#include "openmapper/domain/result.hpp"
#include "openmapper/virtual_device/virtual_controller_backend.hpp"

#include <atomic>
#include <memory>
#include <mutex>

namespace openmapper::virtual_device {

// Manages virtual Xbox 360 lifecycle, neutral-state safety resets, rumble forwarding, and diagnostics.
class VirtualDeviceManager {
public:
    explicit VirtualDeviceManager(std::unique_ptr<IVirtualControllerBackend> backend);
    ~VirtualDeviceManager();

    Result<void> ensureConnected();
    void disconnectSafe();

    // Submits state if connected; hot-loop safe (no disk/UI I/O).
    Result<void> submitState(const VirtualControllerState& state);

    // Mandatory M2 safety: immediately submits neutral (all zero) Xbox 360 state.
    void resetToNeutral();

    void setRumbleForwardCallback(RumbleCallback cb);

    bool isBackendAvailable() const noexcept;
    bool isConnected() const noexcept;
    VirtualBackendDiagnostics diagnostics() const;

private:
    std::unique_ptr<IVirtualControllerBackend> backend_;
    mutable std::mutex mutex_;
    RumbleCallback rumble_cb_;
    std::atomic<uint64_t> reports_submitted_{0};
    std::atomic<uint64_t> report_errors_{0};
    std::atomic<uint64_t> rumble_forwarded_{0};
};

} // namespace openmapper::virtual_device
