// Single-precision float support for B6 apps. The app CPU (rv32imac) has no
// FPU and apps link without libgcc or libm, so GCC's soft-float helpers and
// the few math calls the games use are supplied here. Round to nearest even.
// Subnormal inputs and results are flushed to zero; games never need them.
#pragma once
#include <stdint.h>

#if defined(__riscv) && !defined(B6_LONG_CALLS)
// The kit links without relaxation, so the compiler's `call` and `tail` take
// 8 bytes each. All of an app lies within the 1 MiB reach of a 4-byte jump.
__asm__(".macro call target:req\n\tjal ra, \\target\n.endm\n"
        ".macro tail target:req\n\tj \\target\n.endm\n");
#endif

#ifndef SF_NAME
#define SF_NAME(x) x
#endif

typedef uint32_t sf_u32;
typedef uint64_t sf_u64;
enum { SF_SIGN = 0x80000000u, SF_NAN = 0x7fc00000u, SF_INF = 0x7f800000u };

static inline sf_u32 sf_bits(float f) { sf_u32 u; __builtin_memcpy(&u, &f, 4); return u; }
static inline float sf_float(sf_u32 u) { float f; __builtin_memcpy(&f, &u, 4); return f; }
static inline int sf_isnan(sf_u32 u) { return (u & 0x7fffffffu) > SF_INF; }

// m holds the significand with three extra low bits (guard, round, sticky)
// and its leading one at bit 26.
static sf_u32 sf_pack(sf_u32 sign, int e, sf_u32 m)
{
    if (e <= 0) return sign;
    sf_u32 rest = m & 7;
    m >>= 3;
    if (rest > 4 || (rest == 4 && (m & 1))) m++;
    if (m & 0x1000000u) { m >>= 1; e++; }
    if (e >= 255) return sign | SF_INF;
    return sign | (sf_u32)e << 23 | (m & 0x7fffffu);
}

static sf_u32 sf_add(sf_u32 a, sf_u32 b)
{
    int ea = a >> 23 & 255, eb = b >> 23 & 255;
    if (ea == 255 || eb == 255) {
        if (sf_isnan(a) || sf_isnan(b)) return SF_NAN;
        if (ea == 255 && eb == 255 && (a ^ b) & SF_SIGN) return SF_NAN;
        return ea == 255 ? a : b;
    }
    if (!ea) return eb ? b : (a & b & SF_SIGN);
    if (!eb) return a;
    if ((a & 0x7fffffffu) < (b & 0x7fffffffu)) {
        sf_u32 t = a; a = b; b = t;
        int s = ea; ea = eb; eb = s;
    }
    sf_u32 ma = ((a & 0x7fffffu) | 0x800000u) << 3, mb = ((b & 0x7fffffu) | 0x800000u) << 3;
    int d = ea - eb;
    if (d >= 27) mb = 1;
    else if (d) mb = (mb >> d) | ((mb & ((1u << d) - 1)) != 0);
    sf_u32 sign = a & SF_SIGN, m;
    if (!((a ^ b) & SF_SIGN)) {
        m = ma + mb;
        if (m & 0x8000000u) { m = (m >> 1) | (m & 1); ea++; }
    } else {
        m = ma - mb;
        if (!m) return 0;
        while (!(m & 0x4000000u)) { m <<= 1; ea--; }
    }
    return sf_pack(sign, ea, m);
}

static sf_u32 sf_mul(sf_u32 a, sf_u32 b)
{
    int ea = a >> 23 & 255, eb = b >> 23 & 255;
    sf_u32 sign = (a ^ b) & SF_SIGN;
    if (ea == 255 || eb == 255) {
        if (sf_isnan(a) || sf_isnan(b) || !ea || !eb) return SF_NAN;
        return sign | SF_INF;
    }
    if (!ea || !eb) return sign;
    sf_u64 p = (sf_u64)((a & 0x7fffffu) | 0x800000u) * ((b & 0x7fffffu) | 0x800000u);
    int e = ea + eb - 127;
    sf_u32 m;                               // keep 24 + 3 bits; constant shifts need no helper
    if (p >> 47) { m = (sf_u32)(p >> 21) | ((p & 0x1fffffu) != 0); e++; }
    else m = (sf_u32)(p >> 20) | ((p & 0xfffffu) != 0);
    return sf_pack(sign, e, m);
}

static sf_u32 sf_div(sf_u32 a, sf_u32 b)
{
    int ea = a >> 23 & 255, eb = b >> 23 & 255;
    sf_u32 sign = (a ^ b) & SF_SIGN;
    if (sf_isnan(a) || sf_isnan(b)) return SF_NAN;
    if (ea == 255) return eb == 255 ? SF_NAN : sign | SF_INF;
    if (eb == 255) return sign;
    if (!eb) return ea ? sign | SF_INF : SF_NAN;
    if (!ea) return sign;
    sf_u32 ma = (a & 0x7fffffu) | 0x800000u, mb = (b & 0x7fffffu) | 0x800000u;
    int e = ea - eb + 127;
    if (ma < mb) { ma <<= 1; e--; }
    sf_u32 q = 0, r = ma;
    for (int i = 0; i < 27; ++i) {          // 24 bits, guard, round, sticky
        q <<= 1;
        if (r >= mb) { r -= mb; q |= 1; }
        r <<= 1;
    }
    q |= r != 0;
    return sf_pack(sign, e, q);
}

