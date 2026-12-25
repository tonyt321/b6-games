/* Linesong engine. See ls.h. All numbers a designer would change are rows in ls_tables.h.
 * X("...") marks text: the B6 build moves it into data.bin with the tables. */
#include <stddef.h>
#ifdef ARDUINO_ARCH_ESP32
#include "sdkconfig.h"
#if !defined(CONFIG_IDF_TARGET_ESP32S3) && !defined(CONFIG_IDF_TARGET_ESP32P4)
#define LS_SMALL /* saves 64 KB: the scenery is drawn every frame instead of kept */
#endif
#endif
#include "ls.h"
#include "ls_data.h"
#ifdef LS_B6
#define LS_NAMES_ONLY
#endif
#include "ls_tables.h"
#ifdef __riscv
#pragma GCC optimize("no-jump-tables", "no-move-loop-invariants", "no-caller-saves") /* smaller */
#endif
#ifndef X
#define X(s) s
#endif
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
#ifdef LS_FREESTANDING
void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#endif
#define SW 320
#define SH 240

enum { TK_ROD, TK_REEL, TK_LINE, TK_LURE, TK_GAD, TK_BOAT, NTK };
/* ================= save ================= */
#define MAGIC 0x474e534cu  /* "LSNG" */
#define VER 1
enum { O_MUTE = 1, O_COACH = 2, O_GAUGE = 4, O_CALL = 8, O_LOWFX = 16 };
enum { G_THERMO, G_BARB, G_STONE, G_BARO, G_NET, G_LAMP, G_GLASS, G_SOUND, G_LUCK, G_BELT, G_WIRE, G_STAR };
enum { FL_SHINY = 1, FL_PRISM = 2, FL_CALLED = 4 };
typedef struct {
  u32 magic; u16 ver; u8 opt, loc; u32 coin, clock, rng, own[6]; /* own: bits for rods, reels, lines, lures, gadgets, boats */
  u8 load[NCLASS][3]; u8 bait[NSTYLE]; u8 wx, wxn; u16 wxt; u8 chain, chsp, osp, oneed, ohave, help; u16 oday, tips; u32 opay;
  u32 caught, lost, reads, moves, earned, secs;
  struct { u16 n; u8 best, fl; } f[80];
} Save;

/* ================= memory ================= */
#define TW_ 16
#define TH_ 8
#define TCX (SW / TW_)
#define TCY (SH / TH_)
typedef struct { u32 pal[64]; u16 p565[64]; u8 med[65][10]; u8 hill[2][SW]; u32 tile[TCX * TCY]; u8 fb[SW * SH];
#ifndef LS_SMALL
  u8 bg[SW * 200]; u32 bgkey; /* the still part of the picture, kept so each frame only draws what moves */
#endif
} Mem; /* small things first: shorter code */
#ifdef LS_B6
static Mem *mp; static const Data *gp;
#define M (*mp)
#define GD (*gp)
#else
static Mem M;
#define GD GD_
#endif
#define fb M.fb
static Save SV;
#define NI __attribute__((noinline))
static NI const Fish *FI(int i) { return &GD.fish[i]; }
static NI const Water *wt(void) { return &GD.water[SV.loc]; }
#define WT wt()

