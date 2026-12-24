/* Skimring engine. See sk.h. Plain C99, single file, no libc, no heap. */
#include "sk.h"
#ifdef SK_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);

#if defined(SK_FREESTANDING)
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
/* nz() shapes the whole backdrop, so it reads a sine table in fixed point: phase is 2^20 a turn */
static short (*nzSin__p)[1025]; static u8 nzReady;
#define nzSin (*nzSin__p)
static int nz_sin(unsigned p) { unsigned i = p >> 10 & 1023, f = p & 1023; return nzSin[i] + (((nzSin[i + 1] - nzSin[i]) * (int)f) >> 10); }
static float nz(float u) {
  if (!nzReady) { for (int i = 0; i <= 1024; i++) nzSin[i] = (short)(int)(sin_(i * (TAU / 1024)) * 16384 + (i < 512 ? 0.5f : -0.5f)); nzReady = 1; }
  int p = (int)(u * (1048576.f / TAU));
  int v = nz_sin((unsigned)p) * 5 + nz_sin((unsigned)(p * 23 / 10 + 283706)) * 3 + nz_sin((unsigned)(p * 51 / 10 + 50066)) * 2;
  return v * (1.f / 163840);
}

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
/* entries 0..15 are the only ones the still backdrop uses (it is cached at 4 bits per pixel) */
static const u32 PAL[32] = {
  0x07101a, 0x0d2436, 0x16405a, 0x2c6a84, 0x6fb3c4, 0xd8743c, 0xf2b46a, 0x1f4a24,
  0x3a7a32, 0x78b04a, 0x8a7a3a, 0x3a2a1e, 0xe88aa8, 0xf4f0e2, 0x2a2450, 0xfff0b8,
  0xd8f4ff, 0x9ad8ea, 0x4a98b4, 0xffd84a, 0xfff6b0, 0xd8404a, 0xf09a3a, 0x3a2a20,
  0x24201a, 0x8890a0, 0x40465a, 0x6ad070, 0x9a6ad8, 0x4a8aff, 0x8a5a2a, 0xc08a4a };
enum { INK, WDEEP, WMID, WLIGHT, WSHINE, DUSK1, DUSK2, PADD, PADM, PADL, REED, MUD, LOTUS, WHITE, NSKY, MOON,
  FOAM, RIPL, RIPD, YEL, YELL, RED, ORA, BUGD, LEGC, GREY, DGREY, GREEN, PURP, BLUE, AMBD, AMBL };
static u16 PAL565[32];
static u8 (*fb__p)[SK_W * SK_H];
#define fb (*fb__p)

typedef struct { u8 *px; int w, h; } Surf;
static Surf scr = { 0, SK_W, SK_H };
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
    if (x > -CW * sc && x < SK_W) { const u8 *g = MED[glyph(*s)];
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

/* ================= shared helpers ================= */
/* still backdrop: drawn once into fb, then kept here at 4 bits per pixel (palette entries 0..15 only).
 * Each frame starts from it, so only what moves on top of it changes the screen. */
static u8 (*bgc__p)[SK_W * SK_H / 2];
#define bgc (*bgc__p)

static void bg_store(void) { for (int i = 0; i < SK_W * SK_H; i += 2) bgc[i >> 1] = (u8)((fb[i] & 15) | ((fb[i + 1] & 15) << 4)); }
static void bg_restore(void) {
  u32 *d = (u32 *)fb; const u8 *s = bgc;
  for (int i = 0; i < SK_W * SK_H / 4; i++, s += 2) d[i] = (u32)(s[0] & 15) | ((u32)(s[0] >> 4) << 8) | ((u32)(s[1] & 15) << 16) | ((u32)(s[1] >> 4) << 24);
}
/* sprites from strings: '.' clear, otherwise a key looked up in map (pairs of key char, palette index) */
static void spr(int x, int y, int w, int h, const char *s, const char *map, int flip) {
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
    char ch = s[j * w + (flip ? w - 1 - i : i)]; if (ch == '.') continue;
    for (const char *m = map; m[0]; m += 2) if (m[0] == ch) { pset(x + i, y + j, (u8)m[1]); break; }
  }
}
/* filled ring band between r0 and r1 (pixels), only where solid(angle) says so; angle 0 = right, clockwise (screen y down) */
#include "../common/fastangle.h"
typedef int (*AngleFn)(float a, void *u);
static u8 (*ringLut__p)[2048];
#define ringLut (*ringLut__p)   /* solid() sampled round the ring, so pixels need no float maths */
static void ring_band(int cx, int cy, float r0, float r1, int c, u32 mask) {   /* mask: solid sectors */
  if (r1 < 0.5f) return; if (r0 < 0) r0 = 0;
  int bins = 64, shift = 10; while (bins < 2048 && bins < r1 * 12.6f) { bins <<= 1; shift--; }
  for (int b = 0; b < bins; b++) ringLut[b] = (u8)(mask >> ((2 * b + 1) * 32 / (2 * bins)) & 1);   /* 32 sectors (NSEC) */
  int R = (int)(r1 + 1.5f);
  float r0s = r0 * r0, r1s = r1 * r1;
  for (int dy = -R; dy <= R; dy++) {
    int y = cy + dy; if ((unsigned)y >= SK_H) continue;
    float yy = (float)dy * dy; if (yy > r1s) continue;
    float xo = sqrt_(r1s - yy), xi = yy < r0s ? sqrt_(r0s - yy) : -1;
    int a0 = (int)(xo + 0.5f), b0 = xi < 0 ? -1 : (int)(xi + 0.5f);
    for (int side = 0; side < 2; side++) {
      int from = side ? b0 + 1 : -a0, to = side ? a0 : -(b0 + 1);
      if (b0 < 0) { if (side) continue; from = -a0; to = a0; }
      for (int dx = from; dx <= to; dx++) {
        int x = cx + dx; if ((unsigned)x >= SK_W) continue;
        if (!ringLut[fa_angle16(dy, dx) >> shift]) continue;
        fb[y * SK_W + x] = (u8)c;
      }
    }
  }
}
static void panel(int x, int y, int w, int h, int fill, int edge, int edge2) { rectf(x + 3, y + 3, w, h, INK); rectf(x, y, w, h, fill); recto(x, y, w, h, edge); recto(x + 1, y + 1, w - 2, h - 2, edge2); }
static float angdiff(float a, float b) { return wrap(a - b); }

