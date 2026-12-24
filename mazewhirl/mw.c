/* Mazewhirl engine. See mw.h. Plain C99, single file, no libc, no heap.
 * A round maze with a marble in the middle. Spin the wheel to turn the whole maze; gravity always pulls the marble
 * down the screen, so it rolls along the passages. Roll it out through the gold gap in the rim before time runs out. */
#include "mw.h"

/* ================= palette ================= */
/* entries 0..15 are the only ones the still backdrop uses (it is cached at 4 bits per pixel) */
static const uint32_t PAL[32] = {
  0x0b1210, 0x122019, 0x1a2e24, 0x244034, 0x34584a, 0x5a8a74, 0xa8d8c0, 0xf4fff8,
  0x1c1a10, 0x2c2a1a, 0x0e1813, 0x16241c, 0x20342a, 0x2a4436, 0xffd84a, 0x08100c,
  0x7ae0b0, 0x3aa07a, 0xc8ffe8, 0xffb84a, 0xb87a1a, 0xffe8a8, 0xff5a5a, 0x9a2a3a,
  0x5ab8ff, 0x2a6ab0, 0xc0e4ff, 0xe86ad8, 0x8a3a8a, 0xffffff, 0x8a9a92, 0xd4e0da };
enum { INK, GR1, GR2, GR3, GR4, GR5, GRL, WHITE, BRN1, BRN2, FL1, FL2, FL3, FL4, GOLD, BAR,
  WALL, WALLD, WALLL, AMB, AMBD, AMBL, RED, REDD, BLU, BLUD, BLUL, PINK, PINKD, PURE, STEEL, STEELL };
#define UI_BOX GR1
#define UI_EDGE GR5
#define UI_EDGE2 GR2
#define UI_SEL GR3
#define UI_SELE GRL
#define UI_TXT GR5
#define UI_HI WHITE
#define UI_TITLE GOLD
#define UI_ACC WALL
typedef struct { uint32_t magic; uint16_t ver; uint8_t mute, tips; uint32_t best, bestLvl, runs, playSec, total, pad; } Save;
static Save SV; static int dirty = 0;
#define MAGIC 0x4d5a5752u  /* "MZWR" */
#define VER 1
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER, SC_HELP };
/* ---- shared engine part (math, drawing, text, sound, menus); the game's own part follows below ---- */
#ifdef MW_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
#if defined(MW_FREESTANDING)
void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#endif
typedef uint8_t u8; typedef int8_t i8; typedef int16_t i16; typedef uint16_t u16; typedef int32_t i32; typedef uint32_t u32;
#define W_ MW_W
#define H_ MW_H

/* ================= math ================= */
#define PI 3.14159265f
#define TAU 6.2831853f
#define D2R 0.017453293f
static float fabs_(float x) { return x < 0 ? -x : x; }
static float floor_(float x) { return __builtin_floorf(x); }
static float sqrt_(float x) { return x > 0 ? __builtin_sqrtf(x) : 0; }
static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static int mini(int a, int b) { return a < b ? a : b; }
static int maxi(int a, int b) { return a > b ? a : b; }
static float signf(float x) { return x > 0 ? 1.f : x < 0 ? -1.f : 0.f; }
static float wrap(float a) { return a - TAU * floor_((a + PI) / TAU); }   /* to -PI..PI */
static float norm_a(float a) { a = wrap(a); return a < 0 ? a + TAU : a; } /* to 0..TAU */
static float angdiff(float a, float b) { return wrap(a - b); }
static float sin_(float x) {
  x = wrap(x);
  if (x > PI * 0.5f) x = PI - x; else if (x < -PI * 0.5f) x = -PI - x;
  float x2 = x * x;
  return x * (1.f - x2 * (1.f / 6 - x2 * (1.f / 120 - x2 * (1.f / 5040 - x2 / 362880.f))));
}
static float cos_(float x) { return sin_(x + PI * 0.5f); }
static float atan_(float z) { float z2 = z * z; return z * (0.9998660f + z2 * (-0.3302995f + z2 * (0.1801410f + z2 * (-0.0851330f + z2 * 0.0208351f)))); }
static float atan2_(float y, float x) {
  if (x == 0 && y == 0) return 0;
  if (fabs_(y) <= fabs_(x)) { float a = atan_(y / x); if (x < 0) a += (y >= 0 ? PI : -PI); return a; }
  return (y > 0 ? PI * 0.5f : -PI * 0.5f) - atan_(x / y);
}
static float hyp(float x, float y) { return sqrt_(x * x + y * y); }
static u32 rs = 1;   /* test noise only */
static float rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs >> 8) * (1.f / 16777216.f); }
static float hash2(i32 i, i32 j) { u32 h = (u32)i * 374761393u + (u32)j * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return (h >> 8) * (1.f / 16777216.f); }
static u32 grs = 1;  /* the game's own random numbers */
static u32 grng(void) { u32 x = grs ? grs : 1; x ^= x << 13; x ^= x >> 17; x ^= x << 5; grs = x; return x; }
static float gr01(void) { return (grng() >> 8) * (1.f / 16777216.f); }
static int grand(int n) { return n > 0 ? (int)((grng() >> 8) % (u32)n) : 0; }

