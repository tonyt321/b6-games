/* Rotorhop engine. See rh.h. Plain C99, single file, no libc, no heap.
 * The copter climbs by itself. It speeds up sideways in the way it leans; a press flips the lean.
 * Each beam has one gap with a hammer swinging from each side of it. Touch anything and it falls. */
#include "rh.h"
#ifdef RH_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(RH_FREESTANDING)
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
  0x14141e, 0xffffff, 0x3a3f4e, 0xc9cfd8,
  0x7ec8f2, 0xa9dcf7, 0xd2eefb,   0xf7b267, 0xf9cf9a, 0xfde7c8,   0x6f5fbf, 0x9a8fdc, 0xc8c1f0,   0x52b788, 0x95d5b2, 0xd8f3dc,
  0x2f6f9f, 0x4f94c7,   0xd17a22, 0xf0a04b,   0x463a8c, 0x6d5fc0,   0x2d6a4f, 0x40916c,
  0xffcf3f, 0xe2a400, 0xe63946, 0x1d3557, 0x8d99ae, 0x5c677d, 0xff7a2a, 0xffe066 };
enum { INK, WHITE, DGREY, LGREY, K0A, K0B, K0C, K1A, K1B, K1C, K2A, K2B, K2C, K3A, K3B, K3C,
  M0, M0L, M1, M1L, M2, M2L, M3, M3L, BODY, BODYD, ROTR, GLASS, ROPE, HEAD, ORA, GOLD };
static u16 PAL565[32];
#define C_PANEL WHITE
#define C_EDGE DGREY
#define C_TXT INK
#define C_HI ORA
#define C_HITXT WHITE
#define C_TITLE INK
#define C_TITLE_SH WHITE
#define GAME_NAME "ROTORHOP"
#define GAME_TIP "PRESS TO FLIP WHICH WAY IT DRIFTS"
#define GAME_MAGIC 0x524f544fu  /* "ROTO" */
#define GAME_VER 1

