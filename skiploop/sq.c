/* Skiploop engine. See sq.h. Plain C99, single file, no libc, no heap.
 * Two friends turn a long rope. Press to jump each time it comes round under your feet.
 * It turns faster as you go, and now and then they slow it down or speed it up for one turn. One trip ends the game. */
// @ONELINE@ press to jump each time the turning rope comes round under your feet.
// @CTRL@ press to jump
#define PAL30 0xbfe3f2
#define PAL31 0xd9c79b
#define MAGIC 0x534b4950u  /* "SKIP" */
#define VER 1
#include "sq.h"
#ifdef SQ_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(SQ_FREESTANDING)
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

/* ================= palette (30 and 31 are this game's own backdrop colours) ================= */
static const u32 PAL[32] = {
  0x141018, 0x3b2416, 0x6b4226, 0xa8743f, 0xf6e2ad, 0xe6a94a, 0xc47a2c, 0xffffff,
  0xf4efe4, 0xd8343c, 0x8e1b2a, 0xf59aa0, 0x2f8f8a, 0x1d5f61, 0xf3b48f, 0xc98a68,
  0x3d6fc4, 0x9cc8f0, 0x1b2a4e, 0xf5d742, 0xfff08a, 0x4fae4a, 0x2a6b30, 0x7c808c,
  0xc3c7cf, 0x3c404a, 0x585e6c, 0xf08a24, 0x7b4fb0, 0xb9a2e0, PAL30, PAL31 };
enum { INK, DKBR, BR, TAN, CREAM, GOLD, GOLD2, WHITE, PAPER, RED, RED2, PINK, TEAL, TEAL2, SKIN, SKIN2,
  BLUE, SKY, NAVY, YEL, BUTTER, GRN, DGRN, GREY, LGREY, DGREY, STEEL, ORA, PURP, LAV, BG, BG2 };
static u16 PAL565[32];

/* ================= shared state ================= */
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER };
typedef struct {
  u32 magic; u16 ver; u8 mute, lowfx;
  u32 best, best2;
  u32 games, plays;
  u32 rng, playT;
} Save;
static Save SV;
static int dirty = 0;
static void mark_save(void) { dirty = 1; }
static int scene = SC_TITLE, sel = 0, nav = 0, menuAcc = 0;
static float T = 0;
static u32 score, run2; static int newBest, newBest2;
static float endDelay = -1;
static const char *endWhy = "";
typedef struct { float x, y, t; char s[16]; u8 c; } Pop;
static Pop pops[3];
static void pop_text(float x, float y, const char *s, int c) {
  int k = 0; for (int i = 1; i < 3; i++) if (pops[i].t < pops[k].t) k = i;
  for (int i = 0; i < 3; i++) if (pops[i].t > 0 && fabs_(pops[i].x - x) < 40 && fabs_(pops[i].y - y) < 24) k = i;   /* a new note in the same spot replaces the old one */
  if (y < 40) y = 40;
  Pop *p = &pops[k]; p->x = x; p->y = y; p->t = 0.8f; p->c = (u8)c; int i = 0; for (; s[i] && i < 15; i++) p->s[i] = s[i]; p->s[i] = 0;
}
static void draw_pops(void) { for (int i = 0; i < 3; i++) if (pops[i].t > 0) textc((int)pops[i].x, (int)pops[i].y, pops[i].s, pops[i].c, 1, 1); }
static u32 grng(void) { u32 x = SV.rng ? SV.rng : 1; x ^= x << 13; x ^= x >> 17; x ^= x << 5; SV.rng = x; return x; }
static float grnd(void) { return (grng() >> 8) * (1.f / 16777216.f); }
static void end_game(const char *why, int sound) { if (endDelay >= 0) return; endWhy = why; snd(sound); endDelay = 1.3f; }
static void draw_score(int textcol, int shadowcol) {
  char b[16] = ""; sputi(b, (i32)score, 1);
  textc(162, 10, b, shadowcol, 3, 0); textc(160, 8, b, textcol, 3, 0);
  char c[24] = "BEST "; sputi(c, (i32)SV.best, 1); text(6, 4, c, textcol, 1);
}
/* a rectangle of half sizes hw (across) and hh (along), turned by ang degrees about (x, y) */
static void rbox(float x, float y, float ang, float hw, float hh, int c) {
  float a = ang * D2R, ux = cos_(a), uy = sin_(a), vx = -uy, vy = ux;
  int x0 = iround(x - ux * hw - vx * hh), y0 = iround(y - uy * hw - vy * hh), x1 = iround(x + ux * hw - vx * hh), y1 = iround(y + uy * hw - vy * hh);
  int x2 = iround(x + ux * hw + vx * hh), y2 = iround(y + uy * hw + vy * hh), x3 = iround(x - ux * hw + vx * hh), y3 = iround(y - uy * hw + vy * hh);
  trif(x0, y0, x1, y1, x2, y2, c); trif(x0, y0, x2, y2, x3, y3, c);
}
static void new_game(void);
#ifdef SQ_TEST
void gt_seed(u32 s);
#endif
#define ACCENT PURP

