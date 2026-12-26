#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <dirent.h>
#include <execinfo.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <termios.h>
#include <unistd.h>
#include <util.h>
using std::max;
using std::min;

#define IRAM_ATTR
#define RTC_NOINIT_ATTR __attribute__((section("__DATA,rtc"), used))
#define PI 3.14159265358979323846
#define constrain(a, l, h) ((a) < (l) ? (l) : (a) > (h) ? (h) : (a))

typedef int esp_err_t;
typedef int gpio_num_t;
enum { ESP_OK = 0, ESP_FAIL = -1, ESP_ERR_NO_MEM = 0x101, ESP_ERR_INVALID_STATE = 0x103, ESP_ERR_NOT_FOUND = 0x105, ESP_ERR_TIMEOUT = 0x107 };
inline const char *esp_err_to_name(esp_err_t e) {
  switch (e) {
    case ESP_OK: return "ESP_OK";
    case ESP_ERR_NO_MEM: return "ESP_ERR_NO_MEM";
    case ESP_ERR_INVALID_STATE: return "ESP_ERR_INVALID_STATE";
    case ESP_ERR_NOT_FOUND: return "ESP_ERR_NOT_FOUND";
    case ESP_ERR_TIMEOUT: return "ESP_ERR_TIMEOUT";
    default: return "ESP_FAIL";
  }
}

inline std::string emu_state;
inline std::string emu_file(const char *name) { return emu_state + "/" + name; }
inline const auto emu_t0 = std::chrono::steady_clock::now();
inline int64_t esp_timer_get_time() { return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - emu_t0).count(); }
inline uint32_t micros() { return (uint32_t)esp_timer_get_time(); }
inline uint32_t millis() { return (uint32_t)(esp_timer_get_time() / 1000); }

struct EmuTask {
  std::string name;
  std::mutex m;
  std::condition_variable cv;
  uint32_t bits = 0;
  bool told = false;
  std::atomic<uint32_t> wakes{0};
  std::atomic<uint64_t> cpu_us{0};
};
typedef EmuTask *TaskHandle_t;
inline std::mutex emu_tasks_m;
inline std::vector<EmuTask *> emu_tasks;
inline thread_local EmuTask *emu_me;
inline EmuTask *emu_task(const char *name) {
  EmuTask *t = new EmuTask;
  t->name = name;
  std::lock_guard<std::mutex> l(emu_tasks_m);
  return emu_tasks.push_back(t), t;
}
inline void emu_woke() {
  if (!emu_me) return;
  timespec t;
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
  emu_me->wakes++, emu_me->cpu_us = t.tv_sec * 1000000ull + t.tv_nsec / 1000;
}
inline void delay(uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)), emu_woke(); }

typedef int BaseType_t;
typedef uint32_t TickType_t;
#define pdFALSE 0
#define pdTRUE 1
#define pdPASS 1
#define pdMS_TO_TICKS(x) ((TickType_t)(x))
#define portMAX_DELAY 0xFFFFFFFFu
#define portYIELD_FROM_ISR(...)
template <class P> bool emu_wait(std::condition_variable &cv, std::unique_lock<std::mutex> &l, TickType_t ms, P p) {
  if (p()) return true;
  if (!ms) return false;
  bool ok = true;
  if (ms == portMAX_DELAY) cv.wait(l, p);
  else ok = cv.wait_for(l, std::chrono::milliseconds(ms), p);
  return emu_woke(), ok;
}
inline void vTaskDelay(TickType_t t) { delay(t); }
inline TickType_t xTaskGetTickCount() { return millis(); }

typedef std::recursive_mutex portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED {}
#define portENTER_CRITICAL(m) (m)->lock()
#define portEXIT_CRITICAL(m) (m)->unlock()
#define portENTER_CRITICAL_ISR(m) (m)->lock()
#define portEXIT_CRITICAL_ISR(m) (m)->unlock()

