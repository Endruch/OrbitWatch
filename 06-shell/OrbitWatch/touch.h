// touch.h — the bus task: the FT3168 touch (I2C 0x38, INT GPIO38, reset GPIO9), and everything else on the I2C bus.
// As PopkaStudio does: the chip pulls INT for each report (0xA4 = 1: a pulse per report), the interrupt wakes the task,
// and the task reads it at once — so no touch is missed however long the screen takes to draw. While a finger is down
// and no pulse came for 25 ms the report is read anyway: a lift is never missed.
// The chip's own sleep ("monitor", after ~10 s untouched): it only looks for a finger and reports none until it is
// awake again, so a quick tap or the start of a swipe was gone. 0x89 = 10 (its own is 50) makes it look 5 times as often.
// What it finds — events, in a queue: touch_get() in loop():
//   T_DOWN, T_UP — the finger, for drags (the sheets); T_UP also when the touch ends as a tap or is cut;
//   T_TAP  — the finger lifted within 400 ms, moved TAP_SLOP px at most, one finger (PopkaStudio's rules);
//   T_PALM — the chip tells it itself: the gesture register 0x01 = 0x01 (seen with 0 or 1 "fingers"). The touch the
//            palm began is no tap, nor is the palm's edge leaving the glass (a touch beginning within PALM_AFTER_MS).
// Where the finger is now is not an event: touch_at(). So the queue cannot fill with moves; if loop() stands still so
// long that it fills with taps, the next touch is left out whole — never its DOWN or its UP alone.
// Besides, every 30 s the battery (power.h), and the clock chip when loop() set the time (clock.h).
#pragma once
#include "i2c.h"
#include "clock.h"
#include "power.h"

#define PIN_TP_RST 9
#define PIN_TP_INT 38
#define PALM_AFTER_MS 400  // the palm's own touches as it goes
#define PALM_AGAIN_MS 600  // no palm report this long: the next one is a new palm
#define TAP_MS 400         // held longer: no tap
#define TAP_SLOP 10        // moved further (px): a drag, no tap
#define TP_LOST_MS 500     // a finger down and no answer from the chip this long: taken as lifted
#define TP_EVENTS 32
#define TP_ROOM 4          // a touch's events at most: DOWN, PALM, UP, TAP

enum { T_NONE, T_TAP, T_PALM, T_DOWN, T_UP };
struct TouchEv { uint8_t type, id; int16_t x, y; uint32_t ms; };  // id: which touch (they count up)

static QueueHandle_t tp_q;
static portMUX_TYPE tp_mux = portMUX_INITIALIZER_UNLOCKED;
static TouchEv tp_now;                       // the finger's latest point (tp_mux)
static volatile uint32_t tp_dropped;         // touches left out: the queue was full (the log)
static volatile uint32_t bus_beat_ms;        // the task's last turn

static void IRAM_ATTR tp_isr() {
  BaseType_t woke = pdFALSE;
  xTaskNotifyFromISR(bus_task, BUS_TOUCH, eSetBits, &woke);
  if (woke) portYIELD_FROM_ISR();
}
static void tp_send(uint8_t type, uint8_t id, int x, int y, uint32_t ms) {
  const TouchEv e = {type, id, (int16_t)x, (int16_t)y, ms};
  xQueueSend(tp_q, &e, 0);
}
static bool tp_setup() {  // a pulse per report; the monitor's scan as often as PopkaStudio's
  const bool a = i2c_write1(i2c_tp, 0xA4, 0x01), b = i2c_write1(i2c_tp, 0x89, 10);
  return a && b;
}

