/* Springstep engine. See sp.h. Plain C99, single file, no libc, no heap. */
#include "sp.h"
#ifdef SP_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);

#if defined(SP_FREESTANDING)
void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#endif

typedef uint8_t u8; typedef int8_t i8; typedef int16_t i16; typedef uint16_t u16; typedef int32_t i32; typedef uint32_t u32;

/* ================= math ================= */
#define PI 3.14159265f
#define TAU 6.2831853f
#define D2R 0.017453293f
#define G 9.8f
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
static const u32 PAL[32] = {
  0x0b0d12, 0x1b2233, 0x2f3b55, 0x4a5a78, 0x7d8aa3, 0xb9c3cf, 0xf4f1e8, 0x3d2a1e,
  0x6b4a2b, 0xa8794a, 0xd9b27a, 0x8c1a14, 0xe23b30, 0xff7a1a, 0xffc83d, 0xfff2a8,
  0x1f5e2c, 0x3e9b4f, 0x86c766, 0x0e3a5a, 0x1d6fb8, 0x4fb0ea, 0xa9dcf3, 0x2ee6d6,
  0x5a1638, 0xb34dff, 0xff8fc8, 0x9aa0a8, 0x5d636c, 0xc98c55, 0x7a5f43, 0xe9a6ff };
enum { INK, NIGHT, SLATE, STEEL, GREYB, LGREY, WHITE, DBROWN, BROWN, TAN, SAND, DRED, RED, ORANGE, YELLOW, PYELLOW,
  DGREEN, GREEN, LGREEN, DBLUE, BLUE, SKY, PSKY, CYAN, DMAG, PURPLE, PINK, RGREY, RDARK, DESERT, DIRT, LILAC, CLEAR = 255 };
static u16 PAL565[32];
static u8 (*fb__p)[SP_W * SP_H];
#define fb (*fb__p)

