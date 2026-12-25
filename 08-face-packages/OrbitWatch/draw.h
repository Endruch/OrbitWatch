// draw.h — drawing into a band of the frame (display.h sends the bands to the panel). No hardware here: the Mac's checks
// (tools/host) draw with the same code.
#pragma once
#include <Arduino.h>
#include "fonts.h"

#define LCD_W 410
#define LCD_H 502

static uint16_t *fb;      // the band being drawn: row j is fb + (j - clip0) * LCD_W
static int clip0, clip1;  // its rows: clip0 <= j < clip1

static inline uint16_t rgb(uint32_t c) {  // 0xRRGGBB → swapped RGB565
  const uint16_t v = ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
  return (v >> 8) | (v << 8);
}

// ---------- Drawing (into the band: everything clipped to clip0..clip1) ----------
static int draw_dx;  // everything below is drawn this much to the right (a screen sliding sideways); 0 but for that
#define ROW(j) (fb + ((j) - clip0) * LCD_W)
static inline uint16_t blend(uint16_t bg, uint16_t fg, int a) {  // swapped RGB565, a 0..16
  bg = (bg >> 8) | (bg << 8), fg = (fg >> 8) | (fg << 8);
  const int r = ((bg >> 11) * (16 - a) + (fg >> 11) * a) >> 4;
  const int g = (((bg >> 5) & 63) * (16 - a) + ((fg >> 5) & 63) * a) >> 4;
  const int b = ((bg & 31) * (16 - a) + (fg & 31) * a) >> 4;
  const uint16_t v = r << 11 | g << 5 | b;
  return (v >> 8) | (v << 8);
}
static inline void cover(uint16_t *p, uint16_t v, float cov) {  // a pixel covered by cov (0..1)
  if (cov >= 1) *p = v;
  else if (cov > 0) *p = blend(*p, v, (int)(cov * 16));
}
static void fill(uint32_t c) {  // the whole band
  const uint16_t v = rgb(c);
  const int n = (clip1 - clip0) * LCD_W;
  if ((v >> 8) == (v & 255)) return (void)memset(fb, v & 255, n * 2);  // (black, white: memset — the fastest there is)
  const uint32_t w = v * 0x10001u;
  uint32_t *p = (uint32_t *)fb;
  for (int i = 0; i < n / 2; i += 2) p[i] = w, p[i + 1] = w;
}
static void hline(uint16_t *row, int x0, int x1, uint16_t v) {  // x0 <= x < x1
  x0 = max(0, x0), x1 = min(LCD_W, x1);
  if (x0 < x1 && (x0 & 1)) row[x0++] = v;  // (then 2 pixels at a time)
  const uint32_t w = v * 0x10001u;
  for (; x0 + 8 <= x1; x0 += 8) {
    uint32_t *p = (uint32_t *)(row + x0);
    p[0] = w, p[1] = w, p[2] = w, p[3] = w;
  }
  for (; x0 < x1; x0++) row[x0] = v;
}
// A rounded rectangle (r: the corners), anti-aliased. Each row: where the corners' circle covers fully is worked out
// once (a root a row), that span is one fill; only the few pixels on its rim are covered pixel by pixel
static void rrect(int x, int y, int w, int h, int r, uint32_t c) {
  const uint16_t v = rgb(c);
  x += draw_dx, r = min(r, min(w, h) / 2);
  const float cl = x + r, cr = x + w - r, ro = r + 0.5f, ri = r - 0.5f;  // the corners' centres (x); outer, inner
  for (int j = max(clip0, y); j < min(clip1, y + h); j++) {
    const float fy = j + 0.5f, dy = fy < y + r ? y + r - fy : fy > y + h - r ? fy - (y + h - r) : 0;
    uint16_t *row = ROW(j);
    if (dy == 0) {  // between the corners: the whole width
      hline(row, x, x + w, v);
      continue;
    }
    const float eo = sqrtf(fmaxf(0, ro * ro - dy * dy)), ei = dy < ri ? sqrtf(ri * ri - dy * dy) : -1;
    const int lo = max(0, (int)floorf(cl - eo)), hi = min(LCD_W, (int)ceilf(cr + eo));
    // fully covered: the pixels whose centre is within ei of a centre (none when ei < 0)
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

static int text_w(const Font &f, const char *s) {
  int w = 0;
  for (; *s; s++) {
    const uint8_t ch = *s;
    if (ch >= f.first && ch <= f.last) w += f.g[ch - f.first].adv;
  }
  return w;
}
enum { LEFT, CENTER, RIGHT };
// Words with the middle of their capitals at y (align by x)
static void text(const Font &f, const char *s, int x, int y, uint32_t c, int align = CENTER) {
  const int top = y - f.base + f.cap / 2;
  const int j0 = max(0, clip0 - top), j1 = min((int)f.h, clip1 - top);
  if (j0 >= j1) return;  // (not in this band)
  const uint16_t v = rgb(c);
  x += draw_dx;
  int px = align == LEFT ? x : x - text_w(f, s) / (align == CENTER ? 2 : 1);
  for (; *s; s++) {
    const uint8_t ch = *s;
    if (ch < f.first || ch > f.last) continue;
    const Glyph &g = f.g[ch - f.first];
    const int gx = px + g.dx, i0 = max(0, -gx), i1 = min((int)g.w, LCD_W - gx);
    for (int j = j0; j < j1; j++) {
      uint16_t *row = ROW(top + j) + gx;
      const uint8_t *bits = f.bits + g.at;
      for (int i = i0, k = j * g.w + i0; i < i1; i++, k++) {
        const uint8_t b = bits[k >> 1];
        if (!b && !(k & 1) && i + 1 < i1) {  // (both pixels of the byte empty: most of a glyph's box)
          i++, k++;
          continue;
        }
        const int a = k & 1 ? b & 15 : b >> 4;
        if (a) row[i] = a == 15 ? v : blend(row[i], v, a + 1);
      }
    }
    px += g.adv;
  }
}
// A thick line with round ends (hw: half its width). By the distance's square: only the rim's pixels need a root
static void stroke(float x0, float y0, float x1, float y1, float hw, uint32_t c) {
  x0 += draw_dx, x1 += draw_dx;
  const uint16_t v = rgb(c);
  const int xa = max(0, (int)(fminf(x0, x1) - hw - 1)), xb = min(LCD_W - 1, (int)(fmaxf(x0, x1) + hw + 1));
  const int ya = max(clip0, (int)(fminf(y0, y1) - hw - 1)), yb = min(clip1 - 1, (int)(fmaxf(y0, y1) + hw + 1));
  const float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy, m = l2 > 0 ? 1 / l2 : 0;
  const float out2 = (hw + 0.5f) * (hw + 0.5f), in2 = hw > 0.5f ? (hw - 0.5f) * (hw - 0.5f) : 0;
  for (int j = ya; j <= yb; j++) {
    uint16_t *row = ROW(j);
    const float py = j + 0.5f - y0;
    for (int i = xa; i <= xb; i++) {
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
