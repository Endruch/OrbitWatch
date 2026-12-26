#pragma once
#include <Arduino.h>
class Preferences {
  std::map<std::string, std::string> kept;
  std::mutex m;
  std::string file;
  void save() {
    const std::string fresh = file + ".new";
    FILE *f = fopen(fresh.c_str(), "w");
    if (!f) return;
    for (auto &[k, v] : kept) {
      fprintf(f, "%s ", k.c_str());
      for (uint8_t c : v) fprintf(f, "%02x", c);
      fputc('\n', f);
    }
    if (fclose(f) == 0) rename(fresh.c_str(), file.c_str());
  }
 public:
  bool begin(const char *space, bool) {
    std::lock_guard<std::mutex> l(m);
    file = emu_file("nvs-") + space + ".txt";
    FILE *f = fopen(file.c_str(), "r");
    if (!f) return true;
    char *line = nullptr;
    size_t cap = 0;
    while (getline(&line, &cap, f) > 0) {
      char *v = strchr(line, ' ');
      if (!v) continue;
      *v++ = 0;
      std::string b;
      for (unsigned c; sscanf(v, "%2x", &c) == 1; v += 2) b.push_back((char)c);
      kept[line] = b;
    }
    return free(line), fclose(f), true;
  }
  size_t getBytes(const char *k, void *p, size_t n) {
    std::lock_guard<std::mutex> l(m);
    auto i = kept.find(k);
    if (i == kept.end() || i->second.size() > n) return 0;
    return memcpy(p, i->second.data(), i->second.size()), i->second.size();
  }
  size_t putBytes(const char *k, const void *p, size_t n) {
    std::lock_guard<std::mutex> l(m);
    const std::string v((const char *)p, n);
    auto i = kept.find(k);
    if (i != kept.end() && i->second == v) return n;
    return kept[k] = v, save(), n;
  }
  bool remove(const char *k) {
    std::lock_guard<std::mutex> l(m);
    return kept.erase(k) && (save(), true);
  }
  uint8_t getUChar(const char *k, uint8_t d = 0) { return getBytes(k, &d, 1), d; }
  bool getBool(const char *k, bool d = false) { return getUChar(k, d) != 0; }
  uint32_t getUInt(const char *k, uint32_t d = 0) { return getBytes(k, &d, 4), d; }
  size_t putUChar(const char *k, uint8_t v) { return putBytes(k, &v, 1); }
  size_t putBool(const char *k, bool v) { return putUChar(k, v); }
  size_t putUInt(const char *k, uint32_t v) { return putBytes(k, &v, 4); }
};
