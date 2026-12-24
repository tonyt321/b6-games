/* Hoopdrift engine. See hd.h. Plain C99, single file, no libc, no heap.
 * An aim arrow swings up and down. Press to shoot at the hoop. The dotted line shows where the ball will go
 * at first, then gets shorter. After a few baskets the hoop starts to drift. Three misses and it's over. */
// @ONELINE@ press to shoot when the swinging arrow points the ball into the hoop.
// @CTRL@ press to shoot
#define PAL30 0x2b3a67
#define PAL31 0x223055
#define MAGIC 0x484f4f50u  /* "HOOP" */
#define VER 1
#include "hd.h"
#ifdef HD_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(HD_FREESTANDING)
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
#ifdef HD_TEST
void gt_seed(u32 s);
#endif
#define ACCENT ORA

/* ================= layout and tuning ================= */
#define FLOORY 208
#define BALLX 66.f
#define BALLY 140.f
#define BR_ 7.f         /* ball radius */
#define GRAV 600.f
#define RIMHW 17.f      /* half the distance between the front and back of the rim */
#define KNOB 2.5f
#define AMIN 28.f
#define AMAX 80.f
#define LIVES 3
enum { H_AIM, H_FLY, H_NEXT };
static int hs, lives, touched, scored, streak, moveKind;
static float bx, by, bvx, bvy, spin, aimT, aimA, shotV, flyT, slowT, nextT, idealA;
static float hx0, hy0, hx, hy, hphase, mvAmp, mvSpd, dropT;     /* the rim's centre now, its rest spot and how it drifts */
static float pbx, pby, hvx, hvy, prevRel, aLo = AMIN;
static int level(void) { return (int)score / 6; }
static float sweep_period(void) { float p = 1.6f - level() * 0.12f; return p < 0.75f ? 0.75f : p; }
static float aim_angle(float t) { float u = t / sweep_period(); u -= floor_(u); float k = u < 0.5f ? u * 2 : 2 - u * 2; return aLo + (AMAX - aLo) * k; }
static float preview_len(void) { int lv = level(); return lv < 1 ? 1.0f : lv < 2 ? 0.6f : lv < 3 ? 0.35f : lv < 5 ? 0.18f : 0.f; }
static void hoop_at(float t, float *x, float *y) {
  *x = hx0; *y = hy0;
  if (moveKind == 1) *y = hy0 + mvAmp * sin_(hphase + t * mvSpd);
  if (moveKind == 2) *x = hx0 + mvAmp * sin_(hphase + t * mvSpd);
  if (moveKind == 3) { *x = hx0 + mvAmp * sin_(hphase + t * mvSpd); *y = hy0 + mvAmp * 0.6f * sin_(hphase * 1.7f + t * mvSpd * 1.6f); }
}
/* the speed that sends the ball through the middle of the rim at angle a (degrees) */
static float speed_for(float a, float tx, float ty) {
  float c = cos_(a * D2R), s = sin_(a * D2R), dx = tx - BALLX, up = BALLY - ty, den = 2 * c * c * (dx * s / c - up);
  return den > 0 ? sqrt_(GRAV * dx * dx / den) : 600;
}
static void new_shot(void) {
  int lv = level();
  hx0 = 190 + grnd() * 90; hy0 = 74 + grnd() * 64;
  moveKind = lv < 1 ? 0 : lv < 2 ? (grnd() < 0.5f ? 1 : 0) : lv < 4 ? 1 + rndi(2) : 1 + rndi(3);
  mvAmp = moveKind ? 14 + lv * 3 : 0; if (mvAmp > 30) mvAmp = 30; mvSpd = 0.9f + lv * 0.1f; if (mvSpd > 1.8f) mvSpd = 1.8f;
  if (moveKind == 2 || moveKind == 3) { if (hx0 + mvAmp > 286) hx0 = 286 - mvAmp; if (hx0 - mvAmp < 170) hx0 = 170 + mvAmp; }
  if (moveKind == 1 || moveKind == 3) { if (hy0 - mvAmp < 66) hy0 = 66 + mvAmp; if (hy0 + mvAmp > 150) hy0 = 150 - mvAmp; }
  hphase = grnd() * TAU;
  /* the ball always leaves at the same speed for a hoop spot; the arrow decides where it goes */
  /* the arrow only sweeps the high arcs: a low flat shot that would graze the front of the rim is never offered */
  { float r = (BALLY - hy0) / (hx0 - BALLX); aLo = 45 + (r / (1 + 0.28f * r * r)) * 28.65f + 4; }
  idealA = aLo + 6 + grnd() * 12;
  for (int k = 0; k < 20; k++) {
    /* steep enough coming down that a ball through the middle clears the front of the rim */
    shotV = speed_for(idealA, hx0, hy0);
    float c = cos_(idealA * D2R), s = sin_(idealA * D2R), vx = shotV * c, t = (hx0 - BALLX) / vx, vyd = -shotV * s + GRAV * t;
    if (vyd > vx * 0.9f || idealA > 74) break;
    idealA += 2;
  }
  hs = H_AIM; aimT = grnd() * sweep_period(); bx = BALLX; by = BALLY; bvx = bvy = 0; touched = 0; scored = 0; flyT = 0; slowT = 0; spin = 0; dropT = 0;
}
static void g_new(void) { lives = LIVES; streak = 0; hphase = 0; aimT = 0; new_shot(); }
static void g_after_setscore(void) { new_shot(); }
static void shoot(void) {
  float a = aimA * D2R; bvx = shotV * cos_(a); bvy = -shotV * sin_(a); hs = H_FLY; flyT = 0; prevRel = BALLY - hy; SV.plays++; snd(HDS_TOSS);
}
/* the ball against a small round thing (the front and back of the rim, the board's ends) */
static int bump(float px, float py, float r, float e) {
  float dx = bx - px, dy = by - py, d2 = dx * dx + dy * dy, rr = BR_ + r;
  if (d2 >= rr * rr || d2 < 1e-6f) return 0;
  float d = sqrt_(d2), nx = dx / d, ny = dy / d; bx = px + nx * rr; by = py + ny * rr;
  float rvx = bvx - hvx, rvy = bvy - hvy, vn = rvx * nx + rvy * ny;   /* speeds seen from the moving hoop */
  if (vn < 0) { rvx -= (1 + e) * vn * nx; rvy -= (1 + e) * vn * ny; bvx = hvx + rvx * 0.92f; bvy = hvy + rvy * 0.92f; }
  return 1;
}
static float board_x(void) { return hx + RIMHW + 4; }
static void step_ball(float dt) {
  pbx = bx; pby = by;
  bvy += GRAV * dt; bx += bvx * dt; by += bvy * dt; spin += bvx * dt * 3;
  float bdx = board_x(), b0 = hy - 44, b1 = hy + 8;
  /* the backboard: a flat face toward the shooter and two rounded ends */
  if (by > b0 && by < b1 && bx + BR_ > bdx && pbx + BR_ <= bdx + 6 && bvx > hvx) { bx = bdx - BR_; bvx = hvx - (bvx - hvx) * 0.6f; touched |= 2; snd(HDS_WRONG); }
  if (by > b0 && by < b1 && bx - BR_ < bdx + 4 && pbx - BR_ >= bdx + 4 - 6 && bvx < hvx) { bx = bdx + 4 + BR_; bvx = hvx - (bvx - hvx) * 0.6f; touched |= 2; }
  if (bump(bdx + 2, b0, 2, 0.5f)) touched |= 2;
  if (bump(bdx + 2, b1, 2, 0.5f)) touched |= 2;
  if (bump(hx - RIMHW, hy, KNOB, 0.55f)) { touched |= 1; snd(HDS_CATCH);
#ifdef HD_TEST
    if (getenv("HDDBG2")) printf("   front knob at ball %.1f,%.1f v %.0f,%.0f\n", bx, by, bvx, bvy);
#endif
  }
  if (bump(hx + RIMHW, hy, KNOB, 0.55f)) { touched |= 1; snd(HDS_CATCH); }
  /* through the hoop: the centre crosses the rim line going down, between its front and back */
  float rel = by - hy; int crossed = prevRel < 0 && rel >= 0; prevRel = rel;
  if (!scored && crossed && bvy > hvy && bx > hx - RIMHW + KNOB && bx < hx + RIMHW - KNOB) {
    scored = 1; int swish = !touched, pts = swish ? 3 : 2;
    streak++; if (streak >= 3) pts++;
    score += (u32)pts; if ((u32)streak > run2) run2 = (u32)streak;
    char b[16] = ""; scat(b, swish ? "SWISH +" : "+"); sputi(b, pts, 0); if (streak >= 3) scat(b, "!");
    pop_text(hx, hy - 58, b, swish ? BUTTER : WHITE); snd(swish ? HDS_PERFECT : HDS_GOOD);
    if (score / 6 != (score - pts) / 6) snd(HDS_SERVE);
    dropT = 0.0001f;
  }
  if (by > FLOORY - BR_) { by = FLOORY - BR_; if (bvy > 0) bvy = -bvy * 0.55f; bvx *= 0.85f; if (bvy > -30) bvy = 0; }
  if (bx < BR_) { bx = BR_; bvx = -bvx * 0.6f; }
  if (by < -60) by = -60;
}
static void end_shot(void) {
#ifdef HD_TEST
  if (getenv("HDDBG") && !scored) printf("  missed (touched %d)\n", touched);
#endif
  if (!scored) {
    streak = 0; lives--; snd(lives > 0 ? HDS_DENY : HDS_SPLAT);
    if (lives <= 0) { end_game("OUT OF BALLS!", HDS_SPLAT); }
    else pop_text(hx, hy - 58, "MISS", PINK);
  }
  hs = H_NEXT; nextT = 0;
}
static void g_update(u32 pr, u32 btn, float dt) {
  (void)btn;
  float ox = hx, oy = hy; hoop_at(T, &hx, &hy);
  if (dt > 0) { hvx = (hx - ox) / dt; hvy = (hy - oy) / dt; } if (hvx > 200 || hvx < -200 || hvy > 200 || hvy < -200) hvx = hvy = 0;
  switch (hs) {
    case H_AIM:
      aimT += dt; aimA = aim_angle(aimT);
      if (pr & (HD_PLAY | HD_CENTER)) shoot();
      break;
    case H_FLY: {
      flyT += dt; for (int k = 0; k < 6; k++) step_ball(dt / 6);
      if (dropT > 0) dropT += dt;
      float sp = sqrt_(bvx * bvx + bvy * bvy);
      /* a ball resting on the rim or the board gets a little push, so it never sits there */
      if (sp < 30 && by < FLOORY - BR_ - 1) { slowT += dt; if (slowT > 0.4f) { bvx += bx < hx ? -50 : 50; bvy -= 40; slowT = 0; } } else slowT = 0;
      int gone = bx > SW + BR_ || (by >= FLOORY - BR_ - 0.5f && sp < 60) || flyT > 4.f || (scored && dropT > 0.7f) || (!scored && bx > board_x() + 12 && by > hy + 30);
      if (gone) end_shot();
      break; }
    case H_NEXT: nextT += dt;
      if (endDelay < 0 && nextT > 0.45f) new_shot();
      for (int k = 0; k < 4 && endDelay >= 0; k++) step_ball(dt / 4);
      break;
  }
}

