// mazewhirl for B6. The engine in mw.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define MW_FREESTANDING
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
#include "mw.c"
#define B6G(x) mw_##x
#define G_RECT MWRect
#include "../common/b6game.h"
