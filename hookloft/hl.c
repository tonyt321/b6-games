/* Hookloft engine. See hl.h. Plain C99, single file, no libc, no heap.
 * Tilly the mouse acrobat crosses the rafters of four old lofts by swinging from hook to hook:
 * one press jumps, throws the rope to the nearest hook, or lets go. */
#include "hl.h"
#ifdef HL_TEST
#define GAME_TEST
#endif
#ifdef HL_FREESTANDING
#define GAME_FREESTANDING
#endif
#define SW HL_W
#define SH HL_H
typedef HlRect DRect;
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
  0x0b0a12, 0x1a1830, 0x2e2650, 0x523a7a, 0x3a2216, 0x5e3a22, 0x8a5a32, 0xb98a52,
  0xb08a2a, 0xe0b84a, 0xf6e08a, 0x3c4250, 0x5e6678, 0x8c94a8, 0x2a4a8a, 0x5a8ad0,
  0xf4f0d8, 0xffffff, 0x8a6a1a, 0xd8b040, 0xa04a2a, 0xd8323a, 0xf49ab0, 0x6e6670,
  0xa49cae, 0xd8d2e0, 0x3e9a4c, 0x3a6ae0, 0x3ab0a8, 0xf2c632, 0xe8782a, 0xffe0a0 };
enum { INK, NIGHT, DUSK, PLUM, WOOD0, WOOD1, WOOD2, WOOD3, HAY0, HAY1, HAY2, STONE0, STONE1, STONE2, SKY0, SKY1,
  MOON, WHITE, BRASS0, BRASS1, RUST, RED, PINK, MOUSE0, MOUSE1, MOUSE2, GREEN, BLUE, TEAL, GOLD, ORANGE, LAMP };

/* ================= world ================= */
#define G 620.f       /* gravity, px/s^2 */
#define REACH 100.f   /* how far the rope reaches */
#define FEET 19.f     /* from Tilly's hands (the rope end) down to her feet */
#define BEAMY 26      /* the beam the hooks hang from */
#define LEAPVX 150.f
#define LEAPVY -300.f
#define STEP (1.f / 120)
#define BREAK_T 1.1f  /* a rusty hook gives way this long after you grab it */
#define MAXH 8
#define MAXP 3
#define MAXS 8
#define NLOFT 4
enum { HK_PLAIN, HK_RUSTY, HK_SLIDE };
enum { M_STAND, M_FLY, M_HANG, M_DONE, M_DEAD };
typedef struct { float x0, y, amp, spd, ph; u8 type, pad[3]; } Hook;
typedef struct { float x, y, w; } Plat;
typedef struct { float x, y; u8 kind, got, pad[2]; } Seed;   /* kind 0 seed, 1 golden acorn */
typedef struct { int mode, hook, plat; float x, y, vx, vy, th, om, L, grabT; u32 alive; } Body;
static Hook H[MAXH]; static int nH;
static Plat P[MAXP]; static int nP;      /* P[0] start, P[1] goal, P[2] an optional ledge */
static Seed SD[MAXS]; static int nS;
static int loft = 0;
static const char *LOFT_NAME[NLOFT] = { "Barn Loft", "Clock Attic", "Mill Tower", "Moonlit Rafters" };

static float hook_x(int i, float t) { const Hook *h = &H[i]; return h->type == HK_SLIDE ? h->x0 + h->amp * sin_(t * h->spd + h->ph) : h->x0; }
/* which hook a press would grab: the nearest one in reach above Tilly, preferring hooks ahead of her */
static int grab_target(const Body *b, float t) {
  int best = -1, bestAhead = -1; float bd = 1e9f, bda = 1e9f;
  for (int i = 0; i < nH; i++) {
    if (!(b->alive & (1u << i))) continue;
    float hx = hook_x(i, t), hy = H[i].y; if (hy > b->y - 6) continue;
    float d = hyp(hx - b->x, hy - b->y); if (d > REACH) continue;
    if (hx >= b->x - 10) { if (d < bda) { bda = d; bestAhead = i; } }
    if (d < bd) { bd = d; best = i; }
  }
  return bestAhead >= 0 ? bestAhead : best;
}
static void attach(Body *b, int i, float t) {
  float hx = hook_x(i, t), hy = H[i].y, dx = b->x - hx, dy = b->y - hy;
  float L = hyp(dx, dy); if (L < 20) L = 20;
  b->th = atan2_(dx, dy); float c = cos_(b->th), s = sin_(b->th);
  b->om = (b->vx * c - b->vy * s) / L; b->L = L; b->hook = i; b->mode = M_HANG; b->grabT = 0;
}
static void release(Body *b) {
  b->mode = M_FLY; b->vy -= 15;
}
static void leap(Body *b) { b->mode = M_FLY; b->vx = LEAPVX; b->vy = LEAPVY; }
/* one press: returns what happened (0 nothing, 1 jumped, 2 grabbed, 3 let go, 4 missed) */
static int act(Body *b, float t) {
  if (b->mode == M_STAND) { leap(b); return 1; }
  if (b->mode == M_HANG) { release(b); return 3; }
  if (b->mode == M_FLY) { int i = grab_target(b, t); if (i < 0) return 4; attach(b, i, t); return 2; }
  return 0;
}
static int land_check(Body *b, float py) {
  float feet = b->y + FEET, pfeet = py + FEET;
  for (int p = 0; p < nP; p++) {
    if (b->x < P[p].x - 3 || b->x > P[p].x + P[p].w + 3) continue;
    if (pfeet <= P[p].y + 1 && feet >= P[p].y) { b->y = P[p].y - FEET; b->vx = b->vy = 0; b->mode = p == 1 ? M_DONE : M_STAND; b->plat = p; return 1; }
  }
  return 0;
}
/* advances the body one fixed step; returns 1 when a rusty hook broke */
static int body_step(Body *b, float t) {
  float dt = STEP;
  if (b->mode == M_HANG) {
    int i = b->hook; float hx = hook_x(i, t), hy = H[i].y, py = b->y;
    b->om += (-(G / b->L) * sin_(b->th) - 0.04f * b->om) * dt; b->th += b->om * dt;
    float s = sin_(b->th), c = cos_(b->th);
    b->x = hx + b->L * s; b->y = hy + b->L * c; b->vx = b->L * b->om * c; b->vy = -b->L * b->om * s;
    if (H[i].type == HK_SLIDE) b->vx += H[i].amp * H[i].spd * cos_(t * H[i].spd + H[i].ph);
    b->grabT += dt;
    if (land_check(b, py)) return 0;
    if (H[i].type == HK_RUSTY && b->grabT > BREAK_T) { b->alive &= ~(1u << i); b->mode = M_FLY; return 1; }
    return 0;
  }
  if (b->mode == M_FLY) {
    float py = b->y;
    b->vy += G * dt; b->x += b->vx * dt; b->y += b->vy * dt;
    if (b->x < 6) { b->x = 6; b->vx = -b->vx * 0.3f; } if (b->x > SW - 6) { b->x = SW - 6; b->vx = -b->vx * 0.3f; }
    if (b->y < 18) { b->y = 18; if (b->vy < 0) b->vy = 0; }
    if (land_check(b, py)) return 0;
    /* bump into the side of a bale */
    for (int p = 0; p < nP; p++) if (b->y + FEET > P[p].y + 2 && b->x > P[p].x - 2 && b->x < P[p].x + P[p].w + 2) {
      if (b->vx > 0 && b->x - b->vx * dt <= P[p].x - 2 + 1) { b->x = P[p].x - 3; b->vx = -b->vx * 0.3f; }
      else if (b->vx < 0 && b->x - b->vx * dt >= P[p].x + P[p].w + 1) { b->x = P[p].x + P[p].w + 3; b->vx = -b->vx * 0.3f; } }
    if (b->y > SH + 30) b->mode = M_DEAD;
  }
  return 0;
}