typedef struct { u8 *px; int w, h; } Surf;
static Surf scr = { 0, SP_W, SP_H };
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
    if (x > -CW * sc && x < SP_W) { const u8 *g = MED[glyph(*s)];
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

/* ================= Springstep: world =================
 * The world is a grid of 16 px tiles, 15 rows tall (the screen height), built column by column
 * from a short pattern string per song, into a ring buffer of 128 columns. Nothing else is stored. */
#define TS 16
#define ROWS 15
#define RING 128
#define PX 96              /* Tock's x on the screen */
#define HB 6               /* half size of Tock's hit box */
#define GRAV 1120.f
#define JUMPV 290.f
#define PADV 430.f
#define KUP 1500.f
#define KDN 1150.f
#define KMAX 220.f
#define VMAX 540.f
#define STEP (1.f / 240.f)
#define NLEV 6
#define ENDLESS NLEV
#define FLOOR0 12

enum { T_EMPTY, T_SOLID, T_BLOCK, T_SPUP, T_SPDN, T_PAD, T_RING, T_COG0, T_COG1, T_COG2 };
enum { CF_NONE, CF_RUN, CF_KITE, CF_FLIP, CF_FINISH };
enum { M_RUN, M_KITE, M_FLIP };
static u8 (*grid__p)[RING][ROWS];
#define grid (*grid__p)

static u8 colFlag[RING];

typedef struct {
  const char *name, *sub;
  u8 band[6];
  u8 gr, grHi, grDk, bl, blHi, blLo, sp, spHi, acc;
  u8 backdrop, root, minor, prog;
  u32 seed;
  float speed;
  const char *lvl;
} Song;

/* Pattern letters (spaces are ignored). Run: . rest  , short rest  s spike  d two spikes  t three spikes
 * b block  e block then spike  v spikes, blocks, spikes  u step up  n step down  g pit  p spring over a pit
 * P spring up a ledge  r ring over a pit  o cog in the next pattern  O high cog  k kite gate  f flip gate
 * Kite: h/H floor pillar  l/L ceiling pillar  y squeeze  z zigzag  s floor spikes  S ceiling spikes  K back to running
 * Flip: s floor spikes  S ceiling spikes  g floor gap  G ceiling gap  F back to running */
static const Song SONGS[NLEV] = {
  { "ATTIC LULLABY", "EASY", { NIGHT, DMAG, DBROWN, DBROWN, BROWN, INK }, TAN, SAND, BROWN, DESERT, SAND, BROWN, LGREY, WHITE, ORANGE, 0, 60, 0, 0, 11, 128.f,
    ". . . . s . . s . . s . s . . d . . s . s . . b . . b . s . . d . . u . s . . n . . g . . s . g . . o d . . s . . b . s . . u . . u . . n . n . . p . . s . . d . s . . g . . o p . . t . . s . s . . u . d . n . . g . s . . b . b . . O p . . s . s . d . . t . . . ." },
  { "CLOCKWORK TICK", "NORMAL", { INK, NIGHT, NIGHT, SLATE, SLATE, INK }, STEEL, GREYB, SLATE, RGREY, LGREY, RDARK, YELLOW, PYELLOW, YELLOW, 1, 62, 1, 4, 23, 136.f,
    ". . . . s . d . . b . e . . u . s . n . . r . . s . s . . r . . d . . P . s . . n . n . n . . t . . o r . . v . . g . s . . p . . e . . r . s . . u . u . . d . . n . n . . t . s . . o P . . s . n . . g . r . . v . . d . s . . t . . O r . . s . . . ." },
  { "PAPER GARDEN", "NORMAL", { PSKY, PSKY, SKY, SKY, BLUE, DBLUE }, DGREEN, GREEN, INK, PINK, WHITE, DMAG, WHITE, PSKY, PINK, 2, 65, 0, 1, 37, 140.f,
    ". . . . s . s . . d . . b . . k . . . h . . l . . h . . . l . . h . l . . o y . . . s . S . . h . K . . . s . d . . r . . g . . k . . h . l . h . l . . z . . y . y . . O H . . L . . K . . . t . . p . . s . d . . k . . h . L . H . l . . y . . s . S . . o h . . K . . . s . . . ." },
  { "GUTTER RAG", "HARD", { INK, NIGHT, DBLUE, DBLUE, SLATE, INK }, RDARK, RGREY, INK, BLUE, SKY, DBLUE, CYAN, WHITE, CYAN, 3, 57, 1, 2, 41, 148.f,
    ". . . . s . d . . f . . . s . . S . . s . . S . . . g . . G . . F . . s . r . . b . . f . . s . . S . . o s . . S . g . . S . s . . F . . d . . t . . k . . h . l . y . . K . . f . . s . S . s . S . . O g . . G . . F . . d . . r . . o t . . . ." },
  { "MOON WALTZ", "HARD", { INK, NIGHT, DMAG, DMAG, NIGHT, INK }, DMAG, PURPLE, INK, LILAC, WHITE, PURPLE, PYELLOW, WHITE, LILAC, 4, 64, 0, 3, 53, 152.f,
    ". . . . d . s . e . . r . . v . . u . s . n . . k . . z . y . . h . L . . K . . f . . s . S . g . G . . F . . o r . . t . . P . e . . n . n . n . . k . . l . h . y . y . . O L . . H . . K . . t . . r . . v . . f . . s . . S . . s . S . . G . . o F . . d . . p . . t . . . ." },
  { "MIDNIGHT CHIME", "HARDER", { INK, INK, NIGHT, NIGHT, DMAG, INK }, DRED, RED, INK, RDARK, RGREY, INK, ORANGE, YELLOW, RED, 5, 59, 1, 5, 67, 164.f,
    ". . . . t . e . . v . . r . . d . s . . P . t . . n . n . n . . k . . z . y . . H . L . z . . K . . f . . s . S . s . S . . o g . G . . F . . r . . v . . e . . t . . k . . y . y . . o L . H . . K . . u . t . . n . . r . . f . . S . s . . G . g . . O s . S . . F . . p . . t . . d . . . ." },
};
static const Song ENDS = { "WIND-DOWN", "ENDLESS", { INK, NIGHT, SLATE, DBLUE, NIGHT, INK }, SLATE, STEEL, INK, TAN, SAND, BROWN, LGREY, WHITE, LGREEN, 6, 60, 0, 0, 91, 128.f, "" };

/* ================= generator ================= */
typedef struct { const char *src; int pos, col, F, C, mode, cogPend, cogN, done, endless, finishCol, sinceSpecial, section, pend, lastHard, lastFlip; u32 rng; } Gen;
static Gen GN;
static const Song *SG = &SONGS[0];
static void col_base(int c) {
  u8 *g = grid[c & (RING - 1)];
  for (int r = 0; r < ROWS; r++) g[r] = (u8)((r >= GN.F || (GN.C >= 0 && r <= GN.C)) ? T_SOLID : T_EMPTY);
  colFlag[c & (RING - 1)] = CF_NONE;
}
static void put(int c, int r, int t) { if (r >= 0 && r < ROWS) grid[c & (RING - 1)][r] = (u8)t; }
static void pit(int c) { for (int r = GN.F; r < ROWS; r++) put(c, r, T_EMPTY); }
static void unceil(int c) { for (int r = 0; r <= GN.C; r++) put(c, r, T_EMPTY); }
static void emit(char ch) {
  int c = GN.col, F = GN.F, L = 4, cogRow = F - 3, cogHard = -99;
  if (ch == 'o' || ch == 'O') { GN.cogPend = ch == 'o' ? 1 : 2; return; }
  if (GN.mode == M_RUN) {
    switch (ch) {
      case ',': L = 2; break;
      case 'd': L = 6; break;
      case 't': case 'e': case 'v': case 'r': case 'p': case 'P': L = 8; break;
      case 'b': case 'g': L = 6; break;
      case 'u': if (GN.F > 6) GN.F--; break;
      case 'n': if (GN.F < FLOOR0) GN.F++; break;
      case 'k': GN.C = 2; GN.mode = M_KITE; break;
      case 'f': GN.C = 4; GN.mode = M_FLIP; break;
      default: break;
    }
    for (int i = 0; i < L; i++) col_base(c + i);
    F = GN.F;
    switch (ch) {
      case 's': put(c, F - 1, T_SPUP); break;
      case 'd': put(c, F - 1, T_SPUP); put(c + 1, F - 1, T_SPUP); break;
      case 't': for (int i = 0; i < 3; i++) put(c + i, F - 1, T_SPUP); break;
      case 'b': put(c, F - 1, T_BLOCK); put(c + 1, F - 1, T_BLOCK); break;
      case 'e': put(c, F - 1, T_BLOCK); put(c + 1, F - 1, T_BLOCK); put(c + 2, F - 1, T_SPUP); break;
      case 'v': put(c, F - 1, T_SPUP); put(c + 1, F - 1, T_SPUP); put(c + 2, F - 1, T_BLOCK); put(c + 3, F - 1, T_BLOCK); put(c + 4, F - 1, T_SPUP); put(c + 5, F - 1, T_SPUP); break;
      case 'g': for (int i = 0; i < 3; i++) pit(c + i); break;
      case 'p': put(c, F - 1, T_PAD); for (int i = 1; i <= 4; i++) pit(c + i); cogRow = F - 5; cogHard = F - 6; break;
      case 'P':
        put(c, F - 1, T_PAD);
        if (F >= 9) { GN.F -= 3; for (int i = 3; i < L; i++) col_base(c + i); }
        else for (int i = 1; i <= 4; i++) pit(c + i);
        cogRow = F - 6; break;
      case 'r': for (int i = 0; i < 6; i++) pit(c + i); put(c + 1, F - 3, T_RING); cogRow = F - 5; break;
      case 'k': colFlag[c & (RING - 1)] = CF_KITE; break;
      case 'f': colFlag[c & (RING - 1)] = CF_FLIP; break;
      default: break;
    }
  } else if (GN.mode == M_KITE) {
    switch (ch) { case ',': L = 2; break; case 'h': case 'H': case 'l': case 'L': L = 6; break; case 'y': L = 8; break; case 'z': L = 10; break; default: break; }
    for (int i = 0; i < L; i++) col_base(c + i);
    cogRow = 7;
    switch (ch) {
      case 'h': case 'H': { int top = ch == 'h' ? 8 : 6; for (int i = 1; i <= 2; i++) { for (int r = top; r < F; r++) put(c + i, r, T_BLOCK); put(c + i, top - 1, T_SPUP); } cogRow = top - 3; cogHard = top - 2; break; }
      case 'l': case 'L': { int bot = ch == 'l' ? 6 : 8; for (int i = 1; i <= 2; i++) { for (int r = GN.C + 1; r <= bot; r++) put(c + i, r, T_BLOCK); put(c + i, bot + 1, T_SPDN); } cogRow = bot + 3; cogHard = bot + 2; break; }
      case 'y': for (int i = 0; i < 8; i++) { for (int r = 9; r < F; r++) put(c + i, r, T_BLOCK); for (int r = GN.C + 1; r <= 5; r++) put(c + i, r, T_BLOCK); } cogRow = 7; break;
      case 'z': for (int i = 1; i <= 2; i++) { for (int r = 8; r < F; r++) put(c + i, r, T_BLOCK); put(c + i, 7, T_SPUP); }
                for (int i = 6; i <= 7; i++) { for (int r = GN.C + 1; r <= 6; r++) put(c + i, r, T_BLOCK); put(c + i, 7, T_SPDN); } break;
      case 's': for (int i = 0; i < 4; i++) put(c + i, F - 1, T_SPUP); break;
      case 'S': for (int i = 0; i < 4; i++) put(c + i, GN.C + 1, T_SPDN); break;
      case 'K': for (int i = 0; i < L; i++) unceil(c + i); colFlag[c & (RING - 1)] = CF_RUN; GN.mode = M_RUN; GN.C = -1; break;
      default: break;
    }
  } else {
    if (ch == ',') L = 2;
    for (int i = 0; i < L; i++) col_base(c + i);
    cogRow = 8;
    switch (ch) {
      case 's': for (int i = 0; i < 4; i++) put(c + i, F - 1, T_SPUP); break;
      case 'S': for (int i = 0; i < 4; i++) put(c + i, GN.C + 1, T_SPDN); break;
      case 'g': for (int i = 0; i < 4; i++) pit(c + i); break;
      case 'G': for (int i = 0; i < 4; i++) unceil(c + i); break;
      case 'F': for (int i = 0; i < L; i++) unceil(c + i); colFlag[c & (RING - 1)] = CF_RUN; GN.mode = M_RUN; GN.C = -1; break;
      default: break;
    }
  }
  if (GN.cogPend && ch != '.' && ch != ',') {
    int row = (GN.cogPend == 2 && cogHard > -99) ? cogHard : cogRow;
    if (row < 1) row = 1;
    put(c + 1, row, T_COG0 + (GN.cogN < 3 ? GN.cogN : 2)); GN.cogN++; GN.cogPend = 0;
  }
  GN.col += L;
}
static u32 grng(void) { GN.rng ^= GN.rng << 13; GN.rng ^= GN.rng >> 17; GN.rng ^= GN.rng << 5; return GN.rng; }
/* endless: pick the next pattern at random; harder ones show up as the run goes on */
static char endless_next(void) {
  int d = GN.col / 160;   /* difficulty step every 160 columns */
  if (GN.lastHard) { GN.lastHard = 0; return (GN.mode != M_RUN || d < 3 || (grng() & 1)) ? '.' : ','; }
  if (GN.mode == M_KITE) { if (GN.section-- <= 0) return 'K'; const char *p = d < 3 ? "hlhls" : "hlHLyzsS"; int n = 0; while (p[n]) n++; GN.lastHard = 1; return p[grng() % n]; }
  if (GN.mode == M_FLIP) { if (GN.section-- <= 0) return 'F'; const char *p = GN.lastFlip == 's' ? "SSG" : "ssg"; char c = p[grng() % 3]; GN.lastFlip = c == 'S' || c == 'G' ? 'S' : 's'; GN.lastHard = 1; return c; }
  if (GN.sinceSpecial > 14 && d >= 2 && (grng() % 5) == 0) { GN.sinceSpecial = 0; GN.section = 4 + (int)(grng() % 3) + d / 3; GN.lastHard = 1; GN.lastFlip = 'S'; return (grng() & 1) ? 'k' : 'f'; }
  GN.sinceSpecial++;
  const char *pool = d < 1 ? "ssdbung" : d < 2 ? "sdbungpter" : "sdtbeuvngprP";
  int n = 0; while (pool[n]) n++;
  char c = pool[grng() % n];
  if (c == 'n' && GN.F >= FLOOR0) c = 's'; if (c == 'u' && GN.F <= 7) c = 'n';
  GN.lastHard = 1;
  return c;
}
static void gen_one(void) {
  if (GN.done) { col_base(GN.col); GN.col++; return; }
  char ch;
  if (GN.pend) { ch = (char)GN.pend; GN.pend = 0; }
  else if (GN.endless) ch = endless_next();
  else {
    ch = GN.src[GN.pos];
    while (ch == ' ') ch = GN.src[++GN.pos];
    if (!ch) { for (int i = 0; i < 12; i++) col_base(GN.col + i); colFlag[GN.col & (RING - 1)] = CF_FINISH; GN.finishCol = GN.col; GN.col += 12; GN.done = 1; return; }
    GN.pos++;
  }
  if ((ch == 'k' || ch == 'f') && GN.F < FLOOR0 && GN.mode == M_RUN) { GN.pend = ch; emit('n'); return; }
  emit(ch);
}
static void gen_to(int col) { while (GN.col < col) gen_one(); }
static void gen_reset(int lev, u32 seed) {
  memset(&GN, 0, sizeof GN); GN.F = FLOOR0; GN.C = -1; GN.finishCol = -1; GN.rng = seed | 1u;
  if (lev == ENDLESS) { GN.endless = 1; SG = &ENDS; } else { GN.src = SONGS[lev].lvl; SG = &SONGS[lev]; }
  for (int i = 0; i < 8; i++) col_base(i);   /* a short run-up */
  GN.col = 8;
}
static int level_length(int lev) { gen_reset(lev, 1); while (!GN.done) gen_one(); return GN.finishCol; }
static int tile(int c, int r) {
  if (r < 0 || r >= ROWS || c < 0 || c < GN.col - RING) return T_EMPTY;
  if (c >= GN.col) return r >= FLOOR0 ? T_SOLID : T_EMPTY;
  return grid[c & (RING - 1)][r];
}
static int col_flag(int c) { if (c < 0 || c >= GN.col || c < GN.col - RING) return 0; return colFlag[c & (RING - 1)]; }
static int is_solid(int t) { return t == T_SOLID || t == T_BLOCK; }

/* ================= Tock, the runner ================= */
typedef struct { float x, y, vy, gs, coy, buf, padCd, t; i16 ringUsed; u8 mode, ground, held, cogs, dead, done; } Run;
enum { F_DEAD = 1, F_DONE = 2, F_JUMP = 4, F_LAND = 8, F_PAD = 16, F_RING = 32, F_PORTAL = 64, F_COG = 128, F_FLIP = 256 };
static float levSpeed = 128.f; static int endlessOn = 0;
static float run_speed(const Run *r) { if (!endlessOn) return levSpeed; float s = 128.f + 4.f * (float)(int)(r->t / 15.f); return s > 176.f ? 176.f : s; }
static int ovl(float ax0, float ay0, float ax1, float ay1, float bx0, float by0, float bx1, float by1) { return ax0 < bx1 && ax1 > bx0 && ay0 < by1 && ay1 > by0; }
static int step(Run *R, int held, float dt) {
  int fl = 0, pressed = held && !R->held; R->held = (u8)held;
  if (pressed) R->buf = 0.12f; else if (R->buf > 0) R->buf -= dt;
  if (R->padCd > 0) R->padCd -= dt;
  R->t += dt;
  float ox = R->x; R->x += run_speed(R) * dt;
  int c0 = (int)floor_(ox / TS), c1 = (int)floor_(R->x / TS);
  for (int c = c0 + 1; c <= c1; c++) {
    int f = col_flag(c);
    if (f == CF_KITE) { if (R->mode != M_KITE) fl |= F_PORTAL; R->mode = M_KITE; R->gs = 1; }
    else if (f == CF_FLIP) { if (R->mode != M_FLIP) fl |= F_PORTAL; R->mode = M_FLIP; }
    else if (f == CF_RUN) { if (R->mode != M_RUN || R->gs < 0) fl |= F_PORTAL; R->mode = M_RUN; R->gs = 1; }
    else if (f == CF_FINISH) { R->done = 1; fl |= F_DONE; }
  }
  /* running into the side of something */
  {
    float x0 = R->x - HB, x1 = R->x + HB, y0 = R->y - HB, y1 = R->y + HB;
    for (int c = (int)floor_(x0 / TS); c <= (int)floor_((x1 - 0.01f) / TS); c++)
      for (int r = (int)floor_(y0 / TS); r <= (int)floor_((y1 - 0.01f) / TS); r++)
        if (is_solid(tile(c, r))) { float top = (float)(r * TS), bot = top + TS; if (y1 - top > 4.f && bot - y0 > 4.f) { R->dead = 1; return fl | F_DEAD; } }
  }
  float gs = R->gs;
  if (R->mode == M_RUN) {
    if ((R->buf > 0 || held) && R->coy > 0 && R->vy * gs >= -1) { R->vy = -JUMPV * gs; R->coy = 0; R->buf = 0; R->ground = 0; fl |= F_JUMP; }
    R->vy += GRAV * gs * dt;
  } else if (R->mode == M_KITE) {
    R->vy += (held ? -KUP : KDN) * dt; R->vy = clampf(R->vy, -KMAX, KMAX);
  } else {
    if (R->buf > 0 && R->coy > 0) { R->gs = -R->gs; gs = R->gs; R->vy = 60.f * gs; R->coy = 0; R->buf = 0; R->ground = 0; fl |= F_FLIP; }
    R->vy += GRAV * 1.1f * gs * dt;
  }
  R->vy = clampf(R->vy, -VMAX, VMAX);
  R->y += R->vy * dt;
  int land = 0, wasG = R->ground;
  {
    float x0 = R->x - HB, x1 = R->x + HB;
    for (int c = (int)floor_(x0 / TS); c <= (int)floor_((x1 - 0.01f) / TS); c++)
      for (int r = (int)floor_((R->y - HB) / TS); r <= (int)floor_((R->y + HB - 0.01f) / TS); r++) {
        if (!is_solid(tile(c, r))) continue;
        float top = (float)(r * TS), bot = top + TS, y0 = R->y - HB, y1 = R->y + HB;
        if (!(y1 > top && y0 < bot)) continue;
        float pt = y1 - top, pb = bot - y0;
        if (pt > 8.f && pb > 8.f) { R->dead = 1; return fl | F_DEAD; }
        if (pt <= pb) { R->y -= pt; if (R->vy > 0) R->vy = 0; if (gs > 0) land = 1; }
        else { R->y += pb; if (R->vy < 0) R->vy = 0; if (gs < 0) land = 1; }
      }
  }
  R->ground = (u8)land;
  if (land) { R->coy = 0.07f; if (!wasG) fl |= F_LAND; } else if (R->coy > 0) R->coy -= dt;
  /* spikes, springs, rings, cogs */
  {
    float x0 = R->x - HB, x1 = R->x + HB, y0 = R->y - HB, y1 = R->y + HB;
    for (int c = (int)floor_((x0 - 8) / TS); c <= (int)floor_((x1 + 8) / TS); c++)
      for (int r = (int)floor_((y0 - 8) / TS); r <= (int)floor_((y1 + 8) / TS); r++) {
        int t = tile(c, r); if (t == T_EMPTY || t == T_SOLID || t == T_BLOCK) continue;
        float tx = (float)(c * TS), ty = (float)(r * TS);
        if (t == T_SPUP) { if (ovl(x0 + 1, y0 + 1, x1 - 1, y1 - 1, tx + 4, ty + 6, tx + 12, ty + 16)) { R->dead = 1; return fl | F_DEAD; } }
        else if (t == T_SPDN) { if (ovl(x0 + 1, y0 + 1, x1 - 1, y1 - 1, tx + 4, ty, tx + 12, ty + 10)) { R->dead = 1; return fl | F_DEAD; } }
        else if (t == T_PAD) { if (R->padCd <= 0 && ovl(x0, y0, x1, y1, tx + 1, ty + 10, tx + 15, ty + 16)) { R->vy = R->mode == M_KITE ? -KMAX : -PADV * gs; R->padCd = 0.25f; R->coy = 0; R->ground = 0; fl |= F_PAD; } }
        else if (t == T_RING) { float dx = R->x - (tx + 8), dy = R->y - (ty + 8);
          if (dx * dx + dy * dy < 17.f * 17.f && R->buf > 0 && R->ringUsed != c) { R->buf = 0; R->ringUsed = (i16)c; fl |= F_RING;
            if (R->mode == M_FLIP) { R->gs = -R->gs; R->vy = 60.f * R->gs; } else R->vy = -JUMPV * gs; R->coy = 0; } }
        else if (t >= T_COG0 && t <= T_COG2) { float dx = R->x - (tx + 8), dy = R->y - (ty + 8); int bit = 1 << (t - T_COG0);
          if (dx * dx + dy * dy < 13.f * 13.f && !(R->cogs & bit)) { R->cogs |= (u8)bit; fl |= F_COG; } }
      }
  }
  if (R->y > SP_H + 24 || R->y < -24) { R->dead = 1; return fl | F_DEAD; }
  return fl;
}
static void run_start(Run *R) { memset(R, 0, sizeof *R); R->x = 3 * TS; R->y = FLOOR0 * TS - HB; R->gs = 1; R->ground = 1; R->coy = 0.07f; R->ringUsed = -1; R->held = 1; }

/* ================= save ================= */
#define MAGIC 0x53505354u
#define VER 1
#define NLOOK 8
typedef struct {
  u32 magic; u16 ver; u8 mute, lowfx;
  u8 best[NLEV], bestP[NLEV], cogs[NLEV], clear[NLEV];
  u32 tries[NLEV];
  u32 endBest, endTries, jumps, playT;
  u8 look, seenLooks, tipDone, pad;
} Save;
static Save SV;
static int dirty = 0;

/* ================= music ================= */
static const u8 SCALES[2][7] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 } };
static const u8 PROGS[6][4] = { { 0, 5, 3, 4 }, { 0, 4, 5, 3 }, { 5, 3, 0, 4 }, { 0, 3, 4, 3 }, { 0, 6, 5, 6 }, { 0, 5, 6, 4 } };
static const u8 RHY[8] = { 0xB5, 0x6D, 0xAB, 0x5B, 0x9D, 0xD5, 0x77, 0xAD };
static u16 sndv[32]; static int sndh = 0, sndt = 0;
static void sndx(int v) { int n = (sndt + 1) & 31; if (n != sndh) { sndv[sndt] = (u16)v; sndt = n; } }
static void snd(int s) { sndx(s); }
static int deg_midi(int root, int minor, int d) { int o = 0; while (d < 0) { d += 7; o--; } o += d / 7; d %= 7; return root + SCALES[minor][d] + 12 * o; }
static void music_slot(const Song *s, int slot) {
  if (slot < 0) return;
  int e = slot & 7, bar = (slot >> 3) & 7, ch = PROGS[s->prog][bar & 3], phrase = bar >> 1, form = phrase == 2;
  u32 h0 = s->seed * 2654435761u + (u32)form * 977u; h0 ^= h0 >> 15;
  u8 mask = (u8)(RHY[(h0 >> 5) & 7] | 1);
  if (mask & (1 << e)) {
    u32 h = (h0 ^ (u32)(e * 0x9E37 + (bar & 1) * 0x51ED)) * 2246822519u; h ^= h >> 13;
    int deg = ch + (int)(h % 3) * 2 + 7;
    if ((e & 1) && (h & 0x100)) deg += (h & 0x200) ? 1 : -1;
    if (bar == 7 && e >= 4) deg = 7 + (e == 4 ? 4 : e == 6 ? 2 : 0);
    sndx(1000 + deg_midi(s->root, s->minor, deg));
  }
  if (e == 0) sndx(2000 + deg_midi(s->root - 24, s->minor, ch));
  if (e == 4) sndx(2000 + deg_midi(s->root - 24, s->minor, ch + 4));
  if (e == 0 || e == 4) sndx(3000); else if (e & 1) sndx(3001);
}
int sp_next_sound(void) {
  while (sndh != sndt) { int s = sndv[sndh]; sndh = (sndh + 1) & 31; if (!SV.mute) return s; }
  return SSND_NONE;
}

