// batterflip for B6. The engine in bf.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define BF_FREESTANDING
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
#include "bf.c"
#define B6G(x) bf_##x
#define G_RECT BfRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 620, 25, 930, 30 }, /* TOSS */ \
    { 1319, 35, 1760, 55 }, /* CATCH */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* PERFECT */ \
    { 1319, 35, 1760, 55 }, /* GOOD */ \
    { 220, 50, 160, 70 }, /* WRONG */ \
    { 440, 70, 300, 90, 180, 160 }, /* SPLAT */ \
    { 330, 30 }, /* SERVE */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* WIN */ \
    { 440, 70, 300, 90, 180, 160 }, /* LOSE */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* STAR */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* UNLOCK */ \
    { 330, 30 }, /* POUR */ \
    { 220, 50, 160, 70 }, /* DENY */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* CLEAR */ \
}
// sfx end
#include "../common/b6game.h"
