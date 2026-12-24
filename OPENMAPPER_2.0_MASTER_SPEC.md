# OpenMapper 2.0 --- Master Specification

> **Project:** OpenMapper\
> **Platform:** Windows 10/11 (64-bit)\
> **Document type:** Product & Technical Master Specification\
> **Status:** Proposed baseline for implementation\
> **Primary goal:** Build a Windows controller remapping application
> inspired by reWASD, with a reliable low-latency input engine,
> interactive controller UI, per-game profiles, and an extensible
> virtual-device architecture.

------------------------------------------------------------------------

## 1. Document Purpose and Rules for AI Coding Agents

This document is the master source of truth for the OpenMapper 2.0
project.

AI coding agents and developers must:

1.  Read this document completely before modifying the project.
2.  Inspect the existing repository and current implementation before
    proposing or making changes.
3.  Preserve the architecture and module boundaries defined here unless
    a documented technical decision justifies a change.
4.  Implement the roadmap incrementally. Do not skip acceptance criteria
    or silently mark incomplete work as complete.
5.  Prefer small, testable changes over large rewrites.
6.  Never fabricate hardware capabilities. Detect and expose
    capabilities explicitly.
7.  Keep UI rendering and IPC traffic out of the real-time input hot
    loop.
8.  Treat driver installation, device hiding, and recovery as high-risk
    operations.
9.  Never use injection, hooks, or other techniques intended to bypass a
    game's anti-cheat or security controls.
10. Update this document or an Architecture Decision Record (ADR) when a
    major architectural decision changes.

If a requested feature conflicts with this specification, explain the
conflict and propose an ADR rather than silently changing the design.

------------------------------------------------------------------------

## 2. Product Vision

OpenMapper is a Windows desktop application for managing physical game
controllers, remapping inputs, creating per-game profiles, and routing
controller input to keyboard, mouse, or virtual controller outputs.

The product should combine:

-   The depth of a controller remapping tool.
-   A polished game-oriented desktop experience.
-   A visual controller editor where buttons can be selected directly.
-   Automatic profile switching based on the foreground game.
-   Advanced input tools such as layers, activators, response curves,
    macros, calibration, and gyro mapping.
-   A safe and replaceable virtual-controller backend.

### 2.1 Product principles

-   **Controller-first:** The controller and its live state are central
    to the experience.
-   **Game-aware:** Profiles should activate automatically when the
    relevant game is focused.
-   **Low-latency:** Input processing must be predictable and
    measurable.
-   **Safe by default:** Physical-device hiding and virtual-device
    lifecycle must have recovery paths.
-   **Extensible:** New controller families and virtual output backends
    should not require rewriting the mapping engine.
-   **Local-first:** Core functionality works without an account or
    cloud service.
-   **Transparent:** The app should show which physical device, profile,
    layer, and output route are active.

### 2.2 Target users

-   PC gamers using Xbox, PlayStation, Nintendo, and third-party
    controllers.
-   Players who need controller-to-keyboard/mouse mapping for games with
    limited controller support.
-   Users who want different layouts for different games.
-   Users who need calibration, accessibility-oriented remapping, or
    custom control layers.

### 2.3 Product boundaries

OpenMapper is a controller configuration and input-routing tool. It is
not an autonomous gameplay bot, cheat tool, anti-cheat bypass, or
game-memory manipulation tool.

Macro features must be user-configured input sequences and must not be
marketed or designed for unattended gameplay, automation that violates
game rules, or anti-cheat evasion.

------------------------------------------------------------------------

## 3. Supported Platforms and Controllers

### 3.1 Operating system

-   Windows 10 and Windows 11, 64-bit.
-   Windows version-specific API and driver requirements must be
    documented.
-   Driver-backed features may have stricter OS requirements than the
    main application.

### 3.2 Controller support roadmap

**Initial priority:**

1.  Xbox 360 / Xbox One / Xbox Series controllers.
2.  PlayStation DualShock 4.
3.  PlayStation DualSense.
4.  Nintendo Switch Pro Controller.

**Later expansion:**

-   DualSense Edge.
-   Nintendo Joy-Con.
-   8BitDo controllers.
-   GameSir controllers.
-   Gulikit controllers.
-   Flydigi controllers.
-   Logitech controllers.
-   Generic HID gamepads.

Support must be capability-based, not based only on marketing model
names. Different connection modes and firmware versions may expose
different features.

### 3.3 Connection modes

Where supported, detect and distinguish:

-   USB.
-   Bluetooth.
-   Wireless receiver / proprietary dongle.
-   Unknown or generic HID connection.

Device identity should use stable identifiers where possible, while
handling devices whose identifiers change between USB and Bluetooth.

### 3.4 Capability model

Each detected device should expose a capability descriptor, for example:

-   Button set.
-   D-pad availability.
-   Stick count and axes.
-   Trigger count and analog/digital behavior.
-   Gyroscope availability.
-   Accelerometer availability.
-   Touchpad availability.
-   Rumble motors.
-   LED support.
-   Battery reporting.
-   Adaptive trigger support.
-   Paddles or additional buttons, if exposed.

The UI must not display unsupported controls as functional settings.
Unsupported capabilities may be shown as unavailable with a clear
explanation.

------------------------------------------------------------------------

## 4. Product Modules and UI/UX

The desktop application should use a modern dark gaming visual language,
with clear navigation, readable typography, restrained accent colors,
and responsive layouts.

### 4.1 Main navigation

Recommended primary navigation:

1.  Dashboard
2.  Controllers
3.  Mapping Studio
4.  Game Library
5.  Profiles
6.  Macro Studio
7.  Calibration
8.  Settings

Community and cloud features are later-phase modules and should not
block the local-first MVP.

### 4.2 Dashboard

Show a concise overview:

-   Connected controllers.
-   Connection type and battery level, when available.
-   Active game.
-   Active profile and layer.
-   Current output mode.
-   Recently used games and profiles.
-   Engine status.
-   Driver/backend status.
-   Quick access to Input Tester and active profile.

