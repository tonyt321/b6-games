/* Plumdrop engine. See pd.h. Plain C99, single file, no libc, no heap. */
#include "pd.h"
#ifdef PD_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(PD_FREESTANDING)
#define GAME_FREESTANDING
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
#define SW 320
#define SH 240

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
static int absi(int a) { return a < 0 ? -a : a; }
static int iround(float x) { return (int)floor_(x + 0.5f); }
static float wrap(float a) { return a - TAU * floor_((a + PI) / TAU); }
static float wrapdeg(float a) { return a - 360.f * floor_(a / 360.f); }           /* 0..360 */
static float angdiff(float a, float b) { float d = wrapdeg(a - b); return d > 180 ? d - 360 : d; } /* -180..180 */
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
static int rndi(int n) { return n > 0 ? (int)(rnd() * n) % n : 0; }

/* ================= strings ================= */
static char *scat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; return d; }
static void sputi(char *d, i32 v, int commas) {
  char t[16]; int n = 0; u32 u = v < 0 ? (u32)(-v) : (u32)v; while (*d) d++; if (v < 0) *d++ = '-';
  do { if (commas && n && (n % 4 == 3)) t[n++] = ','; t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
  while (n) *d++ = t[--n]; *d = 0;
}

/* ================= framebuffer and drawing ================= */
static u8 (*fb__p)[SW * SH];
#define fb (*fb__p)

static const u8 BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
static void pset(int x, int y, int c) { if ((unsigned)x < SW && (unsigned)y < SH) fb[y * SW + x] = (u8)c; }
static void hline(int x0, int x1, int y, int c) {
  if ((unsigned)y >= SH) return; if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
  x0 = maxi(0, x0); x1 = mini(SW - 1, x1); u8 *p = fb + y * SW; for (int x = x0; x <= x1; x++) p[x] = (u8)c;
}
static void vline(int x, int y0, int y1, int c) { for (int y = y0; y <= y1; y++) pset(x, y, c); }
static void rectf(int x, int y, int w, int h, int c) { for (int j = 0; j < h; j++) hline(x, x + w - 1, y + j, c); }
static void recto(int x, int y, int w, int h, int c) { hline(x, x + w - 1, y, c); hline(x, x + w - 1, y + h - 1, c); for (int j = 0; j < h; j++) { pset(x, y + j, c); pset(x + w - 1, y + j, c); } }
static void ditherh(int x0, int x1, int y, int c1, int c2, int lvl) { /* lvl 0..16: share of c2 */
  if ((unsigned)y >= SH) return; x0 = maxi(0, x0); x1 = mini(SW - 1, x1);
  u8 *p = fb + y * SW; const u8 *b = BAYER + (y & 3) * 4;
  for (int x = x0; x <= x1; x++) p[x] = (u8)(b[x & 3] < lvl ? c2 : c1);
}
static void dot50(int x0, int y0, int w, int h, int c) { for (int y = maxi(0, y0); y < mini(SH, y0 + h); y++) for (int x = maxi(0, x0); x < mini(SW, x0 + w); x++) if ((x + y) & 1) fb[y * SW + x] = (u8)c; }
static void line(int x0, int y0, int x1, int y1, int c) {
  int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1, dy = -(y1 > y0 ? y1 - y0 : y0 - y1), sy = y0 < y1 ? 1 : -1, e = dx + dy, n = 0;
  for (;;) { pset(x0, y0, c); if ((x0 == x1 && y0 == y1) || ++n > 2000) break; int e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } }
}
static void thick(int x0, int y0, int x1, int y1, int c) { line(x0, y0, x1, y1, c); line(x0 + 1, y0, x1 + 1, y1, c); line(x0, y0 + 1, x1, y1 + 1, c); }
static void ellf(int cx, int cy, int rx, int ry, int c) {
  if (rx < 0 || ry < 0) return; if (rx == 0 && ry == 0) { pset(cx, cy, c); return; }
  if (ry > 400 || rx > 600) return;
  for (int y = -ry; y <= ry; y++) { float t = ry ? (float)y / ((float)ry + 0.5f) : 0; float w = (rx + 0.5f) * sqrt_(1 - t * t); hline(cx - (int)w, cx + (int)w, cy + y, c); }
}
static void circf(int cx, int cy, int r, int c) { ellf(cx, cy, r, r, c); }
/* a ring of width 1 that is the same at every rotation (so rotating things over it leave it alone) */
static void ring(int cx, int cy, int r, int c) {
  int r2o = (r + 1) * (r + 1) - r - 1, r2i = r * r - r;
  for (int y = -r - 1; y <= r + 1; y++) for (int x = -r - 1; x <= r + 1; x++) { int d = x * x + y * y; if (d >= r2i && d < r2o) pset(cx + x, cy + y, c); }
}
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
/* pixel art from strings: each char is a palette key looked up in map[]; '.' is clear */
static void art(int x, int y, int w, int h, const char *s, const char *keys, const u8 *cols, int flip) {
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
    char ch = s[j * w + (flip ? w - 1 - i : i)]; if (ch == '.') continue;
    for (int k = 0; keys[k]; k++) if (keys[k] == ch) { pset(x + i, y + j, cols[k]); break; }
  }
}

