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

/* f_1BCBE (bar): fill x1..x2, y1..y2 inclusive, clipped to the screen. */
void pw_fill_box(pw_u8 *fb, int x1, int x2, int y1, int y2, pw_u8 colour);

/* f_164A5 (rectangle with a pen tw wide, th tall). */
void pw_frame_box(pw_u8 *fb, int x1, int x2, int y1, int y2, int tw, int th, pw_u8 colour);

/* f_19783 (linerel) for horizontal/vertical lines: from (x,y) to (x+dx,y+dy) inclusive. */
void pw_line_rel(pw_u8 *fb, int x, int y, int dx, int dy, pw_u8 colour);

/* f_197A1 (putimage): copy a w*h block of a 320x200 page, colour 0 transparent.
 * (dx,dy) is the top-left corner; the original's cursor is the bottom-left one. */
void pw_put_image(pw_u8 *fb, const pw_u8 *page, int sx, int sy, int w, int h, int dx, int dy);

#endif /* PW_GFX_H */
