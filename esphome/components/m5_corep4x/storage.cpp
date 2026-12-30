#include "m5_corep4x.h"
#ifdef USE_SENSOR
#include "esphome/core/log.h"
#include <driver/sdspi_host.h>
#include <esp_vfs_fat.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace esphome::m5_corep4x {

ESPHOME_LOG_TAG(TAG, "m5_corep4x.sd");
static constexpr char MOUNT[] = "/sdcard";
static constexpr float GIB = 1073741824.0f;

void CoreP4X::publish_storage_(float total, float available) {
  if (this->sd_total_sensor_ != nullptr)
    this->sd_total_sensor_->publish_state(total);
  if (this->sd_free_sensor_ != nullptr)
    this->sd_free_sensor_->publish_state(available);
}

void CoreP4X::poll_storage_(uint32_t now) {
  if ((this->sd_total_sensor_ == nullptr && this->sd_free_sensor_ == nullptr) || this->spi_->is_failed())
    return;
  // Only the worker touches the card while BUSY. Publish in the main loop,
  // dropping stale results when the card changed during a slow mount.
  auto job = this->job_.load();
  if (job == Job::BUSY)
    return;
  if (job == Job::DONE) {
    this->job_ = Job::IDLE;
    if (this->want_mount_ && !this->eject_)
      this->publish_storage_(this->total_, this->available_);
  }
  if (this->card_ == nullptr)
    this->eject_ = false;
  if (!this->eject_ && (!this->card_known_ || !this->card_present_))
    return;
  if (this->last_sd_ != 0 && now - this->last_sd_ < (this->eject_ ? 1000U : 30000U))
    return;
  this->last_sd_ = this->eject_ ? 0 : now;
  this->want_mount_ = !this->eject_;
  this->job_ = Job::BUSY;
  if (xTaskCreate(storage_task_, "corep4x_sd", 6144, this, 1, nullptr) != pdPASS) {
    this->job_ = Job::IDLE;
    this->last_sd_ = now;
    this->publish_storage_(NAN, NAN);
    ESP_LOGW(TAG, "Cannot start card worker");
  }
}

void CoreP4X::storage_task_(void *arg) {
  auto *hub = static_cast<CoreP4X *>(arg);
  hub->total_ = hub->available_ = NAN;
  if (hub->want_mount_ && hub->card_ == nullptr) {
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.host_id = hub->spi_->get_interface();
    slot.gpio_cs = static_cast<gpio_num_t>(hub->cs_);
    host.slot = slot.host_id;
    host.max_freq_khz = hub->khz_;
    esp_vfs_fat_mount_config_t options{};
    options.max_files = 3;
    options.format_if_mount_failed = false;
    auto err = esp_vfs_fat_sdspi_mount(MOUNT, &host, &slot, &options, &hub->card_);
    if (err != ESP_OK) {
      hub->card_ = nullptr;
      ESP_LOGW(TAG, "Mount failed: %s", esp_err_to_name(err));
    }
  }
  if (hub->card_ != nullptr) {
    uint64_t total, available;
    if (hub->want_mount_ && esp_vfs_fat_info(MOUNT, &total, &available) == ESP_OK && total && available <= total) {
      hub->total_ = total / GIB;
      hub->available_ = available / GIB;
    } else {
      if (esp_vfs_fat_sdcard_unmount(MOUNT, hub->card_) != ESP_OK)
        ESP_LOGW(TAG, "Unmount failed");
      hub->card_ = nullptr;
    }
  }
  hub->job_ = Job::DONE;
  vTaskDelete(nullptr);
}

}  // namespace esphome::m5_corep4x
#endif
