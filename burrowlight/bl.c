/* Burrowlight engine. See bl.h. Plain C99, single file, no libc, no heap. */
#include "bl.h"
#ifdef BL_TEST
#include <stdio.h>
#include <stdlib.h>
static int getenv_dbg(void) { return getenv("BOTDBG") != 0; }
#endif
#include <stddef.h>
#pragma GCC diagnostic ignored "-Wunused-function"
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);

#if defined(BL_FREESTANDING)
void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#endif

typedef uint8_t u8; typedef int8_t i8; typedef int16_t i16; typedef uint16_t u16; typedef int32_t i32; typedef uint32_t u32;

/* B6: the engine is split in two (see "Changes for B6" in ORIGINAL.md).
 * BL_HOT  pixel, tile and light loops, compiled into the app slot.
 * BL_COLD rules, menus, shops and screens, compiled by gendata.py into data.bin
 *         and run by the interpreter in vm.h.
 * Without either setting (desktop builds) the file holds both, as before. */
#if !defined(BL_HOT) && !defined(BL_COLD)
#define BL_HOT 1
#define BL_COLD 1
#define BL_IMPORT static
#elif defined(BL_HOT)
#define BL_COLD 0
#define BL_IMPORT static __attribute__((used))
#else
#define BL_HOT 0
#define BL_IMPORT
#endif

/* ================= math ================= */
#define PI 3.14159265f
#define TAU 6.2831853f
#define D2R 0.017453293f
#define G 9.8f
static float fabs_(float x) { return x < 0 ? -x : x; }
static float floor_(float x) { return __builtin_floorf(x); }
static float sqrt_(float x) { return x > 0 ? __builtin_sqrtf(x) : 0; }
static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static int mini(int a, int b) { return a < b ? a : b; }
static int maxi(int a, int b) { return a > b ? a : b; }
static float signf(float x) { return x > 0 ? 1.f : x < 0 ? -1.f : 0.f; }
static float wrap(float a) { return a - TAU * floor_((a + PI) / TAU); }
static float sin_(float x) {
  x = wrap(x);
  if (x > PI * 0.5f) x = PI - x; else if (x < -PI * 0.5f) x = -PI - x;
  float x2 = x * x;
  return x * (1.f - x2 * (1.f / 6 - x2 * (1.f / 120 - x2 * (1.f / 5040 - x2 / 362880.f))));
}
static float cos_(float x) { return sin_(x + PI * 0.5f); }
static float atan_(float z) { float z2 = z * z; return z * (0.9998660f + z2 * (-0.3302995f + z2 * (0.1801410f + z2 * (-0.0851330f + z2 * 0.0208351f)))); }
static float atan2_(float y, float x) {
  if (x == 0 && y == 0) return 0;
  if (fabs_(y) <= fabs_(x)) { float a = atan_(y / x); if (x < 0) a += (y >= 0 ? PI : -PI); return a; }
  return (y > 0 ? PI * 0.5f : -PI * 0.5f) - atan_(x / y);
}
static float exp_(float x) {
  if (x < -80) return 0; if (x > 80) x = 80;
  float t = x * 1.4426950409f, fi = floor_(t), f = t - fi; int i = (int)fi;
  if (i < -126) return 0;
  float p = 1 + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * 0.0013333f))));
  union { float f; i32 i; } u; u.f = p; u.i += i * 8388608; return u.f;
}
static float log_(float x) {
  union { float f; i32 i; } u; u.f = x; float e = (float)(((u.i >> 23) & 255) - 127); u.i = (u.i & 0x007fffff) | 0x3f800000;
  float m = u.f, t = (m - 1) / (m + 1), t2 = t * t; return e * 0.6931472f + 2 * t * (1 + t2 * (1.f / 3 + t2 * (0.2f + t2 / 7.f)));
}
static float hyp(float x, float y) { return sqrt_(x * x + y * y); }
enum { INK, NIGHT, SLATE, STEEL, GREYB, LGREY, WHITE, DBROWN, BROWN, TAN, SAND, DRED, RED, ORANGE, YELLOW, PYELLOW,
  DGREEN, GREEN, LGREEN, DBLUE, BLUE, SKY, PSKY, CYAN, DMAG, PURPLE, PINK, RGREY, RDARK, DESERT, DIRT, LILAC, CLEAR = 255 };
