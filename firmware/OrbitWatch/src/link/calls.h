#pragma once
#include "../faces/store.h"
#include "../gfx/draw.h"
#include "../settings.h"

#define CALLS_V 1
#define CALLS_MAX 50
#define CALL_NUM 31
#define CALL_NAME 95
#define DIAL_MS 5000

enum CallOp : uint8_t { OP_CALLS_INFO = 0x20, OP_CALLS_BEGIN, OP_CALLS_PUT, OP_CALLS_END, OP_RING, OP_COVER, OP_TALK, OP_HANGUP_RESULT, OP_DIAL = 0x28, OP_DIAL_RESULT, OP_REJECT, OP_REJECT_RESULT, OP_COVER_NOW, OP_HANGUP, OP_CALL_DO, OP_CALLS_LAST = 0x2F };
enum CallKind : uint8_t { CALL_IN = 1, CALL_OUT, CALL_MISSED, CALL_REJECTED };
struct Call {
  uint32_t at;
  uint8_t kind;
  char num[CALL_NUM + 1], name[CALL_NAME + 1];
};
struct CallRow { uint8_t first, n; };
struct CallLog {
  uint32_t rev;
  uint8_t ch, n, rows_n;
  CallRow rows[CALLS_MAX];
  Call c[CALLS_MAX];
};
static CallLog *calls_now, *calls_next;
static struct { bool on; uint8_t count; } calls_up;
static volatile bool calls_changed;
static bool calls_shut;

enum DialState : uint8_t { DIAL_IDLE, DIAL_WAIT, DIAL_TAKEN, DIAL_FAILED };
enum DialWhy : uint8_t { DIAL_OK, DIAL_OFF_THERE, DIAL_NO_RIGHT, DIAL_NOT_THERE, DIAL_BUSY, DIAL_ERROR, DIAL_NO_LINK = 0x80, DIAL_LOST, DIAL_SILENT, DIAL_REFUSED };
struct Dial {
  uint32_t id, ms;
  uint8_t ch;
  DialState state;
  uint8_t why;
};
static Dial dial;

static bool link_send(uint8_t ch, const uint8_t *b, size_t n);
static bool link_up(uint8_t ch);
static void notes_forget();

enum CallsSeen : uint8_t { CALLS_LIST, CALLS_UNSENT, CALLS_NO_PHONE };
static CallsSeen calls_seen() {
  if (calls_now->rev && link_up(calls_now->ch)) return CALLS_LIST;
  return link_up(CH_BLE) ? CALLS_UNSENT : CALLS_NO_PHONE;
}

static bool calls_op(uint8_t op) { return op >= OP_CALLS_INFO && op <= OP_CALLS_LAST; }

static void calls_begin() {
  for (CallLog **l : {&calls_now, &calls_next}) *l = (CallLog *)store_mem(sizeof(CallLog)), memset(*l, 0, sizeof(CallLog));
}
static bool call_known(const char *num) {
  for (int i = 0; i < calls_now->n; i++)
    if (*num && !strcmp(calls_now->c[i].num, num)) return true;
  return false;
}
static void calls_group(CallLog &l) {
  l.rows_n = 0;
  for (int i = 0; i < l.n; i++) {
    if (i && *l.c[i].num && !strcmp(l.c[i].num, l.c[i - 1].num)) l.rows[l.rows_n - 1].n++;
    else l.rows[l.rows_n++] = {(uint8_t)i, 1};
  }
}

