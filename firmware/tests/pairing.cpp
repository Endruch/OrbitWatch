#include <Arduino.h>
#include <driver/spi_master.h>
#include "../OrbitWatch/src/link/bt.h"
#include "../OrbitWatch/src/board/power.h"
uint32_t T = 100000;
bool quiet = true;
Ser Serial;
void delay(int m) { T += m; }
static bool in_time;
static void link_service() { in_time = !air.started; }
static int forgotten;
static void phone_forgotten() { forgotten++; }

static int checks, fails;
#define CK(c) do { checks++; if (!(c)) fails++, printf("FAIL line %d: %s (state %d, adv %d)\n", __LINE__, #c, (int)st, air.adv); } while (0)
static ble_gap_conn_desc d{1, {}, {}};
static void up() { d.sec_state = {}, air.adv = false, air.link = true, server->cb->onConnect(server, &d); }
static void down() { air.link = false, server->cb->onDisconnect(server, &d); }
static void auth(bool ok) { d.sec_state = {ok, ok, ok}, air.bonds += ok, BLEDevice::sec->onAuthenticationComplete(&d); }
static void run(int ms) { while (ms > 0) bt_poll(), bt_battery(bat_pct, bat_charging), delay(10), ms -= 10; }
static void fresh() { if (air.link) down(); st = UNPAIRED, bt_pair(), changed = true, run(20); CK(st == PAIRING && air.adv); }

int main() {
  set.bt = true;
  i2c_begin(), bt_begin(), bt_settle();
  CK(in_time);
  CK(!forgotten);
  fresh();
  CK(forgotten == 1);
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

  d.sec_state = {}, air.adv = false, air.link = true, auth(true), run(20);
  int drops = air.drops, asked = air.asked;
  server->cb->onConnect(server, &d), run(20);
  CK(st == CONNECTED && air.asked == asked);
  run(60000);
  CK(st == CONNECTED && air.drops == drops);
  down(), run(20);
  CK(st == WAITING && air.adv);
  up(), run(20);
  CK(st == CONNECTING && air.asked == asked + 1);
  run(15500);
  CK(air.drops == drops + 1);
  down(), run(20);

  fresh();
  drops = air.drops;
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

  CK(air.levels == 0);
  auto chip = [](int s0, int s1, int pct) { i2c_regs[0] = s0, i2c_regs[1] = s1, i2c_regs[0xA4] = pct, power_read(); };
  chip(0x20, 0, 0);
  CK(bat_pct == -1 && bat_usb);
  chip(0x28, 0, 0);
  CK(bat_pct == 0);
  chip(0x28, 0, 101);
  CK(bat_pct == -1);
  chip(0x28, 0x20, 55);
  CK(bat_pct == 55 && bat_charging);
  run(100);
  CK(air.level == 55 && air.levels == 1);
  fresh();
  up(), run(20), auth(true), run(100);
  CK(st == CONNECTED && air.level == 55 && air.levels == 2);
  run(120000);
  CK(air.levels == 2);
  chip(0x28, 0x20, 56), run(20);
  CK(air.level == 56 && air.levels == 3);
  chip(0x28, 0x20, 57), run(30000);
  CK(air.levels == 3);
  chip(0x28, 0x20, 58), run(30100);
  CK(air.level == 58 && air.levels == 4);
  run(61000), chip(0x08, 0, 58), run(20);
  CK(!bat_charging && air.levels == 5);
  run(61000), chip(0x20, 0, 0), run(200);
  CK(air.level == 58 && air.levels == 5);
  chip(0x08, 0, 40), run(20);
  CK(air.level == 40 && air.levels == 6);
  down(), run(100), up(), run(20), auth(true), run(20);
  CK(air.level == 40 && air.levels == 7);
  down(), run(20), chip(0x08, 0, 39), run(20);
  CK(air.level == 39 && air.levels == 8);
  auto poll = [](int s0, int s1) { i2c_regs[0] = s0, i2c_regs[1] = s1, delay(200), power_poll(); };
  poll(0x08, 0), poll(0x08, 0);
  CK(!bat_usb);
  poll(0x28, 0);
  CK(!bat_usb);
  poll(0x28, 0);
  CK(bat_usb && !bat_charging);
  poll(0x28, 0x20);
  CK(bat_usb && bat_charging);
  poll(0x08, 0x40), poll(0x28, 0x20);
  CK(bat_usb && bat_charging);
  poll(0x08, 0x40), poll(0x08, 0x40);
  CK(!bat_usb && !bat_charging);
  i2c_regs[0xA4] = 61, poll(0x08, 0x40);
  CK(bat_pct != 61);
  delay(30000), poll(0x08, 0x40);
  CK(bat_pct == 61);
  i2c_regs[0xA4] = 100, poll(0x28, 0x20), poll(0x28, 0x20);
  CK(bat_usb && bat_charging && bat_pct == 100);
  for (int k = 0; k < 6; k++) {
    poll(0x28, k & 1 ? 0x20 : 0x04);
    CK(bat_charging);
  }
  i2c_regs[0xA4] = 95, delay(30000), poll(0x28, 0x04);
  CK(bat_pct == 95 && bat_charging);
  poll(0x08, 0x40), poll(0x08, 0x40);
  CK(!bat_usb && !bat_charging);
  i2c_regs[0xA4] = 60, poll(0x28, 0x04), poll(0x28, 0x04);
  CK(bat_usb && !bat_charging);
  if (air.link) down();
  air.bonds = 1, pair_window = false, set.bt = true, bt_near(), changed = true, st = WAITING, run(100);
  CK(air.adv && !alone_rare && adv->lo == 240);
  run(301000);
  CK(air.adv && alone_rare && adv->lo == 1636);
  bt_near(), run(20);
  CK(air.adv && !alone_rare && adv->lo == 240);
  printf("pairing and battery: %d checks, %d failed\n", checks, fails);
  return fails != 0;
}
