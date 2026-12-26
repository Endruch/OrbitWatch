#pragma once
#include <Arduino.h>

void radio_send(const char *f, ...);
void radio_begin(const char *name);

struct ble_addr_t { uint8_t type, val[6]; };
struct ble_gap_conn_desc {
  struct { unsigned encrypted, authenticated, bonded; } sec_state;
  ble_addr_t peer_id_addr;
  uint16_t conn_handle;
};
struct EmuAir {
  std::atomic<bool> adv, link, ready;
  std::atomic<int> bonds, sent, got;
  std::atomic<uint32_t> busy_ms;
  std::atomic<float> every_ms;
};
inline EmuAir emu_air;
inline bool ble_gap_adv_active() { return emu_air.adv; }
#define BLE_STORE_OBJ_TYPE_PEER_SEC 2
inline int ble_store_util_count(int, int *n) { return *n = emu_air.bonds, 0; }
inline int ble_store_clear() { return emu_air.bonds = 0, radio_send("forget"), 0; }
enum { ESP_IO_CAP_IO = 1, ESP_BLE_ENC_KEY_MASK = 1, ESP_BLE_ID_KEY_MASK = 2 };

struct esp_bt_controller_config_t { uint8_t sleep_mode, sleep_clock; };
enum { ESP_BT_SLEEP_MODE_NONE, ESP_BT_SLEEP_MODE_1 };
enum { ESP_BT_SLEEP_CLOCK_NONE, ESP_BT_SLEEP_CLOCK_MAIN_XTAL };
extern "C" esp_err_t __real_esp_bt_controller_init(esp_bt_controller_config_t *);
extern "C" esp_err_t __wrap_esp_bt_controller_init(esp_bt_controller_config_t *);
inline bool esp_bt_controller_is_sleeping() { return millis() - emu_air.busy_ms > 5; }

