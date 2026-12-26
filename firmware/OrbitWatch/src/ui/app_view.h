#pragma once
#include "home.h"
#include "shell.h"

static void draw_app_w() {
  const int k = prog_find(app_id);
  if (rt_app && !strcmp(rt_app->man.id, app_id)) {
    shapes_draw(*app_front, rt_app->blob);
    if (rt_app->bare) return;
    rrect(0, 0, LCD_W, 105, 0, BG);
  } else if (k >= 0 && !*progs[k].err && !strcmp(app_id, PLAYER_ID)) return;
  else if (k >= 0 && *progs[k].err) text_in(f_mid, tr(L_stopped), LCD_W / 2, LCD_H / 2, RW, BAD);
  char s[64];
  snprintf(s, sizeof s, "%s", k < 0 ? "" : prog_name(k)), name_fit(s, f_mid, 240);
  header(s);
}
static void tap_app_w(int x, int y) {
  if (!app_loaded(app_id)) return pressed(), (void)face_ask(OP_APP_OPEN, app_id);
  const int k = st == CONNECTED ? face_key_at(x, y, true) : -1;
  if (k >= 0) pressed(), media_key(k == KEY_S_PLAY ? KEY_PLAY : k == KEY_S_NEXT ? KEY_NEXT : KEY_PREV);
  else app_tap(x, y);
}
static void app_watch(const tm &now) {
  static uint32_t rev, icons_rev = UINT32_MAX, calls;
  if (rev != progs_rev) {
    rev = progs_rev, redraw = true;
    if (armed_what >= ARM_APP) armed_ms = 0;
    for (int i = open_n - 1; i >= 0; i--)
      if (*opened[i].id && prog_find(opened[i].id) < 0) open_close(i);
    if (view == W_APP && prog_find(app_id) < 0) go(HOME);
    grid_to = min(grid_to, (float)grid_end());
  }
  if ((out(apps) || view == W_OPEN) && icons_rev != progs_rev) icons_rev = progs_rev, previews_ask(OP_ICONS);
  if (!out(apps)) grid = grid_to = 0, grid_edit = false;
  if (calls != app_calls) {
    char id[ID_MAX + 1];
    faces_lock();
    calls = app_calls, strcpy(id, app_called);
    faces_unlock();
    if (!pairing_shown()) drag_cancel(), sheet_set(notes, 0, true), sheet_set(apps, 0, true), app_go(id);
  }
  if (player_changed) {
    player_changed = false;
    if (view == W_APP) app_fresh = true;
  }
  if (app_hit) app_hit = false, haptics_touch(set.touch);
  if (app_dirty) app_dirty = false, redraw = redraw || view == W_APP;
  if (view != W_APP || screen != AWAKE || open_all(notes) || open_all(apps) || !app_loaded(app_id)) return;
  FaceState s = face_state_now(now, true);
  s.sec = now.tm_sec;
  app_update(s);
}
