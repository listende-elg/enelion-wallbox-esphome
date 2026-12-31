# Reverse Engineering Notes

How the Enelion Bridge 2.5 (`COM V2.5`) ↔ PilotBox (`PBX2.5R3`) interface was completely decoded and verified from firmware artifacts and hardware bench probing.

---

## 1. Firmware Analysis (`Bridge2.5_v_3.1.9`)

The official Enelion Bridge 2.5 update package (`fw_bridge_without_pbx_update`) is a **Base64-encoded gzipped GNU tar archive** containing the OpenWrt application layer written in unobfuscated Python 3.

Key modules inspected:

| Module | Key Findings |
|---|---|
| `modules/i2c/i2cMiddleware.py` | Revealed the physical bus: Linux `smbus` master talking to 7-bit I²C slave **`0x10`**, plus `direction_pin = 14` (8devices Lima **Pin 47 / GPIO14**) polled as active-HIGH data-ready before `read_i2c_block_data(0x10, 0xE0, 12)`. |
| `modules/i2c/i2cProtocol.py` | Defined the exact bit-packed 4-byte header (`Broadcast` bit, 8-bit `Addr`, 12-bit `Cmd`, byte-3 `CRC-8`), all command IDs (`101..1108`), and confirmed RX CRC verification is bypassed because RX always reads 12 zero-padded bytes. |
| `modules/i2c/crc.py` | Contained the custom 256-byte `CRC8` lookup table (`crc = TABLE[crc ^ b]` skipping byte index 3). |
| `Connector.py` & `ocpp/16/enelion.py` | Documented exact OCPP state enums (`0..8`), error enums (`0..15`), lock states (`0..2`), meter measurand bitmask offsets (`904` → `906..926`), and how `SetCurrentLimit` (`1105`, deci-Amps + phase count) is used for 0 A pausing and dynamic load throttling. |

### Why One ESP32 Controls Both Sockets

In `Connector.py` and `i2cMiddleware.py`, the Bridge only ever opens **one** I²C device (`0x10`), yet sends frames with `addr = 1` and `addr = 2` (and `addr = 0` broadcasts). The Master PilotBox (`PBX2.5R3`) routes `addr = 2` frames transparently over the internal CAN bus (`Enelion Chain`) to the second PilotBox.

---

## 2. Hardware Identification (`COM V2.5` vs `PBX2.5R3`)

The removed `COM V2.5` board (`100-001-500-002`) is built around an **8devices Lima** Wi-Fi SoM (QCA4531/QCA9531, MAC OUI `c4:93:00`). Because QCA4531 has no hardware I²C peripheral, OpenWrt bit-bangs I²C via `i2c-gpio` on the Lima's bootstrap-safe GPIOs alongside `GPIO14`.

### Bench Verification Steps & Gotchas Found

1. **Mirrored 2×5 Header Discovery:** Continuity testing on the flipped `COM V2.5` board initially labeled `COM Pin 10 = GND`, `COM Pin 9 = +12 V`, `COM Pin 8 = DIR`. Probing the live green `PBX2.5R3` socket showed `PBX Pin 9 = GND` and `PBX Pin 10 = +12 V` — revealing that the odd/even columns mirror across the board-to-board mate (`COM 10 ↔ PBX 9`, `COM 9 ↔ PBX 10`, `COM 8 ↔ PBX 7`, `COM 6 ↔ PBX 5`, `COM 5 ↔ PBX 6`).
2. **Pull-Up Confirmation:** Measuring resistance from `PBX Pins 5 & 6` to the PilotBox `3.3 V` test pad gave **`2.0 kΩ`** on both lines, confirming the I²C bus is natively 3.3 V with onboard pull-ups — no level shifter or external resistors needed for ESP32-S3.
3. **Power Supply Discovery:** `PBX Pin 10` supplies **`+12 V DC`** (which fed `COM V2.5`'s onboard buck converter). Stepping this rail down to 5 V via a compact buck converter keeps the PilotBox's internal 3.3 V rail completely unloaded.

---

## 3. Live Validation & Production Polish

After wiring an ESP32-S3-N16R8 to the sealed Wallbox Duo Power:
- **I²C Bus Scan:** Immediately ACKed at `0x10` on 100 kHz.
- **Dual-Socket Discovery:** Both `addr = 1` and `addr = 2` responded with FW `4.4.0`, serial numbers, status (`Available` / `SuspendedEV`), and exact 48-bit Wh MID meter registers.
- **Live Control Tests in `"PB"` Fail-Safe Mode:**
  - `SetCurrentLimit` `16 A → 8 A → 16 A`: `Current Offered` dropped instantaneously `16.0 A → 8.0 A` (`5,520 W`) and restored `16.0 A` (`11,040 W`).
  - `Charging Enabled` `OFF → ON`: immediately switched to `Status = SuspendedEVSE`, `Current Offered = 0.0 A`, `Power Offered = 0 W`, and cleanly resumed to `16.0 A` without unlocking the Type 2 cable.
- **ESPHome Loop-Budget Fix:** The initial firmware drained up to 16 queued RX frames in a single `loop()` call, triggering `52–64 ms` ESPHome loop-time warnings during meter bursts. Capping `drain_rx_()` at **4 frames per tick** eliminated every loop warning (`warns = 0`) while keeping update latency imperceptible.
