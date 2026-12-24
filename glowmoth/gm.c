/* Glowmoth engine. See gm.h. Plain C99, single file, no libc, no heap.
 * Wick the glowmoth flies home across Hush Marsh at night, through the gaps between giant reeds.
 * Drawn so the ESP32 only has to send what moves: the sky never scrolls, the inside of a reed looks the
 * same at every x (so only its edges change as it slides), and reed joints sit at fixed screen rows
 * (so a swaying reed only changes near its tip). */
#include "gm.h"
#ifdef GM_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
#if defined(GM_FREESTANDING)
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
  0x07080f, 0x0b0f2c, 0x131a46, 0x1e2a62, 0x2e4282, 0x55689e, 0xf6f0cc, 0xc4bd96,
  0xfff8e0, 0x0c1824, 0x132636, 0x081320, 0x0f2a44, 0x2c5f80, 0x123038, 0x1f5058,
  0x357c78, 0x7cc6a6, 0xc8740e, 0xffc23a, 0xfff1a0, 0xf6f4ea, 0xe0384a, 0xff9ac0,
  0x562a86, 0xa45ce0, 0x3ad0c0, 0x4f8cff, 0x7a8090, 0xc3c9d3, 0x272c3a, 0x7a4a2a };
enum { INK, SKY0, SKY1, SKY2, SKY3, HAZE, MOON, MOONS, STAR, HILL0, HILL1, WAT0, WAT1, WAT2, RD0, RD1,
  RD2, RD3, GL0, GL1, GL2, WHITE, RED, PINK, PUR0, PUR1, TEAL, BLUE, GREY, LGREY, DGREY, BROWN, CLEAR = 255 };
static u16 PAL565[32];
static u8 (*fb__p)[GM_W * GM_H];
#define fb (*fb__p)

