/* Hopbox engine. See hb.h. Plain C99, single file, no libc, no heap.
 * The box runs right on its own. Press to jump, hold to jump again as soon as it lands.
 * Spikes, pits and block steps come in an endless stream; the run speeds up as the score climbs. */
#include "hb.h"
#ifdef HB_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(HB_FREESTANDING)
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
static u8 (*dmap__p)[TCY][TCX];
#define dmap (*dmap__p)

static int dirty_rects_(Rect_ *out, int max) {
  int n = 0, full = !tilesValid, over = 0;
  for (int ty = 0; ty < TCY; ty++) for (int tx = 0; tx < TCX; tx++) {
    u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * SW + tx * DTILE;
    for (int r = 0; r < DTILE; r++, p += SW) for (int q = 0; q < DTILE; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
    u32 *slot = &tileHash[ty * TCX + tx]; dmap[ty][tx] = (u8)(full || *slot != hsh); *slot = hsh;
  }
  tilesValid = 1;
  if (full) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = SW; out[0].h = SH; return 1; }
  /* runs of changed tiles in each row, stacked into taller rectangles where they line up */
  for (int ty = 0; ty < TCY && !over; ty++) for (int tx = 0; tx < TCX; tx++) {
    if (!dmap[ty][tx]) continue; int e = tx; while (e + 1 < TCX && dmap[ty][e + 1]) e++;
    int merged = 0;
    for (int k = 0; k < n && !merged; k++) if (out[k].x == tx * DTILE && out[k].w == (e - tx + 1) * DTILE && out[k].y + out[k].h == ty * DTILE) { out[k].h += DTILE; merged = 1; }
    if (!merged) { if (n >= max) { over = 1; break; } out[n].x = (u16)(tx * DTILE); out[n].y = (u16)(ty * DTILE); out[n].w = (u16)((e - tx + 1) * DTILE); out[n].h = DTILE; n++; }
    tx = e;
  }
  if (!over) return n;
  /* too many pieces: one band per tile row, from its first to its last changed tile (still far less than the whole screen) */
  n = 0;
  for (int ty = 0; ty < TCY; ty++) {
    int a = -1, b = -1; for (int tx = 0; tx < TCX; tx++) if (dmap[ty][tx]) { if (a < 0) a = tx; b = tx; }
    if (a < 0) continue;
    if (n && out[n - 1].x == a * DTILE && out[n - 1].w == (b - a + 1) * DTILE && out[n - 1].y + out[n - 1].h == ty * DTILE) { out[n - 1].h += DTILE; continue; }
    if (n >= max) { out[0].x = 0; out[0].y = 0; out[0].w = SW; out[0].h = SH; return 1; }
    out[n].x = (u16)(a * DTILE); out[n].y = (u16)(ty * DTILE); out[n].w = (u16)((b - a + 1) * DTILE); out[n].h = DTILE; n++;
  }
  return n;
}
static void make565(const u32 *pal, u16 *out) { for (int i = 0; i < 32; i++) { u32 c = pal[i]; out[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); } }
/* sound queue */
static int sndq[16], sndh = 0, sndt = 0, muted = 0;
static void snd(int s) { int n = (sndt + 1) & 15; if (n == sndh) return; sndq[sndt] = s; sndt = n; }
static int pop_sound(void) { if (sndh == sndt) return 0; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return muted ? 0 : s; }

