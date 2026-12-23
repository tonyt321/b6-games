/* Mossputt engine. See mp.h. Plain C99, single file, no libc, no heap. */
#include "mp.h"
#ifdef MP_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
#if defined(MP_FREESTANDING)
void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#endif
typedef uint8_t u8; typedef int8_t i8; typedef int16_t i16; typedef uint16_t u16; typedef int32_t i32; typedef uint32_t u32;

/* ================= palette ================= */
static const u32 PAL[32] = {
  0x0b0e0c, 0x1d4424, 0x2b6332, 0x3f8040, 0x3f8a3e, 0x4fa64a, 0x8fd876, 0x2f7034,
  0xc9a865, 0xe8cf8a, 0x1f4f8f, 0x3f86c8, 0x9fd8f0, 0x9fc4d8, 0xdcf2fa, 0x6b4426,
  0xa8703c, 0xd9a465, 0x6a6e78, 0x9aa0aa, 0xf7f5ec, 0x9a2230, 0xe0444a, 0xf2d33a,
  0xfff1a0, 0xf59ac0, 0x8a5ad8, 0x4f7cff, 0xf08a24, 0x7a8090, 0xc3c9d3, 0x1a1f2a };
enum { INK, NIGHT, HEDGE, HEDGEL, GRN0, GRN1, GRN2, SLD, SAND0, SAND1, WAT0, WAT1, WAT2, ICE0, ICE1, WOOD0,
  WOOD1, WOOD2, STONE0, STONE1, WHITE, RED0, RED1, YEL1, YEL2, PINK, PUR, BLU, ORA, GREY, LGREY, HUD, CLEAR = 255 };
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
static u8 (*fb__p)[MP_W * MP_H];
#define fb (*fb__p)

static u16 PAL565[32];
typedef struct { u8 *px; int w, h; } Surf;
static Surf scr = { 0, MP_W, MP_H };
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
    if (x > -CW * sc && x < MP_W) { const u8 *g = MED[glyph(*s)];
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
int mp_next_sound(void) { if (sndh == sndt) return 0; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return muted ? 0 : s; }

/* ================= partial screen updates ================= */
/* The whole frame is drawn every tick, but backgrounds never move, so most 16x16 tiles come out the
 * same as last time. Each tile is hashed and only changed tiles are reported, merged into rectangles. */
#define DTILE 16
#define TCX (MP_W / DTILE)
#define TCY (MP_H / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
void mp_force_full(void) { tilesValid = 0; }
int mp_dirty_rects(MpRect *out, int max) {
  int n = 0, full = !tilesValid;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * MP_W + tx * DTILE;
      for (int r = 0; r < DTILE; r++, p += MP_W) for (int q = 0; q < 16; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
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
  if (full == 2 || (full && max > 0)) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = MP_W; out[0].h = MP_H; return 1; }
  return n;
}
const uint8_t *mp_framebuffer(void) { return fb; }
const uint32_t *mp_palette(void) { return PAL; }
const uint16_t *mp_palette565(void) { return PAL565; }
static void make565(void) { for (int i = 0; i < 32; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); } }

/* ================= the course ================= */
/* Each hole is a 20x14 grid of 16 px tiles under a 16 px score bar.
 *  ' ' hedge (solid)   '#' stone wall (solid)   '.' green   'T' tee   'H' cup
 *  's' sand (slow)     'w' pond (one stroke penalty)   'i' ice (fast)
 *  '^' 'v' '<' '>' a slope that pushes the ball that way
 *  'o' bumper          'q' 'p' 'b' 'd' half walls: solid top-left, top-right, bottom-left, bottom-right
 *  'M' flower pot sliding left and right, 'm' the same with a short slide, 'N' sliding up and down
 *  '1' burrow that pops the ball out of '2', keeping its speed */
#define GW 20
#define GH 14
#define TS 16
#define TOPY 16
#define NHOLE 18
#define NGARDEN 3
#define HPG 6
#define BR 3.0f
typedef struct { const char *name; u8 par; const char *row[GH]; } HoleDef;
static const char *GARDEN_NAME[NGARDEN] = { "Clover Lawn", "Lily Bank", "Glasshouse" };
static const HoleDef HOLES[NHOLE] = {
  { "First Lawn", 2, { "                    ", "                    ", "                    ", "                    ",
    "   q............p   ", "   ..............   ", "   .T..........H.   ", "   ..............   ", "   b............d   ",
    "                    ", "                    ", "                    ", "                    ", "                    " } },
  { "Dogleg", 3, { "                    ", "                    ", "  q...p             ", "  .T...             ",
    "  .....             ", "  .....             ", "  .....             ", "  .....p            ", "  ...............p  ",
    "  .............H..  ", "  ................  ", "  b..............d  ", "                    ", "                    " } },
  { "Button Bumpers", 3, { "                    ", "                    ", "                    ", "   q............p   ",
    "   ..............   ", "   ........o.....   ", "   .T...o......H.   ", "   ........o.....   ", "   ..............   ",
    "   b............d   ", "                    ", "                    ", "                    ", "                    " } },
  { "Garden Wall", 3, { "                    ", "                    ", "  q..............p  ", "  ................  ",
    "  .T..............  ", "  ................  ", "  #############b..  ", "  #############q..  ", "  ................  ",
    "  ..H.............  ", "  ................  ", "  b..............d  ", "                    ", "                    " } },
  { "Horseshoe", 3, { "                    ", "                    ", "  q...p      q...p  ", "  .T...      .....  ",
    "  .....      ..H..  ", "  .....      .....  ", "  .....      .....  ", "  .....      .....  ", "  .....p    q.....  ",
    "  ................  ", "  .........o......  ", "  b..............d  ", "                    ", "                    " } },
  { "Clover Hill", 3, { "                    ", "      q......p      ", "      ...H....      ", "      ........      ",
    "      vvvvvvvv      ", "      vvvvvvvv      ", "      ........      ", "    q..........p    ", "    ............    ",
    "    ......o.....    ", "    ............    ", "    .....T......    ", "    b..........d    ", "                    " } },
  { "Lily Pad", 2, { "                    ", "                    ", "                    ", "  q..............p  ",
    "  ................  ", "  ......www.......  ", "  .T....www.....H.  ", "  ......www.......  ", "  ................  ",
    "  b..............d  ", "                    ", "                    ", "                    ", "                    " } },
  { "Sand Trap", 3, { "                    ", "                    ", "                    ", "   q............p   ",
    "   ..............   ", "   .T.......sss..   ", "   .........sHs..   ", "   .........sss..   ", "   ..............   ",
    "   b............d   ", "                    ", "                    ", "                    ", "                    " } },
  { "Brook Crossing", 3, { "                    ", "  q.....www......p  ", "  ......www.......  ", "  .T....www.......  ",
    "  ......www.......  ", "  ................  ", "  ................  ", "  ......www.......  ", "  ......www.......  ",
    "  ......www.......  ", "  ......www.....H.  ", "  b.....www......d  ", "                    ", "                    " } },
  { "Downhill Pond", 3, { "                    ", "                    ", "  q..............p  ", "  .T..vvvvvv....H.  ",
    "  ....vvvvvv......  ", "  ....vvvvvv......  ", "  ....vvvvvv......  ", "  ....wwwwww......  ", "  ....wwwwww......  ",
    "  b...wwwwww.....d  ", "                    ", "                    ", "                    ", "                    " } },
  { "Switchback", 4, { "                    ", "  q..............p  ", "  .T............ss  ", "  ..............ss  ",
    "  ############....  ", "  ############....  ", "  ss..............  ", "  ss..............  ", "  ....############  ",
    "  ....############  ", "  ..............H.  ", "  b..............d  ", "                    ", "                    " } },
  { "Lily Island", 4, { "                    ", "  q..............p  ", "  .T..............  ", "  ................  ",
    "  ...wwwssssswww..  ", "  ...www.....www..  ", "  ...www..H..www..  ", "  ...www.....www..  ", "  ...wwwwwwwwwww..  ",
    "  ................  ", "  b..............d  ", "                    ", "                    ", "                    " } },
  { "Frost Lane", 2, { "                    ", "                    ", "                    ", "                    ",
    "  q..............p  ", "  ..iiiiiiiiii...w  ", "  .Tiiiiiiiiii..H.  ", "  ..iiiiiiiiii...w  ", "  b..............d  ",
    "                    ", "                    ", "                    ", "                    ", "                    " } },
  { "Sliding Pot", 3, { "                    ", "                    ", "  q..............p  ", "  ................  ",
    "  .T..............  ", "  ................  ", "  ######.M..######  ", "  ................  ", "  ................  ",
    "  .............H..  ", "  b..............d  ", "                    ", "                    ", "                    " } },
  { "Burrow Run", 3, { "                    ", "                    ", "                    ", "  q.....p  q.....p  ",
    "  .......  .......  ", "  .T.....  .....H.  ", "  .......  .......  ", "  .......  .......  ", "  ....1..  ...2...  ",
    "  .......  .......  ", "  b.....d  b.....d  ", "                    ", "                    ", "                    " } },
  { "Ice Bumpers", 3, { "                    ", "                    ", "  q..............p  ", "  .T..............  ",
    "  ..iiiiiiiiiiii..  ", "  ..ii.o..o..oii..  ", "  ..iiiiiiiiiiii..  ", "  ..ii.o..o..oii..  ", "  ..iiiiiiiiiiii..  ",
    "  .............H..  ", "  b..............d  ", "                    ", "                    ", "                    " } },
  { "Pot Parade", 3, { "                    ", "                    ", "  q..............p  ", "  ......^^........  ",
    "  ......^^........  ", "  .T....^^N..N..H.  ", "  ......^^........  ", "  ......^^........  ", "  b..............d  ",
    "                    ", "                    ", "                    ", "                    ", "                    " } },
  { "Grand Glasshouse", 3, { "                    ", "  q..............p  ", "  ..2.............  ", "  ...........#....  ",
    "  ...........#....  ", "  iiiiiiiiiii#....  ", "  iiiiiiiiiii#..H.  ", "  ...........#....  ", "  ...........#....  ",
    "  .1.........##m.#  ", "  ................  ", "  ...T............  ", "  b..............d  ", "                    " } },
};

/* ================= the loaded hole ================= */
typedef struct { i16 x0, y0, x1, y1; i8 nx, ny; } Seg;  /* n points to the open side (x2 for diagonals) */
#define MAXSEG 250   /* the busiest hole has about 100 */
#define SEGPT 24
static Seg (*segs__p)[MAXSEG];
#define segs (*segs__p)
 static int nseg;
