# Driver & Device Hiding Research (Phase 0)

## 1. Virtual Controller Backend Candidates

| Candidate | Architecture | Status / Maintenance | Signing & Distribution | Phase 0 Assessment |
| :--- | :--- | :--- | :--- | :--- |
| **ViGEmBus** | KMDF Bus Driver | **Retired / EOL** | Legacy signed binaries only | **Rejected** as required dependency per Master Spec §6.5. |
| **Windows Virtual HID Framework (VHF)** | UMDF 2.0 / KMDF Microsoft Inbox Framework | **Active (Microsoft)** | Requires EV cert + Microsoft Attestation Signing (WHQL) for public release; test-signing for dev | **Primary Recommended Candidate** for Phase 5. Cleanest long-term Windows 10/11 support for virtual HID gamepads. |
| **Third-party Virtual HID (`libvirtualhid`, etc.)** | Varies (UMDF/KMDF) | Requires ongoing audit | License compatibility & driver signing must be verified per release | **Secondary Candidate**; evaluate only if VHF scope is insufficient for Xbox 360 XUSB emulation. |

## 2. Physical Device Hiding (HidHide) Risks & Recovery

Hiding a physical controller prevents double-input in games when a virtual controller is active, but carries high operational risk:

- **Risk:** If OpenMapper crashes while a physical device is hidden, the user loses controller access in all games.
- **Mandatory Safeguards (Spec §13.2):**
  1. Device hiding is **strictly opt-in** and disabled by default.
  2. Never hide a physical controller unless a virtual output backend is verified active and operational.
  3. Record OpenMapper-owned hidden device instance paths in a persistent recovery manifest (`%APPDATA%\OpenMapper\hidden_devices.json`).
  4. On orderly shutdown or emergency stop, unhide only devices owned by OpenMapper.
  5. Document manual recovery: users can always open the HidHide Configuration Client or run `openmapper-core.exe --recover-devices` to restore visibility.
  6. Never assume every hidden device on the system belongs to OpenMapper.
