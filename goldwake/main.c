// goldwake for B6. The engine in gw.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define GW_FREESTANDING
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
#include "gw.c"
#define B6G(x) gw_##x
#define G_RECT GwRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 880, 25 }, /* SCOOP */ \
    { 880, 25 }, /* CLANK */ \
    { 1319, 35, 1760, 55 }, /* COIN */ \
    { 880, 25 }, /* UPGRADE */ \
    { 880, 25 }, /* LOG */ \
    { 880, 25 }, /* CHEST */ \
    { 880, 25 }, /* ANCHOR */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* WINCH */ \
    { 880, 25 }, /* GATE */ \
    { 220, 50, 160, 70 }, /* DENY */ \
    { 880, 25 }, /* GLINT */ \
    { 880, 25 }, /* TOAST */ \
    { 880, 25 }, /* BAY */ \
}
// sfx end
#include "../common/b6game.h"
