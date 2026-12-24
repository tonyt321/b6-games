/* Reelbrook engine. See rb.h. Plain C99, single file, no libc, no heap.
 * Tansy the frog fishes four waters from her dock: cast with one press, wait for a bite, press to strike,
 * then spin the wheel to reel while keeping the line tension in the safe band. */
#include "rb.h"
#ifdef RB_TEST
#define GAME_TEST
#endif
#ifdef RB_FREESTANDING
#define GAME_FREESTANDING
#endif
#define SW RB_W
#define SH RB_H
typedef RbRect DRect;
#ifdef GAME_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
#if defined(GAME_FREESTANDING)
void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#endif
typedef uint8_t u8; typedef int8_t i8; typedef int16_t i16; typedef uint16_t u16; typedef int32_t i32; typedef uint32_t u32;

/* ================= math ================= */
#define PI 3.14159265f
#define TAU 6.2831853f
static float fabs_(float x) { return x < 0 ? -x : x; }
static float floor_(float x) { return __builtin_floorf(x); }
static float sqrt_(float x) { return x > 0 ? __builtin_sqrtf(x) : 0; }
static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static int mini(int a, int b) { return a < b ? a : b; }
static int maxi(int a, int b) { return a > b ? a : b; }
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static float signf(float x) { return x > 0 ? 1.f : x < 0 ? -1.f : 0.f; }
static int iround(float x) { return (int)floor_(x + 0.5f); }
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
static float hash2(i32 i, i32 j) { u32 h = (u32)i * 374761393u + (u32)j * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return (h >> 8) * (1.f / 16777216.f); }
/* a small seeded generator for levels and spawns, separate from rnd() so tests can replay */
typedef struct { u32 s; } Rng;
static u32 rng_u(Rng *r) { u32 x = r->s ? r->s : 1; x ^= x << 13; x ^= x >> 17; x ^= x << 5; r->s = x; return x; }
static float rng_f(Rng *r) { return (rng_u(r) >> 8) * (1.f / 16777216.f); }
static float rng_r(Rng *r, float a, float b) { return a + (b - a) * rng_f(r); }
static int rng_i(Rng *r, int n) { return n > 0 ? (int)((rng_u(r) >> 8) % (u32)n) : 0; }

/* ================= strings ================= */
static char *scat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; return d; }
static void sputi(char *d, i32 v, int commas) {
  char t[16]; int n = 0, neg = v < 0; u32 u = neg ? (u32)(-v) : (u32)v;
  do { if (commas && n && (n % 4 == 3)) t[n++] = ','; t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
  while (*d) d++; if (neg) *d++ = '-'; while (n) *d++ = t[--n]; *d = 0;
}
static void sputu(char *d, u32 u) { char t[16]; int n = 0; do { if (n && (n % 4 == 3)) t[n++] = ','; t[n++] = (char)('0' + u % 10); u /= 10; } while (u); while (*d) d++; while (n) *d++ = t[--n]; *d = 0; }

/* ================= framebuffer and drawing ================= */
static u16 PAL565[32];
static u8 (*fb__p)[SW * SH];
#define fb (*fb__p)

static const u8 BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
static void make565(const u32 *pal) { for (int i = 0; i < 32; i++) { u32 c = pal[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); } }
static void pset(int x, int y, int c) { if ((unsigned)x < SW && (unsigned)y < SH) fb[y * SW + x] = (u8)c; }
static int pget(int x, int y) { return ((unsigned)x < SW && (unsigned)y < SH) ? fb[y * SW + x] : 0; }
static void hline(int x0, int x1, int y, int c) {
  if ((unsigned)y >= SH) return; if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
  x0 = maxi(0, x0); x1 = mini(SW - 1, x1); u8 *p = fb + y * SW; for (int x = x0; x <= x1; x++) p[x] = (u8)c;
}
static void vline(int x, int y0, int y1, int c) { if ((unsigned)x >= SW) return; if (y0 > y1) { int t = y0; y0 = y1; y1 = t; } y0 = maxi(0, y0); y1 = mini(SH - 1, y1); for (int y = y0; y <= y1; y++) fb[y * SW + x] = (u8)c; }
static void rectf(int x, int y, int w, int h, int c) { for (int j = 0; j < h; j++) hline(x, x + w - 1, y + j, c); }
static void recto(int x, int y, int w, int h, int c) { hline(x, x + w - 1, y, c); hline(x, x + w - 1, y + h - 1, c); vline(x, y, y + h - 1, c); vline(x + w - 1, y, y + h - 1, c); }
static void ditherh(int x0, int x1, int y, int c1, int c2, int lvl) { /* lvl 0..16: share of c2 */
  if ((unsigned)y >= SH) return; x0 = maxi(0, x0); x1 = mini(SW - 1, x1);
  u8 *p = fb + y * SW; const u8 *b = BAYER + (y & 3) * 4;
  for (int x = x0; x <= x1; x++) p[x] = (u8)(b[x & 3] < lvl ? c2 : c1);
}
static void ditherr(int x, int y, int w, int h, int c1, int c2, int lvl) { for (int j = 0; j < h; j++) ditherh(x, x + w - 1, y + j, c1, c2, lvl); }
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
/* draws a sprite given as strings, one char per pixel: '.' clear, other chars map through key[] (key[ch-'a'] etc) */
static void spr(int x, int y, const char *const *rows, int nrows, const char *keys, const u8 *cols, int flip, int sc) {
  for (int j = 0; j < nrows; j++) { const char *r = rows[j]; int w = 0; while (r[w]) w++;
    for (int i = 0; i < w; i++) { char ch = r[flip ? w - 1 - i : i]; if (ch == '.') continue; int k = 0; while (keys[k] && keys[k] != ch) k++; if (!keys[k]) continue;
      if (sc == 1) pset(x + i, y + j, cols[k]); else rectf(x + i * sc, y + j * sc, sc, sc, cols[k]); } }
}
/* 3x5 font, smoothed up to 6x10 */
static const char *FONT = " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_";
static const uint16_t GLY[64] = { 0x0000, 0x2482, 0x5A00, 0x5F7D, 0x3C9E, 0x52A5, 0x2AAB, 0x2400, 0x1491, 0x4494, 0x0AA8, 0x05D0, 0x0014, 0x01C0, 0x0002, 0x12A4, 0x7B6F, 0x2C97, 0x73E7, 0x72CF, 0x5BC9, 0x79CF, 0x79EF, 0x7292, 0x7BEF, 0x7BCF, 0x0410, 0x0414, 0x1511, 0x0E38, 0x4454, 0x72C2, 0x2BE3, 0x2BED, 0x6BAE, 0x3923, 0x6B6E, 0x79A7, 0x79A4, 0x396B, 0x5BED, 0x7497, 0x126A, 0x5BAD, 0x4927, 0x5FED, 0x6B6D, 0x2B6A, 0x6BA4, 0x2B73, 0x6BAD, 0x388E, 0x7492, 0x5B6F, 0x5B6A, 0x5BFD, 0x5AAD, 0x5A92, 0x72A7, 0x6926, 0x4889, 0x324B, 0x2F40, 0x0007 };  /* packed by tools/packfont.py */
static int glyph(char ch) { if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32); if (ch == '{') return 64; for (int i = 0; FONT[i]; i++) if (FONT[i] == ch) return i; return 0; }
static u8 (*MED__p)[65][10];
#define MED (*MED__p)
 static int medReady = 0;
