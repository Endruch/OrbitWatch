#pragma once
#include "i2c.h"

#define MIC_ADDR 0x40
#define IMU_ADDR 0x6B

static bool i2c_once(uint16_t addr, const uint8_t (*w)[2], int n) {
  i2c_device_config_t dc = {};
  dc.dev_addr_length = I2C_ADDR_BIT_LEN_7, dc.device_address = addr, dc.scl_speed_hz = 400000;
  i2c_master_dev_handle_t h = nullptr;
  if (i2c_master_bus_add_device(i2c_bus, &dc, &h) != ESP_OK) return false;
  bool ok = true;
  for (int i = 0; i < n; i++) ok = i2c_write1(h, w[i][0], w[i][1]) && ok;
  i2c_master_bus_rm_device(h);
  return ok;
}
static bool mic_power(bool on) {
  const uint8_t ch = on ? 0x00 : 0xFF;
  const uint8_t w[][2] = {{0x47, ch}, {0x48, ch}, {0x49, ch}, {0x4A, ch}, {0x4B, 0xFF}, {0x4C, 0xFF},
                          {0x01, (uint8_t)(on ? 0x20 : 0x7F)}, {0x06, (uint8_t)(on ? 0x00 : 0x07)}};
  return i2c_once(MIC_ADDR, w, 8);
}
static bool imu_off() {
  static const uint8_t W[][2] = {{0x08, 0x00}, {0x02, 0x41}};
  return i2c_once(IMU_ADDR, W, 2);
}
static bool rails_lean() {
  const int uvp = i2c_read1(i2c_pmu, 0x23), dc = i2c_read1(i2c_pmu, 0x80), ldo = i2c_read1(i2c_pmu, 0x90), ldo2 = i2c_read1(i2c_pmu, 0x91);
  if (uvp < 0 || dc < 0 || ldo < 0 || ldo2 < 0) return false;
  if (!i2c_write1(i2c_pmu, 0x23, uvp & ~0x0E) || i2c_read1(i2c_pmu, 0x23) != (uvp & ~0x0E)) return false;
  const bool ok = i2c_write1(i2c_pmu, 0x80, (dc & ~0x1E) | 0x01) && i2c_write1(i2c_pmu, 0x90, (ldo & 0x04) | 0x03) &&
                  i2c_write1(i2c_pmu, 0x91, ldo2 & ~0x01);
  Serial.printf("rails: DCDC %02x to %02x, LDO %02x %02x to %02x %02x\n", dc, i2c_read1(i2c_pmu, 0x80), ldo, ldo2,
                i2c_read1(i2c_pmu, 0x90), i2c_read1(i2c_pmu, 0x91));
  return ok;
}
static void rails_begin() {
  const bool rails = rails_lean(), mic = mic_power(false), imu = imu_off();
  Serial.printf("rails: unused %s, microphones %s, motion sensor %s\n", rails ? "off" : "FAILED", mic ? "off" : "FAILED", imu ? "off" : "FAILED");
}
