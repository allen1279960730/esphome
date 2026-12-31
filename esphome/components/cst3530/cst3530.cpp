#include "cst3530.h"
#include "esphome/core/log.h"

namespace esphome::cst3530 {

static const char *const TAG = "cst3530";

bool CST3530::command_(uint8_t high, uint8_t low) {
  const uint8_t command[]{0xD0, 0, high, low};
  return this->write(command, sizeof(command)) == i2c::ERROR_OK;
}

void CST3530::setup() {
  if (this->irq_ == nullptr) {
    this->mark_failed(LOG_STR("interrupt_pin is required"));
    return;
  }
  this->irq_->setup();
  this->attach_interrupt_(this->irq_, gpio::INTERRUPT_FALLING_EDGE);
  this->initialize_();
}

void CST3530::initialize_() {
  this->initialized_ = false;
  this->stop_poller();
  bool first = this->command_(4, 0);
  this->set_timeout(20, [this, first]() {
    bool second = this->command_(4, 0);
    this->set_timeout(20, [this, first, second]() {
      if (!first || !second || !this->command_(0, 0) || !this->command_(12, 0) || !this->command_(1, 0)) {
        this->status_set_warning();
        this->set_timeout(1000, [this]() { this->initialize_(); });
        return;
      }
      this->initialized_ = true;
      this->store_.touched = true;
      this->status_clear_warning();
      ESP_LOGD(TAG, "CST3530 initialized");
    });
  });
}

void CST3530::update_touches() {
  if (!this->initialized_) {
    this->skip_update_ = true;
    return;
  }

  // Four header bytes, then five bytes per key or finger. The first record
  // arrives with the header. Always ACK, even on a truncated transfer.
  const uint8_t address[]{0xD0, 7, 0, 0};
  uint8_t data[49]{};
  bool ok = this->write_read(address, sizeof(address), data, 9) == i2c::ERROR_OK;
  uint8_t keys = data[3] >> 4;
  uint8_t fingers = data[3] & 15;
  size_t count = keys + fingers;
  ok = ok && count <= 9 && fingers <= 5;
  if (ok && count > 1)
    ok = this->read(data + 9, (count - 1) * 5) == i2c::ERROR_OK;
  if (!this->command_(2, 0xAB) || !ok) {
    this->skip_update_ = true;
    this->status_set_warning();
    this->initialize_();
    return;
  }
  if ((data[8] >> 4) == 0)
    return;
  for (uint8_t i = 0; i < fingers; ++i) {
    auto *point = data + 4 + (keys + i) * 5;
    uint16_t x = point[0] | ((point[3] & 15) << 8);
    uint16_t y = point[1] | ((point[3] & 0xF0) << 4);
    this->add_raw_touch_position_(i, x, y);
  }
}

}  // namespace esphome::cst3530