/* ================= layout and tuning ================= */
#define FLOORY 200
#define HANDY 150
#define LHX 70
#define RHX 250
#define PX 160            /* the jumper stands in the middle */
#define ROPEA 52.f        /* how far the rope's middle swings above and below the hands */
#define JUMPH 22.f
#define CLEAR 12.f        /* the feet must be this high when the rope passes under them */
#define PMAX 1.25f
#define PMIN 0.36f
enum { J_GROUND, J_AIR, J_TRIP };
static int js, jumps, tempoEv, pendingShown, fastNext;
static float phi, period, nextPeriod, jt, air, h, tripT, buffT, banT, restPeriod;
static const char *banner = "";
static float base_period(void) { float p = PMAX; for (int i = 0; i < jumps && p > PMIN; i++) p *= 0.97f; return p < PMIN ? PMIN : p; }
static float airtime(void) { float a = period * 0.70f; return a > 0.34f ? 0.34f : a; }
static float feet_h(float t, float a) { if (t <= 0 || t >= a) return 0; return 4 * JUMPH * t * (a - t) / (a * a); }
static void g_new(void) { js = J_GROUND; jumps = 0; phi = 0.15f; period = nextPeriod = restPeriod = PMAX; h = 0; tripT = 0; buffT = 0; banT = 0; tempoEv = 0; fastNext = 0; }
static void g_after_setscore(void) { jumps = (int)score; period = nextPeriod = restPeriod = base_period(); }
/* at the top of each turn the turners settle the speed of the next one: usually a little faster, sometimes a slow or quick turn */
static void plan_turn(void) {
  restPeriod = base_period();
  nextPeriod = restPeriod;
  if (fastNext) { nextPeriod = maxf(PMIN * 0.85f, restPeriod * 0.65f); fastNext = 0; banner = "QUICK!"; banT = 0.7f; }
  else if (jumps >= 12 && ++tempoEv >= 7 + rndi(4)) { tempoEv = 0; nextPeriod = minf(PMAX * 1.2f, restPeriod * 1.6f); banner = "SLOW..."; banT = 0.7f; fastNext = jumps >= 24; }
}
static void trip(void) { js = J_TRIP; tripT = 0; end_game("YOU TRIPPED!", SQS_SPLAT); }
static void g_update(u32 pr, u32 btn, float dt) {
  (void)btn;
  if (banT > 0) banT -= dt;
  if (js == J_TRIP) { tripT += dt; return; }
  if (pr & (SQ_PLAY | SQ_CENTER)) buffT = 0.1f; else if (buffT > 0) buffT -= dt;   /* a press just before landing still counts */
  if (js == J_GROUND && buffT > 0) { js = J_AIR; jt = 0; air = airtime(); buffT = 0; snd(SQS_TOSS); }
  float t0 = jt, h0 = js == J_AIR ? feet_h(t0, air) : 0;
  if (js == J_AIR) { jt += dt; if (jt >= air) { js = J_GROUND; jt = 0; } }
  h = js == J_AIR ? feet_h(jt, air) : 0;
  /* the rope turns; phi 0 is over the top, PI is under the feet */
  float p0 = phi; phi += TAU / period * dt;
  if (p0 < PI && phi >= PI) {
    /* the rope passes under the feet somewhere in this frame: check the feet at that very moment */
    float f = (PI - p0) / (phi - p0), tc = t0 + f * dt, hc = js == J_AIR || t0 > 0 ? feet_h(tc, air) : h0 * (1 - f) + h * f;
    if (js == J_GROUND && t0 == 0) hc = h0 * (1 - f) + h * f;
    if (hc < CLEAR) { trip(); return; }
    jumps++; SV.plays++;
    int perfect = fabs_(tc - air * 0.5f) < air * 0.12f, pts = perfect ? 2 : 1;
    score += (u32)pts; if (perfect) { run2++; } 
    if (perfect) { pop_text(PX, 104, "PERFECT +2", BUTTER); snd(SQS_PERFECT); } else snd(SQS_GOOD);
    if (jumps % 10 == 0) { char b[16] = ""; sputi(b, jumps, 0); scat(b, " JUMPS!"); pop_text(PX, 84, b, WHITE); snd(SQS_SERVE); }
  }
  if (phi >= TAU) { phi -= TAU; period = nextPeriod; plan_turn(); }
}

