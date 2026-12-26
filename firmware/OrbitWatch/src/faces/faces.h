#pragma once
#include <utility>
#include "../board/diag.h"
#include "engine.h"
#include "store.h"

enum Channel : uint8_t { CH_WATCH, CH_BLE, CH_USB };
#include "../link/calls.h"
#include "../link/theme.h"
#include "../link/timesync.h"
#include "../link/langsync.h"
#include "../link/notes.h"
#include "../link/player.h"
#define OP_PREVIEWS 0xF0
#define OP_ICONS 0xF1
#define OP_APP_OPEN 0xF2
#define OP_APP_CLOSE 0xF3
#define LUA_STACK 131072
struct StoreMsg { uint8_t ch, n, b[FRAME_MAX]; };

static ShapeList *face_front, *face_back, *face_tried;
static Runtime *rt_now, *rt_tried;
#define MINI_FILES (2 * 1024 * 1024)
struct Mini { char id[ID_MAX + 1]; ShapeList *list; uint8_t *blob; size_t blob_n; };
static Mini minis[FACES_MAX];
static int minis_n;
static Mini icons[PROGS_MAX];
static int icons_n;
static ShapeList *app_front, *app_back;
static Runtime *rt_app;
static FaceState app_want;
static AppTap app_taps[8];
static int app_taps_n;
static volatile bool app_asked, app_fresh, app_dirty, app_hit;
static volatile uint32_t app_wake_at, app_calls;
static char app_called[ID_MAX + 1];
static Runtime *rt_theme;
#define SLOTS 4
static Surf *surf_front[SLOTS], *surf_back;
static ThemeState *theme_want[SLOTS];
static volatile uint8_t theme_slot;
static Motion theme_motion[MOTIONS];
static void (*theme_fill)(ThemeState &s, uint8_t surf);
static int slot_of(uint8_t f) { return f == SURF_MENU ? 0 : f == SURF_NOTES ? 2 : f == SURF_PEEK || f == SURF_CHARGE ? 3 : 1; }
static Surf *surf_of(uint8_t f) { return surf_front[slot_of(f)]->surf == f ? surf_front[slot_of(f)] : nullptr; }
static ThemeAct theme_acts[8];
static int theme_acts_n;
static volatile uint32_t theme_has, theme_wake_at[SLOTS];
static volatile bool theme_asked, theme_fresh, theme_drawn, theme_again[SLOTS];
static FaceState face_want;
static volatile bool face_asked, face_fresh;
static volatile bool face_dirty;
static volatile bool faces_ready;
static volatile uint32_t face_shown;
static volatile bool link_busy;
static uint32_t lua_us;

#define GUARD_MAGIC 0x0B17FACE
static RTC_NOINIT_ATTR struct { uint32_t magic, crashes; char what[ID_MAX + 1]; } guard;
static char guard_was[ID_MAX + 1];
static void guard_set(const char *what) { snprintf(guard.what, sizeof guard.what, "%s", what); }
static void guard_begin() {
  const esp_reset_reason_t why = esp_reset_reason();
  const bool crash = why == ESP_RST_PANIC || why == ESP_RST_INT_WDT || why == ESP_RST_TASK_WDT || why == ESP_RST_WDT;
  if (guard.magic != GUARD_MAGIC || why == ESP_RST_POWERON) guard.magic = GUARD_MAGIC, guard.crashes = 0, guard.what[0] = 0;
  guard.what[ID_MAX] = 0;
  if (crash) {
    guard.crashes++, strcpy(guard_was, guard.what);
    if (*guard_was) Serial.printf("boot: it crashed in \"%s\"\n", guard_was);
  }
  store_safe = guard.crashes >= 3;
  guard.what[0] = 0;
}
static void guard_poll() {
  if (guard.crashes && millis() > 60000) guard.crashes = 0;
}

