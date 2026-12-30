#include "m5_corematrix.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "driver/sdspi_host.h"
#include "esp_vfs_fat.h"
#include <cmath>

namespace esphome::m5_corematrix {
static const char *const TAG = "m5_corematrix.sd";
static constexpr const char *MOUNT = "/sdcard";

void CoreMatrix::sd_info_() {
#ifdef USE_SENSOR
  uint64_t total = 0, free = 0;
  const bool ok = this->card_ && esp_vfs_fat_info(MOUNT, &total, &free) == ESP_OK;
  if (this->sd_total_sensor_)
    this->sd_total_sensor_->publish_state(ok ? total / 1048576.0f : NAN);
  if (this->sd_free_sensor_)
    this->sd_free_sensor_->publish_state(ok ? free / 1048576.0f : NAN);
#endif
}

bool CoreMatrix::unmount_() {
  if (this->card_) {
    esp_err_t err = esp_vfs_fat_sdcard_unmount(MOUNT, this->card_);
    if (err != ESP_OK) {
      ESP_LOGW(TAG, "Unmount failed: %s", esp_err_to_name(err));
      return false;
    }
    this->card_ = nullptr;
    this->sd_info_();
  }
  return true;
}

void CoreMatrix::sd_poll_(bool inserted, bool powered) {
  if (inserted != this->last_inserted_) {
    this->last_inserted_ = inserted;
    this->sd_changed_ = millis();
    this->mount_attempted_ = false;
  }
  if (!inserted || !powered) {
    if (this->card_)
      this->unmount_();
    return;
  }
  if (this->card_ || this->mount_attempted_ || millis() - this->sd_changed_ < 250)
    return;
  this->mount_attempted_ = true;  // no blocking retries on damaged / unsupported media
  if (this->spi_->is_failed() || this->spi_->get_interface() != SPI2_HOST) {
    ESP_LOGE(TAG, "microSD needs ESPHome hardware SPI2");
    return;
  }
  // ESPHome owns the bus. Only attach the SD device; never free or reinitialize SPI.
  sdmmc_host_t host = SDSPI_HOST_DEFAULT();
  host.slot = this->spi_->get_interface();
  host.max_freq_khz = this->sd_khz_;
  sdspi_device_config_t dev = SDSPI_DEVICE_CONFIG_DEFAULT();
  dev.host_id = this->spi_->get_interface();
  dev.gpio_cs = static_cast<gpio_num_t>(this->cs_pin_);
  esp_vfs_fat_sdmmc_mount_config_t config{};
  config.format_if_mount_failed = false;
  config.max_files = 4;
  esp_err_t err = esp_vfs_fat_sdspi_mount(MOUNT, &host, &dev, &config, &this->card_);
  if (err != ESP_OK) {
    this->card_ = nullptr;
    ESP_LOGW(TAG, "Mount failed: %s. Check FAT32 media and reinsert the card", esp_err_to_name(err));
  } else {
    ESP_LOGI(TAG, "Mounted %s", MOUNT);
  }
  this->sd_info_();
}
}  // namespace esphome::m5_corematrix
