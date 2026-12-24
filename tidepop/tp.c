/* Tidepop engine. See tp.h. Plain C99, single file, no libc, no heap.
 * B6 version: constants, text and level layouts are in data.bin (gendata.py). */
#include "tp.h"
#include "tp_data.h"
#ifdef TP_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#include <stddef.h>
#include <stdarg.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);

#if defined(TP_FREESTANDING)
void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) {
  if (!(((uintptr_t)d | (uintptr_t)s | n) & 3)) { uint32_t *p = d; const uint32_t *q = s; for (n >>= 2; n; n--) *p++ = *q++; return d; }
  unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d;
}
#endif

typedef uint8_t u8; typedef int8_t i8; typedef int16_t i16; typedef uint16_t u16; typedef int32_t i32; typedef uint32_t u32;

static const u8 *D;   /* data.bin */
#define BAYER (D + O_BAYER)
#define RAMP ((const u8 (*)[3])(D + O_RAMP))   /* colour id 1..6 -> dark, mid, light */

/* ================= game constants ================= */
#define FX0 8          /* inner left edge of the pool */
#define FX1 200        /* inner right edge */
#define TOP 6          /* ceiling line with the reef not dropped */
#define RH 14          /* row height */
#define COLS 12
#define ROWS 14
#define CELLS (ROWS * COLS)
#define DEADROW 13     /* a pearl in this visual row means the reef reached Nib */
#define OX 104         /* where pearls are shot from */
#define OY 210
#define NLEV 60
#define K_ICE 0x08
#define K_POD 0x10
#define STONE 7
#define SPARK 8
#define PRISM 9
#define BASE(v) ((v) & 7)
#define COLOUR(v) ((u32)(BASE(v) - 1) < 6)
#define HUDX 206

/* ================= save ================= */
#define MAGIC 0x504f4454u  /* "TDOP" */
#define VER 1
enum { GOAL_CLEAR, GOAL_RESCUE };
enum { MODE_NONE, MODE_LEVEL, MODE_ENDLESS };
typedef struct {
  u32 magic; u16 ver; u8 mute, lowfx;
  u8 unlocked, started, pad0, pad1;           /* unlocked: highest level you can play (0..59) */
  u8 stars[NLEV];
  u32 best[NLEV];
  u32 xp; u16 rank, tips;
  u32 endlessBest, playT, levelsWon, popped, rescued, shotsAll;
  /* the game in progress: kept in the save so you can carry on where you stopped */
  u8 mode, level, shiftPar, drop;
  u8 misses, cur, nxt, nxt2;
  u8 streak, babies, babiesTotal, nc;
  u8 spd, goal, specials, sinceRow;
  u16 shots, par;
  u32 score, rng;
  float meter, aim;
  u8 grid[CELLS];
} Save;

/* cells are numbered row by row, COLS to a row */
typedef u8 Grid[CELLS];
#define MAXPTS 16
typedef struct { float px[MAXPTS], py[MAXPTS]; int n, land, hit; float firstBounce; } Trace;   /* land: cell the pearl sticks to, or -1 */
enum { FX_POP = 1, FX_FALL, FX_BABY, FX_CRACK, FX_BLAST, FX_RING };
typedef struct { float x, y, vx, vy, t; u8 kind, v, on; } Fx;
#define NFX 120
typedef struct { float y, t; i16 x; u8 c, on; char s[20]; } Pop;
#define DTILE 16
#define TCX (TP_W / DTILE)
#define TCY (TP_H / DTILE)
enum { SC_TITLE, SC_STORY, SC_MAP, SC_INTRO, SC_PLAY, SC_PAUSE, SC_WIN, SC_LOSE, SC_HELP };

/* everything that changes lives in the app's work memory, small fields first */
typedef struct {
  int scene, sel, nav; float T;
  int flying, shotKind; float shotDist;
  int guideValid; float guideAim, yoff, endT, winT;
  int endKind /* 1 win, 2 lose */, winStars, winNew, winRankFrom, winPerk; u32 winXp, winScore, winBonus;
  int bgArea, bgKey, helpFrom, helpPage, menuAcc, lastMode, lastLevel, wasWarn, dirty, wheelAcc, tilesValid;
  u32 prevBtn; float secAcc;
  int sndh, sndt; u8 sndq[16];
  char buf[48];
  Save sv;
  Grid was, popMk, fallMk, crackMk; u8 q[CELLS];
  Trace shotTr, guideTr;
  Fx fx[NFX + 1];   /* the last one takes effects that do not fit */
  Pop pops[8];
  u32 tileHash[TCX * TCY];
  u32 frame[TP_W * TP_H / 4], bg[TP_W * TP_H / 4];
} State;
static State *Z;
#define SV (Z->sv)
#define scene (Z->scene)
#define sel (Z->sel)
#define nav (Z->nav)
#define T (Z->T)
#define endT (Z->endT)
#define yoff (Z->yoff)
#define flying (Z->flying)
#define dirty (Z->dirty)
#define fb ((u8 *)Z->frame)

/* ================= math ================= */
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static int mini(int a, int b) { return a < b ? a : b; }
static int maxi(int a, int b) { return a > b ? a : b; }
/* sines from a table with 7200 steps a turn, 20 a degree */
static float sini(int a) { return ((const float *)(D + O_SIN))[(u32)(a + 7200) % 7200u]; }
static float sin_(float x) { return sini((int)(x * (7200 / 6.2831853f))); }
static float sind(float deg) { return sini((int)(deg * 20 + 0.5f)); }
static float cosd(float deg) { return sini((int)(deg * 20 + 0.5f) + 1800); }
static int tph(int k) { return (int)(T * k); }
static int blink(int k, int a, int b) { return tph(k) & 1 ? a : b; }

