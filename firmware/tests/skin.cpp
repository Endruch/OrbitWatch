#include "host.h"
#include "OrbitWatch.ino"
uint32_t T = 100000; bool quiet = true; Ser Serial; GP GPIO; void (*btn_cb)();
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
static const char *out_dir;
static void shot(const char *n) {
  run(50);
  char f[300]; snprintf(f, sizeof f, "%s/skin_%s.ppm", out_dir, n); FILE *o = fopen(f, "wb"); fprintf(o, "P6 %d %d 255\n", LCD_W, LCD_H);
  for (auto p : scr) { p = p >> 8 | p << 8; uint8_t c[3] = {(uint8_t)((p >> 11) << 3), (uint8_t)((p >> 5 & 63) << 2), (uint8_t)((p & 31) << 3)}; fwrite(c, 1, 3, o); } fclose(o);
}
static Bytes pack(const std::vector<std::pair<std::string, Bytes>> &files) {
  Bytes b{'O', 'W', 'P', '1', (uint8_t)files.size(), 0};
  for (auto &[n, v] : files) { b.push_back(n.size()), b.insert(b.end(), n.begin(), n.end()); for (int i = 0; i < 4; i++) b.push_back(v.size() >> 8 * i); }
  for (auto &[n, v] : files) { while (b.size() & 3) b.push_back(0); b.insert(b.end(), v.begin(), v.end()); }
  return b;
}
static Bytes raw(const std::string &s) { return Bytes(s.begin(), s.end()); }
static Bytes make(const std::string &id, const std::string &kind, const std::string &lua, const Bytes &face = {}, const Bytes &font = {}) {
  std::vector<std::pair<std::string, Bytes>> f = {{"manifest.json", raw("{\"id\": \"" + id + "\", \"name\": \"" + id + "\", \"version\": 1, \"type\": \"" + kind + "\", \"engine\": 4}")}};
  if (kind == "theme") f.push_back({"theme.json", raw("{\"background\":\"#000000\",\"panel\":\"#101010\",\"sheet\":\"#000000\",\"off\":\"#333333\",\"text\":\"#FFFFFF\",\"dim\":\"#888888\",\"accent\":\"#FF0000\",\"tint\":\"#220000\"}")});
  if (!lua.empty()) f.push_back({"main.lua", raw(lua)});
  if (!face.empty()) f.push_back({"face.owp", face});
  if (!font.empty()) f.push_back({"own.owf", font});
  return pack(f);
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
static void sheet_open() { drag_(205, 495, 205, 200, 250); CK(open_all(apps)); }

int main(int, char **v) {
  out_dir = v[1]; const std::string pk = v[2];
  host_dir(), on_restart = [] {}, setup(), store_start(""), set.sleep = 5, run(100);
  CK(put(load(pk + "/dial.owp"))); CK(put(load(pk + "/stopwatch.owp")));
  CK(put(load(pk + "/theme-orbit.owp"))); if (!why.empty()) printf("%s\n", why.c_str());
  CK(theme_has == (1u << SURF_N) - 1 && !strcmp(theme_id(), "theme-orbit") && !strcmp(face_cur, "orbit") && faces_n == 2);
  set.secs = true, st = CONNECTED, bat_pct = 87, run(1200), shot("face"), set.secs = false;
  sheet_open(), shot("first"); CK(grid == 0 && grid_end() == 126);
  drag_(300, 300, 300, 170, 400); CK(grid == 126); shot("second");
  tap(270, 125); CK(grid == 0 && open_all(apps));
  drag_(300, 300, 300, 260, 300, 200); CK(grid == 0);
  drag_(300, 300, 300, 230, 300, 200); CK(grid == 126);
  tap(300, 250); CK(view == W_APP && !out(apps) && app_loaded("stopwatch"));
  face_now(), run(50), sheet_open(), tap(120, 250); CK(view == W_SETTINGS && !out(apps));
  tap(60, 72); CK(open_all(apps));
  drag_(300, 300, 300, 170, 400), drag_(120, 250, 120, 250, 800); CK(open_all(apps)); shot("edit");
  tap(120, 300), shot("ask"); CK(progs_n == 1);
  tap(110, 427); CK(progs_n == 1); shot("no");
  tap(120, 300), tap(290, 427); CK(progs_n == 0 && open_all(apps) && grid == 0); shot("removed");
  drag_(205, 60, 205, 400, 250); CK(!out(apps) && view == HOME);
  for (const char *n : {"stocks", "workout", "timers", "sleep", "recognition", "weather", "devices", "music", "world", "maps", "calendar", "recorder", "alarms", "activity"})
    CK(put(make(n, "app", "function draw(w) end function preview() circle(0, 0, 20, 0x4C8DFF) end")));
  sheet_open(); CK(grid_end() == 14 * 126);
  for (int i = 0; i < 15; i++) { grid = grid_to = i * 126, run(80); char s[20]; snprintf(s, sizeof s, "i%02d", i), shot(s); }
  uint32_t most = 0;
  for (int i = 0; i < 126; i += 3) {
    grid = grid_to = 6 * 126 + i, id++, drag = DRAG_SCROLL, run(30), drag = DRAG_NONE;
    faces_lock(), most = max(most, (uint32_t)surf_front[0]->list.n), faces_unlock();
  }
  CK(most > 20 && most < 200);
  printf("skin: %lu shapes at most, %u bytes of memory, work %lu\n", (unsigned long)most, (unsigned)(rt_theme->used + rt_theme->blob_n), (unsigned long)surf_front[0]->list.cost);
  grid_to = grid = 0, run(100), drag_(205, 60, 205, 400, 250);

  for (const char *n : {"afterglow", "bauhaus", "digital", "fuji", "matrix", "redline", "eclipse", "blank"}) CK(put(load(pk + "/" + n + ".owp")));
  face_ask(OP_USE, "orbit"), run(100);
  auto hold_face = [&] { drag_(205, 251, 205, 251, 800); CK(view == W_FACES && themed_now() == SURF_FACES); };
  auto place = [&](const char *id) { return face_find(id) * 126.f; };
  hold_face(), shot("faces"); CK(scroll == place("orbit") && cards_end() == (faces_n - 1) * 126);
  drag_(300, 300, 300, 200, 400, 200); CK(scroll == place("orbit") - 126 || scroll == place("orbit") + 126);
  uint32_t top = 0;
  for (int i = 0; i < faces_n; i++) {
    scroll = scroll_to = i * 126, run(80); char s[20]; snprintf(s, sizeof s, "f%02d", i), shot(s);
    top = max(top, (uint32_t)surf_front[SURF_FACES]->list.n);
  }
  printf("skin: faces, %lu shapes at most, work %lu\n", (unsigned long)top, (unsigned long)surf_front[SURF_FACES]->list.cost);
  scroll = scroll_to = place("fuji"), run(80), tap(300, 251), run(300); CK(view == HOME && !strcmp(face_cur, "fuji"));
  hold_face(); CK(scroll == place("fuji"));
  tap(300, 251); CK(view == HOME && !strcmp(face_cur, "fuji"));
  hold_face(), scroll = scroll_to = place("matrix"), run(80);
  { const float was = scroll; tap(270, 125); CK(scroll == was - 126); tap(270, 377); CK(scroll == was); }
  const int had = faces_n;
  drag_(120, 251, 120, 251, 800), shot("faces_edit"); CK(view == W_FACES);
  tap(120, 300), shot("faces_ask"); CK(faces_n == had);
  tap(110, 427); CK(faces_n == had);
  tap(120, 300), tap(290, 427); CK(faces_n == had - 1 && face_find("matrix") < 0 && view == W_FACES);
  tap(205, 30); CK(view == W_FACES);
  drag_(100, 251, 350, 251, 250); CK(view == HOME);
  for (const char *n : {"afterglow", "bauhaus", "digital", "redline", "eclipse", "blank", "fuji"}) face_ask(OP_REMOVE, n);
  face_ask(OP_USE, "orbit"), run(100);
  CK(!put(make("bad", "theme", "function menu(w, v) error('oops') end")) && why.find("oops") != std::string::npos);
  CK(theme_has == (1u << SURF_N) - 1 && !strcmp(theme_id(), "theme-orbit") && themes_n == 1);
  CK(!put(make("bad", "theme", "function menu(w, v) while true do end end")) && !put(make("bad", "theme", "word('nothing')")));
  CK(!put(make("bad", "theme", "", make("dial2", "app", "function draw(w) end"))) && !put(make("bad", "theme", "", raw("junk"))));
  CK(!put(make("bad", "theme", "function menu(w, v) end", {}, raw("OWF1abcdefgh"))) && theme_has == (1u << SURF_N) - 1);
  CK(put(make("late", "theme", "local n = 0 function menu(w, v) n = n + 1 if n > 2 then error('later') end end")));
  sheet_open(), run(200); CK(theme_has == 0 && strstr(themes[info_find(themes, themes_n, "late")].err, "later")); shot("fallen");
  tap(205, 60), run(50);
  const Bytes face = make("its-own", "face", "function draw(w) circle(205, 251, 50, 0xFF0000) end function preview(w) end");
  CK(put(make("faced", "theme", "function menu(w, v) circle(205, 251, 90, 0x00FF00) zone('back', 0, 0, 410, 502) end", face)));
  CK(!strcmp(face_cur, "its-own") && theme_has == 1 && faces_n == 3);
  sheet_open(), tap(205, 251); CK(!out(apps));
  face_ask(OP_USE, "dial"), run(50); CK(!strcmp(face_cur, "dial"));
  face_ask(OP_USE, "theme-orbit"), run(50); CK(!strcmp(face_cur, "dial") && theme_has == (1u << SURF_N) - 1 && !strcmp(theme_id(), "theme-orbit"));
  face_ask(OP_REMOVE, "theme-orbit"), run(50); CK(theme_has == 0 && !*theme_id());
  CK(put(load(pk + "/theme-tide.owp")) && theme_has == 0);
  CK(put(load(pk + "/theme-orbit.owp")) && theme_has == (1u << SURF_N) - 1);
  theme_unload(); faces_n = progs_n = themes_n = 0; store_start("theme-orbit"); CK(theme_has == 0);
  faces_n = progs_n = themes_n = 0; store_start(""); CK(theme_has == (1u << SURF_N) - 1);
  host_wipe(), printf("skin: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
