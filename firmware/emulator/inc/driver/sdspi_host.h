#pragma once
#include <Arduino.h>
struct sdmmc_card_t { int slot; };
struct sdmmc_host_t { int slot; };
struct sdspi_device_config_t { gpio_num_t gpio_cs; int host_id; };
#define SDSPI_HOST_DEFAULT() sdmmc_host_t{}
#define SDSPI_DEVICE_CONFIG_DEFAULT() sdspi_device_config_t{}