/* ================= world ================= */
#define CY 168         /* the copter's screen y */
#define CR 6           /* the copter's touch radius (a little smaller than it looks) */
#define ACC 430.f      /* sideways acceleration */
#define VMAX 135.f
#define WALL 6         /* posts on both sides */
#define BEAM_GAP 140   /* height between beams */
#define BEAM_H 10
#define ROPE_L 18
#define HAMMER_R 6
#define SWING_AMP 0.7f  /* radians */
#define SWING_W 3.3f     /* radians per second */
#define NB 8
typedef struct { float x, vx, alt, t; int d; } Cop;
static Cop C;
static float beamAlt[NB], beamGx[NB], beamGw[NB]; static int nextBeam, passedBeam;  /* beam k sits in slot k % NB */
static int started, dead, theme; static float deadT, themeFlash, deadVy, deadSpin;
static float climb(float alt) { float t = alt / BEAM_GAP; if (t > 60) t = 60; return 66.f + t * 0.4f; }
static void add_beam(void) {
  int k = nextBeam++; float prevX = k ? beamGx[(k - 1) % NB] : 160;
  float gw = 100 - (k > 40 ? 16 : k * 0.4f);
  float gx = prevX + (grnd() * 2 - 1) * 95; float lo = WALL + gw / 2 + 18, hi = SW - WALL - gw / 2 - 18;
  if (gx < lo) gx = lo + grnd() * 30; if (gx > hi) gx = hi - grnd() * 30;
  beamAlt[k % NB] = 150 + k * (float)BEAM_GAP; beamGx[k % NB] = gx; beamGw[k % NB] = gw;
}
/* hammer k side s (-1 left, +1 right): pivot under the beam at the gap's edge */
static void hammer(int k, int s, float t, float *hx, float *ha) {
  int slot = k % NB; float px = beamGx[slot] + s * beamGw[slot] * 0.5f, pa = beamAlt[slot];
  float th = SWING_AMP * sin_(SWING_W * t + k * 1.7f);
  *hx = px + sin_(th) * ROPE_L; *ha = pa - cos_(th) * ROPE_L;
}
static float seg_d2(float px, float py, float ax, float ay, float bx, float by) {
  float dx = bx - ax, dy = by - ay, l = dx * dx + dy * dy, u = l > 0 ? ((px - ax) * dx + (py - ay) * dy) / l : 0;
  u = clampf(u, 0, 1); float ex = ax + u * dx - px, ey = ay + u * dy - py; return ex * ex + ey * ey;
}
/* one step of the copter; returns 1 when it hits something */
static int cop_step(Cop *c, float dt) {
  c->t += dt; c->alt += climb(c->alt) * dt;
  c->vx = clampf(c->vx + c->d * ACC * dt, -VMAX, VMAX); c->x += c->vx * dt;
  if (c->x < WALL + CR || c->x > SW - WALL - CR) return 1;
  for (int k = maxi(0, nextBeam - NB); k < nextBeam; k++) {
    int s = k % NB; float a = beamAlt[s], gl = beamGx[s] - beamGw[s] / 2, gr = beamGx[s] + beamGw[s] / 2;
    if (a - c->alt > 60 || c->alt - a > 60) continue;
    /* the beam: two solid pieces either side of the gap */
    if (c->alt + CR > a && c->alt - CR < a + BEAM_H) {
      float nx = clampf(c->x, gl, gr);     /* nearest point of the gap's opening */
      if (c->x - CR < gl || c->x + CR > gr) {
        float ex = c->x < gl ? gl : gr, ey = clampf(c->alt, a, a + BEAM_H);
        if (c->x < gl || c->x > gr || (c->x - ex) * (c->x - ex) + (c->alt - ey) * (c->alt - ey) < CR * CR) return 1;
      }
      (void)nx;
    }
    for (int sd = -1; sd <= 1; sd += 2) {
      float hx, ha; hammer(k, sd, c->t, &hx, &ha);
      float px = beamGx[s] + sd * beamGw[s] * 0.5f;
      { float qx = clampf(c->x, hx - 7, hx + 7), qa = clampf(c->alt, ha - 5, ha + 5);   /* the head is a 14x10 block */
        if ((qx - c->x) * (qx - c->x) + (qa - c->alt) * (qa - c->alt) < (CR - 1.f) * (CR - 1.f)) return 1; }
      if (seg_d2(c->x, c->alt, px, a, hx, ha) < (CR + 0.5f) * (CR + 0.5f)) return 1;
    }
  }
  return 0;
}
static int cop_frame(Cop *c, float dt) { while (dt > 1e-6f) { float h = dt > 1.f / 120 ? 1.f / 120 : dt; dt -= h; if (cop_step(c, h)) return 1; } return 0; }
static void new_game(void) {
  memset(&C, 0, sizeof C); C.x = 160; C.d = 1;
  nextBeam = 0; passedBeam = 0; for (int i = 0; i < NB - 2; i++) add_beam();
  started = 0; dead = 0; deadT = 0; theme = 0; themeFlash = 0;
}
static void play_update(u32 pr, u32 held, float dt) {
  (void)held;
  if (themeFlash > 0) themeFlash -= dt;
  if (dead) { deadT += dt; deadVy += 700 * dt; deadSpin += 9 * dt; C.t += dt; if (deadT > 1.0f) game_over(); return; }
  if (!started) { C.t += dt; if (pr) { started = 1; C.d = 1; snd(SND_ACT); } return; }
  if (pr) { C.d = -C.d; snd(SND_TICK); }
  if (cop_frame(&C, dt)) { dead = 1; deadT = 0; deadVy = -120; deadSpin = 0; snd(SND_CRASH); return; }
  while (passedBeam < nextBeam && C.alt - CR > beamAlt[passedBeam % NB] + BEAM_H) {
    passedBeam++; score++; snd(SND_SCORE);
    int th = (int)(score / 20) % 4; if (th != theme) { theme = th; themeFlash = 0.8f; snd(SND_STAGE); }
  }
  while (nextBeam < passedBeam + NB - 2) add_beam();
}

