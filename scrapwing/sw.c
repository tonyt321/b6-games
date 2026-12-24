/* Scrapwing engine. See sw.h. Plain C99, single file, no libc, no heap.
 *
 * Builds three ways. Normally: everything, as in the original. For B6 the code
 * is too big for the app slot, so it is split: SW_NATIVE keeps the maths, the
 * drawing and the per-pixel loops (blocks marked #ifndef SW_VM), and SW_VM is
 * the rest, compiled into data.bin by gendata.py and run by vm.h. */
#include "sw.h"
#ifdef SW_TEST
#include <stdio.h>
#endif
#include <stddef.h>
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);

#if defined(SW_FREESTANDING) && !defined(SW_VM)
void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#endif

typedef uint8_t u8; typedef int8_t i8; typedef int16_t i16; typedef uint16_t u16; typedef int32_t i32; typedef uint32_t u32; typedef int64_t i64; typedef uint64_t u64;

/* ================= math ================= */
#define PI 3.14159265f
#define TAU 6.2831853f
#define D2R 0.017453293f
#define G 9.8f
static float fabs_(float x) { return x < 0 ? -x : x; }
static int mini(int a, int b) { return a < b ? a : b; }
static int maxi(int a, int b) { return a > b ? a : b; }
static float signf(float x) { return x > 0 ? 1.f : x < 0 ? -1.f : 0.f; }
#ifdef SW_VM
float floor_(float x), sqrt_(float x), minf(float a, float b), maxf(float a, float b), clampf(float v, float a, float b), wrap(float a), sin_(float x), cos_(float x);
float atan2_(float y, float x), exp_(float x), log_(float x), hyp(float x, float y), hash2(i32 i, i32 j), nz(float u);
#else
static float floor_(float x) { return __builtin_floorf(x); }
static float sqrt_(float x) { return x > 0 ? __builtin_sqrtf(x) : 0; }
static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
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
static float hash2(i32 i, i32 j) { u32 h = (u32)i * 374761393u + (u32)j * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return (h >> 8) * (1.f / 16777216.f); }
/* sin(u) * .5 + sin(2.3u + 1.7) * .3 + sin(5.1u + .3) * .2, for one hill column at a
 * time, so it reads a sine table in fixed point: the phase is 2^20 a turn */
static i16 nzSin[1025];
static int nz_sin(u32 p) { u32 i = p >> 10 & 1023, f = p & 1023; return nzSin[i] + (((nzSin[i + 1] - nzSin[i]) * (int)f) >> 10); }
static float nz(float u) {
  if (!nzSin[256]) for (int i = 0; i <= 1024; i++) nzSin[i] = (i16)(int)(sin_(i * (TAU / 1024)) * 16384 + (i < 512 ? 0.5f : -0.5f));
  float k = u * (1 / TAU); u32 p = (u32)(int)((k - floor_(k * 0.1f) * 10) * 1048576.f); /* 10 turns: all three waves repeat */
  return (nz_sin(p) * 5 + nz_sin(p * 23 / 10 + 283706) * 3 + nz_sin(p * 51 / 10 + 50066) * 2) * (1.f / 163840);
}
#endif
#ifndef SW_NATIVE
static u32 rs = 1;
static float rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs >> 8) * (1.f / 16777216.f); }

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
#endif

/* ================= palette and drawing ================= */
enum { INK, NIGHT, SLATE, STEEL, GREYB, LGREY, WHITE, DBROWN, BROWN, TAN, SAND, DRED, RED, ORANGE, YELLOW, PYELLOW,
  DGREEN, GREEN, LGREEN, DBLUE, BLUE, SKY, PSKY, CYAN, DMAG, PURPLE, PINK, RGREY, RDARK, DESERT, DIRT, LILAC, CLEAR = 255 };
#ifndef SW_VM
static const u32 PAL[32] = {
  0x0b0d12, 0x1b2233, 0x2f3b55, 0x4a5a78, 0x7d8aa3, 0xb9c3cf, 0xf4f1e8, 0x3d2a1e,
  0x6b4a2b, 0xa8794a, 0xd9b27a, 0x8c1a14, 0xe23b30, 0xff7a1a, 0xffc83d, 0xfff2a8,
  0x1f5e2c, 0x3e9b4f, 0x86c766, 0x0e3a5a, 0x1d6fb8, 0x4fb0ea, 0xa9dcf3, 0x2ee6d6,
  0x5a1638, 0xb34dff, 0xff8fc8, 0x9aa0a8, 0x5d636c, 0xc98c55, 0x7a5f43, 0xe9a6ff };
static u16 PAL565[32];
static u8 (*fb__p)[SW_W * SW_H];
#define fb (*fb__p)

typedef struct { u8 *px; int w, h; } Surf;
static Surf scr = { 0, SW_W, SW_H };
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
  u32 four = 0; for (int k = 3; k >= 0; k--) four = four << 8 | (u8)(b[k] < lvl ? c2 : c1);
  int x = x0; for (; x <= x1 && (x & 3); x++) p[x] = (u8)(four >> (x & 3) * 8);
  for (; x + 3 <= x1; x += 4) __builtin_memcpy(__builtin_assume_aligned(p + x, 4), &four, 4); /* both surfaces start aligned */
  for (; x <= x1; x++) p[x] = (u8)(four >> (x & 3) * 8);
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
/* ASCII 32..95, one bit a pixel, row by row from bit 14 */
static const u16 GLY[64] = {
  0x0000, 0x2482, 0x5a00, 0x5f7d, 0x3c9e, 0x52a5, 0x2aab, 0x2400,
  0x1491, 0x4494, 0x0aa8, 0x05d0, 0x0014, 0x01c0, 0x0002, 0x12a4,
  0x7b6f, 0x2c97, 0x73e7, 0x72cf, 0x5bc9, 0x79cf, 0x79ef, 0x7292,
  0x7bef, 0x7bcf, 0x0410, 0x0414, 0x1511, 0x0e38, 0x4454, 0x72c2,
  0x2be3, 0x2bed, 0x6bae, 0x3923, 0x6b6e, 0x79a7, 0x79a4, 0x396b,
  0x5bed, 0x7497, 0x126a, 0x5bad, 0x4927, 0x5fed, 0x6b6d, 0x2b6a,
  0x6ba4, 0x2b73, 0x6bad, 0x388e, 0x7492, 0x5b6f, 0x5b6a, 0x5bfd,
  0x5aad, 0x5a92, 0x72a7, 0x6926, 0x4889, 0x324b, 0x2f40, 0x0007,
};
static int text(int x, int y, const char *s, int c, int sc) {
  int x0 = x;
  for (; *s; s++) {
    if (*s == '\n') { y += 7 * sc; x = x0; continue; }
    int ch = *s; if (ch >= 'a' && ch <= 'z') ch -= 32;
    int g = ch == '{' ? 0x0fd0 /* down arrow */ : ch >= 32 && ch < 96 ? GLY[ch - 32] : 0;
    for (int r = 0; r < 5; r++) for (int k = 0; k < 3; k++) if (g >> (14 - r * 3 - k) & 1) rectf(x + k * sc, y + r * sc, sc, sc, c);
    x += 4 * sc;
  }
  return x;
}
static int tw(const char *s, int sc) { int n = 0, m = 0; for (; *s; s++) { if (*s == '\n') { if (n > m) m = n; n = 0; } else n++; } if (n > m) m = n; return m * 4 * sc - sc; }
static void texts(int x, int y, const char *s, int c, int sc) { text(x + sc, y + sc, s, INK, sc); text(x, y, s, c, sc); }
static void textc(int cx, int y, const char *s, int c, int sc, int shadow) { int x = cx - tw(s, sc) / 2; if (shadow) texts(x, y, s, c, sc); else text(x, y, s, c, sc); }
static void textr(int rx, int y, const char *s, int c, int sc) { text(rx - tw(s, sc), y, s, c, sc); }

/* the craft canvas: drawn into, then rotated onto the screen */
#define CW 48
#define CH 36
#define CPX 24
#define CPY 20
static u8 (*cbuf__p)[CW * CH];
#define cbuf (*cbuf__p)
 static Surf csurf = { 0, CW, CH };
static void canvas(int on) { if (on) { S_ = &csurf; memset(cbuf, CLEAR, sizeof cbuf); } else S_ = &scr; }
static void vfill(int x, int y, int end, int c) { for (; y < end; y++) pset(x, y, c); }
/* rotate canvas onto screen; ghost = checker transparency */
static void blit_rot(int sx, int sy, float ang, int sc, int flipy, int ghost, int sil) {
  /* 16.16 steps: screen y is down; world angle is counter-clockwise */
  int c = (int)(cos_(ang) * 65536.f) / sc, s = (int)(sin_(ang) * 65536.f) / sc, R2 = 30 * sc;
  for (int dy = -R2; dy <= R2; dy++) { int y = sy + dy; if ((unsigned)y >= SW_H) continue;
    int u = -R2 * c - dy * s + 32768, v = -R2 * s + dy * c, x = sx - R2; if (flipy) v = -v; v += 32768;
    int vs = flipy ? -s : s;
    for (int n = R2 * 2; n >= 0; n--, x++, u += c, v += vs) {
      unsigned cx = (unsigned)(CPX + (u >> 16)), cy = (unsigned)(CPY + (v >> 16));
      if (cx >= CW || cy >= CH || (unsigned)x >= SW_W || (ghost && ((x + y) & 1))) continue;
      u8 k = cbuf[cy * CW + cx]; if (k != CLEAR) fb[y * SW_W + x] = sil ? (u8)sil : k; } }
}
static int skyc[5][3] = { { 0, SKY, PSKY }, { 3000, BLUE, SKY }, { 12000, DBLUE, BLUE }, { 30000, NIGHT, DBLUE }, { 50000, INK, NIGHT } };
static void sky(float alt) {
  int i = 0; while (i < 4 && alt >= skyc[i + 1][0]) i++;
  int top = skyc[i][1], bot = skyc[i][2];
  for (int y = 0; y < SW_H; y++) ditherh(0, SW_W - 1, y, top, bot, (y * 17) / SW_H);
  if (i < 4) { /* blend toward next band near its edge */
    float t = (alt - skyc[i][0]) / (float)(skyc[i + 1][0] - skyc[i][0]);
    if (t > 0.6f) { int lv = (int)((t - 0.6f) / 0.4f * 16); for (int y = 0; y < SW_H; y++) { const u8 *bb = BAYER + (y & 3) * 4; u8 *p = fb + y * SW_W; for (int x = 0; x < SW_W; x++) if (bb[x & 3] < lv) p[x] = (u8)(p[x] == top ? skyc[i + 1][1] : skyc[i + 1][2]); } }
  }
}
static void hills(float cx, float s, int gy, int g, int hill) {
  for (int li = 0; li < 2; li++) {
    float dep = li ? 0.8f : 0.55f, amp = li ? 22.f : 32.f; int base = (int)(SW_H + (gy - SW_H) * dep) - li;
    if (base - amp * 2 > SW_H) continue;
    int col = li ? g : hill;
    i16 top[SW_W]; int first = SW_H, end = mini(SW_H, base + 60); float off = cx * (li ? 0.3f : 0.12f) * minf(6, s) * 0.12f, inv = li ? 1 / 50.f : 1 / 95.f, a2 = amp * (li ? 0.6f : 1.1f);
    for (int x = 0; x < SW_W; x++) { top[x] = (i16)maxi(-1000, base - (int)(amp + nz((off + x) * inv + li * 9) * a2)); first = mini(first, top[x]); }
    for (int y = maxi(0, first); y < end; y++) { u8 *p = fb + y * SW_W; const u8 *b = BAYER + (y & 3) * 4;
      for (int x = 0; x < SW_W; x++) if (y >= top[x]) p[x] = (u8)(li && b[x & 3] < 6 ? hill : col); }
  }
}
#else
void pset(int x, int y, int c), hline(int x0, int x1, int y, int c), rectf(int x, int y, int w, int h, int c), recto(int x, int y, int w, int h, int c), ditherh(int x0, int x1, int y, int c1, int c2, int lvl);
void dot50(int x0, int y0, int w, int h, int c), line(int x0, int y0, int x1, int y1, int c), ellf(int cx, int cy, int rx, int ry, int c), circf(int cx, int cy, int r, int c), ello(int cx, int cy, int rx, int ry, int c);
void trif(int x0, int y0, int x1, int y1, int x2, int y2, int c), texts(int x, int y, const char *s, int c, int sc), textc(int cx, int y, const char *s, int c, int sc, int shadow), textr(int rx, int y, const char *s, int c, int sc);
void canvas(int on), vfill(int x, int y, int end, int c), blit_rot(int sx, int sy, float ang, int sc, int flipy, int ghost, int sil), sky(float alt), hills(float cx, float s, int gy, int g, int hill);
int text(int x, int y, const char *s, int c, int sc), tw(const char *s, int sc);
#define CPX 24
#define CPY 20
#endif

#ifndef SW_NATIVE
static int lowfx = 0;
/* ================= game data ================= */
enum { U_RAMP, U_FRAME, U_WINGS, U_AERO, U_ENGINE, U_FUEL, U_FINS, U_NITRO, U_HOOK, U_MAGNET, U_SCANNER, U_POGO, U_SOLAR, NU };
#define G0 U_NITRO /* first gadget */
typedef struct { const char *name, *cat; float base, gr; int n; const char *tiers[10]; float val[10]; } Up;
static const Up UPS[NU] = {
  { "Launch ramp", "Launch", 25, 2.3f, 10, { "Plank on a crate", "Pallet ramp", "Old door ramp", "Steel chute", "Spring catapult", "Hydraulic arm", "Rail launcher", "Mag-rail", "Coil sling", "Thunder rail" }, { 14, 19, 25, 32, 40, 49, 59, 70, 83, 97 } },
  { "Cart frame", "Craft", 60, 2.55f, 8, { "Shopping cart", "Wheelbarrow", "Soapbox", "Go-kart", "Bathtub on skis", "Canoe hull", "Bobsled", "Titanium pod" }, { 1, 2, 2, 3, 3, 4, 5, 6 } },
  { "Wings", "Craft", 40, 2.45f, 9, { "No wings", "Cardboard flaps", "Umbrella pair", "Bedsheet kite", "Plywood wings", "Aluminium wings", "Hang-glider sail", "Carbon wings", "Albatross X" }, { 0.0003f, 0.0012f, 0.0021f, 0.0032f, 0.0045f, 0.006f, 0.0077f, 0.0096f, 0.0118f } },
  { "Nose cone", "Craft", 50, 2.5f, 9, { "Bare front", "Traffic cone", "Bucket nose", "Hubcap shell", "Fiberglass nose", "Polished pod", "Teardrop canopy", "Ceramic shell", "Plasma sheath" }, { 1, 0.86f, 0.74f, 0.64f, 0.55f, 0.47f, 0.4f, 0.34f, 0.26f } },
  { "Booster", "Power", 110, 2.6f, 10, { "No booster", "Leaf blower", "Fire extinguisher", "Soda geyser", "Firework bundle", "Pulse jet", "Turbojet", "Rocket motor", "Fusion kicker", "Star lance" }, { 0, 6, 9, 13, 18, 25, 34, 46, 62, 84 } },
  { "Fuel tank", "Power", 80, 2.55f, 9, { "Water bottle", "Gas can", "Jerrycan", "Propane tank", "Oil drum", "Twin tanks", "Cryo tank", "Bottomless flask", "Fusion cell" }, { 2, 3, 4.5f, 6, 8, 10.5f, 13.5f, 17, 22 } },
  { "Tail fins", "Control", 70, 2.45f, 6, { "Duct tape", "Plastic fins", "Tail rudder", "Canards", "Vector vanes", "Gyro core" }, { 100, 125, 150, 175, 205, 240 } },
  { "Nitro", "Gadget", 220, 2.4f, 6, { "None", "1 canister", "2 canisters", "3 canisters", "4 canisters", "5 canisters" }, { 0, 1, 2, 3, 4, 5 } },
  { "Grapple hook", "Gadget", 300, 2.5f, 5, { "None", "Rope and hook", "Bungee line", "Steel cable", "Winch line" }, { 0, 55, 70, 86, 104 } },
  { "Nut magnet", "Gadget", 160, 2.35f, 5, { "None", "Fridge magnet", "Horseshoe", "Electromagnet", "Super magnet" }, { 0, 26, 40, 58, 80 } },
  { "Scrap scanner", "Gadget", 260, 2.4f, 5, { "None", "Metal detector", "Scrap radar", "Gold sniffer", "Treasure brain" }, { 1, 1.3f, 1.7f, 2.2f, 3 } },
  { "Bounce kit", "Gadget", 200, 2.6f, 4, { "None", "Mattress springs", "Pogo legs", "Jelly bumpers" }, { 0, 1, 2, 3 } },
  { "Solar cells", "Gadget", 240, 2.7f, 4, { "None", "Pocket panel", "Roof panels", "Wing skins" }, { 0, 0.15f, 0.3f, 0.5f } },
};
static const float FR_RET[8] = { 0.7f, 0.74f, 0.78f, 0.8f, 0.83f, 0.85f, 0.87f, 0.9f };
static const float FR_ROLL[8] = { 0.3f, 0.26f, 0.21f, 0.17f, 0.14f, 0.11f, 0.09f, 0.07f };
static const float FIN_STALL[6] = { 15, 17, 19, 22, 25, 28 };
static const float HOOK_FLING[5] = { 1, 1.12f, 1.18f, 1.25f, 1.33f };
static const u8 FR_SLOTS[8] = { 1, 1, 2, 2, 2, 3, 3, 3 }; /* gadget slots per cart frame */
enum { K_ROCKETGLIDE, K_SKIPPER, K_TREASURE, K_DAREDEVIL, K_TRAPEZE, K_SUN, K_STREAM, K_HEAVY, NCOMBO };
typedef struct { const char *name, *need, *does; } Combo;
static const Combo COMBOS[NCOMBO] = {
  { "Rocket glider", "Booster 3+ and wings 4+", "Wings lift 30% more while you boost" },
  { "Stone skipper", "Bounce kit on, frame 4+", "+1 skip, perfect skips refill 25% fuel" },
  { "Treasure hunter", "Magnet and scanner on", "Nuts are worth 50% more again" },
  { "Daredevil", "Nitro on, tail fins 3+", "Every loop gives back a nitro" },
  { "Trapeze artist", "Hook on, tail fins 2+", "Hook reaches 30% further, flings harder" },
  { "Sun chaser", "Solar cells on, wings 6+", "Solar charges 2x as fast, up to 120%" },
  { "Streamliner", "Nose 4+ and nose at least wings", "15% less drag" },
  { "Heavy hitter", "Frame 6+ and booster 6+", "Geese and satellites can't slow you" } };

