// springstep for B6. The engine in sp.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define SP_FREESTANDING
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
#include "sp.c"
#define B6G(x) sp_##x
#define G_RECT SpRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 880, 25 }, /* OK */ \
    { 880, 25 }, /* BACK */ \
    { 440, 70, 300, 90, 180, 160 }, /* CRASH */ \
    { 880, 25 }, /* PAD */ \
    { 1319, 35, 1760, 55 }, /* RING */ \
    { 880, 25 }, /* PORTAL */ \
    { 880, 25 }, /* COG */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* CLEAR */ \
    { 880, 25 }, /* FLAG */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* UNLOCK */ \
    { 220, 50, 160, 70 }, /* DENY */ \
}
// sfx end
#define G_MUSIC
#include "../common/b6game.h"