static u8 (*tileSegs__p)[GH][GW][SEGPT];
#define tileSegs (*tileSegs__p)
 static u8 tileSegN[GH][GW];
static char (*grid__p)[GH][GW];
#define grid (*grid__p)

typedef struct { float cx, cy; u8 kind; float ph; } Mover;
static Mover movers[8]; static int nmov;
typedef struct { float x, y; } Pt;
static Pt bumpers[16]; static float bumpFlash[16]; static int nbump;
static Pt tee, cup, warpIn[2], warpOut[2]; static int nwarp;
static int holeIdx = 0;
static int solid_tile(char c) { return c == ' ' || c == '#' || c == 0; }
static int is_diag(char c) { return c == 'q' || c == 'p' || c == 'b' || c == 'd'; }
static char tile_at(int r, int c) { return (r < 0 || r >= GH || c < 0 || c >= GW) ? 0 : grid[r][c]; }
/* side solid: dir 0 up, 1 right, 2 down, 3 left */
static int side_solid(char t, int dir) {
  if (solid_tile(t)) return 1;
  switch (t) { case 'q': return dir == 0 || dir == 3; case 'p': return dir == 0 || dir == 1; case 'b': return dir == 2 || dir == 3; case 'd': return dir == 2 || dir == 1; }
  return 0;
}
static int pt_solid(float x, float y) {
  if (y < TOPY) return 1; int c = (int)floor_(x / TS), r = (int)floor_((y - TOPY) / TS); char t = tile_at(r, c);
  if (solid_tile(t)) return 1; if (!is_diag(t)) return 0;
  float u = x / TS - c, v = (y - TOPY) / TS - r;
  switch (t) { case 'q': return u + v < 1; case 'p': return u > v; case 'b': return u < v; case 'd': return u + v > 1; }
  return 0;
}
static char ground_at(float x, float y) { int c = (int)floor_(x / TS), r = (int)floor_((y - TOPY) / TS); return tile_at(r, c); }
static void add_seg(int x0, int y0, int x1, int y1, int nx, int ny) {
  if (nseg >= MAXSEG) return; Seg *s = &segs[nseg++]; s->x0 = (i16)x0; s->y0 = (i16)y0; s->x1 = (i16)x1; s->y1 = (i16)y1; s->nx = (i8)nx; s->ny = (i8)ny;
}
static void load_hole(int h) {
  holeIdx = h; const HoleDef *H = &HOLES[h]; nseg = 0; nmov = 0; nbump = 0; nwarp = 0;
  for (int r = 0; r < GH; r++) for (int c = 0; c < GW; c++) grid[r][c] = H->row[r][c];
  for (int r = 0; r < GH; r++) for (int c = 0; c < GW; c++) {
    char t = grid[r][c]; float cx = c * TS + 8.f, cy = TOPY + r * TS + 8.f;
    int x0 = c * TS, y0 = TOPY + r * TS, x1 = x0 + TS, y1 = y0 + TS;
    static const int DR[4] = { -1, 0, 1, 0 }, DC[4] = { 0, 1, 0, -1 };
    for (int d = 0; d < 4; d++) {
      char n = tile_at(r + DR[d], c + DC[d]); if (!n) continue;
      if (side_solid(t, d) && !side_solid(n, (d + 2) & 3)) {
        if (d == 0) add_seg(x0, y0, x1, y0, 0, -1); else if (d == 1) add_seg(x1, y0, x1, y1, 1, 0);
        else if (d == 2) add_seg(x0, y1, x1, y1, 0, 1); else add_seg(x0, y0, x0, y1, -1, 0);
      }
    }
    switch (t) {
      case 'q': add_seg(x1, y0, x0, y1, 1, 1); break;
      case 'p': add_seg(x0, y0, x1, y1, -1, 1); break;
      case 'b': add_seg(x0, y0, x1, y1, 1, -1); break;
      case 'd': add_seg(x1, y0, x0, y1, -1, -1); break;
      case 'T': tee.x = cx; tee.y = cy; break;
      case 'H': cup.x = cx; cup.y = cy; break;
      case 'o': if (nbump < 16) { bumpers[nbump].x = cx; bumpers[nbump].y = cy; bumpFlash[nbump] = 0; nbump++; } break;
      case 'M': case 'm': case 'N': if (nmov < 8) { Mover *m = &movers[nmov++]; m->cx = cx; m->cy = cy; m->kind = (u8)t; m->ph = c * 0.9f + r * 0.4f; } break;
      case '1': warpIn[0].x = cx; warpIn[0].y = cy; if (nwarp < 1) nwarp = 1; break;
      case '2': warpOut[0].x = cx; warpOut[0].y = cy; break;
    }
  }
  /* segments near each tile, so collisions only test a few */
  for (int r = 0; r < GH; r++) for (int c = 0; c < GW; c++) {
    int n = 0; float bx0 = c * TS - 6.f, by0 = TOPY + r * TS - 6.f, bx1 = bx0 + TS + 12, by1 = by0 + TS + 12;
    for (int i = 0; i < nseg && n < SEGPT; i++) {
      Seg *s = &segs[i]; float sx0 = minf(s->x0, s->x1), sx1 = maxf(s->x0, s->x1), sy0 = minf(s->y0, s->y1), sy1 = maxf(s->y0, s->y1);
      if (sx1 < bx0 || sx0 > bx1 || sy1 < by0 || sy0 > by1) continue; tileSegs[r][c][n++] = (u8)i;
    }
    tileSegN[r][c] = (u8)n;
  }
}

/* ================= ball physics ================= */
#define STEP (1.f / 240)
#define DEC_GREEN 150.f
#define DEC_SAND 560.f
#define DEC_ICE 32.f
#define SLOPE_A 115.f
#define VMAX 420.f
enum { EV_WALL = 1, EV_BUMP = 2, EV_SAND = 4, EV_WATER = 8, EV_CUP = 16, EV_WARP = 32, EV_STOP = 64, EV_POT = 128 };
typedef struct { float x, y, vx, vy, t, stuck, warpCd, px, py; u8 rolling, inSand, pad0, pad1; } Ball;
static void mover_pos(const Mover *m, float t, float *x, float *y, float *vx, float *vy) {
  float per = m->kind == 'N' ? 2.4f : m->kind == 'm' ? 1.6f : 2.6f, amp = m->kind == 'N' ? 28.f : m->kind == 'm' ? 8.f : 24.f;
  float w = TAU / per, a = w * t + m->ph, s = sin_(a) * amp, v = cos_(a) * amp * w;
  if (m->kind == 'N') { *x = m->cx; *y = m->cy + s; *vx = 0; *vy = v; } else { *x = m->cx + s; *y = m->cy; *vx = v; *vy = 0; }
}
static int bump_hit = -1;
static int collide(Ball *b) {
  int ev = 0; int c = (int)floor_(b->x / TS), r = (int)floor_((b->y - TOPY) / TS);
  if (r >= 0 && r < GH && c >= 0 && c < GW) {
    for (int k = 0; k < tileSegN[r][c]; k++) {
      const Seg *s = &segs[tileSegs[r][c][k]];
      float ex = s->x1 - s->x0, ey = s->y1 - s->y0, L2 = ex * ex + ey * ey;
      float u = ((b->x - s->x0) * ex + (b->y - s->y0) * ey) / L2; u = clampf(u, 0, 1);
      float qx = s->x0 + ex * u, qy = s->y0 + ey * u, dx = b->x - qx, dy = b->y - qy, d2 = dx * dx + dy * dy;
      if (d2 >= BR * BR) continue;
      float d = sqrt_(d2), nx, ny;
      if (d < 0.001f) { float nl = hyp(s->nx, s->ny); nx = s->nx / nl; ny = s->ny / nl; } else { nx = dx / d; ny = dy / d; }
      b->x = qx + nx * BR; b->y = qy + ny * BR;
      float vn = b->vx * nx + b->vy * ny;
      if (vn < 0) { if (vn < -25) ev |= EV_WALL; b->vx -= 1.72f * vn * nx; b->vy -= 1.72f * vn * ny; float tx = -ny, tv = b->vx * tx + b->vy * nx; b->vx -= 0.05f * tv * tx; b->vy -= 0.05f * tv * nx; }
    }
  }
  for (int i = 0; i < nbump; i++) {
    float dx = b->x - bumpers[i].x, dy = b->y - bumpers[i].y, d2 = dx * dx + dy * dy, rr = 6 + BR;
    if (d2 >= rr * rr) continue; float d = sqrt_(d2); if (d < 0.01f) { dx = 1; dy = 0; d = 1; }
    float nx = dx / d, ny = dy / d; b->x = bumpers[i].x + nx * rr; b->y = bumpers[i].y + ny * rr;
    float vn = b->vx * nx + b->vy * ny;
    if (vn < 0) { float out = maxf(-vn + 60.f, 110.f); b->vx += (-vn + out) * nx; b->vy += (-vn + out) * ny; ev |= EV_BUMP; bump_hit = i; }
  }
  for (int i = 0; i < nmov; i++) {
    float mx, my, mvx, mvy; mover_pos(&movers[i], b->t, &mx, &my, &mvx, &mvy);
    float qx = clampf(b->x, mx - 7, mx + 7), qy = clampf(b->y, my - 7, my + 7), dx = b->x - qx, dy = b->y - qy, d2 = dx * dx + dy * dy;
    if (d2 >= BR * BR) continue;
    float d = sqrt_(d2), nx, ny;
    if (d < 0.001f) { /* centre inside the pot: push out the short way */
      float l = b->x - (mx - 7), rgt = (mx + 7) - b->x, up = b->y - (my - 7), dn = (my + 7) - b->y, m = minf(minf(l, rgt), minf(up, dn));
      nx = m == l ? -1.f : m == rgt ? 1.f : 0; ny = nx != 0 ? 0 : (m == up ? -1.f : 1.f); qx = nx < 0 ? mx - 7 : nx > 0 ? mx + 7 : b->x; qy = ny < 0 ? my - 7 : ny > 0 ? my + 7 : b->y;
    } else { nx = dx / d; ny = dy / d; }
    b->x = qx + nx * BR; b->y = qy + ny * BR;
    float rvx = b->vx - mvx, rvy = b->vy - mvy, vn = rvx * nx + rvy * ny;
    if (vn < 0) { rvx -= 1.7f * vn * nx; rvy -= 1.7f * vn * ny; b->vx = rvx + mvx; b->vy = rvy + mvy; if (vn < -25) ev |= EV_POT; }
  }
  return ev;
}
/* one physics step; returns event bits */
static int ball_step(Ball *b) {
  int ev = 0; b->t += STEP; if (b->warpCd > 0) b->warpCd -= STEP;
  if (!b->rolling) return 0;
  char g = ground_at(b->x, b->y);
  float ax = 0, ay = 0, dec = DEC_GREEN;
  switch (g) { case '^': ay = -SLOPE_A; break; case 'v': ay = SLOPE_A; break; case '<': ax = -SLOPE_A; break; case '>': ax = SLOPE_A; break;
    case 's': dec = DEC_SAND; if (!b->inSand) ev |= EV_SAND; break; case 'i': dec = DEC_ICE; break; }
  b->inSand = g == 's';
  float cdx = cup.x - b->x, cdy = cup.y - b->y, cd = hyp(cdx, cdy);
  if (cd < 7 && cd > 0.01f) { float pull = 200.f * (1 - cd / 7); ax += cdx / cd * pull; ay += cdy / cd * pull; }
  b->vx += ax * STEP; b->vy += ay * STEP;
  float sp = hyp(b->vx, b->vy);
  if (sp > 0) { float ns = sp - dec * STEP; if (ns < 0) ns = 0; b->vx *= ns / sp; b->vy *= ns / sp; sp = ns; }
  if (sp > VMAX + 80) { b->vx *= (VMAX + 80) / sp; b->vy *= (VMAX + 80) / sp; }
  b->px = b->x; b->py = b->y;
  b->x += b->vx * STEP; b->y += b->vy * STEP;
  ev |= collide(b);
  if (pt_solid(b->x, b->y)) { b->x = b->px; b->y = b->py; b->vx = -b->vx * 0.5f; b->vy = -b->vy * 0.5f; }
  cd = hyp(cup.x - b->x, cup.y - b->y); sp = hyp(b->vx, b->vy);
  if (cd < 3.6f && sp < 150) { b->rolling = 0; b->x = cup.x; b->y = cup.y; return ev | EV_CUP; }
  g = ground_at(b->x, b->y);
  if (g == 'w') { b->rolling = 0; return ev | EV_WATER; }
  if (nwarp && b->warpCd <= 0 && hyp(warpIn[0].x - b->x, warpIn[0].y - b->y) < 5.5f) {
    float s = sp > 1 ? sp : 1, ux = sp > 1 ? b->vx / s : 0, uy = sp > 1 ? b->vy / s : 1;
    if (sp < 70) { b->vx = ux * 70; b->vy = uy * 70; }
    b->x = warpOut[0].x + ux * 9; b->y = warpOut[0].y + uy * 9; b->warpCd = 0.5f; ev |= EV_WARP;
  }
  int slope = g == '^' || g == 'v' || g == '<' || g == '>';
  if (sp < 9) b->stuck += STEP; else b->stuck = 0;
  if ((!slope && sp < 5) || b->stuck > 0.6f) { b->rolling = 0; b->vx = b->vy = 0; ev |= EV_STOP; }
  return ev;
}

