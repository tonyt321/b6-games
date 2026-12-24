/* Tickstep engine. See ts.h. Plain C99, single file, no libc, no heap.
 * The arrow flips left/right on a beat. A press steps the way the arrow points: right onto the next stair,
 * or a stumble (a short wait) if the next stair is the other way. The stairs crumble from below. */
#include "ts.h"
#ifdef TS_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(TS_FREESTANDING)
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
  0x15131f, 0xffffff, 0x3b3a4f, 0xc9c6d8,
  0x283c6b, 0x46609e, 0x7d93c9,   0x5b2a4d, 0x92406a, 0xd27a8f,   0x1f4d4a, 0x2f7b6e, 0x6fbfa3,   0x4a3168, 0x7a4f9e, 0xb98ad6,
  0xf2e9d8, 0xc6b597, 0x8a7a60,   0xffe8b0, 0xe8b860, 0xa77a2c,
  0xff6b5b, 0xffb4a8, 0x2a2a3a, 0xffd23f, 0x5dd39e, 0xff9f1c, 0x9b5de5, 0xf15bb5, 0x00bbf9, 0xfee440 };
enum { INK, WHITE, DGREY, LGREY, K0A, K0B, K0C, K1A, K1B, K1C, K2A, K2B, K2C, K3A, K3B, K3C,
  STA, STB, STC, SGA, SGB, SGC, SUIT, SUITL, SKIN_D, ARROW, GREEN, ORA, PURP, PINK, CYAN, YEL };
static u16 PAL565[32];
#define C_PANEL WHITE
#define C_EDGE DGREY
#define C_TXT INK
#define C_HI ORA
#define C_HITXT WHITE
#define C_TITLE WHITE
#define C_TITLE_SH INK
#define GAME_NAME "TICKSTEP"
#define GAME_TIP "STEP THE WAY THE ARROW POINTS"
#define GAME_MAGIC 0x5449434bu  /* "TICK" */
#define GAME_VER 1

/* ================= world ================= */
#define NS 64
#define DX 22          /* sideways shift per stair */
#define DY 16          /* rise per stair */
#define SWID 30        /* stair width */
#define SHGT 9
#define BASEY 176      /* screen y of the climber's stair */
#define SPAN 5
#define GRACE 0.08f    /* a press just after the arrow flips still counts for the way it pointed before */
static i8 stX[NS];
static int genK, genX, genDir, genRun;
static int cur, dead, theme, arrow, prevArrow; static float beatT, sinceFlip, crum, hopT, deadT, camK, themeFlash, crumWait;
static int started, titleReady, slip, missed;
static float beat_len(void) { float t = (float)score; if (t > 220) t = 220; return 0.62f - t * 0.0012f; }
static float crum_rate(void) { float t = (float)score; if (t > 220) t = 220; return 0.85f + t * 0.0075f; }
static int sx_of(int k) { return k < 0 ? 0 : stX[k & (NS - 1)]; }
static void gen_until(int k) {
  while (genK < k) {
    if (genRun <= 0) { genDir = grndi(2) ? 1 : -1; if (genX >= SPAN) genDir = -1; else if (genX <= -SPAN) genDir = 1; genRun = 1 + grndi(genK < 30 ? 3 : 4); }
    if (genK > 0) { genX += genDir; if (genX > SPAN || genX < -SPAN) { genX -= 2 * genDir; genDir = -genDir; } }
    stX[genK & (NS - 1)] = (i8)genX; genK++; genRun--;
  }
}
static void new_game(void) {
  genK = 0; genX = 0; genDir = 1; genRun = 0; gen_until(1); gen_until(40);
  cur = 0; slip = 0; missed = 0; dead = 0; theme = 0; arrow = 1; prevArrow = 1; beatT = 0; sinceFlip = 1; crum = -4; hopT = 1; deadT = 0; camK = 0; themeFlash = 0;
  started = 0; crumWait = 0; titleReady = 0;
}
static int next_dir(void) { return sx_of(cur + 1) > sx_of(cur) ? 1 : -1; }
static void play_update(u32 pr, u32 held, float dt) {
  (void)held;
  if (themeFlash > 0) themeFlash -= dt;
  camK += (cur - camK) * (1 - 1.f / (1 + dt * 14 + dt * dt * 70));
  if (fabs_(cur - camK) < 0.02f) camK = (float)cur;
  if (hopT < 1) hopT += dt / 0.1f;
  if (dead) { deadT += dt; crum += crum_rate() * dt; if (deadT > 1.1f) game_over(); return; }
  /* the beat */
  beatT += dt; sinceFlip += dt;
  if (beatT >= beat_len()) { beatT -= beat_len(); if (beatT > beat_len()) beatT = 0; prevArrow = arrow; arrow = -arrow; sinceFlip = 0; snd(SND_TICK); }
  if (started) { if (crumWait > 0) crumWait -= dt; else crum += crum_rate() * dt; }
  if (pr) {
    int want = next_dir(), way = arrow;
    /* fair at the flip: a press just after it may still mean the old way, and one just before it the new way */
    if (way != want && sinceFlip < GRACE && prevArrow == want) way = prevArrow;
    if (way != want && beat_len() - beatT < GRACE * 0.75f) way = -arrow;
    if (way == want) {
      cur++; hopT = 0; score++; SV.total++; snd(SND_ACT);
      if (!started) { started = 1; crumWait = 0.6f; }
      int th = (int)(score / 50) % 4; if (th != theme) { theme = th; themeFlash = 0.8f; snd(SND_STAGE); }
      gen_until(cur + 40);
    } else { dead = 1; deadT = 0; missed = 1; arrow = way; snd(SND_CRASH); return; }   /* stepped into thin air */
  }
  if (crum > cur + 0.999f) { dead = 1; deadT = 0; missed = 0; snd(SND_CRASH); }
}

