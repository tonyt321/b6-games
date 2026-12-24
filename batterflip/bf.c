/* Batterflip engine. See bf.h. Plain C99, single file, no libc, no heap.
 * A pancake drops onto a tilted pan and slides down it. Press to stop it, hold a moment for a slightly
 * stronger throw, and let go to flip it onto the floppy stack on the plate held up on the right. */
#include "bf.h"
#ifdef BF_TEST
#include <stdio.h>
#include <stdlib.h>
#endif
#if defined(BF_FREESTANDING)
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
#define DTILE 16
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
      for (int r = 0; r < DTILE; r++, p += SW) for (int q = 0; q < 16; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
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

/* ================= palette ================= */
static const u32 PAL[32] = {
  0x140c0a, 0x3b2416, 0x6b4226, 0xa8743f, 0xf6e2ad, 0xe6a94a, 0xc47a2c, 0x7a3c14,
  0xfff4dc, 0xffffff, 0xd8343c, 0x8e1b2a, 0xf59aa0, 0x2f8f8a, 0x1d5f61, 0xf3b48f,
  0x3d6fc4, 0x9cc8f0, 0x1b2a4e, 0xf5d742, 0xfff08a, 0x4fae4a, 0x2a6b30, 0x7c808c,
  0xc3c7cf, 0x3c404a, 0x585e6c, 0x6e5f53, 0xd98f6c, 0xf08a24, 0xe8e2d4, 0x8f8f96 };
enum { INK, DKBR, BR, TAN, BATTER, GOLD, GOLD2, BURNT, CREAM, WHITE, RED, RED2, PINK, TEAL, TEAL2, SKIN,
  BLUE, SKY, NAVY, YEL, BUTTER, GRN, DGRN, GREY, LGREY, DGREY, STEEL, TAUPE, SKIN2, ORA, PAPER, BG };
static u16 PAL565[32];

/* ================= layout ================= */
#define PANX0 34      /* the pan's cooking surface runs downhill from here... */
#define PANY0 150
#define PANX1 152     /* ...to here, where it ends */
#define PANY1 176
#define PLATEX 238    /* the plate held on the right */
#define PLATEY 178
#define REACH 116     /* a quick tap flips it this far to the right... */
#define REACH_EXTRA 30 /* ...and holding longer adds up to this much more */
#define HOLD_MAX 0.75f
#define FLIGHT 0.7f
#define GRAV 900.f
#define PH 3          /* half the thickness of a pancake */
#define PL 21         /* half the length of a pancake */
#define STEP 6        /* height of one pancake in the stack */
#define FULL 10       /* a full plate gets served */
#define HANG_MAX 15.f /* a pancake sticking out further than this past the one below slides off */
#define MISSW 26
#define TIPPY 14      /* the stack falls over when its average lean passes this */
enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_OVER };
enum { CK_DROP, CK_SLIDE, CK_HOLD, CK_FLIP, CK_WAIT, CK_FALL };

#define MAGIC 0x50414e43u  /* "PANC" */
#define VER 3
typedef struct {
  u32 magic; u16 ver; u8 mute, lowfx;
  u32 best;
  u32 games, flipped;
  u32 rng, playT;
} Save;
static Save SV;
static int dirty = 0;
static void mark_save(void) { dirty = 1; }

/* ================= game state ================= */
static int scene = SC_TITLE, sel = 0, nav = 0, menuAcc = 0;
static float T = 0;
static u32 score; static int newBest, served;
static float stackOff[FULL + 1], stackSet[FULL + 1], stackCurl[FULL + 1], stackFrom[FULL + 1]; static int nstack;  /* offset, how far it has settled (0..1), its bend when it touched down */
static int ck, passed; static float cx, cy, cvx, cvy, cvy0, cang, cspin, ccurl, ct, cx0, cy0, waitT, kick, holdT, endDelay = -1;
typedef struct { float x, y, t; char s[16]; u8 c; } Pop;
static Pop pops[3];
static void pop_text(float x, float y, const char *s, int c) {
  int k = 0; for (int i = 1; i < 3; i++) if (pops[i].t < pops[k].t) k = i;
  Pop *p = &pops[k]; p->x = x; p->y = y; p->t = 0.8f; p->c = (u8)c; int i = 0; for (; s[i] && i < 15; i++) p->s[i] = s[i]; p->s[i] = 0;
}
typedef struct { float x, y, vx, vy, a, va, curl; u8 on; } Fall;
static Fall (*falls__p)[FULL + 2];
#define falls (*falls__p)

