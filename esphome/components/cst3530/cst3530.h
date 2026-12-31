#pragma once

#include "esphome/components/i2c/i2c.h"
#include "esphome/components/touchscreen/touchscreen.h"
#include "esphome/core/hal.h"

namespace esphome::cst3530 {

class CST3530 : public touchscreen::Touchscreen, public i2c::I2CDevice {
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

}  // namespace esphome::cst3530
