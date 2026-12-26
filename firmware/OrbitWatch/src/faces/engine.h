#pragma once
extern "C" {
#include "../lua/lua.h"
#include "../lua/lauxlib.h"
#include "../lua/lualib.h"
}
#include <esp_heap_caps.h>
#include "../gfx/shapes.h"
#include "style.h"
#include "../lang.h"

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
#define WAKE_MIN 16
struct AppData { bool dirty; uint16_t n; char b[APP_DATA]; };
struct AppTap { int16_t x, y; bool hit; FaceState w; };

enum { CARD_OFF, CARD_ON, CARD_NONE, CARD_FAILED };
static const char *const CARD_S[] = {"off", "on", "nocard", "failed"};
struct CardNow { uint8_t state; uint32_t lines, secs, touches; };
static CardNow card_now;
static volatile int8_t card_ask = -1;

struct PlayerNow {
  bool on, runs, can_prev, can_next, can_seek;
  uint32_t rev, track, at, length;
  uint16_t speed;
  char title[96], artist[64], next[64];
};
enum PlayerDo : uint8_t { PLAYER_DO_PLAY, PLAYER_DO_PAUSE, PLAYER_DO_NEXT, PLAYER_DO_PREV, PLAYER_DO_SEEK };
struct PlayerAsk { uint8_t what; uint32_t track, at; };
#define PLAYER_ASKS 8
static PlayerAsk player_asks[PLAYER_ASKS];
static int player_asks_n;
static bool (*player_seen)(PlayerNow &out);

static void faces_lock();
static void faces_unlock();

enum Surface : uint8_t { SURF_MENU, SURF_FACES, SURF_SETTINGS, SURF_DISPLAY, SURF_BT, SURF_CLOCK, SURF_TIME, SURF_DATE, SURF_HAPTICS, SURF_CALLSET, SURF_SYSTEM, SURF_CALLS, SURF_CALL, SURF_OPENED, SURF_PAIRING, SURF_NOTES, SURF_PEEK, SURF_NOTE, SURF_REPLY, SURF_CHARGE, SURF_TALK, SURF_N };
static const char *const SURF_NAMES[SURF_N] = {"menu", "faces", "settings", "display", "bluetooth", "clock", "time", "date", "haptics", "callset", "system", "calls", "call", "opened", "pairing", "notes", "peek", "note", "reply", "charge", "talk"};
static int surf_engine(int f) { return f >= SURF_NOTES ? 5 : 0; }
enum ZoneAct : uint8_t { Z_OWN, Z_OPEN, Z_REMOVE, Z_SCROLL, Z_BACK, Z_GO, Z_SET, Z_STEP, Z_PAIR, Z_FORGET, Z_RESTART, Z_CALL, Z_DIAL, Z_RESUME, Z_SHUT, Z_ANSWER, Z_SLIDE, Z_NOTE, Z_CLEAR, Z_PRESS, Z_SAY, Z_CLOSE, Z_BUZZ, Z_HANGUP, ZONE_ACTS };
static const char *const ZONE_NAMES[ZONE_ACTS] = {nullptr, "open", "remove", "scroll", "back", "go", "set", "step", "pair", "forget", "restart", "call", "dial", "resume", "shut", "answer", "slide", "note", "clear", "press", "say", "close", "buzz", "hangup"};
enum ZoneWay : uint8_t { W_TAP, W_HOLD, W_PULL_X, W_PULL_Y, W_PULL_ANY, W_PULL_NOW, ZONE_WAYS };
static const char *const PULL_NAMES[] = {"x", "y", "any", "now"};
enum PullPhase : uint8_t { P_NONE, P_START, P_MOVE, P_END, P_CANCEL };
static const char *const PHASE_NAMES[] = {"", "start", "move", "end", "cancel"};
#define SLIDE_EDGE 24
#define ZONES_MAX 32
#define ZONE_NAME 15
struct Zone { uint8_t act, way; int16_t x, y, w, h; float to; char name[ZONE_NAME + 1], arg[ID_MAX + 1]; };
struct Surf {
  ShapeList list;
  Zone zones[ZONES_MAX];
  int zones_n;
  float end, snap, start, tall;
  bool fresh;
  uint8_t surf;
};
#define MENU_MAX 50
#define THEME_DATA 1024
struct MenuItem { char id[ID_MAX + 1], name[64], more[32]; bool now, removable; uint8_t kind, count; uint32_t color, rev; };
struct ThemeState {
  FaceState w;
  uint8_t surf, n;
  bool fresh;
  float at;
  uint16_t data_n;
  char data[THEME_DATA];
  MenuItem items[MENU_MAX];
  void put(char kind, const char *key, const char *value) {
    const size_t k = strlen(key) + 1, v = strlen(value) + 1;
    if (data_n + 1 + k + v > sizeof data) return;
    data[data_n++] = kind, memcpy(data + data_n, key, k), data_n += k, memcpy(data + data_n, value, v), data_n += v;
  }
  void text(const char *key, const char *v) { put('s', key, v); }
  void flag(const char *key, bool v) { put('b', key, v ? "1" : ""); }
  void number(const char *key, long v) { char s[16]; snprintf(s, sizeof s, "%ld", v), put('n', key, s); }
};
struct ThemeAct { char name[ZONE_NAME + 1], arg[ID_MAX + 1]; uint8_t phase; int16_t x, y, dx, dy; uint32_t ms; float vx, vy; };
struct ThemeCmd { uint8_t act; char arg[ID_MAX + 1]; };
#define CMDS_MAX 16
static ThemeCmd theme_cmds[CMDS_MAX];
static int theme_cmds_n;
enum MotionKind : uint8_t { M_NOTES, M_APPS, M_CALLS, M_OPENED, M_SIDE, M_OPEN, M_BACK, M_PEEK, MOTIONS };
static const char *const MOTION_NAMES[MOTIONS] = {"notes", "apps", "calls", "opened", "side", "open", "back", "peek"};
enum Ease : uint8_t { E_LINEAR, E_IN, E_OUT, E_BOTH, E_BACK, E_BOUNCE, EASES };
static const char *const EASE_NAMES[EASES] = {"linear", "in", "out", "both", "back", "bounce"};
#define MOTION_KEYS 8
struct Pose { float x, y, scale, alpha, corner; };
struct MotionKey { float at; Pose now, old; };
struct Motion { uint8_t n, ease; bool old_top, clear; uint16_t ms; MotionKey k[MOTION_KEYS]; };
#define SHAPES_SPARE 96
static bool preview_copy(const char *id, bool face, ShapeList &out);
static bool (*rich_words)(const char *what, uint32_t id, int nth, const Rich *&r, const char *&s);
static uint32_t (*rich_badge)(uint32_t id);

