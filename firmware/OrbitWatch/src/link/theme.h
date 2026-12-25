#pragma once
#include "../faces/store.h"
#include "../settings.h"

#define THEME_VERSION 1

enum ThemeOp : uint8_t { OP_THEME = 0x50, OP_THEME_SET };
enum { TH_BG, TH_PANE, TH_SHADE, TH_OFF, TH_INK, TH_DIM, TH_ACC, TH_TINT, THEME_COLORS };
struct Theme {
  char id[ID_MAX + 1];
  uint8_t rgb[THEME_COLORS][3];
};
static const uint32_t THEME_OWN[THEME_COLORS] = {0x000000, 0x1C1E22, 0x101114, 0x3A3C42, 0xFFFFFF, 0x8A8F98, 0x4C8DFF, 0x1E3358};
static uint32_t pal[THEME_COLORS];
static Theme theme_now, theme_next;
static volatile bool theme_changed;

static void faces_lock();
static void faces_unlock();
static bool link_up(uint8_t ch);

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
static bool theme_op(uint8_t op) { return op == OP_THEME || op == OP_THEME_SET; }
static size_t theme_handle(uint8_t ch, const uint8_t *q, size_t n, uint8_t *out) {
  if (n < 2 || (ch == CH_BLE && !link_up(ch))) return 0;
  Answer a = {out, 0};
  a.u8(q[0] | 0x80), a.u8(q[1]), a.u8(ST_OK);
  const bool put = q[0] == OP_THEME_SET;
  q += 2, n -= 2;
  if (!put) {
    faces_lock();
    const Theme t = theme_next;
    faces_unlock();
    a.u8(THEME_VERSION), a.str(t.id), a.u8(THEME_COLORS);
    for (auto &c : t.rgb)
      for (uint8_t v : c) a.u8(v);
    return a.n;
  }
  Theme t;
  theme_own(t);
  const size_t k = n ? q[0] : 0;
  const bool own = n == 2 && !q[0] && !q[1];
  if (!own) {
    if (n != 2 + k + sizeof t.rgb || q[1 + k] != THEME_COLORS || !id_ok((const char *)q + 1, k)) return a.fail(ST_BAD_REQUEST, ""), a.n;
    memcpy(t.id, q + 1, k), memcpy(t.rgb, q + 2 + k, sizeof t.rgb);
  }
  faces_lock();
  if (memcmp(&t, &theme_next, sizeof t)) theme_next = t, theme_changed = true;
  faces_unlock();
  return a.n;
}
