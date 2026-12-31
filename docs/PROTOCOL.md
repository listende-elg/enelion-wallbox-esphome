# Enelion PilotBox I²C Protocol Specification

> **Source:** Reverse-engineered from Enelion's official `Bridge2.5_v_3.1.9` firmware (`modules/i2c/i2cProtocol.py`, `i2cMiddleware.py`, `crc.py`, `Connector.py`, `ocpp/16/enelion.py`) and verified live against an Enelion Wallbox Duo Power (`PBX2.5R3`, PilotBox FW `4.4.0`).

---

## 1. Physical Layer & Bus Transactions

- **Topology:** ESP32-S3 is the **I²C Master**; Master PilotBox (`PBX2.5R3`, STM32) is the **I²C Slave**.
- **7-bit Slave Address:** **`0x10`**
- **Voltage:** `3.3 V` open-drain (2.0 kΩ pull-ups already populated on `PBX2.5R3`).
- **Clock Frequency:** **`100 kHz`** standard mode.
- **Clock Stretching Timeout:** Configure **≥ 20 ms** (`timeout: 20ms` in ESPHome) because the STM32 PilotBox may clock-stretch while bridging frames over internal CAN.
- **Data-Ready Interrupt (`DIR / IRQ`):** `3.3 V` active-HIGH output from PilotBox (`PBX Pin 7`). **HIGH means at least one 12-byte RX frame is queued in the PilotBox's outgoing buffer.**

### Write Transaction (Master → PilotBox)

Direct I²C write of **4 to 12 bytes** (4-byte header + 0..8 byte payload) with **no SMBus byte-count prefix**:

```text
START → [0x20 (0x10<<1 | W)] → msg[0] → msg[1] → ... → msg[N-1] → STOP
```

Pace consecutive TX writes by **≥ 60 ms** so the Master PilotBox has time to forward frames addressed to `addr = 2` over the internal CAN chain without overflowing its RX queue.

### Read Transaction (PilotBox → Master)

Only perform reads while **`DIR / IRQ` is HIGH**. Write register command byte **`0xE0`**, issue a **Repeated START**, and read **12 bytes**:

```text
START → [0x20 (W)] → [0xE0] → ReSTART → [0x21 (R)] → rx[0..11] → STOP
```

Keep reading while `DIR / IRQ` remains HIGH (for example, a single `904 MeterValuesRequest` queues 7 separate 12-byte RX frames!).

> **ESPHome Loop-Budget Tip:** Reading too many consecutive frames in a single `loop()` tick can exceed ESPHome's 50 ms component warning threshold. Drain at most **4 frames per `loop()` tick** (~12 ms max) — remaining queued frames are drained automatically on the very next tick.

---

## 2. Frame Layout

![Enelion I2C Frame Format](images/protocol-frame.svg)

Every TX and RX message shares an identical 4-byte header followed by a little-endian payload:

| Byte | Bits | Field | Description |
|---|---|---|---|
| `0` | `7..5` | Reserved | `0` |
| `0` | `4` | `Broadcast` | `1` (`0x10`) for broadcast commands (`addr = 0`), else `0` |
| `0` | `3..0` | `Addr[7:4]` | High nibble of 8-bit node address (`0` = broadcast / Energy Guard, `1` = Socket 1, `2` = Socket 2) |
| `1` | `7..4` | `Addr[3:0]` | Low nibble of 8-bit node address |
| `1` | `3..0` | `Cmd[11:8]` | High 4 bits of 12-bit command ID (`0..4095`) |
| `2` | `7..0` | `Cmd[7:0]` | Low 8 bits of 12-bit command ID |
| `3` | `7..0` | `CRC-8` | Custom lookup-table CRC-8 computed over `msg[0..2] + msg[4..N-1]` (**byte 3 excluded**) |
| `4..11` | — | `Payload` | `0..8` bytes on TX; fixed `8` bytes (zero-padded) on RX |

### Encoding (TX)

```c
frame[0] = (broadcast ? 0x10 : 0x00) | ((addr >> 4) & 0x0F);
frame[1] = ((addr & 0x0F) << 4) | ((cmd >> 8) & 0x0F);
frame[2] = cmd & 0xFF;
// copy payload[0..payload_len-1] into frame[4..4+payload_len-1]
frame[3] = enelion_crc8(frame, 4 + payload_len);
```

### Decoding (RX, 12 bytes)

```c
uint8_t  addr = ((rx[0] & 0x0F) << 4) | ((rx[1] & 0xF0) >> 4);
uint16_t cmd  = ((rx[1] & 0x0F) << 8) | rx[2];
const uint8_t *payload = rx + 4;
```

> **Note on RX CRC:** RX always transfers a fixed 12 bytes even when the PilotBox computed its CRC over a shorter logical payload before zero-padding the tail. Enelion's own Python `loads()` skips RX CRC verification for this reason; always compute TX CRC accurately over the exact TX frame length `4 + payload_len`.

