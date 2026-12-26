#pragma once
#include <esp_heap_caps.h>
#include "../faces/pack.h"
#include "draw.h"

#pragma GCC push_options
#pragma GCC optimize("O2")
enum PaintKind : uint8_t { PAINT_FLAT, PAINT_LINE, PAINT_ROUND };
struct Paint { uint8_t kind, alpha, clipped; uint32_t c2; float x0, y0, x1, y1; int16_t cx0, cy0, cx1, cy1; };

enum { FX_MASK, FX_LAYER, FX_SHOT, FX_N };
static uint16_t *fx_mem(int i) {
  static uint16_t *m[FX_N];
  if (!m[i]) m[i] = (uint16_t *)heap_caps_malloc(LCD_W * LCD_H * 2, MALLOC_CAP_SPIRAM);
  return m[i];
}
static const uint8_t BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
static inline uint16_t mix565(uint16_t under, uint16_t over, int a) {
  under = under >> 8 | under << 8, over = over >> 8 | over << 8;
  const int r = under >> 11, g = under >> 5 & 63, b = under & 31;
  const uint16_t v = (r + (((over >> 11) - r) * a + 128 >> 8)) << 11 | (g + (((over >> 5 & 63) - g) * a + 128 >> 8)) << 5 | (b + (((over & 31) - b) * a + 128 >> 8));
  return v >> 8 | v << 8;
}
template <class F> static void painted(const Paint &p, uint32_t c, int x0, int y0, int x1, int y1, F shape) {
  if (p.clipped) x0 = max<int>(x0, p.cx0), y0 = max<int>(y0, p.cy0), x1 = min<int>(x1, p.cx1), y1 = min<int>(y1, p.cy1);
  x0 = max(0, x0 + draw_dx), x1 = min(LCD_W, x1 + draw_dx), y0 = max(clip0, y0), y1 = min(clip1, y1);
  uint16_t *const mask = fx_mem(FX_MASK);
  if (x0 >= x1 || y0 >= y1 || !p.alpha || !mask) return;
  uint16_t *const own = fb;
  const int was0 = clip0, was1 = clip1;
  fb = mask, clip0 = y0, clip1 = y1;
  for (int j = y0; j < y1; j++) memset(ROW(j) + x0, 0, (x1 - x0) * 2);
  shape();
  fb = own, clip0 = was0, clip1 = was1;
  const uint16_t flat = rgb(c);
  const int r0 = c >> 16 & 255, g0 = c >> 8 & 255, b0 = c & 255, r1 = (int)(p.c2 >> 16 & 255) - r0, g1 = (int)(p.c2 >> 8 & 255) - g0, b1 = (int)(p.c2 & 255) - b0;
  const float px = p.x0 + draw_dx, dx = p.x1 - p.x0, dy = p.y1 - p.y0, l2 = dx * dx + dy * dy, m = l2 > 0 ? 256 / l2 : 0, round = p.x1 > 0 ? 256 / p.x1 : 0;
  for (int j = y0; j < y1; j++) {
    uint16_t *const row = ROW(j);
    const uint16_t *const at = mask + (j - y0) * LCD_W;
    const float fy = j + 0.5f - p.y0;
    float t = ((x0 + 0.5f - px) * dx + fy * dy) * m;
    for (int i = x0; i < x1; i++, t += dx * m) {
      if (!at[i]) continue;
      const uint16_t w = at[i] >> 8 | at[i] << 8;
      const int g = w >> 5 & 63, a = (g + (g >> 5)) * (p.alpha + (p.alpha >> 7)) >> 6;
      if (!a) continue;
      uint16_t v = flat;
      if (p.kind != PAINT_FLAT) {
        const float fx = i + 0.5f - px;
        const int k = constrain((int)(p.kind == PAINT_LINE ? t : sqrtf(fx * fx + fy * fy) * round), 0, 256), d = BAYER[(j & 3) << 2 | (i & 3)];
        const int red = min(255, r0 + (r1 * k >> 8) + (d >> 1)), green = min(255, g0 + (g1 * k >> 8) + (d >> 2)), blue = min(255, b0 + (b1 * k >> 8) + (d >> 1));
        v = rgb(red << 16 | green << 8 | blue);
      }
      row[i] = a >= 256 ? v : mix565(row[i], v, a);
    }
  }
}
template <class F> static void faded(const Paint &p, int x0, int y0, int x1, int y1, F shape, int mem = FX_MASK) {
  if (p.clipped) x0 = max<int>(x0, p.cx0), y0 = max<int>(y0, p.cy0), x1 = min<int>(x1, p.cx1), y1 = min<int>(y1, p.cy1);
  x0 = max(0, x0 + draw_dx), x1 = min(LCD_W, x1 + draw_dx), y0 = max(clip0, y0), y1 = min(clip1, y1);
  uint16_t *const mask = fx_mem(mem), *const own = fb;
  if (x0 >= x1 || y0 >= y1 || !p.alpha || !mask) return;
  const int was0 = clip0, was1 = clip1, a = p.alpha + (p.alpha >> 7);
  for (int j = y0; j < y1; j++) memcpy(mask + (j - y0) * LCD_W + x0, own + (j - was0) * LCD_W + x0, (x1 - x0) * 2);
  fb = mask, clip0 = y0, clip1 = y1;
  shape();
  fb = own, clip0 = was0, clip1 = was1;
  for (int j = y0; j < y1; j++) {
    uint16_t *const row = ROW(j);
    const uint16_t *const at = mask + (j - y0) * LCD_W;
    if (a >= 256) memcpy(row + x0, at + x0, (x1 - x0) * 2);
    else
      for (int i = x0; i < x1; i++)
        if (row[i] != at[i]) row[i] = mix565(row[i], at[i], a);
  }
}

