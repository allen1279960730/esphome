import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_INTERRUPT_PIN
from esphome.types import ConfigType

from esphome import pins
from esphome.components import i2c, touchscreen

CODEOWNERS = ["@allen1279960730"]
DEPENDENCIES = ["i2c"]


cst3530_ns = cg.esphome_ns.namespace("cst3530")
CST3530 = cst3530_ns.class_("CST3530", touchscreen.Touchscreen, i2c.I2CDevice)

CONFIG_SCHEMA = (
    touchscreen.touchscreen_schema("100ms", calibration_required=True)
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
    cg.add(
        var.set_interrupt_pin(await cg.gpio_pin_expression(config[CONF_INTERRUPT_PIN]))
    )
