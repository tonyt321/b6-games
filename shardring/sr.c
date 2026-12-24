/* Shardring engine. See sr.h. Plain C99, single file, no libc, no heap.
 * A ball bounces inside a round arena. Rings of coloured shards sit round a stone core in the middle.
 * Spin the wheel to swing a curved paddle round the rim and keep the ball in. Break every shard to clear a level. */
#include "sr.h"

/* ================= palette ================= */
/* entries 0..15 are the only ones the still backdrop uses (it is cached at 4 bits per pixel) */
static const uint32_t PAL[32] = {
  0x0a0a16, 0x141a30, 0x1e2a4a, 0x2c3c66, 0x46608e, 0x7a8cb4, 0xc8d2ea, 0xf4f4f8,
  0x3a2e52, 0x5a4a7a, 0x8a7ab0, 0x2a2a3a, 0x40404e, 0x6a6a7a, 0xffd84a, 0x101424,
  0xe8484a, 0xff8a5a, 0xf2b23a, 0xffe07a, 0x4ac46a, 0x8ae89a, 0x3a9ae8, 0x8ad0ff,
  0xb45ad8, 0xe0a0ff, 0x9aa0b0, 0xd8dce4, 0xfff6c8, 0xff5a9a, 0x5a3a1a, 0x2a1a0a };
enum { INK, NAVY1, NAVY2, NAVY3, NAVY4, STEEL, PALE, WHITE, PURD, PURM, PURL, STONED, STONEM, STONEL, GOLD, BAR,
  RED, ORA, AMB, YELL, GRN, GRNL, BLU, BLUL, VIO, VIOL, ARMD, ARML, CREAM, PINK, BRN, BRND };
#define UI_BOX NAVY1
#define UI_EDGE STEEL
#define UI_EDGE2 NAVY2
#define UI_SEL NAVY3
#define UI_SELE PALE
#define UI_TXT STEEL
#define UI_HI WHITE
#define UI_TITLE GOLD
#define UI_ACC ORA
typedef struct { uint32_t magic; uint16_t ver; uint8_t mute, tips; uint32_t best, bestLvl, runs, playSec, total, pad; } Save;
static Save SV; static int dirty = 0;
#define MAGIC 0x53524e47u  /* "SRNG" */
#define VER 1
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER, SC_HELP };
/* ---- shared engine part (math, drawing, text, sound, menus); the game's own part follows below ---- */
#ifdef SR_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
#if defined(SR_FREESTANDING)
void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#endif
typedef uint8_t u8; typedef int8_t i8; typedef int16_t i16; typedef uint16_t u16; typedef int32_t i32; typedef uint32_t u32;
#define W_ SR_W
#define H_ SR_H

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
#define GAME_NAME "SHARDRING"
#define GAME_TAG "KEEP THE BALL IN, BREAK THE RINGS"
#define OVER_HEAD "THE BALL GOT AWAY"
#define LVL_WORD "BEST LEVEL"
static const char *const HELP[][4] = {
  { "HOW TO PLAY", "SPIN THE WHEEL TO SWING THE PADDLE ROUND THE RIM. ONE TURN OF THE WHEEL IS ONE TURN OF THE PADDLE.",
    "KEEP THE BALL IN THE RING. IT BREAKS THE COLOURED SHARDS ROUND THE STONE IN THE MIDDLE.", "BREAK EVERY SHARD TO CLEAR THE LEVEL. THREE BALLS. << PAUSES." },
  { "SHARDS", "GREY SHARDS TAKE TWO HITS. GOLD SHARDS MAKE YOUR PADDLE WIDER FOR A WHILE.",
    "BREAK SEVERAL SHARDS BEFORE THE BALL COMES BACK TO YOU FOR BIGGER POINTS.", "FROM LEVEL 3 THE RINGS TURN, AND EACH LEVEL THE BALL IS A LITTLE FASTER." } };
#define NHELP 2

#define CX 160
#define CY 132
#define RP 100.f            /* the paddle's radius */
#define PTH 4.f             /* paddle thickness, inward from RP */
#define BR 3.f              /* ball radius */
#define CORE 14.f
#define NLAY 4
#define MAXSEG 28
#define PSPD 11.f           /* fastest the paddle turns, radians per second */
#define TICK_ANG (TAU / SR_WHEEL_TICKS)
#define STEP (1.f / 600)
#define MAXLIVES 5

