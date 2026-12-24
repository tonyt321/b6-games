// The interpreted half of Scrapwing: game rules, menus and scenes. gendata.py
// compiles this to RV32IM and stores it in data.bin; vm.h runs it.
#define SW_VM
#include "sw.c"
#include "vmcalls.h"

// Each native function becomes a custom-0 instruction with its call number.
#define V(n) ".globl " #n "\n" #n ": .word 0x0b + (vm_n << 12)\n ret\n .set vm_n, vm_n + 1\n"
__asm__(".text\n .align 2\n .set vm_n, 0\n" VM_CALLS(V));
#undef V

// In the order of the VM_* entry numbers in vm.h.
__attribute__((section(".head"), used)) void *const vm_entries[] = {
  (void *)sw_init, (void *)sw_wheel, (void *)sw_tick, (void *)sw_next_sound,
  (void *)sw_save_data, (void *)sw_save_size, (void *)sw_save_dirty, (void *)sw_load };