/* ================= sound queue ================= */
static int sndq[16], sndh = 0, sndt = 0, muted = 0;
static void snd(int s) { int n = (sndt + 1) & 15; if (n == sndh) return; sndq[sndt] = s; sndt = n; }
int sk_next_sound(void) { if (sndh == sndt) return 0; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return muted ? 0 : s; }

/* ================= the game: Skimring ================= */
/* Skeet the water strider skates round the rim of a still pond. Drops fall from a willow twig into the
 * middle, and every drop sends a ripple ring out toward the rim. Each ring has gaps. Spin the wheel to slide
 * Skeet round the rim and meet the rings at a gap. Fireflies land on the rim now and then: catch three for a hop
 * that clears one ring. The pond changes every 20 seconds and the rings come faster. */
#define CX 160
#define CY 130
#define RIM 94.f
#define RTH 5.f              /* ripple thickness */
#define NSEC 32
#define SEC (TAU / NSEC)
#define PSPD 9.f             /* fastest Skeet slides, radians per second */
#define PHALF 0.05f          /* Skeet's half width on the rim, radians */
#define TICK_ANG (TAU / SK_WHEEL_TICKS)
#define MAXR 16
#define MAXFX 48
#define NLOOK 6
#define MAXHP 3
#define MAXHOP 3
#define STAGE_T 20.f
#define NSTAGE 8

#define MAGIC 0x534b524eu  /* "SKRN" */
#define VER 1
typedef struct {
  u32 magic; u16 ver; u8 mute, lowfx;
  u8 look, startSel, tips, pad;
  u32 best, bestTime;       /* bestTime in tenths of a second */
  u16 maxStage, pad2;
  u32 flies, runs, rings, playSec;
} Save;
static Save SV;
static int dirty = 0;
static u32 grs = 1;
static u32 grng(void) { u32 x = grs ? grs : 1; x ^= x << 13; x ^= x >> 17; x ^= x << 5; grs = x; return x; }
static float gr01(void) { return (grng() >> 8) * (1.f / 16777216.f); }
static int grand(int n) { return n > 0 ? (int)((grng() >> 8) % (u32)n) : 0; }
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; }

static const char *STAGE_NAME[NSTAGE] = { "STILL WATER", "SUNSET", "FIREFLIES", "DUSK", "MOONRISE", "MIDNIGHT", "WIND", "STORM" };
static const char *LOOK_NAME[NLOOK] = { "AMBER", "JADE", "PLUM", "FROST", "GOLD", "EMBER" };
static const u16 LOOK_AT[NLOOK] = { 0, 15, 40, 80, 140, 220 };   /* lifetime fireflies */
static const u8 LOOK_COL[NLOOK][2] = { { AMBL, DUSK2 }, { GREEN, PADL }, { PURP, LOTUS }, { RIPL, FOAM }, { ORA, YELL }, { RED, ORA } };
static int look_open(int i) { return SV.flies >= LOOK_AT[i]; }
static int nstarts(void) { int n = 1 + SV.maxStage / 2; return n > 4 ? 4 : n; }
static int start_stage(int sel) { return sel * 2; }
static void fix_save(void) {
  /* a damaged save must not overflow the text buffers */
  if (SV.mute > 1) SV.mute = 0; if (SV.best > 9999999u) SV.best = 0; if (SV.bestTime > 999999u) SV.bestTime = 0; if (SV.flies > 9999999u) SV.flies = 0;
  if (SV.look >= NLOOK || !look_open(SV.look)) SV.look = 0;
  if (SV.maxStage > 200) SV.maxStage = 0;
  if (SV.startSel >= nstarts()) SV.startSel = 0;
}

/* ---------- state (not saved) ---------- */
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER, SC_HELP };
typedef struct { float r, v; u32 mask; u8 on, passed, hit, pad; } Ring;
typedef struct { float x, y, vx, vy, t, life; u8 c, on; } Fx;
typedef struct { float x, y, t; char s[12]; u8 c, on; } Pop;
static Ring (*RG__p)[MAXR];
#define RG (*RG__p)
 static Fx (*FX__p)[MAXFX];
#define FX (*FX__p)
 static Pop POPS[6];
static int scene, sel, menuAcc, helpPage;
static float T, rt;                 /* total time, run time */
static float pa, pTarget;           /* Skeet's angle on the rim, and where the wheel says to go */
static int stage, hp, hops, glow, newBest, newTime, unlockLook, unlockStart, ringsRun, fliesRun;
static u32 score;
static float nextSpawn, prevGap, hurtT, hopT, outT, overT, bannerT, tipT, dropT, flyA, flyT, flyNext, secAcc, splashT;
static u32 queued[8]; static float queuedGap[8]; static int nq;   /* rings planned in the current pattern */
static const char *tipText;
static char bannerBuf[24];
static int bgFor = -1;

static void popup(float x, float y, const char *s, int c) {
  for (int i = 0; i < 6; i++) if (!POPS[i].on) { Pop *p = &POPS[i]; p->on = 1; p->x = x; p->y = y; p->t = 0; p->c = (u8)c; p->s[0] = 0; scat(p->s, s); return; }
}
static void burst(float x, float y, int n, int c1, int c2, float spd) {
  for (int k = 0; k < n; k++) for (int i = 0; i < MAXFX; i++) if (!FX[i].on) {
    Fx *f = &FX[i]; float a = gr01() * TAU, s = spd * (0.4f + 0.6f * gr01());
    f->on = 1; f->x = x; f->y = y; f->vx = cos_(a) * s; f->vy = sin_(a) * s; f->t = 0; f->life = 0.25f + 0.2f * gr01(); f->c = (u8)(k & 1 ? c2 : c1); break;
  }
}