/* ================= drawing: plain flat shapes ================= */
static void draw_yard(void) {
  rectf(0, 0, SW, FLOORY, BG);
  ellf(60, 44, 26, 9, WHITE); ellf(80, 38, 18, 9, WHITE); ellf(250, 60, 30, 9, WHITE); ellf(232, 54, 16, 8, WHITE);
  for (int x = 4; x < SW; x += 14) rectf(x, 152, 6, 48, LGREY); hline(0, SW - 1, 160, LGREY); hline(0, SW - 1, 186, LGREY);
  rectf(0, FLOORY, SW, SH - FLOORY, BG2); hline(0, SW - 1, FLOORY, TAN);
}
static void hand_pos(int left, float *x, float *y) { float a = phi * (left ? 1 : -1); *x = (left ? LHX : RHX) + sin_(a) * 4 * (left ? -1 : 1); *y = HANDY - cos_(phi) * 5; (void)a; }
static void draw_turner(int left) {
  int x = left ? LHX - 22 : RHX + 22, c = left ? TEAL : ORA;
  rectf(x - 7, 164, 5, 36, NAVY); rectf(x + 2, 164, 5, 36, NAVY);
  rectf(x - 9, 130, 18, 36, c); circf(x, 118, 10, SKIN2); rectf(x - 10, 106, 20, 6, INK);
  float hx, hy; hand_pos(left, &hx, &hy); thick(x + (left ? 7 : -7), 136, iround(hx), iround(hy), SKIN2);
}
static void draw_rope(int front) {
  if ((sin_(phi) > 0) != front) return;
  float lx, ly, rx, ry; hand_pos(1, &lx, &ly); hand_pos(0, &rx, &ry);
  float ym = HANDY - ROPEA * cos_(phi), cy = 2 * ym - 0.5f * (ly + ry);
  int c = front ? RED : RED2, px = iround(lx), py = iround(ly);
  for (int i = 1; i <= 36; i++) {
    float t = i / 36.f, u = 1 - t, x = u * u * lx + 2 * u * t * 160 + t * t * rx, y = u * u * ly + 2 * u * t * cy + t * t * ry;
    int X = iround(x), Y = iround(y); if (Y > FLOORY + 2) Y = FLOORY + 2; thick(px, py, X, Y, c); px = X; py = Y;
  }
}
static void draw_jumper(void) {
  int fy = FLOORY - iround(h);
  if (js == J_TRIP) {
    /* tripped: tips forward onto the ground */
    float a = minf(90, tripT * 300), r = a * D2R, ux = sin_(r), uy = -cos_(r);   /* up along the body, turning forward */
    rbox(PX + ux * 15, FLOORY - 2 + uy * 15, a, 4, 15, BLUE);
    rbox(PX + ux * 45, FLOORY - 2 + uy * 45, a, 10, 17, YEL);
    circf(iround(PX + ux * 72), iround(FLOORY - 4 + uy * 72), 10, SKIN); return;
  }
  int tuck = js == J_AIR ? iround(minf(1, h / 10) * 6) : 0;
  rectf(PX - 7, fy - 30, 5, 30 - tuck, BLUE); rectf(PX + 2, fy - 30, 5, 30 - tuck, BLUE);   /* legs, tucked a bit in the air */
  rectf(PX - 9, fy - 30 - tuck - 0, 18, 4, BLUE);
  rectf(PX - 10, fy - 62, 20, 34, YEL);                                                   /* shirt */
  circf(PX, fy - 72, 10, SKIN); rectf(PX - 10, fy - 84, 20, 6, DKBR); rectf(PX + 6, fy - 82, 6, 12, DKBR); /* head and ponytail */
  int ay = js == J_AIR ? -10 : 4;
  thick(PX - 9, fy - 56, PX - 24, fy - 44 + ay, SKIN); thick(PX + 9, fy - 56, PX + 24, fy - 44 + ay, SKIN);
}
static void g_draw(void) {
  draw_yard(); draw_turner(1); draw_turner(0);
  draw_rope(0); draw_jumper(); draw_rope(1);
  if (banT > 0 && js != J_TRIP) textc(PX, 48, banner, banner[0] == 'Q' ? RED : BLUE, 2, 0);
  draw_score(WHITE, NAVY);
}
static void g_title_bg(void) { phi = 2.2f; js = J_AIR; h = 14; draw_yard(); draw_turner(1); draw_turner(0); draw_rope(0); draw_jumper(); draw_rope(1); js = J_GROUND; h = 0; }
static const char *G_TITLE = "SKIPLOOP", *G_HINT = "PRESS TO JUMP OVER THE ROPE";