/* ================= tile art ================= */
static u8 (*TILE__p)[12][256];
#define TILE (*TILE__p)

enum { TL_HEDGE, TL_STONE, TL_GA, TL_GB, TL_SAND, TL_WATER, TL_ICE, TL_UP, TL_RIGHT, TL_DOWN, TL_LEFT, TL_SLAB };
static void build_tiles(void) {
  for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
    u32 h = ihash((u32)(x * 31 + y * 977 + 7)), h2 = ihash(h);
    int i = y * 16 + x;
    /* hedge: overlapping leaf clumps with light tops and dark gaps */
    { int best = 99, top = 0; static const int CX[5] = { 3, 11, 7, 15, -1 }, CY[5] = { 4, 3, 11, 12, 12 };
      for (int k = 0; k < 5; k++) { int dx = x - CX[k], dy = y - CY[k]; if (dx > 8) dx -= 16; if (dx < -8) dx += 16; int dd = dx * dx + dy * dy; if (dd < best) { best = dd; top = dy < -1; } }
      TILE[TL_HEDGE][i] = (u8)(best > 20 ? NIGHT : (top && (h & 3)) ? HEDGEL : ((h & 7) == 0 ? NIGHT : HEDGE)); }
    /* stone: blocks with mortar */
    { int row = y / 8, off = row ? 4 : 0; int mort = (y % 8 == 7) || ((x + off) % 8 == 7); TILE[TL_STONE][i] = (u8)(mort ? STONE0 : ((h & 7) == 0 ? STONE0 : (y % 8 == 0 ? LGREY : STONE1))); }
    /* greens: two mowing shades with a few blades */
    TILE[TL_GA][i] = (u8)((h & 15) == 0 ? GRN0 : GRN1); TILE[TL_GB][i] = (u8)((h & 15) == 0 ? GRN1 : GRN0);
    TILE[TL_SAND][i] = (u8)((h & 7) == 0 ? SAND0 : (h2 & 15) == 0 ? WHITE : SAND1);
    { int w = ((x + y * 2 + ((y / 4) & 1) * 5) % 9); TILE[TL_WATER][i] = (u8)(w == 0 && (y & 3) == 1 ? WAT2 : (w < 3 && (y & 3) == 1) ? WAT1 : WAT0); }
    TILE[TL_ICE][i] = (u8)(((x + y) % 11 == 0 && (h & 1)) || ((x - y + 16) % 13 == 0) ? WHITE : ((h & 7) == 0 ? ICE0 : ICE1));
    TILE[TL_SLAB][i] = (u8)((x == 0 || y == 0) ? GRN2 : GRN0);
  }
  /* slopes: green with chevrons pointing downhill */
  for (int d = 0; d < 4; d++) for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
    int u = x, v = y; /* draw for "up", then rotate */
    int on = 0; { int vv = (v + 16) % 8; int ax = u - 8; if (ax < 0) ax = -ax; on = (vv == ax / 1 + 0 && ax < 4) || (vv == ax + 1 && ax < 4); }
    int sx, sy; switch (d) { case 0: sx = x; sy = y; break; case 1: sx = 15 - y; sy = x; break; case 2: sx = x; sy = 15 - y; break; default: sx = y; sy = 15 - x; }
    TILE[TL_UP + d][sy * 16 + sx] = (u8)(on ? GRN2 : SLD);
  }
}
static void blit_tile(int x, int y, const u8 *s) { for (int j = 0; j < 16; j++) { int yy = y + j; if ((unsigned)yy >= MP_H) continue; u8 *d = fb + yy * MP_W + x; const u8 *q = s + j * 16; for (int i = 0; i < 16; i++) d[i] = q[i]; } }
static const u8 *ground_tile(char t, int r, int c) {
  switch (t) {
    case ' ': return TILE[TL_HEDGE]; case '#': return TILE[TL_STONE]; case 's': return TILE[TL_SAND]; case 'w': return TILE[TL_WATER]; case 'i': return TILE[TL_ICE];
    case '^': return TILE[TL_UP]; case '>': return TILE[TL_RIGHT]; case 'v': return TILE[TL_DOWN]; case '<': return TILE[TL_LEFT];
  }
  return ((r + c) & 1) ? TILE[TL_GA] : TILE[TL_GB];
}
/* the ground a half wall stands on: copy a neighbour so ice and sand reach the corner */
static char diag_floor(int r, int c) {
  static const int DR[4] = { 0, 1, 0, -1 }, DC[4] = { 1, 0, -1, 0 };
  for (int k = 0; k < 4; k++) { char n = tile_at(r + DR[k], c + DC[k]); if (n == 's' || n == 'i' || n == 'w') return n; }
  return '.';
}
static void draw_course_bg(void) {
  for (int r = 0; r < GH; r++) for (int c = 0; c < GW; c++) {
    char t = grid[r][c]; int x = c * TS, y = TOPY + r * TS;
    if (is_diag(t)) {
      const u8 *g = ground_tile(diag_floor(r, c), r, c), *hd = TILE[TL_HEDGE];
      for (int j = 0; j < 16; j++) for (int i = 0; i < 16; i++) {
        int s; switch (t) { case 'q': s = i + j < 15; break; case 'p': s = i > j; break; case 'b': s = i < j; break; default: s = i + j > 15; }
        fb[(y + j) * MP_W + x + i] = s ? hd[j * 16 + i] : g[j * 16 + i];
      }
    } else blit_tile(x, y, ground_tile(t, r, c));
  }
  /* wooden rails along every wall edge, on the wall side */
  for (int i = 0; i < nseg; i++) {
    const Seg *s = &segs[i];
    if (s->nx && s->ny) { /* diagonal */
      for (int k = 0; k <= 16; k++) { int x = s->x0 + (s->x1 - s->x0) * k / 16, y = s->y0 + (s->y1 - s->y0) * k / 16;
        pset(x, y, WOOD2); pset(x - s->nx, y - s->ny, WOOD1); pset(x - s->nx, y, WOOD1); pset(x, y - s->ny, WOOD1); pset(x - 2 * s->nx, y - s->ny, WOOD0); }
      continue;
    }
    if (s->ny) { int y = s->y0, x0 = mini(s->x0, s->x1), x1 = maxi(s->x0, s->x1); int yy = s->ny < 0 ? y : y - 3;
      hline(x0, x1 - 1, yy, s->ny < 0 ? WOOD2 : WOOD0); hline(x0, x1 - 1, yy + 1, WOOD1); hline(x0, x1 - 1, yy + 2, s->ny < 0 ? WOOD0 : WOOD2);
    } else { int x = s->x0, y0 = mini(s->y0, s->y1), y1 = maxi(s->y0, s->y1); int xx = s->nx < 0 ? x : x - 3;
      for (int y = y0; y < y1; y++) { pset(xx, y, s->nx < 0 ? WOOD2 : WOOD0); pset(xx + 1, y, WOOD1); pset(xx + 2, y, s->nx < 0 ? WOOD0 : WOOD2); } }
  }
  /* small flowers in the hedge */
  for (int r = 0; r < GH; r++) for (int c = 0; c < GW; c++) if (grid[r][c] == ' ') { u32 h = ihash((u32)(r * 57 + c * 13 + holeIdx * 101));
    if ((h & 7) == 0) { int x = c * TS + 3 + (int)(h >> 8) % 10, y = TOPY + r * TS + 3 + (int)(h >> 12) % 10, col = (h >> 16) & 1 ? PINK : YEL1;
      pset(x, y, col); pset(x - 1, y, col); pset(x + 1, y, col); pset(x, y - 1, col); pset(x, y + 1, col); pset(x, y, WHITE); } }
}
static void draw_burrow(float x, float y, int out) {
  ellf((int)x, (int)y, 6, 5, WOOD0); ellf((int)x, (int)y, 4, 3, INK); if (out) { pset((int)x - 2, (int)y - 4, WOOD2); pset((int)x + 2, (int)y - 4, WOOD2); }
  else { hline((int)x - 5, (int)x + 5, (int)y + 5, WOOD1); }
}
static void draw_cup(void) {
  int x = (int)cup.x, y = (int)cup.y;
  circf(x, y, 5, GRN2); circf(x, y, 4, INK); hline(x - 2, x + 2, y + 3, NIGHT);
}
static void draw_flag(float a) {
  int x = (int)cup.x + 1, y = (int)cup.y;
  for (int k = 1; k < 16; k++) pset(x, y - k, k < 3 ? GREY : WHITE);
  int w = (int)(sin_(a) * 1.5f);
  for (int j = 0; j < 5; j++) hline(x + 1, x + 6 + (j == 2 ? w : 0) - (j == 0 || j == 4), y - 15 + j, j == 0 ? RED1 : RED0 + (j < 3));
}
static void draw_bumper(int i) {
  int x = (int)bumpers[i].x, y = (int)bumpers[i].y, f = bumpFlash[i] > 0;
  circf(x + 1, y + 2, 6, NIGHT); circf(x, y, 6, f ? WHITE : RED0); circf(x, y, 5, f ? YEL2 : RED1); circf(x, y, 2, f ? WHITE : PINK); pset(x - 2, y - 3, WHITE);
}
static void draw_pot(float x, float y) {
  int ix = (int)(x + 0.5f), iy = (int)(y + 0.5f);
  rectf(ix - 6, iy - 5, 13, 13, NIGHT);
  rectf(ix - 7, iy - 7, 14, 4, WOOD2); rectf(ix - 6, iy - 3, 12, 9, ORA); rectf(ix - 6, iy - 3, 3, 9, WOOD2); rectf(ix + 3, iy - 3, 3, 9, WOOD1);
  hline(ix - 7, ix + 6, iy - 7, YEL2); hline(ix - 6, ix + 5, iy + 6, WOOD0);
  pset(ix - 2, iy - 9, GRN2); pset(ix + 1, iy - 10, GRN2); pset(ix, iy - 8, GRN1); pset(ix - 1, iy - 9, GRN1);
}

