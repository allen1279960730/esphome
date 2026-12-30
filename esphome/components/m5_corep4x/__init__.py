"""M5Stack CoreP4X (C157) board resources."""

from esphome import pins
import esphome.codegen as cg
from esphome.components import esp32, ethernet, i2c, spi
from esphome.components.esp32.const import VARIANT_ESP32P4
import esphome.config_validation as cv
from esphome.const import CONF_CS_PIN, CONF_DATA_RATE, CONF_I2C_ID, CONF_ID, CONF_SPI_ID
from esphome.core import CORE
import esphome.final_validate as fv
from esphome.types import ConfigType

CODEOWNERS = ["@allen1279960730"]
DEPENDENCIES = ["esp32", "i2c", "spi"]
CONF_BOARD_ID = "m5_corep4x_id"
ns = cg.esphome_ns.namespace("m5_corep4x")
CoreP4X = ns.class_("CoreP4X", cg.PollingComponent)
BOARD_SCHEMA = cv.Schema({cv.GenerateID(CONF_BOARD_ID): cv.use_id(CoreP4X)})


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


CONFIG_SCHEMA = cv.All(
    esp32.only_on_variant(supported=[VARIANT_ESP32P4]),
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(CoreP4X),
            cv.GenerateID(CONF_SPI_ID): cv.use_id(spi.SPIComponent),
            cv.Required(CONF_CS_PIN): pins.internal_gpio_output_pin_number,
            cv.Optional(CONF_DATA_RATE, default="10MHz"): cv.All(
                cv.frequency, cv.int_range(min=400000, max=20000000)
            ),
            cv.GenerateID(CONF_I2C_ID): cv.use_id(i2c.I2CBus),
            cv.Optional("pm1_address", default=0x6E): cv.one_of(0x6E, int=True),
            cv.Optional("ioe1_address", default=0x4F): cv.one_of(0x4F, int=True),
            cv.Optional("tx_en_pin", default=33): cv.one_of(33, int=True),
            cv.Optional("txd0_pin", default=41): cv.one_of(41, int=True),
            cv.Optional("backlight_frequency", default="1kHz"): cv.All(
                cv.frequency, cv.int_range(min=100, max=50000)
            ),
        }
    ).extend(cv.polling_component_schema("100ms")),
    _board_pins,
)
FINAL_VALIDATE_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_SPI_ID): fv.id_declaration_match_schema(
            {
                cv.Required(
                    spi.CONF_INTERFACE_INDEX, msg="microSD requires hardware SPI"
                ): cv.valid,
                cv.Required(spi.CONF_MISO_PIN): cv.valid,
                cv.Required(spi.CONF_MOSI_PIN): cv.valid,
            }
        )
    },
    extra=cv.ALLOW_EXTRA,
)


async def to_code(config: ConfigType) -> None:
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    bus = await cg.get_variable(config[CONF_I2C_ID])
    cg.add(var.set_bus(bus, config["pm1_address"], config["ioe1_address"]))
    cg.add(var.set_pwm_frequency(config["backlight_frequency"]))
    sd = await cg.get_variable(config[CONF_SPI_ID])
    cs = config[CONF_CS_PIN]
    cg.add(var.set_sd(sd, cs, config[CONF_DATA_RATE] // 1000))
    esp32.require_fatfs()
    esp32.require_vfs_dir()
    for component in (
        "sdmmc",
        "esp_driver_sdspi",
        "esp_driver_sdmmc",
        "wear_levelling",
    ):
        esp32.include_builtin_idf_component(component)
    # C157 UserDemo supports both v3.0 and v3.1 production silicon.
    # IDF 6.1 otherwise defaults to a v3.1-only bootloader.
    esp32.add_idf_sdkconfig_option("CONFIG_ESP32P4_REV_MIN_300", True)
    if CORE.config.get("ethernet", {}).get("type") == "IP101":
        cg.add_define("M5_COREP4X_TX_EN", config["tx_en_pin"])
        cg.add_define("M5_COREP4X_TXD0", config["txd0_pin"])
        cg.add_build_flag("-Wl,--wrap=esp_eth_mac_new_esp32")