/* ================= strings ================= */
static char *scat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; return d; }
static void sputi(char *d, i32 v, int commas) {
  char t[16]; int n = 0, neg = v < 0; u32 u = neg ? (u32)(-v) : (u32)v;
  do { if (commas && n && (n % 4 == 3)) t[n++] = ','; t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
  while (*d) d++; if (neg) *d++ = '-'; while (n) *d++ = t[--n]; *d = 0;
}
static void sputu(char *d, u32 u) { char t[16]; int n = 0; do { if (n && (n % 4 == 3)) t[n++] = ','; t[n++] = (char)('0' + u % 10); u /= 10; } while (u); while (*d) d++; while (n) *d++ = t[--n]; *d = 0; }
static void sdur(char *b, float sec) { u32 t = (u32)(sec * 10); sputu(b, t / 10); scat(b, "."); sputi(b, (i32)(t % 10), 0); scat(b, "S"); }

/* ================= framebuffer and drawing ================= */
static u16 PAL565[32];
static u8 (*fb__p)[W_ * H_];
#define fb (*fb__p)

static const u8 BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
static void pset(int x, int y, int c) { if ((unsigned)x < (unsigned)W_ && (unsigned)y < (unsigned)H_) fb[y * W_ + x] = (u8)c; }
static void hline(int x0, int x1, int y, int c) {
  if ((unsigned)y >= (unsigned)H_) return; if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
  x0 = maxi(0, x0); x1 = mini(W_ - 1, x1); u8 *p = fb + y * W_; for (int x = x0; x <= x1; x++) p[x] = (u8)c;
}
static void vline(int x, int y0, int y1, int c) { if (y0 > y1) { int t = y0; y0 = y1; y1 = t; } for (int y = y0; y <= y1; y++) pset(x, y, c); }
static void rectf(int x, int y, int w, int h, int c) { for (int j = 0; j < h; j++) hline(x, x + w - 1, y + j, c); }
static void recto(int x, int y, int w, int h, int c) { hline(x, x + w - 1, y, c); hline(x, x + w - 1, y + h - 1, c); for (int j = 0; j < h; j++) { pset(x, y + j, c); pset(x + w - 1, y + j, c); } }
static void line(int x0, int y0, int x1, int y1, int c) {
  int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1, dy = -(y1 > y0 ? y1 - y0 : y0 - y1), sy = y0 < y1 ? 1 : -1, e = dx + dy, n = 0;
  for (;;) { pset(x0, y0, c); if ((x0 == x1 && y0 == y1) || ++n > 2000) break; int e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } }
}
static void ellf(int cx, int cy, int rx, int ry, int c) {
  if (rx < 0 || ry < 0) return; if (rx == 0 && ry == 0) { pset(cx, cy, c); return; }
  if (ry > 400 || rx > 600) return;
  for (int y = -ry; y <= ry; y++) { float t = ry ? (float)y / ((float)ry + 0.5f) : 0; float w = (rx + 0.5f) * sqrt_(1 - t * t); hline(cx - (int)w, cx + (int)w, cy + y, c); }
}
static void circf(int cx, int cy, int r, int c) { ellf(cx, cy, r, r, c); }
static void circo(int cx, int cy, int r, int c) {
  int n = 8 + r * 7; if (n > 900) n = 900;
  for (int i = 0; i < n; i++) { float a = TAU * i / n; pset(cx + (int)(cos_(a) * r + (cos_(a) > 0 ? 0.5f : -0.5f)), cy + (int)(sin_(a) * r + (sin_(a) > 0 ? 0.5f : -0.5f)), c); }
}
/* a thick line with round ends (a capsule), radius rr */
static void thick(float x0, float y0, float x1, float y1, float rr, int c) {
  int minx = (int)(minf(x0, x1) - rr - 1), maxx = (int)(maxf(x0, x1) + rr + 1), miny = (int)(minf(y0, y1) - rr - 1), maxy = (int)(maxf(y0, y1) + rr + 1);
  float dx = x1 - x0, dy = y1 - y0, L2 = dx * dx + dy * dy, r2 = rr * rr;
  for (int y = maxi(0, miny); y <= mini(H_ - 1, maxy); y++) for (int x = maxi(0, minx); x <= mini(W_ - 1, maxx); x++) {
    float px = x - x0, py = y - y0, t = L2 > 0 ? clampf((px * dx + py * dy) / L2, 0, 1) : 0, ex = px - t * dx, ey = py - t * dy;
    if (ex * ex + ey * ey <= r2) fb[y * W_ + x] = (u8)c;
  }
}
/* filled ring band between r0 and r1; colfn(angle) gives the colour there, or -1 for nothing.
 * Angle 0 = right, growing clockwise (screen y down). */
typedef int (*AngleCol)(float a, void *u);
static void ring_band(int cx, int cy, float r0, float r1, AngleCol colfn, void *u) {
  if (r1 < 0.5f) return; if (r0 < 0) r0 = 0;
  int R = (int)(r1 + 1.5f);
  float r0s = r0 * r0, r1s = r1 * r1;
  for (int dy = -R; dy <= R; dy++) {
    int y = cy + dy; if ((unsigned)y >= (unsigned)H_) continue;
    float yy = (float)dy * dy; if (yy > r1s) continue;
    float xo = sqrt_(r1s - yy), xi = yy < r0s ? sqrt_(r0s - yy) : -1;
    int a0 = (int)(xo + 0.5f), b0 = xi < 0 ? -1 : (int)(xi + 0.5f);
    for (int side = 0; side < 2; side++) {
      int from = side ? b0 + 1 : -a0, to = side ? a0 : -(b0 + 1);
      if (b0 < 0) { if (side) continue; from = -a0; to = a0; }
      for (int dx = from; dx <= to; dx++) {
        int x = cx + dx; if ((unsigned)x >= (unsigned)W_) continue;
        int c = colfn(atan2_((float)dy, (float)dx), u);
        if (c >= 0) fb[y * W_ + x] = (u8)c;
      }
    }
  }
}

/* ================= text: 3x5 glyphs smoothed up to 6x10 (Scale2x), 8x12 cell; sc multiplies ================= */
static const char *FONT = " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_";
static const char *GLY[] = {
  "000000000000000", "010010010000010", "101101000000000", "101111101111101", "011110010011110", "101001010100101", "010101010101011", "010010000000000",
  "001010010010001", "100010010010100", "000101010101000", "000010111010000", "000000000010100", "000000111000000", "000000000000010", "001001010100100",
  "111101101101111", "010110010010111", "111001111100111", "111001011001111", "101101111001001", "111100111001111", "111100111101111", "111001010010010",
  "111101111101111", "111101111001111", "000010000010000", "000010000010100", "001010100010001", "000111000111000", "100010001010100", "111001011000010",
  "010101111100011", "010101111101101", "110101110101110", "011100100100011", "110101101101110", "111100110100111", "111100110100100", "011100101101011",
  "101101111101101", "111010010010111", "001001001101010", "101101110101101", "100100100100111", "101111111101101", "110101101101101", "010101101101010",
  "110101110100100", "010101101110011", "110101110101101", "011100010001110", "111010010010010", "101101101101111", "101101101101010", "101101111111101",
  "101101010101101", "101101010010010", "111001010100111", "110100100100110", "100100010001001", "011001001001011", "010111101000000", "000000000000111" };
static int glyph(char ch) { if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32); for (int i = 0; FONT[i]; i++) if (FONT[i] == ch) return i; return 0; }
static u8 (*MED__p)[64][10];
#define MED (*MED__p)
 static int medReady = 0;