static u32 grng(void) { u32 x = SV.rng ? SV.rng : 1; x ^= x << 13; x ^= x >> 17; x ^= x << 5; SV.rng = x; return x; }
static float grnd(void) { return (grng() >> 8) * (1.f / 16777216.f); }
static float surf_y(float x) { return PANY0 + (x - PANX0) * (float)(PANY1 - PANY0) / (PANX1 - PANX0); }
#define SLOPE_DEG 12.4f
static int top_y(int n) { return PLATEY - 3 - PH - n * STEP; }   /* centre height of the n-th pancake in the stack */

/* ================= drawing: plain flat shapes ================= */
/* a pancake: a flat rounded bar, turned by ang degrees */
static void slab(float x, float y, float ang, int hl, int ht, int c) {
  float a = ang * D2R, ux = cos_(a), uy = sin_(a), nx = -uy, ny = ux;
  int x0 = iround(x - ux * hl + nx * ht), y0 = iround(y - uy * hl + ny * ht), x1 = iround(x + ux * hl + nx * ht), y1 = iround(y + uy * hl + ny * ht);
  int x2 = iround(x + ux * hl - nx * ht), y2 = iround(y + uy * hl - ny * ht), x3 = iround(x - ux * hl - nx * ht), y3 = iround(y - uy * hl - ny * ht);
  trif(x0, y0, x1, y1, x2, y2, c); trif(x0, y0, x2, y2, x3, y3, c);
  circf(iround(x - ux * hl), iround(y - uy * hl), ht, c); circf(iround(x + ux * hl), iround(y + uy * hl), ht, c);
}
/* a pancake is a floppy strip: ang turns it, dl and dr bend its left and right ends (positive = down, in its own frame) */
static void bendy(float x, float y, float ang, float dl, float dr) {
  float a = ang * D2R, ux = cos_(a), uy = sin_(a), nx = -uy, ny = ux;
  int px[2 * PL + 1], py[2 * PL + 1];
  for (int i = -PL; i <= PL; i++) {
    float t = (float)(i < 0 ? -i : i) / PL, bend = t > 0.3f ? (t - 0.3f) / 0.7f : 0, d = (i < 0 ? dl : dr) * bend * bend;
    px[i + PL] = iround(x + ux * i + nx * d); py[i + PL] = iround(y + uy * i + ny * d);
  }
  for (int k = 0; k <= 2 * PL; k++) circf(px[k], py[k], PH, BURNT);
  for (int k = 0; k <= 2 * PL; k++) circf(px[k], py[k], PH - 1, GOLD2);
  for (int k = 3; k <= 2 * PL - 3; k++) pset(px[k] - iround(nx), py[k] - iround(ny), GOLD);
}
static void pancake(float x, float y, float ang) { bendy(x, y, ang, 1.5f, 1.5f); }
static void draw_cook(void) {
  /* the cook in the background: one flat colour, like a shadow */
  int c = TAUPE;
  rectf(50, 30, 28, 14, c); circf(54, 28, 7, c); circf(64, 24, 8, c); circf(74, 28, 7, c);   /* hat */
  circf(64, 54, 14, c);                                                                   /* head */
  ellf(64, 96, 34, 26, c); rectf(30, 96, 69, 44, c);                                      /* shoulders and body */
}
static void draw_pan(int k) {
  int dy = -k;
  /* handle from the left edge */
  for (int i = 0; i < 6; i++) line(0, 136 + i + dy, PANX0 - 2, 146 + i + dy, i < 2 ? TAN : BR);
  /* the pan: a dark slab under the cooking surface */
  trif(PANX0 - 4, PANY0 - 2 + dy, PANX1 + 2, PANY1 - 2 + dy, PANX1 - 2, PANY1 + 8 + dy, DGREY);
  trif(PANX0 - 4, PANY0 - 2 + dy, PANX1 - 2, PANY1 + 8 + dy, PANX0, PANY0 + 8 + dy, DGREY);
  line(PANX0 - 4, PANY0 - 2 + dy, PANX1 + 2, PANY1 - 2 + dy, STEEL);
  line(PANX0, PANY0 + 8 + dy, PANX1 - 2, PANY1 + 8 + dy, INK);
}
static void draw_hand(void) {
  int x = PLATEX;
  /* arm and hand from the lower right, holding the plate up from below */
  trif(x + 10, PLATEY + 10, SW, PLATEY + 20, SW, PLATEY + 42, SKIN);
  trif(x + 10, PLATEY + 10, SW, PLATEY + 42, x + 18, PLATEY + 30, SKIN);
  ellf(x + 4, PLATEY + 14, 14, 8, SKIN);
  thick(x - 6, PLATEY + 12, x - 12, PLATEY + 2, SKIN); thick(x - 7, PLATEY + 12, x - 13, PLATEY + 3, SKIN);   /* thumb */
  line(x - 2, PLATEY + 18, x + 12, PLATEY + 20, SKIN2);
  /* the plate: a flat wooden board */
  rectf(x - 26, PLATEY, 53, 5, BR); circf(x - 26, PLATEY + 2, 2, BR); circf(x + 26, PLATEY + 2, 2, BR); hline(x - 26, x + 26, PLATEY, TAN);
}
static float lean(void) { float m = 0; for (int i = 0; i < nstack; i++) m += stackOff[i]; return nstack ? m / nstack : 0; }
/* a pancake lying on something from sl to sr: it rests flat where it is held up and hangs down past the edges,
 * more the further it sticks out. e (0..1) blends from the gentle bend it had in the air to that drape. */
