/* Checks that the interpreted build plays exactly like the plain C build: the
 * same scripted and random input, a hash of every frame, cue and save byte.
 * Freestanding 32-bit x86, so no 32-bit C library is needed. From scrapwing/test:
 *   F="-m32 -msse2 -mfpmath=sse -O1 -w -ffreestanding -fno-pie -no-pie -fno-stack-protector -nostdlib -static"
 *   gcc $F vm.c -o plain && gcc $F -DSW_NATIVE vm.c -o split && ./plain > a; ./split > b; cmp a b
 */
#define SW_FREESTANDING
#include <stdint.h>
#define VM_X87
float floorf(float x) { float t = (float)(int)x; return x > 8e6f || x < -8e6f ? x : t > x ? t - 1 : t; }
float sqrtf(float x) { __asm__("sqrtss %1, %0" : "=x"(x) : "x"(x)); return x; }
#ifdef SW_NATIVE
float __addsf3(float a, float b) { return a + b; } float __subsf3(float a, float b) { return a - b; } float __mulsf3(float a, float b) { return a * b; } float __divsf3(float a, float b) { return a / b; }
int __eqsf2(float a, float b) { return a != b; } int __nesf2(float a, float b) { return a != b; } int __ltsf2(float a, float b) { return a < b ? -1 : a > b; } int __lesf2(float a, float b) { return a < b ? -1 : a > b; }
int __gtsf2(float a, float b) { return a < b ? -1 : a > b; } int __gesf2(float a, float b) { return a < b ? -1 : a > b; }
float __floatsisf(int a) { return a; } float __floatunsisf(unsigned a) { return a; } int __fixsfsi(float a) { return a; } unsigned __fixunssfsi(float a) { return a; }
#endif
#include "../sw.c"
#ifdef SW_NATIVE
__asm__(".section .rodata\n .align 64\nvm_file: .incbin \"../data.bin\"\n.text");
extern const unsigned char vm_file[];
#endif
static long sys3(long n, long a, long b, long c) { long r; __asm__ volatile("int $0x80" : "=a"(r) : "a"(n), "b"(a), "c"(b), "d"(c) : "memory"); return r; }
static void out(uint32_t v, char end) { char t[9]; for (int i = 0; i < 8; i++) t[i] = "0123456789abcdef"[v >> (28 - i * 4) & 15]; t[8] = end; sys3(4, 1, (long)t, 9); }
static unsigned char mem[262144] __attribute__((aligned(64)));
static uint32_t rx = 12345; static uint32_t rr(void) { rx ^= rx << 13; rx ^= rx >> 17; rx ^= rx << 5; return rx; }
static uint32_t sum(const uint8_t *p, unsigned n) { uint32_t h = 2166136261u; while (n--) h = (h ^ *p++) * 16777619u; return h; }
static unsigned n; static int saved;   /* saved: a run just ended */
static void step(uint32_t btn, int frames) {
  while (frames--) {
    sw_tick(btn, 0.033f);
    out(sum(sw_framebuffer(), 76800), ' '); out(sum(sw_save_data(), n), ' ');
    for (int c; (c = sw_next_sound());) { sys3(4, 1, (long)"s", 1); out(c, ' '); }
    saved |= sw_save_dirty(); sys3(4, 1, (long)"\n", 1);
  }
}
static void tap(uint32_t b) { step(b, 1); step(0, 1); }
static void spin(int t) { sw_wheel(t); step(0, 1); }
void _start(void) {
  if (b6_bind(mem) > sizeof mem) sys3(1, 9, 0, 0);
#ifdef SW_NATIVE
  b6_data(vm_file);
#endif
  sw_init(77); n = sw_save_size();
  static uint8_t copy[8192];
  tap(SW_PLAY); /* welcome to hangar */
  for (int run = 0; run < 45; run++) {
    /* Random parts, perks and money, so every card, craft, combo and height comes up. Offsets are Save's. */
    memcpy(copy, sw_save_data(), n);
    *(uint32_t *)(copy + 8) = rr() % 2000000; *(uint32_t *)(copy + 16) += 3; *(uint16_t *)(copy + 52) = (uint16_t)(rr() % 5000 + 1);
    for (int k = 0; k < 13; k++) copy[124 + k] = (uint8_t)(rr() % 11);
    for (int k = 0; k < 3; k++) copy[137 + k] = (uint8_t)(rr() % 4);
    copy[190] = 1; copy[191] = 0xff; sw_load(copy, n);
    if (run) spin(-3); /* the line above Workshop: Launch */
    tap(SW_PLAY); spin(3 * (int)(rr() % 4)); tap(SW_PLAY);            /* pick a card */
    spin((int)(rr() % 21) - 10); step(0, (int)(rr() % 30)); saved = 0; tap(SW_PLAY);   /* tilt and launch */
    for (int k = 0; k < 110 && !saved; k++) { uint32_t r = rr(); if (r % 3 == 0) sw_wheel((int)(r >> 8 & 7) - 4); step(r >> 12 & 1 ? SW_CENTER : r >> 13 & 1 ? SW_PLAY : 0, 4); }
    /* end the run if it is still going, then out to the hangar with Workshop picked */
    step(0, 1); tap(SW_LEFT); spin(3); tap(SW_PLAY); step(0, 60); tap(SW_PLAY); tap(SW_LEFT);
  }
  /* every menu page */
  for (int m = 1; m < 8; m++) { spin(3); tap(SW_PLAY); for (int k = 0; k < 6; k++) { spin(4); tap(SW_CENTER * (m == 1)); tap(SW_PLAY * (m == 1 || m == 5)); } tap(SW_LEFT); tap(SW_LEFT); }
  sys3(1, 0, 0, 0);
}