/* ================= strings ================= */
/* text from data.bin is passed as its offset, below 4096 */
static const char *str(const char *s) { return (uintptr_t)s < 4096 ? (const char *)D + (uintptr_t)s : s; }
static const char *nth(const char *s, int n) { s = str(s); while (n > 0) if (!*s++) n--; return s; }
/* \1 number, \2 number with commas, \3 text, \4 level index as area-number */
static char *fmt(const char *f, ...) {
  va_list ap; va_start(ap, f); char *d = Z->buf;
  for (f = str(f); *f; f++) {
    if (*f > 4) { *d++ = *f; continue; }
    if (*f == 3) { const char *s = str(va_arg(ap, const char *)); while (*s) *d++ = *s++; continue; }
    u32 u = va_arg(ap, u32); char t[16]; int n = 0;
    if (*f == 4) { *d++ = (char)('1' + u / 10); *d++ = '-'; u = u % 10 + 1; }
    do { if (*f == 2 && n % 4 == 3) t[n++] = ','; t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    while (n) *d++ = t[--n];
  }
  *d = 0; va_end(ap); return Z->buf;
}

/* ================= palette and drawing ================= */
enum { INK, NAVY, DEEP, SEA, SEAL, FOAM, WHITE, SAND, SANDD, BROWN, RED0, RED1, RED2, ORA0, ORA1, ORA2,
  YEL0, YEL1, YEL2, GRN0, GRN1, GRN2, BLU0, BLU1, BLU2, PUR0, PUR1, PUR2, GREY, LGREY, DGREY, DUSK, CLEAR = 255 };

static void hline(int x0, int x1, int y, int c) {
  if ((unsigned)y >= TP_H) return; x0 = maxi(0, x0); x1 = mini(TP_W - 1, x1); u8 *p = fb + y * TP_W; for (; x0 <= x1; x0++) p[x0] = (u8)c;
}
static void pset(int x, int y, int c) { hline(x, x, y, c); }
static void rectf(int x, int y, int w, int h, int c) { for (; h > 0; h--) hline(x, x + w - 1, y++, c); }
static void recto(int x, int y, int w, int h, int c) { rectf(x, y, w, 1, c); rectf(x, y + h - 1, w, 1, c); rectf(x, y, 1, h, c); rectf(x + w - 1, y, 1, h, c); }
static void line(int x0, int y0, int x1, int y1, int c) {
  int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1, dy = -(y1 > y0 ? y1 - y0 : y0 - y1), sy = y0 < y1 ? 1 : -1, e = dx + dy;
  for (;;) { pset(x0, y0, c); if (x0 == x1 && y0 == y1) break; int e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } }
}
/* half width of a row: the largest w with w <= (rx + 1/2) sqrt(1 - y^2 / (ry + 1/2)^2) */
static void ellf(int cx, int cy, int rx, int ry, int c) {
  int d = 2 * ry + 1, m = 2 * rx + 1;
  for (int y = -ry; y <= ry; y++) { int w = rx; while (4 * w * w * d * d > m * m * (d * d - 4 * y * y)) w--; hline(cx - w, cx + w, cy + y, c); }
}
static void circf(int cx, int cy, int r, int c) { ellf(cx, cy, r, r, c); }
static int away(float v) { return (int)(v + (v > 0 ? 0.5f : -0.5f)); }
static void ello(int cx, int cy, int rx, int ry, int c) {
  int n = mini(400, 8 + (rx + ry) * 3);
  for (int i = 0; i < n; i++) { int a = 7200 * i / n; pset(cx + away(sini(a + 1800) * rx), cy + away(sini(a) * ry), c); }
}
#define CW 8   /* character advance at size 1 */
#define LH 12  /* line height at size 1 */
/* Text in an 8x12 cell. Style: colour, plus size - 1 in bits 5 and 6, plus 128 for a shadow, plus 256 to centre on x. */
#define SIZE(n) (((n) - 1) << 5)
#define SHADOW 128
#define MID 256
static void say(int x, int y, const char *s, int st) {
  s = str(s); int sc = (st >> 5 & 3) + 1;
  if (st & MID) { int n = 0; while (s[n]) n++; x -= (n * CW - 2) * sc / 2; }
  if (st & SHADOW) say(x + sc, y + sc, s, st & 0x60);
  for (; *s; s++, x += CW * sc) {
    int ch = *s; if (ch >= 'a' && ch <= 'z') ch -= 32; ch = ch == '{' ? 64 : ch - 32;
    const u8 *g = D + O_FONT + ch * 10;
    for (int i = 0; i < 60; i++) if (g[i / 6] >> i % 6 & 1) rectf(x + i % 6 * sc, y + i / 6 * sc, sc, sc, st & 31);
  }
}
/* word wrap at maxc characters; returns the y below the text */
static int para(int x, int y, const char *s, int st, int maxc) {
  char L[44];
  for (s = str(s); *s; y += LH) {
    int cut = 0, n = 0; while (n < maxc && s[n]) { L[n] = s[n]; n++; if (s[n] == ' ' || !s[n]) cut = n; }
    L[cut] = 0; say(x, y, L, st); s += cut; while (*s == ' ') s++;
  }
  return y;
}
/* plays a drawing list from data.bin around a point */
enum { ELLF = 1, ELLO, HLINE, LINE, RECT, TEXTAT };
typedef struct { i16 x, y; i8 a, b; u8 op, c; } Shape;
static void shape(int id, int cx, int cy) {
  for (const Shape *s = (const Shape *)(D + id); s->op; s++) {
    int x = cx + s->x, y = cy + s->y, a = s->a, b = s->b, c = s->c;
    switch (s->op) {
      case ELLF: ellf(x, y, a, b, c); break;
      case ELLO: ello(x, y, a, b, c); break;
      case HLINE: hline(x, x + a, y, c); break;
      case LINE: line(x, y, x + a, y + b, c); break;
      case RECT: rectf(x, y, a, b, c); break;
      default: say(x, y, (const char *)(uintptr_t)(u32)((u8)a | (u8)b << 8), c);
    }
  }
}

/* ================= small drawing helpers ================= */
/* sprites: 0..5 colours with symbol, 6 rock, 7 spark, 8..13 colours plain (pods) */
static void spr(int cx, int cy, int k) {
  const u8 *s = D + O_SPR + k * 256;
  for (int i = 0; i < 256; i++) if (s[i] != CLEAR) pset(cx - 8 + (i & 15), cy - 8 + (i >> 4), s[i]);
}
static void star(int x, int y, int sc, int c) { for (int i = 0; i < 49; i++) if (D[O_STAR + i / 7] >> i % 7 & 1) rectf(x + i % 7 * sc, y + i / 7 * sc, sc, sc, c); }
static void star7(int x, int y, int c) { star(x, y, 1, c); }
static void draw_baby(int cx, int cy) { shape(O_BABY, cx, cy); }
/* draws a pearl as it sits in the reef */
static void draw_cell(int cx, int cy, int v) {
  int b = BASE(v);
  if (b == STONE) { spr(cx, cy, 6); return; }
  if (!b) return;
  if (v & K_POD) { spr(cx, cy, b + 7); ellf(cx, cy + 1, 5, 4, RAMP[b][2]); draw_baby(cx, cy + 1); }
  else spr(cx, cy, b - 1);
  if (v & K_ICE) shape(O_ICE, cx, cy);
}
/* draws a pearl that is waiting to be shot or flying */
static void draw_shot(int cx, int cy, int k) {
  if (k == PRISM) { int c = tph(7) % 6; spr(cx, cy, c + 8);
    for (int i = 0; i < 4; i++) circf(cx - 4 + (i & 1) * 8, cy - 4 + (i >> 1) * 8, 2, RAMP[1 + (c + 1 + i) % 6][1]);
    star7(cx - 3, cy - 3, WHITE); }
  else if (k == SPARK) { spr(cx, cy, 7); int f = tph(14); static const u8 FC[4] = { YEL1, ORA1, WHITE, YEL2 };
    static const i8 AT[4][2] = { { 4, -9 }, { 5, -10 }, { 3, -10 }, { 4, -11 } };
    for (int i = 0; i < 4; i++) pset(cx + AT[i][0], cy + AT[i][1], FC[(f + i) & 3]);
    star7(cx - 3, cy - 3, f & 1 ? YEL1 : ORA1); }
  else if (k) spr(cx, cy, k - 1);
}

/* level-up rewards: automatic, unlocked by your Shell rank */
enum { PK_GUIDE, PK_TIDE, PK_SPARK, PK_PATIENT, PK_SIGHT, PK_LUCKY, PK_RESCUE, PK_FULL, NPK };
static int perk_rank(int p) { return p == PK_FULL ? 10 : p + 2; }
static int has(int p) { return SV.rank >= perk_rank(p); }
static u32 xp_need(int rank) { return 600u + 450u * (u32)rank; }
static int next_perk(void) { for (int p = 0; p < NPK; p++) if (!has(p)) return p; return -1; }

static u32 grng(void) { u32 x = SV.rng ? SV.rng : 1; x ^= x << 13; x ^= x >> 17; x ^= x << 5; SV.rng = x; return x; }
static int grand(int n) { return n > 0 ? (int)((grng() >> 8) % (u32)n) : 0; }

/* ================= the reef grid ================= */
static int odd_row(int r) { return (r + SV.shiftPar) & 1; }
static int cell_x(int i) { return FX0 + 8 + i % COLS * 16 + (odd_row(i / COLS) ? 8 : 0); }
static int row_y(int r) { return TOP + 8 + (SV.drop + r) * RH; }
static int cell_y(int i) { return row_y(i / COLS); }
static int valid(int r, int c) { return (unsigned)r < ROWS && (unsigned)c < (unsigned)(COLS - odd_row(r)); }
static int nbrs(int i, u8 out[6]) {
  int r = i / COLS, c = i % COLS, o = odd_row(r), n = 0;
  for (int k = 0; k < 6; k++) { int a = r + (k < 2 ? 0 : k < 4 ? -1 : 1), b = c + (k & 1) - (k < 2 ? !(k & 1) : 1 - o); if (valid(a, b)) out[n++] = (u8)(a * COLS + b); }
  return n;
}
/* spreads from the first t cells in the queue; mk gets the distance + 1. col 0 takes any pearl;
 * for a colour, frozen pearls do not join. Returns how many cells were reached. */
static int spread(int t, int col, u8 *mk) {
  for (int h = 0; h < t; h++) { u8 nb[6]; int i = Z->q[h], n = nbrs(i, nb);
    for (int k = 0; k < n; k++) { int j = nb[k], v = SV.grid[j];
      if (!mk[j] && v && (!col || (BASE(v) == col && !(v & K_ICE)))) { mk[j] = (u8)mini(250, mk[i] + 1); Z->q[t++] = (u8)j; } } }
  return t;
}
/* marks pearls that no longer hang from the ceiling */
static int mark_floating(u8 *fl) {
  Grid seen; memset(seen, 0, CELLS); int t = 0, n = 0;
  for (int c = 0; c < COLS; c++) if (SV.grid[c]) { seen[c] = 1; Z->q[t++] = (u8)c; }
  spread(t, 0, seen);
  for (int i = 0; i < CELLS; i++) n += fl[i] = SV.grid[i] && !seen[i];
  return n;
}
static int count_cells(void) { int n = 0; for (int i = 0; i < CELLS; i++) n += SV.grid[i] != 0; return n; }
static int color_counts(int cnt[8]) {
  memset(cnt, 0, 8 * sizeof *cnt); int kinds = 0;
  for (int i = 0; i < CELLS; i++) { int b = SV.grid[i]; if (COLOUR(b) && !cnt[BASE(b)]++) kinds++; }
  return kinds;
}

