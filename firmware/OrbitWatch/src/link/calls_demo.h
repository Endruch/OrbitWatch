#pragma once
#include <time.h>

static void calls_demo() {
  static const struct { int ago; CallKind kind; const char *num, *name; } DEMO[] = {
      {4, CALL_MISSED, "+70000000001", "\u0410\u043D\u043D\u0430 \u041F\u0435\u0442\u0440\u043E\u0432\u0430"},
      {9, CALL_MISSED, "+70000000001", "\u0410\u043D\u043D\u0430 \u041F\u0435\u0442\u0440\u043E\u0432\u0430"},
      {31, CALL_MISSED, "+70000000001", "\u0410\u043D\u043D\u0430 \u041F\u0435\u0442\u0440\u043E\u0432\u0430"},
      {55, CALL_OUT, "+15550100", "John Smith"},
      {140, CALL_IN, "+70000000002", "\u041C\u0430\u043C\u0430"},
      {300, CALL_REJECTED, "+70000000003", ""},
      {1500, CALL_IN, "+70000000004", "\u041A\u043E\u043D\u0441\u0442\u0430\u043D\u0442\u0438\u043D \u041A\u043E\u043D\u0441\u0442\u0430\u043D\u0442\u0438\u043D\u043E\u043F\u043E\u043B\u044C\u0441\u043A\u0438\u0439, \u0440\u0435\u043C\u043E\u043D\u0442 \u0447\u0430\u0441\u043E\u0432"},
      {1700, CALL_OUT, "+15550101", "Zoë Müller"},
      {3100, CALL_IN, "", ""},
      {4600, CALL_OUT, "+70000000005", "\u0401\u043B\u043A\u0430"},
      {4603, CALL_OUT, "+70000000005", "\u0401\u043B\u043A\u0430"},
      {20000, CALL_MISSED, "+15550102", "Service Center 24/7"},
      {40000, CALL_IN, "112", ""},
  };
  const int count = sizeof DEMO / sizeof DEMO[0];
  uint8_t b[FRAME_MAX] = {OP_CALLS_BEGIN, 0, 1, 0, 0, 0, (uint8_t)count}, out[FRAME_MAX];
  calls_handle(CH_WATCH, b, 7, out);
  for (int i = 0; i < count; i++) {
    const uint8_t num = strlen(DEMO[i].num), name = strlen(DEMO[i].name);
    b[0] = OP_CALLS_PUT, b[2] = i, b[3] = DEMO[i].kind, put32(b + 4, (uint32_t)time(nullptr) - DEMO[i].ago * 60);
    b[8] = num, memcpy(b + 9, DEMO[i].num, num), b[9 + num] = name, memcpy(b + 10 + num, DEMO[i].name, name);
    calls_handle(CH_WATCH, b, 10 + num + name, out);
  }
  b[0] = OP_CALLS_END, put32(b + 2, 1);
  calls_handle(CH_WATCH, b, 6, out);
}
