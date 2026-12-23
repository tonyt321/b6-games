/* Springstep desktop test runner.
 * gcc -std=c99 -DSP_TEST -O2 c/sp.c c/test/host.c -lm -o sptest
 * ./sptest lens | solve | cogs | shots | dirty | endless */
#include "../sp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int spt_scene(void); float spt_x(void); float spt_y(void); int spt_finish(void); int spt_attempt(void); int spt_level_len(int);
void spt_unlock_all(void); void spt_set_scene(int); void spt_sel(int); void spt_start(int, int); void spt_look(int); void spt_cogs(int, int); void spt_endless_seed(uint32_t);
int spt_solve(int, int, int, float, unsigned char *, int *, int *, float *); int spt_cog_reachable(int, int);
static const char *outdir = "/home/user/shots/sp";
static const char *NAMES[7] = { "attic", "clock", "paper", "gutter", "moon", "midnight", "endless" };
static const float SPEED[7] = { 128, 136, 140, 148, 152, 164, 128 };
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = sp_framebuffer(); const uint32_t *pal = sp_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static SpRect RR[64]; static uint8_t shadow[76800]; static long dArea = 0, dFrames = 0, mism = 0, dMax = 0;
static void count(void) { int n = sp_dirty_rects(RR, 64); const uint8_t *fb = sp_framebuffer(); long a = 0;
  for (int i = 0; i < n; i++) { a += RR[i].w * RR[i].h; for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w); }
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); } dArea += a; dFrames++; if (a > dMax) dMax = a; }
static void ticks(uint32_t b, int n, float dt) { for (int i = 0; i < n; i++) sp_tick(b, dt); }
static unsigned char acts[9000];
#define STEP (1.f / 240.f)
/* plays a song with the solver's presses through the real game loop, one sim step per tick */
static int replay(int k, int di, int nacts, int shots, int dirty) {
  spt_start(k, 0); sp_tick(0, 0);
  int s = 0, q = 0, shot = 0, frame = 0; char nm[64];
  int startA = spt_attempt();
  for (long it = 0; it < 400000; it++) {
    int a = s < nacts ? acts[s] : 0;
    sp_tick(a ? 1 : 0, STEP); frame++;
    if (dirty && frame % 8 == 0) count();   /* about 30 frames per second */
    if (++q >= di) { q = 0; s++; }
    if (spt_attempt() != startA) { printf("  replay of %s died at x=%.0f\n", NAMES[k], spt_x()); return 0; }
    if (spt_scene() != 2) { if (shots) { snprintf(nm, sizeof nm, "%s_clear", NAMES[k]); ticks(0, 30, 1 / 60.f); dump(nm); } return 1; }
    if (shots && spt_finish() > 0 && shot < 4) { float f = spt_x() / (spt_finish() * 16.f); if (f > 0.12f + shot * 0.24f) { snprintf(nm, sizeof nm, "%s_%d", NAMES[k], shot); dump(nm); shot++; } }
  }
  return 0;
}
void spt_map(int,int);
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "solve";
  sp_init(12345);
  if (!strcmp(mode, "emap")) { void spt_map_endless(uint32_t,int); spt_map_endless(atoi(argv[2]) * 7919u, atoi(argv[3])); return 0; }
  if (!strcmp(mode, "map")) { spt_map(atoi(argv[2]), atoi(argv[3])); return 0; }
  if (!strcmp(mode, "lens")) {
    for (int k = 0; k < 6; k++) { int c = spt_level_len(k); printf("%-9s %4d columns, %.1f s at %g px/s\n", NAMES[k], c, (c - 3) * 16 / SPEED[k], SPEED[k]); }
    return 0;
  }
  if (!strcmp(mode, "solve")) {
    int only = argc > 2 ? atoi(argv[2]) : -1, bad = 0;
    for (int k = 0; k < 6; k++) {
      if (only >= 0 && k != only) continue;
      int n = 0, cogs = 0; float reach = 0;
      int ok = spt_solve(k, 8, 0, 0, acts, &n, &cogs, &reach);
      printf("%-9s 1/30 s presses: %s", NAMES[k], ok ? "can finish" : "STUCK");
      if (!ok) printf(" at column %.0f of %d", reach / 16, spt_level_len(k));
      printf("\n"); if (!ok) { bad++; continue; }
      int okr = replay(k, 8, n, 0, 0); printf("          replay through the game loop: %s\n", okr ? "finished" : "FAILED");
      int robust = 1;
      for (int ph = 1; ph <= 16; ph += 5) { float r2 = 0; int o2 = spt_solve(k, 20, ph, 0, 0, 0, 0, &r2); if (!o2) { robust = 0; printf("          1/12 s presses, phase %d: stuck at column %.0f\n", ph, r2 / 16); } }
      printf("          1/12 s presses (4 phases): %s\n", robust ? "can finish" : "NOT ALWAYS");
      if (!robust || !okr) bad++;
    }
    return bad;
  }
  if (!strcmp(mode, "cogs")) {
    for (int k = 0; k < 6; k++) { printf("%-9s cogs:", NAMES[k]); for (int b = 0; b < 3; b++) printf(" %s", spt_cog_reachable(k, 1 << b) ? "yes" : "NO"); printf("\n"); }
    return 0;
  }
  if (!strcmp(mode, "endless")) {
    int bad = 0;
    for (int s = 1; s <= (argc > 2 ? atoi(argv[2]) : 6); s++) { spt_endless_seed(s * 7919u); float reach = 0; int ok = spt_solve(6, 8, 0, 150.f, 0, 0, 0, &reach);
      printf("endless seed %d: %s (%.0f columns)\n", s, ok ? "150 s survivable" : "STUCK", reach / 16); if (!ok) bad++; }
    return bad;
  }
  if (!strcmp(mode, "shots") || !strcmp(mode, "dirty")) {
    int shots = !strcmp(mode, "shots");
    char cmd[300]; snprintf(cmd, sizeof cmd, "mkdir -p %s", outdir); if (system(cmd)) {}
    if (shots) {
      ticks(0, 40, 1 / 60.f); dump("title");
      ticks(1, 1, 1 / 60.f); ticks(0, 10, 1 / 60.f); dump("songs_new");
      spt_unlock_all(); spt_cogs(0, 5); spt_cogs(1, 7); spt_cogs(3, 2); ticks(0, 2, 1 / 60.f); dump("songs");
      spt_sel(7); ticks(4, 1, 1 / 60.f); ticks(0, 20, 1 / 60.f); dump("looks"); ticks(2, 1, 1 / 60.f); ticks(0, 2, 1 / 60.f);
      spt_sel(8); ticks(1, 1, 1 / 60.f); ticks(0, 2, 1 / 60.f); dump("help1"); ticks(1, 1, 1 / 60.f); ticks(0, 2, 1 / 60.f); dump("help2"); ticks(1, 1, 1 / 60.f); ticks(0, 2, 1 / 60.f); dump("help3");
      ticks(1, 1, 1 / 60.f); ticks(0, 2, 1 / 60.f);
      for (int i = 0; i < 6; i++) { spt_cogs(i, 0); }
    }
    for (int k = 0; k < 6; k++) {
      int n = 0, cogs = 0; if (!spt_solve(k, 8, 0, 0, acts, &n, &cogs, 0)) { printf("%s: no solution\n", NAMES[k]); continue; }
      if (shots && k == 3) spt_look(4);
      dArea = dFrames = dMax = 0;
      int ok = replay(k, 8, n, shots, !shots);
      if (!shots) printf("%-9s %s, dirty %.1f%% of the screen per frame on average, %.0f%% at most, %ld mismatches\n", NAMES[k], ok ? "played" : "failed", 100.0 * dArea / dFrames / 76800, 100.0 * dMax / 76800, mism);
      spt_look(0);
    }
    if (shots) {
      spt_start(0, 0); ticks(0, 60, 1 / 60.f); ticks(1, 1, 1 / 60.f); ticks(0, 1, 1 / 60.f); ticks(2, 1, 1 / 60.f); ticks(0, 2, 1 / 60.f); dump("pause"); ticks(2, 1, 1 / 60.f);
      for (int i = 0; i < 400 && spt_attempt() == 1; i++) sp_tick(0, 1 / 60.f); ticks(0, 6, 1 / 60.f); dump("crash");
      spt_start(2, 1); for (int i = 0; i < 900; i++) sp_tick((i / 6) % 5 == 0, 1 / 60.f); dump("practice");
      spt_endless_seed(5); spt_start(6, 0); for (int i = 0; i < 300; i++) sp_tick((i / 7) % 4 == 0, 1 / 60.f); dump("endless");
    }
    return 0;
  }
  return 1;
}
