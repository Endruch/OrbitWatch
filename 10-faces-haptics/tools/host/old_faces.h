// Step 07's own drawing of its two faces, as it was: the packages' pictures are compared with it (ui.cpp)
static void draw_digital() {
  char s[24];
  // The top: Bluetooth and the battery
  icon_bt(170, 46, bt_color());
  battery_text(s, sizeof s);
  icon_battery(214, 46, bat_pct, bat_charging ? OK : DIM, BG);
  text(f_small, s, 236, 46, bat_charging ? OK : DIM, LEFT);
  // The time, the date
  time_text(s, sizeof s, f_now);
  text(f_clock, s, LCD_W / 2, 200, INK);
  snprintf(s, sizeof s, "%s %d %s%s", WDAY[f_now.tm_wday], f_now.tm_mday, MONTH[f_now.tm_mon],
           set.h24 ? "" : f_now.tm_hour < 12 ? "  AM" : "  PM");
  text(f_mid, s, LCD_W / 2, 318, DIM);
  if (set.secs) snprintf(s, sizeof s, "%02d", f_now.tm_sec), text(f_mid, s, LCD_W / 2, 368, ACC);
  // The phone's player keys, when connected
  if (st == CONNECTED) {
    rrect(45, 408, 100, 64, 32, PANE), text(f_mid, "|<", 95, 440, INK);
    rrect(155, 408, 100, 64, 32, ACC), text(f_mid, "II", 205, 440, 0x000000);
    rrect(265, 408, 100, 64, 32, PANE), text(f_mid, ">|", 315, 440, INK);
  }
}
// The round one, of any size: its centre, its radius (the face: 186; its preview: 72)
static void dial(int cx, int cy, int r, bool secs) {
  auto hand = [&](float turn, float from, float to, float hw, uint32_t c) {  // turn: 0..1 from the top; the rest of r
    const float a = turn * 2 * (float)PI, s = sinf(a) * r, k = -cosf(a) * r;
    stroke(cx + s * from, cy + k * from, cx + s * to, cy + k * to, hw * r / 186, c);
  };
  for (int i = 0; i < 12; i++) hand(i / 12.f, i % 3 ? 0.93f : 0.85f, 0.98f, i % 3 ? 3 : 5, i % 3 ? DIM : INK);
  const float m = f_now.tm_min / 60.f, h = (f_now.tm_hour % 12 + m) / 12;
  hand(h, 0, 0.5f, 8, INK), hand(m, 0, 0.78f, 6, INK);
  if (secs) hand(f_now.tm_sec / 60.f, -0.15f, 0.85f, 2.5f, ACC);
  circle(cx, cy, max(3, 11 * r / 186), ACC);
}
static void draw_dial() {
  char s[24];
  battery_text(s, sizeof s);
  icon_bt(158, 160, bt_color()), icon_battery(202, 160, bat_pct, bat_charging ? OK : DIM, BG);
  text(f_small, s, 224, 160, bat_charging ? OK : DIM, LEFT);
  snprintf(s, sizeof s, "%s %d", WDAY[f_now.tm_wday], f_now.tm_mday);
  text(f_tile, s, LCD_W / 2, 340, DIM);
  dial(LCD_W / 2, LCD_H / 2, 186, set.secs);
}

static void mini_digital(int x, int y) {
  char s[8];
  time_text(s, sizeof s, f_now);
  text(f_dial, s, x, y, INK);
}
static void mini_dial(int x, int y) { dial(x, y, 72, false); }
