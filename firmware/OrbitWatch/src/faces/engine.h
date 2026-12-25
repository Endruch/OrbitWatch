#pragma once
extern "C" {
#include "../lua/lua.h"
#include "../lua/lauxlib.h"
#include "../lua/lualib.h"
}
#include <esp_heap_caps.h>
#include "../gfx/shapes.h"

#define ENGINE_MEM (1024 * 1024)
#define LOAD_OPS 3000000
#define DRAW_OPS 500000
#define LOAD_MS 1500
#define DRAW_MS 400
#define HOOK_OPS 1000

enum { BT_S_OFF, BT_S_ON, BT_S_CONNECTED };
struct FaceState {
  int16_t year;
  int8_t hour, min, sec, wday, day, mon;
  int8_t battery;
  uint8_t charging, h24, secs, bt;
};
enum { KEY_S_PLAY, KEY_S_NEXT, KEY_S_PREV };

#define APP_DATA 4096
#define WAKE_MIN 40
struct AppData { bool dirty; uint16_t n; char b[APP_DATA]; };
struct AppTap { int16_t x, y; bool hit; FaceState w; };

static void faces_lock();
static void faces_unlock();

struct Runtime {
  lua_State *L;
  const uint8_t *blob;
  size_t blob_n, used;
  Pack pack;
  Manifest man;
  ShapeList *out;
  bool small;
  AppData *data;
  uint32_t wake;
  uint32_t ops, ops_max, t0, ms_max;
};

static void *psram(size_t n) { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM); }

static void *rt_alloc(void *ud, void *p, size_t was, size_t n) {
  Runtime *r = (Runtime *)ud;
  if (!p) was = 0;
  if (!n) {
    heap_caps_free(p), r->used -= was;
    return nullptr;
  }
  if (n > was && r->used + r->blob_n + (n - was) > ENGINE_MEM) return nullptr;
  void *q = heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM);
  if (q) r->used += n - was;
  return q;
}
static Runtime *rt_of(lua_State *L) { return *(Runtime **)lua_getextraspace(L); }
static void rt_hook(lua_State *L, lua_Debug *) {
  Runtime *r = rt_of(L);
  r->ops += HOOK_OPS;
  if (r->ops > r->ops_max || millis() - r->t0 > r->ms_max) luaL_error(L, "too slow");
}

static float arg_n(lua_State *L, int i, float lo, float hi) {
  const float v = luaL_checknumber(L, i);
  if (v != v) luaL_argerror(L, i, "not a number");
  return v < lo ? lo : v > hi ? hi : v;
}
static float arg_xy(lua_State *L, int i) { return arg_n(L, i, -2000, 2000); }
static float arg_px(lua_State *L, int i) { return floorf(arg_xy(L, i)); }
static uint32_t arg_c(lua_State *L, int i) { return (uint32_t)luaL_checkinteger(L, i) & 0xFFFFFF; }

