#pragma once
#include "screens.h"

#define FADE_MS 200
#define FADE_AOD_MS 500
#define AOD_LEVEL 24

static int fade_ms_all = FADE_MS;
static bool fade_half;
static void sleep_now(bool quick, bool through) {
  if (screen != AWAKE) return;
  fade_aod = set.aod, fade_through = through || view != HOME || side != 0 || out(notes) || out(apps);
  fade_ms_all = fade_aod && !quick ? FADE_AOD_MS : FADE_MS;
  fade_half = false, screen = FADING, fade_ms = millis(), drag_cancel(), haptics_stop();
}
static void wake() {
  active_ms = millis(), bt_near();
  if (screen == FADING || screen == AMBIENT) {
    if (screen == AMBIENT) Serial.println("screen: awake");
    screen = AWAKE, aod_k = 0, lcd_dim(lcd_level), redraw = true;
  } else if (screen == ASLEEP) screen = WAKING;
}
static bool screen_lit() { return screen == AWAKE || screen == AMBIENT || (screen == FADING && fade_aod && !fade_through); }
static void fade_to_aod() {
  const float k = min(1.0f, (int)(millis() - fade_ms) / (float)fade_ms_all), low = min<int>(lcd_level, AOD_LEVEL);
  if (fade_through && k < 0.5f) return lcd_dim(lroundf(lcd_level * (1 - 2 * k) * (1 - 2 * k)));
  if (fade_through) fade_through = false, fade_half = true, lcd_dim(0), face_now();
  aod_k = fade_half ? 1 : k;
  lcd_dim(lroundf(fade_half ? low * (2 * k - 1) : lcd_level * powf(low / lcd_level, k)));
  redraw = true;
  if (k < 1) return;
  screen = AMBIENT;
  Serial.printf("screen: always on, level %d\n", (int)low);
}
static void screen_poll() {
  if (screen == FADING && fade_aod) return fade_to_aod();
  if (screen == FADING) {
    const int left = FADE_MS - (int)(millis() - fade_ms);
    if (left > 0) return lcd_dim(lcd_level * left / FADE_MS);
    lcd_dim(0), lcd_sleep(), screen = ASLEEP;
    face_now();
    Serial.println("screen: asleep");
  } else if (screen == WAKING && lcd_wake() && !theme_waits() && (!face_asked || millis() - active_ms > 250)) {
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
