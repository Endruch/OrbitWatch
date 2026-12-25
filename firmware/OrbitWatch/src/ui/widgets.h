#pragma once
#include "../board/clock.h"
#include "../board/power.h"
#include "../link/theme.h"
#include "state.h"

#define BG pal[TH_BG]
#define INK pal[TH_INK]
#define DIM pal[TH_DIM]
#define ACC pal[TH_ACC]
#define TINT pal[TH_TINT]
#define OK 0x34C759
#define BAD 0xFF453A
#define PANE pal[TH_PANE]
#define OFFC pal[TH_OFF]
#define SHADE_BG pal[TH_SHADE]
#define X0 28
#define RW (LCD_W - 2 * X0)
#define TILE_W 169
#define TILE_H 134
static const int TILE_X[2] = {X0, X0 + TILE_W + 16}, TILE_Y[2] = {112, 258};

static void name_fit(char *s, const Font &f, int w) { text_cut(s, strlen(s) + 1, f, w); }
static void text_in(const Font &f, const char *s, int x, int y, int room, uint32_t c, int align = CENTER) {
  static const Font *const SMALLER[] = {&f_mid, &f_tile, &f_small};
  int i = &f == &f_mid ? 0 : &f == &f_tile ? 1 : 2;
  while (i < 2 && text_w(*SMALLER[i], s) > room) i++;
  if (text_w(*SMALLER[i], s) <= room) return text(*SMALLER[i], s, x, y, c, align);
  char cut[96];
  strlcpy(cut, s, sizeof cut), cut[utf8_fit(cut, sizeof cut - 1)] = 0;
  text_cut(cut, sizeof cut, *SMALLER[i], room, "…");
  text(*SMALLER[i], cut, x, y, c, align);
}
static void cross(int x, int y, int r, int half, uint32_t bg, uint32_t c) {
  circle(x, y, r, bg);
  stroke(x - half, y - half, x + half, y + half, 2, c), stroke(x + half, y - half, x - half, y + half, 2, c);
}
static void button(int y, const char *s, uint32_t c, uint32_t ink = 0x000000) {
  rrect(45, y - 36, 320, 72, 36, c);
  text_in(f_mid, s, LCD_W / 2, y, 280, ink);
}
static void chevron(int x, int y, bool left, uint32_t c) {
  const int d = left ? 1 : -1;
  stroke(x + 6 * d, y - 11, x - 5 * d, y, 2.5f, c), stroke(x - 5 * d, y, x + 6 * d, y + 11, 2.5f, c);
}
static void header(const char *s, int dy = 0) {
  chevron(62, 72 + dy, true, INK);
  text_in(f_mid, s, LCD_W / 2, 72 + dy, 240, INK);
}
static void toggle(int xr, int y, bool on) {
  rrect(xr - 64, y - 18, 64, 36, 18, on ? ACC : OFFC);
  circle(on ? xr - 18 : xr - 46, y, 14, INK);
}
static void row(int y, const char *label, const char *value = nullptr, bool more = false, int kept = 0) {
  rrect(X0, y - 34, RW, 68, 34, PANE);
  int xr = X0 + RW - 28;
  if (more) chevron(xr - 4, y, false, DIM), xr -= 26;
  if (value) text_in(f_small, value, xr, y, RW / 2, DIM, RIGHT), kept = X0 + RW - xr + min(text_w(f_small, value), RW / 2) + 14;
  text_in(f_mid, label, X0 + 22, y, RW - 22 - kept, INK, LEFT);
}
static void row_toggle(int y, const char *label, bool on) { row(y, label, nullptr, false, 92), toggle(X0 + RW - 14, y, on); }
static void stepper(int y, const char *label, const char *value) {
  row(y, label, nullptr, false, X0 + RW - 190);
  circle(222, y, 24, OFFC), text(f_mid, "-", 222, y - 2, INK);
  text_in(f_mid, value, 290, y, 84, INK);
  circle(358, y, 24, OFFC), text(f_mid, "+", 358, y, INK);
}
static void chips(int y, int n, const char *const *s, int sel) {
  const int w = (RW - (n - 1) * 8) / n;
  for (int i = 0; i < n; i++) {
    const int x = X0 + i * (w + 8);
    rrect(x, y - 28, w, 56, 28, i == sel ? ACC : PANE);
    text_in(f_small, s[i], x + w / 2, y, w - 8, i == sel ? 0x000000 : INK);
  }
}
static void chips(int y, int n, const Word *w, int sel) {
  const char *s[4];
  for (int i = 0; i < n; i++) s[i] = tr(w[i]);
  chips(y, n, s, sel);
}
static int chip_at(int x, int n) { return constrain((x - X0) * n / RW, 0, n - 1); }

static void icon_sun(int x, int y, uint32_t c) {
  circle(x, y, 8, c);
  for (int i = 0; i < 8; i++) {
    const float a = i * (float)PI / 4;
    stroke(x + cosf(a) * 12, y + sinf(a) * 12, x + cosf(a) * 16, y + sinf(a) * 16, 2, c);
  }
}
static void icon_clock(int x, int y, uint32_t c, uint32_t bg) {
  ring(x, y, 15, 3, c, bg);
  stroke(x, y, x, y - 8, 2, c), stroke(x, y, x + 6, y + 3, 2, c);
}
static void icon_gear(int x, int y, uint32_t c, uint32_t bg) {
  for (int i = 0; i < 8; i++) {
    const float a = i * (float)PI / 4;
    stroke(x, y, x + cosf(a) * 13, y + sinf(a) * 13, 3, c);
  }
  circle(x, y, 11, c), circle(x, y, 5, bg);
}

static void time_text(char *s, int n, const tm &t) {
  if (set.h24) snprintf(s, n, "%02d:%02d", t.tm_hour, t.tm_min);
  else snprintf(s, n, "%d:%02d", t.tm_hour % 12 ? t.tm_hour % 12 : 12, t.tm_min);
}
static void battery_text(char *s, int n) {
  if (bat_pct < 0) snprintf(s, n, "--");
  else snprintf(s, n, "%d%%", bat_pct);
}
