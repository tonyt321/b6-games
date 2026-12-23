/* Tidepop engine. See tp.h. Plain C99, single file, no libc, no heap. */
#include "tp.h"
#ifdef TP_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);

#if defined(TP_FREESTANDING)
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
  0x0a0c14, 0x0f1a36, 0x16305e, 0x1f568a, 0x3a8fbf, 0x9fe3f0, 0xf6f4ea, 0xe7cf95,
  0xb08a58, 0x5e3f28, 0x8e1b2a, 0xe0384a, 0xff9aa6, 0x96470f, 0xf08a24, 0xffcf8a,
  0x8a7410, 0xf2d33a, 0xfff4a8, 0x1d6a2f, 0x46c25a, 0xb6f0a2, 0x1c3aa0, 0x4f7cff,
  0xb8cbff, 0x561c80, 0xb055e6, 0xeab8ff, 0x7a8090, 0xc3c9d3, 0x3a3f4c, 0x2a1840 };
enum { INK, NAVY, DEEP, SEA, SEAL, FOAM, WHITE, SAND, SANDD, BROWN, RED0, RED1, RED2, ORA0, ORA1, ORA2,
  YEL0, YEL1, YEL2, GRN0, GRN1, GRN2, BLU0, BLU1, BLU2, PUR0, PUR1, PUR2, GREY, LGREY, DGREY, DUSK, CLEAR = 255 };
static u16 PAL565[32];
static u16 PAL565[32];
static u8 (*fb__p)[TP_W * TP_H];
#define fb (*fb__p)

typedef struct { u8 *px; int w, h; } Surf;
static Surf scr = { 0, TP_W, TP_H };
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
    if (x > -CW * sc && x < TP_W) { const u8 *g = MED[glyph(*s)];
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
  for (int j = 0; j < 16; j++) { int yy = y + j; if ((unsigned)yy >= TP_H) continue; const u8 *row = s + j * 16; u8 *d = fb + yy * TP_W;
    for (int i = 0; i < 16; i++) { u8 v = row[i]; int xx = x + i; if (v != CLEAR && (unsigned)xx < TP_W) d[xx] = v; } }
}
static const char *STARBM = "0001000" "0011100" "1111111" "0111110" "0011100" "0110110" "0100010";
static void star7(int x, int y, int c) { for (int j = 0; j < 7; j++) for (int i = 0; i < 7; i++) if (STARBM[j * 7 + i] == '1') pset(x + i, y + j, c); }
static void star14(int x, int y, int c, int edge) {
  for (int j = 0; j < 7; j++) for (int i = 0; i < 7; i++) if (STARBM[j * 7 + i] == '1') rectf(x + i * 2, y + j * 2, 2, 2, c);
  if (edge >= 0) for (int j = 0; j < 7; j++) for (int i = 0; i < 7; i++) if (STARBM[j * 7 + i] == '1') {
    if (j == 0 || STARBM[(j - 1) * 7 + i] != '1') hline(x + i * 2, x + i * 2 + 1, y + j * 2 - 1, edge);
    if (j == 6 || STARBM[(j + 1) * 7 + i] != '1') hline(x + i * 2, x + i * 2 + 1, y + j * 2 + 2, edge); }
}

/* ================= game constants ================= */
#define FX0 8          /* inner left edge of the pool */
#define FX1 200        /* inner right edge */
#define TOP 6          /* ceiling line with the reef not dropped */
#define RH 14          /* row height */
#define COLS 12
#define ROWS 14
#define DEADROW 13     /* a pearl in this visual row means the reef reached Nib */
#define OX 104         /* where pearls are shot from */
#define OY 210
#define NLEV 60
#define NAREA 6
#define K_ICE 0x08
#define K_POD 0x10
#define STONE 7
#define SPARK 8
#define PRISM 9
#define BASE(v) ((v) & 7)
#define HUDX 206

static const char *AREA_NAME[NAREA] = { "Sunny Shallows", "Kelp Forest", "Coral Garden", "Shipwreck Bay", "Glow Grotto", "Moon Trench" };
/* colour id 1..6 -> palette ramp (dark, mid, light) and the shade used for its symbol */
static const u8 RAMP[7][3] = { { 0, 0, 0 }, { RED0, RED1, RED2 }, { YEL0, YEL1, YEL2 }, { BLU0, BLU1, BLU2 }, { GRN0, GRN1, GRN2 }, { PUR0, PUR1, PUR2 }, { ORA0, ORA1, ORA2 } };
static const u8 SYMSH[7] = { 0, 2, 0, 2, 0, 2, 0 };   /* 2 = light symbol, 0 = dark symbol */
static const char *SYM[7] = { "",
  "0110110" "1111111" "1111111" "0111110" "0011100" "0001000" "0000000",   /* heart */
  "0001000" "0001000" "1111111" "0111110" "0011100" "0110110" "0100010",   /* star */
  "0001000" "0011100" "0011100" "0111110" "0111110" "0111110" "0011100",   /* drop */
  "0000111" "0011111" "0111111" "0111110" "1111100" "1011000" "1000000",   /* leaf */
  "0011110" "0111000" "1110000" "1110000" "1110000" "0111000" "0011110",   /* moon */
  "0011100" "0111110" "1100011" "1100011" "1100011" "0111110" "0011100" }; /* ring */

/* sprites: 0..5 colours with symbol, 6 rock, 7 spark, 8..13 colours plain (pods) */
static u8 (*SPR__p)[14][256];
#define SPR (*SPR__p)

static void build_sprites(void) {
  for (int s = 0; s < 14; s++) for (int j = 0; j < 16; j++) for (int i = 0; i < 16; i++) {
    float dx = i - 7.5f, dy = j - 7.5f, d = sqrt_(dx * dx + dy * dy); u8 *p = &SPR[s][j * 16 + i];
    if (d > 7.9f) { *p = CLEAR; continue; }
    int k = s < 6 ? s + 1 : s >= 8 ? s - 7 : 0;
    u8 dk, md, lt;
    if (s == 6) { dk = DGREY; md = GREY; lt = LGREY; } else if (s == 7) { dk = INK; md = DGREY; lt = GREY; } else { dk = RAMP[k][0]; md = RAMP[k][1]; lt = RAMP[k][2]; }
    u8 c = md;
    if (d > 6.9f) c = s == 7 ? INK : dk;
    else if ((dx + dy) * 0.7f > 3.3f && d > 4.2f) c = dk;
    else { float hx = i - 5.0f, hy = j - 4.6f; if (hx * hx + hy * hy < 4.5f) c = lt; }
    if ((i == 4 && j == 3) || (i == 5 && j == 3) || (i == 4 && j == 4)) c = WHITE;
    *p = c;
  }
  for (int k = 1; k <= 6; k++) { u8 sc = RAMP[k][SYMSH[k]];
    for (int j = 0; j < 7; j++) for (int i = 0; i < 7; i++) if (SYM[k][j * 7 + i] == '1') SPR[k - 1][(j + 5) * 16 + i + 5] = sc; }
  /* rock: cracks */
  static const u8 CR[][2] = { { 6, 5 }, { 7, 6 }, { 7, 7 }, { 8, 8 }, { 9, 8 }, { 10, 9 }, { 8, 9 }, { 7, 10 }, { 11, 5 }, { 10, 6 }, { 4, 9 }, { 5, 10 } };
  for (unsigned i = 0; i < sizeof CR / 2; i++) SPR[6][CR[i][1] * 16 + CR[i][0]] = DGREY;
  /* spark: a fuse on top */
  SPR[7][1 * 16 + 10] = SANDD; SPR[7][0 * 16 + 11] = SANDD;
}
static void draw_baby(int cx, int cy) {
  ellf(cx, cy + 1, 4, 2, ORA1); hline(cx - 3, cx + 3, cy + 3, ORA0);
  pset(cx - 5, cy, ORA1); pset(cx - 6, cy - 1, ORA1); pset(cx + 5, cy, ORA1); pset(cx + 6, cy - 1, ORA1);
  pset(cx - 2, cy - 1, INK); pset(cx + 2, cy - 1, INK); pset(cx - 2, cy - 2, WHITE); pset(cx + 2, cy - 2, WHITE);
}
static float T = 0;
/* draws a pearl as it sits in the reef */
static void draw_cell(int cx, int cy, int v) {
  int b = BASE(v);
  if (b == STONE) { blit16(cx - 8, cy - 8, SPR[6]); return; }
  if (b < 1 || b > 6) return;
  if (v & K_POD) { blit16(cx - 8, cy - 8, SPR[b + 7]); ellf(cx, cy + 1, 5, 4, RAMP[b][2]); draw_baby(cx, cy + 1); }
  else blit16(cx - 8, cy - 8, SPR[b - 1]);
  if (v & K_ICE) {
    for (int j = 2; j < 14; j++) for (int i = 2; i < 14; i++) { float dx = i - 7.5f, dy = j - 7.5f; if (dx * dx + dy * dy < 40 && ((i + j) & 1) == 0) pset(cx - 8 + i, cy - 8 + j, FOAM); }
    ello(cx, cy, 7, 7, WHITE); pset(cx - 3, cy - 4, WHITE); pset(cx - 2, cy - 3, WHITE); pset(cx + 3, cy + 2, WHITE); pset(cx + 4, cy + 3, WHITE);
  }
}
/* draws a pearl that is waiting to be shot or flying */
static void draw_shot(int cx, int cy, int k) {
  if (k >= 1 && k <= 6) { blit16(cx - 8, cy - 8, SPR[k - 1]); return; }
  if (k == SPARK) { blit16(cx - 8, cy - 8, SPR[7]); int f = ((int)(T * 14)) & 3; static const u8 FC[4] = { YEL1, ORA1, WHITE, YEL2 };
    pset(cx + 4, cy - 9, FC[f]); pset(cx + 5, cy - 10, FC[(f + 1) & 3]); pset(cx + 3, cy - 10, FC[(f + 2) & 3]); pset(cx + 4, cy - 11, FC[(f + 3) & 3]);
    star7(cx - 3, cy - 3, f & 1 ? YEL1 : ORA1); return; }
  if (k == PRISM) { int c = 1 + ((int)(T * 7)) % 6; blit16(cx - 8, cy - 8, SPR[c + 7]);
    for (int i = 0; i < 4; i++) { int c2 = 1 + (c + i) % 6; ellf(cx - 4 + (i & 1) * 8, cy - 4 + (i >> 1) * 8, 2, 2, RAMP[c2][1]); }
    star7(cx - 3, cy - 3, WHITE); return; }
}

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
  u8 grid[ROWS][COLS];
} Save;
static Save SV;
static int dirty = 0;

