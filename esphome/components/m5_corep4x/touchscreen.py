from esphome import pins
import esphome.codegen as cg
from esphome.components import i2c, touchscreen
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_INTERRUPT_PIN
from esphome.types import ConfigType

from . import BOARD_SCHEMA, CONF_BOARD_ID, ns

DEPENDENCIES = ["m5_corep4x", "i2c"]
CST3530 = ns.class_("CST3530", touchscreen.Touchscreen, i2c.I2CDevice)
CONFIG_SCHEMA = (
    touchscreen.touchscreen_schema("100ms", calibration_required=True)
    .extend(BOARD_SCHEMA)
    .extend(
        {
            cv.GenerateID(): cv.declare_id(CST3530),
            cv.Required(CONF_INTERRUPT_PIN): pins.internal_gpio_input_pin_schema,
        }
    )
    .extend(i2c.i2c_device_schema(0x58))
)


async def to_code(config: ConfigType) -> None:
    var = cg.new_Pvariable(config[CONF_ID])
    await touchscreen.register_touchscreen(var, config)
    await i2c.register_i2c_device(var, config)
    cg.add(var.set_parent(await cg.get_variable(config[CONF_BOARD_ID])))
    cg.add(
        var.set_interrupt_pin(await cg.gpio_pin_expression(config[CONF_INTERRUPT_PIN]))
    )
