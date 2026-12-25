// power.h — the battery, from the AXP2101 power chip (I2C 0x34), as PopkaStudio reads it: its fuel gauge (0xA4, the
// percent; turned on by bit 3 of 0x18), charging (0x01 bits 6..5 = 1), USB (0x00 bit 5). Read every 30 s.
#pragma once
#include "i2c.h"

#define PMU_ADDR 0x34
static int bat_pct = -1;          // -1: not known
static bool bat_charging, bat_usb;

static void power_poll(bool now = false) {
  static uint32_t at;
  if (!now && millis() - at < 30000) return;
  at = millis();
  const int s0 = i2c_read1(PMU_ADDR, 0x00), s1 = i2c_read1(PMU_ADDR, 0x01), p = i2c_read1(PMU_ADDR, 0xA4);
  if (s0 < 0 || s1 < 0 || p < 0) return;
  bat_usb = s0 & 0x20, bat_charging = ((s1 >> 5) & 3) == 1, bat_pct = p <= 100 ? p : -1;
}
static void power_begin() {
  i2c_begin();
  const int g = i2c_read1(PMU_ADDR, 0x18);
  if (g >= 0 && !(g & 0x08)) i2c_write1(PMU_ADDR, 0x18, g | 0x08);  // (the fuel gauge on)
  power_poll(true);
  Serial.printf("power: battery %d %%%s%s\n", bat_pct, bat_charging ? ", charging" : "", bat_usb ? ", USB" : "");
}