enum JobKind : uint8_t { J_RUN, J_TRY, J_TAKE, J_DROP, J_UNLOAD, J_PREVIEW, J_APP_RUN, J_APP_UNLOAD, J_THEME_RUN, J_THEME_UNLOAD };
struct Job {
  JobKind kind;
  uint8_t *blob;
  size_t n;
  const char *who;
  ShapeList *out;
  char err[80];
  bool ok;
  AppData *data;
  Style *style;
};
static FaceState face_state();
static FaceState app_state();
static FaceState tried_state;
static void rt_change(Runtime *r) {
  faces_lock();
  Runtime *old = rt_now;
  rt_now = r;
  if (r) std::swap(face_front, face_tried);
  faces_unlock();
  face_dirty = true;
  rt_close(old);
}
static void app_change(Runtime *r) {
  faces_lock();
  Runtime *old = rt_app;
  rt_app = r, app_taps_n = 0, app_wake_at = 0;
  if (r) std::swap(app_front, face_tried);
  faces_unlock();
  app_fresh = app_dirty = true;
  rt_close(old);
}
static void theme_change(Runtime *r) {
  faces_lock();
  Runtime *old = rt_theme;
  rt_theme = r, theme_acts_n = theme_cmds_n = 0, theme_has = r ? r->has : 0;
  for (int i = 0; i < SLOTS; i++) theme_wake_at[i] = 0;
  if (r) memcpy(theme_motion, r->motions, sizeof theme_motion);
  else memset(theme_motion, 0, sizeof theme_motion);
  for (Surf *s : surf_front) s->surf = SURF_N;
  faces_unlock();
  theme_fresh = theme_drawn = true;
  rt_close(old);
}
static bool theme_run(char *err, size_t cap) {
  static ThemeState &s = *(ThemeState *)psram(sizeof(ThemeState));
  ThemeAct acts[8];
  faces_lock();
  s = *theme_want[theme_slot];
  const int n = theme_acts_n;
  memcpy(acts, theme_acts, sizeof acts), theme_acts_n = 0;
  faces_unlock();
  rt_theme->wake = 0;
  for (int i = 0; i < n; i++) {
    rt_theme->acting = true;
    const bool ok = rt_call(rt_theme, rt_act, &acts[i], DRAW_OPS, DRAW_MS, err, cap);
    rt_theme->acting = false;
    if (!ok) return false;
  }
  for (int i = 0; n && i < SLOTS; i++)
    if (i != slot_of(s.surf)) theme_again[i] = true;
  if (!rt_surface(rt_theme, s, surf_back, err, cap)) return false;
  faces_lock(), std::swap(surf_front[slot_of(s.surf)], surf_back), faces_unlock();
  theme_wake_at[slot_of(s.surf)] = rt_theme->wake ? (millis() + rt_theme->wake) | 1 : 0;
  return true;
}
static bool theme_tryout(Runtime *r, char *err, size_t cap) {
  static ThemeState &s = *(ThemeState *)psram(sizeof(ThemeState));
  for (int i = 0; theme_fill && i < SURF_N; i++) {
    if (!(r->has >> i & 1)) continue;
    memset(&s, 0, sizeof s), s.surf = i, s.fresh = true, s.w = face_state(), theme_fill(s, i);
    if (!rt_surface(r, s, surf_back, err, cap)) return false;
  }
  return true;
}
static bool app_run(char *err, size_t cap) {
  AppTap taps[8];
  faces_lock();
  const int n = app_taps_n;
  memcpy(taps, app_taps, sizeof taps), app_taps_n = 0;
  faces_unlock();
  rt_app->wake = 0;
  for (int i = 0; i < n; i++) {
    taps[i].w = app_state();
    if (!rt_call(rt_app, rt_tap, &taps[i], DRAW_OPS, DRAW_MS, err, cap)) return false;
    if (taps[i].hit) app_hit = true;
  }
  if (!rt_run(rt_app, app_state(), app_back, false, err, cap)) return false;
  faces_lock(), std::swap(app_front, app_back), faces_unlock();
  app_wake_at = rt_app->wake ? (millis() + rt_app->wake) | 1 : 0;
  return true;
}
static void job_do(Job &j) {
  const uint32_t t0 = micros();
  switch (j.kind) {
    case J_RUN: {
      face_asked = false;
      if (!rt_now) break;
      guard_set(rt_now->man.id);
      if (rt_run(rt_now, face_state(), face_back, false, j.err, sizeof j.err)) {
        faces_lock(), std::swap(face_front, face_back), faces_unlock();
        face_dirty = true, lua_us = micros() - t0;
        Serial.printf("face: %s, script %lu us, %d shapes, work %lu, memory %u\n", rt_now->man.id, (unsigned long)lua_us,
                      face_front->n, (unsigned long)face_front->cost, (unsigned)(rt_now->used + rt_now->blob_n));
      } else {
        Serial.printf("face: %s closed: %s\n", rt_now->man.id, j.err);
        face_err(rt_now->man.id, j.err), rt_change(nullptr);
      }
      break;
    }
    case J_TRY:
      guard_set(j.who);
      tried_state = face_state();
      rt_tried = rt_open(j.blob, j.n, j.err, sizeof j.err, j.data, j.style);
      if (rt_tried && rt_tried->man.kind == K_THEME) {
        if (!(j.ok = theme_tryout(rt_tried, j.err, sizeof j.err))) rt_close(rt_tried), rt_tried = nullptr;
        break;
      }
      j.ok = rt_tried && rt_run(rt_tried, tried_state, face_back, true, j.err, sizeof j.err) &&
             rt_run(rt_tried, tried_state, face_tried, false, j.err, sizeof j.err);
      if (!j.ok) rt_close(rt_tried), rt_tried = nullptr;
      else Serial.printf("face: %s started in %lu us\n", rt_tried->man.id, (unsigned long)(micros() - t0));
      break;
    case J_TAKE: {
      if (rt_tried->man.kind == K_THEME) {
        theme_change(rt_tried), rt_tried = nullptr;
        break;
      }
      if (rt_tried->man.app) {
        app_change(rt_tried), rt_tried = nullptr;
        break;
      }
      rt_change(rt_tried), rt_tried = nullptr, face_shown = face_shown + 1;
      const FaceState s = face_state();
      Job run = {J_RUN};
      if (memcmp(&s, &tried_state, sizeof s)) job_do(run);
      break;
    }
    case J_DROP: rt_close(rt_tried), rt_tried = nullptr; break;
    case J_UNLOAD: rt_change(nullptr); break;
    case J_APP_UNLOAD: app_change(nullptr); break;
    case J_THEME_UNLOAD: theme_change(nullptr); break;
    case J_THEME_RUN:
      theme_asked = false;
      if (!rt_theme) break;
      guard_set(rt_theme->man.id);
      if (!theme_run(j.err, sizeof j.err)) {
        Serial.printf("theme: %s closed: %s\n", rt_theme->man.id, j.err);
        face_err(rt_theme->man.id, j.err), theme_change(nullptr);
      }
      theme_drawn = true;
      break;
    case J_APP_RUN:
      app_asked = false;
      if (!rt_app) break;
      guard_set(rt_app->man.id);
      if (!app_run(j.err, sizeof j.err)) {
        Serial.printf("app: %s closed: %s\n", rt_app->man.id, j.err);
        face_err(rt_app->man.id, j.err), app_change(nullptr);
      }
      app_dirty = true;
      break;
    case J_PREVIEW: {
      guard_set(j.who);
      Runtime *r = rt_open(j.blob, j.n, j.err, sizeof j.err, nullptr, j.style);
      j.ok = r && rt_run(r, face_state(), j.out, true, j.err, sizeof j.err);
      j.blob = nullptr;
      for (int i = 0; j.ok && i < j.out->n; i++)
        if (j.out->s[i].kind == SH_IMAGE) j.blob = (uint8_t *)r->blob;
      if (j.blob) r->blob = nullptr;
      rt_close(r);
      break;
    }
  }
  guard_set("");
}

