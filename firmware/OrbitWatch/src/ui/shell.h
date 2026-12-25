#pragma once
#include "widgets.h"

static void draw_notes() {
  const int h = (int)notes.at, dy = h - LCD_H;
  if (open_all(notes)) fill(SHADE_BG);
  else rrect(0, -48, LCD_W, h + 48, 44, SHADE_BG);
  char s[24], b[8];
  time_text(s, sizeof s, f_now);
  battery_text(b, sizeof b);
  text(f_mid, s, X0 + 40, 70 + dy, INK, LEFT), text(f_small, b, X0 + RW - 40, 70 + dy, bat_charging ? OK : DIM, RIGHT);
  text(f_mid, "No notifications", LCD_W / 2, LCD_H / 2 + dy, DIM);
  rrect(LCD_W / 2 - 30, h - 26, 60, 6, 3, OFFC);
}
static void tap_notes(int, int y) {
  if (open_all(notes) && y > 430) sheet_set(notes, 0);
}

struct App {
  const char *name;
  void (*icon)(int x, int y, uint32_t c, uint32_t bg);
  View view;
};
static const App APPS[] = {
    {"Settings", icon_gear, W_SETTINGS},
};
#define APP_N ((int)(sizeof APPS / sizeof APPS[0]))
#define APP_H 110
#define APP_NAME_W (TILE_W - 40)
static_assert(APP_N <= 6, "the grid shows 3 rows: more apps need it to scroll");
static int app_x(int i) { return TILE_X[i % 2]; }
static int app_y(int i) { return 112 + i / 2 * (APP_H + 13); }
static int app_at(int x, int y) {
  for (int i = 0; i < APP_N; i++)
    if (x >= app_x(i) && x < app_x(i) + TILE_W && y >= app_y(i) && y < app_y(i) + APP_H) return i;
  return -1;
}
static void draw_apps() {
  const int top = LCD_H - (int)apps.at;
  if (open_all(apps)) fill(SHADE_BG);
  else rrect(0, top, LCD_W, LCD_H - top + 48, 44, SHADE_BG);
  header("Apps", top);
  for (int i = 0; i < APP_N; i++) {
    const int x = app_x(i), y = app_y(i) + top;
    rrect(x, y, TILE_W, APP_H, 30, PANE);
    APPS[i].icon(x + 38, y + 36, INK, PANE);
    text(f_tile, APPS[i].name, x + 20, y + 82, INK, LEFT);
  }
}
static void tap_apps(int x, int y) {
  if (!open_all(apps)) return;
  if (y < 105) return sheet_set(apps, 0);
  const int i = app_at(x, y);
  if (i >= 0) sheet_set(apps, 0, true), go(APPS[i].view);
}

#define OPEN_Y(i) (152 + (i) * 90)
#define OPEN_X (X0 + RW - 70)
static void draw_open_w() {
  header("Open apps");
  if (!open_n) text(f_mid, "No open apps", LCD_W / 2, LCD_H / 2, DIM);
  for (int i = 0; i < open_n; i++) {
    const int y = OPEN_Y(i), x = X0 + RW - 40;
    const App &a = APPS[opened[i].app];
    const char *at = VIEW_S[opened[i].at];
    rrect(X0, y - 40, RW, 80, 34, PANE);
    a.icon(X0 + 40, y, INK, PANE);
    text(f_tile, a.name, X0 + 74, *at ? y - 14 : y, INK, LEFT);
    if (*at) text(f_small, at, X0 + 74, y + 17, DIM, LEFT);
    circle(x, y, 22, OFFC);
    stroke(x - 7, y - 7, x + 7, y + 7, 2, INK), stroke(x + 7, y - 7, x - 7, y + 7, 2, INK);
  }
}
static void tap_open(int x, int y) {
  for (int i = 0; i < open_n; i++)
    if (abs(y - OPEN_Y(i)) <= 40) return x > OPEN_X ? open_close(i) : go(opened[i].at);
}
