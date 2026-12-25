#pragma once
#include <utility>
#include "../board/diag.h"
#include "engine.h"
#include "store.h"

enum Channel : uint8_t { CH_WATCH, CH_BLE, CH_USB };
#define OP_PREVIEWS 0xF0
#define LUA_STACK 131072
struct StoreMsg { uint8_t ch, n, b[FRAME_MAX]; };

static ShapeList *face_front, *face_back, *face_tried;
static Runtime *rt_now, *rt_tried;
#define MINI_FILES (2 * 1024 * 1024)
struct Mini { char id[ID_MAX + 1]; ShapeList *list; uint8_t *blob; size_t blob_n; };
static Mini minis[FACES_MAX];
static int minis_n;
static FaceState face_want;
static volatile bool face_asked;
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

enum JobKind : uint8_t { J_RUN, J_TRY, J_TAKE, J_DROP, J_UNLOAD, J_PREVIEW };
struct Job {
  JobKind kind;
  uint8_t *blob;
  size_t n;
  const char *who;
  ShapeList *out;
  char err[80];
  bool ok;
};
static FaceState face_state();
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
      rt_tried = rt_open(j.blob, j.n, j.err, sizeof j.err);
      j.ok = rt_tried && rt_run(rt_tried, tried_state, face_back, true, j.err, sizeof j.err) &&
             rt_run(rt_tried, tried_state, face_tried, false, j.err, sizeof j.err);
      if (!j.ok) rt_close(rt_tried), rt_tried = nullptr;
      else Serial.printf("face: %s started in %lu us\n", rt_tried->man.id, (unsigned long)(micros() - t0));
      break;
    case J_TAKE: {
      rt_change(rt_tried), rt_tried = nullptr, face_shown = face_shown + 1;
      const FaceState s = face_state();
      Job run = {J_RUN};
      if (memcmp(&s, &tried_state, sizeof s)) job_do(run);
      break;
    }
    case J_DROP: rt_close(rt_tried), rt_tried = nullptr; break;
    case J_UNLOAD: rt_change(nullptr); break;
    case J_PREVIEW: {
      guard_set(j.who);
      Runtime *r = rt_open(j.blob, j.n, j.err, sizeof j.err);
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
#else
static SemaphoreHandle_t faces_mx, job_done;
static QueueHandle_t job_q, store_q;
static TaskHandle_t lua_handle;
static portMUX_TYPE face_mux = portMUX_INITIALIZER_UNLOCKED;
static void faces_lock() { xSemaphoreTakeRecursive(faces_mx, portMAX_DELAY); }
static void faces_unlock() { xSemaphoreGiveRecursive(faces_mx); }
static FaceState face_state() {
  portENTER_CRITICAL(&face_mux);
  const FaceState s = face_want;
  portEXIT_CRITICAL(&face_mux);
  return s;
}
static void lua_task(void *) {
  for (Job *j;;)
    if (xQueueReceive(job_q, &j, portMAX_DELAY) == pdTRUE) {
      vTaskDelay(1);
      if (j) job_do(*j), xSemaphoreGive(job_done);
      else {
        Job run = {J_RUN};
        job_do(run);
      }
    }
}
static bool lua_do(Job &j) {
  Job *p = &j;
  xQueueSend(job_q, &p, portMAX_DELAY), xSemaphoreTake(job_done, portMAX_DELAY);
  return j.ok;
}
#endif

static void *store_mem(size_t n) { return psram(n); }
static void store_mem_free(void *p) { heap_caps_free(p); }
static bool face_try(uint8_t *blob, size_t n, const char *who, char *err, size_t cap) {
  Job j = {J_TRY, blob, n, who};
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
static void previews_make() {
  size_t files = 0;
  for (int i = 0; i < FACES_MAX; i++) {
    Mini m = {};
    if (i < faces_n) {
      strcpy(m.id, faces[i].id);
      uint8_t *b = *faces[i].err ? nullptr : file_blob(path("p", m.id), m.blob_n);
      if (b && (m.list = (ShapeList *)psram(sizeof(ShapeList)))) {
        m.list->clear();
        Job j = {J_PREVIEW, b, m.blob_n, m.id, m.list};
        lua_do(j), m.blob = j.blob;
        if (m.blob && (files += m.blob_n) > MINI_FILES) files -= m.blob_n, m.list->clear();
      } else heap_caps_free(b);
    }
    faces_lock();
    std::swap(m, minis[i]);
    if (i >= faces_n) minis_n = faces_n;
    else minis_n = max(minis_n, i + 1);
    faces_unlock();
    heap_caps_free(m.list), heap_caps_free(m.blob);
  }
  face_dirty = true;
}
static const Mini *mini_of(const char *id) {
  for (int i = 0; i < minis_n; i++)
    if (!strcmp(minis[i].id, id)) return minis[i].list ? &minis[i] : nullptr;
  return nullptr;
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

static void link_send(uint8_t ch, const uint8_t *b, size_t n);
static void store_quiet();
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
      if (m.ch == CH_WATCH && m.b[0] == OP_PREVIEWS) previews_make();
      else {
        const uint32_t h = (uint32_t)crc16(m.b, m.n) << 16 | m.n << 8 | m.b[1];
        if (m.ch != CH_WATCH && m.b[0] >= OP_FINISH && last_n[m.ch] && h == last_h[m.ch] && millis() - last_ms[m.ch] < 10000) {
          link_send(m.ch, last[m.ch], last_n[m.ch]);
          continue;
        }
        if (m.ch == CH_WATCH) store_quiet();
        const size_t n = store_handle(m.b, m.n, out);
        if (m.ch != CH_WATCH && n) {
          if (m.b[0] >= OP_FINISH) memcpy(last[m.ch], out, n), last_n[m.ch] = n, last_h[m.ch] = h, last_ms[m.ch] = millis();
          link_send(m.ch, out, n);
        }
        if (m.ch == CH_BLE) link_busy = up.on;
        if (m.b[0] == OP_FINISH) Serial.printf("store: stacks left: store %u, lua %u of %u\n", uxTaskGetStackHighWaterMark(nullptr),
                                               uxTaskGetStackHighWaterMark(lua_handle), LUA_STACK);
      }
    }
    if (link_busy && (!up.on || millis() - up.ms > 5000)) link_busy = false;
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
  return b[0] == OP_PREVIEWS ? previews_make() : (void)store_handle(b, n, out), true;
}
#endif

static void face_update(const FaceState &s) {
  if (!memcmp(&s, &face_want, sizeof s)) return;
#ifdef ORBIT_HOST
  face_want = s;
  Job run = {J_RUN};
  job_do(run);
#else
  portENTER_CRITICAL(&face_mux);
  face_want = s;
  portEXIT_CRITICAL(&face_mux);
  if (face_asked || !rt_now) return;
  face_asked = true;
  Job *none = nullptr;
  if (xQueueSend(job_q, &none, 0) != pdTRUE) face_asked = false, memset(&face_want, 0, sizeof face_want);
#endif
}
static bool face_ask(Op op, const char *id) {
  uint8_t b[3 + ID_MAX] = {op, 0, (uint8_t)strlen(id)};
  memcpy(b + 3, id, b[2]);
  return store_post(CH_WATCH, b, 3 + b[2]);
}
static void previews_ask() {
  const uint8_t b[2] = {OP_PREVIEWS, 0};
  store_post(CH_WATCH, b, 2);
}
static int face_key_at(int x, int y) {
  int key = -1;
  faces_lock();
  for (int i = 0; rt_now && i < face_front->keys_n; i++) {
    const KeyZone &z = face_front->keys[i];
    if (x >= z.x && x < z.x + z.w && y >= z.y && y < z.y + z.h) key = z.key;
  }
  faces_unlock();
  return key;
}
static void faces_begin(const FaceState &s) {
  face_want = s;
  for (ShapeList **l : {&face_front, &face_back, &face_tried}) *l = (ShapeList *)psram(sizeof(ShapeList)), (*l)->clear();
#ifndef ORBIT_HOST
  guard_begin();
  faces_mx = xSemaphoreCreateRecursiveMutex(), job_done = xSemaphoreCreateBinary();
  job_q = xQueueCreate(4, sizeof(Job *));
  store_q = xQueueCreateWithCaps(2 * WINDOW, sizeof(StoreMsg), MALLOC_CAP_SPIRAM);
  xTaskCreatePinnedToCoreWithCaps(lua_task, "lua", LUA_STACK, nullptr, 1, &lua_handle, 0, MALLOC_CAP_SPIRAM);
  xTaskCreatePinnedToCore(store_task, "store", 8192, nullptr, 1, nullptr, 0);
#endif
}
