#pragma once
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>
#include <host/ble_store.h>
#include <host/ble_hs.h>
#ifndef ORBIT_HOST
#include <esp_bt.h>
#endif
#include "../settings.h"

#define NAME "OrbitWatch"
#define PAIR_S 120
#define CONFIRM_S 30
#define BATTERY_S 60
#define STRANGER_S 15
#define RARE_AFTER_S 300

enum State { UNPAIRED, PAIRING, CONFIRM, CONNECTING, CONNECTED, WAITING, FAILED, BT_OFF };
static volatile State st = UNPAIRED;
static volatile uint32_t code;
static volatile int answer = -1;
static volatile bool connected, secured;
static volatile bool changed;
static volatile bool pair_window;
static volatile uint16_t conn_handle = 0xFFFF;
static volatile uint32_t fail_until;
static uint32_t connected_at, pair_until;
static char peer[24] = "";

static BLEServer *server;
static BLEHIDDevice *hid;
static BLECharacteristic *media_in;
static BLEAdvertising *adv;

#ifndef ORBIT_HOST
extern "C" esp_err_t __real_esp_bt_controller_init(esp_bt_controller_config_t *cfg);
extern "C" esp_err_t __wrap_esp_bt_controller_init(esp_bt_controller_config_t *cfg) {
  cfg->sleep_mode = ESP_BT_SLEEP_MODE_1, cfg->sleep_clock = ESP_BT_SLEEP_CLOCK_MAIN_XTAL;
  const esp_err_t e = __real_esp_bt_controller_init(cfg);
  Serial.printf("bt: the radio's sleep %s\n", e == ESP_OK ? "on" : esp_err_to_name(e));
  return e;
}
#endif

static int bonds() {
  int n = 0;
  ble_store_util_count(BLE_STORE_OBJ_TYPE_PEER_SEC, &n);
  return n;
}

enum { ADV_OFF, ADV_RARE, ADV_SLOW, ADV_FAST };
static uint32_t alone_ms;
static bool alone_rare;
static void advertise(int how) {
  static int now = ADV_OFF;
  if (how == now && (how == ADV_OFF || ble_gap_adv_active())) return;
  if (now != ADV_OFF) adv->stop();
  if (how == ADV_FAST) adv->setMinInterval(32), adv->setMaxInterval(48);
  if (how == ADV_SLOW) adv->setMinInterval(240), adv->setMaxInterval(320);
  if (how == ADV_RARE) adv->setMinInterval(1636), adv->setMaxInterval(1700);
  if (how != ADV_OFF) adv->start();
  now = how;
}
static void bt_settle() {
  if (!set.bt) st = BT_OFF;
  else if (st == FAILED && (int32_t)(millis() - fail_until) < 0) {}
  else if (connected && secured) st = CONNECTED;
  else if (st == CONFIRM && connected) {}
  else if (pair_window) st = PAIRING;
  else if (connected) st = CONNECTING;
  else st = bonds() ? WAITING : UNPAIRED;
  advertise(!set.bt || connected ? ADV_OFF : pair_window ? ADV_FAST : !bonds() ? ADV_OFF : alone_rare ? ADV_RARE : ADV_SLOW);
}
static void bt_drop() {
  if (connected && conn_handle != 0xFFFF) server->disconnect(conn_handle);
}

static bool link_safe(const ble_gap_conn_desc *d) { return d->sec_state.encrypted && d->sec_state.authenticated; }

class Link : public BLEServerCallbacks {
  void onConnect(BLEServer *, ble_gap_conn_desc *d) override {
    connected = true, secured = link_safe(d), conn_handle = d->conn_handle, connected_at = millis();
    snprintf(peer, sizeof peer, "%02X:%02X:%02X:%02X:%02X:%02X", d->peer_id_addr.val[5], d->peer_id_addr.val[4],
             d->peer_id_addr.val[3], d->peer_id_addr.val[2], d->peer_id_addr.val[1], d->peer_id_addr.val[0]);
    Serial.printf("bt: connected %s%s\n", peer, secured ? ", secured already" : "");
    if (!pair_window && !secured) BLESecurity::startSecurity(d->conn_handle);
    changed = true;
  }
  void onDisconnect(BLEServer *, ble_gap_conn_desc *) override {
    Serial.println("bt: disconnected");
    connected = secured = false, conn_handle = 0xFFFF, alone_ms = millis();
    if (st == CONFIRM) st = PAIRING;
    changed = true;
  }
  void onConnParamsUpdate(uint16_t, uint16_t interval, uint16_t latency, uint16_t timeout, uint8_t) override {
    Serial.printf("bt: link every %.2f ms, may skip %u, lost after %u ms\n", interval * 1.25f, latency, timeout * 10);
  }
};
class Security : public BLESecurityCallbacks {
  uint32_t onPassKeyRequest() override { return 0; }
  void onPassKeyNotify(uint32_t) override {}
  bool onSecurityRequest() override { return true; }
  bool onConfirmPIN(uint32_t pin) override {
    if (!pair_window) {
      Serial.println("bt: a pairing request outside the window — rejected");
      return false;
    }
    code = pin, answer = -1, st = CONFIRM;
    Serial.printf("bt: confirm %06lu?\n", (unsigned long)pin);
    const uint32_t t0 = millis();
    while (answer < 0 && millis() - t0 < CONFIRM_S * 1000u) delay(20);
    const bool yes = answer == 1;
    Serial.printf("bt: %s\n", yes ? "confirmed" : "rejected");
    if (!yes) pair_window = false, st = FAILED, fail_until = millis() + 3000;
    changed = true;
    return yes;
  }
  void onAuthenticationComplete(ble_gap_conn_desc *d) override {
    secured = link_safe(d);
    Serial.printf("bt: security %s (bonded %d, %d bonds)\n", secured ? "on" : "FAILED", d->sec_state.bonded, bonds());
    if (!secured && !pair_window) st = FAILED, fail_until = millis() + 3000;
    if (!secured) server->disconnect(d->conn_handle);
    else pair_window = false;
    changed = true;
  }
};

