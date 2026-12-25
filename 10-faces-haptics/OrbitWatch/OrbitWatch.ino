// OrbitWatch — our own firmware for the Waveshare ESP32-S3-Touch-AMOLED-2.06.
//   bt.h      — Bluetooth: pairing with a code, bonding, the link (a HID media remote)
//   display.h — the panel and drawing (bands in the internal memory); touch.h — taps, drags, a palm
//   clock.h   — the time (the PCF85063 chip keeps it); power.h — the battery; settings.h — what the user set
//   faces.h   — the faces: packages in the flash (store.h, pack.h), their Lua scripts (engine.h) that leave lists of
//               shapes (shapes.h); link.h — how they come: Bluetooth or the USB
//   haptics.h — the vibration motor
//   i2c.h     — the bus, its one owner the task in touch.h; diag.h — loop()'s gaps and freezes, in the log
// The screens: the clock face (Home) and the windows (Settings and its Display, Bluetooth, Clock > Date, System, Haptics); a
// window's title goes back. Over any of them, two sheets: the notifications, pulled down from the top edge, and the apps,
// pulled up from the bottom one. Sideways:
// a window goes away, the face is there; on the face the open apps come. The face held: the choice of a face.
// Pairing takes the Home screen while it lasts (its code wakes the screen).
// The screen sleeps after the set time without a touch (not while pairing), or at once under a palm; a tap wakes it
// (that tap presses nothing).
// A face is a package, installed from outside and shown at once; none is in the firmware. With none, or when its script
// fails, the plain time is shown. Removed on the watch, it is gone with its file.
// loop() waits for nothing: the fade, the panel's waking, a player key's release are timed by its turns, the vibration by a timer.
// In the serial log a letter sent to the watch: 4 / 8 — the pixels at 40 / 80 MHz; t — frames wait for TE or not.
// A line '@...' is a request of the protocol (docs/protocol.md).
#define FIRMWARE "step 10"
#include "diag.h"
#include "display.h"
#include "touch.h"
#include "settings.h"
#include "clock.h"
#include "power.h"
#include "haptics.h"
#include "bt.h"
#include "faces.h"
#include "link.h"

#define ARM_MS 3000     // a second tap within this does what the first one only armed
#define EDGE_Y 60       // a tap above this on the face opens the notifications
#define PULL_Y 100      // a drag that begins this near an edge pulls its sheet (the first report may come late, further in)
#define PULL_FAST_Y (LCD_H / 3)  // ... or this near, if it goes fast
#define SIDE_SLOP 20    // a drag goes sideways once it moved this far (px), twice as far as up or down
#define HOLD_MS 600     // the face held this long, the finger still: the choice of a face
#define FADE_MS 200     // the screen goes dark

enum View { HOME, W_SETTINGS, W_DISPLAY, W_BT, W_CLOCK, W_DATE, W_HAPTICS, W_SYSTEM, W_OPEN, W_FACES };  // (the open apps; the choice of a face)
static View view = HOME;
static bool redraw = true;
enum { AWAKE, FADING, ASLEEP, WAKING };
static int screen = AWAKE;     // (drawn on only when AWAKE)
static uint32_t fade_ms;       // when it began to go dark
static uint32_t active_ms;     // the last touch (or what woke the screen)
static uint32_t armed_ms;      // a two-tap button armed (0: none)
static int armed_what;

// The sheets over the view: how far each is out (0 closed .. LCD_H open) and where it goes when no finger drags it
struct Sheet { float at, to; };
static Sheet notes, apps;      // the notifications (from the top), the apps (from the bottom); one is out at a time
// MAYBE: further from the edge, not known yet whether it is fast; WAIT: no sheet's, it may go sideways yet
enum { DRAG_NONE, DRAG_WAIT, DRAG_MAYBE, DRAG_OPEN, DRAG_CLOSE, DRAG_SIDE, DRAG_SCROLL };
static int drag = DRAG_NONE;
// The window over the face, sideways: where it is (px, 0: in its place) and where it goes when no finger drags it; at
// +-LCD_W it is gone (then the view is HOME)
static float side, side_to;
static Sheet *drag_sheet;      // whose drag it is
static bool drag_on;           // it moved past TAP_SLOP: the sheet follows (till then it may be a tap)
static TouchEv drag_0;         // where and when it began
static float scroll, scroll_to, scroll_0;  // the choice of a face, up and down: where it is, where it goes; when the drag began
static bool hold_off;          // it moved: no hold any more, even if it comes back

