// switchback for B6. The engine in sb.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define SB_FREESTANDING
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
#include "sb.c"
#define B6G(x) sb_##x
#define G_RECT SbRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 880, 25 }, /* ACT */ \
    { 330, 30 }, /* LAND */ \
    { 1319, 35, 1760, 55 }, /* SCORE */ \
    { 1319, 35, 1760, 55 }, /* GEM */ \
    { 440, 70, 300, 90, 180, 160 }, /* CRASH */ \
    { 440, 70, 300, 90, 180, 160 }, /* OVER */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* BEST */ \
    { 880, 25 }, /* STAGE */ \
    { 1400, 12 }, /* TICK */ \
}
// sfx end
#include "../common/b6game.h"
