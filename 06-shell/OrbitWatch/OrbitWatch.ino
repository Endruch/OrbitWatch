// OrbitWatch — our own firmware for the Waveshare ESP32-S3-Touch-AMOLED-2.06.
//   bt.h      — Bluetooth: pairing with a code, bonding, the link (a HID media remote)
//   display.h — the panel and drawing (bands in the internal memory); touch.h — taps, drags, a palm
//   clock.h   — the time (the PCF85063 chip keeps it); power.h — the battery; settings.h — what the user set
//   i2c.h     — the bus, its one owner the task in touch.h; diag.h — loop()'s gaps and freezes, in the log
// The screens: the clock face (Home); pulled down from the top edge — the shade with a tile for each kind of setting;
// a tile opens its window: Display, Bluetooth, Clock (> Date), System. A window's title goes back to the shade.
// Pairing takes the Home screen while it lasts (its code wakes the screen).
// The screen sleeps after the set time without a touch (not while pairing), or at once under a palm; a tap wakes it
// (that tap presses nothing).
// loop() waits for nothing: the fade, the panel's waking, a player key's release and the vibration are timed by its turns.
// In the serial log a letter sent to the watch: 4 / 8 — the pixels at 40 / 80 MHz; t — frames wait for TE or not.
#include "diag.h"
#include "display.h"
#include "touch.h"
#include "settings.h"
#include "clock.h"
#include "power.h"
#include "bt.h"

#define PIN_MOTOR 18
#define ARM_MS 3000     // a second tap within this does what the first one only armed
#define EDGE_Y 60       // a tap above this opens the shade
#define PULL_Y 100      // a drag that begins above this pulls the shade (the first report may come late, and lower)
#define PULL_FAST_Y (LCD_H / 3)  // ... or above this, if it goes down fast
#define FADE_MS 200     // the screen goes dark
#define FIRMWARE "step 05"

enum View { HOME, W_DISPLAY, W_BT, W_CLOCK, W_DATE, W_SYSTEM };
static View view = HOME;
static bool redraw = true;
enum { AWAKE, FADING, ASLEEP, WAKING };
static int screen = AWAKE;     // (drawn on only when AWAKE)
static uint32_t fade_ms;       // when it began to go dark
static uint32_t active_ms;     // the last touch (or what woke the screen)
static uint32_t armed_ms;      // a two-tap button armed (0: none)
static int armed_what;

// The shade: how far it is pulled down (0 closed .. LCD_H open), where it is going, a finger dragging it
static float shade = 0, shade_to = 0;
enum { DRAG_NONE, DRAG_MAYBE, DRAG_OPEN, DRAG_CLOSE };  // MAYBE: from the top third, not known yet whether it is fast
static int drag = DRAG_NONE;
static bool drag_on;           // it moved past TAP_SLOP: the shade follows (till then it may be a tap)
static TouchEv drag_0;         // where and when it began

static uint32_t buzz_ms, buzz_len;  // the vibration: since when (0: off), how long
static void buzz(int ms) { digitalWrite(PIN_MOTOR, 1), buzz_ms = millis() | 1, buzz_len = ms; }
static void buzz_poll() {
  if (buzz_ms && (int32_t)(millis() - buzz_ms) >= (int32_t)buzz_len) digitalWrite(PIN_MOTOR, 0), buzz_ms = 0;
}
static void save() {  // (the flash: the log says if it takes long)
  const Stage was = mark(S_FLASH);
  settings_save();
  mark(was);
}
static void go(View v) { view = v, armed_ms = 0, redraw = true; }
static void shade_set(float to, bool at_once = false) {
  shade_to = to;
  if (at_once) shade = to;
  redraw = true;
}
static bool armed(int what) { return armed_ms && armed_what == what; }
static bool arm(int what) {  // true on the second tap
  if (armed(what)) return armed_ms = 0, true;
  armed_ms = millis() | 1, armed_what = what, redraw = true;
  return false;
}
static bool pairing_shown() { return st == PAIRING || st == CONFIRM || st == FAILED; }

// ---------- Drawing: the parts ----------
#define BG 0x000000
#define INK 0xFFFFFF
#define DIM 0x8A8F98
#define ACC 0x4C8DFF
#define OK 0x34C759
#define BAD 0xFF453A
#define PANE 0x1C1E22
#define OFFC 0x3A3C42
#define SHADE_BG 0x101114
#define X0 28                  // the rows' left edge (the glass's corners are round)
#define RW (LCD_W - 2 * X0)    // their width

