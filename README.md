# OpenMapper

Windows 10/11 (x64) controller remapping desktop application inspired by reWASD.

- **Core Engine (`core/`, `apps/engine-host/`):** Native C++20 + CMake + Windows XInput/HID/SendInput + Named Pipe IPC (`\\.\pipe\openmapper_ipc_v1` & `\\.\pipe\openmapper_events_v1`).
- **Desktop Shell (`apps/tauri-shell/`):** Thin Tauri v2 Rust host (window, native `.exe` picker, IPC bridge only — zero mapping logic).
- **UI (`ui/`):** React + TypeScript + Tailwind CSS + Zustand + interactive layered Xbox & DualSense SVGs.

## Key Features
- **Interactive Mapping Studio:** Layered Xbox & DualSense SVGs with live 60Hz button highlighting, click-to-map keyboard/mouse/activators, active profile switcher, and atomic hot reload.
- **Game Library & Auto-Switching:** Steam & Epic Games scanning, native Windows `.exe` picker, 3:4 portrait cover art resolution from local game paths, and `SetWinEventHook` foreground auto-switching.
- **AI Mapping Advisor:** Per-game controller layout suggestions via **Gemini Web (no API key required)**, Gemini API (with Google Search grounding), OpenAI-compatible / Ollama, or Offline Smart Presets.
- **Share & Import Mappings:** Share profiles via compact `OM2:...` codes, readable control summaries, or portable `.openmapper.json` files.
- **Calibration & Input Tester:** Live 60Hz stick/trigger diagnostics, Linear/Smooth/Aggressive response curves, deadzones, and controller rumble test.
- **Safety First:** Strict key/mouse ownership tracking with automatic output release on profile switch, disconnect, shutdown, or Emergency Stop.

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

### 4. Build Standalone Tauri v2 Desktop App
```powershell
cargo build --release --manifest-path apps/tauri-shell/Cargo.toml
```
