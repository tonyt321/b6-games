#include "pf.h"
#ifdef PF_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(PF_FREESTANDING)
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

/* ================= Puffrise: guard a rising balloon =================
 * The balloon floats up and stones come down at it. A round shield circles the balloon: the wheel moves
 * it round, one turn of the wheel = once round. Push and flick the stones out of the way. Anything that
 * touches the balloon pops it. */
#define G_NAME "PUFFRISE"
#define G_HINT "SPIN TO GUARD THE BALLOON"
#define G_BEST2 ""   /* the score is already the height */
#define VER 1
static const u32 PAL[32] = {
  0x1a1c2c, 0xffffff, 0x4a5068, 0xf28c28, 0xfff4dc, 0xd8343c, 0x9fd8f2, 0xbfe6f7,
  0x86c8ea, 0xf25c8a, 0xff9cbc, 0xc23a66, 0x7d8594, 0x5a6170, 0xaab2c0, 0x3a3f4c,
  0x2bb3c8, 0xa8f0ff, 0x177a8f, 0xf7c9a0, 0xffb07a, 0xd99070, 0x2a2e5a, 0x3d4580,
  0x58609a, 0xe8e2d4, 0x6c7ab8, 0xffffff, 0x7c808c, 0xc3c7cf, 0xffd86a, 0x9da8d8 };
enum { INK, PAPER, SHADE, ORANGE, CREAM, RED, SKYA, SKYB, SKYC, BAL, BAL2, BALD, STONE, STONED, STONEL, STONEX,
  SHLD, SHLDL, SHLDD, DUSKA, DUSKB, DUSKC, NIGHTA, NIGHTB, NIGHTC, PAPER2, RING, WHITE, GREY, LGREY, GOLD, RINGN };
#define UI_SHADE SHADE
#define UI_PAPER PAPER
#define UI_HI ORANGE
#define UI_HITXT PAPER
#define UI_TITLE PAPER
#define UI_BAD RED
#define UI_INK INK
static u16 PAL565[32];

#define BX 160.f        /* the balloon stays here */
#define BY 168.f
#define BRAD 14.f
#define ORB 48.f        /* the shield circles the balloon at this distance */
#define SRAD 11.f
#define TICKA (TAU / 48)
#define NS 48
typedef struct { float x, y, vx, vy, r, age, still; u8 on, hit; } Stone;   /* hit: touched by something, so the air slows it now */   /* vx, vy: motion through the air (the scroll is added on top) */
static Stone (*st__p)[NS];
#define st (*st__p)

