/* Chipwall desktop test runner: screenshots, a partial-update check, an autopilot and a random-input test.
 * gcc -std=c99 -DCH_TEST -O2 c/@p.c c/test/host.c -lm -o @ptest
 * ./@ptest shots [dir]            PPM screenshots
 * ./@ptest dirty                  share of the screen sent per frame, and a check that the sent parts rebuild it exactly
 * ./@ptest bot <ticks> <err> <n> [delay]  n autopilot games, turning at most <ticks> wheel ticks a frame (can be a fraction),
 *                                 missing its aim by up to <err>, reacting <delay> seconds late
 * ./@ptest self                   edge-case tests (collisions, sweeps, edges)
 * ./@ptest fuzz <frames>          random wheel spins and button presses, with the engine's own sanity checks every frame */
#include "../ch.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int cht_scene(void); const char *cht_why(void); uint32_t cht_score(void); uint32_t cht_extra(void);
void cht_start(void); void cht_scene_set(int); void cht_seed(uint32_t); void cht_noise(float); void cht_delay(float); int cht_bot(void); const char *cht_check(void); int cht_selftest(void);
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER };
static const char *outdir = "shots";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = ch_framebuffer(); const uint32_t *pal = ch_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0, problems = 0; static ChRect RR[400]; static uint8_t shadow[76800];
static void count(void) { int n = ch_dirty_rects(RR, 400); const uint8_t *fb = ch_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; if (a > worst) worst = a; }
static const char *lastProblem = 0;
static void check(void) { const char *p = cht_check(); if (p) { problems++; if (!lastProblem || strcmp(p, lastProblem)) fprintf(stderr, "  problem: %s\n", p); lastProblem = p; } }
#define DT (1.f / 60)
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) { ch_tick(b, DT); count(); check(); } }
static void tap(uint32_t b) { ch_tick(b, DT); count(); ch_tick(0, DT); count(); }
static void reset(void) { dirtyArea = frames = worst = 0; }
static void report(const char *what) { printf("%-28s %5.1f%% of the screen per frame on average, worst frame %4.1f%%\n", what, frames ? 100.0 * dirtyArea / frames / 76800 : 0, 100.0 * worst / 76800); reset(); }
static float maxTicks = 3, allow = 0;
static void botstep(void) { int t = cht_bot(); allow += maxTicks; if (allow > maxTicks + 1) allow = maxTicks + 1; int cap = (int)allow; if (t > cap) t = cap; if (t < -cap) t = -cap; allow -= t < 0 ? -t : t; if (t) ch_wheel(t); ch_tick(0, DT); count(); check(); }
static int play_out(int fmax, int *used) { for (int g = 0; g < fmax; g++) { if (cht_scene() == SC_OVER) { if (used) *used = g; return 1; } botstep(); } if (used) *used = fmax; return 0; }
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  ch_init(1234);
  if (!strcmp(mode, "shots")) {
    if (argc > 2) outdir = argv[2];
    ticks(0, 30); dump("01_title");
    tap(CH_PLAY); ticks(0, 20); dump("02_ready");
    cht_noise(2); for (int i = 0; i < 60 * 4; i++) botstep(); dump("03_play_4s");
    for (int i = 0; i < 60 * 20 && cht_scene() == SC_PLAY; i++) botstep(); dump("04_play_24s");
    for (int i = 0; i < 60 * 40 && cht_scene() == SC_PLAY; i++) botstep(); dump("05_play_64s");
    tap(CH_LEFT); dump("06_pause"); tap(CH_LEFT); ticks(0, 2);
    cht_noise(80); play_out(60 * 300, 0); ticks(0, 40); dump("07_over");
    tap(CH_LEFT); ticks(0, 5); dump("08_title_later");
    printf("save size %u bytes\n", ch_save_size());
  }
  if (!strcmp(mode, "dirty")) {
    cht_noise(2); maxTicks = 3;
    cht_start(); reset(); for (int i = 0; i < 60 * 20 && cht_scene() == SC_PLAY; i++) botstep(); report("playing, first 20 s:");
    for (int i = 0; i < 60 * 60 && cht_scene() == SC_PLAY; i++) botstep(); report("playing, 20 s to 80 s:");
    cht_start(); reset(); for (int i = 0; i < 60 * 60 * 3 && cht_scene() == SC_PLAY; i++) botstep(); report("whole runs (up to 3 min):");
    cht_start(); ticks(0, 60); reset(); for (int i = 0; i < 120; i++) { ch_wheel(i & 16 ? 3 : -3); ch_tick(0, DT); count(); } report("spinning the wheel fast:");
    cht_scene_set(SC_TITLE); ticks(0, 5); reset(); ticks(0, 120); report("title:");
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  if (!strcmp(mode, "bot")) {
    maxTicks = argc > 2 ? (float)atof(argv[2]) : 3; float e = argc > 3 ? (float)atof(argv[3]) : 4; int n = argc > 4 ? atoi(argv[4]) : 10; cht_noise(e); cht_delay(argc > 5 ? (float)atof(argv[5]) : 0.f);
    double sum = 0, tsum = 0; int still = 0;
    for (int k = 0; k < n; k++) { cht_seed(50 + k * 7); cht_start(); int used = 0; int over = play_out(60 * 600, &used); sum += cht_score(); tsum += used / 60.0; if (!over) still++;
      if (n <= 20) printf("game %2d: score %5u  extra %4u  %6.1f s  %s\n", k, cht_score(), cht_extra(), used / 60.0, over ? cht_why() : "(still going after 10 minutes)"); }
    printf("ticks/frame %.2f, aim error %.1f: average score %.1f, average run %.1f s, %d of %d still going at 10 min, problems %ld\n", maxTicks, e, sum / n, tsum / n, still, n, problems);
  }
  if (!strcmp(mode, "self")) { int f = cht_selftest(); printf("edge-case tests: %d failed\n", f); return f != 0; }
  if (!strcmp(mode, "fuzz")) {
    long nf = argc > 2 ? atol(argv[2]) : 200000; srand(7);
    for (long i = 0; i < nf; i++) {
      int r = rand() % 100; uint32_t b = 0;
      if (r < 3) b = CH_PLAY; else if (r < 4) b = CH_CENTER; else if (r < 5 && (rand() % 8) == 0) b = CH_LEFT; else if (r < 6) b = CH_RIGHT;
      int w = (rand() % 9) - 4; if (rand() % 50 == 0) w = (rand() % 200) - 100; ch_wheel(w);
      float dt = (rand() % 20 == 0) ? (rand() % 300) / 1000.f : DT;
      ch_tick(b, dt); check(); if (i % 7 == 0) count();
    }
    printf("fuzz: %ld frames, problems %ld, copy mismatches %ld\n", nf, problems, mism);
  }
  return 0;
}
