#pragma once

#include "esphome/core/component.h"
#include "esphome/core/helpers.h"
#include "esphome/components/i2c/i2c.h"
#include "esphome/components/spi/spi.h"
#ifdef USE_SWITCH
#include "esphome/components/switch/switch.h"
#endif
#ifdef USE_BINARY_SENSOR
#include "esphome/components/binary_sensor/binary_sensor.h"
#endif
#ifdef USE_SENSOR
#include "esphome/components/sensor/sensor.h"
#include <atomic>
#include <sdmmc_cmd.h>
#endif
#ifdef USE_TOUCHSCREEN
#include "esphome/components/touchscreen/touchscreen.h"
#endif

namespace esphome::m5_corep4x {

class CoreP4X;
#ifdef USE_SWITCH
class PowerLED : public switch_::Switch, public Parented<CoreP4X> {
 protected:
  void write_state(bool state) override;
};
#endif

class CoreP4X : public PollingComponent {
 public:
  void set_bus(i2c::I2CBus *bus, uint8_t pm1, uint8_t ioe1) {
    this->pm1_.set_i2c_bus(bus);
    this->pm1_.set_i2c_address(pm1);
    this->ioe1_.set_i2c_bus(bus);
    this->ioe1_.set_i2c_address(ioe1);
  }
  void set_sd(spi::SPIComponent *spi, int cs, int khz) {
    this->spi_ = spi;
    this->cs_ = cs;
    this->khz_ = khz;
  }
  void set_pwm_frequency(uint16_t hz) { this->pwm_frequency_ = hz; }
  void set_backlight(float level);
  void set_amplifier(bool enable);
  void setup() override;
  void update() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::IO; }
  bool can_proceed() override { return this->ready_ || this->is_failed(); }
#ifdef USE_SWITCH
  void set_power_led(PowerLED *led) { this->led_ = led; }
  bool write_led(bool state);
#endif
#ifdef USE_SENSOR
  SUB_SENSOR(vbat)
  SUB_SENSOR(battery_level)
  SUB_SENSOR(sd_total)
  SUB_SENSOR(sd_free)
#endif
#ifdef USE_BINARY_SENSOR
  SUB_BINARY_SENSOR(power_key)
  SUB_BINARY_SENSOR(charging)
  SUB_BINARY_SENSOR(sd_inserted)
#endif

 protected:
  void start_();
  void retry_();
  void apply_outputs_();
  void update_card_(bool present, uint32_t now);
  i2c::I2CDevice pm1_, ioe1_;
  spi::SPIComponent *spi_{nullptr};
  int cs_{-1}, khz_{0};
  uint16_t pwm_frequency_{1000}, duty_{0};
  bool ready_{false}, pwm_pending_{false}, amp_pending_{false}, amp_on_{false};
  uint8_t attempts_{0};
  uint32_t charge_since_{0}, card_since_{0};
  bool charge_low_{false}, raw_card_{false}, card_present_{false}, card_known_{false};
#ifdef USE_SWITCH
  PowerLED *led_{nullptr};
#endif
#ifdef USE_SENSOR
  void poll_storage_(uint32_t now);
  static void storage_task_(void *arg);
  void publish_storage_(float total, float available);
  sdmmc_card_t *card_{nullptr};
  enum class Job : uint8_t { IDLE, BUSY, DONE };
  std::atomic<Job> job_{Job::IDLE};
  bool want_mount_{false}, eject_{false};
  uint32_t last_sd_{0}, last_power_{0};
  float total_{NAN}, available_{NAN};
#endif
};

#ifdef USE_TOUCHSCREEN
class CST3530 : public touchscreen::Touchscreen, public i2c::I2CDevice, public Parented<CoreP4X> {
 public:
  void set_interrupt_pin(InternalGPIOPin *pin) { this->irq_ = pin; }
  void setup() override;

 protected:
  bool command_(uint8_t high, uint8_t low);
  void initialize_();
  void update_touches() override;
  InternalGPIOPin *irq_{nullptr};
  bool initialized_{false};
};
#endif

}  // namespace esphome::m5_corep4x
