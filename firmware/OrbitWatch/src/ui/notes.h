#pragma once
#include "../faces/faces.h"
#include "calls.h"
#include "charge.h"
#include "motion.h"
#include "themed.h"
#include "widgets.h"

#define NOTE_Y 40
#define NOTE_GAP 12
#define NOTE_PAD 22
#define NOTE_HANDLE 40
#define NOTE_LINES 200
#define NOTE_ROW 84
#define NOTE_WHY_MS 3000
#define ARM_CLEAR 30
#define PEEK_MS 6000
#define PEEK_Y 40
#define PEEK_QUIET_MS 2000

static uint32_t note_id, note_rev;
static View note_from = HOME;
static int note_act;
static Line note_head[3], note_body[NOTE_LINES];
static int note_head_n, note_body_n;
static uint32_t card_id;
static float card_dx, card_to;

static void note_icon(const Note &k, int x, int y) {
  if (const Pic *p = pic_of(k.icon)) return pic_draw(*p, x - p->w / 2, y - p->h / 2, INK);
  circle(x, y, ICON_SIDE / 2, k.color ? k.color : OFFC);
  const char *s = k.app;
  char one[8] = {};
  if (*s) utf8_next(s), memcpy(one, k.app, min<size_t>(s - k.app, sizeof one - 1));
  text(f_tile, one, x, y, 0xFFFFFF);
}
static int note_h(const Note &k) { return 74 + (k.head_n ? 38 : 0) + k.lead_n * 32 + (k.head_n || k.lead_n ? 12 : 0); }
static void note_card(const Note &k, int y) {
  const int h = note_h(k), x = X0 + NOTE_PAD;
  if (y >= clip1 || y + h <= clip0) return;
  rrect(X0, y, RW, h, 34, PANE);
  note_icon(k, x + ICON_SIDE / 2, y + 38);
  char when[32];
  call_when(when, sizeof when, k.at);
  const int xr = X0 + RW - NOTE_PAD, w = text_w(f_small, when), xt = x + ICON_SIDE + 12;
  text(f_small, when, xr, y + 38, DIM, RIGHT);
  text_in(f_small, k.app, xt, y + 38, xr - w - 14 - xt, DIM, LEFT);
  int at = y + 74 + 17;
  if (k.head_n) rich_line(f_tile, k.pics, k.title, k.head, x, at, INK), at += 38;
  for (int i = 0; i < k.lead_n; i++, at += 32) rich_line(f_small, k.pics, *k.brief ? k.brief : k.text, k.lead[i], x, at, INK);
}
static bool notes_clearable() {
  for (int i = 0; i < notes_n; i++)
    if (note_shown(notes_v[i]) && notes_v[i].note->flags & NOTE_CLEARABLE) return true;
  return false;
}
template <class F> static int notes_each(F f) {
  int y = NOTE_Y - (int)nlist;
  for (int i = 0; i < notes_n; i++)
    if (note_shown(notes_v[i])) f(*notes_v[i].note, y), y += note_h(*notes_v[i].note) + NOTE_GAP;
  return y;
}
static int notes_end() {
  if (themed(SURF_NOTES)) return themed_end(SURF_NOTES);
  faces_lock();
  int y = notes_each([](const Note &, int) {}) + (int)nlist;
  if (notes_clearable()) y += 72 + NOTE_GAP;
  faces_unlock();
  return max(0, y - (LCD_H - NOTE_HANDLE));
}
static bool note_there(uint32_t id) {
  faces_lock();
  const int i = slot_find(id);
  const bool there = i >= 0 && note_shown(notes_v[i]);
  faces_unlock();
  return there;
}
static uint32_t note_at(int y, bool clearable = false) {
  uint32_t id = 0;
  faces_lock();
  notes_each([&](const Note &k, int top) {
    if (y >= top && y < top + note_h(k) && (!clearable || k.flags & NOTE_CLEARABLE)) id = k.id;
  });
  faces_unlock();
  return id;
}

