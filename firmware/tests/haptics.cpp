#include "host.h"
#include "OrbitWatch.ino"
uint32_t T = 100000; bool quiet = true; Ser Serial; GP GPIO; void (*btn_cb)();
int digitalRead(int) { return 0; }
static uint16_t scr[LCD_W * LCD_H]; static int wy;
int spi_device_polling_transmit(int, spi_transaction_t *t) { if (((t->addr >> 8) & 255) == 0x2B) wy = t->tx_data[0] << 8 | t->tx_data[1]; return 0; }
int spi_device_queue_trans(int, spi_transaction_t *t, uint32_t) { int n = t->length / 16; memcpy(scr + wy * LCD_W, t->tx_buffer, n * 2); wy += n / LCD_W; return 0; }
static int fails, checks;
#define CK(c) do { checks++; if (!(c)) fails++, printf("FAIL line %d: %s (view %d screen %d drag %d faces %d now %s)\n", __LINE__, #c, view, screen, drag, faces_n, face_cur); } while (0)
static void run(int ms) { uint32_t e = T + ms; while ((int32_t)(e - T) > 0) loop(); }
static uint8_t id;
static void pt(int x, int y) { tp_now = {T_NONE, id, (int16_t)x, (int16_t)y, T}; }
static void drag_(int x0, int y0, int x1, int y1, int ms, bool up = true) {
  id++; uint32_t t0 = T; pt(x0, y0), tp_send(T_DOWN, id, x0, y0, T);
  while ((int)(T - t0) < ms) { loop(); float k = min(1.f, (T - t0) / (float)ms); pt(x0 + (x1 - x0) * k, y0 + (y1 - y0) * k); }
  loop();
  if (up) { tp_send(T_UP, id, x1, y1, T); if (abs(x1 - x0) <= 10 && abs(y1 - y0) <= 10 && T - t0 < 400) tp_send(T_TAP, id, x0, y0, T); run(600); }
}
static void tap(int x, int y) { drag_(x, y, x, y, 60); }
static void palm() { tp_send(T_PALM, ++id, 0, 0, T), run(600); }
static const char *out_dir;
static void shot(const char *n) {
  char f[300]; snprintf(f, sizeof f, "%s/%s.ppm", out_dir, n); FILE *o = fopen(f, "wb"); fprintf(o, "P6 %d %d 255\n", LCD_W, LCD_H);
  for (auto p : scr) { p = p >> 8 | p << 8; uint8_t c[3] = {(uint8_t)((p >> 11) << 3), (uint8_t)((p >> 5 & 63) << 2), (uint8_t)((p & 31) << 3)}; fwrite(c, 1, 3, o); } fclose(o);
}
#define FACE (view == HOME && notes.at == 0 && apps.at == 0 && screen == AWAKE)

