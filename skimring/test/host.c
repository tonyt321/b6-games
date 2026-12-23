/* Skimring desktop test runner: screenshots, an autopilot, and a check of the partial screen updates.
 * gcc -std=c99 -DSK_TEST -O2 c/sk.c c/test/host.c -lm -o sktest && ./sktest shots|bot|dirty */
#include "../sk.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int skt_scene(void); int skt_stage(void); int skt_hp(void); uint32_t skt_score(void); int skt_rings(void); float skt_time(void);
void skt_start(int); void skt_scene_set(int); int skt_bot(int, float, int *);
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER, SC_HELP };
static const char *outdir = "shots";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = sk_framebuffer(); const uint32_t *pal = sk_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0, rectsTotal = 0; static SkRect RR[64]; static uint8_t shadow[76800];
static void count(void) { int n = sk_dirty_rects(RR, 64); const uint8_t *fb = sk_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; rectsTotal += n; if (a > worst) worst = a; }
static const float DT = 1.f / 30;
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) { sk_tick(b, DT); count(); } }
static void tap(uint32_t b) { sk_tick(b, DT); count(); sk_tick(0, DT); count(); }
static void pct(const char *label) { if (label) printf("%-34s %5.1f%% of the screen per frame on average, worst frame %5.1f%%, %.1f rectangles\n", label,
  frames ? 100.0 * dirtyArea / frames / 76800 : 0, 100.0 * worst / 76800, frames ? (double)rectsTotal / frames : 0); dirtyArea = 0; frames = 0; worst = 0; rectsTotal = 0; }
static int maxT = 3; static float noise = 6;
/* one bot frame; returns 0 when the run is over */
static int bot_frame(void) {
  if (skt_scene() != SC_PLAY) return 0;
  int fl = 0, t = skt_bot(maxT, noise, &fl); if (t) sk_wheel(t);
  sk_tick(fl ? SK_PLAY : 0, DT); count(); if (fl) { sk_tick(0, DT); count(); }
  return 1;
}
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  if (argc > 2) maxT = atoi(argv[2]); if (argc > 3) noise = (float)atof(argv[3]);
  sk_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 5); dump("01_title"); skt_scene_set(SC_HELP); ticks(0, 2); dump("02_help"); tap(SK_PLAY); dump("03_help2"); tap(SK_PLAY);
    skt_start(0); ticks(0, 10); dump("04_start");
    for (int i = 0; i < 260 && bot_frame(); i++); dump("05_still_water");
    for (int i = 0; i < 700 && bot_frame(); i++); dump("06_later");
    skt_start(2); for (int i = 0; i < 400 && bot_frame(); i++); dump("07_fireflies");
    skt_start(4); for (int i = 0; i < 300 && bot_frame(); i++); dump("08_moonrise");
    skt_start(7); for (int i = 0; i < 300 && bot_frame(); i++); dump("09_storm");
    sk_tick(SK_PLAY, DT); sk_tick(0, DT); ticks(0, 6); dump("10_hop");
    tap(SK_LEFT); dump("11_pause"); tap(SK_LEFT);
    while (bot_frame()); ticks(0, 30); dump("12_over");
    printf("save size %u bytes\n", sk_save_size());
  }
  if (!strcmp(mode, "bot")) {
    int runs = argc > 4 ? atoi(argv[4]) : 10; double sw = 0, ss = 0, st = 0;
    for (int k = 0; k < runs; k++) { sk_init(100 + k * 7); skt_start(0); long f = 0; while (bot_frame() && f < 30 * 600) f++;
      printf("run %d: reached stage %d, score %u, rings %d, %.1f s\n", k, skt_stage(), skt_score(), skt_rings(), skt_time()); sw += skt_stage(); ss += skt_score(); st += skt_time(); }
    printf("average: stage %.1f, score %.0f, %.0f s per run\n", sw / runs, ss / runs, st / runs);
  }
  if (!strcmp(mode, "dirty")) {
    ticks(0, 3); pct(0); ticks(0, 60); pct("title (Skeet circling)");
    for (int i = 0; i < 60; i++) { if (i % 3 == 0) sk_wheel(1); sk_tick(0, DT); count(); } pct("title, scrolling the menu");
    skt_start(0); ticks(0, 2); pct(0); for (int i = 0; i < 590 && bot_frame(); i++); pct("play, first 20 s (bot)");
    skt_start(3); ticks(0, 2); pct(0); for (int i = 0; i < 590 && bot_frame(); i++); pct("play, dusk (bot)");
    skt_start(7); ticks(0, 2); pct(0); for (int i = 0; i < 590 && bot_frame(); i++); pct("play, storm (bot)");
    skt_start(1); ticks(0, 2); pct(0); for (int i = 0; i < 60; i++) { sk_wheel(2); sk_tick(0, DT); count(); } pct("play, spinning fast");
    sk_set_lowfx(1); skt_start(3); ticks(0, 2); pct(0); for (int i = 0; i < 590 && bot_frame(); i++); pct("play, dusk, low effects"); sk_set_lowfx(0);
    skt_start(0); ticks(0, 2); pct(0); for (int i = 0; i < 1200 && bot_frame(); i++); pct("play, 40 s across a pond change");
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  return 0;
}
