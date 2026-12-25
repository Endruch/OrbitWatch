#pragma once
#include "i2c_master.h"
extern bool M; extern int edges; inline int gpio_set_level(gpio_num_t p,int v){ if(p==18){ if(v&&!M)edges++; M=v; } return 0;}