/* ================= text: 3x5 glyphs smoothed up to 6x10 (Scale2x) in an 8x12 cell ================= */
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
static int txtShadow = 0;
static void texts(int x, int y, const char *s, int c, int sc) { text(x + sc, y + sc, s, txtShadow, sc); text(x, y, s, c, sc); }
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

/* a band of a ring between radius r0 and r1, from angle a (radians, screen coords) spanning half-width hw (< 90 deg) */
static void arcband(int cx, int cy, float r0, float r1, float a, float hw, int c) {
  float ux = cos_(a - hw), uy = sin_(a - hw), vx = cos_(a + hw), vy = sin_(a + hw), mx = cos_(a), my = sin_(a);
  float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
  for (int i = 0; i <= 16; i++) { float t = a - hw + 2 * hw * i / 16, cs = cos_(t), sn = sin_(t);
    for (int k = 0; k < 2; k++) { float r = k ? r1 : r0, px = cs * r, py = sn * r; x0 = minf(x0, px); x1 = maxf(x1, px); y0 = minf(y0, py); y1 = maxf(y1, py); } }
  float r0s = r0 * r0, r1s = r1 * r1;
  for (int y = (int)floor_(y0) - 1; y <= (int)y1 + 1; y++) for (int x = (int)floor_(x0) - 1; x <= (int)x1 + 1; x++) {
    float fx = x, fy = y, d = fx * fx + fy * fy; if (d < r0s || d > r1s) continue;
    if (ux * fy - uy * fx < 0 || fx * vy - fy * vx < 0 || fx * mx + fy * my <= 0) continue;
    pset(cx + x, cy + y, c);
  }
}
/* ================= partial screen updates =================
 * Every frame is drawn in full into fb (cheap), then each 8x8 tile is hashed and compared with the
 * previous frame. Only the changed tiles are reported, merged into rectangles, so the display link
 * (the slow part on an SPI screen) only carries what changed. */