typedef struct { float r0, r1, rot, spin; int n; u8 hp[MAXSEG], kind[MAXSEG]; } Layer;   /* kind 0 plain, 1 armour, 2 gold */
static Layer (*LY__p)[NLAY];
#define LY (*LY__p)
 static int nLay;
static float bx;
static float by;
static float bvx;
static float bvy;
static float speed;
static float pa;
static float pTarget;
static float readyT;
static float lostT;
static float wideT;
static float clearT;
static float bannerT;
static float noPaddleT;
static float rt;
static float tipT;
static float (*hitFlash__p)[NLAY][MAXSEG];
#define hitFlash (*hitFlash__p)

static float sinceBreak = 0;
static int lives, level, combo, bricksLeft, levelBricks;
static u32 score;
static char bannerBuf[24];
static const char *tipText;
/* test counters */
static float stMaxNoPaddle = 0, stLevelTime = 0, stLevelTimeSum = 0; static float stTail = 0; static int stNudges = 0, stEmbedded = 0, stLost = 0, stLevels = 0, stCoverMiss = 0;

static float half_w(void) { return wideT > 0 ? 0.50f : 0.32f - minf(0.06f, level * 0.006f); }
static int seg_of(const Layer *L, float a) { int s = (int)(norm_a(a - L->rot) / (TAU / L->n)); return s >= L->n ? L->n - 1 : s < 0 ? 0 : s; }

static void build_level(void) {
  nLay = mini(2 + level / 2, NLAY);
  int counts[NLAY] = { 12, 16, 20, 24 };
  int pat = level <= 1 ? 0 : grand(5);
  float armour = level <= 1 ? 0 : minf(0.45f, 0.06f * level);
  bricksLeft = 0;
  for (int k = 0; k < nLay; k++) {
    Layer *L = &LY[k];
    L->r0 = 24.f + k * 13; L->r1 = L->r0 + 9; L->n = counts[k]; L->rot = gr01() * TAU;
    L->spin = level >= 3 ? (k & 1 ? -1 : 1) * minf(0.9f, 0.18f + 0.05f * (level - 3)) * (0.7f + 0.3f * gr01()) : 0;
    int ph = grand(4);
    for (int s = 0; s < L->n; s++) {
      int on = 1;
      switch (pat) {
        case 1: on = ((s + ph) % 3) != 0; break;                  /* gaps every third shard */
        case 2: on = ((s + k * 2 + ph) % L->n) < L->n * 3 / 4; break; /* a quarter missing, turning ring by ring */
        case 3: on = k == nLay - 1 || ((s + ph) & 1); break;          /* outer ring whole, inner checked */
        case 4: on = ((s / 2 + k) & 1) == 0 || k == 0; break;
      }
      L->hp[s] = (u8)on; L->kind[s] = 0; hitFlash[k][s] = 0;
      if (on && gr01() < armour) { L->kind[s] = 1; L->hp[s] = 2; }
      if (on) bricksLeft++;
    }
    /* one or two gold shards */
    for (int g = 0; g < 1 + (k == nLay - 1); g++) { int s = grand(L->n); if (L->hp[s]) { L->kind[s] = 2; L->hp[s] = 1; } }
  }
  levelBricks = bricksLeft;
}
static void set_banner(const char *s) { bannerBuf[0] = 0; scat(bannerBuf, s); bannerT = 1.6f; }
static void serve(void) {
  readyT = 1.0f; lostT = -1; combo = 0; noPaddleT = 0;
  speed = minf(205, 112 + 7.f * (level - 1));
  float a = pa; bx = CX + cos_(a) * (CORE + 5); by = CY + sin_(a) * (CORE + 5); bvx = cos_(a) * speed; bvy = sin_(a) * speed;
}
static void game_boot(void) { pa = pTarget = PI * 0.5f; level = 1; build_level(); lives = 3; }
static void game_reset(void) {
  level = 1; lives = 3; score = 0; wideT = 0; clearT = -1; rt = 0; tipT = 0; tipText = 0; stLevelTime = 0;
  pTarget = pa; build_level(); serve(); bannerBuf[0] = 0; set_banner("LEVEL 1");
  if (!(SV.tips & 1)) { tipText = "SPIN THE WHEEL TO MOVE THE PADDLE"; tipT = 5; SV.tips |= 1; dirty = 1; }
}
static u32 run_score(void) { return score; }
static int run_level(void) { return level; }
static void over_lines(char *a, char *b) { scat(a, "REACHED LEVEL "); sputi(a, level, 0); scat(b, "PLAYED "); sdur(b, rt); }
static int game_music_play(void) { return 2 + mini(3, (level - 1) / 3); }

