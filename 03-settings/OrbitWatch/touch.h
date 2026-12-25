// touch.h — the FT3168 touch (I2C 0x38, reset GPIO9), read every loop:
//   a tap — reported when the finger lifts, near where it began;
//   a palm over the screen — the chip tells it itself: a report with the gesture register 0x01 = 0x01 and no fingers
//   (measured for PopkaStudio). The touch the palm began is no tap, and neither is the palm's edge leaving the glass
//   (a touch that begins within PALM_AFTER_MS of the last palm report).
#pragma once
#include <Wire.h>

#define PIN_SDA 15
#define PIN_SCL 14
#define PIN_TP_RST 9
#define TP_ADDR 0x38
#define PALM_AFTER_MS 400  // the palm's own touches as it goes
#define PALM_AGAIN_MS 600  // no palm report this long: the next one is a new palm

enum { T_NONE, T_TAP, T_PALM };

static bool tp_down, tp_void, tp_palm;
static int tp_x, tp_y, tp_x0, tp_y0;
static uint32_t tp_palm_ms;

static void touch_begin() {
  Wire.begin(PIN_SDA, PIN_SCL, 400000);
  pinMode(PIN_TP_RST, OUTPUT);
  digitalWrite(PIN_TP_RST, 0), delay(10), digitalWrite(PIN_TP_RST, 1), delay(200);
}

// T_TAP (tx, ty: where it began), T_PALM (once per palm) or T_NONE
static int touch_poll(int &tx, int &ty) {
  uint8_t b[6] = {};  // 0x01 the gesture, 0x02 fingers, 0x03..0x06 the first finger
  Wire.beginTransmission(TP_ADDR);
  Wire.write(0x01);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(TP_ADDR, 6) != 6) return T_NONE;
  for (int i = 0; i < 6; i++) b[i] = Wire.read();
  const uint32_t now = millis();
  const int fingers = b[1] & 0x0F;
  if (b[0] == 0x01 && !fingers) {  // a palm
    const bool fresh = !tp_palm || now - tp_palm_ms > PALM_AGAIN_MS;
    tp_palm = true, tp_palm_ms = now, tp_void = true;
    return fresh ? T_PALM : T_NONE;
  }
  const bool down = fingers > 0;
  if (down) {
    tp_x = ((b[2] & 0x0F) << 8) | b[3], tp_y = ((b[4] & 0x0F) << 8) | b[5];
    if (!tp_down) tp_x0 = tp_x, tp_y0 = tp_y, tp_void = tp_palm && now - tp_palm_ms < PALM_AFTER_MS;
  }
  const bool tap = tp_down && !down && !tp_void && abs(tp_x - tp_x0) < 30 && abs(tp_y - tp_y0) < 30;
  tp_down = down;
  if (!down && now - tp_palm_ms > PALM_AFTER_MS) tp_palm = false;
  if (tap) tx = tp_x0, ty = tp_y0;
  return tap ? T_TAP : T_NONE;
}
