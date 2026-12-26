#pragma once
#include "../faces/faces.h"
#include "widgets.h"

static bool themed(Surface f) { return theme_has >> f & 1; }
static void themed_draw(Surface f, int dy) {
  if (rt_theme) shapes_draw(surf_front[f]->list, rt_theme->blob, 0, dy);
}
static float themed_end(Surface f) {
  faces_lock();
  const float end = surf_front[f]->end;
  faces_unlock();
  return end;
}
static bool themed_first(Surface f, float &start) {
  faces_lock();
  const bool ready = surf_front[f]->fresh;
  start = surf_front[f]->start;
  faces_unlock();
  return ready;
}
static void themed_snap(Surface f, float &to) {
  faces_lock();
  const float step = surf_front[f]->snap, end = surf_front[f]->end;
  faces_unlock();
  if (step > 0) to = constrain(roundf(to / step) * step, 0, end);
}
