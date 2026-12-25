// store.h — the packages in the flash and the protocol that puts them there and takes them away (docs/protocol.md). One
// protocol, whatever brings its frames (Bluetooth, the USB): store_handle() takes a request, gives the answer.
//
// The files: p/<id>.owp — an installed package, whole; cur — the id of the shown face; up/data, up/meta — what is being
// received. An upload goes on from where it broke, over a restart too. At the end: its sum (SHA-256) by what the flash
// holds, its table, manifest and pictures, a trial run of its script; only then it takes its place, by one rename: till
// then the version before it is untouched. A removed one's file is erased.
// Plain files and no hardware here: tools/host runs it on the Mac. One task calls it (faces.h).
#pragma once
#include <Arduino.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include "pack.h"
#include "sha256.h"
#ifndef FIRMWARE
#define FIRMWARE "?"
#endif

#define FRAME_MAX 253      // a request or an answer: a Bluetooth packet of MTU 256
#define WINDOW 8           // DATA frames that may be on their way unanswered
#define PROTO_V 1
#define FACES_MAX 16
#define SYNC_BYTES 32768   // a break loses this much at most of what was answered for

enum Op : uint8_t { OP_HELLO = 1, OP_LIST, OP_BEGIN, OP_DATA, OP_FINISH, OP_ABORT, OP_REMOVE, OP_USE, OP_FORMAT };
enum Status : uint8_t {
  ST_OK, ST_BAD_REQUEST, ST_BAD_OP, ST_NO_STORE, ST_NO_SPACE, ST_TOO_BIG, ST_NO_UPLOAD, ST_BAD_OFFSET, ST_INCOMPLETE,
  ST_BAD_SUM, ST_BAD_PACKAGE, ST_NOT_FOUND, ST_IO, ST_FULL
};

struct FaceInfo {
  char id[ID_MAX + 1], name[NAME_MAX_ + 1];
  uint32_t version, size;
  char err[80];            // why it does not run ("": it does, or was not tried)
};
static FaceInfo faces[FACES_MAX];  // what the watch has, by id; changed only under faces_lock()
static int faces_n;
static char face_cur[ID_MAX + 1];  // the shown one ("": none)
static volatile uint32_t faces_rev;  // changes with any of the three
static bool store_ok, store_needs_format, store_safe;  // (safe: the watch kept crashing, no face is started by itself)
static char store_dir[96] = "/fs";

// What the caller gives (faces.h; tools/host)
static void faces_lock();
static void faces_unlock();
static bool face_try(uint8_t *blob, size_t n, const char *who, char *err, size_t cap);  // takes blob; run once, not shown yet
static void face_take(bool show);   // the tried one: shown from now on, or dropped
static void face_unload();          // none is shown
static void store_room(uint32_t &total, uint32_t &free_);
static bool store_format();
static void *store_mem(size_t n);
static void store_mem_free(void *p);

static struct {
  bool on;
  FILE *f;
  char id[ID_MAX + 1];
  uint32_t size, got, synced, ms;
  uint8_t sha[32];
} up;
static uint8_t up_done[32];         // the last installed: FINISH asked again after its answer was lost
static bool up_done_set;

static const char *path(const char *a, const char *id = nullptr) {  // (one at a time but for rename)
  static char s[2][160];
  static int k;
  k ^= 1;
  if (id) snprintf(s[k], sizeof s[k], "%s/%s/%s.owp", store_dir, a, id);
  else snprintf(s[k], sizeof s[k], "%s/%s", store_dir, a);
  return s[k];
}
static bool file_put(const char *name, const void *p, size_t n) {  // whole or not at all
  char tmp[32];
  snprintf(tmp, sizeof tmp, "%s.new", name);
  FILE *f = fopen(path(tmp), "wb");
  if (!f) return false;
  bool ok = fwrite(p, 1, n, f) == n;
  ok = fclose(f) == 0 && ok;
  return ok && rename(path(tmp), path(name)) == 0;
}
static size_t file_get(const char *full, void *p, size_t cap, size_t *size = nullptr) {
  FILE *f = fopen(full, "rb");
  if (!f) return 0;
  const size_t n = fread(p, 1, cap, f);
  if (size) fseek(f, 0, SEEK_END), *size = ftell(f);
  fclose(f);
  return n;
}
static uint8_t *file_blob(const char *full, size_t &n) {  // the whole file; nullptr: no such, too big, no memory
  struct stat st;
  if (stat(full, &st) != 0 || st.st_size <= 0 || st.st_size > PACK_MAX) return nullptr;
  n = st.st_size;
  uint8_t *b = (uint8_t *)store_mem(n);
  if (b && file_get(full, b, n) != n) store_mem_free(b), b = nullptr;
  return b;
}

