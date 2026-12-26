#pragma once
#include "draw.h"
#include "../faces/pack.h"
#include "fx.h"
#include "rich.h"

#define SHAPES_MAX 512
#define SHAPES_TEXT 4096
#define SHAPES_ADDS 24
#define TEXT_ADDS 512
#define SHAPES_COST 1500000
enum ShapeKind : uint8_t { SH_RECT, SH_RING, SH_LINE, SH_TEXT, SH_IMAGE, SH_BT, SH_BATTERY, SH_ARC, SH_POLY, SH_PATH, SH_RICH, SH_BADGE };
#define SHAPES_PTS 1024
#define SHAPES_PAINTS 128
struct Shape {
  uint8_t kind, a, b, paint;
  uint32_t c, c2;
  float x, y, x1, y1, r, k;
  uint32_t at;
  int16_t box[4];
};
struct KeyZone { int8_t key; int16_t x, y, w, h; };
struct ShapeList {
  int n, text_n, keys_n, pts_n, paints_n;
  uint32_t cost;
  Shape s[SHAPES_MAX + SHAPES_ADDS];
  char text[SHAPES_TEXT + TEXT_ADDS];
  KeyZone keys[4];
  float pts[SHAPES_PTS];
  Paint paints[SHAPES_PAINTS];
  void clear() { n = text_n = keys_n = pts_n = paints_n = 0, cost = 0; }
};

static const Font *const SHAPE_FONTS[] = {&f_small, &f_tile, &f_mid, &f_big, &f_clock, &f_dial};
static const char *const SHAPE_FONT_S[] = {"small", "tile", "mid", "big", "clock", "dial"};
#define SHAPE_FONT_N 6

#define FONT_HEAD 12
#define SPANS_N (sizeof SPANS / sizeof SPANS[0])
static uint32_t font_glyphs(int spans) { return spans ? SPANS[SPANS_N - 1].at + SPANS[SPANS_N - 1].to - SPANS[SPANS_N - 1].from + 1 : 95; }
static Font font_at(const uint8_t *p) {
  Font f = {};
  f.g = (const Glyph *)(p + FONT_HEAD), f.first = 32, f.last = 126, f.h = p[4], f.base = p[5], f.cap = p[6], f.spans = p[7];
  f.bits = p + FONT_HEAD + font_glyphs(f.spans) * sizeof(Glyph);
  return f;
}
static const char *font_check(const uint8_t *p, uint32_t n) {
  if (n < FONT_HEAD || !p[4] || p[5] > p[4] || p[6] > p[5] || (p[7] && p[7] != SPANS_N)) return "bad font";
  const uint32_t all = font_glyphs(p[7]), head = FONT_HEAD + all * sizeof(Glyph);
  if (n < head) return "bad font";
  const Font f = font_at(p);
  for (uint32_t i = 0; i < all; i++)
    if (f.g[i].at > n - head || (f.g[i].w * f.h + 1u) / 2 > n - head - f.g[i].at) return "bad font";
  return nullptr;
}

static uint32_t blend_rgb(uint32_t a, uint32_t b, int k) {
  uint32_t out = 0;
  for (int i = 0; i < 24; i += 8) out |= (((a >> i & 255) * (16 - k) + (b >> i & 255) * k) >> 4) << i;
  return out;
}
static const Font &font_near(int font, float &k) {
  const int more = font == 1 ? 2 : font == 5 ? 4 : font;
  if (more != font && k > (font == 5 ? 1.25f : 1.02f)) {
    const float was = SHAPE_FONTS[font]->cap;
    font = more, k *= was / SHAPE_FONTS[font]->cap;
  } else if (font == 2 && k <= 22 / 26.f + 0.01f) font = 1, k *= 26 / 22.f;
  if (fabsf(k - 1) < 0.02f) k = 1;
  return *SHAPE_FONTS[font];
}