static void drape(float x, float y, float sl, float sr, float curl, float e) {
  int px[2 * PL + 1], py[2 * PL + 1];
  for (int i = -PL; i <= PL; i++) {
    float xx = x + i, over = xx < sl ? sl - xx : xx > sr ? xx - sr : 0;
    float hang = over * 0.35f + over * over * 0.05f; if (hang > 12) hang = 12;
    float t = (float)(i < 0 ? -i : i) / PL, air = t > 0.3f ? curl * ((t - 0.3f) / 0.7f) * ((t - 0.3f) / 0.7f) : 0;
    px[i + PL] = iround(xx - (i < 0 ? -1 : 1) * hang * 0.25f); py[i + PL] = iround(y + air + (hang - air) * e);
  }
  for (int k = 0; k <= 2 * PL; k++) circf(px[k], py[k], PH, BURNT);
  for (int k = 0; k <= 2 * PL; k++) circf(px[k], py[k], PH - 1, GOLD2);
  for (int k = 3; k <= 2 * PL - 3; k++) pset(px[k], py[k] - 1, GOLD);
}
static void draw_stack(void) {
  /* a stack that leans close to tipping sways, more at the top, so you can see it is time to straighten it */
  float ln = fabs_(lean()), sway = ln > TIPPY * 0.6f ? sin_(T * 9.f) * (ln - TIPPY * 0.6f) * 0.6f : 0;
  for (int i = 0; i < nstack; i++) {
    float sw = sway * (float)(i + 1) / (nstack ? nstack : 1);
    float e = 1 - (1 - stackSet[i]) * (1 - stackSet[i]);
    float x = PLATEX + stackFrom[i] + (stackOff[i] - stackFrom[i]) * e + sw;
    float below = PLATEX + (i ? stackOff[i - 1] : 0), half = i ? PL - 2 : 26;
    drape(x, (float)top_y(i), below - half, below + half, stackCurl[i], e);
  }
}
static void draw_score(void) {
  char b[16] = ""; sputi(b, (i32)score, 1);
  textc(162, 18, b, DGREY, 3, 0); textc(160, 16, b, WHITE, 3, 0);
  char c[24] = "BEST "; sputi(c, (i32)SV.best, 1); text(6, 4, c, LGREY, 1);
}
static void draw_scene(void) {
  rectf(0, 0, SW, SH, BG);
  draw_cook();
  draw_hand();
  draw_stack();
  draw_pan((int)kick);
}