/* ---------- rings ---------- */
static float norm_a(float a) { a = wrap(a); return a < 0 ? a + TAU : a; }
static int sec_of(float a) { int s = (int)(norm_a(a) / SEC); return s & (NSEC - 1); }
static int solid_at(u32 m, float a) { return (m >> sec_of(a)) & 1; }
static u32 gap_mask(int center, int w) { u32 m = 0xffffffffu; for (int i = 0; i < w; i++) m &= ~(1u << ((center - w / 2 + i + NSEC * 4) % NSEC)); return m; }
static float ring_speed(void) { float v = 50 + 7.f * stage; return v > 118 ? 118 : v; }
static int gap_w(void) { int w = 8 - stage / 2; return w < 4 ? 4 : w; }
static float gap_center_angle(u32 m, float from) {   /* the middle of the open run nearest to angle 'from' */
  float best = 1e9f, ba = from;
  if (m == 0xffffffffu) return from;
  for (int s = 0; s < NSEC; s++) {
    if ((m >> s) & 1 || !((m >> ((s + NSEC - 1) % NSEC)) & 1)) continue;   /* s starts an open run */
    int n = 0; while (n < NSEC && !((m >> ((s + n) % NSEC)) & 1)) n++;
    float a = (s + n * 0.5f) * SEC, d = fabs_(angdiff(a, from));
    if (d < best) { best = d; ba = a; }
  }
  if (best > 1e8f) return from;   /* no solid at all */
  return ba;
}
/* plans the next pattern: a few rings, each with the delay before it */
static void plan_pattern(void) {
  int w = gap_w(), g = (int)(prevGap / SEC), kinds = stage < 1 ? 2 : stage < 2 ? 3 : stage < 3 ? 4 : stage < 5 ? 6 : 7;
  float base = maxf(0.55f, 1.25f - 0.08f * stage);
  nq = 0;
  switch (grand(kinds)) {
    case 0: { int c = (g + grand(NSEC)) % NSEC; queued[nq] = gap_mask(c, w); queuedGap[nq++] = base; } break;                   /* one gap */
    case 1: { int c = grand(NSEC); queued[nq] = gap_mask(c, w) & gap_mask(c + NSEC / 2, w); queuedGap[nq++] = base; } break;  /* two gaps */
    case 2: { int c = grand(NSEC); u32 m = 0; for (int i = 0; i < NSEC / 2; i++) m |= 1u << ((c + i) % NSEC); queued[nq] = m; queuedGap[nq++] = base; } break; /* half ring */
    case 3: { int d = grand(2) ? 3 : -3, c = g; int n = 3 + grand(3); for (int i = 0; i < n; i++) { c = (c + d + NSEC) % NSEC; queued[nq] = gap_mask(c, w); queuedGap[nq++] = i ? 0.38f : base; } } break; /* spiral */
    case 4: { int c = g, n = 4; for (int i = 0; i < n; i++) { c = (c + (i & 1 ? 6 : -6) + NSEC) % NSEC; queued[nq] = gap_mask(c, w); queuedGap[nq++] = i ? 0.45f : base; } } break; /* zigzag */
    case 5: { int c = g; for (int i = 0; i < 2; i++) { c = (c + NSEC / 2) % NSEC; queued[nq] = gap_mask(c, w); queuedGap[nq++] = base; } } break; /* swap sides */
    default: { int c = grand(NSEC); u32 m = 0; for (int i = 0; i < NSEC; i++) if (((i + c) / 4) & 1) m |= 1u << i; queued[nq] = m; queuedGap[nq++] = base;
      queued[nq] = ~m; queuedGap[nq++] = 0.7f; } break;   /* teeth, then the other teeth */
  }
}
static int qhead = 0;
static void spawn_ring(void) {
  if (qhead >= nq) { plan_pattern(); qhead = 0; }
  u32 m = queued[qhead];
  for (int i = 0; i < MAXR; i++) if (!RG[i].on) { Ring *r = &RG[i]; r->on = 1; r->r = 4; r->v = ring_speed(); r->mask = m; r->passed = 0; r->hit = 0; break; }
  /* the next ring waits long enough for a careful player to reach its gap */
  float ga = gap_center_angle(m, prevGap); prevGap = ga; qhead++;
  if (qhead >= nq) { plan_pattern(); qhead = 0; }
  float nga = gap_center_angle(queued[qhead], ga);
  float need = maxf(0, fabs_(angdiff(nga, ga)) - gap_w() * SEC * 0.3f) / 5.5f + 0.3f;
  nextSpawn = maxf(queuedGap[qhead], need); dropT = minf(0.35f, nextSpawn);
  splashT = 0.25f; snd(2);
}

/* ---------- runs ---------- */
static void set_banner(void) { bannerBuf[0] = 0; scat(bannerBuf, STAGE_NAME[stage % NSTAGE]); if (stage >= NSTAGE) { scat(bannerBuf, " +"); sputi(bannerBuf, stage / NSTAGE, 0); } bannerT = 1.8f; }
static void start_run(int fromStage) {
  memset(RG, 0, sizeof RG); memset(FX, 0, sizeof FX); memset(POPS, 0, sizeof POPS);
  stage = fromStage; rt = 0; hp = MAXHP; hops = 1; glow = 0; score = 0; newBest = newTime = 0; unlockLook = -1; unlockStart = 0; ringsRun = fliesRun = 0;
  hurtT = hopT = 0; outT = -1; overT = 0; nextSpawn = 1.2f; prevGap = pa; nq = 0; qhead = 0; flyT = 0; flyNext = 4; dropT = 0.35f; tipT = 0; tipText = 0;
  pTarget = pa;
  SV.runs++; dirty = 1; scene = SC_PLAY; set_banner(); snd(4);
  if (!(SV.tips & 1)) { tipText = "SPIN TO SLIDE. MEET EACH RING AT A GAP"; tipT = 5; SV.tips |= 1; }
}
static float run_tenths(void) { return rt * 10; }
static u32 shown_score(void);
static void end_run(void) {
  scene = SC_OVER; sel = 0; overT = 0;
  if (shown_score() > SV.best) { SV.best = shown_score(); newBest = 1; }
  if ((u32)run_tenths() > SV.bestTime) { SV.bestTime = (u32)run_tenths(); newTime = 1; }
  dirty = 1; snd(newBest ? 12 : 11);
}
static void sdur(char *b, float tenths) { u32 t = (u32)tenths; sputu(b, t / 10); scat(b, "."); sputi(b, (i32)(t % 10), 0); scat(b, "S"); }

