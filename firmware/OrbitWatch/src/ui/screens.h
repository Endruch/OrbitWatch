#pragma once
#include "../board/display.h"
#include "app_view.h"
#include "charge.h"
#include "face_picker.h"
#include "home.h"
#include "notes.h"
#include "shell.h"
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
};
static_assert(sizeof SCREENS / sizeof SCREENS[0] == VIEW_N, "one screen for each view");

static int view_end() { return themed(surf_view()) ? (int)themed_end(surf_view()) : SCREENS[view].end ? SCREENS[view].end() : 0; }

static void paint_view() {
  fill(BG);
  const Surface own = surf_view();
  auto show = [&] { themed(own) ? themed_draw(own, 0) : SCREENS[view].draw(); };
  if (side == 0) return show();
  draw_home();
  draw_dx = (int)side;
  rrect(0, 0, LCD_W, LCD_H, 44, BG), show();
  draw_dx = 0;
}
static void paint() {
  if (charge_on) return draw_charge();
  const bool by_notes = open_all(notes) || clip1 <= notes.at - 44;
  const bool by_apps = open_all(apps) || clip0 >= LCD_H - apps.at + 44;
  if (!by_notes) {
    if (!by_apps) paint_view();
    if (apps.at > 0.5f) draw_apps();
  }
  if (notes.at > 0.5f) draw_notes();
  if (peek.at > 0) draw_peek();
}
static void draw() {
  const Stage was = mark(S_DRAW);
  const uint32_t t0 = micros();
  f_bonds = bonds(), f_left = max(0, (int)(pair_until - millis()) / 1000), f_now = clock_now();
  faces_lock();
  lcd_frame(paint);
  faces_unlock();
  if (screen != FADING && drag == DRAG_NONE && notes.at == notes.to && apps.at == apps.to && side == side_to)
    Serial.printf("frame: %02d:%02d:%02d, %lu ms (drawing %lu, waiting for the bus %lu, for TE %lu; %lu bands sent)\n",
                  f_now.tm_hour, f_now.tm_min, f_now.tm_sec, (micros() - t0) / 1000, f_paint_us / 1000, f_wait_us / 1000,
                  f_te_us / 1000, f_sent);
  mark(was);
}