---

## 3. Custom CRC-8 Lookup Table

Enelion uses a proprietary 256-byte CRC-8 lookup table (not a standard polynomial shift table; initial state `crc = 0x00`, step `crc = TABLE[crc ^ byte]`):

```c
static const uint8_t ENELION_CRC8_TABLE[256] = {
    0x06, 0x5F, 0xF3, 0xF8, 0xE4, 0x69, 0xBA, 0x62, 0xF7, 0xF1, 0x3D, 0x6F, 0xA0, 0x33, 0xC9, 0x51,
    0x78, 0xCE, 0x6D, 0xDD, 0x5D, 0x04, 0xD1, 0x19, 0xBF, 0x01, 0xAE, 0xBC, 0x75, 0xF4, 0x65, 0xDE,
    0xC8, 0x7D, 0xC2, 0x18, 0x4A, 0xB1, 0xE3, 0x88, 0x44, 0x22, 0x9E, 0x64, 0x48, 0x32, 0xBD, 0x8B,
    0xD0, 0xF2, 0x21, 0x3F, 0x29, 0x27, 0xD2, 0xE5, 0x89, 0xEB, 0x6E, 0xD9, 0x8F, 0x76, 0x02, 0x42,
    0x81, 0x7F, 0x12, 0x31, 0xEC, 0xE2, 0x9C, 0x61, 0xB5, 0xAC, 0x54, 0xCC, 0x8E, 0x14, 0x28, 0xA2,
    0x98, 0x4F, 0xAD, 0xF5, 0x2A, 0x9F, 0xD5, 0xEE, 0x49, 0x96, 0xED, 0x8A, 0xC6, 0x71, 0x41, 0xEA,
    0x8D, 0xC3, 0x1B, 0x52, 0x1D, 0x17, 0xAA, 0x13, 0xA4, 0x24, 0xDF, 0x6C, 0xB6, 0x60, 0xDB, 0x1E,
    0xCF, 0xDC, 0xE7, 0xE8, 0x53, 0x58, 0x2F, 0x40, 0x4C, 0x6A, 0x8C, 0x07, 0xB2, 0x3A, 0xFF, 0x3C,
    0xA9, 0x16, 0x83, 0xB3, 0x46, 0xE0, 0x3E, 0xC4, 0x7A, 0x55, 0x92, 0x93, 0x2E, 0x79, 0x66, 0x74,
    0xCD, 0x4D, 0xA3, 0xAB, 0x25, 0xFB, 0xFC, 0x7C, 0xA8, 0x3B, 0x7B, 0x0A, 0x57, 0x05, 0x56, 0x38,
    0x94, 0xD8, 0x73, 0x97, 0x0C, 0x34, 0x85, 0xDA, 0x1A, 0x08, 0x9A, 0x0B, 0x4E, 0xE1, 0x47, 0x63,
    0x59, 0x68, 0xFA, 0x45, 0x5B, 0x9B, 0x77, 0x72, 0x43, 0x70, 0xB4, 0xD6, 0xB9, 0x5A, 0x67, 0xC0,
    0xA7, 0x00, 0x87, 0x0E, 0xF0, 0x4B, 0xCA, 0xC1, 0x37, 0x11, 0x1F, 0xCB, 0xB8, 0x50, 0x6B, 0x03,
    0x82, 0x95, 0xE6, 0x30, 0x35, 0xD7, 0x0D, 0xD3, 0x91, 0x1C, 0x15, 0x2D, 0x36, 0xEF, 0xFE, 0xA1,
    0x23, 0xC5, 0xC7, 0x86, 0x10, 0x84, 0x20, 0xBB, 0x7E, 0x99, 0x0F, 0xAF, 0xB7, 0xFD, 0x5E, 0x2B,
    0xF6, 0xD4, 0x9D, 0xA6, 0x2C, 0xE9, 0x09, 0x90, 0xB0, 0xA5, 0x39, 0x26, 0x80, 0x5C, 0xBE, 0xF9
};
```

---

## 4. Command Reference

### 4.1 Discovery, Identity & Configuration

