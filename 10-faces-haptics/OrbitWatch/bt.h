// bt.h — the watch as a Bluetooth device of the phone, by the rules of Bluetooth LE:
//   pairing    — only when Pair is tapped on the watch (PAIR_S): then it is seen in the phone's Bluetooth settings;
//   confirming — LE Secure Connections, numeric comparison: the phone and the watch show the same 6 digits, both confirm;
//   bonding    — the keys are kept on both sides (NVS here): after a restart the phone comes back by itself;
//   the link   — the watch is a HID device (a media remote): Android keeps such a device connected and reconnects it,
//                like headphones — no app needed. Its keys: play/pause, next, previous, volume.
// The Bluetooth task only notes a change (`changed`); loop() calls bt_settle(), which works out the state and the
// advertising. Forget forgets the phone here (forget the watch on the phone too).
#pragma once
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>
#include <host/ble_store.h>
#include <host/ble_hs.h>
#include "settings.h"

#define NAME "OrbitWatch"
#define PAIR_S 120     // the pairing window
#define CONFIRM_S 30   // the code waits this long for a tap
#define BATTERY_S 60
#define STRANGER_S 15  // a link that is not secured by then (outside the pairing window) is dropped

enum State { UNPAIRED, PAIRING, CONFIRM, CONNECTING, CONNECTED, WAITING, FAILED, BT_OFF };
static volatile State st = UNPAIRED;
static volatile uint32_t code;          // the 6 digits to compare
static volatile int answer = -1;        // the tap on the code: 1 confirm, 0 reject (-1 — none yet)
static volatile bool connected, secured;
static volatile bool changed;           // the link changed (the Bluetooth task): loop() works out the rest
static volatile bool pair_window;       // Pair was tapped: a new phone may pair (whatever the screen shows)
static volatile uint16_t conn_handle = 0xFFFF;
static volatile uint32_t fail_until;
static uint32_t connected_at, pair_until;
static char peer[24] = "";

static BLEServer *server;
static BLEHIDDevice *hid;
static BLECharacteristic *media_in;
static BLEAdvertising *adv;

static int bonds() {
  int n = 0;
  ble_store_util_count(BLE_STORE_OBJ_TYPE_PEER_SEC, &n);
  return n;
}

// The watch is seen: often in the pairing window (found at once), seldom while it waits for its bonded phone
// (it comes back within ~0.3 s; the radio is on a quarter as often)
enum { ADV_OFF, ADV_SLOW, ADV_FAST };
static void advertise(int how) {
  static int now = ADV_OFF;
  if (how == now && (how == ADV_OFF || ble_gap_adv_active())) return;
  if (now != ADV_OFF) adv->stop();
  if (how == ADV_FAST) adv->setMinInterval(32), adv->setMaxInterval(48);    // 20..30 ms
  if (how == ADV_SLOW) adv->setMinInterval(240), adv->setMaxInterval(320);  // 150..200 ms
  if (how != ADV_OFF) adv->start();
  now = how;
}
static void bt_settle() {  // what the watch should be doing now (loop() only)
  if (!set.bt) st = BT_OFF;
  else if (st == FAILED && (int32_t)(millis() - fail_until) < 0) {}
  else if (connected && secured) st = CONNECTED;
  else if (st == CONFIRM && connected) {}
  else if (pair_window) st = PAIRING;
  else if (connected) st = CONNECTING;
  else st = bonds() ? WAITING : UNPAIRED;
  advertise(!set.bt || connected ? ADV_OFF : pair_window ? ADV_FAST : bonds() ? ADV_SLOW : ADV_OFF);
}
static void bt_drop() {  // the link, if there is one, goes
  if (connected && conn_handle != 0xFFFF) server->disconnect(conn_handle);
}