static void link_service();
static void phone_forgotten();

static void bt_begin() {
  BLEDevice::init(NAME);
  BLEDevice::setSecurityCallbacks(new Security());
  BLESecurity::setAuthenticationMode(true, true, true);
  BLESecurity::setCapability(ESP_IO_CAP_IO);
  BLESecurity::setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  BLESecurity::setRespEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  server = BLEDevice::createServer();
  server->setCallbacks(new Link());
  server->advertiseOnDisconnect(false);
  hid = new BLEHIDDevice(server);
  media_in = hid->inputReport(1);
  hid->manufacturer()->setValue(NAME);
  hid->pnp(0x02, 0xE502, 0xA111, 0x0210);
  hid->hidInfo(0x00, 0x01);
  static const uint8_t MAP[] = {
      0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x01, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08,
      0x09, 0xCD,
      0x09, 0xB5,
      0x09, 0xB6,
      0x09, 0xB7,
      0x09, 0xE9,
      0x09, 0xEA,
      0x09, 0xE2,
      0x09, 0xB3,
      0x81, 0x02, 0xC0};
  hid->reportMap((uint8_t *)MAP, sizeof MAP);
  link_service();
  hid->startServices();
  adv = BLEDevice::getAdvertising();
  adv->setAppearance(0x0180);
  adv->addServiceUUID(hid->hidService()->getUUID());
  adv->setScanResponse(true);
  server->start();
  Serial.printf("bt: ready, %d bonds\n", bonds());
}

static void bt_forget() {
  bt_drop();
  ble_store_clear();
  phone_forgotten();
  Serial.println("bt: all bonds forgotten");
}
static void bt_pair() {
  bt_forget();
  pair_window = true, pair_until = millis() + PAIR_S * 1000u;
}
static void bt_cancel_pair() {
  pair_window = false;
  if (connected && !secured) bt_drop();
}
static void bt_enable(bool on) {
  set.bt = on, settings_save();
  if (!on) pair_window = false, bt_drop();
  Serial.printf("bt: %s\n", on ? "on" : "off");
}

static void bt_near() { alone_ms = millis(); }
static void bt_poll() {
  const bool rare = !connected && (int32_t)(millis() - alone_ms) > RARE_AFTER_S * 1000;
  if (rare != alone_rare) alone_rare = rare, changed = true;
  if (pair_window && (int32_t)(millis() - pair_until) > 0) {
    pair_window = false;
    if (connected && !secured) bt_drop();
    changed = true;
  }
  if (connected && !secured && st != CONFIRM && millis() - connected_at > STRANGER_S * 1000u) {
    Serial.println("bt: not secured in time — dropped");
    bt_drop(), connected_at = millis();
  }
  if (st == FAILED && (int32_t)(millis() - fail_until) > 0) changed = true;
  if (changed) changed = false, bt_settle();
}

static void bt_battery(int pct, bool charging) {
  static int sent = -1;
  static bool sent_charging, was_up;
  static uint32_t sent_ms;
  const bool up = connected && secured;
  const bool fresh = up && !was_up;
  was_up = up;
  if (pct < 0 || !hid) return;
  if (pct == sent && charging == sent_charging && !fresh) return;
  if (up && !fresh && millis() - sent_ms < BATTERY_S * 1000u) return;
  hid->setBatteryLevel(pct);
  sent = pct, sent_charging = charging;
  if (up) sent_ms = millis(), Serial.printf("bt: battery %d %%%s\n", pct, charging ? ", charging" : "");
}

static uint32_t key_ms;
static void media_send(uint8_t v) {
  if (connected && secured) media_in->setValue(&v, 1), media_in->notify();
}
static void media_release() { key_ms = 0, media_send(0); }
static void media_key(uint8_t bit) {
  if (!connected || !secured) return;
  if (key_ms) media_release();
  media_send(1 << bit), key_ms = millis() | 1;
}
static void media_poll() {
  if (key_ms && (int32_t)(millis() - key_ms) >= 40) media_release();
}
enum { KEY_PLAY, KEY_NEXT, KEY_PREV, KEY_STOP, KEY_VOL_UP, KEY_VOL_DOWN, KEY_MUTE, KEY_FFWD };