| Cmd ID | Name | Dir | Payload | Description |
|---:|---|---|---|---|
| `101` | `StartSystem` | TX (bcast) | — | Broadcast boot sync (`addr=0, broadcast=1`) |
| `102` | `ConnectorStart` | RX | — | PilotBox booted / re-announced itself |
| `103` | `CheckVersion` | TX / RX | — / 8 B | Requests FW version (PilotBox may reply with `103` or `106`) |
| `105` | `WhoIsTheMaster` | TX (bcast) | — | Master PilotBox replies with `107 ImTheMaster` |
| `106` | `SoftwareVersion` | RX | 8 B | `d[0..2]` = `major.minor.patch`, `d[3]` = ASCII suffix; `d[4..7]` = bootloader |
| `107` | `ImTheMaster` | RX | — | Sender `addr` is the Master PilotBox |
| `108` | `GetSerialNumber` | TX | — | Requests 4-byte serial number |
| `109` | `SerialNumber` | RX | 4 B | 8-char hex serial (`%02x%02x%02x%02x`) |
| `301` | `SoftReset` | TX | — | Soft reboot target PilotBox |
| `302` | `HardReset` | TX | — | Hard reboot target PilotBox |
| `307` | `AuthorizationMethod` | TX | 1 B | **`0x00` = `"PB"`** (local/fail-safe Free Charge), `0x01` = `"COM"` (bridge must authorize) |
| `310` | `SetLockMode` | TX | 1 B | `0` = Automatic, `1` = Always Open, `2` = Always Closed |

### 4.2 Status, Lock & Charge Control

| Cmd ID | Name | Dir | Payload | Description |
|---:|---|---|---|---|
| `501` | `GetStatus` | TX | — | Replies with `502 StatusNotification` |
| `502` | `StatusNotification` | RX | 5 B | `d[0]` = state (`0..8`), `d[1]` = OCPP error (`0..15`), `d[2..4]` = vendor code (`1=W`, `2=E`, `3=F`) |
| `503` | `LockConnector` | TX | — | Engage Type 2 cable lock |
| `504` | `UnlockConnector` | TX | — | Release Type 2 cable lock |
| `505` | `SetStateReady` | TX | — | Mark connector Operative (`Available`) |
| `507` | `SetStateUnavailable` | TX | — | Mark connector Inoperative (`Unavailable` — blocks sessions) |
| `508` | `SetStateSuspended` | TX | — | Suspend charging (`SuspendedEVSE`) |
| `509` | `ResumeCharging` | TX | — | Resume charging |
| `510` | `GetLockState` | TX | — | Replies with `511 LockState` |
| `511` | `LockState` | RX | 1 B | `0` = Unlocked, `1` = Locked, `2` = Unsupported |
| `701` | `Authorize` | TX | 1 B | `0x01` = Accepted, `0xA5` = NoPermissions (`"COM"` mode) |
| `702` | `UserId` | RX | 8 B | RFID UID (`7` bytes if `d[7] != 0`, else `4` bytes) |
| `703` | `StartTransaction` | RX | 4 B | `meter_start` (`uint32 LE`, Wh) |
| `704` | `StopTransaction` | RX | 5 B | `d[0..3]` = `meter_stop` (`uint32 LE`, Wh), `d[4]` = stop reason |
| `705` | `RemoteStart` | TX | 4–8 B | User ID bytes; follow with `701 Authorize(0x01)` |
| `706` | `RemoteStop` | TX | — | Stop active transaction |
| `708` | `ChargerId` | RX | 4 B | Sent on plug-in in Free Charge + `"COM"` mode |
| `709` | `TriggerStopTransaction` | TX | 1 B | Force stop (`3` = Local, `7` = Remote, `255` = Other) |
| `1101` | `SetPowerLimit` | TX | 3 B | `uint16 LE` Watts (`65535` = unlimited) + `phases` (`1` or `3`) |
| `1105` | **`SetCurrentLimit`** | TX | 3 B | **`uint16 LE` deci-Amps (`amps * 10`; `0` = pause, `60..320` = 6–32 A) + `phases` (`1` or `3`)** |
| `1106` | `SetGlobalCurrentLimit` | TX (bcast) | 2 B | `uint16 LE` deci-Amps across entire charger (`addr=0, bcast=1`) |
| `1107`, `1108` | DLB / Energy Guard heartbeats | RX | — | Periodic internal load-balancing frames (safe to ignore) |

#### Status Codes (`StatusNotification` `d[0]`)

| Value | OCPP State | Car Connected? |
|---:|---|---|
| `0` | `Available` | No |
| `1` | `Preparing` | Yes |
| `2` | `Charging` | Yes (drawing power) |
| `3` | `SuspendedEV` | Yes (car paused / full) |
| `4` | `SuspendedEVSE` | Yes (charger paused at `0 A`) |
| `5` | `Finishing` | Yes |
| `6` | `Reserved` | No |
| `7` | `Unavailable` | No |
| `8` | `Faulted` | — |

#### Error Codes (`StatusNotification` `d[1]`)

`0` `ConnectorLockFailure`, `1` `EVCommunicationError`, `2` `GroundFailure`, `3` `HighTemperature`, `4` `InternalError`, `5` `LocalListConflict`, `6` `NoError`, `7` `OtherError`, `8` `OverCurrentFailure`, `9` `OverVoltage`, `10` `PowerMeterFailure`, `11` `PowerSwitchFailure`, `12` `ReaderFailure`, `13` `ResetFailure`, `14` `UnderVoltage`, `15` `WeakSignal`.