static void build_med(void) {
  for (int gi = 0; gi < 64; gi++) {
    const char *g = GLY[gi];
    for (int r = 0; r < 5; r++) for (int c = 0; c < 3; c++) {
      #define GP(rr, cc) (((rr) < 0 || (rr) > 4 || (cc) < 0 || (cc) > 2) ? 0 : g[(rr) * 3 + (cc)] == '1')
      int E = GP(r, c), B = GP(r - 1, c), H = GP(r + 1, c), D = GP(r, c - 1), F = GP(r, c + 1);
      int e0 = (D == B && B != F && D != H) ? D : E, e1 = (B == F && B != D && F != H) ? F : E;
      int e2 = (D == H && D != B && H != F) ? D : E, e3 = (H == F && D != H && B != F) ? F : E;
      #undef GP
      if (e0) MED[gi][r * 2] |= (u8)(1 << (c * 2)); if (e1) MED[gi][r * 2] |= (u8)(1 << (c * 2 + 1));
      if (e2) MED[gi][r * 2 + 1] |= (u8)(1 << (c * 2)); if (e3) MED[gi][r * 2 + 1] |= (u8)(1 << (c * 2 + 1));
    }
  }
  medReady = 1;
}
#define CW 8
#define LH 12
static int text(int x, int y, const char *s, int c, int sc) {
  if (!medReady) build_med();
  int x0 = x;
  for (; *s; s++) {
    if (*s == '\n') { y += LH * sc; x = x0; continue; }
    if (x > -CW * sc && x < W_) { const u8 *g = MED[glyph(*s)];
      for (int r = 0; r < 10; r++) { u8 m = g[r]; if (!m) continue; for (int k = 0; k < 6; k++) if (m & (1 << k)) { if (sc == 1) pset(x + k, y + r, c); else rectf(x + k * sc, y + r * sc, sc, sc, c); } } }
    x += CW * sc;
  }
  return x;
}
static int tw(const char *s, int sc) { int n = 0, m = 0; for (; *s; s++) { if (*s == '\n') { if (n > m) m = n; n = 0; } else n++; } if (n > m) m = n; return m * CW * sc - 2 * sc; }
static void texts(int x, int y, const char *s, int c, int sc) { text(x + sc, y + sc, s, 0, sc); text(x, y, s, c, sc); }
static void textc(int cx, int y, const char *s, int c, int sc, int shadow) { int x = cx - tw(s, sc) / 2; if (shadow) texts(x, y, s, c, sc); else text(x, y, s, c, sc); }
static void textr(int rx, int y, const char *s, int c, int sc) { text(rx - tw(s, sc), y, s, c, sc); }
static int wrapt(const char *s, int maxc, char out[][44], int maxl) {
  int n = 0; while (*s == ' ') s++;
  while (*s && n < maxl) {
    int len = 0; while (s[len]) len++;
    int cut = len <= maxc ? len : maxc; if (cut > 43) cut = 43;
    if (len > cut) { int b = cut; while (b > 0 && s[b] != ' ') b--; if (b > 0) cut = b; }
    for (int i = 0; i < cut; i++) out[n][i] = s[i]; out[n][cut] = 0; n++;
    s += cut; while (*s == ' ') s++;
  }
  return n;
}
static int textw(int x, int y, const char *s, int c, int maxc) { char L[8][44]; int n = wrapt(s, maxc, L, 8); for (int i = 0; i < n; i++) text(x, y + i * LH, L[i], c, 1); return y + n * LH; }

/* ================= still backdrop cache: 4 bits per pixel, palette entries 0..15 only ================= */
static u8 (*bgc__p)[W_ * H_ / 2];
#define bgc (*bgc__p)

static void bg_store(void) { for (int i = 0; i < W_ * H_; i += 2) bgc[i >> 1] = (u8)((fb[i] & 15) | ((fb[i + 1] & 15) << 4)); }
static void bg_restore(void) {
  u32 *d = (u32 *)fb; const u8 *s = bgc;
  for (int i = 0; i < W_ * H_ / 4; i++, s += 2) d[i] = (u32)(s[0] & 15) | ((u32)(s[0] >> 4) << 8) | ((u32)(s[1] & 15) << 16) | ((u32)(s[1] >> 4) << 24);
}

/* ================= sound queue ================= */
/* 1 click, 2 tick, 4 start, 5 chime, 6 bounce, 7 crash, 9 level up, 10 thud, 11 game over, 12 new best / cleared, 13 sparkle */
static int sndq[16], sndh = 0, sndt = 0, muted = 0;
static void snd(int s) { int n = (sndt + 1) & 15; if (n == sndh) return; sndq[sndt] = s; sndt = n; }

/* ================= little effects ================= */
#define MAXFX 64
typedef struct { float x, y, vx, vy, t, life; u8 c, on; } Fx;
typedef struct { float x, y, t; char s[12]; u8 c, on; } Pop;
static Fx (*FX__p)[MAXFX];
#define FX (*FX__p)
 static Pop POPS[6];
static void popup(float x, float y, const char *s, int c) {
  for (int i = 0; i < 6; i++) if (!POPS[i].on) { Pop *p = &POPS[i]; p->on = 1; p->x = x; p->y = y; p->t = 0; p->c = (u8)c; p->s[0] = 0; scat(p->s, s); return; }
}
static void burst(float x, float y, int n, int c1, int c2, float spd) {
  for (int k = 0; k < n; k++) for (int i = 0; i < MAXFX; i++) if (!FX[i].on) {
    Fx *f = &FX[i]; float a = gr01() * TAU, s = spd * (0.4f + 0.6f * gr01());
    f->on = 1; f->x = x; f->y = y; f->vx = cos_(a) * s; f->vy = sin_(a) * s; f->t = 0; f->life = 0.25f + 0.25f * gr01(); f->c = (u8)(k & 1 ? c2 : c1); break;
  }
}
static void fx_update(float dt, float grav) {
  for (int i = 0; i < MAXFX; i++) if (FX[i].on) { Fx *f = &FX[i]; f->t += dt; f->vy += grav * dt; f->x += f->vx * dt; f->y += f->vy * dt; if (f->t > f->life) f->on = 0; }
  for (int i = 0; i < 6; i++) if (POPS[i].on) { POPS[i].t += dt; POPS[i].y -= 20 * dt; if (POPS[i].t > 0.7f) POPS[i].on = 0; }
}
static void fx_draw(float oy) {
  for (int i = 0; i < MAXFX; i++) if (FX[i].on) { int x = (int)FX[i].x, y = (int)(FX[i].y - oy); rectf(x, y, 2, 2, FX[i].c); }
  for (int i = 0; i < 6; i++) if (POPS[i].on) textc((int)POPS[i].x, (int)(POPS[i].y - oy) - 5, POPS[i].s, POPS[i].c, 1, 1);
}
static void fx_clear(void) { memset(FX, 0, sizeof FX); memset(POPS, 0, sizeof POPS); }

/* ================= panels and menus ================= */
static void panel(int x, int y, int w, int h) { rectf(x + 3, y + 3, w, h, 0); rectf(x, y, w, h, UI_BOX); recto(x, y, w, h, UI_EDGE); recto(x + 1, y + 1, w - 2, h - 2, UI_EDGE2); }
static void menu(int x, int y, int w, const char *const *items, int n, int cur) {
  for (int i = 0; i < n; i++) {
    int yy = y + i * 16;
    if (i == cur) { rectf(x + 4, yy - 3, w - 8, 16, UI_SEL); recto(x + 4, yy - 3, w - 8, 16, UI_SELE); }
    textc(x + w / 2, yy, items[i], i == cur ? UI_HI : UI_TXT, 1, i == cur);
  }
}

