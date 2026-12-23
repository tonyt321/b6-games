/* Cloudmason desktop test runner: screenshots, an autopilot, and a check of the partial screen updates.
 * gcc -std=c99 -DCM_TEST -O2 c/cm.c c/test/host.c -lm -o cmtest && ./cmtest shots|bot|dirty [outdir] [aim error px] */
#include "../cm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int cmt_scene(void); int cmt_score(void); int cmt_band(void); int cmt_perfects(void); int cmt_width(void); void cmt_auto(int, float);
void cmt_setbest(int); void cmt_scene_set(int); void cmt_jump(int);
enum { SC_TITLE, SC_HELP, SC_PLAY, SC_FALL, SC_OVER, SC_PAUSE };
static const char *outdir = "shots";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = cm_framebuffer(); const uint32_t *pal = cm_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0, rectsAll = 0, maxRects = 0, fulls = 0; static CmRect RR[96]; static uint8_t shadow[76800];
static void count(void) { int n = cm_dirty_rects(RR, 96); const uint8_t *fb = cm_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; if (a >= 76800) fulls++; else if (a > worst) worst = a; rectsAll += n; if (n > maxRects) maxRects = n; }
static void tick(uint32_t b) { cm_tick(b, 1.f / 60); count(); }
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) tick(b); }
static void tap(uint32_t b) { tick(b); tick(0); }
static void reset_stats(void) { dirtyArea = 0; frames = 0; worst = 0; rectsAll = 0; maxRects = 0; fulls = 0; }
static void report(const char *what) { printf("%-30s %5.1f%% of the screen per frame on average, worst partial frame %4.1f%%, full redraws %ld of %ld frames, %.1f rectangles per frame (most %ld)\n", what,
  frames ? 100.0 * dirtyArea / frames / 76800 : 0, 100.0 * worst / 76800, fulls, frames, frames ? (double)rectsAll / frames : 0, maxRects); reset_stats(); }
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots"; if (argc > 2) outdir = argv[2];
  cm_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 5); dump("01_title"); cm_wheel(3); ticks(0, 2); dump("02_title_locked"); cm_wheel(-3); ticks(0, 2);
    tap(CM_RIGHT); dump("03_help"); tap(CM_PLAY); dump("04_help2"); tap(CM_PLAY); dump("05_help3"); tap(CM_PLAY);
    tap(CM_PLAY); ticks(0, 40); dump("06_play"); cmt_auto(1, 6); for (int i = 0; i < 8; i++) { int s = cmt_score(); while (cmt_score() == s && cmt_scene() == SC_PLAY) tick(0); } ticks(0, 8); dump("07_stack");
    for (int i = 0; i < 4; i++) { int s = cmt_score(); while (cmt_score() == s && cmt_scene() == SC_PLAY) tick(0); } ticks(0, 20); dump("08_stack2");
    cmt_auto(0, 0); tap(CM_LEFT); dump("09_pause"); tap(CM_LEFT);
    cmt_jump(22); ticks(0, 30); dump("10_clouds"); cmt_jump(45); ticks(0, 30); dump("11_sunset"); cmt_jump(65); ticks(0, 30); dump("12_moon"); cmt_jump(88); ticks(0, 30); dump("13_stars");
    cmt_jump(103); ticks(0, 30); dump("13b_edge");
    while (cmt_scene() == SC_PLAY) { ticks(0, 23); tap(CM_PLAY); } ticks(0, 130); dump("14_over");
    cmt_setbest(120); tap(CM_LEFT); cm_wheel(12); ticks(0, 2); dump("15_title_mat");
    printf("save size %u bytes\n", cm_save_size());
  }
  if (!strcmp(mode, "bot")) {
    float noise = argc > 3 ? (float)atof(argv[3]) : 6; int runs = 40, hist[6] = { 0 }; long sum = 0, perf = 0; int best = 0;
    tap(CM_PLAY); cmt_auto(1, noise);
    for (int r = 0; r < runs; r++) {
      while (cmt_scene() != SC_PLAY) cm_tick(0, 1.f / 60);
      int guard = 0; while (cmt_scene() == SC_PLAY && guard++ < 60 * 60 * 30) cm_tick(0, 1.f / 60);
      int s = cmt_score(); sum += s; perf += cmt_perfects(); if (s > best) best = s; hist[s < 10 ? 0 : s < 25 ? 1 : s < 50 ? 2 : s < 100 ? 3 : s < 200 ? 4 : 5]++;
      while (cmt_scene() != SC_OVER) cm_tick(0, 1.f / 60);
    }
    printf("autopilot (drop error up to %.0f px): %d runs, mean %.1f floors, best %d, %.1f perfects a run\n", noise, runs, (double)sum / runs, best, (double)perf / runs);
    printf("  under 10: %d   10-24: %d   25-49: %d   50-99: %d   100-199: %d   200+: %d\n", hist[0], hist[1], hist[2], hist[3], hist[4], hist[5]);
  }
  if (!strcmp(mode, "dirty")) {
    ticks(0, 30); reset_stats(); ticks(0, 120); report("title screen");
    tap(CM_PLAY); ticks(0, 10); reset_stats(); ticks(0, 240); report("slab sliding, floor 1");
    cmt_jump(30); ticks(0, 10); reset_stats(); ticks(0, 240); report("slab sliding, floor 30 (eased)");
    cmt_jump(70); ticks(0, 10); reset_stats(); ticks(0, 240); report("slab sliding, floor 70");
    cmt_scene_set(SC_OVER); while (cmt_scene() != SC_PLAY) tap(CM_PLAY);
    cmt_auto(1, 9); reset_stats(); for (int k = 0; k < 10; k++) { while (cmt_scene() != SC_OVER) tick(0); ticks(0, 60); }
    report("10 whole towers incl. drops");
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  return 0;
}
