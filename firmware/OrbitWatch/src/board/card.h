#pragma once
#include <Arduino.h>
#include <time.h>
#include <esp_heap_caps.h>
#ifndef ORBIT_HOST
#include <sys/stat.h>
#include <driver/sdspi_host.h>
#include <driver/spi_master.h>
#include <esp_vfs_fat.h>
#include <sdmmc_cmd.h>
#endif

#define PIN_SD_MOSI 1
#define PIN_SD_CLK 2
#define PIN_SD_MISO 3
#define PIN_SD_CS 17
#define CARD_BUF (32 * 1024)
#define CARD_EVERY_MS 60000
#define CARD_HEAD "time,up_ms,event,percent,mv,usb,charging,screen,view,cpu_fast_pct,phone,brightness,detail\n"

static char *card_buf;
static size_t card_n;
static uint32_t card_lost;
static bool card_on;
static char card_name[40];

#ifdef ORBIT_HOST
static void card_lock() {}
static void card_unlock() {}
static void card_flush() {}
static bool card_open() { return true; }
static volatile uint8_t card_trouble;
#else
static SemaphoreHandle_t card_mx;
static TaskHandle_t card_task_h;
static volatile uint8_t card_trouble;
static sdmmc_card_t *card_dev;
static void card_lock() { xSemaphoreTake(card_mx, portMAX_DELAY); }
static void card_unlock() { xSemaphoreGive(card_mx); }

static bool card_mount() {
  if (card_dev) return true;
  static bool bus;
  if (!bus) {
    spi_bus_config_t b = {};
    b.mosi_io_num = PIN_SD_MOSI, b.miso_io_num = PIN_SD_MISO, b.sclk_io_num = PIN_SD_CLK, b.quadwp_io_num = b.quadhd_io_num = -1;
    b.max_transfer_sz = 4096;
    if (spi_bus_initialize(SPI3_HOST, &b, SPI_DMA_CH_AUTO) != ESP_OK) return false;
    gpio_pullup_en((gpio_num_t)PIN_SD_MISO), gpio_pullup_en((gpio_num_t)PIN_SD_MOSI);
    bus = true;
  }
  sdmmc_host_t host = SDSPI_HOST_DEFAULT();
  host.slot = SPI3_HOST;
  sdspi_device_config_t dev = SDSPI_DEVICE_CONFIG_DEFAULT();
  dev.gpio_cs = (gpio_num_t)PIN_SD_CS, dev.host_id = SPI3_HOST;
  esp_vfs_fat_sdmmc_mount_config_t m = {};
  m.max_files = 2;
  const esp_err_t e = esp_vfs_fat_sdspi_mount("/sd", &host, &dev, &m, &card_dev);
  if (e != ESP_OK) card_dev = nullptr;
  Serial.printf("card: %s\n", e == ESP_OK ? "opened" : esp_err_to_name(e));
  return e == ESP_OK;
}
static void card_unmount() {
  if (card_dev) esp_vfs_fat_sdcard_unmount("/sd", card_dev), card_dev = nullptr;
}
static bool card_write(const char *b, size_t n) {
  struct stat s;
  const bool fresh = stat(card_name, &s) != 0;
  FILE *f = fopen(card_name, "a");
  if (!f) return false;
  bool ok = !fresh || fwrite(CARD_HEAD, 1, strlen(CARD_HEAD), f) == strlen(CARD_HEAD);
  ok = ok && fwrite(b, 1, n, f) == n;
  return fclose(f) == 0 && ok;
}
static void card_task(void *) {
  static char *out = (char *)heap_caps_malloc(CARD_BUF, MALLOC_CAP_SPIRAM);
  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(CARD_EVERY_MS));
    card_lock();
    const size_t n = card_n;
    const bool on = card_on;
    if (out) memcpy(out, card_buf, n);
    card_unlock();
    if (n && out) {
      const bool there = card_mount(), ok = there && card_write(out, n);
      card_trouble = !there ? 1 : !ok ? 2 : 0;
      if (there && !ok) card_unmount();
      if (ok) {
        card_lock();
        memmove(card_buf, card_buf + n, card_n - n), card_n -= n;
        card_unlock();
      }
      Serial.printf("card: %u bytes %s, stack left %u\n", (unsigned)n, ok ? "written" : "NOT written", (unsigned)uxTaskGetStackHighWaterMark(nullptr));
    }
    if (!on) card_unmount();
  }
}
static void card_flush() {
  if (card_task_h) xTaskNotifyGive(card_task_h);
}
static bool card_open() {
  if (!card_mx) card_mx = xSemaphoreCreateMutex();
  if (card_mx && !card_task_h) xTaskCreatePinnedToCore(card_task, "card", 6144, nullptr, 1, &card_task_h, 0);
  return card_mx && card_task_h;
}
#endif

static bool card_start() {
  if (!card_buf) card_buf = (char *)heap_caps_malloc(CARD_BUF, MALLOC_CAP_SPIRAM);
  if (!card_buf || !card_open()) return false;
  const time_t s = time(nullptr);
  tm t;
  gmtime_r(&s, &t);
  card_lock();
  snprintf(card_name, sizeof card_name, "/sd/orbit-%04d%02d%02d-%02d%02d%02d.csv", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
  card_n = 0, card_lost = 0, card_on = true;
  card_unlock();
  return true;
}
static void card_stop() {
  card_lock();
  card_on = false;
  card_unlock();
  card_flush();
}
static bool card_put(const char *line) {
  const size_t n = strlen(line);
  card_lock();
  const bool fits = card_on && card_n + n <= CARD_BUF;
  if (fits) memcpy(card_buf + card_n, line, n), card_n += n;
  else card_lost++;
  const bool full = card_n > CARD_BUF / 2;
  card_unlock();
  if (full && !card_trouble) card_flush();
  return fits;
}
