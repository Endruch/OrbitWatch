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

extern "C" JNIEXPORT void JNICALL Java_com_orbitwatch_android_engine_Screens_draw(JNIEnv *env, jobject, jint screen, jbyteArray words, jintArray colors, jint battery,
                                                                                  jboolean hours24, jboolean link, jintArray out) {
  static Lang lang;
  const jsize size = min(env->GetArrayLength(words), LANG_MOST);
  env->GetByteArrayRegion(words, 0, size, (jbyte *)lang.text);
  lang.size = size, lang_parse(lang), lang_now = &lang;
  jint c[THEME_COLORS];
  env->GetIntArrayRegion(colors, 0, THEME_COLORS, c);
  for (int i = 0; i < THEME_COLORS; i++) pal[i] = c[i] & 0xFFFFFF;
  bat_pct = battery, set.h24 = hours24, st = link ? CONNECTED : WAITING;
  fb = frame, clip0 = 0, clip1 = LCD_H;
  apps.at = apps.to = screen == 2 ? LCD_H : 0;
  view = screen == 0 ? W_SETTINGS : W_DISPLAY;
  paint();
  jint *px = (jint *)env->GetPrimitiveArrayCritical(out, nullptr);
  for (int i = 0; i < LCD_W * LCD_H; i++) {
    const uint32_t v = (uint16_t)(frame[i] >> 8 | frame[i] << 8), red = v >> 11, green = v >> 5 & 63, blue = v & 31;
    px[i] = (jint)(0xFF000000u | (red << 3 | red >> 2) << 16 | (green << 2 | green >> 4) << 8 | (blue << 3 | blue >> 2));
  }
  env->ReleasePrimitiveArrayCritical(out, px, 0);
}