### 4.3 Controllers

The Controllers page should:

-   List all connected physical controllers.
-   Show device name, vendor/product identity where available,
    connection mode, battery, and supported capabilities.
-   Show connection/disconnection events.
-   Allow selecting a controller for live testing.
-   Distinguish physical devices from virtual output devices.
-   Provide safe diagnostics and recovery actions.

Multiple physical controllers must be supported. Device-to-profile and
device-to-output routing must be explicit.

### 4.4 Mapping Studio

This is the core user-facing feature.

Each supported controller family should have its own visual asset. Use
interactive, layered SVGs rather than a single static image.

Examples:

-   `xbox.svg`
-   `dualsense.svg`
-   `ds4.svg`
-   `switch_pro.svg`

Each interactive SVG control must have a stable identifier corresponding
to a shared input enum or schema identifier. Example: `btn_a`,
`btn_cross`, `btn_lb`, `left_stick`.

Interactions:

1.  Clicking a control selects it.
2.  The selected control opens a mapping panel.
3.  The user chooses one or more output actions.
4.  The user can configure activators and conditions.
5.  The UI previews the resulting mapping.
6.  Changes are validated and applied without restarting the engine.
7.  Live input highlights the corresponding SVG control when preview
    mode is enabled.

Mapping categories:

-   Controller button to controller button.
-   Controller button to keyboard key.
-   Controller button to mouse button.
-   Stick to mouse movement.
-   Stick to virtual stick.
-   Trigger to analog trigger or key.
-   Input to macro.
-   Input to layer activation.
-   Input to multiple outputs, where supported.

### 4.5 Input Tester

Provide real-time diagnostics:

-   Button pressed/released visualization.
-   Analog stick position and normalized values.
-   Trigger value from 0.0 to 1.0.
-   D-pad state.
-   Gyroscope and accelerometer values when available.
-   Device connection mode.
-   Input report rate estimate.
-   Timestamp or event age.
-   Rumble test when supported.

The UI preview should be throttled independently from the engine's input
processing. A target of approximately 60Hz is sufficient for visual
updates.

### 4.6 Game Library

The Game Library should support:

-   Automatic scanning of supported launchers where feasible.
-   Manual game addition by selecting an executable.
-   Editing executable paths.
-   Game title, icon, cover art, platform, and install location.
-   Multiple executables per game.
-   Per-game profile assignment.
-   Recently used games.
-   Search, sorting, and filtering.

Initial launcher scanning priority:

1.  Steam.
2.  Epic Games.
3.  Manual EXE import.

Later integrations may include Xbox / Microsoft Store, Ubisoft Connect,
EA App, Battle.net, and Riot Client. Launcher scanning must be modular
so one provider cannot break the others.

Do not assume the launcher process is the game process. The process
monitor must identify the configured game executable or an explicitly
configured child process/window rule.

### 4.7 Game detail page

Each game page should show:

-   Game artwork and metadata.
-   Executable paths.
-   Available profiles.
-   Assigned default profile.
-   Controller and output mode for each profile.
-   Last-used profile.
-   Launch action, if implemented.
-   Profile edit, duplicate, import, export, and backup actions.

### 4.8 Profile management

Users should be able to:

-   Create, rename, duplicate, delete, import, and export profiles.
-   Assign profiles to games.
-   Set a Desktop / Default profile.
-   Assign profiles to specific controllers.
-   Select virtual output type.
-   Configure layers, mappings, curves, macros, and gyro.
-   Restore a previous profile version or backup.

Profile changes must support hot reload without restarting the engine.

### 4.9 System tray and background behavior

The app should support:

-   Minimize to tray.
-   Show active profile and engine status.
-   Enable/disable remapping.
-   Open the main window.
-   Emergency stop / restore safe output state.
-   Start with Windows, subject to user consent.

The UI and engine lifecycle must be designed separately. Closing the UI
should not unexpectedly terminate active remapping if background mode is
enabled.

### 4.10 Settings

Settings should include:

-   Startup behavior.
-   Theme and UI preferences.
-   Default profile.
-   Controller detection preferences.
-   Live preview preferences.
-   Input/output diagnostics.
-   Driver/backend status.
-   Log location and log verbosity.
-   Backup and restore.
-   Privacy and telemetry controls.

------------------------------------------------------------------------

## 5. Advanced Features

### 5.1 Activators

Support configurable activation patterns:

-   Single press.
-   Hold.
-   Long press.
-   Double press.
-   Toggle.
-   Turbo / repeat.
-   Chord / button combination, subject to conflict rules.

Activator timing must be configurable and deterministic. Defaults should
be conservative and clearly displayed.

### 5.2 Shift Layers

A profile may contain multiple layers, such as:

-   Default.
-   Combat.
-   Menu.
-   Vehicle.
-   Custom.

Layer activation modes:

-   Hold.
-   Toggle.
-   One-shot, if implemented.
-   Chord activation, if implemented.

The runtime must distinguish the profile's default layer from the
currently active runtime layer. Layer transitions must not leave keys or
buttons stuck.

### 5.3 Stick processing

Support:

-   Inner deadzone.
-   Outer deadzone.
-   Sensitivity.
-   Linear response.
-   Custom response curve.
-   Invert X/Y.
-   Axis swap.
-   Stick swap.
-   Output mode: virtual stick or mouse.
-   Optional smoothing and acceleration, with clear user controls.

Curve processing should be deterministic and tested with known
input/output points. A Bezier editor may be used in the UI, but the
runtime representation must be normalized and serializable.

### 5.4 Trigger processing

Support, where hardware and output permit:

-   Analog threshold.
-   Digital threshold.
-   Trigger-to-key mapping.
-   Trigger-to-virtual-trigger mapping.
-   Sensitivity and deadzone.
-   Independent left/right configuration.

### 5.5 Macro Studio

Macro editor capabilities:

