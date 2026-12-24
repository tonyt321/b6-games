/* Upright engine. See ur.h. Plain C99, single file, no libc, no heap.
 * A bottle stands on a table. Hold to charge the flick, let go to flip it across the room onto the next
 * table, stool, shelf or crate. Land it standing up. The next target appears on the other side. */
// @ONELINE@ hold to charge, let go to flip a bottle onto tables and shelves so it lands standing.
// @CTRL@ hold to charge the flick, let go to flip the bottle
#define PAL30 0xeadbbd
#define PAL31 0xc9ae86
#define MAGIC 0x55505254u  /* "UPRT" */
#define VER 1
#include "ur.h"
#ifdef UR_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(UR_FREESTANDING)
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
#ifdef UR_TEST
void gt_seed(u32 s);
#endif
#define ACCENT TEAL

/* ================= layout and tuning ================= */
#define FLOORY 212
#define BW 6.f          /* half the width of the bottle */
#define BH 16.f         /* half its height */
#define GRAV 700.f
#define LAUNCH_DEG 60.f
#define VLO 200.f       /* flick speed with an empty meter... */
#define VHI 520.f       /* ...and a full one */
#define TILT_OK 32.f    /* lands standing if it touches down within this many degrees of upright */
#define TILT_PERFECT 5.f
#define HOLD_MAX 4.f    /* a hold this long flips it anyway */
enum { B_STAND, B_CHARGE, B_AIR, B_SETTLE, B_TIP, B_REST, B_DROP };
enum { K_TABLE, K_STOOL, K_SHELF, K_CRATE };
typedef struct { float x0, x1, top; u8 kind, on; } Plat;
static Plat pl[2];                /* pl[cur] holds the bottle, pl[cur ^ 1] is the target */
static int cur, dir, bs, turns, landedOn, fails, perfectRun;
static float cx, cy, vx, vy, ang, w, chargeT, stT, tilt, pivx, pivy, side, baseX, baseY, tIdeal, appear;
static float meter_p(float t, float per) { float u = t / per; u -= floor_(u); return u < 0.5f ? u * 2 : 2 - u * 2; }
static float meter_period(void) { float p = 1.8f - score * 0.008f; return p < 1.3f ? 1.3f : p; }
/* the flick speed that drops the bottle's centre from (x0, y0) onto (x1, y1) at the launch angle, and the time it takes */
static float need_speed(float dx, float dy, float *t) {
  float c = cos_(LAUNCH_DEG * D2R), s = sin_(LAUNCH_DEG * D2R), tn = s / c, den = 2 * c * c * (dy + dx * tn);
  if (den <= 0) { *t = 1; return 9999; }
  float v = sqrt_(GRAV * dx * dx / den); *t = dx / (v * c); return v;
}
static float ideal_p(void) {
  Plat *a = &pl[cur], *b = &pl[cur ^ 1]; float t;
  float v = need_speed(fabs_((b->x0 + b->x1) * 0.5f - baseX), b->top - a->top, &t);
  return (v - VLO) / (VHI - VLO);
}
static int level(void) { return (int)score / 4; }
/* a new target on the side the bottle is not on, placed so the ideal flick is well inside the meter */
static int window_frames(void);
static void new_target(void) {
  Plat *b = &pl[cur ^ 1]; int lv = level();
  dir = baseX < SW / 2 ? 1 : -1;   /* the target goes on the side with more room */
  for (int tries = 0; tries < 60; tries++) {
    int k = rndi(4); if (lv < 1 && k == K_STOOL) k = K_TABLE;
    float wdt = k == K_TABLE ? 64 - lv * 3 : k == K_STOOL ? 34 - lv : k == K_SHELF ? 52 - lv * 2 : 46 - lv * 2;
    if (wdt < (k == K_STOOL ? 26 : 34)) wdt = k == K_STOOL ? 26 : 34;
    float top = k == K_SHELF ? 96 + grnd() * 50 : k == K_STOOL ? 160 + grnd() * 20 : k == K_CRATE ? 168 + grnd() * 22 : 146 + grnd() * 26;
    float room = dir > 0 ? SW - 10 - wdt * 0.5f - baseX : baseX - 10 - wdt * 0.5f;
    float lo = minf(110, room), hi = minf(room, 150 + lv * 8); if (hi > 215) hi = 215;
    float span = lo + grnd() * maxf(0, hi - lo), mid = baseX + dir * span;
    if (mid - wdt * 0.5f < 10 || mid + wdt * 0.5f > SW - 10) continue;
    if (dir > 0 ? mid - wdt * 0.5f < pl[cur].x1 + 24 : mid + wdt * 0.5f > pl[cur].x0 - 24) continue;
    b->x0 = mid - wdt * 0.5f; b->x1 = mid + wdt * 0.5f; b->top = top; b->kind = (u8)k; b->on = 1;
    float p = ideal_p(); if (p < 0.16f || p > 0.86f) continue;
    turns = (lv >= 3 && k == K_SHELF && grnd() < 0.5f) ? 2 : 1;
    if (turns == 2 && p < 0.4f) turns = 1;
    /* fair: there must always be a few release frames that work, more early on */
    int need = lv < 2 ? 7 : lv < 5 ? 5 : 4;
    if (tries < 50 && window_frames() < need) continue;
    return;
  }
  /* nothing fitted: a plain table at the far end of the room */
  b->kind = K_TABLE; b->top = 160; turns = 1; b->on = 1;
  if (dir > 0) { b->x0 = SW - 76; b->x1 = SW - 12; } else { b->x0 = 12; b->x1 = 76; }
}
static void launch(float p);
static void step_air(float dt);
/* how many release frames land this target standing (a dry run of the flight, nothing kept) */
static int window_frames(void) {
  float s0[16] = { cx, cy, vx, vy, ang, w, stT, endDelay, tilt, baseX, baseY, pivx, pivy, side, chargeT, tIdeal };
  int b0 = bs, l0 = landedOn, q0 = sndt; u32 pl0 = SV.plays; const char *e0 = endWhy;
  float per = meter_period(); int f0 = iround(ideal_p() * per * 0.5f * 60), ok = 0;
  for (int off = -10; off <= 10; off++) {
    if (f0 + off < 0) continue;
    endDelay = -1; cx = baseX; cy = baseY - BH; launch(meter_p((f0 + off) / 60.f, per));
    for (int f = 0; f < 400 && bs == B_AIR; f++) for (int k = 0; k < 4 && bs == B_AIR; k++) step_air(0.25f / 60);
    if (bs == B_SETTLE && landedOn != cur) ok++;
    bs = b0;
  }
  cx = s0[0]; cy = s0[1]; vx = s0[2]; vy = s0[3]; ang = s0[4]; w = s0[5]; stT = s0[6]; endDelay = s0[7]; tilt = s0[8];
  baseX = s0[9]; baseY = s0[10]; pivx = s0[11]; pivy = s0[12]; side = s0[13]; chargeT = s0[14]; tIdeal = s0[15];
  bs = b0; landedOn = l0; sndt = q0; SV.plays = pl0; endWhy = e0;
  return ok;
}
static void stand_at(float x, float top) { baseX = x; baseY = top; ang = 0; cx = x; cy = top - BH; bs = B_STAND; stT = 0; }
static void g_new(void) {
  cur = 0; dir = 1; fails = 0; perfectRun = 0;
  pl[0].kind = K_TABLE; pl[0].x0 = 24; pl[0].x1 = 92; pl[0].top = 160; pl[0].on = 1;
  stand_at(58, 160); new_target(); appear = 1;
}
static void g_after_setscore(void) { new_target(); }
static float lowest(float a) { return fabs_(BH * cos_(a * D2R)) + fabs_(BW * sin_(a * D2R)); }
static void launch(float p) {
  float v = VLO + p * (VHI - VLO), c = cos_(LAUNCH_DEG * D2R), s = sin_(LAUNCH_DEG * D2R);
  Plat *b = &pl[cur ^ 1]; float t; need_speed(fabs_((b->x0 + b->x1) * 0.5f - baseX), b->top - pl[cur].top, &t); tIdeal = t;
  vx = dir * v * c; vy = -v * s; w = dir * 360.f * turns / tIdeal; ang = 0; bs = B_AIR; stT = 0; SV.plays++; snd(URS_TOSS);
}
static const char *WHY_FELL = "IT FELL OVER!", *WHY_MISS = "IT MISSED!", *WHY_EDGE = "IT FELL OFF THE EDGE!";
/* the bottle tips over its corner on side sd (+1 right) from where it stands */
static void start_tip(float sd, float top) {
  side = sd; float a = ang * D2R, rx = cos_(a), ry = sin_(a);
  float bx = cx - sin_(a) * BH, by = cy + cos_(a) * BH;   /* centre of the base */
  pivx = bx + sd * BW * rx; pivy = by + sd * BW * ry; if (pivy > top) pivy = top;
  if (sd * ang < 4) ang = sd * 4;   /* make sure it goes the way it is falling */
  w = sd * 90; bs = B_TIP; stT = 0;
}
static Plat *plat_under(float x, float y, float tol) {
  for (int i = 0; i < 2; i++) if (pl[i].on && x >= pl[i].x0 - tol && x <= pl[i].x1 + tol && y >= pl[i].top - 3 && y <= pl[i].top + 8) return &pl[i];
  return 0;
}
static void touch_down(Plat *p, float top) {
  tilt = angdiff(ang, 0); float bx = cx - sin_(ang * D2R) * BH;
#ifdef UR_TEST
  if (getenv("URDBG")) printf("touch: plat %d (cur %d) tilt %.1f bx %.1f x0 %.1f x1 %.1f turns %d score %u vx %.0f\n", p ? (int)(p - pl) : -1, cur, tilt, bx, p ? p->x0 : 0, p ? p->x1 : 0, turns, score, vx);
#endif
  if (!p) { /* the floor */ cy -= (cy + lowest(ang)) - top; start_tip(tilt >= 0 ? 1 : -1, top); end_game(WHY_MISS, URS_SPLAT); return; }
  landedOn = (int)(p - pl);
  float inner = (bx - p->x0) < (p->x1 - bx) ? bx - p->x0 : p->x1 - bx, outward = (bx - p->x0) < (p->x1 - bx) ? -1.f : 1.f;
  if (inner < 0) { cy -= (cy + lowest(ang)) - top; start_tip(outward, top); end_game(WHY_EDGE, URS_SPLAT); return; }
  float ok = turns == 2 ? TILT_OK * 1.4f : TILT_OK;
  if (fabs_(tilt) >= ok || (inner < BW && tilt * outward > 8)) {
    cy -= (cy + lowest(ang)) - top; start_tip(fabs_(tilt) >= ok ? (tilt >= 0 ? 1.f : -1.f) : outward, top); end_game(WHY_FELL, URS_SPLAT); return;
  }
  baseX = bx; baseY = top; bs = B_SETTLE; stT = 0; snd(URS_CATCH);
}
static void step_air(float dt) {
  float px = cx;
  vy += GRAV * dt; cx += vx * dt; cy += vy * dt; ang += w * dt;
  if (cx < BW + 2) { cx = BW + 2; vx = -vx * 0.4f; w = -w * 0.5f; }
  if (cx > SW - BW - 2) { cx = SW - BW - 2; vx = -vx * 0.4f; w = -w * 0.5f; }
  float lo = cy + lowest(ang);
  if (vy > 0) for (int i = 0; i < 2; i++) {
    Plat *p = &pl[i]; if (!p->on) continue;
    float bx = cx - sin_(ang * D2R) * BH;
    if (lo >= p->top && lo - vy * dt <= p->top + 1 && bx >= p->x0 - BW && bx <= p->x1 + BW) { cy -= lo - p->top; touch_down(p, p->top); return; }
    /* hits the side of a table on the way down */
    if (lo > p->top + 2 && cy < (p->kind == K_SHELF ? p->top + 10 : FLOORY) && cx + BW > p->x0 && cx - BW < p->x1 && !(px + BW > p->x0 && px - BW < p->x1)) {
      cx = vx > 0 ? p->x0 - BW : p->x1 + BW; vx = -vx * 0.35f; w *= 0.6f;
    }
  }
  if (lo >= FLOORY) { cy -= lo - FLOORY; touch_down(0, FLOORY); }
}
static void g_update(u32 pr, u32 btn, float dt) {
  stT += dt; if (appear < 1) appear = minf(1, appear + dt * 4);
  switch (bs) {
    case B_STAND:
      if (pr & (UR_PLAY | UR_CENTER)) { bs = B_CHARGE; chargeT = 0; snd(URS_POUR); }
      break;
    case B_CHARGE:
      if ((btn & (UR_PLAY | UR_CENTER)) && chargeT < HOLD_MAX) chargeT += dt;
      else launch(meter_p(chargeT, meter_period()));
      break;
    case B_AIR: for (int k = 0; k < 4 && bs == B_AIR; k++) step_air(dt * 0.25f); if (bs == B_AIR && stT > 5) { touch_down(0, FLOORY); } break;
    case B_SETTLE: {
      /* rocks back to standing: the water low in the bottle pulls it upright */
      float e = 1.f; for (float t = 0; t < stT && e > 0.001f; t += 0.01f) e *= 0.9f;
      ang = tilt * cos_(stT * 26.f) * e; if (stT > 0.45f) ang = 0;
      float a = ang * D2R; cx = baseX + sin_(a) * BH; cy = baseY - cos_(a) * BH;
      if (stT > 0.5f) {
        if (landedOn == cur) { stand_at(baseX, baseY); break; }   /* back on the same table: try again */
        int perfect = fabs_(tilt) <= TILT_PERFECT, pts = (perfect ? 2 : 1) + (turns == 2 ? 2 : 0);
        score += (u32)pts; if (perfect) { perfectRun++; run2 = run2 > (u32)perfectRun ? run2 : (u32)perfectRun; } else perfectRun = 0;
        char b[16] = ""; scat(b, perfect ? "PERFECT +" : "+"); sputi(b, pts, 0);
        pop_text(baseX, baseY - 50, b, perfect ? BUTTER : WHITE); snd(perfect ? URS_PERFECT : URS_GOOD);
        if (score / 4 != (score - pts) / 4) snd(URS_SERVE);
        int keep = cur ^ 1; pl[cur].on = 0; cur = keep; stand_at(baseX, baseY); new_target(); appear = 0;
      }
      break; }
    case B_TIP: {
      w += side * (500 + 1600 * fabs_(sin_(ang * D2R))) * dt; ang += w * dt;
      if (side * ang >= 90) ang = side * 90;
      float a = ang * D2R, rx = cos_(a), ry = sin_(a), bx = pivx - side * BW * rx, by = pivy - side * BW * ry;
      cx = bx + sin_(a) * BH; cy = by - cos_(a) * BH;
      if (side * ang >= 90) {
        Plat *p = plat_under(cx, pivy, 0);
        if (pivy < FLOORY - 1 && !p) { bs = B_DROP; vx = side * 50; vy = 0; w = side * 240; }
        else { bs = B_REST; }
      }
      break; }
    case B_DROP: vy += GRAV * dt; cx += vx * dt; cy += vy * dt; ang += w * dt;
      if (cy + lowest(ang) >= FLOORY) { ang = angdiff(ang, 0) >= 0 ? 90 : -90; cy = FLOORY - BW; bs = B_REST; }
      break;
    case B_REST: break;
  }
}

