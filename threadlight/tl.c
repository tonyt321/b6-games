#include "tl.h"
#ifdef TL_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(TL_FREESTANDING)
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

/* ================= Threadlight: keep the spark on the glowing thread =================
 * A glowing thread winds down the screen. The spark sits near the bottom; the wheel slides it left and right.
 * Off the thread the spark's glow drains; on it, it fills back up. Gaps in the thread are safe to cross. */
#define G_NAME "THREADLIGHT"
#define G_HINT "SPIN TO STAY ON THE THREAD"
#define G_BEST2 "METRES"
#define VER 1
static const u32 PAL[32] = {
  0x05070f, 0xffffff, 0x3a4266, 0xf2a43a, 0xfff4dc, 0xe0485a, 0x0d1226, 0x141b38,
  0x1f6f78, 0x2bb3a8, 0x9ff5e6, 0xf5d742, 0xfff7b0, 0x7a2236, 0xff8a7a, 0x252e58,
  0x4a5a9a, 0xc9d3ff, 0x2a3570, 0x6170b0, 0x8a2a48, 0x123a46, 0xe8e2d4, 0x5ae0c8,
  0xffd86a, 0x9aa3c8, 0x1a2244, 0x3c404a, 0x7c808c, 0xc3c7cf, 0xd0f8ff, 0x2a3050 };
enum { INK, PAPER, SHADE, ORANGE, CREAM, RED, BG, BG2, LINE2, LINE, CORE, GOLD, GOLD2, DRED, PINK, STAR,
  STAR2, PALE, BAR, BAR2, DPINK, DEEP, PAPER2, MINT, AMBER, LAV, NIGHT, DGREY, GREY, LGREY, ICE, SLATE };
#define UI_SHADE SHADE
#define UI_PAPER PAPER
#define UI_HI ORANGE
#define UI_HITXT PAPER
#define UI_TITLE CORE
#define UI_BAD RED
#define UI_INK INK
static u16 PAL565[32];

#define DOTY 196        /* the spark's height on the screen */
#define DOTR 5
#define TICKPX 5.f      /* pixels the spark slides per wheel tick */
#define NR 512          /* rows of thread kept (more than one screen) */
static float (*LX__p)[NR];
#define LX (*LX__p)
 static u8 HW[NR], FL[NR];   /* centre, half width and flags (1 gap, 2 bead) of each row */
