#include "host.h"
#include "OrbitWatch.ino"
#include <chrono>
uint32_t T = 100000; bool quiet = true; Ser Serial; GP GPIO; void (*btn_cb)();
int digitalRead(int) { return 0; }
static uint16_t scr[LCD_W * LCD_H]; static int wy;
int spi_device_polling_transmit(int, spi_transaction_t *t) { if (((t->addr >> 8) & 255) == 0x2B) wy = t->tx_data[0] << 8 | t->tx_data[1]; return 0; }
int spi_device_queue_trans(int, spi_transaction_t *t, uint32_t) { int n = t->length / 16; memcpy(scr + wy * LCD_W, t->tx_buffer, n * 2); wy += n / LCD_W; return 0; }
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) fails++, printf("FAIL line %d: %s (view %d screen %d drag %d faces %d now %s)\n", __LINE__, #c, view, screen, drag, faces_n, face_cur); } while (0)
static void run(int ms) { uint32_t e = T + ms; while ((int32_t)(e - T) > 0) loop(); }
static uint8_t id;
static void pt(int x, int y) { tp_now = {T_NONE, id, (int16_t)x, (int16_t)y, T}; }
static void drag_(int x0, int y0, int x1, int y1, int ms, bool up = true) {
  id++; uint32_t t0 = T; pt(x0, y0), tp_send(T_DOWN, id, x0, y0, T);
  while ((int)(T - t0) < ms) { loop(); float k = min(1.f, (T - t0) / (float)ms); pt(x0 + (x1 - x0) * k, y0 + (y1 - y0) * k); }
  loop();
  if (up) { tp_send(T_UP, id, x1, y1, T); if (abs(x1 - x0) <= 10 && abs(y1 - y0) <= 10 && T - t0 < 400) tp_send(T_TAP, id, x0, y0, T); run(600); }
}
static void tap(int x, int y) { drag_(x, y, x, y, 60); }
static void palm() { tp_send(T_PALM, ++id, 0, 0, T), run(600); }
static const char *out_dir;
static void shot(const char *n) {
  char f[300]; snprintf(f, sizeof f, "%s/%s.ppm", out_dir, n); FILE *o = fopen(f, "wb"); fprintf(o, "P6 %d %d 255\n", LCD_W, LCD_H);
  for (auto p : scr) { p = p >> 8 | p << 8; uint8_t c[3] = {(uint8_t)((p >> 11) << 3), (uint8_t)((p >> 5 & 63) << 2), (uint8_t)((p & 31) << 3)}; fwrite(c, 1, 3, o); } fclose(o);
}
#define FACE (view == HOME && notes.at == 0 && apps.at == 0 && screen == AWAKE)

static void put(const std::string &f) {
  Bytes b = load(f);
  Pack k; Manifest m; const char *e = pack_head(b.data(), b.size(), b.size(), k, m);
  if (e) printf("%s: %s\n", f.c_str(), e), exit(1);
  Bytes q{OP_BEGIN, 1, m.app}; uint8_t o[FRAME_MAX]; uint8_t h[36]; put32(h, b.size()), sha256(b.data(), b.size(), h + 4);
  q.insert(q.end(), h, h + 36), q.push_back(strlen(m.id)), q.insert(q.end(), m.id, m.id + strlen(m.id)), store_handle(q.data(), q.size(), o);
  for (size_t at = 0; at < b.size(); at += 200) { Bytes d{OP_DATA, 1, 0, 0, 0, 0}; put32(&d[2], at); d.insert(d.end(), b.begin() + at, b.begin() + min(b.size(), at + 200)); store_handle(d.data(), d.size(), o); }
  const uint8_t fin[2] = {OP_FINISH, 1}; store_handle(fin, 2, o); CK(o[2] == 0);
}
static Bytes app_make(const std::string &id, const std::string &lua) {
  const std::string j = "{\"id\": \"" + id + "\", \"name\": \"" + id + "\", \"version\": 1, \"type\": \"app\", \"engine\": 2}";
  Bytes b{'O', 'W', 'P', '1', 2, 0};
  auto name = [&](std::string n, uint32_t k) { b.push_back(n.size()), b.insert(b.end(), n.begin(), n.end()); for (int i = 0; i < 4; i++) b.push_back(k >> 8 * i); };
  name("manifest.json", j.size()), name("main.lua", lua.size());
  for (auto &x : {j, lua}) { while (b.size() & 3) b.push_back(0); b.insert(b.end(), x.begin(), x.end()); }
  return b;
}
static void put_app(const std::string &id, const std::string &lua) {
  const std::string f = std::string(store_dir) + "/x.owp"; const Bytes b = app_make(id, lua);
  { std::ofstream(f, std::ios::binary).write((const char *)b.data(), b.size()); }
  put(f), remove(f.c_str());
}
static bool saved(const char *id, std::string &s) { std::ifstream f(path(data_name(id)), std::ios::binary); s.assign(std::istreambuf_iterator<char>(f), {}); return f.good() || !s.empty(); }
static void sheet_open() { drag_(205, 495, 205, 200, 250); CK(open_all(apps)); }
static void apps_check(const std::string &pk) {
  std::string s;
  face_now(), run(50), put(pk + "/dial.owp"), put(pk + "/stopwatch.owp"), run(50);
  CK(FACE && progs_n == 1 && faces_n == 1 && !strcmp(face_cur, "dial") && !rt_app);
  sheet_open(); CK(icon_of("stopwatch") && icon_of("stopwatch")->list->n == 3); shot("apps");
  tap(300, 160); CK(view == W_APP && app_loaded("stopwatch") && !out(apps)); shot("stopwatch0");
  CK(app_wake_at == 0); tap(205, 300); CK(app_wake_at == 0); tap(300, 438); CK(app_wake_at != 0 && hap_asked == 30);
  run(61000); CK(view == W_APP); shot("stopwatch");
  app_flush(); CK(saved("stopwatch", s) && s[0] == '1');
  drag_(60, 250, 350, 250, 200); CK(FACE && rt_app); drag_(350, 250, 60, 250, 200); CK(view == W_OPEN); shot("open_apps");
  tap(150, 152); CK(view == W_APP && app_wake_at != 0);
  put(pk + "/stopwatch.owp"), run(200); CK(view == W_APP && app_loaded("stopwatch") && app_wake_at != 0 && progs_n == 1);
  tap(300, 438); CK(app_wake_at == 0); tap(110, 438); app_flush(); CK(saved("stopwatch", s) && !s.compare(0, 4, "0 0 "));
  tap(60, 72); CK(view == HOME && open_all(apps)); tap(205, 60); CK(FACE);
  { Bytes i{OP_USE, 9, 9}; for (char c : std::string("stopwatch")) i.push_back(c); uint8_t o[FRAME_MAX]; store_handle(i.data(), i.size(), o); CK(o[2] == 0); run(50); CK(view == W_APP); }
  palm(); CK(screen == ASLEEP); tap(200, 200); CK(FACE);

  put_app("late", "function draw(w) end function tap(x, y) error('oops') end");
  sheet_open(); tap(110, 160); CK(view == W_SETTINGS); go(HOME); sheet_open(); tap(300, 160); CK(app_loaded("late"));
  tap(200, 300); CK(!rt_app && view == W_APP && strstr(progs[prog_find("late")].err, "oops")); shot("stopped");
  tap(200, 300); CK(app_loaded("late") && !*progs[prog_find("late")].err); face_now(), run(50);
  put_app("hang", "function draw(w) end function tap(x, y) while true do end end"); sheet_open(); tap(300, 160); CK(app_loaded("hang")); tap(200, 300); CK(!rt_app); face_now(), run(50);

  for (int i = 0; i < 9; i++) put_app("app" + std::to_string(i), "save('" + std::to_string(i) + "') function draw(w) text('mid', load(), 205, 251, 0xFFFFFF) end function preview() circle(0, 0, 20, 0x4C8DFF) end");
  CK(progs_n == 12 && grid_end() == 4 * APP_ROW); sheet_open(); CK(icon_of("app0") && icon_of("app0")->list->n == 1); shot("apps_many");
  drag_(205, 400, 205, 200, 600); CK(open_all(apps) && grid > 100); shot("apps_mid");
  for (int i = 0; i < 5; i++) drag_(205, 400, 205, 200, 200);
  CK(grid == grid_end() && open_all(apps)); shot("apps_end");
  drag_(110, 200, 110, 200, 900); CK(grid_edit && open_all(apps)); shot("apps_edit");
  { const int n = progs_n, i = app_at(110, 250), k = i - APP_N; char id[ID_MAX + 1]; strcpy(id, progs[k].id); const int x = app_x(i) + TILE_W - 34, y = app_y(i) + 34;
    tap(x, y); CK(progs_n == n && armed(ARM_APP + k)); shot("apps_sure"); run(3500); CK(!armed(ARM_APP + k)); tap(x, y); tap(x, y); CK(progs_n == n - 1 && prog_find(id) < 0 && access(path("p", id), 0) != 0 && access(path(data_name(id)), 0) != 0 && open_all(apps)); }
  for (int i = 0; i < 6; i++) drag_(205, 200, 205, 400, 200);
  CK(grid == 0); if (open_all(apps)) drag_(205, 200, 205, 450, 250); CK(FACE && !grid_edit);
  sheet_open(); drag_(110, 160, 110, 160, 900); CK(!grid_edit); tap(60, 72); CK(FACE);
  app_go("app3"), run(50); CK(app_loaded("app3")); app_flush(); CK(saved("app3", s) && s == "3");
  face_ask(OP_REMOVE, "app3"), run(50); CK(FACE && !rt_app && open_n && strcmp(opened[0].id, "app3") && !saved("app3", s));
  go(W_OPEN), run(20); { const int n = open_n; tap(X0 + RW - 40, 152); CK(open_n == n - 1); } face_now(), run(50);
  { uint8_t f[] = {OP_BEGIN, 1}; Bytes d = load(pk + "/dial.owp"), q{OP_BEGIN, 1, 1}; uint8_t h[36], o[FRAME_MAX]; put32(h, d.size()), sha256(d.data(), d.size(), h + 4); q.insert(q.end(), h, h + 36);
    Bytes a = q; for (char c : std::string("\4dial")) q.push_back(c); store_handle(q.data(), q.size(), o); CK(o[2] == ST_BAD_PACKAGE);
    for (char c : std::string("\5other")) a.push_back(c); store_handle(a.data(), a.size(), o); CK(o[2] == 0); }
  while (progs_n) { char i[ID_MAX + 1]; strcpy(i, progs[0].id), face_ask(OP_REMOVE, i), run(20); }
  CK(FACE && !rt_app && open_n <= 1 && !strcmp(face_cur, "dial") && faces_n == 1); face_ask(OP_REMOVE, "dial"), run(20);
}
static uint16_t a_[LCD_W * LCD_H], b_[LCD_W * LCD_H];
static void whole(uint16_t *to) { fb = to, clip0 = 0, clip1 = LCD_H, fill(0); }
template <class D> static void parts(uint16_t *to, D draw) { whole(to); for (int y = 0; y < LCD_H; y += 37) fb = to + y * LCD_W, clip0 = y, clip1 = min(y + 37, (int)LCD_H), draw(); fb = to, clip0 = 0, clip1 = LCD_H; }
static long differ() { long n = 0; for (int i = 0; i < LCD_W * LCD_H; i++) n += a_[i] != b_[i]; return n; }

int main(int c, char **v) {
  const std::string pk = v[1]; out_dir = v[2]; host_dir();
  setup(), faces_ready = true, store_start(""), set.sleep = 5, bat_pct = 87, run(300);
  CK(FACE && !rt_now); shot("plain");
  put(pk + "/digital.owp"), put(pk + "/dial.owp"); CK(faces_n == 2);
  put(pk + "/orbit.owp"); CK(faces_n == 3);

  long most = 0; int n = 0;
  for (const char *f : {"digital", "dial", "orbit"}) {
    face_ask(OP_USE, f);
    for (int k = 0; k < 1500; k++) {
      time_t tt = 1700000000 + (time_t)k * 7654321; gmtime_r(&tt, &f_now);
      set.h24 = k & 1, set.secs = k & 2, st = k % 3 == 0 ? CONNECTED : k % 3 == 1 ? WAITING : BT_OFF, bat_pct = k % 102 - 1, bat_charging = k & 4;
      face_update(face_state_now(f_now, true));
      whole(a_), shapes_draw(*face_front, rt_now->blob);
      parts(b_, [] { shapes_draw(*face_front, rt_now->blob); });
      long d = differ(); most = max(most, d), n++;
      if (k % 50 == 0) { previews_make(); const Mini *m = mini_of(f);
        whole(a_), shapes_draw(*m->list, m->blob, 200, 240); parts(b_, [&] { shapes_draw(*m->list, m->blob, 200, 240); }); most = max(most, differ()); }
    }
  }
  CK(most == 0); printf("faces: %d pictures, whole and in parts the same, the most different pixels %ld\n", n, most);
  {
    auto t0 = std::chrono::steady_clock::now(); FaceState s = face_state(); char e[80];
    for (int i = 0; i < 2000; i++) rt_run(rt_now, s, face_back, false, e, 80);
    printf("the last face's script on the Mac: %.1f us; %u instructions at most, memory %zu + %zu, %d shapes, work %u\n", std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 2000,
           rt_now->ops + HOOK_OPS, rt_now->used, rt_now->blob_n, face_back->n, face_back->cost); }
  set.h24 = true, set.secs = false, st = WAITING, bat_pct = 87, bat_charging = false, run(50);

  face_ask(OP_REMOVE, "orbit"), run(50); CK(faces_n == 2);
  face_ask(OP_USE, "digital"), run(50); CK(FACE && !strcmp(rt_now->man.id, "digital")); shot("digital");
  for (int big = 0; big < 2; big++) {
    id++, pt(205, 250), tp_now.force = big ? 0x10 : 0x15, tp_now.points = 1 + big;
    tp_send(T_DOWN, id, 205, 250, T), run(900), tp_send(T_UP, id, 205, 250, T), run(100); CK(FACE);
  }
  for (auto [x, y] : {std::pair{79, 250}, {330, 250}, {205, 109}, {205, 392}, {20, 20}}) { drag_(x, y, x, y, 900); CK(FACE); }
  for (auto [x, y] : {std::pair{80, 110}, {329, 391}}) { drag_(x, y, x, y, 900); CK(view == W_FACES); go(HOME), run(50); }
  drag_(205, 250, 205, 250, 900); CK(view == W_FACES); run(50); shot("faces");
  tap(110, 240); CK(FACE && !strcmp(face_cur, "dial")); shot("dial");
  st = CONNECTED, run(50), tap(205, 440); CK(keys == 0); face_ask(OP_USE, "digital"), run(50);
  tap(205, 440); CK(keys == 1 && key_last == KEY_PLAY); tap(60, 440); CK(key_last == KEY_PREV); tap(350, 440); CK(keys == 3 && key_last == KEY_NEXT); tap(205, 300); CK(keys == 3); st = WAITING, run(50);
  palm(); CK(screen == ASLEEP); tap(200, 200); CK(FACE);
  drag_(205, 10, 205, 300, 250); CK(open_all(notes) && notes.at < LCD_H); drag_(205, 400, 205, 100, 300); CK(FACE); drag_(205, 495, 205, 200, 250); CK(apps.at == LCD_H); tap(110, 160); CK(view == W_SETTINGS); drag_(205, 495, 205, 200, 250); CK(!out(apps)); drag_(205, 400, 205, 100, 150); CK(!out(apps)); CK(view == W_SETTINGS); drag_(60, 250, 350, 250, 200); CK(FACE);
  drag_(205, 250, 205, 250, 900); tap(110, CARD_X_Y); CK(faces_n == 2 && armed(ARM_FACE)); run(3500); CK(!armed(ARM_FACE));
  tap(110, CARD_X_Y), tap(300, CARD_X_Y); CK(faces_n == 2); tap(300, CARD_X_Y); CK(faces_n == 1 && !strcmp(face_cur, "dial") && view == W_FACES); run(50); shot("one");
  tap(205, CARD_X_Y), tap(205, CARD_X_Y); CK(faces_n == 1); tap(205, 240); CK(FACE);
  go(W_CLOCK); put(pk + "/digital.owp"); run(50); CK(view == W_CLOCK && !strcmp(rt_now->man.id, "digital"));
  face_now(); for (const char *f : {"/t1.owp", "/t2.owp", "/t3.owp"}) put(pk + f);
  CK(faces_n == 5); run(50); drag_(205, 250, 205, 250, 900); run(50); CK(view == W_FACES && scroll == 0); shot("many");
  drag_(205, 300, 205, 200, 600); CK(view == W_FACES && scroll > 80 && !out(notes) && !out(apps)); shot("many_mid");
  for (int i = 0; i < 6; i++) drag_(205, 350, 205, 150, 200); CK(scroll == cards_end() && scroll == 660); shot("many_end");
  tap(300, 240); CK(view == W_FACES);
  tap(110, CARD_X_Y), tap(110, CARD_X_Y); run(300); CK(faces_n == 4 && scroll == 330 && view == W_FACES);
  drag_(205, 10, 205, 300, 250); CK(open_all(notes)); drag_(205, 400, 205, 100, 300); CK(!out(notes)); drag_(205, 495, 205, 200, 250); CK(view == W_FACES && !out(apps)); scroll = scroll_to = 330, run(50);
  tap(300, 240); CK(FACE && !strcmp(face_cur, faces[3].id));
  drag_(205, 250, 205, 250, 900); drag_(205, 150, 205, 350, 200); drag_(60, 250, 350, 250, 200); CK(FACE);
  { Runtime *r = rt_now; r->ops_max = 0; (void)r; }
  put(pk + "/broken.owp"); CK(!strcmp(face_cur, "broken") && rt_now);
  { tm t = clock_now(); t.tm_min = 30, clock_set(t); } T += 61000; { FaceState s = face_state(); s.min = (s.min + 1) % 60, face_update(s); } run(50); CK(!rt_now && FACE); shot("broken");
  tap(205, 440); while (faces_n) { char i[ID_MAX + 1]; strcpy(i, faces[0].id); face_ask(OP_REMOVE, i); run(20); } CK(!rt_now && FACE);
  drag_(205, 250, 205, 250, 900); CK(view == W_FACES); shot("none"); tap(205, 240); CK(view == W_FACES); tap(60, 72); CK(FACE);
  apps_check(pk);
  printf("ui: %d checks, %d failed\n", checks, fails);
  host_wipe();
  return fails != 0;
}