/* level-up rewards: automatic, unlocked by your Shell rank */
enum { PK_GUIDE, PK_TIDE, PK_SPARK, PK_PATIENT, PK_SIGHT, PK_LUCKY, PK_RESCUE, PK_FULL, NPK };
static const u8 PERK_RANK[NPK] = { 2, 3, 4, 5, 6, 7, 8, 10 };
static const char *PERK_NAME[NPK] = { "Long aim line", "Quick tide", "Spark pearls", "Patient reef", "Second sight", "Lucky draw", "Rescue bonus", "Full tide start" };
static const char *PERK_DESC[NPK] = { "The aim line shows its bounces and where your pearl will land.", "The tide meter fills 25% faster.",
  "A full tide meter can also give a Spark pearl that blasts everything near it.", "The reef waits one more miss before it drops.",
  "See two pearls ahead.", "New pearls lean toward the colours with the most pearls on the reef.", "Freed babies are worth double.",
  "Every level starts with a full tide meter." };
static int has(int p) { return SV.rank >= PERK_RANK[p]; }
static u32 xp_need(int rank) { return 600u + 450u * (u32)rank; }
static int perk_at_rank(int r) { for (int p = 0; p < NPK; p++) if (PERK_RANK[p] == r) return p; return -1; }
static int next_perk(void) { for (int p = 0; p < NPK; p++) if (SV.rank < PERK_RANK[p]) return p; return -1; }

static u32 grng(void) { u32 x = SV.rng ? SV.rng : 1; x ^= x << 13; x ^= x >> 17; x ^= x << 5; SV.rng = x; return x; }
static int grand(int n) { return n > 0 ? (int)((grng() >> 8) % (u32)n) : 0; }

/* ================= the reef grid ================= */
typedef u8 Grid[ROWS][COLS];
static int odd_row(int r) { return (r + SV.shiftPar) & 1; }
static int ncols(int r) { return odd_row(r) ? COLS - 1 : COLS; }
static int cell_x(int r, int c) { return FX0 + 8 + c * 16 + (odd_row(r) ? 8 : 0); }
static int cell_y(int r) { return TOP + 8 + (SV.drop + r) * RH; }
static int valid(int r, int c) { return r >= 0 && r < ROWS && c >= 0 && c < ncols(r); }
static int nbrs(int r, int c, int out[6][2]) {
  int o = odd_row(r), n = 0, cand[6][2] = { { r, c - 1 }, { r, c + 1 }, { r - 1, o ? c : c - 1 }, { r - 1, o ? c + 1 : c }, { r + 1, o ? c : c - 1 }, { r + 1, o ? c + 1 : c } };
  for (int i = 0; i < 6; i++) if (valid(cand[i][0], cand[i][1])) { out[n][0] = cand[i][0]; out[n][1] = cand[i][1]; n++; }
  return n;
}
static u8 qr[ROWS * COLS], qc[ROWS * COLS];
/* marks the same-colour group around (r,c) with its distance + 1; frozen pearls do not join */
static int flood_color(Grid g, int r, int c, int col, Grid mk) {
  int h = 0, t = 0; mk[r][c] = 1; qr[t] = (u8)r; qc[t] = (u8)c; t++;
  while (h < t) { int rr = qr[h], cc = qc[h]; h++; int nb[6][2], n = nbrs(rr, cc, nb);
    for (int i = 0; i < n; i++) { int a = nb[i][0], b = nb[i][1]; u8 v = g[a][b];
      if (!mk[a][b] && v && BASE(v) == col && !(v & K_ICE)) { mk[a][b] = (u8)mini(250, mk[rr][cc] + 1); qr[t] = (u8)a; qc[t] = (u8)b; t++; } } }
  return t;
}
/* marks pearls that no longer hang from the ceiling */
static int mark_floating(Grid g, Grid fl) {
  static Grid seen; memset(seen, 0, sizeof seen); int h = 0, t = 0;
  for (int c = 0; c < ncols(0); c++) if (g[0][c]) { seen[0][c] = 1; qr[t] = 0; qc[t] = (u8)c; t++; }
  while (h < t) { int rr = qr[h], cc = qc[h]; h++; int nb[6][2], n = nbrs(rr, cc, nb);
    for (int i = 0; i < n; i++) { int a = nb[i][0], b = nb[i][1]; if (!seen[a][b] && g[a][b]) { seen[a][b] = 1; qr[t] = (u8)a; qc[t] = (u8)b; t++; } } }
  int n = 0; for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) { fl[r][c] = 0; if (g[r][c] && !seen[r][c]) { fl[r][c] = 1; n++; } }
  return n;
}
static int count_cells(Grid g) { int n = 0; for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (g[r][c]) n++; return n; }
static int color_counts(Grid g, int cnt[7]) {
  for (int i = 0; i < 7; i++) cnt[i] = 0; int kinds = 0;
  for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) { int b = BASE(g[r][c]); if (b >= 1 && b <= 6) { if (!cnt[b]) kinds++; cnt[b]++; } }
  return kinds;
}

/* what one shot does to a grid: used by the real game and by the test autopilot */
typedef struct { int popped, dropped, babies, cracked, success, color; } Res;
static Grid popMk, fallMk, crackMk;
static void apply_shot(Grid g, int lr, int lc, int kind, int hr, int hc, Res *R) {
  memset(R, 0, sizeof *R); memset(popMk, 0, sizeof popMk); memset(fallMk, 0, sizeof fallMk); memset(crackMk, 0, sizeof crackMk);
  if (kind == SPARK) {
    float x0 = (float)cell_x(lr, lc), y0 = (float)cell_y(lr);
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < ncols(r); c++) if (g[r][c]) {
      float dx = cell_x(r, c) - x0, dy = cell_y(r) - y0, d = sqrt_(dx * dx + dy * dy);
      if (d < 34) { popMk[r][c] = (u8)(1 + (int)(d / 14)); if (g[r][c] & K_POD) R->babies++; g[r][c] = 0; R->popped++; } }
    R->success = 1;
  } else {
    int col = kind;
    if (kind == PRISM) {
      if (hr >= 0 && BASE(g[hr][hc]) >= 1 && BASE(g[hr][hc]) <= 6) col = BASE(g[hr][hc]);
      else { int cnt[7], best = 0; color_counts(g, cnt); col = 1; for (int i = 1; i <= 6; i++) if (cnt[i] > best) { best = cnt[i]; col = i; } }
    }
    R->color = col;
    g[lr][lc] = (u8)col;
    int n = flood_color(g, lr, lc, col, popMk);
    if (n >= 3 || (kind == PRISM && n >= 2)) {
      R->success = 1;
      for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (popMk[r][c]) { if (g[r][c] & K_POD) R->babies++; g[r][c] = 0; R->popped++; }
      for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (popMk[r][c]) { int nb[6][2], k = nbrs(r, c, nb);
        for (int i = 0; i < k; i++) { u8 *v = &g[nb[i][0]][nb[i][1]]; if (*v & K_ICE) { *v &= (u8)~K_ICE; crackMk[nb[i][0]][nb[i][1]] = 1; R->cracked++; } } }
    } else memset(popMk, 0, sizeof popMk);
  }
  if (R->success) {
    R->dropped = mark_floating(g, fallMk);
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (fallMk[r][c]) { if (g[r][c] & K_POD) R->babies++; g[r][c] = 0; }
  }
}

/* ================= tracing a shot ================= */
#define MAXPTS 16
typedef struct { float px[MAXPTS], py[MAXPTS]; int n, lr, lc, hr, hc, ok, bounces; float len, firstBounce; } Trace;
static int hit_test(Grid g, float x, float y, int *hr, int *hc) {
  int v = (int)((y - TOP - 8) / RH + 0.5f) - SV.drop; float best = 13.5f * 13.5f; int found = 0;
  for (int r = v - 1; r <= v + 1; r++) { if (r < 0 || r >= ROWS) continue; float cy = (float)cell_y(r);
    for (int c = 0; c < ncols(r); c++) if (g[r][c]) { float dx = cell_x(r, c) - x, dy = cy - y, d = dx * dx + dy * dy; if (d < best) { best = d; *hr = r; *hc = c; found = 1; } } }
  return found;
}
static void trace(Grid g, float ang, Trace *t) {
  float x = OX, y = OY, dx = cos_(ang * D2R), dy = -sin_(ang * D2R);
  t->n = 0; t->ok = 0; t->bounces = 0; t->len = 0; t->firstBounce = -1; t->hr = -1; t->hc = -1;
  t->px[0] = x; t->py[0] = y; t->n = 1;
  float ceilY = (float)(TOP + SV.drop * RH);
  int hit = 0;
  for (int step = 0; step < 1500; step++) {
    x += dx * 2; y += dy * 2; t->len += 2;
    if (x < FX0 + 8) { x = 2 * (FX0 + 8) - x; dx = -dx; if (t->n < MAXPTS - 1) { t->px[t->n] = x; t->py[t->n] = y; t->n++; } if (t->firstBounce < 0) t->firstBounce = t->len; t->bounces++; }
    if (x > FX1 - 8) { x = 2 * (FX1 - 8) - x; dx = -dx; if (t->n < MAXPTS - 1) { t->px[t->n] = x; t->py[t->n] = y; t->n++; } if (t->firstBounce < 0) t->firstBounce = t->len; t->bounces++; }
    if (y - 8 <= ceilY) { y = ceilY + 8; hit = 2; break; }
    if (hit_test(g, x, y, &t->hr, &t->hc)) { hit = 1; break; }
  }
  if (!hit) return;
  t->px[t->n] = x; t->py[t->n] = y; t->n++;
  float best = 1e9f; int br = -1, bc = -1;
  if (hit == 2) { for (int c = 0; c < ncols(0); c++) if (!g[0][c]) { float d = fabs_(cell_x(0, c) - x); if (d < best) { best = d; br = 0; bc = c; } } }
  else { int nb[6][2], k = nbrs(t->hr, t->hc, nb);
    for (int i = 0; i < k; i++) if (!g[nb[i][0]][nb[i][1]]) { float ddx = cell_x(nb[i][0], nb[i][1]) - x, ddy = cell_y(nb[i][0]) - y, d = ddx * ddx + ddy * ddy; if (d < best) { best = d; br = nb[i][0]; bc = nb[i][1]; } } }
  if (br < 0) { /* fallback: the nearest free spot that touches the reef or the ceiling */
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < ncols(r); c++) if (!g[r][c]) {
      int ok = r == 0; if (!ok) { int nb[6][2], k = nbrs(r, c, nb); for (int i = 0; i < k; i++) if (g[nb[i][0]][nb[i][1]]) ok = 1; }
      if (!ok) continue; float ddx = cell_x(r, c) - x, ddy = cell_y(r) - y, d = ddx * ddx + ddy * ddy; if (d < best) { best = d; br = r; bc = c; } }
  }
  if (br < 0) return;
  t->lr = br; t->lc = bc; t->ok = 1;
}

/* ================= sound queue ================= */
static int sndq[16], sndh = 0, sndt = 0;
static void snd(int s) { int n = (sndt + 1) & 15; if (n == sndh) return; sndq[sndt] = s; sndt = n; }
int tp_next_sound(void) { if (sndh == sndt) return TSND_NONE; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return SV.mute ? TSND_NONE : s; }

