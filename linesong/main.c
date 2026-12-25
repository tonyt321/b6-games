// Linesong for B6. The game is ls.c. The app slot is too small for all of it, so gendata.py
// puts the tables, texts, menus and bookkeeping in data.bin, the last two for vm.inc to run.
#ifdef __riscv
#include "../common/b6soft.h"
#endif
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-const-variable"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#ifdef __riscv
#include "ls_native.inc"   // ls.c split by gendata.py; the rest is in data.bin
#else
#define LS_B6              // the desktop test runs the whole of ls.c, with the tables from data.bin
#include "ls.c"
#include "ls_native_size.h"
static void b6_data(const unsigned char *bytes) { gp = (const Data *)(const void *)bytes; }
#endif
// The engine counts whole milliseconds, so the adapter's float never exists.
#define ls_tick(buttons, seconds) ls_tick_ms(buttons, (int)g_step)
#define B6G(x) ls_##x
#define G_RECT LsRect
#define G_COLORS 64
// Play is a second centre button and nothing more, so it can keep pausing music.
// sfx begin: tools/sfx.py may write here; the hand-tuned cues below win
// sfx end
#undef G_SFX
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 620, 25, 930, 30 }, /* CAST */ \
    { 330, 40, 240, 50 }, /* SPLASH */ \
    { 1200, 18 }, /* NIBBLE */ \
    { 1568, 40, 1976, 60 }, /* BITE */ \
    { 784, 40, 1175, 60 }, /* HOOK */ \
    { 2600, 4 }, /* CLICK */ \
    { 1900, 50, 2100, 50, 1900, 60 }, /* SCREAM */ \
    { 1800, 25, 300, 120 }, /* SNAP */ \
    { 700, 40, 420, 60, 260, 110 }, /* TEAR */ \
    { 440, 70, 300, 110 }, /* ESCAPE */ \
    { 784, 50, 1047, 80 }, /* LAND */ \
    { 784, 50, 1047, 50, 1568, 110 }, /* NEW */ \
    { 1568, 60, 1976, 60, 2637, 160 }, /* SHINY */ \
    { 1760, 25, 2349, 40 }, /* READ */ \
    { 1319, 35, 1760, 55 }, /* BUY */ \
    { 220, 50, 160, 70 }, /* DENY */ \
    { 520, 30, 880, 40 }, /* JUMP */ \
    { 180, 60 }, /* THUD */ \
}
#include "../common/b6game.h"