static Shape &shape_add(lua_State *L, ShapeKind kind) {
  Runtime *r = rt_of(L);
  if (!r->out) luaL_error(L, "draws only in draw() and preview()");
  if (r->out->n >= SHAPES_MAX) luaL_error(L, "too many shapes");
  Shape &s = r->out->s[r->out->n];
  memset(&s, 0, sizeof s), s.kind = kind;
  return s;
}
static int shape_done(lua_State *L, float x0, float y0, float x1, float y1, float per_px) {
  Runtime *r = rt_of(L);
  const int half_w = r->man.app ? 22 : 84, half_h = r->man.app ? 22 : 99;
  if (r->small && (x0 < -half_w || x1 > half_w || y0 < -half_h || y1 > half_h)) luaL_error(L, "the preview is outside its card");
  const float w = fminf(x1, LCD_W) - fmaxf(x0, 0), h = fminf(y1, LCD_H) - fmaxf(y0, 0);
  r->out->cost += 50 + (r->small ? (x1 - x0) * (y1 - y0) * per_px : w > 0 && h > 0 ? w * h * per_px : 0);
  if (r->out->cost > SHAPES_COST) luaL_error(L, "too much to draw");
  r->out->n++;
  return 0;
}
static int l_rect(lua_State *L) {
  Shape &s = shape_add(L, SH_RECT);
  s.x = arg_px(L, 1), s.y = arg_px(L, 2), s.x1 = floorf(arg_n(L, 3, 0, 4000)), s.y1 = floorf(arg_n(L, 4, 0, 4000));
  s.r = floorf(arg_n(L, 5, 0, 2000)), s.c = arg_c(L, 6);
  return shape_done(L, s.x, s.y, s.x + s.x1, s.y + s.y1, s.r > 0 ? 0.3f : 0.125f);
}
static int l_circle(lua_State *L) {
  Shape &s = shape_add(L, SH_RECT);
  const float r = floorf(arg_n(L, 3, 0, 1000));
  s.x = arg_px(L, 1) - r, s.y = arg_px(L, 2) - r, s.x1 = s.y1 = 2 * r, s.r = r, s.c = arg_c(L, 4);
  return shape_done(L, s.x, s.y, s.x + 2 * r, s.y + 2 * r, 0.3f);
}
static int l_ring(lua_State *L) {
  Shape &s = shape_add(L, SH_RING);
  s.x = arg_px(L, 1), s.y = arg_px(L, 2), s.r = floorf(arg_n(L, 3, 0, 1000)), s.y1 = floorf(arg_n(L, 4, 0, s.r));
  s.c = arg_c(L, 5), s.c2 = arg_c(L, 6);
  return shape_done(L, s.x - s.r, s.y - s.r, s.x + s.r, s.y + s.r, 0.6f);
}
static int l_line(lua_State *L) {
  Shape &s = shape_add(L, SH_LINE);
  s.x = arg_xy(L, 1), s.y = arg_xy(L, 2), s.x1 = arg_xy(L, 3), s.y1 = arg_xy(L, 4), s.r = arg_n(L, 5, 0.25f, 500);
  s.c = arg_c(L, 6);
  return shape_done(L, fminf(s.x, s.x1) - s.r, fminf(s.y, s.y1) - s.r, fmaxf(s.x, s.x1) + s.r, fmaxf(s.y, s.y1) + s.r, 1);
}
static int arg_font(lua_State *L, int i) {
  const char *f = luaL_checkstring(L, i);
  for (int k = 0; k < SHAPE_FONT_N; k++)
    if (!strcmp(f, SHAPE_FONT_S[k])) return k;
  return luaL_argerror(L, i, "no such font");
}
static int l_text(lua_State *L) {
  Shape &s = shape_add(L, SH_TEXT);
  Runtime *r = rt_of(L);
  size_t n;
  s.a = arg_font(L, 1);
  const char *w = luaL_checklstring(L, 2, &n), *al = luaL_optstring(L, 6, "center");
  s.x = arg_px(L, 3), s.y = arg_px(L, 4), s.c = arg_c(L, 5);
  if (strlen(w) != n) luaL_argerror(L, 2, "a zero in the words");
  if (n > 120 || r->out->text_n + n + 1 > SHAPES_TEXT) luaL_error(L, "too much text");
  if (!strcmp(al, "left")) s.b = LEFT;
  else if (!strcmp(al, "center")) s.b = CENTER;
  else if (!strcmp(al, "right")) s.b = RIGHT;
  else luaL_argerror(L, 6, "left, center or right");
  s.at = r->out->text_n, memcpy(r->out->text + s.at, w, n + 1), r->out->text_n += n + 1;
  const Font &f = *SHAPE_FONTS[s.a];
  const int tw = text_w(f, w);
  const float x0 = s.b == LEFT ? s.x : s.b == CENTER ? s.x - tw / 2 : s.x - tw;
  return shape_done(L, x0, s.y - f.cap / 2, x0 + tw, s.y + f.cap / 2, 2);
}
static int l_width(lua_State *L) {
  const int f = arg_font(L, 1);
  lua_pushinteger(L, text_w(*SHAPE_FONTS[f], luaL_checkstring(L, 2)));
  return 1;
}
static int l_image(lua_State *L) {
  Shape &s = shape_add(L, SH_IMAGE);
  Runtime *r = rt_of(L);
  const PackFile *f = pack_find(r->pack, luaL_checkstring(L, 1));
  const uint8_t *p = f ? r->blob + f->at : nullptr;
  if (!f || f->size < 12 || memcmp(p, "OWI1", 4)) luaL_argerror(L, 1, "no such picture");
  s.at = f->at, s.x = arg_px(L, 2), s.y = arg_px(L, 3);
  return shape_done(L, s.x, s.y, s.x + get16(p + 4), s.y + get16(p + 6), p[8] ? 2 : 0.5f);
}
static int l_icon(lua_State *L) {
  const char *what = luaL_checkstring(L, 1);
  const bool bat = !strcmp(what, "battery");
  if (!bat && strcmp(what, "bluetooth")) luaL_argerror(L, 1, "no such icon");
  Shape &s = shape_add(L, bat ? SH_BATTERY : SH_BT);
  s.x = arg_px(L, 2), s.y = arg_px(L, 3), s.c = arg_c(L, 4);
  if (bat) s.c2 = arg_c(L, 5), s.a = (uint8_t)(int8_t)arg_n(L, 6, -1, 100);
  return shape_done(L, s.x - 16, s.y - 16, s.x + 16, s.y + 16, 4);
}
static int l_key(lua_State *L) {
  Runtime *r = rt_of(L);
  if (!r->out) luaL_error(L, "draws only in draw() and preview()");
  const char *k = luaL_checkstring(L, 1);
  const int key = !strcmp(k, "play") ? KEY_S_PLAY : !strcmp(k, "next") ? KEY_S_NEXT : !strcmp(k, "prev") ? KEY_S_PREV : -1;
  if (key < 0) luaL_argerror(L, 1, "no such key");
  if (r->out->keys_n >= 4) luaL_error(L, "too many keys");
  r->out->keys[r->out->keys_n++] = {(int8_t)key, (int16_t)arg_px(L, 2), (int16_t)arg_px(L, 3), (int16_t)arg_n(L, 4, 0, 1000),
                                    (int16_t)arg_n(L, 5, 0, 1000)};
  return 0;
}
static int l_save(lua_State *L) {
  AppData *d = rt_of(L)->data;
  size_t n;
  const char *s = luaL_checklstring(L, 1, &n);
  if (n > APP_DATA) luaL_error(L, "too much to save");
  if (!d) return 0;
  faces_lock();
  if (n != d->n || memcmp(d->b, s, n)) memcpy(d->b, s, n), d->n = n, d->dirty = true;
  faces_unlock();
  return 0;
}
static int l_load(lua_State *L) {
  const AppData *d = rt_of(L)->data;
  if (d && d->n) lua_pushlstring(L, d->b, d->n);
  else lua_pushnil(L);
  return 1;
}
static int l_wake(lua_State *L) { return rt_of(L)->wake = arg_n(L, 1, WAKE_MIN, 60000), 0; }
static int l_rep(lua_State *L) {
  size_t n;
  const char *s = luaL_checklstring(L, 1, &n);
  const lua_Integer k = luaL_checkinteger(L, 2);
  if (k <= 0 || !n) return lua_pushliteral(L, ""), 1;
  if (k > 4096 || n * k > 65536) luaL_error(L, "too long");
  luaL_Buffer b;
  char *p = luaL_buffinitsize(L, &b, n * k);
  for (int i = 0; i < k; i++) memcpy(p + i * n, s, n);
  return luaL_pushresultsize(&b, n * k), 1;
}