/* ================= strings ================= */
static char *scat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; return d; }
static void sputi(char *d, i32 v, int commas) {
  char t[16]; int n = 0, neg = v < 0; u32 u = neg ? (u32)(-v) : (u32)v;
  do { if (commas && n && (n % 4 == 3)) t[n++] = ','; t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
  while (*d) d++; if (neg) *d++ = '-'; while (n) *d++ = t[--n]; *d = 0;
}
static void sputu(char *d, u32 u) { char t[16]; int n = 0; do { if (n && (n % 4 == 3)) t[n++] = ','; t[n++] = (char)('0' + u % 10); u /= 10; } while (u); while (*d) d++; while (n) *d++ = t[--n]; *d = 0; }
static void smoney(char *d, u32 v) { scat(d, "$"); sputu(d, v); }
static void sdist(char *d, float m) {
  if (m < 0) m = 0;
  if (m < 1000) { sputi(d, (i32)(m + 0.5f), 0); scat(d, " M"); return; }
  if (m < 10000) { i32 t = (i32)(m / 100 + 0.5f); sputi(d, t / 10, 0); if (t % 10) { scat(d, "."); sputi(d, t % 10, 0); } scat(d, " KM"); return; }
  sputi(d, (i32)(m / 1000 + 0.5f), 1); scat(d, " KM");
}

/* ================= game data ================= */
#define WW 40            /* world width in tiles */
#define WH 520           /* world depth in tiles (2 m each) */
#define TS 16
#define BELL_ROW 498
#define METRES(r) ((r) * 2)
enum { T_AIR, T_DIRT, T_ROCK, T_SLAB, T_BEDROCK, T_GAS, T_WATER, T_MAGMA, T_CHEST, T_CELL, T_RELIC, T_ROOT, T_GLOW, T_RUBBLE, T_ORE };
#define NORE 9
#define DWIN 192          /* rows of the endless deep kept in memory */
#define CAMP_EVERY 100
#define CAMP_OFF 40
typedef struct { const char *name; u16 val; i16 r0, r1; u8 c1, c2; } Ore;
static const Ore ORES[NORE] = {
  { "Copper bead", 15, 0, 130, ORANGE, BROWN }, { "Tin knot", 35, 12, 180, LGREY, GREYB },
  { "Amberdrop", 80, 50, 250, YELLOW, ORANGE }, { "Jadeleaf", 180, 105, 310, LGREEN, GREEN },
  { "Silverthread", 400, 165, 370, WHITE, PSKY }, { "Moonpearl", 850, 235, 430, LILAC, PINK },
  { "Sunstone", 1800, 305, 495, RED, YELLOW }, { "Starglass", 4000, 385, 497, CYAN, WHITE },
  { "Echo crystal", 9000, 540, 32000, PINK, PURPLE } };
typedef struct { const char *name; i16 r0; u8 base, dark, speck, back, back2; } Layer;
#define NLAYER 8 /* layers of the hill; the endless deep cycles 4 more */
static const Layer LAYERS[NLAYER + 4] = {
  { "Topsoil", 0, BROWN, DBROWN, TAN, DBROWN, INK }, { "Clay beds", 40, DESERT, BROWN, SAND, DBROWN, INK },
  { "Rootwood", 95, DIRT, DBROWN, BROWN, INK, DBROWN }, { "Sunken caves", 155, STEEL, SLATE, GREYB, NIGHT, INK },
  { "Glowworm grotto", 220, DMAG, NIGHT, PURPLE, INK, NIGHT }, { "Fossil deep", 285, RGREY, RDARK, LGREY, INK, RDARK },
  { "Ember vents", 355, DBROWN, INK, DRED, INK, DRED }, { "Bell hollow", 430, DBLUE, NIGHT, BLUE, INK, NIGHT },
  { "Crystal roots", 520, SLATE, NIGHT, CYAN, INK, NIGHT }, { "Mirror caves", 620, STEEL, SLATE, PSKY, INK, SLATE },
  { "Starfall seam", 720, NIGHT, INK, PYELLOW, INK, SLATE }, { "Hollow hum", 820, DMAG, INK, PINK, INK, NIGHT } };
#define WH_DEEP 520
static u32 world_seed(void);
static int layer_of(int r) { if (r >= WH_DEEP) return NLAYER + ((r - WH_DEEP) / 100 + (int)(world_seed() >> 5)) % 4; /* the deep's biome order differs per world */ int l = 0; for (int i = 0; i < NLAYER; i++) if (r >= LAYERS[i].r0) l = i; return l; }
static int deep_level(int r) { return r < WH_DEEP ? 0 : 1 + (r - WH_DEEP) / 100; }
typedef struct { const char *name, *story; } Relic;
static const Relic RELICS[NLAYER] = {
  { "Wind-up songbird", "It still chirps when you shake it." },
  { "Clay whistle", "Blow it and the worms come to listen." },
  { "First digger's lantern", "Someone dug here long before you." },
  { "Bottle with a map", "The map shows a bell, far below." },
  { "Glowworm in a jar", "It glows brighter the deeper you go." },
  { "Giant newt's tooth", "Big. Very big. Do not think about it." },
  { "Ember-forged key", "Warm to the touch, it opens nothing yet." },
  { "Bellmaker's hammer", "The handle reads: to wake the springs." } };

enum { U_DRILL, U_HULL, U_BATT, U_FAN, U_CARGO, U_LAMP, U_CHASSIS, U_SENSE, U_COOL, U_SPRING, U_SEAL, U_PRESS, U_RECYC, NU };
#define M0 U_SENSE /* first module */
#define NMOD (NU - M0)
typedef struct { const char *name; int n; const char *tiers[7]; float val[7]; u32 cost[7]; } Up;
static const Up UPS[NU] = {
  { "Drill", 7, { "Hand auger", "Spade bit", "Twin auger", "Tooth crown", "Diamond tip", "Thermal bore", "Bellcutter" }, { 1, 1.6f, 2.4f, 3.4f, 4.6f, 6.2f, 8.5f }, { 0, 220, 1000, 3800, 13000, 40000, 115000 } },
  { "Hull", 7, { "Tin shell", "Riveted tin", "Copper plate", "Iron plate", "Steel ribs", "Bronze armor", "Bellmetal" }, { 30, 45, 65, 90, 125, 170, 230 }, { 0, 160, 650, 2400, 7500, 21000, 58000 } },
  { "Battery", 7, { "Jam jar cells", "Lantern cells", "Twin cells", "Brass bank", "Glow battery", "Ember core", "Spring heart" }, { 12, 18, 26, 37, 52, 72, 100 }, { 0, 180, 720, 2700, 8200, 25000, 66000 } },
  { "Fan", 6, { "Pedal fan", "Clockwork fan", "Steam fan", "Twin rotor", "Jet fan", "Storm rotor" }, { 560, 640, 740, 860, 1000, 1180 }, { 0, 260, 1150, 4200, 14000, 42000 } },
  { "Cargo", 7, { "Picnic basket", "Mail sack", "Barrel", "Crate rack", "Ore wagon", "Cargo hold", "Vault bay" }, { 6, 9, 13, 18, 24, 32, 42 }, { 0, 170, 680, 2500, 7800, 23000, 62000 } },
  { "Lamp", 6, { "Candle", "Oil lamp", "Glow jar", "Carbide lamp", "Floodlight", "Sunbeam" }, { 2.5f, 3.2f, 4, 5, 6.2f, 7.5f }, { 0, 130, 550, 2100, 7200, 22000 } },
  { "Chassis", 5, { "Pram frame", "Cart frame", "Crawler frame", "Tank frame", "Bell frame" }, { 1, 2, 2, 3, 3 }, { 0, 900, 4200, 16000, 52000 } },
  { "Ore sense", 5, { "None", "Dowsing rod", "Echo pinger", "Ore radar", "Deep sonar" }, { 0, 3.5f, 5, 7, 10 }, { 0, 450, 2200, 8500, 29000 } },
  { "Cooler", 4, { "None", "Wet towel", "Coolant loop", "Frost core" }, { 1, 0.5f, 0.25f, 0 }, { 0, 3200, 12500, 41000 } },
  { "Springs", 4, { "None", "Bed springs", "Shock legs", "Gel bumpers" }, { 1, 0.5f, 0.2f, 0 }, { 0, 650, 3200, 12500 } },
  { "Seal", 3, { "None", "Wax seal", "Rubber skin" }, { 1, 0.4f, 0 }, { 0, 1600, 8200 } },
  { "Ore press", 5, { "None", "Hand press", "Polisher", "Gem cutter", "Jeweler bench" }, { 1, 1.1f, 1.2f, 1.32f, 1.45f }, { 0, 1300, 5200, 18500, 61000 } },
  { "Recycler", 4, { "None", "Drip catcher", "Heat siphon", "Perpetual coil" }, { 0, 0.25f, 0.45f, 0.65f }, { 0, 1100, 5200, 20500 } } };
/* the core rig parts keep upgrading past their named tiers (+1, +2...), so the deep never runs out of goals */
#define EXTRA_MAX 11
static int extendable(int k) { return k == U_DRILL || k == U_HULL || k == U_BATT || k == U_FAN || k == U_CARGO; }
static int lv_max(int k) { return UPS[k].n - 1 + (extendable(k) ? EXTRA_MAX : 0); }
static float pw(float b, int e) { float r = 1; while (e-- > 0) r *= b; return r; }
static float upv(int k, int l) {
  int n = UPS[k].n; if (l < n) return UPS[k].val[l]; int e = l - (n - 1); float v = UPS[k].val[n - 1];
  switch (k) { case U_DRILL: return v * pw(1.3f, e); case U_HULL: case U_BATT: return v * pw(1.25f, e); case U_FAN: return v + 70.f * e; case U_CARGO: return v + 8.f * e; }
  return v;
}
static u32 upcost_raw(int k, int l) { int n = UPS[k].n; if (l < n) return UPS[k].cost[l]; return (u32)(UPS[k].cost[n - 1] * pw(2.4f, l - (n - 1))); }
static void tier_name(char *b, int k, int l) { b[0] = 0; int n = UPS[k].n; if (l < n) { scat(b, UPS[k].tiers[l]); return; } scat(b, UPS[k].tiers[n - 1]); scat(b, " +"); sputi(b, l - (n - 1), 0); }
/* five click wheel control styles; the player switches between them in the pause menu or at Home */
#define NCTRL 5
enum { CT_CLASSIC, CT_AIM, CT_BUTTONS, CT_CRUISE, CT_TOGGLE };
typedef struct { const char *name, *what, *drive, *drill, *fly, *misc, *tipDrive, *tipDrill, *tipFly, *tipItems; } Ctrl;
static const Ctrl CTRLS[NCTRL] = {
  { "Classic", "Spin to drive, hold buttons to drill and fly",
    "Spin the wheel: drive left or right (4 clicks = 1 tile)", "Hold centre: drill down", "Hold play: fan up to fly", ">>: items    <<: pause and map",
    "Spin the wheel to drive left and right", "Hold centre to drill down (not on stone slabs)", "Hold play to fly up with your fan", ">> opens your items, << pauses" },
  { "Aim", "Spin points an arrow, hold centre to go that way",
    "Spin the wheel: point the arrow left, up, right or down", "Hold centre: go where the arrow points (dig or fly)", "Hold play: fan up to fly from any aim", ">>: items    <<: pause and map",
    "Spin to point the arrow, hold centre to go that way", "Point the arrow down and hold centre to drill", "Point the arrow up and hold centre, or hold play, to fly", ">> opens your items, << pauses" },
  { "Buttons", "Hold << and >> to drive, spin for items",
    "Hold << or >>: drive left or right", "Hold centre: drill down", "Hold play: fan up to fly", "Spin the wheel: items    << and >> together: pause",
    "Hold << or >> to drive left and right", "Hold centre to drill down (not on stone slabs)", "Hold play to fly up with your fan", "Spin the wheel for items, press << and >> together to pause" },
  { "Cruise", "A small spin starts driving, it keeps going",
    "Spin a little: start driving that way and keep going", "Spin back or press centre: stop    Hold centre: drill down", "Hold play: fan up to fly", ">>: items    <<: pause and map",
    "Spin a little to start driving, centre stops you", "Stop, then hold centre to drill down", "Hold play to fly up with your fan", ">> opens your items, << pauses" },
  { "Toggle", "Tap to switch drilling and the fan on, no holding",
    "Spin the wheel: drive left or right (4 clicks = 1 tile)", "Tap centre: keep drilling down, tap again to stop", "Tap play: fan on, tap again: fan off", ">>: items    <<: pause and map",
    "Spin the wheel to drive left and right", "Tap centre to keep drilling down, tap again to stop", "Tap play to switch the fan on, tap again to switch it off", ">> opens your items, << pauses" } };
static const char *MOD_DOES[NMOD] = { "Shows ore through the dark", "Less heat and magma damage", "Less damage from falls",
  "Less damage from water pockets", "Ore sells for more", "Drilling gives charge back" };
enum { K_PROSPECT, K_LIGHTHOUSE, K_STEAM, K_FEATHER, K_EFFICIENT, K_TANK, K_HAULER, K_HOTROD, NCOMBO };
typedef struct { const char *name, *need, *does; } Combo;
static const Combo COMBOS[NCOMBO] = {
  { "Prospector", "Ore sense and ore press fitted", "Ore +15% more, sense reaches 2 tiles further" },
  { "Lighthouse", "Ore sense fitted, lamp 4+", "Sense also shows chests, relics and hazards" },
  { "Steam engine", "Seal and cooler fitted", "Water and magma pockets refill 20% charge" },
  { "Featherfall", "Springs fitted, fan 3+", "The fan uses 40% less charge" },
  { "Clean cut", "Recycler fitted, drill 4+", "Drilling is 20% faster" },
  { "Tank", "Springs fitted, hull 5+", "Rocks and gas do half damage" },
  { "Hauler", "Ore press fitted, cargo 4+", "4 more cargo slots" },
  { "Hot rod", "Cooler fitted, drill 5+", "Drill 35% faster below 710 M" } };

enum { I_CELL, I_PATCH, I_BLAST, I_BALLOON, I_POST, NI };
typedef struct { const char *name, *does; u16 price; } ItemDef;
static const ItemDef ITEMS[NI] = {
  { "Spare cell", "Refills half your charge", 70 }, { "Patch kit", "Repairs 40% of your hull", 90 },
  { "Blast charge", "Clears the 3x3 around you, even rock", 160 }, { "Lift balloon", "Floats you up to the village", 320 },
  { "Way post", "Plant it, then ride the lift down to it", 260 } };
#define ITEM_MAX 5

enum { B_PIT, B_MARKET, B_WORKSHOP, B_STORE, B_BOARD, B_LIFT, B_HOME, NBLD };
static const i8 BX[NBLD] = { 1, 6, 11, 24, 28, 32, 36 }; /* left tile of each 3-wide building */
static const char *BNAME[NBLD + 1] = { "Pit stop", "Market", "Workshop", "Store", "Notice board", "Lift", "Home", "Camp lift" };
#define START_TX 19

enum { E_NONE, E_RICH, E_BLOOM, E_TREMOR, E_CHEAP, E_RUSH, E_THIN, E_BARGAIN, NEV };
static const char *EV_NAME[NEV] = { "", "Rich vein", "Glowworm bloom", "Tremor day", "Cheap charge", "Market rush", "Thin air", "Bargain day" };
static const char *EV_DOES[NEV] = { "", "x2", "Lamp reaches 2 tiles further", "Rocks shake loose, chests pay double", "Pit stop is half price",
  "All ore sells for 25% more", "Fan uses 30% more charge, ore +40%", "Workshop is 15% off" };

enum { J_DELIVER, J_DEPTH, J_TRIPCASH, J_CHEST, J_DIG, NJK };
typedef struct { u8 kind, arg, done, pad; u16 need, have; u32 reward; } Job;

#define NTIP 6
enum { TIP_DRIVE = 1, TIP_DRILL = 2, TIP_FLY = 4, TIP_SELL = 8, TIP_ITEMS = 16, TIP_DOOR = 32 };

typedef struct {
  u32 magic, ver, seed, cash, earned, playT, day, dugN, chests, rescues, bestTrip;
  u8 lv[NU], equip, items[NI], tips, mute, started, relics, event, eventOre, season, bellRung, lowfx;
  i32 maxRow, wayRow, deepTop; i16 milestone, wayX, campMax, ctrl; /* ctrl: which of the 5 control styles */
  float px, py, fuel, hull, playFrac;
  u8 cargo[NORE]; u32 cargoV[NORE];
  Job jobs[3];
  u32 tripSold; u16 tripDug, pad2;
  u16 oreSold[NORE];
  u8 dug[WW * WH / 8];
  u8 ddug[WW * DWIN / 8]; /* dug tiles of the deep window, ring by row */
} Save;
/* ================= runtime state ================= */
enum { SC_TITLE, SC_STORY, SC_MINE, SC_BLD, SC_PAUSE, SC_ITEMS, SC_MAP, SC_NOTE, SC_ENDING, SC_HELP };
typedef struct {
  float x, y, vx, vy, drive, drillT, drillDur, sx0, sy0, hurtT, fallV, fanAnim, idleT, riseT, heatT, warnT, lastY;
  int ground, face, drilling, dtx, dty, ddir, rising, onSurface, door, flying, blocked, fan, aim, aimAcc, cruise, fanOn, autoDig;
} Rig;
/* The state both halves use. b6_bind puts it in the app's work memory. */
typedef struct {
  Save SV_; Rig P_; float T_; int icx_, icy_; /* integer camera */
  u32 tileHash_[(BL_W / 16) * (BL_H / 16)]; int tilesValid_;
  u8 MED_[65][10], lightL_[61][81];           /* light per 4x4 block, 0 dark .. 16 lit */
  u32 genSeed; u8 genRelics, genBell; i16 genRow[128]; u8 gen[128][WW]; /* generated tiles, 0 = not yet */
  i8 hill[WW * TS]; int hillReady;            /* far hills' outline, by world column */
  u8 fb_[BL_W * BL_H];
} St;
static St *st;
#define SV (st->SV_)
#define P (st->P_)
#define T (st->T_)
#define icx (st->icx_)
#define icy (st->icy_)
#define tileHash (st->tileHash_)
#define tilesValid (st->tilesValid_)
#define MED (st->MED_)
#define lightL (st->lightL_)
#define fb (st->fb_)
static u32 world_seed(void) { return SV.seed; }
static int camp_floor(int k) { return WH_DEEP + k * CAMP_EVERY + CAMP_OFF; } /* row of the camp's floor tiles */
static int camp_of_row(int r) { if (r < WH_DEEP) return -1; int k = (r - WH_DEEP) / CAMP_EVERY, f = camp_floor(k); return r >= f - 4 && r <= f ? k : -1; }
enum { B_CAMPLIFT = 7 };
static const i8 CBX[4] = { 4, 9, 26, 32 }; static const i8 CBT[4] = { 0 /*pit*/, 1 /*market*/, 2 /*workshop*/, B_CAMPLIFT };
static int in_window(int ty) { return ty >= SV.deepTop && ty < SV.deepTop + DWIN; }
static int dug_get(int i) { return (SV.dug[i >> 3] >> (i & 7)) & 1; }
static int ddug_get(int r, int x) { int i = (r % DWIN) * WW + x; return (SV.ddug[i >> 3] >> (i & 7)) & 1; }
static int is_dug(int tx, int ty) { if (tx < 0 || tx >= WW || ty < 0) return 0; if (ty < WH) return dug_get(ty * WW + tx); return in_window(ty) && ddug_get(ty, tx); }
#define HW 7.0f   /* rig half width  */
#define HH 7.5f   /* rig half height */
#if BL_HOT
/* ================= drawing ================= */
static const u8 BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
BL_IMPORT void pset(int x, int y, int c) { if ((unsigned)x < (unsigned)BL_W && (unsigned)y < (unsigned)BL_H) fb[y * BL_W + x] = (u8)c; }
BL_IMPORT void hline(int x0, int x1, int y, int c) {
  if ((unsigned)y >= (unsigned)BL_H) return; if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
  x0 = maxi(0, x0); x1 = mini(BL_W - 1, x1); u8 *p = fb + y * BL_W; for (int x = x0; x <= x1; x++) p[x] = (u8)c;
}
BL_IMPORT void rectf(int x, int y, int w, int h, int c) { for (int j = 0; j < h; j++) hline(x, x + w - 1, y + j, c); }
BL_IMPORT void recto(int x, int y, int w, int h, int c) { hline(x, x + w - 1, y, c); hline(x, x + w - 1, y + h - 1, c); for (int j = 0; j < h; j++) { pset(x, y + j, c); pset(x + w - 1, y + j, c); } }
BL_IMPORT void ditherh(int x0, int x1, int y, int c1, int c2, int lvl) { /* lvl 0..16: share of c2 */
  if ((unsigned)y >= (unsigned)BL_H) return; x0 = maxi(0, x0); x1 = mini(BL_W - 1, x1);
  u8 *p = fb + y * BL_W; const u8 *b = BAYER + (y & 3) * 4;
  for (int x = x0; x <= x1; x++) p[x] = (u8)(b[x & 3] < lvl ? c2 : c1);
}
BL_IMPORT void line(int x0, int y0, int x1, int y1, int c) {
  int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1, dy = -(y1 > y0 ? y1 - y0 : y0 - y1), sy = y0 < y1 ? 1 : -1, e = dx + dy, n = 0;
  for (;;) { pset(x0, y0, c); if ((x0 == x1 && y0 == y1) || ++n > 2000) break; int e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } }
}
BL_IMPORT void ellf(int cx, int cy, int rx, int ry, int c) {
  if (rx < 0 || ry < 0) return; if (rx == 0 && ry == 0) { pset(cx, cy, c); return; }
  if (ry > 400 || rx > 600) return;
  for (int y = -ry; y <= ry; y++) { float t = ry ? (float)y / ((float)ry + 0.5f) : 0; float w = (rx + 0.5f) * sqrt_(1 - t * t); hline(cx - (int)w, cx + (int)w, cy + y, c); }
}
BL_IMPORT void circf(int cx, int cy, int r, int c) { ellf(cx, cy, r, r, c); }
BL_IMPORT void trif(int x0, int y0, int x1, int y1, int x2, int y2, int c) {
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
#define CW 8   /* character advance at sc 1 */
#define LH 12  /* line height at sc 1 */
static int glyph(char ch) { if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32); if (ch == '{') return 64; return ch >= ' ' && ch <= '_' ? ch - ' ' : 0; }
BL_IMPORT int text(int x, int y, const char *s, int c, int sc) {
  int x0 = x;
  for (; *s; s++) {
    if (*s == '\n') { y += LH * sc; x = x0; continue; }
    if (x > -CW * sc && x < BL_W) { const u8 *g = MED[glyph(*s)];
      for (int r = 0; r < 10; r++) { u8 m = g[r]; if (!m) continue; for (int k = 0; k < 6; k++) if (m & (1 << k)) { if (sc == 1) pset(x + k, y + r, c); else rectf(x + k * sc, y + r * sc, sc, sc, c); } } }
    x += CW * sc;
  }
  return x;
}
/* ================= world ================= */
/* No tile map is kept in RAM: every tile is regenerated from the save's seed, and only dug tiles are stored (1 bit each). */
static u32 hh(i32 a, i32 b, u32 s) { u32 h = (u32)a * 374761393u + (u32)b * 668265263u + s * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return h; }
static float hf(i32 a, i32 b, u32 s) { return (hh(a, b, s) >> 8) * (1.f / 16777216.f); }
static float vnoise(float x, float y, u32 s) {
  float fx = floor_(x), fy = floor_(y); i32 ix = (i32)fx, iy = (i32)fy; float tx = x - fx, ty = y - fy;
  tx = tx * tx * (3 - 2 * tx); ty = ty * ty * (3 - 2 * ty);
  float a = hf(ix, iy, s), b = hf(ix + 1, iy, s), c = hf(ix, iy + 1, s), d = hf(ix + 1, iy + 1, s);
  return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * ty;
}
static int in_building(int tx) { for (int b = 0; b < NBLD; b++) if (tx >= BX[b] && tx < BX[b] + 3) return b; return -1; }
static int relic_row(int l) { const int span = (l + 1 < NLAYER ? LAYERS[l + 1].r0 : BELL_ROW - 4) - LAYERS[l].r0; return LAYERS[l].r0 + 8 + (int)(hf(l, 77, SV.seed) * (span - 16)); }
static int relic_col(int l) { return 2 + (int)(hf(l, 91, SV.seed) * 36); }
static int gen_tile(int x, int r) {
  u32 s = SV.seed;
  if (r >= WH - 4 && !(SV.bellRung && x >= 18 && x <= 21)) return T_BEDROCK;
  if (r == 0 && in_building(x) >= 0) return T_SLAB;
  if (r >= BELL_ROW) { float dx = (x - 19.5f) / 15.f, dy = (r - (BELL_ROW + 7.5f)) / 7.5f; if (dx * dx + dy * dy < 1) return T_AIR;
    if (SV.bellRung && x >= 18 && x <= 21 && r >= BELL_ROW + 12) return T_DIRT; /* the Bell's ring cracked the floor open */
    if (r >= WH - 6) return T_BEDROCK; }
  int l = layer_of(r);
  if (r == relic_row(l) && x == relic_col(l)) return (SV.relics >> l) & 1 ? T_DIRT : T_RELIC;
  float u = hf(x, r, s), v = hf(x, r, s ^ 0x5bd1e995u);
  /* natural caves */
  if (r > 18) { float cv = vnoise(x / 4.5f, r / 2.6f, s ^ 0x1234u); float th = l == 3 ? 0.70f : l == 4 ? 0.74f : 0.79f; if (cv > th) return T_AIR; }
  if (r < 2) return u < 0.08f ? T_ORE + 0 : T_DIRT;
  /* hazards and finds */
  float rk = 0.008f + 0.05f * r / WH;
  if (v < rk) return T_ROCK;
  v -= rk;
  if (l >= 2 && l != 3 && v < 0.012f) return T_GAS; v -= 0.012f;
  if (l == 3 && v < 0.05f) return T_WATER; if (l == 3) v -= 0.05f;
  if (l >= 6 && v < (l == 6 ? 0.05f : 0.035f)) return T_MAGMA; if (l >= 6) v -= l == 6 ? 0.05f : 0.035f;
  if (v < 0.0045f) return T_CHEST; v -= 0.0045f;
  if (r > 30 && v < 0.004f) return T_CELL;
  /* ore */
  float acc = 0;
  for (int k = NORE - 1; k >= 0; k--) {
    const Ore *o = &ORES[k]; if (r < o->r0 || r > o->r1) continue;
    float t = (float)(r - o->r0) / (o->r1 - o->r0), tri = 1 - fabs_(t - 0.5f) * 1.4f;
    acc += 0.05f * tri * (k == 0 ? 1.4f : 1);
    if (u < acc) return T_ORE + k;
  }
  if (l == 2 && u > 0.86f) return T_ROOT;
  if (l == 4 && u > 0.92f) return T_GLOW;
  return T_DIRT;
}
static int in_camp_bld(int x) { for (int b = 0; b < 4; b++) if (x >= CBX[b] && x < CBX[b] + 3) return b; return -1; }
static int gen_deep(int x, int r) {
  u32 s = SV.seed; int k = (r - WH_DEEP) / CAMP_EVERY, f = camp_floor(k), dl = deep_level(r);
  if (r >= f - 4 && r < f) return (x >= 1 && x <= 38) ? T_AIR : T_BEDROCK;
  if (r == f) return in_camp_bld(x) >= 0 ? T_SLAB : (x >= 1 && x <= 38 ? T_DIRT : T_BEDROCK);
  float u = hf(x, r, s), v = hf(x, r, s ^ 0x5bd1e995u);
  if (vnoise(x / 4.5f, r / 2.6f, s ^ 0x1234u) > 0.76f && r != f + 1) return T_AIR;
  float rk = 0.06f + 0.004f * dl; if (rk > 0.12f) rk = 0.12f; if (v < rk) return T_ROCK; v -= rk;
  float hz = 0.04f + 0.006f * dl; if (hz > 0.1f) hz = 0.1f;
  if (v < hz) { int l = layer_of(r) - NLAYER; return l == 1 ? T_WATER : l == 3 ? T_GAS : T_MAGMA; } v -= hz;
  if (v < 0.005f) return T_CHEST; v -= 0.005f; if (v < 0.006f) return T_CELL;
  float acc = 0; static const float W8[NORE] = { 0, 0, 0, 0, 0.035f, 0.035f, 0.03f, 0.022f, 0.012f };
  for (int q = NORE - 1; q >= 4; q--) { acc += W8[q] * (q == 8 ? (1 + 0.15f * dl) : 1); if (u < acc) return T_ORE + q; }
  if (layer_of(r) == NLAYER && u > 0.9f) return T_GLOW;
  return T_DIRT;
}
/* gen_any with a cache: rows are drawn many times, and generating a tile takes a lot of soft-float maths */
static int gen_any(int x, int r) {
  if (st->genSeed != SV.seed || st->genRelics != SV.relics || st->genBell != SV.bellRung) {
    st->genSeed = SV.seed; st->genRelics = SV.relics; st->genBell = SV.bellRung; memset(st->genRow, 255, sizeof st->genRow); }
  int k = r & 127; if (r > 32767) return gen_deep(x, r);
  if (st->genRow[k] != r) { st->genRow[k] = (i16)r; memset(st->gen[k], 0, WW); }
  u8 *g = &st->gen[k][x]; if (!*g) *g = (u8)(1 + (r < WH ? gen_tile(x, r) : gen_deep(x, r)));
  return *g - 1;
}
BL_IMPORT int tile_at(int tx, int ty) {
  if (tx < 0 || tx >= WW) return T_BEDROCK; if (ty < 0) return T_AIR;
  if (ty >= WH && ty < SV.deepTop) return T_RUBBLE;
  if (is_dug(tx, ty)) return T_AIR;
  int t = gen_any(tx, ty);
  if (t == T_ROCK && gen_any(tx, ty + 1) == T_AIR) t = T_DIRT; /* rocks never start out floating over a cave */
  return t;
}
BL_IMPORT int solid(int tx, int ty) { return tile_at(tx, ty) != T_AIR; }
/* ================= drawing: sky, tiles, light ================= */
static float nz(float u) { return sin_(u) * 0.5f + sin_(u * 2.3f + 1.7f) * 0.3f + sin_(u * 5.1f + 0.3f) * 0.2f; }
BL_IMPORT void draw_sky(void) {
  int ybot = -icy; if (ybot <= 0) return; if (ybot > BL_H) ybot = BL_H;
  for (int y = 0; y < ybot; y++) { int wy = y + icy; int lvl = clampf((wy + 112) / 7.f, 0, 16); ditherh(0, BL_W - 1, y, PSKY, SKY, 16 - lvl / 2); }
  /* far hills */
  if (!st->hillReady) { st->hillReady = 1; for (int wx = 0; wx < WW * TS; wx++) { float h = 22 + nz(wx * 0.018f) * 9 + nz(wx * 0.05f + 4) * 3; st->hill[wx] = (i8)(int)(-h); } }
  for (int x = 0; x < BL_W; x++) { int wx = x + icx; int top = st->hill[mini(maxi(wx, 0), WW * TS - 1)] - icy; for (int y = maxi(0, top); y < ybot; y++) fb[y * BL_W + x] = (u8)(y - top < 2 ? LGREEN : GREEN); }
  /* clouds */
  static const i16 CL[5][3] = { { 30, -90, 10 }, { 150, -100, 7 }, { 300, -84, 12 }, { 470, -96, 8 }, { 590, -88, 9 } };
  for (int i = 0; i < 5; i++) { int cx = CL[i][0] - icx, cy = CL[i][1] - icy, r = CL[i][2]; ellf(cx, cy, r, r / 2, WHITE); ellf(cx - r / 2, cy + 2, r * 3 / 5, r / 3, WHITE); ellf(cx + r / 2, cy - 1, r / 2, r / 3, WHITE); }
}
BL_IMPORT void gem(int x, int y, int c1, int c2) { pset(x, y - 1, c1); pset(x - 1, y, c1); pset(x, y, c2); pset(x + 1, y, c1); pset(x, y + 1, c1); }
static void draw_tile(int t, int tx, int ty, int sx, int sy) {
  const Layer *L = &LAYERS[layer_of(ty)];
  u32 h = hh(tx, ty, 99);
  if (t == T_AIR) {
    rectf(sx, sy, TS, TS, L->back);
    for (int k = 0; k < 3; k++) { u32 q = h >> (k * 8); pset(sx + (q & 15), sy + ((q >> 4) & 15), L->back2 == INK ? L->dark : L->back2); }
    /* tunnel lip: light edge where solid meets air */
    if (solid(tx, ty - 1) && ty > 0) hline(sx, sx + 15, sy, L->dark);
    return;
  }
  if (t == T_RUBBLE) { rectf(sx, sy, TS, TS, RDARK); for (int k = 0; k < 4; k++) { u32 q = h >> (k * 7); ellf(sx + 3 + (q & 9), sy + 3 + ((q >> 4) & 9), 3, 2, k & 1 ? GREYB : STEEL); } return; }
  if (t == T_SLAB || t == T_BEDROCK) {
    rectf(sx, sy, TS, TS, t == T_SLAB ? GREYB : RDARK);
    hline(sx, sx + 15, sy + 7, t == T_SLAB ? RDARK : INK); hline(sx, sx + 15, sy + 15, t == T_SLAB ? RDARK : INK);
    for (int y = 0; y < 7; y++) { pset(sx + 4, sy + y, t == T_SLAB ? RDARK : INK); pset(sx + 12, sy + 8 + y, t == T_SLAB ? RDARK : INK); }
    if (t == T_SLAB) hline(sx, sx + 15, sy, LGREY);
    return;
  }
  rectf(sx, sy, TS, TS, L->base);
  for (int k = 0; k < 6; k++) { u32 q = hh(tx * 7 + k, ty, 5); pset(sx + (q & 15), sy + ((q >> 4) & 15), k < 3 ? L->speck : L->dark); }
  if (ty == 0) { hline(sx, sx + 15, sy, LGREEN); hline(sx, sx + 15, sy + 1, GREEN); for (int k = 0; k < 4; k++) pset(sx + ((h >> (k * 4)) & 15), sy + 2, GREEN); }
  else if (!solid(tx, ty - 1)) hline(sx, sx + 15, sy, L->speck);
  if (!solid(tx, ty + 1) && ty >= 0) hline(sx, sx + 15, sy + 15, L->dark);
  switch (t) {
    case T_ROCK: ellf(sx + 8, sy + 9, 7, 6, GREYB); ellf(sx + 7, sy + 8, 5, 4, LGREY); pset(sx + 5, sy + 6, WHITE); hline(sx + 4, sx + 12, sy + 14, RDARK); break;
    case T_GAS: for (int k = 0; k < 4; k++) { u32 q = h >> (k * 6); circf(sx + 3 + (q & 7) + (k & 1) * 3, sy + 3 + ((q >> 3) & 7), 1 + (k & 1), k ? LGREEN : GREEN); } break;
    case T_WATER: ellf(sx + 8, sy + 9, 6, 5, BLUE); ellf(sx + 7, sy + 8, 4, 3, SKY); pset(sx + 5, sy + 7, WHITE); break;
    case T_MAGMA: rectf(sx + 2, sy + 3, 12, 10, DRED); line(sx + 3, sy + 5, sx + 8, sy + 9, ORANGE); line(sx + 8, sy + 9, sx + 13, sy + 6, ORANGE); line(sx + 6, sy + 12, sx + 9, sy + 9, YELLOW); pset(sx + 10, sy + 4, YELLOW); break;
    case T_CHEST: rectf(sx + 3, sy + 6, 10, 8, BROWN); rectf(sx + 3, sy + 5, 10, 3, DBROWN); hline(sx + 3, sx + 12, sy + 9, YELLOW); rectf(sx + 7, sy + 8, 2, 3, PYELLOW); break;
    case T_CELL: rectf(sx + 5, sy + 4, 6, 10, YELLOW); rectf(sx + 7, sy + 3, 2, 1, LGREY); rectf(sx + 6, sy + 5, 4, 3, PYELLOW); hline(sx + 6, sx + 9, sy + 10, ORANGE); break;
    case T_RELIC: { int c = ((int)(T * 3) & 1) && !SV.lowfx ? WHITE : PYELLOW; pset(sx + 8, sy + 4, c); pset(sx + 8, sy + 12, c); pset(sx + 4, sy + 8, c); pset(sx + 12, sy + 8, c); rectf(sx + 7, sy + 7, 3, 3, c); pset(sx + 8, sy + 8, LILAC); break; }
    case T_ROOT: line(sx, sy + 5, sx + 7, sy + 8, DBROWN); line(sx + 7, sy + 8, sx + 15, sy + 4, DBROWN); line(sx + 6, sy + 8, sx + 4, sy + 14, DBROWN); line(sx + 1, sy + 6, sx + 7, sy + 9, TAN); break;
    case T_GLOW: for (int k = 0; k < 5; k++) { u32 q = h >> (k * 5); pset(sx + 2 + (q & 11), sy + 2 + ((q >> 4) & 11), k & 1 ? CYAN : LGREEN); } break;
    default: if (t >= T_ORE) { const Ore *o = &ORES[t - T_ORE]; int n = 2 + (t - T_ORE) / 3;
        for (int k = 0; k < n; k++) { u32 q = hh(tx, ty * 3 + k, 7); gem(sx + 3 + (q % 10), sy + 3 + ((q >> 8) % 10), o->c1, o->c2); }
        if (t - T_ORE >= 5) pset(sx + 3 + (h % 10), sy + 2, WHITE); }
  }
}
BL_IMPORT void draw_tiles(void) {
  int tx0 = (int)floor_(icx / (float)TS), ty0 = (int)floor_(icy / (float)TS);
  for (int ty = ty0; ty <= ty0 + 15; ty++) { if (ty < 0) continue; for (int tx = tx0; tx <= tx0 + 20; tx++) draw_tile(tile_at(tx, ty), tx, ty, tx * TS - icx, ty * TS - icy); }
}
/* the title screen's ground */
BL_IMPORT void draw_soil(void) { for (int y = 150; y < BL_H; y++) for (int x = 0; x < BL_W; x++) fb[y * BL_W + x] = (u8)((y < 152) ? LGREEN : (hh(x / 2, y / 2, 3) & 15) == 0 ? TAN : BROWN); }
BL_IMPORT void compute_light(float lampR) {
  /* emitters: glowworm and magma tiles on screen */
  i16 ex[24], ey[24]; int ne = 0;
  int tx0 = icx >> 4, ty0 = (icy >> 4); if (icx < 0) tx0 = -1; if (icy < 0) ty0 = (icy - 15) / 16;
  for (int ty = ty0 - 1; ty < ty0 + 17 && ne < 24; ty++) for (int tx = tx0 - 1; tx < tx0 + 22 && ne < 24; tx++) { int t = tile_at(tx, ty); if ((t == T_GLOW || t == T_MAGMA) && ty >= 0) { ex[ne] = (i16)(tx * TS + 8 - icx); ey[ne] = (i16)(ty * TS + 8 - icy); ne++; } }
  { int bx = (int)(19.5f * TS + 8) - icx, by = (BELL_ROW + 11) * TS - icy; if (bx > -200 && bx < 520 && by > -200 && by < 440 && ne < 24) { ex[ne] = (i16)bx; ey[ne] = (i16)by; ne++; } }
  int bellE = ne - 1; if (bellE >= 0 && !(ex[bellE] == (i16)((int)(19.5f * TS + 8) - icx) && ey[bellE] == (i16)((BELL_ROW + 11) * TS - icy))) bellE = -1;
  /* Level k of 16 is reached within a set distance of a light: compare squares of whole 1/16 pixels. */
  i32 lamp[17], glow[17]; float R = lampR + 1.8f;
  for (int k = 1; k <= 16; k++) { float d = maxf(0, R - 0.1f * (k - 0.5f)) * 256; lamp[k] = (i32)(d * d); }
  int pcx = (int)((P.x - icx) * 16), pcy = (int)((P.y - icy) * 16);
  for (int by = 0; by < 60; by++) {
    float wy = icy + by * 4 + 2; float rowT = wy / TS; float amb = clampf(1 - (rowT - 9) / 12.f, 0, 1); { int cr = (int)floor_(rowT), ck = camp_of_row(cr); if (ck >= 0 && cr < camp_floor(ck)) amb = 0.85f; else if (ck >= 0) amb = 0.6f; }
    int base = (int)(amb * 16 + 0.5f), dy = (by * 4 + 2) * 16 - pcy; u8 *row = lightL[by];
    for (int bx = 0; bx < 80; bx++) {
      int l = base, dx = (bx * 4 + 2) * 16 - pcx;
      if (l < 16 && dx * dx + dy * dy <= lamp[l + 1]) { i32 d2 = dx * dx + dy * dy; do l++; while (l < 16 && d2 <= lamp[l + 1]); }
      row[bx] = (u8)l;
    }
  }
  for (int e = 0; e < ne; e++) { /* only the blocks each glow can reach */
    int rr = e == bellE ? 7 : 2, px = rr * TS;
    for (int k = 1; k <= 14; k++) { float d = maxf(0, rr - 0.1f * (k - 0.5f)) * TS; glow[k] = (i32)(d * d); }
    for (int by = maxi(0, (ey[e] - px) / 4 - 1); by < mini(60, (ey[e] + px) / 4 + 1); by++) for (int bx = maxi(0, (ex[e] - px) / 4 - 1); bx < mini(80, (ex[e] + px) / 4 + 1); bx++) {
      int dx = bx * 4 + 2 - ex[e], dy = by * 4 + 2 - ey[e], d2 = dx * dx + dy * dy, l = lightL[by][bx];
      while (l < 14 && d2 <= glow[l + 1]) l++;
      lightL[by][bx] = (u8)l;
    }
  }
}
BL_IMPORT void apply_dark(void) {
  for (int by = 0; by < 60; by++) for (int bx = 0; bx < 80; bx++) {
    int dark = 16 - lightL[by][bx]; if (dark <= 0) continue;
    for (int y = 0; y < 4; y++) { u8 *p = fb + (by * 4 + y) * BL_W + bx * 4; const u8 *b = BAYER + ((by * 4 + y) & 3) * 4;
      if (dark >= 16) { p[0] = p[1] = p[2] = p[3] = INK; } else for (int x = 0; x < 4; x++) if (b[x] < dark) p[x] = INK; }
  }
}
BL_IMPORT void map_row(int r, int ox, int y) {
  const Layer *L = &LAYERS[layer_of(r)];
    for (int x = 0; x < WW; x++) { int t = tile_at(x, r), dug = is_dug(x, r); int c = t == T_AIR ? (dug ? TAN : NIGHT) : t == T_SLAB ? GREYB : t == T_BEDROCK ? RDARK : ((x + r) & 1) ? L->base : L->dark; rectf(ox + x * 3, y, 3, 3, c); }
}
#else
#define CW 8
#define LH 12
void pset(int x, int y, int c);
void hline(int x0, int x1, int y, int c);
void rectf(int x, int y, int w, int h, int c);
void recto(int x, int y, int w, int h, int c);
void ditherh(int x0, int x1, int y, int c1, int c2, int lvl);
void line(int x0, int y0, int x1, int y1, int c);
void ellf(int cx, int cy, int rx, int ry, int c);
void circf(int cx, int cy, int r, int c);
void trif(int x0, int y0, int x1, int y1, int x2, int y2, int c);
int text(int x, int y, const char *s, int c, int sc);
int tile_at(int tx, int ty);
int solid(int tx, int ty);
void draw_sky(void);
void gem(int x, int y, int c1, int c2);
void draw_tiles(void);
void draw_soil(void);
void compute_light(float lampR);
void apply_dark(void);
void map_row(int r, int ox, int y);
#endif

