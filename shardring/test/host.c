/* SHARDRING desktop test runner: screenshots, an autopilot, and a check of the partial screen updates.
 * gcc -std=c99 -DSR_TEST -O2 c/sr.c c/test/host.c -lm -o srtest && ./srtest shots|bot|dirty */
#include "../sr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int srt_scene(void); void srt_start(void); void srt_scene_set(int); uint32_t srt_score(void); int srt_level(void);
int srt_bot(float skill, int *press); void srt_level_set(int); void srt_report(void); float srt_time(void);
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER, SC_HELP };
static const char *outdir = "shots";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = sr_framebuffer(); const uint32_t *pal = sr_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0, rectsTotal = 0; static SRRect RR[96]; static uint8_t shadow[76800];
static void count(void) { int n = sr_dirty_rects(RR, 96); const uint8_t *fb = sr_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; rectsTotal += n; if (a > worst) worst = a; }
static const float DT = 1.f / 30;
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) { sr_tick(b, DT); count(); } }
static void tap(uint32_t b) { sr_tick(b, DT); count(); sr_tick(0, DT); count(); }
static void pct(const char *label) { if (label) printf("%-36s %5.1f%% of the screen per frame on average, worst frame %5.1f%%\n", label,
  frames ? 100.0 * dirtyArea / frames / 76800 : 0, 100.0 * worst / 76800); dirtyArea = 0; frames = 0; worst = 0; rectsTotal = 0; }
static float skill = 1;
static int bot_frame(void) {
  if (srt_scene() != SC_PLAY) return 0;
  int pr = 0, t = srt_bot(skill, &pr); if (t) sr_wheel(t);
  sr_tick(pr ? SR_PLAY : 0, DT); count();
  return 1;
}
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  if (argc > 2) skill = (float)atof(argv[2]);
  sr_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 5); dump("01_title"); srt_scene_set(SC_HELP); ticks(0, 2); dump("02_help"); tap(SR_PLAY); dump("03_help2"); tap(SR_PLAY); tap(SR_PLAY);
    srt_start(); ticks(0, 6); dump("04_start");
    for (int i = 0; i < 300 && bot_frame(); i++); dump("05_play");
    for (int i = 0; i < 600 && bot_frame(); i++); dump("06_later");
    srt_start(); srt_level_set(5); for (int i = 0; i < 200 && bot_frame(); i++); dump("07_level5");
    srt_start(); srt_level_set(10); for (int i = 0; i < 200 && bot_frame(); i++); dump("08_level10");
    tap(SR_LEFT); dump("09_pause"); tap(SR_LEFT);
    skill = 0.3f; { long f = 0; while (bot_frame() && f++ < 30 * 900); } ticks(0, 30); dump("10_over");
    printf("save size %u bytes\n", sr_save_size());
  }
  if (!strcmp(mode, "bot")) {
    int runs = argc > 3 ? atoi(argv[3]) : 10; double sl = 0, ss = 0, st = 0;
    for (int k = 0; k < runs; k++) { sr_init(100 + k * 7); srt_start(); long f = 0; while (bot_frame() && f < 30 * 900) f++;
      printf("run %d: %s %d, score %u, %.1f s%s\n", k, "level", srt_level(), srt_score(), srt_time(), f >= 30 * 900 ? " (stopped at 15 min)" : ""); sl += srt_level(); ss += srt_score(); st += srt_time(); }
    printf("average: level %.1f, score %.0f, %.0f s per run\n", sl / runs, ss / runs, st / runs);
    srt_report();
  }
  if (!strcmp(mode, "dirty")) {
    ticks(0, 3); pct(0); ticks(0, 90); pct("title, idle");
    for (int i = 0; i < 60; i++) { if (i % 3 == 0) sr_wheel(1); sr_tick(0, DT); count(); } pct("title, scrolling the menu");
    srt_start(); ticks(0, 2); pct(0); for (int i = 0; i < 900 && bot_frame(); i++); pct("play, first 30 s (autopilot)");
    srt_start(); srt_level_set(5); ticks(0, 2); pct(0); for (int i = 0; i < 900 && bot_frame(); i++); pct("play, level 5 (autopilot)");
    srt_start(); srt_level_set(10); ticks(0, 2); pct(0); for (int i = 0; i < 900 && bot_frame(); i++); pct("play, level 10 (autopilot)");
    srt_start(); ticks(0, 2); pct(0); for (int i = 0; i < 60; i++) { sr_wheel(3); sr_tick(0, DT); count(); } pct("play, spinning the wheel fast");
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  if (!strcmp(mode, "seq")) {   /* consecutive frames from a bot run: seq skill startFrame [level] */
    int start = argc > 3 ? atoi(argv[3]) : 200; srt_start(); if (argc > 4) srt_level_set(atoi(argv[4]));
    for (int i = 0; i < start && bot_frame(); i++);
    for (int i = 0; i < 16 && bot_frame(); i++) { char nm[32]; snprintf(nm, sizeof nm, "s%02d", i); dump(nm); }
  }
  if (!strcmp(mode, "fuzz")) {   /* random presses and spins through every screen, many seeds */
    unsigned r = 7; long n = argc > 3 ? atol(argv[3]) : 200000;
    for (long i = 0; i < n; i++) { r = r * 1103515245u + 12345u; unsigned v = r >> 16;
      if (v % 7 == 0) sr_wheel((int)(v % 11) - 5);
      uint32_t b = (v % 13 == 0) ? SR_PLAY : (v % 29 == 0) ? SR_CENTER : (v % 97 == 0) ? SR_LEFT : 0;
      float dt = (v % 50 == 0) ? 0.2f : (v % 3 == 0 ? 1.f / 60 : 1.f / 30);
      sr_tick(b, dt); count(); if (i % 50000 == 0) sr_init(r); }
    printf("fuzz done, %ld frames, wrong copies %ld\n", n, mism);
  }
  return 0;
}
