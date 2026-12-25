#include <Arduino.h>
#include <sys/time.h>
#include <time.h>
#include <ctime>
static long long sim_off;
static long long sim_us();
static int sim_get(timeval *tv, void *) { long long u = sim_us(); tv->tv_sec = u / 1000000, tv->tv_usec = u % 1000000; return 0; }
static int sim_set(const timeval *tv, void *);
static time_t sim_time(time_t *) { return sim_us() / 1000000; }
#define gettimeofday sim_get
#define settimeofday sim_set
#define time sim_time
#include "host.h"
#include "OrbitWatch.ino"
#undef time
uint32_t T = 100000; bool quiet = true; Ser Serial; GP GPIO; void (*btn_cb)();
static long long sim_us() { return sim_off + (long long)T * 1000; }
static int sim_set(const timeval *tv, void *) { sim_off = tv->tv_sec * 1000000LL + tv->tv_usec - (long long)T * 1000; return 0; }
int digitalRead(int) { return 0; }
static uint16_t scr[LCD_W * LCD_H]; static int wy;
int spi_device_polling_transmit(int, spi_transaction_t *t) { if (((t->addr >> 8) & 255) == 0x2B) wy = t->tx_data[0] << 8 | t->tx_data[1]; return 0; }
int spi_device_queue_trans(int, spi_transaction_t *t, uint32_t) { int n = t->length / 16; memcpy(scr + wy * LCD_W, t->tx_buffer, n * 2); wy += n / LCD_W; return 0; }
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) fails++, printf("FAIL line %d: %s (view %d)\n", __LINE__, #c, view); } while (0)
static void run(int ms) { uint32_t e = T + ms; while ((int32_t)(e - T) > 0) loop(); }
static uint8_t id;
static void tap(int x, int y) {
  id++, tp_now = {T_NONE, id, (int16_t)x, (int16_t)y, T}, tp_send(T_DOWN, id, x, y, T), run(60);
  tp_send(T_UP, id, x, y, T), tp_send(T_TAP, id, x, y, T), run(700);
}
static const char *out_dir;
static void shot(const char *n, bool round = true) {
  run(50);
  char f[300]; snprintf(f, sizeof f, "%s/%s.ppm", out_dir, n); FILE *o = fopen(f, "wb"); fprintf(o, "P6 %d %d 255\n", LCD_W, LCD_H);
  for (auto p : scr) { p = p >> 8 | p << 8; uint8_t c[3] = {(uint8_t)((p >> 11) << 3), (uint8_t)((p >> 5 & 63) << 2), (uint8_t)((p & 31) << 3)}; fwrite(c, 1, 3, o); } fclose(o);
  if (!round) return;
  int bad = 0;
  for (int y = 0; y < LCD_H; y++) for (int x = 0; x < LCD_W; x++) {
    const float dx = max(0.f, max(114 - x - .5f, x + .5f - (LCD_W - 114))), dy = max(0.f, max(114 - y - .5f, y + .5f - (LCD_H - 114)));
    if (dx * dx + dy * dy > 114 * 114 && scr[y * LCD_W + x]) bad++;
  }
  checks++; if (bad) fails++, printf("FAIL %s: %d pixels past the round corners\n", n, bad);
}
static uint8_t ans[FRAME_MAX]; static size_t ans_n;
static int give(uint8_t ch, Bytes b) { ans_n = theme_handle(ch, b.data(), b.size(), ans); return ans_n < 3 || ans[0] != (b[0] | 0x80) || ans[1] != b[1] ? -1 : ans[2]; }
static Bytes with(const char *id, std::vector<uint32_t> c) {
  Bytes b{OP_THEME_SET, 5, (uint8_t)strlen(id)};
  b.insert(b.end(), id, id + strlen(id)), b.push_back(c.size());
  for (uint32_t v : c) b.push_back(v >> 16), b.push_back(v >> 8), b.push_back(v);
  return b;
}
static bool kept_is(const char *id, uint32_t acc) {
  if (give(CH_USB, {OP_THEME, 6}) != 0 || ans[3] != THEME_VERSION || ans[4] != strlen(id) || memcmp(ans + 5, id, ans[4])) return false;
  const uint8_t *p = ans + 5 + ans[4];
  return *p == THEME_COLORS && ans_n == 6 + strlen(id) + 24 && (uint32_t)(p[19] << 16 | p[20] << 8 | p[21]) == acc;
}
static bool seen(uint32_t c) { const uint16_t v = ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F); return std::count(scr, scr + LCD_W * LCD_H, (uint16_t)(v >> 8 | v << 8)) > 500; }

int main(int, char **v) {
  out_dir = v[1], host_dir(), on_restart = [] {};
  setup(), set.sleep = 5, st = CONNECTED, run(100);
  const std::vector<uint32_t> tide = {0x000000, 0x14211F, 0x0B1312, 0x2E403D, 0xFFFFFF, 0x86A09B, 0x3CC8B4, 0x164840};
  for (int i = 0; i < THEME_COLORS; i++) CK(pal[i] == THEME_OWN[i]);
  CK(kept_is("", 0x4C8DFF));
  go(W_SETTINGS), run(400); CK(seen(0x1E3358) && seen(0x1C1E22)); shot("theme_own");
  CK(give(CH_USB, with("tide", tide)) == 0 && kept_is("tide", 0x3CC8B4));
  run(100); CK(seen(0x164840) && seen(0x14211F) && !seen(0x1C1E22)); shot("theme_tide");
  go(W_DISPLAY), run(400), shot("theme_display", false); CK(seen(0x3CC8B4) && !seen(0x4C8DFF));
  face_now(), sheet_set(apps, LCD_H, true), run(100), shot("theme_apps", false); CK(seen(0x0B1312));
  theme_begin(); CK(kept_is("tide", 0x3CC8B4) && pal[TH_ACC] == 0x3CC8B4);
  redraw = false; CK(give(CH_USB, with("tide", tide)) == 0 && !theme_changed);
  auto seven = tide; seven.pop_back();
  auto cut = with("tide", tide); cut.pop_back();
  CK(give(CH_USB, with("tide", seven)) == ST_BAD_REQUEST && give(CH_USB, cut) == ST_BAD_REQUEST);
  CK(give(CH_USB, with("", tide)) == ST_BAD_REQUEST && give(CH_USB, with("Bad id", tide)) == ST_BAD_REQUEST);
  CK(give(CH_USB, with("abcdefghijklmnopqrstuvwxy", tide)) == ST_BAD_REQUEST && give(CH_USB, {OP_THEME_SET, 1}) == ST_BAD_REQUEST);
  for (int i = 0; i < 20000; i++) {
    Bytes b{OP_THEME_SET, 1}; for (int k = rand() % 40; k > 0; k--) b.push_back(rand() % 4 ? rand() % 30 : rand());
    const int r = give(CH_USB, b); CK(r == ST_BAD_REQUEST || (b.size() == 4 && !b[2] && !b[3]) || (b.size() == 28u + b[2] && b[3 + b[2]] == 8));
  }
  CK(give(CH_USB, with("tide", tide)) == 0); run(50);
  air_up = false; CK(give(CH_BLE, with("ember", tide)) == -1); air_up = true;
  CK(give(CH_BLE, {OP_THEME_SET, 3, 0, 0}) == 0); run(100); CK(kept_is("", 0x4C8DFF) && pal[TH_TINT] == 0x1E3358);
  Preferences::bytes["theme"] = "short", theme_begin(); CK(kept_is("", 0x4C8DFF));
  host_wipe(), printf("themes: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