/* what one shot does to the reef: used by the real game and by the test autopilot */
typedef struct { int popped, dropped, babies, cracked, success, color; } Res;
static void take(Res *R, int i) { if (SV.grid[i] & K_POD) R->babies++; SV.grid[i] = 0; }
static void apply_shot(int land, int kind, int hit, Res *R) {
  memset(R, 0, sizeof *R); memset(Z->popMk, 0, 3 * CELLS);
  if (kind == SPARK) {
    for (int i = 0; i < CELLS; i++) if (SV.grid[i]) {
      int dx = cell_x(i) - cell_x(land), dy = cell_y(i) - cell_y(land), d = dx * dx + dy * dy;
      if (d < 34 * 34) { Z->popMk[i] = (u8)(1 + (d >= 14 * 14) + (d >= 28 * 28)); take(R, i); R->popped++; } }
    R->success = 1;
  } else {
    int col = kind;
    if (kind == PRISM) {
      if (hit >= 0 && COLOUR(SV.grid[hit])) col = BASE(SV.grid[hit]);
      else { int cnt[8]; color_counts(cnt); col = 1; for (int i = 2; i <= 6; i++) if (cnt[i] > cnt[col]) col = i; }
    }
    R->color = col;
    SV.grid[land] = (u8)col; Z->popMk[land] = 1; Z->q[0] = (u8)land;
    int n = spread(1, col, Z->popMk);
    if (n >= 3 || (kind == PRISM && n >= 2)) {
      R->success = 1; R->popped = n;
      for (int i = 0; i < CELLS; i++) if (Z->popMk[i]) { take(R, i); u8 nb[6]; int k = nbrs(i, nb);
        while (k--) { u8 *v = &SV.grid[nb[k]]; if (*v & K_ICE) { *v &= (u8)~K_ICE; Z->crackMk[nb[k]] = 1; R->cracked++; } } }
    } else memset(Z->popMk, 0, CELLS);
  }
  if (R->success) { R->dropped = mark_floating(Z->fallMk); for (int i = 0; i < CELLS; i++) if (Z->fallMk[i]) take(R, i); }
}

/* ================= tracing a shot ================= */
static float dist2(int i, float x, float y) { float dx = cell_x(i) - x, dy = cell_y(i) - y; return dx * dx + dy * dy; }
static void add_pt(Trace *t, float x, float y) { t->px[t->n] = x; t->py[t->n] = y; t->n++; }
static void trace(float ang, Trace *t) {
  float x = OX, y = OY, dx = cosd(ang) * 2, dy = -sind(ang) * 2, len = 0;
  t->n = 0; t->land = t->hit = -1; t->firstBounce = -1;
  float ceilY = (float)(TOP + 8 + SV.drop * RH), best;
  for (;;) {
    add_pt(t, x, y);
    for (;;) {
      x += dx; y += dy; len += 2;
      float wall = x < FX0 + 8 ? FX0 + 8 : FX1 - 8;
      if (x < FX0 + 8 || x > FX1 - 8) { x = 2 * wall - x; dx = -dx; if (t->firstBounce < 0) t->firstBounce = len; if (t->n < MAXPTS - 1) break; }
      if (y <= ceilY) { y = ceilY; goto stop; }
      best = 13.5f * 13.5f; int v = (int)((y - TOP - 8) / RH + 0.5f) - SV.drop;
      for (int i = maxi(0, (v - 1) * COLS), e = mini(CELLS, (v + 2) * COLS); i < e; i++) if (SV.grid[i]) { float d = dist2(i, x, y); if (d < best) { best = d; t->hit = i; } }
      if (t->hit >= 0) goto stop;
    }
  }
stop:
  add_pt(t, x, y);
  /* the nearest free spot beside the pearl it hit, or on the ceiling; failing that, any free spot that touches the reef */
  best = 1e9f;
  for (int any = 0; any < 2 && t->land < 0; any++) for (int i = 0; i < CELLS; i++) {
    if (SV.grid[i] || !valid(i / COLS, i % COLS)) continue;
    int ok = i < COLS && (any || t->hit < 0); u8 nb[6]; int k = nbrs(i, nb);
    while (k--) if (any ? SV.grid[nb[k]] : nb[k] == t->hit) ok = 1;
    if (ok) { float d = dist2(i, x, y); if (d < best) { best = d; t->land = i; } }
  }
}

/* ================= sound queue ================= */
static void snd(int s) { int n = (Z->sndt + 1) & 15; if (n == Z->sndh) return; Z->sndq[Z->sndt] = (u8)s; Z->sndt = n; }
int tp_next_sound(void) { if (Z->sndh == Z->sndt) return TSND_NONE; int s = Z->sndq[Z->sndh]; Z->sndh = (Z->sndh + 1) & 15; return SV.mute ? TSND_NONE : s; }

/* ================= effects ================= */
static Fx *fx_new(int kind, int cell) {
  Fx *f = Z->fx; for (int i = 0; i < NFX && f->on; i++) f++;
  memset(f, 0, sizeof *f); f->on = 1; f->kind = (u8)kind; f->x = (float)cell_x(cell); f->y = (float)cell_y(cell); return f;
}
static void fx_fall(int cell, int v, int up, int slow, int late) {
  Fx *f = fx_new(FX_FALL, cell); f->v = (u8)v; f->vx = (float)(grand(80) - 40); f->vy = (float)(-up - grand(60)); f->t = -0.01f * slow * grand(late);
}
static void popup(int x, int y, const char *s, int c) {
  Pop *p = Z->pops, *q; for (q = p; q < Z->pops + 8; q++) { if (!q->on) { p = q; break; } if (q->t > p->t) p = q; }
  s = str(s); int n = 0; while (s[n]) n++;
  n = n * CW / 2 + 1; x = maxi(FX0 + n, mini(FX1 - n, x)); float yy = (float)maxi(12, y);
  for (q = Z->pops; q < Z->pops + 8; q++) if (q != p && q->on && q->t < 0.5f && (int)clampf(q->y - yy, -11, 11) > -11 && q->y - yy < 11 && q->x - x < 60 && x - q->x < 60) yy = q->y + 12;
  p->on = 1; p->x = (i16)x; p->y = yy; p->t = 0; p->c = (u8)c; n = 0; while ((p->s[n] = s[n])) n++;
}
static int fx_busy(void) { for (Fx *f = Z->fx; f < Z->fx + NFX; f++) if (f->on && f->kind <= FX_FALL && f->t < 0.6f) return 1; return 0; }

/* ================= levels ================= */
/* laid out ahead of time by gendata.py: the starting reef and the random state after making it */
typedef struct { u32 rng; u8 nc, spd, goal, babies, par, tip, pad[2]; Grid grid; } LDef;
static const LDef *level_def(int L) { return (const LDef *)(D + O_LEVELS) + L; }
static void new_game(int mode) {
  u32 r = SV.rng; memset(&SV.mode, 0, sizeof SV - offsetof(Save, mode)); SV.rng = r;
  SV.mode = (u8)mode; SV.meter = has(PK_FULL) ? 1.f : 0.f; SV.aim = 90; dirty = 1;
}
static void start_level(int L) {
  const LDef *d = level_def(L); new_game(MODE_LEVEL);
  SV.level = (u8)L; SV.nc = d->nc; SV.spd = (u8)(d->spd + has(PK_PATIENT)); SV.goal = d->goal; SV.babies = SV.babiesTotal = d->babies; SV.par = d->par;
  memcpy(SV.grid, d->grid, CELLS);
  SV.rng = d->rng ^ (SV.playT * 7919u + SV.shotsAll * 31u + 17u);
}
static void start_endless(void) {
  new_game(MODE_ENDLESS); SV.rng ^= 0xA5A5u + SV.playT * 13u + SV.shotsAll; grng();
  SV.nc = 4; SV.spd = 7;
  for (int i = 0; i < 6 * COLS; i++) { int r = i / COLS, c = i % COLS; if (!valid(r, c)) continue;
    int col = 1 + grand(4);
    if (c > 0 && grand(100) < 45) col = SV.grid[i - 1]; else if (r > 0 && grand(100) < 30 && SV.grid[i - COLS]) col = SV.grid[i - COLS];
    SV.grid[i] = (u8)col; }
}
static int endless_every(void) { return maxi(4, 7 - (int)(SV.score / 5000)); }
static int endless_colors(void) { return 4 + (SV.score >= 3000) + (SV.score >= 9000); }