/* ================= shared game state ================= */
enum { SND_NONE, SND_MENU, SND_ACT, SND_LAND, SND_SCORE, SND_GEM, SND_CRASH, SND_OVER, SND_BEST, SND_STAGE, SND_TICK, NSND };
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER };
typedef struct {
  u32 magic; u16 ver; u8 mute, lowfx;
  u32 best, games, total, rng, playT, best2;
} Save;
static Save SV;
static int dirty = 0;
static void mark_save(void) { dirty = 1; }
static int scene = SC_TITLE, sel = 0, nav = 0, menuAcc = 0, newBest = 0, needRelease = 0;
static float T = 0, overT = 0;
static u32 score = 0;
static u32 grng(void) { u32 x = SV.rng ? SV.rng : 1; x ^= x << 13; x ^= x >> 17; x ^= x << 5; SV.rng = x; return x; }
static float grnd(void) { return (grng() >> 8) * (1.f / 16777216.f); }
static int grndi(int n) { return n > 0 ? (int)(grng() % (u32)n) : 0; }
/* call once when the run has ended and its little end animation has played */
static void game_over(void) {
  scene = SC_OVER; sel = 0; overT = 0; SV.games++;
  newBest = score > SV.best; if (newBest) SV.best = score;
  mark_save(); snd(newBest ? SND_BEST : SND_OVER);
}
typedef struct { float x, y, t; char s[16]; u8 c; } Pop;
static Pop pops[4];
static void pop_text(float x, float y, const char *s, int c) {
  int k = 0; for (int i = 1; i < 4; i++) if (pops[i].t < pops[k].t) k = i;
  Pop *p = &pops[k]; p->x = x; p->y = y; p->t = 0.7f; p->c = (u8)c; int i = 0; for (; s[i] && i < 15; i++) p->s[i] = s[i]; p->s[i] = 0;
}
static void pops_update(float dt) { for (int i = 0; i < 4; i++) if (pops[i].t > 0) { pops[i].t -= dt; pops[i].y -= 30 * dt; } }
static void pops_draw(void) { for (int i = 0; i < 4; i++) if (pops[i].t > 0) textc((int)pops[i].x, (int)pops[i].y, pops[i].s, pops[i].c, 1, 1); }
static void pops_clear(void) { for (int i = 0; i < 4; i++) pops[i].t = 0; }
/* score at the top in big text, best under it */
static void draw_score_top(int c, int sh) {
  char b[16] = ""; sputi(b, (i32)score, 0);
  int x = 160 - tw(b, 3) / 2; text(x + 2, 8 + 2, b, sh, 3); text(x, 8, b, c, 3);
}

/* ================= palette ================= */
static const u32 PAL[32] = {
  0x10101a, 0xffffff, 0x404050, 0xc8c8d8,
  0x2b1b5e, 0x5a2d82, 0xb04a8a,   0x0f3b4a, 0x1d6f7a, 0x4fb3a8,   0x5a1e1e, 0xa8402a, 0xf08a3c,   0x0c2a1a, 0x1e5a34, 0x5aa84a,
  0x4a3cb0, 0x8f7ff0,   0x16505e, 0x63c7d0,   0x7a2a10, 0xffb060,   0x1f4f2a, 0x8fe07a,
  0x1a1428, 0x08060e, 0xffd23a, 0xb8860b, 0xe8e8f0, 0xe03a3a, 0xffe066, 0xff7a2a };
enum { INK, WHITE, DGREY, LGREY, S0A, S0B, S0C, S1A, S1B, S1C, S2A, S2B, S2C, S3A, S3B, S3C,
  B0, B0L, B1, B1L, B2, B2L, B3, B3L, GROUND, PIT, BOX, BOXD, SPIKE, RED, GOLD, ORA };
static u16 PAL565[32];
#define C_PANEL WHITE
#define C_EDGE DGREY
#define C_TXT INK
#define C_HI ORA
#define C_HITXT WHITE
#define C_TITLE WHITE
#define C_TITLE_SH INK
#define GAME_NAME "HOPBOX"
#define GAME_TIP "PRESS TO JUMP, HOLD TO KEEP JUMPING"
#define GAME_MAGIC 0x48504258u  /* "HPBX" */
#define GAME_VER 1

/* ================= world ================= */
#define TS 16          /* tile size */
#define GY 184         /* screen y of the ground top */
#define BOXX 80        /* the box's screen x */
#define NC 64          /* columns kept in the ring */
#define JUMP_TILES 4.0f /* a jump always covers this many tiles, whatever the speed... */
#define JUMP_H 42.f    /* ...and rises this high */
#define SNAP 5.f       /* landing on a block edge this far below its top still counts */
#define STEPDT (1.f / 120)
static i8 colH[NC]; static u8 colSpk[NC];   /* height of the column in tiles (-1 = pit), spike on top */
static int genC, genH, genLast;   /* genLast: extra flat tiles the last feature needs after it */
typedef struct { float x, y, vy, coy, rot; u8 ground; } Box;
static Box P;
static int dead; static float deadT, buf, themeFlash;
static int theme;
typedef struct { float x, y, vx, vy; } Bit;
static Bit bits[10];
static float spd(float x) { float t = x / 32.f; if (t > 500) t = 500; if (t < 0) t = 0; return 150.f + t * 0.13f; }
static int colh(int c) { return c < 0 ? 0 : colH[c & (NC - 1)]; }
static int colspk(int c) { return c < 0 ? 0 : colSpk[c & (NC - 1)]; }
static float coltop(int c) { int h = colh(c); return h < 0 ? -1000.f : h * (float)TS; }