#define POLY_MAX 128
static void poly(const float *p, int n, float ox, float oy, uint32_t c) {
  static float cov[LCD_W + 2];
  float x[POLY_MAX], lo = 1e9f, hi = -1e9f, left = 1e9f, right = -1e9f;
  ox += draw_dx;
  for (int i = 0; i < n; i++) lo = fminf(lo, p[2 * i + 1] + oy), hi = fmaxf(hi, p[2 * i + 1] + oy), left = fminf(left, p[2 * i] + ox), right = fmaxf(right, p[2 * i] + ox);
  const int i0 = max(0, (int)floorf(left)), i1 = min(LCD_W, (int)ceilf(right) + 1);
  if (i0 >= i1) return;
  const uint16_t v = rgb(c);
  for (int j = max(clip0, (int)floorf(lo)); j < min(clip1, (int)ceilf(hi)); j++) {
    for (int i = i0; i <= i1; i++) cov[i] = 0;
    for (int q = 0; q < 4; q++) {
      const float y = j + 0.125f + q * 0.25f - oy;
      int k = 0;
      for (int a = n - 1, b = 0; b < n; a = b++) {
        const float ya = p[2 * a + 1], yb = p[2 * b + 1];
        if ((ya <= y) == (yb <= y) || k >= POLY_MAX) continue;
        const float at = p[2 * a] + (y - ya) * (p[2 * b] - p[2 * a]) / (yb - ya) + ox;
        int s = k++;
        for (; s && x[s - 1] > at; s--) x[s] = x[s - 1];
        x[s] = at;
      }
      for (int s = 0; s + 1 < k; s += 2) {
        const float from = fmaxf(x[s], 0), to = fminf(x[s + 1], LCD_W);
        if (from >= to) continue;
        const int f = (int)from, l = min(LCD_W - 1, (int)to);
        if (f == l) {
          cov[f] += (to - from) * 0.25f;
          continue;
        }
        cov[f] += (f + 1 - from) * 0.25f, cov[l] += (to - l) * 0.25f;
        for (int i = f + 1; i < l; i++) cov[i] += 0.25f;
      }
    }
    uint16_t *const row = ROW(j);
    for (int i = i0; i < i1; i++) cover(row + i, v, cov[i] > 0.99f ? 1 : cov[i]);
  }
}
static void path(const float *p, int n, float ox, float oy, float hw, bool closed, uint32_t c) {
  for (int i = 0; i + 1 < n; i++) stroke(p[2 * i] + ox, p[2 * i + 1] + oy, p[2 * i + 2] + ox, p[2 * i + 3] + oy, hw, c);
  if (closed && n > 2) stroke(p[2 * n - 2] + ox, p[2 * n - 1] + oy, p[0] + ox, p[1] + oy, hw, c);
}

