// pw_font.c - the game's text font (see pw_font.h).
#include <string.h>
#include "pw_font.h"
#include "pw_festive.h"
#include "pw_lang.h"
#include "pw_types.h"
#include "../platform/platform.h"

enum {
    FIRST_CHAR = 0x20,
    LAST_CHAR  = 0x7F,
    CHAR_COUNT = 96,
    BITS_START = 194,              // where the bitmaps begin in the file
    FULL_STRIDE = 16,              // bytes per character in the usual font file
    MAX_CHAR_SIZE = 16,            // no letter or digit is wider or taller
    HIDE_NEXT  = 0x7F,             // this byte hides the byte after it
    FIRST_EXTRA = 0x80,            // the added Romanian letters
};

// ---- adding the Romanian letters ----------------------------------------

typedef enum { MARK_BREVE, MARK_CIRCUMFLEX, MARK_COMMA } mark;

static const struct {
    char base;
    mark mark;
} k_extra[PW_FONT_EXTRA] = {
    { 'a', MARK_BREVE }, { 'a', MARK_CIRCUMFLEX }, { 'i', MARK_CIRCUMFLEX },
    { 's', MARK_COMMA }, { 't', MARK_COMMA },
    { 'A', MARK_BREVE }, { 'A', MARK_CIRCUMFLEX }, { 'I', MARK_CIRCUMFLEX },
    { 'S', MARK_COMMA }, { 'T', MARK_COMMA },
};

static bool get_bit(const uint8_t *bitmap, int row_bytes, int row, int col)
{
    return (bitmap[row * row_bytes + col / 8] & (0x80 >> (col % 8))) != 0;
}

static void set_bit(uint8_t *bitmap, int row_bytes, int row, int col)
{
    if (col >= 0 && col < row_bytes * 8) {
        bitmap[row * row_bytes + col / 8] |= (uint8_t)(0x80 >> (col % 8));
    }
}

// Bytes in one row of a character's bitmap. One release of the game has a
// smaller font file, 8 bytes per character, without the spare byte that the
// usual file has after each row of an 8 pixels wide letter.
static int row_size(const pw_font *f, int width)
{
    return f->stride < FULL_STRIDE ? (width + 7) / 8 : width / 8 + 1;
}

// Rows of an original character's bitmap (never more than its 16 bytes hold).
static int glyph_rows(const pw_font *f, int index, int row_bytes)
{
    int rows = f->rows[index];
    return rows * row_bytes > f->stride ? f->stride / row_bytes : rows;
}

static bool row_has_ink(const uint8_t *bitmap, int row_bytes, int row, int width)
{
    for (int col = 0; col < width; col++) {
        if (get_bit(bitmap, row_bytes, row, col)) {
            return true;
        }
    }
    return false;
}

// Middle of the letter's ink, so the mark sits over (or under) it.
static int ink_centre(const uint8_t *bitmap, int row_bytes, int rows, int width)
{
    int left = width, right = -1;
    for (int row = 0; row < rows; row++) {
        for (int col = 0; col < width; col++) {
            if (get_bit(bitmap, row_bytes, row, col)) {
                left = col < left ? col : left;
                right = col > right ? col : right;
            }
        }
    }
    if (right < 0) {
        left = 0;
        right = width - 1;
    }
    return (left + right) / 2;
}

static void make_letter(const pw_font *f, int e, pw_font_letter *out)
{
    int index = k_extra[e].base - FIRST_CHAR;
    int width = f->width[index];
    int row_bytes = row_size(f, width);
    int rows = glyph_rows(f, index, row_bytes);
    const uint8_t *src = f->bits + index * f->stride;
    int centre = ink_centre(src, row_bytes, rows, width);

    memset(out, 0, sizeof(*out));
    out->width = width;
    out->line_rows = rows;

    if (k_extra[e].mark == MARK_COMMA) {
        // the letter, then two rows below the baseline for the comma
        if ((rows + 2) * row_bytes > PW_FONT_EXTRA_BYTES) {
            return;
        }
        memcpy(out->bits, src, (size_t)(rows * row_bytes));
        set_bit(out->bits, row_bytes, rows, centre);
        set_bit(out->bits, row_bytes, rows + 1, centre - 1);
        out->rows = rows + 2;
        out->drop = 2;
        return;
    }

    // For 'i' and 'I', leave out the dot: the rows down to the first empty
    // row after some ink.
    int skip = 0;
    if (k_extra[e].base == 'i') {
        bool seen_ink = false;
        for (int row = 0; row < rows; row++) {
            if (row_has_ink(src, row_bytes, row, width)) {
                seen_ink = true;
            } else if (seen_ink) {
                skip = row + 1;
                break;
            }
        }
    }

    // two rows of mark, an empty row, then the letter
    const int mark_rows = 3;
    int total = rows - skip + mark_rows;
    if (total * row_bytes > PW_FONT_EXTRA_BYTES) {
        return;
    }
    memcpy(out->bits + mark_rows * row_bytes, src + skip * row_bytes,
           (size_t)((rows - skip) * row_bytes));
    if (k_extra[e].mark == MARK_BREVE) {
        set_bit(out->bits, row_bytes, 0, centre - 1);
        set_bit(out->bits, row_bytes, 0, centre + 2);
        set_bit(out->bits, row_bytes, 1, centre);
        set_bit(out->bits, row_bytes, 1, centre + 1);
    } else {
        set_bit(out->bits, row_bytes, 0, centre);
        set_bit(out->bits, row_bytes, 1, centre - 1);
        set_bit(out->bits, row_bytes, 1, centre + 1);
    }
    out->rows = total;
}