/* ================= drawing: plain flat shapes ================= */
static void draw_room(void) {
  rectf(0, 0, SW, 150, BG); rectf(0, 150, SW, FLOORY - 150, BG2); hline(0, SW - 1, 150, TAN);
  /* a window and a picture on the wall, never moving */
  rectf(130, 62, 60, 50, WHITE); rectf(134, 66, 24, 42, SKY); rectf(162, 66, 24, 42, SKY); rectf(130, 112, 60, 4, TAN);
  rectf(244, 56, 30, 22, TAN); rectf(247, 59, 24, 16, LAV);
  rectf(0, FLOORY, SW, SH - FLOORY, BR); for (int x = 0; x < SW; x += 40) vline(x, FLOORY + 1, SH - 1, DKBR); hline(0, SW - 1, FLOORY, DKBR);
}
static void draw_plat(const Plat *p, float grow) {
  if (!p->on) return;
  int x0 = iround(p->x0), x1 = iround(p->x1), t = iround(p->top), mid = (x0 + x1) / 2;
  if (grow < 1) { int hw = iround((x1 - x0) * 0.5f * grow); x0 = mid - hw; x1 = mid + hw; if (hw < 2) return; }
  switch (p->kind) {
    case K_TABLE: rectf(x0, t, x1 - x0 + 1, 7, BR); hline(x0, x1, t, TAN); rectf(x0 + 4, t + 7, 5, FLOORY - t - 7, DKBR); rectf(x1 - 8, t + 7, 5, FLOORY - t - 7, DKBR); break;
    case K_STOOL: rectf(x0, t, x1 - x0 + 1, 6, RED2); hline(x0, x1, t, RED); rectf(mid - 2, t + 6, 5, FLOORY - t - 9, STEEL); rectf(mid - 12, FLOORY - 3, 25, 3, STEEL); break;
    case K_SHELF: rectf(x0, t, x1 - x0 + 1, 5, TEAL2); hline(x0, x1, t, TEAL);
      trif(x0 + 6, t + 5, x0 + 16, t + 5, x0 + 6, t + 15, DGREY); trif(x1 - 6, t + 5, x1 - 16, t + 5, x1 - 6, t + 15, DGREY); break;
    case K_CRATE: rectf(x0, t, x1 - x0 + 1, FLOORY - t, GOLD2); recto(x0, t, x1 - x0 + 1, FLOORY - t, DKBR);
      line(x0, t, x1, FLOORY - 1, DKBR); line(x1, t, x0, FLOORY - 1, DKBR); hline(x0, x1, t, GOLD); break;
  }
}
static void draw_bottle(float x, float y, float a) {
  float r = a * D2R, ux = sin_(r), uy = -cos_(r);   /* up along the bottle */
  rbox(x, y, a, BW, BH - 3, TEAL);                           /* the glass body */
  rbox(x - ux * 6, y - uy * 6, a, BW - 2, 6, BLUE);          /* the water in the lower part */
  rbox(x + ux * 1, y + uy * 1, a, BW, 3, WHITE);             /* the label */
  rbox(x + ux * (BH - 2), y + uy * (BH - 2), a, 3, 3, TEAL); /* the neck */
  rbox(x + ux * (BH + 1), y + uy * (BH + 1), a, 3, 1.5f, RED); /* the cap */
}
static void draw_meter(void) {
  int x = dir > 0 ? 6 : SW - 16, y0 = 60, h = 130;
  rectf(x, y0, 10, h, DGREY); rectf(x + 2, y0 + 2, 6, h - 4, INK);
  float p = bs == B_CHARGE ? meter_p(chargeT, meter_period()) : 0;
  int f = iround((h - 4) * p); if (f > 0) rectf(x + 2, y0 + h - 2 - f, 6, f, p > 0.8f ? ORA : YEL);
}
static void g_draw(void) {
  draw_room();
  draw_plat(&pl[cur], 1); draw_plat(&pl[cur ^ 1], appear);
  if (turns == 2 && bs <= B_CHARGE) { Plat *b = &pl[cur ^ 1]; textc(iround((b->x0 + b->x1) * 0.5f), iround(b->top) - 28, "2 FLIPS", PURP, 1, 0); }
  float sq = bs == B_CHARGE ? meter_p(chargeT, meter_period()) * 3 : 0;
  draw_bottle(cx, cy + sq, ang);
  draw_meter();
  draw_score(WHITE, DGREY);
}
static void g_title_bg(void) {
  draw_room(); Plat a = { 30, 96, 160, K_TABLE, 1 }, b = { 220, 270, 120, K_SHELF, 1 }; draw_plat(&a, 1); draw_plat(&b, 1);
  draw_bottle(64, 160 - BH, 0); draw_bottle(170, 96, 130 + T * 0);
}
static const char *G_TITLE = "UPRIGHT", *G_HINT = "HOLD TO CHARGE, LET GO TO FLIP";

