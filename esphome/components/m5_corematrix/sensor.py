import esphome.codegen as cg
from esphome.components import sensor
import esphome.config_validation as cv
from esphome.const import (
    CONF_BATTERY_LEVEL,
    DEVICE_CLASS_BATTERY,
    DEVICE_CLASS_VOLTAGE,
    STATE_CLASS_MEASUREMENT,
    UNIT_PERCENT,
    UNIT_VOLT,
)
from esphome.types import ConfigType

from . import CONF_M5_COREMATRIX_ID, HUB_SCHEMA

DEPENDENCIES = ["m5_corematrix"]
CONF_VBAT = "vbat"
CONF_SD_TOTAL = "sd_total"
CONF_SD_FREE = "sd_free"

CAPACITY_SCHEMA = sensor.sensor_schema(
    unit_of_measurement="MiB", accuracy_decimals=1, state_class=STATE_CLASS_MEASUREMENT
)
CONFIG_SCHEMA = HUB_SCHEMA.extend(
    {
        cv.Optional(CONF_VBAT): sensor.sensor_schema(
            device_class=DEVICE_CLASS_VOLTAGE,
            unit_of_measurement=UNIT_VOLT,
            accuracy_decimals=3,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_BATTERY_LEVEL): sensor.sensor_schema(
            device_class=DEVICE_CLASS_BATTERY,
            unit_of_measurement=UNIT_PERCENT,
            accuracy_decimals=0,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_SD_TOTAL): CAPACITY_SCHEMA,
        cv.Optional(CONF_SD_FREE): CAPACITY_SCHEMA,
    }
)


async def to_code(config: ConfigType) -> None:
    hub = await cg.get_variable(config[CONF_M5_COREMATRIX_ID])
    sensors = sensor.sub_sensors(config)
    await sensors(CONF_VBAT, hub.set_vbat_sensor)
    await sensors(CONF_BATTERY_LEVEL, hub.set_battery_level_sensor)
    await sensors(CONF_SD_TOTAL, hub.set_sd_total_sensor)
    await sensors(CONF_SD_FREE, hub.set_sd_free_sensor)
