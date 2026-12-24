// glowmoth for B6. The engine in gm.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define GM_FREESTANDING
#include "../common/b6soft.h"
#endif
// The engines put several statements on one line on purpose and keep a few
// unused helpers and debug values. Those warnings are not errors here.
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-const-variable"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#include "gm.c"
#define B6G(x) gm_##x
#define G_RECT GmRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 620, 25, 930, 30 }, /* FLAP */ \
    { 1319, 35, 1760, 55 }, /* POINT */ \
    { 880, 25 }, /* MOTE */ \
    { 620, 25, 930, 30 }, /* HIT */ \
    { 330, 30 }, /* SPLASH */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* BEST */ \
    { 880, 25 }, /* STAGE */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* UNLOCK */ \
    { 220, 50, 160, 70 }, /* DENY */ \
}
// sfx end
#define G_RECTS 64   /* late stages change up to 56 areas a frame */
#include "../common/b6game.h"
