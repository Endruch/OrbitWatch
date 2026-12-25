#include "host.h"
uint32_t T = 1000; bool quiet = true; Ser Serial;
static void store_quiet() {}
int main(int c, char **v) {
  Bytes p = load(v[1]);
  uint8_t *b = (uint8_t *)psram(p.size());
  memcpy(b, p.data(), p.size());
  Style *st = nullptr;
  if (c > 6) {
    const Bytes q = load(v[6]);
    st = (Style *)psram(sizeof(Style));
    if (!style_read(q.data(), q.size(), *st)) return puts("bad style"), 1;
  }
  char err[80] = "";
  Runtime *r = rt_open(b, p.size(), err, sizeof err, nullptr, st);
  if (!r) return puts(err), 1;
  const bool mini = atoi(v[5]);
  const FaceState s = {2026, (int8_t)atoi(v[3]), (int8_t)atoi(v[4]), 37, 5, 25, 11, 64, 0, 1, 1, BT_S_CONNECTED};
  static ShapeList l;
  if (!rt_run(r, s, &l, mini, err, sizeof err)) return puts(err), 1;
  static uint16_t frame[LCD_W * LCD_H];
  fb = frame, clip0 = 0, clip1 = LCD_H;
  shapes_draw(l, r->blob, mini ? 205 : 0, mini ? 251 : 0);
  FILE *f = fopen(v[2], "wb");
  fprintf(f, "P6\n%d %d\n255\n", LCD_W, LCD_H);
  for (uint16_t x : frame) x = x >> 8 | x << 8, fputc((x >> 11) << 3, f), fputc((x >> 5 & 63) << 2, f), fputc((x & 31) << 3, f);
  fclose(f);
  for (int i = 0; i < r->parts_n; i++) printf("part %s %d %d %d %d %d\n", r->parts[i].name, r->parts[i].drawn, (int)r->parts[i].x0, (int)r->parts[i].y0, (int)r->parts[i].x1, (int)r->parts[i].y1);
  for (int i = 0; i < r->colors_n; i++) printf("color %s %06X %06X\n", r->colors[i].name, r->colors[i].own, r->colors[i].now);
  printf("shapes %d work %u\n", l.n, l.cost);
  rt_close(r);
}