/* scene state shared with the game's own part */
static int scene, sel, menuAcc, helpPage, newBest, newLvl;
static float T, overT;

/* ================= the game ================= */
#define GAME_NAME "MAZEWHIRL"
#define GAME_TAG "TURN THE MAZE, ROLL THE MARBLE OUT"
#define OVER_HEAD "OUT OF TIME"
#define LVL_WORD "MOST MAZES"
static const char *const HELP[][4] = {
  { "HOW TO PLAY", "SPIN THE WHEEL TO TURN THE WHOLE MAZE. THE MARBLE ALWAYS ROLLS DOWN THE SCREEN.",
    "ROLL IT FROM THE MIDDLE OUT THROUGH THE GOLD GAP IN THE RIM.", "EACH MAZE YOU ESCAPE ADDS TIME. WHEN THE CLOCK RUNS OUT THE RUN IS OVER. << PAUSES." },
  { "GEMS", "BLUE GEMS HIDE IN DEAD ENDS. EACH ONE IS 25 POINTS AND 3 MORE SECONDS.",
    "A QUICK ESCAPE LEAVES MORE TIME FOR THE NEXT MAZE.", "THE MAZES GET BIGGER: THREE RINGS AT FIRST, UP TO SIX." } };
#define NHELP 2

#define CX 160
#define CY 133
#define R0 15.f             /* the middle room */
#define CELL 15.f
#define MAXR 6
#define WT 1.4f             /* wall half thickness */
#define BR 3.5f
#define GRAV 430.f
#define VMAX 230.f
#define TICK_ANG (TAU / MW_WHEEL_TICKS)
#define MAXCAP 900
#define MAXCELL 160
#define NGEM 3
static const u8 NSEC[MAXR] = { 8, 16, 16, 32, 32, 32 };
typedef struct { float ax, ay, bx, by; u8 kind; } Cap;   /* kind 0 wall, 1 rim */
static Cap (*CP__p)[MAXCAP];
#define CP (*CP__p)
 static int nCap;
static int nR, cellBase[MAXR + 1];
static u8 openOut[MAXCELL];   /* passage from this cell outward (through its outer wall piece... one per outer cell: stored on the outer cell as 'openIn') */
static u8 openIn[MAXCELL], openCw[MAXCELL];   /* openIn: wall toward the inner ring is open; openCw: radial wall on the clockwise side is open */
static int startSec, exitSec, gemCell[NGEM]; static u8 gemOn[NGEM];
static float mrot, bx, by, bvx, bvy, timeLeft, rt, escT, bannerT, tipT, mazeT, lowWarn;
static int level, mazes, gems;
static u32 score;
static char bannerBuf[24];
static const char *tipText;
static int stTipNudge = 0; static float stMazeTimeSum = 0; static int stMazes = 0, stEscapedThroughWall = 0, stStuck = 0, stTimeOuts = 0; static float stMaxSpeed = 0, stMaxPen = 0;