struct Turned {
  float cx, cy, c, s, k;
  Turned(float x, float y, float scale, float turn) : cx(x + draw_dx), cy(y), c(cosf(turn)), s(sinf(turn)), k(1 / scale) {}
  template <class F> void each(float x0, float y0, float x1, float y1, F put) const {
    const float z = 1 / k, xs[4] = {x0 * z, x1 * z, x0 * z, x1 * z}, ys[4] = {y0 * z, y0 * z, y1 * z, y1 * z};
    float l = 1e9f, t = 1e9f, r = -1e9f, b = -1e9f;
    for (int i = 0; i < 4; i++) {
      const float x = cx + xs[i] * c - ys[i] * s, y = cy + xs[i] * s + ys[i] * c;
      l = fminf(l, x), r = fmaxf(r, x), t = fminf(t, y), b = fmaxf(b, y);
    }
    const int i0 = max(0, (int)floorf(l)), i1 = min(LCD_W, (int)ceilf(r) + 1);
    for (int j = max(clip0, (int)floorf(t)); j < min(clip1, (int)ceilf(b) + 1); j++) {
      const float dy = j + 0.5f - cy;
      float dx = i0 + 0.5f - cx, u = (dx * c + dy * s) * k, v = (dy * c - dx * s) * k;
      uint16_t *const row = ROW(j);
      for (int i = i0; i < i1; i++, u += c * k, v -= s * k)
        if (u > x0 - 1 && u < x1 + 1 && v > y0 - 1 && v < y1 + 1) put(row + i, u - x0, v - y0);
    }
  }
};
template <class F> static void sampled(int w, int h, float x, float y, float scale, float turn, F get) {
  Turned(x, y, scale, turn).each(-w / 2.f, -h / 2.f, w / 2.f, h / 2.f, [&](uint16_t *to, float u, float v) {
    const int fu = (int)floorf((u - 0.5f) * 16), fv = (int)floorf((v - 0.5f) * 16), i = fu >> 4, j = fv >> 4, a = fu & 15, b = fv & 15;
    const int part[4] = {(16 - a) * (16 - b), a * (16 - b), (16 - a) * b, a * b};
    int sum = 0, r = 0, g = 0, bl = 0;
    for (int q = 0; q < 4; q++) {
      const int ii = i + (q & 1), jj = j + (q >> 1);
      if (!part[q] || ii < 0 || jj < 0 || ii >= w || jj >= h) continue;
      uint16_t c;
      const int o = part[q] * get(jj * w + ii, c);
      if (!o) continue;
      sum += o >> 4, r += (c >> 11) * (o >> 4), g += (c >> 5 & 63) * (o >> 4), bl += (c & 31) * (o >> 4);
    }
    const int k = sum >> 4;
    if (!sum || !k) return;
    const uint16_t c = min(31, (r + sum / 2) / sum) << 11 | min(63, (g + sum / 2) / sum) << 5 | min(31, (bl + sum / 2) / sum);
    *to = mix565(*to, c >> 8 | c << 8, k + (k >> 7));
  });
}
static void image_turned(const uint8_t *p, float x, float y, float scale, float turn) {
  const int w = get16(p + 4), h = get16(p + 6);
  const uint8_t *const px = p + 12, *const al = p[8] ? px + w * h * 2 : nullptr;
  sampled(w, h, x, y, scale, turn, [&](int n, uint16_t &c) { return c = px[n * 2] << 8 | px[n * 2 + 1], al ? al[n] : 255; });
}
static void text_turned(const Font &f, const char *s, float x, float y, uint32_t c, int align, float k, float turn) {
  const uint16_t ink = rgb(c);
  float at = align == LEFT ? 0 : align == CENTER ? -text_w(f, s) / 2.f : -text_w(f, s);
  const float top = -(f.base - f.cap / 2.f);
  const Turned t(x, y, k, turn);
  while (*s) {
    const Glyph *const g = glyph(f, utf8_next(s));
    if (!g) continue;
    const float gx = at + g->dx;
    at += g->adv;
    if (!g->w) continue;
    const uint8_t *const bits = f.bits + g->at;
    const int w = g->w, h = f.h;
    auto dot = [&](int i, int j) -> int {
      if (i < 0 || j < 0 || i >= w || j >= h) return 0;
      const int n = j * w + i;
      return n & 1 ? bits[n >> 1] & 15 : bits[n >> 1] >> 4;
    };
    t.each(gx, top, gx + w, top + h, [&](uint16_t *to, float u, float v) {
      const int fu = (int)floorf((u - 0.5f) * 16), fv = (int)floorf((v - 0.5f) * 16), i = fu >> 4, j = fv >> 4, a = fu & 15, b = fv & 15;
      const int m = (dot(i, j) * (16 - a) + dot(i + 1, j) * a) * (16 - b) + (dot(i, j + 1) * (16 - a) + dot(i + 1, j + 1) * a) * b;
      if (m >= 3712) *to = ink;
      else if (m > 128) *to = blend(*to, ink, (m + 128) >> 8);
    });
  }
}