// ---------- The list ----------
static int face_find(const char *id) {
  for (int i = 0; i < faces_n; i++)
    if (!strcmp(faces[i].id, id)) return i;
  return -1;
}
static void face_put(const Manifest &m, uint32_t size) {  // new, or another version of what is there
  faces_lock();
  int i = face_find(m.id);
  if (i < 0) {
    for (i = faces_n++; i > 0 && strcmp(faces[i - 1].id, m.id) > 0; i--) faces[i] = faces[i - 1];
  }
  FaceInfo &f = faces[i];
  memset(&f, 0, sizeof f);
  strcpy(f.id, m.id), strcpy(f.name, m.name), f.version = m.version, f.size = size;
  faces_rev = faces_rev + 1;
  faces_unlock();
}
static void face_err(const char *id, const char *err) {
  faces_lock();
  const int i = face_find(id);
  if (i >= 0) snprintf(faces[i].err, sizeof faces[i].err, "%s", err), faces_rev = faces_rev + 1;
  faces_unlock();
}
static void cur_set(const char *id, bool keep = true) {
  faces_lock();
  snprintf(face_cur, sizeof face_cur, "%s", id), faces_rev = faces_rev + 1;
  faces_unlock();
  if (keep && !file_put("cur", id, strlen(id))) Serial.println("store: the choice is not kept");
}
static bool face_show(const char *id, char *err, size_t cap) {  // started, shown, kept as the choice
  size_t n;
  uint8_t *b = file_blob(path("p", id), n);
  if (!b) return snprintf(err, cap, "cannot be read"), face_err(id, err), false;
  if (!face_try(b, n, id, err, cap)) return face_err(id, err), Serial.printf("face: %s: %s\n", id, err), false;
  face_take(true), face_err(id, "");
  if (strcmp(face_cur, id)) cur_set(id);
  return true;
}
static void face_any() {  // the shown one is gone: the first that runs
  char err[80];
  for (int i = 0; i < faces_n; i++)
    if (face_show(faces[i].id, err, sizeof err)) return;
  face_unload(), cur_set("");
}

// ---------- The start ----------
static void up_close(bool forget) {
  if (up.f) fclose(up.f);
  up.f = nullptr, up.on = false;
  if (forget) remove(path("up/data")), remove(path("up/meta"));
}
#define UP_META (32 + 4 + ID_MAX + 1)
static void up_resume() {  // what was being received when the watch went off
  uint8_t m[UP_META];
  struct stat st;
  if (file_get(path("up/meta"), m, sizeof m) != sizeof m || stat(path("up/data"), &st) != 0) return up_close(true);
  m[UP_META - 1] = 0;
  memcpy(up.sha, m, 32), up.size = get32(m + 32), strcpy(up.id, (char *)m + 36);
  if (!id_ok(up.id, strlen(up.id)) || !up.size || up.size > PACK_MAX || st.st_size > up.size) return up_close(true);
  up.on = true, up.f = nullptr, up.got = up.synced = st.st_size, up.ms = millis();
}
// The files are there: the list, the shown face. crashed: what the watch was running when it crashed ("": nothing)
static void store_start(const char *crashed) {
  mkdir(path("p"), 0777), mkdir(path("up"), 0777);
  uint8_t *head = (uint8_t *)store_mem(PACK_HEAD);
  DIR *d = head ? opendir(path("p")) : nullptr;
  for (dirent *e; d && (e = readdir(d));) {
    const char *dot = strrchr(e->d_name, '.');
    if (e->d_name[0] == '.' || !dot || strcmp(dot, ".owp") || !id_ok(e->d_name, dot - e->d_name)) continue;
    if (faces_n >= FACES_MAX) break;
    char id[ID_MAX + 1] = {};
    memcpy(id, e->d_name, dot - e->d_name);
    size_t size = 0;
    const size_t n = file_get(path("p", id), head, PACK_HEAD, &size);
    Pack k;
    Manifest m;
    const char *err = pack_head(head, n, size, k, m);
    if (!err && strcmp(m.id, id)) err = "bad id";
    if (err) memset(&m, 0, sizeof m), strcpy(m.id, id), snprintf(m.name, sizeof m.name, "%s", id);
    face_put(m, size);
    if (err) face_err(id, err);
  }
  if (d) closedir(d);
  store_mem_free(head);
  up_resume();
  store_ok = true;
  char cur[ID_MAX + 1] = {}, err[80];
  const size_t n = file_get(path("cur"), cur, ID_MAX);
  if (*crashed && !strcmp(crashed, "install")) up_close(true);
  if (*crashed && face_find(crashed) >= 0) face_err(crashed, "crashed the watch");
  if (id_ok(cur, n) && face_find(cur) >= 0) {  // (one that does not run: the plain time, the choice stays)
    cur_set(cur, false);
    if (!store_safe && strcmp(crashed, cur)) face_show(cur, err, sizeof err);
  } else if (!store_safe && !*crashed && faces_n) face_any();
  Serial.printf("store: %d faces, now %s%s\n", faces_n, *face_cur ? face_cur : "none", store_safe ? " (not started: the watch kept crashing)" : "");
}

