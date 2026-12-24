/* Lanternloop engine. See ll.h. Plain C99, single file, no libc, no heap. */
#include "ll.h"
#ifdef LL_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
#if defined(LL_FREESTANDING)
void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#endif
typedef uint8_t u8; typedef int8_t i8; typedef int16_t i16; typedef uint16_t u16; typedef int32_t i32; typedef uint32_t u32;

/* ================= palette ================= */
static const u32 PAL[32] = {
  0x07060f, 0x0c1030, 0x16194a, 0x2a2466, 0x4a3580, 0x0f1a2a, 0x1b2a3c, 0x5a1f3a,
  0x8f2f4f, 0x4a2e1c, 0x7a4c2c, 0xb07a48, 0x0f3320, 0x1f5a32, 0x5c5f6e, 0x9a9cad,
  0xd8d8e4, 0xf3a0b8, 0xa8243a, 0xe8454f, 0xf08a2a, 0xffd23f, 0xfff3a8, 0x5fd36a,
  0x3fc7c0, 0x5a86ff, 0xaec6ff, 0xb067e8, 0xe2b6ff, 0xf7f4ff, 0x7c7f94, 0x161433 };
enum { INK, SKY0, SKY1, SKY2, SKY3, HILL, HILL2, TENT0, TENT1, WOOD0, WOOD1, WOOD2, GRASS0, GRASS1, FUR0, FUR1,
  FUR2, PINK, RED0, RED1, ORA, YEL1, YEL2, GRN, TEAL, BLU, BLU2, PUR, PUR2, WHITE, GREY, PANEL, CLEAR = 255 };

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
static float hyp(float x, float y) { return sqrt_(x * x + y * y); }
static u32 rs = 1;
static float rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs >> 8) * (1.f / 16777216.f); }
static u32 ihash(u32 h) { h = (h ^ (h >> 16)) * 0x45d9f3bu; h = (h ^ (h >> 16)) * 0x45d9f3bu; return h ^ (h >> 16); }
/* ================= strings ================= */
static char *scat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; return d; }
static void sputi(char *d, i32 v, int commas) {
  char t[16]; int n = 0, neg = v < 0; u32 u = neg ? (u32)(-v) : (u32)v;
  do { if (commas && n && (n % 4 == 3)) t[n++] = ','; t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
  while (*d) d++; if (neg) *d++ = '-'; while (n) *d++ = t[--n]; *d = 0;
}
static void sputu(char *d, u32 u) { char t[16]; int n = 0; do { if (n && (n % 4 == 3)) t[n++] = ','; t[n++] = (char)('0' + u % 10); u /= 10; } while (u); while (*d) d++; while (n) *d++ = t[--n]; *d = 0; }
/* ================= drawing ================= */
static u8 (*fb__p)[LL_W * LL_H];
#define fb (*fb__p)

static u16 PAL565[32];
typedef struct { u8 *px; int w, h; } Surf;
static Surf scr = { 0, LL_W, LL_H };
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
    if (x > -CW * sc && x < LL_W) { const u8 *g = MED[glyph(*s)];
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
static const char *STARBM = "0001000" "0011100" "1111111" "0111110" "0011100" "0110110" "0100010";
static void star7(int x, int y, int c) { for (int j = 0; j < 7; j++) for (int i = 0; i < 7; i++) if (STARBM[j * 7 + i] == '1') pset(x + i, y + j, c); }
static void star14(int x, int y, int c, int edge) {
  for (int j = 0; j < 7; j++) for (int i = 0; i < 7; i++) if (STARBM[j * 7 + i] == '1') rectf(x + i * 2, y + j * 2, 2, 2, c);
  if (edge >= 0) for (int j = 0; j < 7; j++) for (int i = 0; i < 7; i++) if (STARBM[j * 7 + i] == '1') {
    if (j == 0 || STARBM[(j - 1) * 7 + i] != '1') hline(x + i * 2, x + i * 2 + 1, y + j * 2 - 1, edge);
    if (j == 6 || STARBM[(j + 1) * 7 + i] != '1') hline(x + i * 2, x + i * 2 + 1, y + j * 2 + 2, edge); }
}

/* ================= sound queue ================= */
static int sndq[16], sndh = 0, sndt = 0, muted = 0;
static void snd(int s) { int n = (sndt + 1) & 15; if (n == sndh) return; sndq[sndt] = s; sndt = n; }
int ll_next_sound(void) { if (sndh == sndt) return 0; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return muted ? 0 : s; }

/* ================= partial screen updates ================= */
/* The whole frame is drawn every tick, but backgrounds never move, so most 16x16 tiles come out the
 * same as last time. Each tile is hashed and only changed tiles are reported, merged into rectangles. */
#define DTILE 16
#define TCX (LL_W / DTILE)
#define TCY (LL_H / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
void ll_force_full(void) { tilesValid = 0; }
int ll_dirty_rects(LlRect *out, int max) {
  int n = 0, full = !tilesValid;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * LL_W + tx * DTILE;
      for (int r = 0; r < DTILE; r++, p += LL_W) for (int q = 0; q < 16; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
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
  if (full == 2 || (full && max > 0)) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = LL_W; out[0].h = LL_H; return 1; }
  return n;
}
const uint8_t *ll_framebuffer(void) { return fb; }
const uint32_t *ll_palette(void) { return PAL; }
const uint16_t *ll_palette565(void) { return PAL565; }
static void make565(void) { for (int i = 0; i < 32; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); } }

/* ================= the fair ================= */
#define TOPY 16
#define GROUND 208
#define OX 48.f          /* where Pim lets go of the ball */
#define OY 164.f
#define V0 400.f
#define GRAV 420.f
#define BRAD 3.f
#define STEP (1.f / 240)
#define NNIGHT 12
#define NFAIR 3
#define NPN 4
enum { K_CUP, K_LOOP, K_MOON };
enum { M_STILL, M_HORZ, M_VERT, M_CIRC, M_EIGHT };
typedef struct { u8 kind, r, move, per; i16 cx, cy, ax, ay; u8 ph; } HoopDef;   /* per: tenths of a second, ph: eighths of a turn */
typedef struct { const char *name; i8 wind; u8 n; u16 goal; HoopDef h[4]; } NightDef;
static const char *FAIR_NAME[NFAIR] = { "Meadow Fair", "Harbour Fair", "Moon Fair" };
static const NightDef NIGHTS[NNIGHT] = {
  { "First Lanterns", 0, 2, 8,  { { K_CUP, 13, M_STILL, 10, 232, 166, 0, 0, 0 }, { K_CUP, 13, M_STILL, 10, 286, 140, 0, 0, 0 } } },
  { "Gentle Sway",    0, 2, 9, { { K_CUP, 13, M_HORZ, 40, 180, 130, 30, 0, 0 }, { K_CUP, 11, M_VERT, 50, 262, 92, 0, 25, 2 } } },
  { "Lantern Row",    0, 3, 13, { { K_CUP, 13, M_STILL, 10, 150, 156, 0, 0, 0 }, { K_CUP, 13, M_HORZ, 36, 212, 112, 40, 0, 0 }, { K_CUP, 11, M_VERT, 44, 272, 72, 0, 30, 3 } } },
  { "Moon Rise",      0, 3, 10, { { K_CUP, 13, M_CIRC, 50, 232, 116, 26, 26, 0 }, { K_MOON, 6, M_HORZ, 30, 282, 60, 20, 0, 2 }, { K_CUP, 13, M_HORZ, 30, 214, 172, 22, 0, 4 } } },
  { "Sea Breeze",     1, 2, 18, { { K_CUP, 13, M_HORZ, 40, 200, 132, 40, 0, 0 }, { K_LOOP, 10, M_VERT, 40, 272, 92, 0, 30, 2 } } },
  { "Gull Wind",     -2, 3, 16, { { K_CUP, 12, M_HORZ, 34, 230, 122, 50, 0, 0 }, { K_CUP, 11, M_VERT, 30, 168, 82, 0, 30, 3 }, { K_LOOP, 10, M_STILL, 10, 286, 142, 0, 0, 0 } } },
  { "Lighthouse",     2, 3, 26, { { K_LOOP, 8, M_CIRC, 30, 205, 84, 30, 25, 0 }, { K_CUP, 12, M_HORZ, 26, 262, 152, 30, 0, 2 }, { K_MOON, 6, M_VERT, 36, 150, 64, 0, 30, 5 } } },
  { "Storm Lamps",   -3, 3, 15, { { K_CUP, 11, M_EIGHT, 60, 212, 112, 50, 25, 0 }, { K_LOOP, 9, M_VERT, 30, 282, 74, 0, 40, 2 }, { K_MOON, 6, M_HORZ, 24, 160, 152, 30, 0, 6 } } },
  { "Silver Swings",  0, 3, 26, { { K_CUP, 11, M_HORZ, 30, 222, 102, 70, 0, 0 }, { K_LOOP, 8, M_VERT, 24, 172, 142, 0, 30, 2 }, { K_MOON, 6, M_CIRC, 26, 284, 62, 20, 20, 4 } } },
  { "Comet Lane",     1, 3, 17, { { K_CUP, 11, M_HORZ, 30, 252, 86, 40, 0, 0 }, { K_CUP, 12, M_CIRC, 36, 212, 158, 22, 18, 3 }, { K_LOOP, 9, M_VERT, 30, 290, 132, 0, 36, 5 } } },
  { "Star Wheel",     0, 3, 27, { { K_CUP, 11, M_CIRC, 50, 232, 112, 50, 50, 0 }, { K_LOOP, 8, M_CIRC, 50, 232, 112, 50, 50, 4 }, { K_MOON, 6, M_EIGHT, 40, 150, 72, 30, 15, 2 } } },
  { "Midnight Bell", -2, 4, 18, { { K_CUP, 10, M_EIGHT, 44, 202, 92, 60, 30, 0 }, { K_LOOP, 7, M_VERT, 22, 282, 150, 0, 40, 2 }, { K_MOON, 6, M_HORZ, 18, 290, 52, 20, 0, 4 }, { K_CUP, 11, M_HORZ, 26, 150, 162, 30, 0, 6 } } },
};

/* ================= save ================= */
#define MAGIC 0x504f4f4cu  /* "LOOP" */
#define VER 1
enum { MODE_NONE, MODE_NIGHT, MODE_ENDLESS };
typedef struct {
  u32 magic; u16 ver; u8 mute, tips;
  u8 unlocked, fine, pad0, pad1;               /* unlocked: highest night you can play (0..11) */
  u8 stars[NNIGHT];
  u16 best[NNIGHT];
  u16 endlessBest, pad2;
  u32 thrown, hoops, swishes, playT;
  /* the night in progress, so you can switch off and carry on */
  u8 mode, night, ball, balls;                 /* ball: how many thrown */
  u8 streak, misses, bestStreak, nEnd;
  u16 score, pad3;
  float aim, t;                                /* aim in degrees above level, the hoops' clock */
  /* endless: the current hoops */
  HoopDef eh[2]; u32 rng;
} Save;
static Save SV;
static int dirty = 0;
static int total_stars(void) { int n = 0; for (int i = 0; i < NNIGHT; i++) n += SV.stars[i]; return n; }
enum { PK_ARC, PK_SPARE, PK_SWISH, PK_GOLD, NPK };
static const u8 PERK_STARS[NPK] = { 4, 10, 18, 27 };
static const char *PERK_NAME[NPK] = { "Bright arc", "Spare firefly", "Lucky swish", "Golden firefly" };
static const char *PERK_DESC[NPK] = { "Aim dots reach twice as far.", "11 balls a night, not 10.", "Swish bonus becomes +2.", "Gold ball. The Long Night allows 4 misses." };
static int has(int p) { return total_stars() >= PERK_STARS[p]; }
static u32 grng(void) { u32 x = SV.rng ? SV.rng : 1; x ^= x << 13; x ^= x >> 17; x ^= x << 5; SV.rng = x; return x; }
static int grand(int n) { return n > 0 ? (int)((grng() >> 8) % (u32)n) : 0; }

/* ================= hoops ================= */
typedef struct { HoopDef d; u8 gone; float flash; } Hoop;
static Hoop hoops[4]; static int nh = 0; static int wind = 0;
static void hoop_pos(const HoopDef *d, float t, float *x, float *y) {
  float w = TAU / (d->per * 0.1f), a = w * t + d->ph * (TAU / 8);
  switch (d->move) {
    case M_HORZ: *x = d->cx + sin_(a) * d->ax; *y = d->cy; return;
    case M_VERT: *x = d->cx; *y = d->cy + sin_(a) * d->ay; return;
    case M_CIRC: *x = d->cx + cos_(a) * d->ax; *y = d->cy + sin_(a) * d->ay; return;
    case M_EIGHT: *x = d->cx + sin_(a) * d->ax; *y = d->cy + sin_(a * 2) * d->ay; return;
  }
  *x = d->cx; *y = d->cy;
}
static int hoop_points(const HoopDef *d) { return d->kind == K_LOOP ? 2 : d->kind == K_MOON ? 3 : d->r >= 13 ? 2 : 3; }
static void load_night(int n) {
  const NightDef *N = &NIGHTS[n]; nh = N->n; wind = N->wind;
  for (int i = 0; i < nh; i++) { hoops[i].d = N->h[i]; hoops[i].gone = 0; hoops[i].flash = 0; }
}
/* the Long Night: new hoops appear at random, a little quicker each time */
static void endless_hoop(HoopDef *d) {
  int lvl = SV.score / 6; if (lvl > 8) lvl = 8;
  int k = grand(10); d->kind = (u8)(k < 5 ? K_CUP : k < 8 ? K_LOOP : K_MOON);
  d->r = (u8)(d->kind == K_MOON ? 6 : d->kind == K_CUP ? 13 - grand(2 + lvl / 2) : 10 - grand(2 + lvl / 3)); if (d->r < 8) d->r = 8;
  d->cx = (i16)(185 + grand(110)); d->cy = (i16)(d->kind == K_CUP ? 100 + grand(80) : 60 + grand(100));
  d->move = (u8)(lvl == 0 ? grand(3) : 1 + grand(lvl < 3 ? 2 : 4)); d->per = (u8)(48 - lvl * 3 - grand(8)); if (d->per < 16) d->per = 16;
  d->ax = (i16)(d->move == M_VERT ? 0 : 15 + grand(20 + lvl * 4)); d->ay = (i16)(d->move == M_HORZ ? 0 : 12 + grand(18 + lvl * 2)); d->ph = (u8)grand(8);
  if (d->cx + d->ax > 304) d->cx = (i16)(304 - d->ax); if (d->cy - d->ay < 34) d->cy = (i16)(34 + d->ay); if (d->cy + d->ay > 190) d->cy = (i16)(190 - d->ay);
}
static void load_endless(void) { nh = SV.nEnd; wind = 0; for (int i = 0; i < nh; i++) { hoops[i].d = SV.eh[i]; hoops[i].gone = 0; hoops[i].flash = 0; } }

/* ================= ball flight ================= */
enum { EV_RIM = 1, EV_SCORE = 2, EV_MOON = 4, EV_LAND = 8, EV_OUT = 16 };
typedef struct { float x, y, vx, vy, t; u8 rim, scored, live, pad; } Fly;
static int lastHit = -1;
static void fly_start(Fly *f, float aimDeg, float t) {
  float a = aimDeg * D2R; f->x = OX; f->y = OY; f->vx = cos_(a) * V0; f->vy = -sin_(a) * V0; f->t = t; f->rim = 0; f->scored = 0; f->live = 1;
}
static int fly_step(Fly *f, Hoop *H, int n, int w) {
  int ev = 0; float ox = f->x, oy = f->y, ot = f->t;
  f->vy += GRAV * STEP; f->vx += w * 28.f * STEP; f->x += f->vx * STEP; f->y += f->vy * STEP; f->t += STEP;
  for (int i = 0; i < n; i++) {
    if (H[i].gone || (f->scored & (1 << i))) continue;
    const HoopDef *d = &H[i].d; float hx0, hy0, hx, hy; hoop_pos(d, ot, &hx0, &hy0); hoop_pos(d, f->t, &hx, &hy);
    if (d->kind == K_MOON) {
      float dx = f->x - hx, dy = f->y - hy; if (dx * dx + dy * dy < (d->r + BRAD) * (d->r + BRAD)) { f->scored |= (u8)(1 << i); ev |= EV_MOON; lastHit = i; }
      continue;
    }
    /* rims: two small posts at the ends of the hoop */
    for (int s = -1; s <= 1; s += 2) {
      float rx = d->kind == K_CUP ? hx + s * d->r : hx, ry = d->kind == K_CUP ? hy : hy + s * d->r, dx = f->x - rx, dy = f->y - ry, d2 = dx * dx + dy * dy, rr = BRAD + 1.5f;
      if (d2 < rr * rr) { float dd = sqrt_(d2); if (dd < 0.01f) { dx = 0; dy = -1; dd = 1; } float nx = dx / dd, ny = dy / dd; f->x = rx + nx * rr; f->y = ry + ny * rr;
        float vn = f->vx * nx + f->vy * ny; if (vn < 0) { f->vx -= 1.55f * vn * nx; f->vy -= 1.55f * vn * ny; f->rim = 1; ev |= EV_RIM; } }
    }
    /* through the hoop: crossing its plane, between the posts, in the right direction */
    if (d->kind == K_CUP) {
      float ry0 = oy - hy0, ry1 = f->y - hy;
      if (ry0 < 0 && ry1 >= 0 && f->vy > 0) { float u = ry0 / (ry0 - ry1), cx = ox + (f->x - ox) * u, chx = hx0 + (hx - hx0) * u; if (fabs_(cx - chx) < d->r - 1.5f) { f->scored |= (u8)(1 << i); ev |= EV_SCORE; lastHit = i; } }
    } else {
      float rx0 = ox - hx0, rx1 = f->x - hx;
      if (rx0 < 0 && rx1 >= 0 && f->vx > 0) { float u = rx0 / (rx0 - rx1), cy = oy + (f->y - oy) * u, chy = hy0 + (hy - hy0) * u; if (fabs_(cy - chy) < d->r - 1.5f) { f->scored |= (u8)(1 << i); ev |= EV_SCORE; lastHit = i; } }
    }
  }
  if (f->y > GROUND - 2) { f->live = 0; ev |= EV_LAND; }
  else if (f->x > LL_W + 12 || f->x < -12 || f->y > LL_H) { f->live = 0; ev |= EV_OUT; }
  return ev;
}

/* ================= effects ================= */
enum { FX_SPARK = 1, FX_PUFF, FX_RING };
typedef struct { float x, y, vx, vy, t, life; u8 kind, c, on, pad; } Fx;
#define NFX 48
static Fx (*fx__p)[NFX];
#define fx (*fx__p)

static void fx_new(int kind, float x, float y, float vx, float vy, float life, int c) {
  for (int i = 0; i < NFX; i++) if (!fx[i].on) { Fx *f = &fx[i]; f->on = 1; f->kind = (u8)kind; f->x = x; f->y = y; f->vx = vx; f->vy = vy; f->t = 0; f->life = life; f->c = (u8)c; return; }
}
static void clear_fx(void) { for (int i = 0; i < NFX; i++) fx[i].on = 0; }
static void burst(int kind, float x, float y, int n, float sp, int c) { for (int i = 0; i < n; i++) { float a = rnd() * TAU, s = sp * (0.4f + rnd() * 0.6f); fx_new(kind, x, y, cos_(a) * s, sin_(a) * s, 0.35f + rnd() * 0.3f, c); } }
static void update_fx(float dt) { for (int i = 0; i < NFX; i++) if (fx[i].on) { Fx *f = &fx[i]; f->t += dt; if (f->t >= f->life) { f->on = 0; continue; } f->x += f->vx * dt; f->y += f->vy * dt; f->vy += 60 * dt; f->vx *= 0.95f; } }
static void draw_fx(void) { for (int i = 0; i < NFX; i++) if (fx[i].on) { Fx *f = &fx[i]; if (f->kind == FX_RING) { int r = 2 + (int)(f->t / f->life * 10); ello((int)f->x, (int)f->y, r, r, f->c); } else { pset((int)f->x, (int)f->y, f->c); if (f->kind == FX_PUFF) pset((int)f->x + 1, (int)f->y, f->c); } } }
typedef struct { float x, y, t; char s[20]; u8 c, on; } Pop;
static Pop pops[3];
static void popup(float x, float y, const char *s, int c) {
  int k = 0; float tmax = -1; for (int i = 0; i < 3; i++) { if (!pops[i].on) { k = i; break; } if (pops[i].t > tmax) { tmax = pops[i].t; k = i; } }
  int w = tw(s, 1) / 2 + 2; if (x < w + 2) x = (float)(w + 2); if (x > LL_W - w - 2) x = (float)(LL_W - w - 2); if (y < TOPY + 6) y = TOPY + 6;
  for (int i = 0; i < 3; i++) if (i != k && pops[i].on && fabs_(pops[i].y - y) < 11 && fabs_(pops[i].x - x) < 70) y = pops[i].y - 12;
  Pop *p = &pops[k]; p->on = 1; p->x = x; p->y = y; p->t = 0; p->c = (u8)c; p->s[0] = 0; scat(p->s, s);
}

/* ================= the still background ================= */
static int skyFair = -1;
static void draw_sky(int fair) {
  static const u8 BANDS[3][4] = { { SKY0, SKY1, SKY2, SKY3 }, { SKY0, SKY1, SKY3, TENT1 }, { INK, SKY0, SKY1, SKY2 } };
  const u8 *B = BANDS[fair < 0 ? 0 : fair];
  for (int y = TOPY; y < GROUND; y++) { float u = (float)(y - TOPY) / (GROUND - TOPY) * 3; int b = (int)u; if (b > 2) b = 2; int lvl = (int)((u - b) * 16); ditherh(0, LL_W - 1, y, B[b], B[b + 1], lvl); }
  for (int i = 0; i < 70; i++) { u32 h = ihash((u32)(i * 7919 + 17)); int x = (int)(h % 320), y = TOPY + 4 + (int)((h >> 9) % 120); pset(x, y, (h >> 20) & 3 ? BLU2 : WHITE); if (((h >> 24) & 7) == 0) { pset(x - 1, y, SKY3); pset(x + 1, y, SKY3); pset(x, y - 1, SKY3); pset(x, y + 1, SKY3); } }
  /* moon */
  int mx = fair == 2 ? 70 : 84, my = fair == 2 ? 58 : 48, mr = fair == 2 ? 20 : 12;
  circf(mx, my, mr + 2, SKY2); circf(mx, my, mr, YEL2); circf(mx - mr / 3, my + mr / 4, mr / 4, YEL1); circf(mx + mr / 3, my - mr / 3, mr / 5, YEL1);
  /* string of lamps */
  for (int x = 0; x < LL_W; x++) { int y = TOPY + 6 + (int)(sin_(x * 0.0393f) * 4 + 4); pset(x, y, INK); if (x % 20 == 10) { pset(x, y + 1, (x / 20) % 3 == 0 ? RED1 : (x / 20) % 3 == 1 ? YEL1 : TEAL); pset(x, y + 2, (x / 20) % 3 == 0 ? RED1 : (x / 20) % 3 == 1 ? YEL1 : TEAL); } }
  /* hills, a big wheel and tents */
  for (int x = 0; x < LL_W; x++) { int hgt = 26 + (int)(sin_(x * 0.021f + fair) * 8 + sin_(x * 0.057f) * 4); for (int y = GROUND - hgt; y < GROUND; y++) pset(x, y, y < GROUND - hgt + 2 ? HILL2 : HILL); }
  { int cx = fair == 1 ? 96 : 120, cy = 140, R = 34; ello(cx, cy, R, R, HILL2); ello(cx, cy, R - 1, R - 1, HILL2);
    for (int k = 0; k < 8; k++) { float a = k * TAU / 8; line(cx, cy, cx + (int)(cos_(a) * R), cy + (int)(sin_(a) * R), HILL2); rectf(cx + (int)(cos_(a) * R) - 2, cy + (int)(sin_(a) * R), 5, 4, (k & 1) ? TENT1 : HILL2); }
    line(cx, cy, cx - 16, GROUND - 6, HILL2); line(cx, cy, cx + 16, GROUND - 6, HILL2); }
  for (int k = 0; k < 3; k++) { int tx = 170 + k * 52, tb = GROUND - 2, th = 22 + (k & 1) * 6, tw2 = 20;
    trif(tx, tb - th, tx - tw2, tb, tx + tw2, tb, k == 1 ? TENT1 : TENT0); for (int s = -tw2 + 4; s < tw2; s += 8) line(tx, tb - th, tx + s, tb, k == 1 ? TENT0 : TENT1);
    rectf(tx - 3, tb - 8, 6, 8, YEL1); pset(tx, tb - th - 1, YEL2); pset(tx, tb - th - 2, RED1); }
  /* grass and Pim's crate */
  for (int y = GROUND; y < LL_H; y++) for (int x = 0; x < LL_W; x++) { u32 h = ihash((u32)(x * 31 + y * 977)); pset(x, y, y == GROUND ? GRASS1 : ((h & 7) == 0 ? GRASS1 : GRASS0)); }
  for (int x = 0; x < LL_W; x += 3) { u32 h = ihash((u32)x); pset(x, GROUND - 1, GRASS1); if (h & 1) pset(x + 1, GROUND - 2, GRASS1); }
  rectf(14, 192, 34, 18, WOOD1); recto(14, 192, 34, 18, WOOD0); line(14, 192, 47, 209, WOOD0); hline(15, 46, 193, WOOD2);
}
/* Pim the possum */
static const char *PIM[16] = {
  "....kk....kk....", "...kPk....kPk...", "...kFFkkkkFFk...", "..kFFFFFFFFFFk..", "..kFwkFFFFwkFk..", "..kFFFFFFFFFFk..",
  "...kFFFppFFFk...", "....kWWWWWWk....", "...kFWWWWWWFk...", "..kFFWWWWWWFFk..", "..kFFFWWWWFFFk..", "..kFFFFFFFFFFk..",
  "...kFFFFFFFFk.kk", "....kkFkkFkk.kFk", ".....kk..kk..kFk", "............kk.." };
static void draw_pim(int x, int y, int sc, int arm, int blink) {
  for (int j = 0; j < 16; j++) for (int i = 0; i < 16; i++) { char ch = PIM[j][i]; int c;
    switch (ch) { case 'k': c = INK; break; case 'F': c = FUR1; break; case 'W': c = FUR2; break; case 'P': case 'p': c = PINK; break; case 'w': c = blink ? FUR1 : WHITE; break; default: continue; }
    if (sc == 1) pset(x + i, y + j, c); else rectf(x + i * sc, y + j * sc, sc, sc, c); }
  if (arm) { int ax = x + 13 * sc, ay = y + 9 * sc; line(ax, ay, ax + 3 * sc, ay - 4 * sc, FUR0); pset(ax + 3 * sc, ay - 4 * sc, FUR2); }
}

/* ================= hoop art ================= */
static const u8 HOOPC[3][3] = { { ORA, YEL1, YEL2 }, { TEAL, BLU, BLU2 }, { PUR, PUR2, WHITE } };
static void draw_hoop_back(const Hoop *H, float t) {
  const HoopDef *d = &H->d; float fx_, fy_; hoop_pos(d, t, &fx_, &fy_); int x = (int)(fx_ + 0.5f), y = (int)(fy_ + 0.5f);
  if (H->gone || d->kind == K_MOON) return;
  const u8 *c = HOOPC[d->kind == K_LOOP ? 1 : (d->r >= 13 ? 0 : 2)];
  if (d->kind == K_CUP) { for (int i = -d->r; i <= d->r; i++) { float u = (float)i / d->r; int yy = (int)(-4 * sqrt_(1 - u * u) - 0.5f); pset(x + i, y + yy, c[0]); pset(x + i, y + yy + 1, SKY0); } }
  else { for (int j = -d->r; j <= d->r; j++) { float u = (float)j / d->r; int xx = (int)(-4 * sqrt_(1 - u * u) - 0.5f); pset(x + xx, y + j, c[0]); } }
}
static void draw_hoop_front(const Hoop *H, float t) {
  const HoopDef *d = &H->d; float fx_, fy_; hoop_pos(d, t, &fx_, &fy_); int x = (int)(fx_ + 0.5f), y = (int)(fy_ + 0.5f);
  if (H->gone) return;
  int fl = H->flash > 0;
  if (d->kind == K_MOON) {
    circf(x, y, d->r + 1, ORA); circf(x, y, d->r, fl ? WHITE : YEL1); circf(x - 1, y - 1, d->r - 2, YEL2); pset(x - 2, y - 1, INK); pset(x + 2, y - 1, INK); hline(x - 1, x + 1, y + 2, ORA);
    hline(x - 2, x + 2, y - d->r - 1, RED1); hline(x - 2, x + 2, y + d->r + 1, RED1); pset(x, y + d->r + 2, YEL1); pset(x, y + d->r + 3, YEL1); return;
  }
  const u8 *c = HOOPC[d->kind == K_LOOP ? 1 : (d->r >= 13 ? 0 : 2)];
  if (d->kind == K_CUP) {
    for (int i = -d->r; i <= d->r; i++) { float u = (float)i / d->r; int yy = (int)(4 * sqrt_(1 - u * u) + 0.5f); pset(x + i, y + yy, fl ? WHITE : c[1]); pset(x + i, y + yy - 1, c[2]); pset(x + i, y + yy + 1, c[0]); }
    for (int i = -d->r + 3; i <= d->r - 3; i += 3) { pset(x + i, y + 6, c[0]); pset(x + i + 1, y + 7, c[0]); }
    rectf(x - d->r - 1, y - 1, 2, 3, WHITE); rectf(x + d->r, y - 1, 2, 3, WHITE); pset(x, y + 8, RED1); pset(x, y + 9, RED1); pset(x, y + 10, YEL1);
  } else {
    for (int j = -d->r; j <= d->r; j++) { float u = (float)j / d->r; int xx = (int)(4 * sqrt_(1 - u * u) + 0.5f); pset(x + xx, y + j, fl ? WHITE : c[1]); pset(x + xx - 1, y + j, c[2]); pset(x + xx + 1, y + j, c[0]); }
    rectf(x - 1, y - d->r - 1, 3, 2, WHITE); rectf(x - 1, y + d->r, 3, 2, WHITE); pset(x + 5, y, c[0]); pset(x + 6, y, c[0]);
  }
}
static void draw_ball(int x, int y) {
  int gold = has(PK_GOLD); circf(x, y, 3, gold ? ORA : YEL1); circf(x - 1, y - 1, 1, gold ? YEL1 : YEL2); pset(x - 1, y - 1, WHITE);
}

/* ================= game state ================= */
enum { SC_TITLE, SC_MAP, SC_CARD, SC_PLAY, SC_PAUSE, SC_END, SC_HELP, SC_PERKS };
enum { ST_AIM, ST_FLY, ST_WAIT };
static int scene = SC_TITLE, sel = 0, st = ST_AIM, menuAcc = 0, nav = 0, helpPage = 0, helpFrom = SC_TITLE;
static float T = 0, stT = 0, endT = 0;
static Fly ball; static float trail[6][2]; static int ntrail = 0, throwHits = 0, endStars = 0, endBest = 0, endUnlock = 0, endPerk = -1, endPass = 0;
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static int balls_for_night(void) { return has(PK_SPARE) ? 11 : 10; }
static int star_score(int n, int k) { int g = NIGHTS[n].goal; return k == 1 ? g : k == 2 ? g + g * 2 / 5 : g + g * 4 / 5; }
static void begin_night(int n) {
  SV.mode = MODE_NIGHT; SV.night = (u8)n; SV.ball = 0; SV.balls = (u8)balls_for_night(); SV.score = 0; SV.streak = 0; SV.misses = 0; SV.bestStreak = 0; SV.t = 0;
  if (!(SV.aim >= 10 && SV.aim <= 80)) SV.aim = 45; load_night(n); st = ST_AIM; clear_fx(); for (int i = 0; i < 3; i++) pops[i].on = 0; ntrail = 0;
  scene = SC_CARD; dirty = 1;
}
static void begin_endless(void) {
  SV.mode = MODE_ENDLESS; SV.ball = 0; SV.score = 0; SV.streak = 0; SV.misses = 0; SV.bestStreak = 0; SV.t = 0; SV.rng = (u32)(T * 1000) * 2654435761u | 1u;
  if (!(SV.aim >= 10 && SV.aim <= 80)) SV.aim = 45; SV.nEnd = 2; endless_hoop(&SV.eh[0]); endless_hoop(&SV.eh[1]); load_endless(); st = ST_AIM; clear_fx(); ntrail = 0;
  scene = SC_CARD; dirty = 1;
}
static int fair_now(void) { return SV.mode == MODE_ENDLESS ? 2 : SV.night / 4; }
static int max_misses(void) { return has(PK_GOLD) ? 4 : 3; }
static void throw_ball(void) {
  fly_start(&ball, SV.aim, SV.t); st = ST_FLY; stT = 0; throwHits = 0; ntrail = 0; SV.thrown++; snd(LSND_THROW);
}
static void end_of_throw(void) {
  if (throwHits) { SV.streak++; if (SV.streak > SV.bestStreak) SV.bestStreak = SV.streak; }
  else { SV.streak = 0; SV.misses++; snd(LSND_MISS); }
  SV.ball++; for (int i = 0; i < nh; i++) hoops[i].gone = 0;
  st = ST_WAIT; stT = 0; dirty = 1;
  int over = SV.mode == MODE_ENDLESS ? SV.misses >= max_misses() : SV.ball >= SV.balls;
  if (over) {
    scene = SC_END; endT = 0; sel = 0; endPerk = -1; endUnlock = 0; endBest = 0; int before = total_stars();
    if (SV.mode == MODE_ENDLESS) { endBest = SV.score > SV.endlessBest; if (endBest) SV.endlessBest = SV.score; endPass = 1; endStars = 0; snd(LSND_WIN); }
    else { int n = SV.night; endStars = 0; for (int k = 1; k <= 3; k++) if (SV.score >= star_score(n, k)) endStars = k; endPass = endStars > 0;
      if (SV.score > SV.best[n]) { SV.best[n] = SV.score; endBest = 1; } if (endStars > SV.stars[n]) SV.stars[n] = (u8)endStars;
      if (endPass && n + 1 < NNIGHT && SV.unlocked < n + 1) { SV.unlocked = (u8)(n + 1); endUnlock = 1; }
      snd(endPass ? LSND_WIN : LSND_LOSE); }
    int after = total_stars(); for (int p = 0; p < NPK; p++) if (before < PERK_STARS[p] && after >= PERK_STARS[p]) endPerk = p;
    SV.mode = MODE_NONE;
  } else if (SV.mode == MODE_NIGHT && SV.ball == SV.balls - 1) snd(LSND_LAST);
}
static void on_events(int ev) {
  if (ev & EV_RIM) snd(LSND_RIM);
  if (ev & (EV_SCORE | EV_MOON)) {
    int i = lastHit; Hoop *H = &hoops[i]; float hx, hy; hoop_pos(&H->d, ball.t, &hx, &hy);
    int base = hoop_points(&H->d), swish = (ev & EV_SCORE) && !ball.rim, hot = (SV.streak >= 2) + (SV.streak >= 5);
    int pts = base + hot + (swish ? (has(PK_SWISH) ? 2 : 1) : 0);
    SV.score = (u16)(SV.score + pts); SV.hoops++; if (swish) SV.swishes++; throwHits++;
    char b[20]; b[0] = 0; scat(b, "+"); sputi(b, pts, 0); if (swish) scat(b, " SWISH"); else if (hot) scat(b, " HOT");
    popup(hx, hy - 16, b, swish ? YEL2 : WHITE);
    H->flash = 0.3f; burst(FX_SPARK, hx, hy, 10, 70, H->d.kind == K_LOOP ? BLU2 : H->d.kind == K_MOON ? YEL2 : ORA);
    if (ev & EV_MOON) { H->gone = 1; fx_new(FX_RING, hx, hy, 0, 0, 0.4f, YEL2); snd(LSND_MOON); } else snd(swish ? LSND_SWISH : LSND_HOOP);
    if (throwHits == 1 && (SV.streak == 2 || SV.streak == 5)) snd(LSND_STREAK);
    if (SV.mode == MODE_ENDLESS) { int before = SV.score - pts; if (SV.misses > 0 && before / 12 != SV.score / 12) { SV.misses--; popup(OX + 40, OY - 50, "+1 LIFE", GRN); } endless_hoop(&SV.eh[i]); load_endless(); }
  }
}

/* ================= drawing the play screen ================= */
static void panel(int x, int y, int w, int h) { rectf(x + 3, y + 3, w, h, INK); rectf(x, y, w, h, PANEL); recto(x, y, w, h, YEL1); recto(x + 1, y + 1, w - 2, h - 2, WOOD1); }
static void hud(void) {
  rectf(0, 0, LL_W, TOPY, PANEL); hline(0, LL_W - 1, TOPY - 1, WOOD1); char b[32];
  if (SV.mode == MODE_ENDLESS) { text(4, 3, "LONG NIGHT", PUR2, 1); for (int i = 0; i < max_misses(); i++) circf(96 + i * 9, 7, 3, i < max_misses() - SV.misses ? YEL1 : GREY); }
  else { b[0] = 0; scat(b, "NIGHT "); sputi(b, SV.night + 1, 0); text(4, 3, b, YEL1, 1);
    for (int i = 0; i < SV.balls; i++) { int x = 76 + i * 8, left = SV.balls - SV.ball - (st == ST_FLY ? 1 : 0); if (i < left) { circf(x, 7, 2, YEL1); pset(x - 1, 6, YEL2); } else pset(x, 7, GREY); } }
  if (wind) { b[0] = 0; scat(b, "WIND"); text(168, 3, b, BLU2, 1); for (int i = 0; i < (wind < 0 ? -wind : wind); i++) text(202 + i * 6, 3, wind > 0 ? ">" : "<", BLU2, 1); }
  b[0] = 0; sputi(b, SV.score, 0); if (SV.mode != MODE_ENDLESS) { scat(b, "/"); sputi(b, NIGHTS[SV.night].goal, 0); } textr(316, 3, b, SV.mode != MODE_ENDLESS && SV.score >= NIGHTS[SV.night].goal ? GRN : WHITE, 1);
}
static void draw_arc(void) {
  Fly f; fly_start(&f, SV.aim, 0); int steps = has(PK_ARC) ? 140 : 70;
  for (int i = 0; i < steps; i++) { f.vy += GRAV * STEP; f.vx += wind * 28.f * STEP; f.x += f.vx * STEP; f.y += f.vy * STEP;
    if (i % 7 == 6) { int fade = i > steps * 2 / 3, x = (int)f.x, y = (int)f.y; pset(x, y, fade ? GREY : WHITE); pset(x + 1, y, fade ? GREY : YEL2); pset(x, y + 1, fade ? SKY2 : YEL1); pset(x + 1, y + 1, fade ? SKY2 : YEL1); } }
}
static void draw_play(int live) {
  if (skyFair != fair_now()) skyFair = fair_now();
  draw_sky(skyFair);
  for (int i = 0; i < nh; i++) draw_hoop_back(&hoops[i], st == ST_FLY ? ball.t : SV.t);
  if (live && st == ST_AIM) draw_arc();
  for (int i = 0; i < ntrail; i++) pset((int)trail[i][0], (int)trail[i][1], i < ntrail / 2 ? ORA : YEL1);
  if (st == ST_FLY) draw_ball((int)(ball.x + 0.5f), (int)(ball.y + 0.5f));
  for (int i = 0; i < nh; i++) draw_hoop_front(&hoops[i], st == ST_FLY ? ball.t : SV.t);
  draw_pim(12, 160, 2, st == ST_FLY && stT < 0.25f, ((int)(T * 10) % 41) == 0);
  if (st == ST_AIM || (st == ST_WAIT && stT > 0.2f)) draw_ball((int)OX, (int)OY);
  draw_fx();
  for (int i = 0; i < 3; i++) if (pops[i].on) textc((int)pops[i].x, (int)pops[i].y, pops[i].s, pops[i].c, 1, 1);
  hud();
}

/* ================= scenes ================= */
static void menu_list(int x, int y, const char *const *items, int n, int sl) {
  for (int i = 0; i < n; i++) { int yy = y + i * 16; if (i == sl) { draw_ball(x + 6, yy + 4); text(x + 16, yy, items[i], WHITE, 1); } else text(x + 16, yy, items[i], GREY, 1); }
}
static void scene_title(u32 pr) {
  draw_sky(0);
  textc(160, 34, "LANTERNLOOP", INK, 3, 0); textc(158, 32, "LANTERNLOOP", YEL1, 3, 0);
  textc(160, 62, "A NIGHT FAIR HOOP TOSS", WHITE, 1, 1);
  Hoop h; memset(&h, 0, sizeof h); h.d.kind = K_CUP; h.d.r = 10; h.d.cx = 250; h.d.cy = 150; h.d.per = 10; draw_hoop_back(&h, 0); draw_ball(250, 142 + (int)(sin_(T * 3) * 3)); draw_hoop_front(&h, 0);
  draw_pim(18, 144, 2, 1, ((int)(T * 10) % 41) == 0);
  const char *IT[5]; int n = 0, cont = SV.mode != MODE_NONE;
  if (cont) IT[n++] = "CONTINUE";
  IT[n++] = "PLAY"; IT[n++] = "LONG NIGHT"; IT[n++] = "CHARMS"; IT[n++] = "HOW TO PLAY";
  sel = (sel + nav + n * 8) % n;
  panel(98, 84, 132, n * 16 + 12); menu_list(104, 90, IT, n, sel);
  char b[32]; b[0] = 0; sputi(b, total_stars(), 0); scat(b, "/36 STARS"); star7(8, 228, YEL1); text(18, 228, b, WHITE, 1);
  if (SV.endlessBest) { b[0] = 0; scat(b, "LONG NIGHT BEST "); sputi(b, SV.endlessBest, 0); textr(314, 228, b, PUR2, 1); }
  if (pr & (LL_PLAY | LL_CENTER)) {
    int k = sel - cont; snd(LSND_MENU);
    if (sel == 0 && cont) { if (SV.mode == MODE_ENDLESS) load_endless(); else load_night(SV.night); st = ST_AIM; scene = SC_CARD; return; }
    if (k == 0) { scene = SC_MAP; sel = SV.unlocked; return; }
    if (k == 1) { if (SV.unlocked < 4) { snd(LSND_DENY); return; } begin_endless(); return; }
    if (k == 2) { scene = SC_PERKS; return; }
    if (k == 3) { scene = SC_HELP; helpPage = 0; return; }
  }
  if (pr & LL_RIGHT) { SV.mute ^= 1; muted = SV.mute; dirty = 1; snd(LSND_MENU); }
}
static void scene_map(u32 pr) {
  sel += nav; if (sel < 0) sel = 0; if (sel > NNIGHT - 1) sel = NNIGHT - 1;
  int fair = sel / 4; draw_sky(fair); panel(20, 26, 280, 196);
  textc(160, 34, FAIR_NAME[fair], YEL1, 2, 1);
  for (int i = 0; i < 4; i++) { int n = fair * 4 + i, y = 64 + i * 32, open = n <= SV.unlocked; char b[40];
    if (n == sel) rectf(28, y - 4, 264, 28, SKY1);
    b[0] = 0; sputi(b, n + 1, 0); scat(b, ". "); scat(b, open ? NIGHTS[n].name : "LOCKED"); text(36, y, b, open ? (n == sel ? WHITE : FUR2) : GREY, 1);
    if (open) { for (int k = 0; k < 3; k++) star7(228 + k * 10, y, k < SV.stars[n] ? YEL1 : GREY);
      b[0] = 0; scat(b, "GOAL "); sputi(b, NIGHTS[n].goal, 0); if (SV.best[n]) { scat(b, "  BEST "); sputi(b, SV.best[n], 0); } text(52, y + 12, b, GREY, 1);
      if (NIGHTS[n].wind) text(200, y + 12, "WINDY", BLU2, 1); } }
  textc(160, 198, "SPIN: NIGHTS   << BACK", GREY, 1, 0);
  if (pr & LL_LEFT) { scene = SC_TITLE; sel = 0; snd(LSND_MENU); return; }
  if (pr & (LL_PLAY | LL_CENTER)) { if (sel > SV.unlocked) { snd(LSND_DENY); return; } snd(LSND_MENU); begin_night(sel); }
}
static void draw_card(void) {
  char b[40]; panel(60, 50, 200, 136);
  if (SV.mode == MODE_ENDLESS) {
    textc(160, 60, "THE LONG NIGHT", PUR2, 2, 1);
    b[0] = 0; scat(b, "MISS "); sputi(b, max_misses(), 0); scat(b, " TIMES AND IT ENDS."); textc(160, 90, b, WHITE, 1, 0);
    textc(160, 104, "NEW HOOPS KEEP COMING, QUICKER", WHITE, 1, 0); textc(160, 116, "EVERY 12 POINTS WINS A MISS BACK.", WHITE, 1, 0);
    b[0] = 0; scat(b, "BEST "); sputi(b, SV.endlessBest, 0); textc(160, 136, b, GREY, 1, 0);
  } else {
    int n = SV.night; b[0] = 0; scat(b, "NIGHT "); sputi(b, n + 1, 0); textc(160, 58, b, GREY, 1, 0);
    textc(160, 72, NIGHTS[n].name, YEL1, 1, 1);
    b[0] = 0; scat(b, "GOAL "); sputi(b, NIGHTS[n].goal, 0); textc(160, 88, b, WHITE, 2, 1);
    b[0] = 0; sputi(b, SV.balls - SV.ball, 0); scat(b, " BALLS"); if (SV.ball) scat(b, " LEFT"); textc(160, 112, b, FUR2, 1, 0);
    const char *tip = n == 0 ? "DROP THE BALL DOWN THROUGH THE HOOPS" : n == 3 ? "HIT THE MOON LANTERN, IT POPS" : n == 4 ? "BLUE LOOPS: THROW STRAIGHT THROUGH" : n == 5 ? "THE WIND PUSHES THE BALL" : n == 1 ? "SMALL HOOPS ARE WORTH 3" : 0;
    if (tip) textwc(160, 128, tip, GRN, 24, 0); else { b[0] = 0; scat(b, "BEST "); sputi(b, SV.best[n], 0); textc(160, 128, b, GREY, 1, 0); }
  }
  textc(160, 166, "PRESS TO START", (int)(T * 2) & 1 ? WHITE : GREY, 1, 0);
}
static void scene_card(u32 pr, float dt) {
  SV.t += dt; draw_play(0); draw_card();
  if (pr & (LL_PLAY | LL_CENTER)) { scene = SC_PLAY; st = ST_AIM; snd(LSND_MENU); }
  if (pr & LL_LEFT) { scene = SC_PAUSE; sel = 0; snd(LSND_MENU); }
}
static void scene_play(u32 pr, int wh, float dt) {
  stT += dt;
  for (int i = 0; i < nh; i++) if (hoops[i].flash > 0) hoops[i].flash -= dt;
  for (int i = 0; i < 3; i++) if (pops[i].on) { pops[i].t += dt; pops[i].y -= 14 * dt; if (pops[i].t > 1.2f) pops[i].on = 0; }
  if ((pr & LL_LEFT) && st != ST_FLY) { scene = SC_PAUSE; sel = 0; snd(LSND_MENU); draw_play(0); return; }
  if (st == ST_FLY) {
    float acc = dt; while (acc > 1e-6f && ball.live) { float s = acc > STEP ? STEP : acc; acc -= s; int ev = fly_step(&ball, hoops, nh, wind); on_events(ev);
      if (ev & EV_LAND) { burst(FX_PUFF, ball.x, GROUND, 6, 30, GRASS1); } }
    SV.t = ball.t;
    if (ntrail < 6) ntrail++; for (int i = 0; i < ntrail - 1; i++) { trail[i][0] = trail[i + 1][0]; trail[i][1] = trail[i + 1][1]; } trail[ntrail - 1][0] = ball.x; trail[ntrail - 1][1] = ball.y;
    if (!ball.live) { ntrail = 0; end_of_throw(); }
  } else {
    SV.t += dt;
    if (st == ST_WAIT && stT > 0.35f) st = ST_AIM;
    if (wh) { float per = SV.fine ? 0.25f : (wh > 2 || wh < -2) ? 2.f : 1.f; SV.aim = clampf(SV.aim - wh * per, 10, 80); snd(LSND_TICK); }
    if (pr & LL_RIGHT) { SV.fine ^= 1; snd(LSND_MENU); popup(OX + 30, OY - 40, SV.fine ? "FINE AIM" : "NORMAL AIM", BLU2); dirty = 1; }
    if (st == ST_AIM && (pr & (LL_PLAY | LL_CENTER))) throw_ball();
  }
  update_fx(dt);
  if (scene == SC_PLAY) draw_play(1);
}
static void scene_pause(u32 pr) {
  static const char *IT[5] = { "RESUME", "RESTART", "SOUND", "HOW TO PLAY", "QUIT TO TITLE" };
  draw_play(0); panel(90, 52, 140, 112); textc(160, 60, "PAUSED", YEL1, 2, 1);
  sel = (sel + nav + 50) % 5; menu_list(98, 84, IT, 5, sel); text(170, 84 + 32, SV.mute ? "OFF" : "ON", SV.mute ? GREY : GRN, 1);
  if (pr & LL_LEFT) { scene = SC_PLAY; snd(LSND_MENU); return; }
  if (pr & (LL_PLAY | LL_CENTER)) {
    snd(LSND_MENU);
    switch (sel) {
      case 0: scene = SC_PLAY; break;
      case 1: if (SV.mode == MODE_ENDLESS) begin_endless(); else begin_night(SV.night); break;
      case 2: SV.mute ^= 1; muted = SV.mute; dirty = 1; break;
      case 3: scene = SC_HELP; helpPage = 0; break;
      case 4: scene = SC_TITLE; sel = 0; dirty = 1; break;
    }
  }
}
static int lastNight = 0, lastWasEndless = 0;
static void scene_end(u32 pr, float dt) {
  endT += dt; update_fx(dt); draw_sky(lastWasEndless ? 2 : lastNight / 4); for (int i = 0; i < nh; i++) { draw_hoop_back(&hoops[i], SV.t); draw_hoop_front(&hoops[i], SV.t); }
  draw_pim(12, 160, 2, endPass && ((int)(T * 4) & 1), 0); char b[40];
  panel(50, 40, 220, 156);
  if (lastWasEndless) { textc(160, 50, "DAWN!", PUR2, 2, 1); b[0] = 0; sputi(b, SV.score, 0); scat(b, " POINTS"); textc(160, 80, b, WHITE, 2, 1);
    b[0] = 0; scat(b, "LONGEST STREAK "); sputi(b, SV.bestStreak, 0); textc(160, 108, b, FUR2, 1, 0); }
  else { textc(160, 50, endPass ? "NIGHT CLEARED!" : "SO CLOSE", endPass ? YEL1 : PINK, 1, 1);
    b[0] = 0; sputi(b, SV.score, 0); scat(b, " POINTS"); textc(160, 66, b, WHITE, 2, 1);
    for (int k = 0; k < 3; k++) star14(128 + k * 22, 92, k < endStars && endT > 0.3f * (k + 1) ? YEL1 : GREY, k < endStars ? WOOD0 : -1);
    b[0] = 0; scat(b, "STARS AT "); sputi(b, star_score(lastNight, 1), 0); scat(b, " / "); sputi(b, star_score(lastNight, 2), 0); scat(b, " / "); sputi(b, star_score(lastNight, 3), 0); textc(160, 112, b, GREY, 1, 0); }
  int y = 128;
  if (endBest) { textc(160, y, "NEW BEST!", GRN, 1, 0); y += 12; }
  if (endUnlock) { b[0] = 0; scat(b, "NIGHT "); sputi(b, lastNight + 2, 0); scat(b, " IS OPEN"); textc(160, y, b, YEL2, 1, 0); y += 12; }
  if (endUnlock && lastNight == 3) { textc(160, y, "THE LONG NIGHT IS OPEN", PUR2, 1, 0); y += 12; }
  if (endPerk >= 0) { b[0] = 0; scat(b, "NEW CHARM: "); scat(b, PERK_NAME[endPerk]); textc(160, y, b, (int)(T * 3) & 1 ? YEL2 : YEL1, 1, 0); y += 12; }
  static const char *IT[2] = { "AGAIN", "TITLE" }; IT[0] = lastWasEndless ? "AGAIN" : endPass && lastNight + 1 < NNIGHT ? "NEXT NIGHT" : "TRY AGAIN";
  sel = (sel + nav + 20) % 2; menu_list(110, 172, IT, 1, sel == 0 ? 0 : -1); menu_list(200, 172, IT + 1, 1, sel == 1 ? 0 : -1);
  if (endT > 0.5f && (pr & (LL_PLAY | LL_CENTER))) {
    snd(LSND_MENU);
    if (sel == 1) { scene = SC_TITLE; sel = 0; return; }
    if (lastWasEndless) begin_endless(); else begin_night(endPass && lastNight + 1 < NNIGHT ? lastNight + 1 : lastNight);
  }
  if (pr & LL_LEFT) { scene = SC_TITLE; sel = 0; snd(LSND_MENU); }
}
static void scene_perks(u32 pr) {
  draw_sky(0); panel(24, 30, 272, 186); textc(160, 38, "CHARMS", YEL1, 1, 1);
  int ts = total_stars(); char b[40];
  for (int p = 0; p < NPK; p++) { int y = 56 + p * 36, on = ts >= PERK_STARS[p];
    star7(36, y, on ? YEL1 : GREY); b[0] = 0; sputi(b, PERK_STARS[p], 0); text(46, y, b, on ? YEL1 : GREY, 1);
    text(70, y, PERK_NAME[p], on ? WHITE : GREY, 1); textw(70, y + 12, PERK_DESC[p], on ? FUR2 : GREY, 28); }
  textc(160, 202, "STARS UNLOCK CHARMS   << BACK", GREY, 1, 0);
  if (pr & (LL_LEFT | LL_PLAY | LL_CENTER)) { scene = SC_TITLE; sel = 0; snd(LSND_MENU); }
}
static void scene_help(u32 pr) {
  draw_sky(0); panel(24, 34, 272, 182);
  static const char *P[3][7] = {
    { "HOW TO PLAY  1/3", "SPIN THE WHEEL TO AIM:", "THE DOTS SHOW THE ARC.", "PRESS PLAY OR CENTRE", "TO THROW WHEN A HOOP", "WILL MEET THE BALL.", ">> SWITCHES FINE AIM." },
    { "HOOPS  2/3", "BIG ORANGE HOOP: 2", "SMALL PINK HOOP: 3", "BLUE LOOP: 2, THROW", "  STRAIGHT THROUGH IT", "MOON LANTERN: 3, POPS", "NO RIM TOUCH: SWISH +1" },
    { "STREAKS  3/3", "SCORE ON 3 THROWS IN A", "ROW: +1 EVERY HOOP.", "6 IN A ROW: +2.", "REACH THE GOAL TO OPEN", "THE NEXT NIGHT. STARS", "UNLOCK CHARMS." } };
  for (int i = 0; i < 7; i++) { if (i == 0) textc(160, 44, P[helpPage][0], YEL1, 1, 1); else text(40, 56 + i * 18, P[helpPage][i], WHITE, 1); }
  textc(160, 198, "SPIN: PAGE   << BACK", GREY, 1, 0);
  if (nav > 0 && helpPage < 2) helpPage++; else if (nav < 0 && helpPage > 0) helpPage--;
  if (pr & (LL_PLAY | LL_CENTER)) { if (helpPage < 2) helpPage++; else { scene = helpFrom; snd(LSND_MENU); } }
  if (pr & LL_LEFT) { scene = helpFrom; snd(LSND_MENU); }
}

/* ================= API ================= */
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.aim = 45; SV.rng = 0x2468ace1u; }
void ll_init(uint32_t seed) { rs = seed | 1u; fresh_save(); make565(); load_night(0); scene = SC_TITLE; sel = 0; clear_fx(); }
void ll_wheel(int ticks) { wheelAcc += ticks; }
void ll_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; wh = 0; }
  if (SV.mode != MODE_NONE) { lastNight = SV.night; lastWasEndless = SV.mode == MODE_ENDLESS; }
  int was = scene;
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_MAP: scene_map(pr); break;
    case SC_CARD: scene_card(pr, dt); break;
    case SC_PLAY: scene_play(pr, wh, dt); break;
    case SC_PAUSE: scene_pause(pr); break;
    case SC_END: scene_end(pr, dt); break;
    case SC_HELP: scene_help(pr); break;
    case SC_PERKS: scene_perks(pr); break;
  }
  if (scene == SC_HELP && was != SC_HELP) helpFrom = was;
}
int ll_music(void) {
  switch (scene) { case SC_TITLE: case SC_MAP: case SC_HELP: case SC_PERKS: case SC_END: return 1; }
  return SV.mode == MODE_ENDLESS ? 5 : 2 + SV.night / 4;
}
uint8_t *ll_save_data(void) { return (uint8_t *)&SV; }
uint32_t ll_save_size(void) { return sizeof SV; }
int ll_save_dirty(void) { int d = dirty; dirty = 0; return d; }
static int hoopdef_ok(const HoopDef *d) { return d->kind <= K_MOON && d->r >= 5 && d->r <= 16 && d->move <= M_EIGHT && d->per >= 10 && d->cx > 60 && d->cx < 320 && d->cy > 20 && d->cy < 210; }
int ll_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.unlocked >= NNIGHT) SV.unlocked = NNIGHT - 1; for (int i = 0; i < NNIGHT; i++) if (SV.stars[i] > 3) SV.stars[i] = 3;
  if (!(SV.aim >= 10 && SV.aim <= 80)) SV.aim = 45; if (!(SV.t >= 0 && SV.t < 1e6f)) SV.t = 0; SV.fine = SV.fine ? 1 : 0;
  if (SV.mode > MODE_ENDLESS || SV.night >= NNIGHT || SV.night > SV.unlocked) SV.mode = MODE_NONE;
  if (SV.mode == MODE_NIGHT && (SV.balls < 10 || SV.balls > 11 || SV.ball >= SV.balls)) SV.mode = MODE_NONE;
  if (SV.mode == MODE_ENDLESS) { if (SV.nEnd < 1 || SV.nEnd > 2 || SV.misses >= max_misses()) SV.mode = MODE_NONE; else for (int i = 0; i < SV.nEnd; i++) if (!hoopdef_ok(&SV.eh[i])) SV.mode = MODE_NONE; }
  muted = SV.mute; scene = SC_TITLE; sel = 0; clear_fx(); st = ST_AIM; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef LL_TEST