template <class F> static void layer(F draw, float dx, float dy, float k, float alpha, float corner) {
  uint16_t *const from = fx_mem(FX_LAYER);
  const int a = lroundf(constrain(alpha, 0.0f, 1.0f) * 256);
  if (!from || !a || k < 0.05f) return;
  const float cx = LCD_W / 2.f, cy = LCD_H / 2.f, z = 1 / k;
  const float left = cx + dx - cx * k, right = cx + dx + cx * k, top = cy + dy - cy * k, bottom = cy + dy + cy * k, r = corner;
  const int y0 = max(clip0, (int)ceilf(top - 0.5f)), y1 = min(clip1, (int)ceilf(bottom - 0.5f));
  if (y0 >= y1 || right <= 0 || left >= LCD_W) return;
  auto row_of = [&](int j) { return constrain((int)((j + 0.5f - top) * z), 0, LCD_H - 1); };
  uint16_t *const own = fb;
  const int was0 = clip0, was1 = clip1;
  fb = from, clip0 = row_of(y0), clip1 = row_of(y1 - 1) + 1;
  draw();
  const int from0 = clip0;
  fb = own, clip0 = was0, clip1 = was1;
  for (int j = y0; j < y1; j++) {
    const float in = fminf(j + 0.5f - top, bottom - j - 0.5f), cut = in < r ? r - sqrtf(fmaxf(0, r * r - (r - in) * (r - in))) : 0;
    const int i0 = max(0, (int)ceilf(left + cut - 0.5f)), i1 = min(LCD_W, (int)ceilf(right - cut - 0.5f));
    if (i0 >= i1) continue;
    const uint16_t *const src = from + (row_of(j) - from0) * LCD_W;
    uint16_t *const row = ROW(j);
    const int32_t step = (int32_t)(z * 65536);
    int32_t u = (int32_t)((i0 + 0.5f - left) * z * 65536);
    if (k == 1 && a >= 256) {
      memcpy(row + i0, src + min(LCD_W - (i1 - i0), (int)(u >> 16)), (i1 - i0) * 2);
      continue;
    }
    for (int i = i0; i < i1; i++, u += step) {
      const uint16_t v = src[min(LCD_W - 1, (int)(u >> 16))];
      row[i] = a >= 256 ? v : mix565(row[i], v, a);
    }
  }
}
#pragma GCC pop_options
