// lanternloop for B6. The engine in ll.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define LL_FREESTANDING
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
#include "ll.c"
#define B6G(x) ll_##x
#define G_RECT LlRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 1400, 12 }, /* TICK */ \
    { 620, 25, 930, 30 }, /* THROW */ \
    { 880, 25 }, /* RIM */ \
    { 1319, 35, 1760, 55 }, /* HOOP */ \
    { 880, 25 }, /* SWISH */ \
    { 880, 25 }, /* MOON */ \
    { 880, 25 }, /* MISS */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* STREAK */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* WIN */ \
    { 440, 70, 300, 90, 180, 160 }, /* LOSE */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* STAR */ \
    { 220, 50, 160, 70 }, /* DENY */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* UNLOCK */ \
    { 880, 25 }, /* LAST */ \
}
// sfx end
#include "../common/b6game.h"
