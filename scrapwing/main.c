// scrapwing for B6. On the player only the drawing and maths of sw.c are
// native; the rest runs from data.bin (see vm.h and gendata.py). The desktop
// test compiles all of sw.c.
#ifdef __riscv
#define SW_FREESTANDING
#define SW_NATIVE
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
// There is room to spare in the slot for speed. Without the second option the
// compiler turns memset into a call to itself.
#pragma GCC optimize("O2", "no-tree-loop-distribute-patterns")
#include "sw.c"
#define B6G(x) sw_##x
#define G_RECT SwRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 1319, 35, 1760, 55 }, /* BUY */ \
    { 620, 25, 930, 30 }, /* LAUNCH */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* PERFECT */ \
    { 880, 25 }, /* NUT */ \
    { 1319, 35, 1760, 55 }, /* RING */ \
    { 880, 25 }, /* SKIP */ \
    { 330, 30 }, /* THUD */ \
    { 880, 25 }, /* LOOP */ \
    { 880, 25 }, /* HONK */ \
    { 880, 25 }, /* BOING */ \
    { 880, 25 }, /* ZAP */ \
    { 880, 25 }, /* PORTAL */ \
    { 880, 25 }, /* WORM */ \
    { 880, 25 }, /* WHALE */ \
    { 1319, 35, 1760, 55 }, /* HOOK */ \
    { 880, 25 }, /* FLING */ \
    { 880, 25 }, /* NITRO */ \
    { 440, 70, 300, 90, 180, 160 }, /* OVERDRIVE */ \
    { 880, 25 }, /* FUEL */ \
    { 330, 30 }, /* POP */ \
    { 880, 25 }, /* CLANG */ \
    { 440, 70, 300, 90, 180, 160 }, /* CRASH */ \
    { 880, 25 }, /* GHOST */ \
    { 220, 50, 160, 70 }, /* DENY */ \
}
// sfx end
#include "../common/b6game.h"