static float sa, sOld, sPend, height, rise, nextPat, popT; static int pats, flicks, nstones;
static float sxp(void) { return BX + cos_(sa) * ORB; }
static float syp(void) { return BY + sin_(sa) * ORB; }
static float rise_speed(void) { return clampf(36.f + height * 0.006f, 36.f, 78.f); }
static int zone(void) { return ((int)(height / 4000.f)) % 3; }   /* 400 m each: day, dusk, night */
static void add_stone(float x, float y, float r, float vx, float vy) {
  for (int i = 0; i < NS; i++) if (!st[i].on) { Stone *s = &st[i]; s->x = x; s->y = y; s->r = r; s->vx = vx; s->vy = vy; s->age = 0; s->still = 0; s->on = 1; s->hit = 0; nstones++; return; }
}
/* stone patterns; harder ones join in as you climb */
static void spawn_pattern(void) {
  int top = height < 600 ? 2 : height < 1500 ? 4 : height < 3000 ? 6 : 7;
  int p = rndi(top); pats++;
  float cx = BX + grange(-40, 40);
  switch (p) {
    case 0: add_stone(cx, -20, grange(10, 14), 0, 0); break;                                   /* one big stone */
    case 1: add_stone(BX - grange(8, 40), -20, grange(8, 11), 0, 0); add_stone(BX + grange(8, 40), -60, grange(8, 11), 0, 0); break; /* a pair */
    case 2: for (int i = 0; i < 6; i++) add_stone(grange(70, 250), -20 - i * 26, grange(5, 8), 0, 0); break;   /* a shower of small ones */
    case 3: { float gap = grange(60, 260); for (float x = 12; x < SW; x += 22) if (fabs_(x - gap) > 34) add_stone(x, -20, 8, 0, 0); } break; /* a row with a hole */
    case 4: for (int i = 0; i < 7; i++) { float a = i * TAU / 6; add_stone(cx + (i ? cos_(a) * 17 : 0), -40 + (i ? sin_(a) * 17 : 0), 8, 0, 0); } break; /* a clump */
    case 5: { float s = grnd() < 0.5f ? -1 : 1, vx = grange(40, 60);    /* a sideways sweep that comes in from one side */
      for (int i = 0; i < 4; i++) { float y = -20 - i * 30, t = (BY - y) / rise; add_stone(BX - s * vx * t + grange(-10, 10), y, 8, s * vx, 0); } } break;
    default: for (int i = 0; i < 4; i++) add_stone(BX + grange(-6, 6), -20 - i * 22, 10, 0, 0); break;   /* a stack right above */
  }
}
static void game_new(void) {
  for (int i = 0; i < NS; i++) st[i].on = 0;
  sa = -PI * 0.5f; sOld = sa; sPend = 0; height = 0; rise = rise_speed(); nextPat = 120; popT = 0; pats = 0; flicks = 0; nstones = 0;
}
/* push a stone out of the shield; the shield's own movement is given to the stone */
static void shield_hit(Stone *s, float shx, float shy, float svx, float svy) {
  float dx = s->x - shx, dy = s->y - shy, d2 = dx * dx + dy * dy, rr = s->r + SRAD;
  if (d2 >= rr * rr) return;
  float d = sqrt_(d2); if (d < 0.01f) { dx = 0; dy = -1; d = 1; }
  float nx = dx / d, ny = dy / d;
  s->x = shx + nx * (rr + 0.2f); s->y = shy + ny * (rr + 0.2f); s->hit = 1;
  float ux = s->vx, uy = s->vy + rise, un = (ux - svx) * nx + (uy - svy) * ny;
  if (un < 0) { ux -= 1.5f * un * nx; uy -= 1.5f * un * ny; if (-un > 120) flicks++; }
  float sp = sqrt_(ux * ux + uy * uy); if (sp > 420) { ux *= 420 / sp; uy *= 420 / sp; }
  s->vx = ux; s->vy = uy - rise;
}
static void game_update(u32 pr, int wh, float dt) {
  (void)pr;
  if (endDelay >= 0) { popT += dt; for (int i = 0; i < NS; i++) if (st[i].on) st[i].y += 20 * dt; return; }
  rise = rise_speed(); height += rise * dt;
  /* the shield moves in small steps, pushing what it meets, so a fast spin can't skip through a stone */
  /* the shield follows the wheel at up to 1.5 turns a second; quicker spinning waits its turn */
  sPend = clampf(sPend + wh * TICKA, -PI, PI); float mv = 1.5f * TAU * dt, tot = clampf(sPend, -mv, mv); sPend -= tot; float na = sa + tot; int n = 1 + (int)(fabs_(tot) / 0.06f); if (n > 40) n = 40;
  float ox = sxp(), oy = syp();
  for (int k = 1; k <= n; k++) {
    float a0 = sa; sa = a0 + tot / n;
    float x = sxp(), y = syp(), vx = (x - ox) / maxf(dt, 0.004f), vy = (y - oy) / maxf(dt, 0.004f);
    for (int i = 0; i < NS; i++) if (st[i].on) shield_hit(&st[i], x, y, vx, vy);
  }
  sa = na;
  float shx = sxp(), shy = syp();
  /* stones */
  for (int sub = 0; sub < 2; sub++) {
    float h = dt * 0.5f, drag = 1.f - 1.6f * h;
    for (int i = 0; i < NS; i++) { Stone *s = &st[i]; if (!s->on) continue; if (s->hit) { s->vx *= drag; s->vy *= drag; } s->x += s->vx * h; s->y += (s->vy + rise) * h; }
    for (int i = 0; i < NS; i++) { Stone *a = &st[i]; if (!a->on) continue;
      for (int j = i + 1; j < NS; j++) { Stone *b = &st[j]; if (!b->on) continue;
        float dx = b->x - a->x, dy = b->y - a->y, rr = a->r + b->r, d2 = dx * dx + dy * dy; if (d2 >= rr * rr) continue;
        float d = sqrt_(d2); if (d < 0.01f) { dx = 1; dy = 0; d = 1; }
        float nx = dx / d, ny = dy / d, ma = a->r * a->r, mb = b->r * b->r, ov = rr - d, wa = mb / (ma + mb), wb = ma / (ma + mb);
        a->x -= nx * ov * wa; a->y -= ny * ov * wa; b->x += nx * ov * wb; b->y += ny * ov * wb;
        a->hit = b->hit = 1; float un = (b->vx - a->vx) * nx + (b->vy - a->vy) * ny;
        if (un < 0) { float j2 = -1.3f * un; a->vx -= nx * j2 * wa; a->vy -= ny * j2 * wa; b->vx += nx * j2 * wb; b->vy += ny * j2 * wb; } } }
    for (int i = 0; i < NS; i++) if (st[i].on) shield_hit(&st[i], shx, shy, 0, 0);
  }
  for (int i = 0; i < NS; i++) { Stone *s = &st[i]; if (!s->on) continue; s->age += dt;
    float dx = s->x - BX, dy = s->y - (BY - 2), rr = s->r + BRAD - 2;
    if (dx * dx + dy * dy < rr * rr) { snd(SND_HIT); end_game("POP! A STONE HIT IT"); return; }
    if (s->y > SH + 40 || (s->x < -40 && s->vx <= 0) || (s->x > SW + 40 && s->vx >= 0) || s->x < -400 || s->x > SW + 400 || s->y < -90) { s->on = 0; nstones--; } }
  if (height >= nextPat) { spawn_pattern(); float gap = clampf(260.f - height * 0.03f, 140.f, 260.f); nextPat = height + gap; }
  u32 m = (u32)(height / 10.f); if (m > stat2) { if (m / 100 != stat2 / 100) { snd(SND_BONUS); pop_text(BX, 70, "100 M!", GOLD); } stat2 = m; score = m; }
}

