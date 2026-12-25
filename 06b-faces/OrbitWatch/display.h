// display.h — the AMOLED 2.06's panel (CO5300, QSPI) and drawing into a frame in PSRAM.
// The panel: 410 x 502, held tall; its first column is 22. Commands go on one line (0x02, the command in the address),
// pixels on four (0x32, RAMWR continue 0x3C in the address). The frame is RGB565, byte-swapped as the panel wants.
//
// A frame is drawn in bands of 32 rows, as PopkaStudio does: lcd_frame(paint) calls paint() once for each band with
// the drawing clipped to it, into a buffer in the internal memory (fast; no frame in PSRAM to fill, read and copy).
// A band the same as when it was last sent (its hash) is not sent; one that changed goes by DMA while the next band
// is drawn into the other buffer. (One SPI transfer is at most 32 KB on the S3: a band is 26 KB.)
// The first band of a frame waits for the panel's TE (GPIO13: it rises in the pause between two passes over the glass),
// as PopkaStudio's do. No TE three times in a row: not waited for until the panel wakes again.
// paint() must only draw (it runs 16 times a frame).
#pragma once
#include <Arduino.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <soc/gpio_struct.h>
#include "diag.h"
#include "fonts.h"

#define LCD_W 410
#define LCD_H 502
#define LCD_X0 22
#define PIN_SD0 4
#define PIN_SD1 5
#define PIN_SD2 6
#define PIN_SD3 7
#define PIN_SCLK 11
#define PIN_CS 12
#define PIN_RST 8
#define PIN_TE 13
#define TE_MS 20                           // a pass is 16.7 ms: no TE this long is a miss
#define BAND 32                            // rows in one transfer
#define BANDS ((LCD_H + BAND - 1) / BAND)

static spi_device_handle_t lcd;            // commands at 40 MHz (the panel's own)
static spi_device_handle_t lcd_pxs[2];     // pixels: at 80 MHz (as PopkaStudio) and at 40 (to compare: lcd_px_slow)
static bool lcd_px_slow;
static bool te_on = true;                  // frames wait for TE
static SemaphoreHandle_t te_sem;
static volatile uint32_t te_us, te_count;  // the last rise, µs; how many
static int te_missed;                      // in a row
static uint16_t *dma[2];                   // two bands: one drawn while the other goes out (DMA memory)
static uint16_t *fb;                       // the band being drawn: row j is fb + (j - clip0) * LCD_W
static int clip0, clip1;                   // its rows: clip0 <= j < clip1
static uint32_t sent_hash[BANDS];          // each band as it was last sent (0: not yet)
static uint8_t lcd_level = 200;            // the brightness, 0..255
static uint32_t lcd_slept_ms;              // when the panel was put to sleep (0: awake)
static uint32_t lcd_out_ms;                // waking: when Sleep Out was sent (0: not yet)
static uint32_t f_paint_us, f_wait_us, f_te_us, f_sent;  // the last frame: drawing, waiting for the bus, for TE; bands sent

static inline uint16_t rgb(uint32_t c) {  // 0xRRGGBB → swapped RGB565
  const uint16_t v = ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
  return (v >> 8) | (v << 8);
}

static void IRAM_ATTR cs_low(spi_transaction_t *) { GPIO.out_w1tc = 1u << PIN_CS; }
static void IRAM_ATTR cs_high(spi_transaction_t *) { GPIO.out_w1ts = 1u << PIN_CS; }