#if BL_COLD
static u32 rs = 1;
static float rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs >> 8) * (1.f / 16777216.f); }
static const u32 PAL[32] = {
  0x0b0d12, 0x1b2233, 0x2f3b55, 0x4a5a78, 0x7d8aa3, 0xb9c3cf, 0xf4f1e8, 0x3d2a1e,
  0x6b4a2b, 0xa8794a, 0xd9b27a, 0x8c1a14, 0xe23b30, 0xff7a1a, 0xffc83d, 0xfff2a8,
  0x1f5e2c, 0x3e9b4f, 0x86c766, 0x0e3a5a, 0x1d6fb8, 0x4fb0ea, 0xa9dcf3, 0x2ee6d6,
  0x5a1638, 0xb34dff, 0xff8fc8, 0x9aa0a8, 0x5d636c, 0xc98c55, 0x7a5f43, 0xe9a6ff };
static u16 PAL565[32];
static void ello(int cx, int cy, int rx, int ry, int c) {
  int n = 8 + (rx + ry) * 3; if (n > 400) n = 400;
  for (int i = 0; i < n; i++) { float a = TAU * i / n; pset(cx + (int)(cos_(a) * rx + (cos_(a) > 0 ? 0.5f : -0.5f)), cy + (int)(sin_(a) * ry + (sin_(a) > 0 ? 0.5f : -0.5f)), c); }
}
/* 3x5 font */
static const char *GLY[] = {
  "000000000000000", "010010010000010", "101101000000000", "101111101111101", "011110010011110", "101001010100101", "010101010101011", "010010000000000",
  "001010010010001", "100010010010100", "000101010101000", "000010111010000", "000000000010100", "000000111000000", "000000000000010", "001001010100100",
  "111101101101111", "010110010010111", "111001111100111", "111001011001111", "101101111001001", "111100111001111", "111100111101111", "111001010010010",
  "111101111101111", "111101111001111", "000010000010000", "000010000010100", "001010100010001", "000111000111000", "100010001010100", "111001011000010",
  "010101111100011", "010101111101101", "110101110101110", "011100100100011", "110101101101110", "111100110100111", "111100110100100", "011100101101011",
  "101101111101101", "111010010010111", "001001001101010", "101101110101101", "100100100100111", "101111111101101", "110101101101101", "010101101101010",
  "110101110100100", "010101101110011", "110101110101101", "011100010001110", "111010010010010", "101101101101111", "101101101101010", "101101111111101",
  "101101010101101", "101101010010010", "111001010100111", "110100100100110", "100100010001001", "011001001001011", "010111101000000", "000000000000111" };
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
}
static int tw(const char *s, int sc) { int n = 0, m = 0; for (; *s; s++) { if (*s == '\n') { if (n > m) m = n; n = 0; } else n++; } if (n > m) m = n; return m * CW * sc - 2 * sc; }
static void texts(int x, int y, const char *s, int c, int sc) { text(x + sc, y + sc, s, INK, sc); text(x, y, s, c, sc); }
static void textc(int cx, int y, const char *s, int c, int sc, int shadow) { int x = cx - tw(s, sc) / 2; if (shadow) texts(x, y, s, c, sc); else text(x, y, s, c, sc); }
static void textr(int rx, int y, const char *s, int c, int sc) { text(rx - tw(s, sc), y, s, c, sc); }
/* word wrap: splits s into lines of at most maxc characters; returns the number of lines */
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
/* centred, wrapped text; returns the y below it */
static int textwc(int cx, int y, const char *s, int c, int maxc, int shadow) { char L[6][44]; int n = wrapt(s, maxc, L, 6); for (int i = 0; i < n; i++) textc(cx, y + i * LH, L[i], c, 1, shadow); return y + n * LH; }
static int textw(int x, int y, const char *s, int c, int maxc) { char L[6][44]; int n = wrapt(s, maxc, L, 6); for (int i = 0; i < n; i++) text(x, y + i * LH, L[i], c, 1); return y + n * LH; }

/* ================= saved state ================= */
static int dirty = 0, urgent = 0; /* urgent: a good moment to write the save right away */
#define MAGIC 0x424C5754u
#define VER 1
/* economy knobs, tuned with the desktop autopilot (see test/host.c) */
#define PAY_ORE 1.0f
#define FUEL_PRICE 2.0f
#define HULL_PRICE 3.0f

static void ddug_set(int r, int x, int on) { int i = (r % DWIN) * WW + x; if (on) SV.ddug[i >> 3] |= (u8)(1 << (i & 7)); else SV.ddug[i >> 3] &= (u8)~(1 << (i & 7)); }
/* the deep window only moves down: it keeps the 120 rows above your deepest point (always a camp in there) */
static void deep_sync(void) {
  i32 want = SV.maxRow - 120, old = SV.deepTop; if (want < WH_DEEP) want = WH_DEEP; if (want <= old) return;
  for (i32 r = (old + DWIN > want ? old + DWIN : want); r < want + DWIN; r++) for (int x = 0; x < WW; x++) ddug_set(r, x, 0);
  SV.deepTop = want; dirty = 1;
}
static void gen_world(void) { deep_sync(); }
static void mark_dug(int tx, int ty) { if (tx < 0 || tx >= WW || ty < 0) return; if (ty < WH) { int i = ty * WW + tx; SV.dug[i >> 3] |= (u8)(1 << (i & 7)); } else if (in_window(ty)) ddug_set(ty, tx, 1); }
/* ================= rig stats ================= */
static int fitted(int k) { return k >= M0 && SV.lv[k] > 0 && ((SV.equip >> (k - M0)) & 1); }
static int slots(void) { return (int)upv(U_CHASSIS, SV.lv[U_CHASSIS]); }
static int slots_used(void) { int n = 0; for (int k = M0; k < NU; k++) n += fitted(k); return n; }
static void fix_equip(void) { for (int k = NU - 1; k >= M0; k--) { if (SV.lv[k] == 0) SV.equip &= (u8)~(1 << (k - M0)); if (slots_used() > slots() && fitted(k)) SV.equip &= (u8)~(1 << (k - M0)); } }
static int combo_on(int c) {
  switch (c) {
    case K_PROSPECT: return fitted(U_SENSE) && fitted(U_PRESS);
    case K_LIGHTHOUSE: return fitted(U_SENSE) && SV.lv[U_LAMP] >= 3;
    case K_STEAM: return fitted(U_SEAL) && fitted(U_COOL);
    case K_FEATHER: return fitted(U_SPRING) && SV.lv[U_FAN] >= 2;
    case K_EFFICIENT: return fitted(U_RECYC) && SV.lv[U_DRILL] >= 3;
    case K_TANK: return fitted(U_SPRING) && SV.lv[U_HULL] >= 4;
    case K_HAULER: return fitted(U_PRESS) && SV.lv[U_CARGO] >= 3;
    case K_HOTROD: return fitted(U_COOL) && SV.lv[U_DRILL] >= 4;
  }
  return 0;
}
static float modv(int k) { return fitted(k) ? UPS[k].val[SV.lv[k]] : UPS[k].val[0]; }
static float drill_power(void) { return upv(U_DRILL, SV.lv[U_DRILL]); }
static float max_hull(void) { return upv(U_HULL, SV.lv[U_HULL]); }
static float max_fuel(void) { return upv(U_BATT, SV.lv[U_BATT]); }
static int cargo_cap(void) { return (int)upv(U_CARGO, SV.lv[U_CARGO]) + (combo_on(K_HAULER) ? 4 : 0); }
static float lamp_r(void) { return UPS[U_LAMP].val[SV.lv[U_LAMP]] + (SV.event == E_BLOOM ? 2 : 0); }
static float sense_r(void) { return fitted(U_SENSE) ? UPS[U_SENSE].val[SV.lv[U_SENSE]] + (combo_on(K_PROSPECT) ? 2 : 0) : 0; }
static float fan_thrust(void) { return upv(U_FAN, SV.lv[U_FAN]); }
static float fan_top(void) { return 80 + mini(SV.lv[U_FAN], 9) * 32.f; }
static float drive_top(void) { return 70 + SV.lv[U_FAN] * 9.f + SV.lv[U_CHASSIS] * 6.f; }
static int cargo_n(void) { int n = 0; for (int k = 0; k < NORE; k++) n += SV.cargo[k]; return n; }
static float ore_mult(int k) {
  float m = modv(U_PRESS) * (combo_on(K_PROSPECT) ? 1.15f : 1) * (1 + 0.04f * __builtin_popcount(SV.relics)) * (1 + 0.25f * SV.season) * PAY_ORE;
  if (SV.event == E_RICH && SV.eventOre == k) m *= 2; if (SV.event == E_RUSH) m *= 1.25f; if (SV.event == E_THIN) m *= 1.4f;
  return m;
}
static float depth_bonus(int r) { return r < WH_DEEP ? 1 : 1 + (r - 480) / 160.f; } /* deep ore is worth more the deeper it sits */
static u32 ore_price(int k) { return (u32)(ORES[k].val * ore_mult(k) + 0.5f); }
static u32 cargo_value(int k) { return (u32)(SV.cargoV[k] * ore_mult(k) + 0.5f); }
static u32 up_cost(int k) { int l = SV.lv[k]; if (l + 1 > lv_max(k)) return 0; float c = (float)upcost_raw(k, l + 1); if (SV.event == E_BARGAIN) c *= 0.85f; return (u32)c; }
static float hardness(int t, int r) {
  float h = 1 + r / 55.f;
  switch (t) { case T_ROOT: return h * 1.8f; case T_CHEST: case T_RELIC: return h; case T_CELL: return h * 0.6f; case T_GAS: case T_WATER: case T_MAGMA: return h * 0.8f; case T_ROCK: return h * 2; default: return t >= T_ORE ? h * 1.15f : h; }
}
/* 0 ok, 1 too hard for this drill, 2 never drillable */
static int drill_check(int t, int r) {
  if (t == T_SLAB || t == T_BEDROCK || t == T_AIR || t == T_RUBBLE) return 2;
  if (t == T_ROCK) return SV.lv[U_DRILL] >= 6 ? 0 : 1;
  float h = 1 + r / 55.f; return h <= drill_power() * 2 + 0.01f ? 0 : 1;
}
static int depth_limit_m(int lv) { float p = upv(U_DRILL, lv); int r = (int)((2 * p - 1) * 55); return METRES(r); }

static int scene = SC_TITLE, sel = 0, tab = 0, bld = 0, storyPage = 0, noteKind = 0;
static u32 prevBtn = 0; static int wheelAcc = 0, menuAcc = 0, nav = 0, mineWheel = 0;
static float toastT = 0, hintT = 0, sessionT = 0;
static char toastS[64]; static int toastC = WHITE;
static char noteL[6][48]; static int noteN = 0;
typedef struct { float x, y, vy, shake; int active, tx, ty; } Boulder;
#define NBOULD 8
static Boulder BO[NBOULD];
typedef struct { float x, y, vx, vy, life; int c; } Part;
#define NPART 40
static Part PT[NPART];
typedef struct { float x, y, t; int c; char s[28]; } Float;
#define NFLOAT 6
static Float FL[NFLOAT];
static float camX = 0, camY = -96;
static u8 sndq[16]; static int sndh = 0, sndt = 0;
static void snd(int s) { int n = (sndt + 1) & 15; if (n != sndh) { sndq[sndt] = (u8)s; sndt = n; } }
int bl_next_sound(void) { if (sndh == sndt) return BSND_NONE; int s = sndq[sndh]; sndh = (sndh + 1) & 15; return SV.mute ? BSND_NONE : s; }
static void toast(const char *s, int c) { toastS[0] = 0; scat(toastS, s); toastT = 2.2f; toastC = c; }
static void floatt(float x, float y, const char *s, int c) {
  int bi = 0; for (int i = 0; i < NFLOAT; i++) if (FL[i].t < FL[bi].t) bi = i;
  Float *f = &FL[bi]; f->x = x; f->y = y; f->t = 1.3f; f->c = c; f->s[0] = 0; int n = 0; while (s[n] && n < 27) { f->s[n] = s[n]; n++; } f->s[n] = 0;
}
static void burst(float x, float y, int n, int c1, int c2) {
  if (SV.lowfx) n = n / 3 + 1;
  for (int k = 0; k < n; k++) { int bi = 0; for (int i = 0; i < NPART; i++) if (PT[i].life < PT[bi].life) bi = i;
    Part *p = &PT[bi]; p->x = x; p->y = y; p->vx = (rnd() - 0.5f) * 120; p->vy = -rnd() * 110 - 20; p->life = 0.4f + rnd() * 0.4f; p->c = rnd() < 0.5f ? c1 : c2; }
}
static void note_clear(void) { noteN = 0; }
static void note_add(const char *s) { if (noteN < 6) { noteL[noteN][0] = 0; int n = 0; while (s[n] && n < 47) { noteL[noteN][n] = s[n]; n++; } noteL[noteN][n] = 0; noteN++; } }

/* ================= save, jobs, goals ================= */
static void set_air(int tx, int ty);
static void new_job(int slot) {
  Job *j = &SV.jobs[slot]; int mr = SV.maxRow < 10 ? 10 : SV.maxRow > 900 ? 900 : SV.maxRow; int kind;
  for (int tries = 0;; tries++) { kind = (int)(rnd() * NJK); int dup = 0; for (int i = 0; i < 3; i++) if (i != slot && SV.jobs[i].need && SV.jobs[i].kind == kind) dup = 1; if (!dup || tries > 8) break; }
  memset(j, 0, sizeof *j); j->kind = (u8)kind;
  switch (kind) {
    case J_DELIVER: { int best = 0; for (int k = 0; k < NORE; k++) if (ORES[k].r0 <= mr - 5) best = k; int k = best - (rnd() < 0.5f ? 1 : 0); if (k < 0) k = 0;
      j->arg = (u8)k; j->need = (u16)(3 + (int)(rnd() * 4) + SV.lv[U_CARGO]); j->reward = (u32)(ORES[k].val * j->need * 0.7f); break; }
    case J_DEPTH: { int r = mr + 15 + (int)(rnd() * 25); if (r > BELL_ROW && !SV.bellRung) r = BELL_ROW; if (r > 60000) r = 60000; j->need = (u16)r; j->reward = (u32)(40 + (r < 900 ? r * r * 0.045f : 36450 + (r - 900) * 80.f)); break; }
    case J_TRIPCASH: { u32 v = 60 + (u32)(mr * mr * 0.12f); j->need = (u16)((v + 9) / 10 > 60000 ? 60000 : (v + 9) / 10); j->reward = v / 3; break; }
    case J_CHEST: j->need = (u16)(1 + (rnd() < 0.4f)); j->reward = (u32)(80 + mr * mr * 0.06f) * j->need; break;
    default: j->need = (u16)(30 + (int)(rnd() * 30) + mr / 6); j->reward = (u32)(30 + mr * mr * 0.03f); break;
  }
}
static void job_text(const Job *j, char *b, int brief) {
  b[0] = 0;
  switch (j->kind) {
    case J_DELIVER: scat(b, "Sell "); sputi(b, j->need, 0); scat(b, " "); scat(b, ORES[j->arg].name); break;
    case J_DEPTH: scat(b, "Reach "); sputi(b, METRES(j->need), 1); scat(b, " M"); break;
    case J_TRIPCASH: scat(b, brief ? "Sell $" : "Sell $"); sputu(b, (u32)j->need * 10); scat(b, brief ? " in a trip" : " in one trip"); break;
    case J_CHEST: scat(b, "Open "); sputi(b, j->need, 0); scat(b, j->need > 1 ? " chests" : " chest"); break;
    default: scat(b, "Dig "); sputi(b, j->need, 0); scat(b, " tiles in a trip"); break;
  }
}
static void job_progress(int kind, int arg, int amount, int absolute) {
  for (int i = 0; i < 3; i++) { Job *j = &SV.jobs[i]; if (!j->need || j->done || j->kind != kind) continue; if (kind == J_DELIVER && j->arg != arg) continue;
    int h = absolute ? amount : j->have + amount; if (h > 65000) h = 65000; j->have = (u16)h; dirty = 1;
    if (j->have >= j->need) { j->done = 1; toast("Job done! Claim it at the Notice board", YELLOW); snd(BSND_GOAL); } }
}
static void fresh_save(u32 seed) {
  u8 season = SV.season, mute = SV.mute, lowfx = SV.lowfx;
  memset(&SV, 0, sizeof SV); SV.magic = MAGIC; SV.ver = VER; SV.seed = seed | 1u; SV.season = season; SV.mute = mute; SV.lowfx = lowfx;
  SV.wayRow = -1; SV.campMax = -1; SV.deepTop = WH_DEEP; SV.fuel = max_fuel(); SV.hull = max_hull(); SV.px = START_TX * TS + 8; SV.py = -8; SV.day = 1;
  SV.cash = season ? 400u * season : 0;
  for (int i = 0; i < 3; i++) new_job(i);
  dirty = 1;
}
static u32 milestone_reward(int k) { if (k > 400) k = 400; return (u32)(25 * k * k + 25 * k); } /* every 50 m, forever */
static void check_depth(int row) {
  if (row > SV.maxRow) { SV.maxRow = row; job_progress(J_DEPTH, 0, mini(row, 65000), 1); if (row >= WH) deep_sync(); }
  { int k = camp_of_row(row); if (k > SV.campMax) { SV.campMax = (i16)k; char b[48] = "Camp "; sputi(b, k + 1, 0); scat(b, " found! Refuel, sell and upgrade here"); toast(b, LGREEN); snd(BSND_GOAL); dirty = 1; } }
  while ((SV.milestone + 1) * 25 <= SV.maxRow && SV.milestone < 30000) {
    SV.milestone++; u32 r = milestone_reward(SV.milestone); SV.cash += r; SV.earned += r;
    char b[48] = ""; sputi(b, SV.milestone * 50, 1); scat(b, " M reached! +"); smoney(b, r); toast(b, PYELLOW); snd(BSND_GOAL); dirty = 1;
  }
}
static void next_goal_text(char *b) {
  b[0] = 0;
  for (int i = 0; i < 3; i++) if (SV.jobs[i].done) { scat(b, "Job done: claim it at the Notice board"); return; }
  int phase = ((int)(T / 6)) & 1;
  if (phase) {
    const Job *j = &SV.jobs[0]; char t[48]; job_text(j, t, 1); scat(b, "Job: "); scat(b, t);
    if (j->kind != J_DEPTH) { scat(b, " "); sputi(b, j->have, 0); scat(b, "/"); sputi(b, j->need, 0); }
    return;
  }
  scat(b, "Next: "); sputi(b, (SV.milestone + 1) * 50, 1); scat(b, " M for "); smoney(b, milestone_reward(SV.milestone + 1));
  int lim = depth_limit_m(SV.lv[U_DRILL]); if (lim < (SV.milestone + 1) * 50) { scat(b, " (drill: "); sputi(b, lim, 1); scat(b, " M max)"); }
}

