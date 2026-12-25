// How deep a script can take the C stack of the lua task: scripts nested as far as they are let, on a painted stack.
// (arm64, 8-byte pointers: the watch's frames are smaller. LUA_STACK in faces.h is to be well over this)
#include "host.h"
#include <pthread.h>
uint32_t T = 1000; bool quiet = true; Ser Serial;
#define STACK (1 << 20)
static std::string src;
static void *go(void *) {
  std::string j = "{\"id\": \"x\", \"name\": \"x\", \"version\": 1, \"type\": \"face\", \"engine\": 1}";
  Bytes b{'O', 'W', 'P', '1', 2, 0};
  auto p32 = [&](uint32_t v) { for (int i = 0; i < 4; i++) b.push_back(v >> 8 * i); };
  auto name = [&](std::string n, size_t k) { b.push_back(n.size()), b.insert(b.end(), n.begin(), n.end()), p32(k); };
  name("manifest.json", j.size()), name("main.lua", src.size());
  for (auto &x : {j, src}) { while (b.size() & 3) b.push_back(0); b.insert(b.end(), x.begin(), x.end()); }
  uint8_t *p = (uint8_t *)psram(b.size()); memcpy(p, b.data(), b.size());
  char err[80] = "ran"; face_try(p, b.size(), "x", err, 80);
  printf("  %-50.50s ", err);
  return nullptr;
}
int main() {
  FaceState s = {2026}; faces_begin(s);
  size_t most = 0;
  auto rep = [](const char *x, int n) { std::string r; while (n--) r += x; return r; };
  for (std::string l : {std::string("function draw() end"), rep("(", 3000), "x = " + rep("{", 3000), "x = " + rep("function() return ", 3000), rep("do ", 3000), "x = " + rep("- ", 3000) + "1",
                        rep("a[b(", 3000), rep("for i=f(function() ", 3000), rep("if a then local x = {function() ", 3000), "x = " + rep("1 .. ", 3000) + "1",
                        std::string("function draw() local function f(n) if n == 0 then return true end table.sort({2, 1}, function() return f(n - 1) end) end f(500) end"),
                        std::string("function draw() local function f(n) table.sort({2, 1}, function() text('small', string.format('%5.3f', n), 1, 1, 1) return f(n + 1) end) end f(1) end")}) {
    void *m = aligned_alloc(16384, STACK); memset(m, 0xA5, STACK);
    pthread_attr_t a; pthread_t t; pthread_attr_init(&a), pthread_attr_setstack(&a, m, STACK);
    src = l; pthread_create(&t, &a, go, nullptr), pthread_join(t, nullptr);
    size_t i = 0; while (((uint8_t *)m)[i] == 0xA5) i++;
    printf("%6zu bytes\n", STACK - i), most = std::max(most, STACK - i), free(m);
  }
  printf("the deepest %zu of %d\n", most, LUA_STACK); return most * 4 / 3 > LUA_STACK;
}