-   Ordered input steps.
-   Key/button down and up.
-   Mouse button down and up.
-   Configurable delays.
-   Loop count or repeat mode.
-   Start/stop activation behavior.
-   Validation for unmatched key/button down/up events.
-   Emergency release of all held outputs.

Macros must not execute arbitrary scripts or shell commands. They must
not be designed for cheating, unattended gameplay, or anti-cheat
evasion.

### 5.6 Gyro Studio

Where the physical controller exposes IMU data:

-   Gyro to mouse.
-   Gyro to virtual right stick.
-   Sensitivity X/Y.
-   Invert axes.
-   Activation button.
-   Calibration.
-   Deadzone and smoothing where appropriate.

Sony and Nintendo HID parsing must be tested separately for USB and
Bluetooth. Do not assume identical report layouts.

### 5.7 Calibration Studio

Provide:

-   Stick center measurement.
-   Stick drift visualization.
-   Inner and outer deadzone adjustment.
-   Trigger range calibration.
-   Axis inversion and swap tests.
-   Save calibration per device identity, with a fallback per controller
    model.

Calibration must not silently modify hardware firmware or device
settings.

### 5.8 Vibration Studio

Where supported:

-   Left/right motor test.
-   Rumble intensity.
-   Basic effect preview.
-   Output capability indicator.
-   Device-specific feedback settings.

Adaptive trigger controls should only appear for compatible devices and
supported output backends.

### 5.9 Diagnostics and latency testing

Provide diagnostic tools for:

-   Estimated input report frequency.
-   Input event timestamps.
-   Engine processing time.
-   Output update time.
-   Missed or delayed processing cycles.
-   CPU usage.
-   Device reconnect events.
-   Virtual-device status.

Latency must be measured and reported with a documented methodology. Do
not promise a universal end-to-end latency number based only on the
engine polling interval.

### 5.10 Profile backup and community

Later product capabilities:

-   Local profile backup and restore.
-   Profile version history.
-   Export/import bundles.
-   Optional community profile catalog.
-   Optional cloud sync.
-   Profile ratings and comments, if a backend is introduced.

Core remapping must remain usable without account creation or network
connectivity.

------------------------------------------------------------------------

## 6. Technology Stack

### 6.1 Architecture decision — C++20 Core

**Decision: OpenMapper uses C++20 for the entire application Core Engine.** The Core is a standalone native Windows process/library built with CMake. Tauri v2 remains the desktop shell and React/TypeScript remains the UI.

Important clarification: Tauri's Windows host integration is implemented in Rust by the Tauri framework. OpenMapper will not implement its Core Engine, input processing, profile runtime, device management, or mapping logic in Rust. The small Tauri host layer is framework glue only and communicates with the C++ Core through versioned IPC (preferably Windows Named Pipes).

Reasons for choosing C++20:

- Mature Windows SDK, HID, XInput, GameInput, and native debugging ecosystem.
- Natural integration path for Windows driver development and Virtual HID Framework prototypes.
- Strong support for low-level input processing, profiling, and native libraries.
- One language for the Core reduces cross-language FFI complexity.
- The developer's existing C/C++ experience makes maintenance and debugging more practical.

C++ does not automatically guarantee lower latency than Rust. Performance claims must be established through repeatable benchmarks. Use modern C++ practices, RAII, explicit ownership, strong types, sanitizers where available, and careful concurrency design.

### 6.2 Core engine

- C++20 (use the compiler/toolset version documented by the project).
- CMake as the build system.
- vcpkg manifest mode for dependency management, unless an ADR selects another reproducible package manager.
- Windows SDK and the `Windows` API surface for native integration.
- XInput for supported Xbox-compatible controllers.
- Windows HID APIs and/or HIDAPI for device-specific reports.
- GameInput where it offers a verified advantage for supported devices.
- `nlohmann/json` for JSON serialization at the application boundary.
- `spdlog` for structured logging.
- GoogleTest for unit and integration tests.
- SQLite for application metadata and local storage.
- `std::jthread`, `std::stop_token`, mutexes, condition variables, and bounded queues for thread lifecycle and communication. A third-party concurrency library may be added only when justified by profiling and documented in an ADR.

The real-time input path must not perform disk, network, UI, or blocking IPC operations. Avoid allocations in the hot loop where practical. Define ownership and synchronization rules explicitly.

### 6.3 Desktop UI

- Tauri v2 as the desktop shell.
- React and TypeScript for the UI.
- Tailwind CSS.
- Zustand for UI state.
- Inline SVG for controller visuals.
- Canvas or SVG-based curve editor.
- Tauri's Rust host layer is limited to window lifecycle, tray integration, permissions, and forwarding UI requests/events to the C++ Core. Do not put mapping or device logic in this layer.
- Generate TypeScript types from a language-neutral IPC schema (for example JSON Schema or an explicitly versioned protocol definition). Do not attempt to share C++ structs directly with TypeScript memory layouts.

### 6.4 Windows input APIs

Use an adapter-based input architecture. Candidate APIs:

- GameInput where it provides reliable device access.
- XInput for supported Xbox-compatible devices.
- Windows HID APIs / SetupAPI / HID parser APIs for device discovery and reports.
- Raw Input where appropriate.
- Windows process/window APIs for foreground detection.
- `SendInput` for keyboard and mouse output.

No single API should be assumed to cover every controller and every feature. Keep each API behind an input/output adapter and document which devices and connection modes have been tested.

### 6.5 Virtual controller backend

The virtual controller layer must be abstracted behind a stable C++ interface. **Do not make ViGEmBus a required dependency.** Evaluate Windows Virtual HID Framework (VHF), UMDF-based solutions, and maintained third-party virtual HID projects. Review driver signing, licensing, supported virtual device types, Windows compatibility, maintenance, installation, and uninstall requirements before selecting a production backend.

`libvirtualhid` may be evaluated as a candidate, but adoption requires a technical and licensing review. Do not assume it is automatically suitable for redistribution.

