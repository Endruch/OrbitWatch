#include <Arduino.h>
#include <string>
#include <driver/spi_master.h>
uint32_t T = 100000;
bool quiet = true;
Ser Serial;
void delay(int m) { T += m; }
#include "../OrbitWatch/src/board/drain.h"

static int checks, fails;
#define CK(c) do { checks++; if (!(c)) fails++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)
static void run(int s, int pct, bool usb, bool lit = false, bool link = true) {
  for (int i = 0; i < s * 10; i++) T += 100, drain_poll(pct, usb, 4000 - (100 - pct) * 5, lit, link);
}

int main() {
  Preferences p;
  drain_load(p);
  CK(!drained.from);
  run(10, 90, true), run(60, 90, false), run(120, 89, false);
  CK(!drain_unsaved && !drained.from);
  run(120, 88, false, true), run(120, 87, false, false, false);
  CK(drain_unsaved && drained.from == 89 && drained.to == 87);
  CK((drained.at[87].s4 - drained.at[89].s4) * 4 == 240);
  CK((drained.at[87].lit4 - drained.at[89].lit4) * 4 == 120);
  CK(drained.at[87].mv == 3935);
  run(60, 88, false), run(60, 86, false);
  CK(drained.to == 86 && !drained.at[90].mv);
  drain_save(p);
  CK(!drain_unsaved);
  drained = {}, drain_load(p);
  CK(drained.from == 89 && drained.to == 86);
  run(5, 86, true), run(60, 86, false), run(60, 85, false), run(5, -1, false);
  CK(drained.from == 89 && drained.to == 86);
  run(60, 84, false);
  CK(drained.from == 85 && drained.to == 84 && !drained.at[89].mv);
  p.putBytes("drain", "x", 1), drain_load(p);
  CK(!drained.from);
  printf("drain: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
