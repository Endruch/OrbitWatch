// OrbitWatch — the Waveshare ESP32-S3-Touch-AMOLED-2.06 as a Bluetooth device of the phone, by the rules of Bluetooth LE:
//   pairing   — only when Pair is tapped on the watch (120 s): then it is seen in the phone's Bluetooth settings;
//   confirming — LE Secure Connections, numeric comparison: the phone and the watch show the same 6 digits, both confirm;
//   bonding   — the keys are kept on both sides (NVS here): after a restart the phone comes back by itself;
//   the link  — the watch is a HID device (a media remote): Android keeps such a device connected and reconnects it,
//               like headphones — no app needed. Its keys (play/pause, next, previous, volume) are the player's later.
// Unpair forgets the phone here (forget the watch on the phone too).
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>
#include <host/ble_store.h>
#include <host/ble_hs.h>
#include "display.h"
#include "touch.h"

#define NAME "OrbitWatch"
#define PIN_MOTOR 18
#define PAIR_S 120     // the pairing window
#define CONFIRM_S 30   // the code waits this long for a tap
#define STRANGER_S 15  // a link that is not secured by then (outside the pairing window) is dropped

// ---------- The state ----------
enum State { UNPAIRED, PAIRING, CONFIRM, CONNECTING, CONNECTED, WAITING, FAILED };
static volatile State st = UNPAIRED;
static volatile uint32_t code;          // the 6 digits to compare
static volatile int answer = -1;        // the tap on the code: 1 confirm, 0 reject (-1 — none yet)
static volatile bool connected, secured, redraw = true;
static volatile bool changed;           // the link changed (the Bluetooth task): loop() works out the rest
static uint32_t connected_at;
static volatile uint16_t conn_handle = 0xFFFF;
static char peer[24] = "";
static volatile uint32_t fail_until;
static uint32_t pair_until, unpair_armed;
static volatile bool pair_window;      // Pair was tapped: a new phone may pair (whatever the screen shows)

static BLEServer *server;
static BLEHIDDevice *hid;
static BLECharacteristic *media_in;
static BLEAdvertising *adv;

static int bonds() {
  int n = 0;
  ble_store_util_count(BLE_STORE_OBJ_TYPE_PEER_SEC, &n);
  return n;
}
static void buzz(int ms) { digitalWrite(PIN_MOTOR, 1), delay(ms), digitalWrite(PIN_MOTOR, 0); }

// The watch is seen: often in the pairing window (found at once), seldom while it waits for its bonded phone
// (it comes back within ~0.3 s; the radio is on a quarter as often)
enum { ADV_OFF, ADV_SLOW, ADV_FAST };
static void advertise(int how) {
  static int now = ADV_OFF;
  if (how == now) return;
  if (now != ADV_OFF) adv->stop();
  if (how == ADV_FAST) adv->setMinInterval(32), adv->setMaxInterval(48);       // 20..30 ms
  if (how == ADV_SLOW) adv->setMinInterval(240), adv->setMaxInterval(320);     // 150..200 ms
  if (how != ADV_OFF) adv->start();
  now = how;
}
static void settle() {  // what the watch should be doing now (loop() only)
  if (st == FAILED && (int32_t)(millis() - fail_until) < 0) {}
  else if (connected && secured) st = CONNECTED;
  else if (st == CONFIRM && connected) {}
  else if (pair_window) st = PAIRING;
  else if (connected) st = CONNECTING;
  else st = bonds() ? WAITING : UNPAIRED;
  advertise(connected ? ADV_OFF : pair_window ? ADV_FAST : bonds() ? ADV_SLOW : ADV_OFF);
  redraw = true;
}

