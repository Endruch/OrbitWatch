#define SCREENS_PARTS
#include "screens.cpp"
static Bytes frame(int flags, uint32_t track, uint32_t at, uint32_t length, int speed, std::string title, std::string artist, std::string next) {
  Bytes b(15); b[0] = flags, put32(&b[1], track), put32(&b[5], at), put32(&b[9], length), b[13] = speed, b[14] = speed >> 8;
  for (auto &s : {title, artist, next}) b.push_back(s.size()), b.insert(b.end(), s.begin(), s.end());
  return b;
}
static int tell(Bytes b, uint8_t ch = CH_BLE) {
  static uint8_t seq, ans[FRAME_MAX];
  b.insert(b.begin(), {OP_PLAYER, ++seq});
  uint8_t *exact = (uint8_t *)malloc(b.size()); memcpy(exact, b.data(), b.size());
  const size_t n = player_handle(ch, exact, b.size(), ans); free(exact);
  return n < 3 || ans[0] != (OP_PLAYER | 0x80) || ans[1] != seq ? -1 : ans[2];
}
static bool asked(int what, uint32_t track, uint32_t at = 0) {
  const bool yes = sent.size() == 1 && sent[0].size() == 11 && sent[0][0] == OP_PLAYER_DO && !sent[0][1] && sent[0][2] == what && get32(&sent[0][3]) == track && abs((int)(get32(&sent[0][7]) - at)) < 2000;
  return sent.clear(), yes;
}
static void outside() {
  int bad = 0;
  for (int y = 0; y < LCD_H; y++) for (int x = 0; x < LCD_W; x++) {
    const float dx = max(0.f, max(114 - x - .5f, x + .5f - (LCD_W - 114))), dy = max(0.f, max(114 - y - .5f, y + .5f - (LCD_H - 114)));
    if (dx * dx + dy * dy > 114 * 114 && scr[y * LCD_W + x]) bad++;
  }
  CK(!bad);
}
int main(int c, char **v) {
  out_dir = v[1]; const std::string pk = v[2];
  host_dir(), on_restart = [] {}, setup(), store_start(""), sim_off = time(nullptr) * 1000000LL - (long long)T * 1000, tongue = "player_";
  st = CONNECTED, bat_pct = 87, bat_mv = 4011, set = Settings(), set.sleep = 5, set.sync = false, run(300);
  CK(put(load(pk + "/music.owp"))); if (!why.empty()) printf("%s\n", why.c_str());
  app_go("music"), run(1500); CK(view == W_APP && app_loaded("music") && !*progs[prog_find("music")].err); shot("nophone");
  sent.clear(), tap(205, 258); CK(sent.empty());
  const Bytes good = frame(31, 7, 84000, 224000, 100, "Night Transit", "Lumen Park", "Low Tide");
  for (size_t n = 0; n < good.size(); n++) CK(n == 0 || tell(Bytes(good.begin(), good.begin() + n)) == ST_BAD_REQUEST);
  CK(tell({}) == ST_BAD_REQUEST && tell({2}) == ST_BAD_REQUEST && tell({0, 0}) == ST_BAD_REQUEST && tell({32}) == ST_BAD_REQUEST && tell(frame(1, 1, 0, 0, 100, "\xD0", "", "")) == ST_BAD_REQUEST && !player.told);
  CK(tell({0}) == 0); run(300); shot("nothing"); sent.clear(), tap(97, 258); CK(sent.empty()); tap(205, 258); CK(asked(PLAYER_DO_PLAY, 0));
  CK(tell(good) == 0); run(300); shot("plays");
  PlayerNow p; CK(player_look(p) && p.at >= 84000 && p.at < 85500); const uint32_t was = p.at; run(3000); CK(player_look(p) && p.at - was >= 2990 && p.at - was < 3100);
  sent.clear(), tap(205, 258); CK(asked(PLAYER_DO_PAUSE, 7)); shot("guess");
  CK(tell(frame(29, 7, 88000, 224000, 100, "Night Transit", "Lumen Park", "Low Tide")) == 0); run(2000); CK(player_look(p) && p.at == 88000 && !p.runs); shot("paused");
  sent.clear(), tap(205, 258); CK(asked(PLAYER_DO_PLAY, 7)); tap(97, 258); CK(asked(PLAYER_DO_PREV, 7)); tap(313, 258); CK(asked(PLAYER_DO_NEXT, 7)); sent.clear(), tap(205, 435); CK(sent.empty());
  tap(205, 337); CK(asked(PLAYER_DO_SEEK, 7, 112000)); tap(50, 337); CK(asked(PLAYER_DO_SEEK, 7, 0));
  CK(tell(frame(3, 8, 5000, 0, 150, "\u041E\u0447\u0435\u043D\u044C \u0434\u043B\u0438\u043D\u043D\u043E\u0435 \u043D\u0430\u0437\u0432\u0430\u043D\u0438\u0435 \u043F\u0435\u0441\u043D\u0438 \u043D\u0430", "\u0413\u0440\u0443\u043F\u043F\u0430 \u0441 \u0434\u043B\u0438\u043D\u043D\u044B\u043C \u0438\u043C\u0435\u043D\u0435\u043C", "")) == 0); run(2000); shot("long");
  CK(player_look(p) && p.at > 7900 && p.at < 8300); tap(97, 258), tap(313, 258), tap(205, 337); CK(sent.empty());
  CK(tell(frame(31, 9, 3590000, 7384000, 100, "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW")) == 0); run(300); shot("wide"); outside();
  CK(tell(frame(31, 9, 7383000, 7384000, 100, std::string(120, 'a'), "", "")) == 0); run(3000); CK(player_look(p) && p.at == p.length && strlen(p.title) == 95);
  air_up = false, run(300); CK(!player.told && !player_look(p)); air_up = true, run(300); CK(!player.told);
  CK(!strcmp(prog_name(prog_find("music")), "Music"));
  drag_(20, 250, 380, 250, 200); CK(view == HOME);
  CK(tell(good) == 0); run(300);
  drag_(350, 250, 60, 250, 200); CK(player_view() && side == 0 && app_loaded("music")); shot("right");
  drag_(350, 250, 60, 250, 200); CK(view == W_OPEN && side == 0 && side_over); shot("right_open");
  drag_(60, 250, 350, 250, 200); CK(player_view() && side == 0 && !side_over);
  drag_(350, 250, 320, 250, 600); CK(player_view());
  drag_(60, 250, 350, 250, 200); CK(view == HOME && side == 0);
  drag_(350, 250, 320, 250, 600); CK(view == HOME);
  drag_(60, 250, 350, 250, 200); CK(view == W_CALLS); drag_(350, 250, 60, 250, 200); CK(view == HOME);
  drag_(350, 250, 60, 250, 200), drag_(350, 250, 60, 250, 200); CK(view == W_OPEN); face_now(), run(100); CK(view == HOME && !side_over);
  face_ask(OP_REMOVE, "music"), run(300); drag_(350, 250, 60, 250, 200); CK(view == W_OPEN && !side_over); drag_(60, 250, 350, 250, 200); CK(view == HOME);
  printf("player: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
