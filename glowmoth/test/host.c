/* Glowmoth desktop test runner: screenshots, an autopilot, and a check of the partial screen updates.
 * gcc -std=c99 -DGM_TEST -O2 c/gm.c c/test/host.c -lm -o gmtest && ./gmtest shots|bot|dirty [outdir] */
#include "../gm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int gmt_scene(void); int gmt_score(void); int gmt_stage(void); int gmt_runglow(void); void gmt_auto(int, float); void gmt_setglow(uint32_t);
void gmt_scene_set(int); void gmt_score_set(int);
enum { SC_TITLE, SC_HELP, SC_READY, SC_PLAY, SC_DEAD, SC_OVER, SC_PAUSE };
static const char *outdir = "shots";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = gm_framebuffer(); const uint32_t *pal = gm_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0, rectsAll = 0, maxRects = 0; static GmRect RR[96]; static uint8_t shadow[76800];
static void count(void) { int n = gm_dirty_rects(RR, 96); const uint8_t *fb = gm_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; if (a > worst && a < 76800) worst = a; rectsAll += n; if (n > maxRects) maxRects = n; }
static void tick(uint32_t b) { gm_tick(b, 1.f / 60); count(); }
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) tick(b); }
static void tap(uint32_t b) { tick(b); tick(0); }
static void reset_stats(void) { dirtyArea = 0; frames = 0; worst = 0; rectsAll = 0; maxRects = 0; }
static void report(const char *what) { printf("%-28s %5.1f%% of the screen per frame on average, worst frame %4.1f%%, %.1f rectangles per frame (most %ld)\n", what,
  frames ? 100.0 * dirtyArea / frames / 76800 : 0, 100.0 * worst / 76800, frames ? (double)rectsAll / frames : 0, maxRects); reset_stats(); }
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots"; if (argc > 2) outdir = argv[2];
  gm_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 5); dump("01_title"); gm_wheel(3); ticks(0, 2); dump("02_title_locked"); gm_wheel(-3); ticks(0, 2);
    tap(GM_RIGHT); dump("03_help"); tap(GM_PLAY); dump("04_help2"); tap(GM_PLAY); dump("05_help3"); tap(GM_PLAY);
    tap(GM_PLAY); ticks(0, 3); dump("06_ready"); tap(GM_PLAY); gmt_auto(1, 0); ticks(0, 200); dump("07_flying"); ticks(0, 300); dump("08_flying2");
    tap(GM_LEFT); dump("09_pause"); tap(GM_LEFT);
    gmt_score_set(10); ticks(0, 120); dump("10_deep_night"); gmt_score_set(25); ticks(0, 200); dump("11_mistway"); gmt_score_set(50); ticks(0, 200); dump("12_starfall");
    gmt_auto(0, 0); while (gmt_scene() != SC_OVER) tick(0); ticks(0, 50); dump("13_over");
    gmt_setglow(400); tap(GM_LEFT); gm_wheel(9); ticks(0, 2); dump("14_title_look");
    printf("save size %u bytes\n", gm_save_size());
  }
  if (!strcmp(mode, "bot")) {
    float noise = argc > 3 ? (float)atof(argv[3]) : 6; int runs = 40, hist[6] = { 0 }; long sum = 0; int best = 0, glow = 0;
    tap(GM_PLAY); gmt_auto(1, noise);
    for (int r = 0; r < runs; r++) {
      while (gmt_scene() != SC_PLAY) gm_tick(0, 1.f / 60);
      int guard = 0; while (gmt_scene() == SC_PLAY && guard++ < 60 * 60 * 20) gm_tick(0, 1.f / 60);
      int s = gmt_score(); sum += s; if (s > best) best = s; glow += gmt_runglow(); hist[s < 10 ? 0 : s < 25 ? 1 : s < 50 ? 2 : s < 100 ? 3 : s < 200 ? 4 : 5]++;
      while (gmt_scene() != SC_OVER) gm_tick(0, 1.f / 60);
    }
    printf("autopilot (aim error %.0f px): %d runs, mean score %.1f, best %d, glow %d\n", noise, runs, (double)sum / runs, best, glow);
    printf("  under 10: %d   10-24: %d   25-49: %d   50-99: %d   100-199: %d   200+: %d\n", hist[0], hist[1], hist[2], hist[3], hist[4], hist[5]);
  }
  if (!strcmp(mode, "dirty")) {
    ticks(0, 30); reset_stats(); ticks(0, 120); report("title screen");
    tap(GM_PLAY); ticks(0, 10); reset_stats(); ticks(0, 120); report("waiting to start");
    tap(GM_PLAY); gmt_auto(1, 0); ticks(0, 30); reset_stats(); ticks(0, 600); report("flying, Dusk Shallows");
    gmt_score_set(10); ticks(0, 60); reset_stats(); ticks(0, 600); report("flying, Deep Night");
    gmt_score_set(26); ticks(0, 60); reset_stats(); ticks(0, 600); report("flying, Mistway (swaying)");
    gmt_score_set(55); ticks(0, 60); reset_stats(); ticks(0, 600); report("flying, Starfall");
    /* long autopilot session with the copy check */
    gmt_auto(1, 14); for (int k = 0; k < 10; k++) { while (gmt_scene() != SC_OVER) tick(0); ticks(0, 60); }
    report("10 whole runs incl. menus");
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  return 0;
}
