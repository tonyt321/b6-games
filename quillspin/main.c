// quillspin for B6. The engine in qs.c is unchanged apart from
// tools/port.py moving its frame buffer into the app's work memory.
#ifdef __riscv
#define QS_FREESTANDING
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
#include "qs.c"
#define B6G(x) qs_##x
#define G_RECT QsRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 620, 25, 930, 30 }, /* THROW */ \
    { 1400, 12 }, /* STICK */ \
    { 880, 25 }, /* CLANK */ \
    { 880, 25 }, /* APPLE */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* CLEAR */ \
    { 880, 25 }, /* BOSS */ \
    { 440, 70, 300, 90, 180, 160 }, /* LOSE */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* BEST */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* UNLOCK */ \
    { 220, 50, 160, 70 }, /* DENY */ \
    { 880, 25 }, /* STAGE */ \
}
// sfx end
#include "../common/b6game.h"
