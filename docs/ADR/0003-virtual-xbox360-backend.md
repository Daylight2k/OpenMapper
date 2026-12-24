# ADR-0003: Virtual Xbox 360 Controller Backend Strategy (M2)

- **Status:** Accepted (Updated)
- **Date:** 2026-12-25

## Context
OpenMapper requires a real Virtual Xbox 360 (XUSB) controller backend so games on Windows recognize remapped controller output natively. Writing and EV/WHQL-signing a custom KMDF bus driver from scratch is high-risk for Milestone 2, while `ViGEmBus` is widely deployed on Windows yet archived upstream.

## Decision
1. **Strict Backend Abstraction (`IVirtualControllerBackend`):**
   - `MappingEngine` and `VirtualDeviceManager` depend exclusively on `IVirtualControllerBackend` and normalized `VirtualControllerState` / `Xbox360Report`.
   - Zero ViGEm headers or types leak into `MappingEngine`, `Profile`, or `CoreEngine` logic.
2. **Short-Term M2 Backend (`VigemBusVirtualBackend`):**
   - Link the MIT-licensed `ViGEmClient` static user-mode client (`VIGEM_STATIC=1`) exclusively inside `core/src/virtual_device/vigem_virtual_backend.cpp`.
   - **Do NOT bundle or silently install `ViGEmBus.sys`** inside OpenMapper. Detect an installed `ViGEmBus` device interface (`{96E42B22-F5E9-42F8-B043-ED0F932F014F}`) dynamically at runtime.
   - When `ViGEmBus` is absent, fail gracefully with clear diagnostics and refuse HidHide physical-controller hiding (`VIRTUAL_OUTPUT_REQUIRED`).
3. **Long-Term Migration Path:**
   - Because `VigemBusVirtualBackend` is isolated behind `IVirtualControllerBackend`, OpenMapper can drop in a modern alternative (Option B) or a custom signed KMDF driver (Option C) without rewriting the Core Engine.
