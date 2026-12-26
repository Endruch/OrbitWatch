#pragma once

struct EmuChip {
  std::mutex m;
  uint8_t r[256] = {};
  virtual ~EmuChip() {}
  virtual void before_read() {}
  virtual void wrote(int, int) {}
};
static std::atomic<bool> motor_on;
esp_err_t gpio_set_level(gpio_num_t pin, uint32_t v) {
  if (pin == PIN_MOTOR) motor_on = v;
  return ESP_OK;
}
int digitalRead(int) { return 0; }

static struct Pmu : EmuChip {
  std::atomic<bool> usb{false};
  std::atomic<int> percent{100};
  static int volts(int p) {
    static const int V[11] = {3300, 3610, 3690, 3740, 3770, 3810, 3870, 3930, 4000, 4080, 4190};
    const int i = min(p / 10, 9);
    return V[i] + (V[i + 1] - V[i]) * (p - i * 10) / 10;
  }
  void before_read() override {
    const int mv = volts(percent) + (usb && percent < 100 ? 60 : 0);
    r[0x00] = 0x08 | (usb ? 0x20 : 0), r[0x01] = usb && percent < 100 ? 0x20 : usb ? 0x00 : 0x40;
    r[0x34] = mv >> 8, r[0x35] = mv, r[0xA4] = percent;
  }
} pmu;

static struct Rtc : EmuChip {
  int64_t off_s = 0;
  bool kept = false;
  static int un(uint8_t v) { return (v >> 4) * 10 + (v & 15); }
  static uint8_t to(int v) { return v / 10 << 4 | v % 10; }
  void before_read() override {
    if (!kept) return (void)(r[4] = 0x80);
    const time_t s = emu_mac_us() / 1000000 + off_s;
    tm t;
    gmtime_r(&s, &t);
    const uint8_t v[7] = {to(t.tm_sec), to(t.tm_min), to(t.tm_hour), to(t.tm_mday), (uint8_t)t.tm_wday, to(t.tm_mon + 1), to(t.tm_year % 100)};
    memcpy(r + 4, v, 7);
  }
  void wrote(int reg, int n) override;
} rtc;

static struct Touch : EmuChip {
  bool ready = false;
  void set(int gesture, int event, int fingers, int x, int y) {
    std::lock_guard<std::mutex> l(m);
    r[1] = gesture, r[2] = fingers;
    r[3] = event << 6 | (x >> 8 & 15), r[4] = x, r[5] = y >> 8 & 15, r[6] = y;
    r[0x80] = fingers ? 0x0A : 0;
  }
  void finger(bool down, int x, int y) {
    x = constrain(x, 0, LCD_W - 1), y = constrain(y, 0, LCD_H - 1);
    set(0, down ? 2 : 1, down, x, y), emu_raise(PIN_TP_INT);
  }
  void palm() {
    set(1, 1, 0, 0, 0), emu_raise(PIN_TP_INT);
    std::this_thread::sleep_for(std::chrono::milliseconds(120));
    set(0, 1, 0, 0, 0), emu_raise(PIN_TP_INT);
  }
} touch;
static EmuChip mic, imu;

static void chips_save() {
  const std::string fresh = emu_file("chips.new");
  FILE *f = fopen(fresh.c_str(), "w");
  if (!f) return;
  fprintf(f, "%d %d %d %lld\n", (int)pmu.percent, (int)pmu.usb, rtc.kept, rtc.off_s);
  if (fclose(f) == 0) rename(fresh.c_str(), emu_file("chips.txt").c_str());
}
void Rtc::wrote(int reg, int n) {
  if (reg != 4 || n != 7) return;
  tm t = {};
  t.tm_sec = un(r[4] & 0x7F), t.tm_min = un(r[5] & 0x7F), t.tm_hour = un(r[6] & 0x3F);
  t.tm_mday = un(r[7] & 0x3F), t.tm_mon = un(r[9] & 0x1F) - 1, t.tm_year = 100 + un(r[10]);
  off_s = timegm(&t) - emu_mac_us() / 1000000, kept = true;
  chips_save();
}
static void chips_begin() {
  FILE *f = fopen(emu_file("chips.txt").c_str(), "r");
  int percent, usb, kept;
  long long off;
  if (f && fscanf(f, "%d %d %d %lld", &percent, &usb, &kept, &off) == 4) pmu.percent = percent, pmu.usb = usb, rtc.kept = kept, rtc.off_s = off;
  if (f) fclose(f);
  pmu.r[0x18] = 0x08, pmu.r[0x30] = 0x01, pmu.r[0x80] = 0x1F, pmu.r[0x90] = 0x07, pmu.r[0x91] = 0x01, pmu.r[0x94] = 0x1C;
}

