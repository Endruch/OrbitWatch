#pragma once
#include "../faces/faces.h"
#include "widgets.h"

#define EDGE_Y 60

static void draw_plain(int ox, int oy) {
  char s[64];
  time_text(s, sizeof s, f_now);
  text(f_clock, s, LCD_W / 2 + ox, 200 + oy, INK);
  snprintf(s, sizeof s, "%s %d %s%s", tr_wday(f_now.tm_wday), f_now.tm_mday, tr_month(f_now.tm_mon),
           set.h24 ? "" : f_now.tm_hour < 12 ? "  AM" : "  PM");
  text_in(f_mid, s, LCD_W / 2 + ox, 318 + oy, RW, DIM);
}
static void draw_face() {
  static const int8_t SX[8] = {0, 5, 7, 5, 0, -5, -7, -5}, SY[8] = {-7, -5, 0, 5, 7, 5, 0, -5};
  const int k = f_now.tm_min & 7, ox = lroundf(SX[k] * aod_k), oy = lroundf(SY[k] * aod_k);
  if (rt_now) shapes_draw(*face_front, rt_now->blob, ox, oy);
  else if (faces_ready) draw_plain(ox, oy);
}
static FaceState face_state_now(const tm &t, bool secs_seen) {
  FaceState s = {};
  s.year = t.tm_year + 1900, s.hour = t.tm_hour, s.min = t.tm_min, s.wday = t.tm_wday, s.day = t.tm_mday, s.mon = t.tm_mon;
  s.secs = set.secs && !aod_calm();
  s.sec = !s.secs ? 0 : secs_seen ? t.tm_sec : face_want.sec;
  s.battery = bat_pct, s.charging = bat_charging, s.h24 = set.h24;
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
      text_in(f_mid, tr(L_pairing), 205, 290, RW, INK);
      button(440, tr(L_cancel), PANE, INK);
      break;
    }
    case CONFIRM: {
      text_in(f_mid, tr(L_pair_question), 205, 120, RW, INK);
      char s[8];
      snprintf(s, sizeof s, "%06lu", (unsigned long)code);
      rrect(25, 200, 360, 120, 28, PANE);
      text(f_big, s, 205, 262, INK);
      rrect(25, 400, 170, 76, 38, 0x3A1513);
      text_in(f_mid, tr(L_no), 110, 438, 140, BAD);
      rrect(215, 400, 170, 76, 38, OK);
      text_in(f_mid, tr(L_yes), 300, 438, 140, 0x000000);
      break;
    }
    default:
      circle(205, 175, 70, BAD);
      stroke(180, 150, 230, 200, 6, 0x000000), stroke(230, 150, 180, 200, 6, 0x000000);
      text_in(f_mid, tr(L_not_paired), 205, 290, RW, INK);
      break;
  }
}
static void draw_home() { pairing_shown() ? draw_pairing() : draw_face(); }
static void tap_home(int x, int y) {
  if (y < EDGE_Y && !pairing_shown()) return sheet_set(notes, notes_h());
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
