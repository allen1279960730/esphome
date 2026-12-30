import esphome.codegen as cg
from esphome.components import binary_sensor
import esphome.config_validation as cv
from esphome.const import DEVICE_CLASS_BATTERY_CHARGING
from esphome.types import ConfigType

from . import BOARD_SCHEMA, CONF_BOARD_ID

DEPENDENCIES = ["m5_corep4x"]
CONFIG_SCHEMA = BOARD_SCHEMA.extend(
    {
        cv.Optional("power_key"): binary_sensor.binary_sensor_schema(),
        cv.Optional("charging"): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_BATTERY_CHARGING
        ),
        cv.Optional("sd_inserted"): binary_sensor.binary_sensor_schema(),
    }
)


async def to_code(config: ConfigType) -> None:
    hub = await cg.get_variable(config[CONF_BOARD_ID])
    for key in ("power_key", "charging", "sd_inserted"):
        if key in config:
            item = await binary_sensor.new_binary_sensor(config[key])
            cg.add(getattr(hub, f"set_{key}_binary_sensor")(item))