int llt_scene(void) { return scene; }
int llt_state(void) { return st; }
int llt_score(void) { return SV.score; }
int llt_goal(int n) { return NIGHTS[n].goal; }
int llt_stars(void) { return total_stars(); }
int llt_ball(void) { return SV.ball; }
void llt_night(int n) { SV.unlocked = (u8)(n > SV.unlocked ? n : SV.unlocked); begin_night(n); scene = SC_PLAY; st = ST_AIM; }
void llt_endless(void) { SV.unlocked = 11; begin_endless(); scene = SC_PLAY; st = ST_AIM; }
void llt_scene_set(int s) { scene = s; sel = 0; }
void llt_allstars(int k) { for (int i = 0; i < NNIGHT; i++) SV.stars[i] = (u8)k; SV.unlocked = 11; }
static float sim_throw(float aim, float t0) {
  Hoop H[4]; memcpy(H, hoops, sizeof H); Fly f; fly_start(&f, aim, t0); float pts = 0;
  for (int i = 0; i < 240 * 4 && f.live; i++) { int ev = fly_step(&f, H, nh, wind); if (ev & (EV_SCORE | EV_MOON)) { pts += hoop_points(&H[lastHit].d) + ((ev & EV_SCORE) && !f.rim ? 0.5f : 0); if (ev & EV_MOON) H[lastHit].gone = 1; } }
  return pts;
}
static float gauss(void) { float s = 0; for (int i = 0; i < 6; i++) s += rnd(); return (s - 3) * 1.41f; }
/* returns how many frames to wait before pressing, after setting the aim; human-like error added */
int llt_plan(float nDeg, float nT) {
  static float sc[141][76]; float best = -1; int ba = 0, bk = 0;
  for (int a = 0; a < 141; a++) for (int k = 0; k < 76; k++) sc[a][k] = sim_throw(10 + a * 0.5f, SV.t + (k + 1) / 30.f);
  for (int a = 0; a < 141; a++) for (int k = 0; k < 76; k++) { float s = sc[a][k], nb = 0; int c = 0;
    for (int da = -2; da <= 2; da++) for (int dk = -1; dk <= 1; dk++) { int aa = a + da, kk = k + dk; if (aa < 0 || aa > 140 || kk < 0 || kk > 75) continue; nb += sc[aa][kk]; c++; }
    float v = s + 0.6f * nb / c - k * 0.002f; if (v > best) { best = v; ba = a; bk = k; } }
  if (getenv("LLDBG")) printf("plan: best %.2f aim %.1f wait %d  hoops %d: kind %d r %d at %d,%d move %d per %d\n", best, 10 + ba * 0.5f, bk, nh, hoops[0].d.kind, hoops[0].d.r, hoops[0].d.cx, hoops[0].d.cy, hoops[0].d.move, hoops[0].d.per);
  SV.aim = clampf(10 + ba * 0.5f + gauss() * nDeg, 10, 80); int k = bk + (int)(gauss() * nT * 30 + (gauss() > 0 ? 0.5f : -0.5f)); return k < 0 ? 0 : k;
}
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  fx__p = (void *)(memory + at); at += (sizeof *fx__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  *(void **)&scr = (void *)fb;
  return at;
}
