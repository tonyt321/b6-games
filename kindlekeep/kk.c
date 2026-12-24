/* Kindlekeep engine. See kk.h. Plain C99, single file, no libc, no heap. */
#include "kk.h"
#ifdef KK_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);

#if defined(KK_FREESTANDING)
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
  0x0a0c14, 0x121a33, 0x2b3a63, 0x4c6a9e, 0x8fb0d8, 0xdfeaf6, 0x0f2a24, 0x1d4a3a,
  0x2f6e52, 0x3a3540, 0x6a6270, 0x9e94a0, 0x3a2418, 0xf0c8a8, 0xb88a7a, 0xf6f4ea,
  0xd23a2a, 0xf08a24, 0xffd24a, 0xfff4b0, 0x3f8fc8, 0xa8e6ff, 0x5aa0ff, 0x7a3e1c,
  0xc06a2c, 0xf0a860, 0xe8b830, 0x8a5ad0, 0xff8ab0, 0x5ad06a, 0x8890a0, 0x40465a };
enum { INK, NIGHT, SNOWD, SNOWM, SNOWL, SNOWW, PINED, PINEM, PINEL, STONED, STONEM, STONEL, BARK, GLOWL, GLOWM, WHITE,
  RED, ORA, YEL, YELL, ICED, ICEL, DROPC, COPD, COPM, COPL, GOLD, PURP, PINK, GREEN, GREY, DGREY };
static u16 PAL565[32];
static u8 (*fb__p)[KK_W * KK_H];
#define fb (*fb__p)

typedef struct { u8 *px; int w, h; } Surf;
static Surf scr = { 0, KK_W, KK_H };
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
    if (x > -CW * sc && x < KK_W) { const u8 *g = MED[glyph(*s)];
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
static u8 (*bgc__p)[KK_W * KK_H / 2];
#define bgc (*bgc__p)

static void bg_store(void) { for (int i = 0; i < KK_W * KK_H; i += 2) bgc[i >> 1] = (u8)((fb[i] & 15) | ((fb[i + 1] & 15) << 4)); }
static void bg_restore(void) {
  u32 *d = (u32 *)fb; const u8 *s = bgc;
  for (int i = 0; i < KK_W * KK_H / 4; i++, s += 2) d[i] = (u32)(s[0] & 15) | ((u32)(s[0] >> 4) << 8) | ((u32)(s[1] & 15) << 16) | ((u32)(s[1] >> 4) << 24);
}
/* sprites from strings: '.' clear, otherwise a key looked up in map (pairs of key char, palette index) */
static void spr(int x, int y, int w, int h, const char *s, const char *map, int flip) {
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
    char ch = s[j * w + (flip ? w - 1 - i : i)]; if (ch == '.') continue;
    for (const char *m = map; m[0]; m += 2) if (m[0] == ch) { pset(x + i, y + j, (u8)m[1]); break; }
  }
}
/* filled ring band between r0 and r1 (pixels), only where solid(angle) says so; angle 0 = right, clockwise (screen y down) */
typedef int (*AngleFn)(float a, void *u);
static void ring_band(int cx, int cy, float r0, float r1, int c, AngleFn solid, void *u) {
  if (r1 < 0.5f) return; if (r0 < 0) r0 = 0;
  int R = (int)(r1 + 1.5f);
  float r0s = r0 * r0, r1s = r1 * r1;
  for (int dy = -R; dy <= R; dy++) {
    int y = cy + dy; if ((unsigned)y >= KK_H) continue;
    float yy = (float)dy * dy; if (yy > r1s) continue;
    float xo = sqrt_(r1s - yy), xi = yy < r0s ? sqrt_(r0s - yy) : -1;
    int a0 = (int)(xo + 0.5f), b0 = xi < 0 ? -1 : (int)(xi + 0.5f);
    for (int side = 0; side < 2; side++) {
      int from = side ? b0 + 1 : -a0, to = side ? a0 : -(b0 + 1);
      if (b0 < 0) { if (side) continue; from = -a0; to = a0; }
      for (int dx = from; dx <= to; dx++) {
        int x = cx + dx; if ((unsigned)x >= KK_W) continue;
        if (solid && !solid(atan2_((float)dy, (float)dx), u)) continue;
        fb[y * KK_W + x] = (u8)c;
      }
    }
  }
}
static void panel(int x, int y, int w, int h, int fill, int edge, int edge2) { rectf(x + 3, y + 3, w, h, INK); rectf(x, y, w, h, fill); recto(x, y, w, h, edge); recto(x + 1, y + 1, w - 2, h - 2, edge2); }
static float angdiff(float a, float b) { return wrap(a - b); }

/* ================= sound queue ================= */
static int sndq[16], sndh = 0, sndt = 0, muted = 0;
static void snd(int s) { int n = (sndt + 1) & 15; if (n == sndh) return; sndq[sndt] = s; sndt = n; }
int kk_next_sound(void) { if (sndh == sndt) return 0; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return muted ? 0 : s; }

/* ================= the game: Kindlekeep ================= */
/* The last ember of a winter hearth sits in a ring of stones in a snowy clearing. Rain, snow, ice and hail
 * fly in from every side. Spin the wheel to swing Wick, a curved copper hearth guard, around the ember and
 * block them. Golden sparks feed the ember: let those through. Four sparks charge a Flare that clears the sky. */
#define CX 160
#define CY 130
#define SH_IN 30.f
#define SH_OUT 36.f
#define SH_HIT 37.f
#define SH_HALF (30.f * D2R)
#define SH_SPEED 14.f       /* fastest the guard turns, radians per second */
#define CORE_R 11.f
#define TICK_ANG (TAU / KK_WHEEL_TICKS)
#define MAXP 40
#define MAXQ 48
#define MAXFX 64
#define NLOOK 6
#define MAXHP 3
#define FLARE_NEED 4

#define MAGIC 0x4b4b4550u  /* "KKEP" */
#define VER 1
typedef struct {
  u32 magic; u16 ver; u8 mute, lowfx;
  u8 look, startSel, tips, pad;
  u32 best; u16 bestWave, maxWave;
  u32 blocks, runs, sparks, playSec;
} Save;
static Save SV;
static int dirty = 0;
static u32 grs = 1;
static u32 grng(void) { u32 x = grs ? grs : 1; x ^= x << 13; x ^= x >> 17; x ^= x << 5; grs = x; return x; }
static float gr01(void) { return (grng() >> 8) * (1.f / 16777216.f); }
static int grand(int n) { return n > 0 ? (int)((grng() >> 8) % (u32)n) : 0; }
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.maxWave = 1; }

