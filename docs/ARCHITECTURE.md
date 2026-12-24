# OpenMapper 2.0 — Architecture Overview

## 1. High-Level System Architecture

```text
React + TypeScript UI (ui/)
        │
        ▼ Tauri invoke() / listen()
Tauri v2 Thin Desktop Shell (apps/tauri-shell/)
        │  [Window lifecycle, tray, IPC bridge ONLY — zero mapping logic]
        ▼ Windows Named Pipe (\\.\pipe\openmapper_ipc_v1, length-prefixed JSON)
OpenMapper C++20 Core Engine (apps/engine-host/ -> openmapper-core.exe)
        ├── DeviceManager (XInputAdapter, HidAdapter)
        ├── InputNormalizer (raw -> ControllerState)
        ├── ProfileStore & ProfileValidator (schema_version: 1)
        ├── MappingEngine (atomic snapshot hot-reload)
        │     ├── LayerManager (Default, Hold, Toggle)
        │     ├── ActivatorEngine (SinglePress, Hold, LongPress, DoublePress, Toggle, Turbo)
        │     ├── StickProcessor (deadzones, response curves, invert, mouse/stick)
        │     └── TriggerProcessor (analog/digital thresholds)
        ├── OutputRouter
        │     ├── KeyboardMouseOutput (Win32 SendInput + strict ownership tracking)
        │     └── IVirtualControllerBackend (abstract; NullBackend in Phase 0–2)
        ├── NamedPipeServer (versioned IPC + 60Hz throttled preview publisher)
        └── MetricsCollector (report interval, processing µs, missed cycles)
```

## 2. Process & Threading Model

- **Process separation:** `openmapper-core.exe` runs as an independent user-session process. The Tauri desktop shell connects to `\\.\pipe\openmapper_ipc_v1` (and launches `openmapper-core.exe` if not already running).
- **Thread separation inside Core Engine:**
  1. **Input / Mapping Hot Loop (`std::jthread`):** Reads active devices, normalizes input, evaluates layers/activators/curves, and dispatches outputs. Performs **zero** disk I/O, **zero** network I/O, and **zero** blocking UI/IPC calls. Uses lock-free / atomic shared-pointer snapshot swapping for profile hot reload.
  2. **Device Discovery:** Periodic enumeration of XInput slots and Windows HID interfaces, emitting `device_list_changed` events when topology changes.
  3. **IPC Server & Preview Publisher (`std::jthread`):** Handles Named Pipe connections, validates requests, and publishes `live_input_state` snapshots throttled to ~60Hz only when live preview is enabled.
- **Safety & Stuck-Key Prevention:**
  - `KeyboardMouseOutput` tracks every virtual key and mouse button currently held by OpenMapper.
  - On profile switch, layer exit, physical controller disconnect, emergency stop, or engine shutdown, `releaseAllOwned()` releases only outputs owned by OpenMapper.

## 3. Repository Layout

See [OPENMAPPER_2.0_MASTER_SPEC.md](../OPENMAPPER_2.0_MASTER_SPEC.md#14-repository-structure) for the canonical directory layout.