static void draw_notes() {
  const int h = (int)notes.at, dy = h - LCD_H;
  if (open_all(notes)) fill(SHADE_BG);
  else rrect(0, -48, LCD_W, h + 48, 44, SHADE_BG);
  if (themed(SURF_NOTES)) return themed_draw(SURF_NOTES, dy);
  const int band = clip1;
  clip1 = max(clip0, min(clip1, h - NOTE_HANDLE));
  bool any = false;
  const int end = notes_each([&](const Note &k, int y) {
    any = true;
    if (k.id == card_id) draw_dx = (int)card_dx;
    if (y + dy < h) note_card(k, y + dy);
    draw_dx = 0;
  });
  if (!any) text_in(f_mid, tr(L_no_notifications), LCD_W / 2, LCD_H / 2 + dy, RW, DIM);
  else if (notes_clearable()) button(end + 36 + dy, tr(armed(ARM_CLEAR) ? L_tap_again : L_clear), armed(ARM_CLEAR) ? BAD : PANE, armed(ARM_CLEAR) ? 0x000000 : INK);
  clip1 = band;
  rrect(LCD_W / 2 - 30, h - 26, 60, 6, 3, OFFC);
}

static void note_layout() {
  faces_lock();
  if (const Note *k = note_of(note_id)) {
    note_rev = k->rev;
    note_head_n = rich_lines(f_tile, k->pics, k->title, RW - 24, note_head, 3);
    note_body_n = rich_lines(f_small, k->pics, *k->text ? k->text : k->brief, RW - 24, note_body, NOTE_LINES);
  }
  faces_unlock();
}
static void note_open(uint32_t id) {
  if (!note_of(id)) return;
  if (view != W_NOTE && view != W_REPLY) note_from = view;
  note_id = id, note_layout();
  if (note_asked.state != DIAL_WAIT) note_asked.state = DIAL_IDLE;
  peek = {}, sheet_set(notes, 0, true), sheet_set(apps, 0, true);
  scroll = scroll_to = 0, go(W_NOTE);
}
static void note_back(bool list = true) {
  go(note_from);
  if (list) sheet_set(notes, LCD_H, true);
}
static int note_rows(const Note &k) { return k.acts_n + (k.flags & NOTE_CLEARABLE ? 1 : 0); }
static int note_row_y(int i) { return 188 + note_head_n * 40 + note_body_n * 33 + 52 + i * NOTE_ROW; }
static int note_end() {
  faces_lock();
  const Note *const k = note_of(note_id);
  const int rows = k ? note_rows(*k) : 0;
  faces_unlock();
  return max(0, (rows ? note_row_y(rows - 1) + 36 : note_row_y(0) - 40) - 450);
}
static const char *note_why() {
  switch (note_asked.why) {
    case NOTE_GONE: return tr(L_note_gone);
    case NOTE_NO_LINK: return tr(L_no_phone);
    case NOTE_LOST: return tr(L_dial_lost);
    case NOTE_SILENT: return tr(L_dial_silent);
    default: return tr(L_note_error);
  }
}
static void draw_note_w() {
  const int off = (int)scroll;
  const Note *const k = note_of(note_id);
  if (!k || k->rev != note_rev) return header("");
  note_icon(*k, X0 + 12 + ICON_SIDE / 2, 140 - off);
  char when[32];
  call_when(when, sizeof when, k->at), text(f_small, when, X0 + 12 + ICON_SIDE + 14, 140 - off, DIM, LEFT);
  int y = 188 - off;
  for (int i = 0; i < note_head_n; i++, y += 40) rich_line(f_tile, k->pics, k->title, note_head[i], X0 + 12, y, INK);
  for (int i = 0; i < note_body_n; i++, y += 33) rich_line(f_small, k->pics, *k->text ? k->text : k->brief, note_body[i], X0 + 12, y, INK);
  for (int i = 0; i < note_rows(*k); i++) {
    const bool act = i < k->acts_n, mine = act && note_asked.id == note_id && note_asked.index == i && note_asked.state != DIAL_IDLE;
    const DialState s = mine ? note_asked.state : DIAL_IDLE;
    button(note_row_y(i) - off, s == DIAL_FAILED ? note_why() : act ? k->acts[i].label : tr(L_clear), s == DIAL_TAKEN ? OK : PANE,
           s == DIAL_FAILED ? BAD : s == DIAL_WAIT ? DIM : s == DIAL_TAKEN ? 0x000000 : INK);
  }
  if (off > 0) rrect(0, 0, LCD_W, 105, 0, BG);
  header(k->app);
}
static void note_press(int i) {
  faces_lock();
  const Note *const k = note_of(note_id);
  const bool there = k && i >= 0 && i < k->acts_n, reply = there && k->acts[i].reply;
  faces_unlock();
  if (!there || note_asked.state == DIAL_WAIT) return;
  note_act = i;
  if (reply) return scroll = scroll_to = 0, go(W_REPLY);
  pressed(), note_ask(note_id, NOTE_PRESS, i), redraw = true;
}
static void tap_note(int x, int y) {
  if (x < 45 || x >= 365) return;
  faces_lock();
  const Note *const k = note_of(note_id);
  const int rows = k ? note_rows(*k) : 0, acts = k ? k->acts_n : 0;
  int i = 0;
  while (i < rows && abs(y + (int)scroll - note_row_y(i)) > 36) i++;
  faces_unlock();
  if (i >= rows) return;
  if (i == acts) return pressed(), note_clear(note_id), note_back();
  note_press(i);
}

