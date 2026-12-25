#pragma once
#define ORBIT_HOST
#include <Arduino.h>
#include <esp_timer.h>
bool M; int edges, restarts; static int on_ms, run_ms, worst_ms; SimT *simt; bool timer_dead; void (*on_restart)();
void delay(int m) {
  while (m-- > 0) {
    T++;
    if (M) on_ms++, worst_ms = max(worst_ms, ++run_ms);
    else run_ms = 0;
    if (simt && simt->at >= 0 && esp_timer_get_time() >= simt->at) simt->at = -1, simt->cb(0);
  }
}
#include <string>
#include <vector>
#include <fstream>
#include <iterator>
typedef std::vector<uint8_t> Bytes;
static uint32_t room_free = 20 << 20;
#include "src/faces/faces.h"
static void store_room(uint32_t &t, uint32_t &f) { t = 23 << 20, f = room_free; }
static bool store_format() { return store_needs_format = false, store_start(""), true; }
static std::vector<Bytes> sent;
static bool air_up = true, air_takes = true;
static bool link_up(uint8_t ch) { return ch == CH_USB || (ch == CH_BLE && air_up); }
static bool link_send(uint8_t ch, const uint8_t *b, size_t n) {
  if (!link_up(ch) || !air_takes) return false;
  return sent.emplace_back(b, b + n), true;
}
static Bytes load(const std::string &f) {
  std::ifstream i(f, std::ios::binary);
  return Bytes(std::istreambuf_iterator<char>(i), {});
}
static void host_dir() {
  snprintf(store_dir, sizeof store_dir, "%s/orbit.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
  if (!mkdtemp(store_dir)) abort();
}
static void host_wipe() { system(("rm -rf '" + std::string(store_dir) + "'").c_str()); }
