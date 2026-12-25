#include <jni.h>
#include "faces/engine.h"

static void faces_lock() {}
static void faces_unlock() {}

static uint16_t frame[LCD_W * LCD_H];
static ShapeList shapes;

extern "C" JNIEXPORT jlong JNICALL Java_com_orbitwatch_android_engine_Engine_open(JNIEnv *env, jobject, jbyteArray pack, jobjectArray about) {
  const jsize n = env->GetArrayLength(pack);
  uint8_t *blob = (uint8_t *)malloc(n ? n : 1);
  env->GetByteArrayRegion(pack, 0, n, (jbyte *)blob);
  char err[80] = "";
  Runtime *r = rt_open(blob, n, err, sizeof err);
  if (!r) return env->SetObjectArrayElement(about, 0, env->NewStringUTF(err)), 0;
  char version[12], engine[12];
  snprintf(version, sizeof version, "%u", r->man.version), snprintf(engine, sizeof engine, "%u", r->man.engine);
  const char *const words[] = {"", r->man.id, r->man.name, r->man.type, version, engine};
  for (int i = 1; i < 6; i++) env->SetObjectArrayElement(about, i, env->NewStringUTF(words[i]));
  return (jlong)r;
}

extern "C" JNIEXPORT void JNICALL Java_com_orbitwatch_android_engine_Engine_close(JNIEnv *, jobject, jlong handle) { rt_close((Runtime *)handle); }

extern "C" JNIEXPORT jstring JNICALL Java_com_orbitwatch_android_engine_Engine_draw(JNIEnv *env, jobject, jlong handle, jintArray state, jboolean preview,
                                                                                    jint background, jintArray out) {
  Runtime *r = (Runtime *)handle;
  jint v[12];
  env->GetIntArrayRegion(state, 0, 12, v);
  const FaceState w = {(int16_t)v[0], (int8_t)v[1], (int8_t)v[2], (int8_t)v[3], (int8_t)v[4], (int8_t)v[5], (int8_t)v[6],
                       (int8_t)v[7], (uint8_t)v[8], (uint8_t)v[9], (uint8_t)v[10], (uint8_t)v[11]};
  char err[80] = "";
  if (!rt_run(r, w, &shapes, preview, err, sizeof err)) return env->NewStringUTF(err);
  fb = frame, clip0 = 0, clip1 = LCD_H;
  fill(background);
  shapes_draw(shapes, r->blob, preview ? LCD_W / 2 : 0, preview ? LCD_H / 2 : 0);
  jint *px = (jint *)env->GetPrimitiveArrayCritical(out, nullptr);
  for (int i = 0; i < LCD_W * LCD_H; i++) {
    const uint32_t c = (uint16_t)(frame[i] >> 8 | frame[i] << 8), red = c >> 11, green = c >> 5 & 63, blue = c & 31;
    px[i] = (jint)(0xFF000000u | (red << 3 | red >> 2) << 16 | (green << 2 | green >> 4) << 8 | (blue << 3 | blue >> 2));
  }
  env->ReleasePrimitiveArrayCritical(out, px, 0);
  return nullptr;
}
