/* Quillspin engine. See qs.h. Plain C99, single file, no libc, no heap.
 * Bristle the porcupine throws quills at a spinning target without hitting the ones already stuck in it. */
#include "qs.h"
#ifdef QS_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(QS_FREESTANDING)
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

/* ================= partial screen updates =================
 * Every frame is drawn in full into fb (cheap), then each 16x16 tile is hashed and compared with the
 * previous frame. Only the changed tiles are reported, merged into rectangles, so the display link
 * (the slow part on an SPI screen) only carries what changed. */
typedef struct { u16 x, y, w, h; } Rect_;
#define DTILE 16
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
static void make565(const u32 *pal, u16 *out) { for (int i = 0; i < 32; i++) { u32 c = pal[i]; out[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); } }
/* sound queue */
static int sndq[16], sndh = 0, sndt = 0, muted = 0;
static void snd(int s) { int n = (sndt + 1) & 15; if (n == sndh) return; sndq[sndt] = s; sndt = n; }
static int pop_sound(void) { if (sndh == sndt) return 0; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return muted ? 0 : s; }

/* ================= palette ================= */
static const u32 PAL[32] = {
  0x0e0b14, 0x1a1a3a, 0x2e2f5e, 0x4c3f86, 0x9a86d6, 0xf2b07a, 0xffd9a8, 0xf8f4ec,
  0x4a2a17, 0x7c4a26, 0xb07a45, 0xdcb07a, 0xd83a3a, 0x8a1c26, 0x52b04a, 0x22562c,
  0x9ad46a, 0x777c88, 0xc5c9d2, 0x3a3d48, 0xefe6d0, 0x3a2a24, 0xf2c440, 0xa87814,
  0x4f7cff, 0x8fe4f0, 0xff9ac0, 0x8a4ad0, 0xf07f2a, 0x5e3a2a, 0x8a5c3e, 0x3a6b3a };
enum { INK, NIGHT, DUSK, VIOLET, LILAC, SUNSET, PEACH, WHITE, WOOD0, WOOD1, WOOD2, WOOD3, RED, RED2, GREEN, DGREEN,
  LEAF, GREY, LGREY, DGREY, QUILL, QTIP, GOLD, GOLD2, BLUE, CYAN, PINK, PURPLE, ORANGE, BROWN, BROWN2, MOSS };
static u16 PAL565[32];

/* ================= constants ================= */
static int CXv = 160;
#define CX CXv
#define CY 96
#define R 30          /* target radius */
#define QL 20         /* how far a stuck quill sticks out */
#define READY_Y 166   /* tip of the quill Bristle holds */
#define GAP 8.f       /* degrees: closer than this to a stuck quill and the throw bounces off */
#define APPLE_HIT 10.f
#define MAXSTUCK 28
#define NSKIN 5
#define NSTYLE 5
#define CONT_COST 10

enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER, SC_HELP };
enum { ST_INTRO, ST_AIM, ST_FLY, ST_CLEAR, ST_FAIL };
enum { P_CONST, P_PULSE, P_SWING, P_STOPGO, P_REVERSE, P_JERK };
enum { K_QUILL, K_THORN };

#define MAGIC 0x5155494cu  /* "QUIL" */
#define VER 1
typedef struct {
  u32 magic; u16 ver; u8 mute, lowfx;
  u16 bestStage, checkpoint;
  u32 bestScore;
  u16 apples, runs;
  u32 applesTotal;
  u8 style, seenHelp, pad[2];
  u32 rng, playT;
} Save;
static Save SV;
static int dirty = 0;
static void mark_save(void) { dirty = 1; }
static const u16 STYLE_AT[NSTYLE] = { 0, 15, 40, 80, 150 };
static const char *STYLE_NAME[NSTYLE] = { "PLAIN", "BERRY", "SKY", "GOLD", "EMBER" };
static const u8 STYLE_C[NSTYLE][2] = { { QUILL, QTIP }, { PINK, PURPLE }, { CYAN, BLUE }, { GOLD, GOLD2 }, { ORANGE, RED2 } };
static int style_open(int i) { return SV.applesTotal >= STYLE_AT[i]; }
static const char *BOSS_NAME[NSKIN] = { "OLD OAK", "TOADSTOOL TOM", "CITRUS SAM", "SUNNY SUE", "MOON ROCK" };

/* ================= run state ================= */
static int scene = SC_TITLE, sel = 0, helpPage = 0, helpFrom = SC_TITLE, nav = 0, menuAcc = 0;
static float T = 0;
static int stage, st; static float stT;
static u32 score; static int runApples, continued, newBest, startStage;
static int left, total, skin, boss, pattern; static float base, rot, rate, dirSign, patT, jerkTo, jerkNext;
typedef struct { float a; u8 k; } Stuck;
static Stuck stuck[MAXSTUCK]; static int nstuck;
typedef struct { float a; u8 alive; } Apple;
static Apple apples[3]; static int napples;
static float flyY, failX, failY, failVX, failVY, failA, flash, throwPose;
typedef struct { float x, y, vx, vy, t, a, va; u8 c, kind; } Bit;  /* kind 0 chip, 1 quill piece */
#define NBITS 40
static Bit (*bits__p)[NBITS];
#define bits (*bits__p)

