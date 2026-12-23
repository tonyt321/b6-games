// hookloft for B6. The engine in hl.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define HL_FREESTANDING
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
#include "hl.c"
#define B6G(x) hl_##x
#define G_RECT HlRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 620, 25, 930, 30 }, /* JUMP */ \
    { 1319, 35, 1760, 55 }, /* GRAB */ \
    { 880, 25 }, /* RELEASE */ \
    { 880, 25 }, /* MISS */ \
    { 880, 25 }, /* SEED */ \
    { 880, 25 }, /* ACORN */ \
    { 330, 30 }, /* LAND */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* CLEAR */ \
    { 620, 25, 930, 30 }, /* FALL */ \
    { 880, 25 }, /* CREAK */ \
    { 330, 30 }, /* BREAK */ \
    { 880, 25 }, /* CLIMB */ \
    { 440, 70, 300, 90, 180, 160 }, /* OVER */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* BEST */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* UNLOCK */ \
}
// sfx end
#include "../common/b6game.h"
