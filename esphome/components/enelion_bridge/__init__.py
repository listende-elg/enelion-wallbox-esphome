import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.components import (
    binary_sensor,
    button,
    i2c,
    number,
    select,
    sensor,
    switch,
    text_sensor,
)
from esphome.const import (
    CONF_ID,
    DEVICE_CLASS_CURRENT,
    DEVICE_CLASS_ENERGY,
    DEVICE_CLASS_POWER,
    DEVICE_CLASS_TEMPERATURE,
    DEVICE_CLASS_VOLTAGE,
    ENTITY_CATEGORY_CONFIG,
    ENTITY_CATEGORY_DIAGNOSTIC,
    STATE_CLASS_MEASUREMENT,
    STATE_CLASS_TOTAL_INCREASING,
    UNIT_AMPERE,
    UNIT_CELSIUS,
    UNIT_KILOWATT_HOURS,
    UNIT_VOLT,
    UNIT_WATT,
)

DEPENDENCIES = ["i2c"]
AUTO_LOAD = ["sensor", "text_sensor", "binary_sensor", "switch", "number", "select", "button"]

enelion_ns = cg.esphome_ns.namespace("enelion_bridge")
EnelionBridge = enelion_ns.class_("EnelionBridge", cg.PollingComponent, i2c.I2CDevice)
EnelionChargingSwitch = enelion_ns.class_("EnelionChargingSwitch", switch.Switch)
EnelionAvailabilitySwitch = enelion_ns.class_("EnelionAvailabilitySwitch", switch.Switch)
EnelionCurrentNumber = enelion_ns.class_("EnelionCurrentNumber", number.Number)
EnelionLockModeSelect = enelion_ns.class_("EnelionLockModeSelect", select.Select)
EnelionPhasesSelect = enelion_ns.class_("EnelionPhasesSelect", select.Select)
EnelionActionButton = enelion_ns.class_("EnelionActionButton", button.Button)

CONF_DIR_PIN = "dir_pin"
CONF_CONNECTOR_1 = "connector_1"
CONF_CONNECTOR_2 = "connector_2"
CONF_CONNECTOR_ID = "connector_id"

CONF_STATUS = "status"
CONF_ERROR = "error"
CONF_LOCK_STATE = "lock_state"
CONF_SERIAL_NUMBER = "serial_number"
CONF_FIRMWARE_VERSION = "firmware_version"
CONF_CAR_CONNECTED = "car_connected"
CONF_IS_CHARGING = "is_charging"
CONF_ENERGY = "energy"
CONF_POWER = "power"
CONF_POWER_OFFERED = "power_offered"
CONF_CURRENT_OFFERED = "current_offered"
CONF_CURRENT_L1 = "current_l1"
CONF_CURRENT_L2 = "current_l2"
CONF_CURRENT_L3 = "current_l3"
CONF_VOLTAGE_L1 = "voltage_l1"
CONF_VOLTAGE_L2 = "voltage_l2"
CONF_VOLTAGE_L3 = "voltage_l3"
CONF_TEMPERATURE = "temperature"
CONF_CHARGING_ENABLED = "charging_enabled"
CONF_AVAILABLE = "available"
CONF_CURRENT_LIMIT = "current_limit"
CONF_LOCK_MODE = "lock_mode"
CONF_PHASES = "phases"
CONF_SOFT_RESET = "soft_reset"
CONF_UNLOCK_BUTTON = "unlock_button"
CONF_POLL_NOW = "poll_now"