/* ================= Tuck the tortoise ================= */
static const char *TUCK[9] = {
  "...kkkkkk.......", ".kkGGgGGgkk.....", "kGGgGGgGGgGk.kk.", "kgGGgGGgGGgkkyyk", "kGGgGGgGGgGkyywk",
  "kkkkkkkkkkkkyyyk", ".kyykkyykkyykkk.", ".kyyk.kyyk.kyyk.", "..kk...kk...kk.." };
static void draw_tuck(int x, int y, int flip, int sc, int blink) {
  for (int j = 0; j < 9; j++) for (int i = 0; i < 16; i++) {
    char ch = TUCK[j][flip ? 15 - i : i]; int c;
    switch (ch) { case 'k': c = INK; break; case 'G': c = WOOD2; break; case 'g': c = WOOD1; break; case 'y': c = GRN2; break; case 'w': c = blink ? GRN2 : WHITE; break; default: continue; }
    if (sc == 1) pset(x + i, y + j, c); else rectf(x + i * sc, y + j * sc, sc, sc, c);
  }
}

/* ================= save ================= */
#define MAGIC 0x5054534du  /* "MSTP" */
#define VER 1
enum { MODE_NONE, MODE_ROUND, MODE_PRACTICE };
typedef struct {
  u32 magic; u16 ver; u8 mute, ball;
  u8 opened, tips, pad0, pad1;                 /* opened: how many gardens you can play (1..3) */
  u8 best[NHOLE];                              /* best strokes per hole, 0 = not played */
  u8 bestRound[NGARDEN];                       /* best round total per garden, 0 = none */
  u8 aces, pad2;
  u16 rounds, holesPlayed;
  u32 strokesAll, playT;
  /* the round in progress, so you can switch off and carry on */
  u8 mode, garden, hole, shots;                /* hole: 0..5 inside the garden */
  u8 card[HPG];                                /* strokes on the holes already finished this round */
  u8 fine, pad3;
  float bx, by, aim, ht;                       /* ball at rest, aim in degrees, hole clock */
} Save;
static Save SV;
static int dirty = 0;
static int hole_par(int h) { return HOLES[h].par; }
static int stars_for(int h, int strokes) { int p = hole_par(h); if (!strokes) return 0; if (strokes < p || strokes == 1) return 3; if (strokes == p) return 2; if (strokes <= p + 2) return 1; return 0; }
static int total_stars(void) { int n = 0; for (int h = 0; h < NHOLE; h++) n += stars_for(h, SV.best[h]); return n; }
static int garden_par(int g) { int p = 0; for (int i = 0; i < HPG; i++) p += hole_par(g * HPG + i); return p; }
static int garden_stars(int g) { int n = 0; for (int i = 0; i < HPG; i++) n += stars_for(g * HPG + i, SV.best[g * HPG + i]); return n; }
/* rewards unlocked by stars */
#define NBALL 6
static const char *BALL_NAME[NBALL] = { "Daisy white", "Buttercup", "Rosehip", "Bluebell", "Plum", "Golden acorn" };
static const u8 BALL_STARS[NBALL] = { 0, 6, 14, 22, 32, 44 };
static const u8 BALL_COL[NBALL][3] = { { WHITE, LGREY, GREY }, { YEL2, YEL1, ORA }, { PINK, RED1, RED0 }, { ICE1, BLU, PUR }, { PINK, PUR, NIGHT }, { YEL2, YEL1, WOOD1 } };
#define STARS_GUIDE 9
#define STARS_STEADY 26
static int has_guide(void) { return total_stars() >= STARS_GUIDE; }
static int has_steady(void) { return total_stars() >= STARS_STEADY; }

/* ================= effects ================= */
enum { FX_SPLASH = 1, FX_PUFF, FX_SPARK, FX_RING };
typedef struct { float x, y, vx, vy, t, life; u8 kind, c, on, pad; } Fx;
#define NFX 40
static Fx (*fx__p)[NFX];
#define fx (*fx__p)

static void fx_new(int kind, float x, float y, float vx, float vy, float life, int c) {
  for (int i = 0; i < NFX; i++) if (!fx[i].on) { Fx *f = &fx[i]; f->on = 1; f->kind = (u8)kind; f->x = x; f->y = y; f->vx = vx; f->vy = vy; f->t = 0; f->life = life; f->c = (u8)c; return; }
}
static void clear_fx(void) { for (int i = 0; i < NFX; i++) fx[i].on = 0; }
static void burst(int kind, float x, float y, int n, float sp, int c) { for (int i = 0; i < n; i++) { float a = rnd() * TAU, s = sp * (0.4f + rnd() * 0.6f); fx_new(kind, x, y, cos_(a) * s, sin_(a) * s, 0.4f + rnd() * 0.3f, c); } }
static void update_fx(float dt) { for (int i = 0; i < NFX; i++) if (fx[i].on) { Fx *f = &fx[i]; f->t += dt; if (f->t >= f->life) { f->on = 0; continue; } f->x += f->vx * dt; f->y += f->vy * dt; f->vx *= 0.9f; f->vy *= 0.9f; } }
static void draw_fx(void) {
  for (int i = 0; i < NFX; i++) if (fx[i].on) { Fx *f = &fx[i];
    if (f->kind == FX_RING) { int r = 2 + (int)(f->t / f->life * 9); ello((int)f->x, (int)f->y, r, r * 2 / 3 + 1, f->c); }
    else { pset((int)f->x, (int)f->y, f->c); if (f->kind == FX_PUFF) pset((int)f->x + 1, (int)f->y, f->c); } }
}
typedef struct { float x, y, t; char s[20]; u8 c, on; } Pop;
static Pop pop;
static void popup(float x, float y, const char *s, int c) { pop.on = 1; pop.t = 0; pop.c = (u8)c; pop.s[0] = 0; scat(pop.s, s); int w = tw(s, 1) / 2 + 2;
  if (x < w + 2) x = (float)(w + 2); if (x > MP_W - w - 2) x = (float)(MP_W - w - 2); if (y < TOPY + 4) y = TOPY + 4; pop.x = x; pop.y = y; }

/* ================= game state ================= */
enum { SC_TITLE, SC_GARDEN, SC_PICK, SC_CARD, SC_PLAY, SC_PAUSE, SC_DONE, SC_ROUND, SC_HELP, SC_BALLS };
enum { ST_AIM, ST_METER, ST_ROLL, ST_WATER, ST_SINK };
static int scene = SC_TITLE, sel = 0, st = ST_AIM, menuAcc = 0, nav = 0, helpPage = 0, pickG = 0, practice = 0;
static float T = 0, stT = 0, meter = 0, meterT = 0, lastPow = -1, sinkT = 0, cardT = 0, doneT = 0;
static Ball ball; static float shotX, shotY; static int lastScore = 0, newBest = 0, roundNewBest = 0, roundUnlock = 0;
static float tuckX, tuckY; static int tuckFlip = 0;
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0, fineHint = 0;

