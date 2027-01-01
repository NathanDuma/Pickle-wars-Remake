// pw_font.h - the game's text font (PW1.FT0 / PW.FT0).
//
// A proportional bitmap font for characters 0x20..0x7F:
//   bytes 0-1     header (02 08)
//   bytes 2-97    width of each character in pixels (how far the pen moves)
//   bytes 98-193  height of each character in rows
//   then          each character's bitmap, 16 bytes per character;
//                 (width / 8 + 1) bytes per row, top bit = leftmost pixel
// One release of the game has a smaller file, 8 bytes per character, with
// (width + 7) / 8 bytes per row; the file's length tells which it is.
//
// Text is drawn upward from y: y is the bottom row of the line (the
// baseline), so a character h rows tall covers y - h + 1 .. y. Lower-case
// letters are 6 rows and capitals 8, all standing on the same baseline.
//
// Byte 0x7F in a string hides the byte after it. Other bytes the font does
// not have are skipped.
//
// Romanian letters are added when the font loads, as bytes 0x80..0x89:
//   ă â î ș ț Ă Â Î Ș Ț
// made from a, i, s, t, A, I, S, T plus a breve, a circumflex or a comma below.
//
// Every string goes through the translation (pw_lang.h) and the Christmas
// word swaps (pw_festive.h) before it is measured or drawn.
#ifndef PW_FONT_H
#define PW_FONT_H

#include <stdbool.h>
#include <stdint.h>
#include "pw_gfx.h"

#define PW_FONT_EXTRA       10     // number of added letters
#define PW_FONT_EXTRA_BYTES 40     // room for one added letter's bitmap
#define PW_FONT_FILE_MAX    2048   // room for a font file (the usual one is 1730 bytes)

typedef struct {
    int width;                     // pen movement
    int rows;                      // rows in the bitmap, mark included
    int drop;                      // rows below the baseline (the comma)
    int line_rows;                 // height used to space lines (the base letter's)
    uint8_t bits[PW_FONT_EXTRA_BYTES];
} pw_font_letter;

typedef struct {
    bool ok;
    const uint8_t *width;          // [96], points into the font file
    const uint8_t *rows;           // [96]
    const uint8_t *bits;           // [96 * stride]
    int stride;                    // bytes per character bitmap (16, or 8)
    pw_font_letter extra[PW_FONT_EXTRA];
} pw_font;

// Reads a font file already in memory (which must stay loaded).
// False if it is too short, or if a letter or digit has no size or no ink.
bool pw_font_parse(pw_font *f, const uint8_t *data, int len);

// Loads an episode's font into file[PW_FONT_FILE_MAX] (which must stay loaded).
// Episode 1 has one copy, episodes 2 and 3 share another; if the right one is
// missing or unusable, the other copies are tried.
bool pw_font_load(pw_font *f, int episode, uint8_t *file);

// Width of s in pixels.
int pw_font_width(const pw_font *f, const char *s);

// Rows of the tallest character in s.
int pw_font_height(const pw_font *f, const char *s);

// Draws s with its baseline at y, starting at x. Returns x after the last character.
int pw_font_draw(uint8_t *fb, const pw_rect *clip, const pw_font *f, const char *s,
                 int x, int y, uint8_t colour);

#endif // PW_FONT_H