#ifdef ORBIT_HOST
static void faces_lock() {}
static void faces_unlock() {}
static bool lua_do(Job &j) { return job_do(j), j.ok; }
static FaceState face_state() { return face_want; }
static FaceState app_state() { return app_want; }
#else
static SemaphoreHandle_t faces_mx, job_done;
static QueueHandle_t job_q, store_q;
static TaskHandle_t lua_handle;
static portMUX_TYPE face_mux = portMUX_INITIALIZER_UNLOCKED;
static void faces_lock() { xSemaphoreTakeRecursive(faces_mx, portMAX_DELAY); }
static void faces_unlock() { xSemaphoreGiveRecursive(faces_mx); }
static FaceState state_of(const FaceState &from) {
  portENTER_CRITICAL(&face_mux);
  const FaceState s = from;
  portEXIT_CRITICAL(&face_mux);
  return s;
}
static FaceState face_state() { return state_of(face_want); }
static FaceState app_state() { return state_of(app_want); }
static void lua_task(void *) {
  for (Job *j;;)
    if (xQueueReceive(job_q, &j, portMAX_DELAY) == pdTRUE) {
      vTaskDelay(1);
      if (j) job_do(*j), xSemaphoreGive(job_done);
      else {
        Job face = {J_RUN}, app = {J_APP_RUN};
        if (face_asked) job_do(face);
        if (app_asked) job_do(app);
        Job theme = {J_THEME_RUN};
        if (theme_asked) job_do(theme);
      }
    }
}
static bool lua_do(Job &j) {
  Job *p = &j;
  xQueueSend(job_q, &p, portMAX_DELAY), xSemaphoreTake(job_done, portMAX_DELAY);
  return j.ok;
}
#endif