static float aim_to_cup(void) { return atan2_(cup.y - SV.by, cup.x - SV.bx) / D2R; }
static void place_tuck(void) { float a = SV.aim * D2R; tuckX = SV.bx - cos_(a) * 14 - 8; tuckY = SV.by - sin_(a) * 10 - 6; if (tuckY < TOPY) tuckY = TOPY; if (tuckX < 0) tuckX = 0; if (tuckX > MP_W - 16) tuckX = MP_W - 16; tuckFlip = cos_(a) < 0; }
static void start_hole(int h) {
  load_hole(h); SV.bx = tee.x; SV.by = tee.y; SV.shots = 0; SV.ht = 0; SV.aim = aim_to_cup();
  memset(&ball, 0, sizeof ball); ball.x = SV.bx; ball.y = SV.by; st = ST_AIM; meter = 0; lastPow = -1; clear_fx(); pop.on = 0; place_tuck();
  scene = SC_CARD; cardT = 0; dirty = 1;
}
static void resume_hole(void) {
  load_hole(SV.garden * HPG + SV.hole);
  if (pt_solid(SV.bx, SV.by) || ground_at(SV.bx, SV.by) == 'w') { SV.bx = tee.x; SV.by = tee.y; }
  memset(&ball, 0, sizeof ball); ball.x = SV.bx; ball.y = SV.by; ball.t = SV.ht; st = ST_AIM; meter = 0; lastPow = -1; clear_fx(); pop.on = 0; place_tuck();
  scene = SC_CARD; cardT = 0;
}
static int cur_hole(void) { return SV.garden * HPG + SV.hole; }
static int max_shots(void) { return 8; }
static void strike(float pw) {
  float a = SV.aim * D2R, v = 14 + pw * (VMAX - 14);
  ball.x = SV.bx; ball.y = SV.by; ball.vx = cos_(a) * v; ball.vy = sin_(a) * v; ball.rolling = 1; ball.stuck = 0; ball.inSand = ground_at(ball.x, ball.y) == 's';
  shotX = SV.bx; shotY = SV.by; SV.shots++; SV.strokesAll++; st = ST_ROLL; stT = 0; lastPow = pw; snd(MSND_PUTT);
}
static const char *score_name(int s, int p) {
  if (s == 1) return "HOLE IN ONE!"; int d = s - p;
  if (d <= -3) return "ALBATROSS!"; if (d == -2) return "EAGLE!"; if (d == -1) return "BIRDIE!"; if (d == 0) return "PAR"; if (d == 1) return "BOGEY"; if (d == 2) return "DOUBLE BOGEY";
  return "ON TO THE NEXT";
}
static void finish_hole(int strokes) {
  int h = cur_hole(); lastScore = strokes; newBest = !SV.best[h] || strokes < SV.best[h];
  int oldStars = total_stars();
  if (newBest) SV.best[h] = (u8)strokes;
  if (strokes == 1) SV.aces++;
  SV.holesPlayed++;
  if (!practice) SV.card[SV.hole] = (u8)strokes;
  int ns = total_stars();
  for (int b = 0; b < NBALL; b++) if (oldStars < BALL_STARS[b] && ns >= BALL_STARS[b]) { SV.ball = (u8)b; snd(MSND_UNLOCK); }
  scene = SC_DONE; doneT = 0; sel = 0; dirty = 1;
  int d = strokes - hole_par(h); snd(strokes == 1 ? MSND_ACE : d <= 0 ? MSND_GOOD : MSND_BAD);
}
static void finish_round(void) {
  int g = SV.garden, tot = 0; for (int i = 0; i < HPG; i++) tot += SV.card[i];
  roundNewBest = !SV.bestRound[g] || tot < SV.bestRound[g]; if (roundNewBest) SV.bestRound[g] = (u8)(tot > 255 ? 255 : tot);
  roundUnlock = 0; if (g + 1 < NGARDEN && SV.opened < g + 2) { SV.opened = (u8)(g + 2); roundUnlock = 1; }
  SV.rounds++; SV.mode = MODE_NONE; scene = SC_ROUND; doneT = 0; dirty = 1; snd(MSND_ROUND);
}

/* ================= drawing the play screen ================= */
static void panel(int x, int y, int w, int h) { rectf(x + 3, y + 3, w, h, INK); rectf(x, y, w, h, HUD); recto(x, y, w, h, WOOD2); recto(x + 1, y + 1, w - 2, h - 2, WOOD0); }
static void draw_ball(float x, float y, int r) {
  int ix = (int)(x + 0.5f), iy = (int)(y + 0.5f); const u8 *bc = BALL_COL[SV.ball % NBALL];
  if (r >= 3) { pset(ix + 2, iy + 3, NIGHT); hline(ix - 1, ix + 2, iy + 4, NIGHT); }
  circf(ix, iy, r, bc[1]); if (r >= 2) { pset(ix - 1, iy - 1, bc[0]); pset(ix, iy - 1, bc[0]); pset(ix - 1, iy, bc[0]); pset(ix + 1, iy + 2, bc[2]); pset(ix + 2, iy + 1, bc[2]); }
  if (SV.ball == 5 && r >= 3 && ((int)(T * 3) & 1)) pset(ix + 1, iy - 2, WHITE);
}
static void hud(void) {
  rectf(0, 0, MP_W, TOPY, HUD); hline(0, MP_W - 1, TOPY - 1, WOOD0);
  char b[24]; int h = cur_hole();
  b[0] = 0; scat(b, "HOLE "); sputi(b, SV.hole + 1, 0); if (practice) { b[0] = 0; scat(b, "PRACTICE"); } text(4, 3, b, YEL1, 1);
  b[0] = 0; scat(b, "PAR "); sputi(b, hole_par(h), 0); text(84, 3, b, LGREY, 1);
  b[0] = 0; scat(b, "SHOT "); sputi(b, SV.shots + (st == ST_AIM || st == ST_METER ? 1 : 0), 0); text(136, 3, b, WHITE, 1);
  /* power meter */
  int mx = 204, mw = 112; rectf(mx, 3, mw, 10, INK); recto(mx - 1, 2, mw + 2, 12, WOOD1);
  if (st == ST_METER) { int f = (int)(meter * (mw - 2)); for (int i = 0; i < f; i++) { int c = i < (mw - 2) * 0.55f ? GRN1 : i < (mw - 2) * 0.82f ? YEL1 : RED1; pset(mx + 1 + i, 4, c == GRN1 ? GRN2 : c == YEL1 ? YEL2 : PINK); for (int y = 5; y < 12; y++) pset(mx + 1 + i, y, c); } }
  else if (st == ST_AIM) { if (SV.fine) text(mx + 30, 4, "FINE AIM", ICE1, 1); else text(mx + 34, 4, "POWER", GREY, 1); }
  if (lastPow >= 0 && st != ST_ROLL) { int lx = mx + 1 + (int)(lastPow * (mw - 2)); for (int y = 3; y < 13; y += 2) pset(lx, y, WHITE); }
}
static int ray_to_wall(float x, float y, float dx, float dy, float maxd, float *hx, float *hy, float *rdx, float *rdy) {
  Ball b; memset(&b, 0, sizeof b);
  for (float d = 0; d < maxd; d += 1.5f) {
    b.x = x + dx * d; b.y = y + dy * d; b.vx = dx * 100; b.vy = dy * 100; float ox = b.x, oy = b.y;
    int ev = collide(&b);
    if ((b.x != ox || b.y != oy) || pt_solid(b.x, b.y)) { *hx = ox; *hy = oy; float s = hyp(b.vx, b.vy); if (s < 1) s = 1; *rdx = b.vx / s; *rdy = b.vy / s; (void)ev; return 1; }
    if (ground_at(b.x, b.y) == 'w') { *hx = b.x; *hy = b.y; *rdx = 0; *rdy = 0; return 2; }
  }
  *hx = x + dx * maxd; *hy = y + dy * maxd; *rdx = 0; *rdy = 0; return 0;
}
static void draw_guide(void) {
  float a = SV.aim * D2R, dx = cos_(a), dy = sin_(a);
  if (has_guide()) {
    float hx, hy, rx, ry; int k = ray_to_wall(SV.bx, SV.by, dx, dy, 260, &hx, &hy, &rx, &ry);
    float len = hyp(hx - SV.bx, hy - SV.by);
    for (float d = 8; d < len; d += 6) { int x = (int)(SV.bx + dx * d), y = (int)(SV.by + dy * d); pset(x, y, WHITE); pset(x + 1, y, GRN2); }
    if (k == 1) { for (float d = 6; d < 40; d += 6) { int x = (int)(hx + rx * d), y = (int)(hy + ry * d); pset(x, y, YEL2); } }
    return;
  }
  for (int i = 0; i < 9; i++) { float d = 8 + i * 6; int x = (int)(SV.bx + dx * d), y = (int)(SV.by + dy * d); pset(x, y, WHITE); if (i < 6) pset(x + 1, y, WHITE); }
  /* arrow head */
  float ex = SV.bx + dx * 62, ey = SV.by + dy * 62;
  line((int)ex, (int)ey, (int)(ex - dx * 5 - dy * 3), (int)(ey - dy * 5 + dx * 3), WHITE);
  line((int)ex, (int)ey, (int)(ex - dx * 5 + dy * 3), (int)(ey - dy * 5 - dx * 3), WHITE);
}
static void draw_hole_scene(int live) {
  draw_course_bg();
  if (nwarp) { draw_burrow(warpIn[0].x, warpIn[0].y, 0); draw_burrow(warpOut[0].x, warpOut[0].y, 1); }
  draw_cup();
  for (int i = 0; i < nbump; i++) draw_bumper(i);
  for (int i = 0; i < nmov; i++) { float x, y, vx, vy; mover_pos(&movers[i], ball.t, &x, &y, &vx, &vy); draw_pot(x, y); }
  int showBall = !(st == ST_SINK && sinkT > 0.45f) && st != ST_WATER;
  if (live && (st == ST_AIM)) draw_guide();
  draw_tuck((int)tuckX, (int)tuckY, tuckFlip, 1, ((int)(T * 10) % 37) == 0);
  if (showBall) { float bx = st == ST_ROLL || st == ST_SINK ? ball.x : SV.bx, by = st == ST_ROLL || st == ST_SINK ? ball.y : SV.by; draw_ball(bx, by, st == ST_SINK ? (sinkT < 0.15f ? 3 : sinkT < 0.3f ? 2 : 1) : 3); }
  draw_flag(st == ST_SINK ? T * 12 : 0);
  draw_fx();
  if (pop.on) { textc((int)pop.x, (int)pop.y, pop.s, pop.c, 1, 1); }
  hud();
}

