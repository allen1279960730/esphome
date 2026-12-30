"""M5Stack CoreMatrix C158 power, I/O and SD card hub."""

from esphome import pins
import esphome.codegen as cg
from esphome.components import esp32, i2c, spi
from esphome.components.esp32.const import VARIANT_ESP32C61
import esphome.config_validation as cv
from esphome.const import CONF_CS_PIN, CONF_DATA_RATE, CONF_I2C_ID, CONF_ID, CONF_SPI_ID
from esphome.types import ConfigType

CODEOWNERS = ["@m5stack"]
DEPENDENCIES = ["esp32", "i2c", "spi"]
DOMAIN = "m5_corematrix"
CONF_M5_COREMATRIX_ID = "m5_corematrix_id"
CONF_PM1_ADDRESS = "pm1_address"
CONF_IOE1_ADDRESS = "ioe1_address"
CONF_BUZZER_FREQUENCY = "buzzer_frequency"

m5_corematrix_ns = cg.esphome_ns.namespace(DOMAIN)
CoreMatrix = m5_corematrix_ns.class_("CoreMatrix", cg.Component)
HUB_SCHEMA = cv.Schema({cv.GenerateID(CONF_M5_COREMATRIX_ID): cv.use_id(CoreMatrix)})

CONFIG_SCHEMA = cv.All(
    esp32.only_on_variant(supported=VARIANT_ESP32C61),
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(CoreMatrix),
            cv.GenerateID(CONF_I2C_ID): cv.use_id(i2c.I2CBus),
            cv.GenerateID(CONF_SPI_ID): cv.use_id(spi.SPIComponent),
            cv.Required(CONF_PM1_ADDRESS): cv.i2c_address,
            cv.Required(CONF_IOE1_ADDRESS): cv.i2c_address,
            cv.Required(CONF_CS_PIN): pins.internal_gpio_output_pin_number,
            cv.Required(CONF_DATA_RATE): cv.All(
                cv.frequency, cv.int_range(min=400000, max=20000000)
            ),
            cv.Required(CONF_BUZZER_FREQUENCY): cv.All(
                cv.frequency, cv.int_range(min=100, max=10000)
            ),
        }
    ).extend(cv.COMPONENT_SCHEMA),
)
FINAL_VALIDATE_SCHEMA = spi.final_validate_device_schema(
    DOMAIN, require_mosi=True, require_miso=True
)


async def to_code(config: ConfigType) -> None:
    # Component setup and on_boot both run after the logger installs its ISR.
    cg.add(m5_corematrix_ns.prepare_usb_serial_jtag(), prepend=True)
    esp32.require_fatfs()
    esp32.include_builtin_idf_component("esp_driver_sdspi")
    esp32.include_builtin_idf_component("sdmmc")
    bus = await cg.get_variable(config[CONF_I2C_ID])
    sd_spi = await cg.get_variable(config[CONF_SPI_ID])
    var = cg.new_Pvariable(
        config[CONF_ID],
        bus,
        config[CONF_PM1_ADDRESS],
        config[CONF_IOE1_ADDRESS],
        sd_spi,
        config[CONF_CS_PIN],
        config[CONF_DATA_RATE] // 1000,
        config[CONF_BUZZER_FREQUENCY],
    )
    await cg.register_component(var, config)