/* the next pearl: only colours still on the reef */
static int new_piece(void) {
  int cnt[8], kinds = color_counts(cnt), tot = 0, lucky = has(PK_LUCKY);
  if (!kinds) return 1 + grand(SV.nc);
  for (int i = 1; i <= 6; i++) { if (cnt[i]) cnt[i] = lucky ? cnt[i] + 4 : 1; tot += cnt[i]; }
  int p = grand(tot), i = 1; while (p >= cnt[i]) p -= cnt[i++];
  return i;
}
static void fix_queue(void) {
  int cnt[8], kinds = color_counts(cnt);
  for (u8 *v = &SV.cur; v < &SV.cur + 3; v++) if (!*v || (*v <= 6 && kinds && !cnt[*v])) *v = (u8)new_piece();
}

/* ================= play state (not saved: rebuilt on load) ================= */
static int lowRow(void) { int i = CELLS - 1; while (i >= 0 && !SV.grid[i]) i--; return i < 0 ? -1 : SV.drop + i / COLS; }

static void spawn_effects(Res *R) {
  for (int i = 0; i < CELLS; i++) { int p = Z->popMk[i], was = Z->was[i];
    if (p) { Fx *f = fx_new(FX_POP, i); f->t = -0.035f * (p - 1); f->v = (u8)(was ? was : R->color); }
    if (Z->fallMk[i]) fx_fall(i, was, 40, 4, 4);
    if (Z->crackMk[i]) for (int k = 0; k < 4; k++) { Fx *f = fx_new(FX_CRACK, i); f->vx = (float)(grand(120) - 60); f->vy = (float)(-grand(80)); }
    if ((p || Z->fallMk[i]) && (was & K_POD)) fx_new(FX_BABY, i)->t = -0.2f;
  }
}

/* ================= shooting ================= */
static float seg_len(Trace *t, int i) { float x = t->px[i + 1] - t->px[i], y = t->py[i + 1] - t->py[i]; return __builtin_sqrtf(x * x + y * y); }
static void fire(void) {
  Trace *t = &Z->shotTr; trace(SV.aim, t);
  if (t->land < 0) { snd(TSND_DENY); return; }
  /* end the path on the spot the pearl will stick to */
  t->n--; add_pt(t, (float)cell_x(t->land), (float)cell_y(t->land));
  Z->shotKind = SV.cur; SV.cur = SV.nxt; SV.nxt = SV.nxt2; SV.nxt2 = (u8)new_piece();
  flying = 1; Z->shotDist = 0; SV.shots++; Z->guideValid = 0; SV.tips |= 1;
  snd(TSND_FIRE);
}
static void push_row(void) {
  for (int i = CELLS - 1; i >= 0; i--) SV.grid[i] = i < COLS ? 0 : SV.grid[i - COLS];
  SV.shiftPar ^= 1;
  int nc = endless_colors();
  for (int c = 0; valid(0, c); c++) {
    int col = 1 + grand(nc), up = SV.grid[COLS + c];
    if (c > 0 && grand(100) < 45) col = BASE(SV.grid[c - 1]);
    else if (grand(100) < 35 && up) col = BASE(up);
    if (SV.score > 6000 && grand(100) < 5) col = STONE;
    SV.grid[c] = (u8)col;
  }
  SV.sinceRow = 0; yoff = -RH; snd(TSND_REEF);
}
static void finish(int win) {
  int endless = SV.mode == MODE_ENDLESS, L = SV.level; Z->winBonus = 0; Z->winNew = 0;
  if (win) {
    Z->winBonus = (SV.goal == GOAL_CLEAR ? 1000u : 600u) + (u32)maxi(0, SV.par - SV.shots) * 100u;
    SV.score += Z->winBonus; SV.levelsWon++;
    if (L + 1 < NLEV && SV.unlocked < L + 1) SV.unlocked = (u8)(L + 1);
  } else snd(TSND_WARN);
  Z->winStars = win ? SV.shots <= SV.par ? 3 : SV.shots * 2 <= SV.par * 3 ? 2 : 1 : -endless;
  if (win && Z->winStars > SV.stars[L]) SV.stars[L] = (u8)Z->winStars;
  u32 *best = win ? &SV.best[L] : &SV.endlessBest;
  if ((win || endless) && SV.score > *best) { *best = SV.score; Z->winNew = 1; }
  Z->winScore = SV.score; Z->winXp = win ? SV.score / 4u + (u32)Z->winStars * 100u : SV.score / (endless ? 4u : 8u);
  Z->winRankFrom = SV.rank; Z->winPerk = -1; SV.xp += Z->winXp;
  while (SV.xp >= xp_need(SV.rank) && SV.rank < 99) { SV.xp -= xp_need(SV.rank); SV.rank++; for (int p = 0; p < NPK; p++) if (perk_rank(p) == SV.rank) Z->winPerk = p; }
  SV.mode = MODE_NONE; dirty = 1; Z->endKind = 2 - win; endT = win ? 1.1f : 1.0f;
}
static u8 special(void) { SV.meter = 0; SV.specials++; return has(PK_SPARK) && !(SV.specials & 1) ? SPARK : PRISM; }
static void land(void) {
  int at = Z->shotTr.land, kind = Z->shotKind, x = cell_x(at), y = cell_y(at), level = SV.mode == MODE_LEVEL;
  flying = 0; memcpy(Z->was, SV.grid, CELLS);
  Res R; apply_shot(at, kind, Z->shotTr.hit, &R);
  if (kind == SPARK) { fx_new(FX_BLAST, at); snd(TSND_SPARK); }
  if (kind == PRISM) { fx_new(FX_RING, at); snd(TSND_PRISM); }
  SV.shotsAll++;
  if (R.success) {
    SV.streak++;
    int st = mini(4, SV.streak - 1);
    u32 pts = (u32)(R.popped * 10 + R.dropped * 20 + (R.dropped >= 5 ? R.dropped * R.dropped * 2 : 0));
    pts = pts * (u32)(2 + st) / 2u + (u32)R.babies * (has(PK_RESCUE) ? 500u : 250u);
    SV.score += pts;
    popup(x, y - 10, fmt(S_GAINED, pts), R.dropped >= 4 ? YEL2 : WHITE);
    if (st) popup(x, y + 4, fmt(S_STREAK, (2 + st) / 2, st & 1 ? S_HALF : S_EMPTY), FOAM);
    if (R.babies) popup(x, y - 22, nth(S_SAVED, R.babies > 1), ORA2);
    snd(R.popped >= 7 || R.dropped >= 4 ? TSND_BIGPOP : TSND_POP);
    if (R.dropped) snd(TSND_DROP); if (R.babies) snd(TSND_BABY); if (R.cracked) snd(TSND_ICE);
    SV.meter += (R.popped * 2 + R.dropped * 3) * (has(PK_TIDE) ? 5 : 4) / 240.f;
    SV.popped += (u32)(R.popped + R.dropped); SV.rescued += (u32)R.babies;
    if (level) SV.babies = (u8)maxi(0, SV.babies - R.babies);
  } else { SV.streak = 0; if (level) SV.misses++; snd(TSND_STICK); }
  spawn_effects(&R);
  dirty = 1;
  int left = count_cells();
  if (level) {
    if (SV.goal == GOAL_CLEAR ? !left : !SV.babies) {
      if (left) { /* the rest of the reef lets go */
        for (int i = 0; i < CELLS; i++) if (SV.grid[i]) { fx_fall(i, SV.grid[i], 30, 2, 10); SV.grid[i] = 0; }
        SV.score += (u32)left * 10u; snd(TSND_DROP);
      }
      finish(1); return;
    }
    if (SV.misses >= SV.spd) { SV.drop++; SV.misses = 0; yoff = -RH; snd(TSND_REEF); }
  } else {
    SV.sinceRow++;
    if (!left) { SV.score += 1000; popup(OX, 100, S_SWEEP, YEL2); push_row(); push_row(); }
    else if (SV.sinceRow >= endless_every()) push_row();
    SV.nc = (u8)endless_colors();
  }
  if (lowRow() >= DEADROW) { finish(0); return; }
  if (SV.meter >= 1.f) {
    u8 k = special(); if (SV.nxt <= 6) SV.nxt = k; else SV.nxt2 = k;
    popup(OX, 150, nth(S_SPECIAL, k == PRISM), YEL2);
  }
  fix_queue();
}
static void update_fx(float dt) {
  for (Fx *f = Z->fx; f < Z->fx + NFX; f++) { if (!f->on) continue; f->t += dt; if (f->t < 0) continue;
    int k = f->kind; float end = k == FX_POP ? 0.3f : k == FX_CRACK ? 0.5f : k >= FX_BLAST ? 0.4f : 99;
    if (k == FX_BABY) { f->vy = -70; f->vx = sin_(f->t * 9) * 30; if (f->y < -12) end = 0; }
    if (k == FX_FALL) f->vy += 700 * dt;
    if (k == FX_CRACK) f->vy += 400 * dt;
    f->x += f->vx * dt; f->y += f->vy * dt;
    if (k == FX_FALL) { float x = clampf(f->x, FX0 + 8, FX1 - 8); if (x != f->x) { f->x = x; f->vx *= -0.5f; } if (f->y > 260) end = 0; }
    if (f->t > end) f->on = 0; }
  for (Pop *p = Z->pops; p < Z->pops + 8; p++) if (p->on) { p->t += dt; p->y -= 18 * dt; if (p->t > 1.1f) p->on = 0; }
}
static void clear_fx(void) { memset(Z->fx, 0, sizeof Z->fx); memset(Z->pops, 0, sizeof Z->pops); flying = 0; yoff = 0; endT = -1; Z->endKind = 0; Z->guideValid = 0; }

