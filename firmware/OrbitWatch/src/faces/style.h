#pragma once
#include <stdlib.h>
#include "pack.h"

#define STYLE_MAX 1280
#define STYLE_V 1
#define STYLE_NAME 15
#define STYLE_PARTS 16
#define STYLE_COLORS 16
#define STYLE_ADDS 8
#define STYLE_WORDS 40
#define SCALE_MIN 50
#define SCALE_MAX 200
enum AddKind : uint8_t { ADD_TIME = 1, ADD_SECONDS, ADD_DATE, ADD_WEEKDAY, ADD_DAY, ADD_BATTERY, ADD_BLUETOOTH, ADD_TEXT, ADD_END };

struct StylePart { char name[STYLE_NAME + 1]; bool hidden; uint8_t scale; int16_t dx, dy; };
struct StyleColor { char name[STYLE_NAME + 1]; uint32_t c; };
struct StyleAdd { uint8_t kind, scale; int16_t x, y; uint32_t c; char words[STYLE_WORDS + 1]; };
struct Style {
  int parts_n, colors_n, adds_n;
  StylePart parts[STYLE_PARTS];
  StyleColor colors[STYLE_COLORS];
  StyleAdd adds[STYLE_ADDS];
};

static bool style_name_ok(const char *s, size_t n) {
  if (n < 1 || n > STYLE_NAME) return false;
  for (size_t i = 0; i < n; i++)
    if (!((s[i] >= 'a' && s[i] <= 'z') || (i && ((s[i] >= '0' && s[i] <= '9') || s[i] == '_' || s[i] == '.')))) return false;
  return true;
}
struct StyleReader {
  const uint8_t *p, *end;
  bool ok = true;
  uint8_t u8() { return p < end ? *p++ : (ok = false, 0); }
  int16_t i16() { const uint8_t a = u8(); return (int16_t)(a | u8() << 8); }
  uint32_t rgb24() { const uint32_t r = u8(), g = u8(); return r << 16 | g << 8 | u8(); }
  size_t str(char *out, size_t most) {
    const size_t n = u8();
    if (n > most || n > (size_t)(end - p)) return ok = false, 0;
    memcpy(out, p, n), out[n] = 0, p += n;
    if (strlen(out) != n) ok = false;
    return n;
  }
};
static bool style_xy_ok(int v) { return v >= -600 && v <= 1100; }
static bool style_read(const uint8_t *b, size_t n, Style &s) {
  memset(&s, 0, sizeof s);
  StyleReader r = {b, b + n};
  if (r.u8() != STYLE_V) return false;
  const int parts = r.u8();
  if (parts > STYLE_PARTS) return false;
  for (int i = 0; i < parts; i++) {
    StylePart &q = s.parts[i];
    const size_t len = r.str(q.name, STYLE_NAME);
    q.hidden = r.u8() & 1, q.scale = r.u8(), q.dx = r.i16(), q.dy = r.i16();
    if (!r.ok || !style_name_ok(q.name, len) || q.scale < SCALE_MIN || q.scale > SCALE_MAX || !style_xy_ok(q.dx) || !style_xy_ok(q.dy)) return false;
  }
  const int colors = r.u8();
  if (colors > STYLE_COLORS) return false;
  for (int i = 0; i < colors; i++) {
    const size_t len = r.str(s.colors[i].name, STYLE_NAME);
    s.colors[i].c = r.rgb24();
    if (!r.ok || !style_name_ok(s.colors[i].name, len)) return false;
  }
  const int adds = r.u8();
  if (adds > STYLE_ADDS) return false;
  for (int i = 0; i < adds; i++) {
    StyleAdd &a = s.adds[i];
    a.kind = r.u8(), a.scale = r.u8(), a.x = r.i16(), a.y = r.i16(), a.c = r.rgb24(), r.str(a.words, STYLE_WORDS);
    if (!r.ok || a.kind < ADD_TIME || a.kind >= ADD_END || a.scale < SCALE_MIN || a.scale > SCALE_MAX || !style_xy_ok(a.x) || !style_xy_ok(a.y)) return false;
  }
  if (!r.ok || r.p != r.end) return false;
  s.parts_n = parts, s.colors_n = colors, s.adds_n = adds;
  return true;
}