enum { P_MULT, P_HEAD, P_BARGAIN, P_SWEET, P_KEEP, P_HYPE, NPERK };
typedef struct { const char *name, *desc; int max; } Perk;
static const Perk PERKS[NPERK] = {
  { "Star polish", "+5% cash per star, per level", 10 }, { "Head start", "Start rebuilds with $400 x lvl x lvl", 5 },
  { "Bargain paws", "Upgrades cost 6% less per level", 5 }, { "Steady paws", "Wider perfect-launch zone", 3 },
  { "Keep the ramp", "Ramp and frame survive rebuilds", 1 }, { "Crowd favourite", "Start every run with 40% hype", 1 } };
static int perk_cost(int k, int l) { switch (k) { case P_MULT: return 1 + l; case P_HEAD: return 1 + l; case P_BARGAIN: return 2 + l; case P_SWEET: return 2 + l * 2; case P_KEEP: return 4; default: return 3; } }

enum { C_MOON, C_RUBBER, C_GOLD, C_TAIL, C_GUST, C_GLASS, C_PORTAL, C_FEATHER, C_MIRROR, C_GOOSE, C_LOOPFUEL, C_GHOST, C_JELLY, C_WHALE, NCARD };
typedef struct { const char *name, *desc; } Card;
static const Card CARDS[NCARD] = {
  { "Moon day", "Gravity at 40%.\nNuts worth 30% less." }, { "Rubber cart", "+5 skips, extra bouncy.\nWings lift 40% less." },
  { "Gold rush", "Nuts worth 3x and\nthicker. More geese." }, { "Tailwind", "A 14 m/s wind\npushes you all run." },
  { "Hurricane", "Wild gusts.\nCash x1.5." }, { "Glass cannon", "Thrust x1.8. First\nground touch ends it." },
  { "Portal storm", "Portals and wormholes\n4x as common." }, { "Featherweight", "Half the drag.\nLaunch 20% slower." },
  { "Mirror day", "Up and down swap.\nCash x1.6." }, { "Goose friends", "Geese push you\ninstead of slowing." },
  { "Loop fuel", "Each loop refills\na third of fuel." }, { "Beat the ghost", "Pass your best: x2.\nFall short: x0.7." },
  { "Jelly sky", "Bouncy jelly clouds\neverywhere." }, { "Whale song", "Sky whales come\nout to play." } };

typedef struct { const char *name; float at, coin; u8 g, top, hill; } Zone;
static const Zone ZONES[9] = {
  { "Junkyard", 0, 5, DIRT, TAN, GREYB }, { "Suburbs", 400, 8, GREEN, LGREEN, STEEL }, { "Farmland", 1500, 12, SAND, PYELLOW, GREEN },
  { "Pine forest", 4000, 18, DGREEN, GREEN, SLATE }, { "Mountains", 9000, 27, STEEL, LGREY, SLATE }, { "Badlands", 18000, 40, DESERT, SAND, BROWN },
  { "Salt flats", 35000, 58, LGREY, WHITE, GREYB }, { "Coast", 70000, 85, SAND, PYELLOW, BLUE }, { "Far side", 140000, 125, DMAG, PURPLE, NIGHT } };
static int zone_at(float x) { int z = 0; for (int i = 0; i < 9; i++) if (x >= ZONES[i].at) z = i; return z; }
#define SPACE 50000.f
static const char *sky_name(float y) { return y >= SPACE ? "Space" : y >= 30000 ? "Edge of space" : y >= 12000 ? "Stratosphere" : y >= 2500 ? "High sky" : "Low sky"; }

/* best[] slots */
enum { B_DIST, B_ALT, B_SPEED, B_SKIPS, B_PSKIPS, B_LOOPS, B_RINGS, B_NUTS, B_GLIDE, NB };
/* life[] slots */
enum { L_EARNED, L_RUNS, L_PERFECT, L_OVER, L_FLINGS, L_PORTALS, L_WORMS, L_WHALES, L_GHOSTW, L_REBUILDS, NL };

#define NGOAL 46
typedef struct { const char *grp; char name[28]; float goal; u32 reward; u8 kind, slot; } Goal; /* kind 0 best, 1 life, 2 cards */
static Goal GOALS[NGOAL]; static int ngoal = 0;
static float next_goal_dist(void); static void next_goal(char *b);

#define GHOSTN 300
typedef struct {
  u32 magic, ver, cash, life[NL];
  u16 day, stars, starsEarned, cardsPlayed[NCARD];
  float best[NB];
  u8 lv[NU], perks[NPERK], goals[NGOAL], mute, welcomed, equip, tips;
  u16 ghostN; u16 ghostStep; i32 gx[GHOSTN]; i32 gy[GHOSTN]; i8 ga[GHOSTN];
} Save;
static Save SV;
static int dirty = 0;
#define MAGIC 0x53435750u
/* economy: how much each thing pays. Tuned so reaching space takes about two hours. */
#define PAY_DIST 0.25f
#define PAY_ALT 0.3f
#define PAY_STYLE 0.5f
#define PAY_NUT 0.5f
#define PAY_GOAL 0.6f
#define VER 2

static void add_goal(const char *grp, const char *name, float goal, u32 reward, int kind, int slot) {
  reward = (u32)(reward * PAY_GOAL / 10) * 10;
  if (ngoal >= NGOAL) return; Goal *g = &GOALS[ngoal++]; g->grp = grp; g->name[0] = 0; scat(g->name, name); g->goal = goal; g->reward = reward; g->kind = (u8)kind; g->slot = (u8)slot;
}
static void build_goals(void) {
  static const float D[] = { 100, 250, 500, 1000, 2500, 5000, 10000, 25000, 50000, 100000, 200000 };
  static const float A[] = { 50, 150, 400, 1000, 2500, 6000, 15000, 30000, 50000 };
  static const float V[] = { 30, 60, 100, 160, 250, 400, 650, 1000 };
  char b[28]; float r;
  r = 30; for (int i = 0; i < 11; i++, r *= 2.2f) { b[0] = 0; scat(b, "Fly "); sdist(b, D[i]); add_goal("Distance", b, D[i], (u32)(r / 10) * 10, 0, B_DIST); }
  r = 40; for (int i = 0; i < 9; i++, r *= 2.3f) { b[0] = 0; scat(b, i == 8 ? "Reach space " : "Climb to "); sdist(b, A[i]); add_goal("Height", b, A[i], (u32)(r / 10) * 10, 0, B_ALT); }
  r = 40; for (int i = 0; i < 8; i++, r *= 2.4f) { b[0] = 0; scat(b, "Hit "); sputi(b, (i32)V[i], 0); scat(b, " m/s"); add_goal("Speed", b, V[i], (u32)(r / 10) * 10, 0, B_SPEED); }
  add_goal("Skill", "Perfect launch", 1, 50, 1, L_PERFECT); add_goal("Skill", "10 perfect launches", 10, 400, 1, L_PERFECT);
  add_goal("Skill", "3 skips in a run", 3, 150, 0, B_SKIPS); add_goal("Skill", "2 perfect skips in a run", 2, 300, 0, B_PSKIPS);
  add_goal("Skill", "Pull off a loop", 1, 120, 0, B_LOOPS); add_goal("Skill", "5 loops in a run", 5, 1500, 0, B_LOOPS);
  add_goal("Skill", "10 rings in a run", 10, 900, 0, B_RINGS); add_goal("Skill", "40 nuts in a run", 40, 700, 0, B_NUTS);
  add_goal("Skill", "Fire overdrive", 1, 500, 1, L_OVER); add_goal("Skill", "Fling off a balloon", 1, 400, 1, L_FLINGS);
  add_goal("Skill", "Fall up a portal", 1, 300, 1, L_PORTALS); add_goal("Skill", "Ride a wormhole", 1, 800, 1, L_WORMS);
  add_goal("Skill", "Bounce a sky whale", 1, 1200, 1, L_WHALES); add_goal("Skill", "Glide 1 km, no power", 1000, 600, 0, B_GLIDE);
  add_goal("Skill", "Beat your ghost", 1, 250, 1, L_GHOSTW); add_goal("Skill", "Play 5 run cards", 5, 800, 2, 0);
}
static float goal_cur(const Goal *g) {
  if (g->kind == 0) return SV.best[g->slot];
  if (g->kind == 1) return (float)SV.life[g->slot];
  int n = 0; for (int i = 0; i < NCARD; i++) if (SV.cardsPlayed[i]) n++; return (float)n;
}
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.day = 1; dirty = 1; }
static u32 up_cost(int k) {
  int l = SV.lv[k]; if (l >= UPS[k].n - 1) return 0xffffffffu;
  float c = UPS[k].base; for (int i = 0; i < l; i++) c *= UPS[k].gr; c *= 1 - 0.06f * SV.perks[P_BARGAIN];
  u32 v = (u32)(c / 5 + 0.5f) * 5; return v < 5 ? 5 : v;
}
static int equipped(int k) { return k >= G0 && SV.lv[k] > 0 && ((SV.equip >> (k - G0)) & 1); }
static int slots_used(void) { int n = 0; for (int k = G0; k < NU; k++) n += equipped(k); return n; }
static void fix_equip(void) { for (int k = NU - 1; k >= G0; k--) { if (SV.lv[k] == 0) SV.equip &= (u8)~(1 << (k - G0)); if (slots_used() > FR_SLOTS[SV.lv[U_FRAME]] && equipped(k)) SV.equip &= (u8)~(1 << (k - G0)); } }
static int combo_on(int c) {
  const u8 *l = SV.lv;
  switch (c) {
    case K_ROCKETGLIDE: return l[U_ENGINE] >= 3 && l[U_WINGS] >= 4; case K_SKIPPER: return equipped(U_POGO) && l[U_FRAME] >= 4;
    case K_TREASURE: return equipped(U_MAGNET) && equipped(U_SCANNER); case K_DAREDEVIL: return equipped(U_NITRO) && l[U_FINS] >= 3;
    case K_TRAPEZE: return equipped(U_HOOK) && l[U_FINS] >= 2; case K_SUN: return equipped(U_SOLAR) && l[U_WINGS] >= 6;
    case K_STREAM: return l[U_AERO] >= 4 && l[U_AERO] >= l[U_WINGS]; default: return l[U_FRAME] >= 6 && l[U_ENGINE] >= 6;
  }
}
static int buy_up(int k) {
  u32 c = up_cost(k); if (c == 0xffffffffu || SV.cash < c) return 0;
  SV.cash -= c; SV.lv[k]++; if (k >= G0 && SV.lv[k] == 1 && slots_used() < FR_SLOTS[SV.lv[U_FRAME]]) SV.equip |= (u8)(1 << (k - G0));
  dirty = 1; return 1;
}
static float cash_mult(void) { return 1 + 0.1f * SV.starsEarned + 0.05f * SV.perks[P_MULT] * SV.starsEarned; }
static int can_rebuild(void) { return SV.best[B_ALT] >= SPACE || SV.best[B_DIST] >= 100000 || SV.starsEarned > 0; }
static int stars_pending(void) { int s = (int)floor_(sqrt_(SV.life[L_EARNED] / 20000.f)) - SV.starsEarned; return s > 0 ? s : 0; }
static int weather(int day) { u32 h = (u32)day * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (int)(h % 17) - 5; }

/* ================= run state ================= */
enum { IT_NUT, IT_RING, IT_FUEL, IT_BALLOON, IT_THERMAL, IT_GEESE, IT_JELLY, IT_STORM, IT_PORTAL, IT_WORM, IT_WHALE, IT_SAT, NIT };
static const u8 ISIZE[NIT] = { 4, 9, 5, 9, 26, 7, 13, 20, 10, 12, 24, 8 };
typedef struct { float x, y, cd, vx; u16 val; u8 type, alive, ph; } Item;
#define MAXIT 96
typedef struct {
  float v0, ret, roll, lift, drag, thrust, fuel, pitch, stall, gmax, idrag, fling, solar, boostLift, coin, skipAng, bounce, grav, wind, cash, coinRate, geese, portal, jelly, whale, sweet, magnet, hookr;
  int skips, nitro, invert, glass, goosey, gust, loopfuel, ghostbet, skipFuel, loopNitro, heavy;
} Stats;
typedef struct {
  Stats st; int card; float wind; int phase; float aim, meter, mdir;
  float x, y, vx, vy, ang, fuel, hype, slideT, grav, over, rot, bumpT, hookT, hookL, hookCD, pend, idle; int nitro, skips, ground, stalled, boosting, hook, nearBalloon; float boostT, solarGot, groundT;
  Item it[MAXIT]; float lastSpawnX; float camx, camy, cams; int isover; float endT, t, ts, gx, gy, tgx, tgy, gustT; int slow, passedGhost;
  float maxX, maxAlt, maxSpd, nutCash, glide; i32 style; int nuts, loops, skipsN, pskips, rings, perfect, overdrives, flings, portals, worms, whales, usedPower, crash; float power;
  float bestDist; int recN, recStep; float recT; i32 rx[GHOSTN], ry[GHOSTN]; i8 ra[GHOSTN];
} Run;
static Run R;

static void stats_for(Stats *s, int card) {
  const u8 *l = SV.lv; memset(s, 0, sizeof *s);
  s->v0 = UPS[U_RAMP].val[l[U_RAMP]]; s->skips = (int)UPS[U_FRAME].val[l[U_FRAME]] + (equipped(U_POGO) ? l[U_POGO] : 0); s->ret = FR_RET[l[U_FRAME]]; s->roll = FR_ROLL[l[U_FRAME]];
  s->lift = UPS[U_WINGS].val[l[U_WINGS]]; s->drag = 0.00035f * UPS[U_AERO].val[l[U_AERO]]; s->thrust = UPS[U_ENGINE].val[l[U_ENGINE]]; s->fuel = UPS[U_FUEL].val[l[U_FUEL]];
  s->pitch = UPS[U_FINS].val[l[U_FINS]] * D2R; s->stall = FIN_STALL[l[U_FINS]] * D2R; s->gmax = 3 + l[U_WINGS] * 0.4f + l[U_FINS] * 0.3f; s->idrag = 1.6f;
  s->nitro = equipped(U_NITRO) ? l[U_NITRO] : 0; s->hookr = equipped(U_HOOK) ? UPS[U_HOOK].val[l[U_HOOK]] : 0; s->fling = equipped(U_HOOK) ? HOOK_FLING[l[U_HOOK]] : 1;
  s->magnet = equipped(U_MAGNET) ? UPS[U_MAGNET].val[l[U_MAGNET]] : 0; s->solar = equipped(U_SOLAR) ? UPS[U_SOLAR].val[l[U_SOLAR]] : 0;
  s->coin = equipped(U_SCANNER) ? UPS[U_SCANNER].val[l[U_SCANNER]] : 1; { int pg = equipped(U_POGO) ? l[U_POGO] : 0; s->skipAng = 17.f + pg * 5; s->bounce = 0.42f + pg * 0.07f; }
  s->boostLift = 1;
  if (combo_on(K_ROCKETGLIDE)) s->boostLift = 1.3f; if (combo_on(K_SKIPPER)) { s->skips++; s->skipFuel = 1; } if (combo_on(K_TREASURE)) s->coin *= 1.5f;
  if (combo_on(K_DAREDEVIL)) s->loopNitro = 1; if (combo_on(K_TRAPEZE)) { s->hookr *= 1.3f; s->fling += 0.15f; } if (combo_on(K_SUN)) s->solar *= 2;
  if (combo_on(K_STREAM)) s->drag *= 0.85f; if (combo_on(K_HEAVY)) s->heavy = 1;
  s->grav = 1; s->cash = 1; s->coinRate = 1; s->geese = 1; s->portal = 1; s->jelly = 1; s->whale = 1; s->sweet = 0.05f + 0.025f * SV.perks[P_SWEET];
  switch (card) {
    case C_MOON: s->grav = 0.4f; s->coin *= 0.7f; break; case C_RUBBER: s->skips += 5; s->bounce *= 1.35f; s->lift *= 0.6f; break;
    case C_GOLD: s->coin *= 3; s->coinRate = 1.7f; s->geese = 3; break; case C_TAIL: s->wind = 14; break; case C_GUST: s->gust = 1; s->cash = 1.5f; break;
    case C_GLASS: s->thrust *= 1.8f; s->glass = 1; break; case C_PORTAL: s->portal = 4; break; case C_FEATHER: s->drag *= 0.5f; s->v0 *= 0.8f; break;
    case C_MIRROR: s->invert = 1; s->cash = 1.6f; break; case C_GOOSE: s->goosey = 1; break; case C_LOOPFUEL: s->loopfuel = 1; break;
    case C_GHOST: s->ghostbet = 1; break; case C_JELLY: s->jelly = 4; break; case C_WHALE: s->whale = 6; break;
  }
}