/* ================= drawing the pool ================= */
/* area 6 is the deep tide; pool: the narrow one with rock walls. The last backdrop is kept. */
static void draw_bg(int a, int pool) {
  int key = 1 + a + (pool ? 0 : 7), next = Z->bgKey != key; Z->bgKey = key;
  if (next) {
    for (int i = 0; i < TP_W * TP_H; i++) { int y = i / TP_W; fb[i] = D[(BAYER[(y & 3) * 4 + (i & 3)] < y * 17 / 240 ? O_BGBOT : O_BGTOP) + a]; }
    shape((int)((const u32 *)(D + O_BG))[key - 1], 0, 0);
  }
  memcpy(next ? Z->bg : Z->frame, next ? Z->frame : Z->bg, TP_W * TP_H);
}
static void draw_ceiling(int y1) {
  if (y1 < 1) return;
  for (int y = 0; y < y1; y++) hline(FX0, FX1 - 1, y, y % 7 == 6 ? INK : y / 7 & 1 ? SANDD : BROWN);
  for (int x = FX0 + 6; x < FX1; x += 24) for (int y = 0; y < y1; y++) if (((y / 7) & 1) == ((x / 24) & 1)) pset(x, y, INK);
  hline(FX0, FX1 - 1, y1, INK);
  for (int x = FX0 + 3; x < FX1; x += 12) { pset(x, y1 + 1, SANDD); pset(x + 1, y1 + 2, SANDD); }
}
static void ring(int x, int y, int r, int c) { ello(x, y, r, r, c); }
static void draw_fx(void) {
  for (Fx *f = Z->fx; f < Z->fx + NFX; f++) { if (!f->on) continue; int x = (int)f->x, y = (int)f->y, v = f->v, b = BASE(v); float t = f->t;
    switch (f->kind) {
      case FX_POP: if (t < 0) { draw_cell(x, y, v); break; } if (b == STONE) { ring(x, y, 4 + (int)(t * 30), LGREY); break; }
        { int r = 5 + (int)(t * 40); ring(x, y, r, RAMP[b][2]); if (r > 6) ring(x, y, r - 2, RAMP[b][1]);
        for (int k = 0; k < 4; k++) { int a = k * 1800 + 802; rectf(x + (int)(sini(a + 1800) * r * 1.2f), y + (int)(sini(a) * r * 1.2f), 2, 2, RAMP[b][1]); } break; }
      case FX_FALL: draw_cell(x, y, t < 0 ? v : v & ~K_ICE); break;
      case FX_BABY: draw_baby(x, y); if (t >= 0 && ((int)(t * 6)) & 1) { pset(x - 1, y - 6, FOAM); pset(x + 2, y - 9, FOAM); } break;
      case FX_CRACK: rectf(x, y, 2, 2, (f - Z->fx) & 1 ? WHITE : FOAM); break;
      case FX_BLAST: { int r = 6 + (int)(t * 90); ring(x, y, r, YEL2); ring(x, y, r - 3, ORA1); if (t < 0.12f) circf(x, y, 10, WHITE); break; }
      case FX_RING: { int r = 6 + (int)(t * 70); for (int k = 0; k < 6; k++) ring(x, y, r + k, RAMP[1 + k][1]); break; }
    } }
  for (Pop *p = Z->pops; p < Z->pops + 8; p++) if (p->on) say(p->x, (int)p->y, p->s, p->c | SHADOW | MID);
}
static void draw_crab(int cx, float aim) {
  shape(O_CRAB, cx, 233);
  /* the eyes look where you aim */
  float dx = cosd(aim), dy = -sind(aim);
  int x = cx - 10 + (int)(dx * 1.6f + 0.5f) - (dx < 0), y = 223 + (int)(dy * 1.6f) - (dy < 0);
  rectf(x, y, 2, 2, INK); rectf(x + 16, y, 2, 2, INK);
}
static void draw_guide(void) {
  Trace *t = &Z->guideTr;
  if (!Z->guideValid || Z->guideAim != SV.aim) { trace(SV.aim, t); Z->guideValid = 1; Z->guideAim = SV.aim; }
  int longer = has(PK_GUIDE), col = SV.cur - 1u < 6 ? RAMP[SV.cur][2] : WHITE;
  float lim = !longer && t->firstBounce > 0 ? t->firstBounce + 36 : 1e9f, acc = 0, g = SV.lowfx ? 0 : T * 24 - 8 * tph(3);   /* a dot every 8 pixels, drifting */
  if (g <= 0) g += 8;
  for (int i = 0; i + 1 < t->n; i++) { float L = seg_len(t, i); if (L <= 0) continue; float ux = (t->px[i + 1] - t->px[i]) / L, uy = (t->py[i + 1] - t->py[i]) / L;
    for (; g < acc + L; g += 8) { float s = g - acc; if (g >= 14 && g <= lim) rectf((int)(t->px[i] + ux * s), (int)(t->py[i] + uy * s), 2, 2, col); }
    acc += L; }
  if (longer && t->land >= 0) { int x = cell_x(t->land), y = cell_y(t->land); ring(x, y, 7, col); ring(x, y, 6, INK); }
  /* pointer */
  float dx = cosd(SV.aim), dy = -sind(SV.aim);
  for (int k = 11; k < 17; k++) rectf(OX + (int)(dx * k) - 1, OY + (int)(dy * k) - 1, 2, 2, WHITE);
}
static void draw_bar(int x, int y, int w, int h, int fw, int fg) { rectf(x, y, w, h, INK); rectf(x + 1, y + 1, w - 2, h - 2, DEEP); rectf(x + 1, y + 1, mini(fw, w - 2), h - 2, fg); }
static void draw_rank(int x, int y, int w) {
  say(x, y, fmt(S_RANK, SV.rank), FOAM);
  draw_bar(x, y + 12, w, 7, (int)((u32)(w - 2) * mini((int)SV.xp, 1 << 24) / xp_need(SV.rank)), YEL1);
}
static void draw_hud(void) {
  rectf(FX1 + 4, 0, 320 - FX1 - 4, 240, NAVY); rectf(FX1 + 4, 0, 1, 240, DEEP);
  int lv = SV.mode == MODE_ENDLESS;
  shape(O_HUD, 0, 0);
  say(HUDX, 4, lv ? S_DEEP_TIDE : nth(S_AREA_NAME, SV.level / 10), FOAM);
  say(HUDX, 16, lv ? S_ENDLESS : fmt(S_LEVEL, SV.level), WHITE);
  say(HUDX, 46, fmt(S_NUM, SV.score), YEL1);
  if (lv) { say(HUDX, 62, S_BEST_ONLY, GREY); say(HUDX + 40, 62, fmt(S_NUM, SV.endlessBest), LGREY); }
  else if (SV.goal == GOAL_RESCUE) { draw_baby(HUDX + 6, 67); say(HUDX + 16, 62, fmt(S_FREE, SV.babiesTotal - SV.babies, SV.babiesTotal), ORA2); }
  else say(HUDX, 62, fmt(S_PEARLS, count_cells()), LGREY);
  if (!lv) {
    int left = SV.par - SV.shots, tier = 3; if (left < 0) { left = SV.par * 3 / 2 - SV.shots; tier = left < 0 ? 1 : 2; }
    for (int i = 0; i < 3; i++) star7(HUDX + i * 9, 80, i < tier ? YEL1 : DGREY);
    say(HUDX + 30, 78, tier > 1 ? fmt(S_LEFT, left) : S_KEEP, tier > 1 ? WHITE : GREY);
  } else say(HUDX, 78, fmt(S_SHOTS, SV.shots), LGREY);
  draw_shot(HUDX + 10, 118, SV.nxt);
  if (has(PK_SIGHT)) draw_shot(HUDX + 32, 118, SV.nxt2);
  int every = lv ? endless_every() : SV.spd, done = lv ? SV.sinceRow : SV.misses;
  say(HUDX, 134, nth(S_DROPS, lv), GREY);
  for (int i = 0; i < every; i++) { int x = HUDX + 5 + i * 12, y = 153; if (i < every - done) { circf(x, y, 4, SEAL); pset(x - 1, y - 2, FOAM); } else ring(x, y, 4, DEEP); }
  draw_bar(HUDX, 179, 106, 9, (int)(104 * SV.meter), SV.meter > 0.85f ? blink(6, FOAM, SEAL) : SEAL);
  draw_rank(HUDX, 196, 106);
}
static int warning(void) { return lowRow() >= DEADROW - 2; }
static void draw_play(int showAim) {
  draw_bg(Z->bgArea, 1);
  int yo = (int)yoff, still = !flying && endT < 0;
  draw_ceiling(TOP + SV.drop * RH + yo - 2);
  for (int i = 0; i < CELLS; i++) if (SV.grid[i]) draw_cell(cell_x(i), cell_y(i) + yo, SV.grid[i]);
  /* the line the reef must not cross */
  int c = warning() ? blink(4, RED1, RED0) : Z->bgArea <= 2 ? FOAM : SEAL;
  for (int x = FX0; x < FX1; x += 8) hline(x, x + 3, 191, c);
  draw_fx();
  if (showAim && still) draw_guide();
  if (flying) {
    Trace *t = &Z->shotTr; float d = Z->shotDist, L = 0; int i = 0;
    for (; i + 2 < t->n; i++) { L = seg_len(t, i); if (d <= L) break; d -= L; }
    d = clampf(d / seg_len(t, i), 0, 1);
    draw_shot((int)(t->px[i] + (t->px[i + 1] - t->px[i]) * d), (int)(t->py[i] + (t->py[i + 1] - t->py[i]) * d), Z->shotKind);
  }
  draw_crab(OX, SV.aim);
  if (still) draw_shot(OX, OY, SV.cur);
  draw_shot(56, 226, SV.nxt); ring(56, 226, 9, INK);
  draw_hud();
  if (SV.mode == MODE_LEVEL && !SV.level && !SV.shots && scene == SC_PLAY) { say(OX, 150, S_AIM, WHITE | SHADOW | MID); say(OX, 164, S_SHOOT, WHITE | SHADOW | MID); }
}

