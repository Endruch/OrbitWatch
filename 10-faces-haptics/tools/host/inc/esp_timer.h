#pragma once
#include <cstdint>
struct SimT{void(*cb)(void*);int64_t at;}; typedef SimT*esp_timer_handle_t;
struct esp_timer_create_args_t{void(*callback)(void*);void*arg;int m;const char*n;bool s;}; enum{ESP_TIMER_TASK};
extern SimT*simt; extern bool timer_dead;
inline int64_t esp_timer_get_time(){return (int64_t)T*1000;}
inline int esp_timer_create(const esp_timer_create_args_t*a,SimT**h){*h=simt=new SimT{a->callback,-1};return 0;}
inline int esp_timer_start_once(SimT*t,uint64_t us){if(t->at>=0||timer_dead)return 1; t->at=esp_timer_get_time()+us;return 0;}
inline int esp_timer_stop(SimT*t){t->at=-1;return 0;}
extern void(*on_restart)(); inline void esp_register_shutdown_handler(void(*f)()){on_restart=f;}