/* ================= events (floating text, sound) ================= */
typedef struct { char t[24]; float life; int col, dx; } Float;
static Float FL[8]; static int nfl = 0;
static char toastS[24]; static float toastT = 0; static int toastC = WHITE;
static u8 sndq[16]; static int sndh = 0, sndt = 0;
static void snd(int s) { int n = (sndt + 1) & 15; if (n != sndh) { sndq[sndt] = (u8)s; sndt = n; } }
int sw_next_sound(void) { if (sndh == sndt) return SND_NONE; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return SV.mute ? SND_NONE : s; }
static void floatt(const char *s, int col) {
  if (nfl == 8) { for (int i = 1; i < 8; i++) FL[i - 1] = FL[i]; nfl--; }
  Float *f = &FL[nfl++]; f->t[0] = 0; int n = 0; while (s[n] && n < 23) { f->t[n] = s[n]; n++; } f->t[n] = 0; f->life = 1.2f; f->col = col; f->dx = (int)(rnd() * 30) - 15;
}
static void toast(const char *s, int col) { toastS[0] = 0; scat(toastS, s); toastT = 1.4f; toastC = col; }
static void add_style(int v, const char *label) {
  float z = ZONES[zone_at(R.x)].coin / 5; i32 c = (i32)(v * sqrt_(z) * PAY_STYLE); R.style += c;
  char b[24] = "+"; smoney(b, (u32)c); scat(b, " "); scat(b, label); floatt(b, YELLOW);
}
static void add_hype(float v) {
  if (R.over > 0) return; R.hype = minf(100, R.hype + v);
  if (R.hype >= 100) { R.hype = 0; R.over = 4.5f; R.overdrives++; toast("OVERDRIVE!", CYAN); snd(SND_OVERDRIVE); }
}

/* ================= run logic ================= */
static void new_run(int card) {
  memset(&R, 0, sizeof R); stats_for(&R.st, card); R.card = card;
  R.wind = weather(SV.day) + R.st.wind; R.phase = 0; R.aim = 35; R.mdir = 1;
  R.y = 5; R.ang = R.aim * D2R; R.fuel = R.st.fuel; R.nitro = R.st.nitro; R.skips = R.st.skips; R.hype = SV.perks[P_HYPE] ? 40.f : 0.f;
  R.cams = 5; R.ts = 1; R.bestDist = SV.best[B_DIST]; R.recStep = 1;
  rs = (u32)(SV.day * 9973u + SV.life[L_RUNS] * 31u + 7u) | 1u;
  nfl = 0; toastT = 0;
}
/* the ramp: a straight slope down, then a curved lip that ends at (0,5) pointing at the chosen angle */
static void ramp_geom(float a, float *p0x, float *p0y, float *p1x, float *p1y, float *cx, float *cy) {
  float d = 3.5f / maxf(0.15f, sin_(a)); *cx = -cos_(a) * d; *cy = 1.5f; *p1x = minf(-9, *cx - 5); *p1y = 1.5f; *p0x = *p1x - 30; *p0y = 22;
}
static void ramp_at(float a, float u, float *x, float *y, float *ang) {
  float p0x, p0y, p1x, p1y, cx, cy; ramp_geom(a, &p0x, &p0y, &p1x, &p1y, &cx, &cy);
  if (u < 0.6f) { float t = u / 0.6f; *x = p0x + (p1x - p0x) * t; *y = p0y + (p1y - p0y) * t; *ang = atan2_(p1y - p0y, p1x - p0x); return; }
  float t = clampf((u - 0.6f) / 0.4f, 0, 1), m = 1 - t;
  *x = m * m * p1x + 2 * m * t * cx + t * t * 0; *y = m * m * p1y + 2 * m * t * cy + t * t * 5;
  *ang = atan2_(2 * m * (cy - p1y) + 2 * t * (5 - cy), 2 * m * (cx - p1x) + 2 * t * (0 - cx));
}
static void launch_power(float *pw, int *perfect) {
  float n = R.meter, sw = R.st.sweet, lo = 0.87f - sw, hi = 0.87f + sw;
  if (n >= lo && n <= hi) { *pw = 1.15f; *perfect = 1; return; }
  *perfect = 0; *pw = n > hi ? 1.02f - (n - hi) * 0.8f : 0.55f + 0.45f * n / lo;
}
static void launch(void) {
  float pw; int pf; launch_power(&pw, &pf);
  R.phase = 2; R.slideT = 0; R.perfect = pf; R.power = pw;
  snd(SND_LAUNCH);
  if (pf) { snd(SND_PERFECT); toast("PERFECT LAUNCH!", LGREEN); add_style(25, "Perfect"); add_hype(15); }
  else if (pw < 0.8f) toast("WEAK LAUNCH", ORANGE);
}
static void leave_ramp(void) {
  float a = R.aim * D2R, v = R.st.v0 * R.power;
  R.x = 0; R.y = 5; R.vx = cos_(a) * v; R.vy = sin_(a) * v; R.ang = a; R.phase = 1;
}
static void physics(int boost, float h) {
  Stats *st = &R.st;
  float ax = R.vx - R.wind - R.gx, ay = R.vy - R.gy, va = hyp(ax, ay); if (va < 0.001f) va = 0.001f;
  float vang = atan2_(ay, ax), dA;
  if (R.hook) dA = wrap(vang - R.ang) * minf(1, 8 * h);
  else if (fabs_(R.pend) > 0.0005f) { float mr = st->pitch * h; dA = clampf(R.pend, -mr, mr); R.pend -= dA; }
  else if (!R.ground) dA = 0; /* the nose holds where you put it */
  else dA = wrap(0.05f - R.ang) * minf(1, 4 * h);
  R.ang = wrap(R.ang + dA);
  if (!R.ground) {
    R.rot += dA;
    if (fabs_(R.rot) >= TAU) { R.rot -= signf(R.rot) * TAU; R.loops++; add_style(30, "Loop!"); add_hype(25); snd(SND_LOOP); if (st->loopfuel) R.fuel = minf(st->fuel, R.fuel + st->fuel / 3); if (st->loopNitro) { R.nitro++; floatt("+1 NITRO", ORANGE); } }
  } else R.rot *= 0.9f;
  float rho = exp_(-maxf(0, R.y) / 8500), aoa = wrap(R.ang - vang), s = st->stall, CL; int stalled = 0;
  if (fabs_(aoa) <= s) CL = 1.2f * sin_(aoa / s * PI * 0.5f);
  else { stalled = fabs_(aoa) < 2.6f; CL = 0.6f * signf(aoa) * maxf(0, cos_(aoa)); }
  R.stalled = stalled && va > 8 && !R.ground;
  float q = rho * va * va, kq = st->lift * q * ((boost && R.fuel > 0 && st->thrust > 0) ? st->boostLift : 1.f), Lmax = G * st->gmax;
  float L = clampf(kq * CL, -Lmax, Lmax), CLe = kq > 1e-9f ? L / kq : 0;
  float Dg = q * (st->drag + fabs_(sin_(aoa)) * st->drag * 0.8f + (R.stalled ? st->lift * 0.5f : 0)) + kq * st->idrag * CLe * CLe;
  float fx = (-ay / va) * L - (ax / va) * Dg, fy = (ax / va) * L - (ay / va) * Dg;
  fy -= G * st->grav * (R.grav > 0 ? -1.f : 1.f);
  float ca = cos_(R.ang), sa = sin_(R.ang);
  R.boosting = 0;
  if (boost && R.fuel > 0 && st->thrust > 0) { fx += ca * st->thrust; fy += sa * st->thrust; R.fuel = maxf(0, R.fuel - h); R.boosting = 1; R.usedPower = 1; }
  if (R.over > 0) { float o = 18 + st->thrust * 0.6f; fx += ca * o; fy += sa * o; R.over -= h; }
  if (R.grav > 0) R.grav -= h;
  R.vx += fx * h; R.vy += fy * h;
  if (R.hook) {
    Item *k = &R.it[R.hook - 1]; R.hookT += h;
    float dx = R.x + R.vx * h - k->x, dy = R.y + R.vy * h - k->y, d = hyp(dx, dy);
    if (d > R.hookL && d > 0.001f) {
      float nx = dx / d, ny = dy / d, vr = R.vx * nx + R.vy * ny;
      if (vr > 0) { R.vx -= vr * nx; R.vy -= vr * ny; }
      R.x = k->x + nx * R.hookL - R.vx * h; R.y = k->y + ny * R.hookL - R.vy * h;
    }
    R.hookL = maxf(8, R.hookL - R.hookL * 0.15f * h);
  }
  R.x += R.vx * h; R.y += R.vy * h;
  if (R.y <= 0) {
    R.y = 0;
    if (!R.ground && R.vy < 0) {
      float a = atan2_(-R.vy, fabs_(R.vx)) / D2R;
      if (st->glass) { R.isover = 1; R.crash = 1; toast("SHATTERED!", PINK); snd(SND_CRASH); return; }
      if (R.skips > 0 && a < st->skipAng && R.vx > 4) {
        int pf = a < 7 && fabs_(wrap(R.ang - atan2_(R.vy, R.vx))) < 0.6f;
        R.vy = -R.vy * st->bounce + (pf ? 2 : 0); R.vx *= minf(0.99f, st->ret + (pf ? 0.1f : 0)); R.skips--; R.skipsN++;
        if (pf) { R.pskips++; if (st->skipFuel) R.fuel = minf(st->fuel, R.fuel + st->fuel * 0.25f); add_style(30, "Perfect skip"); add_hype(15); toast("PERFECT SKIP!", LGREEN); } else add_style(10, "Skip");
        snd(SND_SKIP);
      } else { R.vx *= maxf(0.15f, 0.62f - a / 130); R.vy = 0; R.ground = 1; snd(SND_THUD); }
    } else if (!R.ground) { R.ground = 1; if (R.vy < 0) R.vy = 0; }
  }
  if (R.ground) {
    R.y = 0; if (R.vy < 0) R.vy = 0;
    float f = st->roll * G * st->grav * h; if (fabs_(R.vx) <= f) R.vx = 0; else R.vx -= signf(R.vx) * f;
    if (R.vy > 0.3f) R.ground = 0;
  }
}
static int pick_item(void) {
  float y = R.y, w[NIT]; const Stats *st = &R.st; memset(w, 0, sizeof w);
  w[IT_NUT] = 10 * st->coinRate; w[IT_RING] = 3.2f; w[IT_FUEL] = st->thrust > 0 ? 1.1f : 0;
  w[IT_BALLOON] = st->hookr > 0 ? (y < 20000 ? 3 : 1.4f) : 0.6f; w[IT_THERMAL] = y < 1800 ? 2 : 0; w[IT_GEESE] = y < 2500 ? 2 * st->geese : 0;
  w[IT_JELLY] = (y < 9000 ? 1.4f : 0.3f) * st->jelly; w[IT_STORM] = (y > 800 && y < 12000) ? 1.2f : 0;
  w[IT_PORTAL] = R.x > 600 ? 0.5f * st->portal : 0; w[IT_WORM] = R.x > 3000 ? 0.18f * st->portal : 0;
  w[IT_WHALE] = (y > 600 && y < 14000) ? 0.12f * st->whale : 0; w[IT_SAT] = y > 30000 ? 2 : 0;
  if (R.x < 150) { for (int i = 0; i < NIT; i++) w[i] = 0; w[IT_NUT] = 1; w[IT_RING] = 0.3f; }
  float tot = 0; for (int i = 0; i < NIT; i++) tot += w[i]; float p = rnd() * tot;
  for (int i = 0; i < NIT; i++) { p -= w[i]; if (p <= 0 && w[i] > 0) return i; }
  return IT_NUT;
}
static Item *new_item(int type, float x, float y) {
  Item *slot = 0; float far = 1e30f;
  for (int i = 0; i < MAXIT; i++) { if (!R.it[i].alive) { slot = &R.it[i]; break; } if (R.it[i].x < far && (!R.hook || R.hook - 1 != i)) { far = R.it[i].x; slot = &R.it[i]; } }
  memset(slot, 0, sizeof *slot); slot->type = (u8)type; slot->x = x; slot->y = y; slot->alive = 1; slot->ph = (u8)(rnd() * 255); return slot;
}
static void spawn(void) {
  float s = R.cams, right = R.camx + SW_W / 2 / s, x = right + (20 + rnd() * SW_W * 0.4f) / s, y = R.y + (rnd() - 0.45f) * SW_H * 0.95f / s;
  if (y < 6 / s + 2) y = 4 + rnd() * 30 / s;
  int t = pick_item(); float zc = ZONES[zone_at(x)].coin;
  if (t == IT_NUT) {
    int n = 4 + (int)(rnd() * 5), arc = rnd() < 0.5f; float gap = 11 / s, dir = rnd() < 0.5f ? 1.f : -1.f;
    for (int i = 0; i < n; i++) { float yy = arc ? y + sin_((float)i / (n - 1) * PI) * 18 / s : y + (i - n / 2.f) * 3 / s * dir; Item *it = new_item(IT_NUT, x + i * gap, maxf(2, yy)); it->val = (u16)minf(60000, zc * R.st.coin * PAY_NUT + 0.5f); }
  } else if (t == IT_GEESE) {
    for (int i = 0; i < 3; i++) { Item *it = new_item(IT_GEESE, x + i * 10 / s, y + (i == 1 ? 0 : 5) / s); it->vx = -(6 + rnd() * 6); }
  } else new_item(t, x, maxf(t == IT_THERMAL ? 14 / s : 3, y));
}
static float seg_dist(float px, float py, float ax, float ay, float bx, float by) {
  float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy, t = l2 > 0 ? ((px - ax) * dx + (py - ay) * dy) / l2 : 0;
  t = clampf(t, 0, 1); return hyp(px - (ax + t * dx), py - (ay + t * dy));
}
static int hit(Item *it, float h) {
  Stats *st = &R.st; float sp = hyp(R.vx, R.vy); if (sp < 1) sp = 1; float ux = R.vx / sp, uy = R.vy / sp; char b[24];
  switch (it->type) {
    case IT_NUT: it->alive = 0; R.nuts++; R.nutCash += it->val; add_hype(1.5f); snd(SND_NUT); break;
    case IT_RING: { it->alive = 0; float nv = sp * 1.1f + 6; R.vx = ux * nv; R.vy = uy * nv; R.rings++; add_style(15, "Ring"); add_hype(8); snd(SND_RING); break; }
    case IT_FUEL: it->alive = 0; R.fuel = minf(st->fuel, R.fuel + st->fuel * 0.45f); floatt("+FUEL", ORANGE); snd(SND_FUEL); break;
    case IT_BALLOON: if (R.hook && &R.it[R.hook - 1] == it) break; it->alive = 0; add_style(8, "Bonk"); snd(SND_POP); break;
    case IT_GEESE:
      if (it->cd > 0) break; it->cd = 9;
      if (st->goosey) { R.vx = ux * (sp + 12); R.vy = uy * (sp + 12) + 4; add_style(12, "Honk boost"); }
      else if (R.over > 0 || st->heavy) add_style(15, "Plowed");
      else { R.vx *= 0.72f; R.vy *= 0.72f; R.bumpT = 0.4f; floatt("HONK! SLOWED", PINK); }
      snd(SND_HONK); break;
    case IT_JELLY:
      if (it->cd > 0) break; it->cd = 1;
      if (R.y >= it->y) R.vy = fabs_(R.vy) * 0.85f + 16; else R.vy = -fabs_(R.vy) * 0.7f - 6;
      add_style(10, "Boing"); add_hype(6); snd(SND_BOING); break;
    case IT_STORM: if (it->cd > 0) break; it->cd = 99; R.vx *= 0.88f; R.vy *= 0.88f; R.nitro++; add_style(15, "Zap +1 nitro"); snd(SND_ZAP); break;
    case IT_PORTAL: it->alive = 0; R.grav = 5; R.portals++; add_style(30, "Gravity flip"); add_hype(12); toast("GRAVITY FLIPPED!", LILAC); snd(SND_PORTAL); break;
    case IT_WORM: {
      it->alive = 0; float jump = 700 + zone_at(R.x) * 350.f; R.x += jump; R.worms++; add_style(80, "Wormhole"); add_hype(20);
      b[0] = 0; scat(b, "WORMHOLE +"); sdist(b, jump); toast(b, LILAC); snd(SND_WORM);
      for (int i = 0; i < MAXIT; i++) R.it[i].alive = 0; R.hook = 0; R.lastSpawnX = R.x; return 1;
    }
    case IT_WHALE: if (it->cd > 0) break; it->cd = 99; R.vy = maxf(R.vy, 0) + 55; R.vx = R.vx * 1.15f + 10; R.whales++; add_style(250, "Sky whale!"); add_hype(35); toast("SKY WHALE!", SKY); snd(SND_WHALE); break;
    case IT_SAT: if (it->cd > 0) break; it->cd = 99; if (R.over > 0 || st->heavy) add_style(20, "Smashed"); else { R.vx *= 0.75f; R.vy *= 0.75f; R.bumpT = 0.4f; } snd(SND_CLANG); break;
  }
  (void)h; return 0;
}
static void camera(int snap) {
  float sp = hyp(R.vx, R.vy);
  float s = minf(9, minf(SW_H * 0.42f / maxf(22, minf(R.y, 2500) * 1.15f + 18), SW_W * 0.4f / maxf(22, sp * 1.25f)));
  if (R.phase != 1) s = minf(9, minf(SW_W / 60.f, SW_H / 40.f));
  if (snap) R.cams = s; else { float l0 = R.cams, k = 0.06f; R.cams = l0 * exp_((s > 0 && l0 > 0 ? log_(s / l0) : 0) * k); }
  R.camx = R.phase != 1 ? maxf(R.x + 18, -20.f) : R.x + (SW_W * 0.12f) / R.cams;
  R.camy = maxf(R.y, SW_H * 0.36f / R.cams);
}
static void record(void) {
  if (R.recN >= GHOSTN) { for (int i = 0; i < GHOSTN / 2; i++) { R.rx[i] = R.rx[i * 2]; R.ry[i] = R.ry[i * 2]; R.ra[i] = R.ra[i * 2]; } R.recN = GHOSTN / 2; R.recStep *= 2; }
  R.rx[R.recN] = (i32)R.x; R.ry[R.recN] = (i32)(R.y * 4); R.ra[R.recN] = (i8)(R.ang * 40); R.recN++;
}
static void run_update(int btn, int pressed, int wh, float dtR) {
  Stats *st = &R.st;
  if (st->invert) wh = -wh;
  if (R.phase == 0) {
    R.meter += R.mdir * dtR * (0.9f + st->v0 / 120); if (R.meter >= 1) { R.meter = 1; R.mdir = -1; } if (R.meter <= 0) { R.meter = 0; R.mdir = 1; }
    R.aim = clampf(R.aim - wh, 10, 65); { float a; ramp_at(R.aim * D2R, 0, &R.x, &R.y, &a); R.ang = a; }
    if (pressed & (SW_PLAY | SW_CENTER)) launch();
    camera(R.t == 0); R.t += 1e-6f; return;
  }
  if (R.phase == 2) { /* sliding down the ramp */
    R.slideT += dtR; float u = minf(1, (R.slideT / 1.1f) * (R.slideT / 1.1f)), a;
    ramp_at(R.aim * D2R, u, &R.x, &R.y, &a); R.ang = a;
    if (u >= 1) leave_ramp();
    camera(0); return;
  }
  int boost = !!(btn & SW_CENTER), hookB = !!(btn & SW_PLAY);
  if (wh) { R.pend = clampf(R.pend - wh * (TAU / SW_WHEEL_TICKS), -PI * 1.25f, PI * 1.25f); R.idle = 0; } else R.idle += dtR;
  R.slow = 0;
  R.ts = 1.5f + minf(3.5f, maxf(0, R.y - 1500) / 7000);
  float dt = dtR * R.ts;
  if (boost && R.fuel > 0 && st->thrust > 0) { R.boostT += dtR; if (R.boostT > 1.2f) SV.tips |= 1; }
  if (st->solar > 0 && !(boost && R.fuel > 0) && R.y > 800 && R.fuel < st->fuel && R.solarGot < st->fuel * (combo_on(K_SUN) ? 1.2f : 0.6f)) { float g = minf(st->fuel - R.fuel, st->solar * dt); R.fuel += g; R.solarGot += g; }
  if (st->gust) { R.gustT -= dt; if (R.gustT <= 0) { R.gustT = 0.8f + rnd() * 1.5f; R.tgx = (rnd() - 0.5f) * 40; R.tgy = (rnd() - 0.5f) * 30; } R.gx += (R.tgx - R.gx) * minf(1, dt * 2); R.gy += (R.tgy - R.gy) * minf(1, dt * 2); }
  int nearB = -1; float nearD = st->hookr / R.cams;
  if (st->hookr > 0 && !R.hook) for (int i = 0; i < MAXIT; i++) if (R.it[i].alive && R.it[i].type == IT_BALLOON) { float d = hyp(R.it[i].x - R.x, R.it[i].y - R.y); if (d < nearD) { nearD = d; nearB = i; } }
  R.nearBalloon = nearB >= 0;
  if ((pressed & SW_PLAY) && nearB < 0 && R.nitro > 0) { SV.tips |= 2; R.nitro--; R.vx += cos_(R.ang) * 24; R.vy += sin_(R.ang) * 24; R.usedPower = 1; snd(SND_NITRO); floatt("NITRO!", ORANGE); }
  R.hookCD -= dt;
  if ((pressed & SW_PLAY) && nearB >= 0 && R.hookCD <= 0) { R.hook = nearB + 1; R.hookL = nearD; R.hookT = 0; snd(SND_HOOK); }
  if (R.hook && (!hookB || R.hookT > 4 || !R.it[R.hook - 1].alive)) {
    Item *k = &R.it[R.hook - 1]; R.hook = 0; R.hookCD = 0.25f;
    if (k->alive) { SV.tips |= 4; R.vx *= st->fling; R.vy *= st->fling; k->alive = 0; R.flings++; add_style(25, "Fling!"); add_hype(14); snd(SND_FLING); }
  }
  float x0 = R.x, y0 = R.y; int n = (int)(dt / (1.f / 120)) + 1; if (n > 40) n = 40; float h = dt / n;
  for (int i = 0; i < n && !R.isover; i++) {
    physics(boost, h);
    for (int j = 0; j < MAXIT; j++) { Item *it = &R.it[j]; if (it->alive && it->type == IT_THERMAL && fabs_(R.x - it->x) < ISIZE[IT_THERMAL] * 0.6f / R.cams && R.y < it->y + ISIZE[IT_THERMAL] * 1.6f / R.cams && R.y > 0) R.vy += 22 * h; }
  }
  R.t += dt; if (R.bumpT > 0) R.bumpT -= dt;
  float sp = hyp(R.vx, R.vy);
  R.maxX = maxf(R.maxX, R.x); R.maxAlt = maxf(R.maxAlt, R.y); R.maxSpd = maxf(R.maxSpd, sp);
  if (!R.usedPower) R.glide = R.x;
  if (!R.passedGhost && R.bestDist > 300 && R.x > R.bestDist) { R.passedGhost = 1; toast("PASSED YOUR GHOST!", YELLOW); snd(SND_GHOST); }
  float s = R.cams;
  if (R.x - R.lastSpawnX > SW_W * 0.2f / s) { R.lastSpawnX = R.x; spawn(); }
  float left = R.camx - SW_W / s, mag = (st->magnet + (R.over > 0 ? 60 : 0)) / s;
  for (int j = 0; j < MAXIT && !R.isover; j++) {
    Item *it = &R.it[j]; if (!it->alive) continue;
    if (it->cd > 0 && it->cd < 50) it->cd -= dt;
    if (it->type == IT_GEESE) it->x += it->vx * dt;
    if (it->x < left && !(R.hook == j + 1)) { it->alive = 0; continue; }
    if (it->type == IT_NUT && mag > 0) { float dx = R.x - it->x, dy = R.y - it->y, d = hyp(dx, dy); if (d < mag) { float k = minf(1, dt * 9); it->x += dx * k; it->y += dy * k; } }
    if (it->type == IT_THERMAL) continue;
    float rw = (ISIZE[it->type] * (it->type == IT_NUT ? 1.6f : it->type == IT_RING ? 0.9f : 0.85f) + 6) / s;
    if (seg_dist(it->x, it->y, x0, y0, R.x, R.y) < rw) { if (hit(it, h)) break; }
  }
  R.recT += dt; if (R.recT >= 0.08f * R.recStep) { R.recT = 0; record(); }
  if (R.ground) { R.groundT += dt; R.pend = 0; } else R.groundT = 0;
  if (R.ground && (fabs_(R.vx) < 0.8f || R.groundT > 5) && !R.hook) { R.endT += dtR; if (R.endT > 0.7f) R.isover = 1; } else R.endT = 0;
  if (R.t > 3000) R.isover = 1;
  camera(0);
}

