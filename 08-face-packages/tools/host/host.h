// The Mac in place of the watch: the storage is a folder, faces.h without its tasks
#pragma once
#define ORBIT_HOST
#include <Arduino.h>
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