typedef struct { u16 x, y, w, h; } Rect_;
#define DTILE 8
#define TCX (SW / DTILE)
#define TCY (SH / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
static int dirty_rects_(Rect_ *out, int max) {
  int n = 0, full = !tilesValid;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * SW + tx * DTILE;
      for (int r = 0; r < DTILE; r++, p += SW) for (int q = 0; q < DTILE; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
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
static void make565(const u32 *pal, u16 *out) { for (int i = 0; i < 32; i++) { u32 c = pal[i]; out[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); } }
/* sound queue */
static int sndq[16], sndh = 0, sndt = 0, muted = 0;
static void snd(int s) { int n = (sndt + 1) & 15; if (n == sndh) return; sndq[sndt] = s; sndt = n; }
static int pop_sound(void) { if (sndh == sndt) return 0; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return muted ? 0 : s; }

/* ================= Plumdrop: catch the fruit, dodge the rocks ================= */
static const u32 PAL[32] = {
  0x9fd8f0, 0xc9ecf8, 0x3f8f3a, 0x2c6b2a, 0x5fb34f, 0x7fc85a, 0x8b5a2b, 0xb07a3c,
  0xd9a45b, 0x5b3a1e, 0x7b3f9e, 0xa86bd0, 0xb6d94a, 0x8ab02a, 0xffc93c, 0xffe58a,
  0x7d7f86, 0xa3a6ad, 0x4a4c52, 0xe23b3b, 0xffffff, 0x1d2430, 0x2b3a55, 0xf4f1e8,
  0x6e7480, 0xf2994a, 0x4e2a6b, 0x3d6b1f, 0x000000, 0x000000, 0x000000, 0x000000 };
enum { SKY, SKY2, LEAF, LEAF2, LEAF3, GRASS, BASK, BASK2, BASK3, TRUNK, PLUM, PLUM2, PEAR, PEAR2, GOLDC, GOLD2, ROCK, ROCK2, ROCK3, HEART, WHITE, INKC, PANELC, CREAM, DIM, ORA, PLUM3, GRASS2 };
#define C_PANEL PANELC
#define C_EDGE CREAM
#define C_SHADOW INKC
#define C_TXT WHITE
#define C_DIM DIM
#define C_HI GOLDC
#define C_HITXT INKC
#define C_TITLE PANELC
#define C_HINTC WHITE
#define C_TSHADOW WHITE
static u16 PAL565[32];
static const char *G_TITLE = "PLUMDROP";
static const char *G_HINT = "SPIN TO SLIDE THE BASKET. NO ROCKS!";
#define MAGIC 0x504c4d44u  /* "PLMD" */
#define VER 1

/* ================= shared run flow: title, play, pause, game over, save ================= */
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER };
enum { SND_NONE, SND_MENU, SND_HIT, SND_BREAK, SND_GOOD, SND_GOLD, SND_BAD, SND_LOSE, SND_OVER, SND_BEST, SND_LEVEL, SND_READY, NSND };
typedef struct {
  u32 magic; u16 ver; u8 mute, lowfx;
  u32 best, games, total;   /* best score, games played, everything ever scored */
  u32 extra, extra2;        /* the game's own record (best level, longest run...) */
  u32 rng, playT;
} Save;
static Save SV;
static int dirty = 0;
static void mark_save(void) { dirty = 1; }
static int scene = SC_TITLE, sel = 0, nav = 0, menuAcc = 0, newBest = 0, newExtra = 0;
static float T = 0, endDelay = -1, overT = 0;
static u32 score = 0;
static const char *endWhy = "";
static u32 grng(void) { u32 x = SV.rng ? SV.rng : 1; x ^= x << 13; x ^= x >> 17; x ^= x << 5; SV.rng = x; return x; }
static float grnd(void) { return (grng() >> 8) * (1.f / 16777216.f); }
static int grndi(int n) { return n > 0 ? (int)((grng() >> 8) % (u32)n) : 0; }
/* the game calls this when the run is over; play goes on drawing for a moment so the player sees why */
static void lose_game(const char *why) { if (endDelay >= 0) return; endWhy = why; endDelay = 1.1f; snd(SND_LOSE); }
static int dying(void) { return endDelay >= 0; }
/* floating score text */
typedef struct { float x, y, t; char s[12]; u8 c; } Pop;
static Pop pops[4];
static void pop_text(float x, float y, const char *s, int c) {
  int k = 0; for (int i = 1; i < 4; i++) if (pops[i].t < pops[k].t) k = i;
  Pop *p = &pops[k]; p->x = x; p->y = y; p->t = 0.7f; p->c = (u8)c; int i = 0; for (; s[i] && i < 11; i++) p->s[i] = s[i]; p->s[i] = 0;
}
static void pop_num(float x, float y, i32 v, int c) { char b[12] = "+"; sputi(b, v, 0); pop_text(x, y, b, c); }
static void pops_update(float dt) { for (int i = 0; i < 4; i++) if (pops[i].t > 0) { pops[i].t -= dt; pops[i].y -= 30 * dt; } }
static void pops_draw(void) { for (int i = 0; i < 4; i++) if (pops[i].t > 0) textc((int)pops[i].x, (int)pops[i].y, pops[i].s, pops[i].c, 2, 1); }

/* the game part provides these */
static void game_new(void);
static void game_update(float dt, int wheel);
static void game_draw(void);
static void game_title_draw(void);
static u32 game_extra(void);   /* the run's own record, compared with SV.extra (0 if the game has none) */

static void start_run(void) { for (int i = 0; i < 4; i++) pops[i].t = 0; score = 0; endDelay = -1; endWhy = ""; newBest = newExtra = 0; game_new(); scene = SC_PLAY; snd(SND_READY); }
static void end_run(void) {
  SV.games++; SV.total += score; newBest = score > SV.best; if (newBest) SV.best = score;
  u32 e = game_extra(); newExtra = e > SV.extra; if (newExtra) SV.extra = e;
  mark_save(); scene = SC_OVER; sel = 0; overT = 0; snd(newBest ? SND_BEST : SND_OVER);
}

/* ================= menus (big text) ================= */
static void panel(int x, int y, int w, int h) { rectf(x + 4, y + 4, w, h, C_SHADOW); rectf(x, y, w, h, C_PANEL); recto(x, y, w, h, C_EDGE); recto(x + 1, y + 1, w - 2, h - 2, C_EDGE); }
static int menu_list(int cx, int y, const char **items, int n, int *s, u32 pr) {
  if (nav) { *s = (*s + n + (nav > 0 ? 1 : -1)) % n; snd(SND_MENU); }
  int mw = 0; for (int j = 0; j < n; j++) mw = maxi(mw, tw(items[j], 2));
  int x = cx - mw / 2;
  for (int i = 0; i < n; i++) {
    int on = i == *s, yy = y + i * 26;
    if (on) { rectf(x - 8, yy - 4, mw + 16, 27, C_HI); trif(x - 20, yy + 2, x - 20, yy + 18, x - 12, yy + 10, C_HI); }
    textc(cx, yy, items[i], on ? C_HITXT : C_TXT, 2, 0);
  }
  if (pr & (PD_PLAY | PD_CENTER)) { snd(SND_MENU); return *s; }
  return -1;
}
static void scene_title(u32 pr) {
  game_title_draw();
  textc(163, 15, G_TITLE, C_TSHADOW, 4, 0); textc(160, 12, G_TITLE, C_TITLE, 4, 0);
  textc(160, 54, G_HINT, C_HINTC, 1, 1);
  panel(80, 92, 160, 64);
  const char *it[2] = { "PLAY", SV.mute ? "SOUND OFF" : "SOUND ON" };
  int r = menu_list(160, 102, it, 2, &sel, pr);
  char b[32] = "BEST "; sputi(b, (i32)SV.best, 1); textc(160, 166, b, C_TITLE, 2, 1);
  if (r == 0) start_run();
  else if (r == 1) { SV.mute ^= 1; muted = SV.mute; mark_save(); }
}
static void scene_pause(u32 pr) {
  game_draw();
  panel(70, 52, 180, 118);
  textc(160, 62, "PAUSED", C_TXT, 2, 0);
  const char *it[3] = { "RESUME", "RESTART", "QUIT" };
  int r = menu_list(160, 88, it, 3, &sel, pr);
  if (pr & PD_LEFT) r = 0;
  if (r == 0) scene = SC_PLAY; else if (r == 1) start_run(); else if (r == 2) { scene = SC_TITLE; sel = 0; }
}
static void scene_over(u32 pr, float dt) {
  overT += dt;
  game_draw();
  panel(46, 38, 228, 162);
  textc(160, 50, "GAME OVER", C_TXT, 3, 0);
  char b[32] = "SCORE "; sputi(b, (i32)score, 1); textc(160, 88, b, C_TXT, 2, 0);
  if (newBest) textc(160, 112, "NEW BEST!", ((int)(T * 4) & 1) ? C_HI : C_TXT, 2, 0);
  else { b[0] = 0; scat(b, "BEST "); sputi(b, (i32)SV.best, 1); textc(160, 112, b, C_DIM, 2, 0); }
  const char *it[2] = { "PLAY AGAIN", "TITLE" };
  if (overT < 0.5f) pr = 0;   /* a press that was meant for the game does not skip this screen */
  int r = menu_list(160, 146, it, 2, &sel, pr);
  if (pr & PD_LEFT) r = 1;
  if (r == 0) start_run(); else if (r == 1) { scene = SC_TITLE; sel = 0; }
}

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.rng = 0x2468ace1u; }
void pd_init(uint32_t seed) { txtShadow = C_SHADOW; rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; }
void pd_wheel(int ticks) { wheelAcc += ticks; }
void pd_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; }
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_PLAY:
      if ((pr & PD_LEFT) && !dying()) { scene = SC_PAUSE; sel = 0; scene_pause(0); break; }
      game_update(dt, dying() ? 0 : wh); pops_update(dt);
      if (dying()) { endDelay -= dt; if (endDelay < 0) { endDelay = -1; end_run(); scene_over(0, 0); break; } }
      game_draw(); break;
    case SC_PAUSE: scene_pause(pr); break;
    case SC_OVER: scene_over(pr, dt); break;
  }
}
int pd_music(void) { return scene == SC_TITLE ? 1 : scene == SC_OVER ? 0 : 2; }
const uint8_t *pd_framebuffer(void) { return fb; }
void pd_force_full(void) { tilesValid = 0; }
void pd_set_lowfx(int on) { SV.lowfx = (u8)on; }
int pd_dirty_rects(PdRect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int pd_next_sound(void) { return pop_sound(); }
const uint32_t *pd_palette(void) { return PAL; }
const uint16_t *pd_palette565(void) { return PAL565; }
uint8_t *pd_save_data(void) { return (uint8_t *)&SV; }
uint32_t pd_save_size(void) { return sizeof SV; }
int pd_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int pd_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV); muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  /* a damaged save must not leave a best that nobody can beat */
  if (SV.best > 9999999u) SV.best = 0;
  scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks (shared part) ================= */