/* ================= results ================= */
typedef struct { u32 dist, alt, nut, style, total; float mult; const char *note; int rec[3], ndone, done[12]; } Res;
static Res RES;
static void finish_run(void) {
  Res *r = &RES; memset(r, 0, sizeof *r);
  float dist = maxf(0, R.maxX), alt = R.maxAlt;
  r->dist = (u32)(dist * PAY_DIST); r->alt = (u32)(alt * PAY_ALT); r->nut = (u32)R.nutCash; r->style = (u32)maxi(0, R.style);
  float base = (float)(r->dist + r->alt + r->nut + r->style), mult = cash_mult() * R.st.cash; r->note = 0;
  if (R.st.ghostbet) { if (dist > R.bestDist && R.bestDist > 0) { mult *= 2; r->note = "Beat the ghost x2"; } else { mult *= 0.7f; r->note = "Missed the ghost x0.7"; } }
  r->mult = mult; r->total = (u32)(base * mult + 0.5f);
  float *b = SV.best;
  if (dist > b[B_DIST]) { r->rec[0] = 1; b[B_DIST] = (float)(i32)dist; SV.ghostN = (u16)R.recN; SV.ghostStep = (u16)R.recStep; for (int i = 0; i < R.recN; i++) { SV.gx[i] = R.rx[i]; SV.gy[i] = R.ry[i]; SV.ga[i] = R.ra[i]; } }
  if (alt > b[B_ALT]) { r->rec[1] = 1; b[B_ALT] = (float)(i32)alt; }
  if (R.maxSpd > b[B_SPEED]) { r->rec[2] = 1; b[B_SPEED] = (float)(i32)R.maxSpd; }
  b[B_SKIPS] = maxf(b[B_SKIPS], R.skipsN); b[B_PSKIPS] = maxf(b[B_PSKIPS], R.pskips); b[B_LOOPS] = maxf(b[B_LOOPS], R.loops); b[B_RINGS] = maxf(b[B_RINGS], R.rings);
  b[B_NUTS] = maxf(b[B_NUTS], R.nuts); b[B_GLIDE] = maxf(b[B_GLIDE], (float)(i32)R.glide);
  u32 *L = SV.life; L[L_RUNS]++; if (R.perfect) L[L_PERFECT]++; L[L_OVER] += R.overdrives; L[L_FLINGS] += R.flings; L[L_PORTALS] += R.portals; L[L_WORMS] += R.worms; L[L_WHALES] += R.whales;
  if (R.passedGhost) L[L_GHOSTW]++;
  if (R.card >= 0) SV.cardsPlayed[R.card]++;
  SV.cash += r->total; L[L_EARNED] += r->total;
  for (int i = 0; i < ngoal; i++) if (!SV.goals[i] && goal_cur(&GOALS[i]) >= GOALS[i].goal) { SV.goals[i] = 1; SV.cash += GOALS[i].reward; L[L_EARNED] += GOALS[i].reward; if (r->ndone < 12) r->done[r->ndone++] = i; }
  SV.day++; dirty = 1;
}

/* ================= drawing the world ================= */
static float T = 0; /* clock */
static void draw_cloud(int cx, int cy, int r, int c) { if (r < 1) { pset(cx, cy, c); return; } ellf(cx, cy, r, r / 2 + 1, c); ellf(cx - r / 2, cy + r / 6, r * 3 / 5, r / 3 + 1, c); ellf(cx + r / 3, cy - r / 5, r / 2 + 1, r * 2 / 5 + 1, c); }
static void prop(int z, float k, int x, int gy, float m) {
  int h = (int)((6 + k * 8) * m), w = (int)(h * (0.6f + k * 0.6f)); if (h < 2) h = 2; if (w < 2) w = 2;
  switch (z) {
    case 0: if (k < 0.35f) { for (int i = 0; i < 3; i++) ellf(x, gy - h / 6 - i * h / 4, w / 3 + 1, h / 8 + 1, INK); }
            else if (k < 0.7f) { trif(x - w, gy, x + w, gy, x, gy - h, BROWN); rectf(x - w / 4, gy - h / 2, w / 3 + 1, h / 5 + 1, RED); rectf(x + w / 8, gy - h / 3, w / 4 + 1, h / 5 + 1, STEEL); }
            else { rectf(x - w / 3, gy - h, w * 2 / 3 + 1, h, WHITE); hline(x - w / 3, x + w / 3, gy - h * 6 / 10, LGREY); } break;
    case 1: if (k < 0.55f) { int c = (int)(k * 10) % 3 == 0 ? SAND : (int)(k * 10) % 3 == 1 ? PSKY : PINK; rectf(x - w / 2, gy - h * 7 / 10, w, h * 7 / 10, c); trif(x - w * 6 / 10, gy - h * 7 / 10, x + w * 6 / 10, gy - h * 7 / 10, x, gy - h, DRED); rectf(x - w / 4, gy - h / 2, w / 5 + 1, h / 5 + 1, BLUE); }
            else { rectf(x, gy - h / 2, maxi(1, (int)(m * 0.6f)), h / 2, BROWN); circf(x, gy - h * 7 / 10, h * 4 / 10, GREEN); } break;
    case 2: if (k < 0.3f) { rectf(x - w / 2, gy - h * 8 / 10, w, h * 8 / 10, RED); trif(x - w * 6 / 10, gy - h * 8 / 10, x + w * 6 / 10, gy - h * 8 / 10, x, gy - h * 12 / 10, DRED); rectf(x - w / 6, gy - h * 4 / 10, w / 3, h * 4 / 10, WHITE); }
            else ellf(x, gy - h / 5, h / 3 + 1, h / 5 + 1, YELLOW); break;
    case 3: case 4: for (int i = 0; i < 3; i++) trif(x - w / 2 + i * w / 8, gy - h * (15 + i * 28) / 100, x + w / 2 - i * w / 8, gy - h * (15 + i * 28) / 100, x, gy - h * (55 + i * 30) / 100, z == 3 ? DGREEN : SLATE);
            if (z == 4) trif(x - w / 8, gy - h, x + w / 8, gy - h, x, gy - h * 12 / 10, WHITE); rectf(x - 1, gy - h / 6, 2, h / 6 + 1, DBROWN); break;
    case 5: if (k < 0.5f) { trif(x - w * 8 / 10, gy, x - w / 2, gy - h * 9 / 10, x + w * 8 / 10, gy, BROWN); trif(x - w / 2, gy - h * 9 / 10, x + w / 2, gy - h * 9 / 10, x + w * 8 / 10, gy, BROWN); }
            else { rectf(x - 1, gy - h * 8 / 10, 3, h * 8 / 10, GREEN); rectf(x - 4, gy - h / 2, 2, h / 4, GREEN); rectf(x + 3, gy - h * 6 / 10, 2, h / 4, GREEN); } break;
    case 6: rectf(x, gy - h * 4 / 10, 2, h * 4 / 10, GREYB); break;
    case 7: if (k < 0.8f) { line(x, gy, x + w / 5, gy - h, BROWN); for (int i = -2; i <= 2; i++) line(x + w / 5, gy - h, x + w / 5 + i * h / 5, gy - h + h / 5 - (i == 0 ? h / 8 : 0), GREEN); }
            else { rectf(x - w / 6, gy - h * 2, w / 3 + 1, h * 2, WHITE); rectf(x - w / 6, gy - h * 14 / 10, w / 3 + 1, h * 3 / 10, RED); } break;
    default: trif(x - w / 5, gy, x, gy - h, x + w / 5, gy, PURPLE); trif(x, gy, x + w / 3, gy - h * 6 / 10, x + w / 2, gy, LILAC);
  }
}