/* ================= digging and hazards ================= */
static float danger(void) { int r = (int)floor_(P.y / TS); return r < WH_DEEP ? 1 : 1 + (r - WH_DEEP) / 220.f; }
static void hurt(float d, const char *why) {
  if (d <= 0) return; if (why[0] != 'f') d *= danger(); SV.hull -= d; P.hurtT = 0.35f; snd(BSND_HURT);
  char b[32] = "-"; sputi(b, (i32)(d + 0.5f), 0); scat(b, " hull"); floatt(P.x, P.y - 12, b, RED); (void)why;
}
static void check_rock_above(int tx, int ty) {
  if (ty < 1 || tile_at(tx, ty - 1) != T_ROCK) return;
  for (int i = 0; i < NBOULD; i++) if (BO[i].active && BO[i].tx == tx && BO[i].ty == ty - 1) return;
  for (int i = 0; i < NBOULD; i++) if (!BO[i].active) { Boulder *b = &BO[i]; b->active = 1; b->tx = tx; b->ty = ty - 1; b->x = tx * TS + 8; b->y = (ty - 1) * TS + 8; b->vy = 0; b->shake = SV.event == E_TREMOR ? 0.45f : 0.8f; return; }
}
static void set_air(int tx, int ty) {
  if (tx < 0 || tx >= WW || ty < 0 || (ty >= WH && !in_window(ty))) return;
  mark_dug(tx, ty); dirty = 1;
  check_rock_above(tx, ty);
}
static void collect(int t, int tx, int ty) {
  float cx = tx * TS + 8, cy = ty * TS + 8; char b[40];
  if (t >= T_ORE) {
    int k = t - T_ORE;
    u32 pv = (u32)(ORES[k].val * depth_bonus(ty));
    if (cargo_n() < cargo_cap()) { SV.cargo[k]++; SV.cargoV[k] += pv; b[0] = 0; scat(b, "+"); scat(b, ORES[k].name); floatt(cx, cy, b, ORES[k].c1); snd(k >= 4 ? BSND_RARE : BSND_ORE); }
    else { int lo = -1; for (int q = 0; q < k; q++) if (SV.cargo[q]) { lo = q; break; }
      if (lo >= 0) { SV.cargoV[lo] -= SV.cargoV[lo] / SV.cargo[lo]; SV.cargo[lo]--; SV.cargo[k]++; SV.cargoV[k] += pv; b[0] = 0; scat(b, "Swapped for "); scat(b, ORES[k].name); floatt(cx, cy, b, ORES[k].c1); snd(BSND_ORE); }
      else { toast("Cargo full! Fly up and sell at the Market", ORANGE); snd(BSND_DENY); } }
    return;
  }
  switch (t) {
    case T_CHEST: { u32 v = (u32)((40 + (ty < 900 ? ty * ty * 0.06f : 48600 + (ty - 900) * 110.f)) * (SV.event == E_TREMOR ? 2 : 1) * (1 + 0.25f * SV.season)); SV.cash += v; SV.earned += v; SV.chests++;
      b[0] = 0; scat(b, "Chest! +"); smoney(b, v); floatt(cx, cy, b, YELLOW); snd(BSND_CHEST); job_progress(J_CHEST, 0, 1, 0); break; }
    case T_CELL: SV.fuel = minf(max_fuel(), SV.fuel + max_fuel() * 0.35f); floatt(cx, cy, "Old cell: +35% charge", YELLOW); snd(BSND_BUY); break;
    case T_RELIC: { int l = layer_of(ty); if (!((SV.relics >> l) & 1)) { SV.relics |= (u8)(1 << l); u32 v = 300u * (l + 1) * (l + 1); SV.cash += v; SV.earned += v; snd(BSND_RELIC);
      note_clear(); note_add("You found a relic!"); note_add(RELICS[l].name); note_add(RELICS[l].story); b[0] = 0; scat(b, "The museum pays "); smoney(b, v); note_add(b);
      b[0] = 0; scat(b, "All ore now sells for "); sputi(b, 4 * __builtin_popcount(SV.relics), 0); scat(b, "% more."); note_add(b); noteKind = 0; scene = SC_NOTE; } break; }
    case T_GAS: hurt(12 * (combo_on(K_TANK) ? 0.5f : 1), "gas"); floatt(cx, cy - 10, "Gas pocket!", LGREEN); snd(BSND_GAS); burst(cx, cy, 12, LGREEN, GREEN); break;
    case T_WATER: if (combo_on(K_STEAM)) { SV.fuel = minf(max_fuel(), SV.fuel + max_fuel() * 0.2f); floatt(cx, cy, "Steam: +20% charge", PSKY); }
      else { hurt(9 * modv(U_SEAL), "water"); if (modv(U_SEAL) > 0) floatt(cx, cy - 10, "Water leak!", SKY); } snd(BSND_SPLASH); burst(cx, cy, 10, SKY, BLUE); break;
    case T_MAGMA: if (combo_on(K_STEAM)) { SV.fuel = minf(max_fuel(), SV.fuel + max_fuel() * 0.2f); floatt(cx, cy, "Steam: +20% charge", ORANGE); }
      else { hurt(22 * modv(U_COOL), "magma"); if (modv(U_COOL) > 0) floatt(cx, cy - 10, "Magma!", ORANGE); } snd(BSND_SIZZLE); burst(cx, cy, 14, ORANGE, YELLOW); break;
    default: break;
  }
}
static void start_drill(int tx, int ty, int dir) {
  int t = tile_at(tx, ty);
  float h = hardness(t, ty), dur = 0.12f + 0.38f * h / drill_power();
  if (combo_on(K_EFFICIENT)) dur *= 0.8f;
  if (combo_on(K_HOTROD) && ty >= LAYERS[6].r0) dur *= 0.65f;
  if (t == T_ROCK) dur = 1.2f;
  P.drilling = 1; P.dtx = tx; P.dty = ty; P.ddir = dir; P.drillT = 0; P.drillDur = dur; P.sx0 = P.x; P.sy0 = P.y; P.vx = 0; P.vy = 0;
  if (dir == 0) SV.tips |= TIP_DRILL;
}
static void deny_drill(int t) {
  P.cruise = 0; P.autoDig = 0;
  if (hintT > 0) return; hintT = 1.2f; snd(BSND_DENY);
  if (t == T_ROCK) toast("Rock: use a blast charge or the Bellcutter drill", LGREY);
  else if (t == T_SLAB) toast("Stone slab: dig down beside the buildings", LGREY);
  else if (t == T_BEDROCK) toast("Bedrock can't be drilled", LGREY);
  else if (t == T_RUBBLE) toast("Old tunnels caved in. Ride the camp lift home", LGREY);
  else { char b[60] = "Too hard: your drill reaches "; sputi(b, depth_limit_m(SV.lv[U_DRILL]), 1); scat(b, " M. Upgrade it"); toast(b, ORANGE); }
}
static void finish_drill(void) {
  int t = tile_at(P.dtx, P.dty);
  set_air(P.dtx, P.dty); SV.dugN++; SV.tripDug++; job_progress(J_DIG, 0, SV.tripDug, 1);
  P.x = P.dtx * TS + 8; P.y = P.dty * TS + 8; P.drilling = 0;
  if (fitted(U_RECYC)) SV.fuel = minf(max_fuel(), SV.fuel + 0.22f * P.drillDur * modv(U_RECYC));
  const Layer *L = &LAYERS[layer_of(P.dty)]; burst(P.x, P.y + (P.ddir == 0 ? 6 : 0), 6, L->base, L->speck);
  collect(t, P.dtx, P.dty); snd(BSND_DIG);
  check_depth(P.dty);
}
static void blast(void) {
  int cx = (int)floor_(P.x / TS), cy = (int)floor_(P.y / TS);
  for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
    int tx = cx + dx, ty = cy + dy; int t = tile_at(tx, ty); if (ty < 0 || t == T_AIR || t == T_SLAB || t == T_BEDROCK) continue;
    set_air(tx, ty); SV.dugN++; if (t >= T_ORE || t == T_CHEST || t == T_CELL || t == T_RELIC) collect(t, tx, ty);
    burst(tx * TS + 8, ty * TS + 8, 5, ORANGE, GREYB);
  }
  snd(BSND_BLAST); check_depth(cy + 1);
}
static void boulders(float dt) {
  for (int i = 0; i < NBOULD; i++) { Boulder *b = &BO[i]; if (!b->active) continue;
    if (b->shake > 0) { b->shake -= dt; if (b->shake <= 0) { if (tile_at(b->tx, b->ty) == T_ROCK) { mark_dug(b->tx, b->ty); dirty = 1; check_rock_above(b->tx, b->ty); } else { b->active = 0; continue; } snd(BSND_ROCK); } continue; }
    b->vy = minf(b->vy + 700 * dt, 420); b->y += b->vy * dt;
    if (fabs_(b->x - P.x) < 13 && fabs_(b->y - P.y) < 14 && !P.rising) { hurt(16 * (combo_on(K_TANK) ? 0.5f : 1) * (0.5f + b->vy / 420), "rock"); burst(b->x, b->y, 12, GREYB, LGREY); b->active = 0; snd(BSND_THUD); continue; }
    int ty = (int)floor_((b->y + 8) / TS);
    if (solid(b->tx, ty)) { burst(b->x, ty * TS, 10, GREYB, LGREY); snd(BSND_THUD); b->active = 0; }
  }
}

static int box_hits(float x, float y) {
  int x0 = (int)floor_((x - HW) / TS), x1 = (int)floor_((x + HW - 0.01f) / TS), y0 = (int)floor_((y - HH) / TS), y1 = (int)floor_((y + HH - 0.01f) / TS);
  for (int ty = y0; ty <= y1; ty++) for (int tx = x0; tx <= x1; tx++) if (solid(tx, ty)) return 1;
  return 0;
}
static int door_at(void) {
  if (!P.ground) return -1;
  if (P.y < 0) { for (int b = 0; b < NBLD; b++) { float dc = (BX[b] + 1.5f) * TS; if (fabs_(P.x - dc) < 14) return b; } return -1; }
  int row = (int)floor_(P.y / TS), k = camp_of_row(row); if (k < 0 || row != camp_floor(k) - 1) return -1;
  for (int b = 0; b < 4; b++) { float dc = (CBX[b] + 1.5f) * TS; if (fabs_(P.x - dc) < 14) return CBT[b]; }
  return -1;
}
static void rescue(int wrecked);
static void enter_building(int b);
static void use_item(int k);
static void trip_start(void) { SV.tripSold = 0; SV.tripDug = 0; for (int i = 0; i < 3; i++) if (SV.jobs[i].kind == J_DIG && !SV.jobs[i].done) SV.jobs[i].have = 0; }
static void mine_update(u32 btn, u32 pr, float dt) {
  int ct = SV.ctrl;
  int pausePress = ct == CT_BUTTONS ? ((pr & BL_LEFT) && (btn & BL_RIGHT)) || ((pr & BL_RIGHT) && (btn & BL_LEFT)) : (pr & BL_LEFT) != 0;
  int itemsPress = ct == CT_BUTTONS ? (mineWheel >= 2 || mineWheel <= -2) : (pr & BL_RIGHT) != 0;
  if (pausePress) { scene = SC_PAUSE; sel = 0; snd(BSND_MENU); SV.px = P.x; SV.py = P.y; dirty = 1; urgent = 1; P.cruise = 0; P.autoDig = 0; return; }
  if (itemsPress) { scene = SC_ITEMS; sel = 0; SV.tips |= TIP_ITEMS; snd(BSND_MENU); P.cruise = 0; return; }
  SV.playFrac += dt; if (SV.playFrac >= 1) { SV.playFrac -= 1; SV.playT++; }
  if (hintT > 0) hintT -= dt;
  /* balloon ride */
  if (P.rising) {
    P.riseT += dt; P.y -= 260 * dt; P.x += ((START_TX * TS + 8) - P.x) * minf(1, dt * 2);
    if (P.y < -8) { P.y = -8; P.x = START_TX * TS + 8; P.rising = 0; P.vy = 0; P.ground = 1; P.drive = 0; }
    return;
  }
  float fuel0 = SV.fuel;
  /* turn the click wheel into drive, drill and fan, depending on the control style */
  int wantDown = 0, wantFan = 0, hold = 0; /* hold: -1/1 = keep driving that way this frame */
  P.door = door_at();
  if (P.door >= 0 && (pr & BL_CENTER)) { P.cruise = 0; P.autoDig = 0; enter_building(P.door); return; }
  switch (ct) {
    default: /* classic: the wheel queues tiles of driving (4 ticks per tile, about 5 tiles at most) */
      if (mineWheel) { P.drive = clampf(P.drive + mineWheel * 4.f, -80, 80); P.face = mineWheel > 0 ? 1 : -1; SV.tips |= TIP_DRIVE; }
      wantDown = (btn & BL_CENTER) != 0; wantFan = (btn & BL_PLAY) != 0; break;
    case CT_AIM: /* the wheel turns an arrow: left, up, right, down, clockwise, 12 ticks per step */
      if (mineWheel) { P.aimAcc += mineWheel; while (P.aimAcc >= 12) { P.aimAcc -= 12; P.aim = (P.aim + 1) & 3; snd(BSND_MENU); } while (P.aimAcc <= -12) { P.aimAcc += 12; P.aim = (P.aim + 3) & 3; snd(BSND_MENU); } SV.tips |= TIP_DRIVE; }
      if (btn & BL_CENTER) { if (P.aim == 0) hold = -1; else if (P.aim == 2) hold = 1; else if (P.aim == 1) wantFan = 1; else wantDown = 1; }
      if (btn & BL_PLAY) wantFan = 1; break;
    case CT_BUTTONS: /* << and >> are the drive buttons */
      hold = ((btn & BL_RIGHT) ? 1 : 0) - ((btn & BL_LEFT) ? 1 : 0); if (hold) SV.tips |= TIP_DRIVE;
      wantDown = (btn & BL_CENTER) != 0; wantFan = (btn & BL_PLAY) != 0; break;
    case CT_CRUISE: /* a small spin starts driving and it keeps going until you spin back or press centre */
      if (mineWheel >= 1 || mineWheel <= -1) { int d = mineWheel > 0 ? 1 : -1; P.cruise = P.cruise == -d ? 0 : d; SV.tips |= TIP_DRIVE; }
      if (pr & BL_CENTER) P.cruise = 0;
      hold = P.cruise; wantDown = (btn & BL_CENTER) != 0 && !P.cruise; wantFan = (btn & BL_PLAY) != 0; break;
    case CT_TOGGLE: /* taps switch drilling and the fan on and off */
      if (mineWheel) { P.drive = clampf(P.drive + mineWheel * 4.f, -80, 80); P.face = mineWheel > 0 ? 1 : -1; SV.tips |= TIP_DRIVE; }
      if (pr & BL_PLAY) { P.fanOn = !P.fanOn; if (P.fanOn) P.autoDig = 0; }
      if (pr & BL_CENTER) { P.autoDig = !P.autoDig; if (P.autoDig) P.fanOn = 0; }
      if (P.fanOn && P.y < -6 && P.vy <= 0) P.fanOn = 0; /* switch off once you are back up top */
      wantDown = P.autoDig; wantFan = P.fanOn; break;
  }
  if (hold) { P.drive = hold * 20.f; P.face = hold; } else if (ct == CT_AIM || ct == CT_BUTTONS || ct == CT_CRUISE) { if (!P.drilling) P.drive = 0; }
  if (SV.fuel <= 0) wantFan = 0;
  if (P.door >= 0) wantDown = 0;
  P.fan = wantFan;
  if (P.drilling) {
    P.drillT += dt; float u = clampf(P.drillT / P.drillDur, 0, 1);
    float tx = P.dtx * TS + 8, ty = P.dty * TS + 8; P.x = P.sx0 + (tx - P.sx0) * u; P.y = P.sy0 + (ty - P.sy0) * u;
    SV.fuel -= 0.22f * dt;
    if (!SV.lowfx && rnd() < dt * 18) { const Layer *L = &LAYERS[layer_of(P.dty)]; burst(P.x + P.ddir * 7, P.y + (P.ddir == 0 ? 8 : 0), 1, L->base, L->speck); }
    if (u >= 1) { finish_drill(); if (P.ddir) P.drive -= P.ddir * 16.f; if (P.drive * P.ddir < 0) P.drive = 0; }
  } else {
    /* horizontal */
    float top = drive_top(), tvx = 0;
    if (fabs_(P.drive) > 0.5f) tvx = signf(P.drive) * top;
    float acc = P.ground ? 900 : 600;
    if (tvx > P.vx) P.vx = minf(tvx, P.vx + acc * dt); else P.vx = maxf(tvx, P.vx - acc * dt);
    if (tvx == 0 && P.ground) { float cx = floor_(P.x / TS) * TS + 8, d = cx - P.x; if (fabs_(d) < 6) P.x += clampf(d, -40 * dt, 40 * dt); }
    if (tvx == 0 && !P.ground && fabs_(P.vy) > 20) { float cx = floor_(P.x / TS) * TS + 8, d = cx - P.x; P.x += clampf(d, -70 * dt, 70 * dt); }
    float nx = P.x + P.vx * dt; P.blocked = 0;
    /* corner help: slide into a tunnel when we are a few pixels above or below it */
    if (box_hits(nx, P.y) && fabs_(P.vx) > 1) { float ry = floor_(P.y / TS) * TS + 8; if (fabs_(P.y + 8 - (ry + 16)) < fabs_(P.y - ry)) ry += 16;
      float probe = P.x + signf(P.vx) * 3; if (fabs_(ry - P.y) <= 8 && !box_hits(P.x, ry) && !box_hits(probe, ry)) { P.y += clampf(ry - P.y, -220 * dt, 220 * dt); if (fabs_(ry - P.y) < 1.5f) { P.y = ry; if (P.vy > 0) P.vy = 0; } } }
    if (box_hits(nx, P.y)) {
      int dir = P.vx > 0 ? 1 : -1; P.blocked = dir;
      /* step neatly against the wall */
      if (dir > 0) nx = floor_((P.x + HW) / TS + 1) * TS - HW - 0.01f; else nx = floor_((P.x - HW) / TS) * TS + HW + 0.01f;
      if (box_hits(nx, P.y)) nx = P.x;
      P.vx = 0;
      /* drill sideways when standing level with the wall */
      int row = (int)floor_(P.y / TS), col = (int)floor_(P.x / TS) + dir;
      if (P.ground && P.drive * dir > 2 && fabs_(P.y - (row * TS + 8)) < 3 && row >= 0) {
        int t = tile_at(col, row), c = drill_check(t, row);
        if (c == 0) { P.x = floor_(P.x / TS) * TS + 8; P.y = row * TS + 8; start_drill(col, row, dir); }
        else { deny_drill(t); P.drive = 0; }
      } else if (P.ground && row < 0) P.drive = 0;
    }
    if (!P.drilling) {
      P.x = nx;
      if (fabs_(P.drive) > 0.5f) { float used = fabs_(P.vx) * dt; if (P.blocked) used = fabs_(P.drive); if (used >= fabs_(P.drive)) P.drive = 0; else P.drive -= signf(P.drive) * used; }
      /* vertical */
      float g = 520; P.vy += g * dt;
      if (wantFan) { P.vy -= fan_thrust() * dt; if (P.vy < -fan_top()) P.vy = -fan_top(); SV.tips |= P.y < 0 ? 0 : TIP_FLY;
        float use = 0.42f * (combo_on(K_FEATHER) ? 0.6f : 1) * (SV.event == E_THIN ? 1.3f : 1); SV.fuel -= use * dt; P.fanAnim += dt * 30; }
      if (P.vy > 480) P.vy = 480;
      float ny = P.y + P.vy * dt; int wasGround = P.ground; P.ground = 0;
      if (box_hits(P.x, ny) && fabs_(P.vy) > 1 && fabs_(P.drive) < 0.5f && !(P.vy > 0 && wasGround)) { float cx = floor_(P.x / TS) * TS + 8; if (fabs_(cx - P.x) <= 6 && !box_hits(cx, P.y) && !box_hits(cx, ny)) P.x += clampf(cx - P.x, -160 * dt, 160 * dt); }
      if (box_hits(P.x, ny)) {
        if (P.vy > 0) { ny = floor_((P.y + HH) / TS + 1) * TS - HH - 0.01f; if (box_hits(P.x, ny)) ny = P.y; P.ground = 1;
          if (!wasGround && P.vy > 330 && !(SV.tips & 64)) { SV.tips |= 64; toast(SV.ctrl == CT_TOGGLE ? "Tip: tap play while falling to land softly" : "Tip: hold play while falling to land softly", PYELLOW); }
          if (!wasGround && P.vy > 330) { float d = (P.vy - 330) * 0.05f * modv(U_SPRING); if (d > 0.5f) hurt(d, "fall"); snd(BSND_THUD); } }
        else { ny = floor_((P.y - HH) / TS) * TS + HH + 0.01f; if (box_hits(P.x, ny)) ny = P.y; }
        P.vy = 0;
      }
      P.y = ny;
      /* drill down */
      if (wantDown && P.ground) {
        int col = (int)floor_(P.x / TS), row = (int)floor_((P.y + HH + 1) / TS);
        if (fabs_(P.x - (col * TS + 8)) < 7.5f && row >= 0) {
          int t = tile_at(col, row), c = drill_check(t, row);
          if (c == 0) { P.x = col * TS + 8; start_drill(col, row, 0); } else deny_drill(t);
        }
      }
    }
  }
  /* charge use and heat */
  if (fabs_(P.vx) > 5) SV.fuel -= 0.07f * dt; SV.fuel -= 0.035f * dt;
  int row = (int)floor_(P.y / TS);
  if (row >= LAYERS[6].r0) { float heat = (row >= LAYERS[7].r0 ? 0.45f : 0.3f) * danger() * modv(U_COOL); if (heat > 0) { SV.hull -= heat * dt; P.heatT += dt; } }
  if (SV.fuel < 0) SV.fuel = 0;
  if (fuel0 > max_fuel() * 0.2f && SV.fuel <= max_fuel() * 0.2f) { toast("Low charge! Head up to the Pit stop", ORANGE); snd(BSND_WARN); }
  /* surface and trips */
  int surf = P.y < 0;
  if (P.onSurface && !surf && P.y > 24) { P.onSurface = 0; trip_start(); }
  if (surf) P.onSurface = 1;
  if (row >= 0) check_depth(row);
  boulders(dt);
  /* the bell */
  if (!SV.bellRung && P.y > (BELL_ROW + 8) * TS && fabs_(P.x - (19.5f * TS + 8)) < 26) {
    SV.bellRung = 1; dirty = 1; snd(BSND_BELL); scene = SC_ENDING; sel = 0; return;
  }
  if (SV.hull <= 0) { rescue(1); return; }
  if (SV.fuel <= 0 && !P.drilling && P.ground && !surf) { rescue(0); return; }
  if (SV.fuel <= 0 && surf && P.ground) SV.fuel = 0.5f; /* a little push on the surface so you can always reach the Pit stop */
  /* keep the save current: position is written every couple of seconds */
  SV.px = P.x; SV.py = P.y;
  { static float st = 0; st += dt; if (st > 2) { st = 0; dirty = 1; } }
}
static void rescue(int wrecked) {
#ifdef BL_TEST
  if (getenv_dbg()) printf("RESCUE wrecked%d x%.0f y%.0f fuel%.2f hull%.2f ground%d\n", wrecked, P.x, P.y, SV.fuel, SV.hull, P.ground);
#endif
  int row = (int)floor_(P.y / TS); if (row < 0) row = 0;
  u32 fee = 40 + (u32)(row * 3); if (fee > SV.cash) fee = SV.cash; SV.cash -= fee; SV.rescues++;
  int lost = 0; for (int k = 0; k < NORE; k++) { int keep = wrecked ? 0 : SV.cargo[k] / 2; lost += SV.cargo[k] - keep; if (SV.cargo[k]) SV.cargoV[k] = SV.cargoV[k] / SV.cargo[k] * keep; SV.cargo[k] = (u8)keep; }
  note_clear();
  note_add(wrecked ? "Your Lantern broke down." : "Your Lantern ran out of charge.");
  char b[48] = "A tow team winched you up from "; note_add(b); b[0] = 0; sputi(b, METRES(row), 1); scat(b, " M."); note_add(b);
  b[0] = 0; scat(b, "Tow fee "); smoney(b, fee); scat(b, ". Ore lost: "); sputi(b, lost, 0); scat(b, "."); note_add(b);
  note_add(wrecked ? "Tip: patch kits and a stronger hull help." : "Tip: watch the charge bar, or carry a spare cell.");
  SV.hull = maxf(SV.hull, max_hull() * 0.5f); SV.fuel = maxf(SV.fuel, max_fuel() * 0.5f);
  P.x = START_TX * TS + 8; P.y = -8; P.vx = P.vy = 0; P.drive = 0; P.drilling = 0; P.ground = 1; P.onSurface = 1;
  for (int k = SV.campMax; k >= 0; k--) if (camp_floor(k) <= row && camp_floor(k) >= SV.deepTop) { P.x = (CBX[0] + 1.5f) * TS; P.y = (camp_floor(k) - 1) * TS + 8; P.onSurface = 0; break; }
  for (int i = 0; i < NBOULD; i++) BO[i].active = 0;
  SV.px = P.x; SV.py = P.y; dirty = 1; noteKind = 1; scene = SC_NOTE; snd(BSND_WARN);
}
static void use_item(int k) {
  if (!SV.items[k]) { snd(BSND_DENY); toast("None left: buy more at the Store", LGREY); return; }
  int row = (int)floor_(P.y / TS);
  switch (k) {
    case I_CELL: if (SV.fuel >= max_fuel() - 0.1f) { toast("Charge is already full", LGREY); snd(BSND_DENY); return; } SV.fuel = minf(max_fuel(), SV.fuel + max_fuel() * 0.5f); snd(BSND_BUY); break;
    case I_PATCH: if (SV.hull >= max_hull() - 0.1f) { toast("Hull is already fine", LGREY); snd(BSND_DENY); return; } SV.hull = minf(max_hull(), SV.hull + max_hull() * 0.4f); snd(BSND_BUY); break;
    case I_BLAST: if (row < 0) { toast("Use it underground", LGREY); snd(BSND_DENY); return; } blast(); break;
    case I_BALLOON: if (row < 1) { toast("You are already up top", LGREY); snd(BSND_DENY); return; } P.rising = 1; P.riseT = 0; P.drilling = 0; snd(BSND_BALLOON); break;
    case I_POST: if (row < 3 || !P.ground) { toast("Plant it underground, standing on solid ground", LGREY); snd(BSND_DENY); return; }
      SV.wayX = (i16)floor_(P.x / TS); SV.wayRow = row; { char b[48] = "Way post planted at "; sputi(b, METRES(row), 1); scat(b, " M"); toast(b, YELLOW); } snd(BSND_POST); break;
  }
  SV.items[k]--; dirty = 1;
}