/* ---------- play update ---------- */
static float px_(void) { return CX + cos_(pa) * RIM; }
static float py_(void) { return CY + sin_(pa) * RIM; }
static void play_update(u32 pr, int wh, float dt) {
  if (pr & SK_LEFT) { scene = SC_PAUSE; sel = 0; snd(1); return; }
  /* one full turn of the wheel takes Skeet once round the rim */
  pTarget += wh * TICK_ANG;
  float d = pTarget - pa, mx = PSPD * dt; if (d > mx) d = mx; if (d < -mx) d = -mx; pa += d;
  if (pa > 40 || pa < -40) { float w = wrap(pa); pTarget += w - pa; pa = w; }
  if (outT >= 0) { outT -= dt; if (outT < 0) { end_run(); return; } }
  else {
    rt += dt; secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playSec++; }
    if ((int)(rt / STAGE_T) != (int)((rt - dt) / STAGE_T)) { stage++; set_banner(); snd(9); score += 100;
      if (stage > SV.maxStage) { SV.maxStage = (u16)stage; dirty = 1; if (stage % 2 == 0 && stage / 2 < 4) unlockStart = stage; }
      if (stage == 2 && !(SV.tips & 2)) { tipText = "CATCH 3 FIREFLIES FOR A HOP"; tipT = 4; SV.tips |= 2; } }
    if ((pr & (SK_CENTER | SK_PLAY))) { if (hops > 0 && hopT <= 0) { hops--; hopT = 0.55f; snd(6); } else if (hopT <= 0) snd(10); }
    if (hopT > 0) hopT -= dt;
    if (hurtT > 0) hurtT -= dt;
    if (bannerT > 0) bannerT -= dt;
    if (tipT > 0) tipT -= dt;
    if (splashT > 0) splashT -= dt;
    nextSpawn -= dt; dropT -= dt; if (nextSpawn <= 0) spawn_ring();
    for (int i = 0; i < MAXR; i++) if (RG[i].on) {
      Ring *r = &RG[i]; r->r += r->v * dt;
      if (!r->passed && !r->hit && r->r <= RIM + 3 && r->r + RTH >= RIM - 3) {
        int bad = solid_at(r->mask, pa) || solid_at(r->mask, pa - PHALF) || solid_at(r->mask, pa + PHALF);
        if (bad && hopT <= 0 && hurtT <= 0) {
          r->hit = 1; hp--; hurtT = 1.2f; burst(px_(), py_(), 8, FOAM, RIPL, 60);
          if (hp <= 0) { hp = 0; outT = 1.4f; snd(11); } else snd(7);
        }
      }
      if (!r->passed && r->r > RIM + 3) { r->passed = 1; if (!r->hit) { ringsRun++; SV.rings++; score += 10; } }
      if (r->r > RIM + 7) r->on = 0;
    }
    /* fireflies */
    if (flyT > 0) { flyT -= dt;
      if (fabs_(angdiff(flyA, pa)) < 0.14f) { flyT = 0; glow++; fliesRun++; SV.flies++; score += 50; popup(CX + cos_(flyA) * (RIM - 16), CY + sin_(flyA) * (RIM - 16), "+50", YEL);
        for (int i = NLOOK - 1; i > 0; i--) if (SV.flies == LOOK_AT[i]) unlockLook = i;
        burst(CX + cos_(flyA) * RIM, CY + sin_(flyA) * RIM, 5, YEL, YELL, 40); dirty = 1;
        if (glow >= 3) { glow = 0; if (hops < MAXHOP) { hops++; snd(13); } else { score += 100; snd(5); } } else snd(5); }
      if (flyT <= 0) flyNext = 3 + gr01() * 4;
    } else if (stage >= 1 || rt > 8) { flyNext -= dt; if (flyNext <= 0) { flyA = pa + (gr01() < 0.5f ? 1 : -1) * (0.8f + gr01() * 2.2f); flyT = 5.5f; } }
  }
  for (int i = 0; i < MAXFX; i++) if (FX[i].on) { Fx *f = &FX[i]; f->t += dt; f->x += f->vx * dt; f->y += f->vy * dt; if (f->t > f->life) f->on = 0; }
  for (int i = 0; i < 6; i++) if (POPS[i].on) { POPS[i].t += dt; POPS[i].y -= 18 * dt; if (POPS[i].t > 0.7f) POPS[i].on = 0; }
}
static u32 shown_score(void) { return score + (u32)(rt * 10); }

