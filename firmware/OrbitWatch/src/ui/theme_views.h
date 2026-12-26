#pragma once
#include "face_picker.h"
#include "home.h"
#include "shell.h"
#include "themed.h"
#include "windows.h"

static MenuItem *theme_item(ThemeState &s, const char *id, const char *name) {
  if (s.n >= MENU_MAX) return nullptr;
  MenuItem &m = s.items[s.n++];
  snprintf(m.id, sizeof m.id, "%s", id), strlcpy(m.name, name, sizeof m.name), m.name[utf8_fit(m.name, sizeof m.name - 1)] = 0;
  return &m;
}
static void theme_settings(ThemeState &s) {
  s.number("bright", light_percent()), s.number("sleep", set.sleep), s.number("haptic", set.touch);
  s.flag("aod", set.aod), s.flag("palm", set.palm), s.flag("h24", set.h24), s.flag("secs", set.secs), s.flag("sync", set.sync);
  s.flag("log", set.calls), s.flag("dial", set.dial), s.flag("bt", set.bt);
  s.flag("connected", st == CONNECTED), s.flag("paired", bonds() > 0), s.text("phone", st == CONNECTED || st == CONNECTING ? peer : "");
  s.text("bt_word", bt_word()), s.text("log_word", calls_word()), s.text("bright_word", tr(BRIGHT_W[bright_level()])), s.text("haptic_word", tr(HAP_W[hap_level(set.touch)]));
}
static void theme_calls(ThemeState &s) {
  static const Word NONE[] = {L_no_calls, L_no_call_log, L_no_phone};
  s.text("none", tr(NONE[calls_seen()]));
  f_now = clock_now();
  for (int i = 0; i < calls_rows(); i++) {
    const CallRow &r = calls_now->rows[i];
    const Call &c = calls_now->c[r.first];
    MenuItem *const m = theme_item(s, "", *c.name ? c.name : *c.num ? c.num : tr(L_private_number));
    if (!m) break;
    m->kind = c.kind, m->count = r.n, m->now = set.dial && *c.num, call_when(m->more, sizeof m->more, c.at);
  }
}
static void theme_data(ThemeState &s, uint8_t f) {
  faces_lock();
  switch (f) {
    case SURF_MENU:
      for (const App &a : APPS) theme_item(s, "settings", tr(a.name));
      for (int i = 0; i < progs_n; i++) theme_item(s, progs[i].id, progs[i].name)->removable = true;
      break;
    case SURF_FACES:
      for (int i = 0; i < faces_n; i++) {
        MenuItem *const m = theme_item(s, faces[i].id, faces[i].name);
        m->now = !strcmp(faces[i].id, face_cur), m->removable = faces_n > 1;
      }
      break;
    case SURF_CALLS: theme_calls(s); break;
    case SURF_CALL:
      s.text("name", *call_pick.name ? call_pick.name : *call_pick.num ? call_pick.num : tr(L_private_number)), s.text("number", *call_pick.name ? call_pick.num : "");
      s.text("status", dial_word()), s.flag("may", call_may()), s.flag("failed", dial.state == DIAL_FAILED), s.flag("taken", dial.state == DIAL_TAKEN);
      break;
    case SURF_OPENED:
      for (int i = 0; i < open_n; i++) {
        const bool own = opened[i].app != APP_INSTALLED;
        const int k = own ? -1 : prog_find(opened[i].id);
        snprintf(theme_item(s, own ? "settings" : opened[i].id, own ? tr(APPS[opened[i].app].name) : k < 0 ? "" : progs[k].name)->more, sizeof s.items[0].more, "%s", view_word(opened[i].at));
      }
      break;
    case SURF_PAIRING: {
      char c[8];
      snprintf(c, sizeof c, "%06lu", (unsigned long)code);
      s.text("state", st == CONFIRM ? "confirm" : st == FAILED ? "failed" : "search"), s.number("left", max(0, (int)(pair_until - millis()) / 1000)), s.text("code", c);
      break;
    }
    default: {
      theme_settings(s);
      if (f == SURF_SYSTEM) s.flag("usb", bat_usb), s.number("uptime", millis() / 60000), s.text("firmware", FIRMWARE);
      const time_t at = time_synced;
      if (f == SURF_CLOCK && at) {
        tm t;
        char c[8], d[48];
        gmtime_r(&at, &t), time_text(c, sizeof c, t), snprintf(d, sizeof d, "%d %s %s", t.tm_mday, tr_month(t.tm_mon), c), s.text("synced", d);
      }
      break;
    }
  }
  faces_unlock();
}
static const bool theme_fills = (theme_fill = theme_data, true);