/* ================= buildings ================= */
#define MAXROW 12
static char rowL[MAXROW][44];static char rowR[MAXROW][20];
 static u8 rowC[MAXROW], rowOk[MAXROW]; static int nrow = 0;
static char foot[2][64]; static char saleL[10][40]; static int saleN = 0; static u32 saleTotal = 0;
static void row_add(const char *l, const char *r, int c, int ok) { if (nrow >= MAXROW) return; rowL[nrow][0] = 0; scat(rowL[nrow], l); rowR[nrow][0] = 0; scat(rowR[nrow], r); rowC[nrow] = (u8)c; rowOk[nrow] = (u8)ok; nrow++; }
static void next_ctrl(void);
static int roll_event(void) {
  if (SV.day < 3 || rnd() < 0.35f) return E_NONE;
  int e = 1 + (int)(rnd() * (NEV - 1)); if (e >= NEV) e = NEV - 1; return e;
}
static void do_sale(void) {
  saleN = 0; saleTotal = 0; u32 relicsBefore = 0; (void)relicsBefore;
  for (int k = 0; k < NORE; k++) if (SV.cargo[k]) {
    u32 v = cargo_value(k); saleTotal += v;
    if (saleN < 9) { char *b = saleL[saleN++]; b[0] = 0; sputi(b, SV.cargo[k], 0); scat(b, " x "); scat(b, ORES[k].name); scat(b, "  "); smoney(b, v); }
    SV.oreSold[k] = (u16)mini(65000, SV.oreSold[k] + SV.cargo[k]); job_progress(J_DELIVER, k, SV.cargo[k], 0); SV.cargo[k] = 0; SV.cargoV[k] = 0;
  }
  if (saleTotal) {
    SV.cash += saleTotal; SV.earned += saleTotal; SV.tripSold += saleTotal; if (SV.tripSold > SV.bestTrip) SV.bestTrip = SV.tripSold;
    job_progress(J_TRIPCASH, 0, (int)mini(65000, (int)(SV.tripSold / 10)), 1);
    SV.tips |= TIP_SELL; snd(BSND_SELL);
    SV.day++; SV.event = (u8)roll_event(); SV.eventOre = 0;
    if (SV.event == E_RICH) { int best = 0; for (int k = 0; k < NORE; k++) if (ORES[k].r0 <= SV.maxRow + 20) best = k; SV.eventOre = (u8)(rnd() * (best + 1)); if (SV.eventOre > best) SV.eventOre = (u8)best; }
  }
  dirty = 1;
}
static u32 pit_fuel_cost(void); static u32 pit_hull_cost(void);
static void enter_building(int b) {
  bld = b; sel = 0; tab = 0; scene = SC_BLD; SV.tips |= TIP_DOOR; snd(BSND_MENU); urgent = 1;
  P.drive = 0; P.vx = 0;
  if (b == B_MARKET) do_sale();
  if (b == B_PIT) { /* nobody gets stuck: a free top-up when you can't pay */
    int helped = 0;
    if (SV.fuel < max_fuel() * 0.5f && SV.cash < pit_fuel_cost()) { SV.fuel = max_fuel() * 0.5f; helped = 1; }
    if (SV.hull < max_hull() * 0.35f && SV.cash < pit_hull_cost()) { SV.hull = max_hull() * 0.35f; helped = 1; }
    if (helped) { toast("Short of cash? The pit crew topped you up for free", LGREEN); dirty = 1; }
  }
}
static u32 pit_fuel_cost(void) { float need = max_fuel() - SV.fuel; float c = need * FUEL_PRICE * (SV.event == E_CHEAP ? 0.5f : 1); return need > 0.05f ? (u32)(c + 0.99f) : 0; }
static u32 pit_hull_cost(void) { float need = max_hull() - SV.hull; float c = need * HULL_PRICE * (SV.event == E_CHEAP ? 0.5f : 1); return need > 0.05f ? (u32)(c + 0.99f) : 0; }
static u32 lift_cost(void) { return SV.wayRow < 0 ? 0 : 20 + (u32)SV.wayRow; }
static u32 camp_ride_cost(int k) { return 50 + (u32)camp_floor(k) / 2; }
static int way_ok(void) { return SV.wayRow >= 0 && (SV.wayRow < WH || (SV.wayRow >= SV.deepTop && SV.wayRow < SV.deepTop + DWIN)); }
static void ride_to(float x, float y) { P.x = x; P.y = y; P.vx = P.vy = 0; P.ground = 0; P.drive = 0; P.onSurface = y < 0; P.drilling = 0; trip_start(); dirty = 1;
  for (int i = 0; i < NBOULD; i++) BO[i].active = 0; camX = clampf(P.x - 160, 0, WW * TS - BL_W); camY = P.y - 120; scene = SC_MINE; snd(BSND_BALLOON); }
static int ws_rows(void) { return tab == 0 ? 7 : tab == 1 ? NMOD : tab == 2 ? NMOD : NCOMBO; }
static const char *WS_TABS[4] = { "Rig", "Modules", "Fit", "Combos" };
static void up_effect(char *b, int k, int l) {
  b[0] = 0; float v = upv(k, l);
  switch (k) {
    case U_DRILL: scat(b, "Digs to "); sputi(b, depth_limit_m(l), 1); scat(b, " M"); if (l >= 6) scat(b, ", cuts rock"); break;
    case U_HULL: scat(b, "Hull "); sputi(b, (i32)v, 0); break;
    case U_BATT: scat(b, "Charge "); sputi(b, (i32)v, 0); break;
    case U_FAN: scat(b, "Lift "); sputi(b, (i32)(v / 10), 0); scat(b, ", top speed "); sputi(b, (i32)(80 + mini(l, 9) * 32), 0); break;
    case U_CARGO: scat(b, "Holds "); sputi(b, (i32)v, 0); scat(b, " ore"); break;
    case U_LAMP: scat(b, "Light reaches "); sputi(b, (i32)(v * 10 + 0.5f) / 10, 0); if (((i32)(v * 10 + 0.5f)) % 10) { scat(b, "."); sputi(b, ((i32)(v * 10 + 0.5f)) % 10, 0); } scat(b, " tiles"); break;
    case U_CHASSIS: sputi(b, (i32)v, 0); scat(b, v > 1 ? " module slots" : " module slot"); break;
    case U_SENSE: scat(b, "Senses ore "); sputi(b, (i32)v, 0); scat(b, " tiles away"); break;
    case U_COOL: scat(b, "Heat damage x"); sputi(b, (i32)(v * 100), 0); scat(b, "%"); break;
    case U_SPRING: scat(b, "Fall damage x"); sputi(b, (i32)(v * 100), 0); scat(b, "%"); break;
    case U_SEAL: scat(b, "Water damage x"); sputi(b, (i32)(v * 100), 0); scat(b, "%"); break;
    case U_PRESS: scat(b, "Ore sells +"); sputi(b, (i32)((v - 1) * 100 + 0.5f), 0); scat(b, "%"); break;
    case U_RECYC: scat(b, "Drilling refunds "); sputi(b, (i32)(v * 100), 0); scat(b, "%"); break;
  }
}
static void build_rows(void) {
  nrow = 0; foot[0][0] = foot[1][0] = 0; char a[48], c[24];
  switch (bld) {
    case B_PIT: {
      u32 f = pit_fuel_cost(), h = pit_hull_cost();
      a[0] = 0; scat(a, "Refill and repair"); c[0] = 0; if (f + h) smoney(c, f + h); else scat(c, "All good"); row_add(a, c, YELLOW, f + h > 0);
      c[0] = 0; if (f) smoney(c, f); else scat(c, "Full"); row_add("Refill charge only", c, WHITE, f > 0);
      c[0] = 0; if (h) smoney(c, h); else scat(c, "Fine"); row_add("Repair hull only", c, WHITE, h > 0);
      scat(foot[0], "If you're short of cash, you get as much as you can pay for.");
      if (SV.event == E_CHEAP) scat(foot[1], "Today: cheap charge, half price!");
      break; }
    case B_WORKSHOP:
      if (tab == 0 || tab == 1) {
        int k0 = tab == 0 ? 0 : M0, k1 = tab == 0 ? M0 : NU;
        for (int k = k0; k < k1; k++) { int l = SV.lv[k]; a[0] = 0; scat(a, UPS[k].name); scat(a, ": "); { char tn[32]; tier_name(tn, k, l); scat(a, l == 0 && k >= M0 ? "not owned" : tn); } c[0] = 0; u32 cost = up_cost(k);
          if (!cost) scat(c, "Max"); else smoney(c, cost); row_add(a, c, !cost ? LGREY : SV.cash >= cost ? YELLOW : GREYB, cost && SV.cash >= cost); }
        int k = (tab == 0 ? 0 : M0) + sel; if (k < NU) { int l = SV.lv[k];
          if (k >= M0) { scat(foot[0], MOD_DOES[k - M0]); scat(foot[0], ". "); }
          if (l + 1 <= lv_max(k)) { char tn[32]; tier_name(tn, k, l + 1); scat(foot[0], "Next: "); scat(foot[0], tn); up_effect(foot[1], k, l + 1); } else { scat(foot[0], "Fully upgraded."); up_effect(foot[1], k, l); }
          if (k >= M0 && l == 0) scat(foot[1], ". Fit it on the Fit tab"); }
      } else if (tab == 2) {
        for (int k = M0; k < NU; k++) { a[0] = 0; scat(a, UPS[k].name); c[0] = 0; scat(c, SV.lv[k] == 0 ? "not owned" : fitted(k) ? "Fitted" : "Off"); row_add(a, c, fitted(k) ? LGREEN : SV.lv[k] ? WHITE : GREYB, SV.lv[k] > 0); }
        scat(foot[0], "Slots used: "); sputi(foot[0], slots_used(), 0); scat(foot[0], " of "); sputi(foot[0], slots(), 0); scat(foot[0], ". Play fits or removes.");
        scat(foot[1], "A better chassis gives more slots.");
      } else {
        for (int q = 0; q < NCOMBO; q++) row_add(COMBOS[q].name, combo_on(q) ? "Active" : "", combo_on(q) ? LGREEN : WHITE, 1);
        scat(foot[0], "Needs: "); scat(foot[0], COMBOS[sel].need); scat(foot[1], COMBOS[sel].does);
      }
      break;
    case B_STORE:
      for (int k = 0; k < NI; k++) { a[0] = 0; scat(a, ITEMS[k].name); scat(a, " ("); sputi(a, SV.items[k], 0); scat(a, ")"); c[0] = 0; smoney(c, ITEMS[k].price);
        int ok = SV.items[k] < ITEM_MAX && SV.cash >= ITEMS[k].price; row_add(a, SV.items[k] >= ITEM_MAX ? "Full" : c, ok ? YELLOW : GREYB, ok); }
      scat(foot[0], ITEMS[sel].does); scat(foot[1], "You can carry 5 of each. Use them with >> in the mine.");
      break;
    case B_BOARD:
      for (int i = 0; i < 3; i++) { Job *j = &SV.jobs[i]; job_text(j, a, 0); c[0] = 0; if (j->done) scat(c, "Claim!"); else { smoney(c, j->reward); }
        row_add(a, c, j->done ? LGREEN : WHITE, j->done); }
      { Job *j = &SV.jobs[sel < 3 ? sel : 0]; if (j->done) scat(foot[0], "Done! Press play to claim the reward.");
        else if (j->kind == J_DEPTH) { scat(foot[0], "Deepest so far: "); sputi(foot[0], METRES(SV.maxRow), 1); scat(foot[0], " M"); }
        else { scat(foot[0], "Progress: "); sputi(foot[0], j->have, 0); scat(foot[0], " of "); sputi(foot[0], j->need, 0); }
        if (j->kind == J_TRIPCASH || j->kind == J_DIG) scat(foot[1], "A trip starts when you leave the village."); }
      break;
    case B_CAMPLIFT:
      c[0] = 0; smoney(c, 30); row_add("Ride up to Thimblewick", c, SV.cash >= 30 ? YELLOW : GREYB, SV.cash >= 30);
      if (way_ok() && SV.wayRow > (int)floor_(P.y / TS)) { a[0] = 0; scat(a, "Ride down to the way post at "); sputi(a, METRES(SV.wayRow), 1); scat(a, " M"); c[0] = 0; smoney(c, lift_cost()); row_add(a, c, SV.cash >= lift_cost() ? YELLOW : GREYB, SV.cash >= lift_cost()); }
      scat(foot[0], "Old tunnels above the camps cave in, so the lift"); scat(foot[1], "is the way home. Your village Lift brings you back.");
      break;
    case B_LIFT:
      if (SV.campMax >= 0) { a[0] = 0; scat(a, "Ride down to Camp "); sputi(a, SV.campMax + 1, 0); scat(a, " ("); sputi(a, METRES(camp_floor(SV.campMax)), 1); scat(a, " M)"); c[0] = 0; smoney(c, camp_ride_cost(SV.campMax));
        row_add(a, c, SV.cash >= camp_ride_cost(SV.campMax) ? YELLOW : GREYB, SV.cash >= camp_ride_cost(SV.campMax)); }
      if (way_ok()) { a[0] = 0; scat(a, "Ride down to "); sputi(a, METRES(SV.wayRow), 1); scat(a, " M"); c[0] = 0; smoney(c, lift_cost()); row_add(a, c, SV.cash >= lift_cost() ? YELLOW : GREYB, SV.cash >= lift_cost()); }
      else row_add("No way post planted yet", "", GREYB, 0);
      scat(foot[0], "Buy a way post at the Store and plant it deep with >>.");
      scat(foot[1], "The lift then takes you straight back down.");
      break;
    case B_HOME: {
      a[0] = 0; scat(a, "Relics found: "); sputi(a, __builtin_popcount(SV.relics), 0); scat(a, " of 8"); row_add(a, "", PYELLOW, 1);
      row_add("Records", "", WHITE, 1); row_add("How to play", "", WHITE, 1);
      row_add("Sound", SV.mute ? "Off" : "On", WHITE, 1); row_add("Low effects", SV.lowfx ? "On" : "Off", WHITE, 1);
      { char cn[24] = ""; scat(cn, CTRLS[SV.ctrl].name); scat(cn, " ("); sputi(cn, SV.ctrl + 1, 0); scat(cn, "/5)"); row_add("Controls", cn, LGREEN, 1); }
      if (SV.bellRung) row_add("Start a new season", "", PYELLOW, 1);
      if (sel == 0) { for (int l = 0; l < NLAYER; l++) if ((SV.relics >> l) & 1) { if (foot[0][0] && tw(foot[0], 1) > 200) { if (foot[1][0]) scat(foot[1], ", "); scat(foot[1], RELICS[l].name); } else { if (foot[0][0]) scat(foot[0], ", "); scat(foot[0], RELICS[l].name); } }
        if (!SV.relics) scat(foot[0], "One relic hides in every layer of the hill."); }
      if (sel == 1) { scat(foot[0], "Deepest "); sputi(foot[0], METRES(SV.maxRow), 1); scat(foot[0], " M, best trip "); smoney(foot[0], SV.bestTrip);
        scat(foot[1], "Earned "); smoney(foot[1], SV.earned); scat(foot[1], ", played "); sputi(foot[1], SV.playT / 60, 1); scat(foot[1], " min"); }
      if (sel == 5) { scat(foot[0], CTRLS[SV.ctrl].what); scat(foot[1], "Play: switch to the next style. Pause shows it too."); }
      if (sel == 6) { scat(foot[0], "Fresh hill, cash and rig. Ore sells 25% more"); scat(foot[1], "for each season you finish."); }
      break; }
    default: break;
  }
}
static void claim_job(int i) { Job *j = &SV.jobs[i]; if (!j->done) { snd(BSND_DENY); return; } SV.cash += j->reward; SV.earned += j->reward; snd(BSND_BUY);
  char b[40] = "Claimed "; smoney(b, j->reward); toast(b, YELLOW); new_job(i); dirty = 1; }