/* ================= panels and menus ================= */
#define HEAD (SIZE(2) | SHADOW | MID)
static void panel(int x, int y, int w, int h) { rectf(x + 3, y + 3, w, h, INK); rectf(x, y, w, h, NAVY); recto(x, y, w, h, SEAL); recto(x + 1, y + 1, w - 2, h - 2, DEEP); }
/* first replaces the first item's text; the sound row also shows on or off */
static void menu_list(int x, int y, const char *first, const char *items, int n, int sound) {
  sel = (sel + nav + 48 * n) % n;
  for (int i = 0; i < n; i++) { int yy = y + i * 16;
    if (i == sel) draw_shot(x + 6, yy + 4, 1 + tph(2) % 6);
    say(x + 18, yy, i ? nth(items, i) : first, i == sel ? WHITE : LGREY);
    if (i == sound) say(y == 78 ? 140 : 214, yy, nth(S_ONOFF, SV.mute), SV.mute ? GREY : GRN2); }
}
static int menu_key(u32 b) { if (b) snd(TSND_MENU); return b != 0; }
#define GO(pr) menu_key((pr) & (TP_PLAY | TP_CENTER))
#define BACK(pr) menu_key((pr) & TP_LEFT)
static void go_map(void) { scene = SC_MAP; sel = SV.mode == MODE_LEVEL ? SV.level : SV.unlocked; }
static void go_help(void) { Z->helpFrom = scene; Z->helpPage = 0; scene = SC_HELP; }
static void toggle_mute(void) { SV.mute = !SV.mute; dirty = 1; }
static void start_play_scene(void) { clear_fx(); fix_queue();
  if (SV.meter >= 1.f && SV.nxt <= 6 && SV.nxt2 <= 6) SV.nxt = special();
  Z->bgArea = SV.mode == MODE_ENDLESS ? 6 : SV.level / 10; scene = SC_INTRO; }
static void begin(int mode, int L) { if (mode == MODE_ENDLESS) start_endless(); else start_level(L); start_play_scene(); }
static void press_play(int x, int y, const char *s) { say(x, y, s, blink(2, WHITE, GREY) | MID); }

static void scene_intro(u32 pr) {
  draw_play(0);
  panel(14, 30, 180, 150);
  if (SV.mode == MODE_ENDLESS) {
    say(104, 40, S_DEEP_TIDE, YEL1 | HEAD);
    para(104, 70, S_DEEP_INTRO, WHITE | MID, 21);
    say(104, 128, fmt(S_BEST, SV.endlessBest), LGREY | MID);
  } else {
    say(104, 38, fmt(S_LEVEL, SV.level), YEL1 | HEAD);
    say(104, 62, nth(S_AREA_NAME, SV.level / 10), FOAM | MID);
    say(104, 80, nth(S_GOAL_INTRO, SV.goal), WHITE | MID);
    for (int i = 0; i < 3; i++) star7(64 + i * 10, 96, YEL1);
    say(104, 108, fmt(S_STARS3, SV.par), LGREY | MID);
    para(104, 126, nth(S_TIP, level_def(SV.level)->tip), FOAM | MID, 21);
  }
  press_play(104, 166, S_PRESS_PLAY);
  if (GO(pr)) scene = SC_PLAY;
  if (BACK(pr)) go_map();
}
static void scene_play(u32 pr, int wh, float dt) {
  if (wh && !flying && endT < 0) SV.aim = clampf(SV.aim - (wh > 2 || wh < -2 ? wh * 1.6f : (float)wh), 10, 170);
  if (yoff < 0) { yoff += 70 * dt; if (yoff > 0) yoff = 0; Z->guideValid = 0; }
  if (endT >= 0) {
    endT -= dt; update_fx(dt); draw_play(0);
    if (endT < 0) { if (fx_busy()) endT = 0.05f; else { int win = Z->endKind == 1; scene = win ? SC_WIN : SC_LOSE; Z->winT = 0; snd(win ? TSND_WIN : TSND_LOSE); } }
    return;
  }
  if (BACK(pr)) { scene = SC_PAUSE; sel = 0; dirty = 1; draw_play(0); return; }
  if (!flying) {
    if (pr & TP_RIGHT) { u8 t = SV.cur; SV.cur = SV.nxt; SV.nxt = t; snd(TSND_SWAP); }
    else if ((pr & (TP_PLAY | TP_CENTER)) && yoff > -3) fire();
  }
  if (flying) {
    float before = Z->shotDist, now = before + 540 * dt, acc = 0; Z->shotDist = now;
    for (int i = 0; i + 1 < Z->shotTr.n; i++) { if (i && before < acc && now >= acc) snd(TSND_BOUNCE); acc += seg_len(&Z->shotTr, i); }
    if (now >= acc) land();
  }
  update_fx(dt);
  int w = warning(); if (w && !Z->wasWarn) snd(TSND_WARN); Z->wasWarn = w;
  draw_play(1);
}
static void scene_pause(u32 pr) {
  draw_play(0); panel(30, 40, 148, 150); say(104, 48, S_PAUSED, YEL1 | HEAD);
  menu_list(42, 78, S_PAUSE, S_PAUSE, 6, 3);
  if (BACK(pr)) { scene = SC_PLAY; return; }
  if (GO(pr)) switch (sel) {
    case 0: scene = SC_PLAY; break;
    case 1: begin(SV.mode, SV.level); break;
    case 2: go_map(); break;
    case 3: toggle_mute(); break;
    case 4: go_help(); break;
    default: scene = SC_TITLE; sel = 0;
  }
}
static void draw_endpanel(void) {
  draw_play(0); panel(16, 16, 288, 204);
  int win = scene == SC_WIN, y = win ? 74 : 56, p = next_perk();
  if (win) {
    say(160, 26, nth(S_WIN, SV.goal), YEL1 | HEAD);
    for (int i = 0; i < 3; i++) { int lit = i < Z->winStars && Z->winT > 0.35f + i * 0.35f, x = 118 + i * 30, e = lit ? YEL0 : INK;
      for (int k = -1; k < 2; k += 2) star(x, 52 + k, 2, e);
      star(x, 52, 2, lit ? YEL1 : DGREY); }
  } else say(160, 28, nth(S_LOSE, Z->winStars < 0), RED2 | HEAD);
  say(160, y, fmt(S_SCORED, Z->winScore), WHITE | MID); y += 12;
  if (win) { say(160, y, fmt(S_BONUS, Z->winBonus), LGREY | MID); y += 12; }
  if (Z->winNew) { say(160, y, S_NEW_BEST, blink(4, YEL2, ORA1) | MID); y += 12; }
  say(160, y + 4, fmt(S_XP, Z->winXp), FOAM | MID);
  draw_rank(60, y + 18, 200); y += 44;
  if (SV.rank > Z->winRankFrom) {
    say(160, y, fmt(S_RANKUP, SV.rank), YEL2 | SHADOW | MID); y += 12; p = Z->winPerk;
    if (p >= 0) { say(160, y, nth(S_PERK_NAME, p), ORA2 | MID); para(160, y + 12, nth(S_PERK_DESC, p), LGREY | MID, 33); }
  } else if (p >= 0) { say(160, y, fmt(S_RANKAT, perk_rank(p)), GREY | MID); say(160, y + 12, nth(S_PERK_NAME, p), LGREY | MID); }
  press_play(160, 204, nth(S_END_KEYS, win + (win && SV.level + 1 >= NLEV)));
}
static void scene_end(u32 pr, float dt) {
  float before = Z->winT, now = before + dt; int win = scene == SC_WIN, endless = Z->lastMode == MODE_ENDLESS, L = Z->lastLevel, next = L + (win && L + 1 < NLEV);
  Z->winT = now; update_fx(dt);
  for (int i = 0; i < 4; i++) { float at = 0.35f + i * 0.35f; if (before < at && now >= at && (i < 3 ? win && i < Z->winStars : SV.rank > Z->winRankFrom)) snd(i < 3 ? TSND_STAR : TSND_RANK); }
  draw_endpanel();
  if (now < 0.5f) return;
  if (GO(pr)) { if (win && next == L) { scene = SC_MAP; sel = L; } else begin(Z->lastMode, next); return; }
  if (menu_key(pr & TP_RIGHT)) { begin(Z->lastMode, L); return; }
  if (BACK(pr)) { scene = endless ? SC_TITLE : SC_MAP; sel = endless ? 2 : next; }
}

