/* Linesong tables: the layouts. The values are in ls_tables.h.
 * Everything a designer would want to change (fish, waters, tackle, sets, looks) is a row in a table.
 * No pointers inside, so the same bytes can sit in an app's data file (B6) or in flash. */
#ifndef LS_DATA_H
#define LS_DATA_H
#include <stdint.h>
typedef uint8_t u8; typedef int8_t i8; typedef uint16_t u16; typedef int16_t i16; typedef uint32_t u32; typedef int32_t i32;

/* fishing styles */
enum { ST_FLOAT, ST_FLY, ST_BOTTOM, ST_LURE, ST_ICE, ST_TROLL, NSTYLE };
/* tackle classes: which rod you hold */
enum { CL_LIGHT, CL_FLY, CL_ICE, CL_SEA, NCLASS };
/* what a hooked fish does. REST comes between moves. */
enum { MV_REST, MV_RUN, MV_JUMP, MV_DIVE, MV_SHAKE, MV_CHARGE, MV_SULK, MV_CIRCLE, MV_ROLL, NMOVE };
/* fish body plans */
enum { B_TROUT, B_BASS, B_BREAM, B_PIKE, B_EEL, B_CAT, B_FLAT, B_RAY, B_TUNA, B_BILL, B_GULP, B_SQUID, B_STURG, B_DORADO, NBODY };
/* patterns */
enum { P_NONE, P_BARS, P_SPOTS, P_LINE, P_GLOW, P_NET, P_SPECK, P_SADDLE };
/* time of day bits and weather bits */
enum { T_DAWN = 1, T_DAY = 2, T_DUSK = 4, T_NIGHT = 8, T_ANY = 15 };
enum { WX_CLEAR, WX_CLOUD, WX_RAIN, WX_STORM, WX_FOG, WX_WIND, NWX };
enum { X_CLEAR = 1, X_CLOUD = 2, X_RAIN = 4, X_STORM = 8, X_FOG = 16, X_WIND = 32, X_ANY = 63 };
/* line materials, rod actions, reel strong points: used by the sets */
enum { LT_MONO, LT_FLUORO, LT_BRAID };
enum { RA_SOFT, RA_MID, RA_STIFF, RA_KEEN };
enum { RT_PLAIN, RT_FAST, RT_POWER, RT_SPOOL, RT_SMOOTH };

typedef struct {
  char name[17];
  u8 rar;            /* 0 common, 1 uncommon, 2 rare, 3 epic, 4 legend */
  u8 body, pat;
  u8 c[3], s[3];     /* back, side, belly; the same for the shiny */
  u8 seq[5];         /* its signature: the moves it tends to make, in order */
  u8 beat;           /* tail beats a second x10: small fish flutter, big fish thump */
  u8 amp;            /* how far it knocks the rod tip, pixels */
  u8 way;            /* how the line wanders between moves: 0 still, 1 slow, 2 zigzag, 3 one way */
  u8 tell;           /* warning before a move, x10 ms */
  u8 lip;            /* how hard you can pull before the hook tears out, % of its own pull */
  u8 en;             /* seconds at full pressure until it is beaten */
  u8 bt;             /* how it bites, see the styles */
  u8 cad;            /* favourite retrieve (lures), speed (trolling) */
  u8 temp, tw;       /* water it likes, degrees F, and how far off is still fine */
  u8 dlo, dhi;       /* depth, % of the water (trolling: which signs, as bits) */
  u8 time, wx, lure; /* bits */
  u16 pull;          /* strength, ounces */
  u16 w0, w1;        /* weight range, tenths of a pound */
  u16 val;
  char note[58];
} Fish;

typedef struct {
  char name[16]; u8 style, cls, boat, kinds; /* what it takes to fish here */
  u8 temp, amp, grad;   /* average surface temperature, swing over the year, degrees colder at the bottom */
  u8 depth;             /* fathoms x? shown in feet x10 */
  u8 land[8];           /* two skylines: base, height, step, spike */
  u8 fg;                /* what you stand on: 0 dock, 1 bank, 2 boat, 3 ice, 4 sand, 5 ship */
  u8 sway; u8 ret; u8 far; /* sea movement; line distance scale; how far off a fight starts */
  u32 pal[15];
  char note[60];
} Water;

typedef struct { char name[16]; u8 cls, act, feel, k; u16 power; u32 cost; char note[48]; } Rod;
typedef struct { char name[16]; u8 trait, speed, torque, drag; u16 cap; u32 cost; char note[48]; } Reel;
typedef struct { char name[16]; u8 type; u16 lb; u32 cost; } Line;
typedef struct { char name[16]; u8 cad, dep, hook; u32 cost; char note[48]; } Lure;
typedef struct { char name[16]; u32 cost; char note[76]; } Gadget;
typedef struct { char name[16]; u8 act, line, reel; char note[36]; } Set;
typedef struct { u8 top[12], bot[12]; u8 tail; i8 fin[4][4]; u8 eye; } Body;
typedef struct { char name[12]; char todo[40]; char what[80]; } Move;

#define NFISH 72
#define NWATER 12
#define NROD 16
#define NREEL 8
#define NLINE 12
#define NLURE 24
#define NGAD 12
#define NBOAT 6
#define NSET 8
#define NHELP 7
typedef struct {
  u32 pal[48];
  Fish fish[NFISH]; Water water[NWATER]; Rod rod[NROD]; Reel reel[NREEL]; Line line[NLINE]; Lure lure[NLURE];
  Gadget gad[NGAD]; Gadget boat[NBOAT]; Set set[NSET]; Body body[NBODY]; Move move[NMOVE];
  u16 font[65]; i8 sinq[65]; char wx[NWX][8]; char cad[4][12]; char rar[5][10]; char style[NSTYLE][16];
  char help[NHELP][210];
} Data;
#endif