/* ================= small helpers ================= */
static int mini(int a, int b) { return a < b ? a : b; }
static int maxi(int a, int b) { return a > b ? a : b; }
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int absi(int v) { return v < 0 ? -v : v; }
static u32 rs = 1;
static u32 ru(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static int rn(int n) { return (int)((ru() >> 4) % (u32)n); }
static u32 hsh(u32 a, u32 b) { u32 h = a * 374761393u + b * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
/* a: 0..255 is one turn; result -127..127 */
static int isin(int a) { a &= 255; int s = a & 128; a &= 127; if (a > 64) a = 128 - a; int v = GD.sinq[a]; return s ? -v : v; }
static int isqrt(int v) { int r = 0, b = 1 << 20; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
static int lerp(int a, int b, int t) { return a + (b - a) * t / 256; }

/* text building */
static char LB_[48], RB_[24], XB_[96]; static char *bp;
static void bo(char *b) { bp = b; *bp = 0; }
static void bs(const char *s) { while (*s && *s != '|') *bp++ = *s++; *bp = 0; }
/* the n-th choice of "a|b|c" */
static const char *ch(const char *s, int n) { while (n > 0) if (*s++ == '|') n--; return s; }
static void bn(int v) {
  char t[12]; int n = 0; if (v < 0) { *bp++ = '-'; v = -v; }
  u32 u = (u32)v; do { if (n == 3 || n == 7) t[n++] = ','; t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
  while (n) *bp++ = t[--n]; *bp = 0;
}
static void fm(const char *f, ...) { /* %d number, %s text, %w weight in tenths of a pound */
  __builtin_va_list a; __builtin_va_start(a, f);
  for (; *f; f++) { if (*f != '%') { *bp++ = *f; continue; } f++; if (*f == 's') bs(__builtin_va_arg(a, const char *)); else { int v = __builtin_va_arg(a, int); if (*f == 'd') bn(v); else { bn(v / 10); if (v < 1000) { *bp++ = '.'; bn(v % 10); } } } }
  *bp = 0; __builtin_va_end(a);
}

/* ================= drawing ================= */
static void px(int x, int y, int c) { if ((unsigned)x < SW && (unsigned)y < SH) fb[y * SW + x] = (u8)c; }
/* fills a run of pixels from a repeating pattern of four, a word at a time */
static void run4(int x0, int x1, int y, u32 w) {
  if ((unsigned)y >= SH) return; if (x0 < 0) x0 = 0; if (x1 > SW - 1) x1 = SW - 1; u8 *p = fb + y * SW;
  while (x0 <= x1 && (x0 & 3)) { p[x0] = (u8)(w >> (x0 & 3) * 8); x0++; }
  while (x0 + 15 <= x1) { u32 *q = (u32 *)(void *)(p + x0); q[0] = w; q[1] = w; q[2] = w; q[3] = w; x0 += 16; }
  while (x0 + 3 <= x1) { *(u32 *)(void *)(p + x0) = w; x0 += 4; }
  while (x0 <= x1) { p[x0] = (u8)(w >> (x0 & 3) * 8); x0++; }
}
static void hl(int x0, int x1, int y, int c) { run4(x0, x1, y, (u32)c * 0x01010101u); }
static void rc(int x, int y, int w, int h, int c) { while (h-- > 0) hl(x, x + w - 1, y++, c); }
static void vl(int x, int y0, int y1, int c) { if ((unsigned)x >= SW) return; if (y0 < 0) y0 = 0; if (y1 > SH - 1) y1 = SH - 1; for (u8 *p = fb + y0 * SW + x; y0 <= y1; y0++, p += SW) *p = (u8)c; }
static void box(int x, int y, int w, int h, int bg, int edge) { rc(x, y, w, h, edge); rc(x + 1, y + 1, w - 2, h - 2, bg); }
static const u8 BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
static void dl(int x0, int x1, int y, int a, int b, int lvl) { /* lvl 0..16: share of b */
  const u8 *q = BAYER + (y & 3) * 4; u32 w = 0; for (int i = 4; i--;) w = w << 8 | (u32)(q[i] < lvl ? b : a);
  run4(x0, x1, y, w);
}
static void ln(int x0, int y0, int x1, int y1, int c, int w) {
  int dx = absi(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -absi(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
  int h = w / 2; if (w > 1) rc(x0 - h, y0 - h, w, w, c);
  for (int n = 0; n < 700; n++) { if (w < 2) px(x0, y0, c); if (x0 == x1 && y0 == y1) break; int f = 2 * e, mx = f >= dy, my = f <= dx; if (mx) { e += dy; x0 += sx; } if (my) { e += dx; y0 += sy; }
    if (w > 1) { if (my) { int y = y0 - h + (sy > 0 ? w - 1 : 0); for (int k = 0; k < w; k++) px(x0 - h + k, y, c); } if (mx) vl(x0 - h + (sx > 0 ? w - 1 : 0), y0 - h, y0 - h + w - 1, c); } } /* only the new edge of the brush */
}
static void el(int cx, int cy, int rx, int ry, int c) { if (ry < 1) { hl(cx - rx, cx + rx, cy, c); return; } for (int y = -ry; y <= ry; y++) { int w = rx * isqrt((ry * ry + ry - y * y) * 64) / (ry * 8 + 4); hl(cx - w, cx + w, cy + y, c); } }
static void ring(int cx, int cy, int rx, int c) { int ry = maxi(1, rx / 3); for (int a = 0; a < 256; a += rx > 12 ? 8 : 16) px(cx + rx * isin(a + 64) / 127, cy + ry * isin(a) / 127, c); }
static void build_font(void) { /* the 3x5 letters, smoothed to 6x10 */
  for (int g = 0; g < 65; g++) { unsigned m = GD.font[g];
    for (int r = 0; r < 5; r++) for (int c = 0; c < 3; c++) {
      #define GP(R, C) ((R) < 0 || (R) > 4 || (C) < 0 || (C) > 2 ? 0 : (m >> (14 - (R) * 3 - (C)) & 1))
      int E = GP(r, c), B = GP(r - 1, c), H = GP(r + 1, c), D = GP(r, c - 1), pF = GP(r, c + 1);
      u8 *o = M.med[g] + r * 2; int s = c * 2;
      if ((D == B && B != pF && D != H) ? D : E) o[0] |= (u8)(1 << s); if ((B == pF && B != D && pF != H) ? pF : E) o[0] |= (u8)(2 << s);
      if ((D == H && D != B && H != pF) ? D : E) o[1] |= (u8)(1 << s); if ((H == pF && D != H && B != pF) ? pF : E) o[1] |= (u8)(2 << s);
    } }
  static const u8 NM[2][10] = { { 0x33,0x33,0x37,0x37,0x3F,0x3B,0x3B,0x33,0x33,0x33 }, { 0x33,0x33,0x3F,0x3F,0x3F,0x33,0x33,0x33,0x33,0x33 } }; /* N and M need more than three columns */
  memcpy(M.med['N' - 32], NM[0], 10); memcpy(M.med['M' - 32], NM[1], 10);
}
static int txs(int x, int y, const char *s, int c, int z) {
  for (; *s && *s != '|'; s++) { int c0 = *s; if (c0 >= 'a') c0 -= 32; c0 -= 32; if ((unsigned)c0 > 64) c0 = 0; const u8 *g = M.med[c0];
    u8 *o = fb + y * SW + x; int in = (unsigned)x < SW - 8 && (unsigned)y < SH - 10;
    for (int r = 0; r < 10; r++, o += SW) for (int k = 0, m = g[r]; m; k++, m >>= 1) if (m & 1) { if (z > 1) rc(x + k * z, y + r * z, z, z, c); else if (in) o[k] = (u8)c; }
    x += 8 * z; }
  return x;
}
static int slen(const char *s) { int n = 0; while (s[n] && s[n] != '|') n++; return n; }
static void tx(int x, int y, const char *s, int c) { txs(x, y, s, c, 1); }
static void txc(int cx, int y, const char *s, int c) { tx(cx - slen(s) * 4 + 1, y, s, c); }
static void txr(int rx, int y, const char *s, int c) { tx(rx - slen(s) * 8 + 2, y, s, c); }
static int txw(int x, int y, const char *s, int c, int max) { /* wrapped; returns the next line's y */
  char l[42];
  while (*s && *s != '|') { int n = slen(s); if (n > max) { n = max; while (n > 1 && s[n] != ' ') n--; } for (int i = 0; i < n; i++) l[i] = s[i]; l[n] = 0; tx(x, y, l, c); y += 12; s += n; while (*s == ' ') s++; }
  return y;
}

/* ================= sound queue ================= */
static u8 sq[16], sh_, st_;
static void snd(int s) { int n = (st_ + 1) & 15; if (n != sh_) { sq[st_] = (u8)s; st_ = (u8)n; } }

/* ================= what is going on ================= */
enum { SC_HOME, SC_MAP, SC_SHOP, SC_ITEMS, SC_TACKLE, SC_BOOK, SC_FISH, SC_SCHOOL, SC_OPT, SC_REST, SC_HELP, SC_PAUSE, SC_PLAY, SC_CALL, SC_CARD };
enum { PS_READY, PS_CAST, PS_FLY, PS_WAIT, PS_FIGHT, PS_NET, PS_LOST };

static u8 scene, prevsc, ps, dirty, valid; static i16 sel, top; static u8 cat, cls, shopsel; static int drawn;
static int clk;            /* milliseconds, for animation */
static int nav, tap, gwheel;
static int Rs;             /* how fast the wheel turns, turns a second x256, smoothed */
static int rang;           /* reel handle */
static char msg[44]; static int msgt;
/* the line and what is on it */
typedef struct {
  int D, X;                /* line out (cm x256), sideways (cm) */
  int dep, t, spawn, len, tD, phase, acc, slack, en, energy, speed, sign, mean, var, still, power, pdir;
} Cast;
typedef struct {
  int on, sp, pct, P, st, H, T, fr, ov, sl, lip, S;
  int mv, ph, pt, pd, si, cv, pm, an, loose, wound, read, reads, moves, br, bp, dir, cg, var, sch, hi;
  int stage, nib, it, q, x, X_;
} Fight;
typedef struct { int tx, ty, ex, ey, sag, hum, tw, boil, wake; } Cues;
static Cast L0; static Fight F0; static Cues C0;
/* Long functions keep these addresses in registers (HOLD_), which makes the B6 code a good deal shorter. */
static Cast *const pL = &L0; static Fight *const pF = &F0; static Cues *const pC = &C0;
#define L (*pL)
#define F (*pF)
#define C (*pC)
#ifdef __riscv
#define HOLD_F Fight *pF = &F0; __asm__("" : "+r"(pF))
#define HOLD_L Cast *pL = &L0; __asm__("" : "+r"(pL))
#define HOLD_C Cues *pC = &C0; __asm__("" : "+r"(pC))
#else
#define HOLD_F
#define HOLD_L
#define HOLD_C
#endif
static int lostk, cval, cnew, crec, cmul, callr, copt[3], cshow, cord;

static void say(const char *s, int ms) { int i = 0; for (; s[i] && s[i] != '|' && i < 43; i++) msg[i] = s[i]; msg[i] = 0; msgt = ms; }
static NI int gad(int g) { return SV.own[4] >> g & 1; }
static NI int opt(int o) { return SV.opt & o; }
static NI const Rod *rod(void) { return &GD.rod[SV.load[WT->cls][0]]; }
static NI const Reel *reel(void) { return &GD.reel[SV.load[WT->cls][1]]; }
static NI const Line *lin(void) { return &GD.line[SV.load[WT->cls][2]]; }
static int hour(void) { return (int)(SV.clock / 60 % 24); }
static NI int tod(void) { int h = hour(); return h < 5 || h >= 21 ? T_NIGHT : h < 8 ? T_DAWN : h < 17 ? T_DAY : T_DUSK; }
static int set_on(int i) {
  const Set *s = &GD.set[i];
  return (s->act == 255 || s->act == rod()->act) && (s->line == 255 || s->line == lin()->type) && (s->reel == 255 || s->reel == reel()->trait);
}
static int water_temp(int dep) {
  const Water *w = WT; int t = w->temp + w->amp * isin((int)(SV.clock / 60 * 256 / (12 * 24)) - 8) / 127;
  t += SV.wx == WX_STORM ? -3 : SV.wx == WX_RAIN ? -2 : SV.wx == WX_CLEAR ? 1 : 0; if (tod() == T_NIGHT) t -= 1;
  return t - w->grad * dep / 100;
}
static int activity(void) {
  int t = tod(), a = t & (T_DAWN | T_DUSK) ? 100 : t == T_DAY ? 68 : gad(G_LAMP) ? 100 : 60;
  if (SV.wxn == WX_STORM && SV.wx != WX_STORM) a += 40;
  a += SV.wx == WX_CLEAR ? -6 : SV.wx == WX_CLOUD ? 10 : SV.wx == WX_RAIN ? 14 : SV.wx == WX_STORM ? -8 : 4;
  return gad(G_SOUND) ? a * 4 / 3 : a;
}
static const u8 RARW[5] = { 120, 60, 24, 0, 22 };
/* how likely a kind is to come, with the bait at this depth */
static int weight(int sp, int dep) {
  const Fish *f = FI(sp); int w = RARW[f->rar] * 16, st = WT->style;
  int tm = f->time & tod(), wx = f->wx >> SV.wx & 1, lu = f->lure >> SV.bait[st] & 1;
  if (f->rar == 4 && !(tm && wx && lu)) return 0;
  if (!tm) w = w * 22 / 100; if (!wx) w = w * 35 / 100; if (!lu) w = w * 25 / 100;
  int d = absi(water_temp(st == ST_TROLL ? 0 : dep) - f->temp) - f->tw; if (d > 0) w = w * maxi(8, 100 - d * 14) / 100;
  if (st == ST_TROLL) { if (!(f->dlo >> L.sign & 1)) w /= 6; }
  else if (dep < f->dlo - 4 || dep > f->dhi + 4) w /= 5;
  if (f->rar >= 2) { if (gad(G_LUCK)) w = w * 3 / 2; if (set_on(2)) w = w * 5 / 4; }
  if (lin()->type != LT_FLUORO && lin()->lb * 16 > f->pull * 6) w = w * 45 / 100;
  return w + 1;
}
static int pick(int dep) {
  int b = SV.loc * 6, t = 0, w[6]; for (int i = 0; i < 6; i++) t += w[i] = weight(b + i, dep);
  t = rn(t); for (int i = 0; i < 6; i++) if ((t -= w[i]) < 0) return b + i;
  return b;
}
static int kinds(void) { int n = 0; for (int i = 0; i < NFISH; i++) n += SV.f[i].n > 0; return n; }
static int has_rod(int c) { for (int i = 0; i < NROD; i++) if (GD.rod[i].cls == c && (SV.own[0] >> i & 1)) return 1; return 0; }
/* 0 open, 1 needs kinds, 2 needs a boat, 3 needs a rod */
static int locked(int w) { const Water *q = &GD.water[w]; return kinds() < q->kinds ? 1 : !(SV.own[5] >> q->boat & 1) ? 2 : !has_rod(q->cls) ? 3 : 0; }

/* ================= sky, land and water ================= */
static void set_palette(void) {
  static const u32 TINT[6] = { 0, 0x6a7888, 0x56687c, 0x343c4c, 0xc4ccd2, 0x8098a8 }; static const u8 TA[6] = { 0, 70, 96, 140, 120, 36 };
  int h = (int)(SV.clock / 15 % 96), a = 0; u32 tc = 0x0a1236;
  if (h < 18 || h >= 86) a = 165; else if (h < 24) { a = 60; tc = 0xe88a78; } else if (h < 32) { a = (32 - h) * 7; tc = 0xffc0a0; } else if (h >= 80) { a = 120; tc = 0x4a2c60; } else if (h >= 68) { a = (h - 66) * 7; tc = 0xf07840; }
  for (int i = 0; i < 64; i++) {
    u32 c = i < 48 ? GD.pal[i] : i < 63 ? WT->pal[i - 48] : 0;
    if (i >= 48 && i < 62) for (int k = 0; k < 2; k++) { u32 t = k ? tc : TINT[SV.wx], o = 0; int q = k ? a : TA[SV.wx]; if (i > 58) q = q * 2 / 3;
      for (int s = 0; s < 24; s += 8) o |= (u32)lerp((int)(c >> s & 255), (int)(t >> s & 255), q) << s; c = o; }
    if (M.pal[i] != c) { M.pal[i] = c; M.p565[i] = (u16)((c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x1F)); valid = 0; }
  }
}
#define HZ 72
static int noise(int x, int step, u32 seed) { u32 i = (u32)(x / step); int f = x % step * 256 / step; return lerp((int)(hsh(i, seed) & 255), (int)(hsh(i + 1, seed) & 255), f); }
static void arrive(void) { /* the skylines only change when you travel */
  for (int k = 0; k < 2; k++) { const u8 *q = WT->land + k * 4; for (int x = 0; x < SW; x++) { int h = q[0] + q[1] * noise(x, q[2] + 1, (u32)(SV.loc * 7 + k)) / 255; if (q[3]) { int w = q[3] * 2 - 1, d = absi(x % w - q[3] + 1); h += (q[3] - d) * (int)(4 + (hsh((u32)(x / w), 9) & 7)) / 4; } M.hill[k][x] = (u8)mini(h, 60); } }
  set_palette();
}
static void scenery(void) {
  int s = WT->style, wx = SV.wx, y, nt = tod() == T_NIGHT;
  for (y = 16; y < HZ; y++) { int t = (y - 16) * 48 / (HZ - 16); dl(0, SW - 1, y, SK0 + (t >> 4), SK0 + mini(3, (t >> 4) + 1), t & 15); }
  if (wx == WX_CLEAR || wx == WX_WIND) {
    if (nt) { for (int i = 0; i < 26; i++) px((int)(hsh((u32)i, 1) % 320), 18 + (int)(hsh((u32)i, 2) % 40), i & 3 ? PALE : WHITE); el(64, 34, 9, 9, CREAM); el(68, 32, 8, 8, SK0); }
    else { int h = clampi((int)(SV.clock % 1440) - 300, 0, 960), sx = 20 + h * 280 / 960, sy = 62 - isin(h * 128 / 960) * 38 / 127; el(sx, sy, 9, 9, SUNC); }
  }
  if (wx != WX_CLEAR) for (int i = 0; i < 6; i++) { int cx = (int)(hsh((u32)i, SV.loc + 5u) % 340), cy = 22 + i * 4 % 20, r = 16 + i * 5 % 14, c = wx >= WX_RAIN && wx <= WX_STORM ? GREY : PALE; el(cx, cy, r, 5, c); el(cx + r / 3, cy - 4, r / 2, 5, c); }
  for (int x = 0; x < SW; x++) { int a = M.hill[0][x], b = M.hill[1][x]; if (a > b) vl(x, HZ - a, HZ - 1 - b, FAR_); if (b) vl(x, HZ - b, HZ - 1, NEAR_); }
  if (wx == WX_FOG) for (y = 40; y < HZ + 24; y++) dl(0, SW - 1, y, y < HZ ? FAR_ : WA0, SK3, 9);
  for (y = wx == WX_FOG ? HZ + 24 : HZ; y < 216; y++) { int t = (y - HZ) * 48 / (216 - HZ); dl(0, SW - 1, y, WA0 + (t >> 4), WA0 + mini(3, (t >> 4) + 1), t & 15); }
  if (s == ST_ICE) { for (int i = 0; i < 14; i++) { int x = (int)(hsh((u32)i, 3) % 320); y = HZ + 6 + (int)(hsh((u32)i, 4) % 130); ln(x, y, x + 10 + i * 3 % 25, y + 1 + i % 3, WA2, 1); } }
  else for (int i = 0; i < 46; i++) { u32 h = hsh((u32)i, SV.loc + 40u); int d = (int)(h >> 8 & 127); y = HZ + 2 + d * d / 120; int w = 3 + d / 9 + (wx == WX_WIND || wx == WX_STORM ? 5 : 0); hl((int)(h % 320), (int)(h % 320) + w, y, i % 5 ? WA0 : WGL); }
  if (SV.loc == 3 || SV.loc == 0) for (int i = 0; i < 9; i++) { int x = 6 + i * 37 % 90, v = 100 + i * 23 % 70; if (i & 1) { vl(x, v - 22, v, NEAR_); vl(x + 1, v - 26, v - 20, BROWN); } else { el(x, v, 9, 3, NEAR_); hl(x - 5, x + 4, v - 2, LGREEN); } }
  if (SV.loc == 6) for (int i = 0; i < 10; i++) { int x = i * 9; ln(x, 74, x + 14 + i % 3 * 6, 98 + i % 4 * 5, BROWN, 2); }
  if (WT->fg == 5 && s == ST_BOTTOM && SV.loc == 11) for (int i = 0; i < 7; i++) px(20 + i * 43, 90 + i * 29 % 60, GLOW);
}
/* what you stand on */
static void footing(void) {
  int g = WT->fg;
  if (g == 0) { rc(0, 206, SW, 10, FG1); hl(0, SW - 1, 206, FG2); for (int x = 12; x < SW; x += 26) vl(x, 207, 215, FG0); }
  else if (g == 1 || g == 4) { for (int x = 0; x < SW; x++) { int h = 6 + noise(x, 17, 77) * 8 / 255; vl(x, 216 - h, 215, FG1); if (g == 1 && x % 3 == 0) vl(x, 214 - h - (x * 7 % 5), 216 - h, FG2); else px(x, 216 - h, FG2); } }
  else if (g == 3) { rc(0, 212, SW, 4, FG1); }
  else { for (int x = 0; x < SW; x++) { int d = absi(x - 160), y = 214 - d * d / (g == 2 ? 1500 : 3400) + (g == 2 ? 0 : -4); vl(x, y - 5, y - 1, FG2); vl(x, y, 215, FG1); } if (g == 5) for (int x = 20; x < SW; x += 70) vl(x, 190, 206, FG2); }
}

/* everything that stays still; frozen water has its hole */
static void backdrop(void) {
#ifndef LS_SMALL
  u32 k = (SV.clock / 15) << 8 | (u32)(SV.loc << 3 | SV.wx); u32 *a = (u32 *)(void *)(fb + 16 * SW), *b = (u32 *)(void *)M.bg, *e = b + SW * 50;
  if (k == M.bgkey) { while (b < e) { a[0] = b[0]; a[1] = b[1]; a[2] = b[2]; a[3] = b[3]; a += 4; b += 4; } return; }
  M.bgkey = k;
#endif
  scenery(); if (WT->style == ST_ICE) { el(132, 174, 58, 24, FG0); el(132, 175, 54, 21, DBLUE); el(132, 178, 48, 16, NAVY); } footing();
#ifndef LS_SMALL
  while (b < e) *b++ = *a++;
#endif
}

/* ================= fish ================= */
static const u8 RAINB[6] = { PINK, PEACH, YELLOW, MINT, CYAN, LILAC };
/* mode: 0 usual colours, 1 shiny, 2 prism, 3 dark shape. dir 1 faces right. */
static void draw_fish(int cx, int cy, int sp, int len, int dir, int mode) {
  const Fish *f = FI(sp); const Body *b = &GD.body[f->body]; const u8 *cc = mode == 1 ? f->s : f->c;
  int bl = len * 82 / 100, x0 = cx + dir * len / 2; if (bl < 6) bl = 6;
  #define FX(i) (x0 - dir * (i))
  for (int k = 0; k < 4; k++) { const i8 *q = b->fin[k]; int n = q[1] * len / 100, hh = q[2] * len / 100, up = q[0] >= 0 && !(f->body == B_SQUID && k), s = absi(q[0]) * len / 100; if (!n) continue;
    int c = mode == 3 ? INK : mode == 2 ? RAINB[(clk / 160 + k) % 6] : cc[0]; if (f->body == B_FLAT) c = mode == 3 ? INK : cc[1];
    for (int i = 0; i < n; i++) { int t = i * 256 / n, h = q[3] ? (t < 80 ? hh * t / 80 : hh * (256 - t) / 176 + 1) : hh; int bi = (s + i) * 11 / bl; int r = (up ? b->top : b->bot)[mini(bi, 11)] * len / 100; int xx = FX(s + i + (q[3] > 0 ? h * q[3] / 9 : 0)); if (up) rc(xx, cy - r - h, 2, h + 1, c); else rc(xx, cy + r, 2, h + 1, c); } }
  int tl = len - bl, th = (f->body == B_TUNA || f->body == B_BILL || f->body == B_DORADO ? 17 : f->body == B_PIKE ? 9 : 12) * len / 100;
  if (b->tail != 3) for (int i = 0; i < tl + tl / 3; i++) { int t = i * 256 / (tl + tl / 3), c = mode == 3 ? INK : mode == 2 ? RAINB[(i / 2 + clk / 120) % 6] : cc[b->tail == 5]; int xx = FX(bl - 1 + i), h = 1 + th * t / 256;
    if (b->tail == 1) vl(xx, cy - h * 3 / 4, cy + h * 3 / 4, c); else if (b->tail == 4) px(xx, cy + isin(i * 9) / 60, c), px(xx, cy + 1 + isin(i * 9) / 60, c);
    else if (b->tail == 5) for (int j = -3; j < 4; j++) px(xx, cy + j * (2 + i * len / 900) + isin(i * 12 + j * 50) / 50, c), px(xx + 1, cy + j * (2 + i * len / 900) + isin(i * 12 + j * 50) / 50, c);
    else { int g = b->tail == 0 ? maxi(0, h - 2 - tl / 5) : maxi(0, h - 2 - (256 - t) * tl / 700); vl(xx, cy - h, cy - g, c); vl(xx, cy + g, cy + h, c); } }
  for (int i = 0; i < bl; i++) {
    int t = i * 11 * 256 / bl, a = t >> 8, fr = t & 255; int u = maxi(1, lerp(b->top[a], b->top[mini(11, a + 1)], fr) * len / 100), d = lerp(b->bot[a], b->bot[mini(11, a + 1)], fr) * len / 100, x = FX(i);
    int yo = f->body == B_EEL ? isin(i * 420 / len) * len / 2600 : 0;
    for (int y = -u; y <= d; y++) { int c;
      if (mode == 3) c = INK; else if (mode == 2) c = RAINB[(i + y + 400 + clk / 90) / maxi(2, len / 18) % 6];
      else { int z = y < 0 ? -y * 16 / u : 0, w = y > 0 ? y * 16 / maxi(1, d) : 0, q = BAYER[((cy + y) & 3) * 4 + (x & 3)]; c = z * 2 - 12 > q ? cc[0] : w * 2 - 10 > q ? cc[2] : cc[1];
        if (f->body == B_RAY && y > 0) c = z * 2 - 12 > q ? cc[0] : (w * 2 - 12 > q ? cc[0] : cc[1]); }
      if (mode < 2 && i > bl / 7) { int s = maxi(4, len / 13), in = y > -u + 1 && y < d - 1, dk = cc[0];
        switch (f->pat) { case P_BARS: if (i / (s / 2 + 1) % 3 == 0 && y < d / 3) c = dk; break;
          case P_SPOTS: if (in && ((i + (y + 99) / (s / 2 + 1) % 2 * s / 2) % s < s / 3 + 1) && ((y + 99) % (s / 2 + 1) < s / 4 + 1) && y < d / 3) c = c == dk ? cc[1] : dk; break;
          case P_LINE: if (y >= -u / 6 && y <= d / 6) c = y & 1 && len < 60 ? c : cc[0]; if (y > d / 6 && y <= d / 6 + 1 + len / 60) c = cc[2]; break;
          case P_GLOW: if ((y == d / 4 || y == d / 4 + (len > 70)) && i % s < 2 + len / 90) c = cc[2]; break;
          case P_NET: if (in && ((i + y + 200) % (s / 2 + 2) == 0 || (i - y + 200) % (s / 2 + 2) == 0)) c = dk; break;
          case P_SPECK: if (in && (hsh((u32)(i * 60 / len), (u32)(y * 60 / len + 90)) & 15) < 2) c = dk; break;
          case P_SADDLE: if (y < -u / 4 && i / s % 3 == 1) c = c == dk ? cc[1] : dk; break; } }
      px(x, cy + y + yo, c); } }
  if (f->body == B_BILL) ln(FX(0), cy, FX(-len / 5), cy - 1, mode == 3 ? INK : cc[0], len > 70 ? 2 : 1);
  if (mode == 3) return;
  int ei = maxi(2, b->eye * len / 48 + 2), er = len / 40, ey = cy - len * b->top[1] / 260; el(FX(ei + er), ey, er + (len > 40), er + (len > 40), f->body == B_GULP ? GLOW : WHITE); el(FX(ei + er) + (len > 40 ? dir : 0), ey, er, er, INK);
  if (f->body != B_RAY && f->body != B_SQUID) ln(FX(0), cy + 1 + len / 60, FX(len / (f->body == B_GULP ? 5 : 11)), cy + 2 + len / 40, INK, 1);
  if (f->body == B_CAT || f->body == B_STURG) for (int k = 0; k < 2; k++) ln(FX(len / 40), cy + len / 40, FX(-len / 9 + k * len / 7), cy + len / 9 + k * 2, cc[0], 1);
  if (f->body == B_GULP) { ln(FX(len / 6), cy - len / 7, FX(-len / 20), cy - len / 4, cc[1], 1); el(FX(-len / 20), cy - len / 4, 1 + len / 50, 1 + len / 50, GLOW); }
}

/* the same with a dark edge, for the big pictures */
static void show_fish(int cx, int cy, int sp, int len, int mode) { for (int k = 0; k < 4; k++) draw_fish(cx + (k == 0) - (k == 1), cy + (k == 2) - (k == 3), sp, len, 1, 3); if (mode != 3) draw_fish(cx, cy, sp, len, 1, mode); }

/* ================= reading the rod: every sign the player sees comes from here ================= */
static NI int vd(void) { return (L.D >> 8) * 10 / WT->ret; }
static NI void setd(int v) { L.D = v * WT->ret / 10 * 256; }
static NI int vert(void) { return WT->style == ST_ICE || (WT->style == ST_BOTTOM && WT->fg == 5); }
static int dist_y(int d) { return 76 + 109440 / (maxi(d, 0) + 760); }    /* screen height of the water d cm away */
static void rest_tip(int *x, int *y) { if (WT->style == ST_ICE) { *x = 196; *y = 98; } else if (vert()) { *x = 212; *y = 72; } else { *x = 232; *y = 48; } }
/* where the line meets the water, and how hard the rod bends. mv, phase (1 warning, 2 move), u = how far through it 0..256 */
static void cues(int sp, int mv, int ph, int u, int pt, int load) { HOLD_F; HOLD_C;
  const Fish *f = FI(sp); int rx, ry; rest_tip(&rx, &ry);
  int am = f->amp * (75 + rod()->feel * 6) / 110 + 1, b = isin(F.bp >> 8), v = vert(), amp2 = maxi(2, am / 2);
  int q = ph == 2 ? 256 : ph == 1 ? 40 + u * 5 / 6 : 0;    /* how strong the sign is */
  int d = (F.pt >= 0 ? L.D >> 8 : 0) * 10 / WT->ret, ex, ey, dx = 0, dy = 0, ld = load;
  if (v) { ex = (WT->style == ST_ICE ? 132 : 126) + F.X_ / (WT->style == ST_ICE ? 9 : 5); ey = WT->style == ST_ICE ? 172 : 176; }
  else { ex = 118 + F.X_ * 300 / (d + 710); ey = dist_y(d); }
  C.sag = 0; C.hum = 0; C.tw = 0; C.boil = 0; C.wake = 0;
  dy += am * maxi(0, b) / 260;                                /* the tail beat nods the tip */
  switch (ph ? mv : MV_REST) {
    case MV_RUN: if (ph == 1) { dy += am * absi(isin(pt * 256 / 260)) * q / 24000 + 2; C.wake = 1; } else { dy += pt / 40 % 2 * 2 + isin(pt) * am / 400; C.wake = 2; ld += 30; } break;
    case MV_JUMP: ey -= (v ? 4 : 11) * q / 256; ex += 5 * q / 256; ld -= ld * q / 420; dy = 0; C.boil = 1 + q / 60; if (ph == 2) C.boil = 9; break;
    case MV_DIVE: dy = 14 * q / 256; ey += (v ? 3 : 12) * q / 256; ex += (170 - ex) * q / 700; break;
    case MV_SHAKE: dx = (pt / 45 % 2 ? 1 : -1) * (amp2 + am * q / 330); dy /= 2; C.hum = 1; break;
    case MV_CHARGE: C.sag = 26 * q / 256; ld -= ld * q / 300; dy = 0; ey += 5 * q / 256; C.wake = ph == 2; break;
    case MV_SULK: dy = 0; C.hum = 1 + (q > 128); if (ph == 2 && F.pm) dy = 2; break;
    case MV_CIRCLE: { int a = F.an; ex += (v ? 14 : 24) * isin(a) * q / 32512; ey += (v ? 4 : 7) * isin(a + 64) * q / 32512; dy = am * isin(a + 64) / 200; break; }
    case MV_ROLL: C.tw = 1 + 4 * q / 256; dy = (pt / 150 % 2) * (3 + am * q / 380); dx = 0; break;
    default: ;
  }
  if (WT->sway && SV.wx >= WX_RAIN) { int w = WT->sway * (SV.wx == WX_STORM ? 3 : SV.wx == WX_WIND ? 2 : 1) * (SV.own[5] >> 5 ? 1 : 2); dy += isin(clk / 11) * w / 254; dx += isin(clk / 17) * w / 380; }
  if (F.loose > 0) C.sag = maxi(C.sag, mini(30, 6 + F.loose / 8));
  ld = clampi(ld, 0, 300);
  C.ex = ex; C.ey = ey;
  C.tx = rx + dx + ld * clampi((ex - rx) / 3, -40, 26) / 256; C.ty = ry + dy + ld * (v ? 46 : 80) / 256;
}
static int load_of(int T, int P) { int x = T * 256 / maxi(8, rod()->power * 35 / 100 + P * 65 / 100); return 300 * x / (x + 170); }

static void draw_rod(void) { HOLD_C;
  static const u8 RC[4][2] = { { TAN, SAND }, { SLATE, LGREY }, { DRED, RED }, { DTEAL, CYAN } };
  int i = WT->style == ST_ICE, bx = i ? 284 : 296, by = 224, rx, ry; rest_tip(&rx, &ry);
  int mx = bx + (rx - bx) * 62 / 100, my = by + (ry - by) * 72 / 100, a = rod()->act, px0 = bx, py0 = by; mx += (C.tx - rx) / 5; my += (C.ty - ry) / 7;
  for (int k = 1; k <= 14; k++) { int t = k * 256 / 14, s = 256 - t; int x = (s * s / 256 * bx + 2 * s * t / 256 * mx + t * t / 256 * C.tx) / 256, y = (s * s / 256 * by + 2 * s * t / 256 * my + t * t / 256 * C.ty) / 256;
    int w = k < 4 ? 5 : k < 7 ? 4 : k < 10 ? 3 : k < 13 ? 2 : 1; ln(px0, py0, x, y, INK, w + 1); ln(px0 - (w > 2), py0, x - (w > 2), y, k & 3 ? RC[a][0] : RC[a][1], w); px0 = x; py0 = y; }
  px(C.tx, C.ty, WHITE); px(C.tx + 1, C.ty, RED);
  /* the reel */
  int cx = bx - 6, cy = 203; el(cx, cy, 10, 10, INK); el(cx, cy, 8, 8, GREY); el(cx, cy, 5, 5, SV.load[WT->cls][1] > 4 ? GOLD : LGREY); int hx = cx + isin(rang + 64) * 9 / 127, hy = cy + isin(rang) * 9 / 127; ln(cx, cy, hx, hy, INK, 2); rc(hx - 2, hy - 2, 5, 5, RED);
}
static void draw_line(int x1, int y1, int c) { HOLD_C;
  int x0 = C.tx, y0 = C.ty, ox = x0, oy = y0, n = 18;
  for (int k = 1; k <= n; k++) { int t = k * 256 / n, m = t * (256 - t) / 256; int x = x0 + (x1 - x0) * t / 256, y = y0 + (y1 - y0) * t / 256 + C.sag * 4 * m / 256;
    if (k < n) { if (C.hum) x += (k + clk / 33) % 2 ? C.hum : -C.hum; if (C.tw) x += C.tw * isin(k * 40 + clk / 3) / 127; }
    ln(ox, oy, x, y, c, 1); ox = x; oy = y; }
}

/* ================= the fight ================= */
#define FULL 65536
static void lose(int why) {
  static const u8 S_[5] = { LSND_ESCAPE, LSND_SNAP, LSND_TEAR, LSND_ESCAPE, LSND_SNAP };
  lostk = why; ps = PS_LOST; L.t = 0; SV.lost++; SV.chain = 0; snd(S_[why]); dirty = 1; F.on = 0;
}
static int cm_turn(void) { return reel()->speed * 254 / 100 * WT->ret / 10 * (set_on(7) ? 5 : 4) / 4; }
static void hook(int q) { HOLD_F; /* q: how well it was set, % */
  const Fish *f = FI(F.sp); int sz = 75 + F.pct / 2;
  F.P = maxi(6, f->pull * sz / 100); F.st = FULL; F.H = q * GD.lure[WT->style * 4 + SV.bait[WT->style]].hook * 256 / 100; if (F.H > 25600) F.H = 25600; F.hi = 100;
  F.S = lin()->lb * 16; F.lip = F.P * f->lip / 100; if (rod()->act == RA_SOFT) F.lip = F.lip * 112 / 100; if (rod()->act == RA_STIFF) F.lip = F.lip * 88 / 100;
  F.lip = F.lip * (lin()->type == LT_MONO ? 110 : lin()->type == LT_BRAID ? 86 : 100) / 100; if (set_on(0)) F.lip = F.lip * 135 / 100;
  F.fr = F.ov = F.sl = F.si = F.cv = F.pm = F.loose = F.wound = F.read = F.reads = F.moves = F.br = 0; F.T = F.P / 3; F.mv = MV_REST; F.ph = 0; F.pt = 0; F.pd = 900; F.dir = rn(2) ? 1 : -1; F.X_ = L.X; F.on = 1; if (f->rar == 4) L.D += L.D / 2;
  ps = PS_FIGHT; L.t = 0; snd(LSND_HOOK); msgt = 0;
  if (!(SV.tips & 1)) { say(X("Wind it in. Ease off when it pulls."), 4000); SV.tips |= 1; }
}
/* is the wheel doing the right thing for this move? r: turns a second x256 */
static int right_hand(int mv, int r) {
  switch (mv) { case MV_RUN: return r <= 30; case MV_JUMP: return r <= -45; case MV_DIVE: return r >= 230; case MV_SHAKE: return r >= -12 && r <= 165; case MV_CHARGE: return r >= 270;
    case MV_SULK: return F.pm > 0; case MV_CIRCLE: return F.cg > 0; case MV_ROLL: return absi(r) <= 80; }
  return 0;
}
static void good_read(void) {
  F.reads++; SV.reads++; F.read = 1; F.st -= FULL / 100 * (set_on(5) ? 10 : 5); snd(LSND_READ); if (F.mv == MV_RUN && F.ph == 2) F.pd = F.pd * 2 / 3;
}
static void next_phase(void) { HOLD_F;
  const Fish *f = FI(F.sp); F.pt = 0;
  if (F.ph == 0) { int m = rn(100) < 80 ? f->seq[F.si % 5] : f->seq[rn(5)]; F.si++; F.mv = m; F.ph = 1; F.read = 0; F.cg = 0; F.pm = 0; F.cv = 0;
    int t = f->tell * 10; if (gad(G_GLASS)) t += 150; if (set_on(1)) t += 150; F.pd = t + rod()->feel * 14; if (m == MV_CIRCLE) F.an = 0; }
  else if (F.ph == 1) { F.ph = 2; F.moves++; SV.moves++;
    static const u16 DUR[NMOVE] = { 0, 1500, 720, 1700, 1300, 1500, 5200, 3300, 1500 };
    F.pd = DUR[F.mv]; if (F.mv != MV_JUMP && F.mv != MV_SULK) F.pd += rn(900) + F.st / 160;
    if (F.mv == MV_RUN) snd(LSND_SCREAM); if (F.mv == MV_JUMP) snd(LSND_JUMP); if (F.mv == MV_DIVE) snd(LSND_THUD);
    if (F.mv == MV_RUN && rn(3) == 0) F.dir = -F.dir; }
  else { if (!F.read && F.mv == MV_CIRCLE && F.cg > 0) good_read();
    F.ph = 0; F.pd = 800 + rn(900) + (FULL - maxi(0, F.st)) / 36; F.wound = 0; }
}
static void land(void);
static void fstep(void) { HOLD_F; HOLD_L; /* 16 ms */
  const Fish *f = FI(F.sp); int r = Rs, P = F.P, act = F.ph == 2, mv = act ? F.mv : MV_REST, fr, ft = cm_turn();
  int vig = 104 + maxi(0, F.st) / 431, q = clampi(rod()->power * 100 / P, 20, 150);  /* q: rod strength against the fish, % */
  F.pt += 16; L.t += 16;
  F.bp += 16 * f->beat * 6 * (F.ph == 1 && F.mv == MV_RUN ? 2 : 1) * vig / 256;       /* tail beats slow as it tires */
  F.an += F.ph && F.mv == MV_CIRCLE ? 2 : 0;
  if (F.pt >= F.pd) { next_phase(); if (ps != PS_FIGHT) return; act = F.ph == 2; mv = act ? F.mv : MV_REST; }
  if (F.ph == 0 && r > 100) F.wound += 16;
  int away = isin(F.an + 64) > 0;
  /* how hard it pulls, % of its strength */
  fr = mv == MV_REST ? (F.ph ? 38 : 28) : mv == MV_RUN ? 115 : mv == MV_JUMP ? 80 : mv == MV_DIVE ? 78 : mv == MV_SHAKE ? 62 + (F.pt / 90 & 1) * 24 : mv == MV_CHARGE ? 12 : mv == MV_SULK ? 58 : mv == MV_CIRCLE ? (away ? 100 : 34) : 55 + (F.pt / 150 & 1) * 25;
  int Fp = P * fr / 100 * vig / 256, tor = reel()->torque, T = Fp;
  if (r > 0) T += (Fp * (14 - tor) / 16 + P * (16 - tor) / 40) * r / 256; else T = Fp * maxi(0, 256 + r * 4 / 5) / 256;
  if (WT->sway && SV.wx >= WX_RAIN) T += T * isin(clk / 11) * (SV.wx == WX_STORM ? 3 : 1) / 1500;
  /* line movement */
  int g = 0, eff = 256;
  if (r > 0) { eff = mv == MV_RUN ? 50 : mv == MV_SULK ? 20 : mv == MV_DIVE ? 110 : mv == MV_SHAKE ? 170 : mv == MV_ROLL ? 150 : mv == MV_CIRCLE ? (away ? 60 : 330) : 256; g = ft * r / 256 * mini(eff, eff * q * 2 / 130) / 256 * (312 - vig * 7 / 8) / 1000; }
  else g = ft * r / 256 * 256 / 1000;
  g = g * 16;                                                                        /* cm x256 this step (x16/16) */
  if (mv == MV_RUN) g -= ft * 34 * vig / 256 * maxi(20, 200 - F.T * 100 / P) / 200 * 16 / 100;
  if (mv == MV_CHARGE) { int c = ft * 3 / 4; F.loose += c * 16 / 100; L.D -= c * 4; }
  if (F.loose > 0) { if (r > 0) F.loose -= ft * r / 256 * 16 / 100; else F.loose -= r / 60; if (F.loose <= 0) F.loose = 0; else T = g = 0; }
  L.D -= g; if (L.D < 0) L.D = 0;
  /* sideways */
  { int w = f->way, dx = w == 1 ? isin(clk / 24) / 50 : w == 2 ? (clk / 700 & 1 ? 2 : -2) : w == 3 ? F.dir : 0; if (mv == MV_RUN) dx += F.dir * 3; if (F.pt % 48 < 16) F.X_ = clampi(F.X_ + dx, -260, 260); if (absi(F.X_) >= 258) F.dir = F.X_ > 0 ? -1 : 1; }
  /* tension follows through the bend of the rod */
  { int k = rod()->k * (lin()->type == LT_MONO ? 3 : lin()->type == LT_BRAID ? 5 : 4) / 4, d = (T - F.T) * k / 256; F.T += d ? d : T > F.T ? 1 : T < F.T ? -1 : 0; }
  /* reads: right hand, early */
  if (act && F.pt >= 400 && F.pt < 416 && mv != MV_CIRCLE && mv != MV_SULK && F.wound > 250 && right_hand(mv, r)) good_read();
  /* the special cases */
  int fray = 0, wire = gad(G_WIRE) ? 1 : 2, hd = 0;
  if (mv == MV_JUMP) { if (r > -35) { if (F.pt > 120) hd += 80 * (256 + maxi(0, r) * 5 / 4) / 256; } else F.st -= 70; }
  if (mv == MV_DIVE) { int s = 256 - r * mini(q * (set_on(3) ? 2 : 1), 130) / 100 * 10 / 9; F.cv += clampi(s, -60, 420) * 3 / 74; if (F.cv >= 1000 * 64 / 64) { F.fr += 11 * wire; hd += 2500; F.st += FULL / 12; F.cv = 0; F.pt = F.pd; L.D += ft * 256 * 2; say(X("It got into cover! Line frayed."), 1800); snd(LSND_DENY); } }
  if (mv == MV_SULK) { if (r < 45) F.hi = 0; else if (r > 150 && !F.hi) { F.hi = 1; F.pm++; if (F.pm == 2) good_read(); if (F.pm >= 3) F.pt = F.pd; } }
  if (mv == MV_CIRCLE && F.pt % 128 < 16) F.cg += (away ? r < 90 : r > 130) ? 1 : -1;
  if (mv == MV_ROLL && r > 90) { fray += r / 3 * wire; hd += r / 5; }
  if (mv == MV_SHAKE && r > 175) { fray += r / 12 * wire; hd += mini(130, (r - 120) / 2); }
  if (mv == MV_RUN && r > 60) hd += mini(120, r / 3);
  if (mv == MV_RUN && WT->style == ST_ICE && r > 30) fray += 30 * wire;
  if (fray) { F.var += fray; while (F.var > 1000) { F.var -= 1000; F.fr++; } }
  if (F.fr > 85) F.fr = 85;
  /* two ways to break it: the line, and the hook's hold */
  int S = F.S * (100 - F.fr) / 100;
  if (F.T > S) { F.ov += 16 + mini(60, (F.T - S) * 70 / S); if (F.ov > (300 + reel()->drag * 70) * (set_on(6) ? 3 : 2) / 2 || F.T > S * 2) { lose(1); return; } } else F.ov = maxi(0, F.ov - 10);
  if (F.T > F.lip) hd += mini(700, (F.T - F.lip) * 270 / F.lip) * (mv == MV_SHAKE ? 5 : 2) / 2;
  hd = 1 + hd * mini(f->rar < 2 ? 62 + f->rar * 18 : 100, 55 + SV.loc * 7 + f->rar * 7) / 100; if (gad(G_STONE)) hd = hd * 7 / 10 + 1; F.H -= hd; F.sch = hd > 60 ? 200 : maxi(0, F.sch - 16);
  if (F.H <= 0) { F.H = 0; lose(2); return; }
  if (F.T * 12 < P && mv != MV_JUMP) F.sl += mv == MV_SHAKE ? 32 : 16; else F.sl = maxi(0, F.sl - 32);
  if (F.sl > (gad(G_BARB) ? 2900 : 1700)) { lose(3); return; }
  if ((L.D >> 8) > reel()->cap * 30 + 30) { lose(4); return; }
  /* tiring */
  { int k = clampi(F.T * 100 / P, 0, 170), e = f->en * (60 + F.pct * 4 / 5) / 100; if (gad(G_BELT) && P > LB(20)) k = k * 5 / 4; if (set_on(4)) k = k * 6 / 5; if (k > 14) F.st -= (k + 8) * FULL / 625 / (maxi(3, e) * 15); else if (F.ph == 0 && F.st < FULL) F.st += 16; }
  if (F.st < 0) F.st = 0;
  if (vd() < 230 && ps == PS_FIGHT) {
    int lim = 1 + (P > LB(10)) + (P > LB(30)) + (P > LB(80)) + (f->rar == 4) * 2;
    if (F.st > FULL * 3 / 10 && F.br < lim) { F.br++; F.ph = 1; F.mv = MV_RUN; F.pt = 0; F.pd = 350; F.read = 0; F.wound = 0; say(X("It saw you! Here it goes again."), 1500); }
    else if (P < LB(3)) land();
    else { ps = PS_NET; L.t = 0; L.phase = 0; L.acc = 0; if (!(SV.tips & 2)) { say(X("Press when it lies flat and still."), 3500); SV.tips |= 2; } }
  }
}
static int clean(void) { return F.moves ? F.reads * 100 / F.moves : 50; }
static int medal(int p) { return p > 100 ? 4 : p >= 88 ? 3 : p >= 72 ? 2 : p >= 55 ? 1 : 0; }
static int fish_w(int sp, int pct) { const Fish *f = FI(sp); return f->w0 + (f->w1 - f->w0) * pct / 100 * (50 + pct / 2) / 100; }
static void land(void) { HOLD_F;
  const Fish *f = FI(F.sp); int v = f->val * (70 + F.pct * 6 / 10) / 100, i;
  cmul = 100 + clean() / 2; if (!opt(O_GAUGE)) cmul += 25; v = v * cmul / 100; 
  if (F.it) v = v * (F.it == 2 ? 20 : 5);
  cnew = !SV.f[F.sp].n; if (cnew) v *= 2;
  crec = !cnew && F.pct > SV.f[F.sp].best; if (F.pct > SV.f[F.sp].best || cnew) SV.f[F.sp].best = (u8)F.pct;
  if (SV.f[F.sp].n < 60000) SV.f[F.sp].n++; if (F.it) SV.f[F.sp].fl |= (u8)F.it;
  if (SV.chsp == F.sp && SV.chain) { if (SV.chain < 250) SV.chain++; } else { SV.chsp = (u8)F.sp; SV.chain = 1; }
  cord = 0; if (SV.osp == F.sp && SV.ohave < SV.oneed && ++SV.ohave == SV.oneed) { v += (int)SV.opay; cord = (int)SV.opay; }
  SV.caught++; SV.coin += (u32)v; SV.earned += (u32)v; cval = v; dirty = 1; F.on = 0; callr = 0; cshow = 0;
  snd(F.it ? LSND_SHINY : cnew ? LSND_NEW : LSND_LAND);
  scene = SC_CARD; clk = clk & 0xffff;
  if (opt(O_CALL) && !cnew && kinds() > 3) { /* call it: name the fish from the fight alone */
    copt[0] = F.sp; for (i = 1; i < 3; i++) do copt[i] = SV.loc * 6 + rn(6); while (copt[i] == F.sp || (i == 2 && copt[1] == copt[2]));
    i = rn(3); int t = copt[i]; copt[i] = copt[0]; copt[0] = t; scene = SC_CALL; sel = 0; top = 0;
  }
}

/* ================= getting a bite: each style has its own ================= */
static void ready(void) { HOLD_F; HOLD_L;
  ps = PS_READY; L.t = 0; F.on = 0; F.stage = 0; L.D = 0; L.slack = 0; L.power = 0; L.pdir = 1; L.acc = 0; F.X_ = 0; F.bp = 0; F.loose = 0; F.T = 0; F.pt = 0; F.ph = 0;
  int s = WT->style; if (s != ST_LURE && s != ST_TROLL) L.X = 0; if (L.dep < 5 || s == ST_BOTTOM || s == ST_ICE || s == ST_FLY) L.dep = s == ST_FLOAT ? 40 : 0;
  set_palette();
}
static void wait_more(void) { F.on = 0; F.stage = 0; L.spawn = (WT->style == ST_LURE ? 900 + rn(2400) : 3200 + rn(4200)) * 100 / activity() + L.t; }
static void got_away(const char *s) { say(s, 1500); snd(LSND_ESCAPE); wait_more(); }
static void come(void) { HOLD_F; HOLD_L; /* a fish takes an interest */
  F.sp = pick(L.dep); F.pct = (rn(101) + rn(101)) / 2; if (rn(50) == 0) F.pct = 101 + rn(40);
  int c = 1 + mini(SV.chsp == F.sp ? SV.chain : 0, 12) / 3; if (gad(G_STAR)) c *= 2; F.it = rn(100) < c ? rn(8) ? 1 : 2 : 0;
  F.on = 1; F.stage = 1; F.x = L.t; F.nib = FI(F.sp)->bt == 3 ? 0 : 1 + rn(3); F.q = 300; F.hi = 0;
}
static void set_hook(int early, int late) { /* how good the strike was: F.x is when the bite began */
  int t = L.t - F.x; hook(t < early ? 100 : t < late ? 84 : 66);
}
static int bite_ms(void) { return 900 - FI(F.sp)->rar * 70 + (tod() == T_NIGHT ? 0 : 60); }
static void wait_float(int wh) { HOLD_F; HOLD_L;
  const Fish *f = FI(F.sp); int t = L.t - F.x;
  if (wh > 0) { L.D -= wh * cm_turn() * 16 / 3; if (F.stage == 1 && rn(100) < 2) F.x = L.t; }
  if (F.stage == 0) { if (L.t > L.spawn) come(); return; }
  if (F.stage == 1) { /* small touches on the float */
    if (tap) { got_away(X("Too soon. It was only tasting.")); return; }
    if (t > 900) { if (F.nib-- > 0) { F.x = L.t - rn(400); snd(LSND_NIBBLE); } else { F.stage = 2; F.x = L.t; snd(LSND_BITE); } }
  } else { if (tap) { set_hook(420, 700); return; } if (t > bite_ms() + (f->bt == 2 ? 250 : f->bt == 3 ? -200 : 0)) got_away(X("It dropped the bait.")); }
}
static void wait_fly(int wh) { HOLD_F; HOLD_L;
  const Fish *f = FI(F.sp); int t = L.t - F.x;
  if (L.phase < 100) { /* casting: L.acc counts wheel steps in this stroke, L.phase bit 0: 0 forward 1 back */
    L.acc += wh; L.still += 16;
    if (tap && L.len > 260) { L.phase = 100; setd(L.len); L.X = -170; L.slack = 0; L.t = 0; F.on = 0; snd(LSND_SPLASH);
      int miss = absi(L.len - L.tD); L.spawn = miss < 130 ? 1200 + rn(1200) : miss < 260 ? 2600 + rn(1500) : 99999; if (miss >= 260) say(X("Short of the ring. Let it drift."), 1400); return; }
    if (L.still >= 640) { int good = L.phase & 1 ? L.acc <= -3 : L.acc >= 3; if (good) { L.len += 110 + mini(8, absi(L.acc)) * 6; snd(LSND_CAST); } else L.len = maxi(200, L.len - 70); if (L.len > 1700) L.len = 1700; L.phase ^= 1; L.still = 0; L.acc = 0; }
    return; }
  /* the drift: feed line so the fly floats at the speed of the water */
  L.acc += 16; if (L.acc >= 48) { L.acc = 0; L.X += 2; L.slack += 1; }
  if (wh < 0) L.slack += wh; if (wh > 0) L.slack += wh * 2; L.slack = clampi(L.slack, -50, 100);
  int drag = L.slack > 34;
  if (F.stage == 0) { if (L.t > L.spawn) { if (drag) L.spawn = L.t + 300; else { come(); F.stage = 2; F.x = L.t; snd(LSND_NIBBLE); } } }
  else { int slow = f->bt * 260; /* big sipping mouths need a moment */
    if (tap) { if (t < slow) got_away(X("Too quick. Let it turn down first.")); else { F.x += slow; set_hook(380, 640); if (L.slack < -25 && ps == PS_FIGHT) F.H = F.H * 3 / 4; } return; }
    if (t > slow + 800) got_away(X("It spat the fly out.")); }
  if (L.X > 190) { if (!F.on) say(X("Lift off and cast again."), 1000); ready(); }
}
static void wait_bottom(int wh) { HOLD_F; HOLD_L;
  const Fish *f = FI(F.sp); int t = L.t - F.x;
  if (L.dep < 100) { L.acc += 16 + (wh < 0 ? -wh * 40 : 0) - (wh > 0 ? wh * 60 : 0); if (L.acc > 50) { L.dep = mini(100, L.dep + L.acc / 50); L.acc %= 50; } if (L.dep >= 100) { snd(LSND_THUD); say(X("On the bottom. Keep the line just tight."), 1800); L.slack = 30; wait_more(); L.spawn += 800; } if (tap) { ready(); } return; }
  L.acc += 16; if (L.acc >= 130) { L.acc = 0; L.slack += 1 + (SV.wx == WX_STORM || SV.wx == WX_WIND); }     /* the drift makes slack */
  L.slack = clampi(L.slack - wh * 3, -40, 90);
  if (L.slack <= -30) { L.D -= cm_turn() * 60; L.slack = -10; if (vd() < 400) { say(X("Back up. Drop it again."), 1200); ready(); return; } }
  if (F.stage == 0) { if (L.t > L.spawn) { if (L.slack > 55) L.spawn += 400; else come(); } if (tap) ready(); return; }
  if (F.stage == 1) { if (t > 800) { if (F.nib-- > 0) { F.x = L.t - rn(350); snd(LSND_NIBBLE); } else { F.stage = 2; F.x = L.t; L.energy = 0; snd(LSND_BITE); } } if (tap) got_away(X("Not yet. That was only a tap.")); return; }
  if (wh > 0) L.energy += wh;                                   /* circle hooks: wind into it */
  if (L.energy >= 12) { set_hook(700, 1100); return; }
  if (tap) { got_away(X("Pulled it away. Wind into it instead.")); return; }
  if (t > 1500 + (f->bt == 2 ? 300 : 0)) got_away(X("It let go."));
}
static void wait_lure(int wh) { HOLD_F; HOLD_L;
  const Fish *f = FI(F.sp); const Lure *lu = &GD.lure[WT->style * 4 + SV.bait[ST_LURE]]; int r = Rs, i;
  L.D -= maxi(0, wh) * cm_turn() * 16 / 3; (void)i;
  { int go = lu->dep * (lu->cad == 0 ? 60 + mini(60, maxi(0, r) / 4) : 100 - mini(60, maxi(0, r) / 8)) / 100; if (L.t % 64 < 16) L.dep += L.dep < go ? 1 : L.dep > go ? -1 : 0; L.dep = clampi(L.dep, 0, 98); }
  /* the way you wind: average speed and how uneven it is */
  L.mean += (maxi(0, r) * 16 - L.mean) / 48; L.var += (absi(maxi(0, r) * 16 - L.mean) - L.var) / 60;
  int m = L.mean / 16, v = L.var / 16, cad = m < 14 ? 9 : v > 75 + m / 5 ? 2 : m < 62 ? 3 : m < 250 ? 0 : 1;
  L.speed = cad;
  if (vd() < 300) { say(X("Cast again."), 700); ready(); return; }
  if (F.stage == 0) { if (L.t > L.spawn) { come(); L.energy = 380; } if (tap) ready(); return; }
  if (F.stage == 1) { /* it follows. The gap closes when you wind the way it likes. */
    if (L.t % 32 < 16) L.energy += cad == f->cad ? 7 : cad == lu->cad ? 1 : cad == 9 ? -2 : -5;
    if (L.energy >= 1000) { F.stage = 2; F.x = L.t; snd(LSND_BITE); } else if (L.energy <= 0) got_away(X("It turned away."));
    if (tap) got_away(X("Pulled it away from the fish."));
    return; }
  if (tap) { set_hook(420, 680); return; }
  if (L.t - F.x > bite_ms()) got_away(X("It let go."));
}
static void wait_ice(int wh) { HOLD_F; HOLD_L;
  const Fish *f = FI(F.sp); int t = L.t - F.x;
  L.dep = clampi(L.dep - wh, 0, 100); if (wh) { L.still = 0; if ((wh > 0) != (L.phase > 0)) { L.energy += 150; L.phase = wh > 0; } L.energy += absi(wh) * 6; } else L.still += 16;
  L.energy = clampi(L.energy - 3 - L.energy / 64, 0, 1400); setd((L.dep + 12) * WT->far);
  if (F.stage == 0) { if (tap && L.dep > 4) { ready(); return; } if (L.t > L.spawn) { come(); L.tD = clampi(f->dlo + rn(FI(F.sp)->dhi - FI(F.sp)->dlo + 1), 8, 97); F.q = 0; } return; }
  f = FI(F.sp);
  if (F.stage == 1) { int d = L.dep - L.tD, near_ = absi(d) < 16;
    if (L.t % 64 < 16) { if (near_ && L.energy > 220 && L.energy < 1000) F.q += 34; else if (L.energy >= 1000) F.q -= 30; else if (!near_) F.q -= 2; if (F.q > 450 && near_) L.tD += d > 1 ? 1 : d < -1 ? -1 : 0; F.q = clampi(F.q, -500, 1000); }
    if (F.q <= -400) { got_away(X("Too wild. You scared it off.")); return; }
    if (F.q > 600 && near_ && L.still > 380 + f->rar * 90 && rn(26) == 0) { F.stage = 2; F.x = L.t; snd(LSND_NIBBLE); return; }
    if (t > 26000) got_away(X("It lost interest.")); if (tap) got_away(X("Nothing there yet.")); return; }
  if (tap) { set_hook(420, 720); return; }
  if (t > bite_ms() + 60) got_away(X("It let go."));
}
static void wait_troll(int wh) { HOLD_F; HOLD_L;
  static const u8 KN[4] = { 24, 36, 48, 62 };
  if (F.stage < 2) { L.speed = clampi(L.speed + wh, 8, 72); }
  if (F.stage == 0) { if (tap) { ready(); return; } if (L.t % 64 < 16) { int b = 99; for (int i = 0; i < 6; i++) { const Fish *q = FI(SV.loc * 6 + i); if (q->dlo >> L.sign & 1) b = mini(b, absi(KN[q->cad] - L.speed)); } L.energy += maxi(1, 14 - b); }
    if (L.energy * 22 > L.spawn) { L.t = 0; for (int k = 0; k < 8; k++) { come(); if (absi(KN[FI(F.sp)->cad] - L.speed) < 9) break; } F.stage = FI(F.sp)->bt == 1 ? 1 : 2; F.x = 0; L.acc = 0; snd(F.stage == 1 ? LSND_NIBBLE : LSND_SCREAM); }
    return; }
  int t = L.t - F.x;
  if (F.stage == 1) { L.acc += wh; if (L.acc <= -8) { F.stage = 2; F.x = L.t; snd(LSND_SCREAM); return; } if (tap) got_away(X("It only had the bill on it.")); else if (t > 1900) got_away(X("It slapped the bait and left.")); return; }
  if (tap) { set_hook(650, 1000); return; }
  if (t > 1500) got_away(X("It shook loose."));
}
static void cast_done(void) { /* the bait lands */
  ps = PS_WAIT; L.t = 0; L.energy = 0; L.mean = L.var = 0; L.still = 0; L.phase = 0; L.acc = 0; wait_more(); snd(LSND_SPLASH);
}
static void play(int wh) { HOLD_F; HOLD_L;
  const Water *w = WT; int s = w->style;
  if (ps == PS_FIGHT) { if (opt(O_COACH) && (F.mv == MV_JUMP ? F.ph == 1 && F.pt > F.pd / 2 && F.pt < F.pd / 2 + 60 : F.ph == 2 && F.pt < 33)) say(GD.move[F.mv].todo, 1100); return; }
  switch (ps) {
    case PS_READY:
      if (wh) { if (s == ST_FLOAT) L.dep = clampi(L.dep + wh, 5, 100); else if (s == ST_LURE) L.X = clampi(L.X + wh * 6, -200, 200); else if (s == ST_TROLL) { L.acc += wh; if (absi(L.acc) >= 6) { L.sign = (L.sign + (L.acc > 0 ? 1 : 2)) % 3; L.acc = 0; snd(LSND_MENU); } } }
      if (tap && L.t > 250) {
        if (s == ST_FLY) { cast_done(); L.len = 320; L.tD = 520 + rn(900); L.t = 0; if (!(SV.tips & 4)) { say(X("Rock the wheel: forward, back, in time."), 4000); SV.tips |= 4; } }
        else if (s == ST_ICE) { cast_done(); L.dep = 3; L.spawn = L.spawn * 2 / 3; if (!(SV.tips & 8)) { say(X("Wind back to go down. Wiggle, then wait."), 4500); SV.tips |= 8; } }
        else if (s == ST_TROLL) { cast_done(); setd(w->far * 100); L.speed = 30; if (!(SV.tips & 16)) { say(X("The wheel sets the boat's speed."), 3500); SV.tips |= 16; } }
        else if (vert()) { setd(w->far * 100); cast_done(); snd(LSND_CAST); }
        else { ps = PS_CAST; L.power = 0; L.pdir = 1; } }
      break;
    case PS_CAST: L.power += L.pdir * 15; if (L.power > 1000) { L.power = 1000; L.pdir = -1; } if (L.power < 0) { L.power = 0; L.pdir = 1; }
      if (tap) { ps = PS_FLY; L.t = 0; snd(LSND_CAST); setd(350 + L.power * (w->far * 100 - 200) / 1000); } break;
    case PS_FLY: if (L.t > 650) { cast_done(); if (s == ST_LURE && !(SV.tips & 32)) { say(X("Wind it back. Try different speeds."), 3500); SV.tips |= 32; } } break;
    case PS_WAIT:
      switch (s) { case ST_FLOAT: wait_float(wh); break; case ST_FLY: wait_fly(wh); break; case ST_BOTTOM: wait_bottom(wh); break; case ST_LURE: wait_lure(wh); break; case ST_ICE: wait_ice(wh); break; default: wait_troll(wh); }
      if (ps == PS_WAIT && s == ST_FLOAT && vd() < 300) ready();
      break;
    case PS_NET: { /* it thrashes, then lies still */
      int calm = gad(G_NET) ? 1300 : 750, k = L.t % (calm + 900); L.phase = k > 900;
      if (tap && L.t > 300) { if (L.phase) { land(); return; } F.H -= 4200; snd(LSND_SPLASH); if (F.H <= 0) { lose(2); return; } setd(520); F.ph = 2; F.mv = MV_RUN; F.pt = 0; F.pd = 900; ps = PS_FIGHT; F.X_ = 60; F.read = 1; say(X("Missed! It bolted."), 1300); }
      if (L.t > 14000) { F.H -= 40; if (F.H <= 0) lose(2); }
      break; }
    case PS_LOST: if (L.t > 2600 || (tap && L.t > 500)) ready(); break;
  }
}

/* ================= drawing the water ================= */
static void splash(int x, int y, int n) { for (int i = 0; i < n; i++) { int k = (clk / 90 + i * 5) % 9; px(x + (int)(hsh((u32)i, (u32)(clk / 180)) % 24) - 12, y - k - (int)(hsh((u32)i, 6u) & 5), WHITE); } ring(x, y, 8 + clk / 80 % 6, WGL); }
static void weather_fx(void) {
  if (opt(O_LOWFX)) return; int n = SV.wx == WX_RAIN ? 9 : SV.wx == WX_STORM ? 14 : 0, k = clk / 130;
  for (int i = 0; i < n; i++) { u32 h = hsh((u32)(k + i * 3) / 4, (u32)i); int x = (int)(h % 320), y = HZ + 6 + (int)(h >> 10 & 127); ring(x, y, 2 + (k + i * 3) % 4 * (1 + y / 90), WGL); }
  if (WT->style == ST_ICE && SV.wx != WX_CLEAR) for (int i = 0; i < 10; i++) { int y = 18 + (clk / 30 + i * 41) % 190; rc((int)(hsh((u32)i, 8u) % 320) + isin(clk / 20 + i * 30) / 30, y, 2, 2, WHITE); }
}
static void sonar(void) { /* depth strip for fishing straight down */
  int x = 6, y0 = 26, h = 176, ice = WT->style == ST_ICE; box(x, y0 - 4, 34, h + 8, NAVY, GREY); rc(x + 2, y0 + h - 4, 30, 6, AMBER); int y = y0 + (h - 8) * L.dep / 100;
  if (ice && ps == PS_WAIT && F.on && F.stage) { int q = clampi(F.q, 0, 1000), fy = y0 + (h - 8) * L.tD / 100; rc(x + 4, fy - 2 - (q > 400), 26, 4 + 2 * (q > 400), q > 600 ? RED : q > 250 ? ORANGE : GREEN); }
  hl(x + 2, x + 31, y, WHITE); hl(x + 2, x + 31, y + 1, L.energy > 1000 ? RED : LIME);
  for (int i = 1; i < 5; i++) hl(x + 28, x + 32, y0 + i * h / 5, LGREY);
}
static void marks(int lx, int ly) { HOLD_F; HOLD_C; /* what shows where the line meets the water in a fight */
  if (C.boil >= 9) { int u = F.pt * 128 / 720; splash(lx, ly, 14); if (!vert() && u < 128) draw_fish(lx + u * F.dir / 6, ly - isin(u) * 34 / 127, F.sp, clampi(9000 / (vd() + 420), 12, 30) + mini(14, F.P / 64), F.dir, 3); }
  else if (C.boil) splash(lx, ly, C.boil * 2);
  if (C.wake) { int w = -F.dir * (4 + C.wake * 4); ln(lx, ly, lx + w, ly - 2, WGL, 1); ln(lx, ly, lx + w, ly + 3, WGL, 1); }
  if (!C.boil && !C.hum) hl(lx - 3, lx + 3, ly, WGL);
  if (F.it && clk % 1500 < 240) { int k = clk % 1500 / 60; ln(lx - 5 + k, ly - 7, lx + 5 - k, ly - 7, F.it == 2 ? PINK : WHITE, 1); ln(lx, ly - 12 + k, lx, ly - 2 - k, F.it == 2 ? GLOW : YELLOW, 1); }
  if (F.read && F.pt < 700 && F.ph == 2) ring(C.tx, C.ty, 5 + F.pt / 90, LIME);
}
static const u8 LCOL[3] = { WHITE, YELLOW, RED };
static void draw_play(void) { HOLD_F; HOLD_L; HOLD_C;
  int s = WT->style, d = vd(), lx, ly, c = s == ST_FLY ? LIME : WHITE, rx, ry, i, t = L.t - F.x;
  backdrop();
  if (s == ST_TROLL) for (i = 0; i < 9; i++) { int y = 212 - i * 13, w = 100 - i * 10; px(118 - w + (clk / 40 + i * 7) % 5, y, WHITE); hl(118 - w, 126 - w, y, WGL); hl(110 + w, 118 + w, y, WGL); }
  if (s == ST_TROLL) { int k = L.sign, y = 82; if (ps == PS_READY || ps == PS_WAIT) for (i = 0; i < 3; i++) { int x = 70 + i * 90; if (i == 0) for (int j = 0; j < 4; j++) { int bx = x - 12 + j * 9, by = 50 + j * 7 % 11 + isin(clk / 14 + j * 60) / 60; ln(bx - 3, by - 2, bx, by, WHITE, 1); ln(bx, by, bx + 3, by - 2, WHITE, 1); } else if (i == 1) dl(x - 26, x + 26, y, WA0, OLIVE, 11), dl(x - 20, x + 30, y + 1, WA0, AMBER, 9); else dl(x - 30, x + 30, y + 2, WA0, NAVY, 9), dl(x - 34, x + 24, y + 3, WA0, NAVY, 12); if (i == k && ps == PS_READY) { hl(x - 6, x + 6, 92, YELLOW); hl(x - 4, x + 4, 91, YELLOW); hl(x - 2, x + 2, 90, YELLOW); } } }
  if (WT->fg != 4 && s != ST_ICE) weather_fx(); else if (s == ST_ICE) weather_fx();
  rest_tip(&rx, &ry); C.sag = 3; C.hum = C.tw = C.boil = C.wake = 0; C.tx = rx; C.ty = ry;
  C.ex = vert() ? s == ST_ICE ? 132 : 126 : 118 + L.X * 300 / (d + 710); C.ey = vert() ? s == ST_ICE ? 172 : 176 : dist_y(d);
  if (ps == PS_FIGHT) {
    cues(F.sp, F.mv, F.ph, F.ph ? mini(256, F.pt * 256 / maxi(1, F.pd)) : 0, F.pt, load_of(F.T, F.P));
    int S = F.S * (100 - F.fr) / 100, z = F.T * 100 / maxi(1, S); c = LCOL[z > 92 ? 2 : z > 66];
  }
  lx = C.ex; ly = C.ey;
  if (ps == PS_WAIT) switch (s) {
    case ST_FLOAT: if (F.stage == 1 && t < 160 && F.nib >= 0 && t > 0) { int b = FI(F.sp)->bt; if (b == 1) lx += 4; else ly += b == 2 ? -3 : 3; } break;
    case ST_BOTTOM: C.sag = 2 + maxi(0, L.slack) / 5; if (L.dep < 100) { C.sag = 0; C.ty += 7; } else if (L.slack < 50) { C.ty += 6; if (F.stage == 1 && t < 220 && t >= 0) { int b = FI(F.sp)->bt; C.ty += b == 2 ? -5 : b == 1 ? 7 : t / 55 & 1 ? 0 : 5; } if (F.stage == 2) { int b = FI(F.sp)->bt; if (b == 2) { C.ty -= 8; C.sag = 14; } else C.ty += mini(34, 10 + t / 18); } } break;
    case ST_LURE: C.sag = Rs > 40 ? 1 : 5; C.ty += Rs > 40 ? 5 + (clk / 50 & 1) : 0; if (F.stage == 2) { C.ty += 26; C.sag = 0; } break;
    case ST_ICE: C.sag = 0; C.ty += 4 - clampi(gwheel, -4, 4); if (F.stage == 2) { int b = FI(F.sp)->bt; C.ty += b == 0 ? 7 : b == 1 ? -8 : (clk / 60 & 1) * 3; } break;
    case ST_FLY: if (L.phase < 100) { int u = L.still * 256 / 640, dir = L.phase & 1 ? 256 - u : u; C.tx = rx + 40 - dir * 60 / 256; C.ty = ry + absi(dir - 128) / 10; int ey = dist_y(L.len), ex = 118; /* the loop in the air, and where it would land */
        int hx = 318 - dir * 290 / 256, hy = 40 + absi(dir - 128) / 9; ln(C.tx, C.ty, (C.tx + hx) / 2, hy - 8, LIME, 1); ln((C.tx + hx) / 2, hy - 8, hx, hy, LIME, 1); ln(hx, hy, hx + (L.phase & 1 ? -12 : 12), hy + 7, LIME, 1);
        ring(118, dist_y(L.tD), 6 + clk / 150 % 8, WHITE); ring(118, dist_y(L.tD), 3, WGL); el(ex, ey, 4, 1, INK); hl(ex - 2, ex + 2, ey, absi(L.len - L.tD) < 130 ? LIME : GREY); }
      else { C.sag = 6 - L.slack / 12; ring(118, dist_y(L.tD), 5 + clk / 200 % 5, WGL); if (F.on && F.stage == 2) { if (t < 260) { el(lx, ly, 5, 2, SLATE); splash(lx, ly, 5); } else ring(lx, ly, 6 + t / 60, WHITE); } } break;
    default: C.ty += 12 + (clk / 70 & 1) + L.speed / 8; C.sag = 0; if (F.stage == 1) C.ty += t / 120 % 4 == 0 ? 16 : 0; if (F.stage == 2) { C.ty += 56; C.tx -= 14; }
  }
  if (ps == PS_CAST) { C.tx = rx + 26 + L.power / 40; C.ty = ry + 10 + L.power / 90; }
  if (ps == PS_NET) { C.ty += L.phase ? 34 : 30 + (clk / 60 & 1) * 9; C.ex = lx = 150; C.ey = ly = 186; C.sag = 0; }
  if (ps == PS_LOST) { C.sag = 20; C.ty += lostk == 1 ? (L.t < 500 ? -(isin(L.t / 2) / 14) : 0) : 0; }
  /* line and what floats on it */
  if (ps == PS_READY || ps == PS_CAST) ln(C.tx, C.ty, C.tx + (ps == PS_CAST ? 4 : 0), C.ty + 14, c, 1), rc(C.tx - 1 + (ps == PS_CAST ? 4 : 0), C.ty + 14, 3, 3, RED);
  else if (ps == PS_FLY) { int u = mini(256, L.t * 256 / 650); lx = C.tx + (lx - C.tx) * u / 256; ly = C.ty + (ly - C.ty) * u / 256 - 44 * isin(u / 2) / 127; ln(C.tx, C.ty, lx, ly, c, 1); rc(lx - 1, ly - 1, 3, 3, RED); }
  else if (ps == PS_LOST) { if (lostk == 1 || lostk == 4) ln(C.tx, C.ty, C.tx - 6 + isin(clk / 5) / 30, C.ty + 40, c, 1); else draw_line(lx + 20, 200, c); }
  else if (!(s == ST_FLY && ps == PS_WAIT && L.phase < 100)) draw_line(lx, ly, c);
  if (ps == PS_WAIT && s == ST_FLOAT) { int b = F.stage == 2 ? FI(F.sp)->bt : 9; if (b == 1) lx += mini(26, t / 14); if (b == 2) { rc(lx - 5, ly - 1, 10, 2, RED); hl(lx, lx + 4, ly - 1, WHITE); } else if (b < 9) ring(lx, ly, 4 + t / 70 % 9, WHITE); if (b == 9 || (b == 1 && t < 330)) { rc(lx - 1, ly - 8, 3, 5, RED); rc(lx - 1, ly - 3, 3, 3, WHITE); vl(lx, ly - 11, ly - 9, ORANGE); hl(lx - 3, lx + 3, ly, WGL); if (F.stage == 1 && t < 300) ring(lx, ly, 5 + t / 50, WGL); } }
  if (ps == PS_WAIT && s == ST_LURE) { hl(lx - 3, lx + 3, ly, WGL); rc(lx - 1, ly - 1, 3, 2, L.dep < 20 ? RED : WA3); if (F.stage == 1) { int g = 12 + (1000 - L.energy) / 24, fy = maxi(HZ + 2, ly - g / 3), fx = lx + isin(clk / 16) / 40; for (i = 1; i < 6; i++) { px(fx - i * 2, fy - i / 2, WHITE); px(fx + i * 2, fy - i / 2, WHITE); } hl(fx - 2, fx + 2, fy, WA3); } if (F.stage == 2) splash(lx, ly, 8); }
  if (ps == PS_WAIT && s == ST_FLY && L.phase == 100) { rc(lx - 1, ly - 2, 3, 2, ORANGE); if (L.slack > 34) { ln(lx, ly, lx + 9, ly + 4, WHITE, 1); ln(lx, ly, lx + 9, ly - 3, WHITE, 1); } }
  if (ps == PS_WAIT && s == ST_TROLL) { rc(lx - 1, ly - 1, 3, 2, MAGENTA); hl(lx - 4, lx + 4, ly + 1, WHITE); if (F.stage) splash(lx, ly, F.stage * 7); }
  if (ps == PS_FIGHT) marks(lx, ly);
  if (ps == PS_NET) { int j = L.phase ? 0 : (clk / 70 & 1) * 5; draw_fish(138 - 10, 184 - j, F.sp, 52 + mini(30, F.P / 50), 1, L.phase ? 3 : 3); if (!L.phase) splash(120 + clk / 60 % 40, 184, 14); else hl(98, 160, 192, WGL); }
  if (vert()) sonar(); draw_rod();
}

/* ================= bars and panels ================= */
static void bclock(void) { int h = hour(), m = (int)(SV.clock % 60); fm(X("%d:%d%d%s %s"), (h + 11) % 12 + 1, m / 10, m % 10, h < 12 ? X("a") : X("p"), GD.wx[SV.wx]); }
static NI void put(int x, int y, int c) { tx(x, y, LB_, c); }
static void topbar(const char *title) { rc(0, 0, SW, 16, INK); tx(4, 3, title, WHITE); bo(RB_); fm(X("$%d"), (int)SV.coin); txr(316, 3, RB_, GOLD); }
static void gauge(int x, int w, int v, int c) { box(x, 219, w, 14, INK, GREY); rc(x + 2, 221, clampi(v, 0, 1000) * (w - 4) / 1000, 10, c); }
static void hud(void) { HOLD_F; HOLD_L;
  const Water *w = WT; int s = w->style, st = F.stage == 2; topbar(w->name); bo(LB_); bclock(); put(132, 3, PALE);
  rc(0, 216, SW, 24, INK); hl(0, SW - 1, 216, SLATE); bo(LB_);
  if (ps == PS_FIGHT || ps == PS_NET) {
    int S = F.S * (100 - F.fr) / 100, z = F.T * 1000 / maxi(1, S), bl = clk / 90 & 1;
    fm(X("%d ft"), (L.D >> 8) / 30); txr(314, 222, LB_, PALE);
    if (opt(O_GAUGE)) { tx(4, 222, X("LINE"), z > 900 && bl ? RED : LGREY); gauge(40, 88, z, z > 920 ? RED : z > 660 ? GOLD : LGREEN);
      tx(136, 222, X("HOOK"), F.sch && bl ? RED : LGREY); gauge(172, 66, F.H * 10 / 256, F.H < 8000 ? RED : F.sch ? ORANGE : CYAN); }
    else tx(4, 222, ps == PS_NET ? X("Press when it lies still") : X("Feel the line"), LGREY);
  } else if (ps == PS_CAST) gauge(60, 200, L.power, GOLD);
  else if (ps != PS_FLY && ps != PS_LOST) { const char *h;
    if (ps == PS_READY) {
      h = ch(X("Wheel: depth  Press: cast|Press: cast|Press: cast|Wheel: aim   Press: cast|Press: drop the line|Wheel: course  Press: go"), s == ST_BOTTOM && vert() ? ST_ICE : s);
      int a = activity(); if (s == ST_FLOAT) fm(X("Depth %d ft"), maxi(1, w->depth * L.dep / 100)); else if (s == ST_TROLL) bs(ch(X("To the birds|Weed line|Drop-off"), L.sign)); else fm(X("Bites %s"), ch(X("slow|fair|good|hot"), (a > 72) + (a > 95) + (a > 120)));
    } else { h = ch(X("Press when it goes|Feed line. Press on a rise|Keep it just tight|Wind the lure home|Wiggle, then hold still|Wheel: speed"), s);
      if (s == ST_FLY && L.phase < 100) h = L.phase & 1 ? X("<< BACK") : X("FORWARD >>"); if (s == ST_BOTTOM && L.dep < 100) h = X("Going down"); if (s == ST_TROLL) fm(X("%d knots"), L.speed / 4 + 1); if (st && s == ST_FLOAT) h = X(""); }
    if (gad(G_THERMO) && s != ST_TROLL) fm(X("  %dF"), water_temp(L.dep));
    put(4, 222, CYAN); txr(316, 222, h, WHITE);
  }
  if (ps == PS_LOST) { box(20, 84, 280, 46, INK, RED); txc(160, 91, ch(X("The line snapped|The hook tore out|Slack line. It threw the hook|It took all your line"), lostk - 1), WHITE);
    const Move *m = &GD.move[F.ph ? F.mv : 0]; bo(XB_); if (F.ph) fm(X("It was: %s. %s"), m->name, m->todo); else bs(ch(X("Too much pull. Wind slower, or use stronger line.|It was only resting. Wind more gently.|Keep winding so the line stays tight.|A bigger reel holds more line."), lostk - 1)); txw(28, 105, XB_, GOLD, 33); }
  else if (msgt > 0) { int n = slen(msg) * 8 + 12; box(160 - n / 2, 20, n, 17, INK, ps == PS_FIGHT ? GOLD : GREY); txc(160, 24, msg, WHITE); }
}

/* ================= menus: one list for all of them ================= */
static const char *lt, *rt; static int lc, rcx;
/* tackle tables, looked at in one way whatever the kind */
static const u8 *row(int k, int i) { static const u16 AT[NTK][2] = { { offsetof(Data, rod), sizeof(Rod) }, { offsetof(Data, reel), sizeof(Reel) }, { offsetof(Data, line), sizeof(Line) }, { offsetof(Data, lure), sizeof(Lure) }, { offsetof(Data, gad), sizeof(Gadget) }, { offsetof(Data, boat), sizeof(Gadget) } }; return (const u8 *)&GD + AT[k][0] + AT[k][1] * i; }
static NI u32 price(int k, int i) { static const u8 AT[NTK] = { offsetof(Rod, cost), offsetof(Reel, cost), offsetof(Line, cost), offsetof(Lure, cost), offsetof(Gadget, cost), offsetof(Gadget, cost) }; return *(const u32 *)(const void *)(row(k, i) + AT[k]); }
static const char *inote(int k, int i) { static const u8 AT[NTK] = { offsetof(Rod, note), offsetof(Reel, note), 0, offsetof(Lure, note), offsetof(Gadget, note), offsetof(Gadget, note) }; if (k == TK_LINE) return ch(X("Mono: stretchy. Kind to lips, forgiving, a little dull.|Fluoro: nearly invisible. Shy fish do not mind it.|Braid: no stretch. You feel everything, and so does its lip."), GD.line[i].type); return (const char *)row(k, i) + AT[k]; }
static NI int owned(int k, int i) { return (int)(SV.own[k] >> i & 1); }
static NI const char *iname(int k, int i) { return (const char *)row(k, i); }
static const u8 CNT[NTK] = { NROD, NREEL, NLINE, NLURE, NGAD, NBOAT };
static const char *clsname(int c) { return ch(X("Light|Fly|Ice|Sea"), c); }
static int count(void) { static const u8 N[] = { 8, NWATER, NTK, 0, 4, NFISH, 1, NMOVE, 6, 4, 1, 5, 0, 4, 1 }; return scene == SC_ITEMS ? CNT[cat] : N[scene]; }
/* which rod class a style uses: cls holds a style on the tackle page */
static NI int style_cls(int s) { return s == ST_FLY ? CL_FLY : s == ST_ICE ? CL_ICE : s == ST_TROLL || (s == ST_BOTTOM && SV.loc != 2) ? CL_SEA : CL_LIGHT; }
static void stats(int k, int i) { /* one line of numbers */
  bo(XB_); if (k == TK_ROD) { const Rod *r = &GD.rod[i]; fm(X("%s, %s  Power %d  Feel %d"), clsname(r->cls), ch(X("soft|medium|stiff|sensitive"), r->act), r->power / 16, r->feel); }
  else if (k == TK_REEL) { const Reel *r = &GD.reel[i]; fm(X("Speed %d Power %d Drag %d  %d ft"), r->speed, r->torque, r->drag, r->cap); }
  else if (k == TK_LINE) fm(X("%d lb test"), GD.line[i].lb);
  else if (k == TK_LURE) { const Lure *l = &GD.lure[i]; fm(X("%s  Hold %d"), i / 4 == ST_LURE ? GD.cad[l->cad] : GD.style[i / 4], l->hook); }
  tx(10, 163, XB_, CYAN); txw(10, 179, inote(k, i), WHITE, 37);
}
static int worn(int i) { return i == 3 ? cls * 4 + SV.bait[cls] : SV.load[style_cls(cls)][i]; }
static int seen_in(int w) { int n = 0; for (int k = 0; k < 6; k++) n += SV.f[w * 6 + k].n > 0; return n; }
static void item(int i) { /* the left and right words of a row, and their colours */
  lt = LB_; rt = RB_; lc = WHITE; rcx = LGREY; bo(LB_); bo(RB_);
  switch (scene) {
    case SC_HOME: lt = ch(X("Go fishing|Tackle|Shop|Journal|Rod school|Rest a while|Options|How to play"), i); break;
    case SC_PAUSE: lt = ch(X("Keep fishing|Change tackle|Journal|Rod school|Go home"), i); break;
    case SC_REST: lt = ch(X("Until dawn|Until noon|Until dusk|Until night"), i); break;
    case SC_SCHOOL: lt = GD.move[i].name; break;
    case SC_MAP: { int n = seen_in(i); lt = GD.water[i].name; if (locked(i)) { lc = GREY; rt = X("closed"); } else { fm(X("%d/6"), n); if (n == 6) rcx = GOLD; } break; }
    case SC_SHOP: { int n = 0; lt = ch(X("Rods|Reels|Lines|Baits and lures|Gadgets|Boats"), i); for (int k = 0; k < CNT[i]; k++) n += owned(i, k); fm(X("%d/%d"), n, CNT[i]); break; }
    case SC_ITEMS: { int p = (int)price(cat, i); lt = iname(cat, i); if (owned(cat, i)) { rt = X("yours"); rcx = LGREEN; } else { fm(X("$%d"), p); rcx = p <= (int)SV.coin ? GOLD : GREY; } break; }
    case SC_TACKLE: lt = ch(X("Rod|Reel|Line|Bait"), i); rt = iname(i, worn(i)); rcx = WHITE; break;
    case SC_BOOK: { const Fish *f = FI(i); int fl = SV.f[i].fl; if (SV.f[i].n) { lt = f->name; fm(X("%sx%d"), fl & FL_PRISM ? X("PRISM ") : fl & FL_SHINY ? X("SHINY ") : X(""), SV.f[i].n); if (fl & 3) rcx = fl & FL_PRISM ? PINK : YELLOW; } else { lt = X("? ? ?"); lc = rcx = GREY; rt = GD.rar[f->rar]; } break; }
    case SC_OPT: { int on = (SV.opt ^ (O_MUTE | O_LOWFX)) >> i & 1; lt = ch(X("Sound|Coach words in a fight|Line and hook bars|Guess the fish|Rain and snow|Start over"), i); rt = on ? X("on") : X("off"); if (on) rcx = LGREEN; if (i == 5) { rt = shopsel ? X("press again") : X(""); lc = shopsel ? RED : WHITE; } break; }
    case SC_CALL: lt = i < 3 ? FI(copt[i])->name : X("Just show me"); break;
  }
}
static void mlist(void) {
  int s = scene, x = 8, y = 20, w = 304, rows = 7, n = count(); if (s == SC_HOME) { x = 172; y = 74; w = 140; } if (s == SC_PAUSE || s == SC_CALL) { x = 70; y = 92; w = 180; } if (s == SC_SCHOOL) { w = 86; rows = 9; }
  if (sel < top) top = sel; if (sel >= top + rows) top = (i16)(sel - rows + 1); if (top > maxi(0, n - rows)) top = (i16)maxi(0, n - rows);
  int m = mini(n, rows); box(x - 4, y - 3, w + 8, m * 19 + 5, INK, SLATE);
  for (int k = 0; k < m; k++) { int i = top + k, yy = y + k * 19; item(i); if (i == sel) rc(x - 2, yy - 1, w + 4, 19, NAVY); tx(x + 4, yy + 4, lt, i == sel && lc == WHITE ? GOLD : lc); txr(x + w - 4, yy + 4, rt, rcx); }
  if (n > rows) { int h = m * 19; rc(x + w + 2, y + h * top / n, 2, h * rows / n, LGREY); }
}
static void foot(void) { mlist(); box(4, 158, 312, 78, INK, SLATE); }
static void likes(int sp, int x, int y, int n) { /* its hours and weather */
  const Fish *f = FI(sp); bo(XB_); for (int i = 0; i < 4; i++) if (f->time >> i & 1) fm(X("%s "), ch(X("dawn|day|dusk|night"), i)); y = txw(x, y, XB_, WHITE, n);
  bo(XB_); if (f->wx == X_ANY) bs(X("any weather")); else for (int i = 0; i < NWX; i++) if (f->wx >> i & 1) fm(X("%s "), GD.wx[i]); txw(x, y + 2, XB_, PALE, n);
}
static int look(int sp) { int fl = SV.f[sp].fl; return !SV.f[sp].n ? 3 : fl & FL_PRISM ? 2 : fl & FL_SHINY ? 1 : 0; }
static const char *mname(int m) { return ch(X("|bronze size|silver size|gold size|GIANT"), m); }
static void pool(int x, int y, int w, int h, int a, int b) { rc(x, y, w, h, a); for (int i = 0; i < 9; i++) hl(x + i * w / 9, x + i * w / 9 + 15, y + 6 + i * 23 % (h - 10), b); }
static void draw_menu(void) {
  int s = scene; rc(0, 0, SW, SH, NAVY); for (int i = 0; i < 12; i++) hl(0, SW, 30 + i * 18, SLATE);
  if (s != SC_HOME) topbar(s == SC_TACKLE ? GD.style[cls] : s == SC_BOOK ? GD.water[sel / 6].name : s == SC_FISH ? FI(sel)->name : ch(X("|Where to?|Shop|Shop||||School|Options|Rest a while|How to play"), s));
  switch (s) {
    case SC_HOME: backdrop(); rest_tip(&C.tx, &C.ty); C.sag = 3; C.hum = C.tw = 0; C.ty += 16; draw_line(120, 150, WHITE); draw_rod(); topbar(X("")); bo(LB_); bclock(); put(4, 3, PALE);
      txs(22, 26, X("LINESONG"), INK, 4); txs(20, 23, X("LINESONG"), CREAM, 4); mlist();
      box(4, 182, 160, 54, INK, SLATE); bo(LB_); fm(X("%d/72 kinds"), kinds()); put(10, 187, GOLD); bo(LB_); fm(X("Wanted %d/%d $%d"), SV.ohave, SV.oneed, (int)SV.opay); put(10, 204, SV.ohave >= SV.oneed ? LGREEN : PALE); tx(10, 219, SV.f[SV.osp].n ? FI(SV.osp)->name : X("? ? ?"), WHITE); return;
    case SC_MAP: { foot(); const Water *w = &GD.water[sel]; int l = locked(sel), k = SV.loc; tx(10, 163, GD.style[w->style], CYAN); bo(XB_);
      if (l == 1) fm(X("Catch %d kinds of fish first. You have %d."), w->kinds, kinds()); else if (l == 2) fm(X("You need the %s. See Shop, Boats."), GD.boat[w->boat].name); else if (l) fm(X("You need a %s rod. See Shop, Rods."), clsname(w->cls));
      else { SV.loc = (u8)sel; fm(X("%dF water"), water_temp(0)); SV.loc = (u8)k; txr(310, 163, XB_, PALE); bo(XB_); bs(w->note); }
      txw(10, 184, XB_, l ? ORANGE : WHITE, 37); break; }
    case SC_SHOP: foot(); txw(10, 166, ch(X("Every rod has a job.|Fast, strong or smooth.|Strong line does not save a soft lip. Match it to the fish.|What it bites, and what bites.|Small things that help all the time.|Boats open new waters."), sel), WHITE, 37); break;
    case SC_ITEMS: { int c = price(cat, sel) <= SV.coin; foot(); stats(cat, sel); if (!owned(cat, sel)) txr(310, 221, c ? X("Press: buy") : X("Not enough money"), c ? GOLD : GREY); break; }
    case SC_TACKLE: { int k = SV.loc, any = 0; foot(); stats(sel, worn(sel)); box(4, 100, 312, 52, INK, SLATE); for (int i = 0; i < NWATER; i++) if (GD.water[i].cls == style_cls(cls)) { SV.loc = (u8)i; break; }
      for (int i = 0; i < NSET && any < 2; i++) if (set_on(i)) { bo(XB_); fm(X("SET %s"), GD.set[i].name); tx(10, 104 + any * 23, XB_, GOLD); tx(18, 115 + any * 23, GD.set[i].note, WHITE); any++; } SV.loc = (u8)k;
      if (!any) txw(10, 106, X("No set yet. Some rods, lines and reels work well together."), LGREY, 37); txr(310, 221, X("Press: next   >>: style"), GOLD); break; }
    case SC_BOOK: { foot(); const Fish *f = FI(sel); int got = look(sel), m = medal(SV.f[sel].best); pool(8, 162, 104, 70, got < 3 ? BLUE : SLATE, got < 3 ? SKY : GREY); show_fish(60, 197, sel, 88, got);
      if (got < 3) { tx(118, 163, GD.rar[f->rar], f->rar == 4 ? GOLD : f->rar == 2 ? LILAC : CYAN); bo(LB_); fm(X("Best %w lb"), fish_w(sel, SV.f[sel].best)); put(118, 178, WHITE); tx(118, 193, mname(m), m == 4 ? PINK : m == 3 ? GOLD : m == 2 ? SILVER : COPPER); txr(310, 221, X("Press: more"), GOLD); }
      else likes(sel, 118, 163, 24);
      break; }
    case SC_FISH: { const Fish *f = FI(sel); pool(0, 16, SW, 84, BLUE, SKY); show_fish(160, 60, sel, 150, look(sel));
      box(4, 104, 312, 132, INK, SLATE); int y = txw(10, 109, f->note, CREAM, 37) + 3; bo(XB_); fm(X("Fights: ")); for (int i = 0; i < 5; i++) fm(X("%s%s"), GD.move[f->seq[i]].name, i < 4 ? X(", ") : X(".")); y = txw(10, y, XB_, WHITE, 37) + 3;
      if (SV.f[sel].n >= 3) { int st = GD.water[sel / 6].style, b = 0; while (!(f->lure >> b & 1)) b++; if (f->lure >> (b + 1)) b++; while (!(f->lure >> b & 1)) b++; likes(sel, 10, y, 37); bo(XB_); fm(X("%d-%dF  Takes a %s%s%s"), f->temp - f->tw, f->temp + f->tw, GD.lure[st * 4 + b].name, st == ST_LURE ? X(", ") : X(""), st == ST_LURE ? GD.cad[f->cad] : X("")); txw(10, y + 28, XB_, PALE, 37); }
      else txw(10, y, X("Catch three to learn what it likes."), GREY, 37);
      if (f->lip < 140) txr(310, 222, X("Tender mouth"), PINK); break; }
    case SC_OPT: foot(); txw(10, 164, ch(X("|Tells you what to do once a move has begun. The rod tells you sooner.|Turn the bars off and fight by feel: every fish pays a quarter more.|Name the fish before you see it. A right guess pays a quarter more.||Clears all your fish, tackle and money."), sel), WHITE, 37); break;
    case SC_REST: foot(); bo(XB_); bs(X("It is ")); bclock(); if (gad(G_BARO)) fm(X(". Next: %s"), GD.wx[SV.wxn]); txw(10, 166, XB_, WHITE, 37); break;
    case SC_HELP: box(8, 26, 304, 180, INK, SLATE); txw(18, 38, GD.help[shopsel], WHITE, 35); bo(LB_); fm(X("%d/%d"), shopsel + 1, NHELP); txc(160, 214, LB_, GOLD); break;
  }
}
static void draw_school(void) { HOLD_F; HOLD_C; /* the rod, showing each move */
  int t = clk % 4600, ph = t < 900 ? 0 : t < 1900 ? 1 : t < 3900 ? 2 : 0, pt = ph == 1 ? t - 900 : ph == 2 ? t - 1900 : t, run = sel == MV_RUN; if (sel == 0) ph = 0;
  F.pt = pt; F.bp = clk * 40 * (ph == 1 && run ? 2 : 1); F.an = pt / 9; F.dir = 1; F.pm = 0; F.loose = 0; F.it = 0; F.read = 0; setd(900 + (ph == 2 && run ? pt / 3 : 0)); F.X_ = ph == 2 && run ? pt / 16 : 0; F.sp = SV.loc * 6 + 2; F.ph = ph;
  backdrop(); static const u8 LD[NMOVE] = { 90, 200, 120, 210, 120, 120, 170, 130, 120 }; cues(F.sp, sel, ph, ph == 1 ? pt * 256 / 1000 : 256, pt, sel == MV_CIRCLE && ph ? 130 + isin(F.an + 64) / 2 : ph == 2 ? LD[sel] : 90); draw_line(C.ex, C.ey, WHITE); marks(C.ex, C.ey);
  draw_rod(); topbar(ch(X("Rod school|Rod school: the warning|Rod school: now!"), ph)); mlist();
  box(2, 194, 214, 44, INK, ph == 1 ? GOLD : ph == 2 ? RED : SLATE); txw(8, 198, ph == 2 ? GD.move[sel].todo : GD.move[sel].what, ph == 2 ? GOLD : WHITE, 25);
}
static void draw_card(void) { HOLD_F;
  const Fish *f = FI(F.sp); int k = F.it == 2 ? 0 : F.it ? 1 : cnew ? 2 : crec ? 3 : 4, y = 184; static const u8 KC[5] = { PINK, YELLOW, GOLD, WHITE, WHITE }; topbar(WT->name); box(12, 20, 296, 216, INK, k < 3 ? KC[k] : SLATE); pool(16, 40, 288, 89, k < 2 ? PURPLE : BLUE, k < 2 ? VIOLET : SKY);
  txc(160, 26, ch(X("PRISM! RAREST OF ALL|A SHINY!|NEW KIND!|NEW RECORD!|CAUGHT!"), k), KC[k]);
  show_fish(160, 86, F.sp, 110 + mini(60, F.pct / 2), F.it); if (F.it) for (int i = 0; i < 6; i++) { int x = 30 + (int)(hsh((u32)i, (u32)(clk / 400)) % 260), q = 46 + (int)(hsh((u32)i, (u32)(clk / 400 + 9)) % 74); hl(x - 3, x + 3, q, WHITE); vl(x, q - 3, q + 3, WHITE); }
  txc(160, 133, f->name, WHITE); bo(LB_); fm(X("%w lb  %s  %s"), fish_w(F.sp, F.pct), GD.rar[f->rar], mname(medal(F.pct))); txc(160, 148, LB_, PALE);
  bo(LB_); fm(X("Reads %d/%d   pays x%d.%d"), F.reads, F.moves, cmul / 100, cmul / 10 % 10); put(26, 167, LGREEN); bo(RB_); fm(X("$%d"), cval); txr(296, 167, RB_, GOLD);
  if (callr) { tx(26, y, callr > 0 ? X("You knew it! A quarter more.") : X("Not that one. Watch how it fights."), callr > 0 ? LGREEN : ORANGE); y += 14; } if (cord) { bo(LB_); fm(X("Wanted fish delivered: $%d"), cord); put(26, y, GOLD); y += 14; }
  if (y < 200) txw(26, y, f->note, LGREY, 34); if (SV.chain > 2) { bo(LB_); fm(X("%d in a row"), SV.chain); put(26, 220, CYAN); } txr(296, 220, X("Press"), WHITE);
}

/* ================= running it ================= */
static void new_order(void) {
  int w, n = 0; do w = rn(NWATER); while (locked(w) && ++n < 40); if (locked(w)) w = 0; do SV.osp = (u8)(w * 6 + rn(6)); while (FI(SV.osp)->rar == 4);
  SV.oneed = (u8)(FI(SV.osp)->rar == 2 ? 1 : 2 + rn(2)); SV.ohave = 0; SV.opay = (u32)(FI(SV.osp)->val * SV.oneed * 2 + 10); SV.oday = (u16)(SV.clock / 1440); dirty = 1;
}
static void clock_on(int min) {
  SV.clock += (u32)min; if (SV.wxt > min) SV.wxt = (u16)(SV.wxt - min);
  else { SV.wx = SV.wxn; static const u8 WW[12] = { 0, 0, 0, 1, 1, 1, 2, 2, 3, 4, 5, 5 }; SV.wxn = WW[rn(12)]; SV.wxt = (u16)(180 + rn(300)); }
  if (SV.oday != (u16)(SV.clock / 1440)) new_order(); SV.rng = rs;
}
static void go(int s) { scene = (u8)s; sel = 0; top = 0; snd(LSND_MENU); }
static void fresh(void) {
  memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.opt = O_COACH | O_GAUGE | O_CALL; SV.clock = 9 * 60; SV.own[0] = 1; SV.own[1] = 1; SV.own[2] = 1; SV.own[5] = 1; SV.own[3] = 0x111111; SV.coin = 20;
  SV.load[CL_FLY][0] = 4; SV.load[CL_ICE][0] = 8; SV.load[CL_SEA][0] = 12; SV.wxt = 200; SV.wxn = WX_CLOUD; SV.rng = rs; SV.osp = 1; SV.oneed = 2; SV.opay = 40; SV.oday = 0;
}
static void buy(int k, int i) {
  u32 p = price(k, i); if (owned(k, i)) { snd(LSND_DENY); return; } if (p > SV.coin) { snd(LSND_DENY); return; }
  SV.coin -= p; snd(LSND_BUY); dirty = 1;
  SV.own[k] |= 1u << i; if (k == TK_ROD) SV.load[GD.rod[i].cls][0] = (u8)i; if (k == TK_REEL || k == TK_LINE) SV.load[WT->cls][k] = (u8)i; if (k == TK_LURE) SV.bait[i / 4] = (u8)(i & 3);
}
static void menu_press(void) {
  switch (scene) {
    case SC_HOME: if (sel == 0) { go(SC_MAP); sel = SV.loc; } else if (sel == 1) { cls = GD.water[SV.loc].style; prevsc = SC_HOME; go(SC_TACKLE); } else if (sel == 2) go(SC_SHOP); else if (sel == 3) { prevsc = SC_HOME; go(SC_BOOK); sel = (i16)(SV.loc * 6); } else if (sel == 4) { prevsc = SC_HOME; go(SC_SCHOOL); clk = 0; } else if (sel == 5) go(SC_REST); else if (sel == 6) { shopsel = 0; go(SC_OPT); } else { shopsel = 0; go(SC_HELP); } break;
    case SC_MAP: if (locked(sel)) { snd(LSND_DENY); break; } SV.loc = (u8)sel; arrive(); scene = SC_PLAY; L.dep = 0; L.X = 0; ready(); snd(LSND_MENU); dirty = 1; break;
    case SC_SHOP: cat = (u8)sel; go(SC_ITEMS); break;
    case SC_ITEMS: buy(cat, sel); break;
    case SC_TACKLE: { u8 *q = sel == 3 ? &SV.bait[cls] : &SV.load[style_cls(cls)][sel]; int n = sel == 3 ? 4 : CNT[sel], i = *q; for (int k = 0; k < n; k++) { i = (i + 1) % n; if (sel == 0 && GD.rod[i].cls != style_cls(cls)) continue; if (owned(sel, sel == 3 ? cls * 4 + i : i)) break; } snd(i == *q ? LSND_DENY : LSND_MENU); *q = (u8)i; dirty = 1; break; }
    case SC_BOOK: if (SV.f[sel].n) { scene = SC_FISH; snd(LSND_MENU); } else snd(LSND_DENY); break;
    case SC_FISH: scene = SC_BOOK; snd(LSND_MENU); break;
    case SC_OPT: snd(LSND_MENU); dirty = 1; if (sel < 5) { SV.opt ^= (u8)(1 << sel); shopsel = 0; } else if (shopsel) { fresh(); arrive(); go(SC_HOME); } else shopsel = 1; break;
    case SC_REST: { static const u8 HR[4] = { 5, 12, 17, 21 }; int d = (HR[sel] * 60 - (int)(SV.clock % 1440) + 1440) % 1440; if (d < 10) d += 1440; while (d > 0) { clock_on(mini(d, 60)); d -= 60; } set_palette(); go(SC_HOME); dirty = 1; break; }
    case SC_HELP: snd(LSND_MENU); if (++shopsel >= NHELP) { go(SC_HOME); sel = 7; } break;
    case SC_PAUSE: if (sel == 0) { scene = SC_PLAY; snd(LSND_MENU); } else if (sel == 1) { cls = WT->style; prevsc = SC_PAUSE; go(SC_TACKLE); } else if (sel == 2) { prevsc = SC_PAUSE; go(SC_BOOK); sel = (i16)(SV.loc * 6); } else if (sel == 3) { prevsc = SC_PAUSE; go(SC_SCHOOL); clk = 0; } else { go(SC_HOME); } break;
    case SC_CALL: if (sel < 3) { if (copt[sel] == F.sp) { int b = cval / 4 + 1; callr = 1; cval += b; SV.coin += (u32)b; SV.earned += (u32)b; SV.f[F.sp].fl |= FL_CALLED; } else callr = -1; } dirty = 1; go(SC_CARD); L.t = 0; break;
    case SC_CARD: scene = SC_PLAY; ready(); snd(LSND_MENU); break;
    case SC_SCHOOL: clk = 900; break;
  }
}
static void menu_back(void) {
  snd(LSND_MENU);
  switch (scene) { case SC_HOME: case SC_CALL: case SC_CARD: break; case SC_PAUSE: scene = SC_PLAY; break; case SC_ITEMS: go(SC_SHOP); sel = cat; break; case SC_FISH: scene = SC_BOOK; break;
    case SC_TACKLE: case SC_BOOK: case SC_SCHOOL: { int a = scene; go(prevsc); sel = prevsc == SC_HOME ? a == SC_TACKLE ? 1 : a == SC_BOOK ? 3 : 4 : a == SC_TACKLE ? 1 : a == SC_BOOK ? 2 : 3; if (prevsc == SC_PAUSE && a == SC_TACKLE) ready(); break; }
    default: { int a = scene; go(SC_HOME); sel = a == SC_MAP ? 0 : a == SC_SHOP ? 2 : a == SC_REST ? 5 : a == SC_OPT ? 6 : 7; } }
}
static u32 pbtn; static int shown = -1; static int wacc, macc, msacc, mins;
void ls_init(uint32_t seed) { rs = seed | 1; build_font(); valid = 0; pbtn = 0; wacc = macc = msacc = mins = 0; scene = SC_HOME; sel = top = 0; ps = PS_READY; fresh(); arrive(); L.D = 0; }
void ls_wheel(int n) { wacc += n; }
void ls_tick_ms(uint32_t b, int ms) {
  ms = clampi(ms, 0, 100); u32 pr = b & ~pbtn; pbtn = b; tap = (pr & (LS_CENTER | LS_PLAY)) != 0; int wh = wacc; wacc = 0; clk += ms; if (clk > 0x3fffffff) clk = 0; gwheel = gwheel * 3 / 4 + wh; if (!wh && absi(gwheel) < 3) gwheel = 0;
  if (msgt > 0) msgt -= ms;
  if (scene == SC_PLAY) {
    if (pr & LS_LEFT) { go(SC_PAUSE); goto draw; }
    /* wheel speed in turns a second x256, smoothed over about a tenth of a second */
    if (ms > 0) { int raw = clampi(wh * 16000 / 3 / ms, -1100, 1100); int k = mini(256, ms * 256 / 110); int d = (raw - Rs) * k / 256; Rs += d ? d : raw > Rs ? 1 : raw < Rs ? -1 : 0; }
    rang += wh * 256 / 48 / 2; { static int ca; ca += absi(wh); if (ca >= 8) { ca = 0; if (ps >= PS_WAIT && ps <= PS_FIGHT && WT->style != ST_TROLL) snd(LSND_CLICK); } }
    mins += ms * 5 / 4; while (mins >= 1000) { mins -= 1000; clock_on(1); } SV.secs += (u32)ms;
    int p0 = tap; if (ps == PS_FIGHT) { play(0); msacc += ms; while (msacc >= 16 && ps == PS_FIGHT) { msacc -= 16; fstep(); } if (ps != PS_FIGHT) msacc = 0; }
    else { msacc += ms; int w = wh; while (msacc >= 16) { msacc -= 16; int o = ps; L.t += 16; play(w); w = 0; tap = 0; if (ps != o || scene != SC_PLAY) { msacc = 0; break; } } if (msacc && w) wacc += w; if (msacc && tap && p0) pbtn &= ~(u32)(LS_CENTER | LS_PLAY); }
  } else {
    macc += wh; nav = macc / 4; macc -= nav * 4; int n = count();
    if (nav && n > 1) { sel = (i16)(scene == SC_BOOK ? clampi(sel + nav, 0, n - 1) : (sel + nav % n + n) % n); snd(LSND_MENU); if (scene == SC_OPT) shopsel = 0; if (scene == SC_SCHOOL) clk = 0; }
    if (nav && scene == SC_HELP) { shopsel = (u8)clampi(shopsel + (nav > 0 ? 1 : -1), 0, NHELP - 1); snd(LSND_MENU); }
    if (nav && scene == SC_FISH) { int i = sel, d = nav > 0 ? 1 : -1; do i += d; while (i >= 0 && i < NFISH && !SV.f[i].n); if (i >= 0 && i < NFISH) sel = (i16)i; }
    if (scene == SC_CALL || scene == SC_CARD) { L.t += ms; if (scene == SC_CARD && cshow < 600) { cshow += ms; tap = 0; } if (scene == SC_CALL && cshow < 500) { cshow += ms; tap = 0; } }
    if (tap) menu_press(); else if (pr & LS_LEFT) menu_back();
    else if (pr & LS_RIGHT) { snd(LSND_MENU); if (scene == SC_BOOK) sel = (i16)((sel / 6 + 1) % NWATER * 6); else if (scene == SC_TACKLE) { int k = 0; do cls = (u8)((cls + 1) % NSTYLE); while (!has_rod(style_cls(cls)) && ++k < 9); } else if (scene == SC_HOME) { prevsc = SC_HOME; go(SC_BOOK); } }
  }
draw:
#ifdef LS_TEST
  { extern int lst_blind; if (lst_blind) return; }
#endif
  drawn++;
  if (scene == SC_PLAY || scene == SC_PAUSE || scene == SC_CALL) { draw_play(); hud(); if (scene != SC_PLAY) { if (scene == SC_CALL) { box(66, 68, 188, 20, INK, GOLD); txc(160, 73, X("What have you got?"), GOLD); } mlist(); } }
  else if (scene == SC_CARD) draw_card(); else if (scene == SC_SCHOOL) draw_school();
  else if (shown != scene || pr || nav || !valid || ((scene == SC_BOOK || scene == SC_FISH) && SV.f[sel].fl & FL_PRISM)) draw_menu(); else drawn--; /* still pictures are drawn once */
  shown = scene;
}
#ifndef LS_B6
void ls_tick(uint32_t b, float dt) { ls_tick_ms(b, (int)(dt * 1000.f + 0.5f)); }
#endif
const uint8_t *ls_framebuffer(void) { return fb; }
const uint32_t *ls_palette(void) { return M.pal; }
const uint16_t *ls_palette565(void) { return M.p565; }
int ls_next_sound(void) { if (sh_ == st_) return 0; int s = sq[sh_]; sh_ = (u8)((sh_ + 1) & 15); return opt(O_MUTE) ? 0 : s; }
int ls_music(void) { return scene >= SC_PAUSE ? 2 + SV.loc : 1; }
int ls_tone(void) { return scene == SC_PLAY && ps == PS_FIGHT && F.ph + 1 && !opt(O_MUTE) ? clampi(F.T * 255 / maxi(1, F.S * (100 - F.fr) / 100), 0, 255) : 0; }
void ls_force_full(void) { valid = 0; }
#define HM(v) h = (h ^ (v)) * 0x9E3779B1u; h ^= h >> 15
int ls_dirty_rects(LsRect *o, int max) {
  int n = 0, full = !valid; valid = 1; if (!drawn && !full) return 0; drawn = 0; /* a still menu costs nothing */
  for (int ty = 0; ty < TCY; ty++) { int run = -1;
    for (int t = 0; t <= TCX; t++) { int ch = 0;
      if (t < TCX) { u32 h = 2166136261u; const u8 *p = fb + ty * TH_ * SW + t * TW_; for (int r = 0; r < TH_; r++, p += SW) { const u32 *w = (const u32 *)(const void *)p; HM(w[0]); HM(w[1]); HM(w[2]); HM(w[3]); } u32 *s = &M.tile[ty * TCX + t]; ch = *s != h; *s = h; }
      if (ch && run < 0) run = t;
      if (!ch && run >= 0) { LsRect q = { (uint16_t)(run * TW_), (uint16_t)(ty * TH_), (uint16_t)((t - run) * TW_), TH_ }; run = -1; int k; for (k = 0; k < n; k++) if (o[k].x == q.x && o[k].w == q.w && o[k].y + o[k].h == q.y) { o[k].h = (uint16_t)(o[k].h + TH_); break; } if (k < n) continue;
        if (n < max) o[n++] = q; else { LsRect *l = &o[max - 1]; int x0 = mini(l->x, q.x), x1 = maxi(l->x + l->w, q.x + q.w); l->x = (uint16_t)x0; l->w = (uint16_t)(x1 - x0); l->h = (uint16_t)(q.y + TH_ - l->y); } }
    } }
  if (full && max > 0) { o[0].x = o[0].y = 0; o[0].w = SW; o[0].h = SH; return 1; }
  return n;
}
uint8_t *ls_save_data(void) { return (uint8_t *)&SV; }
uint32_t ls_save_size(void) { return sizeof SV; }
int ls_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int ls_load(const uint8_t *d, uint32_t n) {
  if (n != sizeof SV) return 0; Save t; memcpy(&t, d, sizeof t); if (t.magic != MAGIC || t.ver != VER) return 0;
  if (t.loc >= NWATER || t.wx >= NWX || t.wxn >= NWX || t.osp >= NFISH || t.chsp >= NFISH) return 0;
  t.own[0] |= 1; t.own[1] |= 1; t.own[2] |= 1; t.own[5] |= 1; t.own[3] |= 0x111111;
  for (int c = 0; c < NCLASS; c++) { if (t.load[c][0] >= NROD || GD.rod[t.load[c][0]].cls != c) t.load[c][0] = (u8)(c * 4); if (t.load[c][1] >= NREEL) t.load[c][1] = 0; if (t.load[c][2] >= NLINE) t.load[c][2] = 0; }
  for (int s = 0; s < NSTYLE; s++) t.bait[s] &= 3;
  memcpy(&SV, &t, sizeof t); if (SV.rng) rs = (SV.rng ^ (rs << 1)) | 1; scene = SC_HOME; sel = top = 0; arrive(); return 1;
}
#ifdef LS_B6
unsigned b6_bind(unsigned char *m) {
  unsigned at = (sizeof(Mem) + 15) & ~15u; mp = (Mem *)(void *)m;
#ifdef __riscv
  vm_image = m + at; at += VM_IMAGE + VM_STACK;
#endif
  return at;
}
#endif
#ifdef LS_TEST
#include "test/hooks.c"
#endif
