#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ENGINE_V 3
#define PACK_MAX (768 * 1024)
#define PACK_FILES 32
#define PACK_HEAD 4096
#define ID_MAX 24
#define NAME_MAX_ 20

struct PackFile { char name[32]; uint32_t at, size; };
struct Pack { int n; PackFile f[PACK_FILES]; };
enum Kind : uint8_t { K_FACE, K_APP, K_THEME, KINDS };
static const char *const KIND_NAMES[KINDS] = {"face", "app", "theme"};
struct Manifest { char id[ID_MAX + 1], name[NAME_MAX_ + 1], type[12]; uint32_t version, engine; uint8_t kind; bool app; };
enum { TH_BG, TH_PANE, TH_SHADE, TH_OFF, TH_INK, TH_DIM, TH_ACC, TH_TINT, THEME_COLORS };
static const char *const THEME_KEYS[THEME_COLORS] = {"background", "panel", "sheet", "off", "text", "dim", "accent", "tint"};
typedef uint8_t ThemeColors[THEME_COLORS][3];

static uint32_t get32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t get16(const uint8_t *p) { return p[0] | p[1] << 8; }
static void put32(uint8_t *p, uint32_t v) { p[0] = v, p[1] = v >> 8, p[2] = v >> 16, p[3] = v >> 24; }

static bool id_ok(const char *s, size_t n) {
  if (n < 1 || n > ID_MAX || s[0] < 'a' || s[0] > 'z') return false;
  for (size_t i = 0; i < n; i++)
    if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '-' || s[i] == '_')) return false;
  return true;
}

static const char *pack_open(const uint8_t *p, size_t have, size_t size, Pack &k) {
  k.n = 0;
  if (size > PACK_MAX) return "package too big";
  if (have < 6 || memcmp(p, "OWP1", 4)) return "not a package";
  const int n = get16(p + 4);
  if (n < 1 || n > PACK_FILES) return "bad number of files";
  size_t at = 6;
  for (int i = 0; i < n; i++) {
    if (at + 1 > have) return "cut short";
    const size_t len = p[at++];
    if (len < 1 || len >= sizeof k.f[0].name) return "bad file name";
    if (at + len + 4 > have) return "cut short";
    PackFile &f = k.f[i];
    memcpy(f.name, p + at, len), f.name[len] = 0;
    for (size_t j = 0; j < len; j++) {
      const char c = f.name[j];
      if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || (c == '.' && j))) return "bad file name";
    }
    for (int j = 0; j < i; j++)
      if (!strcmp(k.f[j].name, f.name)) return "the same file twice";
    f.size = get32(p + at + len), at += len + 4;
  }
  for (int i = 0; i < n; i++) {
    at = (at + 3) & ~(size_t)3;
    if (at > size || k.f[i].size > size - at) return "cut short";
    k.f[i].at = at, at += k.f[i].size;
  }
  if (at != size) return "extra bytes at the end";
  k.n = n;
  return nullptr;
}
static const PackFile *pack_find(const Pack &k, const char *name) {
  for (int i = 0; i < k.n; i++)
    if (!strcmp(k.f[i].name, name)) return &k.f[i];
  return nullptr;
}

