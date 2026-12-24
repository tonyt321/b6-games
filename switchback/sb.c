/* Switchback engine. See sb.h. Plain C99, single file, no libc, no heap.
 * The walkway is one block wide and climbs the screen in a zigzag. The marble rolls on its own;
 * a press turns it to the other diagonal. Roll off the edge and the run ends. Blocks fall away behind. */
#include "sb.h"
#ifdef SB_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(SB_FREESTANDING)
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
  0x9fd8d0, 0xf4c7a1, 0xc6b8f0, 0xb8e3a0,          /* backgrounds per stage */
  0xf6f3ea, 0xd2c7b0, 0x9a8c74,                    /* stage 0 block: top, left, right */
  0xfde8f0, 0xe79fbf, 0xb0638a,
  0xeaf6ff, 0x93c3e8, 0x4f86b5,
  0xfff7d6, 0xe9c46a, 0xb48a2c,
  0xff5a5f, 0xffb3b5, 0x2b2d42,                    /* marble, shine, shadow */
  0x41c7b9, 0x2a8c82, 0xffd166, 0xef8a17, 0x6c5ce7, 0x00b894, 0xe17055, 0x0984e3, 0xfdcb6e };
enum { INK, WHITE, DGREY, LGREY, BG0, BG1, BG2, BG3, T0A, T0B, T0C, T1A, T1B, T1C, T2A, T2B, T2C, T3A, T3B, T3C,
  BALL, SHINE, SHADOW, GEM, GEMD, GOLD, ORA, PURP, MINT, CORAL, BLUE, SUN };
static u16 PAL565[32];
#define C_PANEL WHITE
#define C_EDGE DGREY
#define C_TXT INK
#define C_HI CORAL
#define C_HITXT WHITE
#define C_TITLE INK
#define C_TITLE_SH WHITE
#define GAME_NAME "SWITCHBACK"
#define GAME_TIP "PRESS TO TURN. STAY ON THE PATH"
#define GAME_MAGIC 0x53574241u  /* "SWBA" */
#define GAME_VER 1

/* ================= world ================= */
#define HW 16          /* half width of a block's top on screen */
#define HH 8           /* half height of a block's top */
#define DEP 12         /* side face height */
#define BALLY 156      /* screen y the camera keeps the marble at */
#define NP 128         /* path levels kept in the ring */
#define SPAN 5         /* the path stays within this many blocks of the middle */
/* The path has one block per level s = i + j; i counts steps up-right, j steps up-left. */
static i16 (*pathI__p)[NP];
#define pathI (*pathI__p)
 static u8 pathGem[NP];
static int genS, genI, genDir, genRun;
static float bu, bv;      /* marble position in block units */
static int dir, rolling, falling, stage; static float fallT, sp, stageFlash, camY;
static u32 gems;
static int lastLevel, titleReady;
static float spd(void) { float t = (float)score; if (t > 300) t = 300; return 2.4f + t * 0.0087f; }
static int on_path(int i, int j) { int s = i + j; if (s < 0 || s >= genS || s < genS - NP) return 0; return pathI[s & (NP - 1)] == i; }
static void gen_until(int s) {
  while (genS < s) {
    if (genRun <= 0) {
      int off = genI - (genS - genI);    /* i - j: left/right position */
      genDir ^= 1;
      if (off >= SPAN) genDir = 1; else if (off <= -SPAN) genDir = 0;
      int d = genS < 40 ? 0 : genS < 160 ? 1 : 2;
      genRun = d == 0 ? 2 + grndi(4) : d == 1 ? 1 + grndi(5) : 1 + grndi(4);
    }
    if (genS > 0) { if (genDir == 0) genI++; }
    int off = genI - (genS - genI);
    if ((off > SPAN && genDir == 0) || (off < -SPAN && genDir == 1)) { /* cannot happen thanks to the check above */ }
    pathI[genS & (NP - 1)] = (i16)genI;
    pathGem[genS & (NP - 1)] = (u8)(genS > 8 && grndi(9) == 0);
    genS++; genRun--;
  }
}
static void new_game(void) {
  genS = 0; genI = 0; genDir = 1; genRun = 6; gen_until(1);
  genDir = 0; genRun = 5; gen_until(60);
  bu = 0.5f; bv = 0.5f; dir = 0; rolling = 0; falling = 0; fallT = 0; stage = 0; stageFlash = 0; gems = 0; lastLevel = 0;
  camY = 0; titleReady = 0;
}
static void play_update(u32 pr, u32 held, float dt) {
  (void)held;
  if (stageFlash > 0) stageFlash -= dt;
  if (falling) { fallT += dt; float s2 = sp * (fallT < 0.3f ? 1 - fallT / 0.3f : 0); if (dir == 0) bu += s2 * dt; else bv += s2 * dt; if (fallT > 1.0f) game_over(); return; }
  if (!rolling) { if (pr) { rolling = 1; snd(SND_ACT); } return; }
  if (pr) { dir ^= 1; snd(SND_TICK); }
  sp = spd();
  if (dir == 0) bu += sp * dt; else bv += sp * dt;
  int ci = (int)floor_(bu), cj = (int)floor_(bv);
  if (!on_path(ci, cj)) { falling = 1; fallT = 0; snd(SND_CRASH); return; }
  int lv = ci + cj;
  if (lv > lastLevel) {
    score += (u32)(lv - lastLevel); lastLevel = lv;
    if (pathGem[lv & (NP - 1)]) { pathGem[lv & (NP - 1)] = 0; score += 3; gems++; SV.total++; snd(SND_GEM); pop_text(160 + (bu - bv) * HW, BALLY - 30, "+3", GOLD); }
    int st = (int)(score / 150) % 4; if (st != stage) { stage = st; stageFlash = 0.8f; snd(SND_STAGE); }
  }
  gen_until(lv + 40);
}

