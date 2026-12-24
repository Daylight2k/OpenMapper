#include "openmapper/input/hid_adapter.hpp"
#include "openmapper/normalize/input_normalizer.hpp"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <SetupAPI.h>
#include <hidsdi.h>

#include <array>
#include <chrono>
#include <cstdio>
#include <vector>

namespace openmapper::input {

namespace {

constexpr uint16_t kSonyVid = 0x054C;
constexpr uint16_t kDualSensePid = 0x0CE6;
constexpr uint16_t kDualSenseEdgePid = 0x0DF2;
constexpr uint16_t kDualShock4V1Pid = 0x05C4;
constexpr uint16_t kDualShock4V2Pid = 0x09CC;
constexpr uint16_t kNintendoVid = 0x057E;
constexpr uint16_t kSwitchProPid = 0x2009;

uint64_t steadyNowNs() noexcept {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count()
    );
}

std::optional<ControllerFamily> classifySupportedHid(uint16_t vid, uint16_t pid) noexcept {
    if (vid == kSonyVid) {
        if (pid == kDualSensePid || pid == kDualSenseEdgePid) return ControllerFamily::DualSense;
        if (pid == kDualShock4V1Pid || pid == kDualShock4V2Pid) return ControllerFamily::DualShock4;
    }
    if (vid == kNintendoVid && pid == kSwitchProPid) {
        return ControllerFamily::SwitchPro;
    }
    return std::nullopt;
}

std::string formatHex4(uint16_t value) {
    char buf[8]{};
    std::snprintf(buf, sizeof(buf), "%04x", value);
    return std::string(buf);
}

} // namespace

struct HidAdapter::OpenHidDevice {
    HANDLE handle = INVALID_HANDLE_VALUE;
    ControllerFamily family = ControllerFamily::Unknown;
    ConnectionMode mode = ConnectionMode::Unknown;
    USHORT input_report_len = 64;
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

        const auto family = classifySupportedHid(attrs.VendorID, attrs.ProductID);
        if (!family) {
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

        // Filter to gamepad usage page (0x01, usage 0x05)
        if (caps.UsagePage != 0x01 || (caps.Usage != 0x05 && caps.Usage != 0x04)) {
            CloseHandle(h);
            continue;
        }

        // Distinguish USB vs Bluetooth by input report length on DualSense/DS4
        ConnectionMode conn_mode = ConnectionMode::Usb;
        if ((*family == ControllerFamily::DualSense || *family == ControllerFamily::DualShock4) &&
            caps.InputReportByteLength >= 78) {
            conn_mode = ConnectionMode::Bluetooth;
        }

        std::string id = "hid:" + formatHex4(attrs.VendorID) + ":" + formatHex4(attrs.ProductID) + ":" + std::to_string(idx);

        DeviceInfo info{};
        info.id = id;
        info.family = *family;
        info.connection_mode = conn_mode;
        info.vendor_id = attrs.VendorID;
        info.product_id = attrs.ProductID;
        info.backend = "WindowsHID";
        info.connected = true;
        info.is_virtual = false;

        switch (*family) {
            case ControllerFamily::DualSense:
                info.name = "PlayStation DualSense";
                info.capabilities.has_gyro = true;
                info.capabilities.has_accelerometer = true;
                info.capabilities.has_touchpad = true;
                info.capabilities.has_rumble = true;
                info.capabilities.has_led = true;
                info.capabilities.has_adaptive_triggers = true;
                break;
            case ControllerFamily::DualShock4:
                info.name = "PlayStation DualShock 4";
                info.capabilities.has_gyro = true;
                info.capabilities.has_accelerometer = true;
                info.capabilities.has_touchpad = true;
                info.capabilities.has_rumble = true;
                info.capabilities.has_led = true;
                break;
            case ControllerFamily::SwitchPro:
                info.name = "Nintendo Switch Pro Controller";
                info.capabilities.analog_triggers = false;
                info.capabilities.has_gyro = true;
                info.capabilities.has_accelerometer = true;
                info.capabilities.has_rumble = true;
                break;
            default:
                info.name = "HID Gamepad";
                break;
        }

        {
            std::scoped_lock lock(mutex_);
            if (!open_devices_.contains(id)) {
                auto dev = std::make_unique<OpenHidDevice>();
                dev->handle = h;
                dev->family = *family;
                dev->mode = conn_mode;
                dev->input_report_len = caps.InputReportByteLength;
                dev->buffer.resize(caps.InputReportByteLength);
                open_devices_.emplace(id, std::move(dev));
            } else {
                CloseHandle(h);
            }
        }

        result.push_back(std::move(info));
    }

    SetupDiDestroyDeviceInfoList(dev_info);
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
            CloseHandle(ov.hEvent);
            return std::nullopt;
        }
    }
    CloseHandle(ov.hEvent);

    if (bytes_read == 0) return std::nullopt;
    const auto span = std::span<const uint8_t>(dev.buffer.data(), bytes_read);
    const uint64_t ts = steadyNowNs();

    if (dev.family == ControllerFamily::DualSense) {
        auto res = (dev.mode == ConnectionMode::Bluetooth)
            ? normalize::normalizeDualSenseBt(span, ts)
            : normalize::normalizeDualSenseUsb(span, ts);
        return res ? std::optional<ControllerState>(res.value()) : std::nullopt;
    }
    if (dev.family == ControllerFamily::DualShock4 && dev.mode == ConnectionMode::Usb) {
        auto res = normalize::normalizeDualShock4Usb(span, ts);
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