static void new_season(void) { u32 s = SV.seed * 2654435761u + 12345u; SV.season++; fresh_save(s); gen_world(); memset(&P, 0, sizeof P); P.x = SV.px; P.y = SV.py; P.ground = 1; P.onSurface = 1; P.face = 1; scene = SC_STORY; storyPage = 0; SV.started = 1; }
static void bld_act(void) {
  switch (bld) {
    case B_PIT: {
      u32 f = pit_fuel_cost(), h = pit_hull_cost(); int doF = sel == 0 || sel == 1, doH = sel == 0 || sel == 2; float mul = SV.event == E_CHEAP ? 0.5f : 1;
      if ((!doF || !f) && (!doH || !h)) { snd(BSND_DENY); return; }
      if (SV.cash == 0) { snd(BSND_DENY); toast("No cash. Sell ore at the Market first", ORANGE); return; }
      if (doF && f) { u32 pay = f <= SV.cash ? f : SV.cash; SV.fuel = minf(max_fuel(), SV.fuel + pay / (FUEL_PRICE * mul)); SV.cash -= pay; }
      if (doH && h) { u32 pay = h <= SV.cash ? h : SV.cash; SV.hull = minf(max_hull(), SV.hull + pay / (HULL_PRICE * mul)); SV.cash -= pay; }
      snd(BSND_BUY); dirty = 1; break; }
    case B_WORKSHOP:
      if (tab <= 1) { int k = (tab == 0 ? 0 : M0) + sel; u32 c = up_cost(k);
        if (!c || SV.cash < c) { snd(BSND_DENY); return; }
        SV.cash -= c; SV.lv[k]++; snd(BSND_BUY); dirty = 1;
        if (k == U_HULL) SV.hull += upv(k, SV.lv[k]) - upv(k, SV.lv[k] - 1);
        if (k == U_BATT) SV.fuel += upv(k, SV.lv[k]) - upv(k, SV.lv[k] - 1);
        if (k >= M0 && SV.lv[k] == 1 && slots_used() < slots()) { SV.equip |= (u8)(1 << (k - M0)); toast("Bought and fitted", LGREEN); }
        else if (k >= M0 && SV.lv[k] == 1) toast("Bought. All slots are full: swap it in on the Fit tab", YELLOW);
      } else if (tab == 2) { int k = M0 + sel; if (!SV.lv[k]) { snd(BSND_DENY); return; }
        if (fitted(k)) { SV.equip &= (u8)~(1 << (k - M0)); snd(BSND_MENU); } else if (slots_used() < slots()) { SV.equip |= (u8)(1 << (k - M0)); snd(BSND_BUY); } else { snd(BSND_DENY); toast("All slots full: take another module off first", ORANGE); }
        dirty = 1; }
      break;
    case B_STORE: if (SV.items[sel] >= ITEM_MAX || SV.cash < ITEMS[sel].price) { snd(BSND_DENY); return; } SV.cash -= ITEMS[sel].price; SV.items[sel]++; snd(BSND_BUY); dirty = 1; break;
    case B_BOARD: claim_job(sel); break;
    case B_LIFT: case B_CAMPLIFT: {
      int camp = bld == B_LIFT && SV.campMax >= 0, up = bld == B_CAMPLIFT && sel == 0;
      if (up) { if (SV.cash < 30) { snd(BSND_DENY); return; } SV.cash -= 30; ride_to((BX[B_LIFT] + 1.5f) * TS, -8); break; }
      if (camp && sel == 0) { u32 c = camp_ride_cost(SV.campMax); if (SV.cash < c) { snd(BSND_DENY); return; } SV.cash -= c; ride_to((CBX[3] + 1.5f) * TS, (camp_floor(SV.campMax) - 1) * TS + 8); break; }
      if (!way_ok() || SV.cash < lift_cost() || sel > 1) { snd(BSND_DENY); return; }
      SV.cash -= lift_cost(); ride_to(SV.wayX * TS + 8, SV.wayRow * TS + 8); break; }
    case B_HOME:
      if (sel == 2) { scene = SC_HELP; storyPage = 0; snd(BSND_MENU); }
      else if (sel == 3) { SV.mute = !SV.mute; dirty = 1; snd(BSND_MENU); }
      else if (sel == 4) { SV.lowfx = !SV.lowfx; dirty = 1; snd(BSND_MENU); }
      else if (sel == 5) { next_ctrl(); snd(BSND_MENU); }
      else if (sel == 6 && SV.bellRung) new_season();
      break;
  }
}
static void scene_bld(u32 pr) {
  if (bld == B_MARKET) { if (pr & (BL_PLAY | BL_CENTER | BL_LEFT)) { scene = SC_MINE; snd(BSND_MENU); } return; }
  if (bld == B_WORKSHOP && (pr & BL_RIGHT)) { tab = (tab + 1) & 3; sel = 0; snd(BSND_MENU); }
  build_rows();
  if (nav && nrow) { sel += nav; if (sel < 0) sel = 0; if (sel >= nrow) sel = nrow - 1; snd(BSND_MENU); build_rows(); }
  if (pr & (BL_PLAY | BL_CENTER)) { bld_act(); if (scene == SC_BLD) build_rows(); }
  if (pr & BL_LEFT) { if (bld == B_WORKSHOP && tab) { tab = 0; sel = 0; } else scene = SC_MINE; snd(BSND_MENU); }
}

/* ================= drawing: village ================= */
static void draw_building_at(int b, int tx, int groundY) {
  int x = tx * TS - icx, gy = groundY - icy; /* gy = ground line on screen */
  if (x > BL_W || x + 48 < 0 || gy < -2 || gy > BL_H + 60) return;
  switch (b) {
    case B_PIT: rectf(x + 4, gy - 30, 40, 30, LGREY); trif(x + 1, gy - 30, x + 24, gy - 44, x + 47, gy - 30, RED); rectf(x + 16, gy - 20, 16, 20, SLATE);
      rectf(x + 36, gy - 18, 7, 18, RED); rectf(x + 37, gy - 16, 5, 4, PYELLOW); line(x + 43, gy - 14, x + 46, gy - 6, INK); textc(x + 24, gy - 29, "PIT", INK, 1, 0); break;
    case B_MARKET: rectf(x + 3, gy - 28, 42, 28, SAND); for (int i = 0; i < 6; i++) rectf(x + 1 + i * 8, gy - 36, 8, 8, i & 1 ? WHITE : RED); trif(x + 1, gy - 36, x + 24, gy - 46, x + 47, gy - 36, DRED);
      rectf(x + 18, gy - 18, 12, 18, BROWN); rectf(x + 6, gy - 22, 9, 8, PSKY); rectf(x + 33, gy - 22, 9, 8, PSKY); circf(x + 10, gy - 4, 3, YELLOW); circf(x + 38, gy - 4, 3, ORANGE); break;
    case B_WORKSHOP: rectf(x + 2, gy - 32, 44, 32, GREYB); rectf(x + 2, gy - 36, 44, 4, RDARK); rectf(x + 14, gy - 24, 20, 24, STEEL); for (int i = 0; i < 5; i++) hline(x + 15, x + 32, gy - 22 + i * 5, SLATE);
      circf(x + 8, gy - 26, 4, YELLOW); circf(x + 8, gy - 26, 2, GREYB); rectf(x + 38, gy - 46, 5, 10, RDARK); break;
    case B_STORE: rectf(x + 4, gy - 28, 40, 28, GREEN); trif(x + 2, gy - 28, x + 24, gy - 42, x + 46, gy - 28, DGREEN); rectf(x + 19, gy - 18, 10, 18, DBROWN); rectf(x + 7, gy - 22, 9, 9, PYELLOW); rectf(x + 32, gy - 22, 9, 9, PYELLOW);
      textc(x + 24, gy - 40, "SHOP", WHITE, 1, 0); break;
    case B_BOARD: rectf(x + 8, gy - 26, 3, 26, DBROWN); rectf(x + 37, gy - 26, 3, 26, DBROWN); rectf(x + 4, gy - 34, 40, 20, TAN); recto(x + 4, gy - 34, 40, 20, BROWN);
      rectf(x + 8, gy - 31, 10, 7, WHITE); rectf(x + 21, gy - 30, 9, 8, PYELLOW); rectf(x + 33, gy - 31, 8, 6, PSKY); for (int i = 0; i < 3; i++) pset(x + 12 + i * 12, gy - 32, RED); break;
    case B_LIFT: for (int i = 0; i < 2; i++) { int px = x + 8 + i * 30; line(px, gy, px + (i ? -6 : 6), gy - 46, RDARK); line(px + 2, gy, px + (i ? -4 : 8), gy - 46, RDARK); }
      rectf(x + 10, gy - 48, 28, 4, RDARK); circf(x + 24, gy - 46, 4, GREYB); line(x + 24, gy - 44, x + 24, gy - 14, INK); rectf(x + 17, gy - 14, 14, 12, ORANGE); recto(x + 17, gy - 14, 14, 12, DBROWN); break;
    case B_HOME: rectf(x + 6, gy - 26, 36, 26, PYELLOW); trif(x + 2, gy - 26, x + 24, gy - 44, x + 46, gy - 26, BROWN); rectf(x + 33, gy - 42, 5, 10, DRED); rectf(x + 20, gy - 16, 9, 16, DBROWN);
      rectf(x + 10, gy - 20, 7, 7, ORANGE); rectf(x + 32, gy - 20, 7, 7, ORANGE); for (int i = 0; i < 4; i++) pset(x + 4 + i * 13, gy - 1, PINK); break;
    case B_CAMPLIFT: rectf(x + 8, gy - 48, 3, 48, RDARK); rectf(x + 37, gy - 48, 3, 48, RDARK); line(x + 24, gy - 48, x + 24, gy - 14, LGREY);
      rectf(x + 17, gy - 14, 14, 12, ORANGE); recto(x + 17, gy - 14, 14, 12, DBROWN); textc(x + 24, gy - 32, "UP", PYELLOW, 1, 0); break;
  }
}
static void draw_building(int b) { draw_building_at(b, BX[b], 0); }
static void draw_camps(void) {
  int r0 = icy / TS, r1 = r0 + 16;
  for (int r = r0; r <= r1; r++) { int k = camp_of_row(r); if (k < 0 || r != camp_floor(k)) continue;
    int gy = r * TS; for (int b = 0; b < 4; b++) draw_building_at(CBT[b], CBX[b], gy);
    for (int i = 0; i < 6; i++) { int lx = (2 + i * 7) * TS + 8 - icx, ly = gy - 60 - icy; line(lx, ly - 4, lx, ly, RDARK); circf(lx, ly + 3, 3, ((int)(T * 3 + i) & 3) || SV.lowfx ? PYELLOW : YELLOW); }
    char b[24] = "CAMP "; sputi(b, k + 1, 0); textc(19 * TS + 8 - icx, gy - 56 - icy, b, PYELLOW, 2, 1); }
}
/* ================= drawing: the rig, sense, HUD ================= */
static void draw_rig(int cx, int cy, int face, int ddir, int drilling, int fan, float fanA, int hurtFlash) {
  int body = hurtFlash ? WHITE : ORANGE, x = cx - 8, y = cy - 8;
  /* fan on top */
  rectf(x + 7, y - 1, 2, 2, RDARK);
  if (fan) { int f = (int)fanA & 1; hline(x + (f ? 2 : 4), x + (f ? 13 : 11), y - 2, LGREY); }
  else hline(x + 4, x + 11, y - 2, GREYB);
  /* cabin dome with Pell inside */
  ellf(x + 8, y + 5, 5, 4, PSKY); ellf(x + 8, y + 6, 3, 2, BROWN); pset(x + 6, y + 3, DBROWN); pset(x + 8, y + 2, DBROWN); pset(x + 10, y + 3, DBROWN);
  pset(x + 8 + face, y + 6, INK); pset(x + 9 + face * 2, y + 7, SAND); hline(x + 3, x + 13, y + 9, YELLOW);
  rectf(x + 2, y + 9, 12, 4, body); pset(x + 3, y + 10, PYELLOW);
  /* lamp */
  rectf(face > 0 ? x + 13 : x + 1, y + 9, 2, 2, PYELLOW);
  /* treads */
  rectf(x + 1, y + 13, 14, 3, INK); for (int i = 0; i < 4; i++) pset(x + 2 + i * 4 + (((int)(T * 12)) & 1 && drilling ? 1 : 0), y + 14, GREYB);
  /* drill bit */
  int wob = drilling ? ((int)(T * 30) & 1) : 0;
  if (ddir == 0 && drilling) { trif(x + 5, y + 15, x + 11, y + 15, x + 8 + wob, y + 20, LGREY); pset(x + 8, y + 17, WHITE); }
  else { int dx = face > 0 ? x + 15 : x; int tip = face > 0 ? dx + 5 : dx - 5; trif(dx, y + 9 - wob, dx, y + 14 + wob, tip, y + 11, LGREY); pset(face > 0 ? dx + 2 : dx - 2, y + 11, WHITE); }
}
static int lit_at(int sx, int sy) { if (sx < 0 || sy < 0 || sx >= BL_W || sy >= BL_H) return 0; return lightL[sy >> 2][sx >> 2]; }
static void draw_sense(void) {
  float R = sense_r(); if (R <= 0) return; int lh = combo_on(K_LIGHTHOUSE);
  int ptx = (int)floor_(P.x / TS), pty = (int)floor_(P.y / TS), ir = (int)R + 1;
  for (int ty = pty - ir; ty <= pty + ir; ty++) for (int tx = ptx - ir; tx <= ptx + ir; tx++) {
    if (ty < 0) continue; int t = tile_at(tx, ty); float dx = tx - ptx, dy = ty - pty; if (dx * dx + dy * dy > R * R) continue;
    int c = -1; if (t >= T_ORE) c = ORES[t - T_ORE].c1; else if (lh && (t == T_CHEST || t == T_RELIC || t == T_CELL)) c = YELLOW; else if (lh && (t == T_GAS || t == T_WATER || t == T_MAGMA)) c = RED;
    if (c < 0) continue; int sx = tx * TS + 8 - icx, sy = ty * TS + 8 - icy; if (lit_at(sx, sy) > 10) continue;
    if (sx < 2 || sy < 16 || sx > BL_W - 3 || sy > BL_H - 12) continue;
    gem(sx, sy, c, t >= T_ORE && t - T_ORE >= 5 ? WHITE : c); if (t == T_GAS || t == T_WATER || t == T_MAGMA) { pset(sx - 2, sy - 2, c); pset(sx + 2, sy + 2, c); pset(sx - 2, sy + 2, c); pset(sx + 2, sy - 2, c); }
  }
}
static void bar(int x, int y, int w, float f, int c, int bg) { rectf(x, y, w, 6, bg); int n = (int)(clampf(f, 0, 1) * w + 0.5f); if (n) rectf(x, y, n, 6, c); }
static void draw_hud(void) {
  char b[64];
  rectf(0, 0, BL_W, 18, INK); hline(0, BL_W - 1, 18, SLATE);
  float ff = SV.fuel / max_fuel(), hf2 = SV.hull / max_hull();
  int lowF = ff < 0.2f && ((int)(T * 3) & 1);
  /* charge: a battery, hull: a shield, cargo: a gem */
  recto(3, 4, 7, 11, lowF ? RED : PYELLOW); rectf(5, 3, 3, 1, lowF ? RED : PYELLOW); rectf(5, 6 + (int)(7 * (1 - clampf(ff, 0, 1))), 3, 7 - (int)(7 * (1 - clampf(ff, 0, 1))), ff < 0.2f ? RED : YELLOW);
  bar(13, 7, 38, ff, ff < 0.2f ? RED : YELLOW, SLATE);
  trif(58, 4, 68, 4, 63, 15, hf2 < 0.25f ? RED : LGREY); rectf(58, 4, 11, 4, hf2 < 0.25f ? RED : LGREY);
  bar(72, 7, 38, hf2, hf2 < 0.25f ? RED : LGREEN, SLATE);
  gem(121, 9, TAN, YELLOW); gem(119, 11, ORANGE, YELLOW); gem(123, 11, TAN, ORANGE);
  b[0] = 0; sputi(b, cargo_n(), 0); scat(b, "/"); sputi(b, cargo_cap(), 0); text(129, 4, b, cargo_n() >= cargo_cap() ? ORANGE : WHITE, 1);
  char m[24] = ""; smoney(m, SV.cash); textr(317, 4, m, YELLOW, 1);
  int row = (int)floor_(P.y / TS); b[0] = 0; sputi(b, row < 0 ? 0 : METRES(row), 1); scat(b, "M"); textr(mini(240, 309 - tw(m, 1)), 4, b, PSKY, 1);
  /* bottom lines: tip, door, toast or goal */
  b[0] = 0; int col = LGREY;
  if (toastT > 0) { scat(b, toastS); col = toastC; }
  else if (P.door >= 0) { scat(b, "Centre: enter the "); scat(b, BNAME[P.door]); col = PYELLOW; }
  else if (!(SV.tips & TIP_DRIVE)) { scat(b, CTRLS[SV.ctrl].tipDrive); col = PYELLOW; }
  else if (!(SV.tips & TIP_DRILL) && P.y < 40) { scat(b, CTRLS[SV.ctrl].tipDrill); col = PYELLOW; }
  else if (!(SV.tips & TIP_FLY) && P.y > 40 && (cargo_n() >= 3 || SV.fuel < max_fuel() * 0.5f)) { scat(b, CTRLS[SV.ctrl].tipFly); col = PYELLOW; }
  else if (SV.ctrl == CT_TOGGLE && (P.autoDig || P.fanOn)) { scat(b, P.autoDig ? "Drilling on: tap centre to stop" : "Fan on: tap play to switch it off"); col = PYELLOW; }
  else if (!(SV.tips & TIP_SELL) && cargo_n() > 0 && P.y < 0) { scat(b, "Sell your ore at the Market"); col = PYELLOW; }
  else if (!(SV.tips & TIP_ITEMS) && SV.day >= 2 && P.y > 40) { scat(b, CTRLS[SV.ctrl].tipItems); col = PYELLOW; }
  else if (P.y < 0 && SV.event) { scat(b, "Today: "); scat(b, EV_NAME[SV.event]); scat(b, ". "); if (SV.event == E_RICH) { scat(b, ORES[SV.eventOre].name); scat(b, " sells x2"); } else scat(b, EV_DOES[SV.event]); col = LILAC; }
  else next_goal_text(b);
  char L[2][44]; int n = wrapt(b, 38, L, 2);
  rectf(0, BL_H - 27, BL_W, 27, INK); hline(0, BL_W - 1, BL_H - 27, SLATE);
  if (n == 1) textc(BL_W / 2, BL_H - 19, L[0], col, 1, 0); else { textc(BL_W / 2, BL_H - 25, L[0], col, 1, 0); textc(BL_W / 2, BL_H - 13, L[1], col, 1, 0); }
}
static void draw_bell(void) {
  int cx = (int)(19.5f * TS + 8) - icx, top = (BELL_ROW + 10) * TS + 14 - icy;
  if (top > BL_H || top < -80) return;
  line(cx, top - 150, cx, top, RDARK);
  trif(cx - 6, top, cx + 6, top, cx, top - 4, YELLOW);
  for (int y = 0; y < 30; y++) { int w = 6 + y * y / 60 + y / 3; hline(cx - w, cx + w, top + y, y > 26 ? ORANGE : (y & 7) == 3 ? PYELLOW : YELLOW); }
  rectf(cx - 2, top + 30, 4, 4, ORANGE);
  if (!SV.bellRung) textc(cx, top - 54, "THE DEEP BELL", PYELLOW, 1, 1);
}
static void draw_world(void) {
  icx = (int)(camX + (camX >= 0 ? 0.5f : -0.5f)); icy = (int)(camY + (camY >= 0 ? 0.5f : -0.5f));
  draw_sky();
  draw_tiles();
  for (int b = 0; b < NBLD; b++) draw_building(b);
  draw_camps();
  if (SV.wayRow >= 0) { int sx = SV.wayX * TS + 8 - icx, sy = SV.wayRow * TS - icy; if (sy > -20 && sy < BL_H + 20) { rectf(sx - 1, sy + 2, 2, 14, LGREY); trif(sx + 1, sy + 2, sx + 8, sy + 5, sx + 1, sy + 8, YELLOW); } }
  draw_bell();
  for (int i = 0; i < NBOULD; i++) if (BO[i].active) { int sx = (int)BO[i].x - icx + (BO[i].shake > 0 ? ((int)(T * 40) & 1) * 2 - 1 : 0), sy = (int)BO[i].y - icy; rectf(sx - 8, sy - 8, 16, 16, LAYERS[layer_of(BO[i].ty)].back); ellf(sx, sy + 1, 7, 6, GREYB); ellf(sx - 1, sy, 5, 4, LGREY); }
  if (!P.rising) draw_rig((int)P.x - icx, (int)P.y - icy, P.face ? P.face : 1, P.ddir, P.drilling, P.fan, P.fanAnim, P.hurtT > 0 && ((int)(T * 20) & 1));
  else { int sx = (int)P.x - icx, sy = (int)P.y - icy; draw_rig(sx, sy, 1, 0, 0, 0, 0, 0); line(sx, sy - 9, sx, sy - 20, WHITE); ellf(sx, sy - 28, 8, 10, RED); ellf(sx - 3, sy - 31, 2, 3, PINK); }
  compute_light(lamp_r()); apply_dark(); draw_sense();
  if (SV.ctrl == CT_AIM && !P.rising && !P.drilling) { /* the Aim style's arrow, drawn after the dark so it always shows */
    static const i8 AD[4][2] = { { -1, 0 }, { 0, -1 }, { 1, 0 }, { 0, 1 } }; int cx = (int)P.x - icx, cy = (int)P.y - icy, dx = AD[P.aim][0], dy = AD[P.aim][1];
    int tx = cx + dx * 15, ty = cy + dy * 15; line(cx + dx * 9, cy + dy * 9, tx, ty, PYELLOW);
    trif(tx + dx * 4, ty + dy * 4, tx - dy * 4, ty + dx * 4, tx + dy * 4, ty - dx * 4, PYELLOW); }
  if (SV.ctrl == CT_CRUISE && P.cruise && !P.rising) { int cx = (int)P.x - icx + P.cruise * 13, cy = (int)P.y - icy - 12; trif(cx, cy - 3, cx, cy + 3, cx + P.cruise * 4, cy, LGREEN); trif(cx - P.cruise * 4, cy - 3, cx - P.cruise * 4, cy + 3, cx, cy, LGREEN); }
  for (int i = 0; i < NPART; i++) if (PT[i].life > 0) { int sx = (int)PT[i].x - icx, sy = (int)PT[i].y - icy; pset(sx, sy, PT[i].c); }
  for (int i = 0; i < NFLOAT; i++) if (FL[i].t > 0) { int sx = (int)FL[i].x - icx, sy = (int)FL[i].y - icy; int w = tw(FL[i].s, 1); sx = clampf(sx, w / 2 + 2, BL_W - w / 2 - 2); if (sy < 22) sy = 22; textc(sx, sy, FL[i].s, FL[i].c, 1, 1); }
  draw_hud();
}