/* ================= play ================= */
static void next_pancake(void) { ck = CK_DROP; cx = 40 + grnd() * 40; cy = -12; cvy = 60; cvx = 0; cang = SLOPE_DEG * 0.5f + (grnd() - 0.5f) * 30; }
static void new_game(void) {
  score = 0; newBest = 0; served = 0; nstack = 0; endDelay = -1; kick = 0;
  for (int i = 0; i < FULL + 2; i++) falls[i].on = 0; for (int i = 0; i < 3; i++) pops[i].t = 0;
  next_pancake(); SV.games++; mark_save();
}
static void fall(float x, float y, float vx, float vy, float a, float va, float curl) {
  for (int i = 0; i < FULL + 2; i++) if (!falls[i].on) { Fall *f = &falls[i]; f->x = x; f->y = y; f->vx = vx; f->vy = vy; f->a = a; f->va = va; f->curl = curl; f->on = 1; return; }
}
static const char *endWhy = "";
static void game_over(const char *why) {
  endWhy = why;
  snd(BSND_SPLAT); pop_text(PLATEX - 40, 90, why, RED); endDelay = 1.2f;
}
static float slide_acc(void) { float a = 70.f + score * 3.f; return a > 260.f ? 260.f : a; }
/* the pancake has come down on the top of the stack, rel pixels off its centre */
static void land_on_stack(float rel) {
  float below = nstack ? stackOff[nstack - 1] : 0, yt = (float)top_y(nstack);
  int perfect = fabs_(rel) <= 3.f;
  /* pancakes are floppy: one that lands off centre flops a bit further that way, and none lands quite straight */
  float off = below + (perfect ? (grnd() - 0.5f) * 1.f : rel * 1.2f + (grnd() - 0.5f) * 2.f);
  float hang = off - below, side = hang > 0 ? 1.f : -1.f;
  if (fabs_(hang) > HANG_MAX) {
    /* too much of it is hanging over the edge: it folds over that side and slides off */
    ck = CK_FALL; cx = PLATEX + off; cy = yt; cang = 0; cvx = side * 70; cvy = -30; cspin = side * 260; ccurl = 6;
    game_over("IT SLID OFF!"); return;
  }
  stackOff[nstack] = off; stackFrom[nstack] = below + rel; stackSet[nstack] = 0; stackCurl[nstack] = ccurl; nstack++;
  float mean = lean();
  if (nstack >= 2 && fabs_(mean) > TIPPY) {
    /* the stack leans too far: it topples, the top ones furthest */
    float sd = mean > 0 ? 1.f : -1.f;
    for (int i = 0; i < nstack; i++) fall(PLATEX + stackOff[i], (float)top_y(i), sd * (40 + i * 16.f), -10.f - i * 12, 0, sd * (90 + i * 30.f), 4);
    nstack = 0; ck = CK_WAIT; waitT = 99; game_over("IT TIPPED OVER!"); return;
  }
  score += perfect ? 2u : 1u;
  if (perfect) { pop_text(PLATEX, top_y(nstack) - 14, "PERFECT +2", BUTTER); snd(BSND_PERFECT); } else snd(BSND_CATCH);
  ck = CK_WAIT; waitT = 0.3f;
}
static void play_update(u32 pr, u32 btn, float dt) {
  if (pr & BF_LEFT) { scene = SC_PAUSE; sel = 0; snd(BSND_MENU); return; }
  if (kick > 0) kick = maxf(0, kick - dt * 30);
  for (int i = 0; i < nstack; i++) if (stackSet[i] < 1) stackSet[i] = minf(1, stackSet[i] + dt / 0.07f);
  for (int i = 0; i < 3; i++) if (pops[i].t > 0) { pops[i].t -= dt; pops[i].y -= dt * 20; }
  for (int i = 0; i < FULL + 2; i++) { Fall *f = &falls[i]; if (!f->on) continue; f->x += f->vx * dt; f->y += f->vy * dt; f->vy += GRAV * dt; f->a += f->va * dt; if (f->y > SH + 30) f->on = 0; }
  if (endDelay >= 0) {
    if (ck == CK_FALL) { cx += cvx * dt; cy += cvy * dt; cvy += GRAV * dt; cang += cspin * dt; }
    endDelay -= dt;
    if (endDelay < 0) { if (score > SV.best) { SV.best = score; newBest = 1; snd(BSND_WIN); } else snd(BSND_LOSE); mark_save(); scene = SC_OVER; sel = 0; T = 0; }
    return;
  }
  switch (ck) {
    case CK_DROP:   /* falls from the top onto the pan */
      cy += cvy * dt; cvy += GRAV * 0.6f * dt; cang += (SLOPE_DEG - cang) * minf(1, dt * 4);
      if (cy >= surf_y(cx) - PH) { cy = surf_y(cx) - PH; cang = SLOPE_DEG; ck = CK_SLIDE; cvx = 8; snd(BSND_POUR); }
      break;
    case CK_SLIDE:  /* slides downhill along the pan; press to flip it */
      cvx += slide_acc() * dt; cx += cvx * dt; cy = surf_y(cx) - PH - kick;
      if (pr & (BF_PLAY | BF_CENTER)) { ck = CK_HOLD; holdT = 0; }   /* pressing stops it; letting go flips it */
      else if (cx > PANX1 + 4) { ck = CK_FALL; cvy = 0; cspin = 120; ccurl = 1.5f; game_over("IT SLID OFF THE PAN!"); }
      break;
    case CK_HOLD: {
      holdT += dt; float h = minf(holdT, HOLD_MAX); kick = -h * 8.f; cy = surf_y(cx) - PH - kick;
      if (!(btn & (BF_PLAY | BF_CENTER)) || holdT > 2.f) {
        cx0 = cx; cy0 = surf_y(cx) - PH; float yt = (float)top_y(nstack), reach = REACH + REACH_EXTRA * h / HOLD_MAX;
        cvx = reach / FLIGHT; cvy0 = (yt - cy0 - 0.5f * GRAV * FLIGHT * FLIGHT) / FLIGHT; ct = 0; ck = CK_FLIP; passed = 0; kick = 4; SV.flipped++; snd(BSND_TOSS);
      }
      break; }
    case CK_FLIP: { /* the flip: an exact arc, so it always lands where the press and the hold say */
      ct += dt; cx = cx0 + cvx * ct; cy = cy0 + cvy0 * ct + 0.5f * GRAV * ct * ct; cvy = cvy0 + GRAV * ct;
      cang = SLOPE_DEG + (360.f - SLOPE_DEG) * minf(1, ct / FLIGHT);
      ccurl = 1.5f + 1.0f * sin_(ct * 9.f);           /* a floppy thing in the air: its ends hang and wobble a little */
      float yt = (float)top_y(nstack);
      if (!passed && cvy > 0 && cy >= yt) {
        float tl = (-cvy0 + sqrt_(cvy0 * cvy0 + 2 * GRAV * (yt - cy0))) / GRAV, lx = cx0 + cvx * tl;
        float rel = lx - (PLATEX + (nstack ? stackOff[nstack - 1] : 0));
        if (fabs_(rel) <= MISSW) { cx = lx; cy = yt; cang = 0; land_on_stack(rel); }
        else passed = 1;                                 /* missed the stack: it keeps falling */
      }
      if (ck == CK_FLIP && passed && cy > PLATEY + 30) { ck = CK_FALL; cvy = maxf(cvy, 0); cspin = cvx > 0 ? 200 : -200; game_over("MISSED THE PLATE!"); }
      break; }
    case CK_WAIT: waitT -= dt;
      if (waitT <= 0) {
        if (nstack >= FULL) { score += 5; served++; nstack = 0; pop_text(PLATEX, 60, "FULL PLATE +5", WHITE); snd(BSND_SERVE); waitT = 0.35f; }
        else next_pancake();
      }
      break;
    case CK_FALL: break;
  }
}
static void draw_play(void) {
  draw_scene();
  if (ck == CK_DROP) bendy(cx, cy, cang, -1.5f, -1.5f);
  else if (ck == CK_SLIDE || ck == CK_HOLD) pancake(cx, cy, cang);
  else if (ck == CK_FLIP || ck == CK_FALL) bendy(cx, cy, cang, ccurl, ccurl);
  for (int i = 0; i < FULL + 2; i++) if (falls[i].on) bendy(falls[i].x, falls[i].y, falls[i].a, falls[i].curl, falls[i].curl);
  for (int i = 0; i < 3; i++) if (pops[i].t > 0) textc((int)pops[i].x, (int)pops[i].y, pops[i].s, pops[i].c, 1, 1);
  draw_score();
}