static void break_seg(int k, int s, float hx, float hy) {
  Layer *L = &LY[k]; hitFlash[k][s] = 0.15f;
  if (--L->hp[s] > 0) { snd(10); return; }
  bricksLeft--; combo++; sinceBreak = 0; SV.total++; dirty = 1;
  u32 pts = 10 * (u32)mini(combo, 8); score += pts;
  int c = L->kind[s] == 2 ? GOLD : L->kind[s] == 1 ? ARML : (k == 0 ? PINK : k == 1 ? AMB : k == 2 ? GRN : BLU);
  burst(hx, hy, 6, c, WHITE, 60);
  if (combo >= 3) { char b[8]; b[0] = 0; scat(b, "+"); sputu(b, pts); popup(hx, hy - 6, b, YELL); }
  if (L->kind[s] == 2) { wideT = 10; snd(13); popup(hx, hy - 16, "WIDE!", GOLD); } else snd(combo > 4 ? 13 : 5);
}
/* one physics step of the ball; returns 1 if it got past the paddle */
static int ball_step(float h) {
  float ox = bx, oy = by; bx += bvx * h; by += bvy * h;
  float dx = bx - CX, dy = by - CY, r = hyp(dx, dy), a = atan2_(dy, dx);
  float ux = r > 0.01f ? dx / r : 1, uy = r > 0.01f ? dy / r : 0;
  float vr = bvx * ux + bvy * uy, vt = -bvx * uy + bvy * ux;
  /* the stone core */
  if (r < CORE + BR) { if (vr < 0) vr = -vr; r = CORE + BR; bx = CX + ux * r; by = CY + uy * r; bvx = vr * ux - vt * uy; bvy = vr * uy + vt * ux; snd(2); return 0; }
  /* shards */
  float odx = ox - CX, ody = oy - CY, orr = hyp(odx, ody);
  for (int k = 0; k < nLay; k++) {
    Layer *L = &LY[k];
    if (r + BR <= L->r0 || r - BR >= L->r1) continue;
    float da = BR / maxf(r, 1);
    int ss[3] = { seg_of(L, a), seg_of(L, a - da), seg_of(L, a + da) }, s = -1;
    for (int q = 0; q < 3; q++) if (L->hp[ss[q]]) { s = ss[q]; break; }
    if (s < 0) continue;
    /* was the ball already overlapping it before this step? (a turning ring swept into it) */
    float oa = atan2_(ody, odx), oda = BR / maxf(orr, 1);
    int wasIn = orr + BR > L->r0 && orr - BR < L->r1 && (L->hp[seg_of(L, oa)] || L->hp[seg_of(L, oa - oda)] || L->hp[seg_of(L, oa + oda)]);
    if (wasIn) {   /* a turning ring swept into the ball: push it along the way the ring turns, and crack the shard */
      stEmbedded++; float dir = L->spin != 0 ? signf(L->spin) : -signf(vt); vt = dir * maxf(fabs_(vt), 40);
      bvx = vr * ux - vt * uy; bvy = vr * uy + vt * ux; break_seg(k, s, bx, by); return 0; }
    if (orr + BR <= L->r0 + 0.5f) { if (vr > 0) vr = -vr; }           /* hit its inner face */
    else if (orr - BR >= L->r1 - 0.5f) { if (vr < 0) vr = -vr; }      /* hit its outer face */
    else { vt = -vt; }                                                 /* hit its side */
    bx = ox; by = oy; bvx = vr * ux - vt * uy; bvy = vr * uy + vt * ux;
    break_seg(k, s, bx, by);
    return 0;
  }
  /* the paddle */
  if (vr > 0 && r + BR >= RP - PTH && r <= RP + 8) {   /* also catches a ball the paddle swings onto just behind its face */
    float d = angdiff(a, pa), hw = half_w() + BR / RP;
    if (fabs_(d) <= hw) {
      float off = clampf(d / half_w(), -1, 1), ang = a + PI + off * 0.95f;     /* aim back in, steered by where it hit */
      float sp = hyp(bvx, bvy);
      if (bricksLeft <= 3 && sinceBreak > 5) {   /* the last few shards: the paddle aims the ball at one of them */
        float best = 1e9f, tx = CX, ty = CY;
        for (int k = 0; k < nLay; k++) for (int q = 0; q < LY[k].n; q++) if (LY[k].hp[q]) {
          float ca = LY[k].rot + (q + 0.5f) * TAU / LY[k].n, cr = (LY[k].r0 + LY[k].r1) * 0.5f, x = CX + cos_(ca) * cr, y = CY + sin_(ca) * cr, d2 = (x - bx) * (x - bx) + (y - by) * (y - by);
          if (d2 < best) { best = d2; tx = x; ty = y; } }
        ang = atan2_(ty - by, tx - bx) + off * 0.12f;
      }
      bvx = cos_(ang) * sp; bvy = sin_(ang) * sp;
      r = RP - PTH - BR; bx = CX + ux * r; by = CY + uy * r;
      combo = 0; noPaddleT = 0; snd(6);
      return 0;
    }
  }
  return r > RP + 8;
}
static int play_step(u32 pr, u32 held, int wh, float dt) {
  (void)pr; (void)held;
  pTarget += wh * TICK_ANG;
  { float d = pTarget - pa, mx = PSPD * dt; if (d > mx) d = mx; if (d < -mx) d = -mx; pa += d;
    if (pa > 40 || pa < -40) { float w = wrap(pa); pTarget += w - pa; pa = w; } }
  fx_update(dt, 0);
  if (bannerT > 0) bannerT -= dt;
  if (tipT > 0) tipT -= dt;
  if (wideT > 0) wideT -= dt;
  for (int k = 0; k < nLay; k++) { if (lostT >= 0 || clearT >= 0 || readyT > 0) LY[k].rot += LY[k].spin * dt; for (int s = 0; s < LY[k].n; s++) if (hitFlash[k][s] > 0) hitFlash[k][s] -= dt; }
  if (lostT >= 0) { lostT -= dt; if (lostT < 0) { if (lives <= 0) return 1; serve(); } return 0; }
  if (clearT >= 0) { clearT -= dt; if (clearT < 0) { level++; build_level(); serve(); char b[16]; b[0] = 0; scat(b, "LEVEL "); sputi(b, level, 0); set_banner(b); } return 0; }
  rt += dt; stLevelTime += dt; sinceBreak += dt; if (bricksLeft <= 3) stTail += dt;
  if (readyT > 0) {   /* the ball waits by the core, lined up with the paddle */
    readyT -= dt; float a = pa; bx = CX + cos_(a) * (CORE + 5); by = CY + sin_(a) * (CORE + 5); bvx = cos_(a) * speed; bvy = sin_(a) * speed;
    return 0;
  }
  noPaddleT += dt; if (noPaddleT > stMaxNoPaddle) stMaxNoPaddle = noPaddleT;
  if (noPaddleT > 12) {   /* a rare long rally inside the rings: tip the ball outward a little */
    float dx = bx - CX, dy = by - CY, r = maxf(1, hyp(dx, dy)), sp = hyp(bvx, bvy);
    bvx = bvx * 0.8f + dx / r * sp * 0.6f; bvy = bvy * 0.8f + dy / r * sp * 0.6f; float n = hyp(bvx, bvy); bvx *= sp / n; bvy *= sp / n; noPaddleT = 6; stNudges++;
  }
  int n = (int)(dt / STEP) + 1; float h = dt / n;
  for (int i = 0; i < n; i++) {
    for (int k = 0; k < nLay; k++) LY[k].rot += LY[k].spin * h;
    if (ball_step(h)) {
      float a = atan2_(by - CY, bx - CX); if (fabs_(angdiff(a, pa)) < half_w() * 0.8f) stCoverMiss++;
      lives--; stLost++; lostT = 1.1f; burst(bx, by, 10, RED, ORA, 50); snd(lives > 0 ? 7 : 11); combo = 0;
      if (lives <= 0) lostT = 1.6f;
      return 0;
    }
    if (bricksLeft <= 0) break;
  }
  if (bricksLeft <= 0) {
    u32 bonus = 250 * (u32)level; score += bonus; clearT = 1.4f; set_banner("CLEARED!"); snd(12); stLevels++; stLevelTimeSum += stLevelTime; stLevelTime = 0;
    char b[16]; b[0] = 0; scat(b, "+"); sputu(b, bonus); popup(CX, CY - 40, b, YELL);
    if (level % 3 == 0 && lives < MAXLIVES) { lives++; popup(CX, CY - 24, "+1 BALL", GRNL); }
    if (level + 1 > (int)SV.bestLvl) dirty = 1;
  }
  return 0;
}

