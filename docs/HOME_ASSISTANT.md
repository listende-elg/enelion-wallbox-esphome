# Home Assistant Integration Guide

The `enelion_bridge` ESPHome component exposes full telemetry and local control for both sockets directly to Home Assistant over the native ESPHome API (TCP port `6053`) with zero cloud dependencies.

---

## 1. Adding the Device to Home Assistant

1. Flash [`esphome/enelion-wallbox.yaml`](../esphome/enelion-wallbox.yaml) onto your ESP32-S3 and connect it to the Master PilotBox (`PBX2.5R3`).
2. Open Home Assistant → **Settings → Devices & Services**.
3. Home Assistant automatically discovers **Enelion Wallbox Duo** via mDNS (`enelion-wallbox.local:6053`). Click **Configure** → **Submit**.

---

## 2. Entities Created Per Connector (`1` & `2`)

### Sensors & Binary Sensors

| Entity Name | Type | Unit / Values | Notes |
|---|---|---|---|
| `Connector N Status` | Text Sensor | `Available`, `Preparing`, `Charging`, `SuspendedEV`, `SuspendedEVSE`, `Finishing`, `Reserved`, `Unavailable`, `Faulted` | Updated every 10 s + immediately after control writes |
| `Connector N Error` | Text Sensor | `NoError`, or OCPP error + vendor code | e.g., `OverCurrentFailure (E01/02)` |
| `Connector N Lock State` | Text Sensor | `Unlocked`, `Locked`, `Unsupported` | Type 2 cable lock feedback |
| `Connector N Serial` | Text Sensor | 8-char hex | PilotBox hardware serial |
| `Connector N Firmware` | Text Sensor | e.g. `4.4.0` | PilotBox STM32 firmware version |
| `Connector N Car Connected` | Binary Sensor | `ON` / `OFF` | True for states `1..5` (`Preparing` through `Finishing`) |
| `Connector N Charging` | Binary Sensor | `ON` / `OFF` | True when state is `Charging` (`2`) |
| `Connector N Total Energy` | Sensor | `kWh` (`total_increasing`) | **Exact MID meter register (Wh precision) — Energy Dashboard ready** |
| `Connector N Power` | Sensor | `W` | Instantaneous active power draw |
| `Connector N Power Offered` | Sensor | `W` | Power currently offered to EV |
| `Connector N Current Offered` | Sensor | `A` | Pilot PWM current offered (`0.0 A` when paused) |
| `Connector N Current L1/L2/L3` | Sensor (×3) | `A` | Per-phase import current |
| `Connector N Voltage L1/L2/L3` | Sensor (×3) | `V` | Per-phase RMS voltage |
| `Connector N Temperature` | Sensor | `°C` | Internal PilotBox PCB temperature |

### Controls

| Entity Name | Type | Range / Options | Effect |
|---|---|---|---|
| `Connector N Charging Enabled` | Switch | `ON` / `OFF` | `OFF` sends `SetCurrentLimit(0)` + `SetStateSuspended` → pauses cleanly in `SuspendedEVSE` without unlocking cable; `ON` restores limit + `ResumeCharging` |
| `Connector N Available` | Switch | `ON` / `OFF` | Marks connector Operative (`Available`) or Inoperative (`Unavailable`) |
| `Connector N Current Limit` | Number | `6..32 A` (step `1 A`) | Dynamic current throttling (ideal for solar surplus or shared fuse limits) |
| `Connector N Phases` | Select | `1 Phase`, `3 Phases` | Switches offered phase count |
| `Connector N Lock Mode` | Select | `Automatic`, `Always Open`, `Always Closed` | Controls Type 2 cable lock behavior |
| `Connector N Unlock Cable` | Button | Press | Sends `UnlockConnector` (`cmd 504`) |
| `Connector N Soft Reset` | Button | Press | Soft-reboots that PilotBox (`cmd 301`) |
| `Poll Chargers Now` | Button | Press | Forces immediate status, version, serial, lock & meter poll |

---

## 3. Home Assistant Energy Dashboard

Both `Connector 1 Total Energy` and `Connector 2 Total Energy` use:
- `device_class: energy`
- `state_class: total_increasing`
- `unit_of_measurement: kWh` (3 decimal places = 1 Wh resolution)

Add them directly under **Settings → Dashboards → Energy → Individual devices** to track per-socket EV electricity consumption and cost automatically.

---

## 4. Automation Examples

### Dynamic Price / Night-Window Scheduling

Because the PilotBox stays in fail-safe **`"PB"` mode**, pausing and resuming charging on cheap electricity hours is a simple switch toggle:

```yaml
automation:
  - alias: "EV Charger - Pause Connector 1 during peak prices"
    trigger:
      - platform: numeric_state
        entity_id: sensor.electricity_price
        above: 1.50
    condition:
      - condition: state
        entity_id: binary_sensor.enelion_wallbox_duo_connector_1_car_connected
        state: "on"
    action:
      - service: switch.turn_off
        target:
          entity_id: switch.enelion_wallbox_duo_connector_1_charging_enabled

  - alias: "EV Charger - Resume Connector 1 in cheap window"
    trigger:
      - platform: numeric_state
        entity_id: sensor.electricity_price
        below: 1.00
    action:
      - service: switch.turn_on
        target:
          entity_id: switch.enelion_wallbox_duo_connector_1_charging_enabled
```

### Fail-Safe Tip: Re-enable Idle Sockets

If you pause a connector before unplugging, add a short automation to turn `Charging Enabled` back `ON` whenever `Connector N Status` returns to `Available`, so the next plug-in always starts ready by default.

---

## 5. Built-In Web Server & REST API

ESPHome `web_server` runs on port `80` (`http://enelion-wallbox.local`) for standalone diagnostics and scripting. On ESPHome `2026.x` (web_server v3), REST paths use URL-encoded entity names, e.g.:

```bash
# Read Connector 1 status
curl "http://enelion-wallbox.local/text_sensor/Connector%201%20Status"

# Pause Connector 1 (0 A / SuspendedEVSE)
curl -X POST "http://enelion-wallbox.local/switch/Connector%201%20Charging%20Enabled/turn_off"

# Set Connector 1 current limit to 10 A
curl -X POST "http://enelion-wallbox.local/number/Connector%201%20Current%20Limit/set?value=10"
```
