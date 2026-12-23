/* Hoopdrift desktop test runner: screenshots, a partial-update check, an autopilot and stress tests.
 * gcc -std=c99 -DHD_TEST -O2 c/hd.c c/test/host.c -lm -o hdtest && ./hdtest shots|dirty|bot [noise]|stress */
#include "../hd.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int gt_scene(void); const char *gt_why(void); uint32_t gt_score(void); uint32_t gt_run2(void); void gt_start(void); void gt_scene_set(int);
void gt_extra(void); void gt_seed(uint32_t); void gt_setscore(uint32_t); void gt_noise(float); uint32_t gt_bot(void); const char *gt_check(void);
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER };
static const char *outdir = "shots";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = hd_framebuffer(); const uint32_t *pal = hd_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0, anomalies = 0; static HDRect RR[200]; static uint8_t shadow[76800];
static void count(void) { int n = hd_dirty_rects(RR, 200); const uint8_t *fb = hd_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; if (a > worst) worst = a;
  const char *c = gt_check(); if (c) { if (anomalies < 12) printf("  check: %s (score %u)\n", c, gt_score()); anomalies++; } }
#define DT (1.f / 60)
static void tick(uint32_t b) { hd_tick(b, DT); count(); }
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) tick(b); }
static void tap(uint32_t b) { tick(b); tick(0); }
static void reset(void) { dirtyArea = frames = worst = 0; }
static void report(const char *what) { printf("%-28s %5.1f%% of the screen per frame on average, worst frame %4.1f%%\n", what, frames ? 100.0 * dirtyArea / frames / 76800 : 0, 100.0 * worst / 76800); reset(); }
static void botstep(void) { tick(gt_bot()); }
static long play_out(long fmax) { long g = 0; for (; g < fmax; g++) { if (gt_scene() == SC_OVER) return g; botstep(); } return -1; }
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  hd_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 20); dump("01_title");
    tap(HD_PLAY); ticks(0, 20); dump("02_start");
    gt_noise(0.5f); char nm[32];
    for (int k = 0; k < 8; k++) { for (int i = 0; i < 23 + k * 7; i++) botstep(); snprintf(nm, sizeof nm, "03_play_%d", k); dump(nm); }
    tap(HD_LEFT); dump("04_pause"); tap(HD_LEFT);
    gt_setscore(40); for (int i = 0; i < 400; i++) botstep(); dump("05_later");
    gt_noise(30); play_out(60 * 300); for (int i = 0; i < 8; i++) { tick(0); if (i == 2) dump("06_failing"); }
    ticks(0, 90); dump("07_over");
    tap(HD_LEFT); ticks(0, 5); dump("08_title_later");
    printf("save size %u bytes\n", hd_save_size());
  }
  if (!strcmp(mode, "dirty")) {
    gt_start(); ticks(0, 30); reset(); ticks(0, 120); report("waiting while playing:");
    gt_noise(0.5f); gt_seed(7); gt_start(); reset(); for (int i = 0; i < 60 * 40 && gt_scene() == SC_PLAY; i++) botstep(); report("playing, first 40 s:");
    gt_start(); gt_setscore(40); reset(); for (int i = 0; i < 60 * 30 && gt_scene() == SC_PLAY; i++) botstep(); report("playing at score 40+:");
    gt_scene_set(SC_TITLE); ticks(0, 5); reset(); ticks(0, 60); report("title:");
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  if (!strcmp(mode, "bot")) {
    float e = argc > 2 ? (float)atof(argv[2]) : 1; int n = argc > 3 ? atoi(argv[3]) : 20; gt_noise(e); double sum = 0, tsum = 0; uint32_t mx = 0, mn = 1u << 30;
    int hist[6] = { 0 };
    for (int k = 0; k < n; k++) { gt_seed(50 + k * 7919); gt_start(); long f = play_out(60L * 900); uint32_t s = gt_score(); sum += s; tsum += f < 0 ? 900 : f / 60.0; if (s > mx) mx = s; if (s < mn) mn = s;
      const char *w = gt_why(); int h = 5; for (int j = 0; j < 5; j++) { static const char *K[5] = { 0 }; (void)K; }
      (void)h; if (k < 8 || f < 0) printf("game %2d: score %4u, %6.1f s%s  %s\n", k, s, f < 0 ? 900.0 : f / 60.0, f < 0 ? " (still going after 15 min)" : "", w); }
    (void)hist; printf("noise %.2f: average score %.1f (min %u, max %u), average game %.1f s, checks %ld\n", e, sum / n, mn, mx, tsum / n, anomalies);
  }
  if (!strcmp(mode, "extra")) gt_extra();
  if (!strcmp(mode, "stress")) {
    /* button mashing, holding forever, random taps and pausing in the middle of everything */
    srand(3); gt_start(); long f = 0;
    for (; f < 60 * 120 && gt_scene() == SC_PLAY; f++) tick((f & 1) ? HD_CENTER : 0);
    printf("mash every other frame: %s after %.1f s, score %u\n", gt_scene() == SC_PLAY ? "still playing" : gt_why(), f / 60.0, gt_score());
    gt_start(); for (f = 0; f < 60 * 60 && gt_scene() == SC_PLAY; f++) tick(HD_PLAY);
    printf("hold forever: %s after %.1f s, score %u\n", gt_scene() == SC_PLAY ? "still playing" : gt_why(), f / 60.0, gt_score());
    gt_start(); for (f = 0; f < 60 * 60 && gt_scene() == SC_PLAY; f++) tick(0);
    printf("never press: %s after %.1f s\n", gt_scene() == SC_PLAY ? "still playing" : gt_why(), f / 60.0);
    for (int g = 0; g < 40; g++) { gt_seed(900 + g); gt_start(); for (f = 0; f < 60 * 120 && gt_scene() != SC_OVER; f++) {
        uint32_t b = (rand() % 9 == 0) ? HD_CENTER : 0; if (rand() % 97 == 0) { tap(HD_LEFT); ticks(0, rand() % 20); tap(HD_LEFT); } tick(b); } }
    gt_noise(0.5f); for (int g = 0; g < 20; g++) { gt_seed(300 + g); gt_start(); for (f = 0; f < 60 * 60 && gt_scene() != SC_OVER; f++) {
        if (rand() % 151 == 0) { tap(HD_LEFT); ticks(0, 3 + rand() % 30); tap(HD_LEFT); } botstep(); } }
    printf("random play and pausing: %ld checks failed, %ld copy mismatches\n", anomalies, mism);
  }
  return 0;
}