/* ================= menus ================= */
static void menu_list(int x, int y, const char *const *items, int n, int sl) {
  for (int i = 0; i < n; i++) { int yy = y + i * 16; if (i == sl) { circf(x + 6, yy + 4, 3, YEL1); pset(x + 5, yy + 3, WHITE); text(x + 16, yy, items[i], WHITE, 1); } else text(x + 16, yy, items[i], LGREY, 1); }
}
static void title_bg(void) {
  /* a still garden: lawn, hedge rows and a cup */
  for (int y = 0; y < MP_H; y++) for (int x = 0; x < MP_W; x += 16) blit_tile(x, y - (y % 16), TILE[((x / 16 + y / 16) & 1) ? TL_GA : TL_GB]);
  for (int x = 0; x < MP_W; x += 16) { blit_tile(x, 0, TILE[TL_HEDGE]); blit_tile(x, 16, TILE[TL_HEDGE]); blit_tile(x, 224, TILE[TL_HEDGE]); }
  hline(0, MP_W - 1, 32, WOOD2); hline(0, MP_W - 1, 33, WOOD1); hline(0, MP_W - 1, 34, WOOD0);
  hline(0, MP_W - 1, 221, WOOD0); hline(0, MP_W - 1, 222, WOOD1); hline(0, MP_W - 1, 223, WOOD2);
}
static void scene_title(u32 pr) {
  title_bg();
  textc(160, 44, "MOSSPUTT", INK, 4, 0); textc(158, 42, "MOSSPUTT", YEL1, 4, 0);
  textc(160, 84, "A GARDEN PUTTING GAME", WHITE, 1, 1);
  draw_tuck(32, 120, 0, 3, ((int)(T * 10) % 37) == 0);
  circf(262, 176, 5, GRN2); circf(262, 176, 4, INK); for (int k = 1; k < 26; k++) pset(263, 176 - k, WHITE); rectf(264, 151, 10, 7, RED1);
  circf(226, 182, 3, WHITE); pset(225, 181, WHITE);
  const char *IT[5]; int n = 0, cont = SV.mode == MODE_ROUND;
  if (cont) IT[n++] = "CONTINUE ROUND";
  IT[n++] = "PLAY A ROUND"; IT[n++] = "PRACTICE"; IT[n++] = "BALLS"; IT[n++] = "HOW TO PLAY";
  sel = (sel + nav + n * 8) % n;
  panel(126, 104, 160, n * 16 + 12); menu_list(132, 110, IT, n, sel);
  char b[32]; b[0] = 0; sputi(b, total_stars(), 0); scat(b, "/54 STARS"); star7(8, 228, YEL1); text(18, 228, b, WHITE, 1);
  textr(312, 228, SV.mute ? "SOUND OFF" : "", GREY, 1);
  if (pr & (MP_PLAY | MP_CENTER)) {
    int k = sel - cont; snd(MSND_MENU);
    if (sel == 0 && cont) { practice = 0; resume_hole(); return; }
    if (k == 0) { practice = 0; scene = SC_GARDEN; pickG = SV.opened - 1; if (pickG < 0) pickG = 0; return; }
    if (k == 1) { practice = 1; scene = SC_GARDEN; pickG = 0; return; }
    if (k == 2) { scene = SC_BALLS; sel = SV.ball; return; }
    if (k == 3) { scene = SC_HELP; helpPage = 0; return; }
  }
  if (pr & MP_RIGHT) { SV.mute ^= 1; muted = SV.mute; dirty = 1; snd(MSND_MENU); }
}
static void garden_preview(int g) {
  /* a small picture of the garden's first hole */
  const HoleDef *H = &HOLES[g * HPG + (g == 2 ? 5 : g == 1 ? 3 : 1)];
  for (int r = 0; r < GH; r++) for (int c = 0; c < GW; c++) { char t = H->row[r][c]; int col = solid_tile(t) ? HEDGE : t == 'w' ? WAT1 : t == 's' ? SAND1 : t == 'i' ? ICE1 : t == 'H' ? INK : is_diag(t) ? HEDGEL : ((r + c) & 1) ? GRN1 : GRN0;
    if (t == '^' || t == 'v' || t == '<' || t == '>') col = SLD; if (t == 'o') col = RED1; if (t == 'M' || t == 'N' || t == 'm') col = ORA;
    rectf(100 + c * 6, 70 + r * 6, 6, 6, col); }
  recto(99, 69, 122, 86, WOOD2);
}
static void scene_garden(u32 pr) {
  title_bg();
  pickG += nav; if (pickG < 0) pickG = 0; if (pickG > NGARDEN - 1) pickG = NGARDEN - 1;
  int g = pickG, open = g < SV.opened;
  panel(30, 40, 260, 176);
  textc(160, 46, practice ? "PRACTICE: PICK A GARDEN" : "PICK A GARDEN", LGREY, 1, 0);
  char b[40]; textc(160, 58, GARDEN_NAME[g], YEL1, 1, 1);
  if (g > 0) text(40, 108, "<", WHITE, 2); if (g < NGARDEN - 1) text(270, 108, ">", WHITE, 2);
  garden_preview(g);
  if (open) {
    b[0] = 0; scat(b, "6 HOLES   PAR "); sputi(b, garden_par(g), 0); textc(160, 162, b, WHITE, 1, 0);
    b[0] = 0; scat(b, "BEST ROUND "); if (SV.bestRound[g]) sputi(b, SV.bestRound[g], 0); else scat(b, "-"); textc(160, 176, b, LGREY, 1, 0);
    b[0] = 0; sputi(b, garden_stars(g), 0); scat(b, "/18"); star7(136, 190, YEL1); text(146, 190, b, YEL1, 1);
    textc(160, 204, "PRESS TO PLAY", (int)(T * 2) & 1 ? WHITE : GREY, 1, 0);
  } else {
    b[0] = 0; scat(b, "FINISH A ROUND AT "); textc(160, 166, b, PINK, 1, 0); textc(160, 180, GARDEN_NAME[g - 1], PINK, 1, 0); textc(160, 194, "TO OPEN THE GATE", PINK, 1, 0);
  }
  if (pr & MP_LEFT) { scene = SC_TITLE; sel = 0; snd(MSND_MENU); return; }
  if (pr & (MP_PLAY | MP_CENTER)) {
    if (!open) { snd(MSND_DENY); return; }
    snd(MSND_MENU);
    if (practice) { scene = SC_PICK; sel = 0; return; }
    SV.mode = MODE_ROUND; SV.garden = (u8)g; SV.hole = 0; memset(SV.card, 0, sizeof SV.card); start_hole(g * HPG);
  }
}
static void scene_pick(u32 pr) {
  title_bg(); panel(40, 40, 240, 176);
  textc(160, 48, GARDEN_NAME[pickG], YEL1, 1, 1);
  sel = (sel + nav + 60) % HPG;
  for (int i = 0; i < HPG; i++) { int h = pickG * HPG + i, y = 68 + i * 22; char b[40];
    if (i == sel) rectf(48, y - 3, 224, 18, NIGHT);
    b[0] = 0; sputi(b, i + 1, 0); scat(b, " "); scat(b, HOLES[h].name); text(56, y + 2, b, i == sel ? WHITE : LGREY, 1);
    int s = stars_for(h, SV.best[h]); for (int k = 0; k < 3; k++) star7(236 + k * 10, y + 2, k < s ? YEL1 : STONE0); }
  textc(160, 204, "<< BACK", GREY, 1, 0);
  if (pr & MP_LEFT) { scene = SC_GARDEN; snd(MSND_MENU); return; }
  if (pr & (MP_PLAY | MP_CENTER)) { snd(MSND_MENU); SV.mode = MODE_PRACTICE; SV.garden = (u8)pickG; SV.hole = (u8)sel; start_hole(pickG * HPG + sel); }
}
static void draw_card(void) {
  int h = cur_hole(); char b[40];
  panel(54, 62, 212, 112);
  b[0] = 0; scat(b, "HOLE "); sputi(b, SV.hole + 1, 0); if (!practice) scat(b, " OF 6"); textc(160, 74, b, LGREY, 1, 0);
  textc(160, 88, HOLES[h].name, YEL1, 1, 1);
  b[0] = 0; scat(b, "PAR "); sputi(b, hole_par(h), 0); textc(160, 104, b, WHITE, 2, 1);
  b[0] = 0; scat(b, "BEST "); if (SV.best[h]) sputi(b, SV.best[h], 0); else scat(b, "-"); textc(160, 128, b, LGREY, 1, 0);
  const char *tip = 0;
  if (h == 0 && !(SV.tips & 1)) tip = "SPIN TO AIM. PRESS ONCE FOR POWER, AGAIN TO PUTT.";
  else if (h == 1 && !(SV.tips & 2)) tip = "BOUNCE OFF THE CORNER";
  else if (h == 6 && !(SV.tips & 4)) tip = "THE POND COSTS A STROKE";
  else if (h == 12 && !(SV.tips & 8)) tip = "ICE BARELY SLOWS THE BALL";
  if (tip) textwc(160, 142, tip, GRN2, 26, 0);
  textc(160, 160, "PRESS TO START", (int)(T * 2) & 1 ? WHITE : GREY, 1, 0);
}
static void scene_card(u32 pr, float dt) {
  cardT += dt; ball.t += dt; SV.ht = ball.t;
  draw_hole_scene(0); draw_card();
  if (pr & (MP_PLAY | MP_CENTER)) { int h = cur_hole(); if (h == 0) SV.tips |= 1; if (h == 1) SV.tips |= 2; if (h == 6) SV.tips |= 4; if (h == 12) SV.tips |= 8; scene = SC_PLAY; st = ST_AIM; snd(MSND_MENU); }
  if (pr & MP_LEFT) { scene = SC_PAUSE; sel = 0; snd(MSND_MENU); }
}
static void after_rest(void) {
  SV.bx = ball.x; SV.by = ball.y; place_tuck();
  if (SV.shots >= max_shots()) { popup(SV.bx, SV.by - 14, "PICKED UP", LGREY); finish_hole(max_shots() + 1); return; }
  st = ST_AIM; dirty = 1;
}
static void scene_play(u32 pr, int wh, float dt) {
  if (st == ST_AIM || st == ST_METER || st == ST_WATER || st == ST_SINK) { /* the hole clock runs for the pots */
    float acc = dt; while (acc > 0) { float s = acc > STEP ? STEP : acc; ball.t += s; acc -= s; } }
  SV.ht = ball.t; stT += dt; fineHint -= dt;
  for (int i = 0; i < nbump; i++) if (bumpFlash[i] > 0) bumpFlash[i] -= dt;
  if (pop.on) { pop.t += dt; pop.y -= 12 * dt; if (pop.t > 1.4f) pop.on = 0; }
  if ((pr & MP_LEFT) && st != ST_METER && st != ST_SINK) { scene = SC_PAUSE; sel = 0; snd(MSND_MENU); draw_hole_scene(0); return; }
  switch (st) {
    case ST_AIM:
      if (wh) { float per = SV.fine ? 0.25f : (wh > 2 || wh < -2) ? 2.5f : 1.0f; SV.aim += wh * per; while (SV.aim >= 360) SV.aim -= 360; while (SV.aim < 0) SV.aim += 360; place_tuck(); if (!SV.fine) snd(MSND_TICK); }
      if (pr & MP_RIGHT) { SV.fine ^= 1; snd(MSND_MENU); dirty = 1; }
      if (pr & (MP_PLAY | MP_CENTER)) { st = ST_METER; meter = 0; meterT = 0; snd(MSND_MENU); }
      break;
    case ST_METER: {
      float per = has_steady() ? 2.1f : 1.6f; meterT += dt; float ph = meterT / per; ph -= floor_(ph); meter = ph < 0.5f ? ph * 2 : 2 - ph * 2;
      if (pr & MP_LEFT) { st = ST_AIM; snd(MSND_MENU); break; }
      if (pr & (MP_PLAY | MP_CENTER)) strike(meter);
      break; }
    case ST_ROLL: {
      float acc = dt; while (acc > 1e-6f && ball.rolling) { float s = acc > STEP ? STEP : acc; acc -= s;
        int ev = ball_step(&ball);
        if (ev & EV_WALL) snd(MSND_WALL);
        if (ev & EV_POT) snd(MSND_WALL);
        if (ev & EV_BUMP) { snd(MSND_BUMP); if (bump_hit >= 0) bumpFlash[bump_hit] = 0.15f; }
        if (ev & EV_SAND) { snd(MSND_SAND); burst(FX_PUFF, ball.x, ball.y, 6, 30, SAND0); }
        if (ev & EV_WARP) { snd(MSND_WARP); burst(FX_PUFF, warpOut[0].x, warpOut[0].y, 6, 30, WOOD2); }
        if (ev & EV_CUP) { st = ST_SINK; sinkT = 0; snd(MSND_CUP); burst(FX_SPARK, cup.x, cup.y, 10, 60, YEL2); break; }
        if (ev & EV_WATER) { st = ST_WATER; stT = 0; snd(MSND_SPLASH); fx_new(FX_RING, ball.x, ball.y, 0, 0, 0.7f, WAT2); burst(FX_SPARK, ball.x, ball.y, 8, 40, WAT2); popup(ball.x, ball.y - 12, "SPLASH! +1", WAT2); break; }
        if (ev & EV_STOP) { after_rest(); break; }
      }
      if (st == ST_ROLL && ball.rolling && stT > 25) { ball.rolling = 0; after_rest(); }
      break; }
    case ST_WATER:
      if (stT > 1.0f) { SV.shots++; SV.strokesAll++; ball.x = shotX; ball.y = shotY; ball.rolling = 0; if (SV.shots >= max_shots()) { SV.bx = shotX; SV.by = shotY; finish_hole(max_shots() + 1); break; } SV.bx = shotX; SV.by = shotY; place_tuck(); st = ST_AIM; dirty = 1; }
      break;
    case ST_SINK:
      sinkT += dt; if (sinkT > 1.0f) finish_hole(SV.shots);
      break;
  }
  update_fx(dt);
  if (scene == SC_PLAY) draw_hole_scene(1);
}
static void scene_pause(u32 pr) {
  static const char *IT[5] = { "RESUME", "RESTART HOLE", "SOUND", "HOW TO PLAY", "QUIT TO TITLE" };
  draw_hole_scene(0); panel(90, 52, 140, 112); textc(160, 60, "PAUSED", YEL1, 2, 1);
  sel = (sel + nav + 50) % 5; menu_list(98, 84, IT, 5, sel); text(170, 84 + 32, SV.mute ? "OFF" : "ON", SV.mute ? GREY : GRN2, 1);
  if (pr & MP_LEFT) { scene = SC_PLAY; snd(MSND_MENU); return; }
  if (pr & (MP_PLAY | MP_CENTER)) {
    snd(MSND_MENU);
    switch (sel) {
      case 0: scene = SC_PLAY; break;
      case 1: start_hole(cur_hole()); break;
      case 2: SV.mute ^= 1; muted = SV.mute; dirty = 1; break;
      case 3: scene = SC_HELP; helpPage = 0; break;
      case 4: if (practice) SV.mode = MODE_NONE; scene = SC_TITLE; sel = 0; dirty = 1; break;
    }
  }
}
static void scene_done(u32 pr, float dt) {
  doneT += dt; if (pop.on) { pop.t += dt; if (pop.t > 1.4f) pop.on = 0; } update_fx(dt);
  st = ST_SINK; sinkT = 2; draw_hole_scene(0);
  int h = cur_hole(), s = stars_for(h, lastScore); char b[40];
  panel(70, 60, 180, 120);
  textc(160, 70, score_name(lastScore, hole_par(h)), lastScore <= hole_par(h) ? YEL1 : LGREY, 1, 1);
  b[0] = 0; sputi(b, lastScore, 0); scat(b, lastScore == 1 ? " STROKE" : " STROKES"); textc(160, 88, b, WHITE, 2, 1);
  for (int k = 0; k < 3; k++) star14(128 + k * 22, 114, k < s && doneT > 0.25f * (k + 1) ? YEL1 : STONE0, k < s ? WOOD0 : -1);
  if (newBest) textc(160, 134, "NEW BEST!", GRN2, 1, 0);
  if (!practice) { int tot = 0, par = 0; for (int i = 0; i <= SV.hole; i++) { tot += SV.card[i]; par += hole_par(SV.garden * HPG + i); }
    b[0] = 0; scat(b, "ROUND "); sputi(b, tot, 0); scat(b, " ("); int d = tot - par; if (d > 0) scat(b, "+"); if (d) sputi(b, d, 0); else scat(b, "E"); scat(b, ")"); textc(160, 148, b, LGREY, 1, 0); }
  textc(160, 164, "PRESS TO GO ON", (int)(T * 2) & 1 ? WHITE : GREY, 1, 0);
  if (doneT > 0.4f && (pr & (MP_PLAY | MP_CENTER))) {
    snd(MSND_MENU);
    if (practice) { SV.mode = MODE_NONE; scene = SC_PICK; sel = SV.hole; dirty = 1; return; }
    if (SV.hole + 1 >= HPG) { finish_round(); return; }
    SV.hole++; start_hole(cur_hole());
  }
}
static void scene_round(u32 pr, float dt) {
  doneT += dt; title_bg(); panel(30, 34, 260, 186);
  int g = SV.garden; char b[40]; textc(160, 42, GARDEN_NAME[g], YEL1, 1, 1);
  int tot = 0, par = 0;
  for (int i = 0; i < HPG; i++) { int h = g * HPG + i, y = 60 + i * 16; tot += SV.card[i]; par += hole_par(h);
    b[0] = 0; sputi(b, i + 1, 0); scat(b, " "); scat(b, HOLES[h].name); text(44, y, b, LGREY, 1);
    b[0] = 0; sputi(b, SV.card[i], 0); textr(250, y, b, SV.card[i] < hole_par(h) ? YEL1 : SV.card[i] == hole_par(h) ? WHITE : PINK, 1);
    b[0] = 0; scat(b, "/"); sputi(b, hole_par(h), 0); text(254, y, b, GREY, 1); }
  hline(44, 276, 157, WOOD1);
  b[0] = 0; scat(b, "TOTAL "); sputi(b, tot, 0); scat(b, " ("); int d = tot - par; if (d > 0) scat(b, "+"); if (d) sputi(b, d, 0); else scat(b, "E"); scat(b, ")"); textc(160, 164, b, WHITE, 1, 1);
  if (roundNewBest) textc(160, 180, "NEW BEST ROUND!", GRN2, 1, 0);
  if (roundUnlock && g + 1 < NGARDEN) { b[0] = 0; scat(b, GARDEN_NAME[g + 1]); scat(b, " IS OPEN!"); textc(160, 194, b, (int)(T * 3) & 1 ? YEL2 : YEL1, 1, 0); }
  textc(160, 208, "PRESS TO GO ON", (int)(T * 2) & 1 ? WHITE : GREY, 1, 0);
  if (doneT > 0.5f && (pr & (MP_PLAY | MP_CENTER))) { snd(MSND_MENU); scene = SC_GARDEN; practice = 0; pickG = roundUnlock ? g + 1 : g; if (pickG >= SV.opened) pickG = SV.opened - 1; }
}
static void scene_balls(u32 pr) {
  title_bg(); panel(40, 40, 240, 170); textc(160, 48, "BALLS", YEL1, 1, 1);
  int ts = total_stars(); char b[40];
  sel = (sel + nav + 60) % NBALL;
  for (int i = 0; i < NBALL; i++) { int y = 66 + i * 18, open = ts >= BALL_STARS[i];
    if (i == sel) rectf(48, y - 3, 224, 16, NIGHT);
    if (open) { int keep = SV.ball; SV.ball = (u8)i; draw_ball(62, y + 4, 3); SV.ball = (u8)keep; } else circf(62, y + 4, 3, GREY);
    text(74, y, open ? BALL_NAME[i] : "LOCKED", open ? (i == SV.ball ? YEL1 : WHITE) : GREY, 1);
    if (!open) { b[0] = 0; sputi(b, BALL_STARS[i], 0); star7(238, y, YEL1); textr(234, y, b, LGREY, 1); } else if (i == SV.ball) textr(270, y, "ON", GRN2, 1); }
  b[0] = 0; scat(b, "LONG AIM LINE AT "); sputi(b, STARS_GUIDE, 0); text(50, 176, b, ts >= STARS_GUIDE ? GRN2 : GREY, 1);
  b[0] = 0; scat(b, "SLOWER METER AT "); sputi(b, STARS_STEADY, 0); text(50, 190, b, ts >= STARS_STEADY ? GRN2 : GREY, 1);
  if (pr & MP_LEFT) { scene = SC_TITLE; sel = 0; snd(MSND_MENU); return; }
  if (pr & (MP_PLAY | MP_CENTER)) { if (ts >= BALL_STARS[sel]) { SV.ball = (u8)sel; dirty = 1; snd(MSND_MENU); } else snd(MSND_DENY); }
}
static int helpFrom = SC_TITLE;
static void scene_help(u32 pr) {
  title_bg(); panel(24, 40, 272, 176);
  static const char *P[3][7] = {
    { "HOW TO PLAY  1/3", "SPIN THE WHEEL TO AIM.", "PRESS PLAY OR CENTRE: THE", "POWER BAR STARTS MOVING.", "PRESS AGAIN TO PUTT.", ">> SWITCHES FINE AIM.", "<< CANCELS THE POWER BAR." },
    { "THE GARDENS  2/3", "BUMPERS KICK THE BALL BACK.", "SAND SLOWS IT DOWN.", "THE POND COSTS A STROKE.", "ARROWS ARE SLOPES.", "ICE HARDLY SLOWS AT ALL.", "BURROWS POP OUT ELSEWHERE." },
    { "STARS  3/3", "UNDER PAR: 3 STARS.", "PAR: 2 STARS.", "UP TO 2 OVER: 1 STAR.", "STARS UNLOCK BALLS, A", "LONGER AIM LINE AND A", "SLOWER POWER BAR." } };
  for (int i = 0; i < 7; i++) { if (i == 0) textc(160, 50, P[helpPage][0], YEL1, 1, 1); else text(40, 62 + i * 18, P[helpPage][i], WHITE, 1); }
  textc(160, 200, "SPIN: PAGE   << BACK", GREY, 1, 0);
  if (nav > 0 && helpPage < 2) helpPage++; else if (nav < 0 && helpPage > 0) helpPage--;
  if (pr & (MP_PLAY | MP_CENTER)) { if (helpPage < 2) helpPage++; else { scene = helpFrom; snd(MSND_MENU); } }
  if (pr & MP_LEFT) { scene = helpFrom; snd(MSND_MENU); }
}

