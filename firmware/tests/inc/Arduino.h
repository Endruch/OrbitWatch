#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <cmath>
#include <deque>
#include <vector>
#include <algorithm>
using std::min; using std::max;
#define IRAM_ATTR
#define RTC_NOINIT_ATTR
#define PI 3.14159265
#define constrain(a,l,h) ((a)<(l)?(l):(a)>(h)?(h):(a))
extern uint32_t T; extern bool quiet;
inline uint32_t millis(){return T;} inline uint32_t micros(){return T*1000;}
void sim_pin(uint32_t); void delay(int m);
struct Ser{ void setTxBufferSize(int){} void setRxBufferSize(int){} void begin(int){} void setTxTimeoutMs(int){} operator bool(){return true;} int in=0; int available(){return in!=0;} int read(){int c=in;in=0;return c;}
 void println(const char*s){if(!quiet)puts(s);} void printf(const char*f,...){if(quiet)return;va_list a;va_start(a,f);vprintf(f,a);va_end(a);} };
extern Ser Serial;
inline uint32_t esp_random(){static uint32_t v=0x1234567;return v=v*1664525+1013904223;}
enum{OUTPUT,INPUT,INPUT_PULLUP,FALLING,RISING,CHANGE};
extern void (*btn_cb)();
inline void pinMode(int,int){} inline void digitalWrite(int,int){} int digitalRead(int);
inline void attachInterrupt(int p,void(*f)(),int){if(p==10)btn_cb=f;}
inline void setCpuFrequencyMhz(int){} inline void enableLoopWDT(){}
extern void(*on_restart)(); extern int restarts; struct{void restart(){restarts++;on_restart();}} static ESP;
typedef int BaseType_t; typedef void*TaskHandle_t; typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define pdFALSE 0
#define pdTRUE 1
#define pdMS_TO_TICKS(x) (x)
#define portMAX_DELAY 0xffffffffu
#define portYIELD_FROM_ISR()
#define portENTER_CRITICAL(x) (void)(x)
#define portEXIT_CRITICAL(x) (void)(x)
#define portENTER_CRITICAL_ISR(x) (void)(x)
#define portEXIT_CRITICAL_ISR(x) (void)(x)
enum{eSetBits};
struct Q{size_t n;std::deque<std::vector<char>>d;}; typedef Q*QueueHandle_t; typedef int*SemaphoreHandle_t;
inline Q*xQueueCreate(int,size_t n){return new Q{n,{}};}
inline int xQueueSend(Q*q,const void*p,int){q->d.emplace_back((const char*)p,(const char*)p+q->n);return 1;}
inline int xQueueOverwrite(Q*q,const void*p){q->d.clear();return xQueueSend(q,p,0);}
inline int xQueueReceive(Q*q,void*p,int){if(q->d.empty())return 0;memcpy(p,q->d[0].data(),q->n);q->d.pop_front();return 1;}
inline int uxQueueSpacesAvailable(Q*){return 32;}
inline SemaphoreHandle_t xSemaphoreCreateBinary(){return 0;} inline int xSemaphoreTake(SemaphoreHandle_t,uint32_t){return 1;} inline void xSemaphoreGiveFromISR(SemaphoreHandle_t,int*){}
inline void xTaskNotifyFromISR(TaskHandle_t,int,int,int*){} inline void xTaskNotify(TaskHandle_t,int,int){} inline int xTaskNotifyWait(int,uint32_t,uint32_t*,int){return 0;} inline void vTaskDelay(int){}
inline void xTaskCreatePinnedToCore(void(*)(void*),const char*,int,void*,int,TaskHandle_t*,int){}
inline SemaphoreHandle_t xSemaphoreCreateMutex(){static int m;return &m;} inline void xSemaphoreGive(SemaphoreHandle_t){}
