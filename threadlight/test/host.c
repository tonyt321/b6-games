/* Threadlight desktop test runner: screenshots, a partial-update check and an autopilot.
 * gcc -std=c99 -DTL_TEST -O2 c/tl.c c/test/host.c -lm -o tltest && ./tltest shots|dirty|bot [noise] [games] */
#include "../tl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int tlt_scene(void); const char *tlt_why(void); uint32_t tlt_score(void); uint32_t tlt_stat2(void); float tlt_time(void); int tlt_ending(void);
void tlt_start(void); void tlt_scene_set(int); void tlt_seed(uint32_t);
int tlt_bot(float noise); int tlt_check(void); void tlt_level(float t); void tlt_stats(char *out);
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER };
static const char *outdir = "shots";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = tl_framebuffer(); const uint32_t *pal = tl_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0, bad = 0; static TLRect RR[96]; static uint8_t shadow[76800];
static void count(void) { int n = tl_dirty_rects(RR, 96); const uint8_t *fb = tl_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; if (a > worst) worst = a; }
static float DT = 1.f / 60;
static float noise = 0;
static int policy = 0;   /* 0 the player model, 1 no input, 2 random mashing, 3 spin one way, 4 sway back and forth */
static long fno = 0;
static void step(uint32_t b) { fno++; if (tlt_scene() == SC_PLAY) { int t = policy == 0 ? tlt_bot(noise) : policy == 1 ? 0 : policy == 2 ? (rand() % 7) - 3 : policy == 3 ? 2 : ((fno / 45) & 1 ? 2 : -2); if (t) tl_wheel(t); } tl_tick(b, DT); bad += tlt_check(); count(); }
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) step(b); }
static void tap(uint32_t b) { step(b); step(0); }
static void reset(void) { dirtyArea = frames = worst = 0; }
static void report(const char *what) { printf("%-34s %5.1f%% of the screen per frame on average, worst frame %4.1f%%\n", what, frames ? 100.0 * dirtyArea / frames / 76800 : 0, 100.0 * worst / 76800); reset(); }
static int dumpDeaths = 0, deathN = 0;
static int play_out(int fmax) { int was = 0; for (int g = 0; g < fmax; g++) { if (tlt_scene() == SC_OVER) return 1; step(0);
  if (tlt_ending() && !was) { was = 1; if (dumpDeaths && deathN < 12) { char n[32]; snprintf(n, sizeof n, "death_%02d", deathN++); dump(n); } } } return 0; }
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  tl_init(1234); if (getenv("FPS")) DT = 1.f / (float)atof(getenv("FPS"));
  if (!strcmp(mode, "shots")) {
    ticks(0, 20); dump("01_title");
    tap(TL_PLAY); noise = 0.3f; ticks(0, 60); dump("02_play");
    ticks(0, 60 * 8); dump("03_play8s");
    tlt_level(60); ticks(0, 60 * 6); dump("04_later");
    tap(TL_LEFT); dump("05_pause"); tap(TL_LEFT);
    noise = 9; play_out(60 * 300); ticks(0, 30); dump("06_over");
    tap(TL_LEFT); ticks(0, 5); dump("07_title_later");
    printf("save size %u bytes, check failures %ld\n", tl_save_size(), bad);
  }
  if (!strcmp(mode, "dirty")) {
    noise = argc > 2 ? (float)atof(argv[2]) : 0.3f;
    tlt_start(); step(0); reset(); for (int i = 0; i < 60 * 40 && tlt_scene() == SC_PLAY; i++) step(0); report("playing, first 40 s:");
    tlt_start(); tlt_level(90); step(0); step(0); reset(); for (int i = 0; i < 60 * 30 && tlt_scene() == SC_PLAY; i++) step(0); report("playing, later and faster:");
    tlt_scene_set(SC_TITLE); ticks(0, 5); reset(); ticks(0, 60); report("title:");
    printf("frames where the copied screen was wrong: %ld, check failures %ld\n", mism, bad);
  }
  if (!strcmp(mode, "abuse")) {
    const char *nm[5] = { "", "no input", "random mashing", "spinning one way", "swaying" };
    for (policy = 1; policy <= 4; policy++) for (int k = 0; k < 3; k++) { tlt_seed(90 + k); tlt_start(); int over = play_out(60 * 300);
      char st[200] = ""; tlt_stats(st); printf("%-17s %5.1f s  %-24s %s\n", nm[policy], tlt_time(), over ? tlt_why() : "(still going at 5 min)", st); ticks(0, 2); tap(TL_LEFT); ticks(0, 3); }
    printf("check failures %ld\n", bad);
  }
  if (!strcmp(mode, "bot")) {
    dumpDeaths = getenv("DEATHS") != 0; noise = argc > 2 ? (float)atof(argv[2]) : 1; int games = argc > 3 ? atoi(argv[3]) : 10; double sum = 0, tsum = 0;
    for (int k = 0; k < games; k++) { tlt_seed(50 + k); tlt_start(); int over = play_out(60 * 900); sum += tlt_score(); tsum += tlt_time();
      char st[200] = ""; tlt_stats(st);
      printf("game %2d: score %5u  %5.1f s  %-22s %s\n", k, tlt_score(), tlt_time(), over ? tlt_why() : "(still going at 15 min)", st);
      ticks(0, 2); tap(TL_LEFT); ticks(0, 3); }
    printf("average score %.0f, average %.0f s, check failures %ld\n", sum / games, tsum / games, bad);
  }
  return 0;
}