struct EmuQueue {
  size_t most, size;
  std::mutex m;
  std::condition_variable cv;
  std::deque<std::vector<char>> d;
};
typedef EmuQueue *QueueHandle_t;
inline QueueHandle_t xQueueCreate(int most, size_t size) {
  EmuQueue *q = new EmuQueue;
  return q->most = most, q->size = size, q;
}
inline QueueHandle_t xQueueCreateWithCaps(int most, size_t size, int) { return xQueueCreate(most, size); }
inline int xQueueSend(QueueHandle_t q, const void *p, TickType_t t) {
  std::unique_lock<std::mutex> l(q->m);
  if (!emu_wait(q->cv, l, t, [&] { return q->d.size() < q->most; })) return pdFALSE;
  q->d.emplace_back((const char *)p, (const char *)p + q->size), q->cv.notify_all();
  return pdTRUE;
}
inline int xQueueOverwrite(QueueHandle_t q, const void *p) {
  std::lock_guard<std::mutex> l(q->m);
  q->d.clear(), q->d.emplace_back((const char *)p, (const char *)p + q->size), q->cv.notify_all();
  return pdTRUE;
}
inline int emu_take(QueueHandle_t q, void *p, TickType_t t, bool keep) {
  std::unique_lock<std::mutex> l(q->m);
  if (!emu_wait(q->cv, l, t, [&] { return !q->d.empty(); })) return pdFALSE;
  memcpy(p, q->d.front().data(), q->size);
  if (!keep) q->d.pop_front(), q->cv.notify_all();
  return pdTRUE;
}
inline int xQueueReceive(QueueHandle_t q, void *p, TickType_t t) { return emu_take(q, p, t, false); }
inline int xQueuePeek(QueueHandle_t q, void *p, TickType_t t) { return emu_take(q, p, t, true); }
inline int uxQueueSpacesAvailable(QueueHandle_t q) {
  std::lock_guard<std::mutex> l(q->m);
  return (int)(q->most - q->d.size());
}

struct EmuSem {
  std::mutex m;
  std::condition_variable cv;
  bool free;
  int depth = 0;
  std::thread::id who;
};
typedef EmuSem *SemaphoreHandle_t;
inline SemaphoreHandle_t emu_sem(bool free) {
  EmuSem *s = new EmuSem;
  return s->free = free, s;
}
inline SemaphoreHandle_t xSemaphoreCreateBinary() { return emu_sem(false); }
inline SemaphoreHandle_t xSemaphoreCreateMutex() { return emu_sem(true); }
inline SemaphoreHandle_t xSemaphoreCreateRecursiveMutex() { return emu_sem(true); }
inline int xSemaphoreTake(SemaphoreHandle_t s, TickType_t t) {
  std::unique_lock<std::mutex> l(s->m);
  if (!emu_wait(s->cv, l, t, [&] { return s->free; })) return pdFALSE;
  return s->free = false, pdTRUE;
}
inline int xSemaphoreGive(SemaphoreHandle_t s) {
  std::lock_guard<std::mutex> l(s->m);
  return s->free = true, s->cv.notify_one(), pdTRUE;
}
inline int xSemaphoreGiveFromISR(SemaphoreHandle_t s, BaseType_t *) { return xSemaphoreGive(s); }
inline int xSemaphoreTakeRecursive(SemaphoreHandle_t s, TickType_t t) {
  std::unique_lock<std::mutex> l(s->m);
  if (s->depth && s->who == std::this_thread::get_id()) return s->depth++, pdTRUE;
  if (!emu_wait(s->cv, l, t, [&] { return !s->depth; })) return pdFALSE;
  return s->depth = 1, s->who = std::this_thread::get_id(), pdTRUE;
}
inline int xSemaphoreGiveRecursive(SemaphoreHandle_t s) {
  std::lock_guard<std::mutex> l(s->m);
  if (!--s->depth) s->cv.notify_one();
  return pdTRUE;
}

