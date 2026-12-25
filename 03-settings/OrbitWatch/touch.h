// touch.h — the FT3168 touch (I2C 0x38, INT GPIO38, reset GPIO9), read by a task of its own, as PopkaStudio does:
// the chip pulls INT for each report (0xA4 = 1: a pulse per report), the interrupt wakes the task, and the task reads it
// at once — so no touch is missed however long the screen takes to draw (before, loop() read it between frames: a quick
// tap that came and went while a frame was drawn was never seen). While a finger is down and no pulse came for 25 ms
// the report is read anyway: a lift is never missed. What it finds goes into a queue: touch_get() in loop().
//   a tap  — the finger lifted within 600 ms, near where it went down;
//   a palm — the chip tells it itself: the gesture register 0x01 = 0x01 (PopkaStudio also wants no fingers; this
//            watch's log showed palms reported with 1 finger as well — they became taps that flipped switches). The touch the palm began is no tap, nor is the palm's edge leaving the glass (a touch that
//            begins within PALM_AFTER_MS of the last palm report).
#pragma once
#include <Wire.h>

#define PIN_SDA 15
#define PIN_SCL 14
#define PIN_TP_RST 9
#define PIN_TP_INT 38
#define TP_ADDR 0x38
#define PALM_AFTER_MS 400  // the palm's own touches as it goes
#define PALM_AGAIN_MS 600  // no palm report this long: the next one is a new palm
#define TAP_MS 400         // held longer: no tap (PopkaStudio's halo_ui.cpp)
#define TAP_SLOP 10        // moved further (px): a drag, no tap (PopkaStudio's)

enum { T_NONE, T_TAP, T_PALM };
struct TouchEv { uint8_t type; int16_t x, y; uint16_t ms; uint8_t fingers; };

static QueueHandle_t tp_q;
static TaskHandle_t tp_task;

static void IRAM_ATTR tp_isr() {
  BaseType_t woke = pdFALSE;
  vTaskNotifyGiveFromISR(tp_task, &woke);
  if (woke) portYIELD_FROM_ISR();
}
static bool tp_write(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(TP_ADDR);
  Wire.write(reg), Wire.write(v);
  return Wire.endTransmission() == 0;
}

static void tp_loop(void *) {
  bool down = false, cut = false, palm = false, mode_set = tp_write(0xA4, 0x01);
  int x = 0, y = 0, x0 = 0, y0 = 0, most = 0;  // most: the most fingers seen in this touch
  uint32_t t0 = 0, palm_ms = 0;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(down ? 25 : 1000));
    uint8_t b[6];  // 0x01 the gesture, 0x02 fingers, 0x03..0x06 the first finger
    Wire.beginTransmission(TP_ADDR);
    Wire.write(0x01);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(TP_ADDR, 6) != 6) continue;  // (asleep: no finger)
    for (int i = 0; i < 6; i++) b[i] = Wire.read();
    if (!mode_set) mode_set = tp_write(0xA4, 0x01);  // (the chip answers now: a finger woke it)
    const uint32_t now = millis();
    const int fingers = (b[2] >> 6) == 1 ? 0 : b[1] & 0x0F;  // (the event "up" (1): lifted, as PopkaStudio reads it)
    static uint8_t g_last;  // (the log: the gesture register as it changes — a palm is 0x01 with no fingers)
    if (b[0] != g_last) Serial.printf("touch: gesture %02X > %02X, fingers %d\n", g_last, b[0], fingers), g_last = b[0];
    TouchEv e = {T_NONE, 0, 0, 0, 0};
    if (b[0] == 0x01) {  // a palm (seen on the watch: often with "1 finger" too — then it was taken for a tap)
      if (!palm || now - palm_ms > PALM_AGAIN_MS) e.type = T_PALM;
      palm = true, palm_ms = now, cut = true;
    } else if (fingers) {
      x = ((b[2] & 0x0F) << 8) | b[3], y = ((b[4] & 0x0F) << 8) | b[5];
      if (!down) x0 = x, y0 = y, t0 = now, most = 0, cut = palm && now - palm_ms < PALM_AFTER_MS;
      most = max(most, fingers), down = true;
    } else if (down) {  // lifted
      down = false;
      // (two or more at once: a hand's edge, not a finger — no tap)
      if (!cut && most < 2 && now - t0 < TAP_MS && abs(x - x0) <= TAP_SLOP && abs(y - y0) <= TAP_SLOP)
        e = {T_TAP, (int16_t)x0, (int16_t)y0, (uint16_t)(now - t0), (uint8_t)most};
      else if (!cut)
        Serial.printf("touch: no tap (%d fingers, %lu ms, moved %d,%d)\n", most, now - t0, x - x0, y - y0);
    }
    if (!fingers && palm && now - palm_ms > PALM_AFTER_MS) palm = false;
    if (e.type) xQueueSend(tp_q, &e, 0);
  }
}

static void touch_begin() {
  Wire.begin(PIN_SDA, PIN_SCL, 400000);
  pinMode(PIN_TP_RST, OUTPUT);
  digitalWrite(PIN_TP_RST, 0), delay(10), digitalWrite(PIN_TP_RST, 1), delay(200);
  tp_q = xQueueCreate(8, sizeof(TouchEv));
  xTaskCreatePinnedToCore(tp_loop, "touch", 4096, nullptr, 5, &tp_task, 0);
  pinMode(PIN_TP_INT, INPUT_PULLUP);
  attachInterrupt(PIN_TP_INT, tp_isr, FALLING);
}

// The next tap or palm (T_NONE: none waiting)
static int touch_get(int &x, int &y) {
  TouchEv e;
  if (xQueueReceive(tp_q, &e, 0) != pdTRUE) return T_NONE;
  x = e.x, y = e.y;
  if (e.type == T_TAP) Serial.printf("touch: tap held %u ms\n", e.ms);
  return e.type;
}
