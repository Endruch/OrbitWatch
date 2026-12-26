#pragma once
#include "../board/display.h"
#include "app_view.h"
#include "charge.h"
#include "face_picker.h"
#include "home.h"
#include "motion.h"
#include "notes.h"
#include "ring.h"
#include "shell.h"
#include "talk.h"
#include "windows.h"
#include "theme_views.h"

struct Screen {
  void (*draw)();
  void (*tap)(int x, int y);
  View back;
  int (*end)();
};
static const Screen SCREENS[] = {
    {draw_home, tap_home, HOME},
    {draw_settings_w, tap_settings, HOME},
    {draw_display_w, tap_display, W_SETTINGS, display_end},
    {draw_bt_w, tap_bt, W_SETTINGS},
    {draw_clock_w, tap_clock, W_SETTINGS},
    {draw_time_w, tap_time, W_CLOCK},
    {draw_date_w, tap_date, W_CLOCK},
    {draw_haptics_w, tap_haptics, W_SETTINGS},
    {draw_calls_set_w, tap_calls_set, W_SETTINGS},
    {draw_system_w, tap_system, W_SETTINGS},
    {draw_calls_w, tap_calls, HOME, calls_end_y},
    {draw_call_w, tap_call, W_CALLS},
    {draw_open_w, tap_open, HOME},
    {draw_faces_w, tap_faces, HOME, cards_end},
    {draw_app_w, tap_app_w, HOME},
    {draw_note_w, tap_note, HOME, note_end},
    {draw_reply_w, tap_reply, W_NOTE, reply_end},
    {draw_talk_w, tap_talk, W_CALLS},
};
static_assert(sizeof SCREENS / sizeof SCREENS[0] == VIEW_N, "one screen for each view");

static int view_end() { return themed(surf_view()) ? (int)themed_end(surf_view()) : SCREENS[view].end ? SCREENS[view].end() : 0; }

static void paint_under() { fill(BG), side_over ? draw_app_w() : draw_home(); }
static void paint_side() {
  paint_under();
  draw_dx = (int)side;
  const Surface own = surf_view();
  rrect(0, 0, LCD_W, LCD_H, 44, BG), themed(own) ? themed_draw(own, 0) : SCREENS[view].draw();
  draw_dx = 0;
}
static void paint_view() {
  if (side != 0 && side_motion().n && !layered) {
    static float at;
    at = side;
    return posed(side_motion(), 1 - fabsf(at) / LCD_W, at < 0 ? -1 : 1, paint_under, [] {
      side = 0, paint_view(), side = at;
    });
  }
  if (side != 0) return paint_side();
  fill(BG);
  const Surface own = surf_view();
  themed(own) ? themed_draw(own, 0) : SCREENS[view].draw();
}
static void sheet_full(Sheet &h, void (*draw)()) {
  const float at = h.at;
  h.at = LCD_H, draw(), h.at = at;
}
static void paint_apps() {
  const Motion &m = theme_motion[M_APPS];
  if (apps.at <= 0.5f) return paint_view();
  if (m.n && !layered) return posed(m, apps.at / LCD_H, 1, paint_view, [] { theme_motion[M_APPS].clear ? themed_draw(SURF_MENU, 0) : sheet_full(apps, draw_apps); });
  if (!open_all(apps) && clip0 < LCD_H - apps.at + 44) paint_view();
  draw_apps();
}
static void paint_notes() {
  const Motion &m = theme_motion[M_NOTES];
  if (notes.at <= 0.5f) return paint_apps();
  if (m.n && !layered) return posed(m, notes.at / LCD_H, 1, paint_apps, [] { theme_motion[M_NOTES].clear ? themed_draw(SURF_NOTES, 0) : sheet_full(notes, draw_notes); });
  if (!open_all(notes) && clip1 > notes.at - 44) paint_apps();
  draw_notes();
}
static void paint_peek() {
  if (peek.at <= 0) return paint_notes();
  if (!themed(SURF_PEEK)) return paint_notes(), draw_peek();
  const Motion &m = theme_motion[M_PEEK];
  if (m.n && !layered) return posed(m, peek.at, 1, paint_notes, [] { themed_draw(SURF_PEEK, 0); });
  paint_notes(), themed_draw(SURF_PEEK, lroundf((peek.at - 1) * themed_tall(SURF_PEEK)));
}
static void paint_now() { ring_shown ? draw_ring() : charge_on ? draw_charge() : paint_peek(); }
static void paint() {
  if (!shift.on) return paint_now();
  posed(theme_motion[shift.kind], shift.k, 1, [] { memcpy(fb, fx_mem(FX_SHOT) + clip0 * LCD_W, (clip1 - clip0) * LCD_W * 2); }, paint_now);
}
static void draw() {
  const Stage was = mark(S_DRAW);
  const uint32_t t0 = micros();
  f_bonds = bonds(), f_left = max(0, (int)(pair_until - millis()) / 1000), f_now = clock_now();
  shift_step();
  faces_lock();
  lcd_frame(paint);
  faces_unlock();
  shift_done();
  if (screen != FADING && drag == DRAG_NONE && notes.at == notes.to && apps.at == apps.to && side == side_to)
    Serial.printf("frame: %02d:%02d:%02d, %lu ms (drawing %lu, waiting for the bus %lu, for TE %lu; %lu bands sent)\n",
                  f_now.tm_hour, f_now.tm_min, f_now.tm_sec, (micros() - t0) / 1000, f_paint_us / 1000, f_wait_us / 1000,
                  f_te_us / 1000, f_sent);
  mark(was);
}
