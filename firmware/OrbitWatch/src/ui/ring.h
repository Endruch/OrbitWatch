#pragma once
#include "calls.h"
#include "charge.h"
#include "notes.h"

#define RING_GUARD_MS 600
#define RING_EVERY_MS 2700
#define RING_DONE_MS 3000

static bool ring_shown, ring_hid, ring_back, ring_buzzes;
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
static void draw_ring() {
  const int x = LCD_W / 2, y = 150;
  const char *const name = text_w(f_mid, incoming.name) ? incoming.name : "";
  const bool over = !incoming.on || incoming.state == DIAL_WAIT;
  fill(BG);
  circle(x, y, 54, over ? BAD : OK);
  handset(x, y, 0.85f, 0xFFFFFF, over);
  text_in(f_mid, *name ? name : *incoming.num ? incoming.num : tr(L_private_number), x, 265, RW, INK);
  if (*name) text_in(f_small, incoming.num, x, 312, RW, DIM);
  text_in(f_small, ring_word(), x, 372, RW, BAD);
}

static bool ring_touch(const TouchEv &e) {
  const bool shown = ring_shown && screen == AWAKE;
  if (!incoming.on) {
    if (!shown || e.type == T_PALM) return false;
    if (e.type == T_TAP) faces_lock(), incoming.unsent_ms = 0, faces_unlock();
    return true;
  }
  if (e.type == T_PALM) {
    if (!set.cover) return false;
    if (incoming.id == ring_id && millis() - ring_ms >= RING_GUARD_MS && ring_reject() && set.touch) haptics_touch(set.touch);
    return true;
  }
  if (!shown) return false;
  if (e.type == T_TAP) ring_hid = true;
  return true;
}
static void ring_watch() {
  ring_poll(), cover_poll();
  faces_lock();
  if (incoming.unsent_ms && (int32_t)(millis() - incoming.unsent_ms) > RING_DONE_MS) incoming.unsent_ms = 0;
  const bool on = incoming.on, quiet = incoming.quiet, asked = incoming.state != DIAL_IDLE, unsent = incoming.unsent_ms;
  const bool rejected = incoming.state == DIAL_TAKEN;
  const uint32_t id = incoming.id;
  faces_unlock();
  if (on && id != ring_id) ring_id = id, ring_hid = false, ring_ms = millis(), ring_buzz_ms = 0;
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
  if (!ring_hid && !pairing_shown() && (ring_back || (rejected && set.palm))) sleep_now(false, true);
}
