#include "fr.h"
#ifdef FR_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(FR_FREESTANDING)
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

/* ================= Flurry Run: a downhill slalom =================
 * The skier stays near the top of the screen while the slope slides up past. The wheel turns the skis:
 * pointing them straight down is fastest, turning across the hill is slower but moves you sideways. */
#define G_NAME "FLURRY RUN"
#define G_HINT "SPIN TO TURN YOUR SKIS"
#define G_BEST2 "GATES"
#define VER 1
static const u32 PAL[32] = {
  0x161a2c, 0xffffff, 0x4a5068, 0xf28c28, 0xfff4dc, 0xd8343c, 0xf2f6fb, 0xd5e1ee,
  0xb8c9de, 0x2f8a57, 0x1d6342, 0x7a4a2a, 0x3c404a, 0xe04848, 0x3d6fc4, 0xf3c49a,
  0xf2c230, 0x2d3a6b, 0xc02a3a, 0xa0a8b8, 0xf5d742, 0xe0485a, 0x8fb0d8, 0x26304a,
  0x6b7a90, 0x9a5a32, 0x4fae4a, 0x13202e, 0x7c808c, 0xc3c7cf, 0xe8e2d4, 0x5a6a80 };
enum { INK, PAPER, SHADE, ORANGE, CREAM, RED, SNOW, SNOWSH, DEEP, TREE, TREE2, TRUNK, POLE, FLAGR, FLAGB, SKIN,
  JACKET, PANTS, SKI, GREY, GOLD, HEART, ICE, NAVY, ROCK, BARK, GRN, DARK, GREY2, LGREY, PAPER2, SLATE };
#define UI_SHADE SHADE
#define UI_PAPER PAPER
#define UI_HI ORANGE
#define UI_HITXT PAPER
#define UI_TITLE FLAGB
#define UI_BAD RED
#define UI_INK INK
static u16 PAL565[32];


#define SKY 60          /* the skier's height on the screen */
#define HMAX 76.f       /* skis turn at most this far from straight down, in degrees */
#define HSTEP 5.f       /* degrees per wheel tick */
#define EDGE 14         /* deep snow at both edges slows you down */
#define NOBJ 80
enum { OB_NONE, OB_GATE, OB_TREE, OB_ROCK };
enum { GS_WAIT, GS_PASS, GS_MISS };
typedef struct { float x, y, w; u8 kind, state, col; } Obj;
static Obj (*ob__p)[NOBJ];
#define ob (*ob__p)

static float sx, sy, sh, sv, crashT, invT, genY, lastGX, trailD;
static int hearts, streak, gates, misses, crashes, gateN, side;
#define NTR 28
static float trx[NTR], trY[NTR]; static int trn, trh;

