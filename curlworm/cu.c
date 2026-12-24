#include "cu.h"
#ifdef CU_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(CU_FREESTANDING)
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
static float atan2_(float y, float x) {
  if (x == 0 && y == 0) return 0;
  float ax = fabs_(x), ay = fabs_(y), a = (ax > ay ? ay / ax : ax / ay), s = a * a;
  float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
  if (ay > ax) r = PI * 0.5f - r; if (x < 0) r = PI - r; if (y < 0) r = -r; return r;
}

/* ================= shared game frame: scenes, save, pop-up text ================= */
enum { SND_NONE, SND_MENU, SND_POINT, SND_BONUS, SND_HIT, SND_OVER, SND_BEST, SND_START, SND_WARN, SND_GROW, NSND };
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER };
#define MAGIC 0x57484c31u  /* "WHL1" */
typedef struct {
  u32 magic; u16 ver; u8 mute, lowfx;
  u32 best, best2;          /* best score, and a second best the game names (time, length, height) */
  u32 games, total;         /* games played, lifetime points */
  u32 rng, playT;
} Save;
static Save SV;
static int dirty = 0;
static void mark_save(void) { dirty = 1; }
static int scene = SC_TITLE, sel = 0, nav = 0, menuAcc = 0;
static float T = 0, playTime = 0, endDelay = -1;
static u32 score, stat2; static int newBest;
static const char *endWhy = "";
static u32 grng(void) { u32 x = SV.rng ? SV.rng : 1; x ^= x << 13; x ^= x >> 17; x ^= x << 5; SV.rng = x; return x; }
static float grnd(void) { return (grng() >> 8) * (1.f / 16777216.f); }
static float grange(float a, float b) { return a + (b - a) * grnd(); }
/* the game calls this when the run is over; the game keeps animating for a moment, then the score shows */
static void end_game(const char *why) { if (endDelay < 0) { endWhy = why; endDelay = 1.1f; snd(SND_OVER); } }
typedef struct { float x, y, t; char s[16]; u8 c; } Pop;
static Pop pops[4];
static void pop_text(float x, float y, const char *s, int c) {
  int k = 0; for (int i = 1; i < 4; i++) if (pops[i].t < pops[k].t) k = i;
  Pop *p = &pops[k]; p->x = x; p->y = y; p->t = 0.8f; p->c = (u8)c; int i = 0; for (; s[i] && i < 15; i++) p->s[i] = s[i]; p->s[i] = 0;
}
static void pops_update(float dt) { for (int i = 0; i < 4; i++) if (pops[i].t > 0) { pops[i].t -= dt; pops[i].y -= dt * 24; } }
static void pops_draw(void) { for (int i = 0; i < 4; i++) if (pops[i].t > 0) textc((int)pops[i].x, (int)pops[i].y, pops[i].s, pops[i].c, 1, 1); }
/* score at the top in big digits; best in the corner */
static void hud_score(int c, int shade) {
  char b[16] = ""; sputi(b, (i32)score, 1);
  textc(162, 6, b, shade, 3, 0); textc(160, 4, b, c, 3, 0);
}

/* ================= Curlworm: a smooth worm in a garden =================
 * The worm never stops. The wheel turns its head: a full turn of the wheel turns it all the way round.
 * Eat berries to grow; don't bump the hedge or your own body. */
#define G_NAME "CURLWORM"
#define G_HINT "SPIN TO TURN, EAT THE BERRIES"
#define G_BEST2 "LONGEST"
#define VER 1
static const u32 PAL[32] = {
  0x14200f, 0xffffff, 0x3b4a30, 0xf2a43a, 0xfff4dc, 0xd8343c, 0x7cc35a, 0x6db54f,
  0x2f6b2a, 0x1f4a1d, 0xf29fb5, 0xe06c8e, 0xb04466, 0xfff0f4, 0x141414, 0xf5d742,
  0xfff7b0, 0xc8781e, 0x3fa34a, 0x8b5a2b, 0x5b3a1e, 0xa8e07a, 0x264d22, 0x91d16b,
  0x3c404a, 0x7c808c, 0xc3c7cf, 0xffb84a, 0xe8e2d4, 0x5b8f3c, 0x9a2a3a, 0x2d6630 };