Illustrative interface:

```cpp
class IVirtualControllerBackend {
public:
    virtual ~IVirtualControllerBackend() = default;
    virtual Result<DeviceHandle> createDevice(const DeviceConfig& config) = 0;
    virtual Result<void> updateState(DeviceHandle handle, const ControllerState& state) = 0;
    virtual Result<void> sendFeedback(DeviceHandle handle, const DeviceFeedback& feedback) = 0;
    virtual Result<void> destroyDevice(DeviceHandle handle) = 0;
};
```

`Result`, `DeviceHandle`, and data types above are conceptual and must be defined in the shared C++ domain model. The mapping engine must not depend directly on a specific driver implementation.

### 6.6 Physical device hiding

HidHide may be evaluated for hiding physical devices from games while allowing OpenMapper to continue reading them. Requirements include explicit consent, scoped allow-list management, clear status, crash/shutdown recovery, and a documented manual unhide procedure. Never hide unrelated devices indiscriminately. Driver operations must be isolated from ordinary profile editing.

### 6.7 Build and dependency policy

- Use CMake presets for reproducible Debug and Release builds.
- Pin dependency versions through the package manager manifest and lock/baseline files.
- Keep third-party dependencies minimal and review their licenses.
- Build x64 first; keep architecture assumptions explicit.
- Enable compiler warnings at a high level and treat project-owned warnings as errors in CI where practical.
- Use AddressSanitizer/UndefinedBehaviorSanitizer where supported by the chosen Windows toolchain; document gaps.
- Keep driver projects and signing workflows separate from the user-mode Core build.

## 7. System Architecture

### 7.1 High-level components

``` text
React + TypeScript UI
        |
        v
Tauri v2 Application (thin host)
        |
        | Versioned IPC / Named Pipes
        v
OpenMapper C++20 Core Engine
        |
        +-- Device Manager
        +-- Input Adapters
        +-- Input Normalizer
        +-- Profile Runtime
        +-- Mapping Engine
        +-- Activator Engine
        +-- Layer Manager
        +-- Macro Engine
        +-- Stick / Trigger Processor
        +-- Gyro Processor
        +-- Output Router
        +-- Game Monitor
        +-- Virtual Device Manager
        +-- Device Hiding Manager
        |
        v
Windows Input / Output Subsystems
```

### 7.2 Process model

The C++20 Core should run as a separately managed user-session process and communicate with the Tauri host through versioned Windows Named Pipes. A temporary in-process prototype is acceptable only for isolated experiments; it must not become the production architecture.

The final process model must support:

-   UI restart without losing engine state, where safe.
-   Engine crash detection.
-   Clean engine shutdown.
-   IPC reconnection.
-   Version negotiation between UI and engine.
-   Safe release of held keyboard/mouse outputs.
-   Virtual-device cleanup or recovery.
-   Device-hiding recovery.

Do not create a Windows Service by default unless a tested requirement
justifies it. A background user-session process may be more appropriate
for user-specific controller access and interactive settings.

### 7.3 Thread model

Separate responsibilities:

-   Device discovery thread/task.
-   Per-device input reader or event-driven input adapter.
-   Input processing loop.
-   Output writer.
-   Game/window monitor.
-   IPC server.
-   Logging and diagnostics.
-   UI preview event publisher.

The input processing loop must not wait on UI, disk, network, or
unbounded logging operations.

### 7.4 Polling and performance targets

A 1000Hz processing target may be evaluated for devices and APIs that
support it. It is not a universal guarantee.

Requirements:

-   Avoid dynamic allocation in the hot loop.
-   Avoid long-held mutexes in the hot loop.
-   Use bounded communication channels.
-   Publish immutable or safely swappable profile snapshots.
-   Keep UI preview separate and throttle it to approximately 60Hz.
-   Measure input report intervals and processing time.
-   Test USB and Bluetooth separately.
-   Do not equate a 1ms software loop with 1ms end-to-end latency.

Thread priority should be selected based on benchmarks and stability
tests. Do not automatically use `THREAD_PRIORITY_HIGHEST` without
evidence that it improves behavior without harming system
responsiveness.

------------------------------------------------------------------------

## 8. Input Normalization and Device Abstraction

### 8.1 Normalized state

All physical controller adapters should translate supported input into a
normalized internal representation before mapping.

Illustrative model:

```cpp
struct ControllerState {
    pub buttons: ButtonFlags,
    pub dpad: DpadState,
    pub left_stick: StickState,
    pub right_stick: StickState,
    pub left_trigger: f32,
    pub right_trigger: f32,
    pub gyro: Option<GyroState>,
    pub accelerometer: Option<AccelerometerState>,
    pub timestamp_ns: u64,
}
```

This is an initial conceptual schema. Production types must define axis
ranges, coordinate conventions, timestamp source, button identity, and
optional capability behavior explicitly.

### 8.2 Preserve raw capabilities

Normalization must not discard device-specific information needed for:

-   Touchpad gestures.
-   Gyroscope and accelerometer.
-   Adaptive triggers.
-   LED control.
-   Rumble feedback.
-   Extra paddles or vendor-specific buttons.

Use a normalized common state plus optional device-specific
capability/report data.

### 8.3 Device identity

Represent devices using a combination of:

-   Vendor ID.
-   Product ID.
-   Serial number, if available.
-   Interface / collection identity.
-   Connection mode.
-   Stable path or OS device identity, where appropriate.

Do not rely solely on a display name.

### 8.4 USB and Bluetooth differences

Sony and Nintendo controllers may expose different HID report layouts
and capabilities over USB and Bluetooth.

For DualSense and DualShock 4:

-   Implement and test USB and Bluetooth parsers separately.
-   Validate report identifiers and offsets.
-   Validate checksums/CRC where required for output reports.
-   Test rumble, LED, and adaptive-trigger commands only on supported
    devices.
-   Keep raw report fixtures for regression tests.

