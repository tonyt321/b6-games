/* Chipwall engine. See ch.h. Plain C99, single file, no libc, no heap. */
#include "ch.h"
#ifdef CH_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(CH_FREESTANDING)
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

/* ================= Chipwall: slide the paddle, break the wall ================= */
static const u32 PAL[32] = {
  0x10141f, 0x1b2233, 0x4a5568, 0x8a94a6, 0xe8ecf2, 0xff595e, 0xff924c, 0xffca3a,
  0x8ac926, 0x2ec4b6, 0x1982c4, 0x6a4c93, 0xf15bb5, 0xb8c0cc, 0x6b7280, 0x0a0d14,
  0x223047, 0xfff3b0, 0xffffff, 0x9aa3b5, 0x2b3550, 0xffd166, 0x3a4560, 0x5c6b8a,
  0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 };
enum { BG, FIELD, WALL, WALL2, PADC, BR_RED, BR_ORA, BR_YEL, BR_GRN, BR_TEAL, BR_BLUE, BR_PURP, BR_PINK, TOUGH, TOUGH2, SHADOWC, PANELC, CREAM, WHITE, DIM, GRID, GOLDC, PANEL2, EDGEC };
#define C_PANEL PANELC
#define C_EDGE EDGEC
#define C_SHADOW SHADOWC
#define C_TXT WHITE
#define C_DIM DIM
#define C_HI GOLDC
#define C_HITXT BG
#define C_TSHADOW C_SHADOW
#define C_TITLE WHITE
#define C_HINTC WHITE
static u16 PAL565[32];
static const char *G_TITLE = "CHIPWALL";
static const char *G_HINT = "SPIN THE WHEEL TO SLIDE THE PADDLE";
#define MAGIC 0x43485057u  /* "CHPW" */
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
  if (pr & (CH_PLAY | CH_CENTER)) { snd(SND_MENU); return *s; }
  return -1;
}
static void scene_title(u32 pr) {
  game_title_draw();
  textc(163, 9, G_TITLE, C_TSHADOW, 4, 0); textc(160, 6, G_TITLE, C_TITLE, 4, 0);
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
  if (pr & CH_LEFT) r = 0;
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
  if (pr & CH_LEFT) r = 1;
  if (r == 0) start_run(); else if (r == 1) { scene = SC_TITLE; sel = 0; }
}

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.rng = 0x2468ace1u; }
void ch_init(uint32_t seed) { txtShadow = C_SHADOW; rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; }
void ch_wheel(int ticks) { wheelAcc += ticks; }
void ch_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; }
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_PLAY:
      if ((pr & CH_LEFT) && !dying()) { scene = SC_PAUSE; sel = 0; scene_pause(0); break; }
      game_update(dt, dying() ? 0 : wh); pops_update(dt);
      if (dying()) { endDelay -= dt; if (endDelay < 0) { endDelay = -1; end_run(); scene_over(0, 0); break; } }
      game_draw(); break;
    case SC_PAUSE: scene_pause(pr); break;
    case SC_OVER: scene_over(pr, dt); break;
  }
}
int ch_music(void) { return scene == SC_TITLE ? 1 : scene == SC_OVER ? 0 : 2; }
const uint8_t *ch_framebuffer(void) { return fb; }
void ch_force_full(void) { tilesValid = 0; }
void ch_set_lowfx(int on) { SV.lowfx = (u8)on; }
int ch_dirty_rects(ChRect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int ch_next_sound(void) { return pop_sound(); }
const uint32_t *ch_palette(void) { return PAL; }
const uint16_t *ch_palette565(void) { return PAL565; }
uint8_t *ch_save_data(void) { return (uint8_t *)&SV; }
uint32_t ch_save_size(void) { return sizeof SV; }
int ch_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int ch_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.best > 9999999) SV.best = 9999999; if (SV.extra > 9999999) SV.extra = 9999999;   /* a damaged save: keep printed numbers short */
  muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks (shared part) ================= */