// ---------- Bluetooth: the link and its security ----------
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
    code = pin, answer = -1, st = CONFIRM, redraw = true;
    Serial.printf("bt: confirm %06lu?\n", (unsigned long)pin);
    const uint32_t t0 = millis();
    while (answer < 0 && millis() - t0 < CONFIRM_S * 1000u) delay(20);
    const bool yes = answer == 1;
    Serial.printf("bt: %s\n", yes ? "confirmed" : "rejected");
    if (!yes) pair_window = false, st = FAILED, fail_until = millis() + 3000, redraw = true;
    return yes;
  }
  void onAuthenticationComplete(ble_gap_conn_desc *d) override {
    secured = d->sec_state.encrypted && d->sec_state.authenticated;
    Serial.printf("bt: security %s (bonded %d, %d bonds)\n", secured ? "on" : "FAILED", d->sec_state.bonded, bonds());
    pair_window = false;
    if (!secured) st = FAILED, fail_until = millis() + 3000, server->disconnect(d->conn_handle);
    changed = true;
  }
};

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
  hid->manufacturer()->setValue("OrbitWatch");  // (manufacturer() makes the characteristic first)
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
  hid->startServices();
  hid->setBatteryLevel(100);
  adv = BLEDevice::getAdvertising();
  adv->setAppearance(0x0180);  // a remote control
  adv->addServiceUUID(hid->hidService()->getUUID());
  adv->setScanResponse(true);
  server->start();
  Serial.printf("bt: ready, %d bonds\n", bonds());
}

static void media_key(uint8_t bit) {  // a key pressed and let go
  if (!connected || !secured) return;
  uint8_t v = 1 << bit;
  media_in->setValue(&v, 1), media_in->notify();
  delay(40);
  v = 0;
  media_in->setValue(&v, 1), media_in->notify();
}

// ---------- The screens ----------
#define BG 0x000000
#define INK 0xFFFFFF
#define DIM 0x8A8F98
#define ACC 0x4C8DFF
#define OK 0x34C759
#define BAD 0xFF453A
#define PANE 0x1C1E22

static void button(int y, const char *s, uint32_t c, uint32_t ink = 0x000000) {
  rrect(45, y - 36, 320, 72, 36, c);
  text(f_mid, s, LCD_W / 2, y, ink);
}
static void draw() {
  const uint32_t t0 = micros();
  fill(BG);
  text(f_small, NAME, LCD_W / 2, 50, DIM);
  switch (st) {
    case UNPAIRED:
      ring(205, 175, 70, 6, DIM, BG);
      text(f_mid, "?", 205, 175, DIM);
      text(f_mid, "Not paired", 205, 290, INK);
      text(f_small, "Tap Pair, then find", 205, 335, DIM);
      text(f_small, NAME " on the phone", 205, 368, DIM);
      button(440, "Pair", ACC);
      break;
    case PAIRING: {
      ring(205, 175, 70, 6, ACC, BG);
      const int left = max(0, (int)(pair_until - millis()) / 1000);
      char s[16];
      snprintf(s, sizeof s, "%d", left);
      text(f_mid, s, 205, 175, ACC);
      text(f_mid, "Pairing", 205, 290, INK);
      text(f_small, "Phone: Settings > Bluetooth", 205, 335, DIM);
      text(f_small, "> Pair new device > " NAME, 205, 368, DIM);
      button(440, "Cancel", PANE, INK);
      break;
    }
    case CONFIRM: {
      text(f_mid, "Pair with phone?", 205, 120, INK);
      text(f_small, "Is the code the same?", 205, 160, DIM);
      char s[8];
      snprintf(s, sizeof s, "%06lu", (unsigned long)code);
      rrect(25, 200, 360, 120, 28, PANE);
      text(f_big, s, 205, 262, INK);
      rrect(25, 400, 170, 76, 38, 0x3A1513);
      text(f_mid, "No", 110, 438, BAD);
      rrect(215, 400, 170, 76, 38, OK);
      text(f_mid, "Yes", 300, 438, 0x000000);
      break;
    }
    case CONNECTING:
      ring(205, 175, 70, 6, ACC, BG);
      text(f_mid, "Connecting", 205, 290, INK);
      text(f_small, peer, 205, 335, DIM);
      break;
    case CONNECTED:
      circle(205, 175, 70, OK);
      stroke(172, 177, 196, 201, 6, 0x000000), stroke(196, 201, 240, 152, 6, 0x000000);
      text(f_mid, "Connected", 205, 290, INK);
      text(f_small, peer, 205, 330, DIM);
      rrect(45, 365, 150, 64, 32, PANE), text(f_mid, "|<", 120, 397, INK);
      rrect(215, 365, 150, 64, 32, PANE), text(f_mid, ">|", 290, 397, INK);
      button(465, "Play / Pause", ACC);
      break;
    case WAITING:
      ring(205, 175, 70, 6, DIM, BG);
      text(f_mid, "...", 205, 168, DIM);
      text(f_mid, "Paired", 205, 290, INK);
      text(f_small, "Waiting for the phone", 205, 335, DIM);
      text(f_small, "(Bluetooth on, in range)", 205, 368, DIM);
      button(440, unpair_armed ? "Tap again to unpair" : "Unpair", unpair_armed ? BAD : PANE, unpair_armed ? 0x000000 : BAD);
      break;
    case FAILED:
      circle(205, 175, 70, BAD);
      stroke(180, 150, 230, 200, 6, 0x000000), stroke(230, 150, 180, 200, 6, 0x000000);
      text(f_mid, "Not paired", 205, 290, INK);
      text(f_small, "Rejected or timed out", 205, 335, DIM);
      break;
  }
  const uint32_t t1 = micros();
  lcd_show();
  Serial.printf("frame: drawn %lu ms, sent %lu ms\n", (t1 - t0) / 1000, (micros() - t1) / 1000);
}

