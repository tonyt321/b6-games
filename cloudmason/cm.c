/* Cloudmason engine. See cm.h. Plain C99, single file, no libc, no heap.
 * Tuck the mole stacks stone slabs into a tower to see above the clouds. A slab slides across, one button drops it,
 * and whatever hangs over the floor below is trimmed off. Drawn so the ESP32 only has to send what moves: the sky never
 * scrolls (the view jumps up one page every 10 floors), and a slab looks the same at every x, so only its ends change as it slides. */
#include "cm.h"
#ifdef CM_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
#if defined(CM_FREESTANDING)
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
/* ================= palette ================= */
static const u32 PAL[32] = {
  0x0a0b12, 0x9cd8ff, 0x62b2ee, 0x3a82d0, 0xf6f9ff, 0xc2d4ea, 0xffb24c, 0xff7a5c,
  0xc4507c, 0x5a3a8a, 0x1c1f4a, 0x0b0c22, 0xfff6d8, 0x2f7a2f, 0x5cb43c, 0x7a4a26,
  0x4a2a16, 0x6aa89e, 0xf8f6ee, 0x4a4f5e, 0x8a8f9c, 0xc8ccd4, 0x7a2a22, 0xc4553a,
  0xf09a6a, 0x1e5a48, 0x3ea67a, 0x9be0b6, 0x9a6a10, 0xf2c230, 0xfff0a0, 0xf2a0b8 };
enum { INK, SKYA, SKYB, SKYC, CLOUD, CLOUDS, SUN0, SUN1, SUN2, DUSK, NIGHT, SPACE, STAR, GRASS0, GRASS1, DIRT,
  DIRTD, HILLS, WHITE, GREY0, GREY1, GREY2, RED0, RED1, RED2, JADE0, JADE1, JADE2, GOLD0, GOLD1, GOLD2, PINKM, CLEAR = 255 };
static u16 PAL565[32];
static u8 (*fb__p)[CM_W * CM_H];
#define fb (*fb__p)

