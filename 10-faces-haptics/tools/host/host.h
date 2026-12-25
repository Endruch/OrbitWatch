// The Mac in place of the watch: the storage is a folder, faces.h without its tasks
#pragma once
#define ORBIT_HOST
#include <Arduino.h>
#include <esp_timer.h>
// The motor's pin and its timer: the time goes by delay() only, a millisecond at a time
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
#include "faces.h"
static void store_room(uint32_t &t, uint32_t &f) { t = 23 << 20, f = room_free; }
static bool store_format() { return store_needs_format = false, store_start(""), true; }
static Bytes load(const std::string &f) {
  std::ifstream i(f, std::ios::binary);
  return Bytes(std::istreambuf_iterator<char>(i), {});
}
static void host_dir() {  // an empty storage
  snprintf(store_dir, sizeof store_dir, "%s/orbit.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
  if (!mkdtemp(store_dir)) abort();
}
static void host_wipe() { system(("rm -rf '" + std::string(store_dir) + "'").c_str()); }
