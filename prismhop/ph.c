/* Prismhop engine. See ph.h. Plain C99, single file, no libc, no heap.
 * One button: each press hops the ball up. Turning gates of four colours stand in the way, and the ball can only
 * pass through the part that matches its own colour. A colour orb between gates changes the ball's colour. */
#include "ph.h"

/* ================= palette ================= */
/* entries 0..15 are the only ones the still backdrop uses (it is cached at 4 bits per pixel) */
static const uint32_t PAL[32] = {
  0x0e0e16, 0x16161f, 0x1e1e2a, 0x2a2a3a, 0x3c3c52, 0x5a5a76, 0x9a9ab4, 0xf4f4fa,
  0x22223a, 0x30304a, 0x101018, 0x181824, 0x262636, 0x34344a, 0xffd84a, 0x0a0a10,
  0x36d6e6, 0x1a8a9a, 0xff4a8a, 0xa02a5a, 0xffd23a, 0xa08214, 0x9a5aff, 0x5a2aa0,
  0xb8f6ff, 0xffb0cc, 0xfff0a0, 0xd0b4ff, 0xff8a3a, 0x4ad86a, 0xffffff, 0x7a7a90 };
enum { INK, BG1, BG2, BG3, BG4, BG5, BG6, WHITE, GRID1, GRID2, DK1, DK2, DK3, DK4, GOLD, BAR,
  CYAN, CYAND, PINK, PINKD, YEL, YELD, VIO, VIOD, CYANL, PINKL, YELL, VIOL, ORA, GRN, PURE, GREY };