/* ================= the solver: proves a stage can be crossed with the button alone ================= */
/* From each hold it tries letting go at every 1/30 s, and while flying it tries pressing at every 1/30 s.
 * A next hold only counts when at least `margin` different let-go moments reach it, so a stage never needs
 * frame-perfect timing. It only moves rightwards, which keeps the search small. */
#define SOLV_MAX_NODES 120
static int solvNodes, solvMargin;
typedef struct { Body b; float t; float score; int n, f0, f1, r0, rl; } Cand;
static int curRelFrame = 0, solvDepth = 0;
static int solve_from(Body b, float t, int depth);
static void add_cand(Cand *cs, int *nc, int key, const Body *b, float t) {
  float sc = 0.5f * (b->vx * b->vx + b->vy * b->vy) - G * b->y + b->x;
  for (int k = 0; k < *nc; k++) if (cs[k].b.mode == b->mode && (b->mode == M_HANG ? cs[k].b.hook == key : cs[k].b.plat == key)) {
    cs[k].n++; if (curRelFrame == cs[k].rl + 1) cs[k].rl = curRelFrame; else if (curRelFrame != cs[k].rl) { cs[k].r0 = cs[k].rl = curRelFrame; }
    if (cs[k].rl - cs[k].r0 > cs[k].f1 - cs[k].f0) { cs[k].f0 = cs[k].r0; cs[k].f1 = cs[k].rl; } if (sc > cs[k].score) { cs[k].b = *b; cs[k].t = t; cs[k].score = sc; } return; }
  if (*nc < 12) { cs[*nc].b = *b; cs[*nc].t = t; cs[*nc].score = sc; cs[*nc].n = 1; cs[*nc].f0 = cs[*nc].f1 = cs[*nc].r0 = cs[*nc].rl = curRelFrame; (*nc)++; }
}
/* simulates one flight; every 1/30 s it notes where a press would take Tilly */
static void explore_flight(Body b, float t, Cand *cs, int *nc, u32 *seenH, u32 *seenP, float fromX) {
  for (int f = 0; f < 120; f++) {
    for (int k = 0; k < 4; k++) { body_step(&b, t); t += STEP; if (b.mode != M_FLY) break; }
    if (b.mode == M_DEAD) return;
    if (b.mode == M_DONE || b.mode == M_STAND) { if (b.mode == M_DONE || (b.plat == 2 && P[2].x > fromX)) { if (!(*seenP & (1u << b.plat))) { *seenP |= 1u << b.plat; add_cand(cs, nc, b.plat, &b, t); } } return; }
    if (b.mode != M_FLY) return;
    int j = grab_target(&b, t);
    if (j >= 0 && hook_x(j, t) > fromX + 8 && !(*seenH & (1u << j))) { Body c = b; attach(&c, j, t); *seenH |= 1u << j; add_cand(cs, nc, j, &c, t); }
  }
}
/* replays one choice: let go (or leap) at `frame`, then press when `key` is the hook a press would grab */
static int resim(Body b, float t, int frame, int stand, const Cand *want, Body *out, float *tout) {
  if (stand) { t += frame * (1.f / 15); leap(&b); }
  else { for (int k = 0; k < frame * 4 && b.mode == M_HANG; k++) { body_step(&b, t); t += STEP; } if (b.mode != M_HANG) return 0; release(&b); }
  for (int f = 0; f < 120; f++) {
    for (int k = 0; k < 4; k++) { body_step(&b, t); t += STEP; if (b.mode != M_FLY) break; }
    if (b.mode == M_DONE || b.mode == M_STAND) { if (want->b.mode == b.mode && b.plat == want->b.plat) { *out = b; *tout = t; return 1; } return 0; }
    if (b.mode != M_FLY) return 0;
    int j = grab_target(&b, t);
    if (j >= 0 && want->b.mode == M_HANG && j == want->b.hook) { attach(&b, j, t); *out = b; *tout = t; return 1; }
  }
  return 0;
}
static Body resimFrom; static float resimT; static int resimStand;
static int solve_cands(Cand *cs, int nc, int depth) {
  /* each choice is judged from the middle of its widest window of working moments, like a player would aim */
  for (int k = 0; k < nc; k++) { Body o; float to; int mid = (cs[k].f0 + cs[k].f1) / 2; if (resim(resimFrom, resimT, mid, resimStand, &cs[k], &o, &to)) { cs[k].b = o; cs[k].t = to; } }
  for (int a = 0; a < nc; a++) for (int c = a + 1; c < nc; c++) if (cs[c].b.x > cs[a].b.x) { Cand tmp = cs[a]; cs[a] = cs[c]; cs[c] = tmp; }
  for (int k = 0; k < nc; k++) { if (cs[k].b.mode == M_DONE && cs[k].n >= solvMargin) { solvDepth = depth; return 1; } }
  for (int k = 0; k < nc; k++) if (cs[k].b.mode != M_DONE && cs[k].n >= solvMargin && solve_from(cs[k].b, cs[k].t, depth + 1)) return 1;
  return 0;
}
static int solve_from(Body b, float t, int depth) {
  if (b.mode == M_DONE) return 1;
  if (depth > 12 || ++solvNodes > SOLV_MAX_NODES) return 0;
  Cand cs[12]; int nc = 0; float fromX = b.mode == M_HANG ? hook_x(b.hook, t) : b.x; Body b0 = b; float t0 = t;
  if (b.mode == M_STAND) {
    /* leaping from a bale: try a few moments, since sliding hooks move */
    for (int w = 0; w < 24; w++) { u32 sh = 0, sp = 0; Body c = b; leap(&c); curRelFrame = w; explore_flight(c, t + w * (1.f / 15), cs, &nc, &sh, &sp, fromX - 30); }
    resimFrom = b0; resimT = t0; resimStand = 1; return solve_cands(cs, nc, depth);
  }
  /* hanging: let go at each 1/30 s for up to 3 s (or until a rusty hook gives way) */
  for (int f = 0; f < 90; f++) {
    Body c = b; u32 sh = 0, sp = 0; release(&c); curRelFrame = f; explore_flight(c, t, cs, &nc, &sh, &sp, fromX);
    for (int k = 0; k < 4; k++) { body_step(&b, t); t += STEP; }
    if (b.mode != M_HANG) { if (b.mode == M_DONE) { solvDepth = depth; return 1; } break; }
  }
  resimFrom = b0; resimT = t0; resimStand = 0; return solve_cands(cs, nc, depth);
}