static u32 grng(void) { u32 x = SV.rng ? SV.rng : 1; x ^= x << 13; x ^= x >> 17; x ^= x << 5; SV.rng = x; return x; }
static float grnd(void) { return (grng() >> 8) * (1.f / 16777216.f); }
static void bit(float x, float y, float vx, float vy, int c, int kind, float a) {
  for (int i = 0; i < NBITS; i++) if (bits[i].t <= 0) { Bit *b = &bits[i]; b->x = x; b->y = y; b->vx = vx; b->vy = vy; b->t = 0.9f + rnd() * 0.4f; b->c = (u8)c; b->kind = (u8)kind; b->a = a; b->va = (rnd() - 0.5f) * 12; return; }
}

/* ================= scenery: drawn the same every frame, so it never needs resending ================= */
static void draw_sky_(int rope) {
  static const u8 BAND[7] = { NIGHT, DUSK, DUSK, VIOLET, VIOLET, LILAC, SUNSET };
  for (int y = 18; y < 206; y++) {
    int b = (y - 18) * 6 / 150; if (b > 5) b = 5; int f = ((y - 18) * 6 * 16 / 150) & 15;
    ditherh(0, SW - 1, y, BAND[b], BAND[b + 1], f);
  }
  static const i16 STAR[10][2] = { { 30, 30 }, { 72, 44 }, { 118, 26 }, { 208, 34 }, { 250, 24 }, { 290, 48 }, { 96, 70 }, { 236, 64 }, { 14, 74 }, { 300, 80 } };
  for (int i = 0; i < 10; i++) pset(STAR[i][0], STAR[i][1], i & 1 ? WHITE : LILAC);
  circf(268, 40, 9, PEACH); circf(272, 37, 8, DUSK);   /* a thin moon */
  /* far hills */
  for (int x = 0; x < SW; x++) { int h = 150 + (int)(10 * sin_(x * 0.03f) + 6 * sin_(x * 0.071f + 1.3f)); vline(x, h, 205, DUSK); }
  for (int x = 0; x < SW; x++) { int h = 170 + (int)(8 * sin_(x * 0.045f + 2.f) + 4 * sin_(x * 0.11f)); vline(x, h, 205, VIOLET); }
  /* trees at the sides */
  for (int s = 0; s < 2; s++) for (int k = 0; k < 3; k++) {
    int tx = s ? 268 + k * 22 : 16 + k * 24 - (k == 2) * 6, top = 70 + ((k * 37 + s * 11) % 40), w = 16 + (k & 1) * 4;
    rectf(tx - 2, top + 50, 5, 206 - top - 50, NIGHT);
    for (int y = top; y < top + 70 && y < 206; y++) { int hw = (y - top) * w / 70 + 2; if (((y - top) % 14) > 10) hw -= 3; hline(tx - hw, tx + hw, y, k == 1 ? NIGHT : DGREEN == 0 ? NIGHT : MOSS); }
  }
  /* ground */
  for (int y = 206; y < SH; y++) hline(0, SW - 1, y, y < 209 ? GREEN : y < 214 ? DGREEN : MOSS);
  for (int x = 3; x < SW; x += 7) { pset(x, 205, GREEN); pset(x + 2, 204, LEAF); }
  for (int x = 10; x < SW; x += 23) { pset(x, 222, DGREEN); pset(x + 9, 232, DGREEN); pset(x + 15, 216, GREEN); }
  /* branch and rope the target hangs from */
  for (int x = 186; x < 300; x++) { int y = 26 + (300 - x) / 18; vline(x, y, y + 4, x & 3 ? BROWN : WOOD0); }
  for (int x = 186; x < 300; x += 9) pset(x, 25 + (300 - x) / 18, LEAF);
  ellf(212, 22, 6, 3, MOSS); ellf(250, 20, 7, 3, DGREEN);
  if (rope) { vline(CX, 32, CY, WOOD3); vline(CX + 1, 32, CY, WOOD1); rectf(CX - 3, 30, 8, 4, WOOD0); }
}
static void draw_sky(void) { draw_sky_(1); }
static void draw_hud(void) {
  rectf(0, 0, SW, 18, NIGHT); hline(0, SW - 1, 17, INK);
  char b[32] = ""; sputi(b, (i32)score, 1); text(6, 4, b, WHITE, 1);
  b[0] = 0; scat(b, "STAGE "); sputi(b, stage, 0); textc(160, 4, b, PEACH, 1, 0);
  circf(286, 8, 5, RED); pset(284, 6, PINK); vline(286, 1, 3, WOOD0); pset(288, 2, LEAF); pset(289, 2, LEAF);
  b[0] = 0; sputi(b, SV.apples, 0); textr(314, 4, b, WHITE, 1);
}
static void draw_dots(void) {
  int g = (stage - 1) / 5, in = (stage - 1) % 5;
  for (int i = 0; i < 5; i++) {
    int x = 136 + i * 12, y = 26, c = i < in ? GOLD : i == in ? WHITE : DGREY;
    if (i == 4) { star7(x - 3, y - 3, i <= in ? (i == in ? RED : GOLD) : DGREY); }
    else circf(x, y, 3, c);
  }
  (void)g;
}
/* ---- the target ---- */
static void polar(float deg, float r, int *x, int *y) { float a = deg * D2R; *x = CX + iround(cos_(a) * r); *y = CY + iround(sin_(a) * r); }
static void spoke(float deg, float r0, float r1, int c) { int x0, y0, x1, y1; polar(deg, r0, &x0, &y0); polar(deg, r1, &x1, &y1); thick(x0, y0, x1, y1, c); }
static void draw_target_face(int sk, float rotDeg, int cx, int cy) {
  /* everything centred and round is the same at any angle, so only the marks near the rim change as it spins */
  (void)cx; (void)cy;
  int x, y;
  switch (sk) {
    case 0: /* log */
      circf(CX, CY, R, WOOD0); circf(CX, CY, R - 2, WOOD1); circf(CX, CY, R - 4, WOOD2);
      ring(CX, CY, 20, WOOD1); ring(CX, CY, 13, WOOD1); ring(CX, CY, 6, WOOD1); circf(CX, CY, 2, WOOD0);
      for (int k = 0; k < 3; k++) { polar(rotDeg + k * 120 + 20, 23, &x, &y); rectf(x - 1, y - 1, 3, 3, WOOD0); pset(x, y, WOOD3); }
      for (int k = 0; k < 2; k++) spoke(rotDeg + k * 180 + 75, 15, 24, WOOD3);
      break;
    case 1: /* mushroom cap */
      circf(CX, CY, R, RED2); circf(CX, CY, R - 2, RED); ring(CX, CY, 9, RED2); circf(CX, CY, 4, PINK);
      for (int k = 0; k < 5; k++) { polar(rotDeg + k * 72, 19, &x, &y); circf(x, y, 4, WHITE); pset(x - 1, y - 1, LGREY); }
      break;
    case 2: /* orange slice */
      circf(CX, CY, R, ORANGE); circf(CX, CY, R - 3, PEACH); circf(CX, CY, R - 5, ORANGE); circf(CX, CY, 5, PEACH);
      for (int k = 0; k < 8; k++) spoke(rotDeg + k * 45, 8, R - 6, PEACH);
      break;
    case 3: /* sunflower */
      for (int k = 0; k < 12; k++) { int x0, y0, x1, y1, x2, y2; polar(rotDeg + k * 30 - 11, 20, &x0, &y0); polar(rotDeg + k * 30 + 11, 20, &x1, &y1); polar(rotDeg + k * 30, R, &x2, &y2); trif(x0, y0, x1, y1, x2, y2, k & 1 ? GOLD : GOLD2 == 0 ? GOLD : GOLD); }
      circf(CX, CY, 19, WOOD0); circf(CX, CY, 17, BROWN); ring(CX, CY, 11, WOOD0); ring(CX, CY, 5, WOOD0);
      for (int k = 0; k < 12; k++) { polar(rotDeg + k * 30 + 15, 14, &x, &y); pset(x, y, GOLD2); }
      break;
    default: /* moon rock */
      circf(CX, CY, R, GREY); circf(CX, CY, R - 2, LGREY); ring(CX, CY, 16, GREY);
      for (int k = 0; k < 4; k++) { polar(rotDeg + k * 90 + 30, 20 - (k & 1) * 3, &x, &y); circf(x, y, 3 + (k & 1), GREY); pset(x - 1, y - 1, DGREY); }
      break;
  }
}
static void draw_quill_at(float screenDeg, int k, int glow) {
  if (k == K_THORN) { spoke(screenDeg - 1.5f, R - 2, R + 15, GREY); spoke(screenDeg + 1.5f, R - 2, R + 13, DGREY); spoke(screenDeg, R + 2, R + 13, LGREY); spoke(screenDeg, R + 13, R + 17, INK); return; }
  const u8 *c = STYLE_C[SV.style < NSTYLE ? SV.style : 0];
  spoke(screenDeg, R - 2, R + QL - 6, glow ? WHITE : c[0]); spoke(screenDeg, R + QL - 6, R + QL, c[1]);
}
static void draw_apples(void) {
  for (int i = 0; i < napples; i++) if (apples[i].alive) {
    int x, y; polar(apples[i].a + rot, R + 7, &x, &y);
    circf(x, y, 5, RED2); circf(x, y, 4, RED); pset(x - 2, y - 2, PINK); pset(x - 1, y - 2, PINK);
    int sx, sy; polar(apples[i].a + rot, R + 13, &sx, &sy); line(x, y - 3, sx, sy, WOOD0); pset(sx + 1, sy, LEAF); pset(sx + 2, sy, LEAF);
  }
}
static void draw_target(void) {
  for (int i = 0; i < nstuck; i++) draw_quill_at(stuck[i].a + rot, stuck[i].k, flash > 0 && i == nstuck - 1);
  draw_apples();
  draw_target_face(skin, rot, CX, CY);
  if (flash > 0) ring(CX, CY, R, WHITE);
}
/* ---- Bristle the porcupine ---- */
static void draw_bristle(int x, int pose, int sad) {
  int y = 214;
  /* back quills, fanned */
  for (int k = 0; k < 9; k++) { float a = (200 + k * 17.5f) * D2R; int x1 = x + iround(cos_(a) * 30), y1 = y - 2 + iround(sin_(a) * 22); line(x, y + 2, x1, y1, k & 1 ? BROWN2 : QUILL); line(x + 1, y + 2, x1 + 1, y1, k & 1 ? BROWN : QUILL); pset(x1, y1, QTIP); }
  ellf(x, y + 4, 24, 14, BROWN);
  ellf(x, y + 8, 15, 9, BROWN2);
  /* face: eyes on the fur, a pale snout below */
  ellf(x, y - 2, 16, 8, BROWN2);
  ellf(x, y + 5, 7, 4, WOOD3); ellf(x, y + 3, 2, 2, INK); pset(x - 1, y + 2, GREY);
  hline(x - 2, x + 2, y + 7, BROWN);
  if (sad) { hline(x - 10, x - 6, y - 4, INK); hline(x + 6, x + 10, y - 4, INK); pset(x - 9, y - 3, INK); pset(x + 9, y - 3, INK); }
  else { rectf(x - 9, y - 6, 3, 4, INK); rectf(x + 7, y - 6, 3, 4, INK); pset(x - 9, y - 6, WHITE); pset(x + 7, y - 6, WHITE); }
  ellf(x - 12, y + 2, 2, 1, PINK); ellf(x + 12, y + 2, 2, 1, PINK);
  /* paws holding the quill */
  int py = pose ? y - 30 : y - 24;
  thick(x - 12, y + 6, x - 3, py, BROWN); thick(x + 11, y + 6, x + 2, py, BROWN);
  circf(x - 2, py, 2, BROWN2); circf(x + 2, py, 2, BROWN2);
}
static void draw_ready_quill(int x, int tipY) {
  const u8 *c = STYLE_C[SV.style < NSTYLE ? SV.style : 0];
  rectf(x, tipY, 2, QL - 6, c[0]); rectf(x, tipY + QL - 6, 2, 6, c[1]); pset(x, tipY - 1, c[0]);
}
static void draw_left(void) {
  for (int i = 0; i < left - (st == ST_AIM ? 1 : 0) && i < 14; i++) { int y = 196 - i * 9, x = 16; const u8 *c = STYLE_C[SV.style < NSTYLE ? SV.style : 0]; rectf(x, y, 14, 2, c[0]); rectf(x + 14, y, 5, 2, c[1]); pset(x - 1, y, c[0]); }
}