static void button(int y, const char *s, uint32_t c, uint32_t ink = 0x000000) {
  rrect(45, y - 36, 320, 72, 36, c);
  text(f_mid, s, LCD_W / 2, y, ink);
}
static void chevron(int x, int y, bool left, uint32_t c) {
  const int d = left ? 1 : -1;
  stroke(x + 6 * d, y - 11, x - 5 * d, y, 2.5f, c), stroke(x - 5 * d, y, x + 6 * d, y + 11, 2.5f, c);
}
static void header(const char *s) {  // a window's title; tapping it goes back
  chevron(62, 72, true, INK);
  text(f_mid, s, LCD_W / 2, 72, INK);
}
static void toggle(int xr, int y, bool on) {  // a switch, its right edge at xr
  rrect(xr - 64, y - 18, 64, 36, 18, on ? ACC : OFFC);
  circle(on ? xr - 18 : xr - 46, y, 14, INK);
}
static void row(int y, const char *label, const char *value = nullptr, bool more = false) {
  rrect(X0, y - 34, RW, 68, 34, PANE);
  text(f_mid, label, X0 + 22, y, INK, LEFT);
  int xr = X0 + RW - 28;
  if (more) chevron(xr - 4, y, false, DIM), xr -= 26;
  if (value) text(f_small, value, xr, y, DIM, RIGHT);
}
static void row_toggle(int y, const char *label, bool on) { row(y, label), toggle(X0 + RW - 14, y, on); }
// A row with - value +: the minus at x < 257, the plus at x > 327
static void stepper(int y, const char *label, const char *value) {
  row(y, label);
  circle(222, y, 24, OFFC), text(f_mid, "-", 222, y - 2, INK);
  text(f_mid, value, 292, y, INK);
  circle(358, y, 24, OFFC), text(f_mid, "+", 358, y, INK);
}
static void chips(int y, int n, const char *const *s, int sel) {  // a row of choices, sel the chosen one
  const int w = (RW - (n - 1) * 8) / n;
  for (int i = 0; i < n; i++) {
    const int x = X0 + i * (w + 8);
    rrect(x, y - 28, w, 56, 28, i == sel ? ACC : PANE);
    text(f_small, s[i], x + w / 2, y, i == sel ? 0x000000 : INK);
  }
}
static int chip_at(int x, int n) { return constrain((x - X0) * n / RW, 0, n - 1); }

// Icons, about 32 px, centred at x, y
static void icon_sun(int x, int y, uint32_t c) {
  circle(x, y, 8, c);
  for (int i = 0; i < 8; i++) {
    const float a = i * (float)PI / 4;
    stroke(x + cosf(a) * 12, y + sinf(a) * 12, x + cosf(a) * 16, y + sinf(a) * 16, 2, c);
  }
}
static void icon_bt(int x, int y, uint32_t c) {
  stroke(x, y - 14, x, y + 14, 2, c);
  stroke(x, y - 14, x + 8, y - 7, 2, c), stroke(x + 8, y - 7, x - 8, y + 7, 2, c);
  stroke(x, y + 14, x + 8, y + 7, 2, c), stroke(x + 8, y + 7, x - 8, y - 7, 2, c);
}
static void icon_clock(int x, int y, uint32_t c, uint32_t bg) {
  ring(x, y, 15, 3, c, bg);
  stroke(x, y, x, y - 8, 2, c), stroke(x, y, x + 6, y + 3, 2, c);
}
static void icon_battery(int x, int y, int pct, uint32_t c, uint32_t bg) {
  rrect(x - 15, y - 9, 28, 18, 4, c), rrect(x - 13, y - 7, 24, 14, 3, bg), rrect(x + 13, y - 4, 3, 8, 1, c);
  if (pct > 0) rrect(x - 11, y - 5, max(2, 20 * pct / 100), 10, 2, pct <= 15 ? BAD : c);
}

// ---------- The screens ----------
static int f_bonds, f_left;   // taken once a frame (the same in every band): the bonds, the pairing seconds left
static tm f_now;              // the time, once a frame

