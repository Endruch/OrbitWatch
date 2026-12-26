#pragma once
#include "../faces/store.h"
#include "../gfx/rich.h"
#include "calls.h"
#include "langsync.h"

#define NOTES_V 1
#define NOTES_MAX 30
#define NOTE_MOST 4096
#define NOTE_ACTS 6
#define ITEM_MOST 6144
#define ICON_SIDE 44
#define PICS_MAX 512
#define PICS_BYTES (1024 * 1024)
#define PHRASES_MAX 12
#define NOTE_ASK_MS 4000
#define NOTE_TRIES 3

enum NoteOp : uint8_t { OP_NOTES_INFO = 0x70, OP_NOTES_LIST, OP_NOTES_PICS, OP_ITEM_BEGIN, OP_ITEM_PUT, OP_ITEM_END, OP_NOTE_DO = 0x78, OP_NOTE_DONE, OP_NOTES_LAST = 0x7F };
enum ItemKind : uint8_t { ITEM_NOTE, ITEM_PIC, ITEM_PHRASES, ITEM_KINDS };
enum NoteDo : uint8_t { NOTE_CLEAR, NOTE_PRESS, NOTE_REPLY };
enum NoteWhy : uint8_t { NOTE_OK, NOTE_GONE, NOTE_ERROR, NOTE_NO_LINK = 0x80, NOTE_LOST, NOTE_SILENT };
enum { NOTE_CLEARABLE = 1, NOTE_QUIET = 2 };

struct NoteAct { bool reply; const char *label; };
struct Note {
  uint32_t id, rev, at, color, icon;
  uint8_t flags, acts_n;
  Rich pics;
  NoteAct acts[NOTE_ACTS];
  const char *app, *title, *brief, *text;
  Line head, lead[2];
  uint8_t head_n, lead_n;
  char pool[];
};
struct NoteSlot { uint32_t id, rev; Note *note; };
struct Phrases {
  uint32_t crc;
  int n;
  Rich pics;
  const char *s[PHRASES_MAX];
  char pool[];
};
struct PicSlot { uint32_t id, crc, ms; uint16_t size; Pic *pic; };
struct Cleared { uint32_t id, rev, req, ms; uint8_t tries; };
struct NoteAsk {
  uint32_t req, id, rev, ms;
  uint8_t what, index;
  DialState state;
  uint8_t why;
};

static NoteSlot notes_v[NOTES_MAX];
static int notes_n;
static Phrases *phrases;
static PicSlot *pics_v;
static int pics_n;
static uint32_t pics_bytes;
static Cleared cleared[NOTES_MAX];
static int cleared_n;
static NoteAsk note_asked;
static uint8_t notes_ch;
static bool notes_synced;
static volatile bool notes_changed;
static volatile uint32_t notes_alert, notes_ms;
static volatile bool notes_hush;
static struct { bool on; uint8_t kind, ch; uint32_t id, crc; uint16_t size, got; uint8_t *b; } item;

static bool notes_op(uint8_t op) { return op >= OP_NOTES_INFO && op <= OP_NOTES_LAST; }
static bool notes_busy() { return notes_ms && millis() - notes_ms < 1500; }
static void notes_begin() {
  item.b = (uint8_t *)store_mem(ITEM_MOST);
  pics_v = (PicSlot *)store_mem(PICS_MAX * sizeof(PicSlot));
}

static int pic_find(uint32_t id) {
  for (int i = 0; i < pics_n; i++)
    if (pics_v[i].id == id) return i;
  return -1;
}
static const Pic *pic_of(uint32_t id) {
  const int i = id ? pic_find(id) : -1;
  return i < 0 ? nullptr : pics_v[i].pic;
}
static const bool pics_given = (pic_get = pic_of, true);
static bool rich_has(const Rich &r, uint32_t id) {
  for (int i = 0; i < r.n; i++)
    if (r.v[i].id == id) return true;
  return false;
}
static bool pic_used(uint32_t id) {
  for (int i = 0; i < notes_n; i++)
    if (const Note *k = notes_v[i].note; k && (k->icon == id || rich_has(k->pics, id))) return true;
  return phrases && rich_has(phrases->pics, id);
}
static void pic_drop(int i) {
  pics_bytes -= pics_v[i].size, store_mem_free(pics_v[i].pic), pics_v[i] = pics_v[--pics_n];
}
static bool pic_room(size_t size) {
  while (pics_n >= PICS_MAX || pics_bytes + size > PICS_BYTES) {
    int old = -1;
    for (int i = 0; i < pics_n; i++)
      if ((old < 0 || (int32_t)(pics_v[i].ms - pics_v[old].ms) < 0) && !pic_used(pics_v[i].id)) old = i;
    if (old < 0) return false;
    pic_drop(old);
  }
  return true;
}

