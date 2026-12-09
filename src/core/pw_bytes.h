/*
 * pw_bytes.h - endian-safe, alignment-safe readers for the original DOS
 * (little-endian) data. Never cast a byte buffer to a multi-byte type:
 * the N64 CPU is big-endian and faults on unaligned access.
 */
#ifndef PW_BYTES_H
#define PW_BYTES_H

#include "pw_types.h"

pw_u16 pw_read_u16_le(const pw_u8 *p);
pw_s16 pw_read_s16_le(const pw_u8 *p);
pw_u32 pw_read_u32_le(const pw_u8 *p);

/* Small string helpers so core needs no libc beyond memcpy/memset */
int  pw_strcmp(const char *a, const char *b);
void pw_strncpy(char *dst, const char *src, int max);
/* Append to a NUL-terminated string in a buffer of size max (truncates safely) */
void pw_strcat(char *dst, const char *src, int max);
void pw_strcat_int(char *dst, int value, int max);

#endif /* PW_BYTES_H */