/* ================= save ================= */
#define MAGIC 0x4b4f4f48u  /* "HOOK" */
#define VER 1
#define NLOOK 5
typedef struct {
  u32 magic; u16 ver; u8 mute, lowfx;
  u32 best, runs, totalSeeds, totalStages, rng;
  u16 bestStage; u8 look, tips; u8 seenLoft, pad[3];
} Save;
static Save SV; static int dirty = 0;
static const char *LOOK_NAME[NLOOK] = { "Red scarf", "Blue cap", "Star suit", "Night cape", "Golden bow" };
static const u16 LOOK_NEED[NLOOK] = { 0, 8, 16, 24, 40 };   /* best stage to unlock */
static int look_open(int i) { return SV.bestStage >= LOOK_NEED[i]; }

/* ================= run state ================= */
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER, SC_HELP, SC_LOOKS };
enum { PH_INTRO, PH_GO, PH_CLEAR, PH_FALL };
static int scene = SC_TITLE, sel = 0, page = 0, helpFrom = SC_TITLE, phase = PH_INTRO;
static float T = 0, simT = 0, acc = 0, phT = 0, missT = 0, creakT = 0;
static Body B; static int stage = 0, lives = 3, runSeeds = 0, stageSeeds = 0, newBest = 0, unlockLook = -1; static u32 score = 0, runSeed = 1;
static float stageTime = 0; static int clearBonus = 0;
static float trailX[6], trailY[6];

/* ================= stage making ================= */
static void stage_layout(Rng *r, int n, int easy) {
  float diff = clampf(n / 30.f, 0, 1);
  nP = 2; nH = 0; nS = 0;
  P[0].x = 0; P[0].w = 38; P[0].y = rng_r(r, 160, 190);
  float gw = easy ? 48 : 46 - 16 * diff; P[1].w = gw; P[1].x = SW - gw; P[1].y = rng_r(r, 150 - 20 * diff, 196);
  int ledge = !easy && n >= 4 && rng_f(r) < 0.3f;
  if (ledge) { nP = 3; P[2].w = 26; P[2].x = rng_r(r, 130, 170); P[2].y = rng_r(r, 160, 196); }
  float x = 62 + rng_r(r, 0, 12), endX = P[1].x - 18;
  while (x < endX && nH < MAXH) {
    Hook *h = &H[nH]; h->x0 = x; h->y = easy ? 64 : rng_r(r, 42, 96); h->type = HK_PLAIN; h->amp = 0; h->spd = 0; h->ph = 0;
    if (!easy && nH > 0) {
      float u = rng_f(r);
      if (u < 0.08f + 0.27f * diff && n >= 3) h->type = HK_RUSTY;
      else if (u < 0.16f + 0.5f * diff && n >= 6) { h->type = HK_SLIDE; h->amp = rng_r(r, 14, 22 + 16 * diff); h->spd = rng_r(r, 1.2f, 2.0f + diff); h->ph = rng_r(r, 0, TAU); }
    }
    nH++;
    float gap = easy ? 56 : rng_r(r, 50 + 18 * diff, 62 + 22 * diff);
    if (ledge && x < P[2].x && x + gap > P[2].x - 10) gap = P[2].x + P[2].w * 0.5f - x + rng_r(r, 30, 60);
    x += gap;
  }
  /* seeds hang along the way, and some stages hide a golden acorn up high */
  for (int i = 0; i + 1 < nH && nS < MAXS - 1; i++) { SD[nS].x = (H[i].x0 + H[i + 1].x0) * 0.5f + rng_r(r, -8, 8); SD[nS].y = (H[i].y + H[i + 1].y) * 0.5f + rng_r(r, 48, 80); SD[nS].kind = 0; SD[nS].got = 0; nS++; }
  if (nH) { SD[nS].x = H[0].x0 - 30; SD[nS].y = P[0].y - 50; SD[nS].kind = 0; SD[nS].got = 0; nS++; }
  if (!easy && rng_f(r) < 0.35f && nH >= 2) { int i = rng_i(r, nH - 1); SD[nS].x = (H[i].x0 + H[i + 1].x0) * 0.5f; SD[nS].y = 44; SD[nS].kind = 1; SD[nS].got = 0; nS++; }
  for (int i = 0; i < nS; i++) SD[i].y = clampf(SD[i].y, 30, 200);
}
static void start_body(void) { memset(&B, 0, sizeof B); B.mode = M_STAND; B.plat = 0; B.x = 22; B.y = P[0].y - FEET; B.alive = (1u << nH) - 1; simT = 0; acc = 0; for (int i = 0; i < 6; i++) { trailX[i] = B.x; trailY[i] = B.y; } }
static int buildTries = 0, dbgUnsolved = 0, dbgEasy = 0;
static int build_stage(int n) {
  Rng r; int ok = 0;
  for (int tries = 0; tries < 24 && !ok; tries++) { buildTries = tries;
    r.s = runSeed * 2654435761u + (u32)n * 7919u + (u32)tries * 104729u + 1;
    stage_layout(&r, n, tries >= 20);
    Body b; memset(&b, 0, sizeof b); b.mode = M_STAND; b.plat = 0; b.x = 22; b.y = P[0].y - FEET; b.alive = (1u << nH) - 1;
    solvNodes = 0; solvMargin = n < 5 ? 6 : n < 15 ? 5 : 4; solvDepth = 0;
    ok = solve_from(b, 0, 0);
    if (!ok) dbgUnsolved++; else if (tries < 20 && solvDepth < (n < 2 ? 1 : 2)) dbgEasy++;
    if (ok && tries < 20 && solvDepth < (n < 2 ? 1 : 2)) ok = 0;   /* too easy: needs more swings */
  }
  return ok;
}
static void start_stage(void) {
  loft = (stage / 5) % NLOFT; build_stage(stage); start_body(); phase = PH_INTRO; phT = 0; stageSeeds = 0; stageTime = 0; missT = 0;
  if (stage / 5 > SV.seenLoft) { SV.seenLoft = (u8)mini(stage / 5, 255); dirty = 1; }
}
static void start_run(void) {
  runSeed = SV.rng = SV.rng * 1664525u + 1013904223u; stage = 0; lives = 3; score = 0; runSeeds = 0; newBest = 0; unlockLook = -1;
  SV.runs++; dirty = 1; scene = SC_PLAY; start_stage();
}
static void end_run(void) {
  scene = SC_OVER; sel = 0; phT = 0;
  int oldBest = SV.bestStage;
  if (score > SV.best) { SV.best = score; newBest = 1; }
  if (stage > SV.bestStage) SV.bestStage = (u16)stage;
  for (int i = 0; i < NLOOK; i++) if (LOOK_NEED[i] > oldBest && look_open(i)) unlockLook = i;
  snd(newBest ? HSND_BEST : HSND_OVER); if (unlockLook >= 0) snd(HSND_UNLOCK);
  dirty = 1;
}