/* ---- craft: drawn into a small canvas, then rotated onto the screen ---- */
static const u8 WINGC[9][2] = { { 0, 0 }, { TAN, BROWN }, { NIGHT, RED }, { WHITE, BLUE }, { SAND, BROWN }, { LGREY, GREYB }, { ORANGE, YELLOW }, { SLATE, CYAN }, { WHITE, RED } };
static const u8 ENGC[10][2] = { { 0, 0 }, { YELLOW, 4 }, { RED, 5 }, { GREEN, 5 }, { PINK, 6 }, { GREYB, 7 }, { LGREY, 8 }, { WHITE, 9 }, { BLUE, 9 }, { YELLOW, 10 } };
static const char *HEAD[7] = { ".s....s..", "srs..srs.", "reerreer.", "r0600600.", "r00000066", ".rrrr6660", "..rrrrr.." };
static int pcode(char c) { switch (c) { case 's': return RDARK; case 'r': return RGREY; case 'e': return YELLOW; case '0': return INK; case '6': return WHITE; default: return CLEAR; } }
static void craft_build(const u8 *lv, float t, int boost, int over) {
  canvas(1);
  int px = CPX, py = CPY, wl = lv[U_WINGS], el = lv[U_ENGINE];
  /* far wing */
  if (wl) { int sp = 5 + wl * 1.4f, fl = (wl < 4 && sin_(t * 9) > 0) ? 1 : 0; int c1 = WINGC[wl][0], c2 = WINGC[wl][1];
    trif(px - 6, py - 6, px + 4, py - 6, px - 8 - sp / 2, py - 7 - sp + fl, c1); trif(px - 6, py - 6, px - 8 - sp / 2, py - 7 - sp + fl, px - 12 - sp / 2, py - 6 - sp + fl, c1);
    line(px - 8 - sp / 2, py - 7 - sp + fl, px - 12 - sp / 2, py - 6 - sp + fl, c2); line(px - 9 - sp / 2, py - 6 - sp + fl, px - 12 - sp / 2, py - 5 - sp + fl, c2); }
  /* engine and flame */
  if (el || over) {
    int len = el ? ENGC[el][1] : 5, ex = px - 11 - len;
    if (boost || over) { int fl = (int)(4 + len * 0.6f + rnd() * 4); trif(ex, py - 7, ex, py - 1, ex - fl, py - 4, over ? CYAN : ORANGE); trif(ex, py - 6, ex, py - 2, ex - fl / 2, py - 4, over ? WHITE : YELLOW); }
    if (el) { rectf(ex, py - 7, len + 2, 6, ENGC[el][0]); hline(ex, ex + len + 1, py - 7, WHITE); hline(ex, ex + len + 1, py - 2, SLATE); rectf(ex - 1, py - 8, 1, 8, SLATE); }
  }
  /* tail */
  for (int i = 0; i < 5; i++) { float u = i / 4.f; circf(px - 6 - (int)(u * 8), py - 6 - (int)(u * 5 + sin_(t * 7 + u * 3) * 0.8f), 2 - (i > 2), (i & 1) ? RDARK : RGREY); }
  /* body of raccoon and head */
  ellf(px, py - 6, 4, 3, RGREY);
  for (int r = 0; r < 7; r++) for (int c = 0; c < 9; c++) { int k = pcode(HEAD[r][c]); if (k != CLEAR) pset(px - 2 + c, py - 16 + r, k); }
  /* scarf */
  hline(px - 2, px + 3, py - 9, RED);
  for (int i = 0; i < 7; i++) { int yy = py - 9 + (int)(sin_(t * 12 - i * 0.9f) * 1.3f); pset(px - 3 - i, yy, RED); if (i < 4) pset(px - 3 - i, yy + 1, DRED); }
  /* frame */
  switch (lv[U_FRAME]) {
    case 0: for (int x = px - 10; x <= px + 10; x++) { pset(x, py - 6, LGREY); pset(x, py + 2, GREYB); } for (int x = px - 10; x <= px + 10; x += 3) line(x, py - 6, x + (x < px ? 1 : -1), py + 2, GREYB); hline(px - 10, px + 10, py - 2, GREYB);
            line(px - 10, py - 6, px - 13, py - 9, RED); circf(px - 6, py + 4, 1, INK); circf(px + 7, py + 4, 1, INK); break;
    case 1: trif(px - 10, py - 6, px + 9, py - 6, px + 5, py + 2, GREEN); trif(px - 10, py - 6, px + 5, py + 2, px - 6, py + 2, GREEN); hline(px - 10, px + 9, py - 6, LGREEN); line(px - 6, py + 2, px - 14, py, BROWN); circf(px + 7, py + 4, 2, INK); pset(px + 7, py + 4, LGREY); break;
    case 2: rectf(px - 11, py - 6, 22, 8, TAN); hline(px - 11, px + 10, py - 3, BROWN); hline(px - 11, px + 10, py, BROWN); recto(px - 11, py - 6, 22, 8, DBROWN); text(px + 3, py - 5, "7", WHITE, 1); circf(px - 7, py + 4, 2, INK); circf(px + 7, py + 4, 2, INK); break;
    case 3: rectf(px - 11, py - 3, 20, 5, RED); trif(px + 9, py - 3, px + 9, py + 2, px + 13, py + 2, RED); rectf(px - 13, py - 9, 3, 6, INK); hline(px - 11, px + 9, py - 3, WHITE); circf(px - 8, py + 3, 3, INK); pset(px - 8, py + 3, LGREY); circf(px + 8, py + 4, 2, INK); break;
    case 4: for (int y = 0; y <= 8; y++) { int w = (int)(11.5f * sqrt_(1 - (y * y) / 72.25f)); hline(px - w, px + w, py - 6 + y, y == 8 ? LGREY : WHITE); } hline(px - 11, px + 11, py - 6, PSKY); hline(px - 11, px + 11, py - 7, LGREY); pset(px - 7, py + 3, YELLOW); pset(px + 7, py + 3, YELLOW); hline(px - 13, px + 12, py + 5, SLATE); pset(px + 13, py + 4, SLATE); break;
    case 5: for (int x = -13; x <= 13; x++) { int d = (int)(5 * (1 - (x * x) / 169.f)); for (int y = 0; y <= d; y++) pset(px + x, py - 6 + y, y == d ? DBROWN : BROWN); pset(px + x, py - 6, TAN); } break;
    case 6: rectf(px - 11, py - 6, 19, 7, YELLOW); trif(px + 8, py - 6, px + 8, py + 1, px + 13, py + 1, YELLOW); hline(px - 11, px + 12, py - 2, INK); hline(px - 11, px + 12, py - 1, INK); hline(px - 11, px + 12, py + 4, LGREY); pset(px + 13, py + 3, LGREY); break;
    default: ellf(px, py - 3, 12, 6, LGREY); hline(px - 10, px + 10, py - 7, WHITE); hline(px - 9, px + 9, py + 1, GREYB); hline(px - 10, px + 10, py - 1, ORANGE); break;
  }
  /* nose */
  switch (lv[U_AERO]) {
    case 0: break;
    case 1: trif(px + 11, py - 7, px + 11, py + 1, px + 18, py - 3, ORANGE); pset(px + 13, py - 3, WHITE); pset(px + 14, py - 3, WHITE); pset(px + 13, py - 4, WHITE); pset(px + 13, py - 2, WHITE); break;
    case 2: rectf(px + 11, py - 6, 5, 7, BLUE); hline(px + 11, px + 15, py - 6, SKY); break;
    case 3: ellf(px + 12, py - 3, 3, 5, LGREY); pset(px + 13, py - 3, GREYB); break;
    case 6: for (int a = 0; a < 40; a++) { float an = PI + PI * a / 40; pset(px + 2 + (int)(cos_(an) * 8), py - 9 + (int)(sin_(an) * 8), PSKY); } trif(px + 11, py - 7, px + 11, py + 1, px + 18, py - 3, WHITE); break;
    default: { int c = lv[U_AERO] == 4 ? WHITE : lv[U_AERO] == 5 ? PSKY : lv[U_AERO] == 7 ? SLATE : CYAN; trif(px + 11, py - 7, px + 11, py + 1, px + 19, py - 3, c); trif(px + 11, py - 7, px + 19, py - 3, px + 15, py - 6, c); pset(px + 13, py - 5, WHITE); }
  }
  if (lv[U_HOOK]) { pset(px + 2, py + 3, SLATE); pset(px + 2, py + 4, SLATE); pset(px + 3, py + 5, SLATE); pset(px + 4, py + 4, SLATE); }
  if (lv[U_POGO]) for (int i = 0; i < 3; i++) { pset(px - 2 + (i & 1) * 3, py + 3 + i, lv[U_POGO] == 3 ? PINK : LGREY); pset(px - 1 + (i & 1) * 2, py + 3 + i, lv[U_POGO] == 3 ? PINK : LGREY); }
  /* near wing */
  if (wl) { int sp = 4 + wl, fl = (wl < 4 && sin_(t * 9 + 1) > 0) ? 1 : 0; int c1 = WINGC[wl][0], c2 = WINGC[wl][1];
    trif(px - 6, py - 1, px + 5, py - 1, px - 7 - sp / 2, py + 2 + sp * 6 / 10 + fl, c1); trif(px - 6, py - 1, px - 7 - sp / 2, py + 2 + sp * 6 / 10 + fl, px - 11 - sp / 2, py + 1 + sp * 6 / 10 + fl, c1);
    line(px - 7 - sp / 2, py + 2 + sp * 6 / 10 + fl, px - 11 - sp / 2, py + 1 + sp * 6 / 10 + fl, c2); }
  canvas(0);
}
static void draw_item(Item *it, int x, int y, int near) {
  int r = ISIZE[it->type]; float ph = it->ph / 40.f;
  switch (it->type) {
    case IT_NUT: { int w = (int)(fabs_(cos_(T * 4 + ph)) * 3.5f); ellf(x, y, w + 1, 4, YELLOW); if (w > 1) { pset(x, y, DBROWN); pset(x, y - 1, DBROWN); } pset(x - w / 2, y - 2, PYELLOW); hline(x - w, x + w, y + 4, ORANGE); break; }
    case IT_RING: ello(x, y, 4, r, CYAN); ello(x, y, 3, r - 1, WHITE); break;
    case IT_FUEL: rectf(x - 3, y - 3, 7, 8, RED); rectf(x - 1, y - 5, 3, 2, INK); line(x - 2, y - 2, x + 2, y + 3, WHITE); line(x + 2, y - 2, x - 2, y + 3, WHITE); break;
    case IT_BALLOON: { int b = (int)(sin_(T * 1.5f + ph) * 2); y += b;
      if (near && ((int)(T * 6) & 1)) ello(x, y - 2, r + 4, r + 4, WHITE);
      ellf(x, y - 4, 7, 8, RED); ellf(x, y - 4, 3, 8, PSKY == 0 ? WHITE : PYELLOW); line(x - 4, y + 3, x - 2, y + 6, BROWN); line(x + 4, y + 3, x + 2, y + 6, BROWN); rectf(x - 2, y + 6, 5, 3, BROWN); ello(x, y + 11, 1, 1, YELLOW); break; }
    case IT_THERMAL: { int h = (int)(r * 1.6f), w = (int)(r * 0.6f); dot50(x - w, y - h, w * 2, h + mini(400, maxi(0, (int)(it->y * R.cams))), PYELLOW);
      for (int i = 0; i < 3; i++) { int yy = y - ((int)(T * 30 + i * 15) % (h + 10)) + 5, xx = x - 8 + i * 8; pset(xx, yy, WHITE); pset(xx - 1, yy + 1, WHITE); pset(xx + 1, yy + 1, WHITE); } break; }
    case IT_GEESE: { int f = sin_(T * 14 + ph) > 0 ? -3 : 2; ellf(x, y, 4, 2, WHITE); circf(x - 4, y - 1, 1, WHITE); pset(x - 6, y - 1, ORANGE); pset(x - 4, y - 2, INK); line(x, y - 1, x + 2, y + f, LGREY); line(x + 1, y - 1, x + 3, y + f, LGREY); break; }
    case IT_JELLY: { int wb = sin_(T * 5 + ph) > 0; ellf(x - 5, y + 1, 6 + wb, 4, PINK); ellf(x + 5, y + 1, 6 + wb, 4, PINK); ellf(x, y - 2, 8 - wb, 5, PINK); pset(x - 3, y - 4, WHITE); pset(x - 2, y - 4, WHITE);
      pset(x - 2, y, DMAG); pset(x + 2, y, DMAG); hline(x - 1, x + 1, y + 2, DMAG); break; }
    case IT_STORM: { ellf(x - 7, y, 9, 6, SLATE); ellf(x + 7, y + 1, 8, 6, SLATE); ellf(x, y - 4, 10, 7, STEEL); if (it->cd < 50 && ((int)(T * 6 + ph) % 3 == 0)) { line(x, y + 4, x - 3, y + 10, YELLOW); line(x - 3, y + 10, x + 1, y + 10, YELLOW); line(x + 1, y + 10, x - 2, y + 17, YELLOW); } break; }
    case IT_PORTAL: for (int i = 0; i < 3; i++) { int cc = i == 0 ? PURPLE : i == 1 ? LILAC : DMAG; for (int a = 0; a < 14; a++) { float an = T * (1.5f + i) + a * 0.32f; pset(x + (int)(cos_(an) * (r - i * 3)), y + (int)(sin_(an) * (r - i * 3)), cc); } }
      pset(x - 2, y - 3, WHITE); hline(x - 3, x - 1, y - 2, WHITE); pset(x + 2, y + 3, WHITE); hline(x + 1, x + 3, y + 2, WHITE); break;
    case IT_WORM: circf(x, y, r, INK); for (int a = 0; a < 40; a++) { float an = a * 0.3f - T * 3, rr = r * (1 - a / 40.f); pset(x + (int)(cos_(an) * rr), y + (int)(sin_(an) * rr), PURPLE); } ello(x, y, r, r, LILAC); break;
    case IT_WHALE: { int fl = sin_(T * 2 + ph) > 0 ? 2 : -2;
      ellf(x, y, r, r * 4 / 10, BLUE); ellf(x + 4, y + 4, r - 6, r / 5, PSKY); trif(x - r + 2, y, x - r - 7, y - 6 + fl, x - r - 7, y + 6 - fl, DBLUE);
      trif(x - 2, y + 5, x + 4, y + 5, x - 1, y + 11 + fl, DBLUE); pset(x + r - 6, y - 2, INK); pset(x + r - 6, y - 3, WHITE);
      if (sin_(T * 3) > 0) { pset(x + 3, y - r / 2 - 3, PSKY); pset(x + 1, y - r / 2 - 5, PSKY); pset(x + 5, y - r / 2 - 5, PSKY); } break; }
    case IT_SAT: rectf(x - 2, y - 2, 5, 5, LGREY); rectf(x - 9, y - 1, 6, 3, BLUE); rectf(x + 4, y - 1, 6, 3, BLUE); pset(x, y - 3, GREYB); pset(x, y - 4, GREYB); break;
  }
}

