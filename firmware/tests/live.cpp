#include "host.h"
#include "OrbitWatch.ino"
#include <fcntl.h>
uint32_t T = 1000; bool quiet = true; Ser Serial; GP GPIO; void (*btn_cb)();
int digitalRead(int) { return 0; }
static uint16_t scr[LCD_W * LCD_H]; static int wy;
int spi_device_polling_transmit(int, spi_transaction_t *t) { if (((t->addr >> 8) & 255) == 0x2B) wy = t->tx_data[0] << 8 | t->tx_data[1]; return 0; }
int spi_device_queue_trans(int, spi_transaction_t *t, uint32_t) { int n = t->length / 16; memcpy(scr + wy * LCD_W, t->tx_buffer, n * 2); wy += n / LCD_W; return 0; }
static uint32_t wall() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static uint32_t wall_0;
static char line[LINE_MAX_];
static void step() {
  loop();
  while ((int32_t)(T - (wall() - wall_0)) > 0) usleep(1000);
  for (Bytes &b : sent) write(1, line, line_make(b.data(), b.size(), line));
  sent.clear();
}
static uint8_t id;
static void drag_(int x0, int y0, int x1, int y1, int ms) {
  id++; const uint32_t t0 = T; tp_now = {T_NONE, id, (int16_t)x0, (int16_t)y0, T}, tp_send(T_DOWN, id, x0, y0, T);
  while ((int)(T - t0) < ms) { step(); const float k = min(1.f, (T - t0) / (float)ms); tp_now = {T_NONE, id, (int16_t)(x0 + (x1 - x0) * k), (int16_t)(y0 + (y1 - y0) * k), T}; }
  tp_send(T_UP, id, x1, y1, T); if (abs(x1 - x0) <= 10 && abs(y1 - y0) <= 10 && T - t0 < 400) tp_send(T_TAP, id, x0, y0, T);
}
static void order(char *s) {
  int a, b, x, y, ms; char f[300];
  if (sscanf(s, "tap %d %d", &a, &b) == 2) drag_(a, b, a, b, 60);
  else if (sscanf(s, "drag %d %d %d %d %d", &a, &b, &x, &y, &ms) == 5) drag_(a, b, x, y, ms);
  else if (!strcmp(s, "palm")) tp_send(T_PALM, ++id, 0, 0, T);
  else if (sscanf(s, "shot %299s", f) == 1) {
    FILE *o = fopen(f, "wb"); fprintf(o, "P6 %d %d 255\n", LCD_W, LCD_H);
    for (auto p : scr) { p = p >> 8 | p << 8; uint8_t c[3] = {(uint8_t)((p >> 11) << 3), (uint8_t)((p >> 5 & 63) << 2), (uint8_t)((p & 31) << 3)}; fwrite(c, 1, 3, o); }
    fclose(o);
    dprintf(1, "shot %s: view %d screen %d notes %d pics %d\n", f, view, screen, notes_n, pics_n);
  }
}
int main(int c, char **v) {
  snprintf(store_dir, sizeof store_dir, "%s", v[1]), on_restart = [] {};
  setup(), faces_ready = true, store_start(""), bat_pct = 87, st = CONNECTED, set.sleep = 5;
  setenv("TZ", "UTC", 1), tzset(), wall_0 = wall() - T;
  fcntl(0, F_SETFL, fcntl(0, F_GETFL) | O_NONBLOCK);
  std::string in; uint8_t f[FRAME_MAX + 2], out[FRAME_MAX];
  for (;;) {
    char b[4096]; const ssize_t got = read(0, b, sizeof b);
    if (!got) return 0;
    if (got > 0) in.append(b, got);
    for (size_t e; (e = in.find('\n')) != std::string::npos; in.erase(0, e + 1)) {
      std::string s = in.substr(0, e);
      if (s.empty()) continue;
      if (s[0] != '@') { order(s.data()); continue; }
      const size_t k = line_read(s.data() + 1, s.size() - 1, f);
      if (!k) continue;
      const size_t m = calls_op(f[0]) ? calls_handle(CH_BLE, f, k, out) : time_op(f[0]) ? time_handle(CH_BLE, f, k, out) : lang_op(f[0]) ? lang_handle(CH_BLE, f, k, out) : notes_op(f[0]) ? notes_handle(CH_BLE, f, k, out) : player_op(f[0]) ? player_handle(CH_BLE, f, k, out) : store_handle(f, k, out);
      if (m) write(1, line, line_make(out, m, line));
    }
    step();
  }
}
