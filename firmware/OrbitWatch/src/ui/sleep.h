#pragma once
#include "screens.h"

#define FADE_MS 200

static void sleep_now() {
  if (screen != AWAKE) return;
  screen = FADING, fade_ms = millis(), drag_cancel(), haptics_stop();
}
static void wake() {
  active_ms = millis();
  if (screen == FADING) screen = AWAKE, lcd_dim(lcd_level), redraw = true;
  else if (screen == ASLEEP) screen = WAKING;
}
static void screen_poll() {
  if (screen == FADING) {
    const int left = FADE_MS - (int)(millis() - fade_ms);
    if (left > 0) return lcd_dim(lcd_level * left / FADE_MS);
    lcd_dim(0), lcd_sleep(), screen = ASLEEP;
    face_now();
    Serial.println("screen: asleep");
  } else if (screen == WAKING && lcd_wake() && (!face_asked || millis() - active_ms > 250)) {
    screen = AWAKE;
    draw(), redraw = false;
    lcd_dim(lcd_level);
    Serial.println("screen: awake");
  }
}
static void idle_poll() {
  const uint32_t idle_s = SLEEP_V[set.sleep];
  const bool busy = pairing_shown();
  if (idle_s && !busy && drag == DRAG_NONE && millis() - active_ms > idle_s * 1000) sleep_now();
  if (busy) active_ms = millis();
}
