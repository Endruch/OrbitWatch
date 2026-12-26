#pragma once

enum TalkState : uint8_t { TALK_OVER, TALK_DIALING, TALK_ON, TALK_BLIND, TALK_STATES };
struct Talk {
  uint32_t id, since, req, asked_ms;
  uint8_t ch, state, why;
  DialState end;
  char num[CALL_NUM + 1], name[CALL_NAME + 1];
};
static Talk talk;
static uint32_t talk_done;
static volatile bool talk_changed;

static bool talking() { return talk.state != TALK_OVER; }
static uint32_t talk_secs() { return talk.state == TALK_ON ? (millis() - talk.since) / 1000 : 0; }
static void talk_off(bool done) {
  if (done) talk_done = talk.id;
  if (talking()) Serial.println(done ? "talk: over" : "talk: the phone is gone");
  talk.state = TALK_OVER, talk_changed = true;
}
static void talk_take(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (n < 5 || p[0] >= TALK_STATES || !get32(p + 1)) return a.fail(ST_BAD_REQUEST, "");
  const uint8_t *const end = p + n;
  const uint8_t state = p[0];
  const uint32_t id = get32(p + 1);
  p += 5;
  if (state == TALK_OVER) {
    if (p != end) return a.fail(ST_BAD_REQUEST, "");
    if (talk.id == id && talk.ch == ch) talk_off(true);
    return;
  }
  if (end - p < 4) return a.fail(ST_BAD_REQUEST, "");
  const uint32_t secs = get32(p);
  p += 4;
  char num[FRAME_MAX + 1], name[FRAME_MAX + 1];
  if (!call_str(p, end, num) || strlen(num) > CALL_NUM || !call_str(p, end, name) || !utf8_ok(name) || p != end) return a.fail(ST_BAD_REQUEST, "");
  for (const char *q = num; *q; q++)
    if (*q & 0x80) return a.fail(ST_BAD_REQUEST, "");
  if (id == talk_done) return;
  if (id != talk.id) memset(&talk, 0, sizeof talk), talk.id = id;
  if (talk.state != state) Serial.printf("talk: %s\n", state == TALK_DIALING ? "dialling" : state == TALK_ON ? "answered" : "under way");
  name[utf8_fit(name, sizeof talk.name)] = 0;
  talk.ch = ch, talk.state = state, talk.since = millis() - secs * 1000, strcpy(talk.num, num), strcpy(talk.name, name), talk_changed = true;
}
static void hangup_set(DialState s, uint8_t why) {
  talk.end = s, talk.why = why, talk.asked_ms = millis(), talk_changed = true;
  Serial.printf("talk: hang up %08lx: %s %d\n", (unsigned long)talk.req, s == DIAL_WAIT ? "sent" : s == DIAL_TAKEN ? "done" : "failed", why);
}
static void hangup_result(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (n != 5) return a.fail(ST_BAD_REQUEST, "");
  if (!talk.req || get32(p) != talk.req || ch != talk.ch) return a.fail(ST_NOT_FOUND, "");
  if (!talking() || talk.end == DIAL_TAKEN) return;
  if (p[4] == REJECT_OK || p[4] == REJECT_GONE) hangup_set(DIAL_TAKEN, p[4]), talk_off(true);
  else hangup_set(DIAL_FAILED, p[4] < REJECT_ERROR ? p[4] : REJECT_ERROR);
}
static bool talk_hangup() {
  uint8_t b[10] = {OP_HANGUP, 0};
  faces_lock();
  const bool can = talking() && talk.end != DIAL_WAIT;
  if (can) {
    const uint32_t was = talk.req;
    talk.req = esp_random();
    while (!talk.req || talk.req == was) talk.req++;
    put32(b + 2, talk.req), put32(b + 6, talk.id);
    hangup_set(DIAL_WAIT, 0);
  }
  const uint8_t ch = talk.ch;
  faces_unlock();
  if (!can) return false;
  if (link_send(ch, b, sizeof b)) return true;
  faces_lock(), hangup_set(DIAL_FAILED, DIAL_NO_LINK), faces_unlock();
  return false;
}
static void talk_poll() {
  if (!talking()) return;
  faces_lock();
  if (talking()) {
    if (!link_up(talk.ch)) talk.end = DIAL_IDLE, talk_off(false);
    else if (talk.end == DIAL_WAIT && (int32_t)(millis() - talk.asked_ms) > DIAL_MS) hangup_set(DIAL_FAILED, DIAL_SILENT);
  }
  faces_unlock();
}
