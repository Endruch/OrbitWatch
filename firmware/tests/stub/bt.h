#pragma once
#include "../settings.h"
enum State { UNPAIRED, PAIRING, CONFIRM, CONNECTING, CONNECTED, WAITING, FAILED, BT_OFF };
static State st=WAITING; static uint32_t code=123456,pair_until; static int answer=-1; static bool changed,pair_window; static int conn_handle; static char peer[24]="AA:BB:CC:DD:EE:FF"; static int keys;
struct SS{void updateConnParams(int,int,int,int,int){}} static SV,*server=&SV; struct HH{void setBatteryLevel(int){}} static HV,*hid=&HV; static void bt_battery(int,bool){}
static int bonds_n=1; static int bonds(){return bonds_n;} static void bt_begin(){} static void bt_settle(){} static void bt_poll(){} static void phone_forgotten(); static void bt_forget(){phone_forgotten();} static void bt_enable(bool b){set.bt=b;}
static void bt_pair(){bt_forget();st=PAIRING;pair_until=millis()+120000;} static void bt_cancel_pair(){st=WAITING;} static int key_last=-1; static void media_key(int k){keys++;key_last=k;} static void media_poll(){}
enum{KEY_PLAY,KEY_NEXT,KEY_PREV};
inline void bt_near(){}
