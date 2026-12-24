// The few functions that the compiler expects in every program. kit.py adds
// them to each app and leaves out what the app does not use. An app can have
// its own version of any of them.
#include <stddef.h>

#define PLAIN __attribute__((weak, optimize("no-tree-loop-distribute-patterns")))

PLAIN void *memcpy(void *to, const void *from, size_t n)
{
    unsigned char *t = to;
    const unsigned char *f = from;
    if (!(((size_t)t | (size_t)f) & 3))
        for (; n >= 4; n -= 4, t += 4, f += 4) *(unsigned *)(void *)t = *(const unsigned *)(const void *)f;
    while (n--) *t++ = *f++;
    return to;
}
PLAIN void *memmove(void *to, const void *from, size_t n)
{
    unsigned char *t = to;
    const unsigned char *f = from;
    if (t < f) while (n--) *t++ = *f++;
    else while (n--) t[n] = f[n];
    return to;
}
PLAIN void *memset(void *to, int value, size_t n)
{
    unsigned char *t = to;
    while (n--) *t++ = (unsigned char)value;
    return to;
}
PLAIN int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *p = a, *q = b;
    for (; n; n--, p++, q++) if (*p != *q) return *p - *q;
    return 0;
}
PLAIN size_t strlen(const char *text)
{
    size_t n = 0;
    while (text[n]) n++;
    return n;
}
