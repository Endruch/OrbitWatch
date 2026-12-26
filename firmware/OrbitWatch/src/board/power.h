#pragma once
#include "i2c.h"

#define POWER_MS 200
#define GAUGE_MS 30000
#define TOP_UP_PCT 90

static volatile int bat_pct = -1, bat_mv;
static volatile bool bat_charging, bat_usb;

static bool charge_state(int s0, int s1, int pct) {
  return ((s1 >> 5) & 3) == 1 || ((s0 & 0x20) && pct >= TOP_UP_PCT);
}
static void power_read() {
  const int s0 = i2c_read1(i2c_pmu, 0x00), s1 = i2c_read1(i2c_pmu, 0x01), p = i2c_read1(i2c_pmu, 0xA4);
  if (s0 < 0 || s1 < 0 || p < 0) return;
  uint8_t v[2];
  if (i2c_read(i2c_pmu, 0x34, v, 2)) bat_mv = (v[0] & 0x3F) << 8 | v[1];
  bat_usb = s0 & 0x20, bat_pct = (s0 & 0x08) && p <= 100 ? p : -1, bat_charging = charge_state(s0, s1, bat_pct);
}
static void power_poll() {
  static uint32_t at, gauge_at;
  static int seen = -1;
  const uint32_t now = millis();
  if (now - at < POWER_MS - 20) return;
  at = now;
  const int s0 = i2c_read1(i2c_pmu, 0x00), s1 = i2c_read1(i2c_pmu, 0x01);
  if (s0 < 0 || s1 < 0) return;
  const int usb = (s0 & 0x20) != 0;
  const bool plug = usb != bat_usb && usb == seen, charge = charge_state(s0, s1, bat_pct) != bat_charging && usb == bat_usb;
  seen = usb;
  if (!plug && !charge && now - gauge_at < GAUGE_MS) return;
  if (usb != bat_usb && !plug) return;
  gauge_at = now, power_read();
  if (plug || charge)
    Serial.printf("power: USB %s, %s, battery %d %%\n", bat_usb ? "in" : "out", bat_charging ? "charging" : "not charging", bat_pct);
}
static void power_begin() {
  const int g = i2c_read1(i2c_pmu, 0x18);
  if (g >= 0 && !(g & 0x08)) i2c_write1(i2c_pmu, 0x18, g | 0x08);
  const int a = i2c_read1(i2c_pmu, 0x30);
  if (a >= 0 && !(a & 0x01)) i2c_write1(i2c_pmu, 0x30, a | 0x01);
  power_read();
  Serial.printf("power: battery %d %%, %d mV%s%s\n", bat_pct, bat_mv, bat_charging ? ", charging" : "", bat_usb ? ", USB" : "");
}