/* ================= effects ================= */
enum { FX_POP = 1, FX_FALL, FX_BABY, FX_CRACK, FX_BLAST, FX_RING };
typedef struct { float x, y, vx, vy, t, life; u8 kind, v, on, pad; } Fx;
#define NFX 120
static Fx (*fx__p)[NFX];
#define fx (*fx__p)

static Fx *fx_new(int kind, float x, float y) {
  for (int i = 0; i < NFX; i++) if (!fx[i].on) { Fx *f = &fx[i]; memset(f, 0, sizeof *f); f->on = 1; f->kind = (u8)kind; f->x = x; f->y = y; return f; }
  return 0;
}
typedef struct { float x, y, t; char s[16]; u8 c, on; } Pop;
static Pop (*pops__p)[8];
#define pops (*pops__p)

static void popup(float x, float y, const char *s, int c) {
  int k = 0; float tmax = -1; for (int i = 0; i < 8; i++) { if (!pops[i].on) { k = i; tmax = 99; break; } if (pops[i].t > tmax) { tmax = pops[i].t; k = i; } }
  int w = tw(s, 1) / 2 + 2; if (x < FX0 + w) x = (float)(FX0 + w); if (x > FX1 - w) x = (float)(FX1 - w); if (y < 12) y = 12;
  for (int i = 0; i < 8; i++) if (i != k && pops[i].on && pops[i].t < 0.5f && fabs_(pops[i].y - y) < 11 && fabs_(pops[i].x - x) < 60) y = pops[i].y + 12;
  Pop *p = &pops[k]; p->on = 1; p->x = x; p->y = y; p->t = 0; p->c = (u8)c; p->s[0] = 0; scat(p->s, s);
}
static int fx_busy(void) { for (int i = 0; i < NFX; i++) if (fx[i].on && (fx[i].kind == FX_POP || fx[i].kind == FX_FALL) && fx[i].t < 0.6f) return 1; return 0; }

/* ================= levels ================= */
/* 3-star shot targets: the average of a slightly sloppy autopilot (see test/host.c, mode par) */
static const u8 PAR[NLEV] = { 14, 8, 19, 12, 16, 20, 12, 24, 17, 40, 8, 8, 16, 18, 8, 17, 26, 9, 27, 29, 8, 8, 26, 21, 10, 32, 22, 8, 12, 37, 19, 9, 48, 37, 19, 39, 48, 11, 38, 28, 44, 32, 36, 43, 34, 58, 60, 17, 30, 71, 38, 10, 16, 34, 10, 28, 54, 11, 15, 47 };
typedef struct { int nc, rows, shape, spd, stones, ice, goal, babies; } LDef;
static void level_def(int L, LDef *d) {
  int a = L / 10, k = L % 10;
  d->nc = a == 0 ? (k < 4 ? 3 : 4) : a == 1 ? (k < 6 ? 4 : 5) : a < 4 ? 5 : 6;
  d->rows = 4 + k / 2 + (a >= 2) + (a >= 4) + (k == 9);
  if (L == 0) d->rows = 4;
  d->spd = 8 - a - k / 4; if (d->spd < 4) d->spd = 4; if (d->spd > 8) d->spd = 8;
  d->shape = L == 0 ? 0 : (L * 5 + a) % 8;
  d->stones = a >= 2 ? 2 + k / 2 + (a - 2) : 0;
  d->ice = a >= 3 ? 10 + k * 2 + (a - 3) * 5 : 0;
  d->goal = (a >= 1 && (k % 3 == 1)) || (a == 5 && k % 3 == 2) ? GOAL_RESCUE : GOAL_CLEAR;
  d->babies = d->goal == GOAL_RESCUE ? 3 + a / 2 + k / 4 : 0;
}
static int shape_keep(int shape, int r, int c, int rows) {
  int x = cell_x(r, c) - OX; if (x < 0) x = -x;
  switch (shape) {
    case 1: return x <= 96 - r * 9;                                   /* hanging pyramid */
    case 2: { float a = x / 96.f, b = (r - (rows - 1) * 0.5f) / (rows * 0.5f + 0.5f); if (b < 0) b = -b; return r == 0 || a + b <= 1.15f; } /* diamond */
    case 3: return r < 2 || ((c / 2) % 2 == 0);                      /* pillars */
    case 4: return r < 1 || x >= r * 8;                                /* split */
    case 5: return !(r % 3 == 2 && c % 4 == 1);                        /* holes */
    case 6: return 1;                                                  /* stripes (colours) */
    case 7: return r < 1 || (r + c / 3) % 4 != 3;                      /* zigzag */
  }
  return 1;
}
static void start_level(int L) {
  LDef d; level_def(L, &d);
  memset(SV.grid, 0, sizeof SV.grid);
  SV.mode = MODE_LEVEL; SV.level = (u8)L; SV.shiftPar = 0; SV.drop = 0; SV.misses = 0; SV.streak = 0; SV.shots = 0; SV.score = 0; SV.specials = 0; SV.sinceRow = 0;
  SV.rng = 0x9E3779B9u ^ ((u32)L * 2654435761u); grng(); grng();
  SV.nc = (u8)d.nc; SV.spd = (u8)(d.spd + (has(PK_PATIENT) ? 1 : 0)); SV.goal = (u8)d.goal;
  for (int r = 0; r < d.rows; r++) for (int c = 0; c < ncols(r); c++) {
    if (!shape_keep(d.shape, r, c, d.rows)) continue;
    int col;
    if (d.shape == 6) col = 1 + ((c / 3) + r / 3) % d.nc;
    else col = 1 + grand(d.nc);
    if (d.shape != 6 && grand(100) < 55) { /* clump with a neighbour above or to the left */
      int nb[6][2], n = nbrs(r, c, nb), pick[6], m = 0;
      for (int i = 0; i < n; i++) if ((nb[i][0] < r || (nb[i][0] == r && nb[i][1] < c)) && SV.grid[nb[i][0]][nb[i][1]]) pick[m++] = i;
      if (m) { int i = pick[grand(m)]; col = BASE(SV.grid[nb[i][0]][nb[i][1]]); }
    }
    SV.grid[r][c] = (u8)col;
  }
  /* rocks, frozen pearls, baby pods */
  for (int s = 0, tries = 0; s < d.stones && tries < 400; tries++) { int r = 1 + grand(d.rows - 1), c = grand(ncols(r)); if (BASE(SV.grid[r][c]) >= 1 && BASE(SV.grid[r][c]) <= 6) { SV.grid[r][c] = STONE; s++; } }
  if (d.ice) for (int r = 0; r < d.rows; r++) for (int c = 0; c < COLS; c++) { u8 v = SV.grid[r][c]; if (BASE(v) >= 1 && BASE(v) <= 6 && grand(100) < d.ice) SV.grid[r][c] = (u8)(v | K_ICE); }
  SV.babies = 0;
  for (int b = 0, tries = 0; b < d.babies && tries < 400; tries++) {
    int r = d.rows / 2 + grand(d.rows - d.rows / 2), c = grand(ncols(r)); u8 v = SV.grid[r][c];
    if (BASE(v) >= 1 && BASE(v) <= 6 && !(v & K_POD)) { SV.grid[r][c] = (u8)((v & ~K_ICE) | K_POD); b++; SV.babies++; } }
  SV.babiesTotal = SV.babies;
  { Grid fl; mark_floating(SV.grid, fl); for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (fl[r][c]) SV.grid[r][c] = 0; }
  if (SV.goal == GOAL_RESCUE) { SV.babies = 0; for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (SV.grid[r][c] & K_POD) SV.babies++; SV.babiesTotal = SV.babies; if (!SV.babies) SV.goal = GOAL_CLEAR; }
  SV.par = PAR[L];
  SV.meter = has(PK_FULL) ? 1.f : 0.f; SV.aim = 90;
  SV.rng ^= (u32)(SV.playT * 7919u + SV.shotsAll * 31u + 17u);
  SV.cur = 0; SV.nxt = 0; SV.nxt2 = 0;
  dirty = 1;
}
static void start_endless(void) {
  memset(SV.grid, 0, sizeof SV.grid);
  SV.mode = MODE_ENDLESS; SV.level = 0; SV.shiftPar = 0; SV.drop = 0; SV.misses = 0; SV.streak = 0; SV.shots = 0; SV.score = 0; SV.specials = 0; SV.sinceRow = 0;
  SV.rng ^= 0xA5A5u + SV.playT * 13u + SV.shotsAll; grng();
  SV.nc = 4; SV.spd = 7; SV.goal = GOAL_CLEAR; SV.babies = 0; SV.babiesTotal = 0; SV.par = 0;
  for (int r = 0; r < 6; r++) for (int c = 0; c < ncols(r); c++) {
    int col = 1 + grand(SV.nc);
    if (c > 0 && grand(100) < 45) col = BASE(SV.grid[r][c - 1]); else if (r > 0 && grand(100) < 30 && SV.grid[r - 1][c]) col = BASE(SV.grid[r - 1][c]);
    SV.grid[r][c] = (u8)col; }
  SV.meter = has(PK_FULL) ? 1.f : 0.f; SV.aim = 90; SV.cur = SV.nxt = SV.nxt2 = 0; dirty = 1;
}
static int endless_every(void) { int e = 7 - (int)(SV.score / 5000); return e < 4 ? 4 : e; }
static int endless_colors(void) { return 4 + (SV.score >= 3000) + (SV.score >= 9000); }

/* the next pearl: only colours still on the reef */
static int new_piece(void) {
  int cnt[7], kinds = color_counts(SV.grid, cnt);
  if (!kinds) return 1 + grand(SV.nc);
  if (has(PK_LUCKY)) { int tot = 0; for (int i = 1; i <= 6; i++) tot += cnt[i] + (cnt[i] ? 4 : 0); int p = grand(tot); for (int i = 1; i <= 6; i++) { int w = cnt[i] + (cnt[i] ? 4 : 0); if (p < w) return i; p -= w; } }
  int p = grand(kinds); for (int i = 1; i <= 6; i++) if (cnt[i]) { if (!p) return i; p--; }
  return 1;
}
static void fix_queue(void) {
  int cnt[7], kinds = color_counts(SV.grid, cnt);
  u8 *q[3] = { &SV.cur, &SV.nxt, &SV.nxt2 };
  for (int i = 0; i < 3; i++) { u8 *v = q[i]; if (!*v || (*v <= 6 && kinds && !cnt[*v])) *v = (u8)new_piece(); }
}

