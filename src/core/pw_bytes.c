/*
 * pw_bytes.c - little-endian readers and tiny string helpers.
 */
#include "pw_bytes.h"

pw_u16 pw_read_u16_le(const pw_u8 *p)
{
    return (pw_u16)(p[0] | ((pw_u16)p[1] << 8));
}

pw_s16 pw_read_s16_le(const pw_u8 *p)
{
    return (pw_s16)pw_read_u16_le(p);
}

pw_u32 pw_read_u32_le(const pw_u8 *p)
{
    return (pw_u32)p[0] | ((pw_u32)p[1] << 8) | ((pw_u32)p[2] << 16) | ((pw_u32)p[3] << 24);
}

int pw_strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

void pw_strncpy(char *dst, const char *src, int max)
{
    int i;
    if (max <= 0) {
        return;
    }
    for (i = 0; i < max - 1 && src[i]; i++) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

void pw_strcat(char *dst, const char *src, int max)
{
    int len;
    len = 0;
    while (len < max && dst[len]) {
        len++;
    }
    pw_strncpy(dst + len, src, max - len);
}

void pw_strcat_int(char *dst, int value, int max)
{
    char tmp[12];
    int i;
    int neg;
    unsigned int v;

    neg = value < 0;
    v = neg ? (unsigned int)(-value) : (unsigned int)value;
    i = 11;
    tmp[i] = '\0';
    do {
        tmp[--i] = (char)('0' + v % 10);
        v /= 10;
    } while (v > 0 && i > 1);
    if (neg) {
        tmp[--i] = '-';
    }
    pw_strcat(dst, tmp + i, max);
}