/* ================= drawing ================= */
static void wall(void) {
  int c0, c1, c2;
  if (loft == 0) { c0 = WOOD1; c1 = WOOD2; c2 = WOOD0; } else if (loft == 1) { c0 = PLUM; c1 = DUSK; c2 = NIGHT; } else if (loft == 2) { c0 = STONE1; c1 = STONE2; c2 = STONE0; } else { c0 = DUSK; c1 = PLUM; c2 = NIGHT; }
  for (int y = 16; y < SH; y++) ditherh(0, SW - 1, y, c0, c2, y > 150 ? mini(16, (y - 150) / 4) : 0);
  if (loft == 2) { /* stone blocks */ for (int y = 30; y < 200; y += 12) { hline(0, SW - 1, y, c2); for (int x = ((y / 12) & 1) * 14; x < SW; x += 28) vline(x, y, y + 11, c2); for (int x = ((y / 12) & 1) * 14 + 2; x < SW; x += 28) hline(x, x + 6, y + 1, c1); } }
  else for (int x = 0; x < SW; x += 22) { vline(x, 28, 200, c2); vline(x + 1, 28, 200, c1); for (int k = 0; k < 3; k++) { int ky = 40 + (int)(hash2(x, k + loft * 7) * 150); pset(x + 6 + k * 4, ky, c2); pset(x + 7 + k * 4, ky, c2); } }
  /* window or clock, never moving */
  int wx = 160, wy = 92;
  if (loft == 1) { circf(wx, wy, 34, WOOD0); circf(wx, wy, 30, MOON); for (int k = 0; k < 12; k++) { float a = k * TAU / 12; pset(wx + (int)(25 * cos_(a)), wy + (int)(25 * sin_(a)), INK); }
    line(wx, wy, wx, wy - 20, INK); line(wx, wy, wx + 13, wy + 6, INK); circf(wx, wy, 2, BRASS1); }
  else { int sky = loft == 3 ? NIGHT : loft == 2 ? SKY0 : SKY1; rectf(wx - 28, wy - 30, 56, 56, WOOD0); rectf(wx - 25, wy - 27, 50, 50, sky);
    if (loft == 3) { circf(wx + 8, wy - 10, 8, MOON); for (int k = 0; k < 7; k++) pset(wx - 22 + (int)(hash2(k, 4) * 44), wy - 24 + (int)(hash2(k, 5) * 44), WHITE); }
    else { ellf(wx - 6, wy - 8, 10, 4, WHITE); ellf(wx + 8, wy + 6, 8, 3, WHITE); if (loft == 0) rectf(wx - 25, wy + 13, 50, 10, GREEN); }
    vline(wx, wy - 27, wy + 22, WOOD0); hline(wx - 25, wx + 24, wy - 2, WOOD0); }
  /* rafters and the beam */
  for (int k = 0; k < 2; k++) { int sx = k ? SW - 1 : 0; for (int j = 0; j < 5; j++) line(sx, 16 + j, k ? SW - 60 : 60, BEAMY + j, WOOD0); }
  rectf(0, BEAMY - 6, SW, 8, loft == 2 ? STONE0 : WOOD0); hline(0, SW - 1, BEAMY - 6, loft == 2 ? STONE2 : WOOD2); hline(0, SW - 1, BEAMY + 1, INK);
  /* the drop below */
  for (int y = 200; y < SH; y++) ditherh(0, SW - 1, y, c2, INK, mini(16, (y - 200) / 2));
  if (loft == 0) for (int k = 0; k < 30; k++) pset((int)(hash2(k, 77) * SW), 214 + (int)(hash2(k, 78) * 20), HAY0);
}
static void bale(const Plat *p, int goal) {
  int x = (int)p->x, y = (int)p->y, w = (int)p->w;
  for (int px = x + 4; px < x + w - 4; px += 10) { rectf(px, y + 14, 4, SH - y - 14, WOOD0); vline(px + 1, y + 14, SH - 1, WOOD1); }
  rectf(x, y, w, 15, HAY1); hline(x, x + w - 1, y, HAY2); hline(x, x + w - 1, y + 14, HAY0); vline(x, y, y + 14, HAY0); vline(x + w - 1, y, y + 14, HAY0);
  for (int k = 0; k < w / 2; k++) { int sx = x + 1 + (int)(hash2(k, x) * (w - 2)), sy = y + 2 + (int)(hash2(k, y) * 10); pset(sx, sy, HAY0); pset(sx + 1, sy, HAY2); }
  hline(x, x + w - 1, y + 5, RED); hline(x, x + w - 1, y + 10, RED);
  if (goal) { int fx = x + w - 10; vline(fx, y - 22, y - 1, WOOD0); trif(fx + 1, y - 22, fx + 1, y - 12, fx + 10, y - 17, RED); }
}
static void draw_hook(int i) {
  int hx = iround(hook_x(i, simT)), hy = (int)H[i].y; int type = H[i].type;
  int alive = (B.alive >> i) & 1;
  if (type == HK_SLIDE) { int a = (int)H[i].amp; hline((int)H[i].x0 - a - 4, (int)H[i].x0 + a + 4, BEAMY + 2, STONE2); hline((int)H[i].x0 - a - 4, (int)H[i].x0 + a + 4, BEAMY + 3, STONE0); }
  if (!alive) { for (int y = BEAMY + 2; y < BEAMY + 10; y += 3) pset(hx, y, STONE1); return; }
  int shake = type == HK_RUSTY && B.mode == M_HANG && B.hook == i && ((int)(B.grabT * 20) & 1);
  hx += shake;
  for (int y = BEAMY + 2; y < hy - 3; y += 3) { pset(hx, y, STONE2); pset(hx, y + 1, STONE1); }
  int c = type == HK_RUSTY ? RUST : BRASS1, d = type == HK_RUSTY ? WOOD0 : BRASS0;
  circf(hx, hy - 4, 2, d); pset(hx, hy - 4, INK);
  vline(hx, hy - 2, hy + 3, c); pset(hx + 1, hy + 4, c); pset(hx + 2, hy + 4, c); pset(hx + 3, hy + 3, c); pset(hx + 3, hy + 2, d); pset(hx - 1, hy + 3, d);
  if (type == HK_SLIDE) { rectf(hx - 3, BEAMY, 7, 3, STONE2); }
}
static void draw_seed(const Seed *s) {
  if (s->got) return; int x = iround(s->x), y = iround(s->y);
  if (s->kind) { ellf(x, y + 1, 4, 4, GOLD); rectf(x - 4, y - 4, 9, 3, WOOD1); pset(x, y - 6, WOOD0); pset(x - 1, y, WHITE); }
  else { ellf(x, y, 2, 3, HAY1); pset(x - 1, y - 1, HAY2); pset(x, y + 3, HAY0); }
}
/* Tilly: drawn around her hands (the rope end), tilted along the rope */
static const u8 LOOKC[NLOOK][2] = { { RED, RED }, { BLUE, BLUE }, { GOLD, TEAL }, { NIGHT, PLUM }, { GOLD, ORANGE } };
static void draw_tilly(float hx, float hy, float ang, int pose, int face) {
  float dx = sin_(ang), dy = cos_(ang), rx = cos_(ang), ry = -sin_(ang);
  #define P2(a, b) (int)floor_(hx + dx * (a) + rx * (b) + 0.5f), (int)floor_(hy + dy * (a) + ry * (b) + 0.5f)
  int c1 = LOOKC[SV.look][0], c2 = LOOKC[SV.look][1];
  /* tail */
  for (int k = 0; k < 9; k++) { float a = 13 + k * 0.6f, b = -face * (4 + k * 1.1f); float w = sin_(T * 6 + k * 0.6f) * 1.2f; int X, Y; X = (int)(hx + dx * (a + w) + rx * b); Y = (int)(hy + dy * (a + w) + ry * b); pset(X, Y, PINK); }
  /* arms */
  if (pose == 0) { int ax, ay, bx, by; ax = (int)(hx + dx * 9 + rx * 3); ay = (int)(hy + dy * 9 + ry * 3); bx = (int)hx; by = (int)hy; line(ax, ay, bx, by, MOUSE0); ax = (int)(hx + dx * 9 - rx * 3); ay = (int)(hy + dy * 9 - ry * 3); line(ax, ay, bx, by, MOUSE0); }
  else if (pose == 1) { int ax, ay, bx, by; ax = (int)(hx + dx * 10 + rx * 3); ay = (int)(hy + dy * 10 + ry * 3); bx = (int)(hx + dx * 4 + rx * 8); by = (int)(hy + dy * 4 + ry * 8); line(ax, ay, bx, by, MOUSE0); ax = (int)(hx + dx * 10 - rx * 3); ay = (int)(hy + dy * 10 - ry * 3); bx = (int)(hx + dx * 4 - rx * 8); by = (int)(hy + dy * 4 - ry * 8); line(ax, ay, bx, by, MOUSE0); }
  /* legs */
  { int ax, ay, bx, by; for (int s = -1; s <= 1; s += 2) { ax = (int)(hx + dx * 15 + rx * 2 * s); ay = (int)(hy + dy * 15 + ry * 2 * s); bx = (int)(hx + dx * 19 + rx * (pose == 1 ? 4 : 2) * s); by = (int)(hy + dy * 19 + ry * (pose == 1 ? 4 : 2) * s); line(ax, ay, bx, by, MOUSE0); } }
  /* body and head */
  { int X, Y; X = (int)(hx + dx * 13); Y = (int)(hy + dy * 13); circf(X, Y, 4, MOUSE1); X = (int)(hx + dx * 14 + rx * face); Y = (int)(hy + dy * 14 + ry * face); circf(X, Y, 2, MOUSE2); }
  { int X, Y; for (int s = -1; s <= 1; s += 2) { X = (int)(hx + dx * 4 + rx * 4 * s); Y = (int)(hy + dy * 4 + ry * 4 * s); circf(X, Y, 3, MOUSE1); pset(X, Y, PINK); pset(X + 1, Y, PINK); } }
  { int X, Y; X = (int)(hx + dx * 7); Y = (int)(hy + dy * 7); circf(X, Y, 4, MOUSE1);
    int ex = (int)(hx + dx * 6 + rx * 2 * face), ey = (int)(hy + dy * 6 + ry * 2 * face); pset(ex, ey, INK);
    int nx = (int)(hx + dx * 8 + rx * 5 * face), ny = (int)(hy + dy * 8 + ry * 5 * face); pset(nx, ny, PINK);
    int sx = (int)(hx + dx * 10.5f), sy = (int)(hy + dy * 10.5f); hline(sx - 3, sx + 3, sy, c1); pset(sx - 3 * face, sy + 1, c2); pset(sx - 4 * face, sy + 2, c2);
    if (SV.look == 1) { int cx0 = (int)(hx + dx * 3), cy0 = (int)(hy + dy * 3); hline(cx0 - 3, cx0 + 3, cy0, BLUE); hline(cx0 - 2, cx0 + 4 * face, cy0 + 1, BLUE); }
    if (SV.look == 4) { int cx0 = (int)(hx + dx * 2), cy0 = (int)(hy + dy * 2); pset(cx0 - 1, cy0, GOLD); pset(cx0 + 1, cy0, GOLD); pset(cx0, cy0, ORANGE); }
  }
  #undef P2
}
static void hud(void) {
  rectf(0, 0, SW, 16, INK); hline(0, SW - 1, 15, NIGHT);
  char b[40] = { 0 }; scat(b, "STAGE "); sputi(b, stage + 1, 0); text(4, 3, b, WHITE, 1);
  for (int i = 0; i < 3; i++) { int x = 96 + i * 12, c = i < lives ? RED : STONE0; circf(x, 7, 2, c); circf(x + 4, 7, 2, c); trif(x - 2, 8, x + 6, 8, x + 2, 12, c); }
  b[0] = 0; sputi(b, runSeeds, 0); { int x = 150; ellf(x, 7, 2, 3, HAY1); text(x + 6, 3, b, HAY2, 1); }
  b[0] = 0; sputu(b, score); textr(316, 3, b, GOLD, 1);
}
static void draw_play(void) {
  wall();
  for (int p = 0; p < nP; p++) bale(&P[p], p == 1);
  for (int i = 0; i < nS; i++) draw_seed(&SD[i]);
  for (int i = 0; i < nH; i++) draw_hook(i);
  /* the hook a press would grab */
  if (B.mode == M_FLY && phase == PH_GO && !SV.lowfx) { int j = grab_target(&B, simT); if (j >= 0) { int hx = iround(hook_x(j, simT)), hy = (int)H[j].y; pset(hx - 4, hy - 8, WHITE); pset(hx + 4, hy - 8, WHITE); pset(hx - 4, hy + 5, WHITE); pset(hx + 4, hy + 5, WHITE); } }
  if (B.mode == M_HANG) { int hx = iround(hook_x(B.hook, simT)), hy = (int)H[B.hook].y + 3; line(hx, hy, iround(B.x), iround(B.y), HAY2); line(hx + 1, hy, iround(B.x) + 1, iround(B.y), WOOD3); }
  if (B.mode != M_DEAD) {
    int face = B.vx < -5 ? -1 : 1;
    if (B.mode == M_HANG) draw_tilly(B.x, B.y, B.th * 0.8f, 0, B.om >= 0 ? 1 : -1);
    else if (B.mode == M_FLY) draw_tilly(B.x, B.y, clampf(B.vx * 0.002f, -0.5f, 0.5f), 1, face);
    else draw_tilly(B.x, B.y + 2, 0, 2, 1);
  }
  hud();
  if (phase == PH_INTRO) { char b[40] = { 0 }; scat(b, "STAGE "); sputi(b, stage + 1, 0); int w = 160; panel(SW / 2 - w / 2, 58, w, 40, INK, GOLD, NIGHT); textc(SW / 2, 64, b, GOLD, 1, 0); textc(SW / 2, 80, LOFT_NAME[loft], WHITE, 1, 0); }
  if (phase == PH_CLEAR) { char b[40] = { 0 }; scat(b, "+"); sputi(b, clearBonus, 0); panel(SW / 2 - 70, 58, 140, 40, INK, GOLD, NIGHT); textc(SW / 2, 64, "ACROSS!", GOLD, 1, 0); textc(SW / 2, 80, b, WHITE, 1, 0); }
  if (phase == PH_FALL) { panel(SW / 2 - 70, 58, 140, 40, INK, RED, NIGHT); textc(SW / 2, 64, "WHOOPS!", RED, 1, 0); textc(SW / 2, 80, lives > 0 ? "TRY AGAIN" : "LAST ONE", WHITE, 1, 0); }
  if (phase == PH_GO && stage == 0 && !(SV.tips & 1)) { panel(40, 206, 240, 26, INK, HAY1, NIGHT); textc(SW / 2, 214, B.mode == M_STAND ? "PRESS TO JUMP" : B.mode == M_FLY ? "PRESS TO THROW YOUR ROPE" : "PRESS TO LET GO", WHITE, 1, 0); }
  else if (phase == PH_GO && stage == 2 && !(SV.tips & 2) && B.mode == M_HANG) { panel(30, 206, 260, 26, INK, HAY1, NIGHT); textc(SW / 2, 214, "SPIN TO CLIMB: SHORT ROPE SWINGS FAST", WHITE, 1, 0); }
}
static void collect(void) {
  for (int i = 0; i < nS; i++) { Seed *s = &SD[i]; if (s->got) continue; float cy = B.y + 11; if (hyp(s->x - B.x, s->y - cy) < 11) { s->got = 1; if (s->kind) { score += 100; snd(HSND_ACORN); } else { score += 10; runSeeds++; stageSeeds++; SV.totalSeeds++; snd(HSND_SEED); } } }
}
static void play_tick(u32 pr, int wh, float dt) {
  phT += dt; if (missT > 0) missT -= dt;
  int press = (pr & (HL_CENTER | HL_PLAY)) != 0;
  if (pr & HL_LEFT) { scene = SC_PAUSE; sel = 0; snd(HSND_MENU); return; }
  if (phase == PH_INTRO) { if (phT > 1.2f || press) { phase = PH_GO; phT = 0; if (press) press = 0; } else return; }
  if (phase == PH_CLEAR) { if (phT > 1.3f) { stage++; if (stage % 5 == 0 && lives < 3) lives++; start_stage(); } return; }
  if (phase == PH_FALL) { if (phT > 1.2f) { if (lives <= 0) end_run(); else start_stage(); } return; }
  stageTime += dt;
  if (press) {
    if (B.mode == M_FLY && missT > 0) { }
    else { int r = act(&B, simT); if (r == 1) snd(HSND_JUMP); else if (r == 2) { snd(HSND_GRAB); SV.tips |= 1; if (H[B.hook].type == HK_RUSTY) snd(HSND_CREAK); } else if (r == 3) snd(HSND_RELEASE); else if (r == 4) { snd(HSND_MISS); missT = 0.15f; } }
  }
  /* the wheel climbs the rope: shorter swings faster, the way a real swing works */
  if (wh && B.mode == M_HANG) {
    float L0 = B.L, L1 = clampf(B.L - wh * 1.5f, 24, REACH);
    if (L1 != L0) { B.om *= (L0 / L1) * (L0 / L1); B.om = clampf(B.om, -9, 9); B.L = L1; creakT += fabs_(L1 - L0); if (creakT > 10) { creakT = 0; snd(HSND_CLIMB); } if (stage >= 2) SV.tips |= 2; }
  }
  acc += dt; int nsteps = (int)(acc / STEP + 1e-3f); if (nsteps > 24) nsteps = 24; acc -= nsteps * STEP; if (acc < 0) acc = 0; int steps = 0;
  while (steps < nsteps) { steps++; int brk = body_step(&B, simT); simT += STEP; if (brk) snd(HSND_BREAK); if (B.mode != M_FLY && B.mode != M_HANG) break; collect(); }
  if (B.mode == M_STAND && B.plat != 0 && steps) { }
  if (B.mode == M_DONE) {
    clearBonus = 50 + maxi(0, 60 - (int)(stageTime * 4)) + stageSeeds * 0; score += (u32)clearBonus; SV.totalStages++; phase = PH_CLEAR; phT = 0; snd(HSND_CLEAR); dirty = 1;
  } else if (B.mode == M_DEAD) { lives--; phase = PH_FALL; phT = 0; snd(HSND_FALL); }
  static int lastMode = M_STAND; if (B.mode == M_STAND && lastMode == M_FLY) snd(HSND_LAND); lastMode = B.mode;
}