/* ================= menus ================= */
static void panel(int x, int y, int w, int h) { rectf(x + 3, y + 3, w, h, DGREY); rectf(x, y, w, h, WHITE); recto(x, y, w, h, DGREY); }
static int menu_list(int x, int y, const char **items, int n, int *s, u32 pr) {
  if (nav) { *s = (*s + n + (nav > 0 ? 1 : -1)) % n; snd(BSND_MENU); }
  int mw = 0; for (int j = 0; j < n; j++) mw = maxi(mw, tw(items[j], 1));
  for (int i = 0; i < n; i++) {
    int on = i == *s;
    if (on) { rectf(x - 4, y + i * 18 - 3, mw + 9, 16, GOLD2); trif(x - 12, y + i * 18, x - 12, y + i * 18 + 8, x - 7, y + i * 18 + 4, GOLD2); }
    text(x, y + i * 18, items[i], on ? WHITE : DGREY, 1);
  }
  if (pr & (BF_PLAY | BF_CENTER)) { snd(BSND_MENU); return *s; }
  return -1;
}
static void scene_title(u32 pr) {
  int keep = nstack; nstack = 5; for (int i = 0; i < 5; i++) { stackOff[i] = stackFrom[i] = (float)((i * 7) % 5 - 2) * 2; stackSet[i] = 1; stackCurl[i] = 0; }
  draw_scene(); nstack = keep;
  pancake(110, surf_y(110) - PH, SLOPE_DEG);
  textc(162, 18, "BATTERFLIP", DGREY, 3, 0); textc(160, 16, "BATTERFLIP", WHITE, 3, 0);
  textc(160, 54, "PRESS TO STOP IT, LET GO TO FLIP", WHITE, 1, 0);
  panel(118, 76, 112, 48);
  const char *it[2] = { "PLAY", SV.mute ? "SOUND: OFF" : "SOUND: ON" };
  int r = menu_list(138, 86, it, 2, &sel, pr);
  char b[32] = "BEST "; sputi(b, (i32)SV.best, 1); textc(174, 134, b, WHITE, 1, 0);
  if (r == 0) { new_game(); scene = SC_PLAY; }
  else if (r == 1) { SV.mute ^= 1; muted = SV.mute; mark_save(); }
}
static void scene_pause(u32 pr) {
  draw_play();
  panel(96, 64, 128, 74);
  textc(160, 72, "PAUSED", DGREY, 1, 0);
  const char *it[3] = { "RESUME", "START AGAIN", "QUIT" };
  int r = menu_list(120, 88, it, 3, &sel, pr);
  if (pr & BF_LEFT) r = 0;
  if (r == 0) scene = SC_PLAY; else if (r == 1) { new_game(); scene = SC_PLAY; } else if (r == 2) { scene = SC_TITLE; sel = 0; }
}
static void scene_over(u32 pr) {
  draw_play();
  panel(80, 52, 160, 104);
  textc(160, 60, "GAME OVER", DGREY, 2, 0);
  char b[32] = "SCORE "; sputi(b, (i32)score, 1); textc(160, 88, b, INK, 1, 0);
  if (newBest) textc(160, 102, "NEW BEST!", ((int)(T * 4) & 1) ? ORA : RED, 1, 0);
  else { b[0] = 0; scat(b, "BEST "); sputi(b, (i32)SV.best, 1); textc(160, 102, b, DGREY, 1, 0); }
  const char *it[2] = { "PLAY AGAIN", "TITLE" };
  int r = menu_list(120, 120, it, 2, &sel, pr);
  if (pr & BF_LEFT) r = 1;
  if (r == 0) { new_game(); scene = SC_PLAY; } else if (r == 1) { scene = SC_TITLE; sel = 0; }
}

