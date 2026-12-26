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
#define CK(c) do { checks++; if (!(c)) fails++, printf("FAIL line %d: %s (view %d grid %.1f theme %s)\n", __LINE__, #c, view, grid, theme_id()); } while (0)
static void run(int ms) { uint32_t e = T + ms; while ((int32_t)(e - T) > 0) loop(); }
static uint8_t id;
static void drag_(int x0, int y0, int x1, int y1, int ms, int stay = 0) {
  id++; const uint32_t t0 = T; tp_now = {T_NONE, id, (int16_t)x0, (int16_t)y0, T}, tp_send(T_DOWN, id, x0, y0, T);
  while ((int)(T - t0) < ms) { loop(); const float k = min(1.f, (T - t0) / (float)ms); tp_now = {T_NONE, id, (int16_t)(x0 + (x1 - x0) * k), (int16_t)(y0 + (y1 - y0) * k), T}; }
  run(stay), tp_send(T_UP, id, x1, y1, T);
  if (abs(x1 - x0) + abs(y1 - y0) < 10 && ms < 400) tp_send(T_TAP, id, x0, y0, T);
  run(900);
}
static void tap(int x, int y) { drag_(x, y, x, y, 60); }
static const char *out_dir, *tongue = "";
static void shot(const char *n) {
  run(50);
  char f[300]; snprintf(f, sizeof f, "%s/list_%s%s.ppm", out_dir, tongue, n); FILE *o = fopen(f, "wb"); fprintf(o, "P6 %d %d 255\n", LCD_W, LCD_H);
  for (auto p : scr) { p = p >> 8 | p << 8; uint8_t c[3] = {(uint8_t)((p >> 11) << 3), (uint8_t)((p >> 5 & 63) << 2), (uint8_t)((p & 31) << 3)}; fwrite(c, 1, 3, o); } fclose(o);
}
static uint8_t seq, ans[FRAME_MAX];
static int ask(uint8_t op, Bytes b = {}) { b.insert(b.begin(), {op, ++seq}); calls_handle(CH_BLE, b.data(), b.size(), ans); return ans[2]; }
static Bytes u32(uint32_t v, Bytes more = {}) { Bytes b(4); put32(b.data(), v); b.insert(b.end(), more.begin(), more.end()); return b; }
static bool latin;
static void log_(uint32_t rev, int n) {
  CK(ask(OP_CALLS_BEGIN, u32(rev, {(uint8_t)n})) == 0);
  const char *NAMES[] = {latin ? "Alina" : "\u0410\u043b\u0438\u043d\u0430", "Maximilian Featherstonehaugh-Longname", "", latin ? "Mom" : "\u041c\u0430\u043c\u0430"};
  for (int i = 0; i < n; i++) {
    Bytes e{(uint8_t)i, (uint8_t)(1 + (i + 2) % 4)}, t = u32(sim_us() / 1000000 - i * 40000);
    e.insert(e.end(), t.begin(), t.end());
    for (std::string s : {"+1555010" + std::to_string(1000 + (i > 5 ? 5 : i)), std::string(NAMES[i % 4])}) e.push_back(s.size()), e.insert(e.end(), s.begin(), s.end());
    CK(ask(OP_CALLS_PUT, e) == 0);
  }
  CK(ask(OP_CALLS_END, u32(rev)) == 0); run(100);
}
static void inside(const char *n) {
  shot(n);
  int bad = 0;
  for (int y = 0; y < LCD_H; y++) for (int x = 0; x < LCD_W; x++) {
    const float dx = max(0.f, max(114 - x - .5f, x + .5f - (LCD_W - 114))), dy = max(0.f, max(114 - y - .5f, y + .5f - (LCD_H - 114)));
    if (dx * dx + dy * dy > 114 * 114 && scr[y * LCD_W + x]) bad++;
  }
  checks++; if (bad) fails++, printf("FAIL %s%s: %d pixels past the round corners\n", tongue, n, bad);
}
static std::string why;
static bool put(const Bytes &b) {
  Pack k; Manifest m; pack_head(b.data(), b.size(), b.size(), k, m);
  Bytes q{OP_BEGIN, 1, m.kind}; uint8_t o[FRAME_MAX] = {}, h[36]; put32(h, b.size()), sha256(b.data(), b.size(), h + 4);
  q.insert(q.end(), h, h + 36), q.push_back(strlen(m.id)), q.insert(q.end(), m.id, m.id + strlen(m.id));
  if (store_handle(q.data(), q.size(), o), o[2]) return why = "begin", false;
  for (uint32_t at = 0; at < b.size(); at = get32(o + 3)) {
    Bytes d{OP_DATA, 2, 0, 0, 0, 0}; put32(&d[2], at), d.insert(d.end(), b.begin() + at, b.begin() + min<size_t>(b.size(), at + 240));
    if (store_handle(d.data(), d.size(), o), o[2]) return why = "data", false;
  }
  const uint8_t f[2] = {OP_FINISH, 3};
  memset(o, 0, sizeof o), store_handle(f, 2, o), why = o[2] ? std::string((char *)o + 4, o[3]) : "", run(60);
  return !o[2];
}
static void view_is(View v, const char *n) { CK(view == v && themed_now() == VIEW_SURF[v] && surf_of(VIEW_SURF[v])); inside(n); }
static bool turns() {
  static uint16_t was[LCD_W * LCD_H];
  run(100), memcpy(was, scr, sizeof scr), run(300);
  return memcmp(was, scr, sizeof scr);
}
static void all(const char *words) {
  Bytes b = load(words);
  if (b.empty()) return;
  lang_now->size = b.size(), memcpy(lang_now->text, b.data(), b.size()); CK(lang_parse(*lang_now) == L_N); theme_fresh = true;
  int turning = 0;
  st = CONNECTED, bat_pct = 87, set = Settings(), set.secs = true;
  go(W_SETTINGS), run(100), view_is(W_SETTINGS, "settings"); CK(!turns());
  tap(200, 131), view_is(W_DISPLAY, "display");
  tap(205, 158); CK(light_percent() > 48 && light_percent() < 53 && lcd_level == set.light);
  drag_(205, 158, 400, 165, 300); CK(light_percent() == 100 && set.light == 255 && lcd_level == 255 && view == W_DISPLAY && side == 0);
  drag_(300, 158, 5, 158, 300); CK(light_percent() == 1 && set.light == 50 && view == W_DISPLAY); { const int was = set.light; settings_load(); CK(set.light == was); }
  drag_(100, 158, 270, 158, 300); inside("display3"); CK(light_percent() > 65 && light_percent() < 73);
  drag_(200, 158, 205, 60, 300); CK(view == W_DISPLAY && light_percent() > 65 && notes.to == 0); tap(320, 322); CK(set.sleep == 5); tap(90, 268); CK(set.sleep == 0); tap(200, 384); CK(set.aod); tap(200, 440); CK(!set.palm);
  inside("display2"), set.aod = false, tap(60, 55); CK(view == W_SETTINGS);
  tap(200, 192), view_is(W_BT, "bt"), tap(200, 388), inside("bt_pair"); CK(turns()); CK(st == CONNECTED);
  tap(117, 427), tap(200, 438), inside("bt_forget"), tap(117, 427); CK(view == W_BT);
  tap(200, 130); CK(!set.bt); st = BT_OFF, inside("bt_off"), tap(200, 130); CK(set.bt); st = UNPAIRED, bonds_n = 0, inside("bt_none"), turning += turns(), bonds_n = 1, st = CONNECTED;
  tap(60, 55), tap(200, 253), view_is(W_CLOCK, "clock"), tap(200, 130); CK(!set.sync); inside("clock_hand");
  tap(200, 334), view_is(W_TIME, "time"); { const int h = clock_now().tm_hour; tap(351, 255); CK(clock_now().tm_hour == (h + 1) % 24); tap(207, 255); CK(clock_now().tm_hour == h); }
  tap(60, 55); CK(view == W_CLOCK); tap(200, 398), view_is(W_DATE, "date"); { const int y = clock_now().tm_year; tap(351, 394); CK(clock_now().tm_year == y + 1); tap(207, 394); CK(clock_now().tm_year == y); }
  tap(60, 55), tap(60, 55), tap(200, 314), view_is(W_SYSTEM, "system"), tap(200, 424), inside("restart"), tap(117, 427); CK(view == W_SYSTEM);
  tap(60, 55), tap(200, 375), view_is(W_HAPTICS, "haptics"), tap(370, 170); CK(set.touch == 100);
  drag_(300, 170, 5, 170, 300); CK(set.touch == 0 && view == W_HAPTICS); inside("haptics0"); { settings_load(); CK(set.touch == 0); }
  drag_(100, 170, 205, 170, 300); CK(set.touch == 50 && hap_ms(set.touch) == 36); inside("haptics50");
  tap(60, 55), tap(200, 436), view_is(W_CALLS_SET, "callset"), tap(200, 194); CK(!set.dial); tap(200, 194); CK(set.dial); tap(200, 258); CK(set.cover); tap(200, 322); CK(!set.reply); set.cover = false, set.reply = true;
  tap(60, 55), tap(60, 55); CK(open_all(apps)); face_now(), run(100);
  static uint32_t rev = 5;
  log_(rev++, 12), drag_(60, 250, 350, 250, 250), shot("calls"); CK(view == W_CALLS && themed_now() == SURF_CALLS && calls_end_y() > 0);
  drag_(200, 400, 200, 200, 300, 200); CK(scroll > 100); shot("calls_mid"), drag_(200, 450, 200, 20, 200), drag_(200, 450, 200, 20, 200), inside("calls_end"); CK(scroll == calls_end_y());
  scroll = scroll_to = 0, run(100), tap(200, 140), view_is(W_CALL, "call"), tap(293, 427); CK(dial.state == DIAL_WAIT); inside("call_wait");
  dial.state = DIAL_FAILED, dial.why = DIAL_SILENT, redraw = true, run(50), inside("call_failed"), tap(117, 427); CK(view == W_CALLS); dial_clear();
  log_(rev++, 0), view_is(W_CALLS, "calls_none"), turning += turns(), face_now(), run(100);
  go(W_OPEN), run(100), view_is(W_OPEN, "opened"); CK(open_n >= 1); tap(200, 152); CK(view != W_OPEN); face_now(), go(W_OPEN), run(100);
  while (open_n) { const int was = open_n; tap(342, 152); CK(open_n == was - 1); if (open_n == was) break; }
  inside("opened_none"), turning += turns(), face_now(), run(100);
  st = PAIRING, pair_until = millis() + 80000, redraw = true, run(100); CK(themed_now() == SURF_PAIRING); inside("pairing"), turning += turns();
  st = CONFIRM, answer = -1, redraw = true, run(100), inside("confirm"), tap(293, 427); CK(answer == 1); answer = -1, tap(117, 427); CK(answer == 0);
  st = FAILED, redraw = true, run(100), inside("failed"), turning += turns(), st = CONNECTED, run(100); CK(view == HOME && themed_now() == SURF_N);
  CK(turning == 5);
  printf("list %s: work %lu\n", tongue, (unsigned long)surf_front[1]->list.cost);
}

int main(int, char **v) {
  out_dir = v[1]; const std::string pk = v[2];
  host_dir(), on_restart = [] {}, setup(), store_start(""), set.sleep = 5, sim_off = time(nullptr) * 1000000LL - (long long)T * 1000, run(100);
  CK(put(load(pk + "/stopwatch.owp")) && put(load(pk + "/theme-orbit.owp"))); if (!why.empty()) printf("%s\n", why.c_str());
  tongue = "en_", all(v[3]), tongue = "ru_", all(v[4]);
  host_wipe(), printf("list: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
