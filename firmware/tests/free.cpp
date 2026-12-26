#define SCREENS_PARTS
#include "screens.cpp"

static bool lua(const char *theme, const char *src, int engine = 5) {
  std::string j = std::string("{\"id\": \"") + theme + "\", \"name\": \"x\", \"version\": 1, \"type\": \"theme\", \"engine\": " + std::to_string(engine) + "}", s = src;
  const std::string c = "{\"background\": \"#000000\", \"panel\": \"#111111\", \"sheet\": \"#000000\", \"off\": \"#222222\", \"text\": \"#FFFFFF\", \"dim\": \"#888888\", \"accent\": \"#0000FF\", \"tint\": \"#000044\"}";
  Bytes b{'O', 'W', 'P', '1', 3, 0};
  auto name = [&](std::string n, size_t k) { b.push_back(n.size()), b.insert(b.end(), n.begin(), n.end()), u(b, k, 4); };
  name("manifest.json", j.size()), name("theme.json", c.size()), name("main.lua", s.size());
  for (const std::string &x : {j, c, s}) { while (b.size() & 3) b.push_back(0); b.insert(b.end(), x.begin(), x.end()); }
  const bool ok = put(b); if (!ok) printf("%s: %s\n", theme, why.c_str()); return ok;
}
static uint16_t kept[LCD_W * LCD_H];
static void keep() { memcpy(kept, scr, sizeof scr); }
static bool same() { return !memcmp(kept, scr, sizeof scr); }
static uint32_t at(int x, int y) { const uint16_t p = scr[y * LCD_W + x] >> 8 | scr[y * LCD_W + x] << 8; return (p >> 11) << 19 | (p >> 5 & 63) << 10 | (p & 31) << 3; }
static bool alive(const char *n) { return !strcmp(theme_id(), n) && theme_has; }

