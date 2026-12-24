# ADR 0003: Virtual Xbox 360 Backend Architecture & Driver Feasibility (M2)

- **Status:** Accepted
- **Date:** 2026-12-25

## Context

Milestone 2 requires OpenMapper to present a real virtual Xbox 360 (XInput/XUSB) controller to Windows games, translate canonical `VirtualControllerState` into binary Xbox 360 reports, forward game rumble back to the physical controller, and guard against physical/virtual double input without introducing retired or unsigned kernel driver dependencies.

## Driver Research & Licensing Evaluation

| Candidate | Architecture | License | Signing / Distribution | Decision |
| :--- | :--- | :--- | :--- | :--- |
| **ViGEmBus** | KMDF Bus Driver | BSD-3-Clause | **Retired / End-of-Life** (upstream archived) | **Rejected** as a required dependency per Master Spec §6.5. |
| **Windows Virtual HID Framework (VHF)** | Microsoft inbox `vhf.sys` + KMDF/UMDF source driver | Microsoft WDK / MIT (user driver) | Production release requires EV Code Signing + Microsoft Hardware Dev Center Attestation Signing (WHQL) | **Recommended Production Path** for a future signed OpenMapper virtual gamepad driver, kept isolated from the user-mode Core build. |
| **HidHide** | KMDF Filter Driver (`\\.\HidHide`) | MIT | Signed upstream releases available separately | **Recommended Opt-In Guard** for preventing physical/virtual double input, strictly gated behind verified virtual output availability. |

## Architecture Implemented in M2

1. **Binary Xbox 360 Report Translator (`core/src/virtual_device/xbox360_report.cpp`):**
   - Pure deterministic `translateToXbox360Report(VirtualControllerState) -> Xbox360Report` with exact XUSB button bitmasks (`0x0001..0x8000`), trigger clamping `[0, 255]`, and signed 16-bit stick clamping `[-32768, 32767]`.
2. **Driver-Agnostic `IVirtualControllerBackend` & `VirtualDeviceManager`:**
   - Manages connect/disconnect lifecycle, mandatory neutral-report submission on disconnect/profile-switch/Emergency-Stop, rumble forwarding back to physical controllers, and diagnostics counters.
   - Ships with `NullVirtualControllerBackend` by default (explicitly reporting driver status rather than fabricating capability) until a signed VHF/XUSB driver is installed.
3. **Zero-Allocation Virtual Routing in `MappingEngine`:**
   - Supports `ActionType::VirtualButton`, `StickOutputMode::VirtualStick`, and hybrid Keyboard/Mouse + Virtual Xbox 360 output in the hot loop with zero heap allocations.
4. **Opt-In `HidHideManager` Safety Guard:**
   - Refuses to hide any physical controller unless `virtual_output_active == true`.
   - Persists OpenMapper-owned hidden device instance IDs in `%APPDATA%\OpenMapper\hidden_devices.json` and restores only OpenMapper-owned entries on shutdown/recovery.