/* ================= state ================= */
enum { SC_TITLE, SC_SONGS, SC_PLAY, SC_PAUSE, SC_CLEAR, SC_LOOKS, SC_HELP };
static int scene = SC_TITLE, sel = 0, scroll = 0, pauseSel = 0, lookSel = 0, helpPage = 0;
static int lev = 0, practice = 0, finishCol = 0, attempt = 0, needRelease = 0;
static Run R;
static Run cps[4]; static int ncp = 0; static float cpT = 0, sinceSpawn = 0;
static float camX = 0, deadT = 0, clearT = 0, T = 0, acc = 0, tipT = 0, menuSlotT = 0;
static int lastSlot = -1, menuSlot = -1, newCogs = 0, unlockedNow = -1;
static const char *tip = 0;
static u32 prevBtn = 0; static int wheelAcc = 0, menuAcc = 0, nav = 0;
static int lowfx = 0;
typedef struct { float x, y, vx, vy, life; u8 c, kind; } Part;
static Part (*parts__p)[48];
#define parts (*parts__p)

static void part(float x, float y, float vx, float vy, float life, int c, int kind) {
  int n = lowfx ? 16 : 48; for (int i = 0; i < n; i++) if (parts[i].life <= 0) { parts[i].x = x; parts[i].y = y; parts[i].vx = vx; parts[i].vy = vy; parts[i].life = life; parts[i].c = (u8)c; parts[i].kind = (u8)kind; return; }
}

/* looks */
typedef struct { const char *name; u8 body, shade, key, ear; u8 needSongs, needCogs; } Look;
static const Look LOOKS[NLOOK] = {
  { "TIN", LGREY, GREYB, YELLOW, PINK, 0, 0 }, { "COPPER", DESERT, BROWN, YELLOW, PINK, 1, 0 }, { "BRASS", YELLOW, ORANGE, LGREY, PINK, 0, 3 },
  { "JADE", LGREEN, GREEN, YELLOW, PINK, 2, 0 }, { "RUBY", RED, DRED, YELLOW, PINK, 0, 6 }, { "NIGHT", STEEL, SLATE, CYAN, LILAC, 4, 0 },
  { "GOLD", PYELLOW, YELLOW, WHITE, ORANGE, 0, 12 }, { "STARLIGHT", WHITE, LILAC, CYAN, PINK, 0, 18 } };
static int songs_cleared(void) { int n = 0; for (int i = 0; i < NLEV; i++) n += SV.clear[i] ? 1 : 0; return n; }
static int cogs_total(void) { int n = 0; for (int i = 0; i < NLEV; i++) n += __builtin_popcount(SV.cogs[i]); return n; }
static int look_open(int k) { return songs_cleared() >= LOOKS[k].needSongs && cogs_total() >= LOOKS[k].needCogs; }
static int song_open(int k) { return k == 0 || SV.clear[k - 1] || SV.best[k - 1] >= 100 || SV.bestP[k - 1] >= 100; }
static int next_look(void) { for (int k = 0; k < NLOOK; k++) if (!look_open(k)) return k; return -1; }

/* ================= drawing helpers ================= */
static u8 (*sprBuf__p)[24 * 24];
#define sprBuf (*sprBuf__p)
 static Surf sprS = { 0, 24, 24 };