static int reply_end() { return max(0, 150 + ((phrases ? phrases->n : 0) - 1) * NOTE_ROW + 40 - 450); }
static void draw_reply_w() {
  const int off = (int)scroll;
  for (int i = 0; phrases && i < phrases->n; i++) {
    const int y = 150 + i * NOTE_ROW - off;
    if (y - 36 >= clip1 || y + 36 <= clip0) continue;
    rrect(X0, y - 36, RW, 72, 34, PANE);
    Line l;
    if (rich_lines(f_tile, phrases->pics, phrases->s[i], RW - 48, &l, 1)) rich_line(f_tile, phrases->pics, phrases->s[i], l, X0 + 24, y, INK);
  }
  if (off > 0) rrect(0, 0, LCD_W, 105, 0, BG);
  const Note *const k = note_of(note_id);
  header(k && note_act < k->acts_n ? k->acts[note_act].label : "");
}
static void note_say(int i) {
  if (!phrases || i < 0 || i >= phrases->n) return;
  pressed(), note_ask(note_id, NOTE_REPLY, note_act, i);
  go(W_NOTE), scroll = scroll_to = note_end();
}
static void tap_reply(int x, int y) {
  const int at = y + (int)scroll - (150 - 36), i = at / NOTE_ROW;
  if (x < X0 || x >= X0 + RW || at < 0 || at % NOTE_ROW >= 72) return;
  note_say(i);
}

static void tap_notes(int, int y) {
  if (!open_all(notes)) return;
  if (y >= LCD_H - NOTE_HANDLE) return sheet_set(notes, 0);
  if (const uint32_t id = note_at(y)) return note_open(id);
  faces_lock();
  const int end = notes_each([](const Note &, int) {});
  const bool all = notes_clearable();
  faces_unlock();
  if (all && y >= end && y < end + 72 && arm(ARM_CLEAR)) notes_clear(), nlist_to = 0, redraw = true;
}

static bool peek_out() { return peek.at > 0 || peek.on; }
static int peek_h() {
  if (themed(SURF_PEEK)) return themed_tall(SURF_PEEK);
  faces_lock();
  const Note *const k = note_of(peek.id);
  const int h = k ? PEEK_Y + note_h(*k) + 38 : 0;
  faces_unlock();
  return h;
}
static void draw_peek() {
  const Note *const k = note_of(peek.id);
  if (!k) return;
  const int h = PEEK_Y + note_h(*k) + 38, dy = lroundf((peek.at - 1) * h);
  if (clip0 >= h + dy) return;
  rrect(0, dy - 48, LCD_W, h + 48, 44, SHADE_BG);
  if (k->id == card_id) draw_dx = (int)card_dx;
  if (note_there(k->id)) note_card(*k, PEEK_Y + dy);
  draw_dx = 0;
  rrect(LCD_W / 2 - 30, h + dy - 20, 60, 6, 3, OFFC);
}
static void card_take(uint32_t id) {
  if (card_id && card_to != 0) note_clear(card_id);
  card_id = id, card_dx = card_to = 0;
}
static void peek_off() {
  if (peek.on) peek.on = false, peek.back = false, redraw = true;
}

