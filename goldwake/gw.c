/* Goldwake engine. See gw.h. Plain C99, single file, no libc, no heap. */
#include "gw.h"
#ifdef GW_TEST
#include <stdio.h>
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);

#if defined(GW_FREESTANDING)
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
static u8 (*fb__p)[GW_W * GW_H];
#define fb (*fb__p)

typedef struct { u8 *px; int w, h; } Surf;
static Surf scr = { 0, GW_W, GW_H };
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
    if (x > -CW * sc && x < GW_W) { const u8 *g = MED[glyph(*s)];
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

/* ================= noise ================= */
static u32 hh(i32 a, i32 b, u32 s) { u32 h = (u32)a * 374761393u + (u32)b * 668265263u + s * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return h; }
static float hf(i32 a, i32 b, u32 s) { return (hh(a, b, s) >> 8) * (1.f / 16777216.f); }
static float vnoise(float x, float y, u32 s) {
  float fx = floor_(x), fy = floor_(y); i32 ix = (i32)fx, iy = (i32)fy; float tx = x - fx, ty = y - fy;
  tx = tx * tx * (3 - 2 * tx); ty = ty * ty * (3 - 2 * ty);
  float a = hf(ix, iy, s), b = hf(ix + 1, iy, s), c = hf(ix, iy + 1, s), d = hf(ix + 1, iy + 1, s);
  return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * ty;
}

/* ================= the river ================= */
#define TS 8             /* a ground cell is 8x8 pixels */
#define ROWS 26          /* the river's cross-section, top bank to bottom bank */
#define PY 32            /* the play area starts below the top bar */
#define RC 150           /* columns per reach */
#define NREACH 8
#define BAY_C (RC * NREACH)
#define NCOL (BAY_C + 70)
#define DUGB ((NCOL * ROWS + 7) / 8)
#define GATE_C(k) ((k + 1) * RC - 8)
#define END_X ((NCOL - 6) * TS)
typedef struct { const char *name, *gate; float halfw, hard, drift; } Reach;
static const Reach RE[NREACH] = {
  { "Pinecone Falls", "Rock bar", 4.6f, 0.0f, 5.0f }, { "Willow Bend", "Log jam", 5.3f, 0.3f, 5.2f },
  { "Clay Cliffs", "Old weir", 4.1f, 0.8f, 5.6f }, { "Fox Hollow", "Granite narrows", 4.5f, 1.1f, 5.8f },
  { "Ghost Camp", "Boulder bar", 4.9f, 1.5f, 6.0f }, { "Red Gorge", "Ironstone ledge", 3.6f, 2.0f, 6.6f },
  { "Long Meadows", "Sunken bridge", 5.6f, 2.2f, 6.0f }, { "Saltmouth Delta", "", 5.0f, 2.4f, 6.0f } };
enum { M_WATER, M_SILT, M_SAND, M_GRAVEL, M_CLAY, M_COBBLE, M_HARDPAN, M_TERRACE, M_BOULDER, M_BEDROCK, M_TREE, M_GATE, M_CHEST, NMAT };
static const char *MATN[NMAT] = { "Water", "Silt", "Sand", "Gravel", "Clay", "Cobbles", "Hardpan", "Old terrace", "Boulder", "Bedrock", "Tree", "Gate", "Sunken chest" };
static const u8 MATH_[NMAT] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 3, 3, 1 };
static const u8 MATG[NMAT] = { 0, 2, 3, 5, 8, 12, 18, 28, 40, 60, 1, 0, 0 };   /* gold in a cell before bonuses */
static const u8 MATGEM[NMAT] = { 0, 0, 0, 4, 18, 26, 30, 38, 70, 60, 0, 0, 0 }; /* % chance of a garnet */
static const u8 MATCOL[NMAT] = { BLUE, DIRT, SAND, RGREY, DESERT, GREYB, BROWN, GREEN, STEEL, SLATE, DGREEN, LGREY, YELLOW }; /* bucket load colour */

/* save */
#define MAGIC 0x474F4C44u
#define VER 1
enum { U_CHAIN, U_BOOM, U_BUCKET, U_TROMMEL, U_WINCH, NU };
enum { R_IRON, R_WOOD, R_GEM, NRES };
typedef struct {
  u32 magic; u16 ver, season;
  u32 seed;
  float x, aim;
  u32 money, res[NRES];
  u8 lv[NU], mode, gate, reachSeen, warned, tips, started, bay, mute, lowfx, pad0;
  u16 step, pad1;
  u32 playT, earned, cells, chests, logs, bayT, best;
  u8 dug[DUGB];
} Save;
static Save SV;
static int dirty = 0, urgent = 0;
static u32 seed_(void) { return SV.seed; }

static int reach_of(int c) { int k = c / RC; return k < 0 ? 0 : k >= NREACH ? NREACH - 1 : k; }
static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float centre_raw(float c) {
  float s = (float)(seed_() & 1023) * 0.37f;
  float m = nz(c * 0.021f + s) * 3.4f + nz(c * 0.0071f + s * 1.7f) * 1.6f;
  if (c > BAY_C - 20) m *= 1 - clamp01((c - (BAY_C - 20)) / 40.f);
  if (c < 12) m *= c / 12.f;
  return clampf(12.8f + m, 8.6f, 17.4f);
}
static float halfw_raw(float c) {
  int k = reach_of((int)c); float h = RE[k].halfw;
  if (k < NREACH - 1) { float t = clamp01((c - (k + 1) * RC + 14) / 14.f); h += (RE[k + 1].halfw - h) * t; }
  h += nz(c * 0.05f + (float)(seed_() & 511) * 0.71f) * 0.9f;
  if (c > BAY_C) h += clamp01((c - BAY_C) / 40.f) * 7.5f;
  return h < 3.4f ? 3.4f : h;
}
/* small cache, the river's shape is asked for a lot */
static i32 (*cacheTag__p)[64];
#define cacheTag (*cacheTag__p)
 static float cacheCy[64], cacheHw[64]; static u32 cacheSeed = 0;
static void col_shape(int c, float *cy, float *hw) {
  if (cacheSeed != seed_()) { for (int i = 0; i < 64; i++) cacheTag[i] = -999999; cacheSeed = seed_(); }
  int i = c & 63; if (cacheTag[i] != c) { cacheTag[i] = c; cacheCy[i] = centre_raw(c + 0.5f); cacheHw[i] = halfw_raw(c + 0.5f); }
  *cy = cacheCy[i]; *hw = cacheHw[i];
}
static float centre_at(float x) { /* in pixels, smooth */ float c = x / TS - 0.5f; int c0 = (int)floor_(c); float t = c - c0, a, b, h; col_shape(c0, &a, &h); col_shape(c0 + 1, &b, &h); return (a + (b - a) * t) * TS; }
static int gate_kind_at(int c) { for (int k = 0; k < NREACH - 1; k++) if (c >= GATE_C(k) && c < GATE_C(k) + 4) return k; return -1; }
static int dug_get(int c, int r) { if (c < 0 || c >= NCOL || r < 0 || r >= ROWS) return 0; int i = c * ROWS + r; return (SV.dug[i >> 3] >> (i & 7)) & 1; }
static void dug_set(int c, int r) { if (c < 0 || c >= NCOL || r < 0 || r >= ROWS) return; int i = c * ROWS + r; SV.dug[i >> 3] |= (u8)(1 << (i & 7)); dirty = 1; }
/* water depth below the bank edge (negative) or distance into the bank in cells (positive) */
static float bank_d(int c, int r) { float cy, hw; col_shape(c, &cy, &hw); return fabs_(r + 0.5f - cy) - hw; }
static int mat_gen(int c, int r) {
  if (c < 0 || c >= NCOL || r < 0 || r >= ROWS) return M_BEDROCK;
  int k = reach_of(c); float cy, hw; col_shape(c, &cy, &hw);
  float off = fabs_(r + 0.5f - cy), d = off - hw; u32 s = seed_();
  if (gate_kind_at(c) >= 0 && d <= 0.9f) return M_GATE;
  if (d <= 0) {
    if (c >= BAY_C + 6 && off > 3.2f) { float isl = vnoise(c * 0.16f, r * 0.3f, s ^ 0xBA7u); if (isl > 0.6f) return isl > 0.7f ? M_SAND : M_SILT; }
    if (off > 2.8f && c > 20 && hf(c, r, s ^ 0xC4E57u) < 0.0032f) return M_CHEST;
    return M_WATER;
  }
  float n = vnoise(c * 0.33f, r * 0.4f, s) - 0.5f, band = d + n * 1.9f + RE[k].hard, u = hf(c, r, s ^ 0x51u);
  if (band > 2.6f && band < 7.5f && u < 0.055f) return M_TREE;
  if (band > 3.4f && u > 0.97f - band * 0.004f) return M_BOULDER;
  if (band < 1.3f) return M_SILT;
  if (band < 2.4f) return M_SAND;
  if (band < 3.6f) return M_GRAVEL;
  if (band < 4.8f) return M_CLAY;
  if (band < 6.0f) return M_COBBLE;
  if (band < 7.3f) return M_HARDPAN;
  if (band < 9.0f) return M_TERRACE;
  return M_BEDROCK;
}
static int tile(int c, int r) { if (r < 0 || r >= ROWS || c < 0 || c >= NCOL) return M_BEDROCK; if (dug_get(c, r)) return M_WATER; return mat_gen(c, r); }
static int hardness(int m, int c) { if (m == M_GATE) { int k = gate_kind_at(c); return k < 0 ? 3 : k + 3; } return MATH_[m]; }
static int glint(int c, int r, int m) { if (m == M_WATER || m == M_TREE || m == M_GATE || m == M_CHEST) return 0; return hf(c, r, seed_() ^ 0x6Au) < 0.022f + 0.004f * MATH_[m]; }

/* ================= upgrades ================= */
static const char *BUCKETN[8] = { "Tin scoops", "Iron buckets", "Steel buckets", "Toothed buckets", "Manganese buckets", "Chrome buckets", "Diamond-lip buckets", "Titan buckets" };
static const char *ROMAN[12] = { "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII" };
static const char *RESN[NRES] = { "iron", "timber", "garnets" };
static const u8 PATH[] = {
  U_CHAIN, U_BOOM, U_BUCKET,
  U_CHAIN, U_TROMMEL, U_BOOM, U_WINCH, U_BUCKET,
  U_CHAIN, U_TROMMEL, U_BOOM, U_BUCKET,
  U_WINCH, U_CHAIN, U_TROMMEL, U_BOOM, U_BUCKET,
  U_CHAIN, U_TROMMEL, U_BOOM, U_BUCKET,
  U_WINCH, U_CHAIN, U_TROMMEL, U_BOOM, U_BUCKET,
  U_CHAIN, U_TROMMEL, U_BOOM, U_BUCKET,
  U_WINCH, U_CHAIN, U_TROMMEL };
