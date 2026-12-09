/*
 * pw_arena.h - static memory pool. Core code never calls malloc().
 *
 * The arena size is fixed so the PC build can't quietly use more memory than
 * the N64 has. PW_ARENA_SIZE can be overridden at compile time.
 */
#ifndef PW_ARENA_H
#define PW_ARENA_H

#include "pw_types.h"

#ifndef PW_ARENA_SIZE
#define PW_ARENA_SIZE (2u * 1024u * 1024u)   /* 2 MB: revisit after Phase 4 (PLAN Q7) */
#endif

void    pw_arena_reset(void);
void   *pw_arena_alloc(pw_u32 size);          /* 16-byte aligned, NULL if full */
pw_u32  pw_arena_used(void);
pw_u32  pw_arena_mark(void);                  /* save position ...            */
void    pw_arena_release(pw_u32 mark);        /* ... and roll back to it      */

#endif /* PW_ARENA_H */
