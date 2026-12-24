/* Rimrally engine. See rr.h. Plain C99, single file, no libc, no heap. */
#include "rr.h"
#ifdef RR_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(RR_FREESTANDING)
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

/* ================= Rimrally: keep the ball inside the ring ================= */
static const u32 PAL[32] = {
  0x0b1020, 0x16213e, 0x2b3a67, 0xffb703, 0xfb8500, 0xf1faee, 0x2ec4b6, 0x9ff7ee,
  0xe63946, 0xf1faee, 0x8d99ae, 0x1d3557, 0xa8dadc, 0x05070d, 0x24315a, 0xff70a6,
  0x457b9d, 0xffd166, 0x06d6a0, 0x118ab2, 0x073b4c, 0xef476f, 0xffffff, 0x000000,
  0x333333, 0x666666, 0x999999, 0xcccccc, 0x7a5c00, 0x3d2e00, 0x101828, 0x202c50 };
enum { BG, DISC, TRACK, PAD, PAD2, BALL, GEM, GEM2, RED, TXT, DIM, PANELC, EDGEC, SHADOWC, DOTS, PINK, BLUE, YEL };
#define C_PANEL PANELC
#define C_EDGE EDGEC
#define C_SHADOW SHADOWC
#define C_TXT TXT
#define C_DIM DIM
#define C_HI PAD
#define C_HITXT BG
#define C_TSHADOW C_SHADOW
#define C_TITLE TXT
#define C_HINTC TXT
static u16 PAL565[32];
static const char *G_TITLE = "RIMRALLY";
static const char *G_HINT = "SPIN THE WHEEL TO SWING THE PADDLE";
#define MAGIC 0x52494d52u  /* "RIMR" */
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
  if (pr & (RR_PLAY | RR_CENTER)) { snd(SND_MENU); return *s; }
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
  if (pr & RR_LEFT) r = 0;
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
  if (pr & RR_LEFT) r = 1;
  if (r == 0) start_run(); else if (r == 1) { scene = SC_TITLE; sel = 0; }
}

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.rng = 0x2468ace1u; }
void rr_init(uint32_t seed) { txtShadow = C_SHADOW; rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; }
void rr_wheel(int ticks) { wheelAcc += ticks; }
void rr_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; }
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_PLAY:
      if ((pr & RR_LEFT) && !dying()) { scene = SC_PAUSE; sel = 0; scene_pause(0); break; }
      game_update(dt, dying() ? 0 : wh); pops_update(dt);
      if (dying()) { endDelay -= dt; if (endDelay < 0) { endDelay = -1; end_run(); scene_over(0, 0); break; } }
      game_draw(); break;
    case SC_PAUSE: scene_pause(pr); break;
    case SC_OVER: scene_over(pr, dt); break;
  }
}
int rr_music(void) { return scene == SC_TITLE ? 1 : scene == SC_OVER ? 0 : 2; }
const uint8_t *rr_framebuffer(void) { return fb; }
void rr_force_full(void) { tilesValid = 0; }
void rr_set_lowfx(int on) { SV.lowfx = (u8)on; }
int rr_dirty_rects(RrRect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int rr_next_sound(void) { return pop_sound(); }
const uint32_t *rr_palette(void) { return PAL; }
const uint16_t *rr_palette565(void) { return PAL565; }
uint8_t *rr_save_data(void) { return (uint8_t *)&SV; }
uint32_t rr_save_size(void) { return sizeof SV; }
int rr_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int rr_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV); muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  /* a damaged save must not leave a best that nobody can beat */
  if (SV.best > 9999999u) SV.best = 0;
  scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks (shared part) ================= */
#ifdef RR_TEST
int rrt_scene(void) { return scene; }
const char *rrt_why(void) { return endWhy; }
u32 rrt_score(void) { return score; }
u32 rrt_extra(void) { return game_extra(); }
void rrt_start(void) { SV.mute = 1; muted = 1; start_run(); }
void rrt_scene_set(int s) { scene = s; sel = 0; T = 0; overT = 1; }
void rrt_seed(u32 s) { SV.rng = s | 1; rs = s | 1; }
#endif

