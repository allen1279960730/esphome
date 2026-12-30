#include "m5_corep4x.h"
#include "esphome/core/log.h"
#include "esphome/core/hal.h"

#ifdef M5_COREP4X_TX_EN
#include <esp_eth_mac_esp.h>
// The native ESPHome IP101 driver uses IDF's evaluation-board RMII defaults.
// Only reroute the two different signals; retain the native PHY, clock and MAC.
extern "C" esp_eth_mac_t *__real_esp_eth_mac_new_esp32(const eth_esp32_emac_config_t *, const eth_mac_config_t *);
extern "C" esp_eth_mac_t *__wrap_esp_eth_mac_new_esp32(const eth_esp32_emac_config_t *cfg,
                                                       const eth_mac_config_t *mac) {
  auto board = *cfg;
  board.emac_dataif_gpio.rmii.tx_en_num = M5_COREP4X_TX_EN;
  board.emac_dataif_gpio.rmii.txd0_num = M5_COREP4X_TXD0;
  return __real_esp_eth_mac_new_esp32(&board, mac);
}
#endif

namespace esphome::m5_corep4x {

ESPHOME_LOG_TAG(TAG, "m5_corep4x");

// M5IOE1 PYG numbers start at 1. Never change the external port enables.
static constexpr uint16_t AUDIO = 1U << 0, AMP = 1U << 2, CHARGE = 1U << 5, TP_RESET = 1U << 7;
static constexpr uint16_t BACKLIGHT = 1U << 8, LCD = 1U << 9, LCD_RESET = 1U << 10;
static constexpr uint16_t PERIPHERALS = 1U << 11, SD_DETECT = 1U << 12;
static constexpr uint16_t RAILS = AUDIO | LCD | PERIPHERALS, RESET = LCD_RESET | TP_RESET;
static constexpr uint16_t OUTPUTS = RAILS | RESET | BACKLIGHT | AMP, INPUTS = CHARGE | SD_DETECT;
static constexpr uint8_t POWER_CFG = 0x06, GREEN_LED = 0x10, BOOST = 0x08;
static constexpr uint8_t MODE = 0x03, OUTPUT_REG = 0x05, INPUT_REG = 0x07, PULL_UP = 0x09, PULL_DOWN = 0x0B;
static constexpr uint8_t DRIVE = 0x13, PWM1 = 0x1B, PWM_FREQ = 0x25;

static bool read_le(i2c::I2CDevice &dev, uint8_t reg, uint16_t &value) {
  uint8_t data[2];
  if (!dev.read_bytes(reg, data, 2))
    return false;
  value = data[0] | (data[1] << 8);
  return true;
}

static bool write_le(i2c::I2CDevice &dev, uint8_t reg, uint16_t value) {
  const uint8_t data[]{uint8_t(value), uint8_t(value >> 8)};
  return dev.write_bytes(reg, data, 2);
}

static bool modify(i2c::I2CDevice &dev, uint8_t reg, uint16_t mask, uint16_t bits) {
  uint16_t val;
  if (!read_le(dev, reg, val))
    return false;
  if ((val & mask) == bits)
    return true;
  return write_le(dev, reg, (val & ~mask) | bits) && read_le(dev, reg, val) && (val & mask) == bits;
}

static bool power_bit(i2c::I2CDevice &pm1, uint8_t bit, bool enable) {
  uint8_t cfg;
  if (!pm1.read_byte(POWER_CFG, &cfg))
    return false;
  if (bool(cfg & bit) == enable)
    return true;
  return pm1.write_byte(POWER_CFG, cfg ^ bit) && pm1.read_byte(POWER_CFG, &cfg) && bool(cfg & bit) == enable;
}

void CoreP4X::setup() { this->start_(); }

void CoreP4X::retry_() {
  // IOE1 can come up later than PM1 on cold boot.
  if (++this->attempts_ >= 10) {
    this->mark_failed(LOG_STR("PM1/IOE1 initialization failed"));
    return;
  }
  this->set_timeout(60, [this]() { this->start_(); });
}

void CoreP4X::start_() {
  uint16_t id;
  auto &io = this->ioe1_;
  if (!read_le(this->pm1_, 0, id) || id != 0x2050 || !this->pm1_.write_byte(0x09, 0) ||
      !this->pm1_.write_byte(0x0A, 0) || !power_bit(this->pm1_, BOOST, true) || !io.write_byte(0x23, 0) ||
      !modify(io, OUTPUT_REG, OUTPUTS, RAILS | BACKLIGHT) || !modify(io, DRIVE, OUTPUTS, RESET) ||
      !modify(io, PULL_DOWN, INPUTS, 0) || !modify(io, PULL_UP, INPUTS, INPUTS) ||
      !modify(io, MODE, OUTPUTS | INPUTS, OUTPUTS) || !write_le(io, PWM_FREQ, this->pwm_frequency_) ||
      !write_le(io, PWM1, 0x8000)) {
    this->retry_();
    return;
  }
  // Preserve the PM1 button actions. Discard any boot press before polling.
#ifdef USE_BINARY_SENSOR
  uint8_t previous;
  if (this->power_key_binary_sensor_ != nullptr)
    this->pm1_.read_byte(0x48, &previous);
#endif
  this->set_timeout(100, [this]() {
    if (!modify(this->ioe1_, OUTPUT_REG, RESET, RESET)) {
      this->retry_();
      return;
    }
    this->set_timeout(150, [this]() {
      this->ready_ = true;
#ifdef USE_SWITCH
      if (this->led_ != nullptr) {
        this->led_->restore();
      }
#endif
      this->apply_outputs_();
    });
  });
}

#ifdef USE_SWITCH
bool CoreP4X::write_led(bool state) { return this->ready_ && power_bit(this->pm1_, GREEN_LED, state); }

void PowerLED::write_state(bool state) {
  if (this->parent_->write_led(state))
    this->publish_state(state);
  else
    ESP_LOGW(TAG, "LED write not confirmed");
}
#endif

void CoreP4X::set_backlight(float level) {
  this->duty_ = static_cast<uint16_t>(std::lround(clamp(level, 0.0f, 1.0f) * 4095));
  this->pwm_pending_ = true;
  this->apply_outputs_();
}

void CoreP4X::set_amplifier(bool enable) {
  this->amp_on_ = enable;
  this->amp_pending_ = true;
  this->apply_outputs_();
}

void CoreP4X::apply_outputs_() {
  if (!this->ready_)
    return;
  if (this->amp_pending_)
    this->amp_pending_ = !modify(this->ioe1_, OUTPUT_REG, AMP, this->amp_on_ ? AMP : 0);
  if (this->pwm_pending_)
    this->pwm_pending_ = !write_le(this->ioe1_, PWM1, 0x8000 | this->duty_);
  if (this->amp_pending_ || this->pwm_pending_)
    this->status_set_warning();
}

#ifdef USE_SENSOR
// Piecewise M5Unified voltage estimate, not a coulomb counter.
static float estimate(uint16_t mv) {
  if (mv < 2500 || mv > 4400)
    return NAN;
  if (mv < 3500)
    return std::max(0.0f, (mv - 3300) / 20.0f);
  if (mv < 3600)
    return 10 + (mv - 3500) / 10.0f;
  return std::min(100.0f, 20 + (mv - 3600) * 0.16f);
}
#endif

void CoreP4X::update() {
  if (!this->ready_)
    return;
  this->apply_outputs_();
  const uint32_t now = millis();
  uint16_t inputs;
  uint8_t source;
  bool io_ok = read_le(this->ioe1_, INPUT_REG, inputs);
  bool power_ok = this->pm1_.read_byte(0x04, &source) && (source & 7) <= 2;
  bool on_battery = power_ok && (source & 7) == 2;
  bool low = io_ok && power_ok && !on_battery && !(inputs & CHARGE);
  if (low && !this->charge_low_)
    this->charge_since_ = now;
  this->charge_low_ = low;
  // A floating charger node can pulse with no battery. An idle charger on
  // external power cannot distinguish a full pack from an empty connector.
  bool charging = low && now - this->charge_since_ >= 1500;
  bool ok = io_ok && power_ok;
  if (io_ok) {
    this->update_card_(!(inputs & SD_DETECT), now);
  } else {
    if (this->card_known_) {
      this->card_known_ = false;
#ifdef USE_SENSOR
      this->eject_ = true;
      this->publish_storage_(NAN, NAN);
#endif
#ifdef USE_BINARY_SENSOR
      if (this->sd_inserted_binary_sensor_ != nullptr)
        this->sd_inserted_binary_sensor_->invalidate_state();
#endif
    }
    this->card_since_ = now;
  }
#ifdef USE_BINARY_SENSOR
  if (this->charging_binary_sensor_ != nullptr) {
    if (charging || on_battery)
      this->charging_binary_sensor_->publish_state(charging);
    else if (this->charging_binary_sensor_->has_state())
      this->charging_binary_sensor_->invalidate_state();
  }
  if (this->power_key_binary_sensor_ != nullptr) {
    uint8_t key;
    if (this->pm1_.read_byte(0x48, &key))
      this->power_key_binary_sensor_->publish_state(key & 0x81);  // live or latched short press
    else {
      this->power_key_binary_sensor_->invalidate_state();
      ok = false;
    }
  }
#endif
#ifdef USE_SWITCH
  if (this->led_ != nullptr) {
    uint8_t cfg;
    if (this->pm1_.read_byte(POWER_CFG, &cfg))
      this->led_->publish_state(cfg & GREEN_LED);
    else
      ok = false;
  }
#endif
#ifdef USE_SENSOR
  if (this->last_power_ == 0 || now - this->last_power_ >= 5000) {
    this->last_power_ = now;
    uint16_t mv;
    bool valid = read_le(this->pm1_, 0x22, mv) && mv <= 5500;
    ok &= valid;
    if (this->vbat_sensor_ != nullptr)
      this->vbat_sensor_->publish_state(valid ? mv / 1000.0f : NAN);
    if (this->battery_level_sensor_ != nullptr)
      this->battery_level_sensor_->publish_state(valid && (on_battery || charging) ? estimate(mv) : NAN);
  }
  this->poll_storage_(now);
#endif
  if (ok && !this->amp_pending_ && !this->pwm_pending_)
    this->status_clear_warning();
  else
    this->status_set_warning();
}

void CoreP4X::update_card_(bool present, uint32_t now) {
  if (this->raw_card_ != present) {
    this->raw_card_ = present;
    this->card_since_ = now;
  }
  if (now - this->card_since_ < 150 || (this->card_known_ && this->card_present_ == present))
    return;
  this->card_known_ = true;
  this->card_present_ = present;
#ifdef USE_BINARY_SENSOR
  if (this->sd_inserted_binary_sensor_ != nullptr)
    this->sd_inserted_binary_sensor_->publish_state(present);
#endif
#ifdef USE_SENSOR
  this->last_sd_ = 0;
  if (!present) {
    this->eject_ = true;
    this->publish_storage_(NAN, NAN);
  }
#endif
}

void CoreP4X::dump_config() {
  ESP_LOGCONFIG(TAG, "CoreP4X: PM1 + IOE1, PWM %u Hz, microSD CS %d at %d kHz", this->pwm_frequency_, this->cs_,
                this->khz_);
}

}  // namespace esphome::m5_corep4x