Never send an output report based on an assumed layout.

------------------------------------------------------------------------

## 9. Mapping Engine

### 9.1 Pipeline

``` text
Physical Input
    |
    v
Input Normalization
    |
    v
Device / Profile Selection
    |
    v
Active Layer Resolution
    |
    v
Activator Evaluation
    |
    v
Mapping Actions
    |
    v
Stick / Trigger / Gyro Processing
    |
    v
Output Routing
    |
    +--> Keyboard / Mouse
    |
    +--> Virtual Controller
    |
    +--> Multiple outputs, if configured
```

The exact ordering of analog processing and activator evaluation must be
documented and tested to avoid ambiguous behavior.

### 9.2 Output types

Initial output types:

-   Keyboard key.
-   Mouse button.
-   Mouse movement.
-   Virtual controller button.
-   Virtual controller axis.
-   Macro.
-   Shift layer action.

Later output types may include scroll wheel, chord, and richer
accessibility actions.

### 9.3 Conflict handling

The engine and UI must detect:

-   Two inputs mapped to conflicting outputs.
-   A key held by one mapping and released by another.
-   Layer activation loops.
-   Invalid macro sequences.
-   Duplicate or ambiguous activators.
-   Output routes targeting an unavailable virtual device.

Define deterministic precedence and release semantics. Never leave
outputs held after a profile switch, device disconnect, engine shutdown,
or emergency stop.

### 9.4 Hot reload

Applying a profile must:

1.  Validate the new profile.
2.  Build an immutable runtime representation.
3.  Resolve invalid or unavailable device/output references.
4.  Atomically swap the active profile snapshot.
5.  Release outputs that are no longer valid.
6.  Preserve or reset layer state according to an explicit policy.
7.  Report success or a structured error to the UI.

------------------------------------------------------------------------

## 10. Profile Data Schema

Profiles are portable JSON documents with an explicit schema version.

Illustrative example:

``` json
{
  "schema_version": 1,
  "id": "uuid-v4",
  "name": "Example Game - Controller Layout",
  "game_ids": ["example-game"],
  "game_executables": ["example.exe"],
  "device_match": {
    "controller_family": "DualSense",
    "vendor_id": 1356,
    "product_id": 3302
  },
  "output": {
    "mode": "virtual_controller",
    "virtual_type": "Xbox360"
  },
  "default_layer_id": "main",
  "layers": [
    {
      "id": "main",
      "name": "Main Layer",
      "activation": null,
      "mappings": [
        {
          "input": "BTN_SOUTH",
          "activators": [
            {
              "trigger_type": "SinglePress",
              "action": {
                "type": "Key",
                "code": "Space"
              }
            },
            {
              "trigger_type": "LongPress",
              "hold_time_ms": 350,
              "action": {
                "type": "Macro",
                "steps": [
                  {
                    "type": "KeyDown",
                    "code": "C",
                    "delay_ms": 0
                  },
                  {
                    "type": "KeyUp",
                    "code": "C",
                    "delay_ms": 50
                  }
                ]
              }
            }
          ]
        }
      ],
      "sticks": {
        "LEFT_STICK": {
          "inner_deadzone": 0.08,
          "outer_deadzone": 0.98,
          "curve_type": "Linear",
          "output_mode": "VirtualStick"
        },
        "RIGHT_STICK": {
          "inner_deadzone": 0.05,
          "outer_deadzone": 1.0,
          "curve_type": "Linear",
          "output_mode": "Mouse",
          "sensitivity_x": 1.5,
          "sensitivity_y": 1.5
        }
      },
      "gyro": {
        "enabled": false,
        "activation_input": null,
        "output_mode": "Mouse",
        "sensitivity_x": 1.0,
        "sensitivity_y": 1.0
      }
    }
  ]
}
```

This is an illustrative baseline, not a final C++ type definition.
Before implementation, define:

-   All enums and allowed values.
-   Numeric ranges and units.
-   Optional vs required fields.
-   Default values.
-   Validation rules.
-   Migration strategy.
-   Unknown-field behavior.
-   Device-specific extensions.
-   Multiple output representation.
-   Macro and activator schemas.
-   Layer activation semantics.

Do not use free-form strings internally where a typed enum is
appropriate. JSON may serialize enums as readable strings.

### 10.1 Profile versioning

Every profile must include `schema_version`.

When the schema changes:

-   Provide explicit migrations.
-   Preserve user data.
-   Back up before migration.
-   Reject unsupported future versions with a clear message.
-   Never silently reinterpret an unknown action.

------------------------------------------------------------------------

## 11. Game Detection and Auto-Switching

### 11.1 Foreground detection

Use Windows foreground-window notifications, such as `SetWinEventHook`
with `EVENT_SYSTEM_FOREGROUND`, where appropriate.

Avoid high-frequency polling of all processes as the primary mechanism.

### 11.2 Matching rules

A game can be matched by:

-   Executable path.
-   Executable filename.
-   Process identity.
-   Window process ID.
-   Optional configured child-process rules.

Do not match only by window title if a stable executable identity is
available.

### 11.3 Switching behavior

Expected behavior:

1.  Game A becomes foreground.
2.  Engine resolves Game A's assigned profile.
3.  Engine validates device and output availability.
4.  Engine hot-loads the profile.
5.  UI receives a `profile_auto_switched` event.
6.  When focus leaves Game A, apply the configured fallback profile or
    the next foreground game's profile.

The user must be able to configure whether Alt+Tab returns to Desktop
Profile, keeps the last game profile, or follows another explicit
policy.

### 11.4 Multiple games

Handle:

-   Two games running simultaneously.
-   Launcher process followed by game process.
-   Game launchers that spawn child processes.
-   Games with multiple executables.
-   Game crash or exit.
-   Window focus changing to an unrelated application.

Profile switching must be deterministic and visible in logs.

------------------------------------------------------------------------

## 12. IPC Contract

### 12.1 Design requirements

