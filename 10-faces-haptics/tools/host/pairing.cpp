#include <Arduino.h>
#include "../../OrbitWatch/bt.h"
uint32_t T = 100000;
bool quiet = true;
Ser Serial;
void delay(int m) { T += m; }
static bool in_time;
static void link_service() { in_time = !air.started; }

static int checks, fails;
#define CK(c) do { checks++; if (!(c)) fails++, printf("FAIL line %d: %s (state %d, adv %d)\n", __LINE__, #c, (int)st, air.adv); } while (0)
static ble_gap_conn_desc d{1, {}, {}};
static void up() { air.adv = false, air.link = true, server->cb->onConnect(server, &d); }
static void down() { air.link = false, server->cb->onDisconnect(server, &d); }
static void auth(bool ok) { d.sec_state = {ok, ok, ok}, air.bonds += ok, BLEDevice::sec->onAuthenticationComplete(&d); }
static void run(int ms) { while (ms > 0) bt_poll(), delay(10), ms -= 10; }
static void fresh() { if (air.link) down(); st = UNPAIRED, bt_pair(), changed = true, run(20); CK(st == PAIRING && air.adv); }

int main() {
  set.bt = true;
  bt_begin(), bt_settle();
  CK(in_time);
  fresh();
  for (int k = 0; k < 5; k++) {
    up(), run(20), auth(false), run(20), down(), run(50);
    CK(st == PAIRING && pair_window && air.adv);
  }
  up(), auth(false), down(), run(20);
  CK(st == PAIRING && air.adv);
  up(), run(20), auth(true), run(20);
  CK(st == CONNECTED && !pair_window);
  down(), run(20);
  CK(st == WAITING && air.adv);
  up(), run(20), auth(false), down(), run(20);
  CK(st == FAILED);
  run(3100);
  CK(st == WAITING && air.adv);

  fresh();
  int drops = air.drops;
  up(), run(14000);
  CK(air.drops == drops);
  run(1500);
  CK(air.drops == drops + 1);
  down(), run(20);
  CK(st == PAIRING && air.adv);
  run(103000);
  CK(st == PAIRING && air.adv);
  run(2000);
  CK(st == UNPAIRED && !air.adv && !pair_window);

  up(), run(20);
  CK(!BLEDevice::sec->onConfirmPIN(123456));
  down(), run(3100);

  fresh();
  up(), run(20);
  CK(!BLEDevice::sec->onConfirmPIN(123456));
  auth(false), down(), run(20);
  CK(st == FAILED && !pair_window);
  run(3100);
  CK(st == UNPAIRED && !air.adv);
  printf("pairing: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
