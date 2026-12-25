/* Desktop test runner: gcc -std=c99 -DLS_TEST -O2 -I.. test/host.c -o lstest  (run from c/) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../ls.c"
static void ppm(const char *path) { FILE *f = fopen(path, "wb"); fprintf(f, "P6 320 240 255\n"); for (int i = 0; i < 76800; i++) { u32 c = M.pal[fb[i] & 63]; fputc(c >> 16, f); fputc(c >> 8, f); fputc(c, f); } fclose(f); }
static char dir[200]; static void shot(const char *n) { char b[300]; sprintf(b, "%s/%s.ppm", dir, n); ppm(b); }
static void run(int n) { while (n--) ls_tick_ms(0, 16); }
static void shots(void) {
  char b[60]; ls_init(5); run(3); shot("00home"); SV.coin = 5000; for (int i = 0; i < 30; i++) SV.f[i].n = i % 5, SV.f[i].best = 40 + i * 2; SV.f[3].fl = 1; SV.f[8].fl = 2; SV.own[5] = 63; SV.own[0] = 0xffff;
  lst_scene(SC_MAP, 1); run(1); shot("01map"); lst_scene(SC_SHOP, 0); run(1); shot("02shop"); cat = 0; lst_scene(SC_ITEMS, 2); run(1); shot("03items"); cls = 0; lst_scene(SC_TACKLE, 0); run(1); shot("04tackle"); lst_scene(SC_BOOK, 3); run(1); shot("05book"); lst_scene(SC_FISH, 8); run(1); shot("06fish"); lst_scene(SC_BOOK, 5); run(1); shot("06bookmiss"); lst_scene(SC_OPT, 1); run(1); shot("07opt");
  for (int i = 1; i < NMOVE; i++) { lst_scene(SC_SCHOOL, i); clk = 2600; run(1); sprintf(b, "08school%d", i); shot(b); }
  for (int w = 0; w < NWATER; w++) { lst_sky(w % 6, 9 * 60 + w * 100); lst_goto(w); run(20); sprintf(b, "10ready%02d", w); shot(b); lst_fight(w, w * 6 + 1, 60, 900); run(70); sprintf(b, "20fight%02d", w); shot(b); }
  for (int m = 0; m < NMOVE; m++) { lst_sky(0, 600); lst_fight(3, 19, 60, 900); run(20); lst_force(m, m ? 2 : 0, 300); F.T = m == 5 ? 5 : m == 1 ? 200 : 110; run(4); sprintf(b, "30mv%d", m); shot(b); lst_force(m, m ? 1 : 0, 1200); run(4); sprintf(b, "31tell%d", m); shot(b); }
  lst_fight(3, 19, 60, 900); ps = PS_NET; L.t = 1000; run(1); shot("40net"); land(); F.it = 1; scene = SC_CARD; run(1); shot("41card"); lst_fight(2, 15, 90, 900); land(); run(1); shot("42call"); lst_fight(10, 64, 105, 900); land(); scene = SC_CARD; run(1); shot("43card"); lose(2);
  lst_fight(0, 3, 60, 900); lose(2); run(2); shot("44lost"); SV.help = 0; shopsel = 1; lst_scene(SC_HELP, 0); run(1); shot("45help"); scene = SC_PAUSE; sel = 1; run(1); shot("46pause");
}
static void fishsheet(void) { static u8 sheet[480 * 960 * 3]; for (int m = 0; m < 2; m++) { for (int i = 0; i < NFISH; i++) { rc(0, 0, SW, SH, m ? PURPLE : DBLUE); lst_sky(0, 720); draw_fish(80, 60, i, 100, 1, m); int gx = i % 3 * 160, gy = i / 3 * 40 * 1; for (int y = 0; y < 40; y++) for (int x = 0; x < 160; x++) { u32 c = M.pal[fb[(y + 40) * SW + x] & 63]; u8 *p = sheet + ((gy + y) * 480 + gx + x) * 3; p[0] = c >> 16; p[1] = c >> 8; p[2] = c; } } char b[300]; sprintf(b, "%s/fish%d.ppm", dir, m); FILE *f = fopen(b, "wb"); fprintf(f, "P6 480 960 255\n"); fwrite(sheet, 1, sizeof sheet, f); fclose(f); } }
#include "bots.c"
int main(int n, char **a) {
  if (n > 2 && !strcmp(a[1], "shots")) { strcpy(dir, a[2]); shots(); fishsheet(); return 0; }
  return bots(n, a);
}
