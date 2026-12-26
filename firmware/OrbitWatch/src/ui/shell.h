#pragma once
#include "../faces/faces.h"
#include "themed.h"
#include "widgets.h"

struct App {
  Word name;
  void (*icon)(int x, int y, uint32_t c, uint32_t bg);
  View view;
};
static const App APPS[] = {
    {L_settings, icon_gear, W_SETTINGS},
};
#define APP_N ((int)(sizeof APPS / sizeof APPS[0]))
#define APP_H 110
#define APP_NAME_W (TILE_W - 40)
#define APP_ROW (APP_H + 13)
#define ARM_APP 40
static int app_x(int i) { return TILE_X[i % 2]; }
static int app_y(int i) { return 112 + i / 2 * APP_ROW - (int)grid; }
static int grid_end() { return themed(SURF_MENU) ? (int)themed_end(SURF_MENU) : max(0, (APP_N + progs_n + 1) / 2 - 3) * APP_ROW; }
static int app_at(int x, int y) {
  for (int i = 0; i < APP_N + progs_n; i++)
    if (x >= app_x(i) && x < app_x(i) + TILE_W && y >= app_y(i) && y < app_y(i) + APP_H) return i;
  return -1;
}
static void prog_icon(const char *id, const char *name, int x, int y) {
  if (const Mini *m = icon_of(id); m && m->list->n) return shapes_draw(*m->list, m->blob, x, y);
  const char s[2] = {name[0]};
  circle(x, y, 20, OFFC), text(f_small, s, x, y, INK);
}
static void draw_apps() {
  const int top = LCD_H - (int)apps.at;
  if (open_all(apps)) fill(SHADE_BG);
  else rrect(0, top, LCD_W, LCD_H - top + 48, 44, SHADE_BG);
  if (themed(SURF_MENU)) return themed_draw(SURF_MENU, top);
  for (int i = 0; i < APP_N + progs_n; i++) {
    const int x = app_x(i), y = app_y(i) + top, k = i - APP_N;
    if (y >= clip1 || y + APP_H <= clip0) continue;
    rrect(x, y, TILE_W, APP_H, 30, PANE);
    if (k < 0) APPS[i].icon(x + 38, y + 36, INK, PANE);
    else prog_icon(progs[k].id, progs[k].name, x + 38, y + 36);
    char s[64];
    snprintf(s, sizeof s, "%s", k < 0 ? tr(APPS[i].name) : progs[k].name);
    const Font &f = text_w(f_tile, s) > APP_NAME_W ? f_small : f_tile;
    name_fit(s, f, APP_NAME_W);
    text(f, s, x + 20, y + 82, INK, LEFT);
    if (k < 0 || !grid_edit) continue;
    const bool sure = armed(ARM_APP + k);
    cross(x + TILE_W - 34, y + 34, 22, 7, sure ? BAD : OFFC, sure ? 0x000000 : INK);
  }
  if (grid > 0) rrect(0, top, LCD_W, 105, 0, SHADE_BG);
  header(tr(L_apps), top);
}
static void app_go(const char *id) {
  snprintf(app_id, sizeof app_id, "%s", id);
  go(W_APP);
  if (!app_loaded(app_id)) face_ask(OP_APP_OPEN, app_id);
}
static Surface themed_now() {
  if (out(notes)) return SURF_N;
  if (out(apps)) return open_all(apps) && themed(SURF_MENU) ? SURF_MENU : SURF_N;
  return view == W_FACES && side == 0 && themed(SURF_FACES) ? SURF_FACES : SURF_N;
}
static void face_use(const char *id);
static void zone_do(Surface f, const Zone &z) {
  const bool menu = f == SURF_MENU;
  switch (z.act) {
    case Z_BACK: return menu ? sheet_set(apps, 0) : go(HOME);
    case Z_SCROLL: return pressed(), (void)((menu ? grid_to : scroll_to) = constrain(z.to, 0, themed_end(f))), (void)(redraw = true);
    case Z_REMOVE: return pressed(), (void)face_ask(OP_REMOVE, z.arg);
    case Z_OPEN: {
      if (!menu) return face_use(z.arg);
      if (!strcmp(z.arg, "settings")) return sheet_set(apps, 0, true), go(W_SETTINGS);
      faces_lock();
      const bool there = prog_find(z.arg) >= 0;
      faces_unlock();
      if (there) sheet_set(apps, 0, true), app_go(z.arg);
      return;
    }
    default: return pressed(), theme_act(z.name, z.arg);
  }
}
static void theme_watch(const tm &now) {
  static ThemeState s;
  static Surface was = SURF_N;
  static bool first, starting;
  if (theme_drawn) theme_drawn = false, redraw = redraw || out(apps) || view == W_FACES;
  const Surface f = out(apps) ? SURF_MENU : view == W_FACES ? SURF_FACES : SURF_N;
  if (f == SURF_N || !themed(f)) return (void)(was = SURF_N);
  float &at = f == SURF_MENU ? grid : scroll, &to = f == SURF_MENU ? grid_to : scroll_to;
  if (f != was) first = true, starting = false, theme_blank(f, f == SURF_FACES);
  was = f;
  if (screen != AWAKE || theme_asked) return;
  if (starting) {
    float start;
    if (!themed_first(f, start)) return;
    starting = false;
    if (start >= 0 && drag != DRAG_SCROLL) at = to = start;
  }
  if (drag == DRAG_NONE && !first) themed_snap(f, to);
  memset(&s, 0, sizeof s);
  s.w = face_state_now(now, false), s.w.sec = 0, s.surf = f, s.at = at, s.fresh = first;
  auto add = [&](const char *id, const char *name, bool on, bool can) {
    if (s.n >= MENU_MAX) return;
    MenuItem &m = s.items[s.n++];
    snprintf(m.id, sizeof m.id, "%s", id), snprintf(m.name, sizeof m.name, "%s", name), m.now = on, m.removable = can;
  };
  faces_lock();
  if (f == SURF_MENU) {
    for (const App &a : APPS) add("settings", tr(a.name), false, false);
    for (int i = 0; i < progs_n; i++) add(progs[i].id, progs[i].name, false, true);
  } else {
    for (int i = 0; i < faces_n; i++) add(faces[i].id, faces[i].name, !strcmp(faces[i].id, face_cur), faces_n > 1);
  }
  faces_unlock();
  if (theme_update(s)) starting = first, first = false;
}
static void tap_apps(int x, int y) {
  if (!open_all(apps)) return;
  if (themed(SURF_MENU)) {
    if (Zone z; zone_at(SURF_MENU, x, y, false, z)) zone_do(SURF_MENU, z);
    return;
  }
  if (y < 105) return grid = grid_to = 0, sheet_set(apps, 0);
  char id[ID_MAX + 1] = {};
  faces_lock();
  const int i = app_at(x, y), k = i - APP_N;
  if (i >= 0 && k >= 0) strcpy(id, progs[k].id);
  faces_unlock();
  if (i < 0) return (void)(redraw = redraw || grid_edit, grid_edit = false);
  if (k < 0) return sheet_set(apps, 0, true), go(APPS[i].view);
  if (grid_edit && x >= app_x(i) + TILE_W - 72 && y < app_y(i) + 72) {
    if (arm(ARM_APP + k)) redraw = true, face_ask(OP_REMOVE, id);
    return;
  }
  sheet_set(apps, 0, true), app_go(id);
}