static void draw_world(void) {
  float s = R.cams, cx = R.camx, cy = R.camy;
#define WX(x) ((int)floor_(SW_W / 2 + ((x) - cx) * s + 0.5f))
#define WY(y) ((int)floor_(SW_H / 2 - ((y) - cy) * s + 0.5f))
  sky(cy);
  float sa = clampf((cy - 14000) / 26000, 0, 1);
  if (sa > 0) for (int i = 0; i < 70; i++) if (hash2(i, 1) < sa) { int sx = (int)(hash2(i, 3) * SW_W), sy = (int)(hash2(i, 7) * SW_H); pset(sx, sy, hash2(i, 9) < 0.2f ? PYELLOW : WHITE); }
  circf(262, 44, 10, cy > 30000 ? WHITE : PYELLOW); if (cy < 30000) ello(262, 44, 14, 14, PYELLOW);
  float gyf = SW_H / 2 + cy * s; int gy = gyf > 30000 ? 30000 : (int)gyf; int z = zone_at(cx);
  /* hills */
  hills(cx, s, gy, ZONES[z].g, ZONES[z].hill);
  /* decor clouds */
  if (cy < 14000) {
    float cs = maxf(500, 80 / s); i32 x0 = (i32)floor_((cx - SW_W / 2 / s) / cs), x1 = (i32)floor_((cx + SW_W / 2 / s) / cs) + 1;
    i32 y0 = maxi(1, (i32)floor_((cy - SW_H / 2 / s) / cs)), y1 = mini((i32)(11000 / cs) + 1, (i32)floor_((cy + SW_H / 2 / s) / cs) + 1);
    if ((x1 - x0 + 1) * (y1 - y0 + 1) < 200) for (i32 i = x0; i <= x1; i++) for (i32 j = y0; j <= y1; j++) { float hh = hash2(i, j); if (hh > 0.38f) continue;
      int rr = (int)(cs * s * (0.12f + hh * 0.3f)); if (rr > 120) rr = 120; draw_cloud(WX((i + hash2(j, i)) * cs), WY((j + hash2(i + 7, j)) * cs), rr, WHITE); }
  }
  /* ground */
  if (gy < SW_H + 2) {
    for (int y = maxi(0, gy); y < SW_H; y++) ditherh(0, SW_W - 1, y, ZONES[z].g, y - gy < 3 ? ZONES[z].top : ZONES[z].g, (y - gy < 2) ? 16 : (y - gy < 4 ? 8 : 0));
    if (s > 0.5f) { float step = 25; i32 i0 = (i32)floor_((cx - SW_W / 2 / s) / step) - 1, i1 = (i32)floor_((cx + SW_W / 2 / s) / step) + 2;
      if (i1 - i0 < 300) for (i32 i = i0; i <= i1; i++) { float hh = hash2(i, 11); if (hh < 0.45f) continue; float wx = i * step + hash2(i, 5) * step; prop(zone_at(wx), hash2(i, 13), WX(wx), gy, s); } }
    else { float step = 40 / s; for (int i = -1; i < SW_W / 40 + 2; i++) { float wx = (floor_((cx - SW_W / 2 / s) / step) + i) * step; hline(WX(wx), WX(wx) + 12, gy + 5, ZONES[z].top); } }
    static const float ST[] = { 10, 25, 50, 100, 250, 500, 1000, 2500, 5000, 10000, 25000, 50000, 100000 }; float st = 100000;
    for (int i = 0; i < 13; i++) if (ST[i] * s >= 60) { st = ST[i]; break; }
    i32 m0 = (i32)floor_((cx - SW_W / 2 / s) / st), m1 = (i32)floor_((cx + SW_W / 2 / s) / st) + 1; char b[16];
    for (i32 m = maxi(1, m0); m <= m1; m++) { int sx = WX(m * st); rectf(sx, gy - 10, 1, 10, WHITE); trif(sx + 1, gy - 10, sx + 7, gy - 8, sx + 1, gy - 6, RED); b[0] = 0; sdist(b, m * st); textc(sx, gy + 4, b, INK, 1, 0); }
    if (SV.best[B_DIST] > 30) { int bx = WX(SV.best[B_DIST]); if (bx > -20 && bx < SW_W + 20) { rectf(bx, gy - 18, 1, 18, YELLOW); trif(bx + 1, gy - 18, bx + 12, gy - 15, bx + 1, gy - 12, YELLOW); text(bx + 2, gy - 25, "BEST", YELLOW, 1); } }
    { float gd = next_goal_dist(); int gx = WX(gd); if (gd > 0 && gx > -20 && gx < SW_W + 20) { rectf(gx, gy - 22, 1, 22, WHITE); trif(gx + 1, gy - 22, gx + 13, gy - 18, gx + 1, gy - 14, LGREEN); text(gx + 2, gy - 29, "GOAL", LGREEN, 1); } }
    /* ramp */
    if (WX(0) > -40) { float a = R.aim * D2R; int ox = 0, oy = 0;
      for (int i = 0; i <= 40; i++) { float x, y, an; ramp_at(a, i / 40.f, &x, &y, &an); int sx = WX(x), sy = WY(y);
        if (i) { line(ox, oy, sx, sy, TAN); line(ox, oy - 1, sx, sy - 1, SAND); line(ox, oy + 1, sx, sy + 1, BROWN); line(ox, oy + 2, sx, sy + 2, DBROWN); }
        if (i % 5 == 0 && sy < gy) { rectf(sx - 1, sy + 2, 2, gy - sy - 2, BROWN); } ox = sx; oy = sy; }
      { float x, y, an; ramp_at(a, 0, &x, &y, &an); int sx = WX(x), sy = WY(y); rectf(sx - 9, sy - 1, 10, gy - sy + 1, DBROWN); rectf(sx - 9, sy - 1, 10, 3, BROWN); } }
  }
  /* ghost */
  if (SV.ghostN && R.phase == 1) {
    int i = (int)(R.t / (0.08f * maxi(1, SV.ghostStep))); if (i >= SV.ghostN) i = SV.ghostN - 1;
    int gx = WX(SV.gx[i]), gyy = WY(SV.gy[i] / 4.f);
    if (gx > -30 && gx < SW_W + 30 && gyy > -30 && gyy < SW_H + 30) { craft_build(SV.lv, T, 0, 0); blit_rot(gx, gyy, SV.ga[i] / 40.f, 1, 0, 1, LILAC); text(gx - 9, gyy - 22, "GHOST", LILAC, 1); }
  }
  /* items */
  for (int j = 0; j < MAXIT; j++) { Item *it = &R.it[j]; if (!it->alive) continue; int sx = WX(it->x), sy = WY(it->y); if (sx < -50 || sx > SW_W + 50 || sy < -60 || sy > SW_H + 60) continue;
    int near = R.st.hookr > 0 && it->type == IT_BALLOON && hyp(it->x - R.x, it->y - R.y) * s < R.st.hookr; draw_item(it, sx, sy, near); }
  int px = WX(R.x), py = WY(R.y);
  if (R.hook) { Item *k = &R.it[R.hook - 1]; line(px, py, WX(k->x), WY(k->y) + 11, DBROWN); }
  /* speed lines */
  float sp = hyp(R.vx, R.vy);
  if (sp > 45 && R.phase == 1 && !lowfx) { int n = mini(18, (int)(sp / 15)); float ux = R.vx / sp, uy = -R.vy / sp; for (int i = 0; i < n; i++) { int sx = (int)(rnd() * SW_W), sy2 = (int)(rnd() * SW_H), l = 6 + (int)(rnd() * sp * 0.12f); line(sx, sy2, sx - (int)(ux * l), sy2 - (int)(uy * l), WHITE); } }
  /* craft */
  craft_build(SV.lv, T, R.boosting, R.over > 0);
  if (R.over > 0) ello(px, py - 4, 16, 12, CYAN);
  blit_rot(px, py, R.ang, 1, R.grav > 0, 0, 0);
  if (R.stalled && ((int)(T * 8) & 1)) textc(px, py + 16, "STALL", PINK, 1, 1);
  if (R.grav > 0) { recto(0, 0, SW_W, SW_H, PURPLE); recto(1, 1, SW_W - 2, SW_H - 2, LILAC); }
  if (R.slow) for (int y = 0; y < SW_H; y += 2) for (int x = (y >> 1) & 1; x < SW_W; x += 8) pset(x, y, CYAN);
  /* floating text */
  for (int i = 0; i < nfl; i++) { Float *f = &FL[i]; int yy = py - 26 - (int)((1.2f - f->life) * 30) - i * 7; textc(px + f->dx, yy, f->t, f->col, 1, 1); }
#undef WX
#undef WY
}
static void next_goal(char *b) {
  for (int i = 0; i < ngoal; i++) if (!SV.goals[i] && GOALS[i].kind == 0 && (GOALS[i].slot == B_DIST || GOALS[i].slot == B_ALT)) { scat(b, GOALS[i].name); return; }
  scat(b, "ALL DONE");
}
static float next_goal_dist(void) { for (int i = 0; i < ngoal; i++) if (!SV.goals[i] && GOALS[i].kind == 0 && GOALS[i].slot == B_DIST) return GOALS[i].goal; return 0; }
static void bar(int x, int y, int w, float v, int c, const char *lab) { text(x, y, lab, WHITE, 1); rectf(x + 24, y, w, 5, INK); rectf(x + 24, y, (int)(w * clampf(v, 0, 1)), 5, c); }
static void draw_hud(void) {
  char b[48]; Stats *st = &R.st;
  if (R.phase == 2) { textc(SW_W / 2, 40, R.perfect ? "PERFECT!" : "GO!", R.perfect ? LGREEN : WHITE, 3, 1); return; }
  if (R.phase == 0) {
    b[0] = 0; scat(b, "RAMP "); sputi(b, (i32)R.aim, 0); scat(b, " DEG"); texts(8, 8, b, WHITE, 2);
    b[0] = 0; scat(b, "WIND "); sputi(b, (i32)R.wind, 0); scat(b, " M/S   TOP LAUNCH "); sputi(b, (i32)(st->v0 * 1.15f), 0); scat(b, " M/S"); texts(8, 24, b, WHITE, 1);
    int mx = 60, mw = 200, my = 40; rectf(mx - 2, my - 2, mw + 4, 14, WHITE); rectf(mx, my, mw, 10, ORANGE);
    int lo = (int)((0.87f - st->sweet) * mw), hi = (int)((0.87f + st->sweet) * mw); rectf(mx + lo, my, hi - lo, 10, LGREEN); rectf(mx + (int)(R.meter * mw) - 1, my - 3, 3, 16, INK);
    textc(SW_W / 2, my + 18, "1. SPIN THE WHEEL TO TILT THE RAMP", WHITE, 1, 1); textc(SW_W / 2, my + 27, "2. PRESS PLAY WHEN THE NEEDLE IS GREEN", WHITE, 1, 1);
    b[0] = 0; scat(b, "NEXT GOAL: "); next_goal(b); textc(SW_W / 2, SW_H - 12, b, YELLOW, 1, 1);
    return;
  }
  b[0] = 0; sdist(b, R.x); texts(6, 6, b, WHITE, 3);
  b[0] = 0; scat(b, "H "); sdist(b, R.y); scat(b, "  "); sputi(b, (i32)hyp(R.vx, R.vy), 0); scat(b, " M/S"); if (R.ts > 1.6f) { scat(b, "  X"); sputi(b, (i32)R.ts, 0); scat(b, " TIME"); } texts(6, 28, b, WHITE, 1);
  b[0] = 0; scat(b, ZONES[zone_at(R.x)].name); scat(b, ", "); scat(b, sky_name(R.y)); texts(6, 36, b, PSKY, 1);
  int y = 46; if (st->thrust > 0) { bar(6, y, 50, R.fuel / st->fuel, ORANGE, "FUEL"); y += 8; }
  bar(6, y, 50, R.over > 0 ? 1 : R.hype / 100, PINK, "HYPE"); y += 8;
  b[0] = 0; scat(b, "SKIPS "); sputi(b, R.skips, 0); if (st->nitro || R.nitro) { scat(b, "  NITRO "); sputi(b, R.nitro, 0); } textr(SW_W - 6, 8, b, WHITE, 1);
  if (R.card >= 0) { int w = tw(CARDS[R.card].name, 1); rectf(SW_W - 10 - w, 16, w + 6, 9, YELLOW); text(SW_W - 7 - w, 18, CARDS[R.card].name, INK, 1); }
  float best = maxf(SV.best[B_DIST], 1), span = maxf(best * 1.25f, R.x); int pw = 90, pxx = SW_W / 2 - pw / 2;
  rectf(pxx, 4, pw, 3, INK); rectf(pxx, 4, (int)(pw * minf(1, R.x / span)), 3, WHITE); rectf(pxx + (int)(pw * best / span), 2, 1, 7, YELLOW);
  if (toastT > 0) textc(SW_W / 2, 64, toastS, toastC, 2, 1);
  b[0] = 0; scat(b, "NEXT: "); next_goal(b); text(6, y + 2, b, YELLOW, 1);
  /* one clear prompt at a time for anything new, then a short reminder line */
  const char *tip = 0;
  if (R.nearBalloon && !(SV.tips & 4)) tip = "PRESS AND HOLD PLAY TO SWING";
  else if (SV.life[L_RUNS] < 3 && R.t < 6) tip = "SPIN THE WHEEL TO TURN THE NOSE";
  else if (st->thrust > 0 && R.fuel > 0 && !(SV.tips & 1)) tip = "HOLD CENTER TO BOOST";
  else if (R.nitro > 0 && !(SV.tips & 2) && R.t > 2) tip = "PRESS PLAY FOR NITRO";
  if (tip) { int w = tw(tip, 2); rectf(SW_W / 2 - w / 2 - 6, SW_H - 34, w + 12, 18, INK); textc(SW_W / 2, SW_H - 30, tip, YELLOW, 2, 0); }
  b[0] = 0; scat(b, "SPIN: STEER"); if (st->thrust > 0) scat(b, "   CENTER: BOOST"); if (st->hookr > 0) scat(b, R.nearBalloon ? "   PLAY: HOOK" : (R.nitro > 0 ? "   PLAY: NITRO" : "   PLAY: HOOK"));
  else if (R.nitro > 0) scat(b, "   PLAY: NITRO"); scat(b, "   BACK: PAUSE"); textc(SW_W / 2, SW_H - 9, b, WHITE, 1, 1);
}