static void forget_all() {
  if (connected && conn_handle != 0xFFFF) server->disconnect(conn_handle);
  ble_store_clear();
  Serial.println("bt: all bonds forgotten");
}

static void on_tap(int x, int y) {
  Serial.printf("tap %d,%d\n", x, y);
  switch (st) {
    case UNPAIRED:
      if (y > 395) {
        forget_all();  // (one phone at a time)
        pair_window = true, pair_until = millis() + PAIR_S * 1000u;
        settle();
      }
      break;
    case PAIRING:
      if (y > 395) {
        pair_window = false;
        if (connected && !secured) server->disconnect(conn_handle);
        settle();
      }
      break;
    case CONFIRM:
      if (y > 390) answer = x > 205 ? 1 : 0, redraw = true;
      break;
    case CONNECTED:
      if (y > 340 && y < 432) media_key(x < 205 ? 2 : 1);
      else if (y >= 432) media_key(0);
      break;
    case WAITING:
      if (y > 395) {
        if (unpair_armed && millis() - unpair_armed < 3000) {
          unpair_armed = 0, forget_all(), settle();
        } else {
          unpair_armed = millis(), redraw = true;
        }
      }
      break;
    default:
      break;
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 1500) delay(10);  // (a computer on the USB: its first lines are seen)
  setCpuFrequencyMhz(160);                       // (Bluetooth needs 80+, drawing likes more; 240 costs ~1/3 more)
  Serial.printf("OrbitWatch: psram %u free\n", (unsigned)ESP.getFreePsram());
  pinMode(PIN_MOTOR, OUTPUT), digitalWrite(PIN_MOTOR, 0);
  Serial.println(lcd_begin() ? "display: ok" : "display: FAILED");
  touch_begin();
  bt_begin();
  settle();
}

void loop() {
  int x, y;
  if (touch_tap(x, y)) on_tap(x, y);
  if (changed) changed = false, settle();
  static State last = UNPAIRED;
  if (st != last) {
    if (st == CONFIRM) buzz(120);
    if (st == CONNECTED) {
      buzz(60);
      // A remote needs no fast link: every 30..60 ms, and it may sleep through 4 of them while it has nothing to
      // say (a key still goes at once). The phone decides; it is logged above
      server->updateConnParams(conn_handle, 24, 48, 4, 500);
    }
    last = st, redraw = true;
  }
  // Someone connected but did not secure the link (no keys, outside the pairing window): let the phone back in
  if (connected && !secured && !pair_window && st != CONFIRM && millis() - connected_at > STRANGER_S * 1000u) {
    Serial.println("bt: not secured in time — dropped");
    server->disconnect(conn_handle), connected_at = millis();
  }
  if (pair_window) {
    static int shown = -1;
    const int left = (int)(pair_until - millis()) / 1000;
    if (left != shown) shown = left, redraw = true;
    if ((int32_t)(millis() - pair_until) > 0) {
      pair_window = false;
      if (connected && !secured) server->disconnect(conn_handle);
      settle();
    }
  }
  if (st == FAILED && (int32_t)(millis() - fail_until) > 0) settle();
  if (unpair_armed && millis() - unpair_armed > 3000) unpair_armed = 0, redraw = true;
  if (redraw) redraw = false, draw();
  delay(20);
}
