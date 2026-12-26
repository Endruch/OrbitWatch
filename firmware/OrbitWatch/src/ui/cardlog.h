#pragma once
#include "../board/card.h"
#include "../board/power.h"
#include "ring.h"
#include "sleep.h"

#define TICK_MS 30000
#define LOW_PCT 5

static uint32_t cpu_fast_ms;
static uint32_t cardlog_at;

static void card_event(const char *what, const char *detail = "") {
  static const char *const SCREENS_S[] = {"on", "fading", "off", "waking", "always"};
  static uint32_t fast, last;
  if (!card_on) return;
  const uint32_t now = millis(), took = now - last;
  const tm t = clock_now();
  const char *s = screen == AWAKE ? SCREENS_S[0] : screen == FADING ? SCREENS_S[1] : screen == ASLEEP ? SCREENS_S[2] : screen == WAKING ? SCREENS_S[3] : SCREENS_S[4];
  char b[220];
  snprintf(b, sizeof b, "%04d-%02d-%02d %02d:%02d:%02d,%lu,%s,%d,%d,%d,%d,%s,%d,%lu,%d,%d,%s\n", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
           t.tm_hour, t.tm_min, t.tm_sec, (unsigned long)now, what, bat_pct, bat_mv, (int)bat_usb, (int)bat_charging, s, (int)view,
           (unsigned long)(took ? min<uint32_t>(100, (cpu_fast_ms - fast) * 100 / took) : 0), (int)(st == CONNECTED), (int)set.light, detail);
  fast = cpu_fast_ms, last = now;
  if (card_put(b)) card_now.lines++;
}
static void cardlog_turn(bool on, const char *why) {
  if (on == card_on) return;
  if (on && !card_start()) return (void)(card_now.state = CARD_FAILED);
  if (on) card_now = {CARD_ON, 0, 0, 0}, cardlog_at = millis(), card_trouble = 0;
  char d[60];
  snprintf(d, sizeof d, "%s; firmware " FIRMWARE "; always on %s; sleep %u s", why, set.aod ? "on" : "off", SLEEP_V[set.sleep]);
  card_event(on ? "start" : "stop", d);
  if (on) card_flush();
  else card_stop(), card_now.state = CARD_OFF;
  prefs.putBool("cardlog", on);
}
static void cardlog_begin() {
  if (prefs.getBool("cardlog", false)) cardlog_turn(true, "after a restart");
}
static void cardlog_touch(const TouchEv &e) {
  static TouchEv d;
  if (!card_on) return;
  char b[60];
  if (e.type == T_DOWN) d = e;
  else if (e.type == T_PALM) card_event("palm");
  else if (e.type == T_UP && e.id == d.id) {
    const bool still = abs(e.x - d.x) <= TAP_SLOP && abs(e.y - d.y) <= TAP_SLOP;
    snprintf(b, sizeof b, "%d %d to %d %d; %lu ms", d.x, d.y, e.x, e.y, (unsigned long)(e.ms - d.ms));
    card_now.touches++, card_event(!still ? "swipe" : e.ms - d.ms < TAP_MS ? "tap" : "hold", b);
  }
}
static void cardlog_poll() {
  static uint32_t tick, note;
  static int pct, lit, link, usb, charge, light, ring, where;
  if (card_ask >= 0) {
    const bool on = card_ask;
    card_ask = -1, cardlog_turn(on, "asked in the app");
  }
  if (!card_on) return;
  card_now.secs = (millis() - cardlog_at) / 1000;
  card_now.state = card_trouble == 1 ? CARD_NONE : card_trouble ? CARD_FAILED : CARD_ON;
  auto seen = [](int &was, int now, const char *what) {
    if (was != now) was = now, card_event(what);
  };
  seen(lit, screen, "screen"), seen(where, view, "view"), seen(link, st == CONNECTED, "phone"), seen(usb, bat_usb, "usb");
  seen(charge, bat_charging, "charging"), seen(light, set.light, "brightness"), seen(ring, ring_shown, "call");
  if (peek.id != note && (note = peek.id)) card_event("note");
  if (bat_pct != pct) {
    seen(pct, bat_pct, "percent");
    if (pct <= LOW_PCT) card_flush();
  }
  if (millis() - tick >= TICK_MS) tick = millis(), card_event("tick");
}
