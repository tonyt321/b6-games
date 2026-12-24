// burrowlight for B6. The engine is too big for the code slot, so only its
// drawing and tile loops are compiled here. The rules, menus, shops and screens
// are bytecode in data.bin (gendata.py) for the interpreter in vm.h. Run
// gendata.py after any change to bl.c or to the list of imports below.
#ifdef __riscv
#define BL_FREESTANDING
#define BL_HOT 1
#include "../common/b6soft.h"
#endif
#include "vm_gen.h"
#ifndef __riscv
#undef VM_SPACE   // desktop tests run the whole engine as ordinary C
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
static unsigned char *vm_base;
#endif
#include "bl.c"
#ifdef __riscv
#define I(name) (const void *)name,
static const void *const vm_imports[] = {
// imports begin: native functions the bytecode calls
    I(memset) I(memcpy) I(__addsf3) I(__subsf3) I(__mulsf3) I(__divsf3) I(__eqsf2) I(__nesf2)
    I(__ltsf2) I(__lesf2) I(__gtsf2) I(__gesf2) I(__floatsisf) I(__floatunsisf) I(__fixsfsi)
    I(__fixunssfsi) I(__popcountsi2) I(floorf) I(sqrtf)
    I(pset) I(hline) I(rectf) I(recto) I(ditherh) I(line) I(ellf) I(circf) I(trif) I(text)
    I(tile_at) I(solid) I(draw_sky) I(gem) I(draw_tiles) I(draw_soil) I(compute_light) I(apply_dark) I(map_row)
// imports end
};
#undef I
#include "vm.h"
static void b6_data(const unsigned char *data) { vm_load(data); vm_run(VM_vm_state, (uint32_t)st, 0); }
void bl_init(uint32_t seed) { vm_run(VM_init, seed, 0); }
void bl_wheel(int ticks) { vm_run(VM_wheel, (uint32_t)ticks, 0); }
void bl_tick(uint32_t buttons, float dt) { vm_run(VM_tick, buttons, sf_bits(dt)); }
int bl_next_sound(void) { return (int)vm_run(VM_next_sound, 0, 0); }
const uint16_t *bl_palette565(void) { return (const uint16_t *)vm_run(VM_palette565, 0, 0); }
uint8_t *bl_save_data(void) { return (uint8_t *)vm_run(VM_save_data, 0, 0); }
int bl_save_dirty(void) { return (int)vm_run(VM_save_dirty, 0, 0); }
int bl_load(const uint8_t *data, uint32_t size) { return (int)vm_run(VM_load, (uint32_t)data, size); }
#else
static void b6_data(const unsigned char *data) { (void)data; }
#endif
#define B6G(x) bl_##x
#define G_RECT BlRect
// sfx begin: written by tools/sfx.py
#define G_SFX { \
    { 0 }, /* NONE */ \
    { 1400, 12 }, /* MENU */ \
    { 1319, 35, 1760, 55 }, /* BUY */ \
    { 330, 30 }, /* DIG */ \
    { 1319, 35, 1760, 55 }, /* ORE */ \
    { 880, 25 }, /* RARE */ \
    { 880, 25 }, /* CHEST */ \
    { 330, 30 }, /* THUD */ \
    { 440, 70, 300, 90, 180, 160 }, /* HURT */ \
    { 880, 25 }, /* GAS */ \
    { 330, 30 }, /* SPLASH */ \
    { 880, 25 }, /* SIZZLE */ \
    { 880, 25 }, /* ROCK */ \
    { 1319, 35, 1760, 55 }, /* SELL */ \
    { 220, 50, 160, 70 }, /* DENY */ \
    { 990, 40 }, /* WARN */ \
    { 880, 25 }, /* RELIC */ \
    { 330, 30 }, /* BELL */ \
    { 880, 25 }, /* BALLOON */ \
    { 784, 50, 1047, 50, 1568, 100 }, /* GOAL */ \
    { 880, 25 }, /* POST */ \
    { 880, 25 }, /* BLAST */ \
}
// sfx end
#include "../common/b6game.h"