/* ================= play state (not saved: rebuilt on load) ================= */
enum { SC_TITLE, SC_STORY, SC_MAP, SC_INTRO, SC_PLAY, SC_PAUSE, SC_WIN, SC_LOSE, SC_HELP };
static int scene = SC_TITLE, sel = 0, helpFrom = SC_TITLE, helpPage = 0;
static int flying = 0, shotKind = 0; static Trace shotTr, guideTr; static float shotDist = 0; static int shotSeg = 0;
static int guideValid = 0; static float guideAim = -1;
static float yoff = 0, endT = -1; static int endKind = 0; /* 1 win, 2 lose */
static float winT = 0; static int winStars = 0, winNew = 0, winRankFrom = 0, winPerk = -1; static u32 winXp = 0, winScore = 0, winXpShown = 0, winBonus = 0;
static Grid savedGrid;
static int lowRow_g(Grid g) { int m = -1; for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (g[r][c] && SV.drop + r > m) m = SV.drop + r; return m; }
static int lowRow(void) { int m = -1; for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (SV.grid[r][c] && SV.drop + r > m) m = SV.drop + r; return m; }

static void spawn_effects(Res *R, int scoreEach) {
  (void)scoreEach;
  for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) {
    if (popMk[r][c]) { Fx *f = fx_new(FX_POP, (float)cell_x(r, c), (float)cell_y(r)); if (f) { f->t = -0.035f * (popMk[r][c] - 1); f->v = savedGrid[r][c] ? savedGrid[r][c] : (u8)R->color; } }
    if (fallMk[r][c]) { Fx *f = fx_new(FX_FALL, (float)cell_x(r, c), (float)cell_y(r)); if (f) { f->v = savedGrid[r][c]; f->vx = (grand(80) - 40) * 1.f; f->vy = -40.f - grand(60); f->t = -0.04f * (grand(4)); } }
    if (crackMk[r][c]) { for (int i = 0; i < 4; i++) { Fx *f = fx_new(FX_CRACK, (float)cell_x(r, c), (float)cell_y(r)); if (f) { f->vx = (float)(grand(120) - 60); f->vy = (float)(-grand(80)); } } }
    u8 was = savedGrid[r][c]; if ((popMk[r][c] || fallMk[r][c]) && (was & K_POD)) { Fx *f = fx_new(FX_BABY, (float)cell_x(r, c), (float)cell_y(r)); if (f) f->t = -0.2f; }
  }
}

/* ================= shooting ================= */
static float seg_len(Trace *t, int i) { return hyp(t->px[i + 1] - t->px[i], t->py[i + 1] - t->py[i]); }
static void fire(void) {
  trace(SV.grid, SV.aim, &shotTr);
  if (!shotTr.ok) { snd(TSND_DENY); return; }
  /* end the path on the spot the pearl will stick to */
  shotTr.px[shotTr.n - 1] = (float)cell_x(shotTr.lr, shotTr.lc); shotTr.py[shotTr.n - 1] = (float)cell_y(shotTr.lr);
  shotKind = SV.cur; SV.cur = SV.nxt; SV.nxt = SV.nxt2; SV.nxt2 = (u8)new_piece();
  flying = 1; shotDist = 0; shotSeg = 0; SV.shots++; guideValid = 0;
  if (!(SV.tips & 1)) { SV.tips |= 1; }
  snd(TSND_FIRE);
}
static void push_row(void) {
  for (int r = ROWS - 1; r > 0; r--) for (int c = 0; c < COLS; c++) SV.grid[r][c] = SV.grid[r - 1][c];
  SV.shiftPar ^= 1;
  for (int c = 0; c < COLS; c++) SV.grid[0][c] = 0;
  int nc = endless_colors();
  for (int c = 0; c < ncols(0); c++) {
    int col = 1 + grand(nc);
    if (c > 0 && grand(100) < 45) col = BASE(SV.grid[0][c - 1]);
    else if (grand(100) < 35 && SV.grid[1][c] && BASE(SV.grid[1][c]) <= 6) col = BASE(SV.grid[1][c]);
    if (SV.score > 6000 && grand(100) < 5) col = STONE;
    SV.grid[0][c] = (u8)col;
  }
  yoff = -RH; snd(TSND_REEF);
}
static void finish_win(void);
static void finish_lose(void);
static void land(void) {
  flying = 0;
  int lr = shotTr.lr, lc = shotTr.lc;
  memcpy(savedGrid, SV.grid, sizeof savedGrid);
  Res R; apply_shot(SV.grid, lr, lc, shotKind, shotTr.hr, shotTr.hc, &R);
  float x = (float)cell_x(lr, lc), y = (float)cell_y(lr);
  if (shotKind == SPARK) { Fx *f = fx_new(FX_BLAST, x, y); if (f) f->life = 0.4f; snd(TSND_SPARK); }
  if (shotKind == PRISM) { Fx *f = fx_new(FX_RING, x, y); if (f) f->v = (u8)R.color; snd(TSND_PRISM); }
  SV.shotsAll++;
  if (R.success) {
    SV.streak++;
    int st = SV.streak - 1; if (st > 4) st = 4;
    u32 pts = (u32)R.popped * 10u + (u32)R.dropped * 20u + (R.dropped >= 5 ? (u32)(R.dropped * R.dropped * 2) : 0u);
    pts = pts * (u32)(2 + st) / 2u;
    u32 bp = (u32)R.babies * (has(PK_RESCUE) ? 500u : 250u);
    SV.score += pts + bp;
    char b[16] = "+"; sputu(b, pts + bp); popup(x, y - 10, b, R.dropped >= 4 ? YEL2 : WHITE);
    if (SV.streak >= 2) { char s2[16] = "STREAK X"; sputi(s2, (2 + st) / 2, 0); if (st & 1) scat(s2, ".5"); popup(x, y + 4, s2, FOAM); }
    if (R.babies) popup(x, y - 22, R.babies > 1 ? "BABIES SAVED!" : "BABY SAVED!", ORA2);
    snd(R.popped >= 7 || R.dropped >= 4 ? TSND_BIGPOP : TSND_POP);
    if (R.dropped) snd(TSND_DROP); if (R.babies) snd(TSND_BABY); if (R.cracked) snd(TSND_ICE);
    SV.meter += (R.popped + R.dropped * 1.5f) / 30.f * (has(PK_TIDE) ? 1.25f : 1.f);
    SV.popped += (u32)(R.popped + R.dropped); SV.rescued += (u32)R.babies;
    if (SV.mode == MODE_LEVEL) { SV.babies = (u8)(SV.babies > R.babies ? SV.babies - R.babies : 0); }
  } else { SV.streak = 0; if (SV.mode == MODE_LEVEL) SV.misses++; snd(TSND_STICK); }
  spawn_effects(&R, 10);
  dirty = 1;
  if (SV.mode == MODE_LEVEL) {
    int left = count_cells(SV.grid);
    if ((SV.goal == GOAL_CLEAR && !left) || (SV.goal == GOAL_RESCUE && !SV.babies)) {
      if (SV.goal == GOAL_RESCUE && left) { /* the rest of the reef lets go */
        for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (SV.grid[r][c]) { Fx *f = fx_new(FX_FALL, (float)cell_x(r, c), (float)cell_y(r)); if (f) { f->v = SV.grid[r][c]; f->vx = (float)(grand(80) - 40); f->vy = -30.f - grand(60); f->t = -0.02f * grand(10); } SV.grid[r][c] = 0; }
        SV.score += (u32)left * 10u; snd(TSND_DROP);
      }
      finish_win(); return;
    }
    if (SV.misses >= SV.spd) { SV.drop++; SV.misses = 0; yoff = -RH; snd(TSND_REEF); }
  } else {
    SV.sinceRow++;
    if (!count_cells(SV.grid)) { SV.score += 1000; popup(OX, 100, "CLEAN SWEEP +1000", YEL2); push_row(); push_row(); SV.sinceRow = 0; }
    else if (SV.sinceRow >= endless_every()) { push_row(); SV.sinceRow = 0; }
    SV.nc = (u8)endless_colors();
  }
  if (lowRow() >= DEADROW) { finish_lose(); return; }
  if (SV.meter >= 1.f) {
    SV.meter = 0; SV.specials++;
    u8 k = (u8)(has(PK_SPARK) && !(SV.specials & 1) ? SPARK : PRISM);
    if (SV.nxt <= 6) SV.nxt = k; else SV.nxt2 = k;
    popup(OX, 150, k == SPARK ? "SPARK PEARL!" : "PRISM PEARL!", YEL2);
  }
  fix_queue();
}
static void add_xp(u32 g) {
  winRankFrom = SV.rank; winPerk = -1; SV.xp += g;
  while (SV.xp >= xp_need(SV.rank) && SV.rank < 99) { SV.xp -= xp_need(SV.rank); SV.rank++; int p = perk_at_rank(SV.rank); if (p >= 0) winPerk = p; }
}
static void finish_win(void) {
  int L = SV.level;
  u32 bonus = SV.goal == GOAL_CLEAR ? 1000u : 600u;
  if (SV.shots < SV.par) bonus += (u32)(SV.par - SV.shots) * 100u;
  SV.score += bonus; winBonus = bonus;
  winStars = SV.shots <= SV.par ? 3 : SV.shots * 2 <= SV.par * 3 ? 2 : 1;
  winNew = SV.score > SV.best[L];
  if (winNew) SV.best[L] = SV.score;
  if (winStars > SV.stars[L]) SV.stars[L] = (u8)winStars;
  if (L + 1 < NLEV && SV.unlocked < L + 1) SV.unlocked = (u8)(L + 1);
  winScore = SV.score; winXp = SV.score / 4u + (u32)winStars * 100u;
  winXpShown = 0; add_xp(winXp);
  SV.levelsWon++; SV.mode = MODE_NONE; dirty = 1;
  endKind = 1; endT = 1.1f;
}
static void finish_lose(void) {
  winScore = SV.score; winNew = 0;
  if (SV.mode == MODE_ENDLESS && SV.score > SV.endlessBest) { SV.endlessBest = SV.score; winNew = 1; }
  winXp = SV.mode == MODE_ENDLESS ? SV.score / 4u : SV.score / 8u; winXpShown = 0; add_xp(winXp);
  winStars = SV.mode == MODE_ENDLESS ? -1 : 0;
  SV.mode = MODE_NONE; dirty = 1;
  endKind = 2; endT = 1.0f; snd(TSND_WARN);
}
static void update_fx(float dt) {
  for (int i = 0; i < NFX; i++) { Fx *f = &fx[i]; if (!f->on) continue; f->t += dt; if (f->t < 0) continue;
    switch (f->kind) {
      case FX_POP: if (f->t > 0.3f) f->on = 0; break;
      case FX_FALL: f->vy += 700 * dt; f->x += f->vx * dt; f->y += f->vy * dt; if (f->x < FX0 + 8) { f->x = FX0 + 8; f->vx = -f->vx * 0.5f; } if (f->x > FX1 - 8) { f->x = FX1 - 8; f->vx = -f->vx * 0.5f; } if (f->y > 260) f->on = 0; break;
      case FX_BABY: f->y -= 70 * dt; f->x += sin_(f->t * 9) * 30 * dt; if (f->y < -12) f->on = 0; break;
      case FX_CRACK: f->vy += 400 * dt; f->x += f->vx * dt; f->y += f->vy * dt; if (f->t > 0.5f) f->on = 0; break;
      case FX_BLAST: case FX_RING: if (f->t > 0.4f) f->on = 0; break;
    } }
  for (int i = 0; i < 8; i++) if (pops[i].on) { pops[i].t += dt; pops[i].y -= 18 * dt; if (pops[i].t > 1.1f) pops[i].on = 0; }
}
static void clear_fx(void) { memset(fx, 0, sizeof fx); memset(pops, 0, sizeof pops); flying = 0; yoff = 0; endT = -1; endKind = 0; guideValid = 0; }

