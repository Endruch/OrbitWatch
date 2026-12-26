#pragma once
#include <Arduino.h>
struct esp_timer_create_args_t {
  void (*callback)(void *);
  void *arg;
  int dispatch_method;
  const char *name;
  bool skip_unhandled_events;
};
struct EmuTimer {
  esp_timer_create_args_t a;
  std::mutex m;
  std::condition_variable cv;
  int64_t at = -1;
};
typedef EmuTimer *esp_timer_handle_t;
enum { ESP_TIMER_TASK };
inline esp_err_t esp_timer_create(const esp_timer_create_args_t *a, esp_timer_handle_t *h) {
  EmuTimer *t = *h = new EmuTimer;
  t->a = *a;
  std::thread([t] {
    std::unique_lock<std::mutex> l(t->m);
    for (;;) {
      if (t->at < 0) { t->cv.wait(l); continue; }
      const int64_t left = t->at - esp_timer_get_time();
      if (left > 0) { t->cv.wait_for(l, std::chrono::microseconds(left)); continue; }
      t->at = -1;
      l.unlock(), t->a.callback(t->a.arg), l.lock();
    }
  }).detach();
  return ESP_OK;
}
inline esp_err_t esp_timer_start_once(esp_timer_handle_t t, uint64_t us) {
  std::lock_guard<std::mutex> l(t->m);
  if (t->at >= 0) return ESP_ERR_INVALID_STATE;
  return t->at = esp_timer_get_time() + us, t->cv.notify_all(), ESP_OK;
}
inline esp_err_t esp_timer_stop(esp_timer_handle_t t) {
  std::lock_guard<std::mutex> l(t->m);
  const bool on = t->at >= 0;
  return t->at = -1, t->cv.notify_all(), on ? ESP_OK : ESP_ERR_INVALID_STATE;
}