static void bus_loop(void *) {
  bool down = false, cut = false, palm = false, ready = tp_setup();
  uint8_t id = 0;
  int x = 0, y = 0, x0 = 0, y0 = 0, most = 0;
  uint32_t t0 = 0, palm_ms = 0, read_ms = 0, power_ms = millis(), quiet_ms = millis();
  {  // (its own sleep: readable only now, right after the reset — PopkaStudio)
    uint8_t m[4] = {};
    const bool ok = i2c_read(i2c_tp, 0x86, m, 4);
    Serial.printf("touch: set up %s; its own sleep: auto %d, after %d s, scan %d / %d (active / monitor), power mode %d%s\n",
                  ready ? "ok" : "FAILED", m[0], m[1], m[2], m[3], i2c_read1(i2c_tp, 0xA5), ok ? "" : " (not read)");
  }
  auto lift = [&](bool may_tap, uint32_t now) {
    down = false;
    if (cut) return;
    tp_send(T_UP, id, x, y, now);
    // (two or more at once: a hand's edge, not a finger — no tap)
    if (may_tap && most < 2 && now - t0 < TAP_MS && abs(x - x0) <= TAP_SLOP && abs(y - y0) <= TAP_SLOP)
      tp_send(T_TAP, id, x0, y0, now);
  };
  for (;;) {
    uint32_t why = 0;
    xTaskNotifyWait(0, UINT32_MAX, &why, pdMS_TO_TICKS(down ? 25 : 1000));
    bus_beat_ms = millis();
    if (why & BUS_RTC) rtc_write_due();
    if (!down && millis() - power_ms > 30000) power_ms = millis(), power_read();
    if (!(why & BUS_TOUCH) && !down) continue;  // (nobody touches it: let the chip sleep)

    uint8_t b[6];  // 0x01 the gesture, 0x02 fingers, 0x03..0x06 the first finger ([event << 6 | x >> 8] x [y >> 8] y)
    bool ok = i2c_read(i2c_tp, 0x01, b, 6);
    if (!ok && (why & BUS_TOUCH)) vTaskDelay(pdMS_TO_TICKS(3)), ok = i2c_read(i2c_tp, 0x01, b, 6);  // (just awake: again)
    const uint32_t now = millis();
    if ((why & BUS_TOUCH) && now - quiet_ms > 9000)
      Serial.printf("touch: the first report after %lu s: %s, fingers %d, at y %d\n", (now - quiet_ms) / 1000,
                    ok ? "read" : "NOT read", ok ? b[1] & 0x0F : -1, ok ? (b[4] & 0x0F) << 8 | b[5] : -1);
    if (why & BUS_TOUCH) quiet_ms = now;
    if (!ok) {
      if (down && now - read_ms > TP_LOST_MS) lift(false, now), Serial.println("touch: no answer, taken as lifted");
      continue;
    }
    read_ms = now;
    if (!ready) ready = tp_setup();
    const int fingers = (b[2] >> 6) == 1 ? 0 : b[1] & 0x0F;  // (the event "up" (1): lifted, as PopkaStudio reads it)
    if (b[0] == 0x01) {  // a palm
      if ((!palm || now - palm_ms > PALM_AGAIN_MS) && uxQueueSpacesAvailable(tp_q) >= (down && !cut ? 2 : TP_ROOM))
        tp_send(T_PALM, id, 0, 0, now);
      if (down && !cut) tp_send(T_UP, id, x, y, now);
      palm = true, palm_ms = now, cut = true;
    } else if (fingers) {
      x = ((b[2] & 0x0F) << 8) | b[3], y = ((b[4] & 0x0F) << 8) | b[5];
      const bool first = !down;
      if (first) {
        id++, x0 = x, y0 = y, t0 = now, most = 0, cut = palm && now - palm_ms < PALM_AFTER_MS;
        if (!cut && uxQueueSpacesAvailable(tp_q) < TP_ROOM) cut = true, tp_dropped = tp_dropped + 1;
      }
      const TouchEv e = {T_NONE, id, (int16_t)x, (int16_t)y, now};
      portENTER_CRITICAL(&tp_mux);
      tp_now = e;
      portEXIT_CRITICAL(&tp_mux);
      if (first && !cut) tp_send(T_DOWN, id, x, y, now);
      most = max(most, fingers), down = true;
    } else if (down) {
      lift(true, now);
    }
    if (!fingers && palm && now - palm_ms > PALM_AFTER_MS) palm = false;
  }
}

static void touch_begin() {  // the last to use the bus in setup(): from here on it is the task's
  pinMode(PIN_TP_RST, OUTPUT);
  digitalWrite(PIN_TP_RST, 0), delay(10), digitalWrite(PIN_TP_RST, 1), delay(200);
  tp_q = xQueueCreate(TP_EVENTS, sizeof(TouchEv));
  xTaskCreatePinnedToCore(bus_loop, "bus", 5120, nullptr, 5, &bus_task, 0);
  pinMode(PIN_TP_INT, INPUT_PULLUP);
  attachInterrupt(PIN_TP_INT, tp_isr, FALLING);
}

static bool touch_get(TouchEv &e) { return xQueueReceive(tp_q, &e, 0) == pdTRUE; }
static TouchEv touch_at() {  // the finger's latest point (id: whose)
  portENTER_CRITICAL(&tp_mux);
  const TouchEv e = tp_now;
  portEXIT_CRITICAL(&tp_mux);
  return e;
}