enum { F_GAP = 1, F_BEAD = 2 };
static float dx, wd, glow, offT, warnT, speed;
static int genW, segLeft, segLen, gapLeft, sinceGap, sinceBead, beads, wasOff;
static float segX0, segX1, curX;
static float dist_m(void) { return wd / 10.f; }
static float max_slope(void) { return clampf(0.5f + wd * 0.00009f, 0.5f, 1.6f); }
static float half_w(void) { return clampf(17.f - wd * 0.0011f, 8.f, 17.f); }
static float run_speed(void) { float v = 72.f + wd * 0.006f; if (v > 175.f) v = 175.f + (wd - 17167.f) * 0.0015f; return clampf(v, 72.f, 235.f); }
static float side_cap(void) { return clampf(170.f + (wd - 15000.f) * 0.004f, 170.f, 250.f); }
static void new_segment(void) {
  float slope = max_slope(); if (slope * run_speed() > side_cap()) slope = side_cap() / run_speed();
  int straight = genW > 600 && sinceGap > 300 && grnd() < 0.35f;
  segLen = straight ? 110 + rndi(60) : 50 + rndi(110);
  float reach = slope * segLen / 1.5f, x1;
  if (straight) x1 = curX + grange(-10, 10);
  else { x1 = curX + grange(-reach, reach); if (fabs_(x1 - curX) < reach * 0.3f) x1 = curX + (x1 < curX ? -1 : 1) * reach * grange(0.3f, 1.f); }
  if (x1 < 36) x1 = 36 + (36 - x1) * 0.5f; if (x1 > 284) x1 = 284 - (x1 - 284) * 0.5f;
  x1 = clampf(x1, 36, 284);
  segX0 = curX; segX1 = x1; segLeft = segLen;
  if (straight) { gapLeft = -(10 + rndi(20)); }   /* negative: rows of thread before the gap starts */
}
static void gen_row(void) {
  if (segLeft <= 0) { gapLeft = 0; new_segment(); }   /* a gap never runs on into a bend */
  float t = 1.f - (float)segLeft / segLen, s = t * t * (3 - 2 * t);
  curX = segX0 + (segX1 - segX0) * s; segLeft--;
  int i = genW & (NR - 1); LX[i] = curX; HW[i] = (u8)iround(half_w()); FL[i] = 0;
  if (gapLeft < 0) { if (++gapLeft == 0) gapLeft = 22 + rndi(14) + (int)minf(16, wd * 0.002f); }
  else if (gapLeft > 0) { FL[i] |= F_GAP; gapLeft--; sinceGap = 0; }
  sinceGap++;
  if (!(FL[i] & F_GAP) && ++sinceBead > 150 && grnd() < 0.02f) { FL[i] |= F_BEAD; sinceBead = 0; }
  genW++;
}
static void game_new(void) {
  wd = 0; genW = -DOTY - 40; curX = 160; segLeft = 0; segLen = 1; gapLeft = 0; sinceGap = 0; sinceBead = 0;
  /* the first stretch is straight, so the start is calm */
  segX0 = segX1 = 160; segLeft = segLen = DOTY + 140;
  while (genW < (int)wd + DOTY + 4) gen_row();
  dx = 160; glow = 1; offT = 0; warnT = 0; beads = 0; wasOff = 0; speed = run_speed();
}
static int row_at(int w) { return w & (NR - 1); }
static void game_update(u32 pr, int wh, float dt) {
  (void)pr;
  if (endDelay >= 0) { glow = 0; return; }
  dx = clampf(dx + wh * TICKPX, 8, SW - 8);
  speed = run_speed();
  float w0 = wd; wd += speed * dt;
  while (genW < (int)wd + (SH - DOTY) + 8 + DOTY) gen_row();
  /* look at every row the spark crossed this frame, so nothing is skipped at speed */
  int on = 0, gap = 0;
  for (int w = (int)w0 + 1; w <= (int)wd; w++) {
    int i = row_at(w);
    if ((FL[i] & F_BEAD) && fabs_(dx - LX[i]) <= HW[i] + DOTR + 2) { FL[i] &= ~F_BEAD; beads++; score += 5; snd(SND_BONUS); pop_text(dx, DOTY - 24, "+5", GOLD); }
  }
  int i = row_at((int)wd);
  if (FL[i] & F_GAP) gap = 1; else on = fabs_(dx - LX[i]) <= HW[i] + 2;
  if (on || gap) { glow = minf(1.f, glow + dt * 0.45f); offT = 0; wasOff = 0; }
  else {
    glow -= dt * 1.1f; offT += dt; warnT -= dt;
    if (!wasOff || warnT <= 0) { snd(SND_WARN); warnT = 0.25f; } wasOff = 1;
    if (glow <= 0) { glow = 0; end_game("THE SPARK WENT OUT"); }
  }
  u32 m = (u32)dist_m(); if (m > stat2) { score += m - stat2; stat2 = m; }
}

/* ================= drawing ================= */
static const u16 STARX[24] = { 14, 51, 97, 133, 172, 205, 240, 281, 303, 30, 77, 120, 188, 226, 262, 296, 9, 62, 110, 151, 199, 247, 270, 315 };
static const u8 STARY[24] = { 40, 92, 31, 140, 66, 118, 48, 101, 160, 188, 214, 230, 205, 175, 228, 60, 132, 156, 84, 190, 150, 22, 196, 222 };
static void draw_thread(void) {
  rectf(0, 0, SW, SH, BG);
  for (int k = 0; k < 24; k++) pset(STARX[k], STARY[k], k & 1 ? STAR : STAR2);
  int base = (int)wd;
  for (int y = 0; y < SH; y++) {
    int i = row_at(base + (DOTY - y)); if (FL[i] & F_GAP) continue;
    int c = iround(LX[i]), h = HW[i];
    hline(c - h, c + h, y, LINE2); hline(c - h + 3, c + h - 3, y, LINE); hline(c - 1, c + 1, y, CORE);
  }
  for (int y = -4; y < SH + 4; y++) { int i = row_at(base + (DOTY - y)); if (FL[i] & F_BEAD) { int c = iround(LX[i]); circf(c, y, 5, GOLD); circf(c - 1, y - 1, 2, GOLD2); } }
}
static void draw_spark(void) {
  int x = iround(dx), off = wasOff && endDelay < 0, blink = off && ((int)(T * 12) & 1);
  if (endDelay >= 0) { circf(x, DOTY, DOTR, DGREY); circf(x, DOTY, 2, GREY); return; }
  int r = DOTR + (glow > 0.8f && !off ? 1 : 0);
  circf(x, DOTY, r + 2, off ? DRED : AMBER); circf(x, DOTY, r + 1, off ? DRED : DEEP);
  circf(x, DOTY, r, blink ? RED : off ? PINK : GOLD); circf(x - 1, DOTY - 1, 2, PAPER);
}
static void draw_bar(void) {
  int w = 70, f = iround(glow * w);
  rectf(6, 8, w + 4, 10, BAR); rectf(8, 10, w, 6, NIGHT);
  if (f > 0) rectf(8, 10, f, 6, glow < 0.35f ? RED : glow < 0.7f ? AMBER : MINT);
}
static void game_draw(void) {
  draw_thread();
  draw_spark();
  draw_bar();
  char b[24] = "BEST "; sputi(b, (i32)SV.best, 1); textr(SW - 6, 8, b, LAV, 1);
  hud_score(PAPER, SHADE);
  pops_draw();
}
static void title_draw(void) { draw_thread(); draw_spark(); }