static void time_text(char *s, int n, const tm &t) {
  if (set.h24) snprintf(s, n, "%02d:%02d", t.tm_hour, t.tm_min);
  else snprintf(s, n, "%d:%02d", t.tm_hour % 12 ? t.tm_hour % 12 : 12, t.tm_min);
}
static void battery_text(char *s, int n) {
  if (bat_pct < 0) snprintf(s, n, "--");
  else snprintf(s, n, "%d%%", bat_pct);
}
static uint32_t bt_color() { return st == CONNECTED ? ACC : st == BT_OFF ? OFFC : DIM; }

static void draw_face() {
  char s[24];
  // The top: Bluetooth and the battery
  icon_bt(170, 46, bt_color());
  battery_text(s, sizeof s);
  icon_battery(214, 46, bat_pct, bat_charging ? OK : DIM, BG);
  text(f_small, s, 236, 46, bat_charging ? OK : DIM, LEFT);
  // The time, the date
  time_text(s, sizeof s, f_now);
  text(f_clock, s, LCD_W / 2, 200, INK);
  snprintf(s, sizeof s, "%s %d %s%s", WDAY[f_now.tm_wday], f_now.tm_mday, MONTH[f_now.tm_mon],
           set.h24 ? "" : f_now.tm_hour < 12 ? "  AM" : "  PM");
  text(f_mid, s, LCD_W / 2, 318, DIM);
  if (set.secs) snprintf(s, sizeof s, "%02d", f_now.tm_sec), text(f_mid, s, LCD_W / 2, 368, ACC);
  // The phone's player keys, when connected
  if (st == CONNECTED) {
    rrect(45, 408, 100, 64, 32, PANE), text(f_mid, "|<", 95, 440, INK);
    rrect(155, 408, 100, 64, 32, ACC), text(f_mid, "II", 205, 440, 0x000000);
    rrect(265, 408, 100, 64, 32, PANE), text(f_mid, ">|", 315, 440, INK);
  }
}
static void draw_pairing() {
  switch (st) {
    case PAIRING: {
      ring(205, 175, 70, 6, ACC, BG);
      char s[16];
      snprintf(s, sizeof s, "%d", f_left);
      text(f_mid, s, 205, 175, ACC);
      text(f_mid, "Pairing", 205, 290, INK);
      button(440, "Cancel", PANE, INK);
      break;
    }
    case CONFIRM: {
      text(f_mid, "Pair with phone?", 205, 120, INK);
      char s[8];
      snprintf(s, sizeof s, "%06lu", (unsigned long)code);
      rrect(25, 200, 360, 120, 28, PANE);
      text(f_big, s, 205, 262, INK);
      rrect(25, 400, 170, 76, 38, 0x3A1513);
      text(f_mid, "No", 110, 438, BAD);
      rrect(215, 400, 170, 76, 38, OK);
      text(f_mid, "Yes", 300, 438, 0x000000);
      break;
    }
    default:  // FAILED
      circle(205, 175, 70, BAD);
      stroke(180, 150, 230, 200, 6, 0x000000), stroke(230, 150, 180, 200, 6, 0x000000);
      text(f_mid, "Not paired", 205, 290, INK);
      break;
  }
}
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

// The shade's tiles: 2 x 2 (x, y: the top left, with the shade open)
#define TILE_W 169
#define TILE_H 140
static const int TILE_X[2] = {X0, X0 + TILE_W + 16}, TILE_Y[2] = {120, 276};
static void tile(int k, int dy, const char *title, const char *value, bool on) {
  const int x = TILE_X[k % 2], y = TILE_Y[k / 2] + dy;
  const uint32_t bg = on ? 0x1E3358 : PANE;
  rrect(x, y, TILE_W, TILE_H, 30, bg);
  const int ix = x + 38, iy = y + 40;
  switch (k) {
    case 0: icon_sun(ix, iy, INK); break;
    case 1: icon_bt(ix, iy, on ? ACC : INK); break;
    case 2: icon_clock(ix, iy, INK, bg); break;
    case 3: icon_battery(ix, iy, bat_pct, bat_charging ? OK : INK, bg); break;
  }
  text(f_tile, title, x + 20, y + 90, INK, LEFT);
  text(f_small, value, x + 20, y + 120, on ? ACC : DIM, LEFT);
}
static uint32_t prof[8];  // (the log: what the shade's frame spent its time on, µs)
#define PROF(k, what) do { const uint32_t t_ = micros(); what; prof[k] += micros() - t_; } while (0)
static void draw_shade() {
  const int h = (int)shade, dy = h - LCD_H;  // (its content slides down with it)
  PROF(0, rrect(0, -40, LCD_W, h + 40, 44, SHADE_BG));
  char s[24], b[8];
  time_text(s, sizeof s, f_now);
  battery_text(b, sizeof b);
  PROF(1, text(f_mid, s, X0 + 40, 70 + dy, INK, LEFT); text(f_small, b, X0 + RW - 40, 70 + dy, bat_charging ? OK : DIM, RIGHT));
  PROF(2, tile(0, dy, "Display", BRIGHT_S[set.bright], false));
  PROF(3, tile(1, dy, "Bluetooth", bt_word(), st == CONNECTED));
  PROF(4, tile(2, dy, "Clock", set.h24 ? "24 hours" : "12 hours", false));
  PROF(5, tile(3, dy, "System", b, false));
  PROF(6, rrect(LCD_W / 2 - 30, h - 26, 60, 6, 3, OFFC));  // the handle
}