enum { INK, PAPER, SHADE, ORANGE, CREAM, RED, GRASS, GRASS2, HEDGE, HEDGE2, WORM, WORM2, WORMD, WORML, EYE, GOLD,
  GOLD2, AMBER, LEAF, STEM, DSTEM, PALEG, DHEDGE, LGRASS, DGREY, GREY, LGREY, PEACH, PAPER2, MOSS, DRED, DLEAF };
#define UI_SHADE SHADE
#define UI_PAPER PAPER
#define UI_HI ORANGE
#define UI_HITXT PAPER
#define UI_TITLE PAPER
#define UI_BAD RED
#define UI_INK INK
static u16 PAL565[32];

#define AX0 8           /* the garden inside the hedge */
#define AY0 30
#define AX1 311
#define AY1 231
#define SEG 3.f         /* a body point every 3 pixels of travel */
#define NP 1024
#define BR 5            /* body radius */
#define HR 6            /* head radius */
#define TURN 5.2f       /* fastest the head turns, radians a second */
#define TICKA (TAU / 48)
static float (*px__p)[NP];
#define px (*px__p)
static float (*py__p)[NP];
#define py (*py__p)

 static int pn, ph;    /* body points, newest at ph-1 */
static float hx, hy, ang, tgt, travel, lenPx, nextPt, grow;
static float fx, fy, gx, gy, gT; static int apples, golds, gold_on, untilGold, pidx;
static float run_speed(void) { return clampf(56.f + lenPx * 0.04f, 56.f, 90.f); }
static int pt(int k) { return (ph - 1 - k + NP * 4) % NP; }     /* k-th newest body point */
static int body_hits(float x, float y, float r, int skip) {
  for (int k = skip; k < pn; k++) { int i = pt(k); float dx = px[i] - x, dy = py[i] - y; if (dx * dx + dy * dy < r * r) return 1; }
  return 0;
}
static int place_ok(float x, float y) {
  if (x < AX0 + 24 || x > AX1 - 24 || y < AY0 + 24 || y > AY1 - 24) return 0;
  if (body_hits(x, y, 16, 0)) return 0;
  float dx = x - hx, dy = y - hy; if (dx * dx + dy * dy < 40 * 40) return 0;
  dx = x - fx; dy = y - fy; if (dx * dx + dy * dy < 24 * 24) return 0;   /* not on top of the other berry */
  return 1;
}
static void place(float *x, float *y) {
  for (int t = 0; t < 200; t++) { float a = grange(AX0 + 24, AX1 - 24), b = grange(AY0 + 24, AY1 - 24); if (place_ok(a, b)) { *x = a; *y = b; return; } }
  /* the garden is nearly full: put it far from the head */
  *x = hx < 160 ? AX1 - 20 : AX0 + 20; *y = hy < 130 ? AY1 - 20 : AY0 + 20;
}
static void game_new(void) {
  hx = 80; hy = 130; ang = 0; tgt = 0; travel = 0; nextPt = 0; pn = 0; ph = 0; lenPx = 60; grow = 0; pidx = 0;
  /* lay the starting body out behind the head */
  for (float d = 60; d > 0; d -= SEG) { px[ph] = hx - d; py[ph] = hy; ph = (ph + 1) % NP; pn++; pidx++; }
  apples = 0; golds = 0; gold_on = 0; untilGold = 5; gT = 0;
  place(&fx, &fy);
}
static void game_update(u32 pr, int wh, float dt) {
  (void)pr;
  if (endDelay >= 0) return;
  tgt += wh * TICKA;
  float d = tgt - ang; if (d > PI) { tgt = ang + PI; d = PI; } if (d < -PI) { tgt = ang - PI; d = -PI; }
  float mt = TURN * dt; ang += d > mt ? mt : d < -mt ? -mt : d;
  float v = run_speed(), step = v * dt;
  /* move in small steps so body points are laid every SEG pixels and nothing is jumped over */
  int n = 1 + (int)(step / 2.f); float s = step / n;
  for (int k = 0; k < n; k++) {
    hx += cos_(ang) * s; hy += sin_(ang) * s; travel += s;
    while (travel >= nextPt) {
      px[ph] = hx; py[ph] = hy; ph = (ph + 1) % NP; pn++; pidx++; nextPt += SEG;
      if (grow > 0) grow -= SEG;
      while (pn > (int)(lenPx / SEG) || pn > NP - 2) pn--;
    }
    if (hx - HR + 1 < AX0 || hx + HR - 1 > AX1 || hy - HR + 1 < AY0 || hy + HR - 1 > AY1) { snd(SND_HIT); end_game("BUMPED THE HEDGE"); return; }
    if (body_hits(hx, hy, BR + HR - 3, 8)) { snd(SND_HIT); end_game("BIT ITS OWN TAIL"); return; }
  }
  float dx = hx - fx, dy = hy - fy;
  if (dx * dx + dy * dy < 13 * 13) {
    apples++; score += 1; lenPx += 10; snd(SND_POINT); place(&fx, &fy);
    if (--untilGold <= 0 && !gold_on) { gold_on = 1; gT = 7; untilGold = 6 + rndi(3); place(&gx, &gy); }
  }
  if (gold_on) {
    gT -= dt; dx = hx - gx; dy = hy - gy;
    if (dx * dx + dy * dy < 14 * 14) { gold_on = 0; golds++; score += 5; lenPx += 18; snd(SND_BONUS); pop_text(gx, gy - 16, "+5", GOLD2); }
    else if (gT <= 0) gold_on = 0;
  }
  u32 L = (u32)(lenPx / 10); if (L > stat2) stat2 = L;
}

