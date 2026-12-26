#pragma once
#include "../faces/faces.h"
#include "themed.h"
#include "widgets.h"

#define CALL_Y 152
#define CALL_STEP 90
#define CALL_BOTTOM 450
#define CALL_YES_Y 330
#define CALL_NO_Y 415
#define CALL_GUARD_MS 600
#define CALL_DONE_MS 3000

static Call call_pick;
static uint32_t call_ms;

static int calls_rows() { return calls_seen() == CALLS_LIST ? calls_now->rows_n : 0; }
static int calls_end_y() { return themed(SURF_CALLS) ? (int)themed_end(SURF_CALLS) : max(0, CALL_Y + (calls_rows() - 1) * CALL_STEP + 40 - CALL_BOTTOM); }
static void calls_open() { scroll = scroll_to = 0, go(W_CALLS); }

static void call_mark(int x, int y, int kind) {
  switch (kind) {
    case CALL_IN: stroke(x + 6, y - 6, x - 6, y + 6, 1.5f, ACC), stroke(x - 6, y + 6, x - 6, y - 3, 1.5f, ACC), stroke(x - 6, y + 6, x + 3, y + 6, 1.5f, ACC); break;
    case CALL_OUT: stroke(x - 6, y + 6, x + 6, y - 6, 1.5f, OK), stroke(x + 6, y - 6, x + 6, y + 3, 1.5f, OK), stroke(x + 6, y - 6, x - 3, y - 6, 1.5f, OK); break;
    case CALL_MISSED:
      stroke(x - 9, y - 4, x - 1, y + 4, 1.5f, BAD), stroke(x - 1, y + 4, x + 9, y - 6, 1.5f, BAD);
      stroke(x + 9, y - 6, x + 2, y - 6, 1.5f, BAD), stroke(x + 9, y - 6, x + 9, y + 1, 1.5f, BAD);
      break;
    default: ring(x, y, 9, 3, DIM, PANE), stroke(x - 5, y - 5, x + 5, y + 5, 1.5f, DIM); break;
  }
}
static void call_when(char *s, size_t n, uint32_t at) {
  const time_t then = at;
  tm t, now = f_now;
  gmtime_r(&then, &t);
  now.tm_hour = now.tm_min = now.tm_sec = 0;
  const int32_t before = (int32_t)((uint32_t)mktime(&now) - at);
  if (before <= 0) time_text(s, n, t), set.h24 ? (void)0 : (void)strlcat(s, t.tm_hour < 12 ? " AM" : " PM", n);
  else if (before <= 86400) snprintf(s, n, "%s", tr(L_yesterday));
  else if (before <= 6 * 86400) snprintf(s, n, "%s", tr_wday(t.tm_wday));
  else snprintf(s, n, "%d %s", t.tm_mday, tr_month(t.tm_mon));
}
static const char *call_title(const Call &c) { return text_w(f_tile, c.name) ? c.name : *c.num ? c.num : tr(L_private_number); }

static void draw_calls_w() {
  const int off = (int)scroll;
  const char *const NONE[] = {tr(L_no_calls), tr(L_no_call_log), tr(L_no_phone)};
  const int rows = calls_rows();
  if (!rows) text_in(f_tile, NONE[calls_seen()], LCD_W / 2, LCD_H / 2, RW, DIM);
  for (int i = 0; i < rows; i++) {
    const int y = CALL_Y + i * CALL_STEP - off, x = X0 + 24;
    if (y - 40 >= clip1 || y + 40 <= clip0) continue;
    const CallRow &r = calls_now->rows[i];
    const Call &c = calls_now->c[r.first];
    rrect(X0, y - 40, RW, 80, 34, PANE);
    char s[CALL_NAME + 1], many[8] = "", when[32];
    if (r.n > 1) snprintf(many, sizeof many, " (%d)", r.n);
    strcpy(s, call_title(c)), text_cut(s, sizeof s, f_tile, RW - 48 - text_w(f_tile, many), "…");
    text(f_tile, s, x, y - 14, c.kind == CALL_MISSED ? BAD : INK, LEFT);
    text(f_tile, many, x + text_w(f_tile, s), y - 14, DIM, LEFT);
    call_mark(x + 10, y + 17, c.kind);
    call_when(when, sizeof when, c.at), text(f_small, when, x + 30, y + 17, DIM, LEFT);
  }
  if (off > 0) rrect(0, 0, LCD_W, 105, 0, BG);
  header(tr(L_calls));
}
static void call_open(int i) {
  if (!set.dial) return;
  if (talking()) return go(W_TALK);
  if (dial.state == DIAL_WAIT) return go(W_CALL);
  faces_lock();
  const bool there = i >= 0 && i < calls_rows() && *calls_now->c[calls_now->rows[i].first].num;
  if (there) call_pick = calls_now->c[calls_now->rows[i].first];
  faces_unlock();
  if (there) dial_clear(), call_ms = millis(), go(W_CALL);
}
static void tap_calls(int x, int y) {
  const int at = y + (int)scroll - (CALL_Y - 40);
  if (x >= X0 && x < X0 + RW && at >= 0 && at % CALL_STEP < 80) call_open(at / CALL_STEP);
}