/* ================= API ================= */
static u32 prevBtn = 0; static int wheelAcc = 0; static float secAcc = 0;
static void fresh_save(void) { memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.rng = 0x2468ace1u; }
void bf_init(uint32_t seed) { rs = seed | 1u; fresh_save(); SV.rng = seed * 2654435761u | 1u; make565(PAL, PAL565); scene = SC_TITLE; sel = 0; }
void bf_wheel(int ticks) { wheelAcc += ticks; }
void bf_tick(uint32_t btn, float dt) {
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
  if (scene != sc0 && scene == SC_TITLE) { u32 keep = prevBtn; bf_tick(0, 0); prevBtn = keep; }
}
int bf_music(void) { return scene == SC_TITLE ? 1 : scene == SC_OVER ? 0 : 2; }
const uint8_t *bf_framebuffer(void) { return fb; }
void bf_force_full(void) { tilesValid = 0; }
void bf_set_lowfx(int on) { SV.lowfx = (u8)on; }
int bf_dirty_rects(BfRect *out, int max) { return dirty_rects_((Rect_ *)out, max); }
int bf_next_sound(void) { return pop_sound(); }
const uint32_t *bf_palette(void) { return PAL; }
const uint16_t *bf_palette565(void) { return PAL565; }
uint8_t *bf_save_data(void) { return (uint8_t *)&SV; }
uint32_t bf_save_size(void) { return sizeof SV; }
int bf_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int bf_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  if (SV.best > 9999999) SV.best = 9999999;   /* a damaged save: keep printed numbers short */
  muted = SV.mute ? 1 : 0; SV.mute = (u8)muted;
  scene = SC_TITLE; sel = 0; return 1;
}

