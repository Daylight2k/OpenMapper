#include "openmapper/input/hid_adapter.hpp"
#include "openmapper/device/device_registry.hpp"
#include "openmapper/normalize/input_normalizer.hpp"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <SetupAPI.h>
#include <hidsdi.h>

#include <array>
#include <chrono>
#include <cstdio>
#include <unordered_set>
#include <vector>

namespace openmapper::input {

namespace {

uint64_t steadyNowNs() noexcept {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count()
    );
}

std::string wideToUtf8(const wchar_t* wstr) {
    if (!wstr || !*wstr) return {};
    const int src_len = static_cast<int>(std::wcslen(wstr));
    const int needed = WideCharToMultiByte(CP_UTF8, 0, wstr, src_len, nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    const int written = WideCharToMultiByte(CP_UTF8, 0, wstr, src_len, out.data(), needed, nullptr, nullptr);
    if (written <= 0) return {};
    out.resize(static_cast<size_t>(written));
    return out;
}

} // namespace

struct HidAdapter::OpenHidDevice {
    HANDLE handle = INVALID_HANDLE_VALUE;
    ControllerFamily family = ControllerFamily::Unknown;
    ConnectionMode mode = ConnectionMode::Unknown;
    USHORT input_report_len = 64;
    std::optional<uint8_t> last_battery_percent;
    std::vector<uint8_t> buffer;

    ~OpenHidDevice() {
        if (handle != INVALID_HANDLE_VALUE) {
            CloseHandle(handle);
        }
    }
};

HidAdapter::HidAdapter() = default;
HidAdapter::~HidAdapter() = default;

std::vector<DeviceInfo> HidAdapter::enumerateDevices() {
    std::vector<DeviceInfo> result;

    GUID hid_guid{};
    HidD_GetHidGuid(&hid_guid);

    HDEVINFO dev_info = SetupDiGetClassDevsW(
        &hid_guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE
    );
    if (dev_info == INVALID_HANDLE_VALUE) {
        return result;
    }

    SP_DEVICE_INTERFACE_DATA iface_data{};
    iface_data.cbSize = sizeof(SP_DEVICE_INTERFACE_DATA);

    for (DWORD idx = 0; SetupDiEnumDeviceInterfaces(dev_info, nullptr, &hid_guid, idx, &iface_data); ++idx) {
        DWORD required_size = 0;
        SetupDiGetDeviceInterfaceDetailW(dev_info, &iface_data, nullptr, 0, &required_size, nullptr);
        if (required_size == 0) continue;

        std::vector<uint8_t> detail_buf(required_size);
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(detail_buf.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);

        if (!SetupDiGetDeviceInterfaceDetailW(dev_info, &iface_data, detail, required_size, nullptr, nullptr)) {
            continue;
        }

        HANDLE h = CreateFileW(
            detail->DevicePath,
            GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr,
            OPEN_EXISTING,
            FILE_FLAG_OVERLAPPED,
            nullptr
        );
        if (h == INVALID_HANDLE_VALUE) {
            continue;
        }

        HIDD_ATTRIBUTES attrs{};
        attrs.Size = sizeof(HIDD_ATTRIBUTES);
        if (!HidD_GetAttributes(h, &attrs)) {
            CloseHandle(h);
            continue;
        }

        PHIDP_PREPARSED_DATA preparsed = nullptr;
        HIDP_CAPS caps{};
        if (!HidD_GetPreparsedData(h, &preparsed) ||
            HidP_GetCaps(preparsed, &caps) != HIDP_STATUS_SUCCESS) {
            if (preparsed) HidD_FreePreparsedData(preparsed);
            CloseHandle(h);
            continue;
        }
        HidD_FreePreparsedData(preparsed);

        const std::string dev_path_utf8 = wideToUtf8(detail->DevicePath);
        // Never double-open XInput-backed HID interfaces ("IG_") — XInputAdapter owns them natively.
        if (device::isXInputHidDevicePath(dev_path_utf8)) {
            CloseHandle(h);
            continue;
        }

        const auto spec = device::classifyHidDevice(attrs.VendorID, attrs.ProductID, caps.UsagePage, caps.Usage);
        // Skip Xbox controllers here (handled natively by XInputAdapter) and non-gamepad HID interfaces.
        if (!spec || spec->family == ControllerFamily::Xbox) {
            CloseHandle(h);
            continue;
        }
        wchar_t serial_buf[128]{};
        std::string serial_utf8;
        if (HidD_GetSerialNumberString(h, serial_buf, sizeof(serial_buf))) {
            serial_utf8 = wideToUtf8(serial_buf);
        }

        const ConnectionMode conn_mode = device::detectHidTransport(
            spec->family, caps.InputReportByteLength, dev_path_utf8
        );
        const std::string id = device::buildStableHidDeviceId(
            attrs.VendorID, attrs.ProductID, serial_utf8, dev_path_utf8
        );

        DeviceInfo info{};
        info.id = id;
        info.name = std::string(spec->name);
        info.family = spec->family;
        info.connection_mode = conn_mode;
        info.vendor_id = attrs.VendorID;
        info.product_id = attrs.ProductID;
        info.serial_number = serial_utf8;
        info.backend = "WindowsHID";
        info.connected = true;
        info.is_virtual = false;
        info.capabilities = spec->capabilities;

        {
            std::scoped_lock lock(mutex_);
            auto existing = open_devices_.find(id);
            if (existing == open_devices_.end()) {
                auto dev = std::make_unique<OpenHidDevice>();
                dev->handle = h;
                dev->family = spec->family;
                dev->mode = conn_mode;
                dev->input_report_len = caps.InputReportByteLength;
                dev->buffer.resize(caps.InputReportByteLength);
                open_devices_.emplace(id, std::move(dev));
            } else {
                info.battery_percent = existing->second->last_battery_percent;
                CloseHandle(h);
            }
        }

        result.push_back(std::move(info));
    }

    SetupDiDestroyDeviceInfoList(dev_info);

    // Prune handles for HID devices that are no longer connected (hotplug cleanup).
    {
        std::unordered_set<std::string> live_ids;
        live_ids.reserve(result.size());
        for (const auto& d : result) live_ids.insert(d.id);

        std::scoped_lock lock(mutex_);
        for (auto it = open_devices_.begin(); it != open_devices_.end(); ) {
            if (!live_ids.contains(it->first)) {
                it = open_devices_.erase(it);
            } else {
                ++it;
            }
        }
    }

    return result;
}

std::optional<ControllerState> HidAdapter::pollDevice(const std::string& device_id) {
    std::scoped_lock lock(mutex_);
    auto it = open_devices_.find(device_id);
    if (it == open_devices_.end() || it->second->handle == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }

    auto& dev = *it->second;
    OVERLAPPED ov{};
    ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!ov.hEvent) return std::nullopt;

