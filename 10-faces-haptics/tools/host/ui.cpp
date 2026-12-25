// The whole sketch with the hardware stubbed: the packages look as step 07's faces did, pixel for pixel; the screens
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

namespace old {  // step 07's own drawing (old_faces.h: cut out of its sketch)
static uint32_t bt_color() { return st == CONNECTED ? ACC : st == BT_OFF ? OFFC : DIM; }
#include "old_faces.h"
}
static void put(const std::string &f) {
  Bytes b = load(f);
  Pack k; Manifest m; const char *e = pack_head(b.data(), b.size(), b.size(), k, m);
  if (e) printf("%s: %s\n", f.c_str(), e), exit(1);
  Bytes q{OP_BEGIN, 1, 0}; uint8_t o[FRAME_MAX]; uint8_t h[36]; put32(h, b.size()), sha256(b.data(), b.size(), h + 4);
  q.insert(q.end(), h, h + 36), q.push_back(strlen(m.id)), q.insert(q.end(), m.id, m.id + strlen(m.id)), store_handle(q.data(), q.size(), o);
  for (size_t at = 0; at < b.size(); at += 200) { Bytes d{OP_DATA, 1, 0, 0, 0, 0}; put32(&d[2], at); d.insert(d.end(), b.begin() + at, b.begin() + min(b.size(), at + 200)); store_handle(d.data(), d.size(), o); }
  const uint8_t fin[2] = {OP_FINISH, 1}; store_handle(fin, 2, o); CK(o[2] == 0);
}
static uint16_t a_[LCD_W * LCD_H], b_[LCD_W * LCD_H];
static void whole(uint16_t *to) { fb = to, clip0 = 0, clip1 = LCD_H, fill(0); }
static long differ() { long n = 0; for (int i = 0; i < LCD_W * LCD_H; i++) n += a_[i] != b_[i]; return n; }

