#pragma once
#include <Arduino.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <soc/gpio_struct.h>
#include "diag.h"
#include "../gfx/draw.h"

#define LCD_X0 22
#define PIN_SD0 4
#define PIN_SD1 5
#define PIN_SD2 6
#define PIN_SD3 7
#define PIN_SCLK 11
#define PIN_CS 12
#define PIN_RST 8
#define PIN_TE 13
#define TE_MS 20
#define BAND 32
#define BANDS ((LCD_H + BAND - 1) / BAND)

static spi_device_handle_t lcd;
static spi_device_handle_t lcd_pxs[2];
static bool lcd_px_slow;
static bool te_on = true;
static SemaphoreHandle_t te_sem;
static volatile uint32_t te_us, te_count;
static int te_missed;
static uint16_t *dma[2];
static uint32_t sent_hash[BANDS];
static uint8_t lcd_level = 200;
static uint32_t lcd_slept_ms;
static uint32_t lcd_out_ms;
static uint32_t f_paint_us, f_wait_us, f_te_us, f_sent;

static void IRAM_ATTR cs_low(spi_transaction_t *) { GPIO.out_w1tc = 1u << PIN_CS; }
static void IRAM_ATTR cs_high(spi_transaction_t *) { GPIO.out_w1ts = 1u << PIN_CS; }

static void lcd_cmd(uint8_t cmd, const uint8_t *data = nullptr, int n = 0) {
  spi_transaction_t t = {};
  t.cmd = 0x02, t.addr = (uint32_t)cmd << 8, t.length = n * 8;
  if (n) t.flags = SPI_TRANS_USE_TXDATA, memcpy(t.tx_data, data, n);
  if (spi_device_polling_transmit(lcd, &t) != ESP_OK) Serial.printf("display: command %02x failed\n", cmd);
}
static void lcd_cmd1(uint8_t cmd, uint8_t v) { lcd_cmd(cmd, &v, 1); }
static void lcd_rows(int y0, int y1) {
  static const uint8_t ca[4] = {LCD_X0 >> 8, LCD_X0 & 255, (LCD_X0 + LCD_W - 1) >> 8, (LCD_X0 + LCD_W - 1) & 255};
  const uint8_t pa[4] = {(uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1};
  lcd_cmd(0x2A, ca, 4), lcd_cmd(0x2B, pa, 4), lcd_cmd(0x2C);
}

static void lcd_regs() {
  lcd_cmd1(0xFE, 0x00), lcd_cmd1(0xC4, 0x80);
  lcd_cmd1(0x3A, 0x55), lcd_cmd1(0x53, 0x20);
  lcd_cmd1(0x63, 0xFF);
  lcd_cmd1(0x36, 0x00), lcd_cmd(0x20), lcd_cmd(0x38);
  lcd_cmd1(0x35, 0x00);
  lcd_cmd1(0x51, lcd_level);
}
static void IRAM_ATTR te_isr() {
  const uint32_t now = micros();
  if (now - te_us < 5000) return;
  te_us = now, te_count = te_count + 1;
  BaseType_t woke = pdFALSE;
  xSemaphoreGiveFromISR(te_sem, &woke);
  if (woke) portYIELD_FROM_ISR();
}
static void lcd_wait_te() {
  if (!te_on || te_missed >= 3) return;
  const Stage was = mark(S_TE);
  const uint32_t t0 = micros();
  if (t0 - te_us > 300) {
    xSemaphoreTake(te_sem, 0);
    if (xSemaphoreTake(te_sem, pdMS_TO_TICKS(TE_MS)) == pdTRUE) te_missed = 0;
    else if (++te_missed == 3) Serial.println("display: no TE from the panel, frames go without it");
  }
  f_te_us += micros() - t0;
  mark(was);
}
static void lcd_brightness(uint8_t v) { lcd_level = v, lcd_cmd1(0x51, v); }
static void lcd_dim(uint8_t v) { lcd_cmd1(0x51, v); }

static void lcd_sleep() {
  if (lcd_slept_ms) return;
  lcd_cmd(0x28), lcd_cmd(0x10), lcd_slept_ms = millis() | 1, lcd_out_ms = 0;
}
static bool lcd_wake() {
  if (!lcd_slept_ms) return true;
  if (!lcd_out_ms) {
    if (millis() - lcd_slept_ms >= 125) lcd_cmd(0x11), lcd_out_ms = millis() | 1;
    return false;
  }
  if ((int32_t)(millis() - lcd_out_ms) < 7) return false;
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
  lcd_cmd(0x11), delay(120);
  lcd_regs();
  lcd_cmd(0x29);
  te_sem = xSemaphoreCreateBinary();
  pinMode(PIN_TE, INPUT);
  attachInterrupt(PIN_TE, te_isr, RISING);
  return true;
}

#pragma GCC push_options
#pragma GCC optimize("O2")
static uint32_t band_hash(const uint16_t *band, int rows) {
  const uint32_t *p = (const uint32_t *)band;
  uint32_t a = 2166136261u, b = 0x9E3779B9u, c = 0x85EBCA6Bu, d = 0xC2B2AE35u;
  const int n = rows * LCD_W / 2;
  int i = 0;
  for (; i + 4 <= n; i += 4)
    a = (a ^ p[i]) * 16777619u, b = (b ^ p[i + 1]) * 16777619u, c = (c ^ p[i + 2]) * 16777619u, d = (d ^ p[i + 3]) * 16777619u;
  for (; i < n; i++) a = (a ^ p[i]) * 16777619u;
  return ((a * 31 + b) * 31 + c) * 31 + d | 1;
}
#pragma GCC pop_options

static uint16_t *lcd_shot;
static bool lcd_shot_all;
static void lcd_frame(void (*paint)()) {
  const spi_device_handle_t lcd_px = lcd_pxs[lcd_px_slow];
  spi_transaction_t t[2];
  int k = 0, busy = 0;
  bool run = false;
  f_paint_us = f_wait_us = f_te_us = f_sent = 0;
  auto wait = [&](int left) {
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
    wait(1);
    fb = dma[k];
    const uint32_t t0 = micros();
    paint();
    const uint32_t h = band_hash(fb, rows);
    if (lcd_shot && (lcd_shot_all || h != sent_hash[b])) memcpy(lcd_shot + clip0 * LCD_W, fb, rows * LCD_W * 2);
    f_paint_us += micros() - t0;
    if (h == sent_hash[b]) {
      run = false;
      continue;
    }
    if (!f_sent) lcd_wait_te();
    if (!run) wait(0), lcd_rows(clip0, LCD_H - 1);
    t[k] = {};
    t[k].cmd = 0x32, t[k].addr = 0x003C00, t[k].flags = SPI_TRANS_MODE_QIO;
    t[k].length = rows * LCD_W * 16, t[k].tx_buffer = fb;
    spi_device_queue_trans(lcd_px, &t[k], portMAX_DELAY);
    busy++, k ^= 1, sent_hash[b] = h, run = true, f_sent++;
  }
  wait(0), lcd_shot_all = false;
}