static const char *LOOK_NAME[NLOOK] = { "COPPER", "BIRCH", "HOLLY", "FROST", "GOLD", "STARFIRE" };
static const u16 LOOK_AT[NLOOK] = { 0, 120, 350, 700, 1200, 2000 };   /* lifetime blocks */
static const u8 LOOK_COL[NLOOK][3] = { { COPD, COPM, COPL }, { GREY, SNOWW, WHITE }, { PINEM, GREEN, RED }, { ICED, ICEL, WHITE },
  { COPM, GOLD, YELL }, { PURP, PINK, YELL } };
static int look_open(int i) { return SV.blocks >= LOOK_AT[i]; }
static int start_wave(int sel) { return 1 + sel * 5; }
static int nstarts(void) { int n = 1 + (SV.maxWave - 1) / 5; return n > 8 ? 8 : n; }
static void fix_save(void) {
  if (SV.look >= NLOOK || !look_open(SV.look)) SV.look = 0;
  if (SV.maxWave < 1) SV.maxWave = 1; if (SV.maxWave > 999) SV.maxWave = 999;
  if (SV.startSel >= nstarts()) SV.startSel = 0;
  if (SV.best > 99999999u) SV.best = 0; if (SV.bestWave > 999) SV.bestWave = 0;
}

/* ---------- state (not saved) ---------- */
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER, SC_HELP };
enum { K_DROP, K_FLAKE, K_SHARD, K_HAIL, K_SPARK };
typedef struct { float r, v, aEnd, amp, curve, back; u8 kind, hp, on, pad; } Proj;
typedef struct { float t, aEnd, v, amp, curve; u8 kind, on; } Pend;
typedef struct { float x, y, vx, vy, t, life; u8 c, on; } Fx;
typedef struct { float x, y, t; char s[12]; u8 c, on; } Pop;
static Proj (*P__p)[MAXP];
#define P (*P__p)
 static Pend (*Q__p)[MAXQ];
#define Q (*Q__p)
 static Fx (*FX__p)[MAXFX];
#define FX (*FX__p)
 static Pop POPS[6];
static int scene, sel, menuAcc, helpPage;
static float T, pt;               /* total time, time in this wave */
static int wheelPos; static float shAng, shTarget;
static int wave, hp, charge, streak, spawnLeft, waveBlocks, runBlocks, newBest, unlockLook, unlockStart;
static u32 score;
static float cursor, prevArr, prevAng, bannerT, overT, hurtT, flareR, outT, secAcc, tipT;
static const char *banner1, *banner2; static char bannerBuf[24];
static const char *tipText;
static int bgFor = -1;            /* which backdrop is in the cache */

static void popup(float x, float y, const char *s, int c) {
  for (int i = 0; i < 6; i++) if (!POPS[i].on) { Pop *p = &POPS[i]; p->on = 1; p->x = x; p->y = y; p->t = 0; p->c = (u8)c; p->s[0] = 0; scat(p->s, s); return; }
}
static void burst(float x, float y, int n, int c1, int c2, float spd) {
  for (int k = 0; k < n; k++) for (int i = 0; i < MAXFX; i++) if (!FX[i].on) {
    Fx *f = &FX[i]; float a = gr01() * TAU, s = spd * (0.4f + 0.6f * gr01());
    f->on = 1; f->x = x; f->y = y; f->vx = cos_(a) * s; f->vy = sin_(a) * s; f->t = 0; f->life = 0.25f + 0.2f * gr01(); f->c = (u8)(k & 1 ? c2 : c1); break;
  }
}

