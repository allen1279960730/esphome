"""Route non-default ESP32-P4 RMII transmit pins; keep the native MAC and PHY."""

import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.core import CORE
from esphome.types import ConfigType

from esphome.components import esp32, ethernet

CODEOWNERS = ["@allen1279960730"]
DEPENDENCIES = ["esp32", "ethernet"]


def _board_pins(config: ConfigType) -> ConfigType:
    # Limit the pin override to this board's IP101 validation. In particular,
    # do not leave another node in a multi-config process using C157 pins.
    if "ethernet" not in CORE.raw_config:
        return config
    validate = ethernet.FINAL_VALIDATE_SCHEMA
    node = CORE.raw_config

    def validate_ethernet(eth: ConfigType) -> None:
        defaults = ethernet.ESP32P4_RMII_DEFAULT_PINS
        try:
            if CORE.raw_config is node and eth["type"] == "IP101":
                ethernet.ESP32P4_RMII_DEFAULT_PINS = {
                    config["tx_en_pin"]: "EMAC_TX_EN",
                    config["txd0_pin"]: "EMAC_TXD0",
                    35: "EMAC_TXD1",
                    28: "EMAC_RX_CRS_DV",
                    29: "EMAC_RXD0",
                    30: "EMAC_RXD1",
                }
            validate(eth)
        finally:
            ethernet.ESP32P4_RMII_DEFAULT_PINS = defaults
            ethernet.FINAL_VALIDATE_SCHEMA = validate

    ethernet.FINAL_VALIDATE_SCHEMA = validate_ethernet
    return config


def check_tx(config: ConfigType) -> ConfigType:
    if fv.full_config.get()["ethernet"]["type"] != "IP101":
        raise cv.Invalid("Only IP101 RMII is supported")
    return config


CONFIG_SCHEMA = cv.All(
    esp32.only_on_variant(supported=["ESP32P4"]),
    cv.Schema(
        {
            cv.Required("tx_en_pin"): cv.one_of(33, int=True),
            cv.Required("txd0_pin"): cv.one_of(41, int=True),
        }
    ),
    _board_pins,
)
FINAL_VALIDATE_SCHEMA = check_tx


async def to_code(config: ConfigType) -> None:
    cg.add_define("ESP32P4_RMII_TX_EN", config["tx_en_pin"])
    cg.add_define("ESP32P4_RMII_TXD0", config["txd0_pin"])
    cg.add_build_flag("-Wl,--wrap=esp_eth_mac_new_esp32")
