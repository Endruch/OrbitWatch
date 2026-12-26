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
static int level = -1, off_cmds;
int spi_device_polling_transmit(int, spi_transaction_t *t) { const int c = (t->addr >> 8) & 255; if (c == 0x51) level = t->tx_data[0]; off_cmds += c == 0x10 || c == 0x28; if (((t->addr >> 8) & 255) == 0x2B) wy = t->tx_data[0] << 8 | t->tx_data[1]; return 0; }
int spi_device_queue_trans(int, spi_transaction_t *t, uint32_t) { int n = t->length / 16; memcpy(scr + wy * LCD_W, t->tx_buffer, n * 2); wy += n / LCD_W; return 0; }
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) fails++, printf("FAIL line %d: %s (view %d screen %d level %d)\n", __LINE__, #c, view, screen, level); } while (0)
static void run(int ms) { uint32_t e = T + ms; while ((int32_t)(e - T) > 0) loop(); }
static uint8_t id;
static void tap(int x, int y) {
  id++, tp_now = {T_NONE, id, (int16_t)x, (int16_t)y, T}, tp_send(T_DOWN, id, x, y, T), run(60);
  tp_send(T_UP, id, x, y, T), tp_send(T_TAP, id, x, y, T), run(700);
}
static const char *out_dir;
static void shot(const char *n, bool corners = true) {
  run(50);
  char f[300]; snprintf(f, sizeof f, "%s/%s.ppm", out_dir, n); FILE *o = fopen(f, "wb"); fprintf(o, "P6 %d %d 255\n", LCD_W, LCD_H);
  for (auto p : scr) { p = p >> 8 | p << 8; uint8_t c[3] = {(uint8_t)((p >> 11) << 3), (uint8_t)((p >> 5 & 63) << 2), (uint8_t)((p & 31) << 3)}; fwrite(c, 1, 3, o); } fclose(o);
  int bad = 0;
  for (int y = 0; y < LCD_H; y++) for (int x = 0; x < LCD_W; x++) {
    const float dx = max(0.f, max(114 - x - .5f, x + .5f - (LCD_W - 114))), dy = max(0.f, max(114 - y - .5f, y + .5f - (LCD_H - 114)));
    if (dx * dx + dy * dy > 114 * 114 && scr[y * LCD_W + x]) bad++;
  }
  checks++; if (corners && bad) fails++, printf("FAIL %s: %d pixels past the round corners\n", n, bad);
}
static uint16_t was[LCD_W * LCD_H];
static void keep() { memcpy(was, scr, sizeof scr); }
static bool same() { return !memcmp(was, scr, sizeof scr); }
static void palm() { tp_send(T_PALM, ++id, 0, 0, T), run(400); }
static void minute(int m, int s) { tm t = clock_now(); t.tm_hour = 10, t.tm_min = m, t.tm_sec = s, clock_set(t), run(50); }
static void swipe(int y0, int y1) {
  id++; const uint32_t t0 = T; tp_now = {T_NONE, id, 205, (int16_t)y0, T}, tp_send(T_DOWN, id, 205, y0, T);
  while (T - t0 < 200) loop(), tp_now = {T_NONE, id, 205, (int16_t)(y0 + (y1 - y0) * (int)min<uint32_t>(200, T - t0) / 200), T};
  tp_send(T_UP, id, 205, y1, T), run(700);
}
static void plug(bool in) { bat_usb = in; }

int main(int, char **v) {
  out_dir = v[1], host_dir(), on_restart = [] {};
  setup(), faces_ready = true, store_start(""), set.sync = false, bat_pct = 87, set.sleep = 0, active_ms = T, run(300);
  CK(!set.aod); run(11000); CK(screen == ASLEEP && off_cmds == 2 && level == 0); tap(200, 200); CK(screen == AWAKE && level == 200);

  go(W_SETTINGS), run(20), tap(110, 160); CK(view == W_DISPLAY && scroll == 0); shot("display", false);
  tap(330, 425); CK(set.aod && Preferences::kept["aod"] && set.palm); shot("display_on", false);
  swipe(350, 250); CK(view == W_DISPLAY && scroll == 60); shot("display_end");
  tap(330, 440); CK(!set.palm); tap(330, 440); CK(set.palm); tap(330, 365); CK(!set.aod); tap(330, 365); CK(set.aod);
  tap(60, 220); CK(set.sleep == 0); tap(150, 110); CK(bright_level() == 1 && level == 110); tap(250, 110); CK(bright_level() == 2 && level == 200 && view == W_DISPLAY);
  { set = {}, settings_load(); CK(set.aod && set.palm); } set.sync = false, set.sleep = 0;
  off_cmds = 0;

  minute(8, 20), set.secs = true, run(50); active_ms = T;
  run(10250); CK(screen == FADING && view == W_DISPLAY && level < 30);
  run(400); CK(screen == AMBIENT && view == HOME && level == 24 && !off_cmds); shot("aod_plain");
  { FaceState s = face_state(); CK(!s.secs && !s.sec); }
  keep(), run(20000); CK(same() && screen == AMBIENT);
  run(20000); CK(!same() && face_state().min == 9); keep(), run(5000); CK(same());
  palm(); CK(screen == AMBIENT); tap(205, 20); CK(screen == AWAKE && level == 200 && view == HOME && !out(notes)); CK(face_state().secs);

  go(W_CLOCK), run(50); palm(); CK(screen == AMBIENT && view == HOME && level == 24); tap(200, 200); CK(screen == AWAKE && view == HOME);
  sleep_now(), run(200); CK(screen == FADING && level > 24 && level < 200); tap(200, 200); CK(screen == AWAKE && level == 200 && aod_k == 0);
  go(W_CLOCK), sleep_now(), run(350); CK(screen == FADING && view == HOME); wake(), run(20), sleep_now(), run(100); CK(level > 100); run(500); CK(screen == AMBIENT && level == 24);
  plug(true), run(200); CK(charge_on && screen == AWAKE && level == 200); run(5600); CK(!charge_on && screen == AMBIENT && level == 24); plug(false), run(200); CK(screen == AMBIENT);
  st = CONFIRM, run(100); CK(screen == AWAKE); st = WAITING, run(50);
  set.light = 50, lcd_brightness(50), sleep_now(), run(600); CK(level == 24); tap(200, 200); CK(level == 50);
  set.aod = false, palm(); CK(screen == ASLEEP && off_cmds == 2); tap(200, 200); CK(screen == AWAKE);
  set.aod = true;

  {
    for (const char *f : {"digital", "dial", "orbit"}) {
      const Bytes b = load(std::string(v[2]) + "/" + f + ".owp"); Pack k; Manifest m; CK(!pack_head(b.data(), b.size(), b.size(), k, m));
      Bytes q{OP_BEGIN, 1, m.app}; uint8_t o[FRAME_MAX], h[36]; put32(h, b.size()), sha256(b.data(), b.size(), h + 4);
      q.insert(q.end(), h, h + 36), q.push_back(strlen(m.id)), q.insert(q.end(), m.id, m.id + strlen(m.id)), store_handle(q.data(), q.size(), o);
      for (size_t at = 0; at < b.size(); at += 200) { Bytes d{OP_DATA, 1, 0, 0, 0, 0}; put32(&d[2], at); d.insert(d.end(), b.begin() + at, b.begin() + min(b.size(), at + 200)); store_handle(d.data(), d.size(), o); }
      const uint8_t fin[2] = {OP_FINISH, 1}; store_handle(fin, 2, o); CK(!o[2] && !strcmp(face_cur, f));
      for (int k8 = 0; k8 < 8; k8++) {
        minute(k8 + 1, 5), wake(), run(100), keep(), sleep_now(), run(700); CK(screen == AMBIENT && !same());
        char n[24]; snprintf(n, sizeof n, "aod_%s%d", f, k8); shot(n); keep(), run(30000); CK(same());
        tap(200, 200); CK(screen == AWAKE);
      }
    }
  }
  host_wipe();
  printf("aod: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