/* ---------- spawning: every projectile is planned by where and when it reaches the guard ---------- */
static float edge_dist(float a) {
  float c = cos_(a), s = sin_(a), t = 1e9f;
  if (c > 0.001f) t = minf(t, (316.f - CX) / c); if (c < -0.001f) t = minf(t, (4.f - CX) / c);
  if (s > 0.001f) t = minf(t, (236.f - CY) / s); if (s < -0.001f) t = minf(t, (24.f - CY) / s);
  return t;
}
static float p_angle(const Proj *p) { float d = p->r - SH_HIT; return p->aEnd + p->amp * sin_(d * 0.045f) + p->curve * d * 0.01f; }
static float speed_mul(void) { float m = 1.f + 0.045f * (wave - 1); return m > 2.1f ? 2.1f : m; }
static float base_speed(int k) { static const float V[5] = { 50, 40, 98, 44, 46 }; return V[k] * speed_mul(); }
static void plan(int kind, float aEnd, float gap) {
  int slot = -1; for (int i = 0; i < MAXQ; i++) if (!Q[i].on) { slot = i; break; } if (slot < 0) return;
  Pend *q = &Q[slot]; q->on = 1; q->kind = (u8)kind; q->aEnd = wrap(aEnd); q->v = base_speed(kind);
  q->amp = kind == K_FLAKE ? (0.25f + 0.2f * gr01()) * (grand(2) ? 1 : -1) : 0;
  q->curve = (wave >= 7 && kind != K_SPARK && grand(3) == 0) ? (0.5f + 0.4f * gr01()) * (grand(2) ? 1 : -1) : 0;
  float travel = (edge_dist(q->aEnd) - SH_HIT) / q->v;   /* the start point is found below, close enough */
  float need = fabs_(angdiff(q->aEnd, prevAng)) / 6.f + 0.2f;
  float arr = maxf(cursor + gap, maxf(pt + travel + 0.05f, prevArr + need));
  q->t = arr - travel; cursor = arr; prevArr = arr; prevAng = q->aEnd; spawnLeft--;
}
static int pick_kind(void) {
  int r = grand(100);
  if (wave >= 3 && r < 14) return K_SPARK;
  if (wave >= 5 && r < 26) return K_HAIL;
  if (wave >= 4 && r < 42) return K_SHARD;
  if (wave >= 2 && r < 62) return K_FLAKE;
  return K_DROP;
}
static void plan_group(void) {
  float gap = maxf(0.42f, 1.6f * exp_(-0.085f * (wave - 1)));
  float a = gr01() * TAU;
  int pat = grand(wave < 2 ? 1 : wave < 3 ? 2 : wave < 4 ? 3 : wave < 6 ? 4 : wave < 8 ? 5 : 6);
  int k = pick_kind();
  switch (pat) {
    case 0: plan(k, a, gap); break;                                                   /* one */
    case 1: plan(k, a, gap); plan(pick_kind(), a + PI, 0); break;                      /* two, opposite sides */
    case 2: for (int i = 0; i < 3; i++) plan(k == K_SPARK ? K_DROP : k, a, i ? 0.25f : gap); break; /* a stream from one side */
    case 3: plan(k, a, gap); plan(pick_kind(), a + 0.55f, 0); plan(pick_kind(), a - 0.55f, 0); break; /* a fan */
    case 4: { int d = grand(2) ? 1 : -1; for (int i = 0; i < 5; i++) plan(i == 2 ? pick_kind() : K_DROP, a + d * i * 0.5f, i ? 0.12f : gap); } break; /* a sweep */
    default: for (int i = 0; i < 4; i++) plan(i ? pick_kind() : k, a + i * PI * 0.5f, i ? 0 : gap); break; /* four sides */
  }
}
static int wave_size(int w) { int n = 8 + 3 * w; return n > 60 ? 60 : n; }
static void begin_wave(void) {
  pt = 0; cursor = 1.2f; prevArr = 0; prevAng = shAng; spawnLeft = wave_size(wave); waveBlocks = 0;
  bannerBuf[0] = 0; scat(bannerBuf, "WAVE "); sputi(bannerBuf, wave, 0); banner1 = bannerBuf; banner2 = 0; bannerT = 1.6f;
  if (wave > SV.maxWave) { SV.maxWave = (u16)wave; dirty = 1; if ((wave - 1) % 5 == 0 && nstarts() <= 8) unlockStart = wave; }
  tipText = 0;
  if (wave == 3 && !(SV.tips & 1)) { tipText = "GOLD SPARKS FEED THE EMBER. LET THEM IN!"; tipT = 5; SV.tips |= 1; dirty = 1; }
  else if (wave == 5 && !(SV.tips & 2)) { tipText = "HAILSTONES TAKE TWO BLOCKS"; tipT = 4; SV.tips |= 2; dirty = 1; }
  snd(4);
}
static void start_run(int fromWave) {
  memset(P, 0, sizeof P); memset(Q, 0, sizeof Q); memset(FX, 0, sizeof FX); memset(POPS, 0, sizeof POPS);
  wave = fromWave; hp = MAXHP; charge = 0; streak = 0; score = 0; runBlocks = 0; newBest = 0; unlockLook = -1; unlockStart = 0;
  hurtT = 0; flareR = -1; outT = -1; overT = 0; shTarget = shAng; tipT = 0;
  SV.runs++; dirty = 1; scene = SC_PLAY; begin_wave();
  if (fromWave == 1 && !(SV.tips & 4)) { tipText = "SPIN THE WHEEL TO SWING THE GUARD"; tipT = 4; SV.tips |= 4; }
}
static void end_run(void) {
  scene = SC_OVER; sel = 0; overT = 0;
  if (score > SV.best) { SV.best = score; newBest = 1; }
  if (wave > SV.bestWave) SV.bestWave = (u16)wave;
  dirty = 1; snd(newBest ? 12 : 11);
}