static const u8 STARCYC[6] = { WHITE, PSKY, LILAC, PINK, PYELLOW, CYAN };
/* Tock, a wind-up tin mouse, painted into a 24x24 buffer. frame: 0/1 running, 2 in the air */
static void tock_paint(int look, int frame, int keyTurn, int silhouette) {
  Surf *o = S_; S_ = &sprS; memset(sprBuf, CLEAR, sizeof sprBuf);
  const Look *L = &LOOKS[look];
  int body = look == 7 ? STARCYC[(int)(T * 5) % 6] : L->body, shade = L->shade, key = L->key, ear = L->ear;
  if (silhouette) body = shade = key = ear = RDARK;
  /* tail */
  line(5, 16, 2, 15, INK); line(2, 15, 1, 12, INK); pset(2, 11, INK);
  /* legs */
  if (frame == 0) { line(8, 19, 6, 21, INK); line(14, 19, 16, 21, INK); }
  else if (frame == 1) { line(10, 19, 10, 21, INK); line(13, 19, 13, 21, INK); }
  else { line(8, 19, 7, 20, INK); line(14, 19, 16, 19, INK); }
  /* body */
  ellf(11, 15, 7, 5, INK); ellf(11, 15, 6, 4, body); hline(7, 15, 18, shade); hline(8, 14, 17, shade);
  pset(8, 13, silhouette ? body : WHITE);
  /* head and snout */
  ellf(17, 13, 5, 5, INK); ellf(17, 13, 4, 4, body);
  rectf(20, 12, 3, 4, INK); rectf(20, 13, 3, 2, body); pset(23, 13, INK); pset(23, 14, INK); pset(22, 13, silhouette ? body : PINK);
  pset(18, 16, shade); pset(19, 16, shade);
  /* ear */
  ellf(15, 8, 3, 3, INK); ellf(15, 8, 2, 2, body); pset(15, 8, ear); pset(16, 9, ear);
  /* eye */
  pset(18, 11, INK); pset(18, 12, INK); pset(19, 11, silhouette ? INK : WHITE);
  /* wind-up key on the back */
  { static const int W[4] = { 3, 2, 0, 2 }; int w = W[keyTurn & 3];
    pset(9, 10, INK); pset(9, 9, key); pset(9, 8, key);
    rectf(9 - w - 1, 4, 2 * w + 3, 4, INK); rectf(9 - w, 5, 2 * w + 1, 2, key); if (w) pset(9, 5, INK); }
  S_ = o;
}
static void blit_spr(int x0, int y0, int flipV, int sc) {
  for (int j = 0; j < 24; j++) for (int i = 0; i < 24; i++) {
    u8 c = sprBuf[(flipV ? 23 - j : j) * 24 + i]; if (c == CLEAR) continue;
    if (sc == 1) pset(x0 + i, y0 + j, c); else rectf(x0 + i * sc, y0 + j * sc, sc, sc, c);
  }
}
static void cog_icon(int cx, int cy, int c, int hollow, float rot) {
  for (int k = 0; k < 8; k++) { float a = rot + k * (TAU / 8); int x = cx + (int)(cos_(a) * 5.5f + (cos_(a) > 0 ? .5f : -.5f)), y = cy + (int)(sin_(a) * 5.5f + (sin_(a) > 0 ? .5f : -.5f)); pset(x, y, c); }
  if (hollow) { ello(cx, cy, 4, 4, c); return; }
  circf(cx, cy, 4, c); circf(cx, cy, 1, INK);
}
static void draw_bg_(const Song *s, int deco) {
  for (int y = 0; y < SP_H; y++) {
    int b = y / 40, f = y % 40;
    if (b < 5 && f >= 32) ditherh(0, SP_W - 1, y, s->band[b], s->band[b + 1], (f - 31) * 2);
    else hline(0, SP_W - 1, y, s->band[b]);
  }
  for (int i = 0; i < 40; i++) { int x = (int)(hash2(i, s->backdrop) * 320), y = 18 + (int)(hash2(i, 77) * 90); if (s->backdrop != 2 && s->backdrop != 0) pset(x, y, i % 5 ? STEEL : WHITE); }
  if (!deco) return;
  switch (s->backdrop) {
    case 0: /* attic: a round window with the moon in it, and beams */
      rectf(0, 22, 320, 6, DBROWN); rectf(0, 28, 320, 1, INK);
      circf(250, 84, 30, DBROWN); circf(250, 84, 26, NIGHT); for (int i = 0; i < 10; i++) pset(230 + (int)(hash2(i, 3) * 40), 64 + (int)(hash2(i, 4) * 40), STEEL);
      circf(258, 76, 9, PYELLOW); circf(262, 73, 8, NIGHT); rectf(248, 58, 4, 52, DBROWN); rectf(224, 82, 52, 4, DBROWN); ello(250, 84, 26, 26, BROWN); break;
    case 1: { /* clockwork: a big clock face whose minute hand creeps */
      circf(236, 92, 44, STEEL); circf(236, 92, 40, SLATE); ello(236, 92, 44, 44, GREYB);
      for (int k = 0; k < 12; k++) { float a = k * (TAU / 12); pset(236 + (int)(cos_(a) * 35), 92 + (int)(sin_(a) * 35), LGREY); pset(236 + (int)(cos_(a) * 34), 92 + (int)(sin_(a) * 34), LGREY); }
      float m = -PI / 2 + TAU * (float)((int)(T / 2) % 60) / 60.f; line(236, 92, 236 + (int)(cos_(m) * 30), 92 + (int)(sin_(m) * 30), LGREY);
      line(236, 92, 236 + 14, 92 - 10, GREYB); circf(236, 92, 2, YELLOW); break; }
    case 2: /* paper garden: a paper sun and folded clouds */
      for (int k = 0; k < 12; k++) { float a = k * (TAU / 12); line(64 + (int)(cos_(a) * 22), 60 + (int)(sin_(a) * 22), 64 + (int)(cos_(a) * 30), 60 + (int)(sin_(a) * 30), PYELLOW); }
      circf(64, 60, 18, YELLOW); circf(64, 60, 15, PYELLOW);
      trif(180, 70, 230, 70, 205, 52, WHITE); trif(205, 52, 230, 70, 250, 62, PSKY); trif(260, 110, 300, 110, 284, 96, WHITE); break;
    case 3: /* gutter: rooftops and lit windows far away */
      for (int i = 0; i < 9; i++) { int x = i * 38 - 6, h = 40 + (int)(hash2(i, 9) * 50); rectf(x, 170 - h, 34, h + 30, NIGHT);
        for (int w = 0; w < 6; w++) if (hash2(i, w) > 0.5f) rectf(x + 5 + (w % 3) * 9, 178 - h + (w / 3) * 14, 4, 6, hash2(w, i) > .3f ? YELLOW : ORANGE); } break;
    case 4: /* moon waltz */
      circf(248, 70, 34, SAND); circf(248, 70, 31, PYELLOW); circf(236, 60, 6, SAND); circf(258, 84, 4, SAND); circf(262, 58, 3, SAND); break;
    case 5: /* midnight: the great bell */
      ellf(240, 70, 26, 8, RDARK); rectf(214, 70, 52, 50, RDARK); ellf(240, 120, 38, 8, RDARK); rectf(236, 52, 8, 12, RDARK); circf(240, 126, 6, DRED); break;
    default: { /* wind-down: one slowly turning gear */
      float a = T * 0.3f; circf(250, 80, 34, SLATE); for (int k = 0; k < 10; k++) { float b = a + k * (TAU / 10); circf(250 + (int)(cos_(b) * 36), 80 + (int)(sin_(b) * 36), 5, SLATE); }
      circf(250, 80, 12, NIGHT); break; }
  }
}
static void draw_bg(const Song *s) { draw_bg_(s, 1); }
static int beatPulse = 0;
static void draw_tile(int t, int c, int r, int sx, int sy) {
  const Song *s = SG;
  if (t == T_SOLID) {
    int up = r > 0 && !is_solid(tile(c, r - 1)), dn = r < ROWS - 1 && !is_solid(tile(c, r + 1));
    int lf = !is_solid(tile(c - 1, r)), rt = !is_solid(tile(c + 1, r));
    for (int y = 0; y < TS; y++) {
      int Y = r * TS + y, col = (Y % 8 == 7) ? s->grDk : s->gr;
      if (up && y == 0) col = INK; else if (up && y <= 2) col = s->grHi;
      if (dn && y == 15) col = INK; else if (dn && y >= 13) col = s->grHi;
      hline(sx, sx + TS - 1, sy + y, col);
    }
    if (lf) for (int y = 0; y < TS; y++) pset(sx, sy + y, INK);
    if (rt) for (int y = 0; y < TS; y++) pset(sx + 15, sy + y, INK);
  } else if (t == T_BLOCK) {
    rectf(sx, sy, TS, TS, s->bl); recto(sx, sy, TS, TS, INK);
    hline(sx + 1, sx + 14, sy + 1, s->blHi); for (int y = 1; y < 15; y++) pset(sx + 1, sy + y, s->blHi);
    hline(sx + 1, sx + 14, sy + 14, s->blLo); for (int y = 2; y < 15; y++) pset(sx + 14, sy + y, s->blLo);
    rectf(sx + 6, sy + 6, 4, 4, s->blLo); pset(sx + 6, sy + 6, s->blHi);
  } else if (t == T_SPUP || t == T_SPDN) {
    for (int k = 0; k < 14; k++) {
      int y = t == T_SPUP ? sy + 2 + k : sy + 13 - k, hw = (k + 2) / 2, x0 = sx + 8 - hw, x1 = sx + 7 + hw;
      if (x0 > sx + 1 + 0) {} hline(x0, x1, y, s->sp); pset(x0, y, INK); pset(x1, y, INK); if (x1 - x0 > 3) pset(x0 + 1, y, s->spHi);
    }
    hline(sx + 1, sx + 14, t == T_SPUP ? sy + 15 : sy, INK); pset(sx + 7, t == T_SPUP ? sy + 1 : sy + 14, INK); pset(sx + 8, t == T_SPUP ? sy + 1 : sy + 14, INK);
  } else if (t == T_PAD) {
    rectf(sx + 3, sy + 13, 10, 3, RDARK); hline(sx + 3, sx + 12, sy + 13, INK);
    for (int k = 0; k < 3; k++) hline(sx + 5, sx + 10, sy + 11 - k * 0, k == 1 ? GREYB : LGREY);
    ellf(sx + 8, sy + 10, 6, 2, INK); ellf(sx + 8, sy + 10, 5, 1, YELLOW); hline(sx + 4, sx + 11, sy + 9, PYELLOW);
  } else if (t == T_RING) {
    int used = R.ringUsed == c, rr = 6 + (beatPulse && !used ? 1 : 0), cx = sx + 8, cy = sy + 8;
    circf(cx, cy, rr + 1, INK); circf(cx, cy, rr, used ? GREYB : YELLOW); circf(cx, cy, rr - 2, used ? RDARK : PYELLOW); circf(cx, cy, rr - 3, INK);
    if (!used) { pset(cx - 2, cy - rr + 1, WHITE); pset(cx - 3, cy - rr + 2, WHITE); }
  } else if (t >= T_COG0 && t <= T_COG2) {
    int bit = 1 << (t - T_COG0);
    if (R.cogs & bit) return;
    int had = lev < NLEV && (SV.cogs[lev] & bit);
    int bob = (int)(sin_(T * 4) * 2);
    cog_icon(sx + 8, sy + 8 + bob, had ? LGREY : YELLOW, had, T * 2);
    if (!had) pset(sx + 6, sy + 5 + bob, WHITE);
  }
}
static void gate(int sx, int c, int kind) {
  int r0 = 0; while (r0 < ROWS && is_solid(tile(c, r0))) r0++;
  int r1 = r0; while (r1 < ROWS && !is_solid(tile(c, r1))) r1++;
  int yb = r1 * TS, yt = r0 * TS; if (yb - yt > 64) yt = yb - 64; if (r1 >= ROWS) yb = SP_H;
  int cy = (yt + yb) / 2, ry = (yb - yt) / 2 - 2;
  if (kind == CF_FINISH) {
    for (int y = yt; y < yb; y += 4) for (int k = 0; k < 2; k++) rectf(sx + 4 + k * 4, y, 4, 4, ((y / 4 + k) & 1) ? WHITE : INK);
    trif(sx + 12, yt, sx + 12, yt + 14, sx + 30, yt + 7, SG->acc); return;
  }
  int a = kind == CF_KITE ? PINK : kind == CF_FLIP ? CYAN : ORANGE, b = kind == CF_KITE ? WHITE : kind == CF_FLIP ? PSKY : YELLOW;
  ellf(sx + 8, cy, 7, ry + 1, INK); ellf(sx + 8, cy, 6, ry, a); ellf(sx + 8, cy, 3, ry - 3, b); ellf(sx + 8, cy, 1, ry - 6, INK);
  if (kind == CF_KITE) { trif(sx + 8, cy - 8, sx + 13, cy, sx + 8, cy + 8, INK); trif(sx + 8, cy - 6, sx + 11, cy, sx + 8, cy + 6, a); }
  else if (kind == CF_FLIP) { trif(sx + 5, cy - 4, sx + 11, cy - 4, sx + 8, cy - 9, INK); trif(sx + 5, cy + 4, sx + 11, cy + 4, sx + 8, cy + 9, INK); }
}
static void draw_kite(int x, int y) {
  int kx = x - 15, ky = y - 9 + ((int)(T * 6) & 1);
  line(x - 4, y + 1, kx + 2, ky + 3, LGREY);
  trif(kx, ky - 7, kx + 6, ky, kx, ky + 7, INK); trif(kx, ky - 7, kx - 6, ky, kx, ky + 7, INK);
  trif(kx, ky - 5, kx + 4, ky, kx, ky + 5, SG->acc); trif(kx, ky - 5, kx - 4, ky, kx, ky + 5, WHITE);
  for (int k = 0; k < 3; k++) pset(kx - 2 - k * 2, ky + 7 + ((k + (int)(T * 8)) & 1), PINK);
}
static void draw_tock_world(void) {
  int sx = (int)(R.x - camX + 0.5f), sy = (int)(R.y + 0.5f);
  int frame = R.mode == M_KITE ? 2 : R.ground ? ((int)(R.x / 10) & 1) : 2;
  tock_paint(SV.look, frame, (int)(T * 10), 0);
  if (R.gs > 0) blit_spr(sx - 12, sy - 15, 0, 1); else blit_spr(sx - 12, sy - 8, 1, 1);
  if (R.mode == M_KITE) draw_kite(sx, sy);
}
static void draw_hud(void) {
  char b[48];
  rectf(0, 0, SP_W, 16, INK);
  if (endlessOn) {
    b[0] = 0; scat(b, "DIST "); sputi(b, (i32)((R.x - 3 * TS) / TS), 0); text(4, 3, b, WHITE, 1);
    b[0] = 0; scat(b, "BEST "); sputi(b, (i32)SV.endBest, 0); textr(316, 3, b, LGREY, 1);
    circf(160, 8, 3, beatPulse ? SG->acc : RDARK);
    return;
  }
  b[0] = 0; scat(b, practice ? "PRAC " : "TRY "); sputi(b, attempt, 0); text(4, 3, b, practice ? LGREEN : LGREY, 1);
  float f = clampf((R.x - 3 * TS) / (float)(finishCol * TS - 3 * TS), 0, 1);
  rectf(84, 5, 150, 6, NIGHT); int n = (int)(f * 150 + 0.5f); if (n) rectf(84, 5, n, 6, SG->acc);
  if (practice) for (int i = 0; i < ncp; i++) { int px = 84 + (int)(clampf((cps[i].x - 3 * TS) / (float)(finishCol * TS - 3 * TS), 0, 1) * 150); rectf(px, 3, 1, 10, LGREEN); }
  b[0] = 0; sputi(b, (i32)(f * 100), 0); scat(b, "%"); text(240, 3, b, WHITE, 1);
  circf(76, 8, 2, beatPulse ? SG->acc : RDARK);
  for (int k = 0; k < 3; k++) { int got = R.cogs & (1 << k), had = SV.cogs[lev] & (1 << k); cog_icon(280 + k * 14, 8, got ? YELLOW : had ? GREYB : RDARK, !got && !had, 0); }
}
static void draw_box_text(int y, const char *s, int c) { int w = tw(s, 1) + 12; rectf(160 - w / 2, y - 3, w, 16, INK); recto(160 - w / 2, y - 3, w, 16, SG->acc); textc(160, y + 1, s, c, 1, 0); }
static void draw_world(void) {
  draw_bg(SG);
  int cam = (int)(camX + 0.5f), c0 = cam / TS - (cam < 0), cN = c0 + SP_W / TS + 1;
  for (int c = c0; c <= cN; c++) for (int r = 0; r < ROWS; r++) { int t = tile(c, r); if (t != T_EMPTY) draw_tile(t, c, r, c * TS - cam, r * TS); }
  for (int c = c0 - 2; c <= cN; c++) { int f = col_flag(c); if (f) gate(c * TS - cam, c, f); }
  if (practice) for (int i = 0; i < ncp; i++) { int x = (int)(cps[i].x - camX), y = (int)cps[i].y + (cps[i].gs > 0 ? 6 : -6); if (x > -8 && x < SP_W + 8) { trif(x, y - 6, x + 4, y - 2, x, y + 2, LGREEN); line(x, y - 8, x, y + 4, INK); } }
  for (int i = 0; i < 48; i++) if (parts[i].life > 0) {
    int x = (int)(parts[i].x - camX), y = (int)parts[i].y;
    if (parts[i].kind == 1) { rectf(x - 1, y - 1, 3, 3, INK); pset(x, y, parts[i].c); } else if (parts[i].kind == 2) { cog_icon(x, y, parts[i].c, 0, T * 6); } else pset(x, y, parts[i].c);
  }
  if (deadT <= 0) draw_tock_world();
  draw_hud();
  if (tip && tipT > 0) draw_box_text(26, tip, WHITE);
  if (deadT > 0 && !endlessOn) { char b[24]; b[0] = 0; scat(b, practice ? "BACK TO THE FLAG" : "TRY "); if (!practice) sputi(b, attempt + 1, 0); draw_box_text(100, b, WHITE); }
  if (deadT > 0 && endlessOn) { char b[32]; b[0] = 0; scat(b, "RAN "); sputi(b, (i32)((R.x - 3 * TS) / TS), 0); draw_box_text(100, b, WHITE); }
  if (clearT > 0) { textc(160, 80, "SONG CLEAR!", PYELLOW, 3, 1); }
}

