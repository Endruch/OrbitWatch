// settings.h — what the user set, kept in flash (NVS, namespace "orbit"): saved the moment it is changed.
#pragma once
#include <Preferences.h>

// The choices on the Display screen
static const uint8_t BRIGHT_V[4] = {50, 110, 200, 255};
static const char *const BRIGHT_S[4] = {"Low", "Mid", "High", "Max"};
static const uint16_t SLEEP_V[6] = {10, 15, 30, 60, 300, 0};  // s (0: never)
static const char *const SLEEP_S[6] = {"10 s", "15 s", "30 s", "1 m", "5 m", "Never"};

struct Settings {
  uint8_t bright = 2;   // BRIGHT_V's index
  uint8_t sleep = 1;    // SLEEP_V's index
  bool palm = true;     // a palm over the screen puts it to sleep
  bool bt = true;       // Bluetooth on
  bool h24 = true;      // the clock: 24 hours (else 12, with AM / PM)
  bool secs = false;    // the clock face shows the seconds
  uint8_t face = 0;     // the clock face: FACES' index
  uint8_t haptic = 2;   // how strongly a touch is answered: HAP_S' index (haptics.h; 0: off)
  uint8_t faces_off = 0;  // the faces removed: a bit each, by FACES' index
};
static Settings set;
static Preferences prefs;

static void settings_load() {
  prefs.begin("orbit", false);
  set.bright = min<int>(prefs.getUChar("bright", set.bright), 3);
  set.sleep = min<int>(prefs.getUChar("sleep", set.sleep), 5);
  set.palm = prefs.getBool("palm", set.palm);
  set.bt = prefs.getBool("bt", set.bt);
  set.h24 = prefs.getBool("h24", set.h24);
  set.secs = prefs.getBool("secs", set.secs);
  set.haptic = min<int>(prefs.getUChar("haptic", set.haptic), 3);
  set.faces_off = prefs.getUChar("faces_off", set.faces_off);
  set.face = prefs.getUChar("face", set.face);  // (OrbitWatch.ino checks it against FACES)
}
static void settings_save() {
  prefs.putUChar("bright", set.bright), prefs.putUChar("sleep", set.sleep);
  prefs.putBool("palm", set.palm), prefs.putBool("bt", set.bt);
  prefs.putBool("h24", set.h24), prefs.putBool("secs", set.secs);
  prefs.putUChar("haptic", set.haptic);
  prefs.putUChar("face", set.face), prefs.putUChar("faces_off", set.faces_off);
}