/* ---------- play update ---------- */
static void add_score(u32 v, float x, float y, int c) { score += v; char b[12]; b[0] = 0; scat(b, "+"); sputi(b, (i32)v, 0); popup(x, y, b, c); }
static int mult(void) { int m = 1 + streak / 10; return m > 5 ? 5 : m; }
static void blocked(Proj *p, float x, float y) {
  if (p->kind == K_SPARK) { burst(x, y, 4, GOLD, YEL, 40); p->on = 0; streak = 0; snd(5); popup(x, y, "LOST", GREY); return; }
  if (p->kind == K_HAIL && p->hp > 1) { p->hp--; p->back = 0.4f; burst(x, y, 3, WHITE, GREY, 50); snd(3); return; }
  streak++; runBlocks++; waveBlocks++; SV.blocks++;
  for (int i = NLOOK - 1; i > 0; i--) if (SV.blocks == LOOK_AT[i]) unlockLook = i;
  int c1 = p->kind == K_DROP ? DROPC : p->kind == K_SHARD ? ICEL : WHITE, c2 = p->kind == K_DROP ? ICEL : p->kind == K_SHARD ? ICED : SNOWL;
  burst(x, y, 5, c1, c2, 60); add_score(10u * (u32)mult() + (p->kind == K_SHARD ? 5 : p->kind == K_HAIL ? 10 : 0), x, y - 6, YELL);
  p->on = 0; snd(2);
}
static void core_hit(Proj *p) {
  p->on = 0;
  if (p->kind == K_SPARK) {
    SV.sparks++; add_score(25, CX, CY - 22, GOLD); burst(CX, CY, 6, YEL, YELL, 50);
    if (charge < FLARE_NEED) { charge++; snd(charge == FLARE_NEED ? 13 : 6); } else snd(6);
    return;
  }
  streak = 0; hurtT = 0.5f; burst(CX, CY, 8, p->kind == K_DROP ? DROPC : WHITE, GREY, 70);
  if (--hp <= 0) { hp = 0; outT = 1.6f; snd(11); } else snd(7);
}
static void fire_flare(void) {
  if (charge < FLARE_NEED || flareR >= 0) { snd(10); return; }
  charge = 0; flareR = 14; snd(8);
}
static void play_update(u32 pr, int wh, float dt) {
  pt += dt; secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playSec++; }
  if (pr & KK_LEFT) { scene = SC_PAUSE; sel = 0; snd(1); return; }
  /* the wheel sets where the guard points: one full turn of the wheel is one full turn of the guard */
  shTarget += wh * TICK_ANG;
  float d = shTarget - shAng, mx = SH_SPEED * dt;
  if (d > mx) d = mx; if (d < -mx) d = -mx; shAng += d;
  if (shAng > 40 || shAng < -40) { float w = wrap(shAng); shTarget += w - shAng; shAng = w; }
  if (outT >= 0) { outT -= dt; if (outT < 0) { end_run(); return; } }
  if (outT < 0 && scene == SC_PLAY) {
    if ((pr & (KK_CENTER | KK_PLAY))) fire_flare();
    if (bannerT > 0) bannerT -= dt;
    if (tipT > 0) tipT -= dt;
    /* new projectiles */
    while (spawnLeft > 0) { int pending = 0; for (int i = 0; i < MAXQ; i++) pending += Q[i].on; if (pending > 6) break; plan_group(); }
    for (int i = 0; i < MAXQ; i++) if (Q[i].on && Q[i].t <= pt) {
      for (int j = 0; j < MAXP; j++) if (!P[j].on) { Proj *p = &P[j]; memset(p, 0, sizeof *p); p->on = 1; p->kind = Q[i].kind; p->aEnd = Q[i].aEnd; p->v = Q[i].v; p->amp = Q[i].amp; p->curve = Q[i].curve;
        p->hp = p->kind == K_HAIL ? 2 : 1; p->r = edge_dist(Q[i].aEnd); break; }
      Q[i].on = 0;
    }
    float sa = wrap(shAng);
    for (int i = 0; i < MAXP; i++) if (P[i].on) {
      Proj *p = &P[i]; float r0 = p->r;
      if (p->back > 0) { p->back -= dt; p->r += 70 * dt; continue; }
      p->r -= p->v * dt;
      if (r0 > SH_HIT && p->r <= SH_HIT) {
        float a = p_angle(p);
        if (fabs_(angdiff(a, sa)) <= SH_HALF + 4 * D2R) { blocked(p, CX + cos_(a) * SH_HIT, CY + sin_(a) * SH_HIT); continue; }
      }
      if (p->r <= CORE_R) core_hit(p);
    }
    /* flare */
    if (flareR >= 0) {
      flareR += 300 * dt;
      for (int i = 0; i < MAXP; i++) if (P[i].on && P[i].r <= flareR && P[i].kind != K_SPARK) { float a = p_angle(&P[i]); float x = CX + cos_(a) * P[i].r, y = CY + sin_(a) * P[i].r;
        burst(x, y, 3, YEL, ORA, 50); score += 5; P[i].on = 0; }
      if (flareR > 220) flareR = -1;
    }
    if (hurtT > 0) hurtT -= dt;
    /* wave done? */
    int alive = 0; for (int i = 0; i < MAXP; i++) alive += P[i].on; for (int i = 0; i < MAXQ; i++) alive += Q[i].on;
    if (!alive && spawnLeft <= 0) {
      u32 bonus = (u32)(50 * hp + 5 * waveBlocks); score += bonus;
      wave++;
      if ((wave - 1) % 5 == 0 && hp < MAXHP) { hp++; snd(14); }
      begin_wave();
      bannerBuf[0] = 0; scat(bannerBuf, "WAVE "); sputi(bannerBuf, wave, 0);
      banner2 = (wave - 1) % 5 == 0 ? "THE EMBER GROWS" : "CALM SKIES"; bannerT = 2.2f; pt = -0.8f; cursor = 1.0f; snd(9);
    }
  }
  /* effects */
  for (int i = 0; i < MAXFX; i++) if (FX[i].on) { Fx *f = &FX[i]; f->t += dt; f->x += f->vx * dt; f->y += f->vy * dt; if (f->t > f->life) f->on = 0; }
  for (int i = 0; i < 6; i++) if (POPS[i].on) { POPS[i].t += dt; POPS[i].y -= 18 * dt; if (POPS[i].t > 0.7f) POPS[i].on = 0; }
}