static void icon_bt(int x, int y, uint32_t c, float k) {
  const float a = 14 * k, b = 7 * k, d = 8 * k, h = 2 * k;
  stroke(x, y - a, x, y + a, h, c);
  stroke(x, y - a, x + d, y - b, h, c), stroke(x + d, y - b, x - d, y + b, h, c);
  stroke(x, y + a, x + d, y + b, h, c), stroke(x + d, y + b, x - d, y - b, h, c);
}
static void icon_bt(int x, int y, uint32_t c) {
  stroke(x, y - 14, x, y + 14, 2, c);
  stroke(x, y - 14, x + 8, y - 7, 2, c), stroke(x + 8, y - 7, x - 8, y + 7, 2, c);
  stroke(x, y + 14, x + 8, y + 7, 2, c), stroke(x + 8, y + 7, x - 8, y - 7, 2, c);
}
#define BATTERY_LOW 0xFF453A
static void icon_battery(int x, int y, int pct, uint32_t c, uint32_t bg) {
  rrect(x - 15, y - 9, 28, 18, 4, c), rrect(x - 13, y - 7, 24, 14, 3, bg), rrect(x + 13, y - 4, 3, 8, 1, c);
  if (pct > 0) rrect(x - 11, y - 5, max(2, 20 * pct / 100), 10, 2, pct <= 15 ? BATTERY_LOW : c);
}
static void icon_battery(int x, int y, int pct, uint32_t c, uint32_t bg, float k, bool clear) {
  auto box = [&](float x0, float y0, float w, float h, float r, uint32_t v) {
    const int a = (int)lroundf(x + x0 * k), b = (int)lroundf(y + y0 * k), a1 = (int)lroundf(x + (x0 + w) * k), b1 = (int)lroundf(y + (y0 + h) * k);
    rrect(a, b, max(1, a1 - a), max(1, b1 - b), (int)lroundf(r * k), v);
  };
  if (clear) {
    const float l = x - 14 * k, r = x + 12 * k, t = y - 8 * k, b = y + 8 * k, q = 2 * k;
    stroke(l + q, t, r - q, t, k, c), stroke(l + q, b, r - q, b, k, c), stroke(l, t + q, l, b - q, k, c), stroke(r, t + q, r, b - q, k, c);
    stroke(l, t + q, l + q, t, k, c), stroke(r - q, t, r, t + q, k, c), stroke(l, b - q, l + q, b, k, c), stroke(r - q, b, r, b - q, k, c);
  } else box(-15, -9, 28, 18, 4, c), box(-13, -7, 24, 14, 3, bg);
  box(13, -4, 3, 8, 1, c);
  if (pct > 0) box(-11, -5, fmaxf(2, 20 * pct / 100.f), 10, 2, pct <= 15 ? BATTERY_LOW : c);
}

static void image(const uint8_t *p, int x, int y) {
  const int w = get16(p + 4), h = get16(p + 6);
  const uint8_t *px = p + 12, *al = p[8] ? px + w * h * 2 : nullptr;
  x += draw_dx;
  const int i0 = max(0, -x), i1 = min(w, LCD_W - x);
  if (i0 >= i1) return;
  for (int j = max(clip0, y); j < min(clip1, y + h); j++) {
    uint16_t *row = ROW(j) + x;
    const uint8_t *s = px + (j - y) * w * 2;
    if (!al) {
      memcpy(row + i0, s + i0 * 2, (i1 - i0) * 2);
      continue;
    }
    const uint8_t *a = al + (j - y) * w;
    for (int i = i0; i < i1; i++) {
      uint16_t v;
      memcpy(&v, s + i * 2, 2);
      if (a[i] >= 248) row[i] = v;
      else if (a[i] >= 8) row[i] = blend(row[i], v, (a[i] + 8) >> 4);
    }
  }
}

