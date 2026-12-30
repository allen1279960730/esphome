#pragma once
#include "m5_corematrix.h"
#ifdef USE_DISPLAY
#include "esphome/components/display/display_buffer.h"

namespace esphome::m5_corematrix {
class MatrixDisplay final : public display::DisplayBuffer, public i2c::I2CDevice {
 public:
  explicit MatrixDisplay(CoreMatrix *board) : board_(board) {}
  void setup() override;
  void update() override;
  void set_level(float level);
  bool set_hex(const std::string &hex);
  display::DisplayType get_display_type() override { return display::DISPLAY_TYPE_BINARY; }
  float get_setup_priority() const override { return setup_priority::HARDWARE + 10; }

 protected:
  bool flush_();
  int get_width_internal() override { return 16; }
  int get_height_internal() override { return 16; }
  void draw_absolute_pixel_internal(int x, int y, Color color) override;
  CoreMatrix *board_{nullptr};
  uint8_t frame_[33]{};  // RAM start address + two bytes per physical row
  uint8_t duty_{0};
};
}  // namespace esphome::m5_corematrix
#endif
