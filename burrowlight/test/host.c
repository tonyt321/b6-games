/* Burrowlight desktop test runner: screenshots, a dirty-rectangle check, and an autopilot that plays the whole game.
 * gcc -std=c99 -DBL_TEST -O2 c/bl.c c/test/host.c -lm -o bltest && ./bltest shots|dirty|bot */
#include "../bl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int blt_scene(void); float blt_x(void); float blt_y(void); void blt_cash(uint32_t); uint32_t blt_getcash(void); void blt_lv(int, int); void blt_equip(int);
void blt_teleport(float, float); void blt_items(int, int); void blt_set_scene(int); void blt_set_bld(int); uint32_t blt_playT(void); int blt_maxrow(void); int blt_bell(void);
uint32_t blt_day(void); uint32_t blt_earned(void); uint32_t blt_rescues(void); void blt_status(void); uint32_t blt_bot(void); void blt_bot_reset(void); uint32_t blt_stucks(void); uint32_t blt_trips(void); void blt_ctrl(int); void blt_carve(int, int); void blt_dbg(void);
static const char *outdir = "/home/user/shots/bl";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = bl_framebuffer(); const uint32_t *pal = bl_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0; static BlRect RR[64]; static uint8_t shadow[76800];
static void count(void) { int n = bl_dirty_rects(RR, 64); const uint8_t *fb = bl_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; }
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) { bl_tick(b, 1.f / 30); count(); } }
static void tap(uint32_t b) { bl_tick(b, 1.f / 30); count(); bl_tick(0, 1.f / 30); count(); }
static void spin(int t) { bl_wheel(t); bl_tick(0, 1.f / 30); count(); }
static double pct(void) { double v = frames ? 100.0 * dirtyArea / frames / 76800 : 0; dirtyArea = 0; frames = 0; return v; }
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  bl_init(1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 5); dump("01_title"); tap(BL_PLAY); dump("02_story"); tap(BL_PLAY); tap(BL_PLAY); dump("03_story3"); tap(BL_PLAY); ticks(0, 20); dump("04_village");
    for (int i = 0; i < 8; i++) spin(-1); ticks(0, 30); dump("05_drove");
    ticks(BL_CENTER, 90); dump("06_drilled"); ticks(BL_CENTER, 200); dump("07_deeper"); for (int i = 0; i < 12; i++) spin(2); ticks(0, 60); dump("08_sideways");
    ticks(BL_PLAY, 60); dump("09_flying"); ticks(BL_PLAY, 120); ticks(0, 30); dump("10_up");
    blt_cash(900000); blt_set_bld(1); ticks(0, 2); dump("11_market"); tap(BL_PLAY);
    blt_set_bld(2); ticks(0, 2); dump("12_workshop"); tap(BL_PLAY); spin(3); tap(BL_PLAY); tap(BL_RIGHT); tap(BL_PLAY); dump("13_modules"); tap(BL_RIGHT); dump("14_fit"); tap(BL_RIGHT); spin(6); dump("15_combos"); tap(BL_LEFT); tap(BL_LEFT);
    blt_set_bld(0); ticks(0, 2); dump("16_pit"); tap(BL_LEFT); blt_set_bld(3); ticks(0, 2); dump("17_store"); tap(BL_LEFT); blt_set_bld(4); ticks(0, 2); dump("18_board"); tap(BL_LEFT);
    blt_set_bld(6); ticks(0, 2); dump("19_home"); tap(BL_LEFT);
    int L[13] = { 6, 6, 6, 5, 6, 5, 4, 4, 3, 3, 2, 4, 3 }; for (int k = 0; k < 13; k++) blt_lv(k, L[k]); blt_equip(0x13);
    blt_teleport(19 * 16 + 8, 232 * 16 + 8); ticks(0, 40); dump("20_grotto"); ticks(BL_CENTER, 60); dump("21_grotto_dig");
    blt_teleport(10 * 16 + 8, 160 * 16 + 8); ticks(0, 40); dump("22_caves");
    blt_teleport(25 * 16 + 8, 370 * 16 + 8); ticks(0, 40); dump("23_ember"); blt_items(2, 3); tap(BL_RIGHT); spin(6); dump("24_items"); tap(BL_PLAY); ticks(0, 20); dump("25_blast");
    blt_teleport(20 * 16 + 8, 450 * 16 + 8); ticks(0, 40); dump("26_bellhollow");
    blt_teleport(10 * 16 + 8, 507 * 16 + 8); ticks(0, 60); dump("27_bellroom"); for (int i = 0; i < 20; i++) spin(4); ticks(0, 90); dump("28_ending");
    tap(BL_PLAY); ticks(0, 10); tap(BL_LEFT); ticks(0, 2); dump("29_pause"); spin(3); tap(BL_PLAY); dump("30_map"); tap(BL_PLAY); tap(BL_LEFT);
    /* the endless deep under the Bell */
    blt_teleport(19 * 16 + 8, 512 * 16 + 8); ticks(BL_CENTER, 400); dump("31_through_floor");
    blt_lv(0, 12); blt_teleport(20 * 16 + 8, 556 * 16 + 8); ticks(0, 40); dump("32_camp1");
    for (int i = 0; i < 40 && blt_scene() == 2; i++) { bl_wheel(-2); bl_tick(0, 1.f / 30); count(); } ticks(0, 20); dump("33_camp_walk");
    blt_set_bld(7); ticks(0, 2); dump("34_camplift"); tap(BL_LEFT); blt_set_bld(2); ticks(0, 2); dump("35_ws_plus"); tap(BL_LEFT);
    blt_teleport(20 * 16 + 8, 700 * 16 + 8); ticks(BL_CENTER, 200); dump("36_deep3");
    blt_teleport(20 * 16 + 8, 2000 * 16 + 8); ticks(BL_CENTER, 200); dump("37_deep15"); tap(BL_LEFT); spin(3); tap(BL_PLAY); dump("38_map_deep");
    printf("save size %u bytes\n", bl_save_size());
  }
  if (!strcmp(mode, "dirty")) {
    tap(BL_PLAY); tap(BL_LEFT); ticks(0, 30); pct(); ticks(0, 60); printf("village idle: %.1f%% of the screen per frame\n", pct());
    for (int i = 0; i < 60; i++) { if (i % 3 == 0) bl_wheel(-1); bl_tick(0, 1.f / 30); count(); } printf("driving: %.1f%%\n", pct());
    ticks(BL_CENTER, 300); printf("drilling down: %.1f%%\n", pct());
    ticks(0, 60); printf("standing underground: %.1f%%\n", pct());
    ticks(BL_PLAY, 120); printf("flying up: %.1f%%\n", pct());
    blt_set_bld(2); ticks(0, 30); pct(); ticks(0, 30); printf("menu idle: %.1f%%\n", pct()); for (int i = 0; i < 30; i++) { bl_wheel(3); bl_tick(0, 1.f / 30); count(); } printf("menu scrolling: %.1f%%\n", pct());
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  if (!strcmp(mode, "ctrl")) {
    tap(BL_PLAY); tap(BL_LEFT); ticks(0, 20);
    const char *nm[5] = { "classic", "aim", "buttons", "cruise", "toggle" };
    for (int c = 0; c < 5; c++) {
      blt_carve(19 + c * 4, 20 + c * 6); blt_teleport((19 + c * 4) * 16 + 8, (20 + c * 6) * 16 + 8); blt_ctrl(c); blt_lv(2, 0); ticks(0, 30);
      float x0 = blt_x(), y0 = blt_y(); if (c == 0) blt_dbg();
      /* drive right about 3 tiles */
      if (c == 0 || c == 4) { for (int i = 0; i < 12; i++) { bl_wheel(1); bl_tick(0, 1.f / 30); count(); } ticks(0, 120); }
      if (c == 1) { for (int i = 0; i < 12; i++) { bl_wheel(-1); bl_tick(0, 1.f / 30); count(); } /* down -> right */ ticks(BL_CENTER, 120); ticks(0, 10); }
      if (c == 2) { ticks(BL_RIGHT, 120); ticks(0, 10); }
      if (c == 3) { spin(1); ticks(0, 120); spin(-1); ticks(0, 10); }
      float x1 = blt_x(); char nmb[40]; snprintf(nmb, sizeof nmb, "4%d_ctrl_%s", c, nm[c]); dump(nmb);
      /* drill down */
      float ya = blt_y();
      if (c == 1) { for (int i = 0; i < 12; i++) { bl_wheel(1); bl_tick(0, 1.f / 30); count(); } ticks(BL_CENTER, 150); ticks(0, 10); }
      else if (c == 4) { tap(BL_CENTER); ticks(0, 150); tap(BL_CENTER); ticks(0, 20); }
      else { ticks(BL_CENTER, 150); ticks(0, 10); }
      float yb = blt_y();
      /* fly up */
      if (c == 4) { tap(BL_PLAY); ticks(0, 40); tap(BL_PLAY); ticks(0, 5); } else ticks(BL_PLAY, 40);
      float yc = blt_y();
      printf("%-8s drive %+5.0f px   drill %+5.0f px   fly %+5.0f px   scene %d\n", nm[c], x1 - x0, yb - ya, yc - yb, blt_scene()); (void)y0;
    }
    blt_ctrl(1); tap(BL_LEFT); spin(3); ticks(0, 2); dump("49_pause_controls"); tap(BL_PLAY); ticks(0, 2); dump("50_pause_next");
  }
  if (!strcmp(mode, "bot")) {
    int maxmin = argc > 2 ? atoi(argv[2]) : 240;
    tap(BL_PLAY); tap(BL_LEFT); blt_bot_reset(); long f = 0; int lastMin = -1; uint32_t seen = 0;
    int endless = argc > 3; uint32_t bellAt = 0; int lastDeep = -1;
    while ((endless || !blt_bell()) && blt_playT() < (uint32_t)maxmin * 60) {
      if (blt_bell() && !bellAt) { bellAt = blt_playT(); printf("BELL at %u min\n", bellAt / 60); }
      if (endless && bellAt && (int)(blt_playT() / 600) != lastDeep) { lastDeep = blt_playT() / 600; printf("ENDLESS %u min: deepest %d m\n", blt_playT() / 60, blt_maxrow() * 2); }
      uint32_t b = blt_bot(); bl_tick(b, 1.f / 60); f++; if (f % 2 == 0) count();
      int m = blt_playT() / 60; if (m != lastMin && m % 5 == 0) { lastMin = m; blt_status(); }
      if (getenv("BOTDBG") && f % 300 == 0 && f < 60 * 400) { printf("f%ld x%.0f y%.0f sc%d ", f, blt_x(), blt_y(), blt_scene()); blt_status(); }
      if (blt_scene() != 2 && blt_scene() != 7 && blt_scene() != 8) { seen++; blt_set_scene(2); }
    }
    printf("BELL %s after %u min of play, %u trips, %u rescues, %u stuck, earned %u\n", blt_bell() ? "RUNG" : "not reached", blt_playT() / 60, blt_trips(), blt_rescues(), blt_stucks(), blt_earned());
    blt_status(); printf("frames with screen copy errors: %ld, average screen change %.1f%%\n", mism, pct());
  }
  return 0;
}
