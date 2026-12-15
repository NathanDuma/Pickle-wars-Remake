// n64_libc.c - the few C library functions the game uses (string.h), for
// the N64 build, which links no C library. Weak, so a copy in libultra wins
// if the linker brings one in.
//
// memcpy and memset move 16 bytes (one data cache line) per loop when the
// addresses allow: the game copies and clears whole 64 KB pictures every
// frame, and one byte at a time that cost milliseconds. (The loops are kept
// from being turned back into calls to memcpy / memset by the compiler.)
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define WEAK __attribute__((weak, optimize("no-tree-loop-distribute-patterns")))

typedef uint32_t __attribute__((may_alias)) word;

WEAK void *memcpy(void *dst, const void *src, size_t n)
{
    unsigned char *d = dst;
    const unsigned char *s = src;
    if ((((uintptr_t)d ^ (uintptr_t)s) & 3) == 0) {
        while (((uintptr_t)d & 3) != 0 && n > 0) {      // to a word boundary
            *d++ = *s++;
            n--;
        }
        word *dw = (word *)(void *)d;
        const word *sw = (const word *)(const void *)s;
        for (; n >= 16; n -= 16, dw += 4, sw += 4) {
            word a = sw[0], b = sw[1], c = sw[2], e = sw[3];
            dw[0] = a; dw[1] = b; dw[2] = c; dw[3] = e;
        }
        for (; n >= 4; n -= 4) *dw++ = *sw++;
        d = (unsigned char *)dw;
        s = (const unsigned char *)sw;
    }
    while (n--) *d++ = *s++;
    return dst;
}

WEAK void *memmove(void *dst, const void *src, size_t n)
{
    unsigned char *d = dst;
    const unsigned char *s = src;
    if (d <= s || d >= s + n) {
        return memcpy(dst, src, n);             // no overlap that matters
    }
    d += n;
    s += n;
    while (n--) *--d = *--s;
    return dst;
}

WEAK void *memset(void *dst, int c, size_t n)
{
    unsigned char *d = dst;
    while (((uintptr_t)d & 3) != 0 && n > 0) {
        *d++ = (unsigned char)c;
        n--;
    }
    word v = (unsigned char)c * 0x01010101u;
    word *dw = (word *)(void *)d;
    for (; n >= 16; n -= 16, dw += 4) {
        dw[0] = v; dw[1] = v; dw[2] = v; dw[3] = v;
    }
    for (; n >= 4; n -= 4) *dw++ = v;
    d = (unsigned char *)dw;
    while (n--) *d++ = (unsigned char)c;
    return dst;
}

WEAK int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *p = a, *q = b;
    for (; n > 0; n--, p++, q++) {
        if (*p != *q) return *p - *q;
    }
    return 0;
}

WEAK size_t strlen(const char *s)
{
    const char *p = s;
    while (*p) p++;
    return (size_t)(p - s);
}

WEAK int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}

WEAK int strncmp(const char *a, const char *b, size_t n)
{
    for (; n > 0; n--, a++, b++) {
        if (*a != *b || *a == '\0') return (unsigned char)*a - (unsigned char)*b;
    }
    return 0;
}

WEAK char *strchr(const char *s, int c)
{
    for (;; s++) {
        if (*s == (char)c) return (char *)s;
        if (*s == '\0') return NULL;
    }
}

WEAK char *strrchr(const char *s, int c)
{
    const char *last = NULL;
    for (;; s++) {
        if (*s == (char)c) last = s;
        if (*s == '\0') return (char *)last;
    }
}

WEAK char *strcpy(char *dst, const char *src)
{
    char *d = dst;
    while ((*d++ = *src++) != '\0') {}
    return dst;
}

WEAK char *strcat(char *dst, const char *src)
{
    strcpy(dst + strlen(dst), src);
    return dst;
}