static float gate_half(void) { float w = 42.f - gates * 0.35f; if (w < 25.f) w = 25.f - (gates - 49) * 0.08f; return w < 18.f ? 18.f : w; }
static float gate_gap(void) { float g = 188.f - gates * 0.9f; return g < 150.f ? 150.f : g; }
static float top_speed(void) { float v = 96.f + gates * 1.8f; if (v > 200.f) v = 200.f + (gates - 58) * 0.3f; return v > 240.f ? 240.f : v; }
static int add_obj(int kind, float x, float y, float w) {
  for (int i = 0; i < NOBJ; i++) if (ob[i].kind == OB_NONE) { Obj *o = &ob[i]; o->kind = (u8)kind; o->x = x; o->y = y; o->w = w; o->state = GS_WAIT; o->col = (u8)(gateN & 1); return i; }
  return -1;
}
/* distance from (px,py) to the segment a-b */
static float seg_dist(float px, float py, float ax, float ay, float bx, float by) {
  float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy, t = l2 > 0 ? ((px - ax) * dx + (py - ay) * dy) / l2 : 0;
  t = clampf(t, 0, 1); float qx = ax + dx * t - px, qy = ay + dy * t - py; return sqrt_(qx * qx + qy * qy);
}
static int spot_free(float x, float y, float r) {
  for (int i = 0; i < NOBJ; i++) { Obj *o = &ob[i]; if (o->kind == OB_NONE) continue;
    if (o->kind == OB_GATE) { if (fabs_(o->y - y) < r + 16 && (fabs_(o->x - o->w - x) < r + 14 || fabs_(o->x + o->w - x) < r + 14)) return 0; if (fabs_(o->y - y) < 18 && fabs_(o->x - x) < o->w) return 0; }
    else { float dx = o->x - x, dy = o->y - y; if (dx * dx + dy * dy < (r + 16) * (r + 16)) return 0; } }
  return 1;
}
/* the next gate, then trees and rocks around it that leave the way from the last gate clear */
static void gen_next(void) {
  float gap = gate_gap(), y = genY + gap, maxShift = minf(140.f, gap * 0.85f);
  float gx = lastGX + side * grange(0.45f, 1.f) * maxShift;
  if (gx < 62 || gx > 258) { side = -side; gx = lastGX + side * grange(0.45f, 1.f) * maxShift; }
  gx = clampf(gx, 62, 258); side = -side;
  gateN++; add_obj(OB_GATE, gx, y, gate_half());
  int want = 1 + (gates > 8) + (gates > 25) + (gates > 50) + (gates > 90) + rndi(2);
  float clear = clampf(40.f - (gates - 40) * 0.2f, 22.f, 40.f);
  for (int k = 0, tries = 0; k < want && tries < 40; tries++) {
    float tx = grange(18, 302), ty = grange(genY + 24, y - 24), r = 8;
    if (seg_dist(tx, ty, lastGX, genY, gx, y) < clear) continue;      /* keep the straight way between gates clear */
    if (!spot_free(tx, ty, r)) continue;
    add_obj(grnd() < 0.8f ? OB_TREE : OB_ROCK, tx, ty, r); k++;
  }
  lastGX = gx; genY = y;
}
static void game_new(void) {
  for (int i = 0; i < NOBJ; i++) ob[i].kind = OB_NONE;
  sx = 160; sy = 0; sh = 0; sv = 40; crashT = 0; invT = 0; hearts = 3; streak = 0; gates = 0; misses = 0; crashes = 0; gateN = 0;
  genY = 60; lastGX = 160; side = grnd() < 0.5f ? -1 : 1; trn = 0; trh = 0; trailD = 0;
  while (genY < sy + SH + 120) gen_next();
}
static void lose_heart(const char *why) {
  hearts--; streak = 0; snd(SND_HIT);
  if (hearts <= 0) { hearts = 0; end_game(why); }
}
static void crash(const char *why) { crashes++; crashT = 0.8f; invT = 2.0f; sv = 0; lose_heart(why); pop_text(sx, SKY - 30, "OOF!", RED); }
static void game_update(u32 pr, int wh, float dt) {
  (void)pr;
  if (crashT > 0) { crashT -= dt; if (crashT <= 0) { sh = 0; } if (endDelay < 0) return; }
  if (endDelay >= 0 && crashT > 0) return;
  if (invT > 0) invT -= dt;
  if (wh && endDelay < 0) sh = clampf(sh + wh * HSTEP, -HMAX, HMAX);
  float hr = sh * D2R, ch = cos_(hr), vt = top_speed() * (0.3f + 0.7f * ch);
  int deep = sx < EDGE + 2 || sx > SW - EDGE - 2; if (deep) vt *= 0.7f;
  if (endDelay >= 0) vt = 0;
  sv += (vt - sv) * minf(1.f, dt * (vt > sv ? 1.6f : 3.f));
  float ox = sx, oy = sy;
  float vy = sv * ch;
  sx += sv * sin_(hr) * dt;
  if (sx < 6) { sx = 6; vy = maxf(vy, sv * 0.6f); } if (sx > SW - 6) { sx = SW - 6; vy = maxf(vy, sv * 0.6f); }   /* pressed on the fence: slide down it */
  sy += vy * dt;
  /* at the fence the skis are turned back downhill, so you can't end up crawling along the edge */
  if ((sx <= 6.5f && sh < 0) || (sx >= SW - 6.5f && sh > 0)) { float k = 160.f * dt; sh = sh > 0 ? maxf(0, sh - k) : minf(0, sh + k); }
  /* ski tracks */
  trailD += fabs_(sy - oy) + fabs_(sx - ox);
  if (trailD > 5) { trailD = 0; trx[trh] = sx; trY[trh] = sy; trh = (trh + 1) % NTR; if (trn < NTR) trn++; }
  for (int i = 0; i < NOBJ; i++) {
    Obj *o = &ob[i]; if (o->kind == OB_NONE) continue;
    if (o->y < sy - SKY - 40) { o->kind = OB_NONE; continue; }
    if (o->kind == OB_GATE) {
      if (o->state == GS_WAIT) {
        float pl = o->x - o->w, prr = o->x + o->w;
        if (oy < o->y && sy >= o->y) {
          /* where the skier crossed the gate's line, worked out between frames so speed can't skip a pole */
          float t = (o->y - oy) / maxf(0.001f, sy - oy), cxp = ox + (sx - ox) * t;
          if ((fabs_(cxp - pl) < 4.f || fabs_(cxp - prr) < 4.f) && invT <= 0) { o->state = GS_MISS; misses++; sy = o->y - 1; sx = cxp; crash("HIT A FLAG"); return; }
          if (cxp > pl + 1 && cxp < prr - 1) {
            o->state = GS_PASS; gates++; streak++; stat2 = (u32)gates;
            u32 pts = 1 + (u32)mini(4, streak / 5); score += pts; snd(streak % 10 == 0 ? SND_BONUS : SND_POINT);
            if (streak % 5 == 0) { char b[16] = "STREAK +"; sputi(b, (i32)pts, 0); pop_text(o->x, SKY + 26, b, ORANGE); }
            if (streak % 15 == 0 && hearts < 3) { hearts++; pop_text(o->x, SKY + 40, "+1 HEART", HEART); snd(SND_GROW); }
          } else { o->state = GS_MISS; misses++; pop_text(o->x, SKY + 26, "MISSED", RED); lose_heart("MISSED A GATE"); }
        }
      }
    } else if (invT <= 0) {
      float dx = sx - o->x, dy = sy - (o->y - 2), r = o->kind == OB_TREE ? 7.f : 8.f;
      if (dx * dx + dy * dy < r * r) { crash(o->kind == OB_TREE ? "HIT A TREE" : "HIT A ROCK"); return; }
    }
  }
  while (genY < sy + SH + 120) gen_next();
}

