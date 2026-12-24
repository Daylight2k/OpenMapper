# ADR 0001: C++20 Core Engine and Versioned Windows Named Pipes IPC

- **Status:** Accepted
- **Date:** 2026-12-24

## Context

OpenMapper 2.0 requires low-latency Windows controller input processing (XInput, Windows HID / SetupAPI, GameInput), native `SendInput` output, future Virtual HID Framework (VHF) / UMDF driver integration, and a modern dark gaming desktop UI.

## Decision

1. **Core Engine Language:** Implement 100% of the input engine, device abstraction, normalization, profile runtime, mapping, and output routing in **C++20**, built with **CMake** and **MSVC** (x64).
2. **Desktop Shell:** Use **Tauri v2** + **React + TypeScript + Tailwind CSS + Zustand** for the UI. Keep the Rust Tauri host strictly limited to window management, tray integration, spawning/attaching to `openmapper-core.exe`, and bridging IPC calls.
3. **IPC Transport:** Use **Windows Named Pipes** (`\\.\pipe\openmapper_ipc_v1`) with a 4-byte little-endian unsigned length prefix followed by a UTF-8 JSON envelope carrying `protocol_version: 1`.

## Consequences

- **Positive:** Single native C++20 codebase for all input/mapping/driver boundaries; clean process isolation so UI restarts or crashes do not stall or corrupt the input loop; typed, language-neutral JSON schemas shared between C++ and TypeScript.
- **Trade-offs:** Requires maintaining synchronized C++ and TypeScript DTOs against `shared/protocol/schema/ipc_v1.schema.json`.