// ---------- The protocol ----------
// An answer: [op | 0x80] [seq] [status] ...
struct Answer {
  uint8_t *b;
  size_t n;
  void u8(uint8_t v) { if (n < FRAME_MAX) b[n++] = v; }
  void u16(uint16_t v) { u8(v), u8(v >> 8); }
  void u32(uint32_t v) { u16(v), u16(v >> 16); }
  void str(const char *s) {  // [length] bytes
    const size_t len = min(strlen(s), (size_t)(FRAME_MAX - min((size_t)FRAME_MAX, n + 1)));
    u8(len);
    for (size_t i = 0; i < len; i++) u8(s[i]);
  }
  void fail(Status s, const char *why) { b[2] = s, n = 3, str(why); }
};
static void do_hello(Answer &a) {
  uint32_t total = 0, free_ = 0;
  if (store_ok) store_room(total, free_);
  a.u8(PROTO_V), a.u8(ENGINE_V), a.u8(store_ok | store_needs_format << 1 | store_safe << 2);
  a.u16(FRAME_MAX), a.u8(WINDOW), a.u32(total), a.u32(free_), a.u32(PACK_MAX), a.u8(faces_n), a.u8(FACES_MAX), a.str(FIRMWARE);
}
static void do_list(Answer &a, const uint8_t *p, size_t n) {
  if (n != 1) return a.fail(ST_BAD_REQUEST, "");
  if (p[0] >= faces_n) return a.fail(ST_NOT_FOUND, "");
  const FaceInfo &f = faces[p[0]];
  a.u8(faces_n), a.u8(faces_rev), a.u8(!strcmp(f.id, face_cur) | (*f.err ? 2 : 0)), a.u32(f.version), a.u32(f.size);
  a.str(f.id), a.str(f.name), a.str(f.err);
}
static bool up_open() {
  if (!up.f) up.f = fopen(path("up/data"), up.got ? "ab" : "wb");
  return up.f;
}
static void do_begin(Answer &a, const uint8_t *p, size_t n) {  // kind (0: a face), size, sha-256, id
  if (n < 38 || p[0] != 0 || p[37] != n - 38 || !id_ok((const char *)p + 38, n - 38)) return a.fail(ST_BAD_REQUEST, "");
  const uint32_t size = get32(p + 1);
  char id[ID_MAX + 1] = {};
  memcpy(id, p + 38, n - 38);
  if (up.on && up.size == size && !memcmp(up.sha, p + 5, 32) && !strcmp(up.id, id)) return a.u32(up.got);  // (goes on)
  if (!size || size > PACK_MAX) return a.fail(ST_TOO_BIG, "");
  if (face_find(id) < 0 && faces_n >= FACES_MAX) return a.fail(ST_FULL, "");
  up_close(true);
  uint32_t total, free_;
  store_room(total, free_);
  if (free_ < size + 65536) return a.fail(ST_NO_SPACE, "");
  uint8_t m[UP_META] = {};
  memcpy(m, p + 5, 32), put32(m + 32, size), strcpy((char *)m + 36, id);
  memcpy(up.sha, p + 5, 32), up.size = size, up.got = up.synced = 0, strcpy(up.id, id), up.ms = millis();
  if (!file_put("up/meta", m, sizeof m) || !up_open()) return up_close(true), a.fail(ST_IO, "");
  up.on = true;
  Serial.printf("store: receiving %s, %lu bytes\n", id, (unsigned long)size);
  a.u32(0);
}
static void do_data(Answer &a, const uint8_t *p, size_t n) {  // offset, bytes; the answer: the next offset it waits for
  if (n < 5) return a.fail(ST_BAD_REQUEST, "");
  if (!up.on) return a.fail(ST_NO_UPLOAD, "");
  const uint32_t at = get32(p);
  p += 4, n -= 4, up.ms = millis();
  if (at > up.got || at + n > up.size) a.b[2] = ST_BAD_OFFSET;
  else if (at == up.got) {  // (less: sent again, its answer was lost)
    if (!up_open() || fwrite(p, 1, n, up.f) != n) return up_close(true), a.fail(ST_IO, "");
    up.got += n;
    if (up.got - up.synced >= SYNC_BYTES) {
      if (fflush(up.f) || fsync(fileno(up.f))) return up_close(true), a.fail(ST_IO, "");
      up.synced = up.got;
    }
  }
  a.u32(up.got);
}
static void do_finish(Answer &a) {
  if (!up.on) return up_done_set ? a.u32(0) : a.fail(ST_NO_UPLOAD, "");
  if (up.got != up.size) return a.b[2] = ST_INCOMPLETE, a.u32(up.got);
  const int closed = up.f ? fclose(up.f) : 0;
  up.f = nullptr;
  size_t n = 0;
  uint8_t *b = closed ? nullptr : file_blob(path("up/data"), n);
  if (!b) return up_close(true), a.fail(ST_IO, "");
  uint8_t sha[32];
  sha256(b, n, sha);
  if (n != up.size || memcmp(sha, up.sha, 32)) return store_mem_free(b), up_close(true), a.fail(ST_BAD_SUM, "");
  Pack k;
  Manifest m;
  if (face_find(up.id) < 0 && faces_n >= FACES_MAX) return store_mem_free(b), a.fail(ST_FULL, "");
  const char *bad = pack_head(b, n, n, k, m);
  if (!bad && strcmp(m.id, up.id)) bad = "another id";
  if (bad) return store_mem_free(b), up_close(true), a.fail(ST_BAD_PACKAGE, bad);
  char err[80];
  if (!face_try(b, n, "install", err, sizeof err)) return up_close(true), a.fail(ST_BAD_PACKAGE, err);
  if (rename(path("up/data"), path("p", up.id)) != 0) return face_take(false), up_close(true), a.fail(ST_IO, "");
  face_put(m, n), face_take(true), cur_set(m.id);
  Serial.printf("store: %s %lu installed, %lu bytes\n", m.id, (unsigned long)m.version, (unsigned long)n);
  memcpy(up_done, up.sha, 32), up_done_set = true, up_close(true);
  a.u32(0);
}
static bool arg_id(const uint8_t *p, size_t n, char *id) {  // [length] bytes: one of the installed
  if (n < 2 || p[0] != n - 1 || !id_ok((const char *)p + 1, n - 1)) return false;
  memcpy(id, p + 1, n - 1), id[n - 1] = 0;
  return true;
}
static void do_remove(Answer &a, const uint8_t *p, size_t n) {
  char id[ID_MAX + 1];
  if (!arg_id(p, n, id)) return a.fail(ST_BAD_REQUEST, "");
  const int i = face_find(id);
  if (i < 0) return a.fail(ST_NOT_FOUND, "");
  if (remove(path("p", id)) != 0) return a.fail(ST_IO, "");
  faces_lock();
  faces_n--;
  for (int j = i; j < faces_n; j++) faces[j] = faces[j + 1];
  faces_rev = faces_rev + 1;
  faces_unlock();
  if (!strcmp(face_cur, id)) face_any();
  Serial.printf("store: %s removed, now %s\n", id, *face_cur ? face_cur : "none");
}
static void do_use(Answer &a, const uint8_t *p, size_t n) {
  char id[ID_MAX + 1], err[80];
  if (!arg_id(p, n, id)) return a.fail(ST_BAD_REQUEST, "");
  if (face_find(id) < 0) return a.fail(ST_NOT_FOUND, "");
  if (!face_show(id, err, sizeof err)) a.fail(ST_BAD_PACKAGE, err);
}
static size_t store_handle(const uint8_t *q, size_t n, uint8_t *out) {  // out: FRAME_MAX; its length
  if (n < 2 || n > FRAME_MAX) return 0;
  Answer a = {out, 0};
  a.u8(q[0] | 0x80), a.u8(q[1]), a.u8(ST_OK);
  const uint8_t op = q[0];
  q += 2, n -= 2;
  if (op == OP_HELLO) do_hello(a);
  else if (op == OP_FORMAT) {  // only when there is nothing of ours to lose; "ERASE": not by a stray byte
    if (!store_needs_format || n != 5 || memcmp(q, "ERASE", 5)) a.fail(ST_BAD_REQUEST, "");
    else if (!store_format()) a.fail(ST_IO, "");
  } else if (op < OP_HELLO || op > OP_FORMAT) a.fail(ST_BAD_OP, "");
  else if (!store_ok) a.fail(ST_NO_STORE, store_needs_format ? "not formatted" : "");
  else switch (op) {
    case OP_LIST: do_list(a, q, n); break;
    case OP_BEGIN: do_begin(a, q, n); break;
    case OP_DATA: do_data(a, q, n); break;
    case OP_FINISH: do_finish(a); break;
    case OP_ABORT: up_close(true); break;
    case OP_REMOVE: do_remove(a, q, n); break;
    case OP_USE: do_use(a, q, n); break;
  }
  return a.n;
}