/* ================= drawing ================= */
static void draw_sky(void) {
  int z = zone(), a = z == 0 ? SKYA : z == 1 ? DUSKA : NIGHTA, b = z == 0 ? SKYB : z == 1 ? DUSKB : NIGHTB, c = z == 0 ? SKYC : z == 1 ? DUSKC : NIGHTC;
  for (int y = 0; y < SH; y++) { int lvl = y * 32 / SH; if (lvl < 16) ditherh(0, SW - 1, y, c, a, lvl); else ditherh(0, SW - 1, y, a, b, lvl - 16); }
  /* height marks every 50 m drift down as you climb */
  int base = (int)height;
  for (int m = (base / 500) * 500 + 500; m > base - 400; m -= 500) {
    int y = (int)(BY - (m - height)); if (y < 26 || y > SH - 2) continue;
    for (int x = 4; x < 40; x += 4) hline(x, x + 1, y, z == 2 ? RINGN : RING);
    char b2[16] = ""; sputi(b2, m / 10, 0); scat(b2, " M"); text(44, y - 5, b2, z == 2 ? RINGN : RING, 1);
  }
  /* the shield's path, as a faint ring of dots */
  for (int k = 0; k < 36; k++) { float a2 = k * TAU / 36; pset(iround(BX + cos_(a2) * ORB), iround(BY + sin_(a2) * ORB), z == 2 ? RINGN : RING); }
}
static int balX = (int)BX, balY = (int)BY;
static void draw_balloon(void) {
  int x = balX, y = balY;
  if (endDelay >= 0) {   /* popped: a few scraps and the string falling */
    int k = (int)(popT * 60); line(x, y + 16 + k, x - 2, y + 40 + k, GREY);
    for (int i = 0; i < 6; i++) { float a = i * TAU / 6 + 0.3f; int d = 8 + (int)(popT * 50); ellf(iround(x + cos_(a) * d), iround(y + sin_(a) * d + popT * 30), 3, 2, BAL); }
    return;
  }
  line(x, y + 17, x + 1, y + 26, GREY); line(x + 1, y + 26, x - 1, y + 36, GREY); line(x - 1, y + 36, x, y + 44, GREY);
  ellf(x, y, 14, 17, BALD); ellf(x - 1, y - 1, 13, 16, BAL); ellf(x - 5, y - 7, 4, 6, BAL2); trif(x - 3, y + 18, x + 3, y + 18, x, y + 14, BALD);
}
static void draw_stone(const Stone *s) {
  int x = iround(s->x), y = iround(s->y), r = iround(s->r);
  circf(x, y, r, STONED); circf(x - 1, y - 1, r - 1, STONE); circf(x - r / 3, y - r / 3, maxi(1, r / 3), STONEL);
}
static void draw_shield(void) {
  int x = iround(sxp()), y = iround(syp());
  circf(x, y, (int)SRAD, SHLDD); circf(x, y, (int)SRAD - 2, SHLD); circf(x - 3, y - 3, 3, SHLDL);
}
static void game_draw(void) {
  draw_sky();
  draw_balloon();
  for (int i = 0; i < NS; i++) if (st[i].on) draw_stone(&st[i]);
  if (endDelay < 0) draw_shield();
  char b[24] = "BEST "; sputi(b, (i32)SV.best, 1); textr(SW - 6, 6, b, PAPER, 1);
  text(6, 6, "METRES", PAPER, 1);
  hud_score(PAPER, SHADE);
  pops_draw();
}
static void title_draw(void) { draw_sky(); balX = 270; balY = 196; draw_balloon(); balX = (int)BX; balY = (int)BY; }

