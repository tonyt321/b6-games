/* random hands on the wheel: gcc -std=gnu99 -w -fsanitize=address,undefined -DLS_TEST -O1 -I. test/fuzz.c -lm -o fuzz && ./fuzz SEED STEPS
 * checks: no bad memory use, the changed rectangles always give the true picture, saves come back the same, no dead ends */
#include "../ls.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int lst_blind = 0;
static u8 scr[SW * SH]; static u32 q_ = 1; static u32 R(void) { q_ ^= q_ << 13; q_ ^= q_ >> 17; q_ ^= q_ << 5; return q_ >> 3; }
int main(int c, char **a) {
  q_ = (u32)atoi(a[1]) * 7919 + 1; int steps = atoi(a[2]), bad = 0, seen[32][16] = { { 0 } }, last = 0, wait = 0, held = 0, hold = 0, wh = 0, big = 0, saves = 0; long px_ = 0, n = 0, pn = 0, pp = 0; ls_init(R());
  if (c > 3) { for (int k = 0; k < 6; k++) SV.own[k] = k == 3 ? 0xffffff : 0xffff; for (int i = 0; i < 72; i++) if (R() % 5) { SV.f[i].n = 1 + R() % 9; SV.f[i].best = R() % 115; SV.f[i].fl = R() % 8 ? 0 : 1 + R() % 3; } SV.coin = 90000; SV.clock = R() % 100000; }
  for (int i = 0; i < steps; i++) {
    int home = i % 4000 > 3900; if (R() % 25 == 0) wh = (int)(R() % 13) - 5; if (R() % 60 == 0) wh = 0;
    if (hold) { if (!--hold) held = 0; } else if (R() % 22 == 0) { static const u8 K[12] = { 1, 1, 1, 1, 1, 1, 1, 8, 2, 4, 1, 1 }; held = K[R() % 12]; hold = 2 + R() % 4; }
    if (home) { wh = 0; held = i & 4 ? scene == SC_PAUSE ? LS_CENTER : LS_LEFT : 0; if (scene == SC_PAUSE && sel != count() - 1) held = 0, wh = i & 1 ? 4 : 0; }
    else if (R() % 700 == 0 && scene == SC_PLAY) { int w = SV.loc; lst_fight(w, w * 6 + R() % 6, R() % 110, 400 + R() % 900); F.it = R() % 6 ? 0 : 1 + R() % 2; if (R() % 3 == 0) L.D = 256 * 300 * WT->ret / 10, F.st = 100; }
    ls_wheel(wh); ls_tick_ms(held, R() % 50 == 0 ? R() % 200 : 16 + R() % 18);
    LsRect r[24]; int k = ls_dirty_rects(r, 24); long area = 0; for (int j = 0; j < k; j++) { if (r[j].x + r[j].w > SW || r[j].y + r[j].h > SH) { printf("rect outside\n"); return 1; } area += r[j].w * r[j].h; for (int y = r[j].y; y < r[j].y + r[j].h; y++) memcpy(scr + y * SW + r[j].x, fb + y * SW + r[j].x, r[j].w); }
    if (memcmp(scr, fb, sizeof scr)) { if (!bad++) printf("step %d scene %d ps %d: picture differs\n", i, scene, ps); memcpy(scr, fb, sizeof scr); }
    px_ += area; n++; if (scene == SC_PLAY) pp += area, pn++; seen[scene][scene == SC_PLAY ? ps : 0]++;
    int st = scene * 16 + ps; if (st != last) last = st, wait = 0; else if (++wait > big) big = wait;
    if (i % 4000 == 3999) { if (scene != SC_HOME) { printf("step %d: back button did not reach home, scene %d\n", i, scene); bad++; } u8 s[sizeof SV]; memcpy(s, ls_save_data(), sizeof s); int coin = SV.coin, kn = kinds(); if (!ls_load(s, sizeof s) || SV.coin != coin || kinds() != kn) { printf("save does not come back\n"); bad++; } saves++; for (int j = 0; j < 60; j++) { u8 t[sizeof SV]; memcpy(t, s, sizeof t); for (int m = 0; m < 6; m++) t[8 + R() % (sizeof t - 8)] = R(); ls_load(t, sizeof t); ls_wheel(R() % 40); ls_tick_ms(j & 1, 16); } ls_load(s, sizeof s); valid = 0; }
  }
  printf("seed %s: %d problems, redrawn %ld%% of the screen a frame (fishing: %ld%%), %d saves, longest stay in one state %d steps, scenes:", a[1], bad, px_ * 100 / n / (SW * SH), pp * 100 / (pn + !pn) / (SW * SH), saves, big); for (int i = 0; i < 20; i++) if (seen[i][0]) printf(" %d", i); printf(" play:"); for (int i = 0; i < 12; i++) if (seen[SC_PLAY][i]) printf(" %d", i); printf("\n"); return bad;
}
