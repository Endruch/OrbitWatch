#include "host.h"
#include "OrbitWatch.ino"
uint32_t T = 100000; bool quiet = true; Ser Serial; GP GPIO; void (*btn_cb)();
int digitalRead(int) { return 0; }
static uint16_t scr[LCD_W * LCD_H]; static int wy;
int spi_device_polling_transmit(int, spi_transaction_t *t) { if (((t->addr >> 8) & 255) == 0x2B) wy = t->tx_data[0] << 8 | t->tx_data[1]; return 0; }
int spi_device_queue_trans(int, spi_transaction_t *t, uint32_t) { int n = t->length / 16; memcpy(scr + wy * LCD_W, t->tx_buffer, n * 2); wy += n / LCD_W; return 0; }
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) fails++, printf("FAIL line %d: %s (view %d scroll %.0f dial %d %d)\n", __LINE__, #c, view, scroll, dial.state, dial.why); } while (0)
static void run(int ms) { uint32_t e = T + ms; while ((int32_t)(e - T) > 0) loop(); }
static uint8_t id;
static void pt(int x, int y) { tp_now = {T_NONE, id, (int16_t)x, (int16_t)y, T}; }
static void drag_(int x0, int y0, int x1, int y1, int ms, int after = 2500) {
  id++; uint32_t t0 = T; pt(x0, y0), tp_send(T_DOWN, id, x0, y0, T);
  while ((int)(T - t0) < ms) { loop(); float k = min(1.f, (T - t0) / (float)ms); pt(x0 + (x1 - x0) * k, y0 + (y1 - y0) * k); }
  loop();
  tp_send(T_UP, id, x1, y1, T);
  if (abs(x1 - x0) <= 10 && abs(y1 - y0) <= 10 && T - t0 < 400) tp_send(T_TAP, id, x0, y0, T);
  run(after);
}
static void tap(int x, int y, int after = 700) { drag_(x, y, x, y, 60, after); }
static const char *out_dir;
static void shot(const char *n) {
  run(50);
  char f[300]; snprintf(f, sizeof f, "%s/%s.ppm", out_dir, n); FILE *o = fopen(f, "wb"); fprintf(o, "P6 %d %d 255\n", LCD_W, LCD_H);
  for (auto p : scr) { p = p >> 8 | p << 8; uint8_t c[3] = {(uint8_t)((p >> 11) << 3), (uint8_t)((p >> 5 & 63) << 2), (uint8_t)((p & 31) << 3)}; fwrite(c, 1, 3, o); } fclose(o);
}
static void outside(const char *n) {
  run(50);
  int bad = 0;
  for (int y = 0; y < LCD_H; y++) for (int x = 0; x < LCD_W; x++) {
    const float dx = max(0.f, max(114 - x - .5f, x + .5f - (LCD_W - 114))), dy = max(0.f, max(114 - y - .5f, y + .5f - (LCD_H - 114)));
    if (dx * dx + dy * dy > 114 * 114 && scr[y * LCD_W + x]) bad++;
  }
  checks++; if (bad) fails++, printf("FAIL %s: %d pixels past the round corners\n", n, bad);
}
#define FACE (view == HOME && notes.at == 0 && apps.at == 0 && screen == AWAKE)

static uint8_t seq, ans[FRAME_MAX];
static size_t out_n;
static int ask(uint8_t ch, uint8_t op, Bytes b = {}) {
  b.insert(b.begin(), {op, ++seq});
  uint8_t *exact = (uint8_t *)malloc(b.size()); memcpy(exact, b.data(), b.size());
  out_n = calls_handle(ch, exact, b.size(), ans), free(exact);
  return out_n < 3 || ans[0] != (op | 0x80) || ans[1] != seq ? -1 : ans[2];
}
static Bytes u32(uint32_t v, Bytes more = {}) { Bytes b(4); put32(b.data(), v); b.insert(b.end(), more.begin(), more.end()); return b; }
static Bytes entry(int kind, uint32_t at, std::string num, std::string name) {
  Bytes b{(uint8_t)kind}, t = u32(at);
  b.insert(b.end(), t.begin(), t.end());
  for (auto &s : {num, name}) b.push_back(s.size()), b.insert(b.end(), s.begin(), s.end());
  return b;
}
static Bytes put_(int at, Bytes e) { e.insert(e.begin(), at); return e; }
static void log_(uint8_t ch, uint32_t rev, int n, int same = 1) {
  CK(ask(ch, OP_CALLS_BEGIN, u32(rev, {(uint8_t)n})) == 0 && ans[3] == 0);
  for (int i = 0; i < n; i++) CK(ask(ch, OP_CALLS_PUT, put_(i, entry(1 + i % 4, time(nullptr) - i * 4000, "+1555" + std::to_string(1000 + i / same), i % 3 ? "\u0418\u043C\u044F " + std::to_string(i) : ""))) == 0);
  CK(ask(ch, OP_CALLS_END, u32(rev)) == 0);
}
static void sample() {
  static const struct { int ago, kind; const char *num, *name; } C[] = {
      {4, CALL_MISSED, "+70000000001", "\u0410\u043D\u043D\u0430 \u041F\u0435\u0442\u0440\u043E\u0432\u0430"},
      {9, CALL_MISSED, "+70000000001", "\u0410\u043D\u043D\u0430 \u041F\u0435\u0442\u0440\u043E\u0432\u0430"},
      {31, CALL_MISSED, "+70000000001", "\u0410\u043D\u043D\u0430 \u041F\u0435\u0442\u0440\u043E\u0432\u0430"},
      {55, CALL_OUT, "+15550100", "John Smith"},
      {140, CALL_IN, "+70000000002", "\u041C\u0430\u043C\u0430"},
      {300, CALL_REJECTED, "+70000000003", ""},
      {1500, CALL_IN, "+70000000004", "\u041A\u043E\u043D\u0441\u0442\u0430\u043D\u0442\u0438\u043D \u041A\u043E\u043D\u0441\u0442\u0430\u043D\u0442\u0438\u043D\u043E\u043F\u043E\u043B\u044C\u0441\u043A\u0438\u0439, \u0440\u0435\u043C\u043E\u043D\u0442 \u0447\u0430\u0441\u043E\u0432"},
      {1700, CALL_OUT, "+15550101", "Zoë Müller"},
      {3100, CALL_IN, "", ""},
      {4600, CALL_OUT, "+70000000005", "\u0401\u043B\u043A\u0430"},
      {4603, CALL_OUT, "+70000000005", "\u0401\u043B\u043A\u0430"},
      {20000, CALL_MISSED, "+15550102", "Service Center 24/7"},
      {40000, CALL_IN, "112", ""},
  };
  const int n = sizeof C / sizeof C[0];
  CK(ask(CH_BLE, OP_CALLS_BEGIN, u32(1, {(uint8_t)n})) == 0);
  for (int i = 0; i < n; i++) CK(ask(CH_BLE, OP_CALLS_PUT, put_(i, entry(C[i].kind, time(nullptr) - C[i].ago * 60, C[i].num, C[i].name))) == 0);
  CK(ask(CH_BLE, OP_CALLS_END, u32(1)) == 0);
}
static void palm(int after = 100) { tp_send(T_PALM, ++id, 0, 0, T), run(after); }
static Bytes ringing(uint32_t call, std::string num, std::string name, int flags = 1) {
  Bytes b = u32(call); b.insert(b.begin(), flags);
  for (auto &s : {num, name}) b.push_back(s.size()), b.insert(b.end(), s.begin(), s.end());
  return b;
}
static Bytes over(uint32_t call) { Bytes b = u32(call); b.insert(b.begin(), 0); return b; }
static uint32_t refused(uint32_t call, int reply) { return sent.size() == 1 && sent[0].size() == 11 && sent[0][0] == OP_REJECT && get32(&sent[0][6]) == call && sent[0][10] == reply ? get32(&sent[0][2]) : 0; }
static Bytes talks(uint32_t call, int state, uint32_t secs, std::string num, std::string name) {
  Bytes b = u32(call, u32(secs)); b.insert(b.begin(), state);
  for (auto &s : {num, name}) b.push_back(s.size()), b.insert(b.end(), s.begin(), s.end());
  return b;
}
static uint32_t did(uint32_t call, int what) { return sent.size() == 1 && sent[0].size() == 11 && sent[0][0] == OP_CALL_DO && get32(&sent[0][6]) == call && sent[0][10] == what ? get32(&sent[0][2]) : 0; }
static void rings() {
  const std::string mama = "\u041C\u0430\u043C\u0430";
  set.cover = false, set.reply = true, set.palm = true, set.aod = false, face_now(), wake(), run(400), sent.clear();
  CK(FACE && ask(CH_BLE, OP_COVER) == 0 && out_n == 4 && ans[3] == 2);
  CK(ask(CH_BLE, OP_RING, ringing(1, "+1555", mama)) == 0 && incoming.on); run(200); CK(ring_shown); ask(CH_BLE, OP_RING, over(1)), run(200); CK(!ring_shown);
  CK(ask(CH_BLE, OP_COVER, {4}) == ST_BAD_REQUEST && ask(CH_BLE, OP_COVER, {1, 1}) == ST_BAD_REQUEST);
  CK(ask(CH_BLE, OP_COVER, {3}) == 0 && ans[3] == 3 && ask(CH_BLE, OP_COVER) == 0 && ans[3] == 3); run(50); CK(set.cover && set.reply && Preferences::kept["cover"]);
  CK(sent.size() == 1 && sent[0] == (Bytes{OP_COVER_NOW, 0, 3}));
  go(W_CALLS_SET), run(20), sent.clear(); shot("cover_set"); outside("cover_set");
  tap(205, 365); CK(!set.reply && !Preferences::kept["reply"] && sent.size() == 1 && sent[0][2] == 1); tap(205, 365); CK(set.reply); tap(205, 290); CK(!set.cover); tap(205, 290); CK(set.cover); face_now();
  const Bytes good = ringing(5, "+1555", mama);
  for (size_t n = 0; n < good.size(); n++) CK(ask(CH_BLE, OP_RING, Bytes(good.begin(), good.begin() + n)) == ST_BAD_REQUEST);
  CK(ask(CH_BLE, OP_RING, ringing(0, "1", "")) == ST_BAD_REQUEST && ask(CH_BLE, OP_RING, ringing(5, "\xD0\x81", "")) == ST_BAD_REQUEST && ask(CH_BLE, OP_RING, ringing(5, "1", "\xD0")) == ST_BAD_REQUEST && !incoming.on);

  palm(600); CK(screen == ASLEEP); sent.clear();
  CK(ask(CH_BLE, OP_RING, ringing(5, "", "")) == 0); run(100); CK(ring_shown && screen != ASLEEP); palm(); CK(sent.empty() && incoming.on);
  CK(ask(CH_BLE, OP_RING, good) == 0); { const int was = edges; run(3000); CK(edges > was); } CK(screen == AWAKE); shot("ring"); outside("ring");
  tap(205, 335); CK(ring_shown && sent.empty());
  tap(205, 250); CK(ring_shown == false && incoming.on && screen == AWAKE); { const int was = edges; run(4000); CK(edges == was); }
  ask(CH_BLE, OP_RING, over(5)), run(900); palm(600); CK(screen == ASLEEP);

  wake(), run(600), sent.clear(); CK(ask(CH_BLE, OP_RING, ringing(6, "+15550100", "John Smith")) == 0); run(1000); CK(ring_shown); shot("ring_name"); outside("ring_name");
  tap(RING_NO_X, RING_Y); uint32_t r = refused(6, 0); CK(r && incoming.state == DIAL_WAIT); shot("ring_wait"); tap(RING_YES_X, RING_Y), tap(RING_NO_X, RING_Y); CK(sent.size() == 1);
  CK(ask(CH_BLE, OP_REJECT_RESULT, u32(r + 1, {0})) == ST_NOT_FOUND && ask(CH_USB, OP_REJECT_RESULT, u32(r, {0})) == ST_NOT_FOUND && ask(CH_BLE, OP_REJECT_RESULT, u32(r)) == ST_BAD_REQUEST);
  CK(ask(CH_BLE, OP_REJECT_RESULT, u32(r, {0})) == 0 && !incoming.on); run(900); CK(!ring_shown && screen == AWAKE); CK(ask(CH_BLE, OP_RING, ringing(6, "+15550100", "John Smith")) == 0 && !incoming.on && ask(CH_BLE, OP_RING, over(6)) == 0);

  palm(600), sent.clear(); ask(CH_BLE, OP_RING, ringing(12, "+15550100", "John Smith")), run(1000); tap(205, RING_Y); r = refused(12, 1); CK(r && ask(CH_BLE, OP_REJECT_RESULT, u32(r, {0})) == 0); run(900); CK(!ring_shown && screen == ASLEEP);
  CK(ask(CH_BLE, OP_REJECT_RESULT, u32(r, {REJECT_UNSENT})) == 0); run(900); CK(ring_shown && screen == AWAKE); shot("ring_unsent"); outside("ring_unsent"); run(4000); CK(!ring_shown && screen == ASLEEP);

  sent.clear(); ask(CH_BLE, OP_RING, ringing(13, "+15550100", "")), run(1000); set.reply = false, redraw = true, run(50), sent.clear(); shot("ring_no_words"); tap(205, RING_Y); CK(sent.empty() && ring_shown); set.reply = true, run(50), sent.clear();
  ask(CH_BLE, OP_RING, over(13)), run(900); ask(CH_BLE, OP_RING, ringing(14, "", "")), run(1000), sent.clear(); shot("ring_private"); tap(205, RING_Y); CK(sent.empty()); ask(CH_BLE, OP_RING, over(14)), run(900); CK(screen == ASLEEP);

  ask(CH_BLE, OP_RING, ringing(7, "+15550100", "")), run(1000), sent.clear(); tap(RING_NO_X, RING_Y); r = refused(7, 0); CK(r);
  for (int why : {2, 3, 9}) { CK(ask(CH_BLE, OP_REJECT_RESULT, u32(r, {(uint8_t)why})) == 0 && incoming.on && incoming.state == DIAL_FAILED && incoming.why == min(why, 3)); run(50); CK(ring_shown && *ring_word()); if (why == 2) shot("ring_failed"), outside("ring_failed"); sent.clear(), tap(RING_NO_X, RING_Y), r = refused(7, 0); CK(r); }
  run(5200); CK(incoming.state == DIAL_FAILED && incoming.why == DIAL_SILENT && ring_shown);
  ask(CH_BLE, OP_RING, over(8)), run(50); CK(incoming.on); ask(CH_BLE, OP_RING, over(7)), run(900); CK(!incoming.on && !ring_shown && screen == ASLEEP);

  for (int late = 0; late < 2; late++) {
    const uint32_t id = 120 + late;
    ask(CH_BLE, OP_RING, ringing(id, "+15550100", "")), run(1000), sent.clear(); tap(RING_YES_X, RING_Y); r = did(id, DO_ANSWER); CK(r && incoming.state == DIAL_WAIT);
    if (late) { CK(ask(CH_BLE, OP_RING, over(id)) == 0); run(100); }
    CK(ask(CH_BLE, OP_REJECT_RESULT, u32(r, {0})) == 0 && !incoming.on); run(300); CK(!ring_shown && screen == AWAKE);
    CK(ask(CH_BLE, OP_TALK, talks(id, 2, 1, "+15550100", "")) == 0); run(300); CK(view == W_TALK); CK(ask(CH_BLE, OP_TALK, over(id)) == 0); run(900); CK(view == HOME);
    palm(600); CK(screen == ASLEEP);
  }

  ask(CH_BLE, OP_RING, ringing(15, "+1555", mama)), run(1000), sent.clear(); palm(); r = did(15, DO_SILENCE); CK(r && incoming.on && incoming.quiet); { const int was = edges; run(4000); CK(edges == was); } CK(!ring_shown && screen == ASLEEP);
  CK(ask(CH_BLE, OP_REJECT_RESULT, u32(r, {0})) == 0 && incoming.on && incoming.state == DIAL_IDLE); ask(CH_BLE, OP_RING, ringing(15, "+1555", mama)), run(100); CK(incoming.quiet && !ring_shown); ask(CH_BLE, OP_RING, over(15)), run(50); CK(!incoming.on);

  wake(), run(600), sent.clear();
  ask(CH_BLE, OP_RING, ringing(9, "+1555", mama, 3)); { const int was = edges; run(3000); CK(edges == was && ring_shown); } drag_(60, 250, 330, 250, 200, 0); CK(view == HOME && side == 0 && ring_shown);
  air_up = false, run(50); CK(!incoming.on && !ring_shown && screen == AWAKE); air_up = true, run(50);
  ask(CH_BLE, OP_RING, ringing(10, "+1555", mama)), run(1000); air_takes = false, tap(RING_NO_X, RING_Y), air_takes = true; CK(incoming.why == DIAL_NO_LINK && incoming.state == DIAL_FAILED); run(121000); CK(!incoming.on);
  wake(), run(600), set.palm = false, sent.clear(); palm(500); CK(screen == AWAKE && sent.empty()); ask(CH_BLE, OP_RING, ringing(11, "+1555", mama)), run(1000), palm(); r = did(11, DO_SILENCE); run(900); CK(r && !ring_shown && screen == AWAKE); ask(CH_BLE, OP_RING, over(11)); set.palm = true;
  set.cover = false; ask(CH_BLE, OP_RING, ringing(16, "+1555", mama)), run(1000), sent.clear(); CK(ring_shown); palm(500); CK(sent.empty() && incoming.on && !ring_shown); ask(CH_BLE, OP_RING, over(16)), run(50); set.cover = true, wake(), run(600);
  for (const char *t : {"Cover to silence", "Message button"}) CK(text_w(f_tile, t) <= RW - 22 - 92);
  set.cover = false, run(50), face_now(), sent.clear();
}
static void row(int i) { tap(205, CALL_Y + i * CALL_STEP); }
static uint32_t hung(uint32_t call) { return sent.size() == 1 && sent[0].size() == 10 && sent[0][0] == OP_HANGUP && get32(&sent[0][6]) == call ? get32(&sent[0][2]) : 0; }
static void talked() {
  const std::string mama = "\u041C\u0430\u043C\u0430";
  char s[16];
  face_now(), wake(), run(400), sent.clear(); CK(FACE);
  const Bytes good = talks(21, TALK_DIALING, 0, "+1555", mama);
  for (size_t n = 0; n < good.size(); n++) CK(ask(CH_BLE, OP_TALK, Bytes(good.begin(), good.begin() + n)) == ST_BAD_REQUEST);
  CK(ask(CH_BLE, OP_TALK, talks(0, 1, 0, "1", "")) == ST_BAD_REQUEST && ask(CH_BLE, OP_TALK, talks(21, 4, 0, "1", "")) == ST_BAD_REQUEST && ask(CH_BLE, OP_TALK, talks(21, 1, 0, "\xD0\x81", "")) == ST_BAD_REQUEST && !talking());
  CK(ask(CH_BLE, OP_TALK, good) == 0); run(100); CK(view == W_TALK && talking()); shot("talk_dialing"); outside("talk_dialing"); talk_clock(s, sizeof s); CK(!*s);
  CK(ask(CH_BLE, OP_TALK, talks(21, TALK_ON, 0, "+1555", mama)) == 0); run(5100); talk_clock(s, sizeof s); CK(!strcmp(s, "0:05")); shot("talk_on"); outside("talk_on");
  tap(60, 72); CK(view == W_CALLS && talking()); row(1); CK(view == W_TALK && sent.empty()); tap(60, 72), tap(60, 72); CK(FACE);
  CK(ask(CH_BLE, OP_TALK, talks(21, TALK_ON, 3723, "+1555", mama)) == 0); run(100); CK(FACE);
  palm(600); CK(screen == ASLEEP); wake(), run(600); CK(screen == AWAKE && view == W_TALK); talk_clock(s, sizeof s); CK(!strncmp(s, "1:02:0", 6)); shot("talk_hour");
  tap(205, 200); CK(sent.empty()); tap(205, TALK_END_Y); uint32_t r = hung(21); CK(r && talk.end == DIAL_WAIT); shot("talk_ending"); tap(205, TALK_END_Y); CK(sent.size() == 1);
  CK(ask(CH_BLE, OP_HANGUP_RESULT, u32(r + 1, {0})) == ST_NOT_FOUND && ask(CH_USB, OP_HANGUP_RESULT, u32(r, {0})) == ST_NOT_FOUND && ask(CH_BLE, OP_HANGUP_RESULT, u32(r)) == ST_BAD_REQUEST);
  CK(ask(CH_BLE, OP_HANGUP_RESULT, u32(r, {2})) == 0 && talking() && *talk_word()); run(50); shot("talk_failed"); outside("talk_failed");
  sent.clear(), tap(205, TALK_END_Y); r = hung(21); run(5200); CK(r && talk.end == DIAL_FAILED && talk.why == DIAL_SILENT);
  sent.clear(), tap(205, TALK_END_Y); r = hung(21); CK(r && ask(CH_BLE, OP_HANGUP_RESULT, u32(r, {0})) == 0 && !talking()); run(100); CK(view == HOME);
  CK(ask(CH_BLE, OP_TALK, talks(21, TALK_ON, 9, "+1555", mama)) == 0 && !talking() && ask(CH_BLE, OP_TALK, over(21)) == 0);
  CK(ask(CH_BLE, OP_TALK, talks(22, TALK_BLIND, 0, "+1555", "")) == 0); run(100); CK(view == W_TALK); shot("talk_blind"); talk_clock(s, sizeof s); CK(!*s);
  air_up = false, run(50); CK(!talking() && view != W_TALK); air_up = true, run(50);
  CK(ask(CH_BLE, OP_TALK, talks(22, TALK_ON, 61, "+1555", "")) == 0); run(100); CK(talking() && view == W_TALK); talk_clock(s, sizeof s); CK(!strcmp(s, "1:01"));
  CK(ask(CH_BLE, OP_TALK, over(20)) == 0 && talking() && ask(CH_BLE, OP_TALK, over(22)) == 0 && !talking()); run(100); CK(view == HOME);
  go(W_CALLS), run(50); CK(ask(CH_BLE, OP_TALK, talks(24, TALK_DIALING, 0, "+1555", "")) == 0); run(100); CK(view == W_TALK); CK(ask(CH_BLE, OP_TALK, over(24)) == 0); run(100); CK(view == (calls_seen() == CALLS_LIST ? W_CALLS : HOME)); face_now();
  palm(600); CK(screen == ASLEEP); CK(ask(CH_BLE, OP_TALK, talks(23, TALK_DIALING, 0, "+1555", mama)) == 0); run(600); CK(screen == ASLEEP); CK(ask(CH_BLE, OP_TALK, over(23)) == 0); run(50);
  wake(), run(600); CK(FACE); sent.clear();
}
static uint32_t asked() { return sent.size() == 1 && sent[0][0] == OP_DIAL ? get32(&sent[0][2]) : 0; }

static void utf8() {
  CK(text_w(f_tile, "\u041C\u0430\u043C\u0430") > 60 && text_w(f_small, "\u0401\u0451\u0490\u0491№…«»éü") > 60 && text_w(f_big, "\u041C\u0430\u043C\u0430") == 0);
  CK(utf8_ok("\u0401\u043B\u043A\u0430 é 漢 😀") && !utf8_ok("\xD0") && !utf8_ok("\xC0\x80") && !utf8_ok("\xED\xA0\x80") && !utf8_ok("a\xFFz") && !utf8_ok("\xF4\x90\x80\x80") && !utf8_ok("\xE2\x82"));
  for (const char *bad : {"\xD0", "\xE2\x82", "\xF0\x9F\x98"}) { char *p = strdup(bad); text_w(f_mid, p); free(p); }
  const std::string name = "Aé漢😀 \u041A\u043E\u043D\u0441\u0442\u0430\u043D\u0442\u0438\u043D \u0401\u0436\u0438\u043A\u043E\u0432";
  for (size_t cap = 1; cap < name.size() + 3; cap++) { std::string s = name.substr(0, utf8_fit(name.c_str(), cap)); CK(s.size() < cap && utf8_ok(s.c_str()) && name.compare(0, s.size(), s) == 0); }
  for (int w = 0; w < 500; w += 7) for (const char *tail : {"", "…"}) {
    char s[CALL_NAME + 1]; strcpy(s, name.c_str()); text_cut(s, sizeof s, f_tile, w, tail);
    CK(utf8_ok(s) && (text_w(f_tile, s) <= w || !strcmp(s, tail)));
    if (text_w(f_tile, name.c_str()) <= w) CK(name == s);
    strcpy(s, name.c_str()), name_fit(s, f_tile, w); CK(utf8_ok(s) && text_w(f_tile, s) <= w && name.compare(0, strlen(s), s) == 0);
  }
  { std::string long_; while (long_.size() < CALL_NAME) long_ += "i"; char s[CALL_NAME + 1]; strcpy(s, long_.c_str()); text_cut(s, sizeof s, f_tile, text_w(f_tile, s) - 1, "…"); CK(strlen(s) <= CALL_NAME && utf8_ok(s)); }
}
static void frames() {
  phone_forgotten(), run(50); air_up = false, run(50), air_up = true;
  CK(ask(CH_BLE, OP_CALLS_INFO) == 0 && out_n == 13 && ans[3] == CALLS_V && ans[4] == 3 && get32(ans + 5) == 0 && ans[9] == 0 && ans[10] == 50);
  CK(ask(CH_BLE, 0x2F) == ST_BAD_OP && ask(CH_BLE, OP_DIAL) == ST_BAD_OP);
  CK(ask(CH_BLE, OP_CALLS_PUT, put_(0, entry(1, 1, "1", ""))) == ST_NO_UPLOAD && ask(CH_BLE, OP_CALLS_END, u32(7)) == ST_NO_UPLOAD);
  CK(ask(CH_BLE, OP_CALLS_BEGIN) == ST_BAD_REQUEST && ask(CH_BLE, OP_CALLS_BEGIN, u32(0, {1})) == ST_BAD_REQUEST && ask(CH_BLE, OP_CALLS_BEGIN, u32(7, {1, 1})) == ST_BAD_REQUEST);
  CK(ask(CH_BLE, OP_CALLS_BEGIN, u32(7, {51})) == ST_TOO_BIG);
  CK(ask(CH_BLE, OP_CALLS_BEGIN, u32(7, {2})) == 0);
  const Bytes good = entry(2, 5, "+1555", "\u0401\u043B\u043A\u0430");
  for (size_t n = 0; n < good.size(); n++) CK(ask(CH_BLE, OP_CALLS_PUT, put_(0, Bytes(good.begin(), good.begin() + n))) == ST_BAD_REQUEST);
  for (Bytes b : {entry(0, 1, "1", ""), entry(5, 1, "1", ""), entry(1, 1, std::string(32, '1'), ""), entry(1, 1, "\xD0\x81", ""), entry(1, 1, "1\n", ""), entry(1, 1, "1", "\xD0"), entry(1, 1, "1", "a\tb"), entry(1, 1, "1", std::string("a\0b", 3))})
    CK(ask(CH_BLE, OP_CALLS_PUT, put_(0, b)) == ST_BAD_REQUEST);
  { Bytes b = good; b[5] = 200; CK(ask(CH_BLE, OP_CALLS_PUT, put_(0, b)) == ST_BAD_REQUEST); }
  { Bytes b; for (int i = 0; i < 3; i++) b.insert(b.end(), good.begin(), good.end()); CK(ask(CH_BLE, OP_CALLS_PUT, put_(0, b)) == ST_BAD_REQUEST && calls_next->n == 0); }
  CK(ask(CH_BLE, OP_CALLS_PUT, put_(1, good)) == ST_BAD_OFFSET && ans[3] == 0);
  CK(ask(CH_USB, OP_CALLS_PUT, put_(0, good)) == ST_NO_UPLOAD);
  CK(ask(CH_BLE, OP_CALLS_PUT, put_(0, good)) == 0 && ans[3] == 1 && ask(CH_BLE, OP_CALLS_PUT, put_(0, good)) == 0 && ans[3] == 1);
  CK(ask(CH_BLE, OP_CALLS_END, u32(7)) == ST_INCOMPLETE && ans[3] == 1 && calls_now->n == 0);
  CK(ask(CH_BLE, OP_CALLS_BEGIN, u32(7, {2})) == 0 && ans[3] == 1);
  std::string wide; for (int i = 0; i < 110; i++) wide += "\u0416";
  CK(ask(CH_BLE, OP_CALLS_PUT, put_(1, entry(1, 5, "112", wide))) == 0 && strlen(calls_next->c[1].name) == 94 && utf8_ok(calls_next->c[1].name));
  CK(ask(CH_BLE, OP_CALLS_END, u32(8)) == ST_NO_UPLOAD && ask(CH_BLE, OP_CALLS_END, u32(7)) == 0 && calls_now->n == 2 && ask(CH_BLE, OP_CALLS_END, u32(7)) == 0);
  CK(ask(CH_BLE, OP_CALLS_BEGIN, u32(7, {2})) == 0 && ans[3] == 2 && !calls_up.on);
  CK(ask(CH_BLE, OP_CALLS_INFO) == 0 && get32(ans + 5) == 7 && ans[9] == 2 && ask(CH_USB, OP_CALLS_INFO) == 0 && get32(ans + 5) == 0);
  CK(ask(CH_BLE, OP_CALLS_BEGIN, u32(9, {1})) == 0 && calls_now->rev == 7);
  air_up = false; CK(ask(CH_BLE, OP_CALLS_INFO) == -1); air_up = true;
  phone_forgotten(); CK(calls_now->n == 0 && !calls_up.on && ask(CH_BLE, OP_CALLS_BEGIN, u32(9, {0})) == -1);
  air_up = false, run(50), air_up = true, run(50); CK(ask(CH_BLE, OP_CALLS_INFO) == 0 && get32(ans + 5) == 0);
  srand(1);
  for (int i = 0; i < 200000; i++) { Bytes b(rand() % 40); for (auto &v : b) v = rand() % 3 ? rand() % 6 : rand(); ask(CH_BLE, OP_CALLS_INFO + rand() % 16, b); }
  CK(calls_now->n <= CALLS_MAX && calls_next->n <= CALLS_MAX);
  phone_forgotten(), air_up = false, run(50), air_up = true, run(50);
  log_(CH_BLE, 20, 0); CK(calls_now->n == 0 && calls_now->rows_n == 0);
}

int main(int c, char **v) {
  out_dir = v[1]; host_dir();
  setup(), faces_ready = true, store_start(""), set.sleep = 5, set.sync = false, bat_pct = 87, run(300);
  utf8();
  CK(FACE && set.calls && set.dial && !calls_now->rev && !calls_now->n);
  air_up = false, run(50), drag_(60, 250, 330, 250, 200); CK(view == W_CALLS && calls_seen() == CALLS_NO_PHONE && !scroll_end()); shot("calls_no_phone"); row(0); CK(view == W_CALLS);
  air_up = true, run(50); CK(view == W_CALLS && calls_seen() == CALLS_UNSENT); shot("calls_unsent"); row(0); CK(view == W_CALLS); face_now();
  sample(), run(50);
  CK(calls_seen() == CALLS_LIST && calls_now->n == 13 && calls_now->rows_n == 10);
  CK(calls_now->rows[0].n == 3 && calls_now->rows[6].n == 1 && calls_now->rows[7].n == 2);

  drag_(60, 250, 330, 250, 200); CK(view == W_CALLS && side == 0 && open_n == 0); shot("calls");
  drag_(330, 250, 60, 250, 200); CK(FACE);
  drag_(330, 250, 60, 250, 200); CK(view == W_OPEN); drag_(60, 250, 330, 250, 200); CK(FACE);
  drag_(60, 250, 330, 250, 200); CK(view == W_CALLS); drag_(60, 250, 330, 250, 200); CK(FACE);
  drag_(250, 250, 205, 250, 900); CK(FACE);
  id++; pt(60, 250), tp_send(T_DOWN, id, 60, 250, T), run(20), pt(265, 250), run(60); CK(view == W_CALLS && side == 205 - LCD_W); shot("calls_side"); tp_send(T_UP, id, 265, 250, T), run(600); CK(view == W_CALLS && side == 0);
  scroll = scroll_to = 300; air_up = false, run(50); CK(view == W_CALLS && calls_seen() == CALLS_NO_PHONE && scroll == 0 && !scroll_end() && calls_now->n == 13); shot("calls_dropped"); row(1); CK(view == W_CALLS);
  air_up = true, run(50); CK(calls_seen() == CALLS_LIST && scroll_end() > 0);
  sent.clear(), row(1); CK(view == W_CALL && call_may()); air_up = false, run(700); CK(view == W_CALL && !call_may() && !strcmp(dial_word(), "Phone not connected")); shot("call_no_phone"); outside("call_no_phone");
  tap(205, CALL_YES_Y); CK(sent.empty() && dial.state == DIAL_IDLE); air_up = true, run(50); CK(call_may() && !*dial_word()); tap(205, CALL_NO_Y); CK(view == W_CALLS);
  tap(60, 72); CK(FACE);

  drag_(60, 250, 330, 250, 200);
  drag_(205, 380, 205, 180, 200); CK(view == W_CALLS && scroll > 200 && notes.at == 0 && apps.at == 0); shot("calls_mid");
  drag_(205, 160, 205, 390, 150); CK(scroll == 0 && view == W_CALLS && notes.at == 0);
  drag_(205, 350, 205, 120, 150); drag_(205, 390, 205, 120, 150); drag_(205, 390, 205, 120, 150); CK(scroll == calls_end_y() && view == W_CALLS && apps.at == 0); shot("calls_end"); outside("calls_end");
  drag_(205, 10, 205, 300, 250); CK(open_all(notes)); drag_(205, 400, 205, 100, 300); CK(view == W_CALLS && notes.at == 0);
  drag_(205, 495, 205, 200, 250); CK(apps.at == 0 && view == W_CALLS && scroll == calls_end_y());
  drag_(205, 130, 205, 390, 100, 3); CK(scroll > scroll_to + TAP_SLOP); tap(205, 250); CK(view == W_CALLS && scroll == scroll_to);
  scroll = scroll_to = 0;

  sent.clear();
  row(1); CK(view == W_CALL && !strcmp(call_pick.num, "+15550100") && sent.empty()); shot("call"); outside("call");
  tap(205, CALL_NO_Y); CK(view == W_CALLS && sent.empty() && dial.state == DIAL_IDLE);
  tap(205, 332, 40), tap(205, 332, 40), tap(205, 332, 40); CK(view == W_CALL && sent.empty() && dial.state == DIAL_IDLE); run(700);
  tap(20, CALL_YES_Y), tap(205, 250), tap(205, 150), drag_(100, CALL_YES_Y, 180, CALL_YES_Y + 60, 200); CK(sent.empty() && dial.state == DIAL_IDLE);
  drag_(60, 250, 330, 250, 200); CK(FACE && sent.empty());
  drag_(60, 250, 330, 250, 200), row(1); air_takes = false; tap(205, CALL_YES_Y); air_takes = true; CK(dial.state == DIAL_FAILED && dial.why == DIAL_NO_LINK && sent.empty()); shot("call_failed"); outside("call_failed");
  tap(60, 72); CK(view == W_CALLS);
  scroll = scroll_to = 3 * CALL_STEP; tap(205, CALL_Y); CK(view == W_CALL && !*call_pick.name); shot("call_number"); tap(60, 72); CK(view == W_CALLS && scroll == 3 * CALL_STEP);
  tap(205, CALL_Y + CALL_STEP); CK(view == W_CALL); shot("call_long"); outside("call_long"); tap(60, 72);
  tap(205, CALL_Y + 3 * CALL_STEP); CK(view == W_CALLS);
  set.h24 = false, redraw = true; shot("calls_12h"); set.h24 = true;

  face_now(), go(W_SETTINGS), run(20); shot("settings_calls"); outside("settings"); tap(110, 440); CK(view == W_HAPTICS); go(W_SETTINGS); tap(300, 440); CK(view == W_CALLS_SET); shot("calls_set"); outside("calls_set");
  tap(205, 215); CK(set.calls && !set.dial && !Preferences::kept["dial"] && Preferences::kept["calls"]); face_now();
  drag_(60, 250, 330, 250, 200); row(1); CK(view == W_CALLS && sent.empty());
  CK(!dial_ask("+15550100") && dial.why == DIAL_REFUSED && sent.empty());
  face_now(), go(W_CALLS_SET), run(20), tap(205, 140); CK(!set.calls && !Preferences::kept["calls"]); set = {}, settings_load(); CK(!set.calls && !set.dial); set.sleep = 5; face_now();
  drag_(60, 250, 330, 250, 200); CK(view == W_OPEN); drag_(60, 250, 330, 250, 200); CK(FACE);
  drag_(330, 250, 60, 250, 200); CK(view == W_OPEN); face_now(); set.calls = set.dial = true;

  frames();
  drag_(60, 250, 330, 250, 200); CK(view == W_CALLS && scroll_end() == 0); shot("calls_none");
  tap(205, 152); CK(view == W_CALLS);
  log_(CH_BLE, 21, 50); run(50); CK(calls_now->rows_n == 50);
  for (int i = 0; i < 40; i++) drag_(205, 390, 205, 120, 120); CK(scroll == calls_end_y()); shot("calls_fifty");
  scroll = scroll_to = 0; drag_(205, 350, 205, 250, 100, 3); CK(scroll < 160 && scroll_to > 300 && scroll_to < 500);
  { float was = scroll, step = 1e9; bool smooth = true; for (int i = 0; i < 40; i++) { run(10); smooth = smooth && scroll >= was && scroll - was <= step + 0.5f; step = scroll - was, was = scroll; } CK(smooth && step > 0 && scroll < scroll_to - 5); }
  { const float to = scroll_to; id++, pt(205, 250), tp_send(T_DOWN, id, 205, 250, T), run(30); CK(scroll_to < to && scroll == scroll_to); tp_send(T_UP, id, 205, 250, T), tp_send(T_TAP, id, 205, 250, T), run(300); CK(view == W_CALLS); }
  { scroll = scroll_to = 0; id++, pt(205, 380), tp_send(T_DOWN, id, 205, 380, T), run(20); for (int y = 380; y >= 200; y -= 4) pt(205, y), run(5); run(20); for (int i = 0; i < 30; i++) pt(205, 200), run(10); tp_send(T_UP, id, 205, 200, T), run(20); CK(scroll == 180 && scroll_to == 180); run(300); }
  scroll = scroll_to = 0; for (int i = 0; i < 6; i++) drag_(205, 390, 205, 150, 90, 250); CK(scroll > 2500); run(2500); printf("calls: 6 flicks go %.0f of %d px\n", scroll, calls_end_y());
  log_(CH_BLE, 22, 3); run(300); CK(scroll == 0 && view == W_CALLS);
  log_(CH_BLE, 23, 6, 3); CK(calls_now->rows_n == 2 && calls_now->rows[1].first == 3 && calls_now->rows[1].n == 3); log_(CH_BLE, 24, 3);

  sent.clear(), row(0), tap(205, CALL_YES_Y); uint32_t a = asked();
  CK(a && dial.state == DIAL_WAIT && sent[0][1] == 0 && std::string(sent[0].begin() + 7, sent[0].end()) == "+15551000" && sent[0][6] == 9); shot("call_wait");
  tap(205, CALL_YES_Y); CK(sent.size() == 1);
  CK(!dial_ask("+15551000") && sent.size() == 1 && dial.state == DIAL_WAIT);
  CK(ask(CH_BLE, OP_DIAL_RESULT, u32(a)) == ST_BAD_REQUEST && ask(CH_BLE, OP_DIAL_RESULT, u32(a + 1, {0})) == ST_NOT_FOUND && ask(CH_USB, OP_DIAL_RESULT, u32(a, {0})) == ST_NOT_FOUND && dial.state == DIAL_WAIT);
  CK(ask(CH_BLE, OP_DIAL_RESULT, u32(a, {0})) == 0 && dial.state == DIAL_TAKEN); shot("call_taken");
  CK(ask(CH_BLE, OP_DIAL_RESULT, u32(a, {3})) == 0 && dial.state == DIAL_TAKEN);
  run(3500); CK(view == W_CALLS && sent.size() == 1);

  sent.clear(), row(1), tap(205, CALL_YES_Y); uint32_t b = asked(); CK(b && b != a);
  CK(ask(CH_BLE, OP_DIAL_RESULT, u32(a, {0})) == ST_NOT_FOUND && dial.state == DIAL_WAIT);
  run(5200); CK(dial.state == DIAL_FAILED && dial.why == DIAL_SILENT && sent.size() == 1); run(20000); CK(sent.size() == 1); shot("call_silent");
  CK(ask(CH_BLE, OP_DIAL_RESULT, u32(b, {0})) == 0 && dial.state == DIAL_TAKEN); run(3500);

  sent.clear(), row(1), tap(205, CALL_YES_Y); CK(dial.state == DIAL_WAIT); air_up = false; run(50); CK(dial.state == DIAL_FAILED && dial.why == DIAL_LOST && !call_may()); shot("call_lost"); air_up = true; run(10000); CK(sent.size() == 1 && dial.state == DIAL_FAILED);
  tap(205, CALL_YES_Y); CK(sent.size() == 2 && dial.state == DIAL_WAIT && get32(&sent[1][2]) != get32(&sent[0][2]));
  for (int why : {1, 2, 3, 4, 5, 77}) { if (dial.state != DIAL_WAIT) sent.clear(), tap(205, CALL_YES_Y); CK(ask(CH_BLE, OP_DIAL_RESULT, u32(dial.id, {(uint8_t)why})) == 0 && dial.state == DIAL_FAILED && dial.why == min(why, 5)); CK(text_w(f_small, dial_word()) <= RW); }
  sent.clear(), air_takes = false; tap(205, CALL_YES_Y); CK(dial.state == DIAL_FAILED && dial.why == DIAL_NO_LINK && sent.empty()); air_takes = true;
  tap(60, 72), sent.clear(), row(1), tap(205, CALL_YES_Y), tap(205, CALL_NO_Y); CK(view == W_CALLS && dial.state == DIAL_WAIT); row(2); CK(view == W_CALL && !strcmp(call_pick.num, "+15551001") && sent.size() == 1); ask(CH_BLE, OP_DIAL_RESULT, u32(dial.id, {0})), run(3500);

  sent.clear(), row(2); CK(view == W_CALL); log_(CH_BLE, 30, 1); tap(205, CALL_YES_Y); CK(dial.why == DIAL_REFUSED && sent.empty()); tap(60, 72);
  row(0), tap(205, CALL_YES_Y); a = dial.id; bt_forget(), run(50); CK(calls_now->n == 0 && dial.state == DIAL_FAILED && ask(CH_USB, OP_DIAL_RESULT, u32(a, {0})) == ST_NOT_FOUND);
  face_now(); log_(CH_USB, 31, 2); sent.clear(); air_up = false; run(50); drag_(60, 250, 330, 250, 200), row(1), tap(205, CALL_YES_Y); CK(sent.size() == 1 && dial.ch == CH_USB && dial.state == DIAL_WAIT);

  air_up = true, run(50), rings(), talked();
  for (const char *t : {"No calls", "No call log", "Phone not connected"}) CK(text_w(f_tile, t) <= RW);
  for (const char *t : {"Call log", "Calling"}) CK(text_w(f_mid, t) <= RW - 22 - 78 - 10);
  for (const char *t : {"Haptics", "Calls"}) CK(text_w(f_tile, t) <= TILE_W - 52);
  CK(text_w(f_small, "Log only") <= TILE_W - 52);
  printf("calls: %d checks, %d failed\n", checks, fails);
  host_wipe();
  return fails != 0;
}
