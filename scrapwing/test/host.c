/* headless test runner: plays scripted click-wheel input and dumps frames */
#include "../sw.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void *swt_run(void); int swt_scene(void); void swt_set_level(int,int); void swt_set_cash(uint32_t);
float swt_x(void); float swt_y(void); int swt_over(void); float swt_meter(void); int swt_phase(void); void swt_spawn_all(void); uint32_t swt_runs(void); uint32_t swt_cash(void);
void swt_dump(void); uint32_t swt_bot(void); void swt_buy_cheapest(void); float swt_maxx(void); float swt_maxalt(void); uint32_t swt_total(void); void swt_goto_hangar(void);
static void dump(const char *name){ char p[256]; snprintf(p,sizeof p,"/home/user/shots/c/%s.ppm",name); FILE*f=fopen(p,"wb"); fprintf(f,"P6 320 240 255\n"); const uint8_t*fb=sw_framebuffer(); const uint32_t*pal=sw_palette();
  for(int i=0;i<320*240;i++){ uint32_t c=pal[fb[i]&31]; if(fb[i]>31){c=0xff00ff;} fputc(c>>16,f); fputc((c>>8)&255,f); fputc(c&255,f);} fclose(f); }
static long dirtyArea=0, frames=0; static SwRect RR[64];
static uint8_t shadow[320*240]; static long mism=0;
static void count(void){ int n=sw_dirty_rects(RR,64); const uint8_t*fb=sw_framebuffer();
  for(int i=0;i<n;i++) for(int y=RR[i].y;y<RR[i].y+RR[i].h;y++) memcpy(shadow+y*320+RR[i].x, fb+y*320+RR[i].x, RR[i].w);
  if(memcmp(shadow,fb,76800)){ mism++; int c=0,fx=-1,fy=-1; for(int i=0;i<76800;i++) if(shadow[i]!=fb[i]){ if(fx<0){fx=i%320;fy=i/320;} c++; } printf("mismatch frame %ld: %d px, first at %d,%d, rects %d\n",frames,c,fx,fy,n); for(int i=0;i<n;i++) printf("  [%d %d %d %d]",RR[i].x,RR[i].y,RR[i].w,RR[i].h); printf("\n"); memcpy(shadow,fb,76800);} long a=0; for(int i=0;i<n;i++){ a+=RR[i].w*RR[i].h; } dirtyArea+=a; frames++; }