static void draw_display_w() {
  header("Display");
  text(f_small, "Brightness", X0 + 12, 125, DIM, LEFT);
  chips(170, 4, BRIGHT_S, set.bright);
  text(f_small, "Screen off after", X0 + 12, 235, DIM, LEFT);
  chips(280, 3, SLEEP_S, set.sleep < 3 ? set.sleep : -1);
  chips(344, 3, SLEEP_S + 3, set.sleep >= 3 ? set.sleep - 3 : -1);
  row_toggle(425, "Cover to sleep", set.palm);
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
static void draw_clock_w() {
  header("Clock");
  char s[16];
  snprintf(s, sizeof s, "%02d", f_now.tm_hour), stepper(140, "Hour", s);
  snprintf(s, sizeof s, "%02d", f_now.tm_min), stepper(215, "Minute", s);
  row_toggle(290, "24 hours", set.h24);
  row_toggle(365, "Seconds", set.secs);
  snprintf(s, sizeof s, "%d %s %d", f_now.tm_mday, MONTH[f_now.tm_mon], f_now.tm_year + 1900);
  row(440, "Date", s, true);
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
static void draw_system_w() {
  header("System");
  char s[32];
  battery_text(s, sizeof s);
  row(140, "Battery", s);
  row(215, "Power", bat_charging ? "Charging" : bat_usb ? "USB" : "Battery");
  const uint32_t m = millis() / 60000;
  snprintf(s, sizeof s, "%lu h %02lu m", m / 60, m % 60);
  row(290, "Up", s);
  row(365, "Firmware", FIRMWARE);
  button(445, armed(3) ? "Tap again" : "Restart", armed(3) ? BAD : PANE, armed(3) ? 0x000000 : BAD);
}

static void paint() {  // one band (display.h: lcd_frame) — draws only
  PROF(7, fill(BG));
  switch (view) {
    case HOME:
      // (a band the shade covers wholly: no face under it — the open shade alone, its drags ~twice as fast)
      if (pairing_shown()) draw_pairing();
      else if (clip1 > shade - 44) draw_face();
      if (shade > 0.5f) draw_shade();
      break;
    case W_DISPLAY: draw_display_w(); break;
    case W_BT: draw_bt_w(); break;
    case W_CLOCK: draw_clock_w(); break;
    case W_DATE: draw_date_w(); break;
    case W_SYSTEM: draw_system_w(); break;
  }
}
static void draw() {
  const Stage was = mark(S_DRAW);
  const uint32_t t0 = micros();
  f_bonds = bonds(), f_left = max(0, (int)(pair_until - millis()) / 1000), f_now = clock_now();
  memset(prof, 0, sizeof prof);
  lcd_frame(paint);
  if (shade > LCD_H - 1 && drag == DRAG_NONE)
    Serial.printf("shade: panel %lu, top %lu, tiles %lu %lu %lu %lu, handle %lu, fill %lu (us)\n", prof[0], prof[1], prof[2],
                  prof[3], prof[4], prof[5], prof[6], prof[7]);
  if (drag == DRAG_NONE && shade == shade_to)  // (not every frame of a drag)
    Serial.printf("frame: %02d:%02d:%02d, %lu ms (drawing %lu, waiting for the bus %lu, for TE %lu; %lu bands sent)\n",
                  f_now.tm_hour, f_now.tm_min, f_now.tm_sec, (micros() - t0) / 1000, f_paint_us / 1000, f_wait_us / 1000,
                  f_te_us / 1000, f_sent);
  mark(was);
}

// ---------- Taps ----------
static void time_step(int field, int d) {  // the clock: 0 hour, 1 minute, 2 day, 3 month, 4 year; d +1 / -1
  tm t = clock_now();
  switch (field) {
    case 0: t.tm_hour = (t.tm_hour + d + 24) % 24; break;
    case 1: t.tm_min = (t.tm_min + d + 60) % 60; break;
    case 2: t.tm_mday += d; break;  // (mktime carries it over the month)
    case 3: t.tm_mon = (t.tm_mon + d + 12) % 12; break;
    case 4: t.tm_year = constrain(t.tm_year + d, 100, 199); break;
  }
  t.tm_sec = field <= 1 ? 0 : t.tm_sec;
  clock_set(t);
  redraw = true;
}
static int step_dir(int x) { return x < 190 ? 0 : x < 292 ? -1 : 1; }  // (the controls' left half: minus; right: plus)

static void tap_home(int x, int y) {
  if (shade > LCD_H - 1) {  // the shade open: its tiles
    for (int k = 0; k < 4; k++)
      if (x >= TILE_X[k % 2] && x < TILE_X[k % 2] + TILE_W && y >= TILE_Y[k / 2] && y < TILE_Y[k / 2] + TILE_H) {
        static const View W[4] = {W_DISPLAY, W_BT, W_CLOCK, W_SYSTEM};
        return go(W[k]);
      }
    if (y > 430) shade_set(0);  // (the handle: close)
    return;
  }
  if (shade > 0.5f) return;
  if (y < EDGE_Y && !pairing_shown()) return shade_set(LCD_H);  // (a tap on the top edge opens it too)
  switch (st) {
    case PAIRING:
      if (y > 395) bt_cancel_pair(), changed = true;
      break;
    case CONFIRM:
      if (y > 390) answer = x > 205 ? 1 : 0;
      break;
    case CONNECTED:
      if (y > 400) media_key(x < 150 ? KEY_PREV : x < 260 ? KEY_PLAY : KEY_NEXT);
      break;
    default:
      break;
  }
}
static void on_tap(int x, int y) {
  Serial.printf("tap %d,%d\n", x, y);
  if (view != HOME && y < 105) {  // a window's title: back
    if (view == W_DATE) return go(W_CLOCK);
    shade_set(LCD_H, true);
    return go(HOME);
  }
  switch (view) {
    case HOME:
      tap_home(x, y);
      break;
    case W_DISPLAY:
      if (y > 140 && y < 200) set.bright = chip_at(x, 4), lcd_brightness(BRIGHT_V[set.bright]);
      else if (y > 250 && y < 312) set.sleep = chip_at(x, 3);
      else if (y > 312 && y < 376) set.sleep = 3 + chip_at(x, 3);
      else if (y > 390 && y < 460) set.palm = !set.palm;
      else break;
      save(), redraw = true;
      break;
    case W_BT:
      if (y > 105 && y < 175) bt_enable(!set.bt), changed = true;
      else if (!set.bt) break;
      else if (y > 305 && y < 385) {
        if (!f_bonds || arm(1)) bt_pair(), changed = true, shade_set(0, true), go(HOME);
      } else if (y > 390 && y < 470 && f_bonds) {
        if (arm(2)) bt_forget(), changed = true;
      }
      break;
    case W_CLOCK:
      if (y > 105 && y < 178 && step_dir(x)) time_step(0, step_dir(x));
      else if (y > 180 && y < 253 && step_dir(x)) time_step(1, step_dir(x));
      else if (y > 255 && y < 328) set.h24 = !set.h24, save(), redraw = true;
      else if (y > 330 && y < 403) set.secs = !set.secs, save(), redraw = true;
      else if (y > 405 && y < 475) go(W_DATE);
      break;
    case W_DATE:
      if (y > 105 && y < 178 && step_dir(x)) time_step(2, step_dir(x));
      else if (y > 180 && y < 253 && step_dir(x)) time_step(3, step_dir(x));
      else if (y > 255 && y < 328 && step_dir(x)) time_step(4, step_dir(x));
      break;
    case W_SYSTEM:
      if (y > 405 && y < 485 && arm(3)) Serial.println("system: restart"), delay(100), ESP.restart();
      break;
  }
}

// ---------- Drags: the shade ----------
static void drag_to(const TouchEv &e) {  // the finger is there now
  const int dy = e.y - drag_0.y, ms = max(1, (int)(e.ms - drag_0.ms));
  if (drag == DRAG_MAYBE && dy >= 24 && dy > 2 * abs(e.x - drag_0.x) && dy * 4 >= ms) drag = DRAG_OPEN;  // (250 px/s)
  if (drag != DRAG_OPEN && drag != DRAG_CLOSE) return;
  if (!drag_on && (drag == DRAG_OPEN ? dy : -dy) <= TAP_SLOP) return;
  drag_on = true;
  const float to = constrain(drag == DRAG_OPEN ? e.y + 30 : LCD_H + dy, 0, LCD_H);
  if (to != shade) shade_set(to, true);
}
static void on_touch(const TouchEv &e) {
  const bool here = view == HOME && !pairing_shown();
  if (e.type == T_DOWN && here) {
    drag_0 = e, drag_on = false;
    if (shade < 0.5f) drag = e.y < PULL_Y ? DRAG_OPEN : e.y < PULL_FAST_Y ? DRAG_MAYBE : DRAG_NONE;
    else if (shade > LCD_H - 1) drag = DRAG_CLOSE;
  } else if (e.type == T_UP) {
    if (here && drag != DRAG_NONE && e.id == drag_0.id) {
      drag_to(e);  // (a swipe may begin and end between two frames)
      const int dy = e.y - drag_0.y;
      const bool flick = dy >= 40 && dy * 2 >= (int)(e.ms - drag_0.ms);  // (500 px/s: opens however short)
      if (drag_on && drag == DRAG_OPEN) shade_set(shade > LCD_H * 0.3f || flick ? LCD_H : 0);
      else if (drag_on) shade_set(shade < LCD_H * 0.75f ? 0 : LCD_H);
    }
    drag = DRAG_NONE;
  }
}

// ---------- The screen's sleep ----------
static void sleep_now() {  // a quick fade, then the panel off (screen_poll)
  if (screen != AWAKE) return;
  screen = FADING, fade_ms = millis(), drag = DRAG_NONE;
}
static void wake() {
  active_ms = millis();
  if (screen == FADING) screen = AWAKE, lcd_dim(lcd_level), redraw = true;  // (not dark yet)
  else if (screen == ASLEEP) screen = WAKING;
}
static void screen_poll() {
  if (screen == FADING) {
    const int left = FADE_MS - (int)(millis() - fade_ms);
    if (left > 0) return lcd_dim(lcd_level * left / FADE_MS);
    lcd_dim(0), lcd_sleep(), screen = ASLEEP;
    drag = DRAG_NONE, shade_set(0, true), go(HOME);  // (wakes on the clock face)
    Serial.println("screen: asleep");
  } else if (screen == WAKING && lcd_wake()) {
    screen = AWAKE;
    draw(), redraw = false;
    lcd_dim(lcd_level);
    Serial.println("screen: awake");
  }
}

static void serial_poll() {  // (to compare on the watch, without another build)
  while (Serial.available()) {
    const int c = Serial.read();
    if (c == '4' || c == '8') lcd_px_slow = c == '4', Serial.printf("display: pixels at %d MHz\n", lcd_px_slow ? 40 : 80);
    else if (c == 't') te_on = !te_on, te_missed = 0, Serial.printf("display: TE %s\n", te_on ? "waited for" : "ignored");
    else continue;
    memset(sent_hash, 0, sizeof sent_hash), redraw = true;
  }
}
static void log_faults() {  // once a second, only when there is something new
  static uint32_t at, fails, resets, dropped, te;
  const uint32_t took = millis() - at;
  if (took < 1000) return;
  if (i2c_fails != fails || i2c_resets != resets || tp_dropped != dropped)
    Serial.printf("bus: failed %lu, reset %lu; touches left out %lu\n", i2c_fails, i2c_resets, tp_dropped);
  fails = i2c_fails, resets = i2c_resets, dropped = tp_dropped;
  if ((int32_t)(millis() - bus_beat_ms) > 3000) Serial.println("bus: its task stands still");
  static int said;  // TE's rate, 5 times after the start
  if (at && screen == AWAKE && said < 5) said++, Serial.printf("display: TE %lu a second\n", (te_count - te) * 1000 / took);
  te = te_count, at = millis();
}

void setup() {
  Serial.setTxBufferSize(4096);  // (256 of its own)
  Serial.begin(115200);
  // Never wait for the computer: on a cable with nobody reading the port each line held loop() for up to 2 s (the core's
  // HWCDC: 20 tries of 100 ms). What does not fit is lost
  Serial.setTxTimeoutMs(0);
  while (!Serial && millis() < 1500) delay(10);  // (a computer on the USB: its first lines are seen)
  setCpuFrequencyMhz(240);                       // (as PopkaStudio: the frames are drawn at full speed)
  diag_begin();
  pinMode(PIN_MOTOR, OUTPUT), digitalWrite(PIN_MOTOR, 0);
  settings_load();
  Serial.printf("settings: brightness %s, screen off after %s, cover to sleep %s, bluetooth %s\n", BRIGHT_S[set.bright],
                SLEEP_S[set.sleep], set.palm ? "on" : "off", set.bt ? "on" : "off");
  lcd_level = BRIGHT_V[set.bright];
  Serial.println(lcd_begin() ? "display: ok" : "display: FAILED");
  i2c_begin();
  clock_begin();
  power_begin();
  touch_begin();  // (the I2C bus is its task's from here on)
  bt_begin();
  bt_settle();
  active_ms = millis();
  enableLoopWDT();  // (loop() stuck for 5 s: the watch restarts, the log says where — diag.h)
}

void loop() {
  diag_loop();
  log_faults(), serial_poll();
  mark(S_TOUCH);
  TouchEv e;
  while (touch_get(e)) {  // (all that came since the last loop)
    if (e.type == T_PALM) {
      Serial.printf("touch: palm%s\n", !set.palm ? " (Cover to sleep is off)" : screen != AWAKE ? " (asleep already)" : "");
      if (set.palm && st != CONFIRM) sleep_now();
    } else if (screen != AWAKE) {
      if (e.type == T_TAP) wake();  // (the waking tap presses nothing)
    } else {
      active_ms = millis();
      if (e.type == T_TAP) on_tap(e.x, e.y);
      else on_touch(e);
    }
  }
  if (drag != DRAG_NONE) {  // where the finger is now
    const TouchEv p = touch_at();
    if (p.id == drag_0.id) drag_to(p), active_ms = millis();
  }

  mark(S_KEYS);
  media_poll(), buzz_poll();
  mark(S_BT);
  bt_poll();
  static State last = UNPAIRED;
  if (st != last) {
    if (st == CONFIRM) wake(), drag = DRAG_NONE, shade_set(0, true), go(HOME), buzz(120);  // (the code: wake for it)
    if (st == CONNECTED) {
      buzz(60);
      // A remote needs no fast link: every 30..60 ms, and it may sleep through 4 of them while it has nothing to
      // say (a key still goes at once). The phone decides; it is logged
      server->updateConnParams(conn_handle, 24, 48, 4, 500);
    }
    last = st, redraw = true;
  }
  if (pair_window && view == HOME) {  // the countdown
    static int shown = -1;
    const int left = (int)(pair_until - millis()) / 1000;
    if (left != shown) shown = left, redraw = true;
  }
  mark(S_CLOCK);
  // The clock: a new minute (a new second, when shown); the battery
  static int shown_t = -1;
  const tm now = clock_now();
  const bool secs_seen = set.secs && view == HOME && shade < 1 && !pairing_shown();
  const int t = secs_seen ? now.tm_sec : now.tm_min;
  if (t != shown_t) shown_t = t, redraw = true;
  static int shown_bat = -2;
  if (bat_pct != shown_bat) {
    shown_bat = bat_pct, redraw = true;
    if (bat_pct >= 0) hid->setBatteryLevel(bat_pct);  // (the phone shows it too)
  }
  if (armed_ms && millis() - armed_ms > ARM_MS) armed_ms = 0, redraw = true;

  // The shade going where it was let go
  const bool moving = drag == DRAG_NONE && shade != shade_to;
  if (moving) {
    shade += (shade_to - shade) * 0.35f;
    if (fabsf(shade_to - shade) < 2) shade = shade_to;
    redraw = true;
  }

  mark(S_SCREEN);
  const uint32_t idle_s = SLEEP_V[set.sleep];
  const bool busy = pairing_shown();
  if (idle_s && !busy && drag == DRAG_NONE && millis() - active_ms > idle_s * 1000) sleep_now();
  if (busy) active_ms = millis();
  screen_poll();

  if (redraw && screen == AWAKE) redraw = false, draw();
  mark(S_REST);
  delay(moving || drag != DRAG_NONE || screen == WAKING ? 1 : 15);
}
