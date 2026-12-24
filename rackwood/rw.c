/* Rackwood engine. See tp.h. Plain C99, single file, no libc, no heap. */
#include "rw.h"
#ifdef RW_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);

#if defined(RW_FREESTANDING)
void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#endif

typedef uint8_t u8; typedef int8_t i8; typedef int16_t i16; typedef uint16_t u16; typedef int32_t i32; typedef uint32_t u32;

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
static float wrap(float a) { return a - TAU * floor_((a + PI) / TAU); }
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
static float exp_(float x) {
  if (x < -80) return 0; if (x > 80) x = 80;
  float t = x * 1.4426950409f, fi = floor_(t), f = t - fi; int i = (int)fi;
  if (i < -126) return 0;
  float p = 1 + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * 0.0013333f))));
  union { float f; i32 i; } u; u.f = p; u.i += i * 8388608; return u.f;
}
static float log_(float x) {
  union { float f; i32 i; } u; u.f = x; float e = (float)(((u.i >> 23) & 255) - 127); u.i = (u.i & 0x007fffff) | 0x3f800000;
  float m = u.f, t = (m - 1) / (m + 1), t2 = t * t; return e * 0.6931472f + 2 * t * (1 + t2 * (1.f / 3 + t2 * (0.2f + t2 / 7.f)));
}
static float hyp(float x, float y) { return sqrt_(x * x + y * y); }
static u32 rs = 1;
static float rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs >> 8) * (1.f / 16777216.f); }
static float hash2(i32 i, i32 j) { u32 h = (u32)i * 374761393u + (u32)j * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return (h >> 8) * (1.f / 16777216.f); }
static float nz(float u) { return sin_(u) * 0.5f + sin_(u * 2.3f + 1.7f) * 0.3f + sin_(u * 5.1f + 0.3f) * 0.2f; }

/* ================= strings ================= */
static char *scat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; return d; }
static void sputi(char *d, i32 v, int commas) {
  char t[16]; int n = 0, neg = v < 0; u32 u = neg ? (u32)(-v) : (u32)v;
  do { if (commas && n && (n % 4 == 3)) t[n++] = ','; t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
  while (*d) d++; if (neg) *d++ = '-'; while (n) *d++ = t[--n]; *d = 0;
}
static void sputu(char *d, u32 u) { char t[16]; int n = 0; do { if (n && (n % 4 == 3)) t[n++] = ','; t[n++] = (char)('0' + u % 10); u /= 10; } while (u); while (*d) d++; while (n) *d++ = t[--n]; *d = 0; }
static void smoney(char *d, u32 v) { scat(d, "$"); sputu(d, v); }
static void sdist(char *d, float m) {
  if (m < 0) m = 0;
  if (m < 1000) { sputi(d, (i32)(m + 0.5f), 0); scat(d, " M"); return; }
  if (m < 10000) { i32 t = (i32)(m / 100 + 0.5f); sputi(d, t / 10, 0); if (t % 10) { scat(d, "."); sputi(d, t % 10, 0); } scat(d, " KM"); return; }
  sputi(d, (i32)(m / 1000 + 0.5f), 1); scat(d, " KM");
}
/* ================= palette and drawing ================= */
static const u32 PAL[RW_NCOLORS] = {
  0x0a0a10, 0x1c1a24, 0x2c2836, 0x54506a, 0xf4f2ea, 0xc3c0b8, 0x8a8780, 0x4a4852,   /* ui */
  0x2e1a0e, 0x4e3018, 0x7a4c28, 0xa8723f, 0xd9a441,                                 /* wood, gold */
  0xb4ae9e, 0xe9e5d8, 0xffffff,                                                     /* cue ball */
  0xa8800f, 0xf2c12e, 0xffe27a,  0x1a3480, 0x2c56c9, 0x7e9cff,  0x861a1a, 0xd23232, 0xff7a6a,   /* yellow blue red */
  0x4a2370, 0x7b3fb5, 0xc08ef0,  0xa44d0c, 0xee7a1e, 0xffb265,  0x106030, 0x1f9a4e, 0x7ee09c,   /* purple orange green */
  0x581408, 0x8e2a1a, 0xc8644a,  0x121218, 0x2c2c36, 0x6a6a7c,                                 /* maroon, black */
  0x1f6236, 0x2f8a4a, 0x3fa35c,  0x6e1d1f, 0x9a2b2b, 0xb43c38,  0x1d3f75, 0x2a5aa0, 0x3a70bd,   /* felts */
  0x15625f, 0x1f8a86, 0x2aa39e,  0x412a6c, 0x5d3c96, 0x7150b0,  0x7a4a1f, 0xa8662c, 0xc27d3a,
  0x344f58, 0x4b6f7a, 0x5e8692,  0x4c142c, 0x6b1f3f, 0x84294f };
enum { INK, PANEL, PANEL2, EDGE, WHITE, LGREY, GREY, DGREY, WD0, WD1, WD2, WD3, GOLD, BW0, BW1, BW2,
  YEL0, YEL1, YEL2, BLU0, BLU1, BLU2, RED0, RED1, RED2, PUR0, PUR1, PUR2, ORA0, ORA1, ORA2, GRN0, GRN1, GRN2,
  MAR0, MAR1, MAR2, BK0, BK1, BK2, FELT0, CLEAR = 255 };
#define FELT(v, k) (FELT0 + (v) * 3 + (k))   /* k: 0 dark, 1 cloth, 2 light */
static u16 PAL565[RW_NCOLORS];
static u8 (*fb__p)[RW_W * RW_H];
#define fb (*fb__p)

typedef struct { u8 *px; int w, h; } Surf;
static Surf scr = { 0, RW_W, RW_H };
static Surf *S_ = &scr;
static const u8 BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };

static void pset(int x, int y, int c) { if ((unsigned)x < (unsigned)S_->w && (unsigned)y < (unsigned)S_->h) S_->px[y * S_->w + x] = (u8)c; }
static void hline(int x0, int x1, int y, int c) {
  if ((unsigned)y >= (unsigned)S_->h) return; if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
  x0 = maxi(0, x0); x1 = mini(S_->w - 1, x1); u8 *p = S_->px + y * S_->w; for (int x = x0; x <= x1; x++) p[x] = (u8)c;
}
static void rectf(int x, int y, int w, int h, int c) { for (int j = 0; j < h; j++) hline(x, x + w - 1, y + j, c); }
static void recto(int x, int y, int w, int h, int c) { hline(x, x + w - 1, y, c); hline(x, x + w - 1, y + h - 1, c); for (int j = 0; j < h; j++) { pset(x, y + j, c); pset(x + w - 1, y + j, c); } }
static void ditherh(int x0, int x1, int y, int c1, int c2, int lvl) { /* lvl 0..16: share of c2 */
  if ((unsigned)y >= (unsigned)S_->h) return; x0 = maxi(0, x0); x1 = mini(S_->w - 1, x1);
  u8 *p = S_->px + y * S_->w; const u8 *b = BAYER + (y & 3) * 4;
  for (int x = x0; x <= x1; x++) p[x] = (u8)(b[x & 3] < lvl ? c2 : c1);
}
static void dot50(int x0, int y0, int w, int h, int c) { for (int y = maxi(0, y0); y < mini(S_->h, y0 + h); y++) for (int x = maxi(0, x0); x < mini(S_->w, x0 + w); x++) if ((x + y) & 1) S_->px[y * S_->w + x] = (u8)c; }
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
static void ello(int cx, int cy, int rx, int ry, int c) {
  int n = 8 + (rx + ry) * 3; if (n > 400) n = 400;
  for (int i = 0; i < n; i++) { float a = TAU * i / n; pset(cx + (int)(cos_(a) * rx + (cos_(a) > 0 ? 0.5f : -0.5f)), cy + (int)(sin_(a) * ry + (sin_(a) > 0 ? 0.5f : -0.5f)), c); }
}
static void trif(int x0, int y0, int x1, int y1, int x2, int y2, int c) {
  int t;
  if (y1 < y0) { t = y0; y0 = y1; y1 = t; t = x0; x0 = x1; x1 = t; }
  if (y2 < y0) { t = y0; y0 = y2; y2 = t; t = x0; x0 = x2; x2 = t; }
  if (y2 < y1) { t = y1; y1 = y2; y2 = t; t = x1; x1 = x2; x2 = t; }
  if (y2 == y0) { hline(mini(x0, mini(x1, x2)), maxi(x0, maxi(x1, x2)), y0, c); return; }
  if (y2 - y0 > 600) return;
  for (int y = y0; y <= y2; y++) {
    float a = x0 + (float)(x2 - x0) * (y - y0) / (y2 - y0), b;
    if (y < y1) b = x0 + (float)(x1 - x0) * (y - y0) / maxi(1, y1 - y0); else b = (y2 == y1) ? x1 : x1 + (float)(x2 - x1) * (y - y1) / (y2 - y1);
    hline((int)(a + 0.5f), (int)(b + 0.5f), y, c);
  }
}
/* 3x5 font */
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
static int glyph(char ch) { if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32); if (ch == '{') return 64; for (int i = 0; FONT[i]; i++) if (FONT[i] == ch) return i; return 0; }
/* Text: the 3x5 glyphs are smoothed up to 6x10 with Scale2x, in an 8x12 cell. sc multiplies that (sc 2 = 16x24). */
static u8 (*MED__p)[65][10];
#define MED (*MED__p)
 static int medReady = 0;
