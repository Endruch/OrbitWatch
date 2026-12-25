// haptics.h — the vibration motor: a short pulse for a touch, longer patterns for the rest (pairing; later the
// notifications and the calls).
// The motor (Waveshare's schematic, "Motor"): P1 — the power chip's ALDO3, P2 — an NPN transistor (MMBT3904) that GPIO 18
// opens: high, it runs. The pin's 47K to the ground keeps it off while the chip restarts. A plain motor with a weight
// (an ERM, as PopkaStudio has it), no driver chip. The schematic has no diode across it, so no PWM: a touch's strength is
// how long the pulse is. An ERM needs tens of ms to spin up, so a longer pulse is a stronger one.
// ALDO3 is set here at the start: PopkaStudio's firmware switches it off between its buzzes, and the power chip keeps
// that when another firmware is flashed — the motor would then stand still.
// A pulse ends by esp_timer, in its own task: neither a long frame nor loop() standing still makes it longer.
// To use it: haptics_begin() first in setup(); haptics_power() after i2c_begin(), before the bus task starts;
// haptics_poll() in loop() (only the log). The rest is called from loop() and waits for nothing.
#pragma once
#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_timer.h>
#include "i2c.h"

#define PIN_MOTOR 18
#define HAP_MAX_ON 1000  // ms: the motor never runs longer without a pause, whatever is asked
#define HAP_STEPS 16
#define HAP_MV 3300      // ALDO3 (PopkaStudio's kick and its full strength)

enum { HAP_OFF, HAP_LOW, HAP_MID, HAP_HIGH, HAP_LEVELS };
static const char *const HAP_S[HAP_LEVELS] = {"Off", "Low", "Mid", "High"};
static const uint16_t HAP_TOUCH_MS[HAP_LEVELS] = {0, 24, 30, 50};  // (on the watch: 18 is hardly felt, 30 is right)
// Patterns: on, off, on ... in ms
static const uint16_t HAP_NOTIFY[] = {60, 120, 160};
static const uint16_t HAP_CALL[] = {400, 250, 400, 250, 400};

static esp_timer_handle_t hap_timer;
static SemaphoreHandle_t hap_lock;        // all below: loop() and the timer's task
static uint16_t hap_steps[HAP_STEPS];
static int hap_n, hap_i;                  // how many (0: quiet), the one that goes on now
static int64_t hap_due, hap_on_us;        // when it ends; since when the motor runs (0: it does not), µs
static bool hap_soft;                     // a touch's pulse: anything may replace it
static uint32_t hap_ran_us, hap_longest_us;  // since the last line of the log: how long it ran; the longest without a pause
static uint32_t hap_asked, hap_pulses;    // ... what was asked for last (ms of motor), how many times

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
static void hap_step() {  // the step hap_i begins (locked)
  if (hap_i >= hap_n) return hap_quiet();
  const bool on = !(hap_i & 1);
  hap_pin(on);
  const int64_t now = esp_timer_get_time();
  hap_due = now + hap_steps[hap_i] * 1000LL;
  if (on) hap_due = min<int64_t>(hap_due, hap_on_us + HAP_MAX_ON * 1000LL);  // (pulse upon pulse too)
  if (esp_timer_start_once(hap_timer, max<int64_t>(hap_due - now, 1)) != ESP_OK) hap_quiet();  // (no timer: no motor)
}
static void hap_tick(void *) {
  xSemaphoreTake(hap_lock, portMAX_DELAY);
  // (a tick that waited here while loop() began something new is not that one's)
  if (hap_n && esp_timer_get_time() >= hap_due) hap_i++, hap_step();
  xSemaphoreGive(hap_lock);
}
static void hap_start(const uint16_t *steps, int n, bool soft) {
  if (!hap_timer || n < 1) return;
  xSemaphoreTake(hap_lock, portMAX_DELAY);  // (the timer's task holds it for microseconds)
  if (!(soft && hap_n && !hap_soft)) {      // (a touch does not cut a pattern short)
    esp_timer_stop(hap_timer);
    hap_n = min(n, HAP_STEPS), hap_i = 0, hap_soft = soft, hap_asked = 0, hap_pulses++;
    for (int i = 0; i < hap_n; i++) hap_steps[i] = steps[i], hap_asked += i & 1 ? 0 : steps[i];
    hap_step();
  }
  xSemaphoreGive(hap_lock);
}

static void haptics_touch(int level) {  // a touch pressed something: HAP_LOW .. HAP_HIGH; HAP_OFF: nothing
  if (level > HAP_OFF && level < HAP_LEVELS) hap_start(&HAP_TOUCH_MS[level], 1, true);
}
static void haptics_play(const uint16_t *steps, int n) { hap_start(steps, n, false); }  // whatever the touch's level is
static void haptics_buzz(uint16_t ms) { haptics_play(&ms, 1); }
static void haptics_stop() {
  if (!hap_timer) return;
  xSemaphoreTake(hap_lock, portMAX_DELAY);
  esp_timer_stop(hap_timer), hap_quiet();
  xSemaphoreGive(hap_lock);
}

static void haptics_begin() {  // the motor off; and off before every restart the firmware itself asks for
  pinMode(PIN_MOTOR, OUTPUT), digitalWrite(PIN_MOTOR, 0);
  hap_lock = xSemaphoreCreateMutex();
  const esp_timer_create_args_t a = {hap_tick, nullptr, ESP_TIMER_TASK, "haptics", false};
  if (!hap_lock || esp_timer_create(&a, &hap_timer) != ESP_OK) hap_timer = nullptr, Serial.println("haptics: no timer, FAILED");
  esp_register_shutdown_handler(haptics_stop);
}
static void haptics_power() {  // ALDO3: 0x94 bits 4..0 (0.5 V + 0.1 V a step), on by 0x90 bit 2 (the bus's owner only)
  const int v = i2c_read1(i2c_pmu, 0x94), on = i2c_read1(i2c_pmu, 0x90);
  const bool ok = v >= 0 && on >= 0 && i2c_write1(i2c_pmu, 0x94, (v & 0xE0) | (HAP_MV - 500) / 100) &&
                  i2c_write1(i2c_pmu, 0x90, on | 0x04);
  Serial.printf("haptics: the motor's supply %s, %d mV (it was %s, %d mV)\n", ok ? "on" : "FAILED", HAP_MV,
                on >= 0 && on & 0x04 ? "on" : "off", v < 0 ? -1 : 500 + (v & 0x1F) * 100);
}
static void haptics_poll() {  // the log: one line once the motor is quiet again
  if (!hap_pulses || hap_n) return;  // (a look without the lock: a turn later is soon enough)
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
