# Enelion Wallbox ESP32-S3 Replacement (ESPHome)

**Drop-in, local-only ESP32-S3 + ESPHome replacement for a bricked or locked-out Enelion Bridge 2.5 (`COM V2.5` / `ME-UN-COM-2.5R`) communications module** — reverse-engineered directly from Enelion's `Bridge2.5_v_3.1.9` firmware and verified live on an **Enelion Wallbox Duo Power** (`PBX2.5R3`).

Control **both Type 2 sockets**, pause/resume charging on dynamic electricity prices (`SuspendedEVSE` / `0 A`), adjust current limits (`6–32 A`) and phases (`1` / `3`), read **both MID energy meters** (Wh precision, per-phase voltages & currents), and keep **100% fail-safe charging** if Wi-Fi or Home Assistant ever goes offline.

> **⚠️ ELECTRICAL SAFETY WARNING — 230 V / 400 V AC MAINS INSIDE ENCLOSURE**
> Opening an EV charger exposes lethal three-phase mains voltage. **Always isolate the upstream circuit breaker and RCD and verify 0 V with a meter** before opening the cover or touching any board. Never connect `+12 V` (PBX Pin 10) directly to an ESP32 — always use a regulated `12 V → 5 V` buck converter. Proceed entirely at your own risk.

---

## Why This Exists

Enelion chargers split responsibility into two layers:
1. **PilotBox (`PBX2.5R3`)** — STM32-based charging controller PCB per socket (handles IEC 61851 pilot PWM, contactor, cable lock, OLED/RFID, RS-485 MID meter, and internal CAN load balancing between sockets).
2. **Bridge 2.5 (`COM V2.5`)** — An 8devices Lima (QCA4531/9531 OpenWrt) add-on board snapped onto the Master PilotBox providing Wi-Fi, web UI, and OCPP.

When the Bridge 2.5 bricks or gets locked out (SSH cert-only, dead UI, factory reset button unresponsive), the wallbox still charges locally — but you lose all metering, scheduling, and Home Assistant integration.

### The Key Breakthrough

The Bridge 2.5 does **not** speak CAN or RS-485 directly. It communicates with the Master PilotBox over a **3.3 V I²C bus (`0x10`, 100 kHz) + 1 active-HIGH `DIR/IRQ` pin**. The Master PilotBox transparently bridges I²C ↔ internal CAN to Socket 2 (`addr = 2`), so **a single $8 ESP32-S3 wired to 5 pins on the Master PilotBox controls and meters BOTH sockets.**

![Wiring Schematic](docs/images/wiring-schematic.svg)

---

## Features

| Capability | Details |
|---|---|
| **Dual-socket control via 1 ESP32** | Controls & meters Connector 1 (`addr=1`) and Connector 2 (`addr=2`) over a single I²C link |
| **MID Energy Metering** | Exact Wh total register (`total_increasing` kWh for Home Assistant Energy Dashboard) |
| **Per-Phase Telemetry** | Active power (W), offered power (W), offered current (A), L1/L2/L3 currents (A) & voltages (V), internal temperature (°C) |
| **Instant Pause & Current Control** | Toggle charging ON/OFF (`SetCurrentLimit(0)` → `SuspendedEVSE` without unlocking cable), `6–32 A` slider, `1 Phase` / `3 Phases` selector |
| **Fail-Safe by Default (`"PB"` mode)** | PilotBox stays in local authorization mode — if Wi-Fi, HA, or ESP32 is offline, plugging in a car still charges normally |
| **Cable Lock & Maintenance** | Lock state sensor, Lock Mode selector (`Automatic` / `Always Open` / `Always Closed`), Unlock Cable button, Soft Reset button |
| **Native Home Assistant & OTA** | Native ESPHome API (port `6053`), built-in HTTP web server, Wi-Fi OTA updates so you never have to reopen the enclosure |
| **No-Solder Build Possible** | Standard male-to-female DuPont jumper wires plug straight into the `PBX2.5R3` 2×5 female socket |

---

## Bill of Materials

- **1× ESP32-S3 Dev Board** (tested on **ESP32-S3-N16R8** with external 2.4 GHz SMA antenna — recommended inside a metal/outdoor enclosure)
- **1× 12 V → 5 V DC-DC Buck Converter** (e.g. `MP1584`, `Pololu D24V10F5`, or a salvaged 12 V car USB charger PCB such as an `AX3015` module)
- **5× DuPont Jumper Wires** (male-to-female for `PBX2.5R3` female socket → ESP32-S3 male pins)
- **1× Short USB-A → USB-C cable** (if powering the ESP32-S3 via a USB buck module)
- **Multimeter** (mandatory to verify `+12 V` / `GND` polarity before powering on!)

---

## Quick Start

### 1. Prepare and Flash Firmware (USB)

```bash
cd esphome
cp secrets.yaml.example secrets.yaml
# Edit secrets.yaml with your Wi-Fi SSID(s) and password

esphome run enelion-wallbox.yaml
```