typedef struct { u8 *px; int w, h; } Surf;
static Surf scr = { 0, GM_W, GM_H };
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
    if (x > -CW * sc && x < GM_W) { const u8 *g = MED[glyph(*s)];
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
  for (int j = 0; j < 16; j++) { int yy = y + j; if ((unsigned)yy >= GM_H) continue; const u8 *row = s + j * 16; u8 *d = fb + yy * GM_W;
    for (int i = 0; i < 16; i++) { u8 v = row[i]; int xx = x + i; if (v != CLEAR && (unsigned)xx < GM_W) d[xx] = v; } }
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
#define MX 72          /* where Wick flies */
#define WATY 210       /* water line */
#define CEIL 10        /* Wick cannot climb above this */
#define RW 26          /* reed width */
#define SPAN 172       /* distance between reeds */
#define NREED 4
#define STEP (1.f / 120)
#define GRAV 560.f
#define FLAP 172.f
#define MAXFALL 290.f
#define HITR 5.f

#define NSTAGE 4
static const char *STAGE_NAME[NSTAGE] = { "Dusk Shallows", "Deep Night", "Mistway", "Starfall" };
static const u16 STAGE_AT[NSTAGE] = { 0, 10, 25, 50 };
#define NLOOK 6
static const char *LOOK_NAME[NLOOK] = { "Ember", "Rosehip", "Frost", "Nightshade", "Lagoon", "Moonlit" };
static const u16 LOOK_AT[NLOOK] = { 0, 20, 50, 100, 180, 300 };
/* wing dark, wing mid, spot, body */
static const u8 LOOKC[NLOOK][4] = { { GL0, GL1, GL2, BROWN }, { RED, PINK, WHITE, BROWN }, { GREY, LGREY, TEAL, DGREY },
  { PUR0, PUR1, PINK, DGREY }, { BLUE, TEAL, WHITE, DGREY }, { MOONS, MOON, GL1, GREY } };

/* ================= save ================= */
#define MAGIC 0x48544d47u  /* "GMTH" */
#define VER 1
typedef struct {
  u32 magic; u16 ver; u8 mute, look;
  u16 best, runs;
  u32 glow, reedsAll, playT;
  u8 bestStage, seenHelp, lowfx, pad;
} Save;
static Save SV;
static int dirty = 0;
static u8 sq[16]; static int sqh = 0, sqt = 0;
static void snd(int id) { if (SV.mute) return; int nt = (sqt + 1) & 15; if (nt == sqh) return; sq[sqt] = (u8)id; sqt = nt; }
static int look_open(int k) { return SV.glow >= LOOK_AT[k]; }

/* ================= state ================= */
enum { SC_TITLE, SC_HELP, SC_READY, SC_PLAY, SC_DEAD, SC_OVER, SC_PAUSE };
typedef struct { float x, gy, gap, amp, ph, cy, my; u8 passed, mote; } Reed;
static Reed RD[NREED];
static int scene = SC_TITLE, sel = 0, helpPage = 0, pick = 0, stage = 0, bgStage = -1;
static int score = 0, runGlow = 0, spawned = 0, newBest = 0, unlockNew = -1, hitWater = 0;
static float T = 0, simAcc = 0, wy = 110, vy = 0, flapT = 0, deadT = 0, bannerT = 0, overT = 0, splashT = -1, sparkT = -1, sparkX, sparkY, msgT = 0;
static float lastGy = 110, runT = 0;
static const char *msg = "";
static u32 grs = 1;
static float grnd(void) { grs ^= grs << 13; grs ^= grs >> 17; grs ^= grs << 5; return (grs >> 8) * (1.f / 16777216.f); }
static float speed(void) { return minf(114.f, 74.f + score * 0.75f); }

/* ================= reeds ================= */
static void spawn(Reed *r, float x) {
  int k = spawned++;
  r->x = x; r->gap = maxf(62.f, 88.f - k * 0.5f);
  r->amp = k < 25 ? 0 : minf(k < 50 ? 20.f : 28.f, (k - 24) * 1.5f);
  r->ph = grnd() * TAU;
  float lo = CEIL + 18 + r->gap * 0.5f + r->amp, hi = WATY - 14 - r->gap * 0.5f - r->amp;
  float gy = lo + grnd() * (hi - lo), reach = 70.f + r->gap * 0.3f;
  if (gy > lastGy + reach) gy = lastGy + reach; if (gy < lastGy - reach) gy = lastGy - reach;
  r->gy = clampf(gy, lo, hi); lastGy = r->gy;
  r->passed = 0; r->mote = (u8)(k >= 1 && grnd() < 0.42f);
  r->my = (grnd() - 0.5f) * r->gap * 0.45f;
  r->cy = r->gy + r->amp * sin_(r->ph + runT * 1.3f);
}
static float circ_rect(float cx, float cy, float x0, float y0, float x1, float y1) {
  float qx = clampf(cx, x0, x1), qy = clampf(cy, y0, y1), dx = cx - qx, dy = cy - qy; return dx * dx + dy * dy;
}
static int hit_reed(const Reed *r, float cx, float cy) {
  float top = r->cy - r->gap * 0.5f, bot = r->cy + r->gap * 0.5f, rr = HITR * HITR;
  if (circ_rect(cx, cy, r->x + 1, -100, r->x + RW - 2, top - 8) < rr) return 1;
  if (circ_rect(cx, cy, r->x + 6, top - 8, r->x + RW - 7, top) < rr) return 1;
  if (circ_rect(cx, cy, r->x + 6, bot, r->x + RW - 7, bot + 8) < rr) return 1;
  if (circ_rect(cx, cy, r->x + 1, bot + 8, r->x + RW - 2, 400) < rr) return 1;
  return 0;
}
static void new_run(void) {
  score = 0; runGlow = 0; stage = 0; spawned = 0; lastGy = 110; runT = 0; simAcc = 0;
  wy = 110; vy = 0; flapT = 0; deadT = 0; bannerT = 0; splashT = -1; sparkT = -1; newBest = 0; unlockNew = -1; hitWater = 0;
  for (int i = 0; i < NREED; i++) spawn(&RD[i], 360.f + i * SPAN);
}

/* ================= autopilot (tests only) ================= */
static int autoOn = 0; static float autoNoise = 0, autoBias = 0;
static int auto_flap(void) {
  Reed *n = 0; for (int i = 0; i < NREED; i++) { Reed *r = &RD[i]; if (r->x + RW + 6 > MX && (!n || r->x < n->x)) n = r; }
  float target = n ? n->cy + n->gap * 0.18f : 120; if (n && n->x - MX > 90) target = (target + wy) * 0.5f + 6;
  if (grnd() < 0.02f) autoBias = (grnd() * 2 - 1) * autoNoise;
  return wy > target + autoBias && vy > -40;
}

/* ================= simulation ================= */
static void die(int water) {
  scene = SC_DEAD; deadT = 0; hitWater = water;
  if (water) { splashT = 0; snd(GSND_SPLASH); vy = 0; } else { sparkT = 0; sparkX = MX + 6; sparkY = wy; snd(GSND_HIT); if (vy < 40) vy = 40; }
}
static void step(int flap) {
  runT += STEP;
  if (flap) { vy = -FLAP; flapT = 0.2f; snd(GSND_FLAP); }
  vy += GRAV * STEP; if (vy > MAXFALL) vy = MAXFALL; wy += vy * STEP;
  if (wy < CEIL + 6) { wy = CEIL + 6; if (vy < 0) vy = 0; }
  float sp = speed(), maxx = -1000;
  for (int i = 0; i < NREED; i++) if (RD[i].x > maxx) maxx = RD[i].x;
  for (int i = 0; i < NREED; i++) {
    Reed *r = &RD[i]; r->x -= sp * STEP;
    if (r->x < -RW - 8) { spawn(r, maxx + SPAN); maxx = r->x; }
    r->cy = r->gy + r->amp * sin_(r->ph + runT * 1.3f);
    if (!r->passed && r->x + RW < MX - 4) {
      r->passed = 1; score++; snd(GSND_POINT);
      if (stage + 1 < NSTAGE && score >= STAGE_AT[stage + 1]) { stage++; bannerT = 2.4f; snd(GSND_STAGE); }
    }
    if (r->mote) { float mx = r->x + RW * 0.5f, my = r->cy + r->my, dx = mx - MX, dy = my - wy;
      if (dx * dx + dy * dy < 13 * 13) { r->mote = 0; runGlow++; SV.glow++; snd(GSND_MOTE); } }
    if (scene == SC_PLAY && hit_reed(r, (float)MX + 1, wy)) { die(0); return; }
  }
  if (wy > WATY - 5) die(1);
}
static void end_run(void) {
  SV.runs++; SV.reedsAll += (u32)score;
  if (score > SV.best) { if (SV.best > 0) snd(GSND_BEST); SV.best = (u16)score; newBest = 1; }
  if (stage > SV.bestStage) SV.bestStage = (u8)stage;
  u32 before = SV.glow - (u32)runGlow; unlockNew = -1;
  for (int k = 0; k < NLOOK; k++) if (LOOK_AT[k] > before && LOOK_AT[k] <= SV.glow) unlockNew = k;
  if (unlockNew >= 0) snd(GSND_UNLOCK);
  dirty = 1; scene = SC_OVER; overT = 0;
}

/* ================= drawing: the backdrop ================= */
static u8 (*hillA__p)[GM_W];
#define hillA (*hillA__p)
static u8 (*hillB__p)[GM_W];
#define hillB (*hillB__p)


static void build_hills(void) {
  for (int x = 0; x < GM_W; x++) {
    hillA[x] = (u8)(170 + 12 * nz(x * 0.021f + 1.3f) + 4 * nz(x * 0.09f));
    hillB[x] = (u8)(190 + 7 * nz(x * 0.043f + 4.1f) + 2 * nz(x * 0.2f + 2.f));
  }
}
typedef struct { u8 y, a, b; } Stop;
static const Stop SKYS[NSTAGE][5] = {
  { { 0, SKY1, SKY2 }, { 60, SKY2, SKY3 }, { 120, SKY3, PUR0 }, { 165, PUR0, PINK }, { 210, PINK, PINK } },
  { { 0, SKY0, SKY1 }, { 90, SKY1, SKY2 }, { 165, SKY2, SKY3 }, { 210, SKY3, SKY3 }, { 210, SKY3, SKY3 } },
  { { 0, SKY0, SKY1 }, { 80, SKY1, SKY2 }, { 140, SKY2, HAZE }, { 210, HAZE, HAZE }, { 210, HAZE, HAZE } },
  { { 0, INK, SKY0 }, { 100, SKY0, SKY1 }, { 160, SKY1, PUR0 }, { 210, PUR0, PUR0 }, { 210, PUR0, PUR0 } } };
static void draw_sky(int st) {
  const Stop *s = SKYS[st];
  for (int y = 0; y < WATY; y++) {
    int k = 0; while (k < 3 && y >= s[k + 1].y) k++;
    int span = s[k + 1].y - s[k].y; int lvl = span > 0 ? (y - s[k].y) * 17 / span : 16; if (lvl > 16) lvl = 16;
    ditherh(0, GM_W - 1, y, s[k].a, s[k].b, lvl);
  }
  static const u8 NST[NSTAGE] = { 14, 46, 22, 80 };
  for (int i = 0; i < NST[st]; i++) {
    int x = (int)(hash2(i, 7 + st) * GM_W), y = (int)(hash2(i, 31) * (st == 0 ? 90 : 150));
    float b = hash2(i, 99);
    pset(x, y, b > 0.8f ? STAR : b > 0.4f ? LGREY : GREY);
    if (b > 0.93f) { pset(x - 1, y, GREY); pset(x + 1, y, GREY); pset(x, y - 1, GREY); pset(x, y + 1, GREY); }
  }
  if (st == 0) { circf(246, 92, 22, MOON); circf(240, 86, 5, MOONS); circf(255, 100, 3, MOONS); circf(236, 101, 2, MOONS); }
  else if (st == 1) { circf(58, 42, 14, MOON); circf(54, 40, 3, MOONS); circf(63, 47, 2, MOONS); }
  else if (st == 2) { circf(250, 50, 16, MOONS); for (int y = 30; y < 71; y++) for (int x = 230; x < 271; x++) { int dx = x - 250, dy = y - 50; if (dx * dx + dy * dy <= 16 * 16 && ((x + y) & 1)) pset(x, y, HAZE); } }
  else { circf(268, 38, 13, MOON); circf(274, 34, 12, SKY0); }
}
static void draw_backdrop(int st) {
  draw_sky(st);
  int fa = st == 0 ? SKY1 : HILL0;
  for (int x = 0; x < GM_W; x++) { for (int y = hillA[x]; y < WATY; y++) fb[y * GM_W + x] = (u8)fa; }
  for (int x = 0; x < GM_W; x++) { for (int y = hillB[x]; y < WATY; y++) fb[y * GM_W + x] = HILL1; }
  /* rushes along the far bank */
  for (int i = 0; i < 46; i++) { int x = (int)(hash2(i, 5) * GM_W), h = 6 + (int)(hash2(i, 6) * 12); line(x, WATY - 1, x + (i % 3) - 1, WATY - h, HILL1);
    if (i % 4 == 0) { pset(x + (i % 3) - 1, WATY - h - 1, HILL0); pset(x + (i % 3) - 1, WATY - h - 2, HILL0); } }
  if (st == 2) for (int y = 150; y < WATY; y++) { int lvl = (y - 150) / 6; if (lvl > 6) lvl = 6; 
      const u8 *b = BAYER + (y & 3) * 4; u8 *p = fb + y * GM_W; for (int x = 0; x < GM_W; x++) if (b[x & 3] < lvl) p[x] = HAZE; }
  /* water */
  for (int y = WATY; y < GM_H; y++) ditherh(0, GM_W - 1, y, WAT1, WAT0, mini(16, (y - WATY) / 2));
  hline(0, GM_W - 1, WATY, WAT2);
  for (int i = 0; i < 40; i++) { int x = (int)(hash2(i, 41) * GM_W), y = WATY + 3 + (int)(hash2(i, 42) * 26), w = 3 + (int)(hash2(i, 43) * 9); hline(x, x + w, y, (i & 3) ? WAT2 : WAT1); }
  int mx = st == 0 ? 246 : st == 1 ? 58 : st == 2 ? 250 : 268;
  for (int y = WATY + 2; y < GM_H; y += 3) { int w = 4 + (y - WATY) / 2; hline(mx - w + ((y * 7) % 5) - 2, mx + w - ((y * 3) % 5), y, (y & 1) ? MOONS : WAT2); }
}

/* ================= drawing: reeds, moth, motes ================= */
static u8 rowBody[RW], rowRingA[RW], rowRingB[RW];
static void build_rows(void) {
  for (int i = 0; i < RW; i++) {
    u8 c = RD1;
    if (i == 0 || i == RW - 1) c = INK; else if (i == 1) c = RD2; else if (i <= 3) c = RD3; else if (i == 4) c = RD2;
    else if (i >= RW - 3) c = RD0; else if (i >= RW - 6) c = (u8)(i & 1 ? RD0 : RD1);
    rowBody[i] = c;
    rowRingA[i] = (u8)(i == 0 || i == RW - 1 ? INK : RD0);
    rowRingB[i] = (u8)(i == 0 || i == RW - 1 ? INK : i < 5 ? RD3 : i >= RW - 5 ? RD1 : RD2);
  }
}
static void reed_row(int x, int y, const u8 *src) {
  if ((unsigned)y >= GM_H) return; u8 *d = fb + y * GM_W;
  for (int i = 0; i < RW; i++) { int xx = x + i; if ((unsigned)xx < GM_W) d[xx] = src[i]; }
}
static void reed_body(int x, int y0, int y1) {
  for (int y = maxi(0, y0); y <= mini(GM_H - 1, y1); y++) {
    int k = (y + 4) % 22;
    if (k == 0) { reed_row(x, y, rowRingA); pset(x - 1, y, INK); pset(x + RW, y, INK); }
    else if (k == 1) { reed_row(x, y, rowRingB); pset(x - 1, y, INK); pset(x + RW, y, INK); }
    else reed_row(x, y, rowBody);
  }
}
/* a tapering tip with a glowing seed; dir -1 = points down (top reed), +1 = points up (bottom reed) */
#define TIPL 16
static void reed_tip(int x, int tip, int dir) {
  for (int j = 0; j < TIPL; j++) {
    int y = tip + dir * j; float f = (float)j / TIPL; int hw = 2 + (int)((RW / 2 - 2) * sqrt_(f) + 0.5f); if (hw > RW / 2) hw = RW / 2;
    int cx = x + RW / 2, x0 = cx - hw, x1 = cx + hw - 1;
    hline(x0, x1, y, RD1); pset(x0, y, INK); pset(x1, y, INK);
    if (x1 - x0 > 5) { pset(x0 + 1, y, RD2); pset(x0 + 2, y, RD3); pset(x1 - 1, y, RD0); pset(x1 - 2, y, RD0); }
  }
  int cx = x + RW / 2 - 1, ty = tip - dir * 2;
  circf(cx, ty, 2, GL1); pset(cx, ty, GL2); pset(cx - 1, ty - 1, GL2);
}
/* a leaf curling out of the stem: side -1 left, +1 right */
static void reed_leaf(int x, int y, int side, int dir) {
  int bx = side > 0 ? x + RW - 1 : x;
  for (int k = 0; k < 11; k++) { int lx = bx + side * k, ly = y + dir * ((k * k) / 12), th = k < 3 ? 1 : k < 8 ? 2 : 1;
    for (int t = -th; t <= th; t++) pset(lx, ly + t, t == -th || t == th ? INK : (t < 0 ? RD3 : RD2)); }
}
static void draw_reed(const Reed *r) {
  int x = (int)floor_(r->x + 0.5f), top = (int)floor_(r->cy - r->gap * 0.5f + 0.5f), bot = (int)floor_(r->cy + r->gap * 0.5f + 0.5f);
  if (x > GM_W + 14 || x < -RW - 14) return;
  reed_body(x, 0, top - TIPL); reed_tip(x, top, -1); if (top - 40 > 8) reed_leaf(x, top - 40, 1, 1);
  reed_tip(x, bot, 1); reed_body(x, bot + TIPL, WATY + 3); if (bot + 34 < WATY - 8) reed_leaf(x, bot + 34, -1, -1);
  hline(x - 2, x + RW + 1, WATY + 4, WAT2);
  for (int y = WATY + 5; y < WATY + 18; y++) for (int i = 1; i < RW - 1; i++) if (((x + i + y) & 1) && (y < WATY + 12 || ((x + i) & 3) == 0)) pset(x + i, y, RD0);
}
static void draw_mote(int x, int y) {
  if (!SV.lowfx) { int f = ((int)(T * 8)) & 3; static const i8 SP[4][2] = { { -5, 0 }, { 0, -5 }, { 5, 0 }, { 0, 5 } }; pset(x + SP[f][0], y + SP[f][1], GL1); pset(x - SP[f][0], y - SP[f][1], GL0); }
  circf(x, y, 3, GL0); circf(x, y, 2, GL1); rectf(x - 1, y - 1, 2, 2, GL2);
}
/* Wick is drawn into a small canvas with rotated ellipses, then outlined. wing = forewing angle (radians, screen axes),
 * tilt = body tilt, look -1 = locked silhouette, sc = 1 or 2 */
#define MC 40
static u8 (*mcv__p)[MC * MC];
#define mcv (*mcv__p)

static void mell(float cx, float cy, float ang, float a, float b, u8 col, u8 dark, u8 spot, u8 edge) {
  float c = cos_(ang), s = sin_(ang); int r = (int)(a + 1.5f);
  for (int y = (int)cy - r; y <= (int)cy + r; y++) for (int x = (int)cx - r; x <= (int)cx + r; x++) {
    if ((unsigned)x >= MC || (unsigned)y >= MC) continue;
    float dx = x + 0.5f - cx, dy = y + 0.5f - cy, u = dx * c + dy * s, v = -dx * s + dy * c, d = (u * u) / (a * a) + (v * v) / (b * b);
    if (d > 1) continue;
    u8 k = col;
    if (spot != CLEAR) { float su = u - a * 0.3f, sv = v + b * 0.05f; if ((su * su) / (a * a * 0.05f) + (sv * sv) / (b * b * 0.12f) <= 1) k = spot; }
    if (dark != CLEAR && (u < -a * 0.45f || v > b * 0.45f)) k = dark;
    if (edge != CLEAR && d > 0.74f) k = edge;
    mcv[y * MC + x] = k;
  }
}
/* a moth wing: a fan from the root at (rx,ry) along angle ang, length L, outer half-width b */
static void mwing(float rx, float ry, float ang, float L, float b, u8 col, u8 dark, u8 spot) {
  float c = cos_(ang), s = sin_(ang); int r = (int)(L + 2);
  for (int y = (int)ry - r; y <= (int)ry + r; y++) for (int x = (int)rx - r; x <= (int)rx + r; x++) {
    if ((unsigned)x >= MC || (unsigned)y >= MC) continue;
    float dx = x + 0.5f - rx, dy = y + 0.5f - ry, u = dx * c + dy * s, v = -dx * s + dy * c;
    if (u < -0.5f || dx * dx + dy * dy > L * L) continue;
    float w = b * (0.28f + 0.72f * clampf(u / (L * 0.8f), 0, 1)); if (v > w || v < -w * 0.8f) continue;
    u8 k = col;
    if (v > w * 0.45f) k = dark;
    float su = u - L * 0.62f, sv = v + w * 0.05f; if (su * su + sv * sv <= b * b * 0.16f) k = (su * su + sv * sv <= 1.2f) ? dark : spot;
    if (u < 1.2f || v > w - 1.1f || v < -w * 0.8f + 1.1f || dx * dx + dy * dy > (L - 1.2f) * (L - 1.2f)) k = INK;
    mcv[y * MC + x] = k;
  }
}
static void draw_moth_ex(int px, int py, float wing, float tilt, int look, int dazed, int sc) {
  u8 wd, wm, sp, bd;
  if (look < 0) { wd = DGREY; wm = DGREY; sp = DGREY; bd = DGREY; } else { wd = LOOKC[look][0]; wm = LOOKC[look][1]; sp = LOOKC[look][2]; bd = LOOKC[look][3]; }
  memset(mcv, CLEAR, sizeof mcv);
  float c = cos_(tilt), s = sin_(tilt), o = MC / 2;
  #define RX(x, y) (o + (x) * c - (y) * s)
  #define RY(x, y) (o + (x) * s + (y) * c)
  float rx = -1.5f, ry = -2.f;     /* wing root on the back */
  float hw = wing - 0.55f;
  mwing(RX(rx, ry + 1), RY(rx, ry + 1), hw + tilt, 11.f, 6.f, wd, wd, wd);
  mell(RX(-0.5f, 1), RY(-0.5f, 1), tilt, 6.5f, 3.8f, bd, CLEAR, CLEAR, CLEAR);
  mell(RX(7.f, -0.5f), RY(7.f, -0.5f), tilt, 3.f, 2.8f, bd, CLEAR, CLEAR, CLEAR);
  for (int k = -6; k <= 4; k += 3) { float bx = (float)k, by = 1.f; for (int t = -3; t <= 3; t++) { int xx = (int)RX(bx, by + t), yy = (int)RY(bx, by + t); if ((unsigned)xx < MC && (unsigned)yy < MC && mcv[yy * MC + xx] == bd) mcv[yy * MC + xx] = wd; } }
  mwing(RX(rx, ry), RY(rx, ry), wing + tilt, 17.f, 9.f, wm, wd, sp);
  { int ex = (int)RX(8.5f, -1.5f), ey = (int)RY(8.5f, -1.5f); if ((unsigned)ex < MC && (unsigned)ey < MC) { mcv[ey * MC + ex] = dazed ? INK : WHITE; if (!dazed && ex + 1 < MC) mcv[ey * MC + ex + 1] = INK; if (dazed && ey + 1 < MC) mcv[(ey + 1) * MC + ex + 1] = INK; } }
  #undef RX
  #undef RY
  /* outline: clear pixels next to the moth become ink */
  static u8 out[MC * MC]; memcpy(out, mcv, sizeof out);
  for (int y = 0; y < MC; y++) for (int x = 0; x < MC; x++) if (mcv[y * MC + x] == CLEAR) {
    int n = (x > 0 && mcv[y * MC + x - 1] != CLEAR) || (x < MC - 1 && mcv[y * MC + x + 1] != CLEAR) || (y > 0 && mcv[(y - 1) * MC + x] != CLEAR) || (y < MC - 1 && mcv[(y + 1) * MC + x] != CLEAR);
    if (n) out[y * MC + x] = INK; }
  #define RX(x, y) (o + (x) * c - (y) * s)
  #define RY(x, y) (o + (x) * s + (y) * c)
  /* antennae */
  for (int a = 0; a < 2; a++) { float ax = 7.5f - a * 2.f, ay = -3.f; for (int t = 2; t < 8; t++) { float qx = ax + t * (0.5f + a * 0.1f), qy = ay - t; int xx = (int)RX(qx, qy), yy = (int)RY(qx, qy); if ((unsigned)xx < MC && (unsigned)yy < MC) out[yy * MC + xx] = t == 7 ? sp : INK; } }
  #undef RX
  #undef RY
  for (int y = 0; y < MC; y++) for (int x = 0; x < MC; x++) { u8 v = out[y * MC + x]; if (v == CLEAR) continue;
    if (sc == 1) pset(px - MC / 2 + x, py - MC / 2 + y, v); else rectf(px + (x - MC / 2) * sc, py + (y - MC / 2) * sc, sc, sc, v); }
}
#define WING_UP (-1.75f)
#define WING_GLIDE (-2.45f)
#define WING_DOWN (-3.75f)
static float flap_wing(float p) { /* p 0..1 through a beat: down stroke then back up */
  if (p < 0.4f) return WING_UP + (WING_DOWN - WING_UP) * (p / 0.4f);
  return WING_DOWN + (WING_UP - WING_DOWN) * ((p - 0.4f) / 0.6f);
}
static void draw_moth(int cx, int cy, float wing, float tilt, int look, int dazed) { draw_moth_ex(cx, cy, wing, tilt, look, dazed, 1); }
static float wing_now(void) {
  if (flapT > 0) return flap_wing(1 - flapT / 0.2f);
  return WING_GLIDE + 0.25f * sin_(T * 9.f);
}
static float tilt_now(void) { return clampf(vy / 700.f, -0.45f, 0.55f); }
static float idle_wing(void) { return flap_wing(T * 3.f - floor_(T * 3.f)); }

/* ================= drawing: panels and text ================= */
static void panel(int x, int y, int w, int h) { rectf(x, y, w, h, INK); recto(x + 1, y + 1, w - 2, h - 2, GL0); recto(x + 2, y + 2, w - 4, h - 4, SKY2); }
static void draw_hud(void) {
  char b[24] = ""; sputi(b, score, 0); textc(GM_W / 2, 8, b, WHITE, 2, 1);
  char g[24] = ""; sputu(g, SV.glow); int w = tw(g, 1); text(GM_W - 8 - w, 9, g, GL2, 1); draw_mote(GM_W - 16 - w, 13);
}
static void draw_banner(void) {
  if (bannerT <= 0) return;
  textc(GM_W / 2, 56, STAGE_NAME[stage], GL2, 2, 1);
}
static void draw_world(int moving) {
  if (bgStage != stage) bgStage = stage;
  draw_backdrop(stage);
  for (int i = 0; i < NREED; i++) { draw_reed(&RD[i]); if (RD[i].mote) draw_mote((int)(RD[i].x + RW * 0.5f + 0.5f), (int)(RD[i].cy + RD[i].my + 0.5f)); }
  (void)moving;
}

static void scene_title_draw(void) {
  draw_backdrop(0);
  Reed a = { 236, 120, 86, 0, 0, 120, 0, 1, 0 }, b = { 290, 96, 86, 0, 0, 96, 0, 1, 0 };
  draw_reed(&a); draw_reed(&b);
  textc(GM_W / 2 - 40, 26, "GLOWMOTH", GL1, 3, 1);
  int open = look_open(pick), by = (int)(100 + 4 * sin_(T * 2.4f));
  draw_moth_ex(GM_W / 2 - 40, by, idle_wing(), 0, open ? pick : -1, 0, 2);
  textc(GM_W / 2 - 40, 140, LOOK_NAME[pick], open ? WHITE : GREY, 1, 1);
  text(GM_W / 2 - 40 - 58, 140, "<", GL1, 1); text(GM_W / 2 - 40 + 52, 140, ">", GL1, 1);
  if (!open) { char m[40] = "Needs "; sputu(m, LOOK_AT[pick]); scat(m, " glow"); textc(GM_W / 2 - 40, 154, m, GL0, 1, 1); }
  else textc(GM_W / 2 - 40, 154, "Spin to pick a moth", LGREY, 1, 1);
  textc(GM_W / 2 - 40, 178, (((int)(T * 2)) & 1) ? "PRESS TO FLY" : "", GL2, 1, 1);
  char s[48] = "Best "; sputu(s, SV.best); scat(s, "   Glow "); sputu(s, SV.glow); textc(GM_W / 2 - 40, 194, s, WHITE, 1, 1);
  text(8, GM_H - 14, ">> How to play", LGREY, 1);
  if (msgT > 0) textc(GM_W / 2 - 40, 82, msg, RED, 1, 1);
}
static const char *HELP[3][2] = {
  { "How to fly", "Press the centre button to flap. Wick sinks when you let go. Slip through the gaps between the reeds. Each reed you pass is one point." },
  { "Glow", "Catch the glow motes that float in some gaps. Glow is kept forever and wakes new moth colours. Spin the wheel on the title screen to pick one." },
  { "Hush Marsh", "The marsh changes as you go: Deep Night at 10, Mistway at 25 where the reeds sway, Starfall at 50. << pauses a flight." } };
static void scene_help_draw(void) {
  draw_backdrop(1); panel(24, 34, 272, 170);
  textc(GM_W / 2, 48, HELP[helpPage][0], GL1, 2, 1);
  textwc(GM_W / 2, 86, HELP[helpPage][1], WHITE, 30, 1);
  char p[24] = ""; sputi(p, helpPage + 1, 0); scat(p, " of 3"); textc(GM_W / 2, 176, p, LGREY, 1, 0);
  textc(GM_W / 2, 188, helpPage < 2 ? "PRESS: next  <<: back" : "PRESS: done  <<: back", GL2, 1, 0);
}
static void draw_over(void) {
  int x = 60, y = 58, w = 200, h = 128; panel(x, y, w, h);
  textc(GM_W / 2, y + 10, hitWater ? "SPLASH!" : "BONK!", GL1, 2, 1);
  char b[48] = "Score "; sputi(b, score, 0); textc(GM_W / 2, y + 40, b, WHITE, 1, 1);
  if (newBest) textc(GM_W / 2, y + 54, "NEW BEST!", GL2, 1, 1); else { char c[32] = "Best "; sputu(c, SV.best); textc(GM_W / 2, y + 54, c, LGREY, 1, 1); }
  char g[48] = "Glow +"; sputi(g, runGlow, 0); scat(g, "  (total "); sputu(g, SV.glow); scat(g, ")"); textc(GM_W / 2, y + 68, g, GL2, 1, 1);
  if (unlockNew >= 0) { char u[48] = "New moth: "; scat(u, LOOK_NAME[unlockNew]); textc(GM_W / 2, y + 84, u, PINK, 1, 1); }
  else { int k = 0; while (k < NLOOK && look_open(k)) k++;
    if (k < NLOOK) { char u[48] = ""; sputu(u, LOOK_AT[k] - SV.glow); scat(u, " glow to "); scat(u, LOOK_NAME[k]); textc(GM_W / 2, y + 84, u, LGREY, 1, 1); }
    else textc(GM_W / 2, y + 84, "Every moth is awake", LGREY, 1, 1); }
  if (overT > 0.6f) textc(GM_W / 2, y + 106, "PRESS: again  <<: title", WHITE, 1, 0);
}
static void draw_pause(void) {
  panel(80, 62, 160, 106); textc(GM_W / 2, 72, "PAUSED", GL1, 2, 1);
  const char *it[3] = { "Resume", SV.mute ? "Sound: off" : "Sound: on", "Quit flight" };
  for (int i = 0; i < 3; i++) { int y = 104 + i * 16; if (i == sel) { rectf(96, y - 3, 128, 15, SKY2); text(100, y, ">", GL2, 1); } textc(GM_W / 2, y, it[i], i == sel ? GL2 : WHITE, 1, 0); }
}
static void render(void) {
  switch (scene) {
    case SC_TITLE: scene_title_draw(); break;
    case SC_HELP: scene_help_draw(); break;
    default: {
      draw_world(1);
      int dead = scene == SC_DEAD || scene == SC_OVER;
      float wg = scene == SC_READY ? idle_wing() : scene == SC_PLAY || scene == SC_PAUSE ? wing_now() : WING_GLIDE, tl = scene == SC_READY ? 0 : dead ? 0.9f : tilt_now();
      if (!(scene == SC_DEAD && hitWater && deadT > 0.05f) && !(scene == SC_OVER && hitWater)) draw_moth(MX, (int)(wy + 0.5f), wg, tl, SV.look, dead);
      if (splashT >= 0 && splashT < 0.7f) { int r = 3 + (int)(splashT * 30); ello(MX, WATY + 2, r, r / 4, WHITE); if (r > 8) ello(MX, WATY + 2, r - 7, (r - 7) / 4, WAT2);
        for (int i = 0; i < 4; i++) pset(MX - 6 + i * 4, WATY - 2 - (int)(splashT * 30 * (1 - splashT * 1.4f)) - (i & 1) * 3, WHITE); }
      if (sparkT >= 0 && sparkT < 0.3f) star7((int)sparkX - 3, (int)sparkY - 3, ((int)(sparkT * 20)) & 1 ? GL2 : WHITE);
      draw_hud(); draw_banner();
      if (scene == SC_READY) { textc(GM_W / 2, 150, "PRESS TO FLAP", GL2, 1, 1); if (spawned <= NREED && SV.runs < 3) textc(GM_W / 2, 164, "Fly through the gaps", LGREY, 1, 1); }
      if (scene == SC_OVER) draw_over();
      if (scene == SC_PAUSE) draw_pause();
    }
  }
}

/* ================= scenes ================= */
static int nav = 0, menuAcc = 0, wantFlap = 0;
static void update(u32 pr, float dt) {
  int act = (pr & (GM_PLAY | GM_CENTER)) != 0;
  if (msgT > 0) msgT -= dt;
  switch (scene) {
    case SC_TITLE:
      if (nav) { pick = (pick + nav % NLOOK + NLOOK) % NLOOK; snd(GSND_MENU); if (look_open(pick) && SV.look != pick) { SV.look = (u8)pick; dirty = 1; } }
      if (act) { if (!look_open(pick)) { snd(GSND_DENY); msg = "Collect more glow first"; msgT = 1.5f; }
        else { new_run(); scene = SC_READY; snd(GSND_MENU); if (!SV.seenHelp) { SV.seenHelp = 1; dirty = 1; } } }
      else if (pr & GM_RIGHT) { scene = SC_HELP; helpPage = 0; snd(GSND_MENU); }
      break;
    case SC_HELP:
      if (act) { snd(GSND_MENU); if (++helpPage >= 3) scene = SC_TITLE; }
      else if (pr & GM_LEFT) { snd(GSND_MENU); if (helpPage > 0) helpPage--; else scene = SC_TITLE; }
      break;
    case SC_READY:
      wy = 110 + 5 * sin_(T * 2.4f); vy = 0;
      if (act || autoOn) { scene = SC_PLAY; wantFlap = 1; simAcc = 0; }
      else if (pr & GM_LEFT) { scene = SC_TITLE; snd(GSND_MENU); }
      break;
    case SC_PLAY:
      if (pr & GM_LEFT) { scene = SC_PAUSE; sel = 0; snd(GSND_MENU); break; }
      if (act) wantFlap = 1;
      simAcc += dt;
      while (simAcc >= STEP && scene == SC_PLAY) { simAcc -= STEP; if (autoOn && auto_flap()) wantFlap = 1; step(wantFlap); wantFlap = 0; if (flapT > 0) flapT -= STEP; }
      if (bannerT > 0) bannerT -= dt;
      break;
    case SC_DEAD:
      deadT += dt; if (bannerT > 0) bannerT -= dt;
      if (sparkT >= 0) sparkT += dt; if (splashT >= 0) splashT += dt;
      if (!hitWater) { vy += GRAV * dt; if (vy > MAXFALL) vy = MAXFALL; wy += vy * dt; if (wy > WATY - 4) { wy = WATY - 4; hitWater = 1; splashT = 0; snd(GSND_SPLASH); deadT = 0.3f; } }
      if (hitWater && deadT > 0.8f) end_run();
      break;
    case SC_OVER:
      overT += dt; if (splashT >= 0) splashT += dt;
      if (overT > 0.6f) {
        if (act || (autoOn && overT > 0.7f)) { new_run(); scene = SC_READY; snd(GSND_MENU); }
        else if (pr & GM_LEFT) { scene = SC_TITLE; pick = SV.look; snd(GSND_MENU); }
      }
      break;
    case SC_PAUSE:
      if (nav) { sel = (sel + nav % 3 + 3) % 3; snd(GSND_MENU); }
      if (pr & GM_LEFT) { scene = SC_PLAY; simAcc = 0; snd(GSND_MENU); }
      else if (act) {
        snd(GSND_MENU);
        if (sel == 0) { scene = SC_PLAY; simAcc = 0; }
        else if (sel == 1) { SV.mute = !SV.mute; dirty = 1; if (!SV.mute) snd(GSND_MENU); }
        else { dirty = 1; scene = SC_TITLE; pick = SV.look; }
      }
      break;
  }
}
/* ================= partial screen updates ================= */
#define DTILE 8
#define TCX (GM_W / DTILE)
#define TCY (GM_H / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
void gm_force_full(void) { tilesValid = 0; }
int gm_dirty_rects(GmRect *out, int max) {
  int n = 0, full = !tilesValid;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * GM_W + tx * DTILE;
      for (int r = 0; r < DTILE; r++, p += GM_W) for (int q = 0; q < DTILE; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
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
  if (full == 2 || (full && max > 0)) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = GM_W; out[0].h = GM_H; return 1; }
  return n;
}
const uint8_t *gm_framebuffer(void) { return fb; }
const uint32_t *gm_palette(void) { return PAL; }
const uint16_t *gm_palette565(void) { return PAL565; }
static void build_565(void) { for (int i = 0; i < 32; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); } }
uint8_t *gm_save_data(void) { return (uint8_t *)&SV; }
uint32_t gm_save_size(void) { return sizeof SV; }
int gm_save_dirty(void) { int d = dirty; dirty = 0; return d; }


