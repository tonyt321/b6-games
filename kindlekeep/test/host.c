/* Kindlekeep desktop test runner: screenshots, an autopilot, and a check of the partial screen updates.
 * gcc -std=c99 -DKK_TEST -O2 c/kk.c c/test/host.c -lm -o kktest && ./kktest shots|bot|dirty */
#include "../kk.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int kkt_scene(void); int kkt_wave(void); int kkt_hp(void); uint32_t kkt_score(void); int kkt_blocks(void);
void kkt_start(int); void kkt_scene_set(int); void kkt_charge(int); int kkt_bot(int, float, int *);
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER, SC_HELP };
static const char *outdir = "shots";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = kk_framebuffer(); const uint32_t *pal = kk_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0, rectsTotal = 0; static KkRect RR[64]; static uint8_t shadow[76800];
static void count(void) { int n = kk_dirty_rects(RR, 64); const uint8_t *fb = kk_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; rectsTotal += n; if (a > worst) worst = a; }
static const float DT = 1.f / 30;
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) { kk_tick(b, DT); count(); } }
static void tap(uint32_t b) { kk_tick(b, DT); count(); kk_tick(0, DT); count(); }
static void pct(const char *label) { if (label) printf("%-34s %5.1f%% of the screen per frame on average, worst frame %5.1f%%, %.1f rectangles\n", label,
  frames ? 100.0 * dirtyArea / frames / 76800 : 0, 100.0 * worst / 76800, frames ? (double)rectsTotal / frames : 0); dirtyArea = 0; frames = 0; worst = 0; rectsTotal = 0; }
static int maxT = 3; static float noise = 6;
/* one bot frame; returns 0 when the run is over */
static int bot_frame(void) {
  if (kkt_scene() != SC_PLAY) return 0;
  int fl = 0, t = kkt_bot(maxT, noise, &fl); if (t) kk_wheel(t);
  kk_tick(fl ? KK_PLAY : 0, DT); count(); if (fl) { kk_tick(0, DT); count(); }
  return 1;
}
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  if (argc > 2) maxT = atoi(argv[2]); if (argc > 3) noise = (float)atof(argv[3]);
  kk_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 5); dump("01_title"); kkt_scene_set(SC_HELP); ticks(0, 2); dump("02_help"); tap(KK_PLAY); dump("03_help2"); tap(KK_PLAY);
    kkt_start(1); ticks(0, 10); dump("04_wave1");
    for (int i = 0; i < 300; i++) bot_frame(); dump("05_wave_later");
    kkt_start(8); for (int i = 0; i < 400 && bot_frame(); i++); dump("06_wave8");
    kkt_charge(4); for (int i = 0; i < 30 && bot_frame(); i++); dump("07_flare_ready"); kk_tick(KK_PLAY, DT); kk_tick(0, DT); ticks(0, 6); dump("08_flare");
    tap(KK_LEFT); dump("09_pause"); tap(KK_LEFT);
    kkt_start(12); while (bot_frame()); ticks(0, 30); dump("10_over");
    printf("save size %u bytes\n", kk_save_size());
  }
  if (!strcmp(mode, "bot")) {
    /* runs from wave 1 with a human-like speed limit and aim error */
    int runs = argc > 4 ? atoi(argv[4]) : 10; double sw = 0, ss = 0, st = 0;
    for (int k = 0; k < runs; k++) { kk_init(100 + k * 7); kkt_start(1); long f = 0; while (bot_frame()) f++;
      printf("run %d: reached wave %d, score %u, blocks %d, %.0f s\n", k, kkt_wave(), kkt_score(), kkt_blocks(), f * DT); sw += kkt_wave(); ss += kkt_score(); st += f * DT; }
    printf("average: wave %.1f, score %.0f, %.0f s per run\n", sw / runs, ss / runs, st / runs);
  }
  if (!strcmp(mode, "dirty")) {
    ticks(0, 3); pct(0); ticks(0, 60); pct("title, idle");
    for (int i = 0; i < 60; i++) { if (i % 3 == 0) kk_wheel(1); kk_tick(0, DT); count(); } pct("title, scrolling the menu");
    kkt_start(1); ticks(0, 2); pct(0);
    for (int i = 0; i < 900 && bot_frame(); i++); pct("play, waves 1-3 (bot)");
    kkt_start(6); ticks(0, 2); pct(0); for (int i = 0; i < 900 && bot_frame(); i++); pct("play, waves 6-8 (bot)");
    kkt_start(16); ticks(0, 2); pct(0); for (int i = 0; i < 900 && bot_frame(); i++); pct("play, waves 16+ (bot)");
    kkt_start(4); ticks(0, 2); pct(0); for (int i = 0; i < 90; i++) { kk_wheel(2); kk_tick(0, DT); count(); } pct("play, spinning the guard fast");
    kkt_start(6); kkt_charge(4); ticks(0, 2); pct(0); kk_tick(KK_PLAY, DT); count(); ticks(0, 25); pct("a flare going off (0.8 s)");
    kk_set_lowfx(1); kkt_start(6); ticks(0, 2); pct(0); for (int i = 0; i < 900 && bot_frame(); i++); pct("play, waves 6-8, low effects"); kk_set_lowfx(0);
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  return 0;
}