/* ================= drawing: plain flat shapes ================= */
static void draw_gym(void) {
  rectf(0, 0, SW, FLOORY, BG); for (int y = 40; y < FLOORY; y += 40) hline(0, SW - 1, y, BG2);
  rectf(0, FLOORY, SW, SH - FLOORY, GOLD2); hline(0, SW - 1, FLOORY, GOLD); for (int x = 20; x < SW; x += 60) vline(x, FLOORY + 1, SH - 1, TAN);
  hline(0, SW - 1, FLOORY + 14, WHITE);
}
static void draw_kid(void) {
  /* the shooter: flat shapes, arms up to the ball's start spot */
  int x = 46;
  rectf(x - 7, 172, 5, 36, NAVY); rectf(x + 2, 172, 5, 36, NAVY);        /* legs */
  rectf(x - 9, 140, 18, 34, RED);                                       /* shirt */
  circf(x, 128, 9, SKIN); rectf(x - 9, 118, 18, 5, DKBR);               /* head and hair */
  thick(x + 6, 144, iround(BALLX) - 6, iround(BALLY) + 4, SKIN);       /* arm */
}
static void draw_hoop(void) {
  int x = iround(hx), y = iround(hy), bd = iround(board_x());
  rectf(bd + 4, y - 30, 6, FLOORY - y + 30, STEEL);                      /* pole */
  rectf(bd, y - 46, 5, 56, WHITE); rectf(bd, y - 20, 5, 14, RED);         /* board */
  for (int i = 0; i < 4; i++) { int t = i * 4; line(x - iround(RIMHW) + i * 2 + 2, y + t, x - iround(RIMHW) + 6 + i * 2, y + t + 4, LGREY); line(x + iround(RIMHW) - i * 2 - 2, y + t, x + iround(RIMHW) - 6 - i * 2, y + t + 4, LGREY); }
  hline(x - 12, x + 12, y + 16, LGREY); line(x - 12, y + 16, x - 6, y + 4, LGREY); line(x + 12, y + 16, x + 6, y + 4, LGREY); line(x, y + 16, x, y + 4, LGREY);
  rectf(x - iround(RIMHW) - 2, y - 1, iround(RIMHW) * 2 + 5, 3, ORA);   /* rim */
  rectf(x + iround(RIMHW), y - 1, bd - x - iround(RIMHW), 2, ORA);
}
static void draw_ball(float x, float y) {
  int X = iround(x), Y = iround(y); circf(X, Y, (int)BR_, ORA);
  float a = spin * 0.05f; int dx = iround(cos_(a) * 6), dy = iround(sin_(a) * 6);
  line(X - dx, Y - dy, X + dx, Y + dy, DKBR); line(X + dy, Y - dx, X - dy, Y + dx, DKBR);
}
static void draw_aim(void) {
  float a = aimA * D2R, c = cos_(a), s = sin_(a);
  /* the guide: where the ball would fly at this angle, shown in full at first and shorter later */
  float len = preview_len();
  if (len > 0) {
    float vx = shotV * c, vy = -shotV * s, tEnd = (hx0 - BALLX) / vx * len * 1.05f;
    for (int i = 1; i <= 14; i++) { float t = tEnd * i / 14; int px = iround(BALLX + vx * t), py = iround(BALLY + vy * t + 0.5f * GRAV * t * t); if (py < FLOORY) rectf(px - 1, py - 1, 3, 3, LAV); }
  }
  int x0 = iround(BALLX + c * 11), y0 = iround(BALLY - s * 11), x1 = iround(BALLX + c * 38), y1 = iround(BALLY - s * 38);
  thick(x0, y0, x1, y1, YEL);
  float l = a + 2.6f, r = a - 2.6f; trif(x1 + iround(c * 4), y1 - iround(s * 4), x1 + iround(cos_(l) * 8), y1 - iround(sin_(l) * 8), x1 + iround(cos_(r) * 8), y1 - iround(sin_(r) * 8), YEL);
}
static void draw_lives(void) { for (int i = 0; i < LIVES; i++) { int x = SW - 16 - i * 16; circf(x, 10, 5, i < lives ? ORA : DGREY); } }
static void g_draw(void) {
  draw_gym(); draw_kid(); draw_hoop();
  if (hs == H_AIM) { draw_aim(); draw_ball(BALLX, BALLY); }
  else if (hs == H_FLY || (hs == H_NEXT && endDelay >= 0)) draw_ball(bx, by);
  else draw_ball(BALLX, BALLY);
  /* the front of the rim is drawn again over a ball dropping through */
  if (hs != H_AIM && by > hy - BR_ && by < hy + 18 && bx > hx - RIMHW - 8 && bx < hx + RIMHW + 8) rectf(iround(hx) - iround(RIMHW) - 2, iround(hy) - 1, iround(RIMHW) * 2 + 5, 3, ORA);
  draw_lives(); draw_score(WHITE, NAVY);
  if (streak >= 3 && endDelay < 0) text(6, 16, "HOT HAND", ORA, 1);
}
static void g_title_bg(void) { lives = LIVES; hx = hx0 = 244; hy = hy0 = 100; draw_gym(); draw_kid(); draw_hoop(); draw_ball(200, 70); }
static const char *G_TITLE = "HOOPDRIFT", *G_HINT = "PRESS TO SHOOT WHEN THE ARROW IS RIGHT";

