/* Hopbox desktop test runner: screenshots, a partial-update check, an autopilot and a random-press fuzzer.
 * gcc -std=c99 -DHB_TEST -O2 c/hb.c c/test/host.c -lm -o hbtest && ./hbtest shots|dirty|bot|fuzz */
#include "../hb.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int hbt_scene(void); uint32_t hbt_score(void); void hbt_start(void); void hbt_scene_set(int); void hbt_seed(uint32_t);
uint32_t hbt_bot(void); void hbt_noise(float); uint32_t hbt_unfair(void); float hbt_progress(void); const char *hbt_check(void); int hbt_dead(void);
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER };
static const char *outdir = "shots";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = hb_framebuffer(); const uint32_t *pal = hb_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0, rectsMax = 0; static HbRect RR[96]; static uint8_t shadow[76800];
static void count(void) { int n = hb_dirty_rects(RR, 96); const uint8_t *fb = hb_framebuffer(); if (n > rectsMax) rectsMax = n;
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; if (a > worst) worst = a; }
#define DT (1.f / 60)
static const char *bad = 0; static long badFrames = 0;
static void tick(uint32_t b) { hb_tick(b, DT); count(); const char *c = hbt_check(); if (c) { if (!bad) bad = c; badFrames++; } }
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) tick(b); }
static void tap(uint32_t b) { tick(b); tick(0); }
static void reset(void) { dirtyArea = frames = worst = 0; }
static void report(const char *what) { printf("%-34s %5.1f%% of the screen per frame on average, worst frame %4.1f%%\n", what, frames ? 100.0 * dirtyArea / frames / 76800 : 0, 100.0 * worst / 76800); reset(); }
static int play_bot(int maxf) { int f = 0; for (; f < maxf; f++) { if (hbt_scene() != SC_PLAY) break; tick(hbt_bot()); } return f; }
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  hb_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 40); dump("01_title");
    tap(HB_PLAY); ticks(0, 40); dump("02_start");
    hbt_noise(0); play_bot(60 * 12); dump("03_play12s");
    play_bot(60 * 25); dump("04_play37s");
    tap(HB_LEFT); dump("05_pause"); tap(HB_LEFT);
    play_bot(60 * 40); dump("06_play77s");
    hbt_noise(0.25f); play_bot(60 * 600); ticks(0, 10); dump("07_crash"); ticks(0, 60); dump("08_over");
    tap(HB_LEFT); ticks(0, 5); dump("09_title_later");
    printf("save size %u bytes\n", hb_save_size());
  }
  if (!strcmp(mode, "dirty")) {
    hbt_noise(0); hbt_seed(7); hbt_start(); reset(); play_bot(60 * 20); report("playing, first 20 s:");
    play_bot(60 * 40); report("playing, 20 s to 60 s:");
    play_bot(60 * 60); report("playing, 1 to 2 minutes:");
    hbt_scene_set(SC_TITLE); ticks(0, 5); reset(); ticks(0, 120); report("title:");
    printf("frames where the copied screen was wrong: %ld, most rectangles in a frame %ld\n", mism, rectsMax);
  }
  if (!strcmp(mode, "bot")) {
    float e = argc > 2 ? (float)atof(argv[2]) : 0; int runs = argc > 3 ? atoi(argv[3]) : 10; hbt_noise(e); double sum = 0, tsum = 0;
    for (int k = 0; k < runs; k++) { hbt_seed(50 + k); hbt_start(); int f = play_bot(60 * 600); sum += hbt_score(); tsum += f / 60.0;
      printf("run %d: score %u after %.0f s%s\n", k, hbt_score(), f / 60.0, hbt_scene() == SC_PLAY ? " (still going at 10 minutes)" : ""); }
    printf("average score %.0f, average run %.0f s, spots the planner found no way past: %u, check failures: %ld (%s)\n", sum / runs, tsum / runs, hbt_unfair(), badFrames, bad ? bad : "none");
  }
  if (!strcmp(mode, "fuzz")) {   /* random presses and holds, pauses and restarts; looks for stuck runs and broken state */
    srand(5); long stuck = 0, runs = 0, alive = 0, noend = 0;
    for (int k = 0; k < 150; k++) {
      hbt_seed(900 + k); hbt_start(); runs++; float last = hbt_progress(); int still = 0;
      for (int f = 0; f < 60 * 120 && hbt_scene() == SC_PLAY; f++) {
        int r = rand() % 100; uint32_t b = r < 30 ? HB_PLAY : r < 32 ? HB_CENTER : 0;
        if (rand() % 3000 == 0) { tap(HB_LEFT); tap(HB_LEFT); }
        tick(b);
        float p = hbt_progress(); if (p == last && !hbt_dead()) still++; else still = 0; last = p;
        if (still > 120) { stuck++; break; }
      }
      if (hbt_scene() == SC_PLAY) alive++;
      for (int f = 0; f < 60 * 30 && hbt_scene() == SC_PLAY; f++) tick(0);   /* let go: every game must end by itself */
      if (hbt_scene() == SC_PLAY) noend++;
    }
    printf("fuzz: %ld runs, %ld stuck, %ld still alive after 2 minutes of random presses, %ld that never ended once let go,\n  check failures %ld (%s), wrong copied frames %ld\n", runs, stuck, alive, noend, badFrames, bad ? bad : "none", mism);
  }
  return 0;
}