struct BLEUUID {
  std::string s;
  BLEUUID(const char *u) : s(u) {}
  BLEUUID(uint16_t u) {
    char b[8];
    snprintf(b, sizeof b, "%04X", u), s = b;
  }
};
struct BLECharacteristic;
struct BLECharacteristicCallbacks {
  virtual ~BLECharacteristicCallbacks() {}
  virtual void onWrite(BLECharacteristic *, ble_gap_conn_desc *) {}
};
inline std::string emu_hex(const std::string &v) {
  std::string h;
  char b[3];
  for (uint8_t c : v) snprintf(b, sizeof b, "%02x", c), h += b;
  return h.empty() ? "-" : h;
}
struct BLECharacteristic {
  enum {
    PROPERTY_READ = 0x2, PROPERTY_WRITE_NR = 0x4, PROPERTY_WRITE = 0x8, PROPERTY_NOTIFY = 0x10,
    PROPERTY_READ_ENC = 0x200, PROPERTY_READ_AUTHEN = 0x400, PROPERTY_WRITE_ENC = 0x1000, PROPERTY_WRITE_AUTHEN = 0x2000
  };
  static inline std::vector<BLECharacteristic *> all;
  size_t id;
  BLEUUID uuid;
  uint32_t props;
  std::string v, report;
  BLECharacteristicCallbacks *cb = nullptr;
  BLECharacteristic(BLEUUID u, uint32_t p) : id(all.size()), uuid(u), props(p) { all.push_back(this); }
  void setCallbacks(BLECharacteristicCallbacks *c) { cb = c; }
  void setValue(const uint8_t *b, size_t n) {
    v.assign((const char *)b, n);
    if (emu_air.ready) radio_send("value %zu %s", id, emu_hex(v).c_str());
  }
  void setValue(const char *s) { setValue((const uint8_t *)s, strlen(s)); }
  void notify() { radio_send("notify %zu %s", id, emu_hex(v).c_str()), emu_air.sent++; }
  uint8_t *getData() { return (uint8_t *)v.data(); }
  size_t getLength() const { return v.size(); }
};
struct BLEService {
  BLEUUID uuid;
  std::vector<BLECharacteristic *> chars;
  BLEUUID getUUID() { return uuid; }
  BLECharacteristic *createCharacteristic(BLEUUID u, uint32_t p) { return chars.emplace_back(new BLECharacteristic(u, p)); }
  void start() {}
};
struct BLEServer;
struct BLEServerCallbacks {
  virtual ~BLEServerCallbacks() {}
  virtual void onConnect(BLEServer *, ble_gap_conn_desc *) {}
  virtual void onDisconnect(BLEServer *, ble_gap_conn_desc *) {}
  virtual void onConnParamsUpdate(uint16_t, uint16_t, uint16_t, uint16_t, uint8_t) {}
};
struct BLEServer {
  BLEServerCallbacks *cb = nullptr;
  std::vector<BLEService *> services;
  void setCallbacks(BLEServerCallbacks *c) { cb = c; }
  void advertiseOnDisconnect(bool) {}
  BLEService *createService(BLEUUID u) { return services.emplace_back(new BLEService{u, {}}); }
  void start() {
    for (BLEService *s : services) {
      radio_send("service %s", s->uuid.s.c_str());
      for (BLECharacteristic *c : s->chars)
        radio_send("char %zu %s %u %s %s", c->id, c->uuid.s.c_str(), c->props, emu_hex(c->v).c_str(), emu_hex(c->report).c_str());
    }
    radio_send("start"), emu_air.ready = true;
  }
  void disconnect(uint16_t) { radio_send("drop"); }
  void updateConnParams(uint16_t, uint16_t lo, uint16_t hi, uint16_t skip, uint16_t lost) { radio_send("params %u %u %u %u", lo, hi, skip, lost); }
};
struct BLESecurityCallbacks {
  virtual ~BLESecurityCallbacks() {}
  virtual uint32_t onPassKeyRequest() = 0;
  virtual void onPassKeyNotify(uint32_t) = 0;
  virtual bool onSecurityRequest() = 0;
  virtual bool onConfirmPIN(uint32_t) = 0;
  virtual void onAuthenticationComplete(ble_gap_conn_desc *) = 0;
};
struct BLESecurity {
  static void setAuthenticationMode(bool bond, bool mitm, bool sc) { radio_send("security %d %d %d", bond, mitm, sc); }
  static void setCapability(int) {}
  static void setInitEncryptionKey(int) {}
  static void setRespEncryptionKey(int) {}
  static void startSecurity(uint16_t) { radio_send("secure"); }
};
struct BLEAdvertising {
  int lo = 32, hi = 48;
  void setMinInterval(int v) { lo = v; }
  void setMaxInterval(int v) { hi = v; }
  void setAppearance(int v) { radio_send("appearance %d", v); }
  void addServiceUUID(BLEUUID u) { radio_send("tell %s", u.s.c_str()); }
  void setScanResponse(bool) {}
  void start() { radio_send("adv %d %d", lo, hi), emu_air.adv = !emu_air.link; }
  void stop() { radio_send("adv off"), emu_air.adv = false; }
};
struct BLEDevice {
  static inline BLESecurityCallbacks *sec;
  static inline BLEServer server;
  static inline BLEAdvertising adv;
  static void init(const char *name) {
    esp_bt_controller_config_t c = {};
    __wrap_esp_bt_controller_init(&c), radio_begin(name);
  }
  static void setSecurityCallbacks(BLESecurityCallbacks *s) { sec = s; }
  static BLEServer *createServer() { return &server; }
  static BLEAdvertising *getAdvertising() { return &adv; }
};
struct BLEHIDDevice {
  enum { R = BLECharacteristic::PROPERTY_READ, RS = R | BLECharacteristic::PROPERTY_READ_ENC | BLECharacteristic::PROPERTY_READ_AUTHEN };
  BLEService *info, *hid, *bat;
  BLECharacteristic *maker, *id, *facts, *map, *level;
  BLEHIDDevice(BLEServer *s) {
    info = s->createService((uint16_t)0x180A), hid = s->createService((uint16_t)0x1812), bat = s->createService((uint16_t)0x180F);
    maker = info->createCharacteristic((uint16_t)0x2A29, R), id = info->createCharacteristic((uint16_t)0x2A50, R);
    facts = hid->createCharacteristic((uint16_t)0x2A4A, RS), map = hid->createCharacteristic((uint16_t)0x2A4B, RS);
    hid->createCharacteristic((uint16_t)0x2A4C, BLECharacteristic::PROPERTY_WRITE_NR);
    BLECharacteristic *mode = hid->createCharacteristic((uint16_t)0x2A4E, RS | BLECharacteristic::PROPERTY_WRITE_NR);
    mode->v = std::string(1, 1);
    level = bat->createCharacteristic((uint16_t)0x2A19, R | BLECharacteristic::PROPERTY_NOTIFY);
    level->v = std::string(1, 0);
  }
  BLECharacteristic *inputReport(int n) {
    BLECharacteristic *c = hid->createCharacteristic((uint16_t)0x2A4D, RS | BLECharacteristic::PROPERTY_NOTIFY);
    c->v = std::string(1, 0), c->report = {(char)n, 1};
    return c;
  }
  BLECharacteristic *manufacturer() { return maker; }
  void pnp(uint8_t sig, uint16_t vid, uint16_t pid, uint16_t ver) {
    const uint8_t b[] = {sig, (uint8_t)(vid >> 8), (uint8_t)vid, (uint8_t)(pid >> 8), (uint8_t)pid, (uint8_t)(ver >> 8), (uint8_t)ver};
    id->setValue(b, sizeof b);
  }
  void hidInfo(uint8_t country, uint8_t flags) {
    const uint8_t b[] = {0x11, 0x01, country, flags};
    facts->setValue(b, sizeof b);
  }
  void reportMap(uint8_t *b, size_t n) { map->setValue(b, n); }
  void startServices() {}
  void setBatteryLevel(uint8_t v) { level->setValue(&v, 1), level->notify(); }
  BLEService *hidService() { return hid; }
};

struct os_mbuf { std::string v; };
#define OS_MBUF_PKTLEN(m) ((m)->v.size())
inline int os_mbuf_copydata(const os_mbuf *m, int at, int n, void *to) { return at + n > (int)m->v.size() ? -1 : (memcpy(to, m->v.data() + at, n), 0); }
struct ble_gatt_error { uint16_t status, att_handle; };
struct ble_gatt_attr { uint16_t handle, offset; os_mbuf *om; };
struct ble_uuid_t { uint8_t type; };
struct ble_uuid16_t { ble_uuid_t u; uint16_t value; };
#define BLE_UUID16_INIT(v) {{16}, v}
enum { BLE_HS_ENOTCONN = 7, BLE_HS_EDONE = 14, BLE_HS_ATT_ERR = 0x100 };
typedef int ble_gatt_attr_fn(uint16_t, const ble_gatt_error *, ble_gatt_attr *, void *);
inline ble_gatt_attr_fn *emu_read_cb;
inline void *emu_read_arg;
inline int ble_gattc_read_by_uuid(uint16_t, uint16_t, uint16_t, const ble_uuid_t *u, ble_gatt_attr_fn *cb, void *arg) {
  if (!emu_air.link) return BLE_HS_ENOTCONN;
  return emu_read_cb = cb, emu_read_arg = arg, radio_send("read %04X", ((const ble_uuid16_t *)u)->value), 0;
}
