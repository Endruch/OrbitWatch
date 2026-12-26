#pragma once
#include <stdint.h>

#define EMU_W 410
#define EMU_H 502

struct EmuLook {
  bool lit, motor, usb, radio, linked;
  float light;
  int percent;
};
void emu_start(const char *state, const char *radio);
void emu_restart();
void emu_quit();
bool emu_picture(uint16_t *to, EmuLook &look, uint32_t &seen);
void emu_finger(bool down, int x, int y);
void emu_palm();
void emu_usb(bool in);
void emu_battery(int percent);
bool emu_shot(const char *file);
void emu_order(const char *line);
