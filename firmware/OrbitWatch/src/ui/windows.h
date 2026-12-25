#pragma once
#include "../board/display.h"
#include "../link/timesync.h"
#include "calls.h"
#include "widgets.h"

#define HAPTICS_Y 440

static const char *bt_word() {
  switch (st) {
    case CONNECTED: return "Connected";
    case CONNECTING: return "Connecting";
    case WAITING: return "Waiting";
    case PAIRING: case CONFIRM: return "Pairing";
    case BT_OFF: return "Off";
    default: return "Not paired";
  }
}
static void tile(int k, const char *title, const char *value, bool on) {
  const int x = TILE_X[k % 2], y = TILE_Y[k / 2];
  const uint32_t bg = on ? 0x1E3358 : PANE;
  rrect(x, y, TILE_W, TILE_H, 30, bg);
  const int ix = x + 38, iy = y + 38;
  switch (k) {
    case 0: icon_sun(ix, iy, INK); break;
    case 1: icon_bt(ix, iy, on ? ACC : INK); break;
    case 2: icon_clock(ix, iy, INK, bg); break;
    case 3: icon_battery(ix, iy, bat_pct, bat_charging ? OK : INK, bg); break;
  }
  text(f_tile, title, x + 20, y + 87, INK, LEFT);
  text(f_small, value, x + 20, y + 116, on ? ACC : DIM, LEFT);
}
static void half_row(int k, const char *title, const char *value) {
  const int x = TILE_X[k];
  rrect(x, HAPTICS_Y - 36, TILE_W, 72, 36, PANE);
  text(f_tile, title, x + 26, HAPTICS_Y - 13, INK, LEFT);
  text(f_small, value, x + 26, HAPTICS_Y + 16, DIM, LEFT);
}
static void draw_settings_w() {
  header("Settings");
  char b[8];
  battery_text(b, sizeof b);
  tile(0, "Display", BRIGHT_S[set.bright], false);
  tile(1, "Bluetooth", bt_word(), st == CONNECTED);
  tile(2, "Clock", set.h24 ? "24 hours" : "12 hours", false);
  tile(3, "System", b, false);
  half_row(0, "Haptics", HAP_S[set.haptic]);
  half_row(1, "Calls", calls_word());
}
static void tap_settings(int x, int y) {
  static const View WINDOWS[4] = {W_DISPLAY, W_BT, W_CLOCK, W_SYSTEM};
  for (int k = 0; k < 4; k++)
    if (x >= TILE_X[k % 2] && x < TILE_X[k % 2] + TILE_W && y >= TILE_Y[k / 2] && y < TILE_Y[k / 2] + TILE_H) return go(WINDOWS[k]);
  if (y > HAPTICS_Y - 35 && y < HAPTICS_Y + 35) go(x < LCD_W / 2 ? W_HAPTICS : W_CALLS_SET);
}

static void draw_display_w() {
  const int off = (int)scroll;
  text(f_small, "Brightness", X0 + 12, 125 - off, DIM, LEFT);
  chips(170 - off, 4, BRIGHT_S, set.bright);
  text(f_small, "Screen off after", X0 + 12, 235 - off, DIM, LEFT);
  chips(280 - off, 3, SLEEP_S, set.sleep < 3 ? set.sleep : -1);
  chips(344 - off, 3, SLEEP_S + 3, set.sleep >= 3 ? set.sleep - 3 : -1);
  row_toggle(425 - off, "Always On", set.aod);
  row_toggle(500 - off, "Cover to sleep", set.palm);
  if (off > 0) rrect(0, 0, LCD_W, 105, 0, BG);
  header("Display");
}
static int display_end() { return 60; }
static void tap_display(int x, int y) {
  y += (int)scroll;
  if (y > 140 && y < 200) set.bright = chip_at(x, 4), lcd_brightness(BRIGHT_V[set.bright]);
  else if (y > 240 && y < 312) set.sleep = chip_at(x, 3);
  else if (y > 312 && y < 376) set.sleep = 3 + chip_at(x, 3);
  else if (y > 388 && y < 462) set.aod = !set.aod;
  else if (y > 463 && y < 537) set.palm = !set.palm;
  else return;
  save(), redraw = true;
}

static void draw_bt_w() {
  header("Bluetooth");
  row_toggle(140, "Bluetooth", set.bt);
  rrect(X0, 192, RW, 96, 28, PANE);
  text(f_mid, bt_word(), LCD_W / 2, 225, st == CONNECTED ? OK : st == BT_OFF ? DIM : INK);
  text(f_small, st == CONNECTED || st == CONNECTING ? peer : f_bonds ? "A phone is paired" : "No phone paired",
       LCD_W / 2, 262, DIM);
  if (!set.bt) return;
  if (f_bonds) {
    button(345, armed(1) ? "Again: forgets it" : "Pair new phone", armed(1) ? BAD : ACC, 0x000000);
    button(430, armed(2) ? "Tap again" : "Forget phone", armed(2) ? BAD : PANE, armed(2) ? 0x000000 : BAD);
  } else {
    button(345, "Pair a phone", ACC);
  }
}
static void tap_bt(int, int y) {
  if (y > 105 && y < 175) pressed(), bt_enable(!set.bt), changed = true;
  else if (!set.bt) return;
  else if (y > 305 && y < 385) {
    if (!f_bonds || arm(1)) bt_pair(), changed = true, face_now();
  } else if (y > 390 && y < 470 && f_bonds) {
    if (arm(2)) bt_forget(), changed = true;
  }
}

