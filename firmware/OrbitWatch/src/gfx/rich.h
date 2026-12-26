#pragma once
#include "draw.h"

#define PIC_MARK 0xE000
#define RICH_PICS 64
#define PIC_H 30

struct Pic { uint8_t w, h, color, rest; uint8_t px[]; };
struct PicRef { uint32_t id; uint8_t w; };
struct Rich { int n; PicRef v[RICH_PICS]; };
struct Line { uint16_t at, n; bool more; };

static const Pic *(*pic_get)(uint32_t id);

static size_t pic_size(int w, int h, bool color) { return sizeof(Pic) + (color ? w * h * 2 : 0) + (w * h + 1) / 2; }
static void pic_draw(const Pic &p, int x, int y, uint32_t c) {
  x += draw_dx;
  const uint16_t v = rgb(c);
  const int n = p.w * p.h, i0 = max(0, -x), i1 = min((int)p.w, LCD_W - x);
  const uint8_t *const alpha = p.px + (p.color ? n * 2 : 0);
  for (int j = max(0, clip0 - y); j < min((int)p.h, clip1 - y); j++) {
    uint16_t *const row = ROW(y + j) + x;
    for (int i = i0; i < i1; i++) {
      const int k = j * p.w + i, a = k & 1 ? alpha[k >> 1] & 15 : alpha[k >> 1] >> 4;
      if (!a) continue;
      uint16_t fg = v;
      if (p.color) memcpy(&fg, p.px + k * 2, 2);
      row[i] = a == 15 ? fg : blend(row[i], fg, a + 1);
    }
  }
}

static int rich_adv(const Font &f, const Rich &r, uint32_t c) {
  if (c >= PIC_MARK && c < PIC_MARK + (uint32_t)r.n) return r.v[c - PIC_MARK].w;
  const Glyph *const g = glyph(f, c);
  return g ? g->adv : 0;
}
static int rich_w(const Font &f, const Rich &r, const char *s, size_t n) {
  int w = 0;
  for (const char *const end = s + n; s < end;) w += rich_adv(f, r, utf8_next(s));
  return w;
}
static int rich_lines(const Font &f, const Rich &r, const char *s, int room, Line *out, int most) {
  const int tail = text_w(f, "…");
  int n = 0;
  const char *p = s;
  while (*p && n < most) {
    const char *const start = p, *gap = nullptr, *after = nullptr, *fits = p;
    const bool last = n == most - 1;
    int w = 0;
    bool full = false;
    while (*p && *p != '\n') {
      const char *const was = p;
      const uint32_t c = utf8_next(p);
      if (c == ' ') gap = was, after = p;
      else if (c >= PIC_MARK && c < PIC_MARK + RICH_PICS && was > start && (!after || was > after)) gap = after = was;
      w += rich_adv(f, r, c);
      if (w + tail <= room) fits = p;
      if (w > room && c != ' ') {
        full = true, p = was;
        break;
      }
    }
    const char *end = p;
    bool more = false;
    if (full && !last) {
      if (gap && gap > start) end = gap, p = after;
      else if (p == start) utf8_next(p), end = p;
    } else if (*p == '\n') p++;
    if (last) {
      const char *q = p;
      while (*q == ' ' || *q == '\n') q++;
      more = *q;
      if (more) end = min(end, fits);
    }
    while (end > start && end[-1] == ' ') end--;
    out[n++] = {(uint16_t)(start - s), (uint16_t)(end - start), more};
    if (full && !last)
      while (*p == ' ') p++;
  }
  return n;
}
static void rich_line(const Font &f, const Rich &r, const char *s, const Line &l, int x, int y, uint32_t c) {
  if (y + PIC_H < clip0 || y - PIC_H >= clip1) return;
  char run[128];
  size_t n = 0;
  auto flush = [&] {
    if (!n) return;
    run[n] = 0, text(f, run, x, y, c, LEFT), x += text_w(f, run), n = 0;
  };
  const char *p = s + l.at, *const end = p + l.n;
  while (p < end) {
    const char *const was = p;
    const uint32_t k = utf8_next(p);
    if (k >= PIC_MARK && k < PIC_MARK + (uint32_t)r.n) {
      flush();
      const PicRef &q = r.v[k - PIC_MARK];
      if (const Pic *pic = pic_get ? pic_get(q.id) : nullptr) pic_draw(*pic, x, y - pic->h / 2, c);
      x += q.w;
      continue;
    }
    if (n + (p - was) >= sizeof run) flush();
    memcpy(run + n, was, p - was), n += p - was;
  }
  flush();
  if (l.more) text(f, "…", x, y, c, LEFT);
}
