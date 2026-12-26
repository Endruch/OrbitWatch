#pragma once
#include "../faces/faces.h"
#include "shell.h"
#include "widgets.h"

#define CARD_Y 140
#define CARD_H 200
#define CARD_ROW 330
#define CARD_X_Y (CARD_Y + CARD_H + 86)
#define ARM_FACE 10

static int card_x(int k, int n) { return n == 1 ? (LCD_W - TILE_W) / 2 : TILE_X[k % 2]; }
static int cards_end() { return themed(SURF_FACES) ? (int)themed_end(SURF_FACES) : max(0, (faces_n - 1) / 2) * CARD_ROW; }
static void draw_faces_w() {
  if (themed(SURF_FACES)) return themed_draw(SURF_FACES, 0);
  const int n = faces_n, off = (int)scroll;
  for (int i = 0; i < n; i++) {
    const int y = CARD_Y + i / 2 * CARD_ROW - off, x = card_x(i, n), cx = x + TILE_W / 2, dy = y - CARD_Y;
    if (y - 5 >= clip1 || y + CARD_ROW <= clip0) continue;
    const bool now = !strcmp(faces[i].id, face_cur);
    if (now) rrect(x - 5, y - 5, TILE_W + 10, CARD_H + 10, 41, ACC);
    rrect(x, y, TILE_W, CARD_H, 36, now ? BG : PANE);
    if (const Mini *m = mini_of(faces[i].id)) shapes_draw(*m->list, m->blob, cx, y + CARD_H / 2);
    char s[NAME_MAX_ + 1];
    strcpy(s, faces[i].name), name_fit(s, f_small, TILE_W);
    text(f_small, s, cx, y + CARD_H + 32, now ? ACC : INK);
    if (n < 2) continue;
    const int xy = CARD_X_Y + dy;
    const uint32_t c = armed(ARM_FACE + i) ? 0x000000 : INK;
    circle(cx, xy, 24, armed(ARM_FACE + i) ? BAD : OFFC);
    stroke(cx - 8, xy - 8, cx + 8, xy + 8, 2, c), stroke(cx + 8, xy - 8, cx - 8, xy + 8, 2, c);
  }
  if (off > 0) rrect(0, 0, LCD_W, 105, 0, BG);
  header(tr(L_faces));
}
static uint32_t face_go_ms, face_go_n;
static void face_use(const char *id) {
  faces_lock();
  const bool there = face_find(id) >= 0, now = there && !strcmp(id, face_cur) && rt_now;
  faces_unlock();
  if (!there) return;
  if (now) return go(HOME);
  const uint32_t before = face_shown;
  pressed();
  if (face_ask(OP_USE, id)) face_go_ms = millis() | 1, face_go_n = before;
}
static void tap_faces(int x, int y) {
  if (themed(SURF_FACES)) {
    if (Zone z; zone_at(SURF_FACES, x, y, false, z)) zone_do(SURF_FACES, z);
    return;
  }
  FaceInfo f;
  y += (int)scroll;
  const int row = max(0, y - CARD_Y) / CARD_ROW;
  faces_lock();
  int i = row * 2, n = faces_n;
  while (i < n && i < row * 2 + 2 && (x < card_x(i, n) || x >= card_x(i, n) + TILE_W)) i++;
  const bool there = i < n && i < row * 2 + 2;
  if (there) f = faces[i];
  faces_unlock();
  if (!there) return;
  y -= row * CARD_ROW;
  if (y >= CARD_Y && y < CARD_Y + CARD_H + 50) {
    face_use(f.id);
  } else if (y >= CARD_X_Y - 32 && y < CARD_X_Y + 36 && n > 1 && arm(ARM_FACE + i)) {
    redraw = true, face_ask(OP_REMOVE, f.id);
  }
}
static void picker_watch(const tm &now) {
  static uint32_t rev = UINT32_MAX;
  static int mini_min = -1;
  if (view == W_FACES && (rev != faces_rev || mini_min != now.tm_min)) {
    if (rev != faces_rev) armed_ms = 0;
    rev = faces_rev, mini_min = now.tm_min, scroll_to = themed(SURF_FACES) ? scroll_to : min(scroll_to, (float)cards_end()), previews_ask(), redraw = true;
  }
  if (face_go_ms) {
    if (face_shown != face_go_n) face_go_ms = 0, view == W_FACES ? go(HOME) : (void)0;
    else if ((int32_t)(millis() - face_go_ms) > 3000) face_go_ms = 0;
  }
}