static void ticks(uint32_t b,int n){ for(int i=0;i<n;i++){ sw_tick(b,1.f/30); count(); } }
static void tap(uint32_t b){ sw_tick(b,1.f/30); sw_tick(0,1.f/30); }
static void items(int n){ sw_wheel(n*3); sw_tick(0,1.f/30); } /* move n menu lines */
int main(int argc,char**argv){
  sw_init(1234);
  const char*mode=argc>1?argv[1]:"shots";
  if(!strcmp(mode,"shots")){
    ticks(0,5); dump("welcome"); tap(SW_PLAY); ticks(0,3); dump("hangar");
    items(1); tap(SW_PLAY); ticks(0,2); items(2); dump("shop"); tap(SW_LEFT);
    items(-1); tap(SW_PLAY); ticks(0,4); sw_wheel(-10); ticks(0,4); dump("aim");
    for(int i=0;i<400 && swt_phase()==0;i++){ if(swt_meter()>0.84f&&swt_meter()<0.9f){ tap(SW_PLAY); break;} sw_tick(0,1.f/60); }
    ticks(0,8); dump("slide"); ticks(0,30); dump("fly_early"); for(int i=0;i<900 && swt_scene()==7;i++) sw_tick(0,1.f/30); ticks(0,5); dump("result");
    tap(SW_PLAY); ticks(0,2);
    int mx[]={9,7,8,8,9,8,5,5,4,4,4,3,3}; for(int k=0;k<13;k++) swt_set_level(k,mx[k]); swt_set_cash(5000000);
    ticks(0,3); items(-1); dump("hangar_max"); items(2); tap(SW_PLAY); ticks(0,2); dump("combos"); tap(SW_LEFT); items(-1); tap(SW_PLAY); ticks(0,2); items(8); dump("shop_max"); tap(SW_LEFT); items(-1); tap(SW_PLAY); ticks(0,2); dump("cards_or_aim");
    if(swt_scene()==6){ items(3); tap(SW_PLAY); }
    for(int i=0;i<400 && swt_phase()==0;i++){ if(swt_meter()>0.84f&&swt_meter()<0.9f){ tap(SW_PLAY); break;} sw_tick(0,1.f/60); }
    ticks(SW_CENTER,8); swt_spawn_all(); ticks(SW_CENTER,2); dump("fly_items");
    for(int i=0;i<25;i++){ sw_wheel(-1); sw_tick(SW_CENTER,1.f/30);} dump("fly_climb");
    /* a full backwards spin = a loop */
    for(int i=0;i<48;i++){ sw_wheel(-1); sw_tick(SW_CENTER,1.f/60);} ticks(SW_CENTER,40); dump("fly_loop");
    ticks(SW_CENTER,120); dump("fly_high");
    ticks(0,400); dump("fly_later");
    tap(SW_LEFT); ticks(0,2); dump("pause"); items(1); tap(SW_PLAY); ticks(0,60); dump("result2");
    tap(SW_PLAY); items(2); tap(SW_PLAY); ticks(0,2); dump("goals"); tap(SW_RIGHT); dump("goals2"); tap(SW_LEFT);
    items(2); tap(SW_PLAY); ticks(0,2); dump("rebuild"); tap(SW_LEFT); items(1); tap(SW_PLAY); ticks(0,2); dump("help");
    printf("save size %u runs %u cash %u\n", sw_save_size(), swt_runs(), swt_cash());
  }
  if(!strcmp(mode,"dirty")){
    sw_set_lowfx(1); tap(SW_PLAY); ticks(0,10); dirtyArea=0; frames=0; ticks(0,60); printf("menu idle: %.1f%% of screen per frame\n",100.0*dirtyArea/frames/76800);
    dirtyArea=0; frames=0; for(int i=0;i<30;i++){ sw_wheel(3); sw_tick(0,1.f/30); count(); } printf("menu scrolling: %.1f%%\n",100.0*dirtyArea/frames/76800);
    swt_goto_hangar(); tap(SW_PLAY); dirtyArea=0; frames=0; ticks(0,60); printf("aiming: %.1f%%\n",100.0*dirtyArea/frames/76800);
    for(int i=0;i<400 && swt_phase()==0;i++){ if(swt_meter()>0.84f&&swt_meter()<0.9f){ tap(SW_PLAY); break;} sw_tick(0,1.f/60); }
    dirtyArea=0; frames=0; ticks(0,90); printf("early flight: %.1f%%\n",100.0*dirtyArea/frames/76800);
    int mx[]={9,7,8,8,9,8,5,5,4,4,4,3,3}; for(int k=0;k<13;k++) swt_set_level(k,mx[k]);
    for(int i=0;i<200 && swt_scene()==7;i++) sw_tick(0,1.f/30); ticks(0,40); swt_goto_hangar(); tap(SW_PLAY); if(swt_scene()==6){ items(3); tap(SW_PLAY);} 
    for(int i=0;i<400 && swt_phase()==0;i++){ if(swt_meter()>0.84f&&swt_meter()<0.9f){ tap(SW_PLAY); break;} sw_tick(0,1.f/60); }
    dirtyArea=0; frames=0; ticks(SW_CENTER,240); printf("fast flight low fx: %.1f%%\n",100.0*dirtyArea/frames/76800);
    sw_set_lowfx(0); dirtyArea=0; frames=0; ticks(0,120); printf("fast flight full fx: %.1f%%\n",100.0*dirtyArea/frames/76800); printf("frames where the screen copy was wrong: %ld\n", mism);
  }
  if(!strcmp(mode,"diag")){
    tap(SW_PLAY); int L[13]={4,2,3,2,1,2,2,0,0,0,0,0,0}; for(int k=0;k<13;k++) swt_set_level(k,L[k]);
    for(int r=0;r<3;r++){ swt_goto_hangar(); tap(SW_PLAY); if(swt_scene()==6){ items(1); tap(SW_PLAY);} int f=0;
      while(swt_scene()==7 && f<60*300){ sw_tick(swt_bot(),1.f/60); f++; if(f%120==0) printf("t%d x%.0f y%.0f ph%d\n",f/60,swt_x(),swt_y(),swt_phase()); }
      printf("RUN maxx %.0f\n",swt_maxx()); }
  }
  if(!strcmp(mode,"bot")){
    tap(SW_PLAY); double real=0;
    int spaceRun=0; for(int run=1;run<=260;run++){
      swt_goto_hangar(); tap(SW_PLAY); if(swt_scene()==6){ items(1); tap(SW_PLAY);} 
      int f=0; while(swt_scene()==7 && f<60*1200){ sw_tick(swt_bot(),1.f/60); count(); f++; if(f>60*240 && f%60==0 && f<60*250) swt_dump(); }
      real+=f/60.0;
      if(run%10==0) printf("mism %ld ",mism), printf("run %d real %.0fs total %.0fmin dist %.0f alt %.0f earn %u cash %u\n",run,f/60.0,real/60,swt_maxx(),swt_maxalt(),swt_total(),swt_cash());
      swt_buy_cheapest();
      if(!spaceRun && swt_maxalt()>=50000){ spaceRun=run; printf("SPACE at run %d after %.0f min\n",run,real/60); break; }
    }
  }
  return 0;
}