/* ================= test hooks ================= */
#ifdef SQ_TEST
static float botErr = 0.5f; static int botAt = -1, botN = 0, botKnows = 0; static float botPhi = 0;
static u32 g_bot(void) {
  if (scene != SC_PLAY || endDelay >= 0 || js != J_GROUND) { botAt = -1; return 0; }
  if (botAt >= 0 && botPhi < PI && phi >= PI) botAt = -1;
  if (botAt >= 0 && phi < botPhi) botAt = -1;   /* the rope went over the top: look again, like a person watching it */
  botPhi = phi;
  if (botAt < 0) {
    /* time to the next pass under the feet, using the speed the turners have already settled on */
    float tc;
    if (phi < PI) tc = (PI - phi) / TAU * period; else tc = (TAU - phi) / TAU * period + 0.5f * (botKnows ? nextPeriod : period);
    float a = (phi < PI || !botKnows ? period : nextPeriod) * 0.70f; if (a > 0.34f) a = 0.34f;
    float start = tc - a * 0.5f; int f = iround(start * 60 + (rnd() * 2 - 1) * botErr);
    if (f < 0) return 0;
    botAt = f; botN = 0; botPhi = phi;
  }
  if (botN++ >= botAt) { botAt = -1; return SQ_PLAY; }
  return 0;
}
void gt_extra(void) {
  for (int k = 0; k <= 60; k += 12) { jumps = k; float p = base_period(); period = p; float a = airtime(); printf("jump %2d: one turn %.2f s, in the air %.2f s, jump-start window %.0f ms\n", k, p, a, 0.68f * a * 1000); }
}
static const char *g_check(void) {
  if (scene != SC_PLAY) return 0;
  if (phi != phi || phi < 0 || phi > TAU + 0.5f) return "rope angle odd";
  if (h < 0 || h > JUMPH + 0.5f) return "jump height odd";
  if (period < PMIN * 0.84f || period > PMAX * 1.21f) return "rope speed odd";
  if (js == J_AIR && jt > air + 0.05f) return "stuck in the air";
  return 0;
}
#endif