/* ================= test hooks ================= */
#ifdef UR_TEST
static float botErr = 0.5f, botRel = 0; static int botWait = 0;
static u32 g_bot(void) {
  if (scene != SC_PLAY || endDelay >= 0) return 0;
  if (bs == B_STAND) { if (++botWait < 12) return 0; botWait = 0;
    /* when to let go: the moment the rising meter reads the ideal flick, give or take botErr frames */
    botRel = ideal_p() * meter_period() * 0.5f + (rnd() * 2 - 1) * botErr / 60.f; if (botRel < 0) botRel = 0; return UR_PLAY; }
  if (bs == B_CHARGE) return chargeT + 0.5f / 60 >= botRel ? 0 : UR_PLAY;
  return 0;
}
static float lastX, lastY; static int sameN = 0;
/* how many frames either side of the ideal release still land it standing, over many targets */
void gt_extra(void) {
  int lv[4] = { 0, 12, 24, 40 };
  for (int L = 0; L < 4; L++) {
    int tot = 0, n = 0, hist[17] = { 0 };
    for (int k = 0; k < 40; k++) {
      gt_seed(1000 + k * 77); new_game(); scene = SC_PLAY; score = (u32)lv[L]; new_target();
      float per = meter_period(), pi = ideal_p(); int f0 = iround(pi * per * 0.5f * 60);
      int ok = 0;
      for (int off = -8; off <= 8; off++) {
        float sx = baseX, sy = baseY; int sb = bs; endDelay = -1;
        chargeT = (f0 + off) / 60.f; if (chargeT < 0) continue; launch(meter_p(chargeT, per));
        for (int f = 0; f < 600 && bs == B_AIR; f++) g_update(0, 0, 1 / 60.f);
        int good = bs == B_SETTLE && landedOn != cur; if (good) { ok++; hist[off + 8]++; }
        stand_at(sx, sy); bs = sb; endDelay = -1;
      }
      tot += ok; n++;
    }
    printf("score %2d (meter %.2f s): %.1f good release frames on average. by offset:", lv[L], meter_period(), (float)tot / n);
    for (int i = 0; i < 17; i++) printf(" %d", hist[i]); printf("\n");
  }
}
static const char *g_check(void) {
  if (scene != SC_PLAY) return 0;
  if (cx != cx || cy != cy || ang != ang) return "bottle position is not a number";
  if (bs == B_AIR && stT > 4.5f) return "bottle in the air too long";
  if (bs == B_SETTLE && stT > 1) return "bottle settling too long";
  if (bs == B_TIP && stT > 2) return "bottle tipping too long";
  if ((bs == B_STAND || bs == B_CHARGE) && endDelay < 0 && (cy + BH > FLOORY + 1 || cx < 0 || cx > SW)) return "standing bottle outside the room";
  if (bs == B_STAND && endDelay < 0 && !plat_under(baseX, baseY, 0)) return "standing on nothing";
  for (int i = 0; i < 2; i++) if (pl[i].on && (pl[i].x0 < 4 || pl[i].x1 > SW - 4)) return "a table sticks out of the room";
  if (bs == B_STAND) { float p = ideal_p(); if (p < 0.1f || p > 0.95f) return "target out of reach of the meter"; }
  if (bs == B_AIR && cx == lastX && cy == lastY) { if (++sameN > 10) return "bottle frozen in the air"; } else sameN = 0;
  lastX = cx; lastY = cy;
  return 0;
}
#endif