static float rin(int k) { return R0 + k * CELL; }
static int cid(int k, int s) { return cellBase[k] + ((s % NSEC[k]) + NSEC[k]) % NSEC[k]; }
static void add_cap(float ax, float ay, float bx_, float by_, int kind) { if (nCap < MAXCAP) { Cap *c = &CP[nCap++]; c->ax = ax; c->ay = ay; c->bx = bx_; c->by = by_; c->kind = (u8)kind; } }
static void add_arc(float r, float a0, float a1, int kind) {
  int n = (int)((a1 - a0) * r / 6) + 1;
  for (int i = 0; i < n; i++) { float u = a0 + (a1 - a0) * i / n, v = a0 + (a1 - a0) * (i + 1) / n; add_cap(cos_(u) * r, sin_(u) * r, cos_(v) * r, sin_(v) * r, kind); }
}
/* builds a perfect maze on the round grid with a depth-first walk, then the wall pieces */
static void build_maze(void) {
  nR = mini(MAXR, 2 + level);
  cellBase[0] = 0; for (int k = 0; k < nR; k++) cellBase[k + 1] = cellBase[k] + NSEC[k];
  int nc = cellBase[nR];
  memset(openIn, 0, sizeof openIn); memset(openCw, 0, sizeof openCw); memset(openOut, 0, sizeof openOut);
  static u8 seen[MAXCELL]; static i16 stack[MAXCELL], depth[MAXCELL]; memset(seen, 0, sizeof seen);
  startSec = grand(NSEC[0]);
  int sp = 0; stack[sp++] = (i16)cid(0, startSec); seen[cid(0, startSec)] = 1; depth[cid(0, startSec)] = 0;
  int far = cid(0, startSec), farD = -1;
  while (sp > 0) {
    int c = stack[sp - 1], k = 0; while (c >= cellBase[k + 1]) k++; int s = c - cellBase[k];
    int nb[8], how[8], n = 0;   /* how: 0 cw, 1 ccw, 2 in, 3.. out to sector */
    if (!seen[cid(k, s + 1)]) { nb[n] = cid(k, s + 1); how[n++] = 0; }
    if (!seen[cid(k, s - 1)]) { nb[n] = cid(k, s - 1); how[n++] = 1; }
    if (k > 0) { int is = s * NSEC[k - 1] / NSEC[k]; if (!seen[cid(k - 1, is)]) { nb[n] = cid(k - 1, is); how[n++] = 2; } }
    if (k + 1 < nR) { int m = NSEC[k + 1] / NSEC[k]; for (int j = 0; j < m; j++) { int os = s * m + j; if (!seen[cid(k + 1, os)]) { nb[n] = cid(k + 1, os); how[n++] = 3 + j; } } }
    if (!n) { sp--; continue; }
    int pick = grand(n), t = nb[pick];
    switch (how[pick]) {
      case 0: openCw[c] = 1; break;
      case 1: openCw[cid(k, s - 1)] = 1; break;
      case 2: openIn[c] = 1; break;
      default: openIn[t] = 1; break;
    }
    seen[t] = 1; depth[t] = (i16)(depth[c] + 1); stack[sp++] = (i16)t;
    if (t >= cellBase[nR - 1] && depth[t] > farD) { farD = depth[t]; far = t; }
  }
  exitSec = far - cellBase[nR - 1];
  /* gems in dead ends (cells with a single way in), away from the start and exit */
  for (int g = 0; g < NGEM; g++) { gemOn[g] = 1; gemCell[g] = -1;
    for (int tries = 0; tries < 200; tries++) { int c = grand(nc), k = 0; while (c >= cellBase[k + 1]) k++; int s = c - cellBase[k];
      int ways = openCw[c] + openCw[cid(k, s - 1)] + openIn[c];
      if (k + 1 < nR) { int m = NSEC[k + 1] / NSEC[k]; for (int j = 0; j < m; j++) ways += openIn[cid(k + 1, s * m + j)]; }
      int dup = 0; for (int q = 0; q < g; q++) if (gemCell[q] == c) dup = 1;
      if (ways == 1 && c != far && c != cid(0, startSec) && !dup) { gemCell[g] = c; break; } }
    if (gemCell[g] < 0) gemOn[g] = 0; }
  (void)nc;
  /* walls */
  nCap = 0;
  for (int k = 0; k <= nR; k++) {   /* circular walls at the inner edge of ring k (k = nR: the rim) */
    float r = rin(k);
    if (k == 0) { float w = TAU / NSEC[0]; for (int s = 0; s < NSEC[0]; s++) if (s != startSec) add_arc(r, s * w, (s + 1) * w, 0); continue; }
    if (k == nR) { float w = TAU / NSEC[nR - 1]; for (int s = 0; s < NSEC[nR - 1]; s++) if (s != exitSec) add_arc(r, s * w, (s + 1) * w, 1); continue; }
    float w = TAU / NSEC[k]; for (int s = 0; s < NSEC[k]; s++) if (!openIn[cid(k, s)]) add_arc(r, s * w, (s + 1) * w, 0);
  }
  for (int k = 0; k < nR; k++) { float w = TAU / NSEC[k];
    for (int s = 0; s < NSEC[k]; s++) if (!openCw[cid(k, s)]) { float a = (s + 1) * w; add_cap(cos_(a) * rin(k), sin_(a) * rin(k), cos_(a) * rin(k + 1), sin_(a) * rin(k + 1), 0); } }
}
static void set_banner(const char *s) { bannerBuf[0] = 0; scat(bannerBuf, s); bannerT = 1.4f; }
static void start_maze(void) { build_maze(); bx = by = 0; bvx = bvy = 0; escT = -1; mazeT = 0; char b[16]; b[0] = 0; scat(b, "MAZE "); sputi(b, level, 0); set_banner(b); }
static void game_boot(void) { level = 3; build_maze(); level = 1; }
static void game_reset(void) {
  level = 1; mazes = gems = 0; score = 0; timeLeft = 45; rt = 0; tipT = 0; tipText = 0; lowWarn = 0; start_maze();
  if (!(SV.tips & 1)) { tipText = "SPIN THE WHEEL TO TURN THE MAZE"; tipT = 5; SV.tips |= 1; dirty = 1; }
}
static u32 run_score(void) { return score; }
static int run_level(void) { return mazes; }
static void over_lines(char *a, char *b) { scat(a, "MAZES "); sputi(a, mazes, 0); scat(a, "  GEMS "); sputi(a, gems, 0); scat(b, "PLAYED "); sdur(b, rt); }
static int game_music_play(void) { return 2 + mini(3, (level - 1) / 2); }
/* the marble's cell: -1 the middle room */
static int ball_cell(float x, float y) {
  float r = hyp(x, y); if (r < R0) return -1; int k = (int)((r - R0) / CELL); if (k >= nR) return -2;
  int s = (int)(norm_a(atan2_(y, x)) / (TAU / NSEC[k])); if (s >= NSEC[k]) s = NSEC[k] - 1; return cid(k, s);
}
static void collide(void) {
  for (int pass = 0; pass < 2; pass++)
  for (int i = 0; i < nCap; i++) {
    Cap *c = &CP[i];
    float minx = minf(c->ax, c->bx) - BR - WT, maxx = maxf(c->ax, c->bx) + BR + WT, miny = minf(c->ay, c->by) - BR - WT, maxy = maxf(c->ay, c->by) + BR + WT;
    if (bx < minx || bx > maxx || by < miny || by > maxy) continue;
    float dx = c->bx - c->ax, dy = c->by - c->ay, L2 = dx * dx + dy * dy, t = L2 > 0 ? clampf(((bx - c->ax) * dx + (by - c->ay) * dy) / L2, 0, 1) : 0;
    float ex = bx - (c->ax + t * dx), ey = by - (c->ay + t * dy), d = hyp(ex, ey), need = BR + WT;
    if (d >= need) continue;
    if (need - d > stMaxPen) stMaxPen = need - d;
    float nx, ny; if (d > 0.0001f) { nx = ex / d; ny = ey / d; } else { nx = -dy; ny = dx; float l = hyp(nx, ny); nx /= l; ny /= l; }
    bx += nx * (need - d); by += ny * (need - d);
    float vn = bvx * nx + bvy * ny;
    /* resting on the very tip of a wall: roll it off to one side instead of balancing there */
    if ((t <= 0.f || t >= 1.f) && hyp(bvx, bvy) < 6) { float sgn = (i & 1) ? 1.f : -1.f; bvx += -ny * 10 * sgn; bvy += nx * 10 * sgn; stTipNudge++; }
    if (vn < 0) { float bounce = vn < -60 ? 0.3f : 0; bvx -= (1 + bounce) * vn * nx; bvy -= (1 + bounce) * vn * ny; if (vn < -90) snd(10); }
  }
}
static int play_step(u32 pr, u32 held, int wh, float dt) {
  (void)pr; (void)held;
  mrot += wh * TICK_ANG; if (mrot > 60 || mrot < -60) mrot = wrap(mrot);
  fx_update(dt, 0);
  if (bannerT > 0) bannerT -= dt;
  if (tipT > 0) tipT -= dt;
  if (escT >= 0) { escT -= dt; float k = 1 - dt * 2; bvx *= k; bvy *= k; bx += bvx * dt; by += bvy * dt; if (escT < 0) { level++; start_maze(); } return 0; }
  rt += dt; mazeT += dt; timeLeft -= dt;
  if (timeLeft < 10 && (int)timeLeft != (int)(timeLeft + dt)) snd(2);
  if (timeLeft <= 0) { timeLeft = 0; stTimeOuts++; return 1; }
  /* gravity points down the screen; in the maze's own frame that is turned back by the maze's angle */
  float gx = sin_(mrot) * GRAV, gy = cos_(mrot) * GRAV;
  int n = (int)(dt * 300) + 1; float h = dt / n;
  for (int i = 0; i < n; i++) {
    bvx += gx * h; bvy += gy * h;
    float sp = hyp(bvx, bvy); if (sp > VMAX) { bvx *= VMAX / sp; bvy *= VMAX / sp; } if (sp > stMaxSpeed) stMaxSpeed = sp;
    float damp = 1 - 0.25f * h; bvx *= damp; bvy *= damp;
    bx += bvx * h; by += bvy * h;
    collide();
  }
  /* gems */
  int c = ball_cell(bx, by);
  for (int g = 0; g < NGEM; g++) if (gemOn[g] && c == gemCell[g]) { gemOn[g] = 0; gems++; score += 25; timeLeft += 3; SV.total++; dirty = 1; snd(13); popup(CX + 0, CY - 10, "+3 S", AMBL);
    float sx = cos_(mrot) * bx - sin_(mrot) * by, sy = sin_(mrot) * bx + cos_(mrot) * by; burst(CX + sx, CY + sy, 8, BLU, BLUL, 50); }
  /* out through the rim */
  float r = hyp(bx, by);
  if (r > rin(nR) + BR + 2) {
    int s = (int)(norm_a(atan2_(by, bx)) / (TAU / NSEC[nR - 1])); if (s >= NSEC[nR - 1]) s = NSEC[nR - 1] - 1;
    if (s != exitSec && (s + 1) % NSEC[nR - 1] != exitSec && (s + NSEC[nR - 1] - 1) % NSEC[nR - 1] != exitSec) stEscapedThroughWall++;
    mazes++; u32 bonus = 100 + (u32)maxf(0, 40 - mazeT) * 5; score += bonus; float add = maxf(12, 10 + 3.f * nR - level / 3); timeLeft += add;
    escT = 1.0f; snd(12); set_banner("OUT!"); stMazes++; stMazeTimeSum += mazeT;
    char b[16]; b[0] = 0; scat(b, "+"); sputi(b, (i32)add, 0); scat(b, " S"); popup(CX, CY - 30, b, GOLD);
    if ((u32)mazes > SV.bestLvl) dirty = 1;
  }
  return 0;
}

