#pragma once
#include <Arduino.h>
#include "fonts.h"

#define LCD_W 410
#define LCD_H 502

#pragma GCC push_options
#pragma GCC optimize("O2")
static uint16_t *fb;
static int clip0, clip1;

static inline uint16_t rgb(uint32_t c) {
  const uint16_t v = ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
  return (v >> 8) | (v << 8);
}

static int draw_dx;
#define ROW(j) (fb + ((j) - clip0) * LCD_W)
static inline uint16_t blend(uint16_t bg, uint16_t fg, int a) {
  bg = (bg >> 8) | (bg << 8), fg = (fg >> 8) | (fg << 8);
  const int r = ((bg >> 11) * (16 - a) + (fg >> 11) * a) >> 4;
  const int g = (((bg >> 5) & 63) * (16 - a) + ((fg >> 5) & 63) * a) >> 4;
  const int b = ((bg & 31) * (16 - a) + (fg & 31) * a) >> 4;
  const uint16_t v = r << 11 | g << 5 | b;
  return (v >> 8) | (v << 8);
}
static inline void cover(uint16_t *p, uint16_t v, float cov) {
  if (cov >= 1) *p = v;
  else if (cov > 0) *p = blend(*p, v, (int)(cov * 16));
}
static void fill(uint32_t c) {
  const uint16_t v = rgb(c);
  const int n = (clip1 - clip0) * LCD_W;
  if ((v >> 8) == (v & 255)) return (void)memset(fb, v & 255, n * 2);
  const uint32_t w = v * 0x10001u;
  uint32_t *p = (uint32_t *)fb;
  for (int i = 0; i < n / 2; i += 2) p[i] = w, p[i + 1] = w;
}
static void hline(uint16_t *row, int x0, int x1, uint16_t v) {
  x0 = max(0, x0), x1 = min(LCD_W, x1);
  if (x0 < x1 && (x0 & 1)) row[x0++] = v;
  const uint32_t w = v * 0x10001u;
  for (; x0 + 8 <= x1; x0 += 8) {
    uint32_t *p = (uint32_t *)(row + x0);
    p[0] = w, p[1] = w, p[2] = w, p[3] = w;
  }
  for (; x0 < x1; x0++) row[x0] = v;
}
static void rrect(int x, int y, int w, int h, int r, uint32_t c) {
  const uint16_t v = rgb(c);
  x += draw_dx, r = min(r, min(w, h) / 2);
  const float cl = x + r, cr = x + w - r, ro = r + 0.5f, ri = r - 0.5f;
  for (int j = max(clip0, y); j < min(clip1, y + h); j++) {
    const float fy = j + 0.5f, dy = fy < y + r ? y + r - fy : fy > y + h - r ? fy - (y + h - r) : 0;
    uint16_t *row = ROW(j);
    if (dy == 0) {
      hline(row, x, x + w, v);
      continue;
    }
    const float eo = sqrtf(fmaxf(0, ro * ro - dy * dy)), ei = dy < ri ? sqrtf(ri * ri - dy * dy) : -1;
    const int lo = max(0, (int)floorf(cl - eo)), hi = min(LCD_W, (int)ceilf(cr + eo));
    const int f0 = ei < 0 ? hi : max(lo, (int)ceilf(cl - ei - 0.5f)), f1 = ei < 0 ? hi : min(hi, (int)floorf(cr + ei - 0.5f) + 1);
    for (int i = lo; i < hi; i++) {
      if (i == f0 && f0 < f1) {
        hline(row, f0, f1, v);
        i = f1 - 1;
        continue;
      }
      const float fx = i + 0.5f, dx = fx < cl ? cl - fx : fx > cr ? fx - cr : 0;
      cover(row + i, v, ro - sqrtf(dx * dx + dy * dy));
    }
  }
}
static void circle(int cx, int cy, int r, uint32_t c) { rrect(cx - r, cy - r, 2 * r, 2 * r, r, c); }
static void ring(int cx, int cy, int r, int w, uint32_t c, uint32_t bg) { circle(cx, cy, r, c), circle(cx, cy, r - w, bg); }

