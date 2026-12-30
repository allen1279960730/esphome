import esphome.codegen as cg
from esphome.components import switch
import esphome.config_validation as cv
from esphome.types import ConfigType

from . import BOARD_SCHEMA, CONF_BOARD_ID, ns

DEPENDENCIES = ["m5_corep4x"]
PowerLED = ns.class_("PowerLED", switch.Switch)
CONFIG_SCHEMA = BOARD_SCHEMA.extend(
    {cv.Optional("power_led"): switch.switch_schema(PowerLED)}
)


async def to_code(config: ConfigType) -> None:
    if "power_led" in config:
        hub = await cg.get_variable(config[CONF_BOARD_ID])
        led = await switch.new_switch(config["power_led"])
        cg.add(led.set_parent(hub))
        cg.add(hub.set_power_led(led))