    DWORD bytes_read = 0;
    BOOL ok = ReadFile(dev.handle, dev.buffer.data(), static_cast<DWORD>(dev.buffer.size()), &bytes_read, &ov);
    if (!ok) {
        if (GetLastError() == ERROR_IO_PENDING) {
            if (WaitForSingleObject(ov.hEvent, 2) == WAIT_OBJECT_0) {
                GetOverlappedResult(dev.handle, &ov, &bytes_read, FALSE);
            } else {
                CancelIoEx(dev.handle, &ov);
                CloseHandle(ov.hEvent);
                return std::nullopt;
            }
        } else {
            const DWORD err = GetLastError();
            CloseHandle(ov.hEvent);
            if (err == ERROR_DEVICE_NOT_CONNECTED || err == ERROR_GEN_FAILURE || err == ERROR_INVALID_HANDLE) {
                open_devices_.erase(it);
            }
            return std::nullopt;
        }
    }
    CloseHandle(ov.hEvent);

    if (bytes_read == 0) return std::nullopt;
    const auto span = std::span<const uint8_t>(dev.buffer.data(), bytes_read);
    const uint64_t ts = steadyNowNs();

    if (auto batt = normalize::extractHidBatteryPercent(dev.family, dev.mode, span)) {
        dev.last_battery_percent = batt;
    }

    if (dev.family == ControllerFamily::DualSense) {
        auto res = (dev.mode == ConnectionMode::Bluetooth)
            ? normalize::normalizeDualSenseBt(span, ts)
            : normalize::normalizeDualSenseUsb(span, ts);
        return res ? std::optional<ControllerState>(res.value()) : std::nullopt;
    }
    if (dev.family == ControllerFamily::DualShock4) {
        auto res = (dev.mode == ConnectionMode::Bluetooth)
            ? normalize::normalizeDualShock4Bt(span, ts)
            : normalize::normalizeDualShock4Usb(span, ts);
        return res ? std::optional<ControllerState>(res.value()) : std::nullopt;
    }
    if (dev.family == ControllerFamily::SwitchPro) {
        auto res = (span[0] == 0x30)
            ? normalize::normalizeSwitchProFull(span, ts)
            : normalize::normalizeSwitchProSimple(span, ts);
        return res ? std::optional<ControllerState>(res.value()) : std::nullopt;
    }
    if (dev.family == ControllerFamily::GenericHid) {
        auto res = normalize::normalizeGenericHidGamepad(span, ts);
        return res ? std::optional<ControllerState>(res.value()) : std::nullopt;
    }

    return std::nullopt;
}

Result<void> HidAdapter::setRumble(const std::string& /*device_id*/, float /*left_motor*/, float /*right_motor*/) {
    // Per Spec §8.4: Never send an output report based on an assumed layout without verified CRC/checksums.
    return Result<void>::err("NOT_IMPLEMENTED", "HID output reports require verified per-device USB/BT checksum framing.");
}

void HidAdapter::closeAll() {
    std::scoped_lock lock(mutex_);
    open_devices_.clear(); // Destructors close all Win32 HID handles cleanly
}

} // namespace openmapper::input