#define NPATH ((int)sizeof PATH)
static int next_track(void) { if (SV.step < NPATH) return PATH[SV.step]; return (SV.step - NPATH) & 1 ? U_TROMMEL : U_CHAIN; }
#define COST_BASE 40.f
#define COST_GROW 1.42f
static float pw(float b, int e) { float r = 1; while (e-- > 0) r *= b; return r; }
typedef struct { u32 money, res[NRES]; } Cost;
static Cost next_cost(void) {
  Cost k; int t = next_track(), s = SV.step; static const float TM[NU] = { 0.8f, 1.0f, 1.3f, 1.0f, 1.2f };
  float m = COST_BASE * pw(COST_GROW, s) * TM[t]; if (m > 3.9e9f) m = 3.9e9f; k.money = (u32)m;
  k.res[0] = k.res[1] = k.res[2] = 0;
  float g = s < 7 ? 0 : 0.05f * exp_(2.5f * log_((float)s));   /* garnets only turn up once the buckets reach clay */
  if (t == U_CHAIN) k.res[R_IRON] = (u32)(15 + 10.f * s);
  if (t == U_BUCKET) { k.res[R_IRON] = (u32)(25 + 22.f * s); if (s >= 11) k.res[R_GEM] = (u32)(g * 0.6f); }
  if (t == U_BOOM) k.res[R_WOOD] = (u32)(10 + 10.f * s);
  if (t == U_TROMMEL) k.res[R_GEM] = (u32)g;
  if (t == U_WINCH) { k.res[R_WOOD] = (u32)(25 + 12.f * s); k.res[R_IRON] = (u32)(30 + 16.f * s); }
  return k;
}
static void up_name(char *b, int t, int l) { /* name of track t at level l, upper or mixed case */
  b[0] = 0;
  if (t == U_BUCKET) { scat(b, BUCKETN[l < 8 ? l : 7]); return; }
  if (t == U_BOOM) { scat(b, "Boom "); scat(b, ROMAN[l < 12 ? l : 11]); return; }
  if (t == U_CHAIN) { scat(b, "Fast chain "); if (l < 12) scat(b, ROMAN[l]); else sputi(b, l + 1, 0); return; }
  if (t == U_TROMMEL) { scat(b, "Trommel "); if (l < 12) scat(b, ROMAN[l]); else sputi(b, l + 1, 0); return; }
  if (l == 0) scat(b, "No winch"); else { scat(b, "Winch "); scat(b, ROMAN[l - 1]); }
}
static float boom_r(void) { return 44.f + 12.f * SV.lv[U_BOOM]; }
static int bucket_power(void) { return 2 + SV.lv[U_BUCKET]; }
static float chain_speed(void) { return 2.8f * (1 + 0.5f * SV.lv[U_CHAIN]); }
static float trommel_mult(void) { return 1 + 0.3f * SV.lv[U_TROMMEL]; }
static float winch_speed(void) { return SV.lv[U_WINCH] ? 8.f + 5.f * SV.lv[U_WINCH] : 0; }
static float reach_mult(int k) { return pw(1.62f, k); }
static float season_mult(void) { return 1 + 0.25f * SV.season; }

/* ================= runtime state ================= */
enum { SC_TITLE, SC_STORY, SC_PLAY, SC_PAUSE, SC_MAP, SC_UPG, SC_HELP, SC_STATS, SC_ENDING, SC_CONFIRM };
enum { MD_DRIFT, MD_ANCHOR, MD_WINCH };
static int scene = SC_TITLE, sel = 0, storyPage = 0, confirmFor = 0;
static float T = 0, camX = 0, camTarget = 0, boomA = 0, boomLen = 40, digP = 0, prevP = 0, trickle = 0, hardMsgT = 0, logT = 6, playAcc = 0, blockT = 0, bayDelay = 0;
static int digC = -1, digR = -1, prevC = -1, prevR = -1, hitKind = 0, hitM = 0, tooHard = 0, blocked = 0, menuAcc = 0, nav = 0, wheelAcc = 0, playWheel = 0;
static u32 prevBtn = 0;
static float upFlash = 0;
static int noDraw = 0; /* the test autopilot runs faster without drawing */
/* sound queue */
static u8 sndq[16]; static int sndh = 0, sndt = 0;
static void snd(int s) { if (SV.mute) return; int n = (sndt + 1) & 15; if (n != sndh) { sndq[sndt] = (u8)s; sndt = n; } }
/* toasts: a short queue of banners */
typedef struct { char s[64]; u8 c; } Toast;
static Toast (*toastQ__p)[4];
#define toastQ (*toastQ__p)
 static int toastN = 0; static float toastT = 0;
static void toast(const char *s, int c) {
  if (toastN >= 4) { for (int i = 0; i < 3; i++) toastQ[i] = toastQ[i + 1]; toastN = 3; }
  toastQ[toastN].s[0] = 0; int n = 0; while (s[n] && n < 63) { toastQ[toastN].s[n] = s[n]; n++; } toastQ[toastN].s[n] = 0; toastQ[toastN].c = (u8)c; toastN++;
  if (toastN == 1) toastT = 0;
}
/* floating numbers */
typedef struct { float x, y, t; char s[14]; u8 c; } Floater;
static Floater fl[8];
static void floatt(float x, float y, const char *s, int c) {
  int b = 0; for (int i = 1; i < 8; i++) if (fl[i].t < fl[b].t) b = i;
  Floater *f = &fl[b]; f->x = x; f->y = y; f->t = 1.3f; f->c = (u8)c; int n = 0; while (s[n] && n < 13) { f->s[n] = s[n]; n++; } f->s[n] = 0;
}
/* particles */
typedef struct { float x, y, vx, vy, t; u8 c; } Part;
static Part (*pt__p)[40];
#define pt (*pt__p)

static void burst(float x, float y, int n, int c1, int c2, float sp) {
  if (SV.lowfx) n = (n + 1) / 2;
  for (int k = 0; k < n; k++) { int b = 0; for (int i = 1; i < 40; i++) if (pt[i].t < pt[b].t) b = i;
    Part *p = &pt[b]; float a = rnd() * TAU, v = sp * (0.3f + rnd()); p->x = x; p->y = y; p->vx = cos_(a) * v; p->vy = sin_(a) * v; p->t = 0.3f + rnd() * 0.4f; p->c = (u8)(rnd() < 0.5f ? c1 : c2); }
}
/* floating logs */
typedef struct { float x, y; u8 on; } Log;
static Log logs[3];
/* recently dug cells look muddy for a while */
typedef struct { i16 c, r; float t; } Mud;
static Mud mud[24]; static int mudI = 0;

static float dredge_y(void) { return centre_at(SV.x); }
static int dredge_col(void) { return (int)floor_(SV.x / TS); }

static void add_money(float v) { if (v < 0) return; u32 a = (u32)(v + 0.5f); if (SV.money > 0xF0000000u - a) SV.money = 0xF0000000u; else SV.money += a; SV.earned += a; dirty = 1; }
static void add_res(int r, int n) { if (n <= 0) return; SV.res[r] += (u32)n; if (SV.res[r] > 999999) SV.res[r] = 999999; dirty = 1; }

static void tip(int bit, const char *s) { if (SV.tips & bit) return; SV.tips |= (u8)bit; dirty = 1; toast(s, PYELLOW); }

/* ================= upgrades bought automatically ================= */
static int can_buy(void) { Cost k = next_cost(); if (SV.money < k.money) return 0; for (int r = 0; r < NRES; r++) if (SV.res[r] < k.res[r]) return 0; return 1; }
static float up_frac(int *lack) { /* how close the next upgrade is: the smallest share of any need */
  Cost k = next_cost(); float f = k.money ? (float)SV.money / k.money : 1; *lack = -1; if (f < 1) *lack = 3;
  for (int r = 0; r < NRES; r++) if (k.res[r]) { float g = (float)SV.res[r] / k.res[r]; if (g < f) { f = g; *lack = r; } }
  return f > 1 ? 1 : f;
}
static void buy_upgrades(void) {
  if (!can_buy()) return;
  Cost k = next_cost(); int t = next_track();
  SV.money -= k.money; for (int r = 0; r < NRES; r++) SV.res[r] -= k.res[r];
  if (t == U_BOOM && SV.lv[t] >= 7) { /* nothing more to gain */ } else if (t == U_BUCKET && SV.lv[t] >= 7) { } else if (t == U_WINCH && SV.lv[t] >= 4) { } else SV.lv[t]++;
  SV.step++; dirty = 1; urgent = 1; upFlash = 1.2f;
  char b[64] = "", n[30]; up_name(n, t, t == U_WINCH ? SV.lv[t] : SV.lv[t]); scat(b, n); scat(b, " fitted!");
  if (t == U_BUCKET) { b[0] = 0; scat(b, n); scat(b, ": digs "); scat(b, MATN[SV.lv[t] + 2 <= 9 ? SV.lv[t] + 2 : 9]); }
  if (t == U_BOOM) { b[0] = 0; scat(b, n); scat(b, ": reaches farther"); }
  if (t == U_WINCH && SV.lv[t] == 1) scat(b, " Play hauls you up");
  toast(b, LGREEN); snd(GSND_UPGRADE);
  tip(4, "Upgrades fit themselves. Watch the bar on top");
}