static void build_med(void) {
  for (int gi = 0; gi < 65; gi++) {
    unsigned g = gi < 64 ? GLY[gi] : 0x0FD0u;
    for (int r = 0; r < 5; r++) for (int c = 0; c < 3; c++) {
      #define GP(rr, cc) (((rr) < 0 || (rr) > 4 || (cc) < 0 || (cc) > 2) ? 0 : (g >> (14 - ((rr) * 3 + (cc))) & 1))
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
    if (x > -CW * sc && x < SW) { const u8 *g = MED[glyph(*s)];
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
static int textwc(int cx, int y, const char *s, int c, int maxc, int shadow) { char L[8][44]; int n = wrapt(s, maxc, L, 8); for (int i = 0; i < n; i++) textc(cx, y + i * LH, L[i], c, 1, shadow); return y + n * LH; }
static int textw(int x, int y, const char *s, int c, int maxc) { char L[8][44]; int n = wrapt(s, maxc, L, 8); for (int i = 0; i < n; i++) text(x, y + i * LH, L[i], c, 1); return y + n * LH; }

/* ================= sound queue ================= */
static int sndq[16], sndh = 0, sndt = 0, sndMute = 0;
static void snd(int s) { int n = (sndt + 1) & 15; if (n == sndh) return; sndq[sndt] = s; sndt = n; }
static int pop_sound(void) { if (sndh == sndt) return 0; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return sndMute ? 0 : s; }

/* ================= partial screen updates ================= */
/* The screen is cut into 16x16 tiles. Each call hashes every tile, marks the ones that changed since the
 * last call, and merges runs of changed tiles into rectangles (row runs, then stacked runs of equal width). */
#define DTILE 16
#define TCX (SW / DTILE)
#define TCY (SH / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
static int dirty_rects_impl(DRect *out, int max) {
  int n = 0, full = !tilesValid;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * SW + tx * DTILE;
      for (int r = 0; r < DTILE; r++, p += SW) for (int q = 0; q < 16; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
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
  if (full == 2 || (full && max > 0)) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = SW; out[0].h = SH; return 1; }
  return n;
}
/* small helpers for menus */
static void panel(int x, int y, int w, int h, int bg, int edge, int dark) { rectf(x + 2, y + 2, w, h, dark); rectf(x, y, w, h, bg); recto(x, y, w, h, edge); }

/* ================= palette ================= */
static const u32 PAL[32] = {
  0x0a0c14, 0x141a3a, 0x123a5c, 0x1d5f86, 0x2f8fb0, 0x7fd3e0, 0xf6f4ea, 0x9fd8f2,
  0x5aa6e0, 0xffd76a, 0x1e5a2a, 0x3e9a3c, 0x8bd660, 0x4a2c1a, 0x7a4c2a, 0xb07c48,
  0xd9c48a, 0x6b7080, 0xa7adba, 0xe0443c, 0xf08a24, 0xf2d33a, 0x58b84a, 0xa8e070,
  0xf3a0b4, 0x8a4fd0, 0xc8a2ff, 0xe8b830, 0x0e2a3e, 0x2a1f50, 0xc0d6e0, 0x2a2f3a };
enum { INK, NIGHT, DEEPW, MIDW, SHALW, SURF, WHITE, SKY1, SKY2, SUN, GRS0, GRS1, GRS2, WOOD0, WOOD1, WOOD2,
  SANDY, STONE, LSTONE, RED, ORANGE, YELLOW, FROG, LFROG, PINK, PURPLE, LPURP, GOLD, ABYSS, DUSK, MIST, DARKG };

/* ================= layout ================= */
#define WY 100      /* water surface */
#define BOT 206     /* lake floor (lure lowest point) */
#define PANY 216    /* bottom panel */
#define TIPX 82     /* rod tip at rest */
#define TIPY 50
#define CATCHX 64   /* where a fish is landed */
#define NSPOT 4
#define NFISH 20
#define MAXLV 12

/* ================= fish ================= */
typedef struct { const char *name; u8 spot, minL, maxL, dlo, dhi; u8 str, stam, val, wt; u8 c1, c2, pat, shape; const char *note; } Fish;
/* str: pull strength x100. dlo/dhi: depth range in % of the water. pat: 0 plain 1 stripes 2 spots 3 glow 4 whiskers. shape: 0 normal 1 round 2 long 3 eel */
static const Fish FISH[NFISH] = {
  { "Pebble Minnow", 0,  6, 11,  0,  55, 25,  4,   6, 30, LSTONE, WHITE, 0, 0, "Darts about near the top. Easy to land." },
  { "Puddle Perch",  0, 12, 24, 20,  80, 45,  7,  14, 22, FROG, YELLOW, 1, 0, "Greedy and brave. Takes any lure." },
  { "Lilyfin",       0, 15, 28,  0,  40, 40,  6,  20, 12, PINK, WHITE, 0, 0, "Hides under the lily pads." },
  { "Mud Bun",       0, 20, 40, 60, 100, 70, 10,  30, 10, WOOD1, SANDY, 4, 1, "A round bottom-dweller. Pulls steadily." },
  { "Pond Queen",    0, 50, 75, 50, 100,100, 16, 160,  2, GOLD, ORANGE, 2, 0, "Seen only by anglers who know the pond." },
  { "Stripe Dace",   1, 10, 18,  0,  50, 35,  5,  12, 28, LSTONE, INK, 1, 0, "Swims in quick little bursts." },
  { "Ripple Trout",  1, 20, 38, 20,  70, 60,  9,  26, 24, SKY2, PINK, 2, 0, "Jumps and runs. Ease off when it pulls." },
  { "Copper Chub",   1, 25, 42, 40,  90, 70, 10,  34, 16, ORANGE, WOOD1, 0, 1, "Heavy and stubborn." },
  { "Reedback Pike", 1, 45, 80, 30,  80, 95,  9,  60,  9, GRS1, LFROG, 1, 2, "Long and fast. Hard runs, then rests." },
  { "Old Whiskers",  1, 70,110, 80, 100,118, 20, 220,  2, DARKG, STONE, 4, 1, "The river's oldest catfish." },
  { "Frost Smelt",   2, 10, 16,  0,  40, 30,  4,  18, 28, MIST, WHITE, 0, 0, "Silver and shy. Loves the cold mist." },
  { "Lantern Bass",  2, 25, 45, 30,  80, 75, 11,  40, 20, GRS0, YELLOW, 3, 0, "A little light shines on its head." },
  { "Glassfin",      2, 18, 30, 20,  70, 55,  7,  48, 12, SURF, WHITE, 0, 0, "You can almost see through it." },
  { "Mist Eel",      2, 50, 90, 70, 100, 85, 14,  56, 10, STONE, LSTONE, 0, 3, "Twists and pulls for a long time." },
  { "Grey Ghost",    2, 80,120, 60, 100,128, 22, 255,  2, LSTONE, WHITE, 2, 0, "A pale giant from the lake's middle." },
  { "Star Loach",    3,  8, 14, 60, 100, 35,  5,  30, 26, DUSK, YELLOW, 2, 2, "Tiny stars cover its back." },
  { "Moonscale",     3, 22, 36,  0,  60, 65,  9,  50, 20, LPURP, WHITE, 0, 0, "Shines like the moon on the water." },
  { "Inkfin",        3, 30, 50, 30,  90, 85, 12,  64, 14, NIGHT, PURPLE, 1, 0, "Dark as the night. Strong runs." },
  { "Glowgill",      3, 20, 34, 40, 100, 70, 10,  72, 10, PURPLE, SURF, 3, 1, "Its gills glow when it is hooked." },
  { "Moon Carp",     3, 70,100, 50, 100,136, 24, 255,  2, WHITE, GOLD, 2, 1, "Rises only under the full moon." },
};
static const char *SPOT_NAME[NSPOT] = { "Lily Pond", "Willow River", "Misty Lake", "Moon Pool" };
static const u8 SPOT_NEED[NSPOT] = { 0, 4, 8, 12 };   /* species caught to open each spot */
static int is_legend(int f) { return f % 5 == 4; }
static int fish_val(int f) { return f == 14 ? 300 : f == 19 ? 400 : FISH[f].val; }

/* ================= save ================= */
#define MAGIC 0x4252424bu  /* "KBRB" */
#define VER 1
typedef struct {
  u32 magic; u16 ver; u8 level, mute;
  u32 xp, totalVal, bestDay, days, rng;
  u16 count[NFISH]; u8 bestLen[NFISH];
  u8 lowfx, tips, inDay, daySpot, cast, castsMax, dayCount, dayNew;
  u32 dayVal; u8 dayFish[12]; u8 dayLen[12];
  u32 lastDay; u8 lastSpot, levelsToday, pad1, pad2;
} Save;
static Save SV;
static int dirty = 0;
static void save_now(void) { dirty = 1; }
static int species_caught(void) { int n = 0; for (int i = 0; i < NFISH; i++) if (SV.count[i]) n++; return n; }
static int spot_open(int s) { return species_caught() >= SPOT_NEED[s]; }
static int spot_others_done(int s) { for (int i = 0; i < 4; i++) if (!SV.count[s * 5 + i]) return 0; return 1; }
static u32 xp_need(int lv) { return 150u + 150u * (u32)lv; }
static float line_str(void) { return 1.f + 0.06f * (SV.level - 1); }
static float reel_mul(void) { return 1.f + 0.04f * (SV.level - 1); }
static int casts_per_day(void) { return 5 + (SV.level >= 3) + (SV.level >= 6) + (SV.level >= 9); }
static const char *LEVEL_GIFT[MAXLV + 1] = { "", "", "Stronger line", "An extra cast each day", "Faster reel", "Longer bite time",
  "An extra cast each day", "Stronger line", "Faster reel", "An extra cast each day", "Longer bite time", "Stronger line", "Master angler" };

/* ================= state ================= */
enum { SC_TITLE, SC_SPOTS, SC_PLAY, SC_PAUSE, SC_CARD, SC_DAYEND, SC_JOURNAL, SC_HELP };
enum { PS_READY, PS_FLY, PS_WAIT, PS_FIGHT, PS_LOST, PS_LANDED };
enum { FA_COME, FA_NIBBLE, FA_BITE, FA_LEAVE };
static int scene = SC_TITLE, sel = 0, page = 0, helpFrom = SC_TITLE, pstate = PS_READY;
static float T = 0, st = 0;          /* st: time in the current play state */
static float power = 0; static int powerDir = 1;
static float lx, ly, flyT, sx0, sy0, sx1;   /* lure */
static float waitT, spawnT, twitch;
/* the fish near the lure, or on the line */
static struct { int on, sp, len, state, nib, dir; float x, y, t, nextT, vx; } F;
static float tens, overT, slackT, stam, runT, runP; static int running; static float runDX, runDY;
static float Rs = 0; static int rTicks = 0;
static float bendA = 0;
static char msg[48]; static float msgT = 0;
static int lostKind = 0;
static int cardFish = 0, cardLen = 0, cardVal = 0, cardNew = 0, cardRec = 0, cardLvUp = 0;
static float blinkT = 2;
/* background fish: just shadows passing by */
static struct { float x, y, v; int len; } AMB[2];
static Rng rg;

static void set_msg(const char *s, float t) { int i = 0; for (; s[i] && i < 47; i++) msg[i] = s[i]; msg[i] = 0; msgT = t; }

/* ================= drawing: scenery ================= */
static const u8 SKYC[NSPOT][3] = { { SKY1, SKY2, SKY2 }, { SUN, SKY1, SKY2 }, { MIST, SKY1, LSTONE }, { DUSK, NIGHT, NIGHT } };
static void draw_sky(int s) {
  for (int y = 16; y < WY; y++) {
    int band = (y - 16) * 3 / (WY - 16);
    int c1 = SKYC[s][band > 2 ? 2 : band], c2 = SKYC[s][band + 1 > 2 ? 2 : band + 1];
    int lvl = ((y - 16) * 3 * 16 / (WY - 16)) % 16;
    ditherh(0, SW - 1, y, c1, c2, lvl / 2);
  }
  if (s == 0) { circf(290, 40, 11, SUN); circf(290, 40, 8, WHITE); }
  if (s == 1) { circf(250, 70, 14, SUN); }
  if (s == 3) { circf(262, 40, 11, MIST); circf(266, 37, 9, WHITE); for (int i = 0; i < 24; i++) pset((int)(hash2(i, 3) * 320), 18 + (int)(hash2(i, 9) * 60), i & 1 ? WHITE : YELLOW); }
  /* clouds, never moving */
  if (s != 3) for (int k = 0; k < 3; k++) { int cx = 120 + k * 70 + (s * 37) % 50, cy = 28 + (k * 13) % 20; int cc = s == 2 ? WHITE : WHITE;
    ellf(cx, cy, 14, 5, cc); ellf(cx + 10, cy - 3, 9, 5, cc); ellf(cx - 9, cy + 1, 8, 4, cc); }
}
static void draw_shore(int s) {
  /* far shore: a silhouette made from a fixed noise, so it never changes */
  int far = s == 3 ? DUSK : s == 2 ? LSTONE : GRS0, near = s == 3 ? NIGHT : s == 2 ? STONE : GRS1;
  for (int x = 0; x < SW; x++) {
    float h = 10 + 8 * hash2(x / 9 + s * 40, 1) + 6 * hash2(x / 23 + s * 17, 2);
    int y0 = WY - (int)h; vline(x, y0, WY - 1, far);
    if (s != 2) { float h2 = 4 + 6 * hash2(x / 5 + s * 11, 5); if (x > 150) vline(x, WY - (int)h2, WY - 1, near); }
  }
  if (s == 1) for (int k = 0; k < 4; k++) { int bx = 150 + k * 46; vline(bx, WY - 30, WY - 1, WOOD0); for (int j = 0; j < 9; j++) line(bx, WY - 30, bx - 12 + j * 3, WY - 8 + (j & 1) * 4, GRS1); }
  if (s == 2) { for (int y = WY - 14; y < WY; y++) if (y & 1) ditherh(0, SW - 1, y, pget(0, y), MIST, 6); }
}
static void draw_water(int s) {
  int c0 = s == 3 ? MIDW : SHALW, c1 = s == 3 ? DEEPW : MIDW, c2 = s == 3 ? ABYSS : DEEPW;
  for (int y = WY; y < PANY; y++) {
    float f = (float)(y - WY) / (BOT - WY);
    if (f < 0.35f) ditherh(0, SW - 1, y, c0, c1, (int)(f / 0.35f * 16));
    else if (f < 0.85f) ditherh(0, SW - 1, y, c1, c2, (int)((f - 0.35f) / 0.5f * 16));
    else hline(0, SW - 1, y, c2);
  }
  hline(0, SW - 1, WY, SURF);
  for (int x = 6; x < SW; x += 23) hline(x, x + 7 + (x % 5), WY + 2 + (x % 3) * 2, s == 3 ? SHALW : SURF);
  /* lake floor */
  for (int x = 0; x < SW; x++) { int h = 4 + (int)(5 * hash2(x / 7, 33 + s)); vline(x, BOT + 6 - h, PANY - 1, s == 3 ? DUSK : WOOD0); if (h > 6) pset(x, BOT + 6 - h, s == 3 ? PURPLE : WOOD1); }
  for (int k = 0; k < 7; k++) { int rx = 90 + (int)(hash2(k, 50 + s) * 220), ry = BOT + 2; ellf(rx, ry, 5 + k % 3, 3, STONE); hline(rx - 3, rx + 1, ry - 2, LSTONE); }
  /* weeds, standing still */
  int wc = s == 3 ? PURPLE : GRS1;
  for (int k = 0; k < 9; k++) { int wx = 96 + (int)(hash2(k, 70 + s) * 216); int hh = 14 + (int)(hash2(k, 71) * 26);
    for (int j = 0; j < hh; j++) { int ox = (int)(2.5f * sin_(j * 0.35f + k)); pset(wx + ox, BOT + 2 - j, wc); if (j % 5 == 2) pset(wx + ox + 1, BOT + 2 - j, wc == GRS1 ? GRS2 : LPURP); } }
  if (s == 0) for (int k = 0; k < 5; k++) { int px = 130 + k * 38 + (k * 7) % 11; ellf(px, WY, 9, 2, GRS1); hline(px - 6, px + 6, WY - 1, GRS2); if (k == 2) { circf(px + 2, WY - 3, 2, PINK); pset(px + 2, WY - 3, WHITE); } }
  if (s == 3) for (int x = 240; x < 290; x += 3) pset(x, WY + 3 + (x % 2), WHITE);
}
static void draw_dock(void) {
  rectf(0, 92, 62, 6, WOOD2); hline(0, 61, 92, SANDY); hline(0, 61, 97, WOOD0);
  for (int x = 8; x < 62; x += 12) vline(x, 93, 96, WOOD1);
  for (int k = 0; k < 3; k++) { int px = 6 + k * 24; rectf(px, 98, 5, 60 - k * 6, WOOD0); vline(px + 1, 98, 150 - k * 6, WOOD1); }
  rectf(54, 80, 6, 18, WOOD1); rectf(54, 79, 6, 2, WOOD2);   /* post */
  /* bait tin */
  rectf(43, 86, 9, 6, LSTONE); hline(43, 51, 86, WHITE); pset(46, 88, RED); pset(48, 89, RED);
}
/* Tansy the frog, seated on the dock facing the water */
static const char *TANSY[] = {
  "......hhhhhh........",
  "....hhhhhhhhhh......",
  "..hhhhhhhhhhhhhh....",
  "....rrrrrrrrrr......",
  "...dggwwgggwwgd.....",
  "...dgwkwgggwkwd.....",
  "...dgggggggggggd....",
  "...dgggggggggggd....",
  "....dgmmmmmmmgd.....",
  ".....dgggggggd......",
  "....dgllllllggd.....",
  "...dgglllllllggd....",
  "..dgg.lllllll.ggaa..",
  "..dg..lllllll..daa..",
  "..dg..lllllll.......",
  "...dggglllllgggd....",
  "..dgggggd.dggggggd..",
  ".dggggggd..dggggggd.",
};
static const char *TANSY_BLINK_ROW4 = "...dggggggggggd.....";
static const char *TANSY_BLINK_ROW5 = "...dgkkkgggkkkd.....";
static void draw_tansy(void) {
  static const u8 cols[] = { SANDY, RED, FROG, GRS0, WHITE, INK, GRS0, LFROG, FROG };
  const char *rows[18]; for (int i = 0; i < 18; i++) rows[i] = TANSY[i];
  if (blinkT < 0.15f) { rows[4] = TANSY_BLINK_ROW4; rows[5] = TANSY_BLINK_ROW5; }
  spr(2, 56, rows, 18, "hrgdwkmla", cols, 0, 2);
}
/* the rod and the tip it bends to */
static void rod_tip(float *x, float *y) { float a = -0.62f + bendA; *x = 36 + 58 * cos_(a); *y = 82 + 58 * sin_(a); }
static void draw_rod(void) {
  float tx, ty; rod_tip(&tx, &ty);
  float mx = (36 + tx) * 0.5f, my = (82 + ty) * 0.5f + bendA * 6;
  line(36, 82, (int)mx, (int)my, WOOD0); line(37, 82, (int)mx + 1, (int)my, WOOD1); line(36, 83, (int)mx, (int)my + 1, WOOD0);
  line((int)mx, (int)my, (int)tx, (int)ty, WOOD1);
  rectf(33, 80, 3, 3, LSTONE);
}

/* ================= drawing: fish ================= */
static int fish_px(int sp, int lencm) { int L = 8 + lencm * 30 / 100; (void)sp; return L > 44 ? 44 : L; }
static void draw_fish(int cx, int cy, int sp, int L, int dir, int sil) {
  const Fish *f = &FISH[sp];
  int h = f->shape == 1 ? L * 5 / 10 : f->shape == 2 ? L * 28 / 100 : f->shape == 3 ? L * 16 / 100 : L * 40 / 100; if (h < 3) h = 3;
  int rx = L / 2 - L / 6, ry = h / 2; int c1 = sil ? ABYSS : f->c1, c2 = sil ? ABYSS : f->c2;
  int bx = cx - dir * (L / 6);   /* body centre (the tail sits behind) */
  int tx = bx - dir * rx;        /* tail root */
  trif(tx, cy, tx - dir * (L / 4 + 1), cy - ry - 1, tx - dir * (L / 4 + 1), cy + ry + 1, c1);
  if (f->shape == 3) { for (int i = 0; i <= rx * 2; i++) { int xx = bx - dir * rx + dir * i; int yy = cy + (int)(1.5f * sin_(i * 0.5f)); vline(xx, yy - ry, yy + ry, c1); } }
  else ellf(bx, cy, rx, ry, c1);
  if (sil) return;
  /* belly */
  if (f->shape != 3) for (int i = -rx + 2; i < rx - 1; i++) { float t = (float)i / rx; int w = (int)(ry * sqrt_(1 - t * t)); if (w > 1) hline(bx + i, bx + i, cy + w / 2, c2), pset(bx + i, cy + w - 1, c2); }
  /* pattern */
  if (f->pat == 1) for (int i = -rx + 3; i < rx - 2; i += 3) vline(bx + i, cy - ry + 1, cy, c2 == WHITE ? INK : c2);
  if (f->pat == 2) for (int i = -rx + 3; i < rx - 3; i += 4) { pset(bx + i, cy - ry / 2, c2); pset(bx + i + 2, cy - 1, c2); }
  if (f->pat == 3) { circf(bx + dir * (rx - 3), cy - ry - 1, 1, YELLOW); pset(bx + dir * (rx - 3), cy - ry - 1, WHITE); }
  /* fin on the back */
  if (f->shape != 3) trif(bx - dir * 2, cy - ry, bx + dir * (rx / 2), cy - ry, bx - dir * (rx / 3), cy - ry - 2 - L / 12, c1);
  /* eye and mouth */
  int ex = bx + dir * (rx - 2 - L / 14); pset(ex, cy - ry / 3 - 1, WHITE); pset(ex + dir, cy - ry / 3 - 1, INK); if (L > 22) { pset(ex, cy - ry / 3, INK); }
  if (f->pat == 4) { line(bx + dir * rx, cy, bx + dir * (rx + 4), cy + 3, LSTONE); line(bx + dir * rx, cy + 1, bx + dir * (rx + 5), cy + 1, LSTONE); }
  pset(bx + dir * rx, cy + 1, INK);
}

/* ================= HUD and panels ================= */
static void hud(void) {
  rectf(0, 0, SW, 16, INK); hline(0, SW - 1, 15, DARKG);
  char b[48] = { 0 };
  if (scene == SC_PLAY || scene == SC_PAUSE || scene == SC_CARD) {
    scat(b, SPOT_NAME[SV.daySpot]); text(4, 3, b, MIST, 1);
    b[0] = 0; scat(b, "CAST "); sputi(b, mini(SV.cast + 1, SV.castsMax), 0); scat(b, "/"); sputi(b, SV.castsMax, 0); text(132, 3, b, WHITE, 1);
    b[0] = 0; scat(b, "$"); sputu(b, SV.dayVal); textr(316, 3, b, YELLOW, 1);
  }
}
static void panel_bg(void) { rectf(0, PANY, SW, SH - PANY, WOOD0); hline(0, SW - 1, PANY, WOOD1); hline(0, SW - 1, PANY + 1, INK); }
static void tension_bar(void) {
  int x0 = 44, w = 180, y = PANY + 6, h = 12;
  rectf(x0 - 1, y - 1, w + 2, h + 2, INK);
  int a = x0 + (int)(w * 0.12f), b = x0 + (int)(w * 0.80f), c = x0 + (int)(w * 0.92f);
  rectf(x0, y, a - x0, h, STONE); rectf(a, y, b - a, h, GRS1); rectf(b, y, c - b, h, ORANGE); rectf(c, y, x0 + w - c, h, RED);
  int nx = x0 + (int)(w * clampf(tens, 0, 1.08f) / 1.08f * 1.0f); if (nx > x0 + w - 1) nx = x0 + w - 1;
  rectf(nx - 1, y - 3, 3, h + 6, overT > 0 && ((int)(T * 12) & 1) ? RED : WHITE);
  text(4, PANY + 7, "LINE", SANDY, 1);
  /* how tired the fish is */
  text(234, PANY + 7, "FISH", SANDY, 1); int sw = 46; rectf(270, y + 2, sw, 8, INK); rectf(271, y + 3, (int)((sw - 2) * clampf(stam, 0, 1)), 6, PINK);
}
static void power_bar(void) {
  int x0 = 70, w = 180, y = PANY + 6, h = 12;
  rectf(x0 - 1, y - 1, w + 2, h + 2, INK); ditherr(x0, y, w, h, MIDW, SHALW, 8);
  rectf(x0, y, (int)(w * power), h, YELLOW); hline(x0, x0 + (int)(w * power) - 1, y, WHITE);
  text(4, PANY + 7, "CAST", SANDY, 1); textr(316, PANY + 7, "PRESS", WHITE, 1);
}
static void hint_line(const char *s) { textc(SW / 2, PANY + 7, s, SANDY, 1, 0); }

/* ================= play ================= */
static float lure_depth(void) { return clampf((ly - WY) / (BOT - WY), 0, 1); }
static void ready_cast(void) { pstate = PS_READY; st = 0; power = 0; powerDir = 1; F.on = 0; tens = 0; bendA = 0; rTicks = 0; Rs = 0; }
static void start_day(int spot) {
  SV.inDay = 1; SV.daySpot = (u8)spot; SV.cast = 0; SV.castsMax = (u8)casts_per_day(); SV.dayVal = 0; SV.dayCount = 0; SV.dayNew = 0; SV.levelsToday = 0;
  SV.lastSpot = (u8)spot; rg.s = SV.rng ^ 0x9e3779b9u; save_now();
  scene = SC_PLAY; ready_cast();
  for (int i = 0; i < 2; i++) { AMB[i].x = 100 + i * 120; AMB[i].y = 140 + i * 30; AMB[i].v = i ? -9 : 7; AMB[i].len = 12 + i * 4; }
  if (!(SV.tips & 1)) set_msg("PRESS WHEN THE BAR IS FULL", 4);
}
static int pick_species(void) {
  float w[NFISH], tot = 0, d = lure_depth() * 100, xf = clampf((lx - 90) / 220, 0, 1);
  int s = SV.daySpot;
  for (int i = 0; i < NFISH; i++) {
    w[i] = 0; if (FISH[i].spot != s) continue;
    if (is_legend(i) && !spot_others_done(s)) continue;
    float m = (d >= FISH[i].dlo - 5 && d <= FISH[i].dhi + 5) ? 1.f : 0.12f;
    if (FISH[i].maxL >= 40) m *= 0.5f + xf; else m *= 1.3f - 0.5f * xf;
    w[i] = FISH[i].wt * m; tot += w[i];
  }
  float r = rng_f(&rg) * tot;
  for (int i = 0; i < NFISH; i++) { if (w[i] <= 0) continue; r -= w[i]; if (r <= 0) return i; }
  return s * 5;
}
static void spawn_fish(void) {
  F.on = 1; F.sp = pick_species(); const Fish *f = &FISH[F.sp];
  float u = rng_f(&rg), v = rng_f(&rg); F.len = f->minL + (int)((f->maxL - f->minL) * (u + v) * 0.5f + 0.5f);
  F.dir = rng_f(&rg) < 0.5f ? 1 : -1; if (lx > 270) F.dir = 1; if (lx < 120) F.dir = -1;
  F.x = F.dir > 0 ? lx - 70 : lx + 70; if (F.x < 70) F.x = 70; if (F.x > 330) F.x = 330;
  F.dir = F.x < lx ? 1 : -1;
  F.y = clampf(ly + rng_r(&rg, -10, 10), WY + 8, BOT - 2); F.state = FA_COME; F.t = 0; F.nib = rng_i(&rg, 3); F.nextT = 0.6f;
}
static float bite_window(void) { return clampf(0.62f - FISH[F.sp].str * 0.0016f + 0.035f * ((SV.level >= 5) + (SV.level >= 10)) + 0.01f * (SV.level - 1), 0.3f, 0.9f); }
static void end_cast(void) {
  SV.cast++; save_now();
  if (SV.cast >= SV.castsMax) {
    SV.inDay = 0; SV.days++; if (SV.dayVal > SV.bestDay) SV.bestDay = SV.dayVal; SV.lastDay = SV.dayVal;
    scene = SC_DAYEND; sel = 0; st = 0; snd(RSND_DAYEND); save_now(); return;
  }
  ready_cast();
}
static void lose_fish(int kind) {
  lostKind = kind; pstate = PS_LOST; st = 0; F.state = FA_LEAVE;
  set_msg(kind == 1 ? "SNAP! THE LINE BROKE" : kind == 2 ? "IT SPAT OUT THE HOOK" : "IT SWAM OFF WITH THE LINE", 2);
  snd(kind == 1 ? RSND_SNAP : RSND_ESCAPE);
}
static void land_fish(void) {
  int sp = F.sp, L = F.len; const Fish *f = &FISH[sp];
  float frac = f->maxL > f->minL ? (float)(L - f->minL) / (f->maxL - f->minL) : 0.5f;
  int val = (int)(fish_val(sp) * (0.7f + 0.6f * frac) + 0.5f);
  cardNew = SV.count[sp] == 0; cardRec = !cardNew && L > SV.bestLen[sp];
  if (cardNew) val += val / 2;
  if (SV.count[sp] < 60000) SV.count[sp]++; if (L > SV.bestLen[sp]) SV.bestLen[sp] = (u8)L;
  SV.dayVal += (u32)val; SV.totalVal += (u32)val; if (SV.dayCount < 12) { SV.dayFish[SV.dayCount] = (u8)sp; SV.dayLen[SV.dayCount] = (u8)L; SV.dayCount++; }
  if (cardNew) SV.dayNew++;
  cardLvUp = 0; SV.xp += (u32)val;
  while (SV.level < MAXLV && SV.xp >= xp_need(SV.level)) { SV.xp -= xp_need(SV.level); SV.level++; SV.levelsToday++; cardLvUp = SV.level; }
  if (SV.level >= MAXLV) SV.xp = 0;
  cardFish = sp; cardLen = L; cardVal = val;
  scene = SC_CARD; st = 0; F.on = 0; pstate = PS_LANDED;
  snd(cardNew ? RSND_NEW : cardRec ? RSND_RECORD : RSND_CATCH); if (cardLvUp) snd(RSND_LEVEL);
  save_now();
}
static void hook_fish(void) {
  pstate = PS_FIGHT; st = 0; F.state = FA_BITE; tens = 0.3f; overT = 0; slackT = 0; stam = 1; running = 0; runT = 1.2f; runP = 0; Rs = 0;
  snd(RSND_HOOK); if (!(SV.tips & 2)) set_msg("SPIN TO REEL. STAY IN THE GREEN", 5);
}
static void play_tick(u32 pr, int wh, float dt) {
  st += dt; if (msgT > 0) msgT -= dt;
  int press = (pr & (RB_CENTER | RB_PLAY)) != 0;
  if (pr & RB_LEFT) { scene = SC_PAUSE; sel = 0; snd(RSND_MENU); return; }
  /* reel speed in turns per second, smoothed over a few frames */
  rTicks += wh; float rawR = dt > 0 ? (float)wh / RB_WHEEL_TICKS / dt : 0; rawR = clampf(rawR, -3, 4);
  Rs += (rawR - Rs) * minf(1, dt * 9);
  if (wh) { static float clickAcc = 0; clickAcc += wh > 0 ? wh : -wh; if (clickAcc >= 12) { clickAcc = 0; snd(RSND_CLICK); } }
  for (int i = 0; i < 2; i++) { AMB[i].x += AMB[i].v * dt; if (AMB[i].x < 80) { AMB[i].x = 80; AMB[i].v = -AMB[i].v; } if (AMB[i].x > 312) { AMB[i].x = 312; AMB[i].v = -AMB[i].v; } }
  switch (pstate) {
    case PS_READY:
      power += powerDir * dt / 1.1f; if (power > 1) { power = 1; powerDir = -1; } if (power < 0) { power = 0; powerDir = 1; }
      if (press) {
        float tx, ty; rod_tip(&tx, &ty);
        sx0 = tx; sy0 = ty; sx1 = 96 + power * 212; flyT = 0; pstate = PS_FLY; st = 0; snd(RSND_CAST); SV.tips |= 1; msgT = 0;
        lx = sx0; ly = sy0;
      }
      break;
    case PS_FLY: {
      flyT += dt / 0.7f; if (flyT > 1) flyT = 1;
      lx = sx0 + (sx1 - sx0) * flyT; ly = sy0 + (WY + 2 - sy0) * flyT - 60 * flyT * (1 - flyT) * 2;
      if (flyT >= 1) { ly = WY + 3; pstate = PS_WAIT; st = 0; waitT = 0; spawnT = rng_r(&rg, 2.2f, 4.5f); twitch = 0; snd(RSND_SPLASH);
        if (!(SV.tips & 4)) set_msg("WAIT FOR A BITE", 3); }
      break; }
    case PS_WAIT: {
      waitT += dt;
      if (wh > 0) { lx -= wh * 0.6f; ly -= wh * 0.9f; twitch = minf(1.5f, twitch + wh * 0.06f); SV.tips |= 4; }
      else if (wh < 0) { ly += -wh * 0.3f; }
      twitch = maxf(0, twitch - dt * 0.5f);
      ly += 20 * dt; ly = clampf(ly, WY + 3, BOT - 2);
      if (lx < 76) { set_msg("REELED IN WITH NOTHING", 1.6f); lostKind = 0; pstate = PS_LOST; st = 0; F.on = 0; break; }
      if (!F.on) { spawnT -= dt * (1 + twitch); if (spawnT <= 0) spawn_fish(); if (waitT > 28) { set_msg("NOTHING IS BITING HERE", 1.8f); pstate = PS_LOST; st = 0; break; } }
      if (F.on) {
        F.t += dt;
        if (F.state == FA_COME) {
          float dx = lx - F.x; F.dir = dx > 0 ? 1 : -1; float sp = 34; F.x += signf(dx) * minf(fabs_(dx), sp * dt); F.y += (ly - F.y) * minf(1, dt * 2);
          if (fabs_(dx) < 3 + fish_px(F.sp, F.len) / 2) { F.state = F.nib ? FA_NIBBLE : FA_BITE; F.t = 0; F.nextT = rng_r(&rg, 0.5f, 1.1f); if (!F.nib) snd(RSND_BITE); }
        } else if (F.state == FA_NIBBLE) {
          F.x = lx - F.dir * (fish_px(F.sp, F.len) / 2 + 1); F.y = ly;
          if (F.t > F.nextT) { snd(RSND_NIBBLE); F.nib--; F.t = 0; F.nextT = rng_r(&rg, 0.5f, 1.0f); if (F.nib <= 0) { F.state = FA_BITE; snd(RSND_BITE); F.t = 0; } }
          if (press) { F.state = FA_LEAVE; F.t = 0; set_msg("TOO SOON - IT GOT SCARED", 1.5f); snd(RSND_DENY); spawnT = rng_r(&rg, 2, 4); }
        } else if (F.state == FA_BITE) {
          F.x = lx - F.dir * (fish_px(F.sp, F.len) / 2 + 1); F.y = ly;
          if (press) { hook_fish(); break; }
          if (F.t > bite_window()) { F.state = FA_LEAVE; F.t = 0; set_msg("MISSED IT", 1.2f); snd(RSND_ESCAPE); spawnT = rng_r(&rg, 2, 4); }
        } else {
          F.x -= F.dir * 70 * dt; if (F.x < 60 || F.x > 340) { F.on = 0; }
        }
      } else if (press) { twitch = minf(1.5f, twitch + 0.3f); ly -= 3; }
      break; }
    case PS_FIGHT: {
      const Fish *f = &FISH[F.sp];
      float frac = f->maxL > f->minL ? (float)(F.len - f->minL) / (f->maxL - f->minL) : 0.5f;
      float S = f->str / 100.f * (0.8f + 0.4f * frac);
      runT -= dt;
      if (runT <= 0) {
        running = !running;
        if (running) { runT = rng_r(&rg, 0.6f, 1.2f + S); runP = rng_r(&rg, 0.75f, 1.f); float a = rng_r(&rg, -0.9f, 0.9f); runDX = cos_(a); runDY = sin_(a) * 0.6f; if (F.x < 120) runDX = fabs_(runDX); snd(RSND_STRAIN); }
        else { runT = rng_r(&rg, 0.8f, 2.2f) * (1.4f - 0.5f * stam); runP = 0.22f; }
      }
      float P = S * runP * (0.35f + 0.65f * stam);
      float R = clampf(Rs, -1.5f, 2.5f);
      float ls = line_str();
      float tt;
      if (R >= 0) tt = (0.16f + 0.55f * P + 0.30f * R * (0.45f + P)) / ls;
      else tt = (0.16f + 0.55f * P) * clampf(1 + R * 0.9f, 0, 1) / ls;
      tens += (tt - tens) * minf(1, dt * 7);
      /* the fish moves: pulled in by reeling, away when it runs */
      float cx = CATCHX - F.x, cy = WY + 4 - F.y, d = hyp(cx, cy); if (d < 1) d = 1;
      float vin = R * 26 * reel_mul() * (1 - 0.5f * minf(P, 1)), vout = P * 40;
      if (R < 0) vin = R * 30 - P * 20;   /* letting line out: the fish takes it */
      F.x += cx / d * vin * dt; F.y += cy / d * vin * dt * 0.8f;
      F.x += runDX * vout * dt * (running ? 1 : 0.2f); F.y += runDY * vout * dt * (running ? 1 : 0.2f);
      F.y = clampf(F.y, WY + 5, BOT - 2); if (F.x < CATCHX) F.x = CATCHX;
      F.dir = (running ? runDX : -cx) > 0 ? 1 : -1;
      stam -= dt * (0.02f + 0.11f * clampf(tens, 0, 1.2f)) * 9.f / f->stam; if (stam < 0) stam = 0;
      bendA = clampf(tens, 0, 1.1f) * 0.55f;
      if (tens > 1.0f) { overT += dt; if (overT > 0.45f) { lose_fish(1); break; } } else overT = maxf(0, overT - dt * 0.8f);
      if (tens < 0.12f) { slackT += dt; if (slackT > 2.2f) { lose_fish(2); break; } } else slackT = maxf(0, slackT - dt * 2);
      if (F.x > 318) { lose_fish(3); break; }
      if (d < 12) { land_fish(); SV.tips |= 2; break; }
      break; }
    case PS_LOST:
      bendA *= 0.9f; if (F.on && F.state == FA_LEAVE) { F.x += (F.x > 160 ? 1 : 1) * 80 * dt; if (F.x > 340) F.on = 0; }
      if (st > 1.6f || (press && st > 0.4f)) end_cast();
      break;
  }
  blinkT -= dt; if (blinkT < 0) blinkT = 2.5f + rng_f(&rg) * 3;
}
static void draw_play(void) {
  int s = SV.daySpot;
  draw_sky(s); draw_shore(s); draw_water(s); draw_dock();
  if (!SV.lowfx && pstate != PS_FIGHT) for (int i = 0; i < 2; i++) draw_fish((int)AMB[i].x, (int)AMB[i].y + i * 10, s * 5 + i, AMB[i].len, AMB[i].v > 0 ? 1 : -1, 1);
  draw_tansy(); draw_rod();
  float tx, ty; rod_tip(&tx, &ty);
  if (pstate == PS_READY) { line((int)tx, (int)ty, (int)tx, (int)ty + 10, WHITE); circf((int)tx, (int)ty + 11, 1, RED); }
  if (pstate == PS_FLY || pstate == PS_WAIT) {
    int ex = iround(lx), ey = iround(ly);
    if (pstate == PS_WAIT) { int sxp = iround(lx + (tx - lx) * 0.15f); line((int)tx, (int)ty, sxp, WY, WHITE); line(sxp, WY, ex, ey, SURF); }
    else line((int)tx, (int)ty, ex, ey, WHITE);
    if (F.on && pstate == PS_WAIT && F.state == FA_BITE) ey += 2;
    circf(ex, ey, 1, RED); pset(ex, ey - 2, ORANGE);
  }
  if (F.on) {
    int L = fish_px(F.sp, F.len), fx = iround(F.x), fy = iround(F.y);
    int sil = pstate == PS_WAIT && F.state != FA_BITE;
    if (pstate == PS_FIGHT) { int mx = fx + F.dir * (L / 2 - L / 6); if (fy < WY + 14) ellf(fx, WY, 6 + (int)(T * 20) % 4, 1, WHITE); line((int)tx, (int)ty, mx, fy, tens > 0.9f ? ORANGE : WHITE); }
    draw_fish(fx, fy, F.sp, L, F.dir, sil && SV.level < 4);
    if (pstate == PS_WAIT && F.state == FA_BITE) { textc(iround(lx), iround(ly) - 22, "!", YELLOW, 2, 1); }
  }
  if (pstate == PS_LOST && lostKind == 1 && st < 0.8f) { line((int)tx, (int)ty, (int)tx + 20, (int)ty + 30 + (int)(st * 40), WHITE); }
  hud(); panel_bg();
  if (pstate == PS_READY) power_bar();
  else if (pstate == PS_FIGHT) tension_bar();
  else if (pstate == PS_WAIT) { if (F.on && F.state == FA_BITE) hint_line("PRESS NOW!"); else hint_line("SPIN: MOVE LURE   PRESS: STRIKE"); }
  else if (pstate == PS_FLY) hint_line("...");
  else hint_line(" ");
  if (msgT > 0 && msg[0] && scene == SC_PLAY) { int w = tw(msg, 1) + 12; panel(SW / 2 - w / 2, 22, w, 16, INK, SANDY, ABYSS); textc(SW / 2, 25, msg, WHITE, 1, 0); }
}

/* ================= menus ================= */
static int nav = 0, menuAcc = 0;
static void title_art(void) {
  draw_sky(0); draw_shore(0); draw_water(0); draw_dock(); draw_tansy(); bendA = 0.1f; draw_rod();
  float tx, ty; rod_tip(&tx, &ty); line((int)tx, (int)ty, 120, WY, WHITE); line(120, WY, 122, 160, SURF); circf(122, 161, 1, RED);
  draw_fish(140, 162, 1, 26, -1, 0);
}
static void menu_list(int x, int y, const char *const *items, int n, int cur, const u8 *dim) {
  for (int i = 0; i < n; i++) { int c = dim && dim[i] ? STONE : (i == cur ? YELLOW : WHITE); if (i == cur) text(x - 12, y + i * 14, ">", YELLOW, 1); text(x, y + i * 14, items[i], c, 1); }
}
static void title_tick(u32 pr) {
  sel = (sel + nav + 4 * 8) % 4;
  if (nav) snd(RSND_MENU);
  if (pr & (RB_CENTER | RB_PLAY)) {
    snd(RSND_MENU);
    if (sel == 0) { if (SV.inDay) { scene = SC_PLAY; ready_cast(); rg.s = SV.rng ^ (SV.cast * 7919u); } else { scene = SC_SPOTS; sel = SV.lastSpot; } }
    else if (sel == 1) { scene = SC_JOURNAL; page = 0; sel = 0; }
    else if (sel == 2) { scene = SC_HELP; page = 0; helpFrom = SC_TITLE; }
    else { SV.mute = !SV.mute; sndMute = SV.mute; save_now(); }
  }
  if (pr & RB_RIGHT) { scene = SC_JOURNAL; page = 0; sel = 0; }
}
static void draw_title(void) {
  title_art(); rectf(0, 0, SW, 16, INK);
  textc(SW / 2 + 2, 26, "REELBROOK", ABYSS, 3, 0); textc(SW / 2, 24, "REELBROOK", YELLOW, 3, 0);
  panel(186, 112, 126, 76, INK, SANDY, ABYSS);
  const char *items[4] = { SV.inDay ? "Carry on" : "Go fishing", "Journal", "How to play", SV.mute ? "Sound: off" : "Sound: on" };
  menu_list(204, 120, items, 4, sel, 0);
  char b[48] = { 0 }; scat(b, "ANGLER LV "); sputi(b, SV.level, 0); text(4, 3, b, MIST, 1);
  b[0] = 0; scat(b, "BEST DAY $"); sputu(b, SV.bestDay); textr(316, 3, b, YELLOW, 1);
  panel_bg(); b[0] = 0; sputi(b, species_caught(), 0); scat(b, "/20 FISH IN THE JOURNAL"); hint_line(b);
}
static void spots_tick(u32 pr) {
  sel = (sel + nav + NSPOT * 8) % NSPOT; if (nav) snd(RSND_MENU);
  if (pr & RB_LEFT) { scene = SC_TITLE; sel = 0; snd(RSND_MENU); return; }
  if (pr & (RB_CENTER | RB_PLAY)) { if (spot_open(sel)) { snd(RSND_MENU); start_day(sel); } else snd(RSND_DENY); }
}
static void draw_spots(void) {
  draw_sky(sel); draw_shore(sel); draw_water(sel); draw_dock(); draw_tansy();
  hud(); text(4, 3, "WHERE TO FISH TODAY?", WHITE, 1);
  panel(40, 26, 272, 92, INK, SANDY, ABYSS);
  for (int i = 0; i < NSPOT; i++) {
    int y = 34 + i * 20, open = spot_open(i), n = 0; for (int k = 0; k < 5; k++) if (SV.count[i * 5 + k]) n++;
    if (i == sel) text(46, y, ">", YELLOW, 1);
    text(58, y, SPOT_NAME[i], open ? (i == sel ? YELLOW : WHITE) : STONE, 1);
    char b[24] = { 0 };
    if (open) { sputi(b, n, 0); scat(b, "/5"); textr(304, y, b, n == 5 ? GOLD : MIST, 1); }
    else { scat(b, "NEED "); sputi(b, SPOT_NEED[i], 0); scat(b, " KINDS"); textr(304, y + 0, b, STONE, 1); }
  }
  panel_bg();
  char b[48] = { 0 }; scat(b, "A DAY HERE: "); sputi(b, casts_per_day(), 0); scat(b, " CASTS"); hint_line(b);
}
static void pause_tick(u32 pr) {
  sel = (sel + nav + 3 * 8) % 3; if (nav) snd(RSND_MENU);
  if (pr & RB_LEFT) { scene = SC_PLAY; snd(RSND_MENU); return; }
  if (pr & (RB_CENTER | RB_PLAY)) { snd(RSND_MENU);
    if (sel == 0) scene = SC_PLAY;
    else if (sel == 1) { scene = SC_HELP; page = 0; helpFrom = SC_PAUSE; }
    else { scene = SC_TITLE; sel = 0; save_now(); } }
}
static void draw_pause(void) {
  draw_play();
  panel(90, 70, 140, 66, INK, SANDY, ABYSS); textc(160, 76, "PAUSED", YELLOW, 1, 0);
  const char *items[3] = { "Resume", "How to play", "Save and quit" }; menu_list(112, 92, items, 3, sel, 0);
}
static float gdt_(void);
static void card_tick(u32 pr) {
  st += gdt_();
  if ((pr & (RB_CENTER | RB_PLAY | RB_LEFT)) && st > 0.4f) { snd(RSND_MENU); scene = SC_PLAY; end_cast(); }
}
static void draw_card(void) {
  draw_play();
  panel(40, 24, 240, 170, INK, GOLD, ABYSS);
  const Fish *f = &FISH[cardFish];
  textc(160, 32, cardNew ? "NEW FISH!" : cardRec ? "NEW RECORD!" : "CAUGHT!", cardNew ? GOLD : cardRec ? ORANGE : WHITE, 1, 0);
  ditherr(48, 48, 224, 62, MIDW, SHALW, 6);
  int L = fish_px(cardFish, cardLen) * 5 / 2; if (L < 60) L = 60; if (L > 150) L = 150;
  draw_fish(160, 79, cardFish, L, 1, 0);
  textc(160, 116, f->name, YELLOW, 1, 0);
  char b[48] = { 0 }; sputi(b, cardLen, 0); scat(b, " CM   $"); sputi(b, cardVal, 0); textc(160, 130, b, WHITE, 1, 0);
  textwc(160, 146, f->note, MIST, 28, 0);
  if (cardLvUp) { b[0] = 0; scat(b, "LEVEL "); sputi(b, cardLvUp, 0); scat(b, ": "); scat(b, LEVEL_GIFT[cardLvUp]); textc(160, 176, b, LFROG, 1, 0); }
}
static void dayend_tick(u32 pr) {
  st += gdt_();
  sel = (sel + nav + 2 * 8) % 2; if (nav) snd(RSND_MENU);
  if ((pr & (RB_CENTER | RB_PLAY)) && st > 0.5f) { snd(RSND_MENU); if (sel == 0) start_day(SV.lastSpot); else { scene = SC_TITLE; sel = 0; } }
  if (pr & RB_LEFT) { scene = SC_TITLE; sel = 0; }
}
static void draw_dayend(void) {
  int s = SV.lastSpot; draw_sky(s); draw_shore(s); draw_water(s); draw_dock(); draw_tansy();
  rectf(0, 0, SW, 16, INK); text(4, 3, "END OF THE DAY", WHITE, 1); char b[48] = { 0 }; scat(b, SPOT_NAME[s]); textr(316, 3, b, MIST, 1);
  panel(70, 22, 244, 190, INK, SANDY, ABYSS);
  b[0] = 0; scat(b, "TODAY  $"); sputu(b, SV.lastDay); textc(192, 28, b, YELLOW, 2, 0);
  if (SV.lastDay >= SV.bestDay && SV.lastDay > 0) textc(192, 50, "BEST DAY YET!", GOLD, 1, 0);
  else { b[0] = 0; scat(b, "BEST DAY $"); sputu(b, SV.bestDay); textc(192, 50, b, MIST, 1, 0); }
  int n = SV.dayCount; if (!n) textc(192, 90, "No fish today. Tomorrow!", WHITE, 1, 0);
  for (int i = 0; i < n && i < 8; i++) { int y = 66 + i * 12; b[0] = 0; scat(b, FISH[SV.dayFish[i]].name); text(84, y, b, WHITE, 1); b[0] = 0; sputi(b, SV.dayLen[i], 0); scat(b, " CM"); textr(304, y, b, MIST, 1); }
  if (n > 8) { b[0] = 0; scat(b, "AND "); sputi(b, n - 8, 0); scat(b, " MORE"); text(84, 66 + 96, b, MIST, 1); }
  /* level bar */
  b[0] = 0; scat(b, "ANGLER LV "); sputi(b, SV.level, 0); text(84, 168, b, LFROG, 1);
  int bw = 110; rectf(194, 169, bw, 8, DARKG); if (SV.level < MAXLV) rectf(194, 169, (int)(bw * (float)SV.xp / xp_need(SV.level)), 8, LFROG); else rectf(194, 169, bw, 8, GOLD);
  const char *items[2] = { "Fish again", "Back to title" };
  for (int i = 0; i < 2; i++) { int x = 96 + i * 110; if (i == sel) text(x - 10, 190, ">", YELLOW, 1); text(x, 190, items[i], i == sel ? YELLOW : WHITE, 1); }
  panel_bg(); b[0] = 0; sputi(b, SV.dayNew, 0); scat(b, " NEW IN THE JOURNAL TODAY"); hint_line(b);
}
static void journal_tick(u32 pr) {
  sel = (sel + nav + 5 * 8) % 5; if (nav) snd(RSND_MENU);
  if (pr & RB_RIGHT) { page = (page + 1) % NSPOT; snd(RSND_MENU); }
  if (pr & (RB_CENTER | RB_PLAY)) { page = (page + 1) % NSPOT; snd(RSND_MENU); }
  if (pr & RB_LEFT) { scene = SC_TITLE; sel = 1; snd(RSND_MENU); }
}
static void draw_journal(void) {
  rectf(0, 0, SW, SH, WOOD1); ditherr(0, 0, SW, SH, WOOD1, WOOD0, 3);
  panel(8, 20, 304, 192, SANDY, WOOD0, WOOD0);
  rectf(0, 0, SW, 16, INK); char b[48] = { 0 }; scat(b, "JOURNAL: "); scat(b, SPOT_NAME[page]); text(4, 3, b, WHITE, 1);
  b[0] = 0; sputi(b, species_caught(), 0); scat(b, "/20"); textr(316, 3, b, YELLOW, 1);
  for (int i = 0; i < 5; i++) {
    int f = page * 5 + i, y = 26 + i * 37, got = SV.count[f] > 0;
    if (i == sel) recto(12, y - 2, 296, 35, WOOD0);
    rectf(16, y, 72, 30, got ? SHALW : WOOD2);
    draw_fish(52, y + 15, f, is_legend(f) ? 44 : 34, 1, !got);
    if (got) { text(96, y + 2, FISH[f].name, INK, 1); b[0] = 0; scat(b, "BEST "); sputi(b, SV.bestLen[f], 0); scat(b, " CM  X"); sputi(b, SV.count[f], 0); text(96, y + 16, b, WOOD0, 1); }
    else if (i == sel || 1) { text(96, y + 2, is_legend(f) ? "??? (a legend)" : "???", WOOD0, 1); if (is_legend(f)) text(96, y + 16, spot_others_done(page) ? "It is out there now" : "Catch the other four", WOOD1, 1);
      else { b[0] = 0; const Fish *q = &FISH[f]; scat(b, q->dhi <= 55 ? "NEAR THE TOP" : q->dlo >= 60 ? "DOWN DEEP" : "MIDDLE WATER"); text(96, y + 16, b, WOOD1, 1); } }
  }
  rectf(0, PANY + 0, SW, SH - PANY, INK); hint_line(">> OR PRESS: NEXT WATER   <<: BACK");
}
static const char *HELP[3] = {
  "Tansy the frog fishes from her dock. Each day you get a few casts. Press when the bar is full to cast far. Far and deep water hold the big fish.",
  "Wait for a bite. Spin clockwise to pull the lure in and up, which tempts fish. When a fish bites and the ! shows, press to strike. Too early and it swims off.",
  "Spin clockwise to reel. Keep the needle in the green: when the fish runs, stop or spin back to give it line. Too tight snaps it, too slack lets it go. Catch fish to level up and open new waters." };
static void help_tick(u32 pr) {
  if (pr & (RB_CENTER | RB_PLAY | RB_RIGHT)) { snd(RSND_MENU); page++; if (page >= 3) { scene = helpFrom; page = 0; } }
  if (pr & RB_LEFT) { snd(RSND_MENU); scene = helpFrom; page = 0; }
}
static void draw_help(void) {
  title_art(); rectf(0, 0, SW, 16, INK); text(4, 3, "HOW TO PLAY", WHITE, 1);
  char b[16] = { 0 }; sputi(b, page + 1, 0); scat(b, "/3"); textr(316, 3, b, MIST, 1);
  panel(20, 24, 280, 110, INK, SANDY, ABYSS); textwc(160, 34, HELP[page], WHITE, 32, 0);
  panel_bg(); hint_line("PRESS: NEXT   <<: BACK");
}

/* ================= main entry points ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float gdt = 1.f / 30;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.level = 1; SV.rng = 0x1234567u; }
void rb_init(uint32_t seed) {
  rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; rg.s = SV.rng; make565(PAL);
  scene = SC_TITLE; sel = 0;
}
static float gdt_(void) { return gdt; }
void rb_wheel(int ticks) { wheelAcc += ticks; }
void rb_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt; gdt = dt;
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 4; menuAcc -= nav * 4; wh = 0; }
  switch (scene) {
    case SC_TITLE: title_tick(pr); break;
    case SC_SPOTS: spots_tick(pr); break;
    case SC_PLAY: play_tick(pr, wh, dt); break;
    case SC_PAUSE: pause_tick(pr); break;
    case SC_CARD: card_tick(pr); break;
    case SC_DAYEND: dayend_tick(pr); break;
    case SC_JOURNAL: journal_tick(pr); break;
    case SC_HELP: help_tick(pr); break;
  }
  switch (scene) {
    case SC_TITLE: draw_title(); break;
    case SC_SPOTS: draw_spots(); break;
    case SC_PLAY: draw_play(); break;
    case SC_PAUSE: draw_pause(); break;
    case SC_CARD: draw_card(); break;
    case SC_DAYEND: draw_dayend(); break;
    case SC_JOURNAL: draw_journal(); break;
    case SC_HELP: draw_help(); break;
  }
}
int rb_music(void) {
  switch (scene) { case SC_PLAY: case SC_PAUSE: case SC_CARD: return 2 + SV.daySpot; case SC_DAYEND: return 0; default: return 1; }
}
int rb_next_sound(void) { return pop_sound(); }
const uint8_t *rb_framebuffer(void) { return fb; }
const uint32_t *rb_palette(void) { return PAL; }
const uint16_t *rb_palette565(void) { return PAL565; }
void rb_force_full(void) { tilesValid = 0; }
void rb_set_lowfx(int on) { SV.lowfx = (u8)on; }
int rb_dirty_rects(RbRect *out, int max) { return dirty_rects_impl(out, max); }
uint8_t *rb_save_data(void) { return (uint8_t *)&SV; }
uint32_t rb_save_size(void) { return sizeof SV; }
int rb_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int rb_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.level < 1) SV.level = 1; if (SV.level > MAXLV) SV.level = MAXLV;
  if (SV.daySpot >= NSPOT) { SV.daySpot = 0; SV.inDay = 0; } if (SV.lastSpot >= NSPOT) SV.lastSpot = 0;
  if (SV.xp > 9999999u) SV.xp = 0; if (SV.bestDay > 9999999u) SV.bestDay = 0; if (SV.lastDay > 9999999u) SV.lastDay = 0;
  if (SV.dayVal > 9999999u) SV.dayVal = 0; if (SV.totalVal > 999999999u) SV.totalVal = 0;
  if (SV.dayCount > 12) SV.dayCount = 12; for (int i = 0; i < 12; i++) if (SV.dayFish[i] >= NFISH) SV.dayFish[i] = 0;
  if (SV.castsMax < 5 || SV.castsMax > 9) SV.castsMax = (u8)casts_per_day(); if (SV.cast >= SV.castsMax) SV.inDay = 0;
  sndMute = SV.mute; scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef RB_TEST
int rbt_scene(void) { return scene; }
int rbt_pstate(void) { return pstate; }
int rbt_fish_state(void) { return F.on ? F.state : -1; }
int rbt_fish_sp(void) { return F.sp; }
float rbt_tension(void) { return tens; }
int rbt_running(void) { return running; }
float rbt_stam(void) { return stam; }
float rbt_power(void) { return power; }
float rbt_depth(void) { return lure_depth(); }
int rbt_level(void) { return SV.level; }
void rbt_setlevel(int l) { SV.level = (u8)l; }
void rbt_scene_set(int s) { scene = s; }
void rbt_start_day(int s) { start_day(s); }
void rbt_catchall(int n) { for (int i = 0; i < n && i < NFISH; i++) if (!SV.count[i]) { SV.count[i] = 1; SV.bestLen[i] = FISH[i].minL; } }
int rbt_species(void) { return species_caught(); }
int rbt_count(int i) { return SV.count[i]; }
u32 rbt_dayval(void) { return SV.dayVal; }
u32 rbt_lastday(void) { return SV.lastDay; }
int rbt_lostkind(void) { return lostKind; }
void rbt_seed(u32 s) { rg.s = s | 1; }
/* forces one fish onto the line for fight tests */
void rbt_force_fight(int sp, int len) { scene = SC_PLAY; pstate = PS_WAIT; F.on = 1; F.sp = sp; F.len = len; F.x = 250; F.y = 170; F.dir = 1; lx = 250; ly = 170; hook_fish(); }
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  return at;
}