struct PartInfo { char name[STYLE_NAME + 1]; const StylePart *look; bool fixed, drawn; float x0, y0, x1, y1; };
struct ColorInfo { char name[STYLE_NAME + 1]; uint32_t own, now; };
#define PARTS_ALL (STYLE_PARTS + STYLE_ADDS)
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
  Style *style;
  PartInfo parts[PARTS_ALL];
  ColorInfo colors[STYLE_COLORS];
  int parts_n, colors_n, part;
  float ax, ay, k, dx, dy;
  bool hidden;
  Paint paint;
  bool painted;
  Surf *surf;
  uint32_t has;
  bool acting, bare;
  Motion motions[MOTIONS];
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

static float at_x(const Runtime *r, float x) { return r->ax + r->dx + (x - r->ax) * r->k; }
static float at_y(const Runtime *r, float y) { return r->ay + r->dy + (y - r->ay) * r->k; }
static void part_set(Runtime *r, int i, float ax, float ay) {
  const StylePart *p = i >= 0 ? r->parts[i].look : nullptr;
  r->part = i, r->ax = ax, r->ay = ay;
  r->k = p ? p->scale / 100.f : 1, r->dx = p ? p->dx : 0, r->dy = p ? p->dy : 0, r->hidden = p && p->hidden;
}
static void part_box(Runtime *r, float x0, float y0, float x1, float y1) {
  if (r->part < 0) return;
  PartInfo &p = r->parts[r->part];
  if (!p.drawn) p.drawn = true, p.x0 = x0, p.y0 = y0, p.x1 = x1, p.y1 = y1;
  else p.x0 = fminf(p.x0, x0), p.y0 = fminf(p.y0, y0), p.x1 = fmaxf(p.x1, x1), p.y1 = fmaxf(p.y1, y1);
}
static void shape_place(Runtime *r, Shape &s) {
  if (r->k == 1 && !r->dx && !r->dy) return;
  s.box[0] = floorf(at_x(r, s.box[0])), s.box[1] = floorf(at_y(r, s.box[1])), s.box[2] = ceilf(at_x(r, s.box[2])), s.box[3] = ceilf(at_y(r, s.box[3]));
  if (s.paint) {
    Paint &p = r->out->paints[s.paint - 1];
    p.x0 = at_x(r, p.x0), p.y0 = at_y(r, p.y0);
    if (p.kind == PAINT_LINE) p.x1 = at_x(r, p.x1), p.y1 = at_y(r, p.y1);
    else p.x1 *= r->k;
    p.cx0 = at_x(r, p.cx0), p.cx1 = at_x(r, p.cx1), p.cy0 = at_y(r, p.cy0), p.cy1 = at_y(r, p.cy1);
  }
  switch (s.kind) {
    case SH_POLY:
    case SH_PATH:
      for (int i = 0; i < s.a; i++) {
        float *const p = r->out->pts + s.at + 2 * i;
        p[0] = at_x(r, p[0]), p[1] = at_y(r, p[1]);
      }
      s.r = fmaxf(0.25f, s.r * r->k);
      break;
    case SH_RECT: {
      const float x1 = floorf(at_x(r, s.x + s.x1)), y1 = floorf(at_y(r, s.y + s.y1));
      const bool any = s.x1 > 0 && s.y1 > 0;
      s.x = floorf(at_x(r, s.x)), s.y = floorf(at_y(r, s.y));
      s.x1 = any ? fmaxf(1, x1 - s.x) : 0, s.y1 = any ? fmaxf(1, y1 - s.y) : 0, s.r = ceilf(s.r * r->k);
      break;
    }
    case SH_LINE: s.x = at_x(r, s.x), s.y = at_y(r, s.y), s.x1 = at_x(r, s.x1), s.y1 = at_y(r, s.y1), s.r = fmaxf(0.25f, s.r * r->k); break;
    case SH_RING: s.x = floorf(at_x(r, s.x)), s.y = floorf(at_y(r, s.y)), s.r = floorf(s.r * r->k), s.y1 = floorf(s.y1 * r->k); break;
    case SH_ARC: s.x = at_x(r, s.x), s.y = at_y(r, s.y), s.r *= r->k, s.k = fmaxf(0.25f, s.k * r->k); break;
    case SH_IMAGE: s.x = floorf(s.x + r->dx), s.y = floorf(s.y + r->dy); break;
    default: s.x = floorf(at_x(r, s.x)), s.y = floorf(at_y(r, s.y)), s.k *= r->k; break;
  }
}

