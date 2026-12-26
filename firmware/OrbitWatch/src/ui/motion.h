#pragma once
#include "../board/display.h"
#include "themed.h"

static bool layered;
static struct { bool on, last; uint8_t kind; uint32_t ms; float k; } shift;

static float eased(uint8_t ease, float t) {
  const float u = 1 - t;
  switch (ease) {
    case E_IN: return t * t * t;
    case E_OUT: return 1 - u * u * u;
    case E_BOTH: return t < 0.5f ? 4 * t * t * t : 1 - 4 * u * u * u;
    case E_BACK: return 1 - u * u * (2.7f * u - 1.7f);
    case E_BOUNCE: {
      const float n = 7.5625f, d = 2.75f;
      if (t < 1 / d) return n * t * t;
      if (t < 2 / d) return n * (t - 1.5f / d) * (t - 1.5f / d) + 0.75f;
      if (t < 2.5f / d) return n * (t - 2.25f / d) * (t - 2.25f / d) + 0.9375f;
      return n * (t - 2.625f / d) * (t - 2.625f / d) + 0.984375f;
    }
    default: return t;
  }
}
static Pose pose_mix(const Pose &a, const Pose &b, float t) {
  auto mix = [&](float x, float y) { return x + (y - x) * t; };
  return {mix(a.x, b.x), mix(a.y, b.y), mix(a.scale, b.scale), constrain(mix(a.alpha, b.alpha), 0.0f, 1.0f), max(0.0f, mix(a.corner, b.corner))};
}
static bool pose_still(const Pose &p) { return !lroundf(p.x) && !lroundf(p.y) && fabsf(p.scale - 1) < 0.001f && p.alpha > 0.998f && p.corner < 0.5f; }
static void posed(const Motion &m, float k, int way, void (*old)(), void (*now)()) {
  int i = 0;
  while (i < m.n - 2 && k > m.k[i + 1].at) i++;
  const MotionKey &a = m.k[i], &b = m.k[i + 1];
  const float t = b.at > a.at ? (k - a.at) / (b.at - a.at) : 1;
  const Pose pn = pose_mix(a.now, b.now, t), po = pose_mix(a.old, b.old, t);
  auto put = [&](const Pose &p, void (*draw)()) {
    if (p.alpha < 0.002f || p.scale < 0.05f) return;
    if (pose_still(p)) return draw();
    layered = true, layer(draw, lroundf(p.x * way), lroundf(p.y), fabsf(p.scale - 1) < 0.001f ? 1 : p.scale, p.alpha, p.corner), layered = false;
  };
  auto over = [&](const Pose &p, void (*draw)()) {
    Paint how = {};
    how.alpha = lroundf(p.alpha * 255);
    const int dx = lroundf(p.x * way), dy = lroundf(p.y);
    faded(how, 0, 0, LCD_W, LCD_H, [&] {
      const int was = draw_dx, c0 = clip0, c1 = clip1;
      uint16_t *const own = fb;
      draw_dx += dx, moved_dy = dy, draw(), draw_dx = was, moved_dy = 0, fb = own, clip0 = c0, clip1 = c1;
    }, FX_LAYER);
  };
  if (m.clear) {
    if (!pose_still(po)) fill(0);
    return put(po, old), over(pn, now);
  }
  if (pose_still(pn) && !m.old_top) return put(pn, now);
  if (!pose_still(po) || m.old_top) fill(0);
  if (m.old_top) return put(pn, now), put(po, old);
  put(po, old), put(pn, now);
}
static uint8_t side_kind() { return view == W_CALLS ? M_CALLS : view == W_OPEN || player_view() ? M_OPENED : M_SIDE; }
static const Motion &side_motion() { return theme_motion[side_kind()]; }
static float glide_part(uint8_t kind, float dt, float own) {
  const Motion &m = theme_motion[kind];
  return m.n ? 1 - expf(-dt * 4600 / m.ms) : own;
}
static int view_deep(View v) { return v == HOME ? 0 : v == W_TIME || v == W_DATE ? 3 : (v >= W_DISPLAY && v <= W_SYSTEM) || v == W_CALL || v == W_REPLY || v == W_TALK ? 2 : 1; }
static void shift_start(View v) {
  const uint8_t kind = view_deep(v) < view_deep(view) ? M_BACK : M_OPEN;
  shift.on = false;
  if (!theme_motion[kind].n || !lcd_shot || lcd_shot_all || screen != AWAKE || side != 0 || charge_on) return;
  shift = {true, false, kind, 0, 0};
}
static const bool shift_given = (view_change = shift_start, true);
static void shift_step() {
  const bool want = theme_motion[M_OPEN].n || theme_motion[M_BACK].n;
  if (want && !lcd_shot) lcd_shot = fx_mem(FX_SHOT), lcd_shot_all = true;
  if (!want) lcd_shot = nullptr, shift.on = false;
  if (!shift.on) return;
  if (screen != AWAKE || !theme_motion[shift.kind].n) return (void)(shift.on = false, lcd_shot = fx_mem(FX_SHOT), lcd_shot_all = true);
  lcd_shot = nullptr;
  if (!shift.ms) shift.ms = millis() | 1;
  const float t = min(1.0f, (millis() - shift.ms) / (float)theme_motion[shift.kind].ms);
  shift.k = eased(theme_motion[shift.kind].ease, t), shift.last = t >= 1;
}
static void shift_done() {
  if (!shift.on) return;
  redraw = true;
  if (shift.last) shift.on = false, lcd_shot = fx_mem(FX_SHOT), lcd_shot_all = true;
}