/* ================= drawing ================= */
static const u8 SKYC[4][3] = { { K0A, K0B, K0C }, { K1A, K1B, K1C }, { K2A, K2B, K2C }, { K3A, K3B, K3C } };
static const u8 BEAMC[4][2] = { { M0, M0L }, { M1, M1L }, { M2, M2L }, { M3, M3L } };
static void draw_sky(int th) {
  const u8 *k = SKYC[th];
  for (int y = 0; y < SH; y++) {
    if (y < 60) hline(0, SW - 1, y, k[0]); else if (y < 100) ditherh(0, SW - 1, y, k[0], k[1], (y - 60) * 16 / 40);
    else if (y < 150) hline(0, SW - 1, y, k[1]); else if (y < 190) ditherh(0, SW - 1, y, k[1], k[2], (y - 150) * 16 / 40); else hline(0, SW - 1, y, k[2]);
  }
  rectf(0, 0, WALL, SH, BEAMC[th][0]); rectf(SW - WALL, 0, WALL, SH, BEAMC[th][0]);
  vline(WALL - 1, 0, SH - 1, BEAMC[th][1]); vline(SW - WALL, 0, SH - 1, BEAMC[th][1]);
}
static int sy_of(float alt, float camAlt) { return CY - (int)floor_(alt - camAlt + 0.5f); }
static void draw_beams(float camAlt, float t, int th) {
  for (int k = maxi(0, nextBeam - NB); k < nextBeam; k++) {
    int s = k % NB; int y1 = sy_of(beamAlt[s] + BEAM_H, camAlt), y0 = sy_of(beamAlt[s], camAlt);
    if (y0 < -40 || y1 > SH + 40) continue;
    int gl = (int)floor_(beamGx[s] - beamGw[s] / 2 + 0.5f), gr = (int)floor_(beamGx[s] + beamGw[s] / 2 + 0.5f);
    rectf(WALL, y1, gl - WALL, y0 - y1, BEAMC[th][0]); rectf(gr, y1, SW - WALL - gr, y0 - y1, BEAMC[th][0]);
    hline(WALL, gl - 1, y1, BEAMC[th][1]); hline(gr, SW - WALL - 1, y1, BEAMC[th][1]);
    for (int sd = -1; sd <= 1; sd += 2) {
      float hx, ha; hammer(k, sd, t, &hx, &ha);
      int px = sd < 0 ? gl : gr, hy = sy_of(ha, camAlt), hxi = (int)floor_(hx + 0.5f);
      line(px, y0, hxi, hy, ROPE); line(px + 1, y0, hxi + 1, hy, ROPE);
      rectf(hxi - 7, hy - 5, 14, 10, HEAD); hline(hxi - 6, hxi + 5, hy - 4, LGREY); recto(hxi - 7, hy - 5, 14, 10, INK);
    }
  }
}
static void draw_cop(int x, int y, float tilt, float t, int spin) {
  float a = clampf(tilt, -0.5f, 0.5f) + (spin ? t * 9 : 0), cs = cos_(a), sn = sin_(a);
  /* mast and rotor, tilted with the drift */
  int mx = x + (int)(sn * 9), my = y - (int)(cs * 9);
  line(x, y - 5, mx, my, INK);
  int half = 4 + (int)(fabs_(sin_(t * 30)) * 8);
  int rx0 = mx - (int)(cs * half), ry0 = my - (int)(sn * half), rx1 = mx + (int)(cs * half), ry1 = my + (int)(sn * half);
  line(rx0, ry0, rx1, ry1, ROTR); line(rx0, ry0 - 1, rx1, ry1 - 1, ROTR);
  circf(x, y, 6, BODYD); circf(x, y - 1, 5, BODY);
  circf(x + (tilt >= 0 ? 2 : -2), y - 1, 2, GLASS); pset(x + (tilt >= 0 ? 1 : -3), y - 2, WHITE);
  hline(x - 5, x + 5, y + 7, INK); pset(x - 3, y + 6, INK); pset(x + 3, y + 6, INK);
}
static void draw_play(void) {
  float camAlt = C.alt;
  draw_sky(theme); draw_beams(camAlt, C.t, theme);
  if (!dead) draw_cop((int)floor_(C.x + 0.5f), CY, C.vx / VMAX * 0.5f, C.t, 0);
  else { int y = CY + (int)(deadVy * deadT); if (y < SH + 20) draw_cop((int)C.x, y, 0, C.t, 1); }
  draw_score_top(INK, WHITE);
  char b[24] = "BEST "; sputi(b, (i32)SV.best, 0); textr(310, 10, b, INK, 1);
  if (!started) { textc(160, 196, "PRESS TO START", INK, 2, 1); }
  if (themeFlash > 0) textc(160, 50, "NICE!", ORA, 2, 1);
  pops_draw();
}
static void draw_title_bg(void) {
  draw_sky(0);
  /* one beam with its hammers swinging, and the copter bobbing in the gap */
  float keepA[1] = { beamAlt[0] }, keepX = beamGx[0], keepW = beamGw[0]; int keepN = nextBeam;
  beamAlt[0] = 0; beamGx[0] = 160; beamGw[0] = 96; nextBeam = 1;
  draw_beams(15, T, 0);
  beamAlt[0] = keepA[0]; beamGx[0] = keepX; beamGw[0] = keepW; nextBeam = keepN;
  draw_cop(160 + (int)(sin_(T * 1.3f) * 18), 222, sin_(T * 1.3f + 1.5f) * 0.4f, T, 0);
}

