#pragma once
#include "calls.h"
#include "home.h"
#include "ring.h"

#define TALK_X (LCD_W / 2)
#define TALK_END_Y 415
#define TALK_END_R 44

static const char *talk_title() { return text_w(f_mid, talk.name) ? talk.name : *talk.num ? talk.num : tr(L_private_number); }
static const char *talk_word() { return talk.end == DIAL_FAILED ? reject_word(talk.why) : ""; }
static void talk_clock(char *s, size_t n) {
  const uint32_t t = talk_secs();
  if (talk.state != TALK_ON) *s = 0;
  else if (t < 3600) snprintf(s, n, "%lu:%02lu", (unsigned long)t / 60, (unsigned long)t % 60);
  else snprintf(s, n, "%lu:%02lu:%02lu", (unsigned long)t / 3600, (unsigned long)t / 60 % 60, (unsigned long)t % 60);
}

static void draw_talk_w() {
  char s[16];
  header("");
  handset(TALK_X, 115, 0.85f, OK, false);
  const char *const title = talk_title();
  text_in(f_mid, title, TALK_X, 205, RW, INK);
  if (title != talk.num) text_in(f_small, talk.num, TALK_X, 248, RW, DIM);
  talk_clock(s, sizeof s);
  if (*s) text(f_mid, s, TALK_X, 300, INK);
  if (talk.state == TALK_DIALING)
    for (int i = 0; i < 3; i++) circle(TALK_X - 24 + i * 24, 300, 6, (int)(millis() / 400 % 3) == i ? INK : OFFC);
  text_in(f_small, talk_word(), TALK_X, 345, RW, BAD);
  circle(TALK_X, TALK_END_Y, TALK_END_R, talk.end == DIAL_WAIT ? OFFC : BAD);
  handset(TALK_X, TALK_END_Y, 0.7f, 0xFFFFFF, true);
}
static void talk_end() {
  if (view == W_TALK && talking() && talk.end != DIAL_WAIT) pressed(), talk_hangup(), redraw = true;
}
static void tap_talk(int x, int y) {
  if (hypotf(x - TALK_X, y - TALK_END_Y) <= TALK_END_R + 14) talk_end();
}

static void talk_watch() {
  static uint32_t id, shown;
  static View from;
  static bool dark;
  talk_poll();
  const bool was = dark;
  dark = screen == ASLEEP || screen == AMBIENT;
  if (!talking()) {
    id = 0, talk_changed = false;
    if (view == W_TALK) drag_cancel(), go(from == W_CALLS && calls_seen() != CALLS_LIST ? HOME : from);
    return;
  }
  const bool woke = was && !dark && view == HOME;
  if (!dark && screen != FADING && !pairing_shown() && (id != talk.id || woke)) {
    if (id != talk.id) from = view == W_CALL || view == W_CALLS || (view == W_TALK && from == W_CALLS) ? W_CALLS : HOME;
    id = talk.id;
    if (view != W_TALK) drag_cancel(), sheet_set(notes, 0, true), sheet_set(apps, 0, true), go(W_TALK);
  }
  const uint32_t now = talk.state == TALK_DIALING ? millis() / 400 : talk_secs();
  if (talk_changed || now != shown) talk_changed = false, shown = now, redraw = redraw || view == W_TALK;
}
