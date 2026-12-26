#include <jni.h>
#include "host.h"
#include "OrbitWatch.ino"

uint32_t T = 100000;
bool quiet = true;
Ser Serial;
GP GPIO;
void (*btn_cb)();
int digitalRead(int) { return 0; }
unsigned char *CC_SHA256(const void *, CC_LONG, unsigned char *) { abort(); }
int spi_device_polling_transmit(int, spi_transaction_t *) { return 0; }
int spi_device_queue_trans(int, spi_transaction_t *, uint32_t) { return 0; }

static uint16_t frame[LCD_W * LCD_H];

enum Shown { SHOW_SETTINGS, SHOW_DISPLAY, SHOW_APPS, SHOW_NOTES, SHOW_CHARGE };
static const uint8_t SHOWN[] = {SURF_SETTINGS, SURF_DISPLAY, SURF_MENU, SURF_NOTES, SURF_CHARGE};

static void theme_wear(JNIEnv *env, jbyteArray pack, uint8_t surf) {
  if (!surf_back) {
    auto one = [] { Surf *const f = (Surf *)psram(sizeof(Surf)); f->list.clear(), f->surf = SURF_N; return f; };
    surf_back = one();
    for (Surf *&f : surf_front) f = one();
  }
  const jsize n = env->GetArrayLength(pack);
  uint8_t *const blob = (uint8_t *)psram(n ? n : 1);
  env->GetByteArrayRegion(pack, 0, n, (jbyte *)blob);
  char err[80];
  Runtime *const r = rt_open(blob, n, err, sizeof err);
  theme_change(r);
  if (!r || !themed(surf)) return;
  static ThemeState &s = *(ThemeState *)psram(sizeof(ThemeState));
  memset(&s, 0, sizeof s), s.surf = surf, s.fresh = true, s.w = face_state(), theme_fill(s, surf);
  if (!rt_surface(r, s, surf_back, err, sizeof err)) return theme_change(nullptr);
  std::swap(surf_front[slot_of(surf)], surf_back);
}

extern "C" JNIEXPORT void JNICALL Java_com_orbitwatch_android_engine_Screens_draw(JNIEnv *env, jobject, jint screen, jbyteArray pack, jbyteArray words, jintArray colors,
                                                                                  jintArray state, jintArray out) {
  static Lang lang;
  const jsize size = min(env->GetArrayLength(words), LANG_MOST);
  env->GetByteArrayRegion(words, 0, size, (jbyte *)lang.text);
  lang.size = size, lang_parse(lang), lang_now = &lang;
  jint c[THEME_COLORS], v[12];
  env->GetIntArrayRegion(colors, 0, THEME_COLORS, c), env->GetIntArrayRegion(state, 0, 12, v);
  for (int i = 0; i < THEME_COLORS; i++) pal[i] = c[i] & 0xFFFFFF;
  charge_on = screen == SHOW_CHARGE;
  face_want = {(int16_t)v[0], (int8_t)v[1], (int8_t)v[2], (int8_t)v[3], (int8_t)v[4], (int8_t)v[5], (int8_t)v[6],
               (int8_t)v[7], charge_on, (uint8_t)v[9], (uint8_t)v[10], (uint8_t)v[11]};
  bat_pct = v[7], bat_charging = bat_usb = charge_on, set.h24 = v[9], st = v[11] == 2 ? CONNECTED : WAITING;
  apps.at = apps.to = screen == SHOW_APPS ? LCD_H : 0, notes.at = notes.to = screen == SHOW_NOTES ? LCD_H : 0;
  view = screen == SHOW_DISPLAY ? W_DISPLAY : W_SETTINGS;
  theme_wear(env, pack, SHOWN[screen]);
  fb = frame, clip0 = 0, clip1 = LCD_H;
  paint();
  theme_change(nullptr);
  jint *px = (jint *)env->GetPrimitiveArrayCritical(out, nullptr);
  for (int i = 0; i < LCD_W * LCD_H; i++) {
    const uint32_t p = (uint16_t)(frame[i] >> 8 | frame[i] << 8), red = p >> 11, green = p >> 5 & 63, blue = p & 31;
    px[i] = (jint)(0xFF000000u | (red << 3 | red >> 2) << 16 | (green << 2 | green >> 4) << 8 | (blue << 3 | blue >> 2));
  }
  env->ReleasePrimitiveArrayCritical(out, px, 0);
}