/* ================= drawing ================= */
static int cam(float y) { return iround(y - sy) + SKY; }
static void draw_tree(int x, int y) {
  rectf(x - 2, y - 5, 5, 6, TRUNK);
  trif(x - 12, y - 5, x + 12, y - 5, x, y - 19, TREE); trif(x, y - 5, x + 12, y - 5, x, y - 19, TREE2);
  trif(x - 10, y - 13, x + 10, y - 13, x, y - 27, TREE); trif(x, y - 13, x + 10, y - 13, x, y - 27, TREE2);
  trif(x - 4, y - 23, x, y - 27, x + 2, y - 24, SNOW);
}
static void draw_rock(int x, int y) { ellf(x, y - 3, 9, 5, ROCK); ellf(x - 2, y - 5, 5, 2, LGREY); hline(x - 8, x + 8, y + 2, SNOWSH); }
static void draw_gate(const Obj *o) {
  int y = cam(o->y), c = o->state == GS_PASS ? GREY : o->state == GS_MISS ? RED : o->col ? FLAGB : FLAGR;
  for (int s = -1; s <= 1; s += 2) {
    int px = iround(o->x + s * o->w);
    vline(px, y - 19, y, POLE); vline(px + 1, y - 19, y, POLE);
    trif(px + (s < 0 ? 0 : 1), y - 19, px + (s < 0 ? 0 : 1), y - 10, px - s * 11, y - 15, c);
    hline(px - 2, px + 3, y + 1, SNOWSH);
  }
}
static void draw_skier(void) {
  int x = iround(sx), y = SKY;
  if (crashT > 0) {   /* tumbled: skis crossed, skier on its side */
    thick(x - 9, y - 4, x + 9, y + 4, SKI); thick(x - 9, y + 4, x + 9, y - 4, SKI);
    ellf(x + 3, y, 6, 4, JACKET); circf(x - 6, y - 1, 3, SKIN); ellf(x, y + 4, 10, 2, SNOWSH);
    return;
  }
  if (invT > 0 && ((int)(invT * 10) & 1)) return;
  float hr = sh * D2R, dx = sin_(hr), dy = cos_(hr), nx = dy, ny = -dx;
  for (int s = -1; s <= 1; s += 2) {
    float bx = x + nx * 2.5f * s, by = y + ny * 2.5f * s;
    thick(iround(bx - dx * 9), iround(by - dy * 9), iround(bx + dx * 8), iround(by + dy * 8), SKI);
  }
  rectf(x - 3, y - 6, 7, 6, PANTS);
  circf(x, y - 9, 4, JACKET); rectf(x - 4, y - 10, 9, 4, JACKET);
  circf(x, y - 15, 3, SKIN); hline(x - 3, x + 3, y - 18, RED); hline(x - 2, x + 2, y - 19, RED);
  /* poles */
  line(x - 5, y - 9, x - 7 - iround(dx * 3), y + 2, POLE); line(x + 5, y - 9, x + 7 - iround(dx * 3), y + 2, POLE);
}
static void heart(int x, int y, int c) { circf(x + 3, y + 3, 3, c); circf(x + 8, y + 3, 3, c); trif(x, y + 4, x + 11, y + 4, x + 5, y + 10, c); }
static int noTracks = 0;
static void draw_world(void) {
  rectf(0, 0, SW, SH, SNOW);
  rectf(0, 0, EDGE, SH, DEEP); rectf(SW - EDGE, 0, EDGE, SH, DEEP);
  /* ski tracks */
  for (int k = 1; k < trn && !noTracks; k++) {
    int a = (trh - k + NTR) % NTR, b = (trh - k - 1 + NTR) % NTR;
    int ya = cam(trY[a]), yb = cam(trY[b]);
    if (ya < -4 || yb < -4) break;
    line(iround(trx[a]) - 2, ya, iround(trx[b]) - 2, yb, SNOWSH); line(iround(trx[a]) + 2, ya, iround(trx[b]) + 2, yb, SNOWSH);
  }
  /* things further down the slope are drawn last, so they overlap the ones behind */
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < NOBJ; i++) { Obj *o = &ob[i]; if (o->kind == OB_NONE) continue; int y = cam(o->y); if (y < -10 || y > SH + 30) continue;
      int behind = o->y < sy; if (behind != !pass) continue;
      if (o->kind == OB_GATE) draw_gate(o); else if (o->kind == OB_TREE) draw_tree(iround(o->x), y); else draw_rock(iround(o->x), y); }
}
static void game_draw(void) {
  draw_world();
  /* draw the things just in front of the skier again over it, so a tree below the skier covers its skis */
  draw_skier();
  for (int i = 0; i < NOBJ; i++) { Obj *o = &ob[i]; if (o->kind != OB_TREE) continue; int y = cam(o->y); if (y > SKY && y < SKY + 28 && fabs_(o->x - sx) < 16) draw_tree(iround(o->x), y); }
  for (int i = 0; i < 3; i++) heart(6 + i * 15, 6, i < hearts ? HEART : SNOWSH);
  char b[24] = "BEST "; sputi(b, (i32)SV.best, 1); textr(SW - 6, 6, b, SHADE, 1);
  hud_score(NAVY, SNOWSH);
  pops_draw();
}
static void title_draw(void) { noTracks = 1; draw_world(); noTracks = 0; }

