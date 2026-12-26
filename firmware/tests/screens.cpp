#define main list_main
#include "list.cpp"
#undef main

static void u(Bytes &b, uint32_t v, int n) { while (n--) b.push_back(v), v >>= 8; }
static void str(Bytes &b, const std::string &s, int n = 1) { u(b, s.size(), n), b.insert(b.end(), s.begin(), s.end()); }
struct Sent { uint32_t id; Bytes b; };
static Bytes n_ask(uint8_t op, Bytes b) {
  b.insert(b.begin(), {op, ++seq});
  notes_handle(CH_BLE, b.data(), b.size(), ans); CK(ans[2] == 0);
  return Bytes(ans + 3, ans + 40);
}
static void give(int kind, uint32_t nid, const Bytes &b, bool alert) {
  const uint32_t c = crc32(b.data(), b.size());
  Bytes q; u(q, kind, 1), u(q, nid, 4), u(q, c, 4), u(q, b.size(), 2);
  Bytes a = n_ask(OP_ITEM_BEGIN, q);
  for (size_t at = 0; at < b.size(); at = a[0] | a[1] << 8) q.clear(), u(q, at, 2), q.insert(q.end(), b.begin() + at, b.begin() + min(b.size(), at + 240)), a = n_ask(OP_ITEM_PUT, q);
  q.clear(), u(q, kind, 1), u(q, nid, 4), u(q, c, 4), u(q, alert, 1), n_ask(OP_ITEM_END, q);
}
static Sent note(uint32_t nid, uint32_t color, int ago, std::string app, std::string title, std::string text, std::vector<std::pair<int, std::string>> acts) {
  Sent n{nid}; Bytes &b = n.b;
  u(b, 1, 1), u(b, sim_us() / 1000000 - ago, 4), u(b, color, 3), u(b, 0, 4), u(b, 0, 1), str(b, app), str(b, title), str(b, text), str(b, text, 2), u(b, acts.size(), 1);
  for (auto &a : acts) u(b, a.first, 1), str(b, a.second);
  return n;
}
static void post(const std::vector<Sent> &v, uint32_t alert) {
  Bytes b; u(b, v.size(), 1);
  for (auto &n : v) u(b, n.id, 4), u(b, crc32(n.b.data(), n.b.size()), 4);
  n_ask(OP_NOTES_LIST, b);
  for (auto &n : v) give(ITEM_NOTE, n.id, n.b, n.id == alert);
  run(30);
}
static int shots;
static void snap(const char *n) { char f[60]; snprintf(f, sizeof f, "%02d-%s", ++shots, n), shot(f); }
static void show(View v, const char *n) { go(v), run(150), snap(n); }

