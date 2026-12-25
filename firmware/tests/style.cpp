#include "host.h"
uint32_t T = 1000; bool quiet = true; Ser Serial;
static void store_quiet() {}
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) fails++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

static uint8_t seq, out[FRAME_MAX];
static size_t out_n;
static int ask(uint8_t op, Bytes b = {}) {
  b.insert(b.begin(), {op, ++seq});
  out_n = store_handle(b.data(), b.size(), out);
  if (out_n < 3 || out[0] != (op | 0x80) || out[1] != seq) return -1;
  return out[2];
}
static uint32_t val() { return out_n >= 7 ? get32(out + 3) : ~0u; }
static std::string words() { return out_n > 4 ? std::string((char *)out + 4, out[3]) : ""; }
static Bytes ident(std::string s) { Bytes b{(uint8_t)s.size()}; b.insert(b.end(), s.begin(), s.end()); return b; }
static Bytes pack_make(std::vector<std::pair<std::string, std::string>> f) {
  Bytes b{'O', 'W', 'P', '1', (uint8_t)f.size(), 0};
  auto p32 = [&](uint32_t v) { for (int i = 0; i < 4; i++) b.push_back(v >> 8 * i); };
  for (auto &x : f) b.push_back(x.first.size()), b.insert(b.end(), x.first.begin(), x.first.end()), p32(x.second.size());
  for (auto &x : f) { while (b.size() & 3) b.push_back(0); b.insert(b.end(), x.second.begin(), x.second.end()); }
  return b;
}
static std::string mani(std::string id, int v = 1, std::string more = "") {
  return "{\"id\": \"" + id + "\", \"name\": \"" + id + "\", \"version\": " + std::to_string(v) + ", \"type\": \"face\", \"engine\": 1" + more + "}";
}
static Bytes script(std::string id, std::string lua, int v = 1) { return pack_make({{"manifest.json", mani(id, v)}, {"main.lua", lua}}); }
static Bytes begin(std::string id, const Bytes &p, bool bad_sum = false) {
  Bytes b(37);
  b[0] = 0, put32(&b[1], p.size()), sha256(p.data(), p.size(), &b[5]);
  if (bad_sum) b[9] ^= 1;
  Bytes i = ident(id);
  b.insert(b.end(), i.begin(), i.end());
  return b;
}
static int data(const Bytes &p, uint32_t at, uint32_t n) {
  Bytes b(4);
  put32(&b[0], at), n = min<size_t>(n, p.size() - at), b.insert(b.end(), p.begin() + at, p.begin() + at + n);
  return ask(OP_DATA, b);
}
static int install(std::string id, const Bytes &p) {
  if (int s = ask(OP_BEGIN, begin(id, p))) return s;
  for (uint32_t at = val(); at < p.size(); at = val())
    if (int s = data(p, at, 247)) return s;
  return ask(OP_FINISH);
}
static void str(Bytes &b, std::string s) { b.push_back(s.size()), b.insert(b.end(), s.begin(), s.end()); }
static void two(Bytes &b, int v) { b.push_back(v), b.push_back(v >> 8); }
struct Part { std::string name; int hidden, scale, dx, dy; };
struct Add { int kind, scale, x, y; uint32_t c; std::string words; };
static Bytes look_make(std::vector<Part> parts, std::vector<std::pair<std::string, uint32_t>> colors = {}, std::vector<Add> adds = {}) {
  Bytes b{STYLE_V, (uint8_t)parts.size()};
  for (auto &p : parts) str(b, p.name), b.push_back(p.hidden), b.push_back(p.scale), two(b, p.dx), two(b, p.dy);
  b.push_back(colors.size());
  for (auto &c : colors) str(b, c.first), b.push_back(c.second >> 16), b.push_back(c.second >> 8), b.push_back(c.second);
  b.push_back(adds.size());
  for (auto &a : adds) b.push_back(a.kind), b.push_back(a.scale), two(b, a.x), two(b, a.y), b.push_back(a.c >> 16), b.push_back(a.c >> 8), b.push_back(a.c), str(b, a.words);
  return b;
}
static Bytes piece(std::string id, int size, int at, const Bytes &p, int n) {
  Bytes b = ident(id);
  two(b, size), two(b, at);
  if (n) b.insert(b.end(), p.begin() + at, p.begin() + at + n);
  return b;
}
static int put(std::string id, const Bytes &p, int room = 200) {
  size_t at = 0;
  do {
    const int n = min<int>(room, p.size() - at);
    if (int s = ask(OP_STYLE, piece(id, p.size(), at, p, n))) return s;
    at += n;
  } while (at < p.size());
  return 0;
}
static Bytes get(std::string id) {
  Bytes all;
  for (;;) {
    Bytes b = ident(id);
    two(b, all.size());
    if (ask(OP_STYLE_GET, b)) return {1, 2, 3};
    const size_t size = get16(out + 3);
    all.insert(all.end(), out + 5, out + out_n);
    if (all.size() >= size) return all;
  }
}
static const Shape &sh(int i) { return face_front->s[i]; }

