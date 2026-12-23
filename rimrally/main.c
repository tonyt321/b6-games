// rimrally for B6. The engine in rr.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define RR_FREESTANDING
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
#include "rr.c"
#define B6G(x) rr_##x
#define G_RECT RrRect
// The paddle runs along the bottom rows and the score along the top, so show
// every row: leave out one in twelve rather than cropping 20.
#define G_SQUASH
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 620, 25, 930, 30 }, /* HIT */ \
    { 330, 30 }, /* BREAK */ \
    { 1319, 35, 1760, 55 }, /* GOOD */ \
    { 1319, 35, 1760, 55 }, /* GOLD */ \
    { 220, 50, 160, 70 }, /* BAD */ \
    { 440, 70, 300, 90, 180, 160 }, /* LOSE */ \
    { 440, 70, 300, 90, 180, 160 }, /* OVER */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* BEST */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* LEVEL */ \
    { 990, 40 }, /* READY */ \
}
// sfx end
#include "../common/b6game.h"
