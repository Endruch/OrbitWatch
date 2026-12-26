#pragma once
#include <Arduino.h>
#define EMU_PART (24u << 20)
struct EmuFs {
  static uint32_t held(const std::string &dir) {
    uint32_t n = 0;
    DIR *d = opendir(dir.c_str());
    if (!d) return 0;
    while (dirent *e = readdir(d)) {
      if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
      const std::string p = dir + "/" + e->d_name;
      struct stat s;
      if (stat(p.c_str(), &s)) continue;
      n += S_ISDIR(s.st_mode) ? 8192 + held(p) : ((uint32_t)s.st_size + 4095) / 4096 * 4096;
    }
    return closedir(d), n;
  }
  static void wipe(const std::string &dir) {
    DIR *d = opendir(dir.c_str());
    if (!d) return;
    while (dirent *e = readdir(d)) {
      if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
      const std::string p = dir + "/" + e->d_name;
      if (e->d_type == DT_DIR) wipe(p), rmdir(p.c_str());
      else unlink(p.c_str());
    }
    closedir(d);
  }
  bool begin(bool, const char *, int, const char *) { return mkdir(emu_file("fs").c_str(), 0755) == 0 || errno == EEXIST; }
  bool format() { return wipe(emu_file("fs")), true; }
  uint32_t totalBytes() { return EMU_PART; }
  uint32_t usedBytes() { return held(emu_file("fs")); }
};
inline EmuFs LittleFS;