/* ================= menus ================= */
enum { SC_HANGAR, SC_SHOP, SC_GOALS, SC_RECORDS, SC_REBUILD, SC_HELP, SC_CARDS, SC_FLIGHT, SC_PAUSE, SC_RESULT, SC_CONFIRM, SC_WELCOME, SC_COMBOS };
static int scene = SC_WELCOME, sel = 0, scroll = 0, confirmKind = 0, offer[3], noffer = 0;
static u32 prevBtn = 0; static u32 resultCash = 0; static int nav = 0, wheelAcc = 0, menuAcc = 0, flightWheel = 0;
#define SELK (SW_PLAY | SW_CENTER)
#define BACKK SW_LEFT
static int wrapsel(int v, int n) { v %= n; return v < 0 ? v + n : v; }
static void navsel(int n) { if (nav) { sel = wrapsel(sel + nav, n); snd(SND_MENU); } }
static void panel(int x, int y, int w, int h) { rectf(x, y, w, h, DBLUE); recto(x, y, w, h, BLUE); }
static void header(const char *title) {
  rectf(0, 0, SW_W, 20, DBLUE); hline(0, SW_W - 1, 20, BLUE); text(6, 4, title, YELLOW, 2);
  char b[24] = ""; smoney(b, SV.cash); textr(SW_W - 6, 4, b, YELLOW, 2);
}
static void bg(void) { for (int y = 0; y < SW_H; y++) ditherh(0, SW_W - 1, y, NIGHT, DBLUE, (y * 9) / SW_H); }
static void make_offer(void) {
  noffer = 0; if (SV.life[L_RUNS] < 3) return;
  u32 save = rs; rs = (u32)(SV.day * 104729u + SV.life[L_RUNS] * 7u) | 1u; int pool[NCARD], n = NCARD; for (int i = 0; i < n; i++) pool[i] = i;
  while (noffer < 3) { int k = (int)(rnd() * n); offer[noffer++] = pool[k]; pool[k] = pool[--n]; } rs = save;
}
static void start_flight(int card) { new_run(card); scene = SC_FLIGHT; camera(1); }
static void draw_preview(int x0, int y0, int w, int h) {
  for (int y = y0; y < y0 + h; y++) ditherh(x0, x0 + w - 1, y, SKY, SAND, ((y - y0) * 17) / h);
  circf(x0 + w - 26, y0 + 22, 9, PYELLOW);
  draw_cloud(x0 + 30 + (int)(sin_(T * 0.2f) * 6), y0 + 22, 14, WHITE);
  for (int x = x0; x < x0 + w; x++) { int t = y0 + h * 6 / 10 - (int)(nz((x - x0) / 25.f) * 8); vfill(x, t, y0 + h, BROWN); }
  for (int i = 0; i < 7; i++) { int x = x0 + (int)(hash2(i, 2) * w), y = y0 + h * 6 / 10 + (int)(hash2(i, 4) * 10); static const u8 jc[4] = { RED, STEEL, WHITE, SLATE }; rectf(x - 5, y - 3, 10 + (int)(hash2(i, 8) * 8), 5, jc[i & 3]); }
  rectf(x0, y0 + h * 8 / 10, w, h - h * 8 / 10, DIRT); hline(x0, x0 + w - 1, y0 + h * 8 / 10, TAN);
  for (int i = 0; i < 3; i++) for (int j = 0; j < 3 - i; j++) ellf(x0 + 12 + j * 7 + i * 3, y0 + h * 8 / 10 - 3 - i * 4, 3, 2, INK);
  craft_build(SV.lv, T, SV.lv[U_ENGINE] > 0 && sin_(T * 1.7f) > 0.6f, 0);
  blit_rot(x0 + w / 2 + 6, y0 + h / 2 + 6 + (int)(sin_(T * 2) * 2), 0.08f + sin_(T * 1.3f) * 0.04f, 2, 0, 0, 0);
  recto(x0, y0, w, h, BLUE);
}
static void craft_name(char *b) { b[0] = 0; scat(b, UPS[U_FRAME].tiers[SV.lv[U_FRAME]]); }
static const char *HMENU[] = { "Launch", "Workshop", "Combos", "Goals", "Records", "Rebuild", "How to fly", "Sound" };
#define M_SHOP 1
#define M_COMBOS 2
#define M_GOALS 3
#define M_RECORDS 4
#define M_REBUILD 5
#define M_HELP 6
static void scene_hangar(u32 pr) {
  int n = 8;
  navsel(n);
  if (pr & SELK) {
    snd(SND_MENU);
    switch (sel) {
      case 0: make_offer(); if (noffer) { scene = SC_CARDS; sel = 0; } else start_flight(-1); return;
      case M_SHOP: scene = SC_SHOP; sel = 0; return; case M_COMBOS: scene = SC_COMBOS; return; case M_GOALS: scene = SC_GOALS; scroll = 0; return;
      case M_RECORDS: scene = SC_RECORDS; return; case M_REBUILD: scene = SC_REBUILD; sel = 0; return; case M_HELP: scene = SC_HELP; scroll = 0; return;
      case 7: SV.mute = !SV.mute; dirty = 1; return;
    }
  }
  bg(); header("SCRAPWING");
  draw_preview(6, 26, 186, 130);
  char b[64]; craft_name(b); text(8, 160, b, WHITE, 2);
  b[0] = 0; scat(b, UPS[U_WINGS].tiers[SV.lv[U_WINGS]]); scat(b, ", "); scat(b, UPS[U_ENGINE].tiers[SV.lv[U_ENGINE]]); text(8, 176, b, PSKY, 1);
  int w = weather(SV.day); b[0] = 0; scat(b, "DAY "); sputi(b, SV.day, 0); scat(b, "   "); if (w > 1) { scat(b, "TAILWIND "); sputi(b, w, 0); scat(b, " M/S"); } else if (w < -1) { scat(b, "HEADWIND "); sputi(b, -w, 0); scat(b, " M/S"); } else scat(b, "CALM AIR"); text(8, 188, b, WHITE, 1);
  b[0] = 0; scat(b, "BEST "); sdist(b, SV.best[B_DIST]); scat(b, " FAR, "); sdist(b, SV.best[B_ALT]); scat(b, " HIGH"); text(8, 197, b, YELLOW, 1);
  b[0] = 0; scat(b, "NEXT GOAL: "); next_goal(b); text(8, 206, b, LGREEN, 1);
  { int nc = 0; for (int c = 0; c < NCOMBO; c++) nc += combo_on(c); b[0] = 0; scat(b, "COMBOS ACTIVE: "); sputi(b, nc, 0); scat(b, " OF 8"); text(8, 215, b, PINK, 1); }
  if (SV.starsEarned) { b[0] = 0; scat(b, "STARS "); sputi(b, SV.starsEarned, 0); scat(b, "  CASH X"); sputi(b, (i32)cash_mult(), 0); scat(b, "."); sputi(b, (i32)(cash_mult() * 100) % 100, 0); text(8, 224, b, YELLOW, 1); }
  for (int i = 0; i < n; i++) {
    int y = 26 + i * 20; int on = i == sel;
    rectf(200, y, 114, 17, on ? (i == 0 ? RED : BLUE) : DBLUE); if (on) recto(200, y, 114, 17, YELLOW);
    const char *t = HMENU[i]; if (i == 7) t = SV.mute ? "Sound off" : "Sound on";
    text(208, y + 3, t, on ? WHITE : LGREY, 2);
  }
  text(200, 192, "SPIN: PICK  PLAY: GO", LGREY, 1);
  text(200, 204, "FLYING: SPIN STEERS,", PSKY, 1); text(200, 212, "CENTER BOOSTS, PLAY", PSKY, 1); text(200, 220, "USES GADGETS, BACK", PSKY, 1); text(200, 228, "PAUSES.", PSKY, 1);
}
static void scene_combos(u32 pr) {
  if (pr & (BACKK | SELK)) { scene = SC_HANGAR; sel = M_COMBOS; return; }
  bg(); header("COMBOS");
  text(6, 24, "PARTS THAT WORK TOGETHER. GADGETS MUST BE EQUIPPED.", LGREY, 1);
  for (int c = 0; c < NCOMBO; c++) { int y = 34 + c * 24, on = combo_on(c);
    rectf(4, y, SW_W - 8, 22, on ? DGREEN : DBLUE); if (on) recto(4, y, SW_W - 8, 22, LGREEN);
    text(9, y + 3, COMBOS[c].name, on ? WHITE : LGREY, 1); textr(SW_W - 9, y + 3, on ? "ACTIVE" : COMBOS[c].need, on ? LGREEN : STEEL, 1);
    text(9, y + 12, COMBOS[c].does, on ? PYELLOW : GREYB, 1); }
  text(6, SW_H - 9, "<< OR PLAY TO GO BACK", LGREY, 1);
}
static void fmt_eff(char *b, int k, int l) {
  float v = UPS[k].val[l];
  switch (k) {
    case U_RAMP: sputi(b, (i32)v, 0); scat(b, " M/S LAUNCH"); break;
    case U_FRAME: sputi(b, (i32)v, 0); scat(b, " SKIPS, KEEPS "); sputi(b, (i32)(FR_RET[l] * 100), 0); scat(b, "%"); break;
    case U_WINGS: scat(b, "LIFT "); sputi(b, (i32)(v * 10000), 0); break;
    case U_AERO: scat(b, "DRAG "); sputi(b, (i32)(v * 100), 0); scat(b, "%"); break;
    case U_ENGINE: if (v > 0) { sputi(b, (i32)v, 0); scat(b, " M/S2 THRUST"); } else scat(b, "NO THRUST"); break;
    case U_FUEL: sputi(b, (i32)v, 0); if ((i32)(v * 10) % 10) { scat(b, "."); sputi(b, (i32)(v * 10) % 10, 0); } scat(b, " S OF FUEL"); break;
    case U_FINS: sputi(b, (i32)v, 0); scat(b, " DEG/S, STALL "); sputi(b, (i32)FIN_STALL[l], 0); break;
    case U_NITRO: if (v > 0) { sputi(b, (i32)v, 0); scat(b, " X +24 M/S KICK"); } else scat(b, "NO NITRO"); break;
    case U_HOOK: if (v > 0) { scat(b, "SWING, FLING X1."); sputi(b, (i32)((HOOK_FLING[l] - 1) * 100), 0); } else scat(b, "LOCKED"); break;
    case U_MAGNET: if (v > 0) { scat(b, "PULLS NUTS "); sputi(b, (i32)v, 0); scat(b, " PX"); } else scat(b, "NO PULL"); break;
    case U_SCANNER: scat(b, "NUTS X"); sputi(b, (i32)v, 0); if ((i32)(v * 10) % 10) { scat(b, "."); sputi(b, (i32)(v * 10) % 10, 0); } break;
    case U_POGO: if (v > 0) { scat(b, "+"); sputi(b, (i32)v, 0); scat(b, " SKIPS, STEEPER"); } else scat(b, "NO EXTRA BOUNCE"); break;
    case U_SOLAR: if (v > 0) { scat(b, "REFUELS ABOVE 800 M, "); sputi(b, (i32)(v * 100 + 0.5f), 0); scat(b, "%/S, UP TO 60%"); } else scat(b, "NONE"); break;
  }
}
static void scene_shop(u32 pr) {
  navsel(NU);
  int k = sel, l = SV.lv[k], isG = k >= G0;
  if (pr & BACKK) { scene = SC_HANGAR; sel = M_SHOP; snd(SND_MENU); return; }
  if (pr & SW_PLAY) { if (buy_up(k)) snd(SND_BUY); else snd(SND_DENY); }
  if ((pr & SW_CENTER) && isG) {
    if (!l) snd(SND_DENY);
    else if (equipped(k)) { SV.equip &= (u8)~(1 << (k - G0)); dirty = 1; snd(SND_MENU); }
    else if (slots_used() < FR_SLOTS[SV.lv[U_FRAME]]) { SV.equip |= (u8)(1 << (k - G0)); dirty = 1; snd(SND_BUY); }
    else snd(SND_DENY);
  }
  l = SV.lv[k];
  bg(); header("WORKSHOP");
  for (int i = 0; i < NU; i++) {
    int y = 24 + i * 12 + (i >= G0 ? 3 : 0), on = i == sel, li = SV.lv[i], mx = UPS[i].n - 1; u32 c = up_cost(i);
    if (i == G0) hline(4, SW_W - 5, y - 3, BLUE);
    if (on) rectf(2, y - 1, SW_W - 4, 11, BLUE);
    text(6, y + 2, UPS[i].name, on ? WHITE : LGREY, 1);
    for (int p = 0; p < mx; p++) rectf(70 + p * 6, y + 2, 5, 5, p < li ? YELLOW : SLATE);
    if (i >= G0 && li) { if (equipped(i)) { rectf(128, y + 1, 15, 7, LGREEN); text(130, y + 2, "ON", INK, 1); } else text(130, y + 2, "OFF", STEEL, 1); }
    char b[24] = ""; if (li >= mx) scat(b, "MAXED"); else smoney(b, c);
    textr(SW_W - 8, y + 2, b, li >= mx ? LGREY : (SV.cash >= c ? LGREEN : PINK), 1);
    text(150, y + 2, UPS[i].tiers[li], on ? PYELLOW : STEEL, 1);
  }
  panel(2, 186, SW_W - 4, 52);
  char b[80] = ""; scat(b, UPS[k].name); text(8, 189, b, YELLOW, 2);
  b[0] = 0; scat(b, "GADGET SLOTS "); sputi(b, slots_used(), 0); scat(b, "/"); sputi(b, FR_SLOTS[SV.lv[U_FRAME]], 0); textr(SW_W - 8, 191, b, isG ? WHITE : STEEL, 1);
  b[0] = 0; scat(b, "NOW: "); fmt_eff(b, k, l); text(8, 204, b, WHITE, 1);
  if (l < UPS[k].n - 1) { b[0] = 0; scat(b, "NEXT: "); scat(b, UPS[k].tiers[l + 1]); scat(b, " - "); fmt_eff(b, k, l + 1); text(8, 213, b, LGREEN, 1); }
  else text(8, 213, "FULLY UPGRADED", LGREY, 1);
  b[0] = 0; if (l < UPS[k].n - 1) { scat(b, "PLAY: BUY "); smoney(b, up_cost(k)); } if (isG && l) scat(b, equipped(k) ? "   CENTER: TAKE OFF" : "   CENTER: EQUIP"); scat(b, "   BACK");
  text(8, 226, b, l < UPS[k].n - 1 && SV.cash >= up_cost(k) ? YELLOW : LGREY, 1);
}
static void scene_goals(u32 pr) {
  int per = 17;
  scroll = maxi(0, mini(ngoal - per, scroll + nav)); if (pr & SW_RIGHT) scroll = scroll + per >= ngoal ? 0 : mini(ngoal - per, scroll + per);
  if (pr & (BACKK | SELK)) { scene = SC_HANGAR; sel = M_GOALS; return; }
  bg(); header("GOALS"); int done = 0; for (int i = 0; i < ngoal; i++) done += SV.goals[i];
  char b[48] = ""; sputi(b, done, 0); scat(b, " OF "); sputi(b, ngoal, 0); scat(b, " DONE. EACH PAYS WHEN YOU REACH IT."); text(6, 24, b, LGREY, 1);
  for (int i = 0; i < per && scroll + i < ngoal; i++) {
    Goal *g = &GOALS[scroll + i]; int y = 34 + i * 11; float cur = minf(g->goal, goal_cur(g));
    text(6, y, g->name, SV.goals[scroll + i] ? LGREEN : WHITE, 1); rectf(150, y + 1, 100, 4, SLATE); rectf(150, y + 1, (int)(100 * cur / g->goal), 4, SV.goals[scroll + i] ? LGREEN : YELLOW);
    b[0] = 0; if (SV.goals[scroll + i]) scat(b, "DONE"); else smoney(b, g->reward); textr(SW_W - 6, y, b, SV.goals[scroll + i] ? LGREEN : YELLOW, 1);
  }
  text(6, SW_H - 10, "SPIN TO SCROLL   >> NEXT PAGE   << OR PLAY BACK", LGREY, 1);
}
static void scene_records(u32 pr) {
  if (pr & (BACKK | SELK)) { scene = SC_HANGAR; sel = M_RECORDS; return; }
  bg(); header("RECORDS"); char b[48];
  struct { const char *n; int kind; float v; } rows[] = {
    { "Farthest", 1, SV.best[B_DIST] }, { "Highest", 1, SV.best[B_ALT] }, { "Fastest m/s", 0, SV.best[B_SPEED] }, { "Most loops in a run", 0, SV.best[B_LOOPS] },
    { "Most skips in a run", 0, SV.best[B_SKIPS] }, { "Most nuts in a run", 0, SV.best[B_NUTS] }, { "Longest pure glide", 1, SV.best[B_GLIDE] }, { "Runs flown", 0, (float)SV.life[L_RUNS] },
    { "Cash earned", 2, (float)SV.life[L_EARNED] }, { "Perfect launches", 0, (float)SV.life[L_PERFECT] }, { "Overdrives", 0, (float)SV.life[L_OVER] }, { "Balloon flings", 0, (float)SV.life[L_FLINGS] },
    { "Wormholes", 0, (float)SV.life[L_WORMS] }, { "Ghosts beaten", 0, (float)SV.life[L_GHOSTW] }, { "Rebuilds", 0, (float)SV.life[L_REBUILDS] } };
  for (int i = 0; i < 15; i++) { int y = 28 + i * 13; text(10, y, rows[i].n, LGREY, 1); b[0] = 0;
    if (rows[i].kind == 1) sdist(b, rows[i].v); else if (rows[i].kind == 2) smoney(b, SV.life[L_EARNED]); else sputi(b, (i32)rows[i].v, 1); textr(SW_W - 10, y - 1, b, YELLOW, 2 - (rows[i].kind == 2 && SV.life[L_EARNED] > 9999999)); }
  text(6, SW_H - 10, "<< OR PLAY TO GO BACK", LGREY, 1);
}
static void do_rebuild(void) {
  int g = stars_pending(); if (!can_rebuild() || g < 1) return;
  SV.starsEarned += g; SV.stars += g; SV.life[L_REBUILDS]++;
  u8 kr = SV.perks[P_KEEP] ? SV.lv[U_RAMP] : 0, kf = SV.perks[P_KEEP] ? SV.lv[U_FRAME] : 0;
  for (int i = 0; i < NU; i++) SV.lv[i] = 0; SV.lv[U_RAMP] = kr; SV.lv[U_FRAME] = kf; SV.equip = 0;
  int h = SV.perks[P_HEAD]; SV.cash = 400u * h * h; SV.ghostN = 0; SV.best[B_DIST] = SV.best[B_ALT] = SV.best[B_SPEED] = 0; dirty = 1; snd(SND_OVERDRIVE);
}
static void scene_rebuild(u32 pr) {
  int n = NPERK + 1;
  navsel(n);
  if (pr & BACKK) { scene = SC_HANGAR; sel = M_REBUILD; return; }
  if (pr & SELK) {
    if (sel == 0) { if (can_rebuild() && stars_pending() > 0) { scene = SC_CONFIRM; confirmKind = 1; } else snd(SND_DENY); }
    else { int k = sel - 1, l = SV.perks[k]; if (l < PERKS[k].max && SV.stars >= perk_cost(k, l)) { SV.stars -= perk_cost(k, l); SV.perks[k]++; dirty = 1; snd(SND_BUY); } else snd(SND_DENY); }
  }
  bg(); header("REBUILD"); char b[64];
  if (!can_rebuild()) { text(6, 26, "REACH SPACE (50 KM UP) OR FLY 100 KM", WHITE, 1); text(6, 34, "TO UNLOCK REBUILDS. STARS BOOST ALL CASH.", WHITE, 1); }
  else { text(6, 26, "TRADE YOUR UPGRADES FOR STARS. EACH STAR", WHITE, 1); text(6, 34, "ADDS 10% CASH FOREVER AND BUYS PERKS.", WHITE, 1); }
  b[0] = 0; scat(b, "STARS WAITING "); sputi(b, stars_pending(), 0); scat(b, "   TO SPEND "); sputi(b, SV.stars, 0); text(6, 46, b, YELLOW, 1);
  for (int i = 0; i < n; i++) { int y = 60 + i * 24, on = i == sel; rectf(4, y, SW_W - 8, 21, on ? BLUE : DBLUE); if (on) recto(4, y, SW_W - 8, 21, YELLOW);
    if (i == 0) { b[0] = 0; scat(b, "REBUILD FOR "); sputi(b, stars_pending(), 0); scat(b, " STARS"); text(10, y + 4, b, can_rebuild() && stars_pending() ? WHITE : STEEL, 2); continue; }
    int k = i - 1, l = SV.perks[k]; text(10, y + 3, PERKS[k].name, WHITE, 1); text(10, y + 12, PERKS[k].desc, LGREY, 1);
    b[0] = 0; if (l >= PERKS[k].max) scat(b, "MAXED"); else { sputi(b, perk_cost(k, l), 0); scat(b, " STARS"); } textr(SW_W - 10, y + 3, b, YELLOW, 1);
    b[0] = 0; scat(b, "LV "); sputi(b, l, 0); scat(b, "/"); sputi(b, PERKS[k].max, 0); textr(SW_W - 10, y + 12, b, LGREY, 1); }
  text(6, SW_H - 10, "SPIN TO PICK   PLAY TO CHOOSE   << BACK", LGREY, 1);
}
static const char *HELP = "LAUNCH: SPIN THE WHEEL TO TILT THE RAMP, THEN PRESS\nPLAY WHILE THE NEEDLE IS GREEN FOR +15% SPEED.\n\n"
  "STEER: THE NOSE TURNS AS FAR AS YOU TURN THE WHEEL.\nCLOCKWISE DIVES, BACKWARDS CLIMBS, ONE FULL TURN\nIS A LOOP. PULL TOO HARD AND YOU STALL.\n\n"
  "BUTTONS: HOLD CENTER TO BOOST. PLAY USES YOUR\nGADGET: NITRO, OR HOLD IT NEAR A BALLOON TO SWING\nON THE HOOK. BACK PAUSES.\n\n"
  "SKIP: HIT THE GROUND SHALLOW TO SKIP LIKE A STONE.\n\n"
  "WORKSHOP: YOUR FRAME DECIDES HOW MANY GADGETS YOU\nCAN EQUIP. CENTER SWAPS THEM ON AND OFF. SOME\nPARTS FORM COMBOS - SEE THE COMBOS PAGE.\n\n"
  "STRANGE SKY: PORTALS FLIP GRAVITY, WORMHOLES THROW\nYOU AHEAD, JELLY BOUNCES, WHALES LAUNCH YOU.";