CONNECTOR_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_STATUS): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_ERROR): text_sensor.text_sensor_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC
        ),
        cv.Optional(CONF_LOCK_STATE): text_sensor.text_sensor_schema(),
        cv.Optional(CONF_SERIAL_NUMBER): text_sensor.text_sensor_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC
        ),
        cv.Optional(CONF_FIRMWARE_VERSION): text_sensor.text_sensor_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC
        ),
        cv.Optional(CONF_CAR_CONNECTED): binary_sensor.binary_sensor_schema(),
        cv.Optional(CONF_IS_CHARGING): binary_sensor.binary_sensor_schema(),
        cv.Optional(CONF_ENERGY): sensor.sensor_schema(
            unit_of_measurement=UNIT_KILOWATT_HOURS,
            accuracy_decimals=3,
            device_class=DEVICE_CLASS_ENERGY,
            state_class=STATE_CLASS_TOTAL_INCREASING,
        ),
        cv.Optional(CONF_POWER): sensor.sensor_schema(
            unit_of_measurement=UNIT_WATT,
            accuracy_decimals=0,
            device_class=DEVICE_CLASS_POWER,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_POWER_OFFERED): sensor.sensor_schema(
            unit_of_measurement=UNIT_WATT,
            accuracy_decimals=0,
            device_class=DEVICE_CLASS_POWER,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_CURRENT_OFFERED): sensor.sensor_schema(
            unit_of_measurement=UNIT_AMPERE,
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_CURRENT,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_CURRENT_L1): sensor.sensor_schema(
            unit_of_measurement=UNIT_AMPERE,
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_CURRENT,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_CURRENT_L2): sensor.sensor_schema(
            unit_of_measurement=UNIT_AMPERE,
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_CURRENT,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_CURRENT_L3): sensor.sensor_schema(
            unit_of_measurement=UNIT_AMPERE,
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_CURRENT,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_VOLTAGE_L1): sensor.sensor_schema(
            unit_of_measurement=UNIT_VOLT,
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_VOLTAGE,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_VOLTAGE_L2): sensor.sensor_schema(
            unit_of_measurement=UNIT_VOLT,
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_VOLTAGE,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_VOLTAGE_L3): sensor.sensor_schema(
            unit_of_measurement=UNIT_VOLT,
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_VOLTAGE,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_TEMPERATURE): sensor.sensor_schema(
            unit_of_measurement=UNIT_CELSIUS,
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_TEMPERATURE,
            state_class=STATE_CLASS_MEASUREMENT,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_CHARGING_ENABLED): switch.switch_schema(
            EnelionChargingSwitch, default_restore_mode="RESTORE_DEFAULT_ON"
        ),
        cv.Optional(CONF_AVAILABLE): switch.switch_schema(
            EnelionAvailabilitySwitch,
            entity_category=ENTITY_CATEGORY_CONFIG,
            default_restore_mode="RESTORE_DEFAULT_ON",
        ),
        cv.Optional(CONF_CURRENT_LIMIT): number.number_schema(
            EnelionCurrentNumber,
            unit_of_measurement=UNIT_AMPERE,
            device_class=DEVICE_CLASS_CURRENT,
        ),
        cv.Optional(CONF_LOCK_MODE): select.select_schema(
            EnelionLockModeSelect, entity_category=ENTITY_CATEGORY_CONFIG
        ),
        cv.Optional(CONF_PHASES): select.select_schema(
            EnelionPhasesSelect, entity_category=ENTITY_CATEGORY_CONFIG
        ),
        cv.Optional(CONF_SOFT_RESET): button.button_schema(
            EnelionActionButton, entity_category=ENTITY_CATEGORY_DIAGNOSTIC
        ),
        cv.Optional(CONF_UNLOCK_BUTTON): button.button_schema(EnelionActionButton),
    }
)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(EnelionBridge),
            cv.Required(CONF_DIR_PIN): pins.gpio_input_pin_schema,
            cv.Optional(CONF_CONNECTOR_1): CONNECTOR_SCHEMA,
            cv.Optional(CONF_CONNECTOR_2): CONNECTOR_SCHEMA,
            cv.Optional(CONF_POLL_NOW): button.button_schema(
                EnelionActionButton, entity_category=ENTITY_CATEGORY_DIAGNOSTIC
            ),
        }
    )
    .extend(cv.polling_component_schema("10s"))
    .extend(i2c.i2c_device_schema(0x10))
)