static Shape &shape_add(lua_State *L, ShapeKind kind) {
  Runtime *r = rt_of(L);
  if (!r->out) luaL_error(L, "draws only in draw() and preview()");
  if (r->out->n >= SHAPES_MAX) luaL_error(L, "too many shapes");
  Shape &s = r->out->s[r->out->n];
  memset(&s, 0, sizeof s), s.kind = kind, s.k = 1;
  if (r->painted) {
    if (r->out->paints_n >= SHAPES_PAINTS) luaL_error(L, "too many painted shapes");
    r->out->paints[r->out->paints_n++] = r->paint, s.paint = r->out->paints_n;
  }
  return s;
}
static int shape_done(lua_State *L, float x0, float y0, float x1, float y1, float per_px) {
  Runtime *r = rt_of(L);
  const int half_w = r->man.app ? 22 : 84, half_h = r->man.app ? 22 : 99;
  if (r->small && (x0 < -half_w || x1 > half_w || y0 < -half_h || y1 > half_h)) luaL_error(L, "the preview is outside its card");
  const float w = fminf(x1, LCD_W) - fmaxf(x0, 0), h = fminf(y1, LCD_H) - fmaxf(y0, 0);
  if (r->painted) per_px += 2;
  r->out->cost += 50 + (r->small ? (x1 - x0) * (y1 - y0) * per_px : w > 0 && h > 0 ? w * h * per_px : 0);
  if (r->out->cost > SHAPES_COST) luaL_error(L, "too much to draw");
  Shape &s = r->out->s[r->out->n];
  const float tall = s.kind == SH_TEXT || s.kind == SH_BT || s.kind == SH_BATTERY ? y1 - y0 : 2;
  const float box[4] = {x0 - tall, y0 - tall, x1 + tall, y1 + tall};
  for (int i = 0; i < 4; i++) s.box[i] = lroundf(fminf(fmaxf(box[i], -9000), 9000));
  if (s.kind == SH_IMAGE) {
    if (r->part >= 0) r->parts[r->part].fixed = true;
    part_box(r, x0 + r->dx, y0 + r->dy, x1 + r->dx, y1 + r->dy);
  } else part_box(r, at_x(r, x0), at_y(r, y0), at_x(r, x1), at_y(r, y1));
  if (r->hidden) return 0;
  shape_place(r, s);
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
static float arg_scale(lua_State *L, int i) { return lua_isnoneornil(L, i) ? 1 : arg_n(L, i, 0.1f, 4); }
static float arg_turn(lua_State *L, int i) { return lua_isnoneornil(L, i) ? 0 : fmodf(arg_n(L, i, -36000, 36000), 360) * (float)M_PI / 180; }
static int arg_points(lua_State *L, int i, Shape &s, float box[4]) {
  Runtime *r = rt_of(L);
  luaL_checktype(L, i, LUA_TTABLE);
  const int n = lua_rawlen(L, i) / 2;
  if (n < 2 || n > POLY_MAX) luaL_argerror(L, i, "2 to 128 points");
  if (r->out->pts_n + 2 * n > SHAPES_PTS) luaL_error(L, "too many points");
  s.at = r->out->pts_n, s.a = n, r->out->pts_n += 2 * n;
  box[0] = box[1] = 1e6f, box[2] = box[3] = -1e6f;
  for (int k = 0; k < 2 * n; k++) {
    lua_rawgeti(L, i, k + 1);
    const float v = arg_xy(L, -1);
    lua_pop(L, 1);
    r->out->pts[s.at + k] = v, box[k & 1] = fminf(box[k & 1], v), box[2 + (k & 1)] = fmaxf(box[2 + (k & 1)], v);
  }
  return n;
}
static int l_poly(lua_State *L) {
  Shape &s = shape_add(L, SH_POLY);
  float b[4];
  s.c = arg_c(L, 1), arg_points(L, 2, s, b);
  return shape_done(L, b[0], b[1], b[2], b[3], 2);
}
static int l_path(lua_State *L) {
  Shape &s = shape_add(L, SH_PATH);
  float b[4];
  s.r = arg_n(L, 1, 0.25f, 200), s.c = arg_c(L, 2), arg_points(L, 3, s, b), s.b = lua_toboolean(L, 4);
  return shape_done(L, b[0] - s.r, b[1] - s.r, b[2] + s.r, b[3] + s.r, 2);
}
static void paint_none(Runtime *r) { r->paint = {}, r->paint.alpha = 255, r->painted = false; }
static void paint_set(Runtime *r) { r->painted = r->paint.alpha < 255 || r->paint.kind || r->paint.clipped; }
static int l_alpha(lua_State *L) {
  Runtime *r = rt_of(L);
  return r->paint.alpha = lroundf((lua_isnoneornil(L, 1) ? 1 : arg_n(L, 1, 0, 1)) * 255), paint_set(r), 0;
}
static int l_gradient(lua_State *L) {
  Runtime *r = rt_of(L);
  Paint &p = r->paint;
  p.kind = PAINT_FLAT;
  if (!lua_isnoneornil(L, 1)) {
    p.c2 = arg_c(L, 1), p.x0 = arg_xy(L, 2), p.y0 = arg_xy(L, 3), p.x1 = arg_xy(L, 4), p.kind = lua_isnoneornil(L, 5) ? PAINT_ROUND : PAINT_LINE;
    if (p.kind == PAINT_LINE) p.y1 = arg_xy(L, 5);
  }
  return paint_set(r), 0;
}
static int l_clip(lua_State *L) {
  Runtime *r = rt_of(L);
  Paint &p = r->paint;
  p.clipped = !lua_isnoneornil(L, 1);
  if (p.clipped) p.cx0 = arg_px(L, 1), p.cy0 = arg_px(L, 2), p.cx1 = p.cx0 + arg_n(L, 3, 0, 4000), p.cy1 = p.cy0 + arg_n(L, 4, 0, 4000);
  return paint_set(r), 0;
}
static int l_arc(lua_State *L) {
  Shape &s = shape_add(L, SH_ARC);
  s.x = arg_xy(L, 1), s.y = arg_xy(L, 2), s.r = arg_n(L, 3, 0, 1000), s.k = arg_n(L, 4, 0.25f, 200);
  const float from = arg_n(L, 5, -3600, 3600), to = arg_n(L, 6, -3600, 3600);
  s.x1 = from * (float)M_PI / 180, s.y1 = fminf(fmaxf(0, to - from), 360) * (float)M_PI / 180, s.c = arg_c(L, 7);
  const float out = s.r + s.k;
  return shape_done(L, s.x - out, s.y - out, s.x + out, s.y + out, 1);
}
static int arg_font(lua_State *L, int i) {
  const char *f = luaL_checkstring(L, i);
  for (int k = 0; k < SHAPE_FONT_N; k++)
    if (!strcmp(f, SHAPE_FONT_S[k])) return k;
  return luaL_argerror(L, i, "no such font");
}
static Font arg_face(lua_State *L, int i, uint32_t &own) {
  Runtime *r = rt_of(L);
  char file[32];
  snprintf(file, sizeof file, "%s.owf", luaL_checkstring(L, i));
  const PackFile *f = pack_find(r->pack, file);
  if (f && f->size >= FONT_HEAD && !memcmp(r->blob + f->at, "OWF1", 4)) return own = f->at, font_at(r->blob + f->at);
  return own = 0, *SHAPE_FONTS[arg_font(L, i)];
}
static int l_text(lua_State *L) {
  Shape &s = shape_add(L, SH_TEXT);
  Runtime *r = rt_of(L);
  size_t n;
  const Font f = arg_face(L, 1, s.c2);
  if (!s.c2) s.a = arg_font(L, 1);
  s.k = r->man.engine >= 4 ? arg_scale(L, 7) : 1, s.y1 = r->man.engine >= 5 ? arg_turn(L, 8) : 0;
  const char *w = luaL_checklstring(L, 2, &n), *al = luaL_optstring(L, 6, "center");
  s.x = arg_px(L, 3), s.y = arg_px(L, 4), s.c = arg_c(L, 5);
  if (strlen(w) != n) luaL_argerror(L, 2, "a zero in the words");
  if (n > 120 || r->out->text_n + n + 1 > SHAPES_TEXT) luaL_error(L, "too much text");
  if (!strcmp(al, "left")) s.b = LEFT;
  else if (!strcmp(al, "center")) s.b = CENTER;
  else if (!strcmp(al, "right")) s.b = RIGHT;
  else luaL_argerror(L, 6, "left, center or right");
  s.at = r->out->text_n, memcpy(r->out->text + s.at, w, n + 1), r->out->text_n += n + 1;
  const float tw = s.k == 1 ? text_w(f, w) : text_w(f, w) * s.k, half = s.k == 1 ? f.cap / 2 : f.cap * s.k / 2;
  const float x0 = s.b == LEFT ? s.x : s.b == CENTER ? s.x - floorf(tw / 2) : s.x - tw;
  if (s.y1) {
    const float far = fmaxf(s.x - x0, x0 + tw - s.x) + half;
    return shape_done(L, s.x - far, s.y - far, s.x + far, s.y + far, 6);
  }
  return shape_done(L, x0, s.y - half, x0 + tw, s.y + half, s.k == 1 ? 2 : 6);
}
static int l_width(lua_State *L) {
  uint32_t own;
  const Font f = arg_face(L, 1, own);
  lua_pushinteger(L, text_w(f, luaL_checkstring(L, 2)));
  return 1;
}
static int l_image(lua_State *L) {
  Shape &s = shape_add(L, SH_IMAGE);
  Runtime *r = rt_of(L);
  const PackFile *f = pack_find(r->pack, luaL_checkstring(L, 1));
  const uint8_t *p = f ? r->blob + f->at : nullptr;
  if (!f || f->size < 12 || memcmp(p, "OWI1", 4)) luaL_argerror(L, 1, "no such picture");
  s.at = f->at;
  if (r->man.engine >= 5 && !(lua_isnoneornil(L, 4) && lua_isnoneornil(L, 5))) {
    s.b = 1, s.x = arg_xy(L, 2), s.y = arg_xy(L, 3), s.k = arg_scale(L, 4), s.y1 = arg_turn(L, 5);
    const float w = get16(p + 4) * s.k / 2, h = get16(p + 6) * s.k / 2, far = s.y1 ? hypotf(w, h) : 0;
    return shape_done(L, s.x - fmaxf(w, far), s.y - fmaxf(h, far), s.x + fmaxf(w, far), s.y + fmaxf(h, far), 8);
  }
  s.x = arg_px(L, 2), s.y = arg_px(L, 3);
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
  const float x = arg_px(L, 2), y = arg_px(L, 3), w = arg_n(L, 4, 0, 1000), h = arg_n(L, 5, 0, 1000);
  if (r->hidden) return 0;
  r->out->keys[r->out->keys_n++] = {(int8_t)key, (int16_t)at_x(r, x), (int16_t)at_y(r, y), (int16_t)(w * r->k), (int16_t)(h * r->k)};
  return 0;
}
static const char *arg_name(lua_State *L, int i) {
  size_t n;
  const char *s = luaL_checklstring(L, i, &n);
  if (!style_name_ok(s, n)) luaL_argerror(L, i, "a bad name");
  return s;
}
static int l_part(lua_State *L) {
  Runtime *r = rt_of(L);
  if (!r->out) luaL_error(L, "draws only in draw() and preview()");
  if (lua_isnoneornil(L, 1)) return part_set(r, -1, 0, 0), 0;
  const char *name = arg_name(L, 1);
  const float x = arg_xy(L, 2), y = arg_xy(L, 3);
  if (r->small) return 0;
  int i = 0;
  while (i < r->parts_n && strcmp(r->parts[i].name, name)) i++;
  if (i == r->parts_n) {
    if (i >= STYLE_PARTS) luaL_error(L, "too many parts");
    PartInfo &p = r->parts[r->parts_n++];
    memset(&p, 0, sizeof p), strcpy(p.name, name);
    for (int k = 0; r->style && k < r->style->parts_n; k++)
      if (!strcmp(r->style->parts[k].name, name)) p.look = &r->style->parts[k];
  }
  return part_set(r, i, x, y), 0;
}
static int l_color(lua_State *L) {
  Runtime *r = rt_of(L);
  const char *name = arg_name(L, 1);
  const uint32_t own = arg_c(L, 2);
  int i = 0;
  while (i < r->colors_n && strcmp(r->colors[i].name, name)) i++;
  if (i == r->colors_n) {
    if (i >= STYLE_COLORS) luaL_error(L, "too many colors");
    ColorInfo &c = r->colors[r->colors_n++];
    strcpy(c.name, name), c.own = c.now = own;
    for (int k = 0; r->style && k < r->style->colors_n; k++)
      if (!strcmp(r->style->colors[k].name, name)) c.now = r->style->colors[k].c;
  }
  return lua_pushinteger(L, r->colors[i].now), 1;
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
static int l_cardlog(lua_State *L) {
  if (!lua_isnoneornil(L, 1)) {
    static const char *const ASKS[] = {"stop", "start", nullptr};
    card_ask = luaL_checkoption(L, 1, nullptr, ASKS);
  }
  const CardNow c = card_now;
  return lua_pushstring(L, CARD_S[c.state]), lua_pushinteger(L, c.lines), lua_pushinteger(L, c.secs), lua_pushinteger(L, c.touches), 4;
}
static int l_player(lua_State *L) {
  static const char *const ASKS[] = {"play", "pause", "next", "prev", "seek", nullptr};
  PlayerNow p;
  const bool there = player_seen && player_seen(p);
  if (!lua_isnoneornil(L, 1)) {
    const int what = luaL_checkoption(L, 1, nullptr, ASKS);
    const uint32_t at = what == PLAYER_DO_SEEK ? (uint32_t)luaL_checkinteger(L, 2) : 0;
    faces_lock();
    const bool room = there && player_asks_n < PLAYER_ASKS;
    if (room) player_asks[player_asks_n++] = {(uint8_t)what, p.track, at};
    faces_unlock();
    return lua_pushboolean(L, room), 1;
  }
  if (!there) return lua_pushnil(L), 1;
  lua_newtable(L);
  auto yes = [&](const char *k, bool v) { lua_pushboolean(L, v), lua_setfield(L, -2, k); };
  auto num = [&](const char *k, uint32_t v) { lua_pushinteger(L, v & 0x7FFFFFFF), lua_setfield(L, -2, k); };
  auto str = [&](const char *k, const char *v) { lua_pushstring(L, v), lua_setfield(L, -2, k); };
  yes("on", p.on), yes("playing", p.runs), yes("prev", p.can_prev), yes("next", p.can_next), yes("seek", p.can_seek);
  num("rev", p.rev), num("track", p.track), num("at", p.at), num("length", p.length);
  str("title", p.title), str("artist", p.artist), str("coming", p.next);
  return 1;
}
static int l_wake(lua_State *L) { return rt_of(L)->wake = arg_n(L, 1, WAKE_MIN, 60000), 0; }
static Surf *surf_of(lua_State *L) {
  Runtime *r = rt_of(L);
  if (!r->surf) luaL_error(L, "only while a screen is drawn");
  return r->surf;
}
static void copy_arg(lua_State *L, int i, char *to, size_t cap) {
  const char *s = luaL_optstring(L, i, "");
  if (strlen(s) >= cap) luaL_argerror(L, i, "too long");
  strcpy(to, s);
}
static int zone_add(lua_State *L, uint8_t way) {
  Surf *f = surf_of(L);
  if (f->zones_n >= ZONES_MAX) luaL_error(L, "too many zones");
  Zone &z = f->zones[f->zones_n];
  memset(&z, 0, sizeof z), z.way = way;
  copy_arg(L, 1, z.name, sizeof z.name);
  for (int i = 1; way < W_PULL_X && i < (rt_of(L)->man.engine >= 5 ? ZONE_ACTS : Z_NOTE); i++)
    if (!strcmp(z.name, ZONE_NAMES[i])) z.act = i;
  z.x = arg_px(L, 2), z.y = arg_px(L, 3), z.w = arg_n(L, 4, 0, 4000), z.h = arg_n(L, 5, 0, 4000);
  if (z.act == Z_SCROLL) z.to = arg_n(L, 6, 0, 100000);
  else copy_arg(L, 6, z.arg, sizeof z.arg);
  if ((z.act == Z_OPEN || z.act == Z_REMOVE) && !id_ok(z.arg, strlen(z.arg))) luaL_argerror(L, 6, "a bad id");
  return f->zones_n++, 0;
}
static int l_zone(lua_State *L) { return zone_add(L, W_TAP); }
static int l_hold(lua_State *L) { return zone_add(L, W_HOLD); }
static int l_pull(lua_State *L) {
  const char *const axis = luaL_optstring(L, 7, "any");
  for (int i = 0; i < 4; i++)
    if (!strcmp(axis, PULL_NAMES[i])) return zone_add(L, W_PULL_X + i);
  return luaL_argerror(L, 7, "x, y, any or now");
}
static int l_size(lua_State *L) { return surf_of(L)->tall = arg_n(L, 1, 1, LCD_H), 0; }
static int l_run(lua_State *L) {
  if (!rt_of(L)->acting) luaL_error(L, "only in act() and moved()");
  const char *const name = luaL_checkstring(L, 1);
  ThemeCmd c = {};
  copy_arg(L, 2, c.arg, sizeof c.arg);
  for (int i = 1; i < ZONE_ACTS; i++)
    if (!strcmp(name, ZONE_NAMES[i])) c.act = i;
  if (!c.act) luaL_argerror(L, 1, "no such command");
  const char *const eq = strchr(c.arg, '=');
  const size_t key = eq ? eq - c.arg + 1 : 0;
  faces_lock();
  int i = theme_cmds_n;
  if (i && theme_cmds[i - 1].act == c.act && (c.act == Z_SCROLL || (c.act == Z_SET && key && !strncmp(theme_cmds[i - 1].arg, c.arg, key)))) i--;
  const bool room = i < CMDS_MAX;
  if (room) theme_cmds[i] = c, theme_cmds_n = i + 1;
  faces_unlock();
  if (!room) luaL_error(L, "too many commands");
  return 0;
}
static uint32_t arg_note(lua_State *L, int i) { return strtoul(luaL_optstring(L, i, ""), nullptr, 10); }
#define RICH_LINES 200
static int l_lines(lua_State *L) {
  static Line v[RICH_LINES];
  const char *const what = luaL_checkstring(L, 1), *s;
  const uint32_t id = arg_note(L, 2);
  const int nth = luaL_optinteger(L, 3, 1) - 1, room = arg_n(L, 5, 20, 2000);
  uint32_t own;
  const Font f = arg_face(L, 4, own);
  const Rich *r;
  faces_lock();
  const int n = rich_words && rich_words(what, id, nth, r, s) ? rich_lines(f, *r, s, room, v, RICH_LINES) : 0;
  faces_unlock();
  return lua_pushinteger(L, n), 1;
}
static int l_words(lua_State *L) {
  static Line v[RICH_LINES];
  static struct { char s[256]; int bytes, refs, w; uint32_t ref[RICH_PICS][2]; bool more; } one;
  Runtime *const r = rt_of(L);
  if (!r->out) luaL_error(L, "draws only in draw() and preview()");
  const char *const what = luaL_checkstring(L, 1), *s;
  const uint32_t id = arg_note(L, 2);
  const int nth = luaL_optinteger(L, 3, 1) - 1;
  uint32_t own;
  const Font f = arg_face(L, 4, own);
  const int font = own ? 0 : arg_font(L, 4);
  const float x = arg_px(L, 5), y = arg_px(L, 6);
  const uint32_t c = arg_c(L, 7);
  const int room = arg_n(L, 8, 20, 2000), most = luaL_optinteger(L, 9, 1), from = luaL_optinteger(L, 10, 1) - 1;
  const float step = lua_isnoneornil(L, 11) ? f.h : arg_n(L, 11, 1, 400);
  const char *const al = luaL_optstring(L, 12, "left");
  const int side = !strcmp(al, "left") ? 0 : !strcmp(al, "center") ? 1 : !strcmp(al, "right") ? 2 : luaL_argerror(L, 12, "left, center or right");
  if (from < 0 || most < 1) return lua_pushinteger(L, 0), 1;
  int drawn = 0;
  for (;; drawn++) {
    const Rich *rich;
    faces_lock();
    const int last = min(RICH_LINES, from + most), n = rich_words && rich_words(what, id, nth, rich, s) ? rich_lines(f, *rich, s, room, v, last) : 0, i = from + drawn;
    const bool any = i < n;
    if (any) {
      one.bytes = one.refs = 0, one.more = v[i].more, one.w = rich_w(f, *rich, s + v[i].at, v[i].n) + (one.more ? text_w(f, "…") : 0);
      for (const char *p = s + v[i].at, *const end = p + v[i].n; p < end;) {
        const char *const was = p;
        const uint32_t k = utf8_next(p);
        if (one.bytes + 5 > (int)sizeof one.s) break;
        if (k >= PIC_MARK && k < PIC_MARK + (uint32_t)rich->n) {
          const PicRef &q = rich->v[k - PIC_MARK];
          const uint32_t m = PIC_MARK + one.refs;
          one.ref[one.refs][0] = q.id, one.ref[one.refs++][1] = q.w;
          one.s[one.bytes++] = 0xE0 | m >> 12, one.s[one.bytes++] = 0x80 | (m >> 6 & 63), one.s[one.bytes++] = 0x80 | (m & 63);
        } else memcpy(one.s + one.bytes, was, p - was), one.bytes += p - was;
        if (one.refs == RICH_PICS) break;
      }
      one.s[one.bytes++] = 0;
    }
    faces_unlock();
    if (!any) break;
    const float yy = y + drawn * step;
    if (yy < -60 || yy > LCD_H + 60) continue;
    Shape &h = shape_add(L, SH_RICH);
    if (r->out->text_n + one.bytes > SHAPES_TEXT || r->out->pts_n + 2 * one.refs > SHAPES_PTS) luaL_error(L, "too much text");
    h.x1 = own, h.a = font, h.b = one.refs, h.c = c, h.k = one.more ? 2 : 1, h.y = yy, h.x = x - (side == 0 ? 0 : side == 1 ? one.w / 2 : one.w);
    h.at = r->out->text_n, memcpy(r->out->text + h.at, one.s, one.bytes), r->out->text_n += one.bytes;
    h.c2 = r->out->pts_n, memcpy(r->out->pts + h.c2, one.ref, one.refs * 8), r->out->pts_n += 2 * one.refs;
    shape_done(L, h.x, h.y - PIC_H / 2, h.x + one.w, h.y + PIC_H / 2, 2);
  }
  return lua_pushinteger(L, drawn), 1;
}
static int l_badge(lua_State *L) {
  if (!rt_of(L)->out) luaL_error(L, "draws only in draw() and preview()");
  const uint32_t id = arg_note(L, 1);
  const float x = arg_xy(L, 2), y = arg_xy(L, 3), k = arg_scale(L, 4);
  const uint32_t c = lua_isnoneornil(L, 5) ? 0xFFFFFF : arg_c(L, 5);
  faces_lock();
  const uint32_t pic = rich_badge ? rich_badge(id) : 0;
  faces_unlock();
  if (!pic) return lua_pushboolean(L, false), 1;
  Shape &s = shape_add(L, SH_BADGE);
  s.at = pic, s.x = x, s.y = y, s.k = k, s.c = c;
  shape_done(L, x - 24 * k, y - 24 * k, x + 24 * k, y + 24 * k, k == 1 ? 2 : 8);
  return lua_pushboolean(L, true), 1;
}
static int l_scroll(lua_State *L) {
  Surf *f = surf_of(L);
  return f->end = arg_n(L, 1, 0, 100000), f->snap = lua_isnoneornil(L, 2) ? 0 : arg_n(L, 2, 0, 1000), f->start = lua_isnoneornil(L, 3) ? -1 : arg_n(L, 3, 0, f->end), 0;
}
static int l_word(lua_State *L) {
  const char *k = luaL_checkstring(L, 1);
  for (int i = 0; i < L_N; i++)
    if (!strcmp(k, WORD_KEY[i])) {
      char s[128];
      faces_lock(), snprintf(s, sizeof s, "%s", tr((Word)i)), faces_unlock();
      return lua_pushstring(L, s), 1;
    }
  return luaL_argerror(L, 1, "no such word");
}
static bool list_copy(lua_State *L, const ShapeList &from, float x, float y, float k, float light) {
  Runtime *r = rt_of(L);
  const uint32_t cost = from.cost * k * k;
  if (!from.n || r->out->n + from.n > SHAPES_MAX - SHAPES_SPARE || r->out->cost + cost > SHAPES_COST - SHAPES_COST / 8) return false;
  size_t words = 0;
  for (int i = 0; i < from.n; i++) {
    if (from.s[i].kind == SH_IMAGE || (from.s[i].kind == SH_TEXT && from.s[i].c2)) return false;
    if (from.s[i].kind == SH_TEXT) words += strlen(from.text + from.s[i].at) + 1;
  }
  if (r->out->text_n + words > SHAPES_TEXT - 512 || r->out->pts_n + from.pts_n > SHAPES_PTS || r->out->paints_n + from.paints_n > SHAPES_PAINTS) return false;
  auto dim = [&](uint32_t c) { return (uint32_t)((c >> 16) * light) << 16 | (uint32_t)((c >> 8 & 255) * light) << 8 | (uint32_t)((c & 255) * light); };
  part_set(r, -1, 0, 0), r->k = k, r->dx = x, r->dy = y, r->out->cost += cost;
  for (int i = 0; i < from.n; i++) {
    Shape &s = r->out->s[r->out->n++];
    s = from.s[i], s.c = dim(s.c), s.c2 = dim(s.c2);
    if (s.paint) r->out->paints[r->out->paints_n] = from.paints[s.paint - 1], r->out->paints[r->out->paints_n].c2 = dim(from.paints[s.paint - 1].c2), s.paint = ++r->out->paints_n;
    if (s.kind == SH_POLY || s.kind == SH_PATH) memcpy(r->out->pts + r->out->pts_n, from.pts + s.at, s.a * 8), s.at = r->out->pts_n, r->out->pts_n += s.a * 2;
    if (s.kind == SH_RECT && k < 1 && s.x1 == s.y1 && s.r * 2 >= s.x1) s.kind = SH_LINE, s.x += s.r, s.y += s.r, s.x1 = s.x, s.y1 = s.y;
    if (s.kind == SH_TEXT) {
      const char *w = from.text + s.at;
      const size_t n = strlen(w) + 1;
      s.at = r->out->text_n, memcpy(r->out->text + s.at, w, n), r->out->text_n += n;
    }
    shape_place(r, s);
  }
  return part_set(r, -1, 0, 0), true;
}
static int copy_of(lua_State *L, bool face) {
  static ShapeList *from = (ShapeList *)psram(sizeof(ShapeList));
  if (!rt_of(L)->out) luaL_error(L, "draws only in draw() and preview()");
  const char *id = luaL_checkstring(L, 1);
  const float x = arg_xy(L, 2), y = arg_xy(L, 3), k = arg_n(L, 4, 0.1f, 10), light = arg_n(L, 5, 0, 1);
  return lua_pushboolean(L, from && preview_copy(id, face, *from) && list_copy(L, *from, x, y, k, light)), 1;
}
static int l_appicon(lua_State *L) { return copy_of(L, false); }
static int l_faceicon(lua_State *L) { return copy_of(L, true); }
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
                                  {"width", l_width}, {"image", l_image}, {"icon", l_icon}, {"key", l_key}, {"arc", l_arc}, {"poly", l_poly}, {"path", l_path},
                                  {"alpha", l_alpha}, {"gradient", l_gradient}, {"clip", l_clip}, {nullptr, nullptr}};
  static const luaL_Reg FACE[] = {{"part", l_part}, {"color", l_color}, {"word", l_word}, {nullptr, nullptr}};
  static const luaL_Reg APP[] = {{"save", l_save}, {"load", l_load}, {"wake", l_wake}, {nullptr, nullptr}};
  luaL_requiref(L, "_G", luaopen_base, 0), keep_only(L, BASE), luaL_setfuncs(L, OURS, 0);
  static const luaL_Reg THEME[] = {{"zone", l_zone}, {"hold", l_hold}, {"scroll", l_scroll}, {"word", l_word}, {"appicon", l_appicon}, {"faceicon", l_faceicon}, {"wake", l_wake},
                                   {"pull", l_pull}, {"size", l_size}, {"run", l_run}, {"lines", l_lines}, {"words", l_words}, {"badge", l_badge}, {nullptr, nullptr}};
  luaL_setfuncs(L, rt_of(L)->man.app ? APP : rt_of(L)->man.kind == K_THEME ? THEME : FACE, 0);
  if (rt_of(L)->man.app && rt_of(L)->man.engine >= 6) lua_pushcfunction(L, l_cardlog), lua_setfield(L, -2, "cardlog");
  if (rt_of(L)->man.app && rt_of(L)->man.engine >= 7) lua_pushcfunction(L, l_player), lua_setfield(L, -2, "player"), lua_pushcfunction(L, l_word), lua_setfield(L, -2, "word");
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
static float opt_n(lua_State *L, const char *key, float own, float lo, float hi) {
  lua_getfield(L, -1, key);
  const float v = lua_isnil(L, -1) ? own : arg_n(L, -1, lo, hi);
  return lua_pop(L, 1), v;
}
static Pose read_pose(lua_State *L, const char *key) {
  Pose p = {0, 0, 1, 1, 0};
  lua_getfield(L, -1, key);
  if (!lua_isnil(L, -1)) {
    if (!lua_istable(L, -1)) luaL_error(L, "motion: %s is not a table", key);
    p.x = opt_n(L, "x", 0, -2000, 2000), p.y = opt_n(L, "y", 0, -2000, 2000), p.scale = opt_n(L, "scale", 1, 0, 4), p.alpha = opt_n(L, "alpha", 1, 0, 1), p.corner = opt_n(L, "corner", 0, 0, 205);
  }
  return lua_pop(L, 1), p;
}
static bool opt_yes(lua_State *L, const char *key) {
  const bool v = lua_getfield(L, -1, key) != LUA_TNIL && lua_toboolean(L, -1);
  return lua_pop(L, 1), v;
}
static void read_motions(lua_State *L) {
  Runtime *r = rt_of(L);
  if (lua_getglobal(L, "motion") == LUA_TNIL) return lua_pop(L, 1);
  if (!lua_istable(L, -1)) luaL_error(L, "motion is not a table");
  for (int i = 0; i < MOTIONS; i++) {
    Motion &m = r->motions[i];
    if (lua_getfield(L, -1, MOTION_NAMES[i]) != LUA_TNIL) {
      if (!lua_istable(L, -1)) luaL_error(L, "motion: %s is not a table", MOTION_NAMES[i]);
      const int n = lua_rawlen(L, -1);
      if (n < 2 || n > MOTION_KEYS) luaL_error(L, "motion: %s needs 2 to 8 steps", MOTION_NAMES[i]);
      m.ms = opt_n(L, "ms", 300, 50, 2000), m.old_top = opt_yes(L, "over"), m.clear = opt_yes(L, "clear") || i == M_PEEK;
      lua_getfield(L, -1, "ease");
      const char *const e = luaL_optstring(L, -1, "out");
      m.ease = EASES;
      for (int k = 0; k < EASES; k++)
        if (!strcmp(e, EASE_NAMES[k])) m.ease = k;
      if (m.ease == EASES) luaL_error(L, "motion: no such ease");
      lua_pop(L, 1);
      for (int k = 0; k < n; k++) {
        if (lua_rawgeti(L, -1, k + 1) != LUA_TTABLE) luaL_error(L, "motion: a step is not a table");
        m.k[k] = {opt_n(L, "at", k / (n - 1.f), 0, 1), read_pose(L, "new"), read_pose(L, "old")};
        if (k && m.k[k].at < m.k[k - 1].at) luaL_error(L, "motion: the steps go backwards");
        lua_pop(L, 1);
      }
      m.n = n;
    }
    lua_pop(L, 1);
  }
  lua_pop(L, 1);
}
static int rt_main(lua_State *L) {
  Runtime *r = rt_of(L);
  const PackFile *f = pack_find(r->pack, "main.lua");
  if (luaL_loadbufferx(L, (const char *)r->blob + f->at, f->size, "=main.lua", "t") != LUA_OK) return lua_error(L);
  lua_call(L, 0, 0);
  if (r->man.kind == K_THEME) {
    for (int i = 0; i < SURF_N; i++) r->has |= (uint32_t)(lua_getglobal(L, SURF_NAMES[i]) == LUA_TFUNCTION && (int)r->man.engine >= surf_engine(i)) << i, lua_pop(L, 1);
    if (r->man.engine >= 5) read_motions(L);
    return 0;
  }
  if (lua_getglobal(L, "draw") != LUA_TFUNCTION) luaL_error(L, "no draw()");
  r->bare = r->man.app && r->man.engine >= 7 && lua_getglobal(L, "bare") == LUA_TBOOLEAN && lua_toboolean(L, -1);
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
static int rt_surf(lua_State *L) {
  const ThemeState &s = *(const ThemeState *)lua_touserdata(L, 1);
  if (lua_getglobal(L, SURF_NAMES[s.surf]) != LUA_TFUNCTION) return 0;
  push_w(L, s.w);
  lua_newtable(L);
  lua_pushnumber(L, s.at), lua_setfield(L, -2, "at"), lua_pushboolean(L, s.fresh), lua_setfield(L, -2, "fresh"), lua_pushinteger(L, millis() & 0x7FFFFFFF), lua_setfield(L, -2, "up");
  for (int i = 0; i < s.data_n;) {
    const char kind = s.data[i], *key = s.data + i + 1, *v = key + strlen(key) + 1;
    if (kind == 's') lua_pushstring(L, v);
    else if (kind == 'b') lua_pushboolean(L, *v);
    else lua_pushinteger(L, atol(v));
    lua_setfield(L, -2, key), i = v + strlen(v) + 1 - s.data;
  }
  lua_newtable(L);
  for (int i = 0; i < s.n; i++) {
    lua_newtable(L);
    lua_pushstring(L, s.items[i].id), lua_setfield(L, -2, "id"), lua_pushstring(L, s.items[i].name), lua_setfield(L, -2, "name");
    lua_pushboolean(L, s.items[i].removable), lua_setfield(L, -2, "removable"), lua_pushboolean(L, s.items[i].now), lua_setfield(L, -2, "now"), lua_pushstring(L, s.items[i].more), lua_setfield(L, -2, "more");
    lua_pushinteger(L, s.items[i].kind), lua_setfield(L, -2, "kind"), lua_pushinteger(L, s.items[i].count), lua_setfield(L, -2, "count"), lua_pushinteger(L, s.items[i].color), lua_setfield(L, -2, "color"), lua_rawseti(L, -2, i + 1);
  }
  lua_setfield(L, -2, "items");
  return lua_call(L, 2, 0), 0;
}
static int rt_act(lua_State *L) {
  const ThemeAct &a = *(const ThemeAct *)lua_touserdata(L, 1);
  if (lua_getglobal(L, a.phase ? "moved" : "act") != LUA_TFUNCTION) return 0;
  lua_pushstring(L, a.name), lua_pushstring(L, a.arg);
  if (a.phase) {
    auto num = [&](const char *k, float v) { lua_pushnumber(L, v), lua_setfield(L, -2, k); };
    lua_newtable(L), lua_pushstring(L, PHASE_NAMES[a.phase]), lua_setfield(L, -2, "phase");
    num("x", a.x), num("y", a.y), num("dx", a.dx), num("dy", a.dy), num("ms", a.ms), num("vx", a.vx), num("vy", a.vy);
  }
  return lua_call(L, a.phase ? 3 : 2, 0), 0;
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
  heap_caps_free((void *)r->blob), heap_caps_free(r->data), heap_caps_free(r->style), heap_caps_free(r);
}
static const char *const ADD_WDAY[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char *const ADD_MONTH[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
static void add_words(const StyleAdd &a, const FaceState &w, char *s, size_t cap) {
  const char *const wday = ADD_WDAY[w.wday % 7], *const month = ADD_MONTH[w.mon % 12];
  *s = 0;
  switch (a.kind) {
    case ADD_TIME: snprintf(s, cap, w.h24 ? "%02d:%02d" : "%d:%02d", w.h24 ? w.hour : (w.hour + 11) % 12 + 1, w.min); break;
    case ADD_SECONDS: if (w.secs) snprintf(s, cap, "%02d", w.sec); break;
    case ADD_DATE: snprintf(s, cap, "%s %d %s", wday, w.day, month); break;
    case ADD_WEEKDAY: snprintf(s, cap, "%s", wday); break;
    case ADD_DAY: snprintf(s, cap, "%d", w.day); break;
    case ADD_BATTERY: snprintf(s, cap, w.battery < 0 ? "--" : "%d%%", w.battery); break;
    case ADD_TEXT: snprintf(s, cap, "%s", a.words); break;
  }
}
static void add_shape(Runtime *r, Shape s, float x0, float x1, float half) {
  part_box(r, x0, s.y - half, x1, s.y + half);
  const int16_t box[4] = {(int16_t)(x0 - half), (int16_t)(s.y - 2 * half - 2), (int16_t)(x1 + half + 2), (int16_t)(s.y + 2 * half + 2)};
  memcpy(s.box, box, sizeof box);
  if (r->out->n < SHAPES_MAX + SHAPES_ADDS) r->out->s[r->out->n++] = s;
}
static void adds_draw(Runtime *r, const FaceState &w) {
  for (int i = 0; r->style && i < r->style->adds_n; i++) {
    const StyleAdd &a = r->style->adds[i];
    PartInfo &p = r->parts[r->part = r->parts_n++];
    memset(&p, 0, sizeof p), snprintf(p.name, sizeof p.name, "+%d", i);
    const float k = a.scale / 100.f;
    const uint32_t c = a.kind == ADD_BATTERY && w.charging ? 0x34C759 : a.c;
    char words[STYLE_WORDS + 1];
    add_words(a, w, words, sizeof words);
    const size_t n = strlen(words) + 1;
    const int font = a.kind == ADD_TIME || a.kind == ADD_SECONDS ? 5 : a.kind == ADD_BATTERY ? 0 : 1;
    const float tw = text_w(*SHAPE_FONTS[font], words) * k, icon = a.kind == ADD_BATTERY ? 38 * k : 0, left = a.x - (tw + icon) / 2;
    Shape s = {};
    s.x = a.x, s.y = a.y, s.c = c, s.k = k;
    if (a.kind == ADD_BLUETOOTH) s.kind = SH_BT, s.c = w.bt == BT_S_CONNECTED ? c : blend_rgb(0, c, w.bt == BT_S_ON ? 9 : 5), add_shape(r, s, a.x - 10 * k, a.x + 10 * k, 16 * k);
    if (a.kind == ADD_BATTERY) s.kind = SH_BATTERY, s.x = left + 15 * k, s.a = (uint8_t)w.battery, s.b = 1, add_shape(r, s, left, left + 31 * k, 9 * k);
    if (n > 1 && r->out->text_n + n <= sizeof r->out->text) {
      Shape t = {};
      t.kind = SH_TEXT, t.a = font, t.b = LEFT, t.x = left + icon, t.y = a.y, t.c = c, t.k = k, t.at = r->out->text_n;
      memcpy(r->out->text + t.at, words, n), r->out->text_n += n;
      add_shape(r, t, left + icon, left + icon + tw, SHAPE_FONTS[font]->cap * k / 2);
    }
  }
}
static bool rt_run(Runtime *r, const FaceState &w, ShapeList *out, bool preview, char *err, size_t cap) {
  out->clear(), paint_none(r), r->out = out, r->small = preview, r->parts_n = 0, part_set(r, -1, 0, 0);
  const bool ok = rt_call(r, rt_draw, (void *)&w, DRAW_OPS, DRAW_MS, err, cap);
  if (ok && !preview) adds_draw(r, w);
  r->out = nullptr;
  if (!ok) out->clear();
  return ok;
}
static bool rt_surface(Runtime *r, const ThemeState &s, Surf *out, char *err, size_t cap) {
  out->list.clear(), paint_none(r), out->tall = 0, out->zones_n = 0, out->end = out->snap = 0, out->start = -1, out->fresh = s.fresh, out->surf = s.surf;
  r->out = &out->list, r->surf = out, r->small = false, r->parts_n = 0, part_set(r, -1, 0, 0);
  const bool ok = rt_call(r, rt_surf, (void *)&s, DRAW_OPS, DRAW_MS, err, cap);
  r->out = nullptr, r->surf = nullptr;
  return ok;
}
static const char *pictures_check(const uint8_t *b, const Pack &k) {
  for (int i = 0; i < k.n; i++) {
    const uint8_t *p = b + k.f[i].at;
    const uint32_t n = k.f[i].size;
    if (n >= 4 && !memcmp(p, "OWF1", 4))
      if (const char *e = font_check(p, n)) return e;
    if (n < 4 || memcmp(p, "OWI1", 4)) continue;
    if (n < 12) return "bad picture";
    const uint32_t w = get16(p + 4), h = get16(p + 6);
    if (!w || !h || w > 512 || h > 512 || p[8] > 1 || n != 12 + w * h * (p[8] ? 3 : 2)) return "bad picture";
  }
  return nullptr;
}
static Runtime *rt_open(uint8_t *blob, size_t n, char *err, size_t cap, AppData *data = nullptr, Style *style = nullptr) {
  Runtime *r = (Runtime *)psram(sizeof(Runtime));
  if (!r) return heap_caps_free(blob), heap_caps_free(data), heap_caps_free(style), snprintf(err, cap, "out of memory"), nullptr;
  memset(r, 0, sizeof *r), r->blob = blob, r->blob_n = n, r->data = data, r->style = style;
  const char *e = pack_head(blob, n, n, r->pack, r->man);
  if (!e && !pack_find(r->pack, "main.lua")) e = "no main.lua";
  if (!e && r->man.engine > ENGINE_V) e = "needs a newer firmware";
  if (!e) e = pictures_check(blob, r->pack);
  if (!e && !(r->L = lua_newstate(rt_alloc, r))) e = "out of memory";
  if (e) return snprintf(err, cap, "%s", e), rt_close(r), nullptr;
  *(Runtime **)lua_getextraspace(r->L) = r;
  if (!rt_call(r, rt_setup, nullptr, LOAD_OPS, LOAD_MS, err, cap) || !rt_call(r, rt_main, nullptr, LOAD_OPS, LOAD_MS, err, cap))
    return rt_close(r), nullptr;
  return r;
}
