#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
using std::max;
using std::min;
inline uint32_t millis() {
  timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (uint32_t)(t.tv_sec * 1000ull + t.tv_nsec / 1000000);
}
#define constrain(a, l, h) ((a) < (l) ? (l) : (a) > (h) ? (h) : (a))