static void time_step(int field, int d) {
  pressed();
  tm t = clock_now();
  switch (field) {
    case 0: t.tm_hour = (t.tm_hour + d + 24) % 24; break;
    case 1: t.tm_min = (t.tm_min + d + 60) % 60; break;
    case 2: t.tm_mday += d; break;
    case 3: t.tm_mon = (t.tm_mon + d + 12) % 12; break;
    case 4: t.tm_year = constrain(t.tm_year + d, 100, 199); break;
  }
  t.tm_sec = field <= 1 ? 0 : t.tm_sec;
  clock_set(t);
  redraw = true;
}
static int step_dir(int x) { return x < 190 ? 0 : x < 292 ? -1 : 1; }

static void draw_clock_w() {
  header("Clock");
  char s[24], c[8];
  row_toggle(140, "Phone sync", set.sync);
  row_toggle(215, "24 hours", set.h24);
  row_toggle(290, "Seconds", set.secs);
  if (set.sync) {
    const time_t at = time_synced;
    tm t;
    gmtime_r(&at, &t), time_text(c, sizeof c, t);
    if (at) snprintf(s, sizeof s, "%d %s %s", t.tm_mday, MONTH[t.tm_mon], c);
    return row(365, "Synced", at ? s : "Not yet");
  }
  time_text(c, sizeof c, f_now);
  row(365, "Time", c, true);
  snprintf(s, sizeof s, "%d %s %d", f_now.tm_mday, MONTH[f_now.tm_mon], f_now.tm_year + 1900);
  row(440, "Date", s, true);
}
static void tap_clock(int, int y) {
  if (y > 105 && y < 178) set.sync = !set.sync, save(), redraw = true;
  else if (y > 180 && y < 253) set.h24 = !set.h24, save(), redraw = true;
  else if (y > 255 && y < 328) set.secs = !set.secs, save(), redraw = true;
  else if (set.sync) return;
  else if (y > 330 && y < 403) go(W_TIME);
  else if (y > 405 && y < 475) go(W_DATE);
}

static void draw_time_w() {
  header("Time");
  char s[8];
  snprintf(s, sizeof s, "%02d", f_now.tm_hour), stepper(140, "Hour", s);
  snprintf(s, sizeof s, "%02d", f_now.tm_min), stepper(215, "Minute", s);
}
static void tap_time(int x, int y) {
  if (y > 105 && y < 178 && step_dir(x)) time_step(0, step_dir(x));
  else if (y > 180 && y < 253 && step_dir(x)) time_step(1, step_dir(x));
}

static void draw_date_w() {
  header("Date");
  char s[16];
  snprintf(s, sizeof s, "%d", f_now.tm_mday), stepper(140, "Day", s);
  stepper(215, "Month", MONTH[f_now.tm_mon]);
  snprintf(s, sizeof s, "%d", f_now.tm_year % 100), stepper(290, "Year", s);
  snprintf(s, sizeof s, "%s %d %s %d", WDAY[f_now.tm_wday], f_now.tm_mday, MONTH[f_now.tm_mon], f_now.tm_year + 1900);
  text(f_mid, s, LCD_W / 2, 385, DIM);
}
static void tap_date(int x, int y) {
  if (y > 105 && y < 178 && step_dir(x)) time_step(2, step_dir(x));
  else if (y > 180 && y < 253 && step_dir(x)) time_step(3, step_dir(x));
  else if (y > 255 && y < 328 && step_dir(x)) time_step(4, step_dir(x));
}

static void draw_haptics_w() {
  header("Haptics");
  text(f_small, "Touch", X0 + 12, 125, DIM, LEFT);
  chips(170, HAP_LEVELS, HAP_S, set.haptic);
}
static void tap_haptics(int x, int y) {
  if (y <= 140 || y >= 200) return;
  set.haptic = chip_at(x, HAP_LEVELS), redraw = true;
  Serial.printf("haptics: touch %s, %d ms\n", HAP_S[set.haptic], HAP_TOUCH_MS[set.haptic]);
  save();
}

static void draw_system_w() {
  header("System");
  char s[32];
  battery_text(s, sizeof s);
  row(140, "Battery", s);
  row(215, "Power", bat_usb && bat_pct == 100 ? "Charged" : bat_charging ? "Charging" : bat_usb ? "USB" : "Battery");
  const uint32_t m = millis() / 60000;
  snprintf(s, sizeof s, "%lu h %02lu m", m / 60, m % 60);
  row(290, "Up", s);
  row(365, "Firmware", FIRMWARE);
  button(445, armed(3) ? "Tap again" : "Restart", armed(3) ? BAD : PANE, armed(3) ? 0x000000 : BAD);
}
static void tap_system(int, int y) {
  if (y > 405 && y < 485 && arm(3)) Serial.println("system: restart"), delay(100), ESP.restart();
}
