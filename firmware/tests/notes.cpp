#include "host.h"
#include "OrbitWatch.ino"
uint32_t T = 100000; bool quiet = true; Ser Serial; GP GPIO; void (*btn_cb)();
int digitalRead(int) { return 0; }
static uint16_t scr[LCD_W * LCD_H]; static int wy;
int spi_device_polling_transmit(int, spi_transaction_t *t) { if (((t->addr >> 8) & 255) == 0x2B) wy = t->tx_data[0] << 8 | t->tx_data[1]; return 0; }
int spi_device_queue_trans(int, spi_transaction_t *t, uint32_t) { int n = t->length / 16; memcpy(scr + wy * LCD_W, t->tx_buffer, n * 2); wy += n / LCD_W; return 0; }
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) fails++, printf("FAIL line %d: %s (view %d scroll %.0f list %.0f screen %d notes %d)\n", __LINE__, #c, view, scroll, nlist, screen, notes_n); } while (0)
static void run(int ms) {
  uint32_t e = T + ms;
  while ((int32_t)(e - T) > 0) loop();
  std::erase_if(sent, [](const Bytes &b) { return b[0] != OP_NOTE_DO; });
}
static uint8_t id;
static void pt(int x, int y) { tp_now = {T_NONE, id, (int16_t)x, (int16_t)y, T}; }
static void drag_(int x0, int y0, int x1, int y1, int ms) {
  id++; uint32_t t0 = T; pt(x0, y0), tp_send(T_DOWN, id, x0, y0, T);
  while ((int)(T - t0) < ms) { loop(); float k = min(1.f, (T - t0) / (float)ms); pt(x0 + (x1 - x0) * k, y0 + (y1 - y0) * k); }
  loop(); tp_send(T_UP, id, x1, y1, T); if (abs(x1 - x0) <= 10 && abs(y1 - y0) <= 10 && T - t0 < 400) tp_send(T_TAP, id, x0, y0, T); run(700);
}
static void tap(int x, int y) { drag_(x, y, x, y, 60); }
static const char *out_dir;
static void shot(const char *n) {
  redraw = true, run(30);
  char f[300]; snprintf(f, sizeof f, "%s/note_%s.ppm", out_dir, n); FILE *o = fopen(f, "wb"); fprintf(o, "P6 %d %d 255\n", LCD_W, LCD_H);
  for (auto p : scr) { p = p >> 8 | p << 8; uint8_t c[3] = {(uint8_t)((p >> 11) << 3), (uint8_t)((p >> 5 & 63) << 2), (uint8_t)((p & 31) << 3)}; fwrite(c, 1, 3, o); } fclose(o);
}
static uint8_t seq, ans[FRAME_MAX];
static int ask(uint8_t op, Bytes b, uint8_t ch = CH_BLE) {
  b.insert(b.begin(), {op, ++seq});
  uint8_t *exact = (uint8_t *)malloc(b.size()); memcpy(exact, b.data(), b.size());
  const size_t n = notes_handle(ch, exact, b.size(), ans); free(exact);
  return n < 3 || ans[0] != (op | 0x80) || ans[1] != seq ? -1 : ans[2];
}
static void u(Bytes &b, uint32_t v, int n) { while (n--) b.push_back(v), v >>= 8; }
static void str(Bytes &b, const std::string &s, int n = 1) { u(b, s.size(), n), b.insert(b.end(), s.begin(), s.end()); }
static uint32_t crc(const Bytes &b) { return crc32(b.data(), b.size()); }
struct N { uint32_t id; Bytes b; };
struct A { int reply; std::string label; };
static uint32_t now_s() { tm t = clock_now(); return mktime(&t); }
static N make(uint32_t id, std::string app, std::string title, std::string brief, std::string text, std::vector<A> acts = {}, int flags = 1, std::vector<PicRef> pics = {}, uint32_t icon = 0) {
  N n{id}; Bytes &b = n.b;
  u(b, flags, 1), u(b, now_s() - 60, 4), u(b, 0x2a6df4, 3), u(b, icon, 4), u(b, pics.size(), 1);
  for (auto &p : pics) u(b, p.id, 4), u(b, p.w, 1);
  str(b, app), str(b, title), str(b, brief), str(b, text, 2), u(b, acts.size(), 1);
  for (auto &a : acts) u(b, a.reply, 1), str(b, a.label);
  return n;
}
static uint32_t need;
static int list(const std::vector<N> &v, uint8_t ch = CH_BLE) {
  Bytes b; u(b, v.size(), 1); for (auto &n : v) u(b, n.id, 4), u(b, crc(n.b), 4);
  const int s = ask(OP_NOTES_LIST, b, ch); need = s ? 0 : get32(ans + 3); return s;
}
static Bytes first(int kind, uint32_t id, const Bytes &b, uint32_t c) { Bytes q; u(q, kind, 1), u(q, id, 4), u(q, c, 4), u(q, b.size(), 2); return q; }
static Bytes last(int kind, uint32_t id, uint32_t c, int alert) { Bytes q; u(q, kind, 1), u(q, id, 4), u(q, c, 4), u(q, alert, 1); return q; }
static int give(int kind, uint32_t id, const Bytes &b, int alert = 0) {
  if (int e = ask(OP_ITEM_BEGIN, first(kind, id, b, crc(b)))) return e;
  for (size_t at = ans[3] | ans[4] << 8; at < b.size(); at = ans[3] | ans[4] << 8) {
    Bytes q; u(q, at, 2), q.insert(q.end(), b.begin() + at, b.begin() + min(b.size(), at + 249)); if (int e = ask(OP_ITEM_PUT, q)) return e;
  }
  return ask(OP_ITEM_END, last(kind, id, crc(b), alert));
}
static int post(const std::vector<N> &v, uint32_t alert = 0, int how = 1) {
  if (int e = list(v)) return e;
  const uint32_t want = need;
  for (size_t i = 0; i < v.size(); i++) if (want >> i & 1) if (int e = give(ITEM_NOTE, v[i].id, v[i].b, v[i].id == alert ? how : 0)) return e;
  run(30); return 0;
}
static Bytes pic(int w, int h, bool color) {
  Bytes b{(uint8_t)w, (uint8_t)h, color, 0};
  if (color) for (int i = 0; i < w * h; i++) b.push_back(0xFD), b.push_back(0x20);
  for (int i = 0; i < (w * h + 1) / 2; i++) b.push_back(0xFF);
  return b;
}
static Bytes done(const Bytes &q, int r) { Bytes b(q.begin() + 2, q.begin() + 6); b.push_back(r); return b; }
#define SHOWN(i) note_shown(notes_v[i])
static int shown() { int n = 0; for (int i = 0; i < notes_n; i++) n += SHOWN(i); return n; }
static void open_list() { drag_(205, 10, 205, 300, 250); CK(open_all(notes)); }

int main(int c, char **v) {
  out_dir = v[1], host_dir(), on_restart = [] {};
  setup(), faces_ready = true, store_start(""), set.sleep = 5, bat_pct = 87, st = CONNECTED, run(300);
  CK(ask(OP_NOTES_INFO, {}) == ST_OK && ans[5] == NOTES_MAX);
  open_list(); CK(notes.at == LCD_H); shot("empty"); tap(205, 480); CK(!out(notes));

  const std::string ru = "\u041f\u0440\u0438\u0432\u0435\u0442! \u0411\u0443\u0434\u0435\u0448\u044c \u0441\u0435\u0433\u043e\u0434\u043d\u044f \u0432\u0435\u0447\u0435\u0440\u043e\u043c \u0434\u043e\u043c\u0430? \u0425\u043e\u0447\u0443 \u0437\u0430\u0435\u0445\u0430\u0442\u044c \u0438 \u0437\u0430\u0431\u0440\u0430\u0442\u044c \u043a\u043d\u0438\u0433\u0438";
  N chat = make(1, "Messenger", "\u0410\u043d\u043d\u0430 \u041f\u0435\u0442\u0440\u043e\u0432\u0430", ru + " \uE000", "\u0410\u043d\u043d\u0430: 1\n\u0410\u043d\u043d\u0430: " + ru + " \uE000\uE001", {{1, "Reply"}, {0, "Mark as read"}}, 1, {{77, 28}, {78, 30}}, 99);
  N mail = make(2, "Mail", "A long subject that does not fit into a single line of the card at all", "Body", std::string(900, 'w') + "\n\n" + std::string(200, 'x') + " end", {{0, "Archive"}});
  N fix = make(3, "System", "", "Cannot be cleared", "", {}, 0);
  CK(post({chat, mail, fix}, 1) == ST_OK); CK(peek.on && notes_alert == 0 && hap_asked == 180);
  run(500); CK(peek.at == 1); shot("peek"); run(7000); CK(!peek_out() && screen == AWAKE && view == HOME);
  { N other = make(1, "Messenger", "Hush", "Quiet", "Quiet", {}, 1); hap_asked = 0;
    CK(post({other, mail, fix}, 1, 3) == ST_OK); CK(peek.on && notes_alert == 0 && hap_asked == 0); run(7000); CK(!peek_out());
    CK(post({chat, mail, fix}) == ST_OK); CK(!peek.on); }
  Bytes q; u(q, 3, 1), u(q, 77, 4), u(q, 78, 4), u(q, 99, 4);
  CK(ask(OP_NOTES_PICS, q) == ST_OK && ans[3] == 7);
  CK(give(ITEM_PIC, 77, pic(28, 30, true)) == ST_OK && give(ITEM_PIC, 78, pic(30, 30, false)) == ST_OK && give(ITEM_PIC, 99, pic(44, 44, true)) == ST_OK);
  CK(ask(OP_NOTES_PICS, q) == ST_OK && ans[3] == 0 && pics_n == 3);
  { Bytes bad = pic(28, 30, true); bad.pop_back(); CK(give(ITEM_PIC, 80, bad) == ST_BAD_PACKAGE && pics_n == 3); }
  open_list(); CK(notes.at == LCD_H); shot("list"); CK(shown() == 3 && notes_end() > 0);
  tap(205, 120); CK(view == W_NOTE && note_id == 1 && !out(notes)); shot("chat");
  sent.clear(); tap(205, note_row_y(1) - (int)scroll); if (sent.empty()) { drag_(205, 400, 205, 200, 300); tap(205, note_row_y(1) - (int)scroll); }
  CK(sent.size() == 1 && sent[0].size() == 21 && sent[0][0] == OP_NOTE_DO && sent[0][14] == NOTE_PRESS && sent[0][15] == 1 && get32(&sent[0][10]) == crc(chat.b)); shot("asked");
  CK(ask(OP_NOTE_DONE, done(sent[0], 0)) == ST_OK && note_asked.state == DIAL_TAKEN); run(50); shot("taken");

  Bytes ph; u(ph, 0, 1), u(ph, 3, 1); for (auto s : {"OK", "\u0423\u0436\u0435 \u0435\u0434\u0443", "A phrase that is much too long for a single row on the watch"}) str(ph, s);
  CK(give(ITEM_PHRASES, 0, ph) == ST_OK && phrases->n == 3 && give(ITEM_PHRASES, 0, ph) == ST_OK);
  sent.clear(); tap(205, note_row_y(0) - (int)scroll); CK(view == W_REPLY); shot("reply"); tap(205, 150 + NOTE_ROW); CK(view == W_NOTE && sent.size() == 1 && sent[0][14] == NOTE_REPLY && sent[0][15] == 0 && sent[0][16] == 1 && get32(&sent[0][17]) == crc(ph));
  run(6000); CK(note_asked.state == DIAL_FAILED && note_asked.why == NOTE_SILENT); shot("silent"); run(4000); CK(note_asked.state == DIAL_IDLE);
  tap(60, 72); CK(open_all(notes) && view == HOME); tap(205, 480); CK(!out(notes));

  open_list(); sent.clear(); drag_(300, 120, 60, 120, 200); CK(shown() == 2 && sent.size() == 1 && sent[0][14] == NOTE_CLEAR && get32(&sent[0][6]) == 1);
  ask(OP_NOTE_DONE, done(sent[0], 0)); run(9000); CK(sent.size() == 1 && shown() == 2);
  CK(post({mail, fix}) == ST_OK && cleared_n == 0 && notes_n == 2 && need == 0);
  sent.clear(); drag_(300, 120, 60, 120, 200); CK(shown() == 1 && sent.size() == 1); ask(OP_NOTE_DONE, done(sent[0], NOTE_GONE)); run(30); CK(shown() == 2);
  sent.clear(); drag_(300, 120, 260, 120, 500); CK(shown() == 2 && sent.empty());
  sent.clear(); drag_(300, 120, 60, 120, 200); run(20000); CK(sent.size() == 3 && shown() == 2);
  air_up = false, run(50); drag_(100, 120, 340, 120, 200); sent.clear(); run(9000); CK(shown() == 1 && sent.empty());
  air_up = true; run(500); CK(sent.empty()); CK(post({mail, fix}) == ST_OK); run(50); CK(sent.size() == 1 && shown() == 1);
  mail = make(2, "Mail", "Another", "x", "y"); CK(post({mail, fix}) == ST_OK && shown() == 2 && cleared_n == 0);
  sent.clear(); for (int i = 0; i < notes_n; i++) CK(notes_v[i].note);
  if (notes_end()) drag_(205, 340, 205, 140, 600); { const int e = notes_each([](const Note &, int) {}); tap(205, e + 30); CK(armed(ARM_CLEAR)); shot("sure"); tap(205, e + 30); } CK(shown() == 1 && sent.size() == 1);
  if (open_all(notes)) tap(205, 480); CK(!out(notes));

  std::vector<N> many; for (int i = 0; i < 30; i++) many.push_back(make(100 + i, "App " + std::to_string(i), "Title " + std::to_string(i), i % 3 ? ru : "short", "text"));
  CK(post(many) == ST_OK && shown() == 30 && !peek_out()); open_list();
  drag_(205, 340, 205, 190, 600); CK(open_all(notes) && nlist > 100); shot("many"); { int k = 0; for (; nlist < notes_end() && k < 40; k++) drag_(205, 340, 205, 60, 120); CK(open_all(notes) && nlist == notes_end()); printf("notes: %d flicks go %d px\n", k, notes_end()); } shot("many_mid"); drag_(205, 200, 205, 420, 300); CK(open_all(notes)); run(2000); tap(205, 480); CK(!out(notes));
  many.push_back(chat); CK(list(many) == ST_TOO_BIG); many.pop_back(), many[1] = many[0]; CK(list(many) == ST_BAD_REQUEST && notes_n == 30);

  CK(post({chat, fix}) == ST_OK); T += 40000; run(400); set.sleep = 0; sleep_now(true); run(600); CK(screen == ASLEEP);
  chat = make(1, "Messenger", "T", "new", "new", {{1, "Reply"}}); CK(post({chat, fix}, 1) == ST_OK); run(800); CK(screen == AWAKE && peek.on); run(7000); CK(screen == ASLEEP && !peek_out());
  chat = make(1, "Messenger", "T", "new2", "new2", {{1, "Reply"}}); CK(post({chat, fix}, 1) == ST_OK); run(800); drag_(205, 120, 205, 30, 150); CK(!peek_out() && screen == AWAKE); run(8000); CK(screen == AWAKE);
  chat = make(1, "Messenger", "T", "side", "side"); CK(post({chat, fix}, 1) == ST_OK); run(800); sent.clear(); drag_(205, 120, 350, 120, 150); CK(!peek_out() && view == HOME && shown() == 1 && sent.size() == 1 && sent[0][14] == NOTE_CLEAR); ask(OP_NOTE_DONE, done(sent[0], 0));
  { std::vector<N> w{make(51, "A", "1", "", ""), make(52, "A", "2", "", ""), make(53, "A", "3", "", "")}; CK(post(w) == ST_OK); open_list(); shot("three"); sent.clear(); id++; for (int i = 0; i < 2; i++) { tp_now = {T_NONE, ++id, 100, 100, T}, tp_send(T_DOWN, id, 100, 100, T), loop(); pt(300, 100), loop(), loop(); tp_send(T_UP, id, 300, 100, T); run(i ? 900 : 20); } CK(shown() == 1 && sent.size() == 2); run(300); CK(notes.at == LCD_H); shot("one"); tap(205, 480); CK(!out(notes)); }
  chat = make(1, "Messenger", "T", "new3", "new3", {{1, "Reply"}}); CK(post({chat, fix}, 1) == ST_OK); run(800); tap(205, 120); CK(view == W_NOTE && !peek_out());
  chat = make(1, "Messenger", "T", "new4", "new4", {{1, "Reply"}}); CK(post({chat, fix}, 1) == ST_OK); CK(!peek_out() && note_rev == crc(chat.b)); CK(post({fix}) == ST_OK); CK(view == HOME); run(600); CK(open_all(notes)); tap(205, 480);
  { N b = make(9, "a", "b", "c", "d"); Bytes keep = b.b; std::vector<N> w{b}; CK(list(w) == ST_OK);
    CK(give(ITEM_NOTE, 9, {1, 2, 3}) == ST_BAD_PACKAGE); for (size_t k = 1; k < keep.size(); k++) { Bytes cut(keep.begin(), keep.begin() + k); CK(give(ITEM_NOTE, 9, cut) == ST_BAD_PACKAGE); }
    keep.push_back(0); CK(give(ITEM_NOTE, 9, keep) == ST_BAD_PACKAGE); CK(give(ITEM_NOTE, 10, b.b) == ST_NOT_FOUND);
    CK(ask(OP_ITEM_BEGIN, first(ITEM_NOTE, 9, b.b, 5)) == ST_OK); Bytes p; u(p, 0, 2), p.insert(p.end(), b.b.begin(), b.b.end()); CK(ask(OP_ITEM_END, last(ITEM_NOTE, 9, 5, 0)) == ST_INCOMPLETE); CK(ask(OP_ITEM_PUT, p) == ST_OK && ask(OP_ITEM_END, last(ITEM_NOTE, 9, 5, 0)) == ST_BAD_SUM && ask(OP_ITEM_PUT, p) == ST_NO_UPLOAD);
    for (int i = 0; i < 3000; i++) { Bytes r = b.b; for (int k = 0; k < 3; k++) r[rand() % r.size()] = rand(); give(ITEM_NOTE, 9, r); run(1); } }
  for (int i = 0; i < 700; i++) CK(give(ITEM_PIC, 1000 + i, pic(44, 44, true)) == ST_OK); CK(pics_n <= PICS_MAX && pics_bytes <= PICS_BYTES);
  phone_forgotten(), run(50); CK(!notes_n && !pics_n && !phrases && !pics_bytes); CK(list({}) == -1); air_up = false, run(50), air_up = true; run(50); CK(list({}) == ST_OK);
  printf("notes: %d checks, %d failed\n", checks, fails); host_wipe();
  return fails != 0;
}
