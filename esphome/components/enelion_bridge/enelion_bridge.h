#pragma once

#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/components/i2c/i2c.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/number/number.h"
#include "esphome/components/select/select.h"
#include "esphome/components/button/button.h"

#include <array>
#include <cstdint>
#include <deque>
#include <vector>

namespace esphome {
namespace enelion_bridge {

class EnelionBridge;

class EnelionChargingSwitch : public switch_::Switch {
 public:
  void set_parent(EnelionBridge *parent, uint8_t conn_id) {
    parent_ = parent;
    conn_id_ = conn_id;
  }

 protected:
  void write_state(bool state) override;
  EnelionBridge *parent_{nullptr};
  uint8_t conn_id_{1};
};

class EnelionAvailabilitySwitch : public switch_::Switch {
 public:
  void set_parent(EnelionBridge *parent, uint8_t conn_id) {
    parent_ = parent;
    conn_id_ = conn_id;
  }

 protected:
  void write_state(bool state) override;
  EnelionBridge *parent_{nullptr};
  uint8_t conn_id_{1};
};

class EnelionCurrentNumber : public number::Number {
 public:
  void set_parent(EnelionBridge *parent, uint8_t conn_id) {
    parent_ = parent;
    conn_id_ = conn_id;
  }

 protected:
  void control(float value) override;
  EnelionBridge *parent_{nullptr};
  uint8_t conn_id_{1};
};

class EnelionLockModeSelect : public select::Select {
 public:
  void set_parent(EnelionBridge *parent, uint8_t conn_id) {
    parent_ = parent;
    conn_id_ = conn_id;
  }

 protected:
  void control(const std::string &value) override;
  EnelionBridge *parent_{nullptr};
  uint8_t conn_id_{1};
};

class EnelionPhasesSelect : public select::Select {
 public:
  void set_parent(EnelionBridge *parent, uint8_t conn_id) {
    parent_ = parent;
    conn_id_ = conn_id;
  }

 protected:
  void control(const std::string &value) override;
  EnelionBridge *parent_{nullptr};
  uint8_t conn_id_{1};
};

class EnelionActionButton : public button::Button {
 public:
  void set_parent(EnelionBridge *parent, uint8_t conn_id, uint8_t action) {
    parent_ = parent;
    conn_id_ = conn_id;
    action_ = action;
  }

 protected:
  void press_action() override;
  EnelionBridge *parent_{nullptr};
  uint8_t conn_id_{0};
  uint8_t action_{0};
};

struct ConnectorEntities {
  bool configured{false};
  text_sensor::TextSensor *status{nullptr};
  text_sensor::TextSensor *error{nullptr};
  text_sensor::TextSensor *lock_state{nullptr};
  text_sensor::TextSensor *serial_number{nullptr};
  text_sensor::TextSensor *firmware_version{nullptr};
  binary_sensor::BinarySensor *car_connected{nullptr};
  binary_sensor::BinarySensor *is_charging{nullptr};

  sensor::Sensor *energy{nullptr};
  sensor::Sensor *power{nullptr};
  sensor::Sensor *power_offered{nullptr};
  sensor::Sensor *current_offered{nullptr};
  sensor::Sensor *current_l1{nullptr};
  sensor::Sensor *current_l2{nullptr};
  sensor::Sensor *current_l3{nullptr};
  sensor::Sensor *voltage_l1{nullptr};
  sensor::Sensor *voltage_l2{nullptr};
  sensor::Sensor *voltage_l3{nullptr};
  sensor::Sensor *temperature{nullptr};

  EnelionChargingSwitch *charging_switch{nullptr};
  EnelionAvailabilitySwitch *available_switch{nullptr};
  EnelionCurrentNumber *current_limit{nullptr};
  EnelionLockModeSelect *lock_mode{nullptr};
  EnelionPhasesSelect *phases{nullptr};

  // Desired control state
  bool charging_enabled{true};
  bool available{true};
  uint16_t current_limit_a{16};
  uint8_t phase_count{3};
  uint8_t lock_mode_id{0};
  int8_t last_state{-1};
  uint32_t last_rx_ms{0};
};

struct TxFrame {
  uint8_t data[12];
  uint8_t len;
};

class EnelionBridge : public PollingComponent, public i2c::I2CDevice {
 public:
  void setup() override;
  void loop() override;
  void update() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  void set_dir_pin(GPIOPin *pin) { dir_pin_ = pin; }