async def _setup_connector(parent, conn_idx, cconf):
    if CONF_STATUS in cconf:
        s = await text_sensor.new_text_sensor(cconf[CONF_STATUS])
        cg.add(parent.set_status_sensor(conn_idx, s))
    if CONF_ERROR in cconf:
        s = await text_sensor.new_text_sensor(cconf[CONF_ERROR])
        cg.add(parent.set_error_sensor(conn_idx, s))
    if CONF_LOCK_STATE in cconf:
        s = await text_sensor.new_text_sensor(cconf[CONF_LOCK_STATE])
        cg.add(parent.set_lock_state_sensor(conn_idx, s))
    if CONF_SERIAL_NUMBER in cconf:
        s = await text_sensor.new_text_sensor(cconf[CONF_SERIAL_NUMBER])
        cg.add(parent.set_serial_sensor(conn_idx, s))
    if CONF_FIRMWARE_VERSION in cconf:
        s = await text_sensor.new_text_sensor(cconf[CONF_FIRMWARE_VERSION])
        cg.add(parent.set_firmware_sensor(conn_idx, s))

    if CONF_CAR_CONNECTED in cconf:
        b = await binary_sensor.new_binary_sensor(cconf[CONF_CAR_CONNECTED])
        cg.add(parent.set_car_connected_sensor(conn_idx, b))
    if CONF_IS_CHARGING in cconf:
        b = await binary_sensor.new_binary_sensor(cconf[CONF_IS_CHARGING])
        cg.add(parent.set_is_charging_sensor(conn_idx, b))

    for key, setter in [
        (CONF_ENERGY, "set_energy_sensor"),
        (CONF_POWER, "set_power_sensor"),
        (CONF_POWER_OFFERED, "set_power_offered_sensor"),
        (CONF_CURRENT_OFFERED, "set_current_offered_sensor"),
        (CONF_CURRENT_L1, "set_current_l1_sensor"),
        (CONF_CURRENT_L2, "set_current_l2_sensor"),
        (CONF_CURRENT_L3, "set_current_l3_sensor"),
        (CONF_VOLTAGE_L1, "set_voltage_l1_sensor"),
        (CONF_VOLTAGE_L2, "set_voltage_l2_sensor"),
        (CONF_VOLTAGE_L3, "set_voltage_l3_sensor"),
        (CONF_TEMPERATURE, "set_temperature_sensor"),
    ]:
        if key in cconf:
            s = await sensor.new_sensor(cconf[key])
            cg.add(getattr(parent, setter)(conn_idx, s))

    if CONF_CHARGING_ENABLED in cconf:
        sw = await switch.new_switch(cconf[CONF_CHARGING_ENABLED])
        cg.add(sw.set_parent(parent, conn_idx))
        cg.add(parent.set_charging_switch(conn_idx, sw))

    if CONF_AVAILABLE in cconf:
        sw = await switch.new_switch(cconf[CONF_AVAILABLE])
        cg.add(sw.set_parent(parent, conn_idx))
        cg.add(parent.set_available_switch(conn_idx, sw))

    if CONF_CURRENT_LIMIT in cconf:
        num = await number.new_number(
            cconf[CONF_CURRENT_LIMIT], min_value=6, max_value=32, step=1
        )
        cg.add(num.set_parent(parent, conn_idx))
        cg.add(parent.set_current_limit_number(conn_idx, num))

    if CONF_LOCK_MODE in cconf:
        sel = await select.new_select(
            cconf[CONF_LOCK_MODE],
            options=["Automatic", "Always Open", "Always Closed"],
        )
        cg.add(sel.set_parent(parent, conn_idx))
        cg.add(parent.set_lock_mode_select(conn_idx, sel))

    if CONF_PHASES in cconf:
        sel = await select.new_select(
            cconf[CONF_PHASES], options=["1 Phase", "3 Phases"]
        )
        cg.add(sel.set_parent(parent, conn_idx))
        cg.add(parent.set_phases_select(conn_idx, sel))

    if CONF_SOFT_RESET in cconf:
        btn = await button.new_button(cconf[CONF_SOFT_RESET])
        cg.add(btn.set_parent(parent, conn_idx, 1))

    if CONF_UNLOCK_BUTTON in cconf:
        btn = await button.new_button(cconf[CONF_UNLOCK_BUTTON])
        cg.add(btn.set_parent(parent, conn_idx, 2))


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await i2c.register_i2c_device(var, config)

    dir_pin = await cg.gpio_pin_expression(config[CONF_DIR_PIN])
    cg.add(var.set_dir_pin(dir_pin))

    if CONF_CONNECTOR_1 in config:
        await _setup_connector(var, 1, config[CONF_CONNECTOR_1])
    if CONF_CONNECTOR_2 in config:
        await _setup_connector(var, 2, config[CONF_CONNECTOR_2])

    if CONF_POLL_NOW in config:
        btn = await button.new_button(config[CONF_POLL_NOW])
        cg.add(btn.set_parent(var, 0, 3))
