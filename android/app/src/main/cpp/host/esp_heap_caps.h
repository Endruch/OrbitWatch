#pragma once
#include <cstdlib>
#define MALLOC_CAP_SPIRAM 4
inline void *heap_caps_malloc(size_t n, int) { return malloc(n); }
inline void *heap_caps_realloc(void *p, size_t n, int) { return realloc(p, n); }
inline void heap_caps_free(void *p) { free(p); }
