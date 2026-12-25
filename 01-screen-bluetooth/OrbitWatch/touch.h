// touch.h — the FT3168 touch (I2C 0x38, reset GPIO9): read every frame; a tap is reported when the finger lifts
#pragma once
#include <Wire.h>

#define PIN_SDA 15
#define PIN_SCL 14
#define PIN_TP_RST 9
#define TP_ADDR 0x38

static bool tp_down;
static int tp_x, tp_y, tp_x0, tp_y0;

static void touch_begin() {
  Wire.begin(PIN_SDA, PIN_SCL, 400000);
  pinMode(PIN_TP_RST, OUTPUT);
  digitalWrite(PIN_TP_RST, 0), delay(10), digitalWrite(PIN_TP_RST, 1), delay(200);
}

// true once per tap: where it began (tx, ty)
static bool touch_tap(int &tx, int &ty) {
  uint8_t b[5] = {};
  Wire.beginTransmission(TP_ADDR);
  Wire.write(0x02);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(TP_ADDR, 5) != 5) return false;
  for (int i = 0; i < 5; i++) b[i] = Wire.read();
  const bool down = (b[0] & 0x0F) > 0;
  if (down) {
    tp_x = ((b[1] & 0x0F) << 8) | b[2], tp_y = ((b[3] & 0x0F) << 8) | b[4];
    if (!tp_down) tp_x0 = tp_x, tp_y0 = tp_y;
  }
  const bool tap = tp_down && !down && abs(tp_x - tp_x0) < 30 && abs(tp_y - tp_y0) < 30;
  tp_down = down;
  if (tap) tx = tp_x0, ty = tp_y0;
  return tap;
}