/* ================= stages ================= */
static void new_stage(void) {
  int s = stage;
  boss = s % 5 == 0; skin = ((s - 1) / 5) % NSKIN;
  base = 70.f + 7.f * s; if (base > 250) base = 250; if (boss) base += 20;
  int lap = (s - 1) / 25; base += lap * 25.f;
  if (s <= 2) pattern = P_CONST;
  else { int opts = s < 5 ? 2 : s < 9 ? 3 : s < 13 ? 4 : s < 17 ? 5 : 6; pattern = (int)(grnd() * opts); }
  if (boss) pattern = s >= 10 ? (grnd() < 0.5f ? P_JERK : P_REVERSE) : P_STOPGO;
  dirSign = grnd() < 0.5f ? -1.f : 1.f;
  total = 5 + (s + 1) / 2; if (total > 12) total = 12; if (boss) total = total + 2 > 14 ? 14 : total + 2;
  left = total; nstuck = 0; napples = 0; patT = 0; rate = base * dirSign; jerkTo = rate; jerkNext = 1;
  int thorns = s >= 3 ? (s - 1) / 3 : 0; if (thorns > 4) thorns = 4; if (boss && s >= 10) thorns = 3;
  float a0 = grnd() * 360;
  for (int i = 0; i < thorns; i++) { stuck[nstuck].a = wrapdeg(a0 + i * 360.f / thorns + (grnd() - 0.5f) * 30); stuck[nstuck].k = K_THORN; nstuck++; }
  int na = (s == 1) ? 1 : grnd() < 0.6f ? 1 + (grnd() < 0.35f) : 0; if (boss) na = 2;
  for (int i = 0; i < na; i++) {
    for (int tries = 0; tries < 20; tries++) {
      float a = grnd() * 360; int ok = 1;
      for (int j = 0; j < nstuck; j++) if (fabs_(angdiff(a, stuck[j].a)) < 25) ok = 0;
      for (int j = 0; j < napples; j++) if (fabs_(angdiff(a, apples[j].a)) < 40) ok = 0;
      if (ok) { apples[napples].a = a; apples[napples].alive = 1; napples++; break; }
    }
  }
  st = ST_INTRO; stT = 0; snd(boss ? QSND_BOSS : QSND_STAGE);
}
static void start_run(int from) {
  stage = from < 1 ? 1 : from; startStage = stage; score = 0; runApples = 0; continued = 0; newBest = 0; rot = 0;
  for (int i = 0; i < NBITS; i++) bits[i].t = 0;
  SV.runs++; mark_save(); new_stage(); scene = SC_PLAY;
}
static void spin_update(float dt) {
  patT += dt; float r;
  switch (pattern) {
    default: case P_CONST: r = base; break;
    case P_PULSE: r = base * (0.3f + 0.9f * fabs_(sin_(patT * 1.5f))); break;
    case P_SWING: r = base * 1.25f * sin_(patT * 1.3f); break;
    case P_STOPGO: { float c = patT - 2.2f * floor_(patT / 2.2f); r = c < 1.5f ? base * minf(1, c * 3) : base * maxf(0, 1 - (c - 1.5f) * 6); } break;
    case P_REVERSE: { int k = (int)floor_(patT / 2.f); float c = patT - 2.f * k; float sgn = (k & 1) ? -1.f : 1.f; r = base * sgn * minf(1, c * 3); } break;
    case P_JERK:
      jerkNext -= dt; if (jerkNext <= 0) { jerkNext = 0.6f + grnd() * 1.0f; jerkTo = base * (grnd() * 2.4f - 1.0f); if (fabs_(jerkTo) < base * 0.3f) jerkTo = base * (jerkTo < 0 ? -0.6f : 0.6f); }
      r = rate * dirSign; r += (jerkTo - r) * minf(1, dt * 5); break;
  }
  rate = r * dirSign; rot = wrapdeg(rot + rate * dt);
}
static void fail_throw(void) {
  st = ST_FAIL; stT = 0; failX = CX; failY = CY + R; failVX = (grnd() < 0.5f ? -1 : 1) * (60 + grnd() * 60); failVY = 60; failA = 90; snd(QSND_CLANK);
  if (!SV.lowfx) for (int i = 0; i < 5; i++) bit(CX, CY + R + 2, (rnd() - 0.5f) * 120, -rnd() * 80, WHITE, 0, 0);
}
static void clear_stage(void) {
  st = ST_CLEAR; stT = 0;
  u32 bonus = 50u * (u32)stage + (boss ? 200u : 0u); score += bonus;
  if (boss) { SV.apples += 3; SV.applesTotal += 3; runApples += 3; if (stage > SV.checkpoint) SV.checkpoint = (u16)stage; }
  if (stage > SV.bestStage) SV.bestStage = (u16)stage;
  mark_save();
  snd(QSND_CLEAR);
  /* the stuck quills and chunks of the target fly off */
  for (int i = 0; i < nstuck && i < 20; i++) { float a = (stuck[i].a + rot) * D2R; float c = cos_(a), s = sin_(a);
    bit(CX + c * (R + 8), CY + s * (R + 8), c * (90 + rnd() * 60), s * 90 - 60, stuck[i].k == K_THORN ? DGREY : STYLE_C[SV.style][0], 1, stuck[i].a + rot); }
  static const u8 CH[NSKIN][2] = { { WOOD2, WOOD1 }, { RED, WHITE }, { ORANGE, PEACH }, { GOLD, BROWN }, { LGREY, GREY } };
  if (!SV.lowfx) for (int i = 0; i < 12; i++) { float a = i * 30 * D2R; bit(CX + cos_(a) * 14, CY + sin_(a) * 14, cos_(a) * (50 + rnd() * 70), sin_(a) * 60 - 70, CH[skin][i & 1], 0, 0); }
  nstuck = 0; napples = 0;
}
static void land_quill(void) {
  float local = wrapdeg(90.f - rot);
  for (int i = 0; i < nstuck; i++) if (fabs_(angdiff(local, stuck[i].a)) < GAP) { fail_throw(); return; }
  if (nstuck < MAXSTUCK) { stuck[nstuck].a = local; stuck[nstuck].k = K_QUILL; nstuck++; }
  left--; flash = 0.08f; score += 10u + (u32)stage; snd(QSND_STICK);
  for (int i = 0; i < napples; i++) if (apples[i].alive && fabs_(angdiff(local, apples[i].a)) < APPLE_HIT) {
    apples[i].alive = 0; SV.apples++; SV.applesTotal++; runApples++; score += 25; snd(QSND_APPLE); mark_save();
    int x, y; polar(apples[i].a + rot, R + 7, &x, &y);
    if (!SV.lowfx) for (int k = 0; k < 6; k++) bit((float)x, (float)y, (rnd() - 0.5f) * 140, -rnd() * 100, k & 1 ? RED : PINK, 0, 0);
  }
  if (left <= 0) clear_stage(); else st = ST_AIM;
}
static void game_over(void) {
  if (score > SV.bestScore) { SV.bestScore = score; newBest = 1; snd(QSND_BEST); }
  if (stage - 1 > SV.bestStage) SV.bestStage = (u16)(stage - 1);
  mark_save(); scene = SC_OVER; sel = 0; T = 0; snd(QSND_LOSE);
}
static void play_update(u32 pr, float dt) {
  if (pr & QS_LEFT) { scene = SC_PAUSE; sel = 0; snd(QSND_MENU); return; }
  stT += dt; if (flash > 0) flash -= dt; if (throwPose > 0) throwPose -= dt;
  for (int i = 0; i < NBITS; i++) if (bits[i].t > 0) { Bit *b = &bits[i]; b->t -= dt; b->x += b->vx * dt; b->y += b->vy * dt; b->vy += 380 * dt; b->a += b->va * dt * 30; if (b->y > 240) b->t = 0; }
  if (st != ST_CLEAR && st != ST_FAIL) spin_update(dt);
  else if (st == ST_FAIL) spin_update(dt * 0.3f);
  switch (st) {
    case ST_INTRO: if (stT > 0.7f || (pr & (QS_PLAY | QS_CENTER) && stT > 0.15f)) { st = ST_AIM; stT = 0; } break;
    case ST_AIM:
      if (pr & (QS_PLAY | QS_CENTER)) { st = ST_FLY; stT = 0; flyY = READY_Y; throwPose = 0.12f; snd(QSND_THROW); }
      break;
    case ST_FLY:
      flyY -= 1000.f * dt;
      if (flyY <= CY + R) { flyY = CY + R; land_quill(); }
      break;
    case ST_CLEAR: if (stT > 1.0f) { stage++; new_stage(); } break;
    case ST_FAIL:
      failX += failVX * dt; failY += failVY * dt; failVY += 500 * dt; failA += failVX * dt * 4;
      if (stT > 1.1f) game_over();
      break;
  }
}
static void draw_play(void) {
  draw_sky();
  draw_dots();
  if (st != ST_CLEAR) draw_target();
  else if (stT < 0.08f) { circf(CX, CY, R + 4, WHITE); }
  draw_left();
  int sad = st == ST_FAIL;
  draw_bristle(CX, throwPose > 0, sad);
  if (st == ST_AIM || (st == ST_INTRO)) draw_ready_quill(CX - 1 + 1, READY_Y + (st == ST_INTRO ? (int)maxf(0, 20 - stT * 80) : 0));
  if (st == ST_FLY) draw_ready_quill(CX, (int)flyY);
  if (st == ST_FAIL) { const u8 *c = STYLE_C[SV.style]; int x0 = (int)failX, y0 = (int)failY; float a = failA * D2R; thick(x0, y0, x0 + iround(cos_(a) * 18), y0 + iround(sin_(a) * 18), c[0]); }
  for (int i = 0; i < NBITS; i++) if (bits[i].t > 0) { Bit *b = &bits[i];
    if (b->kind) { float a = b->a * D2R; thick((int)b->x, (int)b->y, (int)b->x + iround(cos_(a) * 12), (int)b->y + iround(sin_(a) * 12), b->c); }
    else rectf((int)b->x, (int)b->y, 3, 3, b->c); }
  if (st == ST_INTRO || (st == ST_CLEAR && stT > 0.5f)) {
    char b[28] = "";
    if (st == ST_CLEAR) scat(b, boss ? "BOSS BEATEN!" : "CLEAR!");
    else if (boss) { scat(b, "BOSS: "); scat(b, BOSS_NAME[skin]); }
    else { scat(b, "STAGE "); sputi(b, stage, 0); }
    textc(CX, 150, b, boss ? GOLD : WHITE, 1, 1);
  }
  draw_hud();
}