// Whether every letter and digit has a size and some ink.
static bool letters_ok(const pw_font *f)
{
    for (int c = '0'; c <= 'z'; c++) {
        if ((c > '9' && c < 'A') || (c > 'Z' && c < 'a')) {
            continue;
        }
        int index = c - FIRST_CHAR;
        int width = f->width[index];
        if (width < 1 || width > MAX_CHAR_SIZE || f->rows[index] < 1 || f->rows[index] > MAX_CHAR_SIZE) {
            return false;
        }
        const uint8_t *bitmap = f->bits + index * f->stride;
        int row_bytes = row_size(f, width);
        int rows = glyph_rows(f, index, row_bytes);
        bool ink = false;
        for (int row = 0; row < rows && !ink; row++) {
            ink = row_has_ink(bitmap, row_bytes, row, width);
        }
        if (!ink) {
            return false;
        }
    }
    return true;
}

bool pw_font_parse(pw_font *f, const uint8_t *data, int len)
{
    f->ok = false;
    if (data == NULL || len < BITS_START + CHAR_COUNT) {
        return false;
    }
    f->width = data + 2;
    f->rows = data + 2 + CHAR_COUNT;
    f->bits = data + BITS_START;
    f->stride = (len - BITS_START) / CHAR_COUNT;
    f->ok = f->stride > 0 && letters_ok(f);
    if (f->ok) {
        for (int e = 0; e < PW_FONT_EXTRA; e++) {
            make_letter(f, e, &f->extra[e]);
        }
    }
    return f->ok;
}

bool pw_font_load(pw_font *f, int episode, uint8_t *file)
{
    static const char *const k_files[] = { "PW1.MIS/PW1.FT0", "PW.MIS/PW.FT0", "PW.GF/FT0.SPR" };
    enum { FILES = sizeof(k_files) / sizeof(k_files[0]) };

    f->ok = false;
    int first = episode == 1 ? 0 : 1;
    for (int i = 0; i < FILES && !f->ok; i++) {
        int idx = Platform_AssetFind(k_files[(first + i) % FILES]);
        if (idx >= 0) {
            pw_font_parse(f, file, (int)Platform_LoadAsset(idx, file, PW_FONT_FILE_MAX));
        }
    }
    return f->ok;
}

// ---- measuring and drawing ------------------------------------------------

static bool is_extra(unsigned c)
{
    return c >= FIRST_EXTRA && c < FIRST_EXTRA + PW_FONT_EXTRA;
}

// How far the pen moves for byte c, or -1 if the font does not have it.
static int char_width(const pw_font *f, unsigned c)
{
    if (c >= FIRST_CHAR && c <= LAST_CHAR) return f->width[c - FIRST_CHAR];
    if (is_extra(c)) return f->extra[c - FIRST_EXTRA].width;
    return -1;
}

static int char_height(const pw_font *f, unsigned c)
{
    if (c >= FIRST_CHAR && c <= LAST_CHAR) return f->rows[c - FIRST_CHAR];
    if (is_extra(c)) return f->extra[c - FIRST_EXTRA].line_rows;
    return 0;
}

// The next byte of s to measure or draw, skipping hidden bytes; 0 at the end.
static unsigned next_char(const char **s)
{
    for (;;) {
        unsigned c = (unsigned char)**s;
        if (c == '\0') {
            return 0;
        }
        (*s)++;
        if (c != HIDE_NEXT) {
            return c;
        }
        if (**s == '\0') {
            return 0;
        }
        (*s)++;                     // hidden
    }
}

int pw_font_width(const pw_font *f, const char *s)
{
    if (!f->ok) {
        return 0;
    }
    s = pw_festive_text(pw_tr(s));
    int width = 0;
    for (unsigned c; (c = next_char(&s)) != 0;) {
        if (char_width(f, c) > 0) {
            width += char_width(f, c);
        }
    }
    return width;
}

int pw_font_height(const pw_font *f, const char *s)
{
    if (!f->ok) {
        return 0;
    }
    s = pw_festive_text(pw_tr(s));
    int height = 0;
    for (unsigned c; (c = next_char(&s)) != 0;) {
        if (char_height(f, c) > height) {
            height = char_height(f, c);
        }
    }
    return height;
}

static void draw_char(uint8_t *fb, const pw_rect *clip, const pw_font *f, unsigned c,
                      int x, int y, uint8_t colour)
{
    int width, rows, drop = 0;
    const uint8_t *bitmap;

    if (is_extra(c)) {
        const pw_font_letter *l = &f->extra[c - FIRST_EXTRA];
        width = l->width;
        rows = l->rows;
        drop = l->drop;
        bitmap = l->bits;
    } else {
        width = f->width[c - FIRST_CHAR];
        rows = glyph_rows(f, c - FIRST_CHAR, row_size(f, width));
        bitmap = f->bits + (c - FIRST_CHAR) * f->stride;
    }
    int row_bytes = row_size(f, width);
    for (int row = 0; row < rows; row++) {
        int py = y - rows + 1 + row + drop;
        if (py < clip->y || py >= clip->y + clip->h) {
            continue;
        }
        for (int col = 0; col < width; col++) {
            int px = x + col;
            if (px >= clip->x && px < clip->x + clip->w && get_bit(bitmap, row_bytes, row, col)) {
                fb[py * PW_SCREEN_W + px] = colour;
            }
        }
    }
}

int pw_font_draw(uint8_t *fb, const pw_rect *clip, const pw_font *f, const char *s,
                 int x, int y, uint8_t colour)
{
    if (!f->ok) {
        return x;
    }
    s = pw_festive_text(pw_tr(s));
    for (unsigned c; (c = next_char(&s)) != 0;) {
        if (char_width(f, c) < 0) {
            continue;
        }
        draw_char(fb, clip, f, c, x, y, colour);
        x += char_width(f, c);
    }
    return x;
}
