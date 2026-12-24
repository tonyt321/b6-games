/* Twirldrop engine. See td.h. Plain C99, single file, no libc, no heap.
 * A ball bounces on a tall tower of round platforms. Each platform has an open gap, and some have red hot patches.
 * Spin the wheel to turn the tower so the ball drops through the gaps, all the way down to the goal. */
#include "td.h"

/* ================= palette ================= */
/* entries 0..15 are the only ones the still backdrop uses (it is cached at 4 bits per pixel) */
static const uint32_t PAL[32] = {
  0x0c0a1a, 0x1a1636, 0x2a2452, 0x3c3470, 0x564c92, 0x7e74b8, 0xd8d0f0, 0xfaf8ff,
  0x5a5a70, 0x8888a0, 0xb8b8cc, 0xe4e4f0, 0x2e2e40, 0x44445a, 0xffd84a, 0x100c20,
  0x2ec4b6, 0x1a8a80, 0x9af0e6, 0xff4a4a, 0xa02030, 0xff9a8a, 0xffa53a, 0xffe08a,
  0x4ad86a, 0x22904a, 0xc0ff9a, 0xff6ad5, 0x9a3a8a, 0x5a9aff, 0x2a5ab0, 0xfff4c0 };
enum { INK, SKY1, SKY2, SKY3, SKY4, SKY5, SKYL, WHITE, POLED, POLEM, POLEL, POLEH, DARK1, DARK2, GOLD, BAR,
  TEAL, TEALD, TEALL, RED, REDD, REDL, ORA, ORAL, GRN, GRND, GRNL, PINK, PINKD, BLU, BLUD, CREAM };
#define UI_BOX SKY1
#define UI_EDGE SKY5
#define UI_EDGE2 SKY2
#define UI_SEL SKY3
#define UI_SELE SKYL
#define UI_TXT SKY5
#define UI_HI WHITE
#define UI_TITLE GOLD
#define UI_ACC TEALL
typedef struct { uint32_t magic; uint16_t ver; uint8_t mute, tips; uint32_t best, bestLvl, runs, playSec, total, pad; } Save;
static Save SV; static int dirty = 0;
#define MAGIC 0x54445250u  /* "TDRP" */
#define VER 1
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER, SC_HELP };
/* ---- shared engine part (math, drawing, text, sound, menus); the game's own part follows below ---- */
#ifdef TD_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
#if defined(TD_FREESTANDING)
void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#endif
typedef uint8_t u8; typedef int8_t i8; typedef int16_t i16; typedef uint16_t u16; typedef int32_t i32; typedef uint32_t u32;
#define W_ TD_W
#define H_ TD_H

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
static float signf(float x) { return x > 0 ? 1.f : x < 0 ? -1.f : 0.f; }
static float wrap(float a) { return a - TAU * floor_((a + PI) / TAU); }   /* to -PI..PI */
static float norm_a(float a) { a = wrap(a); return a < 0 ? a + TAU : a; } /* to 0..TAU */
static float angdiff(float a, float b) { return wrap(a - b); }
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
static u32 rs = 1;   /* test noise only */
static float rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs >> 8) * (1.f / 16777216.f); }
static float hash2(i32 i, i32 j) { u32 h = (u32)i * 374761393u + (u32)j * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return (h >> 8) * (1.f / 16777216.f); }
static u32 grs = 1;  /* the game's own random numbers */
static u32 grng(void) { u32 x = grs ? grs : 1; x ^= x << 13; x ^= x >> 17; x ^= x << 5; grs = x; return x; }
static float gr01(void) { return (grng() >> 8) * (1.f / 16777216.f); }
static int grand(int n) { return n > 0 ? (int)((grng() >> 8) % (u32)n) : 0; }