enum { eSetBits };
inline int xTaskNotify(TaskHandle_t t, uint32_t bits, int) {
  if (!t) return pdFALSE;
  std::lock_guard<std::mutex> l(t->m);
  return t->bits |= bits, t->told = true, t->cv.notify_all(), pdTRUE;
}
inline int xTaskNotifyFromISR(TaskHandle_t t, uint32_t bits, int how, BaseType_t *) { return xTaskNotify(t, bits, how); }
inline int xTaskNotifyWait(uint32_t before, uint32_t after, uint32_t *out, TickType_t ms) {
  EmuTask *t = emu_me;
  std::unique_lock<std::mutex> l(t->m);
  if (!t->told) t->bits &= ~before;
  const bool ok = emu_wait(t->cv, l, ms, [&] { return t->told; });
  if (out) *out = t->bits;
  if (ok) t->bits &= ~after, t->told = false;
  return ok;
}
inline void xTaskNotifyGive(TaskHandle_t t) {
  if (!t) return;
  std::lock_guard<std::mutex> l(t->m);
  t->bits++, t->told = true, t->cv.notify_all();
}
inline uint32_t ulTaskNotifyTake(int clear, TickType_t ms) {
  EmuTask *t = emu_me;
  std::unique_lock<std::mutex> l(t->m);
  emu_wait(t->cv, l, ms, [&] { return t->bits != 0; });
  const uint32_t was = t->bits;
  if (was) t->bits = clear ? 0 : was - 1;
  t->told = false;
  return was;
}
struct EmuStart { void (*f)(void *); void *arg; EmuTask *t; };
inline void *emu_run(void *p) {
  EmuStart s = *(EmuStart *)p;
  delete (EmuStart *)p;
  emu_me = s.t, pthread_setname_np(s.t->name.c_str());
  return s.f(s.arg), nullptr;
}
inline int xTaskCreatePinnedToCore(void (*f)(void *), const char *name, int, void *arg, int, TaskHandle_t *h, int) {
  EmuTask *t = emu_task(name);
  if (h) *h = t;
  pthread_attr_t a;
  pthread_t id;
  pthread_attr_init(&a), pthread_attr_setstacksize(&a, 8 << 20), pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
  return pthread_create(&id, &a, emu_run, new EmuStart{f, arg, t}) == 0;
}
inline int xTaskCreatePinnedToCoreWithCaps(void (*f)(void *), const char *n, int s, void *arg, int p, TaskHandle_t *h, int c, int) {
  return xTaskCreatePinnedToCore(f, n, s, arg, p, h, c);
}
inline uint32_t uxTaskGetStackHighWaterMark(TaskHandle_t) { return 0; }