/* ================= the bucket line ================= */
typedef struct { int kind, c, r, log; float dist; } Hit;   /* kind: 0 nothing, 1 ground, 2 log, 3 world edge */
static void cast(float a, float R, Hit *h) {
  float px = SV.x + 2, py = dredge_y(), cx = cos_(a), sy = sin_(a);
  h->kind = 0; h->log = -1; h->dist = R; h->c = h->r = -1;
  for (float t = 12; t <= R; t += 2) {
    float x = px + cx * t, y = py + sy * t;
    for (int i = 0; i < 3; i++) if (logs[i].on && fabs_(x - logs[i].x) < 9 && fabs_(y - logs[i].y) < 5) { h->kind = 2; h->log = i; h->dist = t; return; }
    if (y < 1 || y >= ROWS * TS - 1) { h->kind = 3; h->dist = t; return; }
    int c = (int)floor_(x / TS), r = (int)floor_(y / TS);
    if (c < 0 || c >= NCOL) { h->kind = 3; h->dist = t; return; }
    if (tile(c, r) != M_WATER) { h->kind = 1; h->c = c; h->r = r; h->dist = t; return; }
  }
}
static float cell_hp(int h) { return 1.0f + 0.75f * h; }
static float cell_value(int c, int r, int m) {
  float d = bank_d(c, r); if (d < 0) d = 0;
  float v = MATG[m] * reach_mult(reach_of(c)) * (1 + 0.12f * d);
  if (m == M_GATE) v = 25.f * reach_mult(reach_of(c));
  if (glint(c, r, m)) v *= 7;
  return v * trommel_mult() * season_mult();
}
static void finish_cell(int c, int r, int m) {
  float wx = c * TS + 4, wy = r * TS + 4; int k = reach_of(c);
  dug_set(c, r); SV.cells++;
  mud[mudI].c = (i16)c; mud[mudI].r = (i16)r; mud[mudI].t = 7; mudI = (mudI + 1) % 24;
  char b[16] = "";
  if (m == M_CHEST) {
    float v = 160 * reach_mult(k) * trommel_mult() * season_mult(); add_money(v); add_res(R_GEM, 3 + k); add_res(R_IRON, 4);
    SV.chests++; char t[64] = "Sunken chest! +"; smoney(t, (u32)v); scat(t, " +garnets"); toast(t, YELLOW); snd(GSND_CHEST); burst(wx, wy, 14, YELLOW, PYELLOW, 50); urgent = 1; return;
  }
  if (m == M_TREE) { int n = 3 + k / 2; add_res(R_WOOD, n); b[0] = 0; scat(b, "+"); sputi(b, n, 0); scat(b, " TIMBER"); floatt(wx, wy, b, TAN); snd(GSND_LOG); burst(wx, wy, 8, GREEN, LGREEN, 40); return; }
  float v = cell_value(c, r, m); add_money(v);
  int iron = 0;
  if (m == M_SILT || m == M_SAND) iron = 1; else if (m == M_GRAVEL) iron = hf(c, r, seed_() ^ 0x1A) < 0.5f; else if (m == M_HARDPAN) iron = 1; else if (m == M_BEDROCK) iron = 2;
  if (m == M_GATE) { int g = gate_kind_at(c); iron = g == 5 ? 3 : 1; if (g == 1 || g == 6) add_res(R_WOOD, 2); }
  add_res(R_IRON, iron);
  int gem = hf(c, r, seed_() ^ 0x77u) * 100 < MATGEM[m]; if (gem) add_res(R_GEM, m == M_BOULDER ? 2 : 1);
  b[0] = 0; smoney(b, (u32)(v + 0.5f)); scat(b, "");
  int gl = glint(c, r, m);
  if (gl) { floatt(wx, wy - 4, b, YELLOW); snd(GSND_GLINT); burst(wx, wy, 10, YELLOW, WHITE, 45); }
  else { floatt(wx, wy - 4, b, gem ? PINK : PYELLOW); snd(GSND_SCOOP); }
  if (gem && !gl) burst(wx, wy, 5, RED, PINK, 30);
}
static void grab_log(int i) {
  int n = 4 + reach_of(dredge_col()) / 2; add_res(R_WOOD, n); SV.logs++;
  char b[16] = "+"; sputi(b, n, 0); scat(b, " TIMBER"); floatt(logs[i].x, logs[i].y - 6, b, TAN); snd(GSND_LOG); burst(logs[i].x, logs[i].y, 8, BROWN, TAN, 40);
  logs[i].on = 0;
}
static void update_logs(float dt) {
  logT -= dt;
  if (logT <= 0) {
    logT = 9 + rnd() * 9;
    for (int i = 0; i < 3; i++) if (!logs[i].on) {
      float lx = camX - 16; if (lx < 8) break;
      int c = (int)(lx / TS); float cy, hw; col_shape(c, &cy, &hw);
      float off = (rnd() * 2 - 1) * (hw - 1.2f); if (fabs_(off) < 1.2f) off = off < 0 ? -1.6f : 1.6f;
      logs[i].x = lx; logs[i].y = (cy + off) * TS; logs[i].on = 1; break;
    }
  }
  float v = RE[reach_of(dredge_col())].drift + 9;
  for (int i = 0; i < 3; i++) if (logs[i].on) {
    logs[i].x += v * dt;
    int c = (int)(logs[i].x / TS) + 1, r = (int)(logs[i].y / TS);
    if (tile(c, r) != M_WATER || logs[i].x > camX + GW_W + 20 || logs[i].x > END_X) logs[i].on = 0;
  }
}
static void dig_update(float dt) {
  float R = boom_r();
  /* aim help: the wheel moves in steps, so look a little to each side of the aim for ground the buckets can dig */
  static const float OFS[7] = { 0, 0.011f, -0.011f, 0.022f, -0.022f, 0.033f, -0.033f };
  float want_a = SV.aim;
  for (int i = 0; i < 7; i++) { Hit t; cast(SV.aim + OFS[i], R, &t);
    if (t.kind == 2 || (t.kind == 1 && hardness(tile(t.c, t.r), t.c) <= bucket_power())) { want_a = SV.aim + OFS[i]; break; } }
  /* swing the boom toward it */
  float d = wrap(want_a - boomA), sw = 4.5f * dt; if (d > sw) d = sw; if (d < -sw) d = -sw; boomA = wrap(boomA + d);
  Hit h; cast(boomA, R, &h);
  float want = h.dist; boomLen += (want - boomLen) * clampf(dt * 14, 0, 1);
  hitKind = h.kind; tooHard = 0;
  float tx = SV.x + 2 + cos_(boomA) * boomLen, ty = dredge_y() + sin_(boomA) * boomLen;
  if (h.kind == 2) { grab_log(h.log); return; }
  if (h.kind == 1) {
    int m = tile(h.c, h.r), hd = hardness(m, h.c); hitM = m;
    if (h.c != digC || h.r != digR) { /* remember one earlier cell, so a small wobble keeps progress */
      if (h.c == prevC && h.r == prevR) { float t = digP; digP = prevP; prevP = t; prevC = digC; prevR = digR; }
      else { prevC = digC; prevR = digR; prevP = digP; digP = 0; }
      digC = h.c; digR = h.r;
    }
    if (hd > bucket_power()) {
      tooHard = 1;
      if (rnd() < dt * 12) burst(tx, ty, 2, WHITE, YELLOW, 40);
      hardMsgT -= dt;
      if (hardMsgT <= 0) {
        hardMsgT = 9; char b[64] = ""; scat(b, MATN[m]); if (m == M_GATE) { b[0] = 0; scat(b, RE[gate_kind_at(h.c)].gate); }
        scat(b, ": too hard for "); scat(b, BUCKETN[SV.lv[U_BUCKET]]); toast(b, ORANGE); snd(GSND_CLANK);
        tip(8, "Better buckets come with upgrades");
      }
      return;
    }
    float rate = chain_speed() * (1 + 0.3f * (bucket_power() - hd));
    digP += rate * dt;
    if (rnd() < dt * 10) burst(tx, ty, 2, MATCOL[m], DBROWN, 22);
    if (digP >= cell_hp(hd)) { finish_cell(h.c, h.r, m); digP = 0; digC = -1; }
    return;
  }
  digC = -1; digP = 0;
  if (h.kind == 0) { /* nothing to dig in reach: dredge the riverbed for fine gold */
    trickle += dt;
    if (rnd() < dt * 6) burst(tx, ty, 1, SKY, PSKY, 15);
    if (trickle >= 1.5f) {
      trickle = 0; int k = reach_of(dredge_col()); float v = 1.2f * reach_mult(k) * trommel_mult() * season_mult(); add_money(v);
      if (rnd() < 0.45f) add_res(R_IRON, 1);
      if (k >= 2 && rnd() < 0.06f) add_res(R_GEM, 1);
      char b[16] = ""; smoney(b, (u32)(v + 0.5f)); floatt(tx, ty - 4, b, SKY);
    }
  }
}

/* ================= drifting, anchor and winch ================= */
static int hull_blocked(float nx, int dir) {
  int c = (int)floor_((nx + (dir > 0 ? 25 : -27)) / TS); float cy = centre_at(nx) / TS;
  for (int r = (int)floor_(cy - 2.2f); r <= (int)floor_(cy + 2.2f); r++) if (tile(c, r) != M_WATER) return 1;
  return 0;
}
static void move_update(float dt) {
  int k = reach_of(dredge_col());
  float v = 0; if (SV.mode == MD_DRIFT) v = RE[k].drift; else if (SV.mode == MD_WINCH) v = -winch_speed();
  blocked = 0;
  if (v != 0) {
    float nx = SV.x + v * dt;
    if (nx < 3 * TS) { nx = 3 * TS; if (SV.mode == MD_WINCH) { SV.mode = MD_ANCHOR; toast("Back at the falls. Anchor down", WHITE); } }
    if (nx > END_X) { nx = END_X; blocked = 1; }
    if (hull_blocked(nx, v > 0 ? 1 : -1)) { blocked = 1; blockT += dt; }
    else { SV.x = nx; blockT = 0; }
  } else blockT = 0;
  /* reach entry, gate warnings and passing gates */
  int col = dredge_col();
  if (k > SV.reachSeen) { SV.reachSeen = (u8)k; char b[64] = "Reach "; sputi(b, k + 1, 0); scat(b, ": "); scat(b, RE[k].name); toast(b, PSKY); dirty = 1; }
  if (SV.gate < NREACH - 1) {
    int g = SV.gate, gc = GATE_C(g);
    if (col > gc + 4) {
      SV.gate++; float bonus = 60 * reach_mult(g + 1) * season_mult(); add_money(bonus);
      char b[64] = ""; scat(b, RE[g].gate); scat(b, " cleared! +"); smoney(b, (u32)bonus); toast(b, YELLOW); snd(GSND_GATE); urgent = 1;
    } else if (gc - col < 34 && !(SV.warned & (1 << g))) {
      SV.warned |= (u8)(1 << g); dirty = 1; char b[64] = ""; scat(b, RE[g].gate); scat(b, " ahead: ");
      if (bucket_power() >= g + 3) scat(b, "your buckets can cut it"); else { scat(b, "needs "); scat(b, BUCKETN[g + 1]); }
      toast(b, ORANGE); snd(GSND_TOAST);
    }
  }
  if (blocked && blockT > 3 && blockT - dt <= 3 && SV.mode == MD_DRIFT && SV.x < END_X) {
    int g = SV.gate; char b[64] = "";
    if (g < NREACH - 1 && bucket_power() < g + 3) { scat(b, "Stuck at the "); scat(b, RE[g].gate); scat(b, ". Dig the banks"); } else scat(b, "Dig a way through to go on");
    toast(b, ORANGE);
  }
  if (!SV.bay && col >= BAY_C + 14) { SV.bay = 1; SV.bayT = SV.playT; if (!SV.best || SV.playT < SV.best) SV.best = SV.playT; bayDelay = 2.5f; snd(GSND_BAY); toast("Saltmouth Bay! You made it to the sea", YELLOW); urgent = 1; }
}
static void update_camera(float dt) {
  float sx = SV.x - camX;
  if (SV.mode == MD_WINCH) { if (sx < 150) camTarget = SV.x - 230; } else if (sx > 200) camTarget = SV.x - 110;
  if (sx < 30 || sx > 290) camTarget = SV.x - (SV.mode == MD_WINCH ? 230 : 110);
  float mx = NCOL * TS - GW_W; if (camTarget < 0) camTarget = 0; if (camTarget > mx) camTarget = mx;
  float d = camTarget - camX; if (fabs_(d) < 0.6f) camX = camTarget; else camX += d * clampf(dt * 2.5f, 0, 1) + signf(d) * 0.5f;
}
static void snap_camera(void) { camTarget = SV.x - 110; float mx = NCOL * TS - GW_W; if (camTarget < 0) camTarget = 0; if (camTarget > mx) camTarget = mx; camX = camTarget; }
static void fx_update(float dt) {
  for (int i = 0; i < 40; i++) if (pt[i].t > 0) { pt[i].t -= dt; pt[i].x += pt[i].vx * dt; pt[i].y += pt[i].vy * dt; pt[i].vx *= 0.92f; pt[i].vy *= 0.92f; }
  for (int i = 0; i < 8; i++) if (fl[i].t > 0) { fl[i].t -= dt; fl[i].y -= 14 * dt; }
  for (int i = 0; i < 24; i++) if (mud[i].t > 0) mud[i].t -= dt;
  if (toastN) { toastT += dt; if (toastT > 2.6f) { for (int i = 0; i + 1 < toastN; i++) toastQ[i] = toastQ[i + 1]; toastN--; toastT = 0; } }
  if (upFlash > 0) upFlash -= dt;
}
static void play_update(u32 pr, float dt) {
  playAcc += dt; if (playAcc >= 1) { playAcc -= 1; SV.playT++; if (SV.playT % 15 == 0) dirty = 1; }
  if (playWheel) { SV.aim = wrap(SV.aim + playWheel * (TAU / 96.f)); }
  if (pr & GW_CENTER) {
    if (SV.mode == MD_ANCHOR) { SV.mode = MD_DRIFT; toast("Anchor up: drifting downriver", PSKY); }
    else { SV.mode = MD_ANCHOR; toast("Anchor down", PSKY); }
    snd(GSND_ANCHOR); dirty = 1; SV.tips |= 2;
  }
  if (pr & GW_PLAY) {
    if (!SV.lv[U_WINCH]) { toast("No winch yet. It comes with upgrades", ORANGE); snd(GSND_DENY); }
    else if (SV.mode == MD_WINCH) { SV.mode = MD_ANCHOR; toast("Winch stopped, anchor down", PSKY); snd(GSND_ANCHOR); }
    else { SV.mode = MD_WINCH; toast("Winching upriver", PSKY); snd(GSND_WINCH); }
    dirty = 1;
  }
  if (pr & GW_LEFT) { scene = SC_PAUSE; sel = 0; snd(GSND_MENU); urgent = 1; return; }
  if (pr & GW_RIGHT) { scene = SC_MAP; snd(GSND_MENU); return; }
  move_update(dt); dig_update(dt); update_logs(dt); buy_upgrades(); update_camera(dt);
  if (SV.playT >= 25 && !(SV.tips & 2)) tip(2, "Centre drops the anchor so you stay put");
  if (bayDelay > 0) { bayDelay -= dt; if (bayDelay <= 0) { scene = SC_ENDING; sel = 0; } }
}