static void put(int h, int s) { colH[genC & (NC - 1)] = (i8)h; colSpk[genC & (NC - 1)] = (u8)s; genC++; }
static void gen_feature(void) {
  int d = genC < 110 ? 0 : genC < 260 ? 1 : genC < 500 ? 2 : genC < 850 ? 3 : 4;
  int flat = 2 + grndi(d < 1 ? 4 : d < 3 ? 3 : 2) + (d < 1 ? 1 : 0);
  if (flat < 3 + genLast) flat = 3 + genLast;   /* room to land (after a drop or a step up) and take off again */
  for (int i = 0; i < flat; i++) put(genH, 0);
  genLast = 0;
  for (;;) {
    int r = grndi(100);
    if (r < 30) { int k = (d >= 1 && grndi(3) == 0) ? 2 : 1; for (int i = 0; i < k; i++) put(genH, 1); return; }
    if (r < 44 && genH < 3) { genH++; genLast = 1; return; }
    if (r < 50 && d >= 2 && genH <= 1) { put(genH, 0); genH += 2; genLast = 1; return; }
    if (r < 62 && genH > 0) { int h0 = genH; genH = grndi(genH); genLast = (h0 - genH + 1) / 2 + 1; return; }
    if (r < 76) { int w = (d >= 2 && grndi(2)) ? 3 : 2; for (int i = 0; i < w; i++) put(-1, 0); return; }
    if (r < 88 && genH < 3) { int w = 1 + grndi(2); for (int i = 0; i < w; i++) put(genH + 1, 0); genLast = w; return; }
    if (r < 96 && d >= 3 && genH < 3) { put(genH, 0); put(genH + 1, 1); genLast = 1; return; }
  }
}
static void gen_until(int c) { while (genC < c) gen_feature(); }

/* one physics step; returns 1 when the box crashes. jumped/landed report what happened. */
static int jumped, landed;
static int box_step(Box *b, int want, float dt) {
  float s = spd(b->x), ta = JUMP_TILES * TS / s, g = 8 * JUMP_H / (ta * ta), v0 = 4 * JUMP_H / ta;
  if (want && (b->ground || b->coy > 0)) { b->vy = v0; b->ground = 0; b->coy = 0; jumped = 1; }
  float py = b->y;
  b->x += s * dt;
  if (!b->ground) { b->vy -= g * dt; b->y += b->vy * dt; b->coy -= dt; b->rot += 90.f * dt / ta; }
  else { float r = b->rot - 90.f * floor_(b->rot / 90.f + 0.5f); b->rot -= clampf(r, -900 * dt, 900 * dt); }
  int c0 = (int)floor_((b->x + 1) / TS), c1 = (int)floor_((b->x + 15) / TS);
  float top = -1000;
  for (int c = c0; c <= c1; c++) {
    float t = coltop(c);
    if (b->y < t - 0.01f) {
      if (b->y >= t - SNAP || (py >= t - SNAP && b->vy <= 0)) { b->y = t; if (b->vy < 0) b->vy = 0; }
      else return 1;   /* ran into the side of a block */
    }
    if (t > top) top = t;
  }
  if (b->ground) { if (b->y > top + 0.5f) { b->ground = 0; b->coy = 0.07f; b->vy = 0; } }
  else if (b->y <= top + 0.01f && b->vy <= 0) { b->y = top; b->vy = 0; b->ground = 1; landed = 1; }
  for (int c = c0; c <= c1; c++) if (colspk(c)) {
    float t = coltop(c), sx = c * (float)TS;
    if (b->x + 14 > sx + 5 && b->x + 2 < sx + 11 && b->y + 1 < t + 9 && b->y + 14 > t) return 1;
  }
  if (b->y < -60) return 1;
  return 0;
}
/* a whole frame in small steps, so the jump is the same at any frame rate */
static int box_frame(Box *b, int want, float dt) {
  while (dt > 1e-6f) { float h = dt > STEPDT ? STEPDT : dt; dt -= h; if (box_step(b, want, h)) return 1; }
  return 0;
}