/* ================= drawing: menus and screens ================= */
static void panel(const char *title, const char *sub) {
  for (int y = 0; y < BL_H; y++) ditherh(0, BL_W - 1, y, NIGHT, INK, y < 40 ? 4 : 8);
  rectf(0, 0, BL_W, 28, SLATE); hline(0, BL_W - 1, 28, STEEL);
  texts(8, 3, title, PYELLOW, 2);
  char b[24] = ""; smoney(b, SV.cash); textr(312, 9, b, YELLOW, 1); (void)sub;
}
static void draw_rows(int y0) {
  for (int i = 0; i < nrow; i++) {
    int y = y0 + i * 16;
    if (i == sel) { rectf(4, y - 3, BL_W - 8, 15, SLATE); recto(4, y - 3, BL_W - 8, 15, PYELLOW); }
    text(10, y, rowL[i], rowOk[i] || i == sel ? rowC[i] : GREYB, 1); textr(310, y, rowR[i], rowC[i], 1);
  }
}
static void draw_footer(const char *hint) {
  rectf(0, 178, BL_W, 62, INK); hline(0, BL_W - 1, 178, SLATE);
  char b[140] = ""; scat(b, foot[0]); if (foot[1][0]) { int n = 0; while (b[n]) n++; while (n && b[n - 1] == ' ') b[--n] = 0; if (n && b[n - 1] != '.' && b[n - 1] != '!') scat(b, "."); if (n) scat(b, " "); scat(b, foot[1]); }
  char L[3][44]; int n = wrapt(b, 38, L, 3); for (int i = 0; i < n; i++) text(8, 183 + i * LH, L[i], i ? LGREY : WHITE, 1);
  text(8, 227, hint, GREYB, 1);
}
static void draw_bld(void) {
  char b[64];
  if (bld == B_MARKET) {
    panel("MARKET", 0);
    if (!saleTotal) { textc(160, 70, "NOTHING TO SELL", WHITE, 2, 1); textwc(160, 110, "Dig up ore and bring it here. The deeper the ore, the more it pays.", LGREY, 36, 0); }
    else { texts(12, 34, "SOLD", LGREEN, 2); for (int i = 0; i < saleN && i < 8; i++) text(16, 62 + i * 12, saleL[i], WHITE, 1);
      b[0] = 0; scat(b, "TOTAL "); smoney(b, saleTotal); texts(12, 160, b, YELLOW, 2);
      if (SV.event) { b[0] = 0; scat(b, "Tomorrow: "); scat(b, EV_NAME[SV.event]); if (SV.event == E_RICH) { scat(b, ", "); scat(b, ORES[SV.eventOre].name); scat(b, " x2"); } else { scat(b, ", "); scat(b, EV_DOES[SV.event]); } textw(12, 190, b, LILAC, 38); } }
    rectf(0, 226, BL_W, 14, INK); text(8, 228, "Play: done", GREYB, 1);
    return;
  }
  b[0] = 0; for (const char *s = BNAME[bld]; *s; s++) { char ch[2] = { *s, 0 }; scat(b, ch); }
  panel(b, 0);
  int y0 = 38;
  if (bld == B_WORKSHOP) { for (int i = 0; i < 4; i++) { int x = 4 + i * 79; if (i == tab) rectf(x, 31, 75, 13, SLATE); textc(x + 37, 33, WS_TABS[i], i == tab ? PYELLOW : GREYB, 1, 0); } y0 = 50; }
  if (bld == B_PIT) {
    text(10, 100, "CHARGE", PYELLOW, 1); bar(10, 114, 140, SV.fuel / max_fuel(), YELLOW, SLATE);
    text(170, 100, "HULL", LGREY, 1); bar(170, 114, 140, SV.hull / max_hull(), LGREEN, SLATE);
  }
  draw_rows(y0);
  draw_footer(bld == B_WORKSHOP ? "Play: buy  >>: tab  <<: leave" : "Spin: choose  Play: ok  <<: leave");
}
static void draw_items_bar(void) {
  rectf(6, 128, 308, 106, INK); recto(6, 128, 308, 106, PYELLOW);
  text(14, 133, "ITEMS", PYELLOW, 1); textr(306, 133, "Play: use  <<: close", GREYB, 1);
  for (int k = 0; k < NI; k++) {
    int x = 13 + k * 60, y = 148;
    rectf(x, y, 54, 44, k == sel ? SLATE : NIGHT); recto(x, y, 54, 44, k == sel ? PYELLOW : STEEL);
    int cx = x + 27, cy = y + 15;
    switch (k) {
      case I_CELL: rectf(cx - 4, cy - 8, 8, 15, YELLOW); rectf(cx - 2, cy - 10, 4, 2, LGREY); rectf(cx - 2, cy - 6, 4, 4, PYELLOW); break;
      case I_PATCH: rectf(cx - 9, cy - 5, 18, 11, WHITE); rectf(cx - 1, cy - 4, 3, 9, RED); rectf(cx - 4, cy - 1, 9, 3, RED); break;
      case I_BLAST: circf(cx, cy + 2, 7, RED); circf(cx - 2, cy, 2, PINK); line(cx + 4, cy - 4, cx + 8, cy - 9, LGREY); pset(cx + 8, cy - 10, YELLOW); pset(cx + 9, cy - 10, ORANGE); break;
      case I_BALLOON: ellf(cx, cy - 3, 7, 8, RED); ellf(cx - 2, cy - 6, 2, 3, PINK); line(cx, cy + 5, cx, cy + 10, WHITE); break;
      case I_POST: rectf(cx - 1, cy - 9, 3, 19, LGREY); trif(cx + 2, cy - 9, cx + 11, cy - 5, cx + 2, cy - 1, YELLOW); break;
    }
    char b[8] = "x"; sputi(b, SV.items[k], 0); textc(cx, y + 31, b, SV.items[k] ? WHITE : GREYB, 1, 0);
  }
  char b[80] = ""; scat(b, ITEMS[sel].name); scat(b, ": "); scat(b, ITEMS[sel].does); textwc(160, 198, b, WHITE, 36, 0);
}
static void draw_note(void) {
  rectf(10, 30, 300, 182, INK); recto(10, 30, 300, 182, noteKind == 0 ? PYELLOW : ORANGE); recto(12, 32, 296, 178, SLATE);
  int y = 40;
  for (int i = 0; i < noteN; i++) { int c = i == 0 ? (noteKind == 0 ? PYELLOW : ORANGE) : i == 1 && noteKind == 0 ? WHITE : LGREY; y = textwc(160, y, noteL[i], c, 35, 0) + 4; }
  textc(160, 196, "Play: continue", GREYB, 1, 0);
}
static void draw_map(void) {
  for (int y = 0; y < BL_H; y++) hline(0, BL_W - 1, y, INK);
  int prow = (int)floor_(P.y / TS); int top = prow - 33; if (top < -4) top = -4;
  int ox = 8;
  for (int r = top; r < top + 70; r++) {
    int y = 14 + (r - top) * 3; if (r < 0) { rectf(ox, y, WW * 3, 3, r == -1 ? LGREEN : SKY); continue; }
    const Layer *L = &LAYERS[layer_of(r)];
    map_row(r, ox, y);
    if (r >= 0 && (r < WH ? LAYERS[layer_of(r)].r0 == r : (r - WH_DEEP) % 100 == 0)) { text(ox + WW * 3 + 6, y, LAYERS[layer_of(r)].name, LAYERS[layer_of(r)].speck, 1); char b[12] = ""; sputi(b, METRES(r), 1); scat(b, " M"); text(ox + WW * 3 + 6, y + 12, b, GREYB, 1); }
  }
  if (SV.wayRow >= top && SV.wayRow < top + 70) rectf(ox + SV.wayX * 3, 14 + (SV.wayRow - top) * 3, 3, 3, YELLOW);
  if ((int)(T * 4) & 1) rectf(ox + (int)(P.x / TS) * 3 - 1, 14 + (int)(P.y / TS - top) * 3 - 1, 5, 5, WHITE);
  rectf(0, 0, BL_W, 13, SLATE); text(6, 2, "MAP  WHITE: YOU  YELLOW: WAY POST", PYELLOW, 1);
  rectf(0, 226, BL_W, 14, INK); text(6, 228, "Any button: back", GREYB, 1);
}
static const char *STORY[3][4] = {
  { "Thimblewick sits on a quiet green hill.", "Every dawn the Deep Bell rang far below,", "and the village springs flowed clear and cold.", "" },
  { "This winter the Bell fell silent.", "The springs slowed to a drip.", "Nobody knows what happened down there.", "" },
  { "Pell the hedgehog tinker built the Lantern,", "a little drill crawler with a fan on top.", "Dig down, sell what you find, improve the rig,", "and ring the Bell again, 1,000 M down." } };
static const char *HELP[2][7] = {
  { "In the mine", "Spin the wheel: drive left or right (4 clicks = 1 tile)", "Hold centre: drill down", "Drive into a wall: drill sideways", "Hold play: fan up to fly", ">>: items    <<: pause and map", "Centre at a door: go in" },
  { "Tips", "Charge runs down all the time. Refill at the Pit stop.", "Hard ground needs a better drill. Rock needs a blast.", "Full cargo? Better ore swaps out the cheapest.", "Way posts let the Lift take you back down.", "Fit modules at the Workshop. Pairs make combos.", "Your game saves by itself." } };
static void draw_title(void) {
  camX = 140; camY = -150; icx = 140; icy = -150;
  draw_sky();
  draw_soil();
  draw_building(B_HOME); draw_building(B_WORKSHOP);
  draw_rig(178, 142, 1, 1, 0, (int)(T * 2) & 1, T * 30, 0);
  textc(163, 23, "BURROWLIGHT", INK, 3, 0); textc(160, 20, "BURROWLIGHT", PYELLOW, 3, 0);
  textc(160, 58, "DIG DEEP, RING THE BELL", WHITE, 1, 1);
  const char *go = SV.started ? "PLAY: CONTINUE" : "PLAY: START";
  if (((int)(T * 2)) & 1 || SV.lowfx) textc(160, 170, go, PYELLOW, 2, 1);
  if (SV.started) { char b[64] = "Deepest "; sputi(b, METRES(SV.maxRow), 1); scat(b, " M - "); smoney(b, SV.cash); if (SV.season) { scat(b, "  -  season "); sputi(b, SV.season + 1, 0); } textwc(160, 200, b, WHITE, 38, 1); }
  else textc(160, 214, "An original click wheel game", LGREY, 1, 1);
}
static void draw_text_page(const char *title, const char *const *lines, int n, const char *hint) {
  for (int y = 0; y < BL_H; y++) ditherh(0, BL_W - 1, y, NIGHT, INK, 8);
  if (tw(title, 2) <= 310) textc(160, 12, title, PYELLOW, 2, 1); else textc(160, 18, title, PYELLOW, 1, 1);
  int y = 46;
  for (int i = 0; i < n; i++) if (lines[i][0]) y = textwc(160, y, lines[i], i & 1 ? LGREY : WHITE, 38, 0) + 5;
  textc(160, 226, hint, GREYB, 1, 0);
}
static void draw_ending(void) {
  for (int y = 0; y < BL_H; y++) ditherh(0, BL_W - 1, y, DBLUE, NIGHT, 6 + (y >> 5));
  int cx = 160, top = 18; line(cx, 4, cx, top, RDARK);
  int sw = (int)(sin_(T * 3) * 4);
  for (int y = 0; y < 40; y++) { int w = 8 + y * y / 80 + y / 2; hline(cx - w + sw, cx + w + sw, top + y, y > 36 ? ORANGE : (y & 7) == 3 ? PYELLOW : YELLOW); }
  for (int i = 0; i < 3; i++) { int r = 50 + i * 16 + (int)(T * 30) % 16; ello(cx, top + 24, r, r / 2, i == 0 ? PYELLOW : i == 1 ? YELLOW : ORANGE); }
  textc(160, 76, "THE BELL RINGS!", PYELLOW, 2, 1);
  int y = textwc(160, 104, "Up in Thimblewick the springs gush again. The ring cracked the floor: an endless deep waits below.", WHITE, 38, 0);
  char b[64] = "Time "; sputi(b, SV.playT / 60, 1); scat(b, " min, relics "); sputi(b, __builtin_popcount(SV.relics), 0); scat(b, "/8, earned "); smoney(b, SV.earned);
  y = textwc(160, y + 4, b, LGREY, 38, 0);
  const char *opt[2] = { "Dig on into the endless deep", "New season: new hill, ore +25%" };
  for (int i = 0; i < 2; i++) { int yy = 178 + i * 18; if (i == sel) rectf(14, yy - 4, 292, 16, SLATE); textc(160, yy, opt[i], i == sel ? PYELLOW : WHITE, 1, 0); }
  textc(160, 226, "Spin: choose  Play: ok", GREYB, 1, 0);
}

/* ================= scenes ================= */
static void place_rig_from_save(void) {
  memset(&P, 0, sizeof P); P.x = SV.px; P.y = SV.py; P.face = 1; P.aim = 3;
  if (box_hits(P.x, P.y)) { P.x = START_TX * TS + 8; P.y = -8; }
  P.onSurface = P.y < 0; camX = clampf(P.x - 160, 0, WW * TS - BL_W); camY = clampf(P.y - 120, -112, 1.0e7f);
}
static void update_camera(float dt, int snap) {
  float sx = P.x - camX, sy = P.y - camY, tx = camX, ty = camY;
  if (sx < 120) tx = P.x - 120; if (sx > 200) tx = P.x - 200;
  if (sy < 84) ty = P.y - 84; if (sy > 150) ty = P.y - 150;
  if (P.y < 40) ty = minf(ty, -112 + maxf(0, P.y + 8)); /* show the village when you are near the top */
  tx = clampf(tx, 0, WW * TS - BL_W); ty = clampf(ty, -112, 1.0e7f);
  if (snap) { camX = tx; camY = ty; return; }
  float k = minf(1, dt * 9); camX += (tx - camX) * k; camY += (ty - camY) * k;
  if (fabs_(tx - camX) < 0.6f) camX = tx; if (fabs_(ty - camY) < 0.6f) camY = ty;
}
static void tick_fx(float dt) {
  if (toastT > 0) toastT -= dt; if (P.hurtT > 0) P.hurtT -= dt;
  for (int i = 0; i < NPART; i++) if (PT[i].life > 0) { Part *p = &PT[i]; p->life -= dt; p->vy += 400 * dt; p->x += p->vx * dt; p->y += p->vy * dt; }
  for (int i = 0; i < NFLOAT; i++) if (FL[i].t > 0) { FL[i].t -= dt; FL[i].y -= 18 * dt; }
}
static void scene_title(u32 pr) {
  draw_title();
  if (pr & (BL_PLAY | BL_CENTER)) { snd(BSND_MENU); if (!SV.started) { SV.started = 1; dirty = 1; scene = SC_STORY; storyPage = 0; } else { place_rig_from_save(); scene = SC_MINE; } }
}
static void scene_story(u32 pr) {
  { char para[200] = ""; for (int i = 0; i < 4; i++) if (STORY[storyPage][i][0]) { if (para[0]) scat(para, " "); scat(para, STORY[storyPage][i]); } const char *one[1] = { para };
    draw_text_page(storyPage == 0 ? "THIMBLEWICK" : storyPage == 1 ? "A SILENT BELL" : "THE LANTERN", one, 1, storyPage < 2 ? "Play: next   <<: skip" : "Play: start digging"); }
  if (pr & BL_LEFT) storyPage = 3; else if (pr & (BL_PLAY | BL_CENTER)) { storyPage++; snd(BSND_MENU); }
  if (storyPage > 2) { place_rig_from_save(); scene = SC_MINE; }
}
static void scene_help(u32 pr) {
  if (storyPage == 0) { const Ctrl *c = &CTRLS[SV.ctrl]; const char *lines[6] = { c->drive, c->drill, "Drive into a wall: drill sideways", c->fly, c->misc, "Centre at a door: go in" };
    char t[40] = "CONTROLS: "; scat(t, c->name); draw_text_page(t, lines, 6, "Play: more tips   <<: back"); }
  else draw_text_page(HELP[storyPage][0], HELP[storyPage] + 1, 6, "Play or <<: back");
  if (pr & (BL_PLAY | BL_CENTER)) { if (storyPage == 0) storyPage = 1; else scene = SC_BLD; snd(BSND_MENU); }
  if (pr & BL_LEFT) { scene = SC_BLD; snd(BSND_MENU); }
}
static int pauseFrom = SC_MINE;
static void next_ctrl(void) { SV.ctrl = (i16)((SV.ctrl + 1) % NCTRL); P.cruise = 0; P.autoDig = 0; P.fanOn = 0; P.drive = 0; P.aim = 3; SV.tips &= (u8)~(TIP_DRIVE | TIP_DRILL | TIP_FLY | TIP_ITEMS); dirty = 1; }
static void scene_pause(u32 pr) {
  draw_world();
  rectf(14, 22, 292, 196, INK); recto(14, 22, 292, 196, PYELLOW);
  textc(160, 28, "PAUSED", PYELLOW, 2, 0);
  char cn[40] = "Controls: "; scat(cn, CTRLS[SV.ctrl].name); scat(cn, " ("); sputi(cn, SV.ctrl + 1, 0); scat(cn, "/5)");
  const char *opt[6] = { "Resume", cn, "Map", "How to play", SV.mute ? "Sound: off" : "Sound: on", "Title screen" };
  for (int i = 0; i < 6; i++) { int y = 58 + i * 17; if (i == sel) rectf(22, y - 4, 276, 16, SLATE); textc(160, y, opt[i], i == sel ? PYELLOW : i == 1 ? LGREEN : WHITE, 1, 0); }
  if (sel == 1) { int y = textwc(160, 164, CTRLS[SV.ctrl].what, LGREY, 34, 0); textc(160, y + 2, "Play: next style", GREYB, 1, 0); }
  else { char b[48] = ""; int rr = maxi(0, (int)(P.y / TS)); const Layer *L = &LAYERS[layer_of(rr)]; scat(b, P.y < 0 ? "Thimblewick" : L->name); if (rr >= WH_DEEP) { scat(b, ", deep "); sputi(b, deep_level(rr), 0); } textc(160, 176, b, LGREY, 1, 0); }
  if (nav) { sel = clampf(sel + nav, 0, 5); snd(BSND_MENU); }
  if (pr & BL_LEFT) { scene = SC_MINE; snd(BSND_MENU); return; }
  if (pr & (BL_PLAY | BL_CENTER)) {
    snd(BSND_MENU);
    if (sel == 0) scene = SC_MINE; else if (sel == 1) next_ctrl(); else if (sel == 2) scene = SC_MAP; else if (sel == 3) { scene = SC_HELP; storyPage = 0; pauseFrom = SC_PAUSE; }
    else if (sel == 4) { SV.mute = !SV.mute; dirty = 1; } else { SV.px = P.x; SV.py = P.y; dirty = 1; scene = SC_TITLE; }
  }
}
static void scene_items(u32 pr) {
  draw_world(); draw_items_bar();
  if (nav) { sel = (sel + nav + NI * 8) % NI; snd(BSND_MENU); }
  if (pr & (BL_PLAY | BL_CENTER)) { scene = SC_MINE; use_item(sel); }
  else if (pr & (BL_LEFT | BL_RIGHT)) { scene = SC_MINE; snd(BSND_MENU); }
}
static void scene_ending(u32 pr) {
  draw_ending();
  if (nav) { sel = clampf(sel + nav, 0, 1); snd(BSND_MENU); }
  if (pr & (BL_PLAY | BL_CENTER)) { if (sel == 0) { scene = SC_MINE; gen_world(); toast("The floor under the Bell is open. Dig on!", PYELLOW); } else new_season(); snd(BSND_MENU); }
}
static void scene_mine(u32 btn, u32 pr, float dt) {
  mine_update(btn, pr, dt);
  if (scene == SC_MINE || scene == SC_NOTE || scene == SC_ENDING) { tick_fx(dt); update_camera(dt, 0); }
  if (scene == SC_MINE) draw_world();
  else if (scene == SC_NOTE) { draw_world(); draw_note(); }
  else if (scene == SC_BLD) { build_rows(); draw_bld(); }
  else if (scene == SC_ENDING) draw_ending();
}

