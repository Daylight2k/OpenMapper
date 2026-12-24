# OpenMapper IPC Protocol Specification (v1)

## Transport

- **Endpoint:** `\\.\pipe\openmapper_ipc_v1`
- **Mode:** Byte stream, duplex, overlapped I/O.
- **Framing:** 4-byte unsigned little-endian integer (`uint32_t`) payload length (max 1 MiB) followed by UTF-8 JSON bytes.

## Envelope Format

### Request (Client -> Core)
```json
{
  "protocol_version": 1,
  "type": "request",
  "id": "req-1",
  "command": "get_engine_status",
  "payload": {}
}
```

### Response (Core -> Client)
```json
{
  "protocol_version": 1,
  "type": "response",
  "id": "req-1",
  "ok": true,
  "payload": {},
  "error": null
}
```

### Event (Core -> Client)
```json
{
  "protocol_version": 1,
  "type": "event",
  "event": "live_input_state",
  "payload": {}
}
```

## Supported Commands (v1)

| Command | Payload | Response Payload |
| :--- | :--- | :--- |
| `get_engine_status` | `{}` | `EngineStatus` |
| `get_connected_devices` | `{}` | `{ "devices": DeviceInfo[] }` |
| `get_device_capabilities` | `{ "device_id": string }` | `DeviceCapabilities` |
| `list_profiles` | `{}` | `{ "profiles": ProfileSummary[] }` |
| `get_profile` | `{ "profile_id": string }` | `Profile` |
| `save_profile` | `{ "profile": Profile }` | `{ "profile_id": string, "warnings": string[] }` |
| `delete_profile` | `{ "profile_id": string }` | `{ "deleted": bool }` |
| `apply_profile` | `{ "profile": Profile }` | `ApplyProfileResult` |
| `get_active_profile` | `{}` | `{ "profile": ProfileSummary \| null }` |
| `set_live_preview` | `{ "enabled": bool }` | `{ "enabled": bool }` |
| `emergency_stop` | `{}` | `RecoveryResult` |

## Supported Events (v1)

- `device_list_changed`: `{ "devices": DeviceInfo[] }`
- `live_input_state`: Throttled to ~60Hz only while `live_preview` is enabled. Contains normalized `ControllerState` + `device_id`.
- `engine_status_changed`: `EngineStatus`
- `profile_apply_failed`: `{ "profile_id": string, "errors": string[] }`
