#pragma once
#include <Preferences.h>
#include "power.h"

#define CELL_MAH 400
#define DRAIN_KEY "drain"

struct DrainMark { uint16_t s4, lit4, link4, mv; };
struct Drain { uint8_t from, to; DrainMark at[101]; };
static Drain drained;
static bool drain_unsaved;

static void drain_load(Preferences &p) {
  if (p.getBytes(DRAIN_KEY, &drained, sizeof drained) != sizeof drained || drained.from > 100 || drained.to > drained.from) drained = {};
}
static void drain_save(Preferences &p) {
  if (drain_unsaved) drain_unsaved = false, p.putBytes(DRAIN_KEY, &drained, sizeof drained);
}
static void drain_report() {
  if (drained.from <= drained.to) return (void)Serial.println("drain: nothing kept");
  const DrainMark &z = drained.at[drained.to], &a = drained.at[drained.from];
  for (int p = drained.from; p >= drained.to; p--)
    if (drained.at[p].mv)
      Serial.printf("drain: %d %% at %u s, lit %u s, phone %u s, %u mV\n", p, drained.at[p].s4 * 4u, drained.at[p].lit4 * 4u,
                    drained.at[p].link4 * 4u, drained.at[p].mv);
  const uint32_t s = (z.s4 - a.s4) * 4u;
  if (!s) return;
  Serial.printf("drain: %d %% in %lu min, about %lu mA of a %d mAh cell, lit %lu %%, phone %lu %%\n", drained.from - drained.to,
                (unsigned long)(s / 60), (unsigned long)((drained.from - drained.to) * CELL_MAH * 36ul / s), CELL_MAH,
                (unsigned long)((z.lit4 - a.lit4) * 400ul / s), (unsigned long)((z.link4 - a.link4) * 400ul / s));
}
static void drain_poll(int pct, bool usb, int mv, bool lit, bool link) {
  static uint32_t last, all, lit_ms, link_ms;
  static int low = -1, marks;
  static uint8_t from;
  static DrainMark first;
  const uint32_t now = millis(), step = now - last;
  last = now;
  if (usb) return low = -1, (void)0;
  if (pct < 0 || pct > 100) return;
  if (low < 0) return low = pct, marks = 0, all = lit_ms = link_ms = 0, (void)0;
  all += step, lit_ms += lit ? step : 0, link_ms += link ? step : 0;
  if (pct >= low || all / 4000 > 0xFFFF) return;
  low = pct;
  const DrainMark m = {(uint16_t)(all / 4000), (uint16_t)(lit_ms / 4000), (uint16_t)(link_ms / 4000), (uint16_t)mv};
  if (!marks++) return first = m, from = pct, (void)0;
  if (marks == 2) drained = {}, drained.from = from, drained.at[from] = first;
  drained.to = pct, drained.at[pct] = m, drain_unsaved = true;
}