static uint32_t utf8_next(const char *&s) {
  const uint8_t *p = (const uint8_t *)s;
  const uint32_t c = *p;
  s++;
  if (c < 0x80) return c;
  const int n = c >= 0xC2 && c < 0xE0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : 0;
  uint32_t v = c & (0x3F >> n);
  for (int i = 1; i <= n; i++) {
    if ((p[i] & 0xC0) != 0x80) return 0xFFFD;
    v = v << 6 | (p[i] & 0x3F);
  }
  if (!n || (n == 2 && (v < 0x800 || (v >= 0xD800 && v < 0xE000))) || (n == 3 && (v < 0x10000 || v > 0x10FFFF))) return 0xFFFD;
  s += n;
  return v;
}
static bool utf8_ok(const char *s) {
  while (*s) {
    const char *const was = s;
    if (utf8_next(s) == 0xFFFD && s - was == 1) return false;
  }
  return true;
}
static size_t utf8_fit(const char *s, size_t cap) {
  size_t n = strlen(s);
  if (n < cap) return n;
  for (n = cap - 1; n && (s[n] & 0xC0) == 0x80; n--) {}
  return n;
}
static inline const Glyph *glyph(const Font &f, uint32_t c) {
  if (c <= f.last) return c >= f.first ? f.g + (c - f.first) : nullptr;
  for (int i = 0; i < f.spans; i++)
    if (c >= SPANS[i].from && c <= SPANS[i].to) return f.g + SPANS[i].at + (c - SPANS[i].from);
  return nullptr;
}
static int text_w(const Font &f, const char *s) {
  int w = 0;
  while (*s)
    if (const Glyph *g = glyph(f, utf8_next(s))) w += g->adv;
  return w;
}
static void text_cut(char *s, size_t cap, const Font &f, int room, const char *tail = "") {
  const int tail_w = text_w(f, tail);
  const size_t tail_n = strlen(tail);
  size_t keep = 0;
  int w = 0;
  for (const char *p = s; *p;) {
    if (w + tail_w <= room && (size_t)(p - s) + tail_n < cap) keep = p - s;
    if (const Glyph *g = glyph(f, utf8_next(p))) w += g->adv;
    if (w > room) {
      while (*tail && keep && s[keep - 1] == ' ') keep--;
      memcpy(s + keep, tail, tail_n + 1);
      return;
    }
  }
}
enum { LEFT, CENTER, RIGHT };
static void text(const Font &f, const char *s, int x, int y, uint32_t c, int align = CENTER) {
  const int top = y - f.base + f.cap / 2;
  const int j0 = max(0, clip0 - top), j1 = min((int)f.h, clip1 - top);
  if (j0 >= j1) return;
  const uint16_t v = rgb(c);
  uint16_t under[16] = {}, mixed[16];
  for (int a = 1; a < 15; a++) mixed[a] = blend(0, v, a + 1);
  auto put = [&](uint16_t *p, int a) {
    if (a == 15) *p = v;
    else if (a) {
      if (*p != under[a]) under[a] = *p, mixed[a] = blend(*p, v, a + 1);
      *p = mixed[a];
    }
  };
  const uint32_t two = v * 0x10001u;
  x += draw_dx;
  int px = align == LEFT ? x : x - text_w(f, s) / (align == CENTER ? 2 : 1);
  while (*s) {
    const Glyph *const found = glyph(f, utf8_next(s));
    if (!found) continue;
    const Glyph &g = *found;
    const int gx = px + g.dx, i0 = max(0, -gx), i1 = min((int)g.w, LCD_W - gx);
    px += g.adv;
    if (i0 >= i1) continue;
    for (int j = j0; j < j1; j++) {
      uint16_t *p = ROW(top + j) + gx + i0, *const end = p + (i1 - i0);
      const int k = j * g.w + i0;
      const uint8_t *bits = f.bits + g.at + (k >> 1);
      if (k & 1) put(p++, *bits++ & 15);
      for (; p + 2 <= end; p += 2) {
        const uint8_t b = *bits++;
        if (!b) continue;
        if (b == 0xFF) memcpy(p, &two, 4);
        else put(p, b >> 4), put(p + 1, b & 15);
      }
      if (p < end) put(p, *bits >> 4);
    }
  }
}
static int text_w(const Font &f, const char *s, float k) { return (int)lroundf(text_w(f, s) * k); }
static void text_scaled(const Font &f, const char *s, int x, int y, uint32_t c, int align, float k) {
  const float top = y - (f.base - f.cap / 2) * k, step = 1 / k;
  const int j0 = max(clip0, (int)floorf(top)), j1 = min(clip1, (int)ceilf(top + f.h * k));
  if (j0 >= j1) return;
  const uint16_t v = rgb(c);
  const int32_t one = (int32_t)(step * 65536);
  x += draw_dx;
  float px = align == LEFT ? x : x - text_w(f, s) * k / (align == CENTER ? 2 : 1);
  while (*s) {
    const Glyph *const g = glyph(f, utf8_next(s));
    if (!g) continue;
    const float gx = px + g->dx * k;
    px += g->adv * k;
    if (!g->w) continue;
    const int i0 = max(0, (int)floorf(gx - 0.5f)), i1 = min(LCD_W, (int)ceilf(gx + g->w * k + 0.5f));
    const uint8_t *const bits = f.bits + g->at;
    const int w = g->w, h = f.h;
    auto at = [&](int i, int j) -> int {
      if (i < 0 || j < 0 || i >= w || j >= h) return 0;
      const int n = j * w + i;
      return n & 1 ? bits[n >> 1] & 15 : bits[n >> 1] >> 4;
    };
    for (int j = j0; j < j1; j++) {
      const int32_t sy = (int32_t)(((j + 0.5f - top) * step - 0.5f) * 65536);
      const int yi = sy >> 16, yf = sy >> 8 & 255;
      int32_t sx = (int32_t)(((i0 + 0.5f - gx) * step - 0.5f) * 65536);
      uint16_t *p = ROW(j) + i0;
      for (int i = i0; i < i1; i++, p++, sx += one) {
        const int xi = sx >> 16, xf = sx >> 8 & 255;
        const int a = (at(xi, yi) * (256 - xf) + at(xi + 1, yi) * xf) * (256 - yf) + (at(xi, yi + 1) * (256 - xf) + at(xi + 1, yi + 1) * xf) * yf;
        const int m = (a + 32768) >> 16;
        if (m >= 15) *p = v;
        else if (m) *p = blend(*p, v, m + 1);
      }
    }
  }
}
static void stroke(float x0, float y0, float x1, float y1, float hw, uint32_t c) {
  x0 += draw_dx, x1 += draw_dx;
  const uint16_t v = rgb(c);
  const int xa = max(0, (int)(fminf(x0, x1) - hw - 1)), xb = min(LCD_W - 1, (int)(fmaxf(x0, x1) + hw + 1));
  const int ya = max(clip0, (int)(fminf(y0, y1) - hw - 1)), yb = min(clip1 - 1, (int)(fmaxf(y0, y1) + hw + 1));
  const float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy, m = l2 > 0 ? 1 / l2 : 0;
  const float out2 = (hw + 0.5f) * (hw + 0.5f), in2 = hw > 0.5f ? (hw - 0.5f) * (hw - 0.5f) : 0;
  const bool slanted = fabsf(dy) > 1;
  const float slope = slanted ? dx / dy : 0, reach = slanted ? (hw + 0.5f) * sqrtf(l2) / fabsf(dy) + 2 : 0;
  for (int j = ya; j <= yb; j++) {
    uint16_t *row = ROW(j);
    const float py = j + 0.5f - y0, mid = x0 + py * slope;
    const int from = slanted ? max(xa, (int)fmaxf(mid - reach, 0)) : xa;
    const int to = slanted ? min(xb, (int)fminf(mid + reach, LCD_W)) : xb;
    for (int i = from; i <= to; i++) {
      const float px = i + 0.5f - x0;
      float t = (px * dx + py * dy) * m;
      t = t < 0 ? 0 : t > 1 ? 1 : t;
      const float ex = px - dx * t, ey = py - dy * t, d2 = ex * ex + ey * ey;
      if (d2 >= out2) continue;
      if (d2 <= in2) row[i] = v;
      else cover(row + i, v, hw + 0.5f - sqrtf(d2));
    }
  }
}
static void arc(float cx, float cy, float r, float hw, float from, float turn, uint32_t c) {
  cx += draw_dx;
  const uint16_t v = rgb(c);
  const float out = r + hw + 0.5f, in = fmaxf(0, r - hw - 0.5f), mid = from + turn / 2, half = cosf(turn / 2);
  const float mx = sinf(mid), my = -cosf(mid), ax = sinf(from) * r, ay = -cosf(from) * r, bx = sinf(from + turn) * r, by = -cosf(from + turn) * r;
  for (int j = max(clip0, (int)floorf(cy - out)); j < min(clip1, (int)ceilf(cy + out)); j++) {
    uint16_t *row = ROW(j);
    const float py = j + 0.5f - cy, o = out * out - py * py, i2 = in * in - py * py;
    if (o <= 0) continue;
    const float wide = sqrtf(o), hole = i2 > 0 ? sqrtf(i2) : 0;
    const int xb = min(LCD_W, (int)ceilf(cx + wide)), h0 = (int)ceilf(cx - hole), h1 = (int)floorf(cx + hole);
    for (int i = max(0, (int)floorf(cx - wide)); i < xb; i++) {
      if (i > h0 && i < h1) {
        i = h1 - 1;
        continue;
      }
      const float px = i + 0.5f - cx, d = sqrtf(px * px + py * py);
      float off = fabsf(d - r);
      if (off >= hw + 0.5f) continue;
      if (px * mx + py * my < half * d) off = sqrtf(fminf((px - ax) * (px - ax) + (py - ay) * (py - ay), (px - bx) * (px - bx) + (py - by) * (py - by)));
      cover(row + i, v, hw + 0.5f - off);
    }
  }
}
#pragma GCC pop_options