static void scene_help(u32 pr) { if (pr & (BACKK | SELK)) { scene = SC_HANGAR; sel = M_HELP; return; } bg(); header("HOW TO FLY"); text(6, 26, HELP, WHITE, 1); text(6, SW_H - 10, "<< OR PLAY TO GO BACK", LGREY, 1); }
static void card_icon(int k, int x, int y, int bgc) {
  Item it; memset(&it, 0, sizeof it); it.alive = 1; it.cd = 0;
  circf(x, y, 22, NIGHT);
  switch (k) {
    case C_MOON: circf(x, y, 12, PYELLOW); circf(x + 6, y - 4, 10, NIGHT); break;
    case C_RUBBER: circf(x, y + 6, 8, PINK); pset(x - 3, y + 3, WHITE); hline(x - 10, x + 10, y + 15, LGREY); line(x - 6, y - 14, x - 4, y - 6, WHITE); line(x + 6, y - 14, x + 4, y - 6, WHITE); break;
    case C_GOLD: for (int i = 0; i < 3; i++) { it.type = IT_NUT; it.ph = (u8)(i * 30); draw_item(&it, x - 8 + i * 8, y + (i == 1 ? -4 : 3), 0); } break;
    case C_TAIL: for (int i = 0; i < 3; i++) { line(x - 12, y - 8 + i * 8, x + 8, y - 8 + i * 8, WHITE); line(x + 8, y - 8 + i * 8, x + 4, y - 11 + i * 8, WHITE); line(x + 8, y - 8 + i * 8, x + 4, y - 5 + i * 8, WHITE); } break;
    case C_GUST: it.type = IT_STORM; draw_item(&it, x, y, 0); break;
    case C_GLASS: rectf(x - 9, y - 9, 18, 18, PSKY); line(x - 9, y - 2, x + 1, y + 2, WHITE); line(x + 1, y + 2, x + 9, y - 6, WHITE); line(x + 1, y + 2, x - 2, y + 9, WHITE); break;
    case C_PORTAL: it.type = IT_PORTAL; draw_item(&it, x - 6, y - 4, 0); it.type = IT_WORM; draw_item(&it, x + 8, y + 7, 0); break;
    case C_FEATHER: for (int i = 0; i < 9; i++) { line(x - 8 + i * 2, y + 10 - i * 2, x - 14 + i * 2, y + 4 - i * 2, WHITE); } line(x - 9, y + 12, x + 8, y - 6, LGREY); break;
    case C_MIRROR: text(x - 10, y - 8, "^", WHITE, 3); text(x + 2, y - 8, "{", WHITE, 3); break;
    case C_GOOSE: it.type = IT_GEESE; draw_item(&it, x - 6, y - 4, 0); draw_item(&it, x + 6, y + 4, 0); break;
    case C_LOOPFUEL: ello(x, y, 13, 13, CYAN); it.type = IT_FUEL; draw_item(&it, x, y, 0); break;
    case C_GHOST: craft_build(SV.lv, T, 0, 0); blit_rot(x, y + 4, 0.2f, 1, 0, 1, LILAC); break;
    case C_JELLY: it.type = IT_JELLY; draw_item(&it, x, y, 0); break;
    default: it.type = IT_WHALE; draw_item(&it, x + 2, y, 0); break;
  }
  (void)bgc;
}
static void scene_cards(u32 pr) {
  int n = noffer + 1;
  navsel(n); if (pr & SW_RIGHT) { sel = wrapsel(sel + 1, n); snd(SND_MENU); }
  if (pr & BACKK) { scene = SC_HANGAR; sel = 0; return; }
  if (pr & SELK) { snd(SND_MENU); start_flight(sel < noffer ? offer[sel] : -1); return; }
  bg(); header("PICK A RUN CARD"); text(6, 26, "EACH CARD BENDS THE RULES FOR THIS ONE FLIGHT.", LGREY, 1);
  for (int i = 0; i < noffer; i++) { int x = 6 + i * 104, y = 40, on = sel == i; rectf(x, y, 100, 130, on ? WHITE : LGREY); recto(x, y, 100, 130, on ? YELLOW : STEEL); if (on) recto(x - 1, y - 1, 102, 132, YELLOW);
    const Card *c = &CARDS[offer[i]]; text(x + 5, y + 6, c->name, RED, 1); rectf(x + 5, y + 14, 90, 1, STEEL);
    text(x + 5, y + 20, c->desc, INK, 1);
    int ex = x + 50, ey = y + 92; card_icon(offer[i], ex, ey, on ? WHITE : LGREY); }
  int y = 182, on = sel == noffer; rectf(6, y, SW_W - 12, 20, on ? BLUE : DBLUE); if (on) recto(6, y, SW_W - 12, 20, YELLOW); textc(SW_W / 2, y + 4, "PLAIN RUN, NO CARD", WHITE, 2, 0);
  text(6, SW_H - 10, "SPIN TO PICK   PLAY TO FLY   << BACK", LGREY, 1);
}
static void scene_result(u32 pr) {
  if (pr & SELK) { scene = SC_HANGAR; sel = M_SHOP; snd(SND_MENU); return; }
  bg(); header(R.crash ? "SHATTERED!" : "RUN OVER"); char b[64]; Res *r = &RES; int y = 28;
  struct { const char *n; u32 v; } L[4] = { { "DISTANCE", r->dist }, { "HEIGHT", r->alt }, { "NUTS", r->nut }, { "STYLE", r->style } };
  b[0] = 0; sdist(b, R.maxX); scat(b, " FAR, "); sdist(b, R.maxAlt); scat(b, " HIGH, "); sputi(b, (i32)R.maxSpd, 0); scat(b, " M/S"); text(8, y, b, WHITE, 1); y += 12;
  for (int i = 0; i < 4; i++) { text(8, y, L[i].n, LGREY, 2); b[0] = 0; smoney(b, L[i].v); textr(SW_W - 8, y, b, WHITE, 2); y += 14; }
  if (r->mult < 0.999f || r->mult > 1.001f) { b[0] = 0; scat(b, "BONUS X"); sputi(b, (i32)r->mult, 0); scat(b, "."); sputi(b, (i32)(r->mult * 100 + 0.5f) % 100, 0); if (r->note) { scat(b, " "); scat(b, r->note); } text(8, y, b, PSKY, 1); y += 10; }
  hline(8, SW_W - 8, y, BLUE); y += 4; text(8, y, "EARNED", YELLOW, 3); b[0] = 0; smoney(b, r->total); textr(SW_W - 8, y, b, YELLOW, 3); y += 22;
  if (r->rec[0] || r->rec[1] || r->rec[2]) { b[0] = 0; scat(b, "NEW RECORD:"); if (r->rec[0]) scat(b, " DISTANCE"); if (r->rec[1]) scat(b, " HEIGHT"); if (r->rec[2]) scat(b, " SPEED"); text(8, y, b, LGREEN, 1); y += 10; }
  for (int i = 0; i < r->ndone; i++) { if (y > SW_H - 50 && i < r->ndone - 1) { b[0] = 0; scat(b, "+ "); sputi(b, r->ndone - i, 0); scat(b, " MORE GOALS DONE"); text(8, y, b, YELLOW, 1); break; } b[0] = 0; scat(b, "GOAL: "); scat(b, GOALS[r->done[i]].name); scat(b, " +"); smoney(b, GOALS[r->done[i]].reward); text(8, y, b, YELLOW, 1); y += 9; }
  const char *tip = 0;
  if (!R.perfect) tip = "TIP: PRESS PLAY IN THE GREEN FOR A PERFECT LAUNCH.";
  else if (SV.lv[U_WINGS] == 0 && SV.cash >= up_cost(U_WINGS)) tip = "TIP: WINGS ARE THE BIGGEST EARLY UPGRADE.";
  else if (R.skipsN == 0 && R.st.skips > 0) tip = "TIP: LAND SHALLOW TO SKIP INSTEAD OF STOPPING.";
  if (tip) text(8, SW_H - 30, tip, PSKY, 1);
  b[0] = 0; scat(b, "CASH NOW "); smoney(b, SV.cash); text(8, SW_H - 18, b, WHITE, 1); textr(SW_W - 8, SW_H - 18, "PLAY: WORKSHOP", YELLOW, 1);
  (void)resultCash;
}
static void scene_pause(u32 pr) {
  if (nav & 1) { sel ^= 1; snd(SND_MENU); }
  if (pr & BACKK) { scene = SC_FLIGHT; return; }
  if (pr & SELK) { if (sel == 0) scene = SC_FLIGHT; else { R.isover = 1; scene = SC_FLIGHT; } return; }
  draw_world(); dot50(0, 0, SW_W, SW_H, INK); panel(70, 70, 180, 100); textc(SW_W / 2, 80, "PAUSED", YELLOW, 3, 0);
  rectf(80, 110, 160, 20, sel == 0 ? BLUE : DBLUE); textc(SW_W / 2, 116, "KEEP FLYING", WHITE, 2, 0);
  rectf(80, 136, 160, 20, sel == 1 ? BLUE : DBLUE); textc(SW_W / 2, 142, "END RUN", WHITE, 2, 0);
  if (sel == 0) recto(80, 110, 160, 20, YELLOW); else recto(80, 136, 160, 20, YELLOW);
}
static void scene_confirm(u32 pr) {
  if ((nav & 1) || (pr & SW_RIGHT)) { sel ^= 1; snd(SND_MENU); }
  if (pr & BACKK) { scene = SC_REBUILD; sel = 0; return; }
  if (pr & SELK) { if (sel == 1) do_rebuild(); scene = SC_REBUILD; sel = 0; return; }
  bg(); panel(20, 50, 280, 140); textc(SW_W / 2, 60, "REBUILD NOW?", YELLOW, 2, 0); char b[64] = "YOU GAIN "; sputi(b, stars_pending(), 0); scat(b, " STARS."); textc(SW_W / 2, 84, b, WHITE, 1, 0);
  textc(SW_W / 2, 96, SV.perks[P_KEEP] ? "UPGRADES AND CASH RESET, EXCEPT RAMP AND FRAME." : "UPGRADES, CASH AND DISTANCE RECORDS RESET.", WHITE, 1, 0);
  textc(SW_W / 2, 106, "FINISHED GOALS STAY FINISHED.", WHITE, 1, 0);
  rectf(40, 140, 110, 22, sel == 0 ? BLUE : DBLUE); textc(95, 147, "NOT YET", WHITE, 2, 0); rectf(170, 140, 110, 22, sel == 1 ? RED : DBLUE); textc(225, 147, "REBUILD", WHITE, 2, 0);
  recto(sel == 0 ? 40 : 170, 140, 110, 22, YELLOW);
  (void)confirmKind;
}
static void scene_welcome(u32 pr) {
  if (pr & SELK) { scene = SC_HANGAR; sel = 0; SV.welcomed = 1; dirty = 1; snd(SND_MENU); return; }
  bg(); textc(SW_W / 2, 16, "SCRAPWING", YELLOW, 4, 1);
  draw_preview(70, 46, 180, 110);
  textc(SW_W / 2, 164, "BANDIT THE RACCOON HAS A SHOPPING CART,", WHITE, 1, 0);
  textc(SW_W / 2, 173, "A PLANK RAMP AND A DREAM. LAUNCH, FLY FAR,", WHITE, 1, 0);
  textc(SW_W / 2, 182, "AND SPEND WHAT YOU EARN ON BETTER JUNK.", WHITE, 1, 0);
  if ((int)(T * 2) & 1) textc(SW_W / 2, 206, "PRESS PLAY TO START", YELLOW, 2, 1);
}
static void scene_flight(u32 btn, u32 pr, float dt) {
  if ((pr & SW_LEFT) && R.phase != 2 && !R.isover) { scene = SC_PAUSE; sel = 0; return; }
  if (!R.isover) run_update((int)btn, (int)pr, flightWheel, dt);
  for (int i = 0; i < nfl; i++) FL[i].life -= dt; while (nfl && FL[0].life <= 0) { for (int i = 1; i < nfl; i++) FL[i - 1] = FL[i]; nfl--; }
  if (toastT > 0) toastT -= dt;
  draw_world(); draw_hud();
  if (R.isover) { R.endT += dt; if (R.endT > 1.4f || R.crash) { finish_run(); scene = SC_RESULT; } }
}

/* ================= public API ================= */
void sw_init(uint32_t seed) {
  rs = seed | 1u; wheelAcc = 0; build_goals(); fresh_save();
  scene = SC_WELCOME;
}
void sw_wheel(int ticks) { wheelAcc += ticks; }
void sw_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  u32 pr = btn & ~prevBtn;
  prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  /* menus move one line per 3 ticks (16 lines per turn); flights get every tick */
  if (scene == SC_FLIGHT) { flightWheel = wh; menuAcc = 0; nav = 0; }
  else { flightWheel = 0; menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; }
  switch (scene) {
    case SC_WELCOME: if (SV.welcomed) { scene = SC_HANGAR; scene_hangar(0); } else scene_welcome(pr); break;
    case SC_HANGAR: scene_hangar(pr); break; case SC_SHOP: scene_shop(pr); break; case SC_GOALS: scene_goals(pr); break;
    case SC_RECORDS: scene_records(pr); break; case SC_REBUILD: scene_rebuild(pr); break; case SC_HELP: scene_help(pr); break;
    case SC_CARDS: scene_cards(pr); break; case SC_FLIGHT: scene_flight(btn, pr, dt); break; case SC_PAUSE: scene_pause(pr); break;
    case SC_RESULT: scene_result(pr); break; case SC_CONFIRM: scene_confirm(pr); break; case SC_COMBOS: scene_combos(pr); break;
  }
}
void sw_set_lowfx(int on) { lowfx = on; }
uint8_t *sw_save_data(void) { return (uint8_t *)&SV; }
uint32_t sw_save_size(void) { return sizeof SV; }
int sw_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int sw_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  for (int i = 0; i < NU; i++) if (SV.lv[i] >= UPS[i].n) SV.lv[i] = (u8)(UPS[i].n - 1);
  if (SV.ghostN > GHOSTN) SV.ghostN = 0;
  fix_equip();
  scene = SV.welcomed ? SC_HANGAR : SC_WELCOME; return 1;
}
/* test hooks for the desktop harness */
#ifdef SW_TEST
void *swt_run(void) { return &R; }
int swt_scene(void) { return scene; }
void swt_set_level(int k, int l) { SV.lv[k] = (u8)l; }
void swt_set_cash(uint32_t c) { SV.cash = c; }
void swt_dump(void) { printf("x%.0f y%.1f vx%.2f vy%.2f gr%d hook%d fuel%.2f ang%.2f pend%.2f isover%d endT%.2f phase%d nearB%d skips%d\n", R.x, R.y, R.vx, R.vy, R.ground, R.hook, R.fuel, R.ang, R.pend, R.isover, R.endT, R.phase, R.nearBalloon, R.skips); }
float swt_x(void) { return R.x; } float swt_y(void) { return R.y; } int swt_over(void) { return R.isover; } float swt_meter(void) { return R.meter; } int swt_phase(void) { return R.phase; }
void swt_spawn_all(void) { for (int t = 0; t < NIT; t++) { Item *it = new_item(t, R.x + (30 + t * 24) / R.cams, R.y + ((t % 3) - 1) * 25 / R.cams); it->val = 5; } }
uint32_t swt_bot(void) {
  if (scene != SC_FLIGHT) return 0;
  if (R.phase == 0) { uint32_t b = 0; if (R.aim < 44) sw_wheel(-1); if (R.aim > 46) sw_wheel(1); if (fabs_(R.meter - 0.87f) < 0.04f) b |= SW_PLAY; return b; }
  float vang = atan2_(R.vy, R.vx - R.wind), des; uint32_t b = 0;
  if (R.fuel > 0 && R.st.thrust > 0) { des = 60 * D2R; b |= SW_CENTER; } else des = vang + R.st.stall * 0.15f;
  if (R.y < 40 && R.vy < 0) des = vang + R.st.stall * 0.6f;
  float d = wrap(des - R.pend - R.ang); if (d > 0.1f) sw_wheel(-1); if (d < -0.1f) sw_wheel(1);
  if (R.nitro > 0 && R.fuel <= 0 && ((int)(R.t * 10) & 1)) b |= SW_PLAY;
  return b;
}
void swt_buy_cheapest(void) { for (int n = 0; n < 60; n++) { int best = -1; u32 bc = 0xffffffffu; static const int core[] = { 0, 2, 3, 4, 5, 1, 6, 7, 9, 10, 11, 12 }; for (int i = 0; i < 12; i++) { u32 c = up_cost(core[i]); if (c < bc) { bc = c; best = core[i]; } } if (best >= 0 && SV.cash >= bc) buy_up(best); else break; } }
float swt_maxx(void) { return R.maxX; } float swt_maxalt(void) { return R.maxAlt; } u32 swt_total(void) { return RES.total; }
void swt_goto_hangar(void) { scene = SC_HANGAR; sel = 0; }
uint32_t swt_runs(void) { return SV.life[L_RUNS]; } uint32_t swt_cash(void) { return SV.cash; }
#endif

#endif /* !SW_NATIVE */

#ifndef SW_VM
const uint8_t *sw_framebuffer(void) { return fb; }
#define TILE 16
#define TCX (SW_W / TILE)
#define TCY (SW_H / TILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
void sw_force_full(void) { tilesValid = 0; }
int sw_dirty_rects(SwRect *out, int max) {
  int n = 0, full = !tilesValid;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * TILE * SW_W + tx * TILE;
      for (int r = 0; r < TILE; r++, p += SW_W) for (int q = 0; q < 16; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
      u32 *slot = &tileHash[ty * TCX + tx]; d[tx] = (u8)(full || *slot != hsh); *slot = hsh;
    }
    for (int tx = 0; tx < TCX; tx++) {
      if (!d[tx]) continue; int e = tx; while (e + 1 < TCX && d[e + 1]) e++;
      int merged = 0; /* grow a rectangle from the row above with the same span */
      for (int k = 0; k < n && !merged; k++) if (out[k].x == tx * TILE && out[k].w == (e - tx + 1) * TILE && out[k].y + out[k].h == ty * TILE) { out[k].h += TILE; merged = 1; }
      if (!merged) { if (n >= max) full = 2; else { out[n].x = (u16)(tx * TILE); out[n].y = (u16)(ty * TILE); out[n].w = (u16)((e - tx + 1) * TILE); out[n].h = TILE; n++; } }
      tx = e;
    }
  }
  tilesValid = 1;
  if (full == 2 || (full && max > 0)) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = SW_W; out[0].h = SW_H; return 1; }
  return n;
}
const uint32_t *sw_palette(void) { return PAL; }
const uint16_t *sw_palette565(void) {
  if (!PAL565[1]) for (int i = 0; i < 32; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
  return PAL565;
}
#ifdef SW_NATIVE
static unsigned char *vm_mem;
#include "vm.h"
#endif
/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  cbuf__p = (void *)(memory + at); at += (sizeof *cbuf__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  *(void **)&csurf = (void *)cbuf;
  *(void **)&scr = (void *)fb;
#ifdef SW_NATIVE
  vm_mem = memory + at; at += (VM_MEM + 15) & ~15u;
#endif
  return at;
}
#endif