/* ================= drawing ================= */
static const u8 TOPC[4][3] = { { T0A, T0B, T0C }, { T1A, T1B, T1C }, { T2A, T2B, T2C }, { T3A, T3B, T3C } };
static const u8 BGC[4] = { BG0, BG1, BG2, BG3 };
static void block(int cx, int cy, int st, int hasGem, float t) {
  const u8 *k = TOPC[st];
  trif(cx - HW, cy, cx, cy + HH, cx, cy + HH + DEP, k[1]); trif(cx - HW, cy, cx - HW, cy + DEP, cx, cy + HH + DEP, k[1]);
  trif(cx + HW, cy, cx, cy + HH, cx, cy + HH + DEP, k[2]); trif(cx + HW, cy, cx + HW, cy + DEP, cx, cy + HH + DEP, k[2]);
  trif(cx - HW, cy, cx + HW, cy, cx, cy - HH, k[0]); trif(cx - HW, cy, cx + HW, cy, cx, cy + HH, k[0]);
  if (hasGem) { int gy = cy - 12 - ((int)(t * 4) & 1); trif(cx - 4, gy, cx + 4, gy, cx, gy - 6, GEM); trif(cx - 4, gy, cx + 4, gy, cx, gy + 6, GEMD); }
}
static void marble(int x, int y) { circf(x, y, 5, BALL); circf(x - 2, y - 2, 1, SHINE); pset(x - 1, y - 3, WHITE); }
static void draw_world(float u, float v, int st, float t, int showBall) {
  rectf(0, 0, SW, SH, BGC[st]);
  float prog = u + v;
  int cy0 = (int)floor_(camY);
  int s0 = (int)prog - 16, s1 = (int)prog + 24;
  if (s0 < 0) s0 = 0; if (s1 > genS - 1) s1 = genS - 1;
  int ballS = (int)floor_(prog);
  for (int s = s1; s >= s0; s--) {
    int i = pathI[s & (NP - 1)], j = s - i;
    float drop = prog - s - 3.5f; drop = drop > 0 ? drop * drop * 60.f : 0;
    if (drop > 300) continue;
    int cx = 160 + (i - j) * HW, cy = (int)(-(i + j + 1) * HH) + cy0 + (int)drop;
    block(cx, cy, st, pathGem[s & (NP - 1)], t);
    if (showBall == 2 && s == ballS) { /* a falling marble goes behind the blocks in front of it */
      int bx = 160 + (int)floor_((u - v) * HW + 0.5f), by = (int)floor_(-(u + v) * HH + 0.5f) + cy0 - 5 + (int)(fallT * fallT * 500);
      marble(bx, by);
    }
  }
  if (showBall == 1) { int bx = 160 + (int)floor_((u - v) * HW + 0.5f), by = (int)floor_(-(u + v) * HH + 0.5f) + cy0 - 5; marble(bx, by); }
}
static void draw_play(void) {
  if (!falling) camY = BALLY + (bu + bv) * HH;
  draw_world(bu, bv, stage, T, falling ? 2 : 1);
  draw_score_top(INK, WHITE);
  char b[24] = "BEST "; sputi(b, (i32)SV.best, 0); textr(312, 10, b, INK, 1);
  if (!rolling && !falling) textc(160, 196, "PRESS TO START", INK, 2, 1);
  if (stageFlash > 0) textc(160, 50, "FASTER!", ORA, 2, 1);
  pops_draw();
}
static void draw_title_bg(void) {
  if (!titleReady) { u32 keep = SV.rng; SV.rng = 4242; new_game(); SV.rng = keep; titleReady = 1; }
  /* the marble rolls up the first run and back, over and over */
  float ph = T * 0.5f - 2.f * floor_(T * 0.25f), u = 0.5f + (ph < 1 ? ph : 2 - ph) * 3.5f, v = 0.5f;
  camY = 200 + 2 * HH;
  draw_world(u, v, 0, T, 1);
}

