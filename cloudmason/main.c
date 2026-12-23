// cloudmason for B6. The engine in cm.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define CM_FREESTANDING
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
#include "cm.c"
#define B6G(x) cm_##x
#define G_RECT CmRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 620, 25, 930, 30 }, /* DROP */ \
    { 880, 25 }, /* TRIM */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* PERFECT */ \
    { 880, 25 }, /* GROW */ \
    { 620, 25, 930, 30 }, /* FALL */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* BEST */ \
    { 880, 25 }, /* BAND */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* UNLOCK */ \
    { 220, 50, 160, 70 }, /* DENY */ \
}
// sfx end
#include "../common/b6game.h"
