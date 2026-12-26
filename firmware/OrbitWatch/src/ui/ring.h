#pragma once
#include "calls.h"
#include "charge.h"
#include "notes.h"

#define RING_GUARD_MS 600
#define RING_EVERY_MS 2700
#define RING_DONE_MS 3000
#define RING_Y 400
#define RING_R 44
#define RING_NO_X 92
#define RING_YES_X (LCD_W - RING_NO_X)

static bool ring_shown, ring_hid, ring_back, ring_buzzes, ring_hush;
static uint32_t ring_id, ring_ms, ring_buzz_ms;

static const char *reject_word(uint8_t why) {
  switch (why) {
    case REJECT_NO_RIGHT: return tr(L_dial_no_right);
    case DIAL_NO_LINK: return tr(L_no_phone);
    case DIAL_SILENT: return tr(L_dial_silent);
    default: return tr(L_note_error);
  }
}
static const char *ring_word() {
  if (incoming.unsent_ms) return tr(L_reply_unsent);
  return incoming.state == DIAL_FAILED ? reject_word(incoming.why) : "";
}
static void handset(int x, int y, float k, uint32_t color, bool down) {
  static const int8_t SHAPE[] = {-27, -30, -16, -32, -7, -13, -14, -5, -6, 8, 7, 16, 15, 9, 33, 19, 31, 30, 20, 35, 3, 30, -18, 12, -30, -13, -27, -30};
  const float c = down ? -0.7071f * k : k, n = down ? 0.7071f * k : 0;
  for (int i = 0; i + 3 < (int)sizeof SHAPE; i += 2) {
    const int8_t *const p = SHAPE + i;
    stroke(x + p[0] * c - p[1] * n, y + p[0] * n + p[1] * c, x + p[2] * c - p[3] * n, y + p[2] * n + p[3] * c, 2.5f, color);
  }
}
static bool ring_may_text() { return set.reply && *incoming.num; }
static void draw_ring() {
  const int x = LCD_W / 2;
  const char *const name = text_w(f_mid, incoming.name) ? incoming.name : "";
  const bool wait = !incoming.on || incoming.state == DIAL_WAIT;
  fill(BG);
  handset(x, 105, 0.95f, ACC, false);
  text_in(f_mid, *name ? name : *incoming.num ? incoming.num : tr(L_private_number), x, 205, RW, INK);
  if (*name) text_in(f_small, incoming.num, x, 252, RW, DIM);
  text_in(f_small, ring_word(), x, 310, RW, BAD);
  if (!incoming.on) return;
  circle(RING_NO_X, RING_Y, RING_R, wait ? OFFC : BAD), handset(RING_NO_X, RING_Y, 0.7f, 0xFFFFFF, true);
  circle(RING_YES_X, RING_Y, RING_R, wait ? OFFC : OK), handset(RING_YES_X, RING_Y, 0.7f, 0xFFFFFF, false);
  if (!ring_may_text()) return;
  const uint32_t c = wait ? OFFC : PANE;
  circle(x, RING_Y, RING_R, c);
  rrect(x - 21, RING_Y - 18, 42, 30, 9, 0xFFFFFF);
  for (int i = 0; i < 9; i++) stroke(x - 10, RING_Y + 10 + i, x - 1 - i, RING_Y + 10 + i, 0.5f, 0xFFFFFF);
  for (int i = -1; i < 2; i++) circle(x + i * 10, RING_Y - 3, 3, c);
}

static bool ring_touch(const TouchEv &e) {
  const bool shown = ring_shown && screen == AWAKE;
  if (!incoming.on) {
    if (!shown || e.type == T_PALM) return false;
    if (e.type == T_TAP) faces_lock(), incoming.unsent_ms = 0, faces_unlock();
    return true;
  }
  const bool ready = incoming.id == ring_id && millis() - ring_ms >= RING_GUARD_MS;
  if (e.type == T_PALM) {
    if (!set.cover || incoming.hush) return ring_hid = ring_hid || ready, false;
    if (!ready || incoming.state == DIAL_WAIT) return true;
    ring_silence(), ring_hid = ring_hush = true;
    if (set.touch) haptics_touch(set.touch);
    return true;
  }
  if (!shown) return false;
  if (e.type != T_TAP) return true;
  auto on = [&](int x) { return hypotf(e.x - x, e.y - RING_Y) <= RING_R + 12; };
  const bool no = on(RING_NO_X), yes = on(RING_YES_X), words = on(LCD_W / 2) && ring_may_text();
  if (!no && !yes && !words) return e.y < RING_Y - 80 ? ring_hid = true : true;
  if (ready && ring_ask(yes ? DO_ANSWER : DO_REJECT, words) && set.touch) haptics_touch(set.touch);
  return true;
}
static void ring_watch() {
  ring_poll(), cover_poll();
  faces_lock();
  if (incoming.unsent_ms && (int32_t)(millis() - incoming.unsent_ms) > RING_DONE_MS) incoming.unsent_ms = 0;
  const bool on = incoming.on, quiet = incoming.quiet, asked = incoming.state != DIAL_IDLE, unsent = incoming.unsent_ms;
  const bool answered = incoming.what == DO_ANSWER && (incoming.state == DIAL_WAIT || incoming.state == DIAL_TAKEN);
  const uint32_t id = incoming.id;
  faces_unlock();
  if (on && id != ring_id) ring_id = id, ring_hid = ring_hush = false, ring_ms = millis(), ring_buzz_ms = 0;
  const bool want = ((on && !ring_hid) || unsent) && !pairing_shown();
  if (want && !ring_shown) {
    ring_back = (screen != AWAKE && screen != WAKING) || (charge_on && charge_back) || (peek.on && peek.back);
    ring_shown = redraw = true;
    charge_off(), peek_off(), drag_cancel(), wake();
  }
  const bool buzz = on && want && !quiet && !asked && set.touch;
  if (buzz && (!ring_buzz_ms || (int32_t)(millis() - ring_buzz_ms) >= RING_EVERY_MS)) ring_buzz_ms = millis() | 1, haptics_play(HAP_CALL, sizeof HAP_CALL / sizeof *HAP_CALL);
  if (!buzz && ring_buzzes) haptics_stop();
  ring_buzzes = buzz;
  if (ring_changed) ring_changed = false, redraw = redraw || ring_shown;
  if (want) active_ms = millis();
  if (want || !ring_shown || screen == WAKING) return;
  ring_shown = false, redraw = true;
  if (pairing_shown() || answered || talking() || (ring_hid && !ring_hush)) return;
  if (ring_back || (ring_hush && set.palm)) sleep_now(false, true);
}
