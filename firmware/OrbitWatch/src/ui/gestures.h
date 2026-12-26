#pragma once
#include "screens.h"

#define PULL_Y 100
#define PULL_FAST_Y (LCD_H / 3)
#define SIDE_SLOP 20
#define HOLD_MS 600
#define HOLD_EDGE_X 80
#define HOLD_EDGE_Y 110

static void on_tap(int x, int y) {
  Serial.printf("tap %d,%d\n", x, y);
  if (caught) return;
  if (peek_out() && y < peek_h()) {
    if (Zone z; themed(SURF_PEEK) && zone_at(SURF_PEEK, x, y, false, z)) return zone_do(SURF_PEEK, z, x);
    return note_open(peek.id);
  }
  if (out(notes) && !themed(SURF_NOTES)) return tap_notes(x, y);
  if (const Surface f = themed_now(); f != SURF_N) {
    if (Zone z; zone_at(f, x, y, false, z)) zone_do(f, z, x);
    return;
  }
  if (out(apps)) return tap_apps(x, y);
  if (side != 0) return;
  if (view != HOME && y < 105) {
    if (view == W_SETTINGS || view == W_APP) sheet_set(apps, LCD_H, true);
    if (view == W_NOTE) return note_back();
    return go(SCREENS[view].back);
  }
  SCREENS[view].tap(x, y);
}
static float nlist_0;
static float &scroll_at() { return scroll_of == SCROLL_GRID ? grid : scroll_of == SCROLL_NOTES ? nlist : scroll; }
static float &scroll_goal() { return scroll_of == SCROLL_GRID ? grid_to : scroll_of == SCROLL_NOTES ? nlist_to : scroll_to; }
static int scroll_end() { return scroll_of == SCROLL_GRID ? grid_end() : scroll_of == SCROLL_NOTES ? notes_end() : view_end(); }
#define GLIDE_FADE 3.2f
#define GLIDE_MAX 6.0f
#define TRAIL 8
static struct { int16_t y; uint32_t ms; } trail[TRAIL];
static int trail_n;
static float glide;
static void trail_add(const TouchEv &e) {
  if (trail_n && e.ms - trail[(trail_n - 1) % TRAIL].ms < 10) return;
  trail[trail_n++ % TRAIL] = {e.y, e.ms};
}
static float trail_speed(const TouchEv &e) {
  for (int i = max(0, trail_n - TRAIL); i < trail_n; i++) {
    const int ms = e.ms - trail[i % TRAIL].ms;
    if (ms >= 15 && ms <= 100) return constrain((float)(trail[i % TRAIL].y - e.y) / ms, -GLIDE_MAX, GLIDE_MAX);
  }
  return 0;
}
static void glide_start(const TouchEv &e) {
  const float v = trail_speed(e);
  scroll_goal() = constrain(scroll_at() + v * 1000 / GLIDE_FADE, 0, scroll_end());
  const float way = fabsf(scroll_goal() - scroll_at());
  glide = way > 1 ? constrain(fabsf(v) * 1000 / way, GLIDE_FADE, 20.0f) : 0;
}
static Zone slide;
#define PULL_EDGE 20
static bool pull_at(const TouchEv &e) {
  const bool popup = peek_out() && e.y < peek_h();
  const Surface f = popup ? (themed(SURF_PEEK) ? SURF_PEEK : SURF_N) : themed_now();
  if (f == SURF_N || !zone_at(f, e.x, e.y, false, pulled, true)) return false;
  return !(f == SURF_NOTES && e.y >= LCD_H - NOTE_HANDLE) && !(f == SURF_MENU && e.y < 60);
}
static bool pull_take(const TouchEv &e, int dx, int dy) {
  if (drag_on || drag == DRAG_OPEN || drag == DRAG_NONE || (abs(dx) <= TAP_SLOP && abs(dy) <= TAP_SLOP) || !pull_at(drag_0)) return false;
  const bool flat = abs(dx) >= abs(dy);
  if (pulled.way == W_PULL_X && !flat) return false;
  if (pulled.way == W_PULL_Y && flat) return false;
  if (flat && (drag_0.x < PULL_EDGE || drag_0.x >= LCD_W - PULL_EDGE)) return false;
  return drag = DRAG_PULL, drag_on = true, pull_send(P_START, drag_0), true;
}
static void side_leave() { side_over && prog_find(PLAYER_ID) >= 0 ? app_go(PLAYER_ID) : go(HOME); }
static void side_go(int dx) {
  if (player_view()) go(W_OPEN), side_over = true;
  else if (dx > 0 && set.calls) calls_open();
  else if (dx < 0 && prog_find(PLAYER_ID) >= 0) app_go(PLAYER_ID);
  else go(W_OPEN);
  side_to = -copysignf(LCD_W, dx), shift.on = false;
}
static void drag_to(const TouchEv &e) {
  const int dx = e.x - drag_0.x, dy = e.y - drag_0.y, ms = max(1, (int)(e.ms - drag_0.ms));
  if (drag != DRAG_PULL) pull_take(e, dx, dy);
  if (drag == DRAG_PULL) {
    if (e.x != pull_was.x || e.y != pull_was.y) pull_send(P_MOVE, e);
    return;
  }
  if ((drag == DRAG_WAIT || drag == DRAG_MAYBE || (drag == DRAG_CLOSE && open_all(*drag_sheet))) && !drag_on && abs(dx) > TAP_SLOP && abs(dx) >= abs(dy)) {
    const Surface f = themed_now();
    if (f != SURF_N && zone_at(f, drag_0.x, drag_0.y, false, slide) && slide.act == Z_SLIDE) drag = DRAG_SLIDE, drag_on = true;
  }
  if (drag == DRAG_SLIDE) return (void)zone_slide(slide, e.x);
  if (drag == DRAG_SIDE) {
    const float at = constrain(side_to + dx, -LCD_W, LCD_W);
    if (at != side) side = at, redraw = true;
    return;
  }
  if (drag == DRAG_SCROLL) {
    trail_add(e);
    const float at = constrain(scroll_0 - dy, 0, scroll_end());
    if (at != scroll_at()) scroll_at() = scroll_goal() = at, redraw = true;
    return;
  }
  if (drag == DRAG_CARD) return (void)(card_dx = dx, redraw = true);
  if (drag == DRAG_PEEK) {
    if (!drag_on && abs(dx) > SIDE_SLOP && abs(dx) > 2 * abs(dy)) {
      faces_lock();
      const Note *const k = note_of(peek.id);
      const bool can = k && k->flags & NOTE_CLEARABLE && !themed(SURF_PEEK);
      faces_unlock();
      drag = can ? DRAG_CARD : DRAG_NONE, drag_on = true;
      if (can) card_take(peek.id);
      return;
    }
    if (abs(dy) <= TAP_SLOP && !drag_on) return;
    drag_on = true;
    const float at = constrain(1 + (float)dy / max(1, peek_h()), 0, 1);
    if (at != peek.at) peek.at = at, redraw = true;
    return;
  }
  const bool in_notes = drag == DRAG_CLOSE && drag_sheet == &notes && open_all(notes) && drag_0.y < LCD_H - NOTE_HANDLE && (dy < 0 ? nlist_0 < notes_end() : nlist > 0);
  const bool in_grid = drag == DRAG_CLOSE && drag_sheet == &apps && open_all(apps) && grid_end() && (dy < 0 || grid > 0) && !(themed(SURF_MENU) && drag_0.y < PULL_Y);
  if ((in_grid || in_notes || (drag == DRAG_WAIT && view_end())) && !drag_on && abs(dy) > TAP_SLOP && abs(dy) >= abs(dx)) {
    drag = DRAG_SCROLL, drag_on = true, scroll_of = in_grid ? SCROLL_GRID : in_notes ? SCROLL_NOTES : SCROLL_VIEW, scroll_0 = scroll_at();
    return drag_to(e);
  }
  if (!drag_on && abs(dx) > SIDE_SLOP && abs(dx) > 2 * abs(dy)) {
    if (drag == DRAG_CLOSE) {
      const uint32_t id = drag_sheet == &notes && open_all(notes) && drag_0.y < LCD_H - NOTE_HANDLE && !themed(SURF_NOTES) ? note_at(drag_0.y, true) : 0;
      drag = id ? DRAG_CARD : DRAG_NONE, drag_on = true;
      if (id) card_take(id);
      return;
    }
    if (view == HOME || (player_view() && dx < 0)) side_go(dx);
    drag = DRAG_SIDE, drag_on = true;
    return drag_to(e);
  }
  const bool top = drag_sheet == &notes;
  const int d = top ? dy : -dy;
  if (drag == DRAG_MAYBE && d >= 24 && d > 2 * abs(dx) && d * 4 >= ms) drag = DRAG_OPEN;
  if (drag != DRAG_OPEN && drag != DRAG_CLOSE) return;
  if (!drag_on && ((drag == DRAG_OPEN ? d : -d) <= TAP_SLOP || abs(dx) > abs(dy))) return;
  drag_on = true;
  const float at = constrain(drag == DRAG_OPEN ? (top ? e.y : LCD_H - e.y) + 30 : LCD_H + d, 0, LCD_H);
  if (at != drag_sheet->at) drag_sheet->at = at, redraw = true;
}
static void on_touch(const TouchEv &e) {
  if (e.type == T_DOWN) {
    drag = DRAG_NONE, drag_0 = e, drag_on = hold_off = false, caught = fabsf(scroll - scroll_to) > TAP_SLOP || fabsf(grid - grid_to) > TAP_SLOP || fabsf(nlist - nlist_to) > TAP_SLOP, glide = trail_n = 0;
    if (caught) scroll_to = scroll, grid_to = grid, nlist_to = nlist;
    nlist_0 = nlist;
    if (peek.on) {
      peek.back = false;
      if (e.y < peek_h()) return (void)(drag = DRAG_PEEK, peek.ms = millis());
      peek_off();
    }
    if (side != side_to) side_to != 0 ? side_leave() : go(view);
    if (pairing_here()) return;
    drag = DRAG_WAIT;
    const int bottom = LCD_H - 1 - e.y;
    auto take = [](Sheet &h, int how) { drag_sheet = &h, drag = how; };
    if (notes.to > 0) take(notes, DRAG_CLOSE);
    else if (apps.to > 0) take(apps, DRAG_CLOSE);
    else if (e.y < PULL_Y) take(notes, DRAG_OPEN);
    else if (bottom < PULL_Y && view == HOME) take(apps, DRAG_OPEN);
    else if (view_end()) {}
    else if (e.y < PULL_FAST_Y) take(notes, DRAG_MAYBE);
    else if (bottom < PULL_FAST_Y && view == HOME) take(apps, DRAG_MAYBE);
    if (drag != DRAG_OPEN && pull_at(e) && pulled.way == W_PULL_NOW && e.x >= PULL_EDGE && e.x < LCD_W - PULL_EDGE) drag = DRAG_PULL, drag_on = true, pull_send(P_START, e);
  } else if (e.type == T_UP) {
    if (drag != DRAG_NONE && e.id == drag_0.id) {
      if (drag != DRAG_PULL) drag_to(e);
      if (drag == DRAG_PULL) pull_send(P_END, e);
      else if (drag == DRAG_SLIDE) {
        save();
        if (!strcmp(slide.arg, "haptic")) haptics_touch(set.touch);
      }
      else if (drag == DRAG_SCROLL) {
        const float v = (float)(drag_0.y - e.y) / max(1, (int)(e.ms - drag_0.ms));
        if (scroll_of == SCROLL_NOTES || (scroll_of == SCROLL_VIEW && (view == W_CALLS || view == W_NOTE || view == W_REPLY))) glide_start(e);
        else scroll_goal() = constrain(scroll_at() + v * 200, 0, scroll_end());
        redraw = true;
      } else if (drag == DRAG_CARD) {
        const int dx = e.x - drag_0.x;
        const bool gone = abs(dx) > LCD_W * 0.3f || (abs(dx) >= 40 && abs(dx) * 2 >= (int)(e.ms - drag_0.ms));
        card_to = gone ? copysignf(LCD_W, dx) : 0, redraw = true;
        if (peek.on) peek.ms = millis();
        if (gone) haptics_touch(set.touch);
      } else if (drag == DRAG_PEEK) {
        peek.ms = millis();
        if (e.y - drag_0.y < -TAP_SLOP) peek_off();
      } else if (drag == DRAG_SIDE) {
        const int dx = e.x - drag_0.x;
        const bool fast = abs(dx) >= 40 && abs(dx) * 2 >= (int)(e.ms - drag_0.ms);
        const bool done = fast || abs(dx) > LCD_W * 0.3f, opens = side_to != 0;
        if (opens ? done && dx * side_to < 0 : !done) side_to = 0;
        else if (!opens) side_to = copysignf(LCD_W, dx);
        redraw = true;
        Serial.printf("side: %s (moved %d in %lu ms)\n", side_to != 0 ? "to the face" : opens ? view == W_CALLS ? "the calls" : view == W_APP ? "the player" : "the open apps" : "stays", dx,
                      (unsigned long)(e.ms - drag_0.ms));
      } else if (drag_sheet && dragged(*drag_sheet)) {
        const int dy = e.y - drag_0.y, d = drag_sheet == &notes ? dy : -dy;
        const bool fast = abs(d) * 2 >= (int)(e.ms - drag_0.ms);
        const float at = drag_sheet->at;
        const bool opens = drag == DRAG_OPEN ? at > LCD_H * 0.3f || (fast && d >= 40) : at >= LCD_H * 0.75f && !(fast && d <= -40);
        sheet_set(*drag_sheet, opens ? LCD_H : 0);
        Serial.printf("sheet: %s %s (from y %d, moved %d in %lu ms)\n", drag_sheet == &notes ? "notifications" : "apps",
                      opens ? "open" : "closed", drag_0.y, dy, (unsigned long)(e.ms - drag_0.ms));
      }
    }
    drag = DRAG_NONE;
  }
}
static void hold_poll(const TouchEv &p) {
  Zone z;
  const Surface own = themed_now();
  const bool in_grid = own != SURF_N ? zone_at(own, drag_0.x, drag_0.y, true, z) : open_all(apps) && !out(notes) && !grid_edit && app_at(drag_0.x, drag_0.y) >= APP_N && drag_0.y >= 105;
  if (drag == DRAG_NONE || drag_on || screen != AWAKE || (!in_grid && (view != HOME || out(notes) || out(apps)))) return;
  if (abs(p.x - drag_0.x) > TAP_SLOP || abs(p.y - drag_0.y) > TAP_SLOP) return (void)(hold_off = true);
  if (!in_grid && (drag_0.x < HOLD_EDGE_X || drag_0.x >= LCD_W - HOLD_EDGE_X || drag_0.y < HOLD_EDGE_Y || drag_0.y >= LCD_H - HOLD_EDGE_Y)) return;
  if (p.force > FINGER_FORCE || p.points > 1) return (void)(hold_off = true);
  if (hold_off || (int32_t)(millis() - drag_0.ms) < HOLD_MS) return;
  if (in_grid && own != SURF_N) return drag = DRAG_NONE, haptics_touch(set.touch), zone_do(own, z);
  if (in_grid) return drag = DRAG_NONE, grid_edit = redraw = true, haptics_touch(set.touch);
  Serial.printf("face: held at %d,%d, force %d\n", p.x, p.y, p.force);
  drag = DRAG_NONE, scroll = scroll_to = 0, go(W_FACES), haptics_touch(set.touch);
}

static bool motion_poll() {
  static uint32_t last;
  const float dt = min(50, (int)(millis() - last)) / 1000.0f;
  last = millis();
  bool moving = notes_moving();
  for (Sheet *h : {&notes, &apps}) {
    if (dragged(*h) || h->at == h->to) continue;
    h->at += (h->to - h->at) * glide_part(h == &notes ? M_NOTES : M_APPS, dt, 0.35f);
    if (fabsf(h->to - h->at) < 2) h->at = h->to;
    moving = redraw = true;
  }
  for (auto [at, to] : {std::pair{&scroll, scroll_to}, {&grid, grid_to}, {&nlist, nlist_to}}) {
    if (drag == DRAG_SCROLL || *at == to) continue;
    *at += (to - *at) * (glide > 0 && at != &grid ? 1 - expf(-glide * dt) : 0.35f);
    if (fabsf(to - *at) < 1) *at = to;
    moving = redraw = true;
  }
  if (drag != DRAG_SIDE && side != side_to) {
    side += (side_to - side) * glide_part(side_kind(), dt, 0.35f);
    if (fabsf(side_to - side) < 2) side = side_to;
    if (side == side_to && side != 0) side_leave();
    moving = redraw = true;
  }
  return moving;
}
