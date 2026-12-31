#include "esphome/core/defines.h"
#ifdef ESP32P4_RMII_TX_EN
#include <esp_eth_mac_esp.h>
// The native ESPHome IP101 driver uses IDF's evaluation-board RMII defaults.
// Only reroute the two different signals; retain the native PHY, clock and MAC.
extern "C" esp_eth_mac_t *__real_esp_eth_mac_new_esp32(const eth_esp32_emac_config_t *, const eth_mac_config_t *);
extern "C" esp_eth_mac_t *__wrap_esp_eth_mac_new_esp32(const eth_esp32_emac_config_t *cfg,
                                                       const eth_mac_config_t *mac) {
  auto board = *cfg;
  board.emac_dataif_gpio.rmii.tx_en_num = ESP32P4_RMII_TX_EN;
  board.emac_dataif_gpio.rmii.txd0_num = ESP32P4_RMII_TXD0;
  return __real_esp_eth_mac_new_esp32(&board, mac);
}
#endif