/* ================= API ================= */
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.opened = 1; }
void mp_init(uint32_t seed) {
  rs = seed | 1u; fresh_save(); build_tiles(); make565(); load_hole(0); scene = SC_TITLE; sel = 0; clear_fx();
}
void mp_wheel(int ticks) { wheelAcc += ticks; }
void mp_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; wh = 0; }
  int was = scene;
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_GARDEN: scene_garden(pr); break;
    case SC_PICK: scene_pick(pr); break;
    case SC_CARD: scene_card(pr, dt); break;
    case SC_PLAY: scene_play(pr, wh, dt); break;
    case SC_PAUSE: scene_pause(pr); break;
    case SC_DONE: scene_done(pr, dt); break;
    case SC_ROUND: scene_round(pr, dt); break;
    case SC_HELP: scene_help(pr); break;
    case SC_BALLS: scene_balls(pr); break;
  }
  if (scene == SC_HELP && was != SC_HELP) helpFrom = was;
  if (scene != was && scene == SC_PLAY) dirty = 1;
}
int mp_music(void) {
  switch (scene) {
    case SC_TITLE: case SC_GARDEN: case SC_PICK: case SC_HELP: case SC_BALLS: case SC_ROUND: return 1;
  }
  return 2 + SV.garden % 3;
}
uint8_t *mp_save_data(void) { if (scene == SC_PLAY || scene == SC_CARD || scene == SC_PAUSE) SV.ht = ball.t; return (uint8_t *)&SV; }
uint32_t mp_save_size(void) { return sizeof SV; }
int mp_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int mp_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.opened < 1 || SV.opened > NGARDEN) SV.opened = 1; if (SV.ball >= NBALL) SV.ball = 0; if (BALL_STARS[SV.ball] > total_stars()) SV.ball = 0;
  for (int h = 0; h < NHOLE; h++) if (SV.best[h] > 9) SV.best[h] = 9;
  if (SV.mode > MODE_PRACTICE || SV.garden >= NGARDEN || SV.hole >= HPG || SV.shots > 8) SV.mode = MODE_NONE;
  if (SV.mode == MODE_PRACTICE) SV.mode = MODE_NONE;
  if (!(SV.aim >= 0 && SV.aim < 360)) SV.aim = 0; if (!(SV.ht >= 0 && SV.ht < 1e6f)) SV.ht = 0;
  if (!(SV.bx >= 0 && SV.bx < MP_W && SV.by >= TOPY && SV.by < MP_H)) SV.mode = MODE_NONE;
  for (int i = 0; i < HPG; i++) if (SV.card[i] > 9) SV.card[i] = 9;
  muted = SV.mute; SV.fine = SV.fine ? 1 : 0;
  scene = SC_TITLE; sel = 0; clear_fx(); return 1;
}

