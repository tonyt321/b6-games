/* Rackwood desktop test runner: screenshots, physics checks, a dirty-rectangle check and whole matches with an autopilot.
 * gcc -std=c99 -DRW_TEST -O2 c/rw.c c/test/host.c -lm -o rwtest && ./rwtest shots|physics|matches|dirty */
#include "../rw.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int rwt_scene(void); int rwt_ph(void); int rwt_turn(void); int rwt_mode(void); int rwt_score(int); int rwt_grp(int); int rwt_left(void);
uint32_t rwt_coins(void); int rwt_beaten(void); void rwt_setbeaten(int); void rwt_coinset(uint32_t); void rwt_cue(int); void rwt_start(int, int);
void rwt_scene_set(int); void rwt_seed(uint32_t); const char *rwt_msg(void); const char *rwt_msg2(void);
long rwt_steps(void); long rwt_stepballs(void);
void rwt_probe(float, float, float, float, float, float, float *, float *, float *); float rwt_drawtest(float, float); void rwt_noise(float); int rwt_bot(void);
enum { SC_TITLE, SC_LADDER, SC_SHOP, SC_HELP, SC_INTRO, SC_GAME, SC_PAUSE, SC_FRAME, SC_MATCH };
enum { PH_PLACEX, PH_PLACEY, PH_AIM, PH_ROLL, PH_SIDE, PH_POWER, PH_STRIKE, PH_RUN, PH_AI, PH_MSG };
enum { MODE_NONE, MODE_CPU, MODE_2P, MODE_PRAC };
static const char *outdir = "/home/user/shots/rw";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = rw_framebuffer(); const uint32_t *pal = rw_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < RW_NCOLORS ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0; static RwRect RR[64]; static uint8_t shadow[76800];
static void count(void) { int n = rw_dirty_rects(RR, 64); const uint8_t *fb = rw_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; }
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) { rw_tick(b, 1.f / 30); count(); } }
static void tap(uint32_t b) { rw_tick(b, 1.f / 30); count(); rw_tick(0, 1.f / 30); count(); }
static void spin(int t) { rw_wheel(t); rw_tick(0, 1.f / 30); count(); }
static double pct(void) { double v = frames ? 100.0 * dirtyArea / frames / 76800 : 0; dirtyArea = 0; frames = 0; return v; }
/* plays until the match ends; the human seat uses the autopilot. returns the winner (0 or 1), -1 if stuck */
static int shots0 = 0, shots1 = 0, fouls = 0;
static long aiSteps = 0, aiBalls = 0, aiTurns = 0, aiMaxSteps = 0, curSteps = 0; static int lastPh = -1;
static int play_match(int maxTicks) {
  for (int k = 0; k < maxTicks; k++) {
    int s = rwt_scene();
    if (s == SC_GAME && rwt_ph() == PH_AI) { long a = rwt_steps(), b = rwt_stepballs(); rw_tick(0, 1.f / 30); long d = rwt_steps() - a; aiSteps += d; aiBalls += rwt_stepballs() - b; curSteps += d; if (lastPh != PH_AI) aiTurns++; lastPh = PH_AI; continue; }
    if (lastPh == PH_AI) { if (curSteps > aiMaxSteps) aiMaxSteps = curSteps; curSteps = 0; } lastPh = s == SC_GAME ? rwt_ph() : -1;
    if (s == SC_INTRO) { tap(RW_PLAY); continue; }
    if (s == SC_FRAME) { ticks(0, 20); tap(RW_PLAY); continue; }
    if (s == SC_MATCH) { return rwt_score(0) > rwt_score(1) ? 0 : 1; }
    if (s == SC_GAME) {
      int p = rwt_ph();
      if (p == PH_MSG) { const char *m = rwt_msg(); if (!strcmp(m, "FOUL")) fouls++; }
      if (p != PH_RUN && p != PH_AI && p != PH_MSG && !(rwt_mode() == MODE_CPU && rwt_turn() == 1)) { if (rwt_turn()) shots1++; else shots0++; rwt_bot(); }
      else if (p == PH_AI) shots1 += 0;
    }
    rw_tick(0, 1.f / 30);
  }
  return -1;
}
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  rw_init(1234);
  if (!strcmp(mode, "physics")) {
    float x, y, t;
    for (int k = 0; k < 4; k++) { float p = 0.25f * (k + 1); rwt_probe(40, 116, 0, p, 0, 0, &x, &y, &t); printf("plain roll pow %.2f: stops after %.0f px in %.1f s\n", p, x - 40, t); }
    rwt_probe(100, 170, -1.5707963f, 0.5f, 0, 1, &x, &y, &t); printf("right side spin straight into the top rail: comes back at x %.1f (start 100; above 100 = to the shooter's right)\n", x);
    rwt_probe(100, 170, -1.5707963f, 0.5f, 0, -1, &x, &y, &t); printf("left side spin: x %.1f\n", x);
    rwt_probe(100, 170, -1.5707963f, 0.5f, 0, 0, &x, &y, &t); printf("no side spin: x %.1f\n", x);
    for (int r = -2; r <= 2; r++) printf("straight hit, roll %+.1f pow 0.5: cue ball ends %+.0f px past the contact point\n", r * 0.5f, rwt_drawtest(r * 0.5f, 0.5f));
    printf("straight hit, roll -1 pow 0.9: %+.0f\n", rwt_drawtest(-1, 0.9f));
  }
  if (!strcmp(mode, "shots")) {
    ticks(0, 5); dump("01_title");
    tap(RW_PLAY); ticks(0, 3); dump("02_ladder");
    tap(RW_PLAY); ticks(0, 3); dump("03_intro");
    tap(RW_PLAY); ticks(0, 3); dump("04_place");
    tap(RW_PLAY); tap(RW_PLAY); ticks(0, 3); dump("05_aim_break");
    tap(RW_PLAY); for (int i = 0; i < 4; i++) spin(1); dump("06_roll");
    tap(RW_PLAY); for (int i = 0; i < 3; i++) spin(-1); dump("07_side");
    tap(RW_PLAY); ticks(0, 25); dump("08_power");
    tap(RW_PLAY); ticks(0, 14); dump("09_strike");
    tap(RW_PLAY); ticks(0, 6); dump("10_break_run");
    ticks(0, 40); dump("11_break_later");
    for (int k = 0; k < 400 && rwt_ph() == PH_RUN; k++) ticks(0, 1);
    ticks(0, 2); dump("12_after_break");
    for (int k = 0; k < 2000 && !(rwt_turn() == 1 && rwt_ph() == PH_AI); k++) { if (rwt_ph() != PH_RUN && rwt_ph() != PH_AI && rwt_ph() != PH_MSG) rwt_bot(); ticks(0, 1); if (rwt_scene() != SC_GAME) break; }
    ticks(0, 30); dump("13_cpu_thinking"); ticks(0, 40); dump("14_cpu_aims"); ticks(0, 30); dump("15_cpu_power");
    for (int k = 0; k < 3000 && rwt_scene() == SC_GAME && rwt_ph() != PH_MSG; k++) ticks(0, 1);
    dump("16_message");
    tap(RW_LEFT); ticks(0, 1);
    rwt_start(MODE_CPU, 2); for (int k = 0; k < 6000 && rwt_scene() == SC_GAME; k++) { int p = rwt_ph(); if (p != PH_RUN && p != PH_AI && p != PH_MSG && rwt_turn() == 0) rwt_bot(); if (p == PH_MSG) { static int shown = 0; if (!shown++) dump("17_msg2"); } ticks(0, 1); }
    ticks(0, 10); dump("18_frame_end"); tap(RW_PLAY); ticks(0, 3); dump("19_next");
    rwt_scene_set(SC_SHOP); rwt_coinset(700); ticks(0, 2); spin(9); ticks(0, 2); dump("20_shop");
    rwt_scene_set(SC_HELP); ticks(0, 2); dump("21_help1"); tap(RW_PLAY); dump("22_help2"); tap(RW_PLAY); dump("23_help3"); tap(RW_PLAY);
    rwt_start(MODE_PRAC, 0); ticks(0, 3); dump("24_practice");
    rwt_setbeaten(8); rwt_scene_set(SC_LADDER); ticks(0, 2); spin(21); ticks(0, 2); dump("25_ladder_all");
    for (int o = 0; o < 8; o++) { char n[32]; rwt_start(MODE_CPU, o); rwt_scene_set(SC_INTRO); ticks(0, 2); snprintf(n, sizeof n, "3%d_intro_%d", o, o); dump(n); }
    rwt_start(MODE_2P, 0); rwt_scene_set(SC_INTRO); ticks(0, 2); dump("40_intro_2p");
    printf("save size %u bytes\n", rw_save_size());
  }
  if (!strcmp(mode, "matches")) {
    /* the autopilot (with some aim noise) plays each rival */
    float noise = argc > 2 ? (float)atof(argv[2]) : 0.8f; rwt_noise(noise); int n = argc > 3 ? atoi(argv[3]) : 3;
    for (int o = 0; o < 8; o++) { int w = 0, st = 0; shots0 = shots1 = fouls = 0;
      for (int k = 0; k < n; k++) { rwt_seed(100 + k * 31 + o); rwt_setbeaten(8); rwt_start(MODE_CPU, o); int r = play_match(400000); if (r == 0) w++; if (r < 0) st++; }
      printf("  computer turns %ld: average %ld physics steps (%ld moving-ball updates) to plan a shot, most %ld\n", aiTurns, aiTurns ? aiSteps / aiTurns : 0, aiTurns ? aiBalls / aiTurns : 0, aiMaxSteps); aiSteps = aiBalls = aiTurns = aiMaxSteps = 0;
      printf("rival %d: autopilot won %d/%d (stuck %d), autopilot shots %d, fouls %d, coins %u\n", o, w, n, st, shots0, fouls, rwt_coins()); fflush(stdout); }
  }
  if (!strcmp(mode, "trace")) {
    /* prints every banner of one match, to check the rules */
    rwt_noise(argc > 2 ? (float)atof(argv[2]) : 1.5f); rwt_setbeaten(8); rwt_seed(argc > 3 ? atoi(argv[3]) : 5); rwt_start(MODE_CPU, argc > 4 ? atoi(argv[4]) : 3); int was = -1;
    for (int k = 0; k < 400000; k++) {
      int s = rwt_scene(), p = rwt_ph();
      if (s == SC_MATCH) { printf("match over %d-%d\n", rwt_score(0), rwt_score(1)); break; }
      if (s == SC_FRAME) { printf("frame over %d-%d\n", rwt_score(0), rwt_score(1)); ticks(0, 20); tap(RW_PLAY); continue; }
      if (s == SC_INTRO) { tap(RW_PLAY); continue; }
      if (p == PH_MSG && was != PH_MSG) printf("  [%s] %s | %s   (balls left %d, groups %d/%d)\n", rwt_turn() ? "cpu" : "you", rwt_msg(), rwt_msg2(), rwt_left(), rwt_grp(0), rwt_grp(1));
      if (p != PH_RUN && p != PH_AI && p != PH_MSG && rwt_turn() == 0) rwt_bot();
      was = p; rw_tick(0, 1.f / 30);
    }
  }
  if (!strcmp(mode, "modes")) {
    rwt_noise(1.0f); rwt_seed(3); rwt_start(MODE_2P, 0); int r = play_match(400000); printf("two players: winner %d score %d-%d\n", r, rwt_score(0), rwt_score(1));
    rwt_start(MODE_PRAC, 0); int racks = 0, shots = 0;
    for (int k = 0; k < 200000 && racks < 2; k++) { int p = rwt_ph(); if (p == PH_MSG && !strcmp(rwt_msg(), "RACK CLEARED!")) { racks++; printf("practice: rack cleared after %d shots\n", shots); rwt_bot(); continue; }
      if (p != PH_RUN && p != PH_MSG) { rwt_bot(); shots++; } else if (p == PH_MSG) rwt_bot(); rw_tick(0, 1.f / 30); }
    printf("coins %u\n", rwt_coins());
  }
  if (!strcmp(mode, "dirty")) {
    rwt_start(MODE_CPU, 0); ticks(0, 30); pct(); ticks(0, 60); printf("placing, idle: %.1f%%\n", pct());
    tap(RW_PLAY); tap(RW_PLAY); ticks(0, 10); pct();
    for (int i = 0; i < 60; i++) { if (i % 2 == 0) rw_wheel(1); rw_tick(0, 1.f / 30); count(); } printf("aiming: %.1f%%\n", pct());
    tap(RW_PLAY); tap(RW_PLAY); tap(RW_PLAY); ticks(0, 30); printf("power meter: %.1f%%\n", pct());
    tap(RW_PLAY); ticks(0, 12); pct(); tap(RW_PLAY); ticks(0, 150); printf("break rolling: %.1f%%\n", pct());
    for (int k = 0; k < 8; k++) { for (int g = 0; g < 600 && rwt_scene() == SC_GAME; g++) { int p = rwt_ph(); if (p != PH_RUN && p != PH_AI && p != PH_MSG && rwt_turn() == 0) rwt_bot(); ticks(0, 1); } }
    printf("mixed play: %.1f%%\n", pct());
    rwt_scene_set(SC_TITLE); ticks(0, 10); pct(); ticks(0, 30); printf("title idle: %.1f%%\n", pct());
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  return 0;
}
