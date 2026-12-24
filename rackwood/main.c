// Rackwood for B6. The game is rw.c. The app slot is too small for all of it,
// so gendata.py puts rules, menus and faces in data.bin for vm.inc to run.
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
#ifdef __riscv
#include "rw_native.inc"   // rw.c split by gendata.py; the rest is in data.bin
#else
#include "rw.c"
#endif
#define B6G(x) rw_##x
#define G_RECT RwRect
#define G_COLORS 64          // palette entries; most games use 32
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
