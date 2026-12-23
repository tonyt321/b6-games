// burrowlight for B6. The engine in bl.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define BL_FREESTANDING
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
#include "bl.c"
#define B6G(x) bl_##x
#define G_RECT BlRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 1319, 35, 1760, 55 }, /* BUY */ \
    { 330, 30 }, /* DIG */ \
    { 1319, 35, 1760, 55 }, /* ORE */ \
    { 880, 25 }, /* RARE */ \
    { 880, 25 }, /* CHEST */ \
    { 330, 30 }, /* THUD */ \
    { 440, 70, 300, 90, 180, 160 }, /* HURT */ \
    { 880, 25 }, /* GAS */ \
    { 330, 30 }, /* SPLASH */ \
    { 880, 25 }, /* SIZZLE */ \
    { 880, 25 }, /* ROCK */ \
    { 1319, 35, 1760, 55 }, /* SELL */ \
    { 220, 50, 160, 70 }, /* DENY */ \
    { 990, 40 }, /* WARN */ \
    { 880, 25 }, /* RELIC */ \
    { 330, 30 }, /* BELL */ \
    { 880, 25 }, /* BALLOON */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* GOAL */ \
    { 880, 25 }, /* POST */ \
    { 880, 25 }, /* BLAST */ \
}
// sfx end
#include "../common/b6game.h"
