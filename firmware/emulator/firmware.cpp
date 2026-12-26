#include <Arduino.h>
#include <crt_externs.h>
#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
#include "OrbitWatch.ino"
#include "chips.h"
#include "radio.h"
#include "emu.h"

static std::vector<char *> emu_args;
static std::string emu_helper;
static EmuTask *emu_loop;

static uint8_t *rtc_part(unsigned long &n) { return getsectiondata(&_mh_execute_header, "__DATA", "rtc", &n); }
static void rtc_keep(int why) {
  unsigned long n = 0;
  const uint8_t *p = rtc_part(n);
  const int f = open(emu_file("rtc.bin").c_str(), O_CREAT | O_TRUNC | O_WRONLY, 0644);
  if (f < 0) return;
  write(f, &why, sizeof why), write(f, p, n), close(f);
}
static void rtc_back() {
  unsigned long n = 0;
  uint8_t *p = rtc_part(n);
  const int f = open(emu_file("rtc.bin").c_str(), O_RDONLY);
  if (f < 0) return;
  int why = 0;
  std::vector<uint8_t> b(n + 1);
  if (read(f, &why, sizeof why) == sizeof why && read(f, b.data(), n + 1) == (ssize_t)n) memcpy(p, b.data(), n), emu_reset = (esp_reset_reason_t)why;
  close(f), unlink(emu_file("rtc.bin").c_str());
}
static void crashed(int sig) {
  void *at[64];
  const int n = backtrace(at, 64);
  dprintf(2, "emulator: the firmware crashed, signal %d\n", sig);
  backtrace_symbols_fd(at, n, 2);
  const int f = open(emu_file("crash.txt").c_str(), O_CREAT | O_TRUNC | O_WRONLY, 0644);
  if (f >= 0) backtrace_symbols_fd(at, n, f), close(f);
  rtc_keep(ESP_RST_PANIC), radio_end(), _exit(70);
}

static void duty() {
  struct Was { uint32_t wakes; uint64_t us; };
  static std::map<EmuTask *, Was> was;
  static uint32_t bands, sent, got;
  std::string s;
  char b[96];
  {
    std::lock_guard<std::mutex> l(emu_tasks_m);
    for (EmuTask *t : emu_tasks) {
      Was &w = was[t];
      snprintf(b, sizeof b, "%s%s %.1f", s.empty() ? "" : ", ", t->name.c_str(), (t->wakes - w.wakes) / 10.0);
      s += b, w = {t->wakes, t->cpu_us};
    }
  }
  const Panel::Seen p = panel.seen();
  Serial.printf("emulator: wakes a second: %s; CPU %u MHz; panel %s, level %d, picture %.1f %%, %.1f bands a second; radio %.1f out, %.1f in a second\n",
                s.c_str(), (unsigned)emu_mhz, p.on ? "on" : "off", p.level, p.white * 100, (p.bands - bands) / 10.0,
                (emu_air.sent - sent) / 10.0, (emu_air.got - got) / 10.0);
  bands = p.bands, sent = emu_air.sent, got = emu_air.got;
}

static void loop_task(void *) {
  setup();
  for (;;) loop();
}

void emu_start(const char *state, const char *radio) {
  emu_state = state, emu_helper = radio;
  mkdir(state, 0755);
  snprintf(store_dir, sizeof store_dir, "%s/fs", state);
  for (int s : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGTRAP}) signal(s, crashed);
  signal(SIGPIPE, SIG_IGN);
  rtc_back(), chips_begin();
  radio_helper = emu_helper;
  xTaskCreatePinnedToCore(loop_task, "loop", 0, nullptr, 1, &emu_loop, 1);
  std::thread([] {
    for (;;) std::this_thread::sleep_for(std::chrono::seconds(10)), duty();
  }).detach();
}
void emu_quit() { radio_end(), chips_save(), _exit(0); }
void emu_restart() {
  for (auto f : emu_last) f();
  rtc_keep(ESP_RST_SW), radio_end(), chips_save();
  char **a = *_NSGetArgv();
  for (int i = getdtablesize() - 1; i > 2; i--) fcntl(i, F_SETFD, FD_CLOEXEC);
  execv(a[0], a), _exit(71);
}
bool emu_picture(uint16_t *to, EmuLook &look, uint32_t &seen) {
  look.motor = motor_on, look.usb = pmu.usb, look.percent = pmu.percent;
  look.radio = emu_air.adv || emu_air.link, look.linked = emu_air.link;
  return panel.copy(to, look.lit, look.light, seen);
}
void emu_finger(bool down, int x, int y) { touch.finger(down, x, y); }
void emu_palm() { std::thread([] { touch.palm(); }).detach(); }
void emu_usb(bool in) { pmu.usb = in, chips_save(); }
void emu_battery(int percent) { pmu.percent = constrain(percent, 0, 100), chips_save(); }
bool emu_shot(const char *file) {
  static uint16_t p[EMU_W * EMU_H];
  EmuLook k;
  uint32_t seen = ~0u;
  panel.copy(p, k.lit, k.light, seen);
  FILE *f = fopen(file, "wb");
  if (!f) return false;
  fprintf(f, "P6 %d %d 255\n", EMU_W, EMU_H);
  for (uint16_t v : p) {
    v = k.lit ? v >> 8 | v << 8 : 0;
    const uint8_t c[3] = {(uint8_t)((v >> 11) * 255 / 31), (uint8_t)((v >> 5 & 63) * 255 / 63), (uint8_t)((v & 31) * 255 / 31)};
    fwrite(c, 1, 3, f);
  }
  return fclose(f) == 0;
}
void emu_order(const char *s) {
  int a, b, x, y, ms;
  char f[300];
  auto rest = [](int t) { std::this_thread::sleep_for(std::chrono::milliseconds(t)); };
  if (sscanf(s, "tap %d %d", &a, &b) == 2) touch.finger(true, a, b), rest(70), touch.finger(false, a, b);
  else if (sscanf(s, "drag %d %d %d %d %d", &a, &b, &x, &y, &ms) == 5) {
    const int n = max(ms / 10, 1);
    for (int i = 0; i <= n; i++) touch.finger(true, a + (x - a) * i / n, b + (y - b) * i / n), rest(10);
    touch.finger(false, x, y);
  } else if (!strcmp(s, "palm")) touch.palm();
  else if (sscanf(s, "usb %d", &a) == 1) emu_usb(a);
  else if (sscanf(s, "battery %d", &a) == 1) emu_battery(a);
  else if (sscanf(s, "wait %d", &a) == 1) rest(a);
  else if (sscanf(s, "shot %299s", f) == 1) {
    const bool ok = emu_shot(f);
    Serial.printf("emulator: shot %s %s: view %d, screen %d, side %d, notes %d, faces %d, link %d\n", f, ok ? "saved" : "FAILED", (int)view, (int)screen, (int)side, (int)notes_n, faces_n, (int)st);
  } else if (!strcmp(s, "restart")) emu_restart();
  else if (!strcmp(s, "quit")) emu_quit();
  else Serial.feed((const uint8_t *)s, strlen(s));
}