/* ================= menus ================= */
static int nav = 0, menuAcc = 0;
static void menu_list(int x, int y, const char *const *items, int n, int cur) {
  for (int i = 0; i < n; i++) { if (i == cur) text(x - 12, y + i * 14, ">", GOLD, 1); text(x, y + i * 14, items[i], i == cur ? GOLD : WHITE, 1); }
}
static void title_scene(void) {
  loft = 0; nP = 2; P[0].x = 0; P[0].w = 38; P[0].y = 170; P[1].w = 46; P[1].x = SW - 46; P[1].y = 160; nH = 3; nS = 0;
  for (int i = 0; i < 3; i++) { H[i].x0 = 86 + i * 74; H[i].y = 60 + (i & 1) * 20; H[i].type = HK_PLAIN; }
}
static void title_tick(u32 pr) {
  sel = (sel + nav + 4 * 8) % 4; if (nav) snd(HSND_MENU);
  if (pr & (HL_CENTER | HL_PLAY)) { snd(HSND_MENU);
    if (sel == 0) start_run(); else if (sel == 1) { scene = SC_LOOKS; sel = SV.look; } else if (sel == 2) { scene = SC_HELP; page = 0; helpFrom = SC_TITLE; } else { SV.mute = !SV.mute; sndMute = SV.mute; dirty = 1; } }
}
static void draw_title(void) {
  title_scene(); wall(); for (int p = 0; p < nP; p++) bale(&P[p], p == 1); B.alive = 7; for (int i = 0; i < nH; i++) draw_hook(i);
  float a = 0.6f * sin_(T * 2.2f); float hx = H[0].x0, hy = H[0].y + 3, L = 56; float x = hx + L * sin_(a), y = hy + L * cos_(a);
  line((int)hx, (int)hy, (int)x, (int)y, HAY2); draw_tilly(x, y, a * 0.8f, 0, a >= 0 ? -1 : 1);
  rectf(0, 0, SW, 16, INK);
  textc(SW / 2 + 2, 24, "HOOKLOFT", INK, 3, 0); textc(SW / 2, 22, "HOOKLOFT", GOLD, 3, 0);
  char b[40] = { 0 }; scat(b, "BEST "); sputu(b, SV.best); text(4, 3, b, GOLD, 1); b[0] = 0; scat(b, "FURTHEST STAGE "); sputi(b, SV.bestStage, 0); textr(316, 3, b, WHITE, 1);
  panel(170, 140, 128, 66, INK, HAY1, NIGHT);
  const char *items[4] = { "Swing!", "Wardrobe", "How to play", SV.mute ? "Sound: off" : "Sound: on" };
  menu_list(190, 146, items, 4, sel);
}
static void pause_tick(u32 pr) {
  sel = (sel + nav + 3 * 8) % 3; if (nav) snd(HSND_MENU);
  if (pr & HL_LEFT) { scene = SC_PLAY; snd(HSND_MENU); return; }
  if (pr & (HL_CENTER | HL_PLAY)) { snd(HSND_MENU); if (sel == 0) scene = SC_PLAY; else if (sel == 1) { scene = SC_HELP; page = 0; helpFrom = SC_PAUSE; } else { lives = 0; end_run(); } }
}
static void draw_pause(void) { draw_play(); panel(90, 96, 140, 62, INK, HAY1, NIGHT); textc(160, 102, "PAUSED", GOLD, 1, 0); const char *items[3] = { "Resume", "How to play", "End this run" }; menu_list(112, 118, items, 3, sel); }
static void over_tick(u32 pr, float dt) {
  phT += dt; sel = (sel + nav + 2 * 8) % 2; if (nav) snd(HSND_MENU);
  if ((pr & (HL_CENTER | HL_PLAY)) && phT > 0.6f) { snd(HSND_MENU); if (sel == 0) start_run(); else { scene = SC_TITLE; sel = 0; } }
  if (pr & HL_LEFT) { scene = SC_TITLE; sel = 0; }
}
static void draw_over(void) {
  title_scene(); wall(); for (int p = 0; p < nP; p++) bale(&P[p], 0); draw_tilly(20, P[0].y - FEET + 2, 0, 2, 1);
  rectf(0, 0, SW, 16, INK); text(4, 3, "THE RUN IS OVER", WHITE, 1);
  panel(50, 26, 220, 176, INK, GOLD, NIGHT);
  char b[48] = { 0 }; sputu(b, score); textc(160, 34, b, GOLD, 2, 0);
  textc(160, 58, newBest ? "NEW BEST SCORE!" : "POINTS", newBest ? GOLD : STONE2, 1, 0);
  b[0] = 0; scat(b, "STAGES CROSSED  "); sputi(b, stage, 0); text(66, 78, b, WHITE, 1);
  b[0] = 0; scat(b, "SEEDS           "); sputi(b, runSeeds, 0); text(66, 92, b, HAY2, 1);
  b[0] = 0; scat(b, "BEST SCORE      "); sputu(b, SV.best); text(66, 106, b, WHITE, 1);
  b[0] = 0; scat(b, "FURTHEST STAGE  "); sputi(b, SV.bestStage, 0); text(66, 120, b, WHITE, 1);
  if (unlockLook >= 0) { b[0] = 0; scat(b, "NEW LOOK: "); scat(b, LOOK_NAME[unlockLook]); textc(160, 140, b, TEAL, 1, 0); }
  else { int nx = -1; for (int i = 0; i < NLOOK; i++) if (!look_open(i)) { nx = i; break; } if (nx >= 0) { b[0] = 0; scat(b, "NEW LOOK AT STAGE "); sputi(b, LOOK_NEED[nx], 0); textc(160, 140, b, STONE2, 1, 0); } }
  const char *items[2] = { "Again", "Title" };
  for (int i = 0; i < 2; i++) { int x = 100 + i * 80; if (i == sel) text(x - 10, 176, ">", GOLD, 1); text(x, 176, items[i], i == sel ? GOLD : WHITE, 1); }
}
static void looks_tick(u32 pr) {
  sel = (sel + nav + NLOOK * 8) % NLOOK; if (nav) snd(HSND_MENU);
  if (pr & (HL_CENTER | HL_PLAY)) { if (look_open(sel)) { SV.look = (u8)sel; dirty = 1; snd(HSND_MENU); scene = SC_TITLE; sel = 1; } else snd(HSND_MISS); }
  if (pr & HL_LEFT) { scene = SC_TITLE; sel = 1; snd(HSND_MENU); }
}
static void draw_looks(void) {
  title_scene(); wall(); rectf(0, 0, SW, 16, INK); text(4, 3, "WARDROBE", WHITE, 1);
  panel(20, 26, 280, 190, INK, HAY1, NIGHT);
  for (int i = 0; i < NLOOK; i++) {
    int y = 34 + i * 36, open = look_open(i); if (i == sel) recto(26, y - 3, 268, 34, GOLD);
    u8 keep = SV.look; SV.look = (u8)i; if (open) draw_tilly(48, y + 2, 0, 2, 1); else { circf(48, y + 14, 8, STONE0); textc(48, y + 10, "?", STONE2, 1, 0); } SV.look = keep;
    text(76, y + 4, LOOK_NAME[i], open ? (i == SV.look ? GOLD : WHITE) : STONE1, 1);
    char b[32] = { 0 }; if (!open) { scat(b, "REACH STAGE "); sputi(b, LOOK_NEED[i], 0); } else if (i == SV.look) scat(b, "WEARING"); text(76, y + 16, b, STONE2, 1);
  }
}
static const char *HELP[3] = {
  "Tilly the mouse crosses old lofts on a rope. Get from the left bale to the flag. One button does it all: jump, throw the rope to the nearest hook, and let go.",
  "While you fly, the hook your rope will catch shows little corners. Let go near the front of a swing to fly far. Rusty hooks give way after a moment. Some hooks slide.",
  "Spinning is optional: clockwise climbs the rope and swings you faster, back lowers you. Grab seeds and the golden acorns. You have three hearts, and get one back every 5 stages." };
