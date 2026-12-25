// link.h — how the frames of the protocol (docs/protocol.md) come and go. The protocol itself: store.h.
//   Bluetooth: a service beside the remote; a request is one write, an answer one notification. Only for the paired phone:
//              both ends encrypted with the keys of the pairing (numeric comparison), else the watch does not listen;
//   the USB:   a line '@...' among the log's (store.h: line_make), for the Mac and for testing.
#pragma once
#include "bt.h"
#include "faces.h"

#define LINK_SERVICE "0b170001-6f72-4269-8074-776174636831"
#define LINK_ASK "0b170002-6f72-4269-8074-776174636831"     // the phone writes
#define LINK_ANSWER "0b170003-6f72-4269-8074-776174636831"  // the watch notifies

static BLECharacteristic *link_out;
class LinkAsk : public BLECharacteristicCallbacks {  // (the Bluetooth task: only into the queue)
  void onWrite(BLECharacteristic *c, ble_gap_conn_desc *d) override {
    if (d->sec_state.encrypted && d->sec_state.authenticated && c->getLength() <= FRAME_MAX)
      store_post(CH_BLE, c->getData(), c->getLength());
  }
};
static void link_service() {  // (bt_begin, before the server starts)
  BLEService *s = server->createService(LINK_SERVICE);
  BLECharacteristic *in = s->createCharacteristic(
      LINK_ASK, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR | BLECharacteristic::PROPERTY_WRITE_ENC |
                    BLECharacteristic::PROPERTY_WRITE_AUTHEN);
  in->setCallbacks(new LinkAsk());
  // (READ_*: the library sends a notification of such a one over an encrypted link only)
  link_out = s->createCharacteristic(LINK_ANSWER, BLECharacteristic::PROPERTY_NOTIFY | BLECharacteristic::PROPERTY_READ |
                                                      BLECharacteristic::PROPERTY_READ_ENC | BLECharacteristic::PROPERTY_READ_AUTHEN);
  s->start();
}
static void link_send(uint8_t ch, const uint8_t *b, size_t n) {  // (the store task)
  if (ch == CH_USB) {
    char line[LINE_MAX_];
    const size_t k = line_make(b, n, line);
    Serial.write((const uint8_t *)line, k);  // (one write: a line of the log does not get into it)
  } else if (connected && secured) {
    link_out->setValue(b, n), link_out->notify();
  }
}
// While a package comes the link is fast (15 ms, nothing skipped), then the remote's slow one again (loop())
static void link_slow() { server->updateConnParams(conn_handle, 24, 48, 4, 500); }
static void link_poll() {
  static bool fast;
  const bool want = link_busy && connected && secured;
  if (want == fast) return;
  fast = want;
  if (fast) server->updateConnParams(conn_handle, 12, 12, 0, 500);
  else if (connected && secured) link_slow();
}

// The USB: a character of the serial port. true: it was a line's
static bool link_char(char c) {
  static char line[LINE_MAX_];
  static int n = -1;  // (-1: not in a line)
  if (c == '@') return n = 0, true;
  if (n < 0) return false;
  if (c != '\n' && c != '\r') {
    if (n < (int)sizeof line) line[n++] = c;  // (too long: spoiled, its sum will not do)
    return true;
  }
  uint8_t f[FRAME_MAX + 2];
  const size_t k = line_read(line, n, f);
  n = -1;
  if (k) store_post(CH_USB, f, k);
  return true;
}