static void wake();
static void sleep_now(bool quick = false, bool through = false);
static int view_end();
static void note_arrived(uint32_t id, bool hush) {
  static uint32_t buzzed;
  static const uint16_t BUZZ[] = {90, 90, 90};
  if (set.touch && !hush && (!buzzed || millis() - buzzed > PEEK_QUIET_MS)) haptics_play(BUZZ, 3), buzzed = millis() | 1;
  if (pairing_shown() || charge_on || notes.to > 0 || (note_id == id && (view == W_NOTE || view == W_REPLY))) return;
  const bool back = screen != AWAKE && screen != WAKING, held = peek.on && peek.back;
  peek = {id, millis(), peek.on ? peek.at : 0, true, back || held};
  drag_cancel(), wake();
}
static bool notes_moving() {
  static uint32_t last;
  bool moving = false;
  const float to = peek.on ? 1 : 0;
  if (screen == AWAKE && drag != DRAG_PEEK && peek.at != to) {
    peek.at += (to - peek.at) * glide_part(M_PEEK, min(50, (int)(millis() - last)) / 1000.0f, 0.3f);
    if (fabsf(to - peek.at) < 0.01f) peek.at = to;
    moving = redraw = true;
  }
  if (drag != DRAG_CARD && card_id && card_dx != card_to) {
    card_dx += (card_to - card_dx) * 0.35f;
    if (fabsf(card_to - card_dx) < 3) card_dx = card_to;
    if (card_dx == card_to) {
      if (card_to != 0) {
        note_clear(card_id);
        if (peek.id == card_id) peek_off();
      }
      card_id = 0, card_dx = card_to = 0;
    }
    moving = redraw = true;
  }
  last = millis();
  return moving;
}
static void notes_watch() {
  notes_poll();
  if (notes_changed) {
    notes_changed = false;
    if (out(notes) || view == W_NOTE || view == W_REPLY || peek_out()) redraw = true;
    faces_lock();
    const Note *const k = note_of(note_id);
    const bool there = k, other = k && k->rev != note_rev, act = k && note_act < k->acts_n && k->acts[note_act].reply;
    const bool seen = note_of(peek.id);
    faces_unlock();
    if (!seen) peek = {};
    if (view == W_REPLY && there && !act) go(W_NOTE);
    if ((view == W_NOTE || view == W_REPLY) && !there) drag_cancel(), note_back(!out(notes) && notes_n);
    else if (other) note_layout();
    if (card_id && !note_there(card_id)) card_id = 0, card_dx = card_to = 0;
  }
  if (const uint32_t id = notes_alert) notes_alert = 0, note_arrived(id, notes_hush);
  if (drag != DRAG_SCROLL) {
    if (!out(notes)) nlist = nlist_to = 0;
    else if (nlist_to > notes_end()) nlist_to = notes_end();
    if ((view == W_NOTE || view == W_REPLY) && scroll_to > view_end()) scroll_to = view_end();
  }
  if (note_asked.state == DIAL_FAILED && note_asked.ms && millis() - note_asked.ms > NOTE_WHY_MS) note_asked.ms = 0, note_asked.state = DIAL_IDLE, redraw = true;
  if (peek.on && screen == AWAKE && drag != DRAG_PEEK && drag != DRAG_CARD && drag != DRAG_PULL && millis() - peek.ms > PEEK_MS) {
    const bool back = peek.back;
    peek_off();
    if (back) peek = {}, sleep_now(false, true);
  }
}
