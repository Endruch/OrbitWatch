#pragma once
#include "charge.h"
#include "face_picker.h"
#include "home.h"
#include "notes.h"
#include "shell.h"
#include "talk.h"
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
  s.flag("log", set.calls), s.flag("dial", set.dial), s.flag("cover", set.cover), s.flag("reply", set.reply), s.flag("bt", set.bt);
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
static void theme_note(ThemeState &s, const Note &k) {
  char id[12];
  snprintf(id, sizeof id, "%lu", (unsigned long)k.id);
  MenuItem *const m = theme_item(s, id, k.app);
  if (!m) return;
  call_when(m->more, sizeof m->more, k.at);
  m->removable = k.flags & NOTE_CLEARABLE, m->now = k.flags & NOTE_QUIET, m->count = k.acts_n, m->color = k.color, m->rev = k.rev;
}
static void theme_data(ThemeState &s, uint8_t f) {
  faces_lock();
  if (f >= SURF_NOTES) f_now = clock_now();
  switch (f) {
    case SURF_NOTES:
      for (int i = 0; i < notes_n; i++)
        if (note_shown(notes_v[i])) theme_note(s, *notes_v[i].note);
      s.flag("clearable", notes_clearable());
      break;
    case SURF_PEEK:
      if (const Note *k = note_of(peek.id)) theme_note(s, *k);
      break;
    case SURF_CHARGE: s.number("left", fill_left()); break;
    case SURF_NOTE:
    case SURF_REPLY: {
      const Note *const k = note_of(note_id);
      char v[32];
      snprintf(v, sizeof v, "%lu", (unsigned long)note_id), s.text("id", v);
      if (!k) break;
      call_when(v, sizeof v, k->at);
      s.text("app", k->app), s.text("when", v), s.flag("clearable", k->flags & NOTE_CLEARABLE), s.number("color", k->color), s.number("rev", k->rev);
      if (f == SURF_REPLY) {
        s.text("action", note_act < k->acts_n ? k->acts[note_act].label : ""), s.number("phrases", phrases ? phrases->n : 0), s.number("prev", phrases ? phrases->crc : 0);
        break;
      }
      for (int i = 0; i < k->acts_n; i++) {
        MenuItem *const m = theme_item(s, "", k->acts[i].label);
        const DialState at = note_asked.id == note_id && note_asked.index == i ? note_asked.state : DIAL_IDLE;
        m->now = k->acts[i].reply, snprintf(m->more, sizeof m->more, "%s", at == DIAL_WAIT ? "wait" : at == DIAL_TAKEN ? "taken" : at == DIAL_FAILED ? "failed" : "");
      }
      s.text("why", note_asked.id == note_id && note_asked.state == DIAL_FAILED ? note_why() : "");
      break;
    }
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
    case SURF_TALK: {
      char v[16];
      talk_clock(v, sizeof v);
      s.text("name", talk_title()), s.text("number", *talk.name ? talk.num : ""), s.text("time", v), s.text("status", talk_word());
      s.text("state", talk.state == TALK_DIALING ? "dialing" : talk.state == TALK_ON ? "talking" : ""), s.flag("ending", talk.end == DIAL_WAIT), s.flag("failed", talk.end == DIAL_FAILED);
      break;
    }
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
  static const Flag FLAGS[] = {{"aod", &set.aod}, {"palm", &set.palm}, {"h24", &set.h24}, {"secs", &set.secs}, {"sync", &set.sync}, {"log", &set.calls}, {"dial", &set.dial}, {"cover", &set.cover}, {"reply", &set.reply}};
  if (!strcmp(arg, "bt")) return pressed(), bt_enable(!set.bt), (void)(changed = true);
  if (!strncmp(arg, "bright=", 7)) return light_put(atoi(arg + 7)), save();
  const char *const eq = strchr(arg, '=');
  for (const Level &l : LEVELS)
    if (eq && strlen(l.key) == (size_t)(eq - arg) && !strncmp(l.key, arg, eq - arg)) {
      *l.v = constrain(atoi(eq + 1), 0, l.most);
      return save(), (void)(redraw = true);
    }
  for (const Flag &g : FLAGS)
    if (eq && strlen(g.key) == (size_t)(eq - arg) && !strncmp(g.key, arg, eq - arg)) return *g.v = atoi(eq + 1), save(), (void)(redraw = true);
    else if (!strcmp(g.key, arg)) return *g.v = !*g.v, save(), (void)(redraw = true);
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
      if (f == SURF_NOTES) return sheet_set(notes, 0);
      if (f == SURF_PEEK) return peek_off();
      if (view == W_NOTE) return note_back();
      if (view == W_REPLY) return go(W_NOTE);
      if (view == W_SETTINGS) sheet_set(apps, LCD_H, true);
      return go(view == W_SETTINGS || view == W_FACES || view == W_CALLS || view == W_OPEN ? HOME : view == W_CALL || view == W_TALK ? W_CALLS : view == W_TIME || view == W_DATE ? W_CLOCK : W_SETTINGS);
    case Z_SCROLL: return pressed(), (void)((menu ? grid_to : f == SURF_NOTES ? nlist_to : scroll_to) = constrain(z.to, 0, themed_end(f))), (void)(redraw = true);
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
    case Z_NOTE: return note_open(strtoul(z.arg, nullptr, 10));
    case Z_CLEAR: {
      const uint32_t id = !strcmp(z.arg, "all") ? 0 : *z.arg ? strtoul(z.arg, nullptr, 10) : note_id;
      pressed(), id ? note_clear(id) : notes_clear(), redraw = true;
      if (id && peek.id == id) peek_off();
      return;
    }
    case Z_PRESS: return view == W_NOTE ? note_press(i - 1) : (void)0;
    case Z_SAY: return view == W_REPLY ? note_say(i - 1) : (void)0;
    case Z_CLOSE: return f == SURF_PEEK ? peek_off() : f == SURF_NOTES ? sheet_set(notes, 0) : menu ? sheet_set(apps, 0) : go(HOME);
    case Z_BUZZ: return haptics_touch(*z.arg ? constrain(i, 0, 100) : set.touch);
    case Z_HANGUP: return talk_end();
    default: return pressed(), theme_act(z.name, z.arg);
  }
}

