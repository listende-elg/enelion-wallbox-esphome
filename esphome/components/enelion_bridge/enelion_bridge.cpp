#include "enelion_bridge.h"
#include "esphome/core/log.h"
#include <cstdio>

namespace esphome {
namespace enelion_bridge {

static const char *const TAG = "enelion_bridge";

// Exact Enelion Bridge 2.5 v3.1.9 CRC-8 lookup table (from modules/i2c/crc.py)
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
    0xF6, 0xD4, 0x9D, 0xA6, 0x2C, 0xE9, 0x09, 0x90, 0xB0, 0xA5, 0x39, 0x26, 0x80, 0x5C, 0xBE, 0xF9,
};

static const char *const STATE_NAMES[] = {
    "Available",     // 0
    "Preparing",     // 1
    "Charging",      // 2
    "SuspendedEV",   // 3
    "SuspendedEVSE", // 4
    "Finishing",     // 5
    "Reserved",      // 6
    "Unavailable",   // 7
    "Faulted",       // 8
};

static const char *const ERROR_NAMES[] = {
    "ConnectorLockFailure", // 0
    "EVCommunicationError", // 1
    "GroundFailure",        // 2
    "HighTemperature",      // 3
    "InternalError",        // 4
    "LocalListConflict",    // 5
    "NoError",              // 6
    "OtherError",           // 7
    "OverCurrentFailure",   // 8
    "OverVoltage",          // 9
    "PowerMeterFailure",    // 10
    "PowerSwitchFailure",   // 11
    "ReaderFailure",        // 12
    "ResetFailure",         // 13
    "UnderVoltage",         // 14
    "WeakSignal",           // 15
};

static const char *const LOCK_STATE_NAMES[] = {
    "Unlocked",    // 0
    "Locked",      // 1
    "Unsupported", // 2
};

// Entity callbacks
void EnelionChargingSwitch::write_state(bool state) {
  if (parent_) parent_->set_charging_enabled(conn_id_, state);
  publish_state(state);
}

void EnelionAvailabilitySwitch::write_state(bool state) {
  if (parent_) parent_->set_availability(conn_id_, state);
  publish_state(state);
}

void EnelionCurrentNumber::control(float value) {
  if (parent_) parent_->set_current_limit(conn_id_, static_cast<uint16_t>(value));
  publish_state(value);
}

void EnelionLockModeSelect::control(const std::string &value) {
  uint8_t mode = 0;
  if (value == "Always Open") mode = 1;
  else if (value == "Always Closed") mode = 2;
  if (parent_) parent_->set_lock_mode(conn_id_, mode);
  publish_state(value);
}

void EnelionPhasesSelect::control(const std::string &value) {
  uint8_t ph = (value == "1 Phase") ? 1 : 3;
  if (parent_) parent_->set_phases(conn_id_, ph);
  publish_state(value);
}

void EnelionActionButton::press_action() {
  if (!parent_) return;
  if (action_ == 1) parent_->soft_reset(conn_id_);
  else if (action_ == 2) parent_->unlock_connector(conn_id_);
  else if (action_ == 3) parent_->poll_all_now();
}

// Core EnelionBridge
uint8_t EnelionBridge::crc8_(const uint8_t *frame, uint8_t total_len) {
  uint8_t crc = 0;
  for (uint8_t i = 0; i < total_len; i++) {
    if (i == 3) continue;
    crc = ENELION_CRC8_TABLE[crc ^ frame[i]];
  }
  return crc;
}

void EnelionBridge::setup() {
  if (dir_pin_ != nullptr) {
    dir_pin_->setup();
  }
  boot_ms_ = millis();

  // Publish initial defaults to HA controls
  for (uint8_t id = 1; id <= 2; id++) {
    auto &c = conn_(id);
    if (!c.configured) continue;
    if (c.charging_switch) c.charging_switch->publish_state(c.charging_enabled);
    if (c.available_switch) c.available_switch->publish_state(c.available);
    if (c.current_limit) c.current_limit->publish_state(c.current_limit_a);
    if (c.lock_mode) c.lock_mode->publish_state("Automatic");
    if (c.phases) c.phases->publish_state("3 Phases");
  }
}

void EnelionBridge::dump_config() {
  ESP_LOGCONFIG(TAG, "Enelion Bridge I2C:");
  LOG_I2C_DEVICE(this);
  LOG_PIN("  DIR/IRQ Pin: ", dir_pin_);
  LOG_UPDATE_INTERVAL(this);
}

void EnelionBridge::loop() {
  // Wait 2s after boot before initial handshake (matching Enelion i2cMiddleware)
  if (!boot_init_done_ && (millis() - boot_ms_ >= 2000)) {
    boot_init_done_ = true;
    ESP_LOGI(TAG, "Starting PilotBox I2C handshake...");
    enqueue_frame_(0, 105, nullptr, 0, true);  // WhoIsTheMaster broadcast
    for (uint8_t id = 1; id <= 2; id++) {
      if (conn_(id).configured) init_connector_(id);
    }
  }

  drain_rx_();
  send_next_tx_();
}

void EnelionBridge::update() {
  if (!boot_init_done_) return;
  poll_cycle_++;

  for (uint8_t id = 1; id <= 2; id++) {
    auto &c = conn_(id);
    if (!c.configured) continue;
    request_meter_values_(id);
    enqueue_frame_(id, 501, nullptr, 0);  // GetStatus every cycle (10s)
  }
}

void EnelionBridge::poll_all_now() {
  ESP_LOGI(TAG, "Manual poll triggered");
  enqueue_frame_(0, 105, nullptr, 0, true);  // WhoIsTheMaster
  for (uint8_t id = 1; id <= 2; id++) {
    if (!conn_(id).configured) continue;
    enqueue_frame_(id, 501, nullptr, 0);  // GetStatus
    enqueue_frame_(id, 108, nullptr, 0);  // GetSerialNumber
    enqueue_frame_(id, 103, nullptr, 0);  // CheckVersion
    enqueue_frame_(id, 510, nullptr, 0);  // GetLockState
    request_meter_values_(id);
  }
}

void EnelionBridge::init_connector_(uint8_t conn_id) {
  // Keep PilotBox in local/fail-safe authorization mode ("PB" = 0x00)
  uint8_t auth_pb = 0x00;
  enqueue_frame_(conn_id, 307, &auth_pb, 1);  // AuthorizationMethod = PB
  enqueue_frame_(conn_id, 501, nullptr, 0);   // GetStatus
  enqueue_frame_(conn_id, 108, nullptr, 0);   // GetSerialNumber
  enqueue_frame_(conn_id, 103, nullptr, 0);   // CheckVersion
  enqueue_frame_(conn_id, 510, nullptr, 0);   // GetLockState
  request_meter_values_(conn_id);
}

void EnelionBridge::request_meter_values_(uint8_t conn_id) {
  // Bitmask for: Current.Import(1), Current.Offered(2), Energy.Active.Import.Register(4),
  // Power.Active.Import(13), Power.Offered(15), Temperature(20), Voltage(21)
  static const uint8_t MASK[3] = {0x16, 0xA0, 0x30};
  enqueue_frame_(conn_id, 904, MASK, 3);
}

void EnelionBridge::enqueue_frame_(uint8_t addr, uint16_t cmd, const uint8_t *payload, uint8_t payload_len, bool broadcast) {
  if (payload_len > 8) return;
  if (tx_queue_.size() >= 64) {
    ESP_LOGW(TAG, "TX queue full, dropping oldest frame");
    tx_queue_.pop_front();
  }
  TxFrame f{};
  f.data[0] = (broadcast ? 0x10 : 0x00) | ((addr >> 4) & 0x0F);
  f.data[1] = static_cast<uint8_t>(((addr & 0x0F) << 4) | ((cmd >> 8) & 0x0F));
  f.data[2] = static_cast<uint8_t>(cmd & 0xFF);
  f.data[3] = 0;
  for (uint8_t i = 0; i < payload_len; i++) {
    f.data[4 + i] = payload[i];
  }
  f.len = 4 + payload_len;
  f.data[3] = crc8_(f.data, f.len);
  tx_queue_.push_back(f);
}

void EnelionBridge::send_next_tx_() {
  if (tx_queue_.empty()) return;
  if (millis() - last_tx_ms_ < 60) return;  // pace I2C/CAN frames

  TxFrame f = tx_queue_.front();
  tx_queue_.pop_front();
  last_tx_ms_ = millis();

  auto err = this->write(f.data, f.len);
  uint8_t addr = ((f.data[0] & 0x0F) << 4) | ((f.data[1] & 0xF0) >> 4);
  uint16_t cmd = ((f.data[1] & 0x0F) << 8) | f.data[2];
  if (err != i2c::ERROR_OK) {
    ESP_LOGW(TAG, "I2C TX failed (err=%d) addr=%u cmd=%u len=%u", (int) err, addr, cmd, f.len);
  } else {
    ESP_LOGD(TAG, "I2C TX OK addr=%u cmd=%u len=%u [%02X %02X %02X %02X ...]",
             addr, cmd, f.len, f.data[0], f.data[1], f.data[2], f.data[3]);
  }
}

void EnelionBridge::drain_rx_() {
  if (dir_pin_ == nullptr) return;
  // Drain up to 4 queued frames per loop tick (~12ms max) to avoid ESPHome >50ms loop warnings
  for (int i = 0; i < 4; i++) {
    if (!dir_pin_->digital_read()) break;
    uint8_t rx[12] = {0};
    auto err = this->read_register(0xE0, rx, 12);
    if (err != i2c::ERROR_OK) {
      ESP_LOGW(TAG, "I2C RX failed (err=%d) while DIR=HIGH", (int) err);
      break;
    }
    handle_rx_frame_(rx);
  }
}

static inline uint16_t u16_le(const uint8_t *p) {
  return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

static inline uint32_t u32_le(const uint8_t *p) {
  return static_cast<uint32_t>(p[0]) |
         (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) |
         (static_cast<uint32_t>(p[3]) << 24);
}

void EnelionBridge::handle_rx_frame_(const uint8_t *rx) {
  uint8_t addr = ((rx[0] & 0x0F) << 4) | ((rx[1] & 0xF0) >> 4);
  uint16_t cmd = ((rx[1] & 0x0F) << 8) | rx[2];
  const uint8_t *d = rx + 4;

  // Ignore noisy periodic DLB/EG heartbeat notifications
  if (cmd == 1107 || cmd == 1108) return;

  ESP_LOGD(TAG, "I2C RX addr=%u cmd=%u data=[%02X %02X %02X %02X %02X %02X %02X %02X]",
           addr, cmd, d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7]);

  if (cmd == 107) {
    ESP_LOGI(TAG, "Connector %u declared itself as Master PilotBox", addr);
    return;
  }

  if (addr != 1 && addr != 2) {
    ESP_LOGD(TAG, "Ignoring frame from addr=%u cmd=%u", addr, cmd);
    return;
  }

  auto &c = conn_(addr);
  c.last_rx_ms = millis();

  switch (cmd) {
    case 102:  // ConnectorStart
      ESP_LOGI(TAG, "[Conn %u] ConnectorStart -> re-initializing", addr);
      init_connector_(addr);
      apply_charge_limit_(addr);
      break;

    case 103:
    case 106: {  // SoftwareVersion
      char buf[32];
      char suffix = (d[3] >= 32 && d[3] < 127) ? static_cast<char>(d[3]) : '\0';
      snprintf(buf, sizeof(buf), "%u.%u.%u%c", d[0], d[1], d[2], suffix);
      ESP_LOGI(TAG, "[Conn %u] Firmware: %s", addr, buf);
      if (c.firmware_version) c.firmware_version->publish_state(buf);
      break;
    }

    case 109: {  // SerialNumber
      char buf[16];
      snprintf(buf, sizeof(buf), "%02x%02x%02x%02x", d[0], d[1], d[2], d[3]);
      ESP_LOGI(TAG, "[Conn %u] Serial: %s", addr, buf);
      if (c.serial_number) c.serial_number->publish_state(buf);
      break;
    }

    case 502: {  // StatusNotification
      uint8_t st = d[0];
      uint8_t err_idx = d[1];
      c.last_state = st;
      const char *st_str = (st < 9) ? STATE_NAMES[st] : "Unknown";
      const char *err_str = (err_idx < 16) ? ERROR_NAMES[err_idx] : "Unknown";
      if (c.status) c.status->publish_state(st_str);
      if (c.car_connected) c.car_connected->publish_state(st >= 1 && st <= 5);
      if (c.is_charging) c.is_charging->publish_state(st == 2);

      if (c.error) {
        if (d[2] >= 1 && d[2] <= 3) {
          static const char CATS[] = {' ', 'W', 'E', 'F'};
          char ebuf[48];
          snprintf(ebuf, sizeof(ebuf), "%s (%c0%u/0%u)", err_str, CATS[d[2]], d[3], d[4]);
          c.error->publish_state(ebuf);
        } else {
          c.error->publish_state(err_str);
        }
      }
      ESP_LOGI(TAG, "[Conn %u] Status=%s Error=%s", addr, st_str, err_str);
      break;
    }

    case 511: {  // LockState
      const char *ls = (d[0] < 3) ? LOCK_STATE_NAMES[d[0]] : "Unknown";
      if (c.lock_state) c.lock_state->publish_state(ls);
      break;
    }

    case 703: {  // StartTransaction
      uint32_t wh = u32_le(d);
      ESP_LOGI(TAG, "[Conn %u] StartTransaction meter=%u Wh", addr, wh);
      if (c.energy) c.energy->publish_state(wh / 1000.0f);
      break;
    }

    case 704: {  // StopTransaction
      uint32_t wh = u32_le(d);
      ESP_LOGI(TAG, "[Conn %u] StopTransaction meter=%u Wh reason=%u", addr, wh, d[4]);
      if (c.energy) c.energy->publish_state(wh / 1000.0f);
      break;
    }

    case 906: {  // Current.Import (0.1 A per phase)
      if (c.current_l1) c.current_l1->publish_state(u16_le(d + 0) / 10.0f);
      if (c.current_l2) c.current_l2->publish_state(u16_le(d + 2) / 10.0f);
      if (c.current_l3) c.current_l3->publish_state(u16_le(d + 4) / 10.0f);
      break;
    }

    case 907: {  // Current.Offered (0.1 A)
      if (c.current_offered) c.current_offered->publish_state(u16_le(d + 0) / 10.0f);
      break;
    }

    case 909: {  // Energy.Active.Import.Register (48-bit Wh)
      uint64_t wh = static_cast<uint64_t>(u16_le(d + 0)) |
                    (static_cast<uint64_t>(u16_le(d + 2)) << 16) |
                    (static_cast<uint64_t>(u16_le(d + 4)) << 32);
      if (c.energy) c.energy->publish_state(static_cast<double>(wh) / 1000.0);
      break;
    }

    case 918: {  // Power.Active.Import (W)
      if (c.power) c.power->publish_state(u16_le(d + 0));
      break;
    }

    case 920: {  // Power.Offered (W)
      if (c.power_offered) c.power_offered->publish_state(u16_le(d + 0));
      break;
    }

    case 925: {  // Temperature (0.01 K -> C)
      float temp_c = (static_cast<int32_t>(u16_le(d + 0)) - 27315) / 100.0f;
      if (c.temperature) c.temperature->publish_state(temp_c);
      break;
    }

    case 926: {  // Voltage (0.1 V per phase)
      if (c.voltage_l1) c.voltage_l1->publish_state(u16_le(d + 0) / 10.0f);
      if (c.voltage_l2) c.voltage_l2->publish_state(u16_le(d + 2) / 10.0f);
      if (c.voltage_l3) c.voltage_l3->publish_state(u16_le(d + 4) / 10.0f);
      break;
    }

    default:
      ESP_LOGD(TAG, "[Conn %u] Unhandled cmd=%u", addr, cmd);
      break;
  }
}

void EnelionBridge::apply_charge_limit_(uint8_t conn_id) {
  auto &c = conn_(conn_id);
  uint16_t deci_amps = c.charging_enabled ? static_cast<uint16_t>(c.current_limit_a * 10) : 0;
  uint8_t payload[3] = {
      static_cast<uint8_t>(deci_amps & 0xFF),
      static_cast<uint8_t>((deci_amps >> 8) & 0xFF),
      c.phase_count,
  };
  ESP_LOGI(TAG, "[Conn %u] Applying SetCurrentLimit: %.1f A (%u phases)",
           conn_id, deci_amps / 10.0f, c.phase_count);
  enqueue_frame_(conn_id, 1105, payload, 3);  // SetCurrentLimit
}

void EnelionBridge::set_charging_enabled(uint8_t conn_id, bool enabled) {
  auto &c = conn_(conn_id);
  c.charging_enabled = enabled;
  apply_charge_limit_(conn_id);
  if (enabled) {
    enqueue_frame_(conn_id, 509, nullptr, 0);  // ResumeCharging
  } else {
    enqueue_frame_(conn_id, 508, nullptr, 0);  // SetStateSuspended
  }
  enqueue_frame_(conn_id, 501, nullptr, 0);  // Immediate status refresh
  request_meter_values_(conn_id);
}

void EnelionBridge::set_availability(uint8_t conn_id, bool available) {
  conn_(conn_id).available = available;
  enqueue_frame_(conn_id, available ? 505 : 507, nullptr, 0);  // SetStateReady / SetStateUnavailable
  enqueue_frame_(conn_id, 501, nullptr, 0);
}

void EnelionBridge::set_current_limit(uint8_t conn_id, uint16_t amps) {
  conn_(conn_id).current_limit_a = amps;
  apply_charge_limit_(conn_id);
  request_meter_values_(conn_id);
}

void EnelionBridge::set_phases(uint8_t conn_id, uint8_t phases) {
  conn_(conn_id).phase_count = (phases == 1) ? 1 : 3;
  apply_charge_limit_(conn_id);
}

void EnelionBridge::set_lock_mode(uint8_t conn_id, uint8_t mode_id) {
  conn_(conn_id).lock_mode_id = mode_id;
  enqueue_frame_(conn_id, 310, &mode_id, 1);  // SetLockMode
}

void EnelionBridge::soft_reset(uint8_t conn_id) {
  ESP_LOGW(TAG, "[Conn %u] Sending SoftReset", conn_id);
  enqueue_frame_(conn_id, 301, nullptr, 0);
}

void EnelionBridge::unlock_connector(uint8_t conn_id) {
  ESP_LOGI(TAG, "[Conn %u] Sending UnlockConnector", conn_id);
  enqueue_frame_(conn_id, 504, nullptr, 0);
}

}  // namespace enelion_bridge
}  // namespace esphome