static int sf_cmp(sf_u32 a, sf_u32 b, int unordered)
{
    if (sf_isnan(a) || sf_isnan(b)) return unordered;
    if (!((a | b) & 0x7fffffffu)) return 0;
    int32_t x = a & SF_SIGN ? -(int32_t)(a & 0x7fffffffu) : (int32_t)a;
    int32_t y = b & SF_SIGN ? -(int32_t)(b & 0x7fffffffu) : (int32_t)b;
    return x < y ? -1 : x > y;
}

static float sf_from(sf_u32 u, sf_u32 sign)
{
    if (!u) return sf_float(0);
    int n = 31;
    while (!(u >> n)) n--;
    sf_u32 m;
    if (n <= 26) m = u << (26 - n);
    else m = (u >> (n - 26)) | ((u & ((1u << (n - 26)) - 1)) != 0);
    return sf_float(sf_pack(sign, n + 127, m));
}

float SF_NAME(__addsf3)(float a, float b) { return sf_float(sf_add(sf_bits(a), sf_bits(b))); }
float SF_NAME(__subsf3)(float a, float b) { return sf_float(sf_add(sf_bits(a), sf_bits(b) ^ SF_SIGN)); }
float SF_NAME(__mulsf3)(float a, float b) { return sf_float(sf_mul(sf_bits(a), sf_bits(b))); }
float SF_NAME(__divsf3)(float a, float b) { return sf_float(sf_div(sf_bits(a), sf_bits(b))); }
int SF_NAME(__eqsf2)(float a, float b) { return sf_cmp(sf_bits(a), sf_bits(b), 1); }
int SF_NAME(__nesf2)(float a, float b) { return sf_cmp(sf_bits(a), sf_bits(b), 1); }
int SF_NAME(__ltsf2)(float a, float b) { return sf_cmp(sf_bits(a), sf_bits(b), 1); }
int SF_NAME(__lesf2)(float a, float b) { return sf_cmp(sf_bits(a), sf_bits(b), 1); }
int SF_NAME(__gtsf2)(float a, float b) { return sf_cmp(sf_bits(a), sf_bits(b), -1); }
int SF_NAME(__gesf2)(float a, float b) { return sf_cmp(sf_bits(a), sf_bits(b), -1); }
int SF_NAME(__unordsf2)(float a, float b) { return sf_isnan(sf_bits(a)) || sf_isnan(sf_bits(b)); }
float SF_NAME(__floatsisf)(int i) { return i < 0 ? sf_from(-(sf_u32)i, SF_SIGN) : sf_from((sf_u32)i, 0); }
float SF_NAME(__floatunsisf)(unsigned u) { return sf_from(u, 0); }

int SF_NAME(__fixsfsi)(float f)
{
    sf_u32 u = sf_bits(f);
    int e = (int)(u >> 23 & 255) - 127;
    if (e < 0) return 0;
    if (e >= 31) return sf_isnan(u) ? 0 : u & SF_SIGN ? (int)0x80000000u : 0x7fffffff;
    sf_u32 m = (u & 0x7fffffu) | 0x800000u;
    m = e >= 23 ? m << (e - 23) : m >> (23 - e);
    return u & SF_SIGN ? -(int)m : (int)m;
}

unsigned SF_NAME(__fixunssfsi)(float f)
{
    sf_u32 u = sf_bits(f);
    int e = (int)(u >> 23 & 255) - 127;
    if (e < 0 || (u & SF_SIGN) || sf_isnan(u)) return 0;
    if (e >= 32) return 0xffffffffu;
    sf_u32 m = (u & 0x7fffffu) | 0x800000u;
    return e >= 23 ? m << (e - 23) : m >> (23 - e);
}

int SF_NAME(__popcountsi2)(unsigned u)
{
    int n = 0;
    for (; u; u &= u - 1) n++;
    return n;
}

float SF_NAME(floorf)(float f)
{
    sf_u32 u = sf_bits(f);
    int e = (int)(u >> 23 & 255) - 127;
    if (e >= 23) return f;
    if (e < 0) {
        if (!(u & 0x7fffffffu)) return f;
        return sf_float(u & SF_SIGN ? 0xbf800000u : 0);
    }
    sf_u32 mask = 0x7fffffu >> e;
    if (!(u & mask)) return f;
    if (u & SF_SIGN) u += 0x800000u >> e;
    return sf_float(u & ~mask);
}

float SF_NAME(ceilf)(float f) { return sf_float(sf_bits(SF_NAME(floorf)(sf_float(sf_bits(f) ^ SF_SIGN))) ^ SF_SIGN); }
float SF_NAME(fabsf)(float f) { return sf_float(sf_bits(f) & 0x7fffffffu); }

float SF_NAME(sqrtf)(float f)
{
    sf_u32 u = sf_bits(f);
    int e = u >> 23 & 255;
    if (sf_isnan(u)) return f;
    if (!e || !(u & 0x7fffffffu)) return sf_float(u & SF_SIGN);
    if (u & SF_SIGN) return sf_float(SF_NAN);
    if (e == 255) return f;
    e -= 127;
    sf_u64 m = (u & 0x7fffffu) | 0x800000u;
    if (e & 1) { m <<= 1; e--; }
    m <<= 23;                               // the root then has 24 bits
    sf_u64 r = 0, bit = (sf_u64)1 << 46;
    while (bit > m) bit >>= 2;
    while (bit) {
        if (m >= r + bit) { m -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    if (m > r) r++;
    sf_u32 root = (sf_u32)r;
    if (root & 0x1000000u) { root >>= 1; e += 2; }
    return sf_float((sf_u32)(e / 2 + 127) << 23 | (root & 0x7fffffu));
}