/* ================= play ================= */
static int slot_of(float x) { return (int)floor_((x - 3 * TS) / 32.f); }
static void attempt_start(void) {
  u32 seed = endlessOn ? (u32)(rnd() * 4e9f) + 1u : 1u;
  gen_reset(lev, seed); gen_to(48); run_start(&R);
  lastSlot = -1; ncp = 0; cpT = 0; sinceSpawn = 0; acc = 0; deadT = 0; clearT = 0; tipT = 0; tip = 0;
  for (int i = 0; i < 48; i++) parts[i].life = 0;
  if (!endlessOn && lev == 0 && !SV.clear[0]) { tip = "PRESS TO JUMP. HOLD TO KEEP JUMPING"; tipT = 4; }
  camX = R.x - PX;
}
static void start_song(int k, int prac) {
  lev = k; endlessOn = k == ENDLESS; practice = endlessOn ? 0 : prac;
  if (endlessOn) { SG = &ENDS; finishCol = 1 << 20; } else { finishCol = level_length(k); }
  levSpeed = endlessOn ? 128.f : SONGS[k].speed;
  attempt = 1; attempt_start(); scene = SC_PLAY; needRelease = 1; snd(SSND_OK);
}
static void respawn(void) {
  attempt++;
  if (practice && ncp > 0) {
    if (sinceSpawn < 0.6f && ncp > 1) ncp--;   /* died right away: go back one more flag */
    R = cps[ncp - 1]; R.held = 1; R.buf = 0; needRelease = 1; lastSlot = slot_of(R.x);
    deadT = 0; sinceSpawn = 0; cpT = 0; acc = 0; camX = R.x - PX; return;
  }
  attempt_start(); needRelease = 0;
}
static void die(void) {
  deadT = 0.75f; snd(SSND_CRASH);
  const Look *L = &LOOKS[SV.look];
  for (int i = 0; i < 16; i++) { float a = rnd() * TAU, v = 60 + rnd() * 160; part(R.x, R.y, cos_(a) * v, sin_(a) * v - 80, 0.6f + rnd() * 0.5f, i % 3 ? L->body : L->key, i % 5 == 0 ? 2 : 1); }
  if (endlessOn) { u32 d = (u32)((R.x - 3 * TS) / TS); if (d > SV.endBest) SV.endBest = d; SV.endTries++; }
  else {
    int p = (int)(100 * (R.x - 3 * TS) / (float)(finishCol * TS - 3 * TS)); if (p < 0) p = 0; if (p > 99) p = 99;
    if (practice) { if (p > SV.bestP[lev]) SV.bestP[lev] = (u8)p; } else if (p > SV.best[lev]) SV.best[lev] = (u8)p;
    SV.tries[lev]++;
  }
  dirty = 1;
}
static void song_clear(void) {
  int before = 0; for (int k = 0; k < NLOOK; k++) before |= look_open(k) << k;
  SV.clear[lev] = 1; if (practice) SV.bestP[lev] = 100; else SV.best[lev] = 100;
  newCogs = R.cogs & ~SV.cogs[lev]; SV.cogs[lev] |= R.cogs; SV.tries[lev]++;
  unlockedNow = -1; for (int k = 0; k < NLOOK; k++) if (look_open(k) && !(before & (1 << k))) { unlockedNow = k; break; }
  clearT = 1.4f; snd(SSND_CLEAR); dirty = 1;
  for (int i = 0; i < 24; i++) { float a = rnd() * TAU, v = 80 + rnd() * 140; part(R.x + 40, 90, cos_(a) * v, sin_(a) * v, 1.0f + rnd(), i & 1 ? SG->acc : PYELLOW, i % 4 == 0 ? 2 : 1); }
}
static int ringTip = 0;
static void handle(int fl) {
  const Look *L = &LOOKS[SV.look];
  if (fl & F_JUMP) { SV.jumps++; if (!lowfx) for (int i = 0; i < 2; i++) part(R.x - 4, R.y + 6 * R.gs, -40 - rnd() * 40, -rnd() * 30 * R.gs, 0.25f, LGREY, 0); }
  if (fl & F_LAND) { if (!lowfx) for (int i = 0; i < 3; i++) part(R.x - 2 + i * 3, R.y + 6 * R.gs, -30 + rnd() * 60, -20 * R.gs, 0.25f, LGREY, 0); }
  if (fl & F_PAD) { snd(SSND_PAD); for (int i = 0; i < 5; i++) part(R.x, R.y + 6, -60 + rnd() * 120, -rnd() * 80, 0.35f, PYELLOW, 0); }
  if (fl & F_RING) { snd(SSND_RING); for (int i = 0; i < 6; i++) { float a = i * TAU / 6; part(R.x, R.y, cos_(a) * 90, sin_(a) * 90, 0.3f, YELLOW, 0); } }
  if (fl & F_FLIP) { for (int i = 0; i < 3; i++) part(R.x, R.y, -50, -R.gs * 40, 0.3f, CYAN, 0); }
  if (fl & F_PORTAL) { snd(SSND_PORTAL);
    if (!endlessOn && !SV.clear[lev]) { if (R.mode == M_KITE) { tip = "HOLD TO RISE. LET GO TO SINK"; tipT = 3.5f; } else if (R.mode == M_FLIP) { tip = "PRESS TO FLIP UP OR DOWN"; tipT = 3.5f; } } }
  if (fl & F_COG) { snd(SSND_COG); for (int i = 0; i < 8; i++) { float a = i * TAU / 8; part(R.x, R.y, cos_(a) * 70, sin_(a) * 70, 0.5f, i & 1 ? YELLOW : WHITE, 0); } }
  (void)L;
}
static void play_update(u32 btn, u32 pr, float dt) {
  if (pr & SP_LEFT) { scene = SC_PAUSE; pauseSel = 0; snd(SSND_MENU); return; }
  int jb = (btn & (SP_CENTER | SP_PLAY)) ? 1 : 0;
  if (needRelease) { if (!jb) needRelease = 0; jb = 0; }
  if (deadT > 0) { deadT -= dt; if (deadT <= 0) { respawn(); ringTip = 0; } }
  else {
    acc += dt; int n = 0;
    while (acc >= STEP && n < 48) {
      acc -= STEP; n++;
      gen_to((int)(R.x / TS) + 44);
      int fl = step(&R, clearT > 0 ? 0 : jb, STEP);
      if (fl & F_DEAD) { if (clearT > 0) { R.dead = 0; continue; } handle(fl & ~F_DEAD); die(); acc = 0; break; }
      if ((fl & F_DONE) && clearT <= 0) song_clear();
      handle(fl & ~F_DONE);
    }
    if (n >= 48) acc = 0;
    if (deadT <= 0) {
      int s = slot_of(R.x); if (s - lastSlot > 3) lastSlot = s - 1;
      while (lastSlot < s) { lastSlot++; if (clearT <= 0 || lastSlot % 8 != 0) music_slot(SG, lastSlot); }
      if (practice && clearT <= 0) { cpT += dt; sinceSpawn += dt;
        if (cpT >= 2.0f && (R.ground || R.mode == M_KITE)) { if (ncp == 4) { for (int i = 0; i < 3; i++) cps[i] = cps[i + 1]; ncp = 3; } cps[ncp++] = R; cpT = 0; } }
      if (!endlessOn && !SV.clear[lev] && !ringTip && tipT <= 0) { int c = (int)(R.x / TS);
        for (int k = 2; k < 9; k++) for (int r = 0; r < ROWS; r++) if (tile(c + k, r) == T_RING) { tip = "PRESS AGAIN IN THE AIR AT A RING"; tipT = 2.5f; ringTip = 1; } }
      if (clearT > 0) { clearT -= dt; if (clearT <= 0) { scene = SC_CLEAR; snd(SSND_OK); } }
    }
  }
  camX = R.x - PX;
  if (tipT > 0) tipT -= dt;
  beatPulse = (lastSlot & 1) == 0 && ((lastSlot >> 1) & 1) == 0;
  for (int i = 0; i < 48; i++) if (parts[i].life > 0) { Part *p = &parts[i]; p->life -= dt; p->x += p->vx * dt; p->y += p->vy * dt; p->vy += 400 * dt; }
}