static bool call_str(const uint8_t *&p, const uint8_t *end, char *out) {
  if (p >= end || end - p - 1 < *p) return false;
  const size_t n = *p++;
  memcpy(out, p, n), out[n] = 0, p += n;
  for (size_t i = 0; i < n; i++)
    if ((uint8_t)out[i] < 0x20 || out[i] == 0x7F) return false;
  return true;
}
static bool call_read(const uint8_t *&p, const uint8_t *end, Call &c) {
  char s[FRAME_MAX + 1];
  if (end - p < 5 || p[0] < CALL_IN || p[0] > CALL_REJECTED) return false;
  c.kind = p[0], c.at = get32(p + 1), p += 5;
  if (!call_str(p, end, s) || strlen(s) > CALL_NUM) return false;
  for (const char *q = s; *q; q++)
    if (*q & 0x80) return false;
  strcpy(c.num, s);
  if (!call_str(p, end, s) || !utf8_ok(s)) return false;
  s[utf8_fit(s, sizeof c.name)] = 0, strcpy(c.name, s);
  return true;
}

static void calls_info(Answer &a, uint8_t ch) {
  const bool same = calls_now->ch == ch;
  a.u8(CALLS_V), a.u8(set.calls | set.dial << 1), a.u32(same ? calls_now->rev : 0), a.u8(same ? calls_now->n : 0);
  a.u8(CALLS_MAX), a.u8(CALL_NUM), a.u8(CALL_NAME);
}
static bool calls_held(uint8_t ch, uint32_t rev) { return calls_now->rev == rev && calls_now->ch == ch; }
static void calls_start(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (n != 5 || !get32(p)) return a.fail(ST_BAD_REQUEST, "");
  if (p[4] > CALLS_MAX) return a.fail(ST_TOO_BIG, "");
  const uint32_t rev = get32(p);
  if (calls_held(ch, rev)) return calls_up.on = false, a.u8(p[4]);
  if (!calls_up.on || calls_next->rev != rev || calls_next->ch != ch || calls_up.count != p[4])
    calls_up = {true, p[4]}, calls_next->rev = rev, calls_next->ch = ch, calls_next->n = 0;
  a.u8(calls_next->n);
}
static void calls_put(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (!calls_up.on || calls_next->ch != ch) return a.fail(ST_NO_UPLOAD, "");
  if (n < 2) return a.fail(ST_BAD_REQUEST, "");
  const uint8_t *const end = p + n;
  const int at = *p++, had = calls_next->n;
  if (at > had) a.b[2] = ST_BAD_OFFSET;
  if (at == had) {
    int k = had;
    while (p < end)
      if (k >= calls_up.count || !call_read(p, end, calls_next->c[k++])) return a.fail(ST_BAD_REQUEST, "");
    calls_next->n = k;
  }
  a.u8(calls_next->n);
}
static void calls_end(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (n != 4) return a.fail(ST_BAD_REQUEST, "");
  const uint32_t rev = get32(p);
  if (calls_held(ch, rev)) return;
  if (!calls_up.on || calls_next->ch != ch || calls_next->rev != rev) return a.fail(ST_NO_UPLOAD, "");
  if (calls_next->n != calls_up.count) return a.b[2] = ST_INCOMPLETE, a.u8(calls_next->n);
  calls_group(*calls_next);
  CallLog *const was = calls_now;
  calls_now = calls_next, calls_next = was, calls_up.on = false, calls_changed = true;
  memset(was, 0, sizeof *was);
  Serial.printf("calls: a log of %d taken, revision %08lx\n", calls_now->n, (unsigned long)rev);
}
static void dial_set(DialState s, uint8_t why) {
  dial.state = s, dial.why = why, dial.ms = millis(), calls_changed = true;
  Serial.printf("calls: request %08lx: %s %d\n", (unsigned long)dial.id, s == DIAL_WAIT ? "sent" : s == DIAL_TAKEN ? "taken" : "failed", why);
}
static void dial_result(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (n != 5) return a.fail(ST_BAD_REQUEST, "");
  if (!dial.id || get32(p) != dial.id || ch != dial.ch) return a.fail(ST_NOT_FOUND, "");
  const bool late = dial.state == DIAL_FAILED && (dial.why == DIAL_SILENT || dial.why == DIAL_LOST);
  if (dial.state != DIAL_WAIT && !late) return;
  if (p[4] == DIAL_OK) dial_set(DIAL_TAKEN, DIAL_OK);
  else dial_set(DIAL_FAILED, p[4] < DIAL_ERROR ? p[4] : DIAL_ERROR);
}
#include "ring.h"
#include "talk.h"
static size_t calls_handle(uint8_t ch, const uint8_t *q, size_t n, uint8_t *out) {
  if (n < 2 || n > FRAME_MAX || (ch == CH_BLE && (calls_shut || !link_up(ch)))) return 0;
  Answer a = {out, 0};
  a.u8(q[0] | 0x80), a.u8(q[1]), a.u8(ST_OK);
  const uint8_t op = q[0];
  q += 2, n -= 2;
  faces_lock();
  switch (op) {
    case OP_CALLS_INFO: calls_info(a, ch); break;
    case OP_CALLS_BEGIN: calls_start(a, ch, q, n); break;
    case OP_CALLS_PUT: calls_put(a, ch, q, n); break;
    case OP_CALLS_END: calls_end(a, ch, q, n); break;
    case OP_DIAL_RESULT: dial_result(a, ch, q, n); break;
    case OP_RING: ring_take(a, ch, q, n); break;
    case OP_COVER: cover_set(a, q, n); break;
    case OP_REJECT_RESULT: reject_result(a, ch, q, n); break;
    case OP_TALK: talk_take(a, ch, q, n); break;
    case OP_HANGUP_RESULT: hangup_result(a, ch, q, n); break;
    default: a.fail(ST_BAD_OP, ""); break;
  }
  faces_unlock();
  return a.n;
}

