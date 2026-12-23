/* Lanternloop desktop test runner: screenshots, a partial-update check, and an autopilot that plays every night.
 * gcc -std=c99 -DLL_TEST -O2 c/ll.c c/test/host.c -lm -o lltest && ./lltest shots|dirty|bot|endless */
#include "../ll.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int llt_scene(void); int llt_state(void); int llt_score(void); int llt_goal(int); int llt_stars(void); int llt_ball(void);
void llt_night(int); void llt_endless(void); void llt_scene_set(int); void llt_allstars(int); int llt_plan(float, float);
enum { SC_TITLE, SC_MAP, SC_CARD, SC_PLAY, SC_PAUSE, SC_END, SC_HELP, SC_PERKS };
enum { ST_AIM, ST_FLY, ST_WAIT };
static const char *outdir = "/home/user/shots/ll";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = ll_framebuffer(); const uint32_t *pal = ll_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0; static LlRect RR[64]; static uint8_t shadow[76800];
static void count(void) { int n = ll_dirty_rects(RR, 64); const uint8_t *fb = ll_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; if (a > worst) worst = a; }
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) { ll_tick(b, 1.f / 30); count(); } }
static void tap(uint32_t b) { ll_tick(b, 1.f / 30); count(); ll_tick(0, 1.f / 30); count(); }
static void spin(int t) { ll_wheel(t); ll_tick(0, 1.f / 30); count(); }
static double pct(void) { double v = frames ? 100.0 * dirtyArea / frames / 76800 : 0; dirtyArea = 0; frames = 0; return v; }
static double worstp(void) { double v = 100.0 * worst / 76800; worst = 0; return v; }
static double aimA = 0, flyA = 0; static long aimF = 0, flyF = 0;
/* plays the night (or the long night) with the autopilot; returns the score */
static int play_out(float nd, float nt) {
  for (int guard = 0; guard < 40000; guard++) {
    int s = llt_scene();
    if (s == SC_END) return llt_score();
    if (s == SC_PLAY && llt_state() == ST_AIM) { int k = llt_plan(nd, nt); for (int i = 0; i < k; i++) { ll_tick(0, 1.f / 30); count(); aimA += dirtyArea; dirtyArea = 0; aimF++; } ll_tick(LL_PLAY, 1.f / 30); count(); ll_tick(0, 1.f / 30); count(); continue; }
    ll_tick(0, 1.f / 30); count(); if (llt_state() == ST_FLY) { flyA += dirtyArea; flyF++; } dirtyArea = 0;
  }
  return -1;
}
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  ll_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 3); dump("01_title");
    for (int n = 0; n < 12; n++) { char b[40]; llt_night(n); ticks(0, 20); snprintf(b, sizeof b, "n%02d", n + 1); dump(b); }
    llt_night(2); for (int i = 0; i < 10; i++) spin(-1); ticks(0, 2); dump("20_aim"); tap(LL_PLAY); ticks(0, 12); dump("21_fly");
    llt_night(0); int k = llt_plan(0, 0); ticks(0, k); tap(LL_PLAY); ticks(0, 26); dump("22_score"); ticks(0, 30);
    llt_scene_set(SC_MAP); ticks(0, 2); dump("23_map"); llt_scene_set(SC_PERKS); ticks(0, 2); dump("24_perks"); llt_scene_set(SC_HELP); ticks(0, 2); dump("25_help");
    llt_night(0); llt_scene_set(SC_CARD); ticks(0, 2); dump("26_card"); llt_night(4); play_out(1, 0.05f); ticks(0, 30); dump("27_end");
    llt_endless(); ticks(0, 2); dump("28_endless");
    printf("save size %u bytes\n", ll_save_size());
  }
  if (!strcmp(mode, "bot")) {
    float nd = argc > 2 ? (float)atof(argv[2]) : 0, nt = argc > 3 ? (float)atof(argv[3]) : 0; int reps = argc > 4 ? atoi(argv[4]) : 4;
    int n0 = argc > 5 ? atoi(argv[5]) : 0, n1 = argc > 6 ? atoi(argv[6]) : 12;
    for (int n = n0; n < n1; n++) { int sum = 0, mn = 999, mx = 0, pass = 0; for (int r = 0; r < reps; r++) { llt_night(n); int s = play_out(nd, nt); sum += s; if (s < mn) mn = s; if (s > mx) mx = s; if (s >= llt_goal(n)) pass++; }
      printf("night %2d goal %3d  avg %5.1f  min %3d max %3d  passed %d/%d\n", n + 1, llt_goal(n), (double)sum / reps, mn, mx, pass, reps); fflush(stdout); }
    printf("dirty: aiming %.1f%%  ball flying %.1f%%  copy mismatches %ld\n", aimF ? 100.0 * aimA / aimF / 76800 : 0, flyF ? 100.0 * flyA / flyF / 76800 : 0, mism);
  }
  if (!strcmp(mode, "endless")) {
    float nd = argc > 2 ? (float)atof(argv[2]) : 1.5f, nt = argc > 3 ? (float)atof(argv[3]) : 0.05f;
    for (int r = 0; r < 6; r++) { llt_endless(); printf("long night run %d: %d\n", r + 1, play_out(nd, nt)); fflush(stdout); }
  }
  if (!strcmp(mode, "dirty")) {
    llt_night(5); ticks(0, 5); pct(); worstp();
    ticks(0, 60); double idle = pct(); for (int i = 0; i < 60; i++) spin(i < 30 ? -1 : 1); double aim = pct();
    tap(LL_PLAY); ticks(0, 40); double fly = pct(); double w = worstp();
    printf("night 6: waiting %.1f%%  aiming %.1f%%  throw %.1f%% (worst frame %.1f%%)  mismatches %ld\n", idle, aim, fly, w, mism);
  }
  return 0;
}
