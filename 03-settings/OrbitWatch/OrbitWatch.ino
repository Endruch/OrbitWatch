// OrbitWatch — our own firmware for the Waveshare ESP32-S3-Touch-AMOLED-2.06.
//   bt.h       — Bluetooth: pairing with a code, bonding, the link (a HID media remote)
//   display.h  — the panel and drawing; touch.h — taps and a palm; settings.h — what the user set (kept in flash)
// The screens: Home (the Bluetooth state; its keys when connected) and Settings › Display, Bluetooth.
// The screen sleeps after the set time without a tap (not while pairing), or at once under a palm; a tap wakes it
// (that tap presses nothing) and it wakes by itself for a pairing code.
#include "display.h"
#include "touch.h"
#include "settings.h"
#include "bt.h"

#define PIN_MOTOR 18
#define ARM_MS 3000  // a second tap within this does what the first one only armed

enum View { HOME, MENU, DISPLAY_SET, BT_SET };
static View view = HOME;
static bool redraw = true, asleep;
static uint32_t active_ms;     // the last tap (or what woke the screen)
static uint32_t armed_ms;      // a two-tap button armed (0: none)
static int armed_what;

static void buzz(int ms) { digitalWrite(PIN_MOTOR, 1), delay(ms), digitalWrite(PIN_MOTOR, 0); }
static void go(View v) { view = v, armed_ms = 0, redraw = true; }
static bool armed(int what) { return armed_ms && armed_what == what; }
static bool arm(int what) {  // true on the second tap
  if (armed(what)) return armed_ms = 0, true;
  armed_ms = millis() | 1, armed_what = what, redraw = true;
  return false;
}

// ---------- Drawing: the parts ----------
#define BG 0x000000
#define INK 0xFFFFFF
#define DIM 0x8A8F98
#define ACC 0x4C8DFF
#define OK 0x34C759
#define BAD 0xFF453A
#define PANE 0x1C1E22
#define OFFC 0x3A3C42
#define X0 28                  // the rows' left edge (the glass's corners are round)
#define RW (LCD_W - 2 * X0)    // their width

