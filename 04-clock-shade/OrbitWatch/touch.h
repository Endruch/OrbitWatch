// touch.h — the FT3168 touch (I2C 0x38, INT GPIO38, reset GPIO9), read by a task of its own, as PopkaStudio does:
// the chip pulls INT for each report (0xA4 = 1: a pulse per report), the interrupt wakes the task, and the task reads it
// at once — so no touch is missed however long the screen takes to draw. While a finger is down and no pulse came for
// 25 ms the report is read anyway: a lift is never missed. What it finds goes into a queue: touch_get() in loop().
//   T_DOWN, T_MOVE, T_UP — the finger, for drags (the shade); T_UP also when the touch ends as a tap or is cut;
//   T_TAP  — the finger lifted within 400 ms, moved 10 px at most, one finger (PopkaStudio's rules);
//   T_PALM — the chip tells it itself: the gesture register 0x01 = 0x01 (seen with 0 or 1 "fingers"). The touch the
//            palm began is no tap, nor is the palm's edge leaving the glass (a touch beginning within PALM_AFTER_MS).
#pragma once
#include "i2c.h"

#define PIN_TP_RST 9
#define PIN_TP_INT 38
#define TP_ADDR 0x38
#define PALM_AFTER_MS 400  // the palm's own touches as it goes
#define PALM_AGAIN_MS 600  // no palm report this long: the next one is a new palm
#define TAP_MS 400         // held longer: no tap
#define TAP_SLOP 10        // moved further (px): a drag, no tap

enum { T_NONE, T_TAP, T_PALM, T_DOWN, T_MOVE, T_UP };
struct TouchEv { uint8_t type; int16_t x, y; };

static QueueHandle_t tp_q;
static TaskHandle_t tp_task;

static void IRAM_ATTR tp_isr() {
  BaseType_t woke = pdFALSE;
  vTaskNotifyGiveFromISR(tp_task, &woke);
  if (woke) portYIELD_FROM_ISR();
}
static void tp_send(uint8_t type, int x, int y) {
  const TouchEv e = {type, (int16_t)x, (int16_t)y};
  if (xQueueSend(tp_q, &e, 0) != pdTRUE && type != T_MOVE) {  // (full: a lost move is nothing, the rest must arrive)
    TouchEv old;
    xQueueReceive(tp_q, &old, 0), xQueueSend(tp_q, &e, 0);
  }
}

static void tp_loop(void *) {
  bool down = false, cut = false, palm = false, mode_set = i2c_write1(TP_ADDR, 0xA4, 0x01);
  int x = 0, y = 0, x0 = 0, y0 = 0, sx = 0, sy = 0, most = 0;  // sx, sy: where the last T_MOVE said
  uint32_t t0 = 0, palm_ms = 0;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(down ? 25 : 1000));
    uint8_t b[6];  // 0x01 the gesture, 0x02 fingers, 0x03..0x06 the first finger ([event << 6 | x >> 8] x [y >> 8] y)
    if (!i2c_read(TP_ADDR, 0x01, b, 6)) continue;  // (asleep: no finger)
    if (!mode_set) mode_set = i2c_write1(TP_ADDR, 0xA4, 0x01);  // (the chip answers now: a finger woke it)
    const uint32_t now = millis();
    const int fingers = (b[2] >> 6) == 1 ? 0 : b[1] & 0x0F;  // (the event "up" (1): lifted, as PopkaStudio reads it)
    if (b[0] == 0x01) {  // a palm
      if (!palm || now - palm_ms > PALM_AGAIN_MS) tp_send(T_PALM, 0, 0);
      if (down && !cut) tp_send(T_UP, x, y);
      palm = true, palm_ms = now, cut = true;
    } else if (fingers) {
      x = ((b[2] & 0x0F) << 8) | b[3], y = ((b[4] & 0x0F) << 8) | b[5];
      if (!down) {
        x0 = sx = x, y0 = sy = y, t0 = now, most = 0, cut = palm && now - palm_ms < PALM_AFTER_MS;
        if (!cut) tp_send(T_DOWN, x, y);
      } else if (!cut && (abs(x - sx) >= 3 || abs(y - sy) >= 3)) {
        sx = x, sy = y, tp_send(T_MOVE, x, y);
      }
      most = max(most, fingers), down = true;
    } else if (down) {  // lifted
      down = false;
      if (!cut) {
        tp_send(T_UP, x, y);
        // (two or more at once: a hand's edge, not a finger — no tap)
        if (most < 2 && now - t0 < TAP_MS && abs(x - x0) <= TAP_SLOP && abs(y - y0) <= TAP_SLOP) tp_send(T_TAP, x0, y0);
      }
    }
    if (!fingers && palm && now - palm_ms > PALM_AFTER_MS) palm = false;
  }
}

static void touch_begin() {
  i2c_begin();
  pinMode(PIN_TP_RST, OUTPUT);
  digitalWrite(PIN_TP_RST, 0), delay(10), digitalWrite(PIN_TP_RST, 1), delay(200);
  tp_q = xQueueCreate(24, sizeof(TouchEv));
  xTaskCreatePinnedToCore(tp_loop, "touch", 4096, nullptr, 5, &tp_task, 0);
  pinMode(PIN_TP_INT, INPUT_PULLUP);
  attachInterrupt(PIN_TP_INT, tp_isr, FALLING);
}

static bool touch_get(TouchEv &e) { return xQueueReceive(tp_q, &e, 0) == pdTRUE; }
