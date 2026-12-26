#pragma once
#include "driver/sdspi_host.h"
struct esp_vfs_fat_sdmmc_mount_config_t { bool format_if_mount_failed; int max_files; };
inline esp_err_t esp_vfs_fat_sdspi_mount(const char *, const sdmmc_host_t *, const sdspi_device_config_t *, const esp_vfs_fat_sdmmc_mount_config_t *, sdmmc_card_t **c) {
  static sdmmc_card_t card;
  if (mkdir(emu_file("sd").c_str(), 0755) && errno != EEXIST) return ESP_FAIL;
  return *c = &card, ESP_OK;
}
inline esp_err_t esp_vfs_fat_sdcard_unmount(const char *, sdmmc_card_t *) { return ESP_OK; }
