#pragma once
#include <Preferences.h>
#include "lang.h"

static const uint8_t BRIGHT_V[4] = {50, 110, 200, 255};
static const Word BRIGHT_W[4] = {L_low, L_mid, L_high, L_max};
static const uint16_t SLEEP_V[6] = {10, 15, 30, 60, 300, 0};

struct Settings {
  uint8_t light = 200;
  uint8_t sleep = 1;
  bool palm = true;
  bool aod = false;
  bool bt = true;
  bool h24 = true;
  bool secs = false;
  uint8_t touch = 24;
  bool calls = true;
  bool dial = true;
  bool cover = false;
  bool reply = true;
  bool sync = true;
};
static Settings set;
static Preferences prefs;
static int bright_level() {
  int i = 3;
  while (i && set.light < BRIGHT_V[i]) i--;
  return i;
}
static int light_percent() { return 1 + ((set.light - BRIGHT_V[0]) * 99 + 102) / 205; }
static uint8_t light_of(int percent) { return BRIGHT_V[0] + ((constrain(percent, 1, 100) - 1) * 205 + 49) / 99; }

static void settings_load() {
  prefs.begin("orbit", false);
  set.light = max<int>(prefs.getUChar("light", BRIGHT_V[min<int>(prefs.getUChar("bright", 2), 3)]), BRIGHT_V[0]);
  set.sleep = min<int>(prefs.getUChar("sleep", set.sleep), 5);
  set.palm = prefs.getBool("palm", set.palm);
  set.aod = prefs.getBool("aod", set.aod);
  set.bt = prefs.getBool("bt", set.bt);
  set.h24 = prefs.getBool("h24", set.h24);
  set.secs = prefs.getBool("secs", set.secs);
  static const uint8_t WAS[4] = {0, 1, 24, 100};
  set.touch = min<int>(prefs.getUChar("touch", WAS[min<int>(prefs.getUChar("haptic", 2), 3)]), 100);
  set.calls = prefs.getBool("calls", set.calls), set.dial = prefs.getBool("dial", set.dial);
  set.cover = prefs.getBool("cover", set.cover), set.reply = prefs.getBool("reply", set.reply);
  set.sync = prefs.getBool("sync", set.sync);
}
static void settings_save() {
  prefs.putUChar("light", set.light), prefs.putUChar("sleep", set.sleep);
  prefs.putBool("palm", set.palm), prefs.putBool("aod", set.aod), prefs.putBool("bt", set.bt);
  prefs.putBool("h24", set.h24), prefs.putBool("secs", set.secs);
  prefs.putUChar("touch", set.touch);
  prefs.putBool("calls", set.calls), prefs.putBool("dial", set.dial);
  prefs.putBool("cover", set.cover), prefs.putBool("reply", set.reply);
  prefs.putBool("sync", set.sync);
}