static void help_tick(u32 pr) {
  if (pr & (HL_CENTER | HL_PLAY | HL_RIGHT)) { snd(HSND_MENU); page++; if (page >= 3) { scene = helpFrom; page = 0; } }
  if (pr & HL_LEFT) { snd(HSND_MENU); scene = helpFrom; page = 0; }
}
static void draw_help(void) {
  title_scene(); wall(); rectf(0, 0, SW, 16, INK); text(4, 3, "HOW TO PLAY", WHITE, 1);
  char b[16] = { 0 }; sputi(b, page + 1, 0); scat(b, "/3"); textr(316, 3, b, STONE2, 1);
  panel(20, 40, 280, 112, INK, HAY1, NIGHT); textwc(160, 50, HELP[page], WHITE, 32, 0);
  textc(160, 220, "PRESS: NEXT   <<: BACK", HAY2, 1, 1);
}

/* ================= main entry points ================= */
static u32 prevBtn = 0; static int wheelAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; }
void hl_init(uint32_t seed) { rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL); scene = SC_TITLE; sel = 0; }
void hl_wheel(int ticks) { wheelAcc += ticks; }
void hl_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 4; menuAcc -= nav * 4; wh = 0; nav = nav > 16 ? 16 : nav < -16 ? -16 : nav; }
  switch (scene) {
    case SC_TITLE: title_tick(pr); break;
    case SC_PLAY: play_tick(pr, wh, dt); break;
    case SC_PAUSE: pause_tick(pr); break;
    case SC_OVER: over_tick(pr, dt); break;
    case SC_HELP: help_tick(pr); break;
    case SC_LOOKS: looks_tick(pr); break;
  }
  switch (scene) {
    case SC_TITLE: draw_title(); break;
    case SC_PLAY: draw_play(); break;
    case SC_PAUSE: draw_pause(); break;
    case SC_OVER: draw_over(); break;
    case SC_HELP: draw_help(); break;
    case SC_LOOKS: draw_looks(); break;
  }
}
int hl_music(void) { if (scene == SC_PLAY || scene == SC_PAUSE) return 2 + loft; if (scene == SC_OVER) return 0; return 1; }
int hl_next_sound(void) { return pop_sound(); }
const uint8_t *hl_framebuffer(void) { return fb; }
const uint32_t *hl_palette(void) { return PAL; }
const uint16_t *hl_palette565(void) { return PAL565; }
void hl_force_full(void) { tilesValid = 0; }
void hl_set_lowfx(int on) { SV.lowfx = (u8)on; }
int hl_dirty_rects(HlRect *out, int max) { return dirty_rects_impl(out, max); }
uint8_t *hl_save_data(void) { return (uint8_t *)&SV; }
uint32_t hl_save_size(void) { return sizeof SV; }
int hl_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int hl_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.best > 9999999) SV.best = 9999999;   /* a damaged save: keep printed numbers short */
  if (SV.look >= NLOOK || !look_open(SV.look)) SV.look = 0; sndMute = SV.mute; scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef HL_TEST