/* ================= drawing ================= */
static void draw_backdrop(void) {
  for (int y = 0; y < H_; y++) for (int x = 0; x < W_; x++) {
    float d = hyp((float)(x - CX), (float)(y - CY)); int b = BAYER[(y & 3) * 4 + (x & 3)], c;
    if (d < RP + 10) { float v = 1 - d / (RP + 10); c = b < (int)(v * 10) ? NAVY2 : NAVY1; }
    else { c = INK; if (hash2(x, y) < 0.004f) c = hash2(y, x) < 0.5f ? NAVY4 : STEEL; }
    fb[y * W_ + x] = (u8)c;
  }
  /* the rim the paddle runs on */
  circo(CX, CY, (int)RP + 3, NAVY3); circo(CX, CY, (int)RP + 4, NAVY2);
  for (int i = 0; i < 48; i++) { float a = i * TAU / 48; pset(CX + (int)(cos_(a) * (RP + 7)), CY + (int)(sin_(a) * (RP + 7)), i % 4 ? NAVY3 : NAVY4); }
  /* the stone core */
  circf(CX + 1, CY + 2, (int)CORE, INK); circf(CX, CY, (int)CORE, STONED); circf(CX - 1, CY - 1, (int)CORE - 3, STONEM); circf(CX - 4, CY - 4, 3, STONEL);
  pset(CX + 5, CY + 3, STONED); pset(CX + 3, CY + 6, STONED); pset(CX - 6, CY + 4, STONED);
  rectf(0, 0, W_, 24, BAR); hline(0, W_ - 1, 24, NAVY2);
}
static int bgReady = 0;
static void ensure_bg(void) { if (!bgReady) { draw_backdrop(); bg_store(); bgReady = 1; } bg_restore(); }
static int curLay;
static int shard_col(float a, void *u) {
  Layer *L = &LY[curLay]; float rr = *(float *)u; float f = norm_a(a - L->rot) / (TAU / L->n); int s = (int)f; if (s >= L->n) s = L->n - 1;
  if (!L->hp[s]) return -1;
  float edge = (f - s) * (TAU / L->n) * rr; if (edge < 1.2f || edge > TAU / L->n * rr - 0.6f) return -1;   /* seams */
  if (hitFlash[curLay][s] > 0) return WHITE;
  if (bricksLeft <= 3 && scene == SC_PLAY && ((int)(T * 4) & 1)) return CREAM;
  static const u8 COL[NLAY][2] = { { PINK, RED }, { AMB, ORA }, { GRN, GRNL }, { BLU, BLUL } };
  if (L->kind[s] == 2) return GOLD;
  if (L->kind[s] == 1) return L->hp[s] > 1 ? ARML : ARMD;
  return COL[curLay][rr > L->r1 - 2.5f];
}
static int paddle_col(float a, void *u) { (void)u; float d = angdiff(a, pa), hw = half_w(); if (fabs_(d) > hw) return -1; return fabs_(d) > hw - 0.05f ? PALE : wideT > 0 ? (wideT < 2 && ((int)(wideT * 8) & 1) ? CREAM : GOLD) : WHITE; }
static void draw_ball(int x, int y) { circf(x, y, (int)BR, WHITE); pset(x - 1, y - 1, CREAM); }
static void draw_hud(void) {
  char b[24]; b[0] = 0; sputu(b, score); text(6, 2, b, WHITE, 2);
  b[0] = 0; scat(b, "LV "); sputi(b, level, 0); textc(206, 7, b, PALE, 1, 0);
  for (int i = 0; i < lives && i < MAXLIVES; i++) { circf(250 + i * 12, 12, 4, i < lives ? WHITE : NAVY3); pset(249 + i * 12, 10, CREAM); }
}
static void play_draw(void) {
  ensure_bg();
  for (int k = 0; k < nLay; k++) { curLay = k; float mid = (LY[k].r0 + LY[k].r1) * 0.5f; ring_band(CX, CY, LY[k].r0, LY[k].r1, shard_col, &mid); }
  ring_band(CX, CY, RP - PTH, RP, paddle_col, 0);
  if (lostT < 0) {
    if (readyT > 0 && ((int)(readyT * 8) & 1)) {} else draw_ball((int)(bx + 0.5f), (int)(by + 0.5f));
  }
  fx_draw(0);
  draw_hud();
  if (bannerT > 0) textc(160, 46, bannerBuf, WHITE, 2, 1);
  if (tipT > 0 && tipText) { int w = tw(tipText, 1) + 12; rectf(160 - w / 2, 222, w, 16, INK); textc(160, 225, tipText, YELL, 1, 0); }
}
static void title_art(float t) {
  ensure_bg();
  /* a slow demo ring behind the title */
  static int built = 0; if (!built) { level = 4; build_level(); level = 1; built = 1; }
  for (int k = 0; k < nLay; k++) { LY[k].rot = t * (k & 1 ? -0.3f : 0.3f); curLay = k; float mid = (LY[k].r0 + LY[k].r1) * 0.5f; ring_band(CX, CY, LY[k].r0, LY[k].r1, shard_col, &mid); }
  pa = t * 0.8f; ring_band(CX, CY, RP - PTH, RP, paddle_col, 0);
  rectf(0, 26, W_, 54, INK); hline(0, W_ - 1, 25, NAVY2); hline(0, W_ - 1, 80, NAVY2);
}