/* ================= desktop test hooks ================= */
#ifdef MP_TEST
int mpt_scene(void) { return scene; }
int mpt_state(void) { return st; }
int mpt_shots(void) { return SV.shots; }
int mpt_last(void) { return lastScore; }
int mpt_par(int h) { return hole_par(h); }
int mpt_stars(void) { return total_stars(); }
int mpt_nseg(void) { int m = 0; for (int r = 0; r < GH; r++) for (int c = 0; c < GW; c++) if (tileSegN[r][c] > m) m = tileSegN[r][c]; return nseg * 100 + m; }
float mpt_bx(void) { return SV.bx; } float mpt_by(void) { return SV.by; }
void mpt_hole(int h) { practice = 1; SV.mode = MODE_PRACTICE; SV.garden = (u8)(h / HPG); SV.hole = (u8)(h % HPG); start_hole(h); scene = SC_PLAY; st = ST_AIM; }
void mpt_round(int g) { practice = 0; SV.mode = MODE_ROUND; SV.garden = (u8)g; SV.hole = 0; memset(SV.card, 0, sizeof SV.card); start_hole(g * HPG); }
void mpt_scene_set(int s) { scene = s; sel = 0; }
void mpt_best(int h, int s) { SV.best[h] = (u8)s; }
void mpt_open(int n) { SV.opened = (u8)n; }
static i16 dist4[56][80];
static void build_dist(void) {
  static u16 qx[80 * 56 * 4], qy[80 * 56 * 4];
  for (int y = 0; y < 56; y++) for (int x = 0; x < 80; x++) dist4[y][x] = 32000;
  int cx = (int)(cup.x / 4), cy = (int)((cup.y - TOPY) / 4), h = 0, t = 0; dist4[cy][cx] = 0; qx[t] = (u16)cx; qy[t] = (u16)cy; t++;
  while (h != t) { int x = qx[h], y = qy[h]; h = (h + 1) % (80 * 56 * 4);
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { if (!dx && !dy) continue; int nx = x + dx, ny = y + dy; if (nx < 0 || ny < 0 || nx >= 80 || ny >= 56) continue;
      float px = nx * 4 + 2.f, py = TOPY + ny * 4 + 2.f; if (pt_solid(px, py) || ground_at(px, py) == 'w') continue;
      int nd = dist4[y][x] + (dx && dy ? 14 : 10); if (ground_at(px, py) == 's') nd += 8; if (nd < dist4[ny][nx]) { dist4[ny][nx] = (i16)nd; qx[t] = (u16)nx; qy[t] = (u16)ny; t = (t + 1) % (80 * 56 * 4); } } }
}
static int distHole = -1;
static float sim_shot(float aim, float pw, float *rx, float *ry) {
  Ball b = ball; float a = aim * D2R, v = 14 + pw * (VMAX - 14);
  b.x = SV.bx; b.y = SV.by; b.vx = cos_(a) * v; b.vy = sin_(a) * v; b.rolling = 1; b.stuck = 0; b.inSand = ground_at(b.x, b.y) == 's';
  for (int i = 0; i < 240 * 25; i++) { int ev = ball_step(&b);
    if (ev & EV_CUP) return -10000 + i * 0.01f;
    if (ev & EV_WATER) { *rx = SV.bx; *ry = SV.by; return 3000; }
    if (!b.rolling) break; }
  *rx = b.x; *ry = b.y;
  int gx = (int)(b.x / 4), gy = (int)((b.y - TOPY) / 4); if (gx < 0 || gy < 0 || gx >= 80 || gy >= 56) return 9999;
  float d = dist4[gy][gx]; if (d >= 32000) d = 9000; return d;
}
static float gauss(void) { float s = 0; for (int i = 0; i < 6; i++) s += rnd(); return (s - 3) * 1.41f; }
/* picks the best putt it can find, then adds human-like error */
void mpt_bot(float nDeg, float nPow) {
  if (st != ST_AIM) return;
  if (distHole != cur_hole()) { build_dist(); distHole = cur_hole(); }
  float best = 1e9f, ba = 0, bp = 0.5f, rx, ry;
  for (int ai = 0; ai < 180; ai++) for (int pi = 0; pi < 25; pi++) { float a = ai * 2.f, p = 0.02f + pi * 0.04f, s = sim_shot(a, p, &rx, &ry); if (s < best) { best = s; ba = a; bp = p; } }
  /* keep the 12 best coarse putts, then pick the one that holds up best to small slips */
  float ka[12], kp[12], ks[12]; int kn = 0;
  for (int ai = 0; ai < 180; ai++) for (int pi = 0; pi < 25; pi++) { float a = ai * 2.f, p = 0.02f + pi * 0.04f, s = sim_shot(a, p, &rx, &ry);
    int w = -1; if (kn < 12) w = kn++; else { float m = -1e9f; for (int k = 0; k < 12; k++) if (ks[k] > m) { m = ks[k]; w = k; } if (s >= m) w = -1; }
    if (w >= 0) { ka[w] = a; kp[w] = p; ks[w] = s; } }
  float bestR = 1e9f;
  for (int k = 0; k < kn; k++) for (int ai = -3; ai <= 3; ai++) for (int pi = -3; pi <= 3; pi++) {
    float a = ka[k] + ai * 0.5f, p = clampf(kp[k] + pi * 0.012f, 0, 1), s = sim_shot(a, p, &rx, &ry); if (s > 2000) continue;
    float r = s; for (int q = 0; q < 4; q++) { float e = sim_shot(a + (q & 1 ? 1.2f : -1.2f), clampf(p + (q & 2 ? 0.03f : -0.03f), 0, 1), &rx, &ry); r += e < 0 ? -2000 : e; }
    if (r < bestR) { bestR = r; ba = a; bp = p; } }
  /* prefer a robust putt: if the best one sinks, check its neighbours sink too */
  SV.aim = ba + gauss() * nDeg; while (SV.aim < 0) SV.aim += 360; while (SV.aim >= 360) SV.aim -= 360;
  strike(clampf(bp + gauss() * nPow, 0, 1));
}
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  grid__p = (void *)(memory + at); at += (sizeof *grid__p + 15) & ~15u;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  fx__p = (void *)(memory + at); at += (sizeof *fx__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  segs__p = (void *)(memory + at); at += (sizeof *segs__p + 15) & ~15u;
  TILE__p = (void *)(memory + at); at += (sizeof *TILE__p + 15) & ~15u;
  tileSegs__p = (void *)(memory + at); at += (sizeof *tileSegs__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  *(void **)&scr = (void *)fb;
  return at;
}
