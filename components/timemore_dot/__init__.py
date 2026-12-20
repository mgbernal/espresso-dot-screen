import esphome.codegen as cg
from esphome.components import ble_client, esp32_ble_tracker, sensor, text_sensor
import esphome.config_validation as cv
from esphome.const import CONF_ID

DEPENDENCIES = ["ble_client", "esp32_ble_tracker"]
AUTO_LOAD = ["sensor", "text_sensor"]

ns = cg.esphome_ns.namespace("timemore_dot")
TimemoreDot = ns.class_(
    "TimemoreDot",
    cg.Component,
    ble_client.BLEClientNode,
    esp32_ble_tracker.ESPBTDeviceListener,
)

SENSORS = {
    "weight": sensor.sensor_schema(
        unit_of_measurement="g", accuracy_decimals=1, device_class="weight", state_class="measurement"
    ),
    "flow": sensor.sensor_schema(unit_of_measurement="g/s", accuracy_decimals=1, state_class="measurement"),
    "timer": sensor.sensor_schema(unit_of_measurement="s", accuracy_decimals=0),
    "battery": sensor.sensor_schema(unit_of_measurement="%", accuracy_decimals=0, device_class="battery"),
}

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(TimemoreDot),
            cv.Required("status"): text_sensor.text_sensor_schema(),
            **{cv.Required(k): v for k, v in SENSORS.items()},
        }
    )
    .extend(ble_client.BLE_CLIENT_SCHEMA)
    .extend(esp32_ble_tracker.ESP_BLE_DEVICE_SCHEMA)
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    cg.add(var.set_status_sensor(await text_sensor.new_text_sensor(config["status"])))
    for key in SENSORS:
        sens = await sensor.new_sensor(config[key])
        cg.add(getattr(var, f"set_{key}_sensor")(sens))
    await cg.register_component(var, config)
    await ble_client.register_ble_node(var, config)
    await esp32_ble_tracker.register_ble_device(var, config)