/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; }
void gm_init(uint32_t seed) {
  rs = seed | 1u; grs = seed * 2654435761u | 1u; fresh_save(); build_565(); build_hills(); build_rows(); build_med();
  scene = SC_TITLE; sel = 0; pick = 0; new_run();
}
void gm_wheel(int ticks) { wheelAcc += ticks; }
int gm_next_sound(void) { if (sqh == sqt) return 0; int v = sq[sqh]; sqh = (sqh + 1) & 15; return v; }
void gm_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3;
  if (scene == SC_PLAY || scene == SC_READY) { nav = 0; menuAcc = 0; }
  update(pr, dt);
  render();
}
int gm_music(void) {
  switch (scene) { case SC_TITLE: case SC_HELP: return 1; default: return 2 + stage; }
}
int gm_quick_press(void) { return scene == SC_PLAY || scene == SC_READY; }
void gm_set_lowfx(int on) { SV.lowfx = (u8)(on != 0); }
int gm_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.glow > 9999999) SV.glow = 9999999;   /* a damaged save: keep printed numbers short */
 
  if (SV.look >= NLOOK || !look_open(SV.look)) SV.look = 0; if (SV.bestStage >= NSTAGE) SV.bestStage = NSTAGE - 1;
  SV.mute = SV.mute ? 1 : 0; SV.lowfx = SV.lowfx ? 1 : 0;
  scene = SC_TITLE; sel = 0; pick = SV.look; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef GM_TEST
int gmt_scene(void) { return scene; }
int gmt_score(void) { return score; }
int gmt_stage(void) { return stage; }
int gmt_runglow(void) { return runGlow; }
void gmt_auto(int on, float noise) { autoOn = on; autoNoise = noise; }
void gmt_setglow(u32 g) { SV.glow = g; }
void gmt_scene_set(int s) { scene = s; }
void gmt_score_set(int s) { score = s; spawned = s; stage = 0; while (stage + 1 < NSTAGE && score >= STAGE_AT[stage + 1]) stage++; for (int i = 0; i < NREED; i++) spawn(&RD[i], 330.f + i * SPAN); }
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  hillA__p = (void *)(memory + at); at += (sizeof *hillA__p + 15) & ~15u;
  hillB__p = (void *)(memory + at); at += (sizeof *hillB__p + 15) & ~15u;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  mcv__p = (void *)(memory + at); at += (sizeof *mcv__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  *(void **)&scr = (void *)fb;
  return at;
}
