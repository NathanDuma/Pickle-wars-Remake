// pw_bytes.h - reading the original game's data, and small string helpers.
//
// The DOS files are little-endian. Multi-byte values are always put together
// from single bytes, never by casting a byte pointer to a wider type: the N64
// CPU is big-endian and faults on unaligned reads.
//
// The string helpers exist so the core needs nothing from the C library but
// memcpy and memset (the N64 has no full C library). Every helper is given the
// size of the destination buffer and never writes past it.
#ifndef PW_BYTES_H
#define PW_BYTES_H

#include <stdbool.h>
#include <stdint.h>

static inline uint16_t pw_read_u16_le(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static inline int16_t pw_read_s16_le(const uint8_t *p)
{
    return (int16_t)pw_read_u16_le(p);
}

static inline uint32_t pw_read_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline void pw_write_u16_le(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static inline void pw_write_u32_le(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

bool pw_str_equal(const char *a, const char *b);

// Copy src into dst (size bytes), cutting it short if needed. Always ends dst with '\0'.
void pw_str_copy(char *dst, const char *src, int size);

// Append src, or a number written in decimal, to the string in dst (size bytes).
void pw_str_append(char *dst, const char *src, int size);
void pw_str_append_int(char *dst, int value, int size);

#endif // PW_BYTES_H
