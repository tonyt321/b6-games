// tidepop for B6. The engine in tp.c keeps its state in the app's work memory
// and its constants in data.bin (written by gendata.py).
#ifdef __riscv
#define TP_FREESTANDING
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
#include "tp.c"
#define B6G(x) tp_##x
#define G_RECT TpRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 620, 25, 930, 30 }, /* FIRE */ \
    { 620, 25, 930, 30 }, /* BOUNCE */ \
    { 1400, 12 }, /* STICK */ \
    { 330, 30 }, /* POP */ \
    { 330, 30 }, /* BIGPOP */ \
    { 620, 25, 930, 30 }, /* DROP */ \
    { 880, 25 }, /* BABY */ \
    { 880, 25 }, /* REEF */ \
    { 990, 40 }, /* WARN */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* WIN */ \
    { 440, 70, 300, 90, 180, 160 }, /* LOSE */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* STAR */ \
    { 880, 25 }, /* RANK */ \
    { 1319, 35, 1760, 55 }, /* SPARK */ \
    { 880, 25 }, /* PRISM */ \
    { 1400, 12 }, /* SWAP */ \
    { 220, 50, 160, 70 }, /* DENY */ \
    { 880, 25 }, /* ICE */ \
}
// sfx end
#include "../common/b6game.h"