#ifdef SB_TEST
static float botNoise = 0, botOff = 0; static int botCorner = -1;
void sbt_noise(float s) { botNoise = s; }
u32 sbt_unfair(void) { return 0; }
int sbt_dead(void) { return falling; }
float sbt_progress(void) { return bu + bv + (rolling ? 0 : T); }
const char *sbt_check(void) {
  if (bu != bu || bv != bv) return "NaN";
  if (rolling && !falling && !on_path((int)floor_(bu), (int)floor_(bv))) return "rolling off the path without falling";
  return 0;
}
/* turns at the middle of each corner block, give or take noise seconds */
u32 sbt_bot(void) {
  if (scene != SC_PLAY || falling) return 0;
  if (!rolling) return (int)(T * 60) & 1 ? SB_PLAY : 0;
  static int lastPress = 0; if (lastPress) { lastPress = 0; return 0; }
  int s = (int)floor_(bu) + (int)floor_(bv), k = s;
  /* the next corner: the first block whose next block goes the other way */
  for (; k < s + 30; k++) { int i = pathI[k & (NP - 1)], d = pathI[(k + 1) & (NP - 1)] == i + 1 ? 0 : 1; if (d != dir) break; }
  if (botCorner != k) { botCorner = k; botOff = (grnd() * 2 - 1) * botNoise * spd(); }
  int ci = pathI[k & (NP - 1)], cj = k - ci;
  float target = (dir == 0 ? ci : cj) + 0.5f + botOff, a = dir == 0 ? bu : bv;
  if (a >= target) { lastPress = 1; botCorner = -1; return SB_PLAY; }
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
  if (pr & (SB_PLAY | SB_CENTER)) { snd(SND_MENU); return *s; }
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
  if (pr & SB_LEFT) r = 0;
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
  if (pr & SB_LEFT) r = 1;
  if (r == 0) start_run(); else if (r == 1) { scene = SC_TITLE; sel = 0; }
}

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = GAME_MAGIC; SV.ver = GAME_VER; SV.rng = 0x2468ace1u; }
void sb_init(uint32_t seed) { rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; }
void sb_wheel(int ticks) { wheelAcc += ticks; }
void sb_tick(uint32_t btn, float dt) {
  if (dt > 0.05f) dt = 0.05f; if (dt < 0) dt = 0; T += dt; overT += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; }
  int sc0 = scene;
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_PLAY: {
      if (pr & SB_LEFT) { scene = SC_PAUSE; sel = 0; scene_pause(0); break; }
      u32 act = btn & (SB_PLAY | SB_CENTER), apr = pr & (SB_PLAY | SB_CENTER);
      if (needRelease) { if (act) act = apr = 0; else needRelease = 0; }   /* the press that started the run does not also play */
      pops_update(dt);
      play_update(apr, act, dt);
      if (scene == SC_PLAY) draw_play(); else if (scene == SC_OVER) scene_over(0);
      break; }
    case SC_PAUSE: scene_pause(pr); break;
    case SC_OVER: scene_over(pr); break;
  }
  if (scene != sc0 && scene == SC_TITLE) { u32 keep = prevBtn; sb_tick(0, 0); prevBtn = keep; }
}
int sb_music(void) { return scene == SC_TITLE ? 1 : scene == SC_OVER ? 0 : 2; }
const uint8_t *sb_framebuffer(void) { return fb; }
void sb_force_full(void) { tilesValid = 0; }
void sb_set_lowfx(int on) { SV.lowfx = (u8)on; }
int sb_dirty_rects(SbRect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int sb_next_sound(void) { return pop_sound(); }
const uint32_t *sb_palette(void) { return PAL; }
const uint16_t *sb_palette565(void) { return PAL565; }
uint8_t *sb_save_data(void) { return (uint8_t *)&SV; }
uint32_t sb_save_size(void) { return sizeof SV; }
int sb_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int sb_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != GAME_MAGIC || s->ver != GAME_VER) return 0;
  memcpy(&SV, data, sizeof SV); muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  if (SV.best > 9999999u) SV.best = 0; if (SV.best2 > 9999999u) SV.best2 = 0;   /* a damaged save must not overflow the text buffers */
  scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef SB_TEST
int sbt_scene(void) { return scene; }
u32 sbt_score(void) { return score; }
void sbt_start(void) { start_run(); needRelease = 0; }
void sbt_scene_set(int s) { scene = s; sel = 0; T = 0; }
void sbt_seed(u32 s) { SV.rng = s * 2654435761u | 1; rs = SV.rng; }
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  pathI__p = (void *)(memory + at); at += (sizeof *pathI__p + 15) & ~15u;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  dmap__p = (void *)(memory + at); at += (sizeof *dmap__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  return at;
}