/* ================= desktop test hooks ================= */
#ifdef BF_TEST
int bft_scene(void) { return scene; }
const char *bft_why(void) { return endWhy; }
int bft_frozen_check(void) { return ck; }
float bft_maxhang(void) { float m = 0; for (int i = 0; i < nstack; i++) { float h = fabs_(stackOff[i] - (i ? stackOff[i - 1] : 0)); if (h > m) m = h; } return m; }
int bft_state(void) { return ck; }
int bft_stack(void) { return nstack; }
u32 bft_score(void) { return score; }
void bft_start(void) { new_game(); scene = SC_PLAY; }
void bft_scene_set(int s) { scene = s; sel = 0; T = 0; }
void bft_seed(u32 s) { SV.rng = s | 1; rs = s | 1; }
void bft_setscore(u32 s) { score = s; }
/* autopilot: presses when the pancake is close to the spot that lands it on the stack, give or take `err` pixels */
static float botErr = 2, botWant = 0, botHold = 0.2f; static int botArmed = 0;
float bft_bot_hold(void) { return botHold; }
void bft_noise(float e) { botErr = e; }
int bft_bot(void) {
  if (scene != SC_PLAY || ck != CK_SLIDE || endDelay >= 0) { botArmed = 0; return 0; }
  if (!botArmed) botHold = 0.1f + rnd() * 0.4f;
  if (!botArmed) { botWant = (rnd() * 2 - 1) * botErr; botArmed = 1; }
  float top = nstack ? stackOff[nstack - 1] : 0, fix = clampf(-lean() * 1.5f, -7.f, 7.f);   /* aims a little to the other side when the stack leans */
  float target = PLATEX + top + fix - (REACH + REACH_EXTRA * botHold / HOLD_MAX) + botWant;
  float nx = cx + (cvx + slide_acc() / 60) / 60;   /* where it will be when the press is read */
  if (nx >= target) { botArmed = 0; return 1; }
  return 0;
}
#endif

/* B6: large zeroed arrays live in the app work memory (tools/port.py). */
unsigned b6_bind(unsigned char *memory)
{
  unsigned at = 0;
  falls__p = (void *)(memory + at); at += (sizeof *falls__p + 15) & ~15u;
  MED__p = (void *)(memory + at); at += (sizeof *MED__p + 15) & ~15u;
  tileHash__p = (void *)(memory + at); at += (sizeof *tileHash__p + 15) & ~15u;
  fb__p = (void *)(memory + at); at += (sizeof *fb__p + 15) & ~15u;
  return at;
}
