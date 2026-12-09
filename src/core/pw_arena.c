/*
 * pw_arena.c - bump allocator over one static, 16-byte aligned block.
 */
#include "pw_arena.h"

/* Union forces alignment without compiler-specific attributes (C89-safe).
 * Two doubles = 16 bytes, enough for N64 DMA buffers. */
typedef union {
    double d[2];
    pw_u8  b[16];
} pw_align16;

static pw_align16 s_arena[PW_ARENA_SIZE / sizeof(pw_align16)];
static pw_u32 s_used = 0;

void pw_arena_reset(void)
{
    s_used = 0;
}

void *pw_arena_alloc(pw_u32 size)
{
    pw_u32 aligned;
    void *p;

    aligned = (size + 15u) & ~15u;
    if (aligned < size || s_used + aligned > (pw_u32)sizeof(s_arena)) {
        return NULL;
    }
    p = (void *)((pw_u8 *)s_arena + s_used);
    s_used += aligned;
    return p;
}

pw_u32 pw_arena_used(void)
{
    return s_used;
}

pw_u32 pw_arena_mark(void)
{
    return s_used;
}

void pw_arena_release(pw_u32 mark)
{
    if (mark <= s_used) {
        s_used = mark;
    }
}