static void store_quiet();
static void *store_mem(size_t n) { return psram(n); }
static void store_mem_free(void *p) { heap_caps_free(p); }
static bool face_try(uint8_t *blob, size_t n, const char *who, char *err, size_t cap, AppData *data, Style *style) {
  Job j = {J_TRY, blob, n, who};
  j.data = data, j.style = style;
  if (lua_do(j)) return true;
  return snprintf(err, cap, "%s", j.err), false;
}
static void face_take(bool show) {
  Job j = {show ? J_TAKE : J_DROP};
  lua_do(j);
}
static void face_unload() {
  Job j = {J_UNLOAD};
  lua_do(j);
}
static void theme_unload() {
  Job j = {J_THEME_UNLOAD};
  lua_do(j);
}
static bool app_loaded(const char *id) {
  faces_lock();
  const bool yes = rt_app && !strcmp(rt_app->man.id, id);
  faces_unlock();
  return yes;
}
static AppData *app_data(const char *id) {
  AppData *d = (AppData *)psram(sizeof(AppData));
  if (d) d->dirty = false, d->n = file_get(path(data_name(id)), d->b, APP_DATA);
  return d;
}
static void app_flush() {
  static AppData *d = (AppData *)psram(sizeof(AppData));
  char id[ID_MAX + 1];
  faces_lock();
  const bool dirty = d && rt_app && rt_app->data && rt_app->data->dirty;
  if (dirty) *d = *rt_app->data, rt_app->data->dirty = false, strcpy(id, rt_app->man.id);
  faces_unlock();
  if (dirty) store_quiet();
  if (dirty && !file_put(data_name(id), d->b, d->n)) Serial.printf("store: the data of %s is not kept\n", id);
}
static void app_unload() {
  Job j = {J_APP_UNLOAD};
  lua_do(j);
}
static bool app_open(const char *id, char *err, size_t cap) {
  if (app_loaded(id)) return true;
  app_flush();
  size_t n;
  uint8_t *b = file_blob(path("p", id), n);
  if (!b) return snprintf(err, cap, "cannot be read"), face_err(id, err), false;
  if (!face_try(b, n, id, err, cap, app_data(id))) return face_err(id, err), Serial.printf("app: %s: %s\n", id, err), false;
  return face_take(true), face_err(id, ""), true;
}
static void app_call(const char *id) {
  faces_lock();
  strcpy(app_called, id), app_calls = app_calls + 1;
  faces_unlock();
}
static void previews_make(bool app = false) {
  const FaceInfo *v = app ? progs : faces;
  const int all = app ? progs_n : faces_n;
  Mini *to = app ? icons : minis;
  int &to_n = app ? icons_n : minis_n;
  size_t files = 0;
  for (int i = 0; i < (app ? PROGS_MAX : FACES_MAX); i++) {
    Mini m = {};
    if (i < all) {
      strcpy(m.id, v[i].id);
      uint8_t *b = *v[i].err ? nullptr : file_blob(path("p", m.id), m.blob_n);
      if (b && (m.list = (ShapeList *)psram(sizeof(ShapeList)))) {
        m.list->clear();
        Job j = {J_PREVIEW, b, m.blob_n, m.id, m.list};
        if (!app) j.style = style_get(m.id);
        lua_do(j), m.blob = j.blob;
        if (m.blob && (files += m.blob_n) > MINI_FILES) files -= m.blob_n, m.list->clear();
      } else heap_caps_free(b);
    }
    faces_lock();
    std::swap(m, to[i]);
    if (i >= all) to_n = all;
    else to_n = max(to_n, i + 1);
    faces_unlock();
    heap_caps_free(m.list), heap_caps_free(m.blob);
  }
  face_dirty = theme_fresh = true;
}
static const Mini *mini_in(const Mini *v, int n, const char *id) {
  for (int i = 0; i < n; i++)
    if (!strcmp(v[i].id, id)) return v[i].list ? &v[i] : nullptr;
  return nullptr;
}
static const Mini *mini_of(const char *id) { return mini_in(minis, minis_n, id); }
static const Mini *icon_of(const char *id) { return mini_in(icons, icons_n, id); }
static bool preview_copy(const char *id, bool face, ShapeList &out) {
  faces_lock();
  const Mini *m = face ? mini_of(id) : icon_of(id);
  if (m) out = *m->list;
  faces_unlock();
  return m;
}
static bool own_op(const uint8_t *b, size_t n) {
  char id[ID_MAX + 1], err[80];
  if (b[0] == OP_PREVIEWS || b[0] == OP_ICONS) return previews_make(b[0] == OP_ICONS), true;
  if (b[0] != OP_APP_OPEN && b[0] != OP_APP_CLOSE) return false;
  if (!arg_id(b + 2, n - 2, id)) return true;
  if (b[0] == OP_APP_OPEN && prog_find(id) >= 0) app_open(id, err, sizeof err);
  if (b[0] == OP_APP_CLOSE && app_loaded(id)) app_flush(), app_unload();
  return true;
}

