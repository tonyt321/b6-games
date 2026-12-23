// rackwood for B6. The engine in rw.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define RW_FREESTANDING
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
#include "rw.c"
#define B6G(x) rw_##x
#define G_RECT RwRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 1400, 12 }, /* TICK */ \
    { 880, 25 }, /* CUE */ \
    { 880, 25 }, /* CLACK */ \
    { 880, 25 }, /* SOFT */ \
    { 880, 25 }, /* RAIL */ \
    { 880, 25 }, /* POCKET */ \
    { 880, 25 }, /* FOUL */ \
    { 880, 25 }, /* PURE */ \
    { 1400, 12 }, /* TURN */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* WINFRAME */ \
    { 440, 70, 300, 90, 180, 160 }, /* LOSEFRAME */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* WINMATCH */ \
    { 1319, 35, 1760, 55 }, /* BUY */ \
    { 220, 50, 160, 70 }, /* DENY */ \
    { 880, 25 }, /* GROUP */ \
    { 880, 25 }, /* MISCUE */ \
    { 330, 30 }, /* LOCK */ \
}
// sfx end
#include "../common/b6game.h"