static void new_game(void) {
  genC = 0; genH = 0; genLast = 0; for (int i = 0; i < 14; i++) put(0, 0);
  gen_until(40);
  memset(&P, 0, sizeof P); P.x = 2 * TS; P.ground = 1;
  dead = 0; deadT = 0; buf = 0; theme = 0; themeFlash = 0;
}
static void crash(void) {
  dead = 1; deadT = 0; snd(SND_CRASH);
  for (int i = 0; i < 10; i++) { float a = TAU * i / 10 + grnd() * 0.4f, v = 80 + grnd() * 120; bits[i].x = BOXX + 8; bits[i].y = GY - P.y - 8; bits[i].vx = cos_(a) * v + 40; bits[i].vy = sin_(a) * v - 120; }
}
static void play_update(u32 pr, u32 held, float dt) {
  if (dead) {
    deadT += dt;
    for (int i = 0; i < 10; i++) { bits[i].vy += 600 * dt; bits[i].x += bits[i].vx * dt; bits[i].y += bits[i].vy * dt; }
    if (deadT > 0.8f) game_over();
    return;
  }
  if (pr) buf = 0.12f; else if (buf > 0) buf -= dt;
  jumped = landed = 0;
  int was = P.ground;
  if (box_frame(&P, held || buf > 0, dt)) { crash(); return; }
  if (jumped) { buf = 0; snd(SND_ACT); }
  if (landed && !was) snd(SND_LAND);
  u32 sc = (u32)((P.x - 2 * TS) / 32.f); if (sc > score) score = sc;
  int th = (int)(score / 200) % 4; if (th != theme) { theme = th; snd(SND_STAGE); themeFlash = 0.6f; }
  if (themeFlash > 0) themeFlash -= dt;
  gen_until((int)(P.x / TS) + 40);
}

