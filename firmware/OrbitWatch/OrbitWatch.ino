#define FIRMWARE "0.13"
#include "src/board/clock.h"
#include "src/board/diag.h"
#include "src/board/display.h"
#include "src/board/haptics.h"
#include "src/board/power.h"
#include "src/board/touch.h"
#include "src/faces/faces.h"
#include "src/link/bt.h"
#include "src/link/cts.h"
#include "src/link/link.h"
#include "src/link/theme.h"
#include "src/settings.h"
#include "src/ui/gestures.h"
#include "src/ui/sleep.h"

static void serial_poll() {
  while (Serial.available()) {
    const int c = Serial.read();
    if (link_char(c)) continue;
    if (c == '4' || c == '8') lcd_px_slow = c == '4', Serial.printf("display: pixels at %d MHz\n", lcd_px_slow ? 40 : 80);
    else if (c == 't') te_on = !te_on, te_missed = 0, Serial.printf("display: TE %s\n", te_on ? "waited for" : "ignored");
    else continue;
    memset(sent_hash, 0, sizeof sent_hash), redraw = true;
  }
}
static void log_faults() {
  static uint32_t at, fails, resets, dropped, te;
  const uint32_t took = millis() - at;
  if (took < 1000) return;
  if (i2c_fails != fails || i2c_resets != resets || tp_dropped != dropped)
    Serial.printf("bus: failed %lu, reset %lu; touches left out %lu\n", i2c_fails, i2c_resets, tp_dropped);
  fails = i2c_fails, resets = i2c_resets, dropped = tp_dropped;
  if ((int32_t)(millis() - bus_beat_ms) > 3000) Serial.println("bus: its task stands still");
  static int said;
  if (at && screen == AWAKE && said < 5) said++, Serial.printf("display: TE %lu a second\n", (te_count - te) * 1000 / took);
  te = te_count, at = millis();
}
static void touch_poll() {
  TouchEv e;
  while (touch_get(e)) {
    if (ring_touch(e)) continue;
    if (e.type == T_PALM) {
      Serial.printf("touch: palm%s\n", !set.palm ? " (Cover to sleep is off)" : screen != AWAKE ? " (asleep already)" : "");
      const bool over = charge_on;
      drag_cancel(), charge_off(), peek_off();
      if (set.palm && st != CONFIRM) sleep_now(true, over);
    } else if (screen != AWAKE) {
      if (e.type == T_TAP) wake();
    } else {
      active_ms = millis();
      if (charge_on) charge_off(), charge_touch = e.id;
      if (e.id == charge_touch) continue;
      charge_touch = -1;
      if (e.type == T_TAP) tapping = true, on_tap(e.x, e.y), tapping = false;
      else on_touch(e);
    }
  }
  if (drag != DRAG_NONE) {
    const TouchEv p = touch_at();
    if (p.id == drag_0.id) drag_to(p), hold_poll(p), active_ms = millis();
  }
}
static void link_watch() {
  static State last = UNPAIRED;
  if (st != last) {
    if (st == CONFIRM) wake(), face_now(), haptics_buzz(120);
    if (st == CONNECTED) {
      haptics_buzz(60);
      link_slow();
    }
    last = st, redraw = true;
  }
}
static void countdown_watch() {
  if (pair_window && view == HOME) {
    static int shown = -1;
    const int left = (int)(pair_until - millis()) / 1000;
    if (left != shown) shown = left, redraw = true;
  }
}
static void time_watch(const tm &now) {
  static int shown_t = -1;
  const bool secs_seen = set.secs && !aod_calm() && view == HOME && notes.at < 1 && apps.at < 1 && !pairing_shown();
  const int t = secs_seen ? now.tm_sec : now.tm_min;
  const bool face_alone = view == HOME && side == 0 && notes.at < 1 && apps.at < 1 && rt_now && !pairing_shown();
  face_update(face_state_now(now, secs_seen && screen != ASLEEP));
  static bool alone_was;
  if (t != shown_t || alone_was != face_alone) {
    if (!face_alone) redraw = true;
    shown_t = t, alone_was = face_alone;
  }
  if (face_dirty) face_dirty = false, redraw = true;
}
static void sync_watch() {
  if (time_changed) time_changed = false, redraw = true;
  if (theme_poll()) redraw = true;
  if (lang_poll()) redraw = theme_fresh = face_fresh = true;
}
static void charge_watch() {
  static bool usb = bat_usb;
  const bool in = bat_usb && !usb;
  usb = bat_usb;
  if (in) {
    if (set.touch) haptics_buzz(120);
    if (!pairing_shown()) {
      charge_back = screen == ASLEEP || screen == FADING || screen == AMBIENT;
      charge_on = true, charge_ms = millis(), charge_touch = touch_at().id;
      drag_cancel(), wake();
    }
  }
  if (!charge_on || screen == WAKING) return;
  if (pairing_shown()) return charge_off();
  if (usb && millis() - charge_ms < CHARGE_MS) return;
  charge_off();
  if (charge_back) sleep_now(false, true);
}
static void battery_watch() {
  bt_battery(bat_pct, bat_charging);
  fill_watch();
  static int shown_bat = -2;
  static bool shown_charging, shown_usb;
  if (bat_pct != shown_bat || bat_charging != shown_charging || bat_usb != shown_usb) {
    shown_bat = bat_pct, shown_charging = bat_charging, shown_usb = bat_usb, redraw = true;
  }
}

void setup() {
  Serial.setTxBufferSize(4096), Serial.setRxBufferSize(4096);
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);
  while (!Serial && millis() < 1500) delay(10);
  setCpuFrequencyMhz(240);
  diag_begin();
  haptics_begin();
  settings_load();
  fill_load();
  theme_begin();
  Serial.printf("settings: brightness %s, screen off after %u s, always on %s, cover to sleep %s, bluetooth %s, haptics %s\n", en(BRIGHT_W[bright_level()]),
                SLEEP_V[set.sleep], set.aod ? "on" : "off", set.palm ? "on" : "off", set.bt ? "on" : "off", en(HAP_W[hap_level(set.touch)]));
  lcd_level = set.light;
  Serial.println(lcd_begin() ? "display: ok" : "display: FAILED");
  i2c_begin();
  clock_begin();
  power_begin();
  haptics_power();
  calls_begin(), lang_begin(), notes_begin();
  faces_begin(face_state_now(clock_now(), true));
  touch_begin();
  bt_begin();
  bt_settle();
  active_ms = millis();
  enableLoopWDT();
}

void loop() {
  diag_loop();
  log_faults(), serial_poll();
  mark(S_TOUCH);
  touch_poll();
  mark(S_KEYS);
  media_poll(), haptics_poll();
  mark(S_BT);
  bt_poll(), link_watch(), link_poll(), time_poll(), guard_poll(), countdown_watch();
  mark(S_CLOCK);
  const tm now = clock_now();
  time_watch(now), picker_watch(now), app_watch(now), theme_watch(now), calls_watch(), ring_watch(), notes_watch(), sync_watch(), battery_watch(), charge_watch(), armed_poll();
  const bool moving = motion_poll();
  mark(S_SCREEN);
  idle_poll(), screen_poll();
  if (redraw && screen_lit() && !theme_waits()) redraw = false, draw();
  mark(S_REST);
  delay(moving || drag != DRAG_NONE || screen == WAKING || (screen == FADING && fade_aod) ? 1 : 15);
}