#ifndef ORBIT_HOST
#include <LittleFS.h>
#include <esp_partition.h>
#define STORE_PART "ffat"
static bool part_blank() {
  const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, STORE_PART);
  uint32_t *b = (uint32_t *)heap_caps_malloc(4096, MALLOC_CAP_INTERNAL);
  bool blank = p && b;
  for (uint32_t at = 0; blank && at < p->size; at += 4096) {
    if (esp_partition_read(p, at, b, 4096) != ESP_OK) blank = false;
    for (int i = 0; blank && i < 1024; i++) blank = b[i] == 0xFFFFFFFF;
    if (at % 0x40000 == 0) vTaskDelay(1);
  }
  heap_caps_free(b);
  return blank;
}
static void store_room(uint32_t &total, uint32_t &free_) {
  total = LittleFS.totalBytes();
  const uint32_t used = LittleFS.usedBytes();
  free_ = total > used ? total - used : 0;
}
static bool store_mount() { return LittleFS.begin(false, "/fs", 8, STORE_PART); }
static bool store_format() {
  const uint32_t t0 = millis();
  const bool ok = LittleFS.format() && store_mount();
  Serial.printf("store: formatted%s, %lu ms\n", ok ? "" : " — FAILED", (unsigned long)(millis() - t0));
  if (ok) store_needs_format = false, store_start("");
  return ok;
}

