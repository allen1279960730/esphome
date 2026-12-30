import esphome.codegen as cg
from esphome.components import switch
import esphome.config_validation as cv
from esphome.const import CONF_RESTORE_MODE
from esphome.types import ConfigType

from . import CONF_M5_COREMATRIX_ID, HUB_SCHEMA, CoreMatrix, m5_corematrix_ns

DEPENDENCIES = ["m5_corematrix"]
CONF_POWER_LED = "power_led"
CONF_BUZZER = "buzzer"
PowerLED = m5_corematrix_ns.class_(
    "PowerLED", switch.Switch, cg.Parented.template(CoreMatrix)
)
Buzzer = m5_corematrix_ns.class_(
    "Buzzer", switch.Switch, cg.Parented.template(CoreMatrix)
)


def _board_switch(cls):
    return switch.switch_schema(cls, block_inverted=True).extend(
        {
            cv.Optional(CONF_RESTORE_MODE, default="DISABLED"): cv.enum(
                {"DISABLED": switch.RESTORE_MODES["DISABLED"]}, upper=True
            )
        }
    )


CONFIG_SCHEMA = HUB_SCHEMA.extend(
    {
        cv.Optional(CONF_POWER_LED): _board_switch(PowerLED),
        cv.Optional(CONF_BUZZER): _board_switch(Buzzer),
    }
)


async def to_code(config: ConfigType) -> None:
    hub = await cg.get_variable(config[CONF_M5_COREMATRIX_ID])
    switches = switch.sub_switches(config, parent=hub)
    await switches(CONF_POWER_LED, hub.set_power_led_switch)
    await switches(CONF_BUZZER, hub.set_buzzer_switch)
