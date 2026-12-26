#pragma once

#define RING_MOST_MS 120000

enum { RING_ON = 1, RING_QUIET = 2 };
enum { COVER_SILENCE = 1, COVER_REPLY = 2 };
enum RingDo : uint8_t { DO_REJECT, DO_ANSWER, DO_SILENCE };
enum RejectWhy : uint8_t { REJECT_OK, REJECT_GONE, REJECT_NO_RIGHT, REJECT_ERROR, REJECT_UNSENT };
struct Ring {
  uint32_t id, ms, req, hush, asked_ms, unsent_ms;
  uint8_t ch, why, what;
  DialState state;
  bool on, quiet;
  char num[CALL_NUM + 1], name[CALL_NAME + 1];
};
static Ring incoming;
static volatile bool ring_changed;
static volatile int cover_asked = -1;

static uint8_t cover_flags() { return (set.cover ? COVER_SILENCE : 0) | (set.reply ? COVER_REPLY : 0); }
static void cover_set(Answer &a, const uint8_t *p, size_t n) {
  if (n > 1 || (n && p[0] > (COVER_SILENCE | COVER_REPLY))) return a.fail(ST_BAD_REQUEST, "");
  if (n) cover_asked = p[0];
  const int asked = cover_asked;
  a.u8(asked < 0 ? cover_flags() : asked);
}

static void ring_take(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (n < 5 || !get32(p + 1)) return a.fail(ST_BAD_REQUEST, "");
  const uint8_t *const end = p + n;
  const uint8_t flags = p[0];
  const uint32_t id = get32(p + 1);
  p += 5;
  if (!(flags & RING_ON)) {
    if (p != end) return a.fail(ST_BAD_REQUEST, "");
    if (incoming.on && incoming.id == id && incoming.ch == ch) incoming.on = false, ring_changed = true;
    return;
  }
  char num[FRAME_MAX + 1], name[FRAME_MAX + 1];
  if (!call_str(p, end, num) || strlen(num) > CALL_NUM || !call_str(p, end, name) || !utf8_ok(name) || p != end) return a.fail(ST_BAD_REQUEST, "");
  for (const char *q = num; *q; q++)
    if (*q & 0x80) return a.fail(ST_BAD_REQUEST, "");
  if (id == incoming.id && !incoming.on) return;
  if (id != incoming.id) {
    memset(&incoming, 0, sizeof incoming);
    incoming.id = id, incoming.ms = millis(), incoming.on = true;
    Serial.println("ring: a call comes in");
  }
  name[utf8_fit(name, sizeof incoming.name)] = 0;
  incoming.ch = ch, incoming.quiet = (flags & RING_QUIET) || incoming.hush, strcpy(incoming.num, num), strcpy(incoming.name, name), ring_changed = true;
}
static void reject_set(DialState s, uint8_t why) {
  incoming.state = s, incoming.why = why, incoming.asked_ms = millis(), ring_changed = true;
  Serial.printf("ring: %s %08lx: %s %d\n", incoming.what == DO_ANSWER ? "answer" : "reject", (unsigned long)incoming.req, s == DIAL_WAIT ? "sent" : s == DIAL_TAKEN ? "done" : "failed", why);
}
static void reject_result(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (n != 5) return a.fail(ST_BAD_REQUEST, "");
  if (incoming.hush && get32(p) == incoming.hush && ch == incoming.ch) return (void)Serial.printf("ring: silence: %d\n", p[4]);
  if (!incoming.req || get32(p) != incoming.req || ch != incoming.ch) return a.fail(ST_NOT_FOUND, "");
  if (p[4] == REJECT_UNSENT) {
    if (!incoming.unsent_ms) incoming.unsent_ms = millis() | 1, ring_changed = true, Serial.println("ring: the message was not sent");
    return;
  }
  if (!incoming.on || incoming.state == DIAL_TAKEN) return;
  if (p[4] == REJECT_OK || p[4] == REJECT_GONE) reject_set(DIAL_TAKEN, p[4]), incoming.on = false;
  else reject_set(DIAL_FAILED, p[4] < REJECT_ERROR ? p[4] : REJECT_ERROR);
}
static uint32_t ring_req() {
  uint32_t v = esp_random();
  while (!v || v == incoming.req || v == incoming.hush) v++;
  return v;
}
static bool ring_ask(RingDo what, bool words = false) {
  uint8_t b[11] = {what == DO_REJECT ? OP_REJECT : OP_CALL_DO, 0};
  faces_lock();
  const bool can = incoming.on && incoming.state != DIAL_WAIT;
  if (can) {
    incoming.req = ring_req(), incoming.what = what;
    put32(b + 2, incoming.req), put32(b + 6, incoming.id), b[10] = what == DO_REJECT ? words : what;
    reject_set(DIAL_WAIT, 0);
  }
  const uint8_t ch = incoming.ch;
  faces_unlock();
  if (!can) return false;
  if (link_send(ch, b, sizeof b)) return true;
  faces_lock(), reject_set(DIAL_FAILED, DIAL_NO_LINK), faces_unlock();
  return false;
}
static void ring_silence() {
  uint8_t b[11] = {OP_CALL_DO, 0};
  faces_lock();
  incoming.quiet = true, incoming.hush = ring_req();
  put32(b + 2, incoming.hush), put32(b + 6, incoming.id), b[10] = DO_SILENCE;
  const uint8_t ch = incoming.ch;
  faces_unlock();
  Serial.printf("ring: silence %s\n", link_send(ch, b, sizeof b) ? "sent" : "not sent");
}
static void ring_poll() {
  if (!incoming.on) return;
  faces_lock();
  if (incoming.on) {
    if (!link_up(incoming.ch) || (int32_t)(millis() - incoming.ms) > RING_MOST_MS) incoming.on = false, ring_changed = true;
    else if (incoming.state == DIAL_WAIT && (int32_t)(millis() - incoming.asked_ms) > DIAL_MS) reject_set(DIAL_FAILED, DIAL_SILENT);
  }
  faces_unlock();
}
static void cover_poll() {
  static int told = -1;
  if (cover_asked >= 0) {
    faces_lock();
    const int v = cover_asked;
    set.cover = v & COVER_SILENCE, set.reply = v & COVER_REPLY, cover_asked = -1;
    faces_unlock();
    settings_save(), ring_changed = true;
  }
  const int now = cover_flags();
  if (now == told) return;
  const uint8_t b[3] = {OP_COVER_NOW, 0, (uint8_t)now};
  if (told >= 0 && link_up(CH_BLE)) link_send(CH_BLE, b, sizeof b);
  told = now;
}