#ifdef TL_TEST
static float botX = 160, botOff = 0, botPh = 0, botAcc = 0;
/* a player model: it eases toward the thread a little ahead of the spark, a bit late and a bit off,
 * and can only spin the wheel so fast (about 1.2 to 1.8 turns a second) */
int tlt_bot(float noise) {
  if (endDelay >= 0) return 0;
  int la = (int)(speed * 0.08f), i = row_at((int)wd + la);
  float tgt = LX[i];
  if (FL[i] & F_GAP) { int j = row_at((int)wd + la + 40); tgt = LX[j]; }
  botPh += (0.6f + rnd()) / 60.f * 3.f; botOff = sin_(botPh) * noise * HW[i];
  float tau = 0.08f + 0.12f * noise; botX += (tgt + botOff - botX) * minf(1.f, (1.f / 60) / tau);
  float rate = 1.8f - 0.6f * minf(1.f, noise);   /* ticks per frame at most */
  float want = (botX - dx) / TICKPX; want = clampf(want, -rate, rate);
  botAcc += want; int t = (int)botAcc; botAcc -= t;
  if (rnd() < noise * 0.03f) t += rnd() < 0.5f ? -1 : 1;
  return t;
}
int tlt_check(void) {
  int bad = 0;
  if (scene == SC_PLAY && endDelay < 0) {
    if (!(dx >= 0 && dx <= SW) || glow != glow) bad++;
    /* the thread must never jump sideways from one row to the next by more than its half width */
    for (int y = 1; y < SH; y++) { int a = row_at((int)wd + DOTY - y), b = row_at((int)wd + DOTY - y + 1); if (fabs_(LX[a] - LX[b]) > 3.f) { bad++; break; } }
  }
  return bad;
}
void tlt_level(float t) { float target = t * 120.f; while (wd < target) { wd += 4; while (genW < (int)wd + SH + 8) gen_row(); } }
void tlt_stats(char *out) { sputi(scat(out, "metres "), (i32)dist_m(), 0); sputi(scat(out, " beads "), beads, 0); }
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
  if (pr & (TL_PLAY | TL_CENTER)) { snd(SND_MENU); return *s; }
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
  if (pr & TL_LEFT) r = 0;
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
  if (pr & TL_LEFT) r = 1;
  if (r == 0) start_game(); else if (r == 1) { scene = SC_TITLE; sel = 0; }
}
static void play_tick(u32 pr, int wh, float dt) {
  if (endDelay < 0 && (pr & TL_LEFT)) { scene = SC_PAUSE; sel = 0; snd(SND_MENU); return; }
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
void tl_init(uint32_t seed) { rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; game_new(); }
void tl_wheel(int ticks) { wheelAcc += ticks; }
void tl_tick(uint32_t btn, float dt) {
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
int tl_music(void) { return scene == SC_TITLE ? 1 : scene == SC_OVER ? 0 : 2; }
const uint8_t *tl_framebuffer(void) { return fb; }
void tl_force_full(void) { tilesValid = 0; }
void tl_set_lowfx(int on) { SV.lowfx = (u8)on; }
int tl_dirty_rects(TLRect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int tl_next_sound(void) { return pop_sound(); }
const uint32_t *tl_palette(void) { return PAL; }
const uint16_t *tl_palette565(void) { return PAL565; }
uint8_t *tl_save_data(void) { return (uint8_t *)&SV; }
uint32_t tl_save_size(void) { return sizeof SV; }
int tl_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int tl_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV); muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  if (SV.best > 9999999u) SV.best = 0; if (SV.best2 > 9999999u) SV.best2 = 0;   /* a damaged save must not overflow the text buffers */
  scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef TL_TEST
int tlt_scene(void) { return scene; }
const char *tlt_why(void) { return endWhy; }
u32 tlt_score(void) { return score; }
u32 tlt_stat2(void) { return stat2; }
float tlt_time(void) { return playTime; }
int tlt_ending(void) { return endDelay >= 0; }
void tlt_start(void) { start_game(); }
void tlt_scene_set(int s) { scene = s; sel = 0; T = 0; }
void tlt_seed(u32 s) { SV.rng = s * 2654435761u | 1; rs = s * 40503u | 1; }
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  LX__p = (void *)(memory + at); at += (sizeof *LX__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  return at;
}