// A command with up to 4 bytes: on one line, done when it returns
static void lcd_cmd(uint8_t cmd, const uint8_t *data = nullptr, int n = 0) {
  spi_transaction_t t = {};
  t.cmd = 0x02, t.addr = (uint32_t)cmd << 8, t.length = n * 8;
  if (n) t.flags = SPI_TRANS_USE_TXDATA, memcpy(t.tx_data, data, n);
  if (spi_device_polling_transmit(lcd, &t) != ESP_OK) Serial.printf("display: command %02x failed\n", cmd);
}
static void lcd_cmd1(uint8_t cmd, uint8_t v) { lcd_cmd(cmd, &v, 1); }
static void lcd_rows(int y0, int y1) {  // the window: rows y0..y1, every column; then RAMWR
  static const uint8_t ca[4] = {LCD_X0 >> 8, LCD_X0 & 255, (LCD_X0 + LCD_W - 1) >> 8, (LCD_X0 + LCD_W - 1) & 255};
  const uint8_t pa[4] = {(uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1};
  lcd_cmd(0x2A, ca, 4), lcd_cmd(0x2B, pa, 4), lcd_cmd(0x2C);
}

// The panel's settings: at the start and after every Sleep Out (it loads its defaults then — the datasheet)
static void lcd_regs() {
  lcd_cmd1(0xFE, 0x00), lcd_cmd1(0xC4, 0x80);         // command page 0; SPI mode
  lcd_cmd1(0x3A, 0x55), lcd_cmd1(0x53, 0x20);         // 16 bits a pixel; brightness by 0x51
  lcd_cmd1(0x63, 0xFF);                               // the high brightness ceiling
  lcd_cmd1(0x36, 0x00), lcd_cmd(0x20), lcd_cmd(0x38); // no turn, no inversion, idle off
  lcd_cmd1(0x35, 0x00);                               // TE on
  lcd_cmd1(0x51, lcd_level);
}
static void IRAM_ATTR te_isr() {
  const uint32_t now = micros();
  if (now - te_us < 5000) return;  // (passes are 16-17 ms apart: a glitch on the line — PopkaStudio saw them)
  te_us = now, te_count = te_count + 1;
  BaseType_t woke = pdFALSE;
  xSemaphoreGiveFromISR(te_sem, &woke);
  if (woke) portYIELD_FROM_ISR();
}
static void lcd_wait_te() {
  if (!te_on || te_missed >= 3) return;
  const Stage was = mark(S_TE);
  const uint32_t t0 = micros();
  if (t0 - te_us > 300) {  // (else the pause has only just begun: go)
    xSemaphoreTake(te_sem, 0);  // (an old one)
    if (xSemaphoreTake(te_sem, pdMS_TO_TICKS(TE_MS)) == pdTRUE) te_missed = 0;
    else if (++te_missed == 3) Serial.println("display: no TE from the panel, frames go without it");
  }
  f_te_us += micros() - t0;
  mark(was);
}
static void lcd_brightness(uint8_t v) { lcd_level = v, lcd_cmd1(0x51, v); }
static void lcd_dim(uint8_t v) { lcd_cmd1(0x51, v); }  // for a moment (a fade): lcd_level stays

// Asleep: Sleep In stops the panel's DC/DC, oscillator and scan (Display Off alone leaves ~2.5 mA: PopkaStudio's
// measure); its memory keeps the picture. Awake: Sleep Out no sooner than 120 ms after Sleep In, 5 ms before the next
// command (the datasheet), the settings again, Display On — dark. The waits are loop()'s turns, not delays
static void lcd_sleep() {
  if (lcd_slept_ms) return;
  lcd_cmd(0x28), lcd_cmd(0x10), lcd_slept_ms = millis() | 1, lcd_out_ms = 0;
}
static bool lcd_wake() {  // called every loop until true: the panel is awake
  if (!lcd_slept_ms) return true;
  if (!lcd_out_ms) {
    if (millis() - lcd_slept_ms >= 125) lcd_cmd(0x11), lcd_out_ms = millis() | 1;
    return false;
  }
  if ((int32_t)(millis() - lcd_out_ms) < 7) return false;
  // (dark till the caller has drawn: its memory is sent again, then lcd_dim(lcd_level))
  lcd_regs(), lcd_cmd1(0x51, 0), lcd_cmd(0x29), lcd_slept_ms = 0, te_missed = 0;
  memset(sent_hash, 0, sizeof sent_hash);
  return true;
}

static bool lcd_begin() {
  for (auto &b : dma) b = (uint16_t *)heap_caps_malloc(LCD_W * BAND * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  if (!dma[0] || !dma[1]) return Serial.println("display: no memory"), false;
  spi_bus_config_t bus = {};
  bus.mosi_io_num = PIN_SD0, bus.miso_io_num = PIN_SD1, bus.quadwp_io_num = PIN_SD2, bus.quadhd_io_num = PIN_SD3;
  bus.sclk_io_num = PIN_SCLK;
  bus.data4_io_num = bus.data5_io_num = bus.data6_io_num = bus.data7_io_num = -1;
  bus.max_transfer_sz = LCD_W * BAND * 2;
  bus.flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_QUAD;
  // Two devices on the one CS pin, driven by hand around each transfer (a pin can be only one device's CS)
  spi_device_interface_config_t dev = {};
  dev.command_bits = 8, dev.address_bits = 24, dev.mode = 0, dev.spics_io_num = -1, dev.flags = SPI_DEVICE_HALFDUPLEX;
  dev.pre_cb = cs_low, dev.post_cb = cs_high;
  pinMode(PIN_CS, OUTPUT), digitalWrite(PIN_CS, 1);
  if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return Serial.println("display: SPI failed"), false;
  dev.clock_speed_hz = 40000000, dev.queue_size = 1;
  if (spi_bus_add_device(SPI2_HOST, &dev, &lcd) != ESP_OK) return Serial.println("display: SPI failed"), false;
  dev.queue_size = 2;
  int khz[3] = {};
  spi_device_get_actual_freq(lcd, &khz[2]);
  for (int i = 0; i < 2; i++) {
    dev.clock_speed_hz = i ? 40000000 : 80000000;
    if (spi_bus_add_device(SPI2_HOST, &dev, &lcd_pxs[i]) != ESP_OK) return Serial.println("display: SPI failed"), false;
    spi_device_get_actual_freq(lcd_pxs[i], &khz[i]);
  }
  Serial.printf("display: SPI %d kHz commands, %d kHz pixels (or %d)\n", khz[2], khz[0], khz[1]);
  pinMode(PIN_RST, OUTPUT);
  digitalWrite(PIN_RST, 1), delay(10), digitalWrite(PIN_RST, 0), delay(120), digitalWrite(PIN_RST, 1), delay(120);
  lcd_cmd(0x11), delay(120);  // sleep out
  lcd_regs();
  lcd_cmd(0x29);              // on (its memory is filled by the first lcd_frame)
  te_sem = xSemaphoreCreateBinary();
  pinMode(PIN_TE, INPUT);
  attachInterrupt(PIN_TE, te_isr, RISING);
  return true;
}

// A band's hash (never 0): four chains side by side (one chain waits for each multiply: ~4x slower), then mixed
static uint32_t band_hash(const uint16_t *band, int rows) {
  const uint32_t *p = (const uint32_t *)band;
  uint32_t a = 2166136261u, b = 0x9E3779B9u, c = 0x85EBCA6Bu, d = 0xC2B2AE35u;
  const int n = rows * LCD_W / 2;
  int i = 0;
  for (; i + 4 <= n; i += 4)
    a = (a ^ p[i]) * 16777619u, b = (b ^ p[i + 1]) * 16777619u, c = (c ^ p[i + 2]) * 16777619u, d = (d ^ p[i + 3]) * 16777619u;
  for (; i < n; i++) a = (a ^ p[i]) * 16777619u;  // (the last band: 22 rows, not a multiple of 4 words)
  return ((a * 31 + b) * 31 + c) * 31 + d | 1;
}

// A frame: paint() for each band; what changed goes to the panel
static void lcd_frame(void (*paint)()) {
  const spi_device_handle_t lcd_px = lcd_pxs[lcd_px_slow];
  spi_transaction_t t[2];
  int k = 0, busy = 0;
  bool run = false;  // the band before was sent: this one follows it in the same window
  f_paint_us = f_wait_us = f_te_us = f_sent = 0;
  auto wait = [&](int left) {  // until no more than `left` transfers are on their way
    spi_transaction_t *r;
    const Stage was = mark(S_SPI);
    const uint32_t t0 = micros();
    for (; busy > left; busy--) spi_device_get_trans_result(lcd_px, &r, portMAX_DELAY);
    f_wait_us += micros() - t0;
    mark(was);
  };
  for (int b = 0; b < BANDS; b++) {
    clip0 = b * BAND, clip1 = min(LCD_H, clip0 + BAND);
    const int rows = clip1 - clip0;
    wait(1);  // (the buffer about to be drawn into is free)
    fb = dma[k];
    const uint32_t t0 = micros();
    paint();
    const uint32_t h = band_hash(fb, rows);
    f_paint_us += micros() - t0;
    if (h == sent_hash[b]) {
      run = false;
      continue;
    }
    if (!f_sent) lcd_wait_te();
    if (!run) wait(0), lcd_rows(clip0, LCD_H - 1);  // (commands only once the pixels before them are out)
    t[k] = {};
    t[k].cmd = 0x32, t[k].addr = 0x003C00, t[k].flags = SPI_TRANS_MODE_QIO;
    t[k].length = rows * LCD_W * 16, t[k].tx_buffer = fb;
    spi_device_queue_trans(lcd_px, &t[k], portMAX_DELAY);
    busy++, k ^= 1, sent_hash[b] = h, run = true, f_sent++;
  }
  wait(0);
}

// ---------- Drawing (into the band: everything clipped to clip0..clip1) ----------
static int draw_dx;  // everything below is drawn this much to the right (a screen sliding sideways); 0 but for that
#define ROW(j) (fb + ((j) - clip0) * LCD_W)
static inline uint16_t blend(uint16_t bg, uint16_t fg, int a) {  // swapped RGB565, a 0..16
  bg = (bg >> 8) | (bg << 8), fg = (fg >> 8) | (fg << 8);
  const int r = ((bg >> 11) * (16 - a) + (fg >> 11) * a) >> 4;
  const int g = (((bg >> 5) & 63) * (16 - a) + ((fg >> 5) & 63) * a) >> 4;
  const int b = ((bg & 31) * (16 - a) + (fg & 31) * a) >> 4;
  const uint16_t v = r << 11 | g << 5 | b;
  return (v >> 8) | (v << 8);
}
static inline void cover(uint16_t *p, uint16_t v, float cov) {  // a pixel covered by cov (0..1)
  if (cov >= 1) *p = v;
  else if (cov > 0) *p = blend(*p, v, (int)(cov * 16));
}
static void fill(uint32_t c) {  // the whole band
  const uint16_t v = rgb(c);
  const int n = (clip1 - clip0) * LCD_W;
  if ((v >> 8) == (v & 255)) return (void)memset(fb, v & 255, n * 2);  // (black, white: memset — the fastest there is)
  const uint32_t w = v * 0x10001u;
  uint32_t *p = (uint32_t *)fb;
  for (int i = 0; i < n / 2; i += 2) p[i] = w, p[i + 1] = w;
}
static void hline(uint16_t *row, int x0, int x1, uint16_t v) {  // x0 <= x < x1
  x0 = max(0, x0), x1 = min(LCD_W, x1);
  if (x0 < x1 && (x0 & 1)) row[x0++] = v;  // (then 2 pixels at a time)
  const uint32_t w = v * 0x10001u;
  for (; x0 + 8 <= x1; x0 += 8) {
    uint32_t *p = (uint32_t *)(row + x0);
    p[0] = w, p[1] = w, p[2] = w, p[3] = w;
  }
  for (; x0 < x1; x0++) row[x0] = v;
}
// A rounded rectangle (r: the corners), anti-aliased. Each row: where the corners' circle covers fully is worked out
// once (a root a row), that span is one fill; only the few pixels on its rim are covered pixel by pixel
static void rrect(int x, int y, int w, int h, int r, uint32_t c) {
  const uint16_t v = rgb(c);
  x += draw_dx, r = min(r, min(w, h) / 2);
  const float cl = x + r, cr = x + w - r, ro = r + 0.5f, ri = r - 0.5f;  // the corners' centres (x); outer, inner
  for (int j = max(clip0, y); j < min(clip1, y + h); j++) {
    const float fy = j + 0.5f, dy = fy < y + r ? y + r - fy : fy > y + h - r ? fy - (y + h - r) : 0;
    uint16_t *row = ROW(j);
    if (dy == 0) {  // between the corners: the whole width
      hline(row, x, x + w, v);
      continue;
    }
    const float eo = sqrtf(fmaxf(0, ro * ro - dy * dy)), ei = dy < ri ? sqrtf(ri * ri - dy * dy) : -1;
    const int lo = max(0, (int)floorf(cl - eo)), hi = min(LCD_W, (int)ceilf(cr + eo));
    // fully covered: the pixels whose centre is within ei of a centre (none when ei < 0)
    const int f0 = ei < 0 ? hi : max(lo, (int)ceilf(cl - ei - 0.5f)), f1 = ei < 0 ? hi : min(hi, (int)floorf(cr + ei - 0.5f) + 1);
    for (int i = lo; i < hi; i++) {
      if (i == f0 && f0 < f1) {
        hline(row, f0, f1, v);
        i = f1 - 1;
        continue;
      }
      const float fx = i + 0.5f, dx = fx < cl ? cl - fx : fx > cr ? fx - cr : 0;
      cover(row + i, v, ro - sqrtf(dx * dx + dy * dy));
    }
  }
}
static void circle(int cx, int cy, int r, uint32_t c) { rrect(cx - r, cy - r, 2 * r, 2 * r, r, c); }
static void ring(int cx, int cy, int r, int w, uint32_t c, uint32_t bg) { circle(cx, cy, r, c), circle(cx, cy, r - w, bg); }

static int text_w(const Font &f, const char *s) {
  int w = 0;
  for (; *s; s++) {
    const uint8_t ch = *s;
    if (ch >= f.first && ch <= f.last) w += f.g[ch - f.first].adv;
  }
  return w;
}
enum { LEFT, CENTER, RIGHT };
// Words with the middle of their capitals at y (align by x)
static void text(const Font &f, const char *s, int x, int y, uint32_t c, int align = CENTER) {
  const int top = y - f.base + f.cap / 2;
  const int j0 = max(0, clip0 - top), j1 = min((int)f.h, clip1 - top);
  if (j0 >= j1) return;  // (not in this band)
  const uint16_t v = rgb(c);
  x += draw_dx;
  int px = align == LEFT ? x : x - text_w(f, s) / (align == CENTER ? 2 : 1);
  for (; *s; s++) {
    const uint8_t ch = *s;
    if (ch < f.first || ch > f.last) continue;
    const Glyph &g = f.g[ch - f.first];
    const int gx = px + g.dx, i0 = max(0, -gx), i1 = min((int)g.w, LCD_W - gx);
    for (int j = j0; j < j1; j++) {
      uint16_t *row = ROW(top + j) + gx;
      const uint8_t *bits = f.bits + g.at;
      for (int i = i0, k = j * g.w + i0; i < i1; i++, k++) {
        const uint8_t b = bits[k >> 1];
        if (!b && !(k & 1) && i + 1 < i1) {  // (both pixels of the byte empty: most of a glyph's box)
          i++, k++;
          continue;
        }
        const int a = k & 1 ? b & 15 : b >> 4;
        if (a) row[i] = a == 15 ? v : blend(row[i], v, a + 1);
      }
    }
    px += g.adv;
  }
}
// A thick line with round ends (hw: half its width). By the distance's square: only the rim's pixels need a root
static void stroke(float x0, float y0, float x1, float y1, float hw, uint32_t c) {
  x0 += draw_dx, x1 += draw_dx;
  const uint16_t v = rgb(c);
  const int xa = max(0, (int)(fminf(x0, x1) - hw - 1)), xb = min(LCD_W - 1, (int)(fmaxf(x0, x1) + hw + 1));
  const int ya = max(clip0, (int)(fminf(y0, y1) - hw - 1)), yb = min(clip1 - 1, (int)(fmaxf(y0, y1) + hw + 1));
  const float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy, m = l2 > 0 ? 1 / l2 : 0;
  const float out2 = (hw + 0.5f) * (hw + 0.5f), in2 = hw > 0.5f ? (hw - 0.5f) * (hw - 0.5f) : 0;
  for (int j = ya; j <= yb; j++) {
    uint16_t *row = ROW(j);
    const float py = j + 0.5f - y0;
    for (int i = xa; i <= xb; i++) {
      const float px = i + 0.5f - x0;
      float t = (px * dx + py * dy) * m;
      t = t < 0 ? 0 : t > 1 ? 1 : t;
      const float ex = px - dx * t, ey = py - dy * t, d2 = ex * ex + ey * ey;
      if (d2 >= out2) continue;
      if (d2 <= in2) row[i] = v;
      else cover(row + i, v, hw + 0.5f - sqrtf(d2));
    }
  }
}
