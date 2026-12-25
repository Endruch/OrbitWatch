// diag.h — where loop() is, and how long it stays there. Each part of loop() says its name with mark(). Then:
//   once a second   — loop()'s longest gap, the part that took the most of it, the free heap, what the I2C bus failed at;
//   a freeze        — enableLoopWDT() (the end of setup()): loop() stuck for 5 s restarts the watch with a backtrace in
//                     the log (decode it: xtensa-esp32s3-elf-addr2line -pfiaC -e build/OrbitWatch.ino.elf ADDRESSES);
//   the start after — the part it was in, kept over the restart in the RTC memory: seen even if no computer listened.
#pragma once
#include <Arduino.h>
#include <esp_system.h>
#include <esp_heap_caps.h>

enum Stage : uint8_t { S_SETUP, S_REST, S_TOUCH, S_BT, S_KEYS, S_CLOCK, S_SCREEN, S_DRAW, S_TE, S_SPI, S_FLASH, S_LOG, S_COUNT };
static const char *const STAGE_S[S_COUNT] = {"setup", "rest", "touch events", "bluetooth", "player keys", "clock, battery",
                                             "screen on / off", "drawing", "waiting for TE", "waiting for the SPI",
                                             "saving to flash", "log"};
#define DIAG_MAGIC 0x0B17DA60
static RTC_NOINIT_ATTR struct { uint32_t magic, stage, up_s; } diag_rtc;  // (kept over a restart, not over a power-off)

static uint32_t diag_at;               // when the part it is in began, µs
static uint32_t diag_us[S_COUNT];      // this turn of loop(), by part
static uint32_t diag_turn;             // when this turn began, µs
static uint32_t diag_worst, diag_part_us;  // the longest turn since the last line; its longest part
static uint8_t diag_part;

static Stage mark(Stage s) {  // from here on loop() is in s; what it was in before
  const uint32_t now = micros();
  const Stage was = (Stage)diag_rtc.stage;
  if (was < S_COUNT) diag_us[was] += now - diag_at;
  diag_at = now, diag_rtc.stage = s;
  return was;
}

static const char *reset_name(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_SW: return "restart";
    case ESP_RST_PANIC: return "a crash";
    case ESP_RST_INT_WDT: return "the interrupt watchdog";
    case ESP_RST_TASK_WDT: return "the watchdog: a freeze";
    case ESP_RST_WDT: return "another watchdog";
    case ESP_RST_BROWNOUT: return "the voltage fell";
    case ESP_RST_USB: return "USB";
    default: return "other";
  }
}
static char diag_boot[112];  // (said again 5 s on: the computer may not have been listening at the start)
static void diag_begin() {
  const esp_reset_reason_t why = esp_reset_reason();
  const bool kept = diag_rtc.magic == DIAG_MAGIC && diag_rtc.stage < S_COUNT && why != ESP_RST_POWERON;
  if (kept) snprintf(diag_boot, sizeof diag_boot, "boot: after %s; it was in \"%s\", %lu s after its start",
                     reset_name(why), STAGE_S[diag_rtc.stage], diag_rtc.up_s);
  else snprintf(diag_boot, sizeof diag_boot, "boot: after %s", reset_name(why));
  Serial.println(diag_boot);
  diag_rtc.magic = DIAG_MAGIC, diag_rtc.stage = S_SETUP, diag_rtc.up_s = 0;
  diag_at = diag_turn = micros();
}

static void diag_loop() {  // the first thing in loop()
  mark(S_LOG);
  const uint32_t now = micros(), turn = now - diag_turn;
  if (turn > diag_worst) {
    diag_worst = turn, diag_part = S_REST, diag_part_us = 0;
    for (int i = 0; i < S_COUNT; i++)
      if (diag_us[i] > diag_part_us) diag_part = i, diag_part_us = diag_us[i];
  }
  memset(diag_us, 0, sizeof diag_us), diag_turn = now;
  static uint32_t said;
  static bool again;
  if (millis() - said < 1000) return;
  said = millis(), diag_rtc.up_s = said / 1000;
  if (!again && said > 5000) again = true, Serial.println(diag_boot);
  Serial.printf("loop: longest gap %lu ms (%s %lu); heap %u, least %u\n", diag_worst / 1000, STAGE_S[diag_part],
                diag_part_us / 1000, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
  diag_worst = 0;
}