Use typed request/response messages and typed events. For production
separation, prefer Named Pipes with a versioned protocol.

Tauri commands/events may be used as the UI-to-Tauri bridge. The Tauri
backend should not become the owner of the real-time input loop.

### 12.2 Initial commands

-   `get_engine_status() -> EngineStatus`
-   `get_connected_devices() -> Vec<DeviceInfo>`
-   `get_device_capabilities(device_id) -> DeviceCapabilities`
-   `apply_profile(profile) -> ApplyProfileResult`
-   `get_active_profile() -> Option<ProfileSummary>`
-   `set_live_preview(enabled)`
-   `scan_installed_games() -> Vec<GameEntry>`
-   `add_game(executable_path) -> GameEntry`
-   `toggle_device_hiding(device_id, hidden) -> DeviceHidingResult`
-   `run_input_test(device_id, options)`
-   `emergency_stop() -> RecoveryResult`

### 12.3 Initial events

-   `device_list_changed`
-   `device_state_changed`
-   `live_input_state`
-   `engine_status_changed`
-   `profile_auto_switched`
-   `profile_apply_failed`
-   `virtual_device_status_changed`
-   `device_hiding_status_changed`
-   `diagnostic_event`

### 12.4 Live preview

-   Only publish live preview while the relevant UI view is open or
    preview is explicitly enabled.
-   Throttle UI events to approximately 60Hz.
-   Do not stream every 1000Hz engine sample to the frontend.
-   Prefer compact normalized state messages.
-   Dropped preview frames must not affect remapping.

------------------------------------------------------------------------

## 13. Safety, Recovery, and Reliability

This section is mandatory and has priority over convenience features.

### 13.1 Stuck key/button prevention

On any of the following events:

-   Profile switch.
-   Physical controller disconnect.
-   Engine shutdown.
-   Engine crash recovery.
-   Output backend failure.
-   Emergency stop.

The engine must release all keyboard and mouse outputs it owns and reset
virtual output state.

Track output ownership so OpenMapper does not release keys or buttons
pressed by unrelated applications or devices.

### 13.2 Device hiding recovery

-   Do not hide devices until the virtual output path is confirmed
    operational, unless the user explicitly chooses another mode.
-   Maintain a recoverable device-hiding state.
-   Provide a documented recovery procedure.
-   On orderly shutdown, restore the expected device visibility state.
-   On crash, use a watchdog or recovery mechanism where feasible.
-   Never assume all hidden devices belong to OpenMapper.

### 13.3 Virtual device lifecycle

-   Create virtual devices only when needed.
-   Verify device creation before routing input.
-   Detect device removal and driver failure.
-   Destroy virtual devices on normal shutdown.
-   Provide cleanup after abnormal termination.
-   Never leave the physical controller hidden if the virtual output is
    unavailable.

### 13.4 Privileges and installation

-   Run the UI as a normal user where possible.
-   Elevate only the specific installer or driver-management operation
    that requires it.
-   Explain why elevation is needed.
-   Verify driver package signature and provenance.
-   Provide a clean uninstall and rollback path.
-   Do not silently install third-party drivers.

### 13.5 Security

-   Validate imported profile files.
-   Limit profile size and macro step count.
-   Do not execute arbitrary code from profiles.
-   Do not execute shell commands from macros.
-   Do not load untrusted native plugins.
-   Keep community profiles data-only.
-   Do not collect telemetry without explicit disclosure and consent.

------------------------------------------------------------------------

## 14. Repository Structure

Recommended C++ Core, Tauri host, and frontend structure:

```text
openmapper/
├── CMakeLists.txt
├── CMakePresets.json
├── vcpkg.json
├── README.md
├── OPENMAPPER_2.0_MASTER_SPEC.md
├── docs/
│   ├── ARCHITECTURE.md
│   ├── ADR/
│   ├── PROFILE_FORMAT.md
│   ├── IPC_PROTOCOL.md
│   ├── DRIVER_RESEARCH.md
│   ├── TEST_PLAN.md
│   └── ROADMAP.md
├── core/
│   ├── CMakeLists.txt
│   ├── include/openmapper/
│   │   ├── device/
│   │   ├── input/
│   │   ├── normalize/
│   │   ├── profile/
│   │   ├── remap/
│   │   ├── activator/
│   │   ├── layer/
│   │   ├── macro_engine/
│   │   ├── analog/
│   │   ├── gyro/
│   │   ├── output/
│   │   ├── virtual_device/
│   │   ├── hidhide/
│   │   ├── game_monitor/
│   │   ├── ipc/
│   │   └── diagnostics/
│   ├── src/
│   └── tests/
├── shared/
│   ├── protocol/
│   │   ├── schema/
│   │   └── generated/
│   └── domain/
├── apps/
│   ├── engine-host/          # C++ Core process entry point
│   └── tauri-shell/          # Thin Tauri host; no mapping logic
├── ui/
│   ├── src/
│   │   ├── app/
│   │   ├── pages/
│   │   │   ├── Dashboard/
│   │   │   ├── Controllers/
│   │   │   ├── MappingStudio/
│   │   │   ├── GameLibrary/
│   │   │   ├── Profiles/
│   │   │   ├── MacroStudio/
│   │   │   ├── Calibration/
│   │   │   └── Settings/
│   │   ├── components/
│   │   ├── assets/controllers/
│   │   ├── store/
│   │   ├── services/
│   │   └── types/
│   └── package.json
├── installer/
└── tests/
    ├── fixtures/
    ├── integration/
    └── hardware/
```

The exact folder structure may evolve through ADRs, but responsibilities must remain separated. The C++ Core owns device access, mapping, profiles at runtime, output routing, and game monitoring. The Tauri host owns desktop-shell integration only.

## 15. Testing Strategy

### 15.1 Unit tests

Test:

-   Input normalization.
-   Button state transitions.
-   Activator timing.
-   Layer transitions.
-   Stick deadzone and curve calculations.
-   Trigger threshold.
-   Macro validation.
-   Output ownership and release behavior.
-   Profile validation and migration.
-   Game matching rules.