/* ================= test hooks ================= */
#ifdef HD_TEST
static float botErr = 0.5f; static int botAt = -1, botN = 0;
/* where the ball crosses the rim height on its way down, against where the hoop will be then */
static float pred_err(float a, float tShoot) {
  float c = cos_(a * D2R), s = sin_(a * D2R), vx = shotV * c, vy = -shotV * s, x, y, tt = 0.3f;
  for (int it = 0; it < 3; it++) { hoop_at(tShoot + tt, &x, &y); float up = BALLY - y, disc = vy * vy - 2 * GRAV * (BALLY - y - 0) * 0; (void)up; (void)disc;
    float A = 0.5f * GRAV, B = vy, C = BALLY - y; float D = B * B - 4 * A * C; if (D < 0) return 999; tt = (-B + sqrt_(D)) / (2 * A); }
  hoop_at(tShoot + tt, &x, &y); return BALLX + vx * tt - x;
}
static u32 g_bot(void) {
  if (scene != SC_PLAY || endDelay >= 0 || hs != H_AIM) { botAt = -1; return 0; }
  if (botAt < 0) {
    /* look ahead: the frame whose angle lands closest to the middle of the rim, then a timing slip of up to botErr frames */
    int best = 20; float be = 1e9f;
    for (int f = 8; f < 150; f++) { float e = fabs_(pred_err(aim_angle(aimT + f / 60.f), T + f / 60.f)); if (e < be) { be = e; best = f; } }
    if (getenv("HDDBG")) printf("aim: best err %.1f at frame %d, move %d amp %.0f score %u\n", be, best, moveKind, mvAmp, score);
    botAt = best + iround((rnd() * 2 - 1) * botErr); if (botAt < 1) botAt = 1; botN = 0;
  }
  if (++botN >= botAt) { botAt = -1; return HD_PLAY; }
  return 0;
}
void gt_extra(void) {
  for (int L = 0; L < 4; L++) {
    int tot = 0, n = 0, hist[21] = { 0 };
    for (int k = 0; k < 40; k++) {
      gt_seed(500 + k * 31); new_game(); scene = SC_PLAY; score = (u32)(L * 12); new_shot(); moveKind = 0; hx = hx0; hy = hy0;
      int best = 0; float be = 1e9f; for (int f = 0; f < 200; f++) { float e = fabs_(pred_err(aim_angle(aimT + f / 60.f), 0)); if (e < be) { be = e; best = f; } }
      int ok = 0;
      for (int off = -10; off <= 10; off++) {
        if (best + off < 0) continue;
        aimA = aim_angle(aimT + (best + off) / 60.f); bx = BALLX; by = BALLY; touched = scored = 0; lives = 3; hvx = hvy = 0; shoot();
        for (int f = 0; f < 300 && hs == H_FLY; f++) { flyT += 1 / 60.f; for (int q = 0; q < 6; q++) step_ball(1 / 360.f); if (flyT > 4 || bx > SW + 10 || (by >= FLOORY - BR_ - 0.5f)) break; }
        if (scored) { ok++; hist[off + 10]++; }
        else if (off == 0 && L == 0 && getenv("HDDBG")) printf("k %d: hoop %.0f,%.0f ideal %.1f aim %.2f v %.0f err %.2f touched %d\n", k, hx0, hy0, idealA, aimA, shotV, pred_err(aimA, 0), touched);
        hs = H_AIM; score = (u32)(L * 12);
      }
      tot += ok; n++;
    }
    printf("score %2d (sweep %.2f s): %.1f good frames on average. by offset:", L * 12, sweep_period(), (float)tot / n);
    for (int i = 0; i < 21; i++) printf(" %d", hist[i]); printf("\n");
  }
}
static float lx, ly; static int same = 0;
static const char *g_check(void) {
  if (scene != SC_PLAY) return 0;
  if (bx != bx || by != by) return "ball position is not a number";
  if (hs == H_FLY && flyT > 4.2f) return "ball flying too long";
  if (hs == H_FLY && bx == lx && by == ly && by < FLOORY - BR_ - 1) { if (++same > 30) return "ball frozen in the air"; } else same = 0;
  lx = bx; ly = by;
  if (hs == H_AIM && (hx - RIMHW < 120 || board_x() > SW - 8 || hy < 40 || hy > 160)) return "hoop out of place";
  if (hs == H_AIM && (shotV < 200 || shotV > 700)) return "odd shot speed";
  return 0;
}
#endif

