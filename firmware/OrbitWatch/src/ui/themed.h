#pragma once
#include "../faces/faces.h"
#include "widgets.h"

#define THEME_WAIT_MS 80
static const uint8_t VIEW_SURF[] = {SURF_N, SURF_SETTINGS, SURF_DISPLAY, SURF_BT, SURF_CLOCK, SURF_TIME, SURF_DATE, SURF_HAPTICS, SURF_CALLSET, SURF_SYSTEM, SURF_CALLS, SURF_CALL, SURF_OPENED, SURF_FACES, SURF_N, SURF_NOTE, SURF_REPLY, SURF_TALK};
static_assert(sizeof VIEW_SURF == VIEW_N, "one for each view");

static bool themed(int f) { return f < SURF_N && theme_has >> f & 1; }
static Surface surf_view() { return view == HOME ? pairing_shown() ? SURF_PAIRING : SURF_N : (Surface)VIEW_SURF[view]; }
static int moved_dy;
static void themed_draw(Surface f, int dy) {
  if (rt_theme && surf_of(f)) shapes_draw(surf_of(f)->list, rt_theme->blob, 0, dy + moved_dy);
}
static float themed_tall(Surface f) {
  faces_lock();
  const float tall = surf_of(f) ? surf_of(f)->tall : 0;
  faces_unlock();
  return tall > 0 ? tall : 200;
}
static float themed_end(Surface f) {
  faces_lock();
  const float end = surf_of(f) ? surf_of(f)->end : 0;
  faces_unlock();
  return end;
}
static bool themed_first(Surface f, float &start) {
  faces_lock();
  const Surf *const s = surf_of(f);
  const bool ready = s && s->fresh;
  start = s ? s->start : -1;
  faces_unlock();
  return ready;
}
static void themed_snap(Surface f, float &to) {
  faces_lock();
  const float step = surf_of(f) ? surf_of(f)->snap : 0, end = surf_of(f) ? surf_of(f)->end : 0;
  faces_unlock();
  if (step > 0) to = constrain(roundf(to / step) * step, 0, end);
}
static Surface themed_now() {
  if (out(notes)) return open_all(notes) && themed(SURF_NOTES) ? SURF_NOTES : SURF_N;
  const Surface f = out(apps) ? open_all(apps) ? SURF_MENU : SURF_N : side == 0 ? surf_view() : SURF_N;
  return themed(f) ? f : SURF_N;
}