#ifndef SCREENS_PARTS
int main(int, char **v) {
  latin = std::string(v[4]) != "ru";
  out_dir = v[1]; const std::string pk = v[2];
  host_dir(), on_restart = [] {}, setup(), store_start(""), set.sleep = 5, sim_off = time(nullptr) * 1000000LL - (long long)T * 1000, run(100);
  for (const char *n : {"digital", "dial", "stopwatch", "theme-orbit"}) CK(put(load(pk + "/" + n + ".owp")));
  tongue = "screen_", quiet = !getenv("LOUD");
  Bytes b = load(v[3]);
  if (!b.empty()) lang_now->size = b.size(), memcpy(lang_now->text, b.data(), b.size()), lang_parse(*lang_now), theme_fresh = true;
  st = CONNECTED, bat_pct = 87, set = Settings(), set.sleep = 5, set.secs = true, run(1200);
  snap("face"), sleep_now(false), run(1500), snap("always-on"), wake(), run(300);
  sheet_set(apps, LCD_H), run(900), snap("apps"), grid = grid_to = 126, run(200), snap("apps-next");
  drag_(120, 250, 120, 250, 800), snap("app-edit"), tap(120, 300), snap("app-remove"), tap(117, 427), face_now(), run(300);
  drag_(205, 251, 205, 251, 800); CK(view == W_FACES); snap("faces"), drag_(120, 251, 120, 251, 800), snap("face-edit"), tap(120, 300), snap("face-remove"), tap(117, 427);
  show(W_SETTINGS, "settings"), show(W_DISPLAY, "display"), show(W_BT, "bluetooth"), tap(200, 388), snap("bluetooth-pair-again");
  tap(117, 427), tap(200, 438), snap("bluetooth-forget"), tap(117, 427);
  st = BT_OFF, set.bt = false, show(W_SETTINGS, "settings-bluetooth-off"), show(W_BT, "bluetooth-off"), st = UNPAIRED, set.bt = true, bonds_n = 0, go(W_SETTINGS), show(W_BT, "bluetooth-none"), bonds_n = 1, st = CONNECTED;
  show(W_CLOCK, "clock"), set.sync = false, go(W_SETTINGS), show(W_CLOCK, "clock-by-hand"), show(W_TIME, "time"), show(W_DATE, "date"), set.sync = true;
  show(W_HAPTICS, "haptics"), show(W_CALLS_SET, "calls-settings"), show(W_SYSTEM, "system"), tap(200, 424), snap("restart"), tap(117, 427), face_now(), run(100);
  log_(5, 8), show(W_CALLS, "calls"), tap(200, 140); CK(view == W_CALL); snap("call"), tap(293, 427), snap("call-waiting"), dial.state = DIAL_FAILED, dial.why = DIAL_SILENT, redraw = true, snap("call-failed"), dial_clear();
  strcpy(talk.name, latin ? "John Smith" : "\u0418\u0432\u0430\u043D"), strcpy(talk.num, "+15550100"), talk.id = 1, talk.ch = CH_USB, talk.state = TALK_DIALING, run(150); CK(view == W_TALK); snap("talk-dialing");
  talk.state = TALK_ON, talk.since = millis() - 83000, run(150), snap("talk"), talk.end = DIAL_FAILED, talk.why = DIAL_SILENT, talk_changed = true, run(150), snap("talk-failed"), talk_off(true), run(100);
  log_(6, 0), show(W_CALLS, "calls-none"), face_now(), show(W_OPEN, "open-apps"), open_n = 0, go(HOME), show(W_OPEN, "open-apps-none"), face_now(), run(100);
  st = PAIRING, pair_until = millis() + 80000, redraw = true, run(100), snap("pairing"), code = 428913, st = CONFIRM, redraw = true, run(100), snap("pairing-code"), st = FAILED, redraw = true, run(100), snap("pairing-failed"), st = CONNECTED, run(100);
  sheet_set(notes, LCD_H), run(900), snap("notifications-none"), face_now(), run(300);
  const bool ru = std::string(v[4]) == "ru";
  const std::string anna = ru ? "\u0410\u043d\u043d\u0430" : "Anna", hi = ru ? "\u041f\u0440\u0438\u0432\u0435\u0442! \u0411\u0443\u0434\u0435\u0448\u044c \u0441\u0435\u0433\u043e\u0434\u043d\u044f \u0432\u0435\u0447\u0435\u0440\u043e\u043c \u0434\u043e\u043c\u0430?" : "Hi! Will you be at home tonight?";
  const std::string answer_ = ru ? "\u041e\u0442\u0432\u0435\u0442\u0438\u0442\u044c" : "Reply", read = ru ? "\u041f\u0440\u043e\u0447\u0438\u0442\u0430\u043d\u043e" : "Mark as read";
  post({note(1, 0x2A9DF4, 60, "Telegram", anna, hi, {{1, answer_}, {0, read}}), note(2, 0xEA4335, 1800, "Gmail", "GitHub", "Build passed", {{0, read}})}, 1);
  run(700); CK(peek.at == 1); snap("notification-arrives"), peek = {}, run(100);
  sheet_set(notes, LCD_H), run(900), snap("notifications"), note_open(1), run(300), snap("notification");
  Bytes p; u(p, 0, 1), u(p, 4, 1);
  for (const char *w : ru ? std::vector<const char *>{"\u0414\u0430", "\u041d\u0435\u0442", "\u0423\u0436\u0435 \u0435\u0434\u0443", "\u041f\u0435\u0440\u0435\u0437\u0432\u043e\u043d\u044e"} : std::vector<const char *>{"Yes", "No", "On my way", "I'll call back"}) str(p, w);
  give(ITEM_PHRASES, 0, p, false), run(50), tap(205, note_row_y(0) - (int)scroll); CK(view == W_REPLY); snap("reply"), face_now(), run(100);
  bat_pct = 68, std::fill(fill_s, fill_s + FILL_STEPS, 60), bat_charging = true, bat_usb = true, run(300); CK(charge_on && fill_left() == 32); snap("charging");
  host_wipe(), printf("screens: %d, %d failed\n", shots, fails);
  return fails != 0;
}
#endif