/* ================= menus ================= */
#define NROW 10
static void menu_music(const Song *s, float dt) {
  float sp = s->speed > 0 ? s->speed * 0.85f : 110.f;
  menuSlotT += dt * sp / 32.f; int n = (int)menuSlotT;
  if (menuSlot > n) menuSlot = n - 1;
  if (n - menuSlot > 3) menuSlot = n - 1;
  while (menuSlot < n) { menuSlot++; music_slot(s, menuSlot); }
}
static void footer(const char *s) { rectf(0, 224, SP_W, 16, INK); textc(160, 226, s, LGREY, 1, 0); }
static void title_draw(void) {
  SG = &SONGS[0]; draw_bg_(SG, 0); rectf(0, 22, 320, 6, DBROWN); rectf(0, 28, 320, 1, INK); circf(286, 118, 9, PYELLOW); circf(290, 115, 8, DMAG);
  rectf(0, 192, SP_W, 48, SG->gr); hline(0, SP_W - 1, 192, INK); rectf(0, 193, SP_W, 2, SG->grHi); for (int y = 199; y < SP_H; y += 8) hline(0, SP_W - 1, y, SG->grDk);
  textc(160, 46, "SPRINGSTEP", PYELLOW, 3, 1);
  textc(160, 84, "A WIND-UP RHYTHM RUN", SAND, 1, 1);
  tock_paint(SV.look, (int)(T * 8) & 1, (int)(T * 10), 0); blit_spr(96, 192 - 21 * 2, 0, 2);
  if (((int)(T * 2)) & 1) textc(160, 120, "PRESS PLAY", WHITE, 1, 1);
  footer("ONE BUTTON. TOCK RUNS BY HIMSELF");
}
static int row_kind(int i) { return i; } /* 0-5 songs, 6 endless, 7 looks, 8 help, 9 sound */
static void songs_draw(void) {
  char b[48];
  const Song *pv = sel < NLEV ? &SONGS[sel] : &ENDS;
  rectf(0, 0, SP_W, SP_H, NIGHT);
  for (int y = 0; y < SP_H; y += 4) hline(0, SP_W - 1, y, SLATE);
  rectf(0, 0, SP_W, 18, INK); text(8, 4, "SONGS", pv->acc, 1);
  b[0] = 0; scat(b, "COGS "); sputi(b, cogs_total(), 0); scat(b, "/18"); textr(312, 4, b, PYELLOW, 1);
  /* next look */
  rectf(6, 22, 308, 24, INK); recto(6, 22, 308, 24, SLATE);
  int nl = next_look();
  if (nl < 0) textc(160, 29, "EVERY LOOK IS OPEN", LGREEN, 1, 0);
  else {
    const Look *L = &LOOKS[nl]; b[0] = 0; scat(b, "NEXT LOOK: "); scat(b, L->name); text(12, 26, b, WHITE, 1);
    float f; if (L->needCogs) { f = cogs_total() / (float)L->needCogs; b[0] = 0; sputi(b, cogs_total(), 0); scat(b, "/"); sputi(b, L->needCogs, 0); scat(b, " COGS"); }
    else { f = songs_cleared() / (float)L->needSongs; b[0] = 0; sputi(b, songs_cleared(), 0); scat(b, "/"); sputi(b, L->needSongs, 0); scat(b, " SONGS"); }
    textr(308, 26, b, LGREY, 1);
    rectf(12, 39, 296, 4, RDARK); int n = (int)(clampf(f, 0, 1) * 296); if (n) rectf(12, 39, n, 4, PYELLOW);
  }
  if (sel < scroll) scroll = sel; if (sel > scroll + 5) scroll = sel - 5;
  for (int vi = 0; vi < 6; vi++) {
    int i = scroll + vi; if (i >= NROW) break;
    int y = 52 + vi * 24, on = i == sel;
    if (on) { rectf(4, y, 312, 22, INK); recto(4, y, 312, 22, pv->acc); }
    int open = i < NLEV ? song_open(i) : i == ENDLESS ? SV.clear[0] || SV.best[0] >= 50 || SV.bestP[0] >= 100 : 1;
    b[0] = 0;
    if (i < NLEV) { sputi(b, i + 1, 0); scat(b, ". "); scat(b, SONGS[i].name); }
    else if (i == ENDLESS) scat(b, "WIND-DOWN (ENDLESS)"); else if (i == 7) scat(b, "LOOKS"); else if (i == 8) scat(b, "HOW TO PLAY"); else scat(b, "SOUND");
    text(12, y + 6, b, !open ? GREYB : on ? WHITE : LGREY, 1);
    if (!open) { textr(308, y + 6, "LOCKED", GREYB, 1); continue; }
    if (i < NLEV) {
      for (int k = 0; k < 3; k++) { int had = SV.cogs[i] & (1 << k); cog_icon(214 + k * 13, y + 11, had ? YELLOW : RDARK, !had, 0); }
      b[0] = 0; if (SV.clear[i] && SV.best[i] >= 100) scat(b, "CLEAR"); else { sputi(b, SV.best[i] > SV.bestP[i] ? SV.best[i] : SV.bestP[i], 0); scat(b, "%"); }
      textr(308, y + 6, b, SV.best[i] >= 100 ? LGREEN : SV.clear[i] ? PSKY : LGREY, 1);
    } else if (i == ENDLESS) { b[0] = 0; scat(b, "BEST "); sputi(b, (i32)SV.endBest, 0); textr(308, y + 6, b, LGREY, 1); }
    else if (i == 7) textr(308, y + 6, LOOKS[SV.look].name, LGREY, 1);
    else if (i == 9) textr(308, y + 6, SV.mute ? "OFF" : "ON", LGREY, 1);
  }
  if (sel < NLEV && song_open(sel)) { b[0] = 0; scat(b, SONGS[sel].sub); scat(b, "  "); sputi(b, (i32)SV.tries[sel], 0); scat(b, " TRIES"); textc(160, 204, b, pv->acc, 1, 0); }
  footer(sel < NLEV ? "PLAY: GO  >>: PRACTICE  <<: BACK" : "PLAY: PICK   <<: BACK");
}
static void songs_update(u32 pr) {
  if (nav) { sel += nav; if (sel < 0) sel = 0; if (sel >= NROW) sel = NROW - 1; snd(SSND_MENU); menuSlotT = 0; menuSlot = -1; }
  if (pr & SP_LEFT) { scene = SC_TITLE; snd(SSND_BACK); return; }
  if (pr & (SP_CENTER | SP_PLAY | SP_RIGHT)) {
    if (sel < NLEV) { if (song_open(sel)) start_song(sel, (pr & SP_RIGHT) ? 1 : 0); else snd(SSND_DENY); }
    else if (sel == ENDLESS) { if (SV.clear[0] || SV.best[0] >= 50 || SV.bestP[0] >= 100) start_song(ENDLESS, 0); else snd(SSND_DENY); }
    else if (sel == 7) { scene = SC_LOOKS; lookSel = SV.look; snd(SSND_OK); }
    else if (sel == 8) { scene = SC_HELP; helpPage = 0; snd(SSND_OK); }
    else { SV.mute ^= 1; dirty = 1; snd(SSND_MENU); }
  }
}
static void looks_draw(void) {
  char b[24];
  rectf(0, 0, SP_W, SP_H, NIGHT); rectf(0, 0, SP_W, 18, INK); text(8, 4, "LOOKS", PINK, 1);
  for (int i = 0; i < NLOOK; i++) {
    int x = 4 + (i % 4) * 79, y = 26 + (i / 4) * 96, open = look_open(i);
    rectf(x, y, 75, 90, i == lookSel ? INK : SLATE); recto(x, y, 75, 90, i == lookSel ? PINK : STEEL);
    tock_paint(i, (i == lookSel) ? ((int)(T * 8) & 1) : 1, i == lookSel ? (int)(T * 10) : 0, !open); blit_spr(x + 14, y + 6, 0, 2);
    textc(x + 37, y + 60, LOOKS[i].name, open ? WHITE : GREYB, 1, 0);
    b[0] = 0;
    if (!open) { if (LOOKS[i].needSongs) { sputi(b, LOOKS[i].needSongs, 0); scat(b, LOOKS[i].needSongs == 1 ? " SONG" : " SONGS"); } else { sputi(b, LOOKS[i].needCogs, 0); scat(b, " COGS"); } textc(x + 37, y + 74, b, GREYB, 1, 0); }
    else if (i == SV.look) textc(x + 37, y + 74, "ON", LGREEN, 1, 0);
  }
  footer("SPIN: PICK  PLAY: WEAR  <<: BACK");
}
static void looks_update(u32 pr) {
  if (nav) { lookSel = (lookSel + nav + NLOOK * 8) % NLOOK; snd(SSND_MENU); }
  if (pr & SP_LEFT) { scene = SC_SONGS; snd(SSND_BACK); return; }
  if (pr & (SP_CENTER | SP_PLAY)) { if (look_open(lookSel)) { SV.look = (u8)lookSel; dirty = 1; snd(SSND_OK); } else snd(SSND_DENY); }
}
static const char *const HELP[3][8] = {
  { "TOCK IS A WIND-UP MOUSE WHO", "LIVES IN AN OLD MUSIC BOX.", "HE RUNS BY HIMSELF TO THE BEAT.", "", "YOU ONLY JUMP:", "CENTRE OR PLAY = JUMP", "HOLD IT TO KEEP JUMPING", "<< = PAUSE" },
  { "SPRING: RUN OVER IT, BIG JUMP", "RING: PRESS AGAIN IN THE AIR", "PINK GATE: KITE. HOLD TO RISE,", "  LET GO TO SINK", "BLUE GATE: FLIP. PRESS TO SWAP", "  FLOOR AND CEILING", "ORANGE GATE: BACK TO RUNNING", "SPIKES AND WALLS: TRY AGAIN" },
  { "EACH SONG HIDES 3 COGS.", "COGS AND CLEARED SONGS OPEN", "NEW LOOKS FOR TOCK.", "", "PRACTICE (>> ON A SONG) DROPS A", "FLAG EVERY 2 SECONDS AND STARTS", "YOU THERE AFTER A CRASH.", "CLEAR A SONG TO OPEN THE NEXT." } };
