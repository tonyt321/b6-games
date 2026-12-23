/* Hookloft desktop test runner: screenshots, a stage solver check, an autopilot, and a partial-update check.
 * gcc -std=c99 -DHL_TEST -O2 c/hl.c c/test/host.c -lm -o hltest && ./hltest shots|solve|bot|dirty */
#include "../hl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int hlt_scene(void); int hlt_phase(void); int hlt_stage(void); int hlt_lives(void); uint32_t hlt_score(void); int hlt_mode(void);
void hlt_scene_set(int); void hlt_run(uint32_t); void hlt_goto(int); int hlt_build(uint32_t, int); int hlt_nodes(void); int hlt_nhooks(void); int hlt_types(int);
int hlt_bot_press(int jitter); int hlt_tries(void); void hlt_dbg(void);
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER, SC_HELP, SC_LOOKS };
enum { PH_INTRO, PH_GO, PH_CLEAR, PH_FALL };
static const char *outdir = "/home/user/shots/hl";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = hl_framebuffer(); const uint32_t *pal = hl_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0; static HlRect RR[64]; static uint8_t shadow[76800];
static void count(void) { int n = hl_dirty_rects(RR, 64); const uint8_t *fb = hl_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; if (a > worst) worst = a; }
static double pct(void) { double v = frames ? 100.0 * dirtyArea / frames / 76800 : 0; dirtyArea = 0; frames = 0; return v; }
static double worstpct(void) { double v = 100.0 * worst / 76800; worst = 0; return v; }
static const float DT = 1.f / 30;
static void tick(uint32_t b) { hl_tick(b, DT); count(); }
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) tick(b); }
static void tap(uint32_t b) { tick(b); tick(0); }
static int prevb = 0, jit = 0;
static void bot_tick(void) { uint32_t b = hlt_bot_press(jit) ? HL_PLAY : 0; if (b && prevb) b = 0; prevb = b; tick(b); }
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  hl_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 5); dump("01_title"); hlt_run(99); ticks(0, 3); dump("02_intro"); ticks(0, 40); dump("03_stand");
    tap(HL_PLAY); ticks(0, 8); dump("04_jump");
    for (int i = 0; i < 400 && hlt_mode() != 2; i++) bot_tick(); ticks(0, 6); dump("05_hang");
    for (int i = 0; i < 2000 && hlt_phase() != PH_CLEAR; i++) bot_tick(); ticks(0, 3); dump("06_clear");
    int show[4] = { 6, 11, 17, 24 };
    for (int k = 0; k < 4; k++) { char n[40]; hlt_goto(show[k]); ticks(0, 40); for (int i = 0; i < 70; i++) bot_tick(); snprintf(n, sizeof n, "1%d_stage%d", k, show[k] + 1); dump(n); }
    hlt_goto(3); ticks(0, 40); for (int i = 0; i < 300 && hlt_phase() == PH_GO; i++) tick(i == 8 ? HL_PLAY : 0); ticks(0, 10); dump("15_fall");
    tap(HL_LEFT); dump("16_pause"); tap(HL_LEFT);
    hlt_scene_set(SC_OVER); ticks(0, 3); dump("17_over");
    hlt_scene_set(SC_LOOKS); ticks(0, 3); dump("18_looks"); hlt_scene_set(SC_HELP); ticks(0, 3); dump("19_help");
    printf("save size %u bytes\n", hl_save_size());
  }
  if (!strcmp(mode, "solve")) {
    /* how often the first layout is crossable, and how long the solver takes */
    int N = argc > 2 ? atoi(argv[2]) : 200; int buckets[5] = { 0, 5, 12, 20, 35 };
    for (int b = 0; b < 5; b++) { int ok = 0; long nodes = 0; double t0 = (double)clock() / CLOCKS_PER_SEC; int hooks = 0, rusty = 0, slide = 0;
      for (int k = 0; k < N; k++) { ok += hlt_build(1000 + k * 17, buckets[b] + (k % 5)); nodes += hlt_tries(); hooks += hlt_nhooks(); rusty += hlt_types(1); slide += hlt_types(2); }
      double t1 = (double)clock() / CLOCKS_PER_SEC;
      printf("stages %2d-%2d: crossable %d/%d, %.1f ms per stage to build, avg hooks %.1f (rusty %.1f, sliding %.1f)\n", buckets[b] + 1, buckets[b] + 5, ok, N, 1000 * (t1 - t0) / N, (double)hooks / N, (double)rusty / N, (double)slide / N); printf("   avg tries %.1f  ", (double)nodes / N); hlt_dbg(); }
  }
  if (!strcmp(mode, "bot")) {
    /* whole runs with human-like timing errors */
    int j0 = argc > 2 ? atoi(argv[2]) : 0, j1 = argc > 3 ? atoi(argv[3]) : 3, runs = argc > 4 ? atoi(argv[4]) : 12;
    for (int j = j0; j <= j1; j++) { jit = 0; long st = 0; int best = 0;
      for (int r = 0; r < runs; r++) { hlt_run(500 + r * 31); int f = 0;
        while (hlt_scene() == SC_PLAY && f < 200000) { if (j && hlt_phase() == PH_GO && f % 37 == 0) jit = (rand() % (2 * j + 1)) - j; bot_tick(); f++; if (hlt_stage() >= 60) break; }
        st += hlt_stage(); if (hlt_stage() > best) best = hlt_stage(); printf("  run %d: %d stages, %.0f s\n", r, hlt_stage(), f * DT); fflush(stdout); }
      printf("timing error up to %d frames: average %.1f stages per run, best %d\n", j, (double)st / runs, best); }
  }
  if (!strcmp(mode, "dirty")) {
    hlt_run(4321); ticks(0, 45); pct(); worstpct(); ticks(0, 30); printf("standing on the bale: %.1f%% of the screen per frame\n", pct());
    long n = 0; while (hlt_stage() < 10 && hlt_scene() == SC_PLAY && n < 100000) { bot_tick(); n++; }
    printf("10 stages of play (swinging, flying, new stages): %.1f%% average (worst %.1f%%)\n", pct(), worstpct());
    hlt_goto(12); ticks(0, 40); pct(); worstpct(); for (int i = 0; i < 300 && hlt_phase() == PH_GO; i++) bot_tick(); printf("swinging only (stage 13, sliding hooks): %.1f%% (worst %.1f%%)\n", pct(), worstpct());
    hl_set_lowfx(1); hlt_goto(12); ticks(0, 40); pct(); for (int i = 0; i < 300 && hlt_phase() == PH_GO; i++) bot_tick(); printf("same with low effects: %.1f%%\n", pct()); hl_set_lowfx(0);
    hlt_scene_set(SC_TITLE); ticks(0, 5); pct(); ticks(0, 60); printf("title (Tilly swinging): %.1f%%\n", pct());
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  return 0;
}