/* ================= drawing ================= */
static void blob(int cx, int cy, int r, int c, u32 seed) {
  for (int y = -r - 2; y <= r + 2; y++) for (int x = -r - 2; x <= r + 2; x++) {
    float d = hyp((float)x, (float)y) + (hash2(cx * 7 + x + (i32)seed, cy * 13 + y) - 0.5f) * 2.2f;
    if (d <= r) pset(cx + x, cy + y, c);
  }
}
static void pine(int cx, int cy, int r, u32 s) {
  blob(cx + 2, cy + 3, r, INK, s);       /* shadow */
  /* top-down pine: rings of needles, lighter toward the top */
  for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) {
    float a = atan2_((float)y, (float)x), d = hyp((float)x, (float)y);
    float edge = r * (0.82f + 0.18f * sin_(a * 9 + s));
    if (d > edge) continue;
    int c = d > edge * 0.7f ? PINED : d > edge * 0.4f ? PINEM : PINEL;
    if (hash2(cx + x, cy + y + (i32)s) < 0.12f) c = c == PINEL ? PINEM : c == PINEM ? PINED : PINEM;
    if (d < edge * 0.5f && hash2(x * 3 + cx, y * 5 + cy) < 0.06f) c = SNOWL;   /* a little snow on top */
    pset(cx + x, cy + y, c);
  }
}
static void rock(int cx, int cy, int r, u32 s) {
  blob(cx + 1, cy + 2, r, SNOWD, s);
  blob(cx, cy, r, STONEM, s);
  blob(cx - 1, cy - 1, r - 2, STONEL, s);
  blob(cx - 1, cy - 2, r - 3, SNOWW, s + 7);   /* snow cap */
}
static void draw_backdrop(void) {
  /* snow: dithered, a warm glow near the hearth, cooler toward the edges */
  for (int y = 0; y < KK_H; y++) for (int x = 0; x < KK_W; x++) {
    float d = hyp((float)(x - CX), (float)(y - CY) * 1.1f);
    float n = hash2(x, y), n2 = nz(x * 0.05f + y * 0.031f) * 0.5f + nz(y * 0.06f - x * 0.02f) * 0.5f;
    int b = BAYER[(y & 3) * 4 + (x & 3)];
    float v = 1.f - d * (1 / 230.f) + n2 * 0.18f;
    int c;
    c = v > 0.55f ? (b < (int)((v - 0.55f) * 60) ? SNOWW : SNOWL) : v > 0.3f ? (b < (int)((v - 0.3f) * 64) ? SNOWL : SNOWM) : (b < (int)(v * 50) ? SNOWM : SNOWD);
    if (d < 76) { float w = (76 - d) * (1 / 76.f); w = w * w * 1.6f + n2 * 0.1f; if (b < (int)(w * 16)) c = GLOWL; if (d < 40 && b < (int)((40 - d) * 0.3f)) c = GLOWM; }
    if (n < 0.004f) c = SNOWW;
    fb[y * KK_W + x] = (u8)c;
  }
  /* tracks of a small animal crossing the clearing */
  for (int i = 0; i < 26; i++) { float t = i / 25.f; int x = 22 + (int)(t * 120), y = 200 - (int)(sin_(t * 3.f) * 26) - (int)(t * 40); int o = i & 1 ? 3 : -3;
    pset(x, y + o, SNOWD); pset(x + 1, y + o, SNOWD); pset(x, y + o + 1, SNOWM); }
  for (int i = 0; i < 20; i++) { float t = i / 19.f; int x = 214 + (int)(t * 96), y = 226 - (int)(t * 60) + (int)(sin_(t * 5) * 6); int o = i & 1 ? 2 : -2;
    pset(x + o, y, SNOWD); pset(x + o, y + 1, SNOWD); }
  /* rocks and pines around the edge of the clearing */
  rock(48, 92, 7, 3); rock(276, 182, 8, 9); rock(90, 214, 5, 4); rock(250, 58, 5, 1); rock(210, 222, 4, 2);
  static const i16 TREES[][3] = { { 14, 40, 20 }, { 50, 26, 14 }, { 308, 44, 22 }, { 270, 24, 12 }, { 12, 150, 15 }, { 22, 226, 22 }, { 66, 238, 14 },
    { 306, 140, 14 }, { 300, 226, 20 }, { 256, 240, 12 }, { 150, 20, 9 }, { 318, 92, 10 }, { 4, 98, 9 } };
  for (int i = 0; i < 13; i++) pine(TREES[i][0], TREES[i][1], TREES[i][2], (u32)i * 37);
  /* the hearth: a ring of stones around a bed of ash and two charred logs */
  circf(CX, CY, 17, STONED);
  for (int y = -14; y <= 14; y++) for (int x = -14; x <= 14; x++) if (x * x + y * y <= 196) pset(CX + x, CY + y, hash2(x + 90, y + 40) < 0.3f ? STONEM : (hash2(x, y) < 0.15f ? BARK : NIGHT));
  line(CX - 9, CY + 6, CX + 8, CY - 5, BARK); line(CX - 9, CY + 7, CX + 8, CY - 4, BARK); line(CX - 8, CY + 7, CX + 9, CY - 4, INK);
  line(CX - 8, CY - 6, CX + 9, CY + 5, BARK); line(CX - 8, CY - 5, CX + 9, CY + 6, BARK);
  for (int i = 0; i < 11; i++) { float a = i * TAU / 11 + 0.2f; int x = CX + (int)(cos_(a) * 20), y = CY + (int)(sin_(a) * 20);
    blob(x + 1, y + 1, 4, SNOWD, (u32)i); blob(x, y, 4, STONEM, (u32)i); blob(x - 1, y - 1, 2, STONEL, (u32)i + 3); pset(x - 2, y - 3, SNOWW); }
  /* the top bar */
  rectf(0, 0, KK_W, 20, NIGHT); hline(0, KK_W - 1, 20, INK); hline(0, KK_W - 1, 19, SNOWD);
}
static void ensure_bg(void) { if (bgFor != 1) { draw_backdrop(); bg_store(); bgFor = 1; } bg_restore(); }