static int l_capped(lua_State *L) {
  if (lua_type(L, 1) == LUA_TTABLE && lua_rawlen(L, 1) > 65536) luaL_error(L, "the table is too long");
  lua_pushvalue(L, lua_upvalueindex(1)), lua_insert(L, 1);
  return lua_call(L, lua_gettop(L) - 1, LUA_MULTRET), lua_gettop(L);
}

static void keep_only(lua_State *L, const char *const *names) {
  lua_pushnil(L);
  while (lua_next(L, -2)) {
    lua_pop(L, 1);
    bool keep = false;
    const char *k = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "";
    for (int i = 0; names[i] && !keep; i++) keep = !strcmp(names[i], k);
    if (!keep) lua_pushvalue(L, -1), lua_pushnil(L), lua_rawset(L, -4);
  }
}
static int rt_setup(lua_State *L) {
  static const char *const BASE[] = {"assert", "error", "ipairs", "next", "pairs", "select", "tonumber", "tostring", "type", nullptr};
  static const char *const STR[] = {"byte", "char", "format", "len", "lower", "reverse", "sub", "upper", nullptr};
  static const char *const TAB[] = {"concat", "insert", "remove", "sort", "unpack", nullptr};
  static const luaL_Reg OURS[] = {{"rect", l_rect}, {"circle", l_circle}, {"ring", l_ring}, {"line", l_line}, {"text", l_text},
                                  {"width", l_width}, {"image", l_image}, {"icon", l_icon}, {"key", l_key}, {nullptr, nullptr}};
  static const luaL_Reg APP[] = {{"save", l_save}, {"load", l_load}, {"wake", l_wake}, {nullptr, nullptr}};
  luaL_requiref(L, "_G", luaopen_base, 0), keep_only(L, BASE), luaL_setfuncs(L, OURS, 0);
  if (rt_of(L)->man.app) luaL_setfuncs(L, APP, 0);
  lua_pop(L, 1);
  luaL_requiref(L, "string", luaopen_string, 1), keep_only(L, STR);
  lua_pushcfunction(L, l_rep), lua_setfield(L, -2, "rep"), lua_pop(L, 1);
  luaL_requiref(L, "table", luaopen_table, 1), keep_only(L, TAB);
  for (const char *f : {"insert", "remove"}) lua_getfield(L, -1, f), lua_pushcclosure(L, l_capped, 1), lua_setfield(L, -2, f);
  lua_pop(L, 1);
  luaL_requiref(L, "math", luaopen_math, 1), lua_pop(L, 1);
  lua_newtable(L), lua_setfield(L, LUA_REGISTRYINDEX, "w");
  return 0;
}
static int rt_main(lua_State *L) {
  Runtime *r = rt_of(L);
  const PackFile *f = pack_find(r->pack, "main.lua");
  if (luaL_loadbufferx(L, (const char *)r->blob + f->at, f->size, "=main.lua", "t") != LUA_OK) return lua_error(L);
  lua_call(L, 0, 0);
  if (lua_getglobal(L, "draw") != LUA_TFUNCTION) luaL_error(L, "no draw()");
  return 0;
}
static void push_w(lua_State *L, const FaceState &w) {
  lua_getfield(L, LUA_REGISTRYINDEX, "w");
  auto num = [&](const char *k, int v) { lua_pushinteger(L, v), lua_setfield(L, -2, k); };
  auto yes = [&](const char *k, bool v) { lua_pushboolean(L, v), lua_setfield(L, -2, k); };
  num("hour", w.hour), num("min", w.min), num("sec", w.sec), num("day", w.day), num("year", w.year);
  num("wday", w.wday + 1), num("mon", w.mon + 1), num("battery", w.battery);
  yes("charging", w.charging), yes("h24", w.h24), yes("secs", w.secs);
  lua_pushstring(L, w.bt == BT_S_CONNECTED ? "connected" : w.bt == BT_S_ON ? "on" : "off"), lua_setfield(L, -2, "bluetooth");
  if (rt_of(L)->man.app) num("up", millis() & 0x7FFFFFFF), num("time", time(nullptr));
}
static int rt_draw(lua_State *L) {
  const bool preview = rt_of(L)->small;
  if (lua_getglobal(L, preview ? "preview" : "draw") != LUA_TFUNCTION) return preview ? 0 : luaL_error(L, "no draw()");
  push_w(L, *(const FaceState *)lua_touserdata(L, 1));
  lua_call(L, 1, 0);
  return 0;
}
static int rt_tap(lua_State *L) {
  AppTap &t = *(AppTap *)lua_touserdata(L, 1);
  if (lua_getglobal(L, "tap") != LUA_TFUNCTION) return 0;
  lua_pushinteger(L, t.x), lua_pushinteger(L, t.y), push_w(L, t.w), lua_call(L, 3, 1);
  t.hit = lua_toboolean(L, -1);
  return 0;
}
static bool rt_call(Runtime *r, lua_CFunction f, void *arg, uint32_t ops, uint32_t ms, char *err, size_t cap) {
  lua_State *L = r->L;
  r->ops = 0, r->ops_max = ops, r->t0 = millis(), r->ms_max = ms;
  lua_sethook(L, rt_hook, LUA_MASKCOUNT, HOOK_OPS);
  lua_pushcfunction(L, f), lua_pushlightuserdata(L, arg);
  const int rc = lua_pcall(L, 1, 0, 0);
  if (rc != LUA_OK) {
    const char *e = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : nullptr;
    snprintf(err, cap, "%s", rc == LUA_ERRMEM ? "out of memory" : e ? e : "error");
    for (char *c = err; *c; c++)
      if (*c < 32 || *c > 126) *c = ' ';
  }
  lua_settop(L, 0);
  return rc == LUA_OK;
}
static void rt_close(Runtime *r) {
  if (!r) return;
  if (r->L) lua_sethook(r->L, nullptr, 0, 0), lua_close(r->L);
  heap_caps_free((void *)r->blob), heap_caps_free(r->data), heap_caps_free(r);
}
static bool rt_run(Runtime *r, const FaceState &w, ShapeList *out, bool preview, char *err, size_t cap) {
  out->clear(), r->out = out, r->small = preview;
  const bool ok = rt_call(r, rt_draw, (void *)&w, DRAW_OPS, DRAW_MS, err, cap);
  r->out = nullptr;
  if (!ok) out->clear();
  return ok;
}
static const char *pictures_check(const uint8_t *b, const Pack &k) {
  for (int i = 0; i < k.n; i++) {
    const uint8_t *p = b + k.f[i].at;
    const uint32_t n = k.f[i].size;
    if (n < 4 || memcmp(p, "OWI1", 4)) continue;
    if (n < 12) return "bad picture";
    const uint32_t w = get16(p + 4), h = get16(p + 6);
    if (!w || !h || w > 512 || h > 512 || p[8] > 1 || n != 12 + w * h * (p[8] ? 3 : 2)) return "bad picture";
  }
  return nullptr;
}
static Runtime *rt_open(uint8_t *blob, size_t n, char *err, size_t cap, AppData *data = nullptr) {
  Runtime *r = (Runtime *)psram(sizeof(Runtime));
  if (!r) return heap_caps_free(blob), heap_caps_free(data), snprintf(err, cap, "out of memory"), nullptr;
  memset(r, 0, sizeof *r), r->blob = blob, r->blob_n = n, r->data = data;
  const char *e = pack_head(blob, n, n, r->pack, r->man);
  if (!e && r->man.engine > ENGINE_V) e = "needs a newer firmware";
  if (!e) e = pictures_check(blob, r->pack);
  if (!e && !(r->L = lua_newstate(rt_alloc, r))) e = "out of memory";
  if (e) return snprintf(err, cap, "%s", e), rt_close(r), nullptr;
  *(Runtime **)lua_getextraspace(r->L) = r;
  if (!rt_call(r, rt_setup, nullptr, LOAD_OPS, LOAD_MS, err, cap) || !rt_call(r, rt_main, nullptr, LOAD_OPS, LOAD_MS, err, cap))
    return rt_close(r), nullptr;
  return r;
}