static void put(const std::string &f) {
  Bytes b = load(f);
  Pack k; Manifest m; const char *e = pack_head(b.data(), b.size(), b.size(), k, m);
  if (e) printf("%s: %s\n", f.c_str(), e), exit(1);
  Bytes q{OP_BEGIN, 1, 0}; uint8_t o[FRAME_MAX]; uint8_t h[36]; put32(h, b.size()), sha256(b.data(), b.size(), h + 4);
  q.insert(q.end(), h, h + 36), q.push_back(strlen(m.id)), q.insert(q.end(), m.id, m.id + strlen(m.id)), store_handle(q.data(), q.size(), o);
  for (size_t at = 0; at < b.size(); at += 200) { Bytes d{OP_DATA, 1, 0, 0, 0, 0}; put32(&d[2], at); d.insert(d.end(), b.begin() + at, b.begin() + min(b.size(), at + 200)); store_handle(d.data(), d.size(), o); }
  const uint8_t fin[2] = {OP_FINISH, 1}; store_handle(fin, 2, o); CK(o[2] == 0);
}
static int e0,m0; static void z(){delay(1500);e0=edges,m0=on_ms;}
#define P(n,ms) CK(edges-e0==(n)&&on_ms-m0==(ms))
static void T1(int x,int y,int n){z();tap(x,y);if(edges-e0!=n)printf("  tap %d,%d view %d: %d pulses\n",x,y,view,edges-e0);P(n,n*30);}
int main(int c, char **v) { out_dir = v[2]; host_dir(); const std::string pk = v[1];
 setup(); CK(!M&&edges==0); faces_ready=true; store_start(""); put(pk+"/dial.owp"); put(pk+"/digital.owp"); CK(edges==0); bat_pct=87; set.sleep=5; run(300); CK(edges==0&&hap_level(set.touch)==2);
 T1(205,250,0); CK(FACE); T1(205,30,1); CK(open_all(notes)); T1(205,60,0); T1(205,470,1); CK(FACE);
 z(); drag_(205,495,205,200,250); P(0,0); T1(300,160,0); T1(110,160,1); CK(view==W_SETTINGS); shot("settings");
 T1(110,251,0); T1(205,160,0); T1(110,440,1); CK(view==W_HAPTICS); shot("haptics"); T1(205,300,0);
 { int ms[]={0,24,30,50}; for(int k:{0,1,3,2,2}){z(); tap(X0+45+k*90,170); CK(hap_level(set.touch)==k); P(k?1:0,ms[k]);} }
 T1(60,72,1); CK(view==W_SETTINGS);
 for(View v:{W_DISPLAY,W_BT,W_CLOCK,W_TIME,W_DATE,W_CALLS_SET,W_SYSTEM}){ int hit=0; for(int y=112;y<500;y+=12){ face_now();go(v);run(20);armed_ms=0;st=WAITING;set.bt=true; z(); tap(350,y); hit+=edges-e0; CK(edges-e0<=1); restarts=0;} printf("view %d: %d of 33 heights answer\n",v,hit);}
 st=WAITING; face_now(); go(W_TIME); run(20); T1(100,140,0); T1(358,140,1); T1(222,140,1);
 face_now(); go(W_SYSTEM); run(20); T1(205,445,1); z(); tap(205,445); CK(restarts==1&&!M); P(1,30);
 go(W_OPEN); run(20); T1(342,152,1); T1(150,440,0); face_now(); run(20);
 z(); drag_(205,250,205,250,700,false); CK(view==W_FACES); P(1,30); tp_send(T_UP,id,205,250,T); run(500); P(1,30); T1(300,CARD_X_Y,1); T1(110,240,1); CK(FACE&&!strcmp(face_cur,"dial")); T1(205,440,0);
 face_ask(OP_USE,"digital"); for(const char*f:{"/t1.owp","/t2.owp","/t3.owp"}){z(); put(pk+f); P(0,0);} face_ask(OP_USE,"digital"); go(W_FACES); run(50); CK(faces_n==5);
 T1(204,240,0); z(); drag_(205,300,205,200,600); CK(scroll>80); P(0,0); drag_(205,150,205,390,200); run(600); CK(scroll==0); T1(110,CARD_X_Y,1); T1(110,CARD_X_Y,1); CK(faces_n==5||faces_n==4);
 for(const char*f:{"t1","t2","t3"}) face_ask(OP_REMOVE,f); if(face_find("dial")<0) put(pk+"/dial.owp"); face_ask(OP_USE,"digital"); go(W_FACES); run(50); T1(300,240,1); CK(FACE&&!strcmp(face_cur,"digital"));
 { uint32_t t=T; haptics_touch(HAP_V[2]); store_quiet(); CK(!M&&T-t>=30&&T-t<=35); t=T; store_quiet(); CK(T==t); haptics_play(HAP_CALL,5); store_quiet(); CK(T-t<=105); haptics_stop(); }
 st=CONNECTED; run(1500); T1(205,440,1); CK(keys==1); st=CONFIRM; run(1500); T1(205,250,0); T1(300,438,1); CK(answer==1); st=WAITING; run(50); st=PAIRING; pair_until=T+99999; run(50); T1(205,440,1);
 st=WAITING; run(50);
 set.palm=true;
 z(); drag_(60,250,350,250,200); drag_(60,250,350,250,200); drag_(205,10,205,300,250); drag_(205,400,205,100,300); drag_(205,250,205,440,300); P(0,0); CK(FACE);
 go(W_SETTINGS); run(20); z(); drag_(110,160,110,200,300); drag_(110,160,135,160,200); P(0,0); face_now(); z(); palm(); CK(screen==ASLEEP); tap(110,160); P(0,0); CK(FACE);
 set.touch = HAP_V[0]; go(W_SETTINGS); run(20); z(); tap(110,160); face_now(); run(20); drag_(205,250,205,250,900); P(0,0); face_now();
 z(); st=CONFIRM; run(400); P(1,120); z(); st=CONNECTED; run(400); P(1,60); st=WAITING; run(50); set.touch = HAP_V[2];
 z(); haptics_touch(HAP_V[3]); delay(400); P(1,50);
 z(); for(int i=0;i<10;i++) haptics_touch(HAP_V[2]),delay(60); P(10,300); z(); haptics_touch(HAP_V[2]),delay(20),haptics_touch(HAP_V[2]),delay(100); P(1,50);
 z(); worst_ms=0; for(int i=0;i<400;i++) haptics_touch(HAP_V[3]),delay(7); delay(200); CK(worst_ms>=1000&&worst_ms<=1002&&!M);
 z(); haptics_buzz(60000); worst_ms=0; delay(3000); P(1,1000); CK(worst_ms==1000);
 z(); haptics_play(HAP_NOTIFY,3); delay(500); P(2,220); z(); haptics_play(HAP_CALL,5); delay(100); haptics_touch(HAP_V[3]); delay(2500); P(3,1200);
 z(); haptics_play(HAP_CALL,5); delay(500); haptics_buzz(60); delay(900); P(2,460); z(); haptics_play(HAP_CALL,5); delay(100); haptics_stop(); CK(!M); delay(2000); P(1,100);
 z(); haptics_buzz(900); delay(20); sleep_now(); CK(!M); run(500); tap(200,200); P(1,20);
 { uint16_t q[40]; for(auto&v:q)v=10; z(); haptics_play(q,40); delay(1000); P(8,80); haptics_play(q,0); CK(!M);}
 z(); haptics_touch(HAP_V[3]); delay(10); hap_tick(0); CK(M); delay(100); P(1,50);
 timer_dead=true; haptics_touch(HAP_V[3]); CK(!M); timer_dead=false; z(); haptics_touch(HAP_V[1]); delay(50); P(1,24);
 {
  auto plug = [](bool in) { bat_usb = in, bat_charging = in; };
  set.touch = HAP_V[2], face_now(), run(50); CK(FACE && !charge_on);
  z(), plug(true), run(100); CK(charge_on && screen == AWAKE && edges - e0 == 1); run(300); shot("charge"); CK(on_ms - m0 == 120);
  run(4400); CK(charge_on); run(400); CK(!charge_on && FACE);
  z(), plug(false), run(200); CK(!charge_on && FACE && edges == e0);
  sleep_now(), run(500); CK(screen == ASLEEP);
  z(), plug(true), run(600); CK(charge_on && screen == AWAKE); P(1, 120); run(5000); CK(!charge_on && screen == ASLEEP);
  plug(false), run(600); CK(screen == ASLEEP);
  plug(true), run(600); CK(charge_on && screen == AWAKE); plug(false), run(600); CK(!charge_on && screen == ASLEEP);
  plug(true), run(600), tap(300, 30); CK(!charge_on && FACE); run(6000); CK(screen == AWAKE); tap(205, 30); CK(open_all(notes)); face_now(), plug(false), run(50);
  go(W_SETTINGS), run(50), plug(true), run(300), tap(110, 160); CK(!charge_on && view == W_SETTINGS); plug(false), run(50);
  plug(true), run(300), palm(); CK(!charge_on && screen == ASLEEP); plug(false), run(50), tap(200, 250); CK(FACE);
  set.touch = HAP_V[0], z(), plug(true), run(300); CK(charge_on && edges == e0); plug(false), run(100); CK(!charge_on);
  { auto step = [](int n, int s) { while (n--) T += s * 1000, bat_pct = bat_pct + 1, run(20); };
    memset(fill_s, 0, sizeof fill_s), bat_pct = 58, plug(true), run(50); CK(fill_left() == -1); T += 5000, bat_pct = 59, run(20); CK(!fill_s[11]);
    step(1, 60); CK(fill_s[11] == 60 && fill_left() == -1); step(30, 60), step(10, 180); CK(bat_pct == 100 && fill_left() == -1 && fill_s[17] == 60 && fill_s[19] == 180);
    plug(false), run(50); CK(fill_left() == -1); bat_pct = 68, plug(true), run(50); CK(fill_left() == 52); memset(fill_s, 0, sizeof fill_s), fill_load(); CK(fill_left() == 52);
    bat_pct = 40, run(50); CK(fill_left() == -1); T += 60000, bat_pct = 45, run(20); CK(!fill_s[8]); bat_charging = false, bat_pct = 70, run(50); CK(fill_left() == -1);
    plug(false), bat_pct = 87, run(100); }
  set.touch = HAP_V[2], st = CONFIRM, run(400), z(), plug(true), run(300); CK(!charge_on && edges - e0 == 1); plug(false), st = WAITING, run(50);
  bat_pct = 100, plug(true), run(300), bat_charging = false, run(100), shot("charged"), plug(false), run(100);
  bat_pct = -1, plug(true), bat_charging = false, run(300), shot("charge_usb"), plug(false), run(100), bat_pct = 87;
 }
 quiet=false; run(30); haptics_touch(HAP_V[2]); run(60); quiet=true;
 printf("widths: row Haptics %d + High %d of %d; chip Mid %d High %d of %d\n",text_w(f_mid,"Haptics"),text_w(f_small,"High"),RW-22-28-26,text_w(f_small,"Mid"),text_w(f_small,"High"),(RW-24)/4);
 for(int k=0;k<4;k++){const char*t[]={"Bluetooth","Not paired","Connecting","24 hours"};printf("%s %d/%d of %d\n",t[k],text_w(f_tile,t[k]),text_w(f_small,t[k]),TILE_W-20);}
 printf("haptics: %d checks, %d failed\n",checks,fails); host_wipe(); return fails!=0; }