/* ================= drawing the pool ================= */
static float fmodp(float a, float m);
static int cur_area(void) { return SV.mode == MODE_ENDLESS || (scene != SC_INTRO && scene != SC_PLAY && scene != SC_PAUSE && scene != SC_WIN && scene != SC_LOSE && scene != SC_MAP) ? -1 : SV.level / 10; }
static int bgArea = 0;
static void draw_bg(int area, int w) {
  static const u8 TOPC[7] = { SEAL, SEA, SEA, DEEP, NAVY, NAVY, DUSK }, BOTC[7] = { SEA, DEEP, DEEP, NAVY, DUSK, INK, INK };
  int a = area < 0 ? 6 : area;
  for (int y = 0; y < 240; y++) ditherh(0, w - 1, y, TOPC[a], BOTC[a], y * 17 / 240);
  switch (a) {
    case 0: for (int y = 0; y < 170; y++) for (int k = 0; k < 4; k++) { int x0 = 10 + k * 80 - y / 3; for (int x = x0; x < x0 + 10; x++) if (x >= 0 && x < w && BAYER[(y & 3) * 4 + (x & 3)] < 3 - y / 60) pset(x, y, FOAM); } break;
    case 1: for (int k = 0; k < 6; k++) { int bx = 18 + k * (w / 6); for (int y = 239; y > 70 + (k * 37) % 50; y--) { int xx = bx + (int)(sin_(y * 0.05f + k) * 4); hline(xx - 1, xx + 1, y, GRN0); if (y % 18 == k % 18) ellf(xx + ((y / 18) & 1 ? 4 : -4), y, 3, 1, GRN0); } } break;
    case 2: for (int k = 0; k < 2; k++) { int bx = k ? w - 26 : 24; for (int i = 0; i < 7; i++) { int x = bx + (int)(sin_(i * 1.9f) * 12), y = 238 - i * 9; circf(x, y, 6 - i / 2, (i & 1) ? PUR0 : RED0); } } break;
    case 3: line(30, 239, 70, 120, BROWN); line(31, 239, 71, 120, BROWN); hline(54, 84, 150, BROWN); rectf(w - 70, 206, 60, 34, BROWN); for (int i = 0; i < 5; i++) hline(w - 70, w - 11, 210 + i * 6, SANDD); circf(w - 40, 220, 5, NAVY); ello(w - 40, 220, 5, 5, SANDD); break;
    case 4: for (int i = 0; i < 70; i++) { int x = (int)(hash2(i, 3) * w), y = (int)(hash2(i, 7) * 220); pset(x, y, i % 3 == 0 ? GRN2 : i % 3 == 1 ? FOAM : PUR2); } for (int k = 0; k < 4; k++) { int x = 20 + k * (w / 4); rectf(x - 1, 228, 3, 10, LGREY); ellf(x, 227, 5, 3, k & 1 ? GRN1 : PUR1); } break;
    case 5: ellf(w / 2, -30, 70, 60, DEEP); ellf(w / 2, -40, 50, 45, SEA); for (int y = 0; y < 240; y++) { int jl = 4 + (int)(nz(y * 0.07f) * 6 + 6), jr = 4 + (int)(nz(y * 0.06f + 9) * 6 + 6); hline(0, jl, y, INK); hline(w - 1 - jr, w - 1, y, INK); }
      for (int i = 0; i < 40; i++) pset((int)(hash2(i, 11) * w), (int)(hash2(i, 12) * 230), FOAM); break;
    case 6: for (int i = 0; i < 50; i++) pset((int)(hash2(i, 21) * w), (int)(hash2(i, 22) * 230), i & 1 ? PUR2 : SEAL); break;
  }
  int sand = a <= 2 ? SAND : a == 3 ? SANDD : BROWN, sd = a <= 2 ? SANDD : BROWN;
  for (int y = 229; y < 240; y++) hline(0, w - 1, y, y == 229 ? sd : sand);
  for (int i = 0; i < 40; i++) pset((int)(hash2(i, 31) * w), 231 + (int)(hash2(i, 32) * 8), sd);
}
static void draw_walls(void) {
  for (int y = 0; y < 240; y++) { ditherh(0, 7, y, DGREY, GREY, (int)(hash2(y / 4, 1) * 6)); hline(FX1, FX1 + 3, y, DGREY); }
  for (int y = 0; y < 240; y += 3) pset(7, y, INK);
}
static void draw_ceiling(int y1) {
  if (y1 < 1) return;
  for (int y = 0; y < y1; y++) { int band = y / 7; hline(FX0, FX1 - 1, y, (band & 1) ? SANDD : BROWN); }
  for (int y = 6; y < y1; y += 7) hline(FX0, FX1 - 1, y, INK);
  for (int x = FX0 + 6; x < FX1; x += 24) for (int y = 0; y < y1; y++) if (((y / 7) & 1) == ((x / 24) & 1)) pset(x, y, INK);
  hline(FX0, FX1 - 1, y1, INK);
  for (int x = FX0 + 3; x < FX1; x += 12) { pset(x, y1 + 1, SANDD); pset(x + 1, y1 + 2, SANDD); }
}
static void draw_reef(int yo) {
  draw_ceiling(TOP + SV.drop * RH + yo - 2);
  for (int r = 0; r < ROWS; r++) for (int c = 0; c < ncols(r); c++) if (SV.grid[r][c]) draw_cell(cell_x(r, c), cell_y(r) + yo, SV.grid[r][c]);
}
static void draw_fx(void) {
  for (int i = 0; i < NFX; i++) { Fx *f = &fx[i]; if (!f->on) continue; int x = (int)f->x, y = (int)f->y;
    switch (f->kind) {
      case FX_POP: { int b = BASE(f->v); if (f->t < 0) { draw_cell(x, y, f->v); break; } if (b < 1 || b > 6) { if (b == STONE) { int r = 4 + (int)(f->t * 30); ello(x, y, r, r, LGREY); } break; }
        int r = 5 + (int)(f->t * 40); ello(x, y, r, r, RAMP[b][2]); if (r > 6) ello(x, y, r - 2, r - 2, RAMP[b][1]);
        for (int k = 0; k < 4; k++) { float a = k * 1.5708f + 0.7f; rectf(x + (int)(cos_(a) * r * 1.2f), y + (int)(sin_(a) * r * 1.2f), 2, 2, RAMP[b][1]); } break; }
      case FX_FALL: if (f->t < 0) draw_cell(x, y, f->v); else draw_cell(x, y, f->v & ~K_ICE); break;
      case FX_BABY: if (f->t >= 0) { draw_baby(x, y); if (((int)(f->t * 6)) & 1) { pset(x - 1, y - 6, FOAM); pset(x + 2, y - 9, FOAM); } } else draw_baby(x, y); break;
      case FX_CRACK: rectf(x, y, 2, 2, (i & 1) ? WHITE : FOAM); break;
      case FX_BLAST: { int r = 6 + (int)(f->t * 90); ello(x, y, r, r, YEL2); ello(x, y, r - 3, r - 3, ORA1); if (f->t < 0.12f) circf(x, y, 10, WHITE); break; }
      case FX_RING: { int r = 6 + (int)(f->t * 70); for (int k = 0; k < 6; k++) ello(x, y, r + k, r + k, RAMP[1 + k][1]); break; }
    } }
  for (int i = 0; i < 8; i++) if (pops[i].on) textc((int)pops[i].x, (int)pops[i].y, pops[i].s, pops[i].c, 1, 1);
}
static void draw_crab(int cx, float aim) {
  int cy = 233;
  /* shell on the back */
  ellf(cx + 13, cy + 2, 15, 10, RED2); ello(cx + 13, cy + 2, 15, 10, RED0); ello(cx + 13, cy + 2, 9, 6, RED1); ello(cx + 14, cy + 2, 4, 3, RED1); pset(cx + 8, cy - 4, WHITE); pset(cx + 9, cy - 5, WHITE);
  /* legs */
  for (int k = 0; k < 3; k++) { line(cx - 6 - k * 4, cy + 3, cx - 12 - k * 4, 239, ORA0); line(cx + 2 + k * 3, cy + 4, cx + 4 + k * 4, 239, ORA0); }
  ellf(cx - 2, cy + 1, 12, 6, ORA1); hline(cx - 12, cx + 8, cy + 5, ORA0); hline(cx - 9, cx + 5, cy + 6, ORA0);
  /* arms and claws */
  line(cx - 10, cy - 1, cx - 18, cy - 9, ORA0); line(cx - 10, cy, cx - 18, cy - 8, ORA0);
  line(cx + 6, cy - 1, cx + 16, cy - 9, ORA0); line(cx + 6, cy, cx + 16, cy - 8, ORA0);
  circf(cx - 20, cy - 11, 5, ORA1); circf(cx + 18, cy - 11, 5, ORA1); hline(cx - 22, cx - 16, cy - 12, ORA0); hline(cx + 16, cx + 22, cy - 12, ORA0);
  pset(cx - 22, cy - 15, ORA2); pset(cx + 16, cy - 15, ORA2);
  /* eyes on stalks look where you aim */
  float dx = cos_(aim * D2R), dy = -sin_(aim * D2R);
  for (int s = -1; s <= 1; s += 2) { int ex = cx - 2 + s * 8, ey = cy - 10; line(cx - 2 + s * 3, cy - 4, ex, ey + 2, ORA0); circf(ex, ey, 3, WHITE); ello(ex, ey, 3, 3, INK); rectf(ex + (int)(dx * 1.6f + 0.5f) - (dx < 0), ey + (int)(dy * 1.6f) - (dy < 0) , 2, 2, INK); }
  hline(cx - 5, cx + 1, cy + 1, ORA0); pset(cx - 6, cy, ORA0); pset(cx + 2, cy, ORA0);
}
static int shot_light(int k) { return k >= 1 && k <= 6 ? RAMP[k][2] : WHITE; }
static void draw_guide(void) {
  if (!guideValid || guideAim != SV.aim) { trace(SV.grid, SV.aim, &guideTr); guideValid = 1; guideAim = SV.aim; }
  Trace *t = &guideTr; if (t->n < 2) return;
  float total = 0; for (int i = 0; i + 1 < t->n; i++) total += seg_len(t, i);
  float lim = total; if (!has(PK_GUIDE) && t->firstBounce > 0) lim = minf(total, t->firstBounce + 36);
  float ph = SV.lowfx ? 0 : (T * 24) - 8 * floor_(T * 3); int col = shot_light(SV.cur);
  float acc = 0;
  for (int i = 0; i + 1 < t->n; i++) { float L = seg_len(t, i); if (L <= 0) continue; float ux = (t->px[i + 1] - t->px[i]) / L, uy = (t->py[i + 1] - t->py[i]) / L;
    float s0 = 8 - fmodp(acc - ph, 8); if (s0 >= 8) s0 -= 8;
    for (float s = s0; s < L; s += 8) { float g = acc + s; if (g < 14 || g > lim) continue; int x = (int)(t->px[i] + ux * s), y = (int)(t->py[i] + uy * s); rectf(x, y, 2, 2, col); }
    acc += L; }
  if (has(PK_GUIDE) && t->ok) { int x = cell_x(t->lr, t->lc), y = cell_y(t->lr); ello(x, y, 7, 7, col); ello(x, y, 6, 6, INK); }
  /* pointer */
  float dx = cos_(SV.aim * D2R), dy = -sin_(SV.aim * D2R);
  for (int k = 11; k < 17; k++) rectf(OX + (int)(dx * k) - 1, OY + (int)(dy * k) - 1, 2, 2, WHITE);
}
static void draw_bar(int x, int y, int w, int h, float f, int fg, int bg) { rectf(x, y, w, h, INK); rectf(x + 1, y + 1, w - 2, h - 2, bg); int fw = (int)((w - 2) * clampf(f, 0, 1)); if (fw > 0) rectf(x + 1, y + 1, fw, h - 2, fg); }
static void draw_rank(int x, int y, int w) {
  char b[24] = "SHELL RANK "; sputi(b, SV.rank, 0); text(x, y, b, FOAM, 1);
  draw_bar(x, y + 12, w, 7, (float)SV.xp / (float)xp_need(SV.rank), YEL1, DEEP);
}
static void draw_hud(void) {
  rectf(FX1 + 4, 0, 320 - FX1 - 4, 240, NAVY); for (int y = 0; y < 240; y++) pset(FX1 + 4, y, DEEP);
  char b[32];
  int lv = SV.mode == MODE_ENDLESS;
  text(HUDX, 4, lv ? "DEEP TIDE" : AREA_NAME[SV.level / 10], FOAM, 1);
  if (lv) text(HUDX, 16, "ENDLESS", WHITE, 1); else { b[0] = 0; scat(b, "LEVEL "); sputi(b, SV.level / 10 + 1, 0); scat(b, "-"); sputi(b, SV.level % 10 + 1, 0); text(HUDX, 16, b, WHITE, 1); }
  text(HUDX, 34, "SCORE", GREY, 1); b[0] = 0; sputu(b, SV.score); text(HUDX, 46, b, YEL1, 1);
  if (lv) { text(HUDX, 62, "BEST", GREY, 1); b[0] = 0; sputu(b, SV.endlessBest); text(HUDX + 40, 62, b, LGREY, 1); }
  else if (SV.goal == GOAL_RESCUE) { draw_baby(HUDX + 6, 67); b[0] = 0; scat(b, "FREE "); sputi(b, SV.babiesTotal - SV.babies, 0); scat(b, "/"); sputi(b, SV.babiesTotal, 0); text(HUDX + 16, 62, b, ORA2, 1); }
  else { b[0] = 0; scat(b, "PEARLS "); sputi(b, count_cells(SV.grid), 0); text(HUDX, 62, b, LGREY, 1); }
  if (!lv) {
    int tier = SV.shots <= SV.par ? 3 : SV.shots * 2 <= SV.par * 3 ? 2 : 1;
    for (int i = 0; i < 3; i++) star7(HUDX + i * 9, 80, i < tier ? YEL1 : DGREY);
    b[0] = 0; if (tier > 1) { int left = (tier == 3 ? SV.par : (SV.par * 3) / 2) - SV.shots; sputi(b, left, 0); scat(b, " LEFT"); } else scat(b, "KEEP GOING");
    text(HUDX + 30, 78, b, tier > 1 ? WHITE : GREY, 1);
  } else { b[0] = 0; scat(b, "SHOTS "); sputi(b, SV.shots, 0); text(HUDX, 78, b, LGREY, 1); }
  text(HUDX, 96, "NEXT", GREY, 1); text(HUDX + 46, 96, ">> SWAPS", GREY, 1);
  draw_shot(HUDX + 10, 118, SV.nxt);
  if (has(PK_SIGHT)) draw_shot(HUDX + 32, 118, SV.nxt2);
  int every = lv ? endless_every() : SV.spd, done = lv ? SV.sinceRow : SV.misses;
  text(HUDX, 134, lv ? "NEW ROW IN" : "REEF DROPS IN", GREY, 1);
  for (int i = 0; i < every; i++) { int x = HUDX + 5 + i * 12, y = 153; if (i < every - done) { circf(x, y, 4, SEAL); pset(x - 1, y - 2, FOAM); } else ello(x, y, 4, 4, DEEP); }
  text(HUDX, 166, "TIDE METER", GREY, 1);
  draw_bar(HUDX, 179, 106, 9, SV.meter, SV.meter > 0.85f && ((int)(T * 6) & 1) ? FOAM : SEAL, DEEP);
  draw_rank(HUDX, 196, 106);
  text(HUDX, 226, "<< PAUSE", DGREY, 1);
}
static void draw_play(int showAim) {
  draw_bg(bgArea, FX1 + 4); draw_walls();
  int yo = (int)yoff;
  draw_reef(yo);
  /* the line the reef must not cross */
  int warn = lowRow() >= DEADROW - 2, fl = warn && ((int)(T * 4) & 1);
  for (int x = FX0; x < FX1; x += 8) hline(x, x + 3, 191, fl ? RED1 : warn ? RED0 : (bgArea >= 0 && bgArea <= 2) ? FOAM : SEAL);
  draw_fx();
  if (showAim && !flying && endT < 0) draw_guide();
  if (flying) {
    float d = shotDist; float x = shotTr.px[0], y = shotTr.py[0];
    for (int i = 0; i + 1 < shotTr.n; i++) { float L = seg_len(&shotTr, i); if (d <= L) { float f = L > 0 ? d / L : 1; x = shotTr.px[i] + (shotTr.px[i + 1] - shotTr.px[i]) * f; y = shotTr.py[i] + (shotTr.py[i + 1] - shotTr.py[i]) * f; break; } d -= L; x = shotTr.px[i + 1]; y = shotTr.py[i + 1]; }
    draw_shot((int)x, (int)y, shotKind);
  }
  draw_crab(OX, SV.aim);
  if (!flying && endT < 0) draw_shot(OX, OY, SV.cur);
  draw_shot(56, 226, SV.nxt); ello(56, 226, 9, 9, INK);
  draw_hud();
  if (SV.mode == MODE_LEVEL && SV.level == 0 && SV.shots == 0 && scene == SC_PLAY) { textc(OX, 150, "SPIN THE WHEEL TO AIM", WHITE, 1, 1); textc(OX, 164, "PRESS PLAY TO SHOOT", WHITE, 1, 1); }
}
static float fmodp(float a, float m) { float r = a - m * floor_(a / m); return r; }