/* ================= menus (shared) ================= */
static void panel(int x, int y, int w, int h) { rectf(x + 3, y + 3, w, h, DGREY); rectf(x, y, w, h, WHITE); recto(x, y, w, h, DGREY); }
static int menu_list(int x, int y, const char **items, int n, int *s, u32 pr) {
  if (nav) { *s = (*s + n + (nav > 0 ? 1 : -1)) % n; snd(SQS_MENU); }
  int mw = 0; for (int j = 0; j < n; j++) mw = maxi(mw, tw(items[j], 1));
  for (int i = 0; i < n; i++) {
    int on = i == *s;
    if (on) { rectf(x - 4, y + i * 18 - 3, mw + 9, 16, ACCENT); trif(x - 12, y + i * 18, x - 12, y + i * 18 + 8, x - 7, y + i * 18 + 4, ACCENT); }
    text(x, y + i * 18, items[i], on ? WHITE : DGREY, 1);
  }
  if (pr & (SQ_PLAY | SQ_CENTER)) { snd(SQS_MENU); return *s; }
  return -1;
}
static void new_game(void) {
  score = 0; run2 = 0; newBest = newBest2 = 0; endDelay = -1; endWhy = "";
  for (int i = 0; i < 3; i++) pops[i].t = 0;
  g_new(); SV.games++; mark_save();
}
static void play_update(u32 pr, u32 btn, float dt) {
  if (pr & SQ_LEFT) { scene = SC_PAUSE; sel = 0; snd(SQS_MENU); return; }
  for (int i = 0; i < 3; i++) if (pops[i].t > 0) { pops[i].t -= dt; pops[i].y -= dt * 20; }
  if (endDelay >= 0) {
    g_update(0, 0, dt);
    endDelay -= dt;
    if (endDelay < 0) {
      if (score > SV.best) { SV.best = score; newBest = 1; snd(SQS_WIN); } else snd(SQS_LOSE);
      if (run2 > SV.best2) { SV.best2 = run2; newBest2 = 1; }
      mark_save(); scene = SC_OVER; sel = 0; T = 0;
    }
    return;
  }
  g_update(pr, btn, dt);
}
static void draw_play(void) { g_draw(); draw_pops(); }
static void scene_title(u32 pr) {
  g_title_bg();
  textc(162, 18, G_TITLE, DGREY, 3, 0); textc(160, 16, G_TITLE, WHITE, 3, 0);
  textc(161, 47, G_HINT, INK, 1, 0); textc(160, 46, G_HINT, WHITE, 1, 0);
  panel(118, 76, 112, 48);
  const char *it[2] = { "PLAY", SV.mute ? "SOUND: OFF" : "SOUND: ON" };
  int r = menu_list(138, 86, it, 2, &sel, pr);
  char b[40] = "BEST "; sputi(b, (i32)SV.best, 1); textc(175, 135, b, INK, 1, 0); textc(174, 134, b, WHITE, 1, 0);
  if (r == 0) { new_game(); scene = SC_PLAY; }
  else if (r == 1) { SV.mute ^= 1; muted = SV.mute; mark_save(); }
}
static void scene_pause(u32 pr) {
  draw_play();
  panel(96, 64, 128, 74);
  textc(160, 72, "PAUSED", DGREY, 1, 0);
  const char *it[3] = { "RESUME", "START AGAIN", "QUIT" };
  int r = menu_list(120, 88, it, 3, &sel, pr);
  if (pr & SQ_LEFT) r = 0;
  if (r == 0) scene = SC_PLAY; else if (r == 1) { new_game(); scene = SC_PLAY; } else if (r == 2) { scene = SC_TITLE; sel = 0; }
}
static void scene_over(u32 pr) {
  draw_play();
  panel(70, 44, 180, 124);
  textc(160, 52, "GAME OVER", DGREY, 2, 0);
  textc(160, 76, endWhy, RED, 1, 0);
  char b[40] = "SCORE "; sputi(b, (i32)score, 1); textc(160, 92, b, INK, 1, 0);
  if (newBest) textc(160, 106, "NEW BEST!", ((int)(T * 4) & 1) ? ORA : RED, 1, 0);
  else { b[0] = 0; scat(b, "BEST "); sputi(b, (i32)SV.best, 1); textc(160, 106, b, DGREY, 1, 0); }
  const char *it[2] = { "PLAY AGAIN", "TITLE" };
  int r = menu_list(120, 128, it, 2, &sel, pr);
  if (pr & SQ_LEFT) r = 1;
  if (r == 0) { new_game(); scene = SC_PLAY; } else if (r == 1) { scene = SC_TITLE; sel = 0; }
}

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.rng = 0x2468ace1u; }
void sq_init(uint32_t seed) { rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; }
void sq_wheel(int ticks) { wheelAcc += ticks; }
void sq_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; }
  int sc0 = scene;
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_PLAY: play_update(pr, btn, dt); if (scene == SC_PLAY) draw_play(); else if (scene == SC_PAUSE) scene_pause(0); else if (scene == SC_OVER) scene_over(0); break;
    case SC_PAUSE: scene_pause(pr); break;
    case SC_OVER: scene_over(pr); break;
  }
  if (scene != sc0 && scene == SC_TITLE) { u32 keep = prevBtn; sq_tick(0, 0); prevBtn = keep; }
}
int sq_music(void) { return scene == SC_TITLE ? 1 : scene == SC_OVER ? 0 : 2; }
const uint8_t *sq_framebuffer(void) { return fb; }
void sq_force_full(void) { tilesValid = 0; }
void sq_set_lowfx(int on) { SV.lowfx = (u8)on; }
int sq_dirty_rects(SQRect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int sq_next_sound(void) { return pop_sound(); }
const uint32_t *sq_palette(void) { return PAL; }
const uint16_t *sq_palette565(void) { return PAL565; }
uint8_t *sq_save_data(void) { return (uint8_t *)&SV; }
uint32_t sq_save_size(void) { return sizeof SV; }
int sq_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int sq_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV); muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  if (SV.best > 9999999u) SV.best = 0; if (SV.best2 > 9999999u) SV.best2 = 0;   /* a damaged save must not overflow the text buffers */
  scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks (shared) ================= */
#ifdef SQ_TEST
int gt_scene(void) { return scene; }
const char *gt_why(void) { return endWhy; }
u32 gt_score(void) { return score; }
u32 gt_run2(void) { return run2; }
void gt_start(void) { new_game(); scene = SC_PLAY; }
void gt_scene_set(int s) { scene = s; sel = 0; T = 0; }
void gt_seed(u32 s) { SV.rng = s | 1; rs = s | 1; }
void gt_setscore(u32 s) { score = s; g_after_setscore(); }
void gt_noise(float e) { botErr = e; }
void gt_extra(void);
u32 gt_bot(void) { return g_bot(); }
const char *gt_check(void) { return g_check(); }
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
