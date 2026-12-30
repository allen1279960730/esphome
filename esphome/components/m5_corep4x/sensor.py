import esphome.codegen as cg
from esphome.components import sensor
import esphome.config_validation as cv
from esphome.const import (
    DEVICE_CLASS_BATTERY,
    DEVICE_CLASS_DATA_SIZE,
    DEVICE_CLASS_VOLTAGE,
    STATE_CLASS_MEASUREMENT,
    UNIT_PERCENT,
    UNIT_VOLT,
)
from esphome.types import ConfigType

from . import BOARD_SCHEMA, CONF_BOARD_ID

DEPENDENCIES = ["m5_corep4x"]
SENSORS = {
    "vbat": (UNIT_VOLT, DEVICE_CLASS_VOLTAGE, 3),
    "battery_level": (UNIT_PERCENT, DEVICE_CLASS_BATTERY, 0),
    "sd_total": ("GiB", DEVICE_CLASS_DATA_SIZE, 2),
    "sd_free": ("GiB", DEVICE_CLASS_DATA_SIZE, 2),
}
CONFIG_SCHEMA = BOARD_SCHEMA.extend(
    {
        cv.Optional(key): sensor.sensor_schema(
            unit_of_measurement=unit,
            device_class=device,
            accuracy_decimals=digits,
            state_class=STATE_CLASS_MEASUREMENT,
        )
        for key, (unit, device, digits) in SENSORS.items()
    }
)


async def to_code(config: ConfigType) -> None:
    hub = await cg.get_variable(config[CONF_BOARD_ID])
    for key in SENSORS:
        if key in config:
            cg.add(
                getattr(hub, f"set_{key}_sensor")(await sensor.new_sensor(config[key]))
            )