/* ================= panels and menus ================= */
static void panel(int x, int y, int w, int h) { rectf(x + 3, y + 3, w, h, INK); rectf(x, y, w, h, NAVY); recto(x, y, w, h, SEAL); recto(x + 1, y + 1, w - 2, h - 2, DEEP); }
static int menuAcc = 0, nav = 0;
static void menu_list(int x, int y, const char *const *items, int n, int sl) {
  for (int i = 0; i < n; i++) { int yy = y + i * 16; if (i == sl) { draw_shot(x + 6, yy + 4, 1 + ((int)(T * 2)) % 6); text(x + 18, yy, items[i], WHITE, 1); } else text(x + 18, yy, items[i], LGREY, 1); }
}
static void level_label(char *b, int L) { b[0] = 0; sputi(b, L / 10 + 1, 0); scat(b, "-"); sputi(b, L % 10 + 1, 0); }
static const char *level_tip(int L) {
  switch (L) {
    case 0: return "Spin the wheel to aim. Press play or the centre to shoot.";
    case 1: return "Match 3 or more pearls of one colour to pop them.";
    case 2: return "Pearls left hanging fall off for big points.";
    case 3: return ">> swaps your pearl with the next one.";
    case 4: return "Miss too often and the reef drops a row. Keep it above the line!";
    case 5: return "Pops fill the tide meter. When it is full you get a Prism pearl that pops any colour.";
    case 11: return "Baby crabs are stuck in pods. Pop or drop every pod to win.";
    case 20: return "Grey rocks never pop. Drop them by popping what holds them up.";
    case 30: return "Frozen pearls crack open when a pearl next to them pops.";
  }
  if (L % 10 == 9) return "The last level of this area. Take your time.";
  return "Bounce shots off the walls to reach hidden spots.";
}
static void draw_intro(void) {
  draw_play(0);
  panel(14, 30, 180, 150);
  char b[40];
  if (SV.mode == MODE_ENDLESS) {
    textc(104, 40, "DEEP TIDE", YEL1, 2, 1);
    textwc(104, 70, "A new row pushes in every few shots. How long can you last?", WHITE, 21, 0);
    b[0] = 0; scat(b, "BEST "); sputu(b, SV.endlessBest); textc(104, 128, b, LGREY, 1, 0);
  } else {
    b[0] = 0; scat(b, "LEVEL "); level_label(b + 6, SV.level); textc(104, 38, b, YEL1, 2, 1);
    textc(104, 62, AREA_NAME[SV.level / 10], FOAM, 1, 0);
    textc(104, 80, SV.goal == GOAL_RESCUE ? "FREE EVERY BABY CRAB" : "POP EVERY PEARL", WHITE, 1, 0);
    b[0] = 0; sputi(b, SV.par, 0); scat(b, " SHOTS FOR 3 STARS"); for (int i = 0; i < 3; i++) star7(64 + i * 10, 96, YEL1); textc(104, 108, b, LGREY, 1, 0);
    textwc(104, 126, level_tip(SV.level), FOAM, 21, 0);
  }
  textc(104, 166, "PRESS PLAY", (int)(T * 2) & 1 ? WHITE : GREY, 1, 0);
}
static void start_play_scene(void) { clear_fx(); fix_queue();
  if (SV.meter >= 1.f && SV.nxt <= 6 && SV.nxt2 <= 6) { SV.meter = 0; SV.specials++; SV.nxt = (u8)(has(PK_SPARK) && !(SV.specials & 1) ? SPARK : PRISM); } bgArea = SV.mode == MODE_ENDLESS ? -1 : SV.level / 10; scene = SC_INTRO; }