static void button(int y, const char *s, uint32_t c, uint32_t ink = 0x000000) {
  rrect(45, y - 36, 320, 72, 36, c);
  text(f_mid, s, LCD_W / 2, y, ink);
}
static void gear(int cx, int cy, uint32_t c) {  // the Settings sign
  for (int i = 0; i < 8; i++) {
    const float a = i * PI / 4;
    stroke(cx + cosf(a) * 10, cy + sinf(a) * 10, cx + cosf(a) * 16, cy + sinf(a) * 16, 3.5f, c);
  }
  ring(cx, cy, 12, 5, c, BG);
}
static void chevron(int x, int y, bool left, uint32_t c) {
  const int d = left ? 1 : -1;
  stroke(x + 6 * d, y - 11, x - 5 * d, y, 2.5f, c), stroke(x - 5 * d, y, x + 6 * d, y + 11, 2.5f, c);
}
static void header(const char *s) {  // a sub-screen's title; tapping it goes back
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
static void chips(int y, int n, const char *const *s, int sel) {  // a row of choices, sel the chosen one
  const int w = (RW - (n - 1) * 8) / n;
  for (int i = 0; i < n; i++) {
    const int x = X0 + i * (w + 8);
    rrect(x, y - 28, w, 56, 28, i == sel ? ACC : PANE);
    text(f_small, s[i], x + w / 2, y, i == sel ? 0x000000 : INK);
  }
}
static int chip_at(int x, int n) { return constrain((x - X0) * n / RW, 0, n - 1); }

// ---------- The screens ----------
static int f_bonds, f_left;  // taken once a frame: the bonds, the pairing window's seconds left
static void draw_home() {
  if (st != CONFIRM && st != PAIRING) {
    text(f_small, NAME, LCD_W / 2 - 14, 50, DIM);
    gear(LCD_W / 2 + text_w(f_small, NAME) / 2 + 10, 50, DIM);
  }
  switch (st) {
    case UNPAIRED:
      ring(205, 175, 70, 6, DIM, BG);
      text(f_mid, "?", 205, 175, DIM);
      text(f_mid, "Not paired", 205, 290, INK);
      text(f_small, "Tap Pair, then find", 205, 335, DIM);
      text(f_small, NAME " on the phone", 205, 368, DIM);
      button(440, "Pair", ACC);
      break;
    case PAIRING: {
      ring(205, 175, 70, 6, ACC, BG);
      char s[16];
      snprintf(s, sizeof s, "%d", f_left);
      text(f_mid, s, 205, 175, ACC);
      text(f_mid, "Pairing", 205, 290, INK);
      text(f_small, "Phone: Settings > Bluetooth", 205, 335, DIM);
      text(f_small, "> Pair new device > " NAME, 205, 368, DIM);
      button(440, "Cancel", PANE, INK);
      break;
    }
    case CONFIRM: {
      text(f_mid, "Pair with phone?", 205, 120, INK);
      text(f_small, "Is the code the same?", 205, 160, DIM);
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
    case CONNECTING:
      ring(205, 175, 70, 6, ACC, BG);
      text(f_mid, "Connecting", 205, 290, INK);
      text(f_small, peer, 205, 335, DIM);
      break;
    case CONNECTED:
      circle(205, 175, 70, OK);
      stroke(172, 177, 196, 201, 6, 0x000000), stroke(196, 201, 240, 152, 6, 0x000000);
      text(f_mid, "Connected", 205, 290, INK);
      text(f_small, peer, 205, 330, DIM);
      rrect(45, 365, 150, 64, 32, PANE), text(f_mid, "|<", 120, 397, INK);
      rrect(215, 365, 150, 64, 32, PANE), text(f_mid, ">|", 290, 397, INK);
      button(465, "Play / Pause", ACC);
      break;
    case WAITING:
      ring(205, 175, 70, 6, DIM, BG);
      text(f_mid, "...", 205, 168, DIM);
      text(f_mid, "Paired", 205, 290, INK);
      text(f_small, "Waiting for the phone", 205, 335, DIM);
      text(f_small, "(Bluetooth on, in range)", 205, 368, DIM);
      break;
    case FAILED:
      circle(205, 175, 70, BAD);
      stroke(180, 150, 230, 200, 6, 0x000000), stroke(230, 150, 180, 200, 6, 0x000000);
      text(f_mid, "Not paired", 205, 290, INK);
      text(f_small, "Rejected or timed out", 205, 335, DIM);
      break;
    case BT_OFF:
      ring(205, 175, 70, 6, OFFC, BG);
      text(f_mid, "Off", 205, 175, DIM);
      text(f_mid, "Bluetooth off", 205, 290, INK);
      button(440, "Turn on", ACC);
      break;
  }
}
static const char *bt_word() {
  switch (st) {
    case CONNECTED: return "Connected";
    case CONNECTING: return "Connecting";
    case WAITING: return "Waiting for the phone";
    case PAIRING: case CONFIRM: return "Pairing";
    case BT_OFF: return "Off";
    default: return "Not paired";
  }
}
static void draw_menu() {
  header("Settings");
  row(160, "Display", BRIGHT_S[set.bright], true);
  row(245, "Bluetooth", st == CONNECTED ? "Connected" : set.bt ? "On" : "Off", true);
  text(f_small, NAME " - step 03", LCD_W / 2, 440, OFFC);
}
static void draw_display_set() {
  header("Display");
  text(f_small, "Brightness", X0 + 12, 125, DIM, LEFT);
  chips(170, 4, BRIGHT_S, set.bright);
  text(f_small, "Screen off after", X0 + 12, 235, DIM, LEFT);
  chips(280, 3, SLEEP_S, set.sleep < 3 ? set.sleep : -1);
  chips(344, 3, SLEEP_S + 3, set.sleep >= 3 ? set.sleep - 3 : -1);
  row(425, "Cover to sleep");
  toggle(X0 + RW - 14, 425, set.palm);
}
static void draw_bt_set() {
  header("Bluetooth");
  row(140, "Bluetooth");
  toggle(X0 + RW - 14, 140, set.bt);
  rrect(X0, 192, RW, 96, 28, PANE);
  const uint32_t c = st == CONNECTED ? OK : st == BT_OFF ? DIM : INK;
  text(f_mid, bt_word(), LCD_W / 2, 225, c);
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

static void paint() {  // one band (display.h: lcd_frame) — draws only
  fill(BG);
  switch (view) {
    case HOME: draw_home(); break;
    case MENU: draw_menu(); break;
    case DISPLAY_SET: draw_display_set(); break;
    case BT_SET: draw_bt_set(); break;
  }
}
static void draw() {
  const uint32_t t0 = micros();
  f_bonds = bonds(), f_left = max(0, (int)(pair_until - millis()) / 1000);  // (the same in every band)
  const uint32_t t1 = micros();
  lcd_frame(paint);
  Serial.printf("frame: %lu ms (before %lu, drawing %lu, waiting for the bus %lu; %lu bands sent)\n",
                (micros() - t0) / 1000, (t1 - t0) / 1000, f_paint_us / 1000, f_wait_us / 1000, f_sent);
}

// ---------- Taps ----------
static void tap_home(int x, int y) {
  if (y < 95 && st != CONFIRM && st != PAIRING) return go(MENU);
  switch (st) {
    case UNPAIRED:
      if (y > 395) bt_pair(), changed = true;
      break;
    case PAIRING:
      if (y > 395) bt_cancel_pair(), changed = true;
      break;
    case CONFIRM:
      if (y > 390) answer = x > 205 ? 1 : 0;
      break;
    case CONNECTED:
      if (y > 340 && y < 432) media_key(x < 205 ? KEY_PREV : KEY_NEXT);
      else if (y >= 432) media_key(KEY_PLAY);
      break;
    case BT_OFF:
      if (y > 395) bt_enable(true), changed = true;
      break;
    default:
      break;
  }
}
static void on_tap(int x, int y) {
  Serial.printf("tap %d,%d\n", x, y);
  if (view != HOME && y < 105) return go(view == MENU ? HOME : MENU);  // the header: back
  switch (view) {
    case HOME:
      tap_home(x, y);
      break;
    case MENU:
      if (y > 120 && y < 200) go(DISPLAY_SET);
      else if (y > 205 && y < 285) go(BT_SET);
      break;
    case DISPLAY_SET:
      if (y > 140 && y < 200) set.bright = chip_at(x, 4), lcd_brightness(BRIGHT_V[set.bright]);
      else if (y > 250 && y < 312) set.sleep = chip_at(x, 3);
      else if (y > 312 && y < 376) set.sleep = 3 + chip_at(x, 3);
      else if (y > 390 && y < 460) set.palm = !set.palm;
      else break;
      settings_save(), redraw = true;
      break;
    case BT_SET:
      if (y > 105 && y < 175) bt_enable(!set.bt), changed = true;
      else if (!set.bt) break;
      else if (y > 305 && y < 385) {
        if (!bonds() || arm(1)) bt_pair(), changed = true, go(HOME);
      } else if (y > 390 && y < 470 && bonds()) {
        if (arm(2)) bt_forget(), changed = true;
      }
      break;
  }
}

// ---------- The screen's sleep ----------
static void sleep_now() {
  if (asleep) return;
  for (int i = 7; i >= 0; i--) lcd_dim(lcd_level * i / 8), delay(25);  // (a quick fade)
  lcd_sleep(true), asleep = true;
  go(HOME);  // (wakes on Home)
  Serial.println("screen: asleep");
}
static void wake() {
  active_ms = millis();
  if (!asleep) return;
  lcd_sleep(false), asleep = false;
  draw(), redraw = false;
  lcd_dim(lcd_level);
  Serial.println("screen: awake");
}

// (the log, at the start: how long each kind of drawing takes over a whole frame — what makes a frame slow)
static int bench_k;
static void bench_paint() {
  fill(BG);
  switch (bench_k) {
    case 1: rrect(45, 100, 320, 72, 36, ACC); break;
    case 2: circle(205, 250, 70, OK); break;
    case 3: text(f_mid, "Pair new phone", 205, 250, INK); break;
    case 4: text(f_small, "Waiting for the phone", 205, 250, INK); break;
    case 5: text(f_big, "123456", 205, 250, INK); break;
    case 6: stroke(172, 177, 196, 201, 6, 0x000000); break;
    case 7: gear(205, 250, DIM); break;
  }
}
static uint32_t bench_us[8];
static const char *const BENCH_NAMES[] = {"fill+hash", "button", "circle", "text mid", "text small", "text big", "stroke", "gear"};
static void bench() {
  for (bench_k = 0; bench_k < 8; bench_k++) {
    memset(sent_hash, 0, sizeof sent_hash);
    lcd_frame(bench_paint);
    bench_us[bench_k] = f_paint_us;
  }
  memset(sent_hash, 0, sizeof sent_hash);
}
static void bench_log() {  // (5 s after the start too: the computer may not have been listening at the start)
  for (int k = 0; k < 8; k++) Serial.printf("bench: %-10s %lu us\n", BENCH_NAMES[k], bench_us[k]);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 4000) delay(10);  // (a computer on the USB: its first lines are seen)
  setCpuFrequencyMhz(240);                       // (as PopkaStudio: the frames are drawn at full speed)
  pinMode(PIN_MOTOR, OUTPUT), digitalWrite(PIN_MOTOR, 0);
  settings_load();
  lcd_level = BRIGHT_V[set.bright];
  Serial.printf("settings: brightness %s, screen off after %s, cover to sleep %s, bluetooth %s\n", BRIGHT_S[set.bright],
                SLEEP_S[set.sleep], set.palm ? "on" : "off", set.bt ? "on" : "off");
  Serial.println(lcd_begin() ? "display: ok" : "display: FAILED");
  bench(), bench_log();
  touch_begin();
  bt_begin();
  bt_settle();
  active_ms = millis();
}

void loop() {
  static bool logged;
  if (!logged && millis() > 5000) logged = true, bench_log();
  int x, y;
  const int t = touch_get(x, y);
  if (t == T_TAP) {
    if (asleep) wake();  // (the waking tap presses nothing)
    else active_ms = millis(), on_tap(x, y);
  } else if (t == T_PALM) {
    Serial.printf("touch: palm%s\n", !set.palm ? " (Cover to sleep is off)" : asleep ? " (asleep already)" : "");
    if (!asleep && set.palm && st != CONFIRM) sleep_now();
  }

  bt_poll();
  static State last = UNPAIRED;
  if (st != last) {
    if (st == CONFIRM) wake(), go(HOME), buzz(120);  // (a pairing code: the screen wakes for it)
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
  if (armed_ms && millis() - armed_ms > ARM_MS) armed_ms = 0, redraw = true;

  const uint32_t idle_s = SLEEP_V[set.sleep];
  const bool busy = st == PAIRING || st == CONFIRM || st == FAILED;
  if (!asleep && idle_s && !busy && millis() - active_ms > idle_s * 1000) sleep_now();
  if (busy) active_ms = millis();

  if (redraw && !asleep) redraw = false, draw();
  delay(20);
}
