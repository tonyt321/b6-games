/* Mossputt desktop test runner: screenshots, a partial-update check, and an autopilot that plays every hole.
 * gcc -std=c99 -DMP_TEST -O2 c/mp.c c/test/host.c -lm -o mptest && ./mptest shots|dirty|bot|round */
#include "../mp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int mpt_scene(void); int mpt_state(void); int mpt_shots(void); int mpt_last(void); int mpt_par(int); int mpt_stars(void); int mpt_nseg(void);
void mpt_hole(int); void mpt_round(int); void mpt_scene_set(int); void mpt_best(int, int); void mpt_open(int); void mpt_bot(float, float);
enum { SC_TITLE, SC_GARDEN, SC_PICK, SC_CARD, SC_PLAY, SC_PAUSE, SC_DONE, SC_ROUND, SC_HELP, SC_BALLS };
enum { ST_AIM, ST_METER, ST_ROLL, ST_WATER, ST_SINK };
static const char *outdir = "/home/user/shots/mp";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = mp_framebuffer(); const uint32_t *pal = mp_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0, worst = 0; static MpRect RR[64]; static uint8_t shadow[76800];
static void count(void) { int n = mp_dirty_rects(RR, 64); const uint8_t *fb = mp_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; if (a > worst) worst = a; }
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) { mp_tick(b, 1.f / 30); count(); } }
static void tap(uint32_t b) { mp_tick(b, 1.f / 30); count(); mp_tick(0, 1.f / 30); count(); }
static void spin(int t) { mp_wheel(t); mp_tick(0, 1.f / 30); count(); }
static double pct(void) { double v = frames ? 100.0 * dirtyArea / frames / 76800 : 0; dirtyArea = 0; frames = 0; return v; }
static double worstp(void) { double v = 100.0 * worst / 76800; worst = 0; return v; }
/* plays the current hole with the autopilot; returns strokes */
static int play_hole(float nd, float np) {
  for (int guard = 0; guard < 20000; guard++) {
    int s = mpt_scene();
    if (s == SC_DONE) return mpt_last();
    if (s == SC_CARD) { tap(MP_PLAY); continue; }
    if (s == SC_PLAY && mpt_state() == ST_AIM) mpt_bot(nd, np);
    mp_tick(0, 1.f / 30); count();
  }
  return 99;
}
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  mp_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 3); dump("01_title");
    int pick[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17 };
    for (int i = 0; i < 18; i++) { char n[40]; mpt_hole(pick[i]); ticks(0, 2); snprintf(n, sizeof n, "h%02d", i + 1); dump(n); }
    mpt_hole(2); for (int i = 0; i < 12; i++) spin(1); ticks(0, 2); dump("20_aim"); tap(MP_PLAY); ticks(0, 14); dump("21_meter");
    tap(MP_PLAY); ticks(0, 10); dump("22_rolling"); ticks(0, 200); dump("23_rest");
    mpt_round(0); ticks(0, 2); dump("24_card");
    play_hole(0, 0); ticks(0, 20); dump("25_done");
    mpt_scene_set(SC_GARDEN); ticks(0, 2); dump("26_garden"); mpt_scene_set(SC_BALLS); ticks(0, 2); dump("27_balls"); mpt_scene_set(SC_HELP); ticks(0, 2); dump("28_help");
    mpt_hole(14); ticks(0, 2); dump("29_burrow");
    printf("save size %u bytes\n", mp_save_size());
  }
  if (!strcmp(mode, "bot")) {
    float nd = argc > 2 ? (float)atof(argv[2]) : 0, np = argc > 3 ? (float)atof(argv[3]) : 0; int reps = argc > 4 ? atoi(argv[4]) : 4;
    int tot = 0, ptot = 0;
    for (int h = 0; h < 18; h++) { int sum = 0, mn = 99, mx = 0; for (int k = 0; k < reps; k++) { mpt_hole(h); int s = play_hole(nd, np); sum += s; if (s < mn) mn = s; if (s > mx) mx = s; }
      printf("hole %2d par %d  avg %.2f  min %d max %d\n", h + 1, mpt_par(h), (double)sum / reps, mn, mx); fflush(stdout); tot += sum; ptot += mpt_par(h) * reps; }
    printf("total avg %.2f vs par %.2f per 18\n", (double)tot / reps, (double)ptot / reps);
  }
  if (!strcmp(mode, "dirty")) {
    /* a real round played with the wheel and buttons through the meter */
    for (int h = 0; h < 18; h++) {
      mpt_hole(h); pct(); ticks(0, 5); pct(); worstp();
      for (int i = 0; i < 40; i++) spin(i < 20 ? 1 : -1); double aim = pct();
      tap(MP_PLAY); ticks(0, 25); double met = pct(); tap(MP_LEFT); pct(); worstp();
      mpt_bot(0, 0); ticks(0, 1); pct(); int f = 0; while (mpt_state() == ST_ROLL && f < 900) { ticks(0, 1); f++; } double roll = pct(); double wr = worstp();
      ticks(0, 30); double idle = pct();
      printf("hole %2d  aim %.1f%%  meter %.1f%%  rolling %.1f%% (worst frame %.1f%%)  idle %.1f%%\n", h + 1, aim, met, roll, wr, idle);
    }
    printf("copy mismatches %ld\n", mism);
  }
  if (!strcmp(mode, "round")) {
    float nd = argc > 2 ? (float)atof(argv[2]) : 2, np = argc > 3 ? (float)atof(argv[3]) : 0.03f;
    for (int g = 0; g < 3; g++) { mpt_open(3); mpt_round(g); int tot = 0; for (int h = 0; h < 6; h++) { int s = play_hole(nd, np); tot += s; ticks(0, 15); tap(MP_PLAY); }
      printf("garden %d total %d  scene %d stars %d\n", g + 1, tot, mpt_scene(), mpt_stars()); ticks(0, 20); tap(MP_PLAY); }
  }
  return 0;
}