/* ================= menus (shared) ================= */
static void panel(int x, int y, int w, int h) { rectf(x + 3, y + 3, w, h, DGREY); rectf(x, y, w, h, WHITE); recto(x, y, w, h, DGREY); }
static int menu_list(int x, int y, const char **items, int n, int *s, u32 pr) {
  if (nav) { *s = (*s + n + (nav > 0 ? 1 : -1)) % n; snd(HDS_MENU); }
  int mw = 0; for (int j = 0; j < n; j++) mw = maxi(mw, tw(items[j], 1));
  for (int i = 0; i < n; i++) {
    int on = i == *s;
    if (on) { rectf(x - 4, y + i * 18 - 3, mw + 9, 16, ACCENT); trif(x - 12, y + i * 18, x - 12, y + i * 18 + 8, x - 7, y + i * 18 + 4, ACCENT); }
    text(x, y + i * 18, items[i], on ? WHITE : DGREY, 1);
  }
  if (pr & (HD_PLAY | HD_CENTER)) { snd(HDS_MENU); return *s; }
  return -1;
}
static void new_game(void) {
  score = 0; run2 = 0; newBest = newBest2 = 0; endDelay = -1; endWhy = "";
  for (int i = 0; i < 3; i++) pops[i].t = 0;
  g_new(); SV.games++; mark_save();
}
static void play_update(u32 pr, u32 btn, float dt) {
  if (pr & HD_LEFT) { scene = SC_PAUSE; sel = 0; snd(HDS_MENU); return; }
  for (int i = 0; i < 3; i++) if (pops[i].t > 0) { pops[i].t -= dt; pops[i].y -= dt * 20; }
  if (endDelay >= 0) {
    g_update(0, 0, dt);
    endDelay -= dt;
    if (endDelay < 0) {
      if (score > SV.best) { SV.best = score; newBest = 1; snd(HDS_WIN); } else snd(HDS_LOSE);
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
  textc(161, 55, G_HINT, INK, 1, 0); textc(160, 54, G_HINT, WHITE, 1, 0);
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
  if (pr & HD_LEFT) r = 0;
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
  if (pr & HD_LEFT) r = 1;
  if (r == 0) { new_game(); scene = SC_PLAY; } else if (r == 1) { scene = SC_TITLE; sel = 0; }
}

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.rng = 0x2468ace1u; }
void hd_init(uint32_t seed) { rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; }
void hd_wheel(int ticks) { wheelAcc += ticks; }
void hd_tick(uint32_t btn, float dt) {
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
  if (scene != sc0 && scene == SC_TITLE) { u32 keep = prevBtn; hd_tick(0, 0); prevBtn = keep; }
}
int hd_music(void) { return scene == SC_TITLE ? 1 : scene == SC_OVER ? 0 : 2; }
const uint8_t *hd_framebuffer(void) { return fb; }
void hd_force_full(void) { tilesValid = 0; }
void hd_set_lowfx(int on) { SV.lowfx = (u8)on; }
int hd_dirty_rects(HDRect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int hd_next_sound(void) { return pop_sound(); }
const uint32_t *hd_palette(void) { return PAL; }
const uint16_t *hd_palette565(void) { return PAL565; }
uint8_t *hd_save_data(void) { return (uint8_t *)&SV; }
uint32_t hd_save_size(void) { return sizeof SV; }
int hd_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int hd_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.best > 9999999) SV.best = 9999999; if (SV.best2 > 9999999) SV.best2 = 9999999;   /* a damaged save: keep printed numbers short */
  muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks (shared) ================= */
#ifdef HD_TEST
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