/* ================= drawing ================= */
static void blob(int cx, int cy, int r, int c, u32 seed) {
  for (int y = -r - 2; y <= r + 2; y++) for (int x = -r - 2; x <= r + 2; x++) {
    float d = hyp((float)x, (float)y) + (hash2(cx * 7 + x + (i32)seed, cy * 13 + y) - 0.5f) * 2.2f;
    if (d <= r) pset(cx + x, cy + y, c);
  }
}
static void lilypad(int cx, int cy, int r, float notch) {
  for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) {
    float d = hyp((float)x, (float)y); if (d > r + 0.3f) continue;
    if (fabs_(angdiff(atan2_((float)y, (float)x), notch)) < 0.28f) continue;
    int c = d > r - 1.2f ? PADD : (x + y < -r / 2 ? PADL : PADM);
    if (((int)(atan2_((float)y, (float)x) * 4 + 20) % 3 == 0) && d > 3 && d < r - 2 && hash2(x, y) < 0.5f) c = PADD;   /* veins */
    pset(cx + x, cy + y, c);
  }
}
static void lotus(int cx, int cy) {
  for (int k = 0; k < 6; k++) { float a = k * TAU / 6; int x = cx + (int)(cos_(a) * 3), y = cy + (int)(sin_(a) * 3); circf(x, y, 2, LOTUS); pset(x, y, WHITE); }
  circf(cx, cy, 1, DUSK2); pset(cx, cy, MOON);
}
static void reeds(int x0, int y0, int n, u32 s) {
  for (int i = 0; i < n; i++) { int x = x0 + (int)(hash2(i, (i32)s) * 22) - 11, y = y0 + (int)(hash2((i32)s, i) * 16) - 8;
    blob(x + 1, y + 1, 2, INK, s + i); circf(x, y, 2, REED); pset(x - 1, y - 1, DUSK2); }
}
static int look_of_stage(int s) { s %= NSTAGE; return s < 2 ? 0 : s < 4 ? 1 : s < 6 ? 2 : 3; }
/* the pond, in four moods: sunset, dusk, moonlight, storm */
static void draw_backdrop(int mood) {
  static float dist[161];   /* one row: left and right of the middle are the same distance */
  for (int y = 0; y < SK_H; y++) {
   float dy = (float)(y - CY), rowNoise = mood == 0 && y < 150 ? fabs_(nz(y * 0.4f) * 0.4f) : 0;
   for (int k = 0; k <= 160; k++) dist[k] = hyp((float)k, dy);
   for (int x = 0; x < SK_W; x++) {
    float dx = (float)(x - CX), d = dist[x < CX ? CX - x : x - CX];
    int b = BAYER[(y & 3) * 4 + (x & 3)];
    float n2 = nz(x * 0.04f + y * 0.07f) * 0.5f + nz(y * 0.05f - x * 0.03f) * 0.5f;
    float v = 0.55f - d * (1 / 300.f) + n2 * 0.12f + (mood == 0 ? -dy * (1 / 600.f) : 0);
    int c = v > 0.5f ? (b < (int)((v - 0.5f) * 80) ? WLIGHT : WMID) : v > 0.25f ? (b < (int)((v - 0.25f) * 64) ? WMID : WDEEP) : (b < (int)(v * 60) ? WDEEP : (mood == 3 ? INK : WDEEP));
    /* reflections of the sky */
    if (mood == 0 && y < 150) { float s = 1.f - fabs_(dx + dy * 0.3f) * (1 / 60.f) - rowNoise; if (s > 0) { if (b < (int)(s * 14)) c = DUSK1; if (b < (int)(s * 7)) c = DUSK2; } }
    if (mood == 1) { float s = 0.4f - d * (1 / 260.f) + n2 * 0.2f; if (s > 0 && b < (int)(s * 30)) c = NSKY; }
    if (mood == 2) { float md = hyp(dx + 40, dy + 46); if (md < 13) c = md < 11 ? MOON : WHITE; else if (md < 30 && b < (int)((30 - md) / 30 * 8)) c = WSHINE;
      float s = 1.f - fabs_(dx + 40) / 10.f; if (s > 0 && dy > -30 && ((y >> 1) & 3) == 0 && b < (int)(s * 10)) c = WSHINE; }
    if (mood == 3 && hash2(x / 3, y / 3) < 0.004f) c = WSHINE;
    if ((mood == 1 || mood == 2) && hash2(x, y) < 0.0025f) c = mood == 1 ? WHITE : WSHINE;
    fb[y * SK_W + x] = (u8)c;
   }
  }
  /* the rim Skeet skates on: a faint dotted circle */
  for (int i = 0; i < 120; i++) { float a = i * TAU / 120; pset(CX + (int)(cos_(a) * RIM + 0.5f), CY + (int)(sin_(a) * RIM + 0.5f), i & 1 ? WLIGHT : WSHINE); }
  /* banks, reeds and lily pads around the outside */
  for (int y = 0; y < SK_H; y++) for (int x = 0; x < SK_W; x++) {
    /* noise is between -1 and 1, so only pixels near an edge or a corner can be bank */
    float edge = minf(minf((float)x, (float)(SK_W - 1 - x)) * 1.3f, (float)(SK_H - 1 - y));
    int kx = x < 160 ? x : 319 - x, ky = y < 120 ? y - 20 : 239 - y, near = kx * kx + ky * ky < 33 * 33;
    if (edge > 10 && !near) { if (x < 160) x = 319 - x - 1; continue; }   /* jump to the mirror pixel */
    if ((edge < 10 && edge + nz(x * 0.09f + y * 0.13f) * 5 < 4) || (near && hyp((float)kx, (float)ky) < 26 + nz(x * 0.2f + y * 0.1f) * 6))
      fb[y * SK_W + x] = (u8)(hash2(x, y) < 0.2f ? REED : MUD);
  }
  reeds(16, 34, 14, 3); reeds(304, 36, 12, 5); reeds(12, 224, 14, 7); reeds(306, 222, 16, 9); reeds(160, 236, 6, 11);
  static const i16 PADS[][4] = { { 40, 70, 11, 2 }, { 58, 50, 7, 4 }, { 278, 76, 12, 1 }, { 262, 192, 9, 3 }, { 288, 160, 7, 0 }, { 36, 180, 12, 5 }, { 58, 210, 7, 2 },
    { 236, 226, 8, 4 }, { 96, 228, 6, 1 }, { 300, 112, 6, 3 }, { 22, 126, 8, 0 }, { 246, 36, 6, 5 }, { 80, 30, 5, 2 } };
  for (int i = 0; i < 13; i++) lilypad(PADS[i][0], PADS[i][1], PADS[i][2], PADS[i][3] * 1.1f);
  lotus(44, 66); lotus(270, 196); lotus(30, 184);
  /* the mossy stone in the middle, under the willow twig */
  blob(CX + 1, CY + 2, 6, INK, 3); blob(CX, CY, 6, DGREY < 16 ? DGREY : WMID, 3);
  blob(CX, CY, 6, PADD, 3); blob(CX - 1, CY - 1, 4, PADM, 5); pset(CX - 2, CY - 3, PADL); pset(CX + 1, CY - 2, PADL);
  /* the top bar */
  rectf(0, 0, SK_W, 20, INK); hline(0, SK_W - 1, 19, WDEEP);
}
static void ensure_bg(void) { int m = scene == SC_PLAY || scene == SC_PAUSE || scene == SC_OVER ? look_of_stage(stage) : 0;
  if (bgFor != m) { draw_backdrop(m); bg_store(); bgFor = m; } bg_restore(); }