/* ================= drawing ================= */
static const u8 SKY[4][3] = { { S0A, S0B, S0C }, { S1A, S1B, S1C }, { S2A, S2B, S2C }, { S3A, S3B, S3C } };
static const u8 BLK[4][2] = { { B0, B0L }, { B1, B1L }, { B2, B2L }, { B3, B3L } };
static void draw_sky(int th) {
  const u8 *k = SKY[th];
  for (int y = 0; y < GY; y++) {
    if (y < 70) hline(0, SW - 1, y, k[0]);
    else if (y < 100) ditherh(0, SW - 1, y, k[0], k[1], (y - 70) * 16 / 30);
    else if (y < 140) hline(0, SW - 1, y, k[1]);
    else if (y < 170) ditherh(0, SW - 1, y, k[1], k[2], (y - 140) * 16 / 30);
    else hline(0, SW - 1, y, k[2]);
  }
}
static void draw_far(float camx, int th) {   /* outlines of far-off boxes that slide by slowly */
  int off = (int)floor_(camx * 0.125f) * 2;
  for (int i = -1; i < 6; i++) {
    int wi = i + off / 80, x = wi * 80 - off, h = 24 + (int)((wi * 37u) % 3) * 10, y = 112 + (int)((wi * 53u) % 4) * 12;
    recto(x + 20, y, h, h, SKY[th][2]); recto(x + 24, y + 4, h - 8, h - 8, SKY[th][2]);
  }
}
static void draw_world(float camx, int th) {
  int c0 = (int)floor_(camx / TS) - 1, c1 = c0 + SW / TS + 2;
  for (int c = c0; c <= c1; c++) {
    int sx = c * TS - (int)floor_(camx), h = colh(c);
    if (h < 0) { rectf(sx, GY, TS, SH - GY, PIT); continue; }
    rectf(sx, GY, TS, SH - GY, GROUND); hline(sx, sx + TS - 1, GY, BLK[th][1]); hline(sx, sx + TS - 1, GY + 1, BLK[th][1]);
    rectf(sx + 4, GY + 12, 6, 2, BLK[th][0]);
    for (int k = 0; k < h; k++) { int y = GY - (k + 1) * TS; rectf(sx, y, TS, TS, BLK[th][0]); recto(sx, y, TS, TS, BLK[th][1]); recto(sx + 4, y + 4, 8, 8, BLK[th][1]); }
    if (colspk(c)) { int ty = GY - h * TS; trif(sx + 1, ty - 1, sx + 14, ty - 1, sx + 8, ty - 15, SPIKE); line(sx + 1, ty - 1, sx + 8, ty - 15, INK); line(sx + 14, ty - 1, sx + 8, ty - 15, INK); }
  }
}
static void draw_box(int cx, int cy, float rot) {
  float a = rot * D2R, cs = cos_(a), sn = sin_(a);
  #define RP(px, py, ox, oy) px = cx + (int)floor_((ox) * cs - (oy) * sn + 0.5f); py = cy + (int)floor_((ox) * sn + (oy) * cs + 0.5f)
  int x0, y0, x1, y1, x2, y2, x3, y3;
  float hs[2] = { 8.5f, 6.5f }; u8 col[2] = { BOXD, BOX };
  for (int k = 0; k < 2; k++) { float h = hs[k];
    RP(x0, y0, -h, -h); RP(x1, y1, h, -h); RP(x2, y2, h, h); RP(x3, y3, -h, h);
    trif(x0, y0, x1, y1, x2, y2, col[k]); trif(x0, y0, x2, y2, x3, y3, col[k]); }
  RP(x0, y0, 1.5f, -3.5f); RP(x1, y1, 4.5f, -3.5f); RP(x2, y2, 4.5f, -0.5f); RP(x3, y3, 1.5f, -0.5f);
  trif(x0, y0, x1, y1, x2, y2, INK); trif(x0, y0, x2, y2, x3, y3, INK);
  #undef RP
}
static void draw_play(void) {
  float camx = P.x - BOXX;
  draw_sky(theme); draw_far(camx, theme); draw_world(camx, theme);
  if (!dead) draw_box(BOXX + 8, GY - (int)floor_(P.y + 0.5f) - 8, P.rot);
  else for (int i = 0; i < 10; i++) if (bits[i].y < GY - 2) rectf((int)bits[i].x - 2, (int)bits[i].y - 2, 4, 4, i & 1 ? BOX : BOXD);
  draw_score_top(WHITE, INK);
  char b[24] = "BEST "; sputi(b, (i32)SV.best, 0); textr(312, 10, b, WHITE, 1);
  if (themeFlash > 0) textc(160, 50, "FASTER!", GOLD, 2, 1);
  pops_draw();
}
static void draw_title_bg(void) {
  float camx = T * 40.f;
  draw_sky(0); draw_far(camx, 0);
  /* a fixed little scene: a step and two spikes */
  for (int c = 0; c <= SW / TS; c++) { int sx = c * TS; rectf(sx, GY, TS, SH - GY, GROUND); hline(sx, sx + TS - 1, GY, B0L); hline(sx, sx + TS - 1, GY + 1, B0L); }
  for (int k = 0; k < 2; k++) { int sx = 208 + k * TS; rectf(sx, GY - TS, TS, TS, B0); recto(sx, GY - TS, TS, TS, B0L); recto(sx + 4, GY - TS + 4, 8, 8, B0L); }
  for (int k = 0; k < 2; k++) { int sx = 112 + k * TS, ty = GY; trif(sx + 1, ty - 1, sx + 14, ty - 1, sx + 8, ty - 15, SPIKE); }
  float ph = T - 1.1f * floor_(T / 1.1f), u = ph / 0.55f; float hy = u < 1 ? 4 * JUMP_H * u * (1 - u) : 0;
  draw_box(56 + 8, GY - (int)hy - 8, u < 1 ? u * 90 : 0);
}

#ifdef HB_TEST
/* ===== autopilot that plans its jumps with the same physics =====
 * plan_ok: can the box get past goal from state b, choosing jumps (at most depth more of them)? */