/* flame of the ember: 3 sizes, 4 frames */
static void draw_ember(float t, int size) {
  if (size <= 0) { if (outT > 0) { int k = (int)(outT * 6); for (int i = 0; i < 3; i++) pset(CX - 2 + i * 2, CY - 2 - (k + i) % 5, GREY); } circf(CX, CY, 3, DGREY); pset(CX, CY, RED); return; }
  int fr = SV.lowfx ? 0 : ((int)(t * 8)) & 3;
  int h = size == 3 ? 12 : size == 2 ? 9 : 6, w = size == 3 ? 6 : size == 2 ? 5 : 3;
  circf(CX, CY + 1, w + 1, RED);
  for (int y = 0; y < h; y++) {
    float f = (float)y / h; int ww = (int)(w * (1 - f * f) + 0.5f); int sway = (int)(sin_(f * 3 + fr * 1.6f) * f * 2.5f);
    int yy = CY + 1 - y; hline(CX - ww + sway, CX + ww + sway, yy, ORA);
    if (ww > 1) hline(CX - ww / 2 + sway, CX + ww / 2 + sway, yy, y < h * 0.7f ? YEL : ORA);
    if (y < h / 2 && ww > 2) hline(CX - 1 + sway, CX + 1 + sway, yy, YELL);
  }
  if (fr & 1) pset(CX + 3, CY - h - 1, YEL); else pset(CX - 3, CY - h, ORA);
}
static int shield_solid(float a, void *u) { return fabs_(angdiff(a, *(float *)u)) <= SH_HALF; }
static void draw_guard(float ang, int look) {
  const u8 *c = LOOK_COL[look]; float a = wrap(ang);
  ring_band(CX, CY, SH_IN + 1, SH_OUT + 1, INK, shield_solid, &a);            /* shadow */
  ring_band(CX, CY, SH_IN, SH_OUT, c[1], shield_solid, &a);
  ring_band(CX, CY, SH_IN, SH_IN + 1.5f, c[0], shield_solid, &a);
  ring_band(CX, CY, SH_OUT - 1.5f, SH_OUT, c[2], shield_solid, &a);
  if (look == 2) for (int k = -1; k <= 1; k++) { float b = a + k * 0.32f; circf(CX + (int)(cos_(b) * 33), CY + (int)(sin_(b) * 33), 1, RED); }
  if (look == 5) for (int k = -2; k <= 2; k++) { float b = a + k * 0.2f; pset(CX + (int)(cos_(b) * 33), CY + (int)(sin_(b) * 33), YELL); }
}
static const char *SPR_DROP = "...a..." "..aba.." ".abbba." ".abbca." "abbbcca" "abbbcca" "abbbbba" ".abbba." "..aaa..";
static const char *SPR_FLAKE = "....c...." ".c..c..c." "..c.c.c.." "...ccc..." "ccccdcccc" "...ccc..." "..c.c.c.." ".c..c..c." "....c....";
static const char *SPR_HAIL = "..aaa.." ".abbba." "abbbcba" "abbbbba" "abbbbba" ".abbba." "..aaa..";
static const char *SPR_HAILC = "..aaa.." ".abdba." "abbdcba" "abdbbba" "abbddba" ".abbba." "..aaa..";
static const char *SPR_SPARK0 = "...b..." "...a..." "..aca.." "bacccab" "..aca.." "...a..." "...b...";
static const char *SPR_SPARK1 = "b.....b" ".b.a.b." "..aca.." ".accca." "..aca.." ".b.a.b." "b.....b";
#define MAP_DROP "a\x01" "b\x16" "c\x15"
#define MAP_FLAKE "c\x0f" "d\x15"
#define MAP_HAIL "a\x1e" "b\x0f" "c\x05" "d\x1f"
#define MAP_SPARK "a\x1a" "b\x12" "c\x13"
/* every sprite gets a soft shadow on the snow so it reads at a glance */
static void sprite_sh(int x, int y, int w, int h, const char *s, const char *map) { spr(x + 1, y + 2, w, h, s, "a\x02" "b\x02" "c\x02" "d\x02", 0); spr(x, y, w, h, s, map, 0); }
static void draw_kind(int k, int x, int y, int hpLeft, float a) {
  switch (k) {
    case K_DROP: sprite_sh(x - 3, y - 4, 7, 9, SPR_DROP, MAP_DROP); break;
    case K_FLAKE: sprite_sh(x - 4, y - 4, 9, 9, SPR_FLAKE, MAP_FLAKE); break;
    case K_SHARD: { float c = cos_(a), s = sin_(a);
      for (int pass = 0; pass < 2; pass++) for (int k2 = -7; k2 <= 7; k2++) { int px = x + (int)(c * k2) + (pass ? 0 : 1), py = y + (int)(s * k2) + (pass ? 0 : 2);
        int wd = k2 < -4 ? 0 : k2 < 2 ? 2 : 1; int col = pass ? (k2 < -3 ? WHITE : ICEL) : SNOWD;
        pset(px, py, col); for (int q = 1; q <= wd; q++) { pset(px + (int)(-s * q + 0.5f), py + (int)(c * q + 0.5f), pass ? ICED : SNOWD); pset(px - (int)(-s * q + 0.5f), py - (int)(c * q + 0.5f), pass ? WHITE : SNOWD); } } } break;
    case K_HAIL: sprite_sh(x - 3, y - 3, 7, 7, hpLeft > 1 ? SPR_HAIL : SPR_HAILC, MAP_HAIL); break;
    case K_SPARK: { int f = SV.lowfx ? 0 : ((int)(T * 10)) & 1; spr(x - 3, y - 3, 7, 7, f ? SPR_SPARK1 : SPR_SPARK0, MAP_SPARK, 0); } break;
  }
}
static void draw_proj(const Proj *p) {
  float a = p_angle(p); draw_kind(p->kind, CX + (int)(cos_(a) * p->r), CY + (int)(sin_(a) * p->r), p->hp, a);
}
static void flame_icon(int x, int y, int on) {
  static const char *F = "..a..." ".aab.." ".abba." "abbcba" "abccba" ".abba.";
  spr(x, y, 6, 6, F, on ? "a\x10" "b\x11" "c\x12" : "a\x1f" "b\x1f" "c\x1e", 0);
}
static void draw_hud(void) {
  char b[24]; b[0] = 0; sputu(b, score); text(6, 5, b, WHITE, 1);
  int m = mult(); if (m > 1) { char c[6]; c[0] = 'X'; c[1] = 0; sputi(c, m, 0); text(10 + tw(b, 1), 5, c, YEL, 1); }
  b[0] = 0; scat(b, "WAVE "); sputi(b, wave, 0); textc(160, 5, b, SNOWL, 1, 0);
  for (int i = 0; i < MAXHP; i++) flame_icon(232 + i * 9, 6, i < hp);
  for (int i = 0; i < FLARE_NEED; i++) { int x = 266 + i * 12, full = i < charge;
    rectf(x, 6, 9, 8, full ? GOLD : DGREY); recto(x, 6, 9, 8, full ? YELL : SNOWD); if (full) pset(x + 4, 9, WHITE); }
}
static void draw_play_field(void) {
  ensure_bg();
  draw_ember(T, outT >= 0 ? 0 : hp);
  if (hurtT > 0 && !SV.lowfx && ((int)(hurtT * 16) & 1)) ring_band(CX, CY, 12, 14, RED, 0, 0);
  for (int i = 0; i < MAXP; i++) if (P[i].on) draw_proj(&P[i]);
  draw_guard(shAng, SV.look);
  if (flareR >= 0) { ring_band(CX, CY, flareR - 4, flareR, ORA, 0, 0); ring_band(CX, CY, flareR - 1.5f, flareR, YELL, 0, 0); }
  for (int i = 0; i < MAXFX; i++) if (FX[i].on) { pset((int)FX[i].x, (int)FX[i].y, FX[i].c); pset((int)FX[i].x + 1, (int)FX[i].y, FX[i].c); }
  for (int i = 0; i < 6; i++) if (POPS[i].on) textc((int)POPS[i].x, (int)POPS[i].y - 5, POPS[i].s, POPS[i].c, 1, 1);
  draw_hud();
  if (bannerT > 0 && banner1) { textc(160, 64, banner1, WHITE, 2, 1); if (banner2) textc(160, 92, banner2, GLOWL, 1, 1); }
  if (tipT > 0 && tipText) { int w = tw(tipText, 1) + 12; panel(160 - w / 2, 216, w, 18, NIGHT, SNOWD, NIGHT); textc(160, 220, tipText, YELL, 1, 0); }
  if (charge >= FLARE_NEED && flareR < 0 && outT < 0) { if (SV.lowfx || ((int)(T * 2) & 1)) textc(160, 196, "PRESS FOR A FLARE", YEL, 1, 1); }
}

