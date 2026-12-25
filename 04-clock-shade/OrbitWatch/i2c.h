// i2c.h — the one I2C bus (SDA 15, SCL 14, 400 kHz): the touch (0x38), the clock chip (0x51), the power chip (0x34).
// The touch task (core 0) and loop() (core 1) both use it: each transaction holds i2c_mutex.
#pragma once
#include <Wire.h>

#define PIN_SDA 15
#define PIN_SCL 14
static SemaphoreHandle_t i2c_mutex;

static void i2c_begin() {
  if (i2c_mutex) return;
  i2c_mutex = xSemaphoreCreateMutex();
  Wire.begin(PIN_SDA, PIN_SCL, 400000);
}
struct I2cLock {
  I2cLock() { xSemaphoreTake(i2c_mutex, portMAX_DELAY); }
  ~I2cLock() { xSemaphoreGive(i2c_mutex); }
};
static bool i2c_read(uint8_t dev, uint8_t reg, uint8_t *b, int n) {
  I2cLock l;
  Wire.beginTransmission(dev);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(dev, (uint8_t)n) != n) return false;
  for (int i = 0; i < n; i++) b[i] = Wire.read();
  return true;
}
static bool i2c_write(uint8_t dev, uint8_t reg, const uint8_t *b, int n) {
  I2cLock l;
  Wire.beginTransmission(dev);
  Wire.write(reg);
  for (int i = 0; i < n; i++) Wire.write(b[i]);
  return Wire.endTransmission() == 0;
}
static bool i2c_write1(uint8_t dev, uint8_t reg, uint8_t v) { return i2c_write(dev, reg, &v, 1); }
static int i2c_read1(uint8_t dev, uint8_t reg) {  // -1: no answer
  uint8_t v;
  return i2c_read(dev, reg, &v, 1) ? v : -1;
}
