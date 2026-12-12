// pw_arena.c - a bump allocator over one static block (see pw_arena.h).
#include <stdalign.h>
#include <stdint.h>
#include "pw_arena.h"

// 16-byte alignment suits the N64's DMA as well as any C type.
static alignas(16) uint8_t s_arena[PW_ARENA_SIZE];
static size_t s_used;
static size_t s_peak;                    // the most ever in use (for measuring)

void pw_arena_reset(void)
{
    s_used = 0;
}

void *pw_arena_alloc(size_t size)
{
    size_t rounded = (size + 15u) & ~(size_t)15u;

    if (rounded < size || rounded > sizeof(s_arena) - s_used) {
        return NULL;                         // overflowed, or no room left
    }
    void *p = s_arena + s_used;
    s_used += rounded;
    if (s_used > s_peak) {
        s_peak = s_used;
    }
    return p;
}

size_t pw_arena_used(void)
{
    return s_used;
}

size_t pw_arena_peak(void)
{
    return s_peak;
}

size_t pw_arena_mark(void)
{
    return s_used;
}

void pw_arena_release(size_t mark)
{
    if (mark <= s_used) {
        s_used = mark;
    }
}
