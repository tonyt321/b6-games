/* Rotorhop desktop test runner: screenshots, a partial-update check, an autopilot and a random-press fuzzer.
 * gcc -std=c99 -DRH_TEST -O2 c/rh.c c/test/host.c -lm -o rhtest && ./rhtest shots|dirty|bot|fuzz */
#include "../rh.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int rht_scene(void); uint32_t rht_score(void); void rht_start(void); void rht_scene_set(int); void rht_seed(uint32_t);
uint32_t rht_bot(void); void rht_noise(float); uint32_t rht_unfair(void); float rht_progress(void); const char *rht_check(void); int rht_dead(void);
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER };
static const char *outdir = "shots";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = rh_framebuffer(); const uint32_t *pal = rh_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0, rectsMax = 0; static RhRect RR[96]; static uint8_t shadow[76800];
static void count(void) { int n = rh_dirty_rects(RR, 96); const uint8_t *fb = rh_framebuffer(); if (n > rectsMax) rectsMax = n;
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; if (a > worst) worst = a; }
#define DT (1.f / 60)
static const char *bad = 0; static long badFrames = 0;
static void tick(uint32_t b) { rh_tick(b, DT); count(); const char *c = rht_check(); if (c) { if (!bad) bad = c; badFrames++; } }
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) tick(b); }
static void tap(uint32_t b) { tick(b); tick(0); }
static void reset(void) { dirtyArea = frames = worst = 0; }
static void report(const char *what) { printf("%-34s %5.1f%% of the screen per frame on average, worst frame %4.1f%%\n", what, frames ? 100.0 * dirtyArea / frames / 76800 : 0, 100.0 * worst / 76800); reset(); }
static int play_bot(int maxf) { int f = 0; for (; f < maxf; f++) { if (rht_scene() != SC_PLAY) break; tick(rht_bot()); } return f; }
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  rh_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 40); dump("01_title");
    tap(RH_PLAY); ticks(0, 40); dump("02_start");
    rht_noise(0); play_bot(60 * 12); dump("03_play12s");
    play_bot(60 * 25); dump("04_play37s");
    tap(RH_LEFT); dump("05_pause"); tap(RH_LEFT);
    play_bot(60 * 40); dump("06_play77s");
    rht_noise(0.25f); play_bot(60 * 600); ticks(0, 10); dump("07_crash"); ticks(0, 60); dump("08_over");
    tap(RH_LEFT); ticks(0, 5); dump("09_title_later");
    printf("save size %u bytes\n", rh_save_size());
  }
  if (!strcmp(mode, "dirty")) {
    rht_noise(0); rht_seed(7); rht_start(); reset(); play_bot(60 * 20); report("playing, first 20 s:");
    play_bot(60 * 40); report("playing, 20 s to 60 s:");
    play_bot(60 * 60); report("playing, 1 to 2 minutes:");
    rht_scene_set(SC_TITLE); ticks(0, 5); reset(); ticks(0, 120); report("title:");
    printf("frames where the copied screen was wrong: %ld, most rectangles in a frame %ld\n", mism, rectsMax);
  }
  if (!strcmp(mode, "bot")) {
    float e = argc > 2 ? (float)atof(argv[2]) : 0; int runs = argc > 3 ? atoi(argv[3]) : 10; rht_noise(e); double sum = 0, tsum = 0;
    for (int k = 0; k < runs; k++) { rht_seed(50 + k); rht_start(); int f = play_bot(60 * 600); sum += rht_score(); tsum += f / 60.0;
      printf("run %d: score %u after %.0f s%s\n", k, rht_score(), f / 60.0, rht_scene() == SC_PLAY ? " (still going at 10 minutes)" : ""); }
    printf("average score %.0f, average run %.0f s, spots the planner found no way past: %u, check failures: %ld (%s)\n", sum / runs, tsum / runs, rht_unfair(), badFrames, bad ? bad : "none");
  }
  if (!strcmp(mode, "fuzz")) {   /* random presses and holds, pauses and restarts; looks for stuck runs and broken state */
    srand(5); long stuck = 0, runs = 0, alive = 0, noend = 0;
    for (int k = 0; k < 150; k++) {
      rht_seed(900 + k); rht_start(); runs++; float last = rht_progress(); int still = 0;
      for (int f = 0; f < 60 * 120 && rht_scene() == SC_PLAY; f++) {
        int r = rand() % 100; uint32_t b = r < 30 ? RH_PLAY : r < 32 ? RH_CENTER : 0;
        if (rand() % 3000 == 0) { tap(RH_LEFT); tap(RH_LEFT); }
        tick(b);
        float p = rht_progress(); if (p == last && !rht_dead()) still++; else still = 0; last = p;
        if (still > 120) { stuck++; break; }
      }
      if (rht_scene() == SC_PLAY) alive++;
      for (int f = 0; f < 60 * 30 && rht_scene() == SC_PLAY; f++) tick(0);   /* let go: every game must end by itself */
      if (rht_scene() == SC_PLAY) noend++;
    }
    printf("fuzz: %ld runs, %ld stuck, %ld still alive after 2 minutes of random presses, %ld that never ended once let go,\n  check failures %ld (%s), wrong copied frames %ld\n", runs, stuck, alive, noend, badFrames, bad ? bad : "none", mism);
  }
  return 0;
}
