#include "host.h"
#include "OrbitWatch.ino"
uint32_t T = 100000; bool quiet = true; Ser Serial; GP GPIO; void (*btn_cb)();
int digitalRead(int) { return 0; }
static uint16_t scr[LCD_W * LCD_H]; static int wy;
int spi_device_polling_transmit(int, spi_transaction_t *t) { if (((t->addr >> 8) & 255) == 0x2B) wy = t->tx_data[0] << 8 | t->tx_data[1]; return 0; }
int spi_device_queue_trans(int, spi_transaction_t *t, uint32_t) { int n = t->length / 16; memcpy(scr + wy * LCD_W, t->tx_buffer, n * 2); wy += n / LCD_W; return 0; }
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) fails++, printf("FAIL line %d: %s (view %d)\n", __LINE__, #c, view); } while (0)
static void run(int ms) { uint32_t e = T + ms; while ((int32_t)(e - T) > 0) loop(); }
static const char *out_dir;
static void shot(const std::string &n) {
  redraw = true, run(50);
  FILE *o = fopen((std::string(out_dir) + "/" + n + ".ppm").c_str(), "wb"); fprintf(o, "P6 %d %d 255\n", LCD_W, LCD_H);
  for (auto p : scr) { p = p >> 8 | p << 8; uint8_t c[3] = {(uint8_t)((p >> 11) << 3), (uint8_t)((p >> 5 & 63) << 2), (uint8_t)((p & 31) << 3)}; fwrite(c, 1, 3, o); } fclose(o);
  int bad = 0;
  for (int y = 0; y < LCD_H; y++) for (int x = 0; x < LCD_W; x++) {
    const float dx = max(0.f, max(114 - x - .5f, x + .5f - (LCD_W - 114))), dy = max(0.f, max(114 - y - .5f, y + .5f - (LCD_H - 114)));
    if (dx * dx + dy * dy > 114 * 114 && scr[y * LCD_W + x]) bad++;
  }
  checks++; if (bad && n.find("display0") == std::string::npos && n.find("_notes") == std::string::npos && n.find("_apps") == std::string::npos) fails++, printf("FAIL %s: %d pixels past the round corners\n", n.c_str(), bad);
}
static uint8_t seq, ans[FRAME_MAX];
static int ask(uint8_t op, Bytes b, uint8_t ch = CH_USB) {
  b.insert(b.begin(), {op, ++seq});
  uint8_t *exact = (uint8_t *)malloc(b.size()); memcpy(exact, b.data(), b.size());
  const size_t n = lang_handle(ch, exact, b.size(), ans); free(exact);
  return n < 3 || ans[0] != (op | 0x80) || ans[1] != seq ? -1 : ans[2];
}
static int at() { return ans[3] | ans[4] << 8; }
static Bytes first(const std::string &tag, const std::string &s, uint32_t crc) {
  Bytes b{(uint8_t)s.size(), (uint8_t)(s.size() >> 8), 0, 0, 0, 0, (uint8_t)tag.size()};
  put32(&b[2], crc), b.insert(b.end(), tag.begin(), tag.end());
  return b;
}
static Bytes part(const std::string &s, size_t from, size_t n) {
  Bytes b{(uint8_t)from, (uint8_t)(from >> 8)};
  b.insert(b.end(), s.begin() + from, s.begin() + min(s.size(), from + n));
  return b;
}
static Bytes sum(uint32_t c) { Bytes b(4); put32(b.data(), c); return b; }
static uint32_t crc(const std::string &s) { return crc32((const uint8_t *)s.data(), s.size()); }
static int give(const std::string &tag, const std::string &s) {
  if (int e = ask(OP_LANG_BEGIN, first(tag, s, crc(s)))) return e;
  for (size_t i = at(); i < s.size(); i += 249) if (int e = ask(OP_LANG_PUT, part(s, i, 249))) return e;
  return ask(OP_LANG_END, sum(crc(s)));
}
static void screens(const std::string &n) {
  static const char *const NAME[] = {"home", "settings", "display0", "bt", "clock", "time", "date", "haptics", "callsset", "system", "calls", "call", "open"};
  open_n = 0;
  for (int v = HOME; v <= W_OPEN; v++) go((View)v), run(20), shot(n + "_" + NAME[v]);
  go(W_DISPLAY), scroll = scroll_to = 60, shot(n + "_display");
  go(W_BT), f_bonds = 1, arm(1), shot(n + "_bt_sure"), armed_ms = 0;
  set.sync = false, go(W_CLOCK), shot(n + "_clock_hand"), set.sync = true;
  go(HOME), sheet_set(notes, notes_h(), true), shot(n + "_notes"), sheet_set(notes, 0, true);
  sheet_set(apps, LCD_H, true), shot(n + "_apps"), sheet_set(apps, 0, true);
  const State was = st;
  for (State s : {PAIRING, CONFIRM, FAILED}) st = s, shot(n + "_pair" + std::to_string(s));
  st = was, run(50);
  for (int w = 0; w < DIAL_REFUSED - DIAL_NO_LINK + DIAL_ERROR + 1; w++) {
    dial.state = DIAL_FAILED, dial.why = w < DIAL_ERROR ? w + 1 : DIAL_NO_LINK + w - DIAL_ERROR, go(W_CALL), shot(n + "_dial" + std::to_string(w));
  }
  dial = {}, go(HOME), run(20);
}

int main(int c, char **v) {
  out_dir = v[1], host_dir(), on_restart = [] {};
  setup(), faces_ready = true, store_start(""), set.sleep = 5, bat_pct = 87, run(300);
  CK(!strcmp(tr(L_settings), "Settings") && !lang_now->size);
  std::string english; { const Bytes b = load(v[2]); english.assign(b.begin(), b.end()); }
  CK(crc("123456789") == 0xCBF43926);
  CK(give("en", english) == ST_OK); run(50);
  int n = 0; for (int i = 0; i < L_N; i++) n += lang_now->s[i] && !strcmp(lang_now->s[i], WORD_EN[i]);
  CK(n == L_N && std::count(english.begin(), english.end(), '\n') == L_N + 1);
  screens("en");

  const std::string cyr = "lang=xx\r\n# settings=no\nsettings=\u041f\u0440\u043e\u0431\u0430\r\nunknown=1\n=\nclock\ndate=\ntime=\u6642\u9593\ncalls=a%s%n\xff\nyes=a=b\nday=\u0414";
  CK(give("xx", cyr) == ST_OK && !strcmp(tr(L_settings), "Settings")); run(50);
  CK(!strcmp(tr(L_settings), "\u041f\u0440\u043e\u0431\u0430") && !strcmp(tr(L_yes), "a=b") && !strcmp(tr(L_day), "\u0414"));
  CK(!strcmp(tr(L_clock), "Clock") && !strcmp(tr(L_date), "Date") && !strcmp(tr(L_time), "Time") && !strcmp(tr(L_calls), "Calls"));
  CK(ask(OP_LANG_BEGIN, first("xx", cyr, crc(cyr))) == ST_OK && at() == (int)cyr.size() && ask(OP_LANG_END, sum(crc(cyr))) == ST_OK);
  CK(ask(OP_LANG_PUT, part(cyr, 0, 9)) == ST_NO_UPLOAD && ask(OP_LANG_END, sum(1)) == ST_NO_UPLOAD);

  CK(ask(OP_LANG_BEGIN, first("en", english, crc(english))) == ST_OK && at() == 0);
  CK(ask(OP_LANG_PUT, part(english, 0, 100)) == ST_OK && at() == 100);
  CK(ask(OP_LANG_PUT, part(english, 0, 100)) == ST_OK && at() == 100 && ask(OP_LANG_PUT, part(english, 200, 50)) == ST_BAD_OFFSET && at() == 100);
  CK(ask(OP_LANG_END, sum(crc(english))) == ST_INCOMPLETE && at() == 100);
  CK(ask(OP_LANG_BEGIN, first("en", english, crc(english))) == ST_OK && at() == 100);
  run(50); CK(!strcmp(tr(L_yes), "a=b"));
  CK(ask(OP_LANG_BEGIN, first("en", english, 7)) == ST_OK && at() == 0);
  for (size_t i = 0; i < english.size(); i += 200) CK(ask(OP_LANG_PUT, part(english, i, 200)) == ST_OK);
  CK(ask(OP_LANG_END, sum(7)) == ST_BAD_SUM); run(50); CK(!strcmp(tr(L_yes), "a=b"));
  CK(give("zz", "nothing=1\n") == ST_BAD_PACKAGE); run(50); CK(!strcmp(tr(L_yes), "a=b"));
  CK(give("e", english) == ST_BAD_REQUEST && give("a/b", english) == ST_BAD_REQUEST && give("en", "") == ST_BAD_REQUEST);
  CK(give("en", std::string(LANG_MOST + 1, 'a')) == ST_TOO_BIG && give("0123456789abcdef", english) == ST_BAD_REQUEST);
  CK(ask(0x63, {}) == ST_BAD_OP && ask(OP_LANG_BEGIN, {1}) == ST_BAD_REQUEST && ask(OP_LANG_END, {1}) == ST_BAD_REQUEST);
  air_up = false; CK(ask(OP_LANG_BEGIN, first("xx", cyr, crc(cyr)), CH_BLE) == -1); air_up = true;

  memset(lang_now, 0, sizeof *lang_now), memset(lang_next, 0, sizeof *lang_next); CK(!strcmp(tr(L_yes), "Yes"));
  lang_load(), run(50); CK(!strcmp(tr(L_yes), "a=b") && !strcmp(lang_now->tag, "xx"));
  CK(ask(OP_LANG_BEGIN, first("xx", cyr, crc(cyr))) == ST_OK && at() == (int)cyr.size());

  std::string wide = "lang=ww\n";
  for (int i = 0; i < L_N; i++) { wide += std::string(WORD_KEY[i]) + "="; for (int k = 0; k < 22; k++) wide += "\u0429"; wide += "\n"; }
  CK(wide.size() < LANG_MOST && give("ww", wide) == ST_OK); run(50); screens("wide");
  if (c > 3 && !access(v[3], 0)) {
    const Bytes b = load(v[3]); const std::string s(b.begin(), b.end());
    CK(give("ru", s) == ST_OK); run(50);
    int have = 0; for (int i = 0; i < L_N; i++) have += lang_now->s[i] != nullptr;
    CK(have == L_N); screens("ru"); printf("lang: ru, %d of %d words, %zu bytes\n", have, L_N, s.size());
  }
  host_wipe();
  printf("lang: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