struct ItemReader {
  const uint8_t *p, *end;
  char *pool;
  bool ok = true;
  uint32_t num(int n) {
    uint32_t v = 0;
    if (end - p < n) return ok = false, 0;
    for (int i = 0; i < n; i++) v |= (uint32_t)*p++ << 8 * i;
    return v;
  }
  const char *str(int len = 1) {
    const size_t n = num(len);
    char *const s = pool;
    if (!ok || n > (size_t)(end - p)) return ok = false, "";
    memcpy(s, p, n), s[n] = 0, p += n, pool += n + 1;
    for (size_t i = 0; i < n; i++)
      if (((uint8_t)s[i] < 0x20 && s[i] != '\n') || s[i] == 0x7F) return ok = false, "";
    if (!utf8_ok(s)) return ok = false, "";
    return s;
  }
  void rich(Rich &r) {
    r.n = num(1);
    if (r.n > RICH_PICS) return (void)(ok = false, r.n = 0);
    for (int i = 0; i < r.n; i++) r.v[i].id = num(4), r.v[i].w = num(1);
  }
};
#define NOTE_TEXT_W 310
#define NOTE_POOL (NOTE_MOST + 16)
static Note *note_read(const uint8_t *b, size_t n, uint32_t id, uint32_t rev) {
  Note *const k = (Note *)store_mem(sizeof(Note) + n + 16);
  if (!k) return nullptr;
  memset(k, 0, sizeof(Note));
  ItemReader r = {b, b + n, k->pool};
  k->id = id, k->rev = rev, k->flags = r.num(1), k->at = r.num(4);
  k->color = r.num(3), k->icon = r.num(4);
  r.rich(k->pics);
  k->app = r.str(), k->title = r.str(), k->brief = r.str(), k->text = r.str(2);
  k->acts_n = r.num(1);
  if (k->acts_n > NOTE_ACTS) r.ok = false, k->acts_n = 0;
  for (int i = 0; i < k->acts_n; i++) k->acts[i].reply = r.num(1) & 1, k->acts[i].label = r.str();
  if (!r.ok || r.p != r.end) return store_mem_free(k), nullptr;
  k->head_n = rich_lines(f_tile, k->pics, k->title, NOTE_TEXT_W, &k->head, 1);
  k->lead_n = rich_lines(f_small, k->pics, *k->brief ? k->brief : k->text, NOTE_TEXT_W, k->lead, 2);
  return k;
}
static Phrases *phrases_read(const uint8_t *b, size_t n, uint32_t crc) {
  Phrases *const k = (Phrases *)store_mem(sizeof(Phrases) + n + 16);
  if (!k) return nullptr;
  memset(k, 0, sizeof(Phrases));
  ItemReader r = {b, b + n, k->pool};
  r.rich(k->pics), k->crc = crc, k->n = r.num(1);
  if (k->n > PHRASES_MAX) r.ok = false, k->n = 0;
  for (int i = 0; i < k->n; i++) k->s[i] = r.str();
  if (!r.ok || r.p != r.end) return store_mem_free(k), nullptr;
  return k;
}

static int slot_find(uint32_t id) {
  for (int i = 0; i < notes_n; i++)
    if (notes_v[i].id == id) return i;
  return -1;
}
static const Note *note_of(uint32_t id) {
  const int i = slot_find(id);
  return i < 0 ? nullptr : notes_v[i].note;
}
static bool note_words(const char *what, uint32_t id, int nth, const Rich *&r, const char *&s) {
  static const Rich NONE = {};
  r = &NONE, s = nullptr;
  if (!strcmp(what, "phrase")) {
    if (phrases && nth >= 0 && nth < phrases->n) r = &phrases->pics, s = phrases->s[nth];
    return s;
  }
  const Note *const k = note_of(id);
  if (!k) return false;
  if (!strcmp(what, "app")) s = k->app;
  else if (!strcmp(what, "title")) r = &k->pics, s = k->title;
  else if (!strcmp(what, "brief")) r = &k->pics, s = *k->brief ? k->brief : k->text;
  else if (!strcmp(what, "text")) r = &k->pics, s = *k->text ? k->text : k->brief;
  else if (!strcmp(what, "action") && nth >= 0 && nth < k->acts_n) s = k->acts[nth].label;
  return s;
}
static uint32_t note_badge(uint32_t id) {
  const Note *const k = note_of(id);
  return k && pic_of(k->icon) ? k->icon : 0;
}
static const bool words_given = (rich_words = note_words, rich_badge = note_badge, true);
static int cleared_find(uint32_t id) {
  for (int i = 0; i < cleared_n; i++)
    if (cleared[i].id == id) return i;
  return -1;
}
static bool note_shown(const NoteSlot &s) {
  if (!s.note) return false;
  const int i = cleared_find(s.id);
  return i < 0 || cleared[i].rev != s.note->rev;
}
static void cleared_drop(int i) { cleared[i] = cleared[--cleared_n]; }