struct EmuSerial {
  int fd = -1, keep = -1;
  FILE *log = nullptr;
  std::mutex m;
  std::deque<uint8_t> in;
  std::string held;
  void setTxBufferSize(int) {}
  void setRxBufferSize(int) {}
  void setTxTimeoutMs(int) {}
  void begin(int) {
    char name[128];
    if (openpty(&fd, &keep, name, nullptr, nullptr)) return;
    termios a;
    tcgetattr(keep, &a), cfmakeraw(&a), tcsetattr(keep, TCSANOW, &a);
    fcntl(fd, F_SETFL, O_NONBLOCK);
    const std::string link = emu_file("serial");
    unlink(link.c_str()), (void)symlink(name, link.c_str());
    log = fopen(emu_file("log.txt").c_str(), "w");
  }
  operator bool() { return true; }
  void feed(const uint8_t *b, size_t n) {
    std::lock_guard<std::mutex> l(m);
    in.insert(in.end(), b, b + n);
  }
  int available() {
    std::lock_guard<std::mutex> l(m);
    uint8_t b[1024];
    if (fd >= 0)
      for (ssize_t n; (n = ::read(fd, b, sizeof b)) > 0;) in.insert(in.end(), b, b + n);
    return (int)in.size();
  }
  int read() {
    std::lock_guard<std::mutex> l(m);
    if (in.empty()) return -1;
    const int c = in.front();
    return in.pop_front(), c;
  }
  size_t write(const uint8_t *b, size_t n) {
    std::lock_guard<std::mutex> l(m);
    if (fd >= 0 && held.size() + n < (1 << 20)) {
      held.append((const char *)b, n);
      const ssize_t k = ::write(fd, held.data(), held.size());
      if (k > 0) held.erase(0, k);
      else if (held.size() > 65536) held.clear();
    }
    if (n && b[0] == '@') return n;
    fwrite(b, 1, n, stdout), fflush(stdout);
    if (log) fwrite(b, 1, n, log), fflush(log);
    return n;
  }
  void print(const char *s) { write((const uint8_t *)s, strlen(s)); }
  void println(const char *s = "") { print((std::string(s) + "\n").c_str()); }
  void printf(const char *f, ...) {
    char b[1024];
    va_list a;
    va_start(a, f), vsnprintf(b, sizeof b, f, a), va_end(a);
    print(b);
  }
};
inline EmuSerial Serial;

inline uint32_t esp_random() { return arc4random(); }
enum { OUTPUT, INPUT, INPUT_PULLUP, FALLING, RISING, CHANGE };
inline std::atomic<void (*)()> emu_isr[64];
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline void attachInterrupt(int pin, void (*f)(), int) { emu_isr[pin] = f; }
inline void detachInterrupt(int pin) { emu_isr[pin] = nullptr; }
inline void emu_raise(int pin) {
  if (void (*f)() = emu_isr[pin]) f();
}
int digitalRead(int pin);
inline std::atomic<uint32_t> emu_mhz{240};
inline bool setCpuFrequencyMhz(uint32_t mhz) { return emu_mhz = mhz, true; }
inline uint32_t getCpuFrequencyMhz() { return emu_mhz; }
inline void enableLoopWDT() {}

void emu_restart();
struct EmuEsp { void restart() { emu_restart(); for (;;) pause(); } };
inline EmuEsp ESP;
inline std::vector<void (*)()> emu_last;
inline void esp_register_shutdown_handler(void (*f)()) { emu_last.push_back(f); }

inline int64_t emu_off_us;
inline std::mutex emu_clock_m;
inline int64_t emu_mac_us() {
  timeval t;
  gettimeofday(&t, nullptr);
  return t.tv_sec * 1000000ll + t.tv_usec;
}
inline int emu_gettimeofday(timeval *t, void *) {
  std::lock_guard<std::mutex> l(emu_clock_m);
  const int64_t us = emu_mac_us() + emu_off_us;
  return t->tv_sec = us / 1000000, t->tv_usec = us % 1000000, 0;
}
inline int emu_settimeofday(const timeval *t, void *) {
  std::lock_guard<std::mutex> l(emu_clock_m);
  return emu_off_us = t->tv_sec * 1000000ll + t->tv_usec - emu_mac_us(), 0;
}
inline time_t emu_time(time_t *out) {
  timeval t;
  emu_gettimeofday(&t, nullptr);
  if (out) *out = t.tv_sec;
  return t.tv_sec;
}
inline std::string emu_path(const char *p) { return strncmp(p, "/sd/", 4) ? p : emu_state + p; }
inline FILE *emu_fopen(const char *p, const char *how) { return fopen(emu_path(p).c_str(), how); }
inline int emu_stat(const char *p, struct stat *s) { return stat(emu_path(p).c_str(), s); }
#define gettimeofday(a, b) emu_gettimeofday(a, b)
#define settimeofday(a, b) emu_settimeofday(a, b)
#define time(a) emu_time(a)
#define fopen(a, b) emu_fopen(a, b)
#define stat(a, b) emu_stat(a, b)