/* ================= drawing the river ================= */
static u8 (*TEX__p)[NMAT][4][64];
#define TEX (*TEX__p)

static u8 (*GTEX__p)[NREACH - 1][64];
#define GTEX (*GTEX__p)
 static int texReady = 0;
static void tx_speck(u8 *t, int c, int n) { for (int i = 0; i < n; i++) t[(int)(rnd() * 64) & 63] = (u8)c; }
static void tx_blob(u8 *t, float cx, float cy, float r, int c, int hi) {
  for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { float dx = x + 0.5f - cx, dy = y + 0.5f - cy; if (dx * dx + dy * dy <= r * r) t[y * 8 + x] = (u8)((hi >= 0 && dx < -r * 0.3f && dy < -r * 0.3f) ? hi : c); }
}
static void build_tex(void) {
  u32 keep = rs; rs = 0x2468ACEu;
  for (int v = 0; v < 4; v++) {
    u8 *t;
    t = TEX[M_SILT][v]; memset(t, DIRT, 64); tx_speck(t, DBROWN, 12); tx_speck(t, BROWN, 6);
    t = TEX[M_SAND][v]; memset(t, SAND, 64); tx_speck(t, TAN, 10); tx_speck(t, PYELLOW, 4); tx_speck(t, DESERT, 3);
    t = TEX[M_GRAVEL][v]; memset(t, TAN, 64); for (int i = 0; i < 9; i++) { int p = (int)(rnd() * 63); int c = i % 3 == 0 ? LGREY : i % 3 == 1 ? RGREY : GREYB; t[p] = (u8)c; if ((p & 7) < 7) t[p + 1] = (u8)c; } tx_speck(t, DBROWN, 4);
    t = TEX[M_CLAY][v]; memset(t, DESERT, 64); { int r0 = (int)(rnd() * 8); for (int x = 0; x < 8; x++) t[((r0 + (x > 4)) & 7) * 8 + x] = ORANGE; } tx_speck(t, BROWN, 5); tx_speck(t, TAN, 4);
    t = TEX[M_COBBLE][v]; memset(t, RDARK, 64); for (int i = 0; i < 3; i++) tx_blob(t, 1.5f + rnd() * 5, 1.5f + rnd() * 5, 1.7f, i ? RGREY : GREYB, LGREY);
    t = TEX[M_HARDPAN][v]; memset(t, BROWN, 64); { int y = (int)(rnd() * 8); for (int x = 0; x < 8; x++) { t[y * 8 + x] = DBROWN; if (rnd() < 0.3f) y = (y + (rnd() < 0.5f ? 1 : 7)) & 7; } } tx_speck(t, TAN, 5); tx_speck(t, DESERT, 3);
    t = TEX[M_TERRACE][v]; memset(t, DGREEN, 64); tx_speck(t, GREEN, 14); tx_speck(t, DESERT, 4); tx_speck(t, LGREEN, 2);
    memcpy(TEX[M_BOULDER][v], TEX[M_TERRACE][v], 64); memcpy(TEX[M_TREE][v], TEX[M_TERRACE][v], 64);
    t = TEX[M_BEDROCK][v]; memset(t, SLATE, 64); { int y = (int)(rnd() * 8); for (int x = 0; x < 8; x++) { t[y * 8 + x] = STEEL; if (rnd() < 0.4f) y = (y + (rnd() < 0.5f ? 1 : 7)) & 7; } } tx_speck(t, NIGHT, 5); tx_speck(t, GREYB, 3);
    t = TEX[M_GATE][v]; memset(t, GREYB, 64);
  }
  for (int k = 0; k < NREACH - 1; k++) {
    u8 *t = GTEX[k];
    switch (k) {
      case 0: memset(t, STEEL, 64); for (int i = 0; i < 3; i++) tx_blob(t, 1.5f + rnd() * 5, 1.5f + rnd() * 5, 2.f, GREYB, LGREY); break;
      case 1: memset(t, DBROWN, 64); for (int y = 1; y < 8; y += 3) for (int x = 0; x < 8; x++) { t[y * 8 + x] = BROWN; t[((y + 1) & 7) * 8 + x] = TAN; } break;
      case 2: memset(t, LGREY, 64); for (int x = 0; x < 8; x++) t[7 * 8 + x] = RGREY; t[0 * 8 + 3] = t[1 * 8 + 3] = t[2 * 8 + 3] = t[4 * 8 + 6] = t[5 * 8 + 6] = t[6 * 8 + 6] = RGREY; t[3 * 8 + 0] = t[3 * 8 + 1] = t[3 * 8 + 2] = t[3 * 8 + 4] = t[3 * 8 + 5] = t[3 * 8 + 7] = RGREY; break;
      case 3: memset(t, RGREY, 64); tx_speck(t, PINK, 8); tx_speck(t, WHITE, 4); tx_speck(t, RDARK, 6); break;
      case 4: memset(t, SLATE, 64); tx_blob(t, 3.5f, 3.5f, 3.4f, GREYB, LGREY); break;
      case 5: memset(t, DRED, 64); tx_speck(t, ORANGE, 8); tx_speck(t, BROWN, 8); tx_speck(t, INK, 3); break;
      default: memset(t, TAN, 64); for (int x = 0; x < 8; x++) { t[3 * 8 + x] = DBROWN; t[7 * 8 + x] = DBROWN; } t[1 * 8 + 1] = t[5 * 8 + 5] = STEEL; break;
    }
  }
  rs = keep; texReady = 1;
}
static void blit8(int sx, int sy, const u8 *t, int flip) {
  for (int y = 0; y < 8; y++) { int yy = sy + y; if (yy < PY || yy >= GW_H) continue; u8 *p = fb + yy * GW_W; const u8 *q = t + (flip & 2 ? 7 - y : y) * 8;
    for (int x = 0; x < 8; x++) { int xx = sx + x; if ((unsigned)xx < GW_W) p[xx] = q[flip & 1 ? 7 - x : x]; } }
}
static float mud_t(int c, int r) { for (int i = 0; i < 24; i++) if (mud[i].t > 0 && mud[i].c == c && mud[i].r == r) return mud[i].t; return 0; }
static void draw_water_cell(int c, int r, int sx, int sy, float d, int wasBank) {
  int base = d < -1.6f ? DBLUE : BLUE, alt = d < -1.6f ? BLUE : DBLUE, lvl = d < -1.6f ? 3 : 2;
  if (wasBank) { base = BLUE; alt = SLATE; lvl = 5; }
  float mt = mud_t(c, r); if (mt > 0) { base = mt > 3.5f ? BROWN : DIRT; alt = BLUE; lvl = mt > 3.5f ? 4 : 10; }
  for (int y = 0; y < 8; y++) { int yy = sy + y; if (yy < PY || yy >= GW_H) continue; const u8 *b = BAYER + (yy & 3) * 4; u8 *p = fb + yy * GW_W;
    for (int x = 0; x < 8; x++) { int xx = sx + x; if ((unsigned)xx < GW_W) p[xx] = (u8)(b[xx & 3] < lvl ? alt : base); } }
  if (!SV.lowfx) { int ph = (int)(T * 1.1f); u32 h = hh(c, r, (u32)ph * 7919u + seed_()); if (h % 13 == 0) { int hx = sx + (int)((h >> 8) & 3), hy = sy + 1 + (int)((h >> 12) & 5); hline(hx, hx + 3, hy, d < -1.6f ? BLUE : SKY); } }
  /* foam where water meets a bank */
  if (tile(c, r - 1) != M_WATER) for (int x = 0; x < 8; x += 2) pset(sx + x + (r & 1), sy, PSKY);
  if (tile(c, r + 1) != M_WATER) for (int x = 0; x < 8; x += 2) pset(sx + x + (r & 1), sy + 7, PSKY);
  if (tile(c - 1, r) != M_WATER) for (int y = 0; y < 8; y += 2) pset(sx, sy + y, PSKY);
  if (tile(c + 1, r) != M_WATER) for (int y = 1; y < 8; y += 2) pset(sx + 7, sy + y, PSKY);
}
static void draw_cell(int c, int r, int sx, int sy) {
  int m = tile(c, r);
  if (m == M_WATER || m == M_CHEST) { float d = bank_d(c, r); draw_water_cell(c, r, sx, sy, d, d > 0 || (dug_get(c, r) && mat_gen(c, r) != M_WATER && mat_gen(c, r) != M_CHEST)); return; }
  u32 h = hh(c, r, 99);
  if (m == M_GATE) { int k = gate_kind_at(c); blit8(sx, sy, GTEX[k < 0 ? 0 : k], (int)(h & 1)); }
  else blit8(sx, sy, TEX[m][h & 3], (int)((h >> 2) & 3));
  int e = (m == M_BEDROCK || m == M_GATE) ? INK : m >= M_TERRACE ? DBROWN : DBROWN;
  if (tile(c, r - 1) == M_WATER) hline(sx, sx + 7, sy, e);
  if (tile(c, r + 1) == M_WATER) hline(sx, sx + 7, sy + 7, e);
  if (tile(c - 1, r) == M_WATER) for (int y = 0; y < 8; y++) pset(sx, sy + y, e);
  if (tile(c + 1, r) == M_WATER) for (int y = 0; y < 8; y++) pset(sx + 7, sy + y, e);
}
static void draw_overlays(int c, int r, int sx, int sy) {
  int m = tile(c, r); int cx = sx + 4, cy = sy + 4;
  if (m == M_TREE) { circf(cx, cy + 1, 6, INK); circf(cx, cy, 6, DGREEN); circf(cx - 1, cy - 1, 4, GREEN); circf(cx - 2, cy - 2, 2, LGREEN); return; }
  if (m == M_BOULDER) { circf(cx, cy, 4, RDARK); circf(cx, cy - 1, 3, GREYB); pset(cx - 1, cy - 2, LGREY); pset(cx - 2, cy - 2, LGREY); return; }
  if (m == M_CHEST) { rectf(cx - 3, cy - 2, 7, 5, DBROWN); hline(cx - 3, cx + 3, cy - 1, (int)(T * 2 + c) & 1 ? YELLOW : ORANGE); pset(cx, cy, YELLOW); dot50(cx - 3, cy - 2, 7, 5, DBLUE); return; }
  if (glint(c, r, m)) {
    u32 h = hh(c, r, 5); int gx = sx + 1 + (int)(h & 3) * 2, gy = sy + 1 + (int)((h >> 3) & 3) * 2, ph = ((int)(T * 2.5f) + (int)(h >> 9)) & 3;
    if (SV.lowfx) ph = 1;
    pset(gx, gy, YELLOW); if (ph == 0) { pset(gx - 1, gy, WHITE); pset(gx + 1, gy, WHITE); pset(gx, gy - 1, WHITE); pset(gx, gy + 1, WHITE); }
    pset(gx + 3, gy + 2, PYELLOW);
  }
}
static void draw_river(void) {
  int c0 = (int)floor_(camX / TS) - 1, ox = (int)camX;
  for (int c = c0; c < c0 + GW_W / TS + 3; c++) { if (c < 0 || c >= NCOL) { rectf(c * TS - ox, PY, TS, ROWS * TS, SLATE); continue; } for (int r = 0; r < ROWS; r++) draw_cell(c, r, c * TS - ox, PY + r * TS); }
  for (int c = c0; c < c0 + GW_W / TS + 3; c++) if (c >= 0 && c < NCOL) for (int r = 0; r < ROWS; r++) draw_overlays(c, r, c * TS - ox, PY + r * TS);
}
static void draw_log(int x, int y) { rectf(x - 7, y - 2, 14, 5, BROWN); hline(x - 7, x + 6, y - 2, TAN); hline(x - 7, x + 6, y + 2, DBROWN); rectf(x + 5, y - 2, 2, 5, TAN); pset(x + 6, y, DBROWN); pset(x - 3, y - 2, DBROWN); hline(x - 8, x - 6, y + 3, PSKY); }