int main(int c, char **v) {
  const std::string pk = v[1]; out_dir = v[2]; host_dir();
  setup(), faces_ready = true, store_start(""), set.sleep = 5, bat_pct = 87, run(300);
  CK(FACE && !rt_now); shot("plain");
  // Bigger than its place? The plain time's widths
  put(pk + "/digital.owp"), put(pk + "/dial.owp"); CK(faces_n == 2);

  // The same as step 07's, whatever the time and the settings are
  long most = 0; int n = 0;
  for (const char *f : {"digital", "dial"}) {
    face_ask(OP_USE, f);
    for (int k = 0; k < 1500; k++) {
      time_t tt = 1700000000 + (time_t)k * 7654321; gmtime_r(&tt, &f_now);
      set.h24 = k & 1, set.secs = k & 2, st = k % 3 == 0 ? CONNECTED : k % 3 == 1 ? WAITING : BT_OFF, bat_pct = k % 102 - 1, bat_charging = k & 4;
      face_update(face_state_now(f_now, true));
      whole(a_), shapes_draw(*face_front, rt_now->blob);
      whole(b_), *f == 'd' && f[2] == 'g' ? old::draw_digital() : old::draw_dial();
      long d = differ(); most = max(most, d), n++;
      if (k % 50 == 0) { previews_make(); const Mini *m = mini_of(f);
        whole(a_), shapes_draw(*m->list, m->blob, 200, 240); whole(b_), f[2] == 'g' ? old::mini_digital(200, 240) : old::mini_dial(200, 240); most = max(most, differ()); }
    }
  }
  CK(most == 0); printf("faces: %d pictures as step 07's, the most different pixels %ld\n", n, most);
  { // the script's work here, for a comparison only
    auto t0 = std::chrono::steady_clock::now(); FaceState s = face_state(); char e[80];
    for (int i = 0; i < 2000; i++) rt_run(rt_now, s, face_back, false, e, 80);
    printf("dial's script on the Mac: %.1f us; %u instructions at most, memory %zu + %zu, %d shapes, work %u\n", std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 2000,
           rt_now->ops + HOOK_OPS, rt_now->used, rt_now->blob_n, face_back->n, face_back->cost); }
  set.h24 = true, set.secs = false, st = WAITING, bat_pct = 87, bat_charging = false, run(50);

  // The screens: the choice, held; chosen; the keys; the sleep
  face_ask(OP_USE, "digital"), run(50); CK(FACE && !strcmp(rt_now->man.id, "digital")); shot("digital");
  drag_(205, 250, 205, 250, 900); CK(view == W_FACES); run(50); shot("faces");
  tap(110, 240); CK(FACE && !strcmp(face_cur, "dial")); shot("dial");
  st = CONNECTED, run(50), tap(205, 440); CK(keys == 0); face_ask(OP_USE, "digital"), run(50);
  tap(205, 440); CK(keys == 1 && key_last == KEY_PLAY); tap(60, 440); CK(key_last == KEY_PREV); tap(350, 440); CK(keys == 3 && key_last == KEY_NEXT); tap(205, 300); CK(keys == 3); st = WAITING, run(50);
  palm(); CK(screen == ASLEEP); tap(200, 200); CK(FACE);
  drag_(205, 10, 205, 300, 250); CK(notes.at == LCD_H); drag_(205, 400, 205, 100, 300); drag_(205, 495, 205, 200, 250); CK(apps.at == LCD_H); tap(110, 160); CK(view == W_SETTINGS); drag_(60, 250, 350, 250, 200); CK(FACE);
  // Removed: two taps; the last one has no x
  drag_(205, 250, 205, 250, 900); tap(110, CARD_X_Y); CK(faces_n == 2 && armed(ARM_FACE)); run(3500); CK(!armed(ARM_FACE));
  tap(110, CARD_X_Y), tap(300, CARD_X_Y); CK(faces_n == 2); tap(300, CARD_X_Y); CK(faces_n == 1 && !strcmp(face_cur, "dial") && view == W_FACES); run(50); shot("one");
  tap(205, CARD_X_Y), tap(205, CARD_X_Y); CK(faces_n == 1); tap(205, 240); CK(FACE);
  // Installed while the watch shows whatever: at once the shown one
  go(W_CLOCK); put(pk + "/digital.owp"); run(50); CK(view == W_CLOCK && !strcmp(rt_now->man.id, "digital"));
  // More than two: the choice goes up and down; sheets from the edges, sideways as before
  face_now(); for (const char *f : {"/t1.owp", "/t2.owp", "/t3.owp"}) put(pk + f);
  CK(faces_n == 5); run(50); drag_(205, 250, 205, 250, 900); run(50); CK(view == W_FACES && scroll == 0); shot("many");
  drag_(205, 300, 205, 200, 600); CK(view == W_FACES && scroll > 80 && !out(notes) && !out(apps)); shot("many_mid");
  for (int i = 0; i < 6; i++) drag_(205, 350, 205, 150, 200); CK(scroll == cards_end() && scroll == 660); shot("many_end");
  tap(300, 240); CK(view == W_FACES);  // (nothing there: 5 are odd)
  tap(110, CARD_X_Y), tap(110, CARD_X_Y); run(300); CK(faces_n == 4 && scroll == 330 && view == W_FACES);
  drag_(205, 10, 205, 300, 250); CK(notes.at == LCD_H); drag_(205, 400, 205, 100, 300); drag_(205, 495, 205, 200, 250); CK(apps.at == LCD_H); drag_(205, 100, 205, 400, 250); CK(view == W_FACES && !out(apps));
  tap(300, 240); CK(FACE && !strcmp(face_cur, faces[3].id));
  drag_(205, 250, 205, 250, 900); drag_(205, 150, 205, 350, 200); drag_(60, 250, 350, 250, 200); CK(FACE);
  // A face that breaks: the plain time, no freeze; it says nothing on the screen
  { Runtime *r = rt_now; r->ops_max = 0; (void)r; }
  put(pk + "/broken.owp"); CK(!strcmp(face_cur, "broken") && rt_now);
  { tm t = clock_now(); t.tm_min = 30, clock_set(t); } T += 61000; { FaceState s = face_state(); s.min = 31, face_update(s); } run(50); CK(!rt_now && FACE); shot("broken");
  tap(205, 440); while (faces_n) { char i[ID_MAX + 1]; strcpy(i, faces[0].id); face_ask(OP_REMOVE, i); run(20); } CK(!rt_now && FACE);
  drag_(205, 250, 205, 250, 900); CK(view == W_FACES); shot("none"); tap(205, 240); CK(view == W_FACES); tap(60, 72); CK(FACE);
  printf("ui: %d checks, %d failed\n", checks, fails);
  host_wipe();
  return fails != 0;
}
