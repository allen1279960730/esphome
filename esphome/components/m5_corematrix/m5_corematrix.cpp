#include "m5_corematrix.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include <algorithm>
#include <cmath>
#ifdef USE_LOGGER_UART_SELECTION_USB_SERIAL_JTAG
#include "hal/usb_serial_jtag_ll.h"
#endif

namespace esphome::m5_corematrix {
static const char *const TAG = "m5_corematrix";
static constexpr uint8_t PM_POWER = 0x06, IO_OUT = 0x05, PWM3 = 0x1F;
static constexpr uint8_t SD = 1, SOUND = 2, CHG_PROG = 4, PANEL = 8;

void prepare_usb_serial_jtag() {
#ifdef USE_LOGGER_UART_SELECTION_USB_SERIAL_JTAG
  // On C61 the SOF interrupt enable can survive a USB reset. The IDF serial ISR
  // handles RX/TX only, so a pending SOF can starve the tick and trip the IWDT.
  // Mask only this interrupt; the connection monitor still polls the raw bit.
  usb_serial_jtag_ll_disable_intr_mask(USB_SERIAL_JTAG_INTR_SOF);
#endif
}

// Register values are shared by several independent supplies. Never turn a failed
// read into an all-zero base for a write, especially on the CPU's DCDC rail.
static bool masked(i2c::I2CDevice &chip, uint8_t reg, uint8_t mask, uint8_t value) {
  uint8_t old;
  if (!chip.read_byte(reg, &old))
    return false;
  uint8_t next = (old & ~mask) | (value & mask);
  return old == next || chip.write_byte(reg, next);
}

static bool bit(i2c::I2CDevice &chip, uint8_t reg, uint8_t mask, bool on) {
  return masked(chip, reg, mask, on ? mask : 0);
}

static bool probe(i2c::I2CDevice &chip, uint16_t wait_ms, uint16_t expected_id = 0) {
  // M5GFX allows up to 2 s for IOE1 to boot after the PM1 brings up L3A.
  const uint32_t start = millis();
  do {
    uint8_t uid[2];
    if (chip.read_bytes(0, uid, sizeof(uid)) && (!expected_id || (uid[0] | (uid[1] << 8)) == expected_id))
      return true;
    delay(10);
  } while (millis() - start < wait_ms);
  return false;
}

CoreMatrix::CoreMatrix(i2c::I2CBus *bus, uint8_t pm1_address, uint8_t ioe1_address, spi::SPIComponent *spi,
                       uint8_t cs_pin, uint16_t sd_khz, uint16_t buzzer_hz)
    : spi_(spi), sd_khz_(sd_khz), buzzer_hz_(buzzer_hz), cs_pin_(cs_pin) {
  this->pm_.set_i2c_bus(bus);
  this->pm_.set_i2c_address(pm1_address);
  this->io_.set_i2c_bus(bus);
  this->io_.set_i2c_address(ioe1_address);
}

bool CoreMatrix::init_pm_() {
  if (!probe(this->pm_, 200, 0x2050))
    return false;
  // L1 on before the official BMI270 setup. Never default to driving the M5-Bus.
  // GPIO0..2: keys; GPIO4: BMI270 INT1. GPIO3 is a push-pull IRQ to ESP GPIO2.
  return this->pm_.write_byte(0x09, 0) && this->pm_.write_byte(0x0A, 0) && masked(this->pm_, PM_POWER, 0x0C, 0x04) &&
         masked(this->pm_, 0x07, 0x60, 0) && masked(this->pm_, 0x18, 0x1F, 0) && this->pm_.write_byte(0x16, 0) &&
         masked(this->pm_, 0x17, 3, 0) && bit(this->pm_, 0x11, 8, true) && bit(this->pm_, 0x13, 8, false) &&
         masked(this->pm_, 0x14, 0xC0, 0x40) && masked(this->pm_, 0x10, 0x1F, 8) && this->pm_.write_byte(0x16, 0x40) &&
         this->pm_.write_byte(0x05, 0) && this->pm_.write_byte(0x40, 0) && this->pm_.write_byte(0x41, 0) &&
         this->pm_.write_byte(0x42, 0);
}

bool CoreMatrix::init_io_() {
  // IO numbering starts at one. IO3 high selects the safe 180 mA setting.
  // Stop retained PWM before enabling push-pull on IO11. IO8/10 are inputs.
  const uint8_t freq[] = {uint8_t(this->buzzer_hz_), uint8_t(this->buzzer_hz_ >> 8)};
  const uint8_t stop[2]{};
  return probe(this->io_, 2000) && this->io_.write_byte(0x23, 0) && masked(this->io_, IO_OUT, 0x1F, CHG_PROG | SD) &&
         this->io_.write_bytes(PWM3, stop, 2) && masked(this->io_, 0x06, 4, 0) && masked(this->io_, 0x13, 0x1F, 0) &&
         masked(this->io_, 0x14, 4, 0) && masked(this->io_, 0x03, 0x9F, 0x1F) && masked(this->io_, 0x04, 6, 4) &&
         bit(this->io_, 0x0C, 2, false) && bit(this->io_, 0x0A, 2, true) && this->io_.write_bytes(0x25, freq, 2);
}

void CoreMatrix::setup() {
  if (!this->init_pm_()) {
    this->mark_failed(LOG_STR("M5PM1 init failed"));
    return;
  }
  if (!this->init_io_()) {
    this->mark_failed(LOG_STR("M5IOE1 init failed"));
    return;
  }
  this->started_ = millis();
#ifdef USE_SWITCH
  if (this->buzzer_switch_)
    this->buzzer_switch_->publish_state(false);
#endif
#ifdef USE_BINARY_SENSOR
  if (this->key_a_binary_sensor_ || this->key_b_binary_sensor_ || this->key_c_binary_sensor_ ||
      this->power_key_binary_sensor_)
    this->set_interval(20, [this]() { this->buttons_(); });
#endif
  this->poll_();
  this->set_interval(150, [this]() { this->poll_(); });
}

void CoreMatrix::dump_config() {
  ESP_LOGCONFIG(TAG, "CoreMatrix C158: PM1 0x%02X, IOE1 0x%02X, microSD CS GPIO%u", this->pm_.get_i2c_address(),
                this->io_.get_i2c_address(), this->cs_pin_);
}

#ifdef USE_BINARY_SENSOR
static void report_input(binary_sensor::BinarySensor *input, bool valid, bool value) {
  if (input == nullptr)
    return;
  if (valid)
    input->publish_state(value);
  else if (input->has_state())
    input->invalidate_state();
}

void CoreMatrix::buttons_() {
  uint8_t pins = 0;
  const bool valid = this->pm_.read_byte(0x12, &pins);
  report_input(this->key_a_binary_sensor_, valid, !(pins & 1));
  report_input(this->key_b_binary_sensor_, valid, !(pins & 2));
  report_input(this->key_c_binary_sensor_, valid, !(pins & 4));
  if (this->power_key_binary_sensor_) {
    const bool ok = this->pm_.read_byte(0x48, &pins);
    report_input(this->power_key_binary_sensor_, ok, pins & 1);
  }
}
#endif

void CoreMatrix::poll_() {
  const uint32_t now = millis();
  uint8_t power = 0, out = 0, inputs[2]{}, adc[2]{};
  const bool io_ok = this->io_.read_byte(IO_OUT, &out) && this->io_.read_bytes(0x07, inputs, 2);
  const bool power_ok = this->pm_.read_byte(PM_POWER, &power);
  const bool adc_ok = this->pm_.read_bytes(0x22, adc, 2);
  const bool valid = power_ok && adc_ok && io_ok;
  if (valid)
    this->status_clear_warning();
  else
    this->status_set_warning(LOG_STR("Board status read failed"));
#ifdef USE_SWITCH
  if (power_ok && this->power_led_switch_)
    this->power_led_switch_->publish_state(power & 16);
#endif
  const bool inserted = !(inputs[1] & 2);
  if (io_ok)
    this->sd_poll_(inserted, out & SD);
  const bool charging = !(inputs[0] & 0x80);
  const int mv = adc[0] | (adc[1] << 8);
  if (valid)
    this->battery_(now, mv, power & 1, charging);
  else {
    this->evidence_ = {};
    this->present_ = -1;
  }
#ifdef USE_BINARY_SENSOR
  report_input(this->sd_inserted_binary_sensor_, io_ok, inserted);
  report_input(this->charging_binary_sensor_, valid && this->present_ >= 0, this->present_ == 1 && charging);
#endif
#ifdef USE_SENSOR
  if (this->last_report_ == 0 || now - this->last_report_ >= 3000) {
    this->last_report_ = now;
    if (this->vbat_sensor_)
      this->vbat_sensor_->publish_state(adc_ok ? mv / 1000.0f : NAN);
    if (this->battery_level_sensor_)
      this->battery_level_sensor_->publish_state(this->present_ == 1 ? std::clamp((mv - 3300) * 100 / 800, 0, 100)
                                                                     : NAN);
  }
#endif
}

// Empty charger nodes can show plausible voltages. Follow M5Unified's nonblocking
// presence test; never report the node voltage as evidence of charge on its own.
void CoreMatrix::battery_(uint32_t now, uint16_t mv, bool enabled, bool charging) {
  auto &e = this->evidence_;
  if (!enabled) {
    e = {};
    if (mv <= 2600)
      this->present_ = 0;
    else if (now - this->started_ >= 1500)
      this->present_ = 1;
    return;
  }
  if (charging) {
    if (!e.low_since)
      e.low_since = now;
    else if (now - e.low_since >= 100)
      this->present_ = 1;
    return;
  }
  e.low_since = 0;
  if (mv > 4450) {
    this->present_ = 0;
    e = {};
    return;
  }
  if (!e.sampled) {
    e.sampled = now;
    e.mv = mv;
    return;
  }
  if (now - e.sampled < 1250)
    return;
  bool stable = std::abs(int(mv) - int(e.mv)) <= 300;
  e.sampled = now;
  e.mv = mv;
  e.low = mv < 2600 ? std::min(e.low + 1, 2) : 0;
  e.stable = stable ? std::min(e.stable + 1, 4) : 0;
  e.unstable = stable ? 0 : std::min(e.unstable + 1, 2);
  if (e.low >= 2 || (this->present_ < 0 && e.unstable >= 2))
    this->present_ = 0;
  else if (mv >= 2600 && e.stable >= (this->present_ == 0 ? 4 : 2))
    this->present_ = 1;
}

bool CoreMatrix::set_power_led(bool enabled) { return !this->is_failed() && bit(this->pm_, PM_POWER, 16, enabled); }

bool CoreMatrix::set_buzzer(bool enabled) {
  if (this->is_failed())
    return false;
  const uint8_t pwm[] = {0, uint8_t(enabled ? 0x88 : 0)};  // PWM3 enable + 2048/4096
  if (enabled && !bit(this->io_, IO_OUT, SOUND, true))
    return false;
  const bool ok = this->io_.write_bytes(PWM3, pwm, 2);
  if (!enabled || !ok)
    return bit(this->io_, IO_OUT, SOUND, false) && ok;
  return true;
}

bool CoreMatrix::matrix_power(bool enabled) { return !this->is_failed() && bit(this->io_, IO_OUT, PANEL, enabled); }

void CoreMatrix::on_shutdown() {
  if (this->is_failed())
    return;
  this->unmount_();
  this->set_buzzer(false);
  this->matrix_power(false);
}
}  // namespace esphome::m5_corematrix
