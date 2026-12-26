#pragma once
#include <Arduino.h>
struct EmuChip;
typedef int i2c_master_bus_handle_t;
typedef EmuChip *i2c_master_dev_handle_t;
struct i2c_master_bus_config_t {
  int i2c_port;
  gpio_num_t sda_io_num, scl_io_num;
  int clk_source, glitch_ignore_cnt;
  struct { int enable_internal_pullup; } flags;
};
struct i2c_device_config_t { int dev_addr_length, device_address, scl_speed_hz; };
enum { I2C_NUM_0, I2C_CLK_SRC_DEFAULT, I2C_ADDR_BIT_LEN_7 };
inline esp_err_t i2c_new_master_bus(const i2c_master_bus_config_t *, i2c_master_bus_handle_t *) { return ESP_OK; }
inline esp_err_t i2c_master_bus_reset(i2c_master_bus_handle_t) { return ESP_OK; }
inline esp_err_t i2c_master_bus_rm_device(i2c_master_dev_handle_t) { return ESP_OK; }
esp_err_t i2c_master_bus_add_device(i2c_master_bus_handle_t, const i2c_device_config_t *, i2c_master_dev_handle_t *);
esp_err_t i2c_master_transmit(i2c_master_dev_handle_t, const uint8_t *, size_t, int);
esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t, const uint8_t *, size_t, uint8_t *, size_t, int);
