#include <Arduino.h>
#include <string>
#include <driver/spi_master.h>
uint32_t T = 100000;
bool quiet = true;
Ser Serial;
void delay(int m) { T += m; }
#include "../OrbitWatch/src/board/i2c.h"
struct Step { int ms, fingers, force, gesture, x, y; };
static std::vector<Step> play;
static size_t at;
struct Over {};
static int step_wait(uint32_t *why) {
  if (at == play.size()) throw Over();
  const Step &s = play[at++];
  T += s.ms, i2c_regs[1] = s.gesture, i2c_regs[2] = s.fingers, i2c_regs[0x80] = s.force;
  i2c_regs[3] = 0x80 | s.x >> 8, i2c_regs[4] = s.x, i2c_regs[5] = s.y >> 8, i2c_regs[6] = s.y;
  return *why = BUS_TOUCH, 1;
}
#define xTaskNotifyWait(a, b, why, ms) step_wait(why)
#include "../OrbitWatch/src/board/touch.h"

static int checks, fails;
#define CK(c) do { checks++; if (!(c)) fails++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)
static std::string run(std::vector<Step> s) {
  play = {{1000, 0, 10, 0, 0, 0}}, at = 0, tp_q->d.clear(), tp_now = {};
  play.insert(play.end(), s.begin(), s.end()), play.push_back({25, 0, 10, 0, 0, 0});
  try { bus_loop(nullptr); } catch (Over) {}
  std::string r;
  for (TouchEv e; touch_get(e);) r += " tpDU"[e.type];
  return r;
}
static std::vector<Step> still(int n, int force, int fingers = 1, int gesture = 0) { return std::vector<Step>(n, {25, fingers, force, gesture, 200, 250}); }

int main() {
  i2c_begin(), tp_q = xQueueCreate(TP_EVENTS, sizeof(TouchEv));
  CK(run(still(4, 0x10)) == "DUt");
  CK(run(still(40, 0x12)) == "DU" && tp_now.force == 0x12 && tp_now.points == 1);
  CK(run(still(40, 0x1C)) == "DpU");
  CK(run(still(4, 0x22)) == "DpU");
  CK(run(still(40, 0x15)) == "DU" && tp_now.force > FINGER_FORCE);
  CK(run(still(40, 0x12, 2)) == "DU" && tp_now.points == 2);
  auto s = still(10, 0x10);
  s[5].force = 0x1C;
  CK(run(s) == "DU" || run(s) == "DUt");
  s = still(6, 0x10), s.push_back({25, 0, 0x10, 1, 200, 250}), s.push_back({25, 1, 0x10, 0, 10, 10});
  CK(run(s) == "DpU");
  s = still(6, 0x10);
  for (Step &k : s) k.gesture = 1;
  CK(run(s) == "p");
  s = still(4, 0x20), s.push_back({30, 0, 10, 0, 0, 0});
  for (Step k : still(4, 0x10)) s.push_back(k);
  CK(run(s) == "DpU");
  s = still(4, 0x20), s.push_back({30, 0, 10, 0, 0, 0}), s.push_back({500, 0, 10, 0, 0, 0});
  for (Step k : still(4, 0x10)) s.push_back(k);
  CK(run(s) == "DpUDUt");
  printf("touch: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
