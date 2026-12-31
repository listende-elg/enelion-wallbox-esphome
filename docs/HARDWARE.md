# Hardware & Wiring Guide

This document covers physical disassembly, verifying the `PBX2.5R3` 2×5 connector pinout, power-supply engineering, and installing the ESP32-S3 cleanly inside an Enelion Wallbox Duo Power.

> **⚠️ SAFETY FIRST:** Isolate the charger at the main breaker/RCD and confirm **0 V AC** across L1/L2/L3/N before opening the enclosure. Perform all continuity checks on the **removed, unpowered `COM V2.5` board** on your desk first.

---

## 1. Internal Architecture

Inside the Enelion Wallbox Duo Power enclosure:
- Two green **PilotBox (`PBX2.5R3`)** controller PCBs (one per socket) are daisy-chained internally over **CAN (`CAN H`, `CAN L`, `GND`)**.
- **Only one** PilotBox (the **Master**, Connector 1) originally carries the black **Bridge 2.5 (`COM V2.5`, `100-001-500-002`)** communications daughterboard plugged into its 2×5 female socket header.
- You only need **one ESP32-S3** connected to that single 2×5 header on the Master PilotBox. The Master PilotBox transparently forwards I²C commands addressed to `addr = 2` over the internal CAN bus to Socket 2 and relays responses back to the ESP32-S3.

---

## 2. The #1 Trap: Mirrored 2×5 Header Numbering

Because the black `COM V2.5` board's 2×5 male pin header sits on its **underside**, when you unplug it and flip it over to inspect the silkscreen, **every odd/even column swaps left-to-right** compared to looking straight down at the green `PBX2.5R3` female socket:

![COM V2.5 vs PBX2.5R3 Mirrored 2x5 Pinout](images/pbx-header-pinout.svg)

| Green `PBX2.5R3` Female Socket (Top View) | Mating Black `COM V2.5` Silkscreen Pin | Signal | Measured Property |
|---|---|---|---|
| **PBX Pin 1** (row 1, left) | `COM Pin 2` | Unused (NC) | — |
| **PBX Pin 2** (row 1, right) | `COM Pin 1` | Unused (NC) | — |
| **PBX Pin 3** (row 2, left) | `COM Pin 4` | Unused (NC) | — |
| **PBX Pin 4** (row 2, right) | `COM Pin 3` | Unused (NC) | — |
| **PBX Pin 5** (row 3, left) | `COM Pin 6` | **`I²C SDA`** | `2.0 kΩ` pull-up to `3.3 V` onboard `PBX2.5R3` |
| **PBX Pin 6** (row 3, right) | `COM Pin 5` | **`I²C SCL`** | `2.0 kΩ` pull-up to `3.3 V` onboard `PBX2.5R3` |
| **PBX Pin 7** (row 4, left) | `COM Pin 8` | **`DIR / IRQ`** | Continuity to 8devices Lima **Pin 47 (`GPIO14`)** |
| **PBX Pin 8** (row 4, right) | `COM Pin 7` | Unused (NC) | — |
| **PBX Pin 9** (row 5, left) | `COM Pin 10` | **`GND`** | Continuity to RJ45 shield & Lima GND pins |
| **PBX Pin 10** (row 5, right) | `COM Pin 9` | **`+12 V DC`** | Feeds `COM V2.5` buck converter (`D2`/`L3`/`U3`) |

> **Orientation reference on `PBX2.5R3`:** Look straight down at the 2×5 female socket with the `+3V3 ON` capacitor/label toward the **top** of the header. Row 5 (Pins 9 & 10) is the bottom row.

### Verifying Your Own Revision on the Bench

Other PilotBox revisions (e.g., `PBX2.5R2` or single-socket Stilo/Wallbox variants) should match, but **always verify with a multimeter** before applying power:
1. On the removed, unpowered `COM V2.5` board, probe continuity from the RJ45 metal shield (or Lima GND pins `8, 12, 23, 26, 27, 29, 42–44, 46, 53–54`) → confirms **`GND`**.
2. Probe continuity from **8devices Lima Pin 47 (`GPIO14`)** → confirms **`DIR / IRQ`**.
3. On the unpowered `PBX2.5R3`, measure resistance from Pins 5 & 6 to the nearby `3.3 V` test pad → both measure **`~2.0 kΩ`** (confirming the onboard I²C pull-ups).
4. Briefly power the charger with the `COM V2.5` removed and measure DC voltage between `PBX Pin 9` and `PBX Pin 10` → confirms **`+12.0 V DC`** (black probe on Pin 9, red probe on Pin 10).

---

## 3. Complete Wiring Table (ESP32-S3-N16R8)

![Full Wiring Schematic](images/wiring-schematic.svg)