static int plan_ok(Box b, float goal, int depth) {
  const float dt = 1.f / 60;
  for (int f = 0; f < 400; f++) {
    if (b.x >= goal) return 1;
    if (depth > 0 && (b.ground || b.coy > 0)) { Box j = b; if (!box_frame(&j, 1, dt) && plan_ok(j, goal, depth - 1)) return 1; }
    if (box_frame(&b, 0, dt)) return 0;
  }
  return 1;
}
static float botNoise = 0; static int botWait = -1; static u32 unfair = 0; static float lastUnfairX = -1;
float hbt_progress(void) { return P.x; }
const char *hbt_check(void) { if (P.x != P.x || P.y != P.y) return "NaN"; if (P.y < -100 && !dead) return "fell through"; if (!dead && P.ground && P.y < -0.5f) return "standing below ground"; return 0; }
u32 hbt_unfair(void) { return unfair; }
void hbt_noise(float s) { botNoise = s; }
int hbt_dead(void) { return dead; }
u32 hbt_bot(void) {
  if (scene != SC_PLAY || dead) { botWait = -1; return 0; }
  if (!P.ground && P.coy <= 0) { botWait = -1; return 0; }
  if (botWait > 0) { botWait--; return 0; }
  if (botWait == 0) { botWait = -1; return HB_PLAY; }
  const float dt = 1.f / 60; Box b = P; int F = 0;
  int died = 0;
  for (; F < 90; F++) { if (!b.ground && b.coy <= 0) break; if (box_frame(&b, 0, dt)) { died = 1; break; } }
  if (F >= 90) return 0;                     /* nothing to jump yet */
  if (!died && plan_ok(b, P.x + 13 * TS, 4)) return 0;   /* stepping off this ledge is fine: decide after the drop */
  /* jump frames that still leave a way through the next few obstacles */
  u8 ok[91]; b = P; int any = 0;
  float goal = P.x + 13 * TS;
  for (int f = 0; f <= F && f < 90; f++) { Box j = b; ok[f] = (u8)(!box_frame(&j, 1, dt) && plan_ok(j, goal, 4)); any |= ok[f]; if (box_frame(&b, 0, dt)) { ok[f + 1] = 0; F = f; break; } }
  if (!any) { if (P.x != lastUnfairX) { unfair++; lastUnfairX = P.x; } return HB_PLAY; }
  int e = F; while (e >= 0 && !ok[e]) e--; int s = e; while (s > 0 && ok[s - 1]) s--;
  int mid = (s + e) / 2;
 if (e - s > 24) mid = e - 8;     /* long windows: jump late, like a person would */
  int t = mid + (int)((grnd() * 2 - 1) * botNoise * 60 + (grnd() < 0.5f ? 0.5f : -0.5f));
  if (t < 0) t = 0;
  if (t == 0) return HB_PLAY;
  botWait = t - 1; return 0;
}
#endif