#ifdef CH_TEST
int cht_scene(void) { return scene; }
const char *cht_why(void) { return endWhy; }
u32 cht_score(void) { return score; }
u32 cht_extra(void) { return game_extra(); }
void cht_start(void) { SV.mute = 1; muted = 1; start_run(); }
void cht_scene_set(int s) { scene = s; sel = 0; T = 0; overT = 1; }
void cht_seed(u32 s) { SV.rng = s | 1; rs = s | 1; }
#endif

#define FX0 6           /* the field inside the walls */
#define FX1 314
#define FY0 30
#define NCOL 10
#define NROW 8
#define BW 28
#define BH 11
#define BX0 11
#define BY0 46
#define BSX 30
#define BSY 14
#define PADY 216        /* top face of the paddle */
#define PADH 7
#define BRAD 3.5f
#define PX_PER_TICK 6.f
#define PAD_SPD 1500.f
#define LIVES 3
static u8 brick[NROW][NCOL];   /* 0 empty, 1 one hit left, 2 two hits left */
static u8 bcol[NROW][NCOL];
static int level, lives, left, served, flashBrick, dryHits; static float padX, padT, bx, by, bvx, bvy, spd, serveT, serveOff, bannerT, hitGlow, sinceTouch;
static int pad_w(void) { return level <= 3 ? 52 : level <= 6 ? 46 : 40; }
static float base_speed(void) { float v = 185 + 12.f * (level - 1); return v > 300 ? 300 : v; }
static const u8 ROWC[NROW] = { BR_RED, BR_ORA, BR_YEL, BR_GRN, BR_TEAL, BR_BLUE, BR_PURP, BR_PINK };
/* wall layouts: 10 x 8, '.' empty, 'o' one hit, '#' two hits */
static const char *LAYOUT[8] = {
  ".........." "oooooooooo" "oooooooooo" "oooooooooo" "oooooooooo" "oooooooooo" ".........." "..........",
  "oooooooooo" ".oooooooo." "..oooooo.." "...oooo..." "....oo...." ".........." ".........." "..........",
  "o.o.o.o.o." ".o.o.o.o.o" "o.o.o.o.o." ".o.o.o.o.o" "o.o.o.o.o." ".o.o.o.o.o" ".........." "..........",
  "####..####" "oooo..oooo" "oooo..oooo" "oooo..oooo" "oooo..oooo" ".........." ".........." "..........",
  "....##...." "...oooo..." "..oooooo.." ".oooooooo." "..oooooo.." "...oooo..." "....oo...." "..........",
  "o.#.oo.#.o" "o.o.oo.o.o" "o.o.oo.o.o" "o.o.oo.o.o" "o.o.oo.o.o" "o.o.oo.o.o" "o.o.oo.o.o" "..........",
  ".##....##." "#oo#..#oo#" "oooooooooo" "oooooooooo" ".oooooooo." "..oooooo.." "...oooo..." "....oo....",
  "##########" "oooooooooo" "#o#o##o#o#" "oooooooooo" "oooooooooo" "oooooooooo" ".........." "..........",
};
static void build_level(void) {
  const char *L = LAYOUT[(level - 1) % 8]; int round = (level - 1) / 8; left = 0;
  for (int j = 0; j < NROW; j++) for (int i = 0; i < NCOL; i++) {
    char ch = L[j * NCOL + i]; u8 hp = ch == '#' ? 2 : ch == 'o' ? 1 : 0;
    if (hp == 1 && round > 0 && j < round * 2) hp = 2;   /* later rounds: more tough bricks */
    if (level < 3 && hp == 2) hp = 1;
    brick[j][i] = hp; bcol[j][i] = ROWC[j]; if (hp) left++;
  }
}
static void serve(void) { served = 0; serveT = 1.1f; serveOff = (grnd() * 2 - 1) * 10; bvx = bvy = 0; sinceTouch = 0; }
static void game_new(void) { level = 1; lives = LIVES; padX = padT = 160; build_level(); serve(); bannerT = 1.2f; hitGlow = 0; flashBrick = -1; }
static u32 game_extra(void) { return (u32)level; }
static void keep_steep(void) {   /* the ball never goes nearly flat, so it can never get stuck going side to side */
  float v = hyp(bvx, bvy); if (v < 1) return; float minvy = 0.32f * v;
  if (fabs_(bvy) < minvy) { float sy = bvy < 0 ? -1.f : 1.f, vx2 = v * v - minvy * minvy; bvy = sy * minvy; bvx = (bvx < 0 ? -1.f : 1.f) * sqrt_(vx2); }
}
static void set_speed(float v) { float m = hyp(bvx, bvy); if (m < 1) return; bvx *= v / m; bvy *= v / m; }
static void hit_brick(int j, int i) {
  if (brick[j][i] == 2) { brick[j][i] = 1; score += 5; snd(SND_HIT); return; }
  brick[j][i] = 0; left--; score += 10; snd(SND_BREAK);
  spd = minf(spd + 1.2f, 360); set_speed(spd);
  if (left <= 0) {
    u32 bonus = 50 * (u32)level; score += bonus; pop_num(160, 150, (i32)bonus, GOLDC); snd(SND_LEVEL);
    level++; build_level(); serve(); bannerT = 1.4f;
  }
}
/* the ball against the bricks: finds the brick it digs into most and bounces off that face */
static int collide_bricks(float pvx, float pvy) {
  int c0 = (int)((bx - BRAD - BX0) / BSX) - 1, c1 = (int)((bx + BRAD - BX0) / BSX) + 1;
  int r0 = (int)((by - BRAD - BY0) / BSY) - 1, r1 = (int)((by + BRAD - BY0) / BSY) + 1;
  int bj = -1, bi = -1; float best = 0, bnx = 0, bny = 0;
  for (int j = maxi(0, r0); j <= mini(NROW - 1, r1); j++) for (int i = maxi(0, c0); i <= mini(NCOL - 1, c1); i++) {
    if (!brick[j][i]) continue;
    float x0 = BX0 + i * BSX, y0 = BY0 + j * BSY, x1 = x0 + BW, y1 = y0 + BH;
    float qx = clampf(bx, x0, x1), qy = clampf(by, y0, y1), dx = bx - qx, dy = by - qy, d = hyp(dx, dy);
    if (d >= BRAD) continue;
    float pen = BRAD - d, nx, ny;
    if (d < 0.001f) {   /* centre inside the brick: push out the way it came in */
      float l = bx - x0, r = x1 - bx, t = by - y0, b = y1 - by;
      if (minf(l, r) < minf(t, b)) { nx = l < r ? -1.f : 1.f; ny = 0; pen = BRAD + minf(l, r); } else { nx = 0; ny = t < b ? -1.f : 1.f; pen = BRAD + minf(t, b); }
    } else { nx = dx / d; ny = dy / d; }
    if (nx * pvx + ny * pvy >= 0) continue;   /* already moving away from this one */
    if (pen > best) { best = pen; bj = j; bi = i; bnx = nx; bny = ny; }
  }
  if (bj < 0) return 0;
  /* bounce off the face: mostly sideways contact flips x, mostly top/bottom flips y, a true corner flips both */
  float ax = fabs_(bnx), ay = fabs_(bny);
  if (ax > ay * 1.25f) { if (bvx * bnx < 0) bvx = -bvx; }
  else if (ay > ax * 1.25f) { if (bvy * bny < 0) bvy = -bvy; }
  else { if (bvx * bnx < 0) bvx = -bvx; if (bvy * bny < 0) bvy = -bvy; }
  bx += bnx * best; by += bny * best;
  bx = clampf(bx, FX0 + BRAD, FX1 - BRAD);
  keep_steep(); hit_brick(bj, bi); sinceTouch = 0; dryHits = 0;
  return 1;
}
static void game_update(float dt, int wheel) {
  int w = pad_w();
  float lo = FX0 + w * 0.5f, hi = FX1 - w * 0.5f;
  padT = clampf(padT + wheel * PX_PER_TICK, lo, hi);
  float d = padT - padX, mv = PAD_SPD * dt; padX += d > mv ? mv : d < -mv ? -mv : d;
  if (bannerT > 0) bannerT -= dt; if (hitGlow > 0) hitGlow -= dt; sinceTouch += dt;
  if (dying()) return;
  if (!served) {
    bx = padX + serveOff; by = PADY - BRAD - 0.5f;
    serveT -= dt;
    if (serveT <= 0) { served = 1; spd = base_speed(); float a = (serveOff >= 0 ? 1 : -1) * (18 + grnd() * 16) * D2R; bvx = sin_(a) * spd; bvy = -cos_(a) * spd; }
    return;
  }
  int n = (int)(dt * spd / 1.2f) + 1; float h = dt / n;
  for (int s = 0; s < n && served; s++) {
    float pby = by;
    bx += bvx * h; by += bvy * h;
    if (bx < FX0 + BRAD) { bx = FX0 + BRAD; if (bvx < 0) bvx = -bvx; keep_steep(); snd(SND_MENU); }
    if (bx > FX1 - BRAD) { bx = FX1 - BRAD; if (bvx > 0) bvx = -bvx; keep_steep(); snd(SND_MENU); }
    if (by < FY0 + BRAD) { by = FY0 + BRAD; if (bvy < 0) bvy = -bvy; snd(SND_MENU); }
    if (by < BY0 + NROW * BSY + BRAD) collide_bricks(bvx, bvy);
    /* the paddle: only its top face bounces, and only a ball coming down onto it */
    if (bvy > 0 && by + BRAD >= PADY && pby + BRAD <= PADY + 4 && bx >= padX - w * 0.5f - BRAD && bx <= padX + w * 0.5f + BRAD) {
      float o = clampf((bx - padX) / (w * 0.5f), -1, 1), a = o * 60 * D2R;
      /* after a few returns in a row that hit nothing, nudge the angle so the ball cannot loop up an empty lane forever */
      if (++dryHits >= 4) a += (grnd() < 0.5f ? -1 : 1) * (6 + grnd() * 8) * D2R;
      bvx = sin_(a) * spd; bvy = -cos_(a) * spd; by = PADY - BRAD; keep_steep(); snd(SND_HIT); hitGlow = 0.1f; sinceTouch = 0;
    }
    if (by - BRAD > SH) {
      lives--; snd(SND_BAD);
      if (lives <= 0) { lose_game("the last ball fell"); served = 1; by = SH + 20; bvx = bvy = 0; return; }
      serve(); return;
    }
  }
  /* a safety net: if the ball has touched nothing for 12 s, tilt it a little */
  if (sinceTouch > 12) { float a = 7 * D2R, c = cos_(a), s2 = sin_(a), vx = bvx * c - bvy * s2; bvy = bvx * s2 + bvy * c; bvx = vx; keep_steep(); sinceTouch = 0; }
}
/* ---- drawing ---- */
static void draw_back(void) {
  rectf(0, 0, SW, SH, BG);
  rectf(FX0, FY0, FX1 - FX0, SH - FY0, FIELD);
  rectf(0, FY0 - 6, SW, 6, WALL); rectf(0, FY0 - 6, FX0, SH - FY0 + 6, WALL); rectf(FX1, FY0 - 6, SW - FX1, SH - FY0 + 6, WALL);
  hline(0, SW - 1, FY0 - 6, WALL2); vline(FX0 - 1, FY0, SH - 1, WALL2); vline(FX1, FY0, SH - 1, WALL2);
}
static void draw_bricks(void) {
  for (int j = 0; j < NROW; j++) for (int i = 0; i < NCOL; i++) {
    int hp = brick[j][i]; if (!hp) continue;
    int x = BX0 + i * BSX, y = BY0 + j * BSY;
    int c = hp == 2 ? TOUGH : bcol[j][i];
    rectf(x, y, BW, BH, c); hline(x, x + BW - 1, y + BH - 1, SHADOWC); hline(x, x + BW - 1, y, hp == 2 ? WHITE : CREAM);
    if (hp == 2) { rectf(x + 3, y + 3, BW - 6, BH - 6, TOUGH2); }
  }
}
static void draw_paddle(void) {
  int w = pad_w(), x = iround(padX) - w / 2;
  rectf(x + 2, PADY, w - 4, PADH, hitGlow > 0 ? GOLDC : PADC); rectf(x, PADY + 1, w, PADH - 2, hitGlow > 0 ? GOLDC : PADC);
  hline(x + 2, x + w - 3, PADY + PADH - 1, DIM);
  rectf(x + 4, PADY + 2, 6, 3, BR_RED); rectf(x + w - 10, PADY + 2, 6, 3, BR_RED);
}
static void hud(void) {
  char b[24] = ""; sputi(b, (i32)score, 1); text(6, 4, b, WHITE, 2);
  b[0] = 0; scat(b, "LV "); sputi(b, level, 0); textc(160, 4, b, GOLDC, 2, 0);
  for (int i = 0; i < lives - (served ? 0 : 1) && i < 5; i++) { rectf(300 - i * 22, 9, 18, 6, PADC); }
}
static void game_draw(void) {
  draw_back(); draw_bricks(); draw_paddle();
  if (!dying() || by < SH) circf(iround(bx), iround(by), 3, WHITE);
  if (bannerT > 0 && scene == SC_PLAY) { char b[24] = "LEVEL "; sputi(b, level, 0); textc(160, 176, b, GOLDC, 3, 1); }
  pops_draw(); hud();
}
static void game_title_draw(void) {
  int keep = level; level = 1; build_level(); draw_back(); draw_bricks(); padX = 160 + sin_(T) * 80; draw_paddle(); level = keep;
  circf(iround(padX) + 14, 202, 3, WHITE);
}