#ifdef SR_TEST
float srt_time(void) { return rt; }
void srt_level_set(int l) { level = l; build_level(); serve(); }
/* autopilot: moves the paddle to where the ball's straight path meets the rim */
int srt_bot(float skill, int *press) {
  *press = 0;
  float goal = pa;
  if (readyT <= 0 && lostT < 0) {
    float px = bx - CX, py = by - CY, b = px * bvx + py * bvy, vv = bvx * bvx + bvy * bvy, c = px * px + py * py - (RP - PTH) * (RP - PTH);
    float disc = b * b - vv * c, t = (-b + sqrt_(maxf(0, disc))) / vv;
    goal = atan2_(py + bvy * t, px + bvx * t);
  }
  static float err = 0; static int cnt = 0; if (cnt++ % 20 == 0) err = (rnd() * 2 - 1) * (1 - skill) * 0.6f;
  goal += err;
  float d = angdiff(goal, wrap(pTarget)); int t = (int)(d / TICK_ANG + (d > 0 ? 0.5f : -0.5f)), mx = 1 + (int)(skill * 3);
  if (t > mx) t = mx; if (t < -mx) t = -mx;
  return t;
}
void srt_report(void) {
  printf("levels cleared %d, average %.1f s per level; balls lost %d (%d of them looked covered by the paddle)\n", stLevels, stLevels ? stLevelTimeSum / stLevels : 0, stLost, stCoverMiss);
  printf("time spent on the last 3 shards of a level: %.1f s on average\n", stLevels ? stTail / stLevels : 0);
  printf("longest time without touching the paddle %.1f s, outward nudges %d, hits by a turning ring %d\n", stMaxNoPaddle, stNudges, stEmbedded);
}
#endif