| Signal | Green `PBX2.5R3` Pin | Wire Color (Recommended) | Destination | Notes |
|---|---|---|---|---|
| **I²C SDA** | `Pin 5` | Green | `ESP32 GPIO 4` | 3.3 V open-drain; no external pull-ups needed |
| **I²C SCL** | `Pin 6` | Blue | `ESP32 GPIO 5` | 3.3 V open-drain; no external pull-ups needed |
| **DIR / IRQ** | `Pin 7` | Purple | `ESP32 GPIO 6` | 3.3 V digital input (`pulldown: true` in ESPHome) |
| **GND** | `Pin 9` | Black | `ESP32 GND` + Buck `GND IN` | Common ground reference is mandatory |
| **+12 V DC** | `Pin 10` | Red | **12 V → 5 V Buck `+IN`** | Buck `5 V OUT` → ESP32 `USB-C` or `5V` pin |

### Why GPIO 4, 5, 6?

On the ESP32-S3, `GPIO 0`, `GPIO 3`, `GPIO 45`, and `GPIO 46` are strapping pins, and `GPIO 19`/`20` are USB Serial/JTAG. `GPIO 4`, `GPIO 5`, and `GPIO 6` sit contiguously on the left header of standard ESP32-S3-DevKitC-1 / N16R8 boards and have zero boot-strapping side effects.

### Swapping SDA and SCL Safely

If an I²C scan at 100 kHz does not detect `0x10`, simply swap `GPIO 4` and `GPIO 5` (either physically or in YAML). Both lines are 3.3 V open-drain with 2 kΩ pull-ups, so reversing SDA/SCL cannot damage either board.

---

## 4. Powering the ESP32-S3

### Why Not Tap the PilotBox 3.3 V Rail?

While `PBX2.5R3` has an internal 3.3 V regulator powering the STM32 PilotBox MCU, an ESP32-S3 draws **300–500 mA TX bursts** during Wi-Fi calibration and transmissions. Loading the PilotBox's MCU rail risks brownouts on the safety-critical charging controller. Always draw power from the dedicated **`+12 V` comms supply (`PBX Pin 10`)** — the exact rail Enelion's own `COM V2.5` buck regulator uses.

### Buck Converter Options

1. **Off-the-shelf 12 V → 5 V Buck Module:** Any fixed-5 V synchronous buck rated ≥ 1 A (e.g., Pololu `D24V10F5`, `MP1584EN` fixed-5 V, or `LM2596` pre-adjusted to 5.0 V).
2. **Salvaged 12 V Car USB Adapter (No-Regulator-Tuning Build):** A standard 12 V→5 V car USB charger PCB (e.g., `AX3015`-based board) already contains reverse-polarity protection, filtering, and a clean 5 V USB-A output port:
   - Remove/desolder the tip spring (`B+` = `+12 V IN`) and side ground springs (`GND IN`).
   - Connect `PBX Pin 10 (+12 V)` → `B+` and `PBX Pin 9 (GND)` → ground pad.
   - Plug a short USB-A → USB-C cable into the ESP32-S3's USB-C port, and wrap the buck PCB completely in heat-shrink tubing or Kapton/electrical tape so no exposed pads can touch the aluminum chassis.

> **Always measure the buck output with a multimeter (confirm `4.95–5.15 V DC`) BEFORE connecting the ESP32-S3.**

---

## 5. Mechanical Installation & RF Tips

- **Insulation:** Wrap both the buck converter and the ESP32-S3 board in non-conductive sleeves/heat-shrink or mount them in a small plastic enclosure/double-sided foam tape well clear of the 400 V AC terminal blocks and contactors.
- **No-Solder Harness Strain Relief:** Male DuPont pins fit snugly into the `PBX2.5R3` 2×5 female socket; bundle all 5 wires together with a small zip-tie or tape loop so vibration cannot back a single pin out.
- **Wi-Fi Signal:** The Wallbox Duo aluminum housing attenuates 2.4 GHz significantly. An ESP32-S3 board with an **external IPEX/SMA 2.4 GHz antenna** placed near the non-metallic front/top fascia achieves `-44` to `-50 dBm` RSSI reliably through the closed enclosure.
- **Front-Panel Display Ribbon Cables:** When closing the aluminum cover, check that the ribbon cables to the front OLED/RFID modules remain firmly seated — a loose display ribbon on one socket can interfere with front-panel status/detection on that connector.

---

## 6. Troubleshooting Hardware Bring-Up

| Symptom | Likely Cause | Fix |
|---|---|---|
| `Found no i2c devices` on scan | SDA/SCL swapped, missing common GND, or wrong pins | Verify `PBX Pin 9 → ESP32 GND`, then swap `GPIO 4` / `GPIO 5` |
| I²C scan finds `0x10`, TX logs OK, **zero RX frames** | `DIR / IRQ` wire on wrong pin (e.g. `PBX Pin 8` instead of `Pin 7`) | Move purple wire to **green `PBX Pin 7`** (row 4, left) |
| ESP32 reboots continuously | Insufficient 5 V supply or brownout on Wi-Fi TX | Verify buck delivers ≥ 1 A @ 5.0 V; shorten power leads |
| Only Connector 1 replies; Connector 2 silent | Internal CAN cable disconnected or single-socket unit | Check internal CAN harness between PilotBoxes; remove `connector_2:` if single-socket |
| Weak Wi-Fi / disconnects once cover is closed | Internal PCB antenna shielded by aluminum housing | Use external SMA antenna positioned near plastic trim/front fascia |