class Link : public BLEServerCallbacks {
  void onConnect(BLEServer *, ble_gap_conn_desc *d) override {
    connected = true, secured = false, conn_handle = d->conn_handle, connected_at = millis();
    snprintf(peer, sizeof peer, "%02X:%02X:%02X:%02X:%02X:%02X", d->peer_id_addr.val[5], d->peer_id_addr.val[4],
             d->peer_id_addr.val[3], d->peer_id_addr.val[2], d->peer_id_addr.val[1], d->peer_id_addr.val[0]);
    Serial.printf("bt: connected %s\n", peer);
    // Bonded already: ask for encryption with the kept keys (a stranger without them gets no further)
    if (!pair_window) BLESecurity::startSecurity(d->conn_handle);
    changed = true;
  }
  void onDisconnect(BLEServer *, ble_gap_conn_desc *) override {
    Serial.println("bt: disconnected");
    connected = secured = false, conn_handle = 0xFFFF;
    if (st == CONFIRM) st = PAIRING;
    changed = true;  // (the pairing window goes on: the phone may try again)
  }
  void onConnParamsUpdate(uint16_t, uint16_t interval, uint16_t latency, uint16_t timeout, uint8_t) override {
    Serial.printf("bt: link every %.2f ms, may skip %u, lost after %u ms\n", interval * 1.25f, latency, timeout * 10);
  }
};
class Security : public BLESecurityCallbacks {
  uint32_t onPassKeyRequest() override { return 0; }
  void onPassKeyNotify(uint32_t) override {}
  bool onSecurityRequest() override { return true; }
  // Numeric comparison: the watch shows the code and waits for the tap. The Bluetooth task waits here, so nothing
  // else of Bluetooth happens meanwhile (a phone that gives up is seen after the answer or the timeout)
  bool onConfirmPIN(uint32_t pin) override {
    if (!pair_window) {  // (pairing only when Pair was tapped on the watch)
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
    secured = d->sec_state.encrypted && d->sec_state.authenticated;
    Serial.printf("bt: security %s (bonded %d, %d bonds)\n", secured ? "on" : "FAILED", d->sec_state.bonded, bonds());
    if (!secured && !pair_window) st = FAILED, fail_until = millis() + 3000;
    if (!secured) server->disconnect(d->conn_handle);
    else pair_window = false;
    changed = true;
  }
};

static void link_service();  // link.h

static void bt_begin() {
  BLEDevice::init(NAME);
  BLEDevice::setSecurityCallbacks(new Security());
  BLESecurity::setAuthenticationMode(true, true, true);  // bonding, MITM protection, Secure Connections
  BLESecurity::setCapability(ESP_IO_CAP_IO);             // a display with yes / no: numeric comparison
  BLESecurity::setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  BLESecurity::setRespEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  server = BLEDevice::createServer();
  server->setCallbacks(new Link());
  server->advertiseOnDisconnect(false);
  hid = new BLEHIDDevice(server);
  media_in = hid->inputReport(1);
  hid->manufacturer()->setValue(NAME);  // (manufacturer() makes the characteristic first)
  hid->pnp(0x02, 0xE502, 0xA111, 0x0210);
  hid->hidInfo(0x00, 0x01);
  static const uint8_t MAP[] = {  // a consumer control: 8 keys, one bit each
      0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x01, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08,
      0x09, 0xCD,  // play / pause
      0x09, 0xB5,  // next
      0x09, 0xB6,  // previous
      0x09, 0xB7,  // stop
      0x09, 0xE9,  // volume up
      0x09, 0xEA,  // volume down
      0x09, 0xE2,  // mute
      0x09, 0xB3,  // fast forward
      0x81, 0x02, 0xC0};
  hid->reportMap((uint8_t *)MAP, sizeof MAP);
  link_service();
  hid->startServices();
  adv = BLEDevice::getAdvertising();
  adv->setAppearance(0x0180);  // a remote control
  adv->addServiceUUID(hid->hidService()->getUUID());
  adv->setScanResponse(true);
  server->start();
  Serial.printf("bt: ready, %d bonds\n", bonds());
}

static void bt_forget() {
  bt_drop();
  ble_store_clear();
  Serial.println("bt: all bonds forgotten");
}
static void bt_pair() {  // a new phone: the old one forgotten (one phone at a time), the window open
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

// Called every loop: the pairing window's end, a stranger's link, FAILED's end
static void bt_poll() {
  if (pair_window && (int32_t)(millis() - pair_until) > 0) {
    pair_window = false;
    if (connected && !secured) bt_drop();
    changed = true;
  }
  // Someone connected but did not secure the link (no keys, outside the pairing window): let the phone back in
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

// A key pressed; media_poll() (every loop) lets it go 40 ms later
static uint32_t key_ms;  // when it was pressed (0: none is)
static void media_send(uint8_t v) {
  if (connected && secured) media_in->setValue(&v, 1), media_in->notify();
}
static void media_release() { key_ms = 0, media_send(0); }
static void media_key(uint8_t bit) {
  if (!connected || !secured) return;
  if (key_ms) media_release();  // (the one before, not let go yet)
  media_send(1 << bit), key_ms = millis() | 1;
}
static void media_poll() {
  if (key_ms && (int32_t)(millis() - key_ms) >= 40) media_release();
}
enum { KEY_PLAY, KEY_NEXT, KEY_PREV, KEY_STOP, KEY_VOL_UP, KEY_VOL_DOWN, KEY_MUTE, KEY_FFWD };
