// Runs the part of the game that does not fit the app slot. data.bin holds it
// as RV32IM code; this interpreter executes it from work memory. Pointers are
// ordinary addresses, so both halves share data freely. Drawing, maths and
// soft-float calls go to native code through the vmcalls.h list.
#pragma once
#include "vmcalls.h"
#include "data.h"

#define V(n) (void *)n,
static void *const vm_native[] = { VM_CALLS(V) };
#undef V
typedef u32 (*vm_fn)(u32, u32, u32, u32, u32, u32, u32, u32);
enum { VM_INIT, VM_WHEEL, VM_TICK, VM_SOUND, VM_SAVE, VM_SIZE, VM_DIRTY, VM_LOAD };

static u32 vm_run(int entry, u32 a0, u32 a1)
{
  u32 x[32];
  u32 pc = ((u32 *)vm_mem)[entry];
  x[0] = 0; x[1] = 0; x[2] = (u32)vm_mem + VM_MEM - 16; x[10] = a0; x[11] = a1;
  for (;;) {
    u32 in = *(u32 *)pc, rd = in >> 7 & 31, f3 = in >> 12 & 7;
    u32 a = x[in >> 15 & 31], b = x[in >> 20 & 31], v;
    i32 imm = (i32)in >> 20;
    pc += 4;
    switch (in >> 2 & 31) {
      case 0: /* loads */
        a += (u32)imm;
        switch (f3) {
          case 0: v = (u32)*(i8 *)a; break;
          case 1: v = (u32)*(i16 *)a; break;
          case 2: v = *(u32 *)a; break;
          case 4: v = *(u8 *)a; break;
          default: v = *(u16 *)a; break;
        }
        break;
      case 8: /* stores */
        a += (u32)((imm & ~31) | (i32)rd);
        if (f3 == 2) *(u32 *)a = b; else if (f3) *(u16 *)a = (u16)b; else *(u8 *)a = (u8)b;
        continue;
      case 4: /* register and immediate */
        b = (u32)imm;
        in &= f3 == 5 ? 0x40000000u : 0;
        goto alu;
      case 12:
        if (in >> 25 == 1) {
          switch (f3) {
            case 0: v = a * b; break;
            case 1: v = (u32)((i64)(i32)a * (i32)b >> 32); break;
            case 2: v = (u32)((i64)(i32)a * (i64)(u64)b >> 32); break;
            case 3: v = (u32)((u64)a * b >> 32); break;
            case 4: v = (u32)((i32)a / (i32)b); break;
            case 5: v = a / b; break;
            case 6: v = (u32)((i32)a % (i32)b); break;
            default: v = a % b; break;
          }
          break;
        }
      alu:
        switch (f3) {
          case 0: v = in >> 30 & 1 ? a - b : a + b; break;
          case 1: v = a << (b & 31); break;
          case 2: v = (i32)a < (i32)b; break;
          case 3: v = a < b; break;
          case 4: v = a ^ b; break;
          case 5: v = in >> 30 & 1 ? (u32)((i32)a >> (b & 31)) : a >> (b & 31); break;
          case 6: v = a | b; break;
          default: v = a & b; break;
        }
        break;
      case 24: /* branches */
        v = f3 < 2 ? a == b : f3 < 6 ? (i32)a < (i32)b : a < b;
        if (v != (f3 & 1))
          pc += (u32)((imm & ~0xfff) | (i32)((in >> 20 & 0x7e0) | (rd & 30) | (rd & 1) << 11)) - 4;
        else
          continue;
        continue;
      case 27: /* jal */
        v = pc;
        pc += (u32)((imm & ~0xfffff) | (i32)((in & 0xff000) | (in >> 9 & 0x800) | (in >> 20 & 0x7fe))) - 4;
        break;
      case 25: /* jalr */
        v = pc; pc = (a + (u32)imm) & ~1u;
        if (!pc) return x[10];
        break;
      case 13: v = in & 0xfffff000u; break;                    /* lui */
      case 5: v = pc - 4 + (in & 0xfffff000u); break;          /* auipc */
      default: /* custom-0: a native function */
#ifdef VM_X87   /* the 32-bit x86 test returns floats in another register */
        if ((in >>= 12) < 4 || (in > 9 && in < 12) || (in > 15 && in < 30)) {
          float f = ((float (*)(u32, u32, u32))vm_native[in])(x[10], x[11], x[12]);
          __builtin_memcpy(&x[10], &f, 4); continue;
        }
        in <<= 12;
#endif
        x[10] = ((vm_fn)vm_native[in >> 12])(x[10], x[11], x[12], x[13], x[14], x[15], x[16], x[17]);
        continue;
    }
    if (rd) x[rd] = v;
  }
}

// data.bin: image bytes, relocation count, image, then the word index of each
// pointer in the image that needs the load address added.
static void b6_data(const unsigned char *data)
{
  const u32 *head = (const u32 *)data;
  const u16 *fix = (const u16 *)(data + 8 + head[0]);
  memcpy(vm_mem, data + 8, head[0]);
  for (u32 i = 0; i < head[1]; i++) ((u32 *)vm_mem)[fix[i]] += (u32)vm_mem;
}

void sw_init(uint32_t seed) { vm_run(VM_INIT, seed, 0); }
void sw_wheel(int ticks) { vm_run(VM_WHEEL, (u32)ticks, 0); }
void sw_tick(uint32_t buttons, float dt) { u32 v; __builtin_memcpy(&v, &dt, 4); vm_run(VM_TICK, buttons, v); }
int sw_next_sound(void) { return (int)vm_run(VM_SOUND, 0, 0); }
uint8_t *sw_save_data(void) { return (uint8_t *)vm_run(VM_SAVE, 0, 0); }
uint32_t sw_save_size(void) { return vm_run(VM_SIZE, 0, 0); }
int sw_save_dirty(void) { return (int)vm_run(VM_DIRTY, 0, 0); }
int sw_load(const uint8_t *data, uint32_t size) { return (int)vm_run(VM_LOAD, (u32)data, size); }