static void notes_info(Answer &a) {
  a.u8(NOTES_V), a.u8(0), a.u8(NOTES_MAX), a.u16(NOTE_MOST), a.u16(ITEM_MOST), a.u8(PIC_H), a.u8(ICON_SIDE), a.u8(notes_n);
}
static void notes_list(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (n < 1 || n != 1 + p[0] * 8u) return a.fail(ST_BAD_REQUEST, "");
  if (p[0] > NOTES_MAX) return a.fail(ST_TOO_BIG, "");
  static NoteSlot next[NOTES_MAX];
  uint32_t need = 0;
  const int count = *p++;
  for (int i = 0; i < count; i++, p += 8) {
    next[i] = {get32(p), get32(p + 4), nullptr};
    if (!next[i].id) return a.fail(ST_BAD_REQUEST, "");
    for (int k = 0; k < i; k++)
      if (next[k].id == next[i].id) return a.fail(ST_BAD_REQUEST, "");
  }
  for (int i = 0; i < count; i++) {
    if (const int k = slot_find(next[i].id); k >= 0) std::swap(next[i].note, notes_v[k].note);
    if (!next[i].note || next[i].note->rev != next[i].rev) need |= 1u << i;
  }
  for (int i = 0; i < notes_n; i++)
    if (notes_v[i].note) store_mem_free(notes_v[i].note);
  memcpy(notes_v, next, count * sizeof *next), notes_n = count;
  for (int i = cleared_n - 1; i >= 0; i--)
    if (const int k = slot_find(cleared[i].id); k < 0 || notes_v[k].rev != cleared[i].rev) cleared_drop(i);
  notes_ch = ch, notes_synced = notes_changed = true;
  a.u32(need);
}
static void notes_pics(Answer &a, const uint8_t *p, size_t n) {
  if (n < 1 || n != 1 + p[0] * 4u) return a.fail(ST_BAD_REQUEST, "");
  uint8_t need[8] = {};
  for (int i = 0; i < p[0]; i++)
    if (const int k = pic_find(get32(p + 1 + i * 4)); k < 0) need[i >> 3] |= 1 << (i & 7);
    else pics_v[k].ms = millis();
  for (uint8_t v : need) a.u8(v);
}
static bool item_held(uint8_t kind, uint32_t id, uint32_t crc) {
  if (kind == ITEM_NOTE) {
    const Note *k = note_of(id);
    return k && k->rev == crc;
  }
  if (kind == ITEM_PHRASES) return phrases && phrases->crc == crc;
  const int i = pic_find(id);
  return i >= 0 && pics_v[i].crc == crc;
}
static void item_start(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (n != 11 || p[0] >= ITEM_KINDS) return a.fail(ST_BAD_REQUEST, "");
  const uint8_t kind = p[0];
  const uint32_t id = get32(p + 1), crc = get32(p + 5);
  const size_t size = p[9] | p[10] << 8;
  if (!size || (kind != ITEM_PHRASES && !id)) return a.fail(ST_BAD_REQUEST, "");
  if (size > (kind == ITEM_PIC ? ITEM_MOST : NOTE_MOST)) return a.fail(ST_TOO_BIG, "");
  if (kind == ITEM_NOTE && slot_find(id) < 0) return a.fail(ST_NOT_FOUND, "");
  if (item_held(kind, id, crc)) return item.on = false, a.u16(size);
  if (!item.on || item.kind != kind || item.ch != ch || item.id != id || item.crc != crc || item.size != size)
    item.on = true, item.kind = kind, item.ch = ch, item.id = id, item.crc = crc, item.size = size, item.got = 0;
  if (size > 800) notes_ms = millis() | 1;
  a.u16(item.got);
}
static void item_put(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (!item.on || item.ch != ch) return a.fail(ST_NO_UPLOAD, "");
  if (n < 3) return a.fail(ST_BAD_REQUEST, "");
  const size_t at = p[0] | p[1] << 8;
  p += 2, n -= 2;
  if (at > item.got || at + n > item.size) a.b[2] = ST_BAD_OFFSET;
  else if (at == item.got) memcpy(item.b + at, p, n), item.got += n;
  if (notes_ms) notes_ms = millis() | 1;
  a.u16(item.got);
}
static bool pic_take(Answer &a) {
  const uint8_t *b = item.b;
  if (item.size < sizeof(Pic) || !b[0] || !b[1] || b[2] > 1 || b[3] || item.size != pic_size(b[0], b[1], b[2])) return a.fail(ST_BAD_PACKAGE, ""), false;
  if (const int i = pic_find(item.id); i >= 0) pic_drop(i);
  Pic *const p = pic_room(item.size) ? (Pic *)store_mem(item.size) : nullptr;
  if (!p) return a.fail(ST_NO_SPACE, ""), false;
  memcpy(p, b, item.size), pics_v[pics_n++] = {item.id, item.crc, millis(), item.size, p}, pics_bytes += item.size;
  return true;
}
static void item_end(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (n != 10 || p[0] >= ITEM_KINDS) return a.fail(ST_BAD_REQUEST, "");
  const uint32_t id = get32(p + 1), crc = get32(p + 5);
  const bool alert = p[9] & 1;
  if (item_held(p[0], id, crc)) return;
  if (!item.on || item.ch != ch || item.kind != p[0] || item.id != id || item.crc != crc) return a.fail(ST_NO_UPLOAD, "");
  if (item.got != item.size) return a.b[2] = ST_INCOMPLETE, a.u16(item.got);
  item.on = false;
  if (crc32(item.b, item.size) != crc) return a.fail(ST_BAD_SUM, "");
  if (item.kind == ITEM_PIC) {
    if (pic_take(a)) notes_changed = true;
    return;
  }
  if (item.kind == ITEM_PHRASES) {
    Phrases *const k = phrases_read(item.b, item.size, crc);
    if (!k) return a.fail(ST_BAD_PACKAGE, "");
    if (phrases) store_mem_free(phrases);
    phrases = k, notes_changed = true;
    return;
  }
  const int i = slot_find(id);
  if (i < 0) return a.fail(ST_NOT_FOUND, "");
  Note *const k = note_read(item.b, item.size, id, crc);
  if (!k) return a.fail(ST_BAD_PACKAGE, "");
  if (notes_v[i].note) store_mem_free(notes_v[i].note);
  notes_v[i].note = k, notes_changed = true;
  if (alert) notes_hush = p[9] & 2, notes_alert = id;
  Serial.printf("notes: %08lx taken, %u bytes%s\n", (unsigned long)id, item.size, alert ? ", new" : "");
}
static void ask_set(DialState s, uint8_t why) {
  note_asked.state = s, note_asked.why = why, note_asked.ms = millis(), notes_changed = true;
  Serial.printf("notes: request %08lx: %s %d\n", (unsigned long)note_asked.req, s == DIAL_WAIT ? "sent" : s == DIAL_TAKEN ? "done" : "failed", why);
}
static void note_done(Answer &a, uint8_t ch, const uint8_t *p, size_t n) {
  if (n != 5) return a.fail(ST_BAD_REQUEST, "");
  const uint32_t req = get32(p);
  if (!req || ch != notes_ch) return a.fail(ST_NOT_FOUND, "");
  for (int i = 0; i < cleared_n; i++)
    if (cleared[i].req == req) {
      if (p[4] != NOTE_OK) cleared_drop(i), notes_changed = true;
      else cleared[i].tries = NOTE_TRIES + 1;
      return;
    }
  if (note_asked.req != req) return a.fail(ST_NOT_FOUND, "");
  const bool late = note_asked.state == DIAL_FAILED && (note_asked.why == NOTE_SILENT || note_asked.why == NOTE_LOST);
  if (note_asked.state != DIAL_WAIT && !late) return;
  ask_set(p[4] == NOTE_OK ? DIAL_TAKEN : DIAL_FAILED, p[4] <= NOTE_ERROR ? p[4] : NOTE_ERROR);
}
static size_t notes_handle(uint8_t ch, const uint8_t *q, size_t n, uint8_t *out) {
  if (n < 2 || n > FRAME_MAX || (ch == CH_BLE && (calls_shut || !link_up(ch)))) return 0;
  Answer a = {out, 0};
  a.u8(q[0] | 0x80), a.u8(q[1]), a.u8(ST_OK);
  const uint8_t op = q[0];
  q += 2, n -= 2;
  faces_lock();
  switch (op) {
    case OP_NOTES_INFO: notes_info(a); break;
    case OP_NOTES_LIST: notes_list(a, ch, q, n); break;
    case OP_NOTES_PICS: notes_pics(a, q, n); break;
    case OP_ITEM_BEGIN: item_start(a, ch, q, n); break;
    case OP_ITEM_PUT: item_put(a, ch, q, n); break;
    case OP_ITEM_END: item_end(a, ch, q, n); break;
    case OP_NOTE_DONE: note_done(a, ch, q, n); break;
    default: a.fail(ST_BAD_OP, ""); break;
  }
  faces_unlock();
  return a.n;
}

