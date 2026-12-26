#pragma once
#include "../settings.h"
#include "../board/diag.h"
#include "../board/haptics.h"
#include "../board/touch.h"
#include "../faces/pack.h"
#include "../gfx/draw.h"
#include "../link/bt.h"

#define ARM_MS 3000

enum View { HOME, W_SETTINGS, W_DISPLAY, W_BT, W_CLOCK, W_TIME, W_DATE, W_HAPTICS, W_CALLS_SET, W_SYSTEM, W_CALLS, W_CALL, W_OPEN, W_FACES, W_APP, W_NOTE, W_REPLY, W_TALK, VIEW_N };
static const char *view_word(View v) {
  static const Word W[] = {L_display, L_bluetooth, L_clock, L_time, L_date, L_haptics, L_calls, L_system};
  return v >= W_DISPLAY && v <= W_SYSTEM ? tr(W[v - W_DISPLAY]) : "";
}

static View view = HOME;
static bool redraw = true;
enum { AWAKE, FADING, ASLEEP, WAKING, AMBIENT };
static int screen = AWAKE;
static bool fade_aod, fade_through;
static float aod_k;
static bool aod_calm() { return screen == AMBIENT || (screen == FADING && fade_aod); }
static uint32_t fade_ms;
static uint32_t active_ms;
static uint32_t armed_ms;
static int armed_what;

struct Sheet { float at, to; };
static Sheet notes, apps;
enum { DRAG_NONE, DRAG_WAIT, DRAG_MAYBE, DRAG_OPEN, DRAG_CLOSE, DRAG_SIDE, DRAG_SCROLL, DRAG_CARD, DRAG_PEEK, DRAG_SLIDE, DRAG_PULL };
static int drag = DRAG_NONE;
static float side, side_to;
static bool side_over;
static Sheet *drag_sheet;
static bool drag_on;
static TouchEv drag_0;
static float scroll, scroll_to, scroll_0;
static float grid, grid_to;
static float nlist, nlist_to;
enum { SCROLL_VIEW, SCROLL_GRID, SCROLL_NOTES };
static int scroll_of;
static bool grid_edit;
static struct Peek { uint32_t id, ms; float at; bool on, back; } peek;
static bool hold_off, caught;

static int f_bonds, f_left;
static tm f_now;

static bool tapping;
static void pressed() {
  if (tapping) tapping = false, haptics_touch(set.touch);
}
static bool unsaved;
static void save() {
  pressed();
  if (drag == DRAG_PULL) return (void)(unsaved = true);
  unsaved = false;
  const Stage was = mark(S_FLASH);
  settings_save();
  mark(was);
}

static void store_quiet() {
  for (int i = 0; hap_n && i < 100; i += 5) delay(5);
}

#define OPEN_ROWS 4
#define APP_INSTALLED 100
struct OpenApp { int8_t app; View at; char id[ID_MAX + 1]; };
static OpenApp opened[OPEN_ROWS];
static int open_n;
static char app_id[ID_MAX + 1];
static int app_of(View v) { return v == W_APP ? APP_INSTALLED : v >= W_SETTINGS && v <= W_SYSTEM ? 0 : -1; }
static void open_close(int i) {
  pressed();
  for (open_n--; i < open_n; i++) opened[i] = opened[i + 1];
  redraw = true;
}
static void open_note(View v) {
  const int a = app_of(v);
  if (a < 0) return;
  int i = 0;
  const char *id = a == APP_INSTALLED ? app_id : "";
  while (i < open_n && (opened[i].app != a || strcmp(opened[i].id, id))) i++;
  if (i == open_n && open_n < OPEN_ROWS) open_n++;
  for (i = min(i, OPEN_ROWS - 1); i > 0; i--) opened[i] = opened[i - 1];
  opened[0] = {(int8_t)a, v}, strcpy(opened[0].id, id);
}
#define PLAYER_ID "music"
static bool player_view() { return view == W_APP && !strcmp(app_id, PLAYER_ID); }
static void (*view_change)(View v);
static void go(View v) {
  if (view_change && v != view) view_change(v);
  pressed(), open_note(v), side = side_to = 0, side_over = side_over && v == W_OPEN, view = v, armed_ms = 0, redraw = true;
  if (v == W_DISPLAY) scroll = scroll_to = 0;
}
static bool dragged(const Sheet &h) { return (drag == DRAG_OPEN || drag == DRAG_CLOSE) && drag_on && drag_sheet == &h; }
static bool out(const Sheet &h) { return h.at > 0.5f || h.to > 0; }
static bool open_all(const Sheet &h) { return h.at > LCD_H - 1; }
static void sheet_set(Sheet &h, float to, bool at_once = false) {
  pressed();
  h.to = to;
  if (at_once) h.at = to;
  redraw = true;
}
static bool pull_lost;
static void drag_cancel() { pull_lost |= drag == DRAG_PULL, drag = DRAG_NONE, redraw = true; }
static void face_now() { peek = {}, drag_cancel(), sheet_set(notes, 0, true), sheet_set(apps, 0, true), go(HOME); }
static bool armed(int what) { return armed_ms && armed_what == what; }
static bool arm(int what) {
  pressed();
  if (armed(what)) return armed_ms = 0, true;
  armed_ms = millis() | 1, armed_what = what, redraw = true;
  return false;
}
static bool pairing_shown() { return st == PAIRING || st == CONFIRM || st == FAILED; }
static bool pairing_here() { return view == HOME && pairing_shown(); }
static void armed_poll() {
  if (armed_ms && (int32_t)(millis() - armed_ms) > ARM_MS) armed_ms = 0, redraw = true;
}