*(If your wallbox is single-socket, remove the `connector_2:` block in [`esphome/enelion-wallbox.yaml`](esphome/enelion-wallbox.yaml).)*

### 2. Wire to the Master PilotBox (`PBX2.5R3`)

> **⚠️ Watch the Mirrored Header!** The black `COM V2.5` silkscreen numbers are mirrored left-to-right relative to the green `PBX2.5R3` female socket. Always wire by **green `PBX2.5R3` position** — see [docs/HARDWARE.md](docs/HARDWARE.md).

| Green `PBX2.5R3` Pin | Signal | ESP32-S3-N16R8 Pin |
|---|---|---|
| **Pin 5** (row 3, left) | `I²C SDA` (3.3 V, 2.0 kΩ pull-up onboard) | **`GPIO 4`** |
| **Pin 6** (row 3, right) | `I²C SCL` (3.3 V, 2.0 kΩ pull-up onboard) | **`GPIO 5`** |
| **Pin 7** (row 4, left) | `DIR / IRQ` (3.3 V, active HIGH) | **`GPIO 6`** |
| **Pin 9** (row 5, left) | `GND` | **`GND`** (shared with buck GND) |
| **Pin 10** (row 5, right) | `+12 V DC` | **12 V → 5 V Buck IN** → ESP32 `5V` / USB-C |

![Mirrored 2x5 Header Pinout](docs/images/pbx-header-pinout.svg)

### 3. Power On & Add to Home Assistant

1. Double-check `5.0 V` output on the buck converter **before** plugging in the ESP32-S3.
2. Restore mains power to the charger. Within ~3 seconds, ESPHome logs will show:
   - I²C scan ACK at **`0x10`**
   - `Connector 1 declared itself as Master PilotBox`
   - Firmware version (`4.4.0`), serial numbers, connector status, and live MID energy totals for both connectors.
3. In Home Assistant, go to **Settings → Devices & Services → ESPHome** and click **Configure** on the auto-discovered **Enelion Wallbox Duo**.
4. Future firmware updates happen wirelessly via **Wi-Fi OTA** (`esphome run enelion-wallbox.yaml --device enelion-wallbox.local`).

---

## Documentation Suite

| Document | Contents |
|---|---|
| **[docs/HARDWARE.md](docs/HARDWARE.md)** | Full wiring guide, COM V2.5 vs PBX2.5R3 mirrored pinout trap, bench continuity tracing, 12 V → 5 V buck power options, Wi-Fi antenna & troubleshooting |
| **[docs/PROTOCOL.md](docs/PROTOCOL.md)** | Complete reverse-engineered I²C + CAN bridge protocol spec, custom 256-byte CRC-8 table, every command/status/meter register, and 19 verified wire-level test vectors |
| **[docs/REVERSE_ENGINEERING.md](docs/REVERSE_ENGINEERING.md)** | How the protocol and pinout were recovered from `Bridge2.5_v_3.1.9` and verified on live hardware |
| **[docs/HOME_ASSISTANT.md](docs/HOME_ASSISTANT.md)** | Complete entity list, Energy Dashboard setup, fail-safe smart-charging control patterns, and ESPHome REST API notes |
| **[tools/enelion_proto.py](tools/enelion_proto.py)** | Standalone Python CLI to encode/decode frames and verify all 19 CRC-8 wire test vectors |

---

## Repository Structure

```text
├── README.md
├── LICENSE
├── docs/
│   ├── HARDWARE.md
│   ├── PROTOCOL.md
│   ├── REVERSE_ENGINEERING.md
│   ├── HOME_ASSISTANT.md
│   └── images/
│       ├── wiring-schematic.svg
│       ├── pbx-header-pinout.svg
│       └── protocol-frame.svg
├── esphome/
│   ├── enelion-wallbox.yaml
│   ├── secrets.yaml.example
│   └── components/
│       └── enelion_bridge/
│           ├── __init__.py
│           ├── enelion_bridge.h
│           └── enelion_bridge.cpp
└── tools/
    └── enelion_proto.py
```

---

## Tested Hardware

- **Charger:** Enelion Wallbox Duo Power (dual 3-phase Type 2 sockets, dual MID meters)
- **PilotBox PCB:** `PBX2.5R3`, PilotBox firmware `4.4.0`
- **Replaced Module:** Enelion `COM V2.5` (`100-001-500-002`, 8devices Lima QCA4531/9531)
- **Replacement Board:** ESP32-S3-N16R8 DevKit with external 2.4 GHz SMA antenna
- **ESPHome:** `2026.x` (ESP-IDF framework)

---

## License & Disclaimer

Released under the [MIT License](LICENSE). This project is an independent reverse-engineering effort and is not affiliated with or endorsed by Enelion sp. z o.o. Modifying mains-powered EV charging equipment carries serious electrical risk and may void manufacturer warranties.
