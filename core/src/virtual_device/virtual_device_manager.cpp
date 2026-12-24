#include "openmapper/virtual_device/virtual_device_manager.hpp"

#include <algorithm>

namespace openmapper::virtual_device {

VirtualDeviceManager::VirtualDeviceManager(std::unique_ptr<IVirtualControllerBackend> backend)
    : backend_(backend ? std::move(backend) : std::make_unique<NullVirtualControllerBackend>()) {
    backend_->setRumbleCallback([this](float left, float right) {
        RumbleCallback cb;
        {
            std::scoped_lock lock(mutex_);
            cb = rumble_cb_;
        }
        if (cb) {
            rumble_forwarded_.fetch_add(1, std::memory_order_relaxed);
            cb(std::clamp(left, 0.0f, 1.0f), std::clamp(right, 0.0f, 1.0f));
        }
    });
}

VirtualDeviceManager::~VirtualDeviceManager() {
    disconnectSafe();
}

Result<void> VirtualDeviceManager::ensureConnected() {
    std::scoped_lock lock(mutex_);
    if (!backend_->isAvailable()) {
        return Result<void>::err("BACKEND_UNAVAILABLE", backend_->statusMessage());
    }
    if (backend_->isConnected()) {
        return Result<void>::ok();
    }
    auto res = backend_->connect();
    if (res) {
        // Always start in guaranteed neutral state
        backend_->submitReport(VirtualControllerState{});
    }
    return res;
}

void VirtualDeviceManager::disconnectSafe() {
    std::scoped_lock lock(mutex_);
    if (backend_->isConnected()) {
        // Mandatory M2 safety: never leave virtual buttons/axes held on disconnect
        backend_->submitReport(VirtualControllerState{});
        backend_->disconnect();
    }
}

Result<void> VirtualDeviceManager::submitState(const VirtualControllerState& state) {
    if (!backend_->isConnected()) {
        return Result<void>::err("NOT_CONNECTED", "Virtual controller is not connected.");
    }
    auto res = backend_->submitReport(state);
    if (res) {
        reports_submitted_.fetch_add(1, std::memory_order_relaxed);
    } else {
        report_errors_.fetch_add(1, std::memory_order_relaxed);
    }
    return res;
}

void VirtualDeviceManager::resetToNeutral() {
    if (!backend_->isConnected()) return;
    backend_->submitReport(VirtualControllerState{});
}

void VirtualDeviceManager::setRumbleForwardCallback(RumbleCallback cb) {
    std::scoped_lock lock(mutex_);
    rumble_cb_ = std::move(cb);
}

bool VirtualDeviceManager::isBackendAvailable() const noexcept {
    return backend_->isAvailable();
}

bool VirtualDeviceManager::isConnected() const noexcept {
    return backend_->isConnected();
}

VirtualBackendDiagnostics VirtualDeviceManager::diagnostics() const {
    VirtualBackendDiagnostics d{};
    d.backend_name = std::string(backend_->name());
    d.driver_available = backend_->isAvailable();
    d.connected = backend_->isConnected();
    d.status_message = backend_->statusMessage();
    d.reports_submitted = reports_submitted_.load(std::memory_order_relaxed);
    d.report_errors = report_errors_.load(std::memory_order_relaxed);
    d.rumble_events_forwarded = rumble_forwarded_.load(std::memory_order_relaxed);
    return d;
}

} // namespace openmapper::virtual_device
