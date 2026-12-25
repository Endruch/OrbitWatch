// The Mac: no Bluetooth, no port
#pragma once
#include "faces.h"
static void link_poll() {}
static void link_slow() {}
static bool link_char(char) { return false; }