/* ================= shared screens: title, how to play, pause, game over ================= */
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; }
static void fix_save(void) { if (SV.mute > 1) SV.mute = 0; if (SV.best > 9999999u) SV.best = 0; if (SV.bestLvl > 9999) SV.bestLvl = 0; }   /* a damaged save must not overflow the text buffers */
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
  if (pr & (SR_CENTER | SR_PLAY)) {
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
  if (pr & (SR_CENTER | SR_PLAY)) { if (++helpPage >= NHELP) { scene = SC_TITLE; sel = 1; } snd(1); }
  if (pr & SR_LEFT) { scene = SC_TITLE; sel = 1; snd(1); }
}
static void draw_pause(void) {
  play_draw();
  static const char *it[3] = { "RESUME", "RESTART", "QUIT TO TITLE" };
  panel(84, 74, 152, 92); textc(160, 84, "PAUSED", UI_TITLE, 2, 1); menu(84, 112, 152, it, 3, sel);
}
static void pause_update(u32 pr, int wh) {
  int s = nav_step(wh); if (s) { sel = (sel + s % 3 + 3) % 3; snd(1); }
  if (pr & SR_LEFT) { scene = SC_PLAY; snd(1); return; }
  if (pr & (SR_CENTER | SR_PLAY)) { snd(1); if (sel == 0) scene = SC_PLAY; else if (sel == 1) begin_run(); else { scene = SC_TITLE; sel = 0; } }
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
  if (pr & (SR_CENTER | SR_PLAY)) { snd(1); if (sel == 0) begin_run(); else { scene = SC_TITLE; sel = 0; } }
  if (pr & SR_LEFT) { scene = SC_TITLE; sel = 0; snd(1); }
}
static float secAcc = 0;
static void game_tick(u32 pr, u32 held, int wh, float dt) {
  T += dt;
  switch (scene) {
    case SC_TITLE: title_update(pr, wh); break;
    case SC_PLAY:
      if (pr & SR_LEFT) { scene = SC_PAUSE; sel = 0; snd(1); break; }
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
#ifdef SR_TEST
int srt_scene(void) { return scene; }
void srt_start(void) { begin_run(); }
void srt_scene_set(int s) { scene = s; sel = 0; }
u32 srt_score(void) { return run_score(); }
int srt_level(void) { return run_level(); }
#endif

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0;
void sr_init(uint32_t seed) {
  rs = seed | 1u; fresh_save(); grs = seed * 2654435761u | 1u;
  for (int i = 0; i < 32; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
  scene = SC_TITLE; sel = 0; menuAcc = 0; T = 0; fix_save(); game_boot();
}
void sr_wheel(int ticks) { wheelAcc += ticks; }
void sr_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0;
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  muted = SV.mute;
  game_tick(pr, btn, wh, dt);
}
int sr_next_sound(void) { if (sndh == sndt) return 0; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return muted ? 0 : s; }
const uint8_t *sr_framebuffer(void) { return fb; }
#define DTILE 16
#define TCX (W_ / DTILE)
#define TCY (H_ / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
void sr_force_full(void) { tilesValid = 0; }
int sr_dirty_rects(SRRect *out, int max) {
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
const uint32_t *sr_palette(void) { return PAL; }
const uint16_t *sr_palette565(void) { return PAL565; }
uint8_t *sr_save_data(void) { return (uint8_t *)&SV; }
uint32_t sr_save_size(void) { return sizeof SV; }
int sr_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int sr_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV); fix_save(); scene = SC_TITLE; sel = 0; return 1;
}
int sr_music(void) { return scene == SC_PLAY || scene == SC_PAUSE ? game_music_play() : scene == SC_OVER ? 0 : 1; }

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  LY__p = (void *)(memory + at); at += (sizeof *LY__p + 15) & ~15u;
  hitFlash__p = (void *)(memory + at); at += (sizeof *hitFlash__p + 15) & ~15u;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  FX__p = (void *)(memory + at); at += (sizeof *FX__p + 15) & ~15u;
  bgc__p = (void *)(memory + at); at += (sizeof *bgc__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  return at;
}