/* ================= strings ================= */
static char *scat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; return d; }
static void sputi(char *d, i32 v, int commas) {
  char t[16]; int n = 0, neg = v < 0; u32 u = neg ? (u32)(-v) : (u32)v;
  do { if (commas && n && (n % 4 == 3)) t[n++] = ','; t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
  while (*d) d++; if (neg) *d++ = '-'; while (n) *d++ = t[--n]; *d = 0;
}
static void sputu(char *d, u32 u) { char t[16]; int n = 0; do { if (n && (n % 4 == 3)) t[n++] = ','; t[n++] = (char)('0' + u % 10); u /= 10; } while (u); while (*d) d++; while (n) *d++ = t[--n]; *d = 0; }
static void sdur(char *b, float sec) { u32 t = (u32)(sec * 10); sputu(b, t / 10); scat(b, "."); sputi(b, (i32)(t % 10), 0); scat(b, "S"); }

/* ================= framebuffer and drawing ================= */
static u16 PAL565[32];
static u8 (*fb__p)[W_ * H_];
#define fb (*fb__p)

static const u8 BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
static void pset(int x, int y, int c) { if ((unsigned)x < (unsigned)W_ && (unsigned)y < (unsigned)H_) fb[y * W_ + x] = (u8)c; }
static void hline(int x0, int x1, int y, int c) {
  if ((unsigned)y >= (unsigned)H_) return; if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
  x0 = maxi(0, x0); x1 = mini(W_ - 1, x1); u8 *p = fb + y * W_; for (int x = x0; x <= x1; x++) p[x] = (u8)c;
}
static void vline(int x, int y0, int y1, int c) { if (y0 > y1) { int t = y0; y0 = y1; y1 = t; } for (int y = y0; y <= y1; y++) pset(x, y, c); }
static void rectf(int x, int y, int w, int h, int c) { for (int j = 0; j < h; j++) hline(x, x + w - 1, y + j, c); }
static void recto(int x, int y, int w, int h, int c) { hline(x, x + w - 1, y, c); hline(x, x + w - 1, y + h - 1, c); for (int j = 0; j < h; j++) { pset(x, y + j, c); pset(x + w - 1, y + j, c); } }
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
static void circo(int cx, int cy, int r, int c) {
  int n = 8 + r * 7; if (n > 900) n = 900;
  for (int i = 0; i < n; i++) { float a = TAU * i / n; pset(cx + (int)(cos_(a) * r + (cos_(a) > 0 ? 0.5f : -0.5f)), cy + (int)(sin_(a) * r + (sin_(a) > 0 ? 0.5f : -0.5f)), c); }
}
/* a thick line with round ends (a capsule), radius rr */
static void thick(float x0, float y0, float x1, float y1, float rr, int c) {
  int minx = (int)(minf(x0, x1) - rr - 1), maxx = (int)(maxf(x0, x1) + rr + 1), miny = (int)(minf(y0, y1) - rr - 1), maxy = (int)(maxf(y0, y1) + rr + 1);
  float dx = x1 - x0, dy = y1 - y0, L2 = dx * dx + dy * dy, r2 = rr * rr;
  for (int y = maxi(0, miny); y <= mini(H_ - 1, maxy); y++) for (int x = maxi(0, minx); x <= mini(W_ - 1, maxx); x++) {
    float px = x - x0, py = y - y0, t = L2 > 0 ? clampf((px * dx + py * dy) / L2, 0, 1) : 0, ex = px - t * dx, ey = py - t * dy;
    if (ex * ex + ey * ey <= r2) fb[y * W_ + x] = (u8)c;
  }
}
/* filled ring band between r0 and r1; colfn(angle) gives the colour there, or -1 for nothing.
 * Angle 0 = right, growing clockwise (screen y down). */
typedef int (*AngleCol)(float a, void *u);
static void ring_band(int cx, int cy, float r0, float r1, AngleCol colfn, void *u) {
  if (r1 < 0.5f) return; if (r0 < 0) r0 = 0;
  int R = (int)(r1 + 1.5f);
  float r0s = r0 * r0, r1s = r1 * r1;
  for (int dy = -R; dy <= R; dy++) {
    int y = cy + dy; if ((unsigned)y >= (unsigned)H_) continue;
    float yy = (float)dy * dy; if (yy > r1s) continue;
    float xo = sqrt_(r1s - yy), xi = yy < r0s ? sqrt_(r0s - yy) : -1;
    int a0 = (int)(xo + 0.5f), b0 = xi < 0 ? -1 : (int)(xi + 0.5f);
    for (int side = 0; side < 2; side++) {
      int from = side ? b0 + 1 : -a0, to = side ? a0 : -(b0 + 1);
      if (b0 < 0) { if (side) continue; from = -a0; to = a0; }
      for (int dx = from; dx <= to; dx++) {
        int x = cx + dx; if ((unsigned)x >= (unsigned)W_) continue;
        int c = colfn(atan2_((float)dy, (float)dx), u);
        if (c >= 0) fb[y * W_ + x] = (u8)c;
      }
    }
  }
}

/* ================= text: 3x5 glyphs smoothed up to 6x10 (Scale2x), 8x12 cell; sc multiplies ================= */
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
static int glyph(char ch) { if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32); for (int i = 0; FONT[i]; i++) if (FONT[i] == ch) return i; return 0; }
static u8 (*MED__p)[64][10];
#define MED (*MED__p)
 static int medReady = 0;