/* ================= drawing ================= */
static void draw_backdrop(void) {
  for (int y = 0; y < H_; y++) for (int x = 0; x < W_; x++) {
    float d = hyp((float)(x - CX), (float)(y - CY)); int b = BAYER[(y & 3) * 4 + (x & 3)], c;
    if (d < rin(MAXR) + 4) c = b < 3 ? FL2 : FL1;
    else { c = (d < rin(MAXR) + 7) ? GR2 : INK; if (c == INK && hash2(x, y) < 0.006f) c = GR3; }
    fb[y * W_ + x] = (u8)c;
  }
  rectf(0, 0, W_, 25, BAR); hline(0, W_ - 1, 24, GR2);
}
static int bgReady = 0;
static void ensure_bg(void) { if (!bgReady) { draw_backdrop(); bg_store(); bgReady = 1; } bg_restore(); }
static void to_screen(float x, float y, float *sx, float *sy) { float c = cos_(mrot), s = sin_(mrot); *sx = CX + c * x - s * y; *sy = CY + s * x + c * y; }
static void wline(float x0, float y0, float x1, float y1, int col, int col2) {
  int a = (int)(x0 + 0.5f), b = (int)(y0 + 0.5f), c = (int)(x1 + 0.5f), d = (int)(y1 + 0.5f);
  line(a, b, c, d, col); line(a + 1, b, c + 1, d, col); line(a, b + 1, c, d + 1, col2);
}
static void draw_maze(void) {
  float c = cos_(mrot), s = sin_(mrot);
  for (int i = 0; i < nCap; i++) { Cap *p = &CP[i];
    float x0 = CX + c * p->ax - s * p->ay, y0 = CY + s * p->ax + c * p->ay, x1 = CX + c * p->bx - s * p->by, y1 = CY + s * p->bx + c * p->by;
    wline(x0, y0, x1, y1, p->kind ? WALLL : WALL, p->kind ? WALL : WALLD); }
  /* the exit: gold posts either side of the gap */
  float w = TAU / NSEC[nR - 1], ro = rin(nR);
  for (int e = 0; e < 2; e++) { float a = (exitSec + e) * w, sx, sy; to_screen(cos_(a) * ro, sin_(a) * ro, &sx, &sy); circf((int)sx, (int)sy, 3, GOLD); pset((int)sx - 1, (int)sy - 1, AMBL); }
  { float a = (exitSec + 0.5f) * w, sx, sy; to_screen(cos_(a) * (ro + 9), sin_(a) * (ro + 9), &sx, &sy); if (((int)(T * 3)) & 1) { pset((int)sx, (int)sy, GOLD); pset((int)sx + 1, (int)sy, GOLD); } }
  /* gems */
  for (int g = 0; g < NGEM; g++) if (gemOn[g]) { int cc = gemCell[g], k = 0; while (cc >= cellBase[k + 1]) k++; int sc = cc - cellBase[k];
    float a = (sc + 0.5f) * TAU / NSEC[k], r = rin(k) + CELL * 0.5f, sx, sy; to_screen(cos_(a) * r, sin_(a) * r, &sx, &sy);
    int x = (int)sx, y = (int)sy; pset(x, y - 3, BLUL); hline(x - 1, x + 1, y - 2, BLU); hline(x - 2, x + 2, y - 1, BLU); hline(x - 2, x + 2, y, BLUD); hline(x - 1, x + 1, y + 1, BLUD); pset(x, y + 2, BLUD); pset(x - 1, y - 1, BLUL); }
}
static void draw_ball(void) {
  float sx, sy; to_screen(bx, by, &sx, &sy); int x = (int)(sx + 0.5f), y = (int)(sy + 0.5f);
  circf(x, y, 4, STEEL); circf(x, y, 3, STEELL); pset(x - 1, y - 2, PURE); pset(x - 2, y - 1, PURE); pset(x + 2, y + 2, STEEL);
}
static void draw_hud(void) {
  char b[24]; b[0] = 0; sputu(b, score); text(6, 2, b, WHITE, 2);
  b[0] = 0; scat(b, "MAZE "); sputi(b, level, 0); textc(176, 7, b, GRL, 1, 0);
  /* the clock, big */
  b[0] = 0; sputi(b, (i32)(timeLeft + 0.99f), 0); int col = timeLeft < 10 && ((int)(T * 4) & 1) ? RED : timeLeft < 10 ? AMB : WHITE;
  textr(314, 2, b, col, 2);
}
static void play_draw(void) {
  ensure_bg();
  draw_maze();
  draw_ball();
  fx_draw(0);
  draw_hud();
  if (bannerT > 0) textc(160, 34, bannerBuf, WHITE, 2, 1);
  if (tipT > 0 && tipText) { int w = tw(tipText, 1) + 12; rectf(160 - w / 2, 222, w, 16, INK); textc(160, 225, tipText, GOLD, 1, 0); }
}
static void title_art(float t) {
  ensure_bg();
  (void)t; mrot = 0.3f; draw_maze();   /* still, so the title costs almost nothing to send */
  rectf(0, 24, W_, 56, INK); hline(0, W_ - 1, 23, GR2); hline(0, W_ - 1, 80, GR2);
}