#define UI_BOX BG2
#define UI_EDGE BG6
#define UI_EDGE2 BG3
#define UI_SEL BG4
#define UI_SELE WHITE
#define UI_TXT BG6
#define UI_HI WHITE
#define UI_TITLE GOLD
#define UI_ACC CYAN
typedef struct { uint32_t magic; uint16_t ver; uint8_t mute, tips; uint32_t best, bestLvl, runs, playSec, total, pad; } Save;
static Save SV; static int dirty = 0;
#define MAGIC 0x50484f50u  /* "PHOP" */
#define VER 1
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER, SC_HELP };
/* ---- shared engine part (math, drawing, text, sound, menus); the game's own part follows below ---- */
#ifdef PH_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
#if defined(PH_FREESTANDING)
void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#endif
typedef uint8_t u8; typedef int8_t i8; typedef int16_t i16; typedef uint16_t u16; typedef int32_t i32; typedef uint32_t u32;
#define W_ PH_W
#define H_ PH_H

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
#include "../common/fastangle.h"
typedef int (*AngleCol)(float a, void *u);
static signed char ringLut[2048];   /* colfn sampled round the ring, so pixels need no float maths */
static void ring_band(int cx, int cy, float r0, float r1, AngleCol colfn, void *u) {
  if (r1 < 0.5f) return; if (r0 < 0) r0 = 0;
  int bins = 64, shift = 10; while (bins < 2048 && bins < r1 * 12.6f) { bins <<= 1; shift--; }
  for (int b = 0; b < bins; b++) ringLut[b] = (signed char)colfn((b + 0.5f) * (TAU / bins), u);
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
        int c = ringLut[fa_angle16(dy, dx) >> shift];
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
#define GAME_NAME "PRISMHOP"
#define GAME_TAG "PASS THROUGH YOUR OWN COLOUR"
#define OVER_HEAD "WRONG COLOUR!"
#define LVL_WORD "BEST ZONE"
static const char *const HELP[][4] = {
  { "HOW TO PLAY", "PRESS THE CENTRE OR PLAY TO HOP UP. LET GO AND THE BALL FALLS.",
    "TURNING GATES OF FOUR COLOURS BLOCK THE WAY. YOU CAN ONLY PASS THROUGH YOUR OWN COLOUR.", "TOUCH ANY OTHER COLOUR, OR FALL OFF THE BOTTOM, AND THE RUN IS OVER. << PAUSES." },
  { "COLOUR ORBS", "THE LITTLE FOUR COLOUR ORB BETWEEN GATES GIVES THE BALL A NEW COLOUR. WATCH WHICH ONE.",
    "EACH GATE YOU CLEAR IS ONE POINT. GOLD STARS INSIDE THE GATES ARE ONE MORE.", "EVERY 10 GATES IS A NEW ZONE, AND THE GATES TURN FASTER. THE WHEEL IS NOT USED IN PLAY." } };
#define NHELP 2

#define CX 160
#define BR 6.f
#define GRAV 760.f
#define JUMP 255.f
#define VMAX 420.f
#define GAPY 236.f          /* distance between gate centres */
#define MAXOB 6
#define NCOL 4
enum { OB_RING, OB_DOUBLE, OB_BAR, OB_CROSS, OB_TWIN };
typedef struct { u8 type, on, passed, star, swOn, swCol, pad1, pad2; float y, rot0, w, r0, r1, len, cx, swY; } Ob;
static Ob OB[MAXOB];
static const u8 COLS[NCOL][3] = { { CYAN, CYAND, CYANL }, { PINK, PINKD, PINKL }, { YEL, YELD, YELL }, { VIO, VIOD, VIOL } };
static float by, bvy, camY, gt, rt, deadT, bannerT, tipT, topY, flashT, startY;
static int col, gates, stars, started, zone, nGen;
static char bannerBuf[24];
static const char *tipText;
static int stDeaths = 0, stFalls = 0, stRuns = 0; static float stTime = 0;
static int stTypeDeaths[5];

static float rot_of(const Ob *o, float t) { return o->rot0 + o->w * t; }
static int ring_col_at(float a, float rot) { int q = (int)(norm_a(a - rot) / (TAU / NCOL)); return q >= NCOL ? NCOL - 1 : q; }
static float zone_speed(void) { return minf(2.4f, 1.0f + 0.12f * (zone - 1)); }
static void gen_ob(Ob *o, float y) {
  memset(o, 0, sizeof *o); o->on = 1; o->y = y; o->rot0 = gr01() * TAU; nGen++;
  float sp = zone_speed() * (gr01() < 0.5f ? 1 : -1);
  int kinds = zone <= 1 ? 2 : zone <= 2 ? 3 : zone <= 3 ? 4 : 5;
  int t = nGen <= 2 ? OB_RING : grand(kinds);
  static const u8 ORDER[5] = { OB_RING, OB_BAR, OB_CROSS, OB_DOUBLE, OB_TWIN };
  o->type = ORDER[t];
  switch (o->type) {
    case OB_RING: o->r0 = 58; o->r1 = 69; o->w = sp * 1.05f; o->star = 1; break;
    case OB_DOUBLE: o->r0 = 46; o->r1 = 55; o->len = 74; o->w = sp * 0.9f; o->star = 1; break;   /* inner ring r0..r1, outer len..len+9, turning the other way */
    case OB_BAR: o->r0 = 6; o->w = sp * 55; o->rot0 = gr01() * 320; break;                       /* r0 = half height, w = slide speed px/s */
    case OB_CROSS: o->len = 56; o->r0 = 5; o->cx = CX - 46; o->w = sp * 0.8f; break;
    case OB_TWIN: o->len = 48; o->r0 = 5; o->cx = CX - 52; o->w = fabs_(sp) * 1.1f; break;          /* two crosses turning toward each other */
  }
  /* the colour orb sits half way to the next gate up */
  o->swOn = 1; o->swY = y - GAPY * 0.5f; o->swCol = (u8)grand(NCOL);
}
static float ob_extent(const Ob *o) { switch (o->type) { case OB_RING: return o->r1; case OB_DOUBLE: return o->len + 9; case OB_BAR: return o->r0; default: return o->len + o->r0; } }
/* distance from point (px,py) to the segment (ax,ay)-(bx,by) */
static float seg_dist(float px, float py, float ax, float ay, float bx_, float by_) {
  float dx = bx_ - ax, dy = by_ - ay, L2 = dx * dx + dy * dy, t = L2 > 0 ? clampf(((px - ax) * dx + (py - ay) * dy) / L2, 0, 1) : 0, ex = px - ax - t * dx, ey = py - ay - t * dy; return sqrt_(ex * ex + ey * ey);
}
/* would a ball of colour c at height y, at game time t, touch a wrong colour of gate o? */
#define FORGIVE 0.7f
static float margin = 0;   /* extra safety the autopilot adds to its look-ahead */
static int band_bad(float d, float r0, float r1, float rot, int c, int top) {
  float br = BR * FORGIVE + margin;
  if (d + br <= r0 || d - br >= r1) return 0;
  float a = top ? -PI * 0.5f : PI * 0.5f, da = br / maxf(d, 1);
  return ring_col_at(a, rot) != c || ring_col_at(a - da, rot) != c || ring_col_at(a + da, rot) != c;
}
static int cross_bad(const Ob *o, float cx, float rot, float y, int c, int t2) {
  for (int k = 0; k < 4; k++) {
    float a = rot + k * PI * 0.5f, ex = cx + cos_(a) * o->len, ey = o->y + sin_(a) * o->len;
    if (seg_dist(CX, y, cx, o->y, ex, ey) < BR * FORGIVE + margin + o->r0 - 1) { int kc = t2 ? (k + 2) % 4 : k; if (kc != c) return 1; }
  }
  return 0;
}
static int ob_bad(const Ob *o, float y, float t, int c) {
  float dy = y - o->y, d = fabs_(dy), rot = rot_of(o, t);
  if (d > ob_extent(o) + BR) return 0;
  switch (o->type) {
    case OB_RING: return band_bad(d, o->r0, o->r1, rot, c, dy < 0);
    case OB_DOUBLE: return band_bad(d, o->r0, o->r1, rot, c, dy < 0) || band_bad(d, o->len, o->len + 9, -rot + 0.4f, c, dy < 0);
    case OB_BAR: {
      if (d >= o->r0 + BR * FORGIVE + margin) return 0;
      for (int k = -1; k <= 1; k++) { float x = CX + k * (BR * FORGIVE + margin), u = x - rot; u -= 320 * floor_(u / 320); if ((int)(u / 80) != c) return 1; }
      return 0; }
    case OB_CROSS: return cross_bad(o, o->cx, rot, y, c, 0);
    case OB_TWIN: return cross_bad(o, o->cx, rot, y, c, 0) || cross_bad(o, 2 * CX - o->cx, PI - rot + PI * 0.25f, y, c, 1);
  }
  return 0;
}
static void set_banner(const char *s) { bannerBuf[0] = 0; scat(bannerBuf, s); bannerT = 1.4f; }
static void fill_obs(void) {
  for (int i = 0; i < MAXOB; i++) if (!OB[i].on) { gen_ob(&OB[i], topY); topY -= GAPY; }
}
static void game_boot(void) { zone = 1; nGen = 0; memset(OB, 0, sizeof OB); topY = -150; fill_obs(); by = 0; camY = -170; col = 0; }
static void game_reset(void) {
  zone = 1; nGen = 0; memset(OB, 0, sizeof OB); topY = -125; fill_obs();
  startY = 0; by = startY - BR; bvy = 0; camY = by - 212; gt = 0; rt = 0; col = grand(NCOL); gates = stars = 0; started = 0; deadT = -1; flashT = 0;
  set_banner("PRESS TO HOP"); bannerT = 99; tipT = 0; tipText = 0; stRuns++;
  if (!(SV.tips & 1)) { tipText = "MATCH YOUR COLOUR TO PASS"; tipT = 6; SV.tips |= 1; dirty = 1; }
}
static u32 run_score(void) { return (u32)(gates + stars); }
static int run_level(void) { return zone; }
static void over_lines(char *a, char *b) { scat(a, "GATES "); sputi(a, gates, 0); scat(a, "  STARS "); sputi(a, stars, 0); scat(b, "ZONE "); sputi(b, zone, 0); scat(b, "  PLAYED "); sdur(b, rt); }
static int game_music_play(void) { return 2 + mini(3, (zone - 1) / 2); }
static void die(int how) {
  deadT = 1.4f; stDeaths++; if (how) stFalls++;
  for (int k = 0; k < 24; k++) burst(CX, by, 1, COLS[k % NCOL][0], COLS[(k + 1) % NCOL][2], 120);
  snd(11);
}
static int play_step(u32 pr, u32 held, int wh, float dt) {
  (void)held; (void)wh;
  fx_update(dt, 200);
  if (tipT > 0) tipT -= dt;
  if (flashT > 0) flashT -= dt;
  if (deadT >= 0) { deadT -= dt; return deadT < 0; }
  if (bannerT > 0 && started) bannerT -= dt;
  if (pr & (PH_CENTER | PH_PLAY)) { if (!started) { started = 1; bannerT = 0; } bvy = -JUMP; snd(2); }
  gt += dt;
  if (!started) return 0;
  rt += dt; stTime += dt;
  int n = (int)(dt * 300) + 1; float h = dt / n;
  for (int k = 0; k < n; k++) {
    float t = gt - dt + h * (k + 1);
    bvy = minf(VMAX, bvy + GRAV * h); by += bvy * h;
    if (by > startY - BR && bvy > 0 && gates == 0 && by < startY + 2) { by = startY - BR; bvy = 0; }   /* the start pad holds the ball until the first gate */
    for (int i = 0; i < MAXOB; i++) if (OB[i].on) {
      Ob *o = &OB[i];
      if (ob_bad(o, by, t, col)) { stTypeDeaths[o->type]++;
#ifdef PH_TEST
        if (getenv("PHDBG")) { float dy = by - o->y; printf("death: type %d dy %.1f col %d rot %.2f topcol %d botcol %d bvy %.0f gates %d\n", o->type, dy, col, rot_of(o, t), ring_col_at(-PI*0.5f, rot_of(o,t)), ring_col_at(PI*0.5f, rot_of(o,t)), bvy, gates); }
#endif
        die(0); return 0; }
      if (o->star && fabs_(by - o->y) < BR + 6) { o->star = 0; stars++; SV.total++; snd(5); popup(CX + 22, o->y - 4, "+1", GOLD); burst(CX, o->y, 6, GOLD, YELL, 50); }
      if (!o->passed && by < o->y - ob_extent(o) - BR) { o->passed = 1; gates++; snd(9 - 4 * (gates % 10 != 0));
        if (gates % 10 == 0) { zone++; char b[16]; b[0] = 0; scat(b, "ZONE "); sputi(b, zone, 0); set_banner(b); snd(12); } }
      if (o->swOn && fabs_(by - o->swY) < BR + 7) {
        o->swOn = 0; int nc = o->swCol; if (nc == col) nc = (nc + 1) % NCOL; col = nc; flashT = 0.25f; snd(13);
        burst(CX, o->swY, 8, COLS[col][0], COLS[col][2], 60);
      }
    }
  }
  /* camera only rises, keeping the ball in the lower middle */
  if (by - 130 < camY) camY = by - 130;
  if (by - camY > H_ + BR) { die(1); return 0; }
  /* gates far below the screen are recycled above */
  for (int i = 0; i < MAXOB; i++) if (OB[i].on && OB[i].y - ob_extent(&OB[i]) > camY + H_ + 40) OB[i].on = 0;
  fill_obs();
  return 0;
}

/* ================= drawing ================= */
static void draw_backdrop(void) {
  for (int y = 0; y < H_; y++) for (int x = 0; x < W_; x++) {
    float d = hyp((float)(x - CX), (float)(y - 140)) / 220.f; int b = BAYER[(y & 3) * 4 + (x & 3)];
    int c = b < (int)((1 - d) * 10) ? BG2 : BG1;
    fb[y * W_ + x] = (u8)c;
  }
  /* the line the ball moves on, faint */
  for (int y = 26; y < H_; y += 6) pset(CX, y, DK3);
  rectf(0, 0, W_, 25, BAR); hline(0, W_ - 1, 24, BG3);
}
static int bgReady = 0;
static void ensure_bg(void) { if (!bgReady) { draw_backdrop(); bg_store(); bgReady = 1; } bg_restore(); }
typedef struct { float rot, r0, r1; } RingDraw;
static int ring_colfn(float a, void *u) {
  RingDraw *d = (RingDraw *)u; float f = norm_a(a - d->rot) / (TAU / NCOL); int q = (int)f; if (q >= NCOL) q = NCOL - 1;
  float edge = (f - q) * (TAU / NCOL) * d->r1; if (edge < 1.0f) return DK2;
  return COLS[q][0];
}
static void draw_ring(int cy, float r0, float r1, float rot) { RingDraw d = { rot, r0, r1 }; ring_band(CX, cy, r0, r1, ring_colfn, &d); }
static void draw_cross(float cx, float cy, float len, float th, float rot, int twin) {
  for (int k = 0; k < 4; k++) { float a = rot + k * PI * 0.5f; int c = COLS[twin ? (k + 2) % 4 : k][0]; thick(cx + cos_(a) * (th + 1), cy + sin_(a) * (th + 1), cx + cos_(a) * len, cy + sin_(a) * len, th, c); }
  circf((int)cx, (int)cy, (int)th + 1, DK4); circf((int)cx, (int)cy, (int)th - 1, GREY);
}
static void draw_orb(int x, int y) {
  for (int q = 0; q < NCOL; q++) { float a0 = q * PI * 0.5f + gt * 2;
    for (int r = 0; r <= 7; r++) for (int k = 0; k < 10; k++) { float a = a0 + k * (PI * 0.5f) / 10; pset(x + (int)(cos_(a) * r + 0.5f), y + (int)(sin_(a) * r + 0.5f), COLS[q][r > 5 ? 1 : 0]); } }
  pset(x, y, WHITE);
}
static void draw_star(int x, int y) {
  static const char *S = "....a...." "...aaa..." "aaaabaaaa" ".aabbbaa." "..aabaa.." ".aaa.aaa." ".aa...aa.";
  for (int j = 0; j < 7; j++) for (int i = 0; i < 9; i++) { char ch = S[j * 9 + i]; if (ch != '.') pset(x - 4 + i, y - 3 + j, ch == 'a' ? GOLD : YELL); }
}
static void draw_obs(float cy0) {
  for (int i = 0; i < MAXOB; i++) if (OB[i].on) {
    Ob *o = &OB[i]; float sy = o->y - cy0, ext = ob_extent(o) + 10;
    if (o->swOn) { float swy = o->swY - cy0; if (swy > 16 && swy < H_ + 10) draw_orb(CX, (int)swy); }
    if (sy + ext < 20 || sy - ext > H_) continue;
    float rot = rot_of(o, gt); int iy = (int)(sy + 0.5f);
    switch (o->type) {
      case OB_RING: draw_ring(iy, o->r0, o->r1, rot); break;
      case OB_DOUBLE: draw_ring(iy, o->r0, o->r1, rot); draw_ring(iy, o->len, o->len + 9, -rot + 0.4f); break;
      case OB_BAR: { float u = rot - 320 * floor_(rot / 320);
        for (int k = -1; k < 4; k++) { int x0 = (int)(u + k * 80), q = ((k % 4) + 4) % 4; rectf(x0, iy - (int)o->r0, 80, (int)o->r0 * 2, COLS[q][0]); rectf(x0, iy - (int)o->r0, 1, (int)o->r0 * 2, DK2); hline(x0, x0 + 79, iy - (int)o->r0, COLS[q][2]); } } break;
      case OB_CROSS: draw_cross(o->cx, sy, o->len, o->r0, rot, 0); break;
      case OB_TWIN: draw_cross(o->cx, sy, o->len, o->r0, rot, 0); draw_cross(2 * CX - o->cx, sy, o->len, o->r0, PI - rot + PI * 0.25f, 1); break;
    }
    if (o->star) draw_star(CX, iy);
  }
}
static void draw_ball(float sy) {
  int y = (int)(sy + 0.5f); const u8 *c = COLS[col];
  circf(CX, y, (int)BR, flashT > 0 ? WHITE : c[0]); circf(CX - 2, y - 2, 1, c[2]); pset(CX + 3, y + 3, c[1]);
}
static void draw_hud(void) {
  char b[24]; b[0] = 0; sputu(b, (u32)(gates + stars)); text(6, 2, b, WHITE, 2);
  b[0] = 0; scat(b, "ZONE "); sputi(b, zone, 0); textc(200, 7, b, BG6, 1, 0);
  circf(300, 12, 6, COLS[col][0]); circf(298, 10, 1, COLS[col][2]);
}
static void play_draw(void) {
  ensure_bg();
  float sp = startY + BR - camY; if (sp < H_ + 4) { rectf(CX - 16, (int)sp, 32, 4, GREY); hline(CX - 16, CX + 15, (int)sp, BG6); }
  draw_obs(camY);
  if (deadT < 0) draw_ball(by - camY);
  fx_draw(camY);
  rectf(0, 0, W_, 24, BAR); hline(0, W_ - 1, 24, BG3);
  draw_hud();
  if (bannerT > 0) textc(160, 48, bannerBuf, WHITE, 2, 1);
  if (tipT > 0 && tipText) { int w = tw(tipText, 1) + 12; rectf(160 - w / 2, 70, w, 16, INK); textc(160, 73, tipText, GOLD, 1, 0); }
}
static void title_art(float t) {
  ensure_bg();
  gt = t; float r = t * 1.1f;
  draw_ring(150, 58, 69, r); draw_ring(150, 40, 48, -r * 1.3f);
  float ph = t * 1.4f; ph -= (int)ph; int yy = 196 - (int)(4 * 34 * ph * (1 - ph));
  circf(CX, yy, (int)BR, COLS[((int)(t / 2.5f)) % 4][0]);
  rectf(0, 24, W_, 56, INK); hline(0, W_ - 1, 23, BG3); hline(0, W_ - 1, 80, BG3);
}

#ifdef PH_TEST
float pht_time(void) { return rt; }
void pht_level_set(int l) { zone = l; memset(OB, 0, sizeof OB); topY = by - 150; nGen = 5; fill_obs(); }
/* autopilot: looks ahead with a copy of the rules and only presses when a safe path follows.
 * skill < 1 adds a reaction delay and timing slop. */
typedef struct { float by, bvy, cam, miny; int col; u8 sw[MAXOB]; } Sim;
static float sim_run(Sim s, float t0, int frames, int tapEvery, int depth);
static int sim_frames(Sim *s, float *t, int n, int tapFirst) {
  const float h = 1.f / 120;
  for (int f = 0; f < n; f++) {
    if (f == 0 && tapFirst) s->bvy = -JUMP;
    for (int q = 0; q < 4; q++) {
      *t += h; s->bvy = minf(VMAX, s->bvy + GRAV * h); s->by += s->bvy * h; if (s->by < s->miny) s->miny = s->by;
      if (gates == 0 && s->by > startY - BR && s->bvy > 0 && s->by < startY + 2) { s->by = startY - BR; s->bvy = 0; }
      for (int i = 0; i < MAXOB; i++) if (OB[i].on) {
        if (ob_bad(&OB[i], s->by, *t, s->col)) return 0;
        if (s->sw[i] && fabs_(s->by - OB[i].swY) < BR + 7) { s->sw[i] = 0; s->col = OB[i].swCol == s->col ? (s->col + 1) % NCOL : OB[i].swCol; }
      }
    }
    if (s->by - 130 < s->cam) s->cam = s->by - 130;
    if (s->by - s->cam > H_ + BR - 30) return 0;
  }
  return 1;
}
/* the highest point (smallest y) a safe path reaches: wait w frames then press, up to 'depth' presses deep; 1e9 = no safe path */
static float sim_run(Sim s, float t, int frames, int tapFirst, int depth) {
  Sim a = s; float ta = t;
  if (!sim_frames(&a, &ta, 1, tapFirst)) return 1e9f;
  if (depth <= 0) return a.miny;
  float best = 1e9f;
  { Sim b = a; float tb = ta; if (sim_frames(&b, &tb, 16, 0)) best = b.miny; }   /* or press no more for a while */
  for (int w = 3; w <= 14; w += 1) {
    Sim b = a; float tb = ta;
    if (!sim_frames(&b, &tb, w, 0)) break;     /* waiting longer only gets worse once it fails */
    float r = sim_run(b, tb, frames, 1, depth - 1); if (r < best) best = r;
  }
  return best;
}
int pht_bot(float skill, int *press) {
  *press = 0;
  if (deadT >= 0) return 0;
  static int cool = 0, delay = 0; if (cool > 0) { cool--; return 0; }
  if (!started) { *press = 1; return 0; }
  Sim s; s.by = by; s.bvy = bvy; s.cam = camY; s.miny = by; s.col = col; for (int i = 0; i < MAXOB; i++) s.sw[i] = OB[i].swOn;
  int depth = 2 + (int)(skill * 2);
  margin = 1.5f; float wb = sim_run(s, gt, 0, 0, depth), tb = sim_run(s, gt, 0, 1, depth); margin = 0;
  if (getenv("PHDBG2")) printf("t %.3f by %.1f bvy %.0f wb %.1f tb %.1f\n", gt, by, bvy, wb, tb);
  int want = 0;
  if (tb < 1e8f && tb <= wb - 1) want = 1;          /* pressing now leads higher, safely */
  else if (wb > 1e8f && tb > 1e8f) want = bvy > 0 && by - camY > 150;   /* nothing safe: keep from falling */
  if (want && skill < 1 && rnd() > skill * 0.9f + 0.1f) { delay = 1 + (int)((1 - skill) * 3); }
  if (delay > 0) { delay--; if (!delay) { *press = 1; cool = 3; } return 0; }
  if (want) { *press = 1; cool = 3; }
  return 0;
}
void pht_report(void) {
  printf("runs %d, deaths %d (falls %d), by gate: ring %d, double %d, bar %d, cross %d, twin %d; %.0f s played\n", stRuns, stDeaths, stFalls,
    stTypeDeaths[0], stTypeDeaths[1], stTypeDeaths[2], stTypeDeaths[3], stTypeDeaths[4], stTime);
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
  if (pr & (PH_CENTER | PH_PLAY)) {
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
  if (pr & (PH_CENTER | PH_PLAY)) { if (++helpPage >= NHELP) { scene = SC_TITLE; sel = 1; } snd(1); }
  if (pr & PH_LEFT) { scene = SC_TITLE; sel = 1; snd(1); }
}
static void draw_pause(void) {
  play_draw();
  static const char *it[3] = { "RESUME", "RESTART", "QUIT TO TITLE" };
  panel(84, 74, 152, 92); textc(160, 84, "PAUSED", UI_TITLE, 2, 1); menu(84, 112, 152, it, 3, sel);
}
static void pause_update(u32 pr, int wh) {
  int s = nav_step(wh); if (s) { sel = (sel + s % 3 + 3) % 3; snd(1); }
  if (pr & PH_LEFT) { scene = SC_PLAY; snd(1); return; }
  if (pr & (PH_CENTER | PH_PLAY)) { snd(1); if (sel == 0) scene = SC_PLAY; else if (sel == 1) begin_run(); else { scene = SC_TITLE; sel = 0; } }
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
  if (pr & (PH_CENTER | PH_PLAY)) { snd(1); if (sel == 0) begin_run(); else { scene = SC_TITLE; sel = 0; } }
  if (pr & PH_LEFT) { scene = SC_TITLE; sel = 0; snd(1); }
}
static float secAcc = 0;
static void game_tick(u32 pr, u32 held, int wh, float dt) {
  T += dt;
  switch (scene) {
    case SC_TITLE: title_update(pr, wh); break;
    case SC_PLAY:
      if (pr & PH_LEFT) { scene = SC_PAUSE; sel = 0; snd(1); break; }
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
#ifdef PH_TEST
int pht_scene(void) { return scene; }
void pht_start(void) { begin_run(); }
void pht_scene_set(int s) { scene = s; sel = 0; }
u32 pht_score(void) { return run_score(); }
int pht_level(void) { return run_level(); }
#endif

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0;
void ph_init(uint32_t seed) {
  rs = seed | 1u; fresh_save(); grs = seed * 2654435761u | 1u;
  for (int i = 0; i < 32; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
  scene = SC_TITLE; sel = 0; menuAcc = 0; T = 0; fix_save(); game_boot();
}
void ph_wheel(int ticks) { wheelAcc += ticks; }
void ph_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0;
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  muted = SV.mute;
  game_tick(pr, btn, wh, dt);
}
int ph_next_sound(void) { if (sndh == sndt) return 0; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return muted ? 0 : s; }
const uint8_t *ph_framebuffer(void) { return fb; }
#define DTILE 16
#define TCX (W_ / DTILE)
#define TCY (H_ / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
void ph_force_full(void) { tilesValid = 0; }
int ph_dirty_rects(PHRect *out, int max) {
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
const uint32_t *ph_palette(void) { return PAL; }
const uint16_t *ph_palette565(void) { return PAL565; }
uint8_t *ph_save_data(void) { return (uint8_t *)&SV; }
uint32_t ph_save_size(void) { return sizeof SV; }
int ph_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int ph_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV); fix_save(); scene = SC_TITLE; sel = 0; return 1;
}
int ph_music(void) { return scene == SC_PLAY || scene == SC_PAUSE ? game_music_play() : scene == SC_OVER ? 0 : 1; }

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  FX__p = (void *)(memory + at); at += (sizeof *FX__p + 15) & ~15u;
  bgc__p = (void *)(memory + at); at += (sizeof *bgc__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  return at;
}
