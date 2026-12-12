// pw_gfx.h - drawing into the game's 320x200 screen.
//
// The screen is an array of 320x200 bytes, one per pixel, top row first; each
// byte is a colour number (0..255) looked up in the current palette. All
// drawing is clipped: anything outside the screen or the given rectangle is
// left out.
#ifndef PW_GFX_H
#define PW_GFX_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int x, y, w, h;
} pw_rect;

// A tile with see-through parts: the object tiles of a level, the sprites.
// They come from ".CT" files, which tools/build_pak.py makes from the
// original's compiled tile sets.
typedef struct {
    int w, h;                      // 0 x 0: empty slot
    const uint8_t *pix;            // w * h colours, row by row
    const uint8_t *mask;           // w * h: 1 = drawn, 0 = see-through
} pw_ctile;

#define PW_MAX_CTILES 128

typedef struct {
    int count;
    pw_ctile tile[PW_MAX_CTILES];
} pw_ctileset;

// Reads a .CT file already in memory. The tiles point into data, which must
// stay loaded. .CT layout: count (16 bits), then for each tile its width and
// height (16 bits each), w*h colours, then w*h mask bytes.
bool pw_ctileset_parse(pw_ctileset *set, const uint8_t *data, int len);

// Copies 16x16 cell number `index` of a 320x200 tile sheet (20 cells per row,
// for example BACK2.SPR) to the screen at (dx, dy). Opaque.
void pw_draw_sheet_cell(uint8_t *fb, const pw_rect *clip, const uint8_t *sheet,
                        int index, int dx, int dy);

// Draws a tile, skipping its see-through pixels.
void pw_draw_ctile(uint8_t *fb, const pw_rect *clip, const pw_ctile *t, int dx, int dy);

// Fills clip with a 320x200 picture scrolled by (ox, oy), repeating it in both
// directions. Used for the far background (backdrop).
void pw_draw_wrapped_page(uint8_t *fb, const pw_rect *clip, const uint8_t *page, int ox, int oy);

// Copies a whole 320x200 picture to the screen.
void pw_draw_page(uint8_t *fb, const uint8_t *page);

// Fills the box from (x1, y1) to (x2, y2), corners included.
void pw_fill_box(uint8_t *fb, int x1, int x2, int y1, int y2, uint8_t colour);

// Draws the outline of a box with sides tw pixels wide and top and bottom th
// pixels tall.
void pw_frame_box(uint8_t *fb, int x1, int x2, int y1, int y2, int tw, int th, uint8_t colour);

// Draws a straight (horizontal or vertical) line from (x, y) to (x + dx, y + dy),
// both ends included.
void pw_line_rel(uint8_t *fb, int x, int y, int dx, int dy, uint8_t colour);

// Copies a w x h part of a 320x200 picture, from (sx, sy) to (dx, dy) on the
// screen; colour 0 is see-through.
void pw_put_image(uint8_t *fb, const uint8_t *page, int sx, int sy, int w, int h, int dx, int dy);

#endif // PW_GFX_H
