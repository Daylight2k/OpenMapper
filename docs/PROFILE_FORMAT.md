# OpenMapper Profile Format (Schema Version 1)

Profiles are portable UTF-8 JSON documents validated against `shared/protocol/schema/profile_v1.schema.json`.

## Versioning & Migration Rules
- Every profile **must** declare `"schema_version": 1`.
- Unsupported future schema versions are rejected with a structured validation error.
- Unknown action types are rejected rather than silently reinterpreted.
- Maximum profile file size: 256 KiB. Maximum macro steps per action: 64.

## Canonical Input Identifiers (`ButtonId`)
- Face buttons: `BTN_SOUTH` (A / Cross), `BTN_EAST` (B / Circle), `BTN_WEST` (X / Square), `BTN_NORTH` (Y / Triangle)
- Shoulders & Triggers: `BTN_LB`, `BTN_RB`, `BTN_LT`, `BTN_RT`
- Stick clicks: `BTN_L3`, `BTN_R3`
- System: `BTN_SELECT`, `BTN_START`, `BTN_GUIDE`, `BTN_TOUCHPAD`, `BTN_CAPTURE`
- D-Pad: `DPAD_UP`, `DPAD_DOWN`, `DPAD_LEFT`, `DPAD_RIGHT`

## Activators
- `SinglePress`: Fires immediately on press, releases on release.
- `Hold`: Fires after `hold_time_ms` (default 250 ms), releases when button is released.
- `LongPress`: Fires once when held >= `hold_time_ms` (default 400 ms).
- `DoublePress`: Fires when pressed twice within `double_press_window_ms` (default 300 ms).
- `Toggle`: Toggles output held/released state on each press.
- `Turbo`: Repeats press/release every `turbo_interval_ms` (min 20 ms, default 80 ms) while held.

## Output Actions
- `Key`: `{ "type": "Key", "code": "Space" | "W" | "A" | ... }`
- `MouseButton`: `{ "type": "MouseButton", "button": "Left" | "Right" | "Middle" | "X1" | "X2" }`
- `VirtualButton`: `{ "type": "VirtualButton", "button": "BTN_SOUTH" | ... }` (requires active virtual backend)
- `LayerShift`: `{ "type": "LayerShift", "layer_id": string, "mode": "Hold" | "Toggle" }`
- `Macro`: `{ "type": "Macro", "steps": [{ "type": "KeyDown" | "KeyUp" | "MouseDown" | "MouseUp" | "Delay", ... }] }` (validated for balanced Down/Up!)