static void rich_shape(const ShapeList &l, const Shape &s, const uint8_t *pack, int x, int y, uint32_t c) {
  static Rich r;
  const char *const words = l.text + s.at;
  r.n = s.b;
  for (int i = 0; i < r.n; i++) {
    uint32_t v[2];
    memcpy(v, l.pts + s.c2 + 2 * i, 8), r.v[i] = {v[0], (uint8_t)v[1]};
  }
  const Font own = s.x1 ? font_at(pack + (uint32_t)s.x1) : Font{};
  rich_line(s.x1 ? own : *SHAPE_FONTS[s.a], r, words, {0, (uint16_t)strlen(words), s.k != 1}, x, y, c);
}
static void badge_draw(const Shape &s, float x, float y, uint32_t c) {
  const Pic *const p = pic_get ? pic_get(s.at) : nullptr;
  if (!p) return;
  if (s.k == 1) return pic_draw(*p, (int)x - p->w / 2, (int)y - p->h / 2, c);
  const int n = p->w * p->h;
  const uint8_t *const alpha = p->px + (p->color ? n * 2 : 0);
  const uint16_t flat = rgb(c);
  sampled(p->w, p->h, x, y, s.k, 0, [&](int i, uint16_t &to) {
    uint16_t v = flat;
    if (p->color) memcpy(&v, p->px + i * 2, 2);
    return to = v >> 8 | v << 8, (i & 1 ? alpha[i >> 1] & 15 : alpha[i >> 1] >> 4) * 17;
  });
}
static void shape_draw(const ShapeList &l, const Shape &s, const uint8_t *pack, int ox, int oy, uint32_t c, uint32_t c2) {
  const int x = (int)s.x + ox, y = (int)s.y + oy;
  switch (s.kind) {
    case SH_RECT: rrect(x, y, (int)s.x1, (int)s.y1, (int)s.r, c); break;
    case SH_RING: ring(x, y, (int)s.r, (int)s.y1, c, c2); break;
    case SH_LINE: stroke(s.x + ox, s.y + oy, s.x1 + ox, s.y1 + oy, s.r, c); break;
    case SH_ARC: arc(s.x + ox, s.y + oy, s.r, s.k, s.x1, s.y1, c); break;
    case SH_POLY: poly(l.pts + s.at, s.a, ox, oy, c); break;
    case SH_PATH: path(l.pts + s.at, s.a, ox, oy, s.r, s.b, c); break;
    case SH_RICH: rich_shape(l, s, pack, x, y, c); break;
    case SH_BADGE: badge_draw(s, s.x + ox, s.y + oy, c); break;
    case SH_TEXT: {
      float k = s.k;
      const Font own = s.c2 ? font_at(pack + s.c2) : Font{};
      const Font &f = s.c2 ? own : k == 1 || s.y1 ? *SHAPE_FONTS[s.a] : font_near(s.a, k);
      if (s.y1) text_turned(f, l.text + s.at, s.x + ox, s.y + oy, c, s.b, k, s.y1);
      else if (k == 1) text(f, l.text + s.at, x, y, c, s.b);
      else text_scaled(f, l.text + s.at, x, y, c, s.b, k);
      break;
    }
    case SH_IMAGE:
      if (s.b) image_turned(pack + s.at, s.x + ox, s.y + oy, s.k, s.y1);
      else image(pack + s.at, x, y);
      break;
    case SH_BT: s.k == 1 ? icon_bt(x, y, c) : icon_bt(x, y, c, s.k); break;
    case SH_BATTERY: s.k == 1 && !s.b ? icon_battery(x, y, (int8_t)s.a, c, c2) : icon_battery(x, y, (int8_t)s.a, c, c2, s.k, s.b); break;
  }
}
static void shapes_draw(const ShapeList &l, const uint8_t *pack, int ox = 0, int oy = 0) {
  for (int i = 0; i < l.n; i++) {
    const Shape &s = l.s[i];
    if (s.paint) {
      Paint p = l.paints[s.paint - 1];
      p.x0 += ox, p.y0 += oy, p.cx0 += ox, p.cx1 += ox, p.cy0 += oy, p.cy1 += oy;
      if (p.kind == PAINT_LINE) p.x1 += ox, p.y1 += oy;
      if (s.kind == SH_IMAGE || s.kind == SH_BADGE || s.kind == SH_RICH) {
        faded(p, s.box[0] + ox, s.box[1] + oy, s.box[2] + ox, s.box[3] + oy, [&] { shape_draw(l, s, pack, ox, oy, s.c, s.c2); });
        continue;
      }
      painted(p, s.c, s.box[0] + ox, s.box[1] + oy, s.box[2] + ox, s.box[3] + oy, [&] { shape_draw(l, s, pack, ox, oy, 0xFFFFFF, s.kind == SH_TEXT ? s.c2 : 0); });
      continue;
    }
    if (clip1 <= s.box[1] + oy || clip0 >= s.box[3] + oy) continue;
    shape_draw(l, s, pack, ox, oy, s.c, s.c2);
  }
}