static u32 curMask;
static void draw_ring(const Ring *r) {
  curMask = r->mask; float r0 = r->r, r1 = r->r + RTH;
  if (r0 > RIM + 2) { ring_band(CX, CY, r0, minf(r1, RIM + 7), RIPD, curMask); return; }   /* fading as it leaves the rim */
  ring_band(CX, CY, r0, r1, RIPL, curMask);
  ring_band(CX, CY, r0, r0 + 1.2f, RIPD, curMask);
  ring_band(CX, CY, r1 - 1.2f, r1, FOAM, curMask);
}
static void draw_skeet(float a, float lift, int look, int blink) {
  float c = cos_(a), s = sin_(a), tx = -s, ty = c;    /* tangent: the way Skeet faces when moving clockwise */
  float x = CX + c * RIM, y = CY + s * RIM - lift;
  int sx = (int)(CX + c * RIM), sy = (int)(CY + s * RIM);
  if (lift > 0) ellf(sx + 1, sy + 2, 6, 3, INK);
  if (blink) return;
  /* six long legs; dimples where the feet press the water */
  static const float LEG[6][2] = { { 8, 6 }, { 8, -6 }, { 1, 11 }, { 1, -11 }, { -8, 9 }, { -8, -9 } };
  for (int k = 0; k < 6; k++) {
    float kx = x + tx * LEG[k][0] * 0.4f, ky = y + ty * LEG[k][0] * 0.4f;
    float fx = x + tx * LEG[k][0] + c * LEG[k][1], fy = y + ty * LEG[k][0] + s * LEG[k][1];
    line((int)kx, (int)ky, (int)fx, (int)fy, GREY);
    if (lift <= 0) { ello((int)fx, (int)fy, 2, 1, WSHINE); }
  }
  const u8 *col = LOOK_COL[look];
  for (int k = -5; k <= 6; k++) { float w = k > 3 ? 1.0f : k < -3 ? 1.0f : 1.8f;
    for (float q = -w; q <= w; q += 0.5f) pset((int)(x + tx * k + c * q + 0.5f), (int)(y + ty * k + s * q + 0.5f), k == 6 ? INK : col[0]); }
  for (int k = -3; k <= 3; k++) pset((int)(x + tx * k + 0.5f), (int)(y + ty * k + 0.5f), col[1]);
  pset((int)(x + tx * 5 + c * 1.2f + 0.5f), (int)(y + ty * 5 + s * 1.2f + 0.5f), WHITE); pset((int)(x + tx * 5 - c * 1.2f + 0.5f), (int)(y + ty * 5 - s * 1.2f + 0.5f), WHITE);
}
static void draw_firefly(void) {
  if (flyT <= 0) return;
  int x = (int)(CX + cos_(flyA) * RIM), y = (int)(CY + sin_(flyA) * RIM);
  int on = SV.lowfx || flyT > 1.5f || (((int)(flyT * 8)) & 1);
  if (!on) { pset(x, y, BUGD); return; }
  int f = SV.lowfx ? 0 : ((int)(T * 6)) & 1;
  if (f) { pset(x - 4, y, YEL); pset(x + 4, y, YEL); pset(x, y - 4, YEL); pset(x, y + 4, YEL); pset(x - 3, y - 3, ORA); pset(x + 3, y + 3, ORA); pset(x + 3, y - 3, ORA); pset(x - 3, y + 3, ORA); }
  circf(x, y, 2, YEL); circf(x, y, 1, YELL); pset(x - 2, y - 3, BUGD); pset(x + 2, y - 3, BUGD); pset(x - 1, y - 2, BUGD); pset(x + 1, y - 2, BUGD);
}
static void icon_petal(int x, int y, int on) { static const char *P = ".aa." "abba" "abba" ".aa."; spr(x, y, 4, 4, P, on ? "a\x0c" "b\x0d" : "a\x1a" "b\x19", 0); }
static void draw_hud(void) {
  char b[24]; b[0] = 0; sputu(b, shown_score()); text(6, 5, b, WHITE, 1);
  b[0] = 0; sdur(b, run_tenths()); textc(150, 5, b, RIPL, 1, 0);
  for (int i = 0; i < MAXHP; i++) icon_petal(212 + i * 7, 7, i < hp);
  for (int i = 0; i < MAXHOP; i++) { int x = 240 + i * 11; rectf(x, 5, 9, 9, i < hops ? GREEN : DGREY); recto(x, 5, 9, 9, i < hops ? PADL : WDEEP); if (i < hops) { pset(x + 4, 7, WHITE); pset(x + 3, 9, WHITE); pset(x + 5, 9, WHITE); } }
  for (int i = 0; i < 3; i++) { int x = 278 + i * 8; circf(x + 3, 9, 2, i < glow ? YEL : DGREY); if (i < glow) pset(x + 3, 9, YELL); }
}
static void draw_drop(void) {
  if (dropT > 0 && !SV.lowfx) { int h = (int)(dropT * 60); pset(CX, CY - 8 - h, FOAM); pset(CX, CY - 7 - h, RIPL); pset(CX, CY - 6 - h, RIPL); }
  if (splashT > 0) { pset(CX - 3, CY - 5, FOAM); pset(CX + 3, CY - 5, FOAM); pset(CX, CY - 8, FOAM); }
}
static void draw_play_field(void) {
  ensure_bg();
  for (int i = 0; i < MAXR; i++) if (RG[i].on) draw_ring(&RG[i]);
  draw_drop();
  draw_firefly();
  int blink = (hurtT > 0 && outT < 0 && ((int)(hurtT * 12) & 1));
  float lift = hopT > 0 ? sin_(PI * (1 - hopT / 0.55f)) * 9 : 0;
  if (outT >= 0) { int x = (int)(CX + cos_(pa) * RIM), y = (int)(CY + sin_(pa) * RIM); circf(x, y, (int)((1.4f - outT) * 6) % 8 + 1, RIPL); if (outT > 0.8f) draw_skeet(pa, 0, SV.look, 0); }
  else draw_skeet(pa, lift, SV.look, blink);
  for (int i = 0; i < MAXFX; i++) if (FX[i].on) { pset((int)FX[i].x, (int)FX[i].y, FX[i].c); pset((int)FX[i].x + 1, (int)FX[i].y, FX[i].c); }
  for (int i = 0; i < 6; i++) if (POPS[i].on) textc((int)POPS[i].x, (int)POPS[i].y - 5, POPS[i].s, POPS[i].c, 1, 1);
  draw_hud();
  if (bannerT > 0) textc(160, 52, bannerBuf, WHITE, 2, 1);
  if (tipT > 0 && tipText) { int w = tw(tipText, 1) + 12; panel(160 - w / 2, 216, w, 18, INK, RIPD, INK); textc(160, 220, tipText, YELL, 1, 0); }
}