static void store_task(void *) {
  const uint32_t t0 = millis();
  if (!strcmp(guard_was, "storage")) Serial.println("store: not opened, the watch crashed in it");
  else {
    guard_set("storage");
    const bool ok = store_mount();
    const bool blank = !ok && part_blank();
    if (!ok && !blank) store_needs_format = true, Serial.println("store: something else is in the flash's " STORE_PART ", not touched");
    guard_set("");
    if (ok) store_start(guard_was);
    else if (blank) store_format();
  }
  faces_ready = face_dirty = true;
  Serial.printf("store: ready in %lu ms\n", (unsigned long)(millis() - t0));
  static StoreMsg m;
  static uint8_t out[FRAME_MAX], last[3][FRAME_MAX];
  static uint8_t last_n[3];
  static uint32_t last_h[3], last_ms[3];
  for (;;) {
    if (xQueueReceive(store_q, &m, pdMS_TO_TICKS(1000)) == pdTRUE) {
      if (m.ch != CH_WATCH || !own_op(m.b, m.n)) {
        const uint32_t h = (uint32_t)crc16(m.b, m.n) << 16 | m.n << 8 | m.b[1];
        if (m.ch != CH_WATCH && m.b[0] >= OP_FINISH && last_n[m.ch] && h == last_h[m.ch] && millis() - last_ms[m.ch] < 10000) {
          link_send(m.ch, last[m.ch], last_n[m.ch]);
          continue;
        }
        if (m.ch == CH_WATCH) store_quiet();
        const size_t n = calls_op(m.b[0]) ? calls_handle(m.ch, m.b, m.n, out) : time_op(m.b[0]) ? time_handle(m.ch, m.b, m.n, out)
                       : lang_op(m.b[0]) ? lang_handle(m.ch, m.b, m.n, out) : notes_op(m.b[0]) ? notes_handle(m.ch, m.b, m.n, out)
                       : player_op(m.b[0]) ? player_handle(m.ch, m.b, m.n, out)
                       : store_handle(m.b, m.n, out);
        if (m.ch != CH_WATCH && n) {
          if (m.b[0] >= OP_FINISH) memcpy(last[m.ch], out, n), last_n[m.ch] = n, last_h[m.ch] = h, last_ms[m.ch] = millis();
          link_send(m.ch, out, n);
        }
        if (m.ch == CH_BLE) link_busy = up.on || notes_busy();
        if (m.b[0] == OP_FINISH) Serial.printf("store: stacks left: store %u, lua %u of %u\n", uxTaskGetStackHighWaterMark(nullptr),
                                               uxTaskGetStackHighWaterMark(lua_handle), LUA_STACK);
      }
    }
    static uint32_t flushed;
    if (rt_app && !up.on && millis() - flushed > 2000) flushed = millis(), app_flush();
    if (link_busy && !notes_busy() && (!up.on || millis() - up.ms > 5000)) link_busy = false;
  }
}
static bool store_post(uint8_t ch, const uint8_t *b, size_t n) {
  if (n < 1 || n > FRAME_MAX || !store_q) return false;
  StoreMsg m;
  m.ch = ch, m.n = n, memcpy(m.b, b, n);
  return xQueueSend(store_q, &m, 0) == pdTRUE;
}
#else
static bool store_post(uint8_t, const uint8_t *b, size_t n) {
  uint8_t out[FRAME_MAX];
  return own_op(b, n) || store_handle(b, n, out), true;
}
#endif

