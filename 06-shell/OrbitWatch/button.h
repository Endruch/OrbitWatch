// button.h — the side button PWR. It goes to the power chip (AXP2101 PWRON: held ~6 s it turns the watch off by itself)
// and, through an inverter, to GPIO10: high while it is held, no pull of ours (PopkaStudio's BOARD.md; Waveshare's
// docs: SYS_OUT). PopkaStudio's code asks the chip for its presses (0x49, every 100 ms, told after the release); the
// pin is used here instead: a press is known as it is made, and nobody has to poll the bus.
// The contacts' bounce: a press counts once the pin has been high for BTN_HIGH_MS on end; the next one only after it
// was low for BTN_LOW_MS. The interrupt notes the edges, so a press made while a frame is drawn is not lost.
#pragma once
#include <Arduino.h>
#include <soc/gpio_struct.h>

#define PIN_BTN 10
#define BTN_HIGH_MS 15
#define BTN_LOW_MS 30

static portMUX_TYPE btn_mux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool btn_high, btn_counted;      // the pin as last seen; this press is counted already
static volatile uint32_t btn_rose, btn_fell;     // the last edges, ms
static volatile uint8_t btn_presses;             // counted, not taken by loop() yet

static void IRAM_ATTR btn_look() {  // (btn_mux held)
  const uint32_t now = millis();
  const bool high = (GPIO.in >> PIN_BTN) & 1;
  if (btn_high && !btn_counted && now - btn_rose >= BTN_HIGH_MS) btn_counted = true, btn_presses = btn_presses + 1;
  if (high == btn_high) return;
  btn_high = high;
  if (!high) btn_fell = now;
  else {
    if (now - btn_fell >= BTN_LOW_MS) btn_counted = false;
    btn_rose = now;
  }
}
static void IRAM_ATTR btn_isr() {
  portENTER_CRITICAL_ISR(&btn_mux);
  btn_look();
  portEXIT_CRITICAL_ISR(&btn_mux);
}
static void button_begin() {
  pinMode(PIN_BTN, INPUT);
  btn_high = btn_counted = digitalRead(PIN_BTN);  // (still held from turning the watch on: not a press)
  attachInterrupt(PIN_BTN, btn_isr, CHANGE);
}
static bool button_get() {  // every loop: true once for each press
  portENTER_CRITICAL(&btn_mux);
  btn_look();
  const bool got = btn_presses > 0;
  if (got) btn_presses = btn_presses - 1;
  portEXIT_CRITICAL(&btn_mux);
  return got;
}