/* the dredge, seen from above, bow pointing downriver (right) */
static void draw_boom(int px, int py) {
  float ca = cos_(boomA), sa = sin_(boomA), L = boomLen; if (L < 12) L = 12;
  int ex = px + (int)(ca * L), ey = py + (int)(sa * L); float nx = -sa * 2.f, ny = ca * 2.f;
  line(px + (int)nx, py + (int)ny, ex + (int)nx, ey + (int)ny, GREYB);
  line(px - (int)nx, py - (int)ny, ex - (int)nx, ey - (int)ny, GREYB);
  line(px, py, ex, ey, SLATE);
  int loaded = hitKind == 1 && !tooHard ? MATCOL[hitM] : -1;
  float off = T * chain_speed() * 9.f; off -= 6 * floor_(off / 6);
  for (float t = off + 6; t < L - 2; t += 6) {
    int ax = px + (int)(ca * t + nx * 1.4f), ay = py + (int)(sa * t + ny * 1.4f); rectf(ax, ay, 2, 2, RDARK);
    float u = L - t; int bx = px + (int)(ca * u - nx * 1.4f), by = py + (int)(sa * u - ny * 1.4f); rectf(bx, by, 2, 2, loaded >= 0 ? loaded : RDARK); if (loaded >= 0) pset(bx, by, INK);
  }
  circf(ex, ey, 3, RDARK); circf(ex, ey, 2, (int)(T * 8) & 1 ? STEEL : GREYB);
  if (hitKind == 0) { pset(ex, ey, PSKY); ello(ex, ey, 5 + ((int)(T * 4) & 1), 3, SKY); }
}
static void draw_dredge(void) {
  int sx = (int)(SV.x - camX), sy = PY + (int)dredge_y();
  /* stacker and tailings out the back */
  int st = sx - 26;
  ellf(st - 22, sy + 1, 7, 6, RDARK); ellf(st - 22, sy, 6, 5, RGREY); ellf(st - 23, sy - 1, 3, 2, LGREY);
  rectf(st - 20, sy - 2, 21, 4, STEEL); hline(st - 20, st, sy - 2, LGREY); hline(st - 20, st, sy + 1, SLATE);
  { float o = T * 14; o -= 5 * floor_(o / 5); for (float t = o; t < 20; t += 5) pset(st - (int)t, sy - 1, TAN); }
  if (!SV.lowfx && ((int)(T * 6) & 1)) pset(st - 21, sy + 3, PSKY);
  /* winch cable */
  if (SV.mode == MD_WINCH) for (int x = st - 30; x > 0; x -= 3) { int yy = sy - 12; pset(x, yy, LGREY); pset(x - 1, yy, GREYB); }
  if (SV.mode == MD_WINCH) line(st, sy - 12, st - 30, sy - 12, LGREY);
  /* hull */
  rectf(sx - 26, sy - 17, 48, 34, RDARK);
  rectf(sx - 25, sy - 16, 46, 32, BROWN);
  for (int j = 0; j < 8; j++) hline(sx - 25, sx + 20, sy - 16 + j * 4, DBROWN);
  for (int j = 0; j < 4; j++) { pset(sx - 26, sy - 17, NIGHT); }
  pset(sx - 26, sy - 17, DBLUE); pset(sx + 21, sy - 17, DBLUE); pset(sx - 26, sy + 16, DBLUE); pset(sx + 21, sy + 16, DBLUE);
  rectf(sx + 12, sy - 4, 10, 8, DBLUE); hline(sx + 12, sx + 21, sy - 5, INK); hline(sx + 12, sx + 21, sy + 4, INK);
  /* spuds when anchored */
  if (SV.mode == MD_ANCHOR) { circf(sx - 28, sy - 13, 2, INK); circf(sx - 28, sy + 13, 2, INK); pset(sx - 28, sy - 14, LGREY); pset(sx - 28, sy + 12, LGREY);
    if (!SV.lowfx) { int rr = 4 + ((int)(T * 3) % 3); ello(sx - 28, sy - 13, rr, rr / 2 + 1, SKY); ello(sx - 28, sy + 13, rr, rr / 2 + 1, SKY); } }
  /* wake when moving */
  if (SV.mode != MD_ANCHOR && !blocked && !SV.lowfx) { int w = (int)(T * 5) & 3; for (int i = 0; i < 3; i++) { pset(sx - 30 - i * 5 - w, sy - 18 - i, PSKY); pset(sx - 30 - i * 5 - w, sy + 18 + i, PSKY); } }
  /* boom under the house */
  draw_boom(sx + 4, sy);
  /* house roof */
  rectf(sx - 21, sy - 12, 24, 24, INK);
  rectf(sx - 20, sy - 11, 22, 11, GREYB); rectf(sx - 20, sy, 22, 11, STEEL);
  for (int x = sx - 18; x < sx + 2; x += 3) { pset(x, sy - 6, STEEL); pset(x + 1, sy + 5, SLATE); }
  hline(sx - 20, sx + 1, sy - 1, LGREY); hline(sx - 20, sx + 1, sy, LGREY);
  rectf(sx - 14, sy - 9, 3, 4, RDARK); /* stovepipe */
  /* gantry A-frame */
  line(sx + 6, sy - 15, sx + 12, sy - 1, TAN); line(sx + 6, sy + 15, sx + 12, sy + 1, TAN);
  line(sx + 7, sy - 15, sx + 13, sy - 1, DBROWN); line(sx + 7, sy + 15, sx + 13, sy + 1, DBROWN);
  circf(sx + 12, sy, 2, GREYB); pset(sx + 12, sy, LGREY);
  /* Mossy the beaver on deck */
  { int bx = sx - 2 + (int)(nz(T * 0.4f) * 6), by = sy + 13; rectf(bx, by, 4, 3, DBROWN); pset(bx + 4, by + 1, DBROWN); pset(bx + 3, by, TAN); rectf(bx - 3, by + 1, 3, 2, NIGHT); pset(bx + 1, by - 1, YELLOW); }
  /* smoke */
  if (!SV.lowfx) for (int i = 0; i < 3; i++) { float t = T * 0.8f + i / 3.f; t -= floor_(t); int px = sx - 13 - (int)(t * 16), py = sy - 10 - (int)(t * 10); if (py > PY + 1) circf(px, py, 1 + (int)(t * 2), t < 0.5f ? LGREY : GREYB); }
}
static void draw_target(void) {
  if (hitKind != 1 || digC < 0) return;
  int sx = digC * TS - (int)camX, sy = PY + digR * TS;
  if (tooHard) { if ((int)(T * 4) & 1) { line(sx + 1, sy + 1, sx + 6, sy + 6, RED); line(sx + 6, sy + 1, sx + 1, sy + 6, RED); } recto(sx, sy, 8, 8, RED); return; }
  recto(sx - 1, sy - 1, 10, 10, (int)(T * 6) & 1 ? YELLOW : PYELLOW);
  float f = digP / cell_hp(hardness(hitM, digC)); if (f > 0.3f) line(sx + 1, sy + 3, sx + 4, sy + 5, INK); if (f > 0.6f) line(sx + 4, sy + 5, sx + 7, sy + 2, INK); if (f > 0.85f) line(sx + 3, sy + 1, sx + 4, sy + 7, INK);
}
static void draw_fx(void) {
  int ox = (int)camX;
  for (int i = 0; i < 40; i++) if (pt[i].t > 0) { int x = (int)pt[i].x - ox, y = PY + (int)pt[i].y; if (y >= PY) pset(x, y, pt[i].c); }
  for (int i = 0; i < 8; i++) if (fl[i].t > 0) { int x = (int)fl[i].x - ox, y = PY + (int)fl[i].y - 6; if (y >= PY) textc(x, y, fl[i].s, fl[i].c, 1, 1); }
}
static void draw_toast(void) {
  if (!toastN) return;
  const Toast *t = &toastQ[0]; char L[3][44]; int n = wrapt(t->s, 37, L, 3), w = 0;
  for (int i = 0; i < n; i++) { int k = tw(L[i], 1); if (k > w) w = k; }
  w += 16; int h = 6 + 12 * n, x = (GW_W - w) / 2, y = PY + 6;
  rectf(x, y, w, h, INK); recto(x, y, w, h, t->c); for (int i = 0; i < n; i++) textc(GW_W / 2, y + 4 + 12 * i, L[i], t->c, 1, 0);
}
/* top bar: money, resources, mode, and the bar that fills toward the next upgrade */
static void icon_res(int r, int x, int y) {
  if (r == R_IRON) { rectf(x, y + 5, 9, 4, GREYB); rectf(x + 2, y + 2, 5, 3, STEEL); hline(x + 2, x + 6, y + 2, LGREY); pset(x + 1, y + 5, LGREY); hline(x, x + 8, y + 9, INK); }
  else if (r == R_WOOD) { rectf(x, y + 3, 9, 5, BROWN); hline(x, x + 8, y + 3, TAN); hline(x, x + 8, y + 7, DBROWN); rectf(x + 7, y + 3, 2, 5, TAN); pset(x + 8, y + 5, DBROWN); }
  else { trif(x + 4, y + 1, x, y + 5, x + 8, y + 5, PINK); trif(x, y + 5, x + 8, y + 5, x + 4, y + 10, RED); pset(x + 3, y + 3, WHITE); }
}
static void sshort(char *b, u32 v) { if (v < 10000) sputu(b, v); else if (v < 1000000) { sputu(b, v / 1000); scat(b, "K"); } else { sputu(b, v / 1000000); scat(b, "M"); } }
static void draw_hud(void) {
  rectf(0, 0, GW_W, PY, NIGHT);
  char b[48] = ""; smoney(b, SV.money); texts(4, 3, b, YELLOW, 1);
  int x = 8 + tw(b, 1) + 10;
  for (int r = 0; r < NRES; r++) { icon_res(r, x, 2); char n[12] = ""; sshort(n, SV.res[r]); texts(x + 12, 3, n, LGREY, 1); x += 12 + tw(n, 1) + 10; }
  const char *md = SV.mode == MD_ANCHOR ? "ANCHOR" : SV.mode == MD_WINCH ? "WINCH" : "DRIFT";
  int mc = SV.mode == MD_ANCHOR ? ORANGE : SV.mode == MD_WINCH ? CYAN : LGREEN, mw = tw(md, 1);
  if (x < GW_W - mw - 6) texts(GW_W - mw - 4, 3, md, mc, 1);
  /* upgrade bar */
  int lack; float f = up_frac(&lack); int bx = 2, by = 16, bw = GW_W - 4, bh = 13;
  rectf(bx, by, bw, bh, INK); recto(bx, by, bw, bh, upFlash > 0 && ((int)(upFlash * 8) & 1) ? YELLOW : SLATE);
  int fw = (int)((bw - 2) * f); rectf(bx + 1, by + 1, fw, bh - 2, f >= 1 ? LGREEN : DGREEN); hline(bx + 1, bx + fw, by + 1, f >= 1 ? PYELLOW : GREEN);
  Cost k = next_cost(); int t = next_track(); char nm[32]; up_name(nm, t, t == U_WINCH ? SV.lv[t] + 1 : SV.lv[t] + 1);
  b[0] = 0; scat(b, nm); scat(b, "  ");
  if (lack == 3) { smoney(b, k.money - SV.money); scat(b, " to go"); }
  else if (lack >= 0) { sputu(b, k.res[lack] - SV.res[lack]); scat(b, " "); scat(b, RESN[lack]); scat(b, " to go"); }
  else scat(b, "ready");
  if (tw(b, 1) > bw - 6) { b[0] = 0; scat(b, nm); }
  textc(GW_W / 2, by + 1, b, WHITE, 1, 1);
  /* river progress */
  hline(0, GW_W - 1, 30, DBLUE); hline(0, GW_W - 1, 31, INK);
  int px = (int)(SV.x / TS * GW_W / NCOL); hline(0, px, 30, CYAN);
  for (int g = 0; g < NREACH - 1; g++) { int gx = GATE_C(g) * GW_W / NCOL; pset(gx, 30, g < SV.gate ? LGREEN : RED); pset(gx, 31, g < SV.gate ? LGREEN : RED); }
  pset(px, 31, YELLOW); pset(px - 1, 31, YELLOW); pset(px + 1, 31, YELLOW);
}
static void draw_play(void) {
  if (!texReady) build_tex();
  draw_river();
  int ox = (int)camX; for (int i = 0; i < 3; i++) if (logs[i].on) draw_log((int)logs[i].x - ox, PY + (int)logs[i].y);
  draw_dredge(); draw_target(); draw_fx(); draw_toast(); draw_hud();
}