static void help_draw(void) {
  rectf(0, 0, SP_W, SP_H, NIGHT); rectf(0, 0, SP_W, 18, INK);
  char b[16]; b[0] = 0; scat(b, "HOW TO PLAY "); sputi(b, helpPage + 1, 0); scat(b, "/3"); text(8, 4, b, LGREEN, 1);
  for (int i = 0; i < 8; i++) text(16, 30 + i * 22, HELP[helpPage][i], WHITE, 1);
  footer("PLAY: NEXT PAGE   <<: BACK");
}
static void help_update(u32 pr) {
  if (nav) { helpPage = (helpPage + (nav > 0 ? 1 : 2)) % 3; snd(SSND_MENU); }
  if (pr & SP_LEFT) { scene = SC_SONGS; snd(SSND_BACK); return; }
  if (pr & (SP_CENTER | SP_PLAY | SP_RIGHT)) { helpPage++; snd(SSND_MENU); if (helpPage >= 3) { helpPage = 0; scene = SC_SONGS; } }
}
static void pause_draw(void) {
  static const char *ROWS_[5] = { "RESUME", "RESTART", "PRACTICE", "SONGS", "SOUND" };
  dot50(0, 0, SP_W, SP_H, INK);
  rectf(70, 40, 180, 160, INK); recto(70, 40, 180, 160, SG->acc);
  textc(160, 50, "PAUSED", SG->acc, 1, 0);
  for (int i = 0; i < 5; i++) {
    int y = 74 + i * 24; if (i == pauseSel) { rectf(80, y - 4, 160, 18, SLATE); }
    text(90, y, ROWS_[i], i == pauseSel ? WHITE : LGREY, 1);
    if (i == 2) textr(230, y, practice ? "ON" : "OFF", practice ? LGREEN : LGREY, 1);
    if (i == 4) textr(230, y, SV.mute ? "OFF" : "ON", LGREY, 1);
  }
}
static void pause_update(u32 pr) {
  if (nav) { pauseSel = (pauseSel + nav + 50) % 5; snd(SSND_MENU); }
  if (pr & SP_LEFT) { scene = SC_PLAY; needRelease = 1; snd(SSND_BACK); return; }
  if (pr & (SP_CENTER | SP_PLAY)) {
    snd(SSND_OK);
    switch (pauseSel) {
      case 0: scene = SC_PLAY; needRelease = 1; break;
      case 1: attempt++; attempt_start(); scene = SC_PLAY; needRelease = 1; break;
      case 2: if (endlessOn) { snd(SSND_DENY); break; } practice ^= 1; if (practice) { ncp = 0; cpT = 2.f; } else { attempt++; attempt_start(); } scene = SC_PLAY; needRelease = 1; break;
      case 3: scene = SC_SONGS; sel = lev; menuSlotT = 0; menuSlot = -1; break;
      default: SV.mute ^= 1; dirty = 1; break;
    }
  }
}
static void clear_draw(void) {
  char b[40];
  draw_bg(SG);
  rectf(30, 30, 260, 176, INK); recto(30, 30, 260, 176, SG->acc); recto(32, 32, 256, 172, SLATE);
  textc(160, 42, "SONG CLEAR!", PYELLOW, 2, 1);
  textc(160, 74, SG->name, WHITE, 1, 0);
  b[0] = 0; scat(b, practice ? "PRACTICE, " : ""); sputi(b, attempt, 0); scat(b, attempt == 1 ? " TRY" : " TRIES"); textc(160, 92, b, LGREY, 1, 0);
  for (int k = 0; k < 3; k++) { int got = SV.cogs[lev] & (1 << k); cog_icon(140 + k * 20, 120, got ? YELLOW : RDARK, !got, T * ((newCogs >> k) & 1 ? 3 : 0)); }
  if (newCogs) { b[0] = 0; scat(b, "+"); sputi(b, __builtin_popcount(newCogs), 0); scat(b, newCogs & (newCogs - 1) ? " NEW COGS" : " NEW COG"); textc(160, 134, b, PYELLOW, 1, 0); }
  if (unlockedNow >= 0) {
    b[0] = 0; scat(b, "NEW LOOK: "); scat(b, LOOKS[unlockedNow].name); textc(160, 152, b, LGREEN, 1, 0);
  } else if (lev + 1 < NLEV && !SV.best[lev + 1] && !SV.bestP[lev + 1]) { b[0] = 0; scat(b, "NEW SONG: "); scat(b, SONGS[lev + 1].name); textc(160, 152, b, LGREEN, 1, 0); }
  tock_paint(SV.look, (int)(T * 8) & 1, (int)(T * 10), 0); blit_spr(148, 172, 0, 1);
  footer(lev + 1 < NLEV ? "PLAY: NEXT SONG  <<: SONGS" : "PLAY: SONGS");
}
static void clear_update(u32 pr) {
  if (pr & (SP_CENTER | SP_PLAY)) { if (lev + 1 < NLEV) start_song(lev + 1, 0); else { scene = SC_SONGS; sel = ENDLESS; } return; }
  if (pr & (SP_LEFT | SP_RIGHT)) { scene = SC_SONGS; sel = lev; snd(SSND_BACK); }
}

