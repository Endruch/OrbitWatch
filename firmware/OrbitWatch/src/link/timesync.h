#pragma once
#include "../board/clock.h"
#include "../faces/store.h"
#include "../settings.h"

#define TIME_FROM 1735689600u
#define TIME_TO 4102444800u
#define TIME_AFTER_MS 3000
#define TIME_EVERY_MS (6 * 3600 * 1000u)

enum TimeOp : uint8_t { OP_TIME = 0x30, OP_TIME_ASK };
static volatile uint32_t time_synced;
static volatile bool time_changed;

static bool link_send(uint8_t ch, const uint8_t *b, size_t n);
static bool link_up(uint8_t ch);
static void cts_ask();

static bool time_fine(uint32_t s, uint32_t ms) { return s >= TIME_FROM && s < TIME_TO && ms < 1000; }
static bool time_take(uint32_t s, uint32_t ms, const char *from) {
  if (!set.sync || !time_fine(s, ms)) return false;
  Serial.printf("clock: the time from %s\n", from);
  clock_put(s, ms * 1000);
  time_synced = s, time_changed = true;
  return true;
}
static bool time_op(uint8_t op) { return op == OP_TIME; }
static size_t time_handle(uint8_t ch, const uint8_t *q, size_t n, uint8_t *out) {
  if (n < 2 || (ch == CH_BLE && !link_up(ch))) return 0;
  Answer a = {out, 0};
  a.u8(q[0] | 0x80), a.u8(q[1]), a.u8(ST_OK);
  const uint32_t s = n == 8 ? get32(q + 2) : 0, ms = n == 8 ? q[6] | q[7] << 8 : 0;
  if (!time_fine(s, ms)) a.fail(ST_BAD_REQUEST, "");
  else a.u8(time_take(s, ms, ch == CH_USB ? "the USB" : "the phone"));
  return a.n;
}

static void time_ask() {
  const uint8_t b[2] = {OP_TIME_ASK, 0};
  link_send(CH_BLE, b, 2);
  cts_ask();
}
static void time_poll() {
  static bool on;
  static uint32_t at, wait;
  if (!set.sync || !link_up(CH_BLE)) return (void)(on = false);
  if (!on) on = true, at = millis(), wait = TIME_AFTER_MS;
  if (millis() - at < wait) return;
  at = millis(), wait = TIME_EVERY_MS;
  time_ask();
}
