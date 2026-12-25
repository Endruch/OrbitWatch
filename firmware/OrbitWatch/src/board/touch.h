#pragma once
#include "i2c.h"
#include "clock.h"
#include "power.h"

#define PIN_TP_RST 9
#define PIN_TP_INT 38
#define PALM_AFTER_MS 400
#define PALM_AGAIN_MS 600
#define PALM_FORCE 0x18
#define FINGER_FORCE 0x13
#define TAP_MS 400
#define TAP_SLOP 10
#define TP_LOST_MS 500
#define TP_EVENTS 32
#define TP_ROOM 4

enum { T_NONE, T_TAP, T_PALM, T_DOWN, T_UP };
struct TouchEv { uint8_t type, id; int16_t x, y; uint32_t ms; uint8_t force, points; };

static QueueHandle_t tp_q;
static portMUX_TYPE tp_mux = portMUX_INITIALIZER_UNLOCKED;
static TouchEv tp_now;
static volatile uint32_t tp_dropped;
static volatile uint32_t bus_beat_ms;

static void IRAM_ATTR tp_isr() {
  BaseType_t woke = pdFALSE;
  xTaskNotifyFromISR(bus_task, BUS_TOUCH, eSetBits, &woke);
  if (woke) portYIELD_FROM_ISR();
}
static void tp_send(uint8_t type, uint8_t id, int x, int y, uint32_t ms) {
  const TouchEv e = {type, id, (int16_t)x, (int16_t)y, ms, 0, 0};
  xQueueSend(tp_q, &e, 0);
}
static bool tp_setup() {
  const bool a = i2c_write1(i2c_tp, 0xA4, 0x01), b = i2c_write1(i2c_tp, 0x89, 10);
  return a && b;
}

static void bus_loop(void *) {
  bool down = false, cut = false, palm = false, ready = tp_setup();
  uint8_t id = 0;
  int x = 0, y = 0, x0 = 0, y0 = 0, most = 0, force = 0, heavy = 0, gestures = 0;
  uint32_t t0 = 0, palm_ms = 0, read_ms = 0, power_ms = millis(), quiet_ms = millis();
  {
    uint8_t m[4] = {};
    const bool ok = i2c_read(i2c_tp, 0x86, m, 4);
    Serial.printf("touch: set up %s; its own sleep: auto %d, after %d s, scan %d / %d (active / monitor), power mode %d%s\n",
                  ready ? "ok" : "FAILED", m[0], m[1], m[2], m[3], i2c_read1(i2c_tp, 0xA5), ok ? "" : " (not read)");
  }
  auto lift = [&](bool may_tap, uint32_t now) {
    down = false;
    if (cut) return;
    tp_send(T_UP, id, x, y, now);
    if (may_tap && most < 2 && now - t0 < TAP_MS && abs(x - x0) <= TAP_SLOP && abs(y - y0) <= TAP_SLOP)
      tp_send(T_TAP, id, x0, y0, now);
  };
  auto palm_on = [&](uint32_t now) {
    if ((!palm || now - palm_ms > PALM_AGAIN_MS) && uxQueueSpacesAvailable(tp_q) >= (down && !cut ? 2 : TP_ROOM))
      tp_send(T_PALM, id, 0, 0, now);
    if (down && !cut) tp_send(T_UP, id, x, y, now);
    palm = true, palm_ms = now, cut = true;
  };
  auto tell = [&](uint32_t now) {
    if (down && (now - t0 >= TAP_MS || force > FINGER_FORCE))
      Serial.printf("touch: %lu ms, force %d, points %d, gesture %02x%s\n", (unsigned long)(now - t0), force, most, gestures, palm ? ", a palm" : "");
  };
  for (;;) {
    uint32_t why = 0;
    xTaskNotifyWait(0, UINT32_MAX, &why, pdMS_TO_TICKS(down ? 25 : 1000));
    bus_beat_ms = millis();
    if (why & BUS_RTC) rtc_write_due();
    if (!down && millis() - power_ms > 30000) power_ms = millis(), power_read();
    if (!(why & BUS_TOUCH) && !down) continue;

    uint8_t b[6];
    bool ok = i2c_read(i2c_tp, 0x01, b, 6);
    if (!ok && (why & BUS_TOUCH)) vTaskDelay(pdMS_TO_TICKS(3)), ok = i2c_read(i2c_tp, 0x01, b, 6);
    const uint32_t now = millis();
    if ((why & BUS_TOUCH) && now - quiet_ms > 9000)
      Serial.printf("touch: the first report after %lu s: %s, fingers %d, at y %d\n", (now - quiet_ms) / 1000,
                    ok ? "read" : "NOT read", ok ? b[1] & 0x0F : -1, ok ? (b[4] & 0x0F) << 8 | b[5] : -1);
    if (why & BUS_TOUCH) quiet_ms = now;
    if (!ok) {
      if (down && now - read_ms > TP_LOST_MS) tell(now), lift(false, now), Serial.println("touch: no answer, taken as lifted");
      continue;
    }
    read_ms = now;
    if (!ready) ready = tp_setup();
    const int fingers = (b[2] >> 6) == 1 ? 0 : b[1] & 0x0F;
    if (b[0] == 0x01) {
      gestures |= b[0];
      palm_on(now);
    } else if (fingers) {
      x = ((b[2] & 0x0F) << 8) | b[3], y = ((b[4] & 0x0F) << 8) | b[5];
      const bool first = !down;
      if (first) {
        id++, x0 = x, y0 = y, t0 = now, most = force = heavy = gestures = 0, cut = palm && now - palm_ms < PALM_AFTER_MS;
        if (!cut && uxQueueSpacesAvailable(tp_q) < TP_ROOM) cut = true, tp_dropped = tp_dropped + 1;
      }
      const int f = i2c_read1(i2c_tp, 0x80);
      gestures |= b[0], most = max(most, fingers), force = max(force, f), heavy = f >= PALM_FORCE ? heavy + 1 : 0;
      const TouchEv e = {T_NONE, id, (int16_t)x, (int16_t)y, now, (uint8_t)force, (uint8_t)most};
      portENTER_CRITICAL(&tp_mux);
      tp_now = e;
      portEXIT_CRITICAL(&tp_mux);
      if (first && !cut) tp_send(T_DOWN, id, x, y, now);
      down = true;
      if (heavy >= 2) palm_on(now);
    } else if (down) {
      tell(now), lift(true, now);
    }
    if (!fingers && palm && now - palm_ms > PALM_AFTER_MS) palm = false;
  }
}

static void touch_begin() {
  pinMode(PIN_TP_RST, OUTPUT);
  digitalWrite(PIN_TP_RST, 0), delay(10), digitalWrite(PIN_TP_RST, 1), delay(200);
  tp_q = xQueueCreate(TP_EVENTS, sizeof(TouchEv));
  xTaskCreatePinnedToCore(bus_loop, "bus", 5120, nullptr, 5, &bus_task, 0);
  pinMode(PIN_TP_INT, INPUT_PULLUP);
  attachInterrupt(PIN_TP_INT, tp_isr, FALLING);
}

static bool touch_get(TouchEv &e) { return xQueueReceive(tp_q, &e, 0) == pdTRUE; }
static TouchEv touch_at() {
  portENTER_CRITICAL(&tp_mux);
  const TouchEv e = tp_now;
  portEXIT_CRITICAL(&tp_mux);
  return e;
}