#ifdef MW_TEST
float mwt_time(void) { return rt; }
void mwt_level_set(int l) { level = l; start_maze(); }
/* autopilot: finds the way out on the cell grid and turns the maze so 'down' points at the next cell */
static int path_next(int from, float *tx, float *ty) {
  /* breadth-first search from the marble's cell to the exit cell; returns the cell after 'from' */
  static i16 prev[MAXCELL + 1], q[MAXCELL + 1]; int nc = cellBase[nR], exitC = cid(nR - 1, exitSec);
  for (int i = 0; i <= nc; i++) prev[i] = -2;
  int src = from < 0 ? nc : from; prev[src] = -1; int qh = 0, qt = 0; q[qt++] = (i16)src;
  while (qh < qt) {
    int c = q[qh++]; if (c == exitC) break;
    int nb[8], n = 0;
    if (c == nc) { nb[n++] = cid(0, startSec); }
    else { int k = 0; while (c >= cellBase[k + 1]) k++; int s = c - cellBase[k];
      if (openCw[c]) nb[n++] = cid(k, s + 1);
      if (openCw[cid(k, s - 1)]) nb[n++] = cid(k, s - 1);
      if (openIn[c]) nb[n++] = k > 0 ? cid(k - 1, s * NSEC[k - 1] / NSEC[k]) : nc;
      else if (k == 0 && s == startSec) nb[n++] = nc;
      if (k + 1 < nR) { int m = NSEC[k + 1] / NSEC[k]; for (int j = 0; j < m; j++) if (openIn[cid(k + 1, s * m + j)]) nb[n++] = cid(k + 1, s * m + j); } }
    for (int i = 0; i < n; i++) if (prev[nb[i]] == -2) { prev[nb[i]] = (i16)c; q[qt++] = (i16)nb[i]; }
  }
  int c = exitC; if (prev[c] == -2) return -3;
  if (c == src) { float a = (exitSec + 0.5f) * TAU / NSEC[nR - 1], r = rin(nR) + 12; *tx = cos_(a) * r; *ty = sin_(a) * r; return -2; }
  while (prev[c] != src && prev[c] >= 0) c = prev[c];
  if (c == nc) { *tx = 0; *ty = 0; return c; }
  int k = 0; while (c >= cellBase[k + 1]) k++; int s = c - cellBase[k];
  float a = (s + 0.5f) * TAU / NSEC[k], r = rin(k) + CELL * 0.5f; *tx = cos_(a) * r; *ty = sin_(a) * r; return c;
}
int mwt_bot(float skill, int *press) {
  *press = 0;
  if (escT >= 0) return 0;
  static float stillT = 0; static int lastCell = -9;
  int c = ball_cell(bx, by); float tx = 0, ty = 0;
  if (c != lastCell) { lastCell = c; stillT = 0; } else { stillT += 1.f / 30; if (stillT > 12) { stStuck++; stillT = 0; } }
  path_next(c, &tx, &ty);
  /* want gravity (maze frame angle PI/2 - mrot) to point from the marble to the target */
  float want = atan2_(ty - by, tx - bx), goalRot = PI * 0.5f - want;
  static float err = 0; static int cnt = 0; if (cnt++ % 20 == 0) err = (rnd() * 2 - 1) * (1 - skill) * 0.7f;
  float d = angdiff(goalRot + err, mrot); int t = (int)(d / TICK_ANG + (d > 0 ? 0.5f : -0.5f)), mx = 1 + (int)(skill * 2);
  if (t > mx) t = mx; if (t < -mx) t = -mx;
  return t;
}
void mwt_report(void) {
  printf("mazes escaped %d, average %.1f s per maze; out through a wall %d; 12 s stuck in one cell %d; fastest %.0f px/s; deepest overlap with a wall %.2f px\n",
    stMazes, stMazes ? stMazeTimeSum / stMazes : 0, stEscapedThroughWall, stStuck, stMaxSpeed, stMaxPen);
  printf("nudges off a wall tip %d\n", stTipNudge);
}
#endif

