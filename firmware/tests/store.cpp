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
static int install(std::string id, const Bytes &p, uint8_t kind = K_FACE) {
  Bytes b = begin(id, p);
  b[0] = kind;
  if (int s = ask(OP_BEGIN, b)) return s;
  for (uint32_t at = val(); at < p.size(); at = val())
    if (int s = data(p, at, 247)) return s;
  return ask(OP_FINISH);
}
static void restart(const char *crashed = "") {
  if (up.f) fclose(up.f);
  rt_close(rt_now), rt_now = nullptr, memset(&up, 0, sizeof up), faces_n = themes_n = 0, *face_cur = 0, up_done_set = false, store_ok = false;
  store_start(crashed);
}
static bool on(const char *id) { return rt_now && !strcmp(rt_now->man.id, id) && !strcmp(face_cur, id); }
static size_t files() { size_t n = 0; for (int i = 0; i < faces_n; i++) { struct stat s; n += stat(path("p", faces[i].id), &s) == 0; } return n; }

int main(int c, char **v) {
  host_dir();
  FaceState s = {2026, 10, 9, 36, 5, 25, 11, 87, 0, 1, 1, BT_S_CONNECTED};
  faces_begin(s);
  CK(ask(OP_LIST, {0}) == ST_NO_STORE);
  store_start("");
  const Bytes dig = load(std::string(v[1]) + "/digital.owp"), dial = load(std::string(v[1]) + "/dial.owp");
  CK(dig.size() > 500 && dial.size() > 500);
  CK(ask(OP_HELLO) == 0 && out[3] == PROTO_V && out[4] == ENGINE_V && out[5] == 1);
  CK(ask(OP_LIST, {0}) == ST_NOT_FOUND && !rt_now);

  CK(install("digital", dig) == 0 && on("digital") && face_front->n > 5 && face_front->keys_n == 3);
  CK(ask(OP_FINISH) == 0);
  CK(install("dial", dial) == 0 && on("dial") && faces_n == 2);
  CK(ask(OP_LIST, {0}) == 0 && out[3] == 2 && (out[5] & 1) && ask(OP_LIST, {1}) == 0 && !(out[5] & 1));
  CK(ask(OP_USE, ident("digital")) == 0 && on("digital"));
  CK(ask(OP_USE, ident("nothing")) == ST_NOT_FOUND && on("digital"));
  restart(); CK(on("digital") && faces_n == 2);
  CK(install("dial", script("dial", "function draw(w) circle(9,9,3,1) end", 7)) == 0 && faces_n == 2 && faces[0].version == 7);
  CK(install("dial", dial) == 0 && faces[0].version == 2);

  const std::string big = "function draw(w) circle(9,9,3,1) end --" + std::string(200000, 'x');
  const Bytes bg = script("big", big);
  CK(ask(OP_BEGIN, begin("big", bg)) == 0 && val() == 0);
  uint32_t at = 0;
  while (at < 100000) { CK(data(bg, at, 247) == 0); at = val(); }
  CK(data(bg, at + 247, 247) == ST_BAD_OFFSET && val() == at);
  CK(data(bg, at - 247, 247) == 0 && val() == at);
  CK(ask(OP_FINISH) == ST_INCOMPLETE && val() == at);
  CK(ask(OP_BEGIN, begin("big", bg)) == 0 && val() == at);
  fflush(up.f), truncate(path("up/data"), up.synced + 1000);
  const uint32_t kept = up.synced + 1000;
  restart(); CK(on("dial") && ask(OP_BEGIN, begin("big", bg)) == 0 && val() == kept && kept > 60000);
  CK(install("big", bg) == 0 && on("big"));
  CK(ask(OP_BEGIN, begin("big", bg)) == 0 && data(bg, 0, 247) == 0 && ask(OP_BEGIN, begin("dial", dial)) == 0 && val() == 0);
  CK(ask(OP_ABORT) == 0 && data(dial, 0, 100) == ST_NO_UPLOAD && access(path("up/data"), 0) != 0);

  auto bad = [&](std::string id, const Bytes &p, int want, const char *say = "") {
    const uint32_t shown = face_shown; const int n = faces_n;
    const int got = install(id, p);
    const bool ok = got == want && words().find(say) != std::string::npos && face_shown == shown && faces_n == n && on("big") && access(path("up/data"), 0) != 0;
    if (!ok) printf("  got %d \"%s\", wanted %d \"%s\"\n", got, words().c_str(), want, say), ask(OP_USE, ident("big"));
    return ok;
  };
  CK(ask(OP_BEGIN, begin("dial", dial, true)) == 0); for (uint32_t a = 0; a < dial.size(); a = val()) data(dial, a, 247);
  CK(ask(OP_FINISH) == ST_BAD_SUM && on("big") && faces_n == 3);
  Bytes x = dial; x[0] = 'X'; CK(bad("dial", x, ST_BAD_PACKAGE, "not a package"));
  x = dial; x.pop_back(); CK(bad("dial", x, ST_BAD_PACKAGE, "cut short"));
  x = dial; x.push_back(0); CK(bad("dial", x, ST_BAD_PACKAGE, "extra"));
  x = dial; x[4] = 0; CK(bad("dial", x, ST_BAD_PACKAGE)); x[4] = 33; CK(bad("dial", x, ST_BAD_PACKAGE));
  x = dial; put32(&x[6 + 1 + 13], 0xFFFFFFF0); CK(bad("dial", x, ST_BAD_PACKAGE, "cut short"));
  CK(bad("dial", pack_make({{"main.lua", "x"}, {"manifest.json", mani("dial")}}), ST_BAD_PACKAGE, "not first"));
  CK(bad("dial", pack_make({{"manifest.json", mani("dial")}}), ST_BAD_PACKAGE, "no main.lua"));
  for (std::string n : {"../x", "a/b", ".x", "A", ""}) CK(bad("dial", pack_make({{"manifest.json", mani("dial")}, {"main.lua", ""}, {n, ""}}), ST_BAD_PACKAGE, "bad file name"));
  CK(bad("dial", pack_make({{"manifest.json", mani("dial")}, {"main.lua", ""}, {"main.lua", ""}}), ST_BAD_PACKAGE, "twice"));
  auto m = [&](std::string j) { return pack_make({{"manifest.json", j}, {"main.lua", "function draw() end"}}); };
  for (std::string j : {"", "{", "[]", "{}", "{\"id\": \"dial\"}", "{\"id\": 5}", "{\"id\": \"../../cur\", \"name\": \"x\", \"type\": \"face\", \"engine\": 1}",
                        "{\"id\": \"dial\", \"name\": \"\", \"type\": \"face\", \"engine\": 1}", "{\"id\": \"dial\", \"name\": \"\xd0\x96\", \"type\": \"face\", \"engine\": 1}",
                        "{\"id\": \"dial\", \"name\": \"aaaaaaaaaaaaaaaaaaaaaaaaaa\", \"type\": \"face\", \"engine\": 1}", "{\"id\": \"dial\", \"name\": \"x\", \"type\": \"game\", \"engine\": 1}"})
    CK(bad("dial", m(j), ST_BAD_PACKAGE));
  CK(bad("dial", m(mani("dial", 1, ", \"x\": " + std::string(500, '[') )), ST_BAD_PACKAGE));
  CK(bad("dial", m("{\"id\": \"dial\", \"name\": \"x\", \"type\": \"face\", \"version\": 1, \"engine\": 8}"), ST_BAD_PACKAGE, "newer firmware"));
  CK(bad("dial", script("other", "function draw() end"), ST_BAD_PACKAGE, "another id"));
  CK(bad("dial", pack_make({{"manifest.json", mani("dial")}, {"main.lua", "function draw() end"}, {"p", std::string("OWI1\x05\0\x05\0\0\0\0\0", 12)}}), ST_BAD_PACKAGE, "picture"));
  CK(ask(OP_BEGIN, begin("../x", dial)) == ST_BAD_REQUEST && ask(OP_BEGIN, {0, 1, 2}) == ST_BAD_REQUEST && ask(OP_REMOVE, ident("../cur")) == ST_BAD_REQUEST);
  x = begin("dial", dial), put32(&x[1], PACK_MAX + 1); CK(ask(OP_BEGIN, x) == ST_TOO_BIG);
  room_free = 70000; CK(ask(OP_BEGIN, begin("big", bg)) == ST_NO_SPACE); room_free = 20 << 20;
  CK(ask(0) == ST_BAD_OP && ask(99) == ST_BAD_OP && ask(OP_PREVIEWS) == ST_BAD_OP && ask(OP_FORMAT, {'E', 'R', 'A', 'S', 'E'}) == ST_BAD_REQUEST);

  auto lua = [&](std::string l, const char *say = "") { return bad("dial", script("dial", l), ST_BAD_PACKAGE, say); };
  auto drw = [&](std::string l, const char *say = "") { return lua("function draw(w) " + l + " end", say); };
  CK(lua("x = = 1", "main.lua:1:")); CK(lua("", "no draw()")); CK(lua("draw = 5", "no draw()")); CK(lua("\x1bLua", "")); CK(lua("rect(1,1,1,1,1,1)", "only in draw"));
  CK(lua("while true do end", "too slow")); CK(drw("while true do end", "too slow")); CK(drw("local function f() return f() end f()", "too slow"));
  CK(drw("local function f() return 1 + f() end f()", "")); CK(drw("local t = {} while true do t[#t + 1] = {} end", ""));
  CK(drw("local s = 'x' while true do s = s .. s end", "")); CK(drw("string.rep('', 1 << 30) error('done')", "done"));
  CK(drw("string.rep('x', 1e9)", "")); CK(drw("table.sort({3, 1, 2, 5, 4}, function() while true do end end)", "too slow"));
  const std::string far = "local t = {} for i = 30, 0, -1 do t[1 << i] = 1 end if #t < 1000000 then error('short ' .. #t) end ";
  CK(drw(far + "table.insert(t, 1, 1)", "too long")); CK(drw(far + "table.remove(t, 1)", "too long"));
  CK(drw("tostring(nil)() ", "")); CK(drw("error({})", "error")); CK(drw("error('\\1\\200x')", ""));
  for (const char *g : {"pcall", "xpcall", "loadstring", "loadfile", "dofile", "require", "io", "os", "debug", "coroutine", "package", "setmetatable", "getmetatable", "rawset",
                        "collectgarbage", "print", "_G", "string.find", "string.match", "string.gmatch", "string.gsub", "string.dump", "string.pack", "table.move", "(''):find", "utf8", "save", "load", "wake"})
    CK(!strcmp(g, "(''):find") ? drw("(''):find('x')", "find") : drw(std::string("if ") + g + " == nil then error('gone') end", "gone"));
  CK(drw("for i = 1, 600 do circle(1, 1, 1, 1) end", "too many shapes")); CK(drw("for i = 1, 100 do rect(0, 0, 410, 502, 0, 1) end", "too much to draw"));
  CK(drw("for i = 1, 100 do text('small', string.rep('x', 100), 1, 1, 1) end", "too much text")); CK(drw("text('huge', 'x', 1, 1, 1)", "no such font"));
  CK(drw("circle(0/0, 1, 1, 1)", "not a number")); CK(drw("image('x', 1, 1)", "no such picture")); CK(drw("image('main.lua', 1, 1)", "no such picture"));
  CK(lua("function draw() end function preview() circle(0, 0, 200, 1) end", "outside its card")); CK(lua("function draw() end preview = function() error('p') end", "p"));
  const std::vector<std::string> deep = {std::string(5000, '('), std::string(5000, '{'), [] { std::string r; for (int i = 0; i < 3000; i++) r += "function() return "; return "x = " + r; }(),
      [] { std::string r; for (int i = 0; i < 3000; i++) r += "do "; return r; }(), [] { std::string r; for (int i = 0; i < 3000; i++) r += "-"; return "x = " + r + "1"; }(),
      [] { std::string r; for (int i = 0; i < 3000; i++) r += "a.b[a["; return "x = " + r; }(), [] { std::string r; for (int i = 0; i < 3000; i++) r += "for i=f(function() "; return r; }()};
  for (auto &l : deep) CK(lua(l, ""));
  CK(drw("local t = {} table.sort({3, 2, 1}, function(a, b) local function f(n) if n == 0 then return 1 end table.sort({2, 1}, function() return f(n - 1) end) end f(500) end)", ""));

  CK(install("wild", pack_make({{"manifest.json", mani("wild")}, {"main.lua",
      "function draw(w) for _, x in ipairs{-1e9, -411, -1, 0, 0.5, 205, 409, 410, 1e9, math.huge, -math.huge} do for _, r in ipairs{-5, 0, 1, 7} do "
      "circle(x, x, r, 1) ring(x, 100, r, 9, 1, 2) rect(x, x, r, 9, 99, 4) text('mid', 'Wj\\200\\0261', x, x, 5, r > 0 and 'right' or 'left') "
      "icon('battery', x, x, 1, 2, x) image('p', x, 500 + r) image('q', 409, x) end line(x, 0, 100, 9, 2, 3) end key('play', -1e9, 0, 1e9, 1e9) end "
      "function preview() image('q', 0, 0) end"},
      {"p", std::string("OWI1\x03\0\x02\0\1\0\0\0", 12) + std::string(18, '\x80')}, {"q", std::string("OWI1\x05\0\x04\0\0\0\0\0", 12) + std::string(40, 'x')}})) == 0);
  std::vector<uint16_t> band(LCD_W * 32);
  fb = band.data();
  for (int dx : {-LCD_W, -7, 0, LCD_W}) for (clip0 = 0; clip0 < LCD_H; clip0 += 32) clip1 = min(LCD_H, clip0 + 32), draw_dx = dx, shapes_draw(*face_front, rt_now->blob);
  draw_dx = 0;
  previews_make(); CK(mini_of("wild") && mini_of("wild")->blob && mini_of("dial") && !mini_of("dial")->blob && !mini_of("big")->blob);
  CK(ask(OP_REMOVE, ident("wild")) == 0 && !on("wild") && rt_now); CK(ask(OP_USE, ident("big")) == 0);

  CK(install("late", script("late", "function draw(w) if w.min == 10 then while true do end end circle(1, 1, 1, 1) end")) == 0 && on("late"));
  s.min = 10, face_update(s); CK(!rt_now && !strcmp(face_cur, "late") && strstr(faces[face_find("late")].err, "too slow"));
  s.min = 11, face_update(s); CK(!rt_now); CK(ask(OP_USE, ident("late")) == 0 && on("late"));
  restart("late"); CK(!rt_now && !strcmp(face_cur, "late") && strstr(faces[face_find("late")].err, "crashed"));
  CK(ask(OP_REMOVE, ident("late")) == 0 && rt_now && faces_n == 3);
  ask(OP_BEGIN, begin("big", bg)); restart("install"); CK(!up.on && access(path("up/data"), 0) != 0 && rt_now);
  store_safe = true; restart("dial"); CK(!rt_now && faces_n == 3); CK(ask(OP_USE, ident("digital")) == 0 && on("digital")); store_safe = false;
  { std::ofstream(path("p", "junk")) << "junk"; std::ofstream(path("p", "empty")); std::ofstream(path("cur")) << "junk"; }
  restart(); CK(faces_n == 5 && !rt_now && *faces[face_find("junk")].err && *faces[face_find("empty")].err);
  CK(ask(OP_REMOVE, ident("junk")) == 0 && rt_now && ask(OP_REMOVE, ident("empty")) == 0 && faces_n == 3 && files() == 3);
  { std::ofstream(path("cur")) << "../../x"; } restart(); CK(rt_now && id_ok(face_cur, strlen(face_cur)));
  { std::ofstream(path("up/meta")) << "zz"; } restart(); CK(!up.on);

  for (const char *i : {"big", "dial", "digital"}) { CK(ask(OP_REMOVE, ident(i)) == 0 && access(path("p", i), 0) != 0); }
  CK(faces_n == 0 && !rt_now && !*face_cur && ask(OP_REMOVE, ident("dial")) == ST_NOT_FOUND); restart(); CK(faces_n == 0 && !rt_now);
  for (int i = 0; i < FACES_MAX; i++) CK(install("f" + std::to_string(i), script("f" + std::to_string(i), "function draw() end")) == 0);
  CK(install("more", script("more", "function draw() end")) == ST_FULL && install("f3", script("f3", "function draw() end", 2)) == 0);

  auto theme = [](std::string id, std::string acc = "#3CC8B4", std::string more = "") {
    std::string j = "{", m = mani(id);
    for (const char *k : THEME_KEYS) j += std::string(j.size() > 1 ? ", \"" : "\"") + k + "\": \"" + (!strcmp(k, "accent") ? acc : "#102030") + "\"";
    return pack_make({{"manifest.json", m.replace(m.find("\"face\""), 6, "\"theme\"")}, {"theme.json", j + more + "}"}});
  };
  auto worn = [](const char *id, uint32_t acc) { const uint8_t *c = theme_next.rgb[TH_ACC]; return !strcmp(theme_id(), id) && (uint32_t)(c[0] << 16 | c[1] << 8 | c[2]) == acc; };
  const std::string was = face_cur; const uint32_t drawn = face_shown;
  CK(install("tide", theme("tide"), K_THEME) == 0 && worn("tide", 0x3CC8B4) && themes_n == 1);
  CK(install("ember", theme("ember", "#ff7A45", ", \"second\": \"#FFD166\", \"face\": \"dial\", \"x\": [1, {}]"), K_THEME) == 0 && worn("ember", 0xFF7A45) && themes_n == 2);
  CK(ask(OP_HELLO) == 0 && out[out_n - 2] == 2 && out[out_n - 1] == THEMES_MAX);
  CK(ask(OP_LIST, {(uint8_t)faces_n}) == 0 && out[3] == faces_n + 2 && out[5] == 9 && ask(OP_LIST, {(uint8_t)(faces_n + 1)}) == 0 && out[5] == 8 && ask(OP_LIST, {(uint8_t)(faces_n + 2)}) == ST_NOT_FOUND);
  CK(ask(OP_USE, ident("tide")) == 0 && worn("tide", 0x3CC8B4)); restart(); CK(themes_n == 2 && worn("tide", 0x3CC8B4));
  auto no = [&](const Bytes &p, const char *say, uint8_t kind = K_THEME) { const int r = install("ember", p, kind); const bool ok = r == ST_BAD_PACKAGE && words().find(say) != std::string::npos && worn("tide", 0x3CC8B4) && themes_n == 2 && access(path("up/data"), 0) != 0; if (!ok) printf("  got %d \"%s\", wanted \"%s\"\n", r, words().c_str(), say); return ok; };
  for (const char *a : {"3CC8B4", "#3CC8B", "#3CC8BG", "#-1C8B4", "", "#3CC8B44", "# 3CC8B"}) CK(no(theme("ember", a), ""));
  CK(no(theme("ember", "#000000", ", "), "bad theme.json") && no(theme("ember", "#000000", "} x"), "bad theme.json") && no(theme("ember", "#000000", ", \"off\": 5"), "#rrggbb"));
  { std::string j = mani("ember"); j.replace(j.find("\"face\""), 6, "\"theme\"");
    CK(no(pack_make({{"manifest.json", j}, {"theme.json", "{}"}}), "bad theme.json") && no(pack_make({{"manifest.json", j}, {"theme.json", ""}}), "bad theme.json") && no(pack_make({{"manifest.json", j}, {"theme.json", "{\"accent\": \"#000000\"}"}}), "not all"));
    CK(no(pack_make({{"manifest.json", j}, {"main.lua", "function draw() end"}}), "no theme.json"));
    j.replace(j.find("\"engine\": 1"), 11, "\"engine\": 8"); CK(no(pack_make({{"manifest.json", j}, {"theme.json", "{}"}}), "newer firmware")); }
  CK(no(script("ember", "function draw() end"), "another type") && no(theme("ember"), "a theme has this id", K_FACE) && no(theme("ember"), "a theme has this id", K_APP));
  CK(install("f3", theme("f3"), K_THEME) == ST_BAD_PACKAGE && words() == "a face has this id" && install("x", theme("x"), KINDS) == ST_BAD_REQUEST);
  { const Bytes t = theme("ember", "#010203"); Bytes b = begin("ember", t); b[0] = K_THEME; CK(ask(OP_BEGIN, b) == 0 && data(t, 0, 50) == 0); restart(); CK(ask(OP_BEGIN, b) == 0 && val() == 50 && install("ember", t, K_THEME) == 0 && worn("ember", 0x010203)); }
  CK(ask(OP_REMOVE, ident("tide")) == 0 && worn("ember", 0x010203) && themes_n == 1 && access(path("p", "tide"), 0) != 0 && ask(OP_USE, ident("tide")) == ST_NOT_FOUND);
  CK(ask(OP_REMOVE, ident("ember")) == 0 && worn("", 0x4C8DFF) && themes_n == 0);
  CK(install("tide", theme("tide"), K_THEME) == 0 && worn("tide", 0x3CC8B4)); remove(path("p", "tide")); restart(); CK(worn("", 0x4C8DFF) && themes_n == 0);
  for (int i = 0; i < THEMES_MAX; i++) CK(install("t" + std::to_string(i), theme("t" + std::to_string(i)), K_THEME) == 0);
  CK(install("more", theme("more"), K_THEME) == ST_FULL && install("t3", theme("t3", "#111111"), K_THEME) == 0 && worn("t3", 0x111111));
  { std::ofstream(path("p", "t4")) << "junk"; } CK(ask(OP_USE, ident("t4")) == ST_BAD_PACKAGE && worn("t3", 0x111111) && *themes[info_find(themes, themes_n, "t4")].err);
  for (int i = 0; i < 20000; i++) {
    Bytes p = theme("t3"); for (int k = 1 + rand() % 3; k--;) p[rand() % p.size()] = rand();
    uint8_t *b = (uint8_t *)malloc(p.size()); memcpy(b, p.data(), p.size()); Manifest m; ThemeColors q; theme_open(b, p.size(), m, q); free(b);
  }
  for (int i = 0; i < THEMES_MAX; i++) CK(ask(OP_REMOVE, ident("t" + std::to_string(i))) == 0);
  CK(themes_n == 0 && worn("", 0x4C8DFF) && was == face_cur && faces_n == FACES_MAX);

  uint8_t f[FRAME_MAX], g[FRAME_MAX + 2]; char line[LINE_MAX_];
  for (int n = 2; n <= FRAME_MAX; n++) { for (int i = 0; i < n; i++) f[i] = rand(); const size_t k = line_make(f, n, line);
    CK(k <= LINE_MAX_ && line_read(line + 1, k - 2, g) == (size_t)n && !memcmp(f, g, n)); line[1 + rand() % (k - 2)] ^= 1; CK(line_read(line + 1, k - 2, g) == 0 || memcmp(f, g, n) == 0); }

  srand(1);
  int ran = 0;
  for (int i = 0; i < 6000; i++) {
    Bytes p = i & 1 ? dig : dial;
    for (int k = 1 + rand() % 4; k--;) p[rand() % (i % 3 ? p.size() : 120)] = rand();
    uint8_t *b = (uint8_t *)psram(p.size()); memcpy(b, p.data(), p.size());
    char err[80]; if (face_try(b, p.size(), "x", err, sizeof err)) ran++, face_take(false);
  }
  for (int i = 0; i < 20000; i++) { Bytes q(2 + rand() % 60); for (auto &y : q) y = rand(); q[0] = 1 + rand() % 8; if (q[0] == OP_BEGIN && i & 1) q = begin("noise", dig), q.insert(q.begin(), {OP_BEGIN, 1}); store_handle(q.data(), q.size(), out); }
  CK(faces_n == FACES_MAX);
  printf("store: %d checks, %d failed (of 6000 spoiled packages %d still ran)\n", checks, fails, ran);
  host_wipe();
  return fails != 0;
}
