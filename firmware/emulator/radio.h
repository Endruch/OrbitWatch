#pragma once
#include <spawn.h>
#include <sys/wait.h>
extern char **environ;

static std::string radio_helper;
static int radio_out = -1;
static pid_t radio_pid;
static std::mutex radio_m;

extern "C" esp_err_t __real_esp_bt_controller_init(esp_bt_controller_config_t *) { return ESP_OK; }

void radio_send(const char *f, ...) {
  char b[2048];
  va_list a;
  va_start(a, f);
  int n = vsnprintf(b, sizeof b - 1, f, a);
  va_end(a);
  n = min<int>(n, sizeof b - 2), b[n++] = '\n';
  std::lock_guard<std::mutex> l(radio_m);
  if (radio_out >= 0 && write(radio_out, b, n) != n) radio_out = -1;
  emu_air.busy_ms = millis();
}
static void radio_end() {
  if (radio_pid > 0) kill(radio_pid, SIGTERM), waitpid(radio_pid, nullptr, 0), radio_pid = 0;
}
static std::string unhex(const char *h) {
  std::string v;
  for (unsigned c; sscanf(h, "%2x", &c) == 1; h += 2) v.push_back((char)c);
  return v;
}
static void radio_line(char *s) {
  static ble_gap_conn_desc d;
  BLEServerCallbacks *cb = BLEDevice::server.cb;
  unsigned a, b, c;
  int at = 0;
  emu_air.busy_ms = millis();
  if (sscanf(s, "bonds %u", &a) == 1) emu_air.bonds = a, changed = true;
  else if (sscanf(s, "on %x:%x", &a, &b) == 2) {
    unsigned v[6];
    sscanf(s, "on %x:%x:%x:%x:%x:%x", v, v + 1, v + 2, v + 3, v + 4, v + 5);
    d = {}, d.conn_handle = 1;
    for (int i = 0; i < 6; i++) d.peer_id_addr.val[5 - i] = v[i];
    emu_air.adv = false, emu_air.link = true, cb->onConnect(&BLEDevice::server, &d);
  } else if (!strcmp(s, "off")) {
    if (emu_air.link) emu_air.link = false, d.sec_state = {}, cb->onDisconnect(&BLEDevice::server, &d);
  } else if (sscanf(s, "pin %u", &a) == 1) radio_send("pin %s", BLEDevice::sec->onConfirmPIN(a) ? "yes" : "no");
  else if (sscanf(s, "auth %u %u", &a, &b) == 2) {
    if (!emu_air.link) return;
    emu_air.bonds = b, d.sec_state = {a, a, a}, BLEDevice::sec->onAuthenticationComplete(&d);
  } else if (sscanf(s, "params %u %u %u", &a, &b, &c) == 3) emu_air.every_ms = a * 1.25f, cb->onConnParamsUpdate(1, a, b, c, 0);
  else if (sscanf(s, "write %u %n", &a, &at) == 1 && at && a < BLECharacteristic::all.size()) {
    BLECharacteristic *x = BLECharacteristic::all[a];
    x->v = unhex(s + at), emu_air.got++;
    if (x->cb) x->cb->onWrite(x, &d);
  } else if (sscanf(s, "read %u %n", &a, &at) == 1 && emu_read_cb) {
    ble_gatt_attr_fn *f = emu_read_cb;
    emu_read_cb = nullptr;
    ble_gatt_error e = {(uint16_t)a, 0};
    os_mbuf m = {unhex(s + at)};
    ble_gatt_attr t = {1, 0, &m};
    f(1, &e, a ? nullptr : &t, emu_read_arg);
    if (!a) e.status = BLE_HS_EDONE, f(1, &e, nullptr, emu_read_arg);
  } else if (!strncmp(s, "say ", 4)) Serial.printf("radio: %s\n", s + 4);
}
static void radio_task(void *p) {
  FILE *f = (FILE *)p;
  char *line = nullptr;
  size_t cap = 0;
  for (ssize_t n; (n = getline(&line, &cap, f)) > 0; emu_woke()) line[n - 1] = 0, radio_line(line);
  Serial.println("radio: its helper ended, no Bluetooth");
}
void radio_begin(const char *name) {
  const char *py = getenv("ORBIT_PYTHON");
  if (radio_helper.empty() || !py) return Serial.println("radio: none");
  int to[2], from[2];
  if (pipe(to) || pipe(from)) return;
  for (int f : {to[0], to[1], from[0], from[1]}) fcntl(f, F_SETFD, FD_CLOEXEC);
  posix_spawn_file_actions_t a;
  posix_spawn_file_actions_init(&a);
  posix_spawn_file_actions_adddup2(&a, to[0], 0), posix_spawn_file_actions_adddup2(&a, from[1], 1);
  const std::string keys = emu_file("bonds.json");
  const char *const v[] = {py, "-u", radio_helper.c_str(), name, keys.c_str(), nullptr};
  const int e = posix_spawn(&radio_pid, py, &a, nullptr, (char *const *)v, environ);
  close(to[0]), close(from[1]);
  if (e) return radio_pid = 0, Serial.printf("radio: %s\n", strerror(e));
  radio_out = to[1];
  FILE *f = fdopen(from[0], "r");
  char *line = nullptr;
  size_t cap = 0;
  int n = 0;
  if (getline(&line, &cap, f) > 0) sscanf(line, "bonds %d", &n);
  free(line), emu_air.bonds = n;
  xTaskCreatePinnedToCore(radio_task, "radio", 0, f, 5, nullptr, 0);
}