// The answer to a touch: one pulse, once the tap is known to be one (the finger lifted: a press may yet become a swipe)
// and has pressed something. So what a tap does says pressed(), before it does it; outside a tap that is nothing
static bool tapping;           // on_tap() is at work and nothing was pressed yet
static void pressed() {
  if (tapping) tapping = false, haptics_touch(set.haptic);
}
static void save() {  // (the flash: the log says if it takes long)
  pressed();
  const Stage was = mark(S_FLASH);
  settings_save();
  mark(was);
}
// The open apps: those whose windows were shown since the start, the latest first, each with the window it was left at.
// Which app a window is of: app_of(); its name and icon: APPS[]
#define OPEN_ROWS 4  // (rows on the screen; one more and the oldest is closed)
struct OpenApp { int8_t app; View at; };
static OpenApp opened[OPEN_ROWS];
static int open_n;
static int app_of(View v) { return v >= W_SETTINGS && v <= W_SYSTEM ? 0 : -1; }  // (0: Settings)
static void open_close(int i) {  // the i-th is closed
  pressed();
  for (open_n--; i < open_n; i++) opened[i] = opened[i + 1];
  redraw = true;
}
static void open_note(View v) {
  const int a = app_of(v);
  if (a < 0) return;
  int i = 0;
  while (i < open_n && opened[i].app != a) i++;
  if (i == open_n && open_n < OPEN_ROWS) open_n++;
  for (i = min(i, OPEN_ROWS - 1); i > 0; i--) opened[i] = opened[i - 1];
  opened[0] = {(int8_t)a, v};
}
static void go(View v) { pressed(), open_note(v), side = side_to = 0, view = v, armed_ms = 0, redraw = true; }
static bool dragged(const Sheet &h) { return (drag == DRAG_OPEN || drag == DRAG_CLOSE) && drag_on && drag_sheet == &h; }
static bool out(const Sheet &h) { return h.at > 0.5f || h.to > 0; }  // (seen, or about to be)
static bool open_all(const Sheet &h) { return h.at > LCD_H - 1; }
static void sheet_set(Sheet &h, float to, bool at_once = false) {
  pressed();
  h.to = to;
  if (at_once) h.at = to;
  redraw = true;
}
static void drag_cancel() { drag = DRAG_NONE, redraw = true; }  // (it goes back to where it was: its `to`)
static void face_now() { drag_cancel(), sheet_set(notes, 0, true), sheet_set(apps, 0, true), go(HOME); }
static bool armed(int what) { return armed_ms && armed_what == what; }
static bool arm(int what) {  // true on the second tap
  pressed();
  if (armed(what)) return armed_ms = 0, true;
  armed_ms = millis() | 1, armed_what = what, redraw = true;
  return false;
}
static bool pairing_shown() { return st == PAIRING || st == CONFIRM || st == FAILED; }
static bool pairing_here() { return view == HOME && pairing_shown(); }  // (it is answered first: no sheets over it)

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
static void header(const char *s, int dy = 0) {  // a window's title; tapping it goes back
  chevron(62, 72 + dy, true, INK);
  text(f_mid, s, LCD_W / 2, 72 + dy, INK);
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

// The plain time: no face is installed, or the shown one failed
static void draw_plain() {
  char s[24];
  time_text(s, sizeof s, f_now);
  text(f_clock, s, LCD_W / 2, 200, INK);
  snprintf(s, sizeof s, "%s %d %s%s", WDAY[f_now.tm_wday], f_now.tm_mday, MONTH[f_now.tm_mon],
           set.h24 ? "" : f_now.tm_hour < 12 ? "  AM" : "  PM");
  text(f_mid, s, LCD_W / 2, 318, DIM);
}
static void draw_face() {  // (under faces_lock: draw())
  if (rt_now) shapes_draw(*face_front, rt_now->blob);
  else if (faces_ready) draw_plain();  // (the first moments: dark, not one time and then another)
}
// Before the store task writes for a tap: the pulse of that tap to its end. An erased sector of the flash stops both cores
// for tens of ms, the timer that ends the pulse too: it would be that much longer
static void store_quiet() {
  for (int i = 0; hap_n && i < 100; i += 5) delay(5);
}
// What the scripts are given. The seconds stand still while nobody sees them
static FaceState face_state_now(const tm &t, bool secs_seen) {
  FaceState s = {};
  s.year = t.tm_year + 1900, s.hour = t.tm_hour, s.min = t.tm_min, s.wday = t.tm_wday, s.day = t.tm_mday, s.mon = t.tm_mon;
  s.sec = !set.secs ? 0 : secs_seen ? t.tm_sec : face_want.sec;
  s.battery = bat_pct, s.charging = bat_charging, s.h24 = set.h24, s.secs = set.secs;
  s.bt = st == CONNECTED ? BT_S_CONNECTED : st == BT_OFF ? BT_S_OFF : BT_S_ON;
  return s;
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

// The Settings window's tiles: 2 x 2 (x, y: the top left), a row under them (its middle; lower: the glass's corners)
#define TILE_W 169
#define TILE_H 134
#define HAPTICS_Y 440
static const int TILE_X[2] = {X0, X0 + TILE_W + 16}, TILE_Y[2] = {112, 258};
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
static void draw_settings_w() {
  header("Settings");
  char b[8];
  battery_text(b, sizeof b);
  tile(0, "Display", BRIGHT_S[set.bright], false);
  tile(1, "Bluetooth", bt_word(), st == CONNECTED);
  tile(2, "Clock", set.h24 ? "24 hours" : "12 hours", false);
  tile(3, "System", b, false);
  row(HAPTICS_Y, "Haptics", HAP_S[set.haptic], true);
}

// The notifications: none yet (step 12)
static void draw_notes() {
  const int h = (int)notes.at, dy = h - LCD_H;  // (its content slides down with it)
  if (open_all(notes)) fill(SHADE_BG);
  else rrect(0, -48, LCD_W, h + 48, 44, SHADE_BG);
  char s[24], b[8];
  time_text(s, sizeof s, f_now);
  battery_text(b, sizeof b);
  text(f_mid, s, X0 + 40, 70 + dy, INK, LEFT), text(f_small, b, X0 + RW - 40, 70 + dy, bat_charging ? OK : DIM, RIGHT);
  text(f_mid, "No notifications", LCD_W / 2, LCD_H / 2 + dy, DIM);
  rrect(LCD_W / 2 - 30, h - 26, 60, 6, 3, OFFC);  // the handle
}

// The apps: a grid, 2 in a row. One more app is one more line here (its name APP_NAME_W wide at most, in f_tile)
struct App {
  const char *name;
  void (*icon)(int x, int y, uint32_t c, uint32_t bg);
  View view;  // what its tile opens
};
static const App APPS[] = {
    {"Settings", icon_gear, W_SETTINGS},
};
#define APP_N ((int)(sizeof APPS / sizeof APPS[0]))
#define APP_H 110
#define APP_NAME_W (TILE_W - 40)
static_assert(APP_N <= 6, "the grid shows 3 rows: more apps need it to scroll");  // (lower: past the glass's corners)
static int app_x(int i) { return TILE_X[i % 2]; }
static int app_y(int i) { return 112 + i / 2 * (APP_H + 13); }
static int app_at(int x, int y) {  // the tile there, -1: none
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
static void draw_haptics_w() {
  header("Haptics");
  text(f_small, "Touch", X0 + 12, 125, DIM, LEFT);
  chips(170, HAP_LEVELS, HAP_S, set.haptic);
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

static const char *const VIEW_S[] = {"", "", "Display", "Bluetooth", "Clock", "Date", "Haptics", "System", "", ""};  // (by View)
#define OPEN_Y(i) (152 + (i) * 90)
#define OPEN_X (X0 + RW - 70)  // right of it a row's x: closes the app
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

#define CARD_Y 140  // a face's card: as wide as a tile
#define CARD_H 200
#define CARD_ROW 330  // a row of cards to the next: they go up and down when there are more than 2
#define CARD_X_Y (CARD_Y + CARD_H + 86)  // under its name: the x that removes it (tapped twice)
#define ARM_FACE 10                     // (armed(): the face's place added)
static int card_x(int k, int n) { return n == 1 ? (LCD_W - TILE_W) / 2 : TILE_X[k % 2]; }  // (one alone: in the middle)
static int cards_end() { return max(0, (faces_n - 1) / 2) * CARD_ROW; }                    // (scrolled all the way)
static void name_fit(char *s, const Font &f, int w) {  // (a package's name may be wider than its place)
  for (int n = strlen(s); n > 0 && text_w(f, s) > w; s[--n] = 0) {}
}
static void draw_faces_w() {  // (under faces_lock: draw())
  const int n = faces_n, off = (int)scroll;
  for (int i = 0; i < n; i++) {
    const int y = CARD_Y + i / 2 * CARD_ROW - off, x = card_x(i, n), cx = x + TILE_W / 2, dy = y - CARD_Y;
    if (y - 5 >= clip1 || y + CARD_ROW <= clip0) continue;
    const bool now = !strcmp(faces[i].id, face_cur);
    if (now) rrect(x - 5, y - 5, TILE_W + 10, CARD_H + 10, 41, ACC);
    rrect(x, y, TILE_W, CARD_H, 36, now ? BG : PANE);
    if (const Mini *m = mini_of(faces[i].id)) shapes_draw(*m->list, m->blob, cx, y + CARD_H / 2);
    char s[NAME_MAX_ + 1];
    strcpy(s, faces[i].name), name_fit(s, f_small, TILE_W);
    text(f_small, s, cx, y + CARD_H + 32, now ? ACC : INK);
    if (n < 2) continue;  // (the last one stays)
    const int xy = CARD_X_Y + dy;
    const uint32_t c = armed(ARM_FACE + i) ? 0x000000 : INK;
    circle(cx, xy, 24, armed(ARM_FACE + i) ? BAD : OFFC);
    stroke(cx - 8, xy - 8, cx + 8, xy + 8, 2, c), stroke(cx + 8, xy - 8, cx - 8, xy + 8, 2, c);
  }
  if (off > 0) rrect(0, 0, LCD_W, 105, 0, BG);
  header("Faces");
}
static uint32_t face_go_ms, face_go_n;  // chosen: when (0: no), and face_shown then — the face is shown once it runs
static void tap_faces(int x, int y) {
  FaceInfo f;
  y += (int)scroll;
  const int row = max(0, y - CARD_Y) / CARD_ROW;
  faces_lock();
  int i = row * 2, n = faces_n;
  while (i < n && i < row * 2 + 2 && (x < card_x(i, n) || x >= card_x(i, n) + TILE_W)) i++;
  const bool there = i < n && i < row * 2 + 2;
  if (there) f = faces[i];
  const bool now = there && !strcmp(f.id, face_cur) && rt_now;
  faces_unlock();
  if (!there) return;
  y -= row * CARD_ROW;
  if (y >= CARD_Y && y < CARD_Y + CARD_H + 50) {
    if (now) return go(HOME);
    const uint32_t before = face_shown;
    pressed();
    if (face_ask(OP_USE, f.id)) face_go_ms = millis() | 1, face_go_n = before;
  } else if (y >= CARD_X_Y - 32 && y < CARD_X_Y + 36 && n > 1 && arm(ARM_FACE + i)) {
    redraw = true, face_ask(OP_REMOVE, f.id);
  }
}

static void draw_home() { pairing_shown() ? draw_pairing() : draw_face(); }
static void draw_view() {
  switch (view) {
    case HOME: draw_home(); break;
    case W_OPEN: draw_open_w(); break;
    case W_FACES: draw_faces_w(); break;
    case W_SETTINGS: draw_settings_w(); break;
    case W_DISPLAY: draw_display_w(); break;
    case W_BT: draw_bt_w(); break;
    case W_CLOCK: draw_clock_w(); break;
    case W_DATE: draw_date_w(); break;
    case W_HAPTICS: draw_haptics_w(); break;
    case W_SYSTEM: draw_system_w(); break;
  }
}
static void paint_view() {
  fill(BG);
  if (side == 0) return draw_view();
  draw_home();  // (a window on its way sideways: the face under it)
  draw_dx = (int)side;
  rrect(0, 0, LCD_W, LCD_H, 44, BG), draw_view();
  draw_dx = 0;
}
static void paint() {  // one band (display.h: lcd_frame) — draws only
  // (what a sheet covers wholly in this band is not drawn under it: 44 — its round corners)
  const bool by_notes = open_all(notes) || clip1 <= notes.at - 44;
  const bool by_apps = open_all(apps) || clip0 >= LCD_H - apps.at + 44;
  if (!by_notes) {
    if (!by_apps) paint_view();
    if (apps.at > 0.5f) draw_apps();
  }
  if (notes.at > 0.5f) draw_notes();
}
static void draw() {
  const Stage was = mark(S_DRAW);
  const uint32_t t0 = micros();
  f_bonds = bonds(), f_left = max(0, (int)(pair_until - millis()) / 1000), f_now = clock_now();
  faces_lock();  // (the lists stay as they are while they are drawn: a script's next one waits, not loop())
  lcd_frame(paint);
  faces_unlock();
  if (drag == DRAG_NONE && notes.at == notes.to && apps.at == apps.to && side == side_to)  // (not every frame of a drag)
    Serial.printf("frame: %02d:%02d:%02d, %lu ms (drawing %lu, waiting for the bus %lu, for TE %lu; %lu bands sent)\n",
                  f_now.tm_hour, f_now.tm_min, f_now.tm_sec, (micros() - t0) / 1000, f_paint_us / 1000, f_wait_us / 1000,
                  f_te_us / 1000, f_sent);
  mark(was);
}

// ---------- Taps ----------
static void time_step(int field, int d) {  // the clock: 0 hour, 1 minute, 2 day, 3 month, 4 year; d +1 / -1
  pressed();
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

static void tap_notes(int, int y) {
  if (open_all(notes) && y > 430) sheet_set(notes, 0);  // (the handle: close)
}
static void tap_apps(int x, int y) {
  if (!open_all(apps)) return;
  if (y < 105) return sheet_set(apps, 0);  // (its title: back)
  const int i = app_at(x, y);
  if (i >= 0) sheet_set(apps, 0, true), go(APPS[i].view);
}
static void tap_home(int x, int y) {
  if (y < EDGE_Y && !pairing_shown()) return sheet_set(notes, LCD_H);  // (a tap on the top edge opens them too)
  switch (st) {
    case PAIRING:
      if (y > 395) pressed(), bt_cancel_pair(), changed = true;
      break;
    case CONFIRM:
      if (y > 390) pressed(), answer = x > 205 ? 1 : 0;
      break;
    case CONNECTED:
      if (const int k = face_key_at(x, y); k >= 0)
        pressed(), media_key(k == KEY_S_PLAY ? KEY_PLAY : k == KEY_S_NEXT ? KEY_NEXT : KEY_PREV);
      break;
    default:
      break;
  }
}
static void on_tap(int x, int y) {
  Serial.printf("tap %d,%d\n", x, y);
  if (out(notes)) return tap_notes(x, y);
  if (out(apps)) return tap_apps(x, y);
  if (side != 0) return;  // (on its way)
  if (view != HOME && y < 105) {  // a window's title: back
    if (view == W_OPEN || view == W_FACES) return go(HOME);
    if (view == W_SETTINGS) return sheet_set(apps, LCD_H, true), go(HOME);
    return go(view == W_DATE ? W_CLOCK : W_SETTINGS);
  }
  switch (view) {
    case HOME:
      tap_home(x, y);
      break;
    case W_OPEN:
      for (int i = 0; i < open_n; i++)
        if (abs(y - OPEN_Y(i)) <= 40) return x > OPEN_X ? open_close(i) : go(opened[i].at);
      break;
    case W_FACES: tap_faces(x, y); break;
    case W_SETTINGS:
      for (int k = 0; k < 4; k++)
        if (x >= TILE_X[k % 2] && x < TILE_X[k % 2] + TILE_W && y >= TILE_Y[k / 2] && y < TILE_Y[k / 2] + TILE_H) {
          static const View W[4] = {W_DISPLAY, W_BT, W_CLOCK, W_SYSTEM};
          return go(W[k]);
        }
      if (y > HAPTICS_Y - 35 && y < HAPTICS_Y + 35) go(W_HAPTICS);
      break;
    case W_DISPLAY:
      if (y > 140 && y < 200) set.bright = chip_at(x, 4), lcd_brightness(BRIGHT_V[set.bright]);
      else if (y > 250 && y < 312) set.sleep = chip_at(x, 3);
      else if (y > 312 && y < 376) set.sleep = 3 + chip_at(x, 3);
      else if (y > 390 && y < 460) set.palm = !set.palm;
      else break;
      save(), redraw = true;
      break;
    case W_HAPTICS:
      if (y <= 140 || y >= 200) break;
      set.haptic = chip_at(x, HAP_LEVELS), redraw = true;
      Serial.printf("haptics: touch %s, %d ms\n", HAP_S[set.haptic], HAP_TOUCH_MS[set.haptic]);
      save();  // (it says pressed(): the new strength is felt)
      break;
    case W_BT:
      if (y > 105 && y < 175) pressed(), bt_enable(!set.bt), changed = true;
      else if (!set.bt) break;
      else if (y > 305 && y < 385) {
        if (!f_bonds || arm(1)) bt_pair(), changed = true, face_now();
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

// ---------- Drags: the sheets, sideways ----------
// Whose a touch is, is settled where it begins, the same on every screen: near the top edge — the notifications', near
// the bottom — the apps', a little further in — theirs too, if it goes fast and straight. A tap (TAP_SLOP) or a drag
// mostly sideways is never a sheet's. An open sheet only closes, by a drag back from
// anywhere: what was under it is always seen between the two. A palm lets go of it.
// Sideways, either way, with no sheet out: a window goes off the face; on the face the open apps come over it.
static void drag_to(const TouchEv &e) {  // the finger is there now
  const int dx = e.x - drag_0.x, dy = e.y - drag_0.y, ms = max(1, (int)(e.ms - drag_0.ms));
  if (drag == DRAG_SIDE) {
    const float at = constrain(side_to + dx, -LCD_W, LCD_W);
    if (at != side) side = at, redraw = true;
    return;
  }
  if (drag == DRAG_SCROLL) {
    const float at = constrain(scroll_0 - dy, 0, cards_end());
    if (at != scroll) scroll = scroll_to = at, redraw = true;
    return;
  }
  if (drag == DRAG_WAIT && view == W_FACES && cards_end() && !drag_on && abs(dy) > TAP_SLOP && abs(dy) >= abs(dx)) {
    drag = DRAG_SCROLL, drag_on = true, scroll_0 = scroll;
    return drag_to(e);
  }
  if (!drag_on && abs(dx) > SIDE_SLOP && abs(dx) > 2 * abs(dy)) {
    if (drag == DRAG_CLOSE) return (void)(drag = DRAG_NONE);  // (a sheet is out)
    if (view == HOME) go(W_OPEN), side_to = -copysignf(LCD_W, dx);  // (side_to: where it goes back to, let go early)
    drag = DRAG_SIDE, drag_on = true;
    return drag_to(e);
  }
  const bool top = drag_sheet == &notes;
  const int d = top ? dy : -dy;  // (the way it opens: +)
  if (drag == DRAG_MAYBE && d >= 24 && d > 2 * abs(dx) && d * 4 >= ms) drag = DRAG_OPEN;  // (250 px/s)
  if (drag != DRAG_OPEN && drag != DRAG_CLOSE) return;
  if (!drag_on && ((drag == DRAG_OPEN ? d : -d) <= TAP_SLOP || abs(dx) > abs(dy))) return;
  drag_on = true;
  const float at = constrain(drag == DRAG_OPEN ? (top ? e.y : LCD_H - e.y) + 30 : LCD_H + d, 0, LCD_H);
  if (at != drag_sheet->at) drag_sheet->at = at, redraw = true;
}
static void on_touch(const TouchEv &e) {
  if (e.type == T_DOWN) {
    drag = DRAG_NONE, drag_0 = e, drag_on = hold_off = false;
    if (side != side_to) side_to != 0 ? go(HOME) : go(view);  // (still on its way: there at once)
    if (pairing_here()) return;
    drag = DRAG_WAIT;
    const int bottom = LCD_H - 1 - e.y;
    auto take = [](Sheet &h, int how) { drag_sheet = &h, drag = how; };
    if (notes.to > 0) take(notes, DRAG_CLOSE);
    else if (apps.to > 0) take(apps, DRAG_CLOSE);
    else if (e.y < PULL_Y) take(notes, DRAG_OPEN);
    else if (bottom < PULL_Y) take(apps, DRAG_OPEN);
    else if (view == W_FACES && cards_end()) {}  // (it goes up and down there: the sheets only from the edges)
    else if (e.y < PULL_FAST_Y) take(notes, DRAG_MAYBE);
    else if (bottom < PULL_FAST_Y) take(apps, DRAG_MAYBE);
  } else if (e.type == T_UP) {
    if (drag != DRAG_NONE && e.id == drag_0.id) {
      drag_to(e);  // (a swipe may begin and end between two frames)
      if (drag == DRAG_SCROLL) {  // (thrown: 0.2 s more of its speed)
        const float v = (float)(drag_0.y - e.y) / max(1, (int)(e.ms - drag_0.ms));
        scroll_to = constrain(scroll + v * 200, 0, cards_end()), redraw = true;
      } else if (drag == DRAG_SIDE) {
        const int dx = e.x - drag_0.x;
        const bool fast = abs(dx) >= 40 && abs(dx) * 2 >= (int)(e.ms - drag_0.ms);
        const bool done = fast || abs(dx) > LCD_W * 0.3f, opens = side_to != 0;  // (opens: the open apps, coming)
        if (opens ? done && dx * side_to < 0 : !done) side_to = 0;
        else if (!opens) side_to = copysignf(LCD_W, dx);
        redraw = true;
        Serial.printf("side: %s (moved %d in %lu ms)\n", side_to != 0 ? "to the face" : opens ? "the open apps" : "stays", dx,
                      (unsigned long)(e.ms - drag_0.ms));
      } else if (drag_sheet && dragged(*drag_sheet)) {
        const int dy = e.y - drag_0.y, d = drag_sheet == &notes ? dy : -dy;
        const bool fast = abs(d) * 2 >= (int)(e.ms - drag_0.ms);  // (500 px/s: a flick, however short)
        const float at = drag_sheet->at;
        const bool opens = drag == DRAG_OPEN ? at > LCD_H * 0.3f || (fast && d >= 40) : at >= LCD_H * 0.75f && !(fast && d <= -40);
        sheet_set(*drag_sheet, opens ? LCD_H : 0);
        Serial.printf("sheet: %s %s (from y %d, moved %d in %lu ms)\n", drag_sheet == &notes ? "notifications" : "apps",
                      opens ? "open" : "closed", drag_0.y, dy, (unsigned long)(e.ms - drag_0.ms));
      }
    }
    drag = DRAG_NONE;
  }
}

// The face held, the finger still (a palm and a swipe have ended the drag or moved it by then; a tap is shorter: TAP_MS)
static void hold_poll(const TouchEv &p) {
  if (drag == DRAG_NONE || drag_on || view != HOME || out(notes) || out(apps) || screen != AWAKE) return;
  if (abs(p.x - drag_0.x) > TAP_SLOP || abs(p.y - drag_0.y) > TAP_SLOP) return (void)(hold_off = true);
  if (hold_off || (int32_t)(millis() - drag_0.ms) < HOLD_MS) return;
  Serial.println("face: held");
  drag = DRAG_NONE, scroll = scroll_to = 0, go(W_FACES), haptics_touch(set.haptic);  // (the rest of this touch does nothing)
}

// ---------- The screen's sleep ----------
static void sleep_now() {  // a quick fade, then the panel off (screen_poll)
  if (screen != AWAKE) return;
  screen = FADING, fade_ms = millis(), drag_cancel(), haptics_stop();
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
    face_now();  // (wakes on the clock face)
    Serial.println("screen: asleep");
  } else if (screen == WAKING && lcd_wake() && (!face_asked || millis() - active_ms > 250)) {  // (the time of now, not of then)
    screen = AWAKE;
    draw(), redraw = false;
    lcd_dim(lcd_level);
    Serial.println("screen: awake");
  }
}

static void serial_poll() {  // (to compare on the watch, without another build)
  while (Serial.available()) {
    const int c = Serial.read();
    if (link_char(c)) continue;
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
  Serial.setTxBufferSize(4096), Serial.setRxBufferSize(4096);  // (256 of their own; 8 requests may come at once: 8 x 350)
  Serial.begin(115200);
  // Never wait for the computer: on a cable with nobody reading the port each line held loop() for up to 2 s (the core's
  // HWCDC: 20 tries of 100 ms). What does not fit is lost
  Serial.setTxTimeoutMs(0);
  while (!Serial && millis() < 1500) delay(10);  // (a computer on the USB: its first lines are seen)
  setCpuFrequencyMhz(240);                       // (as PopkaStudio: the frames are drawn at full speed)
  diag_begin();
  haptics_begin();
  settings_load();
  Serial.printf("settings: brightness %s, screen off after %s, cover to sleep %s, bluetooth %s, haptics %s\n", BRIGHT_S[set.bright],
                SLEEP_S[set.sleep], set.palm ? "on" : "off", set.bt ? "on" : "off", HAP_S[set.haptic]);
  lcd_level = BRIGHT_V[set.bright];
  Serial.println(lcd_begin() ? "display: ok" : "display: FAILED");
  i2c_begin();
  clock_begin();
  power_begin();
  haptics_power();
  faces_begin(face_state_now(clock_now(), true));  // (after the time and the battery: the first list has them)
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
      drag_cancel();
      if (set.palm && st != CONFIRM) sleep_now();
    } else if (screen != AWAKE) {
      if (e.type == T_TAP) wake();  // (the waking tap presses nothing)
    } else {
      active_ms = millis();
      if (e.type == T_TAP) tapping = true, on_tap(e.x, e.y), tapping = false;
      else on_touch(e);
    }
  }
  if (drag != DRAG_NONE) {  // where the finger is now
    const TouchEv p = touch_at();
    if (p.id == drag_0.id) drag_to(p), hold_poll(p), active_ms = millis();
  }

  mark(S_KEYS);
  media_poll(), haptics_poll();
  mark(S_BT);
  bt_poll();
  static State last = UNPAIRED;
  if (st != last) {
    if (st == CONFIRM) wake(), face_now(), haptics_buzz(120);  // (the code: wake for it)
    if (st == CONNECTED) {
      haptics_buzz(60);
      // A remote needs no fast link: every 30..60 ms, and it may sleep through 4 of them while it has nothing to
      // say (a key still goes at once). The phone decides; it is logged
      link_slow();
    }
    last = st, redraw = true;
  }
  link_poll(), guard_poll();
  if (pair_window && view == HOME) {  // the countdown
    static int shown = -1;
    const int left = (int)(pair_until - millis()) / 1000;
    if (left != shown) shown = left, redraw = true;
  }
  mark(S_CLOCK);
  // The clock: a new minute (a new second, when shown); the battery
  static int shown_t = -1;
  const tm now = clock_now();
  const bool secs_seen = set.secs && view == HOME && notes.at < 1 && apps.at < 1 && !pairing_shown();
  const int t = secs_seen ? now.tm_sec : now.tm_min;
  // (a face's next list is asked for, and it is drawn when it is there: face_dirty. The rest has the time in it too)
  const bool face_alone = view == HOME && side == 0 && notes.at < 1 && apps.at < 1 && rt_now && !pairing_shown();
  face_update(face_state_now(now, secs_seen && screen != ASLEEP));
  static bool alone_was;
  if (t != shown_t || alone_was != face_alone) {
    if (!face_alone) redraw = true;
    shown_t = t, alone_was = face_alone;
  }
  if (face_dirty) face_dirty = false, redraw = true;
  static uint32_t rev = UINT32_MAX;  // the choice of a face: the list, the previews (their time too)
  static int mini_min = -1;
  if (view == W_FACES && (rev != faces_rev || mini_min != now.tm_min)) {
    if (rev != faces_rev) armed_ms = 0;
    rev = faces_rev, mini_min = now.tm_min, scroll_to = min(scroll_to, (float)cards_end()), previews_ask(), redraw = true;
  }
  if (face_go_ms) {
    if (face_shown != face_go_n) face_go_ms = 0, view == W_FACES ? go(HOME) : (void)0;
    else if ((int32_t)(millis() - face_go_ms) > 3000) face_go_ms = 0;  // (it does not run: the choice stays)
  }
  static int shown_bat = -2;
  if (bat_pct != shown_bat) {
    shown_bat = bat_pct, redraw = true;
    if (bat_pct >= 0) hid->setBatteryLevel(bat_pct);  // (the phone shows it too)
  }
  // (signed: armed_ms may be 1 ms ahead, its | 1 — unsigned, it was over at once every other time)
  if (armed_ms && (int32_t)(millis() - armed_ms) > ARM_MS) armed_ms = 0, redraw = true;

  // The sheets going where they were let go
  bool moving = false;
  for (Sheet *h : {&notes, &apps}) {
    if (dragged(*h) || h->at == h->to) continue;
    h->at += (h->to - h->at) * 0.35f;
    if (fabsf(h->to - h->at) < 2) h->at = h->to;
    moving = redraw = true;
  }

  if (drag != DRAG_SCROLL && scroll != scroll_to) {
    scroll += (scroll_to - scroll) * 0.35f;
    if (fabsf(scroll_to - scroll) < 1) scroll = scroll_to;
    moving = redraw = true;
  }

  if (drag != DRAG_SIDE && side != side_to) {  // the window, sideways
    side += (side_to - side) * 0.35f;
    if (fabsf(side_to - side) < 2) side = side_to;
    if (side == side_to && side != 0) go(HOME);
    moving = redraw = true;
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
