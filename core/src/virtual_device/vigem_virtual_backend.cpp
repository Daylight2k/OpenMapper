#include "openmapper/virtual_device/vigem_virtual_backend.hpp"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <SetupAPI.h>
#include <initguid.h>

#include <spdlog/spdlog.h>

#ifdef OPENMAPPER_HAS_VIGEM
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable: 4828)
#endif
#include <ViGEm/Client.h>
#ifdef _MSC_VER
#pragma warning(pop)
#endif
#endif

namespace openmapper::virtual_device {

namespace {

// Official ViGEmBus device interface GUID: {96E42B22-F5E9-42F8-B043-ED0F932F014F}
constexpr GUID kVigemBusInterfaceGuid = {
    0x96E42B22, 0xF5E9, 0x42F8, {0xB0, 0x43, 0xED, 0x0F, 0x93, 0x2F, 0x01, 0x4F}
};

bool isVigemBusDriverPresent() noexcept {
    HDEVINFO info = SetupDiGetClassDevsW(
        &kVigemBusInterfaceGuid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE
    );
    if (info == INVALID_HANDLE_VALUE) {
        return false;
    }
    SP_DEVICE_INTERFACE_DATA iface{};
    iface.cbSize = sizeof(SP_DEVICE_INTERFACE_DATA);
    const BOOL found = SetupDiEnumDeviceInterfaces(info, nullptr, &kVigemBusInterfaceGuid, 0, &iface);
    SetupDiDestroyDeviceInfoList(info);
    return found != FALSE;
}

#ifdef OPENMAPPER_HAS_VIGEM
std::string vigemErrorToString(VIGEM_ERROR err) {
    switch (err) {
        case VIGEM_ERROR_NONE: return "Success";
        case VIGEM_ERROR_BUS_NOT_FOUND: return "ViGEmBus driver is not installed or not running.";
        case VIGEM_ERROR_NO_FREE_SLOT: return "No free virtual controller slot available on ViGEmBus.";
        case VIGEM_ERROR_INVALID_TARGET: return "Invalid virtual Xbox 360 target handle.";
        case VIGEM_ERROR_REMOVAL_FAILED: return "Failed to unplug virtual Xbox 360 target.";
        case VIGEM_ERROR_ALREADY_CONNECTED: return "ViGEmBus client already connected.";
        case VIGEM_ERROR_TARGET_UNINITIALIZED: return "Virtual target not initialized.";
        case VIGEM_ERROR_TARGET_NOT_PLUGGED_IN: return "Virtual Xbox 360 target is not plugged in.";
        case VIGEM_ERROR_BUS_VERSION_MISMATCH: return "ViGEmBus driver version mismatch; please update ViGEmBus.";
        case VIGEM_ERROR_BUS_ACCESS_FAILED: return "Access denied opening ViGEmBus driver.";
        default: return "ViGEmBus error code 0x" + std::to_string(static_cast<uint32_t>(err));
    }
}
#endif

} // namespace

struct VigemBusVirtualBackend::Impl {
    mutable std::mutex mutex;
    RumbleCallback rumble_cb;
    std::atomic<bool> connected{false};
    std::string last_status = "ViGEmBus driver not detected on this system.";

#ifdef OPENMAPPER_HAS_VIGEM
    PVIGEM_CLIENT client = nullptr;
    PVIGEM_TARGET target = nullptr;