/* ================= menus (shared) ================= */
static void panel(int x, int y, int w, int h) { rectf(x + 3, y + 3, w, h, DGREY); rectf(x, y, w, h, WHITE); recto(x, y, w, h, DGREY); }
static int menu_list(int x, int y, const char **items, int n, int *s, u32 pr) {
  if (nav) { *s = (*s + n + (nav > 0 ? 1 : -1)) % n; snd(URS_MENU); }
  int mw = 0; for (int j = 0; j < n; j++) mw = maxi(mw, tw(items[j], 1));
  for (int i = 0; i < n; i++) {
    int on = i == *s;
    if (on) { rectf(x - 4, y + i * 18 - 3, mw + 9, 16, ACCENT); trif(x - 12, y + i * 18, x - 12, y + i * 18 + 8, x - 7, y + i * 18 + 4, ACCENT); }
    text(x, y + i * 18, items[i], on ? WHITE : DGREY, 1);
  }
  if (pr & (UR_PLAY | UR_CENTER)) { snd(URS_MENU); return *s; }
  return -1;
}
static void new_game(void) {
  score = 0; run2 = 0; newBest = newBest2 = 0; endDelay = -1; endWhy = "";
  for (int i = 0; i < 3; i++) pops[i].t = 0;
  g_new(); SV.games++; mark_save();
}
static void play_update(u32 pr, u32 btn, float dt) {
  if (pr & UR_LEFT) { scene = SC_PAUSE; sel = 0; snd(URS_MENU); return; }
  for (int i = 0; i < 3; i++) if (pops[i].t > 0) { pops[i].t -= dt; pops[i].y -= dt * 20; }
  if (endDelay >= 0) {
    g_update(0, 0, dt);
    endDelay -= dt;
    if (endDelay < 0) {
      if (score > SV.best) { SV.best = score; newBest = 1; snd(URS_WIN); } else snd(URS_LOSE);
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
  if (pr & UR_LEFT) r = 0;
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
  if (pr & UR_LEFT) r = 1;
  if (r == 0) { new_game(); scene = SC_PLAY; } else if (r == 1) { scene = SC_TITLE; sel = 0; }
}

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.rng = 0x2468ace1u; }
void ur_init(uint32_t seed) { rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; }
void ur_wheel(int ticks) { wheelAcc += ticks; }
void ur_tick(uint32_t btn, float dt) {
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
  if (scene != sc0 && scene == SC_TITLE) { u32 keep = prevBtn; ur_tick(0, 0); prevBtn = keep; }
}
int ur_music(void) { return scene == SC_TITLE ? 1 : scene == SC_OVER ? 0 : 2; }
const uint8_t *ur_framebuffer(void) { return fb; }
void ur_force_full(void) { tilesValid = 0; }
void ur_set_lowfx(int on) { SV.lowfx = (u8)on; }
int ur_dirty_rects(URRect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int ur_next_sound(void) { return pop_sound(); }
const uint32_t *ur_palette(void) { return PAL; }
const uint16_t *ur_palette565(void) { return PAL565; }
uint8_t *ur_save_data(void) { return (uint8_t *)&SV; }
uint32_t ur_save_size(void) { return sizeof SV; }
int ur_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int ur_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV); muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  if (SV.best > 9999999u) SV.best = 0; if (SV.best2 > 9999999u) SV.best2 = 0;   /* a damaged save must not overflow the text buffers */
  scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks (shared) ================= */
#ifdef UR_TEST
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
