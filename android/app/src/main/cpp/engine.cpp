#include <jni.h>
#include "faces/engine.h"

static bool preview_copy(const char *, bool, ShapeList &) { return false; }
static void faces_lock() {}
static void faces_unlock() {}

static uint16_t frame[LCD_W * LCD_H];
static ShapeList shapes;

static void tell(JNIEnv *env, jobjectArray about, const Manifest &m) {
  char version[12], engine[12];
  snprintf(version, sizeof version, "%u", m.version), snprintf(engine, sizeof engine, "%u", m.engine);
  const char *const words[] = {"", m.id, m.name, m.type, version, engine};
  for (int i = 1; i < 6; i++) env->SetObjectArrayElement(about, i, env->NewStringUTF(words[i]));
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_orbitwatch_android_engine_Engine_theme(JNIEnv *env, jobject, jbyteArray pack, jobjectArray about) {
  const jsize n = env->GetArrayLength(pack);
  jbyte *blob = env->GetByteArrayElements(pack, nullptr);
  Pack k;
  Manifest m = {};
  ThemeColors colors;
  const char *err = pack_head((uint8_t *)blob, n, n, k, m);
  const bool yes = m.kind == K_THEME;
  if (yes && !err) err = m.engine > ENGINE_V ? "needs a newer firmware" : theme_read((uint8_t *)blob, k, colors);
  env->ReleaseByteArrayElements(pack, blob, JNI_ABORT);
  if (!yes) return false;
  if (err) env->SetObjectArrayElement(about, 0, env->NewStringUTF(err));
  else tell(env, about, m);
  return true;
}

extern "C" JNIEXPORT jlong JNICALL Java_com_orbitwatch_android_engine_Engine_open(JNIEnv *env, jobject, jbyteArray pack, jbyteArray look, jobjectArray about) {
  const jsize n = env->GetArrayLength(pack);
  uint8_t *blob = (uint8_t *)malloc(n ? n : 1);
  env->GetByteArrayRegion(pack, 0, n, (jbyte *)blob);
  char err[80] = "";
  const jsize look_n = env->GetArrayLength(look);
  uint8_t bytes[STYLE_MAX];
  Style *style = nullptr;
  if (look_n && look_n <= STYLE_MAX && (style = (Style *)psram(sizeof(Style)))) {
    env->GetByteArrayRegion(look, 0, look_n, (jbyte *)bytes);
    if (!style_read(bytes, look_n, *style)) heap_caps_free(style), style = nullptr;
  }
  Runtime *r = rt_open(blob, n, err, sizeof err, nullptr, style);
  if (!r) return env->SetObjectArrayElement(about, 0, env->NewStringUTF(err)), 0;
  tell(env, about, r->man);
  return (jlong)r;
}

extern "C" JNIEXPORT void JNICALL Java_com_orbitwatch_android_engine_Engine_close(JNIEnv *, jobject, jlong handle) { rt_close((Runtime *)handle); }

extern "C" JNIEXPORT jobjectArray JNICALL Java_com_orbitwatch_android_engine_Engine_parts(JNIEnv *env, jobject, jlong handle) {
  const Runtime *r = (Runtime *)handle;
  jobjectArray out = env->NewObjectArray(r->parts_n + r->colors_n, env->FindClass("java/lang/String"), nullptr);
  int n = 0;
  auto add = [&](const char *s) {
    jstring w = env->NewStringUTF(s);
    env->SetObjectArrayElement(out, n++, w), env->DeleteLocalRef(w);
  };
  char s[96];
  for (int i = 0; i < r->parts_n; i++) {
    const PartInfo &p = r->parts[i];
    snprintf(s, sizeof s, "part %s %d %d %d %d %d %d", p.name, p.drawn, p.fixed, (int)p.x0, (int)p.y0, (int)p.x1, (int)p.y1), add(s);
  }
  for (int i = 0; i < r->colors_n; i++) snprintf(s, sizeof s, "color %s %u %u", r->colors[i].name, r->colors[i].own, r->colors[i].now), add(s);
  return out;
}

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