/* ================= drawing ================= */
static void draw_garden(void) {
  rectf(0, 0, SW, SH, HEDGE);
  for (int ty = AY0; ty <= AY1; ty += 16) for (int tx = AX0; tx <= AX1; tx += 16) {
    int c = (((tx - AX0) / 16 + (ty - AY0) / 16) & 1) ? GRASS : GRASS2;
    rectf(tx, ty, mini(16, AX1 - tx + 1), mini(16, AY1 - ty + 1), c);
  }
  /* the hedge: a dark rim with round bushes */
  recto(AX0 - 1, AY0 - 1, AX1 - AX0 + 3, AY1 - AY0 + 3, DHEDGE);
  for (int x = 4; x < SW; x += 12) { circf(x, AY0 - 5, 4, HEDGE2); circf(x + 6, AY1 + 5, 4, HEDGE2); }
  for (int y = AY0 + 6; y < AY1; y += 12) { circf(AX0 - 5, y, 3, HEDGE2); circf(AX1 + 5, y + 6, 3, HEDGE2); }
}
static void berry(int x, int y, int gold) {
  if (gold) { circf(x, y, 6, AMBER); circf(x, y, 5, GOLD); circf(x - 2, y - 2, 2, GOLD2); for (int k = 0; k < 4; k++) pset(x + (k & 1 ? 8 : -8) * (k < 2), y + (k & 1 ? 8 : -8) * (k >= 2), GOLD2); }
  else { circf(x, y + 1, 5, DRED); circf(x, y, 5, RED); circf(x - 2, y - 2, 1, PAPER); }
  line(x, y - 5, x + 2, y - 9, STEM); ellf(x + 4, y - 8, 3, 1, LEAF);
}
static void draw_worm(void) {
  int dead = endDelay >= 0;
  /* body: one round blob per point; the colour is tied to the point, so stripes stay put as it moves */
  for (int k = pn - 1; k >= 0; k--) {
    int i = pt(k), id = pidx - 1 - k, r = BR;
    if (k > pn - 7) r = BR - (k - (pn - 7) + 1) / 2;     /* the tail tapers */
    if (r < 2) r = 2;
    circf(iround(px[i]), iround(py[i]) + 1, r, WORMD);
  }
  for (int k = pn - 1; k >= 0; k--) {
    int i = pt(k), id = pidx - 1 - k, r = BR - 1;
    if (k > pn - 7) r = BR - 1 - (k - (pn - 7) + 1) / 2;
    if (r < 1) r = 1;
    circf(iround(px[i]), iround(py[i]), r, dead ? GREY : ((id / 3) % 3 == 0 ? WORM2 : WORM));
  }
  int x = iround(hx), y = iround(hy);
  circf(x, y + 1, HR, WORMD); circf(x, y, HR, dead ? GREY : WORM); circf(x - 1, y - 2, 2, WORML);
  float c = cos_(ang), s = sin_(ang);
  for (int e = -1; e <= 1; e += 2) {
    int ex = iround(hx + c * 2.5f - s * 3.f * e), ey = iround(hy + s * 2.5f + c * 3.f * e);
    circf(ex, ey, 2, PAPER); if (dead) { pset(ex - 1, ey - 1, EYE); pset(ex + 1, ey + 1, EYE); pset(ex + 1, ey - 1, EYE); pset(ex - 1, ey + 1, EYE); }
    else pset(iround(ex + c), iround(ey + s), EYE);
  }
}
static void game_draw(void) {
  draw_garden();
  berry(iround(fx), iround(fy), 0);
  if (gold_on && (gT > 2 || ((int)(gT * 8) & 1))) berry(iround(gx), iround(gy), 1);
  draw_worm();
  char b[24] = "BEST "; sputi(b, (i32)SV.best, 1); textr(SW - 6, 6, b, PALEG, 1);
  b[0] = 0; scat(b, "LENGTH "); sputi(b, (i32)(lenPx / 10), 0); text(6, 6, b, PALEG, 1);
  hud_score(PAPER, DHEDGE);
  pops_draw();
}
static void title_draw(void) { draw_garden(); berry(240, 200, 0); draw_worm(); }