int main(int, char **v) {
  out_dir = v[1]; const std::string pk = v[2];
  host_dir(), on_restart = [] {}, setup(), store_start(""), set.sleep = 5, sim_off = time(nullptr) * 1000000LL - (long long)T * 1000, run(100), tongue = "free_";
  quiet = !getenv("LOUD");
  for (const char *n : {"digital", "stopwatch", "theme-prism"}) CK(put(load(pk + "/" + n + ".owp")));
  if (!why.empty()) printf("%s\n", why.c_str());
  st = CONNECTED, bat_pct = 87, set = Settings(), set.sleep = 5, run(300);
  CK(alive("theme-prism"));
  drag_(205, 495, 205, 200, 250); CK(open_all(apps)); shot("menu");
  tap(205, 240); CK(view == W_SETTINGS); sheet_set(apps, LCD_H, true), go(HOME), run(600);
  drag_(300, 250, 120, 250, 250); shot("menu2"); tap(205, 240); CK(view == W_APP); face_now(), run(500);
  keep(), go(W_SETTINGS), run(150); CK(shift.on && shift.kind == M_OPEN); { static uint16_t mid[LCD_W * LCD_H]; memcpy(mid, scr, sizeof mid); shot("shift"); run(700); CK(!shift.on && !same() && memcmp(mid, scr, sizeof mid)); }
  shot("settings"); keep(), go(W_DISPLAY), run(700), shot("display"), go(W_SETTINGS), run(200); CK(shift.on && shift.kind == M_BACK); shot("back"); run(600); CK(same());
  drag_(200, 200, 205, 400, 300); CK(view == HOME);
  face_now(), go(W_DISPLAY), run(600);
  { settings_load(); set.sleep = 5; const int was = light_percent(); id++; tp_now = {T_NONE, id, 100, 320, T}, tp_send(T_DOWN, id, 100, 320, T), run(60); CK(drag == DRAG_PULL);
    for (int i = 0; i < 20; i++) tp_now = {T_NONE, id, (int16_t)(100 + i * 10), (int16_t)(320 - i * 8), T}, run(20);
    const int now = light_percent(); CK(now != was && unsaved); settings_load(); CK(light_percent() == was); light_put(now); unsaved = true;
    tp_send(T_UP, id, 290, 168, T), run(100); const int end = light_percent(); settings_load(); CK(end == light_percent() && !unsaved && drag == DRAG_NONE); set.sleep = 5; }
  for (View w : {W_FACES, W_BT, W_CLOCK, W_TIME, W_DATE, W_HAPTICS, W_CALLS_SET, W_SYSTEM, W_CALLS, W_OPEN}) go(w), run(500); CK(alive("theme-prism"));
  face_now(), run(500), log_(5, 6), drag_(60, 250, 350, 250, 250); CK(view == W_CALLS && side == 0); shot("calls"), face_now(), run(500);
  auto two_notes = [&] { post({note(1, 0x2A9DF4, 60, "Telegram", "Anna", "Hi! Will you be at home tonight?", {{1, "Reply"}, {0, "Read"}}), note(2, 0xEA4335, 1800, "Gmail", "GitHub", "Build passed", {})}, 1); };
  keep(), two_notes(), run(80); CK(peek.on && peek.at > 0 && peek.at < 1); { int lit = 0; for (int y = 0; y < 180; y++) for (int x = 0; x < LCD_W; x++) { const uint32_t a = at(x, y); const uint16_t o = kept[y * LCD_W + x] >> 8 | kept[y * LCD_W + x] << 8; lit += (int)(a >> 8 & 255) > (o >> 5 & 63) * 4 + 12; } CK(!lit); } shot("peek_mid"), run(700), shot("peek"); CK(alive("theme-prism"));
  drag_(205, 300, 205, 150, 200); CK(!peek_out() && !note_there(1) && note_there(2));
  notes_forget(), two_notes(), run(700), tap(205, 420); CK(!peek_out());
  sheet_set(notes, LCD_H), run(120), shot("notes_mid"), run(800), shot("notes"); CK(open_all(notes) && themed_now() == SURF_NOTES);
  tap(205, 100); CK(view == W_NOTE && !out(notes)); shot("note"); tap(205, 266); CK(view == W_REPLY); shot("reply"); tap(60, 60); CK(view == W_NOTE); tap(60, 60); CK(open_all(notes)); tap(205, 480); CK(!out(notes));
  bat_charging = bat_usb = true, run(300); CK(charge_on); shot("charge"); CK(turns()); run(6000); CK(!charge_on); bat_usb = bat_charging = false, run(100);
  face_now(), run(500); CK(alive("theme-prism"));

  CK(lua("bad-run", "function menu(w, v) run('set', 'bright=5') end") == false);
  CK(lua("bad-move", "motion = {open = {{}}} function menu(w, v) end") == false && lua("bad-ease", "motion = {open = {ease = 'zig', {}, {}}} function menu(w, v) end") == false);
  CK(lua("old", "motion = 5 function notes() error('x') end function menu(w, v) circle(205, 251, 90, 0x00FF00) end", 4)); CK(theme_has == 1);
  CK(lua("grabs", "function act() end function moved() end function settings(w, v) rect(0, 0, 410, 502, 0, 0xFF0000) pull('all', 0, 0, 410, 502, '', 'any') end function notes(w, v) pull('all', 0, 0, 410, 502, '', 'any') end function menu(w, v) pull('all', 0, 0, 410, 502, '', 'any') end"));
  go(W_SETTINGS), run(300); drag_(205, 251, 205, 100, 200); CK(view == W_SETTINGS); drag_(5, 251, 250, 251, 200); CK(view == HOME);
  drag_(205, 10, 205, 300, 250); CK(open_all(notes)); drag_(205, 490, 205, 200, 250); CK(!out(notes));
  drag_(205, 495, 205, 200, 250); CK(open_all(apps)); drag_(205, 40, 205, 400, 250); CK(!out(apps));
  CK(lua("paints", "function settings(w, v) rect(0, 0, 410, 502, 0, 0) gradient(0x0000FF, 0, 0, 410, 0) rect(0, 0, 410, 100, 0, 0xFF0000) gradient() alpha(0.5) rect(0, 100, 410, 100, 0, 0xFFFFFF) alpha() poly(0x00FF00, {0, 200, 410, 200, 0, 400}) clip(100, 420, 50, 50) rect(0, 400, 410, 100, 0, 0xFFFF00) clip() text('mid', 'HH', 300, 440, 0xFFFFFF, 'center', 2, 90) end"));
  go(W_SETTINGS), run(300), shot("paints");
  CK(at(2, 50) >> 16 > 230 && (at(2, 50) & 255) < 20 && at(407, 50) >> 16 < 20 && (at(407, 50) & 255) > 230 && at(205, 50) >> 16 > 110 && at(205, 50) >> 16 < 145);
  CK((at(200, 150) >> 16) > 118 && (at(200, 150) >> 16) < 137); CK((at(10, 250) >> 8 & 255) > 240 && !at(400, 350)); CK(at(125, 445) >> 16 > 240 && !at(95, 445) && !at(155, 445) && !at(125, 415));
  CK(lua("late", "n = 0 function settings(w, v) n = n + 1 if v.up > 0 and n > 3 then error('late') end wake(16) end")); run(600); CK(!theme_has && view == W_SETTINGS);
  host_wipe(), printf("free: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