struct Json {
  const char *p, *end;
  void ws() { while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++; }
  bool is(char c) { return ws(), p < end && *p == c && (p++, true); }
  bool str(char *out, size_t cap) {
    if (!is('"')) return false;
    size_t n = 0;
    for (; p < end && *p != '"'; p++) {
      char c = *p;
      if (c == '\\') {
        if (++p >= end) return false;
        c = *p;
        if (c != '"' && c != '\\' && c != '/' && out) return false;
      }
      if (!out) continue;
      if (c < 32 || c > 126 || n + 1 >= cap) return false;
      out[n++] = c;
    }
    if (out) out[n] = 0;
    return p < end && (p++, true);
  }
  bool num(uint32_t &v) {
    ws();
    const char *p0 = p;
    for (v = 0; p < end && *p >= '0' && *p <= '9'; p++) {
      if (v > 99999999) return false;
      v = v * 10 + (*p - '0');
    }
    return p > p0 && (p >= end || (*p != '.' && *p != 'e' && *p != 'E'));
  }
  bool skip() {
    int depth = 0;
    do {
      ws();
      if (p >= end) return false;
      if (*p == '"') {
        if (!str(nullptr, 0)) return false;
      } else if (*p == '{' || *p == '[') depth++, p++;
      else if (*p == '}' || *p == ']') {
        if (--depth < 0) return false;
        p++;
      } else if (depth && (*p == ',' || *p == ':')) p++;
      else {
        const char *p0 = p;
        while (p < end && !strchr(",:]}[{\" \n\r\t", *p)) p++;
        if (p == p0) return false;
      }
    } while (depth);
    return true;
  }
};
static const char *manifest_read(const uint8_t *s, size_t n, Manifest &m) {
  memset(&m, 0, sizeof m);
  Json j = {(const char *)s, (const char *)s + n};
  if (!j.is('{')) return "bad manifest";
  if (!j.is('}')) {
    do {
      char key[24];
      if (!j.str(key, sizeof key) || !j.is(':')) return "bad manifest";
      const bool ok = !strcmp(key, "id")        ? j.str(m.id, sizeof m.id)
                      : !strcmp(key, "name")    ? j.str(m.name, sizeof m.name)
                      : !strcmp(key, "type")    ? j.str(m.type, sizeof m.type)
                      : !strcmp(key, "version") ? j.num(m.version)
                      : !strcmp(key, "engine")  ? j.num(m.engine)
                                                : j.skip();
      if (!ok) return "bad manifest";
    } while (j.is(','));
    if (!j.is('}')) return "bad manifest";
  }
  j.ws();
  if (j.p != j.end) return "bad manifest";
  if (!id_ok(m.id, strlen(m.id))) return "bad id";
  if (!m.name[0] || m.name[0] == ' ') return "bad name";
  while (m.kind < KINDS && strcmp(m.type, KIND_NAMES[m.kind])) m.kind++;
  if (m.kind == KINDS) return m.kind = K_FACE, "not a face, an app or a theme";
  m.app = m.kind == K_APP;
  if (!m.engine) return "bad manifest";
  return nullptr;
}
static const char *pack_head(const uint8_t *p, size_t have, size_t size, Pack &k, Manifest &m) {
  if (const char *e = pack_open(p, have, size, k)) return e;
  const PackFile &f = k.f[0];
  if (strcmp(f.name, "manifest.json")) return "manifest.json is not first";
  if (f.size > 1024 || f.at + f.size > have) return "manifest too big";
  if (const char *e = manifest_read(p + f.at, f.size, m)) return e;
  if (m.kind == K_THEME) return pack_find(k, "theme.json") ? nullptr : "no theme.json";
  return pack_find(k, "main.lua") ? nullptr : "no main.lua";
}
static const char *theme_read(const uint8_t *p, const Pack &k, ThemeColors &out) {
  const PackFile &f = *pack_find(k, "theme.json");
  Json j = {(const char *)p + f.at, (const char *)p + f.at + f.size};
  uint32_t have = 0;
  if (!j.is('{')) return "bad theme.json";
  do {
    char key[24], v[8];
    if (!j.str(key, sizeof key) || !j.is(':')) return "bad theme.json";
    int i = 0;
    while (i < THEME_COLORS && strcmp(key, THEME_KEYS[i])) i++;
    if (i == THEME_COLORS) {
      if (!j.skip()) return "bad theme.json";
      continue;
    }
    if (!j.str(v, sizeof v) || v[0] != '#' || strlen(v) != 7 || strspn(v + 1, "0123456789abcdefABCDEF") != 6) return "a color is #rrggbb";
    unsigned c = 0;
    sscanf(v + 1, "%x", &c);
    out[i][0] = c >> 16, out[i][1] = c >> 8, out[i][2] = c, have |= 1u << i;
  } while (j.is(','));
  if (!j.is('}') || (j.ws(), j.p != j.end)) return "bad theme.json";
  return have == (1u << THEME_COLORS) - 1 ? nullptr : "not all the colors";
}
