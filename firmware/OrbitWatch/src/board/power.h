#pragma once
#include "i2c.h"

static volatile int bat_pct = -1;
static volatile bool bat_charging, bat_usb;

static void power_read() {
  const int s0 = i2c_read1(i2c_pmu, 0x00), s1 = i2c_read1(i2c_pmu, 0x01), p = i2c_read1(i2c_pmu, 0xA4);
  if (s0 < 0 || s1 < 0 || p < 0) return;
  bat_usb = s0 & 0x20, bat_charging = ((s1 >> 5) & 3) == 1, bat_pct = (s0 & 0x08) && p <= 100 ? p : -1;
}
static void power_begin() {
  const int g = i2c_read1(i2c_pmu, 0x18);
  if (g >= 0 && !(g & 0x08)) i2c_write1(i2c_pmu, 0x18, g | 0x08);
  power_read();
  Serial.printf("power: battery %d %%%s%s\n", bat_pct, bat_charging ? ", charging" : "", bat_usb ? ", USB" : "");
}