#ifdef PD_TEST
int pdt_scene(void) { return scene; }
const char *pdt_why(void) { return endWhy; }
u32 pdt_score(void) { return score; }
u32 pdt_extra(void) { return game_extra(); }
void pdt_start(void) { SV.mute = 1; muted = 1; start_run(); }
void pdt_scene_set(int s) { scene = s; sel = 0; T = 0; overT = 1; }
void pdt_seed(u32 s) { SV.rng = s | 1; rs = s | 1; }
#endif

#define TOPY 30.f        /* items fall from the leaves here */
#define RIMY 196.f       /* the basket's rim */
#define GROUNDY 226.f
#define HALFW 22.f       /* half the basket's width */
#define PX_PER_TICK 6.f
#define BASK_SPD 1500.f
#define MAXI 12
#define HEARTS 3
enum { K_PLUM, K_PEAR, K_GOLD, K_ROCK };
typedef struct { float x, y, v, land, splat; u8 kind, on, gone; } Item;
static Item (*IT__p)[MAXI];
#define IT (*IT__p)

static float bx, bT, spawnT, shakeT, clock_, catchT; static int hearts, caught, nextHeartAt;
static float fall_speed(void) { float v = 92 + 2.6f * caught; if (v > 235) v = 235 + (caught - 55) * 0.5f; return v > 320 ? 320 : v; }
static float spawn_gap(void) { float g = 1.05f - caught * 0.008f; if (g < 0.42f) g = 0.42f - (caught - 79) * 0.001f; return g < 0.32f ? 0.32f : g; }
static float reach_speed(void) { float r = 230 + caught * 1.2f; if (r > 330) r = 330 + (caught - 83) * 0.3f; return r > 400 ? 400 : r; }   /* the slide speed the planner allows for */
static int good(int k) { return k == K_PLUM || k == K_PEAR; }
static void game_new(void) {
  for (int i = 0; i < MAXI; i++) IT[i].on = 0;
  bx = bT = 160; spawnT = 1.0f; shakeT = 0; clock_ = 0; hearts = HEARTS; caught = 0; nextHeartAt = 30; catchT = 0;
}
static u32 game_extra(void) { return (u32)caught; }
/* picks where a new item falls so that every fruit stays catchable and no rock lands on a fruit's spot */
static void spawn(void) {
  int slot = -1; for (int i = 0; i < MAXI; i++) if (!IT[i].on) { slot = i; break; }
  if (slot < 0) return;
  float r = grnd(); int kind = r < 0.16f && caught >= 4 ? K_ROCK : r < 0.22f && caught >= 8 ? K_GOLD : (r < 0.61f ? K_PLUM : K_PEAR);
  if (caught >= 25 && grnd() < 0.08f + minf(0.1f, (caught - 25) * 0.0008f)) kind = K_ROCK;   /* a few more rocks later */
  float v = fall_speed() * (kind == K_GOLD ? 1.3f : kind == K_ROCK ? 1.1f : 1.f), land = clock_ + (RIMY - TOPY) / v;
  float rs2 = reach_speed();
  float x = 20 + grnd() * 280; int ok = 0;
  for (int tries = 0; tries < 40 && !ok; tries++) {
    if (tries) x = 20 + grnd() * 280;
    ok = 1;
    for (int i = 0; i < MAXI && ok; i++) {
      Item *p = &IT[i]; if (!p->on || p->gone) continue;
      float dt = fabs_(land - p->land), dx = fabs_(x - p->x);
      if (good(kind) && good(p->kind) && dx - (HALFW - 6) > rs2 * dt) ok = 0;          /* two fruits too far apart to catch both */
      if ((kind == K_ROCK && good(p->kind)) || (good(kind) && p->kind == K_ROCK)) {     /* a rock landing on a fruit's spot */
        if (dt < 0.45f && dx < HALFW * 2 + 12) ok = 0;
      }
      if (dt < 0.12f && dx < 18) ok = 0;   /* two things on top of each other */
    }
  }
  if (!ok) return;
  Item *t = &IT[slot]; t->x = x; t->y = TOPY; t->v = v; t->land = land; t->kind = (u8)kind; t->on = 1; t->gone = 0; t->splat = 0;
}
static void game_update(float dt, int wheel) {
  float lo = HALFW + 4, hi = SW - HALFW - 4;
  bT = clampf(bT + wheel * PX_PER_TICK, lo, hi);
  float d = bT - bx, mv = BASK_SPD * dt; bx += d > mv ? mv : d < -mv ? -mv : d;
  if (shakeT > 0) shakeT -= dt; if (catchT > 0) catchT -= dt;
  if (dying()) { for (int i = 0; i < MAXI; i++) if (IT[i].on && IT[i].gone) { IT[i].splat -= dt; if (IT[i].splat <= 0) IT[i].on = 0; } return; }
  clock_ += dt;
  spawnT -= dt; if (spawnT <= 0) { spawn(); spawnT += spawn_gap(); if (spawnT < 0.1f) spawnT = 0.1f; }
  for (int i = 0; i < MAXI; i++) {
    Item *t = &IT[i]; if (!t->on) continue;
    if (t->gone) { t->splat -= dt; if (t->splat <= 0) t->on = 0; continue; }
    float py = t->y; t->y += t->v * dt;
    /* into the basket: the item's centre crosses the rim inside the opening */
    float dx = t->x - bx;
    if (py < RIMY && t->y >= RIMY && fabs_(dx) > HALFW + 2 && fabs_(dx) < HALFW + 9) {   /* clipped the rim: knocked off to the side */
      t->x = bx + (dx < 0 ? -1 : 1) * (HALFW + 9); snd(SND_MENU);
    }
    if (py < RIMY && t->y >= RIMY && fabs_(dx) <= HALFW + 2) {
      t->on = 0;
      if (t->kind == K_ROCK) { hearts--; shakeT = 0.35f; snd(SND_BAD); pop_text(bx, RIMY - 26, "OUCH", HEART); if (hearts <= 0) lose_game("caught a rock"); }
      else { int pts = t->kind == K_GOLD ? 5 : 1; score += (u32)pts; caught++; catchT = 0.12f; snd(t->kind == K_GOLD ? SND_GOLD : SND_GOOD); pop_num(t->x, RIMY - 26, pts, t->kind == K_GOLD ? GOLDC : WHITE);
        if ((int)score >= nextHeartAt) { nextHeartAt += 30; if (hearts < HEARTS) { hearts++; pop_text(bx, RIMY - 44, "+HEART", HEART); snd(SND_LEVEL); } } }
      continue;
    }
    if (t->y >= GROUNDY) {
      t->y = GROUNDY; t->gone = 1; t->splat = 0.6f;
      if (good(t->kind)) { hearts--; snd(SND_BAD); pop_text(t->x, GROUNDY - 30, "MISS", HEART); if (hearts <= 0) lose_game("dropped too many"); }
    }
  }
}
/* ---- drawing ---- */
static void draw_back(void) {
  rectf(0, 0, SW, SH, SKY);
  for (int y = 40; y < 120; y += 2) hline(0, SW - 1, y + ((y >> 1) & 1), SKY2);
  rectf(0, 0, SW, 24, LEAF2);
  for (int i = 0; i < 12; i++) { int x = i * 29 + 6; ellf(x, 22 + (i & 1) * 4, 22, 12, i & 1 ? LEAF : LEAF3); ellf(x + 8, 20, 10, 6, LEAF2); }
  rectf(0, (int)GROUNDY + 4, SW, SH, GRASS);
  for (int x = 0; x < SW; x += 6) trif(x, (int)GROUNDY + 4, x + 3, (int)GROUNDY - 1, x + 6, (int)GROUNDY + 4, (x / 6) & 1 ? GRASS : GRASS2);
}
static void draw_item(int kind, int x, int y, int squash) {
  switch (kind) {
    case K_PLUM: if (squash) { ellf(x, y + 2, 10, 3, PLUM2); break; } circf(x, y, 7, PLUM); circf(x - 2, y - 2, 2, PLUM2); line(x, y - 7, x + 2, y - 10, TRUNK); ellf(x + 4, y - 9, 3, 1, LEAF); break;
    case K_PEAR: if (squash) { ellf(x, y + 2, 10, 3, PEAR2); break; } circf(x, y + 2, 7, PEAR); circf(x, y - 4, 4, PEAR); circf(x - 2, y, 2, PEAR2); line(x, y - 8, x + 1, y - 11, TRUNK); break;
    case K_GOLD: if (squash) { ellf(x, y + 2, 10, 3, GOLDC); break; } circf(x, y, 7, GOLDC); circf(x - 2, y - 2, 3, GOLD2); line(x, y - 7, x + 1, y - 10, TRUNK); pset(x + 4, y - 4, WHITE); break;
    default: circf(x, y, 7, ROCK); trif(x - 7, y, x - 3, y - 8, x + 2, y - 6, ROCK); circf(x - 2, y - 2, 2, ROCK2); ellf(x + 2, y + 4, 4, 2, ROCK3); break;
  }
}
static void draw_basket(void) {
  int x = iround(bx) + (shakeT > 0 ? ((int)(T * 60) & 2) - 1 : 0), y = (int)RIMY + (catchT > 0 ? 2 : 0), w = (int)HALFW;
  trif(x - w, y, x + w, y, x - w + 6, y + 22, BASK); trif(x + w, y, x + w - 6, y + 22, x - w + 6, y + 22, BASK);
  for (int k = 0; k < 3; k++) hline(x - w + 3 + k * 2, x + w - 3 - k * 2, y + 6 + k * 6, BASK3);
  for (int i = -2; i <= 2; i++) line(x + i * 8, y + 2, x + i * 7, y + 21, BASK2);
  rectf(x - w - 2, y - 2, 2 * w + 5, 4, BASK2); hline(x - w - 2, x + w + 2, y - 2, BASK3);
}
static void hud(void) {
  char b[24] = ""; sputi(b, (i32)score, 1); text(6, 4, b, WHITE, 3);
  for (int i = 0; i < HEARTS; i++) { int x = 302 - i * 20, y = 8, c = i < hearts ? HEART : LEAF2; circf(x - 3, y, 4, c); circf(x + 3, y, 4, c); trif(x - 7, y + 1, x + 7, y + 1, x, y + 9, c); }
}
static void game_draw(void) {
  draw_back();
  for (int i = 0; i < MAXI; i++) if (IT[i].on) draw_item(IT[i].kind, iround(IT[i].x), iround(IT[i].y), IT[i].gone && IT[i].kind != K_ROCK);
  draw_basket();
  pops_draw(); hud();
}
static void game_title_draw(void) {
  draw_back(); float keep = bx; bx = 160 + sin_(T * 0.9f) * 90; draw_basket(); bx = keep;
  draw_item(K_PLUM, 40, 180, 0); draw_item(K_GOLD, 280, 140, 0); draw_item(K_ROCK, 262, 196, 0); draw_item(K_PEAR, 58, 120, 0);
}