#ifdef CU_TEST
static float botPlan = 0, botTgt = 0, botErr = 0;
/* how far the worm gets turning toward heading a (at its real turn rate) before it would bump something */
static float bot_room(float a, float look) {
  float x = hx, y = hy, h = ang, v = run_speed(), mt = TURN * 3.f / v;
  for (float d = 3; d <= look; d += 3) {
    float dd = a - h; h += dd > mt ? mt : dd < -mt ? -mt : dd;
    x += cos_(h) * 3; y += sin_(h) * 3;
    if (x < AX0 + 7 || x > AX1 - 7 || y < AY0 + 7 || y > AY1 - 7) return d;
    if (d > 9 && body_hits(x, y, BR + HR - 1, 8 + (int)(d / SEG))) return d;
  }
  return look;
}
/* a player model: replans every 0.12-0.25 s, steers toward the nearest berry when the way is clear,
 * otherwise toward the heading with the most room; aims off by up to noise x 25 degrees */
int cut_bot(float noise) {
  if (endDelay >= 0) return 0;
  botPlan -= 1.f / 60;
  if (botPlan <= 0) {
    botPlan = 0.12f + rnd() * 0.13f; botErr = (rnd() * 2 - 1) * noise * 25 * D2R;
    float tx = fx, ty = fy; if (gold_on) { float a = (gx - hx) * (gx - hx) + (gy - hy) * (gy - hy), b = (fx - hx) * (fx - hx) + (fy - hy) * (fy - hy); if (a < b * 1.5f) { tx = gx; ty = gy; } }
    float want = atan2_(ty - hy, tx - hx), best = -1e9f, bestA = ang, dist = sqrt_((tx - hx) * (tx - hx) + (ty - hy) * (ty - hy)), need = minf(90.f, dist + 8.f);
    for (int k = -12; k <= 12; k++) {
      float a = ang + k * 15 * D2R, room = bot_room(a, 90), dd = wrap(want - a);
      float sc = minf(room, need) * 3 - fabs_(dd) * 30 - fabs_((float)k) * 1; if (room >= need) sc += 80;
      if (sc > best) { best = sc; bestA = a; }
    }
    botTgt = bestA + botErr;
  }
  int t = iround((botTgt - tgt) / TICKA); t = t > 2 ? 2 : t < -2 ? -2 : t;
  if (rnd() < noise * 0.03f) t += rnd() < 0.5f ? -1 : 1;
  return t;
}
int cut_check(void) {
  int bad = 0;
  if (scene == SC_PLAY && endDelay < 0) {
    if (hx != hx || hy != hy) bad++;
    /* body points must be about SEG apart (no gaps the head could slip through) */
    for (int k = 1; k < pn; k++) { int a = pt(k - 1), b = pt(k); float dx = px[a] - px[b], dy = py[a] - py[b]; if (dx * dx + dy * dy > 4.5f * 4.5f) { bad++; break; } }
    if (fx < AX0 || fx > AX1 || fy < AY0 || fy > AY1) bad++;
  }
  return bad;
}
void cut_level(float t) { lenPx += t * 4; }
void cut_stats(char *out) { sputi(scat(out, "berries "), apples, 0); sputi(scat(out, " gold "), golds, 0); sputi(scat(out, " length "), (i32)(lenPx / 10), 0); }
#endif