/* ================= menus ================= */
static void menu(int x, int y, int w, const char *const *items, int n, int cur) {
  for (int i = 0; i < n; i++) {
    int yy = y + i * 14;
    if (i == cur) { rectf(x + 4, yy - 2, w - 8, 14, RIPD); recto(x + 4, yy - 2, w - 8, 14, RIPL); }
    textc(x + w / 2, yy, items[i], i == cur ? WHITE : RIPL, 1, i == cur);
  }
}
static int nav_step(int wh) { menuAcc += wh; int n = menuAcc / 3; menuAcc -= n * 3; return n; }
static char mi[5][28];
static void draw_title(void) {
  ensure_bg();
  draw_skeet(T * 0.6f, 0, SV.look, 0);
  textc(160, 30, "SKIMRING", YELL, 2, 1);
  textc(160, 56, "SLIP THROUGH THE RIPPLES", DUSK2, 1, 1);
  mi[0][0] = 0; scat(mi[0], "PLAY");
  mi[1][0] = 0; scat(mi[1], "START: "); scat(mi[1], STAGE_NAME[start_stage(SV.startSel)]);
  mi[2][0] = 0; scat(mi[2], "SKEET: "); scat(mi[2], LOOK_NAME[SV.look]);
  mi[3][0] = 0; scat(mi[3], "HOW TO PLAY");
  mi[4][0] = 0; scat(mi[4], SV.mute ? "SOUND: OFF" : "SOUND: ON");
  const char *it[5]; for (int i = 0; i < 5; i++) it[i] = mi[i];
  panel(76, 92, 168, 80, INK, RIPD, WDEEP);
  menu(76, 98, 168, it, 5, sel);
  char b[40]; b[0] = 0;
  if (SV.best) { scat(b, "BEST "); sputu(b, SV.best); scat(b, "  LONGEST "); sdur(b, (float)SV.bestTime); } else scat(b, "SPIN TO PICK, PRESS TO GO");
  text(6, 5, b, RIPL, 1);
  int nx = -1; for (int i = 1; i < NLOOK; i++) if (!look_open(i)) { nx = i; break; }
  if (nx > 0) { b[0] = 0; scat(b, "NEW LOOK IN "); sputu(b, LOOK_AT[nx] - SV.flies); scat(b, " FIREFLIES"); textc(160, 180, b, WHITE, 1, 1); }
}
static void title_update(u32 pr, int wh) {
  int s = nav_step(wh); if (s) { sel = (sel + s % 5 + 5) % 5; snd(1); }
  if (pr & (SK_CENTER | SK_PLAY)) {
    switch (sel) {
      case 0: start_run(start_stage(SV.startSel)); return;
      case 1: SV.startSel = (u8)((SV.startSel + 1) % nstarts()); dirty = 1; snd(1); break;
      case 2: { int k = SV.look; do k = (k + 1) % NLOOK; while (!look_open(k)); SV.look = (u8)k; dirty = 1; snd(1); } break;
      case 3: scene = SC_HELP; helpPage = 0; snd(1); break;
      case 4: SV.mute = !SV.mute; muted = SV.mute; dirty = 1; snd(1); break;
    }
  }
}
static void draw_help(void) {
  ensure_bg();
  panel(14, 26, 292, 204, INK, RIPD, WDEEP);
  if (helpPage == 0) {
    textc(160, 34, "HOW TO PLAY", YELL, 1, 1);
    int y = textw(26, 54, "SKEET SKATES ROUND THE RIM OF THE POND. SPIN THE WHEEL TO SLIDE: ONE TURN OF THE WHEEL IS ONE LAP.", WHITE, 34);
    y = textw(26, y + 8, "RIPPLES SPREAD FROM THE MIDDLE. MEET EACH ONE WHERE IT HAS A GAP. THREE BUMPS AND YOUR RUN IS OVER.", WHITE, 34);
    textw(26, y + 8, "<< PAUSES.", WHITE, 34);
  } else {
    textc(160, 34, "FIREFLIES AND HOPS", YELL, 1, 1);
    int y = textw(26, 54, "FIREFLIES LAND ON THE RIM NOW AND THEN. SLIDE OVER ONE TO CATCH IT. THREE MAKE A HOP.", WHITE, 34);
    y = textw(26, y + 8, "PRESS THE CENTRE OR PLAY TO HOP OVER ONE RIPPLE. YOU CAN HOLD THREE HOPS.", WHITE, 34);
    textw(26, y + 8, "EVERY 20 SECONDS THE POND CHANGES AND THE RIPPLES COME FASTER.", RIPL, 34);
  }
  textc(160, 214, helpPage == 0 ? "PRESS FOR MORE" : "PRESS TO GO BACK", YEL, 1, 0);
}
static void help_update(u32 pr) {
  if (pr & (SK_CENTER | SK_PLAY)) { if (++helpPage > 1) { scene = SC_TITLE; sel = 3; } snd(1); }
  if (pr & SK_LEFT) { scene = SC_TITLE; sel = 3; snd(1); }
}
static void draw_pause(void) {
  draw_play_field();
  static const char *it[3] = { "RESUME", "RESTART", "QUIT TO TITLE" };
  panel(92, 84, 136, 78, INK, RIPD, WDEEP); textc(160, 92, "PAUSED", YELL, 1, 1); menu(92, 112, 136, it, 3, sel);
}
static void pause_update(u32 pr, int wh) {
  int s = nav_step(wh); if (s) { sel = (sel + s % 3 + 3) % 3; snd(1); }
  if (pr & SK_LEFT) { scene = SC_PLAY; snd(1); return; }
  if (pr & (SK_CENTER | SK_PLAY)) { snd(1); if (sel == 0) scene = SC_PLAY; else if (sel == 1) start_run(start_stage(SV.startSel)); else { scene = SC_TITLE; sel = 0; } }
}
static void draw_over(void) {
  draw_play_field();
  panel(56, 44, 208, 168, INK, RIPD, WDEEP);
  textc(160, 52, "SPLASH! SKEET IS SOAKED", DUSK2, 1, 1);
  char b[40]; b[0] = 0; sputu(b, shown_score()); textc(160, 70, b, WHITE, 2, 1);
  if (newBest) textc(160, 98, "NEW BEST!", YEL, 1, 1); else { b[0] = 0; scat(b, "BEST "); sputu(b, SV.best); textc(160, 98, b, RIPL, 1, 0); }
  b[0] = 0; sdur(b, run_tenths()); scat(b, newTime ? "  LONGEST YET" : ""); scat(b, "   "); textc(160, 114, b, WHITE, 1, 0);
  b[0] = 0; scat(b, "RINGS "); sputi(b, ringsRun, 0); scat(b, "  FIREFLIES "); sputi(b, fliesRun, 0); textc(160, 128, b, WHITE, 1, 0);
  int y = 144;
  if (unlockLook > 0) { b[0] = 0; scat(b, "NEW LOOK: "); scat(b, LOOK_NAME[unlockLook]); textc(160, y, b, GREEN, 1, 1); y += 12; }
  if (unlockStart > 0) { b[0] = 0; scat(b, "NEW START: "); scat(b, STAGE_NAME[unlockStart]); textc(160, y, b, GREEN, 1, 1); }
  static const char *it[2] = { "PLAY AGAIN", "TITLE" };
  if (overT > 0.6f) menu(56, 176, 208, it, 2, sel);
}
static void over_update(u32 pr, int wh, float dt) {
  overT += dt;
  for (int i = 0; i < MAXFX; i++) if (FX[i].on) { FX[i].t += dt; if (FX[i].t > FX[i].life) FX[i].on = 0; }
  for (int i = 0; i < 6; i++) POPS[i].on = 0;
  if (overT < 0.6f) return;
  int s = nav_step(wh); if (s) { sel = (sel + s % 2 + 2) % 2; snd(1); }
  if (pr & (SK_CENTER | SK_PLAY)) { snd(1); if (sel == 0) start_run(start_stage(SV.startSel)); else { scene = SC_TITLE; sel = 0; } }
  if (pr & SK_LEFT) { scene = SC_TITLE; sel = 0; snd(1); }
}

