"""CoreMatrix TM1680 panel using ESPHome's display renderer."""

import esphome.codegen as cg
from esphome.components import display, i2c
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.types import ConfigType

from . import CONF_M5_COREMATRIX_ID, HUB_SCHEMA, m5_corematrix_ns

DEPENDENCIES = ["m5_corematrix"]
MatrixDisplay = m5_corematrix_ns.class_(
    "MatrixDisplay", display.DisplayBuffer, i2c.I2CDevice
)
CONFIG_SCHEMA = (
    display.FULL_DISPLAY_SCHEMA.extend(HUB_SCHEMA)
    .extend({cv.GenerateID(): cv.declare_id(MatrixDisplay)})
    .extend(i2c.i2c_device_schema(None))
    .extend(cv.polling_component_schema("1s"))
)


async def to_code(config: ConfigType) -> None:
    board = await cg.get_variable(config[CONF_M5_COREMATRIX_ID])
    var = cg.new_Pvariable(config[CONF_ID], board)
    await display.register_display(var, config)
    await i2c.register_i2c_device(var, config)
    await display.add_writer(var, config)
