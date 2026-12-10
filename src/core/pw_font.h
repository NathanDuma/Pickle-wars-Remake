/*
 * pw_font.h - the game's proportional bitmap font (PW1.FT0 / PW.FT0).
 *
 * File layout (worked out from the text routines at image 0x640E and 0x161AA):
 *   +0     2 bytes   header (02 08)
 *   +2     96 bytes  advance width of chars 0x20..0x7F
 *   +98    96 bytes  row count of each glyph (what the blit is told to draw)
 *   +194   96 x 16   glyph bitmaps, (width/8 + 1) bytes per row, MSB = leftmost pixel
 *
 * The original draws a glyph upwards from the cursor, so the cursor y is the
 * bottom row of the text (the baseline): row r of a glyph with h rows lands on
 * y - h + 1 + r. Lowercase letters have 6 rows, capitals 8, and both sit on the
 * same baseline. Char 0x7F is an escape that swallows the next byte; other
 * bytes outside 0x20..0x7F are skipped.
 */
#ifndef PW_FONT_H
#define PW_FONT_H

#include "pw_types.h"
#include "pw_gfx.h"

/* Romanian letters (not in the original fonts): bytes 0x80..0x89 =
 * ă â î ș ț Ă Â Î Ș Ț, made at load time from a, i, s, t, A, I, S, T with a
 * breve, a circumflex or a comma below. */
#define PW_FONT_EXTRA       10
#define PW_FONT_EXTRA_STRIDE 40

typedef struct {
    const pw_u8 *width;    /* [96] */
    const pw_u8 *rows;     /* [96] */
    const pw_u8 *bits;     /* [96 * stride] */
    int stride;            /* bytes per glyph (16) */
    pw_bool ok;
    pw_u8 xwidth[PW_FONT_EXTRA];
    pw_u8 xrows[PW_FONT_EXTRA];
    pw_u8 xdrop[PW_FONT_EXTRA];            /* rows below the baseline */
    pw_u8 xbase_rows[PW_FONT_EXTRA];       /* height for line spacing  */
    pw_u8 xbits[PW_FONT_EXTRA * PW_FONT_EXTRA_STRIDE];
} pw_font;

pw_bool pw_font_parse(pw_font *f, const pw_u8 *data, pw_u32 len);

/* f_163C0: sum of the advance widths */
int pw_font_width(const pw_font *f, const char *s);

/* f_1615E: tallest glyph of the string */
int pw_font_height(const pw_font *f, const char *s);

/* f_0640E: draw s with its baseline at y; returns the x after the last glyph */
int pw_font_draw(pw_u8 *fb, const pw_rect *clip, const pw_font *f, const char *s,
                 int x, int y, pw_u8 colour);

#endif /* PW_FONT_H */