/* ================= hooks for the shared API ================= */
static void game_init(void) { scene = SC_TITLE; sel = 0; menuAcc = 0; T = 0; pa = pTarget = -PI * 0.5f; bgFor = -1; stage = 0; fix_save(); }
static void game_tick(u32 pr, u32 held, int wh, float dt) {
  (void)held; T += dt;
  switch (scene) {
    case SC_TITLE: title_update(pr, wh); break;
    case SC_PLAY: play_update(pr, wh, dt); break;
    case SC_PAUSE: pause_update(pr, wh); break;
    case SC_OVER: over_update(pr, wh, dt); break;
    case SC_HELP: help_update(pr); break;
  }
  switch (scene) {
    case SC_TITLE: draw_title(); break;
    case SC_PLAY: draw_play_field(); break;
    case SC_PAUSE: draw_pause(); break;
    case SC_OVER: draw_over(); break;
    case SC_HELP: draw_help(); break;
  }
}
static int game_music(void) { return scene == SC_PLAY || scene == SC_PAUSE ? 2 + look_of_stage(stage) : scene == SC_OVER ? 0 : 1; }

/* ================= desktop test hooks ================= */
#ifdef SK_TEST
int skt_scene(void) { return scene; }
int skt_stage(void) { return stage; }
int skt_hp(void) { return hp; }
u32 skt_score(void) { return shown_score(); }
float skt_time(void) { return rt; }
int skt_rings(void) { return ringsRun; }
void skt_start(int s) { start_run(s); }
void skt_scene_set(int s) { scene = s; sel = 0; }
/* autopilot: heads for the nearest gap of the next ring to reach the rim, and the firefly when it is safe */
int skt_bot(int maxTicks, float noiseDeg, int *wantHop) {
  float bestT = 1e9f; int bi = -1;
  for (int i = 0; i < MAXR; i++) if (RG[i].on && !RG[i].passed && RG[i].r <= RIM + 3) { float t = (RIM - 3 - RG[i].r - RTH) / RG[i].v; if (t > -0.2f && t < bestT) { bestT = t; bi = i; } }
  float goal = pTarget;
  *wantHop = 0;
  if (bi >= 0) {
    u32 m = RG[bi].mask; float g = gap_center_angle(m, pa);
    int open = !solid_at(m, pa) && !solid_at(m, pa - PHALF * 2) && !solid_at(m, pa + PHALF * 2);
    goal = open ? pa : g;
    if (bestT < 0.08f && !open && hops > 0 && fabs_(angdiff(g, pa)) > 0.3f) *wantHop = 1;
    if (open && flyT > 0 && bestT > 1.0f) goal = flyA;
  } else if (flyT > 0) goal = flyA;
  goal += noiseDeg * D2R * (rnd() * 2 - 1);
  float d = angdiff(goal, wrap(pTarget)); int t = (int)(d / TICK_ANG + (d > 0 ? 0.5f : -0.5f));
  if (t > maxTicks) t = maxTicks; if (t < -maxTicks) t = -maxTicks;
  return t;
}
#endif

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0;
void sk_init(uint32_t seed) {
  rs = seed | 1u; fresh_save(); grs = seed * 2654435761u | 1u;
  for (int i = 0; i < 32; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
  game_init();
}
void sk_wheel(int ticks) { wheelAcc += ticks; }
void sk_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0;
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  muted = SV.mute;
  game_tick(pr, btn, wh, dt);
}
const uint8_t *sk_framebuffer(void) { return fb; }
#define DTILE 16
#define TCX (SK_W / DTILE)
#define TCY (SK_H / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
void sk_force_full(void) { tilesValid = 0; }
void sk_set_lowfx(int on) { SV.lowfx = (u8)on; dirty = 1; }
int sk_dirty_rects(SkRect *out, int max) {
  int n = 0, full = !tilesValid;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * SK_W + tx * DTILE;
      for (int r = 0; r < DTILE; r++, p += SK_W) for (int q = 0; q < 16; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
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
  if (full == 2 || (full && max > 0)) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = SK_W; out[0].h = SK_H; return 1; }
  return n;
}
const uint32_t *sk_palette(void) { return PAL; }
const uint16_t *sk_palette565(void) { return PAL565; }
uint8_t *sk_save_data(void) { return (uint8_t *)&SV; }
uint32_t sk_save_size(void) { return sizeof SV; }
int sk_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int sk_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV); fix_save(); game_init(); return 1;
}
int sk_music(void) { return game_music(); }

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  RG__p = (void *)(memory + at); at += (sizeof *RG__p + 15) & ~15u;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  FX__p = (void *)(memory + at); at += (sizeof *FX__p + 15) & ~15u;
  bgc__p = (void *)(memory + at); at += (sizeof *bgc__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  *(void **)&scr = (void *)fb;
  nzSin__p = (void *)(memory + at); at += (sizeof *nzSin__p + 15) & ~15u; nzReady = 0;
  ringLut__p = (void *)(memory + at); at += (sizeof *ringLut__p + 15) & ~15u;
  return at;
}
