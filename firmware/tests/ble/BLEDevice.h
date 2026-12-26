#pragma once
#include <Arduino.h>
#include <functional>
#include <vector>
struct Addr { uint8_t val[6]; };
struct ble_gap_conn_desc { uint16_t conn_handle; Addr peer_id_addr; struct { bool encrypted, authenticated, bonded; } sec_state; };
struct Air { bool adv, link; int bonds, drops, level, levels, asked; bool started; };
inline Air air;
inline bool ble_gap_adv_active() { return air.adv; }
#define BLE_STORE_OBJ_TYPE_PEER_SEC 1
inline void ble_store_util_count(int, int *n) { *n = air.bonds; }
inline void ble_store_clear() { air.bonds = 0; }
enum { ESP_IO_CAP_IO, ESP_BLE_ENC_KEY_MASK = 1, ESP_BLE_ID_KEY_MASK = 2 };
struct BLECharacteristic { template <class T> void setValue(T) {} void setValue(const uint8_t *, size_t) {} void notify() {} };
struct BLEUUID {};
struct BLEService { BLEUUID getUUID() { return {}; } };
struct BLEServer;
struct BLEServerCallbacks {
  virtual void onConnect(BLEServer *, ble_gap_conn_desc *) {}
  virtual void onDisconnect(BLEServer *, ble_gap_conn_desc *) {}
  virtual void onConnParamsUpdate(uint16_t, uint16_t, uint16_t, uint16_t, uint8_t) {}
};
struct BLEServer {
  BLEServerCallbacks *cb = nullptr;
  void setCallbacks(BLEServerCallbacks *c) { cb = c; }
  void advertiseOnDisconnect(bool) {}
  void start() { air.started = true; }
  void disconnect(uint16_t) { air.drops++; }
};
struct BLESecurityCallbacks {
  virtual uint32_t onPassKeyRequest() = 0;
  virtual void onPassKeyNotify(uint32_t) = 0;
  virtual bool onSecurityRequest() = 0;
  virtual bool onConfirmPIN(uint32_t) = 0;
  virtual void onAuthenticationComplete(ble_gap_conn_desc *) = 0;
};
struct BLESecurity {
  static void setAuthenticationMode(bool, bool, bool) {}
  static void setCapability(int) {}
  static void setInitEncryptionKey(int) {}
  static void setRespEncryptionKey(int) {}
  static void startSecurity(uint16_t) { air.asked++; }
};
struct BLEAdvertising {
  int lo = 0; void setMinInterval(int v) { lo = v; }
  void setMaxInterval(int) {}
  void setAppearance(int) {}
  void addServiceUUID(BLEUUID) {}
  void setScanResponse(bool) {}
  void start() { air.adv = !air.link; }
  void stop() { air.adv = false; }
};
struct BLEDevice {
  static inline BLESecurityCallbacks *sec;
  static void init(const char *) {}
  static void setSecurityCallbacks(BLESecurityCallbacks *s) { sec = s; }
  static BLEServer *createServer() { static BLEServer s; return &s; }
  static BLEAdvertising *getAdvertising() { static BLEAdvertising a; return &a; }
};
struct BLEHIDDevice {
  BLECharacteristic c;
  BLEService s;
  BLEHIDDevice(BLEServer *) {}
  BLECharacteristic *inputReport(int) { return &c; }
  BLECharacteristic *manufacturer() { return &c; }
  void pnp(int, int, int, int) {}
  void hidInfo(int, int) {}
  void reportMap(uint8_t *, size_t) {}
  void startServices() { air.started = true; }
  void setBatteryLevel(int v) { air.level = v, air.levels++; }
  BLEService *hidService() { return &s; }
};
