// clock.h — the time. The PCF85063 clock chip (I2C 0x51) keeps it while the watch is off (on the power chip's RTC rail,
// from the battery), as PopkaStudio uses it. It holds the local time (no time zones: the watch shows what it was set
// to). At the start the system clock takes the chip's time; setting the time writes both.
// Set: by hand (Settings > Clock), or — if the chip never had a time — the moment this firmware was built.
#pragma once
#include <sys/time.h>
#include <time.h>
#include "i2c.h"

static QueueHandle_t rtc_q;  // the time to write into the chip (the seven registers; only the latest)
struct RtcRegs { uint8_t r[7]; };

static uint8_t bcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }
static uint8_t tobcd(int v) { return (uint8_t)((v / 10) << 4 | v % 10); }

// Control_1 STOP, the seven registers (writing Seconds clears OS: the time is valid), STOP off (the bus's owner only)
static void rtc_write(const RtcRegs &t) {
  bool ok = false;
  for (int i = 0; i < 3 && !ok; i++)
    ok = i2c_write1(i2c_rtc, 0x00, 0x20) && i2c_write(i2c_rtc, 0x04, t.r, 7) && i2c_write1(i2c_rtc, 0x00, 0x00);
  if (!ok) Serial.println("clock: the chip did not take the time");
}
static void rtc_write_due() {  // (the bus task)
  RtcRegs t;
  if (xQueueReceive(rtc_q, &t, 0) == pdTRUE) rtc_write(t);
}
static void clock_set(const tm &t) {  // the system clock at once, the chip by the bus task; to t (local time)
  tm c = t;
  c.tm_isdst = 0;
  const time_t s = mktime(&c);  // (TZ is UTC here: mktime is timegm)
  timeval tv = {s, 0};
  settimeofday(&tv, nullptr);
  gmtime_r(&s, &c);  // (the weekday worked out)
  const RtcRegs r = {tobcd(c.tm_sec), tobcd(c.tm_min), tobcd(c.tm_hour), tobcd(c.tm_mday), (uint8_t)c.tm_wday,
                        tobcd(c.tm_mon + 1), tobcd(c.tm_year % 100)};
  if (bus_task) xQueueOverwrite(rtc_q, &r), xTaskNotify(bus_task, BUS_RTC, eSetBits);
  else rtc_write(r);  // (in setup(): the bus is still ours)
  Serial.printf("clock: set %04d-%02d-%02d %02d:%02d:%02d\n", c.tm_year + 1900, c.tm_mon + 1, c.tm_mday, c.tm_hour,
                c.tm_min, c.tm_sec);
}
static tm clock_now() {
  const time_t s = time(nullptr);
  tm t;
  gmtime_r(&s, &t);
  return t;
}

static void clock_begin() {
  setenv("TZ", "UTC0", 1), tzset();
  rtc_q = xQueueCreate(1, sizeof(RtcRegs));
  uint8_t r[7];
  if (i2c_read(i2c_rtc, 0x04, r, 7) && !(r[0] & 0x80)) {  // (OS clear: the chip kept time since it was set)
    tm t = {};
    t.tm_sec = bcd(r[0] & 0x7F), t.tm_min = bcd(r[1] & 0x7F), t.tm_hour = bcd(r[2] & 0x3F);
    t.tm_mday = bcd(r[3] & 0x3F), t.tm_mon = bcd(r[5] & 0x1F) - 1, t.tm_year = 100 + bcd(r[6]);
    const time_t s = mktime(&t);
    timeval tv = {s, 0};
    settimeofday(&tv, nullptr);
    Serial.printf("clock: %04d-%02d-%02d %02d:%02d:%02d from the chip\n", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
                  t.tm_hour, t.tm_min, t.tm_sec);
    return;
  }
  // Never set (or it lost power): the moment this firmware was built
  static const char *const MON = "JanFebMarAprMayJunJulAugSepOctNovDec";
  tm t = {};
  char m[4] = {};
  sscanf(__DATE__, "%3s %d %d", m, &t.tm_mday, &t.tm_year);
  sscanf(__TIME__, "%d:%d:%d", &t.tm_hour, &t.tm_min, &t.tm_sec);
  t.tm_year -= 1900, t.tm_mon = (strstr(MON, m) - MON) / 3;
  Serial.println("clock: the chip had no time — set to when the firmware was built");
  clock_set(t);
}

static const char *const WDAY[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char *const MONTH[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