/* ================= menus ================= */
static void panel(int x, int y, int w, int h) { rectf(x + 3, y + 3, w, h, C_EDGE); rectf(x, y, w, h, C_PANEL); recto(x, y, w, h, C_EDGE); }
static int menu_list(int x, int y, const char **items, int n, int *s, u32 pr) {
  if (nav) { *s = (*s + n + (nav > 0 ? 1 : -1)) % n; snd(SND_MENU); }
  int mw = 0; for (int j = 0; j < n; j++) mw = maxi(mw, tw(items[j], 1));
  for (int i = 0; i < n; i++) {
    int on = i == *s;
    if (on) { rectf(x - 4, y + i * 18 - 3, mw + 9, 16, C_HI); trif(x - 12, y + i * 18, x - 12, y + i * 18 + 8, x - 7, y + i * 18 + 4, C_HI); }
    text(x, y + i * 18, items[i], on ? C_HITXT : C_TXT, 1);
  }
  if (pr & (HB_PLAY | HB_CENTER)) { snd(SND_MENU); return *s; }
  return -1;
}
static void start_run(void) { new_game(); pops_clear(); score = 0; scene = SC_PLAY; needRelease = 1; }
static void scene_title(u32 pr) {
  draw_title_bg();
  int w = tw(GAME_NAME, 3); text(160 - w / 2 + 2, 22, GAME_NAME, C_TITLE_SH, 3); text(160 - w / 2, 20, GAME_NAME, C_TITLE, 3);
  textc(160, 54, GAME_TIP, C_TITLE, 1, 1);
  panel(112, 80, 120, 50);
  const char *it[2] = { "PLAY", SV.mute ? "SOUND: OFF" : "SOUND: ON" };
  int r = menu_list(132, 90, it, 2, &sel, pr);
  char b[32] = "BEST "; sputi(b, (i32)SV.best, 1); textc(172, 140, b, C_TITLE, 2, 1);
  if (r == 0) start_run();
  else if (r == 1) { SV.mute ^= 1; muted = SV.mute; mark_save(); }
}
static void scene_pause(u32 pr) {
  draw_play();
  panel(96, 64, 128, 74);
  textc(160, 72, "PAUSED", C_TXT, 1, 0);
  const char *it[3] = { "RESUME", "START AGAIN", "QUIT" };
  int r = menu_list(120, 88, it, 3, &sel, pr);
  if (pr & HB_LEFT) r = 0;
  if (r == 0) { scene = SC_PLAY; needRelease = 1; } else if (r == 1) start_run(); else if (r == 2) { scene = SC_TITLE; sel = 0; }
}
static void scene_over(u32 pr) {
  draw_play();
  if (overT < 0.45f) pr = 0;   /* a tap meant for the game just before the end does not pick a menu line */
  panel(76, 40, 168, 136);
  textc(160, 50, "GAME OVER", C_TXT, 2, 0);
  char b[32] = ""; sputi(b, (i32)score, 1); textc(160, 78, b, C_TXT, 3, 0);
  if (newBest) textc(160, 112, "NEW BEST!", ((int)(T * 4) & 1) ? C_HI : C_TXT, 1, 0);
  else { b[0] = 0; scat(b, "BEST "); sputi(b, (i32)SV.best, 1); textc(160, 112, b, C_TXT, 1, 0); }
  const char *it[2] = { "PLAY AGAIN", "TITLE" };
  int r = menu_list(120, 134, it, 2, &sel, pr);
  if (pr & HB_LEFT) r = 1;
  if (r == 0) start_run(); else if (r == 1) { scene = SC_TITLE; sel = 0; }
}

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = GAME_MAGIC; SV.ver = GAME_VER; SV.rng = 0x2468ace1u; }
void hb_init(uint32_t seed) { rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; }
void hb_wheel(int ticks) { wheelAcc += ticks; }
void hb_tick(uint32_t btn, float dt) {
  if (dt > 0.05f) dt = 0.05f; if (dt < 0) dt = 0; T += dt; overT += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; }
  int sc0 = scene;
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_PLAY: {
      if (pr & HB_LEFT) { scene = SC_PAUSE; sel = 0; scene_pause(0); break; }
      u32 act = btn & (HB_PLAY | HB_CENTER), apr = pr & (HB_PLAY | HB_CENTER);
      if (needRelease) { if (act) act = apr = 0; else needRelease = 0; }   /* the press that started the run does not also play */
      pops_update(dt);
      play_update(apr, act, dt);
      if (scene == SC_PLAY) draw_play(); else if (scene == SC_OVER) scene_over(0);
      break; }
    case SC_PAUSE: scene_pause(pr); break;
    case SC_OVER: scene_over(pr); break;
  }
  if (scene != sc0 && scene == SC_TITLE) { u32 keep = prevBtn; hb_tick(0, 0); prevBtn = keep; }
}
int hb_music(void) { return scene == SC_TITLE ? 1 : scene == SC_OVER ? 0 : 2; }
const uint8_t *hb_framebuffer(void) { return fb; }
void hb_force_full(void) { tilesValid = 0; }
void hb_set_lowfx(int on) { SV.lowfx = (u8)on; }
int hb_dirty_rects(HbRect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int hb_next_sound(void) { return pop_sound(); }
const uint32_t *hb_palette(void) { return PAL; }
const uint16_t *hb_palette565(void) { return PAL565; }
uint8_t *hb_save_data(void) { return (uint8_t *)&SV; }
uint32_t hb_save_size(void) { return sizeof SV; }
int hb_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int hb_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != GAME_MAGIC || s->ver != GAME_VER) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.best > 9999999) SV.best = 9999999; if (SV.best2 > 9999999) SV.best2 = 9999999;   /* a damaged save: keep printed numbers short */
  muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef HB_TEST
int hbt_scene(void) { return scene; }
u32 hbt_score(void) { return score; }
void hbt_start(void) { start_run(); needRelease = 0; }
void hbt_scene_set(int s) { scene = s; sel = 0; T = 0; }
void hbt_seed(u32 s) { SV.rng = s * 2654435761u | 1; rs = SV.rng; }
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  dmap__p = (void *)(memory + at); at += (sizeof *dmap__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  return at;
}
