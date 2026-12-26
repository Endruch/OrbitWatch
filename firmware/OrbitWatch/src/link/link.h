#pragma once
#include "bt.h"
#include "../faces/faces.h"

#define LINK_SERVICE "0b170001-6f72-4269-8074-776174636831"
#define LINK_ASK "0b170002-6f72-4269-8074-776174636831"
#define LINK_ANSWER "0b170003-6f72-4269-8074-776174636831"

static BLECharacteristic *link_out;
static SemaphoreHandle_t link_mx;
class LinkAsk : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c, ble_gap_conn_desc *d) override {
    if (d->sec_state.encrypted && d->sec_state.authenticated && c->getLength() <= FRAME_MAX)
      store_post(CH_BLE, c->getData(), c->getLength());
  }
};
static void link_service() {
  link_mx = xSemaphoreCreateMutex();
  BLEService *s = server->createService(LINK_SERVICE);
  BLECharacteristic *in = s->createCharacteristic(
      LINK_ASK, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR | BLECharacteristic::PROPERTY_WRITE_ENC |
                    BLECharacteristic::PROPERTY_WRITE_AUTHEN);
  in->setCallbacks(new LinkAsk());
  link_out = s->createCharacteristic(LINK_ANSWER, BLECharacteristic::PROPERTY_NOTIFY | BLECharacteristic::PROPERTY_READ |
                                                      BLECharacteristic::PROPERTY_READ_ENC | BLECharacteristic::PROPERTY_READ_AUTHEN);
  s->start();
}
static bool link_up(uint8_t ch) { return ch == CH_USB || (ch == CH_BLE && connected && secured); }
static bool link_send(uint8_t ch, const uint8_t *b, size_t n) {
  if (!link_up(ch)) return false;
  if (ch == CH_USB) {
    char line[LINE_MAX_];
    const size_t k = line_make(b, n, line);
    return Serial.write((const uint8_t *)line, k) == k;
  }
  if (xSemaphoreTake(link_mx, pdMS_TO_TICKS(50)) != pdTRUE) return false;
  link_out->setValue(b, n), link_out->notify();
  xSemaphoreGive(link_mx);
  return true;
}
#define LINK_CALM_MS 1500
static void link_slow() { server->updateConnParams(conn_handle, 24, 48, 4, 500); }
static void link_poll() {
  static bool fast;
  static uint32_t busy_ms;
  if (link_busy) busy_ms = millis();
  const bool want = (link_busy || (fast && millis() - busy_ms < LINK_CALM_MS)) && connected && secured;
  if (want == fast) return;
  fast = want;
  if (fast) server->updateConnParams(conn_handle, 12, 12, 0, 500);
  else if (connected && secured) link_slow();
}

static bool link_char(char c) {
  static char line[LINE_MAX_];
  static int n = -1;
  if (c == '@') return n = 0, true;
  if (n < 0) return false;
  if (c != '\n' && c != '\r') {
    if (n < (int)sizeof line) line[n++] = c;
    return true;
  }
  uint8_t f[FRAME_MAX + 2];
  const size_t k = line_read(line, n, f);
  n = -1;
  if (k) store_post(CH_USB, f, k);
  return true;
}