static void scene_intro(u32 pr) {
  draw_intro();
  if (pr & (TP_PLAY | TP_CENTER)) { scene = SC_PLAY; snd(TSND_MENU); }
  if (pr & TP_LEFT) { scene = SC_MAP; sel = SV.mode == MODE_LEVEL ? SV.level : SV.unlocked; snd(TSND_MENU); }
}
static void scene_play(u32 pr, int wh, float dt) {
  if (wh && !flying && endT < 0) { float per = (wh > 2 || wh < -2) ? 1.6f : 1.0f; SV.aim = clampf(SV.aim - wh * per, 10, 170); }
  if (yoff < 0) { yoff += 70 * dt; if (yoff > 0) yoff = 0; guideValid = 0; }
  if (endT >= 0) {
    endT -= dt; update_fx(dt); draw_play(0);
    if (endT < 0 && !fx_busy()) { scene = endKind == 1 ? SC_WIN : SC_LOSE; winT = 0; snd(endKind == 1 ? TSND_WIN : TSND_LOSE); }
    else if (endT < 0) endT = 0.05f;
    return;
  }
  if (pr & TP_LEFT) { scene = SC_PAUSE; sel = 0; snd(TSND_MENU); dirty = 1; draw_play(0); return; }
  if (!flying) {
    if (pr & TP_RIGHT) { u8 t = SV.cur; SV.cur = SV.nxt; SV.nxt = t; snd(TSND_SWAP); guideValid = 0; }
    else if ((pr & (TP_PLAY | TP_CENTER)) && yoff > -3) fire();
  }
  if (flying) {
    float before = shotDist; shotDist += 540 * dt;
    float acc = 0; for (int i = 0; i + 1 < shotTr.n; i++) { acc += seg_len(&shotTr, i); if (i + 2 < shotTr.n && before < acc && shotDist >= acc) snd(TSND_BOUNCE); }
    if (shotDist >= acc) land();
  }
  update_fx(dt);
  { static int wasWarn = 0; int w = lowRow() >= DEADROW - 2; if (w && !wasWarn) snd(TSND_WARN); wasWarn = w; }
  if (scene == SC_PLAY) draw_play(1);
}
static void scene_pause(u32 pr) {
  static const char *IT[6] = { "RESUME", "RESTART", "LEVEL MAP", "SOUND", "HOW TO PLAY", "TITLE" };
  draw_play(0); panel(30, 40, 148, 150); textc(104, 48, "PAUSED", YEL1, 2, 1);
  sel = (sel + nav + 6 * 8) % 6; menu_list(42, 78, IT, 6, sel); text(140, 78 + 48, SV.mute ? "OFF" : "ON", SV.mute ? GREY : GRN2, 1);
  if (pr & TP_LEFT) { scene = SC_PLAY; snd(TSND_MENU); return; }
  if (pr & (TP_PLAY | TP_CENTER)) { snd(TSND_MENU);
    switch (sel) {
      case 0: scene = SC_PLAY; break;
      case 1: if (SV.mode == MODE_ENDLESS) start_endless(); else start_level(SV.level); start_play_scene(); break;
      case 2: scene = SC_MAP; sel = SV.mode == MODE_LEVEL ? SV.level : SV.unlocked; break;
      case 3: SV.mute = !SV.mute; dirty = 1; break;
      case 4: helpFrom = SC_PAUSE; helpPage = 0; scene = SC_HELP; break;
      case 5: scene = SC_TITLE; sel = 0; break;
    } }
}
static void draw_endpanel(void) {
  draw_play(0); panel(16, 16, 288, 204); char b[48];
  int win = scene == SC_WIN;
  if (win) {
    textc(160, 26, SV.goal == GOAL_RESCUE ? "BABIES SAFE!" : "REEF CLEARED!", YEL1, 2, 1);
    for (int i = 0; i < 3; i++) { int lit = i < winStars && winT > 0.35f + i * 0.35f; star14(118 + i * 30, 52, lit ? YEL1 : DGREY, lit ? YEL0 : INK); }
  } else textc(160, 28, winStars < 0 ? "THE TIDE IS IN" : "THE REEF GOT NIB", RED2, 2, 1);
  int y = win ? 74 : 56;
  b[0] = 0; scat(b, "SCORE "); sputu(b, winScore); textc(160, y, b, WHITE, 1, 0); y += 12;
  if (win && winBonus) { b[0] = 0; scat(b, "WITH BONUS +"); sputu(b, winBonus); textc(160, y, b, LGREY, 1, 0); y += 12; }
  if (winNew) { textc(160, y, "NEW BEST!", ((int)(T * 4) & 1) ? YEL2 : ORA1, 1, 0); y += 12; }
  /* xp fills the rank bar on its own */
  y += 4; b[0] = 0; scat(b, "+"); sputu(b, winXp); scat(b, " XP"); textc(160, y, b, FOAM, 1, 0); y += 14;
  draw_rank(60, y, 200); y += 26;
  if (SV.rank > winRankFrom) {
    b[0] = 0; scat(b, "RANK UP! "); sputi(b, SV.rank, 0); textc(160, y, b, YEL2, 1, 1); y += 12;
    if (winPerk >= 0) { textc(160, y, PERK_NAME[winPerk], ORA2, 1, 0); y += 12; y = textwc(160, y, PERK_DESC[winPerk], LGREY, 33, 0); }
  } else { int p = next_perk(); if (p >= 0) { b[0] = 0; scat(b, "RANK "); sputi(b, PERK_RANK[p], 0); scat(b, ": "); textc(160, y, b, GREY, 1, 0); y += 12; textc(160, y, PERK_NAME[p], LGREY, 1, 0); } }
  if (win) textc(160, 204, SV.level + 1 < NLEV ? "PLAY: NEXT  >>: AGAIN" : "PLAY: MAP  >>: AGAIN", (int)(T * 2) & 1 ? WHITE : GREY, 1, 0);
  else textc(160, 204, "PLAY: TRY AGAIN  <<: MAP", (int)(T * 2) & 1 ? WHITE : GREY, 1, 0);
}
static int lastMode = MODE_LEVEL; static int lastLevel = 0;
static void scene_end(u32 pr, float dt) {
  float before = winT; winT += dt; update_fx(dt);
  if (scene == SC_WIN) for (int i = 0; i < winStars; i++) if (before < 0.35f + i * 0.35f && winT >= 0.35f + i * 0.35f) snd(TSND_STAR);
  if (before < 1.4f && winT >= 1.4f && SV.rank > winRankFrom) snd(TSND_RANK);
  draw_endpanel();
  if (winT < 0.5f) return;
  if (pr & (TP_PLAY | TP_CENTER)) { snd(TSND_MENU);
    if (lastMode == MODE_ENDLESS) start_endless();
    else if (scene == SC_WIN && lastLevel + 1 < NLEV) start_level(lastLevel + 1);
    else if (scene == SC_WIN) { scene = SC_MAP; sel = lastLevel; return; }
    else start_level(lastLevel);
    start_play_scene(); return; }
  if (pr & TP_RIGHT) { snd(TSND_MENU); if (lastMode == MODE_ENDLESS) start_endless(); else start_level(lastLevel); start_play_scene(); return; }
  if (pr & TP_LEFT) { snd(TSND_MENU); if (lastMode == MODE_ENDLESS) { scene = SC_TITLE; sel = 2; } else { sel = lastLevel + (scene == SC_WIN && lastLevel + 1 < NLEV); scene = SC_MAP; } }
}