---

## 5. Metering (`904 MeterValuesRequest` → `905..926`)

Send command `904` with a **3-byte measurand bitmask**. PilotBox responds with one 12-byte frame per enabled bit, containing up to three `uint16 LE` values (`v0 = u16(d[0..1])`, `v1 = u16(d[2..3])`, `v2 = u16(d[4..5])`):

| Mask Byte & Bit | RX Cmd | OCPP Measurand | Decoding |
|---|---:|---|---|
| Byte 0, `0x02` | `906` | `Current.Import` | `v0/10.0`, `v1/10.0`, `v2/10.0` → L1, L2, L3 **Amps** |
| Byte 0, `0x04` | `907` | `Current.Offered` | `v0/10.0` → Offered **Amps** |
| Byte 0, `0x10` | `909` | `Energy.Active.Import.Register` | `v0 + (v1 << 16) + (v2 << 32)` → 48-bit **Total Wh** (MID meter) |
| Byte 1, `0x08` | `916` | `Frequency` | `v0/10.0` → **Hz** |
| Byte 1, `0x20` | `918` | `Power.Active.Import` | `v0` → Active Power (**W**) |
| Byte 1, `0x80` | `920` | `Power.Offered` | `v0` → Offered Power (**W**) |
| Byte 2, `0x10` | `925` | `Temperature` | `(v0 - 27315) / 100.0` → **°C** |
| Byte 2, `0x20` | `926` | `Voltage` | `v0/10.0`, `v1/10.0`, `v2/10.0` → L1, L2, L3 **Volts** |

**Recommended production bitmask:** **`0x16, 0xA0, 0x30`** (Current Import, Current Offered, Total Energy Wh, Active Power W, Offered Power W, Temperature °C, Voltage L1–L3).

---

## 6. Fail-Safe `"PB"` Mode vs `"COM"` Mode

- **`"PB"` Mode (`cmd 307 = 0x00`, recommended):** PilotBox authorizes sessions locally on plug-in. Even in `"PB"` mode, **`SetCurrentLimit(conn, 0, phases)`** + `SetStateSuspended` immediately transitions the connector to **`SuspendedEVSE` (`0.0 A`, `0 W`)** without unlocking the cable, and **`SetCurrentLimit(conn, 60..320, phases)`** + `ResumeCharging` resumes charging instantaneously. If the ESP32 or Wi-Fi ever goes down, the charger continues working as a dumb wallbox.
- **`"COM"` Mode (`cmd 307 = 0x01`):** PilotBox waits for explicit `701 Authorize(0x01)` from the bridge before closing the contactor. Useful for RFID access control, but charging will not start if the ESP32 is offline.

---

## 7. Verified Wire-Level Test Vectors

Reproduce and validate all 19 vectors locally with `python3 tools/enelion_proto.py vectors`:

| Command | Exact I²C TX Hex Bytes |
|---|---|
| `StartSystem` (broadcast) | `10 00 65 22` |
| `WhoIsTheMaster` (broadcast) | `10 00 69 B1` |
| `GetStatus` (Conn 1) | `00 11 F5 B7` |
| `GetStatus` (Conn 2) | `00 21 F5 3A` |
| `GetSerialNumber` (Conn 1) | `00 10 6C 5A` |
| `CheckVersion` (Conn 1) | `00 10 67 77` |
| `AuthorizationMethod` (Conn 1, `"PB"`) | `00 11 33 56 00` |
| `AuthorizationMethod` (Conn 1, `"COM"`) | `00 11 33 38 01` |
| `MeterValuesRequest` (Conn 1, `[16 A0 30]`) | `00 13 88 6D 16 A0 30` |
| `MeterValuesRequest` (Conn 2, `[16 A0 30]`) | `00 23 88 59 16 A0 30` |
| `SetCurrentLimit` (Conn 1, `0.0 A`, 3-ph → Pause) | `00 14 51 98 00 00 03` |
| `SetCurrentLimit` (Conn 1, `6.0 A`, 3-ph) | `00 14 51 C5 3C 00 03` |
| `SetCurrentLimit` (Conn 1, `16.0 A`, 3-ph) | `00 14 51 CD A0 00 03` |
| `SetCurrentLimit` (Conn 2, `16.0 A`, 3-ph) | `00 24 51 F4 A0 00 03` |
| `SetPowerLimit` (Conn 1, `65535 W`, 3-ph) | `00 14 4D E1 FF FF 03` |
| `SetStateSuspended` (Conn 1) | `00 11 FC 84` |
| `ResumeCharging` (Conn 1) | `00 11 FD 10` |
| `SetStateUnavailable` (Conn 1) | `00 11 FB C7` |
| `SetStateReady` (Conn 1) | `00 11 F9 23` |