#define CX 160
#define CY 130
#define RIN 100.f          /* the paddle's inner face, where the ball bounces */
#define RPAD 8.f           /* paddle thickness */
#define BR 5.f             /* ball radius */
#define LOSTR (RIN + 16.f) /* past this the ball is gone */
#define GRACE 2.f          /* the paddle can still sweep onto a ball whose centre is up to this far past the face */
#define DEF (52.f * D2R)   /* how far a hit on the paddle's tip turns the ball */
#define TICK_ANG (TAU / RR_WHEEL_TICKS)
#define TURN_MAX 16.f      /* how fast the paddle can follow the wheel, radians a second */
static float pad, padT, bx, by, bvx, bvy, spd, readyT, gx, gy, gemT, flashT, hitGlow; static int hits, gems, ballOut;
static float half_w(void) { float d = 34.f - hits * 0.3f; if (hits > 60) d = 16.f - (hits - 60) * 0.04f; return (d < 12 ? 12 : d) * D2R; }
static float ball_speed(void) { float v = hits < 40 ? 135 + 4.f * hits : 295 + 1.5f * (hits - 40); return v > 450 ? 450 : v; }
static void place_gem(void) {
  for (int k = 0; k < 40; k++) {
    float a = grnd() * TAU, r = 18 + grnd() * 52; gx = CX + cos_(a) * r; gy = CY + sin_(a) * r;
    if (hyp(gx - bx, gy - by) > 40) break;
  }
  gemT = 0;
}
static void game_new(void) {
  hits = gems = 0; ballOut = 0; pad = padT = PI * 0.5f; bx = CX; by = CY; bvx = bvy = 0; readyT = 1.0f; flashT = 0; hitGlow = 0;
  place_gem();
}
static u32 game_extra(void) { return (u32)hits; }
static void launch(void) {
  float a = pad + (grnd() * 2 - 1) * 25 * D2R; spd = ball_speed(); bvx = cos_(a) * spd; bvy = sin_(a) * spd;
}
static int pad_covers(float ang) { return fabs_(wrap(ang - pad)) <= half_w() + (BR / RIN) * 0.8f; }
static void game_update(float dt, int wheel) {
  /* the paddle follows the wheel: one turn of the wheel is one turn round the ring */
  padT += wheel * TICK_ANG;
  float d = wrap(padT - pad), mv = TURN_MAX * dt; pad += d > mv ? mv : d < -mv ? -mv : d; pad = wrap(pad); padT = pad + wrap(padT - pad);
  if (flashT > 0) flashT -= dt; if (hitGlow > 0) hitGlow -= dt;
  gemT += dt;
  if (readyT > 0) { readyT -= dt; bx = CX; by = CY; if (readyT <= 0) launch(); return; }
  if (ballOut && hyp(bx - CX, by - CY) > LOSTR + 30) return;
  int n = (int)(dt * spd / 1.2f) + 1;
  float h = dt / n;
  for (int i = 0; i < n; i++) {
    bx += bvx * h; by += bvy * h;
    float dx = bx - CX, dy = by - CY, r = hyp(dx, dy);
    if (r < 0.001f) continue;
    float nx = dx / r, ny = dy / r, out = bvx * nx + bvy * ny;
    if (!ballOut && r + BR >= RIN && out > 0) {
      float ang = atan2_(dy, dx);
      if (r <= RIN - BR + GRACE + BR && pad_covers(ang) && !dying()) {
        float o = clampf(wrap(ang - pad) / half_w(), -1, 1);
        float a2 = ang + PI - o * DEF;
        hits++; score++; spd = ball_speed(); bvx = cos_(a2) * spd; bvy = sin_(a2) * spd;
        bx = CX + nx * (RIN - BR - 0.5f); by = CY + ny * (RIN - BR - 0.5f);
        snd(SND_HIT); hitGlow = 0.12f;
        if (hits % 10 == 0) { pop_text(CX, CY - 40, "FASTER", YEL); snd(SND_LEVEL); }
      } else if (r - BR > RIN - BR + GRACE) ballOut = 1;
    }
    if (ballOut && r > LOSTR) { lose_game("the ball got past the paddle"); }
    if (!ballOut && hyp(bx - gx, by - gy) < BR + 7) {
      gems++; score += 3; pop_text(gx, gy - 10, "+3", GEM2); snd(SND_GOLD); flashT = 0.15f; place_gem();
    }
  }
}
/* ---- drawing ---- */
static void draw_back(void) {
  rectf(0, 0, SW, SH, BG);
  for (int i = 0; i < 26; i++) { int x = (i * 97 + 13) % SW, y = (i * 61 + 29) % SH; pset(x, y, DOTS); pset(x + 1, y, DOTS); }
  circf(CX, CY, (int)(RIN + RPAD + 4), TRACK);
  circf(CX, CY, (int)(RIN + RPAD + 1), BG);
  circf(CX, CY, (int)RIN, DISC);
  ring(CX, CY, 40, DOTS); ring(CX, CY, 70, DOTS);
}
static void draw_paddle(void) {
  float hw = half_w();
  arcband(CX, CY, RIN, RIN + RPAD, pad, hw, hitGlow > 0 ? YEL : PAD);
  arcband(CX, CY, RIN + RPAD - 2, RIN + RPAD, pad, hw, PAD2);
}
static void draw_gem(void) {
  int x = iround(gx), y = iround(gy), s = 6 + ((int)(T * 4) & 1);
  trif(x, y - s - 1, x - s, y, x + s, y, GEM); trif(x - s, y, x + s, y, x, y + s + 1, GEM); trif(x, y - s + 2, x - s + 3, y, x, y, GEM2);
}
static void draw_ball(void) {
  float r = hyp(bx - CX, by - CY);
  if (ballOut && r > LOSTR + 30) return;
  circf(iround(bx), iround(by), (int)BR, ballOut ? RED : BALL);
}
static void hud(void) {
  char b[20] = ""; sputi(b, (i32)score, 1); text(8, 6, b, TXT, 3);
  textr(312, 6, "BEST", DIM, 1); b[0] = 0; sputi(b, (i32)(score > SV.best ? score : SV.best), 1); textr(312, 18, b, DIM, 2);
}
static void game_draw(void) {
  draw_back(); draw_gem(); pops_draw(); draw_paddle(); draw_ball();
  if (readyT > 0 && scene == SC_PLAY) textc(CX, CY - 34, "READY", TXT, 2, 1);
  hud();
}
static void game_title_draw(void) {
  draw_back();
  float keep = pad; pad = T * 1.3f; draw_paddle(); pad = keep;
  circf(CX + 50, CY - 20, (int)BR, BALL);
}