/* ================= menus ================= */
static void panel(int x, int y, int w, int h) { rectf(x + 3, y + 3, w, h, INK); rectf(x, y, w, h, NIGHT); recto(x, y, w, h, LILAC); recto(x + 2, y + 2, w - 4, h - 4, VIOLET); }
static int menu_list(int x, int y, const char **items, int n, int *s, u32 pr, const u8 *enabled) {
  if (nav) { *s = (*s + n + (nav > 0 ? 1 : -1)) % n; snd(QSND_MENU); }
  int mw = 0; for (int j = 0; j < n; j++) mw = maxi(mw, tw(items[j], 1));
  for (int i = 0; i < n; i++) {
    int on = i == *s, en = !enabled || enabled[i];
    if (on) { rectf(x - 4, y + i * 17 - 3, mw + 9, 15, VIOLET); trif(x - 12, y + i * 17, x - 12, y + i * 17 + 8, x - 7, y + i * 17 + 4, GOLD); }
    text(x, y + i * 17, items[i], on ? WHITE : en ? LILAC : DGREY, 1);
  }
  if (pr & (QS_PLAY | QS_CENTER)) { if (enabled && !enabled[*s]) { snd(QSND_DENY); return -1; } snd(QSND_MENU); return *s; }
  return -1;
}
static void scene_title(u32 pr) {
  draw_sky_(0);
  rectf(0, 0, SW, 18, NIGHT);
  CXv = 96; vline(CX, 18, CY, WOOD3); vline(CX + 1, 18, CY, WOOD1);
  /* a target spinning on the title */
  rot = wrapdeg(rot + 90 * (1.f / 60)); skin = ((int)(T / 6)) % NSKIN;
  if (nstuck == 0) { for (int i = 0; i < 5; i++) { stuck[i].a = i * 72.f + 10; stuck[i].k = K_QUILL; } nstuck = 5; napples = 1; apples[0].a = 46; apples[0].alive = 1; }
  draw_target();
  draw_bristle(CX, 0, 0); draw_ready_quill(CX, READY_Y);
  CXv = 160;
  textc(162, 4, "QUILLSPIN", INK, 2, 0); textc(160, 2, "QUILLSPIN", GOLD, 2, 0);
  char cp[24] = "FROM STAGE "; sputi(cp, SV.checkpoint + 1, 0);
  char sty[24] = "QUILLS: "; scat(sty, STYLE_NAME[SV.style]);
  const char *it[5] = { "PLAY", SV.checkpoint ? cp : "FROM STAGE 6", sty, "HOW TO PLAY", SV.mute ? "SOUND: OFF" : "SOUND: ON" };
  u8 en[5] = { 1, (u8)(SV.checkpoint > 0), 1, 1, 1 };
  panel(186, 40, 128, 96);
  int r = menu_list(200, 48, it, 5, &sel, pr, en);
  char b[40] = "BEST STAGE "; sputi(b, SV.bestStage, 0); texts(194, 146, b, PEACH, 1);
  b[0] = 0; scat(b, "BEST "); sputi(b, (i32)SV.bestScore, 1); texts(194, 158, b, LILAC, 1);
  b[0] = 0; scat(b, "APPLES "); sputi(b, SV.apples, 0); texts(194, 170, b, PINK, 1);
  int ns = -1; for (int i = 0; i < NSTYLE; i++) if (!style_open(i)) { ns = i; break; }
  if (ns >= 0) { b[0] = 0; scat(b, "NEW QUILLS AT "); sputi(b, STYLE_AT[ns], 0); scat(b, " APPLES"); textc(160, 226, b, PEACH, 1, 1); }
  if (r == 0 || r == 1) { start_run(r == 1 ? SV.checkpoint + 1 : 1); if (!SV.seenHelp) { SV.seenHelp = 1; mark_save(); helpFrom = SC_PLAY; helpPage = 0; scene = SC_HELP; } }
  else if (r == 2) { int s = SV.style; do { s = (s + 1) % NSTYLE; } while (!style_open(s)); SV.style = (u8)s; mark_save(); }
  else if (r == 3) { helpFrom = SC_TITLE; helpPage = 0; scene = SC_HELP; }
  else if (r == 4) { SV.mute ^= 1; muted = SV.mute; mark_save(); }
}
static void scene_pause(u32 pr) {
  draw_play();
  panel(96, 150, 128, 76);
  textc(160, 156, "PAUSED", GOLD, 1, 0);
  const char *it[3] = { "RESUME", "START AGAIN", "QUIT" };
  int r = menu_list(124, 172, it, 3, &sel, pr, 0);
  if (pr & QS_LEFT) r = 0;
  if (r == 0) scene = SC_PLAY;
  else if (r == 1) start_run(startStage);
  else if (r == 2) { scene = SC_TITLE; sel = 0; nstuck = 0; }
}
static void scene_over(u32 pr) {
  draw_play();
  panel(64, 134, 192, 104);
  char b[40] = "";
  textc(160, 140, "THE QUILL BOUNCED!", RED, 1, 0);
  b[0] = 0; scat(b, "STAGE "); sputi(b, stage, 0); scat(b, "   SCORE "); sputi(b, (i32)score, 1); textc(160, 154, b, WHITE, 1, 0);
  if (newBest) textc(160, 166, "NEW BEST!", ((int)(T * 4) & 1) ? GOLD : ORANGE, 1, 0);
  else { b[0] = 0; scat(b, "BEST "); sputi(b, (i32)SV.bestScore, 1); scat(b, "  APPLES +"); sputi(b, runApples, 0); textc(160, 166, b, LILAC, 1, 0); }
  char cc[28] = "CONTINUE: 10 APPLES";
  const char *it[3] = { cc, "PLAY AGAIN", "TITLE" };
  u8 en[3] = { (u8)(!continued && SV.apples >= CONT_COST), 1, 1 };
  if (!en[0] && sel == 0 && T < 0.05f) sel = 1;
  int r = menu_list(84, 182, it, 3, &sel, pr, en);
  if (pr & QS_LEFT) { scene = SC_TITLE; sel = 0; nstuck = 0; return; }
  if (r == 0) { SV.apples -= CONT_COST; continued = 1; mark_save(); int keep = stage; u32 sc = score; new_stage(); stage = keep; score = sc; scene = SC_PLAY; }
  else if (r == 1) start_run(startStage);
  else if (r == 2) { scene = SC_TITLE; sel = 0; nstuck = 0; }
}
static void scene_help(u32 pr) {
  draw_sky(); rectf(0, 0, SW, 18, NIGHT);
  panel(12, 10, 296, 222);
  static const char *P[3][4] = {
    { "Bristle the porcupine throws quills at a target that spins.",
      "Press PLAY or the centre to throw. The quill sticks where the target is at that moment.",
      "Hit a quill that is already stuck and yours bounces off: the run is over.",
      "Throw them all to clear the stage." },
    { "Grey thorns are already stuck in some targets. Miss them too.",
      "Hit the apples on the rim to collect them.",
      "The spin changes as you go: it speeds up, slows down, stops and turns back.",
      "Watch for a gap coming round, then throw." },
    { "Every 5th stage is a boss. Beat one to start there next time and win 3 apples.",
      "10 apples buy one continue per run. Apples also unlock new quill colours.",
      "<< pauses. The game saves by itself.",
      "MENU leaves the game." } };
  textc(160, 20, helpPage == 0 ? "HOW TO PLAY" : helpPage == 1 ? "THORNS, APPLES, SPIN" : "BOSSES AND APPLES", GOLD, 1, 0);
  int y = 40; for (int i = 0; i < 4; i++) y = textw(26, y, P[helpPage][i], i & 1 ? LILAC : WHITE, 34) + 8;
  char b[28] = "PAGE "; sputi(b, helpPage + 1, 0); scat(b, "/3  PRESS: NEXT"); textc(160, 214, b, PEACH, 1, 0);
  if (pr & (QS_PLAY | QS_CENTER | QS_RIGHT)) { helpPage++; snd(QSND_MENU); if (helpPage > 2) { helpPage = 0; scene = helpFrom; sel = 0; } }
  else if (nav > 0 && helpPage < 2) helpPage++; else if (nav < 0 && helpPage > 0) helpPage--;
  else if (pr & QS_LEFT) { helpPage = 0; scene = helpFrom; sel = helpFrom == SC_TITLE ? 3 : 0; snd(QSND_MENU); }
}

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.rng = 0x13579bdfu; }
void qs_init(uint32_t seed) { rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; nstuck = 0; }
void qs_wheel(int ticks) { wheelAcc += ticks; }
void qs_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; }
  int sc0 = scene;
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_PLAY: play_update(pr, dt); if (scene == SC_PLAY) draw_play(); else if (scene == SC_PAUSE) scene_pause(0); else if (scene == SC_OVER) scene_over(0); break;
    case SC_PAUSE: scene_pause(pr); break;
    case SC_OVER: scene_over(pr); break;
    case SC_HELP: scene_help(pr); break;
  }
  if (scene != sc0 && scene != SC_PLAY && scene != SC_PAUSE && scene != SC_OVER) { u32 keep = prevBtn; qs_tick(0, 0); prevBtn = keep; }
}
int qs_music(void) { switch (scene) { case SC_TITLE: case SC_HELP: return 1; case SC_PLAY: case SC_PAUSE: return boss ? 3 : 2; } return 0; }
const uint8_t *qs_framebuffer(void) { return fb; }
void qs_force_full(void) { tilesValid = 0; }
void qs_set_lowfx(int on) { SV.lowfx = (u8)on; }
int qs_dirty_rects(QsRect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int qs_next_sound(void) { return pop_sound(); }
const uint32_t *qs_palette(void) { return PAL; }
const uint16_t *qs_palette565(void) { return PAL565; }
uint8_t *qs_save_data(void) { return (uint8_t *)&SV; }
uint32_t qs_save_size(void) { return sizeof SV; }
int qs_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int qs_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.style >= NSTYLE || !style_open(SV.style)) SV.style = 0;
  if (SV.checkpoint % 5) SV.checkpoint -= SV.checkpoint % 5;
  if (SV.checkpoint > 995) SV.checkpoint = 995;
  if (SV.bestScore > 9999999u) SV.bestScore = 0; if (SV.bestStage > 9999) SV.bestStage = 0; if (SV.apples > SV.applesTotal) SV.apples = 0;
  muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  scene = SC_TITLE; sel = 0; nstuck = 0; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef QS_TEST