static void build_med(void) {
  for (int gi = 0; gi < 65; gi++) {
    const char *g = gi < 64 ? GLY[gi] : "000111111010000";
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
#define CW 8   /* character advance at sc 1 */
#define LH 12  /* line height at sc 1 */
static int text(int x, int y, const char *s, int c, int sc) {
  if (!medReady) build_med();
  int x0 = x;
  for (; *s; s++) {
    if (*s == '\n') { y += LH * sc; x = x0; continue; }
    if (x > -CW * sc && x < RW_W) { const u8 *g = MED[glyph(*s)];
      for (int r = 0; r < 10; r++) { u8 m = g[r]; if (!m) continue; for (int k = 0; k < 6; k++) if (m & (1 << k)) { if (sc == 1) pset(x + k, y + r, c); else rectf(x + k * sc, y + r * sc, sc, sc, c); } } }
    x += CW * sc;
  }
  return x;
}
static int tw(const char *s, int sc) { int n = 0, m = 0; for (; *s; s++) { if (*s == '\n') { if (n > m) m = n; n = 0; } else n++; } if (n > m) m = n; return m * CW * sc - 2 * sc; }
static void texts(int x, int y, const char *s, int c, int sc) { text(x + sc, y + sc, s, INK, sc); text(x, y, s, c, sc); }
static void textc(int cx, int y, const char *s, int c, int sc, int shadow) { int x = cx - tw(s, sc) / 2; if (shadow) texts(x, y, s, c, sc); else text(x, y, s, c, sc); }
static void textr(int rx, int y, const char *s, int c, int sc) { text(rx - tw(s, sc), y, s, c, sc); }
/* word wrap: splits s into lines of at most maxc characters; returns the number of lines */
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
/* centred, wrapped text; returns the y below it */
static int textwc(int cx, int y, const char *s, int c, int maxc, int shadow) { char L[6][44]; int n = wrapt(s, maxc, L, 6); for (int i = 0; i < n; i++) textc(cx, y + i * LH, L[i], c, 1, shadow); return y + n * LH; }
static int textw(int x, int y, const char *s, int c, int maxc) { char L[6][44]; int n = wrapt(s, maxc, L, 6); for (int i = 0; i < n; i++) text(x, y + i * LH, L[i], c, 1); return y + n * LH; }

/* ================= small drawing helpers ================= */
static void blit16(int x, int y, const u8 *s) {
  for (int j = 0; j < 16; j++) { int yy = y + j; if ((unsigned)yy >= RW_H) continue; const u8 *row = s + j * 16; u8 *d = fb + yy * RW_W;
    for (int i = 0; i < 16; i++) { u8 v = row[i]; int xx = x + i; if (v != CLEAR && (unsigned)xx < RW_W) d[xx] = v; } }
}
static const char *STARBM = "0001000" "0011100" "1111111" "0111110" "0011100" "0110110" "0100010";
static void star7(int x, int y, int c) { for (int j = 0; j < 7; j++) for (int i = 0; i < 7; i++) if (STARBM[j * 7 + i] == '1') pset(x + i, y + j, c); }
static void star14(int x, int y, int c, int edge) {
  for (int j = 0; j < 7; j++) for (int i = 0; i < 7; i++) if (STARBM[j * 7 + i] == '1') rectf(x + i * 2, y + j * 2, 2, 2, c);
  if (edge >= 0) for (int j = 0; j < 7; j++) for (int i = 0; i < 7; i++) if (STARBM[j * 7 + i] == '1') {
    if (j == 0 || STARBM[(j - 1) * 7 + i] != '1') hline(x + i * 2, x + i * 2 + 1, y + j * 2 - 1, edge);
    if (j == 6 || STARBM[(j + 1) * 7 + i] != '1') hline(x + i * 2, x + i * 2 + 1, y + j * 2 + 2, edge); }
}


/* ================= table geometry ================= */
#define X0 20.f        /* felt (cushion noses) */
#define X1 300.f
#define Y0 46.f
#define Y1 186.f
#define XM 160.f
#define YM 116.f
#define BR 5.f         /* ball radius */
#define CM 15.f        /* corner mouth: how far from the corner each cushion starts */
#define SM 10.f        /* side mouth half width */
#define KITCH (X0 + 70.f)
#define FOOTX (X0 + 210.f)
#define PANY 201       /* bottom panel */
#define NSEG 6
static const float SEG[NSEG][4] = {
  { X0 + CM, Y0, XM - SM, Y0 }, { XM + SM, Y0, X1 - CM, Y0 },
  { X0 + CM, Y1, XM - SM, Y1 }, { XM + SM, Y1, X1 - CM, Y1 },
  { X0, Y0 + CM, X0, Y1 - CM }, { X1, Y0 + CM, X1, Y1 - CM } };
static const float POCK[6][2] = { { X0 - 4, Y0 - 4 }, { XM, Y0 - 6 }, { X1 + 4, Y0 - 4 }, { X0 - 4, Y1 + 4 }, { XM, Y1 + 6 }, { X1 + 4, Y1 + 4 } };
/* points to send a ball at for each pocket */
static const float PAIM[6][2] = { { X0 + 1, Y0 + 1 }, { XM, Y0 - 2 }, { X1 - 1, Y0 + 1 }, { X0 + 1, Y1 - 1 }, { XM, Y1 + 2 }, { X1 - 1, Y1 - 1 } };

/* ================= physics =================
 * Screen coordinates: x right, y down, z into the screen (the cloth is at +z under each ball).
 * Each ball has a velocity and a 3D spin. Sliding friction turns spin into motion, so follow,
 * draw and stun shots come out of the physics, and side spin changes the angle off a cushion. */
#define GPX 1089.f     /* gravity in px/s^2 (1 px is about 9 mm) */
#define MUS 0.2f       /* sliding friction */
#define ROLLD 60.f     /* rolling slowdown, px/s^2 */
#define ROLLK 0.06f    /* extra slowdown per px/s */
#define SPIND 18.f     /* side spin decay */
#define EBALL 0.94f
#define ERAIL 0.74f
#define MURAIL 0.25f
typedef struct { float x, y, vx, vy, wx, wy, wz; u8 on, mv, pad[2]; } Ball;
typedef struct { Ball b[16]; } Tab;
typedef struct { i8 first; u8 rail, npot, cuePot, eightPot, pad; u8 pot[16]; } Log;
static int liveT = 0, sndBudget = 0;
static float hitMax = 0;
static void snd(int s);
static void pot_fx(int b, float x, float y);

static void friction(Ball *b, float h) {
  float vcx = b->vx + b->wy * BR, vcy = b->vy - b->wx * BR, vc = hyp(vcx, vcy);
  if (vc > 0.5f) {
    float a = MUS * GPX, ax, ay;
    if (3.5f * a * h >= vc) { ax = -vcx / (3.5f * h); ay = -vcy / (3.5f * h); }
    else { ax = -a * vcx / vc; ay = -a * vcy / vc; }
    b->vx += ax * h; b->vy += ay * h; b->wx += -2.5f * ay / BR * h; b->wy += 2.5f * ax / BR * h;
  } else {
    float v = hyp(b->vx, b->vy), dec = (ROLLD + ROLLK * v) * h;
    if (v <= dec) { b->vx = b->vy = 0; } else { float k = (v - dec) / v; b->vx *= k; b->vy *= k; }
    b->wx = b->vy / BR; b->wy = -b->vx / BR;
  }
  if (b->wz > 0) { b->wz -= SPIND * h; if (b->wz < 0) b->wz = 0; } else if (b->wz < 0) { b->wz += SPIND * h; if (b->wz > 0) b->wz = 0; }
  if (fabs_(b->vx) + fabs_(b->vy) < 1.2f) {
    float vcx2 = b->vx + b->wy * BR, vcy2 = b->vy - b->wx * BR;
    if (fabs_(vcx2) + fabs_(vcy2) < 1.2f) { b->vx = b->vy = b->wx = b->wy = 0; b->wz = 0; b->mv = 0; }
  }
}
static void cushion(Ball *b, float nx, float ny) {
  float vn = b->vx * nx + b->vy * ny; if (vn >= 0) return;
  float Jn = -(1 + ERAIL) * vn, tx = ny, ty = -nx;
  float vct = b->vx * tx + b->vy * ty + b->wz * BR;
  float P = -vct / 3.5f, cap = MURAIL * Jn; if (P > cap) P = cap; if (P < -cap) P = -cap;
  b->vx += Jn * nx + P * tx; b->vy += Jn * ny + P * ty; b->wz += P * 2.5f / BR;
  b->wx *= 0.6f; b->wy *= 0.6f;
  if (liveT && sndBudget > 0 && -vn > 40) { snd(RSND_RAIL); sndBudget--; }
}
#ifdef RW_TEST
static long stepCount = 0, stepBalls = 0;
#endif
/* A float's bits as an int: positive floats keep their order, so these comparisons need no soft float. */
static int fbits(float x) { union { float f; i32 i; } u; u.f = x; return u.i; }
#define FAR_(d) ((fbits(d) & 0x7fffffff) >= 0x41200000)   /* |d| >= 10, one ball width */
static void tab_step(Tab *T, float h, Log *L) {
#ifdef RW_TEST
  stepCount++; for (int i = 0; i < 16; i++) stepBalls += T->b[i].on && T->b[i].mv;
#endif
  for (int i = 0; i < 16; i++) { Ball *b = &T->b[i]; if (!b->on || !b->mv) continue; friction(b, h); b->x += b->vx * h; b->y += b->vy * h; }
  for (int i = 0; i < 16; i++) { Ball *a = &T->b[i]; if (!a->on) continue;
    for (int j = i + 1; j < 16; j++) { Ball *c = &T->b[j]; if (!c->on || (!a->mv && !c->mv)) continue;
      float dx = c->x - a->x; if (FAR_(dx)) continue;
      float dy = c->y - a->y; if (FAR_(dy)) continue;
      float d2 = dx * dx + dy * dy;
      if (d2 >= 4 * BR * BR || d2 < 1e-6f) continue;
      float d = sqrt_(d2), nx = dx / d, ny = dy / d, rel = (a->vx - c->vx) * nx + (a->vy - c->vy) * ny;
      if (rel > 0) {
        float jn = (1 + EBALL) * 0.5f * rel;
        a->vx -= jn * nx; a->vy -= jn * ny; c->vx += jn * nx; c->vy += jn * ny; a->mv = c->mv = 1;
        if (i == 0 && L->first < 0) { L->first = (i8)j; if (liveT) hitMax = rel; }
        if (liveT && sndBudget > 0 && rel > 15) { snd(rel > 160 ? RSND_CLACK : RSND_SOFT); sndBudget--; }
      }
      float push = (2 * BR - d) * 0.5f + 0.01f; a->x -= push * nx; a->y -= push * ny; c->x += push * nx; c->y += push * ny;
    } }
  for (int i = 0; i < 16; i++) { Ball *b = &T->b[i]; if (!b->on || !b->mv) continue;
    /* a ball's width clear of every rail: 25..295 by 51..181 */
    int bx = fbits(b->x), by = fbits(b->y);
    if (bx >= 0x41c80000 && bx <= 0x43938000 && by >= 0x424c0000 && by <= 0x43350000) continue;
    for (int s = 0; s < NSEG; s++) {
      float ax = SEG[s][0], ay = SEG[s][1], ex = SEG[s][2] - ax, ey = SEG[s][3] - ay, l2 = ex * ex + ey * ey;
      float t = ((b->x - ax) * ex + (b->y - ay) * ey) / l2; t = clampf(t, 0, 1);
      float px = ax + ex * t, py = ay + ey * t, dx = b->x - px, dy = b->y - py, d2 = dx * dx + dy * dy;
      if (d2 >= BR * BR || d2 < 1e-6f) continue;
      float d = sqrt_(d2), nx = dx / d, ny = dy / d;
      b->x = px + nx * BR; b->y = py + ny * BR;
      if (b->vx * nx + b->vy * ny < 0) { cushion(b, nx, ny); if (L->first >= 0) L->rail = 1; }
    }
    if (b->x < X0 - 2 || b->x > X1 + 2 || b->y < Y0 - 2 || b->y > Y1 + 2) {
      b->on = 0; b->mv = 0;
      if (L->npot < 16) L->pot[L->npot++] = (u8)i;
      if (i == 0) L->cuePot = 1; if (i == 8) L->eightPot = 1;
      if (liveT) pot_fx(i, b->x, b->y);
    }
  }
}
static int tab_moving(const Tab *T) { for (int i = 0; i < 16; i++) if (T->b[i].on && T->b[i].mv) return 1; return 0; }
static float tab_maxv(const Tab *T) { float m = 0; for (int i = 0; i < 16; i++) if (T->b[i].on && T->b[i].mv) { float v = fabs_(T->b[i].vx) + fabs_(T->b[i].vy); if (v > m) m = v; } return m; }
/* advances the table by dt seconds in small steps */
static void tab_run(Tab *T, float dt, Log *L) {
  while (dt > 0 && tab_moving(T)) {
    float h = 1.f / 360; float v = tab_maxv(T); if (v < 300) h = 1.f / 240; if (v < 120) h = 1.f / 160;
    if (h > dt) h = dt; tab_step(T, h, L); dt -= h;
  }
}
/* runs a shot to the end (for the computer player's planning) */
static void tab_finish(Tab *T, Log *L) { float t = 0; while (tab_moving(T) && t < 14) { float v = tab_maxv(T), h = v > 300 ? 1.f / 300 : v > 100 ? 1.f / 200 : 1.f / 120; tab_step(T, h, L); t += h; } }
static void log_reset(Log *L) { memset(L, 0, sizeof *L); L->first = -1; }
/* hits the cue ball. ang: direction, pow 0..1, roll/side -1..1 of the cue's largest tip offset off (in ball radii) */
#define SIDESIGN (-1.f)
static void strike(Tab *T, float ang, float pow, float roll, float side, float off, float vmax) {
  Ball *c = &T->b[0]; float v0 = pow * vmax, a = ang - side * off * 0.05f, dx = cos_(a), dy = sin_(a);
  c->vx = v0 * dx; c->vy = v0 * dy;
  float s = 5.f * v0 * roll * off / (2.f * BR);
  c->wx = s * dy; c->wy = -s * dx; c->wz = SIDESIGN * 5.f * v0 * side * off / (2.f * BR); c->mv = 1;
}

/* ================= people, cues and the save ================= */
#define NOPP 8
#define NCUE 8
#define MAGIC 0x44574b52u  /* "RKWD" */
#define VER 1
typedef struct { const char *name, *animal, *venue, *quote; u8 kind, c0, c1, c2, race, K, spin, pad; float aimErr, powErr; } Opp;
static const Opp OPP[NOPP] = {
  { "MOSS", "TOAD", "LILY PAD DINER", "Ribbit. Mind the pockets, they're sticky.", 0, GRN0, GRN1, GRN2, 1, 5, 0, 0, 2.4f, .13f },
  { "HAZEL", "SQUIRREL", "ACORN TAVERN", "I saved my best shots all winter.", 1, MAR0, MAR1, MAR2, 1, 6, 0, 0, 1.7f, .10f },
  { "BARNABY", "BADGER", "BURROW LOUNGE", "Slow and steady clears the table.", 2, DGREY, GREY, LGREY, 2, 8, 1, 0, 1.25f, .08f },
  { "FENNEL", "FOX", "LANTERN HALL", "You won't see this one coming.", 3, ORA0, ORA1, ORA2, 2, 9, 1, 0, 0.95f, .07f },
  { "OLIVE", "OWL", "MOONLIT LOFT", "I read the angles all night long.", 4, PUR0, PUR1, PUR2, 2, 10, 1, 0, 0.72f, .06f },
  { "RUFUS", "BOAR", "STUMP SALOON", "I break hard. Real hard.", 5, WD0, WD1, WD2, 2, 11, 1, 0, 0.55f, .05f },
  { "SILKA", "HERON", "MARSH PAVILION", "Patience. Then one clean strike.", 6, BLU0, BLU1, BLU2, 3, 12, 1, 0, 0.40f, .04f },
  { "OLD GRIZZ", "BEAR", "THE HOLLOW CROWN", "Nobody takes the crown from me.", 7, BK0, BK1, BK2, 3, 14, 1, 0, 0.28f, .03f } };
typedef struct { const char *name; u16 price; u8 aim, pow, spin, touch; } Cue;
static const Cue CUES[NCUE] = { { "WILLOW TWIG", 0, 1, 1, 1, 1 }, { "BIRCH CUE", 120, 2, 1, 2, 1 }, { "MAPLE CUE", 300, 2, 2, 2, 2 },
  { "CHERRY CUE", 600, 3, 2, 3, 2 }, { "WALNUT CUE", 1000, 3, 3, 3, 3 }, { "HORNBEAM CUE", 1600, 4, 3, 4, 4 },
  { "IRONWOOD CUE", 2500, 4, 5, 4, 4 }, { "MOONBEAM CUE", 4000, 5, 5, 5, 5 } };
enum { MODE_NONE, MODE_CPU, MODE_2P, MODE_PRAC };
typedef struct {
  u32 magic; u16 ver, size;
  u32 coins, playT, pots, coinsTotal;
  u16 framesWon, framesLost, matchesWon, pure, bestRun, run;
  u8 beaten, cues, cue, mute, lowfx, started, venue, pad0;
  u8 mode, opp, race, turn, breaker, isBreak, bih, first;
  u8 score[2], grp[2];
  u8 bon[16];
  float bx[16], by[16];
  u32 rng;
} Save;
static Save SV;
static int dirty = 0;
static u32 grng(void) { u32 x = SV.rng ? SV.rng : 1; x ^= x << 13; x ^= x >> 17; x ^= x << 5; SV.rng = x; return x; }
static int grand(int n) { return n > 0 ? (int)((grng() >> 8) % (u32)n) : 0; }
static float gauss(void) { float s = 0; for (int i = 0; i < 4; i++) s += (grng() >> 8) * (1.f / 16777216.f); return (s - 2.f) * 1.732f; }
static int cstat(int k) { const Cue *c = &CUES[SV.cue < NCUE ? SV.cue : 0]; return k == 0 ? c->aim : k == 1 ? c->pow : k == 2 ? c->spin : c->touch; }
static float cue_vmax(void) { return 600.f + 60.f * (cstat(1) - 1); }
static float cue_off(void) { return 0.30f + 0.07f * (cstat(2) - 1); }
static float cue_guide(void) { static const float LEN[6] = { 0, 16, 26, 38, 54, 74 }; return LEN[cstat(0)]; }
static float cue_sweep(void) { return 0.95f + 0.16f * (cstat(3) - 1); }   /* seconds for the strike needle to cross */
static float cue_err(void) { return (3.0f - 0.4f * (cstat(3) - 1)) * D2R; } /* aim error at the edge of the strike bar */
#define PURE 0.12f

/* ================= sound queue ================= */
static int sndq[16], sndh = 0, sndt = 0;
static void snd(int s) { int n = (sndt + 1) & 15; if (n == sndh) return; sndq[sndt] = s; sndt = n; }
int rw_next_sound(void) { if (sndh == sndt) return RSND_NONE; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return SV.mute ? RSND_NONE : s; }

/* ================= the live table ================= */
static Tab TB; static Log LG;
typedef struct { float x, y, tx, ty, t; u8 b, on, pad[2]; } PotFx;
static PotFx (*pfx__p)[16];
#define pfx (*pfx__p)

static void pot_fx(int b, float x, float y) {
  int best = 0; float bd = 1e9f; for (int p = 0; p < 6; p++) { float d = hyp(POCK[p][0] - x, POCK[p][1] - y); if (d < bd) { bd = d; best = p; } }
  for (int i = 0; i < 16; i++) if (!pfx[i].on) { PotFx *f = &pfx[i]; f->on = 1; f->b = (u8)b; f->x = x; f->y = y; f->tx = POCK[best][0]; f->ty = POCK[best][1]; f->t = 0; break; }
  snd(RSND_POCKET);
}
static int grp_of(int b) { return b >= 1 && b <= 7 ? 1 : b >= 9 ? 2 : 0; }
static int group_left(const Tab *T, int g) { int n = 0; for (int i = 1; i < 16; i++) if (T->b[i].on && grp_of(i) == g) n++; return n; }
static int spot_free(const Tab *T, float x, float y, int skip) {
  if (x < X0 + BR || x > X1 - BR || y < Y0 + BR || y > Y1 - BR) return 0;
  for (int i = 0; i < 16; i++) if (i != skip && T->b[i].on && hyp(T->b[i].x - x, T->b[i].y - y) < 2 * BR + 0.5f) return 0;
  return 1;
}
static void place_ball(Tab *T, int b, float x, float y) {
  for (int k = 0; k < 200; k++) { float xx = x + (k & 1 ? 1 : -1) * (k / 2) * 2.f; if (xx > X1 - BR) xx = X1 - BR - (xx - (X1 - BR)); if (spot_free(T, xx, y, b)) { x = xx; break; } }
  Ball *B = &T->b[b]; memset(B, 0, sizeof *B); B->x = x; B->y = y; B->on = 1;
}
static void rack(Tab *T) {
  memset(T, 0, sizeof *T);
  u8 sol[7], str[7]; for (int i = 0; i < 7; i++) { sol[i] = (u8)(i + 1); str[i] = (u8)(i + 9); }
  for (int i = 6; i > 0; i--) { int j = grand(i + 1); u8 t = sol[i]; sol[i] = sol[j]; sol[j] = t; j = grand(i + 1); t = str[i]; str[i] = str[j]; str[j] = t; }
  u8 slot[15]; int flip = grand(2);
  slot[4] = 8; slot[10] = flip ? sol[0] : str[0]; slot[14] = flip ? str[0] : sol[0];
  u8 rest[12]; int n = 0; for (int i = 1; i < 7; i++) { rest[n++] = sol[i]; rest[n++] = str[i]; }
  for (int i = 11; i > 0; i--) { int j = grand(i + 1); u8 t = rest[i]; rest[i] = rest[j]; rest[j] = t; }
  n = 0; for (int s = 0; s < 15; s++) if (s != 4 && s != 10 && s != 14) slot[s] = rest[n++];
  int s = 0;
  for (int k = 0; k < 5; k++) for (int i = 0; i <= k; i++, s++) { Ball *b = &T->b[slot[s]]; b->on = 1; b->x = FOOTX + k * (2 * BR * 0.8660254f + 0.06f); b->y = YM + (i - k * 0.5f) * (2 * BR + 0.06f); }
  T->b[0].on = 1; T->b[0].x = X0 + 45; T->b[0].y = YM;
}

/* ================= rules ================= */
enum { WHY_NONE, WHY_SCRATCH, WHY_NOHIT, WHY_WRONG, WHY_NORAIL };
static const char *WHY_TEXT[5] = { "", "THE CUE BALL WENT IN", "NO BALL WAS HIT", "WRONG BALL HIT FIRST", "NO BALL REACHED A RAIL" };
typedef struct { u8 foul, why, cont, win, lose, assign, respot, own; } Judge;
static void judge(const Log *L, int g, int cleared, int isBreak, int prac, Judge *J) {
  memset(J, 0, sizeof *J);
  if (L->cuePot) J->foul = WHY_SCRATCH;
  else if (L->first < 0) J->foul = WHY_NOHIT;
  else if (!isBreak && !prac) {
    int f = L->first;
    if (g) { if (cleared ? f != 8 : grp_of(f) != g) J->foul = WHY_WRONG; }
    else if (f == 8) J->foul = WHY_WRONG;
  }
  int nonCue = 0; for (int i = 0; i < L->npot; i++) if (L->pot[i]) nonCue++;
  if (!J->foul && !isBreak && !prac && !nonCue && !L->rail) J->foul = WHY_NORAIL;
  J->why = J->foul;
  if (L->eightPot) {
    if (isBreak) J->respot = 1;
    else if (prac) { J->respot = 1; }
    else if (cleared && !J->foul) J->win = 1;
    else J->lose = 1;
  }
  int ng = g;
  if (!g && !isBreak && !prac && !J->foul && !J->lose) for (int i = 0; i < L->npot; i++) { int b = L->pot[i]; if (grp_of(b)) { ng = grp_of(b); J->assign = (u8)ng; break; } }
  for (int i = 0; i < L->npot; i++) { int b = L->pot[i]; if (b == 0 || b == 8) continue; if (prac || (ng ? grp_of(b) == ng : isBreak)) J->own++; }
  J->cont = !J->foul && !J->win && !J->lose && (J->own > 0 || prac);
  if (prac) J->cont = 1;
}
/* which balls the shooter may hit first */
static u16 legal_mask(const Tab *T, int g) {
  u16 m = 0;
  for (int b = 1; b < 16; b++) if (T->b[b].on && b != 8 && (!g || grp_of(b) == g)) m |= (u16)(1 << b);
  if (!m && T->b[8].on) m = 1 << 8;
  return m;
}

/* ================= shot finding (computer player and helpers) ================= */
static int path_clear(const Tab *T, float ax, float ay, float bx, float by, int s1, int s2, float rad) {
  float ex = bx - ax, ey = by - ay, l2 = ex * ex + ey * ey; if (l2 < 1e-4f) return 1;
  for (int i = 0; i < 16; i++) { if (i == s1 || i == s2 || !T->b[i].on) continue;
    float t = ((T->b[i].x - ax) * ex + (T->b[i].y - ay) * ey) / l2; t = clampf(t, 0, 1);
    if (hyp(ax + ex * t - T->b[i].x, ay + ey * t - T->b[i].y) < rad) return 0; }
  return 1;
}
typedef struct { float ang, ease, d1, d2, cosc; u8 ball, pocket, pad[2]; } Geo;
static int geo_shots(const Tab *T, u16 mask, float cx, float cy, Geo *out, int max) {
  int n = 0;
  for (int b = 1; b < 16; b++) { if (!(mask & (1 << b)) || !T->b[b].on) continue;
    float tx = T->b[b].x, ty = T->b[b].y;
    for (int p = 0; p < 6; p++) {
      float px = PAIM[p][0], py = PAIM[p][1], dx = px - tx, dy = py - ty, d2 = hyp(dx, dy); if (d2 < 1) continue;
      float ux = dx / d2, uy = dy / d2;
      if ((p == 1 || p == 4) && fabs_(uy) < 0.45f) continue;
      float gx = tx - ux * 2 * BR, gy = ty - uy * 2 * BR;
      if (gx < X0 + BR - 0.5f || gx > X1 - BR + 0.5f || gy < Y0 + BR - 0.5f || gy > Y1 - BR + 0.5f) continue;
      float ax = gx - cx, ay = gy - cy, d1 = hyp(ax, ay); if (d1 < 2) continue;
      float cosc = (ax * ux + ay * uy) / d1; if (cosc < 0.26f) continue;
      if (!path_clear(T, cx, cy, gx, gy, 0, b, 2 * BR - 0.4f)) continue;
      if (!path_clear(T, tx, ty, px, py, 0, b, 2 * BR - 0.4f)) continue;
      float ease = cosc * cosc * 300.f / (300.f + d1 + 1.6f * d2);
      Geo g; g.ang = atan2_(ay, ax); g.ease = ease; g.d1 = d1; g.d2 = d2; g.cosc = cosc; g.ball = (u8)b; g.pocket = (u8)p;
      int k; if (n < max) k = n++; else { if (out[max - 1].ease >= ease) continue; k = max - 1; }
      out[k] = g; while (k > 0 && out[k - 1].ease < out[k].ease) { Geo t = out[k]; out[k] = out[k - 1]; out[k - 1] = t; k--; }
    } }
  return n;
}
/* how good the position is for whoever shoots next with group g: 0 (nothing) up to about 1.3 */
static float posq(const Tab *T, int g) {
  if (!T->b[0].on) return 0.6f;
  Geo G[2]; int n = geo_shots(T, legal_mask(T, g), T->b[0].x, T->b[0].y, G, 2);
  return n == 0 ? 0 : G[0].ease + (n > 1 ? 0.3f * G[1].ease : 0);
}
/* best place for the cue ball with ball in hand */
static void best_place(const Tab *T0, int g, int kitchen, float *ox, float *oy) {
  static Tab T; T = *T0; float best = -1, bx = X0 + 45, by = YM;
  for (int j = 0; j < 7; j++) for (int i = 0; i < 13; i++) {
    float x = X0 + 12 + i * (kitchen ? (KITCH - X0 - 12) / 12.f : 256.f / 12.f), y = Y0 + 12 + j * (116.f / 6.f);
    if (!spot_free(&T, x, y, 0)) continue;
    T.b[0].x = x; T.b[0].y = y; T.b[0].on = 1;
    float q = posq(&T, g) + (kitchen ? 0 : 0.001f * (y - Y0));
    if (q > best) { best = q; bx = x; by = y; }
  }
  if (!spot_free(T0, bx, by, 0)) { bx = X0 + 45; by = YM; for (int k = 0; k < 40 && !spot_free(T0, bx, by, 0); k++) by += (k & 1 ? k : -k) * 3.f; }
  *ox = bx; *oy = by;
}

/* ================= game state (not saved: rebuilt on load) ================= */
enum { SC_TITLE, SC_LADDER, SC_SHOP, SC_HELP, SC_INTRO, SC_GAME, SC_PAUSE, SC_FRAME, SC_MATCH };
enum { PH_PLACEX, PH_PLACEY, PH_AIM, PH_ROLL, PH_SIDE, PH_POWER, PH_STRIKE, PH_RUN, PH_AI, PH_MSG };
static float T = 0;
static int scene = SC_TITLE, sel = 0, helpFrom = SC_TITLE, helpPage = 0, ph = PH_AIM, kitchen = 0;
static float aim = 0, roll = 0, side = 0, powv = 0, powT = 0, needle = -1, needleT = 0, lastE = 0, lastPow = 0;
static int shooter = 0, shotG = 0, shotCleared = 0, shotBreak = 0, shotHuman = 0;
static char msg1[24], msg2[48], msg3[48]; static float msgT = 0;
static int frameWinner = 0, matchOver = 0, newUnlock = 0; static const char *frameWhy = ""; static u32 frameCoins = 0, matchCoins = 0;
static int ladderPick = 0;
typedef struct { float x, y, t; char s[16]; u8 c, on, pad[2]; } Pop;
static Pop pops[4];
static void popup(float x, float y, const char *s, int c) {
  int k = 0; for (int i = 0; i < 4; i++) if (!pops[i].on) { k = i; break; }
  Pop *p = &pops[k]; p->on = 1; p->x = x; p->y = y; p->t = 0; p->c = (u8)c; int i = 0; for (; s[i] && i < 15; i++) p->s[i] = s[i]; p->s[i] = 0;
}
static int prac(void) { return SV.mode == MODE_PRAC; }
static int cpu_turn(void) { return SV.mode == MODE_CPU && SV.turn == 1; }
static int fmMode = MODE_NONE;
static int cur_mode(void) { return (scene == SC_FRAME || scene == SC_MATCH) ? fmMode : SV.mode; }
static const char *pname(int p) {
  int md = cur_mode();
  if (md == MODE_2P) return p ? "PLAYER 2" : "PLAYER 1";
  if (p == 0) return "JUNE";
  return md == MODE_CPU ? OPP[SV.opp < NOPP ? SV.opp : 0].name : "PRACTICE";
}
static int venue(void) { return cur_mode() == MODE_CPU ? SV.opp % NOPP : SV.venue % NOPP; }
static void sync_save(void) {
  for (int i = 0; i < 16; i++) { SV.bon[i] = TB.b[i].on; SV.bx[i] = TB.b[i].x; SV.by[i] = TB.b[i].y; }
  dirty = 1;
}
static void restore_table(void) {
  memset(&TB, 0, sizeof TB);
  for (int i = 0; i < 16; i++) { TB.b[i].on = SV.bon[i] ? 1 : 0; TB.b[i].x = SV.bx[i]; TB.b[i].y = SV.by[i]; }
}
static float ang_to(int b) { return atan2_(TB.b[b].y - TB.b[0].y, TB.b[b].x - TB.b[0].x); }
static void aim_default(void) {
  u16 m = legal_mask(&TB, prac() ? 0 : SV.grp[SV.turn]); float bd = 1e9f; int bb = -1;
  if (SV.isBreak) { aim = atan2_(YM - TB.b[0].y, FOOTX - TB.b[0].x); return; }
  for (int b = 1; b < 16; b++) if (m & (1 << b)) { float d = hyp(TB.b[b].x - TB.b[0].x, TB.b[b].y - TB.b[0].y); if (d < bd) { bd = d; bb = b; } }
  if (bb > 0) aim = ang_to(bb);
}
static void aim_next(void) {
  u16 m = legal_mask(&TB, prac() ? 0 : SV.grp[SV.turn]); float bd = 1e9f; int bb = -1;
  for (int b = 1; b < 16; b++) if (m & (1 << b)) { float d = wrap(ang_to(b) - aim - 0.02f); if (d < 0) d += TAU; if (d < bd) { bd = d; bb = b; } }
  if (bb > 0) { aim = ang_to(bb); snd(RSND_TICK); }
}

/* ================= the computer player ================= */
typedef struct { float ang, pow, roll, side, ease; } Shot;
#define MAXC 96
#define AIVMAX 720.f
#define AIOFF 0.45f
static Shot (*aiC__p)[MAXC];
#define aiC (*aiC__p)
static Shot aiBest;
static Shot aiFinal;
 static int aiN = 0, aiI = 0, aiStage = 0; static float aiBestV = -1e9f, aiT = 0, aiE = 0, aiAim0 = 0;
static float aiEase = 0;
static void ai_add(float ang, float pow, float r) { if (aiN < MAXC) { Shot *s = &aiC[aiN++]; s->ang = ang; s->pow = clampf(pow, 0.08f, 1); s->roll = r; s->side = 0; s->ease = aiEase; } }
static void ai_start(void) {
  const Opp *o = &OPP[SV.opp % NOPP]; aiN = aiI = 0; aiBestV = -1e9f; aiStage = 0; aiT = 0; aiAim0 = aim;
  Ball *c = &TB.b[0];
  if (SV.bih) { float x, y; best_place(&TB, SV.grp[1], SV.bih == 2, &x, &y); if (SV.isBreak) { x = X0 + 45; y = YM + (float)(grand(41) - 20); }
    memset(c, 0, sizeof *c); c->x = x; c->y = y; c->on = 1; }
  if (SV.isBreak) { aiBest.ang = atan2_(YM - c->y, FOOTX - c->x); aiBest.pow = 1; aiBest.roll = 0.2f; aiBest.side = 0; aiBestV = 0; return; }
  u16 mask = legal_mask(&TB, SV.grp[1]); Geo G[16]; int K = o->K > 16 ? 16 : o->K;
  int n = geo_shots(&TB, mask, c->x, c->y, G, K);
  for (int i = 0; i < n; i++) {
    aiEase = G[i].ease;
    float vobj = sqrt_(2 * 150 * (G[i].d2 + 30)), vc = vobj / maxf(G[i].cosc, 0.3f), v = sqrt_(vc * vc + 2 * 170 * G[i].d1), p = v / AIVMAX;
    ai_add(G[i].ang, p, 0); ai_add(G[i].ang, p * 1.4f, 0);
    if (o->spin) { ai_add(G[i].ang, p * 1.15f, 0.7f); ai_add(G[i].ang, p * 1.25f, -0.7f); }
  }
  aiEase = 0;
  if (aiN < 8) {
    for (int b = 1; b < 16; b++) if (mask & (1 << b)) { float a = ang_to(b); ai_add(a, 0.3f, 0); ai_add(a, 0.55f, 0); ai_add(a + 0.03f, 0.45f, 0); ai_add(a - 0.03f, 0.45f, 0); }
    for (int k = 0; k < 24; k++) ai_add(TAU * k / 24, 0.5f, 0);
  }
}
static void ai_eval(const Shot *s) {
  static Tab S; S = TB; Log L; log_reset(&L);
  int g = SV.grp[1], cleared = g && !group_left(&TB, g);
  strike(&S, s->ang, s->pow, s->roll, s->side, AIOFF, AIVMAX); tab_finish(&S, &L);
  Judge J; judge(&L, g, cleared, 0, 0, &J); float v;
  if (J.lose) v = -3000; else if (J.win) v = 3000; else if (J.foul) v = -600;
  else { int ng = J.assign ? J.assign : g;
    if (J.cont) v = 300 + 80.f * J.own + 220.f * posq(&S, ng) + 300.f * s->ease;
    else v = -60 - 240.f * posq(&S, ng ? 3 - ng : 0); }
  if (v > aiBestV) { aiBestV = v; aiBest = *s; }
}
static void fire(float ang, float pow, float r, float s, float off, float vmax, int human);
static void ai_update(u32 pr, float dt) {
  const Opp *o = &OPP[SV.opp % NOPP];
  if (aiStage == 0) {
    for (int k = 0; k < 3 && aiI < aiN; k++) ai_eval(&aiC[aiI++]);
    aiT += dt;
    if (aiI >= aiN && aiT > 0.5f) {
      aiFinal = aiBest; float err = gauss() * o->aimErr; if (SV.isBreak) err *= 0.5f;
      aiFinal.ang += err * D2R; aiFinal.pow = clampf(aiFinal.pow * (1 + gauss() * o->powErr), 0.08f, 1);
      aiE = clampf(err / 3.f, -0.98f, 0.98f); aiStage = 1; aiT = 0; aiAim0 = aim;
      powv = 0; needle = -1; roll = side = 0;
    }
    return;
  }
  aiT += dt;
  if (pr & (RW_PLAY | RW_CENTER)) aiT += 10;
  float d = wrap(aiFinal.ang - aiAim0);
  float u = clampf(aiT / 0.7f, 0, 1); aim = aiAim0 + d * (u * u * (3 - 2 * u));
  float u2 = clampf((aiT - 0.8f) / 0.3f, 0, 1); roll = aiFinal.roll * u2; side = aiFinal.side * u2;
  float u3 = clampf((aiT - 1.2f) / 0.7f, 0, 1); powv = aiFinal.pow * u3;
  float u4 = clampf((aiT - 2.0f) / 0.45f, 0, 1); needle = -1 + (aiE + 1) * u4;
  if (aiT > 2.6f) { lastE = aiE; fire(aiFinal.ang, aiFinal.pow, aiFinal.roll, aiFinal.side, AIOFF, AIVMAX, 0); }
}

/* ================= turns and shots ================= */
static void begin_turn(void) {
  roll = side = 0; powv = 0; needle = -1; ph = PH_AIM;
  if (!TB.b[0].on) { if (!SV.bih) SV.bih = 1; }
  if (cpu_turn()) { ph = PH_AI; ai_start(); return; }
  if (SV.bih) {
    float x, y; kitchen = SV.bih == 2;
    if (SV.isBreak) { x = X0 + 45; y = YM; } else best_place(&TB, prac() ? 0 : SV.grp[SV.turn], kitchen, &x, &y);
    Ball *c = &TB.b[0]; memset(c, 0, sizeof *c); c->x = x; c->y = y; c->on = 1; ph = PH_PLACEX;
  }
  aim_default();
}
static void begin_frame(void) {
  rack(&TB); SV.isBreak = 1; SV.bih = 2; SV.grp[0] = SV.grp[1] = 0; SV.turn = SV.breaker; memset(pfx, 0, sizeof pfx); memset(pops, 0, sizeof pops);
  sync_save(); begin_turn();
}
static void start_match(int mode, int opp) {
  SV.mode = (u8)mode; SV.opp = (u8)opp; SV.score[0] = SV.score[1] = 0; SV.breaker = 0;
  SV.race = mode == MODE_CPU ? OPP[opp].race : mode == MODE_2P ? 2 : 0;
  if (mode != MODE_CPU) SV.venue = (u8)grand(NOPP);
  begin_frame(); scene = mode == MODE_PRAC ? SC_GAME : SC_INTRO;
}
static void show_msg(const char *a, const char *b, const char *c) {
  msg1[0] = msg2[0] = msg3[0] = 0; scat(msg1, a); scat(msg2, b ? b : ""); scat(msg3, c ? c : ""); msgT = 1.8f; ph = PH_MSG;
}
static void fire(float ang, float pow, float r, float s, float off, float vmax, int human) {
  shooter = SV.turn; shotG = prac() ? 0 : SV.grp[shooter]; shotCleared = shotG && !group_left(&TB, shotG); shotBreak = SV.isBreak; shotHuman = human;
  log_reset(&LG); hitMax = 0; strike(&TB, ang, pow, r, s, off, shotBreak ? vmax * 1.3f : vmax); SV.bih = 0; ph = PH_RUN; lastPow = pow; snd(RSND_CUE);
}
static void fire_human(void) {
  float e = needle, err, pw = maxf(powv, 0.04f);
  if (e > 1.0f) { err = gauss() * 5.f * D2R; pw *= 0.35f; popup(TB.b[0].x, TB.b[0].y - 12, "MISCUE", RED2); snd(RSND_MISCUE); }
  else if (fabs_(e) <= PURE) { err = 0; popup(TB.b[0].x, TB.b[0].y - 12, "PURE!", GRN2); snd(RSND_PURE);
    if (SV.mode != MODE_2P) { SV.pure++; SV.coins += SV.mode == MODE_CPU ? 3 : 1; SV.coinsTotal += 3; } }
  else { err = signf(e) * (fabs_(e) - PURE) / (1 - PURE) * cue_err(); pw *= 1 - 0.08f * fabs_(e); popup(TB.b[0].x, TB.b[0].y - 12, fabs_(e) < 0.45f ? "GOOD" : e < 0 ? "EARLY" : "LATE", fabs_(e) < 0.45f ? YEL2 : ORA2); }
  lastE = e; fire(aim + err, pw, roll, side, cue_off(), cue_vmax(), 1);
}
static void end_frame(void);
static void end_shot(void) {
  Judge J; judge(&LG, shotG, shotCleared, shotBreak, prac(), &J);
  SV.isBreak = 0;
  int other = 1 - shooter;
  if (J.respot) { TB.b[8].on = 0; place_ball(&TB, 8, FOOTX, YM); }
  if (J.own && shotHuman && SV.mode == MODE_CPU) { SV.pots += J.own; SV.coins += 2u * J.own; SV.coinsTotal += 2u * J.own; }
  if (shotHuman && SV.mode != MODE_2P) { if (J.own && !J.foul) { SV.run += J.own; if (SV.run > SV.bestRun) SV.bestRun = SV.run; } else SV.run = 0; }
  if (J.own > 1) { char b[16] = "x"; sputi(b, J.own, 0); scat(b, " POTS"); popup(TB.b[0].x, TB.b[0].y - 22, b, YEL2); }
  if (J.win || J.lose) { frameWinner = J.win ? shooter : other; frameWhy = J.win ? "SANK THE 8 BALL" : J.foul ? "THE 8 WENT IN ON A FOUL" : "THE 8 WENT IN TOO EARLY"; end_frame(); return; }
  char b2[48];
  if (prac()) {
    int left = 0; for (int i = 1; i < 16; i++) if (TB.b[i].on) left++;
    if (J.respot && left > 1) popup(FOOTX, YM - 14, "8 BACK ON SPOT", LGREY);
    if (!left || (left == 1 && TB.b[8].on && J.respot)) { SV.coins += 10; SV.coinsTotal += 10; rack(&TB); SV.isBreak = 1; SV.bih = 2; sync_save(); show_msg("RACK CLEARED!", "+10 COINS", "A NEW RACK IS SET UP"); snd(RSND_WINFRAME); return; }
    if (J.foul) { SV.bih = 1; sync_save(); show_msg("FOUL", WHY_TEXT[J.why], "BALL IN HAND"); snd(RSND_FOUL); return; }
    sync_save(); begin_turn(); return;
  }
  if (J.assign) { SV.grp[shooter] = J.assign; SV.grp[other] = (u8)(3 - J.assign); snd(RSND_GROUP); }
  if (J.foul) {
    SV.bih = 1; SV.turn = (u8)other; sync_save();
    b2[0] = 0; scat(b2, "BALL IN HAND FOR "); scat(b2, pname(other));
    show_msg("FOUL", WHY_TEXT[J.why], b2); snd(RSND_FOUL); return;
  }
  if (J.assign) {
    b2[0] = 0; scat(b2, pname(shooter)); scat(b2, J.assign == 1 ? " HAS SOLIDS" : " HAS STRIPES");
    if (!J.cont) SV.turn = (u8)other;
    sync_save(); show_msg(J.assign == 1 ? "SOLIDS" : "STRIPES", b2, J.cont ? "SHOOT AGAIN" : 0); return;
  }
  if (!J.cont) { SV.turn = (u8)other; sync_save(); b2[0] = 0; scat(b2, pname(other)); scat(b2, "'S TURN"); if (other == 0 && SV.mode == MODE_CPU) { b2[0] = 0; scat(b2, "YOUR TURN"); }
    if (SV.mode == MODE_CPU || SV.mode == MODE_2P) { snd(RSND_TURN); show_msg(b2, 0, 0); msgT = 1.0f; return; } }
  sync_save(); begin_turn();
}
static void end_frame(void) {
  int w = frameWinner; const Opp *o = &OPP[SV.opp % NOPP];
  frameCoins = 0; matchCoins = 0; newUnlock = 0;
  SV.score[w]++;
  if (SV.mode == MODE_CPU) { if (w == 0) { frameCoins = 30u + 15u * SV.opp; SV.framesWon++; } else { frameCoins = 8; SV.framesLost++; } }
  matchOver = SV.score[w] >= SV.race;
  if (matchOver && SV.mode == MODE_CPU && w == 0) {
    matchCoins = 60u + 40u * SV.opp; SV.matchesWon++;
    if (SV.opp == SV.beaten && SV.beaten < NOPP) { SV.beaten++; matchCoins *= 2; newUnlock = 1; }
  }
  (void)o;
  SV.coins += frameCoins + matchCoins; SV.coinsTotal += frameCoins + matchCoins;
  SV.breaker = (u8)(1 - SV.breaker);
  fmMode = SV.mode; scene = SC_FRAME;
  snd(w == 0 || fmMode == MODE_2P ? RSND_WINFRAME : RSND_LOSEFRAME);
  if (matchOver) { SV.mode = MODE_NONE; ladderPick = SV.opp; }
  else { rack(&TB); SV.isBreak = 1; SV.bih = 2; SV.grp[0] = SV.grp[1] = 0; SV.turn = SV.breaker; }
  sync_save();
}

/* ================= art ================= */
static const u8 RAMPB[8][3] = { { BW0, BW1, BW2 }, { YEL0, YEL1, YEL2 }, { BLU0, BLU1, BLU2 }, { RED0, RED1, RED2 }, { PUR0, PUR1, PUR2 },
  { ORA0, ORA1, ORA2 }, { GRN0, GRN1, GRN2 }, { MAR0, MAR1, MAR2 } };
static u8 (*BSPR__p)[16][121];
#define BSPR (*BSPR__p)

static u8 (*TEXM__p)[256];
#define TEXM (*TEXM__p)

static void build_art(void) {
  for (int b = 0; b < 16; b++) for (int j = 0; j < 11; j++) for (int i = 0; i < 11; i++) {
    float dx = i - 5.f, dy = j - 5.f, d2 = dx * dx + dy * dy; u8 *p = &BSPR[b][j * 11 + i];
    if (d2 > 30.5f) { *p = CLEAR; continue; }
    float nx = dx / 5.6f, ny = dy / 5.6f, nz = sqrt_(maxf(0, 1 - nx * nx - ny * ny)), lam = -0.45f * nx - 0.55f * ny + 0.70f * nz;
    int lv = lam > 0.78f ? 2 : lam > 0.32f ? 1 : 0;
    const u8 *ramp;
    if (b == 0) ramp = RAMPB[0];
    else if (b == 8) { static const u8 K[3] = { BK0, BK1, BK2 }; ramp = K; }
    else if (b < 8) ramp = RAMPB[b];
    else ramp = fabs_(ny) < 0.44f ? RAMPB[b - 8] : RAMPB[0];
    u8 c = ramp[lv];
    if (b != 0 && (b <= 8) && d2 <= 2.2f) c = d2 < 1 ? BW2 : BW1;   /* the number spot */
    if (dx == -2 && dy == -2) c = BW2;                                  /* shine */
    *p = c;
  }
  for (int i = 0; i < 256; i++) { float h = hash2(i & 15, i >> 4); TEXM[i] = (u8)(h < 0.07f ? 1 : h > 0.93f ? 2 : 0); }
}
static void blit11(int x, int y, const u8 *s) {
  for (int j = 0; j < 11; j++) { int yy = y + j; if ((unsigned)yy >= RW_H) continue; u8 *d = fb + yy * RW_W;
    for (int i = 0; i < 11; i++) { u8 v = s[j * 11 + i]; int xx = x + i; if (v != CLEAR && (unsigned)xx < RW_W) d[xx] = v; } }
}
static void draw_ball(float x, float y, int b) { blit11((int)floor_(x + 0.5f) - 5, (int)floor_(y + 0.5f) - 5, BSPR[b]); }
/* a smaller ball for lists: radius 3 */
static void mini_ball(int x, int y, int b, int dim) {
  if (dim) { ello(x, y, 3, 3, DGREY); return; }
  int c = b == 8 ? BK1 : b == 0 ? BW1 : RAMPB[b > 8 ? b - 8 : b][1];
  circf(x, y, 3, c);
  if (b > 8) { hline(x - 2, x + 2, y - 3, BW1); hline(x - 2, x + 2, y + 3, BW1); hline(x - 1, x + 1, y - 2, BW1); hline(x - 1, x + 1, y + 2, BW1); }
  pset(x - 1, y - 1, BW2);
}
static void dline(float x0, float y0, float x1, float y1, int c, int gap) {
  float dx = x1 - x0, dy = y1 - y0, L = hyp(dx, dy); int n = (int)L; if (n > 600) n = 600;
  for (int i = 0; i <= n; i++) if (!gap || ((i + (int)(T * 20)) % (gap * 2)) < gap) pset((int)(x0 + dx * i / maxf(L, 1) + 0.5f), (int)(y0 + dy * i / maxf(L, 1) + 0.5f), c);
}
static void draw_table(int v) {
  int fd = FELT(v, 0), fm = FELT(v, 1), fl = FELT(v, 2);
  rectf(0, 32, 320, 169, INK);
  /* wood rails with grain */
  rectf(6, 32, 308, 169, WD1);
  for (int y = 33; y < 200; y++) { int k = (y * 37) % 11; if (k < 2) ditherh(7, 312, y, WD1, WD2, 4 + k * 2); else if (k == 6) ditherh(7, 312, y, WD1, WD0, 3); }
  recto(6, 32, 308, 169, WD0); hline(7, 312, 33, WD3); hline(7, 312, 199, WD0);
  /* diamonds */
  for (int k = 1; k < 8; k++) { if (k == 4) continue; int x = (int)(X0 + 35 * k); rectf(x - 1, 38, 3, 2, LGREY); rectf(x - 1, 193, 3, 2, LGREY); }
  for (int k = 1; k < 4; k++) { int y = (int)(Y0 + 35 * k); rectf(11, y - 1, 2, 3, LGREY); rectf(307, y - 1, 2, 3, LGREY); }
  /* pocket throats, felt, cushions */
  rectf((int)X0 - 5, (int)Y0 - 5, 290, 150, INK);
  rectf((int)X0, (int)Y0, 280, 140, fm);
  for (int y = (int)Y0; y < (int)Y1; y++) { u8 *p = fb + y * RW_W; const u8 *m = TEXM + (y & 15) * 16;
    for (int x = (int)X0; x < (int)X1; x++) { u8 t = m[x & 15]; if (t) p[x] = (u8)(t == 1 ? fl : fd); } }
  for (int s = 0; s < NSEG; s++) {
    int ax = (int)SEG[s][0], ay = (int)SEG[s][1], bx = (int)SEG[s][2], by = (int)SEG[s][3];
    if (ay == by) { int o = ay < YM ? -5 : 5, side = (ax > XM - 1 && ax < XM + SM + 1) || (bx > XM - SM - 1 && bx < XM + 1);
      int sa = side && ax > XM - 1 ? 3 : 5, sb = side && bx < XM + 1 ? 3 : 5;
      for (int k = 0; k < 5; k++) { int yy = ay + (o < 0 ? -1 - k : k); int xa = ax - (sa * (k + 1)) / 5, xb = bx + (sb * (k + 1)) / 5; hline(xa, xb, yy, k == 0 ? fl : fd); } }
    else { int o = ax < XM ? -5 : 5;
      for (int k = 0; k < 5; k++) { int xx = ax + (o < 0 ? -1 - k : k); int ya = ay - (k + 1), yb = by + (k + 1); for (int y = ya; y <= yb; y++) pset(xx, y, k == 0 ? fl : fd); } }
  }
  for (int p = 0; p < 6; p++) { circf((int)POCK[p][0], (int)POCK[p][1], p == 1 || p == 4 ? 8 : 9, WD0); circf((int)POCK[p][0], (int)POCK[p][1], p == 1 || p == 4 ? 7 : 8, INK); }
  /* head string and foot spot */
  for (int y = (int)Y0 + 2; y < (int)Y1; y += 4) pset((int)KITCH, y, fl);
  rectf((int)FOOTX, (int)YM, 1, 1, fl);
}
static void draw_balls(int v) {
  for (int i = 0; i < 16; i++) if (TB.b[i].on) circf((int)(TB.b[i].x + 1.5f), (int)(TB.b[i].y + 1.5f), 5, FELT(v, 0));
  for (int i = 1; i < 16; i++) if (TB.b[i].on) draw_ball(TB.b[i].x, TB.b[i].y, i);
  if (TB.b[0].on) draw_ball(TB.b[0].x, TB.b[0].y, 0);
  for (int i = 0; i < 16; i++) if (pfx[i].on) { PotFx *f = &pfx[i]; float u = clampf(f->t / 0.22f, 0, 1); float x = f->x + (f->tx - f->x) * u, y = f->y + (f->ty - f->y) * u;
    if (u < 0.6f) draw_ball(x, y, f->b); else circf((int)x, (int)y, 2, f->b == 0 ? BW1 : f->b == 8 ? BK1 : RAMPB[f->b > 8 ? f->b - 8 : f->b][1]); }
}
/* first thing the cue ball would hit going from (ox,oy) along (dx,dy): a ball (returns its number) or a cushion (-1) */
static int cast(float ox, float oy, float dx, float dy, float *ht, float *nx, float *ny) {
  float best = 1e9f; int hit = -1;
  for (int i = 1; i < 16; i++) { if (!TB.b[i].on) continue;
    float px = TB.b[i].x - ox, py = TB.b[i].y - oy, t = px * dx + py * dy; if (t <= 0) continue;
    float q = px * px + py * py - t * t, rr = 4 * BR * BR; if (q > rr) continue;
    float th = t - sqrt_(rr - q); if (th < best) { best = th; hit = i; } }
  float tw = 1e9f, wx = 0, wy = 0;
  if (dx > 1e-4f) { float t = (X1 - BR - ox) / dx; if (t < tw) { tw = t; wx = -1; wy = 0; } }
  if (dx < -1e-4f) { float t = (X0 + BR - ox) / dx; if (t < tw) { tw = t; wx = 1; wy = 0; } }
  if (dy > 1e-4f) { float t = (Y1 - BR - oy) / dy; if (t < tw) { tw = t; wx = 0; wy = -1; } }
  if (dy < -1e-4f) { float t = (Y0 + BR - oy) / dy; if (t < tw) { tw = t; wx = 0; wy = 1; } }
  if (tw < best) { *ht = maxf(tw, 0); *nx = wx; *ny = wy; return -1; }
  *ht = best; return hit;
}
static void draw_guide(int legalColour) {
  Ball *c = &TB.b[0]; float dx = cos_(aim), dy = sin_(aim), t = 0, nx = 0, ny = 0;
  int h = cast(c->x, c->y, dx, dy, &t, &nx, &ny);
  float gx = c->x + dx * t, gy = c->y + dy * t;
  dline(c->x + dx * 7, c->y + dy * 7, gx, gy, WHITE, 2);
  float L = cue_guide();
  if (h > 0) {
    u16 m = legal_mask(&TB, prac() ? 0 : SV.grp[SV.turn]); int ok = !legalColour || SV.isBreak || (m & (1 << h));
    ello((int)(gx + 0.5f), (int)(gy + 0.5f), 5, 5, ok ? WHITE : RED2);
    if (!ok) { line((int)gx - 3, (int)gy - 3, (int)gx + 3, (int)gy + 3, RED2); line((int)gx - 3, (int)gy + 3, (int)gx + 3, (int)gy - 3, RED2); return; }
    float ox = TB.b[h].x - gx, oy = TB.b[h].y - gy, ol = hyp(ox, oy); ox /= ol; oy /= ol;
    float full = dx * ox + dy * oy;
    line((int)TB.b[h].x, (int)TB.b[h].y, (int)(TB.b[h].x + ox * L * (0.4f + 0.6f * full)), (int)(TB.b[h].y + oy * L * (0.4f + 0.6f * full)), YEL2);
    float tx = dx - full * ox, ty = dy - full * oy, tl = hyp(tx, ty);
    if (tl > 0.05f) { tx /= tl; ty /= tl; dline(gx, gy, gx + tx * L * 0.6f * tl, gy + ty * L * 0.6f * tl, LGREY, 1); }
  } else {
    ello((int)(gx + 0.5f), (int)(gy + 0.5f), 5, 5, LGREY);
    if (cstat(0) >= 3) { float rx = dx, ry = dy; if (nx) rx = -rx; if (ny) ry = -ry; dline(gx, gy, gx + rx * L, gy + ry * L, GREY, 2); }
  }
}
static void draw_cue(float pull) {
  Ball *c = &TB.b[0]; float dx = cos_(aim), dy = sin_(aim), st = 7 + pull;
  for (float s = st; s < st + 118; s += 0.6f) {
    float x = c->x - dx * s, y = c->y - dy * s; int xi = (int)(x + 0.5f), yi = (int)(y + 0.5f);
    if (xi < 1 || xi > 318 || yi < 33 || yi > 199) continue;
    float u = s - st; int col = u < 2 ? BLU1 : u < 5 ? WHITE : u < 70 ? WD3 : u < 73 ? GOLD : u < 110 ? WD1 : INK;
    pset(xi, yi, col); pset(xi + (fabs_(dy) > fabs_(dx) ? 1 : 0), yi + (fabs_(dy) > fabs_(dx) ? 0 : 1), u < 70 ? (col == WD3 ? WD2 : col) : WD0);
  }
}
/* faces: kind 0 toad, 1 squirrel, 2 badger, 3 fox, 4 owl, 5 boar, 6 heron, 7 bear, 8 otter, 9 grey otter */
static void face(int cx, int cy, int r, int kind) {
  int c0, c1, c2;
  if (kind < 8) { c0 = OPP[kind].c0; c1 = OPP[kind].c1; c2 = OPP[kind].c2; } else if (kind == 8) { c0 = WD0; c1 = WD2; c2 = WD3; } else { c0 = DGREY; c1 = GREY; c2 = LGREY; }
  float R = (float)r; int e = r / 5 > 0 ? r / 5 : 1;
  #define F(v) ((int)((v) + 0.5f))
  switch (kind) {
    case 1: case 3: for (int s = -1; s <= 1; s += 2) { trif(cx + F(s * R * 0.85f), cy - F(R * 0.2f), cx + F(s * R * 0.55f), cy - F(R * (kind == 3 ? 1.45f : 1.3f)), cx + F(s * R * 0.1f), cy - F(R * 0.7f), c1);
        trif(cx + F(s * R * 0.7f), cy - F(R * 0.35f), cx + F(s * R * 0.55f), cy - F(R * 1.05f), cx + F(s * R * 0.3f), cy - F(R * 0.65f), kind == 3 ? INK : c0); } break;
    case 2: case 7: case 8: case 9: for (int s = -1; s <= 1; s += 2) { circf(cx + F(s * R * 0.72f), cy - F(R * 0.7f), F(R * (kind >= 8 ? 0.24f : 0.34f)), c1); circf(cx + F(s * R * 0.72f), cy - F(R * 0.7f), F(R * 0.17f), c0); } break;
    case 4: for (int s = -1; s <= 1; s += 2) trif(cx + F(s * R * 0.85f), cy - F(R * 0.5f), cx + F(s * R * 0.75f), cy - F(R * 1.25f), cx + F(s * R * 0.3f), cy - F(R * 0.8f), c0); break;
    case 5: for (int s = -1; s <= 1; s += 2) trif(cx + F(s * R * 0.9f), cy - F(R * 0.3f), cx + F(s * R * 0.85f), cy - F(R * 1.1f), cx + F(s * R * 0.35f), cy - F(R * 0.75f), c0); break;
  }
  if (kind == 0) ellf(cx, cy + F(R * 0.1f), F(R * 1.1f), F(R * 0.78f), c1); else ellf(cx, cy, r, F(R * 0.92f), c1);
  ellf(cx + F(R * 0.25f), cy + F(R * 0.45f), F(R * 0.55f), F(R * 0.35f), c0);
  ellf(cx, cy + F(R * 0.1f), F(R * 0.85f), F(R * 0.65f), c1);
  int ey = cy - F(R * 0.12f), ex = F(R * 0.38f);
  switch (kind) {
    case 0: for (int s = -1; s <= 1; s += 2) { circf(cx + s * F(R * 0.5f), cy - F(R * 0.5f), F(R * 0.33f), c1); circf(cx + s * F(R * 0.5f), cy - F(R * 0.52f), F(R * 0.2f), YEL2); rectf(cx + s * F(R * 0.5f) - e / 2, cy - F(R * 0.52f) - e / 2, e, e, INK); }
      hline(cx - F(R * 0.6f), cx + F(R * 0.6f), cy + F(R * 0.35f), c0); ey = -999; break;
    case 2: rectf(cx - F(R * 0.17f), cy - r, F(R * 0.34f) + 1, F(R * 1.1f), WHITE); for (int s = -1; s <= 1; s += 2) ellf(cx + s * ex, ey, F(R * 0.2f), F(R * 0.32f), BK0); break;
    case 3: for (int s = -1; s <= 1; s += 2) ellf(cx + s * F(R * 0.45f), cy + F(R * 0.35f), F(R * 0.42f), F(R * 0.3f), WHITE); break;
    case 4: for (int s = -1; s <= 1; s += 2) circf(cx + s * ex, ey, F(R * 0.34f), c2); trif(cx - e, cy + F(R * 0.15f), cx + e, cy + F(R * 0.15f), cx, cy + F(R * 0.5f), ORA1); break;
    case 6: trif(cx + F(R * 0.4f), cy - e, cx + F(R * 0.4f), cy + e, cx + F(R * 1.7f), cy + F(R * 0.25f), YEL1); line(cx - F(R * 0.2f), cy - r, cx - F(R * 0.9f), cy - F(R * 1.3f), c2); line(cx - F(R * 0.2f), cy - r + 1, cx - F(R * 0.9f), cy - F(R * 1.3f) + 1, c2); break;
    case 5: ellf(cx, cy + F(R * 0.4f), F(R * 0.42f), F(R * 0.3f), MAR2); for (int s = -1; s <= 1; s += 2) { rectf(cx + s * F(R * 0.16f) - e / 2, cy + F(R * 0.38f), e, e, INK); trif(cx + s * F(R * 0.45f), cy + F(R * 0.5f), cx + s * F(R * 0.6f), cy + F(R * 0.5f), cx + s * F(R * 0.62f), cy + F(R * 0.15f), WHITE); } break;
    case 1: case 7: ellf(cx, cy + F(R * 0.38f), F(R * 0.42f), F(R * 0.3f), c2); break;
    case 8: case 9: ellf(cx, cy + F(R * 0.36f), F(R * 0.66f), F(R * 0.36f), c2); break;
  }
  if (kind == 6) { rectf(cx + F(R * 0.1f), ey, e + 1, e + 1, INK); pset(cx + F(R * 0.1f), ey, WHITE); }
  else if (ey > -999) for (int s = -1; s <= 1; s += 2) { rectf(cx + s * ex - e / 2, ey - e / 2, e + (r > 14), e + (r > 14), INK); pset(cx + s * ex - e / 2, ey - e / 2, WHITE); }
  if (kind != 0 && kind != 4 && kind != 6) rectf(cx - e, cy + F(R * 0.28f), 2 * e + 1, e + 1, INK);
  if (kind == 8 || kind == 9) for (int s = -1; s <= 1; s += 2) { line(cx + s * F(R * 0.3f), cy + F(R * 0.45f), cx + s * F(R * 1.0f), cy + F(R * 0.35f), LGREY); line(cx + s * F(R * 0.3f), cy + F(R * 0.52f), cx + s * F(R * 1.0f), cy + F(R * 0.62f), LGREY); }
  if (kind == 7) { int y = cy - r - F(R * 0.15f); rectf(cx - F(R * 0.45f), y - e, F(R * 0.9f) + 1, e + 1, GOLD); for (int k = -1; k <= 1; k++) trif(cx + k * F(R * 0.38f) - e, y - e, cx + k * F(R * 0.38f) + e, y - e, cx + k * F(R * 0.38f), y - e - F(R * 0.35f), GOLD); }
  #undef F
}
static int pface(int p) { int md = cur_mode(); return p == 0 ? 8 : md == MODE_CPU ? OPP[SV.opp % NOPP].kind : 9; }

/* ================= HUD and panels ================= */
static void panel(int x, int y, int w, int h) { rectf(x + 3, y + 3, w, h, INK); rectf(x, y, w, h, PANEL); recto(x, y, w, h, EDGE); recto(x + 1, y + 1, w - 2, h - 2, PANEL2); }
static void group_dots(int x, int y, int p, int dir) {
  int g = SV.grp[p];
  if (prac()) return;
  if (!g) { if (dir > 0) text(x, y - 4, "OPEN", GREY, 1); else textr(x, y - 4, "OPEN", GREY, 1); return; }
  int left = group_left(&TB, g);
  for (int k = 0; k < 7; k++) { int b = g == 1 ? k + 1 : k + 9; mini_ball(x + dir * (3 + k * 9), y, b, !TB.b[b].on); }
  mini_ball(x + dir * (3 + 7 * 9 + 2), y, 8, left > 0);
}
static void draw_hud(void) {
  rectf(0, 0, 320, 32, PANEL); hline(0, 319, 31, EDGE);
  int act = SV.turn, blink = ((int)(T * 3)) & 1;
  for (int p = 0; p < 2; p++) {
    if (p == 1 && prac()) break;
    int fx = p ? 305 : 14, on = act == p && (ph != PH_RUN || 1);
    if (on && scene == SC_GAME) { recto(fx - 13, 2, 27, 27, blink && ph != PH_RUN ? GOLD : EDGE); }
    face(fx, 17, 9, pface(p));
    if (p == 0) { text(30, 3, pname(0), on ? YEL2 : LGREY, 1); group_dots(30, 22, 0, 1); }
    else { textr(290, 3, pname(1), on ? YEL2 : LGREY, 1); group_dots(290, 22, 1, -1); }
  }
  char b[24];
  if (prac()) { b[0] = 0; scat(b, "PRACTICE"); textc(220, 3, b, LGREY, 1, 0); b[0] = 0; scat(b, "RUN "); sputi(b, SV.run, 0); scat(b, "  BEST "); sputi(b, SV.bestRun, 0); textc(220, 17, b, GREY, 1, 0); return; }
  b[0] = 0; sputi(b, SV.score[0], 0); scat(b, "-"); sputi(b, SV.score[1], 0); textc(160, 0, b, WHITE, 2, 1);
  b[0] = 0; scat(b, "RACE "); sputi(b, SV.race, 0); textc(160, 22, b, GREY, 1, 0);
}
static void spin_face(int cx, int cy, int axis) {
  circf(cx, cy, 15, BW1); ello(cx, cy, 15, 15, BW0); ellf(cx + 4, cy + 5, 8, 6, BW1);
  for (int k = -13; k <= 13; k += 2) { pset(cx + k, cy, axis == 2 ? GOLD : LGREY); pset(cx, cy + k, axis == 1 ? GOLD : LGREY); }
  if (axis == 1) { line(cx - 1, cy - 14, cx - 1, cy + 14, GOLD); line(cx + 1, cy - 14, cx + 1, cy + 14, GOLD); }
  if (axis == 2) { line(cx - 14, cy - 1, cx + 14, cy - 1, GOLD); line(cx - 14, cy + 1, cx + 14, cy + 1, GOLD); }
  int dx = (int)(side * 11), dy = (int)(-roll * 11);
  circf(cx + dx, cy + dy, 3, RED1); pset(cx + dx - 1, cy + dy - 1, RED2);
}
static void power_bar(int x, int y, int w, float v, int locked) {
  rectf(x, y, w, 12, INK); rectf(x + 1, y + 1, w - 2, 10, PANEL2);
  int fw = (int)((w - 2) * clampf(v, 0, 1));
  for (int i = 0; i < fw; i++) { float u = (float)i / (w - 2); int c = u < 0.45f ? GRN1 : u < 0.75f ? YEL1 : u < 0.92f ? ORA1 : RED1; for (int j = 0; j < 10; j++) pset(x + 1 + i, y + 1 + j, j < 3 ? (c == GRN1 ? GRN2 : c == YEL1 ? YEL2 : c == ORA1 ? ORA2 : RED2) : c); }
  for (int k = 1; k < 4; k++) pset(x + (w * k) / 4, y + 11, LGREY);
  if (locked) recto(x, y, w, 12, GOLD);
}
static void strike_bar(int x, int y, int w, float e) {
  int cx = x + w / 2, hw = w / 2 - 2;
  rectf(x, y, w, 12, INK); rectf(x + 1, y + 1, w - 2, 10, RED0);
  rectf(cx - (int)(hw * 0.45f), y + 1, (int)(hw * 0.9f), 10, YEL0);
  rectf(cx - (int)(hw * PURE), y + 1, (int)(hw * PURE * 2) + 1, 10, GRN1);
  if (e > -1.5f) { int nx = cx + (int)(clampf(e, -1.05f, 1.05f) * hw); rectf(nx - 1, y - 2, 3, 16, INK); line(nx, y - 1, nx, y + 12, WHITE); }
}
static const char *grp_name(int g) { return g == 1 ? "SOLIDS" : g == 2 ? "STRIPES" : "OPEN TABLE"; }
static void draw_panel(void) {
  rectf(0, PANY, 320, RW_H - PANY, PANEL); hline(0, 319, PANY, EDGE);
  int y1 = PANY + 4, y2 = PANY + 22; char b[48]; b[0] = 0;
  int axis = ph == PH_ROLL ? 1 : ph == PH_SIDE ? 2 : 0;
  if (ph != PH_MSG) spin_face(302, 220, axis);
  switch (ph) {
    case PH_PLACEX: case PH_PLACEY: {
      int ok = spot_free(&TB, TB.b[0].x, TB.b[0].y, 0);
      text(6, y1, kitchen ? "BREAK: PLACE THE CUE BALL" : "BALL IN HAND", GOLD, 1);
      text(6, y2, ph == PH_PLACEX ? "SPIN: LEFT/RIGHT  PLAY: OK" : "SPIN: UP/DOWN  PLAY: OK", ok ? LGREY : RED2, 1);
    } break;
    case PH_AIM: {
      text(6, y1, "AIM", GOLD, 1);
      if (SV.isBreak) text(46, y1, "BREAK THE RACK", WHITE, 1);
      else if (!prac()) { int g = SV.grp[SV.turn]; text(46, y1, g && !group_left(&TB, g) ? "SINK THE 8 BALL" : grp_name(g), WHITE, 1); }
      text(6, y2, "SPIN AIM  CTR NEXT  PLAY OK", LGREY, 1);
    } break;
    case PH_ROLL: text(6, y1, "ROLL", GOLD, 1); text(54, y1, roll > 0.05f ? "TOP: FOLLOWS ON" : roll < -0.05f ? "BACK: DRAWS BACK" : "CENTRE: STOPS", WHITE, 1); text(6, y2, "SPIN: TOP/BACK  PLAY: OK", LGREY, 1); break;
    case PH_SIDE: text(6, y1, "SIDE SPIN", GOLD, 1); text(94, y1, side > 0.05f ? "RIGHT" : side < -0.05f ? "LEFT" : "NONE", WHITE, 1); text(6, y2, "BENDS IT OFF RAILS  PLAY: OK", LGREY, 1); break;
    case PH_POWER: text(6, y1, "POWER", GOLD, 1); text(62, y1, "PRESS PLAY TO SET", WHITE, 1); power_bar(6, y2, 262, powv, 0); break;
    case PH_STRIKE: text(6, y1, "STRIKE", GOLD, 1); text(62, y1, "PRESS IN THE GREEN", WHITE, 1); strike_bar(6, y2, 262, needle); break;
    case PH_RUN: {
      power_bar(6, y1 + 2, 120, lastPow, 1); strike_bar(136, y1 + 2, 132, lastE);
      text(6, y2, cpu_turn() ? "PLAY: SPEED UP" : "HOLD PLAY: SPEED UP", GREY, 1);
    } break;
    case PH_AI: {
      b[0] = 0; scat(b, OPP[SV.opp % NOPP].name);
      if (aiStage == 0) { scat(b, " IS THINKING"); for (int k = 0; k < ((int)(T * 3)) % 4; k++) scat(b, "."); text(6, y1, b, WHITE, 1); }
      else { scat(b, " SHOOTS"); text(6, y1, b, WHITE, 1); power_bar(6, y2, 120, powv, 0); strike_bar(136, y2, 132, needle); }
    } break;
    case PH_MSG: textc(160, y1 + 6, "PLAY: GO ON", GREY, 1, 0); break;
  }
}
static void draw_popups(float dt) {
  for (int i = 0; i < 4; i++) { Pop *p = &pops[i]; if (!p->on) continue; p->t += dt; if (p->t > 1.2f) { p->on = 0; continue; }
    int y = (int)(p->y - p->t * 14); int x = (int)p->x - tw(p->s, 1) / 2; x = maxi(4, mini(x, 316 - tw(p->s, 1))); if (y < 34) y = 34; texts(x, y, p->s, p->c, 1); }
}
static void draw_msg(void) {
  int w = 260, h = msg3[0] ? 64 : msg2[0] ? 50 : 34, x = 30, y = 116 - h / 2; panel(x, y, w, h);
  int big = tw(msg1, 2) <= w - 12; textc(160, y + 7, msg1, msg1[0] == 'F' && msg1[1] == 'O' ? RED2 : GOLD, big ? 2 : 1, 1);
  textc(160, y + (big ? 30 : 24), msg2, WHITE, 1, 0); textc(160, y + (big ? 44 : 38), msg3, LGREY, 1, 0);
}
static void draw_game(float dt) {
  int v = venue();
  draw_table(v); draw_balls(v);
  int human = !cpu_turn();
  if (ph == PH_PLACEX || ph == PH_PLACEY) {
    Ball *c = &TB.b[0]; int ok = spot_free(&TB, c->x, c->y, 0);
    ello((int)c->x, (int)c->y, 8, 8, ok ? (((int)(T * 4)) & 1 ? WHITE : GOLD) : RED2);
    if (ph == PH_PLACEX) { line((int)c->x - 13, (int)c->y, (int)c->x - 10, (int)c->y, GOLD); line((int)c->x + 10, (int)c->y, (int)c->x + 13, (int)c->y, GOLD); }
    else { line((int)c->x, (int)c->y - 13, (int)c->x, (int)c->y - 10, GOLD); line((int)c->x, (int)c->y + 10, (int)c->x, (int)c->y + 13, GOLD); }
    if (kitchen) for (int y = (int)Y0; y < (int)Y1; y += 2) pset((int)KITCH, y, GOLD);
  }
  if (ph >= PH_AIM && ph <= PH_STRIKE) { draw_guide(1); float pull = ph == PH_POWER ? powv * 26 : ph == PH_STRIKE ? powv * 26 : 3; draw_cue(pull); }
  if (ph == PH_AI && aiStage > 0) { draw_guide(0); float pull = powv * 26; if (aiT > 2.45f) pull = 0; draw_cue(pull); }
  if (ph == PH_RUN && T < 0) draw_cue(0);
  (void)human;
  draw_popups(dt);
  draw_hud(); draw_panel();
  if (ph == PH_MSG) draw_msg();
}

/* ================= menus and scenes ================= */
static int menuAcc = 0, nav = 0;
static void menu_list(int x, int y, const char *const *items, int n, int sl) {
  for (int i = 0; i < n; i++) { int yy = y + i * 16; if (i == sl) { draw_ball(x + 6, yy + 5, 1 + ((int)(T * 2)) % 7); text(x + 18, yy, items[i], WHITE, 1); } else text(x + 18, yy, items[i], LGREY, 1); }
}
static void felt_bg(int v) {
  rectf(0, 0, 320, 240, WD1);
  for (int y = 0; y < 240; y++) { int k = (y * 37) % 11; if (k < 2) ditherh(0, 319, y, WD1, WD2, 4 + k * 2); else if (k == 6) ditherh(0, 319, y, WD1, WD0, 3); }
  rectf(8, 8, 304, 224, FELT(v, 0)); rectf(10, 10, 300, 220, FELT(v, 1));
  for (int y = 10; y < 230; y++) { u8 *p = fb + y * RW_W; const u8 *m = TEXM + (y & 15) * 16; for (int x = 10; x < 310; x++) { u8 t = m[x & 15]; if (t) p[x] = (u8)(t == 1 ? FELT(v, 2) : FELT(v, 0)); } }
}
static void coins_text(int x, int y) { char b[24] = ""; sputu(b, SV.coins); circf(x + 4, y + 4, 4, GOLD); pset(x + 3, y + 2, YEL2); text(x + 12, y, b, YEL2, 1); }
static void begin_continue(void) {
  restore_table(); memset(pfx, 0, sizeof pfx); memset(pops, 0, sizeof pops); begin_turn();
  scene = SV.mode == MODE_PRAC ? SC_GAME : SC_INTRO;
}
static void scene_title(u32 pr) {
  felt_bg(0);
  for (int k = 0; k < 5; k++) for (int i = 0; i <= k; i++) draw_ball(246 + k * 9, 120 + (i - k * 0.5f) * 10.4f, 1 + (k * 5 + i * 3) % 15);
  draw_ball(216, 120, 0);
  textc(160, 18, "RACKWOOD", YEL2, 3, 1); textc(160, 54, "POOL AT THE HOLLOW", WHITE, 1, 1);
  const char *IT[7]; int id[7], n = 0;
  if (SV.mode != MODE_NONE) { IT[n] = SV.mode == MODE_PRAC ? "CONTINUE PRACTICE" : SV.mode == MODE_2P ? "CONTINUE 2 PLAYERS" : "CONTINUE MATCH"; id[n++] = 0; }
  IT[n] = "PLAY THE LADDER"; id[n++] = 1; IT[n] = "TWO PLAYERS"; id[n++] = 2; IT[n] = "PRACTICE"; id[n++] = 3; IT[n] = "CUE SHOP"; id[n++] = 4; IT[n] = "HOW TO PLAY"; id[n++] = 5; IT[n] = "SOUND"; id[n++] = 6;
  sel = (sel + nav + n * 20) % n;
  panel(70, 74, 160, n * 16 + 12); menu_list(78, 81, IT, n, sel); text(200, 81 + (n - 1) * 16, SV.mute ? "OFF" : "ON", SV.mute ? GREY : GRN2, 1);
  face(38, 120, 20, 8); textc(38, 146, "JUNE", WHITE, 1, 1);
  coins_text(16, 214); { char b[32] = "RIVALS BEATEN "; sputi(b, SV.beaten, 0); scat(b, "/8"); textr(304, 214, b, LGREY, 1); }
  if (pr & (RW_PLAY | RW_CENTER)) { snd(RSND_MENU);
    switch (id[sel]) {
      case 0: begin_continue(); break;
      case 1: scene = SC_LADDER; sel = ladderPick = mini(SV.beaten, NOPP - 1); break;
      case 2: start_match(MODE_2P, 0); break;
      case 3: start_match(MODE_PRAC, 0); break;
      case 4: scene = SC_SHOP; sel = SV.cue; break;
      case 5: helpFrom = SC_TITLE; helpPage = 0; scene = SC_HELP; break;
      case 6: SV.mute = !SV.mute; dirty = 1; break;
    } }
}
static void scene_ladder(u32 pr) {
  felt_bg(sel % NOPP);
  rectf(8, 8, 304, 22, PANEL); text(16, 13, "THE LADDER", YEL2, 1); coins_text(220, 13);
  int maxSel = mini(SV.beaten, NOPP - 1);
  sel += nav; if (sel < 0) sel = 0; if (sel > NOPP - 1) sel = NOPP - 1;
  char b[40];
  for (int i = 0; i < NOPP; i++) {
    int y = 32 + i * 22, s = i == sel, locked = i > maxSel;
    rectf(12, y, 296, 20, s ? PANEL2 : PANEL); if (s) recto(12, y, 296, 20, GOLD);
    if (locked) { circf(26, y + 10, 8, DGREY); text(40, y + 5, "?????", GREY, 1); text(150, y + 5, "LOCKED", DGREY, 1); continue; }
    face(26, y + 11, 7, OPP[i].kind);
    text(40, y + 5, OPP[i].name, s ? WHITE : LGREY, 1); text(130, y + 5, OPP[i].venue, s ? GOLD : GREY, 1);
    if (i < SV.beaten) star7(296, y + 6, YEL1);
    else { b[0] = 0; scat(b, "RACE "); sputi(b, OPP[i].race, 0); textr(304, y + 5, b, GREY, 1); }
  }
  if (sel > maxSel) text(16, 214, "BEAT THE ONE ABOVE TO UNLOCK", RED2, 1);
  else { b[0] = 0; scat(b, OPP[sel].name); scat(b, " THE "); scat(b, OPP[sel].animal); text(16, 214, b, LGREY, 1); textr(304, 214, "PLAY", (int)(T * 2) & 1 ? WHITE : GREY, 1); }
  if (pr & (RW_PLAY | RW_CENTER)) { if (sel <= maxSel) { snd(RSND_MENU); ladderPick = sel; start_match(MODE_CPU, sel); } else snd(RSND_DENY); }
  if (pr & RW_LEFT) { scene = SC_TITLE; sel = 0; snd(RSND_MENU); }
}
static void stat_bar(int x, int y, const char *lab, int v) { text(x, y, lab, GREY, 1); for (int k = 0; k < 5; k++) rectf(x + 8 + k * 6, y + 12, 5, 4, k < v ? GOLD : DGREY); }
static void scene_shop(u32 pr) {
  felt_bg(4);
  rectf(8, 8, 304, 22, PANEL); text(16, 13, "CUE SHOP", YEL2, 1); coins_text(220, 13);
  sel += nav; if (sel < 0) sel = 0; if (sel > NCUE - 1) sel = NCUE - 1;
  char b[40];
  for (int i = 0; i < NCUE; i++) {
    int y = 32 + i * 16, s = i == sel, own = SV.cues & (1 << i);
    if (s) rectf(12, y - 2, 296, 15, PANEL2);
    text(18, y, CUES[i].name, s ? WHITE : LGREY, 1);
    if (SV.cue == i) textr(302, y, "IN HAND", GRN2, 1); else if (own) textr(302, y, "OWNED", LGREY, 1);
    else { b[0] = 0; sputu(b, CUES[i].price); textr(302, y, b, SV.coins >= CUES[i].price ? YEL2 : RED2, 1); }
  }
  panel(12, 164, 296, 66);
  { const Cue *c = &CUES[sel];
    for (float s = 0; s < 150; s += 1) { int col = s < 2 ? BLU1 : s < 5 ? WHITE : s < 95 ? WD3 : s < 98 ? GOLD : WD1; hline(24 + (int)s, 24 + (int)s, 172, col); if (s > 5) pset(24 + (int)s, 173, s < 95 ? WD2 : WD0); }
    stat_bar(190, 168, "AIM", c->aim); stat_bar(250, 168, "POWER", c->pow); stat_bar(190, 194, "SPIN", c->spin); stat_bar(250, 194, "TOUCH", c->touch);
    text(20, 184, "AIM: LONGER GUIDE", GREY, 1); text(20, 198, "TOUCH: SLOWER NEEDLE", GREY, 1);
    int own = SV.cues & (1 << sel);
    text(20, 214, SV.cue == sel ? "YOU ARE USING THIS CUE" : own ? "PLAY: USE THIS CUE" : SV.coins >= c->price ? "PLAY: BUY AND USE" : "NOT ENOUGH COINS YET", SV.cue == sel ? GRN2 : own || SV.coins >= c->price ? WHITE : GREY, 1); }
  if (pr & (RW_PLAY | RW_CENTER)) {
    int own = SV.cues & (1 << sel);
    if (own) { if (SV.cue != sel) { SV.cue = (u8)sel; snd(RSND_MENU); dirty = 1; } }
    else if (SV.coins >= CUES[sel].price) { SV.coins -= CUES[sel].price; SV.cues |= (u8)(1 << sel); SV.cue = (u8)sel; snd(RSND_BUY); dirty = 1; }
    else snd(RSND_DENY);
  }
  if (pr & RW_LEFT) { scene = SC_TITLE; sel = 0; snd(RSND_MENU); }
}
static void scene_help(u32 pr) {
  felt_bg(2); panel(10, 8, 300, 224);
  static const char *P0[] = { "1 AIM", "spin to aim. centre: next ball", "2 ROLL", "top follows on, back draws back", "3 SIDE SPIN",
    "bends the ball off the rails", "4 POWER", "press play as the meter swings", "5 STRIKE", "press again in the green" };
  static const char *P1[] = { "Pot all of your group, solids or stripes, then sink the 8 ball. The first ball you pot after the break picks your group.",
    "Fouls give the other player the ball in hand: the cue ball going in, hitting no ball, hitting the wrong ball first, or no ball reaching a rail.",
    "Sink the 8 ball early, or scratch while sinking it, and you lose the frame." };
  static const char *P2[] = { "Every step has one job, and play or the centre confirms it. Back (<<) goes back a step, or pauses.",
    "A strike in the green is a pure strike: no aim error and bonus coins. Early or late pushes the shot off line.",
    "Win frames for coins and buy better cues. Beat all eight rivals on the ladder to take the Hollow Crown. Your game saves by itself." };
  textc(160, 16, helpPage == 0 ? "A SHOT, STEP BY STEP" : helpPage == 1 ? "8-BALL RULES" : "GOOD TO KNOW", YEL2, 1, 1);
  if (helpPage == 0) for (int i = 0; i < 5; i++) { text(22, 36 + i * 34, P0[i * 2], WHITE, 1); textw(34, 50 + i * 34, P0[i * 2 + 1], LGREY, 34); }
  else { int y = 36; const char **P = helpPage == 1 ? P1 : P2; for (int i = 0; i < 3; i++) y = textw(22, y, P[i], i & 1 ? LGREY : WHITE, 35) + 10; }
  char b[24] = "PAGE "; sputi(b, helpPage + 1, 0); scat(b, "/3  PLAY: NEXT"); textc(160, 216, b, GREY, 1, 0);
  if (pr & (RW_PLAY | RW_CENTER | RW_RIGHT)) { helpPage++; snd(RSND_MENU); if (helpPage > 2) { scene = helpFrom; helpPage = 0; } }
  else if (nav > 0 && helpPage < 2) helpPage++; else if (nav < 0 && helpPage > 0) helpPage--;
  if (pr & RW_LEFT) { scene = helpFrom; snd(RSND_MENU); }
}
static void scene_intro(u32 pr) {
  int v = venue(); felt_bg(v); char b[48];
  if (SV.mode == MODE_CPU) {
    const Opp *o = &OPP[SV.opp % NOPP];
    textc(160, 18, o->venue, YEL2, 2, 1);
    face(80, 96, 28, 8); face(240, 96, 28, o->kind);
    textc(80, 132, "JUNE", WHITE, 1, 1); b[0] = 0; scat(b, o->name); textc(240, 132, b, WHITE, 1, 1);
    textc(160, 88, "VS", GOLD, 2, 1);
    panel(30, 152, 260, 50); b[0] = 0; scat(b, "\""); scat(b, o->quote); scat(b, "\""); textwc(160, 160, b, LGREY, 30, 0);
  } else {
    textc(160, 18, "TWO PLAYERS", YEL2, 2, 1); face(80, 96, 28, 8); face(240, 96, 28, 9); textc(160, 88, "VS", GOLD, 2, 1);
    textc(80, 132, "PLAYER 1", WHITE, 1, 1); textc(240, 132, "PLAYER 2", WHITE, 1, 1);
    panel(30, 152, 260, 50); textwc(160, 160, "Pass the wheel after each turn. The first to 2 frames wins.", LGREY, 30, 0);
  }
  b[0] = 0; scat(b, "RACE TO "); sputi(b, SV.race, 0); scat(b, "   "); sputi(b, SV.score[0], 0); scat(b, "-"); sputi(b, SV.score[1], 0); textc(160, 46, b, WHITE, 1, 1);
  textc(160, 212, "PRESS PLAY", (int)(T * 2) & 1 ? WHITE : GREY, 1, 1);
  if (pr & (RW_PLAY | RW_CENTER)) { scene = SC_GAME; snd(RSND_MENU); }
  if (pr & RW_LEFT) { scene = SC_TITLE; sel = 0; snd(RSND_MENU); }
}
static void scene_pause(u32 pr) {
  static const char *IT[4] = { "RESUME", "HOW TO PLAY", "SOUND", "LEAVE TABLE" };
  draw_game(0); panel(70, 60, 180, 100); textc(160, 68, "PAUSED", YEL2, 2, 1);
  sel = (sel + nav + 40) % 4; menu_list(84, 94, IT, 4, sel); text(200, 94 + 32, SV.mute ? "OFF" : "ON", SV.mute ? GREY : GRN2, 1);
  if (pr & RW_LEFT) { scene = SC_GAME; snd(RSND_MENU); return; }
  if (pr & (RW_PLAY | RW_CENTER)) { snd(RSND_MENU);
    switch (sel) {
      case 0: scene = SC_GAME; break;
      case 1: helpFrom = SC_PAUSE; helpPage = 0; scene = SC_HELP; break;
      case 2: SV.mute = !SV.mute; dirty = 1; break;
      case 3: sync_save(); scene = SC_TITLE; sel = 0; break;
    } }
}
static float endT = 0;
static void scene_frame(u32 pr, float dt) {
  endT += dt; draw_game(dt);
  panel(40, 56, 240, 112); char b[48];
  int w = frameWinner;
  b[0] = 0; scat(b, pname(w)); textc(160, 66, b, w == 0 || fmMode == MODE_2P ? GOLD : RED2, 2, 1);
  textc(160, 88, "WINS THE FRAME", WHITE, 1, 0); { char r[48] = ""; if (frameWinner != shooter) { scat(r, pname(shooter)); scat(r, ": "); } scat(r, frameWhy); textc(160, 100, r, LGREY, 1, 0); }
  b[0] = 0; sputi(b, SV.score[0], 0); scat(b, " - "); sputi(b, SV.score[1], 0); textc(160, 112, b, WHITE, 2, 1);
  if (frameCoins) { b[0] = 0; scat(b, "+"); sputu(b, frameCoins); scat(b, " COINS"); textc(160, 136, b, YEL2, 1, 0); }
  textc(160, 150, matchOver ? "PLAY: GO ON" : "PLAY: NEXT FRAME", (int)(T * 2) & 1 ? WHITE : GREY, 1, 0);
  if (endT > 0.6f && (pr & (RW_PLAY | RW_CENTER))) { snd(RSND_MENU); endT = 0;
    if (matchOver) { scene = SC_MATCH; if (frameWinner == 0 || fmMode == MODE_2P) snd(RSND_WINMATCH); }
    else { memset(pfx, 0, sizeof pfx); scene = SC_GAME; begin_turn(); } }
}
static void scene_match(u32 pr, float dt) {
  endT += dt; int v = fmMode == MODE_CPU ? SV.opp % NOPP : SV.venue % NOPP; felt_bg(v); char b[48];
  int w = frameWinner;
  if (fmMode == MODE_CPU) {
    const Opp *o = &OPP[SV.opp % NOPP];
    if (w == 0) {
      textc(160, 20, "YOU WIN!", GOLD, 3, 1); face(160, 84, 26, 8);
      b[0] = 0; scat(b, "JUNE BEAT "); scat(b, o->name); textc(160, 118, b, WHITE, 1, 1);
      b[0] = 0; scat(b, "+"); sputu(b, matchCoins); scat(b, " COINS"); if (newUnlock) scat(b, " (FIRST WIN X2)"); textc(160, 136, b, YEL2, 1, 1);
      if (newUnlock && SV.beaten < NOPP) { b[0] = 0; scat(b, "NEXT RIVAL: "); scat(b, OPP[SV.beaten].name); textc(160, 160, b, WHITE, 1, 1); textc(160, 174, OPP[SV.beaten].venue, FELT(SV.beaten, 2), 1, 1); }
      if (newUnlock && SV.beaten >= NOPP) { textc(160, 160, "YOU HOLD THE HOLLOW CROWN!", GOLD, 1, 1); textc(160, 174, "EVERY RIVAL IN RACKWOOD IS BEATEN", WHITE, 1, 1); }
    } else {
      b[0] = 0; scat(b, o->name); scat(b, " WINS"); textc(160, 20, b, RED2, 2, 1); face(160, 84, 26, o->kind);
      textc(160, 124, "PRACTICE YOUR STRIKE AND TRY AGAIN", WHITE, 1, 1);
      b[0] = 0; sputi(b, SV.score[0], 0); scat(b, " - "); sputi(b, SV.score[1], 0); textc(160, 142, b, LGREY, 2, 1);
    }
  } else { b[0] = 0; scat(b, pname(w)); scat(b, " WINS!"); textc(160, 30, b, GOLD, 2, 1); face(160, 100, 26, pface(w)); b[0] = 0; sputi(b, SV.score[0], 0); scat(b, " - "); sputi(b, SV.score[1], 0); textc(160, 140, b, WHITE, 2, 1); }
  coins_text(16, 214); textr(304, 214, "PLAY: GO ON", (int)(T * 2) & 1 ? WHITE : GREY, 1);
  if (endT > 0.6f && (pr & (RW_PLAY | RW_CENTER))) { snd(RSND_MENU); endT = 0; if (fmMode == MODE_CPU) { scene = SC_LADDER; sel = mini(SV.beaten, NOPP - 1); } else { scene = SC_TITLE; sel = 0; } }
}
static void update_pfx(float dt) { for (int i = 0; i < 16; i++) if (pfx[i].on) { pfx[i].t += dt; if (pfx[i].t > 0.32f) pfx[i].on = 0; } }
static int pfx_busy(void) { for (int i = 0; i < 16; i++) if (pfx[i].on) return 1; return 0; }
static void scene_game(u32 pr, u32 held, int wh, float dt) {
  int fast = wh > 2 || wh < -2;
  update_pfx(dt);
  switch (ph) {
    case PH_PLACEX: case PH_PLACEY: {
      Ball *c = &TB.b[0]; float st = (float)(fast ? wh * 3 : wh);
      if (ph == PH_PLACEX) c->x = clampf(c->x + st, X0 + BR, kitchen ? KITCH : X1 - BR); else c->y = clampf(c->y + st, Y0 + BR, Y1 - BR);
      if (pr & (RW_PLAY | RW_CENTER)) { if (spot_free(&TB, c->x, c->y, 0)) { snd(RSND_MENU); if (ph == PH_PLACEX) ph = PH_PLACEY; else { ph = PH_AIM; aim_default(); } } else snd(RSND_DENY); }
      if (pr & RW_LEFT) { if (ph == PH_PLACEY) ph = PH_PLACEX; else { scene = SC_PAUSE; sel = 0; snd(RSND_MENU); } }
    } break;
    case PH_AIM:
      if (wh) aim = wrap(aim + wh * (fast ? 1.2f : 0.3f) * D2R);
      if (pr & RW_CENTER) aim_next();
      if (pr & RW_PLAY) { ph = PH_ROLL; snd(RSND_MENU); }
      if (pr & RW_LEFT) { if (SV.bih) { ph = PH_PLACEY; snd(RSND_MENU); } else { scene = SC_PAUSE; sel = 0; snd(RSND_MENU); } }
      break;
    case PH_ROLL: case PH_SIDE: {
      float *v = ph == PH_ROLL ? &roll : &side;
      if (wh) { float o = *v; *v = clampf(*v + wh * 0.1f, -1, 1); if (fabs_(*v) < 0.04f) *v = 0; if (o != *v) snd(RSND_TICK); }
      if (pr & (RW_PLAY | RW_CENTER)) { snd(RSND_MENU); if (ph == PH_ROLL) ph = PH_SIDE; else { ph = PH_POWER; powT = 0; powv = 0; } }
      if (pr & RW_LEFT) { snd(RSND_MENU); ph = ph == PH_ROLL ? PH_AIM : PH_ROLL; }
    } break;
    case PH_POWER: {
      powT += dt; float u = powT / 1.1f; u -= 2 * floor_(u / 2); powv = u < 1 ? u : 2 - u; powv = 0.03f + 0.97f * powv;
      if (pr & (RW_PLAY | RW_CENTER)) { ph = PH_STRIKE; needleT = -0.3f; needle = -1; snd(RSND_LOCK); }
      if (pr & RW_LEFT) { ph = PH_SIDE; snd(RSND_MENU); }
    } break;
    case PH_STRIKE:
      needleT += dt; needle = needleT < 0 ? -1 : -1 + 2 * needleT / cue_sweep();
      if (needle > 1.08f) { needle = 1.5f; fire_human(); break; }
      if (pr & (RW_PLAY | RW_CENTER)) { if (needleT < 0) needle = -1; fire_human(); break; }
      if (pr & RW_LEFT) { ph = PH_POWER; powT = 0; snd(RSND_MENU); }
      break;
    case PH_RUN: {
      float sp = (held & (RW_PLAY | RW_CENTER)) || (cpu_turn() && (held & RW_PLAY)) ? 3.f : 1.f;
      sndBudget = 3; liveT = 1; tab_run(&TB, dt * sp, &LG); liveT = 0;
      if (pr & RW_LEFT) { scene = SC_PAUSE; sel = 0; snd(RSND_MENU); }
      if (!tab_moving(&TB) && !pfx_busy()) end_shot();
    } break;
    case PH_AI: ai_update(pr, dt); break;
    case PH_MSG: msgT -= dt; if (msgT <= 0 || (pr & (RW_PLAY | RW_CENTER))) begin_turn(); break;
  }
  if (scene == SC_GAME) draw_game(dt);
}

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.size = (u16)sizeof SV; SV.cues = 1; SV.rng = 0x1234567u; }
void rw_init(uint32_t seed) {
  rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; build_art();
  for (int i = 0; i < RW_NCOLORS; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
  scene = SC_TITLE; sel = 0; memset(&TB, 0, sizeof TB);
}
void rw_wheel(int ticks) { wheelAcc += ticks; }
void rw_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_GAME) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; wh = 0; }
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_LADDER: scene_ladder(pr); break;
    case SC_SHOP: scene_shop(pr); break;
    case SC_HELP: scene_help(pr); break;
    case SC_INTRO: scene_intro(pr); break;
    case SC_GAME: scene_game(pr, btn, wh, dt); break;
    case SC_PAUSE: scene_pause(pr); break;
    case SC_FRAME: scene_frame(pr, dt); break;
    case SC_MATCH: scene_match(pr, dt); break;
  }
}
int rw_music(void) {
  switch (scene) {
    case SC_TITLE: case SC_LADDER: case SC_SHOP: case SC_HELP: case SC_MATCH: return 1;
    case SC_INTRO: case SC_GAME: case SC_PAUSE: case SC_FRAME: return 2 + venue();
  }
  return 0;
}
const uint8_t *rw_framebuffer(void) { return fb; }
#define DTILE 16
#define TCX (RW_W / DTILE)
#define TCY (RW_H / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
void rw_force_full(void) { tilesValid = 0; }
void rw_set_lowfx(int on) { SV.lowfx = (u8)on; }
int rw_dirty_rects(RwRect *out, int max) {
  int n = 0, full = !tilesValid;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * RW_W + tx * DTILE;
      for (int r = 0; r < DTILE; r++, p += RW_W) for (int q = 0; q < 16; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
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
  if (full == 2 || (full && max > 0)) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = RW_W; out[0].h = RW_H; return 1; }
  return n;
}
const uint32_t *rw_palette(void) { return PAL; }
const uint16_t *rw_palette565(void) { return PAL565; }
uint8_t *rw_save_data(void) { return (uint8_t *)&SV; }
uint32_t rw_save_size(void) { return sizeof SV; }
int rw_save_dirty(void) { int d = dirty; dirty = 0; return d; }
static int okf(float v, float a, float b) { return v >= a && v <= b; }
int rw_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER || s->size != sizeof SV) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.beaten > NOPP) SV.beaten = NOPP; SV.cues |= 1; if (SV.cue >= NCUE || !(SV.cues & (1 << SV.cue))) SV.cue = 0;
  if (SV.opp >= NOPP) SV.opp = 0; if (SV.venue >= NOPP) SV.venue = 0; if (SV.turn > 1) SV.turn = 0; if (SV.breaker > 1) SV.breaker = 0;
  if (SV.bih > 2) SV.bih = 1; if (SV.grp[0] > 2 || SV.grp[1] > 2) SV.grp[0] = SV.grp[1] = 0;
  if (SV.mode > MODE_PRAC) SV.mode = MODE_NONE;
  if (SV.mode == MODE_CPU && SV.opp > SV.beaten) SV.mode = MODE_NONE;
  for (int i = 0; i < 16; i++) if (SV.bon[i] && !(okf(SV.bx[i], X0 + BR - 1, X1 - BR + 1) && okf(SV.by[i], Y0 + BR - 1, Y1 - BR + 1))) SV.mode = MODE_NONE;
  if (SV.mode != MODE_NONE) restore_table();
  scene = SC_TITLE; sel = 0; memset(pfx, 0, sizeof pfx); return 1;
}