/* ================= desktop test hooks ================= */
#ifdef RR_TEST
static float botErr = 0, botOff = 0, botDelay = 0, botWait = 0; static int botArmed = 0;
void rrt_noise(float e) { botErr = e; }
void rrt_delay(float d) { botDelay = d; }
/* where the ball will meet the paddle face if nothing moves it */
static float predict(void) {
  if (readyT > 0) return pad;
  float px = bx - CX, py = by - CY, v = hyp(bvx, bvy); if (v < 1) return pad;
  float ux = bvx / v, uy = bvy / v, R = RIN - BR, b = px * ux + py * uy, c = px * px + py * py - R * R, disc = b * b - c;
  float t = -b + sqrt_(disc > 0 ? disc : 0);
  return atan2_(py + uy * t, px + ux * t);
}
static float predict_for_test(void) { return predict(); }
/* returns how many wheel ticks the autopilot turns this frame (the host caps it) */
int rrt_bot(void) {
  static int lastHits = -1;
  if (scene != SC_PLAY) return 0;
  if (readyT > 0) { lastHits = -1; botArmed = 0; }
  /* a new flight (a return, or the serve): pick this flight's aim error and wait the reaction time, then turn to where it will land */
  if (readyT <= 0 && (hits != lastHits || !botArmed)) { lastHits = hits; botOff = (grnd() * 2 - 1) * botErr * D2R; botArmed = 1; botWait = botDelay; }
  if (botWait > 0) { botWait -= 1.f / 60; return 0; }
  float want = predict() + botOff, d = wrap(want - padT);
  return (int)(d / TICK_ANG + (d > 0 ? 0.5f : -0.5f));
}
/* sanity checks run by the test host every frame: returns a problem or 0 */
const char *rrt_check(void) {
  float r = hyp(bx - CX, by - CY);
  if (scene != SC_PLAY) return 0;
  if (!ballOut && !dying() && r > RIN + GRACE + 0.01f) return "ball outside the ring but not marked lost";
  if (readyT <= 0 && !dying() && hyp(bvx, bvy) < 50) return "ball nearly stopped";
  if (readyT <= 0 && !ballOut) { float dx = bx - CX, dy = by - CY; float rad = (bvx * dx + bvy * dy) / (r + 0.001f); (void)rad; }
  return 0;
}
int rrt_hits(void) { return hits; }
static int fails = 0;
static void expect(int ok, const char *what) { printf("  %-62s %s\n", what, ok ? "ok" : "FAILED"); if (!ok) fails++; }
static void setup(float ballAng, float r, float dirAng, float padAng) {
  start_run(); readyT = 0; hits = 0; pad = padT = padAng; spd = 200; bx = CX + cos_(ballAng) * r; by = CY + sin_(ballAng) * r; bvx = cos_(dirAng) * spd; bvy = sin_(dirAng) * spd; gx = CX; gy = CY - 200;
}
int rrt_selftest(void) {
  fails = 0;
  setup(0.5f, 80, 0.5f, 0.5f); for (int i = 0; i < 20; i++) game_update(1.f / 60, 0);
  expect(hits == 1 && (bvx * (bx - CX) + bvy * (by - CY)) < 0, "ball straight at the paddle bounces back in");
  setup(0.5f, 80, 0.5f, 0.5f + 0.2f); for (int i = 0; i < 20; i++) game_update(1.f / 60, 0);
  float o = (atan2_(bvy, bvx) - (0.5f + PI)); expect(hits == 1 && wrap(o) > 0.05f, "hit off the paddle's centre turns the ball that way");
  setup(0.5f, 80, 0.5f, 0.5f + 1.2f); for (int i = 0; i < 30; i++) game_update(1.f / 60, 0);
  expect(hits == 0 && dying(), "ball where the paddle is not gets past and ends the run");
  setup(0.5f, RIN - BR - 1, 0.5f, 0.5f + 0.75f); game_update(1.f / 60, 0); { float a2 = wrap(0.5f - pad); padT = pad + a2; }
  for (int i = 0; i < 3; i++) game_update(1.f / 120, 0);
  expect(hits == 1, "paddle swept onto a ball just touching its face still saves it");
  setup(0.5f, RIN + GRACE + 3, 0.5f, 0.5f + 0.75f); padT = 0.5f; for (int i = 0; i < 6; i++) game_update(1.f / 60, 0);
  expect(hits == 0, "a ball already past the face is not pulled back by a late sweep");
  setup(0.5f, RIN - BR - 0.5f, 0.5f + PI, 0.5f); for (int i = 0; i < 4; i++) game_update(1.f / 60, 0);
  expect(hits == 0 && !dying(), "a ball leaving the paddle does not bounce twice");
  { int multi = 0; setup(1.0f, 60, 1.0f, 1.0f); for (int i = 0; i < 600; i++) { int h0 = hits; padT = predict_for_test(); game_update(1.f / 60, 0); if (hits - h0 > 1) multi++; }
    expect(multi == 0 && !dying(), "ten seconds of perfect returns: one bounce per contact, never lost"); }
  return fails;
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