/* level map: 10 tiles per area */
static void scene_map(u32 pr) {
  if (sel > SV.unlocked) sel = SV.unlocked; if (sel < 0) sel = 0;
  sel += nav; if (sel < 0) sel = 0; if (sel > SV.unlocked) sel = SV.unlocked;
  if (pr & TP_RIGHT) { int na = (sel / 10 + 1) * 10; if (na > SV.unlocked) na = 0; sel = na; snd(TSND_MENU); }
  int area = sel / 10; draw_bg(area, 320);
  char b[40]; rectf(0, 0, 320, 22, NAVY); hline(0, 319, 22, SEAL);
  b[0] = 0; scat(b, "AREA "); sputi(b, area + 1, 0); scat(b, ": "); scat(b, AREA_NAME[area]); text(8, 6, b, FOAM, 1);
  { int st = 0; for (int i = 0; i < NLEV; i++) st += SV.stars[i]; b[0] = 0; sputi(b, st, 0); scat(b, "/180"); star7(250, 7, YEL1); text(260, 6, b, WHITE, 1); }
  for (int i = 0; i < 10; i++) {
    int L = area * 10 + i, x = 18 + (i % 5) * 60, y = 34 + (i / 5) * 64, locked = L > SV.unlocked, s = L == sel;
    rectf(x + 2, y + 2, 50, 52, INK); rectf(x, y, 50, 52, locked ? DGREY : s ? SEA : DEEP); recto(x, y, 50, 52, s ? WHITE : locked ? GREY : SEAL);
    if (locked) { rectf(x + 18, y + 22, 14, 11, GREY); ello(x + 25, y + 20, 4, 5, GREY); rectf(x + 24, y + 26, 2, 3, INK); continue; }
    b[0] = 0; sputi(b, i + 1, 0); textc(x + 25, y + 8, b, WHITE, 2, 1);
    for (int k = 0; k < 3; k++) star7(x + 11 + k * 10, y + 38, k < SV.stars[L] ? YEL1 : INK);
    LDef d; level_def(L, &d); if (d.goal == GOAL_RESCUE) draw_baby(x + 42, y + 8);
    if (s) draw_shot(x + 25, y - 2 + (int)(sin_(T * 5) * 2), 1 + area % 6);
  }
  panel(8, 166, 304, 66);
  { LDef d; level_def(sel, &d); b[0] = 0; scat(b, "LEVEL "); level_label(b + 6, sel); text(18, 174, b, YEL1, 1);
    text(110, 174, d.goal == GOAL_RESCUE ? "FREE THE BABIES" : "POP EVERY PEARL", WHITE, 1);
    b[0] = 0; scat(b, "BEST "); sputu(b, SV.best[sel]); text(18, 188, b, LGREY, 1); }
  draw_rank(18, 204, 150);
  { int p = next_perk(); if (p >= 0) { text(178, 204, "NEXT REWARD", GREY, 1); text(178, 216, PERK_NAME[p], LGREY, 1); } else text(178, 210, "ALL REWARDS!", GRN2, 1); }
  text(232, 188, ">> AREA", GREY, 1);
  if (pr & (TP_PLAY | TP_CENTER)) { snd(TSND_MENU); if (SV.mode == MODE_LEVEL && SV.level == sel) start_play_scene(); else { start_level(sel); start_play_scene(); } }
  if (pr & TP_LEFT) { scene = SC_TITLE; sel = 1; snd(TSND_MENU); }
}
static void scene_title(u32 pr) {
  draw_bg(0, 320);
  /* a little reef across the top */
  for (int c = 0; c < 20; c++) { draw_cell(8 + c * 16, 6, 1 + (c * 7 + 3) % 6); if (c < 19 && (c % 3)) draw_cell(16 + c * 16, 20, 1 + (c * 5 + 1) % 6); }
  textc(160, 44, "TIDEPOP", YEL1, 3, 1); textc(160, 44 + 38, "NIB'S POOL OF PEARLS", FOAM, 1, 1);
  char cont[24] = "CONTINUE ";
  if (SV.mode == MODE_LEVEL) level_label(cont + 9, SV.level); else if (SV.mode == MODE_ENDLESS) scat(cont, "TIDE"); else { cont[0] = 0; scat(cont, SV.started ? "PLAY " : "START"); if (SV.started) level_label(cont + 5, SV.unlocked); }
  const char *IT[5] = { cont, "LEVEL MAP", "DEEP TIDE", "HOW TO PLAY", "SOUND" };
  sel = (sel + nav + 50) % 5;
  panel(96, 102, 160, 92); menu_list(104, 110, IT, 5, sel); text(214, 110 + 64, SV.mute ? "OFF" : "ON", SV.mute ? GREY : GRN2, 1);
  draw_crab(48, 70 + 40 * sin_(T));
  draw_rank(100, 206, 150);
  if (pr & (TP_PLAY | TP_CENTER)) { snd(TSND_MENU);
    switch (sel) {
      case 0: if (!SV.started) { SV.started = 1; dirty = 1; scene = SC_STORY; break; }
        if (SV.mode != MODE_NONE) start_play_scene(); else { start_level(SV.unlocked); start_play_scene(); } break;
      case 1: scene = SC_MAP; sel = SV.mode == MODE_LEVEL ? SV.level : SV.unlocked; break;
      case 2: if (SV.mode != MODE_ENDLESS) start_endless(); start_play_scene(); break;
      case 3: helpFrom = SC_TITLE; helpPage = 0; scene = SC_HELP; break;
      case 4: SV.mute = !SV.mute; dirty = 1; break;
    } }
}
static void scene_story(u32 pr) {
  draw_bg(0, 320); panel(20, 24, 280, 180);
  textc(160, 34, "NIB'S TIDE POOL", YEL1, 2, 1);
  int y = textwc(160, 64, "Nib the hermit crab lives in a sunny tide pool. A reef of sea glass pearls is growing down from the old raft above, and baby crabs are stuck inside it.", WHITE, 33, 0);
  textwc(160, y + 8, "Shoot pearls to match 3 of a colour and pop them. Free the babies and keep the reef above the line!", FOAM, 33, 0);
  textc(160, 186, "PRESS PLAY", (int)(T * 2) & 1 ? WHITE : GREY, 1, 0);
  draw_crab(160, 90);
  if (pr & (TP_PLAY | TP_CENTER)) { snd(TSND_MENU); start_level(0); start_play_scene(); }
}
static void scene_help(u32 pr) {
  draw_bg(1, 320); panel(10, 8, 300, 224);
  static const char *P0[] = { "SPIN THE WHEEL", "aim your pearl", "PLAY OR CENTRE", "shoot", ">> (FORWARD)", "swap with the next pearl", "<< (BACK)", "pause, or go back in menus" };
  static const char *P1[] = { "Match 3 or more of a colour to pop them. Pearls that hang free fall off for bonus points.",
    "Each miss uses up one dot of the reef meter. When the dots run out, the reef drops a row. If it crosses the line, Nib is caught.",
    "Pops fill the tide meter. A full meter gives a Prism pearl that pops any colour, and later a Spark that blasts." };
  static const char *P2[] = { "Grey rocks never pop: drop them. Frozen pearls crack when a pearl beside them pops. Pods hold baby crabs: pop or drop them.",
    "Every level gives XP. Your Shell rank goes up by itself and unlocks rewards like a longer aim line.",
    "Your game saves by itself, even in the middle of a level." };
  textc(160, 16, helpPage == 0 ? "CONTROLS" : helpPage == 1 ? "HOW IT WORKS" : "MORE TO KNOW", YEL1, 1, 1);
  if (helpPage == 0) { for (int i = 0; i < 4; i++) { text(24, 40 + i * 40, P0[i * 2], WHITE, 1); text(40, 54 + i * 40, P0[i * 2 + 1], FOAM, 1); } text(24, 200, "The MENU button is not used.", GREY, 1); }
  else { int y = 36; const char **P = helpPage == 1 ? P1 : P2; for (int i = 0; i < 3; i++) y = textw(24, y, P[i], i & 1 ? FOAM : WHITE, 34) + 10; }
  char b[24] = "PAGE "; sputi(b, helpPage + 1, 0); scat(b, "/3  PLAY: NEXT"); textc(160, 216, b, GREY, 1, 0);
  if (pr & (TP_PLAY | TP_CENTER | TP_RIGHT)) { helpPage++; snd(TSND_MENU); if (helpPage > 2) { scene = helpFrom; helpPage = 0; } }
  else if (nav > 0 && helpPage < 2) helpPage++; else if (nav < 0 && helpPage > 0) helpPage--;
  if (pr & TP_LEFT) { scene = helpFrom; snd(TSND_MENU); }
}

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.rank = 1; SV.aim = 90; SV.rng = 0x1234567u; }
void tp_init(uint32_t seed) {
  rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; build_sprites();
  for (int i = 0; i < 32; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
  scene = SC_TITLE; sel = 0; clear_fx();
}
void tp_wheel(int ticks) { wheelAcc += ticks; }
void tp_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; wh = 0; }
  if (SV.mode != MODE_NONE) { lastMode = SV.mode; lastLevel = SV.level; }
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_STORY: scene_story(pr); break;
    case SC_MAP: scene_map(pr); break;
    case SC_INTRO: scene_intro(pr); break;
    case SC_PLAY: scene_play(pr, wh, dt); break;
    case SC_PAUSE: scene_pause(pr); break;
    case SC_WIN: case SC_LOSE: scene_end(pr, dt); break;
    case SC_HELP: scene_help(pr); break;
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
#define DTILE 16
#define TCX (TP_W / DTILE)
#define TCY (TP_H / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
void tp_force_full(void) { tilesValid = 0; }
void tp_set_lowfx(int on) { SV.lowfx = (u8)on; }
int tp_dirty_rects(TpRect *out, int max) {
  int n = 0, full = !tilesValid;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * TP_W + tx * DTILE;
      for (int r = 0; r < DTILE; r++, p += TP_W) for (int q = 0; q < 16; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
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
  if (full == 2 || (full && max > 0)) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = TP_W; out[0].h = TP_H; return 1; }
  return n;
}
const uint32_t *tp_palette(void) { return PAL; }
const uint16_t *tp_palette565(void) { return PAL565; }
uint8_t *tp_save_data(void) { return (uint8_t *)&SV; }
uint32_t tp_save_size(void) { return sizeof SV; }
int tp_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int tp_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.unlocked >= NLEV) SV.unlocked = NLEV - 1; if (SV.level >= NLEV) SV.level = 0; if (SV.rank < 1) SV.rank = 1;
  for (int i = 0; i < NLEV; i++) if (SV.stars[i] > 3) SV.stars[i] = 3;
  if (!(SV.aim >= 10 && SV.aim <= 170)) SV.aim = 90; if (!(SV.meter >= 0 && SV.meter <= 1.5f)) SV.meter = 0;
  if (SV.mode > MODE_ENDLESS) SV.mode = MODE_NONE; if (SV.drop > DEADROW) SV.mode = MODE_NONE;
  for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) { u8 v = SV.grid[r][c]; if (c >= ncols(r) || !BASE(v) || (v & 0xE0)) SV.grid[r][c] = 0; else if (BASE(v) == STONE) SV.grid[r][c] = STONE; }
  if (SV.cur > PRISM || SV.cur == STONE) SV.cur = 0; if (SV.nxt > PRISM || SV.nxt == STONE) SV.nxt = 0; if (SV.nxt2 > PRISM || SV.nxt2 == STONE) SV.nxt2 = 0;
  if (SV.mode != MODE_NONE && !count_cells(SV.grid)) SV.mode = MODE_NONE;
  if (SV.mode != MODE_NONE) fix_queue();
  scene = SC_TITLE; sel = 0; clear_fx(); return 1;
}

/* ================= desktop test hooks ================= */
#ifdef TP_TEST
int tpt_scene(void) { return scene; }
int tpt_flying(void) { return flying || endT >= 0 || yoff < 0; }
int tpt_endkind(void) { return endKind; }
int tpt_shots(void) { return SV.shots; }
int tpt_par(void) { return SV.par; }
u32 tpt_score(void) { return SV.score; }
int tpt_cells(void) { return count_cells(SV.grid); }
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
static int adj_same(Grid g, int r, int c, int col) { int nb[6][2], k = nbrs(r, c, nb), n = 0; for (int i = 0; i < k; i++) if (BASE(g[nb[i][0]][nb[i][1]]) == col) n++; return n; }
static float bot_value(int kind, float ang, Trace *t) {
  static Grid tmp; trace(SV.grid, ang, t); if (!t->ok) return -1e9f;
  memcpy(tmp, SV.grid, sizeof tmp); Res R; apply_shot(tmp, t->lr, t->lc, kind, t->hr, t->hc, &R);
  float v;
  if (R.success) v = R.popped * 10.f + R.dropped * 30.f + R.babies * 400.f + 20;
  else v = adj_same(tmp, t->lr, t->lc, kind) * 6.f - (SV.drop + t->lr) * 2.f;
  if (lowRow_g(tmp) >= DEADROW) v -= 5000;
  return v;
}
int tpt_bot(void) {
  if (scene != SC_PLAY || flying || endT >= 0 || yoff < 0) return 0;
  float best = -1e9f, ba = 90; int bswap = 0; Trace t;
  for (int s = 0; s < 2; s++) { int kind = s ? SV.nxt : SV.cur; if (s && kind == SV.cur) continue;
    for (float a = 10; a <= 170; a += 1) { float v = bot_value(kind, a, &t) + rnd() * 0.5f; if (v > best) { best = v; ba = a; bswap = s; } } }
  if (bswap) { u8 x = SV.cur; SV.cur = SV.nxt; SV.nxt = x; }
  SV.aim = clampf(ba + (rnd() * 2 - 1) * botNoise, 10, 170); guideValid = 0;
  fire(); return 1;
}
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  pops__p = (void *)(memory + at); at += (sizeof *pops__p + 15) & ~15u;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  fx__p = (void *)(memory + at); at += (sizeof *fx__p + 15) & ~15u;
  SPR__p = (void *)(memory + at); at += (sizeof *SPR__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  *(void **)&scr = (void *)fb;
  return at;
}