/* ================= screens ================= */
static void dim(void) { dot50(0, PY, GW_W, GW_H - PY, INK); }
static void panel(int x, int y, int w, int h, int edge) { rectf(x, y, w, h, NIGHT); recto(x, y, w, h, edge); recto(x + 1, y + 1, w - 2, h - 2, INK); }
static void title_art(int wy) {
  for (int y = 0; y < wy; y++) ditherh(0, GW_W - 1, y, PSKY, SKY, y * 16 / wy);
  for (int x = 0; x < GW_W; x++) { int h = wy - 30 - (int)(nz(x * 0.02f + 3) * 18) - 10; for (int y = h; y < wy; y++) pset(x, y, y < h + 2 ? LGREEN : (x + y) & 7 ? GREEN : DGREEN); }
  for (int x = 0; x < GW_W; x++) { int h = wy - 8 - (int)(nz(x * 0.05f) * 5); for (int y = h; y < wy; y++) pset(x, y, DESERT); }
  for (int y = wy; y < GW_H; y++) ditherh(0, GW_W - 1, y, BLUE, DBLUE, (y - wy) / 4);
  for (int i = 0; i < 14; i++) { int x = (int)(hf(i, 1, 3) * GW_W + T * 6) % GW_W, y = wy + 4 + (int)(hf(i, 2, 3) * (GW_H - wy - 8)); hline(x, x + 5, y, SKY); }
  /* tailings stacker and pile */
  ellf(34, wy + 2, 30, 16, RDARK); ellf(34, wy, 28, 14, RGREY); ellf(28, wy - 6, 12, 6, LGREY);
  line(100, wy - 18, 40, wy - 44, STEEL); line(100, wy - 16, 40, wy - 42, STEEL); line(100, wy - 17, 40, wy - 43, GREYB);
  { float o = T * 20; o -= 8 * floor_(o / 8); for (float t = o; t < 60; t += 8) pset(100 - (int)t, wy - 18 - (int)(t * 26 / 60), TAN); }
  /* hull */
  rectf(84, wy - 12, 160, 16, RDARK); rectf(84, wy - 12, 160, 3, BROWN); for (int x = 90; x < 244; x += 12) rectf(x, wy - 7, 2, 2, INK);
  /* house */
  rectf(104, wy - 54, 76, 42, BROWN); for (int x = 106; x < 180; x += 5) for (int y = wy - 54; y < wy - 12; y++) pset(x, y, DBROWN);
  trif(98, wy - 54, 142, wy - 74, 186, wy - 54, GREYB); hline(98, 186, wy - 54, STEEL); line(142, wy - 74, 186, wy - 54, LGREY);
  rectf(116, wy - 44, 10, 8, PYELLOW); recto(116, wy - 44, 10, 8, DBROWN); rectf(150, wy - 44, 10, 8, PYELLOW); recto(150, wy - 44, 10, 8, DBROWN);
  rectf(132, wy - 32, 10, 20, DBROWN); rectf(120, wy - 82, 5, 12, RDARK);
  for (int i = 0; i < 3; i++) { float t = T * 0.5f + i / 3.f; t -= floor_(t); circf(122 - (int)(t * 30), wy - 86 - (int)(t * 30), 2 + (int)(t * 4), LGREY); }
  /* gantry */
  line(186, wy - 12, 212, wy - 96, TAN); line(187, wy - 12, 213, wy - 96, TAN); line(236, wy - 12, 214, wy - 96, TAN); line(237, wy - 12, 215, wy - 96, TAN);
  line(196, wy - 50, 228, wy - 50, DBROWN); circf(213, wy - 96, 6, RDARK); circf(213, wy - 96, 4, GREYB); pset(213, wy - 96, LGREY);
  /* bucket ladder into the river */
  for (int k = -1; k <= 1; k++) line(213 + k, wy - 92, 278 + k, wy + 30, STEEL);
  { float o = T * 10; o -= 9 * floor_(o / 9); for (float t = o; t < 138; t += 9) { int x = 213 + (int)(t * 65 / 138), y = wy - 92 + (int)(t * 122 / 138); if (y < wy) { rectf(x + 2, y - 1, 5, 4, RDARK); pset(x + 3, y - 1, DIRT); } } }
  ellf(276, wy + 2, 14, 3, PSKY);
  /* Mossy the beaver at the rail */
  rectf(196, wy - 20, 7, 8, DBROWN); rectf(197, wy - 25, 5, 5, BROWN); pset(198, wy - 24, INK); pset(200, wy - 24, INK); rectf(196, wy - 27, 7, 2, ORANGE); rectf(190, wy - 15, 6, 3, NIGHT);
}
static int titleSel = 0;
static void draw_title(void) {
  title_art(176);
  texts(GW_W / 2 - tw("GOLDWAKE", 3) / 2, 10, "GOLDWAKE", YELLOW, 3);
  textc(GW_W / 2, 46, "A river gold dredge", NIGHT, 1, 0);
  const char *it[2] = { SV.started ? "Continue" : "Start", "New river" }; int n = SV.started ? 2 : 1;
  for (int i = 0; i < n; i++) { int y = 192 + i * 18; if (i == titleSel) { rectf(96, y - 3, 128, 17, INK); recto(96, y - 3, 128, 17, YELLOW); } textc(GW_W / 2, y, it[i], i == titleSel ? YELLOW : WHITE, 1, 1); }
}
static void new_river(int keepSeason);
static void scene_title(u32 pr) {
  int n = SV.started ? 2 : 1; if (nav) { titleSel = (titleSel + nav + 8) % n; snd(GSND_MENU); }
  draw_title();
  if (pr & (GW_PLAY | GW_CENTER)) {
    snd(GSND_MENU);
    if (titleSel == 1) { scene = SC_CONFIRM; confirmFor = SC_TITLE; return; }
    if (!SV.started) { SV.started = 1; dirty = 1; scene = SC_STORY; storyPage = 0; } else { snap_camera(); boomA = SV.aim; scene = SC_PLAY; }
  }
}
static const char *STORY[3] = {
  "Aunt Wren left Mossy the beaver her old bucket dredge, the Patience, and a note: the Amberlee runs gold all the way to the sea.",
  "The Patience digs on her own. Spin the wheel to swing the bucket line onto the banks. Soft mud by the water is all her tin scoops can take at first.",
  "Gold pays for better gear, and the upgrades fit themselves. Float down past the rock bars and log jams, and bring the Patience to Saltmouth Bay." };
