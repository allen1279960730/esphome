import esphome.codegen as cg
from esphome.components import binary_sensor
import esphome.config_validation as cv
from esphome.const import DEVICE_CLASS_BATTERY_CHARGING
from esphome.types import ConfigType

from . import CONF_M5_COREMATRIX_ID, HUB_SCHEMA

DEPENDENCIES = ["m5_corematrix"]
CONF_KEY_A = "key_a"
CONF_KEY_B = "key_b"
CONF_KEY_C = "key_c"
CONF_POWER_KEY = "power_key"
CONF_CHARGING = "charging"
CONF_SD_INSERTED = "sd_inserted"

CONFIG_SCHEMA = HUB_SCHEMA.extend(
    {
        cv.Optional(CONF_KEY_A): binary_sensor.binary_sensor_schema(),
        cv.Optional(CONF_KEY_B): binary_sensor.binary_sensor_schema(),
        cv.Optional(CONF_KEY_C): binary_sensor.binary_sensor_schema(),
        cv.Optional(CONF_POWER_KEY): binary_sensor.binary_sensor_schema(),
        cv.Optional(CONF_CHARGING): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_BATTERY_CHARGING
        ),
        cv.Optional(CONF_SD_INSERTED): binary_sensor.binary_sensor_schema(),
    }
)


async def to_code(config: ConfigType) -> None:
    hub = await cg.get_variable(config[CONF_M5_COREMATRIX_ID])
    inputs = binary_sensor.sub_binary_sensors(config)
    await inputs(CONF_KEY_A, hub.set_key_a_binary_sensor)
    await inputs(CONF_KEY_B, hub.set_key_b_binary_sensor)
    await inputs(CONF_KEY_C, hub.set_key_c_binary_sensor)
    await inputs(CONF_POWER_KEY, hub.set_power_key_binary_sensor)
    await inputs(CONF_CHARGING, hub.set_charging_binary_sensor)
    await inputs(CONF_SD_INSERTED, hub.set_sd_inserted_binary_sensor)