/* ================= desktop test hooks ================= */
#ifdef RW_TEST
int rwt_scene(void) { return scene; }
long rwt_steps(void) { return stepCount; }
long rwt_stepballs(void) { return stepBalls; }
int rwt_ph(void) { return ph; }
int rwt_turn(void) { return SV.turn; }
int rwt_mode(void) { return SV.mode; }
int rwt_score(int p) { return SV.score[p]; }
int rwt_grp(int p) { return SV.grp[p]; }
int rwt_left(void) { int n = 0; for (int i = 1; i < 16; i++) if (TB.b[i].on) n++; return n; }
u32 rwt_coins(void) { return SV.coins; }
int rwt_beaten(void) { return SV.beaten; }
void rwt_setbeaten(int b) { SV.beaten = (u8)b; }
void rwt_coinset(u32 c) { SV.coins = c; }
void rwt_cue(int c) { SV.cues |= (u8)(1 << c); SV.cue = (u8)c; }
void rwt_start(int mode, int opp) { start_match(mode, opp); scene = SC_GAME; }
void rwt_scene_set(int s) { scene = s; }
void rwt_seed(u32 s) { SV.rng = s | 1; }
const char *rwt_msg(void) { return ph == PH_MSG ? msg1 : ""; }
const char *rwt_msg2(void) { return ph == PH_MSG ? msg2 : ""; }
/* physics probe: one ball alone, returns where it stops */
void rwt_probe(float x, float y, float ang, float pow, float r, float s, float *ox, float *oy, float *t) {
  static Tab P; memset(&P, 0, sizeof P); P.b[0].on = 1; P.b[0].x = x; P.b[0].y = y; Log L; log_reset(&L);
  strike(&P, ang, pow, r, s, 0.5f, 700); float tt = 0;
  while (tab_moving(&P) && tt < 20) { tab_step(&P, 1.f / 240, &L); tt += 1.f / 240; }
  *ox = P.b[0].x; *oy = P.b[0].y; *t = tt;
}
/* cue ball hits a ball straight on: returns how far the cue ball ends up past (+) or short of (-) the contact point */
float rwt_drawtest(float roll, float pow) {
  static Tab P; memset(&P, 0, sizeof P); P.b[0].on = 1; P.b[0].x = 60; P.b[0].y = YM; P.b[1].on = 1; P.b[1].x = 160; P.b[1].y = YM; Log L; log_reset(&L);
  strike(&P, 0, pow, roll, 0, 0.5f, 700); tab_finish(&P, &L); return P.b[0].on ? P.b[0].x - 150 : -999;
}
/* the autopilot for a human turn: picks the computer player's best shot (with aim noise) and takes it */
static float botNoise = 0;
void rwt_noise(float n) { botNoise = n; }
int rwt_bot(void) {
  if (scene != SC_GAME) return 0;
  if (ph == PH_MSG) { begin_turn(); return 1; }
  if (ph == PH_RUN || ph == PH_AI) return 0;
  /* plan as the computer would, from this seat */
  u8 g1 = SV.grp[1]; SV.grp[1] = prac() ? 0 : SV.grp[SV.turn];
  u8 o = SV.opp; SV.opp = 7; int bih = SV.bih; ai_start(); while (aiI < aiN) ai_eval(&aiC[aiI++]); SV.opp = o; SV.grp[1] = g1; (void)bih;
  fire(aiBest.ang + gauss() * botNoise * D2R, aiBest.pow, aiBest.roll, 0, AIOFF, AIVMAX, 1); return 1;
}
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  TEXM__p = (void *)(memory + at); at += (sizeof *TEXM__p + 15) & ~15u;
  pfx__p = (void *)(memory + at); at += (sizeof *pfx__p + 15) & ~15u;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  aiC__p = (void *)(memory + at); at += (sizeof *aiC__p + 15) & ~15u;
  BSPR__p = (void *)(memory + at); at += (sizeof *BSPR__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  *(void **)&scr = (void *)fb;
  return at;
}