### 15.2 Integration tests

Test:

-   Physical controller to normalized state.
-   Normalized state to keyboard/mouse output.
-   Physical controller to virtual controller.
-   Profile hot reload.
-   Game foreground switching.
-   Device disconnect/reconnect.
-   Engine/UI IPC reconnect.
-   Emergency stop and recovery.

### 15.3 Hardware test matrix

Test at minimum:

-   Xbox controller over USB.
-   Xbox controller over wireless/Bluetooth where supported.
-   DualShock 4 over USB and Bluetooth.
-   DualSense over USB and Bluetooth.
-   Switch Pro over USB and Bluetooth.

Record:

-   Windows version.
-   Controller firmware.
-   Connection type.
-   Driver/backend version.
-   Input report frequency.
-   Observed latency.
-   Feature support and known limitations.

### 15.4 Performance tests

Measure separately:

-   Device report interval.
-   Input read-to-normalized-state time.
-   Mapping processing time.
-   Output submission time.
-   UI preview update rate.
-   Idle and active CPU/memory usage.

Do not claim a universal sub-2ms latency. Set targets after collecting
reproducible measurements on representative hardware.

------------------------------------------------------------------------

## 16. Development Roadmap and Acceptance Criteria

Implementation must proceed in phases. A phase is complete only when its
acceptance criteria pass.

### Phase 0 --- Architecture and Driver Feasibility

Tasks:

-   Create repository, CMake project, and C++20 Core skeleton.
-   Verify Tauri v2 and React build.
-   Prototype XInput input reading.
-   Prototype HID input reading for one Sony controller.
-   Research and prototype a virtual HID backend.
-   Review driver signing, licensing, Windows compatibility,
    installation, and uninstall requirements.
-   Prototype HidHide integration and recovery in a controlled test
    environment.
-   Define normalized controller state.
-   Define IPC message versioning.

Acceptance criteria:

-   Desktop shell starts successfully.
-   A physical controller can be identified and read in a test program.
-   Virtual-device options are documented with a tested recommendation.
-   Driver risks and recovery behavior are documented.
-   No retired driver is treated as a required production dependency.

### Phase 1 --- Core Engine and Passthrough

Tasks:

-   Implement device manager.
-   Implement XInput adapter.
-   Implement initial HID adapter.
-   Implement input normalization.
-   Implement output abstraction.
-   Implement keyboard/mouse output.
-   Implement selected virtual controller backend prototype.
-   Implement safe release of all owned outputs.
-   Implement engine status and diagnostics.

Acceptance criteria:

-   Physical input is read reliably.
-   Normalized state is correct for supported buttons and axes.
-   Basic controller passthrough works through the selected virtual
    backend, if Phase 0 validates one.
-   One controller button can map to a keyboard key.
-   Disconnect and shutdown release owned outputs.
-   Latency and report intervals are measured, not assumed.

### Phase 2 --- Tauri UI and Interactive Controller Studio

Tasks:

-   Build navigation and dark theme.
-   Build controller list and connection status.
-   Add Xbox SVG.
-   Add DualSense SVG.
-   Add live input highlighting.
-   Add Input Tester.
-   Add click-to-map interaction.
-   Add keyboard, mouse, and controller output mapping.
-   Add profile save/load.

Acceptance criteria:

-   UI detects connected devices through the engine.
-   Pressing a physical button highlights the correct SVG control.
-   User can click a visual control and assign a supported output.
-   Mapping can be applied without restarting the engine.
-   UI preview can be disabled without affecting engine input
    processing.

### Phase 3 --- Profile System and Game Library

Tasks:

-   Finalize versioned profile schema.
-   Implement JSON import/export.
-   Implement SQLite metadata storage.
-   Implement profile validation.
-   Implement Steam scanning.
-   Implement Epic scanning where feasible.
-   Implement manual EXE import.
-   Implement foreground window monitor.
-   Implement per-game profile assignment.
-   Implement Desktop Profile.
-   Implement System Tray.

Acceptance criteria:

-   User can create, edit, duplicate, import, and export profiles.
-   User can assign a profile to a game.
-   Focusing a configured game activates its profile.
-   Leaving the game follows the configured fallback policy.
-   Launcher processes are not incorrectly treated as game processes.
-   Profile switching is logged and visible.

### Phase 4 --- Advanced Mapping

Tasks:

-   Implement Shift Layers.
-   Implement SinglePress, Hold, LongPress, DoublePress, Toggle, and
    Turbo activators.
-   Implement stick deadzone.
-   Implement response curves.
-   Implement trigger processing.
-   Implement Macro Studio and validation.
-   Implement Gyro-to-Mouse for supported devices.
-   Implement calibration UI.

Acceptance criteria:

-   Layer transitions are deterministic.
-   No stuck output occurs during layer/profile changes.
-   Curves match tested reference values.
-   Macro validation rejects unmatched down/up sequences.
-   Gyro features appear only for supported devices.
-   Calibration can be saved and restored.

### Phase 5 --- Virtual Device and Device Hiding Productionization

Tasks:

-   Finalize virtual controller backend.
-   Support required virtual output profiles.
-   Implement device lifecycle management.
-   Integrate HidHide if validated.
-   Implement allow-list and device ownership rules.
-   Implement recovery/watchdog behavior.
-   Implement installer and uninstaller handling.

Acceptance criteria:

-   Virtual device creation, update, feedback, and removal are reliable.
-   Physical device hiding is opt-in and scoped.
-   Engine failure does not permanently hide the physical controller.
-   Recovery procedure is tested.
-   Driver installation and removal are documented.

### Phase 6 --- Product Quality

Tasks:

-   Dashboard.
-   Multiple controller routing.
-   Profile backup and restore.
-   Controller diagnostics.
-   Latency tester.
-   Battery status where available.
-   Vibration Studio.
-   Improved game metadata and library UX.
-   Crash-safe logging.
-   Update mechanism.