  void set_status_sensor(uint8_t id, text_sensor::TextSensor *s) { conn_(id).status = s; conn_(id).configured = true; }
  void set_error_sensor(uint8_t id, text_sensor::TextSensor *s) { conn_(id).error = s; conn_(id).configured = true; }
  void set_lock_state_sensor(uint8_t id, text_sensor::TextSensor *s) { conn_(id).lock_state = s; conn_(id).configured = true; }
  void set_serial_sensor(uint8_t id, text_sensor::TextSensor *s) { conn_(id).serial_number = s; conn_(id).configured = true; }
  void set_firmware_sensor(uint8_t id, text_sensor::TextSensor *s) { conn_(id).firmware_version = s; conn_(id).configured = true; }
  void set_car_connected_sensor(uint8_t id, binary_sensor::BinarySensor *b) { conn_(id).car_connected = b; conn_(id).configured = true; }
  void set_is_charging_sensor(uint8_t id, binary_sensor::BinarySensor *b) { conn_(id).is_charging = b; conn_(id).configured = true; }

  void set_energy_sensor(uint8_t id, sensor::Sensor *s) { conn_(id).energy = s; conn_(id).configured = true; }
  void set_power_sensor(uint8_t id, sensor::Sensor *s) { conn_(id).power = s; conn_(id).configured = true; }
  void set_power_offered_sensor(uint8_t id, sensor::Sensor *s) { conn_(id).power_offered = s; conn_(id).configured = true; }
  void set_current_offered_sensor(uint8_t id, sensor::Sensor *s) { conn_(id).current_offered = s; conn_(id).configured = true; }
  void set_current_l1_sensor(uint8_t id, sensor::Sensor *s) { conn_(id).current_l1 = s; conn_(id).configured = true; }
  void set_current_l2_sensor(uint8_t id, sensor::Sensor *s) { conn_(id).current_l2 = s; conn_(id).configured = true; }
  void set_current_l3_sensor(uint8_t id, sensor::Sensor *s) { conn_(id).current_l3 = s; conn_(id).configured = true; }
  void set_voltage_l1_sensor(uint8_t id, sensor::Sensor *s) { conn_(id).voltage_l1 = s; conn_(id).configured = true; }
  void set_voltage_l2_sensor(uint8_t id, sensor::Sensor *s) { conn_(id).voltage_l2 = s; conn_(id).configured = true; }
  void set_voltage_l3_sensor(uint8_t id, sensor::Sensor *s) { conn_(id).voltage_l3 = s; conn_(id).configured = true; }
  void set_temperature_sensor(uint8_t id, sensor::Sensor *s) { conn_(id).temperature = s; conn_(id).configured = true; }

  void set_charging_switch(uint8_t id, EnelionChargingSwitch *sw) { conn_(id).charging_switch = sw; conn_(id).configured = true; }
  void set_available_switch(uint8_t id, EnelionAvailabilitySwitch *sw) { conn_(id).available_switch = sw; conn_(id).configured = true; }
  void set_current_limit_number(uint8_t id, EnelionCurrentNumber *n) { conn_(id).current_limit = n; conn_(id).configured = true; }
  void set_lock_mode_select(uint8_t id, EnelionLockModeSelect *sel) { conn_(id).lock_mode = sel; conn_(id).configured = true; }
  void set_phases_select(uint8_t id, EnelionPhasesSelect *sel) { conn_(id).phases = sel; conn_(id).configured = true; }

  // Control API called by entities
  void set_charging_enabled(uint8_t conn_id, bool enabled);
  void set_availability(uint8_t conn_id, bool available);
  void set_current_limit(uint8_t conn_id, uint16_t amps);
  void set_phases(uint8_t conn_id, uint8_t phases);
  void set_lock_mode(uint8_t conn_id, uint8_t mode_id);
  void soft_reset(uint8_t conn_id);
  void unlock_connector(uint8_t conn_id);
  void poll_all_now();

 protected:
  ConnectorEntities &conn_(uint8_t id) { return connectors_[id == 2 ? 1 : 0]; }
  void enqueue_frame_(uint8_t addr, uint16_t cmd, const uint8_t *payload, uint8_t payload_len, bool broadcast = false);
  void send_next_tx_();
  void drain_rx_();
  void handle_rx_frame_(const uint8_t *rx);
  void init_connector_(uint8_t conn_id);
  void apply_charge_limit_(uint8_t conn_id);
  void request_meter_values_(uint8_t conn_id);
  static uint8_t crc8_(const uint8_t *frame, uint8_t total_len);

  GPIOPin *dir_pin_{nullptr};
  std::array<ConnectorEntities, 2> connectors_;
  std::deque<TxFrame> tx_queue_;
  bool boot_init_done_{false};
  uint32_t boot_ms_{0};
  uint32_t last_tx_ms_{0};
  uint32_t poll_cycle_{0};
};

}  // namespace enelion_bridge
}  // namespace esphome