int main() {
  host_dir();
  FaceState s = {2026, 10, 9, 36, 5, 25, 11, 87, 0, 1, 1, BT_S_CONNECTED};
  faces_begin(s), store_start("");
  const std::string lua =
      "local A = color('ink', 0x112233) function draw(w) rect(0, 0, 410, 502, 0, color('back', 0)) part('box', 100, 100) rect(90, 90, 20, 20, 4, A) "
      "key('play', 90, 90, 20, 20) part('word', 200, 300) text('mid', 'Hi', 200, 300, 0xFFFFFF) line(200, 320, 220, 320, 2, 5) part() circle(9, 9, 3, 7) end "
      "function preview() part('box', 0, 0) rect(-10, -10, 20, 20, 0, A) end";
  Bytes p = pack_make({{"manifest.json", mani("one")}, {"main.lua", lua}});
  CK(ask(OP_STYLE, piece("one", 0, 0, {}, 0)) == ST_NOT_FOUND);
  CK(install("one", p) == 0 && get("one").empty());
  CK(face_front->n == 5 && sh(1).x == 90 && sh(1).c == 0x112233 && face_front->keys_n == 1);

  const Bytes a = look_make({{"box", 0, 200, 50, -20}, {"word", 1, 100, 0, 0}, {"gone", 0, 50, 1, 1}}, {{"ink", 0xFF8800}, {"nothing", 1}}, {{ADD_TEXT, 150, 205, 400, 0x00FF00, "\u041F\u0440\u0438\u0432\u0435\u0442"}, {ADD_BATTERY, 100, 205, 450, 9, ""}});
  const uint32_t rev = faces_rev;
  CK(put("one", a, 30) == 0 && get("one") == a && faces_rev != rev);
  CK(face_front->n == 6 && sh(1).x == 130 && sh(1).y == 60 && sh(1).x1 == 40 && sh(1).r == 8 && sh(1).c == 0xFF8800);
  CK(face_front->keys[0].x == 130 && face_front->keys[0].w == 40);
  CK(!strcmp(face_front->text + sh(3).at, "\u041F\u0440\u0438\u0432\u0435\u0442") && sh(3).k == 1.5f && sh(4).kind == SH_BATTERY && !strcmp(face_front->text + sh(5).at, "87%"));
  CK(rt_now->parts_n == 4 && rt_now->parts[0].x0 == 130 && rt_now->parts[1].drawn && !strcmp(rt_now->parts[2].name, "+0") && rt_now->colors_n == 2 && rt_now->colors[0].own == 0x112233);
  previews_make(); CK(mini_of("one")->list->s[0].c == 0xFF8800 && mini_of("one")->list->s[0].x == -10);

  rt_close(rt_now), rt_now = nullptr, faces_n = 0, *face_cur = 0, store_start("");
  CK(rt_now && sh(1).c == 0xFF8800 && get("one") == a);
  CK(install("one", pack_make({{"manifest.json", mani("one", 2)}, {"main.lua", lua}})) == 0 && sh(1).c == 0xFF8800);
  CK(install("two", pack_make({{"manifest.json", mani("two")}, {"main.lua", lua}})) == 0 && sh(1).c == 0x112233);
  const uint32_t shown = face_shown;
  CK(put("one", look_make({}, {{"ink", 5}})) == 0 && face_shown == shown && sh(1).c == 0x112233 && ask(OP_USE, ident("one")) == 0 && sh(1).c == 5);
  CK(put("one", {}) == 0 && get("one").empty() && sh(1).c == 0x112233 && access(path("s/one"), 0) != 0);

  CK(put("one", a) == 0);
  CK(ask(OP_STYLE, piece("one", a.size(), 10, a, 10)) == ST_BAD_OFFSET && get16(out + 3) == 0 && get("one") == a);
  CK(ask(OP_STYLE, piece("one", a.size(), 0, a, 10)) == 0 && ask(OP_STYLE, piece("one", a.size(), 20, a, 5)) == ST_BAD_OFFSET && get16(out + 3) == 10);
  CK(ask(OP_STYLE, piece("two", a.size(), 10, a, 5)) == ST_BAD_OFFSET && get("one") == a);
  CK(ask(OP_STYLE, piece("one", STYLE_MAX + 1, 0, a, 5)) == ST_TOO_BIG && ask(OP_STYLE) == ST_BAD_REQUEST && ask(OP_STYLE, {200, 'o'}) == ST_BAD_REQUEST && ask(OP_STYLE_GET, ident("one")) == ST_BAD_REQUEST);
  auto bad = [&](const Bytes &b) { return put("one", b) == ST_BAD_REQUEST && get("one") == a && sh(1).c == 0xFF8800; };
  CK(bad({9})); CK(bad({STYLE_V})); CK(bad(look_make({{"box", 0, 49, 0, 0}}))); CK(bad(look_make({{"box", 0, 201, 0, 0}}))); CK(bad(look_make({{"box", 0, 100, 5000, 0}})));
  CK(bad(look_make({{"Box", 0, 100, 0, 0}}))); CK(bad(look_make({{"", 0, 100, 0, 0}}))); CK(bad(look_make({{"abcdefghijklmnop", 0, 100, 0, 0}})));
  CK(bad(look_make({}, {}, {{0, 100, 1, 1, 1, ""}}))); CK(bad(look_make({}, {}, {{ADD_END, 100, 1, 1, 1, ""}}))); CK(bad(look_make({}, {}, {{ADD_TEXT, 100, 1, 1, 1, std::string(41, 'x')}})));
  CK(bad(look_make(std::vector<Part>(17, {"box", 0, 100, 0, 0})))); Bytes more = a; more.push_back(0); CK(bad(more));

  std::vector<Part> parts; std::vector<std::pair<std::string, uint32_t>> colors; std::vector<Add> adds;
  std::string all = "function draw(w) ";
  for (int i = 0; i < 16; i++) {
    const std::string n = "abcdefghijklm" + std::string(1, 'a' + i);
    parts.push_back({n, 0, 200, i, i}), colors.push_back({n, 0xABCDEFu + i});
    all += "part('" + n + "', 5, 5) for i = 1, 32 do circle(9, 9, 3, color('" + n + "', 1)) end ";
  }
  for (int i = 0; i < 8; i++) adds.push_back({i % 8 + 1, 200, 205, 60 * i, 1, std::string(40, 'W')});
  const Bytes full = look_make(parts, colors, adds);
  printf("style: the largest is %zu bytes of %d\n", full.size(), STYLE_MAX);
  CK(full.size() <= STYLE_MAX && install("full", pack_make({{"manifest.json", mani("full")}, {"main.lua", all + "end"}})) == 0);
  CK(put("full", full) == 0 && get("full") == full && face_front->n > SHAPES_MAX && face_front->n <= SHAPES_MAX + SHAPES_ADDS && rt_now->parts_n == PARTS_ALL);
  CK(ask(OP_REMOVE, ident("full")) == 0 && access(path("s/full"), 0) != 0);
  auto drw = [&](std::string l, const char *say) { return install("x", pack_make({{"manifest.json", mani("x")}, {"main.lua", l}})) == ST_BAD_PACKAGE && words().find(say) != std::string::npos; };
  CK(drw("function draw() for i = 1, 17 do part('a' .. i, 1, 1) end end", "too many parts")); CK(drw("function draw() for i = 1, 17 do color('a' .. i, 1) end end", "too many colors"));
  CK(drw("part('a', 1, 1) function draw() end", "only in draw")); CK(drw("function draw() part('A', 1, 1) end", "a bad name")); CK(drw("function draw() color('a') end", "number"));

  std::vector<uint16_t> band(LCD_W * 32);
  srand(3);
  int took = 0;
  for (int i = 0; i < 4000; i++) {
    Bytes b = i & 1 ? a : full;
    for (int k = 1 + rand() % 3; k--;) b[rand() % b.size()] = rand();
    took += put("one", b) == 0;
    fb = band.data();
    if (i % 20 == 0) for (clip0 = 0; clip0 < LCD_H; clip0 += 32) clip1 = min(LCD_H, clip0 + 32), draw_dx = i % 3 * 7 - 7, shapes_draw(*face_front, rt_now->blob);
    CK(rt_now);
  }
  for (float k = 0.5f; k <= 2; k += 0.01f) for (int f = 0; f < 6; f++) for (int x : {-30, 5, 400}) {
    float q = k; const Font &g = font_near(f, q);
    for (clip0 = 0; clip0 < LCD_H; clip0 += 32) clip1 = min(LCD_H, clip0 + 32), text_scaled(g, "12:34", x, 20 + f * 90, 0xFFFFFF, x % 3 ? LEFT : CENTER, q);
  }
  printf("style: %d checks, %d failed (of 4000 spoiled styles %d taken)\n", checks, fails, took);
  host_wipe();
  return fails != 0;
}
