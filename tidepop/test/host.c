/* Tidepop desktop test runner: screenshots, a dirty-rectangle check, and an autopilot that plays every level.
 * gcc -std=c99 -DTP_TEST -O2 c/tp.c c/test/host.c -lm -o tptest && ./tptest shots|dirty|bot|endless */
#include "../tp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int tpt_scene(void); int tpt_flying(void); int tpt_endkind(void); int tpt_shots(void); int tpt_par(void); uint32_t tpt_score(void); int tpt_cells(void);
int tpt_rank(void); int tpt_mode(void); int tpt_drop(void); int tpt_stars(int); void tpt_setrank(int); void tpt_unlock(int); void tpt_start(int); void tpt_endless(void);
void tpt_scene_set(int); void tpt_meter(float); void tpt_seed(uint32_t); void tpt_noise(float); int tpt_bot(void);
enum { SC_TITLE, SC_STORY, SC_MAP, SC_INTRO, SC_PLAY, SC_PAUSE, SC_WIN, SC_LOSE, SC_HELP };
static const char *outdir = "/home/user/shots/tp";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = tp_framebuffer(); const uint32_t *pal = tp_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0; static TpRect RR[64]; static uint8_t shadow[76800];
static void count(void) { int n = tp_dirty_rects(RR, 64); const uint8_t *fb = tp_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; }
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) { tp_tick(b, 1.f / 30); count(); } }
static void tap(uint32_t b) { tp_tick(b, 1.f / 30); count(); tp_tick(0, 1.f / 30); count(); }
static void spin(int t) { tp_wheel(t); tp_tick(0, 1.f / 30); count(); }
static double pct(void) { double v = frames ? 100.0 * dirtyArea / frames / 76800 : 0; dirtyArea = 0; frames = 0; return v; }
/* plays the current level with the autopilot; returns 1 win, 2 lose */
static int play_out(int maxShots) {
  for (int guard = 0; guard < 40000; guard++) {
    int s = tpt_scene();
    if (s == SC_WIN) return 1; if (s == SC_LOSE) return 2;
    if (s == SC_PLAY && !tpt_flying()) { if (tpt_shots() >= maxShots) return 3; tpt_bot(); }
    tp_tick(0, 1.f / 30);
  }
  return 4;
}
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  tp_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 5); dump("01_title"); tap(TP_PLAY); dump("02_story"); tap(TP_PLAY); dump("03_intro"); tap(TP_PLAY); ticks(0, 5); dump("04_play");
    for (int i = 0; i < 20; i++) spin(1); ticks(0, 2); dump("05_aim_right"); tap(TP_PLAY); ticks(0, 6); dump("06_flying"); ticks(0, 30); dump("07_landed");
    for (int k = 0; k < 4; k++) { tpt_bot(); ticks(0, 8); } ticks(0, 3); dump("08_pops");
    tap(TP_LEFT); dump("09_pause"); tap(TP_LEFT);
    while (tpt_scene() == SC_PLAY) { if (!tpt_flying()) tpt_bot(); tp_tick(0, 1.f / 30); }
    ticks(0, 60); dump("10_end");
    tpt_setrank(10);
    int show[6] = { 11, 18, 25, 33, 44, 57 };
    for (int i = 0; i < 6; i++) { char n[40]; tpt_start(show[i]); ticks(0, 3); snprintf(n, sizeof n, "1%d_level_%d", i + 1, show[i]); dump(n); }
    tpt_start(33); for (int k = 0; k < 10 && tpt_scene() == SC_PLAY; k++) { tpt_bot(); ticks(0, 25); } dump("17_ice_after");
    tpt_meter(1.5f); tpt_bot(); ticks(0, 40); tpt_bot(); ticks(0, 3); dump("18_special");
    tpt_endless(); ticks(0, 3); dump("19_endless"); for (int k = 0; k < 25 && tpt_scene() == SC_PLAY; k++) { tpt_bot(); ticks(0, 25); } dump("20_endless_later");
    tpt_unlock(23); tpt_scene_set(SC_MAP); ticks(0, 2); dump("21_map"); tap(TP_RIGHT); dump("22_map2");
    tpt_scene_set(SC_HELP); ticks(0, 2); dump("23_help"); tap(TP_PLAY); dump("24_help2"); tap(TP_PLAY); dump("25_help3");
    tpt_start(2); tpt_scene_set(SC_INTRO); ticks(0, 2); dump("26_intro_tip");
    printf("save size %u bytes\n", tp_save_size());
  }
  if (!strcmp(mode, "bot")) {
    float noise = argc > 2 ? (float)atof(argv[2]) : 0; tpt_noise(noise); int ranked = argc > 3;
    int wins = 0, tot = 0; double ratio = 0;
    for (int L = 0; L < 60; L++) {
      int w = 0; double sh = 0, n = 0, sc = 0; int st[4] = { 0 };
      for (int k = 0; k < 6; k++) { if (!ranked) tpt_setrank(1 + L / 6); tpt_start(L); tpt_seed(1000 + k * 77 + L); int cells = tpt_cells(); (void)cells; int r = play_out(400);
        if (r == 1) { w++; sh += tpt_shots(); n++; sc += tpt_score(); st[tpt_stars(L) > 3 ? 0 : 0]++; } tot++; }
      wins += w;
      tpt_start(L); int par = tpt_par(), cells = tpt_cells();
      double avg = n ? sh / n : 0; if (n) ratio += avg / par;
      printf("L%2d cells %3d par %3d  wins %d/6  avg shots %5.1f  ratio %.2f  avg score %6.0f\n", L, cells, par, w, avg, n ? avg / par : 0, n ? sc / n : 0);
    }
    printf("wins %d/%d  mean shots/par %.2f\n", wins, tot, ratio / 60);
  }
  if (!strcmp(mode, "par")) {
    /* average shots of a slightly sloppy autopilot (5 degrees of aim error) per level: the 3-star targets come from this */
    tpt_noise(5); printf("static const u8 PAR[NLEV] = {");
    for (int L = 0; L < 60; L++) { double sh = 0; int n = 0; for (int k = 0; k < 16; k++) { tpt_setrank(1 + L / 6); tpt_start(L); tpt_seed(7000 + k * 131 + L); if (play_out(400) == 1) { sh += tpt_shots(); n++; } }
      int par = n ? (int)(sh / n + 0.5) : 40; if (par < 8) par = 8; printf("%s%d", L ? ", " : " ", par); fflush(stdout); }
    printf(" };\n");
  }
  if (!strcmp(mode, "campaign")) {
    /* plays 1-1 to 6-10 in order like a player, retrying losses, and reports rank growth */
    tpt_noise(argc > 2 ? (float)atof(argv[2]) : 3); int tries = 0; long shots = 0;
    for (int L = 0; L < 60; L++) { int r; do { tpt_start(L); tpt_seed(500 + tries * 13); r = play_out(500); tries++; shots += tpt_shots(); } while (r != 1 && tries < 2000);
      if (L % 5 == 4) printf("after %d-%d: rank %d, tries %d, shots %ld\n", L / 10 + 1, L % 10 + 1, tpt_rank(), tries, shots); }
  }
  if (!strcmp(mode, "endless")) {
    tpt_noise(argc > 2 ? (float)atof(argv[2]) : 3);
    for (int k = 0; k < 5; k++) { tpt_endless(); tpt_seed(99 + k); int r = play_out(3000); printf("endless run %d: result %d shots %d score %u\n", k, r, tpt_shots(), tpt_score()); }
  }
  if (!strcmp(mode, "dirty")) {
    tpt_start(5); ticks(0, 30); pct(); ticks(0, 60); printf("playing, idle: %.1f%% of the screen per frame\n", pct());
    for (int i = 0; i < 60; i++) { if (i % 2 == 0) tp_wheel(1); tp_tick(0, 1.f / 30); count(); } printf("aiming: %.1f%%\n", pct());
    for (int k = 0; k < 12; k++) { tpt_bot(); ticks(0, 30); } printf("shooting and popping: %.1f%%\n", pct());
    tp_set_lowfx(1); ticks(0, 60); printf("idle with low effects: %.1f%%\n", pct()); tp_set_lowfx(0);
    tpt_scene_set(SC_MAP); ticks(0, 10); pct(); ticks(0, 30); printf("map idle: %.1f%%\n", pct());
    for (int i = 0; i < 30; i++) { tp_wheel(3); tp_tick(0, 1.f / 30); count(); } printf("map scrolling: %.1f%%\n", pct());
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  return 0;
}
