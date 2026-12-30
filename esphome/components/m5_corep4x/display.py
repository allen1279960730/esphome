"""ST7102 panel profile. Rendering and DSI are provided by ESPHome."""

from esphome.components.mipi import DISPON, SLPOUT, delay, flatten_sequence
from esphome.components.mipi_dsi import display as dsi
import esphome.config_validation as cv
from esphome.const import CONF_INIT_SEQUENCE, CONF_MODEL
from esphome.types import ConfigType

from . import BOARD_SCHEMA, CONF_BOARD_ID

AUTO_LOAD = ["mipi_dsi"]
DEPENDENCIES = ["m5_corep4x", *dsi.DEPENDENCIES]

# CoreP4X panel vendor register data, M5GFX 0ef95ee Panel_ST7102.hpp.
_ST7102 = [
    tuple(bytes.fromhex("99 71 02 A2")),
    tuple(bytes.fromhex("99 71 02 A3")),
    tuple(bytes.fromhex("99 71 02 A4")),
    tuple(bytes.fromhex("78 21")),
    tuple(bytes.fromhex("79 CF")),
    tuple(bytes.fromhex("B0 22 43 1E 43 2F 57 57")),
    tuple(bytes.fromhex("B7 7D 7D")),
    tuple(bytes.fromhex("BF 7A 7A")),
    tuple(
        bytes.fromhex(
            "C8 00 00 13 23 3E 00 6A 03 B0 06 11 0F 07 85 03 21 D5 01 18 00 22 56 0F 98 0A 32 F8 0D 48 0F F3 80 0F AC C1 03 C4"
        )
    ),
    tuple(
        bytes.fromhex(
            "C9 00 00 13 23 3E 00 6A 03 B0 06 11 0F 07 85 03 21 D5 01 18 00 22 56 0F 98 0A 32 F8 0D 48 0F F3 80 0F AC C1 03 C4"
        )
    ),
    tuple(bytes.fromhex("D7 10 0C 02 19 40 40")),
    tuple(
        bytes.fromhex(
            "A3 40 03 80 CF 44 00 00 00 02 05 6F 6F 00 1A 00 45 05 00 00 00 00 46 00 00 02 20 52 00 05 00 00 FF"
        )
    ),
    tuple(
        bytes.fromhex(
            "A6 02 00 24 55 35 00 38 00 97 97 00 24 55 36 00 37 00 97 97 02 AC 51 3A 00 00 00 97 97 00 AC 21 00 0B 00 00 97 97 00 00 06 00 00 00 00"
        )
    ),
    tuple(
        bytes.fromhex(
            "A7 19 19 00 64 40 07 16 40 00 04 03 97 97 00 64 40 25 34 00 00 02 01 97 97 00 64 40 4B 5A 00 00 02 01 97 97 00 24 40 69 78 00 00 00 00 97 97 00 44"
        )
    ),
    tuple(
        bytes.fromhex(
            "AC 11 08 13 0A 18 1A 1B 00 06 03 19 1B 1B 1B 18 1B 10 09 12 0B 18 1A 1B 02 06 01 19 1B 1B 1B 18 1B FF 67 FF 67 00"
        )
    ),
    tuple(bytes.fromhex("AD CC 40 46 11 04 6F 6F")),
    tuple(bytes.fromhex("E8 30 07 00 B3 B3 9C 00 E2 04 00 00 00 00 EF")),
    tuple(bytes.fromhex("75 03 04")),
    tuple(
        bytes.fromhex(
            "E7 8B 3C 00 0C F0 5D 00 5D 00 5D 00 5D 00 FF 00 08 7B 00 00 C8 6A 5A 08 1A 3C 00 71 01 8C 01 7F F0 22"
        )
    ),
    tuple(bytes.fromhex("E9 3C 7F 08 07 1A 7A 22 1A 33")),
]


class ST7102(dsi.DsiDriverChip):
    def get_sequence(self, config, add_madctl=True, add_reset=False):
        # The panel needs MADCTL after sleep-out and a second display-on
        # following TE enable. Hardware reset is supplied by the IOE1 hub.
        commands = [*self.initsequence, (SLPOUT,), delay(20)]
        self.add_madctl(commands, config)
        commands.extend([(DISPON,), delay(20), (0x35, 0x00), (DISPON,)])
        return flatten_sequence(commands)


# Move only this profile to the DSI model table. Leave SPI models alone.
_PANEL = ST7102("COREP4X-ST7102", initsequence=_ST7102)
dsi.MODELS[_PANEL.name] = dsi.DriverChip.models.pop(_PANEL.name)


def CONFIG_SCHEMA(config: ConfigType) -> ConfigType:
    config = BOARD_SCHEMA.extend(
        {cv.Required(CONF_MODEL): cv.one_of("ST7102", upper=True)}, extra=cv.ALLOW_EXTRA
    )(config)
    hub = config.pop(CONF_BOARD_ID)
    if CONF_INIT_SEQUENCE in config or "reset_pin" in config:
        raise cv.Invalid("The CoreP4X driver handles panel initialization and reset")
    config[CONF_MODEL] = _PANEL.name
    result = dsi.CONFIG_SCHEMA(config)
    if _PANEL.get_dimensions(result)[:2] != (480, 480) or int(result["lanes"]) != 2:
        raise cv.Invalid("CoreP4X requires 480x480 and 2 DSI lanes")
    if result["invert_colors"]:
        raise cv.Invalid("CoreP4X uses the factory inversion setting")
    result[CONF_BOARD_ID] = hub
    return result


FINAL_VALIDATE_SCHEMA = dsi.FINAL_VALIDATE_SCHEMA


async def to_code(config: ConfigType) -> None:
    await dsi.to_code(config)