/* ================= drawing ================= */
static const u8 SKYC[4][3] = { { K0A, K0B, K0C }, { K1A, K1B, K1C }, { K2A, K2B, K2C }, { K3A, K3B, K3C } };
static void draw_sky(int th) {
  const u8 *k = SKYC[th];
  for (int y = 0; y < SH; y++) {
    if (y < 70) hline(0, SW - 1, y, k[0]); else if (y < 110) ditherh(0, SW - 1, y, k[0], k[1], (y - 70) * 16 / 40);
    else if (y < 160) hline(0, SW - 1, y, k[1]); else if (y < 200) ditherh(0, SW - 1, y, k[1], k[2], (y - 160) * 16 / 40); else hline(0, SW - 1, y, k[2]);
  }
}
static int stair_y(int k, float camk) { return BASEY + (int)floor_((camk - k) * DY + 0.5f); }
static void draw_stair(int x, int y, int gold) {
  u8 a = gold ? SGA : STA, b = gold ? SGB : STB, c = gold ? SGC : STC;
  rectf(x - SWID / 2, y, SWID, 3, a); rectf(x - SWID / 2, y + 3, SWID, SHGT - 3, b); hline(x - SWID / 2, x + SWID / 2 - 1, y + SHGT - 1, c);
}
static void draw_climber(int x, int y, int face, int stun, int hop) {
  /* y = the top of the stair under the feet */
  int by = y - 6 - (hop ? 3 : 0), wob = stun ? ((int)(T * 40) & 1 ? 1 : -1) : 0;
  rectf(x - 4 + wob, by - 2, 3, 3, INK); rectf(x + 1 + wob, by - 2, 3, 3, INK);                 /* feet */
  rectf(x - 5 + wob, by - 12, 10, 11, SUIT); rectf(x - 5 + wob, by - 12, 10, 2, SUITL);         /* body */
  circf(x + wob, by - 17, 5, SKIN_D); circf(x + wob, by - 18, 4, WHITE);                           /* head */
  pset(x + face * 2 + wob, by - 18, INK); pset(x + face * 2 + wob, by - 19, INK);                 /* eye looks the way it faces */
  hline(x - 5 + wob, x + 5 + wob, by - 23, SUIT); rectf(x - 3 + wob, by - 26, 7, 3, SUIT);         /* little cap */
}
static void draw_arrow(int x, int y, int d, float frac) {
  /* a fat arrow, with a bar under it that empties until the next flip */
  int c = ARROW;
  rectf(x - 9 - (d > 0 ? 3 : -3), y - 3, 12, 7, c);
  if (d > 0) trif(x + 3, y - 8, x + 3, y + 8, x + 13, y, c); else trif(x - 3, y - 8, x - 3, y + 8, x - 13, y, c);
  int w = (int)(26 * (1 - frac)); rectf(x - 13, y + 11, 26, 3, DGREY); rectf(x - 13, y + 11, w, 3, WHITE);
}
static void draw_scene(float camk, int th, int hideClimber) {
  draw_sky(th);
  int k0 = (int)camk - 6, k1 = (int)camk + 12;
  for (int k = k1; k >= k0; k--) {
    if (k < 0 || k >= genK) continue;
    int x = 160 + sx_of(k) * DX, y = stair_y(k, camk);
    float gone = crum - k;
    if (gone > 0) { y += (int)(gone * gone * 70); if (y > SH + 10) continue; }
    else if (gone > -1) x += ((int)(T * 30) & 1) ? 1 : -1;      /* the next stair to crumble shakes */
    draw_stair(x, y, k > 0 && k % 50 == 0);
  }
  (void)hideClimber;
}
static void draw_play(void) {
  draw_scene(camK, theme, 0);
  int x0 = 160 + sx_of(slip ? cur + 1 : cur - 1) * DX, x1 = 160 + sx_of(cur) * DX, y = stair_y(cur, camK);
  float h = hopT < 1 ? hopT : 1; int x = (cur > 0 || slip) ? x0 + (int)((x1 - x0) * h) : x1;
  if (!dead) {
    draw_climber(x, y, arrow, 0, hopT < 1);
    draw_arrow(x, y - 52, arrow, beatT / beat_len());
  } else {
    int dy = (int)(deadT * deadT * 500), dx = missed ? arrow * (int)(minf(deadT, 0.12f) / 0.12f * DX) : 0;
    if (y + dy < SH + 30) draw_climber(x + dx, y + dy, arrow, 1, 0);
    if (deadT > 0.2f) textc(160, 60, missed ? "WRONG WAY!" : "TOO SLOW!", YEL, 2, 1);
  }
  draw_score_top(WHITE, INK);
  char b[24] = "BEST "; sputi(b, (i32)SV.best, 0); textr(312, 10, b, WHITE, 1);
  /* how close the crumbling is */
  float gap = cur - crum; int n = gap < 0 ? 0 : (int)gap; if (n > 8) n = 8;
  for (int i = 0; i < 8; i++) rectf(8 + i * 7, 12, 5, 8, i < n ? (n <= 2 ? PINK : GREEN) : DGREY);
  if (!started && !dead) textc(160, 206, "PRESS WHEN IT POINTS UP THE STAIRS", WHITE, 1, 1);
  if (themeFlash > 0) textc(160, 50, "FASTER!", YEL, 2, 1);
  pops_draw();
}
static void draw_title_bg(void) {
  if (!titleReady) { u32 keep = SV.rng; SV.rng = 777; new_game(); SV.rng = keep; titleReady = 1; }
  float k = T * 1.5f; k = 6 + k - 24.f * floor_(k / 24.f); int ki = (int)k; float f = k - ki;
  draw_scene(k - 4, 0, 1);
  int x0 = 160 + sx_of(ki - 1) * DX, x1 = 160 + sx_of(ki) * DX;
  draw_climber(x0 + (int)((x1 - x0) * (f < 0.3f ? f / 0.3f : 1)), stair_y(ki, k - 4), x1 >= x0 ? 1 : -1, 0, f < 0.3f);
}

