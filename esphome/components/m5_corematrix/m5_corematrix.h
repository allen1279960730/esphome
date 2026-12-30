#pragma once

#include "esphome/core/component.h"
#include "esphome/core/defines.h"
#include "esphome/components/i2c/i2c.h"
#include "esphome/components/spi/spi.h"
#include "sdmmc_cmd.h"
#ifdef USE_SENSOR
#include "esphome/components/sensor/sensor.h"
#endif
#ifdef USE_BINARY_SENSOR
#include "esphome/components/binary_sensor/binary_sensor.h"
#endif
#ifdef USE_SWITCH
#include "esphome/components/switch/switch.h"
#endif

namespace esphome::m5_corematrix {

void prepare_usb_serial_jtag();

class CoreMatrix final : public Component {
 public:
  CoreMatrix(i2c::I2CBus *bus, uint8_t pm1_address, uint8_t ioe1_address, spi::SPIComponent *spi, uint8_t cs_pin,
             uint16_t sd_khz, uint16_t buzzer_hz);
  // The PM1 must enable L1 before the official BMI270 driver starts.
  float get_setup_priority() const override { return setup_priority::BUS - 10; }
  void setup() override;
  void dump_config() override;
  void on_shutdown() override;
  bool matrix_power(bool enabled);
  bool set_buzzer(bool enabled);
  bool set_power_led(bool enabled);
#ifdef USE_SWITCH
  SUB_SWITCH(power_led)
  SUB_SWITCH(buzzer)
#endif
#ifdef USE_SENSOR
  SUB_SENSOR(vbat)
  SUB_SENSOR(battery_level)
  SUB_SENSOR(sd_total)
  SUB_SENSOR(sd_free)
#endif
#ifdef USE_BINARY_SENSOR
  SUB_BINARY_SENSOR(key_a)
  SUB_BINARY_SENSOR(key_b)
  SUB_BINARY_SENSOR(key_c)
  SUB_BINARY_SENSOR(power_key)
  SUB_BINARY_SENSOR(charging)
  SUB_BINARY_SENSOR(sd_inserted)
#endif

 protected:
  bool init_pm_();
  bool init_io_();
  void buttons_();
  void poll_();
  void battery_(uint32_t now, uint16_t mv, bool enabled, bool charging);
  void sd_poll_(bool inserted, bool powered);
  bool unmount_();
  void sd_info_();
  i2c::I2CDevice pm_, io_;
  spi::SPIComponent *spi_;
  sdmmc_card_t *card_{nullptr};
  uint32_t sd_changed_{0}, last_report_{0}, started_{0};
  uint16_t sd_khz_, buzzer_hz_;
  uint8_t cs_pin_;
  bool last_inserted_{false}, mount_attempted_{false};
  int8_t present_{-1};  // unknown until we have enough samples
  struct BatteryEvidence {
    uint32_t low_since{0}, sampled{0};
    uint16_t mv{0};
    uint8_t stable{0}, unstable{0}, low{0};
  } evidence_;
};

#ifdef USE_SWITCH
class PowerLED final : public switch_::Switch, public Parented<CoreMatrix> {
 protected:
  void write_state(bool state) override {
    if (this->parent_->set_power_led(state))
      this->publish_state(state);
  }
};

class Buzzer final : public switch_::Switch, public Parented<CoreMatrix> {
 protected:
  void write_state(bool state) override {
    if (this->parent_->set_buzzer(state))
      this->publish_state(state);
  }
};
#endif
}  // namespace esphome::m5_corematrix