int hlt_scene(void) { return scene; }
int hlt_phase(void) { return phase; }
int hlt_stage(void) { return stage; }
int hlt_lives(void) { return lives; }
u32 hlt_score(void) { return score; }
int hlt_mode(void) { return B.mode; }
void hlt_scene_set(int s) { scene = s; }
void hlt_run(u32 seed) { SV.rng = seed; start_run(); }
void hlt_goto(int n) { stage = n; start_stage(); }
int hlt_build(u32 seed, int n) { runSeed = seed; return build_stage(n); }
int hlt_nodes(void) { return solvNodes; }
int hlt_tries(void) { return buildTries; }
void hlt_info(void) { printf("  B x %.1f y %.1f vx %.1f vy %.1f mode %d target %d alive %x t %.3f\n", B.x, B.y, B.vx, B.vy, B.mode, grab_target(&B, simT), B.alive, simT); }
void hlt_dbg(void) { printf("unsolved %d too easy %d\n", dbgUnsolved, dbgEasy); dbgUnsolved = dbgEasy = 0; }
int hlt_nhooks(void) { return nH; }
int hlt_types(int t) { int c = 0; for (int i = 0; i < nH; i++) if (H[i].type == t) c++; return c; }
/* plays the current stage like a player: from each hold, finds a let-go moment that the solver says works,
 * then presses when the hook it wants is the one a press would grab. jitter = frames of human timing error. */