/* ================= menus ================= */
static void menu(int x, int y, int w, const char *const *items, int n, int cur) {
  for (int i = 0; i < n; i++) {
    int yy = y + i * 14;
    if (i == cur) { rectf(x + 4, yy - 2, w - 8, 14, COPM); recto(x + 4, yy - 2, w - 8, 14, COPL); }
    textc(x + w / 2, yy, items[i], i == cur ? WHITE : SNOWL, 1, i == cur);
  }
}
static int nav_step(int wh) { menuAcc += wh; int n = menuAcc / 3; menuAcc -= n * 3; return n; }
static char mi[5][28];
static void title_items(void) {
  scat(mi[0] + (mi[0][0] = 0), "PLAY");
  mi[1][0] = 0; scat(mi[1], "START: WAVE "); sputi(mi[1], start_wave(SV.startSel), 0);
  mi[2][0] = 0; scat(mi[2], "GUARD: "); scat(mi[2], LOOK_NAME[SV.look]);
  mi[3][0] = 0; scat(mi[3], "HOW TO PLAY");
  mi[4][0] = 0; scat(mi[4], SV.mute ? "SOUND: OFF" : "SOUND: ON");
}
static void draw_title(void) {
  ensure_bg();
  draw_ember(T, 3); draw_guard(-PI * 0.5f, SV.look);
  rectf(0, 0, KK_W, 20, NIGHT);
  textc(160, 26, "KINDLEKEEP", YELL, 2, 1);
  textc(160, 52, "KEEP THE LAST EMBER ALIVE", GLOWL, 1, 1);
  const char *it[5]; title_items(); for (int i = 0; i < 5; i++) it[i] = mi[i];
  panel(84, 158, 152, 78, NIGHT, COPM, SNOWD);
  menu(84, 163, 152, it, 5, sel);
  char b[40]; b[0] = 0;
  if (SV.best) { scat(b, "BEST "); sputu(b, SV.best); scat(b, "  WAVE "); sputi(b, SV.bestWave, 0); } else scat(b, "SPIN TO PICK, PRESS TO GO");
  text(6, 5, b, SNOWL, 1);
  int nx = -1; for (int i = 1; i < NLOOK; i++) if (!look_open(i)) { nx = i; break; }
  if (nx > 0) { b[0] = 0; scat(b, "NEXT GUARD IN "); sputu(b, LOOK_AT[nx] - SV.blocks); scat(b, " BLOCKS"); textc(160, 70, b, SNOWW, 1, 1); }
}
static void title_update(u32 pr, int wh) {
  int s = nav_step(wh); if (s) { sel = (sel + s % 5 + 5) % 5; snd(1); }
  if (pr & (KK_CENTER | KK_PLAY)) {
    switch (sel) {
      case 0: start_run(start_wave(SV.startSel)); return;
      case 1: SV.startSel = (u8)((SV.startSel + 1) % nstarts()); dirty = 1; snd(1); break;
      case 2: { int k = SV.look; do k = (k + 1) % NLOOK; while (!look_open(k)); SV.look = (u8)k; dirty = 1; snd(1); } break;
      case 3: scene = SC_HELP; helpPage = 0; snd(1); break;
      case 4: SV.mute = !SV.mute; muted = SV.mute; dirty = 1; snd(1); break;
    }
  }
}
static void draw_help(void) {
  ensure_bg();
  panel(14, 26, 292, 204, NIGHT, COPM, SNOWD);
  if (helpPage == 0) {
    textc(160, 34, "HOW TO PLAY", YELL, 1, 1);
    int y = textw(26, 54, "SPIN THE WHEEL TO SWING THE GUARD AROUND THE EMBER. ONE TURN OF THE WHEEL IS ONE TURN OF THE GUARD.", SNOWW, 34);
    y = textw(26, y + 8, "BLOCK EVERYTHING THAT FLIES IN, EXCEPT GOLD SPARKS: LET THOSE REACH THE EMBER.", SNOWW, 34);
    textw(26, y + 8, "FOUR SPARKS CHARGE A FLARE. PRESS THE CENTRE OR PLAY TO BLAST THE SKY CLEAR. << PAUSES.", SNOWW, 34);
  } else {
    textc(160, 34, "WHAT FLIES IN", YELL, 1, 1);
    static const char *N[5] = { "RAIN: SLOW AND STEADY", "SNOW: DRIFTS AS IT FALLS", "ICE: FAST", "HAIL: TWO BLOCKS", "SPARK: LET IT IN!" };
    for (int k = 0; k < 5; k++) { int y = 54 + k * 23;
      draw_kind(k, 40, y + 4, 2, 0);
      text(56, y, N[k], k == 4 ? GOLD : SNOWW, 1); }
    textw(26, 174, "BLOCKS IN A ROW RAISE YOUR SCORE MULTIPLIER. EVERY 5 WAVES THE EMBER GROWS BACK.", SNOWL, 34);
  }
  textc(160, 214, helpPage == 0 ? "PRESS FOR MORE" : "PRESS TO GO BACK", YEL, 1, 0);
}
static void help_update(u32 pr) {
  if (pr & (KK_CENTER | KK_PLAY)) { if (++helpPage > 1) { scene = SC_TITLE; sel = 3; } snd(1); }
  if (pr & KK_LEFT) { scene = SC_TITLE; sel = 3; snd(1); }
}
static void draw_pause(void) {
  draw_play_field();
  static const char *it[3] = { "RESUME", "RESTART", "QUIT TO TITLE" };
  panel(92, 84, 136, 82, NIGHT, COPM, SNOWD); textc(160, 92, "PAUSED", YELL, 1, 1); menu(92, 112, 136, it, 3, sel);
}
static void pause_update(u32 pr, int wh) {
  int s = nav_step(wh); if (s) { sel = (sel + s % 3 + 3) % 3; snd(1); }
  if (pr & KK_LEFT) { scene = SC_PLAY; snd(1); return; }
  if (pr & (KK_CENTER | KK_PLAY)) { snd(1); if (sel == 0) scene = SC_PLAY; else if (sel == 1) start_run(start_wave(SV.startSel)); else { scene = SC_TITLE; sel = 0; } }
}
static void draw_over(void) {
  draw_play_field();
  panel(56, 44, 208, 168, NIGHT, COPM, SNOWD);
  textc(160, 52, "THE EMBER WENT OUT", GLOWL, 1, 1);
  char b[40]; b[0] = 0; sputu(b, score); textc(160, 70, b, WHITE, 2, 1);
  if (newBest) textc(160, 98, "NEW BEST!", YEL, 1, 1); else { b[0] = 0; scat(b, "BEST "); sputu(b, SV.best); textc(160, 98, b, SNOWL, 1, 0); }
  b[0] = 0; scat(b, "WAVE "); sputi(b, wave, 0); scat(b, "   BLOCKS "); sputi(b, runBlocks, 0); textc(160, 114, b, SNOWW, 1, 0);
  int y = 130;
  if (unlockLook > 0) { b[0] = 0; scat(b, "NEW GUARD: "); scat(b, LOOK_NAME[unlockLook]); textc(160, y, b, GREEN, 1, 1); y += 12; }
  if (unlockStart > 1) { b[0] = 0; scat(b, "NEW START: WAVE "); sputi(b, unlockStart, 0); textc(160, y, b, GREEN, 1, 1); }
  static const char *it[2] = { "PLAY AGAIN", "TITLE" };
  if (overT > 0.6f) menu(56, 168, 208, it, 2, sel);
}
static void over_update(u32 pr, int wh, float dt) {
  overT += dt; if (overT < 0.6f) return;
  int s = nav_step(wh); if (s) { sel = (sel + s % 2 + 2) % 2; snd(1); }
  if (pr & (KK_CENTER | KK_PLAY)) { snd(1); if (sel == 0) start_run(start_wave(SV.startSel)); else { scene = SC_TITLE; sel = 0; } }
  if (pr & KK_LEFT) { scene = SC_TITLE; sel = 0; snd(1); }
}

