# OpenMapper 2.0 — Test Plan

## 1. Unit Tests (`core/tests/`, GoogleTest)
- **Normalization (`test_normalizer.cpp`)**:
  - XInput raw state -> normalized `ControllerState` (buttons, D-pad, signed 16-bit sticks -> `[-1, 1]`, 8-bit triggers -> `[0, 1]`).
  - DualSense USB (Report ID `0x01`, 64 bytes) and Bluetooth (Report ID `0x31`, 78 bytes) raw byte fixtures.
  - DualShock 4 USB (Report ID `0x01`) raw byte fixture.
- **Analog Processing (`test_analog.cpp`)**:
  - Inner/outer radial deadzone clamping.
  - Linear, Aggressive, Smooth, and Custom Cubic Bezier response curves against reference points.
  - Axis inversion, sensitivity scaling, and trigger threshold detection.
- **Activators & Layers (`test_activators_layers.cpp`)**:
  - Deterministic timing for SinglePress, Hold, LongPress, DoublePress, Toggle, and Turbo.
  - Layer Hold & Toggle transitions without leaving stuck outputs.
- **Profiles & Validation (`test_profile.cpp`)**:
  - Valid schema v1 JSON round-trip.
  - Rejection of unsupported `schema_version`, invalid deadzones, layer loops, conflicting outputs, and unbalanced macro KeyDown/KeyUp pairs.
- **Mapping Engine & Safety (`test_mapping_engine.cpp`)**:
  - Button-to-key mapping via mock output sink.
  - Atomic hot-reload releases outputs no longer bound in the new profile.
  - Disconnect and `emergencyStop()` release 100% of owned keys/buttons without touching unowned keys.

## 2. Hardware Validation Matrix (Tracked Separately)
Hardware tests are only marked passed when physically executed on real controllers (Xbox USB/BT, DualSense USB/BT, DS4 USB/BT, Switch Pro USB/BT). Simulated unit tests never substitute for hardware validation.
