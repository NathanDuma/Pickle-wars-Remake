/*
 * pw_gfx.h - software drawing into the 320x200 8-bit framebuffer.
 */
#ifndef PW_GFX_H
#define PW_GFX_H

#include "pw_types.h"

typedef struct {
    pw_s16 x, y, w, h;
} pw_rect;

/* One tile of a converted compiled set (see tools/build_pak.py ".CT") */
typedef struct {
    pw_u16 w, h;                  /* 0,0 = empty slot */
    const pw_u8 *pix;             /* w*h colour indices */
    const pw_u8 *mask;            /* w*h, 1 = drawn     */
} pw_ctile;

#define PW_MAX_CTILES 128

typedef struct {
    pw_u16 count;
    pw_ctile tile[PW_MAX_CTILES];
} pw_ctileset;

/* Parse a ".CT" asset already loaded in memory (pointers point into data). */
pw_bool pw_ctileset_parse(pw_ctileset *set, const pw_u8 *data, pw_u32 len);

/* Copy a 16x16 cell of a 320x200 page (e.g. BACK2.SPR) to fb at (dx,dy), clipped. */
void pw_draw_sheet_cell(pw_u8 *fb, const pw_rect *clip, const pw_u8 *sheet,
                        int index, int dx, int dy);

/* Draw a compiled-set tile with its mask, clipped. */
void pw_draw_ctile(pw_u8 *fb, const pw_rect *clip, const pw_ctile *t, int dx, int dy);

/* Fill clip with a 320x200 page, wrapping, scrolled by (ox, oy). Used for the backdrop. */
void pw_draw_wrapped_page(pw_u8 *fb, const pw_rect *clip, const pw_u8 *page, int ox, int oy);

/* Copy a full 320x200 page into fb. */
void pw_draw_page(pw_u8 *fb, const pw_u8 *page);

#endif /* PW_GFX_H */