static bool note_send(uint32_t req, uint32_t id, uint32_t rev, uint8_t what, uint8_t index = 0, uint8_t phrase = 0, uint32_t crc = 0) {
  uint8_t b[21] = {OP_NOTE_DO, 0};
  put32(b + 2, req), put32(b + 6, id), put32(b + 10, rev);
  b[14] = what, b[15] = index, b[16] = phrase, put32(b + 17, crc);
  return link_send(notes_ch, b, sizeof b);
}
static uint32_t note_req() {
  static uint32_t last;
  uint32_t v = esp_random();
  while (!v || v == last) v++;
  return last = v;
}
static bool note_ask(uint32_t id, uint8_t what, uint8_t index, uint8_t phrase = 0) {
  faces_lock();
  const Note *const k = note_of(id);
  const bool can = k && note_asked.state != DIAL_WAIT;
  uint32_t crc = 0;
  if (can) {
    note_asked = {note_req(), id, k->rev, 0, what, index};
    crc = phrases ? phrases->crc : 0;
    if (notes_synced && link_up(notes_ch)) ask_set(DIAL_WAIT, 0);
    else ask_set(DIAL_FAILED, NOTE_NO_LINK);
  }
  const NoteAsk q = note_asked;
  faces_unlock();
  if (!can || q.state != DIAL_WAIT) return false;
  if (note_send(q.req, id, q.rev, what, index, phrase, crc)) return true;
  faces_lock(), ask_set(DIAL_FAILED, NOTE_NO_LINK), faces_unlock();
  return false;
}
static void note_clear(uint32_t id) {
  faces_lock();
  const Note *const k = note_of(id);
  if (k && k->flags & NOTE_CLEARABLE) {
    if (const int i = cleared_find(id); i >= 0) cleared_drop(i);
    if (cleared_n < NOTES_MAX) cleared[cleared_n++] = {id, k->rev, note_req(), 0, 0};
    notes_changed = true;
  }
  faces_unlock();
}
static void notes_clear() {
  uint32_t ids[NOTES_MAX];
  int n = 0;
  faces_lock();
  for (int i = 0; i < notes_n; i++)
    if (note_shown(notes_v[i]) && notes_v[i].note->flags & NOTE_CLEARABLE) ids[n++] = notes_v[i].id;
  faces_unlock();
  for (int i = 0; i < n; i++) note_clear(ids[i]);
}
static void notes_poll() {
  const bool up = link_up(notes_ch);
  if (!up) notes_synced = false;
  if (note_asked.state == DIAL_WAIT) {
    faces_lock();
    if (note_asked.state == DIAL_WAIT) {
      if (!up) ask_set(DIAL_FAILED, NOTE_LOST);
      else if ((int32_t)(millis() - note_asked.ms) > DIAL_MS) ask_set(DIAL_FAILED, NOTE_SILENT);
    }
    faces_unlock();
  }
  if (!cleared_n) return;
  Cleared go = {};
  faces_lock();
  for (int i = cleared_n - 1; i >= 0; i--) {
    Cleared &c = cleared[i];
    if (!notes_synced) {
      if (c.tries <= NOTE_TRIES) c.tries = 0;
      continue;
    }
    if (c.tries > NOTE_TRIES || (c.tries && (int32_t)(millis() - c.ms) < NOTE_ASK_MS)) continue;
    if (c.tries == NOTE_TRIES) {
      cleared_drop(i), notes_changed = true;
      continue;
    }
    go = c;
  }
  if (const int i = go.id ? cleared_find(go.id) : -1; i >= 0) cleared[i].tries++, cleared[i].ms = millis();
  faces_unlock();
  if (go.id) note_send(go.req, go.id, go.rev, NOTE_CLEAR);
}
static void notes_forget() {
  for (int i = 0; i < notes_n; i++)
    if (notes_v[i].note) store_mem_free(notes_v[i].note);
  while (pics_n) pic_drop(pics_n - 1);
  if (phrases) store_mem_free(phrases);
  phrases = nullptr, notes_n = cleared_n = 0, item.on = notes_synced = false, notes_alert = 0;
  memset(&note_asked, 0, sizeof note_asked);
  notes_changed = true;
}
