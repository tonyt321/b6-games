/* Batterflip desktop test runner: screenshots, a partial-update check and an autopilot.
 * gcc -std=c99 -DBF_TEST -O2 c/bf.c c/test/host.c -lm -o bftest && ./bftest shots|dirty|bot */
#include "../bf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int bft_scene(void); int bft_state(void); int bft_stack(void); uint32_t bft_score(void); float bft_bot_hold(void);
void bft_start(void); void bft_scene_set(int); void bft_seed(uint32_t); void bft_setscore(uint32_t); void bft_noise(float); int bft_bot(void);
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER };
static const char *outdir = "shots";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = bf_framebuffer(); const uint32_t *pal = bf_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0; static BfRect RR[64]; static uint8_t shadow[76800];
static void count(void) { int n = bf_dirty_rects(RR, 64); const uint8_t *fb = bf_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; if (a > worst) worst = a; }
#define DT (1.f / 60)
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) { bf_tick(b, DT); count(); } }
static void tap(uint32_t b) { bf_tick(b, DT); count(); bf_tick(0, DT); count(); }
static void reset(void) { dirtyArea = frames = worst = 0; }
static void report(const char *what) { printf("%-30s %5.1f%% of the screen per frame on average, worst frame %4.1f%%\n", what, frames ? 100.0 * dirtyArea / frames / 76800 : 0, 100.0 * worst / 76800); reset(); }
static int holdLeft = 0;
/* the autopilot presses, holds for its chosen time, then lets go */
static void botstep(void) { if (!holdLeft && bft_bot()) holdLeft = 1 + (int)(bft_bot_hold() * 60 + 0.5f); uint32_t b = holdLeft ? BF_PLAY : 0; if (holdLeft) holdLeft--; bf_tick(b, DT); count(); }
static int play_out(int frames_max) { for (int g = 0; g < frames_max; g++) { if (bft_scene() == SC_OVER) return 1; botstep(); } return 0; }
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  bf_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 20); dump("01_title");
    tap(BF_PLAY); ticks(0, 30); dump("02_play");
    for (int i = 0; i < 600 && bft_state() != 3; i++) botstep(); for (int i = 0; i < 14; i++) botstep(); dump("03_flipping");
    for (int i = 0; i < 60 * 30 && bft_stack() < 6; i++) botstep(); for (int i = 0; i < 20; i++) botstep(); dump("04_stack6");
    for (int i = 0; i < 600 && bft_state() != 1; i++) botstep(); for (int i = 0; i < 10; i++) botstep(); dump("05_sliding");
    tap(BF_LEFT); dump("06_pause"); tap(BF_LEFT);
    bft_noise(9); for (int i = 0; i < 60 * 30 && bft_stack() < 8 && bft_scene() == SC_PLAY; i++) botstep(); dump("07_messy_stack");
    bft_noise(30); play_out(60 * 300); ticks(0, 30); dump("08_over");
    tap(BF_LEFT); ticks(0, 5); dump("09_title_later");
    printf("save size %u bytes\n", bf_save_size());
  }
  if (!strcmp(mode, "dirty")) {
    bft_start(); ticks(0, 30); reset(); ticks(0, 120); report("idle while playing:");
    bft_noise(3); bft_start(); reset(); for (int i = 0; i < 60 * 40 && bft_scene() == SC_PLAY; i++) botstep(); report("playing, first 40 s:");
    bft_start(); bft_setscore(60); reset(); for (int i = 0; i < 60 * 30 && bft_scene() == SC_PLAY; i++) botstep(); report("playing at score 60+:");
    bft_scene_set(SC_TITLE); ticks(0, 5); reset(); ticks(0, 60); report("title:");
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  if (!strcmp(mode, "bot")) {
    float e = argc > 2 ? (float)atof(argv[2]) : 4; bft_noise(e); double sum = 0;
    for (int k = 0; k < 10; k++) { bft_seed(50 + k); bft_start(); int over = play_out(60 * 600); sum += bft_score(); printf("game %d: score %u%s\n", k, bft_score(), over ? "" : " (still going after 10 minutes)"); }
    printf("average score %.0f\n", sum / 10);
  }
  return 0;
}
