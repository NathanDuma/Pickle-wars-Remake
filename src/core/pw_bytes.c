// pw_bytes.c - small string helpers (see pw_bytes.h).
#include "pw_bytes.h"

bool pw_str_equal(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

void pw_str_copy(char *dst, const char *src, int size)
{
    if (size <= 0) {
        return;
    }
    int i = 0;
    for (; i < size - 1 && src[i] != '\0'; i++) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

void pw_str_append(char *dst, const char *src, int size)
{
    int len = 0;
    while (len < size && dst[len] != '\0') {
        len++;
    }
    pw_str_copy(dst + len, src, size - len);
}

void pw_str_append_int(char *dst, int value, int size)
{
    char digits[12];                 // "-2147483648" and the '\0'
    int pos = sizeof(digits) - 1;
    // Work in unsigned so the most negative int doesn't overflow when negated.
    unsigned int v = value < 0 ? 0u - (unsigned int)value : (unsigned int)value;

    digits[pos] = '\0';
    do {
        digits[--pos] = (char)('0' + v % 10);
        v /= 10;
    } while (v > 0);
    if (value < 0) {
        digits[--pos] = '-';
    }
    pw_str_append(dst, digits + pos, size);
}
