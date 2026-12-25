// A small RV32IM interpreter, taken from Rackwood in this pack. Linesong's menus, shop,
// journal and fish choice are compiled for it by gendata.py and live in data.bin as
// plain data; the fight, the scenery and all drawing stay native. Included by
// ls_native.inc, which supplies vm_import[] and the VM_* sizes.
//
// data.bin: the tables and texts; then at VM_AT { bytes, relocations }, program image (entry offsets first), then
// { word offset, import number or 0xffff for the image itself, addend }.
static u32 vm_sp;

static void b6_data(const unsigned char *d)
{
    gp = (const Data *)(const void *)d;
    d += VM_AT;
    const u32 *h = (const u32 *)d;
    memcpy(vm_image, d + 8, h[0]);
    const u32 *r = (const u32 *)(d + 8 + h[0]);
    for (u32 n = h[1]; n; --n, r += 2) {
        u32 k = r[0] >> 16;
        ((u32 *)vm_image)[r[0] & 0xffff] = (k == 0xffff ? (u32)vm_image : (u32)vm_import[k]) + r[1];
    }
    vm_sp = (u32)vm_image + VM_IMAGE + VM_STACK;
}

typedef unsigned long long (*vm_native)(u32, u32, u32, u32, u32, u32, u32, u32);

// a: the eight argument registers, replaced by the results in a[0] and a[1].
__attribute__((used, optimize("O2"))) static void vm_run(u32 *a, u32 entry)
{
    u32 x[32];
    const u32 g_top = vm_sp, g_base = (u32)vm_image;
    x[0] = x[1] = 0;
    x[2] = g_top;
    for (int k = 0; k < 8; ++k) x[10 + k] = a[k];
    u32 pc = g_base + ((u32 *)vm_image)[entry];
    for (;;) {
        u32 i = *(const u32 *)pc, s = x[i >> 15 & 31], t = x[i >> 20 & 31], f = i >> 12 & 7, v;
        i32 imm = (i32)i >> 20;
        switch (i >> 2 & 31) {
        case 0x00: {                                    // load
            u32 p = s + (u32)imm;
            v = f == 2 ? *(u32 *)p : f == 4 ? *(u8 *)p : f == 0 ? (u32)*(i8 *)p : f == 5 ? *(u16 *)p : (u32)*(i16 *)p;
            break;
        }
        case 0x08: {                                    // store
            u32 p = s + (u32)((imm & ~31) | (i32)(i >> 7 & 31));
            if (f == 2) *(u32 *)p = t; else if (f == 0) *(u8 *)p = (u8)t; else *(u16 *)p = (u16)t;
            pc += 4;
            continue;
        }
        case 0x18: {                                    // branch
            int g_yes = f < 4 ? s == t : f < 6 ? (i32)s < (i32)t : s < t;
            if (g_yes ^ (int)(f & 1))
                pc += (u32)((imm & ~0x81f) | (i32)(i >> 7 & 30) | (i32)(i << 4 & 0x800)) | (u32)((i32)i >> 31 << 12);
            else pc += 4;
            continue;
        }
        case 0x04:                                      // register and immediate
            t = (u32)imm;
            if (f == 0) { v = s + t; break; }
            if (f == 5) { t &= 31; v = i >> 30 & 1 ? (u32)((i32)s >> t) : s >> t; break; }
            goto g_alu;
        case 0x0c:                                      // register and register
            if (i >> 25 & 1) {
                switch (f) {
                case 0: v = s * t; break;
                case 1: v = (u32)((long long)(i32)s * (i32)t >> 32); break;
                case 2: v = (u32)((long long)(i32)s * (long long)(unsigned long long)t >> 32); break;
                case 3: v = (u32)((unsigned long long)s * t >> 32); break;
                case 4: __asm__("div %0,%1,%2" : "=r"(v) : "r"(s), "r"(t)); break;
                case 5: __asm__("divu %0,%1,%2" : "=r"(v) : "r"(s), "r"(t)); break;
                case 6: __asm__("rem %0,%1,%2" : "=r"(v) : "r"(s), "r"(t)); break;
                default: __asm__("remu %0,%1,%2" : "=r"(v) : "r"(s), "r"(t)); break;
                }
                break;
            }
            if (f == 0) { v = i >> 30 & 1 ? s - t : s + t; break; }
            if (f == 5) { t &= 31; v = i >> 30 & 1 ? (u32)((i32)s >> t) : s >> t; break; }
        g_alu:
            v = f == 1 ? s << (t & 31) : f == 2 ? (u32)((i32)s < (i32)t) : f == 3 ? (u32)(s < t) : f == 4 ? s ^ t : f == 6 ? s | t : s & t;
            break;
        case 0x0d: v = i & ~0xfffu; break;              // lui
        case 0x05: v = pc + (i & ~0xfffu); break;       // auipc
        case 0x1b:                                      // jal
            v = pc + 4;
            if (i >> 7 & 31) x[i >> 7 & 31] = v;
            pc += (u32)((i32)i >> 31 << 20) | (i & 0xff000) | (i >> 9 & 0x800) | (i >> 20 & 0x7fe);
            continue;
        default: {                                      // jalr: here, or a native function
            u32 g_to = (s + (u32)imm) & ~1u;
            if (i >> 7 & 31) x[i >> 7 & 31] = pc + 4;
            pc = g_to;
            if (pc - g_base >= VM_IMAGE && pc) {
                vm_sp = x[2];
                unsigned long long r = ((vm_native)pc)(x[10], x[11], x[12], x[13], x[14], x[15], x[16], x[17]);
                x[10] = (u32)r;
                x[11] = (u32)(r >> 32);
                pc = x[1];
            }
            if (!pc) {
                a[0] = x[10];
                a[1] = x[11];
                vm_sp = g_top;
                return;
            }
            continue;
        }
        }
        x[i >> 7 & 31] = v;
        x[0] = 0;
        pc += 4;
    }
}

// Native code calls an interpreted function through a stub that loads its
// entry number into t0 and jumps here with the arguments still in a0-a7.
__asm__(".pushsection .text.vm_enter,\"ax\",@progbits\n"
        "vm_enter: addi sp,sp,-48\n sw ra,44(sp)\n"
        "sw a0,0(sp)\n sw a1,4(sp)\n sw a2,8(sp)\n sw a3,12(sp)\n sw a4,16(sp)\n sw a5,20(sp)\n sw a6,24(sp)\n sw a7,28(sp)\n"
        "mv a0,sp\n mv a1,t0\n call vm_run\n"
        "lw a0,0(sp)\n lw a1,4(sp)\n lw ra,44(sp)\n addi sp,sp,48\n ret\n.popsection\n");
#define VM_STUB(name, n) __asm__(".pushsection .text.vm_enter,\"ax\",@progbits\n" #name ": li t0," #n "\n j vm_enter\n.popsection\n");