static struct Seen { Surface f; bool first, starting; uint32_t since; } theme_seen[SLOTS] = {{SURF_N}, {SURF_N}, {SURF_N}, {SURF_N}};
static Surface slot_now(int k) {
  Surface f = SURF_N;
  if (k == 3) f = charge_on ? SURF_CHARGE : peek_out() ? SURF_PEEK : SURF_N;
  else if (charge_on) f = theme_seen[k].f;
  else if (k == 2) f = out(notes) ? SURF_NOTES : SURF_N;
  else if (k == 0) f = out(apps) ? SURF_MENU : SURF_N;
  else f = surf_view();
  return themed(f) ? f : SURF_N;
}
static bool slot_covered(int k) {
  if (k == 3) return false;
  const bool by_notes = open_all(notes) && !theme_motion[M_NOTES].clear, by_apps = open_all(apps) && !theme_motion[M_APPS].clear;
  return charge_on || (k < 2 && by_notes) || (k == 1 && (by_apps || by_notes));
}
static Surface theme_here() {
  for (int k : {3, 2, 0, 1})
    if (const Surface f = slot_now(k); f != SURF_N && !slot_covered(k)) return f;
  return SURF_N;
}
static bool theme_waits() {
  for (int k = 0; k < SLOTS; k++) {
    const Surface f = slot_now(k);
    if (f == SURF_N || slot_covered(k) || (f == theme_seen[k].f && millis() - theme_seen[k].since > THEME_WAIT_MS)) continue;
    faces_lock();
    const bool ready = f == theme_seen[k].f && surf_of(f);
    faces_unlock();
    if (!ready) return true;
  }
  return false;
}
static bool scroll_vars(Surface f, float *&at, float *&to) {
  if (f == SURF_PEEK || f == SURF_CHARGE) return false;
  at = f == SURF_MENU ? &grid : f == SURF_NOTES ? &nlist : &scroll, to = f == SURF_MENU ? &grid_to : f == SURF_NOTES ? &nlist_to : &scroll_to;
  return true;
}
static bool slot_update(int k, const tm &now) {
  static ThemeState &s = *(ThemeState *)psram(sizeof(ThemeState));
  Seen &e = theme_seen[k];
  const Surface f = slot_now(k);
  if (f == SURF_N) return e.f = SURF_N, false;
  float none = 0, *at = &none, *to = &none;
  const bool rolls = scroll_vars(f, at, to);
  if (f != e.f) {
    e = {f, true, false, (uint32_t)millis()}, theme_blank(f);
    if (k == 1 && f != SURF_FACES && f != SURF_CALLS) scroll = scroll_to = 0;
  }
  if ((screen != AWAKE && screen != WAKING) || slot_covered(k) || theme_asked) return false;
  if (e.starting) {
    float start;
    if (!themed_first(f, start)) return false;
    e.starting = false;
    if (rolls && start >= 0 && drag != DRAG_SCROLL) *at = *to = start;
  }
  if (rolls && drag == DRAG_NONE && !e.first) themed_snap(f, *to);
  memset(&s, 0, sizeof s);
  s.w = face_state_now(now, false), s.w.sec = 0, s.surf = f, s.at = *at, s.fresh = e.first;
  theme_data(s, f);
  if (!theme_update(s)) return false;
  return e.starting = e.first, e.first = false, true;
}
static Zone pulled;
static TouchEv pull_was;
static float pull_vx, pull_vy;
static void pull_send(PullPhase phase, const TouchEv &e) {
  ThemeAct a = {};
  strcpy(a.name, pulled.name), strcpy(a.arg, pulled.arg);
  const float ms = (int)(e.ms - pull_was.ms);
  if (phase == P_START) pull_was = e, pull_vx = pull_vy = 0;
  else if (ms >= 10) pull_vx += ((e.x - pull_was.x) / ms - pull_vx) * 0.5f, pull_vy += ((e.y - pull_was.y) / ms - pull_vy) * 0.5f, pull_was = e;
  else if (phase == P_END && (int)(millis() - pull_was.ms) > 100) pull_vx = pull_vy = 0;
  a.phase = phase, a.x = e.x, a.y = e.y, a.dx = e.x - drag_0.x, a.dy = e.y - drag_0.y, a.ms = e.ms - drag_0.ms, a.vx = pull_vx * 1000, a.vy = pull_vy * 1000;
  theme_pull(a);
}
static void theme_commands() {
  ThemeCmd c[CMDS_MAX];
  faces_lock();
  const int n = theme_cmds_n;
  memcpy(c, theme_cmds, sizeof c), theme_cmds_n = 0;
  faces_unlock();
  for (int i = 0; i < n; i++) {
    const Surface f = theme_here();
    if (f == SURF_N) return;
    Zone z = {};
    z.act = c[i].act, z.to = atof(c[i].arg), strcpy(z.arg, c[i].arg);
    if (z.act == Z_SLIDE) continue;
    zone_do(f, z);
  }
}
static void theme_watch(const tm &now) {
  static int from;
  if (pull_lost) pull_lost = false, pull_send(P_CANCEL, pull_was);
  theme_commands();
  if (unsaved && drag != DRAG_PULL) save();
  if (theme_drawn) theme_drawn = false, redraw = redraw || theme_here() != SURF_N;
  const int first = from;
  for (int i = 0; i < SLOTS; i++) {
    const int k = (first + i) % SLOTS;
    if (slot_update(k, now)) from = (k + 1) % SLOTS;
  }
}
