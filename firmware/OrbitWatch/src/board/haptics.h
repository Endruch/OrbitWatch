#pragma once
#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_timer.h>
#include "../lang.h"
#include "i2c.h"

#define PIN_MOTOR 18
#define HAP_MAX_ON 1000
#define HAP_STEPS 16
#define HAP_MV 3300

enum { HAP_OFF, HAP_LOW, HAP_MID, HAP_HIGH, HAP_LEVELS };
static const Word HAP_W[HAP_LEVELS] = {L_off, L_low, L_mid, L_high};
static const uint8_t HAP_V[HAP_LEVELS] = {0, 1, 24, 100};
static int hap_level(int percent) {
  int i = HAP_LEVELS - 1;
  while (i && percent < HAP_V[i]) i--;
  return i;
}
static uint16_t hap_ms(int percent) { return percent > 0 ? 24 + (min(percent, 100) - 1) * 26 / 99 : 0; }
static const uint16_t HAP_NOTIFY[] = {60, 120, 160};
static const uint16_t HAP_CALL[] = {400, 250, 400, 250, 400};

static esp_timer_handle_t hap_timer;
static SemaphoreHandle_t hap_lock;
static uint16_t hap_steps[HAP_STEPS];
static int hap_n, hap_i;
static int64_t hap_due, hap_on_us;
static bool hap_soft;
static uint32_t hap_ran_us, hap_longest_us;
static uint32_t hap_asked, hap_pulses;

static void hap_pin(bool on) {
  gpio_set_level((gpio_num_t)PIN_MOTOR, on);
  const int64_t now = esp_timer_get_time();
  if (on && !hap_on_us) hap_on_us = now;
  if (!on && hap_on_us) {
    const uint32_t ran = now - hap_on_us;
    hap_ran_us += ran, hap_longest_us = max(hap_longest_us, ran), hap_on_us = 0;
  }
}
static void hap_quiet() { hap_pin(false), hap_n = 0; }
static void hap_step() {
  if (hap_i >= hap_n) return hap_quiet();
  const bool on = !(hap_i & 1);
  hap_pin(on);
  const int64_t now = esp_timer_get_time();
  hap_due = now + hap_steps[hap_i] * 1000LL;
  if (on) hap_due = min<int64_t>(hap_due, hap_on_us + HAP_MAX_ON * 1000LL);
  if (esp_timer_start_once(hap_timer, max<int64_t>(hap_due - now, 1)) != ESP_OK) hap_quiet();
}
static void hap_tick(void *) {
  xSemaphoreTake(hap_lock, portMAX_DELAY);
  if (hap_n && esp_timer_get_time() >= hap_due) hap_i++, hap_step();
  xSemaphoreGive(hap_lock);
}
static void hap_start(const uint16_t *steps, int n, bool soft) {
  if (!hap_timer || n < 1) return;
  xSemaphoreTake(hap_lock, portMAX_DELAY);
  if (!(soft && hap_n && !hap_soft)) {
    esp_timer_stop(hap_timer);
    hap_n = min(n, HAP_STEPS), hap_i = 0, hap_soft = soft, hap_asked = 0, hap_pulses++;
    for (int i = 0; i < hap_n; i++) hap_steps[i] = steps[i], hap_asked += i & 1 ? 0 : steps[i];
    hap_step();
  }
  xSemaphoreGive(hap_lock);
}

static void haptics_touch(int percent) {
  const uint16_t ms = hap_ms(percent);
  if (ms) hap_start(&ms, 1, true);
}
static void haptics_play(const uint16_t *steps, int n) { hap_start(steps, n, false); }
static void haptics_buzz(uint16_t ms) { haptics_play(&ms, 1); }
static void haptics_stop() {
  if (!hap_timer) return;
  xSemaphoreTake(hap_lock, portMAX_DELAY);
  esp_timer_stop(hap_timer), hap_quiet();
  xSemaphoreGive(hap_lock);
}

static void haptics_begin() {
  pinMode(PIN_MOTOR, OUTPUT), digitalWrite(PIN_MOTOR, 0);
  hap_lock = xSemaphoreCreateMutex();
  const esp_timer_create_args_t a = {hap_tick, nullptr, ESP_TIMER_TASK, "haptics", false};
  if (!hap_lock || esp_timer_create(&a, &hap_timer) != ESP_OK) hap_timer = nullptr, Serial.println("haptics: no timer, FAILED");
  esp_register_shutdown_handler(haptics_stop);
}
static void haptics_power() {
  const int v = i2c_read1(i2c_pmu, 0x94), on = i2c_read1(i2c_pmu, 0x90);
  const bool ok = v >= 0 && on >= 0 && i2c_write1(i2c_pmu, 0x94, (v & 0xE0) | (HAP_MV - 500) / 100) &&
                  i2c_write1(i2c_pmu, 0x90, on | 0x04);
  Serial.printf("haptics: the motor's supply %s, %d mV (it was %s, %d mV)\n", ok ? "on" : "FAILED", HAP_MV,
                on >= 0 && on & 0x04 ? "on" : "off", v < 0 ? -1 : 500 + (v & 0x1F) * 100);
}
static void haptics_poll() {
  if (!hap_pulses || hap_n) return;
  xSemaphoreTake(hap_lock, portMAX_DELAY);
  const uint32_t n = hap_pulses, ran = hap_ran_us, most = hap_longest_us, asked = hap_asked;
  const bool soft = hap_soft, quiet = !hap_n;
  if (quiet) hap_pulses = hap_ran_us = hap_longest_us = 0;
  xSemaphoreGive(hap_lock);
  if (quiet)
    Serial.printf("haptics: %s, asked %lu ms, ran %lu.%lu ms (%lu.%lu without a pause)%s\n", soft ? "touch" : "pattern",
                  (unsigned long)asked, (unsigned long)(ran / 1000), (unsigned long)(ran / 100 % 10),
                  (unsigned long)(most / 1000), (unsigned long)(most / 100 % 10), n > 1 ? ", several in a row" : "");
}
