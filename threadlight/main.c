// threadlight for B6. The engine in tl.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define TL_FREESTANDING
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
#include "tl.c"
#define B6G(x) tl_##x
#define G_RECT TLRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 1319, 35, 1760, 55 }, /* POINT */ \
    { 1319, 35, 1760, 55 }, /* BONUS */ \
    { 620, 25, 930, 30 }, /* HIT */ \
    { 440, 70, 300, 90, 180, 160 }, /* OVER */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* BEST */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* START */ \
    { 990, 40 }, /* WARN */ \
    { 880, 25 }, /* GROW */ \
}
// sfx end
#include "../common/b6game.h"
