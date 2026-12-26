#pragma once
#include <cstdint>
struct EmuGpio { uint32_t out_w1tc, out_w1ts; };
inline EmuGpio GPIO;