/* ================= desktop test hooks ================= */
#ifdef PD_TEST
static float botErr = 0, botDelay = 0;
void pdt_noise(float e) { botErr = e; }
void pdt_delay(float d) { botDelay = d; }
static float seen[MAXI], aimOff[MAXI];
int pdt_bot(void) {
  if (scene != SC_PLAY || dying()) return 0;
  /* the autopilot only "sees" an item botDelay seconds after it appears, goes for the fruit that lands first, and steps aside from rocks */
  int best = -1; float bt = 1e9f;
  for (int i = 0; i < MAXI; i++) {
    Item *t = &IT[i]; if (!t->on || t->gone) { seen[i] = 0; continue; }
    if (seen[i] == 0) aimOff[i] = (grnd() * 2 - 1) * botErr;
    seen[i] += 1.f / 60;
    if (seen[i] < botDelay || !good(t->kind) && t->kind != K_GOLD) continue;
    if (t->y > RIMY) continue;
    float left = (RIMY - t->y) / t->v, need = (fabs_(t->x - bx) - HALFW + 4) / 330.f;
    if (t->kind == K_GOLD && need > left) continue;
    if (left < bt) { bt = left; best = i; }
  }
  float want = best >= 0 ? IT[best].x + aimOff[best] : bT;
  for (int i = 0; i < MAXI; i++) { Item *t = &IT[i]; if (!t->on || t->gone || t->kind != K_ROCK || seen[i] < botDelay) continue;
    float left = (RIMY - t->y) / t->v; if (left < 0 || left > 0.35f) continue;
    if (fabs_(t->x - want) < HALFW + 6) want = t->x + (want < t->x ? -1 : 1) * (HALFW + 9); }
  float d = want - bT; return (int)(d / PX_PER_TICK + (d > 0 ? 0.5f : -0.5f));
}
static int fails = 0;
static void expect(int ok, const char *what) { printf("  %-62s %s\n", what, ok ? "ok" : "FAILED"); if (!ok) fails++; }
static void drop(int kind, float x, float y) { Item *t = &IT[0]; t->on = 1; t->gone = 0; t->kind = (u8)kind; t->x = x; t->y = y; t->v = 120; t->land = 99; }
static void run_for(float s) { for (int i = 0; i < (int)(s * 60); i++) { spawnT = 9; game_update(1.f / 60, 0); } }
int pdt_selftest(void) {
  fails = 0; start_run();
  bx = bT = 160; drop(K_PLUM, 160, 150); run_for(1); expect(score == 1 && hearts == 3, "fruit into the middle of the basket is caught");
  drop(K_PLUM, 160 + HALFW + 1, 150); run_for(1); expect(score == 2, "fruit on the basket's very edge is caught");
  drop(K_PLUM, 160 + HALFW + 5, 150); run_for(0.6f); expect(IT[0].x >= 160 + HALFW + 8, "fruit clipping the rim is knocked off to the side, not into the basket");
  run_for(1.2f); expect(score == 2 && hearts == 2, "...and counts as a dropped fruit when it lands");
  drop(K_ROCK, 160, 150); run_for(1); expect(hearts == 1, "rock into the basket costs a heart");
  drop(K_ROCK, 60, 150); run_for(1.5f); expect(hearts == 1, "rock left to fall costs nothing");
  drop(K_GOLD, 60, 150); run_for(1.5f); expect(hearts == 1 && score == 2, "missing a gold apple costs nothing");
  drop(K_PLUM, 100, RIMY + 4); bx = bT = 100; run_for(0.1f); expect(score == 2, "basket slid under a fruit already below the rim does not scoop it up");
  bx = bT = 40; game_update(1.f / 60, -40); game_update(1.f / 60, 0); game_update(1.f / 60, 2); expect(bT > HALFW + 4 + 6, "spinning past the edge does not pile up: one tick back moves at once");
  /* the planner: many spawns at every difficulty, every pair of fruits in the air is catchable */
  int bad = 0;
  for (int lvl = 0; lvl < 200; lvl += 20) { start_run(); caught = lvl; hearts = 99;
    for (int f = 0; f < 60 * 40; f++) { game_update(1.f / 60, 0); hearts = 99;
      for (int i = 0; i < MAXI; i++) for (int j = i + 1; j < MAXI; j++) { Item *a = &IT[i], *b = &IT[j];
        if (!a->on || !b->on || a->gone || b->gone || !good(a->kind) || !good(b->kind)) continue;
        if (fabs_(a->x - b->x) - (HALFW - 6) > reach_speed() * fabs_(a->land - b->land) + 0.5f) bad++; } } }
  expect(bad == 0, "planner: every two fruits in the air can both be caught");
  return fails;
}
const char *pdt_check(void) {
  if (scene != SC_PLAY) return 0;
  if (bx < HALFW + 3 || bx > SW - HALFW - 3) return "basket outside the screen";
  for (int i = 0; i < MAXI; i++) if (IT[i].on && !IT[i].gone && (IT[i].y > GROUNDY + 0.5f || IT[i].y < TOPY - 1)) return "item stuck out of range";
  return 0;
}
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  IT__p = (void *)(memory + at); at += (sizeof *IT__p + 15) & ~15u;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  return at;
}