static bool dial_ask(const char *num) {
  uint8_t b[7 + CALL_NUM];
  faces_lock();
  const bool free_ = dial.state != DIAL_WAIT;
  if (free_) {
    const uint32_t was = dial.id;
    dial.id = esp_random(), dial.ch = calls_now->ch;
    while (!dial.id || dial.id == was) dial.id++;
    if (!set.dial || !call_known(num)) dial_set(DIAL_FAILED, DIAL_REFUSED);
    else if (!link_up(dial.ch)) dial_set(DIAL_FAILED, DIAL_NO_LINK);
    else {
      b[0] = OP_DIAL, b[1] = 0, put32(b + 2, dial.id), b[6] = strlen(num), memcpy(b + 7, num, b[6]);
      dial_set(DIAL_WAIT, 0);
    }
  }
  const bool send = free_ && dial.state == DIAL_WAIT;
  const uint8_t ch = dial.ch;
  faces_unlock();
  if (!send) return false;
  if (link_send(ch, b, 7 + b[6])) return true;
  faces_lock(), dial_set(DIAL_FAILED, DIAL_NO_LINK), faces_unlock();
  return false;
}
static void dial_clear() {
  faces_lock();
  if (dial.state != DIAL_WAIT) dial.id = 0, dial.state = DIAL_IDLE;
  faces_unlock();
}
static void calls_poll() {
  if (calls_shut && !link_up(CH_BLE)) calls_shut = false;
  if (dial.state != DIAL_WAIT) return;
  faces_lock();
  if (dial.state == DIAL_WAIT) {
    if (!link_up(dial.ch)) dial_set(DIAL_FAILED, DIAL_LOST);
    else if ((int32_t)(millis() - dial.ms) > DIAL_MS) dial_set(DIAL_FAILED, DIAL_SILENT);
  }
  faces_unlock();
}
static void phone_forgotten() {
  faces_lock();
  memset(calls_now, 0, sizeof *calls_now), memset(calls_next, 0, sizeof *calls_next);
  calls_up.on = false, calls_shut = calls_changed = true;
  if (dial.state == DIAL_WAIT) dial_set(DIAL_FAILED, DIAL_LOST);
  dial.id = 0;
  memset(&incoming, 0, sizeof incoming), ring_changed = true;
  memset(&talk, 0, sizeof talk), talk_changed = true;
  notes_forget();
  faces_unlock();
}
