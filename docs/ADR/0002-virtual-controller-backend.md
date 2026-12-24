# ADR 0002: Virtual Controller Backend Abstraction (No ViGEmBus Dependency)

- **Status:** Accepted (Phase 0 Baseline)
- **Date:** 2026-12-24

## Context

ViGEmBus is End-of-Life / retired and must not be a required dependency of OpenMapper 2.0. Virtual controller emulation on Windows requires kernel-mode or UMDF Virtual HID Framework (VHF) drivers with EV code signing / WHQL attestation for production distribution.

## Decision

1. Define a driver-agnostic C++ interface `openmapper::virtual_device::IVirtualControllerBackend` in `core/include/openmapper/virtual_device/virtual_controller_backend.hpp`.
2. Ship `NullVirtualControllerBackend` as the default Phase 0–2 backend: it explicitly reports `available = false` with a clear status reason so the UI never fabricates virtual controller capability.
3. Keep virtual driver projects, INF files, and signing workflows completely isolated from the user-mode Core build.
4. Evaluate **Windows Virtual HID Framework (VHF)** (UMDF2) as the primary Phase 5 candidate, alongside audited open-source virtual HID libraries (such as `libvirtualhid`) after licensing and signing review.

## Consequences

- **Positive:** Phase 0–2 MVP (Xbox/HID reading, Input Tester, interactive SVG Mapping Studio, Keyboard/Mouse remapping, Profiles) ships cleanly without requiring unsigned kernel drivers or retired third-party installers.
- **Next Steps:** Complete VHF UMDF2 prototype and signing cost/distribution plan in Phase 5 before enabling virtual gamepad output in production.
