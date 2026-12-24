// A small bytecode interpreter for code that doesn't need speed. The bytecode
// is plain RV32IM, so the C compiler writes it and a function behaves the same
// here as it would natively. gendata.py compiles the cold half of a game into
// data.bin; the app copies it to its work memory and interprets it. Nothing in
// data.bin is ever run by the CPU itself.
//
// Before including: VM_IMPORTS, a table of the native functions the bytecode
// calls (index = the number in its "custom-0" instruction).
// All values and pointers are 32 bits, floats travel in integer registers.
#pragma once
#include <stdint.h>

// vm_base (declared by the app): the image, then its zeroed data, then the stack
static uint32_t vm_stack;

typedef uint32_t (*vm_native)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);

// Copy the image and add its new address to every pointer in it.
// data.bin: magic, image bytes, pointer count, 0, image, pointer places (u32 each)
static void vm_load(const unsigned char *data)
{
    const uint32_t *head = (const uint32_t *)data;
    memcpy(vm_base, data + 16, head[1]);
    const uint32_t *place = (const uint32_t *)(data + 16 + head[1]);
    for (uint32_t i = 0; i < head[2]; ++i) *(uint32_t *)(vm_base + place[i]) += (uint32_t)(uintptr_t)vm_base;
    vm_stack = (uint32_t)(uintptr_t)(vm_base + VM_SPACE);
}

__attribute__((optimize("O2"))) static uint32_t vm_run(uint32_t entry, uint32_t a0, uint32_t a1)
{
    uint32_t x[32];
    uint32_t pc = (uint32_t)(uintptr_t)vm_base + entry;
    x[0] = 0;
    x[1] = 0;                       // returning to 0 leaves the interpreter
    x[2] = vm_stack;
    x[10] = a0;
    x[11] = a1;
    while (pc) {
        uint32_t i = *(const uint32_t *)pc, rd = i >> 7 & 31, op = i >> 2 & 31, f = i >> 12 & 7;
        uint32_t a = x[i >> 15 & 31], b = x[i >> 20 & 31], v;
        pc += 4;
        switch (op) {
        case 0:                     // load
            a += (uint32_t)((int32_t)i >> 20);
            switch (f) {
            case 0: v = (uint32_t)*(const int8_t *)a; break;
            case 1: v = (uint32_t)*(const int16_t *)a; break;
            case 2: v = *(const uint32_t *)a; break;
            case 4: v = *(const uint8_t *)a; break;
            default: v = *(const uint16_t *)a; break;
            }
            break;
        case 8:                     // store
            a += (uint32_t)((int32_t)(i & 0xfe000000u) >> 20) | rd;
            if (f == 2) *(uint32_t *)a = b;
            else if (f == 1) *(uint16_t *)a = (uint16_t)b;
            else *(uint8_t *)a = (uint8_t)b;
            continue;
        case 24: {                  // branch
            int yes = f < 2 ? a == b : f < 6 ? (int32_t)a < (int32_t)b : a < b;
            if (yes != (int)(f & 1))
                pc += (uint32_t)(((int32_t)(i & 0x80000000u) >> 19) | (int32_t)((i & 0x80) << 4 | (i >> 20 & 0x7e0) | (i >> 7 & 0x1e))) - 4;
            continue;
        }
        case 4:                     // with a constant
            b = (uint32_t)((int32_t)i >> 20);
            if (f != 5) i = 0;      // only shifts right have a variant bit
            goto alu;
        case 12:
            if (i >> 25 == 1) {     // multiply and divide
                switch (f) {
                case 0: v = a * b; break;
                case 1: v = (uint32_t)(((int64_t)(int32_t)a * (int32_t)b) >> 32); break;
                case 2: v = (uint32_t)(((int64_t)(int32_t)a * (uint64_t)b) >> 32); break;
                case 3: v = (uint32_t)(((uint64_t)a * b) >> 32); break;
                case 4: v = !b ? ~0u : b == ~0u ? 0u - a : (uint32_t)((int32_t)a / (int32_t)b); break;
                case 5: v = b ? a / b : ~0u; break;
                case 6: v = !b ? a : b == ~0u ? 0 : (uint32_t)((int32_t)a % (int32_t)b); break;
                default: v = b ? a % b : a; break;
                }
                break;
            }
        alu:
            switch (f) {
            case 0: v = i >> 30 & 1 ? a - b : a + b; break;
            case 1: v = a << (b & 31); break;
            case 2: v = (int32_t)a < (int32_t)b; break;
            case 3: v = a < b; break;
            case 4: v = a ^ b; break;
            case 5: v = i >> 30 & 1 ? (uint32_t)((int32_t)a >> (b & 31)) : a >> (b & 31); break;
            case 6: v = a | b; break;
            default: v = a & b; break;
            }
            break;
        case 5: v = pc - 4 + (i & 0xfffff000u); break;
        case 13: v = i & 0xfffff000u; break;
        case 25:                    // jump to register
            v = pc;
            pc = (a + (uint32_t)((int32_t)i >> 20)) & ~1u;
            break;
        case 27:                    // jump
            v = pc;
            pc += (uint32_t)(((int32_t)(i & 0x80000000u) >> 11) | (int32_t)((i & 0xff000) | (i >> 9 & 0x800) | (i >> 20 & 0x7fe))) - 4;
            break;
        default:                    // custom-0: a native function, then return
            x[10] = ((vm_native)(uintptr_t)vm_imports[i >> 7])(x[10], x[11], x[12], x[13], x[14], x[15], x[16], x[17]);
            pc = x[1];
            continue;
        }
        if (rd) x[rd] = v;
    }
    return x[10];
}