#ifdef PF_TEST
static float botPlan = 0, botTgt = -1.5708f, botErr = 0;
/* a player model: every 0.1-0.2 s it picks the stone that will reach the balloon first and puts the shield
 * on the balloon's side of it, a little toward the middle so the push sends it outward; it spins at most
 * about 1.5 to 2 turns a second and aims off by up to noise x 20 degrees */
int pft_bot(float noise) {
  if (endDelay >= 0) return 0;
  botPlan -= 1.f / 60;
  if (botPlan <= 0) {
    botPlan = 0.1f + rnd() * 0.1f; botErr = (rnd() * 2 - 1) * noise * 20 * D2R;
    Stone *best = 0; float bt = 1e9f;
    for (int i = 0; i < NS; i++) { Stone *s = &st[i]; if (!s->on) continue;
      float dx = s->x - BX, dy = s->y - BY, d = sqrt_(dx * dx + dy * dy); if (d > 150) continue;
      float vx = s->vx, vy = s->vy + rise, close = -(dx * vx + dy * vy) / maxf(d, 1.f);   /* speed toward the balloon */
      float lateral = fabs_(dx * vy - dy * vx) / maxf(sqrt_(vx * vx + vy * vy), 1.f);   /* how near its path passes */
      if (lateral > BRAD + s->r + 14 && d > ORB + 20) continue;
      float t = (d - BRAD - s->r) / maxf(close, 5.f); if (t < bt) { bt = t; best = s; } }
    if (best) {
      float a = atan2_(best->y - BY, best->x - BX), side = best->x < BX ? -1.f : 1.f;
      botTgt = a - side * 0.35f * (best->y < BY ? -1.f : 1.f) * 0 + botErr;
      /* nudge so the push goes outward: hit the stone a little on its inner side */
      float off = 0.28f * (best->x < BX ? 1.f : -1.f) * (best->y < BY ? -1.f : 1.f);
      botTgt = a - off + botErr;
    } else botTgt = -PI * 0.5f + botErr;
  }
  float d = wrap(botTgt - sa - sPend); int t = iround(d / TICKA); float rate = 2.f - 0.6f * minf(1.f, noise);
  int mx = (int)rate + (rnd() < rate - (int)rate); t = t > mx ? mx : t < -mx ? -mx : t;
  if (rnd() < noise * 0.03f) t += rnd() < 0.5f ? -1 : 1;
  return t;
}
static int stuckReports = 0;
int pft_check(void) {
  int bad = 0;
  if (scene == SC_PLAY && endDelay < 0) {
    for (int i = 0; i < NS; i++) { Stone *s = &st[i]; if (!s->on) continue;
      if (s->x != s->x || s->y != s->y) bad++;
      float sp = fabs_(s->vx) + fabs_(s->vy + rise);   /* how fast it moves on the screen */
      if (sp < 3.f && s->y > 0 && s->y < SH) s->still += 1.f / 60; else s->still = 0;
      if (s->still > 3.f) { bad++; if (stuckReports++ < 5) printf("stone hovering at %.0f,%.0f\n", s->x, s->y); s->still = -1e9f; } }
  }
  return bad;
}
void pft_level(float t) { height += t * 40; nextPat = height + 50; }
void pft_stats(char *out) { sputi(scat(out, "metres "), (i32)(height / 10), 0); sputi(scat(out, " patterns "), pats, 0); sputi(scat(out, " flicks "), flicks, 0); }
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
  if (pr & (PF_PLAY | PF_CENTER)) { snd(SND_MENU); return *s; }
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
  if (pr & PF_LEFT) r = 0;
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
  if (pr & PF_LEFT) r = 1;
  if (r == 0) start_game(); else if (r == 1) { scene = SC_TITLE; sel = 0; }
}
static void play_tick(u32 pr, int wh, float dt) {
  if (endDelay < 0 && (pr & PF_LEFT)) { scene = SC_PAUSE; sel = 0; snd(SND_MENU); return; }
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
void pf_init(uint32_t seed) { rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; game_new(); }
void pf_wheel(int ticks) { wheelAcc += ticks; }
void pf_tick(uint32_t btn, float dt) {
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
int pf_music(void) { return scene == SC_TITLE ? 1 : scene == SC_OVER ? 0 : 2; }
const uint8_t *pf_framebuffer(void) { return fb; }
void pf_force_full(void) { tilesValid = 0; }
void pf_set_lowfx(int on) { SV.lowfx = (u8)on; }
int pf_dirty_rects(PFRect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int pf_next_sound(void) { return pop_sound(); }
const uint32_t *pf_palette(void) { return PAL; }
const uint16_t *pf_palette565(void) { return PAL565; }
uint8_t *pf_save_data(void) { return (uint8_t *)&SV; }
uint32_t pf_save_size(void) { return sizeof SV; }
int pf_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int pf_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV); muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  /* a damaged save must not leave a best that nobody can beat */
  if (SV.best > 9999999u) SV.best = 0; if (SV.best2 > 9999999u) SV.best2 = 0;
  scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef PF_TEST
int pft_scene(void) { return scene; }
const char *pft_why(void) { return endWhy; }
u32 pft_score(void) { return score; }
u32 pft_stat2(void) { return stat2; }
float pft_time(void) { return playTime; }
int pft_ending(void) { return endDelay >= 0; }
void pft_start(void) { start_game(); }
void pft_scene_set(int s) { scene = s; sel = 0; T = 0; }
void pft_seed(u32 s) { SV.rng = s * 2654435761u | 1; rs = s * 40503u | 1; }
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  st__p = (void *)(memory + at); at += (sizeof *st__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  return at;
}