/* ================= public API ================= */
void bl_init(uint32_t seed) {
  build_med(); camY = -96;
  rs = seed | 1u; wheelAcc = 0; memset(&SV, 0, sizeof SV); fresh_save(seed * 2654435761u + 7u); gen_world();
  for (int i = 0; i < 32; i++) { u32 c = PAL[i]; PAL565[i] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
  place_rig_from_save(); scene = SC_TITLE;
}
void bl_wheel(int ticks) { wheelAcc += ticks; }
void bl_tick(uint32_t btn, float dt) {
  if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; T += dt; sessionT += dt;
  u32 pr = btn & ~prevBtn; prevBtn = btn;
  int wh = wheelAcc; wheelAcc = 0;
  if (scene == SC_MINE) { mineWheel = wh; menuAcc = 0; nav = 0; }
  else { mineWheel = 0; menuAcc += wh; nav = menuAcc / 3; menuAcc -= nav * 3; }
  switch (scene) {
    case SC_TITLE: scene_title(pr); break;
    case SC_STORY: scene_story(pr); break;
    case SC_MINE: scene_mine(btn, pr, dt); break;
    case SC_BLD: scene_bld(pr); if (scene == SC_BLD) draw_bld(); else if (scene == SC_MINE) { update_camera(dt, 0); draw_world(); } else if (scene == SC_HELP) scene_help(0); break;
    case SC_PAUSE: scene_pause(pr); if (scene == SC_MAP) draw_map(); else if (scene == SC_HELP) scene_help(0); break;
    case SC_ITEMS: scene_items(pr); break;
    case SC_MAP: draw_map(); if (pr) { scene = SC_PAUSE; snd(BSND_MENU); } break;
    case SC_NOTE: draw_world(); draw_note(); if (pr & (BL_PLAY | BL_CENTER | BL_LEFT)) { scene = SC_MINE; snd(BSND_MENU); } break;
    case SC_ENDING: scene_ending(pr); break;
    case SC_HELP: { int back = pauseFrom; scene_help(pr); if (scene == SC_BLD && back == SC_PAUSE) { scene = SC_PAUSE; pauseFrom = SC_MINE; } break; }
  }
}
void bl_set_lowfx(int on) { SV.lowfx = (u8)on; }
const uint32_t *bl_palette(void) { return PAL; }
const uint16_t *bl_palette565(void) { return PAL565; }
uint8_t *bl_save_data(void) { SV.px = P.x; SV.py = P.y; return (uint8_t *)&SV; }
int bl_save_dirty(void) { int d = dirty; dirty = 0; return d; }
int bl_save_urgent(void) { int u = urgent; urgent = 0; return u; }
int bl_load(const uint8_t *data, uint32_t size) {
  if (size != sizeof SV) return 0; const Save *s = (const Save *)data; if (s->magic != MAGIC || s->ver != VER) return 0;
  memcpy(&SV, data, sizeof SV);
  for (int i = 0; i < NU; i++) if (SV.lv[i] >= UPS[i].n) SV.lv[i] = (u8)(UPS[i].n - 1);
  for (int k = 0; k < NORE; k++) if (SV.cargo[k] > 60) SV.cargo[k] = 0;
  if (!(SV.fuel >= 0 && SV.fuel <= 1000)) SV.fuel = max_fuel(); if (!(SV.hull > 0 && SV.hull <= 1000)) SV.hull = max_hull();
  if (!(SV.px > -100 && SV.px < WW * TS + 100 && SV.py > -200 && SV.py < 16000000.f)) { SV.px = START_TX * TS + 8; SV.py = -8; }
  if (SV.wayX < 0 || SV.wayX >= WW) SV.wayRow = -1; if (SV.deepTop < WH_DEEP) SV.deepTop = WH_DEEP; if (SV.campMax < -1) SV.campMax = -1;
  for (int k = 0; k < NORE; k++) if (!SV.cargo[k]) SV.cargoV[k] = 0;
  for (int i = 0; i < 3; i++) if (SV.jobs[i].kind >= NJK || !SV.jobs[i].need) new_job(i);
  fix_equip(); gen_world(); place_rig_from_save(); scene = SC_TITLE; return 1;
}

#endif

#if BL_HOT
/* ================= public API: screen ================= */
uint32_t bl_save_size(void) { return sizeof(Save); }
const uint8_t *bl_framebuffer(void) { return fb; }
#define DTILE 16
#define TCX (BL_W / DTILE)
#define TCY (BL_H / DTILE)
void bl_force_full(void) { tilesValid = 0; }
int bl_dirty_rects(BlRect *out, int max) {
  int n = 0, full = !tilesValid, many = 0;
  for (int ty = 0; ty < TCY; ty++) {
    u8 d[TCX];
    for (int tx = 0; tx < TCX; tx++) {
      u32 hsh = 2166136261u; const u8 *p = fb + ty * DTILE * BL_W + tx * DTILE;
      for (int r = 0; r < DTILE; r++, p += BL_W) for (int q = 0; q < 16; q += 4) { u32 w; __builtin_memcpy(&w, p + q, 4); hsh = (hsh ^ w) * 0x9E3779B1u; hsh ^= hsh >> 15; }
      u32 *slot = &tileHash[ty * TCX + tx]; d[tx] = (u8)(full || *slot != hsh); *slot = hsh; many += d[tx];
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
  if (many > TCX * TCY / 2) full = 2; /* scrolling: one big area is quicker than many scraps */
  if (full == 2 || (full && max > 0)) { if (max < 1) return 0; out[0].x = 0; out[0].y = 0; out[0].w = BL_W; out[0].h = BL_H; return 1; }
  return n;
}
#endif

/* ================= desktop test hooks ================= */
#ifdef BL_TEST
int blt_scene(void) { return scene; }
void blt_carve(int tx, int ty) { set_air(tx, ty); }
void blt_dbg(void) { printf("dbg x%.1f y%.1f vx%.1f vy%.1f g%d drill%d drive%.1f tile_here%d below%d right%d fuel%.1f scene%d\n", P.x, P.y, P.vx, P.vy, P.ground, P.drilling, P.drive, tile_at((int)(P.x/TS),(int)(P.y/TS)), tile_at((int)(P.x/TS),(int)(P.y/TS)+1), tile_at((int)(P.x/TS)+1,(int)(P.y/TS)), SV.fuel, scene); }
void blt_ctrl(int c) { SV.ctrl = (i16)c; P.aim = 3; P.cruise = P.autoDig = P.fanOn = 0; }
float blt_x(void) { return P.x; } float blt_y(void) { return P.y; }
void blt_cash(u32 c) { SV.cash = c; } u32 blt_getcash(void) { return SV.cash; }
void blt_lv(int k, int l) { SV.lv[k] = (u8)l; if (k == U_HULL) SV.hull = max_hull(); if (k == U_BATT) SV.fuel = max_fuel(); }
void blt_equip(int mask) { SV.equip = (u8)mask; fix_equip(); }
void blt_teleport(float x, float y) { int r = (int)(y / TS); if (r > SV.maxRow) { SV.maxRow = r; deep_sync(); } P.x = x; P.y = y; P.vx = P.vy = 0; P.drilling = 0; P.onSurface = y < 0; update_camera(0, 1); }
void blt_items(int k, int n) { SV.items[k] = (u8)n; }
void blt_set_scene(int s) { scene = s; }
void blt_set_bld(int b) { enter_building(b); }
u32 blt_playT(void) { return SV.playT; } int blt_maxrow(void) { return SV.maxRow; } int blt_bell(void) { return SV.bellRung; } u32 blt_day(void) { return SV.day; }
u32 blt_earned(void) { return SV.earned; } u32 blt_rescues(void) { return SV.rescues; }
static int botMode;
void blt_status(void) { printf("m%d ", botMode); printf("t%5us row%3d max%3d cash%7u fuel%5.1f/%3.0f hull%5.1f/%3.0f cargo%2d/%2d lv", SV.playT, (int)(P.y / TS), SV.maxRow, SV.cash, SV.fuel, max_fuel(), SV.hull, max_hull(), cargo_n(), cargo_cap());
  for (int k = 0; k < NU; k++) printf(" %d", SV.lv[k]); printf(" eq%02x relics%d rescues%u day%u\n", SV.equip, __builtin_popcount(SV.relics), SV.rescues, SV.day); }
/* autopilot */
static i16 shaft[16384]; static int botHome = -1, col0 = 19; static float botLastX, botLastY, botStill = 0; u32 botStucks = 0, botTrips = 0; static int botDetour = -999;
static void bot_buy(void) {
  for (int n = 0; n < 40; n++) {
    int best = -1; float bv = 1e30f;
    for (int k = 0; k < NU; k++) {
      u32 c = up_cost(k); if (!c) continue; float w = 1;
      if (k == U_DRILL) { int lim = (int)((2 * drill_power() - 1) * 55); w = SV.maxRow > lim - 25 ? 0.25f : 1.2f; }
      else if (k == U_LAMP && SV.lv[k] >= 5) continue;
      else if (k == U_BATT || k == U_CARGO) w = 0.9f; else if (k == U_FAN) w = 1.1f; else if (k == U_HULL) w = 1.3f; else if (k == U_LAMP) w = 1.6f;
      else if (k == U_CHASSIS) w = 1.4f; else if (k == U_PRESS) w = 1.0f; else if (k == U_SENSE) w = 1.8f;
      else if (k == U_COOL) w = SV.maxRow > 300 ? 0.7f : 50; else if (k == U_SPRING) w = 2.5f; else if (k == U_SEAL) w = SV.maxRow > 140 ? 2 : 50; else w = 2.2f;
      float v = c * w; if (v < bv) { bv = v; best = k; }
    }
    if (best < 0) break; u32 c = up_cost(best); if (SV.cash < c + 150) break;
    SV.cash -= c; SV.lv[best]++; if (best >= M0 && SV.lv[best] == 1) { if (slots_used() < slots()) SV.equip |= (u8)(1 << (best - M0)); }
  }
  /* fit the most useful modules */
  static const int pri[NMOD] = { U_PRESS, U_COOL, U_SENSE, U_RECYC, U_SEAL, U_SPRING };
  SV.equip = 0; for (int i = 0; i < NMOD && slots_used() < slots(); i++) if (SV.lv[pri[i]]) { if (pri[i] == U_COOL && SV.maxRow < 330) continue; SV.equip |= (u8)(1 << (pri[i] - M0)); }
  for (int i = 0; i < NMOD && slots_used() < slots(); i++) if (SV.lv[pri[i]]) SV.equip |= (u8)(1 << (pri[i] - M0));
  if (SV.items[I_BLAST] < 2 && SV.cash > 600) { SV.items[I_BLAST]++; SV.cash -= ITEMS[I_BLAST].price; }
  if (SV.items[I_CELL] < 1 && SV.cash > 800) { SV.items[I_CELL]++; SV.cash -= ITEMS[I_CELL].price; }
  SV.hull = minf(SV.hull, max_hull()); SV.fuel = minf(SV.fuel, max_fuel()); dirty = 1;
}
static void bot_drive_to(float x) { float d = x - P.x; if (fabs_(d) > 2 && fabs_(P.drive) < 6) bl_wheel(d > 0 ? 1 : -1); }
static void bot_menu_visit(int b) { enter_building(b);
  if (b == B_PIT) { sel = 0; bld_act(); } if (b == B_WORKSHOP) bot_buy(); if (b == B_BOARD) for (int i = 0; i < 3; i++) if (SV.jobs[i].done) claim_job(i);
  scene = SC_MINE; SV.playT += 4; }
uint32_t blt_bot(void) {
  if (scene == SC_NOTE || scene == SC_ENDING) { scene = SC_MINE; return 0; }
  if (scene != SC_MINE) return 0;
  int row = (int)floor_(P.y / TS), col = (int)floor_(P.x / TS); u32 b = 0;
  int inCamp = row >= 0 && camp_of_row(row) >= 0 && row < camp_floor(camp_of_row(row));
  if (fabs_(P.x - botLastX) + fabs_(P.y - botLastY) > 1) { botStill = 0; botLastX = P.x; botLastY = P.y; } else botStill += 1.f / 60;
  if (botStill > 8 && !P.drilling) { botStill = 0; botStucks++; if (SV.items[I_BLAST] && row > 0) { SV.items[I_BLAST]--; blast(); } else if (row > 0) { P.rising = 1; } }
  float depthPx = maxf(0, P.y); if (SV.campMax >= 0) for (int k = SV.campMax; k >= 0; k--) if (camp_floor(k) <= row) { depthPx = P.y - camp_floor(k) * TS; break; }
  float needUp = depthPx / fan_top() * 0.42f * 1.5f + 1.5f;
  int full = cargo_n() >= cargo_cap();
  if (botMode == 0) { /* on surface: sell, refill, shop, then go to the shaft */
    static int step = 0; static u32 lastRes = 0; if (SV.rescues != lastRes) { lastRes = SV.rescues; step = 0; }
    if (P.y > 0 && !inCamp) { botMode = 1; step = 0; }
    else {
      int targets[4] = { B_MARKET, B_PIT, B_WORKSHOP, B_BOARD };
      if (inCamp && step == 3) step = 4;
      if (step < 4) { float dx = (BX[targets[step]] + 1.5f) * TS; if (inCamp) for (int q = 0; q < 4; q++) if (CBT[q] == targets[step]) dx = (CBX[q] + 1.5f) * TS; bot_drive_to(dx); if (fabs_(P.x - dx) < 10 && P.ground) { bot_menu_visit(targets[step]); step++; } }
      else { int sr = row < 0 ? 0 : row; float dx = START_TX * TS + 8; if (shaft[sr] >= 0) dx = shaft[sr] * TS + 8; else if (inCamp) dx = 20 * TS + 8;
        bot_drive_to(dx); if (fabs_(P.x - dx) < 3 && P.ground) { b |= BL_CENTER; if (inCamp) { shaft[sr] = (i16)(dx / TS); botMode = 1; step = 0; } botTrips++; } }
      if (step >= 4 && P.y > 0 && !inCamp) step = 0;
    }
    return b;
  }
  if (botMode != 0 && (P.y < 0 || (inCamp && botMode == 2)) && P.ground && !P.rising) botMode = 0;
  if (row >= 0 && !P.drilling && P.ground && row != botDetour && botMode == 1 && !(row < SV.maxRow && shaft[row] >= 0)) col0 = col;
  if (botMode == 1) { /* go down and dig */
    if (P.vy > 250 && !P.ground) b |= BL_PLAY;
    if (full || SV.fuel < needUp || SV.hull < max_hull() * 0.3f) { botMode = 2; return 0; }
    if (row >= 0 && shaft[row] >= 0 && row < SV.maxRow && SV.fuel > (SV.maxRow - (SV.campMax >= 0 ? camp_floor(SV.campMax) : 0)) * TS / fan_top() * 0.63f + 6 + SV.maxRow * 0.05f) { /* follow the known shaft down */
      float tx = shaft[row] * TS + 8; if (fabs_(P.x - tx) > 1.5f) { bot_drive_to(tx); if (!P.ground && P.vy > 0) b |= BL_PLAY; } return b; }
    if (!P.ground || P.drilling) return b;
    if (row < 0) return b;
    /* detour for ore in this row, once per row */
    if (botDetour != row) { int bestc = -1, bd = 99; for (int dx = -3; dx <= 3; dx++) { int t = tile_at(col + dx, row); int adx = dx < 0 ? -dx : dx; if ((t >= T_ORE || t == T_CHEST) && adx < bd && cargo_n() < cargo_cap()) { int ok = 1; for (int s = 1; s < adx; s++) { int tt = tile_at(col + (dx > 0 ? s : -s), row); if (tt != T_AIR && drill_check(tt, row)) ok = 0; } if (ok && drill_check(t, row) == 0) { bd = adx; bestc = col + dx; } } }
      if (bestc >= 0) { bot_drive_to(bestc * TS + 8); return 0; } botDetour = row; botHome = col0; }
    if (botHome >= 0 && col != botHome) { int t = tile_at(col + (botHome > col ? 1 : -1), row); if (t == T_AIR || drill_check(t, row) == 0) { bot_drive_to(botHome * TS + 8); return 0; } botHome = -1; }
    int below = row + 1, t = tile_at(col, below), c = drill_check(t, below);
    if (t == T_ROCK && SV.items[I_BLAST]) { use_item(I_BLAST); return 0; }
    if (c == 1 && t != T_ROCK) { botMode = 2; return 0; } /* need a better drill */
    if (c) { int dir = (col < 20) ? 1 : -1; int t2 = tile_at(col + dir, row); if (t2 != T_AIR && drill_check(t2, row)) dir = -dir; bot_drive_to((col + dir) * TS + 8); botHome = col + dir; return 0; }
    if (fabs_(P.x - (col * TS + 8)) < 3) { shaft[row] = (i16)col; col0 = col; }
    return BL_CENTER;
  }
  /* botMode 2: fly up the shaft */
  if (P.y < 0 || (inCamp && P.ground)) { botMode = 0; return 0; }
  if (row >= WH && row - 1 < SV.deepTop + 2 && !inCamp) { if (SV.items[I_BALLOON] == 0) SV.items[I_BALLOON] = 1; }
  if (SV.fuel < 0.5f && SV.items[I_CELL]) use_item(I_CELL);
  int tc = row >= 1 && shaft[row - 1] >= 0 ? shaft[row - 1] : col; float tx = tc * TS + 8;
  if (getenv_dbg() && SV.playT > 1450 && SV.playT < 1520 && ((int)(T * 60) % 30 == 0)) printf("UP x%.1f y%.1f row%d col%d tc%d vy%.0f ground%d fuel%.1f above%d tile_tc_above%d\n", P.x, P.y, row, col, tc, P.vy, P.ground, SV.fuel, tile_at(col, row - 1), tile_at(tc, row - 1));
  if (fabs_(P.x - tx) > 6.f || (fabs_(P.x - tx) > 1.f && solid(col, row - 1))) { bot_drive_to(tx); if (!P.ground && P.vy > 0) b |= BL_PLAY; return b; }
  return BL_PLAY;
}
void blt_bot_reset(void) { for (int i = 0; i < 16384; i++) shaft[i] = -1; botMode = 0; }
u32 blt_stucks(void) { return botStucks; } u32 blt_trips(void) { return botTrips; }
#endif

/* B6: everything large lives in the app's work memory. */
#if BL_HOT
unsigned b6_bind(unsigned char *memory)
{
  st = (St *)memory;
#ifdef VM_SPACE
  vm_base = memory + ((sizeof(St) + 15) & ~15u);
  return ((sizeof(St) + 15) & ~15u) + VM_SPACE;
#else
  return sizeof(St);
#endif
}
#else
void bl_vm_state(St *s) { st = s; }
#endif
