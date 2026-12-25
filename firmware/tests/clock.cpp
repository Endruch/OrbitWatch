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
static void shot(const char *n) {
  run(50);
  char f[300]; snprintf(f, sizeof f, "%s/%s.ppm", out_dir, n); FILE *o = fopen(f, "wb"); fprintf(o, "P6 %d %d 255\n", LCD_W, LCD_H);
  for (auto p : scr) { p = p >> 8 | p << 8; uint8_t c[3] = {(uint8_t)((p >> 11) << 3), (uint8_t)((p >> 5 & 63) << 2), (uint8_t)((p & 31) << 3)}; fwrite(c, 1, 3, o); } fclose(o);
  int bad = 0;
  for (int y = 0; y < LCD_H; y++) for (int x = 0; x < LCD_W; x++) {
    const float dx = max(0.f, max(114 - x - .5f, x + .5f - (LCD_W - 114))), dy = max(0.f, max(114 - y - .5f, y + .5f - (LCD_H - 114)));
    if (dx * dx + dy * dy > 114 * 114 && scr[y * LCD_W + x]) bad++;
  }
  checks++; if (bad) fails++, printf("FAIL %s: %d pixels past the round corners\n", n, bad);
}
static uint8_t ans[FRAME_MAX];
static int give(uint8_t ch, uint32_t s, uint16_t ms, int cut = 0) {
  uint8_t b[8] = {OP_TIME, 7}; put32(b + 2, s), b[6] = ms, b[7] = ms >> 8;
  if (time_handle(ch, b, 8 - cut, ans) < 3 || ans[0] != (OP_TIME | 0x80) || ans[1] != 7) return -1;
  return ans[2] ? 100 + ans[2] : ans[3];
}
static int asks() { int n = 0; for (Bytes &b : sent) n += b.size() == 2 && b[0] == OP_TIME_ASK && !b[1]; sent.clear(); return n; }
#define AT(s, ms) (llabs(sim_us() - ((s) * 1000000LL + (ms) * 1000LL)) < 2000)

int main(int, char **v) {
  out_dir = v[1], host_dir(), on_restart = [] {};
  const uint32_t S = 1798219532;
  air_up = false;
  setup(), set.sleep = 5, run(100);
  CK(set.sync && asks() == 0);
  CK(give(CH_USB, S, 640) == 1 && AT(S, 640) && clock_now().tm_hour == 17 && clock_now().tm_min == 25);
  { RtcRegs r; CK(xQueueReceive(rtc_q, &r, 0) || !bus_task); }
  CK(give(CH_USB, TIME_FROM - 1, 0) == 100 + ST_BAD_REQUEST && give(CH_USB, TIME_TO, 0) == 100 + ST_BAD_REQUEST);
  CK(give(CH_USB, S, 1000) == 100 + ST_BAD_REQUEST && give(CH_USB, S, 0, 1) == 100 + ST_BAD_REQUEST && AT(S, 640));
  CK(give(CH_BLE, S + 50, 0) == -1 && AT(S, 640));

  cts_asked = 0, air_up = true, run(2900); CK(!asks() && !cts_asked);
  run(200); CK(asks() == 1 && cts_asked == 1);
  run(60000); CK(!asks());
  CK(give(CH_BLE, S + 5000, 0) == 1 && AT(S + 5000, 0));
  T += TIME_EVERY_MS - 60000, run(200); CK(asks() == 1 && cts_asked == 2);
  air_up = false, run(100), air_up = true, run(3200); CK(asks() == 1);

  go(W_SETTINGS), run(20), tap(110, 320); CK(view == W_CLOCK);
  time_synced = 0, redraw = true; shot("clock_sync_none");
  give(CH_BLE, S, 0); shot("clock_sync");
  set.h24 = false; give(CH_BLE, 1798219532 + 86400 * 3 + 5 * 3600, 0); shot("clock_sync_12"); set.h24 = true;
  tap(205, 365); CK(view == W_CLOCK); tap(205, 440); CK(view == W_CLOCK);
  asks(), tap(330, 140); CK(!set.sync && !Preferences::kept["sync"]); shot("clock_hand");
  const long long was = sim_off;
  CK(give(CH_BLE, S + 9999, 0) == 0 && sim_off == was);
  run(4000); CK(!asks());
  tap(205, 365); CK(view == W_TIME); shot("clock_time");
  const int h = clock_now().tm_hour; tap(358, 140); CK(clock_now().tm_hour == (h + 1) % 24);
  const int m = clock_now().tm_min; tap(222, 215); CK(clock_now().tm_min == (m + 59) % 60);
  tap(60, 72); CK(view == W_CLOCK); tap(205, 440); CK(view == W_DATE); tap(60, 72); CK(view == W_CLOCK);
  tap(330, 140); CK(set.sync); run(3100); CK(asks() == 1);
  CK(give(CH_BLE, S, 0) == 1 && AT(S, 0));
  tap(330, 215); CK(!set.h24); tap(330, 290); CK(set.secs);
  { set = {}, settings_load(); CK(set.sync && !set.h24 && set.secs); }
  host_wipe();
  printf("clock: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
