/* Goldwake desktop test runner: screenshots, a dirty-rectangle check, and an autopilot that plays to the bay.
 * gcc -std=c99 -DGW_TEST -O2 c/gw.c c/test/host.c -lm -o gwtest && ./gwtest shots|dirty|bot */
#include "../gw.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int gwt_scene(void); void gwt_set_scene(int); float gwt_x(void); uint32_t gwt_playT(void); int gwt_gate(void); int gwt_bay(void);
void gwt_money(uint32_t); void gwt_res(int, uint32_t); void gwt_lv(int, int); void gwt_teleport(float); void gwt_step(int); void gwt_mode(int); void gwt_aim(float);
void gwt_status(void); void gwt_nodraw(int); uint32_t gwt_bot(float);
static const char *outdir = "/home/user/shots/gw";
static void dump(const char *name) { char p[256]; snprintf(p, sizeof p, "%s/%s.ppm", outdir, name); FILE *f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 320 240 255\n");
  const uint8_t *fb = gw_framebuffer(); const uint32_t *pal = gw_palette(); for (int i = 0; i < 76800; i++) { uint32_t c = fb[i] < 32 ? pal[fb[i]] : 0xff00ff; fputc(c >> 16, f); fputc((c >> 8) & 255, f); fputc(c & 255, f); } fclose(f); }
static long dirtyArea = 0, frames = 0, mism = 0; static GwRect RR[64]; static uint8_t shadow[76800];
static void count(void) { int n = gw_dirty_rects(RR, 64); const uint8_t *fb = gw_framebuffer();
  for (int i = 0; i < n; i++) for (int y = RR[i].y; y < RR[i].y + RR[i].h; y++) memcpy(shadow + y * 320 + RR[i].x, fb + y * 320 + RR[i].x, RR[i].w);
  if (memcmp(shadow, fb, 76800)) { mism++; memcpy(shadow, fb, 76800); }
  long a = 0; for (int i = 0; i < n; i++) a += RR[i].w * RR[i].h; dirtyArea += a; frames++; }
static void ticks(uint32_t b, int n) { for (int i = 0; i < n; i++) { gw_tick(b, 1.f / 30); count(); } }
static void tap(uint32_t b) { gw_tick(b, 1.f / 30); count(); gw_tick(0, 1.f / 30); count(); }
static void spin(int t) { gw_wheel(t); gw_tick(0, 1.f / 30); count(); }
static double pct(void) { double v = frames ? 100.0 * dirtyArea / frames / 76800 : 0; dirtyArea = 0; frames = 0; return v; }
int main(int argc, char **argv) {
  const char *mode = argc > 1 ? argv[1] : "shots";
  gw_init(argc > 3 ? (uint32_t)atoi(argv[3]) : 1234);
  if (!strcmp(mode, "shots")) {
    ticks(0, 5); dump("01_title"); tap(GW_PLAY); dump("02_story"); tap(GW_PLAY); tap(GW_PLAY); tap(GW_PLAY); ticks(0, 10); dump("03_play");
    ticks(0, 120); dump("04_digging"); for (int i = 0; i < 24; i++) spin(1); ticks(0, 90); dump("05_aim_down");
    tap(GW_CENTER); ticks(0, 200); dump("06_anchored");
    gwt_lv(1, 4); gwt_lv(2, 4); gwt_lv(0, 4); gwt_lv(4, 1); gwt_money(123456); gwt_res(0, 345); gwt_res(1, 78); gwt_res(2, 12);
    gwt_teleport(300 * 8); ticks(0, 60); dump("07_reach2"); for (int i = 0; i < 20; i++) spin(-2); ticks(0, 120); dump("08_upgraded");
    tap(GW_PLAY); ticks(0, 90); dump("09_winch");
    gwt_teleport(146 * 8); gwt_lv(2, 0); gwt_mode(0); ticks(0, 200); dump("10_gate");
    tap(GW_LEFT); ticks(0, 2); dump("11_pause"); spin(3); tap(GW_PLAY); ticks(0, 2); dump("12_map"); tap(GW_PLAY); spin(3); tap(GW_PLAY); ticks(0, 2); dump("13_upgrades"); tap(GW_PLAY);
    spin(3); tap(GW_PLAY); ticks(0, 2); dump("14_help"); tap(GW_PLAY); spin(3); tap(GW_PLAY); ticks(0, 2); dump("15_stats"); tap(GW_PLAY); tap(GW_LEFT);
    gwt_lv(2, 7); gwt_lv(1, 7); gwt_teleport(900 * 8); ticks(0, 60); dump("16_reach7");
    gwt_teleport(1206 * 8); gwt_mode(0); ticks(0, 600); ticks(0, 120); dump("17_ending");
    tap(GW_CENTER); ticks(0, 60); dump("18_delta");
    printf("save size %u bytes\n", gw_save_size());
  }
  if (!strcmp(mode, "dirty")) {
    tap(GW_PLAY); tap(GW_PLAY); tap(GW_PLAY); tap(GW_PLAY); ticks(0, 30); pct(); ticks(0, 300); printf("drifting and digging: %.1f%% of the screen per frame\n", pct());
    tap(GW_CENTER); ticks(0, 300); printf("anchored and digging: %.1f%%\n", pct());
    for (int i = 0; i < 90; i++) spin(1); printf("swinging the boom: %.1f%%\n", pct());
    tap(GW_LEFT); ticks(0, 30); pct(); ticks(0, 60); printf("pause menu idle: %.1f%%\n", pct());
    printf("frames where the copied screen was wrong: %ld\n", mism);
  }
  if (!strcmp(mode, "bot")) {
    int maxmin = argc > 2 ? atoi(argv[2]) : 240;
    int shotAt = argc > 4 ? atoi(argv[4]) : -1;
    tap(GW_PLAY); tap(GW_PLAY); tap(GW_PLAY); tap(GW_PLAY); long f = 0; int lastMin = -1, lastGate = 0; int drawAll = argc > 5; gwt_nodraw(!drawAll);
    while (!gwt_bay() && gwt_playT() < (uint32_t)maxmin * 60) {
      uint32_t b = gwt_bot(1.f / 60); gw_tick(b, 1.f / 60); f++; if (f % 4 == 0) count();
      if (gwt_scene() != 2) gwt_set_scene(2);
      int m = gwt_playT() / 60; if (m != lastMin && (m % 5 == 0 || m < 8)) { lastMin = m; gwt_status(); }
      if (shotAt >= 0 && (int)gwt_playT() >= shotAt * 60) { gwt_nodraw(0); gw_tick(0, 1.f / 60); dump("bot"); gwt_status(); shotAt = -1; gwt_nodraw(!drawAll); }
      if (gwt_gate() != lastGate) { lastGate = gwt_gate(); printf("GATE %d passed at %u min\n", lastGate, gwt_playT() / 60); }
    }
    printf("BAY %s after %u min\n", gwt_bay() ? "REACHED" : "not reached", gwt_playT() / 60); gwt_status();
    printf("frames with screen copy errors: %ld, average screen change %.1f%%\n", mism, pct());
  }
  return 0;
}