#define OPEN_Y(i) (152 + (i) * 90)
#define OPEN_X (X0 + RW - 70)
static void draw_open_w() {
  header(tr(L_open_apps));
  if (!open_n) text_in(f_mid, tr(L_no_open_apps), LCD_W / 2, LCD_H / 2, RW, DIM);
  for (int i = 0; i < open_n; i++) {
    const int y = OPEN_Y(i), x = X0 + RW - 40;
    const bool own = opened[i].app != APP_INSTALLED;
    const int k = own ? -1 : prog_find(opened[i].id);
    char name[64];
    snprintf(name, sizeof name, "%s", own ? tr(APPS[opened[i].app].name) : k < 0 ? "" : progs[k].name);
    name_fit(name, f_tile, OPEN_X - X0 - 80);
    const char *at = view_word(opened[i].at);
    rrect(X0, y - 40, RW, 80, 34, PANE);
    if (own) APPS[opened[i].app].icon(X0 + 40, y, INK, PANE);
    else prog_icon(opened[i].id, name, X0 + 40, y);
    text(f_tile, name, X0 + 74, *at ? y - 14 : y, INK, LEFT);
    if (*at) text_in(f_small, at, X0 + 74, y + 17, OPEN_X - X0 - 80, DIM, LEFT);
    cross(x, y, 22, 7, OFFC, INK);
  }
}
static void tap_open(int x, int y) {
  for (int i = 0; i < open_n; i++)
    if (abs(y - OPEN_Y(i)) <= 40) {
      const OpenApp o = opened[i];
      if (x <= OPEN_X) return *o.id ? app_go(o.id) : go(o.at);
      open_close(i);
      if (*o.id) face_ask(OP_APP_CLOSE, o.id);
      return;
    }
}
