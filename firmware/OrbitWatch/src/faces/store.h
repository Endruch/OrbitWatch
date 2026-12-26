#pragma once
#include <Arduino.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include "pack.h"
#include "sha256.h"
#include "style.h"
#ifndef FIRMWARE
#define FIRMWARE "?"
#endif

#define FRAME_MAX 253
#define WINDOW 8
#define PROTO_V 1
#define FACES_MAX 16
#define PROGS_MAX 16
#define THEMES_MAX 16
#define SYNC_BYTES 32768

enum Op : uint8_t { OP_HELLO = 1, OP_LIST, OP_BEGIN, OP_DATA, OP_FINISH, OP_ABORT, OP_REMOVE, OP_USE, OP_FORMAT, OP_STYLE = 0x40, OP_STYLE_GET };
enum Status : uint8_t {
  ST_OK, ST_BAD_REQUEST, ST_BAD_OP, ST_NO_STORE, ST_NO_SPACE, ST_TOO_BIG, ST_NO_UPLOAD, ST_BAD_OFFSET, ST_INCOMPLETE,
  ST_BAD_SUM, ST_BAD_PACKAGE, ST_NOT_FOUND, ST_IO, ST_FULL
};

struct FaceInfo {
  char id[ID_MAX + 1], name[NAME_MAX_ + 1];
  uint32_t version, size;
  char err[80];
};
static FaceInfo faces[FACES_MAX];
static int faces_n;
static FaceInfo progs[PROGS_MAX];
static int progs_n;
static FaceInfo themes[THEMES_MAX];
static int themes_n;
static char face_cur[ID_MAX + 1];
static volatile uint32_t faces_rev, progs_rev, themes_rev;
struct Shelf { FaceInfo *v; int *n; int max; volatile uint32_t *rev; };
static const Shelf SHELF[KINDS] = {{faces, &faces_n, FACES_MAX, &faces_rev}, {progs, &progs_n, PROGS_MAX, &progs_rev}, {themes, &themes_n, THEMES_MAX, &themes_rev}};
static bool store_ok, store_needs_format, store_safe;
static char store_dir[96] = "/fs";

static void faces_lock();
static void faces_unlock();
struct AppData;
static bool face_try(uint8_t *blob, size_t n, const char *who, char *err, size_t cap, AppData *data = nullptr, Style *style = nullptr);
static bool app_loaded(const char *id);
static AppData *app_data(const char *id);
static bool app_open(const char *id, char *err, size_t cap);
static void app_unload();
static void app_flush();
static void lang_load();
static const char *theme_id();
static void theme_wear(const char *id, const ThemeColors *c);
static void app_call(const char *id);
static void face_take(bool show);
static void face_unload();
static void theme_unload();
static void store_room(uint32_t &total, uint32_t &free_);
static bool store_format();
static void *store_mem(size_t n);
static void store_mem_free(void *p);

static struct {
  bool on;
  uint8_t kind;
  FILE *f;
  char id[ID_MAX + 1];
  uint32_t size, got, synced, ms;
  uint8_t sha[32];
} up;
static uint8_t up_done[32];
static bool up_done_set;