/* ================= shared screens: title, how to play, pause, game over ================= */
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; }
static void fix_save(void) { if (SV.mute > 1) SV.mute = 0; if (SV.best > 9999999u) SV.best = 0; if (SV.bestLvl > 9999u) SV.bestLvl = 0; }
static int nav_step(int wh) { menuAcc += wh; int n = menuAcc / 3; menuAcc -= n * 3; return n; }
static void begin_run(void) { fx_clear(); newBest = newLvl = 0; SV.runs++; dirty = 1; scene = SC_PLAY; menuAcc = 0; game_reset(); snd(4); }
static void finish_run(void) {
  scene = SC_OVER; sel = 0; overT = 0;
  u32 s = run_score(); if (s > SV.best) { SV.best = s; newBest = 1; }
  if ((u32)run_level() > SV.bestLvl) { SV.bestLvl = (u32)run_level(); newLvl = 1; }
  dirty = 1; snd(newBest ? 12 : 11);
}
static char mi[3][24];
static void draw_title(void) {
  title_art(T);
  textc(160, 30, GAME_NAME, UI_TITLE, 3, 1);
  textc(160, 66, GAME_TAG, UI_ACC, 1, 1);
  mi[0][0] = 0; scat(mi[0], "PLAY");
  mi[1][0] = 0; scat(mi[1], "HOW TO PLAY");
  mi[2][0] = 0; scat(mi[2], SV.mute ? "SOUND: OFF" : "SOUND: ON");
  const char *it[3] = { mi[0], mi[1], mi[2] };
  panel(84, 100, 152, 62);
  menu(84, 108, 152, it, 3, sel);
  char b[40]; b[0] = 0;
  if (SV.best) { scat(b, "BEST "); sputu(b, SV.best); textc(160, 182, b, UI_TITLE, 2, 1); b[0] = 0; scat(b, LVL_WORD); scat(b, " "); sputu(b, SV.bestLvl); textc(160, 208, b, UI_TXT, 1, 1); }
  else textc(160, 190, "SPIN TO PICK, PRESS TO GO", UI_TXT, 1, 1);
}
static void title_update(u32 pr, int wh) {
  int s = nav_step(wh); if (s) { sel = (sel + s % 3 + 3) % 3; snd(1); }
  if (pr & (MW_CENTER | MW_PLAY)) {
    switch (sel) {
      case 0: begin_run(); return;
      case 1: scene = SC_HELP; helpPage = 0; snd(1); break;
      case 2: SV.mute = !SV.mute; muted = SV.mute; dirty = 1; snd(1); break;
    }
  }
}
static void draw_help(void) {
  title_art(T);
  panel(12, 12, 296, 218);
  textc(160, 22, HELP[helpPage][0], UI_TITLE, 2, 1);
  int y = 50;
  for (int k = 1; k < 4; k++) if (HELP[helpPage][k]) y = textw(24, y, HELP[helpPage][k], k == 3 ? UI_TXT : UI_HI, 34) + 8;
  textc(160, 212, helpPage + 1 < NHELP ? "PRESS FOR MORE" : "PRESS TO GO BACK", UI_ACC, 1, 0);
}
static void help_update(u32 pr) {
  if (pr & (MW_CENTER | MW_PLAY)) { if (++helpPage >= NHELP) { scene = SC_TITLE; sel = 1; } snd(1); }
  if (pr & MW_LEFT) { scene = SC_TITLE; sel = 1; snd(1); }
}
static void draw_pause(void) {
  play_draw();
  static const char *it[3] = { "RESUME", "RESTART", "QUIT TO TITLE" };
  panel(84, 74, 152, 92); textc(160, 84, "PAUSED", UI_TITLE, 2, 1); menu(84, 112, 152, it, 3, sel);
}
static void pause_update(u32 pr, int wh) {
  int s = nav_step(wh); if (s) { sel = (sel + s % 3 + 3) % 3; snd(1); }
  if (pr & MW_LEFT) { scene = SC_PLAY; snd(1); return; }
  if (pr & (MW_CENTER | MW_PLAY)) { snd(1); if (sel == 0) scene = SC_PLAY; else if (sel == 1) begin_run(); else { scene = SC_TITLE; sel = 0; } }
}
static void draw_over(void) {
  play_draw();
  panel(40, 34, 240, 186);
  textc(160, 44, OVER_HEAD, UI_ACC, 1, 1);
  char b[48]; b[0] = 0; sputu(b, run_score()); textc(160, 62, b, UI_HI, 3, 1);
  if (newBest) textc(160, 98, "NEW BEST!", UI_TITLE, 2, 1); else { b[0] = 0; scat(b, "BEST "); sputu(b, SV.best); textc(160, 102, b, UI_TXT, 1, 0); }
  char l1[40], l2[40]; l1[0] = l2[0] = 0; over_lines(l1, l2);
  textc(160, 126, l1, UI_HI, 1, 0); textc(160, 142, l2, UI_HI, 1, 0);
  static const char *it[2] = { "PLAY AGAIN", "TITLE" };
  if (overT > 0.7f) menu(40, 172, 240, it, 2, sel);
}
static void over_update(u32 pr, int wh, float dt) {
  overT += dt; fx_update(dt, 0);
  for (int i = 0; i < 6; i++) POPS[i].on = 0;
  if (overT < 0.7f) return;
  int s = nav_step(wh); if (s) { sel = (sel + s % 2 + 2) % 2; snd(1); }
  if (pr & (MW_CENTER | MW_PLAY)) { snd(1); if (sel == 0) begin_run(); else { scene = SC_TITLE; sel = 0; } }
  if (pr & MW_LEFT) { scene = SC_TITLE; sel = 0; snd(1); }
}
static float secAcc = 0;
static void game_tick(u32 pr, u32 held, int wh, float dt) {
  T += dt;
  switch (scene) {
    case SC_TITLE: title_update(pr, wh); break;
    case SC_PLAY:
      if (pr & MW_LEFT) { scene = SC_PAUSE; sel = 0; snd(1); break; }
      secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playSec++; }
      if (play_step(pr, held, wh, dt)) finish_run();
      break;
    case SC_PAUSE: pause_update(pr, wh); break;
    case SC_OVER: over_update(pr, wh, dt); break;
    case SC_HELP: help_update(pr); break;
  }
  switch (scene) {
    case SC_TITLE: draw_title(); break;
    case SC_PLAY: play_draw(); break;
    case SC_PAUSE: draw_pause(); break;
    case SC_OVER: draw_over(); break;
    case SC_HELP: draw_help(); break;
  }
}

/* ================= desktop test hooks ================= */
#ifdef MW_TEST
int mwt_scene(void) { return scene; }
void mwt_start(void) { begin_run(); }
void mwt_scene_set(int s) { scene = s; sel = 0; }
u32 mwt_score(void) { return run_score(); }
int mwt_level(void) { return run_level(); }
#endif

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0;
void mw_init(uint32_t seed) {
  rs = seed | 1u; fresh_save(); grs = seed * 2654435761u | 1u;
  for (int i = 0; i < 32; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
  scene = SC_TITLE; sel = 0; menuAcc = 0; T = 0; fix_save(); game_boot();
}
void mw_wheel(int ticks) { wheelAcc += ticks; }
void mw_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0;
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  muted = SV.mute;
  game_tick(pr, btn, wh, dt);
}
int mw_next_sound(void) { if (sndh == sndt) return 0; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return muted ? 0 : s; }
const uint8_t *mw_framebuffer(void) { return fb; }
#define DTILE 16
#define TCX (W_ / DTILE)
#define TCY (H_ / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
void mw_force_full(void) { tilesValid = 0; }
int mw_dirty_rects(MWRect *out, int max) {
  int n = 0, full = !tilesValid;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * W_ + tx * DTILE;
      for (int r = 0; r < DTILE; r++, p += W_) for (int q = 0; q < 16; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
      u32 *slot = &tileHash[ty * TCX + tx]; d[tx] = (u8)(full || *slot != hsh); *slot = hsh;
    }
    for (int tx = 0; tx < TCX; tx++) {
      if (!d[tx]) continue; int e = tx; while (e + 1 < TCX && d[e + 1]) e++;
      int merged = 0;
      for (int k = 0; k < n && !merged; k++) if (out[k].x == tx * DTILE && out[k].w == (e - tx + 1) * DTILE && out[k].y + out[k].h == ty * DTILE) { out[k].h += DTILE; merged = 1; }
      if (!merged) { if (n >= max) full = 2; else { out[n].x = (u16)(tx * DTILE); out[n].y = (u16)(ty * DTILE); out[n].w = (u16)((e - tx + 1) * DTILE); out[n].h = DTILE; n++; } }
      tx = e;
    }
  }
  tilesValid = 1;
  if (full == 2 || (full && max > 0)) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = W_; out[0].h = H_; return 1; }
  return n;
}
const uint32_t *mw_palette(void) { return PAL; }
const uint16_t *mw_palette565(void) { return PAL565; }
uint8_t *mw_save_data(void) { return (uint8_t *)&SV; }
uint32_t mw_save_size(void) { return sizeof SV; }
int mw_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int mw_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV); fix_save(); scene = SC_TITLE; sel = 0; return 1;
}
int mw_music(void) { return scene == SC_PLAY || scene == SC_PAUSE ? game_music_play() : scene == SC_OVER ? 0 : 1; }

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  FX__p = (void *)(memory + at); at += (sizeof *FX__p + 15) & ~15u;
  CP__p = (void *)(memory + at); at += (sizeof *CP__p + 15) & ~15u;
  bgc__p = (void *)(memory + at); at += (sizeof *bgc__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  return at;
}