#ifdef RH_TEST
/* ===== autopilot: looks ahead over flip choices every 6 frames and picks the plan that stays clear longest,
 * nearest the middle of the next gap. Noise adds a random reaction delay to each press. ===== */
static float botNoise = 0; static int botWantFlip = 0, botTimer = 0;
void rht_noise(float s) { botNoise = s; }
u32 rht_unfair(void) { return 0; }
int rht_dead(void) { return dead; }
float rht_progress(void) { return started ? C.alt : T; }
const char *rht_check(void) {
  if (C.x != C.x || C.vx != C.vx) return "NaN";
  if (started && !dead && (C.x < WALL + CR - 0.01f || C.x > SW - WALL - CR + 0.01f)) return "inside the wall";
  return 0;
}
static float plan_eval(Cop c, int depth) {
  /* returns survival frames (up to 8 steps x 6 frames) plus closeness to the next gap */
  float best = -1;
  for (int flip = 0; flip < 2; flip++) {
    Cop n = c; if (flip) n.d = -n.d; int f = 0, hit = 0;
    for (; f < 6; f++) if (cop_frame(&n, 1.f / 60)) { hit = 1; break; }
    float v;
    if (hit) v = (float)f;
    else if (depth <= 1) {
      int k = passedBeam; while (k < nextBeam && beamAlt[k % NB] + BEAM_H < n.alt - CR) k++;
      float dx = k < nextBeam ? fabs_(n.x - beamGx[k % NB]) : 0;
      v = 6 + 1000 - dx * 0.5f - fabs_(n.vx) * 0.02f;
    } else { float r = plan_eval(n, depth - 1); v = r < 0 ? (float)f : 6 + r; }
    if (v > best) best = v;
  }
  return best;
}
u32 rht_bot(void) {
  if (scene != SC_PLAY || dead) return 0;
  if (!started) return (int)(T * 60) & 1 ? RH_PLAY : 0;
  static int lastPress = 0; if (lastPress) { lastPress = 0; return 0; }
  if (botWantFlip) { if (botTimer-- <= 0) { botWantFlip = 0; lastPress = 1; return RH_PLAY; } return 0; }
  if (((int)(C.t * 60)) % 3) return 0;
  Cop a = C, b = C; b.d = -b.d;
  float stay = 0, flip = 0; int fa = 0, fl = 0;
  for (; fa < 6 && !cop_frame(&a, 1.f / 60); fa++) ; for (; fl < 6 && !cop_frame(&b, 1.f / 60); fl++) ;
  stay = fa < 6 ? fa : 6 + plan_eval(a, 6); flip = fl < 6 ? fl : 6 + plan_eval(b, 6);
  if (flip > stay + 0.5f) { botWantFlip = 1; botTimer = (int)(grnd() * botNoise * 60); if (botTimer <= 0) { botWantFlip = 0; lastPress = 1; return RH_PLAY; } }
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
  if (pr & (RH_PLAY | RH_CENTER)) { snd(SND_MENU); return *s; }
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
  if (pr & RH_LEFT) r = 0;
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
  if (pr & RH_LEFT) r = 1;
  if (r == 0) start_run(); else if (r == 1) { scene = SC_TITLE; sel = 0; }
}

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = GAME_MAGIC; SV.ver = GAME_VER; SV.rng = 0x2468ace1u; }
void rh_init(uint32_t seed) { rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; }
void rh_wheel(int ticks) { wheelAcc += ticks; }
void rh_tick(uint32_t btn, float dt) {
  if (dt > 0.05f) dt = 0.05f; if (dt < 0) dt = 0; T += dt; overT += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; }
  int sc0 = scene;
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_PLAY: {
      if (pr & RH_LEFT) { scene = SC_PAUSE; sel = 0; scene_pause(0); break; }
      u32 act = btn & (RH_PLAY | RH_CENTER), apr = pr & (RH_PLAY | RH_CENTER);
      if (needRelease) { if (act) act = apr = 0; else needRelease = 0; }   /* the press that started the run does not also play */
      pops_update(dt);
      play_update(apr, act, dt);
      if (scene == SC_PLAY) draw_play(); else if (scene == SC_OVER) scene_over(0);
      break; }
    case SC_PAUSE: scene_pause(pr); break;
    case SC_OVER: scene_over(pr); break;
  }
  if (scene != sc0 && scene == SC_TITLE) { u32 keep = prevBtn; rh_tick(0, 0); prevBtn = keep; }
}
int rh_music(void) { return scene == SC_TITLE ? 1 : scene == SC_OVER ? 0 : 2; }
const uint8_t *rh_framebuffer(void) { return fb; }
void rh_force_full(void) { tilesValid = 0; }
void rh_set_lowfx(int on) { SV.lowfx = (u8)on; }
int rh_dirty_rects(RhRect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int rh_next_sound(void) { return pop_sound(); }
const uint32_t *rh_palette(void) { return PAL; }
const uint16_t *rh_palette565(void) { return PAL565; }
uint8_t *rh_save_data(void) { return (uint8_t *)&SV; }
uint32_t rh_save_size(void) { return sizeof SV; }
int rh_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int rh_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != GAME_MAGIC || s->ver != GAME_VER) return 0;
  memcpy(&SV, data, sizeof SV); muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  if (SV.best > 9999999u) SV.best = 0; if (SV.best2 > 9999999u) SV.best2 = 0;   /* a damaged save must not overflow the text buffers */
  scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef RH_TEST
int rht_scene(void) { return scene; }
u32 rht_score(void) { return score; }
void rht_start(void) { start_run(); needRelease = 0; }
void rht_scene_set(int s) { scene = s; sel = 0; T = 0; }
void rht_seed(u32 s) { SV.rng = s * 2654435761u | 1; rs = SV.rng; }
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