/* ================= menus ================= */
static void panel(int x, int y, int w, int h) { rectf(x + 3, y + 3, w, h, UI_SHADE); rectf(x, y, w, h, UI_PAPER); recto(x, y, w, h, UI_SHADE); }
/* a list in big letters: spin to move, play or centre to pick */
static int menu_list(int x, int y, const char **items, int n, int *s, u32 pr) {
  if (nav) { *s = (*s + n + (nav > 0 ? 1 : -1)) % n; snd(SND_MENU); }
  int mw = 0; for (int j = 0; j < n; j++) mw = maxi(mw, tw(items[j], 2));
  for (int i = 0; i < n; i++) {
    int on = i == *s, yy = y + i * 26;
    if (on) { rectf(x - 5, yy - 3, mw + 11, 26, UI_HI); trif(x - 15, yy + 2, x - 15, yy + 16, x - 8, yy + 9, UI_HI); }
    text(x, yy, items[i], on ? UI_HITXT : UI_SHADE, 2);
  }
  if (pr & (CU_PLAY | CU_CENTER)) { snd(SND_MENU); return *s; }
  return -1;
}
static void start_game(void) {
  score = 0; stat2 = 0; newBest = 0; endDelay = -1; playTime = 0; endWhy = "";
  for (int i = 0; i < 4; i++) pops[i].t = 0;
  game_new(); SV.games++; mark_save(); scene = SC_PLAY; snd(SND_START);
}
static void scene_title(u32 pr) {
  title_draw();
  textc(162, 26, G_NAME, UI_SHADE, 3, 0); textc(160, 24, G_NAME, UI_TITLE, 3, 0);
  textc(160, 62, G_HINT, UI_TITLE, 1, 1);
  panel(70, 84, 180, 66);
  const char *it[2] = { "PLAY", SV.mute ? "SOUND OFF" : "SOUND ON" };
  int r = menu_list(102, 94, it, 2, &sel, pr);
  char b[40] = "BEST "; sputi(b, (i32)SV.best, 1);
  static const char *b2name = G_BEST2;
  if (SV.best2 && *b2name) { scat(b, "   "); scat(b, G_BEST2); scat(b, " "); sputi(b, (i32)SV.best2, 1); }
  textc(160, 162, b, UI_TITLE, 1, 1);
  if (r == 0) start_game();
  else if (r == 1) { SV.mute ^= 1; muted = SV.mute; mark_save(); }
}
static void scene_pause(u32 pr) {
  game_draw();
  panel(82, 58, 156, 108);
  textc(160, 66, "PAUSED", UI_SHADE, 2, 0);
  const char *it[3] = { "RESUME", "RESTART", "QUIT" };
  int r = menu_list(112, 90, it, 3, &sel, pr);
  if (pr & CU_LEFT) r = 0;
  if (r == 0) scene = SC_PLAY; else if (r == 1) start_game(); else if (r == 2) { scene = SC_TITLE; sel = 0; }
}
static void scene_over(u32 pr) {
  game_draw();
  panel(64, 40, 192, 150);
  textc(160, 48, "GAME OVER", UI_SHADE, 2, 0);
  textc(160, 70, endWhy, UI_BAD, 1, 0);
  char b[40] = "SCORE "; sputi(b, (i32)score, 1); textc(160, 86, b, UI_INK, 2, 0);
  if (newBest) textc(160, 110, "NEW BEST!", ((int)(T * 4) & 1) ? UI_HI : UI_BAD, 2, 0);
  else { b[0] = 0; scat(b, "BEST "); sputi(b, (i32)SV.best, 1); textc(160, 112, b, UI_SHADE, 1, 0); }
  const char *it[2] = { "AGAIN", "TITLE" };
  int r = menu_list(124, 136, it, 2, &sel, pr);
  if (pr & CU_LEFT) r = 1;
  if (r == 0) start_game(); else if (r == 1) { scene = SC_TITLE; sel = 0; }
}
static void play_tick(u32 pr, int wh, float dt) {
  if (endDelay < 0 && (pr & CU_LEFT)) { scene = SC_PAUSE; sel = 0; snd(SND_MENU); return; }
  pops_update(dt);
  if (endDelay >= 0) {
    game_update(0, 0, dt);
    endDelay -= dt;
    if (endDelay < 0) {
      SV.total += score;
      if (score > SV.best) { SV.best = score; newBest = 1; snd(SND_BEST); }
      if (stat2 > SV.best2) SV.best2 = stat2;
      mark_save(); scene = SC_OVER; sel = 0; T = 0;
    }
    return;
  }
  playTime += dt;
  /* a slow frame (the first one, or a busy display) is played as several short steps, so nothing can jump
   * through a gate, a stone or a tree; the wheel and buttons count once */
  int n = 1 + (int)(dt * 60.f - 0.01f); float h = dt / n;
  for (int k = 0; k < n && endDelay < 0; k++) game_update(k ? 0 : pr, k ? 0 : wh, h);
}

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.rng = 0x2468ace1u; }
void cu_init(uint32_t seed) { rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; game_new(); }
void cu_wheel(int ticks) { wheelAcc += ticks; }
void cu_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt;
  secAcc += dt; if (secAcc >= 1) { secAcc -= 1; SV.playT++; }
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_PLAY) { menuAcc = 0; nav = 0; } else { menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; }
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_PLAY: play_tick(pr, wh, dt); if (scene == SC_PLAY) game_draw(); else if (scene == SC_PAUSE) scene_pause(0); else if (scene == SC_OVER) scene_over(0); break;
    case SC_PAUSE: scene_pause(pr); break;
    case SC_OVER: scene_over(pr); break;
  }
}
int cu_music(void) { return scene == SC_TITLE ? 1 : scene == SC_OVER ? 0 : 2; }
const uint8_t *cu_framebuffer(void) { return fb; }
void cu_force_full(void) { tilesValid = 0; }
void cu_set_lowfx(int on) { SV.lowfx = (u8)on; }
int cu_dirty_rects(CURect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int cu_next_sound(void) { return pop_sound(); }
const uint32_t *cu_palette(void) { return PAL; }
const uint16_t *cu_palette565(void) { return PAL565; }
uint8_t *cu_save_data(void) { return (uint8_t *)&SV; }
uint32_t cu_save_size(void) { return sizeof SV; }
int cu_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int cu_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.best > 9999999) SV.best = 9999999; if (SV.best2 > 9999999) SV.best2 = 9999999;   /* a damaged save: keep printed numbers short */
  muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef CU_TEST
int cut_scene(void) { return scene; }
const char *cut_why(void) { return endWhy; }
u32 cut_score(void) { return score; }
u32 cut_stat2(void) { return stat2; }
float cut_time(void) { return playTime; }
int cut_ending(void) { return endDelay >= 0; }
void cut_start(void) { start_game(); }
void cut_scene_set(int s) { scene = s; sel = 0; T = 0; }
void cut_seed(u32 s) { SV.rng = s * 2654435761u | 1; rs = s * 40503u | 1; }
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  px__p = (void *)(memory + at); at += (sizeof *px__p + 15) & ~15u;
  py__p = (void *)(memory + at); at += (sizeof *py__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  return at;
}
