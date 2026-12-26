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
static std::string pk;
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
static bool put(const char *id) {
  const Bytes b = load(pk + "/" + id + ".owp");
  Bytes q{OP_BEGIN, 1, K_THEME}; uint8_t o[FRAME_MAX], h[36]; put32(h, b.size()), sha256(b.data(), b.size(), h + 4);
  q.insert(q.end(), h, h + 36), q.push_back(strlen(id)), q.insert(q.end(), id, id + strlen(id));
  if (store_handle(q.data(), q.size(), o), o[2]) return false;
  for (uint32_t at = 0; at < b.size(); at = get32(o + 3)) {
    Bytes d{OP_DATA, 2, 0, 0, 0, 0}; put32(&d[2], at), d.insert(d.end(), b.begin() + at, b.begin() + min<size_t>(b.size(), at + 200));
    if (store_handle(d.data(), d.size(), o), o[2]) return false;
  }
  const uint8_t f[2] = {OP_FINISH, 3};
  return store_handle(f, 2, o), !o[2];
}
static bool worn(const char *id, uint32_t acc) { return !strcmp(theme_now.id, id) && pal[TH_ACC] == acc; }
static bool seen(uint32_t c) { const uint16_t v = ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F); return std::count(scr, scr + LCD_W * LCD_H, (uint16_t)(v >> 8 | v << 8)) > 500; }

int main(int, char **v) {
  out_dir = v[1], pk = v[2], host_dir(), on_restart = [] {};
  setup(), store_start(""), set.sleep = 5, st = CONNECTED, run(100);
  for (int i = 0; i < THEME_COLORS; i++) CK(pal[i] == THEME_OWN[i]);
  CK(worn("", 0x4C8DFF));
  go(W_SETTINGS), run(400); CK(seen(0x1E3358) && seen(0x1C1E22)); shot("theme_own");
  CK(put("theme-tide")); run(100); CK(worn("theme-tide", 0x3CC8B4) && seen(0x164840) && seen(0x14211F) && !seen(0x1C1E22)); shot("theme_tide");
  go(W_DISPLAY), run(400), shot("theme_display", false); CK(seen(0x3CC8B4) && !seen(0x4C8DFF));
  face_now(), sheet_set(apps, LCD_H, true), run(100), shot("theme_apps", false); CK(seen(0x0B1312));
  theme_begin(); CK(worn("theme-tide", 0x3CC8B4));
  CK(put("theme-tide") && !theme_changed);
  for (const char *n : {"orbit", "ember", "taiga", "peony", "dusk", "mono"}) CK(put((std::string("theme-") + n).c_str()));
  run(50); CK(worn("theme-mono", 0x8E99A6) && themes_n == 7);
  face_ask(OP_USE, "theme-tide"), run(50); CK(worn("theme-tide", 0x3CC8B4));
  sheet_set(apps, 0, true), go(W_SETTINGS), run(400); face_ask(OP_REMOVE, "theme-tide"), run(100); CK(worn("", 0x4C8DFF) && seen(0x1E3358) && !seen(0x164840) && themes_n == 6);
  face_ask(OP_USE, "theme-orbit"), run(50); CK(worn("theme-orbit", 0x4C8DFF) && !pal[TH_BG] && !pal[TH_SHADE] && theme_has);
  Preferences::bytes["theme"] = "short", theme_begin(); CK(worn("", 0x4C8DFF));
  host_wipe(), printf("themes: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