static void face_update(const FaceState &s) {
  if (!face_fresh && !memcmp(&s, &face_want, sizeof s)) return;
#ifdef ORBIT_HOST
  face_want = s, face_fresh = false;
  Job run = {J_RUN};
  job_do(run);
#else
  portENTER_CRITICAL(&face_mux);
  face_want = s;
  portEXIT_CRITICAL(&face_mux);
  if (face_asked || !rt_now) return;
  face_asked = true, face_fresh = false;
  Job *none = nullptr;
  if (xQueueSend(job_q, &none, 0) != pdTRUE) face_asked = false, memset(&face_want, 0, sizeof face_want);
#endif
}
static void app_tap(int x, int y) {
  faces_lock();
  if (app_taps_n < 8) app_taps[app_taps_n++] = {(int16_t)x, (int16_t)y, false, {}};
  faces_unlock();
}
static void app_update(const FaceState &s) {
  const bool due = app_wake_at && (int32_t)(millis() - app_wake_at) >= 0;
  if (app_asked || (!due && !app_taps_n && !app_fresh && !memcmp(&s, &app_want, sizeof s))) return;
  app_fresh = false;
#ifdef ORBIT_HOST
  app_want = s;
  Job run = {J_APP_RUN};
  job_do(run);
#else
  portENTER_CRITICAL(&face_mux);
  app_want = s;
  portEXIT_CRITICAL(&face_mux);
  app_asked = true;
  Job *none = nullptr;
  if (xQueueSend(job_q, &none, 0) != pdTRUE) app_asked = false, app_fresh = true;
#endif
}
static void theme_act(const char *name, const char *arg) {
  faces_lock();
  if (theme_acts_n < 8) {
    ThemeAct &a = theme_acts[theme_acts_n++];
    a = {}, snprintf(a.name, sizeof a.name, "%s", name), snprintf(a.arg, sizeof a.arg, "%s", arg);
  }
  faces_unlock();
}
static void theme_pull(const ThemeAct &a) {
  faces_lock();
  const bool over = theme_acts_n && a.phase == P_MOVE && theme_acts[theme_acts_n - 1].phase == P_MOVE;
  if (over || theme_acts_n >= 8) theme_acts[theme_acts_n - 1] = a;
  else theme_acts[theme_acts_n++] = a;
  faces_unlock();
}
static bool theme_update(const ThemeState &s) {
  const int k = slot_of(s.surf);
  if (theme_fresh) {
    theme_fresh = false;
    for (volatile bool &v : theme_again) v = true;
  }
  const bool due = theme_wake_at[k] && (int32_t)(millis() - theme_wake_at[k]) >= 0;
  if (theme_asked || (!due && !theme_acts_n && !theme_again[k] && !memcmp(&s, theme_want[k], sizeof s))) return false;
  theme_again[k] = false;
  faces_lock(), *theme_want[k] = s, faces_unlock();
  theme_slot = k, theme_asked = true;
#ifdef ORBIT_HOST
  Job run = {J_THEME_RUN};
  job_do(run);
#else
  Job *none = nullptr;
  if (xQueueSend(job_q, &none, 0) != pdTRUE) return theme_asked = false, theme_again[k] = true, false;
#endif
  return true;
}
static void theme_blank(Surface f) {
  faces_lock();
  surf_front[slot_of(f)]->surf = SURF_N;
  faces_unlock();
}
static bool zone_at(Surface f, int x, int y, bool hold, Zone &out, bool pull = false) {
  bool hit = false;
  faces_lock();
  const Surf *const s = theme_has >> f & 1 ? surf_of(f) : nullptr;
  for (int i = 0; s && i < s->zones_n; i++) {
    const Zone &z = s->zones[i];
    const int edge = z.act == Z_SLIDE ? SLIDE_EDGE : 0;
    if ((pull ? z.way >= W_PULL_X : z.way == (hold ? W_HOLD : W_TAP)) && x >= z.x - edge && x < z.x + z.w + edge && y >= z.y && y < z.y + z.h) out = z, hit = true;
  }
  faces_unlock();
  return hit;
}
static const char *prog_name(int k) {
  for (int i = 0; i < L_N; i++)
    if (!strcmp(progs[k].id, WORD_KEY[i])) return tr((Word)i);
  return progs[k].name;
}
static bool face_ask(uint8_t op, const char *id) {
  uint8_t b[3 + ID_MAX] = {op, 0, (uint8_t)strlen(id)};
  memcpy(b + 3, id, b[2]);
  return store_post(CH_WATCH, b, 3 + b[2]);
}
static void previews_ask(uint8_t op = OP_PREVIEWS) {
  const uint8_t b[2] = {op, 0};
  store_post(CH_WATCH, b, 2);
}
static int face_key_at(int x, int y, bool app = false) {
  int key = -1;
  faces_lock();
  const ShapeList *l = app ? app_front : face_front;
  for (int i = 0; (app ? rt_app : rt_now) && i < l->keys_n; i++) {
    const KeyZone &z = l->keys[i];
    if (x >= z.x && x < z.x + z.w && y >= z.y && y < z.y + z.h) key = z.key;
  }
  faces_unlock();
  return key;
}
static void faces_begin(const FaceState &s) {
  face_want = s;
  for (ShapeList **l : {&face_front, &face_back, &face_tried, &app_front, &app_back}) *l = (ShapeList *)psram(sizeof(ShapeList)), (*l)->clear();
  auto surf = [] { Surf *s = (Surf *)psram(sizeof(Surf)); return memset(s, 0, sizeof *s), s; };
  surf_back = surf();
  for (ThemeState *&w : theme_want) w = (ThemeState *)psram(sizeof(ThemeState)), memset(w, 0, sizeof *w);
  for (Surf *&s : surf_front) s = surf(), s->surf = SURF_N;
#ifndef ORBIT_HOST
  guard_begin();
  faces_mx = xSemaphoreCreateRecursiveMutex(), job_done = xSemaphoreCreateBinary();
  job_q = xQueueCreate(4, sizeof(Job *));
  store_q = xQueueCreateWithCaps(2 * WINDOW, sizeof(StoreMsg), MALLOC_CAP_SPIRAM);
  xTaskCreatePinnedToCoreWithCaps(lua_task, "lua", LUA_STACK, nullptr, 1, &lua_handle, 0, MALLOC_CAP_SPIRAM);
  xTaskCreatePinnedToCore(store_task, "store", 8192, nullptr, 1, nullptr, 0);
#endif
}
