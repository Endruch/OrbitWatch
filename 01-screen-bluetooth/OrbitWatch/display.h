// display.h — the AMOLED 2.06's panel (CO5300, QSPI) and drawing into a frame in PSRAM.
// The panel: 410 x 502, held tall; its first column is 22. Commands go on one line (0x02, the command in the address),
// pixels on four (0x32, RAMWR continue 0x3C in the address). The frame is RGB565, byte-swapped as the panel wants.
#pragma once
#include <Arduino.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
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
#define CHUNK_ROWS 32  // (one transfer: up to 32 KB — the S3's SPI limit)

static spi_device_handle_t lcd;
static uint16_t *fb;      // the frame (PSRAM), swapped RGB565
static uint16_t *chunk;   // DMA memory: rows of the frame on their way

static inline uint16_t rgb(uint32_t c) {  // 0xRRGGBB → swapped RGB565
  const uint16_t v = ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
  return (v >> 8) | (v << 8);
}

static void lcd_tx(uint8_t cmd, const uint8_t *data, int n, bool pixels = false) {
  spi_transaction_t t = {};
  t.cmd = pixels ? 0x32 : 0x02;
  t.addr = pixels ? 0x003C00 : (uint32_t)cmd << 8;
  t.flags = pixels ? SPI_TRANS_MODE_QIO : 0;
  t.length = n * 8;
  t.tx_buffer = n ? data : nullptr;
  const esp_err_t e = spi_device_polling_transmit(lcd, &t);
  if (e != ESP_OK) Serial.printf("display: tx %02x %d bytes failed %d\n", cmd, n, e);
}
static void lcd_cmd(uint8_t cmd, int v = -1) {
  const uint8_t d = v;
  lcd_tx(cmd, &d, v >= 0 ? 1 : 0);
}