Acceptance criteria:

-   Core features work offline.
-   Profiles survive app updates.
-   Diagnostics provide actionable information.
-   Multiple controllers do not cross-route input unexpectedly.
-   Uninstall restores the documented safe state.

### Phase 7 --- Optional Ecosystem

Tasks:

-   Community profile catalog.
-   Optional cloud sync.
-   Profile ratings and comments.
-   In-game overlay.
-   Additional launcher integrations.
-   Additional controller families.

Acceptance criteria:

-   Community data is validated and data-only.
-   Core app remains functional without login or network.
-   Cloud sync never silently overwrites newer local profiles.
-   Users can disable online features.

### Schedule guidance

Do not treat calendar estimates as acceptance criteria. Hardware,
driver, signing, and compatibility work can take substantially longer
than UI implementation. Estimate each phase after Phase 0 prototypes and
keep driver feasibility as a tracked risk.

------------------------------------------------------------------------

## 17. Priority Matrix

### P0 --- Required foundation

-   Controller detection.
-   Input normalization.
-   Input Tester.
-   Mapping Engine.
-   Profile system.
-   Keyboard/mouse output.
-   Safe output release.
-   Interactive controller UI.

### P1 --- Core product

-   Game Library.
-   Auto profile switching.
-   System Tray.
-   Virtual controller backend.
-   Device hiding and recovery, if validated.
-   Multiple controller management.
-   Profile backup/restore.
-   Calibration.

### P2 --- Advanced features

-   Macro Studio.
-   Shift Layers and advanced activators.
-   Response curves.
-   Gyro.
-   Vibration.
-   Latency diagnostics.
-   Battery monitor.

### P3 --- Ecosystem

-   Community profiles.
-   Cloud sync.
-   In-game overlay.
-   Portable mode.
-   More launcher and controller integrations.

------------------------------------------------------------------------

## 18. Initial MVP Definition

The first usable MVP should include:

1.  Modern Windows desktop shell.
2.  Detection of at least one Xbox-compatible controller.
3.  Detection of at least one HID-based PlayStation controller, if
    feasible within the first implementation cycle.
4.  Interactive controller visualization.
5.  Real-time Input Tester.
6.  Button-to-keyboard mapping.
7.  Local profile creation and persistence.
8.  Safe release of held outputs.
9.  Basic diagnostics and logs.

Do not block the first MVP on:

-   Community.
-   Cloud sync.
-   Overlay.
-   Full launcher coverage.
-   Advanced gyro.
-   Complex macro editor.
-   A custom kernel driver.

Virtual controller support is a key product requirement, but its backend
must be selected through Phase 0 feasibility work rather than assumed.

------------------------------------------------------------------------

## 19. Initial Implementation Task Order

When starting development, follow this order:

1.  Inspect the repository and available Windows development
    environment.
2.  Create `docs/` and record architecture decisions.
3.  Create the CMake-based C++20 Core, domain types, and versioned IPC schema.
4.  Create a minimal Tauri v2 + React UI.
5.  Build a standalone XInput reader and print normalized state.
6.  Add HID reader prototype and test a physical HID controller.
7.  Define normalized controller state and capability model.
8.  Implement Input Tester event flow to UI.
9.  Implement output abstraction and keyboard mapping.
10. Implement profile schema, validation, and local persistence.
11. Build interactive SVG mapping UI.
12. Implement hot reload and safe output release.
13. Start game detection only after the mapping pipeline is stable.
14. Begin virtual-device productionization after Phase 0 driver
    decision.

At the end of each task:

-   Run formatting.
-   Run static checks.
-   Run unit tests.
-   Build the affected project.
-   Report changed files.
-   Report tests executed and their results.
-   List known limitations.
-   Do not claim hardware validation unless it was actually performed on
    hardware.

------------------------------------------------------------------------

## 20. Definition of Done

A feature is complete only when:

-   Its behavior is implemented.
-   Its failure cases are handled.
-   Its data is validated and persisted where applicable.
-   Its UI states are implemented, including loading, empty, error, and
    unsupported states.
-   Unit tests pass.
-   Relevant integration tests pass.
-   Logs are useful without flooding the hot loop.
-   Documentation is updated.
-   No known stuck-input or device-recovery regression is introduced.

A phase is complete only when all phase acceptance criteria are met and
the results are recorded.

------------------------------------------------------------------------

## 21. Open Technical Decisions

The following decisions must be resolved through prototypes and ADRs,
not guesses:

1.  Which virtual HID backend is suitable for distribution and long-term
    maintenance?
2.  Which controller families should use GameInput, XInput, HIDAPI, or
    Windows HID directly?
3.  What is the final engine process model: child process or
    user-session background process?
4.  What is the safest HidHide integration and recovery design?
5.  Which controller feedback features can be supported reliably per
    device and connection mode?
6.  Which game launcher scanners are reliable and maintainable?
7.  What latency metrics can be measured reproducibly across USB and
    Bluetooth?

Until these decisions are validated, keep the relevant interfaces
abstract and avoid hard dependencies.

------------------------------------------------------------------------

## 22. Final Product Direction

OpenMapper should be built as a reliable remapping engine first and a
polished controller-management product around it.

The defining product experience is:

-   Open OpenMapper.
-   See connected controllers and their live state.
-   Select a game.
-   Edit its controller layout visually.
-   Apply the profile immediately.
-   Launch or focus the game and have the correct profile activate
    automatically.
-   Diagnose, back up, and restore configurations without losing device
    access.

**Engineering foundation:** C++20 Core + CMake + versioned Named Pipes IPC + Tauri v2 thin host + React + TypeScript.\
**Core differentiator:** Interactive Controller Studio + reliable
per-game profile switching.\
**Long-term direction:** A modular, extensible Windows controller
platform with safe virtual-device support and an optional profile
ecosystem.