static void scene_story(u32 pr) {
  title_art(176); panel(14, 52, 292, 112, TAN);
  char hdr[16] = ""; sputi(hdr, storyPage + 1, 0); scat(hdr, " / 3"); textr(298, 58, hdr, GREYB, 1);
  textw(26, 72, STORY[storyPage], WHITE, 34);
  textc(GW_W / 2, 146, "Centre: next", PYELLOW, 1, 0);
  if (pr & (GW_PLAY | GW_CENTER)) { snd(GSND_MENU); if (++storyPage >= 3) { scene = SC_PLAY; snap_camera(); boomA = SV.aim; toast("Spin the wheel to aim the buckets", PYELLOW); SV.tips |= 1; dirty = 1; } }
  if (pr & GW_LEFT) { if (storyPage) storyPage--; else scene = SC_TITLE; snd(GSND_MENU); }
}
#define NPAUSE 8
static void draw_pause(void) {
  draw_play(); dim(); panel(40, 40, 240, 188, TAN); textc(GW_W / 2, 48, "PAUSED", YELLOW, 1, 1);
  const char *it[NPAUSE] = { "Resume", "River map", "Upgrades", "How to play", "Stats", SV.mute ? "Sound: off" : "Sound: on", SV.lowfx ? "Fewer effects: on" : "Fewer effects: off", "New river" };
  for (int i = 0; i < NPAUSE; i++) { int y = 68 + i * 19; if (i == sel) { rectf(52, y - 3, 216, 17, INK); recto(52, y - 3, 216, 17, YELLOW); } textc(GW_W / 2, y, it[i], i == sel ? YELLOW : WHITE, 1, 0); }
}
static void scene_pause(u32 pr) {
  if (nav) { sel = (sel + nav + NPAUSE * 4) % NPAUSE; snd(GSND_MENU); }
  if (pr & GW_LEFT) { scene = SC_PLAY; snd(GSND_MENU); return; }
  if (pr & (GW_PLAY | GW_CENTER)) {
    snd(GSND_MENU);
    switch (sel) {
      case 0: scene = SC_PLAY; break; case 1: scene = SC_MAP; break; case 2: scene = SC_UPG; break; case 3: scene = SC_HELP; break; case 4: scene = SC_STATS; break;
      case 5: SV.mute ^= 1; dirty = 1; break; case 6: SV.lowfx ^= 1; dirty = 1; break; default: scene = SC_CONFIRM; confirmFor = SC_PAUSE; break;
    }
  }
}
static int mapFrom = SC_PLAY;
static void draw_map(void) {
  rectf(0, 0, GW_W, GW_H, NIGHT); textc(GW_W / 2, 6, "THE AMBERLEE", YELLOW, 1, 1);
  int y0 = 24; rectf(8, y0, 304, 80, DGREEN); recto(8, y0, 304, 80, INK);
  for (int x = 0; x < 300; x++) { int c = x * NCOL / 300; float cy, hw; col_shape(c, &cy, &hw); int a = y0 + 2 + (int)((cy - hw) * 3), b = y0 + 2 + (int)((cy + hw) * 3); for (int y = a; y <= b; y++) pset(10 + x, y, (y - a < 1 || b - y < 1) ? SAND : BLUE); }
  for (int g = 0; g < NREACH - 1; g++) { int gx = 10 + GATE_C(g) * 300 / NCOL; for (int y = y0 + 4; y < y0 + 76; y += 2) pset(gx, y, g < SV.gate ? LGREEN : RED); }
  int px = 10 + (int)(SV.x / TS * 300 / NCOL), py = y0 + 2 + (int)(dredge_y() / TS * 3); circf(px, py, 3, INK); circf(px, py, 2, YELLOW);
  rectf(GW_W - 18, y0 + 20, 8, 40, PSKY); text(GW_W - 40, y0 + 64, "SEA", PSKY, 1);
  int k = reach_of(dredge_col()); char b[48] = "Reach "; sputi(b, k + 1, 0); scat(b, " of 8: "); scat(b, RE[k].name); text(10, 114, b, WHITE, 1);
  if (SV.gate < NREACH - 1) {
    int g = SV.gate; b[0] = 0; scat(b, "Next: "); scat(b, RE[g].gate); scat(b, " in "); sputi(b, maxi(0, (GATE_C(g) - dredge_col()) * 2), 1); scat(b, " m"); text(10, 132, b, ORANGE, 1);
    b[0] = 0; if (bucket_power() >= g + 3) scat(b, "Your buckets can cut it"); else { scat(b, "Needs "); scat(b, BUCKETN[g + 1]); } text(10, 148, b, bucket_power() >= g + 3 ? LGREEN : PINK, 1);
  } else { b[0] = 0; scat(b, SV.bay ? "You reached Saltmouth Bay" : "Saltmouth Bay in "); if (!SV.bay) { sputi(b, maxi(0, (BAY_C + 14 - dredge_col()) * 2), 1); scat(b, " m"); } text(10, 132, b, LGREEN, 1); }
  b[0] = 0; scat(b, "Buckets dig: "); scat(b, MATN[bucket_power() <= 9 ? bucket_power() : 9]); scat(b, " and softer"); text(10, 170, b, LGREY, 1);
  b[0] = 0; scat(b, "Boom reach: "); sputi(b, (i32)boom_r() / TS * 2, 0); scat(b, " m"); text(10, 186, b, LGREY, 1);
  textc(GW_W / 2, 220, "Any button: back", GREYB, 1, 0);
}
static void list_line(int y, const char *a, const char *b, int c) { text(16, y, a, GREYB, 1); text(120, y, b, c, 1); }
static void draw_upg(void) {
  rectf(0, 0, GW_W, GW_H, NIGHT); textc(GW_W / 2, 6, "THE PATIENCE", YELLOW, 1, 1);
  char b[48]; int y = 28;
  b[0] = 0; scat(b, BUCKETN[SV.lv[U_BUCKET]]); list_line(y, "Buckets", b, WHITE); y += 14;
  b[0] = 0; scat(b, "digs "); scat(b, MATN[bucket_power() <= 9 ? bucket_power() : 9]); scat(b, " and softer"); text(120, y, b, LGREY, 1); y += 16;
  b[0] = 0; up_name(b, U_BOOM, SV.lv[U_BOOM]); scat(b, ", "); sputi(b, (i32)boom_r() / TS * 2, 0); scat(b, " m"); list_line(y, "Boom", b, WHITE); y += 16;
  b[0] = 0; up_name(b, U_CHAIN, SV.lv[U_CHAIN]); list_line(y, "Chain", b, WHITE); y += 16;
  b[0] = 0; up_name(b, U_TROMMEL, SV.lv[U_TROMMEL]); scat(b, ", +"); sputi(b, SV.lv[U_TROMMEL] * 30, 0); scat(b, "% gold"); list_line(y, "Trommel", b, WHITE); y += 16;
  b[0] = 0; up_name(b, U_WINCH, SV.lv[U_WINCH]); list_line(y, "Winch", b, SV.lv[U_WINCH] ? WHITE : GREYB); y += 22;
  text(16, y, "Coming next:", PYELLOW, 1); y += 16;
  int lv[NU]; for (int i = 0; i < NU; i++) lv[i] = SV.lv[i];
  for (int i = 0; i < 4; i++) {
    int s = SV.step + i, t = s < NPATH ? PATH[s] : (s - NPATH) & 1 ? U_TROMMEL : U_CHAIN; lv[t]++;
    b[0] = 0; up_name(b, t, t == U_WINCH ? lv[t] : lv[t]); text(24, y, b, i ? LGREY : WHITE, 1);
    if (i == 0) { Cost k = next_cost(); char c[40] = ""; smoney(c, k.money); for (int r = 0; r < NRES; r++) if (k.res[r]) { scat(c, " "); sputu(c, k.res[r]); scat(c, r == R_IRON ? " FE" : r == R_WOOD ? " WD" : " GM"); } textr(304, y, c, YELLOW, 1); }
    y += 14;
  }
  textc(GW_W / 2, 224, "Any button: back", GREYB, 1, 0);
}
static void draw_help(void) {
  rectf(0, 0, GW_W, GW_H, NIGHT); textc(GW_W / 2, 6, "HOW TO PLAY", YELLOW, 1, 1);
  int y = 26;
  y = textw(10, y, "Spin the wheel: swing the bucket line. It always digs the first ground it touches.", WHITE, 38) + 4;
  y = textw(10, y, "Centre: anchor down or up. Up, the river carries you down slowly.", WHITE, 38) + 4;
  y = textw(10, y, "Play: winch back upriver, once the winch is built.", WHITE, 38) + 4;
  y = textw(10, y, "Upgrades fit themselves. The top bar shows what is next.", LGREEN, 38) + 4;
  y = textw(10, y, "Sparkles are rich spots. Grab logs for timber. Trees give timber too.", PYELLOW, 38) + 4;
  textw(10, y, "Back: pause.  Forward: river map.", LGREY, 38);
}
static void tstr(char *b, u32 s) { sputu(b, s / 3600); scat(b, "h "); u32 m = (s / 60) % 60; if (m < 10) scat(b, "0"); sputu(b, m); scat(b, "m"); }
static void draw_stats(void) {
  rectf(0, 0, GW_W, GW_H, NIGHT); textc(GW_W / 2, 6, "STATS", YELLOW, 1, 1);
  char b[40]; int y = 30;
  b[0] = 0; tstr(b, SV.playT); list_line(y, "Time", b, WHITE); y += 18;
  b[0] = 0; smoney(b, SV.earned); list_line(y, "Gold found", b, YELLOW); y += 18;
  b[0] = 0; sputu(b, SV.cells); list_line(y, "Ground dug", b, WHITE); y += 18;
  b[0] = 0; sputu(b, SV.chests); list_line(y, "Chests", b, WHITE); y += 18;
  b[0] = 0; sputu(b, SV.logs); list_line(y, "Logs caught", b, WHITE); y += 18;
  b[0] = 0; sputu(b, SV.step); list_line(y, "Upgrades", b, WHITE); y += 18;
  b[0] = 0; sputi(b, SV.season + 1, 0); scat(b, " (+"); sputi(b, SV.season * 25, 0); scat(b, "% gold)"); list_line(y, "River", b, WHITE); y += 18;
  b[0] = 0; if (SV.best) tstr(b, SV.best); else scat(b, "not yet"); list_line(y, "Best to bay", b, WHITE);
  textc(GW_W / 2, 224, "Any button: back", GREYB, 1, 0);
}
static void draw_ending(void) {
  draw_play(); dim(); panel(20, 44, 280, 180, YELLOW);
  textc(GW_W / 2, 52, "SALTMOUTH BAY!", YELLOW, 2, 1);
  textwc(GW_W / 2, 82, "Mossy brought the Patience all the way down the Amberlee to the sea.", WHITE, 32, 0);
  char b[40] = "Time "; tstr(b, SV.bayT); textc(GW_W / 2, 124, b, LGREY, 1, 0);
  b[0] = 0; scat(b, "Gold found "); smoney(b, SV.earned); textc(GW_W / 2, 138, b, YELLOW, 1, 0);
  const char *it[2] = { "Keep dredging", "New river: +25% gold" };
  for (int i = 0; i < 2; i++) { int y = 166 + i * 22; if (i == sel) { rectf(44, y - 3, 232, 17, INK); recto(44, y - 3, 232, 17, YELLOW); } textc(GW_W / 2, y, it[i], i == sel ? YELLOW : WHITE, 1, 0); }
}
static void scene_ending(u32 pr) {
  if (nav) { sel = (sel + nav + 8) & 1; snd(GSND_MENU); }
  if (pr & (GW_PLAY | GW_CENTER)) { snd(GSND_MENU); if (sel == 0) { scene = SC_PLAY; toast("The delta is full of soft islands", PSKY); } else new_river(1); }
}
static void draw_confirm(void) {
  if (confirmFor == SC_TITLE) title_art(176); else { draw_play(); dim(); }
  panel(30, 70, 260, 110, ORANGE); textc(GW_W / 2, 80, "START A NEW RIVER?", ORANGE, 1, 1);
  textwc(GW_W / 2, 100, SV.started ? "Your dredge and upgrades start over. Each new river pays 25% more gold." : "A fresh river.", WHITE, 30, 0);
  textc(GW_W / 2, 152, "Play: yes    Back: no", PYELLOW, 1, 0);
}
static void scene_confirm(u32 pr) {
  if (pr & (GW_PLAY | GW_CENTER)) { snd(GSND_MENU); new_river(SV.started && SV.step > 0); return; }
  if (pr & GW_LEFT) { scene = confirmFor; snd(GSND_MENU); }
}