typedef struct { u8 *px; int w, h; } Surf;
static Surf scr = { 0, CM_W, CM_H };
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
    if (x > -CW * sc && x < CM_W) { const u8 *g = MED[glyph(*s)];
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
  for (int j = 0; j < 16; j++) { int yy = y + j; if ((unsigned)yy >= CM_H) continue; const u8 *row = s + j * 16; u8 *d = fb + yy * CM_W;
    for (int i = 0; i < 16; i++) { u8 v = row[i]; int xx = x + i; if (v != CLEAR && (unsigned)xx < CM_W) d[xx] = v; } }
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
#define SH 12          /* slab height */
#define GROUNDY 216    /* top of the ground on the first page */
#define XL 10          /* slabs slide between XL and XR */
#define XR 310
#define WMAX 110       /* widest slab */
#define BASEW 110
#define PERFECT 3      /* within this many pixels a drop counts as perfect */
#define PAGE 10        /* the view jumps up this many floors at a time */
#define TOPROW 12      /* the view jumps when the moving slab would be this many floors above the page base */
#define NKEEP 32
#define HOPD 0.32f     /* how long Tuck takes to hop onto the next slab */

#define NBAND 7
static const char *BAND_NAME[NBAND] = { "The Meadow", "High Hills", "Cloud Line", "Sunset Sky", "Moonrise", "Starlight", "Edge of the Sky" };
#define NMAT 6
static const char *MAT_NAME[NMAT] = { "Field Stone", "Clay Brick", "River Jade", "Sunstone", "Sky Glass", "Moon Marble" };
static const u16 MAT_AT[NMAT] = { 0, 15, 30, 50, 75, 100 };
static const u8 MATC[NMAT][3] = { { GREY0, GREY1, GREY2 }, { RED0, RED1, RED2 }, { JADE0, JADE1, JADE2 }, { GOLD0, GOLD1, GOLD2 },
  { SKYC, SKYB, SKYA }, { GREY1, CLOUD, WHITE } };

/* ================= save ================= */
#define MAGIC 0x4e534d43u  /* "CMSN" */
#define VER 1
typedef struct {
  u32 magic; u16 ver; u8 mute, mat;
  u16 best, runs;
  u32 floorsAll, perfectsAll, playT;
  u16 bestPerfects; u8 seenHelp, lowfx;
} Save;
static Save SV;
static int dirty = 0;
static u8 sq[16]; static int sqh = 0, sqt = 0;
static void snd(int id) { if (SV.mute) return; int nt = (sqt + 1) & 15; if (nt == sqh) return; sq[sqt] = (u8)id; sqt = nt; }
static int mat_open(int k) { return SV.best >= MAT_AT[k]; }

/* ================= state ================= */
enum { SC_TITLE, SC_HELP, SC_PLAY, SC_FALL, SC_OVER, SC_PAUSE };
typedef struct { i16 x, w; } Slab;
static Slab FL[NKEEP];               /* floors, indexed by floor number & 31 */
static int top = 0;                  /* highest placed floor (0 = the base) */
static int base = 0;                 /* page base floor */
static int scene = SC_TITLE, sel = 0, helpPage = 0, pick = 0;
static int streak = 0, perfects = 0, newBest = 0, unlockNew = -1, band = 0, fromRight = 0;
static float tkX = 160, tkY = 200, tkX0 = 160, tkY0 = 200, T = 0, sx = 0, sph = 0, sspd = 0, hopT = 1, fallT = 0, overT = 0, bannerT = 0, popT = 0, sparkT = -1, msgT = 0, startT = 0;
static int sw = 100, mode = 0;       /* moving slab width; motion: 0 steady, 1 eased */
static const char *msg = "";
static char popTxt[24];
typedef struct { float x, y, vx, vy; i16 w; u8 on, floor; } Chunk;
static Chunk CH[4];
static u32 grs = 1;
static float grnd(void) { grs ^= grs << 13; grs ^= grs >> 17; grs ^= grs << 5; return (grs >> 8) * (1.f / 16777216.f); }
static int score(void) { return top; }
static int floor_y(int f) { return GROUNDY - SH * (f - base + 1); }
static int band_of(int b) { return b == 0 ? 0 : b < 20 ? 1 : mini(NBAND - 1, b / 20 + 1); }

/* ================= the moving slab ================= */
static float range(void) { return (float)(XR - sw - XL); }
static void next_slab(void) {
  int m = top + 1; fromRight = m & 1;
  float v = minf(250.f, 96.f + 2.1f * m);
  if (m > 60) v *= 0.8f + grnd() * 0.45f;
  mode = m > 25 ? 1 : 0;
  sspd = v; sph = 0;
  sx = fromRight ? (float)(XR - sw) : (float)XL;
}
static void slide(float dt) {
  float R = range(); if (R < 1) R = 1;
  if (mode == 0) {
    sph += sspd * dt; float p = sph - 2 * R * floor_(sph / (2 * R)); float pos = p < R ? p : 2 * R - p;
    sx = fromRight ? XR - sw - pos : XL + pos;
  } else {
    sph += sspd * 1.25f / (R * 0.5f) * dt;   /* fastest in the middle */
    float pos = (1 - cos_(sph)) * 0.5f * R;
    sx = fromRight ? XR - sw - pos : XL + pos;
  }
}
static void new_run(void) {
  memset(FL, 0, sizeof FL); top = 0; base = 0; band = 0; streak = 0; perfects = 0; newBest = 0; unlockNew = -1;
  FL[0].x = (i16)(CM_W / 2 - BASEW / 2); FL[0].w = BASEW; sw = 100; hopT = 1; bannerT = 0; popT = 0; sparkT = -1; startT = 0;
  for (int i = 0; i < 4; i++) CH[i].on = 0;
  next_slab(); tkX = tkX0 = sx + sw * 0.5f; tkY = tkY0 = (float)floor_y(1); hopT = 1;
}
static void add_chunk(float x, int w, int f, float vx) {
  for (int i = 0; i < 4; i++) if (!CH[i].on) { Chunk *c = &CH[i]; c->on = 1; c->x = x; c->w = (i16)w; c->y = (float)floor_y(f); c->vx = vx; c->vy = -20; c->floor = (u8)f; return; }
}

/* ================= autopilot (tests only) ================= */
static int autoOn = 0; static float autoNoise = 0, autoWant = 0;
static int auto_drop(void) {
  Slab t = FL[top & 31]; float d = sx - t.x;
  if (autoWant == 0) autoWant = (grnd() * 2 - 1) * autoNoise + 0.01f;
  if (d * (fromRight ? 1 : -1) <= autoWant * (fromRight ? 1 : -1) || (d > -1.5f && d < 1.5f && autoNoise < 1)) { autoWant = 0; return 1; }
  return 0;
}

/* ================= dropping ================= */
static void end_run(void) {
  SV.runs++; SV.floorsAll += (u32)score(); SV.perfectsAll += (u32)perfects; if (perfects > SV.bestPerfects) SV.bestPerfects = (u16)perfects;
  int before = SV.best; unlockNew = -1;
  if (score() > SV.best) { SV.best = (u16)score(); newBest = before > 0; }
  for (int k = 0; k < NMAT; k++) if (MAT_AT[k] > before && MAT_AT[k] <= SV.best) unlockNew = k;
  if (newBest) snd(CSND_BEST); if (unlockNew >= 0) snd(CSND_UNLOCK);
  dirty = 1; scene = SC_OVER; overT = 0;
}
static void drop(void) {
  Slab t = FL[top & 31]; int nx = (int)floor_(sx + 0.5f), w = sw, m = top + 1;
  if (nx - t.x <= PERFECT && t.x - nx <= PERFECT) {
    nx = t.x; perfects++; streak++; sparkT = 0;
    popTxt[0] = 0; scat(popTxt, "PERFECT"); if (streak > 1) { scat(popTxt, " x"); sputi(popTxt, streak, 0); } popT = 1.0f;
    if (streak >= 3 && w < WMAX) { int g = mini(6, WMAX - w); w += g; nx -= g / 2; if (nx < XL) nx = XL; if (nx + w > XR) nx = XR - w; snd(CSND_GROW); }
    else snd(CSND_PERFECT);
  } else {
    streak = 0;
    int l = maxi(nx, t.x), r = mini(nx + w, t.x + t.w);
    if (r - l <= 0) { add_chunk((float)nx, w, m, nx < t.x ? -30.f : 30.f); snd(CSND_FALL); scene = SC_FALL; fallT = 0; tkX0 = tkX; tkY0 = tkY; hopT = 0; return; }
    if (nx < l) add_chunk((float)nx, l - nx, m, -25.f); else add_chunk((float)r, nx + w - r, m, 25.f);
    nx = l; w = r - l; snd(CSND_TRIM);
  }
  snd(CSND_DROP);
  top = m; FL[top & 31].x = (i16)nx; FL[top & 31].w = (i16)w; sw = w;
  if (top + 1 - base >= TOPROW) { base += PAGE; tkY += SH * PAGE; for (int i = 0; i < 4; i++) CH[i].y += SH * PAGE; int nb = band_of(base); if (nb != band) { band = nb; bannerT = 2.5f; snd(CSND_BAND); } }
  next_slab(); tkX0 = tkX; tkY0 = tkY; hopT = 0;
}

/* ================= drawing: backdrop ================= */
static void cloud(int x, int y, int s, u8 c, u8 sh) {
  ellf(x, y + 2, s * 2, s / 2 + 2, sh); ellf(x - s, y, s, s * 2 / 3, c); ellf(x + s / 2, y - s / 3, s + 2, s * 3 / 4, c); ellf(x + s * 3 / 2, y + 1, s - 1, s / 2 + 1, c);
  hline(x - s * 2, x + s * 2 + 2, y + s / 2 + 3, sh);
}
typedef struct { u8 y, a, b; } Stop;
static const Stop SKY[NBAND][4] = {
  { { 0, SKYB, SKYA }, { 150, SKYA, SKYA }, { 240, SKYA, SKYA }, { 240, SKYA, SKYA } },
  { { 0, SKYC, SKYB }, { 120, SKYB, SKYA }, { 240, SKYA, SKYA }, { 240, SKYA, SKYA } },
  { { 0, SKYC, SKYB }, { 140, SKYB, SKYA }, { 240, SKYA, SKYA }, { 240, SKYA, SKYA } },
  { { 0, DUSK, SUN2 }, { 90, SUN2, SUN1 }, { 170, SUN1, SUN0 }, { 240, SUN0, SUN0 } },
  { { 0, NIGHT, DUSK }, { 150, DUSK, SUN2 }, { 240, SUN2, SUN2 }, { 240, SUN2, SUN2 } },
  { { 0, SPACE, NIGHT }, { 170, NIGHT, DUSK }, { 240, DUSK, DUSK }, { 240, DUSK, DUSK } },
  { { 0, INK, SPACE }, { 200, SPACE, NIGHT }, { 240, NIGHT, NIGHT }, { 240, NIGHT, NIGHT } } };
static void draw_backdrop(int bd, int page) {
  const Stop *s = SKY[bd];
  for (int y = 0; y < CM_H; y++) {
    int k = 0; while (k < 2 && y >= s[k + 1].y) k++;
    int span = s[k + 1].y - s[k].y; int lvl = span > 0 ? (y - s[k].y) * 17 / span : 16; if (lvl > 16) lvl = 16;
    ditherh(0, CM_W - 1, y, s[k].a, s[k].b, lvl);
  }
  if (bd >= 4) { int n = bd == 4 ? 18 : bd == 5 ? 60 : 90;
    for (int i = 0; i < n; i++) { float hx = hash2(i, 3 + page); int x = (int)(hx * CM_W), y = (int)(hash2((i32)(hx * 1000000.f), 11) * (bd == 4 ? 110 : 230)); float b = hash2(i, 17);
      pset(x, y, b > 0.6f ? STAR : CLOUDS); if (b > 0.94f) { pset(x - 1, y, CLOUDS); pset(x + 1, y, CLOUDS); pset(x, y - 1, CLOUDS); pset(x, y + 1, CLOUDS); } } }
  if (bd == 4) { circf(262, 52, 16, CLOUD); circf(256, 48, 3, CLOUDS); circf(268, 58, 2, CLOUDS); }
  if (bd == 6) { circf(254, 62, 20, SUN2); circf(248, 56, 15, SUN1); ello(254, 64, 34, 7, GOLD2); ello(254, 65, 33, 6, SUN0); circf(250, 52, 3, SUN0); }
  if (bd == 3) { circf(60, 200, 30, SUN0); circf(60, 200, 24, GOLD2); }
  /* clouds: few on the meadow and hills, a whole layer at the cloud line, tinted at sunset */
  u8 cc = bd == 3 ? SUN0 : bd >= 4 ? DUSK : CLOUD, cs = bd == 3 ? SUN1 : bd >= 4 ? NIGHT : CLOUDS;
  int nc = bd == 0 ? 3 : bd == 1 ? 4 : bd == 2 ? 9 : bd == 3 ? 5 : bd == 4 ? 3 : 0;
  for (int i = 0; i < nc; i++) {
    float hx = hash2(i, 50 + page), hy = hash2((i32)(hx * 1000000.f), 51 + page); int x = 20 + (int)(hx * 280), y = bd == 2 ? 120 + (int)(hy * 110) : 40 + (int)(hy * 150), sz = 7 + (int)(hash2(i, 53) * 8);
    cloud(x, y, sz, cc, cs);
  }
  if (bd == 2) for (int y = 200; y < CM_H; y++) ditherh(0, CM_W - 1, y, CLOUDS, CLOUD, mini(16, (y - 200) / 2));
  if (page == 0) {
    for (int x = 0; x < CM_W; x++) { int h = 168 + (int)(14 * nz(x * 0.025f + 2.f) + 5 * nz(x * 0.08f)); for (int y = h; y < GROUNDY; y++) fb[y * CM_W + x] = HILLS; }
    for (int x = 0; x < CM_W; x++) { int h = 196 + (int)(8 * nz(x * 0.05f + 7.f)); for (int y = h; y < GROUNDY; y++) fb[y * CM_W + x] = GRASS0; }
    rectf(0, GROUNDY, CM_W, 5, GRASS1); hline(0, CM_W - 1, GROUNDY + 5, GRASS0);
    rectf(0, GROUNDY + 6, CM_W, CM_H - GROUNDY - 6, DIRT);
    for (int i = 0; i < 40; i++) { int x = (int)(hash2(i, 61) * CM_W), y = GROUNDY + 8 + (int)(hash2(i, 62) * 14); rectf(x, y, 2 + (i % 2), 2, (i & 3) ? DIRTD : GREY1); }
    for (int i = 0; i < 30; i++) { int x = (int)(hash2(i, 63) * CM_W); pset(x, GROUNDY - 1, GRASS1); pset(x + 1, GROUNDY - 2, GRASS1); }
    /* Tuck's burrow */
    ellf(42, GROUNDY + 1, 18, 8, DIRT); ellf(42, GROUNDY + 2, 9, 5, DIRTD); ellf(42, GROUNDY + 3, 6, 3, INK);
  }
}

/* ================= drawing: slabs and Tuck ================= */
static void slab(int x, int y, int w, int mat, int alt) {
  if (w <= 0) return;
  u8 d = MATC[mat][0], m = MATC[mat][1], l = MATC[mat][2];
  for (int r = 0; r < SH; r++) {
    int yy = y + r; u8 c;
    if (r == 0 || r == SH - 1) c = INK; else if (r == 1) c = l; else if (r >= SH - 3) c = d; else if (r == 6) c = alt ? l : d; else c = m;
    hline(x, x + w - 1, yy, c);
    if (r > 0 && r < SH - 1) { pset(x, yy, INK); pset(x + w - 1, yy, INK); if (w > 4) { pset(x + 1, yy, r < SH - 3 ? l : m); pset(x + w - 2, yy, d); } }
  }
}
static void slab_dim(int x, int y, int w) { /* the locked silhouette on the title */
  for (int r = 0; r < SH; r++) hline(x, x + w - 1, y + r, (r == 0 || r == SH - 1) ? INK : GREY0);
}
/* Tuck the mole in a hard hat. look: 0 calm, 1 cheer, 2 shocked */
static void tuck(int cx, int by, int look) {
  ellf(cx, by - 6, 8, 6, INK); ellf(cx, by - 6, 7, 5, DIRT); ellf(cx + 1, by - 4, 4, 3, DIRTD);
  rectf(cx - 7, by - 1, 4, 2, INK); rectf(cx + 4, by - 1, 4, 2, INK); pset(cx - 6, by - 1, PINKM); pset(cx + 5, by - 1, PINKM);
  ellf(cx + 7, by - 7, 2, 2, PINKM); pset(cx + 8, by - 8, WHITE);
  int blink = ((int)(T * 10)) % 37 == 0;
  if (look == 2) { rectf(cx + 1, by - 10, 2, 2, WHITE); pset(cx + 2, by - 9, INK); rectf(cx - 3, by - 10, 2, 2, WHITE); pset(cx - 2, by - 9, INK); }
  else if (blink || look == 1) { hline(cx + 1, cx + 2, by - 9, INK); hline(cx - 3, cx - 2, by - 9, INK); }
  else { pset(cx + 2, by - 9, INK); pset(cx - 2, by - 9, INK); }
  if (look == 1) { pset(cx + 4, by - 5, INK); hline(cx + 2, cx + 3, by - 4, INK); }
  ellf(cx, by - 12, 7, 3, INK); ellf(cx, by - 12, 6, 2, GOLD1); hline(cx - 8, cx + 8, by - 10, INK); hline(cx - 7, cx + 7, by - 11, GOLD0); pset(cx - 2, by - 13, GOLD2); pset(cx - 1, by - 14, GOLD2);
  if (look == 1) { rectf(cx - 10, by - 9, 2, 4, DIRT); rectf(cx + 9, by - 9, 2, 4, DIRT); }
}
static void sparkles(int x, int y, int w) {
  if (sparkT < 0 || sparkT > 0.45f) return; int f = ((int)(sparkT * 16)) & 1;
  star7(x - 9, y - 1 - (int)(sparkT * 12), f ? GOLD2 : WHITE); star7(x + w + 2, y - 1 - (int)(sparkT * 12), f ? WHITE : GOLD2);
}

/* ================= drawing: screens ================= */
static void panel(int x, int y, int w, int h) { rectf(x, y, w, h, INK); recto(x + 1, y + 1, w - 2, h - 2, GOLD1); recto(x + 2, y + 2, w - 4, h - 4, DIRT); }
static void draw_tower(void) {
  for (int f = maxi(0, base - 2); f <= top; f++) {
    int y = floor_y(f); if (y >= CM_H || y + SH < 0) continue;
    if (f == 0) { slab(FL[0].x, y, FL[0].w, 0, 1); hline(FL[0].x + 4, FL[0].x + FL[0].w - 5, y + 3, GREY2); continue; }
    slab(FL[f & 31].x, y, FL[f & 31].w, SV.mat, f & 1);
  }
}
static void draw_hud(void) {
  char b[16] = ""; sputi(b, score(), 0); texts(10, 8, b, WHITE, 2); text(12, 34, "FLOORS", WHITE, 1);
  char c[24] = "BEST "; sputu(c, SV.best); textr(CM_W - 10, 10, c, WHITE, 1);
  if (bannerT > 0) textc(CM_W / 2, 44, BAND_NAME[band], GOLD2, 1, 1);
  if (popT > 0) textc(CM_W / 2, 58, popTxt, streak >= 3 ? GOLD2 : WHITE, 1, 1);
}
static void draw_play(void) {
  draw_backdrop(band, base / PAGE);
  draw_tower();
  Slab t = FL[top & 31]; int ty = floor_y(top);
  int ly = scene == SC_OVER || scene == SC_FALL ? 2 : (hopT < HOPD + 0.2f && streak > 0 ? 1 : 0);
  if (scene == SC_PLAY || scene == SC_PAUSE) slab((int)floor_(sx + 0.5f), floor_y(top + 1), sw, SV.mat, (top + 1) & 1);
  tuck((int)floor_(tkX + 0.5f), (int)floor_(tkY + 0.5f), ly);
  for (int i = 0; i < 4; i++) if (CH[i].on) slab((int)CH[i].x, (int)CH[i].y, CH[i].w, SV.mat, CH[i].floor & 1);
  sparkles(t.x, ty, t.w);
  draw_hud();
  if (scene == SC_PLAY && top < 2 && SV.runs < 2 && startT > 0.4f) textc(CM_W / 2, 82, "PRESS TO DROP", GOLD2, 1, 1);
}
static void draw_over(void) {
  int x = 54, y = 66, w = 212, h = 124; panel(x, y, w, h);
  textc(CM_W / 2, y + 10, "TOWER DONE", GOLD1, 2, 1);
  char b[40] = ""; sputi(b, score(), 0); scat(b, score() == 1 ? " floor" : " floors"); textc(CM_W / 2, y + 38, b, WHITE, 1, 1);
  if (newBest) textc(CM_W / 2, y + 52, "NEW BEST!", GOLD2, 1, 1); else { char c[32] = "Best "; sputu(c, SV.best); textc(CM_W / 2, y + 52, c, CLOUDS, 1, 1); }
  char p[40] = "Perfect drops "; sputi(p, perfects, 0); textc(CM_W / 2, y + 66, p, GOLD2, 1, 1);
  if (unlockNew >= 0) { char u[48] = "New stone: "; scat(u, MAT_NAME[unlockNew]); textc(CM_W / 2, y + 82, u, PINKM, 1, 1); }
  else { int k = 0; while (k < NMAT && mat_open(k)) k++;
    if (k < NMAT) { char u[48] = "Floor "; sputu(u, MAT_AT[k]); scat(u, " wakes "); scat(u, MAT_NAME[k]); textc(CM_W / 2, y + 82, u, CLOUDS, 1, 1); }
    else textc(CM_W / 2, y + 82, "Every stone is yours", CLOUDS, 1, 1); }
  if (overT > 0.6f) textc(CM_W / 2, y + 104, "PRESS: again  <<: title", WHITE, 1, 0);
}
static void draw_pause(void) {
  panel(80, 70, 160, 106); textc(CM_W / 2, 80, "PAUSED", GOLD1, 2, 1);
  const char *it[3] = { "Resume", SV.mute ? "Sound: off" : "Sound: on", "Quit tower" };
  for (int i = 0; i < 3; i++) { int y = 112 + i * 16; if (i == sel) { rectf(96, y - 3, 128, 15, DIRT); text(100, y, ">", GOLD2, 1); } textc(CM_W / 2, y, it[i], i == sel ? GOLD2 : WHITE, 1, 0); }
}
static void title_draw(void) {
  draw_backdrop(0, 0);
  textc(CM_W / 2, 18, "CLOUDMASON", GOLD1, 3, 1);
  int open = mat_open(pick), cx = 228, w0 = 70;
  slab(cx - 55, GROUNDY - SH, BASEW, 0, 1);
  for (int i = 0; i < 6; i++) { int w = w0 - (i * 7) % 13, x = cx - w / 2 + ((i * 5) % 7) - 3, y = GROUNDY - SH * (i + 2); if (open) slab(x, y, w, pick, i & 1); else slab_dim(x, y, w); }
  tuck(cx + 2, GROUNDY - SH * 7, ((int)(T * 2)) % 6 == 0 ? 1 : 0);
  int lx = 82;
  textc(lx, 74, "Stone", CLOUDS, 1, 1);
  textc(lx, 90, MAT_NAME[pick], open ? WHITE : GREY1, 1, 1); text(lx - 62, 90, "<", GOLD1, 1); text(lx + 56, 90, ">", GOLD1, 1);
  if (!open) { char m[40] = "Reach floor "; sputu(m, MAT_AT[pick]); textc(lx, 104, m, RED0, 1, 1); } else textc(lx, 104, "Spin to pick", SKYC, 1, 0);
  textc(lx, 132, (((int)(T * 2)) & 1) ? "PRESS CENTER" : "", INK, 1, 0);
  textc(lx, 144, (((int)(T * 2)) & 1) ? "TO BUILD" : "", INK, 1, 0);
  char s[32] = "Best "; sputu(s, SV.best); textc(lx, 170, s, WHITE, 1, 1);
  text(8, CM_H - 14, ">> How to play", WHITE, 1);
  if (msgT > 0) textc(lx, 118, msg, RED0, 1, 0);
}
static const char *HELP[3][2] = {
  { "How to build", "A slab slides across above the tower. Press the centre button to drop it. Whatever hangs past the floor below is trimmed off, so the next slab is smaller." },
  { "Perfect drops", "Drop a slab right on top of the last one for a perfect. Three perfects in a row and the slabs grow wider again." },
  { "Up and up", "The sky changes as the tower grows: hills, clouds, sunset, moon and stars. New stones wake at floors 15, 30, 50, 75 and 100. << pauses." } };
static void help_draw(void) {
  draw_backdrop(1, 1); panel(24, 34, 272, 170);
  textc(CM_W / 2, 48, HELP[helpPage][0], GOLD1, 2, 1);
  textwc(CM_W / 2, 84, HELP[helpPage][1], WHITE, 30, 1);
  char p[24] = ""; sputi(p, helpPage + 1, 0); scat(p, " of 3"); textc(CM_W / 2, 176, p, CLOUDS, 1, 0);
  textc(CM_W / 2, 188, helpPage < 2 ? "PRESS: next  <<: back" : "PRESS: done  <<: back", GOLD2, 1, 0);
}
static void render(void) {
  if (scene == SC_TITLE) title_draw(); else if (scene == SC_HELP) help_draw();
  else { draw_play(); if (scene == SC_OVER) draw_over(); if (scene == SC_PAUSE) draw_pause(); }
}

/* ================= scenes ================= */
static int nav = 0, menuAcc = 0;

static void tuck_follow(float dt) {
  float txp, typ;
  if (scene == SC_FALL || scene == SC_OVER) { Slab t = FL[top & 31]; txp = t.x + t.w * 0.5f; typ = (float)floor_y(top); }
  else { txp = sx + sw * 0.5f; typ = (float)floor_y(top + 1); }
  if (hopT < 9) hopT += dt;
  if (hopT < HOPD) { float p = minf(1, hopT / HOPD); tkX = tkX0 + (txp - tkX0) * p; tkY = tkY0 + (typ - tkY0) * p - sin_(p * PI) * 26; }
  else { tkX = txp; tkY = typ; }
}
static void update_fx(float dt) {
  tuck_follow(dt); if (bannerT > 0) bannerT -= dt; if (popT > 0) popT -= dt; if (sparkT >= 0) { sparkT += dt; if (sparkT > 0.5f) sparkT = -1; }
  for (int i = 0; i < 4; i++) if (CH[i].on) { Chunk *c = &CH[i]; c->vy += 600 * dt; c->y += c->vy * dt; c->x += c->vx * dt; if (c->y > CM_H + 4) c->on = 0; }
}
static void update(u32 pr, float dt) {
  int act = (pr & (CM_PLAY | CM_CENTER)) != 0;
  if (msgT > 0) msgT -= dt;
  switch (scene) {
    case SC_TITLE:
      if (nav) { pick = (pick + nav % NMAT + NMAT) % NMAT; snd(CSND_MENU); if (mat_open(pick) && SV.mat != pick) { SV.mat = (u8)pick; dirty = 1; } }
      if (act) { if (!mat_open(pick)) { snd(CSND_DENY); msg = "Build higher first"; msgT = 1.5f; }
        else { new_run(); scene = SC_PLAY; snd(CSND_MENU); if (!SV.seenHelp) { SV.seenHelp = 1; dirty = 1; } } }
      else if (pr & CM_RIGHT) { scene = SC_HELP; helpPage = 0; snd(CSND_MENU); }
      break;
    case SC_HELP:
      if (act) { snd(CSND_MENU); if (++helpPage >= 3) scene = SC_TITLE; }
      else if (pr & CM_LEFT) { snd(CSND_MENU); if (helpPage > 0) helpPage--; else scene = SC_TITLE; }
      break;
    case SC_PLAY:
      if (pr & CM_LEFT) { scene = SC_PAUSE; sel = 0; snd(CSND_MENU); break; }
      startT += dt; update_fx(dt);
      { float left = dt; while (left > 0 && scene == SC_PLAY) { float h = minf(left, 1.f / 240); left -= h; slide(h); if (autoOn && startT > 0.2f && auto_drop()) { drop(); } } }
      if (act && scene == SC_PLAY && startT > 0.15f) drop();
      break;
    case SC_FALL:
      fallT += dt; update_fx(dt);
      if (fallT > 1.0f) end_run();
      break;
    case SC_OVER:
      overT += dt; update_fx(dt);
      if (overT > 0.6f) {
        if (act || (autoOn && overT > 0.7f)) { new_run(); scene = SC_PLAY; snd(CSND_MENU); }
        else if (pr & CM_LEFT) { scene = SC_TITLE; pick = SV.mat; snd(CSND_MENU); }
      }
      break;
    case SC_PAUSE:
      if (nav) { sel = (sel + nav % 3 + 3) % 3; snd(CSND_MENU); }
      if (pr & CM_LEFT) { scene = SC_PLAY; snd(CSND_MENU); }
      else if (act) {
        snd(CSND_MENU);
        if (sel == 0) scene = SC_PLAY;
        else if (sel == 1) { SV.mute = !SV.mute; dirty = 1; if (!SV.mute) snd(CSND_MENU); }
        else { dirty = 1; scene = SC_TITLE; pick = SV.mat; }
      }
      break;
  }
}
/* ================= partial screen updates ================= */
#define DTILE 8
#define TCX (CM_W / DTILE)
#define TCY (CM_H / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
void cm_force_full(void) { tilesValid = 0; }
int cm_dirty_rects(CmRect *out, int max) {
  int n = 0, full = !tilesValid;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * CM_W + tx * DTILE;
      for (int r = 0; r < DTILE; r++, p += CM_W) for (int q = 0; q < DTILE; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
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
  if (full == 2 || (full && max > 0)) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = CM_W; out[0].h = CM_H; return 1; }
  return n;
}
const uint8_t *cm_framebuffer(void) { return fb; }
const uint32_t *cm_palette(void) { return PAL; }
const uint16_t *cm_palette565(void) { return PAL565; }
static void build_565(void) { for (int i = 0; i < 32; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); } }
uint8_t *cm_save_data(void) { return (uint8_t *)&SV; }
uint32_t cm_save_size(void) { return sizeof SV; }
int cm_save_dirty(void) { int d = dirty; dirty = 0; return d; }