/* ================= hooks for the shared API ================= */
static void game_init(void) { scene = SC_TITLE; sel = 0; menuAcc = 0; T = 0; shAng = shTarget = -PI * 0.5f; bgFor = -1; fix_save(); }
static void game_tick(u32 pr, u32 held, int wh, float dt) {
  (void)held; T += dt;
  if (scene == SC_PLAY && outT >= 0) wh = 0;
  switch (scene) {
    case SC_TITLE: title_update(pr, wh); break;
    case SC_PLAY: play_update(pr, wh, dt); break;
    case SC_PAUSE: pause_update(pr, wh); break;
    case SC_OVER: over_update(pr, wh, dt);
      for (int i = 0; i < MAXFX; i++) if (FX[i].on) { FX[i].t += dt; if (FX[i].t > FX[i].life) FX[i].on = 0; }
      for (int i = 0; i < 6; i++) POPS[i].on = 0; break;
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
static int game_music(void) { return scene == SC_PLAY || scene == SC_PAUSE ? 2 + ((wave - 1) / 5) % 3 : scene == SC_OVER ? 0 : 1; }

/* ================= desktop test hooks ================= */
#ifdef KK_TEST
int kkt_scene(void) { return scene; }
int kkt_wave(void) { return wave; }
int kkt_hp(void) { return hp; }
u32 kkt_score(void) { return score; }
int kkt_blocks(void) { return runBlocks; }
void kkt_start(int w) { start_run(w); }
void kkt_scene_set(int s) { scene = s; sel = 0; }
void kkt_charge(int c) { charge = c; }
/* autopilot: points the guard at the next thing to block, keeps it off sparks, fires flares when busy.
 * maxTicks limits how fast it may spin (human-like); noise adds aim error in degrees. */
int kkt_bot(int maxTicks, float noiseDeg, int *wantFlare) {
  float best = 1e9f, ta = shTarget; int haveT = 0; float sparkT = 1e9f, sparkA = 0;
  int busy = 0;
  for (int i = 0; i < MAXP; i++) if (P[i].on && P[i].r > SH_HIT - 1) {
    float tt = (P[i].r - SH_HIT) / P[i].v + (P[i].back > 0 ? P[i].back + 0.6f : 0); if (P[i].r < 120) busy++;
    if (P[i].kind == K_SPARK) { if (tt < sparkT) { sparkT = tt; sparkA = P[i].aEnd; } continue; }
    if (tt < best) { best = tt; ta = P[i].aEnd; haveT = 1; }
  }
  float goal;
  if (haveT) goal = ta; else goal = wrap(shAng);
  if (sparkT < best && sparkT < 0.5f && fabs_(angdiff(sparkA, goal)) < SH_HALF + 0.25f) goal = sparkA + (angdiff(goal, sparkA) >= 0 ? 1 : -1) * (SH_HALF + 0.35f);
  goal += noiseDeg * D2R * (rnd() * 2 - 1);
  float d = angdiff(goal, wrap(shTarget)); int t = (int)(d / TICK_ANG + (d > 0 ? 0.5f : -0.5f));
  if (t > maxTicks) t = maxTicks; if (t < -maxTicks) t = -maxTicks;
  *wantFlare = charge >= FLARE_NEED && busy >= 4;
  return t;
}
#endif

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0;
void kk_init(uint32_t seed) {
  rs = seed | 1u; fresh_save(); grs = seed * 2654435761u | 1u;
  for (int i = 0; i < 32; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
  game_init();
}
void kk_wheel(int ticks) { wheelAcc += ticks; }
void kk_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0;
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  muted = SV.mute;
  game_tick(pr, btn, wh, dt);
}
const uint8_t *kk_framebuffer(void) { return fb; }
#define DTILE 16
#define TCX (KK_W / DTILE)
#define TCY (KK_H / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
void kk_force_full(void) { tilesValid = 0; }
void kk_set_lowfx(int on) { SV.lowfx = (u8)on; dirty = 1; }
int kk_dirty_rects(KkRect *out, int max) {
  int n = 0, full = !tilesValid;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * KK_W + tx * DTILE;
      for (int r = 0; r < DTILE; r++, p += KK_W) for (int q = 0; q < 16; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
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
  if (full == 2 || (full && max > 0)) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = KK_W; out[0].h = KK_H; return 1; }
  return n;
}
const uint32_t *kk_palette(void) { return PAL; }
const uint16_t *kk_palette565(void) { return PAL565; }
uint8_t *kk_save_data(void) { return (uint8_t *)&SV; }
uint32_t kk_save_size(void) { return sizeof SV; }
int kk_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int kk_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV); fix_save(); game_init(); return 1;
}
int kk_music(void) { return game_music(); }

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  P__p = (void *)(memory + at); at += (sizeof *P__p + 15) & ~15u;
  Q__p = (void *)(memory + at); at += (sizeof *Q__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  FX__p = (void *)(memory + at); at += (sizeof *FX__p + 15) & ~15u;
  bgc__p = (void *)(memory + at); at += (sizeof *bgc__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  *(void **)&scr = (void *)fb;
  nzSin__p = (void *)(memory + at); at += (sizeof *nzSin__p + 15) & ~15u; nzReady = 0;
  return at;
}
