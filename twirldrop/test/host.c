/* TWIRLDROP desktop test runner: screenshots, an autopilot, and a check of the partial screen updates.
 * gcc -std=c99 -DTD_TEST -O2 c/td.c c/test/host.c -lm -o tdtest && ./tdtest shots|bot|dirty */
#include "../td.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int tdt_scene(void); void tdt_start(void); void tdt_scene_set(int); uint32_t tdt_score(void); int tdt_level(void);
int tdt_bot(float skill, int *press); void tdt_level_set(int); void tdt_report(void); float tdt_time(void);
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER, SC_HELP };
static const char *outdir = "shots";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = td_framebuffer(); const uint32_t *pal = td_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0, rectsTotal = 0; static TDRect RR[96]; static uint8_t shadow[76800];
static void count(void) { int n = td_dirty_rects(RR, 96); const uint8_t *fb = td_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; rectsTotal += n; if (a > worst) worst = a; }
static const float DT = 1.f / 30;
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) { td_tick(b, DT); count(); } }
static void tap(uint32_t b) { td_tick(b, DT); count(); td_tick(0, DT); count(); }
static void pct(const char *label) { if (label) printf("%-36s %5.1f%% of the screen per frame on average, worst frame %5.1f%%\n", label,
  frames ? 100.0 * dirtyArea / frames / 76800 : 0, 100.0 * worst / 76800); dirtyArea = 0; frames = 0; worst = 0; rectsTotal = 0; }
static float skill = 1;
static int bot_frame(void) {
  if (tdt_scene() != SC_PLAY) return 0;
  int pr = 0, t = tdt_bot(skill, &pr); if (t) td_wheel(t);
  td_tick(pr ? TD_PLAY : 0, DT); count();
  return 1;
}
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  if (argc > 2) skill = (float)atof(argv[2]);
  td_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 5); dump("01_title"); tdt_scene_set(SC_HELP); ticks(0, 2); dump("02_help"); tap(TD_PLAY); dump("03_help2"); tap(TD_PLAY); tap(TD_PLAY);
    tdt_start(); ticks(0, 6); dump("04_start");
    for (int i = 0; i < 300 && bot_frame(); i++); dump("05_play");
    for (int i = 0; i < 600 && bot_frame(); i++); dump("06_later");
    tdt_start(); tdt_level_set(5); for (int i = 0; i < 200 && bot_frame(); i++); dump("07_level5");
    tdt_start(); tdt_level_set(10); for (int i = 0; i < 200 && bot_frame(); i++); dump("08_level10");
    tap(TD_LEFT); dump("09_pause"); tap(TD_LEFT);
    skill = 0.3f; { long f = 0; while (bot_frame() && f++ < 30 * 900); } ticks(0, 30); dump("10_over");
    printf("save size %u bytes\n", td_save_size());
  }
  if (!strcmp(mode, "bot")) {
    int runs = argc > 3 ? atoi(argv[3]) : 10; double sl = 0, ss = 0, st = 0;
    for (int k = 0; k < runs; k++) { td_init(100 + k * 7); tdt_start(); long f = 0; while (bot_frame() && f < 30 * 900) f++;
      printf("run %d: %s %d, score %u, %.1f s%s\n", k, "level", tdt_level(), tdt_score(), tdt_time(), f >= 30 * 900 ? " (stopped at 15 min)" : ""); sl += tdt_level(); ss += tdt_score(); st += tdt_time(); }
    printf("average: level %.1f, score %.0f, %.0f s per run\n", sl / runs, ss / runs, st / runs);
    tdt_report();
  }
  if (!strcmp(mode, "dirty")) {
    ticks(0, 3); pct(0); ticks(0, 90); pct("title, idle");
    for (int i = 0; i < 60; i++) { if (i % 3 == 0) td_wheel(1); td_tick(0, DT); count(); } pct("title, scrolling the menu");
    tdt_start(); ticks(0, 2); pct(0); for (int i = 0; i < 900 && bot_frame(); i++); pct("play, first 30 s (autopilot)");
    tdt_start(); tdt_level_set(5); ticks(0, 2); pct(0); for (int i = 0; i < 900 && bot_frame(); i++); pct("play, level 5 (autopilot)");
    tdt_start(); tdt_level_set(10); ticks(0, 2); pct(0); for (int i = 0; i < 900 && bot_frame(); i++); pct("play, level 10 (autopilot)");
    tdt_start(); ticks(0, 2); pct(0); for (int i = 0; i < 60; i++) { td_wheel(3); td_tick(0, DT); count(); } pct("play, spinning the wheel fast");
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  if (!strcmp(mode, "seq")) {   /* consecutive frames from a bot run: seq skill startFrame [level] */
    int start = argc > 3 ? atoi(argv[3]) : 200; tdt_start(); if (argc > 4) tdt_level_set(atoi(argv[4]));
    for (int i = 0; i < start && bot_frame(); i++);
    for (int i = 0; i < 16 && bot_frame(); i++) { char nm[32]; snprintf(nm, sizeof nm, "s%02d", i); dump(nm); }
  }
  if (!strcmp(mode, "fuzz")) {   /* random presses and spins through every screen, many seeds */
    unsigned r = 7; long n = argc > 3 ? atol(argv[3]) : 200000;
    for (long i = 0; i < n; i++) { r = r * 1103515245u + 12345u; unsigned v = r >> 16;
      if (v % 7 == 0) td_wheel((int)(v % 11) - 5);
      uint32_t b = (v % 13 == 0) ? TD_PLAY : (v % 29 == 0) ? TD_CENTER : (v % 97 == 0) ? TD_LEFT : 0;
      float dt = (v % 50 == 0) ? 0.2f : (v % 3 == 0 ? 1.f / 60 : 1.f / 30);
      td_tick(b, dt); count(); if (i % 50000 == 0) td_init(r); }
    printf("fuzz done, %ld frames, wrong copies %ld\n", n, mism);
  }
  return 0;
}
