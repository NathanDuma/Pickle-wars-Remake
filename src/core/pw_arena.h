// pw_arena.h - the game's memory: one fixed block, handed out in order.
//
// The core never calls malloc. Everything a level needs is taken from this
// block when the level loads, and the whole block is reset for the next one.
// Its size is fixed, so the PC build cannot quietly use more memory than the
// N64 has (PW_ARENA_SIZE can be changed at compile time).
#ifndef PW_ARENA_H
#define PW_ARENA_H

#include <stddef.h>

#ifndef PW_ARENA_SIZE
#define PW_ARENA_SIZE (512u * 1024u)   // 512 KB: the biggest level needs 386 KB (measured with pickle_headless --mem)
#endif

void   pw_arena_reset(void);                 // free everything
void  *pw_arena_alloc(size_t size);          // 16-byte aligned; NULL when full
size_t pw_arena_used(void);
size_t pw_arena_peak(void);                  // the most ever in use

// Temporary memory: take a mark, allocate, then release back to the mark.
size_t pw_arena_mark(void);
void   pw_arena_release(size_t mark);

#endif // PW_ARENA_H
