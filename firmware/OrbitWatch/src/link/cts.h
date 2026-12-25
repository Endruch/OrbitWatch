#pragma once
#include <host/ble_gatt.h>
#include "link.h"

static int cts_got(uint16_t, const ble_gatt_error *e, ble_gatt_attr *a, void *) {
  uint8_t b[9];
  if (e->status == BLE_HS_EDONE) return 0;
  if (e->status || !a) return Serial.printf("clock: the phone has no time service (%d)\n", e->status), 0;
  if (OS_MBUF_PKTLEN(a->om) < sizeof b || os_mbuf_copydata(a->om, 0, sizeof b, b)) return 0;
  tm t = {};
  t.tm_year = (b[0] | b[1] << 8) - 1900, t.tm_mon = b[2] - 1, t.tm_mday = b[3];
  t.tm_hour = b[4], t.tm_min = b[5], t.tm_sec = b[6];
  if (b[2] < 1 || b[2] > 12 || b[3] < 1 || b[3] > 31 || b[4] > 23 || b[5] > 59 || b[6] > 59) return 0;
  const time_t s = mktime(&t);
  if (s > 0 && s < TIME_TO) time_take(s, b[8] * 1000 / 256, "the phone's time service");
  return 0;
}
static void cts_ask() {
  static const ble_uuid16_t TIME = BLE_UUID16_INIT(0x2A2B);
  const int rc = ble_gattc_read_by_uuid(conn_handle, 1, 0xFFFF, &TIME.u, cts_got, nullptr);
  if (rc) Serial.printf("clock: the phone's time not asked for (%d)\n", rc);
}
