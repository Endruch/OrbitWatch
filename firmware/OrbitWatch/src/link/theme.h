#pragma once
#include "../faces/store.h"
#include "../settings.h"

struct Theme {
  char id[ID_MAX + 1];
  ThemeColors rgb;
};
static const uint32_t THEME_OWN[THEME_COLORS] = {0x000000, 0x1C1E22, 0x101114, 0x3A3C42, 0xFFFFFF, 0x8A8F98, 0x4C8DFF, 0x1E3358};
static uint32_t pal[THEME_COLORS];
static Theme theme_now, theme_next;
static volatile bool theme_changed;

static void faces_lock();
static void faces_unlock();

static void theme_own(Theme &t) {
  memset(&t, 0, sizeof t);
  for (int i = 0; i < THEME_COLORS; i++)
    for (int k = 0; k < 3; k++) t.rgb[i][k] = THEME_OWN[i] >> (16 - 8 * k);
}
static void theme_paint() {
  for (int i = 0; i < THEME_COLORS; i++) pal[i] = theme_now.rgb[i][0] << 16 | theme_now.rgb[i][1] << 8 | theme_now.rgb[i][2];
}
static void theme_begin() {
  theme_own(theme_now);
  Theme t;
  if (prefs.getBytes("theme", &t, sizeof t) == sizeof t && !t.id[ID_MAX] && id_ok(t.id, strlen(t.id))) theme_now = t;
  theme_next = theme_now;
  theme_paint();
}
static bool theme_poll() {
  if (!theme_changed) return false;
  faces_lock();
  theme_changed = false, theme_now = theme_next;
  faces_unlock();
  theme_paint();
  const Stage was = mark(S_FLASH);
  prefs.putBytes("theme", &theme_now, sizeof theme_now);
  mark(was);
  Serial.printf("theme: %s\n", *theme_now.id ? theme_now.id : "its own");
  return true;
}
static const char *theme_id() { return theme_next.id; }
static void theme_wear(const char *id, const ThemeColors *c) {
  Theme t;
  theme_own(t);
  if (c) strcpy(t.id, id), memcpy(t.rgb, *c, sizeof t.rgb);
  faces_lock();
  if (memcmp(&t, &theme_next, sizeof t)) theme_next = t, theme_changed = true;
  faces_unlock();
}
