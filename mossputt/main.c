// mossputt for B6. The engine in mp.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define MP_FREESTANDING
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
#include "mp.c"
#define B6G(x) mp_##x
#define G_RECT MpRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 1400, 12 }, /* TICK */ \
    { 620, 25, 930, 30 }, /* PUTT */ \
    { 880, 25 }, /* WALL */ \
    { 220, 50, 160, 70 }, /* BUMP */ \
    { 1319, 35, 1760, 55 }, /* CUP */ \
    { 330, 30 }, /* SPLASH */ \
    { 880, 25 }, /* SAND */ \
    { 880, 25 }, /* WARP */ \
    { 880, 25 }, /* ACE */ \
    { 1319, 35, 1760, 55 }, /* GOOD */ \
    { 220, 50, 160, 70 }, /* BAD */ \
    { 880, 25 }, /* ROUND */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* STAR */ \
    { 220, 50, 160, 70 }, /* DENY */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* UNLOCK */ \
}
// sfx end
#include "../common/b6game.h"