/* ================= public API ================= */
static float playAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; }
void sp_init(uint32_t seed) {
  rs = seed | 1u; fresh_save();
  for (int i = 0; i < 32; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
  gen_reset(0, 1); gen_to(48); run_start(&R); scene = SC_TITLE;
}
void sp_wheel(int ticks) { wheelAcc += ticks; }
void sp_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  playAcc += dt; if (playAcc >= 1) { playAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 4; menuAcc -= nav * 4; }
  switch (scene) {
    case SC_TITLE: menu_music(&SONGS[0], dt); if (pr & (SP_CENTER | SP_PLAY | SP_RIGHT)) { scene = SC_SONGS; snd(SSND_OK); menuSlotT = 0; menuSlot = -1; } title_draw(); break;
    case SC_SONGS: songs_update(pr); if (scene == SC_SONGS) { menu_music(sel < NLEV ? &SONGS[sel] : &ENDS, dt); songs_draw(); } else if (scene == SC_PLAY) draw_world(); else if (scene == SC_TITLE) title_draw(); else if (scene == SC_LOOKS) looks_draw(); else help_draw(); break;
    case SC_PLAY: play_update(btn, pr, dt); if (scene == SC_PLAY) draw_world(); else if (scene == SC_CLEAR) clear_draw(); else { draw_world(); pause_draw(); } break;
    case SC_PAUSE: pause_update(pr); if (scene == SC_PAUSE) { draw_world(); pause_draw(); } else if (scene == SC_SONGS) songs_draw(); else draw_world(); break;
    case SC_CLEAR: clear_update(pr); if (scene == SC_CLEAR) clear_draw(); else if (scene == SC_PLAY) draw_world(); else songs_draw(); break;
    case SC_LOOKS: looks_update(pr); if (scene == SC_LOOKS) looks_draw(); else songs_draw(); break;
    case SC_HELP: help_update(pr); if (scene == SC_HELP) help_draw(); else songs_draw(); break;
  }
}
int sp_playing(void) { return scene == SC_PLAY; }
const uint8_t *sp_framebuffer(void) { return fb; }
#define DTILE 16
#define TCX (SP_W / DTILE)
#define TCY (SP_H / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
void sp_force_full(void) { tilesValid = 0; }
void sp_set_lowfx(int on) { lowfx = on; SV.lowfx = (u8)on; }
int sp_dirty_rects(SpRect *out, int max) {
  int n = 0, full = !tilesValid;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * SP_W + tx * DTILE;
      for (int r = 0; r < DTILE; r++, p += SP_W) for (int q = 0; q < 16; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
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
  if (full == 2 || (full && max > 0)) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = SP_W; out[0].h = SP_H; return 1; }
  return n;
}
const uint32_t *sp_palette(void) { return PAL; }
const uint16_t *sp_palette565(void) { return PAL565; }
uint8_t *sp_save_data(void) { return (uint8_t *)&SV; }
uint32_t sp_save_size(void) { return sizeof SV; }
int sp_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int sp_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  for (int i = 0; i < NLEV; i++) { if (SV.best[i] > 100) SV.best[i] = 0; if (SV.bestP[i] > 100) SV.bestP[i] = 0; SV.cogs[i] &= 7; SV.clear[i] = SV.clear[i] ? 1 : 0; }
  if (SV.look >= NLOOK || !look_open(SV.look)) SV.look = 0;
  SV.mute &= 1; lowfx = SV.lowfx = SV.lowfx & 1;
  scene = SC_TITLE; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef SP_TEST
#include <stdlib.h>
#include <string.h>
int spt_scene(void) { return scene; }
float spt_x(void) { return R.x; }
float spt_y(void) { return R.y; }
int spt_finish(void) { return finishCol; }
int spt_attempt(void) { return attempt; }
int spt_level_len(int k) { return level_length(k); }
void spt_unlock_all(void) { for (int i = 0; i < NLEV; i++) { SV.clear[i] = 1; SV.best[i] = 100; } }
void spt_set_scene(int s) { scene = s; }
void spt_sel(int s) { sel = s; }
void spt_start(int k, int prac) { start_song(k, prac); }
void spt_look(int k) { SV.look = (u8)k; }
void spt_cogs(int k, int m) { SV.cogs[k] = (u8)m; }
void spt_endless_seed(u32 s) { rs = s; }
/* Breadth-first search over every way to press the button, deciding every `di` sim steps
 * (the first decision `phase` steps long). Returns 1 if the song can be finished; acts[] gets the
 * button state per decision, *nacts their count, *cogs the most cogs a finishing run holds.
 * For the endless mode it searches until `limitSec` seconds of running. */
#define MAXF 4000
#define MAXSTEPS 9000
static Run bfA[MAXF], bfB[MAXF];
static unsigned short *bfPar; static unsigned char *bfAct;
static unsigned long long hk[16384]; static short hv[16384];
static unsigned long long key_of(const Run *r) {
  unsigned long long k = (unsigned long long)(int)(r->y + 2000);
  k = k * 4001 + (unsigned long long)(int)(r->vy / 24 + 2000);
  k = k * 2 + (r->gs > 0); k = k * 3 + r->mode; k = k * 2 + r->ground; k = k * 2 + (r->coy > 0);
  k = k * 2 + r->held; k = k * 8 + r->cogs; k = k * 1024 + (unsigned)(r->ringUsed & 1023); k = k * 2 + (r->padCd > 0);
  return k * 0x9E3779B97F4A7C15ull + 1;
}
static int needBit = 0;
static Run bfC[MAXF * 2]; static unsigned short cPar[MAXF * 2]; static unsigned char cAct[MAXF * 2]; static int cIdx[MAXF * 2];
static int cmp_y(const void *a, const void *b) { float d = bfC[*(const int *)a].y * bfC[*(const int *)a].gs - bfC[*(const int *)b].y * bfC[*(const int *)b].gs; return d < 0 ? -1 : d > 0; }
int spt_solve(int k, int di, int phase, float limitSec, unsigned char *acts, int *nacts, int *cogsOut, float *reach) {
  lev = k; endlessOn = k == ENDLESS; levSpeed = endlessOn ? 128.f : SONGS[k].speed;
  finishCol = endlessOn ? (1 << 20) : level_length(k);
  gen_reset(k, endlessOn ? (u32)rs : 1u); gen_to(48);
  if (!bfPar) { bfPar = malloc(sizeof(unsigned short) * MAXSTEPS * MAXF); bfAct = malloc(MAXSTEPS * MAXF); }
  int n = 1; run_start(&bfA[0]); Run *cur = bfA, *nxt = bfB;
  float best = 0;
  for (int s = 0; s < MAXSTEPS; s++) {
    int len = (s == 0 && phase > 0) ? phase : di, m = 0;
    memset(hk, 0, sizeof hk);
    gen_to((int)(cur[0].x / TS) + 50);
    for (int i = 0; i < n; i++) for (int a = 0; a < 2; a++) {
      Run r = cur[i]; int dead = 0;
      for (int q = 0; q < len; q++) { step(&r, a, STEP); if (r.dead) { dead = 1; break; } }
      if (dead) continue;
      if (endlessOn && r.t >= limitSec) r.done = 1;
      unsigned long long h = key_of(&r); int slot = (int)(h & 16383), dup = 0;
      for (int pr = 0; pr < 64; pr++) { int j = (slot + pr) & 16383; if (!hk[j]) { hk[j] = h; break; } if (hk[j] == h) { dup = 1; break; } }
      if (dup || m >= MAXF * 2) continue;
      bfC[m] = r; cPar[m] = (unsigned short)i; cAct[m] = (unsigned char)a; m++;
    }
    if (needBit) { int any = 0; for (int i = 0; i < m; i++) if (bfC[i].cogs & needBit) any = 1;
      if (any) { int w = 0; for (int i = 0; i < m; i++) if (bfC[i].cogs & needBit) { bfC[w] = bfC[i]; cPar[w] = cPar[i]; cAct[w] = cAct[i]; w++; } m = w; } }
    if (m == 0) { if (reach) *reach = best; return 0; }
    for (int i = 0; i < m; i++) cIdx[i] = i;
    int keep = m;
    if (m > MAXF) { qsort(cIdx, m, sizeof(int), cmp_y); for (int i = 0; i < MAXF; i++) cIdx[i] = cIdx[(int)((long)i * m / MAXF)]; keep = MAXF; }
    int finIdx = -1;
    for (int i = 0; i < keep; i++) { int c = cIdx[i]; nxt[i] = bfC[c]; bfPar[(long)s * MAXF + i] = cPar[c]; bfAct[(long)s * MAXF + i] = cAct[c];
      if (nxt[i].done && (finIdx < 0 || __builtin_popcount(nxt[i].cogs) > __builtin_popcount(nxt[finIdx].cogs))) finIdx = i; }
    m = keep; best = nxt[0].x;
    if (getenv("DBG") && nxt[0].x / TS > atoi(getenv("DBG")) - 14) { float a = 1e9, b = -1e9; for (int i = 0; i < m; i++) { if (nxt[i].y < a) a = nxt[i].y; if (nxt[i].y > b) b = nxt[i].y; } printf("col %.1f n %d y %.0f..%.0f mode %d gs %.0f\n", nxt[0].x / TS, m, a, b, nxt[0].mode, nxt[0].gs); }
    if (finIdx >= 0) {
      if (cogsOut) *cogsOut = nxt[finIdx].cogs;
      int idx = finIdx; for (int t = s; t >= 0; t--) { if (acts) acts[t] = bfAct[(long)t * MAXF + idx]; idx = bfPar[(long)t * MAXF + idx]; }
      if (nacts) *nacts = s + 1; if (reach) *reach = best; return 1;
    }
    Run *t = cur; cur = nxt; nxt = t; n = m;
  }
  if (reach) *reach = best; return 0;
}
/* can a finishing run hold this cog? */
int spt_cog_reachable(int k, int bit) { needBit = bit; int cg = 0; int ok = spt_solve(k, 8, 0, 0, 0, 0, &cg, 0); needBit = 0; return ok && (cg & bit); }
#endif
#ifdef SP_TEST
void spt_map(int k, int col) {
  lev = k; endlessOn = 0; gen_reset(k, 1); gen_to(col + 30);
  for (int r = 0; r < ROWS; r++) { printf("%2d ", r); for (int c = col - 20; c < col + 20; c++) { int t = tile(c, r); putchar(".#B^vPo123"[t]); } putchar('\n'); }
  printf("   "); for (int c = col - 20; c < col + 20; c++) putchar(col_flag(c) ? "-RKFX"[col_flag(c)] : (c % 10 == 0 ? '|' : ' ')); putchar('\n');
}
#endif
#ifdef SP_TEST
void spt_map_endless(u32 seed, int col) {
  lev = ENDLESS; endlessOn = 1; gen_reset(ENDLESS, seed); gen_to(col + 30);
  for (int r = 0; r < ROWS; r++) { printf("%2d ", r); for (int c = col - 30; c < col + 20; c++) { int t = tile(c, r); putchar(".#B^vPo123"[t]); } putchar('\n'); }
  printf("   "); for (int c = col - 30; c < col + 20; c++) putchar(col_flag(c) ? "-RKFX"[col_flag(c)] : (c % 10 == 0 ? '|' : ' ')); putchar('\n');
}
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  sprBuf__p = (void *)(memory + at); at += (sizeof *sprBuf__p + 15) & ~15u;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  parts__p = (void *)(memory + at); at += (sizeof *parts__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  grid__p = (void *)(memory + at); at += (sizeof *grid__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  *(void **)&sprS = (void *)sprBuf;
  *(void **)&scr = (void *)fb;
  return at;
}