/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; }
void cm_init(uint32_t seed) {
  rs = seed | 1u; grs = seed * 2654435761u | 1u; fresh_save(); build_565(); build_med();
  scene = SC_TITLE; sel = 0; pick = 0; new_run();
}
void cm_wheel(int ticks) { wheelAcc += ticks; }
int cm_next_sound(void) { if (sqh == sqt) return 0; int v = sq[sqh]; sqh = (sqh + 1) & 15; return v; }
void cm_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3;
  if (scene == SC_PLAY) { nav = 0; menuAcc = 0; }
  update(pr, dt);
  render();
}
int cm_music(void) {
  switch (scene) { case SC_TITLE: case SC_HELP: return 1; default: return 2 + band; }
}
int cm_quick_press(void) { return scene == SC_PLAY; }
void cm_set_lowfx(int on) { SV.lowfx = (u8)(on != 0); }
int cm_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.mat >= NMAT || !mat_open(SV.mat)) SV.mat = 0;
  SV.mute = SV.mute ? 1 : 0; SV.lowfx = SV.lowfx ? 1 : 0;
  scene = SC_TITLE; sel = 0; pick = SV.mat; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef CM_TEST
int cmt_scene(void) { return scene; }
int cmt_score(void) { return score(); }
int cmt_band(void) { return band; }
int cmt_perfects(void) { return perfects; }
int cmt_width(void) { return sw; }
void cmt_auto(int on, float noise) { autoOn = on; autoNoise = noise; autoWant = 0; }
void cmt_setbest(int b) { SV.best = (u16)b; }
void cmt_scene_set(int s) { scene = s; }
/* jumps the current tower up to floor f (a straight tower of the current width) */
void cmt_jump(int f) { for (int k = top + 1; k <= f; k++) { FL[k & 31] = FL[top & 31]; top = k; if (top + 1 - base >= TOPROW) base += PAGE; } band = band_of(base); next_slab(); }
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  *(void **)&scr = (void *)fb;
  return at;
}
