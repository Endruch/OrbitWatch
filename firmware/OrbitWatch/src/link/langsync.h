#pragma once
#include "../faces/store.h"
#include "../lang.h"

enum LangOp : uint8_t { OP_LANG_BEGIN = 0x60, OP_LANG_PUT, OP_LANG_END, OP_LANG_LAST = 0x6F };
static bool lang_up;
static uint8_t lang_ch;
static volatile bool lang_ready;

static bool link_up(uint8_t ch);

static bool lang_op(uint8_t op) { return op >= OP_LANG_BEGIN && op <= OP_LANG_LAST; }
static uint32_t crc32(const uint8_t *p, size_t n) {
  uint32_t c = ~0u;
  while (n--) {
    c ^= *p++;
    for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
  }
  return ~c;
}
static void lang_begin() {
  for (Lang **l : {&lang_now, &lang_next}) *l = (Lang *)store_mem(sizeof(Lang)), memset(*l, 0, sizeof(Lang));
}
static bool lang_tag_ok(const char *s) {
  if (strlen(s) < 2) return false;
  for (; *s; s++)
    if (!isalnum((uint8_t)*s) && *s != '-') return false;
  return true;
}
static void lang_load() {
  char *const b = (char *)store_mem(LANG_TAG + LANG_MOST);
  if (!b) return;
  const size_t n = file_get(path("lang"), b, LANG_TAG + LANG_MOST);
  faces_lock();
  if (n > LANG_TAG && !b[LANG_TAG - 1] && lang_tag_ok(b)) {
    Lang &l = *lang_next;
    strcpy(l.tag, b), l.size = l.got = n - LANG_TAG, memcpy(l.text, b + LANG_TAG, l.size);
    l.crc = crc32((const uint8_t *)l.text, l.size), lang_up = false;
    const int words = lang_parse(l);
    lang_ready = words > 0;
    Serial.printf("lang: %s, %d of %d words\n", l.tag, words, L_N);
  } else Serial.println("lang: en, the firmware's own");
  faces_unlock();
  store_mem_free(b);
}
static bool lang_held(const char *tag, uint32_t crc, size_t size) {
  const Lang &l = lang_ready ? *lang_next : *lang_now;
  return l.size == size && l.crc == crc && !strcmp(l.tag, tag);
}
static void lang_start(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (n < 7 || p[6] != n - 7 || p[6] >= LANG_TAG) return a.fail(ST_BAD_REQUEST, "");
  const size_t size = p[0] | p[1] << 8;
  const uint32_t crc = get32(p + 2);
  char tag[LANG_TAG] = {};
  memcpy(tag, p + 7, n - 7);
  if (!size || !lang_tag_ok(tag)) return a.fail(ST_BAD_REQUEST, "");
  if (size > LANG_MOST) return a.fail(ST_TOO_BIG, "");
  if (lang_held(tag, crc, size)) return lang_up = false, a.u16(size);
  Lang &l = *lang_next;
  if (!lang_up || lang_ch != ch || l.size != size || l.crc != crc || strcmp(l.tag, tag))
    lang_ready = false, lang_up = true, lang_ch = ch, l.size = size, l.crc = crc, l.got = 0, strcpy(l.tag, tag);
  a.u16(l.got);
}
static void lang_put(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (!lang_up || lang_ch != ch) return a.fail(ST_NO_UPLOAD, "");
  if (n < 3) return a.fail(ST_BAD_REQUEST, "");
  Lang &l = *lang_next;
  const size_t at = p[0] | p[1] << 8;
  p += 2, n -= 2;
  if (at > l.got || at + n > l.size) a.b[2] = ST_BAD_OFFSET;
  else if (at == l.got) memcpy(l.text + at, p, n), l.got += n;
  a.u16(l.got);
}
static void lang_end(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (n != 4) return a.fail(ST_BAD_REQUEST, "");
  if (!lang_up) {
    faces_lock();
    const Lang &held = lang_ready ? *lang_next : *lang_now;
    const bool same = held.size && held.crc == get32(p);
    faces_unlock();
    if (same) return;
  }
  Lang &l = *lang_next;
  if (!lang_up || lang_ch != ch || l.crc != get32(p)) return a.fail(ST_NO_UPLOAD, "");
  if (l.got != l.size) return a.b[2] = ST_INCOMPLETE, a.u16(l.got);
  lang_up = false;
  if (crc32((const uint8_t *)l.text, l.size) != l.crc) return a.fail(ST_BAD_SUM, "");
  char *const b = (char *)store_mem(LANG_TAG + l.size);
  if (!b) return a.fail(ST_IO, "");
  const size_t size = LANG_TAG + l.size;
  memset(b, 0, LANG_TAG), strcpy(b, l.tag), memcpy(b + LANG_TAG, l.text, l.size);
  const int words = lang_parse(l);
  if (words && !(store_ok && file_put("lang", b, size))) Serial.println("lang: not kept, gone after a restart");
  store_mem_free(b);
  if (!words) return a.fail(ST_BAD_PACKAGE, "no words");
  Serial.printf("lang: %s taken, %d of %d words, %u bytes\n", l.tag, words, L_N, l.size);
  lang_ready = true;
}
static size_t lang_handle(uint8_t ch, const uint8_t *q, size_t n, uint8_t *out) {
  if (n < 2 || n > FRAME_MAX || (ch == CH_BLE && !link_up(ch))) return 0;
  Answer a = {out, 0};
  a.u8(q[0] | 0x80), a.u8(q[1]), a.u8(ST_OK);
  const uint8_t op = q[0];
  q += 2, n -= 2;
  switch (op) {
    case OP_LANG_BEGIN: faces_lock(), lang_start(a, ch, q, n), faces_unlock(); break;
    case OP_LANG_PUT: lang_put(a, ch, q, n); break;
    case OP_LANG_END: lang_end(a, ch, q, n); break;
    default: a.fail(ST_BAD_OP, ""); break;
  }
  return a.n;
}
static bool lang_poll() {
  if (!lang_ready) return false;
  faces_lock();
  const bool take = lang_ready;
  if (take) std::swap(lang_now, lang_next), lang_ready = false;
  faces_unlock();
  return take;
}
