// shapes.h — what a package's script leaves: a list of shapes. The script never touches the screen: loop() draws the list
// band by band, as everything else, however often it wants, without the script.
#pragma once
#include "draw.h"
#include "pack.h"

#define SHAPES_MAX 512
#define SHAPES_TEXT 4096        // the bytes of all the words
#define SHAPES_COST 1500000     // the work of drawing it, about a pixel tested each: a list over it is refused, so that no
                                // package can make a frame long (the screen filled once: 26 thousand; Dial: ~90)
enum ShapeKind : uint8_t { SH_RECT, SH_RING, SH_LINE, SH_TEXT, SH_IMAGE, SH_BT, SH_BATTERY };
struct Shape {
  uint8_t kind, a, b;     // text: the font, the align; the battery: a — the percent
  uint32_t c, c2;
  float x, y, x1, y1, r;  // rect: x y w h r; ring: x y - w r; line: x y x1 y1, r — half its width
  uint32_t at;            // text: in the list's words; an image: in the package
};
struct KeyZone { int8_t key; int16_t x, y, w, h; };  // where a tap presses a player's key
struct ShapeList {
  int n, text_n, keys_n;
  uint32_t cost;
  Shape s[SHAPES_MAX];
  char text[SHAPES_TEXT];
  KeyZone keys[4];
  void clear() { n = text_n = keys_n = 0, cost = 0; }
};

static const Font *const SHAPE_FONTS[] = {&f_small, &f_tile, &f_mid, &f_big, &f_clock, &f_dial};
static const char *const SHAPE_FONT_S[] = {"small", "tile", "mid", "big", "clock", "dial"};
#define SHAPE_FONT_N 6

// Icons, about 32 px, centred at x, y (here: the packages have these two as well)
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

// A picture of the package (checked when it was loaded: engine.h)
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

// The list into the band, moved by ox, oy
static void shapes_draw(const ShapeList &l, const uint8_t *pack, int ox = 0, int oy = 0) {
  for (int i = 0; i < l.n; i++) {
    const Shape &s = l.s[i];
    const int x = (int)s.x + ox, y = (int)s.y + oy;
    switch (s.kind) {
      case SH_RECT: rrect(x, y, (int)s.x1, (int)s.y1, (int)s.r, s.c); break;
      case SH_RING: ring(x, y, (int)s.r, (int)s.y1, s.c, s.c2); break;
      case SH_LINE: stroke(s.x + ox, s.y + oy, s.x1 + ox, s.y1 + oy, s.r, s.c); break;
      case SH_TEXT: text(*SHAPE_FONTS[s.a], l.text + s.at, x, y, s.c, s.b); break;
      case SH_IMAGE: image(pack + s.at, x, y); break;
      case SH_BT: icon_bt(x, y, s.c); break;
      case SH_BATTERY: icon_battery(x, y, (int8_t)s.a, s.c, s.c2); break;
    }
  }
}