static void build_med(void) {
  for (int gi = 0; gi < 64; gi++) {
    const char *g = GLY[gi];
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
#define CW 8
#define LH 12
static int text(int x, int y, const char *s, int c, int sc) {
  if (!medReady) build_med();
  int x0 = x;
  for (; *s; s++) {
    if (*s == '\n') { y += LH * sc; x = x0; continue; }
    if (x > -CW * sc && x < W_) { const u8 *g = MED[glyph(*s)];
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
static int textw(int x, int y, const char *s, int c, int maxc) { char L[8][44]; int n = wrapt(s, maxc, L, 8); for (int i = 0; i < n; i++) text(x, y + i * LH, L[i], c, 1); return y + n * LH; }

/* ================= still backdrop cache: 4 bits per pixel, palette entries 0..15 only ================= */
static u8 (*bgc__p)[W_ * H_ / 2];
#define bgc (*bgc__p)

static void bg_store(void) { for (int i = 0; i < W_ * H_; i += 2) bgc[i >> 1] = (u8)((fb[i] & 15) | ((fb[i + 1] & 15) << 4)); }
static void bg_restore(void) {
  u32 *d = (u32 *)fb; const u8 *s = bgc;
  for (int i = 0; i < W_ * H_ / 4; i++, s += 2) d[i] = (u32)(s[0] & 15) | ((u32)(s[0] >> 4) << 8) | ((u32)(s[1] & 15) << 16) | ((u32)(s[1] >> 4) << 24);
}

/* ================= sound queue ================= */
/* 1 click, 2 tick, 4 start, 5 chime, 6 bounce, 7 crash, 9 level up, 10 thud, 11 game over, 12 new best / cleared, 13 sparkle */
static int sndq[16], sndh = 0, sndt = 0, muted = 0;
static void snd(int s) { int n = (sndt + 1) & 15; if (n == sndh) return; sndq[sndt] = s; sndt = n; }

/* ================= little effects ================= */
#define MAXFX 64
typedef struct { float x, y, vx, vy, t, life; u8 c, on; } Fx;
typedef struct { float x, y, t; char s[12]; u8 c, on; } Pop;
static Fx (*FX__p)[MAXFX];
#define FX (*FX__p)
 static Pop POPS[6];
static void popup(float x, float y, const char *s, int c) {
  for (int i = 0; i < 6; i++) if (!POPS[i].on) { Pop *p = &POPS[i]; p->on = 1; p->x = x; p->y = y; p->t = 0; p->c = (u8)c; p->s[0] = 0; scat(p->s, s); return; }
}
static void burst(float x, float y, int n, int c1, int c2, float spd) {
  for (int k = 0; k < n; k++) for (int i = 0; i < MAXFX; i++) if (!FX[i].on) {
    Fx *f = &FX[i]; float a = gr01() * TAU, s = spd * (0.4f + 0.6f * gr01());
    f->on = 1; f->x = x; f->y = y; f->vx = cos_(a) * s; f->vy = sin_(a) * s; f->t = 0; f->life = 0.25f + 0.25f * gr01(); f->c = (u8)(k & 1 ? c2 : c1); break;
  }
}
static void fx_update(float dt, float grav) {
  for (int i = 0; i < MAXFX; i++) if (FX[i].on) { Fx *f = &FX[i]; f->t += dt; f->vy += grav * dt; f->x += f->vx * dt; f->y += f->vy * dt; if (f->t > f->life) f->on = 0; }
  for (int i = 0; i < 6; i++) if (POPS[i].on) { POPS[i].t += dt; POPS[i].y -= 20 * dt; if (POPS[i].t > 0.7f) POPS[i].on = 0; }
}
static void fx_draw(float oy) {
  for (int i = 0; i < MAXFX; i++) if (FX[i].on) { int x = (int)FX[i].x, y = (int)(FX[i].y - oy); rectf(x, y, 2, 2, FX[i].c); }
  for (int i = 0; i < 6; i++) if (POPS[i].on) textc((int)POPS[i].x, (int)(POPS[i].y - oy) - 5, POPS[i].s, POPS[i].c, 1, 1);
}
static void fx_clear(void) { memset(FX, 0, sizeof FX); memset(POPS, 0, sizeof POPS); }

/* ================= panels and menus ================= */
static void panel(int x, int y, int w, int h) { rectf(x + 3, y + 3, w, h, 0); rectf(x, y, w, h, UI_BOX); recto(x, y, w, h, UI_EDGE); recto(x + 1, y + 1, w - 2, h - 2, UI_EDGE2); }
static void menu(int x, int y, int w, const char *const *items, int n, int cur) {
  for (int i = 0; i < n; i++) {
    int yy = y + i * 16;
    if (i == cur) { rectf(x + 4, yy - 3, w - 8, 16, UI_SEL); recto(x + 4, yy - 3, w - 8, 16, UI_SELE); }
    textc(x + w / 2, yy, items[i], i == cur ? UI_HI : UI_TXT, 1, i == cur);
  }
}

/* scene state shared with the game's own part */
static int scene, sel, menuAcc, helpPage, newBest, newLvl;
static float T, overT;

/* ================= the game ================= */
#define GAME_NAME "TWIRLDROP"
#define GAME_TAG "TURN THE TOWER, DROP THE BALL"
#define OVER_HEAD "THE BALL IS OUT"
#define LVL_WORD "BEST TOWER"
static const char *const HELP[][4] = {
  { "HOW TO PLAY", "THE BALL KEEPS BOUNCING. SPIN THE WHEEL TO TURN THE TOWER UNDER IT.",
    "LINE UP A GAP AND THE BALL DROPS TO THE NEXT PLATFORM. REACH THE GOLD PLATFORM AT THE BOTTOM.", "DON'T LAND ON RED. THREE BALLS. << PAUSES." },
  { "FIRE BALL", "DROP THROUGH THREE PLATFORMS WITHOUT A BOUNCE AND THE BALL CATCHES FIRE.",
    "A FIRE BALL SMASHES THE NEXT PLATFORM IT LANDS ON, RED OR NOT.", "DROPS IN A ROW SCORE MORE. EACH TOWER IS TALLER." } };
#define NHELP 2

#define CX 160
#define RX 92.f             /* platform radii on screen */
#define RY 20.f
#define TH 7                /* platform edge thickness */
#define HOLE 0.22f          /* the pole, as a share of the radius */
#define FRONT 0.6f          /* where the ball touches, as a share of the radius */
#define BR 7.f
#define SPACING 80.f
#define GRAV 900.f
#define BOUNCE 300.f        /* bounce speed: about 50 px high */
#define VMAX 560.f
#define NSEG 12
#define MAXPL 40
#define TICK_ANG (TAU / TD_WHEEL_TICKS)
#define BALLA (PI * 0.5f)   /* the ball sits at the front of the tower */

typedef struct { float y, off, spin; u8 seg[NSEG]; u8 gone, finish, splat; float splatA, breakT; } Plat;   /* seg 0 gap, 1 solid, 2 red */
static Plat (*PL__p)[MAXPL];
#define PL (*PL__p)
 static int nPl;
static float rot, by, bvy, camY, camTarget, rt, deadT, clearT, bannerT, tipT, squashT, fireGlow;
static int level, lives, streak, passedRun, nextPl;
static u32 score;
static char bannerBuf[24];
static const char *tipText;
static float stLevelTime = 0, stLevelSum = 0; static int stLevels = 0, stDeaths = 0, stSmash = 0, stMaxBounces = 0, bouncesHere = 0;

static float surf(int i) { return PL[i].y + RY * FRONT; }
static int seg_at(const Plat *p, float worldA) { int s = (int)(norm_a(worldA - rot - p->off) / (TAU / NSEG)); return s >= NSEG ? NSEG - 1 : s; }
static void build_tower(void) {
  nPl = mini(MAXPL, 9 + level * 2);
  float off = gr01() * TAU;
  for (int i = 0; i < nPl; i++) {
    Plat *p = &PL[i]; memset(p, 0, sizeof *p); p->y = 80.f + i * SPACING; p->off = off; off += 0.6f + gr01() * 2.4f;
    if (i == nPl - 1) { p->finish = 1; for (int s = 0; s < NSEG; s++) p->seg[s] = 1; continue; }
    for (int s = 0; s < NSEG; s++) p->seg[s] = 1;
    int gw = level <= 1 ? 3 : level <= 3 ? 2 + (gr01() < 0.5f) : 2; if (level >= 5 && gr01() < minf(0.6f, 0.08f * level)) gw = 1;
    if (i == 0) gw = 3;
    int g0 = grand(NSEG); for (int k = 0; k < gw; k++) p->seg[(g0 + k) % NSEG] = 0;
    if (level >= 3 && gr01() < 0.3f) { int g1 = (g0 + NSEG / 2) % NSEG; p->seg[g1] = 0; }   /* a second gap across */
    int nred = i == 0 ? 0 : level <= 1 ? (gr01() < 0.35f) : mini(5, 1 + level / 3 + grand(2));
    if (level >= 6 && i > 0 && gr01() < 0.3f) p->spin = (gr01() < 0.5f ? -1 : 1) * minf(0.7f, 0.25f + 0.03f * level);   /* this one turns by itself */
    for (int k = 0, tries = 0; k < nred && tries < 40; tries++) { int s = grand(NSEG); if (p->seg[s] == 1) { p->seg[s] = 2; k++; } }
  }
  /* fairness: under every gap, the platform below has no red, so a plain drop never lands on red */
  for (int i = 0; i + 1 < nPl; i++) for (int s = 0; s < NSEG; s++) if (!PL[i].seg[s]) {
    float a = PL[i].off + (s + 0.5f) * TAU / NSEG;
    for (int d = -1; d <= 1; d++) { Plat *q = &PL[i + 1]; int t = ((int)(norm_a(a - q->off) / (TAU / NSEG)) + d + NSEG) % NSEG; if (q->seg[t] == 2) q->seg[t] = 1; }
  }
  nextPl = 0;
}
static void set_banner(const char *s) { bannerBuf[0] = 0; scat(bannerBuf, s); bannerT = 1.5f; }
static void place_ball(void) { by = surf(nextPl) - BR - 30; bvy = 0; camTarget = camY = PL[nextPl].y - 104; }
static void start_level(void) { build_tower(); rot = 0; place_ball(); streak = 0; deadT = clearT = -1; char b[16]; b[0] = 0; scat(b, "TOWER "); sputi(b, level, 0); set_banner(b); stLevelTime = 0; }
static void game_boot(void) { level = 1; lives = 3; build_tower(); place_ball(); }
static void game_reset(void) {
  level = 1; lives = 3; score = 0; rt = 0; tipT = 0; tipText = 0; passedRun = 0; fx_clear(); start_level();
  if (!(SV.tips & 1)) { tipText = "SPIN THE WHEEL TO TURN THE TOWER"; tipT = 5; SV.tips |= 1; dirty = 1; }
}
static u32 run_score(void) { return score; }
static int run_level(void) { return level; }
static void over_lines(char *a, char *b) { scat(a, "REACHED TOWER "); sputi(a, level, 0); scat(b, "DROPS "); sputi(b, passedRun, 0); scat(b, "  PLAYED "); sdur(b, rt); }
static int game_music_play(void) { return 2 + mini(3, (level - 1) / 3); }
static int fire(void) { return streak >= 3; }
static void land_fx(int col) { burst(CX, by + BR, 6, col, WHITE, 50); }
static void break_platform(int i, int col) {
  Plat *p = &PL[i]; p->gone = 1; p->breakT = 0.35f;
  for (int k = 0; k < 14; k++) burst(CX + (gr01() - 0.5f) * RX * 1.6f, p->y + (gr01() - 0.3f) * RY, 1, col, k & 1 ? WHITE : col, 90);
}
static int play_step(u32 pr, u32 held, int wh, float dt) {
  (void)pr; (void)held;
  rot += wh * TICK_ANG;
  if (rot > 60 || rot < -60) rot = wrap(rot);
  fx_update(dt, 300);
  if (bannerT > 0) bannerT -= dt;
  if (tipT > 0) tipT -= dt;
  if (squashT > 0) squashT -= dt;
  for (int i = 0; i < nPl; i++) { if (PL[i].breakT > 0) PL[i].breakT -= dt; if (deadT < 0) PL[i].off += PL[i].spin * dt; }
  camY += (camTarget - camY) * minf(1, dt * 7);
  if (fabs_(camTarget - camY) < 0.5f) camY = camTarget;
  if (deadT >= 0) { deadT -= dt; if (deadT < 0) { if (lives <= 0) return 1;
      /* the red patch that caught the ball cools down, and the ball bounces on */
      Plat *p = &PL[nextPl]; for (int s = 0; s < NSEG; s++) if (p->seg[s] == 2) p->seg[s] = 1; bvy = -BOUNCE; streak = 0; } return 0; }
  if (clearT >= 0) { clearT -= dt; if (clearT < 0) { level++; start_level(); } return 0; }
  rt += dt; stLevelTime += dt;
  fireGlow += dt;
  int n = (int)(dt * 240) + 1; float h = dt / n;
  for (int k = 0; k < n; k++) {
    float oy = by; bvy = minf(VMAX, bvy + GRAV * h); by += bvy * h;
    if (nextPl >= nPl) break;
    Plat *p = &PL[nextPl]; float s = surf(nextPl);
    if (bvy > 0 && oy + BR <= s && by + BR > s) {
      int si = seg_at(p, BALLA), sg = p->seg[si];
      if (p->finish) {
        by = s - BR; bvy = 0; clearT = 1.6f; set_banner("GOAL!"); snd(12); u32 b = 100 * (u32)level; score += b;
        char t[12]; t[0] = 0; scat(t, "+"); sputu(t, b); popup(CX, by - 30, t, GOLD); stLevels++; stLevelSum += stLevelTime;
        if (level % 4 == 0 && lives < 5) { lives++; popup(CX, by - 46, "+1 BALL", GRNL); }
        burst(CX, s, 16, GOLD, ORAL, 90); dirty = 1; return 0;   /* the goal stays put and the ball sits on it */
      }
      if (sg == 0) {   /* through a gap */
        streak++; passedRun++; SV.total++; u32 pts = (u32)level * (u32)mini(streak, 10); score += pts;
        break_platform(nextPl, TEAL); nextPl++; bouncesHere = 0;
        camTarget = PL[mini(nextPl, nPl - 1)].y - 104; snd(streak >= 3 ? 13 : 2);
        if (streak == 3) popup(CX, by - 24, "FIRE!", ORA);
        else if (streak > 1) { char t[8]; t[0] = 0; scat(t, "+"); sputu(t, pts); popup(CX + 40, by - 10, t, CREAM); }
        continue;
      }
      if (fire()) {   /* a fire ball smashes whatever it lands on */
        stSmash++; streak = 0; score += 5 * (u32)level; break_platform(nextPl, ORA); nextPl++; bouncesHere = 0;
        camTarget = PL[mini(nextPl, nPl - 1)].y - 104; snd(7); popup(CX, by - 20, "SMASH!", ORA); continue;
      }
      by = s - BR;
      if (sg == 2) {
        /* the red patch: check the ball was squarely on it (a sliver at the border still counts as safe) */
        float f = norm_a(BALLA - rot - p->off) / (TAU / NSEG); f -= (int)f;
        int l = p->seg[(si + NSEG - 1) % NSEG], r = p->seg[(si + 1) % NSEG];
        if ((f < 0.12f && l != 2) || (f > 0.88f && r != 2)) sg = 1;
      }
      if (sg == 2) { lives--; stDeaths++; deadT = lives > 0 ? 1.0f : 1.5f; bvy = 0; streak = 0; snd(lives > 0 ? 7 : 11); land_fx(RED);
        return 0; }
      bvy = -BOUNCE; streak = 0; squashT = 0.08f; snd(6); bouncesHere++; if (bouncesHere > stMaxBounces) stMaxBounces = bouncesHere;
      p->splat = 1; p->splatA = BALLA - rot - p->off; land_fx(TEALL);
      break;   /* one bounce per step: the ball leaves the surface at once, so it never sits on an edge */
    }
  }
  return 0;
}

/* ================= drawing ================= */
static void draw_backdrop(void) {
  for (int y = 0; y < H_; y++) for (int x = 0; x < W_; x++) {
    int b = BAYER[(y & 3) * 4 + (x & 3)]; float v = (float)y / H_ * 4.2f; int i = (int)v, f = (int)((v - i) * 16);
    static const u8 G[6] = { SKY1, SKY2, SKY3, SKY4, SKY4, SKY4 };
    int c = b < f ? G[i + 1] : G[i];
    if (hash2(x, y) < 0.003f) c = SKYL;
    fb[y * W_ + x] = (u8)c;
  }
  /* the pole: shaded across, plain down its length, so it looks the same however far the camera scrolls */
  int pw = (int)(RX * HOLE);
  for (int x = -pw; x <= pw; x++) { float u = (float)x / pw; int c = u < -0.6f ? POLED : u < -0.1f ? POLEM : u < 0.35f ? POLEL : u < 0.6f ? POLEH : POLEM; if (u > 0.85f) c = POLED; vline(CX + x, 25, H_ - 1, c); }
  rectf(0, 0, W_, 25, BAR); hline(0, W_ - 1, 24, SKY2);
}
static int bgReady = 0;
static void ensure_bg(void) { if (!bgReady) { draw_backdrop(); bg_store(); bgReady = 1; } bg_restore(); }
static const u8 TOPC[3][2] = { { 0, 0 }, { TEAL, TEALL }, { RED, REDL } };
#include "../common/fastangle.h"
/* The disc's shape never changes, so its per-pixel angle and rings are worked out once. */
#define PW_ (2 * (int)RX + 1)
#define PH_ (2 * (int)RY + 1)
static unsigned short (*platAng__p)[PH_][PW_];
#define platAng (*platAng__p)
static u8 (*platFlag__p)[PH_][PW_];   /* 1 drawn, 2 rim (d2 > .78), 4 outer (d2 > .8), 8 inner (d2 < .5) */
#define platFlag (*platFlag__p)
static unsigned short colAng[PW_]; static signed char colY[PW_]; static u8 platReady;
static void plat_tables(void) {
  int pw = (int)(RX * HOLE);
  for (int y = -(int)RY; y <= (int)RY; y++) {
    float ny = y / RY, hw = sqrt_(maxf(0, 1 - ny * ny)) * RX;
    for (int x = -(int)RX; x <= (int)RX; x++) {
      float nx = x / RX, d2 = nx * nx + ny * ny; u8 f = 0;
      if (x >= -(int)hw && x <= (int)hw && d2 <= 1 && !(ny < 0 && x >= -pw && x <= pw) && d2 >= HOLE * HOLE)
        f = 1 | (d2 > 0.78f ? 2 : 0) | (d2 > 0.8f ? 4 : 0) | (d2 < 0.5f ? 8 : 0);
      platFlag[y + (int)RY][x + (int)RX] = f;
      platAng[y + (int)RY][x + (int)RX] = (unsigned short)fa_angle16(y * (int)RX, x * (int)RY);
    }
  }
  for (int x = -(int)RX; x <= (int)RX; x++) {
    float nx = x / RX; if (nx * nx >= 1) { colY[x + (int)RX] = -1; continue; }
    float ny = sqrt_(1 - nx * nx);
    colY[x + (int)RX] = (signed char)(int)(ny * RY);
    colAng[x + (int)RX] = (unsigned short)fa_angle16((int)(ny * 4096), (int)(nx * 4096));
  }
  platReady = 1;
}
static void draw_plat(int i, float sy, int dim) {
  Plat *p = &PL[i];
  if (p->gone && p->breakT <= 0) return;
  int cy = (int)(sy + 0.5f), pw = (int)(RX * HOLE);
  if (p->gone) { /* breaking up: a ring flies outward and fades */
    float k = 1 - p->breakT / 0.35f; int rx = (int)(RX * (1 + 0.35f * k)), ry = (int)(RY * (1 + 0.35f * k));
    int n = 60; for (int i = 0; i < n; i++) { if ((i & 3) >= 3 - (int)(k * 3)) { float a = TAU * i / n; pset(CX + (int)(cos_(a) * rx), cy + (int)(sin_(a) * ry), p->finish ? GOLD : TEALL); } }
    return;
  }
  /* side band first (under the front edge), then the top */
  if (!platReady) plat_tables();
  unsigned ro = (unsigned)(int)(norm_a(rot + p->off) * (65536.f / TAU));
  for (int x = -(int)RX; x <= (int)RX; x++) {
    if (colY[x + (int)RX] < 0) continue;
    int s = (int)((((colAng[x + (int)RX] - ro) & 65535u) * NSEG) >> 16);
    if (!p->seg[s] && !p->finish) continue;
    int c = p->finish ? ORA : p->seg[s] == 2 ? REDD : TEALD; int y0 = cy + colY[x + (int)RX];
    for (int k = 1; k <= TH; k++) pset(CX + x, y0 + k, k == TH ? INK : c);
  }
  int blink = ((int)(T * 6) & 1) && !dim;
  for (int y = -(int)RY; y <= (int)RY; y++) {   /* the pole hides the back of the disc; a hole round it */
    const u8 *fl = platFlag[y + (int)RY]; const unsigned short *an = platAng[y + (int)RY];
    for (int x = -(int)RX; x <= (int)RX; x++) {
      int f = fl[x + (int)RX]; if (!f) continue;
      int c;
      if (p->finish) c = f & 4 ? ORAL : GOLD;
      else {
        unsigned a = ((an[x + (int)RX] - ro) & 65535u) * NSEG; int s = (int)(a >> 16);
        int t = p->seg[s]; if (!t) continue;
        c = TOPC[t][(f & 2) || ((a & 65535u) < 3932u && p->seg[(s + NSEG - 1) % NSEG] != t)];
        if (t == 2 && blink && (f & 8)) c = REDL;
      }
      pset(CX + x, cy + y, c);
    }
  }
  if (p->splat && !p->finish) {   /* a paint mark where the ball last bounced */
    float a = p->splatA + rot + p->off; float sx = CX + cos_(a) * RX * FRONT, s2 = sy + sin_(a) * RY * FRONT;
    if (!(sin_(a) < 0 && fabs_(sx - CX) < pw)) { ellf((int)sx, (int)s2, 4, 1, PINK); pset((int)sx - 5, (int)s2, PINK); pset((int)sx + 4, (int)s2 - 1, PINK); }
  }
}
static void draw_ball(void) {
  int x = CX, y = (int)(by - camY + 0.5f);
  int sq = squashT > 0 ? 2 : 0;
  if (fire()) { for (int k = 1; k <= 3; k++) circf(x + (k & 1) - 1, y - k * 5, (int)BR - k * 2 + 1, k == 1 ? ORA : k == 2 ? ORAL : RED); }
  ellf(x, y + sq, (int)BR + sq, (int)BR - sq, fire() ? ORA : PINK);
  ellf(x - 2, y - 2 + sq, 2, 2 - (sq > 0), fire() ? ORAL : CREAM);
}
static void draw_hud(void) {
  char b[24]; b[0] = 0; sputu(b, score); text(6, 2, b, WHITE, 2);
  b[0] = 0; scat(b, "TOWER "); sputi(b, level, 0); textc(160, 7, b, SKYL, 1, 0);
  for (int i = 0; i < lives && i < 5; i++) { circf(222 + i * 11, 12, 4, PINK); pset(221 + i * 11, 10, CREAM); }
  /* how far down the tower */
  int w = 36, fill = nPl > 1 ? w * mini(nextPl, nPl - 1) / (nPl - 1) : 0; rectf(278, 8, w, 8, DARK1); rectf(278, 8, fill, 8, GOLD); recto(277, 7, w + 2, 10, SKY4);
}
static void draw_tower(void) {
  for (int i = 0; i < nPl; i++) { float sy = PL[i].y - camY; if (sy < -40 || sy > H_ + 30) continue; draw_plat(i, sy, 0); }
}
static void play_draw(void) {
  ensure_bg();
  draw_tower();
  if (!(deadT >= 0 && ((int)(deadT * 10) & 1))) draw_ball();
  fx_draw(camY);
  rectf(0, 0, W_, 24, BAR); hline(0, W_ - 1, 24, SKY2);
  draw_hud();
  if (bannerT > 0) textc(160, 40, bannerBuf, WHITE, 2, 1);
  if (tipT > 0 && tipText) { int w = tw(tipText, 1) + 12; rectf(160 - w / 2, 222, w, 16, INK); textc(160, 225, tipText, GOLD, 1, 0); }
}
static void title_art(float t) {
  ensure_bg();
  rot = t * 0.6f; camY = PL[0].y - 150;
  for (int i = 0; i < 4 && i < nPl; i++) draw_plat(i, PL[i].y - camY, 1);
  float ph = t * 2.2f; ph -= (int)ph; float yy = surf(0) - camY - BR - 4 * 50 * ph * (1 - ph);
  ellf(CX, (int)yy, (int)BR, (int)BR, PINK); ellf(CX - 2, (int)yy - 2, 2, 2, CREAM);
  rectf(0, 24, W_, 56, INK); hline(0, W_ - 1, 23, SKY2); hline(0, W_ - 1, 80, SKY2);
}

#ifdef TD_TEST
float tdt_time(void) { return rt; }
void tdt_level_set(int l) { level = l; start_level(); }
/* autopilot: turns the tower so the ball is over the middle of the nearest gap below */
int tdt_bot(float skill, int *press) {
  *press = 0;
  if (nextPl >= nPl || deadT >= 0 || clearT >= 0) return 0;
  Plat *p = &PL[nextPl]; float best = 1e9f, goal = rot;
  if (p->finish) return 0;
  for (int s = 0; s < NSEG; s++) if (!p->seg[s]) {
    float want = BALLA - p->off - (s + 0.5f) * TAU / NSEG, d = angdiff(want, rot);   /* rot that puts the gap's middle under the ball */
    /* avoid sweeping across red when the ball is low */
    if (fabs_(d) < fabs_(best)) { best = d; goal = rot + d; }
  }
  static float err = 0; static int cnt = 0; if (cnt++ % 15 == 0) err = (rnd() * 2 - 1) * (1 - skill) * 0.5f;
  /* a careful player waits while the ball is about to land and a red patch lies on the way */
  float d = angdiff(goal + err, rot); int t = (int)(d / TICK_ANG + (d > 0 ? 0.5f : -0.5f)), mx = 1 + (int)(skill * 3);
  if (t > mx) t = mx; if (t < -mx) t = -mx;
  if (bvy > 0 && surf(nextPl) - (by + BR) < 25 && skill > 0.35f) {
    float nr = rot + t * TICK_ANG; int sNow = seg_at(p, BALLA); float sv = rot; rot = nr; int sNext = seg_at(p, BALLA); rot = sv;
    if (p->seg[sNext] == 2 && p->seg[sNow] != 2) t = 0;
  }
  if (getenv("TDDBG")) printf("rot %.2f by %.1f surf %.1f next %d seg %d t %d\n", rot, by, surf(nextPl), nextPl, seg_at(p, BALLA), t);
  return t;
}
void tdt_report(void) {
  printf("towers cleared %d, average %.1f s per tower; lives lost %d, smashes %d, most bounces on one platform %d\n", stLevels, stLevels ? stLevelSum / stLevels : 0, stDeaths, stSmash, stMaxBounces);
}
#endif

/* ================= shared screens: title, how to play, pause, game over ================= */
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; }
static void fix_save(void) { if (SV.mute > 1) SV.mute = 0; if (SV.best > 9999999u) SV.best = 0; if (SV.bestLvl > 9999) SV.bestLvl = 0; }   /* a damaged save must not overflow the text buffers */
static int nav_step(int wh) { menuAcc += wh; int n = menuAcc / 3; menuAcc -= n * 3; return n; }
static void begin_run(void) { fx_clear(); newBest = newLvl = 0; SV.runs++; dirty = 1; scene = SC_PLAY; menuAcc = 0; game_reset(); snd(4); }
static void finish_run(void) {
  scene = SC_OVER; sel = 0; overT = 0;
  u32 s = run_score(); if (s > SV.best) { SV.best = s; newBest = 1; }
  if ((u32)run_level() > SV.bestLvl) { SV.bestLvl = (u32)run_level(); newLvl = 1; }
  dirty = 1; snd(newBest ? 12 : 11);
}
static char mi[3][24];
static void draw_title(void) {
  title_art(T);
  textc(160, 30, GAME_NAME, UI_TITLE, 3, 1);
  textc(160, 66, GAME_TAG, UI_ACC, 1, 1);
  mi[0][0] = 0; scat(mi[0], "PLAY");
  mi[1][0] = 0; scat(mi[1], "HOW TO PLAY");
  mi[2][0] = 0; scat(mi[2], SV.mute ? "SOUND: OFF" : "SOUND: ON");
  const char *it[3] = { mi[0], mi[1], mi[2] };
  panel(84, 100, 152, 62);
  menu(84, 108, 152, it, 3, sel);
  char b[40]; b[0] = 0;
  if (SV.best) { scat(b, "BEST "); sputu(b, SV.best); textc(160, 182, b, UI_TITLE, 2, 1); b[0] = 0; scat(b, LVL_WORD); scat(b, " "); sputu(b, SV.bestLvl); textc(160, 208, b, UI_TXT, 1, 1); }
  else textc(160, 190, "SPIN TO PICK, PRESS TO GO", UI_TXT, 1, 1);
}
static void title_update(u32 pr, int wh) {
  int s = nav_step(wh); if (s) { sel = (sel + s % 3 + 3) % 3; snd(1); }
  if (pr & (TD_CENTER | TD_PLAY)) {
    switch (sel) {
      case 0: begin_run(); return;
      case 1: scene = SC_HELP; helpPage = 0; snd(1); break;
      case 2: SV.mute = !SV.mute; muted = SV.mute; dirty = 1; snd(1); break;
    }
  }
}
static void draw_help(void) {
  title_art(T);
  panel(12, 12, 296, 218);
  textc(160, 22, HELP[helpPage][0], UI_TITLE, 2, 1);
  int y = 50;
  for (int k = 1; k < 4; k++) if (HELP[helpPage][k]) y = textw(24, y, HELP[helpPage][k], k == 3 ? UI_TXT : UI_HI, 34) + 8;
  textc(160, 212, helpPage + 1 < NHELP ? "PRESS FOR MORE" : "PRESS TO GO BACK", UI_ACC, 1, 0);
}
static void help_update(u32 pr) {
  if (pr & (TD_CENTER | TD_PLAY)) { if (++helpPage >= NHELP) { scene = SC_TITLE; sel = 1; } snd(1); }
  if (pr & TD_LEFT) { scene = SC_TITLE; sel = 1; snd(1); }
}
static void draw_pause(void) {
  play_draw();
  static const char *it[3] = { "RESUME", "RESTART", "QUIT TO TITLE" };
  panel(84, 74, 152, 92); textc(160, 84, "PAUSED", UI_TITLE, 2, 1); menu(84, 112, 152, it, 3, sel);
}
static void pause_update(u32 pr, int wh) {
  int s = nav_step(wh); if (s) { sel = (sel + s % 3 + 3) % 3; snd(1); }
  if (pr & TD_LEFT) { scene = SC_PLAY; snd(1); return; }
  if (pr & (TD_CENTER | TD_PLAY)) { snd(1); if (sel == 0) scene = SC_PLAY; else if (sel == 1) begin_run(); else { scene = SC_TITLE; sel = 0; } }
}
static void draw_over(void) {
  play_draw();
  panel(40, 34, 240, 186);
  textc(160, 44, OVER_HEAD, UI_ACC, 1, 1);
  char b[48]; b[0] = 0; sputu(b, run_score()); textc(160, 62, b, UI_HI, 3, 1);
  if (newBest) textc(160, 98, "NEW BEST!", UI_TITLE, 2, 1); else { b[0] = 0; scat(b, "BEST "); sputu(b, SV.best); textc(160, 102, b, UI_TXT, 1, 0); }
  char l1[40], l2[40]; l1[0] = l2[0] = 0; over_lines(l1, l2);
  textc(160, 126, l1, UI_HI, 1, 0); textc(160, 142, l2, UI_HI, 1, 0);
  static const char *it[2] = { "PLAY AGAIN", "TITLE" };
  if (overT > 0.7f) menu(40, 172, 240, it, 2, sel);
}
static void over_update(u32 pr, int wh, float dt) {
  overT += dt; fx_update(dt, 0);
  for (int i = 0; i < 6; i++) POPS[i].on = 0;
  if (overT < 0.7f) return;
  int s = nav_step(wh); if (s) { sel = (sel + s % 2 + 2) % 2; snd(1); }
  if (pr & (TD_CENTER | TD_PLAY)) { snd(1); if (sel == 0) begin_run(); else { scene = SC_TITLE; sel = 0; } }
  if (pr & TD_LEFT) { scene = SC_TITLE; sel = 0; snd(1); }
}
static float secAcc = 0;
static void game_tick(u32 pr, u32 held, int wh, float dt) {
  T += dt;
  switch (scene) {
    case SC_TITLE: title_update(pr, wh); break;
    case SC_PLAY:
      if (pr & TD_LEFT) { scene = SC_PAUSE; sel = 0; snd(1); break; }
      secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playSec++; }
      if (play_step(pr, held, wh, dt)) finish_run();
      break;
    case SC_PAUSE: pause_update(pr, wh); break;
    case SC_OVER: over_update(pr, wh, dt); break;
    case SC_HELP: help_update(pr); break;
  }
  switch (scene) {
    case SC_TITLE: draw_title(); break;
    case SC_PLAY: play_draw(); break;
    case SC_PAUSE: draw_pause(); break;
    case SC_OVER: draw_over(); break;
    case SC_HELP: draw_help(); break;
  }
}

/* ================= desktop test hooks ================= */
#ifdef TD_TEST
int tdt_scene(void) { return scene; }
void tdt_start(void) { begin_run(); }
void tdt_scene_set(int s) { scene = s; sel = 0; }
u32 tdt_score(void) { return run_score(); }
int tdt_level(void) { return run_level(); }
#endif

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0;
void td_init(uint32_t seed) {
  rs = seed | 1u; fresh_save(); grs = seed * 2654435761u | 1u;
  for (int i = 0; i < 32; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
  scene = SC_TITLE; sel = 0; menuAcc = 0; T = 0; fix_save(); game_boot();
}
void td_wheel(int ticks) { wheelAcc += ticks; }
void td_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0;
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  muted = SV.mute;
  game_tick(pr, btn, wh, dt);
}
int td_next_sound(void) { if (sndh == sndt) return 0; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return muted ? 0 : s; }
const uint8_t *td_framebuffer(void) { return fb; }
#define DTILE 16
#define TCX (W_ / DTILE)
#define TCY (H_ / DTILE)
static u32 (*tileHash__p)[TCX * TCY];
#define tileHash (*tileHash__p)
 static int tilesValid = 0;
void td_force_full(void) { tilesValid = 0; }
int td_dirty_rects(TDRect *out, int max) {
  int n = 0, full = !tilesValid;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * W_ + tx * DTILE;
      for (int r = 0; r < DTILE; r++, p += W_) for (int q = 0; q < 16; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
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
  if (full == 2 || (full && max > 0)) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = W_; out[0].h = H_; return 1; }
  return n;
}
const uint32_t *td_palette(void) { return PAL; }
const uint16_t *td_palette565(void) { return PAL565; }
uint8_t *td_save_data(void) { return (uint8_t *)&SV; }
uint32_t td_save_size(void) { return sizeof SV; }
int td_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int td_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV); fix_save(); scene = SC_TITLE; sel = 0; return 1;
}
int td_music(void) { return scene == SC_PLAY || scene == SC_PAUSE ? game_music_play() : scene == SC_OVER ? 0 : 1; }

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  PL__p = (void *)(memory + at); at += (sizeof *PL__p + 15) & ~15u;
  FX__p = (void *)(memory + at); at += (sizeof *FX__p + 15) & ~15u;
  bgc__p = (void *)(memory + at); at += (sizeof *bgc__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  platAng__p = (void *)(memory + at); at += (sizeof *platAng__p + 15) & ~15u;
  platFlag__p = (void *)(memory + at); at += (sizeof *platFlag__p + 15) & ~15u;
  platReady = 0;
  return at;
}