// ---------- A frame as a line, for the USB (the log goes there too): '@', base64 of [frame, CRC-16], a new line ----------
static uint16_t crc16(const uint8_t *p, size_t n) {  // CCITT, from 0xFFFF
  uint16_t c = 0xFFFF;
  while (n--) {
    c ^= *p++ << 8;
    for (int i = 0; i < 8; i++) c = c & 0x8000 ? c << 1 ^ 0x1021 : c << 1;
  }
  return c;
}
#define LINE_MAX_ 352  // ('@' + base64 of 255 bytes + the new line)
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static size_t line_make(const uint8_t *f, size_t n, char *out) {
  uint8_t b[FRAME_MAX + 5] = {};
  memcpy(b, f, n);
  const uint16_t c = crc16(f, n);
  b[n] = c, b[n + 1] = c >> 8, n += 2;
  size_t k = 0;
  out[k++] = '@';
  for (size_t i = 0; i < n; i += 3) {
    const uint32_t v = b[i] << 16 | b[i + 1] << 8 | b[i + 2];
    out[k++] = B64[v >> 18], out[k++] = B64[v >> 12 & 63];
    out[k++] = i + 1 < n ? B64[v >> 6 & 63] : '=', out[k++] = i + 2 < n ? B64[v & 63] : '=';
  }
  out[k++] = '\n';
  return k;
}
static size_t line_read(const char *s, size_t n, uint8_t *out) {  // what is between '@' and the new line; 0: spoiled
  uint32_t v = 0;
  int bits = 0;
  size_t k = 0;
  for (size_t i = 0; i < n && s[i] != '='; i++) {
    const char *at = s[i] ? strchr(B64, s[i]) : nullptr;
    if (!at) return 0;
    v = v << 6 | (at - B64), bits += 6;
    if (bits < 8) continue;
    if (k >= FRAME_MAX + 2) return 0;
    out[k++] = v >> (bits -= 8);
  }
  if (k < 4) return 0;
  k -= 2;
  return crc16(out, k) == (out[k] | out[k + 1] << 8) ? k : 0;
}