static int botPlan = -1; static int botWantHook = -1;
/* picks the furthest next hold that still leads to the flag, and lets go in the middle of the moments that reach it */
static int plan_from(Body b, float t, int *relFrame, int *wantHook) {
  Cand cs[12]; int nc = 0, stand = b.mode == M_STAND; float fromX = stand ? b.x - 30 : hook_x(b.hook, t); Body h = b; float tt = t;
  if (stand) { for (int w = 0; w < 24; w++) { u32 sh = 0, sp = 0; Body c = b; leap(&c); curRelFrame = w; explore_flight(c, t + w * (1.f / 15), cs, &nc, &sh, &sp, fromX); } }
  else for (int f = 0; f < 90; f++) {
    Body c = h; u32 sh = 0, sp = 0; release(&c); curRelFrame = f; explore_flight(c, tt, cs, &nc, &sh, &sp, fromX);
    for (int k = 0; k < 4; k++) { body_step(&h, tt); tt += STEP; } if (h.mode != M_HANG) break;
  }
  for (int a = 0; a < nc; a++) for (int c = a + 1; c < nc; c++) if (cs[c].b.x > cs[a].b.x) { Cand tmp = cs[a]; cs[a] = cs[c]; cs[c] = tmp; }
  for (int k = 0; k < nc; k++) { Body o; float to; int mid = (cs[k].f0 + cs[k].f1) / 2; if (!resim(b, t, mid, stand, &cs[k], &o, &to)) continue;
    solvNodes = 0; solvMargin = 2;
    if (o.mode == M_DONE || solve_from(o, to, 4)) { *relFrame = stand ? mid * 2 : mid; *wantHook = o.mode == M_HANG ? o.hook : -2; return 1; } }
  return 0;
}
int hlt_bot_press(int jitter) {
  /* returns 1 when the bot wants to press this frame */
  static int wait = 0, lastP = 0;
  if (lastP) { lastP = 0; return 0; }   /* a press needs a frame with the button up before it */
  if (scene != SC_PLAY || phase != PH_GO) return 0;
  if (B.mode == M_STAND) { if (botPlan < 0) { int f, h; if (plan_from(B, simT, &f, &h)) { botPlan = f; botWantHook = h; } else { botPlan = 6; botWantHook = -1; } }
    if (botPlan <= 0) { botPlan = -1; lastP = 1; return 1; } botPlan--; return 0; }
  if (B.mode == M_HANG) {
    if (botPlan < 0) { int f, h; int okp = plan_from(B, simT, &f, &h);
#ifdef HL_DBG
      printf("plan on hook %d: ok %d frame %d want %d\n", B.hook, okp, f, h);
#endif
      if (okp) { botPlan = f + jitter; if (botPlan < 0) botPlan = 0; botWantHook = h; } else { botPlan = 10; botWantHook = -1; } }
    if (botPlan <= 0) { botPlan = -1; lastP = 1; return 1; } botPlan--; return 0;
  }
  if (B.mode == M_FLY) { botPlan = -1; (void)wait; int j = grab_target(&B, simT); if (j >= 0 && (j == botWantHook || (botWantHook == -1 && hook_x(j, simT) > B.x))) { botWantHook = -1; lastP = 1; return 1; } }
  return 0;
}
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