static const char *path(const char *a, const char *id = nullptr) {
  static char s[2][160];
  static int k;
  k ^= 1;
  if (id) snprintf(s[k], sizeof s[k], "%s/%s/%s.owp", store_dir, a, id);
  else snprintf(s[k], sizeof s[k], "%s/%s", store_dir, a);
  return s[k];
}
static bool file_put(const char *name, const void *p, size_t n) {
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
static uint8_t *file_blob(const char *full, size_t &n) {
  struct stat st;
  if (stat(full, &st) != 0 || st.st_size <= 0 || st.st_size > PACK_MAX) return nullptr;
  n = st.st_size;
  uint8_t *b = (uint8_t *)store_mem(n);
  if (b && file_get(full, b, n) != n) store_mem_free(b), b = nullptr;
  return b;
}

static const char *style_name(const char *id) {
  static char s[ID_MAX + 3];
  snprintf(s, sizeof s, "s/%s", id);
  return s;
}
static Style *style_get(const char *id) {
  uint8_t b[STYLE_MAX];
  size_t size = 0;
  const size_t n = file_get(path(style_name(id)), b, sizeof b, &size);
  if (!n || size != n) return nullptr;
  Style *s = (Style *)store_mem(sizeof(Style));
  if (s && !style_read(b, n, *s)) store_mem_free(s), s = nullptr;
  return s;
}

static int info_find(const FaceInfo *v, int n, const char *id) {
  for (int i = 0; i < n; i++)
    if (!strcmp(v[i].id, id)) return i;
  return -1;
}
static int face_find(const char *id) { return info_find(faces, faces_n, id); }
static int prog_find(const char *id) { return info_find(progs, progs_n, id); }
static int item_kind(const char *id, int *at = nullptr) {
  for (int k = 0; k < KINDS; k++) {
    const int i = info_find(SHELF[k].v, *SHELF[k].n, id);
    if (i < 0) continue;
    if (at) *at = i;
    return k;
  }
  return -1;
}
static void rev_up(int kind) { *SHELF[kind].rev = *SHELF[kind].rev + 1; }
static void info_drop(int kind, int i) {
  FaceInfo *v = SHELF[kind].v;
  int &n = *SHELF[kind].n;
  faces_lock();
  for (n--; i < n; i++) v[i] = v[i + 1];
  rev_up(kind);
  faces_unlock();
}
static void face_put(const Manifest &m, uint32_t size) {
  FaceInfo *v = SHELF[m.kind].v;
  int &n = *SHELF[m.kind].n;
  faces_lock();
  int i = info_find(v, n, m.id);
  if (i < 0) {
    for (i = n++; i > 0 && strcmp(v[i - 1].id, m.id) > 0; i--) v[i] = v[i - 1];
  }
  FaceInfo &f = v[i];
  memset(&f, 0, sizeof f);
  strcpy(f.id, m.id), strcpy(f.name, m.name), f.version = m.version, f.size = size;
  rev_up(m.kind);
  faces_unlock();
}
static void face_err(const char *id, const char *err) {
  faces_lock();
  int i;
  const int k = item_kind(id, &i);
  if (k >= 0) snprintf(SHELF[k].v[i].err, sizeof faces[0].err, "%s", err), rev_up(k);
  faces_unlock();
}
static void cur_set(const char *id, bool keep = true) {
  faces_lock();
  snprintf(face_cur, sizeof face_cur, "%s", id), faces_rev = faces_rev + 1;
  faces_unlock();
  if (keep && !file_put("cur", id, strlen(id))) Serial.println("store: the choice is not kept");
}
static bool face_show(const char *id, char *err, size_t cap) {
  size_t n;
  uint8_t *b = file_blob(path("p", id), n);
  if (!b) return snprintf(err, cap, "cannot be read"), face_err(id, err), false;
  if (!face_try(b, n, id, err, cap, nullptr, style_get(id))) return face_err(id, err), Serial.printf("face: %s: %s\n", id, err), false;
  face_take(true), face_err(id, "");
  if (strcmp(face_cur, id)) cur_set(id);
  return true;
}
static const char *theme_open(const uint8_t *b, size_t n, Manifest &m, ThemeColors &c) {
  Pack k;
  if (const char *e = pack_head(b, n, n, k, m)) return e;
  if (m.kind != K_THEME) return "not a theme";
  if (m.engine > ENGINE_V) return "needs a newer firmware";
  return theme_read(b, k, c);
}
static bool theme_scripted;
static bool theme_try(uint8_t *b, size_t n, const char *who, char *err, size_t cap) {
  Pack k;
  Manifest m;
  pack_head(b, n, n, k, m);
  if ((theme_scripted = pack_find(k, "main.lua"))) return face_try(b, n, who, err, cap);
  return store_mem_free(b), true;
}
static void theme_take() { theme_scripted ? face_take(true) : theme_unload(); }
static bool theme_show(const char *id, char *err, size_t cap) {
  size_t n;
  uint8_t *b = file_blob(path("p", id), n);
  Manifest m;
  ThemeColors c;
  const char *bad = b ? theme_open(b, n, m, c) : "cannot be read";
  if (bad) snprintf(err, cap, "%s", bad), store_mem_free(b);
  const bool ok = !bad && theme_try(b, n, id, err, cap);
  face_err(id, ok ? "" : err);
  if (!ok) return Serial.printf("theme: %s: %s\n", id, err), false;
  theme_take();
  return theme_wear(id, &c), rev_up(K_THEME), true;
}
static void face_any() {
  char err[80];
  for (int i = 0; i < faces_n; i++)
    if (face_show(faces[i].id, err, sizeof err)) return;
  face_unload(), cur_set("");
}

static void up_close(bool forget) {
  if (up.f) fclose(up.f);
  up.f = nullptr, up.on = false;
  if (forget) remove(path("up/data")), remove(path("up/meta"));
}
#define UP_META (32 + 4 + 1 + ID_MAX + 1)
static void up_resume() {
  uint8_t m[UP_META];
  struct stat st;
  if (file_get(path("up/meta"), m, sizeof m) != sizeof m || stat(path("up/data"), &st) != 0) return up_close(true);
  m[UP_META - 1] = 0;
  memcpy(up.sha, m, 32), up.size = get32(m + 32), up.kind = m[36], strcpy(up.id, (char *)m + 37);
  if (up.kind >= KINDS || !id_ok(up.id, strlen(up.id)) || !up.size || up.size > PACK_MAX || st.st_size > up.size) return up_close(true);
  up.on = true, up.f = nullptr, up.got = up.synced = st.st_size, up.ms = millis();
}
static void store_start(const char *crashed) {
  mkdir(path("p"), 0777), mkdir(path("up"), 0777), mkdir(path("d"), 0777), mkdir(path("s"), 0777);
  uint8_t *head = (uint8_t *)store_mem(PACK_HEAD);
  DIR *d = head ? opendir(path("p")) : nullptr;
  for (dirent *e; d && (e = readdir(d));) {
    const char *dot = strrchr(e->d_name, '.');
    if (e->d_name[0] == '.' || !dot || strcmp(dot, ".owp") || !id_ok(e->d_name, dot - e->d_name)) continue;
    char id[ID_MAX + 1] = {};
    memcpy(id, e->d_name, dot - e->d_name);
    size_t size = 0;
    const size_t n = file_get(path("p", id), head, PACK_HEAD, &size);
    Pack k;
    Manifest m;
    const char *err = pack_head(head, n, size, k, m);
    if (!err && strcmp(m.id, id)) err = "bad id";
    if (err) memset(&m, 0, sizeof m), strcpy(m.id, id), snprintf(m.name, sizeof m.name, "%s", id);
    if (*SHELF[m.kind].n >= SHELF[m.kind].max) continue;
    face_put(m, size);
    if (err) face_err(id, err);
  }
  if (d) closedir(d);
  store_mem_free(head);
  up_resume(), lang_load();
  if (*theme_id() && info_find(themes, themes_n, theme_id()) < 0) theme_wear("", nullptr);
  char why[80], worn[ID_MAX + 1];
  strcpy(worn, theme_id());
  if (*worn && !store_safe && strcmp(crashed, worn)) theme_show(worn, why, sizeof why);
  store_ok = true;
  char cur[ID_MAX + 1] = {}, err[80];
  const size_t n = file_get(path("cur"), cur, ID_MAX);
  if (*crashed && !strcmp(crashed, "install")) up_close(true);
  if (*crashed) face_err(crashed, "crashed the watch");
  if (id_ok(cur, n) && face_find(cur) >= 0) {
    cur_set(cur, false);
    if (!store_safe && strcmp(crashed, cur)) face_show(cur, err, sizeof err);
  } else if (!store_safe && !*crashed && faces_n) face_any();
  Serial.printf("store: %d themes, %d apps, %d faces, now %s%s\n", themes_n, progs_n, faces_n, *face_cur ? face_cur : "none", store_safe ? " (not started: the watch kept crashing)" : "");
}

struct Answer {
  uint8_t *b;
  size_t n;
  void u8(uint8_t v) { if (n < FRAME_MAX) b[n++] = v; }
  void u16(uint16_t v) { u8(v), u8(v >> 8); }
  void u32(uint32_t v) { u16(v), u16(v >> 16); }
  void str(const char *s) {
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
  a.u8(progs_n), a.u8(PROGS_MAX), a.u8(themes_n), a.u8(THEMES_MAX);
}
static void do_list(Answer &a, const uint8_t *p, size_t n) {
  if (n != 1) return a.fail(ST_BAD_REQUEST, "");
  int k = K_FACE, i = p[0];
  while (k < KINDS && i >= *SHELF[k].n) i -= *SHELF[k++].n;
  if (k == KINDS) return a.fail(ST_NOT_FOUND, "");
  const FaceInfo &f = SHELF[k].v[i];
  const bool shown = k != K_APP && !strcmp(f.id, k == K_FACE ? face_cur : theme_id());
  a.u8(faces_n + progs_n + themes_n), a.u8(faces_rev + progs_rev + themes_rev);
  a.u8(shown | (*f.err ? 2 : 0) | (k == K_APP ? 4 : k == K_THEME ? 8 : 0)), a.u32(f.version), a.u32(f.size);
  a.str(f.id), a.str(f.name), a.str(f.err);
}
static bool up_open() {
  if (!up.f) up.f = fopen(path("up/data"), up.got ? "ab" : "wb");
  return up.f;
}
static bool up_fits(int kind, const char *id) {
  return info_find(SHELF[kind].v, *SHELF[kind].n, id) >= 0 || *SHELF[kind].n < SHELF[kind].max;
}
static void do_begin(Answer &a, const uint8_t *p, size_t n) {
  if (n < 38 || p[0] >= KINDS || p[37] != n - 38 || !id_ok((const char *)p + 38, n - 38)) return a.fail(ST_BAD_REQUEST, "");
  const uint32_t size = get32(p + 1);
  char id[ID_MAX + 1] = {};
  memcpy(id, p + 38, n - 38);
  const uint8_t kind = p[0];
  if (up.on && up.kind == kind && up.size == size && !memcmp(up.sha, p + 5, 32) && !strcmp(up.id, id)) return a.u32(up.got);
  if (!size || size > PACK_MAX) return a.fail(ST_TOO_BIG, "");
  const int other = item_kind(id);
  if (other >= 0 && other != kind) return a.fail(ST_BAD_PACKAGE, other == K_FACE ? "a face has this id" : other == K_APP ? "an app has this id" : "a theme has this id");
  if (!up_fits(kind, id)) return a.fail(ST_FULL, "");
  up_close(true);
  uint32_t total, free_;
  store_room(total, free_);
  if (free_ < size + 65536) return a.fail(ST_NO_SPACE, "");
  uint8_t m[UP_META] = {};
  memcpy(m, p + 5, 32), put32(m + 32, size), m[36] = kind, strcpy((char *)m + 37, id);
  memcpy(up.sha, p + 5, 32), up.kind = kind, up.size = size, up.got = up.synced = 0, strcpy(up.id, id), up.ms = millis();
  if (!file_put("up/meta", m, sizeof m) || !up_open()) return up_close(true), a.fail(ST_IO, "");
  up.on = true;
  Serial.printf("store: receiving %s, %lu bytes\n", id, (unsigned long)size);
  a.u32(0);
}
static void do_data(Answer &a, const uint8_t *p, size_t n) {
  if (n < 5) return a.fail(ST_BAD_REQUEST, "");
  if (!up.on) return a.fail(ST_NO_UPLOAD, "");
  const uint32_t at = get32(p);
  p += 4, n -= 4, up.ms = millis();
  if (at > up.got || at + n > up.size) a.b[2] = ST_BAD_OFFSET;
  else if (at == up.got) {
    if (!up_open() || fwrite(p, 1, n, up.f) != n) return up_close(true), a.fail(ST_IO, "");
    up.got += n;
    if (up.got - up.synced >= SYNC_BYTES) {
      if (fflush(up.f) || fsync(fileno(up.f))) return up_close(true), a.fail(ST_IO, "");
      up.synced = up.got;
    }
  }
  a.u32(up.got);
}
#define OWN_FACE "up/face"
static bool own_face(const uint8_t *p, size_t n, Manifest &m, char *err, size_t cap) {
  Pack k;
  const char *bad = pack_head(p, n, n, k, m);
  if (!bad && m.kind != K_FACE) bad = "its face is not a face";
  if (!bad && item_kind(m.id) > K_FACE) bad = "its face has a taken id";
  if (!bad && !up_fits(K_FACE, m.id)) bad = "no place for its face";
  uint8_t *b = bad ? nullptr : (uint8_t *)store_mem(n);
  if (!bad && (!b || !file_put(OWN_FACE, p, n))) bad = "its face is not kept";
  if (bad) return store_mem_free(b), snprintf(err, cap, "%s", bad), false;
  memcpy(b, p, n);
  if (!face_try(b, n, "install", err, cap, nullptr, style_get(m.id))) return remove(path(OWN_FACE)), false;
  return face_take(false), true;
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
  if (!up_fits(up.kind, up.id)) return store_mem_free(b), a.fail(ST_FULL, "");
  const char *bad = pack_head(b, n, n, k, m);
  if (!bad && strcmp(m.id, up.id)) bad = "another id";
  if (!bad && m.kind != up.kind) bad = "another type";
  ThemeColors colors;
  if (!bad && m.kind == K_THEME) bad = theme_open(b, n, m, colors);
  if (bad) return store_mem_free(b), up_close(true), a.fail(ST_BAD_PACKAGE, bad);
  char err[80];
  if (m.app) app_flush();
  Manifest fm = {};
  const PackFile *const own = m.kind == K_THEME ? pack_find(k, "face.owp") : nullptr;
  const size_t own_n = own ? own->size : 0;
  if (own && !own_face(b + own->at, own_n, fm, err, sizeof err)) return store_mem_free(b), up_close(true), a.fail(ST_BAD_PACKAGE, err);
  if (m.kind == K_THEME) {
    if (!theme_try(b, n, "install", err, sizeof err)) return remove(path(OWN_FACE)), up_close(true), a.fail(ST_BAD_PACKAGE, err);
  } else if (!face_try(b, n, "install", err, sizeof err, m.app ? app_data(m.id) : nullptr, m.app ? nullptr : style_get(m.id))) return up_close(true), a.fail(ST_BAD_PACKAGE, err);
  if (rename(path("up/data"), path("p", up.id)) != 0) {
    if (m.kind != K_THEME || theme_scripted) face_take(false);
    return up_close(true), a.fail(ST_IO, "");
  }
  face_put(m, n);
  if (m.kind == K_THEME) {
    theme_take(), theme_wear(m.id, &colors);
    if (own_n && rename(path(OWN_FACE), path("p", fm.id)) == 0) face_put(fm, own_n), face_show(fm.id, err, sizeof err);
  }
  else if (m.app) face_take(app_loaded(m.id));
  else face_take(true), cur_set(m.id);
  Serial.printf("store: %s %lu installed, %lu bytes\n", m.id, (unsigned long)m.version, (unsigned long)n);
  memcpy(up_done, up.sha, 32), up_done_set = true, up_close(true);
  a.u32(0);
}
static const char *data_name(const char *id) {
  static char s[ID_MAX + 3];
  snprintf(s, sizeof s, "d/%s", id);
  return s;
}
static bool arg_id(const uint8_t *p, size_t n, char *id) {
  if (n < 2 || p[0] != n - 1 || !id_ok((const char *)p + 1, n - 1)) return false;
  memcpy(id, p + 1, n - 1), id[n - 1] = 0;
  return true;
}
static void do_remove(Answer &a, const uint8_t *p, size_t n) {
  char id[ID_MAX + 1];
  if (!arg_id(p, n, id)) return a.fail(ST_BAD_REQUEST, "");
  int i;
  const int k = item_kind(id, &i);
  if (k < 0) return a.fail(ST_NOT_FOUND, "");
  if (remove(path("p", id)) != 0) return a.fail(ST_IO, "");
  info_drop(k, i);
  if (k != K_FACE) {
    if (k == K_THEME && !strcmp(theme_id(), id)) theme_wear("", nullptr), theme_unload();
    if (k == K_APP && app_loaded(id)) app_unload();
    if (k == K_APP) remove(path(data_name(id)));
    Serial.printf("store: %s removed\n", id);
    return;
  }
  remove(path(style_name(id)));
  if (!strcmp(face_cur, id)) face_any();
  Serial.printf("store: %s removed, now %s\n", id, *face_cur ? face_cur : "none");
}
static void do_use(Answer &a, const uint8_t *p, size_t n) {
  char id[ID_MAX + 1], err[80];
  if (!arg_id(p, n, id)) return a.fail(ST_BAD_REQUEST, "");
  if (prog_find(id) >= 0) {
    if (!app_open(id, err, sizeof err)) return a.fail(ST_BAD_PACKAGE, err);
    return app_call(id);
  }
  if (info_find(themes, themes_n, id) >= 0) {
    if (!theme_show(id, err, sizeof err)) a.fail(ST_BAD_PACKAGE, err);
    return;
  }
  if (face_find(id) < 0) return a.fail(ST_NOT_FOUND, "");
  if (!face_show(id, err, sizeof err)) a.fail(ST_BAD_PACKAGE, err);
}
static struct {
  char id[ID_MAX + 1];
  uint16_t size, got;
  uint8_t b[STYLE_MAX];
} look;
static size_t style_id(Answer &a, const uint8_t *p, size_t n, char *id) {
  if (n < 1 || n < p[0] + 3u || !arg_id(p, p[0] + 1, id)) return a.fail(ST_BAD_REQUEST, ""), 0;
  if (face_find(id) < 0) return a.fail(ST_NOT_FOUND, ""), 0;
  return p[0] + 1;
}
static void do_style(Answer &a, const uint8_t *p, size_t n) {
  char id[ID_MAX + 1], err[80];
  const size_t k = style_id(a, p, n, id);
  if (!k) return;
  if (n < k + 4) return a.fail(ST_BAD_REQUEST, "");
  const uint16_t size = get16(p + k), at = get16(p + k + 2);
  p += k + 4, n -= k + 4;
  if (size > STYLE_MAX) return a.fail(ST_TOO_BIG, "");
  if (!at) strcpy(look.id, id), look.size = size, look.got = 0;
  if (strcmp(look.id, id) || look.size != size || at != look.got || at + n > size) return a.b[2] = ST_BAD_OFFSET, a.u16(strcmp(look.id, id) ? 0 : look.got);
  memcpy(look.b + at, p, n), look.got += n;
  if (look.got < size) return a.u16(look.got);
  look.id[0] = 0;
  Style *s = (Style *)store_mem(sizeof(Style));
  const bool good = !size || (s && style_read(look.b, size, *s));
  store_mem_free(s);
  if (!good) return a.fail(ST_BAD_REQUEST, "bad style");
  if (!size) remove(path(style_name(id)));
  else if (!file_put(style_name(id), look.b, size)) return a.fail(ST_IO, "");
  if (!strcmp(face_cur, id) && !store_safe && !face_show(id, err, sizeof err)) return a.fail(ST_BAD_PACKAGE, err);
  faces_lock(), rev_up(K_FACE), faces_unlock();
  a.u16(size);
}
static void do_style_get(Answer &a, const uint8_t *p, size_t n) {
  char id[ID_MAX + 1];
  const size_t k = style_id(a, p, n, id);
  if (!k) return;
  if (n != k + 2) return a.fail(ST_BAD_REQUEST, "");
  uint8_t b[STYLE_MAX];
  size_t size = file_get(path(style_name(id)), b, sizeof b);
  const uint16_t at = get16(p + k);
  if (at > size) return a.fail(ST_BAD_REQUEST, "");
  a.u16(size);
  for (size_t i = at; i < size && i < at + 160u; i++) a.u8(b[i]);
}
static size_t store_handle(const uint8_t *q, size_t n, uint8_t *out) {
  if (n < 2 || n > FRAME_MAX) return 0;
  Answer a = {out, 0};
  a.u8(q[0] | 0x80), a.u8(q[1]), a.u8(ST_OK);
  const uint8_t op = q[0];
  q += 2, n -= 2;
  if (op == OP_HELLO) do_hello(a);
  else if (op == OP_FORMAT) {
    if (!store_needs_format || n != 5 || memcmp(q, "ERASE", 5)) a.fail(ST_BAD_REQUEST, "");
    else if (!store_format()) a.fail(ST_IO, "");
  } else if ((op < OP_HELLO || op > OP_FORMAT) && op != OP_STYLE && op != OP_STYLE_GET) a.fail(ST_BAD_OP, "");
  else if (!store_ok) a.fail(ST_NO_STORE, store_needs_format ? "not formatted" : "");
  else switch (op) {
    case OP_LIST: do_list(a, q, n); break;
    case OP_BEGIN: do_begin(a, q, n); break;
    case OP_DATA: do_data(a, q, n); break;
    case OP_FINISH: do_finish(a); break;
    case OP_ABORT: up_close(true); break;
    case OP_REMOVE: do_remove(a, q, n); break;
    case OP_USE: do_use(a, q, n); break;
    case OP_STYLE: do_style(a, q, n); break;
    case OP_STYLE_GET: do_style_get(a, q, n); break;
  }
  return a.n;
}

static uint16_t crc16(const uint8_t *p, size_t n) {
  uint16_t c = 0xFFFF;
  while (n--) {
    c ^= *p++ << 8;
    for (int i = 0; i < 8; i++) c = c & 0x8000 ? c << 1 ^ 0x1021 : c << 1;
  }
  return c;
}
#define LINE_MAX_ 352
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
static size_t line_read(const char *s, size_t n, uint8_t *out) {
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