    static void CALLBACK onX360Notification(
        PVIGEM_CLIENT /*client*/,
        PVIGEM_TARGET /*target*/,
        UCHAR large_motor,
        UCHAR small_motor,
        UCHAR /*led_number*/,
        LPVOID user_data
    ) {
        auto* self = static_cast<Impl*>(user_data);
        if (!self) return;
        RumbleCallback cb;
        {
            std::scoped_lock lock(self->mutex);
            cb = self->rumble_cb;
        }
        if (cb) {
            cb(static_cast<float>(large_motor) / 255.0f, static_cast<float>(small_motor) / 255.0f);
        }
    }
#endif
};

VigemBusVirtualBackend::VigemBusVirtualBackend() : impl_(std::make_unique<Impl>()) {
    if (isAvailable()) {
        impl_->last_status = "ViGEmBus driver detected (ready to connect Virtual Xbox 360).";
    }
}

VigemBusVirtualBackend::~VigemBusVirtualBackend() {
    disconnect();
}

bool VigemBusVirtualBackend::isAvailable() const noexcept {
#ifdef OPENMAPPER_HAS_VIGEM
    return isVigemBusDriverPresent();
#else
    return false;
#endif
}

bool VigemBusVirtualBackend::isConnected() const noexcept {
    return impl_->connected.load(std::memory_order_acquire);
}

std::string VigemBusVirtualBackend::statusMessage() const {
    std::scoped_lock lock(impl_->mutex);
    if (impl_->connected.load(std::memory_order_acquire)) {
        return "Virtual Xbox 360 controller connected via ViGEmBus.";
    }
    if (isAvailable()) {
        return "ViGEmBus driver detected (standby).";
    }
    return impl_->last_status;
}

Result<void> VigemBusVirtualBackend::connect() {
#ifndef OPENMAPPER_HAS_VIGEM
    return Result<void>::err("VIGEM_DISABLED", "OpenMapper was built without ViGEmClient support.");
#else
    std::scoped_lock lock(impl_->mutex);
    if (impl_->connected.load(std::memory_order_acquire)) {
        return Result<void>::ok();
    }

    if (!isVigemBusDriverPresent()) {
        impl_->last_status = "ViGEmBus driver not detected. Install ViGEmBus to enable Virtual Xbox 360 output.";
        return Result<void>::err("VIGEM_BUS_NOT_FOUND", impl_->last_status);
    }

    impl_->client = vigem_alloc();
    if (!impl_->client) {
        impl_->last_status = "Failed to allocate ViGEm client handle.";
        return Result<void>::err("VIGEM_ALLOC_FAILED", impl_->last_status);
    }

    VIGEM_ERROR err = vigem_connect(impl_->client);
    if (!VIGEM_SUCCESS(err)) {
        impl_->last_status = vigemErrorToString(err);
        vigem_free(impl_->client);
        impl_->client = nullptr;
        return Result<void>::err("VIGEM_CONNECT_FAILED", impl_->last_status);
    }

    impl_->target = vigem_target_x360_alloc();
    if (!impl_->target) {
        impl_->last_status = "Failed to allocate Virtual Xbox 360 target.";
        vigem_disconnect(impl_->client);
        vigem_free(impl_->client);
        impl_->client = nullptr;
        return Result<void>::err("VIGEM_TARGET_ALLOC_FAILED", impl_->last_status);
    }

    err = vigem_target_add(impl_->client, impl_->target);
    if (!VIGEM_SUCCESS(err)) {
        impl_->last_status = vigemErrorToString(err);
        vigem_target_free(impl_->target);
        impl_->target = nullptr;
        vigem_disconnect(impl_->client);
        vigem_free(impl_->client);
        impl_->client = nullptr;
        return Result<void>::err("VIGEM_TARGET_ADD_FAILED", impl_->last_status);
    }

    // Register rumble/LED feedback callback (non-fatal if unsupported).
    (void)vigem_target_x360_register_notification(
        impl_->client, impl_->target, &Impl::onX360Notification, impl_.get()
    );

    // Submit initial neutral report immediately.
    XUSB_REPORT neutral{};
    (void)vigem_target_x360_update(impl_->client, impl_->target, neutral);

    impl_->connected.store(true, std::memory_order_release);
    impl_->last_status = "Virtual Xbox 360 controller connected via ViGEmBus.";
    spdlog::info("Virtual Xbox 360 controller plugged in via ViGEmBus.");
    return Result<void>::ok();
#endif
}

void VigemBusVirtualBackend::disconnect() {
#ifdef OPENMAPPER_HAS_VIGEM
    std::scoped_lock lock(impl_->mutex);
    if (!impl_->client) {
        impl_->connected.store(false, std::memory_order_release);
        return;
    }

    if (impl_->target) {
        // Safety: always send neutral state before unplugging so no button/stick remains stuck.
        XUSB_REPORT neutral{};
        (void)vigem_target_x360_update(impl_->client, impl_->target, neutral);
        vigem_target_x360_unregister_notification(impl_->target);
        (void)vigem_target_remove(impl_->client, impl_->target);
        vigem_target_free(impl_->target);
        impl_->target = nullptr;
    }

    vigem_disconnect(impl_->client);
    vigem_free(impl_->client);
    impl_->client = nullptr;
    impl_->connected.store(false, std::memory_order_release);
    impl_->last_status = "Virtual Xbox 360 controller disconnected.";
    spdlog::info("Virtual Xbox 360 controller unplugged from ViGEmBus.");
#endif
}

Result<void> VigemBusVirtualBackend::submitReport(const VirtualControllerState& state) {
#ifndef OPENMAPPER_HAS_VIGEM
    (void)state;
    return Result<void>::err("VIGEM_DISABLED", "ViGEmClient not enabled.");
#else
    std::scoped_lock lock(impl_->mutex);
    if (!impl_->connected.load(std::memory_order_acquire) || !impl_->client || !impl_->target) {
        return Result<void>::err("NOT_CONNECTED", "Virtual Xbox 360 controller is not connected.");
    }

    const Xbox360Report rep = translateToXbox360Report(state);
    XUSB_REPORT xusb{};
    xusb.wButtons = rep.buttons;
    xusb.bLeftTrigger = rep.left_trigger;
    xusb.bRightTrigger = rep.right_trigger;
    xusb.sThumbLX = rep.thumb_lx;
    xusb.sThumbLY = rep.thumb_ly;
    xusb.sThumbRX = rep.thumb_rx;
    xusb.sThumbRY = rep.thumb_ry;

    const VIGEM_ERROR err = vigem_target_x360_update(impl_->client, impl_->target, xusb);
    if (!VIGEM_SUCCESS(err)) {
        return Result<void>::err("VIGEM_UPDATE_FAILED", vigemErrorToString(err));
    }
    return Result<void>::ok();
#endif
}

void VigemBusVirtualBackend::setRumbleCallback(RumbleCallback cb) {
    std::scoped_lock lock(impl_->mutex);
    impl_->rumble_cb = std::move(cb);
}

std::unique_ptr<IVirtualControllerBackend> createDefaultVirtualControllerBackend() {
#ifdef OPENMAPPER_HAS_VIGEM
    return std::make_unique<VigemBusVirtualBackend>();
#else
    return std::make_unique<NullVirtualControllerBackend>();
#endif
}

} // namespace openmapper::virtual_device