/* level map: 10 tiles per area */
static void scene_map(u32 pr) {
  sel = maxi(0, mini(SV.unlocked, mini(SV.unlocked, sel) + nav));
  if (menu_key(pr & TP_RIGHT)) { sel = (sel / 10 + 1) * 10; if (sel > SV.unlocked) sel = 0; }
  int area = sel / 10, p = next_perk(), st = 0; draw_bg(area, 0);
  rectf(0, 0, 320, 22, NAVY); hline(0, 319, 22, SEAL);
  say(8, 6, fmt(S_AREA, area + 1, nth(S_AREA_NAME, area)), FOAM);
  for (int i = 0; i < NLEV; i++) st += SV.stars[i];
  star7(250, 7, YEL1); say(260, 6, fmt(S_STARSUM, st), WHITE);
  for (int i = 0; i < 10; i++) {
    int L = area * 10 + i, x = 18 + (i % 5) * 60, y = 34 + (i / 5) * 64, locked = L > SV.unlocked, s = L == sel;
    rectf(x + 2, y + 2, 50, 52, INK); rectf(x, y, 50, 52, locked ? DGREY : s ? SEA : DEEP); recto(x, y, 50, 52, s ? WHITE : locked ? GREY : SEAL);
    if (locked) { rectf(x + 18, y + 22, 14, 11, GREY); ello(x + 25, y + 20, 4, 5, GREY); rectf(x + 24, y + 26, 2, 3, INK); continue; }
    say(x + 25, y + 8, fmt(S_PLAIN, i + 1), WHITE | HEAD);
    for (int k = 0; k < 3; k++) star7(x + 11 + k * 10, y + 38, k < SV.stars[L] ? YEL1 : INK);
    if (level_def(L)->goal) draw_baby(x + 42, y + 8);
    if (s) draw_shot(x + 25, y - 2 + (int)(sin_(T * 5) * 2), 1 + area);
  }
  panel(8, 166, 304, 66);
  say(18, 174, fmt(S_LEVEL, sel), YEL1);
  say(110, 174, nth(S_GOAL_MAP, level_def(sel)->goal), WHITE);
  say(18, 188, fmt(S_BEST, SV.best[sel]), LGREY);
  draw_rank(18, 204, 150);
  if (p >= 0) { say(178, 204, S_REWARD, GREY); say(178, 216, nth(S_PERK_NAME, p), LGREY); } else say(178, 210, S_ALL, GRN2);
  say(232, 188, S_NAREA, GREY);
  if (GO(pr)) { if (SV.mode == MODE_LEVEL && SV.level == sel) start_play_scene(); else begin(MODE_LEVEL, sel); }
  if (BACK(pr)) { scene = SC_TITLE; sel = 1; }
}
static void scene_title(u32 pr) {
  draw_bg(0, 0);
  /* a little reef across the top */
  for (int c = 0; c < 20; c++) { draw_cell(8 + c * 16, 6, 1 + (c * 7 + 3) % 6); if (c < 19 && (c % 3)) draw_cell(16 + c * 16, 20, 1 + (c * 5 + 1) % 6); }
  say(160, 44, S_TIDEPOP, YEL1 | SIZE(3) | SHADOW | MID); say(160, 82, S_SUB, FOAM | SHADOW | MID);
  int level = SV.mode == MODE_LEVEL;
  panel(96, 102, 160, 92);
  menu_list(104, 110, fmt(nth(S_CONT, SV.mode ? 1 + SV.mode : SV.started != 0), level ? SV.level : SV.unlocked), S_TITLE, 5, 4);
  draw_crab(48, 70 + 40 * sin_(T));
  draw_rank(100, 206, 150);
  if (GO(pr)) switch (sel) {
    case 0: if (!SV.started) { SV.started = 1; dirty = 1; scene = SC_STORY; }
      else if (SV.mode) start_play_scene(); else begin(MODE_LEVEL, SV.unlocked);
      break;
    case 1: go_map(); break;
    case 2: if (SV.mode == MODE_ENDLESS) start_play_scene(); else begin(MODE_ENDLESS, 0); break;
    case 3: go_help(); break;
    default: toggle_mute();
  }
}
static void scene_story(u32 pr) {
  draw_bg(0, 0); panel(20, 24, 280, 180);
  say(160, 34, S_STORY_HEAD, YEL1 | HEAD);
  int y = para(160, 64, S_STORY1, WHITE | MID, 33);
  para(160, y + 8, S_STORY2, FOAM | MID, 33);
  press_play(160, 186, S_PRESS_PLAY);
  draw_crab(160, 90);
  if (GO(pr)) begin(MODE_LEVEL, 0);
}
static void scene_help(u32 pr) {
  int page = Z->helpPage;
  draw_bg(1, 0); panel(10, 8, 300, 224);
  say(160, 16, nth(S_HELP_HEAD, page), YEL1 | SHADOW | MID);
  if (!page) { for (int i = 0; i < 8; i++) say(i & 1 ? 40 : 24, 40 + i / 2 * 40 + (i & 1) * 14, nth(S_HELP0, i), i & 1 ? FOAM : WHITE); say(24, 200, S_NOMENU, GREY); }
  else { int y = 36; for (int i = 0; i < 3; i++) y = para(24, y, nth(S_HELP1, page * 3 - 3 + i), i & 1 ? FOAM : WHITE, 34) + 10; }
  say(160, 216, fmt(S_PAGE, page + 1), GREY | MID);
  if (menu_key(pr & (TP_PLAY | TP_CENTER | TP_RIGHT))) { if (++page > 2) { scene = Z->helpFrom; page = 0; } }
  else page = maxi(0, mini(2, page + (nav > 0) - (nav < 0)));
  Z->helpPage = page;
  if (BACK(pr)) scene = Z->helpFrom;
}