static void light_put(int percent) {
  const uint8_t v = light_of(percent);
  if (v != set.light) set.light = v, lcd_brightness(v), redraw = true;
}
static bool zone_slide(const Zone &z, int x) {
  const int percent = constrain(lroundf((x - z.x) * 100.0f / max<int>(1, z.w)), 0L, 100L);
  if (!strcmp(z.arg, "bright")) return light_put(percent), true;
  if (strcmp(z.arg, "haptic")) return false;
  if (percent != set.touch) set.touch = percent, redraw = true;
  return true;
}
static void theme_set(const char *arg) {
  struct Level { const char *key; uint8_t *v, most; };
  struct Flag { const char *key; bool *v; };
  static const Level LEVELS[] = {{"sleep", &set.sleep, 5}, {"haptic", &set.touch, 100}};
  static const Flag FLAGS[] = {{"aod", &set.aod}, {"palm", &set.palm}, {"h24", &set.h24}, {"secs", &set.secs}, {"sync", &set.sync}, {"log", &set.calls}, {"dial", &set.dial}};
  if (!strcmp(arg, "bt")) return pressed(), bt_enable(!set.bt), (void)(changed = true);
  if (!strncmp(arg, "bright=", 7)) return light_put(atoi(arg + 7)), save();
  const char *const eq = strchr(arg, '=');
  for (const Level &l : LEVELS)
    if (eq && strlen(l.key) == (size_t)(eq - arg) && !strncmp(l.key, arg, eq - arg)) {
      *l.v = constrain(atoi(eq + 1), 0, l.most);
      return save(), (void)(redraw = true);
    }
  for (const Flag &g : FLAGS)
    if (!strcmp(g.key, arg)) return *g.v = !*g.v, save(), (void)(redraw = true);
}
static void theme_step(const char *arg) {
  static const char *const FIELDS[] = {"hour", "min", "day", "mon", "year"};
  const char *const eq = strchr(arg, '=');
  for (int i = 0; eq && i < 5; i++)
    if (strlen(FIELDS[i]) == (size_t)(eq - arg) && !strncmp(FIELDS[i], arg, eq - arg)) return time_step(i, atoi(eq + 1) < 0 ? -1 : 1);
}
static void zone_do(Surface f, const Zone &z, int x = 0) {
  const bool menu = f == SURF_MENU;
  const int i = atoi(z.arg);
  switch (z.act) {
    case Z_BACK:
      if (menu) return sheet_set(apps, 0);
      if (view == W_SETTINGS) sheet_set(apps, LCD_H, true);
      return go(view == W_SETTINGS || view == W_FACES || view == W_CALLS || view == W_OPEN ? HOME : view == W_CALL ? W_CALLS : view == W_TIME || view == W_DATE ? W_CLOCK : W_SETTINGS);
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
    case Z_GO:
      for (int v = W_SETTINGS; v <= W_SYSTEM; v++)
        if (!strcmp(SURF_NAMES[VIEW_SURF[v]], z.arg)) return sheet_set(apps, 0, true), go((View)v);
      return;
    case Z_SET: return theme_set(z.arg);
    case Z_SLIDE: return zone_slide(z, x) ? save() : (void)0;
    case Z_STEP: return theme_step(z.arg);
    case Z_PAIR: return set.bt ? (pressed(), bt_pair(), changed = true, face_now()) : (void)0;
    case Z_FORGET: return pressed(), bt_forget(), (void)(changed = true);
    case Z_RESTART: return pressed(), Serial.println("system: restart"), delay(100), ESP.restart();
    case Z_CALL: return call_open(i);
    case Z_DIAL: return view == W_CALL ? call_go() : (void)0;
    case Z_RESUME:
      if (i >= 0 && i < open_n) {
        const OpenApp o = opened[i];
        *o.id ? app_go(o.id) : go(o.at);
      }
      return;
    case Z_SHUT:
      if (i >= 0 && i < open_n) {
        const OpenApp o = opened[i];
        open_close(i);
        if (*o.id) face_ask(OP_APP_CLOSE, o.id);
      }
      return;
    case Z_ANSWER:
      if (st == PAIRING) pressed(), bt_cancel_pair(), changed = true;
      else if (st == CONFIRM) pressed(), answer = !strcmp(z.arg, "yes") ? 1 : 0;
      return;
    default: return pressed(), theme_act(z.name, z.arg);
  }
}

static uint32_t theme_since;
static Surface theme_shown = SURF_N;
static Surface theme_here() {
  const Surface f = out(apps) ? SURF_MENU : surf_view();
  return themed(f) ? f : SURF_N;
}
static bool theme_waits() {
  const Surface f = theme_here();
  if (f == SURF_N || f != theme_shown || millis() - theme_since > THEME_WAIT_MS) return false;
  faces_lock();
  const bool ready = surf_of(f);
  faces_unlock();
  return !ready;
}
static void theme_watch(const tm &now) {
  static ThemeState &s = *(ThemeState *)psram(sizeof(ThemeState));
  static bool first, starting;
  const Surface f = theme_here();
  if (theme_drawn) theme_drawn = false, redraw = redraw || out(apps) || surf_view() != SURF_N;
  if (f == SURF_N) return (void)(theme_shown = SURF_N);
  float &at = f == SURF_MENU ? grid : scroll, &to = f == SURF_MENU ? grid_to : scroll_to;
  if (f != theme_shown) {
    first = true, starting = false, theme_since = millis(), theme_blank(f);
    if (f != SURF_MENU && f != SURF_FACES && f != SURF_CALLS) scroll = scroll_to = 0;
  }
  theme_shown = f;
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
  theme_data(s, f);
  if (theme_update(s)) starting = first, first = false;
}
