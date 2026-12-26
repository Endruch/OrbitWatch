#pragma once
#include "themed.h"
#include "widgets.h"

#define CHARGE_MS 5000

static bool charge_on, charge_back;
static uint32_t charge_ms;
static int charge_touch = -1;

#define FILL_STEPS 20
#define FILL_PCT (100 / FILL_STEPS)
#define FILL_LEAST 5
#define FILL_MOST 3600
static uint16_t fill_s[FILL_STEPS];
static void fill_load() {
  if (prefs.getBytes("fill", fill_s, sizeof fill_s) != sizeof fill_s) memset(fill_s, 0, sizeof fill_s);
}
static void fill_save() {
  const Stage was = mark(S_FLASH);
  prefs.putBytes("fill", fill_s, sizeof fill_s);
  mark(was);
}
static void fill_watch() {
  static int last = -1;
  static uint32_t edge;
  static bool timed, fresh;
  const int pct = bat_pct;
  if (!bat_usb || !bat_charging || pct < 0 || pct < last) {
    if (fresh) fresh = false, fill_save();
    return (void)(last = bat_usb && bat_charging ? pct : -1, timed = false);
  }
  if (last < 0) last = pct;
  if (pct == last) return;
  const uint32_t now = millis(), each = (now - edge) / 1000 / (pct - last);
  if (timed && pct - last <= 2 && each >= FILL_LEAST && each <= FILL_MOST)
    for (int p = last; p < pct; p++) {
      uint16_t &s = fill_s[p / FILL_PCT];
      s = s ? (s * 3 + each + 2) / 4 : each, fresh = true;
    }
  if (fresh && (pct == 100 || pct / FILL_PCT != last / FILL_PCT)) fresh = false, fill_save();
  last = pct, edge = now, timed = true;
}
static int fill_left() {
  const int pct = bat_pct;
  if (!bat_usb || !bat_charging || pct < 0 || pct >= 100) return -1;
  uint32_t s = 0;
  for (int p = pct; p < 100; p++) {
    if (!fill_s[p / FILL_PCT]) return -1;
    s += fill_s[p / FILL_PCT];
  }
  return (s + 59) / 60;
}

static void charge_off() {
  if (charge_on) charge_on = false, redraw = true;
}
static void draw_charge() {
  if (themed(SURF_CHARGE)) return fill(BG), themed_draw(SURF_CHARGE, 0);
  const int pct = bat_pct, x = LCD_W / 2, y = 190;
  const uint32_t c = bat_charging ? OK : INK;
  fill(BG);
  rrect(x - 90, y - 48, 172, 96, 24, OFFC), rrect(x - 84, y - 42, 160, 84, 18, BG), rrect(x + 86, y - 16, 8, 32, 4, OFFC);
  if (pct > 0) rrect(x - 78, y - 36, max(24, 148 * pct / 100), 72, 12, c);
  const int bx = x - 4;
  for (int i = 0; i < 2; i++) {
    const float hw = i ? 4 : 9;
    const uint32_t k = i ? INK : BG;
    stroke(bx + 9, y - 26, bx - 13, y + 4, hw, k), stroke(bx - 13, y + 4, bx + 13, y - 4, hw, k), stroke(bx + 13, y - 4, bx - 9, y + 26, hw, k);
  }
  if (pct >= 0) {
    char s[8];
    snprintf(s, sizeof s, "%d", pct);
    const int w = text_w(f_big, s), all = w + 8 + text_w(f_mid, "%");
    text(f_big, s, x - all / 2, 335, INK, LEFT), text(f_mid, "%", x - all / 2 + w + 8, 351, DIM, LEFT);
  }
}
