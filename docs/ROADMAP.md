# OpenMapper 2.0 — Implementation Roadmap Status

- **Phase 0 (Architecture & Feasibility):** In progress — ADRs, C++20 CMake/vcpkg skeleton, IPC v1 schema, driver feasibility documented.
- **Phase 1 (Core Engine & Passthrough):** In progress — XInputAdapter, HidAdapter (DualSense/DS4/Switch Pro), InputNormalizer, Stick/Trigger processors, ActivatorEngine, LayerManager, MappingEngine with hot-reload, owned `SendInput` output, NamedPipeServer, GoogleTest suite.
- **Phase 2 (Tauri v2 Shell & Interactive Controller Studio):** In progress — Dark gaming React/TS UI, interactive Xbox & DualSense SVGs, live 60Hz Input Tester, click-to-map Mapping Studio, Profiles CRUD, thin Tauri v2 host.
- **Phase 3 (Profile System & Game Library):** Planned — SQLite metadata store, Steam/Epic scanners, `SetWinEventHook` foreground auto-switching, System Tray background mode.
- **Phase 4 (Advanced Mapping):** Planned — Full visual Macro Studio, Gyro-to-Mouse UI, Calibration persistence per device identity.
- **Phase 5 (Virtual Device & HidHide Productionization):** Planned — VHF UMDF2 driver & EV signing, opt-in HidHide with watchdog recovery.
- **Phase 6–7 (Product Quality & Optional Ecosystem):** Planned.
