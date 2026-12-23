/* Reelbrook desktop test runner: screenshots, an autopilot angler, and a partial-update check.
 * gcc -std=c99 -DRB_TEST -O2 c/rb.c c/test/host.c -lm -o rbtest && ./rbtest shots|fight|days|dirty */
#include "../rb.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int rbt_scene(void); int rbt_pstate(void); int rbt_fish_state(void); int rbt_fish_sp(void); float rbt_tension(void); int rbt_running(void);
float rbt_stam(void); float rbt_depth(void); float rbt_power(void); int rbt_level(void); void rbt_setlevel(int); void rbt_scene_set(int); void rbt_start_day(int);
void rbt_catchall(int); int rbt_species(void); int rbt_count(int); uint32_t rbt_dayval(void); uint32_t rbt_lastday(void); int rbt_lostkind(void); void rbt_seed(uint32_t); void rbt_force_fight(int, int);
enum { SC_TITLE, SC_SPOTS, SC_PLAY, SC_PAUSE, SC_CARD, SC_DAYEND, SC_JOURNAL, SC_HELP };
enum { PS_READY, PS_FLY, PS_WAIT, PS_FIGHT, PS_LOST, PS_LANDED };
enum { FA_COME, FA_NIBBLE, FA_BITE, FA_LEAVE };
static const char *outdir = "/home/user/shots/rb";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = rb_framebuffer(); const uint32_t *pal = rb_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0; static RbRect RR[64]; static uint8_t shadow[76800];
static void count(void) { int n = rb_dirty_rects(RR, 64); const uint8_t *fb = rb_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; if (a > worst) worst = a; }
static double pct(void) { double v = frames ? 100.0 * dirtyArea / frames / 76800 : 0; dirtyArea = 0; frames = 0; return v; }
static double worstpct(void) { double v = 100.0 * worst / 76800; worst = 0; return v; }
static const float DT = 1.f / 30;
static void tick(uint32_t b) { rb_tick(b, DT); count(); }
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) tick(b); }
static void tap(uint32_t b) { tick(b); tick(0); }
/* the autopilot angler */
static float botDepth = 1.f, botR = 0, botAcc = 0, botReact = 0.2f, botCast = 0.8f; static int botDelay = 0, botLag = 7;
static uint32_t bot_step(void) {
  int ps = rbt_pstate(), fs = rbt_fish_state(); uint32_t b = 0;
  if (rbt_scene() == SC_CARD) return RB_PLAY;
  if (rbt_scene() == SC_DAYEND) return 0;
  if (ps == PS_READY) { if (rbt_power() >= botCast - 0.02f && rbt_power() <= botCast + 0.02f) b = RB_PLAY; }
  else if (ps == PS_WAIT) { if (fs < 0 || fs == FA_COME) { if (rbt_depth() > botDepth) rb_wheel(1); }
    if (fs == FA_BITE) { if (++botDelay >= (int)(botReact * 30)) { b = RB_PLAY; botDelay = 0; } } else botDelay = 0; }
  else if (ps == PS_FIGHT) {
    static float hist[16]; static int hi = 0; hist[hi & 15] = rbt_tension(); hi++;
    float t = hist[(hi - 1 - botLag) & 15]; float target = 0.6f;
    botR += (target - t) * 0.35f; if (t > 0.86f) botR = -0.4f; if (botR > 2.2f) botR = 2.2f; if (botR < -1.0f) botR = -1.0f;
    botAcc += botR * 48 * DT; int k = (int)botAcc; botAcc -= k; if (k) rb_wheel(k);
  } else botR = 0.5f;
  return b;
}
static int prevb = 0;
static void bot_tick(void) { uint32_t b = bot_step(); if (b && prevb) b = 0; prevb = b; tick(b); }
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  rb_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 5); dump("01_title"); tap(RB_PLAY); ticks(0, 2); dump("02_spots"); tap(RB_PLAY); ticks(0, 20); dump("03_ready");
    while (rbt_power() < 0.85f) tick(0); tap(RB_PLAY); ticks(0, 8); dump("04_cast"); ticks(0, 30); dump("05_wait");
    for (int i = 0; i < 400 && rbt_fish_state() != FA_BITE; i++) tick(0); dump("06_bite"); tap(RB_PLAY); ticks(0, 10); dump("07_fight");
    for (int i = 0; i < 900 && rbt_scene() == SC_PLAY && rbt_pstate() == PS_FIGHT; i++) bot_tick(); ticks(0, 2); dump("08_card");
    tap(RB_PLAY); ticks(0, 3);
    rbt_force_fight(8, 70); ticks(0, 30); rb_wheel(60); ticks(0, 6); dump("09_fight_pike");
    rbt_catchall(13); rbt_setlevel(6);
    for (int s = 1; s < 4; s++) { char n[40]; rbt_start_day(s); ticks(0, 3); while (rbt_power() < 0.6f) tick(0); tap(RB_PLAY); ticks(0, 60); snprintf(n, sizeof n, "1%d_spot%d", s, s); dump(n); }
    rbt_scene_set(SC_JOURNAL); ticks(0, 2); dump("14_journal"); tap(RB_RIGHT); dump("15_journal2");
    rbt_scene_set(SC_HELP); ticks(0, 2); dump("16_help");
    rbt_start_day(0); for (int i = 0; i < 20000 && rbt_scene() != SC_DAYEND; i++) bot_tick(); ticks(0, 5); dump("17_dayend");
    tap(RB_LEFT); ticks(0, 2); rbt_start_day(0); ticks(0, 3); tap(RB_LEFT); ticks(0, 2); dump("18_pause");
    printf("save size %u bytes\n", rb_save_size());
  }
  if (!strcmp(mode, "fight")) {
    /* lands every fish many times with the autopilot at level 1 and level 8 */
    int lvls[3] = { 1, 4, 8 };
    for (int li = 0; li < 3; li++) { int L = lvls[li]; printf("level %d\n", L);
      for (int sp = 0; sp < 20; sp++) { int win = 0, snap = 0, slack = 0, run = 0, n = 20; double tsum = 0;
        for (int k = 0; k < n; k++) { rb_init(100 + k * 7 + sp); rbt_setlevel(L); rbt_start_day(sp / 5); rbt_seed(500 + k * 31 + sp);
          int len = 0; { /* sizes spread across the range */ static const int mn[20] = { 6,12,15,20,50,10,20,25,45,70,10,25,18,50,80,8,22,30,20,70 }, mx[20] = { 11,24,28,40,75,18,38,42,80,110,16,45,30,90,120,14,36,50,34,100 }; len = mn[sp] + (mx[sp] - mn[sp]) * k / (n - 1); }
          rbt_force_fight(sp, len); botR = 0.5f; int f;
          for (f = 0; f < 3000 && rbt_scene() == SC_PLAY && rbt_pstate() == PS_FIGHT; f++) bot_tick();
          if (rbt_scene() == SC_CARD) { win++; tsum += f * DT; } else { int lk = rbt_lostkind(); if (lk == 1) snap++; else if (lk == 2) slack++; else run++; } }
        printf("  fish %2d: landed %2d/%d  snapped %2d  slack %2d  ran %2d  avg %.1f s\n", sp, win, n, snap, slack, run, win ? tsum / win : 0); }
    }
  }
  if (!strcmp(mode, "days")) {
    /* plays whole days with the autopilot, opening new waters as it goes */
    rb_init(77); long t = 0;
    for (int d = 0; d < 60; d++) { int s = 3; while (s > 0) { rbt_scene_set(SC_SPOTS); /* pick the newest open spot */ break; }
      int sp = rbt_species() >= 12 ? 3 : rbt_species() >= 8 ? 2 : rbt_species() >= 4 ? 1 : 0; botCast = 0.3f + (d % 7) * 0.1f;
      rbt_start_day(sp); int f = 0; botDepth = (d % 3) * 0.4f + 0.2f; for (; f < 60000 && rbt_scene() != SC_DAYEND; f++) bot_tick(); t += f;
      if (d % 5 == 4 || rbt_species() == 20) printf("day %2d: spot %d  day $%u  species %d  level %d  time %.0f min\n", d + 1, sp, rbt_lastday(), rbt_species(), rbt_level(), t * DT / 60);
      if (rbt_species() == 20) break; }
    printf("caught:"); for (int i = 0; i < 20; i++) printf(" %d", rbt_count(i)); printf("\n");
  }
  if (!strcmp(mode, "dirty")) {
    rbt_start_day(0); ticks(0, 10); pct(); worstpct();
    ticks(0, 60); printf("ready, power bar moving: %.1f%% of the screen per frame (worst %.1f%%)\n", pct(), worstpct());
    while (rbt_power() < 0.8f) tick(0); tap(RB_PLAY); ticks(0, 22); printf("cast in the air: %.1f%% (worst %.1f%%)\n", pct(), worstpct());
    ticks(0, 90); printf("lure sinking: %.1f%% (worst %.1f%%)\n", pct(), worstpct());
    for (int i = 0; i < 400 && rbt_fish_state() != FA_BITE; i++) tick(0); pct(); worstpct();
    tap(RB_PLAY); for (int i = 0; i < 900 && rbt_pstate() == PS_FIGHT && rbt_scene() == SC_PLAY; i++) bot_tick(); printf("fighting a fish: %.1f%% (worst %.1f%%)\n", pct(), worstpct());
    rb_set_lowfx(1); rbt_start_day(0); ticks(0, 10); pct(); ticks(0, 90); printf("ready with low effects: %.1f%%\n", pct()); rb_set_lowfx(0);
    long all = 0, fr = 0; rbt_start_day(1); pct(); worstpct(); for (int i = 0; i < 20000 && rbt_scene() != SC_DAYEND; i++) { bot_tick(); } printf("a whole day of play (autopilot): %.1f%% average (worst %.1f%%)\n", pct(), worstpct()); (void)all; (void)fr;
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  return 0;
}
