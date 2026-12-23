// Compares b6soft.h with the host FPU on random and edge-case values.
// gcc -std=c11 -O2 -ffloat-store -fno-builtin common/test_soft.c -lm
#include <math.h>
#include <stdio.h>
#include <string.h>
#define SF_NAME(x) t_##x
#include "b6soft.h"

static uint32_t seed = 12345;
static uint32_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
static int normal(float f) { return f == 0 || isinf(f) || isnan(f) || fpclassify(f) == FP_NORMAL; }
static int same(float a, float b)
{
    if (isnan(a) && isnan(b)) return 1;
    if (!normal(b)) return a == 0;  // subnormal results are flushed
    return sf_bits(a) == sf_bits(b) || (a == 0 && b == 0);
}
static float pick(void)
{
    static const float edge[] = { 0.f, -0.f, 1.f, -1.f, 0.5f, 3.f, 1e30f, -1e30f, 1e-30f, INFINITY, -INFINITY, NAN,
                                  16777216.f, 16777217.f, 2147483648.f, -2147483648.f, 0.1f, 1e-38f };
    uint32_t r = rnd();
    if (r % 8 == 0) return edge[rnd() % (sizeof edge / sizeof *edge)];
    if (r % 8 == 1) return (float)(int)(rnd() % 2001) - 1000;
    float f = sf_float(rnd());
    if (!normal(f)) f = 0;
    if (r % 8 < 5) { int e = (int)(rnd() % 40) - 20; f = ldexpf(frexpf(f, &e), (int)(rnd() % 40) - 20); }
    return f;
}

int main(void)
{
    long bad = 0, n = 2000000;
    for (long i = 0; i < n; ++i) {
        float a = pick(), b = pick();
        if (!normal(a) || !normal(b)) continue;
        volatile float s = a + b, d = a - b, m = a * b, q = a / b;
        if (!same(t___addsf3(a, b), s)) { if (bad++ < 10) printf("add %a %a -> %a want %a\n", a, b, t___addsf3(a, b), s); }
        if (!same(t___subsf3(a, b), d)) { if (bad++ < 10) printf("sub %a %a -> %a want %a\n", a, b, t___subsf3(a, b), d); }
        if (!same(t___mulsf3(a, b), m)) { if (bad++ < 10) printf("mul %a %a -> %a want %a\n", a, b, t___mulsf3(a, b), m); }
        if (!same(t___divsf3(a, b), q)) { if (bad++ < 10) printf("div %a %a -> %a want %a\n", a, b, t___divsf3(a, b), q); }
        int lt = t___ltsf2(a, b) < 0, le = t___lesf2(a, b) <= 0, gt = t___gtsf2(a, b) > 0, ge = t___gesf2(a, b) >= 0;
        int eq = !t___eqsf2(a, b), ne = t___nesf2(a, b) != 0;
        if (lt != (a < b) || le != (a <= b) || gt != (a > b) || ge != (a >= b) || eq != (a == b) || ne != (a != b))
            if (bad++ < 10) printf("cmp %a %a\n", a, b);
        if (fabsf(a) < 2e9f && t___fixsfsi(a) != (int)a) { if (bad++ < 10) printf("fix %a\n", a); }
        if (a >= 0 && a < 4e9f && t___fixunssfsi(a) != (unsigned)a) { if (bad++ < 10) printf("fixu %a\n", a); }
        int k = (int)rnd();
        if (!same(t___floatsisf(k), (float)k)) { if (bad++ < 10) printf("float %d\n", k); }
        if (!same(t___floatunsisf((unsigned)k), (float)(unsigned)k)) { if (bad++ < 10) printf("floatu %u\n", (unsigned)k); }
        if (!same(t_floorf(a), floorf(a))) { if (bad++ < 10) printf("floor %a -> %a\n", a, t_floorf(a)); }
        if (!same(t_ceilf(a), ceilf(a))) { if (bad++ < 10) printf("ceil %a -> %a\n", a, t_ceilf(a)); }
        if (!same(t_sqrtf(a), sqrtf(a))) { if (bad++ < 10) printf("sqrt %a -> %a want %a\n", a, t_sqrtf(a), sqrtf(a)); }
        if (t___popcountsi2((unsigned)k) != __builtin_popcount((unsigned)k)) bad++;
    }
    printf("%ld mismatches in %ld cases\n", bad, n);
    return bad != 0;
}