int qst_scene(void) { return scene; }
int qst_state(void) { return st; }
int qst_stage(void) { return stage; }
u32 qst_score(void) { return score; }
int qst_apples(void) { return SV.apples; }
void qst_start(int s) { start_run(s); }
void qst_scene_set(int s) { scene = s; sel = 0; T = 0; }
void qst_seed(u32 s) { SV.rng = s | 1; rs = s | 1; }
void qst_give(int apples) { SV.apples = (u16)apples; SV.applesTotal = (u32)apples; }
/* autopilot: throws when the spot at the bottom will be clear of stuck quills by `margin` degrees
 * when the quill arrives (it looks ahead by the flight time). */
static float botMargin = 14, botLate = 0;
void qst_bot_cfg(float margin, float late) { botMargin = margin; botLate = late; }
int qst_bot(void) {
  if (scene != SC_PLAY || st != ST_AIM) return 0;
  float flight = (READY_Y - (CY + R)) / 1000.f + 1.f / 60 + botLate;
  float local = wrapdeg(90.f - (rot + rate * flight));
  float near = 999; for (int i = 0; i < nstuck; i++) { float d = fabs_(angdiff(local, stuck[i].a)); if (d < near) near = d; }
  return near > botMargin;
}
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  bits__p = (void *)(memory + at); at += (sizeof *bits__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  return at;
}