static const char *dial_word() {
  if (dial.state == DIAL_IDLE && calls_seen() == CALLS_NO_PHONE) return tr(L_no_phone);
  if (dial.state == DIAL_WAIT) return tr(L_dial_asking);
  if (dial.state == DIAL_TAKEN) return tr(L_dial_taken);
  if (dial.state != DIAL_FAILED) return "";
  switch (dial.why) {
    case DIAL_OFF_THERE: return tr(L_dial_off);
    case DIAL_NO_RIGHT: return tr(L_dial_no_right);
    case DIAL_NOT_THERE: return tr(L_dial_not_there);
    case DIAL_BUSY: return tr(L_dial_busy);
    case DIAL_NO_LINK: return tr(L_no_phone);
    case DIAL_LOST: return tr(L_dial_lost);
    case DIAL_SILENT: return tr(L_dial_silent);
    case DIAL_REFUSED: return tr(L_dial_refused);
    default: return tr(L_dial_error);
  }
}
static bool call_may() { return (dial.state == DIAL_IDLE || dial.state == DIAL_FAILED) && calls_seen() == CALLS_LIST; }
static void draw_call_w() {
  header(tr(L_call));
  const char *title = call_title(call_pick);
  char s[CALL_NAME + 1];
  strcpy(s, title), text_cut(s, sizeof s, f_mid, RW, "…");
  text(f_mid, s, LCD_W / 2, 150, INK);
  if (title != call_pick.num) strcpy(s, call_pick.num), text_cut(s, sizeof s, f_small, RW, "…"), text(f_small, s, LCD_W / 2, 197, DIM);
  text_in(f_small, dial_word(), LCD_W / 2, 250, RW, dial.state == DIAL_FAILED ? BAD : dial.state == DIAL_TAKEN ? OK : dial.state == DIAL_WAIT ? DIM : BAD);
  if (call_may()) button(CALL_YES_Y, tr(L_call), OK);
  button(CALL_NO_Y, call_may() ? tr(L_cancel) : tr(L_close), PANE, INK);
}
static void call_go() {
  if (!call_may() || (int32_t)(millis() - call_ms) < CALL_GUARD_MS) return;
  pressed(), call_ms = millis(), dial_ask(call_pick.num), redraw = true;
}
static void tap_call(int x, int y) {
  if (x < 45 || x >= 365) return;
  if (abs(y - CALL_NO_Y) <= 36) return go(W_CALLS);
  if (abs(y - CALL_YES_Y) <= 36) call_go();
}

static void calls_watch() {
  calls_poll();
  static CallsSeen seen;
  if (seen != calls_seen()) seen = calls_seen(), calls_changed = true;
  if (view == W_CALLS && scroll_to > calls_end_y()) scroll_to = calls_end_y(), scroll = min(scroll, scroll_to), redraw = true;
  if (calls_changed) {
    calls_changed = false;
    if (view == W_CALLS || view == W_CALL) redraw = true;
  }
  if (view == W_CALL && dial.state == DIAL_TAKEN && drag == DRAG_NONE && side == 0 && (int32_t)(millis() - dial.ms) > CALL_DONE_MS) go(W_CALLS);
}

static const char *calls_word() { return !set.calls ? tr(L_off) : set.dial ? tr(L_on) : tr(L_log_only); }
static void draw_calls_set_w() {
  header(tr(L_calls));
  row_toggle(140, tr(L_call_log), set.calls);
  row_toggle(215, tr(L_calling), set.dial);
  row_toggle(290, tr(L_cover_silence), set.cover);
  row_toggle(365, tr(L_call_reply), set.reply);
}
static void tap_calls_set(int, int y) {
  if (y > 105 && y < 178) set.calls = !set.calls;
  else if (y > 180 && y < 253) set.dial = !set.dial;
  else if (y > 255 && y < 328) set.cover = !set.cover;
  else if (y > 330 && y < 403) set.reply = !set.reply;
  else return;
  save(), redraw = true;
}