static bool lcd_begin() {
  fb = (uint16_t *)heap_caps_malloc(LCD_W * LCD_H * 2, MALLOC_CAP_SPIRAM);
  chunk = (uint16_t *)heap_caps_malloc(LCD_W * CHUNK_ROWS * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  Serial.printf("display: fb %p chunk %p\n", fb, chunk);
  if (!fb || !chunk) return false;
  spi_bus_config_t bus = {};
  bus.mosi_io_num = PIN_SD0, bus.miso_io_num = PIN_SD1, bus.quadwp_io_num = PIN_SD2, bus.quadhd_io_num = PIN_SD3;
  bus.sclk_io_num = PIN_SCLK;
  bus.data4_io_num = bus.data5_io_num = bus.data6_io_num = bus.data7_io_num = -1;
  bus.max_transfer_sz = LCD_W * CHUNK_ROWS * 2;
  bus.flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_QUAD;
  esp_err_t e = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
  Serial.printf("display: bus %d\n", e);
  if (e != ESP_OK) return false;
  spi_device_interface_config_t dev = {};
  dev.command_bits = 8, dev.address_bits = 24, dev.mode = 0;
  dev.clock_speed_hz = 40000000, dev.spics_io_num = PIN_CS, dev.queue_size = 1, dev.flags = SPI_DEVICE_HALFDUPLEX;
  e = spi_bus_add_device(SPI2_HOST, &dev, &lcd);
  Serial.printf("display: device %d\n", e);
  if (e != ESP_OK) return false;
  pinMode(PIN_RST, OUTPUT);
  digitalWrite(PIN_RST, 1), delay(10), digitalWrite(PIN_RST, 0), delay(120), digitalWrite(PIN_RST, 1), delay(120);
  lcd_cmd(0x11), delay(120);  // sleep out
  lcd_cmd(0xFE, 0x00), lcd_cmd(0xC4, 0x80), lcd_cmd(0x3A, 0x55), lcd_cmd(0x53, 0x20), lcd_cmd(0x63, 0xFF);
  lcd_cmd(0x36, 0x00), lcd_cmd(0x20), lcd_cmd(0x38);
  const uint8_t ca[4] = {LCD_X0 >> 8, LCD_X0 & 255, (LCD_X0 + LCD_W - 1) >> 8, (LCD_X0 + LCD_W - 1) & 255};
  const uint8_t pa[4] = {0, 0, (LCD_H - 1) >> 8, (LCD_H - 1) & 255};
  lcd_tx(0x2A, ca, 4), lcd_tx(0x2B, pa, 4);
  memset(fb, 0, LCD_W * LCD_H * 2);
  lcd_cmd(0x29);        // display on
  lcd_cmd(0x51, 200);   // brightness
  return true;
}

static void lcd_show() {  // the whole frame to the panel (~30 ms)
  lcd_tx(0x2C, nullptr, 0);
  for (int y = 0; y < LCD_H; y += CHUNK_ROWS) {
    const int rows = min(CHUNK_ROWS, LCD_H - y);
    memcpy(chunk, fb + y * LCD_W, rows * LCD_W * 2);
    lcd_tx(0, (const uint8_t *)chunk, rows * LCD_W * 2, true);
  }
}
static void lcd_brightness(uint8_t v) { lcd_cmd(0x51, v); }

// ---------- Drawing ----------
static inline uint16_t blend(uint16_t bg, uint16_t fg, int a) {  // swapped RGB565, a 0..16
  bg = (bg >> 8) | (bg << 8), fg = (fg >> 8) | (fg << 8);
  const int r = ((bg >> 11) * (16 - a) + (fg >> 11) * a) >> 4;
  const int g = (((bg >> 5) & 63) * (16 - a) + ((fg >> 5) & 63) * a) >> 4;
  const int b = ((bg & 31) * (16 - a) + (fg & 31) * a) >> 4;
  const uint16_t v = r << 11 | g << 5 | b;
  return (v >> 8) | (v << 8);
}
static void fill(uint32_t c) {
  const uint16_t v = rgb(c);
  for (int i = 0; i < LCD_W * LCD_H; i++) fb[i] = v;
}
// A rounded rectangle (r — the corners), anti-aliased
static void rrect(int x, int y, int w, int h, int r, uint32_t c) {
  const uint16_t v = rgb(c);
  r = min(r, min(w, h) / 2);
  for (int j = max(0, y); j < min(LCD_H, y + h); j++) {
    for (int i = max(0, x); i < min(LCD_W, x + w); i++) {
      const float cx = i + 0.5f < x + r ? x + r : i + 0.5f > x + w - r ? x + w - r : i + 0.5f;
      const float cy = j + 0.5f < y + r ? y + r : j + 0.5f > y + h - r ? y + h - r : j + 0.5f;
      const float dx = i + 0.5f - cx, dy = j + 0.5f - cy, d = sqrtf(dx * dx + dy * dy);
      const float cov = r + 0.5f - d;
      if (cov >= 1) fb[j * LCD_W + i] = v;
      else if (cov > 0) fb[j * LCD_W + i] = blend(fb[j * LCD_W + i], v, (int)(cov * 16));
    }
  }
}
static void circle(int cx, int cy, int r, uint32_t c) { rrect(cx - r, cy - r, 2 * r, 2 * r, r, c); }
static void ring(int cx, int cy, int r, int w, uint32_t c, uint32_t bg) { circle(cx, cy, r, c), circle(cx, cy, r - w, bg); }

static int text_w(const Font &f, const char *s) {
  int w = 0;
  for (; *s; s++)
    if ((uint8_t)*s >= f.first && (uint8_t)*s <= f.last) w += f.g[*s - f.first].adv;
  return w;
}
enum { LEFT, CENTER, RIGHT };
// Words with their middle of capitals at y (align by x)
static void text(const Font &f, const char *s, int x, int y, uint32_t c, int align = CENTER) {
  const uint16_t v = rgb(c);
  const int w = text_w(f, s);
  int px = align == CENTER ? x - w / 2 : align == RIGHT ? x - w : x;
  const int top = y - f.base + (int)(f.base * 0.36f);
  for (; *s; s++) {
    const uint8_t ch = *s;
    if (ch < f.first || ch > f.last) continue;
    const Glyph &g = f.g[ch - f.first];
    for (int j = 0; j < f.h; j++) {
      const int yy = top + j;
      if (yy < 0 || yy >= LCD_H) continue;
      for (int i = 0; i < g.w; i++) {
        const int xx = px + g.dx + i;
        if (xx < 0 || xx >= LCD_W) continue;
        const int k = j * g.w + i;
        const uint8_t b = f.bits[g.at + k / 2];
        const int a = k & 1 ? b & 15 : b >> 4;
        if (a) fb[yy * LCD_W + xx] = a == 15 ? v : blend(fb[yy * LCD_W + xx], v, a + 1);
      }
    }
    px += g.adv;
  }
}
// A check mark: two strokes
static void stroke(float x0, float y0, float x1, float y1, float hw, uint32_t c) {
  const uint16_t v = rgb(c);
  const int xa = max(0, (int)(fminf(x0, x1) - hw - 1)), xb = min(LCD_W - 1, (int)(fmaxf(x0, x1) + hw + 1));
  const int ya = max(0, (int)(fminf(y0, y1) - hw - 1)), yb = min(LCD_H - 1, (int)(fmaxf(y0, y1) + hw + 1));
  const float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
  for (int j = ya; j <= yb; j++)
    for (int i = xa; i <= xb; i++) {
      float t = ((i + 0.5f - x0) * dx + (j + 0.5f - y0) * dy) / l2;
      t = t < 0 ? 0 : t > 1 ? 1 : t;
      const float ex = i + 0.5f - (x0 + dx * t), ey = j + 0.5f - (y0 + dy * t);
      const float cov = hw + 0.5f - sqrtf(ex * ex + ey * ey);
      if (cov >= 1) fb[j * LCD_W + i] = v;
      else if (cov > 0) fb[j * LCD_W + i] = blend(fb[j * LCD_W + i], v, (int)(cov * 16));
    }
}