#ifdef FR_TEST
static float botWant = 0, botLast = -1e9f, botPlan = 0, botTx = 160, botTy = 0; static int botBusy = 0;
/* a player model: it looks again every 0.15-0.3 s, aims off by up to noise x the gate's half width,
 * turns the wheel at most 2 ticks a frame, and now and then slips a tick */
int frt_bot(float noise) {
  if (endDelay >= 0 || crashT > 0) return 0;
  botPlan -= 1.f / 60;
  if (botPlan <= 0) {
    botPlan = 0.15f + rnd() * 0.15f;
    Obj *g = 0; for (int i = 0; i < NOBJ; i++) { Obj *o = &ob[i]; if (o->kind == OB_GATE && o->state == GS_WAIT && o->y > sy && (!g || o->y < g->y)) g = o; }
    if (!g) return 0;
    if (g->y != botLast) { botLast = g->y; botWant = (rnd() * 2 - 1) * noise * g->w; }
    float tx = g->x + botWant, ty = g->y;
    for (int i = 0; i < NOBJ; i++) { Obj *o = &ob[i]; if (o->kind != OB_TREE && o->kind != OB_ROCK) continue; if (o->y < sy + 4 || o->y > ty) continue;
      float t = (o->y - sy) / (ty - sy), lx = sx + (tx - sx) * t; if (fabs_(lx - o->x) < 16) { tx = o->x + (lx < o->x ? -22 : 22); ty = o->y; } }
    botTx = tx; botTy = ty; botBusy = 1;
  }
  if (!botBusy) return 0;
  float want = atan2_(botTx - sx, maxf(8.f, botTy - sy)) / D2R; want = clampf(want, -HMAX, HMAX);
  int t = iround((want - sh) / HSTEP); t = t > 2 ? 2 : t < -2 ? -2 : t;
  if (rnd() < noise * 0.04f) t += rnd() < 0.5f ? -1 : 1;
  return t;
}
static float slowT = 0;
int frt_check(void) {
  int bad = 0;
  if (scene == SC_PLAY && endDelay < 0) {
    if (!(sx >= 0 && sx <= SW) || sv != sv) bad++;
    if (sv < 8 && crashT <= 0) slowT += 1.f / 60; else slowT = 0;
    if (slowT > 3) { bad++; slowT = 0; }
    int n = 0; for (int i = 0; i < NOBJ; i++) if (ob[i].kind) n++; if (n > NOBJ - 4) bad++;
  }
  return bad;
}
void frt_level(float t) { gates = (int)t; }
void frt_stats(char *out) { sputi(scat(out, "gates "), gates, 0); sputi(scat(out, " missed "), misses, 0); sputi(scat(out, " crashes "), crashes, 0); }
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
  if (pr & (FR_PLAY | FR_CENTER)) { snd(SND_MENU); return *s; }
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
  if (pr & FR_LEFT) r = 0;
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
  if (pr & FR_LEFT) r = 1;
  if (r == 0) start_game(); else if (r == 1) { scene = SC_TITLE; sel = 0; }
}
static void play_tick(u32 pr, int wh, float dt) {
  if (endDelay < 0 && (pr & FR_LEFT)) { scene = SC_PAUSE; sel = 0; snd(SND_MENU); return; }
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
void fr_init(uint32_t seed) { rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; game_new(); }
void fr_wheel(int ticks) { wheelAcc += ticks; }
void fr_tick(uint32_t btn, float dt) {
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
int fr_music(void) { return scene == SC_TITLE ? 1 : scene == SC_OVER ? 0 : 2; }
const uint8_t *fr_framebuffer(void) { return fb; }
void fr_force_full(void) { tilesValid = 0; }
void fr_set_lowfx(int on) { SV.lowfx = (u8)on; }
int fr_dirty_rects(FRRect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int fr_next_sound(void) { return pop_sound(); }
const uint32_t *fr_palette(void) { return PAL; }
const uint16_t *fr_palette565(void) { return PAL565; }
uint8_t *fr_save_data(void) { return (uint8_t *)&SV; }
uint32_t fr_save_size(void) { return sizeof SV; }
int fr_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int fr_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.best > 9999999) SV.best = 9999999; if (SV.best2 > 9999999) SV.best2 = 9999999;   /* a damaged save: keep printed numbers short */
  muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef FR_TEST
int frt_scene(void) { return scene; }
const char *frt_why(void) { return endWhy; }
u32 frt_score(void) { return score; }
u32 frt_stat2(void) { return stat2; }
float frt_time(void) { return playTime; }
int frt_ending(void) { return endDelay >= 0; }
void frt_start(void) { start_game(); }
void frt_scene_set(int s) { scene = s; sel = 0; T = 0; }
void frt_seed(u32 s) { SV.rng = s * 2654435761u | 1; rs = s * 40503u | 1; }
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  ob__p = (void *)(memory + at); at += (sizeof *ob__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  return at;
}
