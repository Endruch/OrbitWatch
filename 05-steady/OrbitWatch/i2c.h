// i2c.h — the one I2C bus (SDA 15, SCL 14, 400 kHz): the touch (0x38), the clock chip (0x51), the power chip (0x34).
// It has one owner, as in PopkaStudio: setup() uses it until the bus task starts (touch.h), from then on only that task.
// loop() takes ready values (the finger, the battery) and leaves a request (the clock's time) — it never waits for the
// bus. Every transaction gives up after 20 ms; a bus that only times out is reset.
#pragma once
#include <driver/i2c_master.h>
#include <esp_log.h>
#include "diag.h"

#define PIN_SDA 15
#define PIN_SCL 14
#define TP_ADDR 0x38
#define RTC_ADDR 0x51
#define PMU_ADDR 0x34
#define I2C_MS 20

static i2c_master_bus_handle_t i2c_bus;
static i2c_master_dev_handle_t i2c_tp, i2c_rtc, i2c_pmu;
static TaskHandle_t bus_task;                       // the owner, once started
enum { BUS_TOUCH = 1, BUS_RTC = 2 };                // what wakes it: the touch chip's pulse; a time to write
static volatile uint32_t i2c_fails, i2c_resets;     // (the log)

static bool i2c_begin() {
  i2c_master_bus_config_t bc = {};
  bc.i2c_port = I2C_NUM_0;
  bc.sda_io_num = (gpio_num_t)PIN_SDA, bc.scl_io_num = (gpio_num_t)PIN_SCL;
  bc.clk_source = I2C_CLK_SRC_DEFAULT, bc.glitch_ignore_cnt = 7;
  bc.flags.enable_internal_pullup = 1;
  if (i2c_new_master_bus(&bc, &i2c_bus) != ESP_OK) return Serial.println("i2c: the bus FAILED"), false;
  esp_log_level_set("i2c.master", ESP_LOG_NONE);  // (failures are counted here)
  auto add = [](uint16_t addr, i2c_master_dev_handle_t *h) {
    i2c_device_config_t dc = {};
    dc.dev_addr_length = I2C_ADDR_BIT_LEN_7, dc.device_address = addr, dc.scl_speed_hz = 400000;
    return i2c_master_bus_add_device(i2c_bus, &dc, h) == ESP_OK;
  };
  const bool ok = add(TP_ADDR, &i2c_tp) && add(RTC_ADDR, &i2c_rtc) && add(PMU_ADDR, &i2c_pmu);
  if (!ok) Serial.println("i2c: the devices FAILED");
  return ok;
}
static bool i2c_done(esp_err_t e) {
  static int timeouts;  // in a row
  if (e == ESP_OK) return timeouts = 0, true;
  i2c_fails = i2c_fails + 1;
  if (e != ESP_ERR_TIMEOUT) timeouts = 0;  // (no answer from one chip: the bus itself is well)
  else if (++timeouts >= 3) timeouts = 0, i2c_resets = i2c_resets + 1, i2c_master_bus_reset(i2c_bus);
  return false;
}
static bool i2c_read(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *b, int n) {
  return dev && i2c_done(i2c_master_transmit_receive(dev, &reg, 1, b, n, I2C_MS));
}
static bool i2c_write(i2c_master_dev_handle_t dev, uint8_t reg, const uint8_t *b, int n) {  // (n: 7 at most)
  uint8_t w[8] = {reg};
  if (!dev || n > 7) return false;
  memcpy(w + 1, b, n);
  return i2c_done(i2c_master_transmit(dev, w, n + 1, I2C_MS));
}
static bool i2c_write1(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t v) { return i2c_write(dev, reg, &v, 1); }
static int i2c_read1(i2c_master_dev_handle_t dev, uint8_t reg) {  // -1: no answer
  uint8_t v;
  return i2c_read(dev, reg, &v, 1) ? v : -1;
}