/* ================= API ================= */
#ifdef TP_TEST
static u32 botRs;
#endif
void tp_init(uint32_t seed) {
#ifdef TP_TEST
  botRs = seed | 1u;
#endif
  SV.magic = MAGIC; SV.ver = VER; SV.rank = 1; SV.aim = 90; SV.rng = seed * 2654435761u | 1u;
  Z->guideAim = -1; Z->winPerk = -1; Z->lastMode = MODE_LEVEL; clear_fx();
}
void tp_wheel(int ticks) { Z->wheelAcc += ticks; }
void tp_tick(uint32_t btn, float dt) {
  dt = clampf(dt, 0, 0.1f); T += dt;
  Z->secAcc += dt; if (Z->secAcc >= 1) { Z->secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~Z->prevBtn; Z->prevBtn = btn;
  int wh = Z->wheelAcc; Z->wheelAcc = 0; nav = 0;
  if (scene == SC_PLAY) Z->menuAcc = 0; else { int m = Z->menuAcc + wh; nav = m / 3; Z->menuAcc = m % 3; }
  if (SV.mode != MODE_NONE) { Z->lastMode = SV.mode; Z->lastLevel = SV.level; }
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_STORY: scene_story(pr); break;
    case SC_MAP: scene_map(pr); break;
    case SC_INTRO: scene_intro(pr); break;
    case SC_PLAY: scene_play(pr, wh, dt); break;
    case SC_PAUSE: scene_pause(pr); break;
    case SC_HELP: scene_help(pr); break;
    default: scene_end(pr, dt);
  }
}
int tp_music(void) {
  switch (scene) {
    case SC_TITLE: case SC_STORY: case SC_MAP: case SC_HELP: return 1;
    case SC_INTRO: case SC_PLAY: case SC_PAUSE: return SV.mode == MODE_ENDLESS ? 8 : 2 + SV.level / 10;
  }
  return 0;
}
const uint8_t *tp_framebuffer(void) { return fb; }
void tp_force_full(void) { Z->tilesValid = 0; }
void tp_set_lowfx(int on) { SV.lowfx = (u8)on; }
int tp_dirty_rects(TpRect *out, int max) {
  int n = 0, full = !Z->tilesValid; Z->tilesValid = 1;
  for (int ty = 0; ty < TCY; ty++) {
    TpRect *run = 0;
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u32 *p = Z->frame + (ty * TP_W + tx) * (DTILE / 4);
      for (int r = 0; r < DTILE; r++, p += TP_W / 4) for (int q = 0; q < 4; q++) { hsh = (hsh ^ p[q]) * 0x9E3779B1u; hsh ^= hsh >> 15; }
      u32 *slot = &Z->tileHash[ty * TCX + tx]; int same = *slot == hsh; *slot = hsh;
      if (same) run = 0;
      else if (run) run->w += DTILE;
      else if (n >= max) full = 1;
      else { run = &out[n++]; run->x = (u16)(tx * DTILE); run->y = (u16)(ty * DTILE); run->w = run->h = DTILE; }
    }
    /* join runs that continue the row above */
    for (int k = n - 1; k >= 0 && out[k].y == ty * DTILE; k--) for (int j = 0; j < k; j++)
      if (out[j].x == out[k].x && out[j].w == out[k].w && out[j].y + out[j].h == ty * DTILE) { out[j].h += DTILE; out[k] = out[--n]; break; }
  }
  if (full && max > 0) { out[0].x = 0; out[0].y = 0; out[0].w = TP_W; out[0].h = TP_H; return 1; }
  return n;
}
const uint32_t *tp_palette(void) { return (const u32 *)(D + O_PAL); }
const uint16_t *tp_palette565(void) { return (const u16 *)(D + O_PAL565); }
uint8_t *tp_save_data(void) { return (uint8_t *)&SV; }
uint32_t tp_save_size(void) { return sizeof(Save); }
int tp_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int tp_load(const uint8_t *data, uint32_t size) {
  const Save *s = (const Save *)data; if (size != sizeof *s || s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  SV.unlocked = (u8)mini(SV.unlocked, NLEV - 1); if (SV.level >= NLEV) SV.level = 0; if (SV.rank < 1) SV.rank = 1; if (SV.rank > 99) SV.rank = 99;
  for (int i = 0; i < NLEV; i++) SV.stars[i] = (u8)mini(SV.stars[i], 3);
  if (!(SV.aim >= 10 && SV.aim <= 170)) SV.aim = 90; if (!(SV.meter >= 0 && SV.meter <= 1.5f)) SV.meter = 0;
  if (SV.mode > MODE_ENDLESS || SV.drop > DEADROW) SV.mode = MODE_NONE;
  if (SV.goal > GOAL_RESCUE) SV.goal = GOAL_CLEAR;
  if (SV.spd > 9) SV.spd = 9;
  if (SV.nc - 1u > 5) SV.nc = 4;
  if (SV.babies > SV.babiesTotal) SV.babies = SV.babiesTotal;
  for (int i = 0; i < CELLS; i++) { u8 *v = &SV.grid[i]; if (!valid(i / COLS, i % COLS) || !BASE(*v) || (*v & 0xE0)) *v = 0; else if (BASE(*v) == STONE) *v = STONE; }
  for (u8 *v = &SV.cur; v < &SV.cur + 3; v++) if (*v > PRISM || *v == STONE) *v = 0;
  if (SV.mode != MODE_NONE && (!count_cells() || lowRow() >= DEADROW)) SV.mode = MODE_NONE;
  if (SV.mode != MODE_NONE) fix_queue();
  return 1;
}

/* ================= desktop test hooks ================= */
#ifdef TP_TEST
int tpt_scene(void) { return scene; }
int tpt_flying(void) { return flying || endT >= 0 || yoff < 0; }
int tpt_endkind(void) { return Z->endKind; }
int tpt_shots(void) { return SV.shots; }
int tpt_par(void) { return SV.par; }
u32 tpt_score(void) { return SV.score; }
int tpt_cells(void) { return count_cells(); }
int tpt_rank(void) { return SV.rank; }
int tpt_mode(void) { return SV.mode; }
int tpt_drop(void) { return SV.drop; }
int tpt_stars(int L) { return SV.stars[L]; }
void tpt_setrank(int r) { SV.rank = (u16)r; }
void tpt_unlock(int L) { SV.unlocked = (u8)L; SV.started = 1; }
void tpt_start(int L) { start_level(L); start_play_scene(); scene = SC_PLAY; }
void tpt_endless(void) { start_endless(); start_play_scene(); scene = SC_PLAY; }
void tpt_scene_set(int s) { scene = s; }
void tpt_meter(float m) { SV.meter = m; }
void tpt_seed(u32 s) { SV.rng = s | 1; }
static float botNoise = 0;
void tpt_noise(float n) { botNoise = n; }
static float rnd(void) { u32 r = botRs; r ^= r << 13; r ^= r >> 17; r ^= r << 5; botRs = r; return (r >> 8) * (1.f / 16777216.f); }
static int adj_same(int i, int col) { u8 nb[6]; int k = nbrs(i, nb), n = 0; while (k--) if (BASE(SV.grid[nb[k]]) == col) n++; return n; }
static float bot_value(int kind, float ang, Trace *t) {
  trace(ang, t); if (t->land < 0) return -1e9f;
  Grid keep; memcpy(keep, SV.grid, sizeof keep); Res R; apply_shot(t->land, kind, t->hit, &R);
  float v;
  if (R.success) v = R.popped * 10.f + R.dropped * 30.f + R.babies * 400.f + 20;
  else v = adj_same(t->land, kind) * 6.f - (SV.drop + t->land / COLS) * 2.f;
  if (lowRow() >= DEADROW) v -= 5000;
  memcpy(SV.grid, keep, sizeof keep); return v;
}
int tpt_bot(void) {
  if (scene != SC_PLAY || flying || endT >= 0 || yoff < 0) return 0;
  float best = -1e9f, ba = 90; int bswap = 0; Trace t;
  for (int s = 0; s < 2; s++) { int kind = s ? SV.nxt : SV.cur; if (s && kind == SV.cur) continue;
    for (float a = 10; a <= 170; a += 1) { float v = bot_value(kind, a, &t) + rnd() * 0.5f; if (v > best) { best = v; ba = a; bswap = s; } } }
  if (bswap) { u8 x = SV.cur; SV.cur = SV.nxt; SV.nxt = x; }
  SV.aim = clampf(ba + (rnd() * 2 - 1) * botNoise, 10, 170); Z->guideValid = 0;
  fire(); return 1;
}
#endif

/* B6: all changing state lives in the app work memory, which starts zeroed. */
unsigned b6_bind(unsigned char *memory) { Z = (State *)memory; return sizeof *Z; }
static void b6_data(const unsigned char *data) { D = data; }
