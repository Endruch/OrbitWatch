#define SCREENS_PARTS
#include "screens.cpp"
static bool has(const char *s) { return std::string(card_buf, card_n).find(s) != std::string::npos; }
int main(int c, char **v) {
  out_dir = v[1]; const std::string pk = v[2];
  host_dir(), on_restart = [] {}, setup(), store_start(""), sim_off = time(nullptr) * 1000000LL - (long long)T * 1000, tongue = "cardlog_";
  st = CONNECTED, bat_pct = 87, bat_mv = 4011, set = Settings(), set.sleep = 5, set.sync = false, run(300);
  CK(put(load(pk + "/batterylog.owp"))); if (!why.empty()) printf("%s\n", why.c_str());
  CK(!card_on);
  tap(200, 250), run(100); CK(!card_n);
  app_go("batterylog"), run(1500); CK(view == W_APP && app_loaded("batterylog")); shot("cardlog_off");
  tap(205, 438), run(1500); CK(card_on && has(",start,") && card_now.state == CARD_ON && prefs.getBool("cardlog", false));
  tap(100, 250), run(300); CK(has(",tap,87,4011,0,0,on,") && has("100 250 to 100 250"));
  bat_pct = 86, run(100); CK(has(",percent,86,"));
  run(31000); CK(has(",tick,86,")); shot("cardlog_on");
  card_trouble = 1, run(1500); CK(card_now.state == CARD_NONE); shot("cardlog_nocard"); card_trouble = 0, run(100);
  sleep_now(), run(1500); CK(has(",screen,86,4011,0,0,off,"));
  tap(200, 250), run(1000); CK(has(",tap,86,4011,0,0,off,"));
  CK(card_now.lines == (uint32_t)std::count(card_buf, card_buf + card_n, '\n'));
  std::string all(card_buf, card_n);
  for (size_t p = 0, e; (e = all.find('\n', p)) != std::string::npos; p = e + 1) CK(std::count(all.begin() + p, all.begin() + e, ',') == 12);
  CK(std::count(CARD_HEAD, CARD_HEAD + strlen(CARD_HEAD), ',') == 12);
  for (int i = 0; i < 2000; i++) card_put("0123456789012345678901234567890\n");
  CK(card_n <= CARD_BUF && card_lost);
  card_n = 0, card_ask = 0, run(100); CK(!card_on && card_now.state == CARD_OFF && has(",stop,") && !prefs.getBool("cardlog", true));
  printf("cardlog: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