esp_err_t i2c_master_bus_add_device(i2c_master_bus_handle_t, const i2c_device_config_t *c, i2c_master_dev_handle_t *h) {
  switch (c->device_address) {
    case TP_ADDR: *h = &touch; break;
    case RTC_ADDR: *h = &rtc; break;
    case PMU_ADDR: *h = &pmu; break;
    case MIC_ADDR: *h = &mic; break;
    case IMU_ADDR: *h = &imu; break;
    default: return ESP_ERR_NOT_FOUND;
  }
  return ESP_OK;
}
esp_err_t i2c_master_transmit(i2c_master_dev_handle_t d, const uint8_t *b, size_t n, int) {
  std::lock_guard<std::mutex> l(d->m);
  for (size_t i = 1; i < n; i++) d->r[(b[0] + i - 1) & 255] = b[i];
  return d->wrote(b[0], (int)n - 1), ESP_OK;
}
esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t d, const uint8_t *b, size_t, uint8_t *out, size_t n, int) {
  const int at = b[0];
  std::lock_guard<std::mutex> l(d->m);
  d->before_read();
  for (size_t i = 0; i < n; i++) out[i] = d->r[(at + i) & 255];
  return ESP_OK;
}

static struct Panel {
  struct Seen { bool on; int level; float white; uint32_t bands; };
  std::mutex m;
  uint16_t px[LCD_W * LCD_H] = {};
  int row = 0, level = 0;
  bool awake = false, shown = false, te = false;
  uint32_t rev = 0, bands = 0;
  void command(uint8_t c, const uint8_t *d) {
    std::lock_guard<std::mutex> l(m);
    if (c == 0x2B) row = d[0] << 8 | d[1];
    else if (c == 0x51) level = d[0], rev++;
    else if (c == 0x28 || c == 0x29) shown = c == 0x29, rev++;
    else if (c == 0x10 || c == 0x11) awake = c == 0x11, te = false, rev++;
    else if (c == 0x35 || c == 0x34) te = c == 0x35;
  }
  void pixels(const void *b, size_t bytes) {
    std::lock_guard<std::mutex> l(m);
    const int rows = (int)min<size_t>(bytes / (LCD_W * 2), LCD_H - row);
    memcpy(px + row * LCD_W, b, rows * LCD_W * 2), row = (row + rows) % LCD_H, rev++, bands++;
  }
  bool copy(uint16_t *to, bool &lit, float &light, uint32_t &seen_rev) {
    std::lock_guard<std::mutex> l(m);
    if (seen_rev == rev) return false;
    memcpy(to, px, sizeof px), lit = awake && shown && level, light = level / 255.0f, seen_rev = rev;
    return true;
  }
  Seen seen() {
    std::lock_guard<std::mutex> l(m);
    double sum = 0;
    for (uint16_t v : px) v = v >> 8 | v << 8, sum += pow((v >> 11) / 31.0, 2.2) + pow((v >> 5 & 63) / 63.0, 2.2) + pow((v & 31) / 31.0, 2.2);
    return {awake && shown, level, (float)(sum / 3 / (LCD_W * LCD_H)), bands};
  }
  Panel() {
    std::thread([this] {
      for (auto at = std::chrono::steady_clock::now();;) {
        std::this_thread::sleep_until(at += std::chrono::microseconds(16667));
        bool on;
        { std::lock_guard<std::mutex> l(m); on = awake && te; }
        if (on) emu_raise(PIN_TE);
      }
    }).detach();
  }
} panel;

struct EmuSpi {
  int hz;
  std::deque<std::pair<spi_transaction_t *, int64_t>> q;
  int64_t end = 0;
};
esp_err_t spi_bus_add_device(int, const spi_device_interface_config_t *c, spi_device_handle_t *h) { return *h = new EmuSpi{c->clock_speed_hz, {}}, ESP_OK; }
esp_err_t spi_device_get_actual_freq(spi_device_handle_t h, int *khz) { return *khz = h->hz / 1000, ESP_OK; }
esp_err_t spi_device_polling_transmit(spi_device_handle_t, spi_transaction_t *t) {
  static const uint8_t none[4] = {};
  const uint8_t *d = t->flags & SPI_TRANS_USE_TXDATA ? t->tx_data : t->tx_buffer ? (const uint8_t *)t->tx_buffer : none;
  return panel.command(t->addr >> 8, d), ESP_OK;
}
esp_err_t spi_device_queue_trans(spi_device_handle_t h, spi_transaction_t *t, TickType_t) {
  panel.pixels(t->tx_buffer, t->length / 8);
  h->end = max(h->end, esp_timer_get_time()) + (int64_t)t->length * 1000000 / 4 / h->hz;
  return h->q.push_back({t, h->end}), ESP_OK;
}
esp_err_t spi_device_get_trans_result(spi_device_handle_t h, spi_transaction_t **t, TickType_t) {
  if (h->q.empty()) return ESP_ERR_TIMEOUT;
  const int64_t left = h->q.front().second - esp_timer_get_time();
  if (left > 0) std::this_thread::sleep_for(std::chrono::microseconds(left));
  return *t = h->q.front().first, h->q.pop_front(), ESP_OK;
}
