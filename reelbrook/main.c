// reelbrook for B6. The engine in rb.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define RB_FREESTANDING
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
#include "rb.c"
#define B6G(x) rb_##x
#define G_RECT RbRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 620, 25, 930, 30 }, /* CAST */ \
    { 330, 30 }, /* SPLASH */ \
    { 880, 25 }, /* NIBBLE */ \
    { 880, 25 }, /* BITE */ \
    { 1319, 35, 1760, 55 }, /* HOOK */ \
    { 1400, 12 }, /* CLICK */ \
    { 880, 25 }, /* STRAIN */ \
    { 330, 30 }, /* SNAP */ \
    { 880, 25 }, /* ESCAPE */ \
    { 1319, 35, 1760, 55 }, /* CATCH */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* NEW */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* RECORD */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* LEVEL */ \
    { 880, 25 }, /* DAYEND */ \
    { 220, 50, 160, 70 }, /* DENY */ \
}
// sfx end
#include "../common/b6game.h"