#ifdef TS_TEST
/* autopilot: reacts to the arrow after a reaction time and taps at most `rate` times a second */
static float botReact = 0.05f, botRate = 10, botWait = 0, botSince = 0; static int botLastArrow = 0, botLast = 0;
void tst_noise(float s) { botReact = 0.05f + s; botRate = s > 0 ? 6.5f : 10; }
u32 tst_unfair(void) { return 0; }
int tst_dead(void) { return dead; }
float tst_progress(void) { return cur + T * 0.001f + (started ? 0 : T); }
const char *tst_check(void) {
  if (crum != crum || camK != camK) return "NaN";
  if (!dead && crum > cur + 1.001f) return "standing on a crumbled stair";
  return 0;
}
u32 tst_bot(void) {
  if (scene != SC_PLAY || dead) return 0;
  if (botLast) { botLast = 0; return 0; }
  botSince += 1.f / 60;
  if (arrow != botLastArrow) { botLastArrow = arrow; botWait = botReact * (0.6f + grnd() * 0.8f); }
  if (botWait > 0) { botWait -= 1.f / 60; return 0; }
  if (botSince < 1.f / botRate) return 0;
  if (arrow == next_dir()) { botSince = 0; botLast = 1; return TS_PLAY; }
  return 0;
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
  if (pr & (TS_PLAY | TS_CENTER)) { snd(SND_MENU); return *s; }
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
  if (pr & TS_LEFT) r = 0;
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
  if (pr & TS_LEFT) r = 1;
  if (r == 0) start_run(); else if (r == 1) { scene = SC_TITLE; sel = 0; }
}

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = GAME_MAGIC; SV.ver = GAME_VER; SV.rng = 0x2468ace1u; }
void ts_init(uint32_t seed) { rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; }
void ts_wheel(int ticks) { wheelAcc += ticks; }
void ts_tick(uint32_t btn, float dt) {
  if (dt > 0.05f) dt = 0.05f; if (dt < 0) dt = 0; T += dt; overT += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; }
  int sc0 = scene;
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_PLAY: {
      if (pr & TS_LEFT) { scene = SC_PAUSE; sel = 0; scene_pause(0); break; }
      u32 act = btn & (TS_PLAY | TS_CENTER), apr = pr & (TS_PLAY | TS_CENTER);
      if (needRelease) { if (act) act = apr = 0; else needRelease = 0; }   /* the press that started the run does not also play */
      pops_update(dt);
      play_update(apr, act, dt);
      if (scene == SC_PLAY) draw_play(); else if (scene == SC_OVER) scene_over(0);
      break; }
    case SC_PAUSE: scene_pause(pr); break;
    case SC_OVER: scene_over(pr); break;
  }
  if (scene != sc0 && scene == SC_TITLE) { u32 keep = prevBtn; ts_tick(0, 0); prevBtn = keep; }
}
int ts_music(void) { return scene == SC_TITLE ? 1 : scene == SC_OVER ? 0 : 2; }
const uint8_t *ts_framebuffer(void) { return fb; }
void ts_force_full(void) { tilesValid = 0; }
void ts_set_lowfx(int on) { SV.lowfx = (u8)on; }
int ts_dirty_rects(TsRect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int ts_next_sound(void) { return pop_sound(); }
const uint32_t *ts_palette(void) { return PAL; }
const uint16_t *ts_palette565(void) { return PAL565; }
uint8_t *ts_save_data(void) { return (uint8_t *)&SV; }
uint32_t ts_save_size(void) { return sizeof SV; }
int ts_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int ts_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != GAME_MAGIC || s->ver != GAME_VER) return 0;
  memcpy(&SV, data, sizeof SV); muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  if (SV.best > 9999999u) SV.best = 0; if (SV.best2 > 9999999u) SV.best2 = 0;   /* a damaged save must not overflow the text buffers */
  scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef TS_TEST
int tst_scene(void) { return scene; }
u32 tst_score(void) { return score; }
void tst_start(void) { start_run(); needRelease = 0; }
void tst_scene_set(int s) { scene = s; sel = 0; T = 0; }
void tst_seed(u32 s) { SV.rng = s * 2654435761u | 1; rs = SV.rng; }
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
