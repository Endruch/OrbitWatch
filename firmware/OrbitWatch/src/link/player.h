#pragma once
#include "calls.h"

enum PlayerOp : uint8_t { OP_PLAYER = 0x50, OP_PLAYER_DO };
enum { PLAYER_ON = 1, PLAYER_RUNS = 2, PLAYER_PREV = 4, PLAYER_NEXT = 8, PLAYER_SEEK = 16, PLAYER_FLAGS = 32 };
#define PLAYER_FIXED 15
static struct { PlayerNow now; uint32_t ms; uint8_t ch; bool told; } player;
static volatile bool player_changed;

static bool player_op(uint8_t op) { return op == OP_PLAYER; }
static bool player_words(const uint8_t *&p, const uint8_t *end, char *out, size_t cap) {
  char s[FRAME_MAX + 1];
  if (!call_str(p, end, s) || !utf8_ok(s)) return false;
  s[utf8_fit(s, cap)] = 0, strcpy(out, s);
  return true;
}
static void player_take(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  static PlayerNow v;
  memset(&v, 0, sizeof v);
  const uint8_t *const end = p + n;
  if (n < 1 || p[0] >= PLAYER_FLAGS || (!(p[0] & PLAYER_ON) && (p[0] || n != 1))) return a.fail(ST_BAD_REQUEST, "");
  if (p[0]) {
    if (n < PLAYER_FIXED) return a.fail(ST_BAD_REQUEST, "");
    v.on = true, v.runs = p[0] & PLAYER_RUNS, v.can_prev = p[0] & PLAYER_PREV, v.can_next = p[0] & PLAYER_NEXT, v.can_seek = p[0] & PLAYER_SEEK;
    v.track = get32(p + 1), v.at = get32(p + 5), v.length = get32(p + 9), v.speed = get16(p + 13), p += PLAYER_FIXED;
    if (!player_words(p, end, v.title, sizeof v.title) || !player_words(p, end, v.artist, sizeof v.artist) || !player_words(p, end, v.next, sizeof v.next) || p != end)
      return a.fail(ST_BAD_REQUEST, "");
  }
  faces_lock();
  if (v.on != player.now.on || v.runs != player.now.runs || v.track != player.now.track) Serial.printf("player: %s\n", !v.on ? "nothing" : v.runs ? "plays" : "paused");
  v.rev = player.now.rev + 1, player.now = v, player.ms = millis(), player.ch = ch, player.told = true;
  faces_unlock();
  player_changed = true;
}
static size_t player_handle(uint8_t ch, const uint8_t *q, size_t n, uint8_t *out) {
  if (n < 2 || (ch == CH_BLE && !link_up(ch))) return 0;
  Answer a = {out, 0};
  a.u8(q[0] | 0x80), a.u8(q[1]), a.u8(ST_OK);
  return player_take(a, ch, q + 2, n - 2), a.n;
}
static bool player_look(PlayerNow &out) {
  faces_lock();
  const bool there = player.told && link_up(player.ch);
  if (there) {
    out = player.now;
    if (out.runs) out.at += (uint64_t)(millis() - player.ms) * out.speed / 100;
    if (out.length && out.at > out.length) out.at = out.length;
  }
  faces_unlock();
  return there;
}
static void player_poll() {
  if (player.told && !link_up(player.ch)) {
    faces_lock();
    player.told = false, player.now = {}, player_asks_n = 0;
    faces_unlock();
    player_changed = true;
  }
  for (;;) {
    uint8_t b[11] = {OP_PLAYER_DO, 0};
    faces_lock();
    const bool any = player_asks_n;
    if (any) {
      const PlayerAsk &k = player_asks[0];
      b[2] = k.what, put32(b + 3, k.track), put32(b + 7, k.at);
      memmove(player_asks, player_asks + 1, --player_asks_n * sizeof *player_asks);
    }
    const uint8_t ch = player.ch;
    faces_unlock();
    if (!any) return;
    Serial.printf("player: asked %d%s\n", b[2], link_send(ch, b, sizeof b) ? "" : ", not sent");
  }
}
