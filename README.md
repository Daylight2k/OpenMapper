# OpenMapper 2.0

Windows 10/11 (x64) controller remapping desktop application inspired by reWASD.

- **Core Engine (`core/`, `apps/engine-host/`):** Native C++20 + CMake + Windows XInput/HID/SendInput + Named Pipe IPC (`\\.\pipe\openmapper_ipc_v1`).
- **Desktop Shell (`apps/tauri-shell/`):** Thin Tauri v2 Rust host (window, tray, IPC bridge only — no mapping logic).
- **UI (`ui/`):** React + TypeScript + Tailwind CSS + Zustand + interactive layered Xbox & DualSense SVGs.

## Documentation
- [Master Specification](OPENMAPPER_2.0_MASTER_SPEC.md)
- [Architecture](docs/ARCHITECTURE.md)
- [IPC Protocol v1](docs/IPC_PROTOCOL.md)
- [Profile Format v1](docs/PROFILE_FORMAT.md)
- [Driver Research](docs/DRIVER_RESEARCH.md)
- [Test Plan](docs/TEST_PLAN.md)
- [Roadmap](docs/ROADMAP.md)

## Quick Build (Windows x64)

### 1. Build C++20 Core & Run Unit Tests
From a **Visual Studio 2022 Developer PowerShell (x64)** (or after calling `vcvars64.bat`):
```powershell
cmake --preset windows-x64-release
cmake --build --preset windows-x64-release
ctest --preset windows-x64-release --output-on-failure
```

### 2. Standalone Hardware Input Test (CLI)
```powershell
.\build\windows-x64-release\apps\engine-host\openmapper-core.exe --cli-test
```

### 3. Build React UI
```powershell
cd ui
npm install
npm run build
```

### 4. Run Tauri v2 Desktop App
```powershell
cd apps\tauri-shell
cargo tauri dev
```
