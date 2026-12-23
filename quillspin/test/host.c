/* Quillspin desktop test runner: screenshots, a partial-update check and an autopilot.
 * gcc -std=c99 -DQS_TEST -O2 c/qs.c c/test/host.c -lm -o qstest && ./qstest shots|dirty|bot */
#include "../qs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int qst_scene(void); int qst_state(void); int qst_stage(void); uint32_t qst_score(void); int qst_apples(void);
void qst_start(int); void qst_scene_set(int); void qst_seed(uint32_t); void qst_give(int); void qst_bot_cfg(float, float); int qst_bot(void);
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER, SC_HELP };
enum { ST_INTRO, ST_AIM, ST_FLY, ST_CLEAR, ST_FAIL };
static const char *outdir = "shots";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = qs_framebuffer(); const uint32_t *pal = qs_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0; static QsRect RR[64]; static uint8_t shadow[76800];
static void count(void) { int n = qs_dirty_rects(RR, 64); const uint8_t *fb = qs_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; if (a > worst) worst = a; }
#define DT (1.f / 60)
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) { qs_tick(b, DT); count(); } }
static void tap(uint32_t b) { qs_tick(b, DT); count(); qs_tick(0, DT); count(); }
static void reset_stats(void) { dirtyArea = 0; frames = 0; worst = 0; }
static void report(const char *what) { printf("%-34s %5.1f%% of the screen per frame on average, worst frame %4.1f%%\n", what, frames ? 100.0 * dirtyArea / frames / 76800 : 0, 100.0 * worst / 76800); reset_stats(); }
static uint32_t held = 0;
static void botstep(void) { uint32_t b = qst_bot() && !held ? QS_PLAY : 0; held = b; qs_tick(b, DT); count(); }
static int play_until_over(int maxStage) { for (int g = 0; g < 60 * 3000; g++) { if (qst_scene() == SC_OVER) return qst_stage(); if (qst_stage() > maxStage) return qst_stage(); botstep(); } return -1; }
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  qs_init(4321);
  if (!strcmp(mode, "shots")) {
    ticks(0, 40); dump("01_title");
    tap(QS_PLAY); ticks(0, 2); dump("02_help"); tap(QS_PLAY); tap(QS_PLAY); tap(QS_PLAY); ticks(0, 10); dump("03_stage1");
    ticks(0, 40); dump("04_aim");
    for (int i = 0; i < 4; i++) { while (!qst_bot()) { qs_tick(0, DT); count(); } tap(QS_PLAY); ticks(0, 20); }
    dump("05_stuck"); while (!qst_bot()) { qs_tick(0, DT); count(); } qs_tick(QS_PLAY, DT); qs_tick(0, DT); dump("06_flying");
    while (qst_state() != ST_CLEAR && qst_scene() == SC_PLAY) botstep(); ticks(0, 8); dump("07_clear"); ticks(0, 30); dump("08_clear2");
    qst_seed(77); qst_start(5); ticks(0, 20); dump("09_boss"); ticks(0, 40); dump("10_boss_spin");
    qst_start(8); ticks(0, 60); dump("11_mushroom");
    qst_start(13); ticks(0, 60); for (int i = 0; i < 5; i++) { while (!qst_bot()) { qs_tick(0, DT); count(); } tap(QS_PLAY); ticks(0, 10); } dump("12_orange");
    qst_start(17); ticks(0, 60); dump("13_sunflower");
    qst_start(22); ticks(0, 60); dump("14_moon");
    /* a bounce */
    qst_start(9); ticks(0, 60); qst_bot_cfg(-1, 0); for (int g = 0; g < 4000 && qst_state() != ST_FAIL; g++) botstep(); ticks(0, 20); dump("15_fail"); ticks(0, 80); dump("16_over"); qst_bot_cfg(14, 0);
    tap(QS_LEFT); qst_give(60); ticks(0, 2); dump("17_title_later");
    qst_start(11); ticks(0, 30); tap(QS_LEFT); dump("18_pause");
    printf("save size %u bytes\n", qs_save_size());
  }
  if (!strcmp(mode, "dirty")) {
    qst_seed(5); qst_start(1); ticks(0, 60); reset_stats(); ticks(0, 120); report("stage 1, just spinning:");
    qst_start(1); reset_stats(); play_until_over(4); report("stages 1-4, throwing:");
    qst_seed(9); qst_start(11); reset_stats(); play_until_over(14); report("stages 11-14, throwing:");
    qst_start(16); ticks(0, 60); reset_stats(); ticks(0, 180); report("sunflower (stage 16), spinning:");
    qs_set_lowfx(1); qst_start(1); reset_stats(); play_until_over(4); report("stages 1-4 with low effects:"); qs_set_lowfx(0);
    qst_scene_set(SC_TITLE); ticks(0, 5); reset_stats(); ticks(0, 120); report("title (target spinning):");
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  if (!strcmp(mode, "bot")) {
    /* margin = how much clear space the autopilot wants, late = its reaction delay in seconds */
    float margin = argc > 2 ? (float)atof(argv[2]) : 14, late = argc > 3 ? (float)atof(argv[3]) : 0;
    qst_bot_cfg(margin, late);
    double sum = 0; int runs = 20;
    for (int k = 0; k < runs; k++) { qst_seed(300 + k * 7); qst_start(1); int s = play_until_over(60); sum += s; printf("run %2d: reached stage %d, score %u, apples %d\n", k, s, qst_score(), qst_apples()); }
    printf("average stage reached %.1f\n", sum / runs);
  }
  return 0;
}