/* ================= saving and new rivers ================= */
static void clear_runtime(void) {
  memset(pt, 0, sizeof pt); memset(fl, 0, sizeof fl); memset(logs, 0, sizeof logs); memset(mud, 0, sizeof mud); toastN = 0;
  digC = prevC = -1; digP = prevP = 0; trickle = 0; hardMsgT = 0; logT = 6; blockT = 0; bayDelay = 0; boomA = SV.aim; boomLen = 40;
}
static void fresh_save(u32 seed, u16 season, u8 mute, u8 lowfx, u32 best) {
  memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.seed = seed | 1u; SV.season = season; SV.mute = mute; SV.lowfx = lowfx; SV.best = best;
  SV.x = 6 * TS; SV.aim = -PI * 0.5f; SV.mode = MD_DRIFT; dirty = 1;
}
static void new_river(int nextSeason) {
  u16 se = (u16)(SV.season + (nextSeason ? 1 : 0)); u8 mu = SV.mute, lo = SV.lowfx; u32 be = SV.best;
  u32 s = hh((i32)SV.seed, (i32)SV.playT, 0xBEEF) ^ (u32)(rnd() * 4294967040.f);
  fresh_save(s, se, mu, lo, be); clear_runtime(); SV.started = 1; snap_camera(); urgent = 1;
  scene = SC_STORY; storyPage = 0; if (se) { scene = SC_PLAY; toast("A new river! Gold is worth more here", PYELLOW); }
}

/* ================= public API ================= */
void gw_init(uint32_t seed) {
  rs = seed | 1u; wheelAcc = 0;
  fresh_save(seed * 2654435761u + 7u, 0, 0, 0, 0); clear_runtime(); snap_camera();
  for (int i = 0; i < 32; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
  scene = SC_TITLE; titleSel = 0;
}
void gw_wheel(int ticks) { wheelAcc += ticks; }
void gw_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { playWheel = wh; menuAcc = 0; nav = 0; } else { playWheel = 0; menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; }
  fx_update(dt);
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_STORY: scene_story(pr); break;
    case SC_PLAY: play_update(pr, dt); if (scene == SC_PLAY) { if (!noDraw) draw_play(); } else if (scene == SC_PAUSE) draw_pause(); else if (scene == SC_MAP) draw_map(); else if (scene == SC_ENDING) draw_ending(); break;
    case SC_PAUSE: scene_pause(pr); if (scene == SC_PAUSE) draw_pause(); else if (scene == SC_PLAY) draw_play(); else if (scene == SC_MAP) draw_map(); else if (scene == SC_UPG) draw_upg(); else if (scene == SC_HELP) draw_help(); else if (scene == SC_STATS) draw_stats(); else if (scene == SC_CONFIRM) draw_confirm(); break;
    case SC_MAP: case SC_UPG: case SC_HELP: case SC_STATS:
      if (scene == SC_MAP) draw_map(); else if (scene == SC_UPG) draw_upg(); else if (scene == SC_HELP) draw_help(); else draw_stats();
      if (pr) { scene = (scene == SC_MAP && mapFrom == SC_PLAY && !(pr & GW_LEFT) && 0) ? SC_PLAY : (scene == SC_MAP ? mapFrom : SC_PAUSE); snd(GSND_MENU); }
      break;
    case SC_ENDING: scene_ending(pr); if (scene == SC_ENDING) draw_ending(); break;
    case SC_CONFIRM: scene_confirm(pr); if (scene == SC_CONFIRM) draw_confirm(); else if (scene == SC_TITLE) draw_title(); else if (scene == SC_PAUSE) draw_pause(); break;
  }
  if (scene == SC_PLAY) mapFrom = SC_PLAY; else if (scene == SC_PAUSE) mapFrom = SC_PAUSE;
}
const uint8_t *gw_framebuffer(void) { return fb; }
#define DTILE 16
#define TCX (GW_W / DTILE)
#define TCY (GW_H / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
void gw_force_full(void) { tilesValid = 0; }
void gw_set_lowfx(int on) { SV.lowfx = (u8)on; }
int gw_dirty_rects(GwRect *out, int max) {
  int n = 0, full = !tilesValid;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * GW_W + tx * DTILE;
      for (int r = 0; r < DTILE; r++, p += GW_W) for (int q = 0; q < 16; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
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
  if (full == 2 || (full && max > 0)) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = GW_W; out[0].h = GW_H; return 1; }
  return n;
}
const uint32_t *gw_palette(void) { return PAL; }
const uint16_t *gw_palette565(void) { return PAL565; }
int gw_next_sound(void) { if (sndh == sndt) return GSND_NONE; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return s; }
uint8_t *gw_save_data(void) { return (uint8_t *)&SV; }
uint32_t gw_save_size(void) { return sizeof SV; }
int gw_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int gw_save_urgent(void) { int u = urgent; urgent = 0; return u; }
int gw_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.lv[U_BOOM] > 7) SV.lv[U_BOOM] = 7; if (SV.lv[U_BUCKET] > 7) SV.lv[U_BUCKET] = 7; if (SV.lv[U_WINCH] > 4) SV.lv[U_WINCH] = 4;
  if (SV.lv[U_CHAIN] > 60) SV.lv[U_CHAIN] = 60; if (SV.lv[U_TROMMEL] > 60) SV.lv[U_TROMMEL] = 60;
  if (!(SV.x >= 3 * TS && SV.x <= END_X)) SV.x = 6 * TS; if (!(SV.aim > -10 && SV.aim < 10)) SV.aim = 0;
  if (SV.mode > MD_WINCH || (SV.mode == MD_WINCH && !SV.lv[U_WINCH])) SV.mode = MD_ANCHOR;
  if (SV.gate > NREACH - 1) SV.gate = NREACH - 1; if (SV.reachSeen >= NREACH) SV.reachSeen = NREACH - 1;
  clear_runtime(); snap_camera(); scene = SC_TITLE; titleSel = 0; dirty = 0; return 1;
}

#ifdef GW_TEST
/* ================= test hooks and an autopilot for tuning ================= */
void gwt_nodraw(int on) { noDraw = on; }
int gwt_scene(void) { return scene; } void gwt_set_scene(int s) { scene = s; }
float gwt_x(void) { return SV.x; } u32 gwt_playT(void) { return SV.playT; } int gwt_gate(void) { return SV.gate; } int gwt_bay(void) { return SV.bay; }
void gwt_money(u32 m) { SV.money = m; } void gwt_res(int r, u32 n) { SV.res[r] = n; } void gwt_lv(int t, int l) { SV.lv[t] = (u8)l; } void gwt_teleport(float x) { SV.x = x; snap_camera(); }
void gwt_step(int s) { SV.step = (u16)s; } void gwt_mode(int m) { SV.mode = (u8)m; } void gwt_aim(float a) { SV.aim = a; boomA = a; }
static int botPress = 0, botWinchUp = 0; static float botT = 0, botTA = 0, botStuck = 0; static int botTC = -1, botTR = -1, botHave = 0; static u32 botLastPress = 0;
static float botWinchFrom = 0;
void gwt_status(void) {
  int lack; float f = up_frac(&lack); char nm[32]; up_name(nm, next_track(), SV.lv[next_track()] + 1);
  printf("%s", lack == 3 ? "$ " : lack == 0 ? "FE" : lack == 1 ? "WD" : lack == 2 ? "GM" : "  "); printf("%3u min  x %5.0f (col %4d, reach %d, gate %d)  $%-10u fe %-5u wd %-5u gm %-5u  step %2d next %-20s %3.0f%%  ch%d bm%d bk%d tr%d wi%d  cells %u\n",
    SV.playT / 60, SV.x, dredge_col(), reach_of(dredge_col()) + 1, SV.gate, SV.money, SV.res[0], SV.res[1], SV.res[2], SV.step, nm, f * 100,
    SV.lv[0], SV.lv[1], SV.lv[2], SV.lv[3], SV.lv[4], SV.cells);
}
static float bot_score(int c, int r, int m) {
  int hd = hardness(m, c); if (hd > bucket_power()) return -1;
  Cost k = next_cost(); float v = m == M_TREE ? 0 : m == M_CHEST ? 160 * reach_mult(reach_of(c)) : cell_value(c, r, m);
  float base = reach_mult(reach_of(dredge_col())) * 4;
  if (m == M_TREE) v += base * (SV.res[R_WOOD] < k.res[R_WOOD] ? 6 : 1.5f);
  if ((m == M_SILT || m == M_SAND || m == M_HARDPAN) && SV.res[R_IRON] < k.res[R_IRON]) v += base * 3;
  if (MATGEM[m] && SV.res[R_GEM] < k.res[R_GEM]) v += base * MATGEM[m] / 12.f;
  float rate = chain_speed() * (1 + 0.3f * (bucket_power() - hd));
  return v / (cell_hp(hd) / rate + 0.4f);
}
static int bot_pick(float *ang) {
  float R = boom_r(), px = SV.x + 2, py = dredge_y(); int c0 = (int)((px - R) / TS) - 1, c1 = (int)((px + R) / TS) + 1; float best = 0; int found = 0;
  for (int i = 0; i < 3; i++) if (logs[i].on) { float dx = logs[i].x - px, dy = logs[i].y - py; if (dx * dx + dy * dy < R * R && dx * dx + dy * dy > 200) { float a = atan2_(dy, dx); Hit h; cast(a, R, &h); if (h.kind == 2) { *ang = a; return 2; } } }
  for (int c = c0; c <= c1; c++) for (int r = 0; r < ROWS; r++) {
    float cx = c * TS + 4, cy = r * TS + 4, dx = cx - px, dy = cy - py; if (dx * dx + dy * dy > R * R) continue;
    int m = tile(c, r); if (m == M_WATER) continue;
    float s = bot_score(c, r, m); if (s <= best) continue;
    float a = atan2_(dy, dx); Hit h; cast(a, R, &h); if (h.kind != 1 || h.c != c || h.r != r) continue;
    s /= 1 + fabs_(wrap(a - boomA)) * 0.15f;
    best = s; *ang = a; found = 1;
  }
  return found;
}
u32 gwt_bot(float dt) {
  if (scene != SC_PLAY) return 0;
  botT -= dt; u32 out = 0;
  if (botT <= 0) {
    botT = 0.2f; float a; int f = bot_pick(&a); botHave = f; if (f) botTA = a;
    int want = SV.mode;
    if (botWinchUp) { if (f == 1) { want = MD_ANCHOR; botWinchUp = 0; } else if (SV.x < botWinchFrom - 140 * TS || SV.x <= 4 * TS) { want = MD_DRIFT; botWinchUp = 0; } else want = MD_WINCH; }
    else if (f == 1) want = MD_ANCHOR; else want = MD_DRIFT;
    if (f != 1 && blocked && SV.lv[U_WINCH]) { botStuck += 0.2f; if (botStuck > 8) { botWinchUp = 1; botWinchFrom = SV.x; want = MD_WINCH; botStuck = 0; } } else botStuck = 0;
    if (want != SV.mode && SV.playT != botLastPress) {
      if (want == MD_WINCH) out = GW_PLAY; else if (SV.mode == MD_WINCH) out = GW_PLAY; else out = GW_CENTER;
      botLastPress = SV.playT;
    }
  }
  if (botHave) { float d = wrap(botTA - SV.aim); int t = (int)(d / (TAU / 96.f) + (d > 0 ? 0.5f : -0.5f)); if (t > 4) t = 4; if (t < -4) t = -4; if (t) gw_wheel(t); }
  (void)botPress; (void)botTC; (void)botTR;
  return out;
}
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  cacheTag__p = (void *)(memory + at); at += (sizeof *cacheTag__p + 15) & ~15u;
  toastQ__p = (void *)(memory + at); at += (sizeof *toastQ__p + 15) & ~15u;
  GTEX__p = (void *)(memory + at); at += (sizeof *GTEX__p + 15) & ~15u;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  pt__p = (void *)(memory + at); at += (sizeof *pt__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  TEX__p = (void *)(memory + at); at += (sizeof *TEX__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  *(void **)&scr = (void *)fb;
  return at;
}