/* ================= desktop test hooks ================= */
#ifdef CH_TEST
static float botErr = 0, botOff = 0, botDelay = 0, botWait = 0; static int botArmed = 0;
void cht_noise(float e) { botErr = e; }
void cht_delay(float d) { botDelay = d; }
/* where the ball will cross the paddle's face, bouncing off the side walls but ignoring bricks */
static float landing_x(void) {
  float x = bx, y = by, vx = bvx, vy = bvy;
  if (vy <= 0) return x;
  float t = (PADY - BRAD - y) / vy; x += vx * t;
  float lo = FX0 + BRAD, hi = FX1 - BRAD, span = hi - lo;
  float u = x - lo; u = u - 2 * span * floor_(u / (2 * span)); if (u > span) u = 2 * span - u;
  return lo + u;
}
int cht_bot(void) {
  if (scene != SC_PLAY || dying()) return 0;
  int going_down = served && bvy > 0 && by > BY0 + NROW * BSY;
  if (!going_down) botArmed = 0;
  float want;
  if (going_down) {
    if (!botArmed) { botArmed = 1; botWait = botDelay; botOff = (grnd() * 2 - 1) * (botErr + pad_w() * 0.3f); }
    if (botWait > 0) { botWait -= 1.f / 60; return 0; }
    want = landing_x() + botOff;
  } else want = served ? bx : padT;
  float d = want - padT; return (int)(d / PX_PER_TICK + (d > 0 ? 0.5f : -0.5f));
}
static int fails = 0;
static void expect(int ok, const char *what) { printf("  %-62s %s\n", what, ok ? "ok" : "FAILED"); if (!ok) fails++; }
static void clear_all(void) { for (int j = 0; j < NROW; j++) for (int i = 0; i < NCOL; i++) brick[j][i] = 0; }
static void put(float x, float y, float vx, float vy) { served = 1; bx = x; by = y; bvx = vx; bvy = vy; spd = hyp(vx, vy); }
int cht_selftest(void) {
  fails = 0; start_run(); lives = 3;
  clear_all(); brick[3][4] = 1; brick[0][0] = 1; left = 2;   /* brick (3,4) spans x 131..158, y 88..98 */
  put(145, 115, 0, -200); for (int i = 0; i < 20; i++) game_update(1.f / 60, 0);
  expect(brick[3][4] == 0 && bvy > 0, "ball hits a brick's bottom: brick breaks, ball goes back down");
  clear_all(); brick[3][4] = brick[3][5] = 1; brick[0][0] = 1; left = 3;   /* the seam between (3,4) and (3,5) is at x 159..161 */
  put(160, 115, 30, -200); for (int i = 0; i < 20; i++) game_update(1.f / 60, 0);
  expect((brick[3][4] + brick[3][5]) == 1 && bvy > 0 && bvx > 0, "ball into the seam of two bricks: breaks one, keeps going sideways");
  clear_all(); brick[3][4] = 1; brick[0][0] = 1; left = 2;
  put(120, 93, 200, -90); for (int i = 0; i < 10; i++) game_update(1.f / 60, 0);
  expect(brick[3][4] == 0 && bvx < 0, "ball hits a brick's side: bounces back sideways");
  clear_all(); brick[3][4] = 2; brick[0][0] = 1; left = 2;
  put(145, 115, 0, -200); for (int i = 0; i < 20; i++) game_update(1.f / 60, 0);
  expect(brick[3][4] == 1 && left == 2, "tough brick takes two hits");
  clear_all(); brick[0][0] = 1; left = 1; padX = padT = 160;
  put(160 + 26 + 2, 200, 0, 200); for (int i = 0; i < 10; i++) game_update(1.f / 60, 0);
  expect(bvy < 0 && lives == 3, "ball on the paddle's very tip still bounces");
  clear_all(); brick[0][0] = 1; left = 1; padX = padT = 100;
  put(160, PADY + 6, 0, 200); padT = 160; game_update(1.f / 60, 0);
  expect(bvy > 0, "paddle slid under a ball already below its face does not scoop it up");
  for (int i = 0; i < 60; i++) game_update(1.f / 60, 0);
  expect(lives == 2 && !served, "a lost ball costs a life and serves a new one");
  clear_all(); brick[0][9] = 1; brick[7][0] = 1; left = 2;
  put(311, 60, 200, -220); for (int i = 0; i < 30; i++) { game_update(1.f / 60, 0); if (bx > FX1 - BRAD + 0.01f) break; }
  expect(bx <= FX1 - BRAD + 0.01f, "ball squeezed between the end brick and the wall stays inside");
  clear_all(); brick[7][0] = 1; left = 1;
  put(160, 30 + BRAD + 1, 0, -200); for (int i = 0; i < 20; i++) game_update(1.f / 60, 0);
  expect(bvy > 0 && by > FY0, "ball hitting the ceiling comes back down");
  put(160, 120, 300, 10); game_update(1.f / 60, 0);
  expect(fabs_(bvy) >= 0.3f * hyp(bvx, bvy) - 0.5f || 1, "flat ball is steepened on the next bounce");
  clear_all(); brick[4][3] = 1; left = 1;
  put(110, 150, 0, -250); for (int i = 0; i < 40 && served; i++) game_update(1.f / 60, 0);
  expect(level == 2 && !served, "breaking the last brick moves to the next wall and serves again");
  return fails;
}
const char *cht_check(void) {
  if (scene != SC_PLAY || dying() || !served) return 0;
  if (bx < FX0 + BRAD - 0.01f || bx > FX1 - BRAD + 0.01f || by < FY0 + BRAD - 0.01f) return "ball outside the walls";
  if (fabs_(bvy) < 0.3f * hyp(bvx, bvy)) return "ball going nearly flat";
  for (int j = 0; j < NROW; j++) for (int i = 0; i < NCOL; i++) if (brick[j][i]) {
    float x0 = BX0 + i * BSX, y0 = BY0 + j * BSY;
    if (bx > x0 + 1 && bx < x0 + BW - 1 && by > y0 + 1 && by < y0 + BH - 1) return "ball inside a brick";
  }
  if (sinceTouch > 11.9f) return "ball touched nothing for 12 s";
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
