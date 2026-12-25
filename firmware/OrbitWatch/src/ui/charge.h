#pragma once
#include "widgets.h"

#define CHARGE_MS 5000

static bool charge_on, charge_back;
static uint32_t charge_ms;
static int charge_touch = -1;

static void charge_off() {
  if (charge_on) charge_on = false, redraw = true;
}
static void draw_charge() {
  const int pct = bat_pct, x = LCD_W / 2, y = 165;
  const bool full = pct == 100 && !bat_charging;
  const uint32_t c = bat_charging || full ? OK : INK;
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
    text(f_big, s, x - all / 2, 300, INK, LEFT), text(f_mid, "%", x - all / 2 + w + 8, 316, DIM, LEFT);
  }
  const char *s = bat_charging ? "Charging" : full ? "Charged" : pct < 0 ? "USB" : "";
  text(f_mid, s, x, 392, c);
}
